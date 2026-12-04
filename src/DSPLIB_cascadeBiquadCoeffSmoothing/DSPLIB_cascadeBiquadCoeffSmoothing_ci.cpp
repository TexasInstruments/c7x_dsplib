// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "../common/c71/DSPLIB_inlines.h"
#include "DSPLIB_cascadeBiquadCoeffSmoothing_priv.h"

/* Natural C algorithm of one exec call, DSPLIB_cascadeBiquadCoeffSmoothing_exec_cn, which this file implements for
   the vector lanes:

      if (coeffsLoaded && updateActive) {
         progress = max(progress - smoothingCoeff, 0)
         for every set j and stage i, with rows of the state buffer
            start  = section 0 rows (i * 5) .. (i * 5) + 4, column j       [k, g1, g2, Gaa, r]
            target = section 1 rows, same positions                        [k, g1, g2, Gaa, r]
            if (progress > 0) {
               par[c] = target[c] + progress * (start[c] - target[c])      c = 0..4, double precision
               gab = r * |r|
               d1  = (1 - Gaa)^2 - gab,   dm = (1 + Gaa)^2 - gab
               n1  = g1 * d1,             nm = g2 * dm
               b1  = 0.5 * (n1 - nm),     b2 = 0.5 * (n1 + nm) - k
               HP out: [ ((Gaa^2 + gab) * k + Gaa * b1) + b2,  Gaa,  gab,  k,  b1 + (2 Gaa) * k ]
               DF out: [ k,  b1,  b2,  -2 Gaa,  Gaa^2 - gab ]
               out rows (i * 5 + c), column j = (float) of the result
            }
            else
               out rows = section 2 rows, the target in the output format
         if (progress == 0) updateActive = 0
      }

   The sets (channels) map onto the vector lanes, one vector of sets per channel group. The five start and five target
   rows of a stage are streamed (SE0, SE1) in the order the loop consumes them, the lanes past the last set read as
   zero (DECDIM), and the five rows of the result are stored through SA0, masked the same way. The streams promote
   each float to a 64-bit lane, so a vector holds the sets of a channel group in double precision lanes with no
   unpacking, and the packed store writes the low word of each lane. There is no divide and no square root, and the
   products with 0.5 and 2, which are exact, are done off the multiplier. The last step of a ramp is a copy with
   float lanes. One coefficient set (shared coefficients) has no lanes to fill: its stages run through the scalar
   code of the natural C kernel, in a loop without control code */

/* stages the software pipeline of the scalar ramp loop holds in flight (minimum safe iteration count of the loop) */

#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_MIN_SCALAR_ITER (5)

/*******************************************************************************
 *
 * INITIALIZATION FUNCTION
 *
 ******************************************************************************/

/* the walk over the rows of a section of the state buffer (stage, then coefficient), then the channel groups, and
   the same walk over the output buffer. a row holds one parameter of every set, so one vector is one parameter of
   the sets of a channel group, without a transpose. the lanes past the last set read as zero and are not stored
   (DECDIM). eleCount sets per vector: promote 1 gives one set per 64-bit lane (double precision lanes, the ramp),
   promote 0 one set per 32-bit lane (the copy of the last step). the ramp stores the five rows of a stage from one
   address, so its SA advances by stage; the copy SA advances by row */

