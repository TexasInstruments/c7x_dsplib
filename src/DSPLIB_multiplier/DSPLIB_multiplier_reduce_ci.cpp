// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "DSPLIB_multiplier_priv.h"
#include <cstddef>
#include <cstdint>

/* Transpose granule is the element size in bytes: one whole element is fetched per row. Only the column-major
 * reduction uses it: the product runs along the contiguous axis there, so the data has to be turned around. */
template <typename dataType> static constexpr __SE_TRANSPOSE DSPLIB_multiplier_seTranspose()
{
   return (sizeof(dataType) == 8U)   ? __SE_TRANSPOSE_64BIT
          : (sizeof(dataType) == 4U) ? __SE_TRANSPOSE_32BIT
          : (sizeof(dataType) == 2U) ? __SE_TRANSPOSE_16BIT
                                     : __SE_TRANSPOSE_8BIT;
}

/* ------------------------------------------------------------------------------------------------------------------
 * Row-major reduction of one input: out[c] = prev[c] * product over the rows of in[r][c], with prev taken as
 * 1 when there is none. Columns are covered by groups of 4 full vectors, which run 4 independent accumulators so the
 * multiplies of one row do not wait on each other, and by one leftover pass of fewer than 4 vectors, where DECDIM
 * zero fills the tail of the last vector and the SA predicate drops it from the store.
 * ---------------------------------------------------------------------------------------------------------------- */
/* Stream of a group pass over one input: the same row of 4 consecutive vectors back to back */
template <typename dataType>
static __SE_TEMPLATE_v1 DSPLIB_multiplier_reduceRowMajorWideStream(uint32_t stride, uint32_t numRows, uint32_t nGroups)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   uint32_t eleCount = c7x::element_count_of<vec>::value;

   __SE_TEMPLATE_v1 seParams = __gen_SE_TEMPLATE_v1();
   seParams.ELETYPE          = c7x::se_eletype<vec>::value;
   seParams.VECLEN           = c7x::se_veclen<vec>::value;
   seParams.DIMFMT           = __SE_DIMFMT_4D;
   seParams.ICNT0            = eleCount;
   seParams.ICNT1            = 4U;
   seParams.DIM1             = eleCount;
   seParams.ICNT2            = numRows;
   seParams.DIM2             = stride;
   seParams.ICNT3            = nGroups;
   seParams.DIM3             = 4U * eleCount;
   return seParams;
}

/* pair is true when SE1 streams a second input (strideB, numRowsB) instead of the earlier result */
template <typename dataType>
static void DSPLIB_multiplier_reduceRowMajorWideBuild(DSPLIB_multiplier_StreamTmpl *pT,
                                                      bool                          pair,
                                                      uint32_t                      stride,
                                                      uint32_t                      numRows,
                                                      uint32_t                      strideB,
                                                      uint32_t                      numRowsB,
                                                      uint32_t                      nGroups)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   uint32_t eleCount = c7x::element_count_of<vec>::value;
   uint32_t total    = nGroups * 4U * eleCount;

   __SE_TEMPLATE_v1 se0Params = DSPLIB_multiplier_reduceRowMajorWideStream<dataType>(stride, numRows, nGroups);

   __SE_TEMPLATE_v1 se1Params;
   if (pair) {
      se1Params = DSPLIB_multiplier_reduceRowMajorWideStream<dataType>(strideB, numRowsB, nGroups);
   }
   else {
      se1Params         = __gen_SE_TEMPLATE_v1();
      se1Params.ELETYPE = c7x::se_eletype<vec>::value;
      se1Params.VECLEN  = c7x::se_veclen<vec>::value;
      se1Params.DIMFMT  = __SE_DIMFMT_1D;
      se1Params.ICNT0   = total;
   }

   __SA_TEMPLATE_v1 saParams = __gen_SA_TEMPLATE_v1();
   saParams.VECLEN           = c7x::sa_veclen<vec>::value;
   saParams.DIMFMT           = __SA_DIMFMT_1D;
   saParams.ICNT0            = total;

   pT->se0 = se0Params;
   pT->se1 = se1Params;
   pT->sa  = saParams;
}

/* Product of numRows streamed vectors for each of the 4 accumulators of a group, continuing from acc0..acc3 */
template <uint32_t N, typename vec>
static inline void DSPLIB_multiplier_accumulateRows(uint32_t numRows, vec &acc0, vec &acc1, vec &acc2, vec &acc3)
{
   for (uint32_t c = 0; c < numRows; c++) {
      acc0 *= c7x::strm_eng<N, vec>::get_adv();
      acc1 *= c7x::strm_eng<N, vec>::get_adv();
      acc2 *= c7x::strm_eng<N, vec>::get_adv();
      acc3 *= c7x::strm_eng<N, vec>::get_adv();
   }
}

