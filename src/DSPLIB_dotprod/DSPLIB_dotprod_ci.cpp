// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "../common/c71/DSPLIB_inlines.h"
#include "DSPLIB_dotprod_priv.h"
#include <float.h>

#define SE_PARAM_BASE (0x0000)
#define SE_SE0_PARAM_OFFSET (SE_PARAM_BASE)

// Generic initialization
template <typename dataType>
DSPLIB_STATUS DSPLIB_dotprod_init_ci(DSPLIB_kernelHandle            handle,
                                     const DSPLIB_bufParams1D_t    *bufParamsIn,
                                     const DSPLIB_bufParams1D_t    *bufParamsOut,
                                     const DSPLIB_dotprod_InitArgs *pKerInitArgs)
{
   DSPLIB_STATUS    status = DSPLIB_SUCCESS;
   __SE_TEMPLATE_v1 se0Params;

   __SE_ELETYPE SE_ELETYPE;
   __SE_VECLEN  SE_VECLEN;

   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;

   uint8_t *pBlock    = pKerPrivArgs->bufPblock;
   int32_t  blockSize = pKerPrivArgs->blockSize;

   typedef typename c7x::make_full_vector<dataType>::type vec;

   SE_VECLEN  = c7x::se_veclen<vec>::value;
   SE_ELETYPE = c7x::se_eletype<vec>::value;

#if DSPLIB_DEBUGPRINT
   int32_t eleCount = c7x::element_count_of<vec>::value;
   printf("Enter eleCount %d\n", eleCount);
#endif

   /**********************************************************************/
   /* Prepare streaming engine 1 to fetch the input                      */
   /**********************************************************************/
   se0Params = __gen_SE_TEMPLATE_v1();

   se0Params.ICNT0   = blockSize;
   se0Params.ELETYPE = SE_ELETYPE;
   se0Params.VECLEN  = SE_VECLEN;
   se0Params.DIMFMT  = __SE_DIMFMT_1D;

   *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET) = se0Params;

   return status;
}

// int8_t initialization promote to int16_t
template <>
DSPLIB_STATUS DSPLIB_dotprod_init_ci<int8_t>(DSPLIB_kernelHandle            handle,
                                             const DSPLIB_bufParams1D_t    *bufParamsIn,
                                             const DSPLIB_bufParams1D_t    *bufParamsOut,
                                             const DSPLIB_dotprod_InitArgs *pKerInitArgs)
{
   DSPLIB_STATUS    status = DSPLIB_SUCCESS;
   __SE_TEMPLATE_v1 se0Params;

   __SE_ELETYPE SE_ELETYPE;
   __SE_VECLEN  SE_VECLEN;

   __SE_PROMOTE SE_PROMOTE;

   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;

   uint8_t *pBlock    = pKerPrivArgs->bufPblock;
   int32_t  blockSize = pKerPrivArgs->blockSize;

   SE_VECLEN  = c7x::se_veclen<c7x::short_vec>::value;
   SE_ELETYPE = c7x::se_eletype<c7x::char_vec>::value;
   SE_PROMOTE = __SE_PROMOTE_2X_SIGNEXT;
#if DSPLIB_DEBUGPRINT
   int32_t eleCount = c7x::element_count_of<char_vec>::value;
   printf("Enter eleCount %d\n", eleCount);
#endif

   /**********************************************************************/
   /* Prepare streaming engine 1 to fetch the input                      */
   /**********************************************************************/
   se0Params = __gen_SE_TEMPLATE_v1();

   se0Params.ICNT0   = blockSize;
   se0Params.ELETYPE = SE_ELETYPE;
   se0Params.VECLEN  = SE_VECLEN;
   se0Params.DIMFMT  = __SE_DIMFMT_1D;
   se0Params.PROMOTE = SE_PROMOTE;

   *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET) = se0Params;

   return status;
}

template DSPLIB_STATUS DSPLIB_dotprod_init_ci<int16_t>(DSPLIB_kernelHandle            handle,
                                                       const DSPLIB_bufParams1D_t    *bufParamsIn,
                                                       const DSPLIB_bufParams1D_t    *bufParamsOut,
                                                       const DSPLIB_dotprod_InitArgs *pKerInitArgs);

template DSPLIB_STATUS DSPLIB_dotprod_init_ci<uint16_t>(DSPLIB_kernelHandle            handle,
                                                        const DSPLIB_bufParams1D_t    *bufParamsIn,
                                                        const DSPLIB_bufParams1D_t    *bufParamsOut,
                                                        const DSPLIB_dotprod_InitArgs *pKerInitArgs);

template DSPLIB_STATUS DSPLIB_dotprod_init_ci<int32_t>(DSPLIB_kernelHandle            handle,
                                                       const DSPLIB_bufParams1D_t    *bufParamsIn,
                                                       const DSPLIB_bufParams1D_t    *bufParamsOut,
                                                       const DSPLIB_dotprod_InitArgs *pKerInitArgs);

template DSPLIB_STATUS DSPLIB_dotprod_init_ci<uint32_t>(DSPLIB_kernelHandle            handle,
                                                        const DSPLIB_bufParams1D_t    *bufParamsIn,
                                                        const DSPLIB_bufParams1D_t    *bufParamsOut,
                                                        const DSPLIB_dotprod_InitArgs *pKerInitArgs);

template DSPLIB_STATUS DSPLIB_dotprod_init_ci<int8_t>(DSPLIB_kernelHandle            handle,
                                                      const DSPLIB_bufParams1D_t    *bufParamsIn,
                                                      const DSPLIB_bufParams1D_t    *bufParamsOut,
                                                      const DSPLIB_dotprod_InitArgs *pKerInitArgs);

