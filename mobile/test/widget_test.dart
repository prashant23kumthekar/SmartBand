import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';
import 'package:smartband_companion/band_controller.dart';
import 'package:smartband_companion/health/engine.dart';
import 'package:smartband_companion/health/irregular.dart';
import 'package:smartband_companion/health/workouts.dart';
import 'package:smartband_companion/main.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  SharedPreferences.setMockInitialValues({});

  HealthEngine previewHealth(BandController band) {
    return HealthEngine.preview(
      band,
      WorkoutCatalog.parse(File('assets/workout_types.json').readAsStringSync()),
    );
  }

  testWidgets('connected preview shows heart rate and steps', (tester) async {
    await tester.binding.setSurfaceSize(const Size(800, 1400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final band = BandController.preview();
    await tester.pumpWidget(
      SmartBandApp(controller: band, health: previewHealth(band)),
    );
    await tester.pump();
    await tester.tap(find.text('Band'));
    await tester.pump();
    expect(find.text('72'), findsWidgets);
    expect(find.text('4.3k'), findsOneWidget);
    expect(find.text('4,281'), findsOneWidget);
    expect(find.text('Live'), findsOneWidget);
    expect(find.text('78%'), findsOneWidget);
    expect(find.text('Upgrade firmware'), findsOneWidget);
    await tester.tap(find.text('Update'));
    await tester.pump();
    expect(find.text('Firmware update'), findsWidgets);
  });

  testWidgets('empty band asks to connect', (tester) async {
    final band = BandController.offline();
    await tester.pumpWidget(
      SmartBandApp(controller: band, health: previewHealth(band)),
    );
    await tester.pump();
    await tester.tap(find.text('Band'));
    await tester.pump();
    expect(find.text('Connect your band'), findsOneWidget);
    expect(find.text('—'), findsWidgets);
  });

  testWidgets('recovery strain and sleep screens show addendum metrics', (tester) async {
    await tester.binding.setSurfaceSize(const Size(400, 900));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final band = BandController.preview();
    final catalog = WorkoutCatalog.parse(
      File('assets/workout_types.json').readAsStringSync(),
    );
    final health = HealthEngine.preview(band, catalog);
    await tester.pumpWidget(SmartBandApp(controller: band, health: health));
    expect(find.text('RECOVERY'), findsOneWidget);
    await tester.tap(find.text('Strain'));
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 300));
    expect(find.textContaining('of 21'), findsOneWidget);
    expect(find.textContaining('not injury predictions'), findsOneWidget);
    await tester.tap(find.text('Sleep'));
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 300));
    expect(find.textContaining('Stages unavailable'), findsNothing);
    expect(find.textContaining('need'), findsWidgets);
  });

  testWidgets('recovery vital tiles open last-night and 7-day graphs', (tester) async {
    await tester.binding.setSurfaceSize(const Size(400, 1100));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final band = BandController.preview();
    final health = previewHealth(band);
    await tester.pumpWidget(SmartBandApp(controller: band, health: health));
    expect(find.textContaining('ms'), findsWidgets);
    expect(find.textContaining('/min'), findsWidgets);
    await tester.tap(find.text('HRV'));
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 300));
    expect(find.text('LAST NIGHT'), findsOneWidget);
    expect(find.text('7 DAYS'), findsOneWidget);
  });

  testWidgets('irregular alert shows emergency copy without AFib claims', (tester) async {
    await tester.binding.setSurfaceSize(const Size(360, 640));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final band = BandController.preview();
    final catalog = WorkoutCatalog.parse(
      File('assets/workout_types.json').readAsStringSync(),
    );
    final health = HealthEngine.preview(band, catalog);
    await tester.pumpWidget(SmartBandApp(controller: band, health: health));
    await tester.tap(find.byIcon(Icons.tune));
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 300));
    await tester.tap(find.text('Irregular pulse pattern'));
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 300));
    expect(find.text(irregularCopy.emergency), findsOneWidget);
    expect(find.textContaining('AFib'), findsNothing);
    expect(irregularCopy.usesForbiddenClaim(irregularCopy.emergency), isFalse);
  });
}
