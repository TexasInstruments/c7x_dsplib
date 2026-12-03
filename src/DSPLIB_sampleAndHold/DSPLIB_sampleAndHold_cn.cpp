// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "DSPLIB_sampleAndHold_priv.h"
#include <cstdint>

template <typename dataType, typename trigType>
DSPLIB_STATUS DSPLIB_sampleAndHold_exec_cn(DSPLIB_kernelHandle handle,
                                           void *restrict pIn,
                                           void *restrict pTrig,
                                           void *restrict pOut,
                                           void *restrict pScratch)
{
   DSPLIB_STATUS                  status       = DSPLIB_SUCCESS;
   DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs = (DSPLIB_sampleAndHold_PrivArgs *) handle;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_sampleAndHold_exec_cn");

   const dataType *restrict pInLocal   = (const dataType *) pIn;
   const trigType *restrict pTrigLocal = (const trigType *) pTrig;
   dataType *restrict pOutLocal        = (dataType *) pOut;
   dataType *restrict pHeld            = (dataType *) pKerPrivArgs->heldValues;

   uint32_t blockSize    = pKerPrivArgs->blockSize;
   uint32_t numChannels  = pKerPrivArgs->numChannels;
   bool     isInterleave = (pKerPrivArgs->isInterleave == 1U);

   // element steps between channels and between samples of each buffer
   int32_t inChStep    = isInterleave ? 1 : pKerPrivArgs->strideIn;
   int32_t inSampStep  = isInterleave ? pKerPrivArgs->strideIn : 1;
   int32_t outChStep   = isInterleave ? 1 : pKerPrivArgs->strideOut;
   int32_t outSampStep = isInterleave ? pKerPrivArgs->strideOut : 1;

   // a trigger with a single channel or a single sample is reused through a step of 0
   int32_t trigChStep   = (pKerPrivArgs->trigChannels == 1U) ? 0 : (isInterleave ? 1 : pKerPrivArgs->strideTrig);
   int32_t trigSampStep = (pKerPrivArgs->trigBlockSize == 1U) ? 0 : (isInterleave ? pKerPrivArgs->strideTrig : 1);

   for (uint32_t ch = 0; ch < numChannels; ch++) {
      dataType held = pHeld[ch];

      for (uint32_t n = 0; n < blockSize; n++) {
         if (pTrigLocal[ch * trigChStep + n * trigSampStep] != 0) {
            held = pInLocal[ch * inChStep + n * inSampStep];
         }
         pOutLocal[ch * outChStep + n * outSampStep] = held;
      }

      pHeld[ch] = held;
   }

   return status;
}

template DSPLIB_STATUS DSPLIB_sampleAndHold_exec_cn<int8_t, int8_t>(DSPLIB_kernelHandle handle,
                                                                    void *restrict pIn,
                                                                    void *restrict pTrig,
                                                                    void *restrict pOut,
                                                                    void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_exec_cn<uint8_t, int8_t>(DSPLIB_kernelHandle handle,
                                                                     void *restrict pIn,
                                                                     void *restrict pTrig,
                                                                     void *restrict pOut,
                                                                     void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_exec_cn<int16_t, int16_t>(DSPLIB_kernelHandle handle,
                                                                      void *restrict pIn,
                                                                      void *restrict pTrig,
                                                                      void *restrict pOut,
                                                                      void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_exec_cn<uint16_t, int16_t>(DSPLIB_kernelHandle handle,
                                                                       void *restrict pIn,
                                                                       void *restrict pTrig,
                                                                       void *restrict pOut,
                                                                       void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_exec_cn<int32_t, int32_t>(DSPLIB_kernelHandle handle,
                                                                      void *restrict pIn,
                                                                      void *restrict pTrig,
                                                                      void *restrict pOut,
                                                                      void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_exec_cn<uint32_t, int32_t>(DSPLIB_kernelHandle handle,
                                                                       void *restrict pIn,
                                                                       void *restrict pTrig,
                                                                       void *restrict pOut,
                                                                       void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_exec_cn<int64_t, int64_t>(DSPLIB_kernelHandle handle,
                                                                      void *restrict pIn,
                                                                      void *restrict pTrig,
                                                                      void *restrict pOut,
                                                                      void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_exec_cn<uint64_t, int64_t>(DSPLIB_kernelHandle handle,
                                                                       void *restrict pIn,
                                                                       void *restrict pTrig,
                                                                       void *restrict pOut,
                                                                       void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_exec_cn<float, int32_t>(DSPLIB_kernelHandle handle,
                                                                    void *restrict pIn,
                                                                    void *restrict pTrig,
                                                                    void *restrict pOut,
                                                                    void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_exec_cn<double, int64_t>(DSPLIB_kernelHandle handle,
                                                                     void *restrict pIn,
                                                                     void *restrict pTrig,
                                                                     void *restrict pOut,
                                                                     void *restrict pScratch);
