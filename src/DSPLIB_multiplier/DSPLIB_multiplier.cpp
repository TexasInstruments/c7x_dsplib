// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "DSPLIB_bufParams.h"
#include "DSPLIB_multiplier_priv.h"

/** @brief Number of rows of a buffer: dim_x when column-major, dim_y otherwise */
static uint32_t DSPLIB_multiplier_numRows(const DSPLIB_bufParams2D_t *bufParams, uint8_t isInterleave)
{
   return (isInterleave != 0U) ? bufParams->dim_x : bufParams->dim_y;
}

/** @brief Number of columns of a buffer: dim_y when column-major, dim_x otherwise */
static uint32_t DSPLIB_multiplier_numCols(const DSPLIB_bufParams2D_t *bufParams, uint8_t isInterleave)
{
   return (isInterleave != 0U) ? bufParams->dim_y : bufParams->dim_x;
}

/**
 * @brief Derives the operating mode and the expected shape of the output from the input shapes.
 *
 * @return DSPLIB_SUCCESS if the shapes form a supported combination,
 *         DSPLIB_ERR_INVALID_DIMENSION otherwise.
 */
static DSPLIB_STATUS DSPLIB_multiplier_getMode(const DSPLIB_bufParams2D_t       *bufParamsIn,
                                               const DSPLIB_multiplier_InitArgs *pKerInitArgs,
                                               uint32_t                         *pMode,
                                               uint32_t                         *pOutRows,
                                               uint32_t                         *pOutCols)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   const uint8_t  ilv   = pKerInitArgs->isInterleave;
   const uint32_t rows0 = DSPLIB_multiplier_numRows(&bufParamsIn[0], ilv);
   const uint32_t cols0 = DSPLIB_multiplier_numCols(&bufParamsIn[0], ilv);

   *pMode    = (uint32_t) DSPLIB_MULTIPLIER_MODE_ELEMENTWISE;
   *pOutRows = 1U;
   *pOutCols = cols0;

   if (pKerInitArgs->reduceRows != 0U) {
      for (uint32_t i = 1U; i < pKerInitArgs->numInputs; i++) {
         if (DSPLIB_multiplier_numCols(&bufParamsIn[i], ilv) != cols0) {
            status = DSPLIB_ERR_INVALID_DIMENSION;
            break;
         }
      }
   }
   else {
      bool vectorCase = false;

      if (pKerInitArgs->numInputs == 2U) {
         const uint32_t rows1 = DSPLIB_multiplier_numRows(&bufParamsIn[1], ilv);
         const uint32_t cols1 = DSPLIB_multiplier_numCols(&bufParamsIn[1], ilv);

         if ((rows0 != rows1) || (cols0 != cols1)) {
            /* The first input is a vector that is broadcast over the second input, a matrix. */
            if ((rows0 == 1U) && (cols0 == cols1)) {
               *pMode     = (uint32_t) DSPLIB_MULTIPLIER_MODE_ROW_VECTOR;
               *pOutRows  = rows1;
               *pOutCols  = cols1;
               vectorCase = true;
            }
            else if ((cols0 == 1U) && (rows0 == rows1)) {
               *pMode     = (uint32_t) DSPLIB_MULTIPLIER_MODE_COL_VECTOR;
               *pOutRows  = rows1;
               *pOutCols  = cols1;
               vectorCase = true;
            }
         }
      }

      if (!vectorCase) {
         *pOutRows = rows0;
         for (uint32_t i = 1U; i < pKerInitArgs->numInputs; i++) {
            if ((DSPLIB_multiplier_numRows(&bufParamsIn[i], ilv) != rows0) ||
                (DSPLIB_multiplier_numCols(&bufParamsIn[i], ilv) != cols0)) {
               status = DSPLIB_ERR_INVALID_DIMENSION;
               break;
            }
         }
      }
   }

   return status;
}