template DSPLIB_STATUS DSPLIB_dotprod_init_ci<uint8_t>(DSPLIB_kernelHandle            handle,
                                                       const DSPLIB_bufParams1D_t    *bufParamsIn,
                                                       const DSPLIB_bufParams1D_t    *bufParamsOut,
                                                       const DSPLIB_dotprod_InitArgs *pKerInitArgs);

template DSPLIB_STATUS DSPLIB_dotprod_init_ci<float>(DSPLIB_kernelHandle            handle,
                                                     const DSPLIB_bufParams1D_t    *bufParamsIn,
                                                     const DSPLIB_bufParams1D_t    *bufParamsOut,
                                                     const DSPLIB_dotprod_InitArgs *pKerInitArgs);

template DSPLIB_STATUS DSPLIB_dotprod_init_ci<double>(DSPLIB_kernelHandle            handle,
                                                      const DSPLIB_bufParams1D_t    *bufParamsIn,
                                                      const DSPLIB_bufParams1D_t    *bufParamsOut,
                                                      const DSPLIB_dotprod_InitArgs *pKerInitArgs);

// This function performs horizontal add of the output vector.
// It is used for float and double datat teyps.
// The __horizontal_add() intrinsic is used to perform horizontal add on all other datatypes.

#pragma FUNC_ALWAYS_INLINE
static inline float DSPLIB_horiAdd(c7x::float_vec vector)
{
   float sum = 0;

   vector.lo()      = vector.hi() + vector.lo();
   vector.lo().lo() = vector.lo().hi() + vector.lo().lo();
// #if __C7X_VEC_SIZE_BYTES__ == 64
#if defined(__C7100__) || defined(__C7120__)
   vector.lo().lo().lo() = vector.lo().lo().hi() + vector.lo().lo().lo();
#endif
   sum = (float) vector.s[0] + (float) vector.s[1];

   return sum;
}

#pragma FUNC_ALWAYS_INLINE
static inline double DSPLIB_horiAdd(c7x::double_vec vector)
{
   double sum = 0;

   vector.lo() = vector.hi() + vector.lo();

// #if __C7X_VEC_SIZE_BYTES__ == 64
#if defined(__C7100__) || defined(__C7120__)
   vector.lo().lo() = vector.lo().hi() + vector.lo().lo();
#endif

   sum = (double) vector.s[0] + (double) vector.s[1];

   return sum;
}

/**********************************************************************/
/*         Execute for datatypes float and double                     */
/**********************************************************************/

// This is the generic implementation of exec_ci. It is used for float and double.
// Other datatypes have their own explicet implementation.
template <typename dataType>
DSPLIB_STATUS
DSPLIB_dotprod_exec_ci(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pIn2, void *restrict pOut)
{
   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

   __SE_TEMPLATE_v1 se0Params;

   dataType *restrict pInLocal1 = (dataType *) pIn1;
   dataType *restrict pInLocal2 = (dataType *) pIn2;
   dataType *restrict pOutLocal = (dataType *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_ci\n");
#endif

   typedef typename c7x::make_full_vector<dataType>::type vec;
   int32_t                                                eleCount = c7x::element_count_of<vec>::value;

   //  typedef typename c7x::make_vector<dataType, 4>::type four_element_vec;

#if DSPLIB_DEBUGPRINT
   printf("Enter eleCount %d\n", eleCount);
#endif
   uint8_t *pBlock = pKerPrivArgs->bufPblock;

   se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);

   // Input samples
   __SE0_OPEN(pInLocal1, se0Params);
   __SE1_OPEN(pInLocal2, se0Params);

#if DSPLIB_DEBUGPRINT
   printf("DSPLIB_DEBUGPRINT blockSize %d\n", blockSize);
#endif

   vec out;
   vec out_ab;
   vec out_cd;
   vec out_ef;
   vec out_gh;
   out    = (vec) 0.0;
   out_ab = (vec) 0.0;
   out_cd = (vec) 0.0;
   out_ef = (vec) 0.0;
   out_gh = (vec) 0.0;

   dataType result;
   for (int32_t counter = 0; counter < blockSize; counter += eleCount * 4) {
      vec a = c7x::strm_eng<0, vec>::get_adv();
      vec b = c7x::strm_eng<1, vec>::get_adv();

      out_ab += a * b;

      vec c = c7x::strm_eng<0, vec>::get_adv();
      vec d = c7x::strm_eng<1, vec>::get_adv();

      out_cd += c * d;

      vec e = c7x::strm_eng<0, vec>::get_adv();
      vec f = c7x::strm_eng<1, vec>::get_adv();

      out_ef += e * f;

      vec g = c7x::strm_eng<0, vec>::get_adv();
      vec h = c7x::strm_eng<1, vec>::get_adv();

      out_gh += g * h;
   }

   out = out_ab + out_cd + out_ef + out_gh;

   result = DSPLIB_horiAdd(out);

   *pOutLocal = result;

   __SE0_CLOSE();
   __SE1_CLOSE();

   return DSPLIB_SUCCESS;
}

