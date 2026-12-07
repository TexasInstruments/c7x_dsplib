// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "DSPLIB_cascadeBiquadCoeffSmoothing_priv.h"

DSPLIB_STATUS
DSPLIB_cascadeBiquadCoeffSmoothing_init_cn(DSPLIB_kernelHandle                                handle,
                                           const DSPLIB_bufParams2D_t                        *bufParamsState,
                                           const DSPLIB_bufParams2D_t                        *bufParamsOut,
                                           const DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs *pKerInitArgs)
{
   return DSPLIB_SUCCESS;
}

void DSPLIB_cascadeBiquadCoeffSmoothing_exec_cn(DSPLIB_kernelHandle handle, DSPLIB_F32 *pState, DSPLIB_F32 *pOut)
{
   DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *pKerPrivArgs  = (DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *) handle;
   uint32_t                                     numStages     = pKerPrivArgs->initArgs.numStages;
   uint32_t                                     numSets       = pKerPrivArgs->numSets;
   uint32_t                                     statePitch    = pKerPrivArgs->statePitch;
   uint32_t                                     outPitch      = pKerPrivArgs->outPitch;
   uint32_t                                     sectionOffset = pKerPrivArgs->sectionOffset;
   uint32_t                                     outFormat     = pKerPrivArgs->initArgs.outFormat;
   const DSPLIB_F32                            *pStart        = &pState[0];
   const DSPLIB_F32                            *pTarget       = &pState[sectionOffset];
   const DSPLIB_F32                            *pTargetOut    = &pState[2U * sectionOffset];
   DSPLIB_D64                                   progress;
   uint32_t                                     rowIdx;
   DSPLIB_F32                                   startStage[DSPLIB_BIQUAD_COEFF_NUM];
   DSPLIB_F32                                   targetStage[DSPLIB_BIQUAD_COEFF_NUM];
   DSPLIB_F32                                   outStage[DSPLIB_BIQUAD_COEFF_NUM];

   /* exec runs once per block. it does nothing before the first set, or when no ramp is running, so pOut keeps
      the last values it was given */

   if ((pKerPrivArgs->coeffsLoaded == 1U) && (pKerPrivArgs->updateActive == 1U)) {

      /* step progress down by smoothingCoeff, clamped at 0. progress is 1 at the start of the ramp and reaches
         0 after 1 / smoothingCoeff blocks */

      progress               = pKerPrivArgs->progress - (DSPLIB_D64) pKerPrivArgs->initArgs.smoothingCoeff;
      progress               = (progress > 0.0) ? progress : 0.0;
      pKerPrivArgs->progress = progress;

      for (uint32_t setIdx = 0U; setIdx < numSets; setIdx++) {
         for (uint32_t stageIdx = 0U; stageIdx < numStages; stageIdx++) {
            rowIdx = stageIdx * (uint32_t) DSPLIB_BIQUAD_COEFF_NUM;

            /* mid-ramp, interpolate the parameters from start to target and convert them to the output format.
               the last step (progress 0) copies the stored target in the output format, so a finished ramp equals
               a single set bit for bit */

            if (progress > 0.0) {

               /* ramp still running: read the start and target parameters of this stage and set */

               for (uint32_t coeffIdx = 0U; coeffIdx < (uint32_t) DSPLIB_BIQUAD_COEFF_NUM; coeffIdx++) {
                  startStage[coeffIdx]  = pStart[((rowIdx + coeffIdx) * statePitch) + setIdx];
                  targetStage[coeffIdx] = pTarget[((rowIdx + coeffIdx) * statePitch) + setIdx];
               }

               /* interpolate the parameters at progress, then convert them to the output format in outStage */

               DSPLIB_cascadeBiquadCoeffSmoothing_stageAt(startStage, targetStage, progress, outFormat, outStage);
            }
            else {

               /* last step: progress reached 0, so copy the stored target in the output format */

               for (uint32_t coeffIdx = 0U; coeffIdx < (uint32_t) DSPLIB_BIQUAD_COEFF_NUM; coeffIdx++) {
                  outStage[coeffIdx] = pTargetOut[((rowIdx + coeffIdx) * statePitch) + setIdx];
               }
            }

            /* write the 5 output coefficients of this stage and set into pOut */

            for (uint32_t coeffIdx = 0U; coeffIdx < (uint32_t) DSPLIB_BIQUAD_COEFF_NUM; coeffIdx++) {
               pOut[((rowIdx + coeffIdx) * outPitch) + setIdx] = outStage[coeffIdx];
            }
         }
      }

      /* if progress reached 0 this block was the last step, so clear updateActive and exec stops until the next set */

      if (progress <= 0.0) {

         /* ramp finished: clear updateActive so the following blocks skip the ramp */

         pKerPrivArgs->updateActive = 0U;
      }
   }
}
