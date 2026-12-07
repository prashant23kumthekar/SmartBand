import 'dart:math' as math;

import 'package:smartband_companion/health/profile.dart';

const sleepFormulaVersion = 'sleep_v1.0';

enum SleepStage { awake, rem, core, deep }

enum SleepLabel { optimal, good, fair, poor, partial }

class StageSegment {
  StageSegment({
    required this.start,
    required this.end,
    required this.stage,
    this.confidence = 1,
    this.source = 'band',
  });

  final DateTime start;
  final DateTime end;
  final SleepStage stage;
  final double confidence;
  final String source;

  Duration get duration => end.difference(start);

  Map<String, Object?> toJson() => {
        'start': start.toIso8601String(),
        'end': end.toIso8601String(),
        'stage': stage.name,
        'confidence': confidence,
        'source': source,
      };

  static StageSegment fromJson(Map<String, dynamic> json) {
    return StageSegment(
      start: DateTime.parse(json['start'] as String),
      end: DateTime.parse(json['end'] as String),
      stage: SleepStage.values.firstWhere(
        (value) => value.name == json['stage'],
        orElse: () => SleepStage.core,
      ),
      confidence: (json['confidence'] as num?)?.toDouble() ?? 1,
      source: json['source'] as String? ?? 'band',
    );
  }
}

class SleepSession {
  SleepSession({
    required this.id,
    required this.start,
    required this.end,
    required this.nap,
    this.stages = const [],
    this.edited = false,
    this.originalStart,
    this.originalEnd,
    this.phoneOnly = true,
  });

  final String id;
  DateTime start;
  DateTime end;
  bool nap;
  List<StageSegment> stages;
  bool edited;
  DateTime? originalStart;
  DateTime? originalEnd;
  bool phoneOnly;

  /// The night belongs to the calendar day it ends.
  DateTime get nightDay => DateTime(end.year, end.month, end.day);

  Duration get timeInBed => end.difference(start);

  Duration get timeAsleep {
    if (stages.isEmpty) return timeInBed;
    var minutes = 0;
    for (final segment in stages) {
      if (segment.stage != SleepStage.awake) {
        minutes += segment.duration.inMinutes;
      }
    }
    return Duration(minutes: minutes);
  }

  Map<String, Object?> toJson() => {
        'id': id,
        'start': start.toIso8601String(),
        'end': end.toIso8601String(),
        'nap': nap,
        'stages': stages.map((segment) => segment.toJson()).toList(),
        'edited': edited,
        'originalStart': originalStart?.toIso8601String(),
        'originalEnd': originalEnd?.toIso8601String(),
        'phoneOnly': phoneOnly,
      };

  static SleepSession fromJson(Map<String, dynamic> json) {
    return SleepSession(
      id: json['id'] as String,
      start: DateTime.parse(json['start'] as String),
      end: DateTime.parse(json['end'] as String),
      nap: json['nap'] as bool? ?? false,
      stages: (json['stages'] as List? ?? [])
          .map((item) => StageSegment.fromJson(item as Map<String, dynamic>))
          .toList(),
      edited: json['edited'] as bool? ?? false,
      originalStart: json['originalStart'] == null
          ? null
          : DateTime.parse(json['originalStart'] as String),
      originalEnd: json['originalEnd'] == null
          ? null
          : DateTime.parse(json['originalEnd'] as String),
      phoneOnly: json['phoneOnly'] as bool? ?? true,
    );
  }
}

class ScoreComponent {
  ScoreComponent({
    required this.id,
    required this.name,
    required this.weight,
    required this.score,
    required this.present,
    required this.detail,
  });

  final String id;
  final String name;
  final double weight;
  final double score;
  final bool present;
  final String detail;
}

class SleepScore {
  SleepScore({
    required this.total,
    required this.label,
    required this.partial,
    required this.components,
    required this.formulaVersion,
  });

