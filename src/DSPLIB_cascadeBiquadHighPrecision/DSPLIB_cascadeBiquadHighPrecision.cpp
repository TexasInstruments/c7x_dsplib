// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "DSPLIB_cascadeBiquadHighPrecision_priv.h"

/* cycle figures of the optimized exec, read from DSPLIB_cascadeBiquadHighPrecision_ci.asm (C7504, cl7x 6.2.1). A
   block figure is the EXCLUSIVE CPU CYCLES of a straight-line block, a loop figure the "Total cycles (est.)" of its
   SOFTWARE PIPELINE INFORMATION, with the kernel prolog and epilog blocks included. A pipelined loop whose trip count
   is below its minimum safe trip count runs the unpipelined twin instead, one block per iteration. Each pass type
   then has a correction measured on Loki (C7504, every test case), the cycles the
   compiler hides in the overlap of the prologs and epilogs with the code around them. The C7524 build has the same
   schedules, its pass setup blocks are 1 to 2 cycles shorter.

   filter passes of one channel group, trip count dataSize:
     4 stages, full group, src 1081: loop 50 + dataSize * 12 (asm 15124), twin 43 per sample below 4 samples;
       entry 17 + 12, exit 11; correction -38
     4 stages, partial group: loop 32 + dataSize * 13 (asm 14044), twin 44 per sample below 2 samples; entry 17 + 12,
       exit 10; correction -38
     3 stages, src 940: loop 15 + n * 11 (asm 16281) over the samples after a peeled first sample (only when
       dataSize = 1); entry 47 + 2, peel 13, loop setup 4 + 6, exit 17; correction -23
     2 stages, src 979: loop 14 + pairs * 16 (asm 17169); entry 22, loop setup 1 + 3, exit 7; correction -12
     1 stage, src 979: loop 6 + pairs * 16 (asm 18830); entry 20, loop setup 2 + 3, exit 3; correction 0
     pair of groups, 2 stages, src 1186: loop 9 + dataSize * 12 (asm 11749), entry 17, exit 11, call 22;
       correction -9
     pair of groups, 1 stage: loop 6 + dataSize * 9 (asm 12496), entry 15, exit 8, call 16; correction -5
   channel group walks:
     filterGroupsQuad_ci (asm 18393): entry 30 + 1 + exit 17; per group 38 + 9 + 9 + 8, per pass of 4 stages
       27 + 8 plus 1 (full) or 2 (partial), the passes after the passes of 4 stages 27 + 2 + 8 with 24 per pass
     filterGroups_ci, inlined in exec_ci (asm 19771) and execPairs_ci (asm 20778): 1 + per group 22 + 2 + 4 (exec)
       or 2 (execPairs), 18 per pass
     filterPairs_ci (asm 12818): 20 + 1 + 17, per pair 25 + 2 + 8
   ramp step, while rampActive = 1: DSPLIB_cascadeBiquadCoeffSmoothing_perfEst of the embedded instance, less the
     call overhead its own test driver measures (SMOOTH_DRIVER), plus SMOOTH_CALL for the call from exec. Every exec
     call adds SMOOTH_FLAG for the test of rampActive, and no call is made with no ramp running; both measured on
     Loki (C7504, the median over the test cases with and without smoothing)
   exec calls:
     exec wrapper 15; exec_ci (asm 19362) 12 + 9 + 7 + 13, then 2 for the passes of 4 stages or 12 for filterGroups_ci;
       correction -14. execPairs_ci (asm 20342) 13 + 9 + 12 + 17, then 2 (passes of 4 stages), 4 + 14 (filterGroups_ci)
       or 4 + 1 (no odd group); correction -36

   estCycles adds no overhead to archCycles */

/* corrections measured on Loki per pass type, subtracted from the block and loop sums: the cycles the compiler hides
   in the overlap of the prologs and epilogs with the code around them */

