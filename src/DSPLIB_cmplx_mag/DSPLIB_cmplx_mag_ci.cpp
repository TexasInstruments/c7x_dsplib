// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

/*******************************************************************************
 *
 * INCLUDES
 *
 ******************************************************************************/

#include "../common/c71/DSPLIB_inlines.h"
#include "DSPLIB_cmplx_mag_priv.h"
#include <float.h>
#include <limits>
#include <type_traits>

/*******************************************************************************
 *
 * DEFINES
 *
 ******************************************************************************/

typedef c7x::make_full_vector<float>::type    DSPLIB_cmag_fvec;
typedef c7x::make_full_vector<double>::type   DSPLIB_cmag_dvec;
typedef c7x::make_full_vector<cfloat>::type   DSPLIB_cmag_cfvec;
typedef c7x::make_full_vector<uint32_t>::type DSPLIB_cmag_uvec;
typedef c7x::make_full_vector<uint64_t>::type DSPLIB_cmag_ulvec;

/*******************************************************************************
 *
 * INITIALIZATION FUNCTIONS
 *
 ******************************************************************************/

template <typename dataType>
DSPLIB_STATUS DSPLIB_cmplx_mag_init_ci(DSPLIB_kernelHandle              handle,
                                       const DSPLIB_bufParams1D_t      *bufParamsIn,
                                       const DSPLIB_bufParams1D_t      *bufParamsOut,
                                       const DSPLIB_cmplx_mag_InitArgs *pKerInitArgs)
{
   DSPLIB_STATUS    status    = DSPLIB_SUCCESS;
   __SE_TEMPLATE_v1 se0Params = __gen_SE_TEMPLATE_v1();
   __SE_TEMPLATE_v1 se1Params = __gen_SE_TEMPLATE_v1();
   __SA_TEMPLATE_v1 sa0Params = __gen_SA_TEMPLATE_v1();

   DSPLIB_cmplx_mag_PrivArgs *pKerPrivArgs = (DSPLIB_cmplx_mag_PrivArgs *) handle;

   uint8_t *pBlock    = pKerPrivArgs->bufPblock;
   uint32_t blockSize = (uint32_t) pKerPrivArgs->blockSize;

   typedef typename DSPLIB_cmplx_mag_scalarType<dataType>::type outT;
   typedef typename c7x::make_full_vector<outT>::type           ovec;

   /*************************************************************************/
   /* Streaming engine 0 = real parts, streaming engine 1 = imaginary parts */
   /*************************************************************************/

   const uint32_t lanes   = (uint32_t) c7x::element_count_of<ovec>::value;
   const uint32_t numPass = (blockSize + lanes - 1U) / lanes;

   se0Params.ELETYPE       = c7x::se_eletype<ovec>::value;
   se0Params.VECLEN        = c7x::se_veclen<ovec>::value;
   se0Params.DIMFMT        = __SE_DIMFMT_2D;
   se0Params.ICNT0         = 2U * lanes;
   se0Params.ICNT1         = numPass;
   se0Params.DIM1          = (int32_t) (2U * lanes);
   se0Params.DECIM         = __SE_DECIM_2;
   se0Params.DECDIM1       = __SE_DECDIM_DIM1;
   se0Params.DECDIM1_WIDTH = 2U * blockSize;

   se1Params               = se0Params;
   se1Params.DECDIM1_WIDTH = 2U * blockSize - 1U;

   /*************************************************************************/
   /* Streaming address generator 0: output                                 */
   /*************************************************************************/

   sa0Params.ICNT0  = blockSize;
   sa0Params.DIM1   = blockSize;
   sa0Params.VECLEN = c7x::sa_veclen<ovec>::value;
   sa0Params.DIMFMT = __SA_DIMFMT_1D;

   /*************************************************************************/
   /* Save templates in the handle                                          */
   /*************************************************************************/

   *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET) = se0Params;
   *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE1_PARAM_OFFSET) = se1Params;
   *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA0_PARAM_OFFSET) = sa0Params;

   return status;
}

/*******************************************************************************
 *
 * TEMPLATE INSTANTIATIONS
 *
 ******************************************************************************/

