/* SmartBand svc_fall - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_FALL_H
#define SVC_FALL_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Fall (25.9): free-fall trigger -> confirm window -> prompt -> chan_fall.
 * Button cancel ("I'm OK") before prompt expiry suppresses the alert. */
int svc_fall_init(void); int svc_fall_enable(bool on); bool svc_fall_enabled(void);
int svc_fall_on_imu_evt(const imu_evt_t *e);
int svc_fall_on_impact(uint64_t t_us, uint16_t peak_mg); /* alg_fall output */
int svc_fall_cancel_prompt(void);
int svc_fall_tick(uint64_t t_us); /* expires prompt -> confirmed fall */
bool svc_fall_prompting(void);

#ifdef __cplusplus
}
#endif
#endif
