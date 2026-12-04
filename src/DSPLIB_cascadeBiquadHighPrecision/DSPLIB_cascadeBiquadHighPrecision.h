// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_H_
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_H_

#include "../DSPLIB_cascadeBiquadCoeffSmoothing/DSPLIB_cascadeBiquadCoeffSmoothing.h"
#include "../common/DSPLIB_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup DSPLIB_cascadeBiquadHighPrecision DSPLIB_cascadeBiquadHighPrecision
 *
 * @brief Kernel for a multichannel, high precision cascade of biquad
 *        filters with optional coefficient smoothing
 *
 * @details
 *          Each stage of the cascade is realized with the low noise
 *          state-space biquad structure (D. McGrath, "State-Space Biquad
 *          Filters with low noise and improved efficiency for pipelined DSPs",
 *          AES 127th Convention, 2009). For a stage with input @f$x@f$ and
 *          state variables @f$S_a, S_b@f$, every sample is computed as
 *
 *          @f[ y = K x + S_a @f]
 *          @f[ S_a' = F_a x + G_{aa} S_a + S_b @f]
 *          @f[ S_b' = F_b x + G_{ab} S_a + G_{aa} S_b @f]
 *
 *          The high precision coefficients are derived from the direct-form
 *          coefficients @f$[b_0, b_1, b_2, a_1, a_2]@f$ (the transfer function
 *          coefficients, the same for direct form 1 and 2; the kernel does not
 *          use either structure) by
 *          @ref DSPLIB_cascadeBiquadHighPrecision_set as
 *
 *          @f[ K = b_0, \quad F_a = b_1 - a_1 b_0, \quad
 *              F_b = \frac{a_1^2 b_0}{2} - \frac{a_1 b_1}{2} + b_2 - a_2 b_0 @f]
 *          @f[ G_{aa} = -\frac{a_1}{2}, \quad G_{ab} = \frac{a_1^2}{4} - a_2 @f]
 *
 *          and are stored per stage in the order
 *          @f$[F_b, G_{aa}, G_{ab}, K, F_a]@f$. The mapping is evaluated in
 *          double precision and rounded once to single precision, because
 *          for poles close to @f$z = 1@f$ the terms of @f$G_{ab}@f$ and
 *          @f$F_b@f$ nearly cancel and a single precision evaluation moves
 *          the poles.
 *
 *          Every stage runs on every block, in every channel. A stage that
 *          should not filter is given the identity coefficients
 *          @f$[1, 0, 0, 0, 0]@f$, for which it passes its input through.
 *
 *          Coefficient updates are smoothed when
 *          @ref DSPLIB_cascadeBiquadHighPrecision_InitArgs::enableSmoothing is 1.
 *          The kernel then runs an instance of
 *          @ref DSPLIB_cascadeBiquadCoeffSmoothing with the high precision
 *          output inside its own handle and coefficient buffer:
 *          @ref DSPLIB_cascadeBiquadHighPrecision_set passes the direct-form
 *          coefficients to it, and every call of
 *          @ref DSPLIB_cascadeBiquadHighPrecision_exec runs one step of its
 *          ramp before the block is filtered. The ramp is linear in the
 *          parameters of each stage and lasts
 *          @f$\lceil 1/c \rceil@f$ blocks, with
 *          @f$c@f$ = @ref DSPLIB_cascadeBiquadHighPrecision_InitArgs::smoothingCoeff;
 *          @ref DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff derives
 *          @f$c@f$ from a ramp time. Every intermediate filter stays stable
 *          between stable end filters, and a ramp ends exactly on the
 *          coefficients a set without smoothing would have loaded. A set that
 *          arrives during a ramp starts the new ramp from the coefficients in
 *          use at that moment. See @ref DSPLIB_cascadeBiquadCoeffSmoothing for
 *          the details. With enableSmoothing = 0 every set takes effect at
 *          once.
 *
 *          The pass of 4 stages loads its input samples through L1D, because
 *          both streaming engines carry the coefficients. Input that is not in
 *          L1D (for example, just written by a DMA) costs about 14 cycles per
 *          64-byte line more than input that is.
 *
 *          The application must clear the state variable buffer before the
 *          first call of @ref DSPLIB_cascadeBiquadHighPrecision_exec.
 *
 *          Typical call sequence:
 *          -# @ref DSPLIB_cascadeBiquadHighPrecision_getHandleSize,
 *             @ref DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc
 *          -# @ref DSPLIB_cascadeBiquadHighPrecision_init_checkParams,
 *             @ref DSPLIB_cascadeBiquadHighPrecision_init
 *          -# @ref DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs to bring the
 *             direct-form coefficients into the layout that set expects (or
 *             write that layout directly)
 *          -# @ref DSPLIB_cascadeBiquadHighPrecision_set to load the initial
 *             filters
 *          -# @ref DSPLIB_cascadeBiquadHighPrecision_exec once per block; call
 *             @ref DSPLIB_cascadeBiquadHighPrecision_set whenever the filters
 *             are retuned
 *
 *          @image html DSPLIB_cascadeBiquadHighPrecision_call_sequence.svg "Call sequence"
 *
 *          @ref DSPLIB_cascadeBiquadHighPrecision_set must be called once
 *          before the first exec call: exec reads the coefficient buffer as
 *          it is and does not check that a set has run. The first call always
 *          takes effect at once, with or without smoothing; later calls ramp
 *          when enableSmoothing = 1.
 *
 *          Calling init again on a handle, for example after the block size
 *          changed, discards the loaded filters: set must be called again
 *          before exec, and it takes effect at once. init does not clear the coefficient or state buffers. Clear the
 *          state buffer if the old state is not wanted.
 *
 * @par Packing the data
 *          All buffers are 2D, described by a DSPLIB_bufParams2D_t with
 *          float data (DSPLIB_FLOAT32). dim_x is the number of elements in a
 *          row, dim_y the number of rows and stride_y the distance between
 *          rows in bytes. stride_y must be a multiple of 4 and at least
 *          dim_x * 4. A buffer holds at most 2^32 - 1 elements (dim_y * stride_y / 4)
 *          and stride_y is at most 2^31 - 1.
 *
 * @par Input and output buffers
 *          The data is channel interleaved: one row per sample, one column per
 *          channel (dim_x = numChannels, dim_y = dataSize). Input and output
 *          use the same stride_y. The two buffers must not overlap, in-place
 *          operation is not supported.
 *          @image html DSPLIB_cascadeBiquadHighPrecision_data_layout.svg "Input and output buffer layout"
 *
 * @par Filter state buffer
 *          dim_x = numChannels and dim_y = 2 * numStages. Row 2 * stage holds
 *          Sa and row 2 * stage + 1 holds Sb of that stage, one column per
 *          channel. The application clears it before the first exec call.
 *          @image html DSPLIB_cascadeBiquadHighPrecision_state_layout.svg "Filter state buffer layout"
 *
 * @par Direct-form coefficients passed to set
 *          pRawCoeff is a plain array of numStages * 5 rows of numSets
 *          elements, [numStages * 5][numSets]: row stage * 5 + c holds
 *          coefficient c of [b0, b1, b2, a1, a2] of that stage (a0 = 1 is
 *          implied), one column per coefficient set. numSets is numChannels
 *          when enableNChCoeffs = 1 and 1 otherwise, so coefficient c of stage
 *          i of channel j is pRawCoeff[((i * 5) + c) * numSets + j]. One row
 *          holds one coefficient of every channel, the layout the optimized
 *          kernel reads one vector of channels at a time. An identity stage is
 *          [1, 0, 0, 0, 0].
 *
 *          Filters designed one channel at a time, [numSets][numStages][5],
 *          are brought into this layout with
 *          @ref DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs. With
 *          enableNChCoeffs = 0 the two layouts are the same.
 *          @image html DSPLIB_cascadeBiquadHighPrecision_raw_coeff_layout.svg "Direct-form coefficient array layout"
 *
 * @par Filter coefficient buffer
 *          The application allocates this buffer from the descriptor returned
 *          by @ref DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc and
 *          passes the same pointer to set and exec. It never writes it
 *          directly. The buffer has dim_x = numSets and one row per
 *          coefficient, in the layout of pRawCoeff: rows [0, numStages * 5)
 *          hold the high precision coefficients the filter uses, row
 *          (stage * 5) + c coefficient c of that stage of every set. With
 *          enableSmoothing = 1 the state buffer of the
 *          @ref DSPLIB_cascadeBiquadCoeffSmoothing instance follows,
 *          @ref DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_NUM_STATE_SECTIONS sections
 *          of numStages * 5 rows: the start and target parameters of the ramp
 *          and the target in high precision form.
 *          @image html DSPLIB_cascadeBiquadHighPrecision_coeff_buffer_layout.svg "Filter coefficient buffer layout"
 *
 * @par Helper for the smoothing coefficient
 *          The per block smoothing coefficient in
 *          @ref DSPLIB_cascadeBiquadHighPrecision_InitArgs is derived from a
 *          ramp time with
 *          @ref DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff, which
 *          the example (examples/DSPLIB_cascadeBiquadHighPrecision) calls
 *          before init. Call it again and re-run init if the block size or
 *          sample rate changes.
 *
 * @ingroup DSPLIB
 */
/**@{**/

/**
 * @brief Number of high precision coefficients per biquad stage
 */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_COEFS (5)

/**
 * @brief Number of direct-form coefficients per biquad stage,
 *        ordered as [b0, b1, b2, a1, a2]
 */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_RAW_COEFS (5)

/**
 * @brief Number of state variables per biquad stage and channel
 */
#define DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS (2)

/**
 * @brief Structure containing the parameters to initialize the kernel
 */
typedef struct {
   /** @brief Variant of the function refer to @ref DSPLIB_FUNCTION_STYLE     */
   int8_t funcStyle;
   /** @brief Number of samples per channel processed by one exec call        */
   uint32_t dataSize;
   /** @brief Number of biquad stages                                         */
   uint32_t numStages;
   /** @brief Number of channels                                              */
   uint32_t numChannels;
   /** @brief Flag to enable per channel filter coefficients:
    *         0 => same coefficients for all channels
    *         1 => different coefficients for each channel                    */
   uint32_t enableNChCoeffs;
   /** @brief Flag to smooth coefficient updates:
    *         0 => every set takes effect at once
    *         1 => sets after the first ramp, see
    *              @ref DSPLIB_cascadeBiquadCoeffSmoothing                    */
   uint32_t enableSmoothing;
   /** @brief Progress taken off a ramp per exec call, used when
    *         enableSmoothing = 1, in
    *         [@ref DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_MIN_SMOOTHING_COEFF, 1], see
    *         @ref DSPLIB_cascadeBiquadCoeffSmoothing_calcSmoothingCoeff. 1 applies
    *         every set at once.                                              */
   DSPLIB_F32 smoothingCoeff;
} DSPLIB_cascadeBiquadHighPrecision_InitArgs;

/**
 *  @brief        This is a query function to calculate the size of internal
 *                handle
 *  @param [in]   pKerInitArgs  : Pointer to structure holding init parameters
 *  @return       Size of the buffer in bytes, including the handle of the
 *                @ref DSPLIB_cascadeBiquadCoeffSmoothing instance when
 *                enableSmoothing = 1
 *  @remarks      Application is expected to allocate buffer of the requested
 *                size and provide it as input to other functions requiring it.
 */
int32_t DSPLIB_cascadeBiquadHighPrecision_getHandleSize(const DSPLIB_cascadeBiquadHighPrecision_InitArgs *pKerInitArgs);

/**
 * @brief Get the descriptor of the filter coefficient buffer.
 *
 * @details A row holds one coefficient of one stage for every coefficient
 *          set, dim_x = numSets, where numSets is numChannels when
 *          enableNChCoeffs = 1 and 1 otherwise. Row (stage * 5) + c of a
 *          section holds coefficient c of that stage.
 *          - Rows [0, numStages * 5): current high precision coefficients
 *            [Fb, Gaa, Gab, K, Fa] used by the filter
 *          - With enableSmoothing = 1, rows [numStages * 5, 4 * numStages * 5):
 *            the state buffer of the @ref DSPLIB_cascadeBiquadCoeffSmoothing
 *            instance, see @ref DSPLIB_cascadeBiquadCoeffSmoothing_getStateBufferDesc
 *
 *          With enableNChCoeffs = 1, stride_y is rounded up to a whole vector
 *          of channels so that every row starts vector aligned within the
 *          buffer. With enableNChCoeffs = 0 a row holds one element.
 *
 *          The buffer is owned by the kernel between
 *          @ref DSPLIB_cascadeBiquadHighPrecision_init and the last
 *          @ref DSPLIB_cascadeBiquadHighPrecision_exec; the application only allocates it.
 *
 * @param [in]     dataType        : Type of the data in the buffer. Supported
 *                                   data types are:
 *                                   - DSPLIB_FLOAT32
 * @param [in]     numStages       : Number of cascade stages
 * @param [in]     numChannels     : Number of channels
 * @param [in]     enableNChCoeffs : Flag to enable per channel filter coefficients
 * @param [in]     enableSmoothing : Flag to smooth coefficient updates, 0 or 1
 * @param [in,out] pBufParamsFilterCoeff : Pointer to the buffer descriptor
 *
 * @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *
 * @remarks DSPLIB_ERR_INVALID_DIMENSION is returned when stride_y would not fit in 31 bits
 *          or the buffer would hold more than 2^32 - 1 elements.
 *
 * @remarks The application is expected to allocate the buffer
 *          using the dimension information in the returned buffer descriptor.
 */
DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc(uint32_t              dataType,
                                                                   uint32_t              numStages,
                                                                   uint32_t              numChannels,
                                                                   uint32_t              enableNChCoeffs,
                                                                   uint32_t              enableSmoothing,
                                                                   DSPLIB_bufParams2D_t *pBufParamsFilterCoeff);

/**
 * @brief Helper function to bring direct-form coefficients designed one
 *        coefficient set at a time into the layout expected by
 *        @ref DSPLIB_cascadeBiquadHighPrecision_set.
 *
 * @details The input holds [numSets][numStages][5], with [b0, b1, b2, a1, a2]
 *          per stage. The output holds [numStages * 5][numSets]: coefficient c
 *          of stage i of set j moves from pRawCoeff[((j * numStages) + i) * 5 + c]
 *          to pRawCoeffReordered[((i * 5) + c) * numSets + j]. numSets is
 *          numChannels when enableNChCoeffs = 1 and 1 otherwise, in which case
 *          the output is a copy of the input.
 *
 *          The helper is not called by init, set or exec. The application calls
 *          it before set whenever its filters are held one set at a time, or
 *          writes the reordered layout directly. The two buffers must not overlap.
 *
 * @param [in]  numStages          : Number of cascade stages
 * @param [in]  numChannels        : Number of channels
 * @param [in]  enableNChCoeffs    : Flag to enable per channel filter coefficients
 * @param [in]  pRawCoeff          : Pointer to the direct-form coefficients,
 *                                   [numSets][numStages][5]
 * @param [out] pRawCoeffReordered : Pointer to the reordered direct-form
 *                                   coefficients, [numStages * 5][numSets]
 *
 * @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 */
DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs(uint32_t numStages,
                                                              uint32_t numChannels,
                                                              uint32_t enableNChCoeffs,
                                                              const void *restrict pRawCoeff,
                                                              void *restrict pRawCoeffReordered);

/**
 *  @brief       This function checks the validity of the parameters passed to
 *               @ref DSPLIB_cascadeBiquadHighPrecision_init function. This function
 *               is called with the same parameters as the
 *               @ref DSPLIB_cascadeBiquadHighPrecision_init, and this function
 *               must be called before the
 *               @ref DSPLIB_cascadeBiquadHighPrecision_init is called.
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
DSPLIB_STATUS
DSPLIB_cascadeBiquadHighPrecision_init_checkParams(DSPLIB_kernelHandle         handle,
                                                   const DSPLIB_bufParams2D_t *bufParamsIn,
                                                   const DSPLIB_bufParams2D_t *bufParamsFilterCoeff,
                                                   const DSPLIB_bufParams2D_t *bufParamsFilterVar,
                                                   const DSPLIB_bufParams2D_t *bufParamsOut,
                                                   const DSPLIB_cascadeBiquadHighPrecision_InitArgs *pKerInitArgs);

/**
 *  @brief       This function should be called before the
 *               @ref DSPLIB_cascadeBiquadHighPrecision_exec function is called. It stores
 *               the configuration in the handle. No coefficients are loaded
 *               until @ref DSPLIB_cascadeBiquadHighPrecision_set is called.
 *
 *  @param [in]  handle                :  Active handle to the kernel
 *  @param [in]  bufParamsIn           :  Pointer to the structure containing dimensional
 *                                        information of input buffer. dim_x is the number of
 *                                        channels, dim_y the number of samples and stride_y the
 *                                        pitch in bytes between consecutive samples of a channel.
 *  @param [in]  bufParamsFilterCoeff  :  Pointer to the structure containing dimensional
 *                                        information of filter coefficient buffer, see
 *                                        @ref DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc
 *  @param [in]  bufParamsFilterVar    :  Pointer to the structure containing dimensional
 *                                        information of filter state variable buffer. dim_x is
 *                                        the number of channels, dim_y is
 *                                        @ref DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_NUM_STATE_VARS * numStages.
 *                                        Row 2 * stage holds Sa and row 2 * stage + 1 holds Sb.
 *  @param [in]  bufParamsOut          :  Pointer to the structure containing dimensional
 *                                        information of output buffer
 *  @param [in]  pKerInitArgs          :  Pointer to the structure holding init parameters
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *
 *  @remarks     Application is expected to provide a valid handle.
 */
DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_init(DSPLIB_kernelHandle         handle,
                                                     const DSPLIB_bufParams2D_t *bufParamsIn,
                                                     const DSPLIB_bufParams2D_t *bufParamsFilterCoeff,
                                                     const DSPLIB_bufParams2D_t *bufParamsFilterVar,
                                                     const DSPLIB_bufParams2D_t *bufParamsOut,
                                                     const DSPLIB_cascadeBiquadHighPrecision_InitArgs *pKerInitArgs);

/**
 *  @brief       Set new filter coefficients.
 *
 *  @details     The first call after init, and every call with
 *               enableSmoothing = 0, converts the coefficients to high
 *               precision form and loads them at once. With
 *               enableSmoothing = 1 a later call starts a ramp from the
 *               coefficients in use, which the following calls of
 *               @ref DSPLIB_cascadeBiquadHighPrecision_exec move towards the
 *               new coefficients.
 *
 *  @param [in]     handle        : Active handle to the kernel
 *  @param [in]     pRawCoeff     : Pointer to buffer holding the direct-form coefficients,
 *                                  laid out as [numStages * 5][numSets]: row (stage * 5) + c
 *                                  holds coefficient c of [b0, b1, b2, a1, a2] of that stage
 *                                  (a0 = 1 is implied) for every set. numSets is numChannels
 *                                  when enableNChCoeffs = 1 and 1 otherwise, see
 *                                  @ref DSPLIB_cascadeBiquadHighPrecision_reorderCoeffs.
 *  @param [in,out] pFilterCoeff  : Pointer to the filter coefficient buffer, see
 *                                  @ref DSPLIB_cascadeBiquadHighPrecision_getCoeffBufferDesc
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *
 *  @remarks     The coefficients are not checked. Every stage must be finite and stable
 *               (|a2| < 1 and |a1| < 1 + a2), and its poles must stay inside the unit
 *               circle after the conversion to single precision, which rounding can move
 *               onto the circle when a pole lies within about 3e-8 of it. An invalid stage
 *               gives an unstable or NaN output, and with smoothing a ramp towards it
 *               gives unstable or NaN intermediate coefficients.
 *               Must not be called concurrently with @ref DSPLIB_cascadeBiquadHighPrecision_exec
 *               on the same handle.
 */
DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_set(DSPLIB_kernelHandle handle,
                                                    const void *restrict pRawCoeff,
                                                    void *restrict pFilterCoeff);

/**
 *  @brief       This function checks the validity of the parameters passed to
 *               @ref DSPLIB_cascadeBiquadHighPrecision_exec function. This function
 *               is called with the same parameters as the
 *               @ref DSPLIB_cascadeBiquadHighPrecision_exec, and this function
 *               must be called before the
 *               @ref DSPLIB_cascadeBiquadHighPrecision_exec is called.
 *
 *  @param [in]  handle       : Active handle to the kernel
 *  @param [in]  pIn          : Pointer to buffer holding the input data
 *  @param [in]  pFilterCoeff : Pointer to buffer holding the filter coefficient data
 *  @param [in]  pFilterVar   : Pointer to buffer holding the filter state variable data
 *  @param [in]  pOut         : Pointer to buffer holding the output data
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 */
DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_exec_checkParams(DSPLIB_kernelHandle handle,
                                                                 const void *restrict pIn,
                                                                 const void *restrict pFilterCoeff,
                                                                 const void *restrict pFilterVar,
                                                                 const void *restrict pOut);

/**
 *  @brief       This function is the main kernel compute function.
 *
 *  @details     Runs one step of the coefficient ramp (with enableSmoothing = 1,
 *               while a ramp started by @ref DSPLIB_cascadeBiquadHighPrecision_set
 *               runs) and then filters one block of every channel through all
 *               the stages. Please refer to details under
 *               @ref DSPLIB_cascadeBiquadHighPrecision.
 *
 *  @param [in]     handle       : Active handle to the kernel
 *  @param [in]     pIn          : Pointer to buffer holding the input data
 *  @param [in,out] pFilterCoeff : Pointer to buffer holding the filter coefficient data
 *  @param [in,out] pFilterVar   : Pointer to buffer holding the filter state variable data
 *  @param [out]    pOut         : Pointer to buffer holding the output data
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 *
 *  @remarks     pIn and pOut must not overlap: the pointers are restrict qualified and
 *               in-place operation (pIn == pOut) is not supported.
 *
 *  @par Performance Considerations:
 *    For best performance,
 *    - the input and output data buffers are expected to be in L2 memory
 *    - the buffer pointers are assumed to be 64-byte aligned
 *
 *  @remarks     Before calling this function, application is expected to call
 *               @ref DSPLIB_cascadeBiquadHighPrecision_init and
 *               @ref DSPLIB_cascadeBiquadHighPrecision_exec_checkParams functions.
 */
DSPLIB_STATUS DSPLIB_cascadeBiquadHighPrecision_exec(DSPLIB_kernelHandle handle,
                                                     void *restrict pIn,
                                                     void *restrict pFilterCoeff,
                                                     void *restrict pFilterVar,
                                                     void *restrict pOut);

/**
 *  @brief       This is a utility function that gives an estimate of the cycles
 *               consumed for the kernel execution.
 *
 *  @param [in]  handle               :  Active handle to the kernel
 *  @param [in]  bufParamsIn          :  Pointer to the structure containing dimensional
 *                                       information of the input buffer
 *  @param [in]  bufParamsFilterCoeff :  Pointer to the structure containing dimensional
 *                                       information of the filter coefficient buffer
 *  @param [in]  bufParamsFilterVar   :  Pointer to the structure containing dimensional
 *                                       information of the filter state variable buffer
 *  @param [in]  bufParamsOut         :  Pointer to the structure containing dimensional
 *                                       information of the output buffer
 *  @param [out] archCycles           :  Cycles estimated for the compute, startup and
 *                                       teardown
 *  @param [out] estCycles            :  Cycles estimated for the compute, startup,
 *                                       teardown and any associated overhead
 *
 *  @remarks     The estimate is for the next
 *               @ref DSPLIB_cascadeBiquadHighPrecision_exec call of the
 *               optimized implementation, from the state in the handle. It
 *               reads the initialization arguments and the state of the
 *               ramp; it does not read the coefficient buffer. The pass structure (passes of 4,
 *               3, 2 and 1 stages, and pairs of channel groups with shared
 *               coefficients), and partial channel groups are included.
 *               With enableSmoothing = 1 the ramp step of the next call is
 *               included, see @ref DSPLIB_cascadeBiquadCoeffSmoothing_perfEst. It is
 *               a step of the running ramp, its last step, or the test of the
 *               exec call with no ramp running. The
 *               figures come from the C7504 schedule with the input in L1D;
 *               an input that is not in L1D adds up to about 14 cycles per
 *               64-byte line to cascades of 4 or more stages. estCycles is
 *               equal to archCycles.
 */
void DSPLIB_cascadeBiquadHighPrecision_perfEst(DSPLIB_kernelHandle         handle,
                                               const DSPLIB_bufParams2D_t *bufParamsIn,
                                               const DSPLIB_bufParams2D_t *bufParamsFilterCoeff,
                                               const DSPLIB_bufParams2D_t *bufParamsFilterVar,
                                               const DSPLIB_bufParams2D_t *bufParamsOut,
                                               uint64_t                   *archCycles,
                                               uint64_t                   *estCycles);

/**@}*/

#ifdef __cplusplus
}
#endif

#endif /* DSPLIB_CASCADE_BIQUAD_HIGH_PRECISION_H_ */
