// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_SAMPLEANDHOLD_IXX_IXX_OXX_IDAT_H

#define DSPLIB_SAMPLEANDHOLD_IXX_IXX_OXX_IDAT_H

#include <dsplib.h>

// include test infrastructure provided by DSPLIB
#include "../common/DSPLIB_test.h"

typedef struct {
   uint8_t testPattern; /* 0: constant, 1: sequential, 2: random, 3: static
                           array, 4: file, etc */
   void    *staticIn;
   void    *staticTrig;
   void    *staticOut;
   uint32_t dataType;
   uint32_t trigType;
   uint8_t  isInterleave;
   uint32_t inSamples;
   uint32_t inChannels;
   uint32_t trigSamples;
   uint32_t trigChannels;
   uint32_t numExecReps;
   uint32_t strideIn;
   uint32_t strideTrig;
   uint32_t strideOut;
   uint32_t outputDataLocation; // 0 -> HEAP (probably L2SRAM), 1 -> MSMC
   uint32_t numReps;
   uint32_t testID;
} DSPLIB_sampleAndHold_testParams_t;

void DSPLIB_sampleAndHold_getTestParams(DSPLIB_sampleAndHold_testParams_t **params, int32_t *numTests);

#endif /* define DSPLIB_SAMPLEANDHOLD_IXX_IXX_OXX_IDAT_H */
