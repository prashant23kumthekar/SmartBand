# SmartBand Algorithms

In-house PPG algorithms for the SmartBand screenless fitness band
(MAX86141 AFE, no algorithm hub). Accuracy-first: every metric is
gated against a chest-strap reference; low confidence means no
value reported, never a guessed value.

## Layout

```
src/hr/     HR engine (portable C99, no heap/OS - Zephyr-ready)
tests/      Linux test harness: unit tests + synthetic scenarios
python/     Python reference prototype (numpy/scipy)
docs/       HR engine design, PPG software/algorithm architecture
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
