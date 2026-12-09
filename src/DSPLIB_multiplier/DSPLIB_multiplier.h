// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_MULTIPLIER_IXX_IXX_OXX_H_
#define DSPLIB_MULTIPLIER_IXX_IXX_OXX_H_

#include "../common/DSPLIB_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup DSPLIB_multiplier DSPLIB_multiplier
 * @brief Elementwise product of matrices and vectors, with optional product reduction over the rows
 *
 * @details
 * Multiplies \f$M\f$ input buffers together element by element. Each input is a matrix \f$X_i\f$ with \f$R_i\f$
 * rows and \f$C_i\f$ columns. Row-major and
 * column-major storage are supported, selected by @ref DSPLIB_multiplier_InitArgs::isInterleave. The storage applies
 * to all inputs and to the output.
 *
 * - **Row-major (isInterleave = 0):** columns are along the X dimension and rows along the Y dimension
 *   (dim_x = \f$C\f$, dim_y = \f$R_i\f$). Element (r, c) is at r * stride + c.
 * - **Column-major (isInterleave = 1):** rows are along the X dimension and columns along the Y dimension
 *   (dim_x = \f$R_i\f$, dim_y = \f$C\f$). Element (r, c) is at c * stride + r.
 *
 * The operation is selected from @ref DSPLIB_multiplier_InitArgs::reduceRows and the row counts of the inputs:
 *
 * ---
 * **1. Reduce over rows (reduceRows = 1)**
 *
 * The product is taken over all rows of all inputs. The output has a single row.
 *
 * \f[
 *   Y[c] = \prod_{i=0}^{M-1} \prod_{r=0}^{R_i-1} X_i[r][c]
 * \f]
 *
 * ---
 * **2. Matrix * matrix (reduceRows = 0)**
 *
 * Every input has the same number of rows \f$R\f$ and columns \f$C\f$ (\f$R = 1\f$ is vector * vector).
 * At least two inputs are required.
 *
 * \f[
 *   Y[r][c] = \prod_{i=0}^{M-1} X_i[r][c]
 * \f]
 *
 * ---
 * **3. Vector * matrix (reduceRows = 0, M = 2, and the first input is a vector)**
 *
 * The first input is a vector and the second a matrix \f$X_1\f$ of \f$R\f$ rows and \f$C\f$ columns. The output has
 * the shape of the matrix. Two shapes of the vector are supported:
 *
 * - **Row vector** (1 row, \f$C\f$ columns): \f$v\f$ is broadcast over the rows.
 *   \f[ Y[r][c] = v[c] \cdot X_1[r][c] \f]
 * - **Column vector** (\f$R\f$ rows, 1 column): \f$v\f$ is broadcast over the columns.
 *   \f[ Y[r][c] = v[r] \cdot X_1[r][c] \f]
 *
 * A single value (1 row and 1 column) is accepted only when the second input is itself a vector (1 row or 1 column);
 * it is then broadcast as above. A single value multiplied with a matrix of more than one row and column is rejected.
 *
 * ---
 * **Example (reduceRows = 1, M = 2, R = 2, C = 3):**
 *
 * \f[
 *   X_0 = \begin{bmatrix} 1 & 2 & 3 \\ 2 & 2 & 2 \end{bmatrix},\quad
 *   X_1 = \begin{bmatrix} 1 & 1 & 1 \\ 3 & 4 & 5 \end{bmatrix}
 *   \quad\Rightarrow\quad
 *   Y = \begin{bmatrix} 6 & 16 & 30 \end{bmatrix}
 * \f]
 *
 * Any combination of shapes not described above (for example a vector with three or more inputs and
 * reduceRows = 0, or unequal shapes that do not match the vector * matrix cases) is rejected by
 * @ref DSPLIB_multiplier_init_checkParams with @ref DSPLIB_ERR_INVALID_DIMENSION.
 *
 * @ingroup DSPLIB
 */

/**@{*/

/**
 * @brief Operating mode of the kernel. It is derived at init time from the buffer shapes and is not a user
 *        argument.
 */
typedef enum {
   /** @brief Elementwise product of matrices of equal shape, or reduction over rows (cases 1 and 2 above) */
   DSPLIB_MULTIPLIER_MODE_ELEMENTWISE = 0,
   /** @brief Row vector * matrix: the vector is broadcast over all rows of the second input (case 3 above) */
   DSPLIB_MULTIPLIER_MODE_ROW_VECTOR = 1,
   /** @brief Column vector * matrix: the vector is broadcast over all columns of the second input (case 3 above) */
   DSPLIB_MULTIPLIER_MODE_COL_VECTOR = 2
} DSPLIB_MULTIPLIER_MODE;

/**
 * @brief Structure containing the parameters to initialize the kernel
 */
typedef struct {
   /** @brief Variant of the function refer to @ref DSPLIB_FUNCTION_STYLE     */
   int8_t funcStyle;
   /** @brief Number of input buffers to multiply (at least 1) */
   uint32_t numInputs;
   /** @brief 1 => product over all rows of all inputs, giving a single output row,
    *         0 => elementwise product (or vector * matrix, see module description) */
   uint8_t reduceRows;
   /** @brief Flag indicating column-major (1) or row-major (0) storage of all input and output buffers */
   uint8_t isInterleave;
} DSPLIB_multiplier_InitArgs;

