import 'package:smartband_companion/health/cardio.dart';
import 'package:smartband_companion/health/sleep.dart';
import 'package:smartband_companion/health/vitals.dart';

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
  required int? baselineRestingHr,
  required SleepScore? lastNight,
  double? hrvMs,
  double? hrvBaseline,
  double? respiratoryRate,
  double? rrBaseline,
  double? skinTempDelta,
}) {
  final parts = <(double, double, String)>[];

  if (lastNight != null) {
    parts.add((0.30, lastNight.total, 'Sleep ${lastNight.total.round()}'));
  }
  if (restingHr != null && baselineRestingHr != null) {
    parts.add((
      0.20,
      scoreVsBaselineLower(restingHr.toDouble(), baselineRestingHr.toDouble()),
      'Resting HR $restingHr bpm',
    ));
  }
  if (hrvMs != null && hrvBaseline != null) {
    parts.add((
      0.20,
      scoreVsBaselineHigher(hrvMs, hrvBaseline),
      'HRV ${hrvMs.round()} ms',
    ));
  }
  if (respiratoryRate != null && rrBaseline != null) {
    parts.add((
      0.15,
      scoreVsBaselineLower(respiratoryRate, rrBaseline),
      'Breathing ${respiratoryRate.toStringAsFixed(1)} /min',
    ));
  }
  if (skinTempDelta != null) {
    parts.add((
      0.15,
      scoreAbsDelta(skinTempDelta),
      'Skin ${skinTempDelta >= 0 ? '+' : ''}${skinTempDelta.toStringAsFixed(1)}°',
    ));
  }

  final missingVitals = hrvMs == null ||
      respiratoryRate == null ||
      skinTempDelta == null ||
      restingHr == null;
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
    partial: missingVitals || lastNight == null || lastNight.partial,
    restingHr: restingHr,
    sleepScore: lastNight?.total,
    hrvMs: hrvMs,
    respiratoryRate: respiratoryRate,
    skinTempDelta: skinTempDelta,
    drivers: parts.map((part) => part.$3).toList(),
  );
}

int? lastNightResting(List<MinuteSample> samples, DateTime now) {
  final restTagged = samples
      .where(
        (sample) =>
            sample.rest &&
            !sample.time.isBefore(now.subtract(const Duration(hours: 8))) &&
            !isArtifactBpm(sample.bpm),
      )
      .map((sample) => sample.bpm.toDouble())
      .toList();
  final median = medianOf(restTagged);
  if (median != null) return median.round();

  final start = DateTime(now.year, now.month, now.day)
      .subtract(const Duration(hours: 8));
  final night = samples
      .where(
        (sample) =>
            !sample.time.isBefore(start) &&
            !isArtifactBpm(sample.bpm) &&
            sample.bpm < 90,
      )
      .map((sample) => sample.bpm.toDouble())
      .toList();
  final fallback = medianOf(night);
  return fallback?.round();
}

