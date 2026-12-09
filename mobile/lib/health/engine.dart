import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';
import 'package:shared_preferences/shared_preferences.dart';
import 'package:smartband_companion/band_controller.dart';
import 'package:smartband_companion/health/alarm.dart';
import 'package:smartband_companion/health/cardio.dart';
import 'package:smartband_companion/health/irregular.dart';
import 'package:smartband_companion/health/profile.dart';
import 'package:smartband_companion/health/recovery.dart';
import 'package:smartband_companion/health/sleep.dart';
import 'package:smartband_companion/health/store.dart';
import 'package:smartband_companion/health/vitals.dart';
import 'package:smartband_companion/health/workouts.dart';
import 'package:smartband_companion/models.dart';

class HealthEngine extends ChangeNotifier {
  HealthEngine({
    required this.band,
    required this.catalog,
    this.preview = false,
    HealthSnapshot? snapshot,
  }) : snapshot = snapshot ?? HealthSnapshot() {
    band.addListener(_onBand);
  }

  static const _prefsKey = 'smartband.health.v1';

  final BandController band;
  final WorkoutCatalog catalog;
  final bool preview;
  HealthSnapshot snapshot;
  DateTime Function() clock = DateTime.now;

  CardioSummary? cardio;
  RecoveryScore? recovery;
  SleepScore? sleepScore;
  SleepSession? lastNight;
  String? profileNotice;
  bool alarmFiring = false;
  bool dimScreen = false;
  int alarmRepeats = 0;

  AlarmSettings get alarm => snapshot.alarm;

  DateTime? _lastMinute;
  DateTime? _stillSince;
  DateTime? _movingSince;
  DateTime? _elevatedSince;
  final List<int> _restingWindow = [];
  Timer? _alarmTimer;
  Timer? _alarmRepeatTimer;

  static Future<WorkoutCatalog> loadCatalog() async {
    final raw = await rootBundle.loadString('assets/workout_types.json');
    return WorkoutCatalog.parse(raw);
  }

  static Future<HealthEngine> start(BandController band) async {
    final catalog = await loadCatalog();
    final engine = HealthEngine(band: band, catalog: catalog);
    await engine._restore();
    engine.recompute();
    return engine;
  }

  factory HealthEngine.preview(BandController band, WorkoutCatalog catalog) {
    final now = DateTime.now();
    final samples = <MinuteSample>[];
    for (var day = 40; day >= 0; day--) {
      final base = DateTime(now.year, now.month, now.day)
          .subtract(Duration(days: day));
      for (var minute = 0; minute < 45; minute++) {
        samples.add(
          MinuteSample(
            time: base.add(Duration(hours: 7, minutes: minute)),
            bpm: 118 + (minute % 6),
            workoutTypeId: 'outdoor_run',
          ),
        );
      }
      for (var minute = 0; minute < 20; minute++) {
        samples.add(
          MinuteSample(
            time: base.add(Duration(hours: 2, minutes: minute)),
            bpm: 54,
            rest: true,
          ),
        );
      }
    }
    final nightEnd = DateTime(now.year, now.month, now.day, 7, 12);
    final nightStart = nightEnd.subtract(const Duration(hours: 7, minutes: 20));
    final sleep = SleepSession(
      id: 'preview-sleep',
      start: nightStart,
      end: nightEnd,
      nap: false,
      phoneOnly: false,
      stages: typicalNightStages(nightStart, nightEnd),
    );
    final workout = WorkoutSession(
      id: 'preview-run',
      typeId: 'outdoor_run',
      start: DateTime(now.year, now.month, now.day, 7, 0),
      end: DateTime(now.year, now.month, now.day, 7, 45),
      source: WorkoutSource.auto,
      confidence: 0.92,
      confirmed: true,
    );
    final engine = HealthEngine(
      band: band,
      catalog: catalog,
      preview: true,
      snapshot: HealthSnapshot(
        samples: samples,
        sleeps: [sleep],
        workouts: [workout],
        profile: UserProfile(age: 32, sleepNeedMinutes: 480),
        hrv: [
          for (var day = 6; day >= 0; day--)
            for (var minute = 0; minute < 8; minute++)
              TimedValue(
                time: nightStart
                    .subtract(Duration(days: day))
                    .add(Duration(minutes: minute * 12)),
                value: 42 + (6 - day) * 1.5 + minute * 0.4,
              ),
        ],
        rhr: [
          for (var day = 6; day >= 0; day--)
            for (var minute = 0; minute < 8; minute++)
              TimedValue(
                time: nightStart
                    .subtract(Duration(days: day))
                    .add(Duration(minutes: minute * 12)),
                value: 54 + day * 0.3,
              ),
        ],
        rr: [
          for (var day = 6; day >= 0; day--)
            for (var minute = 0; minute < 8; minute++)
              TimedValue(
                time: nightStart
                    .subtract(Duration(days: day))
                    .add(Duration(minutes: minute * 12)),
                value: 14.2 + day * 0.1,
              ),
        ],
        skinTemp: [
          for (var day = 6; day >= 0; day--)
            for (var minute = 0; minute < 8; minute++)
              TimedValue(
                time: nightStart
                    .subtract(Duration(days: day))
                    .add(Duration(minutes: minute * 12)),
                value: 32.4 + day * 0.05,
              ),
        ],
      ),
    );
    engine.recompute();
    return engine;
  }

