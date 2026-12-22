#include "band_fsm.h"
#include <string.h>

#include "meas_scheduler.h"
static band_state_t state;
static int dfu_allowed, manual_workout;

int band_fsm_init(void){state=ST_OFF_WRIST;
dfu_allowed=0;
manual_workout=0;

    return BAND_OK;
}
band_state_t band_fsm_state(void){return state;
}
int band_fsm_set_dfu_allowed(bool a){dfu_allowed=a;
return BAND_OK;
}
band_profile_t band_fsm_profile_for(band_state_t s){
    switch(s){
    case ST_CHARGING: case ST_OFF_WRIST: case ST_SHIP: return PROF_P0_OFF_WRIST;

    case ST_WORN_IDLE: return PROF_P1_IDLE;

    case ST_ACTIVE: return PROF_P2_ACTIVE;

    case ST_SLEEP: return PROF_P3_SLEEP;

    case ST_LOW_BATT: return PROF_LOW_BATT;

    case ST_DFU: return PROF_DFU;

    } return PROF_P1_IDLE;
}
static int go(band_state_t ns){
    state=ns;
return meas_set_profile(band_fsm_profile_for(ns));
}
int band_fsm_post(band_ev_t ev,uint32_t arg){(void)arg;

    if(ev==EV_DFU_REQ&&state!=ST_DFU){
        if(!dfu_allowed)return BAND_EPERM;

        return go(ST_DFU);
}
    if(ev==EV_BATT_CRIT&&state!=ST_DFU&&state!=ST_CHARGING)
        return go(ST_LOW_BATT);

    switch(state){
    case ST_SHIP:
        if(ev==EV_CHARGER_ON)return go(ST_CHARGING);

        if(ev==EV_BUTTON)return go(ST_OFF_WRIST);

        break;

    case ST_CHARGING:
        if(ev==EV_CHARGER_OFF)return go(ST_OFF_WRIST);

        break;

    case ST_OFF_WRIST:
        if(ev==EV_WEAR_ON)return go(ST_WORN_IDLE);

        if(ev==EV_CHARGER_ON)return go(ST_CHARGING);

        break;

    case ST_WORN_IDLE:
        if(ev==EV_WEAR_OFF)return go(ST_OFF_WRIST);

        if(ev==EV_MOTION_SUSTAINED){manual_workout=0;
return go(ST_ACTIVE);
}
        if(ev==EV_CMD_START_WORKOUT){manual_workout=1;
return go(ST_ACTIVE);
}
        if(ev==EV_SLEEP_ON)return go(ST_SLEEP);

        if(ev==EV_CHARGER_ON)return go(ST_CHARGING);

        break;

    case ST_ACTIVE:
        if(ev==EV_CMD_STOP_WORKOUT){manual_workout=0;
return go(ST_WORN_IDLE);
}
        if(ev==EV_STILL_5MIN&&!manual_workout)return go(ST_WORN_IDLE);

        if(ev==EV_WEAR_OFF)return go(ST_OFF_WRIST);

        break;

    case ST_SLEEP:
        if(ev==EV_SLEEP_OFF)return go(ST_WORN_IDLE);

        if(ev==EV_WEAR_OFF)return go(ST_OFF_WRIST);

        break;

    case ST_LOW_BATT:
        if(ev==EV_CHARGER_ON)return go(ST_CHARGING);

        if(ev==EV_BATT_OK)return go(ST_OFF_WRIST);

        break;

    case ST_DFU:
        if(ev==EV_DFU_DONE)return go(ST_OFF_WRIST);
/* target: reboot/swap */
        break;

    }
    return BAND_EAGAIN;
/* no transition for this event in this state */}
