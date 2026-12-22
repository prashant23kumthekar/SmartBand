/* SmartBand store_cal - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef STORE_CAL_H
#define STORE_CAL_H
#include "band_types.h"
#include "band_err.h"
#include "sec_keys.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Factory calibration, written once at end-of-line (plan 23.4/37.1).
 * Floats stored as IEEE-754 bit patterns in the KV value (LE host/target). */
typedef struct { char serial[16]; uint8_t hw_rev; float spo2_a, spo2_b, spo2_c;
                 int8_t led_gain_trim[3]; uint8_t prox_thresh, pilot_pa;
                 uint16_t crc; } cal_data_t;
int store_cal_init(uint8_t *buf, size_t bytes);
int store_cal_get(cal_data_t *c); /* BAND_ENODEV until factory write */
int store_cal_write_factory(const cal_data_t *c, const uint8_t unlock_key[16]);
int store_cal_provision_unlock(const uint8_t key[16]); /* EOL station only */
uint16_t store_cal_crc(const cal_data_t *c);

#ifdef __cplusplus
}
#endif
#endif