  List<WorkoutSession> get pendingConfirms {
    final now = clock();
    return snapshot.workouts
        .where(
          (session) =>
              !session.rejected &&
              !session.confirmed &&
              !session.locked &&
              session.source == WorkoutSource.suggested &&
              now.difference(session.end) <
                  Duration(hours: catalog.confirmHours),
        )
        .toList();
  }

  List<PulseEpisode> get unackedEpisodes =>
      snapshot.episodes.where((episode) => !episode.acknowledged).toList();

  Future<void> _restore() async {
    if (preview) return;
    final prefs = await SharedPreferences.getInstance();
    snapshot = HealthSnapshot.decode(prefs.getString(_prefsKey));
  }

  Future<void> _persist() async {
    if (preview) return;
    final prefs = await SharedPreferences.getInstance();
    await prefs.setString(_prefsKey, snapshot.encode());
  }

  void recompute() {
    final now = clock();
    _prune(now);
    lockExpiredWorkouts(snapshot.workouts, now);
    cardio = summarizeCardio(
      now: now,
      samples: snapshot.samples,
      profile: snapshot.profile,
      catalog: catalog,
    );
    final nights = snapshot.sleeps.where((session) => !session.nap).toList()
      ..sort((a, b) => b.end.compareTo(a.end));
    lastNight = nights.isEmpty ? null : nights.first;
    sleepScore = lastNight == null
        ? null
        : scoreSleep(
            session: lastNight!,
            profile: snapshot.profile,
            recentNights: nights.take(7).toList(),
          );
    final rest = overnightMedian(snapshot.rhr, now, lastNight)?.round() ??
        lastNightResting(snapshot.samples, now);
    final rhrBase = sevenDayBaseline(nightlyMedians(snapshot.rhr, now)) ??
        restingHrBaseline(snapshot.samples, now).toDouble();
    final hrv = overnightMedian(snapshot.hrv, now, lastNight);
    final hrvBase = sevenDayBaseline(nightlyMedians(snapshot.hrv, now));
    final rr = overnightMedian(snapshot.rr, now, lastNight);
    final rrBase = sevenDayBaseline(nightlyMedians(snapshot.rr, now));
    final temp = overnightMedian(snapshot.skinTemp, now, lastNight);
    final tempBase = sevenDayBaseline(nightlyMedians(snapshot.skinTemp, now));
    recovery = scoreRecovery(
      restingHr: rest,
      baselineRestingHr: rhrBase.round(),
      lastNight: sleepScore,
      hrvMs: hrv,
      hrvBaseline: hrvBase,
      respiratoryRate: rr,
      rrBaseline: rrBase,
      skinTempDelta: temp != null && tempBase != null ? temp - tempBase : null,
    );
    _scheduleAlarm();
    notifyListeners();
  }