static void
DSPLIB_cascadeBiquadCoeffSmoothing_initRows_ci(const DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *pKerPrivArgs,
                                               uint32_t                                           numRows,
                                               uint32_t                                           eleCount,
                                               uint32_t                                           promote,
                                               __SE_TEMPLATE_v1                                  *pSe,
                                               __SA_TEMPLATE_v1                                  *pSa)
{
   uint32_t numSets    = pKerPrivArgs->numSets;
   uint32_t groupLanes = (numSets < eleCount) ? numSets : eleCount;
   uint32_t numGroups  = (numSets + eleCount - 1U) / eleCount;

   *pSe         = __gen_SE_TEMPLATE_v1();
   pSe->ELETYPE = __SE_ELETYPE_32BIT;
   pSe->VECLEN  = (promote == 1U) ? c7x::se_veclen<c7x::double_vec>::value : c7x::se_veclen<c7x::float_vec>::value;
   pSe->PROMOTE = (promote == 1U) ? __SE_PROMOTE_2X_ZEROEXT : __SE_PROMOTE_OFF;
   pSe->DIMFMT  = __SE_DIMFMT_3D;
   pSe->ICNT0   = groupLanes;
   pSe->ICNT1   = numRows;
   pSe->DIM1    = (int32_t) pKerPrivArgs->statePitch;
   pSe->ICNT2   = numGroups;
   pSe->DIM2    = (int32_t) eleCount;
   pSe->DECDIM1 = __SE_DECDIM_DIM2;
   pSe->DECDIM1_WIDTH = numSets;

   *pSa         = __gen_SA_TEMPLATE_v1();
   pSa->VECLEN  = (promote == 1U) ? c7x::sa_veclen<c7x::uint_hvec>::value : c7x::sa_veclen<c7x::float_vec>::value;
   pSa->DIMFMT  = __SA_DIMFMT_3D;
   pSa->ICNT0   = groupLanes;
   pSa->ICNT1   = (promote == 1U) ? (numRows / (uint32_t) DSPLIB_BIQUAD_COEFF_NUM) : numRows;
   pSa->DIM1    = (int32_t) (((promote == 1U) ? (uint32_t) DSPLIB_BIQUAD_COEFF_NUM : 1U) * pKerPrivArgs->outPitch);
   pSa->ICNT2   = numGroups;
   pSa->DIM2    = (int32_t) eleCount;
   pSa->DECDIM1 = __SA_DECDIM_DIM2;
   pSa->DECDIM1_WIDTH = numSets;
}

