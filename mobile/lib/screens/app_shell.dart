import 'package:flutter/material.dart';
import 'package:smartband_companion/band_controller.dart';
import 'package:smartband_companion/health/engine.dart';
import 'package:smartband_companion/health/irregular.dart';
import 'package:smartband_companion/home_page.dart';
import 'package:smartband_companion/screens/firmware_page.dart';
import 'package:smartband_companion/screens/more_pages.dart';
import 'package:smartband_companion/screens/recovery_page.dart';
import 'package:smartband_companion/screens/sleep_page.dart';
import 'package:smartband_companion/screens/strain_page.dart';
import 'package:smartband_companion/theme.dart';

class AppShell extends StatefulWidget {
  const AppShell({super.key, required this.band, required this.health});

  final BandController band;
  final HealthEngine health;

  @override
  State<AppShell> createState() => _AppShellState();
}

class _AppShellState extends State<AppShell> {
  int _index = 0;

  @override
  Widget build(BuildContext context) {
    return AnimatedBuilder(
      animation: Listenable.merge([widget.band, widget.health]),
      builder: (context, _) {
        final health = widget.health;
        return Scaffold(
          backgroundColor: Whoop.background,
          body: IndexedStack(
            index: _index,
            children: [
              RecoveryPage(health: health, band: widget.band),
              StrainPage(health: health, band: widget.band),
              SleepPage(health: health),
              HomePage(band: widget.band),
              FirmwarePage(band: widget.band, embedded: true),
            ],
          ),
          bottomNavigationBar: NavigationBar(
            selectedIndex: _index,
            onDestinationSelected: (index) => setState(() => _index = index),
            backgroundColor: Whoop.background,
            indicatorColor: Colors.white.withValues(alpha: 0.08),
            destinations: const [
              NavigationDestination(
                icon: Icon(Icons.favorite_border),
                selectedIcon: Icon(Icons.favorite),
                label: 'Recovery',
              ),
              NavigationDestination(
                icon: Icon(Icons.bolt_outlined),
                selectedIcon: Icon(Icons.bolt),
                label: 'Strain',
              ),
              NavigationDestination(
                icon: Icon(Icons.bedtime_outlined),
                selectedIcon: Icon(Icons.bedtime),
                label: 'Sleep',
              ),
              NavigationDestination(
                icon: Icon(Icons.watch_outlined),
                selectedIcon: Icon(Icons.watch),
                label: 'Band',
              ),
              NavigationDestination(
                icon: Icon(Icons.system_update_alt_outlined),
                selectedIcon: Icon(Icons.system_update_alt),
                label: 'Update',
              ),
            ],
          ),
          floatingActionButton: _MoreButton(health: health, band: widget.band),
        );
      },
    );
  }
}

class _MoreButton extends StatelessWidget {
  const _MoreButton({required this.health, required this.band});
  final HealthEngine health;
  final BandController band;

  @override
  Widget build(BuildContext context) {
    final unread = health.unackedEpisodes.isNotEmpty;
    return FloatingActionButton.small(
      backgroundColor: unread ? Whoop.peak : Whoop.card,
      onPressed: () {
        showModalBottomSheet<void>(
          context: context,
          backgroundColor: Whoop.background,
          builder: (context) => MoreSheet(health: health, band: band),
        );
      },
      child: Icon(unread ? Icons.priority_high : Icons.tune, color: Colors.white),
    );
  }
}

class AlarmOverlay extends StatelessWidget {
  const AlarmOverlay({super.key, required this.health, required this.child});
  final HealthEngine health;
  final Widget child;

  @override
  Widget build(BuildContext context) {
    return AnimatedBuilder(
      animation: health,
      builder: (context, _) {
        return Stack(
          children: [
            child,
            if (health.dimScreen)
              const ModalBarrier(color: Color(0x66000000), dismissible: false),
            if (health.alarmFiring)
              Positioned.fill(
                child: Material(
                  color: Colors.black.withValues(alpha: 0.92),
                  child: SafeArea(
                    child: Padding(
                      padding: const EdgeInsets.all(24),
                      child: Column(
                        mainAxisAlignment: MainAxisAlignment.center,
                        children: [
                          const Text(
                            'Silent alarm',
                            style: TextStyle(
                              fontSize: 28,
                              fontWeight: FontWeight.w600,
                            ),
                          ),
                          const SizedBox(height: 8),
                          const Text(
                            'Vibration only. No sound is played.',
                            style: TextStyle(color: Whoop.secondary),
                          ),
                          const SizedBox(height: 28),
                          FilledButton(
                            onPressed: health.dismissAlarm,
                            child: const Text('I am up'),
                          ),
                          if (health.alarm.snoozeMinutes != null) ...[
                            const SizedBox(height: 12),
                            TextButton(
                              onPressed: health.snoozeAlarm,
                              child: Text(
                                'Snooze ${health.alarm.snoozeMinutes} min',
                              ),
                            ),
                          ],
                        ],
                      ),
                    ),
                  ),
                ),
              ),
            if (health.unackedEpisodes.isNotEmpty)
              Positioned(
                left: 16,
                right: 16,
                top: 48,
                child: _PulseBanner(health: health),
              ),
          ],
        );
      },
    );
  }
}

class _PulseBanner extends StatelessWidget {
  const _PulseBanner({required this.health});
  final HealthEngine health;

  @override
  Widget build(BuildContext context) {
    return Material(
      color: Whoop.peak.withValues(alpha: 0.18),
      borderRadius: BorderRadius.circular(16),
      child: InkWell(
        onTap: () {
          Navigator.of(context).push(
            MaterialPageRoute<void>(
              builder: (context) => IrregularPage(health: health),
            ),
          );
        },
        child: Padding(
          padding: const EdgeInsets.all(14),
          child: Text(
            irregularCopy.notification,
            style: const TextStyle(fontWeight: FontWeight.w600),
          ),
        ),
      ),
    );
  }
}
