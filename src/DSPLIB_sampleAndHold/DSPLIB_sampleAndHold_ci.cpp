// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "../common/c71/DSPLIB_inlines.h"
#include "DSPLIB_sampleAndHold_priv.h"
#include "c7x_scalable.h"
#include <cstdint>

#define SE_PARAM_BASE (0x0000)
#define SE_SE0_PARAM_OFFSET (SE_PARAM_BASE)
#define SE_SE1_PARAM_OFFSET (SE_SE0_PARAM_OFFSET + SE_PARAM_SIZE)
#define SE_SA0_PARAM_OFFSET (SE_SE1_PARAM_OFFSET + SE_PARAM_SIZE)
#define SE_SA1_PARAM_OFFSET (SE_SA0_PARAM_OFFSET + SA_PARAM_SIZE)

/* perfEst constants */
#if defined(__C7504__) || defined(__C7524__)
#define DSPLIB_SAMPLEANDHOLD_BLOCKNCHTRIG_CYCLES (57)
#define DSPLIB_SAMPLEANDHOLD_BLOCKTRIG_CYCLES (63)
#define DSPLIB_SAMPLEANDHOLD_SAMPLETRIG_CYCLES (51)
#define DSPLIB_SAMPLEANDHOLD_SAMPLETRIG_ROW_CYCLES (32)
#define DSPLIB_SAMPLEANDHOLD_INTERLEAVEDTRIG_CYCLES (54)
#define DSPLIB_SAMPLEANDHOLD_TRANSPOSEDTRIG_CYCLES (34)
#else
#define DSPLIB_SAMPLEANDHOLD_BLOCKNCHTRIG_CYCLES (54)
#define DSPLIB_SAMPLEANDHOLD_BLOCKTRIG_CYCLES (57)
#define DSPLIB_SAMPLEANDHOLD_SAMPLETRIG_CYCLES (46)
#define DSPLIB_SAMPLEANDHOLD_SAMPLETRIG_ROW_CYCLES (36)
#define DSPLIB_SAMPLEANDHOLD_INTERLEAVEDTRIG_CYCLES (48)
#define DSPLIB_SAMPLEANDHOLD_TRANSPOSEDTRIG_CYCLES (27)
#endif
#define DSPLIB_SAMPLEANDHOLD_BLOCKNCHTRIG_PAIR_CYCLES (15)
#define DSPLIB_SAMPLEANDHOLD_BLOCKNCHTRIG_MIDDLE_CYCLES (14)
#define DSPLIB_SAMPLEANDHOLD_BLOCKNCHTRIG_FLOAT_ROW_CYCLES (1)
#define DSPLIB_SAMPLEANDHOLD_SAMPLETRIG_FLOAT_ROW_CYCLES (3)
#define DSPLIB_SAMPLEANDHOLD_ROW_CYCLES (10)

/* Byte positions 0, 1, 2, ... of a vector */
#if defined(__C7504__) || defined(__C7524__)
// clang-format off
const c7x::char_vec DSPLIB_sampleAndHold_byteRamp = c7x::char_vec(
     0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31);
// clang-format on
#else
// clang-format off
const c7x::char_vec DSPLIB_sampleAndHold_byteRamp = c7x::char_vec(
     0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
    48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63);
// clang-format on
#endif

/* Shifts the bytes up by shiftBytes and fills the gap with noTrig.
 * A 32-byte shift has no instruction, so it uses a permute */
template <int32_t shiftBytes, int8_t noTrig> struct DSPLIB_sampleAndHold_shiftUp {
   static inline c7x::char_vec apply(c7x::char_vec x, c7x::uchar_vec vMaskShift)
   {
      return __shift_left_merge(x, (typename c7x::make_vector<int8_t, shiftBytes>::type) noTrig);
   }
};
template <int8_t noTrig> struct DSPLIB_sampleAndHold_shiftUp<32, noTrig> {
   static inline c7x::char_vec apply(c7x::char_vec x, c7x::uchar_vec vMaskShift)
   {
      return c7x::reinterpret<c7x::char_vec>(__permute(vMaskShift, c7x::reinterpret<c7x::uchar_vec>(x)));
   }
};

/* Running max from lane 0 up, doubling the shift each step.
 * Expanded at compile time into a fixed list of shift + max steps, no function calls */
template <int32_t stepBytes, int32_t vecBytes, int8_t noTrig, bool isDone = (stepBytes >= vecBytes)>
struct DSPLIB_sampleAndHold_scan {
   static inline c7x::char_vec apply(c7x::char_vec seedVec, c7x::uchar_vec vMaskShift)
   {
      c7x::char_vec shifted = DSPLIB_sampleAndHold_shiftUp<stepBytes, noTrig>::apply(seedVec, vMaskShift);
      return DSPLIB_sampleAndHold_scan<2 * stepBytes, vecBytes, noTrig>::apply(__max(seedVec, shifted), vMaskShift);
   }
};
template <int32_t stepBytes, int32_t vecBytes, int8_t noTrig>
struct DSPLIB_sampleAndHold_scan<stepBytes, vecBytes, noTrig, true> {
   static inline c7x::char_vec apply(c7x::char_vec seedVec, c7x::uchar_vec vMaskShift) { return seedVec; }
};

/* Loop cycles of one DSPLIB_matTrans transpose: ii = 1 per vector (32/64-bit), 16 per 16 columns (16-bit),
 * 4 per 4 columns of a 32-row block (8-bit) */
static inline uint64_t DSPLIB_sampleAndHold_matTransLoopCycles(uint64_t heightIn, uint64_t widthIn, uint64_t dataSize)
{
   uint64_t eleCount = c7x::element_count_of<c7x::uchar_vec>::value / dataSize;
   uint64_t loopCycles;

   if (dataSize == 1U) {
      loopCycles = DSPLIB_ceilingDiv(heightIn, (uint64_t) 32U) * widthIn;
   }
   else if (dataSize == 2U) {
      loopCycles = DSPLIB_ceilingDiv(heightIn, eleCount) * DSPLIB_ceilingDiv(widthIn, (uint64_t) 16U) * 16U;
   }
   else {
      loopCycles = DSPLIB_ceilingDiv(heightIn, eleCount) * widthIn;
   }

   return loopCycles;
}

