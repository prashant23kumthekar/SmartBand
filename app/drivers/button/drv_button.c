/* drv_button.c - see drv_button.h. */
#include "drv_button.h"
#include <stddef.h>
#include <string.h>

void button_state_init(button_state_t *s)
{
    if (s) memset(s, 0, sizeof(*s));
}

bool button_feed_edge(button_state_t *s, bool pressed, uint64_t t_us,
                      btn_evt_t *evt)
{
    if (!s || !evt) return false;
    if (pressed == s->pressed) return false; /* not an edge */
    if (s->have_edge && t_us - s->last_edge_us < BUTTON_DEBOUNCE_US)
        return false; /* bounce */
    s->last_edge_us = t_us;
    s->have_edge = true;
    s->pressed = pressed;

    if (pressed) {
        s->press_us = t_us;
        s->long_sent = false;
        s->very_long_sent = false;
        s->second_press = s->pending_short &&
            (t_us - s->pending_release_us <= BUTTON_DOUBLE_GAP_US);
        if (s->second_press) s->pending_short = false;
        return false;
    }

    /* Release. */
    {
        uint64_t held = t_us - s->press_us;
        bool was_second = s->second_press;
        s->second_press = false;
        if (s->very_long_sent || s->long_sent) return false;
        if (held >= BUTTON_VERY_LONG_US) {
            *evt = BTN_VERY_LONG;
            return true;
        }
        if (held >= BUTTON_LONG_US) {
            *evt = BTN_LONG; /* a pending short before it is dropped */
            return true;
        }
        if (was_second) {
            *evt = BTN_DOUBLE;
            return true;
        }
        s->pending_short = true;
        s->pending_release_us = t_us;
        return false;
    }
}

bool button_poll(button_state_t *s, uint64_t t_us, btn_evt_t *evt)
{
    if (!s || !evt) return false;
    if (s->pressed) {
        uint64_t held = t_us - s->press_us;
        if (held >= BUTTON_VERY_LONG_US && !s->very_long_sent) {
            s->very_long_sent = true;
            s->long_sent = true;
            *evt = BTN_VERY_LONG;
            return true;
        }
        if (held >= BUTTON_LONG_US && !s->long_sent) {
            s->long_sent = true;
            *evt = BTN_LONG;
            return true;
        }
        return false;
    }
    if (s->pending_short &&
        t_us - s->pending_release_us > BUTTON_DOUBLE_GAP_US) {
        s->pending_short = false;
        *evt = BTN_SHORT;
        return true;
    }
    return false;
}

/* ---------------- driver glue ---------------- */

static button_cb_t cb_fn;
static void *cb_ctx;

int button_register(button_cb_t cb, void *ctx)
{
    if (!cb) return BAND_EINVAL;
    cb_fn = cb; cb_ctx = ctx;
    return BAND_OK;
}

/* GPIO/input-subsystem wiring lives in the platform slice; until it
 * binds, init reports BAND_ENODEV. The classifier above is what the
 * IRQ + delayed-work handler will feed, dispatching via cb_fn. */
int button_init(void)
{
    (void)cb_fn; (void)cb_ctx;
    return BAND_ENODEV;
}
