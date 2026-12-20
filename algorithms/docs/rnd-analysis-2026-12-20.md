# Algorithm R&D analysis — 20 December 2026

Watch-side and mobile-side algorithm work. All results synthetic —
design experiments that set requirements, **not validation**. Real
gates need Phase 0/1 data (raw PPG + IMU + chest strap).

## 1. Watch HR: what v0 proved, what breaks it

v0 (bandpass + 8 s spectral peak + purity confidence) passes
rest/sleep/walk/run synthetic gates and fails two cases by design:

| Scenario | v0 MAE | Gate | Failure mechanism |
|---|---|---|---|
| Cadence-lock HR 165 / cadence 168, artifact 1.2× | 2.84, bias +2.84 | ≤3, bias ±2 | Peaks merge; confidence stays high |
| HR ramp 70→140 in 60 s | 4.80, bias −4.80 | ≤3 | 8 s window centre lags truth ~4 s |

Root causes, quantified:

- **Spectral resolution**: an 8 s window resolves ~7.5 bpm
  (1/8 Hz). HR 165 vs cadence 168 are 3 bpm apart — *inside one
  resolution cell*. No peak-picking refinement separates them;
  zero-padding interpolates, it does not resolve. Longer windows
  resolve better but lag more and smear ramps. This is a physics
  limit of single-channel spectral estimation, not a tuning gap.
- **Window lag**: estimate describes HR at window centre, reported
  at window end → ~4 s stale. At 1.17 bpm/s ramp that is ~4.7 bpm
  bias, matching the observed 4.80.

## 2. v1: candidate scoring + cadence penalty + alpha-beta tracker

Implemented `python/hr_v1.py`, tracker ported to C
(`src/hr/hr_v1.c`, unit-tested).

- Top-6 spectral candidates scored by relative power ×
  cadence-proximity penalty (Gaussian, width 6 bpm, depth 0.55,
  also penalising cadence/2 and cadence×2 harmonics) ×
  tracker-prediction proximity.
- Confidence ×0.6 when estimate sits within 3 bpm of cadence.
- **Alpha-beta tracker** (α=0.5, β=0.2): state = HR + slope;
  residual computed against predicted HR at t−4 s (window centre),
  so slope is learned correctly and output is extrapolated to now.
  First tracker attempt (slope from delta/4) was mathematically
  wrong — slope decayed to zero on a steady ramp, MAE only
  4.80→3.69. Alpha-beta form fixed it.

Results (synthetic):

| Scenario | v0 | v1 | Gate |
|---|---|---|---|
| Rest 62 | 0.02 | 0.02 | PASS |
| Sleep 54 low perfusion | 0.03 | 0.03 | PASS |
| Walk 98 / cadence 110 | 0.69 | 0.39 | PASS |
| Run 152 / cadence 170 | 0.03 | 0.02 | PASS |
| Cadence-lock 165/168 | 2.84 FAIL | 3.00 FAIL | penalty cannot separate merged peaks |
| Ramp 70→140 | 4.80 FAIL | **0.98 PASS** | lag compensated |
| Ramp down 150→80 | — | 0.97 PASS | |
| HR = cadence 170/170 | — | 0.01 PASS | penalty must not reject true HR |

Conclusion: tracker solves lag. Cadence penalty helps when peaks
are separable (walk) but is *fundamentally insufficient* when HR
and cadence are within one resolution cell. That case needs a
second information source: the IMU.

## 3. v2 experiment: NLMS adaptive cancellation (IMU reference)

`python/hr_v2_experiment.py`. Accelerometer reference (cadence
sinusoid + harmonic + noise, phase-shifted) drives an NLMS
adaptive filter estimating the motion artifact in PPG; subtracted
signal feeds v1 estimator. Parameter sweep (taps 8–64,
μ 0.02–0.3):

- μ ≥ 0.3 diverges/destroys signal (walk MAE 98). μ ≤ 0.1 stable.
- Best region: taps 16–32, μ 0.02–0.05.

Results at taps=32, μ=0.05:

| Scenario | v1 | v2 NLMS+v1 |
|---|---|---|
| Walk 98/110 | 0.39 | 0.02 |
| Run 152/170 | 0.02 | 0.03 |
| Cadence-lock 165/168 | 3.00 FAIL | **0.30 PASS** |
| HR = cadence 170/170 | 0.01 | **54.21 FAIL, 74% missing** |

### The HR = cadence problem (key open R&D item)

When HR exactly equals cadence, the canceller cannot distinguish
pulse from artifact — reference is correlated with both — and
subtracts the pulse. This is the known fundamental ambiguity of
adaptive cancellation, also why literature methods add guards:
spectral exclusion (TROIKA/JOSS), gait-phase cancellation +
HMM tracking with asymmetric rise/fall prior and per-second
posterior confidence (WFPV-GA, arXiv:2612.26273, MAE ~2.0–2.5
bpm on IEEE SPC/GalaxyPPG held-out, 63–94% windows reported),
NLMS + adaptive bandpass tracking (Fallet & Vesin 2017,
1.40±0.60 bpm running).

