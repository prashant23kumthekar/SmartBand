/* Host tests for the driver slice (plan ch.22 + Rev B ch.34).
 * Includes use relative paths so the build does not depend on one
 * -I flag per driver directory. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../../drivers/max86141/drv_max86141.h"
#include "../../drivers/max86141/max86141_regs.h"
#include "../../drivers/lsm6dso/drv_lsm6dso.h"
#include "../../drivers/lsm6dso/mlc_activity.h"
#include "../../drivers/lsm6dso/fsm_fall.h"
#include "../../drivers/haptic/drv_haptic.h"
#include "../../drivers/pmic/drv_pmic.h"
#include "../../drivers/fuelgauge/drv_fuelgauge.h"
#include "../../drivers/button/drv_button.h"
#include "../../drivers/led/drv_led.h"
#include "../../drivers/skin_temp/drv_skin_temp.h"

static int dummy_dev; /* opaque non-NULL dev handle for host stubs */
#define DEV ((const void *)&dummy_dev)

static void test_max86141_decode(void)
{
    max86_word_t w;
    uint8_t b[3];

    /* Tag 1: PD1 exposure 0, full-scale-ish 19-bit value. */
    max86141_encode_word(1u, 0x7FFFFu, b);
    assert(max86141_decode_word(b, &w) == BAND_OK);
    assert(w.valid && w.pd == 0 && w.exposure == 0 && !w.picket_fence);
    assert(w.value == 0x7FFFFu);

    /* Tag 12: PD2 exposure 5. */
    max86141_encode_word(12u, 12345u, b);
    assert(max86141_decode_word(b, &w) == BAND_OK);
    assert(w.valid && w.pd == 1 && w.exposure == 5 && w.value == 12345u);

    /* Picket-fence tags 13..15 (PD1) and 19..21 (PD2). */
    max86141_encode_word(14u, 777u, b);
    assert(max86141_decode_word(b, &w) == BAND_OK);
    assert(w.valid && w.picket_fence && w.pd == 0 && w.exposure == 1);
    max86141_encode_word(21u, 888u, b);
    assert(max86141_decode_word(b, &w) == BAND_OK);
    assert(w.valid && w.picket_fence && w.pd == 1 && w.exposure == 2);

    /* Proximity, timestamp, invalid, unassigned. */
    max86141_encode_word(MAX86_TAG_PROX1, 16384u, b);
    assert(max86141_decode_word(b, &w) == BAND_OK);
    assert(w.valid && w.prox && w.pd == 0);
    max86141_encode_word(MAX86_TAG_TIMESTAMP, 4096u, b);
    assert(max86141_decode_word(b, &w) == BAND_OK);
    assert(w.valid && w.timestamp && w.value == 4096u);
    max86141_encode_word(MAX86_TAG_INVALID, 0u, b);
    assert(max86141_decode_word(b, &w) == BAND_OK);
    assert(!w.valid);
    max86141_encode_word(0u, 0u, b);
    assert(max86141_decode_word(b, &w) == BAND_OK);
    assert(!w.valid);
    assert(max86141_decode_word(NULL, &w) == BAND_EINVAL);
    assert(max86141_decode_word(b, NULL) == BAND_EINVAL);

    /* 19-bit masking: bits above the data field belong to the tag. */
    max86141_encode_word(2u, 0xFFFFFu, b);
    assert(max86141_decode_word(b, &w) == BAND_OK);
    assert(w.tag == 2u && w.value == 0x7FFFFu);
}