void DSPLIB_sampleAndHold_perfEst(DSPLIB_kernelHandle handle, uint64_t *archCycles, uint64_t *estCycles)
{
   uint64_t sampleAndHoldStartupCycles   = 0;
   uint64_t sampleAndHoldTeardownCycles  = 0;
   uint64_t sampleAndHoldOperationCycles = 0;
   uint64_t sampleAndHoldOverheadCycles  = 0;

   DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs = (DSPLIB_sampleAndHold_PrivArgs *) handle;

   uint64_t blockSize   = pKerPrivArgs->blockSize;
   uint64_t numChannels = pKerPrivArgs->numChannels;
   uint64_t eleCount    = c7x::element_count_of<c7x::uchar_vec>::value / pKerPrivArgs->dataSize;
   uint32_t dataType    = pKerPrivArgs->dataType;
   uint64_t isFloat     = ((dataType == DSPLIB_FLOAT32) || (dataType == DSPLIB_FLOAT64)) ? 1U : 0U;

   /* Index 0 is for 64-bit types, 1 for 32-bit, 2 for 16-bit and 3 for 8-bit types */
   uint64_t typeIdx;
   if (pKerPrivArgs->dataSize == 8U) {
      typeIdx = 0U;
   }
   else if (pKerPrivArgs->dataSize == 4U) {
      typeIdx = 1U;
   }
   else if (pKerPrivArgs->dataSize == 2U) {
      typeIdx = 2U;
   }
   else {
      typeIdx = 3U;
   }

   /* interleaved: channels on the lanes, one loop iteration per sample */
   uint64_t numChBlocks               = DSPLIB_ceilingDiv(numChannels, eleCount);
   uint64_t interleaveRowCycles       = DSPLIB_SAMPLEANDHOLD_ROW_CYCLES;
   uint64_t interleaveOperationCycles = numChBlocks * blockSize;
   uint64_t interleaveStartupCycles = DSPLIB_SAMPLEANDHOLD_INTERLEAVEDTRIG_CYCLES + (numChBlocks * interleaveRowCycles);

   /* non-interleaved: one row per channel */
   uint64_t rowOperationCycles;
   uint64_t rowStartupCycles;
   if ((pKerPrivArgs->trigBlockSize == 1U) && (pKerPrivArgs->trigChannels == 1U)) {
      /* blockTrig: one flat loop over all rows, no per-row cost */
      rowOperationCycles = numChannels * DSPLIB_ceilingDiv(blockSize, eleCount);
      rowStartupCycles   = DSPLIB_SAMPLEANDHOLD_BLOCKTRIG_CYCLES;
   }
   else if (pKerPrivArgs->trigBlockSize == 1U) {
      uint64_t rowCycles = ((numChannels >> 1) * DSPLIB_SAMPLEANDHOLD_BLOCKNCHTRIG_PAIR_CYCLES) +
                           ((numChannels & 1U) * DSPLIB_SAMPLEANDHOLD_BLOCKNCHTRIG_MIDDLE_CYCLES) +
                           (isFloat * numChannels * DSPLIB_SAMPLEANDHOLD_BLOCKNCHTRIG_FLOAT_ROW_CYCLES);

      rowOperationCycles = numChannels * DSPLIB_ceilingDiv(blockSize, eleCount);
      rowStartupCycles   = DSPLIB_SAMPLEANDHOLD_BLOCKNCHTRIG_CYCLES + rowCycles;
   }
   else {
#if defined(__C7504__) || defined(__C7524__)
      const uint64_t scanII[4] = {3U, 4U, 5U, 5U};
#else
      const uint64_t scanII[4] = {4U, 5U, 5U, 6U};
#endif

      uint64_t nVecs     = DSPLIB_ceilingDiv(blockSize, eleCount);
      uint64_t rowCycles = DSPLIB_SAMPLEANDHOLD_SAMPLETRIG_ROW_CYCLES;
      rowCycles += isFloat * DSPLIB_SAMPLEANDHOLD_SAMPLETRIG_FLOAT_ROW_CYCLES;

      rowOperationCycles = numChannels * nVecs * scanII[typeIdx];
      rowStartupCycles   = DSPLIB_SAMPLEANDHOLD_SAMPLETRIG_CYCLES + (numChannels * rowCycles);
   }

   /* one packed interleaved channel runs on the row path (optimized init only),
    * so the check is repeated here */
   bool isPacked = (numChannels == 1U) && (pKerPrivArgs->strideIn == 1) && (pKerPrivArgs->strideOut == 1) &&
                   ((pKerPrivArgs->trigBlockSize == 1U) || (pKerPrivArgs->strideTrig == 1));

   if ((pKerPrivArgs->isInterleave == 0U) || isPacked) {
      sampleAndHoldOperationCycles = rowOperationCycles;
      sampleAndHoldStartupCycles   = rowStartupCycles;
   }
   else {
      sampleAndHoldOperationCycles = interleaveOperationCycles;
      sampleAndHoldStartupCycles   = interleaveStartupCycles;
   }

   if (pKerPrivArgs->isTransposed == 1U) {
      /* transposed: input and trigger into the scratch buffer, the interleaved loop, and back into the output */
      const uint64_t matTransCycles[4] = {44U, 44U, 56U, 52U};
      uint64_t       dataSize          = pKerPrivArgs->dataSize;

      uint64_t numTransposes   = 2U;
      uint64_t transposeCycles = DSPLIB_sampleAndHold_matTransLoopCycles(numChannels, blockSize, dataSize) +
                                 DSPLIB_sampleAndHold_matTransLoopCycles(blockSize, numChannels, dataSize);
      if (pKerPrivArgs->trigChannels != 1U) {
         numTransposes = 3U;
         transposeCycles += DSPLIB_sampleAndHold_matTransLoopCycles(numChannels, blockSize, dataSize);
      }

      sampleAndHoldOperationCycles = interleaveOperationCycles + transposeCycles;
      sampleAndHoldStartupCycles   = DSPLIB_SAMPLEANDHOLD_TRANSPOSEDTRIG_CYCLES + (numChBlocks * interleaveRowCycles) +
                                   (numTransposes * matTransCycles[typeIdx]);
   }

   sampleAndHoldOverheadCycles = sampleAndHoldStartupCycles + sampleAndHoldTeardownCycles;
   *estCycles                  = sampleAndHoldOperationCycles + sampleAndHoldOverheadCycles;
   *archCycles                 = sampleAndHoldOperationCycles;
}

/* Initializes one DSPLIB_matTrans transpose of the transposed path */
template <typename dataType>
static inline void DSPLIB_sampleAndHold_matTransInit(DSPLIB_matTrans_PrivArgs            *pMatTransKerPrivArgs,
                                                     const DSPLIB_bufParams2D_t          *bufParamsIn,
                                                     const DSPLIB_bufParams2D_t          *bufParamsOut,
                                                     const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs)
{
   DSPLIB_matTransInitArgs kerInitArgsMatTrans;

   kerInitArgsMatTrans.funcStyle = pKerInitArgs->funcStyle;
   kerInitArgsMatTrans.dimX      = bufParamsIn->dim_x;
   kerInitArgsMatTrans.dimY      = bufParamsIn->dim_y;

   pMatTransKerPrivArgs->widthIn   = bufParamsIn->dim_x;
   pMatTransKerPrivArgs->heightIn  = bufParamsIn->dim_y;
   pMatTransKerPrivArgs->strideIn  = bufParamsIn->stride_y;
   pMatTransKerPrivArgs->strideOut = bufParamsOut->stride_y;

   DSPLIB_matTrans_init_ci<dataType>(pMatTransKerPrivArgs, bufParamsIn, bufParamsOut, &kerInitArgsMatTrans);
}