DSPLIB_STATUS
DSPLIB_cascadeBiquadCoeffSmoothing_init_ci(DSPLIB_kernelHandle                                handle,
                                           const DSPLIB_bufParams2D_t                        *bufParamsState,
                                           const DSPLIB_bufParams2D_t                        *bufParamsOut,
                                           const DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs *pKerInitArgs)
{
   DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *pKerPrivArgs = (DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *) handle;
   uint8_t                                     *pBlock       = pKerPrivArgs->bufPblock;
   uint32_t                                     numSets      = pKerPrivArgs->numSets;
   uint32_t numRows  = pKerInitArgs->numStages * (uint32_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS;
   uint32_t dblCount = c7x::element_count_of<c7x::double_vec>::value;
   uint32_t fltCount = c7x::element_count_of<c7x::float_vec>::value;

   (void) bufParamsState;
   (void) bufParamsOut;

   pKerPrivArgs->numGroups     = (numSets > 1U) ? ((numSets + dblCount - 1U) / dblCount) : 0U;
   pKerPrivArgs->numCopyGroups = (numSets > 1U) ? ((numSets + fltCount - 1U) / fltCount) : 0U;

   if (numSets > 1U) {
      DSPLIB_cascadeBiquadCoeffSmoothing_initRows_ci(
          pKerPrivArgs, numRows, dblCount, 1U,
          (__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_SE_ROWS_OFFSET),
          (__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_SA_OUT_OFFSET));
      DSPLIB_cascadeBiquadCoeffSmoothing_initRows_ci(
          pKerPrivArgs, numRows, fltCount, 0U,
          (__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_SE_COPY_OFFSET),
          (__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_SA_COPY_OFFSET));
   }

   return DSPLIB_SUCCESS;
}

/*******************************************************************************
 *
 * EXECUTION FUNCTION
 *
 ******************************************************************************/

/* |x| and x / 2 of a vector of doubles: VABSDP and an exponent shift by -1 (VSCALEDP), off the multiplier */

static inline c7x::double_vec DSPLIB_cascadeBiquadCoeffSmoothing_absOf(c7x::double_vec x) { return __abs(x); }

static inline c7x::double_vec DSPLIB_cascadeBiquadCoeffSmoothing_halfOf(c7x::double_vec x)
{
   c7x::ulong_vec halve =
       (c7x::ulong_vec) UINT64_MAX; /* the low 16 bits of each lane, -1: an exponent shift that halves */

   return __scale(x, halve);
}

/* the same for one double. on the target the intrinsics keep the scalar loop at ii 14 (HP) and 13 (DF); fabs and a
   product with 0.5 give the same bits but ii 16. the host emulation of the scalar __abs and __scale reads
   uninitialised stack memory (valgrind), so the host build uses plain C */

#if defined(_HOST_BUILD)
static inline DSPLIB_D64 DSPLIB_cascadeBiquadCoeffSmoothing_absOf(DSPLIB_D64 x) { return fabs(x); }

static inline DSPLIB_D64 DSPLIB_cascadeBiquadCoeffSmoothing_halfOf(DSPLIB_D64 x) { return 0.5 * x; }
#else
static inline DSPLIB_D64 DSPLIB_cascadeBiquadCoeffSmoothing_absOf(DSPLIB_D64 x) { return __abs(x); }

static inline DSPLIB_D64 DSPLIB_cascadeBiquadCoeffSmoothing_halfOf(DSPLIB_D64 x)
{
   uint64_t halve = UINT64_MAX; /* the low 16 bits, -1: an exponent shift that halves */

   return __scale(x, halve);
}
#endif

/* the point on the ramp, rebuilt from the interpolated parameters: the operations of
   DSPLIB_cascadeBiquadCoeffSmoothing_paramsToHp and _paramsToRaw in the same order, the results in the order of the
   output format. valType is a double (one set) or a vector of doubles (the sets of a channel group). the products
   with 0.5 and 2 are exact, so the results are bit for bit those of the natural C kernel */

template <uint32_t outFormat, typename valType>
static inline void DSPLIB_cascadeBiquadCoeffSmoothing_rebuild_ci(valType  k,
                                                                 valType  g1,
                                                                 valType  g2,
                                                                 valType  gaa,
                                                                 valType  r,
                                                                 valType &res0,
                                                                 valType &res1,
                                                                 valType &res2,
                                                                 valType &res3,
                                                                 valType &res4)
{
   valType one  = (valType) 1.0;
   valType gab  = r * DSPLIB_cascadeBiquadCoeffSmoothing_absOf(r);
   valType omg  = one - gaa;
   valType opg  = one + gaa;
   valType d1   = (omg * omg) - gab;
   valType dm   = (opg * opg) - gab;
   valType n1   = g1 * d1;
   valType nm   = g2 * dm;
   valType b1   = DSPLIB_cascadeBiquadCoeffSmoothing_halfOf(n1 - nm);
   valType b2   = DSPLIB_cascadeBiquadCoeffSmoothing_halfOf(n1 + nm) - k;
   valType gg   = gaa * gaa;
   valType gaa2 = gaa + gaa;

   if (outFormat == DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_HP) {
      res0 = ((((gg + gab) * k) + (gaa * b1)) + b2); /* Fb */
      res1 = gaa;
      res2 = gab;
      res3 = k;
      res4 = b1 + (gaa2 * k); /* Fa */
   }
   else {
      res0 = k;
      res1 = b1;
      res2 = b2;
      res3 = -gaa2; /* a1 */
      res4 = gg - gab;
   }
}

/* one ramp step for the channel groups: target + progress * (start - target) of the five parameters of a stage of
   the sets of a channel group, rebuilt to the output format and rounded once to single precision. SE0 streams the
   start rows, SE1 the target rows, one set per 64-bit lane, and the five output rows of the stage are stored from
   the row 0 address SA0 gives. one loop per output format, so the loop computes only the format it stores */

template <uint32_t outFormat>
static void DSPLIB_cascadeBiquadCoeffSmoothing_rampVector_ci(DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *pKerPrivArgs,
                                                             DSPLIB_F32                                  *pState,
                                                             DSPLIB_F32                                  *pOut,
                                                             DSPLIB_D64                                   progress)
{
   uint8_t         *pBlock      = pKerPrivArgs->bufPblock;
   int32_t          numIter     = (int32_t) (pKerPrivArgs->numGroups * pKerPrivArgs->initArgs.numStages);
   DSPLIB_F32      *pStart      = &pState[0];
   DSPLIB_F32      *pTarget     = &pState[pKerPrivArgs->sectionOffset];
   c7x::double_vec  progressVec = (c7x::double_vec) progress;
   int32_t          outPitch    = (int32_t) pKerPrivArgs->outPitch;
   __SE_TEMPLATE_v1 seParams;
   __SA_TEMPLATE_v1 saParams;

   seParams = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_SE_ROWS_OFFSET);
   saParams = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_SA_OUT_OFFSET);
   __SE0_OPEN((const void *) pStart, seParams);
   __SE1_OPEN((const void *) pTarget, seParams);
   __SA0_OPEN(saParams);