/**
 * @brief Picks the execution path of the optimized implementation and works out what does not depend on the data: the
 *        first input that gets a pass of its own and the shape of the elementwise product. The stream templates are
 *        built afterwards by DSPLIB_multiplier_init_ci.
 */
static void DSPLIB_multiplier_selectPath(DSPLIB_multiplier_PrivArgs *pArgs)
{
   const uint32_t numInputs    = pArgs->numInputs;
   const bool     isInterleave = (pArgs->isInterleave != 0U);

   /* Contiguous extent of the output and the number of such runs: along the rows when column-major */
   uint32_t width  = isInterleave ? pArgs->numOutRows : pArgs->numCols;
   uint32_t height = isInterleave ? pArgs->numCols : pArgs->numOutRows;

   if (pArgs->reduceRows != 0U) {
      /* first pass takes two inputs when there are two or more, later passes multiply into the output */
      pArgs->first = (numInputs >= 2U) ? 2U : 1U;
      pArgs->path  = isInterleave ? DSPLIB_MULTIPLIER_PATH_REDUCE_COL_MAJOR : DSPLIB_MULTIPLIER_PATH_REDUCE_ROW_MAJOR;
   }
   else if (pArgs->opMode != (uint32_t) DSPLIB_MULTIPLIER_MODE_ELEMENTWISE) {
      /* A vector that runs along the contiguous axis is read again for every run (outer stride 0). A vector that runs
       * along the other axis has one element per run, and that element is duplicated over the lanes. */
      bool alongContiguous =
          (pArgs->opMode == (uint32_t) DSPLIB_MULTIPLIER_MODE_ROW_VECTOR) ? !isInterleave : isInterleave;
      pArgs->first = 2U;
      pArgs->path  = alongContiguous ? DSPLIB_MULTIPLIER_PATH_ELEMENTWISE : DSPLIB_MULTIPLIER_PATH_BROADCAST;
   }
   else {
      pArgs->path = DSPLIB_MULTIPLIER_PATH_ELEMENTWISE;

      /* Rows that are not padded are back to back in memory, so the block is one long row. That makes full vectors
       * of a short column-major row (3 elements of 8 lanes) and removes the per row restart of the streams. */
      bool flat = (pArgs->strideOut == width);
      for (uint32_t i = 0U; i < numInputs; i++) {
         flat = flat && (pArgs->strideIn[i] == width);
      }
      if (flat) {
         width  = width * height;
         height = 1U;
      }

      /* three or more inputs: the first pass takes three, later ones multiply one more into the output */
      pArgs->first = (numInputs >= 3U) ? 3U : 2U;
   }

   pArgs->width  = width;
   pArgs->height = height;
}

/** @brief Points execute at the exec function of the chosen path, then lets the init of the path build its streams */
template <typename dataType> static DSPLIB_STATUS DSPLIB_multiplier_initOptimized(DSPLIB_kernelHandle handle)
{
   DSPLIB_multiplier_PrivArgs *pArgs = (DSPLIB_multiplier_PrivArgs *) handle;

   DSPLIB_multiplier_selectPath(pArgs);

   switch (pArgs->path) {
   case DSPLIB_MULTIPLIER_PATH_BROADCAST:
      pArgs->execute = DSPLIB_multiplier_broadcast_exec_ci<dataType>;
      break;
   case DSPLIB_MULTIPLIER_PATH_REDUCE_ROW_MAJOR:
      pArgs->execute = DSPLIB_multiplier_reduceRowMajor_exec_ci<dataType>;
      break;
   case DSPLIB_MULTIPLIER_PATH_REDUCE_COL_MAJOR:
      pArgs->execute = DSPLIB_multiplier_reduceColMajor_exec_ci<dataType>;
      break;
   default:
      pArgs->execute = DSPLIB_multiplier_exec_ci<dataType>;
      break;
   }

   return DSPLIB_multiplier_init_ci<dataType>(handle);
}

