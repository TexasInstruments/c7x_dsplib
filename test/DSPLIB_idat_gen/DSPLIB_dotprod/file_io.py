# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

from __future__ import print_function
from subprocess import call
from sys import platform

import sys
import numpy as np
import csv


def write_attributes(f, attributes, stringToWrite):
    f.write("#ifdef WIN32\n")
    f.write(stringToWrite)
    f.write("#else\n")
    f.write(attributes + stringToWrite)
    f.write("#endif\n")
    f.write("{\n")


def write_header_file(in0, in1, out, testCase, headerFileName):
    testId = testCase["ID"]
    length = testCase["length"]
    dTypeIn0 = testCase["dTypeIn0"]
    dTypeOut = testCase["dTypeOut"]

    # Complex types are stored as interleaved (re, im) pairs of the real
    # component type; the output is a single complex value (2 elements).
    cplxMap = {"cfloat": "float", "cint": "int32_t", "cshort": "int16_t"}
    isComplex = dTypeIn0 in cplxMap
    outLength = 1
    if isComplex:
        length = length * 2
        outLength = 2
        dTypeIn0 = cplxMap[dTypeIn0]
        dTypeOut = cplxMap.get(dTypeOut, dTypeOut)

    attributesIn0 = '__attribute__((section(".staticData"))) static '
    attributesIn1 = '__attribute__((section(".staticData"))) static '
    attributesOut = '__attribute__((section(".staticData"))) static '

    outputDir = "../../DSPLIB_dotprod/test_data/"

    with open(outputDir + headerFileName, "w") as f:
        write_attributes(
            f,
            attributesIn0,
            dTypeIn0 + " " + "staticRefIn0Case" + str(testId) + "[]=\n",
        )
        for dimX in range(0, length):
            print("{:>2}".format(in0[dimX]), file=f, end=", ")
        f.write("\n};")
        f.write("\n\n")
        f.close()

    with open(outputDir + headerFileName, "a") as f:
        write_attributes(
            f,
            attributesIn1,
            dTypeIn0 + " " + "staticRefIn1Case" + str(testId) + "[]=\n",
        )
        for dimX in range(0, length):
            print("{:>2}".format(in1[dimX]), file=f, end=", ")
        f.write("\n};")
        f.write("\n\n")
        f.close()

    with open(outputDir + headerFileName, "a") as f:
        write_attributes(
            f,
            attributesOut,
            dTypeOut + " " + "staticRefOutCase" + str(testId) + "[]=\n",
        )
        if isComplex:
            for dimX in range(0, outLength):
                print("{:>2}".format(out[dimX]), file=f, end=", ")
        else:
            print("{:>2}".format(out), file=f, end="")
        f.write("\n};")
        f.write("\n\n")
        f.close()

    if platform == "linux" or platform == "linux2":
        call(
            [
                "indent",
                "-nut",
                "-i3",
                # "-c55",
                "-l100",
                outputDir + headerFileName,
            ]
        )
        call(["rm", outputDir + headerFileName + "~"])  # remove backup file