  void _prune(DateTime now) {
    final cutoff = now.subtract(const Duration(days: 90));
    snapshot.samples.removeWhere((sample) => sample.time.isBefore(cutoff));
    pruneSeries(snapshot.hrv, cutoff);
    pruneSeries(snapshot.rhr, cutoff);
    pruneSeries(snapshot.rr, cutoff);
    pruneSeries(snapshot.skinTemp, cutoff);
  }

  Future<void> updateProfile(UserProfile profile) async {
    snapshot.profile = profile;
    profileNotice =
        'Recalculating the last 90 days after age or max HR changed.';
    snapshot.audit.add('${clock().toIso8601String()} profile updated');
    recompute();
    await _persist();
  }

  Future<void> updateAlarm(AlarmSettings alarm) async {
    snapshot.alarm = alarm;
    recompute();
    await _persist();
  }

  Future<void> addManualWorkout({
    required String typeId,
    required DateTime start,
    required Duration duration,
    int intensity = 3,
    String? notes,
  }) async {
    final session = WorkoutSession(
      id: 'w-${start.millisecondsSinceEpoch}',
      typeId: typeId,
      start: start,
      end: start.add(duration),
      source: WorkoutSource.manual,
      confidence: 1,
      confirmed: true,
      intensity: intensity.clamp(1, 5),
      notes: notes,
    );
    snapshot.workouts.add(session);
    _tagMinutes(session);
    snapshot.workouts = mergeSessions(
      snapshot.workouts,
      mergeGap: Duration(minutes: catalog.mergeGapMinutes),
      pauseSplit: Duration(minutes: catalog.pauseSplitMinutes),
    );
    recompute();
    await _persist();
  }

  WorkoutSession? _workout(String id) {
    for (final session in snapshot.workouts) {
      if (session.id == id) return session;
    }
    return null;
  }

  SleepSession? _sleep(String id) {
    for (final session in snapshot.sleeps) {
      if (session.id == id) return session;
    }
    return null;
  }

  PulseEpisode? _episode(String id) {
    for (final episode in snapshot.episodes) {
      if (episode.id == id) return episode;
    }
    return null;
  }

  Future<void> confirmWorkout(String id, {String? typeId}) async {
    final session = _workout(id);
    if (session == null) return;
    if (typeId != null && typeId != session.typeId) {
      snapshot.corrections.add(
        ClassifierCorrection(
          fromType: session.typeId,
          toType: typeId,
          at: clock(),
        ),
      );
      snapshot.audit.add(
        '${clock().toIso8601String()} classifier ${session.typeId} -> $typeId',
      );
      session.typeId = typeId;
    }
    session.confirmed = true;
    session.source = WorkoutSource.auto;
    _tagMinutes(session);
    recompute();
    await _persist();
  }

  Future<void> editWorkout(String id, DateTime start, DateTime end) async {
    final session = _workout(id);
    if (session == null) return;
    session.start = start;
    session.end = end;
    _tagMinutes(session);
    recompute();
    await _persist();
  }

  Future<void> rejectWorkout(String id) async {
    final session = _workout(id);
    if (session == null) return;
    session.rejected = true;
    snapshot.audit.add('${clock().toIso8601String()} workout $id rejected');
    recompute();
    await _persist();
  }