/* pPrev != NULL and not pair: SE1 streams the earlier result. pair: SE1 streams the second input (pPrev). */
template <typename dataType, bool PAIR>
static void DSPLIB_multiplier_reduceRowMajorWideRun(const DSPLIB_multiplier_StreamTmpl *pT,
                                                    const dataType                     *pIn,
                                                    const dataType                     *pPrev,
                                                    dataType                           *pO,
                                                    uint32_t                            nGroups,
                                                    uint32_t                            numRows,
                                                    uint32_t                            numRowsB)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   __SE_TEMPLATE_v1 se0Params = pT->se0;
   __SA_TEMPLATE_v1 saParams  = pT->sa;

   __SE0_OPEN(pIn, se0Params);
   __SA0_OPEN(saParams);
   if (pPrev != NULL) {
      __SE_TEMPLATE_v1 se1Params = pT->se1;
      __SE1_OPEN(pPrev, se1Params);
   }

   for (uint32_t g = 0; g < nGroups; g++) {
      vec acc0 = (vec) 1;
      vec acc1 = (vec) 1;
      vec acc2 = (vec) 1;
      vec acc3 = (vec) 1;
      if (!PAIR && (pPrev != NULL)) {
         acc0 = c7x::strm_eng<1, vec>::get_adv();
         acc1 = c7x::strm_eng<1, vec>::get_adv();
         acc2 = c7x::strm_eng<1, vec>::get_adv();
         acc3 = c7x::strm_eng<1, vec>::get_adv();
      }

      DSPLIB_multiplier_accumulateRows<0, vec>(numRows, acc0, acc1, acc2, acc3);
      if (PAIR) {
         DSPLIB_multiplier_accumulateRows<1, vec>(numRowsB, acc0, acc1, acc2, acc3);
      }

      __vpred pred0  = c7x::strm_agen<0, vec>::get_vpred();
      vec    *pAddr0 = c7x::strm_agen<0, vec>::get_adv(pO);
      __vstore_pred(pred0, pAddr0, acc0);
      __vpred pred1  = c7x::strm_agen<0, vec>::get_vpred();
      vec    *pAddr1 = c7x::strm_agen<0, vec>::get_adv(pO);
      __vstore_pred(pred1, pAddr1, acc1);
      __vpred pred2  = c7x::strm_agen<0, vec>::get_vpred();
      vec    *pAddr2 = c7x::strm_agen<0, vec>::get_adv(pO);
      __vstore_pred(pred2, pAddr2, acc2);
      __vpred pred3  = c7x::strm_agen<0, vec>::get_vpred();
      vec    *pAddr3 = c7x::strm_agen<0, vec>::get_adv(pO);
      __vstore_pred(pred3, pAddr3, acc3);
   }

   if (pPrev != NULL) {
      __SE1_CLOSE();
   }
   __SE0_CLOSE();
   __SA0_CLOSE();
}

template <typename dataType>
static __SE_TEMPLATE_v1 DSPLIB_multiplier_reduceRowMajorTailStream(uint32_t stride, uint32_t numRows, uint32_t numCols)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   uint32_t eleCount = c7x::element_count_of<vec>::value;

   __SE_TEMPLATE_v1 seParams = __gen_SE_TEMPLATE_v1();
   seParams.ELETYPE          = c7x::se_eletype<vec>::value;
   seParams.VECLEN           = c7x::se_veclen<vec>::value;
   seParams.DIMFMT           = __SE_DIMFMT_3D;
   seParams.ICNT0            = eleCount;
   seParams.ICNT1            = numRows;
   seParams.DIM1             = stride;
   seParams.ICNT2            = DSPLIB_ceilingDiv(numCols, eleCount);
   seParams.DIM2             = eleCount;
   seParams.DECDIM1          = __SE_DECDIM_DIM2;
   seParams.DECDIM1_WIDTH    = numCols;
   return seParams;
}

