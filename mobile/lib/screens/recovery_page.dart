import 'package:flutter/material.dart';
import 'package:smartband_companion/band_controller.dart';
import 'package:smartband_companion/health/engine.dart';
import 'package:smartband_companion/health/vitals.dart';
import 'package:smartband_companion/theme.dart';
import 'package:smartband_companion/widgets.dart';

class RecoveryPage extends StatelessWidget {
  const RecoveryPage({super.key, required this.health, required this.band});

  final HealthEngine health;
  final BandController band;

  @override
  Widget build(BuildContext context) {
    return AnimatedBuilder(
      animation: health,
      builder: (context, _) {
        final recovery = health.recovery;
        final score = recovery?.total.round() ?? 0;
        final now = health.clock();
        final lastNight = health.lastNight;
        final hrvNight = inWindow(
          health.snapshot.hrv,
          nightWindow(now, lastNight).$1,
          nightWindow(now, lastNight).$2,
        );
        final rhrNight = inWindow(
          health.snapshot.rhr,
          nightWindow(now, lastNight).$1,
          nightWindow(now, lastNight).$2,
        );
        final rrNight = inWindow(
          health.snapshot.rr,
          nightWindow(now, lastNight).$1,
          nightWindow(now, lastNight).$2,
        );
        final tempNight = inWindow(
          health.snapshot.skinTemp,
          nightWindow(now, lastNight).$1,
          nightWindow(now, lastNight).$2,
        );
        final hrvDays = nightlyMedians(health.snapshot.hrv, now);
        final rhrDays = nightlyMedians(health.snapshot.rhr, now);
        final rrDays = nightlyMedians(health.snapshot.rr, now);
        final tempDays = nightlyMedians(health.snapshot.skinTemp, now);
        final tempBase = sevenDayBaseline(tempDays);
        return SafeArea(
          child: ListView(
            padding: const EdgeInsets.fromLTRB(20, 16, 20, 88),
            children: [
              const Text(
                'RECOVERY',
                style: TextStyle(
                  color: Whoop.secondary,
                  fontSize: 11,
                  fontWeight: FontWeight.w600,
                  letterSpacing: 1.6,
                ),
              ),
              const SizedBox(height: 12),
              Center(
                child: MetricRing(
                  progress: score / 100,
                  color: Whoop.recovery,
                  size: 196,
                  stroke: 14,
                  child: Column(
                    mainAxisSize: MainAxisSize.min,
                    children: [
                      Text(
                        '$score',
                        style: const TextStyle(
                          fontSize: 56,
                          fontWeight: FontWeight.w600,
                        ),
                      ),
                      Text(
                        recovery?.partial == true ? 'PARTIAL' : 'TODAY',
                        style: const TextStyle(
                          color: Whoop.secondary,
                          letterSpacing: 1.4,
                          fontSize: 12,
                        ),
                      ),
                    ],
                  ),
                ),
              ),
              const SizedBox(height: 22),
              _VitalTile(
                label: 'HRV',
                value: recovery?.hrvMs == null
                    ? '—'
                    : '${recovery!.hrvMs!.round()} ms',
                note: recovery?.hrvMs == null
                    ? 'Not on this band yet'
                    : 'vs your 7-day usual',
                spark: hrvDays,
                color: Whoop.recovery,
                onTap: () => _open(
                  context,
                  title: 'HRV',
                  unit: 'ms',
                  night: hrvNight,
                  days: hrvDays,
                  baseline: sevenDayBaseline(hrvDays),
                ),
              ),
              _VitalTile(
                label: 'Resting HR',
                value: recovery?.restingHr == null
                    ? '—'
                    : '${recovery!.restingHr} bpm',
                note: recovery?.restingHr == null
                    ? 'Waiting for a quiet burst'
                    : 'Overnight rest samples',
                spark: rhrDays,
                color: Whoop.strain,
                onTap: () => _open(
                  context,
                  title: 'Resting HR',
                  unit: 'bpm',
                  night: rhrNight,
                  days: rhrDays,
                  baseline: sevenDayBaseline(rhrDays),
                ),
              ),
              _VitalTile(
                label: 'Breathing rate',
                value: recovery?.respiratoryRate == null
                    ? '—'
                    : '${recovery!.respiratoryRate!.toStringAsFixed(1)} /min',
                note: recovery?.respiratoryRate == null
                    ? 'Not on this band yet'
                    : 'vs your 7-day usual',
                spark: rrDays,
                color: Whoop.live,
                onTap: () => _open(
                  context,
                  title: 'Breathing rate',
                  unit: '/min',
                  night: rrNight,
                  days: rrDays,
                  baseline: sevenDayBaseline(rrDays),
                ),
              ),
              _VitalTile(
                label: 'Skin temp',
                value: recovery?.skinTempDelta == null
                    ? '—'
                    : '${recovery!.skinTempDelta! >= 0 ? '+' : ''}${recovery.skinTempDelta!.toStringAsFixed(1)}°',
                note: recovery?.skinTempDelta == null
                    ? 'Not on this band yet'
                    : 'Variation vs your usual, not a fever reading',
                spark: tempBase == null
                    ? tempDays
                    : deltasVsBaseline(tempDays, tempBase),
                color: Whoop.high,
                onTap: () => _open(
                  context,
                  title: 'Skin temp variation',
                  unit: '°C',
                  night: tempNight,
                  days: tempBase == null
                      ? tempDays
                      : deltasVsBaseline(tempDays, tempBase),
                  baseline: 0,
                  caption: tempNight.isEmpty
                      ? null
                      : 'Wrist sensor vs your 7-day overnight usual.',
                ),
              ),
              const SizedBox(height: 12),
              Text(
                recovery?.partial == true
                    ? 'Partial until overnight HRV, resting HR, breathing, and skin-temp variation are all in. Tap a tile for last night and 7 days.'
                    : 'Sleep, resting HR, HRV, breathing, and skin-temp variation drive this score. Tap a tile for graphs.',
                style: const TextStyle(color: Whoop.tertiary, fontSize: 13),
              ),
            ],
          ),
        );
      },
    );
  }

