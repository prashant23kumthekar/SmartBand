/* SmartBand svc_light - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_LIGHT_H
#define SVC_LIGHT_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Ambient-light exposure index (37.2): relative index, not lux.
 * Hourly mean/max of direct-ambient exposure -> chan_light. */
int svc_light_init(void); int svc_light_enable(bool on); bool svc_light_enabled(void);
int svc_light_on_ambient(uint32_t amb_counts, uint8_t adc_range);
int svc_light_hourly(uint32_t utc_s, light_hourly_t *out); /* + publish */
int svc_light_get(light_hourly_t *l);

#ifdef __cplusplus
}
#endif
#endif
