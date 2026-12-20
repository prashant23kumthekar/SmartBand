#!/usr/bin/env python3
"""Breathing rate + resting HR (RHR) v1.

Breathing rate (sleep only): PPG carries respiration in three
modulations -- amplitude (RIAV), baseline/intensity (RIIV),
frequency/RSA (RIFV). Estimator fuses pulse-amplitude envelope
spectrum with IBI (RSA) spectrum; agreement between the two is
the confidence. Gate proposed: overnight mean error <=1
breath/min vs reference (literature: Fitbit MAE 0.46, Samsung
RMSE 1.13 overnight vs PSG).

RHR: compare definitions on synthetic nights with known true
resting HR -- lowest stable 10-min mean (current), 5th percentile
of sleep HR, median of lowest quartile, whole-sleep mean.
Gate: within +-2 bpm, bias +-1.

Synthetic only. Run: python3 resp_rhr_algos.py
"""
import numpy as np
from scipy.signal import butter, sosfilt, find_peaks

from hrv_algos import synth_beats, synth_ppg_from_ibis, detect_ibis
from mobile_algos import resting_hr


# ---------- breathing rate ----------

def synth_resp_ppg(resp_bpm=14, duration_s=300, fs=100, seed=3,
                   motion=False):
    """PPG with respiratory amplitude+baseline modulation and RSA."""
    rng = np.random.default_rng(seed)
    ibis = synth_beats(duration_s=duration_s, seed=seed)
    # add RSA at resp frequency to IBIs
    t_beat = np.cumsum(ibis) / 1000
    ibis = ibis + 30 * np.sin(2 * np.pi * resp_bpm / 60 * t_beat)
    ppg, beat_t = synth_ppg_from_ibis(ibis, fs=fs, seed=seed)
    t = np.arange(len(ppg)) / fs
    # RIIV baseline wander + RIAV via multiplicative envelope approx
    ppg = ppg + 6 * np.sin(2 * np.pi * resp_bpm / 60 * t + 0.8)
    if motion:
        ppg = ppg + 8 * np.sin(2 * np.pi * 0.9 * t) * (t > 100) * (t < 160)
    ppg += rng.normal(0, 0.1, len(t))
    return ppg, fs


def _spectral_peak(sig, fs, lo=0.08, hi=0.5):
    """Dominant frequency in breathing band + purity confidence."""
    sig = sig - np.mean(sig)
    win = sig * np.hanning(len(sig))
    spec = np.abs(np.fft.rfft(win, n=8192)) ** 2
    freqs = np.fft.rfftfreq(8192, 1 / fs)
    band = (freqs >= lo) & (freqs <= hi)
    idx = np.flatnonzero(band)[np.argmax(spec[band])]
    purity = spec[idx] / (spec[band].sum() + 1e-12)
    return freqs[idx] * 60, float(purity)


def estimate_resp(ppg, fs=100):
    # RIIV: lowpass baseline
    sos = butter(2, [0.05, 0.6], btype="band", fs=fs, output="sos")
    baseline = sosfilt(sos, ppg)
    riiv_bpm, riiv_conf = _spectral_peak(baseline[fs * 10:], fs)
    # RIFV/RSA: IBI series spectrum (resample IBIs at 4 Hz)
    ibis, _ = detect_ibis(ppg, fs, interpolate=True)
    t_ibi = np.cumsum(ibis) / 1000
    t_uniform = np.arange(t_ibi[0], t_ibi[-1], 0.25)
    ibi_uniform = np.interp(t_uniform, t_ibi, ibis)
    rifv_bpm, rifv_conf = _spectral_peak(ibi_uniform, 4.0)
    agree = abs(riiv_bpm - rifv_bpm) <= 1.5
    fused = (riiv_bpm * riiv_conf + rifv_bpm * rifv_conf) / \
            (riiv_conf + rifv_conf + 1e-12) if agree else None
    return {"riiv": riiv_bpm, "rifv": rifv_bpm, "fused": fused,
            "agree": agree, "conf": (riiv_conf + rifv_conf) / 2}


# ---------- resting HR ----------

def synth_night_hr(true_rhr=54, seed=1, fragmented=False):
    """1-min HR epochs: evening, sleep (dips to RHR), wake bouts, morning."""
    rng = np.random.default_rng(seed)
    epochs = []
    epochs += list(rng.normal(74, 3, 45))          # evening
    for block in range(4):                          # sleep blocks
        base = true_rhr + rng.uniform(2, 6)
        seg = base + 4 * np.sin(np.linspace(0, 3, 100)) \
            + rng.normal(0, 1.5, 100)
        seg[40:55] -= (base - true_rhr)             # deep-sleep dip to RHR
        epochs += list(seg)
        if fragmented:
            epochs += list(rng.normal(72, 3, 15))   # wake bout
    epochs += list(rng.normal(78, 3, 40))           # morning
    return [float(x) for x in epochs]


def rhr_methods(epochs, sleep_slice=slice(45, 445)):
    sleep = np.array(epochs[sleep_slice])
    return {
        "lowest stable 10-min": resting_hr(epochs),
        "5th percentile sleep": float(np.percentile(sleep, 5)),
        "median lowest quartile": float(np.median(
            sleep[sleep <= np.percentile(sleep, 25)])),
        "whole-sleep mean": float(np.mean(sleep)),
        "minimum epoch": float(np.min(sleep)),
    }


def main():
    print("Breathing rate synthetic (sleep, 5-min windows)\n")
    for resp in (10, 12, 14, 16, 18, 20):
        ppg, fs = synth_resp_ppg(resp_bpm=resp, seed=resp)
        r = estimate_resp(ppg, fs)
        print(f"true {resp:2d}/min  RIIV {r['riiv']:.1f}  RSA {r['rifv']:.1f}"
              f"  fused {r['fused'] if r['fused'] is None else round(r['fused'],1)}"
              f"  agree {r['agree']}")
    ppg, fs = synth_resp_ppg(resp_bpm=14, motion=True)
    r = estimate_resp(ppg, fs)
    print(f"true 14/min + motion burst  RIIV {r['riiv']:.1f}  RSA {r['rifv']:.1f}"
          f"  fused {r['fused']}  agree {r['agree']}")

    print("\nRHR definitions, 20 synthetic nights, true RHR 54 bpm\n")
    methods = {}
    for seed in range(20):
        epochs = synth_night_hr(54, seed=seed, fragmented=(seed % 3 == 0))
        for name, val in rhr_methods(epochs).items():
            methods.setdefault(name, []).append(val - 54)
    for name, errs in methods.items():
        errs = np.array(errs)
        print(f"{name:26s} bias {errs.mean():+.2f}  MAE {np.abs(errs).mean():.2f}"
              f"  max {np.abs(errs).max():.2f} bpm")
    print("\ngates: resp overnight mean err <=1/min; RHR within +-2, bias +-1")


if __name__ == "__main__":
    main()
