#include "svc_spo2.h"
#include <string.h>

static int enabled,have;
static spo2_mode_t mode;
static spo2_state_t st;

static spo2_result_t last;
static uint8_t vals[64];
static uint8_t n_vals;

static uint16_t need;

int svc_spo2_init(void){enabled=1;
have=0;
mode=SPO2_SPOT;
st=SPO2_IDLE;

    n_vals=0;
need=10;
memset(&last,0,sizeof last);
return BAND_OK;
}
int svc_spo2_enable(bool on){enabled=on;
if(!on)st=SPO2_IDLE;
return BAND_OK;
}
bool svc_spo2_enabled(void){return enabled!=0;
}
int svc_spo2_set_mode(spo2_mode_t m){if(m>SPO2_CONTINUOUS)return BAND_EINVAL;

    mode=m;
return BAND_OK;
}
int svc_spo2_start_spot(uint16_t dur,uint64_t t){(void)t;

    if(!enabled)return BAND_ENODEV;

    need=dur>64?64:(dur<4?4:dur);
n_vals=0;
st=SPO2_SETTLE;
return BAND_OK;
}
int svc_spo2_cancel(void){st=SPO2_IDLE;
n_vals=0;
return BAND_OK;
}
spo2_state_t svc_spo2_state(void){return st;
}
int svc_spo2_on_sample(const spo2_result_t*s){
    if(!s)return BAND_EINVAL;
if(!enabled)return BAND_ENODEV;

    if(mode==SPO2_CONTINUOUS&&st==SPO2_IDLE){need=8;
n_vals=0;
st=SPO2_COLLECT;
}
    if(st==SPO2_SETTLE){st=SPO2_COLLECT;
return BAND_EAGAIN;
} /* drop settle */
    if(st!=SPO2_COLLECT) return BAND_EAGAIN;

    if(s->quality<30||s->spo2<50||s->spo2>100){
        if(mode==SPO2_SPOT){st=SPO2_FAIL;
} return BAND_EAGAIN;
}
    vals[n_vals++]=s->spo2;

    if(n_vals<need) return BAND_EAGAIN;

    /* median */
    for(int i=0;i<n_vals;i++)for(int j=i+1;j<n_vals;j++)
        if(vals[j]<vals[i]){uint8_t tmp=vals[i];
vals[i]=vals[j];
vals[j]=tmp;
}
    spo2_result_t o=*s;
o.spo2=vals[n_vals/2];

    last=o;
have=1;
st=(mode==SPO2_SPOT)?SPO2_DONE:SPO2_IDLE;
n_vals=0;

    evt_pub(CHAN_SPO2,&o);

    ui_req_t u;
u.t_us=o.t_us;
u.type=UI_SUCCESS;
u.led_pattern=0;

    if(mode==SPO2_SPOT)evt_pub(CHAN_UI,&u);

    return BAND_OK;
}
int svc_spo2_get_last(spo2_result_t*r){if(!r)return BAND_EINVAL;

    if(!have)return BAND_ENODEV;
*r=last;
return BAND_OK;
}
