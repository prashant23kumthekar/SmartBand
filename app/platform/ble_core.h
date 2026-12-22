/* SmartBand ble_core - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef BLE_CORE_H
#define BLE_CORE_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#include "sec_keys.h"
#ifdef __cplusplus
extern "C" {
#endif

/* BLE core state + GATT table types (plan 6/23.5). Vendor 128-bit UUID base
 * below is a placeholder to be replaced with the registered company base
 * before production; spec/band_gatt.yaml carries the same strings. */
#define BAND_SVC_UUID   "ba9d0001-7f3a-4c2e-9d1b-2e5a6c8f0001"
#define BAND_CMD_UUID   "ba9d0002-7f3a-4c2e-9d1b-2e5a6c8f0001"
#define BAND_EVT_UUID   "ba9d0003-7f3a-4c2e-9d1b-2e5a6c8f0001"
#define BAND_DATA_UUID  "ba9d0004-7f3a-4c2e-9d1b-2e5a6c8f0001"
#define BAND_LIVE_UUID  "ba9d0005-7f3a-4c2e-9d1b-2e5a6c8f0001"
#define BAND_CONFIG_UUID "ba9d0006-7f3a-4c2e-9d1b-2e5a6c8f0001"
#define BAND_DEBUG_UUID "ba9d0007-7f3a-4c2e-9d1b-2e5a6c8f0001"
#define GATT_PROP_READ 0x02
#define GATT_PROP_WRITE 0x08
#define GATT_PROP_NOTIFY 0x10
#define GATT_PERM_ENC_AUTH 0x03 /* encrypted + authenticated link required */
typedef struct { const char *uuid; uint8_t props, perm; const char *name; }
    gatt_char_t;
typedef struct { const char *uuid; const gatt_char_t *chars; size_t n_chars;
                 const char *name; } gatt_service_t;
typedef enum { ADV_OFF=0, ADV_SLOW, ADV_FAST } ble_adv_mode_t;
typedef enum { BLE_SPEED_IDLE=0, BLE_SPEED_SYNC } ble_speed_t;
int ble_core_init(void);
int ble_core_start_adv(ble_adv_mode_t m);
int ble_core_stop_adv(void);
ble_adv_mode_t ble_core_adv_mode(void);
uint16_t ble_core_adv_interval_ms(void); /* slow 1000, fast 100 (plan 6) */
int ble_core_set_connected(bool connected, bool bonded, uint64_t t_us);
bool ble_core_connected(void);
bool ble_core_bonded(void);
int ble_core_disconnect(uint64_t t_us);
int ble_core_set_speed(ble_speed_t s);
ble_speed_t ble_core_speed(void);
uint16_t ble_core_conn_interval_ms(void); /* idle 500, sync 30 */
int ble_core_set_mtu(uint16_t mtu);
uint16_t ble_core_mtu(void);              /* ATT MTU, default 23, sync 247 */
uint16_t ble_core_max_payload(void);      /* mtu-3 */
int ble_core_set_oob(const uint8_t key[16]);
int ble_core_clear_bonds(void);
const gatt_service_t *ble_core_gatt_table(size_t *n_services);

#ifdef __cplusplus
}
#endif
#endif
