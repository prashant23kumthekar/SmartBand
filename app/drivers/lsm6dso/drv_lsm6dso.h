/* drv_lsm6dso - LSM6DSO IMU driver (plan ch.22.2). FIFO batching,
 * embedded functions (pedometer/tap/tilt/wake/free-fall) and MLC/FSM
 * programs. Opaque dev pointer (Zephyr: const struct i2c_dt_spec *,
 * I2C 0x6A) so the header compiles on host; host hardware calls return
 * BAND_ENODEV after validation, pure decode/scaling helpers are real.
 * imu_evt_t / imu_evt_type_t come from band_types.h (ch.21.2). */
#ifndef DRV_LSM6DSO_H
#define DRV_LSM6DSO_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "band_types.h"
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef const void *lsm6dso_dev_t; /* Zephyr: const struct i2c_dt_spec * */

typedef enum {
    IMU_MODE_OFF = 0,
    IMU_MODE_LP26,          /* accel 26 Hz LP, gyro off, embedded fns on */
    IMU_MODE_MOTION104,     /* accel 104 Hz +/-4 g, FIFO continuous */
    IMU_MODE_WORKOUT_6AX104 /* + gyro 104 Hz +/-500 dps */
} imu_mode_t;

typedef void (*imu_irq_cb_t)(uint64_t t_us, uint8_t pin, void *ctx);

typedef struct { uint8_t reg; uint8_t val; } imu_ucf_entry_t;
typedef struct {
    const imu_ucf_entry_t *entries; /* ST MLC/FSM tool write list */
    size_t n;
    uint32_t version;
    uint32_t checksum; /* FNV-1a over version + entries, see below */
} imu_ucf_t;

typedef struct {
    uint32_t irq, fifo_ovf, i2c_err, bad_tag, reinit;
    uint16_t fifo_words_last;
} imu_diag_t;

/* ---- plan ch.22.2 public API ---- */
int lsm6dso_drv_init(lsm6dso_dev_t dev); /* WHO_AM_I == 0x6C, BDU, IF_INC */
int lsm6dso_drv_set_mode(lsm6dso_dev_t dev, imu_mode_t m);
int lsm6dso_drv_irq_register(lsm6dso_dev_t dev, imu_irq_cb_t cb, void *ctx);
int lsm6dso_drv_drain(lsm6dso_dev_t dev, imu_sample_t *o, size_t max,
                      size_t *n);
int lsm6dso_drv_read_events(lsm6dso_dev_t dev, imu_evt_t *o, size_t max,
                            size_t *n);
int lsm6dso_drv_get_steps(lsm6dso_dev_t dev, uint16_t *steps);
int lsm6dso_drv_reset_steps(lsm6dso_dev_t dev);
int lsm6dso_drv_load_embedded(lsm6dso_dev_t dev, const imu_ucf_t *prog);
int lsm6dso_drv_set_fifo_watermark(lsm6dso_dev_t dev, uint16_t words);
int lsm6dso_drv_get_diag(lsm6dso_dev_t dev, imu_diag_t *d);

/* ---- pure logic (host-testable) ---- */

typedef enum {
    LSM_TAG_EMPTY = 0x00,
    LSM_TAG_GYRO = 0x01,
    LSM_TAG_ACCEL = 0x02,
    LSM_TAG_TEMP = 0x03,
    LSM_TAG_TIMESTAMP = 0x04,
    LSM_TAG_CFG_CHANGE = 0x05
} lsm6dso_fifo_tag_t;

typedef struct {
    lsm6dso_fifo_tag_t tag;
    uint8_t cnt;          /* TAG_CNT, increments per sensor set */
    int16_t v[3];         /* raw x/y/z for accel/gyro/temp words */
    uint32_t timestamp;   /* 25 us ticks for timestamp words */
} lsm6dso_fifo_word_t;

int lsm6dso_decode_fifo_word(const uint8_t b[7], lsm6dso_fifo_word_t *out);

/* Scaling to band units: accel mg, gyro 0.01 dps (band_types.h).
 * fs_g in {2,4,8,16}; fs_dps in {125,250,500,1000,2000}.
 * Invalid range returns 0. Results clamp to int16. */
int16_t lsm6dso_accel_raw_to_mg(int16_t raw, uint8_t fs_g);
int16_t lsm6dso_gyro_raw_to_cdps(int16_t raw, uint16_t fs_dps);

/* Assemble samples from tagged FIFO bytes: one sample per accel word,
 * carrying the most recent gyro word. Back-timestamped from t_end_us
 * at odr_hz. diag may be NULL. */
int lsm6dso_decode_fifo(const uint8_t *bytes, size_t n_words,
                        uint8_t fs_g, uint16_t fs_dps, uint16_t odr_hz,
                        uint64_t t_end_us, imu_sample_t *out, size_t max,
                        size_t *n, imu_diag_t *diag);

typedef struct {
    uint16_t accel_odr_hz, gyro_odr_hz;
    uint8_t fs_g;
    uint16_t fs_dps;
    uint16_t fifo_watermark; /* words; 0 = FIFO off */
} imu_mode_cfg_t;
int lsm6dso_mode_cfg(imu_mode_t m, imu_mode_cfg_t *cfg);

uint32_t lsm6dso_ucf_checksum(const imu_ucf_t *prog);
int lsm6dso_ucf_validate(const imu_ucf_t *prog);
/* Built-in mlc_activity.h / fsm_fall.h programs pass checksum. */
bool lsm6dso_embedded_programs_valid(void);

#ifdef __cplusplus
}
#endif
#endif
