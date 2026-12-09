/*
 * Rest-vital math used by the PPG burst (RMSSD, envelope breathing rate).
 */

#ifndef REST_VITALS_H_
#define REST_VITALS_H_

#include <stdint.h>

int rest_median_copy(const int *values, int count);
uint16_t rest_rmssd_deci(const int *ibi_ms, int count);
uint16_t rest_rr_deci(const int32_t *series, int count, int hz_num, int hz_den);
int16_t lsm6dso_temp_centi(int16_t raw);

#endif