int32_t DSPLIB_multiplier_getHandleSize(const DSPLIB_multiplier_InitArgs *pKerInitArgs)
{
   int32_t privBufSize = sizeof(DSPLIB_multiplier_PrivArgs);
   privBufSize += 2 * sizeof(uint32_t) * pKerInitArgs->numInputs;
   /* stream templates, plus slack to align the block to 64 bytes */
   privBufSize += 64 + (DSPLIB_MULTIPLIER_MAX_PASSES(pKerInitArgs->numInputs) * DSPLIB_MULTIPLIER_PASS_BYTES);
   return privBufSize;
}

DSPLIB_STATUS
DSPLIB_multiplier_init_checkParams(DSPLIB_kernelHandle               handle,
                                   const DSPLIB_bufParams2D_t       *bufParamsIn,
                                   const DSPLIB_bufParams2D_t       *bufParamsOut,
                                   const DSPLIB_multiplier_InitArgs *pKerInitArgs)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_multiplier_init_checkParams");

   if ((handle == NULL) || (bufParamsIn == NULL) || (bufParamsOut == NULL) || (pKerInitArgs == NULL)) {
      status = DSPLIB_ERR_NULL_POINTER;
   }

   if (status == DSPLIB_SUCCESS) {
      /* a product of matrices needs at least two inputs, only the reduction over rows accepts a single input */
      uint32_t minInputs = (pKerInitArgs->reduceRows != 0U) ? 1U : 2U;
      if (pKerInitArgs->numInputs < minInputs) {
         status = DSPLIB_ERR_INVALID_VALUE;
      }
   }

   if (status == DSPLIB_SUCCESS) {
      for (uint32_t i = 0U; i < pKerInitArgs->numInputs; i++) {
         if ((bufParamsIn[i].data_type != DSPLIB_FLOAT32) && (bufParamsIn[i].data_type != DSPLIB_FLOAT64)) {
            status = DSPLIB_ERR_INVALID_TYPE;
            break;
         }
         if (bufParamsIn[i].data_type != bufParamsOut->data_type) {
            status = DSPLIB_ERR_INVALID_TYPE;
            break;
         }
         if ((DSPLIB_multiplier_numRows(&bufParamsIn[i], pKerInitArgs->isInterleave) < 1U) ||
             (DSPLIB_multiplier_numCols(&bufParamsIn[i], pKerInitArgs->isInterleave) < 1U)) {
            status = DSPLIB_ERR_INVALID_DIMENSION;
            break;
         }
      }
   }

   if (status == DSPLIB_SUCCESS) {
      uint32_t mode;
      uint32_t outRows;
      uint32_t outCols;

      status = DSPLIB_multiplier_getMode(bufParamsIn, pKerInitArgs, &mode, &outRows, &outCols);
      if ((status == DSPLIB_SUCCESS) &&
          ((DSPLIB_multiplier_numRows(bufParamsOut, pKerInitArgs->isInterleave) != outRows) ||
           (DSPLIB_multiplier_numCols(bufParamsOut, pKerInitArgs->isInterleave) != outCols))) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
   }

   return status;
}

DSPLIB_STATUS
DSPLIB_multiplier_exec_checkParams(DSPLIB_kernelHandle handle, const void **restrict pIn, const void *restrict pOut)
{
   DSPLIB_STATUS               status       = DSPLIB_SUCCESS;
   DSPLIB_multiplier_PrivArgs *pKerPrivArgs = (DSPLIB_multiplier_PrivArgs *) handle;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_multiplier_exec_checkParams");

   if ((handle == NULL) || (pIn == NULL) || (pOut == NULL)) {
      status = DSPLIB_ERR_NULL_POINTER;
   }
   else {
      for (uint32_t i = 0U; i < pKerPrivArgs->numInputs; i++) {
         if (pIn[i] == NULL) {
            status = DSPLIB_ERR_NULL_POINTER;
            break;
         }
      }
   }

   return status;
}

