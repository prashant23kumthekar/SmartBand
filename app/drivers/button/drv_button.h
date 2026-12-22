/* drv_button - user button (plan ch.22.5). Debounce and long-press
 * timing live here (Zephyr input subsystem + k_work_delayable in the
 * platform wiring). The classifier is a pure timestamp state machine,
 * host-testable without GPIO. */
#ifndef DRV_BUTTON_H
#define DRV_BUTTON_H
#include <stdint.h>
#include <stdbool.h>
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef enum { BTN_SHORT = 0, BTN_LONG, BTN_DOUBLE, BTN_VERY_LONG } btn_evt_t;
typedef void (*button_cb_t)(btn_evt_t e, void *ctx);

/* ---- plan ch.22.5 public API ---- */
int button_init(void);
int button_register(button_cb_t cb, void *ctx);

/* ---- pure logic (host-testable) ---- */

#define BUTTON_DEBOUNCE_US   30000ull   /* 30 ms */
#define BUTTON_LONG_US       600000ull  /* >= 600 ms: long */
#define BUTTON_VERY_LONG_US  3000000ull /* >= 3 s: very long */
#define BUTTON_DOUBLE_GAP_US 400000ull  /* 2nd press within 400 ms */

typedef struct {
    bool pressed;
    uint64_t press_us;          /* accepted press edge */
    uint64_t last_edge_us;      /* last accepted edge (debounce) */
    bool have_edge;
    bool long_sent, very_long_sent;
    bool second_press;          /* press began inside double window */
    bool pending_short;         /* short held for double detection */
    uint64_t pending_release_us;
} button_state_t;

void button_state_init(button_state_t *s);
/* Feed a raw edge. Returns true and sets *evt when an event is
 * classified (double/long/very-long on release). A short press is
 * held pending and emitted by button_poll() once the double window
 * expires, so a double never also reports a short. */
bool button_feed_edge(button_state_t *s, bool pressed, uint64_t t_us,
                      btn_evt_t *evt);
/* Time-driven events: long/very-long while held, pending short after
 * the double window. Call periodically (k_work_delayable on target). */
bool button_poll(button_state_t *s, uint64_t t_us, btn_evt_t *evt);

#ifdef __cplusplus
}
#endif
#endif