static void test_max86141_profiles_and_validation(void)
{
    int id;
    uint8_t regs[3];
    max86_cfg_t bad;

    for (id = 0; id < MAX86_PROF_COUNT; id++) {
        const max86_cfg_t *p = max86141_profile((max86_profile_id_t)id);
        assert(p != NULL);
        assert(max86141_validate_cfg(p) == BAND_OK);
    }
    assert(max86141_profile(MAX86_PROF_COUNT) == NULL);

    /* Register encodings match the ch.34 profile table. */
    assert(max86141_encode_seq_regs(
               max86141_profile(MAX86_PROF_HR_GREEN_50), regs) == BAND_OK);
    assert(regs[0] == 0x01 && regs[1] == 0x00 && regs[2] == 0x00);
    assert(max86141_encode_seq_regs(
               max86141_profile(MAX86_PROF_SLEEP_MULTI_50), regs) == BAND_OK);
    assert(regs[0] == 0x21 && regs[1] == 0x03);
    assert(max86141_encode_seq_regs(
               max86141_profile(MAX86_PROF_SPO2_100), regs) == BAND_OK);
    assert(regs[0] == 0x32 && regs[1] == 0x09);
    assert(max86141_encode_ppg_cfg1(
               max86141_profile(MAX86_PROF_HR_GREEN_50)) == 0x29);
    assert(max86141_encode_ppg_cfg1(
               max86141_profile(MAX86_PROF_SLEEP_MULTI_50)) == 0x2A);
    assert(max86141_encode_ppg_cfg1(
               max86141_profile(MAX86_PROF_SPO2_100)) == 0x2B);
    assert(max86141_encode_led_range(
               max86141_profile(MAX86_PROF_HR_GREEN_50)) == 0x14);
    assert(max86141_words_per_frame(
               max86141_profile(MAX86_PROF_SPO2_100)) == 6u); /* dual PD */

    /* Invalid combinations are rejected. */
    bad = *max86141_profile(MAX86_PROF_SLEEP_MULTI_50);
    bad.sr_hz = 4096u; bad.tint_x10_us = 1173u; /* 3 exposures > period */
    assert(max86141_validate_cfg(&bad) == BAND_EINVAL);
    bad = *max86141_profile(MAX86_PROF_HR_GREEN_50);
    bad.smp_ave = 3u; /* not a power of two */
    assert(max86141_validate_cfg(&bad) == BAND_EINVAL);
    bad = *max86141_profile(MAX86_PROF_HR_GREEN_50);
    bad.tint_x10_us = 200u;
    assert(max86141_validate_cfg(&bad) == BAND_EINVAL);
    bad = *max86141_profile(MAX86_PROF_SPO2_100);
    bad.seq.led_mask[2] = 0x01u; /* ambient must be dark */
    assert(max86141_validate_cfg(&bad) == BAND_EINVAL);
    bad = *max86141_profile(MAX86_PROF_PROX_WEAR);
    bad.prox_thresh = 0u;
    assert(max86141_validate_cfg(&bad) == BAND_EINVAL);
    assert(max86141_validate_cfg(NULL) == BAND_EINVAL);

    /* LED current: 12 mA on the 31 mA range is PA 0x63 (plan). */
    {
        uint8_t pa = 0u;
        assert(max86141_led_pa_for_ua(0u, 12000u, &pa) == BAND_OK);
        assert(pa == 0x63u);
        assert(max86141_led_current_ua(0u, 0x63u) > 11000u);
        assert(max86141_led_current_ua(0u, 0x63u) < 13000u);
        assert(max86141_led_pa_for_ua(0u, 40000u, &pa) == BAND_EINVAL);
        assert(max86141_led_pa_for_ua(4u, 1000u, &pa) == BAND_EINVAL);
    }
}

