# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

from __future__ import print_function

import os

import numpy as np


KERNEL = "DSPLIB_cmplx_conj"
IN0_BASE = "staticRefIn0Case"
OUT_BASE = "staticRefOutCase"


def write_attributes(f, attributes, stringToWrite):
    """Write platform-specific attributes for section and alignment."""
    f.write("#ifdef WIN32\n")
    f.write(stringToWrite)
    f.write("#else\n")
    f.write(attributes + stringToWrite)
    f.write("#endif\n")
    f.write("{\n")


# Native complex input type -> C scalar type of the interleaved (re, im) array
SCALAR_C_TYPE = {
    "cfloat": "float",
    "cdouble": "double",
    "cshort": "int16_t",
    "cint": "int32_t",
}


def fmt_value(v, cType):
    """Format one element so that it is exact when read back by the C compiler."""
    if cType in ("float", "double") and np.isinf(v):
        return "INFINITY" if v > 0 else "-INFINITY"  # <math.h>
    if cType in ("float", "double"):
        txt = "{:.9g}".format(float(v)) if cType == "float" else "{:.17g}".format(float(v))
        if not any(c in txt for c in ".en"):
            txt += ".0"  # make sure the literal is a floating-point constant
        return txt + ("f" if cType == "float" else "")
    if cType.startswith("u"):
        return "{:d}u".format(int(v))
    return "{:d}".format(int(v))


def write_test_data(fd, d, name, cType, perLine=8):
    """Write a 1-D numpy array as a static C array placed in .staticData."""
    d = np.asarray(d).reshape(-1)
    fd.write(f"// {name}: {d.size} elements of {cType}\n")
    write_attributes(
        fd,
        '__attribute__((section(".staticData"))) \nstatic ',
        f"{cType} {name} [] =\n",
    )
    for i, v in enumerate(d):
        print(fmt_value(v, cType), file=fd, end=", ")
        if (i + 1) % perLine == 0:
            print("", file=fd)
    fd.write("\n};")
    fd.write("\n\n")


def write_header_file(inData, outData, testCase, outType, headerFileName):
    """Write input and output test data of one test case to a C header file."""
    testId = testCase["ID"]
    outputDir = f"../../{KERNEL}/test_data/"

    if not os.path.exists(outputDir):
            os.makedirs(outputDir)

    with open(outputDir + headerFileName, "w") as f:
        write_test_data(f, inData, f"{IN0_BASE}{testId}", SCALAR_C_TYPE[testCase["dTypeIn0"]])
        write_test_data(f, outData, f"{OUT_BASE}{testId}", outType)
