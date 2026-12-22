/* drv_max86141 - MAX86141 optical AFE driver (plan ch.34, replaces the
 * Rev A drv_max30101 of ch.22.1). SPI on spi3 @ 8 MHz, 128-word tagged
 * FIFO, 19-bit counts, dual photodiode, picket-fence ambient rejection,
 * hardware proximity wake.
 *
 * The plan signatures take `const struct device *dev`; here that is the
 * opaque max86_dev_t so the header compiles on host. On Zephyr the caller
 * passes a `const struct spi_dt_spec *` (own chip-select on spi3).
 * Host builds: hardware calls return BAND_ENODEV after argument/config
 * validation; the pure decode/validation helpers below are fully real.
 * Not thread-safe: sensor_hub is the only steady-state caller (ch.22.1).
 */
#ifndef DRV_MAX86141_H
#define DRV_MAX86141_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "band_types.h"
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef const void *max86_dev_t; /* Zephyr: const struct spi_dt_spec * */

typedef struct {
    exp_kind_t slot[6];   /* meaning of LEDC1..LEDC6; first EXP_NONE ends it */
    uint8_t led_mask[6];  /* which of LED1..3 fire per slot (bit0 = LED1) */
} max86_seq_t;

typedef struct {
    max86_seq_t seq;
    uint16_t sr_hz;          /* 8..4096; nearest PPG_SR code, read back */
    uint8_t smp_ave;         /* 1,2,4,...,128 averaged on chip */
    uint16_t tint_x10_us;    /* 148, 294, 587 or 1173 (global) */
    uint8_t adc_range[2];    /* per PD: 0..3 = 4, 8, 16, 32 uA full scale */
    uint8_t led_range[3];    /* 0..3 = 31, 62, 93, 124 mA */
    uint8_t led_pa[3];       /* 8-bit codes; I ~= PA/256 * range (+/-50%) */
    uint8_t pd_bias[2];      /* 0x1, 0x5, 0x6, 0x7 by PD capacitance */
    uint8_t a_full;          /* free FIFO words left when INT fires, 0..127 */
    bool dual_pd, lp_mode, picket_fence, timestamp, prox_wake;
    uint8_t prox_thresh;     /* threshold unit is 2048 counts */
    uint8_t pilot_pa;        /* proximity pilot LED current code */
} max86_cfg_t;

typedef struct { uint8_t status1, ovf, count; } max86_fifo_info_t;
typedef struct {
    uint32_t irq, ovf, spi_err, bad_tag, reinit, alc_ovf, led_comp;
    uint32_t prox_in, prox_out, gap_frames;
} max86_diag_t;
typedef void (*max86_irq_cb_t)(uint64_t t_int_us, void *ctx); /* ISR ctx */

typedef enum {
    MAX86_PROF_HR_GREEN_50 = 0, /* P1 idle */
    MAX86_PROF_HR_GREEN_100,    /* P2 active */
    MAX86_PROF_HRV_GREEN_200AVG2, /* P3 option */
    MAX86_PROF_SLEEP_MULTI_50,  /* P3 sleep: green/red/IR */
    MAX86_PROF_SPO2_100,        /* P4 spot: red/IR/ambient */
    MAX86_PROF_PROX_WEAR,       /* P0 off-wrist proximity */
    MAX86_PROF_COUNT
} max86_profile_id_t;

/* ---- plan ch.34 public API ---- */
int max86141_init(max86_dev_t dev);        /* PART_ID, reset, SHDN, clear */
int max86141_configure(max86_dev_t dev, const max86_cfg_t *c);
int max86141_start(max86_dev_t dev);       /* SHDN = 0 */
int max86141_stop(max86_dev_t dev);        /* SHDN = 1, regs retained */
int max86141_irq_register(max86_dev_t dev, max86_irq_cb_t cb, void *ctx);
int max86141_service_irq(max86_dev_t dev, ppg_batch_t *out,
                         max86_fifo_info_t *info, uint64_t t_int_us);
int max86141_set_led_pa(max86_dev_t dev, uint8_t led, uint8_t code);
int max86141_set_led_range(max86_dev_t dev, uint8_t led, uint8_t range);
int max86141_set_adc_range(max86_dev_t dev, uint8_t pd, uint8_t range);
int max86141_flush_fifo(max86_dev_t dev);
int max86141_read_die_temp(max86_dev_t dev, int16_t *c_x16); /* ~29 ms */
int max86141_get_actual_sr(max86_dev_t dev, float *hz);
int max86141_get_diag(max86_dev_t dev, max86_diag_t *d);
const max86_cfg_t *max86141_profile(max86_profile_id_t id);

/* ---- pure logic (host-testable) ---- */

/* One decoded 24-bit FIFO word: 5-bit tag + 19-bit data (ch.34 step 4). */
typedef struct {
    uint8_t tag;
    uint32_t value;      /* 19-bit counts / timestamp counter */
    uint8_t pd;          /* 0 = PD1, 1 = PD2 (prox: 0/1 likewise) */
    int8_t exposure;     /* 0..5 for PD/picket words, else -1 */
    bool picket_fence;   /* exposure replaced by picket-fence filter */
    bool prox;           /* tag 25/26 */
    bool timestamp;      /* tag 31 */
    bool valid;          /* false for tag 30 and unassigned tags */
} max86_word_t;

int max86141_decode_word(const uint8_t b[3], max86_word_t *out);
void max86141_encode_word(uint8_t tag, uint32_t value, uint8_t b[3]);

/* Reject impossible combinations (ch.41): rate/averaging/TINT sets,
 * sequence shape, exposure time vs sample period, FIFO capacity. */
int max86141_validate_cfg(const max86_cfg_t *c);
uint8_t max86141_n_exposures(const max86_cfg_t *c);
uint8_t max86141_words_per_frame(const max86_cfg_t *c); /* excl. timestamp */

/* Assemble a ppg_batch_t from raw FIFO bytes by tag, not position, so an
 * overflow never misaligns channels. Frames are back-timestamped from
 * t_int_us at sr_hz/smp_ave. diag may be NULL. Returns BAND_EINVAL on
 * bad args, BAND_ENOTSUP if the sequence exceeds PPG_MAX_EXP exposures. */
int max86141_decode_fifo(const uint8_t *bytes, size_t n_words,
                         const max86_cfg_t *cfg, uint64_t t_int_us,
                         ppg_batch_t *out, max86_diag_t *diag);

/* Register encodings derived from the ch.34 profile table. */
int max86141_encode_seq_regs(const max86_cfg_t *c, uint8_t regs[3]);
uint8_t max86141_encode_ppg_cfg1(const max86_cfg_t *c); /* 0x11 */
uint8_t max86141_encode_led_range(const max86_cfg_t *c); /* 0x2A */

/* LED current helpers: I ~= PA/256 * range (typ, +/-50% per unit). */
uint16_t max86141_led_current_ua(uint8_t range, uint8_t pa);
int max86141_led_pa_for_ua(uint8_t range, uint32_t ua, uint8_t *pa);

#ifdef __cplusplus
}
#endif
#endif
