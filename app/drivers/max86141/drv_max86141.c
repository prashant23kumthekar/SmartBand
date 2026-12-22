/* drv_max86141.c - see drv_max86141.h. Pure logic first, then the
 * Zephyr SPI path (guarded) and host stubs returning BAND_ENODEV. */
#include "drv_max86141.h"
#include "max86141_regs.h"
#include <string.h>

#if defined(__ZEPHYR__)
#include <zephyr/kernel.h>
#include <zephyr/drivers/spi.h>
#endif

/* ---------------- pure logic ---------------- */

int max86141_decode_word(const uint8_t b[3], max86_word_t *out)
{
    uint32_t w;
    if (!b || !out) return BAND_EINVAL;
    memset(out, 0, sizeof(*out));
    w = ((uint32_t)b[0] << 16) | ((uint32_t)b[1] << 8) | b[2];
    out->tag = (uint8_t)((w >> 19) & 0x1Fu);
    out->value = w & 0x7FFFFu; /* 19-bit data */
    out->exposure = -1;
    if (out->tag >= MAX86_TAG_PD1_FIRST && out->tag < MAX86_TAG_PD1_FIRST + 6u) {
        out->pd = 0; out->exposure = (int8_t)(out->tag - MAX86_TAG_PD1_FIRST);
        out->valid = true;
    } else if (out->tag >= MAX86_TAG_PD2_FIRST && out->tag < MAX86_TAG_PD2_FIRST + 6u) {
        out->pd = 1; out->exposure = (int8_t)(out->tag - MAX86_TAG_PD2_FIRST);
        out->valid = true;
    } else if (out->tag >= MAX86_TAG_PF1_FIRST && out->tag < MAX86_TAG_PF1_FIRST + 3u) {
        out->pd = 0; out->exposure = (int8_t)(out->tag - MAX86_TAG_PF1_FIRST);
        out->picket_fence = true; out->valid = true;
    } else if (out->tag >= MAX86_TAG_PF2_FIRST && out->tag < MAX86_TAG_PF2_FIRST + 3u) {
        out->pd = 1; out->exposure = (int8_t)(out->tag - MAX86_TAG_PF2_FIRST);
        out->picket_fence = true; out->valid = true;
    } else if (out->tag == MAX86_TAG_PROX1 || out->tag == MAX86_TAG_PROX2) {
        out->pd = (uint8_t)(out->tag - MAX86_TAG_PROX1);
        out->prox = true; out->valid = true;
    } else if (out->tag == MAX86_TAG_TIMESTAMP) {
        out->timestamp = true; out->valid = true;
    } else {
        out->valid = false; /* tag 30 INVALID and unassigned tags */
    }
    return BAND_OK;
}

void max86141_encode_word(uint8_t tag, uint32_t value, uint8_t b[3])
{
    uint32_t w = (((uint32_t)tag & 0x1Fu) << 19) | (value & 0x7FFFFu);
    b[0] = (uint8_t)(w >> 16); b[1] = (uint8_t)(w >> 8); b[2] = (uint8_t)w;
}

uint8_t max86141_n_exposures(const max86_cfg_t *c)
{
    uint8_t n = 0;
    if (!c) return 0;
    while (n < 6u && c->seq.slot[n] != EXP_NONE) n++;
    return n;
}

uint8_t max86141_words_per_frame(const max86_cfg_t *c)
{
    uint8_t n = max86141_n_exposures(c);
    return (uint8_t)(n * (c && c->dual_pd ? 2u : 1u));
}

static bool is_pow2_u8(uint8_t v) { return v && (v & (uint8_t)(v - 1u)) == 0; }

