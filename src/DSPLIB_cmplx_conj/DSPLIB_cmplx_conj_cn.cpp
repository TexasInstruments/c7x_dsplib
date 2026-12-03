// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

/*******************************************************************************
 *
 * INCLUDES
 *
 ******************************************************************************/

#include "DSPLIB_cmplx_conj_priv.h"
#include <limits>

/*******************************************************************************
 *
 * EXECUTION FUNCTIONS
 *
 ******************************************************************************/

// Natural C reference, dataType is the native complex type (cfloat, cdouble, cshort, cint).
// Complex types have no member access: each element is read as two scalars (re, im)
template <typename dataType>
DSPLIB_STATUS DSPLIB_cmplx_conj_exec_cn(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut)
{
   typedef typename DSPLIB_cmplx_conj_scalarType<dataType>::type scalarType;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Entering function");

   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_cmplx_conj_PrivArgs *pKerPrivArgs = (DSPLIB_cmplx_conj_PrivArgs *) handle;
   uint32_t                    blockSize    = pKerPrivArgs->blockSize;

   scalarType *pInLocal  = (scalarType *) pIn1;
   scalarType *pOutLocal = (scalarType *) pOut;

   for (uint32_t counter = 0; counter < blockSize; counter++) {
      scalarType re = *pInLocal++;
      scalarType im = *pInLocal++;

      if (std::numeric_limits<scalarType>::is_integer && (im == std::numeric_limits<scalarType>::min())) {
         // integer: the negation of the most negative value saturates
         im = std::numeric_limits<scalarType>::max();
      }
      else if (std::numeric_limits<scalarType>::is_integer) {
         im = (scalarType) (-im);
      }
      else {
         // float: flip the sign bit only (0.0 gives -0.0, NaN keeps its payload)
         im = -im;
      }

      *pOutLocal++ = re;
      *pOutLocal++ = im;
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
DSPLIB_cmplx_conj_exec_cn<cfloat>(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut);
template DSPLIB_STATUS
DSPLIB_cmplx_conj_exec_cn<cdouble>(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut);
template DSPLIB_STATUS
DSPLIB_cmplx_conj_exec_cn<cshort>(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut);
template DSPLIB_STATUS
DSPLIB_cmplx_conj_exec_cn<cint>(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut);