template <typename dataType>
static void DSPLIB_multiplier_reduceRowMajorTailBuild(DSPLIB_multiplier_StreamTmpl *pT,
                                                      bool                          pair,
                                                      uint32_t                      stride,
                                                      uint32_t                      numRows,
                                                      uint32_t                      strideB,
                                                      uint32_t                      numRowsB,
                                                      uint32_t                      numCols)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   __SE_TEMPLATE_v1 se0Params = DSPLIB_multiplier_reduceRowMajorTailStream<dataType>(stride, numRows, numCols);

   __SE_TEMPLATE_v1 se1Params;
   if (pair) {
      se1Params = DSPLIB_multiplier_reduceRowMajorTailStream<dataType>(strideB, numRowsB, numCols);
   }
   else {
      se1Params         = __gen_SE_TEMPLATE_v1();
      se1Params.ELETYPE = c7x::se_eletype<vec>::value;
      se1Params.VECLEN  = c7x::se_veclen<vec>::value;
      se1Params.DIMFMT  = __SE_DIMFMT_1D;
      se1Params.ICNT0   = numCols;
   }

   __SA_TEMPLATE_v1 saParams = __gen_SA_TEMPLATE_v1();
   saParams.VECLEN           = c7x::sa_veclen<vec>::value;
   saParams.DIMFMT           = __SA_DIMFMT_1D;
   saParams.ICNT0            = numCols;

   pT->se0 = se0Params;
   pT->se1 = se1Params;
   pT->sa  = saParams;
}

/* Product of the next numRows vectors of stream N. Four partial products run side by side, so the multiplies do
 * not form one long dependent chain. */
template <uint32_t N, typename vec> static inline vec DSPLIB_multiplier_productOfRows(uint32_t numRows)
{
   vec      p0 = (vec) 1;
   vec      p1 = (vec) 1;
   vec      p2 = (vec) 1;
   vec      p3 = (vec) 1;
   uint32_t c  = 0;
   for (; (c + 4U) <= numRows; c += 4U) {
      p0 *= c7x::strm_eng<N, vec>::get_adv();
      p1 *= c7x::strm_eng<N, vec>::get_adv();
      p2 *= c7x::strm_eng<N, vec>::get_adv();
      p3 *= c7x::strm_eng<N, vec>::get_adv();
   }
   if (c < numRows) {
      p0 *= c7x::strm_eng<N, vec>::get_adv();
      c++;
   }
   if (c < numRows) {
      p1 *= c7x::strm_eng<N, vec>::get_adv();
      c++;
   }
   if (c < numRows) {
      p2 *= c7x::strm_eng<N, vec>::get_adv();
   }
   return (p0 * p1) * (p2 * p3);
}

template <typename dataType, bool PAIR>
static void DSPLIB_multiplier_reduceRowMajorTailRun(const DSPLIB_multiplier_StreamTmpl *pT,
                                                    const dataType                     *pIn,
                                                    const dataType                     *pPrev,
                                                    dataType                           *pO,
                                                    uint32_t                            numCols,
                                                    uint32_t                            numRows,
                                                    uint32_t                            numRowsB)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;
   uint32_t nBlocks = DSPLIB_ceilingDiv(numCols, c7x::element_count_of<vec>::value);

   __SE_TEMPLATE_v1 se0Params = pT->se0;
   __SA_TEMPLATE_v1 saParams  = pT->sa;

   __SE0_OPEN(pIn, se0Params);
   __SA0_OPEN(saParams);
   if (pPrev != NULL) {
      __SE_TEMPLATE_v1 se1Params = pT->se1;
      __SE1_OPEN(pPrev, se1Params);
   }

   for (uint32_t blk = 0; blk < nBlocks; blk++) {
      /* partial products run side by side so the multiplies do not form one dependent chain (II = 4 on one acc) */
      vec acc = DSPLIB_multiplier_productOfRows<0, vec>(numRows);
      if (!PAIR && (pPrev != NULL)) {
         acc *= c7x::strm_eng<1, vec>::get_adv();
      }
      if (PAIR) {
         acc *= DSPLIB_multiplier_productOfRows<1, vec>(numRowsB);
      }

      __vpred pred  = c7x::strm_agen<0, vec>::get_vpred();
      vec    *pAddr = c7x::strm_agen<0, vec>::get_adv(pO);
      __vstore_pred(pred, pAddr, acc);
   }

   if (pPrev != NULL) {
      __SE1_CLOSE();
   }
   __SE0_CLOSE();
   __SA0_CLOSE();
}

/* ------------------------------------------------------------------------------------------------------------------
 * Column-major reduction: out[c] = product over the rows of in[r][c] (times prev[c], or times the rows of a
 * second input). Column-major data has one column per stride step, so a transposed stream turns it around: each
 * get_adv() returns one row of "cols" consecutive columns, one column per lane, and the rows of a tile are multiplied
 * lane by lane in registers. A pass runs the full tiles with one set of streams and the partial last tile with another.
 *
 * Modes of a pass:
 *   SINGLE : SE0 streams the input, there is nothing to multiply with
 *   PREV   : SE0 streams the input, SE1 streams the result of the earlier passes (the output buffer)
 *   PAIR   : SE0 streams the first input and SE1 streams the second one, both collapse in the same pass
 *
 * The partial tile's streams read only its numCols % VL columns (ICNT1); the unused lanes are zero filled and never
 * stored, so no column at or past numCols is read.
 * ---------------------------------------------------------------------------------------------------------------- */
