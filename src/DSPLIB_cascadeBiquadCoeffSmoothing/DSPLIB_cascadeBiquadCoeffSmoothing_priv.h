// Copyright (C) 2026 Texas Instruments Incorporated
//
// SPDX-License-Identifier: Apache-2.0

#ifndef DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PRIV_H_
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PRIV_H_

#include "../common/DSPLIB_biquadCoeffUtils.h"
#include "../common/DSPLIB_utility.h"
#include "DSPLIB_cascadeBiquadCoeffSmoothing.h"

/**
 * @brief Size in bytes of the SE/SA templates of the optimized implementation. The ramp streams the state rows with
 *        one set per 64-bit lane (SE_ROWS, SA_OUT), the copy of the last step with one set per 32-bit lane
 *        (SE_COPY, SA_COPY)
 */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PBLOCK_SIZE (4U * SE_PARAM_SIZE)
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_SE_ROWS_OFFSET (0U * SE_PARAM_SIZE) /**< SE, state rows, ramp */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_SA_OUT_OFFSET (1U * SE_PARAM_SIZE)  /**< SA, output rows, ramp */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_SE_COPY_OFFSET (2U * SE_PARAM_SIZE) /**< SE, state rows, copy */
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_SA_COPY_OFFSET (3U * SE_PARAM_SIZE) /**< SA, output rows, copy */

/**
 * @brief Function pointer type of the exec variants (natural C, optimized)
 */
typedef void (*pFxnDSPLIB_cascadeBiquadCoeffSmoothing_exec)(DSPLIB_kernelHandle handle,
                                                            DSPLIB_F32         *pState,
                                                            DSPLIB_F32         *pOut);

/**
 * @brief Private arguments of the kernel, the content of the handle
 */
typedef struct {
   /** @brief Copy of the init arguments                                   */
   DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs initArgs;
   /** @brief Function pointer to the exec variant chosen at init          */
   pFxnDSPLIB_cascadeBiquadCoeffSmoothing_exec execute;
   /** @brief Row pitch of the state buffer in elements                    */
   uint32_t statePitch;
   /** @brief Row pitch of the output coefficient buffer in elements       */
   uint32_t outPitch;
   /** @brief Number of coefficient sets                                   */
   uint32_t numSets;
   /** @brief Elements between the sections of the state buffer            */
   uint32_t sectionOffset;
   /** @brief 1 while a ramp runs                                          */
   uint32_t updateActive;
   /** @brief 1 once the first set has run                                 */
   uint32_t coeffsLoaded;
   /** @brief Fraction of the ramp left, 1 at the start and 0 at the end   */
   DSPLIB_D64 progress;
   /** @brief Channel groups of the ramp, one double vector of sets each, 0 for one set */
   uint32_t numGroups;
   /** @brief Channel groups of the copy, one float vector of sets each, 0 for one set */
   uint32_t numCopyGroups;
   /** @brief SE/SA templates prepared by init of the optimized variant    */
   uint8_t bufPblock[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PBLOCK_SIZE];
} DSPLIB_cascadeBiquadCoeffSmoothing_PrivArgs;

/* the interpolated parameters of a stage, [k, g1, g2, Gaa, r] with k = b0, g1 = H(z = 1), g2 = H(z = -1),
   Gaa = -a1 / 2 and r = sign(Gab) * sqrt(|Gab|), Gab = a1^2 / 4 - a2. linear interpolation of the parameters slides
   the edges of the response linearly and moves the poles on straight lines (A. Kalinichenko, DAFx-06).

   the order of every operation is fixed: natural C, the scalar code of the optimized variant and the test model
   (cascadeBiquadCoeffSmoothing.py) follow it, so that their results agree bit for bit */

#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_K (0)
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_G1 (1)
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_G2 (2)
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_GAA (3)
#define DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_R (4)

/* raw to params, done once per set: one square root and two divides. the sliding edges are the gains at z = 1 and
   z = -1, finite for every valid stage because both poles are strictly inside the unit circle */

