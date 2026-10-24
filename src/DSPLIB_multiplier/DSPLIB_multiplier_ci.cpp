// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "DSPLIB_multiplier_priv.h"
#include <cstddef>
#include <cstdint>

/* ------------------------------------------------------------------------------------------------------------------
 * Elementwise pass: out = a * b over a height x width block. Width is the contiguous extent, so one routine serves
 * both storage orders: row-major is width = columns, height = rows; column-major is width = rows, height = columns.
 * pO may alias pA or pB, since element i is read before element i is written.
 * ---------------------------------------------------------------------------------------------------------------- */
template <typename dataType>
static void DSPLIB_multiplier_elementwise2Build(DSPLIB_multiplier_StreamTmpl *pT,
                                                uint32_t                      strideA,
                                                uint32_t                      strideB,
                                                uint32_t                      strideO,
                                                uint32_t                      width,
                                                uint32_t                      height)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   __SE_TEMPLATE_v1 seAParams = __gen_SE_TEMPLATE_v1();
   seAParams.ELETYPE          = c7x::se_eletype<vec>::value;
   seAParams.VECLEN           = c7x::se_veclen<vec>::value;
   seAParams.DIMFMT           = __SE_DIMFMT_2D;
   seAParams.ICNT0            = width;
   seAParams.ICNT1            = height;
   seAParams.DIM1             = strideA;

   __SE_TEMPLATE_v1 seBParams = seAParams;
   seBParams.DIM1             = strideB;

   __SA_TEMPLATE_v1 saParams = __gen_SA_TEMPLATE_v1();
   saParams.VECLEN           = c7x::sa_veclen<vec>::value;
   saParams.DIMFMT           = __SA_DIMFMT_2D;
   saParams.ICNT0            = width;
   saParams.ICNT1            = height;
   saParams.DIM1             = strideO;

   pT->se0 = seAParams;
   pT->se1 = seBParams;
   pT->sa  = saParams;
}

/* ------------------------------------------------------------------------------------------------------------------
 * Run of the elementwise pass built above. For a height x width block, with A and B streamed by SE0 and SE1 and the
 * result stored through SA0:
 *
 *    out[r][c] = A[r][c] * B[r][c],   0 <= r < height, 0 <= c < width
 *
 * The block is walked in vectors of eleCount elements along the width. The last vector of a row is partial when width
 * is not a multiple of eleCount; the SA predicate drops its tail lanes from the store.
 * ---------------------------------------------------------------------------------------------------------------- */
template <typename dataType>
static void DSPLIB_multiplier_elementwise2Run(const DSPLIB_multiplier_StreamTmpl *pT,
                                              const dataType                     *pA,
                                              const dataType                     *pB,
                                              dataType                           *pO,
                                              uint32_t                            width,
                                              uint32_t                            height)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   uint32_t eleCount = c7x::element_count_of<vec>::value;
   uint32_t nVecs    = height * DSPLIB_ceilingDiv(width, eleCount);

   __SE_TEMPLATE_v1 seAParams = pT->se0;
   __SA_TEMPLATE_v1 saParams  = pT->sa;

   __SE0_OPEN(pA, seAParams);
   __SA0_OPEN(saParams);

   __SE_TEMPLATE_v1 seBParams = pT->se1;
   __SE1_OPEN(pB, seBParams);

   for (uint32_t i = 0; i < nVecs; i++) {
      vec a = c7x::strm_eng<0, vec>::get_adv();
      vec b = c7x::strm_eng<1, vec>::get_adv();

      vec     out   = a * b;
      __vpred pred  = c7x::strm_agen<0, vec>::get_vpred();
      vec    *pAddr = c7x::strm_agen<0, vec>::get_adv(pO);
      __vstore_pred(pred, pAddr, out);
   }

   __SE1_CLOSE();
   __SE0_CLOSE();
   __SA0_CLOSE();
}

