#!/usr/bin/env python3
"""Sleep tracking v1: epoch classification + sleep-period metrics.

Pipeline (phone-side, 1-min epochs from band):
 activity counts + HR -> Cole-Kripke-style weighted activity score
 -> HR fusion term -> Webster-style rescoring -> sleep period
 detection -> TST / WASO / efficiency / awakenings / onset / offset.

No sleep stages: stage claims need kappa>=0.5 vs PSG (accuracy
targets). Wake specificity is the metric optimised/reported --
industry weakness (sens 88-98%, spec 37-82% in PSG studies).

Synthetic-night evaluation only. Run: python3 sleep_algos.py
"""
import math
import random
import statistics as st

# Cole-Kripke (1992) 1-min kernel, offsets -4..+2
CK_WEIGHTS = [106, 54, 58, 76, 230, 74, 67]
CK_OFFSETS = [-4, -3, -2, -1, 0, 1, 2]


def synth_night(seed=1):
    """One synthetic night 22:00-07:00, 1-min epochs.
    Returns (epochs, truth) epochs: dicts activity 0..1, hr bpm."""
    rng = random.Random(seed)
    # (minutes, label, activity_mu, hr_mu)
    script = [
        (45, "wake", 0.45, 76),    # evening active
        (25, "wake", 0.06, 68),    # in bed, quiet wake (hard case)
        (150, "sleep", 0.015, 56),
        (12, "wake", 0.35, 72),    # bathroom
        (140, "sleep", 0.015, 54),
        (18, "wake", 0.04, 64),    # quiet wake mid-night (hardest)
        (110, "sleep", 0.02, 55),
        (40, "wake", 0.5, 78),     # morning
    ]
    epochs, truth = [], []
    for mins, label, a_mu, hr_mu in script:
        for _ in range(mins):
            a = max(0.0, rng.gauss(a_mu, a_mu * 0.7 + 0.01))
            if label == "sleep" and rng.random() < 0.04:
                a += rng.uniform(0.2, 0.6)   # position change spike
            hr = rng.gauss(hr_mu, 2.5)
            epochs.append({"activity": min(a, 1.0), "hr": hr})
            truth.append(label)
    return epochs, truth


def ck_score(activity):
    """Weighted activity score per epoch (higher = more wake-like)."""
    n = len(activity)
    out = []
    for i in range(n):
        s = 0.0
        for w, off in zip(CK_WEIGHTS, CK_OFFSETS):
            j = i + off
            if 0 <= j < n:
                s += w * activity[j]
        out.append(s / sum(CK_WEIGHTS))
    return out


def webster_rescore(labels):
    """Webster et al. rules (simplified): short sleep bouts inside
    long wake are rescored wake; isolated wake inside sleep stays
    (awakenings are real)."""
    out = labels[:]
    i = 0
    while i < len(out):
        if out[i] == "sleep":
            j = i
            while j < len(out) and out[j] == "sleep":
                j += 1
            bout = j - i
            wake_before = i
            k = i - 1
            while k >= 0 and labels[k] == "wake":
                k -= 1
            wake_before = i - 1 - k
            if bout <= 6 and wake_before >= 15:
                for m in range(i, j):
                    out[m] = "wake"
            i = j
        else:
            i += 1
    # Brief wake (<=2 epochs) bracketed by sleep = movement spike,
    # rescore sleep; longer wake bouts are real awakenings.
    i = 0
    while i < len(out):
        if out[i] == "wake":
            j = i
            while j < len(out) and out[j] == "wake":
                j += 1
            if j - i <= 2 and i > 0 and j < len(out):
                for m in range(i, j):
                    out[m] = "sleep"
            i = j
        else:
            i += 1
    return out


def classify(epochs, hr_baseline=56, act_thresh=0.12, hr_weight=0.10):
    activity = [e["activity"] for e in epochs]
    scores = ck_score(activity)
    labels = []
    for e, s in zip(epochs, scores):
        hr_term = hr_weight / (1 + math.exp(-(e["hr"] - (hr_baseline + 7)) / 3))
        labels.append("wake" if s + hr_term > act_thresh else "sleep")
    return webster_rescore(labels)


def sleep_period(labels):
    """Main sleep period: first to last sleep epoch of the longest
    sleep-dense block. Returns dict of metrics or None."""
    sleep_idx = [i for i, l in enumerate(labels) if l == "sleep"]
    if len(sleep_idx) < 60:
        return None
    onset, offset = sleep_idx[0], sleep_idx[-1]
    period = labels[onset:offset + 1]
    tst = period.count("sleep")
    waso = period.count("wake")
    awakenings = sum(1 for a, b in zip(period, period[1:])
                     if a == "sleep" and b == "wake")
    return {
        "onset_min": onset, "offset_min": offset,
        "tst_min": tst, "waso_min": waso,
        "efficiency_pct": round(100 * tst / len(period), 1),
        "awakenings": awakenings,
    }


def evaluate(labels, truth):
    tp = sum(1 for l, t in zip(labels, truth) if l == t == "sleep")
    fn = sum(1 for l, t in zip(labels, truth) if l == "wake" and t == "sleep")
    tn = sum(1 for l, t in zip(labels, truth) if l == t == "wake")
    fp = sum(1 for l, t in zip(labels, truth) if l == "sleep" and t == "wake")
    return {
        "sensitivity": tp / (tp + fn) if tp + fn else 0,
        "specificity": tn / (tn + fp) if tn + fp else 0,
        "accuracy": (tp + tn) / len(truth),
    }


def main():
    print("Sleep v1 synthetic evaluation (20 nights)\n")
    for name, kw in [
        ("activity only (CK)", dict(hr_weight=0.0, act_thresh=0.08)),
        ("CK + HR fusion (default)", dict()),
    ]:
        sens, spec, acc, tst_err, onset_err = [], [], [], [], []
        for seed in range(20):
            epochs, truth = synth_night(seed)
            labels = classify(epochs, **kw)
            m = evaluate(labels, truth)
            sens.append(m["sensitivity"]); spec.append(m["specificity"])
            acc.append(m["accuracy"])
            pred, true_p = sleep_period(labels), sleep_period(truth)
            if pred and true_p:
                tst_err.append(abs(pred["tst_min"] - true_p["tst_min"]))
                onset_err.append(abs(pred["onset_min"] - true_p["onset_min"]))
        print(f"{name:34s} sens {st.mean(sens):.1%}  spec {st.mean(spec):.1%}"
              f"  acc {st.mean(acc):.1%}  TST err {st.mean(tst_err):.0f} min"
              f"  onset err {st.mean(onset_err):.0f} min")

    epochs, truth = synth_night(1)
    print("\nexample night predicted:", sleep_period(classify(epochs)))
    print("example night truth    :", sleep_period(truth))
    print("\ngates: TST MAE <=30, onset/wake MAE <=20, sens >=90%, spec >=50%")


if __name__ == "__main__":
    main()