enum { DSPLIB_MULTIPLIER_REDUCE_SINGLE = 0, DSPLIB_MULTIPLIER_REDUCE_PREV = 1, DSPLIB_MULTIPLIER_REDUCE_PAIR = 2 };

template <typename dataType>
static void DSPLIB_multiplier_reduceColMajorBuild(DSPLIB_multiplier_StreamTmpl *pT,
                                                  uint32_t                      mode,
                                                  uint32_t                      strideA,
                                                  uint32_t                      numRowsA,
                                                  uint32_t                      strideB,
                                                  uint32_t                      numRowsB,
                                                  uint32_t                      strideOut,
                                                  uint32_t                      numCols)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   uint32_t eleCount = c7x::element_count_of<vec>::value;
   uint32_t rows     = (numCols < eleCount) ? numCols : eleCount;
   uint32_t nTiles   = DSPLIB_ceilingDiv(numCols, eleCount);

   __SE_TEMPLATE_v1 se0Params = __gen_SE_TEMPLATE_v1();
   se0Params.ELETYPE          = c7x::se_eletype<vec>::value;
   se0Params.VECLEN           = c7x::se_veclen<vec>::value;
   se0Params.TRANSPOSE        = DSPLIB_multiplier_seTranspose<dataType>();
   se0Params.DIMFMT           = __SE_DIMFMT_3D;
   se0Params.ICNT0            = numRowsA;
   se0Params.ICNT1            = rows;
   se0Params.DIM1             = strideA;
   se0Params.ICNT2            = nTiles;
   se0Params.DIM2             = strideA * eleCount;

   __SE_TEMPLATE_v1 se1Params = __gen_SE_TEMPLATE_v1();
   se1Params.ELETYPE          = c7x::se_eletype<vec>::value;
   se1Params.VECLEN           = c7x::se_veclen<vec>::value;
   se1Params.TRANSPOSE        = DSPLIB_multiplier_seTranspose<dataType>();
   se1Params.DIMFMT           = __SE_DIMFMT_3D;
   se1Params.ICNT1            = rows;
   se1Params.ICNT2            = nTiles;
   if (mode == (uint32_t) DSPLIB_MULTIPLIER_REDUCE_PAIR) {
      se1Params.ICNT0 = numRowsB;
      se1Params.DIM1  = strideB;
      se1Params.DIM2  = strideB * eleCount;
   }
   else {
      /* the earlier result is the output buffer, so it is spaced like the output */
      se1Params.ICNT0 = 1;
      se1Params.DIM1  = strideOut;
      se1Params.DIM2  = strideOut * eleCount;
   }

   __SA_TEMPLATE_v1 saParams = __gen_SA_TEMPLATE_v1();
   saParams.VECLEN           = c7x::sa_veclen<vec>::value;
   saParams.DIMFMT           = __SA_DIMFMT_1D;
   saParams.ICNT0            = numCols;

   pT->se0 = se0Params;
   pT->se1 = se1Params;
   pT->sa  = saParams;
}

/* Product of the next CH vectors of stream N for a row count known at compile time: a balanced tree seeded from the
 * first vector, with no loop and no branch, so the tile loop around it can be software pipelined. CH == 0 is the
 * "not specialized" marker and is never executed. */
template <uint32_t N, typename vec, uint32_t CH> struct DSPLIB_multiplier_ProductFixed {
   static inline vec run()
   {
      vec lo = DSPLIB_multiplier_ProductFixed<N, vec, CH / 2U>::run();
      vec hi = DSPLIB_multiplier_ProductFixed<N, vec, CH - (CH / 2U)>::run();
      return lo * hi;
   }
};
template <uint32_t N, typename vec> struct DSPLIB_multiplier_ProductFixed<N, vec, 1U> {
   static inline vec run() { return c7x::strm_eng<N, vec>::get_adv(); }
};
template <uint32_t N, typename vec> struct DSPLIB_multiplier_ProductFixed<N, vec, 0U> {
   static inline vec run() { return (vec) 1; }
};

/* CH is the row count when it is specialized, 0 when only numRows at run time tells */
template <uint32_t N, typename vec, uint32_t CH> static inline vec DSPLIB_multiplier_productSel(uint32_t numRows)
{
   return (CH != 0U) ? DSPLIB_multiplier_ProductFixed<N, vec, CH>::run()
                     : DSPLIB_multiplier_productOfRows<N, vec>(numRows);
}

