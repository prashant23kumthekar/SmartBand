import 'package:flutter/material.dart';
import 'package:smartband_companion/health/engine.dart';
import 'package:smartband_companion/health/sleep.dart';
import 'package:smartband_companion/theme.dart';
import 'package:smartband_companion/widgets.dart';

class SleepPage extends StatelessWidget {
  const SleepPage({super.key, required this.health});
  final HealthEngine health;

  @override
  Widget build(BuildContext context) {
    return AnimatedBuilder(
      animation: health,
      builder: (context, _) {
        final session = health.lastNight;
        final score = health.sleepScore;
        if (session == null) {
          return const SafeArea(
            child: Center(
              child: Padding(
                padding: EdgeInsets.all(24),
                child: Text(
                  'No sleep session yet. Keep the band on overnight. '
                  'A night needs at least 30 minutes. Naps of 20 minutes or more show separately.',
                  textAlign: TextAlign.center,
                  style: TextStyle(color: Whoop.secondary),
                ),
              ),
            ),
          );
        }
        final asleep = session.timeAsleep.inMinutes;
        final inBed = session.timeInBed.inMinutes;
        final efficiency = inBed == 0 ? 0 : (100 * asleep / inBed).round();
        return SafeArea(
          child: ListView(
            padding: const EdgeInsets.fromLTRB(20, 16, 20, 88),
            children: [
              const Text(
                'SLEEP',
                style: TextStyle(
                  color: Whoop.secondary,
                  fontSize: 11,
                  fontWeight: FontWeight.w600,
                  letterSpacing: 1.6,
                ),
              ),
              Row(
                crossAxisAlignment: CrossAxisAlignment.end,
                children: [
                  Text(
                    '${score?.total.round() ?? '—'}',
                    style: const TextStyle(
                      fontSize: 56,
                      fontWeight: FontWeight.w600,
                    ),
                  ),
                  const SizedBox(width: 10),
                  Padding(
                    padding: const EdgeInsets.only(bottom: 12),
                    child: Text(
                      _label(score),
                      style: const TextStyle(color: Whoop.sleep),
                    ),
                  ),
                ],
              ),
              Text(
                session.edited ? 'Edited session' : 'Night of ${session.nightDay.month}/${session.nightDay.day}',
                style: const TextStyle(color: Whoop.secondary),
              ),
              const SizedBox(height: 16),
              if (session.phoneOnly || session.stages.isEmpty)
                const WhoopCard(
                  child: Text(
                    'Stages unavailable for phone-only tracking. '
                    'Total sleep time and efficiency are shown instead.',
                  ),
                )
              else ...[
                _Hypnogram(session: session),
                const SizedBox(height: 12),
                _StageBreakdown(session: session),
              ],
              const SizedBox(height: 16),
              WhoopCard(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text('${asleep ~/ 60}h ${asleep % 60}m asleep'),
                    Text(
                      'Efficiency $efficiency%  ·  need ${health.snapshot.profile.sleepNeedMinutes ~/ 60}h',
                      style: const TextStyle(color: Whoop.secondary),
                    ),
                    Text(
                      'Bed ${_clock(session.start)}  wake ${_clock(session.end)}  '
                      'target ${_clockFromMinute(health.snapshot.profile.targetWakeMinute)}',
                      style: const TextStyle(color: Whoop.tertiary, fontSize: 13),
                    ),
                  ],
                ),
              ),
              const SizedBox(height: 12),
              if (score != null)
                for (final component in score.components)
                  ListTile(
                    contentPadding: EdgeInsets.zero,
                    title: Text(component.name),
                    subtitle: Text(component.detail),
                    trailing: Text(
                      component.present ? component.score.round().toString() : '—',
                    ),
                    onTap: () {
                      showDialog<void>(
                        context: context,
                        builder: (context) => AlertDialog(
                          backgroundColor: Whoop.card,
                          title: Text(component.name),
                          content: Text(component.detail),
                        ),
                      );
                    },
                  ),
              const SizedBox(height: 8),
              const Text(
                '7-NIGHT TREND',
                style: TextStyle(
                  color: Whoop.secondary,
                  fontSize: 11,
                  letterSpacing: 1.4,
                ),
              ),
              const SizedBox(height: 8),
              _NightTrend(health: health),
              ...[
                for (final nap in health.snapshot.sleeps.where((s) => s.nap))
                  Padding(
                    padding: const EdgeInsets.only(top: 8),
                    child: WhoopCard(
                      child: Text(
                        'Nap ${nap.timeAsleep.inMinutes} min · ${_clock(nap.start)}–${_clock(nap.end)}',
                      ),
                    ),
                  ),
              ],
              TextButton(
                onPressed: () async {
                  final start = await showTimePicker(
                    context: context,
                    initialTime: TimeOfDay.fromDateTime(session.start),
                  );
                  if (start == null || !context.mounted) return;
                  final end = await showTimePicker(
                    context: context,
                    initialTime: TimeOfDay.fromDateTime(session.end),
                  );
                  if (end == null || !context.mounted) return;
                  await health.editSleep(
                    session.id,
                    _onDay(session.start, start),
                    _onDay(session.end, end),
                  );
                },
                child: const Text('Edit start and end'),
              ),
              const Text(
                'Readings come from the band. Not a medical device.',
                style: TextStyle(color: Whoop.tertiary, fontSize: 13),
              ),
            ],
          ),
        );
      },
    );
  }
}