/* ------------------------------------------------------------------------------------------------------------------
 * Elementwise pass of three inputs: out = a * b * c. SE0 streams a, SE1 streams b, and c is loaded through the address
 * generator SA1 (predicated, so the tail lanes are never read), which saves a second pass over the output buffer.
 * ---------------------------------------------------------------------------------------------------------------- */
template <typename dataType>
static void DSPLIB_multiplier_elementwise3Build(DSPLIB_multiplier_StreamTmpl *pT,
                                                uint32_t                      strideA,
                                                uint32_t                      strideB,
                                                uint32_t                      strideC,
                                                uint32_t                      strideO,
                                                uint32_t                      width,
                                                uint32_t                      height)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   DSPLIB_multiplier_elementwise2Build<dataType>(pT, strideA, strideB, strideO, width, height);

   __SA_TEMPLATE_v1 saCParams = __gen_SA_TEMPLATE_v1();
   saCParams.VECLEN           = c7x::sa_veclen<vec>::value;
   saCParams.DIMFMT           = __SA_DIMFMT_2D;
   saCParams.ICNT0            = width;
   saCParams.ICNT1            = height;
   saCParams.DIM1             = strideC;
   pT->sa1                    = saCParams;
}

/* ------------------------------------------------------------------------------------------------------------------
 * Run of the three input pass built above:
 *
 *    out[r][c] = A[r][c] * B[r][c] * C[r][c],   0 <= r < height, 0 <= c < width
 * ---------------------------------------------------------------------------------------------------------------- */
template <typename dataType>
static void DSPLIB_multiplier_elementwise3Run(const DSPLIB_multiplier_StreamTmpl *pT,
                                              const dataType *restrict pA,
                                              const dataType *restrict pB,
                                              const dataType *restrict pC,
                                              dataType *restrict pO,
                                              uint32_t width,
                                              uint32_t height)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   uint32_t eleCount = c7x::element_count_of<vec>::value;
   uint32_t nVecs    = height * DSPLIB_ceilingDiv(width, eleCount);

   __SE_TEMPLATE_v1 seAParams = pT->se0;
   __SE_TEMPLATE_v1 seBParams = pT->se1;
   __SA_TEMPLATE_v1 saParams  = pT->sa;
   __SA_TEMPLATE_v1 saCParams = pT->sa1;

   __SE0_OPEN(pA, seAParams);
   __SE1_OPEN(pB, seBParams);
   __SA0_OPEN(saParams);
   __SA1_OPEN(saCParams);

   for (uint32_t i = 0; i < nVecs; i++) {
      vec a = c7x::strm_eng<0, vec>::get_adv();
      vec b = c7x::strm_eng<1, vec>::get_adv();

      __vpred loadPred = c7x::strm_agen<1, vec>::get_vpred();
      vec    *pLoad    = c7x::strm_agen<1, vec>::get_adv(pC);
      vec     c        = __vload_pred(loadPred, pLoad);

      vec     out   = (a * b) * c;
      __vpred pred  = c7x::strm_agen<0, vec>::get_vpred();
      vec    *pAddr = c7x::strm_agen<0, vec>::get_adv(pO);
      __vstore_pred(pred, pAddr, out);
   }

   __SE0_CLOSE();
   __SE1_CLOSE();
   __SA0_CLOSE();
   __SA1_CLOSE();
}

/* ------------------------------------------------------------------------------------------------------------------
 * Vector * matrix where the vector runs along the outer axis of the storage order: one vector element per run of the
 * matrix. out[run][i] = v[run] * m[run][i], where a run is a row (row-major) or a column (column-major) of the matrix
 * and i walks the contiguous extent. The vector element is read as a single element per run and duplicated across every
 * lane by the stream (ELEDUP). A run longer than a vector is covered by re-reading the same element (DIM1 = 0).
 * ---------------------------------------------------------------------------------------------------------------- */
