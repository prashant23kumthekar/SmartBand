#include "svc_gesture.h"
#include <string.h>

static int enabled,sleeping;
static gesture_policy_t policy;

static uint64_t last_us[3];

int svc_gesture_init(void){enabled=1;
sleeping=0;

    policy.allow_in_sleep=false;
policy.allow_in_workout=true;

    memset(last_us,0,sizeof last_us);
return BAND_OK;
}
int svc_gesture_enable(bool on){enabled=on;
return BAND_OK;
}
bool svc_gesture_enabled(void){return enabled!=0;
}
int svc_gesture_set_policy(const gesture_policy_t*p){
    if(!p)return BAND_EINVAL;
policy=*p;
return BAND_OK;
}
int svc_gesture_set_sleeping(bool s){sleeping=s;
return BAND_OK;
}
int svc_gesture_on_imu_evt(const imu_evt_t*e){
    if(!e)return BAND_EINVAL;
if(!enabled)return BAND_ENODEV;

    gesture_type_t g;

    if(e->type==IMUEVT_DTAP)g=GEST_DOUBLE_TAP;

    else if(e->type==IMUEVT_TILT)g=GEST_WRIST_RAISE;

    else return BAND_EAGAIN;

    if(sleeping&&!policy.allow_in_sleep)return BAND_EPERM;

    if(last_us[g]&&e->t_us-last_us[g]<500000ull)return BAND_EAGAIN;

    last_us[g]=e->t_us;

    gesture_evt_t o;
o.t_us=e->t_us;
o.type=g;

    evt_pub(CHAN_GESTURE,&o);

    ui_req_t u;
u.t_us=e->t_us;
u.type=UI_TICK;
u.led_pattern=0;

    return evt_pub(CHAN_UI,&u);
}
