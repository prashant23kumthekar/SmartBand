# Fitbit Air capture kit for SmartBand

Prepared 20 Dec 2026, after Prashant said he owns a Fitbit Air.
Purpose: get real human comparator data tonight, without waiting for
Phase 0 hardware — while being honest about what it cannot prove.

## What you can and cannot get

| Route | Gives | Does not give |
|---|---|---|
| BLE Heart Rate Service `0x180D` (Share heart rate on) | Live smoothed bpm ~1 s, offline, no account; possibly RR intervals | Raw PPG, raw accel, true beat timing |
| Google Health API (own OAuth client) | History: HR (~1 sample/2 s), HRV samples, sleep sessions/stages, steps, SpO2, breathing rate, RHR | Raw PPG/accel; anything real-time |
| Google Takeout | Full archive, manual | Anything timely |

No route exposes raw PPG or accelerometer. Fitbit outputs are another
algorithm's answers: a **comparator, not ground truth**. Accuracy gates
still need ECG chest strap (HR/HRV) and PSG/diary (sleep).

## Correction to the first answer in chat

Independent captures of the Fitbit Air broadcast report: heavily
smoothed whole-number bpm, **9–15 s lag** behind real HR changes,
breathing modulation erased, RR intervals absent or arithmetic from the
rounded bpm (no usable live HRV), and last value may keep broadcasting
for minutes after removal. Some reviews also say broadcast support is
undocumented/inconsistent. So step 1 is empirical: scan, capture 2 min,
inspect `rr_ms` and lag before planning around it.

Sources (checked 20 Dec 2026):
- https://github.com/AyushSagar16/fitbit-air — BLE 0x180D + Google Health API reader
- http://airpace.io/blog/chest-strap-vs-watch-hrv/ — side-by-side vs Polar H10
- https://developers.google.com/health/data-types/vitals — Google Health API data types
- https://developers.google.com/health/migration/api-specifications — Fitbit -> Google Health mapping

## Run it (laptop, ~2 minutes)

1. Google Health app -> Fitbit Air device -> **Share heart rate** -> on / Always visible.
2. `pip install bleak`
3. `python3 fitbit_air_capture.py --scan`
4. `python3 fitbit_air_capture.py --minutes 10`
   Protocol that reveals the truth fast: 2 min rest, 3 min brisk walk,
   2 min stairs/run, 3 min rest. Note clock times of each transition.
5. Check the CSV: packet rate, `rr_ms` populated or empty, how long bpm
   takes to follow each transition, what happens 30 s after removal.

## Compare against SmartBand

Export SmartBand HR as CSV with `epoch_s,hr_bpm`, wear both (opposite
wrists; note which), same protocol, then:

```bash
python3 compare_hr.py fitbit_air_....csv smartband.csv
```

Reports MAE/bias at zero lag and at best lag. Judge steady-state
segments; transition disagreement mostly measures Fitbit smoothing.

## Best uses, ranked

1. **Sleep/HRV/RHR/breathing night-by-night comparator** via Google
   Health API history — where smoothing hurts least and our algorithms
   (sleep fusion, RMSSD, RHR definition, breathing) need real nights.
2. **Steady-state HR trend** during walk/run (BLE live or API history).
3. **Not** HRV/IBI validation, interval HR, or cadence-lock testing —
   its smoothing hides exactly those failures.

Next build if wanted: Google Health API exporter (needs Prashant's own
Google Cloud OAuth client; read-only scopes
`googlehealth.sleep.readonly` +
`googlehealth.health_metrics_and_measurements.readonly`). Credentials
stay with him; nothing to send in chat.
