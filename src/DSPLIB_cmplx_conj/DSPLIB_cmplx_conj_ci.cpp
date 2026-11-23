// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

/*******************************************************************************
 *
 * INCLUDES
 *
 ******************************************************************************/

#include "../common/c71/DSPLIB_inlines.h"
#include "DSPLIB_cmplx_conj_priv.h"

/*******************************************************************************
 *
 * DEFINES
 *
 ******************************************************************************/

// Vector-length-agnostic real vector types
typedef c7x::make_full_vector<float>::type    DSPLIB_cconj_fvec;
typedef c7x::make_full_vector<double>::type   DSPLIB_cconj_dvec;
typedef c7x::make_full_vector<int16_t>::type  DSPLIB_cconj_svec;
typedef c7x::make_full_vector<int32_t>::type  DSPLIB_cconj_ivec;
typedef c7x::make_full_vector<uint32_t>::type DSPLIB_cconj_uvec;

// Vector-length-agnostic complex vector types (stream element type)
typedef c7x::make_full_vector<cfloat>::type  DSPLIB_cconj_cfvec;
typedef c7x::make_full_vector<cdouble>::type DSPLIB_cconj_cdvec;
typedef c7x::make_full_vector<cshort>::type  DSPLIB_cconj_csvec;
typedef c7x::make_full_vector<cint>::type    DSPLIB_cconj_civec;

// Sign bit mask of the imaginary elements (32-bit words), sized for the widest vector (64 bytes);
// narrower vectors use the first part, the pattern repeats.
// cfloat: the imaginary part is the odd word. cdouble: the imaginary part is the odd 64-bit element,
// so its sign bit is the high word of element 4k + 3.
alignas(64) static const uint32_t DSPLIB_cconj_signMaskF32[16] = {0u, 0x80000000u, 0u, 0x80000000u, 0u, 0x80000000u,
                                                                  0u, 0x80000000u, 0u, 0x80000000u, 0u, 0x80000000u,
                                                                  0u, 0x80000000u, 0u, 0x80000000u};
alignas(64) static const uint32_t DSPLIB_cconj_signMaskF64[16] = {0u, 0u, 0u, 0x80000000u, 0u, 0u, 0u, 0x80000000u,
                                                                  0u, 0u, 0u, 0x80000000u, 0u, 0u, 0u, 0x80000000u};

// Parity of the element index (0: real part, 1: imaginary part) for cshort and cint, widest vector
alignas(64) static const int16_t DSPLIB_cconj_oddS16[32] = {0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1,
                                                            0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1};
alignas(64) static const int32_t DSPLIB_cconj_oddS32[16] = {0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1};

/*******************************************************************************
 *
 * INITIALIZATION FUNCTIONS
 *
 ******************************************************************************/

// Generic initialization for cfloat, cdouble, cshort and cint
template <typename dataType>
DSPLIB_STATUS DSPLIB_cmplx_conj_init_ci(DSPLIB_kernelHandle               handle,
                                        const DSPLIB_bufParams1D_t       *bufParamsIn,
                                        const DSPLIB_bufParams1D_t       *bufParamsOut,
                                        const DSPLIB_cmplx_conj_InitArgs *pKerInitArgs)
{
   (void) bufParamsIn;
   (void) bufParamsOut;
   (void) pKerInitArgs;

   DSPLIB_STATUS    status    = DSPLIB_SUCCESS;
   __SE_TEMPLATE_v1 se0Params = __gen_SE_TEMPLATE_v1();
   __SA_TEMPLATE_v1 sa0Params = __gen_SA_TEMPLATE_v1();

   DSPLIB_cmplx_conj_PrivArgs *pKerPrivArgs = (DSPLIB_cmplx_conj_PrivArgs *) handle;

   uint8_t *pBlock    = pKerPrivArgs->bufPblock;
   uint32_t blockSize = (uint32_t) pKerPrivArgs->blockSize;

   // dataType is the native complex type (cfloat, cdouble, cshort, cint)
   typedef typename DSPLIB_cmplx_conj_scalarType<dataType>::type scalarType;
   typedef typename c7x::make_full_vector<dataType>::type        cvec;
   typedef typename c7x::make_full_vector<scalarType>::type      vec;

   DSPLIB_DEBUGPRINTFN(0, "cplxLane: %d\n", (int32_t) c7x::element_count_of<cvec>::value);

   // Streaming engine 0: native complex input, count in complex elements. The NOSWAP element type keeps
   // the memory order (re, im); the default se_eletype of a complex vector swaps re and im.
   se0Params.ICNT0   = blockSize;
   se0Params.ELETYPE = c7x::se_eletype_from_traits<sizeof(dataType), true, false>::value;
   se0Params.VECLEN  = c7x::se_veclen<cvec>::value;
   se0Params.DIMFMT  = __SE_DIMFMT_1D;

   // Streaming address generator: output (re, im scalars), the predicate masks a partial last pass
   sa0Params.ICNT0  = 2U * blockSize;
   sa0Params.VECLEN = c7x::sa_veclen<vec>::value;
   sa0Params.DIMFMT = __SA_DIMFMT_1D;

   *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET) = se0Params;
   *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA0_PARAM_OFFSET) = sa0Params;

   return status;
}

