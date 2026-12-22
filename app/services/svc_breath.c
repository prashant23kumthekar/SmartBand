#include "svc_breath.h"
#include <string.h>

static int enabled;
static uint8_t baseline;
static uint16_t samples,events;

static uint16_t dip_s;
static uint32_t resp_sum;
static uint16_t resp_n;

int svc_breath_init(void){enabled=1;
baseline=0;
samples=0;
events=0;
dip_s=0;

    resp_sum=0;
resp_n=0;
return BAND_OK;
}
int svc_breath_enable(bool on){enabled=on;
return BAND_OK;
}
bool svc_breath_enabled(void){return enabled!=0;
}
int svc_breath_on_spo2(const spo2_result_t*s,bool asleep){
    if(!s)return BAND_EINVAL;
if(!enabled)return BAND_ENODEV;

    if(!asleep||s->quality<30||s->spo2<50)return BAND_EAGAIN;

    samples++;

    if(!baseline||s->spo2>baseline)baseline=s->spo2;

    else if(samples%300==0&&baseline>90)baseline--;
/* slow baseline decay */
    if(s->spo2+3<=baseline)dip_s++;

    else { if(dip_s>=10&&dip_s<=90)events++;
dip_s=0;
}
    return BAND_OK;
}
int svc_breath_summary(uint64_t t,breath_summary_t*out){
    if(!out)return BAND_EINVAL;

    breath_summary_t b;
b.t_us=t;

    /* resp_x10 field carries events/hour x10 in this summary encoding */
    b.resp_x10=samples?(uint16_t)(events*36000u/samples):0;

    b.quality=baseline;

    *out=b;
(void)resp_sum;
(void)resp_n;

    return evt_pub(CHAN_BREATH,&b);
}
uint16_t svc_breath_events(void){return events;
}
