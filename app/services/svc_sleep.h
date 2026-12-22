/* SmartBand svc_sleep - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_SLEEP_H
#define SVC_SLEEP_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Sleep epochs (25.7): 30 s epoch heuristic staging; final staging in app.
 * Appends SLEEP_EPOCH record when store enabled via svc_sleep_set_store(). */
int svc_sleep_init(void); int svc_sleep_enable(bool on); bool svc_sleep_enabled(void);
int svc_sleep_set_store(bool on);
int svc_sleep_on_epoch(uint64_t t_us, uint32_t utc_s, uint16_t act_count,
                       uint8_t hr, uint16_t rmssd_ms, wear_state_t wear);
int svc_sleep_get(sleep_state_t *s);
uint32_t svc_sleep_minutes(void);

#ifdef __cplusplus
}
#endif
#endif
