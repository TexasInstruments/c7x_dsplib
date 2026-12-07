# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

"""Shared helpers of the PDaSEN evaluation scripts: filter designs, pair classes, responses, and drivers that run
the kernel model (cascadeBiquadCoeffSmoothing.py, float32, C operation order) along a ramp.

Origin: interp_study_2026-12-02 (Python study of the smoothing path). The study's other paths (PDaLN, LDSEN,
PDb) and its exponential and linMean timings are not part of the kernel and were dropped; the old kernel's path
(LDLN, straight line in the direct-form coefficients) is kept as the baseline column, on the same linear timing.
"""
import os
import sys

import numpy as np
from scipy import signal

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import cascadeBiquadCoeffSmoothing as cbcs
from cascadeBiquadCoeffSmoothing import f32, convert_stage, check_stage

FS = 48000.0
BLOCK = 32
RAMP_MS = 20.0  # default ramp, 30 blocks at 48 kHz / 32 samples
PAIR_SEED = 20261202


def raw_from_ba(b, a):
    b = np.r_[np.asarray(b, dtype=float), np.zeros(3)][:3]
    a = np.r_[np.asarray(a, dtype=float), np.zeros(3)][:3]
    return np.r_[b / a[0], a[1:] / a[0]]


def rbj(kind, f0, fs=FS, q=0.7071067811865476, gdb=0.0):
    w = 2 * np.pi * f0 / fs
    c, s = np.cos(w), np.sin(w)
    al = s / (2 * q)
    A = 10 ** (gdb / 40)
    if kind == 'lpf':
        b, a = [(1 - c) / 2, 1 - c, (1 - c) / 2], [1 + al, -2 * c, 1 - al]
    elif kind == 'hpf':
        b, a = [(1 + c) / 2, -(1 + c), (1 + c) / 2], [1 + al, -2 * c, 1 - al]
    elif kind == 'peq':
        b, a = [1 + al * A, -2 * c, 1 - al * A], [1 + al / A, -2 * c, 1 - al / A]
    elif kind == 'notch':
        b, a = [1, -2 * c, 1], [1 + al, -2 * c, 1 - al]
    else:
        raise ValueError(kind)
    return raw_from_ba(b, a)


def first_order(kind, f0, fs=FS):
    b, a = signal.iirfilter(1, f0, btype='lowpass' if kind == 'lpf1' else 'highpass', ftype='butter', fs=fs)
    return raw_from_ba(b, a)


def gen_active_stage(rng, fs=FS):
    """Copy of gen_active_stage() in the CBHP gen_data.py (random stable audio biquad or first-order section)."""
    kind = rng.choice(["lpf", "hpf", "peq", "lowShelf", "highShelf", "notch", "allpass", "lpf1", "hpf1"])
    freq = 10.0 ** rng.uniform(np.log10(20.0), np.log10(20000.0))
    q = rng.uniform(0.5, 4.0)
    gainDb = rng.uniform(-12.0, 12.0)
    w0 = 2.0 * np.pi * freq / fs
    cosW0 = np.cos(w0)
    alpha = np.sin(w0) / (2.0 * q)
    gainLin = 10.0 ** (gainDb / 40.0)
    if kind == "lpf":
        b, a = signal.iirfilter(2, freq, btype="lowpass", ftype="butter", fs=fs)
    elif kind == "hpf":
        b, a = signal.iirfilter(2, freq, btype="highpass", ftype="butter", fs=fs)
    elif kind == "lpf1":
        b, a = signal.iirfilter(1, freq, btype="lowpass", ftype="butter", fs=fs)
    elif kind == "hpf1":
        b, a = signal.iirfilter(1, freq, btype="highpass", ftype="butter", fs=fs)
    elif kind == "peq":
        b = [1.0 + alpha * gainLin, -2.0 * cosW0, 1.0 - alpha * gainLin]
        a = [1.0 + alpha / gainLin, -2.0 * cosW0, 1.0 - alpha / gainLin]
    elif kind == "notch":
        b = [1.0, -2.0 * cosW0, 1.0]
        a = [1.0 + alpha, -2.0 * cosW0, 1.0 - alpha]
    elif kind == "allpass":
        b = [1.0 - alpha, -2.0 * cosW0, 1.0 + alpha]
        a = [1.0 + alpha, -2.0 * cosW0, 1.0 - alpha]
    else:
        sqA = 2.0 * np.sqrt(gainLin) * alpha
        if kind == "lowShelf":
            b = [gainLin * ((gainLin + 1) - (gainLin - 1) * cosW0 + sqA),
                 2 * gainLin * ((gainLin - 1) - (gainLin + 1) * cosW0),
                 gainLin * ((gainLin + 1) - (gainLin - 1) * cosW0 - sqA)]
            a = [(gainLin + 1) + (gainLin - 1) * cosW0 + sqA,
                 -2 * ((gainLin - 1) + (gainLin + 1) * cosW0),
                 (gainLin + 1) + (gainLin - 1) * cosW0 - sqA]
        else:
            b = [gainLin * ((gainLin + 1) + (gainLin - 1) * cosW0 + sqA),
                 -2 * gainLin * ((gainLin - 1) + (gainLin + 1) * cosW0),
                 gainLin * ((gainLin + 1) + (gainLin - 1) * cosW0 - sqA)]
            a = [(gainLin + 1) - (gainLin - 1) * cosW0 + sqA,
                 2 * ((gainLin - 1) - (gainLin + 1) * cosW0),
                 (gainLin + 1) - (gainLin - 1) * cosW0 - sqA]
    return raw_from_ba(b, a)