/*******************************************************************************
 *
 * TEMPLATE INSTANTIATIONS
 *
 ******************************************************************************/

// Explicit instantiation for the different data type versions
template DSPLIB_STATUS DSPLIB_cmplx_conj_init_ci<cfloat>(DSPLIB_kernelHandle               handle,
                                                         const DSPLIB_bufParams1D_t       *bufParamsIn,
                                                         const DSPLIB_bufParams1D_t       *bufParamsOut,
                                                         const DSPLIB_cmplx_conj_InitArgs *pKerInitArgs);
template DSPLIB_STATUS DSPLIB_cmplx_conj_init_ci<cdouble>(DSPLIB_kernelHandle               handle,
                                                          const DSPLIB_bufParams1D_t       *bufParamsIn,
                                                          const DSPLIB_bufParams1D_t       *bufParamsOut,
                                                          const DSPLIB_cmplx_conj_InitArgs *pKerInitArgs);
template DSPLIB_STATUS DSPLIB_cmplx_conj_init_ci<cshort>(DSPLIB_kernelHandle               handle,
                                                         const DSPLIB_bufParams1D_t       *bufParamsIn,
                                                         const DSPLIB_bufParams1D_t       *bufParamsOut,
                                                         const DSPLIB_cmplx_conj_InitArgs *pKerInitArgs);
template DSPLIB_STATUS DSPLIB_cmplx_conj_init_ci<cint>(DSPLIB_kernelHandle               handle,
                                                       const DSPLIB_bufParams1D_t       *bufParamsIn,
                                                       const DSPLIB_bufParams1D_t       *bufParamsOut,
                                                       const DSPLIB_cmplx_conj_InitArgs *pKerInitArgs);

/*******************************************************************************
 *
 * EXECUTION FUNCTIONS
 *
 ******************************************************************************/

// Execute for datatype cfloat: flip the sign bit of the imaginary elements (1 XOR per vector)
template <>
DSPLIB_STATUS DSPLIB_cmplx_conj_exec_ci<cfloat>(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut)
{
   DSPLIB_cmplx_conj_PrivArgs *pKerPrivArgs = (DSPLIB_cmplx_conj_PrivArgs *) handle;
   uint8_t                    *pBlock       = pKerPrivArgs->bufPblock;

   cfloat *restrict pInLocal  = (cfloat *) pIn1;
   float *restrict  pOutLocal = (float *) pOut;

   typedef DSPLIB_cconj_fvec vec;

   __SE_TEMPLATE_v1 se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);
   __SA_TEMPLATE_v1 sa0Params = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA0_PARAM_OFFSET);

   const uint32_t numElements = 2U * (uint32_t) pKerPrivArgs->blockSize;
   const uint32_t eleCount    = (uint32_t) c7x::element_count_of<vec>::value;
   const int32_t  numPass     = (int32_t) ((numElements + eleCount - 1U) / eleCount);

   DSPLIB_DEBUGPRINTFN(0, "numElements: %d eleCount: %d\n", numElements, eleCount);

   const DSPLIB_cconj_uvec mask = *(const DSPLIB_cconj_uvec *) DSPLIB_cconj_signMaskF32;

   // Input samples
   __SE0_OPEN(pInLocal, se0Params);

   // Output samples
   __SA0_OPEN(sa0Params);

