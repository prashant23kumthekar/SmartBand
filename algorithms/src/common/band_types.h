/* Shared types, Rev B v0.6 plan §3.4 (normative).
 * Pure C99, no Zephyr headers: identical on device and host tests.
 * PPG counts are 19-bit throughout (full scale 524288). */
#ifndef BAND_TYPES_H
#define BAND_TYPES_H
#include <stdint.h>

#define PPG_FULL_SCALE   524288u /* 19-bit */
#define PPG_MAX_EXP      4       /* green, red, IR, direct ambient */
#define PPG_BATCH_FRAMES 72      /* f[72]: full 128-word drain + carry + margin */

#define FLAG_GAP           0x01u
#define FLAG_AGC_TRANSIENT 0x02u
#define FLAG_ALC_OVF       0x04u
#define FLAG_LED_COMP      0x08u
#define FLAG_PROX          0x10u
#define FLAG_PF            0x20u /* picket-fence replaced exposure */

typedef enum { EXP_NONE, EXP_GREEN, EXP_RED, EXP_IR, EXP_AMBIENT, EXP_PILOT } exp_kind_t;

typedef struct {
    uint64_t t_us;              /* first exposure of this frame */
    uint32_t pd1[PPG_MAX_EXP];  /* 19-bit counts, 0 when absent */
    uint32_t pd2[PPG_MAX_EXP];
    uint8_t  pf1, pf2;          /* bit k: exposure k replaced by picket fence */
} ppg_frame_t;

typedef struct {
    uint64_t   t_first_us;
    uint16_t   n;               /* frames in f[] */
    uint16_t   fs_est_x100;     /* measured true sample rate, not nominal */
    exp_kind_t exp[PPG_MAX_EXP];
    uint8_t    n_exp, pd_mask;  /* bit0 PD1, bit1 PD2 */
    uint8_t    flags;           /* FLAG_* */
    uint32_t   ts_counter;      /* last 19-bit timestamp word (0 if none) */
    ppg_frame_t f[PPG_BATCH_FRAMES];
} ppg_batch_t;

typedef struct { uint64_t t_us; uint16_t hr_x10; uint8_t sqi; uint8_t valid; } hr_result_t;
typedef struct { uint64_t t_us; uint16_t ibi_ms; uint8_t conf; } beat_t;
typedef struct { uint64_t t_us; uint16_t rmssd_ms, sdnn_ms; uint8_t pnn50, mean_hr, valid_pct; } hrv_window_t;
typedef struct { uint64_t t_us; uint16_t resp_x10; uint8_t conf; } resp_result_t;

/* rmssd_ms/resp_x10 are uint16, 0xFFFF = invalid (§7.2). Never wrap. */
typedef struct {
    uint32_t utc_s; uint8_t hr_avg, hr_min, hr_max, sqi; uint16_t steps;
    uint16_t kcal_x10; uint16_t rmssd_ms; uint16_t resp_x10;
    uint8_t wear_pct, spo2, batt;
} minute_stats_t;

#endif
