import 'dart:convert';

class WorkoutType {
  WorkoutType({
    required this.id,
    required this.name,
    required this.category,
    required this.loadWeight,
    required this.metrics,
    this.wearableCode,
  });

  final String id;
  final String name;
  final String category;
  final double loadWeight;
  final List<String> metrics;
  final String? wearableCode;

  static WorkoutType fromJson(Map<String, dynamic> json) {
    return WorkoutType(
      id: json['id'] as String,
      name: json['name'] as String,
      category: json['category'] as String,
      loadWeight: (json['load_weight'] as num).toDouble(),
      metrics: (json['metrics'] as List).cast<String>(),
      wearableCode: json['wearable_code'] as String? ?? json['id'] as String,
    );
  }
}

class WorkoutCatalog {
  WorkoutCatalog(this._json) {
    version = _json['version'] as String? ?? 'workouts_v1.0';
    minDurationMinutes = _json['min_duration_minutes'] as int? ?? 10;
    mergeGapMinutes = _json['merge_gap_minutes'] as int? ?? 10;
    pauseSplitMinutes = _json['pause_split_minutes'] as int? ?? 5;
    confirmHours = _json['confirm_hours'] as int? ?? 24;
    confidenceHigh = (_json['confidence_high'] as num?)?.toDouble() ?? 0.8;
    confidenceLow = (_json['confidence_low'] as num?)?.toDouble() ?? 0.5;
    types = (_json['types'] as List)
        .map((item) => WorkoutType.fromJson(item as Map<String, dynamic>))
        .toList();
  }

  factory WorkoutCatalog.parse(String source) =>
      WorkoutCatalog(jsonDecode(source) as Map<String, dynamic>);

  final Map<String, dynamic> _json;
  late final String version;
  late final int minDurationMinutes;
  late final int mergeGapMinutes;
  late final int pauseSplitMinutes;
  late final int confirmHours;
  late final double confidenceHigh;
  late final double confidenceLow;
  late final List<WorkoutType> types;

  WorkoutType? byId(String? id) {
    if (id == null) return null;
    for (final type in types) {
      if (type.id == id) return type;
    }
    return null;
  }

  double weightFor(String? id) => byId(id)?.loadWeight ?? 1;
}

enum WorkoutSource { auto, suggested, unknown, manual }

class WorkoutSession {
  WorkoutSession({
    required this.id,
    required this.typeId,
    required this.start,
    required this.end,
    required this.source,
    required this.confidence,
    this.confirmed = false,
    this.rejected = false,
    this.locked = false,
    this.intensity,
    this.notes,
    this.excludedFraction = 0,
  });

  final String id;
  String typeId;
  DateTime start;
  DateTime end;
  WorkoutSource source;
  double confidence;
  bool confirmed;
  bool rejected;
  bool locked;
  int? intensity;
  String? notes;
  double excludedFraction;

  Duration get duration => end.difference(start);

  Map<String, Object?> toJson() => {
        'id': id,
        'typeId': typeId,
        'start': start.toIso8601String(),
        'end': end.toIso8601String(),
        'source': source.name,
        'confidence': confidence,
        'confirmed': confirmed,
        'rejected': rejected,
        'locked': locked,
        'intensity': intensity,
        'notes': notes,
        'excludedFraction': excludedFraction,
      };

  static WorkoutSession fromJson(Map<String, dynamic> json) {
    return WorkoutSession(
      id: json['id'] as String,
      typeId: json['typeId'] as String,
      start: DateTime.parse(json['start'] as String),
      end: DateTime.parse(json['end'] as String),
      source: WorkoutSource.values.firstWhere(
        (value) => value.name == json['source'],
        orElse: () => WorkoutSource.manual,
      ),
      confidence: (json['confidence'] as num?)?.toDouble() ?? 1,
      confirmed: json['confirmed'] as bool? ?? false,
      rejected: json['rejected'] as bool? ?? false,
      locked: json['locked'] as bool? ?? false,
      intensity: json['intensity'] as int?,
      notes: json['notes'] as String?,
      excludedFraction: (json['excludedFraction'] as num?)?.toDouble() ?? 0,
    );
  }
}

class DetectionCandidate {
  DetectionCandidate({
    required this.start,
    required this.end,
    required this.movingShare,
    required this.elevatedShare,
    required this.meanBpm,
  });

  final DateTime start;
  final DateTime end;
  final double movingShare;
  final double elevatedShare;
  final double meanBpm;

  double get confidence {
    final duration = end.difference(start).inMinutes;
    final lengthScore = (duration / 30).clamp(0.0, 1.0);
    return (0.45 * elevatedShare + 0.35 * movingShare + 0.20 * lengthScore)
        .clamp(0.0, 1.0);
  }
}

/// Consecutive same-type sessions within [mergeGap] merge. A pause shorter
/// than [pauseSplit] stays one session.
List<WorkoutSession> mergeSessions(
  List<WorkoutSession> input, {
  required Duration mergeGap,
  required Duration pauseSplit,
}) {
  final sessions = [...input]..sort((a, b) => a.start.compareTo(b.start));
  if (sessions.length < 2) return sessions;
  final merged = <WorkoutSession>[sessions.first];
  for (var i = 1; i < sessions.length; i++) {
    final previous = merged.last;
    final next = sessions[i];
    final gap = next.start.difference(previous.end);
    final same = previous.typeId == next.typeId && !previous.rejected;
    if (same && gap <= mergeGap) {
      previous.end = next.end.isAfter(previous.end) ? next.end : previous.end;
      previous.confidence =
          (previous.confidence + next.confidence) / 2;
    } else if (same && gap <= pauseSplit) {
      previous.end = next.end;
    } else {
      merged.add(next);
    }
  }
  return merged;
}

String classifyByConfidence(double confidence, WorkoutCatalog catalog) {
  if (confidence >= catalog.confidenceHigh) return 'auto';
  if (confidence >= catalog.confidenceLow) return 'confirm';
  return 'unknown';
}

class ClassifierCorrection {
  ClassifierCorrection({
    required this.fromType,
    required this.toType,
    required this.at,
  });

  final String fromType;
  final String toType;
  final DateTime at;

  Map<String, Object?> toJson() => {
        'from': fromType,
        'to': toType,
        'at': at.toIso8601String(),
      };

  static ClassifierCorrection fromJson(Map<String, dynamic> json) {
    return ClassifierCorrection(
      fromType: json['from'] as String,
      toType: json['to'] as String,
      at: DateTime.parse(json['at'] as String),
    );
  }
}

void lockExpiredWorkouts(
  List<WorkoutSession> workouts,
  DateTime now, {
  Duration window = const Duration(hours: 24),
}) {
  for (final session in workouts) {
    if (now.difference(session.end) >= window) {
      session.locked = true;
      if (!session.rejected &&
          !session.confirmed &&
          session.source == WorkoutSource.suggested) {
        session.confirmed = true;
      }
    }
  }
}
