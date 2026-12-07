import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:smartband_companion/band_controller.dart';
import 'package:smartband_companion/health/alarm.dart';
import 'package:smartband_companion/health/engine.dart';
import 'package:smartband_companion/health/irregular.dart';
import 'package:smartband_companion/health/profile.dart';
import 'package:smartband_companion/health/workouts.dart';
import 'package:smartband_companion/screens/firmware_page.dart';
import 'package:smartband_companion/theme.dart';
import 'package:smartband_companion/widgets.dart';

class MoreSheet extends StatelessWidget {
  const MoreSheet({super.key, required this.health, required this.band});
  final HealthEngine health;
  final BandController band;

  @override
  Widget build(BuildContext context) {
    return SafeArea(
      child: Padding(
        padding: const EdgeInsets.fromLTRB(8, 12, 8, 24),
        child: ListView(
          shrinkWrap: true,
          children: [
            ListTile(
              title: const Text('Firmware update'),
              subtitle: Text(
                'OTA over BLE · ${band.metrics.firmware ?? 'version unknown'}',
              ),
              onTap: () => _open(context, FirmwarePage(band: band)),
            ),
            ListTile(
              title: const Text('Silent alarm'),
              subtitle: const Text('Vibration only. Phone fallback.'),
              onTap: () => _open(context, AlarmPage(health: health)),
            ),
            ListTile(
              title: const Text('Log a workout'),
              subtitle: Text('${health.catalog.types.length} types'),
              onTap: () => _open(context, ManualWorkoutPage(health: health)),
            ),
            ListTile(
              title: const Text('Irregular pulse pattern'),
              subtitle: const Text('Opt-in. Not a diagnosis.'),
              onTap: () => _open(context, IrregularPage(health: health)),
            ),
            ListTile(
              title: const Text('Profile'),
              subtitle: const Text('Age, max HR, sleep need'),
              onTap: () => _open(context, ProfilePage(health: health)),
            ),
          ],
        ),
      ),
    );
  }

  void _open(BuildContext context, Widget page) {
    Navigator.pop(context);
    Navigator.of(context).push(MaterialPageRoute<void>(builder: (_) => page));
  }
}

class ProfilePage extends StatefulWidget {
  const ProfilePage({super.key, required this.health});
  final HealthEngine health;

  @override
  State<ProfilePage> createState() => _ProfilePageState();
}

class _ProfilePageState extends State<ProfilePage> {
  late final TextEditingController _age;
  late final TextEditingController _max;
  late final TextEditingController _need;

  @override
  void initState() {
    super.initState();
    final profile = widget.health.snapshot.profile;
    _age = TextEditingController(text: '${profile.age}');
    _max = TextEditingController(text: '${profile.maxHrOverride ?? ''}');
    _need = TextEditingController(text: '${profile.sleepNeedMinutes ~/ 60}');
  }

  @override
  void dispose() {
    _age.dispose();
    _max.dispose();
    _need.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final profile = widget.health.snapshot.profile;
    return Scaffold(
      appBar: AppBar(title: const Text('Profile')),
      body: ListView(
        padding: const EdgeInsets.all(20),
        children: [
          TextField(
            controller: _age,
            keyboardType: TextInputType.number,
            decoration: const InputDecoration(labelText: 'Age'),
          ),
          TextField(
            controller: _max,
            keyboardType: TextInputType.number,
            decoration: const InputDecoration(
              labelText: 'Max HR override (blank = Tanaka / observed)',
            ),
          ),
          TextField(
            controller: _need,
            keyboardType: TextInputType.number,
            decoration: const InputDecoration(labelText: 'Sleep need (hours)'),
          ),
          const SizedBox(height: 12),
          DropdownButton<Sex>(
            value: profile.sex,
            items: [
              for (final sex in Sex.values)
                DropdownMenuItem(value: sex, child: Text(sex.name)),
            ],
            onChanged: (sex) {
              if (sex == null) return;
              setState(() => profile.sex = sex);
            },
          ),
          const SizedBox(height: 16),
          FilledButton(
            onPressed: () async {
              profile.age = int.tryParse(_age.text) ?? profile.age;
              profile.maxHrOverride = int.tryParse(_max.text);
              final hours = double.tryParse(_need.text) ?? 8;
              profile.sleepNeedMinutes = (hours * 60).round();
              await widget.health.updateProfile(profile);
              if (context.mounted) Navigator.pop(context);
            },
            child: const Text('Save and recalculate 90 days'),
          ),
          if (widget.health.profileNotice != null)
            Padding(
              padding: const EdgeInsets.only(top: 12),
              child: Text(widget.health.profileNotice!),
            ),
        ],
      ),
    );
  }
}