/* CONTIG is true when the output elements are adjacent in memory, so a tile is stored with one predicated vector store.
 * Otherwise the tile is spilled and its lanes are written one by one at strideOut spacing. */
template <typename dataType, uint32_t MODE, bool CONTIG, uint32_t CHA, uint32_t CHB>
static void DSPLIB_multiplier_reduceColMajorLoop(const DSPLIB_multiplier_StreamTmpl *pT,
                                                 const dataType                     *pA,
                                                 const dataType                     *pB,
                                                 dataType                           *pO,
                                                 uint32_t                            numRowsA,
                                                 uint32_t                            numRowsB,
                                                 uint32_t                            strideOut,
                                                 uint32_t                            numCols)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   uint32_t eleCount = c7x::element_count_of<vec>::value;
   uint32_t nTiles   = DSPLIB_ceilingDiv(numCols, eleCount);

   __SE_TEMPLATE_v1 se0Params = pT->se0;
   __SE0_OPEN(pA, se0Params);
   if (MODE != (uint32_t) DSPLIB_MULTIPLIER_REDUCE_SINGLE) {
      __SE_TEMPLATE_v1 se1Params = pT->se1;
      __SE1_OPEN(pB, se1Params);
   }
   if (CONTIG) {
      __SA_TEMPLATE_v1 saParams = pT->sa;
      __SA0_OPEN(saParams);
   }

   for (uint32_t t = 0; t < nTiles; t++) {
      vec acc;
      if (MODE == (uint32_t) DSPLIB_MULTIPLIER_REDUCE_PREV) {
         acc = c7x::strm_eng<1, vec>::get_adv();
         acc *= DSPLIB_multiplier_productSel<0, vec, CHA>(numRowsA);
      }
      else if (MODE == (uint32_t) DSPLIB_MULTIPLIER_REDUCE_PAIR) {
         vec accA = DSPLIB_multiplier_productSel<0, vec, CHA>(numRowsA);
         vec accB = DSPLIB_multiplier_productSel<1, vec, CHB>(numRowsB);
         acc      = accA * accB;
      }
      else {
         acc = DSPLIB_multiplier_productSel<0, vec, CHA>(numRowsA);
      }

      if (CONTIG) {
         __vpred pred  = c7x::strm_agen<0, vec>::get_vpred();
         vec    *pAddr = c7x::strm_agen<0, vec>::get_adv(pO);
         __vstore_pred(pred, pAddr, acc);
      }
      else {
         dataType tile[c7x::element_count_of<vec>::value] __attribute__((aligned(64)));
         *((vec *) tile)     = acc;
         uint32_t  tileStart = t * eleCount;
         uint32_t  valid     = ((numCols - tileStart) < eleCount) ? (numCols - tileStart) : eleCount;
         dataType *pTileO    = pO + (tileStart * strideOut);
         for (uint32_t j = 0; j < valid; j++) {
            pTileO[j * strideOut] = tile[j];
         }
      }
   }

   __SE0_CLOSE();
   if (MODE != (uint32_t) DSPLIB_MULTIPLIER_REDUCE_SINGLE) {
      __SE1_CLOSE();
   }
   if (CONTIG) {
      __SA0_CLOSE();
   }
}

/* Row counts 1..6 (1..4 per input of a pair) get a specialized loop, anything else the run time one. Only the
 * contiguous output is specialized, the strided output is dominated by its scalar stores anyway. */
#define DSPLIB_MULTIPLIER_REDUCE_COL_ARGS pT, pA, pB, pO, numRowsA, numRowsB, strideOut, numCols

template <typename dataType, uint32_t MODE, uint32_t CHA>
static void DSPLIB_multiplier_reduceColMajorSelectPair(const DSPLIB_multiplier_StreamTmpl *pT,
                                                       const dataType                     *pA,
                                                       const dataType                     *pB,
                                                       dataType                           *pO,
                                                       uint32_t                            numRowsA,
                                                       uint32_t                            numRowsB,
                                                       uint32_t                            strideOut,
                                                       uint32_t                            numCols)
{
   switch (numRowsB) {
   case 1U:
      DSPLIB_multiplier_reduceColMajorLoop<dataType, MODE, true, CHA, 1U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
      break;
   case 2U:
      DSPLIB_multiplier_reduceColMajorLoop<dataType, MODE, true, CHA, 2U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
      break;
   case 3U:
      DSPLIB_multiplier_reduceColMajorLoop<dataType, MODE, true, CHA, 3U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
      break;
   case 4U:
      DSPLIB_multiplier_reduceColMajorLoop<dataType, MODE, true, CHA, 4U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
      break;
   default:
      DSPLIB_multiplier_reduceColMajorLoop<dataType, MODE, true, CHA, 0U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
      break;
   }
}

