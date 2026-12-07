// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include <dsplib.h>
#include <math.h>

/* include test infrastructure provided by DSPLIB */

#include "../common/DSPLIB_test.h"

/* include test data for this kernel */

#include "DSPLIB_cascadeBiquadCoeffSmoothing_idat.h"

#if defined(__C7504__) || defined(__C7524__)
__attribute__((section(".l2sramaux"), aligned(64))) int8_t l2auxBuffer[DSPLIB_L2_BUFFER_SIZE];
__attribute__((section(".ddrData"), aligned(64))) int8_t   ddrBuffer[2048 * 1024];

#else
__attribute__((section(".msmcData"), aligned(64))) int8_t msmcBuffer[DSPLIB_L3_RESULTS_BUFFER_SIZE];
__attribute__((section(".ddrData"), aligned(64))) int8_t  ddrBuffer[2048 * 1024];
#endif

/* use volatile to keep compiler from removing this operation */

int16_t volatile volatileSum = 0;

#define CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_WARM_REPS (5U)

/* the optimized kernel must match the natural C kernel bit for bit. The reference model of the test data differs in
   the square root and divides of set and in the rounding of the last bit of the ramp points, so it is compared with
   a tolerance of 4 ulp of the larger magnitude, and 1e-30 absolute */

#define CASCADE_BIQUAD_COEFF_SMOOTHING_REF_ULPS (4.0f)

typedef struct {
   DSPLIB_bufParams2D_t bufParamsState;
   DSPLIB_bufParams2D_t bufParamsOut;
   void                *pState;
   void                *pOut;
   uint64_t             estCycles; /* perfEst of the exec calls of the last run, averaged as the cycles */
} cascadeBiquadCoeffSmoothingBuffers;

/* the model rows are packed, [rows][numSets]; the buffers have a row pitch of their own */

static DSPLIB_F32 *cascadeBiquadCoeffSmoothing_row(void *pBuf, uint32_t rowIdx, uint32_t pitchElems)
{
   return &((DSPLIB_F32 *) pBuf)[rowIdx * pitchElems];
}

/* number of differing elements between the first numRows rows of two buffers with their own pitches; tolUlps = 0
   needs bit equality (a NaN fails) */

static int32_t cascadeBiquadCoeffSmoothing_compare(const DSPLIB_F32 *pA,
                                                   uint32_t          pitchA,
                                                   const DSPLIB_F32 *pB,
                                                   uint32_t          pitchB,
                                                   uint32_t          numRows,
                                                   uint32_t          numCols,
                                                   DSPLIB_F32        tolUlps)
{
   int32_t  numBad = 0;
   uint32_t rowIdx;
   uint32_t colIdx;
   float    a;
   float    b;
   float    mag;
   float    tol;

   for (rowIdx = 0U; rowIdx < numRows; rowIdx++) {
      for (colIdx = 0U; colIdx < numCols; colIdx++) {
         a = pA[(rowIdx * pitchA) + colIdx];
         b = pB[(rowIdx * pitchB) + colIdx];

         if ((a != a) || (b != b)) {
            numBad++;
         }
         else if (tolUlps == 0.0f) {
            numBad += (memcmp(&a, &b, sizeof(float)) != 0) ? 1 : 0;
         }
         else {
            mag = (fabsf(a) > fabsf(b)) ? fabsf(a) : fabsf(b);
            tol = (tolUlps * mag * 1.1920929e-7f) + 1.0e-30f;
            numBad += (fabsf(a - b) > tol) ? 1 : 0;
         }
      }
   }

   return numBad;
}

/* runs init, the sets and numExecReps exec calls the way the reference model does. After every exec call the
   rows of pOut are copied to pTrace, packed, [numExecReps * numStages * 5][numSets] */

