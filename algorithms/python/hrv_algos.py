#!/usr/bin/env python3
"""HRV pipeline v1: PPG beat detection -> IBI -> RMSSD.

Watch side: bandpass, adaptive-threshold peak detection with
parabolic interpolation (sub-sample timing), per-beat quality.
Phone side: artefact correction + yield gate (mobile_algos).

Key question answered here: what sampling rate does IBI timing
need? RMSSD ~40 ms; timing quantisation adds variance directly.
Synthetic PPG from known IBIs at 25/50/100 Hz, with/without
interpolation, noise, low perfusion, motion bursts.

Gate: RMSSD error <=10% (stretch 8%), >=95% gated beats detected.
Synthetic only. Run: python3 hrv_algos.py
"""
import numpy as np
from scipy.signal import butter, sosfilt, find_peaks

from mobile_algos import rmssd, corrected_rmssd


def synth_beats(duration_s=300, mean_ibi_ms=1000, rmssd_ms=40, seed=1):
    rng = np.random.default_rng(seed)
    ibis, x = [], float(mean_ibi_ms)
    while sum(ibis) < duration_s * 1000:
        x += rng.normal(0, rmssd_ms)
        x += (mean_ibi_ms - x) * 0.05     # mean reversion
        # respiratory sinus arrhythmia ~0.25 Hz
        t = sum(ibis) / 1000
        ibis.append(x + 25 * np.sin(2 * np.pi * 0.25 * t))
    return np.array(ibis)


def synth_ppg_from_ibis(ibis_ms, fs=100, ac=10.0, noise=0.15,
                        motion_bursts=0, seed=2):
    rng = np.random.default_rng(seed)
    beat_t = np.cumsum(ibis_ms) / 1000
    duration = beat_t[-1] + 1
    t = np.arange(int(duration * fs)) / fs
    ppg = np.full(len(t), 1000.0)
    for bt in beat_t:
        # pulse waveform: fast rise, exponential decay, dicrotic bump
        dt = t - bt
        m = (dt >= 0) & (dt < 0.8)
        ppg[m] += ac * (np.exp(-dt[m] / 0.18) * (1 - np.exp(-dt[m] / 0.05))
                        + 0.25 * np.exp(-((dt[m] - 0.32) / 0.06) ** 2))
    ppg += rng.normal(0, noise, len(t))
    for _ in range(motion_bursts):
        start = rng.uniform(10, duration - 15)
        m = (t >= start) & (t < start + 5)
        ppg[m] += ac * 1.5 * np.sin(2 * np.pi * 1.8 * t[m])
    return ppg, beat_t


def detect_ibis(ppg, fs, interpolate=True):
    sos = butter(2, [0.5, 4.0], btype="band", fs=fs, output="sos")
    filt = sosfilt(sos, ppg - np.median(ppg))
    # adaptive threshold: rolling percentile via global robust scale
    scale = np.percentile(np.abs(filt), 90)
    peaks, props = find_peaks(filt, height=0.35 * scale,
                              distance=int(0.4 * fs))
    times = peaks / fs
    if interpolate:
        refined = []
        for p in peaks:
            if 0 < p < len(filt) - 1:
                a, b, c = filt[p - 1], filt[p], filt[p + 1]
                shift = 0.5 * (a - c) / (a - 2 * b + c + 1e-12)
                refined.append((p + np.clip(shift, -1, 1)) / fs)
            else:
                refined.append(p / fs)
        times = np.array(refined)
    ibis = np.diff(times) * 1000
    # beat quality: peak height vs scale (proxy; real: morphology,
    # perfusion, motion coincidence)
    heights = props["peak_heights"] / (scale + 1e-9)
    quality = np.clip(heights[1:], 0, 1)
    return ibis, quality


def run_case(name, fs=100, interpolate=True, **kw):
    true_ibis = synth_beats()
    true_rmssd = rmssd(list(true_ibis))
    ppg, _ = synth_ppg_from_ibis(true_ibis, fs=fs, **kw)
    ibis, quality = detect_ibis(ppg, fs, interpolate)
    raw = rmssd(list(ibis))
    corr, yield_frac, corr_frac = corrected_rmssd(
        list(ibis), quality=list(quality))
    det = len(ibis) / len(true_ibis)
    def err(v):
        return f"{100 * (v - true_rmssd) / true_rmssd:+.1f}%" if v else "  gated"
    print(f"{name:38s} beats {det:5.1%}  raw RMSSD {raw:6.1f} ({err(raw)})"
          f"  corrected {corr if corr is None else round(corr,1)}"
          f" ({err(corr)})  yield {yield_frac:.0%}")
    return true_rmssd


def main():
    print("HRV pipeline synthetic evaluation (true RMSSD ~40 ms)\n")
    for fs in (25, 50, 100):
        run_case(f"clean {fs} Hz, no interpolation", fs=fs, interpolate=False)
    for fs in (25, 50, 100):
        run_case(f"clean {fs} Hz, interpolated", fs=fs, interpolate=True)
    run_case("100 Hz low perfusion (ac=3)", ac=3.0)
    run_case("100 Hz noisy (noise=0.5)", noise=0.5)
    run_case("100 Hz + 3 motion bursts", motion_bursts=3)
    run_case("100 Hz + 10 motion bursts", motion_bursts=10)
    # Motion gating: IMU flags burst windows independently of PPG;
    # beats there are excluded, not corrected. Proxy here: IBIs far
    # from median get quality 0 (real system: accel magnitude).
    print()
    for bursts in (3, 10):
        true_ibis = synth_beats()
        ppg, _ = synth_ppg_from_ibis(true_ibis, fs=100,
                                     motion_bursts=bursts)
        ibis, quality = detect_ibis(ppg, 100, True)
        med = np.median(ibis)
        quality = np.where(np.abs(ibis - med) / med > 0.25, 0.1, quality)
        corr, y, _ = corrected_rmssd(list(ibis), quality=list(quality),
                                     min_yield=0.90  # Rev B v0.6 §5.6: 90% valid-beat yield gate)
        print(f"100 Hz + {bursts} bursts, IMU-gated        "
              f"RMSSD {corr:.1f}  yield {y:.0%}")
    print("\ngate: RMSSD error <=10%, >=95% beats in gated windows")


if __name__ == "__main__":
    main()
