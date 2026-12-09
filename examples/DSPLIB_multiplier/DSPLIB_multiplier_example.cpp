// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#include "dsplib.h"
#include <stdint.h>

#define NUM_COLS (10)

/* Row-major storage: dim_x = columns, dim_y = rows */

/* Input 0: 2 x NUM_COLS matrix */
float in0[2 * NUM_COLS] = {0.71649936, 0.13543484, 0.50923542, 0.54119591, 0.19242506, 0.38308575, 0.56363197,
                           0.24567145, 0.05629663, 0.99152828, 0.4799542,  0.97309674, 0.79839982, 0.06691247,
                           0.31415927, 0.27182818, 0.57721566, 0.14142136, 0.17320508, 0.22360680};

/* Input 1: 2 x NUM_COLS matrix */
float in1[2 * NUM_COLS] = {0.5, 0.25, 1.0, 2.0, 0.125, 1.5, 0.75, 0.5, 1.25, 0.1,
                           1.0, 0.5,  0.2, 0.4, 0.8,   1.6, 3.2,  6.4, 0.3,  0.6};

/* Vector of NUM_COLS elements (a matrix with one row) */
float vecIn[NUM_COLS] = {1.0, 0.9, 0.8, 0.7, 0.6, 0.5, 0.4, 0.3, 0.2, 0.1};

float outReduce[NUM_COLS]          = {0.};
float outElementwise[2 * NUM_COLS] = {0.};
float outVecMat[2 * NUM_COLS]      = {0.};

/******************************************************************************/
/*                                                                            */
/* Runs one multiplier configuration through the standard                   */
/* checkParams -> init -> checkParams -> exec sequence                        */
/*                                                                            */
/******************************************************************************/
static DSPLIB_STATUS runMultiplier(DSPLIB_multiplier_InitArgs *pInitArgs,
                                   DSPLIB_bufParams2D_t       *bufParamsIn,
                                   DSPLIB_bufParams2D_t       *bufParamsOut,
                                   void                      **pIn,
                                   void                       *pOut)
{
   DSPLIB_STATUS       status     = DSPLIB_SUCCESS;
   int32_t             handleSize = DSPLIB_multiplier_getHandleSize(pInitArgs);
   DSPLIB_kernelHandle handle     = malloc(handleSize);

   // init checkparams
   if (status == DSPLIB_SUCCESS)
      status = DSPLIB_multiplier_init_checkParams(handle, bufParamsIn, bufParamsOut, pInitArgs);

   // init
   if (status == DSPLIB_SUCCESS)
      status = DSPLIB_multiplier_init(handle, bufParamsIn, bufParamsOut, pInitArgs);

   // exec checkparams
   if (status == DSPLIB_SUCCESS)
      status = DSPLIB_multiplier_exec_checkParams(handle, (const void **) pIn, pOut);

   // exec
   if (status == DSPLIB_SUCCESS)
      status = DSPLIB_multiplier_exec(handle, pIn, pOut);

   free(handle);
   return status;
}

static void fillBufParams(DSPLIB_bufParams2D_t *p, uint32_t rows)
{
   p->data_type = DSPLIB_FLOAT32;
   p->dim_x     = NUM_COLS;
   p->dim_y     = rows;
   p->stride_y  = NUM_COLS * sizeof(float);
}

/******************************************************************************/
/*                                                                            */
/* main                                                                       */
/*                                                                            */
/******************************************************************************/
int main(void)
{
   DSPLIB_STATUS              status;
   DSPLIB_multiplier_InitArgs kerInitArgs;
   DSPLIB_bufParams2D_t       bufParamsIn[2], bufParamsOut;

   kerInitArgs.funcStyle    = DSPLIB_FUNCTION_OPTIMIZED;
   kerInitArgs.numInputs    = 2;
   kerInitArgs.isInterleave = 0;

   /* Case 1: product over the rows of both inputs, one output row.
    * Y[c] = in0[0][c] * in0[1][c] * in1[0][c] * in1[1][c] */
   void *pIn[2]           = {in0, in1};
   kerInitArgs.reduceRows = 1;
   fillBufParams(&bufParamsIn[0], 2);
   fillBufParams(&bufParamsIn[1], 2);
   fillBufParams(&bufParamsOut, 1);

   status = runMultiplier(&kerInitArgs, bufParamsIn, &bufParamsOut, pIn, outReduce);

   printf("\n Product over rows (status %d)\n", status);
   for (size_t c = 0; c < NUM_COLS; c++) {
      printf("%10g\n", outReduce[c]);
   }

   /* Case 2: matrix * matrix, Y[r][c] = in0[r][c] * in1[r][c] */
   kerInitArgs.reduceRows = 0;
   fillBufParams(&bufParamsOut, 2);

   status = runMultiplier(&kerInitArgs, bufParamsIn, &bufParamsOut, pIn, outElementwise);

   printf("\n Matrix * matrix (status %d)\n", status);
   for (size_t r = 0; r < 2; r++) {
      for (size_t c = 0; c < NUM_COLS; c++) {
         printf("%10g ", outElementwise[r * NUM_COLS + c]);
      }
      printf("\n");
   }

   /* Case 3: vector * matrix, the vector is broadcast over every row of the second input.
    * Y[r][c] = vecIn[c] * in1[r][c] */
   void *pInVecMat[2] = {vecIn, in1};
   fillBufParams(&bufParamsIn[0], 1);
   fillBufParams(&bufParamsIn[1], 2);
   fillBufParams(&bufParamsOut, 2);

   status = runMultiplier(&kerInitArgs, bufParamsIn, &bufParamsOut, pInVecMat, outVecMat);

   printf("\n Vector * matrix (status %d)\n", status);
   for (size_t r = 0; r < 2; r++) {
      for (size_t c = 0; c < NUM_COLS; c++) {
         printf("%10g ", outVecMat[r * NUM_COLS + c]);
      }
      printf("\n");
   }

   return 0;
}
