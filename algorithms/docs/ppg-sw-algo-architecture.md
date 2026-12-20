# SmartBand — PPG Software & Algorithm Architecture

20 December 2026. MAX86141, Zephyr firmware, in-house algorithms.
Companions: `ppg-sensor-design.md` (optics/electrical),
`sw-algorithm-plan.md` (build phases), `system-architecture.md`.

## 1. Layered architecture

```mermaid
flowchart TD
    A[MAX86141 AFE<br/>green/red/IR LEDs, 2 PDs] --> B[Driver layer<br/>SPI, FIFO, registers]
    I[IMU accel+gyro] --> B
    B --> C[Acquisition service<br/>timestamping, ring buffers, sync]
    C --> D[Signal conditioning<br/>ambient subtraction, bandpass, decimation]
    D --> E[Quality & wear detection<br/>perfusion, SNR, motion level]
    E --> F[Auto-gain control<br/>LED current, integration, ADC range]
    F -.->|config| B
    E --> G[HR engine<br/>fusion, motion cancel, tracking]
    E --> H[IBI engine<br/>beat detect, interpolation]
    E --> S[SpO2 engine<br/>red/IR ratio-of-ratios]
    G --> L[Logger<br/>epochs, IBIs, quality, gaps]
    H --> L
    S --> L
    L --> BLE[BLE sync to phone]
    BLE --> P[Phone: HRV, sleep, scores<br/>recomputed from IBIs/epochs]
```

Rules: algorithms are portable C with no Zephyr/BLE dependency
(host-testable, replayable); driver knows registers, algorithms
know physiology, neither leaks into the other; every output
carries timestamp + quality + algo_version.

## 2. Modules and interfaces

| Module | Input | Output | Rate |
|---|---|---|---|
| `max86141_drv` | mode config | raw samples + FIFO status | ISR-driven |
| `imu_drv` | config | accel/gyro samples | 50–100 Hz |
| `acq` | raw PPG + IMU | time-aligned frames in ring buffers | per sample |
| `cond` | raw frames | filtered PPG per channel, ambient estimate | per sample |
| `quality` | conditioned PPG + IMU | per-channel quality, wear state, motion level | 1 Hz + per window |
| `agc` | quality + amplitude stats | LED/integration/range settings | 0.2–1 Hz loop |
| `hr` | conditioned PPG + IMU + quality | HR bpm + confidence | 1 Hz |
| `ibi` | conditioned green PPG | beat times + IBI ms + beat quality | per beat |
| `spo2` | red/IR PPG + quality | SpO2 % + confidence (gated) | spot / overnight |
| `logger` | epochs/IBIs/events | flash records, seq + CRC | per record |

Frame format (internal): `t_us, ppg[channels], led_current[],
gain_state, imu_xyz, flags`. One clock for PPG and IMU;
skew ≤10 ms verified by tap test.

## 3. Mode state machine

```mermaid
stateDiagram-v2
    [*] --> OffWrist
    OffWrist --> Rest: wear detected
    Rest --> Workout: motion + HR rise / user start
    Workout --> Rest: activity ends
    Rest --> Sleep: stillness + time + HR pattern
    Sleep --> Rest: wake detected
    Rest --> SpO2Spot: user/app request
    SpO2Spot --> Rest: done / timeout
    Rest --> OffWrist: wear lost
    Workout --> OffWrist: wear lost
    Sleep --> OffWrist: wear lost
    Rest --> Charging: charger connected
    Charging --> Rest: charger removed
```

Mode sets AFE config (LEDs, rate, duty cycle) and which engines
run — see mode table in `ppg-sensor-design.md` §7.

## 4. HR algorithm flow (1 Hz output)

```mermaid
flowchart TD
    A[Conditioned PPG<br/>2 PD channels, green bank] --> B[Per-channel quality<br/>perfusion, spectral purity]
    B --> C{Any channel<br/>usable?}
    C -->|No| Z[Output: no HR<br/>quality = low, gap logged]
    C -->|Yes| D[Channel fusion<br/>quality-weighted combine]
    D --> E[Motion cancellation<br/>IMU-reference adaptive / spectral]
    E --> F[Candidate generation<br/>spectral peaks 40-200 bpm]
    F --> G[Cadence-lock check<br/>penalise step-rate harmonics]
    G --> H[Temporal tracking<br/>Kalman/Viterbi, slew-rate limits]
    H --> I[Confidence estimation<br/>SNR, agreement, motion]
    I --> J{Confidence >=<br/>threshold?}
    J -->|Yes| K[Output HR + confidence]
    J -->|No| Z
```

