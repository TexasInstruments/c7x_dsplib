// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_SAMPLEANDHOLD_IXX_IXX_OXX_PRIV_H_
#define DSPLIB_SAMPLEANDHOLD_IXX_IXX_OXX_PRIV_H_

#include "../DSPLIB_matTrans/DSPLIB_matTrans_priv.h"
#include "../common/DSPLIB_utility.h"
#include "DSPLIB_sampleAndHold.h"

/*!
 * @brief Macro to define the size of bufPblock array of
 *        @ref DSPLIB_sampleAndHold_PrivArgs structure.
 *
 */

#define DSPLIB_SAMPLEANDHOLD_IXX_IXX_OXX_PBLOCK_SIZE (2 * SE_PARAM_SIZE + 2 * SA_PARAM_SIZE)

/*!
 * @brief Channel counts from which @ref DSPLIB_sampleAndHold_transposedTrig_exec_ci (MIN) and
 *        @ref DSPLIB_sampleAndHold_transposedNchTrig_exec_ci (NCH_MIN) are faster than
 *        @ref DSPLIB_sampleAndHold_sampleTrig_exec_ci. The 64-bit types use only the MIN path.
 */
#define DSPLIB_SAMPLEANDHOLD_TRANSPOSE_MIN_CHANNELS_8BIT (12U)
#define DSPLIB_SAMPLEANDHOLD_TRANSPOSE_NCH_MIN_CHANNELS_8BIT (24U)
#define DSPLIB_SAMPLEANDHOLD_TRANSPOSE_MIN_CHANNELS_16BIT (12U)
#define DSPLIB_SAMPLEANDHOLD_TRANSPOSE_NCH_MIN_CHANNELS_16BIT (12U)
#define DSPLIB_SAMPLEANDHOLD_TRANSPOSE_MIN_CHANNELS_32BIT (6U)
#define DSPLIB_SAMPLEANDHOLD_TRANSPOSE_NCH_MIN_CHANNELS_32BIT (16U)
#define DSPLIB_SAMPLEANDHOLD_TRANSPOSE_MIN_CHANNELS_64BIT (8U)

/*!
 *  @brief This is a function pointer type that conforms to the
 *         declaration of the DSPLIB_sampleAndHold_exec_ci variants
 *         and @ref DSPLIB_sampleAndHold_exec_cn.
 */
typedef DSPLIB_STATUS (*pFxnDSPLIB_sampleAndHold_exec)(DSPLIB_kernelHandle handle,
                                                       void *restrict pIn,
                                                       void *restrict pTrig,
                                                       void *restrict pOut,
                                                       void *restrict pScratch);

/*!
 *  @brief This function is the initialization function for the C7x
 *         implementation of the kernel. The function declaration conforms
 *         to the declaration of @ref DSPLIB_sampleAndHold_init.
 *
 * @details This function determines the configuration for the streaming engine
 *          and stream address generator, and the configuration is saved in the
 *          bufPBlock array. The DSPLIB_sampleAndHold_exec_ci variants merely
 *          retrieve the configuration from the bufPBlock and uses it to set up
 *          the hardware resources.
 *
 *  @param [in]  handle        :  Active handle to the kernel
 *  @param [in]  bufParamsIn   :  Pointer to the structure containing dimensional
 *                                information of input buffer
 *  @param [in]  bufParamsTrig :  Pointer to the structure containing dimensional
 *                                information of trigger buffer
 *  @param [out] bufParamsOut  :  Pointer to the structure containing dimensional
 *                                information of output buffer
 *  @param [in]  pKerInitArgs  :  Pointer to the structure holding init parameters
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 */
template <typename dataType, typename trigType>
DSPLIB_STATUS DSPLIB_sampleAndHold_init_ci(DSPLIB_kernelHandle                  handle,
                                           const DSPLIB_bufParams2D_t          *bufParamsIn,
                                           const DSPLIB_bufParams2D_t          *bufParamsTrig,
                                           const DSPLIB_bufParams2D_t          *bufParamsOut,
                                           const DSPLIB_sampleAndHold_InitArgs *pKerInitArgs);

/*!
 *  @brief This function is the main execution function for the C7x
 *         implementation of the kernel when the trigger is non-interleaved, one trigger value for the whole
 *         block, shared by all channels. The function declaration conforms to the declaration of
 *         @ref DSPLIB_sampleAndHold_exec.
 *
 *  @param [in]  handle        : Active handle to the kernel
 *  @param [in]  pIn           : Pointer to buffer holding the input buffer
 *  @param [in]  pTrig         : Pointer to buffer holding the trigger buffer
 *  @param [out] pOut          : Pointer to buffer holding the output buffer
 *  @param [in]  pScratch      : Pointer to the scratch buffer
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 */
template <typename dataType, typename trigType>
DSPLIB_STATUS DSPLIB_sampleAndHold_blockTrig_exec_ci(DSPLIB_kernelHandle handle,
                                                     void *restrict pIn,
                                                     void *restrict pTrig,
                                                     void *restrict pOut,
                                                     void *restrict pScratch);

