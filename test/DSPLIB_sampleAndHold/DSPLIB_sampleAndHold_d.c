// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include <dsplib.h>
#include <stddef.h>

// include test infrastructure provided by DSPLIB
#include "../common/DSPLIB_test.h"

// include test data for this kernel
#include "DSPLIB_sampleAndHold_idat.h"
#include "DSPLIB_types.h"

#ifdef WIN32
#if defined(__C7504__) || defined(__C7524__)
int8_t ddrBuffer[2048 * 1024];
#else
__attribute__((section(".msmcData"), aligned(128))) int8_t msmcBuffer[DSPLIB_L3_RESULTS_BUFFER_SIZE];
__attribute__((section(".ddrData"), aligned(64))) int8_t   ddrBuffer[2048 * 1024];
#endif
#else
#if defined(__C7504__) || defined(__C7524__)
__attribute__((section(".ddrData"), aligned(64))) int8_t ddrBuffer[2048 * 1024];

#else
__attribute__((section(".msmcData"), aligned(128))) int8_t msmcBuffer[DSPLIB_L3_RESULTS_BUFFER_SIZE];
__attribute__((section(".ddrData"), aligned(64))) int8_t   ddrBuffer[2048 * 1024];

#endif
#endif // WIN32

int16_t volatile volatileSum = 0; // use volatile to keep compiler from removing this operation

