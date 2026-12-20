# Mobile-side algorithm design v0.1 — 20 December 2026

Phone computes everything recomputable; band logs IBIs, HR epochs,
activity epochs, SpO2 spots, quality flags, gaps. Algorithm
improvements ship via app update and reprocess history — the
no-subscription model means this must run fully on-device,
offline, on low-end Android.

Reference implementation: `python/mobile_algos.py` (CI-scored),
Dart mirror `mobile/mobile_algos.dart` for the Flutter app.
Formulas must stay identical; change Python first, port, diff-test.

## Principles

1. No metric without its data quality/yield beside it.
2. Below quality gate → "not enough clean data", never a guess.
3. Scores explainable: components visible, weights documented.
4. Personal baselines, not population norms, for readiness.
5. Every output carries algo_version; reprocessing is explicit.

## Metrics

### HRV (RMSSD)
- Input: overnight IBIs + per-beat quality from band.
- Gate: ≥90% quality beats in analysis window, else no value.
- Correction: IBI >20% from 5-beat local median → replaced by
  median; corrected fraction reported. (2% ectopics otherwise
  more than double RMSSD — see R&D analysis.)
- Output: RMSSD ms, yield %, corrected %, window used.
- Claim gate: RMSSD error ≤10% vs chest strap on gated data.

### Resting HR
- Lowest stable (SD ≤5 bpm) 10-min mean of overnight 1-min HR
  epochs; gaps excluded, never interpolated.
- Claim gate: ±2 bpm overnight, bias ±1.

### Sleep
- v0 rules: epoch sleep if activity <0.05 and HR ≤ baseline+8;
  5-epoch bout smoothing. Baseline = resting HR + margin.
- Outputs: onset, wake, total sleep, WASO, efficiency.
- No stages until kappa ≥0.5 vs PSG. Report wake specificity in
  validation; optimise for it (industry weakness).
- v1: trained classifier on labelled epochs, participant-split.

### Recovery score
- z-scores vs trailing 14–28 day personal baseline:
  HRV 0.45, sleep duration 0.30, resting HR 0.25 (inverted).
- Logistic map, 50 = baseline day. Components always displayed.
- Cold start: first 14 days "calibrating", components only.
- Not medical; confounders (illness, alcohol, heat, travel)
  surfaced in copy.

### SpO2 (pending Tier decision)
- Band sends red/IR ratio + quality; phone applies calibration.
- Tier A absolute only after desaturation validation; else
  labelled trend or nothing.

## Data contracts (band → phone)

- IBI record: timestamp, ibi_ms, quality 0..1, algo_version.
- HR epoch: timestamp, hr_bpm|null, confidence, mode.
- Activity epoch: timestamp, activity 0..1, steps, cadence.
- Gap record: start, end, reason (off-wrist/low-quality/charging).
- Sync: sequence-checked, resumable; band deletes only after ACK.

## Testing

- Python self-tests synthetic (ectopics, yield gate, resting HR,
  sleep epochs, recovery good/bad/baseline).
- Dart mirror diff-tested against Python on shared vectors
  (to add when Flutter test harness lands).
- Beta: subjective readiness vs recovery components, 20–30 users.