/*!
 *  @brief This function is the main execution function for the C7x
 *         implementation of the kernel when the trigger is non-interleaved, one trigger value for the block
 *         per channel. The function declaration conforms to the declaration of
 *         @ref DSPLIB_sampleAndHold_exec.
 *
 *  @param [in]  handle        : Active handle to the kernel
 *  @param [in]  pIn           : Pointer to buffer holding the input buffer
 *  @param [in]  pTrig         : Pointer to buffer holding the trigger buffer
 *  @param [out] pOut          : Pointer to buffer holding the output buffer
 *  @param [in]  pScratch      : Pointer to the scratch buffer
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 */
template <typename dataType, typename trigType>
DSPLIB_STATUS DSPLIB_sampleAndHold_blockNchTrig_exec_ci(DSPLIB_kernelHandle handle,
                                                        void *restrict pIn,
                                                        void *restrict pTrig,
                                                        void *restrict pOut,
                                                        void *restrict pScratch);

/*!
 *  @brief This function is the main execution function for the C7x
 *         implementation of the kernel when the trigger is non-interleaved, one trigger value per sample,
 *         shared by all channels or one per channel. The function declaration conforms to the declaration of
 *         @ref DSPLIB_sampleAndHold_exec.
 *
 *  @param [in]  handle        : Active handle to the kernel
 *  @param [in]  pIn           : Pointer to buffer holding the input buffer
 *  @param [in]  pTrig         : Pointer to buffer holding the trigger buffer
 *  @param [out] pOut          : Pointer to buffer holding the output buffer
 *  @param [in]  pScratch      : Pointer to the scratch buffer
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 */
template <typename dataType, typename trigType>
DSPLIB_STATUS DSPLIB_sampleAndHold_sampleTrig_exec_ci(DSPLIB_kernelHandle handle,
                                                      void *restrict pIn,
                                                      void *restrict pTrig,
                                                      void *restrict pOut,
                                                      void *restrict pScratch);

/*!
 *  @brief This function is the main execution function for the C7x
 *         implementation of the kernel when the trigger is non-interleaved, one trigger value per sample shared by the
 *         channels: DSPLIB_matTrans transposes the input into the scratch buffer, the interleaved loop runs on it in
 *         place and DSPLIB_matTrans transposes it back into the output. The function declaration conforms to the
 *         declaration of @ref DSPLIB_sampleAndHold_exec.
 *
 *  @param [in]  handle        : Active handle to the kernel
 *  @param [in]  pIn           : Pointer to buffer holding the input buffer
 *  @param [in]  pTrig         : Pointer to buffer holding the trigger buffer
 *  @param [out] pOut          : Pointer to buffer holding the output buffer
 *  @param [in]  pScratch      : Pointer to the scratch buffer
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 */
template <typename dataType, typename trigType>
DSPLIB_STATUS DSPLIB_sampleAndHold_transposedTrig_exec_ci(DSPLIB_kernelHandle handle,
                                                          void *restrict pIn,
                                                          void *restrict pTrig,
                                                          void *restrict pOut,
                                                          void *restrict pScratch);

/*!
 *  @brief This function is the main execution function for the C7x
 *         implementation of the kernel when the trigger is non-interleaved, one trigger value per sample per channel:
 *         as @ref DSPLIB_sampleAndHold_transposedTrig_exec_ci, with the trigger rows also transposed into the scratch
 *         buffer by DSPLIB_matTrans. The function declaration conforms to the declaration of
 *         @ref DSPLIB_sampleAndHold_exec.
 *
 *  @param [in]  handle        : Active handle to the kernel
 *  @param [in]  pIn           : Pointer to buffer holding the input buffer
 *  @param [in]  pTrig         : Pointer to buffer holding the trigger buffer
 *  @param [out] pOut          : Pointer to buffer holding the output buffer
 *  @param [in]  pScratch      : Pointer to the scratch buffer
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 */
template <typename dataType, typename trigType>
DSPLIB_STATUS DSPLIB_sampleAndHold_transposedNchTrig_exec_ci(DSPLIB_kernelHandle handle,
                                                             void *restrict pIn,
                                                             void *restrict pTrig,
                                                             void *restrict pOut,
                                                             void *restrict pScratch);

