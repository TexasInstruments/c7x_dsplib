# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

from subprocess import call
from sys import platform

import os
import sys
import csv
import numpy as np

sys.path.append("../common")
sys.path.append("eval")
import DSPLIB_utils
import file_io

import cascadeBiquadCoeffSmoothing as cbcs
import eval_common as ec

KERNEL_NAME = "DSPLIB_cascadeBiquadCoeffSmoothing"
RNG_SEED = 20261202
NUM_COEFS = cbcs.NUM_COEFS


def gen_stage(kind, rng, fmt):
    """One accepted raw stage [b0, b1, b2, a1, a2] of the given kind. Direct form output rounds a1 and a2 to single
    precision at every point of the ramp, which cannot keep poles within about 1e-7 of z = 1 inside the unit circle,
    so the near-DC kinds start at 10 Hz for it (1 Hz for the high precision output)."""
    lowHz = 1.0 if fmt == cbcs.OUT_HP else 10.0
    for _ in range(1000):
        if kind == "identity":
            raw = np.array([1.0, 0.0, 0.0, 0.0, 0.0])
        elif kind == "lowHpf":
            raw = ec.rbj("hpf", 10 ** rng.uniform(np.log10(lowHz), np.log10(200.0)))
        elif kind == "nearDc":
            raw = ec.rbj(
                rng.choice(["hpf", "peq"]),
                10 ** rng.uniform(np.log10(lowHz), np.log10(200.0)),
                q=10 ** rng.uniform(np.log10(0.5), np.log10(10.0)),
                gdb=rng.uniform(-15.0, 15.0),
            )
        elif kind == "highQ":
            raw = ec.rbj(
                rng.choice(["peq", "notch"]),
                10 ** rng.uniform(np.log10(40.0), np.log10(8000.0)),
                q=rng.uniform(5.0, 10.0),
                gdb=rng.uniform(-12.0, 12.0),
            )
        elif kind == "realComplex":
            lp = rng.choice(["lpf", "hpf"])
            freq = 10 ** rng.uniform(np.log10(20.0), np.log10(20000.0))
            if rng.random() < 0.5:
                raw = ec.rbj(lp, freq, q=rng.uniform(0.3, 0.5))
            elif rng.random() < 0.5:
                raw = ec.first_order(lp + "1", freq)
            else:
                raw = ec.rbj(lp, freq, q=rng.uniform(2.0, 10.0))
        else:
            raw = ec.gen_active_stage(rng)
        raw = raw.astype(np.float32)
        if bool(cbcs.check_stage(raw, fmt == cbcs.OUT_HP)):
            return raw
    raise RuntimeError("no accepted stage of kind " + kind)


def gen_coeff_set(kind, numSets, numStages, fmt, rng):
    """Raw coefficients [numSets, numStages, 5] or None."""
    if kind == "none":
        return None
    raw = np.zeros((numSets, numStages, NUM_COEFS), dtype=np.float32)
    for setIdx in range(numSets):
        for stageIdx in range(numStages):
            raw[setIdx, stageIdx] = gen_stage(kind, rng, fmt)
    return raw


def rows_of(arr):
    """[numSets, numStages, 5] -> kernel layout [numStages * 5][numSets]."""
    return arr.reshape(arr.shape[0], -1).T


def process_test_case(testCase):
    for key in ["numChannels", "numStages", "retuneBlock", "retargetBlock", "numExecReps", "numReps", "testCategory"]:
        testCase[key] = int(testCase[key])
    testCase["smoothingCoeff"] = float(testCase["smoothingCoeff"])
    for key in ["enableNChCoeffs", "outPadded"]:
        testCase[key] = testCase[key] == "True"
    testCase["fmt"] = cbcs.OUT_HP if testCase["outFormat"] == "HP" else cbcs.OUT_DF
    return testCase