#pragma MUST_ITERATE(1, , )
   for (int32_t pass = 0; pass < numPass; pass++) {
      vec     x    = c7x::reinterpret<vec>(c7x::strm_eng<0, DSPLIB_cconj_cfvec>::get_adv());
      vec     y    = c7x::reinterpret<vec>(c7x::reinterpret<DSPLIB_cconj_uvec>(x) ^ mask);
      __vpred pred = c7x::strm_agen<0, vec>::get_vpred();
      vec    *addr = c7x::strm_agen<0, vec>::get_adv(pOutLocal);
      __vstore_pred(pred, addr, y);
   }

   __SE0_CLOSE();
   __SA0_CLOSE();

   return DSPLIB_SUCCESS;
}

// Execute for datatype cdouble: flip the sign bit of the imaginary elements (1 XOR per vector)
template <>
DSPLIB_STATUS DSPLIB_cmplx_conj_exec_ci<cdouble>(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut)
{
   DSPLIB_cmplx_conj_PrivArgs *pKerPrivArgs = (DSPLIB_cmplx_conj_PrivArgs *) handle;
   uint8_t                    *pBlock       = pKerPrivArgs->bufPblock;

   cdouble *restrict pInLocal  = (cdouble *) pIn1;
   double *restrict  pOutLocal = (double *) pOut;

   typedef DSPLIB_cconj_dvec vec;

   __SE_TEMPLATE_v1 se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);
   __SA_TEMPLATE_v1 sa0Params = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA0_PARAM_OFFSET);

   const uint32_t numElements = 2U * (uint32_t) pKerPrivArgs->blockSize;
   const uint32_t eleCount    = (uint32_t) c7x::element_count_of<vec>::value;
   const int32_t  numPass     = (int32_t) ((numElements + eleCount - 1U) / eleCount);

   DSPLIB_DEBUGPRINTFN(0, "numElements: %d eleCount: %d\n", numElements, eleCount);

   const DSPLIB_cconj_uvec mask = *(const DSPLIB_cconj_uvec *) DSPLIB_cconj_signMaskF64;

   // Input samples
   __SE0_OPEN(pInLocal, se0Params);

   // Output samples
   __SA0_OPEN(sa0Params);

#pragma MUST_ITERATE(1, , )
   for (int32_t pass = 0; pass < numPass; pass++) {
      vec     x    = c7x::reinterpret<vec>(c7x::strm_eng<0, DSPLIB_cconj_cdvec>::get_adv());
      vec     y    = c7x::reinterpret<vec>(c7x::reinterpret<DSPLIB_cconj_uvec>(x) ^ mask);
      __vpred pred = c7x::strm_agen<0, vec>::get_vpred();
      vec    *addr = c7x::strm_agen<0, vec>::get_adv(pOutLocal);
      __vstore_pred(pred, addr, y);
   }

   __SE0_CLOSE();
   __SA0_CLOSE();

   return DSPLIB_SUCCESS;
}

// Execute for datatype cshort: saturating negate, the real elements are selected from the input
template <>
DSPLIB_STATUS DSPLIB_cmplx_conj_exec_ci<cshort>(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut)
{
   DSPLIB_cmplx_conj_PrivArgs *pKerPrivArgs = (DSPLIB_cmplx_conj_PrivArgs *) handle;
   uint8_t                    *pBlock       = pKerPrivArgs->bufPblock;

   cshort *restrict  pInLocal  = (cshort *) pIn1;
   int16_t *restrict pOutLocal = (int16_t *) pOut;

   typedef DSPLIB_cconj_svec vec;

   __SE_TEMPLATE_v1 se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);
   __SA_TEMPLATE_v1 sa0Params = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA0_PARAM_OFFSET);

   const uint32_t numElements = 2U * (uint32_t) pKerPrivArgs->blockSize;
   const uint32_t eleCount    = (uint32_t) c7x::element_count_of<vec>::value;
   const int32_t  numPass     = (int32_t) ((numElements + eleCount - 1U) / eleCount);

   DSPLIB_DEBUGPRINTFN(0, "numElements: %d eleCount: %d\n", numElements, eleCount);

   const vec     zero     = (vec) 0;
   const __vpred realPred = __cmp_eq_pred(*(const vec *) DSPLIB_cconj_oddS16, zero);

   // Input samples
   __SE0_OPEN(pInLocal, se0Params);

   // Output samples
   __SA0_OPEN(sa0Params);

