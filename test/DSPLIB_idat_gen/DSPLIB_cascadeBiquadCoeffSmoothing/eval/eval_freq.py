# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

"""Frozen responses along the ramp of the kernel model vs the baseline path (LDLN): peak overshoot (how far an
intermediate filter's largest gain rises above the larger end-point peak) and the largest change of the complex
response between neighbouring blocks, relative to the end points' peak."""
import numpy as np
import eval_common as E
from eval_common import cbcs

COUNTS = {"random": 1500, "lowHpf": 800, "highQ": 800, "realComplex": 800, "cascade4": 400, "cascade8": 250}
# p99 peak overshoot of the kernel must not exceed this many dB (recorded 2026-12-02, linear 30-block ramp, plus
# headroom), and must not be worse than the baseline path by more than 0.5 dB
OVERSHOOT_P99_DB = {"random": 6.0, "lowHpf": 0.5, "highQ": 3.0, "realComplex": 0.5, "cascade4": 20.0, "cascade8": 45.0}


def cascade_resp(hpBlocks, w):
    """[N, n, S, 5] -> [N, n, nW] complex response of the cascade."""
    return np.prod(E.resp_hp(hpBlocks, w), axis=-2)


def metrics(outs, w):
    c = cascade_resp(outs, w)
    mag = np.abs(c)
    peak = np.maximum(mag[0].max(-1), mag[-1].max(-1))
    over = np.max(E.resp_db(mag.max(-1)) - E.resp_db(peak)[None], axis=0)
    jump = np.max(np.abs(np.diff(c, axis=0)).max(-1) / peak[None], axis=0)
    return np.maximum(over, 0.0), jump


def run(report, table=None):
    c = cbcs.calc_smoothing_coeff(E.RAMP_MS, E.FS, E.BLOCK)
    w = 2 * np.pi * np.geomspace(5.0, 0.499 * E.FS, 300) / E.FS
    for cls, n in COUNTS.items():
        s, t = E.pairs(cls, n=n)
        ko, _ = E.kernel_ramp(s, t, c)
        bo = E.baseline_ramp(s, t, c)
        ko_over, ko_jump = metrics(ko, w)
        bo_over, bo_jump = metrics(bo, w)
        q = lambda v: f"{np.percentile(v, 99):.2f} / {v.max():.2f}"
        if table is not None:
            table.append(f"freq {cls:12s} overshoot dB p99/max  kernel {q(ko_over)}  baseline {q(bo_over)} | "
                         f"|dH|/peak p99/max  kernel {q(ko_jump)}  baseline {q(bo_jump)}")
        k99, b99 = np.percentile(ko_over, 99), np.percentile(bo_over, 99)
        report(f"freq {cls}: p99 overshoot <= {OVERSHOOT_P99_DB[cls]} dB and not worse than baseline + 0.5 dB",
               k99 <= OVERSHOOT_P99_DB[cls] and k99 <= b99 + 0.5, f"kernel {k99:.2f}, baseline {b99:.2f}")