template <typename dataType, typename trigType>
DSPLIB_STATUS DSPLIB_sampleAndHold_init_ci(DSPLIB_kernelHandle                  handle,
                                           const DSPLIB_bufParams2D_t          *bufParamsIn,
                                           const DSPLIB_bufParams2D_t          *bufParamsTrig,
                                           const DSPLIB_bufParams2D_t          *bufParamsOut,
                                           const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs)
{
   DSPLIB_STATUS                  status       = DSPLIB_SUCCESS;
   DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs = (DSPLIB_sampleAndHold_PrivArgs *) handle;
   uint8_t                       *pBlock       = pKerPrivArgs->bufPblock;

   DSPLIB_DEBUGPRINTFN(0, "Enter DSPLIB_sampleAndHold_init_ci \n");

   typedef typename c7x::make_full_vector<dataType>::type vec;
   typedef typename c7x::make_full_vector<trigType>::type trigVec;

   uint32_t blockSize     = pKerPrivArgs->blockSize;
   uint32_t numChannels   = pKerPrivArgs->numChannels;
   uint32_t trigBlockSize = pKerPrivArgs->trigBlockSize;
   uint32_t trigChannels  = pKerPrivArgs->trigChannels;
   int32_t  strideIn      = pKerPrivArgs->strideIn;
   int32_t  strideTrig    = pKerPrivArgs->strideTrig;
   int32_t  strideOut     = pKerPrivArgs->strideOut;

   __SE_TEMPLATE_v1 se0Params = __gen_SE_TEMPLATE_v1();
   __SE_TEMPLATE_v1 se1Params = __gen_SE_TEMPLATE_v1();
   __SA_TEMPLATE_v1 sa0Params = __gen_SA_TEMPLATE_v1();
   __SA_TEMPLATE_v1 sa1Params = __gen_SA_TEMPLATE_v1();

   if (pKerPrivArgs->isTransposed == 1U) {
      /* DSPLIB_matTrans transposes the rows into the scratch buffer, one row of scratchStride elements per sample,
       * and back into the output. The interleaved loop runs on the scratch buffer in place */
      uint32_t             eleCount      = c7x::element_count_of<vec>::value;
      int32_t              scratchStride = (int32_t) (DSPLIB_ceilingDiv(numChannels, eleCount) * eleCount);
      DSPLIB_bufParams2D_t bufParamsScratch;
      DSPLIB_bufParams2D_t bufParamsTrigScratch;

      bufParamsScratch.data_type = bufParamsIn->data_type;
      bufParamsScratch.dim_x     = numChannels;
      bufParamsScratch.dim_y     = blockSize;
      bufParamsScratch.stride_y  = scratchStride * (int32_t) sizeof(dataType);

      bufParamsTrigScratch           = bufParamsScratch;
      bufParamsTrigScratch.data_type = bufParamsTrig->data_type;
      bufParamsTrigScratch.stride_y  = scratchStride * (int32_t) sizeof(trigType);

      DSPLIB_sampleAndHold_matTransInit<dataType>(&pKerPrivArgs->matTransInArgs, bufParamsIn, &bufParamsScratch,
                                                  pKerInitArgs);
      DSPLIB_sampleAndHold_matTransInit<trigType>(&pKerPrivArgs->matTransTrigArgs, bufParamsTrig, &bufParamsTrigScratch,
                                                  pKerInitArgs);
      DSPLIB_sampleAndHold_matTransInit<dataType>(&pKerPrivArgs->matTransOutArgs, &bufParamsScratch, bufParamsOut,
                                                  pKerInitArgs);

      /* a shared trigger stays one row of blockSize samples */
      strideIn   = scratchStride;
      strideOut  = scratchStride;
      strideTrig = (trigChannels == 1U) ? 1 : scratchStride;
   }

   if ((pKerPrivArgs->isInterleave == 1U) || (pKerPrivArgs->isTransposed == 1U)) {
      /* channels on the lanes, DECDIM masks lanes past the last channel */
      uint32_t eleCount     = c7x::element_count_of<vec>::value;
      uint32_t chPerVec     = (numChannels < eleCount) ? numChannels : eleCount;
      uint32_t numChBlocks  = DSPLIB_ceilingDiv(numChannels, eleCount);
      int32_t  trigSampStep = (trigBlockSize == 1U) ? 0 : strideTrig;

      se0Params.ELETYPE       = c7x::se_eletype<vec>::value;
      se0Params.VECLEN        = c7x::se_veclen<vec>::value;
      se0Params.ICNT0         = chPerVec;
      se0Params.ICNT1         = blockSize;
      se0Params.DIM1          = strideIn;
      se0Params.ICNT2         = numChBlocks;
      se0Params.DIM2          = (int32_t) eleCount;
      se0Params.DIMFMT        = __SE_DIMFMT_3D;
      se0Params.DECDIM1       = __SE_DECDIM_DIM2;
      se0Params.DECDIM1_WIDTH = numChannels;

      se1Params.ELETYPE = c7x::se_eletype<trigVec>::value;
      se1Params.VECLEN  = c7x::se_veclen<trigVec>::value;
      se1Params.ICNT1   = blockSize;
      se1Params.DIM1    = trigSampStep;
      se1Params.ICNT2   = numChBlocks;
      se1Params.DIMFMT  = __SE_DIMFMT_3D;

      if (trigChannels == 1U) {
         /* shared trigger: copy it to all lanes */
         se1Params.ICNT0  = 1U;
         se1Params.ELEDUP = c7x::se_eledup<trigType>::value;
         se1Params.DIM2   = 0;
      }
      else {
         se1Params.ICNT0         = chPerVec;
         se1Params.DIM2          = (int32_t) eleCount;
         se1Params.DECDIM1       = __SE_DECDIM_DIM2;
         se1Params.DECDIM1_WIDTH = numChannels;
      }

      sa0Params.VECLEN        = c7x::sa_veclen<vec>::value;
      sa0Params.ICNT0         = chPerVec;
      sa0Params.ICNT1         = blockSize;
      sa0Params.DIM1          = strideOut;
      sa0Params.ICNT2         = numChBlocks;
      sa0Params.DIM2          = (int32_t) eleCount;
      sa0Params.DIMFMT        = __SA_DIMFMT_3D;
      sa0Params.DECDIM1       = __SA_DECDIM_DIM2;
      sa0Params.DECDIM1_WIDTH = numChannels;

      /* held values of one channel block */
      sa1Params.VECLEN        = c7x::sa_veclen<vec>::value;
      sa1Params.ICNT0         = chPerVec;
      sa1Params.ICNT1         = numChBlocks;
      sa1Params.DIM1          = (int32_t) eleCount;
      sa1Params.DIMFMT        = __SA_DIMFMT_2D;
      sa1Params.DECDIM1       = __SA_DECDIM_DIM1;
      sa1Params.DECDIM1_WIDTH = numChannels;

      pKerPrivArgs->nVecs = numChBlocks;
   }
   else {
      /* samples on the lanes, one stream over all rows */
      uint32_t eleCount       = c7x::element_count_of<vec>::value;
      uint32_t nVecs          = DSPLIB_ceilingDiv(blockSize, eleCount);
      bool     isBlockNchTrig = (trigBlockSize == 1U) && (trigChannels != 1U);
      bool     isBlockTrig    = (trigBlockSize == 1U) && (trigChannels == 1U);
      /* per-channel block trigger: two rows per pass, SE0/SA0 from the top, SE1/SA1 from the bottom.
       * SE0/SA0 also take the middle row when the channel count is odd */
      uint32_t numRows  = isBlockNchTrig ? DSPLIB_ceilingDiv(numChannels, 2U) : numChannels;
      uint32_t numRowsB = numChannels >> 1;

      se0Params.ELETYPE = c7x::se_eletype<vec>::value;
      se0Params.VECLEN  = c7x::se_veclen<vec>::value;
      se0Params.ICNT0   = blockSize;
      se0Params.ICNT1   = numRows;
      se0Params.DIM1    = strideIn;
      se0Params.DIMFMT  = __SE_DIMFMT_2D;

      if (isBlockNchTrig) {
         /* start at the last row and go up */
         se1Params       = se0Params;
         se1Params.ICNT1 = numRowsB;
         se1Params.DIM1  = -strideIn;

         sa1Params.VECLEN = c7x::sa_veclen<vec>::value;
         sa1Params.ICNT0  = blockSize;
         sa1Params.ICNT1  = numRowsB;
         sa1Params.DIM1   = -strideOut;
         sa1Params.DIMFMT = __SA_DIMFMT_2D;
      }
      else if (isBlockTrig) {
         /* shared block trigger: SE1 repeats each row's held value,
          * SA1 points at the same value to write it back */
         se1Params.ELETYPE = c7x::se_eletype<vec>::value;
         se1Params.VECLEN  = c7x::se_veclen<vec>::value;
         se1Params.ELEDUP  = c7x::se_eledup<dataType>::value;
         se1Params.ICNT0   = 1U;
         se1Params.ICNT1   = nVecs;
         se1Params.DIM1    = 0;
         se1Params.ICNT2   = numChannels;
         se1Params.DIM2    = 1;
         se1Params.DIMFMT  = __SE_DIMFMT_3D;

         sa1Params.VECLEN = c7x::sa_veclen<vec>::value;
         sa1Params.ICNT0  = 1U;
         sa1Params.ICNT1  = nVecs;
         sa1Params.DIM1   = 0;
         sa1Params.ICNT2  = numChannels;
         sa1Params.DIM2   = 1;
         sa1Params.DIMFMT = __SA_DIMFMT_3D;
      }
      else {
         /* per-sample trigger: samples past the row end read as 0 (no trigger) */
         se1Params.ELETYPE = c7x::se_eletype<trigVec>::value;
         se1Params.VECLEN  = c7x::se_veclen<trigVec>::value;
         se1Params.ICNT0   = eleCount;
         se1Params.ICNT1   = nVecs;
         se1Params.DIM1    = (int32_t) eleCount;
         se1Params.ICNT2   = numChannels;
         se1Params.DIM2    = (trigChannels == 1U) ? 0 : strideTrig;
         se1Params.DIMFMT  = __SE_DIMFMT_3D;

         se1Params.DECDIM1       = __SE_DECDIM_DIM1;
         se1Params.DECDIM1_WIDTH = blockSize;
      }

      sa0Params.VECLEN = c7x::sa_veclen<vec>::value;
      sa0Params.ICNT0  = blockSize;
      sa0Params.ICNT1  = numRows;
      sa0Params.DIM1   = strideOut;
      sa0Params.DIMFMT = __SA_DIMFMT_2D;

      pKerPrivArgs->nVecs = nVecs;
   }

   *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET) = se0Params;
   *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE1_PARAM_OFFSET) = se1Params;
   *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA0_PARAM_OFFSET) = sa0Params;
   *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA1_PARAM_OFFSET) = sa1Params;

   return status;
}

