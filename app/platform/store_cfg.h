/* SmartBand store_cfg - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef STORE_CFG_H
#define STORE_CFG_H
#include "band_types.h"
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Config KV over caller RAM buffer (NVS on internal flash on target, 23.4). */
typedef struct { uint8_t age, sex, height_cm; uint16_t weight_dkg;
                 uint8_t hr_max, wrist; } user_profile_t;
typedef struct { uint16_t steps; uint16_t active_min; uint16_t sleep_min; } goals_t;
typedef struct { uint8_t enabled, days_mask, hour, min;
                 uint8_t smart_window_min; } alarm_t; /* days_mask bit0=Mon */
typedef struct { user_profile_t user; goals_t goals; alarm_t alarms[8];
                 uint8_t sedentary_min, sleep_start_h, sleep_end_h;
                 uint32_t notif_mask; uint8_t haptic_pct; } band_cfg_t;
enum { CFG_KEY_BAND=1, CFG_KEY_USER=2, CFG_KEY_GOALS=3, CFG_KEY_ALARMS=4 };
int store_cfg_init(uint8_t *buf, size_t bytes); /* loads or installs defaults */
const band_cfg_t *store_cfg_get(void);
int store_cfg_update(const band_cfg_t *c);      /* validates, commits, notifies */
int store_cfg_register_cb(void (*cb)(const band_cfg_t *c, void *ctx), void *ctx);
int store_cfg_kv_set(uint16_t key, const void *val, uint16_t len);
int store_cfg_kv_get(uint16_t key, void *out, uint16_t cap, uint16_t *len_out);
void store_cfg_defaults(band_cfg_t *c);

#ifdef __cplusplus
}
#endif
#endif