template <typename dataType>
static void DSPLIB_multiplier_broadcastBuild(DSPLIB_multiplier_StreamTmpl *pT,
                                             uint32_t                      strideVec,
                                             uint32_t                      strideMat,
                                             uint32_t                      strideO,
                                             uint32_t                      width,
                                             uint32_t                      height)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   uint32_t eleCount   = c7x::element_count_of<vec>::value;
   uint32_t vecsPerRun = DSPLIB_ceilingDiv(width, eleCount);

   __SE_TEMPLATE_v1 seMatParams = __gen_SE_TEMPLATE_v1();
   seMatParams.ELETYPE          = c7x::se_eletype<vec>::value;
   seMatParams.VECLEN           = c7x::se_veclen<vec>::value;
   seMatParams.DIMFMT           = __SE_DIMFMT_2D;
   seMatParams.ICNT0            = width;
   seMatParams.ICNT1            = height;
   seMatParams.DIM1             = strideMat;

   __SE_TEMPLATE_v1 seVecParams = __gen_SE_TEMPLATE_v1();
   seVecParams.ELETYPE          = c7x::se_eletype<vec>::value;
   seVecParams.VECLEN           = c7x::se_veclen<vec>::value;
   seVecParams.ELEDUP           = c7x::se_eledup<dataType>::value;
   seVecParams.DIMFMT           = __SE_DIMFMT_3D;
   seVecParams.ICNT0            = 1;
   seVecParams.ICNT1            = vecsPerRun;
   seVecParams.DIM1             = 0;
   seVecParams.ICNT2            = height;
   seVecParams.DIM2             = strideVec;

   __SA_TEMPLATE_v1 saParams = __gen_SA_TEMPLATE_v1();
   saParams.VECLEN           = c7x::sa_veclen<vec>::value;
   saParams.DIMFMT           = __SA_DIMFMT_2D;
   saParams.ICNT0            = width;
   saParams.ICNT1            = height;
   saParams.DIM1             = strideO;

   pT->se0 = seMatParams;
   pT->se1 = seVecParams;
   pT->sa  = saParams;
}

/* ------------------------------------------------------------------------------------------------------------------
 * Run of the broadcast pass built above:
 *
 *    out[r][i] = v[r] * m[r][i],   0 <= r < height, 0 <= i < width
 * ---------------------------------------------------------------------------------------------------------------- */
template <typename dataType>
static void DSPLIB_multiplier_broadcastRun(const DSPLIB_multiplier_StreamTmpl *pT,
                                           const dataType                     *pVec,
                                           const dataType                     *pMat,
                                           dataType                           *pO,
                                           uint32_t                            width,
                                           uint32_t                            height)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   uint32_t eleCount   = c7x::element_count_of<vec>::value;
   uint32_t vecsPerRun = DSPLIB_ceilingDiv(width, eleCount);
   uint32_t nVecs      = height * vecsPerRun;

   __SE_TEMPLATE_v1 seMatParams = pT->se0;
   __SE_TEMPLATE_v1 seVecParams = pT->se1;
   __SA_TEMPLATE_v1 saParams    = pT->sa;

   __SE0_OPEN(pMat, seMatParams);
   __SE1_OPEN(pVec, seVecParams);
   __SA0_OPEN(saParams);

   for (uint32_t i = 0; i < nVecs; i++) {
      vec mat   = c7x::strm_eng<0, vec>::get_adv();
      vec vecIn = c7x::strm_eng<1, vec>::get_adv();

      vec     out   = vecIn * mat;
      __vpred pred  = c7x::strm_agen<0, vec>::get_vpred();
      vec    *pAddr = c7x::strm_agen<0, vec>::get_adv(pO);
      __vstore_pred(pred, pAddr, out);
   }

   __SE0_CLOSE();
   __SE1_CLOSE();
   __SA0_CLOSE();
}

