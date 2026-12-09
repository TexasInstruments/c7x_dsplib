// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_MULTIPLIER_IXX_IXX_OXX_IDAT_H

#define DSPLIB_MULTIPLIER_IXX_IXX_OXX_IDAT_H

#include <dsplib.h>

// include test infrastructure provided by DSPLIB
#include "../common/DSPLIB_test.h"

typedef struct {
   uint8_t  testPattern;        /* 0: constant, 1: sequential, 2: random, 3: static array, 4: file, etc */
   void   **staticIn;           // Pointer to an array of input buffer pointers
   void    *staticOut;          // Expected output buffer pointer
   uint32_t numCols;          // Number of columns
   int32_t *inRows;         // Number of rows of each input
   uint32_t numInputs;          // Number of inputs
   uint32_t outRows;        // Number of rows of the output
   uint8_t  isInterleave;       // Flag for column-major input and output buffers
   uint8_t  reduceRows;   // Flag for taking the product over all rows into one output row
   uint8_t  colVector;    // Flag for the first input being a column vector (one column, inRows[0] rows)
   uint32_t rowPadding;         // Elements added to the stride of every buffer (0 => packed rows)
   uint32_t dataType;           // Precision (e.g., DSPLIB_FLOAT32)
   uint32_t outputDataLocation; // 0 -> HEAP (L2SRAM), 1 -> MSMC
   uint32_t numReps;            // Number of repetitions
   uint32_t testID;             // Test ID
} DSPLIB_multiplier_testParams_t;

void DSPLIB_multiplier_getTestParams(DSPLIB_multiplier_testParams_t **params, int32_t *numTests);

#endif /* define DSPLIB_MULTIPLIER_IXX_IXX_OXX_IDAT_H */
