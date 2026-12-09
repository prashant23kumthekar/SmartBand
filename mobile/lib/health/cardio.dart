import 'dart:math' as math;

import 'package:smartband_companion/health/profile.dart';
import 'package:smartband_companion/health/workouts.dart';

const cardioFormulaVersion = 'cardio_v1.0';
const strainFormulaVersion = 'strain_v1.0';

/// Default % of max HR. Inclusive lower bound, exclusive upper except Z5.
const defaultZoneBounds = <HrZone, (double, double)>{
  HrZone.z1: (0.50, 0.60),
  HrZone.z2: (0.60, 0.70),
  HrZone.z3: (0.70, 0.80),
  HrZone.z4: (0.80, 0.90),
  HrZone.z5: (0.90, 1.20),
};

enum HrZone { z1, z2, z3, z4, z5 }

class MinuteSample {
  MinuteSample({
    required this.time,
    required this.bpm,
    this.artifact = false,
    this.workoutTypeId,
    this.rest = false,
  });

  final DateTime time;
  final int bpm;
  final bool artifact;
  final String? workoutTypeId;
  final bool rest;

  Map<String, Object?> toJson() => {
        't': time.toIso8601String(),
        'bpm': bpm,
        'artifact': artifact,
        'type': workoutTypeId,
        'rest': rest,
      };

  static MinuteSample fromJson(Map<String, dynamic> json) {
    return MinuteSample(
      time: DateTime.parse(json['t'] as String),
      bpm: json['bpm'] as int,
      artifact: json['artifact'] as bool? ?? false,
      workoutTypeId: json['type'] as String?,
      rest: json['rest'] as bool? ?? false,
    );
  }
}

bool isArtifactBpm(int bpm) => bpm < 30 || bpm > 220;

HrZone? zoneForFraction(double fractionOfMax) {
  for (final entry in defaultZoneBounds.entries) {
    final lo = entry.value.$1;
    final hi = entry.value.$2;
    if (fractionOfMax >= lo && fractionOfMax < hi) return entry.key;
    if (entry.key == HrZone.z5 && fractionOfMax >= lo) return entry.key;
  }
  return null;
}

/// Banister TRIMP for one minute: HRR × 0.64 × e^(k × HRR) × type weight.
double minuteLoad({
  required int bpm,
  required int restHr,
  required int maxHr,
  required double trimpK,
  double typeWeight = 1,
}) {
  if (isArtifactBpm(bpm) || maxHr <= restHr) return 0;
  final hrr = ((bpm - restHr) / (maxHr - restHr)).clamp(0.0, 1.5);
  if (hrr <= 0) return 0;
  return typeWeight * hrr * 0.64 * math.exp(trimpK * hrr);
}

/// Strain is a fixed mapping of daily Cardio Load onto 0–21.
double strainFromLoad(double dailyLoad) {
  return (21 * (1 - math.exp(-dailyLoad / 45))).clamp(0, 21);
}

class DayCardio {
  DayCardio({
    required this.day,
    required this.load,
    required this.strain,
    required this.zoneMinutes,
    required this.activeMinutes,
    required this.excludedMinutes,
    required this.excludedNote,
    required this.formulaVersion,
    required this.strainVersion,
    List<double>? hourlyLoad,
  }) : hourlyLoad = hourlyLoad ?? List<double>.filled(24, 0);

  final DateTime day;
  final double load;
  final double strain;
  final Map<HrZone, int> zoneMinutes;
  final int activeMinutes;
  final int excludedMinutes;
  final String? excludedNote;
  final String formulaVersion;
  final String strainVersion;
  final List<double> hourlyLoad;

  int get zoneMinuteSum =>
      zoneMinutes.values.fold(0, (sum, value) => sum + value);
}

class CardioSummary {
  CardioSummary({
    required this.today,
    required this.weeklyLoad,
    required this.avg7,
    required this.avg28,
    required this.acwr,
    required this.targetLow,
    required this.targetHigh,
    required this.weekZoneMinutes,
    required this.trend7,
    required this.trend28,
    required this.trend90,
  });

  final DayCardio today;
  final double weeklyLoad;
  final double avg7;
  final double avg28;
  final double? acwr;
  final double targetLow;
  final double targetHigh;
  final Map<HrZone, int> weekZoneMinutes;
  final List<(DateTime, double)> trend7;
  final List<(DateTime, double)> trend28;
  final List<(DateTime, double)> trend90;

  String get acwrBand {
    final value = acwr;
    if (value == null) return 'not enough days';
    if (value < 0.8) return 'detraining';
    if (value <= 1.3) return 'sustainable';
    if (value > 1.5) return 'rapid increase';
    return 'elevated';
  }
}

int? credibleObservedMax(List<MinuteSample> samples, DateTime now) {
  final cutoff = now.subtract(const Duration(days: 90));
  final counts = <int, int>{};
  for (final sample in samples) {
    if (sample.time.isBefore(cutoff) || isArtifactBpm(sample.bpm)) continue;
    if (sample.bpm < 120) continue;
    counts[sample.bpm] = (counts[sample.bpm] ?? 0) + 1;
  }
  final repeated = counts.entries.where((entry) => entry.value >= 2);
  if (repeated.isEmpty) return null;
  return repeated.map((entry) => entry.key).reduce(math.max);
}

