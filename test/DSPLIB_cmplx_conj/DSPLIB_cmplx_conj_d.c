// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "../common/DSPLIB_test.h"
#include "DSPLIB_cmplx_conj_idat.h"
#include <dsplib.h>

#ifdef WIN32
#if defined(__C7504__) || defined(__C7524__)
int8_t l2auxBuffer[DSPLIB_L2_BUFFER_SIZE];
int8_t ddrBuffer[2048 * 1024];
#else
int8_t msmcBuffer[DSPLIB_L3_RESULTS_BUFFER_SIZE];
int8_t ddrBuffer[2048 * 1024];
#endif
#else
#if defined(__C7504__) || defined(__C7524__)
__attribute__((section(".l2sramaux"), aligned(64))) int8_t l2auxBuffer[DSPLIB_L2_BUFFER_SIZE];
__attribute__((section(".ddrData"), aligned(64))) int8_t   ddrBuffer[2048 * 1024];

#else
__attribute__((section(".msmcData"), aligned(64))) int8_t msmcBuffer[DSPLIB_L3_RESULTS_BUFFER_SIZE];
__attribute__((section(".ddrData"), aligned(64))) int8_t  ddrBuffer[2048 * 1024];

#endif
#endif // WIN32

int16_t volatile volatileSum = 0; // use volatile to keep compiler from removing this operation

int DSPLIB_cmplx_conj_d(uint32_t *pProfile, uint8_t LevelOfFeedback)
{
   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Entering function");

   int32_t              tpi;
   int32_t              currentTestFail;
   int32_t              fail = 0;
   uint32_t             repCount;
   uint32_t             numReps;
   DSPLIB_bufParams1D_t bufParamsIn, bufParamsOut;

   uint32_t testNum;

   DSPLIB_cmplx_conj_testParams_t *prm;
   DSPLIB_cmplx_conj_testParams_t  currPrm;
   DSPLIB_cmplx_conj_getTestParams(&prm, &test_cases);

   DSPLIB_cmplx_conj_InitArgs kerInitArgs;

   int32_t             handleSize = DSPLIB_cmplx_conj_getHandleSize(&kerInitArgs);
   DSPLIB_kernelHandle handle     = malloc(handleSize);

   TI_profile_init("DSPLIB_cmplx_conj");

   FILE *fpOutputCSV = fopen("DSPLIB_cmplx_conj.csv", "w+");
   fprintf(fpOutputCSV, "Test ID, Bit Width, Data size, Est cycles, Loki cycles, Pass/Fail\n");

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
         uint32_t      k;

         // detects tests that pass without any comparison having been done
         int32_t comparisonDone = 0;

         currentTestFail = 0;

         kerInitArgs.dataSize = currPrm.dataSize;

         bufParamsIn.data_type = currPrm.dataType;
         bufParamsIn.dim_x     = currPrm.dataSize;

         bufParamsOut.data_type = currPrm.outDataType;
         bufParamsOut.dim_x     = currPrm.dataSize;

         // inWidth and outWidth are the size of one component (re or im) of a complex element
         int32_t inWidth     = DSPLIB_sizeof(currPrm.dataType) / 2;
         int32_t outWidth    = DSPLIB_sizeof(currPrm.outDataType) / 2;
         int32_t isFloatData = ((currPrm.dataType == DSPLIB_CFLOAT32) || (currPrm.dataType == DSPLIB_CFLOAT64));

         void *pIn1 = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, 2 * bufParamsIn.dim_x * inWidth);

         void *pOut, *pOutCn;
         if (currPrm.outputDataLocation == DSPLIB_TEST_OUTPUT_HEAP) { // LCOV_EXCL_BR_LINE
            pOut   = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, 2 * bufParamsOut.dim_x * outWidth);
            pOutCn = (void *) malloc(2 * bufParamsOut.dim_x * outWidth);
         }
         // LCOV_EXCL_START
         else if (currPrm.outputDataLocation == DSPLIB_TEST_OUTPUT_MSMC) {
#if defined(__C7504__) || defined(__C7524__)
            pOut = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, 2 * bufParamsOut.dim_x * outWidth);
#else
            pOut = (void *) msmcBuffer;
#endif
            pOutCn = (void *) ddrBuffer;
         }
         else {
#if defined(__C7504__) || defined(__C7524__)
            pOut = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, 2 * bufParamsOut.dim_x * outWidth);
