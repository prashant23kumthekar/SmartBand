import 'package:smartband_companion/data/band_records.dart';

/// Domain health metrics with honest-metrics gating (plan ch. 12 domain
/// layer, ch. 13 analytics).
///
/// Every metric carries its quality, the algorithm version that produced it
/// and its yield (valid samples / expected samples), so the UI can show
/// "not enough good data" instead of a confident-looking number built on
/// scraps. Gating rules:
///  * HRV (RMSSD) is only reported at >= 90% yield of valid windows;
///    below that the value is suppressed, not interpolated.
///  * Sleep is reported as duration / efficiency / awakenings only.
///    No light/deep/REM stage breakdown is produced here: wrist-PPG staging
///    is unvalidated for this band, and inventing stages would be exactly
///    the dishonest metric this layer exists to prevent. (The legacy
///    health/sleep.dart stage model is untouched; new surfaces should use
///    this layer.)
///  * SpO2 / respiration need a minimum count of valid, worn minutes.
///  * A metric with a suppressed value always says why.

const healthMetricsAlgoVersion = 'health_metrics_v1';

/// Minimum valid-window yield before HRV may be shown.
const hrvMinYieldPct = 90.0;

enum MetricQuality { good, fair, poor, insufficient }

class HealthMetric<T> {
  const HealthMetric({
    required this.value,
    required this.quality,
    required this.yieldPct,
    required this.sampleCount,
    this.algoVersion = healthMetricsAlgoVersion,
    this.suppressionReason,
  });

  /// Null when suppressed by gating; see [suppressionReason].
  final T? value;
  final MetricQuality quality;

  /// Valid samples as a percentage of expected samples in the window.
  final double yieldPct;
  final int sampleCount;
  final String algoVersion;
  final String? suppressionReason;

  bool get isSuppressed => value == null;
}

MetricQuality _qualityFor(double yieldPct, double? meanSqiPct) {
  if (yieldPct < 50) return MetricQuality.insufficient;
  if (yieldPct < 75 || (meanSqiPct != null && meanSqiPct < 50)) {
    return MetricQuality.poor;
  }
  if (yieldPct < 90 || (meanSqiPct != null && meanSqiPct < 75)) {
    return MetricQuality.fair;
  }
  return MetricQuality.good;
}

double? _median(List<num> values) {
  if (values.isEmpty) return null;
  final sorted = [...values]..sort();
  final mid = sorted.length ~/ 2;
  if (sorted.length.isOdd) return sorted[mid].toDouble();
  return (sorted[mid - 1] + sorted[mid]) / 2.0;
}

/// HRV from per-minute RMSSD values. [expectedWindows] is how many windows
/// the period should have produced; yield is valid/expected.
HealthMetric<double> hrvMetric({
  required List<int> rmssdMsValues,
  required int expectedWindows,
}) {
  final valid = rmssdMsValues.where((v) => v > 0).toList();
  final yieldPct =
      expectedWindows <= 0 ? 0.0 : valid.length * 100.0 / expectedWindows;
  if (yieldPct < hrvMinYieldPct || valid.length < 30) {
    return HealthMetric(
      value: null,
      quality: MetricQuality.insufficient,
      yieldPct: yieldPct,
      sampleCount: valid.length,
      suppressionReason:
          'HRV needs >= ${hrvMinYieldPct.toStringAsFixed(0)}% valid windows '
          'and >= 30 of them; got ${yieldPct.toStringAsFixed(1)}% '
          '(${valid.length} valid)',
    );
  }
  return HealthMetric(
    value: _median(valid),
    quality: _qualityFor(yieldPct, null),
    yieldPct: yieldPct,
    sampleCount: valid.length,
  );
}

/// Sleep summary with no stage breakdown, by design (see file doc).
class SleepSummary {
  const SleepSummary({
    required this.timeAsleep,
    required this.timeInBed,
    required this.awakenings,
  });

  final Duration timeAsleep;
  final Duration timeInBed;
  final int awakenings;

  double get efficiencyPct => timeInBed.inSeconds == 0
      ? 0
      : timeAsleep.inSeconds * 100.0 / timeInBed.inSeconds;

  /// Always true in this layer: stages are not estimated.
  bool get stagesSuppressed => true;
}

