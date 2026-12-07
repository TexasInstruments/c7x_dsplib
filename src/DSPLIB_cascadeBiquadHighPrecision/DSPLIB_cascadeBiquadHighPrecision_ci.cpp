// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "../common/c71/DSPLIB_inlines.h"
#include "DSPLIB_cascadeBiquadHighPrecision_priv.h"

/*******************************************************************************
 *
 * INITIALIZATION FUNCTION
 *
 ******************************************************************************/

DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_init_ci(DSPLIB_kernelHandle         handle,
                                                        const DSPLIB_bufParams2D_t *bufParamsIn,
                                                        const DSPLIB_bufParams2D_t *bufParamsFilterCoeff,
                                                        const DSPLIB_bufParams2D_t *bufParamsFilterVar,
                                                        const DSPLIB_bufParams2D_t *bufParamsOut,
                                                        const DSPLIB_cascadeBiquadHighPrecision_InitArgs *pKerInitArgs)
{
   typedef c7x::make_full_vector<DSPLIB_F32>::type vec;

   DSPLIB_cascadeBiquadHighPrecision_PrivArgs *pKerPrivArgs = (DSPLIB_cascadeBiquadHighPrecision_PrivArgs *) handle;
   uint8_t                                    *pBlock       = pKerPrivArgs->bufPblock;
   uint32_t                                    dataSize     = pKerPrivArgs->initArgs.dataSize;
   uint32_t                                    numStages    = pKerPrivArgs->initArgs.numStages;
   uint32_t                                    numChannels  = pKerPrivArgs->initArgs.numChannels;
   uint32_t                                    inPitch      = pKerPrivArgs->dataBufferInPitch;
   uint32_t                                    outPitch     = pKerPrivArgs->dataBufferOutPitch;
   uint32_t                                    coeffPitch   = pKerPrivArgs->coeffPitch;
   uint32_t                                    eleCount     = c7x::element_count_of<vec>::value;
   uint32_t                                    groupLanes   = (numChannels < eleCount) ? numChannels : eleCount;
   uint32_t                                    pairChannels;
   uint32_t                                    restStages;
   __SE_TEMPLATE_v1                            seRows;
   __SE_TEMPLATE_v1                            seQuad;
   __SE_TEMPLATE_v1                            seIn;
   __SA_TEMPLATE_v1                            saOut;

   (void) bufParamsIn;
   (void) bufParamsFilterCoeff;
   (void) bufParamsFilterVar;
   (void) bufParamsOut;
   (void) pKerInitArgs;

   /* channels map onto the vector lanes, one vector of channels per channel group */

   pKerPrivArgs->numChannelGroups = (numChannels + eleCount - 1U) / eleCount;

   /* passes of four stages with the coefficients streamed every sample, then at most one pass of three and one
      pass of two or one stage, see splitPasses */

   DSPLIB_cascadeBiquadHighPrecision_splitPasses(numStages, &pKerPrivArgs->numQuadPasses, &pKerPrivArgs->numStageGroups,
                                                 &pKerPrivArgs->stage2Cnt, &pKerPrivArgs->stage1Cnt);
   restStages = numStages - (4U * pKerPrivArgs->numQuadPasses);

   /* SE0 of the filter passes: rows of the high precision section (stage, then coefficient [Fb, Gaa, Gab, K, Fa]) in
      the order the passes consume them, then channel groups. Opened once per exec. Per-channel coefficients: a row
      holds one coefficient of every channel, so one vector is one coefficient of the channels of a channel group,
      without a transpose; the lanes of the last, partial channel group past the last channel read as zero (DECDIM) */

   seRows         = __gen_SE_TEMPLATE_v1();
   seRows.ELETYPE = c7x::se_eletype<vec>::value;
   seRows.VECLEN  = c7x::se_veclen<vec>::value;
   seRows.DIMFMT  = __SE_DIMFMT_3D;
   seRows.ICNT1   = numStages * (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS;
   seRows.DIM1    = (int32_t) coeffPitch;
   seRows.ICNT2   = pKerPrivArgs->numChannelGroups;

   if (pKerPrivArgs->initArgs.enableNChCoeffs == 1U) {
      seRows.ICNT0         = groupLanes;
      seRows.DIM2          = (int32_t) eleCount;
      seRows.DECDIM1       = __SE_DECDIM_DIM2;
      seRows.DECDIM1_WIDTH = numChannels;
   }
   else {

      /* shared coefficients: one element per row, duplicated to every lane, and the same rows again for every
         channel group */

      seRows.ICNT0  = 1U;
      seRows.DIM2   = 0;
      seRows.ELEDUP = c7x::se_eledup<DSPLIB_F32>::value;
   }

   *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SE_ROWS_OFFSET) = seRows;

   /* SE0 and SE1 of the passes of four stages: the 10 coefficient rows of two stages, read again for every sample,
      then the same rows of the next pass (DIM3). SE0 opened on the first two stages of the first pass and SE1 on the
      last two, once per channel group; ICNT0 is set to the channels of the group at exec (per-channel coefficients)
      or stays 1 (shared coefficients) */

   seQuad        = seRows;
   seQuad.ICNT1  = 2U * (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS;
   seQuad.ICNT2  = dataSize;
   seQuad.DIM2   = 0;
   seQuad.DIMFMT = __SE_DIMFMT_4D;
   seQuad.ICNT3  = pKerPrivArgs->numQuadPasses;
   seQuad.DIM3   = (int32_t) (4U * (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS * coeffPitch);

   if (pKerPrivArgs->initArgs.enableNChCoeffs == 1U) {
      seQuad.DECDIM1       = __SE_DECDIM_DIM0;
      seQuad.DECDIM1_WIDTH = 0U;
   }

   *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SE_QUAD_OFFSET) = seQuad;

   /* SE0 of the passes after the passes of four: the coefficient rows of the remaining stages of one channel group,
      opened once per channel group */

   seQuad.DIMFMT = __SE_DIMFMT_3D;
   seQuad.ICNT3  = 0U;
   seQuad.DIM3   = 0;
   seQuad.ICNT1  = restStages * (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS;
   seQuad.ICNT2  = 1U;
   *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SE_REST_OFFSET) = seQuad;

   /* SE1 of the filter passes: the samples of the channels of a channel group, one vector per sample. ICNT0 is set
      to the channels of the group at exec, opened once per channel group and reset onto the output buffer before
      each later pass */

   seIn         = __gen_SE_TEMPLATE_v1();
   seIn.ELETYPE = c7x::se_eletype<vec>::value;
   seIn.VECLEN  = c7x::se_veclen<vec>::value;
   seIn.DIMFMT  = __SE_DIMFMT_2D;
   seIn.ICNT0   = groupLanes;
   seIn.ICNT1   = dataSize;
   seIn.DIM1    = (int32_t) inPitch;
   *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SE_IN_OFFSET) = seIn;

   /* SA0 of the filter passes: the output samples of every pass of every channel group, one vector per sample.
      Samples, then passes over the same rows, then channel groups; the lanes of the last, partial channel group past
      the last channel are masked by DECDIM. Opened once per exec */

   /* shared coefficients: the channel groups are filtered two at a time, the first one of a pair full, the second one
      possibly partial, so that two independent state rings share the coefficient registers. A last, odd channel group
      is filtered alone */

   pKerPrivArgs->numGroupPairs =
       (pKerPrivArgs->initArgs.enableNChCoeffs == 0U) ? (pKerPrivArgs->numChannelGroups / 2U) : 0U;
   pairChannels = 2U * pKerPrivArgs->numGroupPairs * eleCount;

   saOut        = __gen_SA_TEMPLATE_v1();
   saOut.VECLEN = c7x::sa_veclen<vec>::value;
   saOut.DIMFMT = __SA_DIMFMT_4D;
   saOut.ICNT0  = groupLanes;
   saOut.ICNT1  = dataSize;
   saOut.DIM1   = (int32_t) outPitch;
   saOut.ICNT2 =
       pKerPrivArgs->numQuadPasses + pKerPrivArgs->numStageGroups + pKerPrivArgs->stage2Cnt + pKerPrivArgs->stage1Cnt;
   saOut.DIM2          = 0;
   saOut.ICNT3         = pKerPrivArgs->numChannelGroups - (2U * pKerPrivArgs->numGroupPairs);
   saOut.DIM3          = (int32_t) eleCount;
   saOut.DECDIM1       = __SA_DECDIM_DIM3;
   saOut.DECDIM1_WIDTH = numChannels - pairChannels;
   *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SA_OUT_OFFSET) = saOut;

   /* SA0 and SA1 of the pair passes: the output samples of every pass of the first (SA0) and second (SA1) channel
      group of every pair. The second channel group of the last pair may be partial, its lanes past the last channel
      are masked by DECDIM. Opened once per exec, with the first and second channel group of the first pair as base */

   if (pKerPrivArgs->numGroupPairs > 0U) {
      saOut.ICNT2         = (numStages + 1U) / 2U;
      saOut.ICNT0         = eleCount;
      saOut.ICNT3         = pKerPrivArgs->numGroupPairs;
      saOut.DIM3          = (int32_t) (2U * eleCount);
      saOut.DECDIM1_WIDTH = numChannels;
      *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SA_EVEN_OFFSET) = saOut;

      saOut.DECDIM1_WIDTH = numChannels - eleCount;
      *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SA_ODD_OFFSET) = saOut;
   }

   return DSPLIB_SUCCESS;
}

