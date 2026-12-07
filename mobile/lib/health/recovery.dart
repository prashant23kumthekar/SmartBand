import 'package:smartband_companion/health/cardio.dart';
import 'package:smartband_companion/health/sleep.dart';

class RecoveryScore {
  RecoveryScore({
    required this.total,
    required this.partial,
    required this.restingHr,
    required this.sleepScore,
    required this.hrvMs,
    required this.respiratoryRate,
    required this.skinTempDelta,
    required this.drivers,
  });

  final double total;
  final bool partial;
  final int? restingHr;
  final double? sleepScore;
  final double? hrvMs;
  final double? respiratoryRate;
  final double? skinTempDelta;
  final List<String> drivers;
}

RecoveryScore scoreRecovery({
  required int? restingHr,
  required int baselineRestingHr,
  required SleepScore? lastNight,
  double? hrvMs,
  double? respiratoryRate,
  double? skinTempDelta,
}) {
  final parts = <(double, double, String)>[];

  if (lastNight != null) {
    parts.add((0.40, lastNight.total, 'Sleep ${lastNight.total.round()}'));
  }
  if (restingHr != null) {
    final delta = baselineRestingHr - restingHr;
    final rhrScore = (70 + delta * 3).clamp(20, 100).toDouble();
    parts.add((0.40, rhrScore, 'Resting HR $restingHr bpm'));
  }
  if (hrvMs != null) {
    parts.add((0.20, (hrvMs * 1.2).clamp(20, 100), 'HRV ${hrvMs.round()} ms'));
  }

  final missingSensors = hrvMs == null ||
      respiratoryRate == null ||
      skinTempDelta == null;
  final weight = parts.fold(0.0, (sum, part) => sum + part.$1);
  var total = 50.0;
  if (weight > 0) {
    total = 0;
    for (final part in parts) {
      total += part.$2 * (part.$1 / weight);
    }
  }

  return RecoveryScore(
    total: total.clamp(0, 100),
    partial: missingSensors || lastNight == null || lastNight.partial,
    restingHr: restingHr,
    sleepScore: lastNight?.total,
    hrvMs: hrvMs,
    respiratoryRate: respiratoryRate,
    skinTempDelta: skinTempDelta,
    drivers: parts.map((part) => part.$3).toList(),
  );
}

int? lastNightResting(List<MinuteSample> samples, DateTime now) {
  final start = DateTime(now.year, now.month, now.day)
      .subtract(const Duration(hours: 8));
  final night = samples
      .where(
        (sample) =>
            !sample.time.isBefore(start) &&
            !isArtifactBpm(sample.bpm) &&
            sample.bpm < 90,
      )
      .map((sample) => sample.bpm)
      .toList()
    ..sort();
  if (night.isEmpty) return null;
  return night[night.length ~/ 2];
}