/**********************************************************************/
/*               Execute for datatype int8_t                          */
/**********************************************************************/
// The input datatype of int8_t is promoted to int16_t using the streaming engine.
// The dotprod is then implemented as int16_t.
// When completed, the output of int64_t is casted down to int32_t.
template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_ci<int8_t>(DSPLIB_kernelHandle handle,
                                             void *restrict pIn1,
                                             void *restrict pIn2,
                                             void *restrict pOut)
{
   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

   __SE_TEMPLATE_v1 se0Params;

   int16_t *restrict pInLocal1 = (int16_t *) pIn1;
   int16_t *restrict pInLocal2 = (int16_t *) pIn2;
   int32_t *restrict pOutLocal = (int32_t *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_ci\n");
#endif

   typedef typename c7x::make_full_vector<int16_t>::type vec;
   int32_t                                               eleCount = c7x::element_count_of<vec>::value;

#if DSPLIB_DEBUGPRINT
   printf("Enter eleCount %d\n", eleCount);
#endif
   uint8_t *pBlock = pKerPrivArgs->bufPblock;

   se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);

   // Input samples
   __SE0_OPEN(pInLocal1, se0Params);
   __SE1_OPEN(pInLocal2, se0Params);

#if DSPLIB_DEBUGPRINT
   printf("DSPLIB_DEBUGPRINT blockSize %d\n", blockSize);
#endif

   typedef typename c7x::make_full_vector<int64_t>::type vec_out;

   vec_out out;
   out            = (vec_out) 0;
   int32_t result = 0;
   for (int32_t counter = 0; counter < blockSize; counter += eleCount) {
      vec a = c7x::strm_eng<0, vec>::get_adv();
      vec b = c7x::strm_eng<1, vec>::get_adv();

      out += __vdotp4hd_vvv(a, b);
   }

   // use intrensic for horizontal add
   // cast the int64_t output of __horizontal_add to int32_t.
   result = (int32_t) __horizontal_add(out);

   *pOutLocal = result;

   __SE0_CLOSE();
   __SE1_CLOSE();

   return DSPLIB_SUCCESS;
}

/**********************************************************************/
/*               Execute for datatype uint8_t                         */
/**********************************************************************/

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_ci<uint8_t>(DSPLIB_kernelHandle handle,
                                              void *restrict pIn1,
                                              void *restrict pIn2,
                                              void *restrict pOut)
{
   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

   __SE_TEMPLATE_v1 se0Params;

   uint8_t *restrict pInLocal1  = (uint8_t *) pIn1;
   uint8_t *restrict pInLocal2  = (uint8_t *) pIn2;
   uint32_t *restrict pOutLocal = (uint32_t *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_ci\n");
#endif

   typedef typename c7x::make_full_vector<uint8_t>::type vec;
   int32_t                                               eleCount = c7x::element_count_of<vec>::value;

#if DSPLIB_DEBUGPRINT
   printf("Enter eleCount %d\n", eleCount);
#endif
   uint8_t *pBlock = pKerPrivArgs->bufPblock;

   se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);

   // Input samples
   __SE0_OPEN(pInLocal1, se0Params);
   __SE1_OPEN(pInLocal2, se0Params);

#if DSPLIB_DEBUGPRINT
   printf("DSPLIB_DEBUGPRINT blockSize %d\n", blockSize);
#endif

   typedef typename c7x::make_full_vector<uint32_t>::type vec_out;

   vec_out out;
   out             = (vec_out) 0;
   uint32_t result = 0;

   for (int32_t counter = 0; counter < blockSize; counter += eleCount) {
      vec a = c7x::strm_eng<0, vec>::get_adv();
      vec b = c7x::strm_eng<1, vec>::get_adv();

      out += __vdotp4ubw_vvv(a, b);
   }
   // use intrensic for horizontal add
   // cast the uint64_t output of __horizontal_add to uint32_t.

   result = (uint32_t) __horizontal_add(out);

   *pOutLocal = result;

   __SE0_CLOSE();
   __SE1_CLOSE();

   return DSPLIB_SUCCESS;
}

/**********************************************************************/
/*               Execute for datatype int16_t                         */
/**********************************************************************/

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_ci<int16_t>(DSPLIB_kernelHandle handle,
                                              void *restrict pIn1,
                                              void *restrict pIn2,
                                              void *restrict pOut)
{
   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

   __SE_TEMPLATE_v1 se0Params;

   int16_t *restrict pInLocal1 = (int16_t *) pIn1;
   int16_t *restrict pInLocal2 = (int16_t *) pIn2;
   int64_t *restrict pOutLocal = (int64_t *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_ci\n");
#endif

   typedef typename c7x::make_full_vector<int16_t>::type vec; // short16
   int32_t                                               eleCount = c7x::element_count_of<vec>::value;

#if DSPLIB_DEBUGPRINT
   printf("Enter eleCount %d\n", eleCount);
#endif
   uint8_t *pBlock = pKerPrivArgs->bufPblock;

   se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);

   // Input samples
   __SE0_OPEN(pInLocal1, se0Params);
   __SE1_OPEN(pInLocal2, se0Params);

#if DSPLIB_DEBUGPRINT
   printf("DSPLIB_DEBUGPRINT blockSize %d\n", blockSize);
#endif

   typedef typename c7x::make_full_vector<int64_t>::type vec_out;

   vec_out out;
   out            = (vec_out) 0;
   int64_t result = 0;
   for (int32_t counter = 0; counter < blockSize; counter += eleCount) {
      vec a = c7x::strm_eng<0, vec>::get_adv();
      vec b = c7x::strm_eng<1, vec>::get_adv();

      out += __vdotp4hd_vvv(a, b);
   }

   // use intrensic for horizontal add
   result = __horizontal_add(out);

   *pOutLocal = result;

   __SE0_CLOSE();
   __SE1_CLOSE();

   return DSPLIB_SUCCESS;
}

