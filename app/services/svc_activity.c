#include "svc_activity.h"
#include <string.h>

static int enabled,have;
static activity_t last;

static uint16_t prev_steps;
static int have_prev;

static uint32_t total_steps, sedentary_s, active_s;

static act_class_t hist[10];
static uint8_t hist_n, hist_i;

int svc_activity_init(void){enabled=1;
have=0;
have_prev=0;
total_steps=0;

    sedentary_s=0;
active_s=0;
hist_n=0;
hist_i=0;

    memset(&last,0,sizeof last);
return BAND_OK;
}
int svc_activity_enable(bool on){enabled=on;
return BAND_OK;
}
bool svc_activity_enabled(void){return enabled!=0;
}
int svc_activity_on_steps(uint64_t t,uint16_t cum,act_class_t mlc){
    if(!enabled)return BAND_ENODEV;

    uint16_t delta=have_prev?(uint16_t)(cum-prev_steps):0;
/* wrap-safe */
    prev_steps=cum;
have_prev=1;
total_steps+=delta;

    hist[hist_i]=mlc;
hist_i=(uint8_t)((hist_i+1)%10);

    if(hist_n<10)hist_n++;

    uint8_t votes[6]={0};

    for(int i=0;i<hist_n;i++)if(hist[i]<6)votes[hist[i]]++;

    act_class_t cls=mlc;
uint8_t best=0;

    for(int i=0;i<6;i++)if(votes[i]>best){best=votes[i];
cls=(act_class_t)i;
}
    if(cls==ACT_STILL||cls==ACT_UNKNOWN)sedentary_s++;
else sedentary_s=0;

    if(cls==ACT_WALK||cls==ACT_RUN||cls==ACT_CYCLE||cls==ACT_STAIRS)active_s++;

    else active_s=0;

    activity_t a;
a.t_us=t;
a.cls=cls;

    a.cadence_spm=(uint16_t)(delta*60);
a.steps_delta=delta;

    last=a;
have=1;
return evt_pub(CHAN_ACTIVITY,&a);
}
int svc_activity_get(activity_t*a){if(!a)return BAND_EINVAL;

    if(!have)return BAND_ENODEV;
*a=last;
return BAND_OK;
}
uint32_t svc_activity_sedentary_s(void){return sedentary_s;
}
uint32_t svc_activity_total_steps(void){return total_steps;
}
int svc_activity_workout_hint(workout_hint_t*h){
    if(!h)return BAND_EINVAL;

    if(active_s<600)return BAND_EAGAIN;
/* 10 min sustained (25.6) */
    h->cls=last.cls;
h->duration_s=(uint16_t)active_s;
return BAND_OK;
}
