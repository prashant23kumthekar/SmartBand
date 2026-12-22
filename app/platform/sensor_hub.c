#include "sensor_hub.h"
#include <string.h>
static const sensor_profile_cfg_t profiles[]={
 /* P0 */ {AFE_PROX_WEAR,IMU_MODE_LP26,8,1,{EXP_PILOT,0,0,0},1,true},
 /* P1 */ {AFE_HR_GREEN_50,IMU_MODE_LP26,50,1,{EXP_GREEN,0,0,0},3,true},
 /* P2 */ {AFE_HR_GREEN_100,IMU_MODE_MOTION104,100,1,{EXP_GREEN,0,0,0},3,true},
 /* P3 */ {AFE_SLEEP_MULTI_50,IMU_MODE_MOTION104,50,3,
           {EXP_GREEN,EXP_RED,EXP_IR,0},3,true},
 /* P4 */ {AFE_SPO2_100,IMU_MODE_MOTION104,100,3,
           {EXP_RED,EXP_IR,EXP_AMBIENT,0},3,true},
 /* LOW*/ {AFE_PROX_WEAR,IMU_MODE_LP26,8,1,{EXP_PILOT,0,0,0},1,true},
 /* DFU*/ {AFE_PROF_NONE,IMU_MODE_OFF,0,0,{0,0,0,0},0,false},
};

static band_profile_t profile;
static imu_mode_t imu_mode;

static uint8_t led_cap[3];
static sensor_hub_stats_t stats;

static ppg_batch_t ppg;
static imu_batch_t imu;
static uint8_t pending_flags;

static uint64_t last_irq_us;
static uint32_t fs_x100;
static int fs_seeded;

static uint16_t steps;
static int16_t temp_x16;