  void _open(
    BuildContext context, {
    required String title,
    required String unit,
    required List<TimedValue> night,
    required List<TimedValue> days,
    double? baseline,
    String? caption,
  }) {
    Navigator.of(context).push(
      MaterialPageRoute<void>(
        builder: (_) => _VitalDetailPage(
          title: title,
          unit: unit,
          night: night,
          days: days,
          baseline: baseline,
          caption: caption,
        ),
      ),
    );
  }
}

class _VitalTile extends StatelessWidget {
  const _VitalTile({
    required this.label,
    required this.value,
    required this.note,
    required this.spark,
    required this.color,
    required this.onTap,
  });

  final String label;
  final String value;
  final String note;
  final List<TimedValue> spark;
  final Color color;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: const EdgeInsets.only(bottom: 12),
      child: WhoopCard(
        child: InkWell(
          onTap: onTap,
          child: Padding(
            padding: const EdgeInsets.symmetric(vertical: 4),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Row(
                  children: [
                    Expanded(
                      child: Column(
                        crossAxisAlignment: CrossAxisAlignment.start,
                        children: [
                          Text(
                            label.toUpperCase(),
                            style: const TextStyle(
                              color: Whoop.secondary,
                              fontSize: 11,
                              letterSpacing: 1.4,
                            ),
                          ),
                          Text(
                            value,
                            style: const TextStyle(
                              fontSize: 22,
                              fontWeight: FontWeight.w600,
                            ),
                          ),
                        ],
                      ),
                    ),
                    Flexible(
                      child: Text(
                        note,
                        textAlign: TextAlign.end,
                        style: const TextStyle(
                          color: Whoop.tertiary,
                          fontSize: 12,
                        ),
                      ),
                    ),
                  ],
                ),
                const SizedBox(height: 8),
                VitalChart(points: spark, color: color, height: 56),
              ],
            ),
          ),
        ),
      ),
    );
  }
}

class _VitalDetailPage extends StatelessWidget {
  const _VitalDetailPage({
    required this.title,
    required this.unit,
    required this.night,
    required this.days,
    this.baseline,
    this.caption,
  });

  final String title;
  final String unit;
  final List<TimedValue> night;
  final List<TimedValue> days;
  final double? baseline;
  final String? caption;

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      backgroundColor: Whoop.background,
      appBar: AppBar(title: Text(title)),
      body: ListView(
        padding: const EdgeInsets.fromLTRB(20, 16, 20, 32),
        children: [
          const Text(
            'LAST NIGHT',
            style: TextStyle(
              color: Whoop.secondary,
              fontSize: 11,
              letterSpacing: 1.4,
            ),
          ),
          const SizedBox(height: 8),
          WhoopCard(
            child: night.isEmpty
                ? const Text(
                    'No quiet samples yet.',
                    style: TextStyle(color: Whoop.tertiary),
                  )
                : VitalChart(
                    points: night,
                    color: Whoop.recovery,
                    height: 140,
                  ),
          ),
          const SizedBox(height: 20),
          const Text(
            '7 DAYS',
            style: TextStyle(
              color: Whoop.secondary,
              fontSize: 11,
              letterSpacing: 1.4,
            ),
          ),
          const SizedBox(height: 8),
          WhoopCard(
            child: days.isEmpty
                ? const Text(
                    'Not enough nights for a trend.',
                    style: TextStyle(color: Whoop.tertiary),
                  )
                : VitalChart(
                    points: days,
                    color: Whoop.strain,
                    baseline: baseline,
                    height: 140,
                  ),
          ),
          if (baseline != null) ...[
            const SizedBox(height: 8),
            Text(
              'Dashed line is your 7-day usual ($unit).',
              style: const TextStyle(color: Whoop.tertiary, fontSize: 13),
            ),
          ],
          if (caption != null) ...[
            const SizedBox(height: 8),
            Text(
              caption!,
              style: const TextStyle(color: Whoop.tertiary, fontSize: 13),
            ),
          ],
        ],
      ),
    );
  }
}