def run_reference(testCase, rawA, rawB, rawC):
    """Call sequence of the test driver: set A, then per exec call [set B] [set C] and exec."""
    numSets = testCase["numChannels"] if testCase["enableNChCoeffs"] else 1
    model = cbcs.DSPLIB_cascadeBiquadCoeffSmoothing(
        testCase["numStages"], testCase["numChannels"], testCase["enableNChCoeffs"], testCase["fmt"],
        testCase["smoothingCoeff"],
    )
    zero = np.zeros((numSets, testCase["numStages"], NUM_COEFS), dtype=np.float32)
    outs = []
    if rawA is not None:
        model.set(rawA)
    for execRep in range(testCase["numExecReps"]):
        if rawB is not None and execRep == testCase["retuneBlock"]:
            model.set(rawB)
        if rawC is not None and execRep == testCase["retargetBlock"]:
            model.set(rawC)
        outs.append(model.exec().copy() if model.coeffsLoaded else zero)
        if model.coeffsLoaded:
            check_stable(testCase, model, outs[-1], execRep)
    return np.concatenate([rows_of(o) for o in outs]), model


def check_stable(testCase, model, out, execRep):
    """Every filter on the way between two stable filters has to be stable as well."""
    for setIdx in range(model.numSets):
        for stageIdx in range(model.numStages):
            c = out[setIdx, stageIdx].astype(np.float64)
            if testCase["fmt"] == cbcs.OUT_HP:
                a1, a2 = -2.0 * c[cbcs.IDX_GAA], c[cbcs.IDX_GAA] ** 2 - c[cbcs.IDX_GAB]
            else:
                a1, a2 = c[cbcs.IDX_A1], c[cbcs.IDX_A2]
            if np.max(np.abs(np.roots([1.0, a1, a2]))) >= 1.0:
                raise RuntimeError("ID %s block %d set %d stage %d unstable" % (testCase["ID"], execRep, setIdx, stageIdx))


def gen_test_case_header_file(testCase, rng):
    testId = testCase["ID"]
    numSets = testCase["numChannels"] if testCase["enableNChCoeffs"] else 1
    numStages = testCase["numStages"]
    fmt = testCase["fmt"]

    rawA = gen_coeff_set(testCase["coeffSetA"], numSets, numStages, fmt, rng)
    rawB = gen_coeff_set(testCase["coeffSetB"], numSets, numStages, fmt, rng)
    rawC = gen_coeff_set(testCase["coeffSetC"], numSets, numStages, fmt, rng)

    outRows, model = run_reference(testCase, rawA, rawB, rawC)

    stateRows = np.concatenate([rows_of(model.startPar), rows_of(model.targetPar), rows_of(model.targetOut)])

    arrays = [
        ("staticRefRawCoeffA", None if rawA is None else rows_of(rawA)),
        ("staticRefRawCoeffB", None if rawB is None else rows_of(rawB)),
        ("staticRefRawCoeffC", None if rawC is None else rows_of(rawC)),
        ("staticRefOut", outRows),
        ("staticRefState", stateRows),
    ]
    file_io.write_header_file(arrays, testCase, "staticRefCase" + str(testId) + ".h")

    return [float(np.min(outRows)), float(np.max(outRows))]


