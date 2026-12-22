#include "ble_hrs.h"
static int enabled;
static uint32_t notify_count;

static const gatt_char_t hrs_chars[]={
    {"0x2A37",GATT_PROP_NOTIFY,0,"hr_measurement"},
    {"0x2A38",GATT_PROP_READ,0,"body_sensor_location"}};
/* = wrist (2) */
static const gatt_char_t plx_chars[]={
    {"0x2A5F",GATT_PROP_NOTIFY,GATT_PERM_ENC_AUTH,"plx_continuous"},
    {"0x2A5E",GATT_PROP_NOTIFY,GATT_PERM_ENC_AUTH,"plx_spot_check"}};

int ble_hrs_init(void){enabled=0;
notify_count=0;
return BAND_OK;
}
int ble_hrs_enable(bool on){enabled=on;
return BAND_OK;
}
bool ble_hrs_enabled(void){return enabled!=0;
}
int ble_hrs_encode(uint8_t*out,size_t cap,uint16_t hr,const uint16_t*rr,
                   uint8_t n_rr,bool contact){
    if(!out||(n_rr&&!rr)) return BAND_EINVAL;

    int wide=hr>255;

    size_t need=1+(wide?2:1)+(size_t)n_rr*2;

    if(cap<need) return BAND_ENOMEM;

    uint8_t flags=0;

    if(wide)flags|=0x01;

    flags|=(uint8_t)((contact?2:0)<<1);

    if(n_rr)flags|=0x10;

    size_t i=0;
out[i++]=flags;

    out[i++]=(uint8_t)hr;
if(wide)out[i++]=(uint8_t)(hr>>8);

    for(int k=0;k<n_rr;k++){ out[i++]=(uint8_t)rr[k];

                             out[i++]=(uint8_t)(rr[k]>>8);
}
    return (int)i;
}
int ble_hrs_decode(const uint8_t*p,size_t len,uint16_t*hr,uint16_t*rr,
                   uint8_t cap_rr,uint8_t*n_rr,bool*contact){
    if(!p||len<2) return BAND_EINVAL;

    uint8_t flags=p[0];
size_t i=1;

    uint16_t v=p[i++];

    if(flags&0x01){ if(len<3)return BAND_EINVAL;
v|=(uint16_t)p[i++]<<8;
}
    if(flags&0x08){ if(len<i+2)return BAND_EINVAL;
i+=2;
} /* energy expended */
    uint8_t n=0;

    if(flags&0x10){ while(i+1<len){ if(rr&&n<cap_rr)
            rr[n]=(uint16_t)(p[i]|(p[i+1]<<8));

        n++;
i+=2;
} }
    if(hr)*hr=v;
if(n_rr)*n_rr=n;

    if(contact)*contact=((flags>>1)&3)==2;

    return BAND_OK;
}
int ble_hrs_notify(uint16_t hr,const uint16_t*rr,uint8_t n,bool contact){
    if(!enabled) return BAND_ENODEV;

    uint8_t buf[64];
int r=ble_hrs_encode(buf,sizeof buf,hr,rr,n,contact);

    if(r<0) return r;
notify_count++;
return BAND_OK;
}
uint32_t ble_hrs_notify_count(void){return notify_count;
}
const gatt_char_t *ble_hrs_chars(void){return hrs_chars;
}
size_t ble_hrs_n_chars(void){return 2;
}
const gatt_char_t *ble_hrs_plx_chars(void){return plx_chars;
}
size_t ble_hrs_n_plx_chars(void){return 2;
}
