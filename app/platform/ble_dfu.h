/* SmartBand ble_dfu - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef BLE_DFU_H
#define BLE_DFU_H
#include "band_types.h"
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

/* DFU via Zephyr SMP/mcumgr (plan 6/9/23.5). Gate logic host-testable. */
#include "ble_core.h"
#define BLE_DFU_SVC_UUID "ba9d0010-7f3a-4c2e-9d1b-2e5a6c8f0001"
#define BLE_DFU_CHAR_UUID "ba9d0011-7f3a-4c2e-9d1b-2e5a6c8f0001"
#define BLE_DFU_MIN_SOC_PCT 30
int ble_dfu_init(void);
int ble_dfu_update_gate(uint8_t soc_pct, bool thermal_limit, bool bonded);
bool ble_dfu_allowed(void); /* soc>30, no thermal limit, bonded */
int ble_dfu_confirm_image(void); /* after self-test passes (MCUboot) */
bool ble_dfu_image_confirmed(void);
const gatt_char_t *ble_dfu_chars(void); size_t ble_dfu_n_chars(void);

#ifdef __cplusplus
}
#endif
#endif
