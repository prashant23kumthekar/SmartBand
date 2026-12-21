# SmartBand Algorithms

In-house PPG algorithms for the SmartBand screenless fitness band
(MAX86141 AFE, no algorithm hub). Accuracy-first: every metric is
gated against a chest-strap reference; low confidence means no
value reported, never a guessed value.

## Layout

```
src/hr/     HR engine (portable C99, no heap/OS - Zephyr-ready)
tests/      Linux test harness: unit tests + synthetic scenarios
python/     Python reference prototypes (numpy/scipy): HR v0/v1,
            NLMS v2 experiment, mobile-side algorithms
mobile/     Dart mirror of mobile algorithms (Flutter app)
docs/       HR engine design, PPG architecture, R&D analysis,
            mobile algorithm design
```

## Build & test (Linux)

```sh
make test          # unit tests + synthetic scenario gates
make python-test   # Python reference (needs numpy, scipy)
make clean
```

Requires gcc and libm. No other dependencies for the C code.

## HR v0 baseline

Bandpass 0.5–4.0 Hz → 8 s window spectral peak (40–200 bpm,
Goertzel bank in C, FFT in Python) → spectral-purity confidence.
Streaming API: `hr_v0_init()` → `hr_v0_push(sample)` at 50 Hz →
`hr_v0_poll()` for 1 Hz HR + confidence.

Synthetic results (not validation): rest/sleep/walk/run pass
accuracy gates; cadence-lock bias and ramp lag fail as expected —
those define the v1 tracker/cadence-penalty and v2 IMU motion
cancellation work. See `docs/hr-engine-design.md`.

## Roadmap

- v1: channel quality/fusion, tracker, calibrated confidence
- v2: IMU motion cancellation, cadence-lock rejection
- Then: IBI/HRV, sleep/steps, SpO2 — each gated before any claim

## HR v1 / v2 R&D (20 Dec 2026)

v1 adds candidate scoring, cadence penalty and an alpha-beta
tracker (C: `src/hr/hr_v1.c`): ramp lag error 4.80 -> 0.98 bpm.
Cadence-lock within one spectral resolution cell needs IMU
reference: NLMS adaptive cancellation experiment breaks it
(3.00 -> 0.30 bpm) but destroys HR when HR exactly equals
cadence — adaptation guard required. Full analysis:
`docs/rnd-analysis-2026-12-20.md`.

## Mobile-side algorithms

RMSSD with yield gate + artefact correction, resting HR,
sleep/wake epochs, explainable recovery score vs personal
baseline. Python reference + Dart mirror; design in
`docs/mobile-algorithm-design.md`.


Rev B v0.6 alignment: slew clamp 3 bpm/s, cadence band 6 bpm, HRV 90% yield gate; new `src/common/band_types.h`, `src/ppg/dsp_ppg`, `src/ppg/alg_sqi` with host tests. See `docs/REVB_V06_ALIGNMENT.md` at repo root.
