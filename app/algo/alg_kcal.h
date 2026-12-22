/* alg_kcal: energy expenditure (plan 24.9, 30.14). BMR by
 * Mifflin-St Jeor; active kcal/min blends the Keytel HR model (when HR
 * is valid and elevated) with a cadence-adjusted MET model. */
#ifndef ALG_KCAL_H
#define ALG_KCAL_H
#include "alg_common.h"
#ifdef __cplusplus
extern "C" {
#endif

float kcal_bmr_per_day(const user_profile_t *u); /* kcal/day */
float kcal_per_min(const user_profile_t *u, float hr_bpm, bool hr_valid,
                   act_class_t c, float cadence_spm);

#ifdef __cplusplus
}
#endif
#endif