/*******************************************************************************
 *
 * FILTER PASSES
 *
 ******************************************************************************/

/* the five coefficient vectors of one stage, the next five rows of the SE0 stream: with per-channel coefficients one
   coefficient of the channels of the group per vector (the lanes past the last channel read as zero), with shared
   coefficients one coefficient duplicated to every lane */

template <typename vecType>
static inline void
DSPLIB_cascadeBiquadHighPrecision_loadStageCoeffs_ci(vecType &fb, vecType &gaa, vecType &gab, vecType &k, vecType &fa)
{
   fb  = c7x::strm_eng<0, vecType>::get_adv();
   gaa = c7x::strm_eng<0, vecType>::get_adv();
   gab = c7x::strm_eng<0, vecType>::get_adv();
   k   = c7x::strm_eng<0, vecType>::get_adv();
   fa  = c7x::strm_eng<0, vecType>::get_adv();
}

/* one stage of one sample for every channel of the group, in single precision and in the order of the natural C
   code: y = (K x + Sa), Sa' = ((Fa x + Sb) + Gaa Sa), Sb' = ((Fb x + Gab Sa) + Gaa Sb). Fa x + Sb is off the state
   ring, so Sa and Sb each carry one VMPYSP and one VADDSP per sample. Sb' comes first: same results, but the
   schedules of the pair and 4 stage loops need fewer registers */

template <typename vecType>
static inline vecType DSPLIB_cascadeBiquadHighPrecision_stage_ci(vecType  stageIn,
                                                                 vecType &sa,
                                                                 vecType &sb,
                                                                 vecType  fb,
                                                                 vecType  gaa,
                                                                 vecType  gab,
                                                                 vecType  k,
                                                                 vecType  fa)
{
   vecType sbNext = ((fb * stageIn) + (gab * sa)) + (gaa * sb);
   vecType outVec = (k * stageIn) + sa;
   vecType saNext = ((fa * stageIn) + sb) + (gaa * sa);

   sa = saNext;
   sb = sbNext;

   return outVec;
}

/* filters one block of one channel group through NUM_STAGES consecutive stages, with the coefficients and stage
   states in registers for the whole block. Each lane is one channel and every stage evaluates the natural C order
   of stage_ci, except for Sa' of the first two stages of the 3 stage loop. The coefficients of the stages of the
   pass come from the SE0 stream.
   - 3 stages: one sample per iteration, 15 coefficient + 6 state vectors stay in registers: ii 11, see the loop
     below. A block of one sample, below the 2 iterations the pipelined loop needs, is filtered as a straight-line
     step
   - 1 or 2 stages: two samples per iteration, sample A writes the alternate states saA / sbA and sample B writes
     them back into sa / sb, so no state copy sits on the ring: ii 16 per pair, 8 per sample. An odd block filters
     its first sample as a straight-line step, so the loop runs whole pairs
   The samples come from the SE1 stream, the input for the first pass and the output buffer for every later
   pass. The SE reads ahead of the stores of the pass, but a row is only stored by the iteration that read it, after
   it read it, so every row the stream reads still holds the samples of the previous pass */

