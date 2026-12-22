#include "svc_stats.h"
#include <string.h>

#include "store_log.h"
static int enabled,subscribed,store_on,have_minute;

static uint32_t hr_sum;
static uint16_t hr_n;
static uint8_t hr_min,hr_max;

static uint32_t sqi_sum;
static uint16_t steps;
static act_class_t cls;

static uint16_t rmssd;
static uint8_t spo2,batt;
static uint32_t resp_sum;

static uint16_t resp_n;
static uint16_t wear_s;
static wear_state_t wear;

static uint64_t last_wear_us;
static minute_stats_t last_minute;

static daily_t today;

static void reset_minute(void){hr_sum=0;
hr_n=0;
hr_min=255;
hr_max=0;
sqi_sum=0;

    steps=0;
resp_sum=0;
resp_n=0;
wear_s=0;
}
static void cb_hr(band_chan_t c,const void*m,void*x){(void)c;
(void)x;

    svc_stats_on_hr(m);
}
static void cb_act(band_chan_t c,const void*m,void*x){(void)c;
(void)x;

    svc_stats_on_activity(m);
}
static void cb_hrv(band_chan_t c,const void*m,void*x){(void)c;
(void)x;

    svc_stats_on_hrv(m);
}
static void cb_spo2(band_chan_t c,const void*m,void*x){(void)c;
(void)x;

    svc_stats_on_spo2(m);
}
static void cb_resp(band_chan_t c,const void*m,void*x){(void)c;
(void)x;

    svc_stats_on_resp(m);
}
static void cb_wear(band_chan_t c,const void*m,void*x){(void)c;
(void)x;

    svc_stats_on_wear(m);
}
static void cb_pwr(band_chan_t c,const void*m,void*x){(void)c;
(void)x;

    svc_stats_on_power(m);
}
int svc_stats_init(void){enabled=1;
store_on=0;
have_minute=0;
cls=ACT_UNKNOWN;

    rmssd=0;
spo2=0xFF;
batt=0;
wear=WEAR_UNKNOWN;
last_wear_us=0;

    memset(&today,0,sizeof today);
today.resting_hr=0;
reset_minute();

    if(!subscribed){subscribed=1;

        evt_sub(CHAN_HR,cb_hr,NULL);
evt_sub(CHAN_ACTIVITY,cb_act,NULL);

        evt_sub(CHAN_HRV,cb_hrv,NULL);
evt_sub(CHAN_SPO2,cb_spo2,NULL);

        evt_sub(CHAN_RESP,cb_resp,NULL);
evt_sub(CHAN_WEAR,cb_wear,NULL);

        evt_sub(CHAN_POWER,cb_pwr,NULL);
}
    return BAND_OK;
}
int svc_stats_enable(bool on){enabled=on;
return BAND_OK;
}
bool svc_stats_enabled(void){return enabled!=0;
}
int svc_stats_set_store(bool on){store_on=on;
return BAND_OK;
}
int svc_stats_on_hr(const hr_result_t*r){
    if(!r)return BAND_EINVAL;
if(!enabled||!r->valid)return BAND_EAGAIN;

    uint8_t bpm=(uint8_t)(r->hr_x10/10);

    hr_sum+=bpm;
hr_n++;
sqi_sum+=r->sqi;

    if(bpm<hr_min)hr_min=bpm;
if(bpm>hr_max)hr_max=bpm;

    if(wear==WEAR_ON&&cls==ACT_STILL&&
       (!today.resting_hr||bpm<today.resting_hr))today.resting_hr=bpm;

    return BAND_OK;
}
int svc_stats_on_activity(const activity_t*a){
    if(!a)return BAND_EINVAL;
if(!enabled)return BAND_EAGAIN;

    steps=(uint16_t)(steps+a->steps_delta);
cls=a->cls;
return BAND_OK;
}
int svc_stats_on_hrv(const hrv_window_t*w){
    if(!w)return BAND_EINVAL;
rmssd=w->rmssd_ms;
return BAND_OK;
}
int svc_stats_on_spo2(const spo2_result_t*s){
    if(!s)return BAND_EINVAL;
spo2=s->spo2;
return BAND_OK;
}
int svc_stats_on_resp(const resp_result_t*r){
    if(!r)return BAND_EINVAL;
resp_sum+=r->resp_x10;
resp_n++;
return BAND_OK;
}
int svc_stats_on_wear(const wear_evt_t*e){
    if(!e)return BAND_EINVAL;

    if(wear==WEAR_ON&&last_wear_us&&e->t_us>last_wear_us){
        uint32_t s=(uint32_t)((e->t_us-last_wear_us)/1000000ull);

        wear_s=(uint16_t)(wear_s+(s>60?60:s));
}
    wear=e->state;
last_wear_us=e->t_us;
return BAND_OK;
}
int svc_stats_on_power(const power_evt_t*e){
    if(!e)return BAND_EINVAL;
batt=e->soc_pct;
return BAND_OK;
}
int svc_stats_flush(uint32_t utc_s,minute_stats_t*out){
    minute_stats_t m;
memset(&m,0,sizeof m);
m.utc_s=utc_s;

    m.hr_avg=hr_n?(uint8_t)(hr_sum/hr_n):0;

    m.hr_min=hr_n?hr_min:0;
m.hr_max=hr_n?hr_max:0;

    m.sqi=hr_n?(uint8_t)(sqi_sum/hr_n):0;

    m.steps=steps;
m.cls=cls;

    /* kcal: 0.04 kcal/step walking baseline + HR elevation term */
    uint32_t kcal_x10=(uint32_t)steps*4/10;

    if(m.hr_avg>100)kcal_x10+=(uint32_t)(m.hr_avg-100)/2;

    m.kcal_x10=(uint16_t)kcal_x10;

    m.wear_pct=wear==WEAR_ON?100:(uint8_t)(wear_s*100/60);

    if(m.wear_pct>100)m.wear_pct=100;

    m.rmssd_ms=rmssd;
m.spo2=spo2;

    m.resp_x10=resp_n?(uint16_t)(resp_sum/resp_n):0;

    m.batt=batt;

    today.steps+=steps;
today.kcal_x10+=kcal_x10;

    if(cls==ACT_WALK||cls==ACT_RUN||cls==ACT_CYCLE||cls==ACT_STAIRS)
        today.active_min++;

    last_minute=m;
have_minute=1;

    if(store_on)store_log_append_minute(&m,0,0,m.wear_pct,NULL);

    reset_minute();

    if(out)*out=m;

    return evt_pub(CHAN_MINUTE,&m);
}
int svc_stats_get_today(daily_t*d){if(!d)return BAND_EINVAL;
*d=today;

    return BAND_OK;
}
int svc_stats_get_resting_hr(uint8_t*b){if(!b)return BAND_EINVAL;

    if(!today.resting_hr)return BAND_ENODEV;
*b=today.resting_hr;
return BAND_OK;
}
int svc_stats_get_last_minute(minute_stats_t*m){if(!m)return BAND_EINVAL;

    if(!have_minute)return BAND_ENODEV;
*m=last_minute;
return BAND_OK;
}
