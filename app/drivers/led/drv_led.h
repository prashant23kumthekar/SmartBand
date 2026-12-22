/* drv_led - status LED (plan ch.22.5). PWM on the nRF PWM peripheral
 * so patterns need no CPU wakeups; the pattern step function is pure
 * and host-testable. Host: init returns BAND_ENODEV, pattern and
 * brightness state are real. */
#ifndef DRV_LED_H
#define DRV_LED_H
#include <stdint.h>
#include <stdbool.h>
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LED_PAT_OFF = 0, LED_PAT_CHARGING, LED_PAT_FULL, LED_PAT_LOW_BATT,
    LED_PAT_PAIRING, LED_PAT_ERROR, LED_PAT_COUNT
} led_pattern_t;

/* ---- plan ch.22.5 public API ---- */
int led_init(void);
int led_set_pattern(led_pattern_t p);
int led_set_brightness(uint8_t pct); /* 0..100 global scale */

/* ---- pure logic (host-testable) ---- */

typedef struct { uint16_t on_ms, off_ms; uint8_t brightness_pct; }
    led_step_t;
#define LED_MAX_STEPS 6
typedef struct {
    led_step_t steps[LED_MAX_STEPS];
    uint8_t n_steps;
    bool loop; /* false: pattern ends dark (error burst repeats anyway) */
} led_pattern_def_t;

const led_pattern_def_t *led_pattern_def(led_pattern_t p);
uint32_t led_pattern_period_ms(led_pattern_t p);
/* Brightness percent (0..100, before global scale) at elapsed_ms. */
uint8_t led_pattern_step(led_pattern_t p, uint32_t elapsed_ms);

/* Current state, for the PWM work handler and host tests. */
led_pattern_t led_get_pattern(void);
uint8_t led_get_brightness(void);
/* Effective output percent now: pattern step x global brightness. */
uint8_t led_output_pct(uint32_t elapsed_ms);

#ifdef __cplusplus
}
#endif
#endif
