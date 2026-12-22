/* drv_pmic.c - see drv_pmic.h. */
#include "drv_pmic.h"

chg_state_t pmic_charge_state_from_status(uint8_t status_reg)
{
    if (status_reg & PMIC_ST_FAULT) return CHG_FAULT;
    if (!(status_reg & PMIC_ST_VBUS_PRESENT)) return CHG_NONE;
    if (status_reg & PMIC_ST_DONE) return CHG_DONE;
    if (status_reg & PMIC_ST_PRECHARGE) return CHG_PRECHARGE;
    if (status_reg & PMIC_ST_CV) return CHG_CV;
    if (status_reg & PMIC_ST_CC) return CHG_CC;
    return CHG_NONE;
}

bool pmic_is_charging(chg_state_t s)
{
    return s == CHG_PRECHARGE || s == CHG_CC || s == CHG_CV;
}

int pmic_validate_charge_current_ma(uint16_t ma)
{
    if (ma < PMIC_CHARGE_MA_MIN || ma > PMIC_CHARGE_MA_MAX)
        return BAND_EINVAL;
    return BAND_OK;
}

uint16_t pmic_round_charge_current_ma(uint16_t ma)
{
    if (ma < PMIC_CHARGE_MA_MIN) return PMIC_CHARGE_MA_MIN;
    if (ma > PMIC_CHARGE_MA_MAX) ma = PMIC_CHARGE_MA_MAX;
    return (uint16_t)((ma / PMIC_CHARGE_MA_STEP) * PMIC_CHARGE_MA_STEP);
}

static pmic_cb_t cb_fn;
static void *cb_ctx;
static chg_state_t last_state = CHG_NONE;
static bool have_state;

void pmic_notify_state(chg_state_t s)
{
    if (have_state && s == last_state) return;
    last_state = s;
    have_state = true;
    if (cb_fn) cb_fn(s, cb_ctx);
}

chg_state_t pmic_last_state(void) { return last_state; }

int pmic_irq_register(pmic_cb_t cb, void *ctx)
{
    if (!cb) return BAND_EINVAL;
    cb_fn = cb; cb_ctx = ctx;
    return BAND_OK;
}

/* Hardware: no device handle in the plan API, so until the platform
 * slice binds the chosen PMIC these return BAND_ENODEV on every build
 * (after argument validation). */
int pmic_init(void) { return BAND_ENODEV; }

int pmic_get_charge_state(chg_state_t *s)
{
    if (!s) return BAND_EINVAL;
    return BAND_ENODEV;
}

int pmic_set_charge_current_ma(uint16_t ma)
{
    int rc = pmic_validate_charge_current_ma(ma);
    return rc ? rc : BAND_ENODEV;
}

int pmic_enter_ship_mode(void) { return BAND_ENODEV; }

int pmic_enable_vled_boost(bool on)
{
    (void)on;
    return BAND_ENODEV;
}
