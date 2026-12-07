# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

"""fp32 stability of every ramp point as the kernel computes it, filters with cutoffs 1-200 Hz (HPF and PEQ,
Q 0.5-10): single ramps, and chained mid-ramp retargets (8 targets, a new set after 1-60 blocks). A point is
unstable when the poles of the fp32 HP coefficients it filters with are on or outside the unit circle. The
baseline (old direct-form path) is printed for comparison; the kernel must have none."""
import numpy as np
import eval_common as E
from eval_common import cbcs, f32


def rbj_raw(rng, n, lo=1.0):
    out = []
    while len(out) < n:
        kind = rng.integers(0, 2)
        fc = 10 ** rng.uniform(np.log10(lo), np.log10(200))
        q = 10 ** rng.uniform(np.log10(0.5), np.log10(10))
        gdb = rng.uniform(-15, 15)
        w = 2 * np.pi * fc / E.FS
        cw, sw = np.cos(w), np.sin(w)
        al = sw / (2 * q)
        A = 10 ** (gdb / 40)
        if kind == 0:
            b, a = [(1 + cw) / 2, -(1 + cw), (1 + cw) / 2], [1 + al, -2 * cw, 1 - al]
        else:
            b, a = [1 + al * A, -2 * cw, 1 - al * A], [1 + al / A, -2 * cw, 1 - al / A]
        raw = np.r_[np.array(b) / a[0], np.array(a[1:]) / a[0]].astype(f32)
        if bool(E.accepted(raw)):
            out.append(raw)
    return np.array(out)


def scan(m, hp, live, stat):
    marg = E.hp_margin_of(hp)
    rad = E.hp_radius_of(hp)
    stat["bad"] += int(np.sum((marg <= 0) & live))
    stat["pts"] += int(live.sum())
    if live.any():
        stat["radius"] = max(stat["radius"], float(rad[live].max()))
        stat["margin"] = min(stat["margin"], float(marg[live].min()))


def single(make, n, c, seed=11):
    rng = np.random.default_rng(seed)
    s, t = rbj_raw(rng, n)[:, None, :], rbj_raw(rng, n)[:, None, :]
    outs = make(s, t, c)
    stat = {"bad": 0, "pts": 0, "radius": 0.0, "margin": 1.0}
    for hp in outs:
        scan(None, hp, np.ones(hp.shape[:-1], bool), stat)
    return stat


def chained(kind, n, seed=3):
    """n independent channels; each has its own smoothing coefficient and re-sets after nBlk blocks."""
    rng = np.random.default_rng(seed)
    cs = rng.choice([0.5, 0.1, 0.01], n).astype(f32)
    stat = {"bad": 0, "pts": 0, "radius": 0.0, "margin": 1.0}
    cur = rbj_raw(rng, n)
    for idx in range(n):
        pass
    models = []
    for idx in range(n):
        m = cbcs.DSPLIB_cascadeBiquadCoeffSmoothing(1, 1, False, cbcs.OUT_HP, cs[idx]) if kind == "kernel" \
            else E.BaselineModel(1, 1, cs[idx])
        m.set(cur[idx][None, :])
        models.append(m)
    for _seg in range(8):
        tgt = rbj_raw(rng, n)
        nBlk = rng.integers(1, 60, n)
        for idx in range(n):
            models[idx].set(tgt[idx][None, :])
        for blk in range(59):
            hp = np.concatenate([m.exec() if blk < nBlk[idx] else m.out for idx, m in enumerate(models)])
            live = blk < nBlk
            scan(None, hp, live[:, None], stat)
    return stat


def run(report, table=None):
    c = cbcs.calc_smoothing_coeff(E.RAMP_MS, E.FS, E.BLOCK)
    for name, make in (("kernel", E.kernel_ramp), ("baseline", E.baseline_ramp)):
        if name == "kernel":
            ks = single(lambda s, t, c: E.kernel_ramp(s, t, c)[0], 4000, c)
        else:
            bs = single(E.baseline_ramp, 4000, c)
    kc, bc = chained("kernel", 3000), chained("baseline", 3000)
    if table is not None:
        for tag, k, b in (("single ramps, 4000 pairs", ks, bs), ("chained mid-ramp retargets, 3000 x 8", kc, bc)):
            table.append(f"stab {tag}: kernel unstable {k['bad']}/{k['pts']} max radius {k['radius']:.7f} "
                         f"min margin {k['margin']:.2e} | baseline unstable {b['bad']}/{b['pts']} "
                         f"max radius {b['radius']:.7f}")
    report("stab single ramps 1-200 Hz: 0 unstable points", ks["bad"] == 0, f"{ks['bad']} of {ks['pts']}")
    report("stab chained mid-ramp retargets 1-200 Hz: 0 unstable points, radius < 1", kc["bad"] == 0 and kc["radius"] < 1.0,
           f"{kc['bad']} of {kc['pts']}, max radius {kc['radius']:.7f}")
