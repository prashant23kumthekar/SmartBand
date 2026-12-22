/* SmartBand svc_hrv - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_HRV_H
#define SVC_HRV_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* HRV (25.3): real RMSSD/SDNN/pNN50 over collected IBIs; publishes chan_hrv
 * only when >=90% beats valid (v0.6 gate, band_config.h). */
#include "band_config.h"
int svc_hrv_init(void); int svc_hrv_enable(bool on); bool svc_hrv_enabled(void);
int svc_hrv_on_beat(const beat_t *b); /* also republishes chan_beat */
int svc_hrv_compute(uint64_t t_us, hrv_window_t *out); /* + publish if valid */
int svc_hrv_get_last(hrv_window_t *w);
void svc_hrv_reset_window(void);

#ifdef __cplusplus
}
#endif
#endif
