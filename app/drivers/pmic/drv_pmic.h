/* drv_pmic - charger/PMIC driver (plan ch.22.4). The plan API carries
 * no device handle; the platform slice binds the chosen PMIC (I2C).
 * Host builds: hardware calls return BAND_ENODEV after validation;
 * status decoding and charge-current rounding are pure and real. */
#ifndef DRV_PMIC_H
#define DRV_PMIC_H
#include <stdint.h>
#include <stdbool.h>
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CHG_NONE = 0, CHG_PRECHARGE, CHG_CC, CHG_CV, CHG_DONE, CHG_FAULT
} chg_state_t;
typedef void (*pmic_cb_t)(chg_state_t s, void *ctx);

/* ---- plan ch.22.4 public API ---- */
int pmic_init(void);
int pmic_get_charge_state(chg_state_t *s);
int pmic_set_charge_current_ma(uint16_t ma);
int pmic_enter_ship_mode(void);
int pmic_enable_vled_boost(bool on); /* 5 V rail for green LED, if fitted */
int pmic_irq_register(pmic_cb_t cb, void *ctx);

/* ---- pure logic (host-testable) ---- */

/* Status-register layout assumed for the chosen charger; remap the
 * bit positions here when the PMIC is frozen. */
#define PMIC_ST_VBUS_PRESENT (1u << 0)
#define PMIC_ST_PRECHARGE    (1u << 1)
#define PMIC_ST_CC           (1u << 2)
#define PMIC_ST_CV           (1u << 3)
#define PMIC_ST_DONE         (1u << 4)
#define PMIC_ST_FAULT        (1u << 7)

chg_state_t pmic_charge_state_from_status(uint8_t status_reg);
bool pmic_is_charging(chg_state_t s);

/* Charge current limits for the band cell; step 10 mA. */
#define PMIC_CHARGE_MA_MIN 10u
#define PMIC_CHARGE_MA_MAX 500u
#define PMIC_CHARGE_MA_STEP 10u
int pmic_validate_charge_current_ma(uint16_t ma);
/* Clamp + round down to the step (never above the request). */
uint16_t pmic_round_charge_current_ma(uint16_t ma);

/* Feed a newly observed state: fires the registered callback only on
 * a change. Used by the IRQ/work handler and by host tests. */
void pmic_notify_state(chg_state_t s);
chg_state_t pmic_last_state(void);

#ifdef __cplusplus
}
#endif
#endif