Window: 8 s sliding, 1 s step (tunable). HR lag target ≤15 s on
transitions. Confidence must be calibrated: high-confidence
epochs meet the ≤3 bpm gate; the rest are withheld, not guessed.

## 5. Auto-gain flow

```mermaid
flowchart TD
    A[Measure PPG amplitude<br/>DC level, AC/DC, saturation] --> B{Saturated?}
    B -->|Yes| C[Step down immediately<br/>LED current / integration]
    B -->|No| D{Amplitude in<br/>target range?}
    D -->|Too low| E[Step up within<br/>mode power cap]
    D -->|Too high| F[Step down slowly<br/>save power]
    D -->|In range| G[Hold, hysteresis]
    E --> H{At power cap<br/>and still poor?}
    H -->|Yes| I[Quality flag drops<br/>no silent current increase]
    C --> A
    F --> A
    G --> A
    I --> A
```

Slow loop at rest, freeze during high motion, fast recover after.
Settings logged per epoch for skin-tone subgroup audit.

## 6. IBI / HRV flow (overnight)

```mermaid
flowchart TD
    A[Green PPG 100 Hz<br/>sleep windows] --> B[Bandpass + beat detect<br/>peak/foot with interpolation]
    B --> C[Beat quality scoring<br/>morphology, interval plausibility]
    C --> D[IBI series + quality flags<br/>stored on band]
    D --> E[Sync to phone]
    E --> F[Artefact/ectopic rejection<br/>pre-registered rules]
    F --> G{>=95% beats in<br/>gated windows?}
    G -->|Yes| H[RMSSD + resting HR<br/>algo_version stamped]
    G -->|No| I[No HRV tonight<br/>reason shown in app]
```

IBI resolution ≤4 ms after interpolation; gate RMSSD within
10% of chest strap.

## 7. SpO2 flow

```mermaid
flowchart TD
    A[Red + IR PPG<br/>quality-gated windows] --> B[AC/DC per wavelength]
    B --> C[Ratio-of-ratios R]
    C --> D[Calibration curve<br/>per-device coefficients]
    D --> E{Validation tier}
    E -->|Tier A passed| F[Absolute SpO2 %<br/>Arms <= 2.5 claim]
    E -->|Tier B only| G[Labelled overnight trend<br/>vs personal baseline]
    E -->|Neither| H[SpO2 not shown]
```

Calibration coefficients from desaturation validation only;
never tuned on healthy normoxia users.

## 8. Data flow & buffering

- Ring buffers: PPG frames (seconds), IMU frames (seconds),
  sized for worst-case mode; overflow = explicit gap record +
  diagnostic counter, never silent sample loss.
- Logger records: HR epochs 1 Hz (workout) / periodic (rest),
  IBIs (overnight), SpO2 readings, activity minutes, events.
  Raw PPG only in validation builds.
- Backpressure: BLE sync drains logger; band keeps logging
  during sync; ACK-based deletion only.

## 9. Threading / timing (Zephyr)

| Thread | Priority | Job |
|---|---|---|
| AFE ISR → workqueue | highest | FIFO drain into ring buffer |
| Acquisition | high | timestamp, align PPG/IMU |
| Algorithm | medium | 1 Hz HR, per-beat IBI, AGC loop |
| Logger/BLE | low | flash writes, sync, OTA |

No dynamic allocation in sample path; fixed buffers; algorithm
CPU budget measured per mode (Phase 5 profiling).

## 10. Testing architecture

- Host replay: recorded dataset → same C algorithm code →
  scored vs chest strap by CI harness (per activity/subgroup).
- Python prototypes mirror C interfaces; equivalence tolerance
  defined before porting.
- Unit tests: filters, beat detect on synthetic PPG, AGC state
  transitions, logger gap handling, mode transitions.
- Fault injection: FIFO overflow, sensor disconnect, saturation,
  ambient flood, low battery — behaviour defined, not improvised.

## 11. Open design points

- Motion cancellation method: adaptive filter vs spectral
  subtraction — decided on dataset, Phase 4.
- HR window length vs lag trade-off per mode.
- Fixed-point vs float per module after profiling.
- Confidence threshold tuning per mode (rest stricter than
  workout missingness budget).