int DSPLIB_sampleAndHold_d(uint32_t *pProfile, uint8_t LevelOfFeedback)
{
   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Entering function");

   int32_t               tpi;
   int32_t               currentTestFail;
   int32_t               fail = 0;
   uint32_t              repCount;
   uint32_t              execRepCount;
   uint32_t              numReps;
   uint64_t              estCycles;
   uint64_t              archCycles;
   DSPLIB_bufParams2D_t  bufParamsIn, bufParamsTrig, bufParamsOut;
   DSPLIB_bufParams2D_t *pBufIn   = &bufParamsIn;
   DSPLIB_bufParams2D_t *pBufTrig = &bufParamsTrig;
   DSPLIB_bufParams2D_t *pBufOut  = &bufParamsOut;

   uint32_t testNum;
   uint32_t comparisonDone = 0;

   DSPLIB_sampleAndHold_testParams_t *prm;
   DSPLIB_sampleAndHold_testParams_t  currPrm;
   DSPLIB_sampleAndHold_getTestParams(&prm, &test_cases);

   DSPLIB_sampleAndHold_InitArgs kerInitArgs;

   DSPLIB_DEBUGPRINTFN(0, "DSPLIB_DEBUGPRINT  DSPLIB_sampleAndHold_d CP 0\n");

   TI_profile_init("DSPLIB_sampleAndHold");

   // file IO for EVM benchmarking
   FILE *fpOutputCSV = fopen("DSPLIB_sampleAndHold.csv", "w+");
   fprintf(fpOutputCSV, "Test ID, Bit Width, isInterleave, inSamples, inChannels, trigSamples, trigChannels, "
                        "numExecReps, EST cycles, ARCH cycles, EVM cycles, Pass/Fail\n");

   for (tpi = 0; tpi < test_cases; tpi++) {
      numReps = prm[tpi].numReps;
      testNum = prm[tpi].testID;
      currPrm = prm[tpi];

      for (repCount = 0; repCount < numReps; repCount++) {
         DSPLIB_DEBUGPRINTFN(0, "Current TestID: %d Current Repetition: %d\n", currPrm.testID, repCount + 1);

         int32_t       status_nat_vs_opt = TI_TEST_KERNEL_FAIL;
         int32_t       status_ref_vs_opt = TI_TEST_KERNEL_FAIL;
         DSPLIB_STATUS status_init       = DSPLIB_SUCCESS;
         DSPLIB_STATUS status_opt        = DSPLIB_SUCCESS;
         DSPLIB_STATUS status_nat        = DSPLIB_SUCCESS;
         uint32_t      numExecReps       = currPrm.numExecReps;
         uint32_t      eleSize           = DSPLIB_sizeof(currPrm.dataType);
         estCycles                       = 0;
         archCycles                      = 0;
         currentTestFail                 = 0;

         kerInitArgs.isInterleave = currPrm.isInterleave;
         kerInitArgs.numChannels  = currPrm.inChannels;

         // channels run along dim_x when interleaved and along dim_y otherwise
         bufParamsIn.data_type = currPrm.dataType;
         bufParamsIn.dim_x     = currPrm.isInterleave ? currPrm.inChannels : currPrm.inSamples;
         bufParamsIn.dim_y     = currPrm.isInterleave ? currPrm.inSamples : currPrm.inChannels;
         bufParamsIn.stride_y  = currPrm.strideIn;

         bufParamsTrig.data_type = currPrm.trigType;
         bufParamsTrig.dim_x     = currPrm.isInterleave ? currPrm.trigChannels : currPrm.trigSamples;
         bufParamsTrig.dim_y     = currPrm.isInterleave ? currPrm.trigSamples : currPrm.trigChannels;
         bufParamsTrig.stride_y  = currPrm.strideTrig;

         bufParamsOut.data_type = currPrm.dataType;
         bufParamsOut.dim_x     = bufParamsIn.dim_x;
         bufParamsOut.dim_y     = bufParamsIn.dim_y;
         bufParamsOut.stride_y  = currPrm.strideOut;

         // Here, stride is in bytes; the frames are stacked one after another
         uint32_t inFrameBytes   = bufParamsIn.dim_y * bufParamsIn.stride_y;
         uint32_t trigFrameBytes = bufParamsTrig.dim_y * bufParamsTrig.stride_y;
         uint32_t outFrameBytes  = bufParamsOut.dim_y * bufParamsOut.stride_y;
         uint32_t inRows         = numExecReps * bufParamsIn.dim_y;
         uint32_t trigRows       = numExecReps * bufParamsTrig.dim_y;
         uint32_t refPitch       = bufParamsOut.dim_x * eleSize;

         int32_t             handleSize = DSPLIB_sampleAndHold_getHandleSize(&kerInitArgs);
         DSPLIB_kernelHandle handle     = malloc(handleSize);

         /* DSPLIB_matTrans reads the rows of the transposed path in blocks of up to a full vector of rows: the input
          * and trigger buffers are padded by one such block so that the reads past the last row stay inside */
         uint32_t eleCount     = __C7X_VEC_SIZE_BYTES__ / eleSize;
         uint32_t inPadBytes   = eleCount * bufParamsIn.stride_y;
         uint32_t trigPadBytes = eleCount * bufParamsTrig.stride_y;

         void *pIn   = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, numExecReps * inFrameBytes + inPadBytes);
         void *pTrig = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, numExecReps * trigFrameBytes + trigPadBytes);

         /* Scratch: roundup(inSamples, eleCount) rows of roundup(inChannels, eleCount) elements, plus inSamples such
          * rows for trigger rows */
         uint32_t useScratch      = (!currPrm.isInterleave) && (currPrm.trigSamples > 1) && (currPrm.inChannels > 1);
         uint32_t scratchRowBytes = DSPLIB_ceilingDiv(currPrm.inChannels, eleCount) * eleCount * eleSize;
         uint32_t scratchRows     = DSPLIB_ceilingDiv(currPrm.inSamples, eleCount) * eleCount +
                                ((currPrm.trigChannels > 1) ? currPrm.inSamples : 0U);
         uint32_t scratchSize = useScratch ? (scratchRows * scratchRowBytes) : 0U;
         void    *pScratch    = NULL;
         if (scratchSize > 0) {
            pScratch = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, scratchSize);
         }

         void *pOut, *pOutCn;
         if (currPrm.outputDataLocation == DSPLIB_TEST_OUTPUT_HEAP) {
            pOut   = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, numExecReps * outFrameBytes);
            pOutCn = (void *) malloc(numExecReps * outFrameBytes);
         }
         else if (currPrm.outputDataLocation == DSPLIB_TEST_OUTPUT_MSMC) {
#if defined(__C7504__) || defined(__C7524__)
            pOut = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, numExecReps * outFrameBytes);