static DSPLIB_STATUS cascadeBiquadCoeffSmoothing_run(DSPLIB_kernelHandle                              handle,
                                                     DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs     *pKerInitArgs,
                                                     DSPLIB_cascadeBiquadCoeffSmoothing_testParams_t *pPrm,
                                                     cascadeBiquadCoeffSmoothingBuffers              *pBuf,
                                                     DSPLIB_F32                                      *pTrace,
                                                     int32_t                                          profileType)
{
   DSPLIB_STATUS status;
   uint32_t      execRepCount;
   uint32_t      numRows     = pPrm->numStages * DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS;
   uint32_t      numSets     = (pPrm->enableNChCoeffs == 1U) ? pPrm->numChannels : 1U;
   uint32_t      outPitch    = (uint32_t) pBuf->bufParamsOut.stride_y / (uint32_t) sizeof(DSPLIB_F32);
   uint32_t      totalCycles = 0U;
   uint64_t      totalEst    = 0U;
   uint64_t      archCycles  = 0U;
   uint64_t      estCycles   = 0U;
   uint32_t      rowIdx;
   uint32_t      colIdx;

   cycles[profileType] = 0U;
   pBuf->estCycles     = 0U;

   memset(pBuf->pState, 0, pBuf->bufParamsState.dim_y * pBuf->bufParamsState.stride_y);
   memset(pBuf->pOut, 0, pBuf->bufParamsOut.dim_y * pBuf->bufParamsOut.stride_y);

   status = DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &pBuf->bufParamsState, &pBuf->bufParamsOut,
                                                                pKerInitArgs);

   if (status == DSPLIB_SUCCESS) {
      if (profileType != TI_PROFILE_KERNEL_CN) {
         TI_profile_clear_cycle_count_single(TI_PROFILE_KERNEL_INIT);
         TI_profile_start(TI_PROFILE_KERNEL_INIT);
      }
      DSPLIB_asm(" MARK 0");
      status =
          DSPLIB_cascadeBiquadCoeffSmoothing_init(handle, &pBuf->bufParamsState, &pBuf->bufParamsOut, pKerInitArgs);
      DSPLIB_asm(" MARK 1");
      if (profileType != TI_PROFILE_KERNEL_CN) {
         TI_profile_stop();
      }
   }

   /* initial load: the first set (A) is applied at once, with no ramp, and writes the output coefficients
      directly. it is outside the timed region, so only exec is profiled */

   if ((status == DSPLIB_SUCCESS) && (pPrm->staticRawCoeffA != NULL)) {
      status = DSPLIB_cascadeBiquadCoeffSmoothing_set(handle, pPrm->staticRawCoeffA, pBuf->pState, pBuf->pOut);
   }

   if (status == DSPLIB_SUCCESS) {
      status = DSPLIB_cascadeBiquadCoeffSmoothing_exec_checkParams(handle, pBuf->pState, pBuf->pOut);
   }

   for (execRepCount = 0U; (execRepCount < pPrm->numExecReps) && (status == DSPLIB_SUCCESS); execRepCount++) {
      /* retune: at block retuneBlock, load a second coefficient set (B). the kernel starts a ramp from the
         coefficients in use towards B, taking 1 / smoothingCoeff blocks to settle (or applies B at once when
         smoothing is off or the ramp length is 1) */

      if ((pPrm->staticRawCoeffB != NULL) && (execRepCount == pPrm->retuneBlock)) {
         status = DSPLIB_cascadeBiquadCoeffSmoothing_set(handle, pPrm->staticRawCoeffB, pBuf->pState, pBuf->pOut);
      }
      /* retarget: at block retargetBlock (normally while the ramp towards B is still running), load a third
         set (C). the new ramp starts from the point reached so far, not from B, so the output never jumps */

      if ((status == DSPLIB_SUCCESS) && (pPrm->staticRawCoeffC != NULL) && (execRepCount == pPrm->retargetBlock)) {
         status = DSPLIB_cascadeBiquadCoeffSmoothing_set(handle, pPrm->staticRawCoeffC, pBuf->pState, pBuf->pOut);
      }

      if (status == DSPLIB_SUCCESS) {

         /* the estimate of this exec call, before it runs: it depends on the state the call starts from */

         DSPLIB_cascadeBiquadCoeffSmoothing_perfEst(handle, &pBuf->bufParamsState, &pBuf->bufParamsOut, &archCycles,
                                                    &estCycles);
         totalEst += estCycles;

         TI_profile_clear_cycle_count_single(profileType);
         TI_profile_start(profileType);
         DSPLIB_asm(" MARK 2");
         status = DSPLIB_cascadeBiquadCoeffSmoothing_exec(handle, pBuf->pState, pBuf->pOut);
         DSPLIB_asm(" MARK 3");
         TI_profile_stop();
         totalCycles += (uint32_t) TI_profile_get_cycles(profileType);

         for (rowIdx = 0U; rowIdx < numRows; rowIdx++) {
            for (colIdx = 0U; colIdx < numSets; colIdx++) {
               pTrace[(((execRepCount * numRows) + rowIdx) * numSets) + colIdx] =
                   ((DSPLIB_F32 *) pBuf->pOut)[(rowIdx * outPitch) + colIdx];
            }
         }
      }
   }

   if ((status == DSPLIB_SUCCESS) && (pPrm->numExecReps > 0U)) {
      cycles[profileType] = totalCycles / pPrm->numExecReps;
      pBuf->estCycles     = totalEst / pPrm->numExecReps;
   }

   return status;
}

