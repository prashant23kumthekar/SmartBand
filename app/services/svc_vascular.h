/* SmartBand svc_vascular - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_VASCULAR_H
#define SVC_VASCULAR_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Vascular/PWA summary (37.2): median PWV over rest beats -> chan_vascular.
 * Wellness trend only, not blood pressure. */
int svc_vascular_init(void); int svc_vascular_enable(bool on);
bool svc_vascular_enabled(void);
int svc_vascular_on_sample(uint64_t t_us, uint16_t pwv_ms, uint8_t quality);
int svc_vascular_publish(uint64_t t_us);
int svc_vascular_get(vascular_summary_t *s);

#ifdef __cplusplus
}
#endif
#endif
