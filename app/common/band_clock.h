#ifndef BAND_CLOCK_H
#define BAND_CLOCK_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
uint64_t band_clock_us(void);          /* monotonic us since boot */
uint32_t band_clock_utc_s(void);       /* wall clock, 0 until time_sync */
void band_clock_set_utc(uint32_t utc_s, uint64_t at_us);
#ifdef __cplusplus
}
#endif
#endif
