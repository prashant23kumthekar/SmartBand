import 'dart:math' as math;

import 'package:smartband_companion/health/sleep.dart';

class TimedValue {
  TimedValue({required this.time, required this.value});

  final DateTime time;
  final double value;

  Map<String, Object?> toJson() => {
        't': time.toIso8601String(),
        'v': value,
      };

  static TimedValue fromJson(Map<String, dynamic> json) {
    return TimedValue(
      time: DateTime.parse(json['t'] as String),
      value: (json['v'] as num).toDouble(),
    );
  }
}

double? medianOf(List<double> values) {
  if (values.isEmpty) return null;
  final sorted = [...values]..sort();
  return sorted[sorted.length ~/ 2];
}

int restRmssdDeci(List<int> ibiMs) {
  if (ibiMs.length < 6) return 0;
  var sum = 0.0;
  for (var i = 1; i < ibiMs.length; i++) {
    final d = (ibiMs[i] - ibiMs[i - 1]).toDouble();
    sum += d * d;
  }
  final deci = math.sqrt(sum / (ibiMs.length - 1)) * 10;
  if (deci < 1) return 0;
  if (deci > 65535) return 65535;
  return deci.round();
}

int restRrDeci(List<int> series, {int hzNum = 100, int hzDen = 12}) {
  if (series.length < 16 || hzNum <= 0 || hzDen <= 0) return 0;
  var minLag = (2 * hzNum) ~/ hzDen;
  var maxLag = (8 * hzNum) ~/ hzDen;
  if (minLag < 4) minLag = 4;
  if (maxLag < minLag + 2) maxLag = minLag + 8;

  final intervals = <int>[];
  var dc = 0;
  var prev = 0;
  var env = 0;
  var rising = false;
  var dcReady = false;
  var lastPeak = 0;

  for (var i = 0; i < series.length; i++) {
    final sample = series[i];
    if (!dcReady) {
      dc = sample;
      dcReady = true;
      prev = 0;
      continue;
    }
    dc += (sample - dc) ~/ 8;
    final ac = sample - dc;
    if (ac > env) {
      env = ac;
    } else {
      env -= env ~/ 16;
    }
    if (ac > prev && ac > (env ~/ 3) && ac > 4) {
      rising = true;
    } else if (rising && ac < prev) {
      final dt = i - lastPeak;
      rising = false;
      if (lastPeak != 0 &&
          dt >= minLag &&
          dt <= maxLag &&
          intervals.length < 16) {
        intervals.add(dt);
      }
      lastPeak = i;
    }
    prev = ac;
  }
  if (intervals.length < 3) return 0;
  final median = medianOf(intervals.map((v) => v.toDouble()).toList())!.round();
  if (median <= 0) return 0;
  final bpmDeci = (60 * 10 * hzNum) ~/ (median * hzDen);
  if (bpmDeci < 75 || bpmDeci > 300) return 0;
  return bpmDeci;
}

double lsm6dsoTempC(int raw) => 25 + raw / 256.0;

(DateTime, DateTime) nightWindow(DateTime now, SleepSession? lastNight) {
  if (lastNight != null) {
    return (lastNight.start, lastNight.end);
  }
  final end = now;
  return (end.subtract(const Duration(hours: 8)), end);
}

List<TimedValue> inWindow(
  List<TimedValue> series,
  DateTime start,
  DateTime end,
) {
  return series
      .where(
        (sample) =>
            !sample.time.isBefore(start) && !sample.time.isAfter(end),
      )
      .toList();
}

double? overnightMedian(
  List<TimedValue> series,
  DateTime now,
  SleepSession? lastNight,
) {
  final window = nightWindow(now, lastNight);
  return medianOf(
    inWindow(series, window.$1, window.$2).map((s) => s.value).toList(),
  );
}

/// One median per calendar night for the last [days] nights.
List<TimedValue> nightlyMedians(
  List<TimedValue> series,
  DateTime now, {
  int days = 7,
}) {
  final points = <TimedValue>[];
  final today = DateTime(now.year, now.month, now.day);
  for (var ago = days - 1; ago >= 0; ago--) {
    final day = today.subtract(Duration(days: ago));
    final start = day.subtract(const Duration(hours: 8));
    final end = day.add(const Duration(hours: 8));
    final median = medianOf(
      inWindow(series, start, end).map((s) => s.value).toList(),
    );
    if (median != null) {
      points.add(TimedValue(time: day, value: median));
    }
  }
  return points;
}

double? sevenDayBaseline(List<TimedValue> nightly) {
  return medianOf(nightly.map((s) => s.value).toList());
}

/// Higher than baseline is better (HRV).
double scoreVsBaselineHigher(double tonight, double baseline) {
  if (baseline <= 0) return 50;
  return ((tonight / baseline) * 100).clamp(20, 100);
}

/// Lower than baseline is slightly better (RHR, breathing).
double scoreVsBaselineLower(double tonight, double baseline) {
  if (baseline <= 0) return 50;
  return ((2 - tonight / baseline) * 70).clamp(20, 100);
}

/// Small absolute delta is better (skin temp °C).
double scoreAbsDelta(double deltaC) {
  return (100 - deltaC.abs() / 1.5 * 80).clamp(20, 100);
}

List<TimedValue> deltasVsBaseline(List<TimedValue> nightly, double baseline) {
  return [
    for (final point in nightly)
      TimedValue(time: point.time, value: point.value - baseline),
  ];
}

void appendUniqueMinute(List<TimedValue> series, DateTime time, double value) {
  final minute = DateTime(
    time.year,
    time.month,
    time.day,
    time.hour,
    time.minute,
  );
  if (series.isNotEmpty) {
    final last = series.last.time;
    if (last.year == minute.year &&
        last.month == minute.month &&
        last.day == minute.day &&
        last.hour == minute.hour &&
        last.minute == minute.minute) {
      series[series.length - 1] = TimedValue(time: minute, value: value);
      return;
    }
  }
  series.add(TimedValue(time: minute, value: value));
}

void pruneSeries(List<TimedValue> series, DateTime cutoff) {
  series.removeWhere((sample) => sample.time.isBefore(cutoff));
}
