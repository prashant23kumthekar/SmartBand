import 'package:smartband_companion/health/irregular.dart';
import 'package:smartband_companion/health/store.dart';

/// Section 6 / 14.7: never send raw irregular-rhythm signals to the coach.
String coachPromptContext(
  HealthSnapshot snapshot, {
  required bool userAskedAboutPulse,
}) {
  final cardioNote =
      'Cardio load and strain may be included. Do not give medical advice.';
  if (!userAskedAboutPulse || snapshot.episodes.isEmpty) {
    return cardioNote;
  }
  final latest = snapshot.episodes.last;
  return [
    cardioNote,
    'Episode summary only: ${latest.duration.inMinutes} min, '
        '${latest.minBpm}–${latest.maxBpm} bpm, ${latest.start}.',
    'Coach must not give advice about the rhythm feature beyond '
        '"${irregularCopy.coachLimit}".',
  ].join(' ');
}