static void test_max86141_fifo_assembly(void)
{
    /* SLEEP_MULTI_50: 3 exposures x dual PD = 6 words/frame.
     * Two frames, second frame green PD1 replaced by picket-fence,
     * plus a timestamp word and an invalid word. */
    const max86_cfg_t *cfg = max86141_profile(MAX86_PROF_SLEEP_MULTI_50);
    uint8_t bytes[16 * 3];
    size_t n = 0;
    int frame, exp;
    ppg_batch_t batch;
    max86_diag_t diag;

    for (frame = 0; frame < 2; frame++) {
        for (exp = 0; exp < 3; exp++) {
            uint8_t tag1 = (uint8_t)(1 + exp);
            if (frame == 1 && exp == 0) tag1 = 13u; /* picket-fence PD1 */
            max86141_encode_word(tag1, (uint32_t)(1000 * frame + exp),
                                 bytes + n * 3); n++;
            max86141_encode_word((uint8_t)(7 + exp),
                                 (uint32_t)(2000 * frame + exp),
                                 bytes + n * 3); n++;
        }
    }
    max86141_encode_word(MAX86_TAG_TIMESTAMP, 16u, bytes + n * 3); n++;
    max86141_encode_word(MAX86_TAG_INVALID, 0u, bytes + n * 3); n++;

    memset(&diag, 0, sizeof(diag));
    assert(max86141_decode_fifo(bytes, n, cfg, 1000000ull, &batch,
                                &diag) == BAND_OK);
    assert(batch.n == 2u && batch.n_exp == 3u && batch.pd_mask == 0x03u);
    assert(batch.exp[0] == EXP_GREEN && batch.exp[1] == EXP_RED &&
           batch.exp[2] == EXP_IR);
    assert(batch.f[0].pd1[0] == 0u && batch.f[0].pd2[2] == 2u);
    assert(batch.f[1].pd1[0] == 1000u && batch.f[1].pd2[0] == 2000u);
    assert(batch.f[1].pf1 == 0x01u && batch.f[1].pf2 == 0u);
    assert(batch.ts_counter == 16u);
    assert(diag.bad_tag == 1u);
    /* 50 sps: frames 20 ms apart, last at the interrupt time. */
    assert(batch.f[1].t_us == 1000000ull);
    assert(batch.f[0].t_us == 980000ull);
    assert(batch.t_first_us == 980000ull);
    assert(batch.fs_est_x100 == 5000u);

    /* Timestamp jump of 24 ticks = 2 missed 8-sample blocks. */
    {
        uint8_t ts[2 * 3];
        max86141_encode_word(MAX86_TAG_TIMESTAMP, 8u, ts);
        max86141_encode_word(MAX86_TAG_TIMESTAMP, 32u, ts + 3);
        memset(&diag, 0, sizeof(diag));
        assert(max86141_decode_fifo(ts, 2u, cfg, 0ull, &batch,
                                    &diag) == BAND_OK);
        assert(batch.n == 0u);
        assert(diag.gap_frames == 2u);
        assert(batch.flags & FLAG_GAP);
    }

    /* Host hardware stubs. */
    assert(max86141_init(DEV) == BAND_ENODEV);
    assert(max86141_init(NULL) == BAND_EINVAL);
    assert(max86141_configure(DEV, cfg) == BAND_ENODEV);
    {
        float hz = 0.0f;
        max86_diag_t d;
        assert(max86141_get_actual_sr(DEV, &hz) == BAND_OK);
        assert(hz > 49.0f && hz < 51.0f);
        assert(max86141_get_diag(DEV, &d) == BAND_OK);
        assert(max86141_set_led_pa(DEV, 3u, 0u) == BAND_EINVAL);
        assert(max86141_set_adc_range(DEV, 0u, 4u) == BAND_EINVAL);
    }
}

static void put_lsm_word(uint8_t *b, uint8_t tag, int16_t x, int16_t y,
                         int16_t z)
{
    b[0] = (uint8_t)(tag << 3);
    b[1] = (uint8_t)x; b[2] = (uint8_t)((uint16_t)x >> 8);
    b[3] = (uint8_t)y; b[4] = (uint8_t)((uint16_t)y >> 8);
    b[5] = (uint8_t)z; b[6] = (uint8_t)((uint16_t)z >> 8);
}

