// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PRIV_H_
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PRIV_H_

#include "../common/DSPLIB_biquadCoeffUtils.h"
#include "../common/DSPLIB_utility.h"
#include "DSPLIB_cascadeBiquadHighPrecision.h"

/**
 * @defgroup DSPLIB_CBHP_IDX_HP Indices of the high precision coefficients within a stage
 * @{
 */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_FB (0)  /**< Index of Fb, input to state b */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_GAA (1) /**< Index of Gaa, state a/b feedback */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_GAB (2) /**< Index of Gab, state a to state b */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_K (3)   /**< Index of K, input to output */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_FA (4)  /**< Index of Fa, input to state a */
/** @} */

/**
 * @defgroup DSPLIB_CBHP_IDX_DF Indices of the direct-form coefficients within a stage
 * @{
 */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_B0 (0) /**< Index of b0 */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_B1 (1) /**< Index of b1 */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_B2 (2) /**< Index of b2 */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_A1 (3) /**< Index of a1 */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_IDX_A2 (4) /**< Index of a2 */
/** @} */

/**
 * @brief Largest number of stages the optimized implementation filters
 *        together in one pass over a block of a channel group
 *
 * @details A pass of 3 stages holds 15 coefficient and 6 state vectors in
 *          registers and runs one sample per iteration, 11 cycles per sample
 *          (11-cycle state recurrence). A pass of 1 or 2 stages runs two
 *          samples per iteration with alternating state registers, 8 cycles
 *          per sample. The stages left after the passes of 4 stages (0, 1, 2,
 *          3 or 5) run in at most one pass of 3 stages, followed by at most
 *          one pass of 2 or 1 stage.
 */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP (3U)

/**
 * @brief Number of stages of a pass of 2 stages, also the smallest pass that has a second stage
 */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_PAIR (2U)

/**
 * @defgroup Offsets of the SE/SA templates in the parameter block
 * @{
 */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SE_ROWS_OFFSET                                                            \
   (0U * SE_PARAM_SIZE)                                                         /**< SE, stages of the channel groups */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SE_IN_OFFSET (1U * SE_PARAM_SIZE)  /**< SE1, samples of a channel group */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SA_OUT_OFFSET (2U * SE_PARAM_SIZE) /**< SA0, output of every pass */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SA_EVEN_OFFSET (3U * SE_PARAM_SIZE) /**< SA0, even groups of the pairs */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SA_ODD_OFFSET (4U * SE_PARAM_SIZE)  /**< SA1, odd groups of the pairs */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SE_QUAD_OFFSET                                                            \
   (5U * SE_PARAM_SIZE) /**< SE0/SE1, coefficients of 4 stages */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SE_REST_OFFSET                                                            \
   (6U * SE_PARAM_SIZE) /**< SE0, stages after the 4-stage passes */
/** @} */

/**
 * @brief Size in bytes of the parameter block holding the SE/SA templates
 */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PBLOCK_SIZE (7U * SE_PARAM_SIZE)

/**
 * @brief Alignment in bytes of the handle of the embedded
 *        @ref DSPLIB_cascadeBiquadCoeffSmoothing instance, which follows the
 *        private arguments in the handle
 */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SMOOTH_HANDLE_ALIGN (64U)

/**
 * @brief Pass structure of the optimized implementation for a cascade of
 *        numStages stages.
 *
 * @details Passes of 4 stages with the coefficients streamed every sample
 *          first, then at most one pass of
 *          @ref DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP stages,
 *          then at most one pass of 2 or 1 stage. A remainder of 1 stage after
 *          the passes of 4 stages is filtered with the last of them as 3 + 2
 *          (19 cycles per sample instead of 13 + 8), so the passes of 4
 *          stages leave 0, 1 (only when numStages = 1), 2, 3 or 5 stages. Used
 *          by @ref DSPLIB_cascadeBiquadHighPrecision_init_ci and
 *          @ref DSPLIB_cascadeBiquadHighPrecision_perfEst, so that the estimate
 *          follows the passes exec runs.
 *
 * @param [in]  numStages       : Number of stages of the cascade
 * @param [out] pNumQuadPasses  : Number of passes of 4 stages
 * @param [out] pNumStageGroups : Number of passes of 3 stages, 0 or 1
 * @param [out] pStage2Cnt      : Number of passes of 2 stages, 0 or 1
 * @param [out] pStage1Cnt      : Number of passes of 1 stage, 0 or 1
 */
