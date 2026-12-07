# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

"""Sanity of the kernel model: end points, settled output equal to a one-shot load, sliding-edge identity
(paper eq. 15), edges that really slide linearly, fp64 stability of every point on the ramp."""
import numpy as np
import eval_common as E
from eval_common import cbcs, f32, convert_stage


def run(report):
    rng = np.random.default_rng(1)
    c = cbcs.calc_smoothing_coeff(E.RAMP_MS, E.FS, E.BLOCK)
    nBlk = E.num_blocks(c)
    ok = True

    for cls in E.PAIR_CLASSES:
        s, t = E.pairs(cls, n=400)
        for fmt in (cbcs.OUT_HP, cbcs.OUT_DF):
            outs, m = E.kernel_ramp(s, t, c, fmt)
            ref = lambda x: convert_stage(x) if fmt == cbcs.OUT_HP else np.asarray(x, f32)
            ends = np.array_equal(outs[0], ref(s)) and np.array_equal(outs[-1], ref(t))
            ok &= ends and (len(outs) - 1 == nBlk)
            report("sanity ends exact + length", ends and len(outs) - 1 == nBlk, cls, "HP" if fmt == 0 else "DF")

    # sliding-edge numerator against the paper's eq. 15 (b = k * b_paper), on the fp64 parameters
    s, t = E.pairs("random", n=1500)
    ps, pt = cbcs.raw_to_params(s).astype(np.float64), cbcs.raw_to_params(t).astype(np.float64)
    worst = 0.0
    edge = 0.0
    for p in rng.uniform(0, 1, 50):
        par = pt + p * (ps - pt)
        raw = cbcs.params_to_raw(par)
        k, g1, g2, gaa, r = (par[..., i] for i in range(5))
        a1, a2 = raw[..., 3], raw[..., 4]
        sel = np.abs(k) > 1e-3
        b1p = ((g1 - g2) * (1 + a2) + (g1 + g2) * a1) / (2 * k)
        b2p = ((g1 + g2) * (1 + a2) + (g1 - g2) * a1) / (2 * k) - 1
        worst = max(worst, np.max(np.abs(raw[..., 1] / k - b1p)[sel]), np.max(np.abs(raw[..., 2] / k - b2p)[sel]))
        h1 = raw[..., :3].sum(-1) / (1 + a1 + a2)
        hm = (raw[..., 0] - raw[..., 1] + raw[..., 2]) / (1 - a1 + a2)
        edge = max(edge, np.max(np.abs(h1 - g1) / np.maximum(np.abs(g1), 1e-3)),
                   np.max(np.abs(hm - g2) / np.maximum(np.abs(g2), 1e-3)))
    report("sanity eq.15 max error < 1e-7", worst < 1e-7, f"{worst:.1e}")
    report("sanity H(1), H(-1) equal interpolated g1, g2 (rel < 1e-6)", edge < 1e-6, f"{edge:.1e}")

    # HP from the parameters equals the McGrath mapping of the raw coefficients (fp64)
    par = pt + 0.37 * (ps - pt)
    raw = cbcs.params_to_raw(par)
    b0, b1, b2, a1, a2 = (raw[..., i] for i in range(5))
    hp2 = np.stack([0.5 * a1 * a1 * b0 - 0.5 * a1 * b1 + b2 - a2 * b0, -0.5 * a1, 0.25 * a1 * a1 - a2, b0,
                    b1 - a1 * b0], -1)
    err = np.max(np.abs(cbcs.params_to_hp(par) - hp2))
    report("sanity HP from params equals McGrath mapping (fp64, < 1e-9)", err < 1e-9, f"{err:.1e}")

    # fp64 stability of every frozen intermediate: the direct-form triangle is convex, the pole path stays inside
    # the disc, so no intermediate may leave the triangle
    bad = 0
    total = 0
    for cls in E.PAIR_CLASSES:
        s, t = E.pairs(cls, n=400)
        ps, pt = cbcs.raw_to_params(s).astype(np.float64), cbcs.raw_to_params(t).astype(np.float64)
        for p in np.linspace(0, 1, 401):
            raw = cbcs.params_to_raw(pt + p * (ps - pt))
            bad += int(np.sum(E.margin(raw[..., 3], raw[..., 4]) <= 0))
            total += raw[..., 0].size
    report("sanity fp64 intermediates outside the triangle == 0", bad == 0, f"{bad} of {total}")