/**********************************************************************/
/*               Execute for datatype uint16_t                        */
/**********************************************************************/

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_ci<uint16_t>(DSPLIB_kernelHandle handle,
                                               void *restrict pIn1,
                                               void *restrict pIn2,
                                               void *restrict pOut)
{
   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

   __SE_TEMPLATE_v1 se0Params;

   uint16_t *restrict pInLocal1 = (uint16_t *) pIn1;
   uint16_t *restrict pInLocal2 = (uint16_t *) pIn2;
   uint64_t *restrict pOutLocal = (uint64_t *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_ci\n");
#endif

   typedef typename c7x::make_full_vector<uint16_t>::type vec;
   int32_t                                                eleCount = c7x::element_count_of<vec>::value;

#if DSPLIB_DEBUGPRINT
   printf("Enter eleCount %d\n", eleCount);
#endif
   uint8_t *pBlock = pKerPrivArgs->bufPblock;

   se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);

   // Input samples
   __SE0_OPEN(pInLocal1, se0Params);
   __SE1_OPEN(pInLocal2, se0Params);

#if DSPLIB_DEBUGPRINT
   printf("DSPLIB_DEBUGPRINT blockSize %d\n", blockSize);
#endif

   typedef typename c7x::make_full_vector<uint64_t>::type vec_out;

   vec_out out;
   out             = (vec_out) 0;
   uint64_t result = 0;
   for (int32_t counter = 0; counter < blockSize; counter += eleCount) {
      vec a = c7x::strm_eng<0, vec>::get_adv();
      vec b = c7x::strm_eng<1, vec>::get_adv();

      out += __vdotp4uhd_vvv(a, b);
   }

   // use intrensic for horizontal add
   result = __horizontal_add(out);

   *pOutLocal = result;

   __SE0_CLOSE();
   __SE1_CLOSE();

   return DSPLIB_SUCCESS;
}

/**********************************************************************/
/*               Execute for datatype int32_t                         */
/**********************************************************************/

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_ci<int32_t>(DSPLIB_kernelHandle handle,
                                              void *restrict pIn1,
                                              void *restrict pIn2,
                                              void *restrict pOut)
{
   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

   __SE_TEMPLATE_v1 se0Params;

   int32_t *restrict pInLocal1 = (int32_t *) pIn1;
   int32_t *restrict pInLocal2 = (int32_t *) pIn2;
   int64_t *restrict pOutLocal = (int64_t *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_ci\n");
#endif

   typedef typename c7x::make_full_vector<int32_t>::type vec; // short16
   int32_t                                               eleCount = c7x::element_count_of<vec>::value;

#if DSPLIB_DEBUGPRINT
   printf("Enter eleCount %d\n", eleCount);
#endif
   uint8_t *pBlock = pKerPrivArgs->bufPblock;

   se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);

   // Input samples
   __SE0_OPEN(pInLocal1, se0Params);
   __SE1_OPEN(pInLocal2, se0Params);

#if DSPLIB_DEBUGPRINT
   printf("DSPLIB_DEBUGPRINT blockSize %d\n", blockSize);
#endif

   typedef typename c7x::make_full_vector<int64_t>::type vec_out;

   vec_out out;
   vec_out out0;
   vec_out out1;
   out            = (vec_out) 0;
   int64_t result = 0;
   for (int32_t counter = 0; counter < blockSize; counter += eleCount) {
      vec a = c7x::strm_eng<0, vec>::get_adv();
      vec b = c7x::strm_eng<1, vec>::get_adv();

      __vmpywd_vvw(a, b, out0, out1);
      out += (out0 + out1);
   }

   // use intrensic for horizontal add
   result = __horizontal_add(out);

   *pOutLocal = result;

   __SE0_CLOSE();
   __SE1_CLOSE();

   return DSPLIB_SUCCESS;
}

/**********************************************************************/
/*               Execute for datatype uint32_t                        */
/**********************************************************************/

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_ci<uint32_t>(DSPLIB_kernelHandle handle,
                                               void *restrict pIn1,
                                               void *restrict pIn2,
                                               void *restrict pOut)
{
   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

   __SE_TEMPLATE_v1 se0Params;

   uint32_t *restrict pInLocal1 = (uint32_t *) pIn1;
   uint32_t *restrict pInLocal2 = (uint32_t *) pIn2;
   uint64_t *restrict pOutLocal = (uint64_t *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_ci\n");
#endif

   typedef typename c7x::make_full_vector<uint32_t>::type vec; // short16
   int32_t                                                eleCount = c7x::element_count_of<vec>::value;

#if DSPLIB_DEBUGPRINT
   printf("Enter eleCount %d\n", eleCount);
#endif
   uint8_t *pBlock = pKerPrivArgs->bufPblock;

   se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);

   // Input samples
   __SE0_OPEN(pInLocal1, se0Params);
   __SE1_OPEN(pInLocal2, se0Params);

#if DSPLIB_DEBUGPRINT
   printf("DSPLIB_DEBUGPRINT blockSize %d\n", blockSize);
#endif

   typedef typename c7x::make_full_vector<uint64_t>::type vec_out;

   vec_out out;
   vec_out out0;
   vec_out out1;
   out             = (vec_out) 0;
   uint64_t result = 0;
   for (int32_t counter = 0; counter < blockSize; counter += eleCount) {
      vec a = c7x::strm_eng<0, vec>::get_adv();
      vec b = c7x::strm_eng<1, vec>::get_adv();

      // out += __vdotp2xwd_vvv(a, b); This did not provide the correct result

      __vmpyuwd_vvw(a, b, out0, out1);
      out += (out0 + out1);
   }

   // use intrensic for horizontal add
   result = __horizontal_add(out);

   *pOutLocal = result;

   __SE0_CLOSE();
   __SE1_CLOSE();

   return DSPLIB_SUCCESS;
}

template DSPLIB_STATUS DSPLIB_dotprod_exec_ci<float>(DSPLIB_kernelHandle handle,
                                                     void *restrict pIn1,
                                                     void *restrict pIn2,
                                                     void *restrict pOut);

template DSPLIB_STATUS DSPLIB_dotprod_exec_ci<double>(DSPLIB_kernelHandle handle,
                                                      void *restrict pIn1,
                                                      void *restrict pIn2,
                                                      void *restrict pOut);