/* ------------------------------------------------------------------------------------------------------------------
 * init: builds the stream templates of every pass of the chosen path. Slot numbers are the template sets of the passes:
 * slot 0 is the first pass and slot k the pass that multiplies input first + k - 1 into the output.
 * ---------------------------------------------------------------------------------------------------------------- */
template <typename dataType> DSPLIB_STATUS DSPLIB_multiplier_init_ci(DSPLIB_kernelHandle handle)
{
   DSPLIB_multiplier_PrivArgs *pArgs = (DSPLIB_multiplier_PrivArgs *) handle;

   uint32_t numInputs = pArgs->numInputs;

   switch (pArgs->path) {
   case DSPLIB_MULTIPLIER_PATH_REDUCE_ROW_MAJOR:
   case DSPLIB_MULTIPLIER_PATH_REDUCE_COL_MAJOR:
      return DSPLIB_multiplier_reduceInit_ci<dataType>(handle);

   case DSPLIB_MULTIPLIER_PATH_BROADCAST:
      DSPLIB_multiplier_broadcastBuild<dataType>(DSPLIB_multiplier_streams(pArgs, 0U), pArgs->strideIn[0],
                                                 pArgs->strideIn[1], pArgs->strideOut, pArgs->width, pArgs->height);
      break;

   default: {
      /* A vector along the contiguous axis is read again for every run: outer stride 0 */
      uint32_t strideA = (pArgs->opMode == (uint32_t) DSPLIB_MULTIPLIER_MODE_ELEMENTWISE) ? pArgs->strideIn[0] : 0U;

      if (numInputs >= 3U) {
         DSPLIB_multiplier_elementwise3Build<dataType>(DSPLIB_multiplier_streams(pArgs, 0U), strideA,
                                                       pArgs->strideIn[1], pArgs->strideIn[2], pArgs->strideOut,
                                                       pArgs->width, pArgs->height);
      }
      else {
         DSPLIB_multiplier_elementwise2Build<dataType>(DSPLIB_multiplier_streams(pArgs, 0U), strideA,
                                                       pArgs->strideIn[1], pArgs->strideOut, pArgs->width,
                                                       pArgs->height);
      }
      for (uint32_t i = pArgs->first; i < numInputs; i++) {
         DSPLIB_multiplier_elementwise2Build<dataType>(DSPLIB_multiplier_streams(pArgs, (i - pArgs->first) + 1U),
                                                       pArgs->strideOut, pArgs->strideIn[i], pArgs->strideOut,
                                                       pArgs->width, pArgs->height);
      }
      break;
   }
   }

   return DSPLIB_SUCCESS;
}

/* Elementwise product of all inputs, and vector * matrix where the vector runs along the contiguous axis. The first
 * pass takes two inputs (three when there are three or more), each later input is multiplied into the output. */
template <typename dataType>
DSPLIB_STATUS DSPLIB_multiplier_exec_ci(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut)
{
   const DSPLIB_multiplier_PrivArgs *pArgs = (const DSPLIB_multiplier_PrivArgs *) handle;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_multiplier_exec_ci");

   const uint32_t width  = pArgs->width;
   const uint32_t height = pArgs->height;

   if (pArgs->numInputs >= 3U) {
      DSPLIB_multiplier_elementwise3Run<dataType>(DSPLIB_multiplier_streams(pArgs, 0U), (const dataType *) pIn[0],
                                                  (const dataType *) pIn[1], (const dataType *) pIn[2],
                                                  (dataType *) pOut, width, height);
   }
   else {
      DSPLIB_multiplier_elementwise2Run<dataType>(DSPLIB_multiplier_streams(pArgs, 0U), (const dataType *) pIn[0],
                                                  (const dataType *) pIn[1], (dataType *) pOut, width, height);
   }

   for (uint32_t i = pArgs->first; i < pArgs->numInputs; i++) {
      DSPLIB_multiplier_elementwise2Run<dataType>(DSPLIB_multiplier_streams(pArgs, (i - pArgs->first) + 1U),
                                                  (const dataType *) pOut, (const dataType *) pIn[i], (dataType *) pOut,
                                                  width, height);
   }

   return DSPLIB_SUCCESS;
}

