#include "svc_fall.h"
#include <string.h>

static int enabled,prompting;
static uint64_t trigger_us,prompt_us;

int svc_fall_init(void){enabled=1;
prompting=0;
trigger_us=0;
prompt_us=0;

    return BAND_OK;
}
int svc_fall_enable(bool on){enabled=on;
if(!on)prompting=0;
return BAND_OK;
}
bool svc_fall_enabled(void){return enabled!=0;
}
int svc_fall_on_imu_evt(const imu_evt_t*e){
    if(!e)return BAND_EINVAL;
if(!enabled)return BAND_ENODEV;

    if(e->type==IMUEVT_FREEFALL||e->type==IMUEVT_FSM_FALL){
        trigger_us=e->t_us;
return BAND_OK;
}
    return BAND_EAGAIN;
}
int svc_fall_on_impact(uint64_t t,uint16_t peak_mg){
    if(!enabled)return BAND_ENODEV;

    if(!trigger_us||t-trigger_us>2000000ull)return BAND_EAGAIN;

    if(peak_mg<2500)return BAND_EAGAIN;
/* no hard impact: not a fall */
    prompting=1;
prompt_us=t;
trigger_us=0;

    ui_req_t u;
u.t_us=t;
u.type=UI_FALL_PROMPT;
u.led_pattern=0;

    return evt_pub(CHAN_UI,&u);
}
int svc_fall_cancel_prompt(void){prompting=0;
trigger_us=0;
return BAND_OK;
}
bool svc_fall_prompting(void){return prompting!=0;
}
int svc_fall_tick(uint64_t t){
    if(!prompting)return BAND_EAGAIN;

    if(t-prompt_us<30000000ull)return BAND_EAGAIN;
/* 30 s prompt */
    prompting=0;

    fall_evt_t f;
f.t_us=t;
f.confirmed=1;

    return evt_pub(CHAN_FALL,&f);
}
