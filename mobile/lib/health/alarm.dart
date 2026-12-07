enum VibrationStrength { gentle, medium, strong }

class AlarmSettings {
  AlarmSettings({
    this.enabled = false,
    this.targetMinute = 7 * 60,
    this.windowMinutes = 30,
    List<int>? weekdays,
    this.strength = VibrationStrength.medium,
    this.snoozeMinutes = 10,
    this.dimScreen = false,
  }) : weekdays = weekdays ?? [1, 2, 3, 4, 5];

  bool enabled;
  int targetMinute;
  int windowMinutes;
  List<int> weekdays;
  VibrationStrength strength;
  int? snoozeMinutes;
  bool dimScreen;

  TimeWindow windowFor(DateTime day) {
    final target = DateTime(
      day.year,
      day.month,
      day.day,
      targetMinute ~/ 60,
      targetMinute % 60,
    );
    final start = target.subtract(Duration(minutes: windowMinutes));
    return TimeWindow(start: start, end: target);
  }

  Map<String, Object?> toJson() => {
        'enabled': enabled,
        'targetMinute': targetMinute,
        'windowMinutes': windowMinutes,
        'weekdays': weekdays,
        'strength': strength.name,
        'snoozeMinutes': snoozeMinutes,
        'dimScreen': dimScreen,
      };

  static AlarmSettings fromJson(Map<String, dynamic>? json) {
    if (json == null) return AlarmSettings();
    return AlarmSettings(
      enabled: json['enabled'] as bool? ?? false,
      targetMinute: json['targetMinute'] as int? ?? 7 * 60,
      windowMinutes: json['windowMinutes'] as int? ?? 30,
      weekdays: (json['weekdays'] as List?)?.cast<int>() ?? [1, 2, 3, 4, 5],
      strength: VibrationStrength.values.firstWhere(
        (value) => value.name == json['strength'],
        orElse: () => VibrationStrength.medium,
      ),
      snoozeMinutes: json['snoozeMinutes'] as int?,
      dimScreen: json['dimScreen'] as bool? ?? false,
    );
  }
}

class TimeWindow {
  TimeWindow({required this.start, required this.end});
  final DateTime start;
  final DateTime end;
}

enum StageHint { awake, rem, core, deep, unknown }

/// Light-sleep trigger, else guaranteed time at the window end. Never Deep
/// unless the window is over. No sound.
DateTime alarmFireTime({
  required TimeWindow window,
  required DateTime now,
  required StageHint stage,
  required bool userAwakeAndActive,
  required Duration stageAge,
}) {
  if (now.isAfter(window.end) || now.isAtSameMomentAs(window.end)) {
    return window.end;
  }
  if (now.isBefore(window.start)) {
    return window.end;
  }
  if (userAwakeAndActive) return window.start;
  if (stageAge > const Duration(seconds: 60)) return window.end;
  switch (stage) {
    case StageHint.core:
    case StageHint.rem:
    case StageHint.awake:
      return now;
    case StageHint.deep:
    case StageHint.unknown:
      return window.end;
  }
}

String clockLabel(int minuteOfDay) {
  final hour = minuteOfDay ~/ 60;
  final minute = minuteOfDay % 60;
  final suffix = hour >= 12 ? 'PM' : 'AM';
  final shown = hour % 12 == 0 ? 12 : hour % 12;
  return '$shown:${minute.toString().padLeft(2, '0')} $suffix';
}
