import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:smartband_companion/data/band_records.dart';
import 'package:smartband_companion/domain/health_metrics.dart';

MinuteRecord minute(int seq, {int rmssd = 40, int wear = 100, int hr = 60}) {
  return MinuteRecord(
    version: 1,
    seq: seq,
    utcSeconds: 1767225600 + seq * 60,
    payload: Uint8List(16),
    hrAvg: hr,
    hrMin: hr - 5,
    hrMax: hr + 5,
    sqiPct: 95,
    stepsDelta: 0,
    activityClass: ActivityClass.still,
    kcalX10: 10,
    wearPct: wear,
    rmssdMs: rmssd,
    spo2Raw: 98,
    respX10: 140,
    batteryPct: 80,
  );
}

SleepEpochRecord epoch(int seq, int activity) {
  return SleepEpochRecord(
    version: 1,
    seq: seq,
    utcSeconds: 1767225600 + seq * 30,
    payload: Uint8List(8),
    activityCount: activity,
    hr: 55,
    rmssdMs: 50,
    respX10: 130,
    wearPct: 100,
  );
}

void main() {
  test('HRV is suppressed below 90% yield, with the reason stated', () {
    final metric = hrvMetric(
      rmssdMsValues: [...List.filled(80, 40), ...List.filled(20, 0)],
      expectedWindows: 100,
    );
    expect(metric.isSuppressed, isTrue);
    expect(metric.value, isNull);
    expect(metric.yieldPct, 80);
    expect(metric.suppressionReason, contains('90%'));
    expect(metric.algoVersion, healthMetricsAlgoVersion);
  });

  test('HRV is reported at >= 90% yield', () {
    final metric = hrvMetric(
      rmssdMsValues: [...List.filled(95, 42), ...List.filled(5, 0)],
      expectedWindows: 100,
    );
    expect(metric.value, 42);
    expect(metric.quality, MetricQuality.good);
  });

  test('sleep summary has duration and awakenings, never stages', () {
    final epochs = <SleepEpochRecord>[
      for (var i = 0; i < 200; i++) epoch(i, 0),
      for (var i = 200; i < 204; i++) epoch(i, 20), // one awakening
      for (var i = 204; i < 400; i++) epoch(i, 1),
    ];
    final metric = sleepSummaryMetric(epochs);
    expect(metric.isSuppressed, isFalse);
    expect(metric.value!.awakenings, 1);
    expect(metric.value!.timeAsleep, const Duration(minutes: 198));
    expect(metric.value!.stagesSuppressed, isTrue);
  });

  test('daily metrics carry quality, yield and algo version', () {
    final minutes = [for (var i = 0; i < 720; i++) minute(i)];
    final daily = dailyMetrics(minutes, expectedMinutes: 1440);
    expect(daily.wornMinutes, 720);
    expect(daily.restingHeartRate.value, 60);
    expect(daily.restingHeartRate.yieldPct, 50);
    expect(daily.hrvRmssdMs.value, 40);
    expect(daily.spo2.value, 98);
    expect(daily.steps.algoVersion, healthMetricsAlgoVersion);
  });

  test('unworn day suppresses metrics instead of reporting zeros', () {
    final minutes = [for (var i = 0; i < 60; i++) minute(i, wear: 0)];
    final daily = dailyMetrics(minutes, expectedMinutes: 1440);
    expect(daily.steps.isSuppressed, isTrue);
    expect(daily.restingHeartRate.isSuppressed, isTrue);
    expect(daily.hrvRmssdMs.isSuppressed, isTrue);
  });
}
