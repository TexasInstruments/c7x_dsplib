// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "DSPLIB_dotprod_priv.h"

/**********************************************************************/
/*         Execute for datatypes float and double                     */
/**********************************************************************/

// This is the generic implementation of exec_ci. It is used for float and double.
// Other datatypes have their own explicet implementation.
template <typename dataType>
DSPLIB_STATUS
DSPLIB_dotprod_exec_cn(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pIn2, void *restrict pOut)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_cn\n");
#endif

   dataType *pInLocal1 = (dataType *) pIn1;
   dataType *pInLocal2 = (dataType *) pIn2;
   dataType *pOutLocal = (dataType *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter pInLocal1 %p pInLocal2 %p  pOut %p\n", pInLocal1, pInLocal2, pOut);
#endif

   dataType a, b;
   dataType out;
   out = 0;
   for (int32_t counter = 0; counter < blockSize; counter++) {
      a = *pInLocal1++;
      b = *pInLocal2++;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d a %d b %d\n", counter, a, b);
#endif

      out += a * b;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d out %d\n", counter, out);
#endif
   }
   *pOutLocal = out;

   return (status);
}

/**********************************************************************/
/*               Execute for datatype int8_t                          */
/**********************************************************************/

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_cn<int8_t>(DSPLIB_kernelHandle handle,
                                             void *restrict pIn1,
                                             void *restrict pIn2,
                                             void *restrict pOut)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_cn\n");
#endif

   int8_t  *pInLocal1 = (int8_t *) pIn1;
   int8_t  *pInLocal2 = (int8_t *) pIn2;
   int32_t *pOutLocal = (int32_t *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter pInLocal1 %p pInLocal2 %p  pOut %p\n", pInLocal1, pInLocal2, pOut);
#endif

   int8_t  a, b;
   int32_t out;
   out = 0;
   for (int32_t counter = 0; counter < blockSize; counter++) {
      a = *pInLocal1++;
      b = *pInLocal2++;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d a %d b %d\n", counter, a, b);
#endif

      out += (int32_t) a * (int32_t) b;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d out %d\n", counter, out);
#endif
   }
   *pOutLocal = out;

   return (status);
}

/**********************************************************************/
/*               Execute for datatype uint8_t                         */
/**********************************************************************/

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_cn<uint8_t>(DSPLIB_kernelHandle handle,
                                              void *restrict pIn1,
                                              void *restrict pIn2,
                                              void *restrict pOut)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_cn\n");
#endif

   uint8_t  *pInLocal1 = (uint8_t *) pIn1;
   uint8_t  *pInLocal2 = (uint8_t *) pIn2;
   uint32_t *pOutLocal = (uint32_t *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter pInLocal1 %p pInLocal2 %p  pOut %p\n", pInLocal1, pInLocal2, pOut);
#endif

   uint8_t  a, b;
   uint32_t out;
   out = 0;
   for (int32_t counter = 0; counter < blockSize; counter++) {
      a = *pInLocal1++;
      b = *pInLocal2++;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d a %d b %d\n", counter, a, b);
#endif

      out += (uint32_t) a * (uint32_t) b;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d out %d\n", counter, out);
#endif
   }
   *pOutLocal = out;

   return (status);
}

/**********************************************************************/
/*               Execute for datatype int16_t                         */
/**********************************************************************/

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_cn<int16_t>(DSPLIB_kernelHandle handle,
                                              void *restrict pIn1,
                                              void *restrict pIn2,
                                              void *restrict pOut)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_cn\n");
#endif

   int16_t *pInLocal1 = (int16_t *) pIn1;
   int16_t *pInLocal2 = (int16_t *) pIn2;
   int64_t *pOutLocal = (int64_t *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter pInLocal1 %p pInLocal2 %p  pOut %p\n", pInLocal1, pInLocal2, pOut);
#endif

   int16_t a, b;
   int64_t out;
   out = 0;
   for (int32_t counter = 0; counter < blockSize; counter++) {
      a = *pInLocal1++;
      b = *pInLocal2++;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d a %d b %d\n", counter, a, b);
#endif

      out += (int64_t) a * (int64_t) b;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d out %d\n", counter, out);
#endif
   }
   *pOutLocal = out;

   return (status);
}

