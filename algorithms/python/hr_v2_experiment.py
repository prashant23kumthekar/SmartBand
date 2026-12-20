#!/usr/bin/env python3
"""HR v2 experiment: NLMS adaptive noise cancellation with IMU reference.

Question: can accelerometer-referenced adaptive cancellation break
cadence-lock (HR 165, cadence 168, artifact 1.2x pulse) where the
v1 cadence penalty cannot, because the two peaks merge within the
8 s window's spectral resolution?

Synthetic accel reference = cadence sinusoid with phase offset and
harmonics, as an IMU would see arm swing. NLMS filter (32 taps)
estimates artifact in PPG from accel reference and subtracts it,
then v1 estimation runs on the cleaned signal.

Synthetic only. Run: python3 hr_v2_experiment.py
"""
import numpy as np
from scipy.signal import butter, sosfilt

from hr_v0 import FS, synth_ppg, score
from hr_v1 import estimate_hr_v1


def synth_accel(duration_s, cadence_spm, phase=0.7, seed=3):
    rng = np.random.default_rng(seed)
    t = np.arange(duration_s * FS) / FS
    f = cadence_spm / 60.0
    acc = (np.sin(2 * np.pi * f * t + phase)
           + 0.4 * np.sin(4 * np.pi * f * t + 1.3)
           + rng.normal(0, 0.05, len(t)))
    return acc


def nlms_cancel(ppg, ref, taps=32, mu=0.05):
    """Adaptive noise canceller: estimate artifact from ref, subtract."""
    sos = butter(2, [0.5, 4.0], btype="band", fs=FS, output="sos")
    y = sosfilt(sos, ppg - np.median(ppg))
    r = sosfilt(sos, ref - np.mean(ref))
    w = np.zeros(taps)
    out = np.zeros_like(y)
    buf = np.zeros(taps)
    for n in range(len(y)):
        buf = np.roll(buf, 1)
        buf[0] = r[n]
        est = w @ buf
        e = y[n] - est
        out[n] = e
        norm = buf @ buf + 1e-6
        w += mu * e * buf / norm
    return out


def main():
    print("HR v2 experiment: NLMS cancellation + v1 estimator\n")
    scenarios = [
        ("Walk 98, cadence 110", dict(hr_bpm=98, cadence_spm=110,
                                      artifact_amp=0.4), 110),
        ("Run 152, cadence 170", dict(hr_bpm=152, cadence_spm=170,
                                      artifact_amp=0.8), 170),
        ("Run cadence-lock 165/168", dict(hr_bpm=165, cadence_spm=168,
                                          artifact_amp=1.2), 168),
        ("Run HR=cadence 170/170", dict(hr_bpm=170, cadence_spm=170,
                                        artifact_amp=0.8), 170),
    ]
    for name, kw, cad in scenarios:
        ppg, truth = synth_ppg(**kw)
        print(f"-- {name} --")
        score("  v1 (penalty+tracker)", estimate_hr_v1(ppg, cad), truth, 3)
        acc = synth_accel(60, cad)
        cleaned = nlms_cancel(ppg, acc)
        # estimate_hr_v1 bandpasses again; cleaned signal is already
        # filtered, double filtering is acceptable for this experiment
        score("  v2 (NLMS + v1)", estimate_hr_v1(cleaned + 1000, cad),
              truth, 3)


if __name__ == "__main__":
    main()
