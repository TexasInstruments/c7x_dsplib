// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_CMPLX_CONJ_IXX_IXX_OXX_H_
#define DSPLIB_CMPLX_CONJ_IXX_IXX_OXX_H_

#include "../common/DSPLIB_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup DSPLIB_cmplx_conj DSPLIB_cmplx_conj
 * @brief Kernel for computing the complex conjugate of a complex (interleaved re,im) vector
 *
 * @details
 *          - Only native complex data types are supported. Input and output are each described by
 *            their data_type, and each element is one complex sample (re, im). The output type is
 *            the input type:
 *
 *              | Input data_type | Output data_type | C7x complex type |
 *              |-----------------|------------------|------------------|
 *              | CFLOAT32        | CFLOAT32         | cfloat           |
 *              | CFLOAT64        | CFLOAT64         | cdouble          |
 *              | CINT16          | CINT16           | cshort           |
 *              | CINT32          | CINT32           | cint             |
 *
 *          - Real-typed data (FLOAT32, FLOAT64, INT16, INT32) is not supported and is rejected
 *            with @ref DSPLIB_ERR_INVALID_TYPE by the init and parameter-check functions, as is any
 *            input / output combination not listed above.
 *          - Memory layout: a complex element is its real part followed by its imaginary part, so an
 *            application may pass a plain scalar array (re, im, re, im, ...) provided it declares the
 *            data_type as the matching complex type. For example, a float array of 2 * N values is
 *            described as N elements of CFLOAT32.
 *          - dim_x of both buffer descriptors and dataSize are the number of complex samples N.
 *            Each buffer holds N complex elements (2 * N scalars). dataSize must be at least 1 and at
 *            most INT32_MAX, and dim_x of both buffers must equal it.
 *          - out = re - j*im: the real part is copied and the sign of the imaginary part is flipped.
 *          - CFLOAT32 and CFLOAT64 results are bit exact: the sign bit of the imaginary part is flipped, so
 *            0.0 becomes -0.0 and the special values (Inf, NaN) keep their payload.
 *          - CINT16 and CINT32 results saturate: the negation of the most negative value is the most
 *            positive value.
 *          - The input and output buffers must not overlap (in-place operation is not supported).
 *
 * @image html cmplx_conj_kernel.svg "Complex conjugate of an interleaved (re, im) vector"
 *
 * @ingroup  DSPLIB
 */

/**@{*/

/**
 * @brief Structure containing the parameters to initialize the kernel
 */
typedef struct {
   /** @brief Variant of the function refer to @ref DSPLIB_FUNCTION_STYLE     */
   int8_t funcStyle;
   /** @brief Number of complex samples                                       */
   uint32_t dataSize;
} DSPLIB_cmplx_conj_InitArgs;

/**
 *  @brief        This is a query function to calculate the size of internal
 *                handle
 *  @param [in]   pKerInitArgs  : Pointer to structure holding init parameters
 *  @return       Size of the buffer in bytes
 *  @remarks      Application is expected to allocate buffer of the requested
 *                size and provide it as input to other functions requiring it.
 */
int32_t DSPLIB_cmplx_conj_getHandleSize(DSPLIB_cmplx_conj_InitArgs *pKerInitArgs);

/**
 *  @brief       This function should be called before the
 *               @ref DSPLIB_cmplx_conj_exec function is called. This
 *               function takes care of any one-time operations such as setting
 *               up the configuration of required hardware resources such as the
 *               streaming engine and streaming address generator.  The results of these
 *               operations are stored in the handle.
 *
 *  @param [in]  handle       :  Active handle to the kernel
 *  @param [in]  bufParamsIn  :  Pointer to the structure containing dimensional
 *                               information of input buffer
 *  @param [out] bufParamsOut :  Pointer to the structure containing dimensional
 *                               information of output buffer
 *  @param [in]  pKerInitArgs :  Pointer to the structure holding init parameters
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *
 *  @remarks     Application is expected to provide a valid handle.
 */
DSPLIB_STATUS DSPLIB_cmplx_conj_init(DSPLIB_kernelHandle               handle,
                                     DSPLIB_bufParams1D_t             *bufParamsIn,
                                     DSPLIB_bufParams1D_t             *bufParamsOut,
                                     const DSPLIB_cmplx_conj_InitArgs *pKerInitArgs);

