// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "dsplib.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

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
   // The output holds one real value per complex sample: sqrt(re^2 + im^2).

   float in[] = {3.0f, 4.0f, -5.0f, 12.0f, 0.0f, 0.0f, 8.0f, -6.0f, 1.0f, 0.0f, 0.0f, -2.0f, -7.0f, -24.0f};

   float out[] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

   uint32_t size = 7; // number of complex samples

   // handles and struct for call to kernel
   DSPLIB_STATUS             status;
   DSPLIB_cmplx_mag_InitArgs kerInitArgs;
   int32_t                   handleSize = DSPLIB_cmplx_mag_getHandleSize(&kerInitArgs);
   DSPLIB_kernelHandle       handle     = malloc(handleSize);

   DSPLIB_bufParams1D_t bufParamsIn, bufParamsOut;

   // fill in input and output buffer parameters
   // (complex input, real output of the same precision)
   bufParamsIn.data_type = DSPLIB_CFLOAT32;
   bufParamsIn.dim_x     = size;

   bufParamsOut.data_type = DSPLIB_FLOAT32;
   bufParamsOut.dim_x     = size;

   kerInitArgs.dataSize  = size;
   kerInitArgs.funcStyle = DSPLIB_FUNCTION_OPTIMIZED;

   status = DSPLIB_SUCCESS;

   // the allocation can fail: nothing may use the handle then
   if (handle == NULL) {
      printf("handle allocation failed\n");
      return 1;
   }

   // init checkparams
   if (status == DSPLIB_SUCCESS)
      status = DSPLIB_cmplx_mag_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);

   // init
   if (status == DSPLIB_SUCCESS)
      status = DSPLIB_cmplx_mag_init(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);

   // exec checkparams
   if (status == DSPLIB_SUCCESS)
      status = DSPLIB_cmplx_mag_exec_checkParams(handle, in, out);

   // exec
   if (status == DSPLIB_SUCCESS)
      status = DSPLIB_cmplx_mag_exec(handle, in, out);

   // print results
   for (size_t c = 0; c < size; c++) {
      printf("|%g %+gj| = %g\n", in[2 * c], in[2 * c + 1], out[c]);
   }

   free(handle);
   return (status == DSPLIB_SUCCESS) ? 0 : 1;
}
