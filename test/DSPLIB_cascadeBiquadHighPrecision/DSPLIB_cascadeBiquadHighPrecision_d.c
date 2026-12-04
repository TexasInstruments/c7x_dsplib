// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include <dsplib.h>
#include <math.h>

/* include test infrastructure provided by DSPLIB */

#include "../common/DSPLIB_test.h"

/* include test data for this kernel */

#include "DSPLIB_cascadeBiquadHighPrecision_idat.h"

#if defined(__C7504__) || defined(__C7524__)
__attribute__((section(".l2sramaux"), aligned(64))) int8_t l2auxBuffer[DSPLIB_L2_BUFFER_SIZE];
__attribute__((section(".ddrData"), aligned(64))) int8_t   ddrBuffer[2048 * 1024];

#else
__attribute__((section(".msmcData"), aligned(64))) int8_t msmcBuffer[DSPLIB_L3_RESULTS_BUFFER_SIZE];
__attribute__((section(".ddrData"), aligned(64))) int8_t  ddrBuffer[2048 * 1024];
#endif

/* use volatile to keep compiler from removing this operation */

int16_t volatile volatileSum = 0;

#define CASCADE_BIQUAD_HIGH_PRECISION_TOLERANCE ((double) powf(2, -10))
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_WARM_REPS (5U)

/* minimum SNR in dB of the kernel output against the double precision reference. float32 rounding alone gives
   at least 130 dB on the test cases */

#define CASCADE_BIQUAD_HIGH_PRECISION_MIN_SNR_DB (120.0)

/* sections of numStages * 5 rows of the coefficient buffer with smoothing: the high precision rows and the state of
   the smoothing instance */

#define CASCADE_BIQUAD_HIGH_PRECISION_SMOOTH_SECTIONS (1U + DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_STATE_SECTIONS)

/* buffers and descriptors of one kernel run */

typedef struct {
   DSPLIB_bufParams2D_t bufParamsIn;
   DSPLIB_bufParams2D_t bufParamsOut;
   DSPLIB_bufParams2D_t bufParamsFilterVar;
   DSPLIB_bufParams2D_t bufParamsFilterCoeff;
   void                *pIn;
   void                *pFilterCoeff;
   void                *pFilterVar;
   uint64_t             estCycles; /* perfEst of the exec calls of the last run, averaged as the cycles */
} cascadeBiquadHighPrecisionBuffers;

/* SNR in dB of pOpt against the double precision reference pRef. the buffers can have different row strides
   (in elements) */

static double cascadeBiquadHighPrecision_calcSnr(const double     *pRef,
                                                 const DSPLIB_F32 *pOpt,
                                                 uint32_t          numCols,
                                                 uint32_t          numRows,
                                                 uint32_t          refStrideElems,
                                                 uint32_t          optStrideElems)
{
   double   signalPower = 0.0;
   double   noisePower  = 0.0;
   double   diff;
   double   snr;
   uint32_t rowIdx;
   uint32_t colIdx;

   for (rowIdx = 0U; rowIdx < numRows; rowIdx++) {
      for (colIdx = 0U; colIdx < numCols; colIdx++) {
         double refVal = pRef[(rowIdx * refStrideElems) + colIdx];
         double optVal = (double) pOpt[(rowIdx * optStrideElems) + colIdx];

         diff = refVal - optVal;
         signalPower += refVal * refVal;
         noisePower += diff * diff;
      }
   }

   snr = (noisePower != 0.0) ? (10.0 * log10(signalPower / noisePower)) : INFINITY;

   return snr;
}

/* runs init, set and numExecReps exec calls the same way as the reference model.
   the profile counter of profileType ends up holding cycles per exec call, pBuf->estCycles the perfEst of the same
   exec calls, each taken right before its call */

static DSPLIB_STATUS cascadeBiquadHighPrecision_run(DSPLIB_kernelHandle                             handle,
                                                    DSPLIB_cascadeBiquadHighPrecision_InitArgs     *pKerInitArgs,
                                                    DSPLIB_cascadeBiquadHighPrecision_testParams_t *pPrm,
                                                    cascadeBiquadHighPrecisionBuffers              *pBuf,
                                                    void                                           *pOut,
                                                    int32_t                                         profileType)
{
   DSPLIB_STATUS status;
   uint32_t      execRepCount;
   uint32_t      blockBytes  = pBuf->bufParamsIn.dim_y * (uint32_t) pBuf->bufParamsIn.stride_y;
   uint32_t      totalCycles = 0U;
   uint64_t      totalEst    = 0U;
   uint64_t      archCycles  = 0U;
   uint64_t      estCycles   = 0U;

   /* clear the previous test's value so it is never reported when no exec call is timed */

   cycles[profileType] = 0U;
   pBuf->estCycles     = 0U;

   memset(pBuf->pFilterVar, 0, pBuf->bufParamsFilterVar.dim_y * pBuf->bufParamsFilterVar.stride_y);
   memset(pBuf->pFilterCoeff, 0, pBuf->bufParamsFilterCoeff.dim_y * pBuf->bufParamsFilterCoeff.stride_y);

   status =
       DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &pBuf->bufParamsIn, &pBuf->bufParamsFilterCoeff,
                                                          &pBuf->bufParamsFilterVar, &pBuf->bufParamsOut, pKerInitArgs);

   if (status == DSPLIB_SUCCESS) {
      if (profileType != TI_PROFILE_KERNEL_CN) {
         TI_profile_clear_cycle_count_single(TI_PROFILE_KERNEL_INIT);
         TI_profile_start(TI_PROFILE_KERNEL_INIT);
      }
      DSPLIB_asm(" MARK 0");
      status = DSPLIB_cascadeBiquadHighPrecision_init(handle, &pBuf->bufParamsIn, &pBuf->bufParamsFilterCoeff,
                                                      &pBuf->bufParamsFilterVar, &pBuf->bufParamsOut, pKerInitArgs);
      DSPLIB_asm(" MARK 1");
      if (profileType != TI_PROFILE_KERNEL_CN) {
         TI_profile_stop();
      }
   }

   if ((status == DSPLIB_SUCCESS) && (pPrm->staticRawCoeffA != NULL)) {
      status = DSPLIB_cascadeBiquadHighPrecision_set(handle, pPrm->staticRawCoeffA, pBuf->pFilterCoeff);
   }

   if (status == DSPLIB_SUCCESS) {
      status = DSPLIB_cascadeBiquadHighPrecision_exec_checkParams(handle, pBuf->pIn, pBuf->pFilterCoeff,
                                                                  pBuf->pFilterVar, pOut);
   }

   if (status == DSPLIB_SUCCESS) {
      for (execRepCount = 0U; (execRepCount < pPrm->numExecReps) && (status == DSPLIB_SUCCESS); execRepCount++) {
         if ((pPrm->staticRawCoeffB != NULL) && (execRepCount == pPrm->retuneBlock)) {
            status = DSPLIB_cascadeBiquadHighPrecision_set(handle, pPrm->staticRawCoeffB, pBuf->pFilterCoeff);
         }

         if (status == DSPLIB_SUCCESS) {

            /* the estimate of this exec call, before it runs: it depends on the ramp the call starts from */

            DSPLIB_cascadeBiquadHighPrecision_perfEst(handle, &pBuf->bufParamsIn, &pBuf->bufParamsFilterCoeff,
                                                      &pBuf->bufParamsFilterVar, &pBuf->bufParamsOut, &archCycles,
                                                      &estCycles);
            totalEst += estCycles;

            TI_profile_clear_cycle_count_single(profileType);
            TI_profile_start(profileType);
            DSPLIB_asm(" MARK 2");
            status = DSPLIB_cascadeBiquadHighPrecision_exec(handle, (uint8_t *) pBuf->pIn + (execRepCount * blockBytes),
                                                            pBuf->pFilterCoeff, pBuf->pFilterVar,
                                                            (uint8_t *) pOut + (execRepCount * blockBytes));
            DSPLIB_asm(" MARK 3");
            TI_profile_stop();
            totalCycles += (uint32_t) TI_profile_get_cycles(profileType);
         }
      }

      /* report the average per exec call */

      if ((status == DSPLIB_SUCCESS) && (pPrm->numExecReps > 0U)) {
         cycles[profileType] = totalCycles / pPrm->numExecReps;
         pBuf->estCycles     = totalEst / pPrm->numExecReps;
      }
   }

   return status;
}