int restingHrBaseline(List<MinuteSample> samples, DateTime now) {
  final cutoff = now.subtract(const Duration(days: 7));
  final resting = samples
      .where(
        (sample) =>
            sample.rest &&
            !sample.time.isBefore(cutoff) &&
            !isArtifactBpm(sample.bpm),
      )
      .map((sample) => sample.bpm)
      .toList()
    ..sort();
  if (resting.isEmpty) return restingHr(samples, now);
  return resting[resting.length ~/ 2];
}

int restingHr(List<MinuteSample> samples, DateTime now) {
  final cutoff = now.subtract(const Duration(days: 14));
  final resting = samples
      .where(
        (sample) =>
            !sample.time.isBefore(cutoff) &&
            !isArtifactBpm(sample.bpm) &&
            sample.bpm < 90 &&
            (sample.time.hour < 8 || sample.time.hour >= 22),
      )
      .map((sample) => sample.bpm)
      .toList()
    ..sort();
  if (resting.isEmpty) return 60;
  return resting[resting.length ~/ 2];
}

DayCardio computeDay({
  required DateTime day,
  required List<MinuteSample> samples,
  required UserProfile profile,
  required WorkoutCatalog catalog,
  int? maxHr,
  int? restHr,
}) {
  final start = DateTime(day.year, day.month, day.day);
  final end = start.add(const Duration(days: 1));
  final resolvedMax = maxHr ?? profile.resolvedMaxHr(null);
  final resolvedRest = restHr ?? 60;
  var load = 0.0;
  var excluded = 0;
  var considered = 0;
  final zones = {for (final zone in HrZone.values) zone: 0};
  final hourly = List<double>.filled(24, 0);

  for (final sample in samples) {
    if (sample.time.isBefore(start) || !sample.time.isBefore(end)) continue;
    considered++;
    if (sample.artifact || isArtifactBpm(sample.bpm)) {
      excluded++;
      continue;
    }
    final weight = catalog.weightFor(sample.workoutTypeId);
    final added = minuteLoad(
      bpm: sample.bpm,
      restHr: resolvedRest,
      maxHr: resolvedMax,
      trimpK: profile.trimpK,
      typeWeight: weight,
    );
    load += added;
    hourly[sample.time.hour] += added;
    final zone = zoneForFraction(sample.bpm / resolvedMax);
    if (zone != null) {
      zones[zone] = zones[zone]! + 1;
    }
  }

  final active = zones.values.fold(0, (sum, value) => sum + value);
  String? note;
  if (considered > 0 && excluded / considered > 0.10) {
    note = 'More than 10% of this day\'s samples were excluded as artifacts.';
  }

  return DayCardio(
    day: start,
    load: load,
    strain: strainFromLoad(load),
    zoneMinutes: zones,
    activeMinutes: active,
    excludedMinutes: excluded,
    excludedNote: note,
    formulaVersion: cardioFormulaVersion,
    strainVersion: strainFormulaVersion,
    hourlyLoad: hourly,
  );
}

CardioSummary summarizeCardio({
  required DateTime now,
  required List<MinuteSample> samples,
  required UserProfile profile,
  required WorkoutCatalog catalog,
}) {
  final observed = credibleObservedMax(samples, now);
  final maxHr = profile.resolvedMaxHr(observed);
  final rest = restingHrBaseline(samples, now);
  final today = DateTime(now.year, now.month, now.day);

  DayCardio dayAt(int daysAgo) {
    return computeDay(
      day: today.subtract(Duration(days: daysAgo)),
      samples: samples,
      profile: profile,
      catalog: catalog,
      maxHr: maxHr,
      restHr: rest,
    );
  }

  List<(DateTime, double)> trend(int days) => [
        for (var i = days - 1; i >= 0; i--)
          (today.subtract(Duration(days: i)), dayAt(i).load),
      ];

  final last7 = [for (var i = 0; i < 7; i++) dayAt(i)];
  final last28 = [for (var i = 0; i < 28; i++) dayAt(i)];
  final avg7 = last7.fold(0.0, (sum, day) => sum + day.load) / 7;
  final avg28 = last28.fold(0.0, (sum, day) => sum + day.load) / 28;
  double? acwr;
  if (avg28 > 0.01) acwr = avg7 / avg28;

  final weekZones = {for (final zone in HrZone.values) zone: 0};
  for (final day in last7) {
    for (final zone in HrZone.values) {
      weekZones[zone] = weekZones[zone]! + day.zoneMinutes[zone]!;
    }
  }

  return CardioSummary(
    today: last7.first,
    weeklyLoad: last7.fold(0.0, (sum, day) => sum + day.load),
    avg7: avg7,
    avg28: avg28,
    acwr: acwr,
    targetLow: avg28 * 0.8,
    targetHigh: avg28 * 1.3,
    weekZoneMinutes: weekZones,
    trend7: trend(7),
    trend28: trend(28),
    trend90: trend(90),
  );
}
