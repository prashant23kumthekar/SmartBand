# HRV design v1 — 20 December 2026

Gate: overnight RMSSD error ≤10% (stretch 8%, WHOOP/Oura class,
better than Apple) vs chest-strap ECG, on quality-gated data with
≥95% of reference beats detected in gated windows. Below gate:
no HRV, no recovery score from HRV — stated plainly in app.

## Pipeline

**Watch (overnight):** green PPG 100 Hz in quality-gated windows
→ bandpass 0.5–4 Hz → adaptive-threshold peak detection →
**parabolic interpolation** for sub-sample beat timing → IBI +
per-beat quality (peak morphology, perfusion index, IMU motion
coincidence) logged. Raw PPG not stored except validation mode.

**Phone:** artefact correction (IBI >20% from 5-beat local median
→ median), yield gate ≥90% quality beats, RMSSD over whole night
and rolling 5-min windows, lnRMSSD for baseline/trend, recovery
component vs personal baseline.

## Synthetic findings (`python/hrv_algos.py`)

True RMSSD 42.0 ms, known IBIs → synthetic PPG → detector:

| Case | RMSSD error | Lesson |
|---|---|---|
| 25 Hz, no interpolation | **+19.2%** | 40 ms quantisation destroys RMSSD |
| 25 Hz, interpolated | −0.5% | interpolation recovers sub-sample timing |
| 50 Hz interpolated | −1.1% | 50 Hz enough *with* interpolation |
| 100 Hz interpolated | −1.2% | margin for morphology/quality |
| Low perfusion / noisy | +1.8% | detector robust at rest |
| +3 motion bursts | +99.5% raw, +39.5% corrected | correction cannot fix motion |
| +3 bursts, IMU-gated | **42.7 ms, yield 92%** | exclude, don't correct |
| +10 bursts, IMU-gated | 47.1 ms, yield 73% | yield drops, value stays honest |

Decisions locked:
1. **Interpolation mandatory** at any sample rate. Peak-sample
   timing is not IBI timing.
2. **100 Hz overnight windows** chosen for quality/morphology
   margin and beat-detection robustness, though 50 Hz +
   interpolation passes synthetic timing. Power cost measured in
   Phase 0; revisit if battery gate fails.
3. **Motion = exclusion.** IMU flags windows; beats there never
   enter RMSSD. Artefact correction is only for isolated
   ectopics/missed beats in clean data.
4. **Yield reported beside every HRV value**, in app and export.

## Why overnight only

Literature: wrist PPG RMSSD matches ECG at rest/sleep (nocturnal
ICC ~0.93) but yield collapses with motion — 79–82% seated,
9–33% hand activity, 0% treadmill in multi-device benchmark.
Daytime spot HRV is posture/talking/caffeine noise. We measure
where the signal is true: asleep, still, same conditions nightly
— which is also what makes trend/baseline meaningful.

## Known biases to validate

- PPG pulse-arrival-time variability adds non-cardiac variance vs
  ECG RR; expect slight RMSSD overestimation, worse at low HRV
  (reported in Polar Vantage validation). Measure, report bias;
  do not silently "correct" without data.
- Ectopic beats are physiology, not always artefact: correction
  fraction reported; high correction → flag, possible referral
  copy (no diagnosis).
- Skin tone / perfusion: LED current auto-gain per user; HRV
  yield by subgroup is a release gate (no subgroup >1.5× error).
- Sleep-stage dependence: RMSSD varies by stage; whole-night
  average + stable-window average both computed, trend uses one
  consistent definition.

## Validation

Chest strap simultaneous overnight, ≥8 users × ≥3 nights pilot,
≥30 before claim. Beat-level matching ±100 ms, yield + agreement
reported together, participant-split tuning. Metrics: RMSSD
error/bias, lnRMSSD ICC, beat detection %, yield % by subgroup.
