/* SmartBand ble_band_svc - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef BLE_BAND_SVC_H
#define BLE_BAND_SVC_H
#include "band_types.h"
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Custom Band Service: CMD/EVT/DATA/LIVE/CONFIG/DEBUG_RAW (plan 6/23.5).
 * CMD frame: [opcode, req_id, payload...]; EVT: [req_id, status, payload...].
 * Feature owners register opcode handlers at init; this module stays
 * feature-free. Sync chunking (DATA): credit window, ACK/retransmit. */
#include "ble_core.h"
#include "store_log.h"
typedef enum { OP_GET_INFO=0x01, OP_SET_TIME, OP_SET_PROFILE,
    OP_START_WORKOUT, OP_STOP_WORKOUT, OP_START_SPOT_SPO2, OP_SET_ALARMS,
    OP_SET_GOALS, OP_FIND_BAND, OP_SYNC_BEGIN, OP_SYNC_ACK, OP_ERASE_UPTO,
    OP_ENTER_DFU, OP_FACTORY_RESET, OP_NOTIFY_PUSH,
    /* Rev B additions (ch.39) */
    OP_SET_OPTICAL_CFG, OP_START_FIT_CHECK, OP_START_RHYTHM_SPOT,
    OP_READ_STRIP, OP_SET_PROX_THRESH } band_opcode_t;
typedef int (*band_cmd_handler_t)(const uint8_t *req, size_t len,
                                  uint8_t *rsp, size_t *rsp_len);
typedef struct { uint16_t hr_x10; uint32_t steps; uint8_t act_cls, batt, wear; }
    live_pkt_t;
#define BLE_SYNC_WINDOW 16
#define BLE_SYNC_CHUNK_HDR 11 /* seq_first u32, seq_last u32, len u16, crc? no:
                                 len includes records; +flags u8 = 11 with crc16
                                 appended after payload */
int ble_band_svc_init(void);
int ble_band_svc_register_cmd(uint8_t opcode, band_cmd_handler_t h);
int ble_band_svc_dispatch(const uint8_t *frame, size_t len,
                          uint8_t *evt_out, size_t cap, size_t *evt_len);
int ble_band_svc_send_event(uint8_t req_id, uint8_t status,
                            const void *p, size_t n);
uint32_t ble_band_svc_event_count(void);
int ble_band_svc_encode_live(const live_pkt_t *p, uint8_t *out, size_t cap);
const gatt_char_t *ble_band_svc_chars(void); size_t ble_band_svc_n_chars(void);
/* Sync state machine over store_log. Chunk wire: [seq_first u32 LE]
 * [seq_last u32][payload_len u16][flags u8][records][crc16 u16]. */
typedef struct { uint32_t next_seq, acked_seq, sent_last; uint8_t in_flight;
                 uint16_t mtu_payload; int active; } ble_sync_t;
int ble_sync_begin(ble_sync_t *s, uint32_t from_seq, uint16_t mtu_payload);
int ble_sync_next_chunk(ble_sync_t *s, uint8_t *out, size_t cap, size_t *len);
int ble_sync_ack(ble_sync_t *s, uint32_t last_good_seq); /* gap => retransmit */
bool ble_sync_done(const ble_sync_t *s);

#ifdef __cplusplus
}
#endif
#endif
