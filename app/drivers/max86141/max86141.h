/* drv_max86141 public API, Rev B v0.6 §4.1.
 * SKELETON: types/API/profiles/decode are implemented and host-tested;
 * SPI/board glue (max86141.c) is NOT yet written or board-tested.
 * Only sensor_hub (t_acq) calls this driver in steady state.
 * Counts are 19-bit, full scale 524288. */
#ifndef MAX86141_H
#define MAX86141_H
#include <stdbool.h>
#include <stdint.h>
#include "../../../algorithms/src/common/band_types.h"

struct device; /* Zephyr device; opaque here for host builds */

typedef struct {
    exp_kind_t slot[6];   /* LEDC1..LEDC6; first EXP_NONE ends sequence */
    uint8_t    led_mask[6]; /* bit0=LED1 green, bit1=LED2 red, bit2=LED3 IR */
} max86_seq_t;

typedef struct {
    max86_seq_t seq;
    uint16_t sr_hz;        /* 8..4096, read back after configure */
    uint8_t  smp_ave;      /* 1,2,4,...,128 on-chip averaging */
    uint16_t tint_x10_us;  /* 148, 294, 587 or 1173, global */
    uint8_t  adc_range[2]; /* per PD: 0..3 = 4,8,16,32 uA FS */
    uint8_t  led_range[3]; /* 0..3 = 31,62,93,124 mA */
    uint8_t  led_pa[3];    /* I ~= PA/256*range, +/-50% per unit */
    uint8_t  pd_bias[2];   /* 0x1,0x5,0x6,0x7 by PD capacitance */
    uint8_t  a_full;       /* free FIFO words when INT fires */
    bool dual_pd, lp_mode, picket_fence, timestamp, prox_wake;
    uint8_t prox_thresh, pilot_pa; /* threshold unit 2048 counts */
} max86_cfg_t;

typedef struct { uint8_t status1, ovf, count; } max86_fifo_info_t;
typedef struct {
    uint32_t irq, ovf, spi_err, bad_tag, reinit, alc_ovf, led_comp,
             prox_in, prox_out, gap_frames;
} max86_diag_t;
typedef void (*max86_irq_cb_t)(uint64_t t_int_us, void *ctx);

typedef enum {
    MAX86_PROF_HR_GREEN_50,        /* P1 idle, continuous */
    MAX86_PROF_HR_GREEN_100,       /* P2 active */
    MAX86_PROF_HRV_GREEN_200AVG2,  /* P3 option */
    MAX86_PROF_SLEEP_MULTI_50,     /* P3 sleep, continuous G/R/IR */
    MAX86_PROF_SPO2_100,           /* P4 spot */
    MAX86_PROF_PROX_WEAR,          /* P0 off-wrist */
    MAX86_PROF_COUNT
} max86_profile_id_t;

int max86141_init(const struct device *dev);
int max86141_configure(const struct device *dev, const max86_cfg_t *c);
int max86141_start(const struct device *dev);
int max86141_stop(const struct device *dev);
int max86141_irq_register(const struct device *dev, max86_irq_cb_t cb, void *ctx);
int max86141_service_irq(const struct device *dev, ppg_batch_t *out,
                         max86_fifo_info_t *info, uint64_t t_int_us);
int max86141_set_led_pa(const struct device *dev, uint8_t led, uint8_t code);
int max86141_set_led_range(const struct device *dev, uint8_t led, uint8_t range);
int max86141_set_adc_range(const struct device *dev, uint8_t pd, uint8_t range);
int max86141_flush_fifo(const struct device *dev);
int max86141_read_die_temp(const struct device *dev, int16_t *c_x16);
int max86141_get_actual_sr(const struct device *dev, float *hz);
int max86141_get_diag(const struct device *dev, max86_diag_t *d);
const max86_cfg_t *max86141_profile(max86_profile_id_t id);
#endif