template <uint32_t NUM_STAGES>
static void DSPLIB_cascadeBiquadHighPrecision_filterPass_ci(DSPLIB_F32 *pOut,
                                                            uint32_t    dataSize,
                                                            __vpred     chMask,
                                                            DSPLIB_F32 *pStageVar,
                                                            uint32_t    varPitch)
{
   typedef c7x::make_full_vector<DSPLIB_F32>::type vec;

   uint32_t peelFirst = (NUM_STAGES == DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP)
                            ? ((dataSize < 2U) ? 1U : 0U)
                            : (dataSize & 1U);
   int32_t  numLoop   = (int32_t) (dataSize - peelFirst);
   vec      fb1, gaa1, gab1, k1, fa1;
   vec      fb2  = (vec) 0;
   vec      gaa2 = (vec) 0;
   vec      gab2 = (vec) 0;
   vec      k2   = (vec) 0;
   vec      fa2  = (vec) 0;
   vec      fb3  = (vec) 0;
   vec      gaa3 = (vec) 0;
   vec      gab3 = (vec) 0;
   vec      k3   = (vec) 0;
   vec      fa3  = (vec) 0;
   vec      sa1;
   vec      sb1;
   vec      sa2 = (vec) 0;
   vec      sb2 = (vec) 0;
   vec      sa3 = (vec) 0;
   vec      sb3 = (vec) 0;

   /* coefficients [Fb, Gaa, Gab, K, Fa] and states (rows Sa, Sb) of each stage of the pass */

   DSPLIB_cascadeBiquadHighPrecision_loadStageCoeffs_ci<vec>(fb1, gaa1, gab1, k1, fa1);
   sa1 = __vload_pred(chMask, (vec *) pStageVar);
   sb1 = __vload_pred(chMask, (vec *) &pStageVar[varPitch]);

   if (NUM_STAGES >= DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_PAIR) {
      DSPLIB_cascadeBiquadHighPrecision_loadStageCoeffs_ci<vec>(fb2, gaa2, gab2, k2, fa2);
      sa2 = __vload_pred(chMask, (vec *) &pStageVar[2U * varPitch]);
      sb2 = __vload_pred(chMask, (vec *) &pStageVar[3U * varPitch]);
   }

   if (NUM_STAGES >= DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP) {
      DSPLIB_cascadeBiquadHighPrecision_loadStageCoeffs_ci<vec>(fb3, gaa3, gab3, k3, fa3);
      sa3 = __vload_pred(chMask, (vec *) &pStageVar[4U * varPitch]);
      sb3 = __vload_pred(chMask, (vec *) &pStageVar[5U * varPitch]);
   }

   /* the first sample as a straight-line step, see above */

   if (peelFirst != 0U) {
      vec peelVec = c7x::strm_eng<1, vec>::get_adv();

      peelVec = DSPLIB_cascadeBiquadHighPrecision_stage_ci<vec>(peelVec, sa1, sb1, fb1, gaa1, gab1, k1, fa1);
      if (NUM_STAGES >= DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_PAIR) {
         peelVec = DSPLIB_cascadeBiquadHighPrecision_stage_ci<vec>(peelVec, sa2, sb2, fb2, gaa2, gab2, k2, fa2);
      }
      if (NUM_STAGES >= DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP) {
         peelVec = DSPLIB_cascadeBiquadHighPrecision_stage_ci<vec>(peelVec, sa3, sb3, fb3, gaa3, gab3, k3, fa3);
      }

      __vpred peelMask = c7x::strm_agen<0, vec>::get_vpred();
      vec    *pPeelRow = c7x::strm_agen<0, vec>::get_adv(pOut);
      __vstore_pred(peelMask, pPeelRow, peelVec);
   }

   if ((NUM_STAGES == DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP) && (numLoop > 0)) {

      /* 3 stages, one sample per iteration; 18 VMPYSP need 9 cycles of .M2/.N2. With every Sa' in the natural C
         order the rings bind at 9, but no schedule below ii 13 fits in the registers. Sa' of the first two stages
         keeps the order ((Fa x + Gaa Sa) + Sb): their rings Sa -> Gaa Sa -> + Fa x -> + Sb -> Sa (with the state
         copy) bind at 11, and the schedule lands at ii 11. These two stages round Sa' differently from the natural
         C code, within the tolerance of the test. At least 2 iterations, so the unpipelined twin is not needed */

#pragma LOOP_NO_ALIAS
#pragma MUST_ITERATE(2, , )
      for (int32_t sampleIdx = 0; sampleIdx < numLoop; sampleIdx++) {
         vec stageIn  = c7x::strm_eng<1, vec>::get_adv();
         vec stageOut = (k1 * stageIn) + sa1;
         vec saNext   = ((fa1 * stageIn) + sb1) + (gaa1 * sa1);
         vec sbNext   = ((fb1 * stageIn) + (gab1 * sa1)) + (gaa1 * sb1);
         sa1          = saNext;
         sb1          = sbNext;

         stageIn  = stageOut;
         stageOut = (k2 * stageIn) + sa2;
         saNext   = ((fa2 * stageIn) + sb2) + (gaa2 * sa2);
         sbNext   = ((fb2 * stageIn) + (gab2 * sa2)) + (gaa2 * sb2);
         sa2      = saNext;
         sb2      = sbNext;

         stageIn  = stageOut;
         stageOut = (k3 * stageIn) + sa3;
         saNext   = ((fa3 * stageIn) + (gaa3 * sa3)) + sb3;
         sbNext   = ((fb3 * stageIn) + (gab3 * sa3)) + (gaa3 * sb3);
         sa3      = saNext;
         sb3      = sbNext;

         __vpred outMask = c7x::strm_agen<0, vec>::get_vpred();
         vec    *pOutRow = c7x::strm_agen<0, vec>::get_adv(pOut);
         __vstore_pred(outMask, pOutRow, stageOut);
      }
   }

   if ((NUM_STAGES < DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP) && (numLoop > 0)) {

      /* 1 or 2 stages, two samples per iteration: the longest ring runs Sa -> Gab Sa -> + Fb x -> + Gaa Sb -> Sb,
         then Sb -> + Fa x -> + Gaa Sa -> Sa, VMPYSP 4 + VADDSP 3 + VADDSP 3 + VADDSP 3 + VADDSP 3 = 16 per pair,
         so ii 16, 8 per sample; at 2 stages the 24 VMPYSP of a pair need 12 cycles of .M2/.N2. Both rows are read
         before either is written, and each row is read once */

      int32_t numPairs = numLoop >> 1;

#pragma LOOP_NO_ALIAS
#pragma MUST_ITERATE(1, , )
      for (int32_t pairIdx = 0; pairIdx < numPairs; pairIdx++) {
         vec stageVecA = c7x::strm_eng<1, vec>::get_adv();
         vec stageVecB = c7x::strm_eng<1, vec>::get_adv();
         vec saA1;
         vec sbA1;
         vec saA2;
         vec sbA2;

         /* sample A, states sa -> saA, in the natural C order */

         saA1      = ((fa1 * stageVecA) + sb1) + (gaa1 * sa1);
         sbA1      = ((fb1 * stageVecA) + (gab1 * sa1)) + (gaa1 * sb1);
         stageVecA = (k1 * stageVecA) + sa1;
         saA2      = sa2;
         sbA2      = sb2;
         if (NUM_STAGES >= DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_PAIR) {
            saA2      = ((fa2 * stageVecA) + sb2) + (gaa2 * sa2);
            sbA2      = ((fb2 * stageVecA) + (gab2 * sa2)) + (gaa2 * sb2);
            stageVecA = (k2 * stageVecA) + sa2;
         }

         /* sample B, states saA -> sa */

         sa1       = ((fa1 * stageVecB) + sbA1) + (gaa1 * saA1);
         sb1       = ((fb1 * stageVecB) + (gab1 * saA1)) + (gaa1 * sbA1);
         stageVecB = (k1 * stageVecB) + saA1;
         if (NUM_STAGES >= DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_PAIR) {
            sa2       = ((fa2 * stageVecB) + sbA2) + (gaa2 * saA2);
            sb2       = ((fb2 * stageVecB) + (gab2 * saA2)) + (gaa2 * sbA2);
            stageVecB = (k2 * stageVecB) + saA2;
         }

         __vpred outMask = c7x::strm_agen<0, vec>::get_vpred();
         vec    *pOutRow = c7x::strm_agen<0, vec>::get_adv(pOut);
         __vstore_pred(outMask, pOutRow, stageVecA);
         outMask = c7x::strm_agen<0, vec>::get_vpred();
         pOutRow = c7x::strm_agen<0, vec>::get_adv(pOut);
         __vstore_pred(outMask, pOutRow, stageVecB);
      }
   }

   /* states for the next block */

   __vstore_pred(chMask, (vec *) pStageVar, sa1);
   __vstore_pred(chMask, (vec *) &pStageVar[varPitch], sb1);

   if (NUM_STAGES >= DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_PAIR) {
      __vstore_pred(chMask, (vec *) &pStageVar[2U * varPitch], sa2);
      __vstore_pred(chMask, (vec *) &pStageVar[3U * varPitch], sb2);
   }

   if (NUM_STAGES >= DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP) {
      __vstore_pred(chMask, (vec *) &pStageVar[4U * varPitch], sa3);
      __vstore_pred(chMask, (vec *) &pStageVar[5U * varPitch], sb3);
   }
}

