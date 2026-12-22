/* drv_haptic.c - see drv_haptic.h. */
#include "drv_haptic.h"
#include <string.h>

#if defined(__ZEPHYR__)
#include <zephyr/drivers/i2c.h>
#define DRV2605L_REG_STATUS 0x00u
#define DRV2605L_REG_MODE   0x01u
#define DRV2605L_REG_RTP    0x02u
#endif

static const hap_pattern_def_t patterns[HAP_PATTERN_COUNT] = {
    [HAP_TICK] = { .steps = { { 15u, 0u, 60u } }, .n_steps = 1u,
                   .priority = 1u, .repeats = 0u },
    [HAP_CLICK] = { .steps = { { 30u, 0u, 100u } }, .n_steps = 1u,
                    .priority = 2u, .repeats = 0u },
    [HAP_NOTIFY] = { .steps = { { 80u, 80u, 80u }, { 80u, 0u, 80u } },
                     .n_steps = 2u, .priority = 3u, .repeats = 0u },
    [HAP_ALARM] = { .steps = { { 250u, 150u, 100u }, { 250u, 350u, 100u } },
                    .n_steps = 2u, .priority = 6u, .repeats = 4u },
    [HAP_SUCCESS] = { .steps = { { 60u, 60u, 70u }, { 120u, 0u, 100u } },
                      .n_steps = 2u, .priority = 3u, .repeats = 0u },
    [HAP_WARNING] = { .steps = { { 150u, 100u, 100u },
                                 { 150u, 100u, 100u },
                                 { 150u, 0u, 100u } },
                      .n_steps = 3u, .priority = 4u, .repeats = 0u },
    [HAP_FALL_PROMPT] = { .steps = { { 400u, 200u, 100u },
                                     { 400u, 200u, 100u } },
                          .n_steps = 2u, .priority = 7u, .repeats = 2u },
};

const hap_pattern_def_t *haptic_pattern_def(hap_pattern_t p)
{
    if (p < 0 || p >= HAP_PATTERN_COUNT) return NULL;
    return &patterns[p];
}

uint32_t haptic_pattern_duration_ms(hap_pattern_t p)
{
    const hap_pattern_def_t *d = haptic_pattern_def(p);
    uint32_t one = 0u;
    uint8_t i;
    if (!d) return 0u;
    for (i = 0; i < d->n_steps; i++)
        one += (uint32_t)d->steps[i].on_ms + d->steps[i].off_ms;
    return one * (uint32_t)(d->repeats + 1u);
}

bool haptic_pattern_step_at(hap_pattern_t p, uint32_t elapsed_ms,
                            uint8_t *intensity_pct)
{
    const hap_pattern_def_t *d = haptic_pattern_def(p);
    uint32_t one = 0u, t;
    uint8_t i;
    if (!d || !intensity_pct) return false;
    for (i = 0; i < d->n_steps; i++)
        one += (uint32_t)d->steps[i].on_ms + d->steps[i].off_ms;
    if (one == 0u || elapsed_ms >= one * (uint32_t)(d->repeats + 1u))
        return false;
    t = elapsed_ms % one;
    for (i = 0; i < d->n_steps; i++) {
        if (t < d->steps[i].on_ms) {
            *intensity_pct = d->steps[i].intensity_pct;
            return true;
        }
        t -= d->steps[i].on_ms;
        if (t < d->steps[i].off_ms) {
            *intensity_pct = 0u;
            return true;
        }
        t -= d->steps[i].off_ms;
    }
    return false;
}

void haptic_queue_init(hap_queue_t *q)
{
    if (q) memset(q, 0, sizeof(*q));
}

hap_queue_action_t haptic_queue_push(hap_queue_t *q, hap_pattern_t p)
{
    const hap_pattern_def_t *nd = haptic_pattern_def(p);
    if (!q || !nd) return HAP_Q_DROPPED;
    if (!q->active) {
        q->current = p; q->active = true;
        return HAP_Q_START;
    }
    if (nd->priority > patterns[q->current].priority) {
        q->current = p; /* pre-empted pattern is not re-queued */
        return HAP_Q_PREEMPT;
    }
    if (!q->has_queued ||
        nd->priority > patterns[q->queued].priority) {
        q->queued = p; q->has_queued = true;
        return HAP_Q_QUEUED;
    }
    return HAP_Q_DROPPED;
}

bool haptic_queue_finish(hap_queue_t *q, hap_pattern_t *next)
{
    if (!q) return false;
    if (!q->has_queued) {
        q->active = false;
        return false;
    }
    q->current = q->queued;
    q->active = true;
    q->has_queued = false;
    if (next) *next = q->current;
    return true;
}

void haptic_queue_clear(hap_queue_t *q) { haptic_queue_init(q); }

/* ---------------- driver state / hardware ---------------- */

static hap_queue_t queue;
static uint8_t intensity_pct = 100u;
#if defined(__ZEPHYR__)
static haptic_dev_t drv_dev;
#endif

int haptic_init(haptic_dev_t dev)
{
    if (!dev) return BAND_EINVAL;
    haptic_queue_init(&queue);
#if defined(__ZEPHYR__)
    const struct i2c_dt_spec *i2c = (const struct i2c_dt_spec *)dev;
    uint8_t status = 0u;
    drv_dev = dev;
    if (i2c_reg_read_byte_dt(i2c, DRV2605L_REG_STATUS, &status) != 0)
        return BAND_EIO;
    /* Real-time playback mode; pattern stepping runs from a work item
     * in the platform slice, EN pin high only while playing. */
    return i2c_reg_write_byte_dt(i2c, DRV2605L_REG_MODE, 0x05u) == 0
               ? BAND_OK : BAND_EIO;
#else
    return BAND_ENODEV;
#endif
}

int haptic_play(hap_pattern_t p)
{
    if (!haptic_pattern_def(p)) return BAND_EINVAL;
    (void)haptic_queue_push(&queue, p);
#if defined(__ZEPHYR__)
    if (!drv_dev) return BAND_ENODEV;
    return BAND_OK; /* stepped by platform work item via step_at() */
#else
    return BAND_ENODEV;
#endif
}

int haptic_stop(void)
{
    haptic_queue_clear(&queue);
#if defined(__ZEPHYR__)
    if (!drv_dev) return BAND_ENODEV;
    const struct i2c_dt_spec *i2c = (const struct i2c_dt_spec *)drv_dev;
    return i2c_reg_write_byte_dt(i2c, DRV2605L_REG_RTP, 0u) == 0
               ? BAND_OK : BAND_EIO;
#else
    return BAND_ENODEV;
#endif
}

int haptic_set_intensity(uint8_t pct)
{
    if (pct > 100u) return BAND_EINVAL;
    intensity_pct = pct;
    (void)intensity_pct;
    return BAND_OK;
}