#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_QUAD (38U)  /* pass of 4 stages */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_PASS3 (23U) /* pass of 3 stages */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_PASS2 (12U) /* pass of 2 stages */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_PASS1 (0U)  /* pass of 1 stage */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_PAIR2 (9U)  /* pass of 2 stages over a pair of channel groups */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_PAIR1 (5U)  /* pass of 1 stage over a pair of channel groups */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_EXEC (14U)  /* exec_ci call */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_EXEC_PAIRS (36U) /* execPairs_ci call */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_SMOOTH_FLAG (7U)      /* test of rampActive in exec, added */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_SMOOTH_CALL (7U)      /* call of the ramp step, added to its estimate */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_SMOOTH_DRIVER (6U)    /* call overhead in the smoothing estimate */

static uint64_t DSPLIB_cascadeBiquadHighPrecision_perfEstLoop(uint64_t tripCnt,
                                                              uint64_t minTrip,
                                                              uint64_t twinCycles,
                                                              uint64_t twinIter,
                                                              uint64_t pipedCycles,
                                                              uint64_t ii)
{
   return (tripCnt < minTrip) ? (twinCycles + (twinIter * tripCnt)) : (pipedCycles + (ii * tripCnt));
}

static uint64_t DSPLIB_cascadeBiquadHighPrecision_perfEstQuadPass(uint64_t dataSize, uint32_t fullGroup)
{
   uint64_t cycles;

   if (fullGroup == 1U) {
      cycles = 17U + DSPLIB_cascadeBiquadHighPrecision_perfEstLoop(dataSize, 4U, 1U, 43U, 12U + 50U, 12U) + 11U;
   }
   else {
      cycles = 17U + DSPLIB_cascadeBiquadHighPrecision_perfEstLoop(dataSize, 2U, 1U, 44U, 12U + 32U, 13U) + 10U;
   }

   return cycles - DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_QUAD;
}

static uint64_t DSPLIB_cascadeBiquadHighPrecision_perfEstStagePass(uint32_t passStages, uint64_t dataSize)
{
   uint64_t numPairs = dataSize / 2U;
   uint64_t peelFirst;
   uint64_t numLoop;
   uint64_t cycles;

   if (passStages == DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP) {
      peelFirst = (dataSize < 2U) ? 1U : 0U;
      numLoop   = dataSize - peelFirst;
      cycles    = (47U + 2U + (13U * peelFirst) + 17U) - DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_PASS3;
      if (numLoop > 0U) {
         cycles += 4U + (15U + (numLoop * 11U)) + 6U;
      }
   }
   else if (passStages == 2U) {
      cycles = (22U + 7U) - DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_PASS2;
      if (numPairs > 0U) {
         cycles += 1U + (14U + (numPairs * 16U)) + 3U;
      }
   }
   else {
      cycles = (20U + 3U) - DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_PASS1;
      if (numPairs > 0U) {
         cycles += 2U + (6U + (numPairs * 16U)) + 3U;
      }
   }

   return cycles;
}

/* the passes of 3, 2 and 1 stages that follow the passes of 4 stages in one channel group */

static uint64_t DSPLIB_cascadeBiquadHighPrecision_perfEstRestPasses(uint32_t numStageGroups,
                                                                    uint32_t stage2Cnt,
                                                                    uint32_t stage1Cnt,
                                                                    uint64_t dataSize,
                                                                    uint64_t perPass,
                                                                    uint64_t walkCycles)
{
   uint64_t cycles = walkCycles;

   if (numStageGroups > 0U) {
      cycles += 6U + ((uint64_t) numStageGroups *
                      (perPass + DSPLIB_cascadeBiquadHighPrecision_perfEstStagePass(
                                     DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP, dataSize)));
   }
   if (stage2Cnt > 0U) {
      cycles +=
          2U + ((uint64_t) stage2Cnt * (perPass + DSPLIB_cascadeBiquadHighPrecision_perfEstStagePass(2U, dataSize)));
   }
   if (stage1Cnt > 0U) {
      cycles += 1U + DSPLIB_cascadeBiquadHighPrecision_perfEstStagePass(1U, dataSize);
   }

   return cycles;
}

/* pass structure of DSPLIB_cascadeBiquadHighPrecision_init_ci */

typedef struct {
   uint32_t numQuadPasses;
   uint32_t numStageGroups;
   uint32_t stage2Cnt;
   uint32_t stage1Cnt;
} DSPLIB_cascadeBiquadHighPrecision_perfEstPasses;

