# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

"""Accuracy of the end filter. The kernel writes convertStage(raw target) on the last step, so it is bit-exact to a
one-shot load. For reference the same table is printed for the filter rebuilt from the fp32 parameters (what the last
interpolated step would give without the target map): the pole path and the sliding edges cost no accuracy."""
import numpy as np
import eval_common as E
from eval_common import cbcs, f32

# direct form near DC: the poles sit within 1e-4 of z = 1 and the rebuilt a1, a2 round differently from the raw ones;
# the kernel copies the raw target on the last step, so this never reaches the output
LOW_CUTOFF_SLACK_DB = 0.1

W = 2 * np.pi * np.geomspace(1.0, 0.499 * E.FS, 400) / E.FS


def err_db(hp, exact):
    peak = np.abs(exact).max(-1)
    return 20 * np.log10(np.maximum(np.abs(E.resp_hp(hp, W) - exact).max(-1) / peak, 1e-300))


def run(report):
    for cls in ["random", "lowHpf", "highQ", "realComplex"]:
        _, t = E.pairs(cls, n=1500)
        t = t[:, 0, :]
        exact = E.resp_raw(t, W)
        today = E.convert_stage(t.astype(f32))
        rebuilt = cbcs.params_to_hp(cbcs.raw_to_params(t.astype(f32)).astype(np.float64)).astype(f32)
        e0, e1 = err_db(today, exact), err_db(rebuilt, exact)
        slack = LOW_CUTOFF_SLACK_DB if cls == "lowHpf" else 0.1
        report(f"target {cls}: rebuilt-from-params error within {slack} dB of convertStage, p99",
               np.percentile(e1, 99) - np.percentile(e0, 99) < slack,
               f"convertStage {np.percentile(e0, 99):.1f} dB, rebuilt {np.percentile(e1, 99):.1f} dB")
