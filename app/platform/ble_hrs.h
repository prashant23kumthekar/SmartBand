/* SmartBand ble_hrs - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef BLE_HRS_H
#define BLE_HRS_H
#include "band_types.h"
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Heart Rate Service 0x180D + optional Pulse Oximeter 0x1822 (plan 6/23.5).
 * HR Measurement 0x2A37 payload encode/decode is host-testable. */
#include "ble_core.h"
int ble_hrs_init(void);
int ble_hrs_enable(bool on);
bool ble_hrs_enabled(void);
/* flags: bit0 HR u16, bit1-2 contact (2=detected), bit4 RR present.
 * rr_1024: RR intervals in 1/1024 s units. Returns payload len or <0. */
int ble_hrs_encode(uint8_t *out, size_t cap, uint16_t hr_bpm,
                   const uint16_t *rr_1024, uint8_t n_rr, bool contact);
int ble_hrs_decode(const uint8_t *p, size_t len, uint16_t *hr_bpm,
                   uint16_t *rr_1024, uint8_t cap_rr, uint8_t *n_rr,
                   bool *contact);
int ble_hrs_notify(uint16_t hr_bpm, const uint16_t *rr_1024, uint8_t n_rr,
                   bool contact); /* encodes + counts; target: GATT notify */
uint32_t ble_hrs_notify_count(void);
const gatt_char_t *ble_hrs_chars(void); size_t ble_hrs_n_chars(void);
const gatt_char_t *ble_hrs_plx_chars(void); size_t ble_hrs_n_plx_chars(void);

#ifdef __cplusplus
}
#endif
#endif
