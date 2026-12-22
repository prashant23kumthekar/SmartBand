#include "svc_alarm.h"
#include <string.h>

static int enabled,firing;
static alarm_t alarms[8];
static uint8_t n_alarms;

static int64_t snooze_until_min;
static int last_fired_min;

int svc_alarm_init(void){enabled=1;
firing=0;
n_alarms=0;
snooze_until_min=-1;

    last_fired_min=-1;
memset(alarms,0,sizeof alarms);
return BAND_OK;
}
int svc_alarm_enable(bool on){enabled=on;
return BAND_OK;
}
bool svc_alarm_enabled(void){return enabled!=0;
}
int svc_alarm_set(const alarm_t*a,uint8_t n){
    if(!a||n>8)return BAND_EINVAL;

    for(int i=0;i<n;i++)if(a[i].hour>23||a[i].min>59)return BAND_EINVAL;

    memcpy(alarms,a,(size_t)n*sizeof(alarm_t));
n_alarms=n;
return BAND_OK;
}
int svc_alarm_snooze(uint8_t minutes,uint64_t t){
    firing=0;
snooze_until_min=(int64_t)(t/60000000ull)+minutes;
return BAND_OK;
}
int svc_alarm_dismiss(void){firing=0;
snooze_until_min=-1;
return BAND_OK;
}
bool svc_alarm_firing(void){return firing!=0;
}
static int fire(uint64_t t){firing=1;

    ui_req_t u;
u.t_us=t;
u.type=UI_ALARM;
u.led_pattern=0;

    return evt_pub(CHAN_UI,&u);
}
int svc_alarm_tick(uint64_t t,uint8_t wd,uint8_t h,uint8_t mi,
                   sleep_stage_t stage){
    if(!enabled)return BAND_ENODEV;

    if(h>23||mi>59||wd>6)return BAND_EINVAL;

    int now_min=h*60+mi;

    int64_t abs_min=(int64_t)(t/60000000ull);

    if(snooze_until_min>=0&&abs_min>=snooze_until_min){
        snooze_until_min=-1;
return fire(t);
}
    if(now_min==last_fired_min)return BAND_EAGAIN;

    for(int i=0;i<n_alarms;i++){const alarm_t*a=&alarms[i];

        if(!a->enabled)continue;

        if(a->days_mask&&!(a->days_mask&(1u<<wd)))continue;

        int target=a->hour*60+a->min;

        int in_window=now_min>=target-a->smart_window_min&&now_min<=target;

        if(now_min==target||(in_window&&a->smart_window_min&&
           (stage==SLEEP_LIGHT||stage==SLEEP_AWAKE))){
            last_fired_min=now_min;
return fire(t);
}}
    return BAND_EAGAIN;
}
