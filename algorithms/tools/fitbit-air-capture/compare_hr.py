#!/usr/bin/env python3
"""Compare two HR CSVs (e.g. Fitbit Air capture vs SmartBand log).

Both files need epoch_s and hr_bpm columns (fitbit_air_capture.py output
already has them). Because the Fitbit Air broadcast is smoothed and can
lag real HR by ~9-15 s, this searches integer lags and reports the lag
with lowest MAE as well as MAE/bias at zero lag. A large best-lag with
much lower MAE means smoothing delay, not necessarily SmartBand error.

Usage: python3 compare_hr.py fitbit.csv smartband.csv [--max-lag 30]
Stdlib only.
"""
import argparse
import csv
import math


def load(path):
    pts = []
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            try:
                t, hr = float(row["epoch_s"]), float(row["hr_bpm"])
            except (KeyError, TypeError, ValueError):
                continue
            if 30 <= hr <= 220:
                pts.append((t, hr))
    pts.sort()
    return pts


def resample_1hz(pts):
    """Last value per whole second -> {second: hr}."""
    out = {}
    for t, hr in pts:
        out[int(t)] = hr
    return out


def stats(a, b, lag):
    diffs = [a[s] - b[s + lag] for s in a if s + lag in b]
    if len(diffs) < 30:
        return None
    mae = sum(abs(d) for d in diffs) / len(diffs)
    bias = sum(diffs) / len(diffs)
    within5 = 100.0 * sum(1 for d in diffs if abs(d) <= 5) / len(diffs)
    return mae, bias, within5, len(diffs)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("reference", help="e.g. Fitbit Air CSV")
    ap.add_argument("device", help="e.g. SmartBand CSV (epoch_s, hr_bpm)")
    ap.add_argument("--max-lag", type=int, default=30)
    args = ap.parse_args()

    ref = resample_1hz(load(args.reference))
    dev = resample_1hz(load(args.device))
    if not ref or not dev:
        raise SystemExit("One file has no usable epoch_s/hr_bpm rows.")

    zero = stats(dev, ref, 0)
    best = None
    for lag in range(-args.max_lag, args.max_lag + 1):
        s = stats(dev, ref, lag)
        if s and (best is None or s[0] < best[1][0]):
            best = (lag, s)
    if zero:
        print(f"zero lag : MAE {zero[0]:.2f} bpm, bias {zero[1]:+.2f}, "
              f"within +/-5 bpm {zero[2]:.1f}%, n={zero[3]} s")
    if best:
        lag, s = best
        direction = "reference lags device" if lag > 0 else "device lags reference"
        print(f"best lag : {lag:+d} s ({direction}): MAE {s[0]:.2f} bpm, "
              f"bias {s[1]:+.2f}, within +/-5 bpm {s[2]:.1f}%, n={s[3]} s")
    print("Note: comparator agreement, not accuracy vs ECG. Steady-state "
          "segments are meaningful; transitions mostly measure smoothing.")


if __name__ == "__main__":
    main()