template DSPLIB_STATUS DSPLIB_sampleAndHold_init_ci<int8_t, int8_t>(DSPLIB_kernelHandle                  handle,
                                                                    const DSPLIB_bufParams2D_t          *bufParamsIn,
                                                                    const DSPLIB_bufParams2D_t          *bufParamsTrig,
                                                                    const DSPLIB_bufParams2D_t          *bufParamsOut,
                                                                    const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs);

template DSPLIB_STATUS DSPLIB_sampleAndHold_init_ci<uint8_t, int8_t>(DSPLIB_kernelHandle                  handle,
                                                                     const DSPLIB_bufParams2D_t          *bufParamsIn,
                                                                     const DSPLIB_bufParams2D_t          *bufParamsTrig,
                                                                     const DSPLIB_bufParams2D_t          *bufParamsOut,
                                                                     const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs);

template DSPLIB_STATUS
DSPLIB_sampleAndHold_init_ci<int16_t, int16_t>(DSPLIB_kernelHandle                  handle,
                                               const DSPLIB_bufParams2D_t          *bufParamsIn,
                                               const DSPLIB_bufParams2D_t          *bufParamsTrig,
                                               const DSPLIB_bufParams2D_t          *bufParamsOut,
                                               const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs);

template DSPLIB_STATUS
DSPLIB_sampleAndHold_init_ci<uint16_t, int16_t>(DSPLIB_kernelHandle                  handle,
                                                const DSPLIB_bufParams2D_t          *bufParamsIn,
                                                const DSPLIB_bufParams2D_t          *bufParamsTrig,
                                                const DSPLIB_bufParams2D_t          *bufParamsOut,
                                                const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs);

template DSPLIB_STATUS
DSPLIB_sampleAndHold_init_ci<int32_t, int32_t>(DSPLIB_kernelHandle                  handle,
                                               const DSPLIB_bufParams2D_t          *bufParamsIn,
                                               const DSPLIB_bufParams2D_t          *bufParamsTrig,
                                               const DSPLIB_bufParams2D_t          *bufParamsOut,
                                               const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs);

template DSPLIB_STATUS
DSPLIB_sampleAndHold_init_ci<uint32_t, int32_t>(DSPLIB_kernelHandle                  handle,
                                                const DSPLIB_bufParams2D_t          *bufParamsIn,
                                                const DSPLIB_bufParams2D_t          *bufParamsTrig,
                                                const DSPLIB_bufParams2D_t          *bufParamsOut,
                                                const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs);

template DSPLIB_STATUS
DSPLIB_sampleAndHold_init_ci<int64_t, int64_t>(DSPLIB_kernelHandle                  handle,
                                               const DSPLIB_bufParams2D_t          *bufParamsIn,
                                               const DSPLIB_bufParams2D_t          *bufParamsTrig,
                                               const DSPLIB_bufParams2D_t          *bufParamsOut,
                                               const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs);

template DSPLIB_STATUS
DSPLIB_sampleAndHold_init_ci<uint64_t, int64_t>(DSPLIB_kernelHandle                  handle,
                                                const DSPLIB_bufParams2D_t          *bufParamsIn,
                                                const DSPLIB_bufParams2D_t          *bufParamsTrig,
                                                const DSPLIB_bufParams2D_t          *bufParamsOut,
                                                const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs);

template DSPLIB_STATUS DSPLIB_sampleAndHold_init_ci<float, int32_t>(DSPLIB_kernelHandle                  handle,
                                                                    const DSPLIB_bufParams2D_t          *bufParamsIn,
                                                                    const DSPLIB_bufParams2D_t          *bufParamsTrig,
                                                                    const DSPLIB_bufParams2D_t          *bufParamsOut,
                                                                    const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs);

template DSPLIB_STATUS DSPLIB_sampleAndHold_init_ci<double, int64_t>(DSPLIB_kernelHandle                  handle,
                                                                     const DSPLIB_bufParams2D_t          *bufParamsIn,
                                                                     const DSPLIB_bufParams2D_t          *bufParamsTrig,
                                                                     const DSPLIB_bufParams2D_t          *bufParamsOut,
                                                                     const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs);

/* Non-interleaved, one trigger for the whole block:
 * hold or track is decided once, then all rows run in one loop */
template <typename dataType, typename trigType>
DSPLIB_STATUS DSPLIB_sampleAndHold_blockTrig_exec_ci(DSPLIB_kernelHandle handle,
                                                     void *restrict pIn,
                                                     void *restrict pTrig,
                                                     void *restrict pOut,
                                                     void *restrict pScratch)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;
   typedef typename c7x::make_full_vector<trigType>::type trigVec;

   DSPLIB_STATUS                  status       = DSPLIB_SUCCESS;
   DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs = (DSPLIB_sampleAndHold_PrivArgs *) handle;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_sampleAndHold_blockTrig_exec_ci");

   const dataType *restrict pInLocal   = (const dataType *) pIn;
   const trigType *restrict pTrigLocal = (const trigType *) pTrig;
   dataType *restrict pOutLocal        = (dataType *) pOut;

   uint8_t         *pBlock    = pKerPrivArgs->bufPblock;
   __SE_TEMPLATE_v1 se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);
   __SE_TEMPLATE_v1 se1Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE1_PARAM_OFFSET);
   __SA_TEMPLATE_v1 sa0Params = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA0_PARAM_OFFSET);
   __SA_TEMPLATE_v1 sa1Params = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA1_PARAM_OFFSET);

   const trigVec zeroVec = (trigVec) 0;

   int32_t  numVecs  = (int32_t) (pKerPrivArgs->numChannels * pKerPrivArgs->nVecs);
   uint32_t tailLane = (pKerPrivArgs->blockSize - 1U) % (uint32_t) c7x::element_count_of<vec>::value;

   dataType *restrict pHeld = (dataType *) pKerPrivArgs->heldValues;
   __vpred holdPred         = __cmp_eq_pred((trigVec) (*pTrigLocal), zeroVec);

   __SE0_OPEN(pInLocal, se0Params);
   __SE1_OPEN(pHeld, se1Params);
   __SA0_OPEN(sa0Params);
   __SA1_OPEN(sa1Params);

   /* held value is stored every vector, the last store of the row counts.
    * Early stores are safe: a held row writes back the same value */
#pragma MUST_ITERATE(1, , )
   for (int32_t vecCount = 0; vecCount < numVecs; vecCount++) {
      vec vecIn   = c7x::strm_eng<0, vec>::get_adv();
      vec heldVec = c7x::strm_eng<1, vec>::get_adv();
      vec vecOut  = __select(holdPred, heldVec, vecIn);

      __vpred tmp       = c7x::strm_agen<0, vec>::get_vpred();
      vec    *pStoreVec = c7x::strm_agen<0, vec>::get_adv(pOutLocal);
      __vstore_pred(tmp, pStoreVec, vecOut);

      dataType *pHeldOut = (dataType *) c7x::strm_agen<1, vec>::get_adv(pHeld);
      *pHeldOut          = __get_vector_element(vecOut, tailLane);
   }

   __SE0_CLOSE();
   __SE1_CLOSE();
   __SA0_CLOSE();
   __SA1_CLOSE();

   return status;
}

