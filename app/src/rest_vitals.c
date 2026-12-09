#include "rest_vitals.h"

#include <math.h>
#include <stdbool.h>
#include <string.h>

int rest_median_copy(const int *values, int count)
{
	int copy[96];
	int n = count;

	if (n <= 0) {
		return 0;
	}
	if (n > (int)(sizeof(copy) / sizeof(copy[0]))) {
		n = (int)(sizeof(copy) / sizeof(copy[0]));
	}
	memcpy(copy, values, (size_t)n * sizeof(int));
	for (int i = 1; i < n; i++) {
		int v = copy[i];
		int j = i;

		while (j > 0 && copy[j - 1] > v) {
			copy[j] = copy[j - 1];
			j--;
		}
		copy[j] = v;
	}
	return copy[n / 2];
}

uint16_t rest_rmssd_deci(const int *ibi_ms, int count)
{
	double sum = 0;
	int n;

	if (count < 6) {
		return 0;
	}
	n = count - 1;
	for (int i = 1; i < count; i++) {
		double d = (double)(ibi_ms[i] - ibi_ms[i - 1]);

		sum += d * d;
	}
	sum = sqrt(sum / (double)n) * 10.0 + 0.5;
	if (sum < 1.0) {
		return 0;
	}
	if (sum > 65535.0) {
		return 65535;
	}
	return (uint16_t)sum;
}

uint16_t rest_rr_deci(const int32_t *series, int count, int hz_num, int hz_den)
{
	int intervals[16];
	int n_intervals = 0;
	int32_t dc = 0;
	int32_t prev = 0;
	int32_t env = 0;
	bool rising = false;
	bool dc_ready = false;
	int last_peak = 0;
	int min_lag;
	int max_lag;

	if (count < 16 || hz_num <= 0 || hz_den <= 0) {
		return 0;
	}

	min_lag = (2 * hz_num) / hz_den;
	max_lag = (8 * hz_num) / hz_den;
	if (min_lag < 4) {
		min_lag = 4;
	}
	if (max_lag < min_lag + 2) {
		max_lag = min_lag + 8;
	}

	for (int i = 0; i < count; i++) {
		int32_t sample = series[i];
		int32_t ac;

		if (!dc_ready) {
			dc = sample;
			dc_ready = true;
			prev = 0;
			continue;
		}
		dc += (sample - dc) / 8;
		ac = sample - dc;
		if (ac > env) {
			env = ac;
		} else {
			env -= env / 16;
		}
		if (ac > prev && ac > (env / 3) && ac > 4) {
			rising = true;
		} else if (rising && ac < prev) {
			int dt = i - last_peak;

			rising = false;
			if (last_peak != 0 && dt >= min_lag && dt <= max_lag &&
			    n_intervals < (int)(sizeof(intervals) / sizeof(intervals[0]))) {
				intervals[n_intervals++] = dt;
			}
			last_peak = i;
		}
		prev = ac;
	}

	if (n_intervals < 3) {
		return 0;
	}

	{
		int median = rest_median_copy(intervals, n_intervals);
		int bpm_deci;

		if (median <= 0) {
			return 0;
		}
		bpm_deci = (60 * 10 * hz_num) / (median * hz_den);
		if (bpm_deci < 75 || bpm_deci > 300) {
			return 0;
		}
		return (uint16_t)bpm_deci;
	}
}

int16_t lsm6dso_temp_centi(int16_t raw)
{
	return (int16_t)(2500 + ((int32_t)raw * 100) / 256);
}
