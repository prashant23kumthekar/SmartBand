/* Host-testable FIFO tag decode + frame assembly, Rev B v0.6 §4.1.
 * Pure C99, no Zephyr/SPI: the Zephyr service_irq() burst-reads the
 * FIFO then calls max86_decode_words(). Decode is by tag, never by
 * position, so overflow/split frames cannot misalign channels.
 * FIFO rollover is DISABLED: overflow is a gap, never silent. */
#ifndef MAX86141_DECODE_H
#define MAX86141_DECODE_H
#include "max86141.h"

typedef struct {
    ppg_frame_t carry;      /* incomplete frame across batches */
    uint8_t  carry_mask;    /* bit pd*4+exp: slot filled */
    int      carry_active;
    uint32_t last_ts;       /* last timestamp-word counter */
    int      ts_valid;
    max86_diag_t diag;
} max86_decode_t;

void max86_decode_init(max86_decode_t *d);
/* Decode n_words*3 bytes into out (frames appended from out->n).
 * exp[] gives logical meaning of exposure slots 0..n_exp-1.
 * Sets FLAG_GAP on overflow/bad tag/timestamp shortfall. Returns
 * frames added, or -22 on bad arguments. */
int max86_decode_words(max86_decode_t *d, const uint8_t *bytes, unsigned n_words,
                       const exp_kind_t *exp, uint8_t n_exp, int ovf,
                       ppg_batch_t *out);
#endif
