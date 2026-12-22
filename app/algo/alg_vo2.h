/* alg_vo2: VO2max estimate, mL/kg/min (plan 24.9, 30.15).
 * Sub-maximal walk extrapolation (ACSM walking equation + HR-reserve
 * scaling) when walk data is usable; Uth-Sorensen HR-ratio estimate
 * (15.3 * HRmax/HRrest) as fallback. Wellness trend, not a lab value. */
#ifndef ALG_VO2_H
#define ALG_VO2_H
#include "alg_common.h"
#ifdef __cplusplus
extern "C" {
#endif

/* hr_max <= 0 estimates 220 - age. walk_speed_mps/walk_hr <= 0 selects
 * the HR-ratio fallback. Returns 0 if inputs are unusable. */
float vo2_estimate(const user_profile_t *u, float hr_rest, float hr_max,
                   float walk_speed_mps, float walk_hr);

#ifdef __cplusplus
}
#endif
#endif