template DSPLIB_STATUS DSPLIB_dotprod_exec_ci<int8_t>(DSPLIB_kernelHandle handle,
                                                      void *restrict pIn1,
                                                      void *restrict pIn2,
                                                      void *restrict pOut);

template DSPLIB_STATUS DSPLIB_dotprod_exec_ci<uint8_t>(DSPLIB_kernelHandle handle,
                                                       void *restrict pIn1,
                                                       void *restrict pIn2,
                                                       void *restrict pOut);

template DSPLIB_STATUS DSPLIB_dotprod_exec_ci<int16_t>(DSPLIB_kernelHandle handle,
                                                       void *restrict pIn1,
                                                       void *restrict pIn2,
                                                       void *restrict pOut);

template DSPLIB_STATUS DSPLIB_dotprod_exec_ci<uint16_t>(DSPLIB_kernelHandle handle,
                                                        void *restrict pIn1,
                                                        void *restrict pIn2,
                                                        void *restrict pOut);

template DSPLIB_STATUS DSPLIB_dotprod_exec_ci<int32_t>(DSPLIB_kernelHandle handle,
                                                       void *restrict pIn1,
                                                       void *restrict pIn2,
                                                       void *restrict pOut);

template DSPLIB_STATUS DSPLIB_dotprod_exec_ci<uint32_t>(DSPLIB_kernelHandle handle,
                                                        void *restrict pIn1,
                                                        void *restrict pIn2,
                                                        void *restrict pOut);

/**********************************************************************/
/*      Complex datatypes (cfloat, cint, cshort)                      */
/**********************************************************************/

// Complex initialization (cfloat / cint / cshort)
template <typename dataType>
DSPLIB_STATUS DSPLIB_dotprod_init_ci_cplx(DSPLIB_kernelHandle            handle,
                                          const DSPLIB_bufParams1D_t    *bufParamsIn,
                                          const DSPLIB_bufParams1D_t    *bufParamsOut,
                                          const DSPLIB_dotprod_InitArgs *pKerInitArgs)
{
   DSPLIB_STATUS    status = DSPLIB_SUCCESS;
   __SE_TEMPLATE_v1 se0Params;

   __SE_ELETYPE SE_ELETYPE;
   __SE_VECLEN  SE_VECLEN;

   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;

   uint8_t *pBlock    = pKerPrivArgs->bufPblock;
   int32_t  blockSize = pKerPrivArgs->blockSize;

   // cshort uses 16-bit complex SE elements; cfloat/cint use 32-bit complex per component.
   const bool                       isCshort = std::is_same<dataType, cshort>::value;
   typedef typename c7x::cfloat_vec vec;

   SE_VECLEN  = isCshort ? c7x::se_veclen<c7x::cshort_vec>::value : c7x::se_veclen<vec>::value;
   SE_ELETYPE = isCshort ? __SE_ELETYPE_16BIT_CMPLX_SWAP : __SE_ELETYPE_32BIT_CMPLX_SWAP;

#if DSPLIB_DEBUGPRINT
   int32_t eleCount = c7x::element_count_of<vec>::value;
   printf("Enter eleCount %d\n", eleCount);
#endif

   /**********************************************************************/
   /* Prepare streaming engine 1 to fetch the input                      */
   /**********************************************************************/
   se0Params = __gen_SE_TEMPLATE_v1();

   se0Params.ICNT0   = blockSize;
   se0Params.ELETYPE = SE_ELETYPE;
   se0Params.VECLEN  = SE_VECLEN;
   se0Params.DIMFMT  = __SE_DIMFMT_1D;

   *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET) = se0Params;

   return status;
}

template DSPLIB_STATUS DSPLIB_dotprod_init_ci_cplx<cfloat>(DSPLIB_kernelHandle            handle,
                                                           const DSPLIB_bufParams1D_t    *bufParamsIn,
                                                           const DSPLIB_bufParams1D_t    *bufParamsOut,
                                                           const DSPLIB_dotprod_InitArgs *pKerInitArgs);

template DSPLIB_STATUS DSPLIB_dotprod_init_ci_cplx<cshort>(DSPLIB_kernelHandle            handle,
                                                           const DSPLIB_bufParams1D_t    *bufParamsIn,
                                                           const DSPLIB_bufParams1D_t    *bufParamsOut,
                                                           const DSPLIB_dotprod_InitArgs *pKerInitArgs);

template DSPLIB_STATUS DSPLIB_dotprod_init_ci_cplx<cint>(DSPLIB_kernelHandle            handle,
                                                         const DSPLIB_bufParams1D_t    *bufParamsIn,
                                                         const DSPLIB_bufParams1D_t    *bufParamsOut,
                                                         const DSPLIB_dotprod_InitArgs *pKerInitArgs);

// This function performs horizontal add of the output vector.
// It is used for float and double data types.
// The __horizontal_add() intrinsic is used to perform horizontal add on all other datatypes.

#pragma FUNC_ALWAYS_INLINE
static inline cfloat DSPLIB_horiAdd(c7x::cfloat_vec vector)
{
   cfloat sum;
   sum.r() = 0.0f;
   sum.i() = 0.0f;

   vector.lo() = vector.hi() + vector.lo();
// #if __C7X_VEC_SIZE_BYTES__ == 64
#if defined(__C7100__) || defined(__C7120__)
   vector.lo().lo() = vector.lo().hi() + vector.lo().lo();
#endif
   sum = (cfloat) vector.s[0] + (cfloat) vector.s[1];

   return sum;
}