class _Hypnogram extends StatelessWidget {
  const _Hypnogram({required this.session});
  final SleepSession session;

  @override
  Widget build(BuildContext context) {
    final total = session.timeInBed.inSeconds.clamp(1, 1 << 30);
    return WhoopCard(
      child: SizedBox(
        height: 72,
        child: Row(
          children: [
            for (final segment in session.stages)
              Expanded(
                flex: segment.duration.inSeconds.clamp(1, total),
                child: GestureDetector(
                  onTap: () {
                    showDialog<void>(
                      context: context,
                      builder: (context) => AlertDialog(
                        backgroundColor: Whoop.card,
                        title: Text(segment.stage.name.toUpperCase()),
                        content: Text(
                          '${segment.duration.inMinutes} min · '
                          'source ${segment.source} · '
                          'confidence ${(segment.confidence * 100).round()}%',
                        ),
                      ),
                    );
                  },
                  child: Container(
                    margin: const EdgeInsets.symmetric(horizontal: 1),
                    color: switch (segment.stage) {
                      SleepStage.awake => Colors.white54,
                      SleepStage.rem => Whoop.sleep,
                      SleepStage.core => Whoop.strain,
                      SleepStage.deep => Whoop.recovery,
                    },
                  ),
                ),
              ),
          ],
        ),
      ),
    );
  }
}

class _StageBreakdown extends StatelessWidget {
  const _StageBreakdown({required this.session});
  final SleepSession session;

  @override
  Widget build(BuildContext context) {
    final asleep = session.timeAsleep.inMinutes.clamp(1, 1 << 30);
    final totals = stageDurations(session);
    String line(SleepStage stage, String band) {
      final minutes = totals[stage]?.inMinutes ?? 0;
      final share = 100 * minutes / asleep;
      return '${stage.name} $minutes m (${share.round()}%)$band';
    }

    return WhoopCard(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Text(line(SleepStage.deep, '  ·  ref 13–23%')),
          Text(line(SleepStage.rem, '  ·  ref 20–25%')),
          Text(line(SleepStage.core, '')),
          Text(line(SleepStage.awake, '')),
        ],
      ),
    );
  }
}

class _NightTrend extends StatelessWidget {
  const _NightTrend({required this.health});
  final HealthEngine health;

  @override
  Widget build(BuildContext context) {
    final nights =
        health.snapshot.sleeps.where((session) => !session.nap).toList()
          ..sort((a, b) => a.end.compareTo(b.end));
    final points = sleepTrend(nights.reversed.take(7).toList(), health.snapshot.profile);
    if (points.isEmpty) return const SizedBox.shrink();
    final peak = points.fold<double>(1, (a, b) => a > b.$2 ? a : b.$2);
    return SizedBox(
      height: 72,
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.end,
        children: [
          for (final point in points)
            Expanded(
              child: Padding(
                padding: const EdgeInsets.symmetric(horizontal: 3),
                child: Container(
                  height: 16 + 56 * (point.$2 / peak).clamp(0, 1),
                  decoration: BoxDecoration(
                    color: Whoop.sleep,
                    borderRadius: BorderRadius.circular(6),
                  ),
                ),
              ),
            ),
        ],
      ),
    );
  }
}

String _label(SleepScore? score) {
  if (score == null) return '';
  if (score.partial) return 'PARTIAL';
  switch (score.label) {
    case SleepLabel.optimal:
      return 'OPTIMAL';
    case SleepLabel.good:
      return 'GOOD';
    case SleepLabel.fair:
      return 'FAIR';
    case SleepLabel.poor:
      return 'POOR';
    case SleepLabel.partial:
      return 'PARTIAL';
  }
}

String _clock(DateTime time) {
  final hour = time.hour % 12 == 0 ? 12 : time.hour % 12;
  final suffix = time.hour >= 12 ? 'PM' : 'AM';
  return '$hour:${time.minute.toString().padLeft(2, '0')} $suffix';
}

String _clockFromMinute(int minute) {
  final time = DateTime(2000, 1, 1, minute ~/ 60, minute % 60);
  return _clock(time);
}

DateTime _onDay(DateTime day, TimeOfDay time) {
  return DateTime(day.year, day.month, day.day, time.hour, time.minute);
}
