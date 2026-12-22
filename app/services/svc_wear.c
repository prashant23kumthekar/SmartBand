#include "svc_wear.h"
#include <string.h>

static int enabled, subscribed, prox_armed=1;

static wear_state_t state;
static wear_thr_t thr;

static uint8_t on_cnt, off_cnt;
static uint8_t prox_thresh, pilot_pa;

static void on_prox(band_chan_t ch,const void*m,void*ctx){(void)ch;
(void)ctx;

    const prox_evt_t*e=m;

    svc_wear_on_probe(e->t_us,e->entered!=0,e->level,thr.pi_min_x100);
}
int svc_wear_init(void){ state=WEAR_UNKNOWN;
on_cnt=off_cnt=0;
enabled=1;

    thr.dc_min=1000;
thr.dc_max=500000;
thr.pi_min_x100=5;
/* PI>=0.05% */
    prox_thresh=8;
pilot_pa=0x10;
prox_armed=1;

    if(!subscribed){evt_sub(CHAN_PROX,on_prox,NULL);
subscribed=1;
}
    return BAND_OK;
}
int svc_wear_enable(bool on){enabled=on;
return BAND_OK;
}
bool svc_wear_enabled(void){return enabled!=0;
}
wear_state_t svc_wear_get(void){return state;
}
int svc_wear_set_thresholds(const wear_thr_t*t){
    if(!t||t->dc_min>=t->dc_max)return BAND_EINVAL;
thr=*t;
return BAND_OK;
}
int svc_wear_set_prox(uint8_t t,uint8_t p){prox_thresh=t;
pilot_pa=p;

    (void)prox_thresh;
(void)pilot_pa;
return BAND_OK;
}
int svc_wear_rearm_prox(void){prox_armed=1;
return BAND_OK;
}
bool svc_wear_prox_armed(void){return prox_armed!=0;
}
static int declare(uint64_t t,wear_state_t s){
    if(state==s)return BAND_OK;
state=s;
prox_armed=(s!=WEAR_ON);

    wear_evt_t e;
e.t_us=t;
e.state=s;
e.conf=90;

    return evt_pub(CHAN_WEAR,&e);
}
int svc_wear_on_probe(uint64_t t,bool prox,uint32_t dc,uint16_t pi){
    if(!enabled)return BAND_ENODEV;

    int good=prox&&dc>=thr.dc_min&&dc<=thr.dc_max&&pi>=thr.pi_min_x100;

    if(state!=WEAR_ON){
        if(good){ if(++on_cnt>=3){on_cnt=0;
return declare(t,WEAR_ON);
} }
        else on_cnt=0;

    } else {
        if(!good){ if(++off_cnt>=5){off_cnt=0;
return declare(t,WEAR_OFF);
} }
        else off_cnt=0;

    }
    return BAND_OK;
}
