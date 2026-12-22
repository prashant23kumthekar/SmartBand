#include "svc_vascular.h"
#include <string.h>

static int enabled,have;
static vascular_summary_t last;

static uint16_t vals[128];
static uint8_t n_vals;

int svc_vascular_init(void){enabled=1;
have=0;
n_vals=0;

    memset(&last,0,sizeof last);
return BAND_OK;
}
int svc_vascular_enable(bool on){enabled=on;
return BAND_OK;
}
bool svc_vascular_enabled(void){return enabled!=0;
}
int svc_vascular_on_sample(uint64_t t,uint16_t pwv,uint8_t q){
    (void)t;
if(!enabled)return BAND_ENODEV;

    if(q<30||pwv<50||pwv>600)return BAND_EAGAIN;

    if(n_vals<128)vals[n_vals++]=pwv;

    return BAND_OK;
}
int svc_vascular_publish(uint64_t t){
    if(n_vals<10)return BAND_EAGAIN;

    for(int i=0;i<n_vals;i++)for(int j=i+1;j<n_vals;j++)
        if(vals[j]<vals[i]){uint16_t tmp=vals[i];
vals[i]=vals[j];
vals[j]=tmp;
}
    vascular_summary_t s;
s.t_us=t;
s.pwv_ms=vals[n_vals/2];

    s.quality=(uint8_t)(n_vals>100?100:n_vals);

    last=s;
have=1;
n_vals=0;
return evt_pub(CHAN_VASCULAR,&s);
}
int svc_vascular_get(vascular_summary_t*s){if(!s)return BAND_EINVAL;

    if(!have)return BAND_ENODEV;
*s=last;
return BAND_OK;
}