int DSPLIB_cascadeBiquadHighPrecision_d(uint32_t *pProfile, uint8_t LevelOfFeedback)
{
   int32_t                                         tpi;
   int32_t                                         currentTestFail;
   int32_t                                         fail = 0;
   uint32_t                                        repCount;
   uint32_t                                        numReps;
   uint32_t                                        testNum;
   uint64_t                                        archCycles = 0;
   uint64_t                                        estCycles  = 0;
   DSPLIB_cascadeBiquadHighPrecision_testParams_t *prm;
   DSPLIB_cascadeBiquadHighPrecision_testParams_t  currPrm;
   DSPLIB_cascadeBiquadHighPrecision_InitArgs      kerInitArgs;
   cascadeBiquadHighPrecisionBuffers               buf;
   cascadeBiquadHighPrecisionBuffers               bufCn;

   DSPLIB_cascadeBiquadHighPrecision_getTestParams(&prm, &test_cases);

   TI_profile_init("DSPLIB_cascadeBiquadHighPrecision");

   FILE *fpOutputCSV = fopen("DSPLIB_cascadeBiquadHighPrecision.csv", "w+");
   fprintf(fpOutputCSV, "Kernel, Test ID, Test type, Bit Width, Parameters, dataSize, numChannels, numStages, "
                        "enableNchCoeffs, Arch cycles, Estimated cycles, Warm Cache cycles, Est/Warm cycles, "
                        "Pass/Fail, SNR, Cold Cycles, Warm Cycles, Warm Cycles WRB\n");

   for (tpi = 0; tpi < test_cases; tpi++) {
      numReps = prm[tpi].numReps;
      testNum = prm[tpi].testID;
      currPrm = prm[tpi];

      for (repCount = 0; repCount < numReps; repCount++) {
         DSPLIB_STATUS status_opt        = DSPLIB_ERR_FAILURE;
         DSPLIB_STATUS status_nat        = DSPLIB_ERR_FAILURE;
         int32_t       status_nat_vs_opt = TI_TEST_KERNEL_FAIL;
         int32_t       status_ref_vs_opt = TI_TEST_KERNEL_FAIL;
         int32_t       comparisonDone    = 0;
         double        resultSnr         = 0.0;
         uint32_t      numExecReps       = currPrm.numExecReps;
         uint32_t      warmRepCount;
         uint32_t      outBytes;
         uint32_t      rawBytes;
         int32_t       handleSize;
         void         *pRawCoeffA = NULL;
         void         *pRawCoeffB = NULL;

         currentTestFail = 0;

         kerInitArgs.dataSize        = currPrm.dataSize;
         kerInitArgs.numChannels     = currPrm.numChannels;
         kerInitArgs.numStages       = currPrm.numStages;
         kerInitArgs.enableNChCoeffs = currPrm.enableNChCoeffs;
         kerInitArgs.enableSmoothing = currPrm.enableSmoothing;
         kerInitArgs.smoothingCoeff  = currPrm.smoothingCoeff;

         buf.bufParamsIn.data_type = currPrm.dataType;
         buf.bufParamsIn.dim_x     = currPrm.numChannels;
         buf.bufParamsIn.dim_y     = currPrm.dataSize;
         buf.bufParamsIn.stride_y  = currPrm.dataPitch;
         buf.bufParamsOut          = buf.bufParamsIn;

         buf.bufParamsFilterVar.data_type = currPrm.dataType;
         buf.bufParamsFilterVar.dim_x     = currPrm.numChannels;
         buf.bufParamsFilterVar.dim_y     = currPrm.numStages * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS;
         buf.bufParamsFilterVar.stride_y  = currPrm.filterVarPitch;

         if (DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(
                 currPrm.dataType, currPrm.numStages, currPrm.numChannels, currPrm.enableNChCoeffs,
                 currPrm.enableSmoothing, &buf.bufParamsFilterCoeff) != DSPLIB_SUCCESS) {
            sprintf(TI_test_print_buffer, "\ntestNum %d: DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc FAIL\n",
                    testNum);
            TI_test_print_string(TI_test_print_buffer);
            fail = 1;
            break;
         }
         bufCn = buf;

         handleSize                 = DSPLIB_cascadeBiquadHighPrecision_getHandleSize(&kerInitArgs);
         DSPLIB_kernelHandle handle = malloc(handleSize);

         outBytes  = numExecReps * buf.bufParamsOut.dim_y * buf.bufParamsOut.stride_y;
         buf.pIn   = TI_memalign(DSPLIB_L2DATA_ALIGNMENT, outBytes);
         bufCn.pIn = buf.pIn;
         buf.pFilterCoeff =
             TI_memalign(DSPLIB_L2DATA_ALIGNMENT, buf.bufParamsFilterCoeff.dim_y * buf.bufParamsFilterCoeff.stride_y);
         bufCn.pFilterCoeff = malloc(buf.bufParamsFilterCoeff.dim_y * buf.bufParamsFilterCoeff.stride_y);
         buf.pFilterVar =
             TI_memalign(DSPLIB_L2DATA_ALIGNMENT, buf.bufParamsFilterVar.dim_y * buf.bufParamsFilterVar.stride_y);
         bufCn.pFilterVar = malloc(buf.bufParamsFilterVar.dim_y * buf.bufParamsFilterVar.stride_y);

         void *pOut, *pOutCn;
         if (currPrm.outputDataLocation == DSPLIB_TEST_OUTPUT_HEAP) {
            pOut   = TI_memalign(DSPLIB_L2DATA_ALIGNMENT, outBytes);
            pOutCn = malloc(outBytes);
         }
         else {
#if defined(__C7504__) || defined(__C7524__)
            pOut = TI_memalign(DSPLIB_L2DATA_ALIGNMENT, outBytes);
#else
            pOut = (void *) msmcBuffer;
#endif
            pOutCn = (void *) ddrBuffer;
         }

         /* the test vectors hold the direct-form coefficients one set at a time, [numSets][numStages][5]; set
            takes them reordered to [numStages * 5][numSets] by the helper */

         rawBytes = ((currPrm.enableNChCoeffs == 1U) ? currPrm.numChannels : 1U) * currPrm.numStages *
                    DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS * sizeof(DSPLIB_F32);
         if (prm[tpi].staticRawCoeffA != NULL) {
            pRawCoeffA = malloc(rawBytes);
            if ((pRawCoeffA != NULL) && (DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(
                                             currPrm.numStages, currPrm.numChannels, currPrm.enableNChCoeffs,
                                             prm[tpi].staticRawCoeffA, pRawCoeffA) != DSPLIB_SUCCESS)) {
               free(pRawCoeffA);
               pRawCoeffA = NULL;
            }
            currPrm.staticRawCoeffA = pRawCoeffA;
         }
         if (prm[tpi].staticRawCoeffB != NULL) {
            pRawCoeffB = malloc(rawBytes);
            if ((pRawCoeffB != NULL) && (DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(
                                             currPrm.numStages, currPrm.numChannels, currPrm.enableNChCoeffs,
                                             prm[tpi].staticRawCoeffB, pRawCoeffB) != DSPLIB_SUCCESS)) {
               free(pRawCoeffB);
               pRawCoeffB = NULL;
            }
            currPrm.staticRawCoeffB = pRawCoeffB;
         }

         /* only run the test if the buffer allocations fit in the heap */

         if ((handle != NULL) && (buf.pIn != NULL) && (buf.pFilterCoeff != NULL) && (buf.pFilterVar != NULL) &&
             (bufCn.pFilterCoeff != NULL) && (bufCn.pFilterVar != NULL) && (pOut != NULL) && (pOutCn != NULL) &&
             ((prm[tpi].staticRawCoeffA == NULL) || (pRawCoeffA != NULL)) &&
             ((prm[tpi].staticRawCoeffB == NULL) || (pRawCoeffB != NULL))) {

            TI_fillBuffer_float(currPrm.testPattern, 0, buf.pIn, currPrm.staticIn, buf.bufParamsIn.dim_x,
                                numExecReps * buf.bufParamsIn.dim_y, buf.bufParamsIn.stride_y, sizeof(DSPLIB_F32),
                                testPatternString);

            /* optimized kernel: cold, warm and warm with write-back runs */

            kerInitArgs.funcStyle = DSPLIB_FUNCTION_OPTIMIZED;
            status_opt =
                cascadeBiquadHighPrecision_run(handle, &kerInitArgs, &currPrm, &buf, pOut, TI_PROFILE_KERNEL_OPT);

            /* each warm rep re-inits, reloads coefficients and runs all numExecReps blocks, so the last
               rep's per exec average is the warm result */

            for (warmRepCount = 0U;
                 (warmRepCount < DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_WARM_REPS) && (status_opt == DSPLIB_SUCCESS);
                 warmRepCount++) {
               status_opt = cascadeBiquadHighPrecision_run(handle, &kerInitArgs, &currPrm, &buf, pOut,
                                                           TI_PROFILE_KERNEL_OPT_WARM);
            }

            if (status_opt == DSPLIB_SUCCESS) {

               /* get output to L1D */

               int16_t  outSum   = 0;
               int8_t  *pOutTemp = (int8_t *) pOut;
               uint32_t byteIdx;
               for (byteIdx = 0U; byteIdx < buf.bufParamsOut.dim_x; byteIdx++) {
                  outSum += *pOutTemp;
                  pOutTemp++;
               }
               volatileSum = outSum;

               status_opt = cascadeBiquadHighPrecision_run(handle, &kerInitArgs, &currPrm, &buf, pOut,
                                                           TI_PROFILE_KERNEL_OPT_WARMWRB);
            }

            /* natural C kernel */

            if (status_opt == DSPLIB_SUCCESS) {
               kerInitArgs.funcStyle = DSPLIB_FUNCTION_NATC;
               status_nat =
                   cascadeBiquadHighPrecision_run(handle, &kerInitArgs, &currPrm, &bufCn, pOutCn, TI_PROFILE_KERNEL_CN);
            }

            if ((status_opt == DSPLIB_SUCCESS) && (status_nat == DSPLIB_SUCCESS)) {
               status_nat_vs_opt = TI_compare_mem_2D_float(pOut, pOutCn, 0, CASCADE_BIQUAD_HIGH_PRECISION_TOLERANCE,
                                                           buf.bufParamsOut.dim_x, numExecReps * buf.bufParamsOut.dim_y,
                                                           buf.bufParamsOut.stride_y, sizeof(DSPLIB_F32));
               if (status_nat_vs_opt == TI_TEST_KERNEL_PASS) {
                  status_nat_vs_opt = TI_compare_mem_2D_float(
                      buf.pFilterVar, bufCn.pFilterVar, 0, CASCADE_BIQUAD_HIGH_PRECISION_TOLERANCE,
                      buf.bufParamsFilterVar.dim_x, buf.bufParamsFilterVar.dim_y, buf.bufParamsFilterVar.stride_y,
                      sizeof(DSPLIB_F32));
               }
               comparisonDone = 1;
            }

            if (status_opt == DSPLIB_SUCCESS) {
               if (currPrm.staticOut != NULL) {
                  resultSnr = cascadeBiquadHighPrecision_calcSnr(
                      (const double *) currPrm.staticOutFp64, (const DSPLIB_F32 *) pOut, buf.bufParamsOut.dim_x,
                      numExecReps * buf.bufParamsOut.dim_y, buf.bufParamsOut.dim_x,
                      buf.bufParamsOut.stride_y / (uint32_t) sizeof(DSPLIB_F32));
                  status_ref_vs_opt = TI_compare_mem_roi2DStatic_float(
                      pOut, currPrm.staticOut, 0, CASCADE_BIQUAD_HIGH_PRECISION_TOLERANCE, buf.bufParamsOut.dim_x,
                      numExecReps * buf.bufParamsOut.dim_y, buf.bufParamsOut.stride_y, sizeof(DSPLIB_F32));
                  if (resultSnr < CASCADE_BIQUAD_HIGH_PRECISION_MIN_SNR_DB) {
                     status_ref_vs_opt = TI_TEST_KERNEL_FAIL;
                  }
                  if ((status_ref_vs_opt == TI_TEST_KERNEL_PASS) && (currPrm.staticFilterCoeffOut != NULL)) {
                     status_ref_vs_opt = TI_compare_mem_roi2DStatic_float(
                         buf.pFilterCoeff, currPrm.staticFilterCoeffOut, 0, CASCADE_BIQUAD_HIGH_PRECISION_TOLERANCE,
                         buf.bufParamsFilterCoeff.dim_x, buf.bufParamsFilterCoeff.dim_y,
                         buf.bufParamsFilterCoeff.stride_y, sizeof(DSPLIB_F32));
                  }
                  comparisonDone = 1;
               }
               else {

                  /* set to pass since it was not supposed to run */

                  status_ref_vs_opt = TI_TEST_KERNEL_PASS;
               }
            }

            currentTestFail =
                ((status_nat_vs_opt == TI_TEST_KERNEL_FAIL) || (status_ref_vs_opt == TI_TEST_KERNEL_FAIL) ||
                 (status_opt != DSPLIB_SUCCESS) || (status_nat != DSPLIB_SUCCESS) || (comparisonDone == 0))
                    ? 1
                    : 0;

            fail = ((fail == 1) || (currentTestFail == 1)) ? 1 : 0;

            pProfile[3 * tpi]     = (int32_t) TI_profile_get_cycles(TI_PROFILE_KERNEL_OPT);
            pProfile[3 * tpi + 1] = (int32_t) TI_profile_get_cycles(TI_PROFILE_KERNEL_OPT_WARM);
            pProfile[3 * tpi + 2] = (int32_t) TI_profile_get_cycles(TI_PROFILE_KERNEL_OPT_WARMWRB);

            sprintf(desc,
                    "%s generated input | Data size = %d, numChannels = %d, numStages = %d, enableNChCoeffs = %d, "
                    "numExecReps = %d, SNR = %.2f dB",
                    testPatternString, currPrm.dataSize, currPrm.numChannels, currPrm.numStages,
                    currPrm.enableNChCoeffs, currPrm.numExecReps, resultSnr);

            /* the estimate of the last optimized run is averaged over the same exec calls as its cycles */

            archCycles = buf.estCycles;
            estCycles  = buf.estCycles;

            /* write to CSV before TI_profile_add_test clears the counters */

            fprintf(
                fpOutputCSV,
                "cascadeBiquadHighPrecision, %d, %d, %d, Data size:%d numChannels:%d numStages:%d enableNChCoeffs:%d, "
                "%d, %d, %d, %d, %lu, %lu, %lu, %.2f, %d, %.2f, %d, %d, %d\n",
                testNum, currPrm.testPattern, DSPLIB_sizeof(buf.bufParamsIn.data_type) * 8, currPrm.dataSize,
                currPrm.numChannels, currPrm.numStages, currPrm.enableNChCoeffs, currPrm.dataSize, currPrm.numChannels,
                currPrm.numStages, currPrm.enableNChCoeffs, archCycles, estCycles, cycles[TI_PROFILE_KERNEL_OPT_WARM],
                ((DSPLIB_F32) estCycles) / ((DSPLIB_F32) cycles[TI_PROFILE_KERNEL_OPT_WARM]), !currentTestFail,
                resultSnr, pProfile[3 * tpi], pProfile[3 * tpi + 1], pProfile[3 * tpi + 2]);

            TI_profile_add_test(testNum, currPrm.dataSize * currPrm.numChannels * currPrm.numStages, archCycles,
                                estCycles, currentTestFail, desc);
         }
         else {
            sprintf(desc, "dataSize=%d, numChannels=%d, numStages=%d, enableNChCoeffs=%d", currPrm.dataSize,
                    currPrm.numChannels, currPrm.numStages, currPrm.enableNChCoeffs);
            TI_profile_skip_test(desc);
         }

         /* free buffers for each test vector */

         if (currPrm.outputDataLocation == DSPLIB_TEST_OUTPUT_HEAP) {
            free(pOutCn);
            TI_align_free(pOut);
         }
#if defined(__C7504__) || defined(__C7524__)
         else {
            TI_align_free(pOut);
         }
#endif
         TI_align_free(buf.pIn);
         TI_align_free(buf.pFilterCoeff);
         TI_align_free(buf.pFilterVar);
         free(bufCn.pFilterCoeff);
         free(bufCn.pFilterVar);
         free(pRawCoeffA);
         free(pRawCoeffB);
         free(handle);
         currPrm = prm[tpi];
      }
   }

   fclose(fpOutputCSV);

   return fail;
}

