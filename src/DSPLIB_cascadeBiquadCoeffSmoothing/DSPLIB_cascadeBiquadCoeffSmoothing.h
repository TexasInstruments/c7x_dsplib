// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_H_
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_H_

#include "../common/DSPLIB_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup DSPLIB_cascadeBiquadCoeffSmoothing DSPLIB_cascadeBiquadCoeffSmoothing
 *
 * @brief Kernel that smooths the coefficient updates of a cascade of biquad
 *        filters, one block at a time
 *
 * @details
 *          The kernel owns the coefficients that a biquad cascade filters with.
 *          The application hands it new direct-form coefficients with
 *          @ref DSPLIB_cascadeBiquadCoeffSmoothing_set and calls
 *          @ref DSPLIB_cascadeBiquadCoeffSmoothing_exec once per block, before
 *          the filtering kernel runs on that block. While a ramp runs, exec
 *          writes the coefficients of the next point on the ramp into the
 *          coefficient buffer of the filtering kernel. The filtering kernel is
 *          not changed and does not know about smoothing.
 *
 *          The ramp is linear in a set of five parameters per stage,
 *          @f$[k, g_1, g_2, G_{aa}, r]@f$, where
 *          @f$k = b_0@f$, @f$g_1 = H(z{=}1)@f$, @f$g_2 = H(z{=}{-}1)@f$ are the
 *          gain at the edges of the response and
 *          @f$G_{aa} = -a_1/2@f$, @f$r = \mathrm{sign}(G_{ab})\sqrt{|G_{ab}|}@f$,
 *          @f$G_{ab} = a_1^2/4 - a_2@f$ describe the poles. A real or complex
 *          pole pair then moves on straight lines, and the edges of the
 *          response slide linearly (A. Kalinichenko, "Smooth and safe
 *          parameter interpolation of biquadratic filters in audio
 *          applications", DAFx-06). Against interpolating the coefficients
 *          directly, an intermediate filter stays between the stable end
 *          filters, its gain does not rise above both end points, and a
 *          pole near @f$z = 1@f$ does not leave the unit circle when
 *          coefficients are rounded to single precision.
 *
 *          The progress of a ramp falls linearly from 1 to 0 by
 *          smoothingCoeff per block, so a ramp lasts @f$\lceil 1/c \rceil@f$
 *          blocks and ends exactly on the target. A larger smoothingCoeff is a
 *          faster ramp. Each block rebuilds the coefficients of every stage
 *          from the interpolated parameters, with no divide and no square
 *          root. The divides and the square root run once per stage in
 *          @ref DSPLIB_cascadeBiquadCoeffSmoothing_set.
 *
 *          The first set, and every set when smoothingCoeff = 1, takes effect
 *          at once. The handle holds a flag that records whether the first
 *          set has run, and exec does nothing until it has. A set while a ramp
 *          runs starts the new ramp from the coefficients in use. When a ramp
 *          ends the coefficients are exactly those a single set without
 *          smoothing would have produced.
 *
 *          Output formats (@ref DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs):
 *          - DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_HP: [Fb, Gaa, Gab, K, Fa],
 *            the coefficients of @ref DSPLIB_cascadeBiquadHighPrecision
 *          - DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_DF: [b0, b1, b2, a1, a2],
 *            the coefficients of the single precision direct form filters of
 *            @ref DSPLIB_cascadeBiquad
 *
 *          Limit of the DF output: a filter with poles within about 1e-7 of
 *          @f$z = 1@f$ (cutoffs below a few Hz) can have an intermediate point
 *          whose single precision a1 and a2 put a pole on the unit circle. The
 *          HP output has no such limit, because Gaa and Gab are interpolated
 *          directly. The tests use DF cutoffs of 10 Hz and above.
 *
 *          Both outputs are rows of the layout [numStages * 5][pitch], row
 *          (stage * 5) + c holding coefficient c of the stage for every
 *          coefficient set. The layout with the coefficients of one channel
 *          together ([channel][stage * 5]) and the TIF form of
 *          @ref DSPLIB_cascadeBiquad are not supported.
 *
 * @par Coefficient requirements
 *          The kernel does not check the coefficients passed to set. The
 *          application is responsible for valid ones: every stage normalized
 *          (a0 = 1), finite, and with both poles strictly inside the unit
 *          circle, @f$|a_2| < 1@f$ and @f$|a_1| < 1 + a_2@f$. The ramp keeps
 *          the intermediate filters stable only between stable end filters.
 *          With the HP output the poles must also stay inside after Gaa and
 *          Gab are rounded to single precision, which fails for a real pole
 *          within about 3e-8 of @f$z = 1@f$. Examples of invalid stages
 *          [b0, b1, b2, a1, a2]:
 *          - [1, NaN, 1, -1, 0.5]: a coefficient is not finite
 *          - [1, 0, 0, -2, 1]: double pole at @f$z = 1@f$ (an integrator)
 *          - [1, 0, 0, 1.5, 0.5]: pole at @f$z = -1@f$
 *          - [1, 0, 0, -1.5, 0.4]: real pole at 1.153
 *          - [1, 0, 0, -1, 1.2]: complex poles at radius 1.095
 *          - [1, 0, 0, -3.6, 1.8]: a0 = 2 not divided out
 *          - [1, 0, 0, -1, 1e-9]: valid for the DF output, but with the HP
 *            output its pole at 1 - 1e-9 rounds onto @f$z = 1@f$
 *
 * @par Data flow
 *          Every buffer is 2D with one row per coefficient (row (stage * 5) + c)
 *          and one column per coefficient set. Three formats are used:
 *          direct form [b0, b1, b2, a1, a2], high precision
 *          [Fb, Gaa, Gab, K, Fa], and the interpolated parameters
 *          [k, g1, g2, Gaa, r]. The figures use the same colour for each.
 *          @image html DSPLIB_cascadeBiquadCoeffSmoothing_data_flow.svg "Data flow of set and exec"
 *
 * @par Direct-form coefficients passed to set
 *          pRawCoeff is always direct form, for both output formats:
 *          [numStages * 5][numSets] with a packed row pitch of numSets
 *          elements, so coefficient c of stage i of set j is
 *          pRawCoeff[((i * 5) + c) * numSets + j].
 *          @image html DSPLIB_cascadeBiquadCoeffSmoothing_raw_coeff_layout.svg "Direct-form coefficient array layout"
 *
 * @par State buffer
 *          Allocated from @ref DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc and
 *          owned by the kernel. Sections 0 and 1 hold the start and target
 *          parameters, section 2 the target in the output format, which the
 *          last step of a ramp copies to pOut.
 *          @image html DSPLIB_cascadeBiquadCoeffSmoothing_state_layout.svg "State buffer layout"
 *
 * @par Output coefficient buffer
 *          pOut is the coefficient buffer of the filtering kernel, described
 *          by bufParamsOut. The kernel writes columns 0 to numSets - 1 of the
 *          first numStages * 5 rows, in the format selected by outFormat.
 *          @image html DSPLIB_cascadeBiquadCoeffSmoothing_out_layout.svg "Output coefficient buffer layout"
 */
/**@{**/

/**
 * @brief Number of coefficients, raw and output, per biquad stage
 */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_COEFS (5)

/**
 * @brief Number of sections of the state buffer, see
 *        @ref DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc
 */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_STATE_SECTIONS (3U)

/**
 * @brief Output format HP: [Fb, Gaa, Gab, K, Fa] per stage
 */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_HP (0U)

/**
 * @brief Output format DF: [b0, b1, b2, a1, a2] per stage
 */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_DF (1U)

/**
 * @brief Smallest per block smoothing coefficient. A ramp of more than 1e9
 *        blocks cannot be told apart from a ramp that never ends.
 */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_MIN_SMOOTHING_COEFF (1.0e-9f)

/**
 * @brief Structure containing the parameters to initialize the kernel
 */
typedef struct {
   /** @brief Variant of the function refer to @ref DSPLIB_FUNCTION_STYLE     */
   int8_t funcStyle;
   /** @brief Number of biquad stages                                         */
   uint32_t numStages;
   /** @brief Number of channels                                              */
   uint32_t numChannels;
   /** @brief Flag to enable per channel coefficients:
    *         0 => one coefficient set for all channels
    *         1 => one coefficient set per channel                            */
   uint32_t enableNChCoeffs;
   /** @brief Output format, @ref DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_HP
    *         or @ref DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_DF            */
   uint32_t outFormat;
   /** @brief Progress taken off a ramp per exec call, in
    *         [@ref DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_MIN_SMOOTHING_COEFF, 1], see
    *         @ref DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff. 1 applies
    *         every set at once.                                              */
   DSPLIB_F32 smoothingCoeff;
} DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs;

/**
 *  @brief        This is a query function to calculate the size of internal
 *                handle
 *  @param [in]   pKerInitArgs  : Pointer to structure holding init parameters
 *  @return       Size of the buffer in bytes
 *  @remarks      Application is expected to allocate buffer of the requested
 *                size and provide it as input to other functions requiring it.
 */
int32_t DSPLIB_cascadeBiquadCoeffSmoothing_getHandleSize(const DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs *pKerInitArgs);

/**
 * @brief Get the descriptor of the state buffer.
 *
 * @details The buffer holds @ref DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_STATE_SECTIONS
 *          sections of numStages * 5 rows each, row (stage * 5) + c of a section
 *          holding parameter c of the stage for every coefficient set,
 *          dim_x = numSets, where numSets is numChannels when
 *          enableNChCoeffs = 1 and 1 otherwise:
 *          - section 0: start parameters of the running ramp
 *          - section 1: target parameters
 *          - section 2: target coefficients in the output format
 *
 *          With enableNChCoeffs = 1, stride_y is rounded up to a whole vector
 *          so that every row starts vector aligned within the buffer. The
 *          buffer is owned by the kernel between init and the last exec; the
 *          application only allocates it. It may be placed in a larger
 *          buffer, for instance behind the coefficients of the filtering
 *          kernel.
 *
 * @param [in]     dataType        : Type of the data in the buffer. Supported
 *                                   data types are:
 *                                   - DSPLIB_FLOAT32
 * @param [in]     numStages       : Number of cascade stages
 * @param [in]     numChannels     : Number of channels
 * @param [in]     enableNChCoeffs : Flag to enable per channel coefficients
 * @param [in,out] pBufParamsState : Pointer to the buffer descriptor
 *
 * @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *
 * @remarks DSPLIB_ERR_INVALID_DIMENSION is returned when stride_y would not fit in 31 bits
 *          or the buffer would hold more than 2^32 - 1 elements.
 */
DSPLIB_STATUS DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc(uint32_t              dataType,
                                                                    uint32_t              numStages,
                                                                    uint32_t              numChannels,
                                                                    uint32_t              enableNChCoeffs,
                                                                    DSPLIB_bufParams2D_t *pBufParamsState);

/**
 * @brief Compute the per block smoothing coefficient of a ramp.
 *
 * @details The ramp lasts N = max(1, ceil(rampTimeMs * 1e-3 * sampleRate / blockSize))
 *          blocks and the coefficient is 1 / N, rounded up so that N blocks reach
 *          the target. A ramp time of 0 gives 1, which applies sets at once.
 *          Example: a cutoff change from fcOld to fcNew with a 20 ms ramp at
 *          48 kHz and blocks of 32 samples takes N = 30 blocks (c = 1/30),
 *          whatever the two cutoffs are, because the ramp time is set by c and
 *          not by the size of the change.
 *
 * @param [in]  rampTimeMs      : Duration of a ramp in milliseconds, 0 or more
 * @param [in]  sampleRate      : Sample rate in Hz, more than 0
 * @param [in]  blockSize       : Samples per exec call of the filtering kernel, 1 or more
 * @param [out] pSmoothingCoeff : Pointer to the coefficient
 *
 * @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *
 * @remarks DSPLIB_ERR_INVALID_VALUE is returned when the ramp would be longer than the
 *          smallest coefficient allows.
 */
DSPLIB_STATUS DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff(DSPLIB_F32  rampTimeMs,
                                                                    DSPLIB_F32  sampleRate,
                                                                    uint32_t    blockSize,
                                                                    DSPLIB_F32 *pSmoothingCoeff);

/**
 *  @brief       This function should be called before the
 *               @ref DSPLIB_cascadeBiquadCoeffSmoothing_init function.
 *               It checks the validity of the parameters and buffer descriptors.
 *
 *  @param [in]  handle           : Active handle to the kernel
 *  @param [in]  bufParamsState   : Descriptor of the state buffer, see
 *                                  @ref DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc
 *  @param [in]  bufParamsOut     : Descriptor of the output coefficient buffer of the filtering
 *                                  kernel: dim_x >= numSets, dim_y >= numStages * 5, the row
 *                                  stride a multiple of 4 bytes
 *  @param [in]  pKerInitArgs     : Pointer to the structure holding init parameters
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 */
DSPLIB_STATUS
DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams(DSPLIB_kernelHandle                                handle,
                                                    const DSPLIB_bufParams2D_t                        *bufParamsState,
                                                    const DSPLIB_bufParams2D_t                        *bufParamsOut,
                                                    const DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs *pKerInitArgs);

/**
 *  @brief       This function initializes the kernel and resets the state: no coefficients
 *               are loaded, no ramp runs.
 *
 *  @param [in]  handle           : Active handle to the kernel
 *  @param [in]  bufParamsState   : Descriptor of the state buffer
 *  @param [in]  bufParamsOut     : Descriptor of the output coefficient buffer
 *  @param [in]  pKerInitArgs     : Pointer to the structure holding init parameters
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *
 *  @remarks     The application calls @ref DSPLIB_cascadeBiquadCoeffSmoothing_init_checkParams
 *               before this function.
 */
DSPLIB_STATUS DSPLIB_cascadeBiquadCoeffSmoothing_init(DSPLIB_kernelHandle                                handle,
                                                      const DSPLIB_bufParams2D_t                        *bufParamsState,
                                                      const DSPLIB_bufParams2D_t                        *bufParamsOut,
                                                      const DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs *pKerInitArgs);

/**
 *  @brief       This function loads new direct-form coefficients. The first call, and every
 *               call when smoothingCoeff = 1, writes them to pOut at once. Later calls start
 *               a ramp from the coefficients in use, and exec moves pOut along it.
 *
 *  @param [in]     handle     : Active handle to the kernel
 *  @param [in]     pRawCoeff  : Direct-form coefficients [b0, b1, b2, a1, a2], [numStages * 5][numSets]
 *  @param [in,out] pState     : Pointer to the state buffer
 *  @param [out]    pOut       : Pointer to the coefficient buffer of the filtering kernel
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *
 *  @remarks     The coefficients are not checked, see Coefficient requirements in the kernel
 *               description. An invalid stage is passed on: a set without a ramp writes it to
 *               pOut as is, and a ramp towards it gives intermediate coefficients that are
 *               unstable or NaN. A pole at z = 1 or z = -1 makes g1 or g2 infinite, so every
 *               step of the ramp before the last is NaN. pRawCoeff, pState and pOut must not
 *               overlap.
 */
DSPLIB_STATUS DSPLIB_cascadeBiquadCoeffSmoothing_set(DSPLIB_kernelHandle handle,
                                                     const void *restrict pRawCoeff,
                                                     void *restrict pState,
                                                     void *restrict pOut);

/**
 *  @brief       This function checks the arguments of
 *               @ref DSPLIB_cascadeBiquadCoeffSmoothing_exec.
 *
 *  @param [in]  handle : Active handle to the kernel
 *  @param [in]  pState : Pointer to the state buffer
 *  @param [in]  pOut   : Pointer to the coefficient buffer of the filtering kernel
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 */
DSPLIB_STATUS DSPLIB_cascadeBiquadCoeffSmoothing_exec_checkParams(DSPLIB_kernelHandle handle,
                                                                  const void *restrict pState,
                                                                  const void *restrict pOut);

/**
 *  @brief       This function moves the coefficients one block along the running ramp. Call
 *               it once per block, before the filtering kernel runs on the block. It does
 *               nothing before the first set or when no ramp runs.
 *
 *  @param [in]     handle : Active handle to the kernel
 *  @param [in,out] pState : Pointer to the state buffer
 *  @param [out]    pOut   : Pointer to the coefficient buffer of the filtering kernel
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *
 *  @par Performance Considerations:
 *    For best performance, the state and coefficient buffers are expected to be in L2 memory.
 *
 *  @remarks     Before calling this function, application is expected to call
 *               @ref DSPLIB_cascadeBiquadCoeffSmoothing_init and
 *               @ref DSPLIB_cascadeBiquadCoeffSmoothing_exec_checkParams functions.
 */
DSPLIB_STATUS DSPLIB_cascadeBiquadCoeffSmoothing_exec(DSPLIB_kernelHandle handle,
                                                      void *restrict pState,
                                                      void *restrict pOut);

/**
 *  @brief       This function tells whether a ramp is running, that is whether the next
 *               @ref DSPLIB_cascadeBiquadCoeffSmoothing_exec call has coefficients to write.
 *
 *  @param [in]  handle :  Active handle to the kernel
 *
 *  @return      1 after a @ref DSPLIB_cascadeBiquadCoeffSmoothing_set that starts a ramp, until
 *               the exec call that writes the last step; 0 otherwise, including before the
 *               first set and after a set that loads at once.
 *
 *  @remarks     A caller that runs exec on every block can skip the call while this is 0.
 */
uint32_t DSPLIB_cascadeBiquadCoeffSmoothing_isRamping(DSPLIB_kernelHandle handle);

/**
 *  @brief       This is a utility function that gives an estimate of the cycles
 *               consumed for the kernel execution.
 *
 *  @param [in]  handle         :  Active handle to the kernel
 *  @param [in]  bufParamsState :  Descriptor of the state buffer
 *  @param [in]  bufParamsOut   :  Descriptor of the output coefficient buffer
 *  @param [out] archCycles     :  Cycles estimated for the compute, startup and teardown
 *  @param [out] estCycles      :  Cycles estimated for the compute, startup, teardown
 *                                 and any associated overhead
 *
 *  @remarks     The estimate is for the next exec call of the optimized implementation, from
 *               the state in the handle: a step of the running ramp, the last step of a ramp
 *               (the copy of the target), or the test of the call with no ramp running or
 *               nothing loaded. The figures come from the C7504 schedule and are calibrated
 *               on Loki, the call overhead of the test driver included; C7524 runs within
 *               about 1.5 % of them. The buffer descriptors are not read and may be NULL.
 *               estCycles is equal to archCycles.
 */
void DSPLIB_cascadeBiquadCoeffSmoothing_perfEst(DSPLIB_kernelHandle         handle,
                                                const DSPLIB_bufParams2D_t *bufParamsState,
                                                const DSPLIB_bufParams2D_t *bufParamsOut,
                                                uint64_t                   *archCycles,
                                                uint64_t                   *estCycles);

/**@}*/

#ifdef __cplusplus
}
#endif

#endif /* DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_H_ */
