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

#define NUM_SAMPLES_PER_BLOCK 16
#define NUM_CHANNELS 2
#define NUM_STAGES 2
#define NUM_BLOCKS 4
#define RETUNE_BLOCK 2
#define BLOCK_BUFFER_SIZE (NUM_SAMPLES_PER_BLOCK * NUM_CHANNELS)
#define TOTAL_BUFFER_SIZE (BLOCK_BUFFER_SIZE * NUM_BLOCKS)
#define RAMP_TIME_MS (1.0f)
#define SAMPLE_RATE_HZ (48000.0f)
#define TOLERANCE (1.0e-5f)

/******************************************************************************/
/*                                                                            */
/* main                                                                       */
/*                                                                            */
/******************************************************************************/

int main(void)
{

   /* channel interleaved input, NUM_BLOCKS blocks of NUM_SAMPLES_PER_BLOCK samples */

   float in[TOTAL_BUFFER_SIZE] = {
       2.501909435e-01f,  7.944275737e-01f,  5.513713956e-01f,  -5.495856404e-01f, -3.996674418e-01f, 7.471069098e-01f,
       -9.894694090e-01f, 6.424568295e-01f,  5.941388607e-01f,  -6.413009763e-02f, -3.939351439e-01f, -4.431487620e-01f,
       -4.902608395e-01f, -1.098473892e-01f, 9.096518159e-03f,  1.069947034e-01f,  9.910005927e-01f,  5.853238106e-01f,
       2.443584651e-01f,  9.779202938e-01f,  -5.693826079e-01f, -6.795759201e-01f, 2.250792086e-01f,  -9.121159911e-01f,
       -9.286394715e-01f, 2.977764048e-02f,  -6.758794934e-02f, 8.343355656e-01f,  2.584525049e-01f,  2.823529392e-02f,
       -6.253129337e-03f, -5.049701333e-01f, -9.764119387e-01f, -6.151956916e-01f, 3.840642273e-01f,  -5.987865329e-01f,
       -2.609273791e-01f, -9.925315380e-01f, 6.600954533e-01f,  -6.910778284e-01f, -4.648014009e-01f, 7.606642842e-01f,
       1.958161965e-02f,  6.943004727e-01f,  2.794343233e-01f,  4.835419059e-01f,  -8.170087934e-01f, 8.228763938e-02f,
       1.554447226e-02f,  7.426787615e-01f,  -2.774718702e-01f, 1.963681281e-01f,  -8.814967275e-01f, -2.247363925e-01f,
       -3.539273143e-01f, -6.996005177e-01f, 6.326761842e-01f,  -2.411076576e-01f, 9.574957490e-01f,  1.799833924e-01f,
       2.101125121e-01f,  2.759931684e-01f,  3.529004753e-01f,  -6.984239817e-01f, -1.193730682e-01f, -5.208720565e-01f,
       -1.950034052e-01f, -8.065918088e-01f, 9.356561303e-01f,  -5.699919462e-01f, 3.435303271e-01f,  -3.991598487e-01f,
       7.481540442e-01f,  3.244294822e-01f,  -7.367683649e-01f, 6.901486516e-01f,  8.898963332e-01f,  8.078335524e-01f,
       1.394383013e-01f,  -7.090801001e-01f, -6.150730252e-01f, 8.558113575e-01f,  1.046529785e-01f,  -6.388949752e-01f,
       7.681137919e-01f,  2.831434011e-01f,  1.393885463e-01f,  -2.474243343e-01f, -1.780894399e-01f, -5.210215449e-01f,
       -9.238854051e-01f, 7.524375916e-01f,  -6.453956664e-02f, 9.527039528e-02f,  -3.556733727e-01f, 5.026498437e-01f,
       -9.496062398e-01f, -2.556294501e-01f, -9.392994046e-01f, -7.542157769e-01f, 9.342964888e-01f,  3.155214489e-01f,
       -1.435595006e-01f, 4.748021439e-02f,  7.456184030e-01f,  -3.115786612e-01f, 1.805819720e-01f,  3.673687577e-01f,
       -2.891724408e-01f, 3.819697350e-02f,  5.304947495e-01f,  8.183586001e-01f,  -6.978754401e-01f, 8.668388128e-01f,
       -9.896422625e-01f, 5.059549809e-01f,  6.210536361e-01f,  -7.264719009e-01f, -1.621927023e-01f, 6.305125356e-01f,
       -9.714576006e-01f, 2.569238842e-01f,  5.860472918e-01f,  2.600716613e-02f,  4.516988397e-01f,  -5.471530557e-01f,
       -6.029577255e-01f, -2.737461030e-01f,
   };

   float out[TOTAL_BUFFER_SIZE] = {
       0.0f,
   };


   /* filters as they are usually designed, one channel at a time: [NUM_CHANNELS][NUM_STAGES][5] with
      [b0, b1, b2, a1, a2] per stage. Channel 0: 1 kHz Butterworth low-pass, identity. Channel 1: identity,
      4 kHz Butterworth low-pass */

   float rawCoeffInit[NUM_CHANNELS][NUM_STAGES][DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS] = {
       {{3.916126676e-03f, 7.832253352e-03f, 3.916126676e-03f, -1.815341115e+00f, 8.310055733e-01f},
        {1.000000000e+00f, 0.000000000e+00f, 0.000000000e+00f, 0.000000000e+00f, 0.000000000e+00f}},
       {{1.000000000e+00f, 0.000000000e+00f, 0.000000000e+00f, 0.000000000e+00f, 0.000000000e+00f},
        {4.948995635e-02f, 9.897991270e-02f, 4.948995635e-02f, -1.279632449e+00f, 4.775922596e-01f}},
   };


   /* retuned filters: the identity stage of channel 0 becomes a 40 Hz Butterworth high-pass, that of channel 1
      a 200 Hz Butterworth high-pass */

   float rawCoeffRetune[NUM_CHANNELS][NUM_STAGES][DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS] = {
       {{3.916126676e-03f, 7.832253352e-03f, 3.916126676e-03f, -1.815341115e+00f, 8.310055733e-01f},
        {9.963044524e-01f, -1.992608905e+00f, 9.963044524e-01f, -1.992595196e+00f, 9.926225543e-01f}},
       {{9.816582799e-01f, -1.963316560e+00f, 9.816582799e-01f, -1.962980032e+00f, 9.636529684e-01f},
        {4.948995635e-02f, 9.897991270e-02f, 4.948995635e-02f, -1.279632449e+00f, 4.775922596e-01f}},
   };


   /* set takes the coefficients reordered to [NUM_STAGES * 5][NUM_CHANNELS]: row (stage * 5) + c holds
      coefficient c of that stage for every channel, so that the kernel reads one coefficient of a whole vector
      of channels at a time. DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs does that reordering:

         rawCoeffSet[((stage * 5) + c) * NUM_CHANNELS + ch] = rawCoeff[ch][stage][c]

      Coefficients that are generated offline can also be written in this layout directly */

   float rawCoeffSet[NUM_STAGES * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS * NUM_CHANNELS] = {
       0.0f,
   };


   /* filter state, Sa and Sb rows for every stage, must start at zero */

   float filterState[NUM_STAGES * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS * NUM_CHANNELS] = {
       0.0f,
   };

   const float outReference[TOTAL_BUFFER_SIZE] = {
       9.797794046e-04f,  3.931618482e-02f,  5.897432566e-03f,  1.017436683e-01f,  1.362476218e-02f,  1.333099306e-01f,
       1.498684566e-02f,  2.005404979e-01f,  8.895784616e-03f,  2.903411388e-01f,  2.930589952e-03f,  2.792695165e-01f,
       -4.751026630e-03f, 1.662246883e-01f,  -1.640699431e-02f, 5.182061344e-02f,  -2.380395308e-02f, 2.104535140e-02f,
       -2.082366310e-02f, 1.138088852e-01f,  -1.445584744e-02f, 2.277123928e-01f,  -1.155888475e-02f, 1.730261892e-01f,
       -1.307399571e-02f, -9.783388115e-03f, -2.078484930e-02f, -9.605707973e-02f, -3.002092801e-02f, -3.279176354e-02f,
       -3.549080342e-02f, 2.300970629e-02f,  -4.234095663e-02f, -3.392548859e-02f, -5.353816971e-02f, -1.699183136e-01f,
       -6.384196132e-02f, -3.400646150e-01f, -6.935901195e-02f, -5.160820484e-01f, -7.052924484e-02f, -5.778610706e-01f,
       -7.137565315e-02f, -4.175229669e-01f, -7.153351605e-02f, -1.279964447e-01f, -7.147838920e-02f, 1.219115853e-01f,
       -7.555675507e-02f, 2.859625518e-01f,  -8.192672580e-02f, 3.950038552e-01f,  -9.150127321e-02f, 4.139556885e-01f,
       -1.074011996e-01f, 2.939110100e-01f,  -1.226782128e-01f, 8.609502763e-02f,  -1.261328757e-01f, -7.978026569e-02f,
       -1.162280962e-01f, -1.236665174e-01f, -9.939919412e-02f, -1.184850708e-01f, -8.063843101e-02f, -1.736465544e-01f,
       -5.813413113e-02f, -2.890477180e-01f, -3.311684728e-02f, -4.095683992e-01f, -8.225550875e-03f, -4.779419005e-01f,
       1.786515303e-02f,  -4.346546233e-01f, 4.012800753e-02f,  -2.507642806e-01f, 5.578823015e-02f,  2.688944712e-02f,
       7.067377865e-02f,  2.271853089e-01f,  8.277399093e-02f,  2.697328925e-01f,  8.649998903e-02f,  2.355160415e-01f,
       8.915600926e-02f,  1.531720757e-01f,  9.690082073e-02f,  6.091666967e-02f,  1.046256572e-01f,  -3.266149759e-02f,
       1.037904322e-01f,  -9.352646768e-02f, 9.268044680e-02f,  -4.377569258e-02f, 7.714746892e-02f,  6.166300178e-02f,
       5.767420679e-02f,  1.325707436e-01f,  1.870572567e-02f,  8.713619411e-02f,  -1.956369355e-02f, -3.856391460e-02f,
       -4.488641024e-02f, -1.045186520e-01f, -5.633267015e-02f, -1.147467941e-01f, -5.610184371e-02f, -1.086352170e-01f,
       -4.995147511e-02f, -6.137905270e-02f, -4.264406860e-02f, 3.501679748e-02f,  -3.538739681e-02f, 1.942249238e-01f,
       -3.617142886e-02f, 3.674501777e-01f,  -4.426464438e-02f, 4.061436057e-01f,  -4.928207770e-02f, 2.919532061e-01f,
       -5.418710783e-02f, 1.815847307e-01f,  -6.204551831e-02f, 1.159986258e-01f,  -6.348952651e-02f, 1.700314879e-02f,
       -5.862824619e-02f, -1.285340041e-01f,
   };

   DSPLIB_STATUS                              status;
   DSPLIB_cascadeBiquadHighPrecision_InitArgs kerInitArgs;
   DSPLIB_bufParams2D_t                       bufParamsIn, bufParamsOut, bufParamsFilterVar, bufParamsFilterCoeff;
   uint32_t                                   errorCount     = 0;
   float                                     *filterCoeff    = NULL;
   float                                      smoothingCoeff = 0.0f;

   /* per block smoothing coefficient derived from the ramp time, the sample rate and the block size: a 1 ms ramp
      at 48 kHz is 48 samples, 3 blocks of 16 samples */

   status = DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff(RAMP_TIME_MS, SAMPLE_RATE_HZ, NUM_SAMPLES_PER_BLOCK,
                                                                  &smoothingCoeff);

   kerInitArgs.funcStyle       = DSPLIB_FUNCTION_OPTIMIZED;
   kerInitArgs.dataSize        = NUM_SAMPLES_PER_BLOCK;
   kerInitArgs.numChannels     = NUM_CHANNELS;
   kerInitArgs.numStages       = NUM_STAGES;
   kerInitArgs.enableNChCoeffs = 1;
   kerInitArgs.enableSmoothing = 1;
   kerInitArgs.smoothingCoeff  = smoothingCoeff;

   bufParamsIn.data_type = DSPLIB_FLOAT32;
   bufParamsIn.dim_x     = NUM_CHANNELS;
   bufParamsIn.dim_y     = NUM_SAMPLES_PER_BLOCK;
   bufParamsIn.stride_y  = NUM_CHANNELS * sizeof(float);
   bufParamsOut          = bufParamsIn;

   bufParamsFilterVar.data_type = DSPLIB_FLOAT32;
   bufParamsFilterVar.dim_x     = NUM_CHANNELS;
   bufParamsFilterVar.dim_y     = NUM_STAGES * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS;
   bufParamsFilterVar.stride_y  = NUM_CHANNELS * sizeof(float);

   if (status == DSPLIB_SUCCESS) {
      status = DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(DSPLIB_FLOAT32, NUM_STAGES, NUM_CHANNELS,
                                                                    kerInitArgs.enableNChCoeffs,
                                                                    kerInitArgs.enableSmoothing, &bufParamsFilterCoeff);
   }

   /* coefficient buffer owned by the kernel: the high precision coefficients and, with smoothing, the state of the
      ramp. Its rows are padded to whole vectors of channels, so it is allocated from the descriptor */

   if (status == DSPLIB_SUCCESS) {
      filterCoeff = (float *) calloc(bufParamsFilterCoeff.dim_y, (size_t) bufParamsFilterCoeff.stride_y);
      if (filterCoeff == NULL) {
         status = DSPLIB_ERR_FAILURE;
      }
   }

   int32_t             handleSize = DSPLIB_cascadeBiquadHighPrecision_getHandleSize(&kerInitArgs);
   DSPLIB_kernelHandle handle     = malloc(handleSize);

   if (status == DSPLIB_SUCCESS) {
      status = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsIn, &bufParamsFilterCoeff,
                                                                  &bufParamsFilterVar, &bufParamsOut, &kerInitArgs);
   }

   if (status == DSPLIB_SUCCESS) {
      status = DSPLIB_cascadeBiquadHighPrecision_init(handle, &bufParamsIn, &bufParamsFilterCoeff, &bufParamsFilterVar,
                                                      &bufParamsOut, &kerInitArgs);
   }

   /* load the initial filters: the first set takes effect at once */

   if (status == DSPLIB_SUCCESS) {
      status = DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(NUM_STAGES, NUM_CHANNELS, kerInitArgs.enableNChCoeffs,
                                                              rawCoeffInit, rawCoeffSet);
   }

   if (status == DSPLIB_SUCCESS) {
      status = DSPLIB_cascadeBiquadHighPrecision_set(handle, rawCoeffSet, filterCoeff);
   }

   if (status == DSPLIB_SUCCESS) {
      status = DSPLIB_cascadeBiquadHighPrecision_exec_checkParams(handle, in, filterCoeff, filterState, out);
   }

   for (uint32_t blockIdx = 0; (blockIdx < NUM_BLOCKS) && (status == DSPLIB_SUCCESS); blockIdx++) {

      /* set is only needed when the filters change, it is not called before every exec. Here it runs once, at
         block RETUNE_BLOCK. With smoothing enabled the new filters are kept in the coefficient buffer, so exec ramps
         towards them over this block and the following ones without another set call */

      if (blockIdx == RETUNE_BLOCK) {
         status = DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(NUM_STAGES, NUM_CHANNELS,
                                                                 kerInitArgs.enableNChCoeffs, rawCoeffRetune,
                                                                 rawCoeffSet);
         if (status == DSPLIB_SUCCESS) {
            status = DSPLIB_cascadeBiquadHighPrecision_set(handle, rawCoeffSet, filterCoeff);
         }
      }

      if (status == DSPLIB_SUCCESS) {
         status = DSPLIB_cascadeBiquadHighPrecision_exec(handle, &in[blockIdx * BLOCK_BUFFER_SIZE], filterCoeff,
                                                         filterState, &out[blockIdx * BLOCK_BUFFER_SIZE]);
      }
   }

   if (status == DSPLIB_SUCCESS) {
      for (uint32_t sampleIdx = 0; sampleIdx < TOTAL_BUFFER_SIZE; sampleIdx++) {
         if (fabsf(out[sampleIdx] - outReference[sampleIdx]) > TOLERANCE) {
            errorCount++;
         }
      }
   }
   else {
      printf("DSPLIB_cascadeBiquadHighPrecision API returned error %d\n", status);
   }

   if ((status == DSPLIB_SUCCESS) && (errorCount == 0)) {
      printf("No errors detected in DSPLIB_cascadeBiquadHighPrecision\n");
   }
   else {
      printf("Errors detected in DSPLIB_cascadeBiquadHighPrecision: %u\n", errorCount);
   }

   free(filterCoeff);
   free(handle);

   return ((status == DSPLIB_SUCCESS) && (errorCount == 0)) ? 0 : 1;
}