  final double total;
  final SleepLabel label;
  final bool partial;
  final List<ScoreComponent> components;
  final String formulaVersion;
}

double _durationScore(int asleepMin, int needMin) {
  if (needMin <= 0) return 100;
  final ratio = asleepMin / needMin;
  if (ratio >= 1) return 100;
  if (ratio <= 0.5) return 20 * ratio / 0.5;
  return 40 + 60 * ((ratio - 0.5) / 0.5);
}

double _bandScore(double share, double low, double high) {
  if (share >= low && share <= high) return 100;
  if (share < low) return (100 * (share / low)).clamp(0, 100);
  final over = (share - high) / (1 - high);
  return (100 * (1 - over)).clamp(0, 100);
}

double _consistencyScore(List<SleepSession> last7) {
  if (last7.length < 3) return 70;
  double spread(Iterable<int> minutes) {
    final values = minutes.toList();
    final mean = values.reduce((a, b) => a + b) / values.length;
    final variance =
        values.fold(0.0, (sum, value) => sum + math.pow(value - mean, 2)) /
            values.length;
    return math.sqrt(variance);
  }

  int clock(DateTime time) => time.hour * 60 + time.minute;
  final bed = spread(last7.map((session) => clock(session.start)));
  final wake = spread(last7.map((session) => clock(session.end)));
  final avg = (bed + wake) / 2;
  return (100 - avg / 2).clamp(0, 100);
}

double _disturbanceScore(SleepSession session) {
  if (session.stages.isEmpty) return 80;
  var awakenings = 0;
  var waso = 0;
  var seenSleep = false;
  for (final segment in session.stages) {
    if (segment.stage != SleepStage.awake) {
      seenSleep = true;
      continue;
    }
    if (seenSleep) {
      awakenings++;
      waso += segment.duration.inMinutes;
    }
  }
  final penalty = awakenings * 8 + waso * 0.6;
  return (100 - penalty).clamp(0, 100);
}

SleepScore scoreSleep({
  required SleepSession session,
  required UserProfile profile,
  required List<SleepSession> recentNights,
}) {
  final asleep = session.timeAsleep.inMinutes;
  final inBed = session.timeInBed.inMinutes;
  final efficiency = inBed == 0 ? 0.0 : 100.0 * asleep / inBed;
  final hasStages = session.stages.isNotEmpty && !session.phoneOnly;

  var deepShare = 0.0;
  var remShare = 0.0;
  if (hasStages && asleep > 0) {
    final deep = session.stages
        .where((segment) => segment.stage == SleepStage.deep)
        .fold(0, (sum, segment) => sum + segment.duration.inMinutes);
    final rem = session.stages
        .where((segment) => segment.stage == SleepStage.rem)
        .fold(0, (sum, segment) => sum + segment.duration.inMinutes);
    deepShare = deep / asleep;
    remShare = rem / asleep;
  }

  final raw = <ScoreComponent>[
    ScoreComponent(
      id: 'duration',
      name: 'Duration',
      weight: 0.35,
      score: _durationScore(asleep, profile.sleepNeedMinutes),
      present: true,
      detail:
          '${asleep ~/ 60}h ${asleep % 60}m against a ${profile.sleepNeedMinutes ~/ 60}h ${profile.sleepNeedMinutes % 60}m need.',
    ),
    ScoreComponent(
      id: 'efficiency',
      name: 'Efficiency',
      weight: 0.15,
      score: efficiency.clamp(0, 100),
      present: true,
      detail: '${efficiency.round()}% of time in bed asleep.',
    ),
    ScoreComponent(
      id: 'deep',
      name: 'Deep sleep',
      weight: 0.15,
      score: _bandScore(deepShare, 0.13, 0.23),
      present: hasStages,
      detail: hasStages
          ? '${(deepShare * 100).round()}% of sleep (reference 13–23%).'
          : 'Stages unavailable for phone-only tracking.',
    ),
    ScoreComponent(
      id: 'rem',
      name: 'REM sleep',
      weight: 0.15,
      score: _bandScore(remShare, 0.20, 0.25),
      present: hasStages,
      detail: hasStages
          ? '${(remShare * 100).round()}% of sleep (reference 20–25%).'
          : 'Stages unavailable for phone-only tracking.',
    ),
    ScoreComponent(
      id: 'consistency',
      name: 'Consistency',
      weight: 0.10,
      score: _consistencyScore(recentNights),
      present: recentNights.length >= 3,
      detail: recentNights.length >= 3
          ? 'Bed and wake spread over the last ${recentNights.length} nights.'
          : 'Need a few more nights for consistency.',
    ),
    ScoreComponent(
      id: 'disturbances',
      name: 'Disturbances',
      weight: 0.10,
      score: _disturbanceScore(session),
      present: hasStages,
      detail: hasStages
          ? 'Awakenings and time awake after sleep onset.'
          : 'Awake-after-onset needs stage data from the band.',
    ),
  ];

  final present = raw.where((component) => component.present).toList();
  final weightSum = present.fold(0.0, (sum, component) => sum + component.weight);
  var total = 0.0;
  for (final component in present) {
    total += component.score * (component.weight / weightSum);
  }
  final partial = present.length < raw.length;
  SleepLabel label;
  if (total >= 85) {
    label = SleepLabel.optimal;
  } else if (total >= 70) {
    label = SleepLabel.good;
  } else if (total >= 55) {
    label = SleepLabel.fair;
  } else {
    label = SleepLabel.poor;
  }

  return SleepScore(
    total: total,
    label: partial ? SleepLabel.partial : label,
    partial: partial,
    components: raw,
    formulaVersion: sleepFormulaVersion,
  );
}