#else
            pOut = (void *) msmcBuffer;
#endif
            pOutCn = (void *) ddrBuffer;
         }
         // LCOV_EXCL_STOP
         // Only run the test if the buffer allocations fit in the heap
         if (pIn1 && pOut && pOutCn) { // LCOV_EXCL_BR_LINE
            if (isFloatData) {
               TI_fillBuffer_float(prm[tpi].testPattern, 0, pIn1, prm[tpi].staticIn0, 2 * bufParamsIn.dim_x, 1, 0,
                                   inWidth, testPatternString);
            }
            else {
               TI_fillBuffer(prm[tpi].testPattern, (uint8_t) 255, pIn1, prm[tpi].staticIn0, 2 * bufParamsIn.dim_x, 1, 0,
                             inWidth, testPatternString);
            }

            kerInitArgs.funcStyle = DSPLIB_FUNCTION_OPTIMIZED;
            status_init = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);

            if (status_init == DSPLIB_SUCCESS) { // LCOV_EXCL_BR_LINE
               TI_profile_start(TI_PROFILE_KERNEL_INIT);
               DSPLIB_asm(" MARK 0");
               kerInitArgs.funcStyle = DSPLIB_FUNCTION_OPTIMIZED;
               status_init           = DSPLIB_cmplx_conj_init(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
               DSPLIB_asm(" MARK 1");
               TI_profile_stop();
            }
            status_opt = DSPLIB_cmplx_conj_exec_checkParams(handle, pIn1, pOut);
            if (status_opt == DSPLIB_SUCCESS) { // LCOV_EXCL_BR_LINE
               TI_profile_start(TI_PROFILE_KERNEL_OPT);
               DSPLIB_asm(" MARK 2");
               status_opt = DSPLIB_cmplx_conj_exec(handle, pIn1, pOut);
               DSPLIB_asm(" MARK 3");
               TI_profile_stop();
            }

            // call the kernel repeatedly to train the branch predictor
            for (k = 0; k < (DSPLIB_NUM_WARM_REPS); k++) {
               // run warm instruction cache test
               TI_profile_clear_cycle_count_single(TI_PROFILE_KERNEL_OPT_WARM);
               TI_profile_start(TI_PROFILE_KERNEL_OPT_WARM);
               DSPLIB_asm(" MARK 4");
               status_opt = DSPLIB_cmplx_conj_exec(handle, pIn1, pOut);
               DSPLIB_asm(" MARK 5");
               TI_profile_stop();
            }

            // get output to L1D
            int16_t outSum   = 0;
            int8_t *pOutTemp = (int8_t *) pOut; // treat output as bytes to be data type agnostic
            for (k = 0; k < 2 * bufParamsOut.dim_x * outWidth; k++) {
               outSum += *pOutTemp;
               pOutTemp++;
            }

            // dummy store of outSum to insure that the compiler does not remove it.
            volatileSum = outSum;

            // run warm instruction cache test
            TI_profile_start(TI_PROFILE_KERNEL_OPT_WARMWRB);

            DSPLIB_asm(" MARK 6");
            status_opt = DSPLIB_cmplx_conj_exec(handle, pIn1, pOut);
            DSPLIB_asm(" MARK 7");
            TI_profile_stop();

            /* Test _cn kernel */
            kerInitArgs.funcStyle = DSPLIB_FUNCTION_NATC;
            status_init = DSPLIB_cmplx_conj_init(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
            TI_profile_start(TI_PROFILE_KERNEL_CN);
            DSPLIB_asm(" MARK 8");
            status_nat = DSPLIB_cmplx_conj_exec(handle, pIn1, pOutCn);
            DSPLIB_asm(" MARK 9");
            TI_profile_stop();
            // the conjugate is bit exact for every type: compare the raw elements
            status_nat_vs_opt =
                TI_compare_mem_2D((void *) pOut, (void *) pOutCn, 0, 0, 2 * bufParamsOut.dim_x, 1, 0, outWidth);

            comparisonDone = 1;
            if (currPrm.staticOut != NULL) {
               status_ref_vs_opt = TI_compare_mem_2D((void *) currPrm.staticOut, (void *) pOut, 0, 0,
                                                     2 * bufParamsOut.dim_x, 1, 0, outWidth);
            }
            else {
               status_ref_vs_opt = TI_TEST_KERNEL_PASS;
            }

            /* Set the 'fail' flag based on test vector comparison results */
            currentTestFail = ((status_nat_vs_opt == TI_TEST_KERNEL_FAIL) ||
                               (status_ref_vs_opt == TI_TEST_KERNEL_FAIL) || // LCOV_EXCL_BR_LINE
                               (status_init != DSPLIB_SUCCESS) || (status_opt != DSPLIB_SUCCESS) ||
                               (status_nat != DSPLIB_SUCCESS) ||                // LCOV_EXCL_BR_LINE
                               (comparisonDone == 0) || (currentTestFail == 1)) // LCOV_EXCL_BR_LINE
                                  ? 1                                           // LCOV_EXCL_BR_LINE
                                  : 0;

            fail = ((fail == 1) || (currentTestFail == 1)) ? 1 : 0; // LCOV_EXCL_BR_LINE

            pProfile[3 * tpi]     = (int32_t) TI_profile_get_cycles(TI_PROFILE_KERNEL_OPT);
            pProfile[3 * tpi + 1] = (int32_t) TI_profile_get_cycles(TI_PROFILE_KERNEL_OPT_WARM);
            pProfile[3 * tpi + 2] = (int32_t) TI_profile_get_cycles(TI_PROFILE_KERNEL_OPT_WARMWRB);

            sprintf(desc, "%s generated input | Data size = %d", testPatternString, currPrm.dataSize);

            uint64_t archCycles = 0;
            uint64_t estCycles  = 0;
            DSPLIB_cmplx_conj_perfEst(handle, &archCycles, &estCycles, bufParamsIn.data_type);
            fprintf(fpOutputCSV, "%d, %d, %d, %llu, %d, %d\n", testNum, DSPLIB_sizeof(bufParamsIn.data_type) * 8,
                    currPrm.dataSize, (unsigned long long) estCycles, pProfile[3 * tpi + 2], !currentTestFail);
            DSPLIB_DEBUGPRINTFN(0, "%s", "Current Test Complete\n");

            TI_profile_add_test(testNum++, currPrm.dataSize, archCycles, estCycles, currentTestFail, desc);
         }
         else {
            // LCOV_EXCL_START
            sprintf(desc, "Data size=%d", currPrm.dataSize);
            DSPLIB_DEBUGPRINTFN(0, "%s\n", "Skipping Test");
            TI_profile_skip_test(desc);
            TI_profile_clear_cycle_counts();
            // LCOV_EXCL_STOP
         }

         /* Free buffers for each test vector */
         if (currPrm.outputDataLocation == DSPLIB_TEST_OUTPUT_HEAP) { // LCOV_EXCL_BR_LINE
            free(pOutCn);
            TI_align_free(pOut);
         }
         else {
#if defined(__C7504__) || defined(__C7524__)
            TI_align_free(pOut); // LCOV_EXCL_LINE
#endif
         }
         TI_align_free(pIn1);
      }
   }

   free(handle);

   fclose(fpOutputCSV);
   DSPLIB_DEBUGPRINTFN(0, "Exiting function with return fail: %d\n", fail);

   return fail;
}

