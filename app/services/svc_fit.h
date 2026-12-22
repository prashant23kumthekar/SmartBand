/* SmartBand svc_fit - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_FIT_H
#define SVC_FIT_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Fit/tightness coach (37.2): PI/DC/ambient table -> chan_fit. */
typedef enum { FITC_UNKNOWN=0, FITC_LOOSE, FITC_OK, FITC_TIGHT } fit_class_t;
typedef struct { uint16_t pi_x100; uint32_t dc; uint8_t ambient_pct;
                 uint8_t motion; } fit_input_t;
int svc_fit_init(void); int svc_fit_enable(bool on); bool svc_fit_enabled(void);
fit_class_t svc_fit_evaluate(const fit_input_t *in);
int svc_fit_start_check(uint8_t seconds);
int svc_fit_on_input(uint64_t t_us, const fit_input_t *in);
int svc_fit_get(fit_status_t *s);

#ifdef __cplusplus
}
#endif
#endif