static void test_lsm6dso(void)
{
    uint8_t b[7];
    lsm6dso_fifo_word_t w;
    imu_mode_cfg_t mc;

    put_lsm_word(b, LSM_TAG_ACCEL, 8192, -4096, 0);
    assert(lsm6dso_decode_fifo_word(b, &w) == BAND_OK);
    assert(w.tag == LSM_TAG_ACCEL && w.v[0] == 8192 && w.v[1] == -4096);
    /* +/-4 g: 0.122 mg/LSB, so 8192 LSB = 999 mg ~ 1 g. */
    assert(lsm6dso_accel_raw_to_mg(8192, 4u) == 999);
    assert(lsm6dso_accel_raw_to_mg(-8192, 4u) == -999);
    assert(lsm6dso_accel_raw_to_mg(16384, 2u) == 999);
    assert(lsm6dso_accel_raw_to_mg(1000, 3u) == 0); /* bad range */
    /* +/-500 dps: 17.5 mdps/LSB, 1000 LSB = 17.50 dps = 1750 cdps. */
    assert(lsm6dso_gyro_raw_to_cdps(1000, 500u) == 1750);
    assert(lsm6dso_gyro_raw_to_cdps(-1000, 500u) == -1750);
    assert(lsm6dso_gyro_raw_to_cdps(1000, 125u) == 438);
    assert(lsm6dso_gyro_raw_to_cdps(1000, 999u) == 0);

    /* FIFO assembly: gyro word pairs with following accel words. */
    {
        uint8_t fifo[4 * 7];
        imu_sample_t out[4];
        size_t n = 0;
        imu_diag_t diag;
        put_lsm_word(fifo, LSM_TAG_GYRO, 1000, 0, 0);
        put_lsm_word(fifo + 7, LSM_TAG_ACCEL, 0, 0, 8192);
        put_lsm_word(fifo + 14, LSM_TAG_ACCEL, 0, 0, 8192);
        put_lsm_word(fifo + 21, 0x1Fu, 0, 0, 0); /* unknown tag */
        memset(&diag, 0, sizeof(diag));
        assert(lsm6dso_decode_fifo(fifo, 4u, 4u, 500u, 104u, 1000000ull,
                                   out, 4u, &n, &diag) == BAND_OK);
        assert(n == 2u);
        assert(out[0].az == 999 && out[0].gx == 1750);
        assert(out[1].t_us == 1000000ull);
        assert(out[0].t_us < out[1].t_us);
        assert(diag.bad_tag == 1u);
    }

    assert(lsm6dso_mode_cfg(IMU_MODE_LP26, &mc) == BAND_OK);
    assert(mc.accel_odr_hz == 26u && mc.gyro_odr_hz == 0u);
    assert(lsm6dso_mode_cfg(IMU_MODE_WORKOUT_6AX104, &mc) == BAND_OK);
    assert(mc.accel_odr_hz == 104u && mc.gyro_odr_hz == 104u &&
           mc.fs_dps == 500u);
    assert(lsm6dso_mode_cfg((imu_mode_t)99, &mc) == BAND_EINVAL);

    /* Embedded programs: checksums in the headers must verify. */
    assert(lsm6dso_embedded_programs_valid());
    assert(lsm6dso_ucf_validate(&mlc_activity_ucf) == BAND_OK);
    assert(lsm6dso_ucf_validate(&fsm_fall_ucf) == BAND_OK);
    {
        imu_ucf_t tampered = mlc_activity_ucf;
        tampered.checksum ^= 1u;
        assert(lsm6dso_ucf_validate(&tampered) == BAND_EINVAL);
    }

    assert(lsm6dso_drv_init(DEV) == BAND_ENODEV);
    assert(lsm6dso_drv_set_mode(DEV, (imu_mode_t)99) == BAND_EINVAL);
    assert(lsm6dso_drv_set_fifo_watermark(DEV, 600u) == BAND_EINVAL);
}

static void test_haptic(void)
{
    hap_queue_t q;
    hap_pattern_t next = HAP_TICK;
    uint8_t inten = 0u;

    assert(haptic_pattern_def(HAP_ALARM) != NULL);
    assert(haptic_pattern_def(HAP_PATTERN_COUNT) == NULL);
    assert(haptic_pattern_duration_ms(HAP_CLICK) == 30u);
    assert(haptic_pattern_duration_ms(HAP_ALARM) ==
           (250u + 150u + 250u + 350u) * 5u);
    assert(haptic_pattern_step_at(HAP_NOTIFY, 0u, &inten) && inten == 80u);
    assert(haptic_pattern_step_at(HAP_NOTIFY, 100u, &inten) && inten == 0u);
    assert(haptic_pattern_step_at(HAP_NOTIFY, 200u, &inten) && inten == 80u);
    assert(!haptic_pattern_step_at(HAP_NOTIFY, 10000u, &inten));

    haptic_queue_init(&q);
    assert(haptic_queue_push(&q, HAP_NOTIFY) == HAP_Q_START);
    assert(haptic_queue_push(&q, HAP_TICK) == HAP_Q_QUEUED);
    assert(haptic_queue_push(&q, HAP_CLICK) == HAP_Q_QUEUED);
    assert(haptic_queue_push(&q, HAP_TICK) == HAP_Q_DROPPED);
    /* Alarm pre-empts the playing notify; queued click survives. */
    assert(haptic_queue_push(&q, HAP_ALARM) == HAP_Q_PREEMPT);
    assert(q.current == HAP_ALARM);
    assert(haptic_queue_finish(&q, &next) && next == HAP_CLICK);
    assert(!haptic_queue_finish(&q, &next) && !q.active);

    assert(haptic_init(DEV) == BAND_ENODEV);
    assert(haptic_play(HAP_PATTERN_COUNT) == BAND_EINVAL);
    assert(haptic_set_intensity(101u) == BAND_EINVAL);
    assert(haptic_set_intensity(50u) == BAND_OK);
}

static int pmic_cb_count;
static chg_state_t pmic_cb_last;
static void on_pmic(chg_state_t s, void *ctx)
{
    (void)ctx;
    pmic_cb_count++;
    pmic_cb_last = s;
}