static void ppg_reset(void){ memset(&ppg,0,sizeof ppg);

    const sensor_profile_cfg_t*c=&profiles[profile];

    ppg.n_exp=c->n_exp;
ppg.pd_mask=c->pd_mask;

    for(int i=0;i<PPG_MAX_EXP;i++)ppg.exp[i]=c->exp[i];

    ppg.flags=pending_flags;
pending_flags=0;

    ppg.fs_est_x100=(uint16_t)fs_x100;
}
int sensor_hub_init(void){ profile=PROF_P0_OFF_WRIST;

    imu_mode=IMU_MODE_LP26;
led_cap[0]=12;
led_cap[1]=10;
led_cap[2]=10;

    memset(&stats,0,sizeof stats);
memset(&imu,0,sizeof imu);

    pending_flags=0;
last_irq_us=0;
fs_x100=0;
fs_seeded=0;
steps=0;
temp_x16=0;

    ppg_reset();
return BAND_OK;
}
const sensor_profile_cfg_t *sensor_hub_profile_cfg(band_profile_t p){
    return (p>=0&&p<=PROF_DFU)?&profiles[p]:NULL;
}
int sensor_hub_apply_profile(band_profile_t p){
    const sensor_profile_cfg_t*c=sensor_hub_profile_cfg(p);

    if(!c) return BAND_EINVAL;

    sensor_hub_flush_ppg();
sensor_hub_flush_imu();

    profile=p;
imu_mode=c->imu;
last_irq_us=0;
fs_seeded=0;

    fs_x100=(uint32_t)c->sps*100u;
ppg_reset();
return BAND_OK;
}
band_profile_t sensor_hub_profile(void){return profile;
}
int sensor_hub_set_led_cap_ma(uint8_t g,uint8_t r,uint8_t ir){
    led_cap[0]=g;
led_cap[1]=r;
led_cap[2]=ir;
return BAND_OK;
}
int sensor_hub_led_cap_ma(uint8_t caps[3]){ if(!caps)return BAND_EINVAL;

    caps[0]=led_cap[0];
caps[1]=led_cap[1];
caps[2]=led_cap[2];
return BAND_OK;
}
int sensor_hub_set_imu_mode(imu_mode_t m){
    if(m>IMU_MODE_WORKOUT_6AX104)return BAND_EINVAL;
imu_mode=m;
return BAND_OK;
}
imu_mode_t sensor_hub_imu_mode(void){return imu_mode;
}
int sensor_hub_fs_update(uint64_t t,uint16_t n,uint16_t nominal){
    if(!n||!nominal) return BAND_EINVAL;

    if(!last_irq_us||t<=last_irq_us){ last_irq_us=t;
return BAND_OK;
}
    uint64_t dt=t-last_irq_us;
last_irq_us=t;

    uint32_t inst=(uint32_t)((uint64_t)n*100000000ull/dt);
/* Hz x100 */
    if(!fs_seeded){ fs_x100=inst;
fs_seeded=1;
}
    else fs_x100=(3*fs_x100+inst)/4;
/* EWMA alpha 1/4 */
    stats.fs_est_x100=(uint16_t)fs_x100;

    uint32_t nom=(uint32_t)nominal*100u;

    uint32_t dev=fs_x100>nom?fs_x100-nom:nom-fs_x100;

    return (dev*100u>nom*4u)?BAND_EIO:BAND_OK;
/* Rev B 4% fault limit */
}
uint16_t sensor_hub_fs_est_x100(void){return (uint16_t)fs_x100;
}
int sensor_hub_push_frame(const ppg_frame_t*f,uint8_t flags){
    if(!f) return BAND_EINVAL;

    if(!profiles[profile].ppg_on) return BAND_ENODEV;

    if(ppg.n==0) ppg.t_first_us=f->t_us;

    ppg.flags|=(uint8_t)(flags&0x1Fu);

    ppg.f[ppg.n++]=*f;

    if(ppg.n>=PPG_BATCH_FRAMES) return sensor_hub_flush_ppg();

    return BAND_OK;
}
int sensor_hub_flush_ppg(void){
    if(!ppg.n) return BAND_OK;

    ppg.fs_est_x100=(uint16_t)fs_x100;

    int r=evt_pub(CHAN_PPG,&ppg);

    stats.ppg_batches++;
ppg_reset();
return r;
}
int sensor_hub_push_imu(const imu_sample_t*s){
    if(!s) return BAND_EINVAL;

    if(imu.n==0){ imu.t_first_us=s->t_us;

        imu.odr_hz=imu_mode==IMU_MODE_LP26?26:
                   imu_mode==IMU_MODE_OFF?0:104;
}
    imu.s[imu.n++]=*s;

    if(imu.n>=64) return sensor_hub_flush_imu();

    return BAND_OK;
}
int sensor_hub_flush_imu(void){
    if(!imu.n) return BAND_OK;

    int r=evt_pub(CHAN_IMU,&imu);
stats.imu_batches++;

    memset(&imu,0,sizeof imu);
return r;
}
int sensor_hub_publish_imu_evt(const imu_evt_t*e){
    return e?evt_pub(CHAN_IMU_EVT,e):BAND_EINVAL;
}
int sensor_hub_publish_prox(const prox_evt_t*e){
    if(!e)return BAND_EINVAL;

    pending_flags|=FLAG_PROX;
return evt_pub(CHAN_PROX,e);
}
int sensor_hub_note_gap(uint32_t frames){
    if(frames){ pending_flags|=FLAG_GAP;
ppg.flags|=FLAG_GAP;
stats.ppg_gaps++;
}
    return BAND_OK;
}
int sensor_hub_get_stats(sensor_hub_stats_t*s){
    if(!s)return BAND_EINVAL;
*s=stats;

    s->fs_est_x100=(uint16_t)fs_x100;
return BAND_OK;
}
int sensor_hub_get_steps(uint16_t*c){ if(!c)return BAND_EINVAL;
*c=steps;

    return BAND_OK;
}
int sensor_hub_set_steps(uint16_t c){ steps=c;
return BAND_OK;
}
int sensor_hub_reset_steps(void){ steps=0;
return BAND_OK;
}
int sensor_hub_set_temp(int16_t t){ temp_x16=t;
return BAND_OK;
}
int sensor_hub_get_temp(int16_t*t){ if(!t)return BAND_EINVAL;
*t=temp_x16;

    return BAND_OK;
}
