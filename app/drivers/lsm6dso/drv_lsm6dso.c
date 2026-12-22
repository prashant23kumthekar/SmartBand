/* drv_lsm6dso.c - see drv_lsm6dso.h. */
#include "drv_lsm6dso.h"
#include "lsm6dso_reg.h"
#include "mlc_activity.h"
#include "fsm_fall.h"
#include "band_clock.h"
#include <string.h>

#if defined(__ZEPHYR__)
#include <zephyr/kernel.h>
#include <zephyr/drivers/i2c.h>
#endif

/* ---------------- pure logic ---------------- */

static int16_t rd_le16(const uint8_t *p)
{
    return (int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

int lsm6dso_decode_fifo_word(const uint8_t b[7], lsm6dso_fifo_word_t *out)
{
    if (!b || !out) return BAND_EINVAL;
    memset(out, 0, sizeof(*out));
    out->tag = (lsm6dso_fifo_tag_t)((b[0] >> LSM6DSO_TAG_SHIFT) &
                                    LSM6DSO_TAG_MASK);
    out->cnt = (uint8_t)(b[0] & 0x03u);
    out->v[0] = rd_le16(b + 1);
    out->v[1] = rd_le16(b + 3);
    out->v[2] = rd_le16(b + 5);
    out->timestamp = (uint32_t)b[1] | ((uint32_t)b[2] << 8) |
                     ((uint32_t)b[3] << 16) | ((uint32_t)b[4] << 24);
    return BAND_OK;
}

static int16_t clamp_i16(int32_t v)
{
    if (v > 32767) return 32767;
    if (v < -32768) return -32768;
    return (int16_t)v;
}

int16_t lsm6dso_accel_raw_to_mg(int16_t raw, uint8_t fs_g)
{
    /* Sensitivity in ug/LSB: 61/122/244/488 for +/-2/4/8/16 g. */
    int32_t ug;
    switch (fs_g) {
    case 2: ug = 61; break;
    case 4: ug = 122; break;
    case 8: ug = 244; break;
    case 16: ug = 488; break;
    default: return 0;
    }
    /* mg = raw * ug / 1000, rounded to nearest. */
    int32_t num = (int32_t)raw * ug;
    return clamp_i16((num + (num >= 0 ? 500 : -500)) / 1000);
}

int16_t lsm6dso_gyro_raw_to_cdps(int16_t raw, uint16_t fs_dps)
{
    /* Sensitivity in 0.001 mdps/LSB x1000: 4.375 mdps at +/-125 dps,
     * doubling per range. cdps (0.01 dps) = raw * mdps / 10. */
    int32_t mdps_x1000;
    switch (fs_dps) {
    case 125: mdps_x1000 = 4375; break;
    case 250: mdps_x1000 = 8750; break;
    case 500: mdps_x1000 = 17500; break;
    case 1000: mdps_x1000 = 35000; break;
    case 2000: mdps_x1000 = 70000; break;
    default: return 0;
    }
    int32_t num = (int32_t)raw * mdps_x1000; /* cdps * 10000 */
    return clamp_i16((num + (num >= 0 ? 5000 : -5000)) / 10000);
}

int lsm6dso_decode_fifo(const uint8_t *bytes, size_t n_words,
                        uint8_t fs_g, uint16_t fs_dps, uint16_t odr_hz,
                        uint64_t t_end_us, imu_sample_t *out, size_t max,
                        size_t *n, imu_diag_t *diag)
{
    size_t w, count = 0;
    int16_t gx = 0, gy = 0, gz = 0;
    if (!bytes || !out || !n || odr_hz == 0u) return BAND_EINVAL;
    if (lsm6dso_accel_raw_to_mg(1, fs_g) == 0 &&
        lsm6dso_accel_raw_to_mg(1000, fs_g) == 0) return BAND_EINVAL;
    for (w = 0; w < n_words; w++) {
        lsm6dso_fifo_word_t word;
        (void)lsm6dso_decode_fifo_word(
            bytes + w * LSM6DSO_FIFO_WORD_BYTES, &word);
        switch (word.tag) {
        case LSM_TAG_GYRO:
            gx = lsm6dso_gyro_raw_to_cdps(word.v[0], fs_dps);
            gy = lsm6dso_gyro_raw_to_cdps(word.v[1], fs_dps);
            gz = lsm6dso_gyro_raw_to_cdps(word.v[2], fs_dps);
            break;
        case LSM_TAG_ACCEL:
            if (count < max) {
                imu_sample_t *s = &out[count];
                s->ax = lsm6dso_accel_raw_to_mg(word.v[0], fs_g);
                s->ay = lsm6dso_accel_raw_to_mg(word.v[1], fs_g);
                s->az = lsm6dso_accel_raw_to_mg(word.v[2], fs_g);
                s->gx = gx; s->gy = gy; s->gz = gz;
            }
            count++;
            break;
        case LSM_TAG_TEMP:
        case LSM_TAG_TIMESTAMP:
        case LSM_TAG_CFG_CHANGE:
        case LSM_TAG_EMPTY:
            break;
        default:
            if (diag) diag->bad_tag++;
            break;
        }
    }
    if (count > max) count = max;
    /* Back-timestamp: last sample at t_end_us, period 1/odr_hz. */
    {
        uint64_t period_us = 1000000ull / odr_hz;
        size_t i;
        for (i = 0; i < count; i++) {
            uint64_t back = (uint64_t)(count - 1u - i) * period_us;
            out[i].t_us = t_end_us > back ? t_end_us - back : 0u;
        }
    }
    *n = count;
    return BAND_OK;
}

int lsm6dso_mode_cfg(imu_mode_t m, imu_mode_cfg_t *cfg)
{
    if (!cfg) return BAND_EINVAL;
    memset(cfg, 0, sizeof(*cfg));
    switch (m) {
    case IMU_MODE_OFF:
        cfg->fs_g = 4u; cfg->fs_dps = 500u;
        return BAND_OK;
    case IMU_MODE_LP26: /* pedometer/tap/tilt/wake/free-fall/MLC on INT2 */
        cfg->accel_odr_hz = 26u; cfg->fs_g = 4u; cfg->fs_dps = 500u;
        return BAND_OK;
    case IMU_MODE_MOTION104:
        cfg->accel_odr_hz = 104u; cfg->fs_g = 4u; cfg->fs_dps = 500u;
        cfg->fifo_watermark = 100u;
        return BAND_OK;
    case IMU_MODE_WORKOUT_6AX104:
        cfg->accel_odr_hz = 104u; cfg->gyro_odr_hz = 104u;
        cfg->fs_g = 4u; cfg->fs_dps = 500u;
        cfg->fifo_watermark = 100u;
        return BAND_OK;
    default:
        return BAND_EINVAL;
    }
}

uint32_t lsm6dso_ucf_checksum(const imu_ucf_t *prog)
{
    uint32_t h = 2166136261u; /* FNV-1a 32 */
    size_t i;
    if (!prog || !prog->entries) return 0u;
    h ^= prog->version & 0xFFu; h *= 16777619u;
    h ^= (prog->version >> 8) & 0xFFu; h *= 16777619u;
    for (i = 0; i < prog->n; i++) {
        h ^= prog->entries[i].reg; h *= 16777619u;
        h ^= prog->entries[i].val; h *= 16777619u;
    }
    return h;
}

int lsm6dso_ucf_validate(const imu_ucf_t *prog)
{
    if (!prog || !prog->entries || prog->n == 0u) return BAND_EINVAL;
    if (lsm6dso_ucf_checksum(prog) != prog->checksum) return BAND_EINVAL;
    return BAND_OK;
}

bool lsm6dso_embedded_programs_valid(void)
{
    return lsm6dso_ucf_validate(&mlc_activity_ucf) == BAND_OK &&
           lsm6dso_ucf_validate(&fsm_fall_ucf) == BAND_OK;
}

/* ---------------- driver state / hardware ---------------- */

static struct {
    imu_mode_t mode;
    imu_mode_cfg_t cfg;
    imu_diag_t diag;
    imu_irq_cb_t cb;
    void *cb_ctx;
} drv = { .mode = IMU_MODE_OFF };

#if defined(__ZEPHYR__)
static int reg_write(lsm6dso_dev_t dev, uint8_t reg, uint8_t val)
{
    const struct i2c_dt_spec *i2c = (const struct i2c_dt_spec *)dev;
    int rc = i2c_reg_write_byte_dt(i2c, reg, val);
    if (rc) drv.diag.i2c_err++;
    return rc ? BAND_EIO : BAND_OK;
}
static int reg_read(lsm6dso_dev_t dev, uint8_t reg, uint8_t *val)
{
    const struct i2c_dt_spec *i2c = (const struct i2c_dt_spec *)dev;
    int rc = i2c_reg_read_byte_dt(i2c, reg, val);
    if (rc) drv.diag.i2c_err++;
    return rc ? BAND_EIO : BAND_OK;
}
#endif

int lsm6dso_drv_init(lsm6dso_dev_t dev)
{
    if (!dev) return BAND_EINVAL;
#if defined(__ZEPHYR__)
    uint8_t who = 0u;
    int rc = reg_read(dev, LSM6DSO_REG_WHO_AM_I, &who);
    if (rc) return rc;
    if (who != LSM6DSO_WHO_AM_I_VAL) return BAND_EIO;
    if ((rc = reg_write(dev, LSM6DSO_REG_CTRL3_C,
                        LSM6DSO_CTRL3_SW_RESET)) != 0) return rc;
    k_msleep(1);
    rc = reg_write(dev, LSM6DSO_REG_CTRL3_C,
                   LSM6DSO_CTRL3_BDU | LSM6DSO_CTRL3_IF_INC);
    if (rc == BAND_OK) drv.diag.reinit++;
    return rc;
#else
    return BAND_ENODEV;
#endif
}

int lsm6dso_drv_set_mode(lsm6dso_dev_t dev, imu_mode_t m)
{
    imu_mode_cfg_t cfg;
    int rc = lsm6dso_mode_cfg(m, &cfg);
    if (!dev || rc) return rc ? rc : BAND_EINVAL;
    drv.mode = m;
    drv.cfg = cfg; /* step counter lives in the sensor: never reset here */
#if defined(__ZEPHYR__)
    /* CTRL1_XL: ODR 26 Hz = 0x20, 104 Hz = 0x40, FS +/-4 g = 0x08. */
    uint8_t xl = (cfg.accel_odr_hz == 104u) ? 0x48u :
                 (cfg.accel_odr_hz == 26u) ? 0x28u : 0x08u;
    uint8_t g = cfg.gyro_odr_hz ? 0x44u : 0x00u; /* 104 Hz, +/-500 dps */
    if ((rc = reg_write(dev, LSM6DSO_REG_CTRL1_XL, xl)) != 0) return rc;
    if ((rc = reg_write(dev, LSM6DSO_REG_CTRL2_G, g)) != 0) return rc;
    if ((rc = reg_write(dev, LSM6DSO_REG_FIFO_CTRL3,
                        cfg.fifo_watermark ? 0x44u : 0x00u)) != 0) return rc;
    /* Continuous FIFO + timestamp batching; INT1 = FIFO threshold. */
    if ((rc = reg_write(dev, LSM6DSO_REG_FIFO_CTRL4,
                        cfg.fifo_watermark ? 0x46u : 0x00u)) != 0) return rc;
    return lsm6dso_drv_set_fifo_watermark(dev, cfg.fifo_watermark);
#else
    return BAND_ENODEV;
#endif
}

int lsm6dso_drv_irq_register(lsm6dso_dev_t dev, imu_irq_cb_t cb, void *ctx)
{
    if (!dev || !cb) return BAND_EINVAL;
    drv.cb = cb; drv.cb_ctx = ctx;
    return BAND_OK; /* GPIO wiring lives in the platform slice */
}

int lsm6dso_drv_drain(lsm6dso_dev_t dev, imu_sample_t *o, size_t max,
                      size_t *n)
{
    if (!dev || !o || !n) return BAND_EINVAL;
    (void)max;
    *n = 0;
#if defined(__ZEPHYR__)
    const struct i2c_dt_spec *i2c = (const struct i2c_dt_spec *)dev;
    static uint8_t raw[256u * LSM6DSO_FIFO_WORD_BYTES];
    uint8_t lo = 0u, hi = 0u;
    uint16_t words;
    int rc = reg_read(dev, LSM6DSO_REG_FIFO_STATUS1, &lo);
    if (rc) return rc;
    if ((rc = reg_read(dev, LSM6DSO_REG_FIFO_STATUS2, &hi)) != 0) return rc;
    words = (uint16_t)(lo | ((uint16_t)(hi & 0x03u) << 8));
    if (hi & 0x40u) drv.diag.fifo_ovf++; /* FIFO_OVR_IA */
    if (words > 256u) words = 256u;
    drv.diag.fifo_words_last = words;
    if (words == 0u) return BAND_OK;
    rc = i2c_burst_read_dt(i2c, LSM6DSO_REG_FIFO_DATA_OUT_TAG, raw,
                           (size_t)words * LSM6DSO_FIFO_WORD_BYTES);
    if (rc) { drv.diag.i2c_err++; return BAND_EIO; }
    return lsm6dso_decode_fifo(raw, words, drv.cfg.fs_g, drv.cfg.fs_dps,
                               drv.cfg.accel_odr_hz ? drv.cfg.accel_odr_hz
                                                     : 26u,
                               band_clock_us(), o, max, n, &drv.diag);
#else
    return BAND_ENODEV;
#endif
}

int lsm6dso_drv_read_events(lsm6dso_dev_t dev, imu_evt_t *o, size_t max,
                            size_t *n)
{
    if (!dev || !o || !n) return BAND_EINVAL;
    (void)max;
    *n = 0;
#if defined(__ZEPHYR__)
    /* Embedded-function status registers are read on INT2; the event
     * mapping table lands with the ST MLC/FSM programs. */
    return BAND_ENOTSUP;
#else
    return BAND_ENODEV;
#endif
}

int lsm6dso_drv_get_steps(lsm6dso_dev_t dev, uint16_t *steps)
{
    if (!dev || !steps) return BAND_EINVAL;
#if defined(__ZEPHYR__)
    uint8_t lo = 0u, hi = 0u;
    int rc = reg_read(dev, LSM6DSO_REG_STEP_COUNTER_L, &lo);
    if (rc) return rc;
    if ((rc = reg_read(dev, LSM6DSO_REG_STEP_COUNTER_H, &hi)) != 0) return rc;
    *steps = (uint16_t)(lo | ((uint16_t)hi << 8)); /* caller wraps deltas */
    return BAND_OK;
#else
    return BAND_ENODEV;
#endif
}

int lsm6dso_drv_reset_steps(lsm6dso_dev_t dev)
{
    if (!dev) return BAND_EINVAL;
#if defined(__ZEPHYR__)
    /* PEDO_RST_STEP in the embedded-function page. */
    int rc = reg_write(dev, LSM6DSO_REG_FUNC_CFG_ACCESS,
                       LSM6DSO_FUNC_CFG_EMBEDDED);
    if (rc) return rc;
    rc = reg_write(dev, 0x0Bu, 0x80u);
    (void)reg_write(dev, LSM6DSO_REG_FUNC_CFG_ACCESS, 0x00u);
    return rc;
#else
    return BAND_ENODEV;
#endif
}

int lsm6dso_drv_load_embedded(lsm6dso_dev_t dev, const imu_ucf_t *prog)
{
    int rc = lsm6dso_ucf_validate(prog);
    if (!dev || rc) return rc ? rc : BAND_EINVAL;
#if defined(__ZEPHYR__)
    size_t i;
    if ((rc = reg_write(dev, LSM6DSO_REG_FUNC_CFG_ACCESS,
                        LSM6DSO_FUNC_CFG_EMBEDDED)) != 0) return rc;
    for (i = 0; i < prog->n; i++) {
        rc = reg_write(dev, prog->entries[i].reg, prog->entries[i].val);
        if (rc) break;
    }
    (void)reg_write(dev, LSM6DSO_REG_FUNC_CFG_ACCESS, 0x00u);
    return rc;
#else
    return BAND_ENODEV;
#endif
}

int lsm6dso_drv_set_fifo_watermark(lsm6dso_dev_t dev, uint16_t words)
{
    if (!dev || words > 511u) return BAND_EINVAL;
    drv.cfg.fifo_watermark = words;
#if defined(__ZEPHYR__)
    int rc = reg_write(dev, LSM6DSO_REG_FIFO_CTRL1, (uint8_t)words);
    if (rc) return rc;
    return reg_write(dev, LSM6DSO_REG_FIFO_CTRL2,
                     (uint8_t)((words >> 8) & 0x01u));
#else
    return BAND_ENODEV;
#endif
}

int lsm6dso_drv_get_diag(lsm6dso_dev_t dev, imu_diag_t *d)
{
    if (!dev || !d) return BAND_EINVAL;
    *d = drv.diag;
    return BAND_OK;
}