/**
 *  @brief       This function checks the validity of the parameters passed to
 *               @ref DSPLIB_cmplx_conj_init function. This function
 *               is called with the same parameters as the
 *               @ref DSPLIB_cmplx_conj_init, and this function
 *               must be called before the
 *               @ref DSPLIB_cmplx_conj_init is called.
 *
 *  @param [in]  handle       :  Active handle to the kernel
 *  @param [in]  bufParamsIn  :  Pointer to the structure containing dimensional
 *                               information of input buffer
 *  @param [out] bufParamsOut :  Pointer to the structure containing dimensional
 *                               information of output buffer
 *  @param [in]  pKerInitArgs :  Pointer to the structure holding init parameters
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *
 *  @remarks     None
 */
DSPLIB_STATUS
DSPLIB_cmplx_conj_init_checkParams(DSPLIB_kernelHandle               handle,
                                   const DSPLIB_bufParams1D_t       *bufParamsIn,
                                   const DSPLIB_bufParams1D_t       *bufParamsOut,
                                   const DSPLIB_cmplx_conj_InitArgs *pKerInitArgs);

/**
 *  @brief       This function checks the validity of the parameters passed to
 *               @ref DSPLIB_cmplx_conj_exec function. This function
 *               is called with the same parameters as the
 *               @ref DSPLIB_cmplx_conj_exec, and this function
 *               must be called before the
 *               @ref DSPLIB_cmplx_conj_exec is called.
 *
 *  @param [in]  handle :  Active handle to the kernel
 *  @param [in]  pIn1   :  Pointer to the interleaved complex input buffer
 *  @param [out] pOut   :  Pointer to the interleaved complex output buffer
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *
 *  @remarks     None
 */
DSPLIB_STATUS
DSPLIB_cmplx_conj_exec_checkParams(DSPLIB_kernelHandle handle, const void *restrict pIn1, const void *restrict pOut);

/**
 *  @brief       This function is the main kernel compute function.
 *
 *  @details     Please refer to details under
 *               @ref DSPLIB_cmplx_conj
 *
 *  @param [in]  handle      : Active handle to the kernel
 *  @param [in]  pIn1        : Pointer to buffer holding the input data
 *  @param [out] pOut        : Pointer to buffer holding the output data
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *
 *  @par Assumptions:
 *    - The input and output buffers do not overlap
 *
 *  @par Performance Considerations:
 *    For best performance,
 *    - the input and output data buffers are expected to be in L2 memory
 *    - the buffer pointers are assumed to be 64-byte aligned
 *
 *  @remarks     Before calling this function, application is expected to call
 *               @ref DSPLIB_cmplx_conj_init and
 *               @ref DSPLIB_cmplx_conj_exec_checkParams functions.
 *               This ensures resource configuration and error checks are done
 *               only once for several invocations of this function.
 */

DSPLIB_STATUS
DSPLIB_cmplx_conj_exec(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut);

/**
 *  @brief       Estimates the cycles of @ref DSPLIB_cmplx_conj_exec for the optimized implementation.
 *
 *  @details     archCycles = loop ii (1) x number of output vectors;
 *               estCycles adds the call overhead.
 *
 *  @param [in]  handle     :  Active handle to the kernel, initialized by @ref DSPLIB_cmplx_conj_init
 *  @param [out] archCycles :  Cycles of the compute loop
 *  @param [out] estCycles  :  Estimated cycles of the whole call
 *  @param [in]  dataType   :  Input data type (DSPLIB_CFLOAT32, DSPLIB_CFLOAT64, DSPLIB_CINT16 or DSPLIB_CINT32)
 *
 *  @remarks     None
 */
void DSPLIB_cmplx_conj_perfEst(DSPLIB_kernelHandle handle,
                               uint64_t           *archCycles,
                               uint64_t           *estCycles,
                               uint32_t            dataType);

/**@}*/

#ifdef __cplusplus
}
#endif

#endif /* DSPLIB_CMPLX_CONJ_IXX_IXX_OXX_H_ */
