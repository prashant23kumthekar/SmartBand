import 'package:flutter/material.dart';
import 'package:smartband_companion/band_controller.dart';
import 'package:smartband_companion/health/cardio.dart';
import 'package:smartband_companion/health/engine.dart';
import 'package:smartband_companion/health/workouts.dart';
import 'package:smartband_companion/theme.dart';
import 'package:smartband_companion/widgets.dart';

class StrainPage extends StatefulWidget {
  const StrainPage({super.key, required this.health, required this.band});

  final HealthEngine health;
  final BandController band;

  @override
  State<StrainPage> createState() => _StrainPageState();
}

class _StrainPageState extends State<StrainPage> {
  int _trendDays = 7;

  @override
  Widget build(BuildContext context) {
    return AnimatedBuilder(
      animation: widget.health,
      builder: (context, _) {
        final health = widget.health;
        final cardio = health.cardio;
        final strain = cardio?.today.strain ?? 0;
        final load = cardio?.today.load ?? 0;
        return SafeArea(
          child: ListView(
            padding: const EdgeInsets.fromLTRB(20, 16, 20, 88),
            children: [
              const Text(
                'STRAIN',
                style: TextStyle(
                  color: Whoop.secondary,
                  fontSize: 11,
                  fontWeight: FontWeight.w600,
                  letterSpacing: 1.6,
                ),
              ),
              const SizedBox(height: 8),
              Text(
                strain.toStringAsFixed(1),
                style: const TextStyle(fontSize: 56, fontWeight: FontWeight.w600),
              ),
              Text(
                'of 21  ·  Cardio Load ${load.toStringAsFixed(1)}  ·  $strainFormulaVersion',
                style: const TextStyle(color: Whoop.secondary),
              ),
              const SizedBox(height: 8),
              LinearProgressIndicator(
                value: (strain / 21).clamp(0, 1),
                minHeight: 8,
                borderRadius: BorderRadius.circular(8),
                color: Whoop.strain,
                backgroundColor: Colors.white12,
              ),
              if (cardio != null) ...[
                const SizedBox(height: 10),
                Text(
                  'Target ${cardio.targetLow.toStringAsFixed(0)}–${cardio.targetHigh.toStringAsFixed(0)} based on the 28-day average. '
                  'ACWR ${cardio.acwr?.toStringAsFixed(2) ?? '—'} (${cardio.acwrBand}). '
                  'These are informational patterns, not injury predictions.',
                  style: const TextStyle(color: Whoop.tertiary, fontSize: 13),
                ),
                if (cardio.today.excludedNote != null)
                  Text(
                    cardio.today.excludedNote!,
                    style: const TextStyle(color: Whoop.peak, fontSize: 13),
                  ),
                const SizedBox(height: 18),
                const Text(
                  'ZONES TODAY',
                  style: TextStyle(
                    color: Whoop.secondary,
                    fontSize: 11,
                    letterSpacing: 1.4,
                  ),
                ),
                const SizedBox(height: 8),
                for (final zone in HrZone.values)
                  _ZoneRow(
                    zone: zone,
                    minutes: cardio.today.zoneMinutes[zone] ?? 0,
                    total: cardio.today.activeMinutes,
                  ),
                const SizedBox(height: 18),
                const Text(
                  'HOURLY LOAD',
                  style: TextStyle(
                    color: Whoop.secondary,
                    fontSize: 11,
                    letterSpacing: 1.4,
                  ),
                ),
                const SizedBox(height: 8),
                _BarRow(values: cardio.today.hourlyLoad),
                const SizedBox(height: 18),
                const Text(
                  'ZONES THIS WEEK',
                  style: TextStyle(
                    color: Whoop.secondary,
                    fontSize: 11,
                    letterSpacing: 1.4,
                  ),
                ),
                const SizedBox(height: 8),
                for (final zone in HrZone.values)
                  _ZoneRow(
                    zone: zone,
                    minutes: cardio.weekZoneMinutes[zone] ?? 0,
                    total: cardio.weekZoneMinutes.values
                        .fold(0, (sum, value) => sum + value),
                  ),
                const SizedBox(height: 18),
                Row(
                  children: [
                    for (final days in [7, 28, 90])
                      Padding(
                        padding: const EdgeInsets.only(right: 8),
                        child: ChoiceChip(
                          label: Text('$days d'),
                          selected: _trendDays == days,
                          onSelected: (_) => setState(() => _trendDays = days),
                        ),
                      ),
                  ],
                ),
                const SizedBox(height: 8),
                _BarRow(
                  values: switch (_trendDays) {
                    28 => cardio.trend28.map((point) => point.$2).toList(),
                    90 => cardio.trend90.map((point) => point.$2).toList(),
                    _ => cardio.trend7.map((point) => point.$2).toList(),
                  },
                ),
              ],
              const SizedBox(height: 18),
              const Text(
                'WORKOUTS',
                style: TextStyle(
                  color: Whoop.secondary,
                  fontSize: 11,
                  letterSpacing: 1.4,
                ),
              ),
              const SizedBox(height: 8),
              for (final session in health.snapshot.workouts.reversed.take(8))
                if (!session.rejected)
                  _WorkoutTile(session: session, catalog: health.catalog),
              if (health.pendingConfirms.isNotEmpty)
                WhoopCard(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      const Text(
                        'Confirm your workout',
                        style: TextStyle(fontWeight: FontWeight.w600),
                      ),
                      const SizedBox(height: 8),
                      for (final session in health.pendingConfirms)
                        Row(
                          children: [
                            Expanded(
                              child: Text(
                                health.catalog.byId(session.typeId)?.name ??
                                    session.typeId,
                              ),
                            ),
                            DropdownButton<String>(
                              value: session.typeId,
                              items: [
                                for (final type in health.catalog.types)
                                  DropdownMenuItem(
                                    value: type.id,
                                    child: Text(type.name),
                                  ),
                              ],
                              onChanged: (typeId) {
                                if (typeId == null) return;
                                health.confirmWorkout(
                                  session.id,
                                  typeId: typeId,
                                );
                              },
                            ),
                            TextButton(
                              onPressed: () => health.confirmWorkout(session.id),
                              child: const Text('Keep'),
                            ),
                            TextButton(
                              onPressed: () => health.rejectWorkout(session.id),
                              child: const Text('Reject'),
                            ),
                          ],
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

class _BarRow extends StatelessWidget {
  const _BarRow({required this.values});
  final List<double> values;

  @override
  Widget build(BuildContext context) {
    final peak = values.fold<double>(1, (a, b) => a > b ? a : b).clamp(1, 999);
    return SizedBox(
      height: 88,
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.end,
        children: [
          for (final value in values)
            Expanded(
              child: Padding(
                padding: const EdgeInsets.symmetric(horizontal: 1),
                child: Container(
                  height: 12 + 76 * (value / peak).clamp(0, 1),
                  decoration: BoxDecoration(
                    color: Whoop.strain,
                    borderRadius: BorderRadius.circular(4),
                  ),
                ),
              ),
            ),
        ],
      ),
    );
  }
}

class _ZoneRow extends StatelessWidget {
  const _ZoneRow({
    required this.zone,
    required this.minutes,
    required this.total,
  });

  final HrZone zone;
  final int minutes;
  final int total;

  @override
  Widget build(BuildContext context) {
    final share = total == 0 ? 0.0 : minutes / total;
    return Padding(
      padding: const EdgeInsets.only(bottom: 6),
      child: Row(
        children: [
          SizedBox(width: 28, child: Text(zone.name.toUpperCase())),
          Expanded(
            child: LinearProgressIndicator(
              value: share,
              minHeight: 6,
              color: Whoop.strain,
              backgroundColor: Colors.white12,
            ),
          ),
          const SizedBox(width: 8),
          Text('$minutes m', style: const TextStyle(color: Whoop.secondary)),
        ],
      ),
    );
  }
}

class _WorkoutTile extends StatelessWidget {
  const _WorkoutTile({required this.session, required this.catalog});
  final WorkoutSession session;
  final WorkoutCatalog catalog;

  @override
  Widget build(BuildContext context) {
    final type = catalog.byId(session.typeId);
    final label = session.source == WorkoutSource.manual ? 'manual' : 'auto';
    return Padding(
      padding: const EdgeInsets.only(bottom: 8),
      child: WhoopCard(
        child: Row(
          children: [
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    type?.name ?? session.typeId,
                    style: const TextStyle(fontWeight: FontWeight.w600),
                  ),
                  Text(
                    '${session.duration.inMinutes} min · $label',
                    style: const TextStyle(color: Whoop.secondary, fontSize: 13),
                  ),
                ],
              ),
            ),
            if (session.excludedFraction > 0.10)
              const Text('artifacts', style: TextStyle(color: Whoop.peak)),
          ],
        ),
      ),
    );
  }
}
