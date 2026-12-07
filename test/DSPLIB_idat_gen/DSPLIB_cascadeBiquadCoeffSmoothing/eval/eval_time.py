# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

"""Time-varying output: the kernel's direct form recursion (fp64 state, the fp32 coefficients the kernel wrote for each block)
on tones (20, 100, 1k, 5k Hz) and white noise, the set arriving after 4096 settled samples.
  tone overshoot: output envelope over the larger end gain (floored 40 dB below the peak), dB
  splatter:       energy of (output - the tone through each block's frozen response) relative to the tone, dB
  noise peak:     max |y| over the l1 norm (worst-case gain) of the larger end point; > 1 means the ramp produced a
                  peak that neither end filter can produce"""
import numpy as np
from scipy.signal import lfilter
import eval_common as E
from eval_common import cbcs

SETTLE = 4096
TONES = (20.0, 100.0, 1000.0, 5000.0)
COUNTS = {"random": 120, "lowHpf": 80, "highQ": 80, "realComplex": 80, "cascade4": 40}
NOISE_PEAK_MAX = 1.0  # kernel: the noise peak stays within the end filters' l1 bound


def rows_of(outs, hold=64):
    pre = np.repeat(outs[:1], SETTLE // E.BLOCK, axis=0)
    post = np.repeat(outs[-1:], hold, axis=0)
    return np.concatenate([pre, outs[1:], post])


def run_hp(rows, x):
    """y = K x + Sa, Sa' = Fa x + Sb + Gaa Sa, Sb' = Fb x + Gab Sa + Gaa Sb, per stage in order. rows [blk, n, S, 5]."""
    nBlk, n, S, _ = rows.shape
    rows = rows.astype(np.float64)
    sa, sb = np.zeros((n, S)), np.zeros((n, S))
    y = np.zeros((n, nBlk * E.BLOCK))
    for blk in range(nBlk):
        fb, gaa, gab, k, fa = (rows[blk, ..., i] for i in range(5))
        for idx in range(E.BLOCK):
            v = x[:, blk * E.BLOCK + idx]
            for st in range(S):
                out = k[:, st] * v + sa[:, st]
                nsa = fa[:, st] * v + sb[:, st] + gaa[:, st] * sa[:, st]
                sb[:, st] = fb[:, st] * v + gab[:, st] * sa[:, st] + gaa[:, st] * sb[:, st]
                sa[:, st] = nsa
                v = out
            y[:, blk * E.BLOCK + idx] = v
    return y


def l1(raw, nImp=1 << 14):
    out = np.zeros(raw.shape[0])
    for i in range(raw.shape[0]):
        h = np.zeros(nImp)
        h[0] = 1.0
        for st in range(raw.shape[1]):
            b0, b1, b2, a1, a2 = raw[i, st]
            h = lfilter([b0, b1, b2], [1, a1, a2], h)
        out[i] = np.abs(h).sum()
    return out


def evaluate(s, t, outs):
    rows = rows_of(outs)
    nBlk = len(rows)
    nSamp = nBlk * E.BLOCK
    n = len(s)
    tt = np.arange(nSamp) / E.FS
    rng = np.random.default_rng(7)
    noise = rng.standard_normal((n, nSamp))
    x = np.concatenate([np.broadcast_to(np.sin(2 * np.pi * f * tt), (n, nSamp)) for f in TONES] + [noise])
    y = run_hp(np.tile(rows, (1, len(TONES) + 1, 1, 1)), x).reshape(len(TONES) + 1, n, nSamp)
    w = 2 * np.pi * np.asarray(TONES) / E.FS
    hs = np.abs(np.prod(E.resp_raw(s, w), -2))
    ht = np.abs(np.prod(E.resp_raw(t, w), -2))
    hblk = np.prod(E.resp_hp(rows, w), -2)  # [blk, n, nTones]
    wg = 2 * np.pi * np.geomspace(5.0, 0.499 * E.FS, 300) / E.FS
    peak = np.maximum(np.abs(np.prod(E.resp_raw(s, wg), -2)).max(-1), np.abs(np.prod(E.resp_raw(t, wg), -2)).max(-1))
    ramp = slice(SETTLE, nSamp)
    sig = 0.5 * (nSamp - SETTLE)
    over, splat = [], []
    for idx, f in enumerate(TONES):
        ref = np.maximum(np.maximum(hs[:, idx], ht[:, idx]), 0.01 * peak)
        ideal = np.imag(np.repeat(hblk[:, :, idx], E.BLOCK, axis=0).T * np.exp(1j * 2 * np.pi * f * tt))
        yr = y[idx][:, ramp]
        over.append(20 * np.log10(np.maximum(np.abs(yr).max(-1), 1e-12) / ref))
        splat.append(10 * np.log10(np.maximum(((yr - ideal[:, ramp]) ** 2).sum(-1), 1e-30) / (ref ** 2 * sig)))
    bound = np.maximum(l1(s), l1(t)) * np.abs(noise).max()
    return np.max(over, 0), np.max(splat, 0), np.abs(y[-1][:, ramp]).max(-1) / bound


def run(report, table=None):
    c = cbcs.calc_smoothing_coeff(E.RAMP_MS, E.FS, E.BLOCK)
    for cls, n in COUNTS.items():
        s, t = E.pairs(cls, n=n)
        ko, _ = E.kernel_ramp(s, t, c)
        bo = E.baseline_ramp(s, t, c)
        k, b = evaluate(s, t, ko), evaluate(s, t, bo)
        q = lambda v: f"{np.percentile(v, 99):.2f} / {v.max():.2f}"
        if table is not None:
            table.append(f"time {cls:12s} tone overshoot dB p99/max kernel {q(k[0])} baseline {q(b[0])} | splatter dB "
                         f"kernel {q(k[1])} baseline {q(b[1])} | noise peak/l1 kernel {q(k[2])} baseline {q(b[2])}")
        report(f"time {cls}: kernel p99 splatter not worse than baseline + 1 dB",
               np.percentile(k[1], 99) <= np.percentile(b[1], 99) + 1.0,
               f"kernel {np.percentile(k[1], 99):.2f}, baseline {np.percentile(b[1], 99):.2f}")
        report(f"time {cls}: noise peak within the end filters' l1 bound (p99 <= {NOISE_PEAK_MAX})",
               np.percentile(k[2], 99) <= NOISE_PEAK_MAX, f"{np.percentile(k[2], 99):.2f}")
