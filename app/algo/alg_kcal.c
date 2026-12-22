#include "alg_kcal.h"

float kcal_bmr_per_day(const user_profile_t *u)
{
    if (!u || u->weight_kg <= 0.0f) return 0.0f;
    float s = u->sex ? 5.0f : -161.0f;
    return 10.0f * u->weight_kg + 6.25f * (float)u->height_cm -
           5.0f * (float)u->age_years + s;
}

static float met_for(act_class_t c, float cadence_spm)
{
    float met;
    switch (c) {
    case ACT_WALK:   met = 3.5f; break;
    case ACT_RUN:    met = 8.0f; break;
    case ACT_CYCLE:  met = 6.0f; break;
    case ACT_STAIRS: met = 8.0f; break;
    default:         met = 1.0f; break; /* still / unknown */
    }
    /* Cadence adjustment around the class-typical cadence. */
    if ((c == ACT_WALK || c == ACT_RUN) && cadence_spm > 0.0f) {
        float typical = (c == ACT_WALK) ? 110.0f : 170.0f;
        met *= alg_clampf(cadence_spm / typical, 0.6f, 1.6f);
    }
    return met;
}

float kcal_per_min(const user_profile_t *u, float hr_bpm, bool hr_valid,
                   act_class_t c, float cadence_spm)
{
    if (!u || u->weight_kg <= 0.0f) return 0.0f;
    /* MET model: kcal/min = MET * 3.5 * kg / 200 */
    float kcal_met = met_for(c, cadence_spm) * 3.5f * u->weight_kg / 200.0f;
    float kcal = kcal_met;
    float hr_rest = u->hr_rest_bpm ? (float)u->hr_rest_bpm : 60.0f;
    if (hr_valid && hr_bpm > hr_rest + 15.0f) {
        /* Keytel et al. HR model, kJ/min -> kcal/min */
        float kj;
        if (u->sex)
            kj = -55.0969f + 0.6309f * hr_bpm + 0.1988f * u->weight_kg +
                 0.2017f * (float)u->age_years;
        else
            kj = -20.4022f + 0.4472f * hr_bpm - 0.1263f * u->weight_kg +
                 0.074f * (float)u->age_years;
        float kcal_hr = kj / 4.184f;
        /* HR model wins at steady elevated HR; keep MET as a floor so
         * a low HR reading during hard work cannot under-report. */
        if (kcal_hr > kcal) kcal = kcal_hr;
    }
    float floor_kcal = kcal_bmr_per_day(u) / 1440.0f;
    return alg_clampf(kcal, floor_kcal, 25.0f);
}