int max86141_validate_cfg(const max86_cfg_t *c)
{
    uint8_t n, i;
    uint32_t period_x10_us, need_x10_us;
    if (!c) return BAND_EINVAL;
    if (c->sr_hz < 8u || c->sr_hz > 4096u) return BAND_EINVAL;
    if (!is_pow2_u8(c->smp_ave) || c->smp_ave > 128u) return BAND_EINVAL;
    if (c->tint_x10_us != 148u && c->tint_x10_us != 294u &&
        c->tint_x10_us != 587u && c->tint_x10_us != 1173u) return BAND_EINVAL;
    for (i = 0; i < 2u; i++) {
        if (c->adc_range[i] > 3u) return BAND_EINVAL;
        if (c->pd_bias[i] != 0x1u && c->pd_bias[i] != 0x5u &&
            c->pd_bias[i] != 0x6u && c->pd_bias[i] != 0x7u) return BAND_EINVAL;
    }
    for (i = 0; i < 3u; i++)
        if (c->led_range[i] > 3u) return BAND_EINVAL;
    if (c->a_full > 127u) return BAND_EINVAL;

    n = max86141_n_exposures(c);
    if (n == 0u) return BAND_EINVAL;
    for (i = 0; i < 6u; i++) {
        if (i < n) {
            if (c->seq.slot[i] > EXP_PILOT) return BAND_EINVAL;
            if (c->seq.led_mask[i] & ~0x07u) return BAND_EINVAL;
            /* Ambient is a dark exposure; lit exposures need an LED. */
            if (c->seq.slot[i] == EXP_AMBIENT && c->seq.led_mask[i] != 0u)
                return BAND_EINVAL;
            if (c->seq.slot[i] != EXP_AMBIENT && c->seq.led_mask[i] == 0u)
                return BAND_EINVAL;
        } else if (c->seq.slot[i] != EXP_NONE) {
            return BAND_EINVAL; /* gap inside the sequence */
        }
    }
    /* All exposures must fit in one sample period (integration + the
     * 6 us LED settling of the common 0x13 = 0x40 setting). */
    period_x10_us = 10000000u / c->sr_hz;
    need_x10_us = (uint32_t)n * ((uint32_t)c->tint_x10_us + 60u);
    if (need_x10_us >= period_x10_us) return BAND_EINVAL;
    if (max86141_words_per_frame(c) > MAX86_FIFO_WORDS) return BAND_EINVAL;
    if (c->prox_wake && (c->prox_thresh == 0u || c->pilot_pa == 0u))
        return BAND_EINVAL;
    return BAND_OK;
}

int max86141_decode_fifo(const uint8_t *bytes, size_t n_words,
                         const max86_cfg_t *cfg, uint64_t t_int_us,
                         ppg_batch_t *out, max86_diag_t *diag)
{
    uint8_t n_exp, i;
    size_t w;
    ppg_frame_t cur;
    bool cur_has = false, cur_pd_exp0[2] = { false, false };
    uint32_t prev_ts = 0; bool have_ts = false;
    uint64_t period_us;

    if (!bytes || !cfg || !out) return BAND_EINVAL;
    if (max86141_validate_cfg(cfg) != BAND_OK) return BAND_EINVAL;
    n_exp = max86141_n_exposures(cfg);
    if (n_exp > PPG_MAX_EXP) return BAND_ENOTSUP;

    memset(out, 0, sizeof(*out));
    memset(&cur, 0, sizeof(cur));
    out->n_exp = n_exp;
    out->pd_mask = cfg->dual_pd ? 0x03u : 0x01u;
    for (i = 0; i < n_exp; i++) out->exp[i] = cfg->seq.slot[i];
    out->fs_est_x100 = (uint16_t)(((uint32_t)cfg->sr_hz * 100u) / cfg->smp_ave);
    period_us = (1000000ull * cfg->smp_ave) / cfg->sr_hz;
    if (period_us == 0u) period_us = 1u;

    for (w = 0; w < n_words; w++) {
        max86_word_t word;
        (void)max86141_decode_word(bytes + w * MAX86_FIFO_WORD_BYTES, &word);
        if (!word.valid) {
            if (diag) diag->bad_tag++;
            continue;
        }
        if (word.timestamp) {
            out->ts_counter = word.value;
            if (have_ts) {
                uint32_t delta = (word.value - prev_ts) & 0x7FFFFu;
                if (delta > 8u) { /* one timestamp word per 8 samples */
                    uint32_t missed = delta / 8u - 1u;
                    if (diag) diag->gap_frames += missed;
                    out->flags |= FLAG_GAP;
                }
            }
            prev_ts = word.value; have_ts = true;
            continue;
        }
        if (word.prox) {
            out->flags |= FLAG_PROX;
            if (diag) diag->prox_in++;
            continue;
        }
        if (word.exposure >= (int8_t)n_exp) { /* stale config / overflow */
            if (diag) diag->bad_tag++;
            continue;
        }
        /* Exposure 0 of a PD already present starts the next frame; an
         * incomplete trailing frame is carried by being emitted last. */
        if (word.exposure == 0 && cur_has && cur_pd_exp0[word.pd]) {
            if (out->n < PPG_BATCH_FRAMES) out->f[out->n++] = cur;
            else out->flags |= FLAG_GAP;
            memset(&cur, 0, sizeof(cur));
            cur_has = false; cur_pd_exp0[0] = cur_pd_exp0[1] = false;
        }
        if (word.pd == 0) {
            cur.pd1[word.exposure] = word.value;
            if (word.picket_fence) cur.pf1 |= (uint8_t)(1u << word.exposure);
        } else {
            cur.pd2[word.exposure] = word.value;
            if (word.picket_fence) cur.pf2 |= (uint8_t)(1u << word.exposure);
        }
        if (word.exposure == 0) cur_pd_exp0[word.pd] = true;
        cur_has = true;
    }
    if (cur_has) {
        if (out->n < PPG_BATCH_FRAMES) out->f[out->n++] = cur;
        else out->flags |= FLAG_GAP;
    }
    /* Back-compute frame times from the interrupt time (ch.34 step 7). */
    if (out->n > 0u) {
        uint64_t span = (uint64_t)(out->n - 1u) * period_us;
        out->t_first_us = t_int_us > span ? t_int_us - span : 0u;
        for (i = 0; i < out->n; i++)
            out->f[i].t_us = out->t_first_us + (uint64_t)i * period_us;
    } else {
        out->t_first_us = t_int_us;
    }
    return BAND_OK;
}

