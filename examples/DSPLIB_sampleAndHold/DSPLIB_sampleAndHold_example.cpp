// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "dsplib.h"
#include <stdint.h>

#define NUM_CHAN (2)
#define NUM_SAMP (5)
/******************************************************************************/
/*                                                                            */
/* main                                                                       */
/*                                                                            */
/******************************************************************************/

int main(void)
{

   // Non-interleaved: each row is a channel, one trigger row is shared by both channels
   float   pIn[NUM_CHAN * NUM_SAMP]  = {5.0f, 0.0f, 9.0f, 3.0f, 7.0f, 1.0f, 2.0f, 3.0f, 4.0f, 6.0f};
   int32_t pTrig[NUM_SAMP]           = {1, 1, 0, 0, -2};
   float   pOut[NUM_CHAN * NUM_SAMP] = {0};

   // the per-sample trigger of a non-interleaved input uses the scratch buffer: one row per sample, one column per
   // channel, both rounded up to a full vector (lanes)
   const uint32_t lanes       = __C7X_VEC_SIZE_BYTES__ / sizeof(float);
   const uint32_t scratchRows = ((NUM_SAMP + lanes - 1U) / lanes) * lanes;
   const uint32_t scratchCols = ((NUM_CHAN + lanes - 1U) / lanes) * lanes;
   float          pScratch[scratchRows * scratchCols];

   // handles and struct for call to kernel
   DSPLIB_STATUS                 status;
   DSPLIB_sampleAndHold_InitArgs kerInitArgs;

   kerInitArgs.funcStyle    = DSPLIB_FUNCTION_OPTIMIZED;
   kerInitArgs.isInterleave = 0;
   kerInitArgs.numChannels  = NUM_CHAN;

   int32_t             handleSize = DSPLIB_sampleAndHold_getHandleSize(&kerInitArgs);
   DSPLIB_kernelHandle handle     = malloc(handleSize);

   DSPLIB_bufParams2D_t bufParamsIn, bufParamsTrig, bufParamsOut;

   // fill in input, trigger and output buffer parameters
   bufParamsIn.data_type = DSPLIB_FLOAT32;
   bufParamsIn.dim_x     = NUM_SAMP;
   bufParamsIn.dim_y     = NUM_CHAN;
   bufParamsIn.stride_y  = NUM_SAMP * sizeof(float);

   bufParamsTrig.data_type = DSPLIB_INT32;
   bufParamsTrig.dim_x     = NUM_SAMP;
   bufParamsTrig.dim_y     = 1;
   bufParamsTrig.stride_y  = NUM_SAMP * sizeof(int32_t);

   bufParamsOut.data_type = DSPLIB_FLOAT32;
   bufParamsOut.dim_x     = NUM_SAMP;
   bufParamsOut.dim_y     = NUM_CHAN;
   bufParamsOut.stride_y  = NUM_SAMP * sizeof(float);

   // init
   status = DSPLIB_sampleAndHold_init_checkParams(handle, &bufParamsIn, &bufParamsTrig, &bufParamsOut, &kerInitArgs);

   if (status == DSPLIB_SUCCESS)
      status = DSPLIB_sampleAndHold_init(handle, &bufParamsIn, &bufParamsTrig, &bufParamsOut, &kerInitArgs);

   // exec checkparams
   if (status == DSPLIB_SUCCESS)
      status = DSPLIB_sampleAndHold_exec_checkParams(handle, pIn, pTrig, pOut, pScratch);

   // exec
   if (status == DSPLIB_SUCCESS) {
      status = DSPLIB_sampleAndHold_exec(handle, pIn, pTrig, pOut, pScratch);
   }

   // print results
   printf("---------------------------------\n");
   printf("|            Input              |\n");
   printf("---------------------------------\n");
   printf("\ntrigger: ");
   for (size_t j = 0; j < NUM_SAMP; j++) {
      printf("%d,  ", pTrig[j]);
   }
   for (size_t i = 0; i < NUM_CHAN; i++) {
      printf("\nch %zu: ", i);
      for (size_t j = 0; j < NUM_SAMP; j++) {
         printf("%.1f,  ", pIn[i * NUM_SAMP + j]);
      }
   }

   printf("\n\n");
   printf("---------------------------------\n");
   printf("|           Results             |\n");
   printf("---------------------------------\n");
   for (size_t i = 0; i < NUM_CHAN; i++) {
      printf("\nch %zu: ", i);
      for (size_t j = 0; j < NUM_SAMP; j++) {
         printf("%.1f  ", pOut[i * NUM_SAMP + j]);
      }
   }
   printf("\n\n");

   free(handle);
   return (status == DSPLIB_SUCCESS) ? 0 : 1;
}
