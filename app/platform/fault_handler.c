#include "fault_handler.h"
#include <string.h>
static uint32_t timeout_ms[HB_COUNT];
static uint64_t last_hb[HB_COUNT];

static uint8_t registered[HB_COUNT];
static reset_info_t last_reset;

int fault_init(void){ memset(timeout_ms,0,sizeof timeout_ms);

    memset(last_hb,0,sizeof last_hb);
memset(registered,0,sizeof registered);

    memset(&last_reset,0,sizeof last_reset);
return BAND_OK;
}
int fault_register_thread(hb_id_t id,uint32_t to,uint64_t now){
    if(id>=HB_COUNT||!to) return BAND_EINVAL;

    timeout_ms[id]=to;
last_hb[id]=now;
registered[id]=1;
return BAND_OK;
}
void fault_heartbeat(hb_id_t id,uint64_t now){
    if(id<HB_COUNT&&registered[id]) last_hb[id]=now;
}
uint8_t fault_stale_mask(uint64_t now){ uint8_t m=0;

    for(int i=0;i<HB_COUNT;i++) if(registered[i]&&now>last_hb[i]&&
        now-last_hb[i]>(uint64_t)timeout_ms[i]*1000u) m|=(uint8_t)(1u<<i);

    return m;
}
bool fault_watchdog_feed_ok(uint64_t now){ return fault_stale_mask(now)==0;
}
int fault_record(const reset_info_t*r,uint8_t*out,size_t cap,size_t*len){
    if(!r||!out||cap<FAULT_REC_PAYLOAD_LEN) return BAND_EINVAL;

    memset(out,0,FAULT_REC_PAYLOAD_LEN);

    out[0]=(uint8_t)r->reason;
out[1]=r->hb_stale_mask;

    for(int i=0;i<4;i++){ out[2+i]=(uint8_t)(r->pc>>(8*i));

                          out[6+i]=(uint8_t)(r->lr>>(8*i));
}
    for(int i=0;i<8;i++) out[10+i]=(uint8_t)(r->uptime_us>>(8*i));

    if(len)*len=FAULT_REC_PAYLOAD_LEN;

    return BAND_OK;
}
int fault_decode_record(const uint8_t*p,size_t len,reset_info_t*r){
    if(!p||!r||len<FAULT_REC_PAYLOAD_LEN) return BAND_EINVAL;

    memset(r,0,sizeof *r);
r->reason=(reset_reason_t)p[0];

    r->hb_stale_mask=p[1];

    for(int i=0;i<4;i++){ r->pc|=(uint32_t)p[2+i]<<(8*i);

                          r->lr|=(uint32_t)p[6+i]<<(8*i);
}
    for(int i=0;i<8;i++) r->uptime_us|=(uint64_t)p[10+i]<<(8*i);

    return BAND_OK;
}
int fault_set_last_reset(const reset_info_t*r){
    if(!r)return BAND_EINVAL;
last_reset=*r;
return BAND_OK;
}
int fault_get_last_reset(reset_info_t*r){
    if(!r)return BAND_EINVAL;
*r=last_reset;
return BAND_OK;
}
