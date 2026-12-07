class UserProfile {
  UserProfile({
    this.age = 30,
    this.sex = Sex.unspecified,
    this.maxHrOverride,
    this.sleepNeedMinutes = 480,
    this.targetBedMinute = 23 * 60,
    this.targetWakeMinute = 7 * 60,
    this.irregularPulseOptIn = false,
    this.sleepTimerMinMinutes = 30,
    this.napMinMinutes = 20,
    this.workoutMinMinutes = 10,
  });

  int age;
  Sex sex;
  int? maxHrOverride;
  int sleepNeedMinutes;
  int targetBedMinute;
  int targetWakeMinute;
  bool irregularPulseOptIn;
  int sleepTimerMinMinutes;
  int napMinMinutes;
  int workoutMinMinutes;

  /// Tanaka formula. Replaced by a credible 90-day observed max when higher.
  static double tanakaMaxHr(int age) => 208 - 0.7 * age;

  int resolvedMaxHr(int? observedCredible) {
    final estimate = tanakaMaxHr(age).round();
    if (maxHrOverride != null && maxHrOverride! >= 100 && maxHrOverride! <= 220) {
      return maxHrOverride!;
    }
    if (observedCredible != null &&
        observedCredible >= estimate - 5 &&
        observedCredible <= 220) {
      return observedCredible;
    }
    return estimate;
  }

  double get trimpK {
    switch (sex) {
      case Sex.male:
        return 1.92;
      case Sex.female:
        return 1.67;
      case Sex.unspecified:
        return 1.80;
    }
  }

  Map<String, Object?> toJson() => {
        'age': age,
        'sex': sex.name,
        'maxHrOverride': maxHrOverride,
        'sleepNeedMinutes': sleepNeedMinutes,
        'targetBedMinute': targetBedMinute,
        'targetWakeMinute': targetWakeMinute,
        'irregularPulseOptIn': irregularPulseOptIn,
        'sleepTimerMinMinutes': sleepTimerMinMinutes,
        'napMinMinutes': napMinMinutes,
        'workoutMinMinutes': workoutMinMinutes,
      };

  static UserProfile fromJson(Map<String, dynamic>? json) {
    if (json == null) return UserProfile();
    return UserProfile(
      age: json['age'] as int? ?? 30,
      sex: Sex.values.firstWhere(
        (value) => value.name == json['sex'],
        orElse: () => Sex.unspecified,
      ),
      maxHrOverride: json['maxHrOverride'] as int?,
      sleepNeedMinutes: json['sleepNeedMinutes'] as int? ?? 480,
      targetBedMinute: json['targetBedMinute'] as int? ?? 23 * 60,
      targetWakeMinute: json['targetWakeMinute'] as int? ?? 7 * 60,
      irregularPulseOptIn: json['irregularPulseOptIn'] as bool? ?? false,
      sleepTimerMinMinutes: json['sleepTimerMinMinutes'] as int? ?? 30,
      napMinMinutes: json['napMinMinutes'] as int? ?? 20,
      workoutMinMinutes: json['workoutMinMinutes'] as int? ?? 10,
    );
  }
}

enum Sex { male, female, unspecified }
