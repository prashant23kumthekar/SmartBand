#include "alg_vo2.h"

float vo2_estimate(const user_profile_t *u, float hr_rest, float hr_max,
                   float walk_speed_mps, float walk_hr)
{
    if (hr_rest < 30.0f || hr_rest > 110.0f) return 0.0f;
    if (hr_max <= 0.0f)
        hr_max = u && u->age_years ? 220.0f - (float)u->age_years : 0.0f;
    if (hr_max <= hr_rest + 20.0f) return 0.0f;
    float vo2;
    if (walk_speed_mps > 0.5f && walk_hr > hr_rest + 15.0f &&
        walk_hr < hr_max) {
        float v_m_min = walk_speed_mps * 60.0f;
        float vo2_sub = 0.1f * v_m_min + 3.5f; /* ACSM level walking */
        vo2 = 3.5f + (vo2_sub - 3.5f) * (hr_max - hr_rest) /
                     (walk_hr - hr_rest);
    } else {
        vo2 = 15.3f * hr_max / hr_rest; /* Uth-Sorensen */
    }
    return alg_clampf(vo2, 15.0f, 70.0f);
}