#pragma LOOP_NO_ALIAS
#pragma MUST_ITERATE(1, , )
   for (int32_t iterIdx = 0; iterIdx < numIter; iterIdx++) {
      c7x::double_vec par[DSPLIB_BIQUAD_COEFF_NUM];
      c7x::double_vec res[DSPLIB_BIQUAD_COEFF_NUM];

      for (int32_t coeffIdx = 0; coeffIdx < DSPLIB_BIQUAD_COEFF_NUM; coeffIdx++) {
         c7x::double_vec startVal =
             __low_float_to_double(c7x::reinterpret<c7x::float_vec>(c7x::strm_eng<0, c7x::ulong_vec>::get_adv()));
         c7x::double_vec targetVal =
             __low_float_to_double(c7x::reinterpret<c7x::float_vec>(c7x::strm_eng<1, c7x::ulong_vec>::get_adv()));

         par[coeffIdx] = targetVal + (progressVec * (startVal - targetVal));
      }

      DSPLIB_cascadeBiquadCoeffSmoothing_rebuild_ci<outFormat, c7x::double_vec>(
          par[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_K], par[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_G1],
          par[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_G2], par[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_GAA],
          par[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_R], res[0], res[1], res[2], res[3], res[4]);

      /* SA0 gives the address of row 0 of the stage, one advance per stage, and the predicate. the packed store
         takes one predicate bit per 64-bit source lane, so the predicate is read at 8 bytes per set while the
         address advances by 4 bytes per set. the rows are stored in the order they are computed, row 0 (Fb of the
         HP output) last, so that the early results do not wait in registers for it */

      __vpred     outMask = c7x::strm_agen<0, c7x::ulong_vec>::get_vpred();
      DSPLIB_F32 *pRow    = (DSPLIB_F32 *) c7x::strm_agen<0, c7x::uint_hvec>::get_adv(pOut);

      for (int32_t coeffIdx = 1; coeffIdx < DSPLIB_BIQUAD_COEFF_NUM; coeffIdx++) {
         __vstore_pred_packl(outMask, (c7x::uint_hvec *) &pRow[coeffIdx * outPitch],
                             c7x::reinterpret<c7x::ulong_vec>(__double_to_float(res[coeffIdx])));
      }
      __vstore_pred_packl(outMask, (c7x::uint_hvec *) &pRow[0],
                          c7x::reinterpret<c7x::ulong_vec>(__double_to_float(res[0])));
   }

   __SE0_CLOSE();
   __SE1_CLOSE();
   __SA0_CLOSE();
}

/* the last step of a ramp: the target in the output format, copied row by row from section 2 of the state buffer,
   one set per 32-bit lane */

