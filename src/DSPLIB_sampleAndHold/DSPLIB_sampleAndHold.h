// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_SAMPLEANDHOLD_IXX_IXX_OXX_H_
#define DSPLIB_SAMPLEANDHOLD_IXX_IXX_OXX_H_

#include "../common/DSPLIB_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup DSPLIB_sampleAndHold DSPLIB_sampleAndHold
 * @brief Kernel for multichannel sample and hold driven by an integer trigger.
 * The input has C channels of N samples. For every sample, a nonzero
 * trigger takes the input sample as the new held value of its channel, and the output is the held value of the channel:
 * \f[
 * \text{held}[c] = \begin{cases} \text{In}[c][n] & \text{if } \text{Trig}[t_c][t_n] \neq 0 \\
 * \text{held}[c] & \text{otherwise} \end{cases}
 * \qquad \text{Out}[c][n] = \text{held}[c]
 * \f]
 * The trigger is level sensitive and any nonzero value (negative values included) takes the input. The held values
 * are kept in the handle, carry over from one call of @ref DSPLIB_sampleAndHold_exec to the next, and are set to 0
 * by @ref DSPLIB_sampleAndHold_init.
 *
 * The trigger has 1 or C channels and 1 or N samples, which selects \f$t_c\f$ and \f$t_n\f$ :
 * | Trigger channels | Trigger samples | Behavior                                                         |
 * |------------------|-----------------|------------------------------------------------------------------|
 * | 1                | N               | one trigger shared by all channels, one value per sample         |
 * | C                | N               | an independent trigger per channel, one value per sample         |
 * | 1                | 1               | one trigger value for all channels and all samples of the block  |
 * | C                | 1               | an independent trigger per channel, one value for the block      |
 *
 * Input, trigger and output use the same layout, selected by
 * @ref DSPLIB_sampleAndHold_InitArgs::isInterleave :
 *  - Non-interleaved : In[c * strideIn + n] (dim_x = samples, dim_y = channels)
 *  - Interleaved : In[n * strideIn + c] (dim_x = channels, dim_y = samples)
 *
 * @par Example:
 * Non-interleaved input (2x5), trigger with 1 channel and 5 samples, held values 0 after init:
 * \f[
 * \text{Trig} = \begin{bmatrix}
 * 1 & 1 & 0 & 0 & -2
 * \end{bmatrix}
 * \quad
 * \text{In} = \begin{bmatrix}
 * 5 & 0 & 9 & 3 & 7 \\
 * 1 & 2 & 3 & 4 & 6 \\
 * \end{bmatrix}
 * \quad
 * \text{Output} = \begin{bmatrix}
 * 5 & 0 & 0 & 0 & 7 \\
 * 1 & 2 & 2 & 2 & 6 \\
 * \end{bmatrix}
 * \f]
 * @note Supported data types (input and output share the same data type, the trigger is a signed or unsigned
 *       integer of the same width: int8_t/uint8_t, int16_t/uint16_t, int32_t/uint32_t or int64_t/uint64_t):
 *       - int8_t, uint8_t, int16_t, uint16_t, int32_t, uint32_t, int64_t, uint64_t, float, double
 *
 * @image html DSPLIB_sampleAndHold.svg "sampleAndHold block diagram"
 *
 * @ingroup  DSPLIB
 */
/**@{*/

/**
 * @brief Structure containing the parameters to initialize the kernel
 */
typedef struct {
   /** @brief Variant of the function, refer to @ref DSPLIB_FUNCTION_STYLE     */
   int8_t funcStyle;
   /** @brief Flag indicating if the input, trigger and output are in interleaved or non-interleaved format */
   uint8_t isInterleave;
   /** @brief Number of channels, sets the size of the held values in the handle */
   uint32_t numChannels;
} DSPLIB_sampleAndHold_InitArgs;

/**
 *  @brief        This is a query function to calculate the size of internal
 *                handle
 *  @param [in]   pKerInitArgs  : Pointer to structure holding init parameters
 *  @return       Size of the buffer in bytes
 *  @remarks      Application is expected to allocate buffer of the requested
 *                size and provide it as input to other functions requiring it.
 */
int32_t DSPLIB_sampleAndHold_getHandleSize(DSPLIB_sampleAndHold_InitArgs *pKerInitArgs);

/**
 *  @brief       This function should be called before the
 *               @ref DSPLIB_sampleAndHold_exec function is called. This
 *               function takes care of any one-time operations such as setting
 *               up the configuration of required hardware resources such as
 *               the streaming engine. The results of these
 *               operations are stored in the handle. The held values are set to 0.
 *  @param [in]  handle        :  Active handle to the kernel
 *  @param [in]  bufParamsIn   :  Pointer to the structure containing dimensional
 *                                information of input buffer
 *  @param [in]  bufParamsTrig :  Pointer to the structure containing dimensional
 *                                information of trigger buffer
 *  @param [out] bufParamsOut  :  Pointer to the structure containing dimensional
 *                                information of output buffer
 *  @param [in]  pKerInitArgs  :  Pointer to the structure holding init
 * parameters
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 *  @remarks     Application is expected to provide a valid handle.
 */
