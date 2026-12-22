/* SmartBand pwr_mgr - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef PWR_MGR_H
#define PWR_MGR_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Power state + LED current caps (plan 23.2). Publishes chan_power on
 * change (2% hysteresis) and via pwr_publish() once per minute. */
typedef enum { PWR_NORMAL=0, PWR_LOW, PWR_CRITICAL, PWR_CHARGING, PWR_FAULT } pwr_state_t;
typedef enum { PWR_LED_GREEN=0, PWR_LED_RED, PWR_LED_IR } pwr_led_t;
#define PWR_LOW_PCT 10
#define PWR_CRITICAL_PCT 5
#define PWR_HYSTERESIS_PCT 2
#define PWR_THERMAL_LIMIT_C_X10 450
int pwr_init(void);
int pwr_update(uint8_t soc_pct, bool charging, int16_t temp_c_x10, uint64_t t_us);
pwr_state_t pwr_state(void);
int pwr_get_soc(uint8_t *pct);
bool pwr_is_charging(void);
bool pwr_is_low_batt(void);      /* LOW or CRITICAL, not charging */
uint8_t pwr_led_cap_ma(pwr_led_t led); /* f(soc, thermal): green headroom */
int pwr_set_thermal_limit(int16_t t_c_x10);
int pwr_request_ship_mode(void); /* only when not charging; target: PMIC ship */
int pwr_publish(uint64_t t_us);
band_profile_t pwr_profile_hint(void); /* PROF_LOW_BATT when critical */

#ifdef __cplusplus
}
#endif
#endif