static uint64_t
DSPLIB_cascadeBiquadHighPrecision_perfEstGroupsQuad(const DSPLIB_cascadeBiquadHighPrecision_perfEstPasses *pPasses,
                                                    uint32_t                                               numChannels,
                                                    uint32_t                                               eleCount,
                                                    uint64_t                                               dataSize,
                                                    uint32_t                                               firstGroup,
                                                    uint32_t                                               numGroups)
{
   uint32_t passesLeft = pPasses->numStageGroups + pPasses->stage2Cnt + pPasses->stage1Cnt;
   uint64_t cycles     = 30U + 1U + 17U;
   uint32_t fullGroup;

   for (uint32_t groupIdx = firstGroup; groupIdx < numGroups; groupIdx++) {
      fullGroup = ((numChannels - (groupIdx * eleCount)) >= eleCount) ? 1U : 0U;
      cycles += 38U + 9U + 9U + 8U +
                ((uint64_t) pPasses->numQuadPasses *
                 (27U + 8U + ((fullGroup == 1U) ? 1U : 2U) +
                  DSPLIB_cascadeBiquadHighPrecision_perfEstQuadPass(dataSize, fullGroup)));

      if (passesLeft > 0U) {
         cycles +=
             27U + DSPLIB_cascadeBiquadHighPrecision_perfEstRestPasses(pPasses->numStageGroups, pPasses->stage2Cnt,
                                                                       pPasses->stage1Cnt, dataSize, 24U, 2U + 8U + 2U);
      }
   }

   return cycles;
}

static uint64_t
DSPLIB_cascadeBiquadHighPrecision_perfEstGroups(const DSPLIB_cascadeBiquadHighPrecision_perfEstPasses *pPasses,
                                                uint64_t                                               dataSize,
                                                uint32_t                                               numGroups,
                                                uint64_t                                               groupEnd)
{
   return 1U + ((uint64_t) numGroups *
                (22U + groupEnd +
                 DSPLIB_cascadeBiquadHighPrecision_perfEstRestPasses(pPasses->numStageGroups, pPasses->stage2Cnt,
                                                                     pPasses->stage1Cnt, dataSize, 18U, 2U + 2U)));
}

static uint64_t
DSPLIB_cascadeBiquadHighPrecision_perfEstPairs(uint32_t numStages, uint64_t dataSize, uint32_t numGroupPairs)
{
   uint64_t pairFullCnt   = (uint64_t) numStages / 2U;
   uint64_t pairRemStages = (uint64_t) numStages - (2U * pairFullCnt);
   uint64_t perPair       = 25U + 2U + 8U;

   if (pairFullCnt > 0U) {
      perPair += 2U + (pairFullCnt * ((22U + 17U + (9U + (dataSize * 12U)) + 11U) -
                                      DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_PAIR2));
   }
   if (pairRemStages > 0U) {
      perPair += (1U + 15U + (6U + (dataSize * 9U)) + 8U) - DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_PAIR1;
   }

   return 20U + 1U + 17U + ((uint64_t) numGroupPairs * perPair);
}

