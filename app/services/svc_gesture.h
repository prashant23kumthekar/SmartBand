/* SmartBand svc_gesture - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_GESTURE_H
#define SVC_GESTURE_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Gestures (25.8): 500 ms debounce, suppressed in sleep unless policy. */
typedef struct { bool allow_in_sleep, allow_in_workout; } gesture_policy_t;
int svc_gesture_init(void); int svc_gesture_enable(bool on);
bool svc_gesture_enabled(void);
int svc_gesture_set_policy(const gesture_policy_t *p);
int svc_gesture_set_sleeping(bool sleeping);
int svc_gesture_on_imu_evt(const imu_evt_t *e);

#ifdef __cplusplus
}
#endif
#endif