#pragma FUNC_CANNOT_INLINE
static void DSPLIB_cascadeBiquadCoeffSmoothing_copyVector_ci(DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *pKerPrivArgs,
                                                             DSPLIB_F32                                  *pState,
                                                             DSPLIB_F32                                  *pOut)
{
   uint8_t         *pBlock     = pKerPrivArgs->bufPblock;
   int32_t          numRows    = (int32_t) (pKerPrivArgs->numCopyGroups * pKerPrivArgs->initArgs.numStages *
                                (uint32_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS);
   DSPLIB_F32      *pTargetOut = &pState[2U * pKerPrivArgs->sectionOffset];
   __SE_TEMPLATE_v1 seParams;
   __SA_TEMPLATE_v1 saParams;

   seParams = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_SE_COPY_OFFSET);
   saParams = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_SA_COPY_OFFSET);
   __SE0_OPEN((const void *) pTargetOut, seParams);
   __SA0_OPEN(saParams);

#pragma LOOP_NO_ALIAS
#pragma MUST_ITERATE(1, , )
   for (int32_t rowIdx = 0; rowIdx < numRows; rowIdx++) {
      c7x::float_vec  rowVec  = c7x::strm_eng<0, c7x::float_vec>::get_adv();
      __vpred         outMask = c7x::strm_agen<0, c7x::float_vec>::get_vpred();
      c7x::float_vec *pRow    = c7x::strm_agen<0, c7x::float_vec>::get_adv(pOut);

      __vstore_pred(outMask, pRow, rowVec);
   }

   __SE0_CLOSE();
   __SA0_CLOSE();
}

/* one stage of one coefficient set on the ramp: the parameters interpolated in double precision, rebuilt to the output
   format and rounded once to single precision, as DSPLIB_cascadeBiquadCoeffSmoothing_stageAt */

template <uint32_t outFormat>
static inline void DSPLIB_cascadeBiquadCoeffSmoothing_stageScalar_ci(const DSPLIB_F32 *restrict pStartRow,
                                                                     const DSPLIB_F32 *restrict pTargetRow,
                                                                     DSPLIB_F32 *restrict pOutRow,
                                                                     int32_t    statePitch,
                                                                     int32_t    outPitch,
                                                                     DSPLIB_D64 progress)
{
   DSPLIB_D64 par[DSPLIB_BIQUAD_COEFF_NUM];
   DSPLIB_D64 res0;
   DSPLIB_D64 res1;
   DSPLIB_D64 res2;
   DSPLIB_D64 res3;
   DSPLIB_D64 res4;

   for (int32_t coeffIdx = 0; coeffIdx < DSPLIB_BIQUAD_COEFF_NUM; coeffIdx++) {
      par[coeffIdx] = DSPLIB_cascadeBiquadCoeffSmoothing_paramAt(pStartRow[coeffIdx * statePitch],
                                                                 pTargetRow[coeffIdx * statePitch], progress);
   }

   DSPLIB_cascadeBiquadCoeffSmoothing_rebuild_ci<outFormat, DSPLIB_D64>(
       par[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_K], par[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_G1],
       par[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_G2], par[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_GAA],
       par[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_R], res0, res1, res2, res3, res4);

   pOutRow[0]            = (DSPLIB_F32) res0;
   pOutRow[outPitch]     = (DSPLIB_F32) res1;
   pOutRow[2 * outPitch] = (DSPLIB_F32) res2;
   pOutRow[3 * outPitch] = (DSPLIB_F32) res3;
   pOutRow[4 * outPitch] = (DSPLIB_F32) res4;
}

/* one ramp step for one coefficient set, which has no lanes to fill: the stages run one after the other in scalar
   code, with the output format fixed so that the loop has no control code and can be software pipelined. the
   pipeline holds DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_MIN_SCALAR_ITER stages in flight, so the loop runs at least
   that many times and the extra iterations repeat the last stage, which writes the same values again. this avoids
   the unpipelined loop the compiler would otherwise run for a few stages. one stage runs without the loop */