void DSPLIB_cascadeBiquadHighPrecision_perfEst(DSPLIB_kernelHandle         handle,
                                               const DSPLIB_bufParams2D_t *bufParamsIn,
                                               const DSPLIB_bufParams2D_t *bufParamsFilterCoeff,
                                               const DSPLIB_bufParams2D_t *bufParamsFilterVar,
                                               const DSPLIB_bufParams2D_t *bufParamsOut,
                                               uint64_t                   *archCycles,
                                               uint64_t                   *estCycles)
{
   DSPLIB_cascadeBiquadHighPrecision_PrivArgs *pKerPrivArgs = (DSPLIB_cascadeBiquadHighPrecision_PrivArgs *) handle;
   uint32_t                                    eleCount     = (uint32_t) DSPLIB_max_simd<DSPLIB_FLOAT32>::value;
   uint32_t                                    numChannels  = pKerPrivArgs->initArgs.numChannels;
   uint32_t                                    numStages    = pKerPrivArgs->initArgs.numStages;
   uint64_t                                    dataSize     = (uint64_t) pKerPrivArgs->initArgs.dataSize;
   uint32_t                                    numGroups    = (numChannels + eleCount - 1U) / eleCount;
   uint32_t numGroupPairs = (pKerPrivArgs->initArgs.enableNChCoeffs == 0U) ? (numGroups / 2U) : 0U;
   uint32_t firstSingle   = 2U * numGroupPairs;
   uint64_t smoothCycles  = 0U;
   uint64_t smoothArch;
   uint64_t smoothEst;
   uint64_t cycles = 15U;
   DSPLIB_cascadeBiquadHighPrecision_perfEstPasses passes;

   (void) bufParamsIn;
   (void) bufParamsFilterCoeff;
   (void) bufParamsFilterVar;
   (void) bufParamsOut;

   /* the pass structure of init_ci, recomputed so that the estimate does not depend on which implementation the
      handle was last initialized for */

   DSPLIB_cascadeBiquadHighPrecision_splitPasses(numStages, &passes.numQuadPasses, &passes.numStageGroups,
                                                 &passes.stage2Cnt, &passes.stage1Cnt);

   /* ramp step of the next exec call: the estimate of the smoothing instance, which includes the call overhead its
      test driver measures */

   if (pKerPrivArgs->rampActive == 1U) {
      DSPLIB_cascadeBiquadCoeffSmoothing_perfEst(DSPLIB_cascadeBiquadHighPrecision_smoothHandle(handle), NULL, NULL,
                                                 &smoothArch, &smoothEst);
      smoothCycles = (smoothEst + (uint64_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_SMOOTH_CALL) -
                     (uint64_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_SMOOTH_DRIVER;
   }

   if (numGroupPairs == 0U) {
      cycles += ((12U + 9U + 7U + 13U) - DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_EXEC) +
                DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_SMOOTH_FLAG + smoothCycles;
      if (passes.numQuadPasses > 0U) {
         cycles += 2U + DSPLIB_cascadeBiquadHighPrecision_perfEstGroupsQuad(&passes, numChannels, eleCount, dataSize,
                                                                            0U, numGroups);
      }
      else {
         cycles += 12U + DSPLIB_cascadeBiquadHighPrecision_perfEstGroups(&passes, dataSize, numGroups, 4U);
      }
   }
   else {
      cycles += ((13U + 9U + 12U + 17U) - DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_CORR_EXEC_PAIRS) +
                DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PE_SMOOTH_FLAG + smoothCycles +
                DSPLIB_cascadeBiquadHighPrecision_perfEstPairs(numStages, dataSize, numGroupPairs);
      if ((firstSingle < numGroups) && (passes.numQuadPasses > 0U)) {
         cycles += 2U + DSPLIB_cascadeBiquadHighPrecision_perfEstGroupsQuad(&passes, numChannels, eleCount, dataSize,
                                                                            firstSingle, numGroups);
      }
      else if (firstSingle < numGroups) {
         cycles +=
             4U + 14U + DSPLIB_cascadeBiquadHighPrecision_perfEstGroups(&passes, dataSize, numGroups - firstSingle, 2U);
      }
      else {
         cycles += 4U + 1U;
      }
   }

   *archCycles = cycles;
   *estCycles  = cycles;
}

/* the init arguments of the smoothing instance: high precision output into the rows the filter reads */

static void DSPLIB_cascadeBiquadHighPrecision_smoothArgs(const DSPLIB_cascadeBiquadHighPrecision_InitArgs *pKerInitArgs,
                                                         DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs      *pSmoothArgs)
{
   pSmoothArgs->funcStyle       = pKerInitArgs->funcStyle;
   pSmoothArgs->numStages       = pKerInitArgs->numStages;
   pSmoothArgs->numChannels     = pKerInitArgs->numChannels;
   pSmoothArgs->enableNChCoeffs = pKerInitArgs->enableNChCoeffs;
   pSmoothArgs->outFormat       = DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_HP;
   pSmoothArgs->smoothingCoeff  = pKerInitArgs->smoothingCoeff;
}

/* the buffer descriptors of the smoothing instance: its state behind the high precision rows of the coefficient
   buffer, its output the high precision rows */

static void DSPLIB_cascadeBiquadHighPrecision_smoothBufs(const DSPLIB_bufParams2D_t *bufParamsFilterCoeff,
                                                         uint32_t                    numStages,
                                                         DSPLIB_bufParams2D_t       *pBufState,
                                                         DSPLIB_bufParams2D_t       *pBufOut)
{
   uint32_t hpRows = numStages * (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS;

   *pBufState       = *bufParamsFilterCoeff;
   pBufState->dim_y = bufParamsFilterCoeff->dim_y - hpRows;
   *pBufOut         = *bufParamsFilterCoeff;
   pBufOut->dim_y   = hpRows;
}

int32_t DSPLIB_cascadeBiquadHighPrecision_getHandleSize(const DSPLIB_cascadeBiquadHighPrecision_InitArgs *pKerInitArgs)
{
   DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs smoothArgs;
   int32_t handleSize = (int32_t) sizeof(DSPLIB_cascadeBiquadHighPrecision_PrivArgs);

   /* with smoothing, the handle of the smoothing instance follows the private arguments, 64-byte aligned */

   if ((pKerInitArgs != NULL) && (pKerInitArgs->enableSmoothing == 1U)) {
      DSPLIB_cascadeBiquadHighPrecision_smoothArgs(pKerInitArgs, &smoothArgs);
      handleSize = (int32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SMOOTH_HANDLE_OFFSET +
                   DSPLIB_cascadeBiquadCoeffSmoothing_getHandleSize(&smoothArgs);
   }

   return handleSize;
}

/* the kernel indexes every buffer with 32-bit element offsets, so rows times row pitch has to fit in 32 bits */

static uint32_t DSPLIB_cascadeBiquadHighPrecision_fitsIndex(const DSPLIB_bufParams2D_t *pBufParams)
{
   uint64_t numElements =
       (uint64_t) pBufParams->dim_y * ((uint64_t) pBufParams->stride_y / (uint64_t) sizeof(DSPLIB_F32));

   return (numElements <= (uint64_t) UINT32_MAX) ? 1U : 0U;
}

DSPLIB_STATUS
DSPLIB_cascadeBiquadHighPrecision_init_checkParams(DSPLIB_kernelHandle         handle,
                                                   const DSPLIB_bufParams2D_t *bufParamsIn,
                                                   const DSPLIB_bufParams2D_t *bufParamsFilterCoeff,
                                                   const DSPLIB_bufParams2D_t *bufParamsFilterVar,
                                                   const DSPLIB_bufParams2D_t *bufParamsOut,
                                                   const DSPLIB_cascadeBiquadHighPrecision_InitArgs *pKerInitArgs)
{
   DSPLIB_STATUS                               status = DSPLIB_SUCCESS;
   uint32_t                                    numCoeffSets;
   uint32_t                                    coeffRows;
   int32_t                                     eleSize = (int32_t) sizeof(DSPLIB_F32);
   DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs smoothArgs;
   DSPLIB_bufParams2D_t                        bufSmoothState;
   DSPLIB_bufParams2D_t                        bufSmoothOut;

   if ((handle == NULL) || (bufParamsIn == NULL) || (bufParamsFilterCoeff == NULL) || (bufParamsFilterVar == NULL) ||
       (bufParamsOut == NULL) || (pKerInitArgs == NULL)) {
      status = DSPLIB_ERR_NULL_POINTER;
   }

   if (status == DSPLIB_SUCCESS) {
      if ((bufParamsIn->data_type != (uint32_t) DSPLIB_FLOAT32) ||
          (bufParamsFilterCoeff->data_type != bufParamsIn->data_type) ||
          (bufParamsFilterVar->data_type != bufParamsIn->data_type) ||
          (bufParamsOut->data_type != bufParamsIn->data_type)) {
         status = DSPLIB_ERR_INVALID_TYPE;
      }
   }

   if (status == DSPLIB_SUCCESS) {
      if ((pKerInitArgs->funcStyle != (int8_t) DSPLIB_FUNCTION_NATC) &&
          (pKerInitArgs->funcStyle != (int8_t) DSPLIB_FUNCTION_OPTIMIZED)) {
         status = DSPLIB_ERR_INVALID_VALUE;
      }
      else if ((pKerInitArgs->dataSize == 0U) || (pKerInitArgs->numChannels == 0U) || (pKerInitArgs->numStages == 0U)) {
         status = DSPLIB_ERR_INVALID_VALUE;
      }
      else if ((pKerInitArgs->enableNChCoeffs != 0U) && (pKerInitArgs->enableNChCoeffs != 1U)) {
         status = DSPLIB_ERR_INVALID_VALUE;
      }
      else if ((pKerInitArgs->enableSmoothing != 0U) && (pKerInitArgs->enableSmoothing != 1U)) {
         status = DSPLIB_ERR_INVALID_VALUE;
      }
      else {
         /* nothing to do here */
      }
   }

   if (status == DSPLIB_SUCCESS) {

      /* enforce same input and output buffer pitch */

      if (bufParamsIn->stride_y != bufParamsOut->stride_y) {
         status = DSPLIB_ERR_NOT_IMPLEMENTED;
      }
   }

   if (status == DSPLIB_SUCCESS) {
      numCoeffSets = (pKerInitArgs->enableNChCoeffs == 1U) ? pKerInitArgs->numChannels : 1U;
      coeffRows    = (pKerInitArgs->enableSmoothing == 1U)
                         ? (1U + (uint32_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_STATE_SECTIONS)
                         : 1U;

      if ((bufParamsIn->dim_x != pKerInitArgs->numChannels) || (bufParamsIn->dim_y != pKerInitArgs->dataSize) ||
          (bufParamsOut->dim_x != pKerInitArgs->numChannels) || (bufParamsOut->dim_y != pKerInitArgs->dataSize)) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else if ((bufParamsFilterVar->dim_x != pKerInitArgs->numChannels) ||
               ((uint64_t) bufParamsFilterVar->dim_y !=
                ((uint64_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS *
                 (uint64_t) pKerInitArgs->numStages))) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else if ((bufParamsFilterCoeff->dim_x != numCoeffSets) ||
               ((uint64_t) bufParamsFilterCoeff->dim_y !=
                ((uint64_t) coeffRows * (uint64_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS *
                 (uint64_t) pKerInitArgs->numStages))) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else if (((int64_t) bufParamsIn->stride_y < ((int64_t) bufParamsIn->dim_x * (int64_t) eleSize)) ||
               ((int64_t) bufParamsFilterVar->stride_y < ((int64_t) bufParamsFilterVar->dim_x * (int64_t) eleSize)) ||
               ((int64_t) bufParamsFilterCoeff->stride_y <
                ((int64_t) bufParamsFilterCoeff->dim_x * (int64_t) eleSize))) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else if (((bufParamsIn->stride_y % eleSize) != 0) || ((bufParamsFilterVar->stride_y % eleSize) != 0) ||
               ((bufParamsFilterCoeff->stride_y % eleSize) != 0)) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else if ((DSPLIB_cascadeBiquadHighPrecision_fitsIndex(bufParamsIn) == 0U) ||
               (DSPLIB_cascadeBiquadHighPrecision_fitsIndex(bufParamsFilterVar) == 0U) ||
               (DSPLIB_cascadeBiquadHighPrecision_fitsIndex(bufParamsFilterCoeff) == 0U)) {
         status = DSPLIB_ERR_INVALID_DIMENSION;
      }
      else {
         /* nothing to do here */
      }
   }

   /* with smoothing, the smoothing instance checks smoothingCoeff and its part of the coefficient buffer */

   if ((status == DSPLIB_SUCCESS) && (pKerInitArgs->enableSmoothing == 1U)) {
      DSPLIB_cascadeBiquadHighPrecision_smoothArgs(pKerInitArgs, &smoothArgs);
      DSPLIB_cascadeBiquadHighPrecision_smoothBufs(bufParamsFilterCoeff, pKerInitArgs->numStages, &bufSmoothState,
                                                   &bufSmoothOut);
      status = DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(
          DSPLIB_cascadeBiquadHighPrecision_smoothHandle(handle), &bufSmoothState, &bufSmoothOut, &smoothArgs);
   }

   return status;
}

DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_exec_checkParams(DSPLIB_kernelHandle handle,
                                                                 const void *restrict pIn,
                                                                 const void *restrict pFilterCoeff,
                                                                 const void *restrict pFilterVar,
                                                                 const void *restrict pOut)
{
   DSPLIB_STATUS status;

   if ((handle == NULL) || (pIn == NULL) || (pFilterCoeff == NULL) || (pFilterVar == NULL) || (pOut == NULL)) {
      status = DSPLIB_ERR_NULL_POINTER;
   }
   else {
      status = DSPLIB_SUCCESS;
   }

   return status;
}

DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_init(DSPLIB_kernelHandle         handle,
                                                     const DSPLIB_bufParams2D_t *bufParamsIn,
                                                     const DSPLIB_bufParams2D_t *bufParamsFilterCoeff,
                                                     const DSPLIB_bufParams2D_t *bufParamsFilterVar,
                                                     const DSPLIB_bufParams2D_t *bufParamsOut,
                                                     const DSPLIB_cascadeBiquadHighPrecision_InitArgs *pKerInitArgs)
{
   DSPLIB_STATUS                               status       = DSPLIB_SUCCESS;
   DSPLIB_cascadeBiquadHighPrecision_PrivArgs *pKerPrivArgs = (DSPLIB_cascadeBiquadHighPrecision_PrivArgs *) handle;
   uint32_t                                    eleSize      = (uint32_t) sizeof(DSPLIB_F32);
   DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs smoothArgs;
   DSPLIB_bufParams2D_t                        bufSmoothState;
   DSPLIB_bufParams2D_t                        bufSmoothOut;

   if (bufParamsIn->data_type != (uint32_t) DSPLIB_FLOAT32) {
      status = DSPLIB_ERR_INVALID_TYPE;
   }
   else if (bufParamsIn->stride_y != bufParamsOut->stride_y) {
      status = DSPLIB_ERR_NOT_IMPLEMENTED;
   }
   else {
      pKerPrivArgs->initArgs           = *pKerInitArgs;
      pKerPrivArgs->dataBufferInPitch  = (uint32_t) bufParamsIn->stride_y / eleSize;
      pKerPrivArgs->dataBufferOutPitch = (uint32_t) bufParamsOut->stride_y / eleSize;
      pKerPrivArgs->filterVarPitch     = (uint32_t) bufParamsFilterVar->stride_y / eleSize;
      pKerPrivArgs->coeffPitch         = (uint32_t) bufParamsFilterCoeff->stride_y / eleSize;
      pKerPrivArgs->numCoeffSets       = (pKerInitArgs->enableNChCoeffs == 1U) ? pKerInitArgs->numChannels : 1U;
      pKerPrivArgs->smoothStateOffset  = pKerInitArgs->numStages *
                                        (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS *
                                        pKerPrivArgs->coeffPitch;
      pKerPrivArgs->rampActive = 0U;

      /* with smoothing, the smoothing instance owns the high precision rows and its state behind them */

      if (pKerInitArgs->enableSmoothing == 1U) {
         DSPLIB_cascadeBiquadHighPrecision_smoothArgs(pKerInitArgs, &smoothArgs);
         DSPLIB_cascadeBiquadHighPrecision_smoothBufs(bufParamsFilterCoeff, pKerInitArgs->numStages, &bufSmoothState,
                                                      &bufSmoothOut);
         status = DSPLIB_cascadeBiquadCoeffSmoothing_init(DSPLIB_cascadeBiquadHighPrecision_smoothHandle(handle),
                                                          &bufSmoothState, &bufSmoothOut, &smoothArgs);
      }
   }

   if (status == DSPLIB_SUCCESS) {
      if (pKerInitArgs->funcStyle == (int8_t) DSPLIB_FUNCTION_NATC) {
         status = DSPLIB_cascadeBiquadHighPrecision_init_cn(handle, bufParamsIn, bufParamsFilterCoeff,
                                                            bufParamsFilterVar, bufParamsOut, pKerInitArgs);

         if (status == DSPLIB_SUCCESS) {
            pKerPrivArgs->execute = DSPLIB_cascadeBiquadHighPrecision_exec_cn;
         }
      }
      else {
         status = DSPLIB_cascadeBiquadHighPrecision_init_ci(handle, bufParamsIn, bufParamsFilterCoeff,
                                                            bufParamsFilterVar, bufParamsOut, pKerInitArgs);

         if (status == DSPLIB_SUCCESS) {
            pKerPrivArgs->execute = (pKerPrivArgs->numGroupPairs > 0U) ? DSPLIB_cascadeBiquadHighPrecision_execPairs_ci
                                                                       : DSPLIB_cascadeBiquadHighPrecision_exec_ci;
         }
      }
   }

   return status;
}

DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_set(DSPLIB_kernelHandle handle,
                                                    const void *restrict pRawCoeff,
                                                    void *restrict pFilterCoeff)
{
   DSPLIB_cascadeBiquadHighPrecision_PrivArgs *pKerPrivArgs = (DSPLIB_cascadeBiquadHighPrecision_PrivArgs *) handle;
   const DSPLIB_F32                           *pRawLocal    = (const DSPLIB_F32 *) pRawCoeff;
   DSPLIB_F32                                 *pCoeffLocal  = (DSPLIB_F32 *) pFilterCoeff;
   uint32_t                                    numStages    = pKerPrivArgs->initArgs.numStages;
   uint32_t                                    numCoeffSets = pKerPrivArgs->numCoeffSets;
   uint32_t                                    coeffPitch   = pKerPrivArgs->coeffPitch;
   uint32_t                                    rowOffset;
   DSPLIB_F32                                  rawStage[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS];
   DSPLIB_F32                                  hpStage[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS];

   if (pKerPrivArgs->initArgs.enableSmoothing == 1U) {

      /* the smoothing instance loads the first set at once and ramps towards the later ones */

      (void) DSPLIB_cascadeBiquadCoeffSmoothing_set(DSPLIB_cascadeBiquadHighPrecision_smoothHandle(handle), pRawCoeff,
                                                    &pCoeffLocal[pKerPrivArgs->smoothStateOffset], pFilterCoeff);
      pKerPrivArgs->rampActive =
          DSPLIB_cascadeBiquadCoeffSmoothing_isRamping(DSPLIB_cascadeBiquadHighPrecision_smoothHandle(handle));
   }
   else {

      /* coefficient c of stage i of set j is row (i * 5) + c, column j, both in pRawCoeff (row pitch numSets) and in
         the high precision rows of the coefficient buffer (row pitch coeffPitch) */

      for (uint32_t setIdx = 0U; setIdx < numCoeffSets; setIdx++) {
         for (uint32_t stageIdx = 0U; stageIdx < numStages; stageIdx++) {
            rowOffset = stageIdx * (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS;

            for (uint32_t coeffIdx = 0U; coeffIdx < DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS; coeffIdx++) {
               rawStage[coeffIdx] = pRawLocal[((rowOffset + coeffIdx) * numCoeffSets) + setIdx];
            }

            DSPLIB_biquadCoeff_convertStage(rawStage, hpStage);

            for (uint32_t coeffIdx = 0U; coeffIdx < DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS; coeffIdx++) {
               pCoeffLocal[((rowOffset + coeffIdx) * coeffPitch) + setIdx] = hpStage[coeffIdx];
            }
         }
      }
   }

   return DSPLIB_SUCCESS;
}

DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_exec(DSPLIB_kernelHandle handle,
                                                     void *restrict pIn,
                                                     void *restrict pFilterCoeff,
                                                     void *restrict pFilterVar,
                                                     void *restrict pOut)
{
   DSPLIB_STATUS status;

   DSPLIB_cascadeBiquadHighPrecision_PrivArgs *pKerPrivArgs = (DSPLIB_cascadeBiquadHighPrecision_PrivArgs *) handle;

   status = pKerPrivArgs->execute(handle, pIn, pFilterCoeff, pFilterVar, pOut);

   return status;
}
