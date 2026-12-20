# Breathing rate + resting HR design v1 — 20 December 2026

## Breathing rate (sleep only)

PPG does not measure airflow; breathing modulates it three ways:
amplitude (RIAV), baseline/intensity (RIIV), and beat-interval
frequency via respiratory sinus arrhythmia (RIFV/RSA). Estimator
(`python/resp_rhr_algos.py`) fuses RIIV baseline spectrum with RSA
IBI spectrum over 5-min windows; **agreement between independent
modulations is the confidence** — disagreement = no value.

Synthetic: true 10–20 breaths/min recovered within 0.3/min fused;
motion burst degraded RSA but fusion held. Real-world expectation
from literature: overnight mean RMSE ~1.1/min (Samsung vs PSG,
n=195), MAE 0.46/min (Fitbit vs nasal cannula); severe sleep
apnoea degrades accuracy materially.

Proposed gate (add to accuracy targets): **overnight mean
breathing-rate error ≤1.0 breath/min**, bias ±0.5, yield reported;
no apnoea claim, no daytime breathing rate. Value is trend:
elevated overnight breathing rate flags illness/alcohol/altitude
days before symptoms — pairs with RHR/HRV in recovery context,
shown as component, not diagnosis.

Watch side: reuse overnight 100 Hz PPG windows + IBIs already
logged for HRV — zero extra sensing cost. Phone computes.

Failure modes: shallow breathing (weak modulation), periodic
breathing/apnoea (rate ill-defined — yield drops, honest),
Mayer waves ~0.1 Hz overlapping slow breathing, motion.

## Resting HR: definition is the algorithm

Gate: within ±2 bpm overnight, bias ±1 vs reference. Synthetic
nights (true RHR 54, deep-sleep dips, fragmented nights):

| Definition | Bias | MAE |
|---|---|---|
| Minimum epoch | +0.24 | 0.72 (fragile: one artefact wins) |
| 1st percentile sleep HR | +1.37 | 1.37 |
| Lowest stable 3-min mean | +1.79 | 1.80 |
| **Lowest stable 5-min mean** | **+2.32** | **2.32** |
| Lowest stable 10-min mean | +2.89 | 2.89 |
| 5th percentile | +2.52 | 2.52 |
| Whole-sleep mean | +6.54 | 6.54 |

Findings:
- Definition choice shifts RHR ~3 bpm systematically. Cross-brand
  RHR comparisons are meaningless; **trend within one definition**
  is the product. Definition documented in app/export.
- Longer windows = more stable, more positive bias vs true dip.
  5-min chosen as robustness/bias compromise (changed from 10).
- Minimum/percentile definitions are artefact-fragile on real
  data (one false-low HR epoch sets the night).
- Bias vs "true" depends on reference definition: validate
  against morning supine chest-strap HR and report both.

Confounders shown in app copy: alcohol, illness, heat, late
training, travel — RHR elevation is a signal, not a verdict.
Recovery score uses RHR z-score vs personal baseline, so
definition bias cancels in trend use.
