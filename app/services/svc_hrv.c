#include "svc_hrv.h"
#include <string.h>

static int enabled,have;
static hrv_window_t last;

static uint16_t ibi[512];
static uint16_t n_ibi, n_total;

int svc_hrv_init(void){enabled=1;
have=0;
n_ibi=0;
n_total=0;

    memset(&last,0,sizeof last);
return BAND_OK;
}
int svc_hrv_enable(bool on){enabled=on;
if(!on)svc_hrv_reset_window();

    return BAND_OK;
}
bool svc_hrv_enabled(void){return enabled!=0;
}
void svc_hrv_reset_window(void){n_ibi=0;
n_total=0;
}
int svc_hrv_on_beat(const beat_t*b){
    if(!b)return BAND_EINVAL;
if(!enabled)return BAND_ENODEV;

    evt_pub(CHAN_BEAT,b);

    n_total++;

    if(b->conf>=50&&b->ibi_ms>=300&&b->ibi_ms<=2000&&n_ibi<512)
        ibi[n_ibi++]=b->ibi_ms;

    return BAND_OK;
}
static uint32_t isqrt32(uint32_t v){uint32_t r=0,b=1u<<30;

    while(b>v)b>>=2;
while(b){ if(v>=r+b){v-=r+b;
r=(r>>1)+b;
}
        else r>>=1;
b>>=2;
} return r;
}
int svc_hrv_compute(uint64_t t,hrv_window_t*out){
    if(n_ibi<10||!n_total) return BAND_EAGAIN;

    uint64_t sum=0;
for(int i=0;i<n_ibi;i++)sum+=ibi[i];

    uint32_t mean=(uint32_t)(sum/n_ibi);

    uint64_t var=0,diff2=0;
uint16_t nn50=0;

    for(int i=0;i<n_ibi;i++){int32_t d=(int32_t)ibi[i]-(int32_t)mean;

        var+=(uint64_t)(d*d);

        if(i){int32_t dd=(int32_t)ibi[i]-(int32_t)ibi[i-1];

            diff2+=(uint64_t)(dd*dd);
if(dd>50||dd<-50)nn50++;
}}
    hrv_window_t w;
memset(&w,0,sizeof w);
w.t_us=t;

    w.rmssd_ms=(uint16_t)isqrt32((uint32_t)(diff2/(n_ibi-1)));

    w.sdnn_ms=(uint16_t)isqrt32((uint32_t)(var/n_ibi));

    w.pnn50=(uint8_t)(nn50*100/(n_ibi-1));

    w.mean_hr=mean?(uint8_t)(60000/mean):0;

    w.valid_pct=(uint8_t)(n_ibi*100/n_total);

    if(out)*out=w;

    svc_hrv_reset_window();

    if(w.valid_pct<BAND_HRV_MIN_VALID_PCT) return BAND_EAGAIN;

    last=w;
have=1;
return evt_pub(CHAN_HRV,&w);
}
int svc_hrv_get_last(hrv_window_t*w){if(!w)return BAND_EINVAL;

    if(!have)return BAND_ENODEV;
*w=last;
return BAND_OK;
}
