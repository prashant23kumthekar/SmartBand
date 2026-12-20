# SmartBand — HR Engine Detailed Design

20 December 2026. Portable C, host-replayable, 1 Hz output.
Gates: MAE ≤2 bpm rest/sleep, ≤3 bpm walk/run/cycle, bias ±2,
missing ≤5%, HR lag ≤15 s, no subgroup >1.5× overall MAE.

## 1. Interface

```c
typedef struct {
    uint64_t t_us;
    float    ppg[HR_MAX_CH];      // conditioned green channels
    float    accel[3];            // g, time-aligned
    float    gyro[3];             // dps (optional)
    uint8_t  ch_quality[HR_MAX_CH];
    uint8_t  wear;                // 0 off, 1 on, 2 uncertain
} hr_input_frame_t;

typedef struct {
    uint64_t t_us;
    uint16_t hr_bpm;              // 0 = no value
    uint8_t  confidence;          // 0-100, calibrated
    uint8_t  state;               // SEARCHING/TRACKING/LOST
    uint16_t cadence_spm;         // for diagnostics/cadence check
    uint8_t  algo_version;
} hr_output_t;

void hr_init(const hr_config_t *cfg);
void hr_push_frame(const hr_input_frame_t *f);   // per sample
bool hr_poll_output(hr_output_t *out);           // 1 Hz
```

No dynamic allocation, no OS calls, fixed buffers. Same code in
Python-prototype mirror, host replay, and firmware.

## 2. Pipeline stages

### 2.1 Preprocessing (per channel, per sample)
- Ambient subtraction using interleaved LED-off sample.
- DC removal / detrending; bandpass 0.5–4.0 Hz (2nd-order
  Butterworth HP + LP, coefficients per sample rate 25/50/100 Hz).
- Normalisation by DC level → perfusion-relative signal, so
  channels and skin tones are comparable.
- Saturation/flatline detection → channel marked invalid.

### 2.2 Channel quality (1 Hz)
Per channel: perfusion index (AC/DC), spectral purity (peak power
/ total band power), clipping %, motion level from IMU.
Quality 0–100; below threshold channel excluded from fusion.

### 2.3 Channel fusion
Quality-weighted combination of PD channels; if one channel
dominates (>2× quality), use it alone (avoids diluting a clean
channel with a noisy one). Fusion weights logged in debug builds.

### 2.4 Motion cancellation (v2; v0/v1 skip)
Two candidates, decided on dataset:
- **A. Spectral subtraction:** accel spectrum estimated per window;
  PPG spectral peaks coincident with accel peaks/harmonics are
  attenuated before candidate scoring. Cheap, robust, coarse.
- **B. Adaptive filtering (NLMS):** accel axes as noise references,
  time-domain cancellation. Better when artifact is correlated,
  risk of cancelling true pulse when HR ≈ cadence.
Start with A; add B only if A misses running gate.

### 2.5 Candidate generation (1 Hz, 8 s window, 1 s step)
- FFT (512-pt at 64 Hz effective after decimation, or Goertzel
  bank over 40–200 bpm in 1 bpm steps — evaluate CPU).
- Peak picking: top N=5 peaks with harmonic check (peak at 2f
  supports f; subharmonic ambiguity resolved by tracker history).
- Each candidate: bpm, spectral power, prominence, harmonic score.

### 2.6 Candidate scoring
```
score = w1*spectral_prominence
      + w2*harmonic_support
      + w3*channel_agreement      (both PDs see same peak)
      - w4*cadence_proximity      (penalty near step rate/harmonics)
      - w5*motion_coincidence     (peak matches accel spectrum)
      - w6*distance_from_track    (implausible jump from current HR)
```
Weights tuned on training split only; frozen before validation.
Cadence from IMU step detector; penalty waived if PPG evidence
overwhelming (HR legitimately near cadence happens).

### 2.7 Temporal tracking
State: current HR estimate + uncertainty + state
(SEARCHING/TRACKING/LOST).
- TRACKING: accept candidate within slew limit (e.g. ±8 bpm/s at
  workout onset, ±3 bpm/s steady — tunable per mode); smooth with
  Kalman-style update weighted by candidate score.
- SEARCHING (start/lost): require K consistent candidates
  (e.g. 3 of 4 s within ±5 bpm) before first output.
- LOST: no acceptable candidate for T seconds → output no-HR,
  widen search; never hold stale HR beyond T_hold (e.g. 5 s
  workout, 10 s rest) — stale HR is a wrong HR.
- Re-acquisition fast path after brief dropout if candidate near
  pre-dropout HR with high score.

### 2.8 Confidence
Computed from: spectral purity, channel agreement, motion level,
tracker consistency, perfusion. Calibrated on validation data so
confidence ≥ threshold ⇒ epoch meets gate with high probability.
Threshold per mode; withheld epochs count as missing (≤5% budget)
— confidence tuning trades missing vs wrong, wrong is worse.

## 3. Mode parameters

| Parameter | Rest | Workout | Sleep |
|---|---|---|---|
| PPG rate | 25 Hz bursts | 50–100 Hz | 25–100 Hz windows |
| Window | 8 s | 8 s (6 s option) | 10 s |
| Slew limit | ±3 bpm/s | ±8 bpm/s | ±2 bpm/s |
| Confidence threshold | high | medium | high |
| Hold stale max | 10 s | 5 s | 15 s |

## 4. Failure modes & behaviour

| Failure | Detection | Behaviour |
|---|---|---|
| Off-wrist | wear=0, no perfusion | no HR, sensors duty-cycle down |
| Loose fit | low perfusion, high motion sensitivity | confidence drops, prompt in app |
| Cadence lock | HR ≈ cadence, accel-coincident peak | penalty + tracker resistance |
| Saturation (sunlight) | clipping % | channel invalid, AGC step-down |
| Cold/low perfusion | AC/DC very low | AGC up to cap, then no-HR |
| Arrhythmia-like irregularity | IBI variance high | HR still reported; no diagnosis, no HRV claim from that window |

## 5. Compute / memory budget (to verify by profiling)

- FFT/Goertzel 1 Hz + per-sample filtering: target <5% CPU at
  64 MHz-class MCU in workout mode.
- Buffers: 8 s × 100 Hz × (2 PPG + 3 accel) floats ≈ 16 KB;
  fixed allocation, no heap in sample path.
- Fixed-point conversion only if profiling demands; float first
  for correctness, equivalence test before/after.

## 6. Tuning parameters (single config struct)

Bandpass corners, window/step, quality thresholds, fusion rule,
scoring weights w1–w6, slew limits, K-of-N acquire rule, hold
times, confidence thresholds per mode. Every parameter change =
CI scoring run on validation split; delta recorded.

## 7. Test plan

- Unit: filters (impulse/step), candidate scoring on synthetic
  spectra, tracker transitions, confidence monotonicity.
- Replay: dataset v1+ scored per activity/subgroup; gates as
  pass/fail in CI.
- Synthetic stress: PPG + injected cadence artifact, dropout,
  saturation, HR ramps — known ground truth.
- Live: repeat-session comparison offline vs on-device output.

## 8. Version roadmap

- **v0:** preprocessing + FFT peak + basic confidence (baseline).
- **v1:** quality, fusion, AGC interaction, tracker, calibrated
  confidence → rest/walk gates.
- **v2:** motion cancellation A (then B if needed), cadence
  penalty, harmonic scoring → run/cycle gates.
- **v3 (only if data demands):** learned candidate scorer trained
  on participant-split data, must beat v2 on held-out users.
