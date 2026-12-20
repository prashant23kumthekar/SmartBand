/// Mobile-side algorithms (Flutter app). Mirror of
/// python/mobile_algos.py — keep formulas identical; Python is the
/// reference implementation scored in CI.
///
/// Rules: no metric without yield/quality; below gate -> null with
/// reason; scores explainable via component z-scores.
library;

import 'dart:math' as math;

double? rmssd(List<double> ibisMs) {
  if (ibisMs.length < 2) return null;
  var sum = 0.0;
  for (var i = 1; i < ibisMs.length; i++) {
    final d = ibisMs[i] - ibisMs[i - 1];
    sum += d * d;
  }
  return math.sqrt(sum / (ibisMs.length - 1));
}

class RmssdResult {
  final double? rmssdMs;
  final double yieldFrac;
  final double correctedFrac;
  const RmssdResult(this.rmssdMs, this.yieldFrac, this.correctedFrac);
}

/// Artefact-corrected RMSSD. IBI deviating >20% from 5-beat local
/// median is replaced by that median. Below [minYield] quality-gated
/// beats -> null (show "not enough clean data", never a guess).
RmssdResult correctedRmssd(List<double> ibisMs,
    {List<double>? quality, double minYield = 0.90}) {
  if (ibisMs.length < 30) return const RmssdResult(null, 0, 0);
  final good = quality == null
      ? List.filled(ibisMs.length, true)
      : quality.map((q) => q >= 0.5).toList();
  final yieldFrac = good.where((g) => g).length / good.length;
  if (yieldFrac < minYield) return RmssdResult(null, yieldFrac, 0);
  final seq = [
    for (var i = 0; i < ibisMs.length; i++)
      if (good[i]) ibisMs[i]
  ];
  final out = <double>[];
  var corrected = 0;
  for (var i = 0; i < seq.length; i++) {
    final lo = math.max(0, i - 2), hi = math.min(seq.length, i + 3);
    final window = seq.sublist(lo, hi)..sort();
    final med = window[window.length ~/ 2];
    if ((seq[i] - med).abs() / med > 0.20) {
      out.add(med);
      corrected++;
    } else {
      out.add(seq[i]);
    }
  }
  return RmssdResult(rmssd(out), yieldFrac, corrected / seq.length);
}

/// Lowest stable 10-minute mean HR overnight; null epochs = gaps.
double? restingHr(List<double?> hrEpochsBpm,
    {int epochS = 60, int windowMin = 10}) {
  final w = windowMin * 60 ~/ epochS;
  double? best;
  for (var i = 0; i + w <= hrEpochsBpm.length; i++) {
    final seg = hrEpochsBpm.sublist(i, i + w);
    if (seg.any((x) => x == null)) continue;
    final vals = seg.cast<double>();
    final mean = vals.reduce((a, b) => a + b) / w;
    final sd = math.sqrt(
        vals.map((x) => (x - mean) * (x - mean)).reduce((a, b) => a + b) / w);
    if (sd > 5) continue;
    if (best == null || mean < best) best = mean;
  }
  return best;
}

class RecoveryResult {
  final int score; // 0..100, 50 = personal baseline
  final Map<String, double> components; // z-scores, shown to user
  const RecoveryResult(this.score, this.components);
}

/// Explainable recovery vs trailing 14-28 day personal baseline.
/// [baseline] maps metric -> (mean, sd).
RecoveryResult recoveryScore(Map<String, double> today,
    Map<String, (double, double)> baseline) {
  double z(String key, {bool invert = false}) {
    final (mean, sd) = baseline[key]!;
    final v = (today[key]! - mean) / math.max(sd, 1e-6);
    return invert ? -v : v;
  }

  final parts = {
    'hrv': z('rmssd'),
    'resting_hr': z('resting_hr', invert: true),
    'sleep': z('sleep_min'),
  };
  const weights = {'hrv': 0.45, 'resting_hr': 0.25, 'sleep': 0.30};
  final totalZ =
      parts.entries.map((e) => e.value * weights[e.key]!).reduce((a, b) => a + b);
  final score = (100 / (1 + math.exp(-1.2 * totalZ))).round();
  return RecoveryResult(score, parts);
}