/* Non-interleaved, one trigger per channel: each row is fully held or fully tracked.
 * Two rows per pass, one from each end, to use both SEs */
template <typename dataType, typename trigType>
DSPLIB_STATUS DSPLIB_sampleAndHold_blockNchTrig_exec_ci(DSPLIB_kernelHandle handle,
                                                        void *restrict pIn,
                                                        void *restrict pTrig,
                                                        void *restrict pOut,
                                                        void *restrict pScratch)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;
   typedef typename c7x::make_full_vector<trigType>::type trigVec;

   DSPLIB_STATUS                  status       = DSPLIB_SUCCESS;
   DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs = (DSPLIB_sampleAndHold_PrivArgs *) handle;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_sampleAndHold_blockNchTrig_exec_ci");

   const dataType *restrict pInLocal   = (const dataType *) pIn;
   const trigType *restrict pTrigLocal = (const trigType *) pTrig;
   dataType *restrict pOutLocal        = (dataType *) pOut;

   uint8_t         *pBlock    = pKerPrivArgs->bufPblock;
   __SE_TEMPLATE_v1 se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);
   __SE_TEMPLATE_v1 se1Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE1_PARAM_OFFSET);
   __SA_TEMPLATE_v1 sa0Params = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA0_PARAM_OFFSET);
   __SA_TEMPLATE_v1 sa1Params = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA1_PARAM_OFFSET);

   const trigVec zeroVec = (trigVec) 0;

   int32_t  numChannels = (int32_t) pKerPrivArgs->numChannels;
   int32_t  numPairs    = numChannels >> 1;
   int32_t  numMiddle   = numChannels & 1;
   int32_t  nVecs       = (int32_t) pKerPrivArgs->nVecs;
   int32_t  trigChStep  = pKerPrivArgs->trigChStep;
   int32_t  lastCh      = numChannels - 1;
   uint32_t tailLane    = (pKerPrivArgs->blockSize - 1U) % (uint32_t) c7x::element_count_of<vec>::value;

   dataType *restrict pHeld = (dataType *) pKerPrivArgs->heldValues;
   dataType       *pHeldA   = pHeld;
   dataType       *pHeldB   = pHeld + lastCh;
   const trigType *pTrigA   = pTrigLocal;
   const trigType *pTrigB   = pTrigLocal + (lastCh * trigChStep);
   dataType       *pOutB    = pOutLocal + (lastCh * pKerPrivArgs->strideOut);

   __SE0_OPEN(pInLocal, se0Params);
   __SE1_OPEN(pInLocal + (lastCh * pKerPrivArgs->strideIn), se1Params);
   __SA0_OPEN(sa0Params);
   __SA1_OPEN(sa1Params);

   /* read both rows' trigger and held value first */
   for (int32_t pairCount = 0; pairCount < numPairs; pairCount++) {
      __vpred holdPredA = __cmp_eq_pred((trigVec) (*pTrigA), zeroVec);
      __vpred holdPredB = __cmp_eq_pred((trigVec) (*pTrigB), zeroVec);
      vec     heldA     = (vec) (*pHeldA);
      vec     heldB     = (vec) (*pHeldB);
      pTrigA            = pTrigA + trigChStep;
      pTrigB            = pTrigB - trigChStep;
      vec vecOutA       = (vec) 0;
      vec vecOutB       = (vec) 0;

      /* 1 + trip_cnt * 2 */
#pragma MUST_ITERATE(1, , )
      for (int32_t vecCount = 0; vecCount < nVecs; vecCount++) {
         vec vecInA = c7x::strm_eng<0, vec>::get_adv();
         vec vecInB = c7x::strm_eng<1, vec>::get_adv();
         vecOutA    = __select(holdPredA, heldA, vecInA);
         vecOutB    = __select(holdPredB, heldB, vecInB);

         __vpred tmpA       = c7x::strm_agen<0, vec>::get_vpred();
         vec    *pStoreVecA = c7x::strm_agen<0, vec>::get_adv(pOutLocal);
         __vstore_pred(tmpA, pStoreVecA, vecOutA);
         __vpred tmpB       = c7x::strm_agen<1, vec>::get_vpred();
         vec    *pStoreVecB = c7x::strm_agen<1, vec>::get_adv(pOutB);
         __vstore_pred(tmpB, pStoreVecB, vecOutB);
      }

      *pHeldA = __get_vector_element(vecOutA, tailLane);
      *pHeldB = __get_vector_element(vecOutB, tailLane);
      pHeldA++;
      pHeldB--;
   }

   /* middle row of an odd channel count, SE0/SA0 are already there */
   for (int32_t rowCount = 0; rowCount < numMiddle; rowCount++) {
      __vpred holdPredA = __cmp_eq_pred((trigVec) (*pTrigA), zeroVec);
      vec     heldA     = (vec) (*pHeldA);
      vec     vecOutA   = (vec) 0;

      /* 1 + trip_cnt * 1 */
#pragma MUST_ITERATE(1, , )
      for (int32_t vecCount = 0; vecCount < nVecs; vecCount++) {
         vec vecInA = c7x::strm_eng<0, vec>::get_adv();
         vecOutA    = __select(holdPredA, heldA, vecInA);

         __vpred tmpA       = c7x::strm_agen<0, vec>::get_vpred();
         vec    *pStoreVecA = c7x::strm_agen<0, vec>::get_adv(pOutLocal);
         __vstore_pred(tmpA, pStoreVecA, vecOutA);
      }

      *pHeldA = __get_vector_element(vecOutA, tailLane);
   }

   __SE0_CLOSE();
   __SE1_CLOSE();
   __SA0_CLOSE();
   __SA1_CLOSE();

   return status;
}

/* Non-interleaved, one trigger per sample: each lane takes the input at the last trigger at or before it,
 * or the carry (last output of the previous vector) if there is none */
