import 'package:flutter/material.dart';
import 'package:smartband_companion/band_controller.dart';
import 'package:smartband_companion/health/engine.dart';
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
              _MetricTile(
                label: 'HRV',
                value: recovery?.hrvMs == null
                    ? '—'
                    : '${recovery!.hrvMs!.round()} ms',
                note: 'Not on this band yet',
              ),
              _MetricTile(
                label: 'Resting HR',
                value: recovery?.restingHr == null
                    ? '—'
                    : '${recovery!.restingHr} bpm',
                note: 'Overnight samples',
              ),
              _MetricTile(
                label: 'Respiratory rate',
                value: recovery?.respiratoryRate == null
                    ? '—'
                    : '${recovery!.respiratoryRate!.toStringAsFixed(1)} /min',
                note: 'Not on this band yet',
              ),
              _MetricTile(
                label: 'Skin temp',
                value: recovery?.skinTempDelta == null
                    ? '—'
                    : '${recovery!.skinTempDelta!.toStringAsFixed(1)}°',
                note: 'Not on this band yet',
              ),
              const SizedBox(height: 12),
              Text(
                recovery?.partial == true
                    ? 'Partial score from sleep and resting HR. HRV, respiratory rate, and skin temperature are hidden until the band sends them.'
                    : 'Four inputs drive this score.',
                style: const TextStyle(color: Whoop.tertiary, fontSize: 13),
              ),
            ],
          ),
        );
      },
    );
  }
}

class _MetricTile extends StatelessWidget {
  const _MetricTile({
    required this.label,
    required this.value,
    required this.note,
  });

  final String label;
  final String value;
  final String note;

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: const EdgeInsets.only(bottom: 12),
      child: WhoopCard(
        child: Row(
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
            Text(note, style: const TextStyle(color: Whoop.tertiary, fontSize: 12)),
          ],
        ),
      ),
    );
  }
}
