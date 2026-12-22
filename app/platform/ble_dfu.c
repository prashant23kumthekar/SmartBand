#include "ble_dfu.h"
static uint8_t soc;
static int thermal, bonded, confirmed;

static const gatt_char_t dfu_chars[]={
    {BLE_DFU_CHAR_UUID,GATT_PROP_WRITE|GATT_PROP_NOTIFY,
     GATT_PERM_ENC_AUTH,"smp"}};

int ble_dfu_init(void){soc=0;
thermal=0;
bonded=0;
confirmed=0;
return BAND_OK;
}
int ble_dfu_update_gate(uint8_t s,bool t,bool b){
    if(s>100)return BAND_EINVAL;
soc=s;
thermal=t;
bonded=b;
return BAND_OK;
}
bool ble_dfu_allowed(void){
    return soc>BLE_DFU_MIN_SOC_PCT&&!thermal&&bonded;
}
int ble_dfu_confirm_image(void){ confirmed=1;
return BAND_OK;
}
bool ble_dfu_image_confirmed(void){return confirmed!=0;
}
const gatt_char_t *ble_dfu_chars(void){return dfu_chars;
}
size_t ble_dfu_n_chars(void){return 1;
}