// Horizontal add (saturating) of a cshort vector down to one cshort.
// Folds the vector in half repeatedly until a single complex element remains.
#pragma FUNC_ALWAYS_INLINE
static inline cshort DSPLIB_horiAddSat(c7x::make_full_vector<cshort>::type v)
{
   typedef c7x::make_full_vector<cshort>::type vec;
   const int32_t                               n = c7x::element_count_of<vec>::value;
   cshort                                      tmp[n] __attribute__((aligned(64)));
   *(vec *) tmp = v;
   int32_t re = 0, im = 0;
   for (int32_t i = 0; i < n; i++) {
      re += tmp[i].r();
      im += tmp[i].i();
   }
   re = (re > INT16_MAX) ? INT16_MAX : ((re < INT16_MIN) ? INT16_MIN : re);
   im = (im > INT16_MAX) ? INT16_MAX : ((im < INT16_MIN) ? INT16_MIN : im);
   cshort out;
   out.r() = (int16_t) re;
   out.i() = (int16_t) im;
   return out;
}

// Compile-time dispatch helper: selects the correct complex multiply intrinsic
// based on the conjugateA template parameter and the vector element type.
// Uses a helper struct instead of if constexpr to stay compatible with C++11.
//   cfloat vectors: __complex_multiply / __complex_conjugate_multiply
//   cint  vectors: __cmpy_fx (VCMPYR1WW) / __cmpy_conj_fx (VCCMPYR1WW)
template <bool conjugateA, typename vecType> struct DSPLIB_cmul {
   static inline vecType apply(vecType a, vecType b) { return __complex_multiply(a, b); }
};

template <typename vecType> struct DSPLIB_cmul<true, vecType> {
   static inline vecType apply(vecType a, vecType b) { return __complex_conjugate_multiply(a, b); }
};

// cint specializations
template <> struct DSPLIB_cmul<false, c7x::cint_vec> {
   static inline c7x::cint_vec apply(c7x::cint_vec a, c7x::cint_vec b) { return __cmpy_fx(a, b); }
};

template <> struct DSPLIB_cmul<true, c7x::cint_vec> {
   static inline c7x::cint_vec apply(c7x::cint_vec a, c7x::cint_vec b)
   {
      return __cmpy_conj_fx(b, a);
   } // __cmpy_conj_fx(x, y) = x * conj(y), so (b, a) = conj(a) * b
};

// cshort specializations (VCMPYR1HH / VCCMPYR1HH, Q15 rounded products)
template <> struct DSPLIB_cmul<false, c7x::cshort_vec> {
   static inline c7x::cshort_vec apply(c7x::cshort_vec a, c7x::cshort_vec b) { return __cmpy_fx(a, b); }
};

template <> struct DSPLIB_cmul<true, c7x::cshort_vec> {
   static inline c7x::cshort_vec apply(c7x::cshort_vec a, c7x::cshort_vec b) { return __cmpy_conj_fx(b, a); }
};

// Short-length (len <= 12) cfloat path: up to three predicated 4-sample loads, no streaming engine.
// Idea contributed by a downstream user (AudioMark port).
template <bool conjugateA>
static void DSPLIB_dotprod_short_ci(const cfloat *pA, const cfloat *pB, cfloat *pOut, uint32_t n)
{
   const cfloat4 *a  = (const cfloat4 *) pA;
   const cfloat4 *b  = (const cfloat4 *) pB;
   uint32_t       c0 = (n > 4) ? 4 : n;      // samples in block 0
   uint32_t       c1 = (n > 8) ? 4 : n - c0; // samples in block 1
   __bool4        m0 = __mask_bool4(c0);
   __bool4        m1 = __mask_bool4(c1);

   cfloat4 s4 = DSPLIB_cmul<conjugateA, cfloat4>::apply(__vload_pred(m0, a), __vload_pred(m0, b)) +
                DSPLIB_cmul<conjugateA, cfloat4>::apply(__vload_pred(m1, a + 1), __vload_pred(m1, b + 1));
   if (n > 8) {
      __bool4 m2 = __mask_bool4(n - 8); // samples in block 2
      s4 += DSPLIB_cmul<conjugateA, cfloat4>::apply(__vload_pred(m2, a + 2), __vload_pred(m2, b + 2));
   }
   cfloat2 s2 = s4.lo() + s4.hi();
   cfloat  s  = s2.lo() + s2.hi();
   *pOut      = s;
}

// This is the generic implementation of exec_ci. It is used for cfloat.
// Other datatypes have their own explicit implementation.
// conjugateA: when true, computes a^H * b (Hermitian inner product);
//             when false, computes a * b (bilinear dot product).
template <bool conjugateA>
static DSPLIB_STATUS DSPLIB_dotprod_exec_ci_cfloat_long(DSPLIB_kernelHandle handle,
                                                        void *restrict pIn1,
                                                        void *restrict pIn2,
                                                        void *restrict pOut)
{
   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

   __SE_TEMPLATE_v1 se0Params;

   typedef typename c7x::cfloat_vec vec;

   cfloat *restrict pInLocal1 = (cfloat *) pIn1;
   cfloat *restrict pInLocal2 = (cfloat *) pIn2;
   cfloat *restrict pOutLocal = (cfloat *) pOut;

   int32_t  eleCount = c7x::element_count_of<vec>::value;
   uint8_t *pBlock   = pKerPrivArgs->bufPblock;

   se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);

   __SE0_OPEN(pInLocal1, se0Params);
   __SE1_OPEN(pInLocal2, se0Params);

   cfloat zeroC;
   zeroC.r() = 0.0f;
   zeroC.i() = 0.0f;

   vec outA = __duplicate(zeroC);
   vec outB = __duplicate(zeroC);
   vec outC = __duplicate(zeroC);
   vec outD = __duplicate(zeroC);

   for (int32_t counter = 0; counter < blockSize; counter += 4 * eleCount) {
      vec a = c7x::strm_eng<0, vec>::get_adv();
      vec b = c7x::strm_eng<1, vec>::get_adv();
      outA += DSPLIB_cmul<conjugateA, vec>::apply(a, b);

      vec c = c7x::strm_eng<0, vec>::get_adv();
      vec d = c7x::strm_eng<1, vec>::get_adv();
      outB += DSPLIB_cmul<conjugateA, vec>::apply(c, d);

      vec e = c7x::strm_eng<0, vec>::get_adv();
      vec f = c7x::strm_eng<1, vec>::get_adv();
      outC += DSPLIB_cmul<conjugateA, vec>::apply(e, f);

      vec g = c7x::strm_eng<0, vec>::get_adv();
      vec h = c7x::strm_eng<1, vec>::get_adv();
      outD += DSPLIB_cmul<conjugateA, vec>::apply(g, h);

#if DSPLIB_DEBUGPRINT
      printf("a, b, a complex, b complex, a accum, b accum\n");
      a.print();
      b.print();
      outA.print();
      outB.print();
      outC.print();
      outD.print();
#endif
   }

   vec    result = (outA + outB) + (outC + outD);
   cfloat out    = DSPLIB_horiAdd(result);
   *pOutLocal    = out;

   __SE0_CLOSE();
   __SE1_CLOSE();

   return DSPLIB_SUCCESS;
}

