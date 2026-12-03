// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "dsplib.h"
#include <stdint.h>

/******************************************************************************/
/*                                                                            */
/* main                                                                       */
/*                                                                            */
/******************************************************************************/

int main(void)
{

   // Setup input and output buffers for a single-precision complex datatype.
   // Each complex sample is stored interleaved as (re, im), so a float array of
   // 2 * size values describes size elements of DSPLIB_CFLOAT32.

   float in[] = {1.0f, 2.0f, -3.0f, 4.0f, 5.0f, -6.0f, -7.0f, -8.0f, 9.0f, 10.0f, 11.0f, -12.0f, 13.0f, 0.0f};

   float out[] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

   uint32_t size = 7; // number of complex samples

   // handles and struct for call to kernel
   DSPLIB_STATUS              status;
   DSPLIB_cmplx_conj_InitArgs kerInitArgs;
   int32_t                    handleSize = DSPLIB_cmplx_conj_getHandleSize(&kerInitArgs);
   DSPLIB_kernelHandle        handle     = malloc(handleSize);

   DSPLIB_bufParams1D_t bufParamsIn, bufParamsOut;

   // fill in input and output buffer parameters
   bufParamsIn.data_type = DSPLIB_CFLOAT32;
   bufParamsIn.dim_x     = size;

   bufParamsOut.data_type = DSPLIB_CFLOAT32;
   bufParamsOut.dim_x     = size;

   kerInitArgs.dataSize  = size;
   kerInitArgs.funcStyle = DSPLIB_FUNCTION_OPTIMIZED;

   status = DSPLIB_SUCCESS;

   // init checkparams
   if (status == DSPLIB_SUCCESS)
      status = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);

   // init
   if (status == DSPLIB_SUCCESS)
      status = DSPLIB_cmplx_conj_init(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);

   // exec checkparams
   if (status == DSPLIB_SUCCESS)
      status = DSPLIB_cmplx_conj_exec_checkParams(handle, in, out);

   // exec
   if (status == DSPLIB_SUCCESS)
      status = DSPLIB_cmplx_conj_exec(handle, in, out);

   // print results
   for (size_t c = 0; c < size; c++) {
      printf("conj(%g %+gj) = %g %+gj\n", in[2 * c], in[2 * c + 1], out[2 * c], out[2 * c + 1]);
   }

   free(handle);
   return (status == DSPLIB_SUCCESS) ? 0 : 1;
}