Options to evaluate on real data, in order:
1. **Adaptation guard**: freeze/slow NLMS adaptation when tracked
   HR within ~3 bpm of cadence *and* entering from a known-good
   track (continuity prior). Fails if lock acquired from cold
   start at cadence — then withhold HR (gap beats wrong number).
2. **Dual-path selection**: raw and cancelled estimators in
   parallel; select by tracker consistency + confidence. Naive
   per-second selection tested today *failed* (lock 2.24, eq
   12.13) because cancelled-path tracker diverges silently —
   selection needs state, not per-second voting.
3. **Multi-channel optics**: 2 PDs / multiple green LEDs see
   artifact with different phase/amplitude than pulse; channel
   diversity breaks the ambiguity physically. Strongest argument
   for the 2-PD optical design.
4. **Morphology/harmonic scoring**: pulse waveform has harmonic
   structure artifact sinusoid lacks; score candidates on
   harmonic support.
5. **HMM tracker** with HR-dynamics prior (rises faster than
   falls) replacing alpha-beta in workout mode.

Decision: v2 = NLMS (μ≈0.05, 32 taps, 3-axis references) +
adaptation guard + HMM/alpha-beta tracker, validated on Phase 1
dataset. Do not ship cancellation without the guard.

Compute estimate: NLMS 32 taps × 3 axes at 50 Hz ≈ 5k MAC/s —
negligible on nRF52840. Memory trivial. Power cost is IMU-on
during workout, already budgeted.

## 4. HRV: yield is the metric

Literature (searched 20 Dec 2026): wrist PPG RMSSD at rest can
match ECG within ~10% (Polar Vantage V2 nocturnal LnRMSSD bias
0.17, ICC 0.931), but yield collapses with motion — multi-device
benchmark (Dec 2026) found HRV yield 79–82% seated rest, 9–33%
seated tasks/hand activity, **0% treadmill**. Popular open
pipelines overestimated RMSSD 2.7–4.7× on accepted segments.

Implications locked into mobile design:
- HRV only from overnight quality-gated IBIs; report yield beside
  every value; below 90% yield in window → no HRV that night.
- Artefact correction mandatory: synthetic test, 2% ectopics
  inflated RMSSD 38.9→88.1 ms; local-median correction restored
  38.8 ms. Uncorrected RMSSD is meaningless.
- Beat detection quality (≥95% gated beats) gates the claim,
  per accuracy targets.

## 5. Sleep: specificity is the hard part

Literature: consumer wearables sleep sensitivity 88–98% but wake
specificity 37–82%; actigraphy biased toward sleep, overestimates
total sleep time, underestimates WASO. HR+motion classifiers beat
actigraphy alone (d′ up to 2.35 vs 1.87).

Design response: sleep/wake v0 = activity + HR-vs-baseline rules
with bout smoothing (mobile reference implementation); no stage
claims until kappa ≥0.5 vs PSG. Optimise/report wake specificity
explicitly — it is the differentiator and our gate (≥50%).

## 6. Mobile-side algorithms (implemented reference)

`python/mobile_algos.py` + `mobile/mobile_algos.dart` (identical
formulas, Python is CI reference):

- `corrected_rmssd`: yield gate + ectopic correction (above).
- `resting_hr`: lowest stable 10-min mean overnight, gaps excluded.
- `classify_sleep`: epoch rules + smoothing.
- `recovery_score`: z-scores vs personal 14–28 day baseline
  (HRV 0.45 / sleep 0.30 / resting HR 0.25), logistic to 0–100,
  50 = baseline; components always shown — explainable, no black box.
  Synthetic: good day 78, bad day 10, baseline day 50.

Open: baseline cold-start (first 14 days show components, score
marked "calibrating"); illness/alcohol/heat confounders noted in
UI copy, not modelled; weights to validate against subjective
readiness in beta.

## 7. Next R&D steps (priority order)

1. Phase 0 capture firmware (MAX86141 + IMU sync logging) — every
   algorithm question above needs real data to settle.
2. Expose v0 candidate list in C; move cadence penalty on-device.
3. NLMS in C with adaptation guard; replay equivalence vs Python.
4. IBI detector design (100 Hz overnight) + beat-quality flags.
5. Sleep classifier training plan (PSG-labelled or reference-device
   labelled epochs; participant-split validation).
6. SpO2 ratio-of-ratios + calibration design (Tier decision pending).

## Sources (searched 20 Dec 2026)

- WFPV-GA gait-aware wrist PPG HR, arXiv:2612.26273.
- Fallet & Vesin, Physiol Meas 2017 — NLMS + adaptive bandpass.
- Polar Vantage V2 HR/HRV validity, Sensors 2022 (PMC8747571).
- PPG HRV multi-device benchmark, Sensors Dec 2026.
- Sleep detection HR+motion vs PSG, Sleep 2020 (PMC7355403);
  Basis B1 validation, J Clin Sleep Med 2020 (PMC7849656).
