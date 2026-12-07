// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_cascadeBiquadCoeffSmoothing_IDAT_H

#define DSPLIB_cascadeBiquadCoeffSmoothing_IDAT_H

#include <dsplib.h>

/* include test infrastructure provided by DSPLIB */

#include "../common/DSPLIB_test.h"

typedef struct {
   uint8_t    testPattern;     /* see TI_memory.h, e.g. STATIC or RANDOM */
   void      *staticRawCoeffA; /* raw coefficients set before the first exec call, [numStages * 5][numSets], NULL => none */
   void      *staticRawCoeffB; /* raw coefficients set before exec call retuneBlock, NULL => none */
   void      *staticRawCoeffC; /* raw coefficients set before exec call retargetBlock, NULL => none */
   void      *staticOut;       /* expected output coefficients after every exec call, [numExecReps * numStages * 5][numSets] */
   void      *staticState;     /* expected final state buffer, [3 * numStages * 5][numSets] */
   uint32_t   dataType;
   uint32_t   numChannels;
   uint32_t   numStages;
   uint32_t   enableNChCoeffs;
   uint32_t   outFormat;
   uint32_t   outPadded; /* 1 => the output rows are padded by 3 elements */
   DSPLIB_F32 smoothingCoeff;
   uint32_t   retuneBlock;
   uint32_t   retargetBlock;
   uint32_t   outputDataLocation; /* 0 -> HEAP (probably L2SRAM), 1 -> MSMC */
   uint32_t   numExecReps;
   uint32_t   numReps;
   uint32_t   testID;
} DSPLIB_cascadeBiquadCoeffSmoothing_testParams_t;

void DSPLIB_cascadeBiquadCoeffSmoothing_getTestParams(DSPLIB_cascadeBiquadCoeffSmoothing_testParams_t **params,
                                                      int32_t                                          *numTests);

#endif /* define DSPLIB_cascadeBiquadCoeffSmoothing_IDAT_H */
