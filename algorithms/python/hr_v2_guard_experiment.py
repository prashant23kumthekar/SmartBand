#!/usr/bin/env python3
"""HR v2 guard experiment: NLMS adaptation freeze near cadence.

Open item from docs/rnd-analysis-2026-12-20.md: plain NLMS breaks
cadence-lock (165/168) but destroys the pulse when HR == cadence
(170/170, MAE 54, 74% missing), because the IMU reference is then
correlated with pulse and artifact alike.

Guard tested here (option 1 in that doc): freeze NLMS weight
adaptation when the tracked HR is within FREEZE_BAND bpm of cadence,
but only if the track was first established while HR was clearly
away from cadence ("known-good track", continuity prior). Weights
learned before equality keep subtracting the artifact without
learning to subtract the pulse. Cold start at HR == cadence has no
known-good track: withhold HR (gap beats a wrong number).

Scenarios (synthetic only, 120 s, cadence 170 spm, artifact 0.8x):
 A approach-and-hold: HR 150 -> ramp to 170 -> hold at cadence.
 B cross-through:     HR 150 -> ramp through 170 -> 185.
 C cold start:        HR == cadence from t=0.
Each scored for plain NLMS vs guarded NLMS on the equality segment.

Run: python3 hr_v2_guard_experiment.py
"""
import numpy as np
from scipy.signal import butter, sosfilt

from hr_v0 import FS, score
from hr_v1 import estimate_hr_v1
from hr_v2_experiment import synth_accel

CADENCE = 170
FREEZE_BAND = 5.0    # bpm: freeze adaptation inside this of cadence
KNOWN_GOOD = 8.0     # bpm: track counts as known-good beyond this


def synth_traj(segments, cadence=CADENCE, artifact_amp=0.8, seed=1):
    """segments: [(duration_s, hr_start, hr_end)]; returns ppg, truth dict."""
    rng = np.random.default_rng(seed)
    hr_t = np.concatenate([
        np.linspace(a, b, d * FS, endpoint=False) for d, a, b in segments])
    t = np.arange(len(hr_t)) / FS
    phase = 2 * np.pi * np.cumsum(hr_t / 60) / FS
    ppg = 1000 + 10 * (np.sin(phase) + 0.35 * np.sin(2 * phase + 0.6))
    ppg = ppg + artifact_amp * 10 * np.sin(2 * np.pi * cadence / 60 * t)
    ppg = ppg + rng.normal(0, 0.5, len(t))
    truth = {s: float(hr_t[min(s * FS, len(hr_t) - 1)])
             for s in range(int(t[-1]) + 2)}
    return ppg, truth


def guarded_cancel(ppg, ref, cadence=CADENCE, taps=32, mu=0.05,
                   guard=True):
    """NLMS in 1 s blocks; guard freezes adaptation near cadence.

    Returns (cleaned, withhold_from_s or None). withhold is set when
    guard is on and no known-good track was ever established while
    HR sits on cadence (cold start) -- caller must report gaps.
    """
    sos = butter(2, [0.5, 4.0], btype="band", fs=FS, output="sos")
    y = sosfilt(sos, ppg - np.median(ppg))
    r = sosfilt(sos, ref - np.mean(ref))
    w = np.zeros(taps)
    buf = np.zeros(taps)
    out = np.zeros_like(y)
    known_good = False
    frozen_s = 0
    for sec in range(len(y) // FS):
        # track estimate from cleaned signal so far (last estimate)
        track = None
        if sec >= 8:
            ests = estimate_hr_v1(out[:sec * FS] + 1000, cadence)
            vals = [e.hr_bpm for e in ests if e.hr_bpm is not None]
            track = vals[-1] if vals else None
        freeze = False
        if guard and track is not None:
            if abs(track - cadence) > KNOWN_GOOD:
                known_good = True
            elif known_good and abs(track - cadence) <= FREEZE_BAND:
                freeze = True
                frozen_s += 1
        for n in range(sec * FS, (sec + 1) * FS):
            buf = np.roll(buf, 1)
            buf[0] = r[n]
            e = y[n] - w @ buf
            out[n] = e
            if not freeze:
                w += mu * e * buf / (buf @ buf + 1e-6)
    return out, known_good, frozen_s


def run(name, segments, eq_window):
    ppg, truth = synth_traj(segments)
    dur = sum(d for d, _, _ in segments)
    acc = synth_accel(dur, CADENCE)
    print(f"-- {name} (scored {eq_window[0]}-{eq_window[1]}s) --")
    for label, guard in [("plain NLMS", False), ("guarded NLMS", True)]:
        cleaned, known_good, frozen = guarded_cancel(ppg, acc, guard=guard)
        ests = estimate_hr_v1(cleaned + 1000, CADENCE)
        seg = [e for e in ests if eq_window[0] <= e.t_s <= eq_window[1]]
        if guard and not known_good:
            # cold start on cadence: withhold rather than guess
            seg = [type(e)(e.t_s, None, e.confidence) for e in seg]
            print(f"  {label}: no known-good track -> HR withheld (gap)")
        score(f"  {label}", seg, truth, 3)
        if guard:
            print(f"    (adaptation frozen {frozen}s of {dur}s)")


def main():
    print("HR v2 guard experiment: adaptation freeze near cadence\n")
    # A: settle 150, ramp 20s to 170, hold 50s at cadence
    run("A approach-and-hold 150->170=cadence",
        [(30, 150, 150), (20, 150, 170), (50, 170, 170)], (60, 100))
    # B: settle 150, ramp 40s through cadence to 185, hold
    run("B cross-through 150->185, cadence 170",
        [(30, 150, 150), (40, 150, 185), (30, 185, 185)], (45, 75))
    # C: cold start exactly on cadence
    run("C cold start HR=cadence=170",
        [(60, 170, 170)], (15, 60))


if __name__ == "__main__":
    main()
