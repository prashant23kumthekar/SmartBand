#include "ble_core.h"
#include "ble_hrs.h"
#include "ble_band_svc.h"
#include "ble_dfu.h"
static ble_adv_mode_t adv;
static int connected, bonded;

static ble_speed_t speed;
static uint16_t mtu;

static const gatt_char_t batt_chars[]={
    {"0x2A19",GATT_PROP_READ|GATT_PROP_NOTIFY,0,"battery_level"}};

static const gatt_char_t dis_chars[]={
    {"0x2A26",GATT_PROP_READ,0,"firmware_revision"},
    {"0x2A27",GATT_PROP_READ,0,"hardware_revision"},
    {"0x2A25",GATT_PROP_READ,0,"serial_number"},
    {"0x2A29",GATT_PROP_READ,0,"manufacturer_name"}};

static const gatt_char_t cts_chars[]={
    {"0x2A2B",GATT_PROP_READ|GATT_PROP_WRITE,GATT_PERM_ENC_AUTH,"current_time"}};

int ble_core_init(void){ adv=ADV_OFF;
connected=0;
bonded=0;

    speed=BLE_SPEED_IDLE;
mtu=23;
return BAND_OK;
}
int ble_core_start_adv(ble_adv_mode_t m){
    if(m>ADV_FAST)return BAND_EINVAL;
adv=m;
return BAND_OK;
}
int ble_core_stop_adv(void){ adv=ADV_OFF;
return BAND_OK;
}
ble_adv_mode_t ble_core_adv_mode(void){return adv;
}
uint16_t ble_core_adv_interval_ms(void){
    return adv==ADV_FAST?100:adv==ADV_SLOW?1000:0;
}
int ble_core_set_connected(bool c,bool b,uint64_t t){
    connected=c;
bonded=b;
if(c)adv=ADV_OFF;

    ble_state_t e;
e.t_us=t;
e.connected=(uint8_t)c;
e.bonded=(uint8_t)b;

    return evt_pub(CHAN_BLE,&e);
}
bool ble_core_connected(void){return connected!=0;
}
bool ble_core_bonded(void){return bonded!=0;
}
int ble_core_disconnect(uint64_t t){ return ble_core_set_connected(false,bonded,t);
}
int ble_core_set_speed(ble_speed_t s){
    if(s>BLE_SPEED_SYNC)return BAND_EINVAL;
speed=s;
return BAND_OK;
}
ble_speed_t ble_core_speed(void){return speed;
}
uint16_t ble_core_conn_interval_ms(void){return speed==BLE_SPEED_SYNC?30:500;
}
int ble_core_set_mtu(uint16_t m){
    if(m<23||m>517)return BAND_EINVAL;
mtu=m;
return BAND_OK;
}
uint16_t ble_core_mtu(void){return mtu;
}
uint16_t ble_core_max_payload(void){return (uint16_t)(mtu-3);
}
int ble_core_set_oob(const uint8_t key[16]){
    return sec_keys_provision(SEC_SLOT_OOB,key,16);
}
int ble_core_clear_bonds(void){ bonded=0;
return BAND_OK;
}
const gatt_service_t *ble_core_gatt_table(size_t*n){
    static gatt_service_t table[7];
static int built;

    if(!built){ built=1;

        table[0]=(gatt_service_t){"0x180D",ble_hrs_chars(),ble_hrs_n_chars(),"heart_rate"};

        table[1]=(gatt_service_t){"0x180F",batt_chars,1,"battery"};

        table[2]=(gatt_service_t){"0x180A",dis_chars,4,"device_information"};

        table[3]=(gatt_service_t){"0x1805",cts_chars,1,"current_time"};

        table[4]=(gatt_service_t){"0x1822",ble_hrs_plx_chars(),ble_hrs_n_plx_chars(),"pulse_oximeter"};

        table[5]=(gatt_service_t){BAND_SVC_UUID,ble_band_svc_chars(),
                                  ble_band_svc_n_chars(),"band_service"};

        table[6]=(gatt_service_t){BLE_DFU_SVC_UUID,ble_dfu_chars(),
                                  ble_dfu_n_chars(),"dfu_smp"};

    }
    if(n)*n=7;
return table;
}
