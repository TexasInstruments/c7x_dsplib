// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "DSPLIB_cascadeBiquadHighPrecision_priv.h"

DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(uint32_t              dataType,
                                                                   uint32_t              numStages,
                                                                   uint32_t              numChannels,
                                                                   uint32_t              enableNChCoeffs,
                                                                   uint32_t              enableSmoothing,
                                                                   DSPLIB_bufParams2D_t *pBufParamsFilterCoeff)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;
   uint32_t      numCoeffSets;
   uint64_t      eleCount = (uint64_t) DSPLIB_max_simd<DSPLIB_FLOAT32>::value;
   uint64_t      dimX;
   uint64_t      dimY;
   uint64_t      numSections;
   uint64_t      pitchElems;
   uint64_t      strideBytes;

   if (pBufParamsFilterCoeff == NULL) {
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
   else if ((enableSmoothing != 0U) && (enableSmoothing != 1U)) {
      status = DSPLIB_ERR_INVALID_VALUE;
   }
   else {

      /* the high precision rows, then with smoothing the state of the smoothing instance, whose rows have the same
         length and pitch (DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc pads them the same way) */

      numSections =
          (enableSmoothing == 1U) ? (1U + (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_STATE_SECTIONS) : 1U;
      numCoeffSets = (enableNChCoeffs == 1U) ? numChannels : 1U;
      dimX         = (uint64_t) numCoeffSets;
      dimY         = numSections * (uint64_t) numStages * (uint64_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS;

      /* a row holds one coefficient of every channel, padded to whole vectors of channels so that every row
         starts vector aligned within the buffer */

      pitchElems  = (enableNChCoeffs == 1U) ? (((dimX + eleCount) - 1U) / eleCount) * eleCount : dimX;
      strideBytes = pitchElems * (uint64_t) DSPLIB_sizeof(dataType);


      /* stride_y is a signed 32-bit value and the kernel indexes the buffer with 32-bit element offsets */

      if ((strideBytes > (uint64_t) INT32_MAX) || ((dimY * pitchElems) > (uint64_t) UINT32_MAX)) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else {

         /* sections of numStages * 5 rows: high precision, then the start parameters, target parameters and target
            high precision coefficients of the smoothing instance */

         pBufParamsFilterCoeff->data_type = dataType;
         pBufParamsFilterCoeff->dim_x     = (uint32_t) dimX;
         pBufParamsFilterCoeff->dim_y     = (uint32_t) dimY;
         pBufParamsFilterCoeff->stride_y  = (int32_t) strideBytes;
      }
   }

   return status;
}

DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(uint32_t numStages,
                                                              uint32_t numChannels,
                                                              uint32_t enableNChCoeffs,
                                                              const void *restrict pRawCoeff,
                                                              void *restrict pRawCoeffReordered)
{
   DSPLIB_STATUS     status = DSPLIB_SUCCESS;
   const DSPLIB_F32 *pInLocal;
   DSPLIB_F32       *pOutLocal;
   uint32_t          numCoeffSets;
   uint32_t          numRows;

   if ((pRawCoeff == NULL) || (pRawCoeffReordered == NULL)) {
      status = DSPLIB_ERR_NULL_POINTER;
   }
   else if ((numStages == 0U) || (numChannels == 0U)) {
      status = DSPLIB_ERR_INVALID_VALUE;
   }
   else if ((enableNChCoeffs != 0U) && (enableNChCoeffs != 1U)) {
      status = DSPLIB_ERR_INVALID_VALUE;
   }
   else if (((uint64_t) numStages * (uint64_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS *
             (uint64_t) ((enableNChCoeffs == 1U) ? numChannels : 1U)) > (uint64_t) UINT32_MAX) {
      status = DSPLIB_ERR_INVALID_DIMENSION;
   }
   else {
      pInLocal     = (const DSPLIB_F32 *) pRawCoeff;
      pOutLocal    = (DSPLIB_F32 *) pRawCoeffReordered;
      numCoeffSets = (enableNChCoeffs == 1U) ? numChannels : 1U;
      numRows      = numStages * (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS;


      /* row (stage * 5) + coefficient of the output holds that coefficient of every set, so input element
         [set][stage][coefficient] = [set][row] moves to output element [row][set] */

      for (uint32_t setIdx = 0U; setIdx < numCoeffSets; setIdx++) {
         for (uint32_t rowIdx = 0U; rowIdx < numRows; rowIdx++) {
            pOutLocal[(rowIdx * numCoeffSets) + setIdx] = pInLocal[(setIdx * numRows) + rowIdx];
         }
      }
   }

   return status;
}

void DSPLIB_cascadeBiquadHighPrecision_splitPasses(uint32_t  numStages,
                                                   uint32_t *pNumQuadPasses,
                                                   uint32_t *pNumStageGroups,
                                                   uint32_t *pStage2Cnt,
                                                   uint32_t *pStage1Cnt)
{
   uint32_t numQuadPasses = numStages / 4U;
   uint32_t restStages;
   uint32_t remStages;

   if (((numStages % 4U) == 1U) && (numQuadPasses > 0U)) {
      numQuadPasses = numQuadPasses - 1U;
   }

   restStages = numStages - (4U * numQuadPasses);
   remStages  = restStages % DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP;

   *pNumQuadPasses  = numQuadPasses;
   *pNumStageGroups = restStages / DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP;
   *pStage2Cnt      = remStages >> 1U;
   *pStage1Cnt      = remStages & 1U;
}

DSPLIB_kernelHandle DSPLIB_cascadeBiquadHighPrecision_smoothHandle(DSPLIB_kernelHandle handle)
{
   return (DSPLIB_kernelHandle) & ((uint8_t *) handle)[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SMOOTH_HANDLE_OFFSET];
}

void DSPLIB_cascadeBiquadHighPrecision_smoothStep(DSPLIB_kernelHandle handle, DSPLIB_F32 *pFilterCoeff)
{
   DSPLIB_cascadeBiquadHighPrecision_PrivArgs *pKerPrivArgs = (DSPLIB_cascadeBiquadHighPrecision_PrivArgs *) handle;

   DSPLIB_kernelHandle smoothHandle = DSPLIB_cascadeBiquadHighPrecision_smoothHandle(handle);

   (void) DSPLIB_cascadeBiquadCoeffSmoothing_exec(smoothHandle, &pFilterCoeff[pKerPrivArgs->smoothStateOffset],
                                                  pFilterCoeff);
   pKerPrivArgs->rampActive = DSPLIB_cascadeBiquadCoeffSmoothing_isRamping(smoothHandle);
}
