#define _POSIX_C_SOURCE 200809L
#include "band_clock.h"
#if defined(__ZEPHYR__)
#include <zephyr/kernel.h>
uint64_t band_clock_us(void){ return (uint64_t)k_uptime_get()*1000u; }
#else
#include <time.h>
static uint64_t host_start_us;
uint64_t band_clock_us(void){
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC,&ts);
    uint64_t now=(uint64_t)ts.tv_sec*1000000u+(uint64_t)ts.tv_nsec/1000u;
    if(!host_start_us) host_start_us=now;
    return now-host_start_us;
}
#endif
static uint32_t utc_base_s; static uint64_t utc_base_us;
void band_clock_set_utc(uint32_t utc_s,uint64_t at_us){ utc_base_s=utc_s; utc_base_us=at_us; }
uint32_t band_clock_utc_s(void){
    if(!utc_base_s) return 0;
    return utc_base_s+(uint32_t)((band_clock_us()-utc_base_us)/1000000u);
}