def margin(a1, a2):
    """Distance to the stability triangle edges, > 0 when both poles are strictly inside the unit circle."""
    a1 = np.asarray(a1, np.float64)
    a2 = np.asarray(a2, np.float64)
    return np.minimum(np.minimum(1 + a1 + a2, 1 - a1 + a2), 1 - a2)


def hp_margin(gaa, gab):
    """Margin of the poles of z^2 - 2 Gaa z + (Gaa^2 - Gab), the poles exec filters with."""
    gaa = np.asarray(gaa, np.float64)
    gab = np.asarray(gab, np.float64)
    return margin(-2 * gaa, gaa * gaa - gab)


def pole_radius(a1, a2):
    a1 = np.asarray(a1, np.complex128)
    a2 = np.asarray(a2, np.complex128)
    d = np.sqrt(a1 * a1 - 4 * a2)
    return np.maximum(np.abs((-a1 + d) / 2), np.abs((-a1 - d) / 2))


def accepted(raw):
    """What the kernel's set accepts, for HP and for DF output (DF is the stricter on the fp32 poles' side only
    through the cutoff floor of 10 Hz used by the pair classes)."""
    return check_stage(np.asarray(raw, f32), True)


# ---------------------------------------------------------------------------------------------- pair classes

def _stack(lst):
    s = np.array([p[0] for p in lst], dtype=np.float64)
    t = np.array([p[1] for p in lst], dtype=np.float64)
    if s.ndim == 2:
        s, t = s[:, None, :], t[:, None, :]
    return s, t


def pairs(name, n=None, seed=PAIR_SEED):
    """(src, dst) arrays [n, S, 5] of the class; only pairs the kernel's set accepts are kept."""
    rng = np.random.default_rng(seed)
    out = []
    if name == "random":
        for _ in range(n or 5000):
            out.append((gen_active_stage(rng), gen_active_stage(rng)))
    elif name == "lowHpf":
        for _ in range(n or 2000):
            f1, f2 = 10 ** rng.uniform(0, np.log10(200), 2)
            out.append((rbj("hpf", f1), rbj("hpf", f2)))
    elif name == "cbhpTest":
        out = [(rbj("hpf", 40), rbj("hpf", 10)), (rbj("hpf", 10), rbj("hpf", 40))]
    elif name == "highQ":
        for _ in range(n or 2000):
            kind = rng.choice(["peq", "notch"])
            f1 = 10 ** rng.uniform(np.log10(40), np.log10(8000))
            f2 = f1 * 2 ** (rng.choice([-1, 1]) * rng.uniform(0.1, 4))
            q1, q2 = rng.uniform(5, 10, 2)
            g1, g2 = rng.uniform(-12, 12, 2)
            out.append((rbj(kind, f1, q=q1, gdb=g1), rbj(kind, min(f2, 20000), q=q2, gdb=g2)))
    elif name == "realComplex":
        for _ in range(n or 2000):
            kind = rng.choice(["lpf", "hpf"])
            f1, f2 = 10 ** rng.uniform(np.log10(20), np.log10(20000), 2)
            if rng.random() < 0.5:
                a = rbj(kind, f1, q=rng.uniform(0.3, 0.5))  # real poles (Q <= 0.5)
            else:
                a = first_order(kind + "1", f1)  # one real pole
            b = rbj(kind, f2, q=rng.uniform(2, 10))  # complex poles
            out.append((a, b) if rng.random() < 0.5 else (b, a))
    elif name.startswith("cascade"):
        numStages = int(name[len("cascade"):])
        for _ in range(n or 1000):
            out.append(([gen_active_stage(rng) for _ in range(numStages)],
                        [gen_active_stage(rng) for _ in range(numStages)]))
    elif name == "aMid":
        out = [(rbj("lpf", 20, q=0.707), rbj("lpf", 10000, q=0.707))]
    elif name == "paperFig2":
        out = [(rbj("hpf", 100, fs=8000), rbj("lpf", 1000, fs=8000))]
    else:
        raise ValueError(name)
    s, t = _stack(out)
    ok = np.all(accepted(s), axis=-1) & np.all(accepted(t), axis=-1)
    return s[ok], t[ok]


