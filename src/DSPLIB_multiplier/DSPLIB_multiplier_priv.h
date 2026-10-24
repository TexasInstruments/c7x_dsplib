// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_MULTIPLIER_IXX_IXX_OXX_PRIV_H_
#define DSPLIB_MULTIPLIER_IXX_IXX_OXX_PRIV_H_

#include "../common/DSPLIB_utility.h"
#include "DSPLIB_multiplier.h"

/*!
 *  @brief This is a function pointer type that conforms to the
 *         declaration of @ref DSPLIB_multiplier_exec_cn.
 */
typedef DSPLIB_STATUS (*pFxnDSPLIB_multiplier_exec)(DSPLIB_kernelHandle handle,
                                                    void **restrict pIn,
                                                    void *restrict pOut);

/*!
 *  @brief This function is the main execution function for the natural
 *         C implementation of the kernel. The function declaration conforms
 *         to the declaration of @ref DSPLIB_multiplier_exec.
 *
 *  @param [in]  handle      : Active handle to the kernel
 *  @param [in]  pIn         : Pointer to array of input buffer pointers
 *  @param [out] pOut        : Pointer to buffer holding the output buffer
 *
 *  @return      Status value indicating success or failure. Refer to @ref
 * DSPLIB_STATUS.
 *
 */
template <typename dataType>
extern DSPLIB_STATUS DSPLIB_multiplier_exec_cn(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);

/*! @brief Execution path of the optimized implementation, chosen once at init. Each path has its own exec function. */
enum {
   /*! @brief Elementwise product of 2 or more inputs, and a vector along the contiguous axis * matrix (the vector is
    *         read with an outer stride of 0) */
   DSPLIB_MULTIPLIER_PATH_ELEMENTWISE = 0,
   /*! @brief Vector * matrix where the vector runs along the outer axis, each vector element is duplicated across lanes
    */
   DSPLIB_MULTIPLIER_PATH_BROADCAST = 1,
   /*! @brief Product over the rows, row-major storage */
   DSPLIB_MULTIPLIER_PATH_REDUCE_ROW_MAJOR = 2,
   /*! @brief Product over the rows, column-major storage */
   DSPLIB_MULTIPLIER_PATH_REDUCE_COL_MAJOR = 3
};

/*!
 *  @brief Elementwise product and vector * matrix where the vector runs along the contiguous axis. It multiplies
 *         the inputs two at a time (three in the first pass when there are three or more inputs) and the result of
 *         the earlier passes is read back from the output buffer. The declaration conforms to
 *         @ref DSPLIB_multiplier_exec.
 *
 *  @param [in]  handle      : Active handle to the kernel
 *  @param [in]  pIn         : Pointer to array of input buffer pointers
 *  @param [out] pOut        : Pointer to buffer holding the output buffer
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 */
template <typename dataType>
extern DSPLIB_STATUS DSPLIB_multiplier_exec_ci(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);

/*! @brief Vector * matrix where the vector runs along the outer axis of the storage order. See
 *         @ref DSPLIB_multiplier_exec_ci for the parameters. */
template <typename dataType>
extern DSPLIB_STATUS
DSPLIB_multiplier_broadcast_exec_ci(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);

/*! @brief Product over the rows of all inputs, row-major storage. See @ref DSPLIB_multiplier_exec_ci for the
 *         parameters. */
template <typename dataType>
extern DSPLIB_STATUS
DSPLIB_multiplier_reduceRowMajor_exec_ci(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);

/*! @brief Product over the rows of all inputs, column-major storage. See @ref DSPLIB_multiplier_exec_ci for the
 *         parameters. */
template <typename dataType>
extern DSPLIB_STATUS
DSPLIB_multiplier_reduceColMajor_exec_ci(DSPLIB_kernelHandle handle, void **restrict pIn, void *restrict pOut);

/*!
 *  @brief This function builds the streaming engine templates of the optimized implementation once, for the
 *         path already chosen in DSPLIB_multiplier_PrivArgs::path, so that the execution functions only have to open
 *         the streams and run.
 *
 *  @param [in]  handle      : Active handle to the kernel, the common fields already filled in
 *
 *  @return      Status value indicating success or failure. Refer to @ref DSPLIB_STATUS.
 */
