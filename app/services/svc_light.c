#include "svc_light.h"
#include <string.h>

static int enabled,have;
static light_hourly_t last;

static uint64_t sum;
static uint32_t n;
static uint16_t peak;

int svc_light_init(void){enabled=1;
have=0;
sum=0;
n=0;
peak=0;

    memset(&last,0,sizeof last);
return BAND_OK;
}
int svc_light_enable(bool on){enabled=on;
return BAND_OK;
}
bool svc_light_enabled(void){return enabled!=0;
}
int svc_light_on_ambient(uint32_t counts,uint8_t range){
    if(!enabled)return BAND_ENODEV;

    if(range>3)return BAND_EINVAL;

    /* normalise to range-0 scale: index 0..~1000 relative units */
    uint32_t idx=(counts>>(range*2))*1000u/PPG_FULL_SCALE_19BIT;

    if(idx>1000)idx=1000;

    sum+=idx;
n++;
if(idx>peak)peak=(uint16_t)idx;

    return BAND_OK;
}
int svc_light_hourly(uint32_t utc,light_hourly_t*out){
    if(!n)return BAND_EAGAIN;

    light_hourly_t l;
l.utc_s=utc;
l.lux_avg=(uint16_t)(sum/n);

    last=l;
have=1;
sum=0;
n=0;
peak=0;

    if(out)*out=l;

    return evt_pub(CHAN_LIGHT,&l);
}
int svc_light_get(light_hourly_t*l){if(!l)return BAND_EINVAL;

    if(!have)return BAND_ENODEV;
*l=last;
return BAND_OK;
}