template <typename dataType, uint32_t MODE>
static void DSPLIB_multiplier_reduceColMajorSelect(const DSPLIB_multiplier_StreamTmpl *pT,
                                                   const dataType                     *pA,
                                                   const dataType                     *pB,
                                                   dataType                           *pO,
                                                   uint32_t                            numRowsA,
                                                   uint32_t                            numRowsB,
                                                   uint32_t                            strideOut,
                                                   uint32_t                            numCols)
{
   if (strideOut != 1U) {
      DSPLIB_multiplier_reduceColMajorLoop<dataType, MODE, false, 0U, 0U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
   }
   else if (MODE == (uint32_t) DSPLIB_MULTIPLIER_REDUCE_PAIR) {
      switch (numRowsA) {
      case 1U:
         DSPLIB_multiplier_reduceColMajorSelectPair<dataType, MODE, 1U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
         break;
      case 2U:
         DSPLIB_multiplier_reduceColMajorSelectPair<dataType, MODE, 2U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
         break;
      case 3U:
         DSPLIB_multiplier_reduceColMajorSelectPair<dataType, MODE, 3U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
         break;
      case 4U:
         DSPLIB_multiplier_reduceColMajorSelectPair<dataType, MODE, 4U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
         break;
      default:
         DSPLIB_multiplier_reduceColMajorSelectPair<dataType, MODE, 0U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
         break;
      }
   }
   else {
      switch (numRowsA) {
      case 1U:
         DSPLIB_multiplier_reduceColMajorLoop<dataType, MODE, true, 1U, 0U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
         break;
      case 2U:
         DSPLIB_multiplier_reduceColMajorLoop<dataType, MODE, true, 2U, 0U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
         break;
      case 3U:
         DSPLIB_multiplier_reduceColMajorLoop<dataType, MODE, true, 3U, 0U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
         break;
      case 4U:
         DSPLIB_multiplier_reduceColMajorLoop<dataType, MODE, true, 4U, 0U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
         break;
      case 5U:
         DSPLIB_multiplier_reduceColMajorLoop<dataType, MODE, true, 5U, 0U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
         break;
      case 6U:
         DSPLIB_multiplier_reduceColMajorLoop<dataType, MODE, true, 6U, 0U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
         break;
      default:
         DSPLIB_multiplier_reduceColMajorLoop<dataType, MODE, true, 0U, 0U>(DSPLIB_MULTIPLIER_REDUCE_COL_ARGS);
         break;
      }
   }
}

/* One pass of the column-major reduction: the full tiles, then the partial last tile with streams of its own, so no
 * stream reads a column at or past numCols. Column c of a buffer starts c * stride elements in. */
template <typename dataType, uint32_t MODE>
static void DSPLIB_multiplier_reduceColMajorPass(const DSPLIB_multiplier_PrivArgs *pArgs,
                                                 uint32_t                          k,
                                                 const dataType                   *pA,
                                                 uint32_t                          strideA,
                                                 const dataType                   *pB,
                                                 uint32_t                          strideB,
                                                 dataType                         *pO,
                                                 uint32_t                          numRowsA,
                                                 uint32_t                          numRowsB)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   const uint32_t eleCount  = c7x::element_count_of<vec>::value;
   const uint32_t strideOut = pArgs->strideOut;
   const uint32_t fullCols  = (pArgs->numCols / eleCount) * eleCount;
   const uint32_t tailCols  = pArgs->numCols - fullCols;

   if (fullCols > 0U) {
      DSPLIB_multiplier_reduceColMajorSelect<dataType, MODE>(DSPLIB_multiplier_streams(pArgs, 2U * k), pA, pB, pO,
                                                             numRowsA, numRowsB, strideOut, fullCols);
   }
   if (tailCols > 0U) {
      const dataType *pBTail = (pB != NULL) ? (pB + (fullCols * strideB)) : pB;
      DSPLIB_multiplier_reduceColMajorSelect<dataType, MODE>(
          DSPLIB_multiplier_streams(pArgs, (2U * k) + 1U), pA + (fullCols * strideA), pBTail,
          pO + (fullCols * strideOut), numRowsA, numRowsB, strideOut, tailCols);
   }
}

/* ------------------------------------------------------------------------------------------------------------------
 * init of the two reductions. Pass k of the row-major reduction uses slots 2k (wide) and 2k+1 (tail); the column-major
 * reduction uses slots 2k (full tiles) and 2k+1 (partial tile).
 * ---------------------------------------------------------------------------------------------------------------- */
