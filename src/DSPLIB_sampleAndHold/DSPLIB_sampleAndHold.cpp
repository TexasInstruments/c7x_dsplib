// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "DSPLIB_bufParams.h"
#include "DSPLIB_sampleAndHold_priv.h"
#include <string.h>

int32_t DSPLIB_sampleAndHold_getHandleSize(DSPLIB_sampleAndHold_InitArgs *pKerInitArgs)
{
   int32_t baseSize    = ((int32_t) sizeof(DSPLIB_sampleAndHold_PrivArgs) + 63) & ~63;
   int32_t privBufSize = baseSize + (int32_t) (pKerInitArgs->numChannels * sizeof(uint64_t));
   return privBufSize;
}

DSPLIB_STATUS DSPLIB_sampleAndHold_init_checkParams(DSPLIB_kernelHandle                  handle,
                                                    const DSPLIB_bufParams2D_t          *bufParamsIn,
                                                    const DSPLIB_bufParams2D_t          *bufParamsTrig,
                                                    const DSPLIB_bufParams2D_t          *bufParamsOut,
                                                    const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_DEBUGPRINTFN(0, "Enter DSPLIB_sampleAndHold_init_checkParams \n");

   if ((handle == NULL) || (bufParamsIn == NULL) || (bufParamsTrig == NULL) || (bufParamsOut == NULL) ||
       (pKerInitArgs == NULL)) {
      status = DSPLIB_ERR_NULL_POINTER;
   }

   if (status == DSPLIB_SUCCESS) {
      if ((bufParamsIn->data_type != DSPLIB_INT8) && (bufParamsIn->data_type != DSPLIB_UINT8) &&
          (bufParamsIn->data_type != DSPLIB_INT16) && (bufParamsIn->data_type != DSPLIB_UINT16) &&
          (bufParamsIn->data_type != DSPLIB_INT32) && (bufParamsIn->data_type != DSPLIB_UINT32) &&
          (bufParamsIn->data_type != DSPLIB_INT64) && (bufParamsIn->data_type != DSPLIB_UINT64) &&
          (bufParamsIn->data_type != DSPLIB_FLOAT32) && (bufParamsIn->data_type != DSPLIB_FLOAT64)) {
         status = DSPLIB_ERR_INVALID_TYPE;
      }
      else if (bufParamsIn->data_type != bufParamsOut->data_type) {
         status = DSPLIB_ERR_INVALID_TYPE;
      }
      else if ((bufParamsIn->data_type != DSPLIB_INT8 ||
                (bufParamsTrig->data_type != DSPLIB_INT8 && bufParamsTrig->data_type != DSPLIB_UINT8)) &&
               (bufParamsIn->data_type != DSPLIB_UINT8 ||
                (bufParamsTrig->data_type != DSPLIB_INT8 && bufParamsTrig->data_type != DSPLIB_UINT8)) &&
               (bufParamsIn->data_type != DSPLIB_INT16 ||
                (bufParamsTrig->data_type != DSPLIB_INT16 && bufParamsTrig->data_type != DSPLIB_UINT16)) &&
               (bufParamsIn->data_type != DSPLIB_UINT16 ||
                (bufParamsTrig->data_type != DSPLIB_INT16 && bufParamsTrig->data_type != DSPLIB_UINT16)) &&
               (bufParamsIn->data_type != DSPLIB_INT32 ||
                (bufParamsTrig->data_type != DSPLIB_INT32 && bufParamsTrig->data_type != DSPLIB_UINT32)) &&
               (bufParamsIn->data_type != DSPLIB_UINT32 ||
                (bufParamsTrig->data_type != DSPLIB_INT32 && bufParamsTrig->data_type != DSPLIB_UINT32)) &&
               (bufParamsIn->data_type != DSPLIB_FLOAT32 ||
                (bufParamsTrig->data_type != DSPLIB_INT32 && bufParamsTrig->data_type != DSPLIB_UINT32)) &&
               (bufParamsIn->data_type != DSPLIB_INT64 ||
                (bufParamsTrig->data_type != DSPLIB_INT64 && bufParamsTrig->data_type != DSPLIB_UINT64)) &&
               (bufParamsIn->data_type != DSPLIB_UINT64 ||
                (bufParamsTrig->data_type != DSPLIB_INT64 && bufParamsTrig->data_type != DSPLIB_UINT64)) &&
               (bufParamsIn->data_type != DSPLIB_FLOAT64 ||
                (bufParamsTrig->data_type != DSPLIB_INT64 && bufParamsTrig->data_type != DSPLIB_UINT64))) {
         status = DSPLIB_ERR_INVALID_TYPE;
      }
      else if (pKerInitArgs->isInterleave > 1U) {
         status = DSPLIB_ERR_INVALID_VALUE;
      }
      else {
         /* Nothing to do here */
      }
   }

   if (status == DSPLIB_SUCCESS) {
      /* channels run along dim_x when interleaved and along dim_y otherwise */
      uint32_t numChannels   = (pKerInitArgs->isInterleave == 1U) ? bufParamsIn->dim_x : bufParamsIn->dim_y;
      uint32_t blockSize     = (pKerInitArgs->isInterleave == 1U) ? bufParamsIn->dim_y : bufParamsIn->dim_x;
      uint32_t trigChannels  = (pKerInitArgs->isInterleave == 1U) ? bufParamsTrig->dim_x : bufParamsTrig->dim_y;
      uint32_t trigBlockSize = (pKerInitArgs->isInterleave == 1U) ? bufParamsTrig->dim_y : bufParamsTrig->dim_x;

      if ((numChannels == 0U) || (blockSize == 0U) || (numChannels != pKerInitArgs->numChannels)) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else if ((bufParamsIn->dim_x != bufParamsOut->dim_x) || (bufParamsIn->dim_y != bufParamsOut->dim_y)) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else if (((trigChannels != 1U) && (trigChannels != numChannels)) ||
               ((trigBlockSize != 1U) && (trigBlockSize != blockSize))) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else if (((uint32_t) bufParamsIn->stride_y < bufParamsIn->dim_x * DSPLIB_sizeof(bufParamsIn->data_type)) ||
               ((uint32_t) bufParamsOut->stride_y < bufParamsOut->dim_x * DSPLIB_sizeof(bufParamsOut->data_type))) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      /* a single-row trigger never steps by its stride */
      else if ((bufParamsTrig->dim_y > 1U) &&
               ((uint32_t) bufParamsTrig->stride_y < bufParamsTrig->dim_x * DSPLIB_sizeof(bufParamsTrig->data_type))) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else {
         /* Nothing to do here */
      }
   }

   return status;
}