/* one stage of one sample with its five coefficient vectors read from the SE_NUM stream, see stage_ci */

template <int32_t SE_NUM, typename vecType>
static inline vecType DSPLIB_cascadeBiquadHighPrecision_streamStage_ci(vecType stageIn, vecType &sa, vecType &sb)
{
   vecType fb  = c7x::strm_eng<SE_NUM, vecType>::get_adv();
   vecType gaa = c7x::strm_eng<SE_NUM, vecType>::get_adv();
   vecType gab = c7x::strm_eng<SE_NUM, vecType>::get_adv();
   vecType k   = c7x::strm_eng<SE_NUM, vecType>::get_adv();
   vecType fa  = c7x::strm_eng<SE_NUM, vecType>::get_adv();

   return DSPLIB_cascadeBiquadHighPrecision_stage_ci<vecType>(stageIn, sa, sb, fb, gaa, gab, k, fa);
}

/* filters one block of one channel group through 4 consecutive stages, one sample per iteration, with the stage
   states in registers and the coefficients read again for every sample: those of the first two stages from SE0 and
   those of the last two from SE1, 10 vectors of each stream per sample. The 20 coefficient vectors do not stay in
   registers next to the 8 states, and one stream advances once per cycle, so both streams carry them. The four
   independent state rings bind at ii 12 (24 VMPYSP on .M2/.N2), the schedule lands at ii 13. The samples are
   loaded from pSrc, the input for the first pass and the output buffer for every later pass; FULL_GROUP = 0
   predicates the loads of a partial channel group so that they do not read past the last channel. A row is only
   stored by the iteration that loaded it, after it loaded it */

template <uint32_t FULL_GROUP>
static void DSPLIB_cascadeBiquadHighPrecision_filterQuadPass_ci(const DSPLIB_F32 *pSrc,
                                                                uint32_t          dataPitch,
                                                                DSPLIB_F32       *pOut,
                                                                uint32_t          dataSize,
                                                                __vpred           chMask,
                                                                DSPLIB_F32       *pStageVar,
                                                                uint32_t          varPitch)
{
   typedef c7x::make_full_vector<DSPLIB_F32>::type vec;

   vec sa1 = __vload_pred(chMask, (vec *) pStageVar);
   vec sb1 = __vload_pred(chMask, (vec *) &pStageVar[varPitch]);
   vec sa2 = __vload_pred(chMask, (vec *) &pStageVar[2U * varPitch]);
   vec sb2 = __vload_pred(chMask, (vec *) &pStageVar[3U * varPitch]);
   vec sa3 = __vload_pred(chMask, (vec *) &pStageVar[4U * varPitch]);
   vec sb3 = __vload_pred(chMask, (vec *) &pStageVar[5U * varPitch]);
   vec sa4 = __vload_pred(chMask, (vec *) &pStageVar[6U * varPitch]);
   vec sb4 = __vload_pred(chMask, (vec *) &pStageVar[7U * varPitch]);

#pragma LOOP_NO_ALIAS
#pragma MUST_ITERATE(1, , )
   for (int32_t sampleIdx = 0; sampleIdx < (int32_t) dataSize; sampleIdx++) {
      const vec *pRow = (const vec *) &pSrc[(uint32_t) sampleIdx * dataPitch];
      vec        stageVec;

      if (FULL_GROUP == 1U) {
         stageVec = *pRow;
      }
      else {
         stageVec = __vload_pred(chMask, pRow);
      }

      stageVec = DSPLIB_cascadeBiquadHighPrecision_streamStage_ci<0, vec>(stageVec, sa1, sb1);
      stageVec = DSPLIB_cascadeBiquadHighPrecision_streamStage_ci<0, vec>(stageVec, sa2, sb2);
      stageVec = DSPLIB_cascadeBiquadHighPrecision_streamStage_ci<1, vec>(stageVec, sa3, sb3);
      stageVec = DSPLIB_cascadeBiquadHighPrecision_streamStage_ci<1, vec>(stageVec, sa4, sb4);

      __vpred outMask = c7x::strm_agen<0, vec>::get_vpred();
      vec    *pOutRow = c7x::strm_agen<0, vec>::get_adv(pOut);
      __vstore_pred(outMask, pOutRow, stageVec);
   }

   /* states for the next block */

   __vstore_pred(chMask, (vec *) pStageVar, sa1);
   __vstore_pred(chMask, (vec *) &pStageVar[varPitch], sb1);
   __vstore_pred(chMask, (vec *) &pStageVar[2U * varPitch], sa2);
   __vstore_pred(chMask, (vec *) &pStageVar[3U * varPitch], sb2);
   __vstore_pred(chMask, (vec *) &pStageVar[4U * varPitch], sa3);
   __vstore_pred(chMask, (vec *) &pStageVar[5U * varPitch], sb3);
   __vstore_pred(chMask, (vec *) &pStageVar[6U * varPitch], sa4);
   __vstore_pred(chMask, (vec *) &pStageVar[7U * varPitch], sb4);
}

/* the five coefficient vectors of one shared-coefficient stage, each coefficient loaded once and duplicated to every
   lane. Coefficient c of the stage is at c * coeffPitch from pStageCoeff */

