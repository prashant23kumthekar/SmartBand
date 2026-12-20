#!/usr/bin/env python3
"""SmartBand HR engine v0 prototype (Python mirror of hr-engine-design.md §8).

v0 scope, deliberately minimal: bandpass 0.5-4.0 Hz -> 8 s window FFT peak
(40-200 bpm) -> spectral-purity confidence. No tracker, no channel fusion,
no motion cancellation: those are v1/v2. This sets the baseline bar the
later versions must beat, and is expected to FAIL cadence-lock scenarios.

Run:  python3 hr_v0.py            # synthetic scenarios + gate scoring
Needs: numpy, scipy. Synthetic data only -- not a validation result.
"""
from dataclasses import dataclass

import numpy as np
from scipy.signal import butter, sosfilt

FS = 50                 # Hz, workout-mode PPG rate
WINDOW_S = 8            # design doc §2.5
STEP_S = 1
HR_MIN, HR_MAX = 40, 200
CONF_MIN = 0.25         # below this, report no HR (gap) rather than a guess


# ---------------------------------------------------------------- estimator
@dataclass
class Estimate:
    t_s: float
    hr_bpm: float | None     # None = withheld (low confidence)
    confidence: float        # 0..1 spectral purity


def estimate_hr(ppg: np.ndarray, fs: int = FS) -> list[Estimate]:
    """1 Hz HR estimates from a raw single-channel PPG stream."""
    sos = butter(2, [0.5, 4.0], btype="band", fs=fs, output="sos")
    filt = sosfilt(sos, ppg - np.median(ppg))   # causal, mirrors firmware
    win, step = WINDOW_S * fs, STEP_S * fs
    out: list[Estimate] = []
    for start in range(0, len(filt) - win + 1, step):
        seg = filt[start:start + win] * np.hanning(win)
        spec = np.abs(np.fft.rfft(seg, n=4096)) ** 2
        freqs = np.fft.rfftfreq(4096, 1 / fs)
        band = (freqs >= HR_MIN / 60) & (freqs <= HR_MAX / 60)
        idx = np.flatnonzero(band)[np.argmax(spec[band])]
        # parabolic interpolation around the peak bin
        if 0 < idx < len(spec) - 1:
            a, b, c = spec[idx - 1], spec[idx], spec[idx + 1]
            shift = 0.5 * (a - c) / (a - 2 * b + c + 1e-12)
        else:
            shift = 0.0
        hr = (freqs[idx] + shift * (freqs[1] - freqs[0])) * 60
        # confidence: fraction of in-band power within +-3 bpm of peak
        near = np.abs(freqs * 60 - hr) <= 3
        conf = float(spec[near & band].sum() / (spec[band].sum() + 1e-12))
        out.append(Estimate(t_s=(start + win) / fs,
                            hr_bpm=float(hr) if conf >= CONF_MIN else None,
                            confidence=conf))
    return out


# ------------------------------------------------------- synthetic PPG data
def synth_ppg(duration_s=60, hr_bpm=62.0, hr_end_bpm=None, cadence_spm=None,
              artifact_amp=0.0, noise=0.05, dc=1000.0, ac=10.0, seed=1):
    """PPG with a pulse waveform (fundamental + harmonic), optional cadence
    motion artifact and noise. Returns (ppg, truth_hr_per_second)."""
    rng = np.random.default_rng(seed)
    t = np.arange(duration_s * FS) / FS
    hr_t = np.linspace(hr_bpm, hr_end_bpm or hr_bpm, len(t))
    phase = 2 * np.pi * np.cumsum(hr_t / 60) / FS
    ppg = dc + ac * (np.sin(phase) + 0.35 * np.sin(2 * phase + 0.6))
    if cadence_spm and artifact_amp:
        ppg = ppg + artifact_amp * ac * np.sin(2 * np.pi * cadence_spm / 60 * t)
    ppg = ppg + rng.normal(0, noise * ac, len(t))
    truth = {s: float(np.interp(s, t, hr_t)) for s in range(duration_s + 1)}
    return ppg, truth


# ------------------------------------------------------------------ scoring
def score(name, estimates, truth, gate_mae):
    errs, missing = [], 0
    for e in estimates:
        if e.hr_bpm is None:
            missing += 1
        else:
            errs.append(e.hr_bpm - truth[round(e.t_s)])
    errs = np.array(errs)
    mae = float(np.mean(np.abs(errs))) if len(errs) else float("nan")
    bias = float(np.mean(errs)) if len(errs) else float("nan")
    miss_pct = 100 * missing / max(len(estimates), 1)
    ok = mae <= gate_mae and abs(bias) <= 2 and miss_pct <= 5
    print(f"{name:<34} MAE {mae:5.2f} bpm  bias {bias:+5.2f}  "
          f"missing {miss_pct:4.1f}%  gate <={gate_mae}  "
          f"{'PASS' if ok else 'FAIL'}")
    return ok


def main():
    print("HR v0 on synthetic PPG (baseline only -- not validation)\n")
    scenarios = [
        # name, synth kwargs, gate
        ("Rest 62 bpm",            dict(hr_bpm=62), 2),
        ("Sleep 54 bpm, low perf", dict(hr_bpm=54, ac=4.0, noise=0.08), 2),
        ("Walk 98, cadence 110",   dict(hr_bpm=98, cadence_spm=110,
                                        artifact_amp=0.4), 3),
        ("Run 152, cadence 170",   dict(hr_bpm=152, cadence_spm=170,
                                        artifact_amp=0.8), 3),
        ("Run cadence-lock 165/168", dict(hr_bpm=165, cadence_spm=168,
                                          artifact_amp=1.2), 3),
        ("HR ramp 70->140",        dict(hr_bpm=70, hr_end_bpm=140), 3),
    ]
    for name, kw, gate in scenarios:
        ppg, truth = synth_ppg(**kw)
        score(name, estimate_hr(ppg), truth, gate)
    print("\nExpected: rest/sleep/walk pass; strong cadence artifact fails --"
          "\nthat failure is the v2 motion-cancellation requirement, "
          "quantified.")


if __name__ == "__main__":
    main()