void DSPLIB_cascadeBiquadHighPrecision_splitPasses(uint32_t  numStages,
                                                   uint32_t *pNumQuadPasses,
                                                   uint32_t *pNumStageGroups,
                                                   uint32_t *pStage2Cnt,
                                                   uint32_t *pStage1Cnt);

/**
 * @brief Function pointer type of the execution variants
 */
typedef DSPLIB_STATUS (*pFxnDSPLIB_cascadeBiquadHighPrecision_exec)(DSPLIB_kernelHandle handle,
                                                                    void *restrict pIn,
                                                                    void *restrict pFilterCoeff,
                                                                    void *restrict pFilterVar,
                                                                    void *restrict pOut);

/**
 * @brief Structure that is reserved for internal use by the kernel
 */
typedef struct {
   /** @brief Structure holding initialization parameters                 */
   DSPLIB_cascadeBiquadHighPrecision_InitArgs initArgs;
   /** @brief Function pointer to point to the right execution variant    */
   pFxnDSPLIB_cascadeBiquadHighPrecision_exec execute;
   /** @brief Pitch of input buffer in elements                           */
   uint32_t dataBufferInPitch;
   /** @brief Pitch of output buffer in elements                          */
   uint32_t dataBufferOutPitch;
   /** @brief Pitch of filter state variable buffer in elements           */
   uint32_t filterVarPitch;
   /** @brief Number of coefficient sets, numChannels or 1                */
   uint32_t numCoeffSets;
   /** @brief Pitch of filter coefficient buffer rows in elements         */
   uint32_t coeffPitch;
   /** @brief Offset in elements of the state buffer of the smoothing
    *         instance in the coefficient buffer, behind the high precision
    *         rows                                                        */
   uint32_t smoothStateOffset;
   /** @brief 1 while a coefficient ramp of the smoothing instance runs,
    *         set by @ref DSPLIB_cascadeBiquadHighPrecision_set and cleared
    *         by the exec call that writes the last step                  */
   uint32_t rampActive;
   /** @brief Number of channel groups of one vector of channels each     */
   uint32_t numChannelGroups;
   /** @brief Number of passes of
    *         @ref DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP stages */
   uint32_t numStageGroups;
   /** @brief Number of passes of 4 stages with the coefficients streamed
    *         every sample, filtered before the other passes              */
   uint32_t numQuadPasses;
   /** @brief Number of pairs of channel groups filtered together with
    *         shared coefficients, the first 2 * numGroupPairs channel
    *         groups; the other channel groups are filtered one at a time  */
   uint32_t numGroupPairs;
   /** @brief Number of passes of 2 stages that follow, 0 or 1            */
   uint32_t stage2Cnt;
   /** @brief Number of passes of 1 stage that follow, 0 or 1             */
   uint32_t stage1Cnt;
   /** @brief SE/SA templates prepared by
    *         @ref DSPLIB_cascadeBiquadHighPrecision_init_ci and used by
    *         @ref DSPLIB_cascadeBiquadHighPrecision_exec_ci              */
   uint8_t bufPblock[DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PBLOCK_SIZE];
} DSPLIB_cascadeBiquadHighPrecision_PrivArgs;