// Dispatcher for the generic (cfloat) path: short inputs use the predicated-load
// path, everything else uses the streaming-engine loop. Single point of return.
template <typename dataType, bool conjugateA>
DSPLIB_STATUS
DSPLIB_dotprod_exec_ci_cplx(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pIn2, void *restrict pOut)
{
   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   DSPLIB_STATUS            status       = DSPLIB_SUCCESS;

   if (pKerPrivArgs->blockSize <= 12) {
      DSPLIB_dotprod_short_ci<conjugateA>((const cfloat *) pIn1, (const cfloat *) pIn2, (cfloat *) pOut,
                                          (uint32_t) pKerPrivArgs->blockSize);
   }
   else {
      status = DSPLIB_dotprod_exec_ci_cfloat_long<conjugateA>(handle, pIn1, pIn2, pOut);
   }

   return status;
}

void DSPLIB_dotprod_perfEst(DSPLIB_kernelHandle handle, uint64_t *archCycles, uint64_t *estCycles)
{
   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   uint64_t                 totalCycles  = 0;

   typedef typename c7x::make_full_vector<cfloat>::type vec;

   int32_t eleCount = c7x::element_count_of<vec>::value;
   // each loop iteration processes 4*eleCount elements (outA/outB/outC/outD)
   uint64_t trip_cnt = DSPLIB_ceilingDiv(pKerPrivArgs->blockSize, 4 * eleCount);

   uint64_t setupCycles = 22 + 2;
   totalCycles += setupCycles;

   // main loop: prolog + epilog overhead (10) + kernel at ii=4 per trip
   totalCycles += 10 + trip_cnt * 4;

   // post main loop ops: horizontal reduction, SE0/SE1 close, store
   totalCycles += 63;
#if defined(__C7100__) || defined(__C7120__)
   // extra wide vector op
   totalCycles += 2;
#endif

   // single-trip case takes the non-pipelined redundant loop path (5 cycles cheaper)
   if (trip_cnt == 1) {
      totalCycles -= 5;
   }

   // dispatcher overhead (length check + call into the long-path helper)
   totalCycles += 21;

   // short-length path (len <= 12): predicated loads, no streaming engine
   if (pKerPrivArgs->blockSize <= 12) {
      totalCycles = 82;
   }

   *archCycles = totalCycles;
   *estCycles  = totalCycles;
}

// Helper: cint implementation. Called by the two explicit full specializations below.
// C++ does not allow partial specialization of function templates, so we use a
// named helper + two explicit full specializations instead.
template <bool conjugateA>
static DSPLIB_STATUS
DSPLIB_dotprod_exec_ci_cint(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pIn2, void *restrict pOut)
{
   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

   __SE_TEMPLATE_v1 se0Params;

   typedef c7x::cint_vec vec;

   cint *restrict pInLocal1 = (cint *) pIn1;
   cint *restrict pInLocal2 = (cint *) pIn2;
   cint *restrict pOutLocal = (cint *) pOut;

   int32_t  eleCount = c7x::element_count_of<vec>::value;
   uint8_t *pBlock   = pKerPrivArgs->bufPblock;

   se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);

   __SE0_OPEN(pInLocal1, se0Params);
   __SE1_OPEN(pInLocal2, se0Params);

   // __cmpy_fx / __cmpy_conj_fx (VCMPYR1WW / VCCMPYR1WW) produce Q31 cint results,
   // so accumulate in cint vectors. The hardware rounds each multiply to Q31 before
   // accumulation, which matches the cn reference (see DSPLIB_dotprod_cn.cpp).
   vec zeroVec = c7x::reinterpret<vec>(c7x::int_vec(0));
   vec outA    = zeroVec;
   vec outB    = zeroVec;
   vec outC    = zeroVec;
   vec outD    = zeroVec;

   for (int32_t counter = 0; counter < blockSize; counter += 4 * eleCount) {
      vec a = c7x::strm_eng<0, vec>::get_adv();
      vec b = c7x::strm_eng<1, vec>::get_adv();
      outA  = __add_sat(outA, DSPLIB_cmul<conjugateA, vec>::apply(a, b));

      vec c = c7x::strm_eng<0, vec>::get_adv();
      vec d = c7x::strm_eng<1, vec>::get_adv();
      outB  = __add_sat(outB, DSPLIB_cmul<conjugateA, vec>::apply(c, d));

      vec e = c7x::strm_eng<0, vec>::get_adv();
      vec f = c7x::strm_eng<1, vec>::get_adv();
      outC  = __add_sat(outC, DSPLIB_cmul<conjugateA, vec>::apply(e, f));

      vec g = c7x::strm_eng<0, vec>::get_adv();
      vec h = c7x::strm_eng<1, vec>::get_adv();
      outD  = __add_sat(outD, DSPLIB_cmul<conjugateA, vec>::apply(g, h));
   }

   vec result = __add_sat(__add_sat(outA, outB), __add_sat(outC, outD));

   // Horizontal reduce into a scalar cint
   clong summed    = __horizontal_add_skip1(result);
   clong saturated = c7x::reinterpret<clong>(__long_to_int_sat(c7x::reinterpret<__long2>(summed)));
   cint  out;
   out.r()    = (int32_t) saturated.r();
   out.i()    = (int32_t) saturated.i();
   *pOutLocal = out;

   __SE0_CLOSE();
   __SE1_CLOSE();

   return DSPLIB_SUCCESS;
}

