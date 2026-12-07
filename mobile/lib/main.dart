import 'package:flutter/material.dart';
import 'package:smartband_companion/band_controller.dart';
import 'package:smartband_companion/health/engine.dart';
import 'package:smartband_companion/screens/app_shell.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  runApp(const SmartBandApp());
}

class SmartBandApp extends StatefulWidget {
  const SmartBandApp({super.key, this.controller, this.health});

  final BandController? controller;
  final HealthEngine? health;

  @override
  State<SmartBandApp> createState() => _SmartBandAppState();
}

class _SmartBandAppState extends State<SmartBandApp> {
  late final BandController _band = widget.controller ?? BandController();
  HealthEngine? _health;
  Object? _loadError;

  @override
  void initState() {
    super.initState();
    _band.start();
    if (widget.health != null) {
      _health = widget.health;
      return;
    }
    HealthEngine.start(_band).then((engine) {
      if (!mounted) return;
      setState(() => _health = engine);
    }).catchError((Object error) {
      if (!mounted) return;
      setState(() => _loadError = error);
    });
  }

  @override
  void dispose() {
    if (widget.health == null) {
      _health?.dispose();
    }
    if (widget.controller == null) {
      _band.dispose();
    }
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final health = _health;
    return MaterialApp(
      title: 'SmartBand',
      debugShowCheckedModeBanner: false,
      theme: ThemeData(
        brightness: Brightness.dark,
        scaffoldBackgroundColor: const Color(0xFF000000),
        colorScheme: const ColorScheme.dark(
          surface: Color(0xFF000000),
          primary: Colors.white,
        ),
        fontFamily: 'Roboto',
      ),
      home: health == null
          ? Scaffold(
              body: Center(
                child: _loadError == null
                    ? const CircularProgressIndicator()
                    : Text('Could not start health data.\n$_loadError'),
              ),
            )
          : AlarmOverlay(
              health: health,
              child: AppShell(band: _band, health: health),
            ),
    );
  }
}
