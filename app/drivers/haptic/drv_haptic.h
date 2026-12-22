/* drv_haptic - vibration motor driver (plan ch.22.3), e.g. DRV2605L
 * (I2C 0x5A) with LRA library, EN pin driven only while playing.
 * Opaque dev pointer (Zephyr: const struct i2c_dt_spec *) so the header
 * compiles on host. Pattern table and 1-slot pre-emptive queue logic
 * are pure and host-testable; host hardware calls return BAND_ENODEV. */
#ifndef DRV_HAPTIC_H
#define DRV_HAPTIC_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef const void *haptic_dev_t; /* Zephyr: const struct i2c_dt_spec * */

typedef enum {
    HAP_TICK = 0, HAP_CLICK, HAP_NOTIFY, HAP_ALARM,
    HAP_SUCCESS, HAP_WARNING, HAP_FALL_PROMPT, HAP_PATTERN_COUNT
} hap_pattern_t;

/* ---- plan ch.22.3 public API ---- */
int haptic_init(haptic_dev_t dev);
int haptic_play(hap_pattern_t p);      /* non-blocking, queued */
int haptic_stop(void);
int haptic_set_intensity(uint8_t pct); /* 0..100 */

/* ---- pure logic (host-testable) ---- */

typedef struct {
    uint16_t on_ms, off_ms;
    uint8_t intensity_pct; /* relative to global intensity */
} hap_step_t;

#define HAP_MAX_STEPS 8
typedef struct {
    hap_step_t steps[HAP_MAX_STEPS];
    uint8_t n_steps;
    uint8_t priority; /* higher pre-empts; alarm/fall highest */
    uint8_t repeats;  /* extra full repeats (alarm) */
} hap_pattern_def_t;

const hap_pattern_def_t *haptic_pattern_def(hap_pattern_t p);
uint32_t haptic_pattern_duration_ms(hap_pattern_t p);
/* Motor state at elapsed_ms into the pattern; false when finished. */
bool haptic_pattern_step_at(hap_pattern_t p, uint32_t elapsed_ms,
                            uint8_t *intensity_pct);

/* 1-slot queue: a new alarm/fall pre-empts a lower-priority pattern,
 * otherwise it waits in the single slot (a queued lower-priority
 * pattern is dropped for a higher-priority arrival). */
typedef enum {
    HAP_Q_START = 0,  /* was idle: start now */
    HAP_Q_PREEMPT,    /* stop current, start new now */
    HAP_Q_QUEUED,     /* stored in the slot */
    HAP_Q_DROPPED     /* slot held something at least as urgent */
} hap_queue_action_t;

typedef struct {
    hap_pattern_t current;
    bool active;
    hap_pattern_t queued;
    bool has_queued;
} hap_queue_t;

void haptic_queue_init(hap_queue_t *q);
hap_queue_action_t haptic_queue_push(hap_queue_t *q, hap_pattern_t p);
/* Current finished: promotes the queued pattern. True if one started. */
bool haptic_queue_finish(hap_queue_t *q, hap_pattern_t *next);
void haptic_queue_clear(hap_queue_t *q);

#ifdef __cplusplus
}
#endif
#endif