int max86141_encode_seq_regs(const max86_cfg_t *c, uint8_t regs[3])
{
    uint8_t i, n;
    if (!c || !regs) return BAND_EINVAL;
    regs[0] = regs[1] = regs[2] = 0u;
    n = max86141_n_exposures(c);
    for (i = 0; i < n; i++) {
        uint8_t code;
        if (c->seq.slot[i] == EXP_AMBIENT) {
            code = 0x09u; /* direct ambient (SPO2_100: 0x32/0x09) */
        } else {
            uint8_t m = c->seq.led_mask[i];
            if (m != 1u && m != 2u && m != 4u) return BAND_ENOTSUP;
            code = (uint8_t)((m == 1u) ? 1u : (m == 2u) ? 2u : 3u);
        }
        regs[i / 2u] |= (uint8_t)(code << ((i % 2u) * 4u));
    }
    return BAND_OK;
}

uint8_t max86141_encode_ppg_cfg1(const max86_cfg_t *c)
{
    uint8_t tint = (c->tint_x10_us == 148u) ? 0u :
                   (c->tint_x10_us == 294u) ? 1u :
                   (c->tint_x10_us == 587u) ? 2u : 3u;
    /* 16 uA both PDs + 29.4 us -> 0x29 in the ch.34 table. */
    return (uint8_t)((c->adc_range[1] << 4) | (c->adc_range[0] << 2) | tint);
}

uint8_t max86141_encode_led_range(const max86_cfg_t *c)
{
    return (uint8_t)((c->led_range[2] << 4) | (c->led_range[1] << 2) |
                     c->led_range[0]);
}

static const uint16_t led_range_ma[4] = { 31u, 62u, 93u, 124u };

uint16_t max86141_led_current_ua(uint8_t range, uint8_t pa)
{
    if (range > 3u) return 0u;
    return (uint16_t)(((uint32_t)led_range_ma[range] * 1000u * pa) / 256u);
}

int max86141_led_pa_for_ua(uint8_t range, uint32_t ua, uint8_t *pa)
{
    uint32_t code;
    if (range > 3u || !pa) return BAND_EINVAL;
    code = (ua * 256u + (uint32_t)led_range_ma[range] * 500u) /
           ((uint32_t)led_range_ma[range] * 1000u);
    if (code > 255u) return BAND_EINVAL;
    *pa = (uint8_t)code;
    return BAND_OK;
}

/* ---------------- driver state / hardware ---------------- */

static struct {
    max86_cfg_t cfg;
    bool configured;
    max86_diag_t diag;
    max86_irq_cb_t cb;
    void *cb_ctx;
} drv;