template <typename dataType> DSPLIB_STATUS DSPLIB_multiplier_reduceInit_ci(DSPLIB_kernelHandle handle)
{
   DSPLIB_multiplier_PrivArgs                            *pArgs = (DSPLIB_multiplier_PrivArgs *) handle;
   typedef typename c7x::make_full_vector<dataType>::type vec;

   const uint32_t eleCount  = c7x::element_count_of<vec>::value;
   const uint32_t numInputs = pArgs->numInputs;
   const uint32_t numCols   = pArgs->numCols;

   if (pArgs->path == DSPLIB_MULTIPLIER_PATH_REDUCE_COL_MAJOR) {
      /* Pass k uses slot 2k for the full tiles and slot 2k+1 for the partial last tile */
      const uint32_t fullCols = (numCols / eleCount) * eleCount;
      const uint32_t tailCols = numCols - fullCols;

      for (uint32_t k = 0; k <= (numInputs - pArgs->first); k++) {
         const uint32_t i    = (k == 0U) ? 0U : (pArgs->first + k - 1U);
         const bool     pair = (k == 0U) && (numInputs >= 2U);
         const uint32_t mode =
             pair ? (uint32_t) DSPLIB_MULTIPLIER_REDUCE_PAIR
                  : ((k == 0U) ? (uint32_t) DSPLIB_MULTIPLIER_REDUCE_SINGLE : (uint32_t) DSPLIB_MULTIPLIER_REDUCE_PREV);
         const uint32_t strideB = pair ? pArgs->strideIn[1] : 0U;
         const uint32_t rowsB   = pair ? pArgs->numInRows[1] : 0U;

         if (fullCols > 0U) {
            DSPLIB_multiplier_reduceColMajorBuild<dataType>(DSPLIB_multiplier_streams(pArgs, 2U * k), mode,
                                                            pArgs->strideIn[i], pArgs->numInRows[i], strideB, rowsB,
                                                            pArgs->strideOut, fullCols);
         }
         if (tailCols > 0U) {
            DSPLIB_multiplier_reduceColMajorBuild<dataType>(DSPLIB_multiplier_streams(pArgs, (2U * k) + 1U), mode,
                                                            pArgs->strideIn[i], pArgs->numInRows[i], strideB, rowsB,
                                                            pArgs->strideOut, tailCols);
         }
      }
   }
   else {
      const uint32_t groupSize = 4U * eleCount;
      const uint32_t nGroups   = numCols / groupSize;
      const uint32_t done      = nGroups * groupSize;

      for (uint32_t k = 0; k <= (numInputs - pArgs->first); k++) {
         const uint32_t i       = (k == 0U) ? 0U : (pArgs->first + k - 1U);
         const bool     pair    = (k == 0U) && (numInputs >= 2U);
         const uint32_t strideB = pair ? pArgs->strideIn[1] : 0U;
         const uint32_t rowsB   = pair ? pArgs->numInRows[1] : 0U;
         const uint32_t rowsA   = pArgs->numInRows[i];

         if (nGroups > 0U) {
            DSPLIB_multiplier_reduceRowMajorWideBuild<dataType>(DSPLIB_multiplier_streams(pArgs, 2U * k), pair,
                                                                pArgs->strideIn[i], rowsA, strideB, rowsB, nGroups);
         }
         if (done < numCols) {
            DSPLIB_multiplier_reduceRowMajorTailBuild<dataType>(DSPLIB_multiplier_streams(pArgs, (2U * k) + 1U), pair,
                                                                pArgs->strideIn[i], rowsA, strideB, rowsB,
                                                                numCols - done);
         }
      }
   }

   return DSPLIB_SUCCESS;
}

/* One pass of the row-major reduction over input i: the wide groups, then the leftover columns. PAIR: input 1 is
 * reduced in the same pass. HASPREV: the earlier result, held in the output buffer, is multiplied in. */
