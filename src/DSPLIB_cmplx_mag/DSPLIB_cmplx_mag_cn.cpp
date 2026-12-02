// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

/*******************************************************************************
 *
 * INCLUDES
 *
 ******************************************************************************/

#include "DSPLIB_cmplx_mag_priv.h"
#include <limits>
#include <math.h>

/*******************************************************************************
 *
 * EXECUTION FUNCTIONS
 *
 ******************************************************************************/

// Natural C reference, dataType is the native complex input type (cfloat, cdouble)
template <typename dataType>
DSPLIB_STATUS DSPLIB_cmplx_mag_exec_cn(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut)
{
   typedef typename DSPLIB_cmplx_mag_scalarType<dataType>::type scalarType;
   typedef scalarType                                           outType;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Entering function");

   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_cmplx_mag_PrivArgs *pKerPrivArgs = (DSPLIB_cmplx_mag_PrivArgs *) handle;
   const int32_t              blockSize    = pKerPrivArgs->blockSize;

   scalarType *pInLocal  = (scalarType *) pIn1;
   outType    *pOutLocal = (outType *) pOut;

   scalarType re, im;
   outType    out;

   for (int32_t counter = 0; counter < blockSize; counter++) {
      re = *pInLocal++;
      im = *pInLocal++;

      // sum in the data type, sqrt in double
      scalarType q = (re * re) + (im * im);
      out          = (outType) sqrt((double) q);
      *pOutLocal++ = out;
   }

   DSPLIB_DEBUGPRINTFN(0, "Exiting function with return status: %d\n", status);

   return status;
}

/*******************************************************************************
 *
 * TEMPLATE INSTANTIATIONS
 *
 ******************************************************************************/

template DSPLIB_STATUS
DSPLIB_cmplx_mag_exec_cn<cfloat>(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut);
template DSPLIB_STATUS
DSPLIB_cmplx_mag_exec_cn<cdouble>(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut);
