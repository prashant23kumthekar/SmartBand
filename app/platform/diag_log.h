/* SmartBand diag_log - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef DIAG_LOG_H
#define DIAG_LOG_H
#include "band_types.h"
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef enum { DIAG_I2C_ERR=0, DIAG_FIFO_OVF, DIAG_AGC_CHG, DIAG_SENSOR_REINIT,
               DIAG_RESET, DIAG_BLE_DISC, DIAG_DATA_LOSS, DIAG_ALC_OVF,
               DIAG_LED_COMP, DIAG_PROX, DIAG_MAX } diag_id_t;
typedef struct { uint32_t count[DIAG_MAX]; } diag_blob_t;
int diag_init(void);
void diag_inc(diag_id_t id);
void diag_add(diag_id_t id, uint32_t n);
uint32_t diag_get(diag_id_t id);
int diag_snapshot(diag_blob_t *out);
size_t diag_encode(const diag_blob_t *b, uint8_t *out, size_t cap); /* LE u32s */

#ifdef __cplusplus
}
#endif
#endif