DSPLIB_STATUS DSPLIB_sampleAndHold_exec_checkParams(DSPLIB_kernelHandle handle,
                                                    const void *restrict pIn,
                                                    const void *restrict pTrig,
                                                    const void *restrict pOut,
                                                    const void *restrict pScratch)
{
   DSPLIB_STATUS status;

   DSPLIB_DEBUGPRINTFN(0, "Enter DSPLIB_sampleAndHold_exec_checkParams \n");

   if ((handle == NULL) || (pIn == NULL) || (pTrig == NULL) || (pOut == NULL)) {
      status = DSPLIB_ERR_NULL_POINTER;
   }
   else if ((((const DSPLIB_sampleAndHold_PrivArgs *) handle)->isTransposed == 1U) && (pScratch == NULL)) {
      status = DSPLIB_ERR_NULL_POINTER;
   }
   else {
      status = DSPLIB_SUCCESS;
   }

   return status;
}

template <typename dataType, typename trigType>
static inline pFxnDSPLIB_sampleAndHold_exec
DSPLIB_sampleAndHold_transposedExec_ci(const DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs)
{
   pFxnDSPLIB_sampleAndHold_exec execute;

   if (pKerPrivArgs->trigChannels == 1U) {
      execute = DSPLIB_sampleAndHold_transposedTrig_exec_ci<dataType, trigType>;
   }
   else {
      execute = DSPLIB_sampleAndHold_transposedNchTrig_exec_ci<dataType, trigType>;
   }

   return execute;
}

/* the 64-bit types take the transposed path only with a shared trigger, see DSPLIB_sampleAndHold_init */
template <>
inline pFxnDSPLIB_sampleAndHold_exec
DSPLIB_sampleAndHold_transposedExec_ci<int64_t, int64_t>(const DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs)
{
   return DSPLIB_sampleAndHold_transposedTrig_exec_ci<int64_t, int64_t>;
}

template <>
inline pFxnDSPLIB_sampleAndHold_exec
DSPLIB_sampleAndHold_transposedExec_ci<uint64_t, int64_t>(const DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs)
{
   return DSPLIB_sampleAndHold_transposedTrig_exec_ci<uint64_t, int64_t>;
}

template <>
inline pFxnDSPLIB_sampleAndHold_exec
DSPLIB_sampleAndHold_transposedExec_ci<double, int64_t>(const DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs)
{
   return DSPLIB_sampleAndHold_transposedTrig_exec_ci<double, int64_t>;
}