/* Vector * matrix where the vector runs along the outer axis: the vector is input 0, the matrix input 1 */
template <typename dataType>
DSPLIB_STATUS DSPLIB_multiplier_broadcast_exec_ci(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut)
{
   const DSPLIB_multiplier_PrivArgs *pArgs = (const DSPLIB_multiplier_PrivArgs *) handle;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_multiplier_broadcast_exec_ci");

   DSPLIB_multiplier_broadcastRun<dataType>(DSPLIB_multiplier_streams(pArgs, 0U), (const dataType *) pIn[0],
                                            (const dataType *) pIn[1], (dataType *) pOut, pArgs->width, pArgs->height);

   return DSPLIB_SUCCESS;
}

/* ------------------------------------------------------------------------------------------------------------------
 * Cycle model. The constants are least-squares fits to warm Loki cycle counts of a sweep over 1..512 columns, 1..8
 * rows, 1..4 inputs, both storage orders (C7504; C7120 agrees within a few percent):
 *
 *   elementwise / vector * matrix : 93 + one cycle per output vector of every pass + 58 per extra pass
 *                                   (+5 for the three input first pass, which also runs at 11 cycles per vector when it
 *                                   has 9 vectors or fewer; -19 for the broadcast path)
 *   row-major reduction           : 28 + per pass: groups of 4 vectors (76 + 23 per group + 1.2 per vector) and
 *                                   the leftover vectors (75 + 15 per vector + 15 per vector and 4 rows)
 *   column-major reduction        : 57 + per pass and part (full tiles, partial tile): a loop specialized on the row
 *                                   count (85 + one cycle per tile and row of the larger input) or the generic loop
 *                                   (63 + 46 per tile, 91 per tile of a pair)
 * ---------------------------------------------------------------------------------------------------------------- */

/* Rows of the inputs reduced by pass k: input 0 (and input 1 in a pair), then input first + k - 1 */
static void
DSPLIB_multiplier_passRows(const DSPLIB_multiplier_PrivArgs *pArgs, uint32_t k, uint32_t *pRowsA, uint32_t *pRowsB)
{
   const bool pair = (k == 0U) && (pArgs->numInputs >= 2U);

   *pRowsA = pArgs->numInRows[(k == 0U) ? 0U : (pArgs->first + k - 1U)];
   *pRowsB = pair ? pArgs->numInRows[1] : 0U;
}

static uint64_t DSPLIB_multiplier_reduceRowMajorEst(const DSPLIB_multiplier_PrivArgs *pArgs, uint64_t eleCount)
{
   const uint64_t groups   = pArgs->numCols / (4U * eleCount);
   const uint64_t tailVecs = DSPLIB_ceilingDiv((uint64_t) pArgs->numCols - (groups * 4U * eleCount), eleCount);
   uint64_t       cycles   = 28U;

   for (uint32_t k = 0U; k <= (pArgs->numInputs - pArgs->first); k++) {
      uint32_t rowsA;
      uint32_t rowsB;
      DSPLIB_multiplier_passRows(pArgs, k, &rowsA, &rowsB);

      if (groups > 0U) {
         const uint64_t vecs = groups * 4U * (rowsA + rowsB);
         cycles += 76U + (23U * groups) + vecs + (vecs / 5U);
      }
      if (tailVecs > 0U) {
         const uint64_t quads = DSPLIB_ceilingDiv((uint64_t) rowsA, 4U) + DSPLIB_ceilingDiv((uint64_t) rowsB, 4U);
         cycles += 75U + (15U * tailVecs) + (15U * tailVecs * quads);
      }
   }
   return cycles;
}

