#include "pwr_mgr.h"
static pwr_state_t state;
static uint8_t soc;
static int charging;

static int16_t temp_x10, thermal_limit;
static int ship_requested;

int pwr_init(void){ state=PWR_NORMAL;
soc=100;
charging=0;
temp_x10=250;

    thermal_limit=PWR_THERMAL_LIMIT_C_X10;
ship_requested=0;
return BAND_OK;
}
static pwr_state_t classify(uint8_t s,int chg,int16_t t){
    if(t>thermal_limit) return PWR_FAULT;

    if(chg) return PWR_CHARGING;

    /* hysteresis: leave LOW/CRITICAL only 2% above the entry threshold */
    if(state==PWR_CRITICAL&&s<=PWR_CRITICAL_PCT+PWR_HYSTERESIS_PCT)
        return PWR_CRITICAL;

    if(s<=PWR_CRITICAL_PCT) return PWR_CRITICAL;

    if(state==PWR_LOW&&s<=PWR_LOW_PCT+PWR_HYSTERESIS_PCT) return PWR_LOW;

    if(s<=PWR_LOW_PCT) return PWR_LOW;

    return PWR_NORMAL;
}
int pwr_update(uint8_t s,bool chg,int16_t t,uint64_t t_us){
    if(s>100) return BAND_EINVAL;

    soc=s;
charging=chg;
temp_x10=t;

    pwr_state_t ns=classify(s,chg,t);

    int changed=(ns!=state);
state=ns;

    if(changed) return pwr_publish(t_us);

    return BAND_OK;
}
int pwr_publish(uint64_t t_us){ power_evt_t e;
e.t_us=t_us;
e.soc_pct=soc;

    e.charging=(uint8_t)charging;
e.low_batt=(uint8_t)pwr_is_low_batt();

    e.temp_c_x10=temp_x10;
return evt_pub(CHAN_POWER,&e);
}
pwr_state_t pwr_state(void){return state;
}
int pwr_get_soc(uint8_t*p){ if(!p)return BAND_EINVAL;
*p=soc;
return BAND_OK;
}
bool pwr_is_charging(void){return charging!=0;
}
bool pwr_is_low_batt(void){return state==PWR_LOW||state==PWR_CRITICAL;
}
uint8_t pwr_led_cap_ma(pwr_led_t led){
    if(state==PWR_FAULT) return 0;

    uint8_t cap=(led==PWR_LED_GREEN)?12:10;

    if(soc<10) cap=4;
else if(soc<30&&cap>8) cap=8;

    if(temp_x10>400) cap=(uint8_t)(cap/2);

    return cap;
}
int pwr_set_thermal_limit(int16_t t){ if(t<200||t>600)return BAND_EINVAL;

    thermal_limit=t;
return BAND_OK;
}
int pwr_request_ship_mode(void){ if(charging)return BAND_EBUSY;

    ship_requested=1;
return BAND_OK;
}
band_profile_t pwr_profile_hint(void){
    return state==PWR_CRITICAL?PROF_LOW_BATT:PROF_P1_IDLE;
}
