/* SmartBand ble_ancs - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef BLE_ANCS_H
#define BLE_ANCS_H
#include "band_types.h"
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

/* iOS ANCS client (plan 23.5): category filter + callback into svc_notify. */
typedef enum { ANCS_CAT_OTHER=0, ANCS_CAT_INCOMING_CALL, ANCS_CAT_MISSED_CALL,
    ANCS_CAT_VOICEMAIL, ANCS_CAT_SOCIAL, ANCS_CAT_SCHEDULE, ANCS_CAT_EMAIL,
    ANCS_CAT_NEWS, ANCS_CAT_HEALTH, ANCS_CAT_BUSINESS, ANCS_CAT_LOCATION,
    ANCS_CAT_ENTERTAINMENT, ANCS_CAT_COUNT } ancs_category_t;
typedef struct { uint32_t uid; uint8_t category; char title[32];
                 char app[24]; } ancs_notif_t;
int ble_ancs_init(void);
int ble_ancs_set_filter(uint32_t category_mask);
uint32_t ble_ancs_filter(void);
int ble_ancs_register_cb(void (*cb)(const ancs_notif_t *n, void *ctx), void *ctx);
int ble_ancs_inject(const ancs_notif_t *n); /* ANCS parse result / host test */

#ifdef __cplusplus
}
#endif
#endif
