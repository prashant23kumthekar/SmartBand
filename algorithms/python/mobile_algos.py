#!/usr/bin/env python3
"""Mobile-side algorithm reference (phone computes, band logs).

Pure functions mirroring mobile/mobile_algos.dart:
 - artefact-corrected RMSSD from overnight IBIs, with yield reporting
 - resting HR (lowest stable 10-min mean overnight)
 - sleep/wake epoch classification (activity + HR vs baseline)
 - explainable recovery score vs personal baseline (z-scores)

Design rules (docs/mobile-algorithm-design.md):
 - No metric without a data-quality/yield figure beside it.
 - Below quality gate -> None with reason, never a guessed number.
 - Scores explainable: every component shown to user.

Synthetic self-test: python3 mobile_algos.py
"""
import math
import statistics as st


def rmssd(ibis_ms):
    if len(ibis_ms) < 2:
        return None
    return math.sqrt(st.mean((b - a) ** 2
                             for a, b in zip(ibis_ms, ibis_ms[1:])))


def corrected_rmssd(ibis_ms, quality=None, min_yield=0.90):
    """RMSSD after ectopic/artefact correction.

    Correction: an IBI deviating >20% from local median (5-beat) is
    replaced by that median (interpolation-class correction, cf.
    Kubios threshold methods). Returns (rmssd, yield, corrected_frac)
    or (None, yield, frac) below the yield gate.
    """
    if len(ibis_ms) < 30:
        return None, 0.0, 0.0
    good = [q >= 0.5 for q in quality] if quality else [True] * len(ibis_ms)
    yield_frac = sum(good) / len(good)
    if yield_frac < min_yield:
        return None, yield_frac, 0.0
    seq = [x for x, g in zip(ibis_ms, good) if g]
    out, corrected = [], 0
    for i, x in enumerate(seq):
        lo, hi = max(0, i - 2), min(len(seq), i + 3)
        med = st.median(seq[lo:hi])
        if abs(x - med) / med > 0.20:
            out.append(med)
            corrected += 1
        else:
            out.append(x)
    return rmssd(out), yield_frac, corrected / len(seq)


def resting_hr(hr_epochs_bpm, epoch_s=60, window_min=10):
    """Lowest stable window mean; ignores gaps (None)."""
    w = window_min * 60 // epoch_s
    best = None
    for i in range(len(hr_epochs_bpm) - w + 1):
        seg = hr_epochs_bpm[i:i + w]
        if any(x is None for x in seg):
            continue
        if st.pstdev(seg) > 5:
            continue
        m = st.mean(seg)
        best = m if best is None or m < best else best
    return best


def classify_sleep(epochs, hr_baseline):
    """epochs: list of dicts {activity (0..1), hr}. Returns labels.

    Rule v0 (to be replaced by trained model on PSG-labelled data):
    sleep if activity low AND hr near/below baseline; smoothing
    removes isolated flips (min bout 5 epochs).
    """
    labels = []
    for e in epochs:
        still = e["activity"] < 0.05
        hr_low = e["hr"] is not None and e["hr"] <= hr_baseline + 8
        labels.append("sleep" if still and hr_low else "wake")
    for i in range(2, len(labels) - 2):
        window = labels[i - 2:i + 3]
        if window.count(labels[i]) == 1:
            labels[i] = "wake" if labels[i] == "sleep" else "sleep"
    return labels


def recovery_score(today, baseline):
    """today/baseline: dicts rmssd, resting_hr, sleep_min.
    baseline values are (mean, sd) over trailing 14-28 days.
    Returns (score 0-100, components dict of z-scores)."""
    def z(key, invert=False):
        mean, sd = baseline[key]
        v = (today[key] - mean) / max(sd, 1e-6)
        return -v if invert else v
    parts = {
        "hrv": z("rmssd"),
        "resting_hr": z("resting_hr", invert=True),
        "sleep": z("sleep_min"),
    }
    weights = {"hrv": 0.45, "resting_hr": 0.25, "sleep": 0.30}
    total_z = sum(parts[k] * weights[k] for k in parts)
    score = 100 / (1 + math.exp(-1.2 * total_z))
    return round(score), {k: round(v, 2) for k, v in parts.items()}


def _self_test():
    import random
    rng = random.Random(7)
    # overnight IBIs ~1000ms, true RMSSD ~40ms, 2% ectopics
    ibis, x = [], 1000.0
    for _ in range(2000):
        x += rng.gauss(0, 40)
        x += (1000 - x) * 0.05
        ibis.append(x)
    clean = rmssd(ibis)
    dirty = ibis[:]
    for i in range(0, len(dirty), 50):
        dirty[i] *= 0.6
    raw_dirty = rmssd(dirty)
    corr, y, frac = corrected_rmssd(dirty)
    print(f"RMSSD clean {clean:.1f} ms | with ectopics {raw_dirty:.1f} | "
          f"corrected {corr:.1f} (yield {y:.0%}, corrected {frac:.1%})")
    low_q = [0.9] * 1500 + [0.1] * 500
    print("low-yield gate:", corrected_rmssd(ibis, quality=low_q))

    night_hr = [62] * 60 + [55] * 120 + [58] * 60 + [70] * 30
    print("resting HR:", resting_hr(night_hr), "bpm (expect ~55)")

    epochs = ([{"activity": 0.4, "hr": 78}] * 30
              + [{"activity": 0.01, "hr": 56}] * 420
              + [{"activity": 0.3, "hr": 72}] * 20)
    labels = classify_sleep(epochs, hr_baseline=58)
    print(f"sleep epochs {labels.count('sleep')}/470 (expect ~420)")

    base = {"rmssd": (45, 8), "resting_hr": (56, 2), "sleep_min": (430, 35)}
    print("good day:", recovery_score(
        {"rmssd": 55, "resting_hr": 54, "sleep_min": 460}, base))
    print("bad day:", recovery_score(
        {"rmssd": 32, "resting_hr": 60, "sleep_min": 360}, base))
    print("baseline day:", recovery_score(
        {"rmssd": 45, "resting_hr": 56, "sleep_min": 430}, base))


if __name__ == "__main__":
    _self_test()