DSPLIB_STATUS DSPLIB_multiplier_init(DSPLIB_kernelHandle               handle,
                                     const DSPLIB_bufParams2D_t       *bufParamsIn,
                                     const DSPLIB_bufParams2D_t       *bufParamsOut,
                                     const DSPLIB_multiplier_InitArgs *pKerInitArgs)
{
   DSPLIB_STATUS               status       = DSPLIB_SUCCESS;
   DSPLIB_multiplier_PrivArgs *pKerPrivArgs = (DSPLIB_multiplier_PrivArgs *) handle;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_multiplier_init");

   pKerPrivArgs->numInputs    = pKerInitArgs->numInputs;
   pKerPrivArgs->reduceRows   = (pKerInitArgs->reduceRows != 0U) ? 1U : 0U;
   pKerPrivArgs->isInterleave = (pKerInitArgs->isInterleave != 0U) ? 1U : 0U;

   /* Per-input arrays live right after the private structure, see getHandleSize */
   uint8_t *ptr            = (uint8_t *) (pKerPrivArgs + 1);
   pKerPrivArgs->numInRows = (uint32_t *) ptr;
   ptr += pKerInitArgs->numInputs * sizeof(uint32_t);
   pKerPrivArgs->strideIn = (uint32_t *) ptr;
   ptr += pKerInitArgs->numInputs * sizeof(uint32_t);
   pKerPrivArgs->pBlock = (uint8_t *) (((uintptr_t) ptr + 63U) & ~((uintptr_t) 63U));

   for (uint32_t i = 0U; i < pKerInitArgs->numInputs; i++) {
      pKerPrivArgs->numInRows[i] = DSPLIB_multiplier_numRows(&bufParamsIn[i], pKerInitArgs->isInterleave);
      pKerPrivArgs->strideIn[i]  = bufParamsIn[i].stride_y / DSPLIB_sizeof(bufParamsIn[i].data_type);
   }

   pKerPrivArgs->elemBytes  = DSPLIB_sizeof(bufParamsOut->data_type);
   pKerPrivArgs->numCols    = DSPLIB_multiplier_numCols(bufParamsOut, pKerInitArgs->isInterleave);
   pKerPrivArgs->numOutRows = DSPLIB_multiplier_numRows(bufParamsOut, pKerInitArgs->isInterleave);
   pKerPrivArgs->strideOut  = bufParamsOut->stride_y / DSPLIB_sizeof(bufParamsOut->data_type);

   uint32_t outRows;
   uint32_t outCols;
   status = DSPLIB_multiplier_getMode(bufParamsIn, pKerInitArgs, &pKerPrivArgs->opMode, &outRows, &outCols);

   if (status == DSPLIB_SUCCESS) {
      if (pKerInitArgs->funcStyle == DSPLIB_FUNCTION_NATC) {
         if (bufParamsIn[0].data_type == DSPLIB_FLOAT32) {
            pKerPrivArgs->execute = DSPLIB_multiplier_exec_cn<float>;
         }
         else if (bufParamsIn[0].data_type == DSPLIB_FLOAT64) {
            pKerPrivArgs->execute = DSPLIB_multiplier_exec_cn<double>;
         }
         else {
            status = DSPLIB_ERR_INVALID_TYPE;
         }
      }
      else {
         if (bufParamsIn[0].data_type == DSPLIB_FLOAT32) {
            status = DSPLIB_multiplier_initOptimized<float>(handle);
         }
         else if (bufParamsIn[0].data_type == DSPLIB_FLOAT64) {
            status = DSPLIB_multiplier_initOptimized<double>(handle);
         }
         else {
            status = DSPLIB_ERR_INVALID_TYPE;
         }
      }
   }

   return status;
}

DSPLIB_STATUS
DSPLIB_multiplier_exec(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut)
{
   DSPLIB_STATUS status;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_multiplier_exec");

   DSPLIB_multiplier_PrivArgs *pKerPrivArgs = (DSPLIB_multiplier_PrivArgs *) handle;

   status = pKerPrivArgs->execute(handle, pIn, pOut);

   return status;
}