static uint64_t DSPLIB_multiplier_reduceColMajorEst(const DSPLIB_multiplier_PrivArgs *pArgs, uint64_t eleCount)
{
   const uint64_t fullTiles = pArgs->numCols / eleCount;
   const uint64_t tailTiles = ((pArgs->numCols % eleCount) != 0U) ? 1U : 0U;
   uint64_t       cycles    = 57U;

   for (uint32_t k = 0U; k <= (pArgs->numInputs - pArgs->first); k++) {
      uint32_t rowsA;
      uint32_t rowsB;
      DSPLIB_multiplier_passRows(pArgs, k, &rowsA, &rowsB);

      const bool     pair    = (rowsB != 0U);
      const bool     spec    = (pArgs->strideOut == 1U) && (pair ? ((rowsA <= 4U) && (rowsB <= 4U)) : (rowsA <= 6U));
      const uint64_t rowsMax = (rowsA > rowsB) ? rowsA : rowsB;

      for (uint32_t part = 0U; part < 2U; part++) {
         const uint64_t tiles = (part == 0U) ? fullTiles : tailTiles;
         if (tiles > 0U) {
            cycles += spec ? (85U + (tiles * rowsMax)) : (63U + (tiles * (pair ? 91U : 46U)));
         }
      }
   }
   return cycles;
}

void DSPLIB_multiplier_perfEst(DSPLIB_kernelHandle handle, uint64_t *archCycles, uint64_t *estCycles)
{
   const DSPLIB_multiplier_PrivArgs *pArgs = (const DSPLIB_multiplier_PrivArgs *) handle;

   const uint64_t eleCount  = __C7X_VEC_SIZE_BYTES__ / pArgs->elemBytes;
   const uint64_t numInputs = pArgs->numInputs;
   uint64_t       vectors   = 0U;

   if (pArgs->reduceRows != 0U) {
      /* ideal: one vector fetched per input row and vector of columns */
      const uint64_t colVecs = DSPLIB_ceilingDiv((uint64_t) pArgs->numCols, eleCount);
      for (uint32_t i = 0U; i < pArgs->numInputs; i++) {
         vectors += colVecs * pArgs->numInRows[i];
      }
      *estCycles = (pArgs->path == DSPLIB_MULTIPLIER_PATH_REDUCE_COL_MAJOR)
                       ? DSPLIB_multiplier_reduceColMajorEst(pArgs, eleCount)
                       : DSPLIB_multiplier_reduceRowMajorEst(pArgs, eleCount);
   }
   else {
      /* ideal: one vector stored per output vector and pass */
      const uint64_t outVecs = (uint64_t) pArgs->height * DSPLIB_ceilingDiv((uint64_t) pArgs->width, eleCount);
      const uint64_t extra   = (numInputs > pArgs->first) ? (numInputs - pArgs->first) : 0U;
      uint64_t       cycles  = 93U + (58U * extra);

      vectors = outVecs * (1U + extra);
      if (numInputs >= 3U) {
         /* the three input loop only software pipelines from 10 iterations on */
         cycles += 5U + ((outVecs <= 9U) ? (11U * (outVecs - 1U)) : 0U);
      }
      if (pArgs->path == DSPLIB_MULTIPLIER_PATH_BROADCAST) {
         cycles -= 19U;
      }
      *estCycles = cycles + vectors;
   }

   *archCycles = vectors;
}

// explicit instantiation for the different data type versions
template DSPLIB_STATUS DSPLIB_multiplier_init_ci<float>(DSPLIB_kernelHandle handle);

template DSPLIB_STATUS DSPLIB_multiplier_init_ci<double>(DSPLIB_kernelHandle handle);

template DSPLIB_STATUS
DSPLIB_multiplier_exec_ci<float>(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);

template DSPLIB_STATUS
DSPLIB_multiplier_exec_ci<double>(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);

template DSPLIB_STATUS
DSPLIB_multiplier_broadcast_exec_ci<float>(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);

template DSPLIB_STATUS
DSPLIB_multiplier_broadcast_exec_ci<double>(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);
