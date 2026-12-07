// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "DSPLIB_cascadeBiquadHighPrecision_priv.h"

DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_init_cn(DSPLIB_kernelHandle         handle,
                                                        const DSPLIB_bufParams2D_t *bufParamsIn,
                                                        const DSPLIB_bufParams2D_t *bufParamsFilterCoeff,
                                                        const DSPLIB_bufParams2D_t *bufParamsFilterVar,
                                                        const DSPLIB_bufParams2D_t *bufParamsOut,
                                                        const DSPLIB_cascadeBiquadHighPrecision_InitArgs *pKerInitArgs)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   return status;
}

DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_exec_cn(DSPLIB_kernelHandle handle,
                                                        void *restrict pIn,
                                                        void *restrict pFilterCoeff,
                                                        void *restrict pFilterVar,
                                                        void *restrict pOut)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_cascadeBiquadHighPrecision_PrivArgs *pKerPrivArgs    = (DSPLIB_cascadeBiquadHighPrecision_PrivArgs *) handle;
   const DSPLIB_F32                           *pInLocal        = (const DSPLIB_F32 *) pIn;
   DSPLIB_F32                                 *pCoeffLocal     = (DSPLIB_F32 *) pFilterCoeff;
   DSPLIB_F32                                 *pVarLocal       = (DSPLIB_F32 *) pFilterVar;
   DSPLIB_F32                                 *pOutLocal       = (DSPLIB_F32 *) pOut;
   uint32_t                                    dataSize        = pKerPrivArgs->initArgs.dataSize;
   uint32_t                                    numStages       = pKerPrivArgs->initArgs.numStages;
   uint32_t                                    numChannels     = pKerPrivArgs->initArgs.numChannels;
   uint32_t                                    enableNChCoeffs = pKerPrivArgs->initArgs.enableNChCoeffs;
   uint32_t                                    inPitch         = pKerPrivArgs->dataBufferInPitch;
   uint32_t                                    outPitch        = pKerPrivArgs->dataBufferOutPitch;
   uint32_t                                    varPitch        = pKerPrivArgs->filterVarPitch;
   uint32_t                                    coeffPitch      = pKerPrivArgs->coeffPitch;
   const DSPLIB_F32                           *pStageCoeff;
   const DSPLIB_F32                           *pSrc;
   DSPLIB_F32                                 *pDst;
   uint32_t                                    srcPitch;
   DSPLIB_F32                                  fb;
   DSPLIB_F32                                  gaa;
   DSPLIB_F32                                  gab;
   DSPLIB_F32                                  k;
   DSPLIB_F32                                  fa;
   DSPLIB_F32                                  sa;
   DSPLIB_F32                                  sb;
   DSPLIB_F32                                  inSample;
   DSPLIB_F32                                  saNext;
   DSPLIB_F32                                  sbNext;
   DSPLIB_F32                                  outSample;

   /* one step of the coefficient ramp, with smoothing */

   if (pKerPrivArgs->rampActive == 1U) {
      DSPLIB_cascadeBiquadHighPrecision_smoothStep(handle, (DSPLIB_F32 *) pCoeffLocal);
   }

   for (uint32_t chIdx = 0U; chIdx < numChannels; chIdx++) {
      pStageCoeff = &pCoeffLocal[(enableNChCoeffs == 1U) ? chIdx : 0U];
      pSrc        = &pInLocal[chIdx];
      srcPitch    = inPitch;
      pDst        = &pOutLocal[chIdx];

      /* the first stage reads the input, later stages filter the output in place. Coefficient c of a stage
         is row (stage * 5) + c, column of the coefficient set */

      for (uint32_t stageIdx = 0U; stageIdx < numStages; stageIdx++) {
         fb  = pStageCoeff[((stageIdx * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS) +
                           DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_FB) *
                          coeffPitch];
         gaa = pStageCoeff[((stageIdx * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS) +
                            DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_GAA) *
                           coeffPitch];
         gab = pStageCoeff[((stageIdx * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS) +
                            DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_GAB) *
                           coeffPitch];
         k   = pStageCoeff[((stageIdx * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS) +
                          DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_K) *
                         coeffPitch];
         fa  = pStageCoeff[((stageIdx * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS) +
                           DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_FA) *
                          coeffPitch];

         sa = pVarLocal[(DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS * stageIdx * varPitch) + chIdx];
         sb = pVarLocal[(((DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS * stageIdx) + 1U) * varPitch) + chIdx];

         for (uint32_t sampleIdx = 0U; sampleIdx < dataSize; sampleIdx++) {
            inSample  = pSrc[sampleIdx * srcPitch];
            outSample = (k * inSample) + sa;
            saNext    = ((fa * inSample) + sb) + (gaa * sa);
            sbNext    = ((fb * inSample) + (gab * sa)) + (gaa * sb);
            sa        = saNext;
            sb        = sbNext;

            pDst[sampleIdx * outPitch] = outSample;
         }

         pVarLocal[(DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS * stageIdx * varPitch) + chIdx]          = sa;
         pVarLocal[(((DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS * stageIdx) + 1U) * varPitch) + chIdx] = sb;

         pSrc     = pDst;
         srcPitch = outPitch;
      }
   }

   return status;
}
