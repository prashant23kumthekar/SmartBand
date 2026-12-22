#include "app_main.h"
#include <string.h>

#include "sensor_hub.h"
#include "pwr_mgr.h"
#include "time_sync.h"
#include "store_log.h"
#include "store_cfg.h"
#include "store_cal.h"
#include "ble_core.h"
#include "ble_hrs.h"
#include "ble_band_svc.h"
#include "ble_dfu.h"
#include "ble_ancs.h"
#include "sec_keys.h"
#include "diag_log.h"
#include "fault_handler.h"
#include "factory_test.h"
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
#include "svc_alarm.h"
#include "svc_notify.h"
#include "svc_vascular.h"
#include "svc_rhythm.h"
#include "svc_breath.h"
#include "svc_fit.h"
#include "svc_light.h"
#include "band_fsm.h"
#include "meas_scheduler.h"
#include "ui_feedback.h"
static uint8_t log_flash[256*1024];

static uint8_t cfg_buf[4096];

static uint8_t cal_buf[1024];

int app_main_init(void){
    int r;

    if((r=fault_init()))return r;

    if((r=diag_init()))return r;

    if((r=evt_bus_init()))return r;

    if((r=sec_keys_init()))return r;

    if((r=pwr_init()))return r;

    memset(cfg_buf,0xFF,sizeof cfg_buf);

    memset(cal_buf,0xFF,sizeof cal_buf);

    memset(log_flash,0xFF,sizeof log_flash);

    if((r=store_cfg_init(cfg_buf,sizeof cfg_buf)))return r;

    if((r=store_cal_init(cal_buf,sizeof cal_buf)))return r;

    if((r=store_log_init(log_flash,sizeof log_flash,4096)))return r;

    if((r=time_sync_init()))return r;

    if((r=sensor_hub_init()))return r;

    if((r=factory_test_init()))return r;

    if((r=ble_core_init()))return r;

    if((r=ble_band_svc_init()))return r;

    if((r=ble_hrs_init()))return r;

    if((r=ble_dfu_init()))return r;

    if((r=ble_ancs_init()))return r;

    if((r=svc_wear_init()))return r;

    if((r=svc_activity_init()))return r;

    if((r=svc_hr_init()))return r;

    if((r=svc_hrv_init()))return r;

    if((r=svc_spo2_init()))return r;

    if((r=svc_resp_init()))return r;

    if((r=svc_sleep_init()))return r;

    if((r=svc_gesture_init()))return r;

    if((r=svc_fall_init()))return r;

    if((r=svc_stats_init()))return r;

    if((r=svc_alarm_init()))return r;

    if((r=svc_notify_init()))return r;

    if((r=svc_vascular_init()))return r;

    if((r=svc_rhythm_init()))return r;

    if((r=svc_breath_init()))return r;

    if((r=svc_fit_init()))return r;

    if((r=svc_light_init()))return r;

    svc_stats_set_store(true);

    svc_sleep_set_store(true);

    if((r=meas_scheduler_init()))return r;

    if((r=band_fsm_init()))return r;

    if((r=ui_feedback_init()))return r;

    return BAND_OK;
}
int app_self_test(void){
    uint32_t oldest=0,newest=0;

    if(store_log_range(&oldest,&newest)!=BAND_OK)return BAND_EIO;

    if(!store_cfg_get())return BAND_EIO;

    size_t n=0;
if(!ble_core_gatt_table(&n)||n!=7)return BAND_EIO;

    return BAND_OK;
}
int app_main_start(void){
    int r=app_self_test();

    if(r==BAND_OK)ble_dfu_confirm_image();
/* else MCUboot reverts */
    ble_core_start_adv(ADV_SLOW);

    return band_fsm_post(EV_BOOT_DONE,0)==BAND_EAGAIN?BAND_OK:BAND_OK;
}