/**********************************************************************/
/*               Execute for datatype uint16_t                        */
/**********************************************************************/

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_cn<uint16_t>(DSPLIB_kernelHandle handle,
                                               void *restrict pIn1,
                                               void *restrict pIn2,
                                               void *restrict pOut)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_cn\n");
#endif

   uint16_t *pInLocal1 = (uint16_t *) pIn1;
   uint16_t *pInLocal2 = (uint16_t *) pIn2;
   uint64_t *pOutLocal = (uint64_t *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter pInLocal1 %p pInLocal2 %p  pOut %p\n", pInLocal1, pInLocal2, pOut);
#endif

   uint16_t a, b;
   uint64_t out;
   out = 0;
   for (int32_t counter = 0; counter < blockSize; counter++) {
      a = *pInLocal1++;
      b = *pInLocal2++;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d a %d b %d\n", counter, a, b);
#endif

      out += (uint64_t) a * (uint64_t) b;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d out %d\n", counter, out);
#endif
   }
   *pOutLocal = out;
   return (status);
}

/**********************************************************************/
/*               Execute for datatype int32_t                         */
/**********************************************************************/

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_cn<int32_t>(DSPLIB_kernelHandle handle,
                                              void *restrict pIn1,
                                              void *restrict pIn2,
                                              void *restrict pOut)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_cn\n");
#endif

   int32_t *pInLocal1 = (int32_t *) pIn1;
   int32_t *pInLocal2 = (int32_t *) pIn2;
   int64_t *pOutLocal = (int64_t *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter pInLocal1 %p pInLocal2 %p  pOut %p\n", pInLocal1, pInLocal2, pOut);
#endif

   int32_t a, b;
   int64_t out;
   out = 0;
   for (int32_t counter = 0; counter < blockSize; counter++) {
      a = *pInLocal1++;
      b = *pInLocal2++;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d a %d b %d\n", counter, a, b);
#endif

      out += (int64_t) a * (int64_t) b;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d out %d\n", counter, out);
#endif
   }
   *pOutLocal = out;

   return (status);
}

