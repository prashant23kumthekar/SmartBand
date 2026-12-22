/* SmartBand svc_breath - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_BREATH_H
#define SVC_BREATH_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Overnight breathing disturbance (37.2): SpO2 dips >=3% below rolling
 * baseline for 10-90 s count as events; nightly summary -> chan_breath. */
int svc_breath_init(void); int svc_breath_enable(bool on);
bool svc_breath_enabled(void);
int svc_breath_on_spo2(const spo2_result_t *s, bool asleep);
int svc_breath_summary(uint64_t t_us, breath_summary_t *out);
uint16_t svc_breath_events(void);

#ifdef __cplusplus
}
#endif
#endif
