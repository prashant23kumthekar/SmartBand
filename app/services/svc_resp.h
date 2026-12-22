/* SmartBand svc_resp - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_RESP_H
#define SVC_RESP_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Respiration (25.5): smoothed resp rate, publishes chan_resp. */
int svc_resp_init(void); int svc_resp_enable(bool on); bool svc_resp_enabled(void);
int svc_resp_on_result(const resp_result_t *r);
int svc_resp_get_last(resp_result_t *r);

#ifdef __cplusplus
}
#endif
#endif
