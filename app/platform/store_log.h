/* SmartBand store_log - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef STORE_LOG_H
#define STORE_LOG_H
#include "band_types.h"
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Append-only record log on external 4 MB NOR, 4 KB sectors (plan 7/23.4).
 * Host/target-shared logic runs over a caller-supplied buffer simulating NOR:
 * erased=0xFF, records never cross a sector, entering a sector erases it
 * (dropping its oldest records). On target the buffer is the QSPI NOR via
 * FCB; erase/write primitives replace the memset/memcpy here.
 * Wire format (LE): rec_hdr_t{type,ver,len u16,seq u32,utc_s u32} (12 B)
 * + payload[len] + crc16-CCITT (poly 0x1021, init 0xFFFF) over hdr+payload. */
#define REC_MINUTE_STATS 0x01
#define REC_SLEEP_EPOCH  0x02
#define REC_WORKOUT      0x03
#define REC_EVENT        0x04
#define REC_SPOT_SPO2    0x05
#define REC_RAW_CHUNK    0x06
#define REC_VASCULAR     0x07
#define REC_RHYTHM       0x08
#define REC_FIT          0x09
#define REC_LIGHT_HOURLY 0x0A
#define REC_SKIN_TEMP    0x0B
#define REC_BREATH       0x0C
#define REC_RAW_PPG_V2   0x0D
#define REC_GAP          0x0E  /* data-loss / dropped range marker */
#define REC_HDR_LEN 12
#define REC_MINUTE_PAYLOAD_LEN 19 /* v2: +pi_x10,fit,prox_pct (ch.39) */
#define REC_EVENT_PAYLOAD_LEN 14
#define REC_GAP_PAYLOAD_LEN 13
typedef struct { uint8_t type, ver; uint16_t len; uint32_t seq, utc_s; } rec_hdr_t;
typedef struct { uint16_t code; uint32_t arg; uint64_t t_us; } event_rec_t;
typedef struct { uint32_t from_seq, to_seq, dropped; uint8_t reason; } gap_rec_t;
enum { GAP_REASON_OVERWRITE=1, GAP_REASON_FIFO_OVF=2, GAP_REASON_POWER_LOSS=3 };
uint16_t band_crc16(const uint8_t *data, size_t len);
int store_log_init(uint8_t *flash, size_t bytes, size_t sector_bytes);
int store_log_format(void); /* erase all, seq restarts at 1 (factory only) */
int store_log_append(uint8_t type, uint8_t ver, const void *payload, uint16_t len,
                     uint32_t utc_s, uint32_t *seq_out);
int store_log_append_minute(const minute_stats_t *m, uint8_t pi_x10, uint8_t fit,
                            uint8_t prox_pct, uint32_t *seq_out);
int store_log_append_event(const event_rec_t *e, uint32_t utc_s, uint32_t *seq_out);
int store_log_append_gap(const gap_rec_t *g, uint32_t utc_s, uint32_t *seq_out);
/* Copy raw encoded records with seq>=from_seq, oldest first, whole records only. */
int store_log_read(uint32_t from_seq, uint8_t *buf, size_t max,
                   size_t *out_len, uint32_t *last_seq);
int store_log_erase_upto(uint32_t seq); /* erase sectors fully <= seq */
int store_log_range(uint32_t *oldest, uint32_t *newest); /* 0,0 when empty */
size_t store_log_free_bytes(void);
uint32_t store_log_dropped(void); /* records lost to sector overwrite */
/* Decode one encoded record at buf; returns total bytes consumed or <0. */
int store_log_decode(const uint8_t *buf, size_t len, rec_hdr_t *hdr,
                     const uint8_t **payload);
int store_log_decode_minute(const uint8_t *p, uint16_t len, minute_stats_t *m,
                            uint8_t *pi_x10, uint8_t *fit, uint8_t *prox_pct);
int store_log_decode_event(const uint8_t *p, uint16_t len, event_rec_t *e);
int store_log_decode_gap(const uint8_t *p, uint16_t len, gap_rec_t *g);

#ifdef __cplusplus
}
#endif
#endif
