# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

import numpy as np

MIN_LENGTH_FOR_CORNER_VALUES = 16

class DSPLIB_cmplx_mag:
    """Complex magnitude operation for test data generation.

    Encapsulates the magnitude computation for the different native complex data types
    (cfloat, cdouble) together with the generation of the interleaved input
    data (random data or hand-picked edge patterns). The reference is independent of the C
    code. A complex element is stored as two consecutive scalars (re, im) of the component
    type given by COMPLEX_TO_SCALAR; the magnitude is real.

    Reference model:
      float  : q = re*re + im*im in float32, out = float32(sqrt(double(q)))
      double : out = sqrt(re*re + im*im) in float64
    """

    # Native complex input type -> scalar component type of the interleaved (re, im) data
    COMPLEX_TO_SCALAR = {
        "cfloat": "float",
        "cdouble": "double",
    }

    # Edge patterns (testType of test_cases_list.csv, except RANDOM and STATIC)
    FLOAT_PATTERNS = ("zeros", "infinity", "overflow", "specials")

    def __init__(self, dType="cfloat", length=1, testType="STATIC", testId=1, numReps=1):
        """Initialize the operation with the vector length and data type.

        Args:
            dType: Native complex input data type ("cfloat", "cdouble")
            length: Number of complex samples (the input holds 2 * length elements)
            testType: Test pattern ("STATIC" random data, or ZEROS / INFINITY / OVERFLOW /
                      SPECIALS)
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
        """Set the numpy type, the output type and the random range based on data type."""
        if self._dType == "float":
            self._minVal = -100.0
            self._maxVal = 100.0
            self._numpy_dtype = np.float32
            self._outType = "float"
            self._numpy_out_dtype = np.float32
        elif self._dType == "double":
            self._minVal = -100.0
            self._maxVal = 100.0
            self._numpy_dtype = np.float64
            self._outType = "double"
            self._numpy_out_dtype = np.float64
        else:
            raise ValueError("unsupported dType " + self._dType)

    @property
    def outType(self):
        """C type of the output elements."""
        return self._outType

    def _corner_values(self):
        """Corner values placed at the start of the random input."""
        if self._dType == "float":
            return [0, 0, 3, 4, -5, 12, 1e-15, 1e-15, 1e15, -1e15]
        return [0, 0, 3, 4, -5, 12, 1e-150, 1e-150, 1e150, -1e150]

    def _generate_edge_data(self, pattern):
        """Hand-picked special values (re, im pairs) for the edge-case patterns."""
        inf = np.inf
        if self._dType == "float":
            big, mid = 1.0e30, 1.0e19
        elif self._dType == "double":
            big, mid = 1.0e200, 1.0e150

        if pattern == "zeros":
            v = [0.0, 0.0, -0.0, -0.0, 0.0, 3.0, -4.0, 0.0, 0.0, 0.0, 0.0,
                 -5.0, 12.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, -0.0, 0.0, 0.0]
        elif pattern == "infinity":
            v = [inf, 0.0, 0.0, -inf, inf, inf, -inf, 1.0, 2.0, inf, -inf,
                 -inf, 3.0, 4.0, inf, -2.0, 0.0, 0.0, -inf, 5.0, 1.0, 1.0]
        elif pattern == "overflow":
            v = [big, big, -big, big, big, 0.0, 0.0, -big, 3.0, 4.0, mid,
                 mid, 1e-3, 1e-3, 0.0, 1e-3, 0.0, 0.0, 6.0, 8.0, 1e5, 1e5]
        elif pattern == "specials":
            sp = [0.0, inf, 2.0, -inf, 1.0, -2.0, big, 7.0]
            v = []
            for k in range(self._length):
                v += [sp[k & 7], sp[(k * 3 + 1) & 7]]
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
        inData = rng.uniform(self._minVal, self._maxVal, size=n).astype(self._numpy_dtype)
        # corner values go first, except in short (boundary) vectors where they would replace
        # the random data completely
        corner = self._corner_values()
        m = min(len(corner), n) if self._length >= MIN_LENGTH_FOR_CORNER_VALUES else 0
        inData[:m] = np.array(corner[:m]).astype(inData.dtype)
        return inData

    def exec(self, inData):
        """Compute the magnitude of every complex sample.

        Args:
            inData: Interleaved input data with 2 * length elements

        Returns:
            ndarray: Magnitude, one element per complex sample (type: see outType)

        """
        re = inData[0::2]
        im = inData[1::2]
        with np.errstate(over="ignore", invalid="ignore"):
            if self._dType == "float":
                q = (re * re + im * im).astype(np.float32)
                return np.sqrt(q.astype(np.float64)).astype(np.float32)
            return np.sqrt(re * re + im * im)

    def get_data_type_info(self):
        """Get data type information (min/max values and types).

        Returns:
            dict: Data type metadata

        """
        return {
            'dType': self._complexType,
            'outType': self._outType,
            'minVal': self._minVal,
            'maxVal': self._maxVal,
            'numpy_dtype': self._dType  # scalar component type
        }
