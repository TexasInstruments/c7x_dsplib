# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

from subprocess import call
from sys import platform

import sys
import csv
import numpy as np
from scipy import signal

sys.path.append("../common")
import DSPLIB_utils
import file_io

sys.path.append("../DSPLIB_cascadeBiquadCoeffSmoothing")
import cascadeBiquadCoeffSmoothing as cbcs
from cascadeBiquadHighPrecision import DSPLIB_cascadeBiquadHighPrecision, IDENTITY_RAW, NUM_RAW_COEFS

KERNEL_NAME = "DSPLIB_cascadeBiquadHighPrecision"
SAMPLE_RATE = 48000.0
LOW_HPF_FREQ = 10.0  # cutoff of the low frequency high-pass stress case, in Hz
MID_HPF_FREQ = 40.0  # cutoff of the high-pass that is retuned to the low frequency one, in Hz
IDENTITY_PROB = 0.4  # probability of a stage being an identity stage in a bypassMix set

RNG_SEED = 20261027


def raw_from_ba(b, a):
    """Return [b0, b1, b2, a1, a2] normalized so that a0 = 1."""
    b = np.r_[np.asarray(b, dtype=float), np.zeros(3)][:3]
    a = np.r_[np.asarray(a, dtype=float), np.zeros(3)][:3]
    return np.r_[b / a[0], a[1:] / a[0]]


def gen_active_stage(rng):
    """Draw a random stable audio biquad (or first order section)."""
    kind = rng.choice(
        ["lpf", "hpf", "peq", "lowShelf", "highShelf", "notch", "allpass", "lpf1", "hpf1"]
    )
    freq = 10.0 ** rng.uniform(np.log10(20.0), np.log10(20000.0))
    q = rng.uniform(0.5, 4.0)
    gainDb = rng.uniform(-12.0, 12.0)
    w0 = 2.0 * np.pi * freq / SAMPLE_RATE
    cosW0 = np.cos(w0)
    alpha = np.sin(w0) / (2.0 * q)
    gainLin = 10.0 ** (gainDb / 40.0)

    if kind == "lpf":
        b, a = signal.iirfilter(2, freq, btype="lowpass", ftype="butter", fs=SAMPLE_RATE)
    elif kind == "hpf":
        b, a = signal.iirfilter(2, freq, btype="highpass", ftype="butter", fs=SAMPLE_RATE)
    elif kind == "lpf1":
        b, a = signal.iirfilter(1, freq, btype="lowpass", ftype="butter", fs=SAMPLE_RATE)
    elif kind == "hpf1":
        b, a = signal.iirfilter(1, freq, btype="highpass", ftype="butter", fs=SAMPLE_RATE)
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
        # RBJ shelving filters
        sqA = 2.0 * np.sqrt(gainLin) * alpha
        if kind == "lowShelf":
            b = [
                gainLin * ((gainLin + 1) - (gainLin - 1) * cosW0 + sqA),
                2 * gainLin * ((gainLin - 1) - (gainLin + 1) * cosW0),
                gainLin * ((gainLin + 1) - (gainLin - 1) * cosW0 - sqA),
            ]
            a = [
                (gainLin + 1) + (gainLin - 1) * cosW0 + sqA,
                -2 * ((gainLin - 1) + (gainLin + 1) * cosW0),
                (gainLin + 1) + (gainLin - 1) * cosW0 - sqA,
            ]
        else:
            b = [
                gainLin * ((gainLin + 1) + (gainLin - 1) * cosW0 + sqA),
                -2 * gainLin * ((gainLin - 1) + (gainLin + 1) * cosW0),
                gainLin * ((gainLin + 1) + (gainLin - 1) * cosW0 - sqA),
            ]
            a = [
                (gainLin + 1) - (gainLin - 1) * cosW0 + sqA,
                2 * ((gainLin - 1) - (gainLin + 1) * cosW0),
                (gainLin + 1) - (gainLin - 1) * cosW0 - sqA,
            ]

    return raw_from_ba(b, a)