template <typename dataType> extern DSPLIB_STATUS DSPLIB_multiplier_init_ci(DSPLIB_kernelHandle handle);

/*! @brief Init of the two reduction paths, called by @ref DSPLIB_multiplier_init_ci */
template <typename dataType> extern DSPLIB_STATUS DSPLIB_multiplier_reduceInit_ci(DSPLIB_kernelHandle handle);

/*! @brief Bytes reserved for the stream templates of one pass: SE0, SE1, SA0 and SA1 */
#define DSPLIB_MULTIPLIER_PASS_BYTES (4U * SE_PARAM_SIZE)
/*! @brief Most passes any configuration needs: the row-major reduction runs two per input */
#define DSPLIB_MULTIPLIER_MAX_PASSES(numInputs) ((2U * (numInputs)) + 1U)

/*!
 * @brief Structure that is reserved for internal use by the kernel
 *
 * @details The handle memory holds this structure followed by two arrays of numInputs uint32_t each:
 *          the row count of each input and the Y stride (in elements) of each input, and then a 64 byte aligned
 *          block of DSPLIB_MULTIPLIER_MAX_PASSES(numInputs) stream template sets, one per pass.
 */
typedef struct {
   /*! @brief Function pointer to point to the right execution variant */
   pFxnDSPLIB_multiplier_exec execute;

   /*! @brief Number of input buffers */
   uint32_t numInputs;
   /*! @brief Operating mode, see @ref DSPLIB_MULTIPLIER_MODE */
   uint32_t opMode;
   /*! @brief 1 => the product is taken over all rows of all inputs, giving a single output row */
   uint32_t reduceRows;
   /*! @brief 1 => column-major buffers (dim_x = rows, dim_y = columns), 0 => row-major */
   uint32_t isInterleave;

   /*! @brief Size of one element in bytes, used by the cycle estimate */
   uint32_t elemBytes;
   /*! @brief Number of columns of the output (and of every input except a column vector) */
   uint32_t numCols;
   /*! @brief Number of rows in the output buffer */
   uint32_t numOutRows;
   /*! @brief Y stride of the output buffer in elements */
   uint32_t strideOut;
   /*! @brief Execution path, see the DSPLIB_MULTIPLIER_PATH values */
   uint32_t path;
   /*! @brief Contiguous extent of a pass (the whole block when nothing is padded) */
   uint32_t width;
   /*! @brief Number of rows of a pass along the other axis (1 when the whole block is one row) */
   uint32_t height;
   /*! @brief Index of the first input that is multiplied into the output by a pass of its own after the first pass */
   uint32_t first;

   /*! @brief Array of row counts, one per input */
   uint32_t *numInRows;
   /*! @brief Array of Y strides in elements, one per input */
   uint32_t *strideIn;
   /*! @brief Block of stream templates built by init, 64 byte aligned, one set of DSPLIB_MULTIPLIER_PASS_BYTES per pass
    */
   uint8_t *pBlock;
} DSPLIB_multiplier_PrivArgs;

/*! @brief The streams of one pass. The templates are built once by init and only copied and opened by exec. */
typedef struct {
   __SE_TEMPLATE_v1 se0;
   __SE_TEMPLATE_v1 se1;
   __SA_TEMPLATE_v1 sa;
   /*! @brief load stream of a third input, only used by the 3 input elementwise pass */
   __SA_TEMPLATE_v1 sa1;
} DSPLIB_multiplier_StreamTmpl;

static_assert(sizeof(DSPLIB_multiplier_StreamTmpl) <= DSPLIB_MULTIPLIER_PASS_BYTES,
              "PASS_BYTES too small for the stream templates of one pass");

/*! @brief Stream templates of pass number slot, in the block reserved in the handle */
static inline DSPLIB_multiplier_StreamTmpl *DSPLIB_multiplier_streams(const DSPLIB_multiplier_PrivArgs *pArgs,
                                                                      uint32_t                          slot)
{
   return (DSPLIB_multiplier_StreamTmpl *) (pArgs->pBlock + (slot * DSPLIB_MULTIPLIER_PASS_BYTES));
}

#endif /* DSPLIB_MULTIPLIER_IXX_IXX_OXX_PRIV_H_ */