static void test_pmic_fuelgauge(void)
{
    assert(pmic_charge_state_from_status(0u) == CHG_NONE);
    assert(pmic_charge_state_from_status(
               PMIC_ST_VBUS_PRESENT | PMIC_ST_CC) == CHG_CC);
    assert(pmic_charge_state_from_status(
               PMIC_ST_VBUS_PRESENT | PMIC_ST_CV) == CHG_CV);
    assert(pmic_charge_state_from_status(
               PMIC_ST_VBUS_PRESENT | PMIC_ST_DONE) == CHG_DONE);
    assert(pmic_charge_state_from_status(
               PMIC_ST_VBUS_PRESENT | PMIC_ST_FAULT) == CHG_FAULT);
    assert(pmic_is_charging(CHG_CC) && !pmic_is_charging(CHG_DONE));

    assert(pmic_validate_charge_current_ma(200u) == BAND_OK);
    assert(pmic_validate_charge_current_ma(5u) == BAND_EINVAL);
    assert(pmic_validate_charge_current_ma(600u) == BAND_EINVAL);
    assert(pmic_round_charge_current_ma(207u) == 200u);
    assert(pmic_round_charge_current_ma(999u) == 500u);
    assert(pmic_round_charge_current_ma(1u) == 10u);

    assert(pmic_irq_register(on_pmic, NULL) == BAND_OK);
    pmic_notify_state(CHG_CC);
    pmic_notify_state(CHG_CC); /* no change: no second callback */
    assert(pmic_cb_count == 1 && pmic_cb_last == CHG_CC);
    pmic_notify_state(CHG_DONE);
    assert(pmic_cb_count == 2);
    assert(pmic_init() == BAND_ENODEV);
    assert(pmic_set_charge_current_ma(5u) == BAND_EINVAL);

    /* Fuel gauge LUT: endpoints, exact points, interpolation. */
    assert(fg_soc_from_vbat_mv(3300u, 0u) == 0u);
    assert(fg_soc_from_vbat_mv(3000u, 0u) == 0u);
    assert(fg_soc_from_vbat_mv(4200u, 0u) == 100u);
    assert(fg_soc_from_vbat_mv(4300u, 0u) == 100u);
    assert(fg_soc_from_vbat_mv(3800u, 0u) == 55u);
    assert(fg_soc_from_vbat_mv(3850u, 0u) == 63u); /* 55 + 15/2 = 62.5 */
    /* Load compensation: 100 mA x 150 mOhm = 15 mV sag added back. */
    assert(fg_soc_from_vbat_mv(3785u, 100u) ==
           fg_soc_from_vbat_mv(3800u, 0u));
    assert(fg_soc_from_vbat_mv(3700u, 0u) <
           fg_soc_from_vbat_mv(3900u, 0u));

    {
        fg_soc_filter_t f;
        fg_soc_filter_init(&f);
        assert(fg_soc_filter_update(&f, 80u) == 80u); /* first: snap */
        assert(fg_soc_filter_update(&f, 60u) == 79u); /* slew 1 %/step */
        assert(fg_soc_filter_update(&f, 60u) == 78u);
        assert(fg_soc_filter_update(&f, 90u) == 79u);
    }

    {
        int16_t t = 0;
        assert(fg_temp_c_x10_from_ntc_ohms(10000u, &t) == BAND_OK);
        assert(t == 250); /* 10 kOhm = 25.0 C */
        assert(fg_temp_c_x10_from_ntc_ohms(20000u, &t) == BAND_OK);
        assert(t < 250 && t > 50);
        assert(fg_temp_c_x10_from_ntc_ohms(0u, &t) == BAND_EINVAL);
    }
    assert(fg_init() == BAND_ENODEV);
}

