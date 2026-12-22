#include "meas_scheduler.h"
#include <string.h>

#include "svc_wear.h"
#include "svc_hr.h"
#include "svc_hrv.h"
#include "svc_spo2.h"
#include "svc_resp.h"
#include "svc_activity.h"
#include "svc_sleep.h"
#include "svc_gesture.h"
#include "svc_fall.h"
#include "svc_stats.h"
#include "svc_vascular.h"
#include "svc_rhythm.h"
#include "svc_breath.h"
#include "svc_fit.h"
#include "svc_light.h"
static band_profile_t profile;
static uint32_t boost_s[4];

int meas_scheduler_init(void){profile=PROF_P0_OFF_WRIST;

    memset(boost_s,0,sizeof boost_s);
return BAND_OK;
}
band_profile_t meas_select_profile(const meas_inputs_t*in){
    if(!in)return PROF_P1_IDLE;

    if(in->dfu_req)return PROF_DFU;

    if(in->soc_pct<=5&&!in->charging)return PROF_LOW_BATT;

    if(in->wear!=WEAR_ON)return PROF_P0_OFF_WRIST;

    if(in->spot_req&&in->soc_pct>20)return PROF_P4_SPOT_SPO2;

    if(in->sleep!=SLEEP_AWAKE)return PROF_P3_SLEEP;

    if(in->workout||in->act==ACT_WALK||in->act==ACT_RUN||
       in->act==ACT_CYCLE||in->act==ACT_STAIRS)return PROF_P2_ACTIVE;

    return PROF_P1_IDLE;
}
static void apply_matrix(band_profile_t p){
    int worn=p!=PROF_P0_OFF_WRIST&&p!=PROF_LOW_BATT&&p!=PROF_DFU;

    svc_wear_enable(p!=PROF_DFU);

    svc_hr_enable(worn&&p!=PROF_P4_SPOT_SPO2);

    svc_hrv_enable(p==PROF_P3_SLEEP||p==PROF_P1_IDLE);

    svc_spo2_enable(p==PROF_P4_SPOT_SPO2||p==PROF_P3_SLEEP);

    svc_resp_enable(p==PROF_P3_SLEEP||p==PROF_P1_IDLE);

    svc_activity_enable(p!=PROF_DFU);

    svc_sleep_enable(p==PROF_P3_SLEEP||p==PROF_P1_IDLE);

    svc_gesture_enable(worn);

    svc_fall_enable(worn&&p!=PROF_P2_ACTIVE);

    svc_stats_enable(p!=PROF_DFU);

    svc_vascular_enable(p==PROF_P3_SLEEP||p==PROF_P1_IDLE);

    svc_rhythm_enable(p==PROF_P3_SLEEP||p==PROF_P1_IDLE);

    svc_breath_enable(p==PROF_P3_SLEEP);

    svc_fit_enable(worn);

    svc_light_enable(worn);
}
int meas_set_profile(band_profile_t p){
    if(p>PROF_DFU)return BAND_EINVAL;

    profile=p;
apply_matrix(p);

    profile_req_t r;
r.t_us=0;
r.profile=p;

    return evt_pub(CHAN_PROFILE,&r);
}
band_profile_t meas_get_profile(void){return profile;
}
int meas_update(const meas_inputs_t*in,uint64_t t){
    if(!in)return BAND_EINVAL;

    band_profile_t p=meas_select_profile(in);

    if(p==profile)return BAND_OK;

    int r=meas_set_profile(p);

    profile_req_t req;
req.t_us=t;
req.profile=p;
(void)req;

    return r;
}
int meas_request_boost(meas_boost_t b,uint32_t dur){
    if(b>BOOST_FALL_VERIFY||!dur)return BAND_EINVAL;

    if(profile==PROF_DFU||profile==PROF_LOW_BATT)return BAND_EPERM;

    boost_s[b]=dur;
return BAND_OK;
}
int meas_cancel_boost(meas_boost_t b){
    if(b>BOOST_FALL_VERIFY)return BAND_EINVAL;
boost_s[b]=0;
return BAND_OK;
}
bool meas_boost_active(meas_boost_t b){
    return b<=BOOST_FALL_VERIFY&&boost_s[b]>0;
}
int meas_start_spot_spo2(uint16_t dur){
    if(profile==PROF_DFU||profile==PROF_LOW_BATT)return BAND_EPERM;

    return meas_set_profile(PROF_P4_SPOT_SPO2)==BAND_OK&&dur?
           BAND_OK:BAND_EINVAL;
}
uint16_t meas_p1_window_s(uint8_t sqi,bool heavy){
    if(heavy)return 0;
return sqi<50?60:30;
}
bool meas_p3_spo2_spot_due(uint8_t soc,uint32_t since){
    return soc>30&&since>=300;
}
