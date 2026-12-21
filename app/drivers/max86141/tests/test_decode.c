/* Host test: gcc -std=c99 -I.. -I../../../../algorithms/src/common \
 *   test_decode.c ../max86141_decode.c ../max86141_profiles.c -o /tmp/t && /tmp/t */
#include "../max86141_decode.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void word(uint8_t *b, uint8_t tag, uint32_t v)
{
    uint32_t w = ((uint32_t)tag << 19) | (v & 0x7FFFFu);
    b[0] = w >> 16; b[1] = w >> 8; b[2] = w;
}
int main(void)
{
    max86_decode_t d; max86_decode_init(&d);
    ppg_batch_t out; memset(&out, 0, sizeof(out));
    exp_kind_t exp[1] = {EXP_GREEN};
    uint8_t buf[3 * 6];
    word(buf + 0, 1, 100000); word(buf + 3, 7, 90000);   /* frame 0 PD1/PD2 */
    word(buf + 6, 1, 101000); word(buf + 9, 7, 91000);   /* frame 1 */
    word(buf + 12, 30, 0);                                /* INVALID */
    word(buf + 15, 31, 42);                               /* TIMESTAMP */
    int n = max86_decode_words(&d, buf, 6, exp, 1, 0, &out);
    assert(n == 2 && out.n == 2);
    assert(out.f[0].pd1[0] == 100000 && out.f[0].pd2[0] == 90000);
    assert(out.f[1].pd1[0] == 101000 && out.ts_counter == 42);
    assert(!(out.flags & FLAG_GAP));
    /* overflow = gap, never silent (rollover disabled) */
    memset(&out, 0, sizeof(out));
    word(buf, 1, 50000);
    max86_decode_words(&d, buf, 1, exp, 1, 3, &out);
    assert(out.flags & FLAG_GAP && d.diag.ovf == 1);
    /* picket-fence: exposure missing, pf bit set */
    max86_decode_init(&d); memset(&out, 0, sizeof(out));
    word(buf, 13, 0); word(buf + 3, 1, 70000);
    max86_decode_words(&d, buf, 2, exp, 1, 0, &out);
    assert(out.flags & FLAG_PF);
    /* profiles: continuous P1/P3, timestamp mandatory */
    assert(max86141_profile(MAX86_PROF_HR_GREEN_50)->sr_hz == 50);
    assert(max86141_profile(MAX86_PROF_SLEEP_MULTI_50)->timestamp);
    assert(max86141_profile(MAX86_PROF_PROX_WEAR)->prox_wake);
    printf("test_decode PASS\n");
    return 0;
}