DSPLIB_STATUS DSPLIB_sampleAndHold_init(DSPLIB_kernelHandle                  handle,
                                        DSPLIB_bufParams2D_t                *bufParamsIn,
                                        DSPLIB_bufParams2D_t                *bufParamsTrig,
                                        DSPLIB_bufParams2D_t                *bufParamsOut,
                                        const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs);

/**
 *  @brief       This function checks the validity of the parameters passed to
 *               @ref DSPLIB_sampleAndHold_init function. This function
 *               is called with the same parameters as the
 *               @ref DSPLIB_sampleAndHold_init, and this function
 *               must be called before the
 *               @ref DSPLIB_sampleAndHold_init is called.
 *  @param [in]  handle        :  Active handle to the kernel
 *  @param [in]  bufParamsIn   :  Pointer to the structure containing dimensional
 *                                information of input buffer
 *  @param [in]  bufParamsTrig :  Pointer to the structure containing dimensional
 *                                information of trigger buffer
 *  @param [out] bufParamsOut  :  Pointer to the structure containing dimensional
 *                                information of output buffer
 *  @param [in]  pKerInitArgs  :  Pointer to the structure holding init
 * parameters
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 *  @remarks     None
 */
DSPLIB_STATUS DSPLIB_sampleAndHold_init_checkParams(DSPLIB_kernelHandle                  handle,
                                                    const DSPLIB_bufParams2D_t          *bufParamsIn,
                                                    const DSPLIB_bufParams2D_t          *bufParamsTrig,
                                                    const DSPLIB_bufParams2D_t          *bufParamsOut,
                                                    const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs);

/**
 *  @brief       This function checks the validity of the parameters passed to
 *               @ref DSPLIB_sampleAndHold_exec function.
 *  @param [in]  handle        :  Active handle to the kernel
 *  @param [in]  pIn           :  Pointer to the input buffer
 *  @param [in]  pTrig         :  Pointer to the trigger buffer
 *  @param [out] pOut          :  Pointer to the output buffer
 *  @param [in]  pScratch      :  Pointer to the scratch buffer, may be NULL when it is not used (see
 *                                @ref DSPLIB_sampleAndHold_exec)
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 *  @remarks     None
 */
DSPLIB_STATUS DSPLIB_sampleAndHold_exec_checkParams(DSPLIB_kernelHandle handle,
                                                    const void *restrict pIn,
                                                    const void *restrict pTrig,
                                                    const void *restrict pOut,
                                                    const void *restrict pScratch);

/**
 *  @brief       This function is the main kernel compute function.
 *  @param [in]  handle        : Active handle to the kernel
 *  @param [in]  pIn           : Pointer to buffer holding the input buffer
 *  @param [in]  pTrig         : Pointer to buffer holding the trigger buffer (integer of the data width)
 *  @param [out] pOut          : Pointer to buffer holding the output buffer
 *  @param [in]  pScratch      : Pointer to the scratch buffer, may be NULL when it is not used
 *  @par Memory Requirements
 * | Buffer   | dimY                         | dimX                          | Comments |
 * | :------- | :--:                         | :--:                          | :------- |
 * | pScratch | roundup(numSamples, lanes)   | roundup(numChannels, lanes)   | Used only by a non-interleaved per-sample
 * trigger with more than one channel; numSamples more rows when the trigger has one row per channel. lanes is
 * __C7X_VEC_SIZE_BYTES__ / element size, and the elements are of the data type |
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 *  @par Assumptions:
 *    - The output does not overlap the input or the trigger
 *    - pScratch does not overlap the input, the trigger or the output
 *  @par Performance Considerations:
 *    For best performance,
 *    - the input, trigger and output data buffers are expected to be in L2 memory
 *    - the buffer pointers are assumed to be 64-byte aligned
 *  @remarks     Before calling this function, application is expected to call
 *               @ref DSPLIB_sampleAndHold_init and
 *               @ref DSPLIB_sampleAndHold_exec_checkParams functions.
 *               This ensures resource configuration and error checks are done
 *               only once for several invocations of this function.
 */
DSPLIB_STATUS
DSPLIB_sampleAndHold_exec(DSPLIB_kernelHandle handle,
                          void *restrict pIn,
                          void *restrict pTrig,
                          void *restrict pOut,
                          void *restrict pScratch);

/**
 *  @brief        This function is called to calculate the arch cycles and
 *                estimate cycles of the loop used in the execution kernel.
 *  @param [in]  handle         :  Active handle to the kernel
 *  @param [in]  archCycles     :  Arch cycles used in that particular kernel
 *  @param [in]  estCycles      :  Cycles estimated for that particular kernel
 *  @return      Void.
 *  @remarks     None
 */
void DSPLIB_sampleAndHold_perfEst(DSPLIB_kernelHandle handle, uint64_t *archCycles, uint64_t *estCycles);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* DSPLIB_SAMPLEANDHOLD_IXX_IXX_OXX_H_ */
