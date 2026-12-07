import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:smartband_companion/health/alarm.dart';
import 'package:smartband_companion/health/cardio.dart';
import 'package:smartband_companion/health/irregular.dart';
import 'package:smartband_companion/health/profile.dart';
import 'package:smartband_companion/health/sleep.dart';
import 'package:smartband_companion/health/coach.dart';
import 'package:smartband_companion/health/store.dart';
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

  test('every workout type has a wearable code fallback', () {
    for (final type in catalog().types) {
      expect(type.wearableCode, isNotEmpty);
    }
  });
}