PAIR_CLASSES = ["random", "lowHpf", "highQ", "realComplex", "cascade4", "cascade8"]


# ---------------------------------------------------------------------------------------------- responses

def resp_raw(raw, w):
    z = np.exp(-1j * w)
    raw = np.asarray(raw, np.float64)
    num = raw[..., 0, None] + raw[..., 1, None] * z + raw[..., 2, None] * z * z
    den = 1 + raw[..., 3, None] * z + raw[..., 4, None] * z * z
    return num / den


def resp_hp(hp, w):
    """H(z) of the state-space stage: K + [1 0] (zI - A)^-1 [Fa Fb]^T with A = [[Gaa, 1], [Gab, Gaa]]."""
    z = np.exp(1j * w)
    fb, gaa, gab, k, fa = (np.asarray(hp, np.float64)[..., i, None] for i in range(5))
    det = (z - gaa) ** 2 - gab
    return k + ((z - gaa) * fa + fb) / det


def resp_db(h):
    return 20 * np.log10(np.maximum(np.abs(h), 1e-10))


# ---------------------------------------------------------------------------------------------- ramp drivers

def num_blocks(c):
    return int(np.ceil(1.0 / float(c) - 1e-9))


def kernel_ramp(s, t, c, fmt=cbcs.OUT_HP):
    """Run the model: set(s) (immediate), set(t), then exec until the ramp ends.
    Returns the outputs per block, [N + 1, n, S, 5] float32; index 0 is the start, the last is the target."""
    n, numStages = s.shape[0], s.shape[1]
    m = cbcs.DSPLIB_cascadeBiquadCoeffSmoothing(numStages, n, True, fmt, c)
    m.set(s)
    outs = [m.out.copy()]
    m.set(t)
    while m.updateActive:
        outs.append(m.exec().copy())
    return np.stack(outs), m


class BaselineModel:
    """The old HP path (LDLN, HP output), on the same linear schedule: the 5 raw coefficients are interpolated in
    fp64 between fp32 start and target, rounded to fp32, then convert_stage."""

    def __init__(self, numStages, numSets, c):
        self.c = float(f32(c))
        self.start = np.zeros((numSets, numStages, 5), f32)
        self.target = np.zeros((numSets, numStages, 5), f32)
        self.progress = 0.0
        self.updateActive = False
        self.loaded = False
        self.out = np.zeros((numSets, numStages, 5), f32)

    def _cur(self):
        s, t = self.start.astype(np.float64), self.target.astype(np.float64)
        return (t + self.progress * (s - t)).astype(f32)

    def set(self, raw):
        raw = np.asarray(raw, f32).reshape(self.target.shape)
        if self.loaded and self.c < 1.0:
            self.start = self._cur()
            self.progress, self.updateActive = 1.0, True
        else:
            self.start = raw.copy()
            self.progress, self.updateActive = 0.0, False
            self.out = convert_stage(raw)
        self.target = raw.copy()
        self.loaded = True

    def exec(self):
        if self.updateActive:
            self.progress = max(self.progress - self.c, 0.0)
            self.out = convert_stage(self._cur() if self.progress > 0.0 else self.target)
            self.updateActive = self.progress > 0.0
        return self.out


def baseline_ramp(s, t, c):
    m = BaselineModel(s.shape[1], s.shape[0], c)
    m.set(s)
    outs = [m.out.copy()]
    m.set(t)
    while m.updateActive:
        outs.append(m.exec().copy())
    return np.stack(outs)


def hp_margin_of(hp):
    hp = np.asarray(hp, np.float64)
    return hp_margin(hp[..., 1], hp[..., 2])


def hp_radius_of(hp):
    hp = np.asarray(hp, np.float64)
    gaa, gab = hp[..., 1], hp[..., 2]
    return pole_radius(-2 * gaa, gaa * gaa - gab)


def df_margin_of(df):
    df = np.asarray(df, np.float64)
    return margin(df[..., 3], df[..., 4])


def df_radius_of(df):
    df = np.asarray(df, np.float64)
    return pole_radius(df[..., 3], df[..., 4])