def gen_resonant_stage(kind, rng):
    """Draw a stable biquad that stresses precision: highQ is a peaking or notch filter with Q of 5 to 10, nearDc a
    high-pass or peaking filter between 1 and 200 Hz with Q of 0.5 to 10, which puts its poles close to z = 1.
    A draw is kept only when the stage passes the same check as set (stable, and stable after the fp32 rounding of
    the high precision coefficients)."""
    for _ in range(1000):
        if kind == "highQ":
            freq = 10.0 ** rng.uniform(np.log10(40.0), np.log10(8000.0))
            q = rng.uniform(5.0, 10.0)
            gainDb = rng.uniform(-12.0, 12.0)
            kindName = rng.choice(["peq", "notch"])
        else:
            freq = 10.0 ** rng.uniform(np.log10(1.0), np.log10(200.0))
            q = 10.0 ** rng.uniform(np.log10(0.5), np.log10(10.0))
            gainDb = rng.uniform(-15.0, 15.0)
            kindName = rng.choice(["hpf", "peq"])
        w0 = 2.0 * np.pi * freq / SAMPLE_RATE
        cosW0 = np.cos(w0)
        alpha = np.sin(w0) / (2.0 * q)
        gainLin = 10.0 ** (gainDb / 40.0)
        if kindName == "hpf":
            b = [(1.0 + cosW0) / 2.0, -(1.0 + cosW0), (1.0 + cosW0) / 2.0]
            a = [1.0 + alpha, -2.0 * cosW0, 1.0 - alpha]
        elif kindName == "peq":
            b = [1.0 + alpha * gainLin, -2.0 * cosW0, 1.0 - alpha * gainLin]
            a = [1.0 + alpha / gainLin, -2.0 * cosW0, 1.0 - alpha / gainLin]
        else:
            b = [1.0, -2.0 * cosW0, 1.0]
            a = [1.0 + alpha, -2.0 * cosW0, 1.0 - alpha]
        raw = raw_from_ba(b, a).astype(np.float32)
        if bool(cbcs.check_stage(raw, True)):
            return raw
    raise RuntimeError("no accepted stage of kind " + kind)


def gen_coeff_set(kind, numSets, numStages, rng):
    """Generate direct-form coefficients [numSets, numStages, 5] or None."""
    if kind == "none":
        return None

    raw = np.zeros((numSets, numStages, NUM_RAW_COEFS))
    for setIdx in range(numSets):
        if kind == "identity":
            isIdentity = np.ones(numStages, dtype=bool)
        elif kind == "bypassMix":
            isIdentity = rng.random(numStages) < IDENTITY_PROB
            # keep at least one active stage and, with 2+ stages, one identity stage
            activeIdx = rng.integers(numStages)
            isIdentity[activeIdx] = False
            if (numStages > 1) and (not np.any(isIdentity)):
                isIdentity[(activeIdx + 1 + rng.integers(numStages - 1)) % numStages] = True
        else:
            isIdentity = np.zeros(numStages, dtype=bool)

        for stageIdx in range(numStages):
            if isIdentity[stageIdx]:
                raw[setIdx, stageIdx] = IDENTITY_RAW
            elif kind in ("lowHpf", "midHpf"):
                b, a = signal.iirfilter(
                    2,
                    LOW_HPF_FREQ if kind == "lowHpf" else MID_HPF_FREQ,
                    btype="highpass",
                    ftype="butter",
                    fs=SAMPLE_RATE,
                )
                raw[setIdx, stageIdx] = raw_from_ba(b, a)
            elif kind in ("highQ", "nearDc"):
                raw[setIdx, stageIdx] = gen_resonant_stage(kind, rng)
            else:
                raw[setIdx, stageIdx] = gen_active_stage(rng)

    return raw.astype(np.float32)


def process_test_case(testCase):
    """Convert str to int/float/bool for the numeric parameters."""
    for key in [
        "dataSize",
        "numChannels",
        "numStages",
        "dataPitch",
        "filterVarPitch",
        "enableSmoothing",
        "retuneBlock",
        "numExecReps",
        "numReps",
        "testCategory",
    ]:
        testCase[key] = int(testCase[key])
    testCase["smoothingCoeff"] = float(testCase["smoothingCoeff"])
    testCase["enableNChCoeffs"] = testCase["enableNChCoeffs"] == "True"
    return testCase