template <uint32_t outFormat>
static void DSPLIB_cascadeBiquadCoeffSmoothing_rampScalar_ci(DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *pKerPrivArgs,
                                                             const DSPLIB_F32 *restrict pState,
                                                             DSPLIB_F32 *restrict pOut,
                                                             DSPLIB_D64 progress)
{
   int32_t           numStages  = (int32_t) pKerPrivArgs->initArgs.numStages;
   int32_t           statePitch = (int32_t) pKerPrivArgs->statePitch;
   int32_t           outPitch   = (int32_t) pKerPrivArgs->outPitch;
   const DSPLIB_F32 *pStart     = &pState[0];
   const DSPLIB_F32 *pTarget    = &pState[pKerPrivArgs->sectionOffset];
   int32_t           stageStep  = DSPLIB_BIQUAD_COEFF_NUM * statePitch;
   int32_t           outStep    = DSPLIB_BIQUAD_COEFF_NUM * outPitch;
   int32_t           lastStage  = numStages - 1;
   int32_t           numIter    = (numStages > DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_MIN_SCALAR_ITER)
                                      ? numStages
                                      : DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_MIN_SCALAR_ITER;

   if (numStages == 1) {
      DSPLIB_cascadeBiquadCoeffSmoothing_stageScalar_ci<outFormat>(pStart, pTarget, pOut, statePitch, outPitch,
                                                                   progress);
   }
   else {

#pragma MUST_ITERATE(DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_MIN_SCALAR_ITER, , )
      for (int32_t iterIdx = 0; iterIdx < numIter; iterIdx++) {
         int32_t stageIdx = (iterIdx < lastStage) ? iterIdx : lastStage;

         DSPLIB_cascadeBiquadCoeffSmoothing_stageScalar_ci<outFormat>(
             &pStart[stageIdx * stageStep], &pTarget[stageIdx * stageStep], &pOut[stageIdx * outStep], statePitch,
             outPitch, progress);
      }
   }
}

/* the last step of a ramp for one coefficient set: the target in the output format, copied from section 2 */