static void test_button(void)
{
    button_state_t s;
    btn_evt_t e = BTN_SHORT;
    const uint64_t ms = 1000ull;

    /* Short: held pending, emitted after the double window. */
    button_state_init(&s);
    assert(!button_feed_edge(&s, true, 0ull, &e));
    assert(!button_feed_edge(&s, false, 100ull * ms, &e));
    assert(!button_poll(&s, 400ull * ms, &e));
    assert(button_poll(&s, 501ull * ms, &e) && e == BTN_SHORT);

    /* Double: two shorts inside the gap, no stray short. */
    button_state_init(&s);
    assert(!button_feed_edge(&s, true, 0ull, &e));
    assert(!button_feed_edge(&s, false, 100ull * ms, &e));
    assert(!button_feed_edge(&s, true, 250ull * ms, &e));
    assert(button_feed_edge(&s, false, 350ull * ms, &e) && e == BTN_DOUBLE);
    assert(!button_poll(&s, 2000ull * ms, &e));

    /* Long via poll while held; release adds nothing. */
    button_state_init(&s);
    assert(!button_feed_edge(&s, true, 0ull, &e));
    assert(!button_poll(&s, 500ull * ms, &e));
    assert(button_poll(&s, 650ull * ms, &e) && e == BTN_LONG);
    assert(!button_feed_edge(&s, false, 900ull * ms, &e));

    /* Very long via poll, and via release without polling. */
    button_state_init(&s);
    assert(!button_feed_edge(&s, true, 0ull, &e));
    assert(button_poll(&s, 3100ull * ms, &e) && e == BTN_VERY_LONG);
    assert(!button_feed_edge(&s, false, 3200ull * ms, &e));
    button_state_init(&s);
    assert(!button_feed_edge(&s, true, 0ull, &e));
    assert(button_feed_edge(&s, false, 3500ull * ms, &e) &&
           e == BTN_VERY_LONG);

    /* Debounce: bounce edges inside 30 ms are ignored. */
    button_state_init(&s);
    assert(!button_feed_edge(&s, true, 0ull, &e));
    assert(!button_feed_edge(&s, false, 5ull * ms, &e)); /* bounce */
    assert(s.pressed);
    assert(!button_feed_edge(&s, false, 100ull * ms, &e));
    assert(button_poll(&s, 600ull * ms, &e) && e == BTN_SHORT);

    assert(button_init() == BAND_ENODEV);
    assert(button_register(NULL, NULL) == BAND_EINVAL);
}

static void test_led_skin_temp(void)
{
    assert(led_pattern_step(LED_PAT_OFF, 0u) == 0u);
    assert(led_pattern_step(LED_PAT_FULL, 12345u) == 100u);
    assert(led_pattern_step(LED_PAT_PAIRING, 0u) == 100u);
    assert(led_pattern_step(LED_PAT_PAIRING, 200u) == 0u);
    assert(led_pattern_step(LED_PAT_PAIRING, 300u) == 100u); /* loops */
    assert(led_pattern_period_ms(LED_PAT_PAIRING) == 300u);
    assert(led_pattern_step(LED_PAT_CHARGING, 900u) == 100u);
    assert(led_pattern_step(LED_PAT_ERROR, 0u) == 100u);
    assert(led_pattern_step(LED_PAT_ERROR, 150u) == 0u);
    assert(led_pattern_step(LED_PAT_COUNT, 0u) == 0u);

    assert(led_set_pattern(LED_PAT_PAIRING) == BAND_OK);
    assert(led_get_pattern() == LED_PAT_PAIRING);
    assert(led_set_brightness(50u) == BAND_OK);
    assert(led_output_pct(0u) == 50u);
    assert(led_output_pct(200u) == 0u);
    assert(led_set_brightness(101u) == BAND_EINVAL);
    assert(led_set_pattern(LED_PAT_COUNT) == BAND_EINVAL);
    assert(led_init() == BAND_ENODEV);

    /* TMP117: 25 C = 3200 LSB, 36.50 C skin = 4672 LSB. */
    assert(skin_temp_raw_to_c_x100(3200) == 2500);
    assert(skin_temp_raw_to_c_x100(4672) == 3650);
    assert(skin_temp_raw_to_c_x100(-1280) == -1000);
    assert(skin_temp_plausible_c_x100(3650));
    assert(!skin_temp_plausible_c_x100(500));
    assert(skin_temp_set_rate(30u) == BAND_OK);
    assert(skin_temp_get_rate() == 30u);
    assert(skin_temp_set_rate(0u) == BAND_EINVAL);
    assert(skin_temp_init() == BAND_ENODEV);
    {
        int16_t t = 0;
        assert(skin_temp_read_c_x100(&t) == BAND_ENODEV);
        assert(skin_temp_read_c_x100(NULL) == BAND_EINVAL);
    }
}

int main(void)
{
    test_max86141_decode();
    test_max86141_profiles_and_validation();
    test_max86141_fifo_assembly();
    test_lsm6dso();
    test_haptic();
    test_pmic_fuelgauge();
    test_button();
    test_led_skin_temp();
    printf("test_drivers: all tests passed\n");
    return 0;
}