#else
            pOut = (void *) msmcBuffer;
#endif
            pOutCn = (void *) ddrBuffer;
         }
         else {
#if defined(__C7504__) || defined(__C7524__)
            pOut = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, numExecReps * outFrameBytes);
#else
            pOut = (void *) msmcBuffer;
#endif
            pOutCn = (void *) ddrBuffer;
         }

         DSPLIB_DEBUGPRINTFN(0, "pIn: %p pTrig: %p pOut: %p pOutCn: %p\n", pIn, pTrig, pOut, pOutCn);

         /* Only run the test if the buffer allocations fit in the heap */
         if (handle && pIn && pTrig && pOut && pOutCn && (pScratch || (scratchSize == 0))) {

            TI_fillBuffer(prm[tpi].testPattern, (uint8_t) 255, pIn, prm[tpi].staticIn, bufParamsIn.dim_x, inRows,
                          bufParamsIn.stride_y, eleSize, testPatternString);

            TI_fillBuffer(prm[tpi].testPattern, (uint8_t) 1, pTrig, prm[tpi].staticTrig, bufParamsTrig.dim_x, trigRows,
                          bufParamsTrig.stride_y, DSPLIB_sizeof(currPrm.trigType), testPatternString);

            kerInitArgs.funcStyle = DSPLIB_FUNCTION_OPTIMIZED;
            status_init = DSPLIB_sampleAndHold_init_checkParams(handle, pBufIn, pBufTrig, pBufOut, &kerInitArgs);

            DSPLIB_DEBUGPRINTFN(0, "DSPLIB_DEBUGPRINT  DSPLIB_sampleAndHold_d CP 1 status_init %d\n", status_init);

            if (status_init == DSPLIB_SUCCESS) {
               TI_profile_start(TI_PROFILE_KERNEL_INIT);
               DSPLIB_asm(" MARK 0");
               status_init = DSPLIB_sampleAndHold_init(handle, pBufIn, pBufTrig, pBufOut, &kerInitArgs);
               DSPLIB_asm(" MARK 1");
               TI_profile_stop();
            }

            if (status_init == DSPLIB_SUCCESS) {
               status_opt = DSPLIB_sampleAndHold_exec_checkParams(handle, pIn, pTrig, pOut, pScratch);
            }

            DSPLIB_DEBUGPRINTFN(0, "DSPLIB_DEBUGPRINT  DSPLIB_sampleAndHold_d CP 2 status_opt %d\n", status_opt);

            /* One stream so the held values carry over: frame 0 cold, frames 1..numExecReps-2 warm (the last one is
             * reported, the earlier ones settle the caches and branch predictor), last frame write-back */
            if ((status_init == DSPLIB_SUCCESS) && (status_opt == DSPLIB_SUCCESS)) {
               TI_profile_start(TI_PROFILE_KERNEL_OPT);
               DSPLIB_asm(" MARK 2");
               status_opt = DSPLIB_sampleAndHold_exec(handle, pIn, pTrig, pOut, pScratch);
               DSPLIB_asm(" MARK 3");
               TI_profile_stop();
            }

            for (execRepCount = 1; (execRepCount < (numExecReps - 1)) && (status_opt == DSPLIB_SUCCESS);
                 execRepCount++) {
               void *pInFrame   = (uint8_t *) pIn + execRepCount * inFrameBytes;
               void *pTrigFrame = (uint8_t *) pTrig + execRepCount * trigFrameBytes;
               void *pOutFrame  = (uint8_t *) pOut + execRepCount * outFrameBytes;

               TI_profile_clear_cycle_count_single(TI_PROFILE_KERNEL_OPT_WARM);
               TI_profile_start(TI_PROFILE_KERNEL_OPT_WARM);
               DSPLIB_asm(" MARK 4");
               status_opt = DSPLIB_sampleAndHold_exec(handle, pInFrame, pTrigFrame, pOutFrame, pScratch);
               DSPLIB_asm(" MARK 5");
               TI_profile_stop();
            }

            if ((numExecReps > 1) && (status_init == DSPLIB_SUCCESS) && (status_opt == DSPLIB_SUCCESS)) {
               uint32_t k;
               // get output to L1D
               int16_t outSum   = 0;
               int8_t *pOutTemp = (int8_t *) pOut; // treat output as bytes to be data type agnostic
               for (k = 0; k < bufParamsOut.dim_x; k++) {
                  outSum += *pOutTemp;
                  pOutTemp++;
               }

               // dummy store of outSum to insure that the compiler does not remove it.
               volatileSum = outSum;

               void *pInFrame   = (uint8_t *) pIn + (numExecReps - 1) * inFrameBytes;
               void *pTrigFrame = (uint8_t *) pTrig + (numExecReps - 1) * trigFrameBytes;
               void *pOutFrame  = (uint8_t *) pOut + (numExecReps - 1) * outFrameBytes;

               TI_profile_start(TI_PROFILE_KERNEL_OPT_WARMWRB);
               DSPLIB_asm(" MARK 6");
               status_opt = DSPLIB_sampleAndHold_exec(handle, pInFrame, pTrigFrame, pOutFrame, pScratch);
               DSPLIB_asm(" MARK 7");
               TI_profile_stop();
            }

            /* the estimate is for the optimized init, before the _cn init below resets it */
            DSPLIB_sampleAndHold_perfEst(handle, &archCycles, &estCycles);

            /* Test _cn kernel, init clears the held values advanced by the optimized runs */
            kerInitArgs.funcStyle = DSPLIB_FUNCTION_NATC;

            DSPLIB_DEBUGPRINTFN(0, "DSPLIB_DEBUGPRINT  DSPLIB_sampleAndHold_d CP 4 status_opt %d\n", status_opt);

            status_nat = DSPLIB_sampleAndHold_init(handle, pBufIn, pBufTrig, pBufOut, &kerInitArgs);

            if (status_nat == DSPLIB_SUCCESS) {
               for (execRepCount = 0; execRepCount < numExecReps; execRepCount++) {
                  void *pInFrame   = (uint8_t *) pIn + execRepCount * inFrameBytes;
                  void *pTrigFrame = (uint8_t *) pTrig + execRepCount * trigFrameBytes;
                  void *pOutFrame  = (uint8_t *) pOutCn + execRepCount * outFrameBytes;
                  TI_profile_start(TI_PROFILE_KERNEL_CN);
                  DSPLIB_asm(" MARK 8");
                  status_nat = DSPLIB_sampleAndHold_exec(handle, pInFrame, pTrigFrame, pOutFrame, pScratch);
                  DSPLIB_asm(" MARK 9");
                  TI_profile_stop();

                  if (status_nat != DSPLIB_SUCCESS) {
                     break;
                  }
               }
            }

            DSPLIB_DEBUGPRINTFN(0, "DSPLIB_DEBUGPRINT  DSPLIB_sampleAndHold_d CP 6 status_nat %d\n", status_nat);

            status_nat_vs_opt = TI_compare_mem_2D((void *) pOut, (void *) pOutCn, 0, 0, bufParamsOut.dim_x, inRows,
                                                  bufParamsOut.stride_y, eleSize);

            comparisonDone = 1;

            if (currPrm.staticOut != NULL) {
               void    *pRef     = currPrm.staticOut;
               uint32_t outCols  = bufParamsOut.dim_x;
               uint32_t outPitch = bufParamsOut.stride_y;
               int32_t  cmpRef;

               cmpRef = TI_compare_mem_2DDualStride(pOutCn, pRef, 0, 0, outCols, inRows, outPitch, refPitch, eleSize);

               status_ref_vs_opt = cmpRef;

               comparisonDone = 1;
            }
            else {
               /* Set to pass since it wasn't supposed to run. */
               status_ref_vs_opt = TI_TEST_KERNEL_PASS;
            }

            DSPLIB_DEBUGPRINTFN(0,
                                "DSPLIB_DEBUGPRINT  DSPLIB_sampleAndHold_d CP 8 status_nat_vs_opt %d "
                                "status_ref_vs_opt %d status_init %d status_opt %d status_nat %d\n",
                                status_nat_vs_opt, status_ref_vs_opt, status_init, status_opt, status_nat);

            /* Set the 'fail' flag based on test vector comparison results */
            currentTestFail = currentTestFail || (status_nat_vs_opt == TI_TEST_KERNEL_FAIL);
            currentTestFail = currentTestFail || (status_ref_vs_opt == TI_TEST_KERNEL_FAIL);
            currentTestFail = currentTestFail || (status_init != DSPLIB_SUCCESS);
            currentTestFail = currentTestFail || (status_opt != DSPLIB_SUCCESS);
            currentTestFail = currentTestFail || (status_nat != DSPLIB_SUCCESS);
            currentTestFail = currentTestFail || (comparisonDone == 0);

            fail = ((fail == 1) || (currentTestFail == 1)) ? 1 : 0;

            DSPLIB_DEBUGPRINTFN(0, "DSPLIB_DEBUGPRINT  DSPLIB_sampleAndHold_d CP 9 fail %d\n", fail);

            pProfile[3 * tpi]     = (int32_t) TI_profile_get_cycles(TI_PROFILE_KERNEL_OPT);
            pProfile[3 * tpi + 1] = (int32_t) TI_profile_get_cycles(TI_PROFILE_KERNEL_OPT_WARM);
            pProfile[3 * tpi + 2] = (int32_t) TI_profile_get_cycles(TI_PROFILE_KERNEL_OPT_WARMWRB);

            sprintf(desc,
                    "%s generated input | isInterleave = %d, inSamples = %d, inChannels = %d, trigSamples = %d, "
                    "trigChannels = %d",
                    testPatternString, currPrm.isInterleave, currPrm.inSamples, currPrm.inChannels, currPrm.trigSamples,
                    currPrm.trigChannels);

            // write to CSV, must happen prior to write to screen because
            // TI_profile_formula_add clears values in counters
            fprintf(fpOutputCSV, "%d, %d, %d, %d, %d, %d, %d, %d, %ld, %ld, %d, %d\n", currPrm.testID, eleSize * 8,
                    currPrm.isInterleave, currPrm.inSamples, currPrm.inChannels, currPrm.trigSamples,
                    currPrm.trigChannels, numExecReps, estCycles, archCycles, pProfile[3 * tpi + 1], !currentTestFail);

            TI_profile_add_test(testNum++, (currPrm.inSamples * currPrm.inChannels), archCycles, estCycles,
                                currentTestFail, desc);
         }
         else {
            sprintf(desc, "%s data does not fit in memory | inSamples = %d, inChannels = %d", testPatternString,
                    currPrm.inSamples, currPrm.inChannels);
            TI_profile_skip_test(desc);

            // clear the counters between runs; normally handled by TI_profile_add_test
            TI_profile_clear_run_stats();

         } // end of memory allocation successful?

         /* Free buffers for each test vector */
         if (currPrm.outputDataLocation == DSPLIB_TEST_OUTPUT_HEAP) {
            free(pOutCn);
            TI_align_free(pOut);
         }
         else if (currPrm.outputDataLocation == DSPLIB_TEST_OUTPUT_MSMC) {
#if defined(__C7504__) || defined(__C7524__)
            TI_align_free(pOut);
#endif
         }
         else {
#if defined(__C7504__) || defined(__C7524__)
            TI_align_free(pOut);
#endif
         }
         TI_align_free(pIn);
         TI_align_free(pTrig);
         if (pScratch) {
            TI_align_free(pScratch);
         }
         free(handle);

      } // end repetitions
   }    // end idat test cases

   /* Close results CSV */
   fclose(fpOutputCSV);

   return fail;
}

