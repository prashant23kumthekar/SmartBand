/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Shared metrics for the phase-3 sensor slice.
 */

#ifndef BAND_H_
#define BAND_H_

#include <stdbool.h>
#include <stdint.h>

#include <zephyr/kernel.h>

struct band_metrics {
	struct k_mutex lock;
	uint32_t steps;
	bool moving;
	int hr_bpm;
	bool hr_present;
	bool hr_motion;
	int battery_pct;
	bool ppg_active;
	uint16_t hrv_rmssd_deci;
	uint16_t rr_deci;
	uint8_t rhr_bpm;
	int16_t skin_temp_centi;
	bool skin_temp_present;
};

extern struct band_metrics band;

void band_init(void);
void imu_start(void);
void ppg_start(void);
void ui_start(void);

#endif