template <typename dataType, bool PAIR, bool HASPREV>
static void DSPLIB_multiplier_reduceRowMajorPass(const DSPLIB_multiplier_PrivArgs *pArgs,
                                                 uint32_t                          k,
                                                 uint32_t                          i,
                                                 void **restrict pIn,
                                                 dataType *restrict pOut)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   const uint32_t groupSize = 4U * c7x::element_count_of<vec>::value;
   const uint32_t nGroups   = pArgs->numCols / groupSize;
   const uint32_t done      = nGroups * groupSize;
   const uint32_t rowsA     = pArgs->numInRows[i];
   const uint32_t rowsB     = PAIR ? pArgs->numInRows[1] : 0U;

   const dataType *pIn0 = (const dataType *) pIn[i];
   const dataType *pPrev =
       PAIR ? (const dataType *) pIn[1] : (HASPREV ? (const dataType *) pOut : (const dataType *) NULL);

   if (nGroups > 0U) {
      DSPLIB_multiplier_reduceRowMajorWideRun<dataType, PAIR>(DSPLIB_multiplier_streams(pArgs, 2U * k), pIn0, pPrev,
                                                              pOut, nGroups, rowsA, rowsB);
   }
   if (done < pArgs->numCols) {
      const dataType *pPrevTail = (PAIR || HASPREV) ? (pPrev + done) : (const dataType *) NULL;
      DSPLIB_multiplier_reduceRowMajorTailRun<dataType, PAIR>(DSPLIB_multiplier_streams(pArgs, (2U * k) + 1U),
                                                              pIn0 + done, pPrevTail, pOut + done,
                                                              pArgs->numCols - done, rowsA, rowsB);
   }
}

/* out[c] = product over the rows of every input, row-major storage */
template <typename dataType>
DSPLIB_STATUS
DSPLIB_multiplier_reduceRowMajor_exec_ci(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut)
{
   const DSPLIB_multiplier_PrivArgs *pArgs = (const DSPLIB_multiplier_PrivArgs *) handle;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_multiplier_reduceRowMajor_exec_ci");

   dataType *restrict pO = (dataType *) pOut;

   if (pArgs->numInputs >= 2U) {
      DSPLIB_multiplier_reduceRowMajorPass<dataType, true, false>(pArgs, 0U, 0U, pIn, pO);
   }
   else {
      DSPLIB_multiplier_reduceRowMajorPass<dataType, false, false>(pArgs, 0U, 0U, pIn, pO);
   }
   for (uint32_t k = 1U; k <= (pArgs->numInputs - pArgs->first); k++) {
      DSPLIB_multiplier_reduceRowMajorPass<dataType, false, true>(pArgs, k, pArgs->first + k - 1U, pIn, pO);
   }

   return DSPLIB_SUCCESS;
}

/* out[c] = product over the rows of every input, column-major storage */
template <typename dataType>
DSPLIB_STATUS
DSPLIB_multiplier_reduceColMajor_exec_ci(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut)
{
   const DSPLIB_multiplier_PrivArgs *pArgs = (const DSPLIB_multiplier_PrivArgs *) handle;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_multiplier_reduceColMajor_exec_ci");

   dataType *pO = (dataType *) pOut;

   if (pArgs->numInputs >= 2U) {
      DSPLIB_multiplier_reduceColMajorPass<dataType, DSPLIB_MULTIPLIER_REDUCE_PAIR>(
          pArgs, 0U, (const dataType *) pIn[0], pArgs->strideIn[0], (const dataType *) pIn[1], pArgs->strideIn[1], pO,
          pArgs->numInRows[0], pArgs->numInRows[1]);
   }
   else {
      DSPLIB_multiplier_reduceColMajorPass<dataType, DSPLIB_MULTIPLIER_REDUCE_SINGLE>(
          pArgs, 0U, (const dataType *) pIn[0], pArgs->strideIn[0], (const dataType *) NULL, 0U, pO,
          pArgs->numInRows[0], 0U);
   }
   for (uint32_t i = pArgs->first; i < pArgs->numInputs; i++) {
      DSPLIB_multiplier_reduceColMajorPass<dataType, DSPLIB_MULTIPLIER_REDUCE_PREV>(
          pArgs, 1U + (i - pArgs->first), (const dataType *) pIn[i], pArgs->strideIn[i], (const dataType *) pO,
          pArgs->strideOut, pO, pArgs->numInRows[i], 0U);
   }

   return DSPLIB_SUCCESS;
}

// explicit instantiation for the different data type versions
template DSPLIB_STATUS DSPLIB_multiplier_reduceInit_ci<float>(DSPLIB_kernelHandle handle);

template DSPLIB_STATUS DSPLIB_multiplier_reduceInit_ci<double>(DSPLIB_kernelHandle handle);

template DSPLIB_STATUS
DSPLIB_multiplier_reduceRowMajor_exec_ci<float>(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);

template DSPLIB_STATUS
DSPLIB_multiplier_reduceRowMajor_exec_ci<double>(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);

template DSPLIB_STATUS
DSPLIB_multiplier_reduceColMajor_exec_ci<float>(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);

template DSPLIB_STATUS
DSPLIB_multiplier_reduceColMajor_exec_ci<double>(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);