#if defined(__ZEPHYR__)
/* dev is a const struct spi_dt_spec * on spi3 @ 8 MHz (BAND_PPG_SPI_HZ).
 * Framing: address, command (0x00 write / 0xFF read), data (ch.34). */
static int reg_write(max86_dev_t dev, uint8_t addr, uint8_t val)
{
    const struct spi_dt_spec *spi = (const struct spi_dt_spec *)dev;
    uint8_t tx[3] = { addr, MAX86_SPI_CMD_WRITE, val };
    struct spi_buf buf = { .buf = tx, .len = sizeof(tx) };
    struct spi_buf_set set = { .buffers = &buf, .count = 1 };
    int rc = spi_write_dt(spi, &set);
    if (rc) drv.diag.spi_err++;
    return rc ? BAND_EIO : BAND_OK;
}

static int reg_read(max86_dev_t dev, uint8_t addr, uint8_t *val)
{
    const struct spi_dt_spec *spi = (const struct spi_dt_spec *)dev;
    uint8_t tx[3] = { addr, MAX86_SPI_CMD_READ, 0u };
    uint8_t rx[3] = { 0u, 0u, 0u };
    struct spi_buf tbuf = { .buf = tx, .len = sizeof(tx) };
    struct spi_buf rbuf = { .buf = rx, .len = sizeof(rx) };
    struct spi_buf_set tset = { .buffers = &tbuf, .count = 1 };
    struct spi_buf_set rset = { .buffers = &rbuf, .count = 1 };
    int rc = spi_transceive_dt(spi, &tset, &rset);
    if (rc) { drv.diag.spi_err++; return BAND_EIO; }
    *val = rx[2];
    return BAND_OK;
}
#endif /* __ZEPHYR__ */

int max86141_init(max86_dev_t dev)
{
    if (!dev) return BAND_EINVAL;
#if defined(__ZEPHYR__)
    uint8_t id = 0u, st = 0u;
    int rc = reg_read(dev, MAX86_REG_PART_ID, &id);
    if (rc) return rc;
    (void)id; /* expected PART_ID: confirm per datasheet rev (ch.41) */
    if ((rc = reg_write(dev, MAX86_REG_MODE, MAX86_MODE_RESET)) != 0) return rc;
    k_msleep(1);
    if ((rc = reg_write(dev, MAX86_REG_MODE, MAX86_MODE_SHDN)) != 0) return rc;
    (void)reg_read(dev, MAX86_REG_STATUS1, &st); /* clear status */
    (void)reg_read(dev, MAX86_REG_STATUS2, &st);
    drv.diag.reinit++;
    return BAND_OK;
#else
    return BAND_ENODEV;
#endif
}