template <typename dataType, typename trigType>
DSPLIB_STATUS DSPLIB_sampleAndHold_sampleTrig_exec_ci(DSPLIB_kernelHandle handle,
                                                      void *restrict pIn,
                                                      void *restrict pTrig,
                                                      void *restrict pOut,
                                                      void *restrict pScratch)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;
   typedef typename c7x::make_full_vector<trigType>::type trigVec;
   typedef typename c7x::make_full_vector<trigType>::type laneVec;

   DSPLIB_STATUS                  status       = DSPLIB_SUCCESS;
   DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs = (DSPLIB_sampleAndHold_PrivArgs *) handle;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_sampleAndHold_sampleTrig_exec_ci");

   const dataType *restrict pInLocal   = (const dataType *) pIn;
   const trigType *restrict pTrigLocal = (const trigType *) pTrig;
   dataType *restrict pOutLocal        = (dataType *) pOut;

   uint8_t         *pBlock    = pKerPrivArgs->bufPblock;
   __SE_TEMPLATE_v1 se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);
   __SE_TEMPLATE_v1 se1Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE1_PARAM_OFFSET);
   __SA_TEMPLATE_v1 sa0Params = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA0_PARAM_OFFSET);

   const int32_t vecBytes  = (int32_t) c7x::element_count_of<c7x::uchar_vec>::value;
   const int32_t dataBytes = (int32_t) sizeof(dataType);

   int32_t numChannels      = (int32_t) pKerPrivArgs->numChannels;
   int32_t nVecs            = (int32_t) pKerPrivArgs->nVecs;
   dataType *restrict pHeld = (dataType *) pKerPrivArgs->heldValues;

   c7x::uchar_vec vMaskLast  = *(c7x::uchar_vec *) pKerPrivArgs->maskLast;
   c7x::uchar_vec vMaskShift = c7x::reinterpret<c7x::uchar_vec>(DSPLIB_sampleAndHold_byteRamp & (c7x::char_vec) 31);
   /* marks an untriggered lane, must be below every byte index:
    * -128 for 8-bit (lane 0 has index 0), 0 for wider types */
   constexpr int8_t noTrig      = (dataBytes == 1) ? -128 : 0;
   laneVec          rampLaneVec = c7x::reinterpret<laneVec>(DSPLIB_sampleAndHold_byteRamp);
   laneVec          noTrigVec   = c7x::reinterpret<laneVec>((c7x::char_vec) noTrig);
   trigVec          zeroTrigVec = (trigVec) 0;

   __SE0_OPEN(pInLocal, se0Params);
   __SE1_OPEN(pTrigLocal, se1Params);
   __SA0_OPEN(sa0Params);

   /* held value read once per row, streams continue across rows */
   for (int32_t chCount = 0; chCount < numChannels; chCount++) {
      vec carryVec = (vec) (pHeld[chCount]);

      /* 23 + trip_cnt * 4 (32-bit types) */
#pragma MUST_ITERATE(1, , )
      for (int32_t vecCount = 0; vecCount < nVecs; vecCount++) {
         vec     vecIn    = c7x::strm_eng<0, vec>::get_adv();
         __vpred holdPred = __cmp_eq_pred(c7x::strm_eng<1, trigVec>::get_adv(), zeroTrigVec);

         /* each byte gets the index of the last triggered lane at or before it (permute control),
          * noTrig means no trigger yet */
         c7x::char_vec seedVec  = c7x::reinterpret<c7x::char_vec>(__select(holdPred, noTrigVec, rampLaneVec));
         c7x::char_vec vLastIdx = DSPLIB_sampleAndHold_scan<dataBytes, vecBytes, noTrig>::apply(seedVec, vMaskShift);

         __vpred        untrackPred = __cmp_eq_pred(c7x::reinterpret<laneVec>(vLastIdx), noTrigVec);
         c7x::uchar_vec gatherCtl   = c7x::reinterpret<c7x::uchar_vec>(vLastIdx);
         c7x::uchar_vec inBytes     = c7x::reinterpret<c7x::uchar_vec>(vecIn);
         vec            trackVec    = c7x::reinterpret<vec>(__permute(gatherCtl, inBytes));
         vec            vecOut      = __select(untrackPred, carryVec, trackVec);

         __vpred tmp       = c7x::strm_agen<0, vec>::get_vpred();
         vec    *pStoreVec = c7x::strm_agen<0, vec>::get_adv(pOutLocal);
         __vstore_pred(tmp, pStoreVec, vecOut);

         /* only select on the loop-carried path, keeps the II low */
         vec     lastVec = c7x::reinterpret<vec>(__permute(vMaskLast, c7x::reinterpret<c7x::uchar_vec>(trackVec)));
         int32_t anyTrig = (__popcount_char(holdPred) != (uint32_t) vecBytes) ? 1 : 0;
         carryVec        = (anyTrig != 0) ? lastVec : carryVec;
      }

      /* last output of the row is the new held value */
      pHeld[chCount] = __get_vector_element(carryVec, 0U);
   }

   __SE0_CLOSE();
   __SE1_CLOSE();
   __SA0_CLOSE();

   return status;
}

/* Transposed path, shared trigger: DSPLIB_matTrans transposes the input into the scratch buffer, the interleaved
 * loop runs on it in place (SE0 reads each sample row before SA0 writes it) and DSPLIB_matTrans transposes it back
 * into the output */
template <typename dataType, typename trigType>
DSPLIB_STATUS DSPLIB_sampleAndHold_transposedTrig_exec_ci(DSPLIB_kernelHandle handle,
                                                          void *restrict pIn,
                                                          void *restrict pTrig,
                                                          void *restrict pOut,
                                                          void *restrict pScratch)
{
   DSPLIB_STATUS                  status       = DSPLIB_SUCCESS;
   DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs = (DSPLIB_sampleAndHold_PrivArgs *) handle;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_sampleAndHold_transposedTrig_exec_ci");

   DSPLIB_matTrans_exec_ci<dataType>(&pKerPrivArgs->matTransInArgs, pIn, pScratch);
   status = DSPLIB_sampleAndHold_interleavedTrig_exec_ci<dataType, trigType>(handle, pScratch, pTrig, pScratch, NULL);
   DSPLIB_matTrans_exec_ci<dataType>(&pKerPrivArgs->matTransOutArgs, pScratch, pOut);

   return status;
}

/* Transposed path, per-channel trigger: the trigger rows are also transposed, into the second part of the scratch
 * buffer */
template <typename dataType, typename trigType>
DSPLIB_STATUS DSPLIB_sampleAndHold_transposedNchTrig_exec_ci(DSPLIB_kernelHandle handle,
                                                             void *restrict pIn,
                                                             void *restrict pTrig,
                                                             void *restrict pOut,
                                                             void *restrict pScratch)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;

   DSPLIB_STATUS                  status       = DSPLIB_SUCCESS;
   DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs = (DSPLIB_sampleAndHold_PrivArgs *) handle;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_sampleAndHold_transposedNchTrig_exec_ci");

   int32_t eleCount      = c7x::element_count_of<vec>::value;
   int32_t scratchStride = pKerPrivArgs->matTransOutArgs.strideIn / (int32_t) sizeof(dataType);
   int32_t scratchSize   = DSPLIB_ceilingDiv((int32_t) pKerPrivArgs->blockSize, eleCount) * eleCount * scratchStride;
   dataType *restrict pScratchLocal = (dataType *) pScratch;
   trigType *restrict pTrigScratch  = (trigType *) (pScratchLocal + scratchSize);

   DSPLIB_matTrans_exec_ci<dataType>(&pKerPrivArgs->matTransInArgs, pIn, pScratchLocal);
   DSPLIB_matTrans_exec_ci<trigType>(&pKerPrivArgs->matTransTrigArgs, pTrig, pTrigScratch);
   status = DSPLIB_sampleAndHold_interleavedTrig_exec_ci<dataType, trigType>(handle, pScratchLocal, pTrigScratch,
                                                                             pScratchLocal, NULL);
   DSPLIB_matTrans_exec_ci<dataType>(&pKerPrivArgs->matTransOutArgs, pScratchLocal, pOut);

   return status;
}