static inline void DSPLIB_cascadeBiquadCoeffSmoothing_rawToParams(const DSPLIB_F32 *pRaw, DSPLIB_F32 *pPar)
{
   DSPLIB_D64 b0  = (DSPLIB_D64) pRaw[DSPLIB_BIQUAD_RAW_B0];
   DSPLIB_D64 b1  = (DSPLIB_D64) pRaw[DSPLIB_BIQUAD_RAW_B1];
   DSPLIB_D64 b2  = (DSPLIB_D64) pRaw[DSPLIB_BIQUAD_RAW_B2];
   DSPLIB_D64 a1  = (DSPLIB_D64) pRaw[DSPLIB_BIQUAD_RAW_A1];
   DSPLIB_D64 a2  = (DSPLIB_D64) pRaw[DSPLIB_BIQUAD_RAW_A2];
   DSPLIB_D64 gaa = -0.5 * a1;
   DSPLIB_D64 gab = ((0.25 * a1) * a1) - a2;
   DSPLIB_D64 r;
   DSPLIB_D64 d1 = (1.0 + a1) + a2;
   DSPLIB_D64 dm = (1.0 - a1) + a2;

   if (gab > 0.0) {
      r = sqrt(fabs(gab));
   }
   else if (gab < 0.0) {
      r = -sqrt(fabs(gab));
   }
   else {
      r = 0.0;
   }

   pPar[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_K]   = (DSPLIB_F32) b0;
   pPar[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_G1]  = (DSPLIB_F32) (((b0 + b1) + b2) / d1);
   pPar[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_G2]  = (DSPLIB_F32) (((b0 - b1) + b2) / dm);
   pPar[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_GAA] = (DSPLIB_F32) gaa;
   pPar[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_R]   = (DSPLIB_F32) r;
}

/* point on the ramp: progress 1 is the start, 0 the target. double precision, not rounded */

static inline DSPLIB_D64
DSPLIB_cascadeBiquadCoeffSmoothing_paramAt(DSPLIB_F32 start, DSPLIB_F32 target, DSPLIB_D64 progress)
{
   DSPLIB_D64 t = (DSPLIB_D64) target;

   return t + (progress * ((DSPLIB_D64) start - t));
}

/* params to raw, in double precision, no rounding, no divide and no square root */

static inline void DSPLIB_cascadeBiquadCoeffSmoothing_paramsToRaw(const DSPLIB_D64 *pPar, DSPLIB_D64 *pRaw)
{
   DSPLIB_D64 k   = pPar[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_K];
   DSPLIB_D64 g1  = pPar[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_G1];
   DSPLIB_D64 g2  = pPar[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_G2];
   DSPLIB_D64 gaa = pPar[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_GAA];
   DSPLIB_D64 r   = pPar[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_R];
   DSPLIB_D64 gab = r * fabs(r);
   DSPLIB_D64 d1  = ((1.0 - gaa) * (1.0 - gaa)) - gab;
   DSPLIB_D64 dm  = ((1.0 + gaa) * (1.0 + gaa)) - gab;
   DSPLIB_D64 n1  = g1 * d1;
   DSPLIB_D64 nm  = g2 * dm;

   pRaw[DSPLIB_BIQUAD_RAW_B0] = k;
   pRaw[DSPLIB_BIQUAD_RAW_B1] = 0.5 * (n1 - nm);
   pRaw[DSPLIB_BIQUAD_RAW_B2] = (0.5 * (n1 + nm)) - k;
   pRaw[DSPLIB_BIQUAD_RAW_A1] = -2.0 * gaa;
   pRaw[DSPLIB_BIQUAD_RAW_A2] = (gaa * gaa) - gab;
}

/* params to hp, in double precision, no rounding. gaa and gab come straight from the parameters, so no
   1 + a1 + a2 or a1^2 / 4 - a2 cancellation near z = 1 */

