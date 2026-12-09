import 'dart:convert';

import 'package:smartband_companion/health/alarm.dart';
import 'package:smartband_companion/health/cardio.dart';
import 'package:smartband_companion/health/irregular.dart';
import 'package:smartband_companion/health/profile.dart';
import 'package:smartband_companion/health/sleep.dart';
import 'package:smartband_companion/health/vitals.dart';
import 'package:smartband_companion/health/workouts.dart';

class HealthSnapshot {
  HealthSnapshot({
    UserProfile? profile,
    AlarmSettings? alarm,
    List<MinuteSample>? samples,
    List<WorkoutSession>? workouts,
    List<SleepSession>? sleeps,
    List<PulseEpisode>? episodes,
    List<ClassifierCorrection>? corrections,
    List<TimedValue>? hrv,
    List<TimedValue>? rhr,
    List<TimedValue>? rr,
    List<TimedValue>? skinTemp,
    List<String>? audit,
    this.recalcNotice,
  })  : profile = profile ?? UserProfile(),
        alarm = alarm ?? AlarmSettings(),
        samples = samples ?? [],
        workouts = workouts ?? [],
        sleeps = sleeps ?? [],
        episodes = episodes ?? [],
        corrections = corrections ?? [],
        hrv = hrv ?? [],
        rhr = rhr ?? [],
        rr = rr ?? [],
        skinTemp = skinTemp ?? [],
        audit = audit ?? [];

  UserProfile profile;
  AlarmSettings alarm;
  List<MinuteSample> samples;
  List<WorkoutSession> workouts;
  List<SleepSession> sleeps;
  List<PulseEpisode> episodes;
  List<ClassifierCorrection> corrections;
  List<TimedValue> hrv;
  List<TimedValue> rhr;
  List<TimedValue> rr;
  List<TimedValue> skinTemp;
  List<String> audit;
  String? recalcNotice;

  Map<String, Object?> toJson() => {
        'profile': profile.toJson(),
        'alarm': alarm.toJson(),
        'samples': samples.map((sample) => sample.toJson()).toList(),
        'workouts': workouts.map((session) => session.toJson()).toList(),
        'sleeps': sleeps.map((session) => session.toJson()).toList(),
        'episodes': episodes.map((episode) => episode.toJson()).toList(),
        'corrections':
            corrections.map((correction) => correction.toJson()).toList(),
        'hrv': hrv.map((sample) => sample.toJson()).toList(),
        'rhr': rhr.map((sample) => sample.toJson()).toList(),
        'rr': rr.map((sample) => sample.toJson()).toList(),
        'skinTemp': skinTemp.map((sample) => sample.toJson()).toList(),
        'audit': audit,
      };

  static HealthSnapshot fromJson(Map<String, dynamic> json) {
    return HealthSnapshot(
      profile: UserProfile.fromJson(json['profile'] as Map<String, dynamic>?),
      alarm: AlarmSettings.fromJson(json['alarm'] as Map<String, dynamic>?),
      samples: (json['samples'] as List? ?? [])
          .map((item) => MinuteSample.fromJson(item as Map<String, dynamic>))
          .toList(),
      workouts: (json['workouts'] as List? ?? [])
          .map((item) => WorkoutSession.fromJson(item as Map<String, dynamic>))
          .toList(),
      sleeps: (json['sleeps'] as List? ?? [])
          .map((item) => SleepSession.fromJson(item as Map<String, dynamic>))
          .toList(),
      episodes: (json['episodes'] as List? ?? [])
          .map((item) => PulseEpisode.fromJson(item as Map<String, dynamic>))
          .toList(),
      corrections: (json['corrections'] as List? ?? [])
          .map(
            (item) =>
                ClassifierCorrection.fromJson(item as Map<String, dynamic>),
          )
          .toList(),
      hrv: (json['hrv'] as List? ?? [])
          .map((item) => TimedValue.fromJson(item as Map<String, dynamic>))
          .toList(),
      rhr: (json['rhr'] as List? ?? [])
          .map((item) => TimedValue.fromJson(item as Map<String, dynamic>))
          .toList(),
      rr: (json['rr'] as List? ?? [])
          .map((item) => TimedValue.fromJson(item as Map<String, dynamic>))
          .toList(),
      skinTemp: (json['skinTemp'] as List? ?? [])
          .map((item) => TimedValue.fromJson(item as Map<String, dynamic>))
          .toList(),
      audit: (json['audit'] as List?)?.cast<String>() ?? [],
    );
  }

  String encode() => jsonEncode(toJson());

  static HealthSnapshot decode(String? raw) {
    if (raw == null || raw.isEmpty) return HealthSnapshot();
    return HealthSnapshot.fromJson(jsonDecode(raw) as Map<String, dynamic>);
  }
}