/*!
 *  @brief This function is the main execution function for the C7x
 *         implementation of the kernel when the trigger is interleaved, for every trigger shape. The function
 *         declaration conforms to the declaration of
 *         @ref DSPLIB_sampleAndHold_exec.
 *
 *  @param [in]  handle        : Active handle to the kernel
 *  @param [in]  pIn           : Pointer to buffer holding the input buffer
 *  @param [in]  pTrig         : Pointer to buffer holding the trigger buffer
 *  @param [out] pOut          : Pointer to buffer holding the output buffer
 *  @param [in]  pScratch      : Pointer to the scratch buffer
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 */
template <typename dataType, typename trigType>
DSPLIB_STATUS DSPLIB_sampleAndHold_interleavedTrig_exec_ci(DSPLIB_kernelHandle handle,
                                                           void *restrict pIn,
                                                           void *restrict pTrig,
                                                           void *restrict pOut,
                                                           void *restrict pScratch);

/*!
 *  @brief This function is the main execution function for the natural
 *         C implementation of the kernel. The function declaration conforms to the
 *         declaration of @ref DSPLIB_sampleAndHold_exec.
 *
 *  @param [in]  handle        : Active handle to the kernel
 *  @param [in]  pIn           : Pointer to buffer holding the input buffer
 *  @param [in]  pTrig         : Pointer to buffer holding the trigger buffer
 *  @param [out] pOut          : Pointer to buffer holding the output buffer
 *  @param [in]  pScratch      : Pointer to the scratch buffer
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 */
template <typename dataType, typename trigType>
extern DSPLIB_STATUS DSPLIB_sampleAndHold_exec_cn(DSPLIB_kernelHandle handle,
                                                  void *restrict pIn,
                                                  void *restrict pTrig,
                                                  void *restrict pOut,
                                                  void *restrict pScratch);

/*!
 * @brief Structure that is reserved for internal use by the kernel
 */
typedef struct {
   /** @brief Function pointer to point to the right execution variant between
    *         @ref DSPLIB_sampleAndHold_exec_cn and the
    *         DSPLIB_sampleAndHold_exec_ci variants.                     */
   pFxnDSPLIB_sampleAndHold_exec execute;
   /** @brief Number of vectors to be processed per row */
   uint32_t nVecs;
   /** @brief Trigger step in elements from one channel row to the next, 0 for a trigger shared by all channels */
   int32_t trigChStep;
   /** @brief Number of samples per channel */
   uint32_t blockSize;
   /** @brief Number of channels */
   uint32_t numChannels;
   /** @brief Number of trigger samples, 1 or blockSize */
   uint32_t trigBlockSize;
   /** @brief Number of trigger channels, 1 or numChannels */
   uint32_t trigChannels;
   /** @brief Size in bytes of one input and output element */
   uint32_t dataSize;
   /** @brief Data type of input and output, refer to @ref DSPLIB_data_type_e */
   uint32_t dataType;
   /** @brief Layout of input, trigger and output, see @ref DSPLIB_sampleAndHold_InitArgs */
   uint8_t isInterleave;
   /** @brief 1 when a non-interleaved per-sample trigger runs on the interleaved loop through the scratch buffer */
   uint8_t isTransposed;
   /** @brief Stride between consecutive input rows (in elements, not bytes) */
   int32_t strideIn;
   /** @brief Stride between consecutive trigger rows (in elements, not bytes) */
   int32_t strideTrig;
   /** @brief Stride between consecutive output rows (in elements, not bytes) */
   int32_t strideOut;
   /** @brief Buffer to save SE & SA configuration parameters */
   uint8_t bufPblock[DSPLIB_SAMPLEANDHOLD_IXX_IXX_OXX_PBLOCK_SIZE];
   /** @brief Privargs of the matTrans kernel transposing the input into the scratch buffer (transposed path) */
   DSPLIB_matTrans_PrivArgs matTransInArgs;
   /** @brief Privargs of the matTrans kernel transposing the trigger into the scratch buffer (transposed path) */
   DSPLIB_matTrans_PrivArgs matTransTrigArgs;
   /** @brief Privargs of the matTrans kernel transposing the scratch buffer into the output (transposed path) */
   DSPLIB_matTrans_PrivArgs matTransOutArgs;
   /** @brief Gather control picking every byte of the last data lane, for the per-sample carry */
   uint8_t maskLast[DSPLIB_BYTE_WIDTH];
   /** @brief Held value per channel, packed as the data type and kept from one exec call to the next. Stored in
    *         the handle after this structure, sized at 8 bytes per channel to fit every data type. */
   uint64_t *heldValues;
} DSPLIB_sampleAndHold_PrivArgs;

#endif /* DSPLIB_SAMPLEANDHOLD_IXX_IXX_OXX_PRIV_H_ */