int DSPLIB_cascadeBiquadCoeffSmoothing_d(uint32_t *pProfile, uint8_t LevelOfFeedback)
{
   int32_t                                          tpi;
   int32_t                                          currentTestFail;
   int32_t                                          fail = 0;
   uint32_t                                         repCount;
   uint32_t                                         numReps;
   uint32_t                                         testNum;
   uint64_t                                         archCycles = 0;
   uint64_t                                         estCycles  = 0;
   int32_t                                          test_cases;
   DSPLIB_cascadeBiquadCoeffSmoothing_testParams_t *prm;
   DSPLIB_cascadeBiquadCoeffSmoothing_testParams_t  currPrm;
   DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs      kerInitArgs;
   cascadeBiquadCoeffSmoothingBuffers               buf;
   cascadeBiquadCoeffSmoothingBuffers               bufCn;
   char                                             desc[256];
   char                                             testPatternString[50];

   DSPLIB_cascadeBiquadCoeffSmoothing_getTestParams(&prm, &test_cases);

   TI_profile_init("DSPLIB_cascadeBiquadCoeffSmoothing");

   FILE *fpOutputCSV = fopen("DSPLIB_cascadeBiquadCoeffSmoothing.csv", "w+");
   fprintf(fpOutputCSV, "Kernel, Test ID, Test type, Bit Width, Parameters, numChannels, numStages, enableNchCoeffs, "
                        "Arch cycles, Estimated cycles, Warm Cache cycles, Est/Warm cycles, Pass/Fail, "
                        "Cold Cycles, Warm Cycles, Warm Cycles WRB\n");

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
         int32_t       numBad            = 0;
         uint32_t      numExecReps       = currPrm.numExecReps;
         uint32_t      numSets           = (currPrm.enableNChCoeffs == 1U) ? currPrm.numChannels : 1U;
         uint32_t      numRows           = currPrm.numStages * DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS;
         uint32_t      warmRepCount;
         uint32_t      traceBytes = numExecReps * numRows * numSets * (uint32_t) sizeof(DSPLIB_F32);
         uint32_t      outPitch;
         uint32_t      statePitch;
         int32_t       handleSize;
         DSPLIB_F32   *pTraceOpt;
         DSPLIB_F32   *pTraceCn;

         currentTestFail = 0;

         kerInitArgs.numChannels     = currPrm.numChannels;
         kerInitArgs.numStages       = currPrm.numStages;
         kerInitArgs.enableNChCoeffs = currPrm.enableNChCoeffs;
         kerInitArgs.outFormat       = currPrm.outFormat;
         kerInitArgs.smoothingCoeff  = currPrm.smoothingCoeff;

         if (DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc(currPrm.dataType, currPrm.numStages,
                                                                   currPrm.numChannels, currPrm.enableNChCoeffs,
                                                                   &buf.bufParamsState) != DSPLIB_SUCCESS) {
            sprintf(TI_test_print_buffer, "\ntestNum %d: DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc FAIL\n",
                    testNum);
            TI_test_print_string(TI_test_print_buffer);
            fail = 1;
            break;
         }

         /* the output buffer is a coefficient buffer of the filtering kernel: rows of numSets elements, padded by
            3 elements when the case asks for a padded row pitch */

         buf.bufParamsOut.data_type = currPrm.dataType;
         buf.bufParamsOut.dim_x     = numSets;
         buf.bufParamsOut.dim_y     = numRows;
         buf.bufParamsOut.stride_y = (int32_t) ((numSets + ((currPrm.outPadded == 1U) ? 3U : 0U)) * sizeof(DSPLIB_F32));
         bufCn                     = buf;
         outPitch                  = (uint32_t) buf.bufParamsOut.stride_y / (uint32_t) sizeof(DSPLIB_F32);
         statePitch                = (uint32_t) buf.bufParamsState.stride_y / (uint32_t) sizeof(DSPLIB_F32);

         handleSize                 = DSPLIB_cascadeBiquadCoeffSmoothing_getHandleSize(&kerInitArgs);
         DSPLIB_kernelHandle handle = malloc(handleSize);

         buf.pState   = TI_memalign(DSPLIB_L2DATA_ALIGNMENT, buf.bufParamsState.dim_y * buf.bufParamsState.stride_y);
         bufCn.pState = malloc(buf.bufParamsState.dim_y * buf.bufParamsState.stride_y);
         buf.pOut     = TI_memalign(DSPLIB_L2DATA_ALIGNMENT, buf.bufParamsOut.dim_y * buf.bufParamsOut.stride_y);
         bufCn.pOut   = malloc(buf.bufParamsOut.dim_y * buf.bufParamsOut.stride_y);
         pTraceOpt    = (DSPLIB_F32 *) malloc(traceBytes);
         pTraceCn     = (DSPLIB_F32 *) malloc(traceBytes);

         if ((handle != NULL) && (buf.pState != NULL) && (bufCn.pState != NULL) && (buf.pOut != NULL) &&
             (bufCn.pOut != NULL) && (pTraceOpt != NULL) && (pTraceCn != NULL)) {

            sprintf(testPatternString, "%s", (currPrm.testPattern == STATIC) ? "STATIC" : "RANDOM");

            /* optimized kernel: cold, warm and warm with write-back runs */

            kerInitArgs.funcStyle = DSPLIB_FUNCTION_OPTIMIZED;
            status_opt =
                cascadeBiquadCoeffSmoothing_run(handle, &kerInitArgs, &currPrm, &buf, pTraceOpt, TI_PROFILE_KERNEL_OPT);

            for (warmRepCount = 0U;
                 (warmRepCount < CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_WARM_REPS) && (status_opt == DSPLIB_SUCCESS);
                 warmRepCount++) {
               status_opt = cascadeBiquadCoeffSmoothing_run(handle, &kerInitArgs, &currPrm, &buf, pTraceOpt,
                                                            TI_PROFILE_KERNEL_OPT_WARM);
            }

            if (status_opt == DSPLIB_SUCCESS) {

               /* get the output coefficient buffer to L1D, so the write-back run starts with it warm */

               int16_t  outSum   = 0;
               int8_t  *pOutTemp = (int8_t *) buf.pOut;
               uint32_t byteIdx;
               for (byteIdx = 0U; byteIdx < (buf.bufParamsOut.dim_y * buf.bufParamsOut.stride_y); byteIdx++) {
                  outSum += *pOutTemp;
                  pOutTemp++;
               }
               volatileSum = outSum;

               status_opt = cascadeBiquadCoeffSmoothing_run(handle, &kerInitArgs, &currPrm, &buf, pTraceOpt,
                                                            TI_PROFILE_KERNEL_OPT_WARMWRB);
            }

            /* natural C kernel */

            if (status_opt == DSPLIB_SUCCESS) {
               kerInitArgs.funcStyle = DSPLIB_FUNCTION_NATC;
               status_nat            = cascadeBiquadCoeffSmoothing_run(handle, &kerInitArgs, &currPrm, &bufCn, pTraceCn,
                                                                       TI_PROFILE_KERNEL_CN);
            }

            /* natural C against optimized: output after every exec call and the final state, bit for bit */

            if ((status_opt == DSPLIB_SUCCESS) && (status_nat == DSPLIB_SUCCESS)) {
               numBad = cascadeBiquadCoeffSmoothing_compare(pTraceOpt, numSets, pTraceCn, numSets,
                                                            numExecReps * numRows, numSets, 0.0f);
               numBad += cascadeBiquadCoeffSmoothing_compare(
                   (DSPLIB_F32 *) buf.pState, statePitch, (DSPLIB_F32 *) bufCn.pState, statePitch,
                   DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_STATE_SECTIONS * numRows, numSets, 0.0f);
               status_nat_vs_opt = (numBad == 0) ? TI_TEST_KERNEL_PASS : TI_TEST_KERNEL_FAIL;
               comparisonDone    = 1;
            }

            /* against the reference model */

            if ((status_opt == DSPLIB_SUCCESS) && (currPrm.staticOut != NULL)) {
               numBad = cascadeBiquadCoeffSmoothing_compare(pTraceOpt, numSets, (const DSPLIB_F32 *) currPrm.staticOut,
                                                            numSets, numExecReps * numRows, numSets,
                                                            CASCADE_BIQUAD_COEFF_SMOOTHING_REF_ULPS);
               if (currPrm.staticState != NULL) {
                  numBad += cascadeBiquadCoeffSmoothing_compare(
                      (DSPLIB_F32 *) buf.pState, statePitch, (const DSPLIB_F32 *) currPrm.staticState, numSets,
                      DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_STATE_SECTIONS * numRows, numSets,
                      CASCADE_BIQUAD_COEFF_SMOOTHING_REF_ULPS);
               }
               status_ref_vs_opt = (numBad == 0) ? TI_TEST_KERNEL_PASS : TI_TEST_KERNEL_FAIL;
               comparisonDone    = 1;
            }
            else if (status_opt == DSPLIB_SUCCESS) {
               status_ref_vs_opt = TI_TEST_KERNEL_PASS;
            }

            if (numBad != 0) {
               sprintf(TI_test_print_buffer, "\ntestNum %d: %d coefficients differ\n", testNum, numBad);
               TI_test_print_string(TI_test_print_buffer);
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
                    "%s generated input | numChannels = %d, numStages = %d, enableNChCoeffs = %d, outFormat = %d, "
                    "numExecReps = %d",
                    testPatternString, currPrm.numChannels, currPrm.numStages, currPrm.enableNChCoeffs,
                    currPrm.outFormat, currPrm.numExecReps);

            /* the estimate of the warm run with write-back is averaged over the same exec calls as its cycles */

            archCycles = buf.estCycles;
            estCycles  = buf.estCycles;

            fprintf(fpOutputCSV,
                    "cascadeBiquadCoeffSmoothing, %d, %d, %d, numChannels:%d numStages:%d enableNChCoeffs:%d, %d, %d, "
                    "%d, %lu, %lu, %lu, %.2f, %d, %d, %d, %d\n",
                    testNum, currPrm.testPattern, 32, currPrm.numChannels, currPrm.numStages, currPrm.enableNChCoeffs,
                    currPrm.numChannels, currPrm.numStages, currPrm.enableNChCoeffs, archCycles, estCycles,
                    cycles[TI_PROFILE_KERNEL_OPT_WARM],
                    ((DSPLIB_F32) estCycles) / ((DSPLIB_F32) (cycles[TI_PROFILE_KERNEL_OPT_WARM] + 1U)),
                    !currentTestFail, pProfile[3 * tpi], pProfile[3 * tpi + 1], pProfile[3 * tpi + 2]);

            TI_profile_add_test(testNum, currPrm.numChannels * currPrm.numStages, archCycles, estCycles,
                                currentTestFail, desc);
         }
         else {
            sprintf(desc, "numChannels=%d, numStages=%d, enableNChCoeffs=%d", currPrm.numChannels, currPrm.numStages,
                    currPrm.enableNChCoeffs);
            TI_profile_skip_test(desc);
         }

         TI_align_free(buf.pState);
         free(bufCn.pState);
         TI_align_free(buf.pOut);
         free(bufCn.pOut);
         free(pTraceOpt);
         free(pTraceCn);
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
      TI_memError("DSPLIB_cascadeBiquadCoeffSmoothing");
      return 1;
   }
   else