int test_main(uint32_t *pProfile)
{
#if !defined(_HOST_BUILD)
   if (TI_cache_init()) {
      TI_memError("DSPLIB_sampleAndHold");
      return 1;
   }
   else
#else
   printf("_HOST_BUILD is defined.\n");
#endif
   {
      return DSPLIB_sampleAndHold_d(&pProfile[0], 0);
   }
}

/* Checks init_checkParams for both function styles against one expected status */
static int32_t sampleAndHold_checkInit(DSPLIB_kernelHandle            handle,
                                       DSPLIB_bufParams2D_t          *pIn,
                                       DSPLIB_bufParams2D_t          *pTrig,
                                       DSPLIB_bufParams2D_t          *pOut,
                                       DSPLIB_sampleAndHold_InitArgs *pArgs,
                                       DSPLIB_STATUS                  expected)
{
   DSPLIB_STATUS status_nat, status_opt;

   pArgs->funcStyle = DSPLIB_FUNCTION_NATC;
   status_nat       = DSPLIB_sampleAndHold_init_checkParams(handle, pIn, pTrig, pOut, pArgs);
   pArgs->funcStyle = DSPLIB_FUNCTION_OPTIMIZED;
   status_opt       = DSPLIB_sampleAndHold_init_checkParams(handle, pIn, pTrig, pOut, pArgs);

   return ((status_nat != expected) || (status_opt != expected)) ? 1 : 0;
}