int test_main(uint32_t *pProfile)
{
#if !defined(_HOST_BUILD)
   if (TI_cache_init()) {
      TI_memError("DSPLIB_cmplx_conj");
      return 1;
   }
   else
#else
   printf("_HOST_BUILD is defined.\n");
#endif
   {
      return DSPLIB_cmplx_conj_d(&pProfile[0], 0);
   }
}

/* Exercise every DSPLIB_sizeof() data type (and the unknown-type default) so the
 * shared DSPLIB_bufParams.h helper is fully covered. Returns 1 on mismatch. */
static int DSPLIB_bufParams_sizeof_test(void)
{
   static const struct {
      uint32_t type;
      int32_t  size;
   } tbl[] = {
       {DSPLIB_INT8, 1},     {DSPLIB_UINT8, 1},    {DSPLIB_INT16, 2},    {DSPLIB_UINT16, 2},
       {DSPLIB_FLOAT16, 2},  {DSPLIB_UINT24, 3},   {DSPLIB_INT32, 4},    {DSPLIB_UINT32, 4},
       {DSPLIB_FLOAT32, 4},  {DSPLIB_INT64, 8},    {DSPLIB_UINT64, 8},   {DSPLIB_FLOAT64, 8},
       {DSPLIB_INT128, 16},  {DSPLIB_UINT128, 16}, {DSPLIB_CINT16, 4},   {DSPLIB_CFLOAT32, 8},
       {DSPLIB_CINT32, 8},   {DSPLIB_CFLOAT64, 16}, {DSPLIB_CINT64, 16}, {0xFFu, 1},
   };
   int     bad = 0;
   uint32_t i;
   for (i = 0; i < (uint32_t) (sizeof(tbl) / sizeof(tbl[0])); i++) {
      if (DSPLIB_sizeof(tbl[i].type) != tbl[i].size) {
         bad = 1;
      }
   }
   return bad;
}

