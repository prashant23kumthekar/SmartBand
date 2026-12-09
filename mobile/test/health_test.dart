import 'dart:io';
import 'dart:math' as math;

import 'package:flutter_test/flutter_test.dart';
import 'package:smartband_companion/health/alarm.dart';
import 'package:smartband_companion/health/cardio.dart';
import 'package:smartband_companion/health/irregular.dart';
import 'package:smartband_companion/health/profile.dart';
import 'package:smartband_companion/health/sleep.dart';
import 'package:smartband_companion/health/coach.dart';
import 'package:smartband_companion/health/recovery.dart';
import 'package:smartband_companion/health/store.dart';
import 'package:smartband_companion/health/vitals.dart';
import 'package:smartband_companion/health/workouts.dart';

WorkoutCatalog catalog() {
  return WorkoutCatalog.parse(
    File('assets/workout_types.json').readAsStringSync(),
  );
}

void main() {
  test('workout config lists launch types with versioned weights', () {
    final loaded = catalog();
    expect(loaded.types.length, greaterThanOrEqualTo(40));
    expect(loaded.byId('hiit')!.loadWeight, greaterThan(loaded.byId('yoga')!.loadWeight));
    expect(loaded.byId('generic'), isNotNull);
  });

  test('60-minute Z2 run is deterministic Banister load', () {
    final profile = UserProfile(age: 30, sex: Sex.unspecified);
    final maxHr = profile.resolvedMaxHr(null);
    final rest = 60;
    final z2Bpm = (maxHr * 0.65).round();
    final day = DateTime(2026, 1, 15);
    final samples = [
      for (var minute = 0; minute < 60; minute++)
        MinuteSample(
          time: day.add(Duration(hours: 7, minutes: minute)),
          bpm: z2Bpm,
          workoutTypeId: 'outdoor_run',
        ),
    ];
    final first = computeDay(
      day: day,
      samples: samples,
      profile: profile,
      catalog: catalog(),
      maxHr: maxHr,
      restHr: rest,
    );
    final second = computeDay(
      day: day,
      samples: samples,
      profile: profile,
      catalog: catalog(),
      maxHr: maxHr,
      restHr: rest,
    );
    expect(first.load, second.load);
    expect(first.strain, strainFromLoad(first.load));
    expect(first.strainVersion, strainFormulaVersion);
    expect(first.zoneMinuteSum, first.activeMinutes);
    expect(
      (first.zoneMinuteSum - first.activeMinutes).abs() / (first.activeMinutes == 0 ? 1 : first.activeMinutes),
      lessThan(0.01),
    );
    expect(first.zoneMinutes[HrZone.z2], greaterThan(50));
  });

  test('sleep score reweights when stages are missing', () {
    final night = SleepSession(
      id: 'n1',
      start: DateTime(2026, 1, 15, 23, 0),
      end: DateTime(2026, 1, 16, 7, 0),
      nap: false,
      phoneOnly: true,
    );
    final score = scoreSleep(
      session: night,
      profile: UserProfile(sleepNeedMinutes: 480),
      recentNights: [night],
    );
    expect(score.partial, isTrue);
    expect(score.formulaVersion, sleepFormulaVersion);
    expect(score.total, inInclusiveRange(50, 100));
    expect(night.nightDay.day, 16);
  });

  test('workouts of the same type merge across a short gap', () {
    final a = WorkoutSession(
      id: 'a',
      typeId: 'walk',
      start: DateTime(2026, 1, 1, 8, 0),
      end: DateTime(2026, 1, 1, 8, 20),
      source: WorkoutSource.auto,
      confidence: 0.9,
    );
    final b = WorkoutSession(
      id: 'b',
      typeId: 'walk',
      start: DateTime(2026, 1, 1, 8, 25),
      end: DateTime(2026, 1, 1, 8, 40),
      source: WorkoutSource.auto,
      confidence: 0.9,
    );
    final merged = mergeSessions(
      [a, b],
      mergeGap: const Duration(minutes: 10),
      pauseSplit: const Duration(minutes: 5),
    );
    expect(merged, hasLength(1));
    expect(merged.first.end.minute, 40);
  });

  test('silent alarm never fires in deep sleep before the window ends', () {
    final window = TimeWindow(
      start: DateTime(2026, 1, 1, 6, 30),
      end: DateTime(2026, 1, 1, 7, 0),
    );
    final now = DateTime(2026, 1, 1, 6, 40);
    expect(
      alarmFireTime(
        window: window,
        now: now,
        stage: StageHint.deep,
        userAwakeAndActive: false,
        stageAge: Duration.zero,
      ),
      window.end,
    );
    expect(
      alarmFireTime(
        window: window,
        now: now,
        stage: StageHint.core,
        userAwakeAndActive: false,
        stageAge: Duration.zero,
      ),
      now,
    );
    expect(
      alarmFireTime(
        window: window,
        now: now,
        stage: StageHint.unknown,
        userAwakeAndActive: true,
        stageAge: Duration.zero,
      ),
      window.start,
    );
  });

  test('irregular-pulse copy never diagnoses', () {
    final texts = [
      irregularCopy.notification,
      irregularCopy.notDiagnosis,
      irregularCopy.notMonitored,
      irregularCopy.emergency,
    ];
    for (final text in texts) {
      expect(irregularCopy.usesForbiddenClaim(text), isFalse);
      expect(text.toLowerCase().contains('afib'), isFalse);
    }
    expect(irregularCopy.usesForbiddenClaim('you have AFib'), isTrue);
  });

  test('coach context never includes raw pulse samples', () {
    final snapshot = HealthSnapshot(
      episodes: [
        PulseEpisode(
          id: 'e1',
          start: DateTime(2026, 1, 1, 8),
          end: DateTime(2026, 1, 1, 8, 4),
          minBpm: 52,
          maxBpm: 98,
          confidence: 0.4,
          device: 'band',
          algorithmVersion: 'pulse_v1.0',
        ),
      ],
    );
    final quiet = coachPromptContext(snapshot, userAskedAboutPulse: false);
    expect(quiet.contains('52'), isFalse);
    final asked = coachPromptContext(snapshot, userAskedAboutPulse: true);
    expect(asked.contains('52–98'), isTrue);
    expect(asked.toLowerCase(), contains('discuss with a doctor'));
    expect(irregularCopy.usesForbiddenClaim(asked), isFalse);
  });

  test('suggested workouts lock after 24 hours', () {
    final session = WorkoutSession(
      id: 'late',
      typeId: 'walk',
      start: DateTime(2026, 1, 1, 8),
      end: DateTime(2026, 1, 1, 8, 20),
      source: WorkoutSource.suggested,
      confidence: 0.6,
    );
    lockExpiredWorkouts(
      [session],
      DateTime(2026, 1, 2, 9),
    );
    expect(session.locked, isTrue);
    expect(session.confirmed, isTrue);
  });

  test('RMSSD of a known IBI vector matches the band scale', () {
    final ibi = [800, 810, 790, 805, 795, 815, 800, 790];
    final deci = restRmssdDeci(ibi);
    expect(deci, greaterThan(50));
    expect(deci, lessThan(200));
    expect(restRmssdDeci([800, 800, 800]), 0);
  });

  test('envelope series at 15 breaths per minute yields RR near 15', () {
    const hzNum = 100;
    const hzDen = 12;
    final period = (hzNum / hzDen) / (15 / 60);
    final series = [
      for (var i = 0; i < 360; i++)
        (1000 + 80 * math.sin(2 * math.pi * i / period)).round(),
    ];
    final deci = restRrDeci(series, hzNum: hzNum, hzDen: hzDen);
    expect(deci / 10, closeTo(15, 3));
  });

  test('rest-tagged RHR ignores workout BPM', () {
    final now = DateTime(2026, 1, 16, 10);
    final samples = [
      MinuteSample(time: DateTime(2026, 1, 16, 2), bpm: 52, rest: true),
      MinuteSample(time: DateTime(2026, 1, 16, 2, 5), bpm: 54, rest: true),
      MinuteSample(time: DateTime(2026, 1, 16, 7), bpm: 140, rest: false),
    ];
    expect(lastNightResting(samples, now), 54);
    expect(restingHrBaseline(samples, now), 54);
  });

  test('skin temp overnight delta is tonight minus 7-day baseline', () {
    final now = DateTime(2026, 1, 16, 10);
    final series = [
      for (var day = 6; day >= 1; day--)
        TimedValue(
          time: DateTime(2026, 1, 16).subtract(Duration(days: day, hours: -3)),
          value: 32.0,
        ),
      TimedValue(time: DateTime(2026, 1, 16, 3), value: 32.6),
    ];
    final tonight = overnightMedian(series, now, null);
    final baseline = sevenDayBaseline(nightlyMedians(series, now));
    expect(tonight, closeTo(32.6, 0.05));
    expect(tonight! - baseline!, closeTo(0.6, 0.2));
    expect(scoreAbsDelta(0), 100);
  });

  test('recovery uses rest vitals and stays partial without all four', () {
    final night = SleepSession(
      id: 'n',
      start: DateTime(2026, 1, 15, 23),
      end: DateTime(2026, 1, 16, 7),
      nap: false,
    );
    final sleep = scoreSleep(
      session: night,
      profile: UserProfile(sleepNeedMinutes: 480),
      recentNights: [night],
    );
    final partial = scoreRecovery(
      restingHr: 54,
      baselineRestingHr: 56,
      lastNight: sleep,
      hrvMs: 40,
      hrvBaseline: 38,
    );
    expect(partial.partial, isTrue);
    final full = scoreRecovery(
      restingHr: 54,
      baselineRestingHr: 56,
      lastNight: sleep,
      hrvMs: 40,
      hrvBaseline: 38,
      respiratoryRate: 14,
      rrBaseline: 14.2,
      skinTempDelta: 0.1,
    );
    expect(full.hrvMs, 40);
    expect(full.respiratoryRate, 14);
    expect(full.skinTempDelta, 0.1);
  });

  test('every workout type has a wearable code fallback', () {
    for (final type in catalog().types) {
      expect(type.wearableCode, isNotEmpty);
    }
  });
}