#else
   printf("_HOST_BUILD is defined.\n");
#endif
   {
      return DSPLIB_cascadeBiquadCoeffSmoothing_d(&pProfile[0], 0);
   }
}

/* high precision form of a [numStages * 5][1] raw buffer, the mapping of the kernel written out in double precision */

static void DSPLIB_cascadeBiquadCoeffSmoothing_hpOf(const DSPLIB_F32 *pRaw, DSPLIB_F32 *pHp)
{
   uint32_t stageIdx;
   double   b0, b1, b2, a1, a2;

   for (stageIdx = 0U; stageIdx < 2U; stageIdx++) {
      b0 = (double) pRaw[(stageIdx * 5U) + 0U];
      b1 = (double) pRaw[(stageIdx * 5U) + 1U];
      b2 = (double) pRaw[(stageIdx * 5U) + 2U];
      a1 = (double) pRaw[(stageIdx * 5U) + 3U];
      a2 = (double) pRaw[(stageIdx * 5U) + 4U];

      pHp[(stageIdx * 5U) + 0U] = (float) (((((0.5 * a1) * a1) * b0) - ((0.5 * a1) * b1)) + (b2 - (a2 * b0)));
      pHp[(stageIdx * 5U) + 1U] = (float) (-0.5 * a1);
      pHp[(stageIdx * 5U) + 2U] = (float) (((0.25 * a1) * a1) - a2);
      pHp[(stageIdx * 5U) + 3U] = (float) b0;
      pHp[(stageIdx * 5U) + 4U] = (float) (b1 - (a1 * b0));
   }
}