/**
 *  @brief        This is a query function to calculate the size of internal
 *                handle
 *  @param [in]   pKerInitArgs  : Pointer to structure holding init parameters
 *  @return       Size of the buffer in bytes
 *  @remarks      Application is expected to allocate buffer of the requested
 *                size and provide it as input to other functions requiring it.
 */
int32_t DSPLIB_multiplier_getHandleSize(const DSPLIB_multiplier_InitArgs *pKerInitArgs);

/**
 *  @brief       This function should be called before the
 *               @ref DSPLIB_multiplier_exec function is called. It derives the
 *               operating mode from the buffer shapes, and stores the
 *               per-input dimensions in the handle.
 *
 *  @param [in]  handle        :  Active handle to the kernel
 *  @param [in]  bufParamsIn   :  Pointer to an array of numInputs structures containing dimensional
 *                                information of each input buffer
 *  @param [out] bufParamsOut  :  Pointer to the structure containing dimensional
 *                                information of output buffer
 *  @param [in]  pKerInitArgs  :  Pointer to the structure holding init
 *                                parameters
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 *               DSPLIB_STATUS.
 *
 *  @remarks     Application is expected to provide a valid handle.
 *               @ref DSPLIB_multiplier_init_checkParams must be called first.
 */
DSPLIB_STATUS DSPLIB_multiplier_init(DSPLIB_kernelHandle               handle,
                                     const DSPLIB_bufParams2D_t       *bufParamsIn,
                                     const DSPLIB_bufParams2D_t       *bufParamsOut,
                                     const DSPLIB_multiplier_InitArgs *pKerInitArgs);

/**
 *  @brief       This function checks the validity of the parameters passed to
 *               @ref DSPLIB_multiplier_init function. This function
 *               is called with the same parameters as the
 *               @ref DSPLIB_multiplier_init, and this function
 *               must be called before the
 *               @ref DSPLIB_multiplier_init is called.
 *
 *  @param [in]  handle        :  Active handle to the kernel
 *  @param [in]  bufParamsIn   :  Pointer to an array of numInputs structures containing dimensional
 *                                information of each input buffer
 *  @param [out] bufParamsOut  :  Pointer to the structure containing dimensional
 *                                information of output buffer
 *  @param [in]  pKerInitArgs  :  Pointer to the structure holding init
 *                                parameters
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 *               DSPLIB_STATUS.
 *
 *  @remarks     Checks that all buffers have the same data type, that the input shapes form one of the
 *               supported combinations, and that the output shape matches.
 */
DSPLIB_STATUS
DSPLIB_multiplier_init_checkParams(DSPLIB_kernelHandle               handle,
                                   const DSPLIB_bufParams2D_t       *bufParamsIn,
                                   const DSPLIB_bufParams2D_t       *bufParamsOut,
                                   const DSPLIB_multiplier_InitArgs *pKerInitArgs);

/**
 *  @brief       This function checks the validity of the parameters passed to
 *               @ref DSPLIB_multiplier_exec function.
 *
 *  @param [in]  handle    :  Active handle to the kernel
 *  @param [in]  pIn       :  Pointer to array of input buffer pointers
 *  @param [out] pOut      :  Pointer to the output buffer
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 *               DSPLIB_STATUS.
 *
 *  @remarks     None
 */
DSPLIB_STATUS
DSPLIB_multiplier_exec_checkParams(DSPLIB_kernelHandle handle, const void **restrict pIn, const void *restrict pOut);

/**
 *  @brief       This function is the main kernel compute function.
 *
 *  @param [in]  handle     : Active handle to the kernel
 *  @param [in]  pIn        : Pointer to array of numInputs input buffer pointers
 *  @param [out] pOut       : Pointer to the output buffer
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 *               DSPLIB_STATUS.
 *
 *  @par Assumptions:
 *    - Handle must be initialized via @ref DSPLIB_multiplier_init
 *
 *  @remarks     Before calling this function, application is expected to call
 *               @ref DSPLIB_multiplier_init.
 *               This ensures resource configuration and error checks are done
 *               only once for several invocations of this function.
 */
DSPLIB_STATUS
DSPLIB_multiplier_exec(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);

/**
 *  @brief        This funtion is called to calculate the arch cycles and
 *                estimate cycles of the loop used in the execution kernel.
 *
 *  @param [in]  handle         :  Active handle to the kernel
 *  @param [out] archCycles     :  Arch compute cycles obtained from asm
 *  @param [out] estCycles      :  Cycles estimated for that particular kernel
 *
 *  @remarks     None
 */
void DSPLIB_multiplier_perfEst(DSPLIB_kernelHandle handle, uint64_t *archCycles, uint64_t *estCycles);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* DSPLIB_MULTIPLIER_IXX_IXX_OXX_H_ */
