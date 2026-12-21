#include "max86141_decode.h"
#include <string.h>

void max86_decode_init(max86_decode_t *d) { memset(d, 0, sizeof(*d)); }

static void decode_word(const uint8_t *b, uint8_t *tag, uint32_t *v)
{
    uint32_t w = ((uint32_t)b[0] << 16) | ((uint32_t)b[1] << 8) | b[2];
    *tag = (uint8_t)((w >> 19) & 0x1F); /* 5-bit tag */
    *v = w & 0x7FFFFu;                 /* 19-bit data */
}

int max86_decode_words(max86_decode_t *d, const uint8_t *bytes, unsigned n_words,
                       const exp_kind_t *exp, uint8_t n_exp, int ovf,
                       ppg_batch_t *out)
{
    if (!d || !bytes || !exp || !out || n_exp == 0 || n_exp > PPG_MAX_EXP)
        return -22;
    if (ovf > 0) { out->flags |= FLAG_GAP; d->diag.ovf++; }
    unsigned added = 0;
    for (unsigned i = 0; i < n_words; i++) {
        uint8_t tag; uint32_t v;
        decode_word(bytes + 3 * i, &tag, &v);
        if (tag >= 1 && tag <= 12) {           /* PD1 exp0-5 / PD2 exp0-5 */
            unsigned pd = (tag - 1) / 6, e = (tag - 1) % 6;
            if (e >= n_exp) { d->diag.bad_tag++; out->flags |= FLAG_GAP; continue; }
            if (pd == 0 && e == 0 && d->carry_active &&
                (d->carry_mask & 0x01u)) {     /* new frame starts */
                if (out->n < PPG_BATCH_FRAMES) { out->f[out->n++] = d->carry; added++; }
                else out->flags |= FLAG_GAP;
                memset(&d->carry, 0, sizeof(d->carry));
                d->carry_mask = 0;
            }
            d->carry_active = 1;
            if (pd == 0) d->carry.pd1[e] = v; else d->carry.pd2[e] = v;
            d->carry_mask |= (uint8_t)(1u << (pd * 4 + e));
        } else if ((tag >= 13 && tag <= 15) || (tag >= 19 && tag <= 21)) {
            unsigned pd = tag >= 19 ? 1 : 0, e = tag - (pd ? 19 : 13);
            d->carry_active = 1;               /* exposure missing, not zero */
            if (pd == 0) d->carry.pf1 |= (uint8_t)(1u << e);
            else         d->carry.pf2 |= (uint8_t)(1u << e);
            out->flags |= FLAG_PF;
        } else if (tag == 25 || tag == 26) {   /* PROX1/PROX2 */
            out->flags |= FLAG_PROX;
        } else if (tag == 30) {                /* INVALID: empty read */
            /* counted implicitly, discarded */
        } else if (tag == 31) {                /* TIMESTAMP, 1 per 8 samples */
            if (d->ts_valid) {
                uint32_t delta = (v - d->last_ts) & 0x7FFFFu;
                /* expected advance is tracked by caller cadence; a jump
                 * beyond one tick with no frames is surfaced as gap */
                if (delta > 1 && added == 0 && !d->carry_active) {
                    d->diag.gap_frames += (delta - 1) * 8u;
                    out->flags |= FLAG_GAP;
                }
            }
            d->last_ts = v; d->ts_valid = 1; out->ts_counter = v;
        } else {
            d->diag.bad_tag++; out->flags |= FLAG_GAP;
        }
    }
    /* flush completed carry if all expected PD1 exposures present */
    uint8_t want = (uint8_t)((1u << n_exp) - 1u);
    if (d->carry_active && (d->carry_mask & want) == want &&
        out->n < PPG_BATCH_FRAMES) {
        out->f[out->n++] = d->carry; added++;
        memset(&d->carry, 0, sizeof(d->carry));
        d->carry_mask = 0; d->carry_active = 0;
    }
    memcpy(out->exp, exp, n_exp * sizeof(exp_kind_t));
    out->n_exp = n_exp;
    return (int)added;
}
