// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "DSPLIB_multiplier_priv.h"
#include <cstdint>

template <typename dataType>
DSPLIB_STATUS DSPLIB_multiplier_exec_cn(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut)
{
   DSPLIB_STATUS               status       = DSPLIB_SUCCESS;
   DSPLIB_multiplier_PrivArgs *pKerPrivArgs = (DSPLIB_multiplier_PrivArgs *) handle;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_multiplier_exec_cn");

   dataType *restrict pOutLocal = (dataType *) pOut;

   uint32_t numInputs  = pKerPrivArgs->numInputs;
   uint32_t numCols    = pKerPrivArgs->numCols;
   uint32_t numOutRows = pKerPrivArgs->numOutRows;

   /* Element (row r, column c) is at r * rowStep + c * colStep. Row-major: rowStep = stride,
    * colStep = 1. Column-major: rowStep = 1, colStep = stride. */
   bool     isInterleave = (pKerPrivArgs->isInterleave != 0U);
   uint32_t rowStepOut   = isInterleave ? 1U : pKerPrivArgs->strideOut;
   uint32_t colStepOut   = isInterleave ? pKerPrivArgs->strideOut : 1U;

   if (pKerPrivArgs->reduceRows != 0U) {
      /* Reduction: product over every row of every input into the single output row */
      for (uint32_t n = 0; n < numCols; n++) {
         pOutLocal[n * colStepOut] = (dataType) 1;
      }

      for (uint32_t i = 0; i < numInputs; i++) {
         dataType *restrict pInLocal = (dataType *) pIn[i];
         uint32_t rowStepIn          = isInterleave ? 1U : pKerPrivArgs->strideIn[i];
         uint32_t colStepIn          = isInterleave ? pKerPrivArgs->strideIn[i] : 1U;
         for (uint32_t c = 0; c < pKerPrivArgs->numInRows[i]; c++) {
            for (uint32_t n = 0; n < numCols; n++) {
               pOutLocal[n * colStepOut] *= pInLocal[c * rowStepIn + n * colStepIn];
            }
         }
      }
   }
   else if (pKerPrivArgs->opMode != (uint32_t) DSPLIB_MULTIPLIER_MODE_ELEMENTWISE) {
      /* Vector * matrix: the first input is a row vector (one element per column) or a column vector (one element
       * per row), and is broadcast over the second input. The vector element is at r * vecRowStep + n * vecColStep,
       * where the step along the broadcast axis is 0. */
      dataType *restrict pVec = (dataType *) pIn[0];
      dataType *restrict pMat = (dataType *) pIn[1];
      bool     rowVector      = (pKerPrivArgs->opMode == (uint32_t) DSPLIB_MULTIPLIER_MODE_ROW_VECTOR);
      uint32_t rowStepVec     = isInterleave ? 1U : pKerPrivArgs->strideIn[0];
      uint32_t colStepVec     = isInterleave ? pKerPrivArgs->strideIn[0] : 1U;
      uint32_t rowStepMat     = isInterleave ? 1U : pKerPrivArgs->strideIn[1];
      uint32_t colStepMat     = isInterleave ? pKerPrivArgs->strideIn[1] : 1U;

      for (uint32_t c = 0; c < numOutRows; c++) {
         for (uint32_t n = 0; n < numCols; n++) {
            dataType v                                 = rowVector ? pVec[n * colStepVec] : pVec[c * rowStepVec];
            pOutLocal[c * rowStepOut + n * colStepOut] = v * pMat[c * rowStepMat + n * colStepMat];
         }
      }
   }
   else {
      /* Elementwise product across all inputs */
      for (uint32_t c = 0; c < numOutRows; c++) {
         dataType *restrict pIn0 = (dataType *) pIn[0];
         uint32_t rowStepIn0     = isInterleave ? 1U : pKerPrivArgs->strideIn[0];
         uint32_t colStepIn0     = isInterleave ? pKerPrivArgs->strideIn[0] : 1U;
         for (uint32_t n = 0; n < numCols; n++) {
            pOutLocal[c * rowStepOut + n * colStepOut] = pIn0[c * rowStepIn0 + n * colStepIn0];
         }

         for (uint32_t i = 1; i < numInputs; i++) {
            dataType *restrict pInLocal = (dataType *) pIn[i];
            uint32_t rowStepIn          = isInterleave ? 1U : pKerPrivArgs->strideIn[i];
            uint32_t colStepIn          = isInterleave ? pKerPrivArgs->strideIn[i] : 1U;
            for (uint32_t n = 0; n < numCols; n++) {
               pOutLocal[c * rowStepOut + n * colStepOut] *= pInLocal[c * rowStepIn + n * colStepIn];
            }
         }
      }
   }

   return status;
}

// explicit instantiation for the different data type versions
template DSPLIB_STATUS
DSPLIB_multiplier_exec_cn<float>(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);

template DSPLIB_STATUS
DSPLIB_multiplier_exec_cn<double>(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);
