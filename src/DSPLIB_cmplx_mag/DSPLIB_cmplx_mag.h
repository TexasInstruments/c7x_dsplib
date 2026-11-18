// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_CMPLX_MAG_IXX_IXX_OXX_H_
#define DSPLIB_CMPLX_MAG_IXX_IXX_OXX_H_

#include "../common/DSPLIB_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup DSPLIB_cmplx_mag DSPLIB_cmplx_mag
 * @brief Kernel for computing the magnitude |z| = sqrt(re*re + im*im) of a vector of native complex samples
 *
 * @details
 *          - Only native complex input data types are supported. The input is described by
 *            bufParamsIn->data_type, and each input element is one complex sample (re, im).
 *            The output is real (the magnitude), described by bufParamsOut->data_type:
 *
 *              | Input data_type | Output data_type | C7x complex type |
 *              |-----------------|------------------|------------------|
 *              | CFLOAT32        | FLOAT32          | cfloat           |
 *              | CFLOAT64        | FLOAT64          | cdouble          |
 *
 *          - Real-typed input (FLOAT32, FLOAT64) and complex integer input (CINT16, CINT32) are not supported and are
 * rejected with @ref DSPLIB_ERR_INVALID_TYPE by the init and parameter-check functions, as is any input / output
 * combination not listed above.
 *          - Memory layout: a complex element is its real part followed by its imaginary part, so an
 *            application may pass a plain scalar array (re, im, re, im, ...) provided it declares the
 *            data_type as the matching complex type. For example, a float array of 2 * N values is
 *            described as N elements of CFLOAT32.
 *          - dim_x of both buffer descriptors and dataSize are the number of complex samples N.
 *            The input buffer holds N complex elements (2 * N scalars) and the output buffer holds
 *            N real elements.
 *          - Results use a reciprocal square root estimate with Newton refinement (one step for CFLOAT32,
 *            three steps for CFLOAT64). The CFLOAT32 relative error is about 2e-5. The CFLOAT64 result is
 *            accurate to double precision.
 *          - re*re + im*im is computed in the component type, so it overflows to +inf (and the result is
 *            +inf) once |re| or |im| exceeds about 1.8e19 for CFLOAT32 or 1.3e154 for CFLOAT64, even when
 *            the magnitude itself is representable.
 *          - dataSize must be at least 1 and at most INT32_MAX, and dim_x of both buffers must equal it.
 *
 * @image html cmplx_mag_kernel.svg "Magnitude of an interleaved (re, im) vector"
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
   /** @brief Number of complex samples (the output holds the same number of real values) */
   uint32_t dataSize;
} DSPLIB_cmplx_mag_InitArgs;

/**
 *  @brief        This is a query function to calculate the size of internal
 *                handle
 *  @param [in]   pKerInitArgs  : Pointer to structure holding init parameters
 *  @return       Size of the buffer in bytes
 *  @remarks      Application is expected to allocate buffer of the requested
 *                size and provide it as input to other functions requiring it.
 */
int32_t DSPLIB_cmplx_mag_getHandleSize(DSPLIB_cmplx_mag_InitArgs *pKerInitArgs);

/**
 *  @brief       This function should be called before the
 *               @ref DSPLIB_cmplx_mag_exec function is called. This
 *               function takes care of any one-time operations such as setting
 *               up the configuration of required hardware resources such as the
 *               streaming engine and streaming address generator.  The results of these
 *               operations are stored in the handle.
 *
 *  @param [in]  handle       :  Active handle to the kernel
 *  @param [in]  bufParamsIn  :  Pointer to the structure containing dimensional
 *                               information of input buffer. data_type must be a native
 *                               complex type (CFLOAT32 or CFLOAT64) and
 *                               dim_x the number of complex samples
 *  @param [out] bufParamsOut :  Pointer to the structure containing dimensional
 *                               information of output buffer. data_type must be the real
 *                               output type that matches the input (FLOAT32 or FLOAT64) and dim_x the number of complex
 * samples
 *  @param [in]  pKerInitArgs :  Pointer to the structure holding init parameters
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *               DSPLIB_ERR_INVALID_TYPE is returned for a real-typed input or an unsupported
 *               input / output combination.
 *
 *  @remarks     Application is expected to provide a valid handle.
 */
