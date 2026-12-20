# Sleep tracking design v1 — 20 December 2026

Goal: Apple-like sleep duration/timing accuracy (TST MAE ≤30 min,
onset/wake MAE ≤20 min, sensitivity ≥90%, wake specificity ≥50%).
**No sleep stages** until kappa ≥0.5 vs PSG — stages from wrist
motion+HR are the least reliable wearable claim and we will not
ship unvalidated numbers.

## What the band logs (watch side)

Per 1-minute epoch, all night, low power:
- Activity: IMU (LSM6DSO-class) activity count / index, steps.
  IMU wake-on-motion + FIFO batching; MCU sleeps between epochs.
- HR epoch + confidence (green PPG duty-cycled; 100 Hz windows
  for IBI/HRV in quality-gated stretches).
- Wear flag, gaps with reason (off-wrist, charging, low quality).

Band does **not** classify sleep in real time for the record —
phone reprocesses epochs, so algorithm improvements apply to
history. Band may run a coarse stillness detector only to switch
PPG duty cycle (power), never as the reported result.

## Phone pipeline (`python/sleep_algos.py`)

1. **Cole-Kripke activity score**: weighted 7-epoch window
   (weights 106/54/58/76/230/74/67, offsets −4..+2; Cole et al.
   1992), normalised to our activity index. Coefficients were
   validated on ActiGraph counts — ours must be re-fit on Phase 1
   data; kernel shape is the prior, not the answer.
2. **HR fusion**: sigmoid term on HR above personal baseline+7 bpm.
   This is what separates quiet wake (lying still, HR up) from
   sleep — the case pure actigraphy fails, and why industry wake
   specificity is only 37–82% vs PSG.
3. **Webster-style rescoring**: short sleep bouts inside long wake
   → wake; brief wake ≤2 epochs inside sleep → sleep (movement
   spikes are not awakenings).
4. **Sleep period + metrics**: onset, offset, total sleep time,
   WASO, efficiency, awakenings. Naps = separate shorter periods
   (v2).

## Synthetic evaluation (20 nights, design experiment only)

Nights include evening activity, quiet in-bed wake, bathroom
bout, quiet mid-night wake, movement spikes in sleep.

| Classifier | Sensitivity | Specificity | TST err | Onset err |
|---|---|---|---|---|
| Activity only (CK) | 95.1% | 74.8% | 17 min | 21 min |
| CK + HR fusion | **98.0%** | **86.0%** | **11 min** | **6 min** |

Parameter sweep finding: HR weight and threshold trade
sensitivity against specificity along a curve; chosen point
(hr_weight 0.10, threshold 0.12) is synthetic-tuned and **will**
move on real data. Report the full curve in validation, pick the
operating point against gates, not accuracy alone — a classifier
that labels everything sleep scores ~91% sensitivity while
detecting zero awakenings.

## Hard cases & failure modes

- **Quiet wake** (insomnia, lying still): HR term helps, cannot
  fully solve. Expect specificity ceiling; honest WASO ranges.
- **Off-wrist on bedside table**: still + no HR → must be gap,
  never sleep. Wear detection gates everything.
- **Partner movement / mattress transfer**: activity without HR
  rise; HR fusion protects.
- **Shift work / naps / split sleep**: period detection must not
  assume 22:00–07:00; longest-block + nap logic, timezone travel.
- **Alcohol/illness**: HR elevated all night → baseline-relative
  HR term misreads sleep as wake. Mitigation: adapt baseline
  per-night (night's own HR percentile) — to test on real data.
- **HR gaps**: classifier degrades to activity-only for those
  epochs; confidence of the night reported with metrics.

## Validation plan

- Reference: PSG subset if budget allows; else validated
  reference device + sleep diary for onset/offset/TST, labelled
  epochs for sensitivity/specificity.
- ≥30 participants, participant-split tuning/test, subgroup
  reporting (age, sex, wrist, skin tone via HR quality).
- Metrics per gates; specificity reported headline, not buried.
- Re-fit CK kernel + HR term on training split only.

## Next steps

1. Activity-index definition from LSM6DSO raw (counts/min spec)
   in Phase 0 capture firmware.
2. Per-night adaptive HR baseline experiment.
3. Nap/split-sleep period detection.
4. Dart mirror once parameters stabilise on real data.