/* Interleaved, any trigger shape: per sample, each lane selects the input or the held value */
template <typename dataType, typename trigType>
DSPLIB_STATUS DSPLIB_sampleAndHold_interleavedTrig_exec_ci(DSPLIB_kernelHandle handle,
                                                           void *restrict pIn,
                                                           void *restrict pTrig,
                                                           void *restrict pOut,
                                                           void *restrict pScratch)
{
   typedef typename c7x::make_full_vector<dataType>::type vec;
   typedef typename c7x::make_full_vector<trigType>::type trigVec;

   DSPLIB_STATUS                  status       = DSPLIB_SUCCESS;
   DSPLIB_sampleAndHold_PrivArgs *pKerPrivArgs = (DSPLIB_sampleAndHold_PrivArgs *) handle;

   DSPLIB_DEBUGPRINTFN(0, "%s\n", "Enter DSPLIB_sampleAndHold_interleavedTrig_exec_ci");

   const dataType *restrict pInLocal   = (const dataType *) pIn;
   const trigType *restrict pTrigLocal = (const trigType *) pTrig;
   dataType *restrict pOutLocal        = (dataType *) pOut;

   uint8_t         *pBlock    = pKerPrivArgs->bufPblock;
   __SE_TEMPLATE_v1 se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);
   __SE_TEMPLATE_v1 se1Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE1_PARAM_OFFSET);
   __SA_TEMPLATE_v1 sa0Params = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA0_PARAM_OFFSET);
   __SA_TEMPLATE_v1 sa1Params = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA1_PARAM_OFFSET);

   int32_t blockSize        = (int32_t) pKerPrivArgs->blockSize;
   int32_t numChBlocks      = (int32_t) pKerPrivArgs->nVecs;
   dataType *restrict pHeld = (dataType *) pKerPrivArgs->heldValues;
   trigVec zeroVec          = (trigVec) 0;

   __SE0_OPEN(pInLocal, se0Params);
   __SE1_OPEN(pTrigLocal, se1Params);
   __SA0_OPEN(sa0Params);
   __SA1_OPEN(sa1Params);

   for (int32_t blockCount = 0; blockCount < numChBlocks; blockCount++) {
      __vpred heldPred = c7x::strm_agen<1, vec>::get_vpred();
      vec    *pHeldVec = c7x::strm_agen<1, vec>::get_adv(pHeld);
      vec     heldVec  = __vload_pred(heldPred, pHeldVec);

      /* 2 + trip_cnt * 1 */
#pragma MUST_ITERATE(1, , )
      for (int32_t sampCount = 0; sampCount < blockSize; sampCount++) {
         vec     vecIn    = c7x::strm_eng<0, vec>::get_adv();
         trigVec vecTrig  = c7x::strm_eng<1, trigVec>::get_adv();
         __vpred holdPred = __cmp_eq_pred(vecTrig, zeroVec);

         heldVec = __select(holdPred, heldVec, vecIn);

         __vpred tmp       = c7x::strm_agen<0, vec>::get_vpred();
         vec    *pStoreVec = c7x::strm_agen<0, vec>::get_adv(pOutLocal);
         __vstore_pred(tmp, pStoreVec, heldVec);
      }

      __vstore_pred(heldPred, pHeldVec, heldVec);
   }

   __SE0_CLOSE();
   __SE1_CLOSE();
   __SA0_CLOSE();
   __SA1_CLOSE();

   return status;
}