#pragma MUST_ITERATE(1, , )
   for (int32_t pass = 0; pass < numPass; pass++) {
      vec     x    = c7x::reinterpret<vec>(c7x::strm_eng<0, DSPLIB_cconj_csvec>::get_adv());
      vec     y    = __select(realPred, x, __sub_sat(zero, x));
      __vpred pred = c7x::strm_agen<0, vec>::get_vpred();
      vec    *addr = c7x::strm_agen<0, vec>::get_adv(pOutLocal);
      __vstore_pred(pred, addr, y);
   }

   __SE0_CLOSE();
   __SA0_CLOSE();

   return DSPLIB_SUCCESS;
}

// Execute for datatype cint: saturating negate, the real elements are selected from the input
template <>
DSPLIB_STATUS DSPLIB_cmplx_conj_exec_ci<cint>(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut)
{
   DSPLIB_cmplx_conj_PrivArgs *pKerPrivArgs = (DSPLIB_cmplx_conj_PrivArgs *) handle;
   uint8_t                    *pBlock       = pKerPrivArgs->bufPblock;

   cint *restrict    pInLocal  = (cint *) pIn1;
   int32_t *restrict pOutLocal = (int32_t *) pOut;

   typedef DSPLIB_cconj_ivec vec;

   __SE_TEMPLATE_v1 se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);
   __SA_TEMPLATE_v1 sa0Params = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA0_PARAM_OFFSET);

   const uint32_t numElements = 2U * (uint32_t) pKerPrivArgs->blockSize;
   const uint32_t eleCount    = (uint32_t) c7x::element_count_of<vec>::value;
   const int32_t  numPass     = (int32_t) ((numElements + eleCount - 1U) / eleCount);

   DSPLIB_DEBUGPRINTFN(0, "numElements: %d eleCount: %d\n", numElements, eleCount);

   const vec     zero     = (vec) 0;
   const __vpred realPred = __cmp_eq_pred(*(const vec *) DSPLIB_cconj_oddS32, zero);

   // Input samples
   __SE0_OPEN(pInLocal, se0Params);

   // Output samples
   __SA0_OPEN(sa0Params);

#pragma MUST_ITERATE(1, , )
   for (int32_t pass = 0; pass < numPass; pass++) {
      vec     x    = c7x::reinterpret<vec>(c7x::strm_eng<0, DSPLIB_cconj_civec>::get_adv());
      vec     y    = __select(realPred, x, __sub_sat(zero, x));
      __vpred pred = c7x::strm_agen<0, vec>::get_vpred();
      vec    *addr = c7x::strm_agen<0, vec>::get_adv(pOutLocal);
      __vstore_pred(pred, addr, y);
   }

   __SE0_CLOSE();
   __SA0_CLOSE();

   return DSPLIB_SUCCESS;
}

/*******************************************************************************
 *
 * PERFORMANCE ESTIMATION
 *
 ******************************************************************************/

void DSPLIB_cmplx_conj_perfEst(DSPLIB_kernelHandle handle, uint64_t *archCycles, uint64_t *estCycles, uint32_t dataType)
{
   DSPLIB_cmplx_conj_PrivArgs *pKerPrivArgs = (DSPLIB_cmplx_conj_PrivArgs *) handle;
   const uint64_t              numElements  = 2U * (uint64_t) pKerPrivArgs->blockSize;
   uint64_t                    lanes        = (uint64_t) c7x::element_count_of<DSPLIB_cconj_fvec>::value;
   uint64_t                    overhead     = DSPLIB_CMPLX_CONJ_CALL_OVERHEAD_CYCLES;

   if (dataType == DSPLIB_CFLOAT64) {
      lanes = (uint64_t) c7x::element_count_of<DSPLIB_cconj_dvec>::value;
   }
   else if (dataType == DSPLIB_CINT16) {
      lanes    = (uint64_t) c7x::element_count_of<DSPLIB_cconj_svec>::value;
      overhead = overhead + DSPLIB_CMPLX_CONJ_INT_EXTRA_CYCLES;
   }
   else if (dataType == DSPLIB_CINT32) {
      lanes    = (uint64_t) c7x::element_count_of<DSPLIB_cconj_ivec>::value;
      overhead = overhead + DSPLIB_CMPLX_CONJ_INT_EXTRA_CYCLES;
   }
   else {
      /* Nothing to do here */
   }

   *archCycles = (numElements + lanes - 1U) / lanes;
   *estCycles  = *archCycles + overhead;
}