/**
 * @brief Offset in bytes of the handle of the smoothing instance within the
 *        handle: the private arguments rounded up to
 *        @ref DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SMOOTH_HANDLE_ALIGN
 */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SMOOTH_HANDLE_OFFSET                                                      \
   (((((uint32_t) sizeof(DSPLIB_cascadeBiquadHighPrecision_PrivArgs) +                                                 \
       DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SMOOTH_HANDLE_ALIGN) -                                                     \
      1U) /                                                                                                            \
     DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SMOOTH_HANDLE_ALIGN) *                                                       \
    DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_SMOOTH_HANDLE_ALIGN)

/**
 * @brief Handle of the smoothing instance, which follows the private arguments
 *        in the handle of the kernel
 *
 * @param [in] handle : Active handle to the kernel
 *
 * @return Handle of the @ref DSPLIB_cascadeBiquadCoeffSmoothing instance
 */
DSPLIB_kernelHandle DSPLIB_cascadeBiquadHighPrecision_smoothHandle(DSPLIB_kernelHandle handle);

/**
 * @brief One step of the coefficient ramp before a block is filtered: the exec
 *        call of the smoothing instance, which writes the high precision rows
 *        of the coefficient buffer, then the refresh of rampActive. The
 *        callers test rampActive first, so that a block with no ramp running
 *        makes no call.
 *
 * @param [in]     handle       : Active handle to the kernel
 * @param [in,out] pFilterCoeff : Pointer to the filter coefficient buffer
 */
void DSPLIB_cascadeBiquadHighPrecision_smoothStep(DSPLIB_kernelHandle handle, DSPLIB_F32 *pFilterCoeff);

/**
 *  @brief This function is the initialization function for the natural C
 *         implementation of the kernel. The function declaration conforms to
 *         the declaration of @ref DSPLIB_cascadeBiquadHighPrecision_init.
 *
 *  @param [in]  handle                :  Active handle to the kernel
 *  @param [in]  bufParamsIn           :  Pointer to the structure containing dimensional
 *                                        information of input buffer
 *  @param [in]  bufParamsFilterCoeff  :  Pointer to the structure containing dimensional
 *                                        information of filter coefficient buffer
 *  @param [in]  bufParamsFilterVar    :  Pointer to the structure containing dimensional
 *                                        information of filter state variable buffer
 *  @param [in]  bufParamsOut          :  Pointer to the structure containing dimensional
 *                                        information of output buffer
 *  @param [in]  pKerInitArgs          :  Pointer to the structure holding init parameters
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 */
DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_init_cn(DSPLIB_kernelHandle         handle,
                                                        const DSPLIB_bufParams2D_t *bufParamsIn,
                                                        const DSPLIB_bufParams2D_t *bufParamsFilterCoeff,
                                                        const DSPLIB_bufParams2D_t *bufParamsFilterVar,
                                                        const DSPLIB_bufParams2D_t *bufParamsOut,
                                                        const DSPLIB_cascadeBiquadHighPrecision_InitArgs *pKerInitArgs);

/**
 *  @brief This function is the main execution function for the natural C
 *         implementation of the kernel. The function declaration conforms to
 *         the declaration of @ref DSPLIB_cascadeBiquadHighPrecision_exec.
 *
 *  @param [in]     handle       : Active handle to the kernel
 *  @param [in]     pIn          : Pointer to buffer holding the input data
 *  @param [in,out] pFilterCoeff : Pointer to buffer holding the filter coefficient data
 *  @param [in,out] pFilterVar   : Pointer to buffer holding the filter state variable data
 *  @param [out]    pOut         : Pointer to buffer holding the output data
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 */
extern DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_exec_cn(DSPLIB_kernelHandle handle,
                                                               void *restrict pIn,
                                                               void *restrict pFilterCoeff,
                                                               void *restrict pFilterVar,
                                                               void *restrict pOut);

