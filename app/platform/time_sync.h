/* SmartBand time_sync - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef TIME_SYNC_H
#define TIME_SYNC_H
#include "band_types.h"
#include "band_err.h"
#include "band_clock.h"
#ifdef __cplusplus
extern "C" {
#endif

/* UTC + drift correction (plan 23.3). Each sync re-estimates RTC drift in
 * ppm from the previous sync; utc_now_at() applies the correction so error
 * between syncs is bounded by drift-estimate error, not raw crystal ppm. */
int time_sync_init(void);
int time_set_utc(uint32_t utc_s, int16_t tz_min, uint64_t mono_us);
uint32_t time_utc_now_at(uint64_t mono_us);
uint32_t time_utc_now(void); /* via band_clock_us() */
int16_t time_tz_min(void);
bool time_is_valid(void);
int32_t time_drift_ppm(void);
int time_local_hms_at(uint64_t mono_us, uint8_t *h, uint8_t *m, uint8_t *s);

#ifdef __cplusplus
}
#endif
#endif
