# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

from __future__ import print_function
from subprocess import call
from sys import platform

import sys
import numpy as np
import csv
import os


def write_attributes(f, attributes, stringToWrite):
    f.write("#ifdef WIN32\n")
    f.write(stringToWrite)
    f.write("#else\n")
    f.write(attributes + stringToWrite)
    f.write("#endif\n")
    f.write("{\n")


def c_literal(value, dType):
    """Format one array element as a C literal."""
    if dType == "uint64_t":
        return str(int(value)) + "ULL"
    if dType == "int64_t" and value == np.iinfo(np.int64).min:
        return "(-9223372036854775807LL - 1)"
    if dType == "int32_t" and value == np.iinfo(np.int32).min:
        return "(-2147483647 - 1)"
    if dType == "uint32_t":
        return str(int(value)) + "U"
    return "{:>2}".format(value)


def write_header_file(in0, trig, out, testCase, headerFileName):
    testId = testCase["ID"]
    numExecReps = testCase["numExecReps"]
    dType = testCase["dType"]
    trigType = testCase["trigType"]

    attributesIn0 = '__attribute__((section(".staticData"))) static '
    attributesTrig = '__attribute__((section(".staticData"))) static '
    attributesOut = '__attribute__((section(".staticData"))) static '

    outputDir = "../../DSPLIB_sampleAndHold/test_data/"

    if not os.path.exists(outputDir):
        os.makedirs(outputDir)

    with open(outputDir + headerFileName, "w") as f:
        write_attributes(
            f,
            attributesIn0,
            dType + " " + "staticRefInCase" + str(testId) + "[]=\n",
        )
        for dimY in range(0, in0.shape[0]):
            if dimY % (in0.shape[0] // numExecReps) == 0:
                print("// Frame %d" % (dimY // (in0.shape[0] // numExecReps)), file=f)
            for dimX in range(0, in0.shape[1]):
                print(c_literal(in0[dimY, dimX], dType), file=f, end=", ")
            print(" ", file=f)
        f.write("\n};")
        f.write("\n\n")
        f.close()

    with open(outputDir + headerFileName, "a") as f:
        write_attributes(
            f,
            attributesTrig,
            trigType + " " + "staticRefTrigCase" + str(testId) + "[]=\n",
        )
        for dimY in range(0, trig.shape[0]):
            if dimY % (trig.shape[0] // numExecReps) == 0:
                print("// Frame %d" % (dimY // (trig.shape[0] // numExecReps)), file=f)
            for dimX in range(0, trig.shape[1]):
                print(c_literal(trig[dimY, dimX], trigType), file=f, end=", ")
            print(" ", file=f)
        f.write("\n};")
        f.write("\n\n")
        f.close()

    with open(outputDir + headerFileName, "a") as f:
        write_attributes(
            f,
            attributesOut,
            dType + " " + "staticRefOutCase" + str(testId) + "[]=\n",
        )
        for dimY in range(0, out.shape[0]):
            if dimY % (out.shape[0] // numExecReps) == 0:
                print("// Frame %d" % (dimY // (out.shape[0] // numExecReps)), file=f)
            for dimX in range(0, out.shape[1]):
                print(c_literal(out[dimY, dimX], dType), file=f, end=", ")
            print(" ", file=f)
        f.write("\n};")
        f.write("\n\n")
        f.close()

    if platform == "linux" or platform == "linux2":
        call(["indent", "-nut", "-i3", "-l100", outputDir + headerFileName])
        call(["rm", "-f", outputDir + headerFileName + "~"])  # remove backup file