static void DSPLIB_cascadeBiquadCoeffSmoothing_copyScalar_ci(DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *pKerPrivArgs,
                                                             const DSPLIB_F32 *restrict pState,
                                                             DSPLIB_F32 *restrict pOut)
{
   int32_t numRows =
       (int32_t) (pKerPrivArgs->initArgs.numStages * (uint32_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS);
   int32_t           statePitch = (int32_t) pKerPrivArgs->statePitch;
   int32_t           outPitch   = (int32_t) pKerPrivArgs->outPitch;
   const DSPLIB_F32 *pTargetOut = &pState[2U * pKerPrivArgs->sectionOffset];

#pragma MUST_ITERATE(5, , 5)
   for (int32_t rowIdx = 0; rowIdx < numRows; rowIdx++) {
      pOut[rowIdx * outPitch] = pTargetOut[rowIdx * statePitch];
   }
}

void DSPLIB_cascadeBiquadCoeffSmoothing_exec_ci(DSPLIB_kernelHandle handle, DSPLIB_F32 *pState, DSPLIB_F32 *pOut)
{
   DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *pKerPrivArgs = (DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *) handle;
   uint32_t                                     outFormat    = pKerPrivArgs->initArgs.outFormat;
   uint32_t                                     isVector     = (pKerPrivArgs->numGroups > 0U) ? 1U : 0U;
   DSPLIB_D64                                   progress;

   if ((pKerPrivArgs->coeffsLoaded == 1U) && (pKerPrivArgs->updateActive == 1U)) {

      /* step progress down by smoothingCoeff, clamped at 0, as in the natural C kernel */

      progress               = pKerPrivArgs->progress - (DSPLIB_D64) pKerPrivArgs->initArgs.smoothingCoeff;
      progress               = (progress > 0.0) ? progress : 0.0;
      pKerPrivArgs->progress = progress;

      /* the sets map onto the vector lanes; one coefficient set runs the stages through scalar code */

      if (progress <= 0.0) {
         if (isVector == 1U) {
            DSPLIB_cascadeBiquadCoeffSmoothing_copyVector_ci(pKerPrivArgs, pState, pOut);
         }
         else {
            DSPLIB_cascadeBiquadCoeffSmoothing_copyScalar_ci(pKerPrivArgs, pState, pOut);
         }
         pKerPrivArgs->updateActive = 0U;
      }
      else if ((isVector == 1U) && (outFormat == DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_HP)) {
         DSPLIB_cascadeBiquadCoeffSmoothing_rampVector_ci<DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_HP>(
             pKerPrivArgs, pState, pOut, progress);
      }
      else if (isVector == 1U) {
         DSPLIB_cascadeBiquadCoeffSmoothing_rampVector_ci<DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_DF>(
             pKerPrivArgs, pState, pOut, progress);
      }
      else if (outFormat == DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_HP) {
         DSPLIB_cascadeBiquadCoeffSmoothing_rampScalar_ci<DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_HP>(
             pKerPrivArgs, pState, pOut, progress);
      }
      else {
         DSPLIB_cascadeBiquadCoeffSmoothing_rampScalar_ci<DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_DF>(
             pKerPrivArgs, pState, pOut, progress);
      }
   }
}

/* cycle model of one exec call, read from the C7504 schedule of the loops below (cl7x 6.2.1, -O3) and calibrated with
   Loki: a fixed cost per call and path plus the loop trip count times its ii. the pipelined loops have prolog and
   epilog collapsed, so a short trip count costs the same as the minimum the pipeline needs. no ramp running: the
   test of the exec call only. every path adds PE_CALL, the cycles the profiled call of the test driver measures
   around the exec call (the same on C7504 and C7524) */

#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_CALL (6U) /* call of exec, as profiled by the test */

#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_IDLE (31U)          /* exec call, no ramp running */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_VEC_HP_BASE (122U)  /* rampVector_ci, HP, call and streams */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_VEC_HP_II (15U)     /* rampVector_ci, HP, per channel group stage */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_VEC_HP_ONE (129U)   /* rampVector_ci, HP, one iteration */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_VEC_DF_BASE (110U)  /* rampVector_ci, DF, call and streams */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_VEC_DF_II (14U)     /* rampVector_ci, DF, per channel group stage */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_VEC_DF_ONE (123U)   /* rampVector_ci, DF, one iteration */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_VEC_DF_TWO (166U)   /* rampVector_ci, DF, two iterations */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_SCA_HP_BASE (122U)  /* rampScalar_ci, HP, call */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_SCA_HP_II (14U)     /* rampScalar_ci, HP, per stage */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_SCA_HP_ONE (141U)   /* rampScalar_ci, HP, one stage */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_SCA_DF_BASE (111U)  /* rampScalar_ci, DF, call */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_SCA_DF_II (13U)     /* rampScalar_ci, DF, per stage */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_SCA_DF_ONE (133U)   /* rampScalar_ci, DF, one stage */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_COPY_VEC_BASE (78U) /* copyVector_ci, call and streams */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_COPY_SCA_BASE (83U) /* copyScalar_ci, call */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_COPY_SCA_STAGE (5U) /* copyScalar_ci, per stage (ii 1 per row) */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_COPY_SCA_ONE (84U)  /* copyScalar_ci, one stage */

/* cycles of a ramp step: the vector loop runs numGroups * numStages times, the scalar loop at least
   DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_MIN_SCALAR_ITER times and one stage without the loop */

static uint64_t
DSPLIB_cascadeBiquadCoeffSmoothing_perfEstRamp(uint32_t outFormat, uint32_t numGroups, uint32_t numStages)
{
   uint64_t numIter = (uint64_t) numGroups * (uint64_t) numStages;
   uint64_t scaIter = (numStages > (uint32_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_MIN_SCALAR_ITER)
                          ? (uint64_t) numStages
                          : (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_MIN_SCALAR_ITER;
   uint64_t cycles;

   if ((numGroups > 0U) && (outFormat == DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_HP)) {
      cycles = (numIter == 1U) ? (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_VEC_HP_ONE
                               : ((uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_VEC_HP_BASE +
                                  (numIter * (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_VEC_HP_II));
   }
   else if (numGroups > 0U) {
      if (numIter == 1U) {
         cycles = (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_VEC_DF_ONE;
      }
      else if (numIter == 2U) {
         cycles = (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_VEC_DF_TWO;
      }
      else {
         cycles = (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_VEC_DF_BASE +
                  (numIter * (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_VEC_DF_II);
      }
   }
   else if (outFormat == DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_HP) {
      cycles = (numStages == 1U) ? (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_SCA_HP_ONE
                                 : ((uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_SCA_HP_BASE +
                                    (scaIter * (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_SCA_HP_II));
   }
   else {
      cycles = (numStages == 1U) ? (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_SCA_DF_ONE
                                 : ((uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_SCA_DF_BASE +
                                    (scaIter * (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_SCA_DF_II));
   }

   return cycles;
}

/* cycles of the last step of a ramp: the copy of section 2, one row of a channel group per iteration (ii 1) */

static uint64_t DSPLIB_cascadeBiquadCoeffSmoothing_perfEstCopy(uint32_t numCopyGroups, uint32_t numStages)
{
   uint64_t numRows =
       (uint64_t) numCopyGroups * (uint64_t) numStages * (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS;
   uint64_t cycles;

   if (numCopyGroups > 0U) {
      cycles = (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_COPY_VEC_BASE + numRows;
   }
   else if (numStages == 1U) {
      cycles = (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_COPY_SCA_ONE;
   }
   else {
      cycles = (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_COPY_SCA_BASE +
               ((uint64_t) numStages * (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_COPY_SCA_STAGE);
   }

   return cycles;
}

void DSPLIB_cascadeBiquadCoeffSmoothing_perfEst(DSPLIB_kernelHandle         handle,
                                                const DSPLIB_bufParams2D_t *bufParamsState,
                                                const DSPLIB_bufParams2D_t *bufParamsOut,
                                                uint64_t                   *archCycles,
                                                uint64_t                   *estCycles)
{
   DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *pKerPrivArgs = (DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs *) handle;
   uint32_t                                     numStages    = pKerPrivArgs->initArgs.numStages;
   uint32_t                                     numSets      = pKerPrivArgs->numSets;
   uint32_t                                     dblCount     = c7x::element_count_of<c7x::double_vec>::value;
   uint32_t                                     fltCount     = c7x::element_count_of<c7x::float_vec>::value;
   uint64_t                                     cycles       = (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_IDLE;
   DSPLIB_D64                                   progress;

   /* the channel groups as init_ci sets them, so that a handle of the natural C kernel gets the same estimate */

   uint32_t numGroups     = (numSets > 1U) ? ((numSets + dblCount - 1U) / dblCount) : 0U;
   uint32_t numCopyGroups = (numSets > 1U) ? ((numSets + fltCount - 1U) / fltCount) : 0U;

   (void) bufParamsState;
   (void) bufParamsOut;

   /* the next exec call: the progress it will reach selects a ramp step or the last step */

   if ((pKerPrivArgs->coeffsLoaded == 1U) && (pKerPrivArgs->updateActive == 1U)) {
      progress = pKerPrivArgs->progress - (DSPLIB_D64) pKerPrivArgs->initArgs.smoothingCoeff;

      if (progress <= 0.0) {
         cycles = DSPLIB_cascadeBiquadCoeffSmoothing_perfEstCopy(numCopyGroups, numStages);
      }
      else {
         cycles =
             DSPLIB_cascadeBiquadCoeffSmoothing_perfEstRamp(pKerPrivArgs->initArgs.outFormat, numGroups, numStages);
      }
   }

   *archCycles = cycles + (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_CALL;
   *estCycles  = cycles + (uint64_t) DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PE_CALL;
}