  Future<void> editSleep(String id, DateTime start, DateTime end) async {
    final session = _sleep(id);
    if (session == null) return;
    session.originalStart ??= session.start;
    session.originalEnd ??= session.end;
    session.start = start;
    session.end = end;
    session.edited = true;
    snapshot.audit.add(
      '${clock().toIso8601String()} sleep $id edited '
      '${session.originalStart}–${session.originalEnd} -> $start–$end',
    );
    recompute();
    await _persist();
  }

  Future<void> setIrregularOptIn(bool enabled) async {
    if (enabled && snapshot.profile.age < irregularMinAge) {
      profileNotice =
          'This notice is not available under age $irregularMinAge for this market.';
      notifyListeners();
      return;
    }
    snapshot.profile.irregularPulseOptIn = enabled;
    snapshot.audit.add('${clock().toIso8601String()} irregular opt-in $enabled');
    notifyListeners();
    await _persist();
  }

  Future<void> acknowledgeEpisode(String id) async {
    final episode = _episode(id);
    if (episode == null) return;
    episode.acknowledged = true;
    episode.acknowledgedAt = clock();
    snapshot.audit.add('${clock().toIso8601String()} pulse $id acknowledged');
    notifyListeners();
    await _persist();
  }

  Future<void> deleteEpisode(String id) async {
    snapshot.episodes.removeWhere((episode) => episode.id == id);
    snapshot.audit.add('${clock().toIso8601String()} pulse $id deleted');
    notifyListeners();
    await _persist();
  }

  void dismissAlarm() {
    _alarmRepeatTimer?.cancel();
    alarmFiring = false;
    dimScreen = false;
    alarmRepeats = 0;
    notifyListeners();
  }

  void snoozeAlarm() {
    final minutes = snapshot.alarm.snoozeMinutes;
    dismissAlarm();
    if (minutes == null || minutes <= 0) return;
    _alarmTimer?.cancel();
    _alarmTimer = Timer(Duration(minutes: minutes), _fireAlarm);
  }

  void _tagMinutes(WorkoutSession session) {
    snapshot.samples = [
      for (final sample in snapshot.samples)
        if (!sample.time.isBefore(session.start) &&
            sample.time.isBefore(session.end))
          MinuteSample(
            time: sample.time,
            bpm: sample.bpm,
            artifact: sample.artifact,
            workoutTypeId: session.typeId,
            rest: sample.rest,
          )
        else
          sample,
    ];
  }

  void _onBand() {
    if (preview) return;
    final now = clock();
    final bpm = band.metrics.heartRate;
    final moving = band.metrics.moving;
    _ingestVitals(now);
    if (bpm != null) {
      _ingestHr(now, bpm, moving == true, rest: band.metrics.rhrBpm != null);
    } else {
      recompute();
    }
    if (moving == true) {
      _stillSince = null;
      _movingSince ??= now;
    } else if (moving == false) {
      _movingSince = null;
      _stillSince ??= now;
    }
    _updateSleep(now, moving, bpm);
    _updateWorkout(now, moving, bpm);
  }

  void _ingestVitals(DateTime now) {
    final hrv = band.metrics.hrvRmssdMs;
    final rhr = band.metrics.rhrBpm;
    final rr = band.metrics.respiratoryRate;
    final temp = band.metrics.skinTempC;
    var changed = false;
    if (hrv != null) {
      appendUniqueMinute(snapshot.hrv, now, hrv);
      changed = true;
    }
    if (rhr != null) {
      appendUniqueMinute(snapshot.rhr, now, rhr.toDouble());
      changed = true;
    }
    if (rr != null) {
      appendUniqueMinute(snapshot.rr, now, rr);
      changed = true;
    }
    if (temp != null) {
      appendUniqueMinute(snapshot.skinTemp, now, temp);
      changed = true;
    }
    if (changed) unawaited(_persist());
  }

