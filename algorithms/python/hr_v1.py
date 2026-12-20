#!/usr/bin/env python3
"""HR v1 experiment: v0 spectral candidates + cadence penalty + tracker.

Adds over v0 (see docs/rnd-analysis-2026-12-20.md):
 1. Candidate list (top spectral peaks), not just argmax.
 2. Cadence-proximity penalty using IMU step rate (input, spm).
 3. Temporal tracker: slew-rate limit + slope extrapolation to
    compensate 8 s window lag on ramps.
 4. Confidence reduced when best candidate sits on cadence.

Synthetic only -- design experiment, not validation.
Run: python3 hr_v1.py
"""
from dataclasses import dataclass

import numpy as np
from scipy.signal import butter, sosfilt

from hr_v0 import FS, WINDOW_S, STEP_S, HR_MIN, HR_MAX, synth_ppg, score

CADENCE_PENALTY = 0.55   # score multiplier at exact cadence match
CADENCE_WIDTH = 6.0      # bpm, gaussian width of penalty
SLEW_BPM_S = 8.0        # max tracked HR change per second


@dataclass
class Estimate:
    t_s: float
    hr_bpm: float | None
    confidence: float


def _candidates(seg):
    spec = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), n=4096)) ** 2
    freqs = np.fft.rfftfreq(4096, 1 / FS)
    bpm = freqs * 60
    band = (bpm >= HR_MIN) & (bpm <= HR_MAX)
    idx = np.flatnonzero(band)
    # local maxima in band, top 6 by power
    peaks = [i for i in idx[1:-1]
             if spec[i] >= spec[i - 1] and spec[i] >= spec[i + 1]]
    peaks.sort(key=lambda i: -spec[i])
    total = spec[band].sum() + 1e-12
    out = []
    for i in peaks[:6]:
        a, b, c = spec[i - 1], spec[i], spec[i + 1]
        shift = 0.5 * (a - c) / (a - 2 * b + c + 1e-12)
        hr = bpm[i] + shift * (bpm[1] - bpm[0])
        near = np.abs(bpm - hr) <= 3
        purity = float(spec[near & band].sum() / total)
        out.append((float(hr), float(spec[i] / total), purity))
    return out


def estimate_hr_v1(ppg, cadence_spm=None):
    sos = butter(2, [0.5, 4.0], btype="band", fs=FS, output="sos")
    filt = sosfilt(sos, ppg - np.median(ppg))
    win, step = WINDOW_S * FS, STEP_S * FS
    out = []
    track = None       # tracked HR
    slope = 0.0        # bpm/s, for lag compensation
    for start in range(0, len(filt) - win + 1, step):
        cands = _candidates(filt[start:start + win])
        if not cands:
            out.append(Estimate((start + win) / FS, None, 0.0))
            continue
        scored = []
        for hr, rel_power, purity in cands:
            s = rel_power
            if cadence_spm:
                d = min(abs(hr - cadence_spm),
                        abs(hr - cadence_spm / 2),
                        abs(hr - cadence_spm * 2))
                s *= 1.0 - CADENCE_PENALTY * np.exp(-(d / CADENCE_WIDTH) ** 2)
            if track is not None:
                # prefer candidates near predicted HR
                pred = track + slope
                s *= np.exp(-((hr - pred) / 25.0) ** 2)
            scored.append((s, hr, purity))
        scored.sort(reverse=True)
        _, hr_meas, purity = scored[0]

        if track is None:
            track = hr_meas
            slope = 0.0
        else:
            # Alpha-beta tracker; measurement estimates HR at t-4s.
            track += slope
            residual = float(np.clip(hr_meas - (track - 4 * slope), -32, 32))
            track += 0.5 * residual
            slope = float(np.clip(slope + 0.2 * residual / 4,
                                  -SLEW_BPM_S, SLEW_BPM_S))
        conf = purity
        if cadence_spm and abs(hr_meas - cadence_spm) <= 3:
            conf *= 0.6
        out.append(Estimate((start + win) / FS,
                            float(track) if conf >= 0.15 else None,
                            float(conf)))
    return out


def main():
    print("HR v1 (cadence penalty + tracker) on synthetic PPG\n")
    scenarios = [
        ("Rest 62 bpm", dict(hr_bpm=62), None, 2),
        ("Sleep 54 bpm, low perf", dict(hr_bpm=54, ac=4.0, noise=0.08), None, 2),
        ("Walk 98, cadence 110", dict(hr_bpm=98, cadence_spm=110,
                                      artifact_amp=0.4), 110, 3),
        ("Run 152, cadence 170", dict(hr_bpm=152, cadence_spm=170,
                                      artifact_amp=0.8), 170, 3),
        ("Run cadence-lock 165/168", dict(hr_bpm=165, cadence_spm=168,
                                          artifact_amp=1.2), 168, 3),
        ("HR ramp 70->140", dict(hr_bpm=70, hr_end_bpm=140), None, 3),
        ("HR ramp down 150->80", dict(hr_bpm=150, hr_end_bpm=80), None, 3),
        ("Run HR=cadence 170/170", dict(hr_bpm=170, cadence_spm=170,
                                        artifact_amp=0.8), 170, 3),
    ]
    for name, kw, cad, gate in scenarios:
        ppg, truth = synth_ppg(**kw)
        score(name, estimate_hr_v1(ppg, cadence_spm=cad), truth, gate)


if __name__ == "__main__":
    main()