def run_reference(testCase, inputData, rawA, rawB):
    """Run the bit-exact model with the call sequence of the test driver."""
    dataSize = testCase["dataSize"]
    model = DSPLIB_cascadeBiquadHighPrecision(
        testCase["numStages"],
        testCase["numChannels"],
        testCase["enableNChCoeffs"],
        testCase["enableSmoothing"] == 1,
        testCase["smoothingCoeff"],
    )
    if rawA is not None:
        model.set_coeffs(rawA)

    outputData = np.zeros_like(inputData)
    outputData64 = np.zeros(inputData.shape, dtype=np.float64)
    for execRep in range(testCase["numExecReps"]):
        if (rawB is not None) and (execRep == testCase["retuneBlock"]):
            model.set_coeffs(rawB)
        rows = slice(execRep * dataSize, (execRep + 1) * dataSize)
        outputData[rows] = model.exec(inputData[rows])
        outputData64[rows] = model.exec64(inputData[rows])
        check_stable(testCase, model, execRep)

    return outputData, model, outputData64


def check_stable(testCase, model, execRep):
    """Every filter on the way between two stable filters has to be stable as well."""
    for setIdx in range(model.numSets):
        for stageIdx in range(model.numStages):
            # the poles of the single precision high precision coefficients the filter runs with
            gaa, gab = (float(v) for v in model.current[setIdx, stageIdx, 1:3])
            a1, a2 = -2.0 * gaa, (gaa * gaa) - gab
            radius = np.max(np.abs(np.roots([1.0, a1, a2])))
            if radius >= 1.0:
                raise RuntimeError(
                    "ID %s block %d set %d stage %d: pole radius %.7f"
                    % (testCase["ID"], execRep, setIdx, stageIdx, radius)
                )


def direct_form_reference(testCase, inputData, rawA):
    """Float64 direct-form cascade of the raw coefficients, no state-space mapping involved.

    Only valid when the coefficients never change after the first load.
    """
    numSets = testCase["numChannels"] if testCase["enableNChCoeffs"] else 1
    out = inputData.astype(np.float64)
    if rawA is None:
        return out

    for chIdx in range(testCase["numChannels"]):
        setIdx = chIdx if testCase["enableNChCoeffs"] else 0
        raw = rawA.reshape(numSets, testCase["numStages"], NUM_RAW_COEFS)[setIdx].astype(np.float64)
        sos = np.column_stack([raw[:, 0:3], np.ones(raw.shape[0]), raw[:, 3:5]])
        out[:, chIdx] = signal.sosfilt(sos, out[:, chIdx])
    return out


def snr_db(ref, test):
    noise = np.sum((ref - test) ** 2)
    return np.inf if noise == 0.0 else 10.0 * np.log10(np.sum(ref**2) / noise)


def gen_test_case_header_file(testCase, rng):
    testId = testCase["ID"]
    numSets = testCase["numChannels"] if testCase["enableNChCoeffs"] else 1
    numStages = testCase["numStages"]

    rawA = gen_coeff_set(testCase["coeffSetA"], numSets, numStages, rng)
    rawB = gen_coeff_set(testCase["coeffSetB"], numSets, numStages, rng)

    inputData = rng.uniform(
        low=-1.0,
        high=1.0,
        size=(testCase["numExecReps"] * testCase["dataSize"], testCase["numChannels"]),
    ).astype(np.float32)

    outputData, model, outputData64 = run_reference(testCase, inputData, rawA, rawB)

    # accuracy reference in float64: direct form of the raw coefficients while they never change,
    # otherwise the float64 shadow of the model, which follows the same coefficient schedule
    if rawB is None:
        refData64 = direct_form_reference(testCase, inputData, rawA)
        print("   ID %s direct-form vs shadow: %.1f dB" % (testId, snr_db(refData64, outputData64)))
    else:
        refData64 = outputData64
    print("   ID %s float32 model vs float64 reference: %.1f dB" % (testId, snr_db(refData64, outputData)))

    # final state rows: 2 * stage + {0: Sa, 1: Sb}
    stateOut = model.state.reshape(2 * numStages, testCase["numChannels"])

    # final coefficient buffer: the high precision rows and, with smoothing, the state of the smoothing
    # instance (start parameters, target parameters, target high precision), each of numStages * 5 rows
    # (row = stage * 5 + coefficient) with one column per coefficient set
    sections = [model.current]
    if model.smoother is not None:
        sections += [model.smoother.startPar, model.smoother.targetPar, model.smoother.targetOut]
    coeffOut = np.concatenate([sec.reshape(numSets, -1).T for sec in sections])

    arrays = [
        ("staticRefIn", inputData),
        ("staticRefRawCoeffA", None if rawA is None else rawA.reshape(numSets, -1)),
        ("staticRefRawCoeffB", None if rawB is None else rawB.reshape(numSets, -1)),
        ("staticRefOut", outputData),
        ("staticRefOutFp64", refData64, "double"),
        ("staticRefFilterCoeffOut", coeffOut),
    ]
    file_io.write_header_file(arrays, testCase, "staticRefCase" + str(testId) + ".h")

    return [np.min(outputData), np.max(outputData)]