  void _ingestHr(DateTime now, int bpm, bool moving, {bool rest = false}) {
    final minute = DateTime(now.year, now.month, now.day, now.hour, now.minute);
    if (_lastMinute == minute && snapshot.samples.isNotEmpty) {
      snapshot.samples[snapshot.samples.length - 1] = MinuteSample(
        time: minute,
        bpm: bpm,
        artifact: isArtifactBpm(bpm),
        workoutTypeId: snapshot.samples.last.workoutTypeId,
        rest: rest || snapshot.samples.last.rest,
      );
    } else {
      snapshot.samples.add(
        MinuteSample(
          time: minute,
          bpm: bpm,
          artifact: isArtifactBpm(bpm),
          rest: rest,
        ),
      );
      _lastMinute = minute;
      unawaited(_persist());
    }
    if (!moving && bpm < 90 && !isArtifactBpm(bpm)) {
      _restingWindow.add(bpm);
      if (_restingWindow.length > 24) {
        _restingWindow.removeAt(0);
      }
      _maybePulse(now);
    } else {
      _restingWindow.clear();
    }
    recompute();
  }

  void _maybePulse(DateTime now) {
    if (!snapshot.profile.irregularPulseOptIn) return;
    if (snapshot.profile.age < irregularMinAge) return;
    final episode = detectIrregularPulse(
      restingBpms: _restingWindow,
      start: now.subtract(Duration(minutes: _restingWindow.length)),
      end: now,
      device: band.deviceName,
    );
    if (episode == null) return;
    final recent = snapshot.episodes.where(
      (item) => now.difference(item.start) < const Duration(hours: 2),
    );
    if (recent.isNotEmpty) return;
    snapshot.episodes.add(episode);
    snapshot.audit.add('${now.toIso8601String()} pulse episode ${episode.id}');
  }

  void _updateSleep(DateTime now, bool? moving, int? bpm) {
    final quiet = moving == false && (bpm == null || bpm < 78);
    if (quiet) {
      _stillSince ??= now;
      final elapsed = now.difference(_stillSince!);
      final minSleep = Duration(minutes: snapshot.profile.sleepTimerMinMinutes);
      final already = snapshot.sleeps.any(
        (session) =>
            now.difference(session.end) < const Duration(hours: 4) &&
            session.start.isBefore(now),
      );
      if (!already && elapsed >= minSleep) {
        final nap = !isMainSleepWindow(_stillSince!, snapshot.profile);
        final minNap = Duration(minutes: snapshot.profile.napMinMinutes);
        if (nap && elapsed < minNap) return;
        snapshot.sleeps.add(
          SleepSession(
            id: 's-${_stillSince!.millisecondsSinceEpoch}',
            start: _stillSince!,
            end: now,
            nap: nap,
            phoneOnly: true,
          ),
        );
      }
    } else if (snapshot.sleeps.isNotEmpty) {
      final last = snapshot.sleeps.last;
      if (now.difference(last.start) < const Duration(hours: 16) &&
          last.end.isBefore(now) &&
          now.difference(last.end) < const Duration(minutes: 20)) {
        last.end = now;
      }
    }
  }

  void _updateWorkout(DateTime now, bool? moving, int? bpm) {
    final maxHr = snapshot.profile.resolvedMaxHr(
      credibleObservedMax(snapshot.samples, now),
    );
    final elevated = bpm != null && bpm >= (maxHr * 0.5).round();
    if (elevated || moving == true) {
      _elevatedSince ??= now;
    } else {
      if (_elevatedSince != null) {
        _closeWorkout(now);
      }
      _elevatedSince = null;
    }
  }

