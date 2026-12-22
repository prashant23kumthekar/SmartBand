/* SmartBand meas_scheduler - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef MEAS_SCHEDULER_H
#define MEAS_SCHEDULER_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Measurement scheduler (26.3/37.2): profile selection + service matrix.
 * Priority: DFU > low-batt > spot SpO2 > off-wrist > sleep > active > idle. */
typedef struct { wear_state_t wear; act_class_t act; sleep_stage_t sleep;
                 uint8_t soc_pct; bool charging, dfu_req, spot_req,
                 workout; } meas_inputs_t;
typedef enum { BOOST_IMU_MOTION=0, BOOST_PPG_SPOT, BOOST_GYRO,
               BOOST_FALL_VERIFY } meas_boost_t;
int meas_scheduler_init(void);
band_profile_t meas_select_profile(const meas_inputs_t *in); /* pure logic */
int meas_set_profile(band_profile_t p); /* publishes chan_profile, svc matrix */
band_profile_t meas_get_profile(void);
int meas_update(const meas_inputs_t *in, uint64_t t_us); /* select+apply */
int meas_request_boost(meas_boost_t b, uint32_t duration_s);
int meas_cancel_boost(meas_boost_t b);
bool meas_boost_active(meas_boost_t b);
int meas_start_spot_spo2(uint16_t duration_s);
/* P1 windowing / P3 spot timers (pure decisions, host-testable) */
uint16_t meas_p1_window_s(uint8_t sqi, bool heavy_motion); /* 0=skip,30,60 */
bool meas_p3_spo2_spot_due(uint8_t soc_pct, uint32_t since_last_s);

#ifdef __cplusplus
}
#endif
#endif