def gen_testCaseParams(idatFile, testCase):
    testId = testCase["ID"]

    def static_name(prefix, present=True):
        if (testCase["testType"] == "STATIC") and present:
            return prefix + "Case" + testId
        return "NULL"

    if testCase["demoCase"] == "True":
        idatFile.write("#if (defined(ALL_TEST_CASES) || (TEST_CASE == %d) || defined(DEMO_CASE))\n" % int(testId))
    else:
        idatFile.write(
            "#if (defined(ALL_TEST_CASES) || (TEST_CASE == %d) || (TEST_CATEGORY == %d))\n"
            % (int(testId), testCase["testCategory"])
        )

    idatFile.write("{\n")
    idatFile.write("%s, // Test pattern \n" % testCase["testType"])
    idatFile.write("%s, // Raw coefficients set first \n" % static_name("staticRefRawCoeffA", testCase["coeffSetA"] != "none"))
    idatFile.write("%s, // Raw coefficients set at retuneBlock \n" % static_name("staticRefRawCoeffB", testCase["coeffSetB"] != "none"))
    idatFile.write("%s, // Raw coefficients set at retargetBlock \n" % static_name("staticRefRawCoeffC", testCase["coeffSetC"] != "none"))
    idatFile.write("%s, // Output coefficients after every exec call \n" % static_name("staticRefOut"))
    idatFile.write("%s, // Final state buffer \n" % static_name("staticRefState"))
    idatFile.write("%s, // dataType \n" % DSPLIB_utils.resolve_dType(testCase["dataType"]))
    idatFile.write("%d, // numChannels \n" % testCase["numChannels"])
    idatFile.write("%d, // numStages \n" % testCase["numStages"])
    idatFile.write("%d, // enableNChCoeffs \n" % (1 if testCase["enableNChCoeffs"] else 0))
    idatFile.write("%d, // outFormat \n" % testCase["fmt"])
    idatFile.write("%d, // outPadded \n" % (1 if testCase["outPadded"] else 0))
    idatFile.write("%sf, // smoothingCoeff \n" % repr(testCase["smoothingCoeff"]))
    idatFile.write("%d, // retuneBlock \n" % testCase["retuneBlock"])
    idatFile.write("%d, // retargetBlock \n" % testCase["retargetBlock"])
    idatFile.write("%s, // Output data location \n" % testCase["outputDataLocation"])
    idatFile.write("%d, // Number of execution repetitions \n" % testCase["numExecReps"])
    idatFile.write("%d, // Number of repetitions \n" % testCase["numReps"])
    idatFile.write("%d, // test ID\n" % int(testId))
    idatFile.write("},\n")
    idatFile.write("#endif\n\n")


def gen_idat_file(idatFile, testCases):
    with open("../common/ti_lice_header_idat.txt", "r") as fIn:
        idatFile.writelines(fIn.readlines())
    idatFile.write('#include "%s_idat.h"\n' % KERNEL_NAME)
    idatFile.write("/*This file is autogenerated*/\n")
    idatFile.write("/*Please do not edit*/\n\n\n")

    for testCase in testCases:
        if testCase["testType"] == "STATIC":
            DSPLIB_utils.gen_ifdefs(idatFile, testCase)

    idatFile.write("static %s_testParams_t testParams[] = {\n" % KERNEL_NAME)
    for testCase in testCases:
        gen_testCaseParams(idatFile, testCase)
    idatFile.write("};\n\n")

    with open("test_param_function.txt", "r") as fIn:
        idatFile.writelines(fIn.readlines())


myArgs = DSPLIB_utils.getCmdLineArgs()

with open("test_cases_list.csv", encoding="utf-8-sig") as csvFile:
    testCases = [process_test_case(testCase) for testCase in csv.DictReader(csvFile)]

for testCase in testCases:
    rng = np.random.default_rng(RNG_SEED + int(testCase["ID"]))
    selected = myArgs.allCases or (myArgs.testCase is None) or (myArgs.testCase == int(testCase["ID"]))
    if selected and testCase["testType"] == "STATIC":
        [minY, maxY] = gen_test_case_header_file(testCase, rng)
        print("Test case generation completed for test ID", testCase["ID"], "w/ min:", minY, "and max", maxY)

idatFileName = "../../%s/%s_idat.c" % (KERNEL_NAME, KERNEL_NAME)

with open(idatFileName, "w") as idatFile:
    gen_idat_file(idatFile, testCases)

if platform == "linux" or platform == "linux2":
    call(["clang-format-14", "-style=file", "-i", idatFileName])
    call(["indent", "-nut", "-i3", "-c55", "-l200", idatFileName])
    call(["rm", "-f", idatFileName + "~"])

print("Idat file generation completed")
