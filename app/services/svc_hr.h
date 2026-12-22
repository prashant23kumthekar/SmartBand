/* SmartBand svc_hr - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_HR_H
#define SVC_HR_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* HR service (25.2): validates algo HR (warm-up/SQI), publishes chan_hr 1 Hz. */
typedef enum { HR_MODE_CONTINUOUS=0, HR_MODE_WINDOWED } hr_mode_t;
int svc_hr_init(void); int svc_hr_enable(bool on); bool svc_hr_enabled(void);
int svc_hr_set_mode(hr_mode_t m);
int svc_hr_on_result(const hr_result_t *r); /* from alg_hr_track chain */
int svc_hr_get_last(hr_result_t *r);

#ifdef __cplusplus
}
#endif
#endif