template DSPLIB_STATUS DSPLIB_sampleAndHold_blockTrig_exec_ci<int8_t, int8_t>(DSPLIB_kernelHandle handle,
                                                                              void *restrict pIn,
                                                                              void *restrict pTrig,
                                                                              void *restrict pOut,
                                                                              void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_blockNchTrig_exec_ci<int8_t, int8_t>(DSPLIB_kernelHandle handle,
                                                                                 void *restrict pIn,
                                                                                 void *restrict pTrig,
                                                                                 void *restrict pOut,
                                                                                 void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_sampleTrig_exec_ci<int8_t, int8_t>(DSPLIB_kernelHandle handle,
                                                                               void *restrict pIn,
                                                                               void *restrict pTrig,
                                                                               void *restrict pOut,
                                                                               void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_interleavedTrig_exec_ci<int8_t, int8_t>(DSPLIB_kernelHandle handle,
                                                                                    void *restrict pIn,
                                                                                    void *restrict pTrig,
                                                                                    void *restrict pOut,
                                                                                    void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedTrig_exec_ci<int8_t, int8_t>(DSPLIB_kernelHandle handle,
                                                                                   void *restrict pIn,
                                                                                   void *restrict pTrig,
                                                                                   void *restrict pOut,
                                                                                   void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedNchTrig_exec_ci<int8_t, int8_t>(DSPLIB_kernelHandle handle,
                                                                                      void *restrict pIn,
                                                                                      void *restrict pTrig,
                                                                                      void *restrict pOut,
                                                                                      void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_blockTrig_exec_ci<uint8_t, int8_t>(DSPLIB_kernelHandle handle,
                                                                               void *restrict pIn,
                                                                               void *restrict pTrig,
                                                                               void *restrict pOut,
                                                                               void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_blockNchTrig_exec_ci<uint8_t, int8_t>(DSPLIB_kernelHandle handle,
                                                                                  void *restrict pIn,
                                                                                  void *restrict pTrig,
                                                                                  void *restrict pOut,
                                                                                  void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_sampleTrig_exec_ci<uint8_t, int8_t>(DSPLIB_kernelHandle handle,
                                                                                void *restrict pIn,
                                                                                void *restrict pTrig,
                                                                                void *restrict pOut,
                                                                                void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_interleavedTrig_exec_ci<uint8_t, int8_t>(DSPLIB_kernelHandle handle,
                                                                                     void *restrict pIn,
                                                                                     void *restrict pTrig,
                                                                                     void *restrict pOut,
                                                                                     void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedTrig_exec_ci<uint8_t, int8_t>(DSPLIB_kernelHandle handle,
                                                                                    void *restrict pIn,
                                                                                    void *restrict pTrig,
                                                                                    void *restrict pOut,
                                                                                    void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedNchTrig_exec_ci<uint8_t, int8_t>(DSPLIB_kernelHandle handle,
                                                                                       void *restrict pIn,
                                                                                       void *restrict pTrig,
                                                                                       void *restrict pOut,
                                                                                       void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_blockTrig_exec_ci<int16_t, int16_t>(DSPLIB_kernelHandle handle,
                                                                                void *restrict pIn,
                                                                                void *restrict pTrig,
                                                                                void *restrict pOut,
                                                                                void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_blockNchTrig_exec_ci<int16_t, int16_t>(DSPLIB_kernelHandle handle,
                                                                                   void *restrict pIn,
                                                                                   void *restrict pTrig,
                                                                                   void *restrict pOut,
                                                                                   void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_sampleTrig_exec_ci<int16_t, int16_t>(DSPLIB_kernelHandle handle,
                                                                                 void *restrict pIn,
                                                                                 void *restrict pTrig,
                                                                                 void *restrict pOut,
                                                                                 void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_interleavedTrig_exec_ci<int16_t, int16_t>(DSPLIB_kernelHandle handle,
                                                                                      void *restrict pIn,
                                                                                      void *restrict pTrig,
                                                                                      void *restrict pOut,
                                                                                      void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedTrig_exec_ci<int16_t, int16_t>(DSPLIB_kernelHandle handle,
                                                                                     void *restrict pIn,
                                                                                     void *restrict pTrig,
                                                                                     void *restrict pOut,
                                                                                     void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedNchTrig_exec_ci<int16_t, int16_t>(DSPLIB_kernelHandle handle,
                                                                                        void *restrict pIn,
                                                                                        void *restrict pTrig,
                                                                                        void *restrict pOut,
                                                                                        void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_blockTrig_exec_ci<uint16_t, int16_t>(DSPLIB_kernelHandle handle,
                                                                                 void *restrict pIn,
                                                                                 void *restrict pTrig,
                                                                                 void *restrict pOut,
                                                                                 void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_blockNchTrig_exec_ci<uint16_t, int16_t>(DSPLIB_kernelHandle handle,
                                                                                    void *restrict pIn,
                                                                                    void *restrict pTrig,
                                                                                    void *restrict pOut,
                                                                                    void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_sampleTrig_exec_ci<uint16_t, int16_t>(DSPLIB_kernelHandle handle,
                                                                                  void *restrict pIn,
                                                                                  void *restrict pTrig,
                                                                                  void *restrict pOut,
                                                                                  void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_interleavedTrig_exec_ci<uint16_t, int16_t>(DSPLIB_kernelHandle handle,
                                                                                       void *restrict pIn,
                                                                                       void *restrict pTrig,
                                                                                       void *restrict pOut,
                                                                                       void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedTrig_exec_ci<uint16_t, int16_t>(DSPLIB_kernelHandle handle,
                                                                                      void *restrict pIn,
                                                                                      void *restrict pTrig,
                                                                                      void *restrict pOut,
                                                                                      void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedNchTrig_exec_ci<uint16_t, int16_t>(DSPLIB_kernelHandle handle,
                                                                                         void *restrict pIn,
                                                                                         void *restrict pTrig,
                                                                                         void *restrict pOut,
                                                                                         void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_blockTrig_exec_ci<int32_t, int32_t>(DSPLIB_kernelHandle handle,
                                                                                void *restrict pIn,
                                                                                void *restrict pTrig,
                                                                                void *restrict pOut,
                                                                                void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_blockNchTrig_exec_ci<int32_t, int32_t>(DSPLIB_kernelHandle handle,
                                                                                   void *restrict pIn,
                                                                                   void *restrict pTrig,
                                                                                   void *restrict pOut,
                                                                                   void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_blockTrig_exec_ci<uint32_t, int32_t>(DSPLIB_kernelHandle handle,
                                                                                 void *restrict pIn,
                                                                                 void *restrict pTrig,
                                                                                 void *restrict pOut,
                                                                                 void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_blockNchTrig_exec_ci<uint32_t, int32_t>(DSPLIB_kernelHandle handle,
                                                                                    void *restrict pIn,
                                                                                    void *restrict pTrig,
                                                                                    void *restrict pOut,
                                                                                    void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_blockTrig_exec_ci<int64_t, int64_t>(DSPLIB_kernelHandle handle,
                                                                                void *restrict pIn,
                                                                                void *restrict pTrig,
                                                                                void *restrict pOut,
                                                                                void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_blockNchTrig_exec_ci<int64_t, int64_t>(DSPLIB_kernelHandle handle,
                                                                                   void *restrict pIn,
                                                                                   void *restrict pTrig,
                                                                                   void *restrict pOut,
                                                                                   void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_blockTrig_exec_ci<uint64_t, int64_t>(DSPLIB_kernelHandle handle,
                                                                                 void *restrict pIn,
                                                                                 void *restrict pTrig,
                                                                                 void *restrict pOut,
                                                                                 void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_blockNchTrig_exec_ci<uint64_t, int64_t>(DSPLIB_kernelHandle handle,
                                                                                    void *restrict pIn,
                                                                                    void *restrict pTrig,
                                                                                    void *restrict pOut,
                                                                                    void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_blockTrig_exec_ci<float, int32_t>(DSPLIB_kernelHandle handle,
                                                                              void *restrict pIn,
                                                                              void *restrict pTrig,
                                                                              void *restrict pOut,
                                                                              void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_blockNchTrig_exec_ci<float, int32_t>(DSPLIB_kernelHandle handle,
                                                                                 void *restrict pIn,
                                                                                 void *restrict pTrig,
                                                                                 void *restrict pOut,
                                                                                 void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_blockTrig_exec_ci<double, int64_t>(DSPLIB_kernelHandle handle,
                                                                               void *restrict pIn,
                                                                               void *restrict pTrig,
                                                                               void *restrict pOut,
                                                                               void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_blockNchTrig_exec_ci<double, int64_t>(DSPLIB_kernelHandle handle,
                                                                                  void *restrict pIn,
                                                                                  void *restrict pTrig,
                                                                                  void *restrict pOut,
                                                                                  void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_sampleTrig_exec_ci<int32_t, int32_t>(DSPLIB_kernelHandle handle,
                                                                                 void *restrict pIn,
                                                                                 void *restrict pTrig,
                                                                                 void *restrict pOut,
                                                                                 void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_sampleTrig_exec_ci<uint32_t, int32_t>(DSPLIB_kernelHandle handle,
                                                                                  void *restrict pIn,
                                                                                  void *restrict pTrig,
                                                                                  void *restrict pOut,
                                                                                  void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_sampleTrig_exec_ci<int64_t, int64_t>(DSPLIB_kernelHandle handle,
                                                                                 void *restrict pIn,
                                                                                 void *restrict pTrig,
                                                                                 void *restrict pOut,
                                                                                 void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_sampleTrig_exec_ci<uint64_t, int64_t>(DSPLIB_kernelHandle handle,
                                                                                  void *restrict pIn,
                                                                                  void *restrict pTrig,
                                                                                  void *restrict pOut,
                                                                                  void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_sampleTrig_exec_ci<float, int32_t>(DSPLIB_kernelHandle handle,
                                                                               void *restrict pIn,
                                                                               void *restrict pTrig,
                                                                               void *restrict pOut,
                                                                               void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_sampleTrig_exec_ci<double, int64_t>(DSPLIB_kernelHandle handle,
                                                                                void *restrict pIn,
                                                                                void *restrict pTrig,
                                                                                void *restrict pOut,
                                                                                void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_interleavedTrig_exec_ci<int32_t, int32_t>(DSPLIB_kernelHandle handle,
                                                                                      void *restrict pIn,
                                                                                      void *restrict pTrig,
                                                                                      void *restrict pOut,
                                                                                      void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedTrig_exec_ci<int32_t, int32_t>(DSPLIB_kernelHandle handle,
                                                                                     void *restrict pIn,
                                                                                     void *restrict pTrig,
                                                                                     void *restrict pOut,
                                                                                     void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedNchTrig_exec_ci<int32_t, int32_t>(DSPLIB_kernelHandle handle,
                                                                                        void *restrict pIn,
                                                                                        void *restrict pTrig,
                                                                                        void *restrict pOut,
                                                                                        void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_interleavedTrig_exec_ci<uint32_t, int32_t>(DSPLIB_kernelHandle handle,
                                                                                       void *restrict pIn,
                                                                                       void *restrict pTrig,
                                                                                       void *restrict pOut,
                                                                                       void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedTrig_exec_ci<uint32_t, int32_t>(DSPLIB_kernelHandle handle,
                                                                                      void *restrict pIn,
                                                                                      void *restrict pTrig,
                                                                                      void *restrict pOut,
                                                                                      void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedNchTrig_exec_ci<uint32_t, int32_t>(DSPLIB_kernelHandle handle,
                                                                                         void *restrict pIn,
                                                                                         void *restrict pTrig,
                                                                                         void *restrict pOut,
                                                                                         void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_interleavedTrig_exec_ci<int64_t, int64_t>(DSPLIB_kernelHandle handle,
                                                                                      void *restrict pIn,
                                                                                      void *restrict pTrig,
                                                                                      void *restrict pOut,
                                                                                      void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedTrig_exec_ci<int64_t, int64_t>(DSPLIB_kernelHandle handle,
                                                                                     void *restrict pIn,
                                                                                     void *restrict pTrig,
                                                                                     void *restrict pOut,
                                                                                     void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_interleavedTrig_exec_ci<uint64_t, int64_t>(DSPLIB_kernelHandle handle,
                                                                                       void *restrict pIn,
                                                                                       void *restrict pTrig,
                                                                                       void *restrict pOut,
                                                                                       void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedTrig_exec_ci<uint64_t, int64_t>(DSPLIB_kernelHandle handle,
                                                                                      void *restrict pIn,
                                                                                      void *restrict pTrig,
                                                                                      void *restrict pOut,
                                                                                      void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_interleavedTrig_exec_ci<float, int32_t>(DSPLIB_kernelHandle handle,
                                                                                    void *restrict pIn,
                                                                                    void *restrict pTrig,
                                                                                    void *restrict pOut,
                                                                                    void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedTrig_exec_ci<float, int32_t>(DSPLIB_kernelHandle handle,
                                                                                   void *restrict pIn,
                                                                                   void *restrict pTrig,
                                                                                   void *restrict pOut,
                                                                                   void *restrict pScratch);
template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedNchTrig_exec_ci<float, int32_t>(DSPLIB_kernelHandle handle,
                                                                                      void *restrict pIn,
                                                                                      void *restrict pTrig,
                                                                                      void *restrict pOut,
                                                                                      void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_interleavedTrig_exec_ci<double, int64_t>(DSPLIB_kernelHandle handle,
                                                                                     void *restrict pIn,
                                                                                     void *restrict pTrig,
                                                                                     void *restrict pOut,
                                                                                     void *restrict pScratch);

template DSPLIB_STATUS DSPLIB_sampleAndHold_transposedTrig_exec_ci<double, int64_t>(DSPLIB_kernelHandle handle,
                                                                                    void *restrict pIn,
                                                                                    void *restrict pTrig,
                                                                                    void *restrict pOut,
                                                                                    void *restrict pScratch);
