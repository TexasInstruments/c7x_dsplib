// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include <dsplib.h>
#include <stddef.h>

// include test infrastructure provided by DSPLIB
#include "../common/DSPLIB_test.h"

// include test data for this kernel
#include "DSPLIB_multiplier_idat.h"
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

int DSPLIB_multiplier_d(uint32_t *pProfile, uint8_t LevelOfFeedback)
{
   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Entering function");

   int32_t               tpi;
   int32_t               currentTestFail;
   int32_t               fail = 0;
   uint32_t              repCount;
   uint32_t              numReps;
   uint8_t               isInterleave;
   DSPLIB_bufParams2D_t *bufParamsInX = NULL; // Array for input buffer parameters
   DSPLIB_bufParams2D_t  bufParamsOut;
   uint64_t              archCycles = 0;
   uint64_t              estCycles  = 0;

   uint32_t testNum;
   uint32_t comparisonDone = 0;

   DSPLIB_multiplier_testParams_t *prm;
   DSPLIB_multiplier_testParams_t  currPrm;
   DSPLIB_multiplier_getTestParams(&prm, &test_cases);

   DSPLIB_multiplier_InitArgs kerInitArgs;

   TI_profile_init("DSPLIB_multiplier");
   // file IO for Loki benchmarking
   FILE *fpOutputCSV = fopen("DSPLIB_multiplier.csv", "w+");
   fprintf(fpOutputCSV, "Test ID, Bit Width, isInterleave, reduceRows, numCols, numInputs, outRows, "
                        "EVM cycles,estCycles, Pass/Fail\n");

   for (tpi = 0; tpi < test_cases; tpi++) {
      numReps                  = prm[tpi].numReps;
      testNum                  = prm[tpi].testID;
      currPrm                  = prm[tpi];
      isInterleave             = prm[tpi].isInterleave;
      kerInitArgs.numInputs    = currPrm.numInputs;
      kerInitArgs.reduceRows   = currPrm.reduceRows;
      kerInitArgs.isInterleave = currPrm.isInterleave;

      int32_t             handleSize = DSPLIB_multiplier_getHandleSize(&kerInitArgs);
      DSPLIB_kernelHandle handle     = malloc(handleSize);
      // Allocate array of bufParams for each input
      if (currPrm.numInputs > 0) {
         bufParamsInX = (DSPLIB_bufParams2D_t *) malloc(currPrm.numInputs * sizeof(DSPLIB_bufParams2D_t));
         if (bufParamsInX == NULL) {
            DSPLIB_DEBUGPRINTFN(0, "%s\n", "Memory allocation failed for bufParamsInX");
            fail = 1;
            free(handle);
            break;
         }
      }

      for (repCount = 0; repCount < numReps; repCount++) {
         DSPLIB_DEBUGPRINTFN(0, "Current TestID: %d Current Repetition: %d\n", currPrm.testID, repCount + 1);

         int32_t       status_nat_vs_opt = TI_TEST_KERNEL_FAIL;
         int32_t       status_ref_vs_opt = TI_TEST_KERNEL_FAIL;
         DSPLIB_STATUS status_init       = DSPLIB_SUCCESS;
         DSPLIB_STATUS status_opt        = DSPLIB_SUCCESS;
         DSPLIB_STATUS status_nat        = DSPLIB_SUCCESS;
         archCycles                      = 0;
         estCycles                       = 0;

         currentTestFail = 0;

         /* Column-major: dim_x = rows, dim_y = columns. Row-major: dim_x = columns, dim_y = rows.
          * The stride is the packed row size plus rowPadding elements. */
         uint32_t i = 0;
         for (i = 0; i < currPrm.numInputs; i++) {
            /* the first input of a column vector * matrix product has a single column */
            uint32_t inCols           = ((i == 0) && (currPrm.colVector != 0)) ? 1 : currPrm.numCols;
            bufParamsInX[i].data_type = currPrm.dataType;
            if (isInterleave == 1) {
               bufParamsInX[i].dim_x = currPrm.inRows[i];
               bufParamsInX[i].dim_y = inCols;
            }
            else {
               bufParamsInX[i].dim_x = inCols;
               bufParamsInX[i].dim_y = currPrm.inRows[i];
            }
            bufParamsInX[i].stride_y =
                (bufParamsInX[i].dim_x + currPrm.rowPadding) * DSPLIB_sizeof(bufParamsInX[i].data_type);
         }

         bufParamsOut.data_type = currPrm.dataType;
         if (isInterleave == 1) {
            bufParamsOut.dim_x = currPrm.outRows;
            bufParamsOut.dim_y = currPrm.numCols;
         }
         else {
            bufParamsOut.dim_x = currPrm.numCols;
            bufParamsOut.dim_y = currPrm.outRows;
         }
         bufParamsOut.stride_y = (bufParamsOut.dim_x + currPrm.rowPadding) * DSPLIB_sizeof(bufParamsOut.data_type);

         // Allocate array of input buffers
         void **pInX = NULL;
         if (currPrm.numInputs > 0) {
            pInX = (void **) malloc(currPrm.numInputs * sizeof(void *));
         }
         /* Buffers are sized exactly (dim_y * stride_y) so that a read past the last row or column is caught */
         for (i = 0; i < currPrm.numInputs; i++) {
            uint32_t inp0SizeBytes = bufParamsInX[i].dim_y * bufParamsInX[i].stride_y;
            pInX[i]                = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, inp0SizeBytes);
            memset(pInX[i], 0, inp0SizeBytes);
         }
         uint32_t outSizeBytes = bufParamsOut.dim_y * bufParamsOut.stride_y;

         void *pOut, *pOutCn;
         if (currPrm.outputDataLocation == DSPLIB_TEST_OUTPUT_HEAP) {
            pOut   = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, outSizeBytes);
            pOutCn = (void *) malloc(outSizeBytes);
         }
         else if (currPrm.outputDataLocation == DSPLIB_TEST_OUTPUT_MSMC) {
#if defined(__C7504__) || defined(__C7524__)
            pOut = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, outSizeBytes);
#else
            pOut = (void *) msmcBuffer;
#endif
            pOutCn = (void *) ddrBuffer;
         }
         else {
#if defined(__C7504__) || defined(__C7524__)
            pOut = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, outSizeBytes);
