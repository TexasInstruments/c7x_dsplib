# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

import numpy as np


class DSPLIB_cmplx_conj:
    """Complex conjugate operation for test data generation.

    Encapsulates the conjugate computation for the different data types together with the
    generation of the interleaved input data (random data or hand-picked edge patterns).
    The reference is independent of the C code.

    Reference model (the output type is the input type):
      cfloat / cdouble : out = re - j*im, the sign bit of im is flipped (bit exact, 0.0 gives -0.0)
      cshort / cint    : out = re - j*im, the negation of the most negative value saturates
          to the most positive value
    """

    # Native complex input type -> scalar component type of the interleaved (re, im) data
    COMPLEX_TO_SCALAR = {
        "cfloat": "float",
        "cdouble": "double",
        "cshort": "int16_t",
        "cint": "int32_t",
    }

    # Edge patterns (testType of test_cases_list.csv, except RANDOM and STATIC)
    FLOAT_PATTERNS = ("zeros", "infinity", "overflow", "specials")
    INT_PATTERNS = ("extremes",)

    def __init__(self, dType="cfloat", length=1, testType="STATIC", testId=1, numReps=1):
        """Initialize the operation with the vector length and data type.

        Args:
            dType: Native complex input data type ("cfloat", "cdouble", "cshort", "cint")
            length: Number of complex samples (the input holds 2 * length elements)
            testType: Test pattern ("STATIC" random data, or ZEROS / INFINITY / OVERFLOW /
                      SPECIALS (float types), EXTREMES (integer types))
            testId: Test case ID, seeds the random generator
            numReps: Number of test repetitions

        """
        if dType not in self.COMPLEX_TO_SCALAR:
            raise ValueError("unsupported dType " + str(dType) + ": only native complex types are supported")
        self._complexType = dType
        self._dType = self.COMPLEX_TO_SCALAR[dType]  # scalar component type used by the reference
        self._length = length
        self._testType = testType
        self._testId = int(testId)
        self._numReps = numReps

        self._set_minmax_values()

    def _set_minmax_values(self):
        """Set the numpy type and the random range based on data type."""
        if self._dType == "float":
            self._minVal = -100.0
            self._maxVal = 100.0
            self._numpy_dtype = np.float32
        elif self._dType == "double":
            self._minVal = -100.0
            self._maxVal = 100.0
            self._numpy_dtype = np.float64
        elif self._dType == "int16_t":
            self._minVal = -32768
            self._maxVal = 32767
            self._numpy_dtype = np.int16
        elif self._dType == "int32_t":
            self._minVal = -(2**31)
            self._maxVal = 2**31 - 1
            self._numpy_dtype = np.int32
        else:
            raise ValueError("unsupported dType " + self._dType)

    @property
    def outType(self):
        """C type of the output elements (the conjugate keeps the input type)."""
        return self._dType

    def _corner_values(self):
        """Corner values placed at the start of the random input."""
        if self._dType == "float":
            return [0, 0, 3, 4, -5, 12, 1e-15, 1e-15, 1e15, -1e15]
        if self._dType == "double":
            return [0, 0, 3, 4, -5, 12, 1e-150, 1e-150, 1e150, -1e150]
        if self._dType == "int16_t":
            return [0, 0, 3, 4, -32768, -32768, 32767, 32767, 1, 0, 0, -1, -32768, 0]
        return [0, 0, 3, 4, -(2**31), -(2**31), 2**31 - 1, 2**31 - 1, 1, 0, 0, -1, -(2**31), 0]

    def _generate_edge_data(self, pattern):
        """Hand-picked special values (re, im pairs) for the edge-case patterns."""
        inf = np.inf
        if self._dType == "float":
            big, tiny = 3.0e38, 1.0e-38
        elif self._dType == "double":
            big, tiny = 1.0e308, 1.0e-308

        if pattern == "zeros":
            v = [0.0, 0.0, -0.0, -0.0, 0.0, 3.0, -4.0, 0.0, 0.0, 0.0, 0.0,
                 -5.0, 12.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, -0.0, 0.0, 0.0]
        elif pattern == "infinity":
            v = [inf, 0.0, 0.0, -inf, inf, inf, -inf, 1.0, 2.0, inf, -inf,
                 -inf, 3.0, 4.0, inf, -2.0, 0.0, 0.0, -inf, 5.0, 1.0, 1.0]
        elif pattern == "overflow":
            v = [big, big, -big, big, big, 0.0, 0.0, -big, 3.0, 4.0, tiny,
                 tiny, -tiny, tiny, 0.0, tiny, 0.0, 0.0, 6.0, 8.0, big, -big]
        elif pattern == "specials":
            sp = [0.0, inf, 2.0, -inf, 1.0, tiny, big, -0.0]
            v = []
            for k in range(self._length):
                v += [sp[k & 7], sp[(k * 3 + 1) & 7]]
        elif pattern == "extremes":
            mn, mx = self._minVal, self._maxVal
            v = [0, 0, mn, mn, mx, mx, mn, 0, 0, mn, mx, mn, 1, 1, 3, 4, -3, -4, 0, 1, 12, -5]
        else:
            raise ValueError("unknown test pattern " + pattern)
        assert len(v) == 2 * self._length, (pattern, len(v), self._length)
        return np.array(v, dtype=self._numpy_dtype)

    def generate_input_data(self):
        """Generate the interleaved input vector (re0, im0, re1, im1, ...).

        Returns:
            ndarray: Input data with 2 * length elements

        """
        pattern = "random" if self._testType == "STATIC" else self._testType.lower()
        if pattern != "random":
            return self._generate_edge_data(pattern)

        rng = np.random.RandomState(1000 + self._testId)
        n = 2 * self._length
        if np.issubdtype(self._numpy_dtype, np.integer):
            # int64 draw: randint cannot produce the full int32 range as int32
            inData = rng.randint(self._minVal, self._maxVal + 1, size=n, dtype=np.int64).astype(self._numpy_dtype)
        else:
            inData = rng.uniform(self._minVal, self._maxVal, size=n).astype(self._numpy_dtype)
        # corner values go first, except in short (boundary) vectors where they would replace
        # the random data completely
        corner = self._corner_values()
        m = min(len(corner), n) if self._length >= 16 else 0
        inData[:m] = np.array(corner[:m]).astype(inData.dtype)
        return inData

    def exec(self, inData):
        """Compute the complex conjugate of every complex sample.

        Args:
            inData: Interleaved input data with 2 * length elements

        Returns:
            ndarray: Interleaved conjugate, 2 * length elements (same type as the input)

        """
        outData = np.array(inData, copy=True)
        im = inData[1::2]
        if np.issubdtype(self._numpy_dtype, np.integer):
            # saturating negate, computed in int64
            outData[1::2] = np.clip(-im.astype(np.int64), self._minVal, self._maxVal).astype(self._numpy_dtype)
        else:
            outData[1::2] = -im  # flips the sign bit
        return outData

    def get_data_type_info(self):
        """Get data type information (min/max values and types).

        Returns:
            dict: Data type metadata

        """
        return {
            'dType': self._dType,
            'outType': self._dType,
            'minVal': self._minVal,
            'maxVal': self._maxVal,
            'numpy_dtype': self._dType
        }
