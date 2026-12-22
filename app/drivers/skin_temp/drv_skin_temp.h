/* drv_skin_temp - optional skin temperature sensor (plan ch.22.5,
 * e.g. TMP117 on I2C). Distinct from the MAX86141 die temperature,
 * which is only for LED-wavelength compensation. Host: hardware
 * calls return BAND_ENODEV; conversion/validation are pure and real. */
#ifndef DRV_SKIN_TEMP_H
#define DRV_SKIN_TEMP_H
#include <stdint.h>
#include <stdbool.h>
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

/* TMP117 register subset. */
#define SKIN_TEMP_I2C_ADDR     0x48u
#define SKIN_TEMP_REG_RESULT   0x00u
#define SKIN_TEMP_REG_CONFIG   0x01u
#define SKIN_TEMP_REG_DEVICE_ID 0x0Fu
#define SKIN_TEMP_DEVICE_ID    0x0117u

/* ---- plan ch.22.5 public API ---- */
int skin_temp_init(void);
int skin_temp_read_c_x100(int16_t *t);
int skin_temp_set_rate(uint16_t period_s);

/* ---- pure logic (host-testable) ---- */

/* TMP117 LSB = 0.0078125 C (1/128), so degC x100 = raw * 100 / 128. */
int16_t skin_temp_raw_to_c_x100(int16_t raw);
/* Plausible skin range; outside it the reading is a fault, not data. */
bool skin_temp_plausible_c_x100(int16_t t_x100);
int skin_temp_validate_rate(uint16_t period_s); /* 1..3600 s */
uint16_t skin_temp_get_rate(void);

#ifdef __cplusplus
}
#endif
#endif
