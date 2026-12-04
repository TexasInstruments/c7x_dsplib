# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

"""Time-varying state growth of the McGrath realization along the ramp. The state of a stage evolves per block as
x' = A^L x + input, A = [[Gaa, 1], [Gab, Gaa]], L = block size. Growth of the homogeneous part is
G = max over starts m of ||A_{n-1}^L ... A_m^L||_2. A fixed filter near z = 1 already has ||A^L|| >> 1 (a coordinate
transient of the McGrath states, smoothed or not), so what smoothing adds is G divided by the larger growth of the two
fixed end filters (1 = nothing added). With T = diag(1, sqrt|Gab|), T^-1 A T is normal and its norm equals the pole
radius; the check below confirms it on the kernel's own output."""
import numpy as np
import eval_common as E
from eval_common import cbcs

COUNTS = {"random": 200, "lowHpf": 150, "highQ": 150, "realComplex": 150}
LONG_RAMP_BLOCKS = 208  # long enough for the transient of a near-DC end filter to reach its peak (the study's ramp)
ADDED_GROWTH_MAX = {"random": 1.2, "lowHpf": 1.2, "highQ": 1.2, "realComplex": 1.2}


def mats(hp):
    a = np.zeros(hp.shape[:-1] + (2, 2))
    a[..., 0, 0] = hp[..., 1]
    a[..., 0, 1] = 1.0
    a[..., 1, 0] = hp[..., 2]
    a[..., 1, 1] = hp[..., 1]
    return a


def growth(outs, L=E.BLOCK, stride=3, hold=400):
    """Worst growth over the ramp, then the target held for `hold` blocks in total so that the end filter's own
    transient gets as long as in fixed_growth."""
    outs = np.concatenate([outs, np.repeat(outs[-1:], max(hold - len(outs), 0), axis=0)])
    blk = np.linalg.matrix_power(mats(outs[1:].astype(np.float64)), L)  # [N, n, S, 2, 2]
    frozen = np.linalg.norm(blk, 2, axis=(-2, -1)).max(0)
    worst = np.zeros(frozen.shape)
    for m in range(0, len(blk), stride):
        phi = np.broadcast_to(np.eye(2), frozen.shape + (2, 2)).copy()
        for k in range(m, len(blk)):
            phi = blk[k] @ phi
            worst = np.maximum(worst, np.linalg.norm(phi, 2, axis=(-2, -1)))
    return worst.max(-1)


def fixed_growth(hp, nBlocks=400, L=E.BLOCK):
    a = np.linalg.matrix_power(mats(np.asarray(hp, np.float64)), L)
    phi = np.broadcast_to(np.eye(2), a.shape).copy()
    worst = np.ones(a.shape[:-2])
    for _ in range(nBlocks):
        phi = a @ phi
        worst = np.maximum(worst, np.linalg.norm(phi, 2, axis=(-2, -1)))
    return worst.max(-1)


def run(report, table=None):
    c = cbcs.calc_smoothing_coeff(LONG_RAMP_BLOCKS * E.BLOCK / E.FS * 1e3, E.FS, E.BLOCK)

    s, t = E.pairs("random", n=1500)
    ko, _ = E.kernel_ramp(s, t, c)
    hp = ko[-1][:, 0].astype(np.float64)
    sc = np.sqrt(np.abs(hp[:, 2]))
    keep = sc > 1e-9
    a = mats(hp)[keep]
    tm = np.zeros_like(a)
    tm[:, 0, 0] = 1
    tm[:, 1, 1] = sc[keep]
    nrm = np.linalg.norm(np.linalg.inv(tm) @ a @ tm, 2, axis=(-2, -1))
    rad = E.pole_radius(-2 * hp[keep, 1], hp[keep, 1] ** 2 - hp[keep, 2])
    err = float(np.max(np.abs(nrm - rad)))
    report("tv ||T^-1 A T|| equals the pole radius (< 1e-6)", err < 1e-6, f"{err:.1e}")

    for cls, n in COUNTS.items():
        s, t = E.pairs(cls, n=n)
        ko, _ = E.kernel_ramp(s, t, c)
        bo = E.baseline_ramp(s, t, c)
        ref = np.maximum(fixed_growth(ko[0]).max(-1), fixed_growth(ko[-1]).max(-1))
        rk, rb = growth(ko) / ref, growth(bo) / ref
        if table is not None:
            table.append(f"tv {cls:12s} added growth p99/max kernel {np.percentile(rk, 99):.2f} / {rk.max():.2f} "
                         f"baseline {np.percentile(rb, 99):.2f} / {rb.max():.2f}")
        report(f"tv {cls}: growth added by the ramp, max <= {ADDED_GROWTH_MAX[cls]}", rk.max() <= ADDED_GROWTH_MAX[cls],
               f"{rk.max():.2f}")
