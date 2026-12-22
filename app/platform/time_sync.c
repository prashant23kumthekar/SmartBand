#include "time_sync.h"
static uint32_t base_utc;
static uint64_t base_mono;
static int16_t tz;

static int32_t drift_ppm;
static int valid;

int time_sync_init(void){ base_utc=0;
base_mono=0;
tz=0;
drift_ppm=0;
valid=0;

    return BAND_OK;
}
int time_set_utc(uint32_t utc_s,int16_t tz_min,uint64_t mono_us){
    if(!utc_s||tz_min<-720||tz_min>840) return BAND_EINVAL;

    if(valid&&mono_us>base_mono){
        uint64_t elapsed_us=mono_us-base_mono;

        int64_t expected=(int64_t)base_utc+(int64_t)(elapsed_us/1000000u);

        int64_t err_s=(int64_t)utc_s-expected;
/* +: RTC ran slow */
        if(elapsed_us>=60000000ull){ /* >=60 s baseline for a sane estimate */
            int64_t ppm=err_s*1000000ll*1000000ll/(int64_t)elapsed_us;

            if(ppm>500)ppm=500;
            if(ppm<-500)ppm=-500;

            drift_ppm=(int32_t)ppm;
} }
    base_utc=utc_s;
base_mono=mono_us;
tz=tz_min;
valid=1;

    band_clock_set_utc(utc_s,mono_us);

    return BAND_OK;
}
uint32_t time_utc_now_at(uint64_t mono_us){
    if(!valid) return 0;

    if(mono_us<=base_mono) return base_utc;

    uint64_t elapsed=mono_us-base_mono;

    int64_t corr_us=(int64_t)elapsed*drift_ppm/1000000ll;

    int64_t now_us=(int64_t)elapsed+corr_us;

    if(now_us<0) now_us=0;

    return base_utc+(uint32_t)(now_us/1000000ll);
}
uint32_t time_utc_now(void){ return time_utc_now_at(band_clock_us());
}
int16_t time_tz_min(void){return tz;
}
bool time_is_valid(void){return valid!=0;
}
int32_t time_drift_ppm(void){return drift_ppm;
}
int time_local_hms_at(uint64_t mono_us,uint8_t*h,uint8_t*m,uint8_t*s){
    if(!valid||!h||!m||!s) return BAND_EINVAL;

    int64_t local=(int64_t)time_utc_now_at(mono_us)+(int64_t)tz*60;

    int64_t day=local%86400;
if(day<0)day+=86400;

    *h=(uint8_t)(day/3600);
*m=(uint8_t)((day%3600)/60);
*s=(uint8_t)(day%60);

    return BAND_OK;
}
