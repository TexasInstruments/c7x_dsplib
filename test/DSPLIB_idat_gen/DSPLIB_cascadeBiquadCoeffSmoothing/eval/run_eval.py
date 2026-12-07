# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

"""Runs the critical evaluation of the smoothing path (PDaSEN, linear ramp) on the kernel model, fixed seeds.
Exit status is non-zero when a criterion fails. Usage: python3 run_eval.py [sanity|target|freq|time|stab|tv ...]"""
import sys
import time

import numpy as np

import eval_sanity
import eval_target
import eval_freq
import eval_time
import eval_stab
import eval_tv

SUITES = {"sanity": eval_sanity, "target": eval_target, "freq": eval_freq, "time": eval_time, "stab": eval_stab,
          "tv": eval_tv}

results = []
tables = []


def report(name, passed, *detail):
    results.append((bool(passed), name))
    print("%s  %s  %s" % ("PASS" if passed else "FAIL", name, " ".join(str(d) for d in detail)))
    sys.stdout.flush()


if __name__ == "__main__":
    names = sys.argv[1:] or list(SUITES)
    for name in names:
        t0 = time.time()
        mod = SUITES[name]
        if "table" in mod.run.__code__.co_varnames[:mod.run.__code__.co_argcount]:
            mod.run(report, tables)
        else:
            mod.run(report)
        print("-- %s done in %.0f s" % (name, time.time() - t0))
    print("\n".join(tables))
    failed = [n for ok, n in results if not ok]
    print("%d criteria, %d failed" % (len(results), len(failed)))
    sys.exit(1 if failed else 0)
