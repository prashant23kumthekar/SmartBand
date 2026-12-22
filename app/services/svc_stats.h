/* SmartBand svc_stats - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_STATS_H
#define SVC_STATS_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Minute aggregation (25.10): real aggregation over the last minute from
 * chan_hr/activity/hrv/spo2/resp/wear/power; publishes chan_minute and
 * appends MINUTE_STATS v2 when store enabled. */
typedef struct { uint32_t steps; uint16_t active_min, sleep_min;
                 uint32_t kcal_x10; uint8_t resting_hr; } daily_t;
int svc_stats_init(void); int svc_stats_enable(bool on); bool svc_stats_enabled(void);
int svc_stats_set_store(bool on);
int svc_stats_on_hr(const hr_result_t *r);
int svc_stats_on_activity(const activity_t *a);
int svc_stats_on_hrv(const hrv_window_t *w);
int svc_stats_on_spo2(const spo2_result_t *s);
int svc_stats_on_resp(const resp_result_t *r);
int svc_stats_on_wear(const wear_evt_t *e);
int svc_stats_on_power(const power_evt_t *e);
int svc_stats_flush(uint32_t utc_s, minute_stats_t *out); /* force minute */
int svc_stats_get_today(daily_t *d);
int svc_stats_get_resting_hr(uint8_t *bpm);
int svc_stats_get_last_minute(minute_stats_t *m);

#ifdef __cplusplus
}
#endif
#endif
