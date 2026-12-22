/* drv_led.c - see drv_led.h. */
#include "drv_led.h"
#include <stddef.h>

static const led_pattern_def_t patterns[LED_PAT_COUNT] = {
    [LED_PAT_OFF] = { .steps = { { 0u, 1000u, 0u } }, .n_steps = 1u,
                      .loop = true },
    /* Slow breathing approximated by stepped PWM levels. */
    [LED_PAT_CHARGING] = { .steps = { { 400u, 0u, 25u }, { 400u, 0u, 60u },
                                      { 400u, 0u, 100u }, { 400u, 0u, 60u },
                                      { 400u, 0u, 25u }, { 600u, 0u, 0u } },
                           .n_steps = 6u, .loop = true },
    [LED_PAT_FULL] = { .steps = { { 1000u, 0u, 100u } }, .n_steps = 1u,
                       .loop = true },
    [LED_PAT_LOW_BATT] = { .steps = { { 120u, 120u, 100u },
                                      { 120u, 1640u, 100u } },
                           .n_steps = 2u, .loop = true },
    [LED_PAT_PAIRING] = { .steps = { { 150u, 150u, 100u } },
                          .n_steps = 1u, .loop = true },
    [LED_PAT_ERROR] = { .steps = { { 100u, 100u, 100u },
                                   { 100u, 100u, 100u },
                                   { 100u, 700u, 100u } },
                        .n_steps = 3u, .loop = true },
};

const led_pattern_def_t *led_pattern_def(led_pattern_t p)
{
    if (p < 0 || p >= LED_PAT_COUNT) return NULL;
    return &patterns[p];
}

uint32_t led_pattern_period_ms(led_pattern_t p)
{
    const led_pattern_def_t *d = led_pattern_def(p);
    uint32_t total = 0u;
    uint8_t i;
    if (!d) return 0u;
    for (i = 0; i < d->n_steps; i++)
        total += (uint32_t)d->steps[i].on_ms + d->steps[i].off_ms;
    return total;
}

uint8_t led_pattern_step(led_pattern_t p, uint32_t elapsed_ms)
{
    const led_pattern_def_t *d = led_pattern_def(p);
    uint32_t period, t;
    uint8_t i;
    if (!d) return 0u;
    period = led_pattern_period_ms(p);
    if (period == 0u) return 0u;
    if (!d->loop && elapsed_ms >= period) return 0u;
    t = elapsed_ms % period;
    for (i = 0; i < d->n_steps; i++) {
        if (t < d->steps[i].on_ms) return d->steps[i].brightness_pct;
        t -= d->steps[i].on_ms;
        if (t < d->steps[i].off_ms) return 0u;
        t -= d->steps[i].off_ms;
    }
    return 0u;
}

static led_pattern_t cur_pattern = LED_PAT_OFF;
static uint8_t cur_brightness = 100u;

int led_init(void) { return BAND_ENODEV; } /* PWM binding: platform slice */

int led_set_pattern(led_pattern_t p)
{
    if (!led_pattern_def(p)) return BAND_EINVAL;
    cur_pattern = p;
    return BAND_OK;
}

int led_set_brightness(uint8_t pct)
{
    if (pct > 100u) return BAND_EINVAL;
    cur_brightness = pct;
    return BAND_OK;
}

led_pattern_t led_get_pattern(void) { return cur_pattern; }
uint8_t led_get_brightness(void) { return cur_brightness; }

uint8_t led_output_pct(uint32_t elapsed_ms)
{
    uint32_t v = (uint32_t)led_pattern_step(cur_pattern, elapsed_ms) *
                 cur_brightness;
    return (uint8_t)((v + 50u) / 100u);
}