int coverage_test_main()
{
   int32_t                       testNum         = 1000;
   int32_t                       currentTestFail = 0;
   DSPLIB_sampleAndHold_InitArgs kerInitArgs;

   int32_t inSamples  = 16;
   int32_t inChannels = 16;

   kerInitArgs.isInterleave = 0;
   kerInitArgs.numChannels  = inChannels;

   int32_t handleSize = DSPLIB_sampleAndHold_getHandleSize(&kerInitArgs);
   // zeroed: exec_checkParams reads the handle before any init succeeds (case 1009)
   DSPLIB_kernelHandle handle = calloc(1, handleSize);

   if (handle == NULL) {
      printf("Failed to allocate kernel handle\n");
      return 1;
   }

   DSPLIB_STATUS status_nat;
   DSPLIB_STATUS status_opt;

   DSPLIB_bufParams2D_t bufParamsIn, bufParamsTrig, bufParamsOut;

   int fail = 0;

   bufParamsIn.data_type = DSPLIB_INT32;
   bufParamsIn.dim_x     = inSamples;
   bufParamsIn.dim_y     = inChannels;
   bufParamsIn.stride_y  = bufParamsIn.dim_x * DSPLIB_sizeof(bufParamsIn.data_type);

   bufParamsTrig.data_type = DSPLIB_INT32;
   bufParamsTrig.dim_x     = inSamples;
   bufParamsTrig.dim_y     = 1;
   bufParamsTrig.stride_y  = bufParamsTrig.dim_x * sizeof(int32_t);

   bufParamsOut = bufParamsIn;

   DSPLIB_bufParams2D_t           bufParamsInTemp, bufParamsTrigTemp, bufParamsOutTemp;
   DSPLIB_sampleAndHold_InitArgs  kerInitArgsTemp;
   DSPLIB_bufParams2D_t          *pIn   = &bufParamsInTemp;
   DSPLIB_bufParams2D_t          *pTrig = &bufParamsTrigTemp;
   DSPLIB_bufParams2D_t          *pOut  = &bufParamsOutTemp;
   DSPLIB_sampleAndHold_InitArgs *pArgs = &kerInitArgsTemp;

   while (testNum <= 1012) {

      bufParamsInTemp   = bufParamsIn;
      bufParamsTrigTemp = bufParamsTrig;
      bufParamsOutTemp  = bufParamsOut;
      kerInitArgsTemp   = kerInitArgs;

      switch (testNum) {
      case 1000: // NULL handle and NULL trigger buffer parameters
         currentTestFail = sampleAndHold_checkInit(NULL, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_NULL_POINTER);
         currentTestFail |= sampleAndHold_checkInit(handle, pIn, NULL, pOut, pArgs, DSPLIB_ERR_NULL_POINTER);
         break;
      case 1001: // input and output type mismatch
         bufParamsOutTemp.data_type = DSPLIB_UINT32;
         currentTestFail            = sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_INVALID_TYPE);
         break;
      case 1002: // trigger is not an integer of the data width
         bufParamsTrigTemp.data_type = DSPLIB_FLOAT32;
         currentTestFail = sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_INVALID_TYPE);
         bufParamsTrigTemp.data_type = DSPLIB_INT16;
         currentTestFail |= sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_INVALID_TYPE);
         bufParamsTrigTemp.data_type = DSPLIB_UINT64;
         currentTestFail |= sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_INVALID_TYPE);
         break;
      case 1003: // unsupported data type
         bufParamsInTemp.data_type  = 99;
         bufParamsOutTemp.data_type = 99;
         currentTestFail            = sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_INVALID_TYPE);
         break;
      case 1004: // invalid isInterleave flag
         kerInitArgsTemp.isInterleave = 2;
         currentTestFail = sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_INVALID_VALUE);
         break;
      case 1005: // input and output dimension mismatch
         bufParamsOutTemp.dim_x = bufParamsIn.dim_x + 1;
         currentTestFail = sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_INVALID_DIMENSION);
         break;
      case 1006: // trigger channels and samples that are neither 1 nor the input size, in both layouts
         bufParamsTrigTemp.dim_y = 2;
         currentTestFail = sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_INVALID_DIMENSION);
         bufParamsTrigTemp.dim_y = 1;
         bufParamsTrigTemp.dim_x = 2;
         currentTestFail |= sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_INVALID_DIMENSION);
         kerInitArgsTemp.isInterleave = 1;
         bufParamsTrigTemp.dim_x      = 1;
         bufParamsTrigTemp.dim_y      = 3;
         currentTestFail |= sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_INVALID_DIMENSION);
         break;
      case 1007: // more channels than the held values sized in the handle
         bufParamsInTemp.dim_y  = bufParamsIn.dim_y + 1;
         bufParamsOutTemp.dim_y = bufParamsIn.dim_y + 1;
         currentTestFail = sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_INVALID_DIMENSION);
         break;
      case 1008: // zero samples
         bufParamsInTemp.dim_x  = 0;
         bufParamsOutTemp.dim_x = 0;
         currentTestFail = sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_INVALID_DIMENSION);
         break;
      case 1009: // NULL pointer in exec_checkParams, and a valid call
      {
         int32_t dummy[4] = {0};
         status_nat       = DSPLIB_sampleAndHold_exec_checkParams(handle, dummy, NULL, dummy, dummy);
         status_opt       = DSPLIB_sampleAndHold_exec_checkParams(handle, dummy, dummy, dummy, dummy);

         currentTestFail = ((status_nat != DSPLIB_ERR_NULL_POINTER) || (status_opt != DSPLIB_SUCCESS));
      } break;
      case 1010: // unsupported data type passed to init directly
         bufParamsInTemp.data_type = 99;
         kerInitArgsTemp.funcStyle = DSPLIB_FUNCTION_NATC;
         status_nat                = DSPLIB_sampleAndHold_init(handle, pIn, pTrig, pOut, pArgs);
         kerInitArgsTemp.funcStyle = DSPLIB_FUNCTION_OPTIMIZED;
         status_opt                = DSPLIB_sampleAndHold_init(handle, pIn, pTrig, pOut, pArgs);

         currentTestFail = ((status_nat != DSPLIB_ERR_INVALID_TYPE) || (status_opt != DSPLIB_ERR_INVALID_TYPE));
         break;
      case 1011: // the held value carries over to the next call and init clears it
      {
         int32_t in[16 * 16], out[16 * 16], trigOn[16], trigOff[16];
         // on the heap: on the stack it overflows the 16 kB target stack together with main's profile buffer
         int32_t *scratch = (int32_t *) malloc(2 * 16 * 16 * sizeof(int32_t));
         int32_t  i, style;
         int8_t   styles[2] = {DSPLIB_FUNCTION_NATC, DSPLIB_FUNCTION_OPTIMIZED};
         uint32_t lastCol   = inSamples - 1;

         for (i = 0; i < inSamples * inChannels; i++) {
            in[i] = i + 1;
         }
         for (i = 0; i < inSamples; i++) {
            trigOn[i]  = -1;
            trigOff[i] = 0;
         }

         currentTestFail = (scratch == NULL);
         for (style = 0; (style < 2) && (scratch != NULL); style++) {
            kerInitArgsTemp.funcStyle = styles[style];
            DSPLIB_sampleAndHold_init(handle, pIn, pTrig, pOut, pArgs);
            DSPLIB_sampleAndHold_exec(handle, in, trigOn, out, scratch);
            DSPLIB_sampleAndHold_exec(handle, in, trigOff, out, scratch);
            // channel 1 holds its last tracked sample through the whole second call
            currentTestFail |= (out[inSamples] != in[inSamples + lastCol]);
            currentTestFail |= (out[inSamples + lastCol] != in[inSamples + lastCol]);

            DSPLIB_sampleAndHold_init(handle, pIn, pTrig, pOut, pArgs);
            DSPLIB_sampleAndHold_exec(handle, in, trigOff, out, scratch);
            currentTestFail |= (out[inSamples] != 0);
         }
         free(scratch);
      } break;
      case 1012:
         bufParamsInTemp.stride_y = bufParamsIn.stride_y - 1;
         currentTestFail = sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_INVALID_DIMENSION);
         bufParamsInTemp.stride_y  = bufParamsIn.stride_y;
         bufParamsOutTemp.stride_y = bufParamsOut.stride_y - 1;
         currentTestFail |= sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_INVALID_DIMENSION);
         bufParamsOutTemp.stride_y  = bufParamsOut.stride_y;
         bufParamsTrigTemp.stride_y = 0;
         currentTestFail |= sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_SUCCESS);
         bufParamsTrigTemp.dim_y = inChannels;
         currentTestFail |= sampleAndHold_checkInit(handle, pIn, pTrig, pOut, pArgs, DSPLIB_ERR_INVALID_DIMENSION);
         break;

      default:
         break;
      }

      fail = ((fail == 1) || (currentTestFail == 1)) ? 1 : 0;

      sprintf(desc, "%s", "COVERAGE TEST");
      TI_profile_add_test(testNum++, 0, 0, 0, currentTestFail, desc);
   }

   free(handle);

