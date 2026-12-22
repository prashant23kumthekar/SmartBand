/* SmartBand svc_activity - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_ACTIVITY_H
#define SVC_ACTIVITY_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Activity (25.6): 16-bit step wrap, cadence, class majority smoothing,
 * sedentary timer. Publishes chan_activity at 1 Hz input cadence. */
typedef struct { act_class_t cls; uint16_t duration_s; } workout_hint_t;
int svc_activity_init(void); int svc_activity_enable(bool on);
bool svc_activity_enabled(void);
int svc_activity_on_steps(uint64_t t_us, uint16_t cumulative_steps,
                          act_class_t mlc_cls);
int svc_activity_get(activity_t *a);
uint32_t svc_activity_sedentary_s(void);
uint32_t svc_activity_total_steps(void);
int svc_activity_workout_hint(workout_hint_t *h);

#ifdef __cplusplus
}
#endif
#endif
