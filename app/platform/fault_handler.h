/* SmartBand fault_handler - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef FAULT_HANDLER_H
#define FAULT_HANDLER_H
#include "band_types.h"
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Heartbeat watchdog + fault record (plan 23.6/10). Watchdog is fed only
 * when every registered heartbeat is fresh; stale mask names the culprit. */
typedef enum { HB_ACQ=0, HB_DSP, HB_ACTIVITY, HB_APP, HB_SYNC, HB_UI,
               HB_COUNT } hb_id_t;
typedef enum { RESET_POWER_ON=0, RESET_WATCHDOG, RESET_FAULT, RESET_SOFT,
               RESET_BROWNOUT } reset_reason_t;
typedef struct { reset_reason_t reason; uint32_t pc, lr;
                 uint64_t uptime_us; uint8_t hb_stale_mask; } reset_info_t;
#define FAULT_REC_PAYLOAD_LEN 23
int fault_init(void);
int fault_register_thread(hb_id_t id, uint32_t timeout_ms, uint64_t now_us);
void fault_heartbeat(hb_id_t id, uint64_t now_us);
uint8_t fault_stale_mask(uint64_t now_us);
bool fault_watchdog_feed_ok(uint64_t now_us);
int fault_record(const reset_info_t *r, uint8_t *out, size_t cap, size_t *len);
int fault_decode_record(const uint8_t *p, size_t len, reset_info_t *r);
int fault_set_last_reset(const reset_info_t *r);
int fault_get_last_reset(reset_info_t *r);

#ifdef __cplusplus
}
#endif
#endif