int test_main(uint32_t *pProfile)
{
#if !defined(_HOST_BUILD)
   if (TI_cache_init()) {
      TI_memError("DSPLIB_cascadeBiquadHighPrecision");
      return 1;
   }
   else
#else
   printf("_HOST_BUILD is defined.\n");
#endif
   {
      return DSPLIB_cascadeBiquadHighPrecision_d(&pProfile[0], 0);
   }
}

/* high precision form of one stage, the mapping of the kernel written out in double precision */

static void DSPLIB_cascadeBiquadHighPrecision_hpOf(const DSPLIB_F32 *pRaw, DSPLIB_F32 *pHp)
{
   double b0 = (double) pRaw[0];
   double b1 = (double) pRaw[1];
   double b2 = (double) pRaw[2];
   double a1 = (double) pRaw[3];
   double a2 = (double) pRaw[4];

   pHp[0] = (float) (((((0.5 * a1) * a1) * b0) - ((0.5 * a1) * b1)) + (b2 - (a2 * b0)));
   pHp[1] = (float) (-0.5 * a1);
   pHp[2] = (float) (((0.25 * a1) * a1) - a2);
   pHp[3] = (float) b0;
   pHp[4] = (float) (b1 - (a1 * b0));
}

int coverage_test_main()
{
   int32_t                                    testNum         = 1000;
   int32_t                                    currentTestFail = 0;
   int                                        fail            = 0;
   DSPLIB_STATUS                              status;
   DSPLIB_bufParams2D_t                       bufParamsIn, bufParamsOut, bufParamsFilterVar, bufParamsFilterCoeff;
   DSPLIB_bufParams2D_t                       bufParamsTmp;
   DSPLIB_bufParams2D_t                       bufParamsSmooth;
   DSPLIB_cascadeBiquadHighPrecision_InitArgs kerInitArgs;
   DSPLIB_cascadeBiquadHighPrecision_InitArgs initArgsTmp;
   DSPLIB_cascadeBiquadHighPrecision_InitArgs smoothArgs;
   uint32_t                                   numChannels = 2;
   uint32_t                                   numStages   = 2;
   uint32_t                                   dataSize    = 8;
   uint32_t                                   sampleIdx;

   kerInitArgs.funcStyle       = DSPLIB_FUNCTION_NATC;
   kerInitArgs.dataSize        = dataSize;
   kerInitArgs.numChannels     = numChannels;
   kerInitArgs.numStages       = numStages;
   kerInitArgs.enableNChCoeffs = 0;
   kerInitArgs.enableSmoothing = 0;
   kerInitArgs.smoothingCoeff  = 0.5f;

   bufParamsIn.data_type = DSPLIB_FLOAT32;
   bufParamsIn.dim_x     = numChannels;
   bufParamsIn.dim_y     = dataSize;
   bufParamsIn.stride_y  = numChannels * sizeof(DSPLIB_F32);
   bufParamsOut          = bufParamsIn;

   bufParamsFilterVar.data_type = DSPLIB_FLOAT32;
   bufParamsFilterVar.dim_x     = numChannels;
   bufParamsFilterVar.dim_y     = numStages * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS;
   bufParamsFilterVar.stride_y  = numChannels * sizeof(DSPLIB_F32);

   DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(DSPLIB_FLOAT32, numStages, numChannels, 0, 0,
                                                        &bufParamsFilterCoeff);
   DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(DSPLIB_FLOAT32, numStages, numChannels, 0, 1, &bufParamsSmooth);
   smoothArgs                 = kerInitArgs;
   smoothArgs.enableSmoothing = 1;

   DSPLIB_kernelHandle handle               = malloc(DSPLIB_cascadeBiquadHighPrecision_getHandleSize(&kerInitArgs));
   DSPLIB_kernelHandle handleSmooth         = malloc(DSPLIB_cascadeBiquadHighPrecision_getHandleSize(&smoothArgs));
   DSPLIB_F32          in[2 * 8]            = {0};
   DSPLIB_F32          out[2 * 8]           = {0};
   DSPLIB_F32          filterVar[2 * 2 * 2] = {0};
   DSPLIB_F32
   filterCoeff[CASCADE_BIQUAD_HIGH_PRECISION_SMOOTH_SECTIONS * 2 * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS];
   DSPLIB_F32 rawBad[2 * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS];
   DSPLIB_F32 rawCoeff[2 * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS] = {1.0f, 0.0f, 0.0f, 0.0f,  0.0f,
                                                                                  0.5f, 0.1f, 0.2f, -0.3f, 0.1f};

   while (testNum <= 1043) {
      memcpy(rawBad, rawCoeff, sizeof(rawBad));
      initArgsTmp  = kerInitArgs;
      bufParamsTmp = bufParamsIn;

      switch (testNum) {
      case 1000:
         status          = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(NULL, &bufParamsIn, &bufParamsFilterCoeff,
                                                                              &bufParamsFilterVar, &bufParamsOut, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_NULL_POINTER);
         break;

      case 1001:
         bufParamsTmp.data_type = DSPLIB_INT32;
         status = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsTmp, &bufParamsFilterCoeff,
                                                                     &bufParamsFilterVar, &bufParamsOut, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_INVALID_TYPE);
         break;

      case 1002:
         bufParamsTmp           = bufParamsOut;
         bufParamsTmp.data_type = DSPLIB_INT16;
         status = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsIn, &bufParamsFilterCoeff,
                                                                     &bufParamsFilterVar, &bufParamsTmp, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_INVALID_TYPE);
         break;

      case 1003:
         initArgsTmp.funcStyle = 5;
         status = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsIn, &bufParamsFilterCoeff,
                                                                     &bufParamsFilterVar, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1004:
         initArgsTmp.numStages = 0;
         status = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsIn, &bufParamsFilterCoeff,
                                                                     &bufParamsFilterVar, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1005:
         initArgsTmp.enableNChCoeffs = 2;
         status = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsIn, &bufParamsFilterCoeff,
                                                                     &bufParamsFilterVar, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1006:
         initArgsTmp.enableSmoothing = 2;
         status = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsIn, &bufParamsFilterCoeff,
                                                                     &bufParamsFilterVar, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1007:
         bufParamsTmp          = bufParamsOut;
         bufParamsTmp.stride_y = 2 * bufParamsOut.stride_y;
         status = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsIn, &bufParamsFilterCoeff,
                                                                     &bufParamsFilterVar, &bufParamsTmp, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_NOT_IMPLEMENTED);
         break;

      case 1008:
         bufParamsTmp.dim_y = dataSize + 1;
         status = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsTmp, &bufParamsFilterCoeff,
                                                                     &bufParamsFilterVar, &bufParamsOut, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         break;

      case 1009:
         bufParamsTmp       = bufParamsFilterVar;
         bufParamsTmp.dim_y = 1;
         status = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsIn, &bufParamsFilterCoeff,
                                                                     &bufParamsTmp, &bufParamsOut, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         break;

      case 1010:
         bufParamsTmp       = bufParamsFilterCoeff;
         bufParamsTmp.dim_y = 1;
         status             = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsIn, &bufParamsTmp,
                                                                                 &bufParamsFilterVar, &bufParamsOut, &kerInitArgs);
         currentTestFail    = (status != DSPLIB_ERR_INVALID_DIMENSION);
         break;

      case 1011:
         bufParamsTmp.stride_y = 1;
         bufParamsTmp.dim_x    = numChannels;
         {
            DSPLIB_bufParams2D_t bufParamsOutTmp = bufParamsOut;
            bufParamsOutTmp.stride_y             = 1;
            status                               = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(
                                              handle, &bufParamsTmp, &bufParamsFilterCoeff, &bufParamsFilterVar, &bufParamsOutTmp, &kerInitArgs);
         }
         currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         break;

      case 1012:
         status          = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, NULL, &bufParamsFilterCoeff,
                                                                              &bufParamsFilterVar, &bufParamsOut, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_NULL_POINTER);
         break;

      case 1013:
         bufParamsTmp.data_type = DSPLIB_INT32;
         status                 = DSPLIB_cascadeBiquadHighPrecision_init(handle, &bufParamsTmp, &bufParamsFilterCoeff,
                                                                         &bufParamsFilterVar, &bufParamsOut, &kerInitArgs);
         currentTestFail        = (status != DSPLIB_ERR_INVALID_TYPE);
         break;

      case 1014:
         bufParamsTmp          = bufParamsOut;
         bufParamsTmp.stride_y = 2 * bufParamsOut.stride_y;
         status                = DSPLIB_cascadeBiquadHighPrecision_init(handle, &bufParamsIn, &bufParamsFilterCoeff,
                                                                        &bufParamsFilterVar, &bufParamsTmp, &kerInitArgs);
         currentTestFail       = (status != DSPLIB_ERR_NOT_IMPLEMENTED);
         break;

      case 1015:
         status = DSPLIB_cascadeBiquadHighPrecision_exec_checkParams(handle, NULL, filterCoeff, filterVar, out);
         currentTestFail = (status != DSPLIB_ERR_NULL_POINTER);
         break;

      case 1016:
         status          = DSPLIB_cascadeBiquadHighPrecision_exec_checkParams(handle, in, NULL, filterVar, out);
         currentTestFail = (status != DSPLIB_ERR_NULL_POINTER);
         break;

      case 1017:
         status          = DSPLIB_cascadeBiquadHighPrecision_exec_checkParams(handle, in, filterCoeff, NULL, out);
         currentTestFail = (status != DSPLIB_ERR_NULL_POINTER);
         break;

      case 1018:
         status          = DSPLIB_cascadeBiquadHighPrecision_exec_checkParams(handle, in, filterCoeff, filterVar, NULL);
         currentTestFail = (status != DSPLIB_ERR_NULL_POINTER);
         break;

      case 1019:

         /* with smoothing, the smoothing instance rejects a smoothing coefficient above 1 */

         initArgsTmp.enableSmoothing = 1;
         initArgsTmp.smoothingCoeff  = 1.5f;
         status          = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsIn, &bufParamsSmooth,
                                                                              &bufParamsFilterVar, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1020:
         status =
             DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(DSPLIB_FLOAT32, numStages, numChannels, 0, 0, NULL);
         currentTestFail = (status != DSPLIB_ERR_NULL_POINTER);
         break;

      case 1021:
         status = DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(DSPLIB_INT32, numStages, numChannels, 0, 0,
                                                                       &bufParamsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_TYPE);
         break;

      case 1022:
         status =
             DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(DSPLIB_FLOAT32, 0, numChannels, 0, 0, &bufParamsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1023:
         status = DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(DSPLIB_FLOAT32, numStages, numChannels, 3, 0,
                                                                       &bufParamsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1024:

         /* getCoeffBufferDesc: a bad enableSmoothing is rejected, and smoothing adds the state of the smoothing
            instance behind the high precision rows */

         status = DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(DSPLIB_FLOAT32, numStages, numChannels, 0, 2,
                                                                       &bufParamsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         if (currentTestFail == 0) {
            currentTestFail =
                ((bufParamsSmooth.dim_x != 1U) ||
                 (bufParamsSmooth.dim_y != (CASCADE_BIQUAD_HIGH_PRECISION_SMOOTH_SECTIONS * numStages * 5U)) ||
                 (bufParamsSmooth.stride_y != bufParamsFilterCoeff.stride_y));
         }
         break;

      case 1025:

         /* getHandleSize: smoothing adds the handle of the smoothing instance */

         initArgsTmp.enableSmoothing = 1;
         currentTestFail             = (DSPLIB_cascadeBiquadHighPrecision_getHandleSize(&initArgsTmp) <=
                            DSPLIB_cascadeBiquadHighPrecision_getHandleSize(&kerInitArgs))
                                           ? 1
                                           : 0;
         currentTestFail |= (DSPLIB_cascadeBiquadHighPrecision_getHandleSize(NULL) !=
                             DSPLIB_cascadeBiquadHighPrecision_getHandleSize(&kerInitArgs))
                                ? 1
                                : 0;
         break;

      case 1026:

         /* with smoothing, a coefficient buffer without the state of the smoothing instance is rejected */

         initArgsTmp.enableSmoothing = 1;
         status = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsIn, &bufParamsFilterCoeff,
                                                                     &bufParamsFilterVar, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         break;

      case 1027:

         /* with smoothing, the valid buffers and init arguments are accepted */

         initArgsTmp.enableSmoothing = 1;
         status = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handleSmooth, &bufParamsIn, &bufParamsSmooth,
                                                                     &bufParamsFilterVar, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_SUCCESS);
         break;

      case 1028:

         /* set an identity and an active stage, then exec */

         for (sampleIdx = 0U; sampleIdx < (numChannels * dataSize); sampleIdx++) {
            in[sampleIdx] = (DSPLIB_F32) sampleIdx;
         }
         status = DSPLIB_cascadeBiquadHighPrecision_init(handle, &bufParamsIn, &bufParamsFilterCoeff,
                                                         &bufParamsFilterVar, &bufParamsOut, &kerInitArgs);
         if (status == DSPLIB_SUCCESS) {
            status = DSPLIB_cascadeBiquadHighPrecision_set(handle, rawCoeff, filterCoeff);
         }
         if (status == DSPLIB_SUCCESS) {
            status = DSPLIB_cascadeBiquadHighPrecision_exec(handle, in, filterCoeff, filterVar, out);
         }

         /* stage 0 is identity, stage 1 has K = 0.5 and zero state, so y[0] = 0.5 * x[0] */

         currentTestFail = ((status != DSPLIB_SUCCESS) || (out[1] != 0.5f * in[1]));
         break;

      case 1029:

         /* a packed coefficient buffer row pitch (numChannels elements) gives the same output as the padded one
            of getCoeffBufferDesc, per channel sets with a smoothed retune */

         {
            DSPLIB_cascadeBiquadHighPrecision_InitArgs perChArgs = kerInitArgs;
            DSPLIB_bufParams2D_t                       packedDesc;
            DSPLIB_bufParams2D_t                       paddedDesc;
            DSPLIB_F32          packedCoeff[CASCADE_BIQUAD_HIGH_PRECISION_SMOOTH_SECTIONS * 10 * 2];
            DSPLIB_F32         *paddedCoeff;
            DSPLIB_F32          varPacked[2 * 2 * 2] = {0};
            DSPLIB_F32          varPadded[2 * 2 * 2] = {0};
            DSPLIB_F32          outPacked[2 * 8];
            DSPLIB_F32          outPadded[2 * 8];
            DSPLIB_F32          rawPerSetA[2 * 2 * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS];
            DSPLIB_F32          rawPerSetB[2 * 2 * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS];
            DSPLIB_F32          rawA[2 * 2 * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS];
            DSPLIB_F32          rawB[2 * 2 * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS];
            DSPLIB_kernelHandle handlePacked;
            DSPLIB_kernelHandle handlePadded;
            uint32_t            execIdx;
            int32_t             numFailed = 0;

            perChArgs.enableNChCoeffs = 1;
            perChArgs.enableSmoothing = 1;
            perChArgs.smoothingCoeff  = 0.25f;
            handlePacked              = malloc(DSPLIB_cascadeBiquadHighPrecision_getHandleSize(&perChArgs));
            handlePadded              = malloc(DSPLIB_cascadeBiquadHighPrecision_getHandleSize(&perChArgs));
            memset(packedCoeff, 0, sizeof(packedCoeff));

            for (sampleIdx = 0U; sampleIdx < (2U * 2U); sampleIdx++) {
               rawPerSetA[(sampleIdx * 5U) + 0U] = 0.5f + (0.1f * (DSPLIB_F32) sampleIdx);
               rawPerSetA[(sampleIdx * 5U) + 1U] = 0.2f;
               rawPerSetA[(sampleIdx * 5U) + 2U] = 0.1f;
               rawPerSetA[(sampleIdx * 5U) + 3U] = -0.3f + (0.05f * (DSPLIB_F32) sampleIdx);
               rawPerSetA[(sampleIdx * 5U) + 4U] = 0.1f;
               rawPerSetB[(sampleIdx * 5U) + 0U] = 0.9f - (0.1f * (DSPLIB_F32) sampleIdx);
               rawPerSetB[(sampleIdx * 5U) + 1U] = -0.4f;
               rawPerSetB[(sampleIdx * 5U) + 2U] = 0.3f;
               rawPerSetB[(sampleIdx * 5U) + 3U] = 0.2f;
               rawPerSetB[(sampleIdx * 5U) + 4U] = -0.2f;
            }
            numFailed += (int32_t) (DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(
                                        numStages, numChannels, 1, rawPerSetA, rawA) != DSPLIB_SUCCESS);
            numFailed += (int32_t) (DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(
                                        numStages, numChannels, 1, rawPerSetB, rawB) != DSPLIB_SUCCESS);
            for (sampleIdx = 0U; sampleIdx < (numChannels * dataSize); sampleIdx++) {
               in[sampleIdx] = 0.01f * (DSPLIB_F32) ((sampleIdx * 7U) % 23U);
            }

            (void) DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(DSPLIB_FLOAT32, numStages, numChannels, 1, 1,
                                                                        &paddedDesc);
            packedDesc          = paddedDesc;
            packedDesc.stride_y = (int32_t) (numChannels * sizeof(DSPLIB_F32));
            paddedCoeff         = (DSPLIB_F32 *) calloc(paddedDesc.dim_y, (size_t) paddedDesc.stride_y);

            status = (paddedCoeff != NULL) ? DSPLIB_SUCCESS : DSPLIB_ERR_FAILURE;
            if (status == DSPLIB_SUCCESS) {
               status = DSPLIB_cascadeBiquadHighPrecision_init(handlePacked, &bufParamsIn, &packedDesc,
                                                               &bufParamsFilterVar, &bufParamsOut, &perChArgs);
            }
            if (status == DSPLIB_SUCCESS) {
               status = DSPLIB_cascadeBiquadHighPrecision_init(handlePadded, &bufParamsIn, &paddedDesc,
                                                               &bufParamsFilterVar, &bufParamsOut, &perChArgs);
            }
            if (status == DSPLIB_SUCCESS) {
               numFailed +=
                   (int32_t) (DSPLIB_cascadeBiquadHighPrecision_set(handlePacked, rawA, packedCoeff) != DSPLIB_SUCCESS);
               numFailed +=
                   (int32_t) (DSPLIB_cascadeBiquadHighPrecision_set(handlePadded, rawA, paddedCoeff) != DSPLIB_SUCCESS);
               numFailed +=
                   (int32_t) (DSPLIB_cascadeBiquadHighPrecision_set(handlePacked, rawB, packedCoeff) != DSPLIB_SUCCESS);
               numFailed +=
                   (int32_t) (DSPLIB_cascadeBiquadHighPrecision_set(handlePadded, rawB, paddedCoeff) != DSPLIB_SUCCESS);
            }

            currentTestFail = ((status != DSPLIB_SUCCESS) || (numFailed != 0));
            for (execIdx = 0U; (execIdx < 6U) && (currentTestFail == 0); execIdx++) {
               numFailed += (int32_t) (DSPLIB_cascadeBiquadHighPrecision_exec(handlePacked, in, packedCoeff, varPacked,
                                                                              outPacked) != DSPLIB_SUCCESS);
               numFailed += (int32_t) (DSPLIB_cascadeBiquadHighPrecision_exec(handlePadded, in, paddedCoeff, varPadded,
                                                                              outPadded) != DSPLIB_SUCCESS);
               currentTestFail = ((numFailed != 0) || (memcmp(outPacked, outPadded, sizeof(outPacked)) != 0) ||
                                  (memcmp(varPacked, varPadded, sizeof(varPacked)) != 0));
            }

            free(paddedCoeff);
            free(handlePacked);
            free(handlePadded);
         }
         break;

      case 1030:

         /* numChannels * 4 wraps to 4 in 32 bits: a row pitch of 4 bytes must not pass for 0x40000001 channels */

         {
            DSPLIB_cascadeBiquadHighPrecision_InitArgs hugeArgs = kerInitArgs;
            DSPLIB_bufParams2D_t                       hugeIn   = bufParamsIn;
            DSPLIB_bufParams2D_t                       hugeVar  = bufParamsFilterVar;

            hugeArgs.numChannels = 0x40000001U;
            hugeIn.dim_x         = 0x40000001U;
            hugeIn.stride_y      = 4;
            hugeVar.dim_x        = 0x40000001U;
            hugeVar.stride_y     = 4;
            bufParamsTmp         = hugeIn;
            status          = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &hugeIn, &bufParamsFilterCoeff,
                                                                                 &hugeVar, &bufParamsTmp, &hugeArgs);
            currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         }
         break;

      case 1031:

         /* numStages * 5 * 4 wraps to 0 in 32 bits for 0x80000000 stages */

         status = DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(DSPLIB_FLOAT32, 0x80000000U, numChannels, 0, 0,
                                                                       &bufParamsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         break;

      case 1032:

         /* a stride that does not fit in 31 bits, and a buffer of more than 2^32 - 1 elements, are rejected */

         status = DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(DSPLIB_FLOAT32, 0x20000000U, numChannels, 0, 1,
                                                                       &bufParamsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         if (currentTestFail == 0) {
            status = DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(DSPLIB_FLOAT32, 0x01000000U, 0x01000000U, 1,
                                                                          0, &bufParamsTmp);
            currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         }
         if (currentTestFail == 0) {
            status = DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(DSPLIB_FLOAT32, numStages, numChannels, 0, 0,
                                                                          &bufParamsTmp);
            currentTestFail = ((status != DSPLIB_SUCCESS) || (bufParamsTmp.dim_x != 1U) ||
                               (bufParamsTmp.dim_y != (numStages * 5U)) || (bufParamsTmp.stride_y != 4));
         }
         break;

      case 1033:

         /* smoothingCoeff 0 is rejected with smoothing (no ramp could end) and ignored without */

         initArgsTmp.smoothingCoeff  = 0.0f;
         initArgsTmp.enableSmoothing = 1;
         status          = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsIn, &bufParamsSmooth,
                                                                              &bufParamsFilterVar, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         if (currentTestFail == 0) {
            initArgsTmp.enableSmoothing = 0;
            status                      = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(
                                     handle, &bufParamsIn, &bufParamsFilterCoeff, &bufParamsFilterVar, &bufParamsOut, &initArgsTmp);
            currentTestFail = (status != DSPLIB_SUCCESS);
         }
         break;

      case 1034:

         /* without smoothing a second set takes effect at once: the high precision rows are those of the set */

         {
            DSPLIB_F32 rawTarget[2 * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS];
            DSPLIB_F32 hpTarget[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS];
            uint32_t   coeffIdx;

            memcpy(rawTarget, rawCoeff, sizeof(rawTarget));
            rawTarget[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS] = 0.9f;
            status = DSPLIB_cascadeBiquadHighPrecision_init(handle, &bufParamsIn, &bufParamsFilterCoeff,
                                                            &bufParamsFilterVar, &bufParamsOut, &kerInitArgs);
            if (status == DSPLIB_SUCCESS) {
               status = DSPLIB_cascadeBiquadHighPrecision_set(handle, rawCoeff, filterCoeff);
            }
            if (status == DSPLIB_SUCCESS) {
               status = DSPLIB_cascadeBiquadHighPrecision_set(handle, rawTarget, filterCoeff);
            }
            DSPLIB_cascadeBiquadHighPrecision_hpOf(&rawTarget[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS],
                                                   hpTarget);
            currentTestFail = (status != DSPLIB_SUCCESS);
            for (coeffIdx = 0U; coeffIdx < DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS; coeffIdx++) {
               currentTestFail |=
                   (filterCoeff[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS + coeffIdx] != hpTarget[coeffIdx]) ? 1
                                                                                                                  : 0;
            }
         }
         break;

      case 1035:

         /* init again discards the loaded filters and the state is cleared by the application: set and exec after it
            give the output of the first run */

         for (sampleIdx = 0U; sampleIdx < (numChannels * dataSize); sampleIdx++) {
            in[sampleIdx] = 0.01f * (DSPLIB_F32) ((sampleIdx * 3U) % 19U);
         }
         memset(filterVar, 0, sizeof(filterVar));
         status = DSPLIB_cascadeBiquadHighPrecision_init(handle, &bufParamsIn, &bufParamsFilterCoeff,
                                                         &bufParamsFilterVar, &bufParamsOut, &kerInitArgs);
         if (status == DSPLIB_SUCCESS) {
            status = DSPLIB_cascadeBiquadHighPrecision_set(handle, rawCoeff, filterCoeff);
         }
         if (status == DSPLIB_SUCCESS) {
            status = DSPLIB_cascadeBiquadHighPrecision_exec(handle, in, filterCoeff, filterVar, out);
         }
         currentTestFail = ((status != DSPLIB_SUCCESS) || (memcmp(in, out, sizeof(in)) == 0));
         if (currentTestFail == 0) {
            DSPLIB_F32 firstOut[sizeof(out) / sizeof(DSPLIB_F32)];

            memcpy(firstOut, out, sizeof(out));
            memset(filterVar, 0, sizeof(filterVar));
            status = DSPLIB_cascadeBiquadHighPrecision_init(handle, &bufParamsIn, &bufParamsFilterCoeff,
                                                            &bufParamsFilterVar, &bufParamsOut, &kerInitArgs);
            if (status == DSPLIB_SUCCESS) {
               status = DSPLIB_cascadeBiquadHighPrecision_set(handle, rawCoeff, filterCoeff);
            }
            if (status == DSPLIB_SUCCESS) {
               status = DSPLIB_cascadeBiquadHighPrecision_exec(handle, in, filterCoeff, filterVar, out);
            }
            currentTestFail = ((status != DSPLIB_SUCCESS) || (memcmp(firstOut, out, sizeof(out)) != 0));
         }
         break;

      case 1036:

         /* a tiny smoothing coefficient moves the filter slowly: after a retune the first block still uses
            (almost) the old filter, it does not jump to the target */

         {
            DSPLIB_cascadeBiquadHighPrecision_InitArgs slowArgs = kerInitArgs;
            DSPLIB_F32 rawTarget[2 * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS];
            DSPLIB_F32 kStart;

            slowArgs.enableSmoothing = 1;
            slowArgs.smoothingCoeff  = 1.0e-6f;
            memcpy(rawTarget, rawCoeff, sizeof(rawTarget));
            rawTarget[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS] = 0.9f;
            for (sampleIdx = 0U; sampleIdx < (numChannels * dataSize); sampleIdx++) {
               in[sampleIdx] = 0.01f * (DSPLIB_F32) ((sampleIdx * 3U) % 19U);
            }
            memset(filterVar, 0, sizeof(filterVar));
            status = DSPLIB_cascadeBiquadHighPrecision_init(handleSmooth, &bufParamsIn, &bufParamsSmooth,
                                                            &bufParamsFilterVar, &bufParamsOut, &slowArgs);
            if (status == DSPLIB_SUCCESS) {
               status = DSPLIB_cascadeBiquadHighPrecision_set(handleSmooth, rawCoeff, filterCoeff);
            }
            if (status == DSPLIB_SUCCESS) {
               status = DSPLIB_cascadeBiquadHighPrecision_set(handleSmooth, rawTarget, filterCoeff);
            }
            for (sampleIdx = 0U; (sampleIdx < 3U) && (status == DSPLIB_SUCCESS); sampleIdx++) {
               status = DSPLIB_cascadeBiquadHighPrecision_exec(handleSmooth, in, filterCoeff, filterVar, out);
            }

            /* K of stage 1 is its b0, 0.5 at the start and 0.9 at the target */

            kStart          = filterCoeff[(DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS) + 3];
            currentTestFail = ((status != DSPLIB_SUCCESS) || (!(kStart >= 0.5f)) || (kStart > 0.5001f));
         }
         break;

      case 1037:

         /* reorderCoeffs rejects NULL pointers, an invalid flag and zero dimensions */

         status          = DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(numStages, numChannels, 1, NULL, rawBad);
         currentTestFail = (status != DSPLIB_ERR_NULL_POINTER);
         if (currentTestFail == 0) {
            status = DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(numStages, numChannels, 1, rawCoeff, NULL);
            currentTestFail = (status != DSPLIB_ERR_NULL_POINTER);
         }
         if (currentTestFail == 0) {
            status = DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(numStages, numChannels, 2, rawCoeff, rawBad);
            currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         }
         if (currentTestFail == 0) {
            status          = DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(0, numChannels, 0, rawCoeff, rawBad);
            currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         }
         if (currentTestFail == 0) {
            status          = DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(numStages, 0, 0, rawCoeff, rawBad);
            currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         }

         /* numStages * 5 * numChannels above 2^32 - 1 elements is rejected before any element is moved */

         if (currentTestFail == 0) {
            status = DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(0x01000000U, 0x00000100U, 1, rawCoeff, rawBad);
            currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         }
         break;

      case 1038:

         /* reorderCoeffs moves coefficient c of stage i of set j from [j][i][c] to row (i * 5) + c, column j,
            and copies shared coefficients unchanged */

         {
            DSPLIB_F32 rawPerSet[2 * 2 * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS];
            DSPLIB_F32 rawReordered[2 * 2 * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS];
            uint32_t   setIdx;
            uint32_t   rowIdx;

            for (sampleIdx = 0U; sampleIdx < (2U * 2U * 5U); sampleIdx++) {
               rawPerSet[sampleIdx] = (DSPLIB_F32) sampleIdx;
            }
            status =
                DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(numStages, numChannels, 1, rawPerSet, rawReordered);
            currentTestFail = (status != DSPLIB_SUCCESS);
            for (setIdx = 0U; setIdx < numChannels; setIdx++) {
               for (rowIdx = 0U; rowIdx < (numStages * 5U); rowIdx++) {
                  if (rawReordered[(rowIdx * numChannels) + setIdx] !=
                      (DSPLIB_F32) ((setIdx * numStages * 5U) + rowIdx)) {
                     currentTestFail = 1;
                  }
               }
            }
            if (currentTestFail == 0) {
               status =
                   DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(numStages, numChannels, 0, rawCoeff, rawReordered);
               currentTestFail =
                   ((status != DSPLIB_SUCCESS) || (memcmp(rawReordered, rawCoeff, sizeof(rawCoeff)) != 0));
            }
         }
         break;

      case 1039:

         /* with per channel coefficients the old layout of one row per channel, dim_x = numStages * 5 and
            dim_y = 3 * numChannels, is rejected */

         initArgsTmp.enableNChCoeffs = 1;
         bufParamsTmp.data_type      = DSPLIB_FLOAT32;
         bufParamsTmp.dim_x          = numStages * 5U;
         bufParamsTmp.dim_y          = 3U * numChannels;
         bufParamsTmp.stride_y       = (int32_t) (numStages * 5U * sizeof(DSPLIB_F32));
         status          = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsIn, &bufParamsTmp,
                                                                              &bufParamsFilterVar, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         break;

      case 1040:

         /* a row pitch that is not a whole number of elements is rejected */

         bufParamsTmp          = bufParamsFilterVar;
         bufParamsTmp.stride_y = (int32_t) (numChannels * sizeof(DSPLIB_F32)) + 2;
         status = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsIn, &bufParamsFilterCoeff,
                                                                     &bufParamsTmp, &bufParamsOut, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         break;

      case 1041:

         /* an input of more than 2^32 - 1 elements is rejected: 2^31 samples of 2 channels */

         bufParamsTmp.dim_y   = 0x80000000U;
         initArgsTmp.dataSize = 0x80000000U;
         status = DSPLIB_cascadeBiquadHighPrecision_init_checkParams(handle, &bufParamsTmp, &bufParamsFilterCoeff,
                                                                     &bufParamsFilterVar, &bufParamsTmp, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         break;

      case 1042:
      case 1043: {

         /* smoothing, natural C (1042) and optimized (1043): the first set loads at once, a second set ramps over
            1 / smoothingCoeff blocks and ends exactly on the coefficients of a set without smoothing. perfEst follows
            the ramp: a ramp step costs more than the steady state */

         DSPLIB_cascadeBiquadHighPrecision_InitArgs styleArgs = kerInitArgs;
         DSPLIB_F32                                 rawTarget[2 * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS];
         DSPLIB_F32                                 hpFirst[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS];
         DSPLIB_F32                                 hpTarget[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS];
         uint64_t                                   archIdle;
         uint64_t                                   archRamp;
         uint64_t                                   estCycles;
         uint32_t                                   coeffIdx;
         uint32_t                                   blockIdx;

         styleArgs.funcStyle       = (testNum == 1042) ? DSPLIB_FUNCTION_NATC : DSPLIB_FUNCTION_OPTIMIZED;
         styleArgs.enableSmoothing = 1;
         styleArgs.smoothingCoeff  = 0.25f;
         memcpy(rawTarget, rawCoeff, sizeof(rawTarget));
         rawTarget[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS] = 0.9f;
         DSPLIB_cascadeBiquadHighPrecision_hpOf(&rawCoeff[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS], hpFirst);
         DSPLIB_cascadeBiquadHighPrecision_hpOf(&rawTarget[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS],
                                                hpTarget);
         for (sampleIdx = 0U; sampleIdx < (numChannels * dataSize); sampleIdx++) {
            in[sampleIdx] = 0.01f * (DSPLIB_F32) ((sampleIdx * 3U) % 19U);
         }
         memset(filterVar, 0, sizeof(filterVar));
         memset(filterCoeff, 0, sizeof(filterCoeff));

         status = DSPLIB_cascadeBiquadHighPrecision_init(handleSmooth, &bufParamsIn, &bufParamsSmooth,
                                                         &bufParamsFilterVar, &bufParamsOut, &styleArgs);
         if (status == DSPLIB_SUCCESS) {
            status = DSPLIB_cascadeBiquadHighPrecision_set(handleSmooth, rawCoeff, filterCoeff);
         }
         currentTestFail = (status != DSPLIB_SUCCESS);
         for (coeffIdx = 0U; coeffIdx < DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS; coeffIdx++) {
            currentTestFail |=
                (filterCoeff[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS + coeffIdx] != hpFirst[coeffIdx]) ? 1 : 0;
         }
         DSPLIB_cascadeBiquadHighPrecision_perfEst(handleSmooth, &bufParamsIn, &bufParamsSmooth, &bufParamsFilterVar,
                                                   &bufParamsOut, &archIdle, &estCycles);
         if (status == DSPLIB_SUCCESS) {
            status = DSPLIB_cascadeBiquadHighPrecision_set(handleSmooth, rawTarget, filterCoeff);
         }
         DSPLIB_cascadeBiquadHighPrecision_perfEst(handleSmooth, &bufParamsIn, &bufParamsSmooth, &bufParamsFilterVar,
                                                   &bufParamsOut, &archRamp, &estCycles);
         currentTestFail |= ((archRamp <= archIdle) || (estCycles != archRamp)) ? 1 : 0;

         /* the first block of the ramp is between the two filters, the fourth one on the target */

         for (blockIdx = 0U; (blockIdx < 4U) && (status == DSPLIB_SUCCESS); blockIdx++) {
            status = DSPLIB_cascadeBiquadHighPrecision_exec(handleSmooth, in, filterCoeff, filterVar, out);
            if (blockIdx == 0U) {
               currentTestFail |=
                   ((filterCoeff[(2 * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS) - 2] <= hpFirst[3]) ||
                    (filterCoeff[(2 * DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS) - 2] >= hpTarget[3]))
                       ? 1
                       : 0;
            }
         }
         currentTestFail |= (status != DSPLIB_SUCCESS);
         for (coeffIdx = 0U; coeffIdx < DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS; coeffIdx++) {
            currentTestFail |=
                (filterCoeff[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS + coeffIdx] != hpTarget[coeffIdx]) ? 1 : 0;
         }
         break;
      }

      default:
         break;
      }

      fail = ((fail == 1) || (currentTestFail == 1)) ? 1 : 0;

      sprintf(desc, "%s", "COVERAGE TEST");
      TI_profile_add_test(testNum++, 0, 0, 0, currentTestFail, desc);
   }

   free(handle);
   free(handleSmooth);

#if defined(ENABLE_LDRA_COVERAGE)
   /* for every call of DSPLIB_cascadeBiquadHighPrecision_getHandleSize() the execution history is pushed
      as this function is the anchor point for LDRA in .cpp kernel files */

   int32_t handleSize_LDRA = DSPLIB_cascadeBiquadHighPrecision_getHandleSize(&kerInitArgs);
   printf("!!! Pushing final execution history. handleSize_LDRA: %d\n", handleSize_LDRA);
#endif

   return fail;
}

/* main call for individual test projects */

#if !defined(__ONESHOTTEST) && !defined(RTL_TEST)
int main()
{
   int fail = 1;

   uint32_t profile[1024 * 3]; /* up to 1024 test supported */

   DSPLIB_TEST_init();

   fail = test_main(&profile[0]);

#if !defined(NO_PRINTF)
   if (fail == 0)
      printf("Test Pass!\n");
   else
      printf("Test Fail!\n");

   int32_t testIdx;
   for (testIdx = 0; testIdx < test_cases; testIdx++) {
      printf("Test %4d: Cold Cycles = %8d, Warm Cycles = %8d, Warm Cycles WRB = %8d\n", testIdx, profile[3 * testIdx],
             profile[3 * testIdx + 1], profile[3 * testIdx + 2]);
   }
#endif

   fail = coverage_test_main();
   if (fail == 0) {
      printf("Test Pass!\n");
   }
   else {
      printf("Test Fail!\n");
   }

   return fail;
}
#endif