Map<SleepStage, Duration> stageDurations(SleepSession session) {
  final totals = {for (final stage in SleepStage.values) stage: Duration.zero};
  for (final segment in session.stages) {
    totals[segment.stage] = totals[segment.stage]! + segment.duration;
  }
  return totals;
}

List<(DateTime, double)> sleepTrend(List<SleepSession> nights, UserProfile profile) {
  final scored = nights.take(7).toList().reversed.toList();
  return [
    for (final night in scored)
      (
        night.nightDay,
        scoreSleep(session: night, profile: profile, recentNights: nights)
            .total,
      ),
  ];
}

List<StageSegment> typicalNightStages(DateTime start, DateTime end) {
  final span = end.difference(start);
  if (span.inMinutes < 30) return [];
  Duration part(double share) =>
      Duration(minutes: (span.inMinutes * share).round());
  var cursor = start;
  StageSegment next(SleepStage stage, Duration length) {
    final segment = StageSegment(
      start: cursor,
      end: cursor.add(length),
      stage: stage,
      source: 'band',
      confidence: 0.8,
    );
    cursor = segment.end;
    return segment;
  }

  return [
    next(SleepStage.awake, part(0.04)),
    next(SleepStage.core, part(0.22)),
    next(SleepStage.deep, part(0.18)),
    next(SleepStage.core, part(0.16)),
    next(SleepStage.rem, part(0.12)),
    next(SleepStage.core, part(0.10)),
    next(SleepStage.rem, part(0.10)),
    next(SleepStage.awake, part(0.04)),
    StageSegment(
      start: cursor,
      end: end,
      stage: SleepStage.core,
      source: 'band',
      confidence: 0.8,
    ),
  ];
}

bool isMainSleepWindow(DateTime start, UserProfile profile) {
  final minute = start.hour * 60 + start.minute;
  final bed = profile.targetBedMinute;
  final early = (bed - 180 + 24 * 60) % (24 * 60);
  final late = (bed + 180) % (24 * 60);
  if (early < late) return minute >= early && minute <= late;
  return minute >= early || minute <= late;
}