int max86141_configure(max86_dev_t dev, const max86_cfg_t *c)
{
    int rc = max86141_validate_cfg(c);
    if (!dev || rc) return rc ? rc : BAND_EINVAL;
    drv.cfg = *c;
    drv.configured = true;
#if defined(__ZEPHYR__)
    uint8_t seq[3];
    if ((rc = max86141_encode_seq_regs(c, seq)) != 0) return rc;
    if ((rc = reg_write(dev, MAX86_REG_MODE, MAX86_MODE_SHDN)) != 0) return rc;
    if ((rc = reg_write(dev, MAX86_REG_LED_SEQ1, seq[0])) != 0) return rc;
    if ((rc = reg_write(dev, MAX86_REG_LED_SEQ2, seq[1])) != 0) return rc;
    if ((rc = reg_write(dev, MAX86_REG_LED_SEQ3, seq[2])) != 0) return rc;
    if ((rc = reg_write(dev, MAX86_REG_PPG_CFG1,
                        max86141_encode_ppg_cfg1(c))) != 0) return rc;
    /* PPG_CFG2 (SR/averaging), PD bias, picket-fence, FIFO and interrupt
     * enables follow the ch.34 common values; SR code table to be
     * confirmed against the datasheet before hardware freeze. */
    if ((rc = reg_write(dev, MAX86_REG_PPG_CFG3, 0x40u)) != 0) return rc;
    if ((rc = reg_write(dev, MAX86_REG_PD_BIAS,
                        (uint8_t)((c->pd_bias[1] << 4) | c->pd_bias[0]))) != 0)
        return rc;
    if ((rc = reg_write(dev, MAX86_REG_PICKET_FENCE,
                        c->picket_fence ? 0x83u : 0x00u)) != 0) return rc;
    if ((rc = reg_write(dev, MAX86_REG_FIFO_CFG1, c->a_full)) != 0) return rc;
    if ((rc = reg_write(dev, MAX86_REG_FIFO_CFG2, 0x06u)) != 0) return rc;
    if ((rc = reg_write(dev, MAX86_REG_LED_RANGE,
                        max86141_encode_led_range(c))) != 0) return rc;
    if ((rc = reg_write(dev, MAX86_REG_LED1_PA, c->led_pa[0])) != 0) return rc;
    if ((rc = reg_write(dev, MAX86_REG_LED2_PA, c->led_pa[1])) != 0) return rc;
    if ((rc = reg_write(dev, MAX86_REG_LED3_PA, c->led_pa[2])) != 0) return rc;
    if (c->prox_wake) {
        if ((rc = reg_write(dev, MAX86_REG_PROX_THRESH, c->prox_thresh)) != 0)
            return rc;
        if ((rc = reg_write(dev, MAX86_REG_PILOT_PA, c->pilot_pa)) != 0)
            return rc;
    }
    if ((rc = reg_write(dev, MAX86_REG_TIMESTAMP,
                        c->timestamp ? 0x80u : 0x00u)) != 0) return rc;
    return reg_write(dev, MAX86_REG_INT_EN,
                     (uint8_t)(MAX86_INT_EN_DEFAULT |
                               (c->prox_wake ? MAX86_ST_PROX_INT : 0u)));
#else
    return BAND_ENODEV; /* cfg stored for decode/actual-sr on host */
#endif
}

int max86141_start(max86_dev_t dev)
{
    if (!dev) return BAND_EINVAL;
#if defined(__ZEPHYR__)
    return reg_write(dev, MAX86_REG_MODE,
                     drv.cfg.lp_mode ? MAX86_MODE_LP_RUN : 0x00u);
#else
    return BAND_ENODEV;
#endif
}

int max86141_stop(max86_dev_t dev)
{
    if (!dev) return BAND_EINVAL;
#if defined(__ZEPHYR__)
    return reg_write(dev, MAX86_REG_MODE, MAX86_MODE_SHDN);
#else
    return BAND_ENODEV;
#endif
}

int max86141_irq_register(max86_dev_t dev, max86_irq_cb_t cb, void *ctx)
{
    if (!dev || !cb) return BAND_EINVAL;
    drv.cb = cb; drv.cb_ctx = ctx;
    return BAND_OK; /* GPIO wiring lives in the platform slice */
}

int max86141_service_irq(max86_dev_t dev, ppg_batch_t *out,
                         max86_fifo_info_t *info, uint64_t t_int_us)
{
    if (!dev || !out || !info) return BAND_EINVAL;
    if (!drv.configured) return BAND_ENODEV;
#if defined(__ZEPHYR__)
    const struct spi_dt_spec *spi = (const struct spi_dt_spec *)dev;
    static uint8_t raw[MAX86_FIFO_WORDS * MAX86_FIFO_WORD_BYTES];
    uint8_t hdr[2] = { MAX86_REG_FIFO_DATA, MAX86_SPI_CMD_READ };
    uint8_t sink[2];
    struct spi_buf tbufs[2] = { { .buf = hdr, .len = 2 },
                                { .buf = raw, .len = 0 } };
    struct spi_buf rbufs[2] = { { .buf = sink, .len = 2 },
                                { .buf = raw, .len = 0 } };
    struct spi_buf_set tset = { .buffers = tbufs, .count = 2 };
    struct spi_buf_set rset = { .buffers = rbufs, .count = 2 };
    int rc;
    drv.diag.irq++;
    rc = reg_read(dev, MAX86_REG_STATUS1, &info->status1);
    if (rc) return rc;
    if (info->status1 & MAX86_ST_PWR_RDY) return BAND_EIO; /* re-init */
    if (info->status1 & MAX86_ST_ALC_OVF) drv.diag.alc_ovf++;
    if (info->status1 & MAX86_ST_LED_COMPB) drv.diag.led_comp++;
    if ((rc = reg_read(dev, MAX86_REG_OVF_COUNTER, &info->ovf)) != 0) return rc;
    if ((rc = reg_read(dev, MAX86_REG_FIFO_COUNT, &info->count)) != 0) return rc;
    if (info->ovf) { info->count = MAX86_FIFO_WORDS; drv.diag.ovf++; }
    if (info->count > MAX86_FIFO_WORDS) info->count = MAX86_FIFO_WORDS;
    tbufs[1].len = rbufs[1].len =
        (size_t)info->count * MAX86_FIFO_WORD_BYTES;
    rc = spi_transceive_dt(spi, &tset, &rset);
    if (rc) { drv.diag.spi_err++; return BAND_EIO; }
    rc = max86141_decode_fifo(raw, info->count, &drv.cfg, t_int_us, out,
                              &drv.diag);
    if (rc == BAND_OK && info->ovf) out->flags |= FLAG_GAP;
    if (rc == BAND_OK && (info->status1 & MAX86_ST_ALC_OVF))
        out->flags |= FLAG_ALC_OVF;
    if (rc == BAND_OK && (info->status1 & MAX86_ST_LED_COMPB))
        out->flags |= FLAG_LED_COMP;
    return rc;
#else
    (void)t_int_us;
    return BAND_ENODEV;
#endif
}

