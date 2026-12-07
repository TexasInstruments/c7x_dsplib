// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "dsplib.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/******************************************************************************/
/*                                                                            */
/* Constants                                                                  */
/*                                                                            */
/******************************************************************************/

#define NUM_SAMPLES_PER_BLOCK 32
#define NUM_CHANNELS 2
#define NUM_STAGES 2
#define NUM_BLOCKS 8
#define RETUNE_BLOCK 2
#define RAMP_TIME_MS (2.0f)
#define SAMPLE_RATE_HZ (48000.0f)
#define NUM_COEFS (NUM_STAGES * DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS)

/******************************************************************************/
/*                                                                            */
/* main                                                                       */
/*                                                                            */
/******************************************************************************/

/* DSPLIB_cascadeBiquadCoeffSmoothing with the direct-form output drives the coefficients of DSPLIB_cascadeBiquad
   (DF2, coefficients shared by the channels). The smoothing kernel writes the coefficient buffer of the filter, and
   its exec runs once per block, before the filter. The filter is not changed and does not know about smoothing */

int main(void)
{
   DSPLIB_STATUS                               status = DSPLIB_SUCCESS;
   DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs smoothArgs;
   DSPLIB_cascadeBiquad_InitArgs               filterArgs;
   DSPLIB_bufParams2D_t                        bufParamsState, bufParamsCoeff;
   DSPLIB_bufParams2D_t                        bufParamsIn, bufParamsOut, bufParamsFilterVar;
   DSPLIB_kernelHandle                         smoothHandle = NULL;
   DSPLIB_kernelHandle                         filterHandle = NULL;
   float                                      *pState       = NULL;
   float                                       smoothingCoeff;
   uint32_t                                    errorCount = 0;
   uint32_t                                    numRamp    = 0;
   uint32_t                                    blockIdx;
   uint32_t                                    sampleIdx;
   uint32_t                                    coeffIdx;

   /* [b0, b1, b2, a1, a2] per stage, [NUM_STAGES * 5][1]: a 1 kHz Butterworth low-pass and a 100 Hz high-pass, retuned
      to a 2 kHz low-pass and a 50 Hz high-pass */

   float rawInit[NUM_COEFS] = {
       3.916126676e-03f, 7.832253352e-03f,  3.916126676e-03f, -1.815341115e+00f, 8.310055733e-01f,
       9.907866144e-01f, -1.981573229e+00f, 9.907866144e-01f, -1.981488369e+00f, 9.816580890e-01f,
   };
   float rawRetune[NUM_COEFS] = {
       1.440144379e-02f, 2.880288758e-02f,  1.440144379e-02f, -1.632993162e+00f, 6.905989232e-01f,
       9.953826197e-01f, -1.990765239e+00f, 9.953826197e-01f, -1.990743876e+00f, 9.907866004e-01f,
   };

   /* coefficient buffer of the filter: DF2 with shared coefficients reads [NUM_STAGES * 5] contiguous values, rows
      of one element for the smoothing kernel. Filter state and data */

   float filterCoeff[NUM_COEFS]                                             = {0.0f};
   float filterState[NUM_STAGES * DSPLIB_NUM_STATE_VARS_DF2 * NUM_CHANNELS] = {0.0f};
   float in[NUM_SAMPLES_PER_BLOCK * NUM_CHANNELS];
   float out[NUM_SAMPLES_PER_BLOCK * NUM_CHANNELS];
   float coeffPrev[NUM_COEFS];

   /* a 2 ms ramp at 48 kHz is 96 samples, 3 blocks of 32 samples */

   status = DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff(RAMP_TIME_MS, SAMPLE_RATE_HZ, NUM_SAMPLES_PER_BLOCK,
                                                                  &smoothingCoeff);

   smoothArgs.funcStyle       = DSPLIB_FUNCTION_OPTIMIZED;
   smoothArgs.numStages       = NUM_STAGES;
   smoothArgs.numChannels     = NUM_CHANNELS;
   smoothArgs.enableNChCoeffs = 0;
   smoothArgs.outFormat       = DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_DF;
   smoothArgs.smoothingCoeff  = smoothingCoeff;

   if (status == DSPLIB_SUCCESS) {
      status = DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc(DSPLIB_FLOAT32, NUM_STAGES, NUM_CHANNELS,
                                                                     smoothArgs.enableNChCoeffs, &bufParamsState);
   }

   bufParamsCoeff.data_type = DSPLIB_FLOAT32;
   bufParamsCoeff.dim_x     = 1;
   bufParamsCoeff.dim_y     = NUM_COEFS;
   bufParamsCoeff.stride_y  = sizeof(float);

   if (status == DSPLIB_SUCCESS) {
      pState       = (float *) calloc(bufParamsState.dim_y, (size_t) bufParamsState.stride_y);
      smoothHandle = malloc(DSPLIB_cascadeBiquadCoeffSmoothing_getHandleSize(&smoothArgs));
      status       = ((pState != NULL) && (smoothHandle != NULL)) ? DSPLIB_SUCCESS : DSPLIB_ERR_FAILURE;
   }
   if (status == DSPLIB_SUCCESS) {
      status = DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(smoothHandle, &bufParamsState, &bufParamsCoeff,
                                                                   &smoothArgs);
   }
   if (status == DSPLIB_SUCCESS) {
      status = DSPLIB_cascadeBiquadCoeffSmoothing_init(smoothHandle, &bufParamsState, &bufParamsCoeff, &smoothArgs);
   }

   /* the first set writes the coefficients of the filter at once */

   if (status == DSPLIB_SUCCESS) {
      status = DSPLIB_cascadeBiquadCoeffSmoothing_set(smoothHandle, rawInit, pState, filterCoeff);
   }
   if ((status == DSPLIB_SUCCESS) && (memcmp(filterCoeff, rawInit, sizeof(rawInit)) != 0)) {
      errorCount++;
   }

   /* the filter */

   filterArgs.funcStyle       = DSPLIB_FUNCTION_OPTIMIZED;
   filterArgs.dataSize        = NUM_SAMPLES_PER_BLOCK;
   filterArgs.numChannels     = NUM_CHANNELS;
   filterArgs.numStages       = NUM_STAGES;
   filterArgs.enableNChCoeffs = 0;
   filterArgs.biquadForm      = DSPLIB_BIQUAD_DF2;

   bufParamsIn.data_type = DSPLIB_FLOAT32;
   bufParamsIn.dim_x     = NUM_CHANNELS;
   bufParamsIn.dim_y     = NUM_SAMPLES_PER_BLOCK;
   bufParamsIn.stride_y  = NUM_CHANNELS * sizeof(float);
   bufParamsOut          = bufParamsIn;

   bufParamsFilterVar.data_type = DSPLIB_FLOAT32;
   bufParamsFilterVar.dim_x     = NUM_CHANNELS;
   bufParamsFilterVar.dim_y     = NUM_STAGES * DSPLIB_NUM_STATE_VARS_DF2;
   bufParamsFilterVar.stride_y  = NUM_CHANNELS * sizeof(float);

   bufParamsCoeff.dim_x    = NUM_COEFS;
   bufParamsCoeff.dim_y    = 1;
   bufParamsCoeff.stride_y = NUM_COEFS * sizeof(float);

   if (status == DSPLIB_SUCCESS) {
      filterHandle = malloc(DSPLIB_cascadeBiquad_getHandleSize(&filterArgs));
      status       = (filterHandle != NULL) ? DSPLIB_SUCCESS : DSPLIB_ERR_FAILURE;
   }
   if (status == DSPLIB_SUCCESS) {
      status = DSPLIB_cascadeBiquad_init_checkParams(filterHandle, &bufParamsIn, &bufParamsCoeff, &bufParamsFilterVar,
                                                     &bufParamsOut, &filterArgs);
   }
   if (status == DSPLIB_SUCCESS) {
      status = DSPLIB_cascadeBiquad_init(filterHandle, &bufParamsIn, &bufParamsCoeff, &bufParamsFilterVar,
                                         &bufParamsOut, &filterArgs);
   }

   for (sampleIdx = 0; sampleIdx < (NUM_SAMPLES_PER_BLOCK * NUM_CHANNELS); sampleIdx++) {
      in[sampleIdx] = sinf(0.05f * (float) sampleIdx);
   }

   /* per block: the smoothing step, then the filter. The retune at RETUNE_BLOCK starts a ramp of
      ceil(1 / smoothingCoeff) blocks, which ends exactly on the retuned coefficients */

   for (blockIdx = 0; (blockIdx < NUM_BLOCKS) && (status == DSPLIB_SUCCESS); blockIdx++) {
      if (blockIdx == RETUNE_BLOCK) {
         status = DSPLIB_cascadeBiquadCoeffSmoothing_set(smoothHandle, rawRetune, pState, filterCoeff);
      }

      memcpy(coeffPrev, filterCoeff, sizeof(coeffPrev));

      if (status == DSPLIB_SUCCESS) {
         status = DSPLIB_cascadeBiquadCoeffSmoothing_exec_checkParams(smoothHandle, pState, filterCoeff);
      }
      if (status == DSPLIB_SUCCESS) {
         status = DSPLIB_cascadeBiquadCoeffSmoothing_exec(smoothHandle, pState, filterCoeff);
      }
      if (status == DSPLIB_SUCCESS) {
         status = DSPLIB_cascadeBiquad_exec(filterHandle, in, filterCoeff, filterState, out);
      }

      numRamp += (memcmp(coeffPrev, filterCoeff, sizeof(coeffPrev)) != 0) ? 1U : 0U;

      for (sampleIdx = 0; sampleIdx < (NUM_SAMPLES_PER_BLOCK * NUM_CHANNELS); sampleIdx++) {
         errorCount += (isfinite(out[sampleIdx]) != 0) ? 0U : 1U;
      }
   }

   /* the ramp moved the coefficients in 3 blocks and ended exactly on the retuned direct-form coefficients */

   if (status == DSPLIB_SUCCESS) {
      errorCount += (numRamp == 3U) ? 0U : 1U;
      for (coeffIdx = 0; coeffIdx < NUM_COEFS; coeffIdx++) {
         errorCount += (filterCoeff[coeffIdx] == rawRetune[coeffIdx]) ? 0U : 1U;
      }
   }
   else {
      printf("DSPLIB_cascadeBiquadCoeffSmoothing example: API returned error %d\n", status);
   }

   if ((status == DSPLIB_SUCCESS) && (errorCount == 0)) {
      printf("No errors detected in DSPLIB_cascadeBiquadCoeffSmoothing\n");
   }
   else {
      printf("Errors detected in DSPLIB_cascadeBiquadCoeffSmoothing: %u\n", errorCount);
   }

   free(pState);
   free(smoothHandle);
   free(filterHandle);

   return ((status == DSPLIB_SUCCESS) && (errorCount == 0)) ? 0 : 1;
}