#else
            pOut = (void *) msmcBuffer;
#endif
            pOutCn = (void *) ddrBuffer;
         }
         memset(pOut, 0, outSizeBytes);
         memset(pOutCn, 0, outSizeBytes);

         DSPLIB_DEBUGPRINTFN(0, "pInX: %p pOut: %p pOutCn: %p\n", pInX, pOut, pOutCn);

         /* Only run the test if the buffer allocations fit in the heap */
         if (pInX && pOut && pOutCn) {

            if (currPrm.dataType == DSPLIB_FLOAT32 || currPrm.dataType == DSPLIB_FLOAT64) {

               for (i = 0; i < currPrm.numInputs; i++) {
                  void *pStaticIn = (currPrm.staticIn != NULL) ? currPrm.staticIn[i] : NULL;
                  TI_fillBuffer_float(currPrm.testPattern, 0, pInX[i], pStaticIn, bufParamsInX[i].dim_x,
                                      bufParamsInX[i].dim_y, bufParamsInX[i].stride_y, DSPLIB_sizeof(currPrm.dataType),
                                      testPatternString);
               }
            }

            status_init = DSPLIB_multiplier_init_checkParams(handle, bufParamsInX, &bufParamsOut, &kerInitArgs);

            DSPLIB_DEBUGPRINTFN(0, "DSPLIB_DEBUGPRINT  DSPLIB_multiplier_d CP 1 status_init %d\n", status_init);
            if (status_init == DSPLIB_SUCCESS) {
               TI_profile_start(TI_PROFILE_KERNEL_INIT);
               DSPLIB_asm(" MARK 0");
               kerInitArgs.funcStyle = DSPLIB_FUNCTION_OPTIMIZED;
               status_init           = DSPLIB_multiplier_init(handle, bufParamsInX, &bufParamsOut, &kerInitArgs);
               DSPLIB_asm(" MARK 1");
               TI_profile_stop();
            }
            DSPLIB_DEBUGPRINTFN(0, "DSPLIB_DEBUGPRINT  DSPLIB_multiplier_d CP 2 status_init %d\n", status_init);

            status_opt = DSPLIB_multiplier_exec_checkParams(handle, (const void **) pInX, pOut);

            if (status_opt == DSPLIB_SUCCESS) {
               TI_profile_start(TI_PROFILE_KERNEL_OPT);
               DSPLIB_asm(" MARK 2");
               status_opt = DSPLIB_multiplier_exec(handle, pInX, pOut);
               DSPLIB_asm(" MARK 3");
               TI_profile_stop();
            }
#if !defined(__C7X_HOSTEM__)
            /* The following for loop is to call kernel repeatedly so as to
             * train the branch predictor                                   */
            uint32_t k;
            for (k = 0; k < 4; k++) {
               // run warm instruction cache test
               TI_profile_clear_cycle_count_single(TI_PROFILE_KERNEL_OPT_WARM);
               TI_profile_start(TI_PROFILE_KERNEL_OPT_WARM);
               DSPLIB_asm(" MARK 4");
               status_opt = DSPLIB_multiplier_exec(handle, pInX, pOut);
               DSPLIB_asm(" MARK 5");
               TI_profile_stop();
            }
            // get output to L1D
            int16_t outSum   = 0;
            int8_t *pOutTemp = (int8_t *) pOut; // treat output as bytes to be data type agnostic
            for (k = 0; k < bufParamsOut.dim_x; k++) {
               outSum += *pOutTemp;
               pOutTemp++;
            }

            // dummy store of outSum to insure that the compiler does not remove it.
            volatileSum = outSum;

            // run warm instruction cache test
            TI_profile_start(TI_PROFILE_KERNEL_OPT_WARMWRB);

            DSPLIB_asm(" MARK 6");
            status_opt = DSPLIB_multiplier_exec(handle, pInX, pOut);
            DSPLIB_asm(" MARK 7");
            TI_profile_stop();

#endif // #if !defined(__C7X_HOSTEM__)
            /* Test _cn kernel */
            kerInitArgs.funcStyle = DSPLIB_FUNCTION_NATC;

            // initialize the kernel to use the natural C variant
            DSPLIB_multiplier_init(handle, bufParamsInX, &bufParamsOut, &kerInitArgs);

            TI_profile_start(TI_PROFILE_KERNEL_CN);
            DSPLIB_asm(" MARK 8");
            status_nat = DSPLIB_multiplier_exec(handle, pInX, pOutCn);
            DSPLIB_asm(" MARK 9");
            TI_profile_stop();

            DSPLIB_DEBUGPRINTFN(0, "DSPLIB_DEBUGPRINT  DSPLIB_multiplier_d CP 6 status_nat %d\n", status_nat);

            if (currPrm.dataType == DSPLIB_FLOAT32 || currPrm.dataType == DSPLIB_FLOAT64) {
               status_nat_vs_opt =
                   TI_compare_mem_2D_float((void *) pOut, (void *) pOutCn, 0, (double) powf(2, -10), bufParamsOut.dim_x,
                                           bufParamsOut.dim_y, bufParamsOut.stride_y, DSPLIB_sizeof(currPrm.dataType));
            }
            else {
               // TBD
            }

            comparisonDone = 1;

            if (currPrm.staticOut != NULL) {
               if (currPrm.dataType == DSPLIB_FLOAT32 || currPrm.dataType == DSPLIB_FLOAT64) {
                  /* the reference output is stored packed, the kernel output uses the padded stride */
                  status_ref_vs_opt = TI_compare_mem_2DDualStride_float(
                      (void *) pOut, (void *) currPrm.staticOut, 0, (double) powf(2, -10), bufParamsOut.dim_x,
                      bufParamsOut.dim_y, bufParamsOut.stride_y, bufParamsOut.dim_x * DSPLIB_sizeof(currPrm.dataType),
                      DSPLIB_sizeof(currPrm.dataType));
               }
               else {
               }

               comparisonDone = 1;
            }
            else {
               /* Set to pass since it wasn't supposed to run. */
               status_ref_vs_opt = TI_TEST_KERNEL_PASS;
            }
            DSPLIB_DEBUGPRINTFN(0,
                                "DSPLIB_DEBUGPRINT  DSPLIB_multiplier_d CP 8 status_nat_vs_opt %d "
                                "status_ref_vs_opt %d status_init %d status_opt %d status_nat %d\n",
                                status_nat_vs_opt, status_ref_vs_opt, status_init, status_opt, status_nat);

            /* Set the 'fail' flag based on test vector comparison results */
            currentTestFail =
                ((status_nat_vs_opt == TI_TEST_KERNEL_FAIL) || (status_ref_vs_opt == TI_TEST_KERNEL_FAIL) ||
                 (status_init != DSPLIB_SUCCESS) || (status_opt != DSPLIB_SUCCESS) || (status_nat != DSPLIB_SUCCESS) ||
                 (comparisonDone == 0) || (currentTestFail == 1))
                    ? 1
                    : 0;
            fail = ((fail == 1) || (currentTestFail == 1)) ? 1 : 0;

            pProfile[3 * tpi]     = (int32_t) TI_profile_get_cycles(TI_PROFILE_KERNEL_OPT);
            pProfile[3 * tpi + 1] = (int32_t) TI_profile_get_cycles(TI_PROFILE_KERNEL_OPT_WARM);
            pProfile[3 * tpi + 2] = (int32_t) TI_profile_get_cycles(TI_PROFILE_KERNEL_OPT_WARMWRB);

            sprintf(desc, "%s generated input | numCols = %d, numInputs = %d, outRows = %d", testPatternString,
                    currPrm.numCols, currPrm.numInputs, currPrm.outRows);
            // write to CSV, must happen prior to write to screen because
            // TI_profile_formula_add clears values in counters
            DSPLIB_multiplier_perfEst(handle, &archCycles, &estCycles);
            fprintf(fpOutputCSV, "%d, %d, %d, %d, %d, %d, %d, %d, %ld, %d\n", currPrm.testID,
                    DSPLIB_sizeof(currPrm.dataType) * 8, isInterleave, currPrm.reduceRows, currPrm.numCols,
                    currPrm.numInputs, currPrm.outRows, pProfile[3 * tpi + 1], estCycles, !currentTestFail);

            TI_profile_add_test(testNum++, (currPrm.numCols * currPrm.outRows), archCycles, estCycles, currentTestFail,
                                desc);
         }
         else {
            sprintf(desc, "%s data does not fit in memory | numCols = %d, outRows = %d", testPatternString,
                    currPrm.numCols, currPrm.outRows);
            TI_profile_skip_test(desc);

            // clear the counters between runs
            TI_profile_clear_run_stats();
         }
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
         if (pInX) {
            for (i = 0; i < currPrm.numInputs; i++) {
               if (pInX[i])
                  TI_align_free(pInX[i]);
            }
            free(pInX);
         }

      } // end repetitions
      if (bufParamsInX)
         free(bufParamsInX);
      free(handle);
   } // end idat test cases

   /* Close results CSV */
   fclose(fpOutputCSV);

   return fail;
}