int coverage_test_main()
{
   int32_t                    testNum         = 1000;
   int32_t                    currentTestFail = 0;
   DSPLIB_STATUS              status_nat;
   DSPLIB_STATUS              status_opt;
   DSPLIB_bufParams1D_t       bufParamsIn, bufParamsOut;
   DSPLIB_cmplx_conj_InitArgs kerInitArgs;
   int32_t                    handleSize = DSPLIB_cmplx_conj_getHandleSize(&kerInitArgs);
   DSPLIB_kernelHandle        handle     = malloc(handleSize);
   int                        fail       = 0;
   void                      *pIn1       = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, 64);
   void                      *pOut       = (void *) TI_memalign(DSPLIB_L2DATA_ALIGNMENT, 64);

   bufParamsIn.dim_x    = 16;
   bufParamsOut.dim_x   = 16;
   kerInitArgs.dataSize = 16;
   while (testNum <= 1022) {

      switch (testNum) { // LCOV_EXCL_BR_LINE
      case 1000:
         bufParamsIn.data_type  = DSPLIB_CFLOAT32;
         bufParamsOut.data_type = DSPLIB_CFLOAT32;
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_NATC;
         status_nat             = DSPLIB_cmplx_conj_init_checkParams(NULL, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_OPTIMIZED;
         status_opt             = DSPLIB_cmplx_conj_init_checkParams(NULL, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         currentTestFail =
             ((status_nat != DSPLIB_ERR_NULL_POINTER) || (status_opt != DSPLIB_ERR_NULL_POINTER)); // LCOV_EXCL_BR_LINE
         break;
      case 1001:
         bufParamsIn.data_type  = DSPLIB_INT128;
         bufParamsOut.data_type = DSPLIB_UINT32;
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_NATC;
         status_nat             = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_OPTIMIZED;
         status_opt             = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         currentTestFail =
             ((status_nat != DSPLIB_ERR_INVALID_TYPE) || (status_opt != DSPLIB_ERR_INVALID_TYPE)); // LCOV_EXCL_BR_LINE
         break;
      case 1002: // real-typed input is not supported
         bufParamsIn.data_type  = DSPLIB_FLOAT32;
         bufParamsOut.data_type = DSPLIB_FLOAT32;
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_NATC;
         status_nat             = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_OPTIMIZED;
         status_opt             = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         currentTestFail =
             ((status_nat != DSPLIB_ERR_INVALID_TYPE) || (status_opt != DSPLIB_ERR_INVALID_TYPE)); // LCOV_EXCL_BR_LINE
         break;
      case 1003: // cfloat64 input with an output type that is not cfloat64
         bufParamsIn.data_type  = DSPLIB_CFLOAT64;
         bufParamsOut.data_type = DSPLIB_FLOAT32;
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_NATC;
         status_nat             = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_OPTIMIZED;
         status_opt             = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         currentTestFail =
             ((status_nat != DSPLIB_ERR_INVALID_TYPE) || (status_opt != DSPLIB_ERR_INVALID_TYPE)); // LCOV_EXCL_BR_LINE
         break;
      case 1004: // cint16 input with an output type that is not cint16
         bufParamsIn.data_type  = DSPLIB_CINT16;
         bufParamsOut.data_type = DSPLIB_UINT16;
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_NATC;
         status_nat             = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_OPTIMIZED;
         status_opt             = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         currentTestFail =
             ((status_nat != DSPLIB_ERR_INVALID_TYPE) || (status_opt != DSPLIB_ERR_INVALID_TYPE)); // LCOV_EXCL_BR_LINE
         break;
      case 1005: // cint32 input with an output type that is not cint32
         bufParamsIn.data_type  = DSPLIB_CINT32;
         bufParamsOut.data_type = DSPLIB_UINT16;
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_NATC;
         status_nat             = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_OPTIMIZED;
         status_opt             = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         currentTestFail =
             ((status_nat != DSPLIB_ERR_INVALID_TYPE) || (status_opt != DSPLIB_ERR_INVALID_TYPE)); // LCOV_EXCL_BR_LINE
         break;
      case 1006:
         status_nat      = DSPLIB_cmplx_conj_exec_checkParams(handle, NULL, pOut);
         currentTestFail = (status_nat != DSPLIB_ERR_NULL_POINTER);
         break;
      case 1007:
         status_nat      = DSPLIB_cmplx_conj_exec_checkParams(handle, pIn1, NULL);
         currentTestFail = (status_nat != DSPLIB_ERR_NULL_POINTER);
         break;
      case 1008:
         bufParamsIn.data_type  = DSPLIB_INT64;
         bufParamsOut.data_type = DSPLIB_UINT32;
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_NATC;
         status_nat             = DSPLIB_cmplx_conj_init(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_OPTIMIZED;
         status_opt             = DSPLIB_cmplx_conj_init(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         currentTestFail =
             ((status_nat != DSPLIB_ERR_INVALID_TYPE) || (status_opt != DSPLIB_ERR_INVALID_TYPE)); // LCOV_EXCL_BR_LINE
         break;
      case 1009: // cfloat32 input with an output type that is not cfloat32
         bufParamsIn.data_type  = DSPLIB_CFLOAT32;
         bufParamsOut.data_type = DSPLIB_UINT16;
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_NATC;
         status_nat             = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         kerInitArgs.funcStyle  = DSPLIB_FUNCTION_OPTIMIZED;
         status_opt             = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         currentTestFail =
             ((status_nat != DSPLIB_ERR_INVALID_TYPE) || (status_opt != DSPLIB_ERR_INVALID_TYPE)); // LCOV_EXCL_BR_LINE
         break;
      case 1010: // missing input buffer descriptor
         status_nat      = DSPLIB_cmplx_conj_init_checkParams(handle, NULL, &bufParamsOut, &kerInitArgs);
         currentTestFail = (status_nat != DSPLIB_ERR_NULL_POINTER);
         break;
      case 1011: // missing output buffer descriptor
         status_nat      = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, NULL, &kerInitArgs);
         currentTestFail = (status_nat != DSPLIB_ERR_NULL_POINTER);
         break;
      case 1012: // missing init arguments
         status_nat      = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, NULL);
         currentTestFail = (status_nat != DSPLIB_ERR_NULL_POINTER);
         break;
      case 1013: // missing handle in the exec check
         status_nat      = DSPLIB_cmplx_conj_exec_checkParams(NULL, pIn1, pOut);
         currentTestFail = (status_nat != DSPLIB_ERR_NULL_POINTER);
         break;
      case 1014: // zero length
         bufParamsIn.data_type  = DSPLIB_CFLOAT32;
         bufParamsOut.data_type = DSPLIB_CFLOAT32;
         kerInitArgs.dataSize   = 0;
         status_nat             = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         currentTestFail        = (status_nat != DSPLIB_ERR_INVALID_DIMENSION);
         break;
      case 1015: // length that does not fit in int32
         kerInitArgs.dataSize = 0x80000000U;
         status_nat           = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         currentTestFail      = (status_nat != DSPLIB_ERR_INVALID_DIMENSION);
         break;
      case 1016: // input dim_x differs from dataSize (shorter)
         kerInitArgs.dataSize = 16;
         bufParamsIn.dim_x    = 8;
         status_nat           = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         currentTestFail      = (status_nat != DSPLIB_ERR_INVALID_DIMENSION);
         bufParamsIn.dim_x    = 16;
         break;
      case 1017: // output dim_x differs from dataSize (shorter)
         bufParamsOut.dim_x = 8;
         status_nat         = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         currentTestFail    = (status_nat != DSPLIB_ERR_INVALID_DIMENSION);
         bufParamsOut.dim_x = 16;
         break;
      case 1018: // valid parameters pass all checks
         status_nat      = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         currentTestFail = (status_nat != DSPLIB_SUCCESS);
         break;
      case 1019: // handle that was never initialized (blockSize == 0)
         memset(handle, 0, handleSize);
         status_nat      = DSPLIB_cmplx_conj_exec_checkParams(handle, pIn1, pOut);
         currentTestFail = (status_nat != DSPLIB_ERR_INVALID_DIMENSION);
         break;
      case 1020: // exec on a handle without a kernel selected (init failed or was not called)
         memset(handle, 0, handleSize);
         status_nat      = DSPLIB_cmplx_conj_exec(handle, pIn1, pOut);
         currentTestFail = (status_nat != DSPLIB_ERR_FAILURE);
         break;
      case 1021: // input and output dim_x longer than dataSize
         bufParamsIn.dim_x  = 17;
         status_nat         = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         bufParamsIn.dim_x  = 16;
         bufParamsOut.dim_x = 17;
         status_opt         = DSPLIB_cmplx_conj_init_checkParams(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         bufParamsOut.dim_x = 16;
         currentTestFail    = ((status_nat != DSPLIB_ERR_INVALID_DIMENSION) ||
                            (status_opt != DSPLIB_ERR_INVALID_DIMENSION)); // LCOV_EXCL_BR_LINE
         break;
      case 1022: // zero length and a length above INT32_MAX passed straight to init
         kerInitArgs.funcStyle = DSPLIB_FUNCTION_NATC;
         kerInitArgs.dataSize  = 0;
         status_nat            = DSPLIB_cmplx_conj_init(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         kerInitArgs.funcStyle = DSPLIB_FUNCTION_OPTIMIZED;
         kerInitArgs.dataSize  = 0x80000000U;
         status_opt            = DSPLIB_cmplx_conj_init(handle, &bufParamsIn, &bufParamsOut, &kerInitArgs);
         kerInitArgs.dataSize  = 16;
         currentTestFail       = ((status_nat != DSPLIB_ERR_INVALID_DIMENSION) ||
                            (status_opt != DSPLIB_ERR_INVALID_DIMENSION)); // LCOV_EXCL_BR_LINE
         break;
      default:  // LCOV_EXCL_LINE
         break; // LCOV_EXCL_LINE
      }

      fail = ((fail == 1) || (currentTestFail == 1)) ? 1 : 0; // LCOV_EXCL_BR_LINE

      sprintf(desc, "%s", "COVERAGE TEST");
      TI_profile_add_test(testNum++, 0, 0, 0, currentTestFail, desc);
   }
   fail |= DSPLIB_bufParams_sizeof_test();
   free(handle);
   TI_align_free(pIn1);
   TI_align_free(pOut);

#if defined(ENABLE_LDRA_COVERAGE)
   int32_t handleSize_LDRA = DSPLIB_cmplx_conj_getHandleSize(&kerInitArgs);
   printf("!!! Pushing final execution history. handleSize_LDRA: %d\n", handleSize_LDRA);
#endif

   return fail;
}
#if !defined(__ONESHOTTEST) && !defined(RTL_TEST)
int main()
{
   int test_fail = 1, cov_fail = 1;

   uint32_t profile[256 * 3];

   DSPLIB_TEST_init();

   test_fail = test_main(&profile[0]);

#if !defined(NO_PRINTF)
   if (test_fail == 0) // LCOV_EXCL_BR_LINE
      printf("Test Pass!\n");
   else
      printf("Test Fail!\n"); // LCOV_EXCL_LINE

   int i;
   for (i = 0; i < test_cases; i++) {
      printf("Test %4d: Cold Cycles = %8d, Warm Cycles = %8d, Warm Cycles WRB = %8d\n", i, profile[3 * i],
             profile[3 * i + 1], profile[3 * i + 2]);
   }
#endif

   cov_fail = coverage_test_main();

#if !defined(NO_PRINTF)
   if (cov_fail == 0) // LCOV_EXCL_BR_LINE
      printf("Test Pass!\n");
   else
      printf("Test Fail!\n"); // LCOV_EXCL_LINE
#endif

   return test_fail || cov_fail; // LCOV_EXCL_BR_LINE
}
#endif