/**
 *  @brief This function is the initialization function for the C7x
 *         implementation of the kernel. The function declaration conforms to
 *         the declaration of @ref DSPLIB_cascadeBiquadHighPrecision_init.
 *
 *  @details Picks the pass structure and the coefficient source from
 *           numChannels, numStages and enableNChCoeffs, and builds
 *           every SE/SA template used by
 *           @ref DSPLIB_cascadeBiquadHighPrecision_exec_ci into the bufPblock
 *           array of the handle.
 *
 *  @param [in]  handle                :  Active handle to the kernel
 *  @param [in]  bufParamsIn           :  Pointer to the structure containing dimensional
 *                                        information of input buffer
 *  @param [in]  bufParamsFilterCoeff  :  Pointer to the structure containing dimensional
 *                                        information of filter coefficient buffer
 *  @param [in]  bufParamsFilterVar    :  Pointer to the structure containing dimensional
 *                                        information of filter state variable buffer
 *  @param [in]  bufParamsOut          :  Pointer to the structure containing dimensional
 *                                        information of output buffer
 *  @param [in]  pKerInitArgs          :  Pointer to the structure holding init parameters
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 */
extern DSPLIB_STATUS
DSPLIB_cascadeBiquadHighPrecision_init_ci(DSPLIB_kernelHandle                               handle,
                                          const DSPLIB_bufParams2D_t                       *bufParamsIn,
                                          const DSPLIB_bufParams2D_t                       *bufParamsFilterCoeff,
                                          const DSPLIB_bufParams2D_t                       *bufParamsFilterVar,
                                          const DSPLIB_bufParams2D_t                       *bufParamsOut,
                                          const DSPLIB_cascadeBiquadHighPrecision_InitArgs *pKerInitArgs);

/**
 *  @brief This function is the main execution function for the C7x
 *         implementation of the kernel. The function declaration conforms to
 *         the declaration of @ref DSPLIB_cascadeBiquadHighPrecision_exec.
 *
 *  @details Channels are mapped onto the vector lanes. The ramp step of the
 *           smoothing instance runs first. Every channel group is filtered first in passes of
 *           4 stages, with the stage states in registers and the coefficients
 *           streamed from SE0 and SE1 for every sample, then in at most one
 *           pass of @ref DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_STAGES_PER_GROUP
 *           stages and one pass of 2 or 1 stage, with the coefficients and
 *           stage states held in registers across the block.
 *
 *  @param [in]     handle       : Active handle to the kernel
 *  @param [in]     pIn          : Pointer to buffer holding the input data
 *  @param [in,out] pFilterCoeff : Pointer to buffer holding the filter coefficient data
 *  @param [in,out] pFilterVar   : Pointer to buffer holding the filter state variable data
 *  @param [out]    pOut         : Pointer to buffer holding the output data
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 */
extern DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_exec_ci(DSPLIB_kernelHandle handle,
                                                               void *restrict pIn,
                                                               void *restrict pFilterCoeff,
                                                               void *restrict pFilterVar,
                                                               void *restrict pOut);

/**
 *  @brief Execution variant of the C7x implementation for shared coefficients
 *         over at least two channel groups, chosen by
 *         @ref DSPLIB_cascadeBiquadHighPrecision_init_ci. The function
 *         declaration conforms to the declaration of
 *         @ref DSPLIB_cascadeBiquadHighPrecision_exec.
 *
 *  @details Filters the channel groups two at a time, with the coefficients in
 *           registers, and a last, odd channel group as
 *           @ref DSPLIB_cascadeBiquadHighPrecision_exec_ci does.
 *
 *  @param [in]     handle       : Active handle to the kernel
 *  @param [in]     pIn          : Pointer to buffer holding the input data
 *  @param [in,out] pFilterCoeff : Pointer to buffer holding the filter coefficient data
 *  @param [in,out] pFilterVar   : Pointer to buffer holding the filter state variable data
 *  @param [out]    pOut         : Pointer to buffer holding the output data
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 */
extern DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_execPairs_ci(DSPLIB_kernelHandle handle,
                                                                    void *restrict pIn,
                                                                    void *restrict pFilterCoeff,
                                                                    void *restrict pFilterVar,
                                                                    void *restrict pOut);

#endif /* DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_PRIV_H_ */
