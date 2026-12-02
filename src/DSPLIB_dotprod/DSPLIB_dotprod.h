// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_DOTPROD_IXX_IXX_OXX_H_
#define DSPLIB_DOTPROD_IXX_IXX_OXX_H_

#include "../common/DSPLIB_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/*!
 * @defgroup DSPLIB_dotprod DSPLIB_dotprod
 * @brief Kernel calculates the dot product of 2 vectors.
 *          \f[
 *              y = \sum_{i=0}^{N-1} a_i \cdot b_i
 *          \f]
 *          It supports the following datatypes:
 *          - Real: int8, uint8, int16, uint16, int32, uint32, float, and double.
 *          - Complex (interleaved \f$[\mathrm{re}_0, \mathrm{im}_0, \ldots, \mathrm{re}_{N-1}, \mathrm{im}_{N-1}]\f$,
 *            output \f$[\mathrm{re}(y), \mathrm{im}(y)]\f$):
 *            - cfloat (DSPLIB_CFLOAT32)
 *            - cint32 (DSPLIB_CINT32), Q31 products rounded
 *            - cint16 (DSPLIB_CINT16), Q15 products rounded
 *
 * @details
 *          - The buffer used for providing input data may be required
 *            to be bigger than data size itself.
 *
 *          For complex types, when @ref DSPLIB_dotprod_InitArgs::conjugateA is
 *          0 (default), the kernel computes the bilinear dot product:
 *          \f[
 *              y = \sum_{i=0}^{N-1} a_i \cdot b_i, \quad a_i, b_i, y \in \mathbb{C}
 *          \f]
 *          When @ref DSPLIB_dotprod_InitArgs::conjugateA is non-zero, the
 *          kernel computes the Hermitian inner product (standard complex dot
 *          product):
 *          \f[
 *              y = \mathbf{a}^H \mathbf{b} = \sum_{i=0}^{N-1} \bar{a}_i \cdot b_i
 *          \f]
 *          where \f$\bar{a}_i\f$ denotes the complex conjugate of \f$a_i\f$.
 *
 *          For fixed-point complex types each complex product is rounded to
 *          Q31 (cint32) or Q15 (cint16) before accumulation:
 *          \f[
 *              p_i = \left\lfloor \frac{a_i b_i + 2^{Q-1}}{2^{Q}} \right\rfloor, \quad Q = 31 \text{ or } 15
 *          \f]
 *
 * @ingroup  DSPLIB
 */
/**@{*/

/*!
 * @brief Structure containing the parameters to initialize the kernel
 */
typedef struct {
   /*! @brief Variant of the function refer to @ref DSPLIB_FUNCTION_STYLE     */
   int8_t funcStyle;
   /*! @brief Size of input data                                              */
   uint32_t dataSize;
   /*! @brief Complex types only (ignored for real types). When set to 1,
    *         conjugates pIn1 before multiplication, computing the Hermitian
    *         inner product a^H * b.  When 0 (default), computes the bilinear
    *         dot product a * b with no conjugation.                          */
   uint8_t conjugateA;
} DSPLIB_dotprod_InitArgs;

/*!
 *  @brief        This is a query function to calculate the size of internal
 *                handle
 *  @param [in]   pKerInitArgs  : Pointer to structure holding init parameters
 *  @return       Size of the buffer in bytes
 *  @remarks      Application is expected to allocate buffer of the requested
 *                size and provide it as input to other functions requiring it.
 */
int32_t DSPLIB_dotprod_getHandleSize(DSPLIB_dotprod_InitArgs *pKerInitArgs);

/*!
 *  @brief       This function should be called before the
 *               @ref DSPLIB_dotprod_exec function is called. This
 *               function takes care of any one-time operations such as setting
 * up the configuration of required hardware resources such as the MMA
 *               accelerator and the streaming engine.  The results of these
 *               operations are stored in the handle.
 *
 *  @param [in]  handle       :  Active handle to the kernel
 *  @param [in]  bufParamsIn  :  Pointer to the structure containing dimensional
 *                               information of input buffer
 *  @param [out] bufParamsOut :  Pointer to the structure containing dimensional
 *                               information of ouput buffer
 *  @param [in]  pKerInitArgs :  Pointer to the structure holding init
 * parameters
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 *
 *  @remarks     Application is expected to provide a valid handle.
 */