class AlarmPage extends StatelessWidget {
  const AlarmPage({super.key, required this.health});
  final HealthEngine health;

  @override
  Widget build(BuildContext context) {
    return AnimatedBuilder(
      animation: health,
      builder: (context, _) {
        final alarm = health.alarm;
        final last = health.lastNight;
        final short = last != null && last.timeAsleep < const Duration(hours: 3);
        return Scaffold(
          appBar: AppBar(title: const Text('Silent alarm')),
          body: ListView(
            padding: const EdgeInsets.all(20),
            children: [
              const Text(
                'Wakes you with vibration only. No sound is played. '
                'This band has no native haptic alarm, so the phone is the fallback. '
                'Accuracy is lower if the phone is away from the bed. '
                'Grant alarm and Do Not Disturb exceptions so the silent alarm can fire; '
                'irregular pulse notices use a separate channel and are never silenced by this.',
                style: TextStyle(color: Whoop.secondary),
              ),
              SwitchListTile(
                title: const Text('Enabled'),
                value: alarm.enabled,
                onChanged: (value) {
                  alarm.enabled = value;
                  health.updateAlarm(alarm);
                },
              ),
              ListTile(
                title: const Text('Target wake'),
                subtitle: Text(clockLabel(alarm.targetMinute)),
                onTap: () async {
                  final picked = await showTimePicker(
                    context: context,
                    initialTime: TimeOfDay(
                      hour: alarm.targetMinute ~/ 60,
                      minute: alarm.targetMinute % 60,
                    ),
                  );
                  if (picked == null) return;
                  alarm.targetMinute = picked.hour * 60 + picked.minute;
                  await health.updateAlarm(alarm);
                },
              ),
              Text('Smart window ${alarm.windowMinutes} min before'),
              Slider(
                min: 5,
                max: 60,
                divisions: 11,
                value: alarm.windowMinutes.toDouble(),
                onChanged: (value) {
                  alarm.windowMinutes = value.round();
                  health.updateAlarm(alarm);
                },
              ),
              Wrap(
                spacing: 8,
                children: [
                  for (final day in [1, 2, 3, 4, 5, 6, 7])
                    FilterChip(
                      label: Text(const ['M', 'T', 'W', 'T', 'F', 'S', 'S'][day - 1]),
                      selected: alarm.weekdays.contains(day),
                      onSelected: (selected) {
                        if (selected) {
                          alarm.weekdays.add(day);
                        } else {
                          alarm.weekdays.remove(day);
                        }
                        health.updateAlarm(alarm);
                      },
                    ),
                ],
              ),
              const SizedBox(height: 8),
              DropdownButton<VibrationStrength>(
                value: alarm.strength,
                items: [
                  for (final value in VibrationStrength.values)
                    DropdownMenuItem(value: value, child: Text(value.name)),
                ],
                onChanged: (value) {
                  if (value == null) return;
                  alarm.strength = value;
                  health.updateAlarm(alarm);
                },
              ),
              DropdownButton<int?>(
                value: alarm.snoozeMinutes,
                items: const [
                  DropdownMenuItem(value: 5, child: Text('Snooze 5 min')),
                  DropdownMenuItem(value: 10, child: Text('Snooze 10 min')),
                  DropdownMenuItem(value: 15, child: Text('Snooze 15 min')),
                  DropdownMenuItem(value: null, child: Text('Snooze off')),
                ],
                onChanged: (value) {
                  alarm.snoozeMinutes = value;
                  health.updateAlarm(alarm);
                },
              ),
              SwitchListTile(
                title: const Text('Dim phone screen'),
                value: alarm.dimScreen,
                onChanged: (value) {
                  alarm.dimScreen = value;
                  health.updateAlarm(alarm);
                },
              ),
              if (short)
                const WhoopCard(
                  child: Text(
                    'Last night was under 3 hours. The alarm will still fire at the end of the window, not earlier.',
                  ),
                ),
            ],
          ),
        );
      },
    );
  }
}

class ManualWorkoutPage extends StatefulWidget {
  const ManualWorkoutPage({super.key, required this.health});
  final HealthEngine health;

  @override
  State<ManualWorkoutPage> createState() => _ManualWorkoutPageState();
}

class _ManualWorkoutPageState extends State<ManualWorkoutPage> {
  String? _typeId;
  int _minutes = 30;
  int _intensity = 3;
  final _notes = TextEditingController();

