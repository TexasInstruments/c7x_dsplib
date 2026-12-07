// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_BIQUAD_COEFF_UTILS_H_
#define DSPLIB_BIQUAD_COEFF_UTILS_H_

/* Internal helpers shared by the biquad kernels: the coefficient layout of a stage and the mapping from direct
   form to high precision form. Not part of the public API: not included by dsplib.h, no ABI promise. Every
   function is static inline, so no object needs linking.

   The order of every operation is fixed, so that every kernel and test model that maps direct form to high
   precision form gets the same coefficients bit for bit. Build without floating point contraction.

   forms:
     raw     [b0, b1, b2, a1, a2], H(z) = (b0 + b1 z^-1 + b2 z^-2) / (1 + a1 z^-1 + a2 z^-2)
     hp      [Fb, Gaa, Gab, K, Fa], the state-space form of D. McGrath, AES 127th Convention, 2009 */

#include "DSPLIB_types.h"
#include <math.h>

#define DSPLIB_BIQUAD_COEFF_NUM (5)

#define DSPLIB_BIQUAD_RAW_B0 (0)
#define DSPLIB_BIQUAD_RAW_B1 (1)
#define DSPLIB_BIQUAD_RAW_B2 (2)
#define DSPLIB_BIQUAD_RAW_A1 (3)
#define DSPLIB_BIQUAD_RAW_A2 (4)

#define DSPLIB_BIQUAD_HP_FB (0)
#define DSPLIB_BIQUAD_HP_GAA (1)
#define DSPLIB_BIQUAD_HP_GAB (2)
#define DSPLIB_BIQUAD_HP_K (3)
#define DSPLIB_BIQUAD_HP_FA (4)

/* raw to hp: evaluated in double precision and rounded once, because for poles close to z = 1 the terms of Gab and
   Fb nearly cancel */

static inline void DSPLIB_biquadCoeff_convertStage(const DSPLIB_F32 *pRaw, DSPLIB_F32 *pHp)
{
   DSPLIB_D64 b0 = (DSPLIB_D64) pRaw[DSPLIB_BIQUAD_RAW_B0];
   DSPLIB_D64 b1 = (DSPLIB_D64) pRaw[DSPLIB_BIQUAD_RAW_B1];
   DSPLIB_D64 b2 = (DSPLIB_D64) pRaw[DSPLIB_BIQUAD_RAW_B2];
   DSPLIB_D64 a1 = (DSPLIB_D64) pRaw[DSPLIB_BIQUAD_RAW_A1];
   DSPLIB_D64 a2 = (DSPLIB_D64) pRaw[DSPLIB_BIQUAD_RAW_A2];

   pHp[DSPLIB_BIQUAD_HP_FB]  = (DSPLIB_F32) (((((0.5 * a1) * a1) * b0) - ((0.5 * a1) * b1)) + (b2 - (a2 * b0)));
   pHp[DSPLIB_BIQUAD_HP_GAA] = (DSPLIB_F32) (-0.5 * a1);
   pHp[DSPLIB_BIQUAD_HP_GAB] = (DSPLIB_F32) (((0.25 * a1) * a1) - a2);
   pHp[DSPLIB_BIQUAD_HP_K]   = (DSPLIB_F32) b0;
   pHp[DSPLIB_BIQUAD_HP_FA]  = (DSPLIB_F32) (b1 - (a1 * b0));
}

#endif /* DSPLIB_BIQUAD_COEFF_UTILS_H_ */