DSPLIB_STATUS DSPLIB_dotprod_init(DSPLIB_kernelHandle            handle,
                                  DSPLIB_bufParams1D_t          *bufParamsIn,
                                  DSPLIB_bufParams1D_t          *bufParamsOut,
                                  const DSPLIB_dotprod_InitArgs *pKerInitArgs);

/*!
 *  @brief       This function checks the validity of the parameters passed to
 *               @ref DSPLIB_dotprod_init function. This function
 *               is called with the same parameters as the
 *               @ref DSPLIB_dotprod_init, and this function
 *               must be called before the
 *               @ref DSPLIB_dotprod_init is called.
 *
 *  @param [in]  handle       :  Active handle to the kernel
 *  @param [in]  bufParamsIn  :  Pointer to the structure containing dimensional
 *                               information of input buffer
 *  @param [out] bufParamsOut :  Pointer to the structure containing dimensional
 *                               information of output buffer
 *  @param [in]  pKerInitArgs :  Pointer to the structure holding init
 * parameters
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 *
 *  @remarks     None
 */
DSPLIB_STATUS
DSPLIB_dotprod_init_checkParams(DSPLIB_kernelHandle            handle,
                                const DSPLIB_bufParams1D_t    *bufParamsIn,
                                const DSPLIB_bufParams1D_t    *bufParamsOut,
                                const DSPLIB_dotprod_InitArgs *pKerInitArgs);

/*!
 *  @brief       This function checks the validity of the parameters passed to
 *               @ref DSPLIB_dotprod_exec function. This function
 *               is called with the same parameters as the
 *               @ref DSPLIB_dotprod_init, and this function
 *               must be called before the
 *               @ref DSPLIB_dotprod_init is called.
 *
 *  @param [in]  handle       :  Active handle to the kernel
 *  @param [in]  pIn1  :  Pointer to the structure input buffer 1
 *  @param [in]  pIn2  :  Pointer to the structure input buffer 2
 *  @param [out] pOut :  Pointer to the output buffer
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 *
 *  @remarks     None
 */
DSPLIB_STATUS DSPLIB_dotprod_exec_checkParams(DSPLIB_kernelHandle handle,
                                              const void *restrict pIn1,
                                              const void *restrict pIn2,
                                              const void *restrict pOut);

/*!
 *  @brief       This function is the main kernel compute function.
 *
 *  @details     Please refer to details under
 *               @ref DSPLIB_dotprod_exec
 *
 *  @param [in]  handle      : Active handle to the kernel
 *  @param [in]  pIn1        : Pointer to buffer holding the first input data
 *  @param [in]  pIn2        : Pointer to buffer holding the second input data
 *  @param [out] pOut        : Pointer to buffer holding the output data
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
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
 *               @ref DSPLIB_dotprod_init and
 *               @ref DSPLIB_dotprod_exec_checkParams functions.
 *               This ensures resource configuration and error checks are done
 * only once for several invocations of this function.
 */

DSPLIB_STATUS
DSPLIB_dotprod_exec(DSPLIB_kernelHandle handle, void *restrict pIn1, void *restrict pIn2, void *restrict pOut);

/**
 *  @brief        This funtion is called to calculate the arch cycles and
 *                estimate cycles of the loop used in the execution kernel.
 *                Only modelled for the complex datatypes (cfloat, cint, cshort).
 *
 *  @param [in]  handle         :  Active handle to the kernel
 *  @param [out] archCycles     :  Arch cycles used in that particular kernel
 *  @param [out] estCycles      :  Cycles estimated for that particular kernel
 *
 *  @return      Void.
 *
 *  @remarks     None
 */
void DSPLIB_dotprod_perfEst(DSPLIB_kernelHandle handle, uint64_t *archCycles, uint64_t *estCycles);

/**@}*/

#ifdef __cplusplus
}
#endif

#endif /* DSPLIB_DOTPROD_IXX_IXX_OXX_H_ */