template <typename vecType>
static inline void DSPLIB_cascadeBiquadHighPrecision_loadStageCoeffsDup_ci(const DSPLIB_F32 *pStageCoeff,
                                                                           uint32_t          coeffPitch,
                                                                           vecType          &fb,
                                                                           vecType          &gaa,
                                                                           vecType          &gab,
                                                                           vecType          &k,
                                                                           vecType          &fa)
{
   fb  = __vload_dup(&pStageCoeff[(uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_FB * coeffPitch]);
   gaa = __vload_dup(&pStageCoeff[(uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_GAA * coeffPitch]);
   gab = __vload_dup(&pStageCoeff[(uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_GAB * coeffPitch]);
   k   = __vload_dup(&pStageCoeff[(uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_K * coeffPitch]);
   fa  = __vload_dup(&pStageCoeff[(uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_FA * coeffPitch]);
}

/* filters one block of a pair of channel groups that share the coefficients through NUM_STAGES (1 or 2) stages,
   one sample of both channel groups per iteration. The even channel group is full and its samples come from SE0,
   the samples of the odd channel group (oddMask) from SE1; the output goes through SA0 (even) and SA1 (odd). The two
   channel groups are independent state rings that use the same coefficient registers, so the loop is bound by the
   6 VMPYSP per stage of each channel group on .M2/.N2 (12 cycles at 2 stages) rather than by the state ring. The SEs
   read ahead of the stores of the pass, but a row is only stored by the iteration that read it */

template <uint32_t NUM_STAGES>
static void DSPLIB_cascadeBiquadHighPrecision_filterPairPass_ci(DSPLIB_F32       *pEvenOut,
                                                                DSPLIB_F32       *pOddOut,
                                                                uint32_t          dataSize,
                                                                __vpred           oddMask,
                                                                const DSPLIB_F32 *pStageCoeff,
                                                                uint32_t          coeffPitch,
                                                                DSPLIB_F32       *pEvenVar,
                                                                DSPLIB_F32       *pOddVar,
                                                                uint32_t          varPitch)
{
   typedef c7x::make_full_vector<DSPLIB_F32>::type vec;

   uint32_t stageStep = (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS * coeffPitch;
   vec      fb1, gaa1, gab1, k1, fa1;
   vec      fb2  = (vec) 0;
   vec      gaa2 = (vec) 0;
   vec      gab2 = (vec) 0;
   vec      k2   = (vec) 0;
   vec      fa2  = (vec) 0;
   vec      saE1, sbE1, saO1, sbO1;
   vec      saE2 = (vec) 0;
   vec      sbE2 = (vec) 0;
   vec      saO2 = (vec) 0;
   vec      sbO2 = (vec) 0;

   /* coefficients [Fb, Gaa, Gab, K, Fa] and states (rows Sa, Sb) of each stage of the pass */

   DSPLIB_cascadeBiquadHighPrecision_loadStageCoeffsDup_ci<vec>(pStageCoeff, coeffPitch, fb1, gaa1, gab1, k1, fa1);
   saE1 = *(vec *) pEvenVar;
   sbE1 = *(vec *) &pEvenVar[varPitch];
   saO1 = __vload_pred(oddMask, (vec *) pOddVar);
   sbO1 = __vload_pred(oddMask, (vec *) &pOddVar[varPitch]);

   if (NUM_STAGES >= DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_PAIR) {
      DSPLIB_cascadeBiquadHighPrecision_loadStageCoeffsDup_ci<vec>(&pStageCoeff[stageStep], coeffPitch, fb2, gaa2, gab2,
                                                                   k2, fa2);
      saE2 = *(vec *) &pEvenVar[2U * varPitch];
      sbE2 = *(vec *) &pEvenVar[3U * varPitch];
      saO2 = __vload_pred(oddMask, (vec *) &pOddVar[2U * varPitch]);
      sbO2 = __vload_pred(oddMask, (vec *) &pOddVar[3U * varPitch]);
   }

#pragma LOOP_NO_ALIAS
#pragma MUST_ITERATE(1, , )
   for (int32_t sampleIdx = 0; sampleIdx < (int32_t) dataSize; sampleIdx++) {
      vec evenVec = c7x::strm_eng<0, vec>::get_adv();
      vec oddVec  = c7x::strm_eng<1, vec>::get_adv();

      evenVec = DSPLIB_cascadeBiquadHighPrecision_stage_ci<vec>(evenVec, saE1, sbE1, fb1, gaa1, gab1, k1, fa1);
      oddVec  = DSPLIB_cascadeBiquadHighPrecision_stage_ci<vec>(oddVec, saO1, sbO1, fb1, gaa1, gab1, k1, fa1);
      if (NUM_STAGES >= DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_PAIR) {
         evenVec = DSPLIB_cascadeBiquadHighPrecision_stage_ci<vec>(evenVec, saE2, sbE2, fb2, gaa2, gab2, k2, fa2);
         oddVec  = DSPLIB_cascadeBiquadHighPrecision_stage_ci<vec>(oddVec, saO2, sbO2, fb2, gaa2, gab2, k2, fa2);
      }

      __vpred evenMask = c7x::strm_agen<0, vec>::get_vpred();
      vec    *pEvenRow = c7x::strm_agen<0, vec>::get_adv(pEvenOut);
      __vstore_pred(evenMask, pEvenRow, evenVec);
      __vpred oddRowMask = c7x::strm_agen<1, vec>::get_vpred();
      vec    *pOddRow    = c7x::strm_agen<1, vec>::get_adv(pOddOut);
      __vstore_pred(oddRowMask, pOddRow, oddVec);
   }

   /* states for the next block */

   *(vec *) pEvenVar            = saE1;
   *(vec *) &pEvenVar[varPitch] = sbE1;
   __vstore_pred(oddMask, (vec *) pOddVar, saO1);
   __vstore_pred(oddMask, (vec *) &pOddVar[varPitch], sbO1);

   if (NUM_STAGES >= DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_PAIR) {
      *(vec *) &pEvenVar[2U * varPitch] = saE2;
      *(vec *) &pEvenVar[3U * varPitch] = sbE2;
      __vstore_pred(oddMask, (vec *) &pOddVar[2U * varPitch], saO2);
      __vstore_pred(oddMask, (vec *) &pOddVar[3U * varPitch], sbO2);
   }
}

/* points the SE0 and SE1 streams of a pair pass at the output samples of the pair of channel groups for the next
   pass, unless the pass just filtered was the last. The C7100 and C7120 have no stream reset, so the streams are
   reopened there */

#pragma FUNC_ALWAYS_INLINE
static inline void DSPLIB_cascadeBiquadHighPrecision_rewindPair_ci(uint32_t         passesLeft,
                                                                   DSPLIB_F32      *pEvenDst,
                                                                   DSPLIB_F32      *pOddDst,
                                                                   __SE_TEMPLATE_v1 evenParams,
                                                                   __SE_TEMPLATE_v1 oddParams)
{
   if (passesLeft > 0U) {
#if defined(__C7120__) || defined(__C7100__)
      __SE0_CLOSE();
      __SE1_CLOSE();
      __SE0_OPEN((void *) pEvenDst, evenParams);
      __SE1_OPEN((void *) pOddDst, oddParams);
#else
      (void) evenParams;
      (void) oddParams;
      __SE0_RESET((void *) pEvenDst);
      __SE1_RESET((void *) pOddDst);
#endif
   }
}

/* points the SE1 stream of the filter passes at the output samples of the channel group for the next pass, unless
   the pass just filtered was the last. The C7100 and C7120 have no stream reset, so the stream is reopened there */

#pragma FUNC_ALWAYS_INLINE
static inline void
DSPLIB_cascadeBiquadHighPrecision_rewindInput_ci(uint32_t passesLeft, DSPLIB_F32 *pDst, __SE_TEMPLATE_v1 inParams)
{
   if (passesLeft > 0U) {
#if defined(__C7120__) || defined(__C7100__)
      __SE1_CLOSE();
      __SE1_OPEN((void *) pDst, inParams);
#else
      (void) inParams;
      __SE1_RESET((void *) pDst);
#endif
   }
}

/* filters the pairs of channel groups of shared coefficients, see filterPairPass_ci: the first channel group of a
   pair from SE0 and the second one from SE1, with the coefficients loaded into registers. Passes of 2 stages, then
   one pass of 1 stage when the number of stages is odd; a pass of 3 stages does not fit in the registers. Both
   streams are reset onto the output before every later pass */

static void DSPLIB_cascadeBiquadHighPrecision_filterPairs_ci(DSPLIB_cascadeBiquadHighPrecision_PrivArgs *pKerPrivArgs,
                                                             const DSPLIB_F32                           *pInLocal,
                                                             const DSPLIB_F32                           *pCoeffLocal,
                                                             DSPLIB_F32                                 *pVarLocal,
                                                             DSPLIB_F32                                 *pOutLocal)
{
   typedef c7x::make_full_vector<DSPLIB_F32>::type vec;

   uint8_t         *pBlock        = pKerPrivArgs->bufPblock;
   uint32_t         dataSize      = pKerPrivArgs->initArgs.dataSize;
   uint32_t         numChannels   = pKerPrivArgs->initArgs.numChannels;
   uint32_t         numGroupPairs = pKerPrivArgs->numGroupPairs;
   uint32_t         varPitch      = pKerPrivArgs->filterVarPitch;
   uint32_t         coeffPitch    = pKerPrivArgs->coeffPitch;
   uint32_t         eleCount      = c7x::element_count_of<vec>::value;
   __SE_TEMPLATE_v1 inParams =
       *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SE_IN_OFFSET);
   uint32_t         numStages     = pKerPrivArgs->initArgs.numStages;
   uint32_t         pairFullCnt   = numStages / 2U;
   uint32_t         pairRemStages = numStages - (2U * pairFullCnt);
   uint32_t         pairPasses    = pairFullCnt + pairRemStages;
   uint32_t         stageStep     = (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS * coeffPitch;
   uint32_t         stateStep     = (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS * varPitch;
   __SE_TEMPLATE_v1 evenParams    = inParams;
   __SE_TEMPLATE_v1 oddParams     = inParams;
   __SA_TEMPLATE_v1 saEven =
       *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SA_EVEN_OFFSET);
   __SA_TEMPLATE_v1 saOdd =
       *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SA_ODD_OFFSET);

   evenParams.ICNT0 = eleCount;
   __SA0_OPEN(saEven);
   __SA1_OPEN(saOdd);

#pragma MUST_ITERATE(1, , )
   for (int32_t pairIdx = 0; pairIdx < (int32_t) numGroupPairs; pairIdx++) {
      uint32_t          evenStart   = 2U * (uint32_t) pairIdx * eleCount;
      uint32_t          oddStart    = evenStart + eleCount;
      uint32_t          oddRem      = numChannels - oddStart;
      uint32_t          oddInGroup  = (oddRem < eleCount) ? oddRem : eleCount;
      __vpred           oddMask     = __mask_int(oddInGroup);
      const DSPLIB_F32 *pStageCoeff = pCoeffLocal;
      DSPLIB_F32       *pEvenVar    = &pVarLocal[evenStart];
      DSPLIB_F32       *pOddVar     = &pVarLocal[oddStart];
      uint32_t          passesLeft  = pairPasses;

      oddParams.ICNT0 = oddInGroup;
      __SE0_OPEN((void *) &pInLocal[evenStart], evenParams);
      __SE1_OPEN((void *) &pInLocal[oddStart], oddParams);

      for (int32_t passIdx = 0; passIdx < (int32_t) pairFullCnt; passIdx++) {
         DSPLIB_cascadeBiquadHighPrecision_filterPairPass_ci<2U>(pOutLocal, &pOutLocal[eleCount], dataSize, oddMask,
                                                                 pStageCoeff, coeffPitch, pEvenVar, pOddVar, varPitch);
         passesLeft--;
         DSPLIB_cascadeBiquadHighPrecision_rewindPair_ci(passesLeft, &pOutLocal[evenStart], &pOutLocal[oddStart],
                                                         evenParams, oddParams);
         pStageCoeff += 2U * stageStep;
         pEvenVar += 2U * stateStep;
         pOddVar += 2U * stateStep;
      }

      if (pairRemStages > 0U) {
         DSPLIB_cascadeBiquadHighPrecision_filterPairPass_ci<1U>(pOutLocal, &pOutLocal[eleCount], dataSize, oddMask,
                                                                 pStageCoeff, coeffPitch, pEvenVar, pOddVar, varPitch);
      }

      __SE0_CLOSE();
      __SE1_CLOSE();
   }

   __SA0_CLOSE();
   __SA1_CLOSE();
}

/* filters the channel groups from firstGroup on, one at a time, in passes of 4 stages with the coefficients streamed
   every sample, then the remaining stages (0, 2, 3 or 5) in at most one pass of 3 and one pass of 2 stages, see
   filterGroups_ci; the SA0 stream starts at the output of firstGroup. Not inlined, so that the cascades without a
   pass of 4 stages keep the frame of filterGroups_ci */

#pragma FUNC_CANNOT_INLINE
static void
DSPLIB_cascadeBiquadHighPrecision_filterGroupsQuad_ci(DSPLIB_cascadeBiquadHighPrecision_PrivArgs *pKerPrivArgs,
                                                      DSPLIB_F32                                 *pInLocal,
                                                      DSPLIB_F32                                 *pCoeffLocal,
                                                      DSPLIB_F32                                 *pVarLocal,
                                                      DSPLIB_F32                                 *pOutLocal,
                                                      uint32_t                                    firstGroup)
{
   typedef c7x::make_full_vector<DSPLIB_F32>::type vec;

   uint8_t *pBlock           = pKerPrivArgs->bufPblock;
   uint32_t dataSize         = pKerPrivArgs->initArgs.dataSize;
   uint32_t numChannels      = pKerPrivArgs->initArgs.numChannels;
   uint32_t eleCount         = c7x::element_count_of<vec>::value;
   uint32_t numChannelGroups = pKerPrivArgs->numChannelGroups;
   uint32_t numStageGroups   = pKerPrivArgs->numStageGroups;
   uint32_t stage2Cnt        = pKerPrivArgs->stage2Cnt;
   uint32_t varPitch         = pKerPrivArgs->filterVarPitch;
   uint32_t passVars         = DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP *
                       (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS;
   uint32_t         pairVars = 2U * (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS;
   __SE_TEMPLATE_v1 inParams =
       *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SE_IN_OFFSET);
   uint32_t         numQuadPasses = pKerPrivArgs->numQuadPasses;
   uint32_t         dataPitch     = pKerPrivArgs->dataBufferInPitch;
   uint32_t         coeffPitch    = pKerPrivArgs->coeffPitch;
   uint32_t         perChannel    = pKerPrivArgs->initArgs.enableNChCoeffs;
   uint32_t         quadCoefs     = 4U * (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS * coeffPitch;
   uint32_t         halfQuadCoefs = 2U * (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS * coeffPitch;
   uint32_t         quadVars      = 4U * (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS * varPitch;
   __SE_TEMPLATE_v1 quadParams =
       *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SE_QUAD_OFFSET);
   __SE_TEMPLATE_v1 seParams;
   __SA_TEMPLATE_v1 saParams;
   DSPLIB_F32      *pSingleOut = &pOutLocal[firstGroup * eleCount];

   /* SE0 of the passes after the passes of four is opened per channel group on the rows of the remaining stages */

   seParams = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SE_REST_OFFSET);

   saParams = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SA_OUT_OFFSET);
   __SA0_OPEN(saParams);

#pragma MUST_ITERATE(1, , )
   for (int32_t groupIdx = (int32_t) (firstGroup); groupIdx < (int32_t) numChannelGroups; groupIdx++) {
      uint32_t          chStart     = (uint32_t) groupIdx * eleCount;
      uint32_t          chRemaining = numChannels - chStart;
      uint32_t          chInGroup   = (chRemaining < eleCount) ? chRemaining : eleCount;
      __vpred           chMask      = __mask_int(chInGroup);
      DSPLIB_F32       *pDst        = &pOutLocal[chStart];
      DSPLIB_F32       *pStageVar   = &pVarLocal[chStart];
      const DSPLIB_F32 *pSrc        = &pInLocal[chStart];
      const DSPLIB_F32 *pGroupCoeff = (perChannel == 1U) ? &pCoeffLocal[chStart] : pCoeffLocal;
      uint32_t          passesLeft  = numStageGroups + stage2Cnt;

      /* passes of 4 stages, the first one from the input, later ones in place on the output. SE0 and SE1 carry the
         coefficients of all the passes (DIM3 steps to the rows of the next pass) and are opened once per group */

      if (perChannel == 1U) {
         quadParams.ICNT0 = chInGroup;
         seParams.ICNT0   = chInGroup;
      }

      if (numQuadPasses > 0U) {
         __SE0_OPEN((const void *) pGroupCoeff, quadParams);
         __SE1_OPEN((const void *) &pGroupCoeff[halfQuadCoefs], quadParams);
      }

      for (int32_t quadIdx = 0; quadIdx < (int32_t) numQuadPasses; quadIdx++) {
         if (chInGroup == eleCount) {
            DSPLIB_cascadeBiquadHighPrecision_filterQuadPass_ci<1U>(pSrc, dataPitch, pSingleOut, dataSize, chMask,
                                                                    pStageVar, varPitch);
         }
         else {
            DSPLIB_cascadeBiquadHighPrecision_filterQuadPass_ci<0U>(pSrc, dataPitch, pSingleOut, dataSize, chMask,
                                                                    pStageVar, varPitch);
         }

         pSrc = pDst;
         pStageVar += quadVars;
      }

      if (numQuadPasses > 0U) {
         __SE0_CLOSE();
         __SE1_CLOSE();
         pGroupCoeff += numQuadPasses * quadCoefs;
      }

      /* the remaining stages in place on the output: a pass of 3 stages, then a pass of 2. SE1 streams the samples
         of the group and is reset onto the output before every later pass; the reset fences the stores of the pass
         before. The coefficients of the passes follow in the SE0 stream */

      if (passesLeft > 0U) {
         __SE0_OPEN((const void *) pGroupCoeff, seParams);

         inParams.ICNT0 = chInGroup;
         __SE1_OPEN((void *) pSrc, inParams);

         for (int32_t stageGroupIdx = 0; stageGroupIdx < (int32_t) numStageGroups; stageGroupIdx++) {
            DSPLIB_cascadeBiquadHighPrecision_filterPass_ci<DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP>(
                pSingleOut, dataSize, chMask, pStageVar, varPitch);
            passesLeft--;
            DSPLIB_cascadeBiquadHighPrecision_rewindInput_ci(passesLeft, pDst, inParams);
            pStageVar += passVars * varPitch;
         }

         for (int32_t pairPassIdx = 0; pairPassIdx < (int32_t) stage2Cnt; pairPassIdx++) {
            DSPLIB_cascadeBiquadHighPrecision_filterPass_ci<2U>(pSingleOut, dataSize, chMask, pStageVar, varPitch);
            passesLeft--;
            DSPLIB_cascadeBiquadHighPrecision_rewindInput_ci(passesLeft, pDst, inParams);
            pStageVar += pairVars * varPitch;
         }

         __SE1_CLOSE();
         __SE0_CLOSE();
      }
   }

   __SA0_CLOSE();
}

/* filters the channel groups from firstGroup on, one at a time, in passes of 3, then 2, then 1 stages, the
   coefficients from the SE0 stream; the SA0 stream starts at the output of firstGroup */

#pragma FUNC_ALWAYS_INLINE
static inline void
DSPLIB_cascadeBiquadHighPrecision_filterGroups_ci(DSPLIB_cascadeBiquadHighPrecision_PrivArgs *pKerPrivArgs,
                                                  DSPLIB_F32                                 *pInLocal,
                                                  DSPLIB_F32                                 *pCoeffLocal,
                                                  DSPLIB_F32                                 *pVarLocal,
                                                  DSPLIB_F32                                 *pOutLocal,
                                                  uint32_t                                    firstGroup)
{
   typedef c7x::make_full_vector<DSPLIB_F32>::type vec;

   uint8_t *pBlock           = pKerPrivArgs->bufPblock;
   uint32_t dataSize         = pKerPrivArgs->initArgs.dataSize;
   uint32_t numChannels      = pKerPrivArgs->initArgs.numChannels;
   uint32_t eleCount         = c7x::element_count_of<vec>::value;
   uint32_t numChannelGroups = pKerPrivArgs->numChannelGroups;
   uint32_t numStageGroups   = pKerPrivArgs->numStageGroups;
   uint32_t stage2Cnt        = pKerPrivArgs->stage2Cnt;
   uint32_t stage1Cnt        = pKerPrivArgs->stage1Cnt;
   uint32_t varPitch         = pKerPrivArgs->filterVarPitch;
   uint32_t passVars         = DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP *
                       (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS;
   uint32_t         pairVars = 2U * (uint32_t) DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS;
   __SE_TEMPLATE_v1 inParams =
       *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SE_IN_OFFSET);
   __SE_TEMPLATE_v1 seParams;
   __SA_TEMPLATE_v1 saParams;
   DSPLIB_F32      *pSingleOut = &pOutLocal[firstGroup * eleCount];

   seParams = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SE_ROWS_OFFSET);
   __SE0_OPEN((void *) pCoeffLocal, seParams);

   saParams = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SA_OUT_OFFSET);
   __SA0_OPEN(saParams);

#pragma MUST_ITERATE(1, , )
   for (int32_t groupIdx = (int32_t) (firstGroup); groupIdx < (int32_t) numChannelGroups; groupIdx++) {
      uint32_t    chStart     = (uint32_t) groupIdx * eleCount;
      uint32_t    chRemaining = numChannels - chStart;
      uint32_t    chInGroup   = (chRemaining < eleCount) ? chRemaining : eleCount;
      __vpred     chMask      = __mask_int(chInGroup);
      DSPLIB_F32 *pDst        = &pOutLocal[chStart];
      DSPLIB_F32 *pStageVar   = &pVarLocal[chStart];
      uint32_t    passesLeft  = numStageGroups + stage2Cnt + stage1Cnt;

      /* the first pass reads the input, later passes filter the output in place: passes of 3 stages, then of 2,
         then of 1. SE1 streams the samples of the group and is reset onto the output before every later pass;
         the reset fences the stores of the pass before. The coefficients of the passes follow in the SE0 stream
       */

      inParams.ICNT0 = chInGroup;
      __SE1_OPEN((void *) &pInLocal[chStart], inParams);

      for (int32_t stageGroupIdx = 0; stageGroupIdx < (int32_t) numStageGroups; stageGroupIdx++) {
         DSPLIB_cascadeBiquadHighPrecision_filterPass_ci<DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP>(
             pSingleOut, dataSize, chMask, pStageVar, varPitch);
         passesLeft--;
         DSPLIB_cascadeBiquadHighPrecision_rewindInput_ci(passesLeft, pDst, inParams);
         pStageVar += passVars * varPitch;
      }

      for (int32_t pairPassIdx = 0; pairPassIdx < (int32_t) stage2Cnt; pairPassIdx++) {
         DSPLIB_cascadeBiquadHighPrecision_filterPass_ci<2U>(pSingleOut, dataSize, chMask, pStageVar, varPitch);
         passesLeft--;
         DSPLIB_cascadeBiquadHighPrecision_rewindInput_ci(passesLeft, pDst, inParams);
         pStageVar += pairVars * varPitch;
      }

      if (stage1Cnt > 0U) {
         DSPLIB_cascadeBiquadHighPrecision_filterPass_ci<1U>(pSingleOut, dataSize, chMask, pStageVar, varPitch);
      }

      __SE1_CLOSE();
   }

   __SE0_CLOSE();
   __SA0_CLOSE();
}

/*******************************************************************************
 *
 * EXECUTION FUNCTION
 *
 ******************************************************************************/

DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_exec_ci(DSPLIB_kernelHandle handle,
                                                        void *restrict pIn,
                                                        void *restrict pFilterCoeff,
                                                        void *restrict pFilterVar,
                                                        void *restrict pOut)
{
   DSPLIB_cascadeBiquadHighPrecision_PrivArgs *pKerPrivArgs = (DSPLIB_cascadeBiquadHighPrecision_PrivArgs *) handle;
   DSPLIB_F32                                 *pInLocal     = (DSPLIB_F32 *) pIn;
   DSPLIB_F32                                 *pCoeffLocal  = (DSPLIB_F32 *) pFilterCoeff;
   DSPLIB_F32                                 *pVarLocal    = (DSPLIB_F32 *) pFilterVar;
   DSPLIB_F32                                 *pOutLocal    = (DSPLIB_F32 *) pOut;

   /* one step of the coefficient ramp, with smoothing. The coefficient loads of the filter passes follow its
      stores (the SE0 open fences them), so they read the new coefficients */

   if (pKerPrivArgs->rampActive == 1U) {
      DSPLIB_cascadeBiquadHighPrecision_smoothStep(handle, (DSPLIB_F32 *) pCoeffLocal);
   }

   if (pKerPrivArgs->numQuadPasses > 0U) {
      DSPLIB_cascadeBiquadHighPrecision_filterGroupsQuad_ci(pKerPrivArgs, pInLocal, pCoeffLocal, pVarLocal, pOutLocal,
                                                            0U);
   }
   else {
      DSPLIB_cascadeBiquadHighPrecision_filterGroups_ci(pKerPrivArgs, pInLocal, pCoeffLocal, pVarLocal, pOutLocal, 0U);
   }

   return DSPLIB_SUCCESS;
}

/* execution variant of shared coefficients over at least two channel groups, chosen at init: the pairs of channel
   groups through filterPairs_ci, then a last, odd channel group through the passes of exec_ci */

DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_execPairs_ci(DSPLIB_kernelHandle handle,
                                                             void *restrict pIn,
                                                             void *restrict pFilterCoeff,
                                                             void *restrict pFilterVar,
                                                             void *restrict pOut)
{
   DSPLIB_cascadeBiquadHighPrecision_PrivArgs *pKerPrivArgs = (DSPLIB_cascadeBiquadHighPrecision_PrivArgs *) handle;
   DSPLIB_F32                                 *pInLocal     = (DSPLIB_F32 *) pIn;
   DSPLIB_F32                                 *pCoeffLocal  = (DSPLIB_F32 *) pFilterCoeff;
   DSPLIB_F32                                 *pVarLocal    = (DSPLIB_F32 *) pFilterVar;
   DSPLIB_F32                                 *pOutLocal    = (DSPLIB_F32 *) pOut;
   uint32_t                                    firstSingle  = 2U * pKerPrivArgs->numGroupPairs;

   /* one step of the coefficient ramp, with smoothing. The coefficient loads of the filter passes follow its
      stores (the SE0 open fences them), so they read the new coefficients */

   if (pKerPrivArgs->rampActive == 1U) {
      DSPLIB_cascadeBiquadHighPrecision_smoothStep(handle, (DSPLIB_F32 *) pCoeffLocal);
   }
   DSPLIB_cascadeBiquadHighPrecision_filterPairs_ci(pKerPrivArgs, pInLocal, pCoeffLocal, pVarLocal, pOutLocal);

   if ((firstSingle < pKerPrivArgs->numChannelGroups) && (pKerPrivArgs->numQuadPasses > 0U)) {
      DSPLIB_cascadeBiquadHighPrecision_filterGroupsQuad_ci(pKerPrivArgs, pInLocal, pCoeffLocal, pVarLocal, pOutLocal,
                                                            firstSingle);
   }
   else if (firstSingle < pKerPrivArgs->numChannelGroups) {
      DSPLIB_cascadeBiquadHighPrecision_filterGroups_ci(pKerPrivArgs, pInLocal, pCoeffLocal, pVarLocal, pOutLocal,
                                                        firstSingle);
   }
   else {
      /* every channel group is in a pair */
   }

   return DSPLIB_SUCCESS;
}
