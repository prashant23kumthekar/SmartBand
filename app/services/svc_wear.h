/* SmartBand svc_wear - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_WEAR_H
#define SVC_WEAR_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Hardware-proximity wear detection (plan 37.1, replaces 25.1). */
typedef struct { uint32_t dc_min, dc_max; uint16_t pi_min_x100; } wear_thr_t;
int svc_wear_init(void); int svc_wear_enable(bool on); bool svc_wear_enabled(void);
wear_state_t svc_wear_get(void);
int svc_wear_set_thresholds(const wear_thr_t *t);
int svc_wear_set_prox(uint8_t thresh_x2048, uint8_t pilot_pa);
int svc_wear_rearm_prox(void); /* back to AFE proximity mode */
bool svc_wear_prox_armed(void);
/* Probe input: prox event + perfusion/DC check, 3 consecutive to declare ON;
 * PI collapsed + DC low for 5 probes declares OFF. Publishes chan_wear. */
int svc_wear_on_probe(uint64_t t_us, bool prox, uint32_t dc, uint16_t pi_x100);

#ifdef __cplusplus
}
#endif
#endif
