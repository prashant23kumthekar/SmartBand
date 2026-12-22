/* SmartBand svc_spo2 - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_SPO2_H
#define SVC_SPO2_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* SpO2 spot + sleep-continuous (25.4/37.2): SETTLE->COLLECT->median result. */
typedef enum { SPO2_SPOT=0, SPO2_CONTINUOUS } spo2_mode_t;
typedef enum { SPO2_IDLE=0, SPO2_SETTLE, SPO2_COLLECT, SPO2_DONE,
               SPO2_FAIL } spo2_state_t;
int svc_spo2_init(void); int svc_spo2_enable(bool on); bool svc_spo2_enabled(void);
int svc_spo2_set_mode(spo2_mode_t m);
int svc_spo2_start_spot(uint16_t duration_s, uint64_t t_us);
int svc_spo2_cancel(void);
int svc_spo2_on_sample(const spo2_result_t *s); /* per-second algo output */
spo2_state_t svc_spo2_state(void);
int svc_spo2_get_last(spo2_result_t *r);

#ifdef __cplusplus
}
#endif
#endif
