/* drv_fuelgauge - battery fuel gauge (plan ch.22.4). Simple ADC
 * divider variant: SoC from a Li-ion discharge LUT on voltage,
 * corrected for average load current and low-pass filtered so the
 * percent does not jump. A gauge IC can replace the internals behind
 * the same API. Host: hardware calls BAND_ENODEV, LUT/filter real. */
#ifndef DRV_FUELGAUGE_H
#define DRV_FUELGAUGE_H
#include <stdint.h>
#include <stdbool.h>
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

/* ---- plan ch.22.4 public API ---- */
int fg_init(void);
int fg_get_vbat_mv(uint16_t *mv);
int fg_get_soc_pct(uint8_t *soc);
int fg_get_temp_c_x10(int16_t *t); /* battery NTC */

/* ---- pure logic (host-testable) ---- */

/* Assumed internal resistance for load compensation: the terminal
 * voltage sags by load_ma * R, so the LUT sees vbat + sag. */
#define FG_R_INT_MOHM 150u

/* SoC percent (0..100) for a terminal voltage under load_ma average
 * load (0 when idle/charging). Monotonic, clamped at both ends. */
uint8_t fg_soc_from_vbat_mv(uint16_t mv, uint16_t load_ma);

/* Slew-limited filter: at most 1 % per update after the first, so a
 * load step never makes the displayed percent jump (ch.22.4). */
typedef struct { uint8_t soc; bool init; } fg_soc_filter_t;
void fg_soc_filter_init(fg_soc_filter_t *f);
uint8_t fg_soc_filter_update(fg_soc_filter_t *f, uint8_t raw_soc);

/* Battery NTC: 10 kOhm @ 25 C, beta 3950. Returns degC x10. */
int fg_temp_c_x10_from_ntc_ohms(uint32_t ohms, int16_t *t_x10);

#ifdef __cplusplus
}
#endif
#endif