int test_main(uint32_t *pProfile)
{
#if !defined(_HOST_BUILD)
   if (TI_cache_init()) {
      TI_memError("DSPLIB_multiplier");
      return 1;
   }
   else
#else
   printf("_HOST_BUILD is defined.\n");
#endif
   {
      return DSPLIB_multiplier_d(&pProfile[0], 0);
   }
}

int coverage_test_main()
{
   int32_t                    testNum         = 1000;
   int32_t                    currentTestFail = 0;
   DSPLIB_multiplier_InitArgs kerInitArgs;

   memset(&kerInitArgs, 0, sizeof(DSPLIB_multiplier_InitArgs));
   kerInitArgs.numInputs    = 2;
   kerInitArgs.reduceRows   = 0;
   kerInitArgs.isInterleave = 0;

   int32_t             handleSize = DSPLIB_multiplier_getHandleSize(&kerInitArgs);
   DSPLIB_kernelHandle handle     = malloc(handleSize);

   DSPLIB_STATUS status_nat;
   DSPLIB_STATUS status_opt;

   DSPLIB_bufParams2D_t bufParamsIn[2];
   DSPLIB_bufParams2D_t bufParamsOut;

   int fail = 0;

   // Setup default valid parameters: two row-major 4 x 16 inputs, elementwise product
   int32_t numCols = 16;
   int32_t inRows  = 4;

   int32_t n;
   for (n = 0; n < 2; n++) {
      bufParamsIn[n].data_type = DSPLIB_FLOAT32;
      bufParamsIn[n].dim_x     = numCols;
      bufParamsIn[n].dim_y     = inRows;
      bufParamsIn[n].stride_y  = bufParamsIn[n].dim_x * DSPLIB_sizeof(bufParamsIn[n].data_type);
   }

   bufParamsOut.data_type = DSPLIB_FLOAT32;
   bufParamsOut.dim_x     = numCols;
   bufParamsOut.dim_y     = inRows;
   bufParamsOut.stride_y  = bufParamsOut.dim_x * DSPLIB_sizeof(bufParamsOut.data_type);

   // Temps for modification inside loop
   DSPLIB_bufParams2D_t       bufParamsInTemp[2];
   DSPLIB_bufParams2D_t       bufParamsOutTemp;
   DSPLIB_multiplier_InitArgs kerInitArgsTemp;

   while (testNum <= 1007) {

      // Reset temps to valid state
      bufParamsInTemp[0] = bufParamsIn[0];
      bufParamsInTemp[1] = bufParamsIn[1];
      bufParamsOutTemp   = bufParamsOut;
      kerInitArgsTemp    = kerInitArgs;

      DSPLIB_STATUS expected = DSPLIB_SUCCESS;

      switch (testNum) {
      case 1000:
         // Test Case: Null Pointer Check
         expected = DSPLIB_ERR_NULL_POINTER;
         break;

      case 1001:
         // Test Case: Invalid Data Type (Input)
         bufParamsInTemp[0].data_type = DSPLIB_UINT32; // Invalid type
         expected                     = DSPLIB_ERR_INVALID_TYPE;
         break;

      case 1002:
         // Test Case: Invalid Data Type (Output Mismatch)
         bufParamsOutTemp.data_type = DSPLIB_FLOAT64; // Mismatch with float inputs
         expected                   = DSPLIB_ERR_INVALID_TYPE;
         break;

      case 1003:
         // Test Case: No inputs
         kerInitArgsTemp.numInputs = 0;
         expected                  = DSPLIB_ERR_INVALID_VALUE;
         break;

      case 1004:
         // Test Case: Column count of an input differs from the output
         bufParamsInTemp[1].dim_x = numCols + 1;
         expected                 = DSPLIB_ERR_INVALID_DIMENSION;
         break;

      case 1005:
         // Test Case: Unequal row counts, neither reduction nor vector * matrix
         bufParamsInTemp[1].dim_y = inRows + 1;
         expected                 = DSPLIB_ERR_INVALID_DIMENSION;
         break;

      case 1006:
         // Test Case: Output row count does not match the operation
         bufParamsOutTemp.dim_y = inRows + 1;
         expected               = DSPLIB_ERR_INVALID_DIMENSION;
         break;

      case 1007:
         // Test Case: Reduction over rows needs a single output row
         kerInitArgsTemp.reduceRows = 1;
         expected                   = DSPLIB_ERR_INVALID_DIMENSION;
         break;

      default:
         break;
      }

      kerInitArgsTemp.funcStyle = DSPLIB_FUNCTION_NATC;
      status_nat                = DSPLIB_multiplier_init_checkParams((testNum == 1000) ? NULL : handle, bufParamsInTemp,
                                                                     &bufParamsOutTemp, &kerInitArgsTemp);

      kerInitArgsTemp.funcStyle = DSPLIB_FUNCTION_OPTIMIZED;
      status_opt                = DSPLIB_multiplier_init_checkParams((testNum == 1000) ? NULL : handle, bufParamsInTemp,
                                                                     &bufParamsOutTemp, &kerInitArgsTemp);

      currentTestFail = ((status_nat != expected) || (status_opt != expected));

      fail = ((fail == 1) || (currentTestFail == 1)) ? 1 : 0;

      sprintf(desc, "%s", "COVERAGE TEST");
      TI_profile_add_test(testNum++, 0, 0, 0, currentTestFail, desc);
   }

   // exec_checkParams: null handle, null output, null input pointer
   {
      DSPLIB_multiplier_InitArgs execArgs = kerInitArgs;
      execArgs.funcStyle                  = DSPLIB_FUNCTION_NATC;
      float dummy0[4]                     = {0};
      float dummy1[4]                     = {0};
      void *pInDummy[2]                   = {dummy0, dummy1};
      void *pInNull[2]                    = {dummy0, NULL};

      DSPLIB_multiplier_init(handle, bufParamsIn, &bufParamsOut, &execArgs);

      DSPLIB_STATUS s0 = DSPLIB_multiplier_exec_checkParams(NULL, (const void **) pInDummy, dummy0);
      DSPLIB_STATUS s1 = DSPLIB_multiplier_exec_checkParams(handle, NULL, dummy0);
      DSPLIB_STATUS s2 = DSPLIB_multiplier_exec_checkParams(handle, (const void **) pInDummy, NULL);
      DSPLIB_STATUS s3 = DSPLIB_multiplier_exec_checkParams(handle, (const void **) pInNull, dummy0);

      currentTestFail = ((s0 != DSPLIB_ERR_NULL_POINTER) || (s1 != DSPLIB_ERR_NULL_POINTER) ||
                         (s2 != DSPLIB_ERR_NULL_POINTER) || (s3 != DSPLIB_ERR_NULL_POINTER));
      fail            = ((fail == 1) || (currentTestFail == 1)) ? 1 : 0;

      sprintf(desc, "%s", "COVERAGE TEST");
      TI_profile_add_test(testNum++, 0, 0, 0, currentTestFail, desc);
   }

   // Free handle
   if (handle)
      free(handle);

#if defined(ENABLE_LDRA_COVERAGE)
   int32_t handleSize_LDRA = DSPLIB_multiplier_getHandleSize(&kerInitArgs);
   printf("!!! Pushing final execution history. handleSize_LDRA: %d\n", handleSize_LDRA);
#endif

   return fail;
}

/* Main call for multiplier test projects */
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