/**********************************************************************/
/*               Execute for datatype uint32_t                        */
/**********************************************************************/

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_cn<uint32_t>(DSPLIB_kernelHandle handle,
                                               void *restrict pIn1,
                                               void *restrict pIn2,
                                               void *restrict pOut)
{
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                  blockSize    = pKerPrivArgs->blockSize;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_cn\n");
#endif

   uint32_t *pInLocal1 = (uint32_t *) pIn1;
   uint32_t *pInLocal2 = (uint32_t *) pIn2;
   uint64_t *pOutLocal = (uint64_t *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter pInLocal1 %p pInLocal2 %p  pOut %p\n", pInLocal1, pInLocal2, pOut);
#endif

   uint32_t a, b;
   uint64_t out;
   out = 0;
   for (int32_t counter = 0; counter < blockSize; counter++) {
      a = *pInLocal1++;
      b = *pInLocal2++;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d a %d b %d\n", counter, a, b);
#endif

      out += a * b;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d out %d\n", counter, out);
#endif
   }
   *pOutLocal = out;

   return (status);
}

// explicit insaddtiation for the different data type versions
template DSPLIB_STATUS DSPLIB_dotprod_exec_cn<float>(DSPLIB_kernelHandle handle,
                                                     void *restrict pIn1,
                                                     void *restrict pIn2,
                                                     void *restrict pOut);
template DSPLIB_STATUS DSPLIB_dotprod_exec_cn<double>(DSPLIB_kernelHandle handle,
                                                      void *restrict pIn1,
                                                      void *restrict pIn2,
                                                      void *restrict pOut);
template DSPLIB_STATUS DSPLIB_dotprod_exec_cn<int8_t>(DSPLIB_kernelHandle handle,
                                                      void *restrict pIn1,
                                                      void *restrict pIn2,
                                                      void *restrict pOut);
template DSPLIB_STATUS DSPLIB_dotprod_exec_cn<uint8_t>(DSPLIB_kernelHandle handle,
                                                       void *restrict pIn1,
                                                       void *restrict pIn2,
                                                       void *restrict pOut);
template DSPLIB_STATUS DSPLIB_dotprod_exec_cn<int16_t>(DSPLIB_kernelHandle handle,
                                                       void *restrict pIn1,
                                                       void *restrict pIn2,
                                                       void *restrict pOut);
template DSPLIB_STATUS DSPLIB_dotprod_exec_cn<uint16_t>(DSPLIB_kernelHandle handle,
                                                        void *restrict pIn1,
                                                        void *restrict pIn2,
                                                        void *restrict pOut);
template DSPLIB_STATUS DSPLIB_dotprod_exec_cn<int32_t>(DSPLIB_kernelHandle handle,
                                                       void *restrict pIn1,
                                                       void *restrict pIn2,
                                                       void *restrict pOut);
template DSPLIB_STATUS DSPLIB_dotprod_exec_cn<uint32_t>(DSPLIB_kernelHandle handle,
                                                        void *restrict pIn1,
                                                        void *restrict pIn2,
                                                        void *restrict pOut);

/**********************************************************************/
/*      Execute for complex datatypes (cfloat, cint, cshort)          */
/**********************************************************************/

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_cn<cfloat>(DSPLIB_kernelHandle handle,
                                             void *restrict pIn1,
                                             void *restrict pIn2,
                                             void *restrict pOut)
{
   using dataType = cfloat;
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                          blockSize    = pKerPrivArgs->blockSize;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_cn\n");
#endif

   dataType *pInLocal1 = (dataType *) pIn1;
   dataType *pInLocal2 = (dataType *) pIn2;
   dataType *pOutLocal = (dataType *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter pInLocal1 %p pInLocal2 %p  pOut %p\n", pInLocal1, pInLocal2, pOut);
#endif

   bool conjugateA = (pKerPrivArgs->conjugateA != 0);

   dataType a, b;
   dataType out;
   out.r() = 0.0f;
   out.i() = 0.0f;
   for (int32_t counter = 0; counter < blockSize; counter++) {
      a = *pInLocal1++;
      b = *pInLocal2++;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8) {
         printf("counter %d a %d b %d\n", counter, a, b);
      }
#endif
      if (conjugateA) {
         /* Hermitian: conj(a) * b manually */
         dataType aConj;
         aConj.r() = a.r();
         aConj.i() = -a.i();
         out += aConj * b;
      } else {
         out += a * b;
      }
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d out %d\n", counter, out);
#endif
   }
   *pOutLocal = out;

   return (status);
}

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_cn<cint>(DSPLIB_kernelHandle handle,
                                             void *restrict pIn1,
                                             void *restrict pIn2,
                                             void *restrict pOut)
{
   using dataType = cint;
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                          blockSize    = pKerPrivArgs->blockSize;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_cn\n");
#endif

   dataType *pInLocal1 = (dataType *) pIn1;
   dataType *pInLocal2 = (dataType *) pIn2;
   dataType *pOutLocal = (dataType *) pOut;

#if DSPLIB_DEBUGPRINT
   printf("Enter pInLocal1 %p pInLocal2 %p  pOut %p\n", pInLocal1, pInLocal2, pOut);
#endif

   bool conjugateA = (pKerPrivArgs->conjugateA != 0);

   // Accumulate Q31 products. Each multiply is rounded to Q31 first (matching
   // the hardware __cmpy_fx / __cmpy_conj_fx VCCMPYR1WW semantics), then
   // summed in a clong to hold the running total without overflow.
   clong acc;
   acc.r() = 0;
   acc.i() = 0;
   for (int32_t counter = 0; counter < blockSize; counter++) {
      int64_t a_re = (int64_t) (*pInLocal1).r();
      int64_t a_im = (int64_t) (*pInLocal1).i();
      int64_t b_re = (int64_t) (*pInLocal2).r();
      int64_t b_im = (int64_t) (*pInLocal2).i();
#if DSPLIB_DEBUGPRINT
      if (counter <= 8) {
         printf("counter %d a_re %lld a_im %lld b_re %lld b_im %lld\n", counter, a_re, a_im, b_re, b_im);
      }
#endif
      int64_t prod_re, prod_im;
      if (conjugateA) {
         /* Hermitian: conj(a) * b = (a_re - j*a_im)(b_re + j*b_im) */
         prod_re = (a_re * b_re + a_im * b_im + (1LL << 30)) >> 31;
         prod_im = (a_re * b_im - a_im * b_re + (1LL << 30)) >> 31;
      } else {
         /* a * b = (a_re + j*a_im)(b_re + j*b_im) */
         prod_re = (a_re * b_re - a_im * b_im + (1LL << 30)) >> 31;
         prod_im = (a_re * b_im + a_im * b_re + (1LL << 30)) >> 31;
      }
      acc.r() += prod_re;
      acc.i() += prod_im;
      pInLocal1++;
      pInLocal2++;
#if DSPLIB_DEBUGPRINT
      if (counter <= 8)
         printf("counter %d acc.r %lld acc.i %lld\n", counter, acc.r(), acc.i());
#endif
   }

   /* Saturate accumulated Q31 sum to int32 */
   int64_t out_re = acc.r();
   int64_t out_im = acc.i();
   if (out_re > INT32_MAX) out_re = INT32_MAX;
   if (out_re < INT32_MIN) out_re = INT32_MIN;
   if (out_im > INT32_MAX) out_im = INT32_MAX;
   if (out_im < INT32_MIN) out_im = INT32_MIN;

   dataType out;
   out.r() = (int32_t) out_re;
   out.i() = (int32_t) out_im;
   *pOutLocal = out;

   return (status);
}

template <>
DSPLIB_STATUS DSPLIB_dotprod_exec_cn<cshort>(DSPLIB_kernelHandle handle,
                                             void *restrict pIn1,
                                             void *restrict pIn2,
                                             void *restrict pOut)
{
   using dataType = cshort;
   DSPLIB_STATUS status = DSPLIB_SUCCESS;

   DSPLIB_dotprod_PrivArgs *pKerPrivArgs = (DSPLIB_dotprod_PrivArgs *) handle;
   int32_t                          blockSize    = pKerPrivArgs->blockSize;

#if DSPLIB_DEBUGPRINT
   printf("Enter DSPLIB_dotprod_exec_cn<cshort>\n");
#endif

   dataType *pInLocal1 = (dataType *) pIn1;
   dataType *pInLocal2 = (dataType *) pIn2;
   dataType *pOutLocal = (dataType *) pOut;

   bool conjugateA = (pKerPrivArgs->conjugateA != 0);

   // Accumulate Q15 products. Each multiply is rounded to Q15 first (matching
   // the hardware __cmpy_fx / __cmpy_conj_fx VCMPYR1HH / VCCMPYR1HH semantics),
   // then summed in 64 bits to hold the running total without overflow.
   int64_t acc_re = 0;
   int64_t acc_im = 0;
   for (int32_t counter = 0; counter < blockSize; counter++) {
      int64_t a_re = (int64_t) (*pInLocal1).r();
      int64_t a_im = (int64_t) (*pInLocal1).i();
      int64_t b_re = (int64_t) (*pInLocal2).r();
      int64_t b_im = (int64_t) (*pInLocal2).i();
      int64_t prod_re, prod_im;
      if (conjugateA) {
         /* Hermitian: conj(a) * b = (a_re - j*a_im)(b_re + j*b_im) */
         prod_re = (a_re * b_re + a_im * b_im + (1LL << 14)) >> 15;
         prod_im = (a_re * b_im - a_im * b_re + (1LL << 14)) >> 15;
      } else {
         /* a * b = (a_re + j*a_im)(b_re + j*b_im) */
         prod_re = (a_re * b_re - a_im * b_im + (1LL << 14)) >> 15;
         prod_im = (a_re * b_im + a_im * b_re + (1LL << 14)) >> 15;
      }
      acc_re += prod_re;
      acc_im += prod_im;
      pInLocal1++;
      pInLocal2++;
   }

   /* Saturate accumulated Q15 sum to int16 */
   if (acc_re > INT16_MAX) acc_re = INT16_MAX;
   if (acc_re < INT16_MIN) acc_re = INT16_MIN;
   if (acc_im > INT16_MAX) acc_im = INT16_MAX;
   if (acc_im < INT16_MIN) acc_im = INT16_MIN;

   dataType out;
   out.r() = (int16_t) acc_re;
   out.i() = (int16_t) acc_im;
   *pOutLocal = out;

   return (status);
}
