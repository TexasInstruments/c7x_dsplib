// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_cascadeBiquadHighPrecision_IDAT_H

#define DSPLIB_cascadeBiquadHighPrecision_IDAT_H

#include <dsplib.h>

/* include test infrastructure provided by DSPLIB */

#include "../common/DSPLIB_test.h"

typedef struct {
   uint8_t    testPattern;          /* see TI_memory.h, e.g. STATIC or RANDOM */
   void      *staticIn;             /* input, [numExecReps * dataSize][numChannels] */
   void      *staticRawCoeffA;      /* direct-form coefficients of the first set, NULL => none */
   void      *staticRawCoeffB;      /* direct-form coefficients of the retune, NULL => none */
   void      *staticOut;            /* expected output, [numExecReps * dataSize][numChannels] */
   void      *staticOutFp64;        /* double precision output, [numExecReps * dataSize][numChannels] */
   void      *staticFilterCoeffOut; /* expected final coefficient buffer */
   uint32_t   dataType;
   uint32_t   dataSize;
   uint32_t   numChannels;
   uint32_t   numStages;
   uint32_t   dataPitch;      /* bytes */
   uint32_t   filterVarPitch; /* bytes */
   uint32_t   enableNChCoeffs;
   uint32_t   enableSmoothing;
   DSPLIB_F32 smoothingCoeff;
   uint32_t   retuneBlock;        /* exec repetition before which staticRawCoeffB is set */
   uint32_t   outputDataLocation; /* 0 -> HEAP (probably L2SRAM), 1 -> MSMC */
   uint32_t   numExecReps;
   uint32_t   numReps;
   uint32_t   testID;
} DSPLIB_cascadeBiquadHighPrecision_testParams_t;

void DSPLIB_cascadeBiquadHighPrecision_getTestParams(DSPLIB_cascadeBiquadHighPrecision_testParams_t **params,
                                                    int32_t                                        *numTests);

#endif /* define DSPLIB_cascadeBiquadHighPrecision_IDAT_H */