/// Summarise 30 s sleep epochs: an epoch counts as asleep when worn and
/// still (low activity count). Awakenings are asleep->awake transitions of
/// at least 2 epochs (1 min), so single-epoch noise does not count.
HealthMetric<SleepSummary> sleepSummaryMetric(List<SleepEpochRecord> epochs) {
  final worn = epochs.where((e) => e.wearPct > 0).toList()
    ..sort((a, b) => a.seq.compareTo(b.seq));
  final yieldPct =
      epochs.isEmpty ? 0.0 : worn.length * 100.0 / epochs.length;
  if (worn.length < 60) {
    // Under 30 minutes of worn epochs: not a sleep period we can summarise.
    return HealthMetric(
      value: null,
      quality: MetricQuality.insufficient,
      yieldPct: yieldPct,
      sampleCount: worn.length,
      suppressionReason: 'not enough worn sleep epochs (${worn.length})',
    );
  }
  bool asleep(SleepEpochRecord e) => e.activityCount <= 2;
  var asleepEpochs = 0;
  var awakenings = 0;
  var awakeRun = 0;
  var wasAsleep = false;
  for (final epoch in worn) {
    if (asleep(epoch)) {
      if (wasAsleep && awakeRun >= 2) awakenings++;
      awakeRun = 0;
      wasAsleep = true;
      asleepEpochs++;
    } else if (wasAsleep) {
      awakeRun++;
    }
  }
  return HealthMetric(
    value: SleepSummary(
      timeAsleep: Duration(seconds: asleepEpochs * 30),
      timeInBed: Duration(seconds: worn.length * 30),
      awakenings: awakenings,
    ),
    quality: _qualityFor(yieldPct, null),
    yieldPct: yieldPct,
    sampleCount: worn.length,
  );
}

/// Aggregated metrics over a set of minute records (typically one day).
class DailyHealthMetrics {
  const DailyHealthMetrics({
    required this.steps,
    required this.restingHeartRate,
    required this.hrvRmssdMs,
    required this.spo2,
    required this.respirationRate,
    required this.activeMinutes,
    required this.wornMinutes,
    required this.expectedMinutes,
  });

  final HealthMetric<int> steps;
  final HealthMetric<int> restingHeartRate;
  final HealthMetric<double> hrvRmssdMs;
  final HealthMetric<int> spo2;
  final HealthMetric<double> respirationRate;
  final int activeMinutes;
  final int wornMinutes;
  final int expectedMinutes;
}

/// Build daily metrics from minute records. [expectedMinutes] is the number
/// of minutes in the period (1440 for a full day); yield is worn/expected,
/// so a band left on the charger shows up as low yield, not as zeros.
DailyHealthMetrics dailyMetrics(
  List<MinuteRecord> minutes, {
  required int expectedMinutes,
}) {
  final worn = minutes.where((m) => m.worn).toList();
  final yieldPct =
      expectedMinutes <= 0 ? 0.0 : worn.length * 100.0 / expectedMinutes;
  final meanSqi = worn.isEmpty
      ? null
      : worn.map((m) => m.sqiPct).reduce((a, b) => a + b) / worn.length;
  final quality = _qualityFor(yieldPct, meanSqi);

  HealthMetric<T> metric<T>(T? value, int samples, [String? reason]) {
    return HealthMetric(
      value: value,
      quality: value == null ? MetricQuality.insufficient : quality,
      yieldPct: yieldPct,
      sampleCount: samples,
      suppressionReason: reason,
    );
  }

  final steps = worn.fold<int>(0, (sum, m) => sum + m.stepsDelta);

  // Resting HR: median of still, worn minutes with a valid HR. Needs a
  // meaningful sample; a handful of minutes is not a resting heart rate.
  final stillHr = worn
      .where((m) =>
          m.activityClass == ActivityClass.still && m.heartRate != null)
      .map((m) => m.heartRate!)
      .toList();
  final rhr = stillHr.length >= 30 ? _median(stillHr)?.round() : null;

  final spo2Values = worn.map((m) => m.spo2).whereType<int>().toList();
  final spo2 = spo2Values.length >= 10 ? _median(spo2Values)?.round() : null;

  final respValues =
      worn.map((m) => m.respirationRate).whereType<double>().toList();
  final resp = respValues.length >= 10 ? _median(respValues) : null;

  return DailyHealthMetrics(
    steps: metric(worn.isEmpty ? null : steps, worn.length,
        worn.isEmpty ? 'band not worn' : null),
    restingHeartRate: metric(rhr, stillHr.length,
        rhr == null ? 'needs >= 30 still worn minutes with HR' : null),
    hrvRmssdMs: hrvMetric(
      rmssdMsValues: worn.map((m) => m.rmssdMs).toList(),
      expectedWindows: worn.length,
    ),
    spo2: metric(
        spo2, spo2Values.length, spo2 == null ? 'needs >= 10 valid minutes' : null),
    respirationRate: metric(resp, respValues.length,
        resp == null ? 'needs >= 10 valid minutes' : null),
    activeMinutes: worn
        .where((m) =>
            m.activityClass == ActivityClass.walk ||
            m.activityClass == ActivityClass.run ||
            m.activityClass == ActivityClass.cycle ||
            m.activityClass == ActivityClass.stairs)
        .length,
    wornMinutes: worn.length,
    expectedMinutes: expectedMinutes,
  );
}