  void _closeWorkout(DateTime now) {
    final start = _elevatedSince;
    if (start == null) return;
    final elapsed = now.difference(start);
    if (elapsed < Duration(minutes: catalog.minDurationMinutes)) return;
    if (elapsed < const Duration(minutes: 12) &&
        start.hour >= 6 &&
        start.hour <= 22) {
      // Ordinary short movement (stairs, walk to a car) stays out.
      if (elapsed < Duration(minutes: catalog.minDurationMinutes + 5)) return;
    }
    var elevated = 0;
    var count = 0;
    var bpmSum = 0;
    for (final sample in snapshot.samples) {
      if (sample.time.isBefore(start) || sample.time.isAfter(now)) continue;
      count++;
      bpmSum += sample.bpm;
      if (sample.bpm >= 100) elevated++;
    }
    if (count == 0) return;
    final candidate = DetectionCandidate(
      start: start,
      end: now,
      movingShare: 0.6,
      elevatedShare: elevated / count,
      meanBpm: bpmSum / count,
    );
    final bucket = classifyByConfidence(candidate.confidence, catalog);
    final typeId = bucket == 'unknown' ? 'generic' : _guessTypeFromHistory(candidate);
    final source = switch (bucket) {
      'auto' => WorkoutSource.auto,
      'confirm' => WorkoutSource.suggested,
      _ => WorkoutSource.unknown,
    };
    final session = WorkoutSession(
      id: 'w-${start.millisecondsSinceEpoch}',
      typeId: typeId,
      start: start,
      end: now,
      source: source,
      confidence: candidate.confidence,
      confirmed: source == WorkoutSource.auto,
    );
    snapshot.workouts.add(session);
    snapshot.workouts = mergeSessions(
      snapshot.workouts,
      mergeGap: Duration(minutes: catalog.mergeGapMinutes),
      pauseSplit: Duration(minutes: catalog.pauseSplitMinutes),
    );
    if (session.confirmed) _tagMinutes(session);
  }

  String _guessTypeFromHistory(DetectionCandidate candidate) {
    if (snapshot.corrections.isNotEmpty) {
      return snapshot.corrections.last.toType;
    }
    if (candidate.meanBpm > 145) return 'hiit';
    if (candidate.meanBpm > 125) return 'outdoor_run';
    if (candidate.meanBpm > 105) return 'walk';
    return 'generic';
  }

  void _scheduleAlarm() {
    _alarmTimer?.cancel();
    final alarm = snapshot.alarm;
    if (!alarm.enabled || preview) return;
    final now = clock();
    if (!alarm.weekdays.contains(now.weekday)) return;
    final window = alarm.windowFor(now);
    final last = lastNight;
    final shortSleep = last != null &&
        last.timeAsleep < const Duration(hours: 3) &&
        last.nightDay == DateTime(now.year, now.month, now.day);
    if (shortSleep) {
      profileNotice =
          'Last night was under 3 hours. The alarm will not fire earlier than the end of the window.';
    }
    final fireAt = alarmFireTime(
      window: window,
      now: now,
      stage: StageHint.unknown,
      userAwakeAndActive: band.metrics.moving == true,
      stageAge: const Duration(minutes: 5),
    );
    final delay = fireAt.difference(now);
    if (delay.isNegative) return;
    _alarmTimer = Timer(delay, _fireAlarm);
  }

  void _fireAlarm() {
    alarmFiring = true;
    dimScreen = snapshot.alarm.dimScreen;
    alarmRepeats = 1;
    _pulseHaptic();
    _alarmRepeatTimer?.cancel();
    _alarmRepeatTimer = Timer.periodic(const Duration(minutes: 5), (timer) {
      if (!alarmFiring || alarmRepeats >= 3) {
        timer.cancel();
        return;
      }
      alarmRepeats++;
      _pulseHaptic();
      notifyListeners();
    });
    notifyListeners();
  }

  void _pulseHaptic() {
    switch (snapshot.alarm.strength) {
      case VibrationStrength.gentle:
        HapticFeedback.lightImpact();
      case VibrationStrength.medium:
        HapticFeedback.mediumImpact();
      case VibrationStrength.strong:
        HapticFeedback.heavyImpact();
    }
  }

  @override
  void dispose() {
    band.removeListener(_onBand);
    _alarmTimer?.cancel();
    _alarmRepeatTimer?.cancel();
    super.dispose();
  }
}
