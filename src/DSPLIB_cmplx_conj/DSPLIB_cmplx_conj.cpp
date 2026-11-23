// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

/*******************************************************************************
 *
 * INCLUDES
 *
 ******************************************************************************/

#include "DSPLIB_cmplx_conj_priv.h"

int32_t DSPLIB_cmplx_conj_getHandleSize(DSPLIB_cmplx_conj_InitArgs *pKerInitArgs)
{
   int32_t privBufSize = sizeof(DSPLIB_cmplx_conj_PrivArgs);

   DSPLIB_DEBUGPRINTFN(0, "privBufSize: %d\n", privBufSize);

   return privBufSize;
}

DSPLIB_STATUS
DSPLIB_cmplx_conj_init_checkParams(DSPLIB_kernelHandle               handle,
                                   const DSPLIB_bufParams1D_t       *bufParamsIn,
                                   const DSPLIB_bufParams1D_t       *bufParamsOut,
                                   const DSPLIB_cmplx_conj_InitArgs *pKerInitArgs)
{
   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Entering function");

   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   if ((handle == NULL) || (bufParamsIn == NULL) || (bufParamsOut == NULL) || (pKerInitArgs == NULL)) {
      status = DSPLIB_ERR_NULL_POINTER;
   }

   if (status == DSPLIB_SUCCESS) {
      uint32_t typeIn  = bufParamsIn->data_type;
      uint32_t typeOut = bufParamsOut->data_type;

      bool supported = ((typeIn == DSPLIB_CFLOAT32) && (typeOut == DSPLIB_CFLOAT32)) ||
                       ((typeIn == DSPLIB_CFLOAT64) && (typeOut == DSPLIB_CFLOAT64)) ||
                       ((typeIn == DSPLIB_CINT16) && (typeOut == DSPLIB_CINT16)) ||
                       ((typeIn == DSPLIB_CINT32) && (typeOut == DSPLIB_CINT32));

      if (!supported) {
         status = DSPLIB_ERR_INVALID_TYPE;
      }
   }

   if ((status == DSPLIB_SUCCESS) &&
       ((pKerInitArgs->dataSize == 0U) || (pKerInitArgs->dataSize > (uint32_t) INT32_MAX) ||
        (bufParamsIn->dim_x != pKerInitArgs->dataSize) || (bufParamsOut->dim_x != pKerInitArgs->dataSize))) {
      status = DSPLIB_ERR_INVALID_DIMENSION;
   }

   DSPLIB_DEBUGPRINTFN(0, "Exiting function with return status: %d\n", status);

   return status;
}

DSPLIB_STATUS
DSPLIB_cmplx_conj_exec_checkParams(DSPLIB_kernelHandle handle, const void *restrict pIn1, const void *restrict pOut)
{
   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Entering function");

   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   if ((handle == NULL) || (pIn1 == NULL) || (pOut == NULL)) {
      status = DSPLIB_ERR_NULL_POINTER;
   }
   else if (((DSPLIB_cmplx_conj_PrivArgs *) handle)->blockSize <= 0) {
      // the handle must have been initialized with a non-empty block
      status = DSPLIB_ERR_INVALID_DIMENSION;
   }
   else {
      status = DSPLIB_SUCCESS;
   }

   DSPLIB_DEBUGPRINTFN(0, "Exiting function with return status: %d\n", status);

   return status;
}

DSPLIB_STATUS DSPLIB_cmplx_conj_init(DSPLIB_kernelHandle               handle,
                                     DSPLIB_bufParams1D_t             *bufParamsIn,
                                     DSPLIB_bufParams1D_t             *bufParamsOut,
                                     const DSPLIB_cmplx_conj_InitArgs *pKerInitArgs)
{
   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Entering function");

   DSPLIB_STATUS               status       = DSPLIB_SUCCESS;
   DSPLIB_cmplx_conj_PrivArgs *pKerPrivArgs = (DSPLIB_cmplx_conj_PrivArgs *) handle;

   pKerPrivArgs->blockSize = pKerInitArgs->dataSize;
   pKerPrivArgs->execute   = NULL;

   uint32_t typeIn = bufParamsIn->data_type;

   DSPLIB_DEBUGPRINTFN(0, "blockSize: %d data_type: %d\n", pKerPrivArgs->blockSize, bufParamsIn->data_type);

   if ((pKerInitArgs->dataSize == 0U) || (pKerInitArgs->dataSize > (uint32_t) INT32_MAX)) {
      // The execute path assumes at least one pass and an int32_t sample count
      status = DSPLIB_ERR_INVALID_DIMENSION;
   }
   else if (pKerInitArgs->funcStyle == DSPLIB_FUNCTION_NATC) {
      if (typeIn == DSPLIB_CFLOAT32) {
         pKerPrivArgs->execute = DSPLIB_cmplx_conj_exec_cn<cfloat>;
      }
      else if (typeIn == DSPLIB_CFLOAT64) {
         pKerPrivArgs->execute = DSPLIB_cmplx_conj_exec_cn<cdouble>;
      }
      else if (typeIn == DSPLIB_CINT16) {
         pKerPrivArgs->execute = DSPLIB_cmplx_conj_exec_cn<cshort>;
      }
      else if (typeIn == DSPLIB_CINT32) {
         pKerPrivArgs->execute = DSPLIB_cmplx_conj_exec_cn<cint>;
      }
      else {
         status = DSPLIB_ERR_INVALID_TYPE;
      }
   }
   else {
      if (typeIn == DSPLIB_CFLOAT32) {
         pKerPrivArgs->execute = DSPLIB_cmplx_conj_exec_ci<cfloat>;
         status                = DSPLIB_cmplx_conj_init_ci<cfloat>(handle, bufParamsIn, bufParamsOut, pKerInitArgs);
      }
      else if (typeIn == DSPLIB_CFLOAT64) {
         pKerPrivArgs->execute = DSPLIB_cmplx_conj_exec_ci<cdouble>;
         status                = DSPLIB_cmplx_conj_init_ci<cdouble>(handle, bufParamsIn, bufParamsOut, pKerInitArgs);
      }
      else if (typeIn == DSPLIB_CINT16) {
         pKerPrivArgs->execute = DSPLIB_cmplx_conj_exec_ci<cshort>;
         status                = DSPLIB_cmplx_conj_init_ci<cshort>(handle, bufParamsIn, bufParamsOut, pKerInitArgs);
      }
      else if (typeIn == DSPLIB_CINT32) {
         pKerPrivArgs->execute = DSPLIB_cmplx_conj_exec_ci<cint>;
         status                = DSPLIB_cmplx_conj_init_ci<cint>(handle, bufParamsIn, bufParamsOut, pKerInitArgs);
      }
      else {
         status = DSPLIB_ERR_INVALID_TYPE;
      }
   }

   DSPLIB_DEBUGPRINTFN(0, "Exiting function with return status: %d\n", status);

   return status;
}

DSPLIB_STATUS DSPLIB_cmplx_conj_exec(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut)
{
   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Entering function");

   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_cmplx_conj_PrivArgs *pKerPrivArgs = (DSPLIB_cmplx_conj_PrivArgs *) handle;

   if (pKerPrivArgs->execute == NULL) {
      /* DSPLIB_cmplx_conj_init has failed (or was not called) */
      status = DSPLIB_ERR_FAILURE;
   }
   else {
      status = pKerPrivArgs->execute(handle, pIn1, pOut);
   }

   DSPLIB_DEBUGPRINTFN(0, "Exiting function with return status: %d\n", status);

   return status;
}