template <typename dataType, typename trigType>
pFxnDSPLIB_sampleAndHold_exec DSPLIB_sampleAndHold_selectExec_ci(const DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs)
{
   pFxnDSPLIB_sampleAndHold_exec execute;

   if (pKerPrivArgs->isInterleave == 1U) {
      execute = DSPLIB_sampleAndHold_interleavedTrig_exec_ci<dataType, trigType>;
   }
   else if (pKerPrivArgs->isTransposed == 1U) {
      execute = DSPLIB_sampleAndHold_transposedExec_ci<dataType, trigType>(pKerPrivArgs);
   }
   else if (pKerPrivArgs->trigBlockSize == 1U) {
      if (pKerPrivArgs->trigChannels == 1U) {
         execute = DSPLIB_sampleAndHold_blockTrig_exec_ci<dataType, trigType>;
      }
      else {
         execute = DSPLIB_sampleAndHold_blockNchTrig_exec_ci<dataType, trigType>;
      }
   }
   else {
      execute = DSPLIB_sampleAndHold_sampleTrig_exec_ci<dataType, trigType>;
   }

   return execute;
}

DSPLIB_STATUS DSPLIB_sampleAndHold_init(DSPLIB_kernelHandle                  handle,
                                        DSPLIB_bufParams2D_t                *bufParamsIn,
                                        DSPLIB_bufParams2D_t                *bufParamsTrig,
                                        DSPLIB_bufParams2D_t                *bufParamsOut,
                                        const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs)
{
   DSPLIB_STATUS                  status       = DSPLIB_SUCCESS;
   DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs = (DSPLIB_sampleAndHold_PrivArgs *) handle;
   uint8_t                        isInterleave = pKerInitArgs->isInterleave;

   DSPLIB_DEBUGPRINTFN(0, "Enter DSPLIB_sampleAndHold_init \n");

   pKerPrivArgs->isInterleave  = isInterleave;
   pKerPrivArgs->numChannels   = (isInterleave == 1U) ? bufParamsIn->dim_x : bufParamsIn->dim_y;
   pKerPrivArgs->blockSize     = (isInterleave == 1U) ? bufParamsIn->dim_y : bufParamsIn->dim_x;
   pKerPrivArgs->trigChannels  = (isInterleave == 1U) ? bufParamsTrig->dim_x : bufParamsTrig->dim_y;
   pKerPrivArgs->trigBlockSize = (isInterleave == 1U) ? bufParamsTrig->dim_y : bufParamsTrig->dim_x;
   pKerPrivArgs->dataSize      = (uint32_t) DSPLIB_sizeof(bufParamsIn->data_type);
   pKerPrivArgs->dataType      = bufParamsIn->data_type;
   pKerPrivArgs->strideIn      = bufParamsIn->stride_y / DSPLIB_sizeof(bufParamsIn->data_type);
   pKerPrivArgs->strideTrig    = bufParamsTrig->stride_y / DSPLIB_sizeof(bufParamsTrig->data_type);
   pKerPrivArgs->strideOut     = bufParamsOut->stride_y / DSPLIB_sizeof(bufParamsOut->data_type);
   pKerPrivArgs->nVecs         = 0;
   pKerPrivArgs->trigChStep    = (pKerPrivArgs->trigChannels == 1U) ? 0 : pKerPrivArgs->strideTrig;
   pKerPrivArgs->isTransposed  = 0U;

   int32_t baseSize         = ((int32_t) sizeof(DSPLIB_sampleAndHold_PrivArgs) + 63) & ~63;
   pKerPrivArgs->heldValues = (uint64_t *) ((uint8_t *) handle + baseSize);
   memset(pKerPrivArgs->heldValues, 0, pKerPrivArgs->numChannels * sizeof(uint64_t));

   /* the trigger is only compared with zero: a signed and an unsigned trigger of the data width share one variant */
   if (pKerInitArgs->funcStyle == DSPLIB_FUNCTION_NATC) {
      if (bufParamsIn->data_type == DSPLIB_INT8) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_exec_cn<int8_t, int8_t>;
      }
      else if (bufParamsIn->data_type == DSPLIB_UINT8) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_exec_cn<uint8_t, int8_t>;
      }
      else if (bufParamsIn->data_type == DSPLIB_INT16) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_exec_cn<int16_t, int16_t>;
      }
      else if (bufParamsIn->data_type == DSPLIB_UINT16) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_exec_cn<uint16_t, int16_t>;
      }
      else if (bufParamsIn->data_type == DSPLIB_INT32) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_exec_cn<int32_t, int32_t>;
      }
      else if (bufParamsIn->data_type == DSPLIB_UINT32) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_exec_cn<uint32_t, int32_t>;
      }
      else if (bufParamsIn->data_type == DSPLIB_INT64) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_exec_cn<int64_t, int64_t>;
      }
      else if (bufParamsIn->data_type == DSPLIB_UINT64) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_exec_cn<uint64_t, int64_t>;
      }
      else if (bufParamsIn->data_type == DSPLIB_FLOAT32) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_exec_cn<float, int32_t>;
      }
      else if (bufParamsIn->data_type == DSPLIB_FLOAT64) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_exec_cn<double, int64_t>;
      }
      else {
         status = DSPLIB_ERR_INVALID_TYPE;
      }
   }
   else {
      /* one packed interleaved channel has the layout of one non-interleaved row, whose path fills every lane */
      if ((isInterleave == 1U) && (pKerPrivArgs->numChannels == 1U) && (pKerPrivArgs->strideIn == 1) &&
          (pKerPrivArgs->strideOut == 1) && ((pKerPrivArgs->trigBlockSize == 1U) || (pKerPrivArgs->strideTrig == 1))) {
         isInterleave               = 0U;
         pKerPrivArgs->isInterleave = isInterleave;
      }

      /* a per-sample trigger over several channels runs on the interleaved loop through the scratch buffer, with
       * DSPLIB_matTrans transposing the rows. Its 8-bit and 16-bit transposes read 32-bit granules: the widths of
       * both transposes (samples and channels) must be multiples of the granule and the row strides 4-byte aligned */
      uint32_t granuleEleCount = (pKerPrivArgs->dataSize < 4U) ? (4U / pKerPrivArgs->dataSize) : 1U;
      bool     isStrideAligned = ((bufParamsIn->stride_y % 4) == 0) &&
                             ((pKerPrivArgs->trigChannels == 1U) || ((bufParamsTrig->stride_y % 4) == 0));
      bool isGranuleMultiple =
          ((pKerPrivArgs->blockSize % granuleEleCount) == 0U) && ((pKerPrivArgs->numChannels % granuleEleCount) == 0U);

      /* with fewer channels the row loop is faster */
      bool     isTrigShared = (pKerPrivArgs->trigChannels == 1U);
      uint32_t transposeMinChannels;
      if (pKerPrivArgs->dataSize == 1U) {
         transposeMinChannels = isTrigShared ? DSPLIB_SAMPLEANDHOLD_TRANSPOSE_MIN_CHANNELS_8BIT
                                             : DSPLIB_SAMPLEANDHOLD_TRANSPOSE_NCH_MIN_CHANNELS_8BIT;
      }
      else if (pKerPrivArgs->dataSize == 2U) {
         transposeMinChannels = isTrigShared ? DSPLIB_SAMPLEANDHOLD_TRANSPOSE_MIN_CHANNELS_16BIT
                                             : DSPLIB_SAMPLEANDHOLD_TRANSPOSE_NCH_MIN_CHANNELS_16BIT;
      }
      else if (pKerPrivArgs->dataSize == 4U) {
         transposeMinChannels = isTrigShared ? DSPLIB_SAMPLEANDHOLD_TRANSPOSE_MIN_CHANNELS_32BIT
                                             : DSPLIB_SAMPLEANDHOLD_TRANSPOSE_NCH_MIN_CHANNELS_32BIT;
      }
      else {
         transposeMinChannels = DSPLIB_SAMPLEANDHOLD_TRANSPOSE_MIN_CHANNELS_64BIT;
      }
      bool isMinChannels =
          (pKerPrivArgs->numChannels >= transposeMinChannels) && ((pKerPrivArgs->dataSize < 8U) || isTrigShared);
      if ((isInterleave == 0U) && (pKerPrivArgs->trigBlockSize != 1U) && (pKerPrivArgs->numChannels > 1U) &&
          isStrideAligned && isGranuleMultiple && isMinChannels) {
         pKerPrivArgs->isTransposed = 1U;
      }

      /* gather control of the per-sample scan carry: every byte of the last data lane */
      if ((isInterleave == 0U) && (pKerPrivArgs->trigBlockSize != 1U)) {
         uint32_t dataBytes = pKerPrivArgs->dataSize;
         for (uint32_t i = 0U; i < (uint32_t) DSPLIB_BYTE_WIDTH; i++) {
            pKerPrivArgs->maskLast[i] = (uint8_t) (((uint32_t) DSPLIB_BYTE_WIDTH - dataBytes) + (i & (dataBytes - 1U)));
         }
      }

      if (bufParamsIn->data_type == DSPLIB_INT8) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_selectExec_ci<int8_t, int8_t>(pKerPrivArgs);
         status = DSPLIB_sampleAndHold_init_ci<int8_t, int8_t>(handle, bufParamsIn, bufParamsTrig, bufParamsOut,
                                                               pKerInitArgs);
      }
      else if (bufParamsIn->data_type == DSPLIB_UINT8) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_selectExec_ci<uint8_t, int8_t>(pKerPrivArgs);
         status = DSPLIB_sampleAndHold_init_ci<uint8_t, int8_t>(handle, bufParamsIn, bufParamsTrig, bufParamsOut,
                                                                pKerInitArgs);
      }
      else if (bufParamsIn->data_type == DSPLIB_INT16) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_selectExec_ci<int16_t, int16_t>(pKerPrivArgs);
         status = DSPLIB_sampleAndHold_init_ci<int16_t, int16_t>(handle, bufParamsIn, bufParamsTrig, bufParamsOut,
                                                                 pKerInitArgs);
      }
      else if (bufParamsIn->data_type == DSPLIB_UINT16) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_selectExec_ci<uint16_t, int16_t>(pKerPrivArgs);
         status = DSPLIB_sampleAndHold_init_ci<uint16_t, int16_t>(handle, bufParamsIn, bufParamsTrig, bufParamsOut,
                                                                  pKerInitArgs);
      }
      else if (bufParamsIn->data_type == DSPLIB_INT32) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_selectExec_ci<int32_t, int32_t>(pKerPrivArgs);
         status = DSPLIB_sampleAndHold_init_ci<int32_t, int32_t>(handle, bufParamsIn, bufParamsTrig, bufParamsOut,
                                                                 pKerInitArgs);
      }
      else if (bufParamsIn->data_type == DSPLIB_UINT32) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_selectExec_ci<uint32_t, int32_t>(pKerPrivArgs);
         status = DSPLIB_sampleAndHold_init_ci<uint32_t, int32_t>(handle, bufParamsIn, bufParamsTrig, bufParamsOut,
                                                                  pKerInitArgs);
      }
      else if (bufParamsIn->data_type == DSPLIB_INT64) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_selectExec_ci<int64_t, int64_t>(pKerPrivArgs);
         status = DSPLIB_sampleAndHold_init_ci<int64_t, int64_t>(handle, bufParamsIn, bufParamsTrig, bufParamsOut,
                                                                 pKerInitArgs);
      }
      else if (bufParamsIn->data_type == DSPLIB_UINT64) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_selectExec_ci<uint64_t, int64_t>(pKerPrivArgs);
         status = DSPLIB_sampleAndHold_init_ci<uint64_t, int64_t>(handle, bufParamsIn, bufParamsTrig, bufParamsOut,
                                                                  pKerInitArgs);
      }
      else if (bufParamsIn->data_type == DSPLIB_FLOAT32) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_selectExec_ci<float, int32_t>(pKerPrivArgs);
         status = DSPLIB_sampleAndHold_init_ci<float, int32_t>(handle, bufParamsIn, bufParamsTrig, bufParamsOut,
                                                               pKerInitArgs);
      }
      else if (bufParamsIn->data_type == DSPLIB_FLOAT64) {
         pKerPrivArgs->execute = DSPLIB_sampleAndHold_selectExec_ci<double, int64_t>(pKerPrivArgs);
         status = DSPLIB_sampleAndHold_init_ci<double, int64_t>(handle, bufParamsIn, bufParamsTrig, bufParamsOut,
                                                                pKerInitArgs);
      }
      else {
         status = DSPLIB_ERR_INVALID_TYPE;
      }
   }

   return status;
}

DSPLIB_STATUS
DSPLIB_sampleAndHold_exec(DSPLIB_kernelHandle handle,
                          void *restrict pIn,
                          void *restrict pTrig,
                          void *restrict pOut,
                          void *restrict pScratch)
{
   DSPLIB_STATUS status;

   DSPLIB_DEBUGPRINTFN(0, "Enter DSPLIB_sampleAndHold_exec \n");

   DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs = (DSPLIB_sampleAndHold_PrivArgs *) handle;

   status = pKerPrivArgs->execute(handle, pIn, pTrig, pOut, pScratch);

   return status;
}