static inline void DSPLIB_cascadeBiquadCoeffSmoothing_paramsToHp(const DSPLIB_D64 *pPar, DSPLIB_D64 *pHp)
{
   DSPLIB_D64 raw[DSPLIB_BIQUAD_COEFF_NUM];
   DSPLIB_D64 gaa = pPar[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_GAA];
   DSPLIB_D64 r   = pPar[DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PAR_R];
   DSPLIB_D64 gab = r * fabs(r);

   DSPLIB_cascadeBiquadCoeffSmoothing_paramsToRaw(pPar, raw);

   pHp[DSPLIB_BIQUAD_HP_FB] = ((((gaa * gaa) + gab) * raw[DSPLIB_BIQUAD_RAW_B0]) + (gaa * raw[DSPLIB_BIQUAD_RAW_B1])) +
                              raw[DSPLIB_BIQUAD_RAW_B2];
   pHp[DSPLIB_BIQUAD_HP_GAA] = gaa;
   pHp[DSPLIB_BIQUAD_HP_GAB] = gab;
   pHp[DSPLIB_BIQUAD_HP_K]   = raw[DSPLIB_BIQUAD_RAW_B0];
   pHp[DSPLIB_BIQUAD_HP_FA]  = raw[DSPLIB_BIQUAD_RAW_B1] + ((2.0 * gaa) * raw[DSPLIB_BIQUAD_RAW_B0]);
}

/**
 * @brief Writes one stage of the point on the ramp at the given progress, rounded to single precision, in the
 *        output format. Shared by natural C and by the scalar paths of the optimized variant.
 */
static inline void DSPLIB_cascadeBiquadCoeffSmoothing_stageAt(const DSPLIB_F32 *pStart,
                                                              const DSPLIB_F32 *pTarget,
                                                              DSPLIB_D64        progress,
                                                              uint32_t          outFormat,
                                                              DSPLIB_F32       *pStage)
{
   DSPLIB_D64 par[DSPLIB_BIQUAD_COEFF_NUM];
   DSPLIB_D64 res[DSPLIB_BIQUAD_COEFF_NUM];

   for (uint32_t coeffIdx = 0U; coeffIdx < (uint32_t) DSPLIB_BIQUAD_COEFF_NUM; coeffIdx++) {
      par[coeffIdx] = DSPLIB_cascadeBiquadCoeffSmoothing_paramAt(pStart[coeffIdx], pTarget[coeffIdx], progress);
   }

   if (outFormat == DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_OUT_HP) {
      DSPLIB_cascadeBiquadCoeffSmoothing_paramsToHp(par, res);
   }
   else {
      DSPLIB_cascadeBiquadCoeffSmoothing_paramsToRaw(par, res);
   }

   for (uint32_t coeffIdx = 0U; coeffIdx < (uint32_t) DSPLIB_BIQUAD_COEFF_NUM; coeffIdx++) {
      pStage[coeffIdx] = (DSPLIB_F32) res[coeffIdx];
   }
}

DSPLIB_STATUS
DSPLIB_cascadeBiquadCoeffSmoothing_init_cn(DSPLIB_kernelHandle                                handle,
                                           const DSPLIB_bufParams2D_t                        *bufParamsState,
                                           const DSPLIB_bufParams2D_t                        *bufParamsOut,
                                           const DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs *pKerInitArgs);

void DSPLIB_cascadeBiquadCoeffSmoothing_exec_cn(DSPLIB_kernelHandle handle, DSPLIB_F32 *pState, DSPLIB_F32 *pOut);

DSPLIB_STATUS
DSPLIB_cascadeBiquadCoeffSmoothing_init_ci(DSPLIB_kernelHandle                                handle,
                                           const DSPLIB_bufParams2D_t                        *bufParamsState,
                                           const DSPLIB_bufParams2D_t                        *bufParamsOut,
                                           const DSPLIB_cascadeBiquadCoeffSmoothing_InitArgs *pKerInitArgs);

void DSPLIB_cascadeBiquadCoeffSmoothing_exec_ci(DSPLIB_kernelHandle handle, DSPLIB_F32 *pState, DSPLIB_F32 *pOut);

#endif /* DSPLIB_CASCADE_BIQUAD_COEFF_SMOOTHING_PRIV_H_ */
