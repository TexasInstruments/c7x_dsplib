// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "DSPLIB_cascadeBiquadCoeffSmoothing_priv.h"

int32_t
DSPLIB_cascadeBiquadCoeffSmoothing_getHandleSize(const DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs *pKerInitArgs)
{
   (void) pKerInitArgs;

   return (int32_t) sizeof(DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs);
}

/* the kernel indexes every buffer with 32-bit element offsets, so rows times row pitch has to fit in 32 bits */

static uint32_t DSPLIB_cascadeBiquadCoeffSmoothing_fitsIndex(const DSPLIB_bufParams2D_t *pBufParams)
{
   uint64_t numElements =
       (uint64_t) pBufParams->dim_y * ((uint64_t) pBufParams->stride_y / (uint64_t) sizeof(DSPLIB_F32));

   return (numElements <= (uint64_t) UINT32_MAX) ? 1U : 0U;
}

DSPLIB_STATUS DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc(uint32_t              dataType,
                                                                    uint32_t              numStages,
                                                                    uint32_t              numChannels,
                                                                    uint32_t              enableNChCoeffs,
                                                                    DSPLIB_bufParams2D_t *pBufParamsState)
{
   DSPLIB_STATUS status   = DSPLIB_SUCCESS;
   uint64_t      eleCount = (uint64_t) DSPLIB_max_simd<DSPLIB_FLOAT32>::value;
   uint64_t      dimX;
   uint64_t      dimY;
   uint64_t      pitchElems;
   uint64_t      strideBytes;

   if (pBufParamsState == NULL) {
      status = DSPLIB_ERR_NULL_POINTER;
   }
   else if (dataType != (uint32_t) DSPLIB_FLOAT32) {
      status = DSPLIB_ERR_INVALID_TYPE;
   }
   else if ((numStages == 0U) || (numChannels == 0U)) {
      status = DSPLIB_ERR_INVALID_VALUE;
   }
   else if ((enableNChCoeffs != 0U) && (enableNChCoeffs != 1U)) {
      status = DSPLIB_ERR_INVALID_VALUE;
   }
   else {
      dimX = (enableNChCoeffs == 1U) ? (uint64_t) numChannels : 1U;
      dimY = (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_STATE_SECTIONS * (uint64_t) numStages *
             (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS;


      /* a row holds one parameter of every set, padded to whole vectors so that every row starts vector aligned */

      pitchElems  = (enableNChCoeffs == 1U) ? (((dimX + eleCount) - 1U) / eleCount) * eleCount : dimX;
      strideBytes = pitchElems * (uint64_t) DSPLIB_sizeof(dataType);

      if ((strideBytes > (uint64_t) INT32_MAX) || ((dimY * pitchElems) > (uint64_t) UINT32_MAX)) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else {
         pBufParamsState->data_type = dataType;
         pBufParamsState->dim_x     = (uint32_t) dimX;
         pBufParamsState->dim_y     = (uint32_t) dimY;
         pBufParamsState->stride_y  = (int32_t) strideBytes;
      }
   }

   return status;
}

DSPLIB_STATUS DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff(DSPLIB_F32  rampTimeMs,
                                                                    DSPLIB_F32  sampleRate,
                                                                    uint32_t    blockSize,
                                                                    DSPLIB_F32 *pSmoothingCoeff)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;
   DSPLIB_D64    numBlocks;
   DSPLIB_F32    smoothingCoeff;

   if (pSmoothingCoeff == NULL) {
      status = DSPLIB_ERR_NULL_POINTER;
   }
   else if ((!(rampTimeMs >= 0.0f)) || (!(sampleRate > 0.0f)) || (blockSize == 0U)) {
      status = DSPLIB_ERR_INVALID_VALUE;
   }
   else {
      numBlocks = ceil((((DSPLIB_D64) rampTimeMs * 1.0e-3) * (DSPLIB_D64) sampleRate) / (DSPLIB_D64) blockSize);
      numBlocks = (numBlocks > 1.0) ? numBlocks : 1.0;

      if (!(numBlocks <= (1.0 / (DSPLIB_D64) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_MIN_SMOOTHING_COEFF))) {
         status = DSPLIB_ERR_INVALID_VALUE;
      }
      else {
         smoothingCoeff = (DSPLIB_F32) (1.0 / numBlocks);


         /* round up so that numBlocks steps reach the target */

         if ((numBlocks * (DSPLIB_D64) smoothingCoeff) < 1.0) {
            smoothingCoeff = nextafterf(smoothingCoeff, 2.0f);
         }

         *pSmoothingCoeff = smoothingCoeff;
      }
   }

   return status;
}

DSPLIB_STATUS
DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(DSPLIB_kernelHandle                                handle,
                                                    const DSPLIB_bufParams2D_t                        *bufParamsState,
                                                    const DSPLIB_bufParams2D_t                        *bufParamsOut,
                                                    const DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs *pKerInitArgs)
{
   DSPLIB_STATUS status  = DSPLIB_SUCCESS;
   int32_t       eleSize = (int32_t) sizeof(DSPLIB_F32);
   uint32_t      numSets;

   if ((handle == NULL) || (bufParamsState == NULL) || (bufParamsOut == NULL) || (pKerInitArgs == NULL)) {
      status = DSPLIB_ERR_NULL_POINTER;
   }

   if (status == DSPLIB_SUCCESS) {
      if ((bufParamsState->data_type != (uint32_t) DSPLIB_FLOAT32) ||
          (bufParamsOut->data_type != (uint32_t) DSPLIB_FLOAT32)) {
         status = DSPLIB_ERR_INVALID_TYPE;
      }
   }

   if (status == DSPLIB_SUCCESS) {
      if ((pKerInitArgs->funcStyle != (int8_t) DSPLIB_FUNCTION_NATC) &&
          (pKerInitArgs->funcStyle != (int8_t) DSPLIB_FUNCTION_OPTIMIZED)) {
         status = DSPLIB_ERR_INVALID_VALUE;
      }
      else if ((pKerInitArgs->numChannels == 0U) || (pKerInitArgs->numStages == 0U)) {
         status = DSPLIB_ERR_INVALID_VALUE;
      }
      else if ((pKerInitArgs->enableNChCoeffs != 0U) && (pKerInitArgs->enableNChCoeffs != 1U)) {
         status = DSPLIB_ERR_INVALID_VALUE;
      }
      else if ((pKerInitArgs->outFormat != DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_HP) &&
               (pKerInitArgs->outFormat != DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_DF)) {
         status = DSPLIB_ERR_INVALID_VALUE;
      }
      else if (!((pKerInitArgs->smoothingCoeff >= DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_MIN_SMOOTHING_COEFF) &&
                 (pKerInitArgs->smoothingCoeff <= 1.0f))) {
         status = DSPLIB_ERR_INVALID_VALUE;
      }
      else {
         /* nothing to do here */
      }
   }

   if (status == DSPLIB_SUCCESS) {
      numSets = (pKerInitArgs->enableNChCoeffs == 1U) ? pKerInitArgs->numChannels : 1U;

      if ((bufParamsState->dim_x != numSets) ||
          ((uint64_t) bufParamsState->dim_y !=
           ((uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_STATE_SECTIONS *
            (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS * (uint64_t) pKerInitArgs->numStages))) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else if ((bufParamsOut->dim_x < numSets) ||
               ((uint64_t) bufParamsOut->dim_y <
                ((uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS * (uint64_t) pKerInitArgs->numStages))) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else if (((int64_t) bufParamsState->stride_y < ((int64_t) bufParamsState->dim_x * (int64_t) eleSize)) ||
               ((int64_t) bufParamsOut->stride_y < ((int64_t) bufParamsOut->dim_x * (int64_t) eleSize))) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else if (((bufParamsState->stride_y % eleSize) != 0) || ((bufParamsOut->stride_y % eleSize) != 0)) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else if ((DSPLIB_cascadeBiquadCoeffSmoothing_fitsIndex(bufParamsState) == 0U) ||
               (DSPLIB_cascadeBiquadCoeffSmoothing_fitsIndex(bufParamsOut) == 0U)) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else {
         /* nothing to do here */
      }
   }

   return status;
}

DSPLIB_STATUS DSPLIB_cascadeBiquadCoeffSmoothing_init(DSPLIB_kernelHandle                                handle,
                                                      const DSPLIB_bufParams2D_t                        *bufParamsState,
                                                      const DSPLIB_bufParams2D_t                        *bufParamsOut,
                                                      const DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs *pKerInitArgs)
{
   DSPLIB_STATUS                                status       = DSPLIB_SUCCESS;
   DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *pKerPrivArgs = (DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *) handle;
   uint32_t                                     eleSize      = (uint32_t) sizeof(DSPLIB_F32);

   pKerPrivArgs->initArgs   = *pKerInitArgs;
   pKerPrivArgs->statePitch = (uint32_t) bufParamsState->stride_y / eleSize;
   pKerPrivArgs->outPitch   = (uint32_t) bufParamsOut->stride_y / eleSize;
   pKerPrivArgs->numSets    = (pKerInitArgs->enableNChCoeffs == 1U) ? pKerInitArgs->numChannels : 1U;
   pKerPrivArgs->sectionOffset =
       pKerInitArgs->numStages * (uint32_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS * pKerPrivArgs->statePitch;
   pKerPrivArgs->updateActive = 0U;
   pKerPrivArgs->coeffsLoaded = 0U;
   pKerPrivArgs->progress     = 0.0;

   if (pKerInitArgs->funcStyle == (int8_t) DSPLIB_FUNCTION_NATC) {
      status = DSPLIB_cascadeBiquadCoeffSmoothing_init_cn(handle, bufParamsState, bufParamsOut, pKerInitArgs);

      if (status == DSPLIB_SUCCESS) {
         pKerPrivArgs->execute = DSPLIB_cascadeBiquadCoeffSmoothing_exec_cn;
      }
   }
   else {
      status = DSPLIB_cascadeBiquadCoeffSmoothing_init_ci(handle, bufParamsState, bufParamsOut, pKerInitArgs);

      if (status == DSPLIB_SUCCESS) {
         pKerPrivArgs->execute = DSPLIB_cascadeBiquadCoeffSmoothing_exec_ci;
      }
   }

   return status;
}

DSPLIB_STATUS DSPLIB_cascadeBiquadCoeffSmoothing_set(DSPLIB_kernelHandle handle,
                                                     const void *restrict pRawCoeff,
                                                     void *restrict pState,
                                                     void *restrict pOut)
{
   DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *pKerPrivArgs = (DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *) handle;
   const DSPLIB_F32                            *pRawLocal    = (const DSPLIB_F32 *) pRawCoeff;
   DSPLIB_F32                                  *pStateLocal  = (DSPLIB_F32 *) pState;
   DSPLIB_F32                                  *pOutLocal    = (DSPLIB_F32 *) pOut;
   uint32_t                                     numStages    = pKerPrivArgs->initArgs.numStages;
   uint32_t                                     numSets      = pKerPrivArgs->numSets;
   uint32_t                                     statePitch   = pKerPrivArgs->statePitch;
   uint32_t                                     outPitch     = pKerPrivArgs->outPitch;
   uint32_t                                     outFormat    = pKerPrivArgs->initArgs.outFormat;
   DSPLIB_D64                                   progress     = pKerPrivArgs->progress;
   DSPLIB_F32                                  *pStart       = &pStateLocal[0];
   DSPLIB_F32                                  *pTarget      = &pStateLocal[pKerPrivArgs->sectionOffset];
   DSPLIB_F32                                  *pTargetOut   = &pStateLocal[2U * pKerPrivArgs->sectionOffset];

   /* the first set, or a ramp of one block (smoothingCoeff of 1), is applied at once with no ramp */

   uint32_t immediate =
       ((pKerPrivArgs->coeffsLoaded == 0U) || (pKerPrivArgs->initArgs.smoothingCoeff >= 1.0f)) ? 1U : 0U;
   uint32_t   rowIdx;
   uint32_t   bufIdx;
   DSPLIB_F32 rawStage[DSPLIB_BIQUAD_COEFF_NUM];
   DSPLIB_F32 parStage[DSPLIB_BIQUAD_COEFF_NUM];
   DSPLIB_F32 outStage[DSPLIB_BIQUAD_COEFF_NUM];
   DSPLIB_F32 newStart[DSPLIB_BIQUAD_COEFF_NUM];

   /* coefficient c of stage i of set j is row (i * 5) + c, column j, in pRawCoeff (row pitch numSets) and in each
      section of the state buffer (row pitch statePitch) */

   for (uint32_t setIdx = 0U; setIdx < numSets; setIdx++) {
      for (uint32_t stageIdx = 0U; stageIdx < numStages; stageIdx++) {
         rowIdx = stageIdx * (uint32_t) DSPLIB_BIQUAD_COEFF_NUM;

         /* gather the 5 raw coefficients of this stage and set */

         for (uint32_t coeffIdx = 0U; coeffIdx < (uint32_t) DSPLIB_BIQUAD_COEFF_NUM; coeffIdx++) {
            rawStage[coeffIdx] = pRawLocal[((rowIdx + coeffIdx) * numSets) + setIdx];
         }

         /* convert the raw coefficients to the 5 interpolated parameters [k g1 g2 Gaa r] */

         DSPLIB_cascadeBiquadCoeffSmoothing_rawToParams(rawStage, parStage);

         /* the target in the output format. it is written to the output when the ramp ends, so a settled ramp is
            bit identical to loading the set at once */

         if (outFormat == DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_HP) {
            DSPLIB_biquadCoeff_convertStage(rawStage, outStage);
         }
         else {
            for (uint32_t coeffIdx = 0U; coeffIdx < (uint32_t) DSPLIB_BIQUAD_COEFF_NUM; coeffIdx++) {
               outStage[coeffIdx] = rawStage[coeffIdx];
            }
         }

         /* work out where the new ramp starts, before the old target is overwritten */

         for (uint32_t coeffIdx = 0U; coeffIdx < (uint32_t) DSPLIB_BIQUAD_COEFF_NUM; coeffIdx++) {
            bufIdx = ((rowIdx + coeffIdx) * statePitch) + setIdx;

            if (immediate == 1U) {
               newStart[coeffIdx] = parStage[coeffIdx];
            }
            else {

               /* a new ramp starts from the coefficients in use, which can be mid-ramp */

               newStart[coeffIdx] =
                   (DSPLIB_F32) DSPLIB_cascadeBiquadCoeffSmoothing_paramAt(pStart[bufIdx], pTarget[bufIdx], progress);
            }
         }

         /* store the start, the target parameters and the target in the output format. an immediate load also
            writes the output now */

         for (uint32_t coeffIdx = 0U; coeffIdx < (uint32_t) DSPLIB_BIQUAD_COEFF_NUM; coeffIdx++) {
            bufIdx             = ((rowIdx + coeffIdx) * statePitch) + setIdx;
            pStart[bufIdx]     = newStart[coeffIdx];
            pTarget[bufIdx]    = parStage[coeffIdx];
            pTargetOut[bufIdx] = outStage[coeffIdx];

            if (immediate == 1U) {
               pOutLocal[((rowIdx + coeffIdx) * outPitch) + setIdx] = outStage[coeffIdx];
            }
         }
      }
   }

   /* a new ramp starts at progress 1 and exec counts it down to 0. an immediate load has no ramp */

   pKerPrivArgs->progress     = (immediate == 1U) ? 0.0 : 1.0;
   pKerPrivArgs->updateActive = (immediate == 1U) ? 0U : 1U;
   pKerPrivArgs->coeffsLoaded = 1U;

   return DSPLIB_SUCCESS;
}

uint32_t DSPLIB_cascadeBiquadCoeffSmoothing_isRamping(DSPLIB_kernelHandle handle)
{
   const DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *pKerPrivArgs =
       (const DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *) handle;

   return ((pKerPrivArgs->coeffsLoaded == 1U) && (pKerPrivArgs->updateActive == 1U)) ? 1U : 0U;
}

DSPLIB_STATUS DSPLIB_cascadeBiquadCoeffSmoothing_exec_checkParams(DSPLIB_kernelHandle handle,
                                                                  const void *restrict pState,
                                                                  const void *restrict pOut)
{
   DSPLIB_STATUS status;

   if ((handle == NULL) || (pState == NULL) || (pOut == NULL)) {
      status = DSPLIB_ERR_NULL_POINTER;
   }
   else {
      status = DSPLIB_SUCCESS;
   }

   return status;
}

DSPLIB_STATUS
DSPLIB_cascadeBiquadCoeffSmoothing_exec(DSPLIB_kernelHandle handle, void *restrict pState, void *restrict pOut)
{
   DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *pKerPrivArgs = (DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *) handle;

   pKerPrivArgs->execute(handle, (DSPLIB_F32 *) pState, (DSPLIB_F32 *) pOut);

   return DSPLIB_SUCCESS;
}
