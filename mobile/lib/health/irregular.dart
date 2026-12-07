/// Minimum age from typical cleared-product labeling. Under this, opt-in
/// stays off (Section 14.6).
const irregularMinAge = 22;

/// Wellness irregular-pulse pattern — not a diagnostic AFib feature.
class PulseEpisode {
  PulseEpisode({
    required this.id,
    required this.start,
    required this.end,
    required this.minBpm,
    required this.maxBpm,
    required this.confidence,
    required this.device,
    required this.algorithmVersion,
    this.acknowledged = false,
    this.acknowledgedAt,
  });

  final String id;
  final DateTime start;
  final DateTime end;
  final int minBpm;
  final int maxBpm;
  final double confidence;
  final String device;
  final String algorithmVersion;
  bool acknowledged;
  DateTime? acknowledgedAt;

  Duration get duration => end.difference(start);

  Map<String, Object?> toJson() => {
        'id': id,
        'start': start.toIso8601String(),
        'end': end.toIso8601String(),
        'minBpm': minBpm,
        'maxBpm': maxBpm,
        'confidence': confidence,
        'device': device,
        'algorithmVersion': algorithmVersion,
        'acknowledged': acknowledged,
        'acknowledgedAt': acknowledgedAt?.toIso8601String(),
      };

  static PulseEpisode fromJson(Map<String, dynamic> json) {
    return PulseEpisode(
      id: json['id'] as String,
      start: DateTime.parse(json['start'] as String),
      end: DateTime.parse(json['end'] as String),
      minBpm: json['minBpm'] as int,
      maxBpm: json['maxBpm'] as int,
      confidence: (json['confidence'] as num).toDouble(),
      device: json['device'] as String? ?? 'SmartBand',
      algorithmVersion: json['algorithmVersion'] as String? ?? 'pulse_v1.0',
      acknowledged: json['acknowledged'] as bool? ?? false,
      acknowledgedAt: json['acknowledgedAt'] == null
          ? null
          : DateTime.parse(json['acknowledgedAt'] as String),
    );
  }

  String reportText() {
    return [
      'SmartBand irregular pulse pattern report',
      'This is not a diagnosis. Talk to a doctor about any concerns.',
      'The app cannot contact anyone on your behalf.',
      '',
      'Started: $start',
      'Ended: $end',
      'Duration: ${duration.inMinutes} min',
      'Heart rate range: $minBpm–$maxBpm bpm',
      'Confidence: ${(confidence * 100).round()}%',
      'Device: $device',
      'Algorithm: $algorithmVersion',
    ].join('\n');
  }
}

const irregularCopy = IrregularCopy();

class IrregularCopy {
  const IrregularCopy();

  String get notification =>
      'We noticed an irregular pulse pattern. Here\'s what that means and what to do next.';

  String get notDiagnosis =>
      'This is not a diagnosis. Talk to a doctor about any concerns.';

  String get notMonitored =>
      'This app is not a monitored service. It cannot contact anyone on your behalf.';

  String get emergency =>
      'If you have chest pain, fainting, sudden weakness, or trouble speaking, call your local emergency number now (112 in India, 911 in the US).';

  String get coachLimit => 'discuss with a doctor';

  bool usesForbiddenClaim(String text) {
    final lower = text.toLowerCase();
    if (lower.contains('afib') || lower.contains('atrial fibrillation')) {
      return true;
    }
    if (lower.contains('you have') &&
        (lower.contains('fibrillation') || lower.contains('arrhythmia'))) {
      return true;
    }
    if (lower.contains('not a diagnosis') || lower.contains('if you have')) {
      return false;
    }
    if (RegExp(r'\bdiagnos(is|ed|e)\b').hasMatch(lower)) {
      return true;
    }
    return false;
  }
}

/// Resting successive-difference spike. Conservative wellness heuristic only.
PulseEpisode? detectIrregularPulse({
  required List<int> restingBpms,
  required DateTime start,
  required DateTime end,
  required String device,
  double threshold = 0.22,
}) {
  if (restingBpms.length < 8) return null;
  var jumps = 0;
  for (var i = 1; i < restingBpms.length; i++) {
    final prev = restingBpms[i - 1];
    if (prev <= 0) continue;
    if ((restingBpms[i] - prev).abs() / prev > threshold) jumps++;
  }
  final share = jumps / (restingBpms.length - 1);
  if (share < 0.35) return null;
  final minBpm = restingBpms.reduce((a, b) => a < b ? a : b);
  final maxBpm = restingBpms.reduce((a, b) => a > b ? a : b);
  return PulseEpisode(
    id: 'pulse-${start.millisecondsSinceEpoch}',
    start: start,
    end: end,
    minBpm: minBpm,
    maxBpm: maxBpm,
    confidence: share.clamp(0.35, 0.95),
    device: device,
    algorithmVersion: 'pulse_v1.0',
  );
}