def gen_testCaseParams(idatFile, testCase):
    testId = testCase["ID"]

    def static_name(prefix, present=True):
        if (testCase["testType"] == "STATIC") and present:
            return prefix + "Case" + testId
        return "NULL"

    if testCase["demoCase"] == "True":
        idatFile.write(
            "#if (defined(ALL_TEST_CASES) || (TEST_CASE == %d) || defined(DEMO_CASE))\n"
            % int(testId)
        )
    else:
        idatFile.write(
            "#if (defined(ALL_TEST_CASES) || (TEST_CASE == %d) || (TEST_CATEGORY == %d))\n"
            % (int(testId), testCase["testCategory"])
        )

    idatFile.write("{\n")
    idatFile.write("%s, // Test pattern \n" % testCase["testType"])
    idatFile.write("%s, // Input vector \n" % static_name("staticRefIn"))
    idatFile.write(
        "%s, // Initial direct-form coefficients \n"
        % static_name("staticRefRawCoeffA", testCase["coeffSetA"] != "none")
    )
    idatFile.write(
        "%s, // Retune direct-form coefficients \n"
        % static_name("staticRefRawCoeffB", testCase["coeffSetB"] != "none")
    )
    idatFile.write("%s, // Output vector \n" % static_name("staticRefOut"))
    idatFile.write("%s, // Double precision output vector \n" % static_name("staticRefOutFp64"))
    idatFile.write(
        "%s, // Final filter coefficients \n" % static_name("staticRefFilterCoeffOut")
    )
    idatFile.write("%s, // dataType \n" % DSPLIB_utils.resolve_dType(testCase["dataType"]))
    idatFile.write("%d, // dataSize \n" % testCase["dataSize"])
    idatFile.write("%d, // numChannels \n" % testCase["numChannels"])
    idatFile.write("%d, // numStages \n" % testCase["numStages"])
    idatFile.write("%d, // dataPitch \n" % testCase["dataPitch"])
    idatFile.write("%d, // filterVarPitch \n" % testCase["filterVarPitch"])
    idatFile.write("%d, // enableNChCoeffs \n" % (1 if testCase["enableNChCoeffs"] else 0))
    idatFile.write("%d, // enableSmoothing \n" % testCase["enableSmoothing"])
    idatFile.write("%sf, // smoothingCoeff \n" % repr(testCase["smoothingCoeff"]))
    idatFile.write("%d, // retuneBlock \n" % testCase["retuneBlock"])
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
    # per case seed keeps the data of a case stable when other cases change
    rng = np.random.default_rng(RNG_SEED + int(testCase["ID"]))
    selected = myArgs.allCases or (myArgs.testCase is None) or (myArgs.testCase == int(testCase["ID"]))
    if selected and testCase["testType"] == "STATIC":
        [minY, maxY] = gen_test_case_header_file(testCase, rng)
        print(
            "Test case generation completed for test ID",
            testCase["ID"],
            "w/ min:",
            minY,
            "and max",
            maxY,
        )

idatFileName = "../../%s/%s_idat.c" % (KERNEL_NAME, KERNEL_NAME)

with open(idatFileName, "w") as idatFile:
    gen_idat_file(idatFile, testCases)

if platform == "linux" or platform == "linux2":
    call(["clang-format", "-style=file", "-i", idatFileName])
    call(["indent", "-nut", "-i3", "-c55", "-l200", idatFileName])
    call(["rm", "-f", idatFileName + "~"])

print("Idat file generation completed")