DSPLIB_STATUS DSPLIB_cmplx_mag_init(DSPLIB_kernelHandle              handle,
                                    DSPLIB_bufParams1D_t            *bufParamsIn,
                                    DSPLIB_bufParams1D_t            *bufParamsOut,
                                    const DSPLIB_cmplx_mag_InitArgs *pKerInitArgs);

/**
 *  @brief       This function checks the validity of the parameters passed to
 *               @ref DSPLIB_cmplx_mag_init function. This function
 *               is called with the same parameters as the
 *               @ref DSPLIB_cmplx_mag_init, and this function
 *               must be called before the
 *               @ref DSPLIB_cmplx_mag_init is called.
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
DSPLIB_cmplx_mag_init_checkParams(DSPLIB_kernelHandle              handle,
                                  const DSPLIB_bufParams1D_t      *bufParamsIn,
                                  const DSPLIB_bufParams1D_t      *bufParamsOut,
                                  const DSPLIB_cmplx_mag_InitArgs *pKerInitArgs);

/**
 *  @brief       This function checks the validity of the parameters passed to
 *               @ref DSPLIB_cmplx_mag_exec function. This function
 *               is called with the same parameters as the
 *               @ref DSPLIB_cmplx_mag_exec, and this function
 *               must be called before the
 *               @ref DSPLIB_cmplx_mag_exec is called.
 *
 *  @param [in]  handle :  Active handle to the kernel
 *  @param [in]  pIn1   :  Pointer to the native complex input buffer (N complex elements,
 *                         stored as interleaved re, im scalars)
 *  @param [out] pOut   :  Pointer to the real output buffer (N elements)
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *
 *  @remarks     None
 */
DSPLIB_STATUS
DSPLIB_cmplx_mag_exec_checkParams(DSPLIB_kernelHandle handle, const void *restrict pIn1, const void *restrict pOut);

/**
 *  @brief       This function is the main kernel compute function.
 *
 *  @details     Please refer to details under
 *               @ref DSPLIB_cmplx_mag_exec
 *
 *  @param [in]  handle      : Active handle to the kernel
 *  @param [in]  pIn1        : Pointer to buffer holding the native complex input data
 *                             (N complex elements, interleaved re, im)
 *  @param [out] pOut        : Pointer to buffer holding the real output data (N magnitudes)
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *
 *  @par Assumptions:
 *    - None
 *
 *  @par Performance Considerations:
 *    For best performance,
 *    - the input and output data buffers are expected to be in L2 memory
 *    - the buffer pointers are assumed to be 64-byte aligned
 *
 *  @remarks     Before calling this function, application is expected to call
 *               @ref DSPLIB_cmplx_mag_init and
 *               @ref DSPLIB_cmplx_mag_exec_checkParams functions.
 *               This ensures resource configuration and error checks are done
 *               only once for several invocations of this function.
 */

DSPLIB_STATUS
DSPLIB_cmplx_mag_exec(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pOut);

/**
 *  @brief       Estimates the cycles of @ref DSPLIB_cmplx_mag_exec for the optimized implementation.
 *
 *  @details     archCycles = pipeline fill and drain + loop ii x number of output vectors;
 *               estCycles adds the call overhead.
 *
 *  @param [in]  handle     :  Active handle to the kernel, initialized by @ref DSPLIB_cmplx_mag_init
 *  @param [out] archCycles :  Cycles of the compute loop
 *  @param [out] estCycles  :  Estimated cycles of the whole call
 *  @param [in]  dataType   :  Input data type (DSPLIB_CFLOAT32 or DSPLIB_CFLOAT64)
 *
 *  @remarks     None
 */
void DSPLIB_cmplx_mag_perfEst(DSPLIB_kernelHandle handle, uint64_t *archCycles, uint64_t *estCycles, uint32_t dataType);

/**@}*/

#ifdef __cplusplus
}
#endif

#endif /* DSPLIB_CMPLX_MAG_IXX_IXX_OXX_H_ */