// Helper: cshort implementation (Q15). Same structure as the cint helper; products
// are rounded to Q15 by the hardware and accumulated with saturating 16-bit adds.
template <bool conjugateA>
static DSPLIB_STATUS
DSPLIB_dotprod_exec_ci_cshort(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pIn2, void *restrict pOut)
{
   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

   __SE_TEMPLATE_v1 se0Params;

   typedef typename c7x::cshort_vec vec;

   cshort *restrict pInLocal1 = (cshort *) pIn1;
   cshort *restrict pInLocal2 = (cshort *) pIn2;
   cshort *restrict pOutLocal = (cshort *) pOut;

   int32_t  eleCount = c7x::element_count_of<vec>::value;
   uint8_t *pBlock   = pKerPrivArgs->bufPblock;

   se0Params = *(__SE_TEMPLATE_v1 *) ((uint8_t *) pBlock + SE_SE0_PARAM_OFFSET);

   __SE0_OPEN(pInLocal1, se0Params);
   __SE1_OPEN(pInLocal2, se0Params);

   vec zeroVec = c7x::reinterpret<vec>(c7x::short_vec(0));
   vec outA    = zeroVec;
   vec outB    = zeroVec;
   vec outC    = zeroVec;
   vec outD    = zeroVec;

   for (int32_t counter = 0; counter < blockSize; counter += 4 * eleCount) {
      vec a = c7x::strm_eng<0, vec>::get_adv();
      vec b = c7x::strm_eng<1, vec>::get_adv();
      outA  = __add_sat(outA, DSPLIB_cmul<conjugateA, vec>::apply(a, b));

      vec c = c7x::strm_eng<0, vec>::get_adv();
      vec d = c7x::strm_eng<1, vec>::get_adv();
      outB  = __add_sat(outB, DSPLIB_cmul<conjugateA, vec>::apply(c, d));

      vec e = c7x::strm_eng<0, vec>::get_adv();
      vec f = c7x::strm_eng<1, vec>::get_adv();
      outC  = __add_sat(outC, DSPLIB_cmul<conjugateA, vec>::apply(e, f));

      vec g = c7x::strm_eng<0, vec>::get_adv();
      vec h = c7x::strm_eng<1, vec>::get_adv();
      outD  = __add_sat(outD, DSPLIB_cmul<conjugateA, vec>::apply(g, h));
   }

   vec result = __add_sat(__add_sat(outA, outB), __add_sat(outC, outD));

   // Horizontal reduce into a scalar cshort. Fold halves with saturating adds.
   cshort out = DSPLIB_horiAddSat(result);
   *pOutLocal = out;

   __SE0_CLOSE();
   __SE1_CLOSE();

   return DSPLIB_SUCCESS;
}

template DSPLIB_STATUS DSPLIB_dotprod_exec_ci_cplx<cfloat, false>(DSPLIB_kernelHandle handle,
                                                                  void *restrict pIn1,
                                                                  void *restrict pIn2,
                                                                  void *restrict pOut);

template DSPLIB_STATUS DSPLIB_dotprod_exec_ci_cplx<cfloat, true>(DSPLIB_kernelHandle handle,
                                                                 void *restrict pIn1,
                                                                 void *restrict pIn2,
                                                                 void *restrict pOut);

// Explicit full specializations for cint — delegate to the helper above.
// (Partial specialization of function templates is not allowed in C++.)
template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_ci_cplx<cint, false>(DSPLIB_kernelHandle handle,
                                                       void *restrict pIn1,
                                                       void *restrict pIn2,
                                                       void *restrict pOut)
{
   return DSPLIB_dotprod_exec_ci_cint<false>(handle, pIn1, pIn2, pOut);
}

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_ci_cplx<cint, true>(DSPLIB_kernelHandle handle,
                                                      void *restrict pIn1,
                                                      void *restrict pIn2,
                                                      void *restrict pOut)
{
   return DSPLIB_dotprod_exec_ci_cint<true>(handle, pIn1, pIn2, pOut);
}

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_ci_cplx<cshort, false>(DSPLIB_kernelHandle handle,
                                                         void *restrict pIn1,
                                                         void *restrict pIn2,
                                                         void *restrict pOut)
{
   return DSPLIB_dotprod_exec_ci_cshort<false>(handle, pIn1, pIn2, pOut);
}

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_ci_cplx<cshort, true>(DSPLIB_kernelHandle handle,
                                                        void *restrict pIn1,
                                                        void *restrict pIn2,
                                                        void *restrict pOut)
{
   return DSPLIB_dotprod_exec_ci_cshort<true>(handle, pIn1, pIn2, pOut);
}
