/* SmartBand band_fsm - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef BAND_FSM_H
#define BAND_FSM_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Band state machine (26.2). Only module allowed to call meas_set_profile. */
typedef enum { ST_SHIP=0, ST_CHARGING, ST_OFF_WRIST, ST_WORN_IDLE,
               ST_ACTIVE, ST_SLEEP, ST_LOW_BATT, ST_DFU } band_state_t;
typedef enum { EV_BOOT_DONE=0, EV_CHARGER_ON, EV_CHARGER_OFF, EV_WEAR_ON,
    EV_WEAR_OFF, EV_MOTION_SUSTAINED, EV_STILL_5MIN, EV_CMD_START_WORKOUT,
    EV_CMD_STOP_WORKOUT, EV_SLEEP_ON, EV_SLEEP_OFF, EV_BATT_CRIT,
    EV_BATT_OK, EV_DFU_REQ, EV_DFU_DONE, EV_BUTTON } band_ev_t;
int band_fsm_init(void);
int band_fsm_post(band_ev_t ev, uint32_t arg);
band_state_t band_fsm_state(void);
band_profile_t band_fsm_profile_for(band_state_t s);
int band_fsm_set_dfu_allowed(bool allowed); /* from ble_dfu_allowed() */

#ifdef __cplusplus
}
#endif
#endif
