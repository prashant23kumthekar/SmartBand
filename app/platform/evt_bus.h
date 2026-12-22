/* SmartBand evt_bus - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef EVT_BUS_H
#define EVT_BUS_H
#include "band_types.h"
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Thin pub/sub. On Zephyr (__ZEPHYR__) each channel maps 1:1 to a zbus channel
 * defined once in evt_bus.c (ZBUS_CHAN_DEFINE) and evt_pub/evt_sub wrap
 * zbus_chan_pub / observer registration; listeners for short work, message
 * subscribers (own thread) for heavy work (plan 21.2). Host build: synchronous
 * callback registry below - same channel set, payload types and semantics
 * (publish validates payload size, callbacks run in publisher context and
 * must not block). */
typedef enum {
    CHAN_PPG=0, CHAN_IMU, CHAN_IMU_EVT, CHAN_HR, CHAN_BEAT, CHAN_HRV,
    CHAN_SPO2, CHAN_RESP, CHAN_WEAR, CHAN_ACTIVITY, CHAN_SLEEP, CHAN_GESTURE,
    CHAN_FALL, CHAN_POWER, CHAN_BLE, CHAN_CMD, CHAN_PROFILE, CHAN_MINUTE,
    CHAN_UI,
    /* Rev B additions (ch.33) */
    CHAN_PROX, CHAN_VASCULAR, CHAN_RHYTHM, CHAN_BREATH, CHAN_FIT, CHAN_LIGHT,
    CHAN_COUNT
} band_chan_t;
typedef void (*evt_cb_t)(band_chan_t ch, const void *msg, void *ctx);
#define EVT_MAX_SUBS_PER_CHAN 8
int evt_bus_init(void);            /* clears registry (boot / host tests) */
int evt_sub(band_chan_t ch, evt_cb_t cb, void *ctx);
int evt_unsub(band_chan_t ch, evt_cb_t cb, void *ctx);
int evt_pub(band_chan_t ch, const void *msg);          /* size from table */
int evt_pub_len(band_chan_t ch, const void *msg, size_t len);
size_t evt_chan_msg_size(band_chan_t ch);              /* 0 if invalid */
const char *evt_chan_name(band_chan_t ch);
uint32_t evt_pub_count(band_chan_t ch);
uint8_t evt_sub_count(band_chan_t ch);

#ifdef __cplusplus
}
#endif
#endif