template DSPLIB_STATUS DSPLIB_cmplx_mag_init_ci<cfloat>(DSPLIB_kernelHandle              handle,
                                                        const DSPLIB_bufParams1D_t      *bufParamsIn,
                                                        const DSPLIB_bufParams1D_t      *bufParamsOut,
                                                        const DSPLIB_cmplx_mag_InitArgs *pKerInitArgs);

template DSPLIB_STATUS DSPLIB_cmplx_mag_init_ci<cdouble>(DSPLIB_kernelHandle              handle,
                                                         const DSPLIB_bufParams1D_t      *bufParamsIn,
                                                         const DSPLIB_bufParams1D_t      *bufParamsOut,
                                                         const DSPLIB_cmplx_mag_InitArgs *pKerInitArgs);

/*******************************************************************************
 *
 * EXECUTION FUNCTIONS
 *
 ******************************************************************************/

template <>
DSPLIB_STATUS DSPLIB_cmplx_mag_exec_ci<cfloat>(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   typedef DSPLIB_cmag_fvec vec;
   typedef DSPLIB_cmag_uvec uvec;

   DSPLIB_cmplx_mag_PrivArgs *pKerPrivArgs = (DSPLIB_cmplx_mag_PrivArgs *) handle;
   uint8_t                   *pBlock       = pKerPrivArgs->bufPblock;

   float *restrict pInLocal  = (float *) pIn1;
   float *restrict pOutLocal = (float *) pOut;

   __SE_TEMPLATE_v1 se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);
   __SE_TEMPLATE_v1 se1Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE1_PARAM_OFFSET);
   __SA_TEMPLATE_v1 sa0Params = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA0_PARAM_OFFSET);
   const int32_t    blockSize = (int32_t) pKerPrivArgs->blockSize;
   const int32_t    lanes     = (int32_t) c7x::element_count_of<vec>::value;
   const int32_t    numPass   = (blockSize + lanes - 1) / lanes;

   DSPLIB_DEBUGPRINTFN(0, "blockSize: %d lanes: %d\n", blockSize, lanes);

   /* Input: re on SE0, im on SE1 (decimated linear streams). Output: predicated stores mask the last pass */
   __SE0_OPEN(pInLocal, se0Params);
   __SE1_OPEN(pInLocal + 1, se1Params);
   __SA0_OPEN(sa0Params);

   const vec  threeHalf = (vec) 1.5f;
   const uvec expOne    = (uvec) 0x00800000u;

   for (int32_t pass = 0; pass < numPass; pass++) {
      vec re = c7x::strm_eng<0, vec>::get_adv();
      vec im = c7x::strm_eng<1, vec>::get_adv();

      /* Square and add */
      vec q = (re * re) + (im * im);

      /* Reciprocal sqrt estimate p0, half of it by an exponent subtract, one Newton step */
      vec p0 = __recip_sqrt(q);
      vec ph = c7x::reinterpret<vec>(c7x::reinterpret<uvec>(p0) - expOne);
      vec y0 = q * p0;
      vec t  = y0 * ph;
      vec y1 = y0 * (threeHalf - t);

      /* q = 0 and q = +inf give NaN here, the result is then q itself (0 or +inf) */
      __vpred ok = __cmp_eq_pred(y1, y1);
      vec     y  = __select(ok, y1, q);

      __vpred pred = c7x::strm_agen<0, vec>::get_vpred();
      vec    *addr = c7x::strm_agen<0, vec>::get_adv(pOutLocal);
      __vstore_pred(pred, addr, y);
   }

   __SE0_CLOSE();
   __SE1_CLOSE();
   __SA0_CLOSE();

   return status;
}