int coverage_test_main()
{
   int32_t                                     testNum         = 1000;
   int32_t                                     currentTestFail = 0;
   int                                         fail            = 0;
   DSPLIB_STATUS                               status;
   DSPLIB_bufParams2D_t                        bufParamsState, bufParamsOut, bufParamsTmp;
   DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs kerInitArgs;
   DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs initArgsTmp;
   DSPLIB_F32                                  smoothingCoeff;
   uint32_t                                    numChannels = 2;
   uint32_t                                    numStages   = 2;
   uint32_t                                    rowIdx;
   char                                        coverageDesc[32];

   kerInitArgs.funcStyle       = DSPLIB_FUNCTION_NATC;
   kerInitArgs.numChannels     = numChannels;
   kerInitArgs.numStages       = numStages;
   kerInitArgs.enableNChCoeffs = 0;
   kerInitArgs.outFormat       = DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_HP;
   kerInitArgs.smoothingCoeff  = 0.5f;

   DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc(DSPLIB_FLOAT32, numStages, numChannels, 0, &bufParamsState);
   bufParamsOut.data_type = DSPLIB_FLOAT32;
   bufParamsOut.dim_x     = 1;
   bufParamsOut.dim_y     = numStages * DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS;
   bufParamsOut.stride_y  = sizeof(DSPLIB_F32);

   DSPLIB_kernelHandle handle = malloc(DSPLIB_cascadeBiquadCoeffSmoothing_getHandleSize(&kerInitArgs));
   DSPLIB_F32          state[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_STATE_SECTIONS * 2 *
                    DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS];
   DSPLIB_F32          out[2 * DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS];
   DSPLIB_F32          outFirst[2 * DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS];

   /* [numStages * 5][1]: stage 0 identity, stage 1 a low pass */

   DSPLIB_F32 rawA[2 * DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS] = {1.0f, 0.0f, 0.0f, 0.0f,  0.0f,
                                                                           0.5f, 0.1f, 0.2f, -0.3f, 0.1f};
   DSPLIB_F32 rawB[2 * DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS] = {0.9f, 0.1f, 0.0f, -0.2f, 0.05f,
                                                                           0.3f, 0.2f, 0.1f, -0.5f, 0.3f};

   memset(state, 0, sizeof(state));

   while (testNum <= 1026) {
      initArgsTmp  = kerInitArgs;
      bufParamsTmp = bufParamsState;

      switch (testNum) {
      case 1000:
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(NULL, &bufParamsState, &bufParamsOut, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_NULL_POINTER);
         break;

      case 1001:
         status = DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, NULL, &bufParamsOut, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_NULL_POINTER);
         break;

      case 1002:
         status = DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsState, NULL, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_NULL_POINTER);
         break;

      case 1003:
         status = DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsState, &bufParamsOut, NULL);
         currentTestFail = (status != DSPLIB_ERR_NULL_POINTER);
         break;

      case 1004:
         bufParamsTmp.data_type = DSPLIB_INT32;
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsTmp, &bufParamsOut, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_INVALID_TYPE);
         break;

      case 1005:
         bufParamsTmp           = bufParamsOut;
         bufParamsTmp.data_type = DSPLIB_INT16;
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsState, &bufParamsTmp, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_INVALID_TYPE);
         break;

      case 1006:
         initArgsTmp.funcStyle = 5;
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsState, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1007:
         initArgsTmp.numStages = 0;
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsState, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1008:
         initArgsTmp.numChannels = 0;
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsState, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1009:
         initArgsTmp.enableNChCoeffs = 2;
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsState, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1010:
         initArgsTmp.outFormat = 2;
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsState, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1011:
         initArgsTmp.smoothingCoeff = 0.0f;
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsState, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1012:
         initArgsTmp.smoothingCoeff = 1.5f;
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsState, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1013:
         initArgsTmp.smoothingCoeff = NAN;
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsState, &bufParamsOut, &initArgsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1014:
         bufParamsTmp.dim_y = bufParamsState.dim_y - 1U;
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsTmp, &bufParamsOut, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         break;

      case 1015:
         bufParamsTmp       = bufParamsOut;
         bufParamsTmp.dim_y = bufParamsOut.dim_y - 1U;
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsState, &bufParamsTmp, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         break;

      case 1016:
         bufParamsTmp          = bufParamsOut;
         bufParamsTmp.stride_y = 2;
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsState, &bufParamsTmp, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         break;

      case 1017:
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsState, &bufParamsOut, &kerInitArgs);
         currentTestFail = (status != DSPLIB_SUCCESS);
         break;

      case 1018:
         status          = DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc(DSPLIB_INT8, numStages, numChannels, 0,
                                                                                 &bufParamsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_TYPE);
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc(DSPLIB_FLOAT32, 0, numChannels, 0, &bufParamsTmp);
         currentTestFail |= (status != DSPLIB_ERR_INVALID_VALUE);
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc(DSPLIB_FLOAT32, numStages, numChannels, 0, NULL);
         currentTestFail |= (status != DSPLIB_ERR_NULL_POINTER);
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc(DSPLIB_FLOAT32, numStages, 33, 1, &bufParamsTmp);
         currentTestFail |=
             ((status != DSPLIB_SUCCESS) || (bufParamsTmp.dim_x != 33U) || ((bufParamsTmp.stride_y % 32) != 0) ||
              (bufParamsTmp.stride_y < 33 * (int32_t) sizeof(DSPLIB_F32)));
         break;

      case 1019:

         /* calcSmoothingCoeff: 1 / N blocks, rounded up so that N steps reach the target */

         status = DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff(20.0f, 48000.0f, 32U, &smoothingCoeff);
         currentTestFail =
             ((status != DSPLIB_SUCCESS) || (smoothingCoeff * 30.0f < 1.0f) || (smoothingCoeff * 29.0f >= 1.0f));
         status = DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff(0.0f, 48000.0f, 32U, &smoothingCoeff);
         currentTestFail |= ((status != DSPLIB_SUCCESS) || (smoothingCoeff != 1.0f));
         status = DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff(0.1f, 48000.0f, 4096U, &smoothingCoeff);
         currentTestFail |= ((status != DSPLIB_SUCCESS) || (smoothingCoeff != 1.0f));
         break;

      case 1020:
         status          = DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff(1.0f, 48000.0f, 32U, NULL);
         currentTestFail = (status != DSPLIB_ERR_NULL_POINTER);
         status          = DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff(-1.0f, 48000.0f, 32U, &smoothingCoeff);
         currentTestFail |= (status != DSPLIB_ERR_INVALID_VALUE);
         status = DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff(1.0f, 0.0f, 32U, &smoothingCoeff);
         currentTestFail |= (status != DSPLIB_ERR_INVALID_VALUE);
         status = DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff(1.0f, 48000.0f, 0U, &smoothingCoeff);
         currentTestFail |= (status != DSPLIB_ERR_INVALID_VALUE);
         status = DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff(1.0e9f, 48000.0f, 1U, &smoothingCoeff);
         currentTestFail |= (status != DSPLIB_ERR_INVALID_VALUE);
         status = DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff(NAN, 48000.0f, 32U, &smoothingCoeff);
         currentTestFail |= (status != DSPLIB_ERR_INVALID_VALUE);
         break;

      case 1021:
         status          = DSPLIB_cascadeBiquadCoeffSmoothing_exec_checkParams(NULL, state, out);
         currentTestFail = (status != DSPLIB_ERR_NULL_POINTER);
         status          = DSPLIB_cascadeBiquadCoeffSmoothing_exec_checkParams(handle, NULL, out);
         currentTestFail |= (status != DSPLIB_ERR_NULL_POINTER);
         status = DSPLIB_cascadeBiquadCoeffSmoothing_exec_checkParams(handle, state, NULL);
         currentTestFail |= (status != DSPLIB_ERR_NULL_POINTER);
         break;

      case 1022:

         /* exec before the first set changes nothing; the first set is loaded at once, and a second set ramps and
            ends on the target */

         for (rowIdx = 0U; rowIdx < 10U; rowIdx++) {
            out[rowIdx]      = 7.0f;
            outFirst[rowIdx] = 7.0f;
         }
         status = DSPLIB_cascadeBiquadCoeffSmoothing_init(handle, &bufParamsState, &bufParamsOut, &kerInitArgs);
         if (status == DSPLIB_SUCCESS) {
            status = DSPLIB_cascadeBiquadCoeffSmoothing_exec(handle, state, out);
         }
         currentTestFail = (status != DSPLIB_SUCCESS) || (memcmp(out, outFirst, sizeof(out)) != 0);

         /* isRamping: no ramp before the first set */

         currentTestFail |= (DSPLIB_cascadeBiquadCoeffSmoothing_isRamping(handle) != 0U);

         /* rawA loads at once, rawB starts a ramp that two exec calls finish at c = 0.5 */

         if (status == DSPLIB_SUCCESS) {
            status = DSPLIB_cascadeBiquadCoeffSmoothing_set(handle, rawA, state, out);
         }
         currentTestFail |= (DSPLIB_cascadeBiquadCoeffSmoothing_isRamping(handle) != 0U);
         if (status == DSPLIB_SUCCESS) {
            status = DSPLIB_cascadeBiquadCoeffSmoothing_set(handle, rawB, state, out);
         }

         /* the second set starts a ramp, and it runs until the second exec call */

         currentTestFail |= (DSPLIB_cascadeBiquadCoeffSmoothing_isRamping(handle) != 1U);
         for (rowIdx = 0U; (rowIdx < 2U) && (status == DSPLIB_SUCCESS); rowIdx++) {
            status = DSPLIB_cascadeBiquadCoeffSmoothing_exec(handle, state, out);
            currentTestFail |= (DSPLIB_cascadeBiquadCoeffSmoothing_isRamping(handle) != ((rowIdx == 0U) ? 1U : 0U));
         }

         /* c = 0.5: the second exec call writes the target, the high precision form of rawB */

         DSPLIB_cascadeBiquadCoeffSmoothing_hpOf(rawB, outFirst);
         currentTestFail |= (status != DSPLIB_SUCCESS) || (memcmp(out, outFirst, sizeof(out)) != 0);
         break;

      case 1023:

         /* the DF output of the first set is the raw coefficients */

         initArgsTmp.outFormat = DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_DF;
         status = DSPLIB_cascadeBiquadCoeffSmoothing_init(handle, &bufParamsState, &bufParamsOut, &initArgsTmp);
         if (status == DSPLIB_SUCCESS) {
            status = DSPLIB_cascadeBiquadCoeffSmoothing_set(handle, rawA, state, out);
         }
         currentTestFail = (status != DSPLIB_SUCCESS) || (memcmp(out, rawA, sizeof(out)) != 0);
         break;

      case 1024:

         /* getStateBufferDesc: a bad enableNChCoeffs, and a buffer of more than 2^32 - 1 elements */

         status = DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc(DSPLIB_FLOAT32, numStages, numChannels, 2,
                                                                        &bufParamsTmp);
         currentTestFail = (status != DSPLIB_ERR_INVALID_VALUE);
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc(DSPLIB_FLOAT32, 0x10000000U, 64U, 1, &bufParamsTmp);
         currentTestFail |= (status != DSPLIB_ERR_INVALID_DIMENSION);

         /* calcSmoothingCoeff: 25 blocks, where 1 / 25 in single precision is below 0.04 and is rounded up */

         status = DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff(25.0f, 48000.0f, 48U, &smoothingCoeff);
         currentTestFail |= ((status != DSPLIB_SUCCESS) || (((double) smoothingCoeff * 25.0) < 1.0) ||
                             (smoothingCoeff * 24.0f >= 1.0f));
         break;

      case 1025:

         /* init_checkParams: a state row stride that is not a whole number of elements */

         bufParamsTmp.stride_y = bufParamsState.stride_y + 2;
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsTmp, &bufParamsOut, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         break;

      case 1026:

         /* init_checkParams: an output buffer of more than 2^32 - 1 elements */

         bufParamsTmp          = bufParamsOut;
         bufParamsTmp.dim_y    = 0x40000000U;
         bufParamsTmp.stride_y = 64;
         status =
             DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(handle, &bufParamsState, &bufParamsTmp, &kerInitArgs);
         currentTestFail = (status != DSPLIB_ERR_INVALID_DIMENSION);
         break;

      default:
         break;
      }

      fail = ((fail == 1) || (currentTestFail == 1)) ? 1 : 0;

      /* the description is not TI_test_print_buffer, which TI_profile_add_test prints into */

      sprintf(coverageDesc, "%s", "COVERAGE TEST");
      TI_profile_add_test(testNum++, 0, 0, 0, currentTestFail, coverageDesc);
   }

   free(handle);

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