#if defined(ENABLE_LDRA_COVERAGE)
   /* For every call of DSPLIB_sampleAndHold_getHandleSize() the execution history is pushed
      as this function is the anchor point for LDRA in .cpp kernel files.
      Therefore calling DSPLIB_sampleAndHold_getHandleSize() to push the execution history
      at the end of coverage test cases. */
   int32_t handleSize_LDRA = DSPLIB_sampleAndHold_getHandleSize(&kerInitArgs);
   printf("!!! Pushing final execution history. handleSize_LDRA: %d\n", handleSize_LDRA);
#endif

   return fail;
}

/* Main call for individual test projects */
#if !defined(__ONESHOTTEST)
int main()
{
   int test_fail = 1, cov_fail = 1;

   uint32_t profile[1024 * 3];

   DSPLIB_TEST_init();

   test_fail = test_main(&profile[0]);
   cov_fail  = coverage_test_main();

#if !defined(NO_PRINTF)
   if ((test_fail == 0) && (cov_fail == 0))
      printf("All Test Pass!\n");
   else
      printf("Test Fail!\n");

   int i;
   for (i = 0; i < test_cases; i++) {
      printf("Test %4d: Cold Cycles = %8d, Warm Cycles = %8d, Warm Cycles WRB = %8d\n", i, profile[3 * i],
             profile[3 * i + 1], profile[3 * i + 2]);
   }
#endif

   return test_fail && cov_fail;
}
#endif