  @override
  void dispose() {
    _notes.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final types = widget.health.catalog.types;
    _typeId ??= types.first.id;
    final grouped = <String, List<WorkoutType>>{};
    for (final type in types) {
      grouped.putIfAbsent(type.category, () => []).add(type);
    }
    return Scaffold(
      appBar: AppBar(title: const Text('Log a workout')),
      body: ListView(
        padding: const EdgeInsets.all(20),
        children: [
          for (final category in grouped.entries) ...[
            Text(
              category.key.toUpperCase(),
              style: const TextStyle(color: Whoop.secondary, letterSpacing: 1.4),
            ),
            Wrap(
              spacing: 8,
              children: [
                for (final type in category.value)
                  ChoiceChip(
                    label: Text(type.name),
                    selected: _typeId == type.id,
                    onSelected: (_) => setState(() => _typeId = type.id),
                  ),
              ],
            ),
            const SizedBox(height: 12),
          ],
          Text('Duration $_minutes min'),
          Slider(
            min: 10,
            max: 180,
            divisions: 17,
            value: _minutes.toDouble(),
            onChanged: (value) => setState(() => _minutes = value.round()),
          ),
          Text('Intensity $_intensity'),
          Slider(
            min: 1,
            max: 5,
            divisions: 4,
            value: _intensity.toDouble(),
            onChanged: (value) => setState(() => _intensity = value.round()),
          ),
          TextField(
            controller: _notes,
            decoration: const InputDecoration(labelText: 'Notes'),
          ),
          const SizedBox(height: 16),
          FilledButton(
            onPressed: () async {
              await widget.health.addManualWorkout(
                typeId: _typeId!,
                start: DateTime.now().subtract(Duration(minutes: _minutes)),
                duration: Duration(minutes: _minutes),
                intensity: _intensity,
                notes: _notes.text,
              );
              if (context.mounted) Navigator.pop(context);
            },
            child: const Text('Save'),
          ),
        ],
      ),
    );
  }
}

class IrregularPage extends StatelessWidget {
  const IrregularPage({super.key, required this.health});
  final HealthEngine health;

  @override
  Widget build(BuildContext context) {
    return AnimatedBuilder(
      animation: health,
      builder: (context, _) {
        final opted = health.snapshot.profile.irregularPulseOptIn;
        return Scaffold(
          appBar: AppBar(title: const Text('Irregular pulse pattern')),
          body: ListView(
            padding: const EdgeInsets.all(20),
            children: [
              Text(
                irregularCopy.emergency,
                style: const TextStyle(
                  fontSize: 16,
                  fontWeight: FontWeight.w600,
                ),
              ),
              const SizedBox(height: 12),
              Text(irregularCopy.notDiagnosis),
              const SizedBox(height: 8),
              Text(irregularCopy.notMonitored),
              const SizedBox(height: 16),
              if (health.snapshot.profile.age < irregularMinAge)
                WhoopCard(
                  child: Text(
                    'This notice is not offered under age $irregularMinAge. '
                    'History already stored stays on the device.',
                  ),
                )
              else if (!opted)
                WhoopCard(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      const Text(
                        'Opt in to irregular pulse pattern notices. '
                        'This is not a medical heart-rhythm detector. '
                        'It watches resting heart-rate jumps from the band and only stores a pattern when the swings are large. '
                        'It does not tell you what the pattern is, and it does not replace a doctor.',
                      ),
                      const SizedBox(height: 12),
                      FilledButton(
                        onPressed: () => health.setIrregularOptIn(true),
                        child: const Text('I understand, turn on'),
                      ),
                    ],
                  ),
                )
              else
                SwitchListTile(
                  title: const Text('Notices on'),
                  subtitle: const Text('History stays if you turn this off.'),
                  value: true,
                  onChanged: (_) => health.setIrregularOptIn(false),
                ),
              const SizedBox(height: 12),
              for (final episode in health.snapshot.episodes.reversed)
                WhoopCard(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        '${episode.start} · ${episode.duration.inMinutes} min · ${episode.minBpm}–${episode.maxBpm} bpm',
                      ),
                      Text(irregularCopy.notDiagnosis),
                      if (!episode.acknowledged)
                        FilledButton(
                          onPressed: () => health.acknowledgeEpisode(episode.id),
                          child: const Text('I have read this'),
                        ),
                      TextButton(
                        onPressed: () async {
                          await Clipboard.setData(
                            ClipboardData(text: episode.reportText()),
                          );
                          if (context.mounted) {
                            ScaffoldMessenger.of(context).showSnackBar(
                              const SnackBar(
                                content: Text('Report copied. Paste into a note or PDF.'),
                              ),
                            );
                          }
                        },
                        child: const Text('Copy clinician report'),
                      ),
                      TextButton(
                        onPressed: () => health.deleteEpisode(episode.id),
                        child: const Text('Delete episode'),
                      ),
                    ],
                  ),
                ),
            ],
          ),
        );
      },
    );
  }
}
