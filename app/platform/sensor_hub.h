/* SmartBand sensor_hub - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SENSOR_HUB_H
#define SENSOR_HUB_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Only module touching both sensors (plan 23.1, Rev B 35). Host build keeps
 * the profile->AFE/IMU mapping, sample-rate estimator and batch assembly;
 * target t_acq feeds frames from max86141_service_irq()/IMU drain. */
typedef enum { IMU_MODE_OFF=0, IMU_MODE_LP26, IMU_MODE_MOTION104,
               IMU_MODE_WORKOUT_6AX104 } imu_mode_t;
typedef enum { AFE_PROF_NONE=0, AFE_PROX_WEAR, AFE_HR_GREEN_50,
               AFE_HR_GREEN_100, AFE_SLEEP_MULTI_50, AFE_SPO2_100 } afe_profile_t;
typedef struct { afe_profile_t afe; imu_mode_t imu; uint16_t sps;
                 uint8_t n_exp; exp_kind_t exp[PPG_MAX_EXP];
                 uint8_t pd_mask; bool ppg_on; } sensor_profile_cfg_t;
typedef struct { uint32_t ppg_batches, imu_batches, ppg_gaps, agc_changes,
                 reinit; uint16_t fs_est_x100; } sensor_hub_stats_t;
int sensor_hub_init(void);
int sensor_hub_apply_profile(band_profile_t p);
band_profile_t sensor_hub_profile(void);
const sensor_profile_cfg_t *sensor_hub_profile_cfg(band_profile_t p);
int sensor_hub_set_led_cap_ma(uint8_t green, uint8_t red, uint8_t ir);
int sensor_hub_led_cap_ma(uint8_t caps[3]);
int sensor_hub_set_imu_mode(imu_mode_t m);
imu_mode_t sensor_hub_imu_mode(void);
/* EWMA fs estimate from IRQ timestamps; BAND_EIO if >4% from nominal (Rev B). */
int sensor_hub_fs_update(uint64_t t_int_us, uint16_t n_frames, uint16_t nominal_hz);
uint16_t sensor_hub_fs_est_x100(void);
int sensor_hub_push_frame(const ppg_frame_t *f, uint8_t flags); /* auto-flush */
int sensor_hub_flush_ppg(void);          /* publishes chan_ppg if non-empty */
int sensor_hub_push_imu(const imu_sample_t *s);
int sensor_hub_flush_imu(void);          /* publishes chan_imu if non-empty */
int sensor_hub_publish_imu_evt(const imu_evt_t *e);
int sensor_hub_publish_prox(const prox_evt_t *e);
int sensor_hub_note_gap(uint32_t frames); /* FLAG_GAP on next batch */
int sensor_hub_get_stats(sensor_hub_stats_t *s);
int sensor_hub_get_steps(uint16_t *cumulative);
int sensor_hub_set_steps(uint16_t cumulative); /* driver poll on target */
int sensor_hub_reset_steps(void);
int sensor_hub_set_temp(int16_t c_x16);
int sensor_hub_get_temp(int16_t *c_x16);

#ifdef __cplusplus
}
#endif
#endif
