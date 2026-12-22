#include "svc_sleep.h"
#include <string.h>

#include "store_log.h"
static int enabled,have,store_on;
static sleep_state_t last;

static uint32_t sleep_epochs;

int svc_sleep_init(void){enabled=1;
have=0;
store_on=0;
sleep_epochs=0;

    memset(&last,0,sizeof last);
return BAND_OK;
}
int svc_sleep_enable(bool on){enabled=on;
return BAND_OK;
}
bool svc_sleep_enabled(void){return enabled!=0;
}
int svc_sleep_set_store(bool on){store_on=on;
return BAND_OK;
}
int svc_sleep_on_epoch(uint64_t t,uint32_t utc,uint16_t act,uint8_t hr,
                       uint16_t rmssd,wear_state_t wear){
    if(!enabled)return BAND_ENODEV;

    sleep_stage_t stage;

    if(wear!=WEAR_ON||act>200) stage=SLEEP_AWAKE;

    else if(act<10&&rmssd>40) stage=SLEEP_DEEP;

    else if(act<30&&hr>0&&rmssd>25) stage=SLEEP_REM;

    else if(act<60) stage=SLEEP_LIGHT;

    else stage=SLEEP_AWAKE;

    if(stage!=SLEEP_AWAKE)sleep_epochs++;

    sleep_state_t s;
s.t_us=t;
s.stage=stage;
s.conf=wear==WEAR_ON?70:30;

    last=s;
have=1;

    if(store_on){ uint8_t p[10];

        p[0]=(uint8_t)stage;
p[1]=s.conf;

        p[2]=(uint8_t)act;
p[3]=(uint8_t)(act>>8);
p[4]=hr;

        p[5]=(uint8_t)rmssd;
p[6]=(uint8_t)(rmssd>>8);

        p[7]=(uint8_t)wear;
p[8]=0;
p[9]=0;

        store_log_append(REC_SLEEP_EPOCH,1,p,sizeof p,utc,NULL);
}
    return evt_pub(CHAN_SLEEP,&s);
}
int svc_sleep_get(sleep_state_t*s){if(!s)return BAND_EINVAL;

    if(!have)return BAND_ENODEV;
*s=last;
return BAND_OK;
}
uint32_t svc_sleep_minutes(void){return sleep_epochs/2;
}
