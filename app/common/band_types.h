/* SmartBand shared types - plan ch.21.1 as amended by Rev B ch.33 and v0.6.
 * Units: accel mg int16, gyro 0.01dps int16, PPG raw 19-bit counts uint32
 * (full scale 524288), HR bpm x10 uint16, IBI ms uint16, temp degC x16 int16.
 */
#ifndef BAND_TYPES_H
#define BAND_TYPES_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

#define PPG_MAX_EXP 4
#define PPG_BATCH_FRAMES 72 /* v0.6: f[72] */
#define PPG_FULL_SCALE_19BIT 524288u

typedef enum { EXP_NONE=0, EXP_GREEN, EXP_RED, EXP_IR, EXP_AMBIENT, EXP_PILOT } exp_kind_t;

#define FLAG_GAP           (1u<<0)
#define FLAG_AGC_TRANSIENT (1u<<1)
#define FLAG_ALC_OVF       (1u<<2)
#define FLAG_LED_COMP      (1u<<3)
#define FLAG_PROX          (1u<<4)

typedef struct {
    uint64_t t_us;
    uint32_t pd1[PPG_MAX_EXP]; /* 19-bit counts, 0 when exposure absent */
    uint32_t pd2[PPG_MAX_EXP];
    uint8_t pf1, pf2;          /* bit k: exposure k replaced by picket-fence */
} ppg_frame_t;

typedef struct {
    uint64_t t_first_us;
    uint16_t n;
    uint16_t fs_est_x100;
    exp_kind_t exp[PPG_MAX_EXP];
    uint8_t n_exp, pd_mask;    /* bit0 PD1, bit1 PD2 */
    uint8_t flags;
    uint32_t ts_counter;       /* last 19-bit HW timestamp word, 0 if disabled */
    ppg_frame_t f[PPG_BATCH_FRAMES];
} ppg_batch_t;

typedef struct { uint64_t t_us; int16_t ax,ay,az; int16_t gx,gy,gz; } imu_sample_t;
typedef struct { uint64_t t_first_us; uint16_t n; uint16_t odr_hz; imu_sample_t s[64]; } imu_batch_t;

typedef enum { WEAR_UNKNOWN=0, WEAR_OFF, WEAR_ON } wear_state_t;
typedef enum { ACT_UNKNOWN=0, ACT_STILL, ACT_WALK, ACT_RUN, ACT_CYCLE, ACT_STAIRS } act_class_t;
typedef enum { SLEEP_AWAKE=0, SLEEP_LIGHT, SLEEP_DEEP, SLEEP_REM } sleep_stage_t;
typedef enum { PROF_P0_OFF_WRIST=0, PROF_P1_IDLE, PROF_P2_ACTIVE, PROF_P3_SLEEP,
               PROF_P4_SPOT_SPO2, PROF_LOW_BATT, PROF_DFU } band_profile_t;

typedef struct { uint64_t t_us; uint16_t hr_x10; uint8_t sqi; uint8_t valid; } hr_result_t;
typedef struct { uint64_t t_us; uint16_t ibi_ms; uint8_t conf; } beat_t;
typedef struct { uint64_t t_us; uint16_t rmssd_ms, sdnn_ms; uint8_t pnn50, mean_hr, valid_pct; } hrv_window_t;
typedef struct { uint64_t t_us; uint8_t spo2; uint8_t pr; uint8_t pi_x10; uint8_t quality; } spo2_result_t;
typedef struct { uint64_t t_us; uint16_t resp_x10; uint8_t conf; } resp_result_t;
typedef struct { uint64_t t_us; act_class_t cls; uint16_t cadence_spm; uint16_t steps_delta; } activity_t;
typedef struct {
    uint32_t utc_s; uint8_t hr_avg, hr_min, hr_max, sqi;
    uint16_t steps; act_class_t cls; uint16_t kcal_x10;
    uint8_t wear_pct; uint16_t rmssd_ms; uint8_t spo2; uint16_t resp_x10; uint8_t batt;
} minute_stats_t;

/* Event payloads (ch.21.2 / ch.33) */
typedef enum { IMUEVT_STEP=0, IMUEVT_TAP, IMUEVT_DTAP, IMUEVT_TILT, IMUEVT_WAKE,
               IMUEVT_INACT, IMUEVT_FREEFALL, IMUEVT_MLC_CLASS, IMUEVT_FSM_FALL } imu_evt_type_t;
typedef struct { uint64_t t_us; imu_evt_type_t type; uint8_t arg; } imu_evt_t;
typedef struct { uint64_t t_us; wear_state_t state; uint8_t conf; } wear_evt_t;
typedef struct { uint64_t t_us; uint8_t entered; uint16_t level; } prox_evt_t;
typedef struct { uint64_t t_us; sleep_stage_t stage; uint8_t conf; } sleep_state_t;
typedef enum { GEST_DOUBLE_TAP=0, GEST_WRIST_RAISE, GEST_BUTTON } gesture_type_t;
typedef struct { uint64_t t_us; gesture_type_t type; } gesture_evt_t;
typedef struct { uint64_t t_us; uint8_t confirmed; } fall_evt_t;
typedef struct { uint64_t t_us; uint8_t soc_pct; uint8_t charging; uint8_t low_batt; int16_t temp_c_x10; } power_evt_t;
typedef struct { uint64_t t_us; uint8_t connected; uint8_t bonded; } ble_state_t;
typedef enum { CMD_NONE=0, CMD_START_WORKOUT, CMD_STOP_WORKOUT, CMD_SPOT_SPO2,
               CMD_SET_ALARM, CMD_ENTER_DFU, CMD_FACTORY_RESET, CMD_SYNC_NOW } band_cmd_type_t;
typedef struct { uint64_t t_us; band_cmd_type_t type; uint32_t arg; } band_cmd_t;
typedef struct { uint64_t t_us; band_profile_t profile; } profile_req_t;
typedef enum { UI_NONE=0, UI_TICK, UI_NOTIFY, UI_ALARM, UI_SUCCESS, UI_WARNING, UI_FALL_PROMPT } ui_req_type_t;
typedef struct { uint64_t t_us; ui_req_type_t type; uint8_t led_pattern; } ui_req_t;
/* Rev B additions (ch.37) */
typedef struct { uint64_t t_us; uint16_t pwv_ms; uint8_t quality; } vascular_summary_t;
typedef struct { uint64_t t_us; uint8_t irregular; uint8_t conf; } rhythm_evt_t;
typedef struct { uint64_t t_us; uint16_t resp_x10; uint8_t quality; } breath_summary_t;
typedef struct { uint64_t t_us; uint8_t fit_ok; uint8_t quality; } fit_status_t;
typedef struct { uint32_t utc_s; uint16_t lux_avg; } light_hourly_t;

#ifdef __cplusplus
}
#endif
#endif