template <>
DSPLIB_STATUS DSPLIB_cmplx_mag_exec_ci<cdouble>(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   typedef DSPLIB_cmag_dvec  vec;
   typedef DSPLIB_cmag_ulvec ulvec;

   DSPLIB_cmplx_mag_PrivArgs *pKerPrivArgs = (DSPLIB_cmplx_mag_PrivArgs *) handle;
   uint8_t                   *pBlock       = pKerPrivArgs->bufPblock;

   double *restrict pInLocal  = (double *) pIn1;
   double *restrict pOutLocal = (double *) pOut;

   __SE_TEMPLATE_v1 se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);
   __SE_TEMPLATE_v1 se1Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE1_PARAM_OFFSET);
   __SA_TEMPLATE_v1 sa0Params = *(__SA_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SA0_PARAM_OFFSET);
   const int32_t    blockSize = (int32_t) pKerPrivArgs->blockSize;
   const int32_t    lanes     = (int32_t) c7x::element_count_of<vec>::value;
   const int32_t    numPass   = (blockSize + lanes - 1) / lanes;

   DSPLIB_DEBUGPRINTFN(0, "blockSize: %d lanes: %d\n", blockSize, lanes);

   /* Input: re on SE0, im on SE1 (decimated linear streams). Output: predicated stores mask the last pass */
   __SE0_OPEN(pInLocal, se0Params);
   __SE1_OPEN(pInLocal + 1, se1Params);
   __SA0_OPEN(sa0Params);

   const vec   half  = (vec) 0.5;
   const ulvec shift = (ulvec) 0xFFFFFFFFFFFFFFFFULL;

   for (int32_t pass = 0; pass < numPass; pass++) {
      vec re = c7x::strm_eng<0, vec>::get_adv();
      vec im = c7x::strm_eng<1, vec>::get_adv();

      /* Square and add */
      vec q = (re * re) + (im * im);

      /* Reciprocal sqrt estimate x0, g = q*x0, h = x0/2 by an exponent change, then three coupled steps:
         r = 0.5 - g*h, g = g + g*r, h = h + h*r (the last step needs only g) */
      vec x0 = __recip_sqrt(q);
      vec g  = q * x0;
      vec h  = __scale(x0, shift);
      vec r  = half - (g * h);
      g      = g + (g * r);
      h      = h + (h * r);
      r      = half - (g * h);
      g      = g + (g * r);
      h      = h + (h * r);
      r      = half - (g * h);
      vec g3 = g + (g * r);

      /* q = 0 and q = +inf give NaN here, the result is then q itself (0 or +inf) */
      __vpred ok = __cmp_eq_pred(g3, g3);
      vec     y  = __select(ok, g3, q);

      __vpred pred = c7x::strm_agen<0, vec>::get_vpred();
      vec    *addr = c7x::strm_agen<0, vec>::get_adv(pOutLocal);
      __vstore_pred(pred, addr, y);
   }

   __SE0_CLOSE();
   __SE1_CLOSE();
   __SA0_CLOSE();

   return status;
}

/*******************************************************************************
 *
 * PERFORMANCE ESTIMATION
 *
 ******************************************************************************/

void DSPLIB_cmplx_mag_perfEst(DSPLIB_kernelHandle handle, uint64_t *archCycles, uint64_t *estCycles, uint32_t dataType)
{
   DSPLIB_cmplx_mag_PrivArgs *pKerPrivArgs = (DSPLIB_cmplx_mag_PrivArgs *) handle;
   const uint64_t             blockSize    = (uint64_t) pKerPrivArgs->blockSize;

   if (dataType == DSPLIB_CFLOAT64) {
      const uint64_t lanes   = (uint64_t) c7x::element_count_of<DSPLIB_cmag_dvec>::value;
      const uint64_t numVecs = (blockSize + lanes - 1U) / lanes;
      *archCycles            = DSPLIB_CMPLX_MAG_F64_PIPE_UP_CYCLES + (numVecs * DSPLIB_CMPLX_MAG_F64_CYCLES_PER_VECTOR);
      *estCycles             = *archCycles + DSPLIB_CMPLX_MAG_F64_CALL_OVERHEAD_CYCLES;
   }
   else {
      const uint64_t lanes   = (uint64_t) c7x::element_count_of<DSPLIB_cmag_fvec>::value;
      const uint64_t numVecs = (blockSize + lanes - 1U) / lanes;
      *archCycles            = DSPLIB_CMPLX_MAG_F32_PIPE_UP_CYCLES + (numVecs * DSPLIB_CMPLX_MAG_F32_CYCLES_PER_VECTOR);
      *estCycles             = *archCycles + DSPLIB_CMPLX_MAG_F32_CALL_OVERHEAD_CYCLES;
   }
}
