/* SmartBand svc_notify - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_NOTIFY_H
#define SVC_NOTIFY_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Notifications (25.11): category mask, DND, rate limit -> chan_ui.
 * Fall/alarm categories bypass DND. */
typedef struct { uint8_t category; char title[32]; char app[24]; } notif_t;
#define NOTIF_CAT_FALL 0xF0
#define NOTIF_CAT_ALARM 0xF1
int svc_notify_init(void); int svc_notify_enable(bool on);
bool svc_notify_enabled(void);
int svc_notify_set_mask(uint32_t category_mask);
int svc_notify_set_dnd(bool on);
int svc_notify_push(const notif_t *n, uint64_t t_us);
uint32_t svc_notify_shown(void); uint32_t svc_notify_suppressed(void);

#ifdef __cplusplus
}
#endif
#endif