int max86141_set_led_pa(max86_dev_t dev, uint8_t led, uint8_t code)
{
    if (!dev || led > 2u) return BAND_EINVAL;
    drv.cfg.led_pa[led] = code;
#if defined(__ZEPHYR__)
    return reg_write(dev, (uint8_t)(MAX86_REG_LED1_PA + led), code);
#else
    return BAND_ENODEV;
#endif
}

int max86141_set_led_range(max86_dev_t dev, uint8_t led, uint8_t range)
{
    if (!dev || led > 2u || range > 3u) return BAND_EINVAL;
    drv.cfg.led_range[led] = range;
#if defined(__ZEPHYR__)
    return reg_write(dev, MAX86_REG_LED_RANGE,
                     max86141_encode_led_range(&drv.cfg));
#else
    return BAND_ENODEV;
#endif
}

int max86141_set_adc_range(max86_dev_t dev, uint8_t pd, uint8_t range)
{
    if (!dev || pd > 1u || range > 3u) return BAND_EINVAL;
    drv.cfg.adc_range[pd] = range;
#if defined(__ZEPHYR__)
    return reg_write(dev, MAX86_REG_PPG_CFG1,
                     max86141_encode_ppg_cfg1(&drv.cfg));
#else
    return BAND_ENODEV;
#endif
}

int max86141_flush_fifo(max86_dev_t dev)
{
    if (!dev) return BAND_EINVAL;
#if defined(__ZEPHYR__)
    /* Stop/start cycle flushes the FIFO (ch.35 profile change). */
    int rc = max86141_stop(dev);
    return rc ? rc : max86141_start(dev);
#else
    return BAND_ENODEV;
#endif
}

int max86141_read_die_temp(max86_dev_t dev, int16_t *c_x16)
{
    if (!dev || !c_x16) return BAND_EINVAL;
#if defined(__ZEPHYR__)
    uint8_t hi = 0u, lo = 0u;
    int rc = reg_write(dev, MAX86_REG_TEMP_CFG, 0x01u);
    if (rc) return rc;
    k_msleep(29); /* DIE_TEMP_RDY, ~29 ms conversion */
    if ((rc = reg_read(dev, MAX86_REG_TEMP_INT, &hi)) != 0) return rc;
    if ((rc = reg_read(dev, MAX86_REG_TEMP_FRAC, &lo)) != 0) return rc;
    *c_x16 = (int16_t)(((int16_t)(int8_t)hi << 4) | (lo & 0x0Fu));
    return BAND_OK;
#else
    return BAND_ENODEV;
#endif
}

int max86141_get_actual_sr(max86_dev_t dev, float *hz)
{
    if (!dev || !hz) return BAND_EINVAL;
    if (!drv.configured) return BAND_ENODEV;
    *hz = (float)drv.cfg.sr_hz / (float)drv.cfg.smp_ave;
    return BAND_OK;
}

int max86141_get_diag(max86_dev_t dev, max86_diag_t *d)
{
    if (!dev || !d) return BAND_EINVAL;
    *d = drv.diag;
    return BAND_OK;
}
