#include "ble_band_svc.h"
#include <string.h>
static band_cmd_handler_t handlers[256];

static uint32_t event_count;

static const gatt_char_t band_chars[]={
    {BAND_CMD_UUID,GATT_PROP_WRITE,GATT_PERM_ENC_AUTH,"cmd"},
    {BAND_EVT_UUID,GATT_PROP_NOTIFY,GATT_PERM_ENC_AUTH,"evt"},
    {BAND_DATA_UUID,GATT_PROP_NOTIFY,GATT_PERM_ENC_AUTH,"data"},
    {BAND_LIVE_UUID,GATT_PROP_NOTIFY,GATT_PERM_ENC_AUTH,"live"},
    {BAND_CONFIG_UUID,GATT_PROP_READ|GATT_PROP_WRITE,GATT_PERM_ENC_AUTH,"config"},
    {BAND_DEBUG_UUID,GATT_PROP_NOTIFY,GATT_PERM_ENC_AUTH,"debug_raw"}};

int ble_band_svc_init(void){ memset(handlers,0,sizeof handlers);

    event_count=0;
return BAND_OK;
}
int ble_band_svc_register_cmd(uint8_t op,band_cmd_handler_t h){
    if(!h) return BAND_EINVAL;
handlers[op]=h;
return BAND_OK;
}
int ble_band_svc_dispatch(const uint8_t*frame,size_t len,uint8_t*out,
                          size_t cap,size_t*out_len){
    if(!frame||len<2||!out||cap<2) return BAND_EINVAL;

    uint8_t op=frame[0], req_id=frame[1];

    size_t rsp_len=cap-2;

    int rc=handlers[op]?handlers[op](frame+2,len-2,out+2,&rsp_len)
                       :BAND_ENOTSUP;

    if(rc!=BAND_OK) rsp_len=0;

    out[0]=req_id;
out[1]=(uint8_t)(rc==BAND_OK?0:1);

    if(out_len)*out_len=2+rsp_len;

    event_count++;

    return BAND_OK;
}
int ble_band_svc_send_event(uint8_t req_id,uint8_t status,const void*p,size_t n){
    (void)req_id;
(void)status;
(void)p;
(void)n;
event_count++;
return BAND_OK;
}
uint32_t ble_band_svc_event_count(void){return event_count;
}
int ble_band_svc_encode_live(const live_pkt_t*p,uint8_t*out,size_t cap){
    if(!p||!out||cap<10) return BAND_EINVAL;

    out[0]=(uint8_t)p->hr_x10;
out[1]=(uint8_t)(p->hr_x10>>8);

    for(int i=0;i<4;i++)out[2+i]=(uint8_t)(p->steps>>(8*i));

    out[6]=p->act_cls;
out[7]=p->batt;
out[8]=p->wear;
out[9]=0;

    return 10;
}
const gatt_char_t *ble_band_svc_chars(void){return band_chars;
}
size_t ble_band_svc_n_chars(void){return 6;
}
static void put32(uint8_t*p,uint32_t v){for(int i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));
}
static void put16(uint8_t*p,uint16_t v){p[0]=(uint8_t)v;
p[1]=(uint8_t)(v>>8);
}
int ble_sync_begin(ble_sync_t*s,uint32_t from,uint16_t mtu_payload){
    if(!s||mtu_payload<32) return BAND_EINVAL;

    memset(s,0,sizeof *s);

    s->next_seq=from;
s->acked_seq=from?from-1:0;

    s->mtu_payload=mtu_payload;
s->active=1;
return BAND_OK;
}
int ble_sync_next_chunk(ble_sync_t*s,uint8_t*out,size_t cap,size_t*len){
    if(!s||!s->active||!out) return BAND_EINVAL;

    if(s->in_flight>=BLE_SYNC_WINDOW) return BAND_EAGAIN;
/* credit exhausted */
    size_t room=s->mtu_payload<cap?s->mtu_payload:cap;

    if(room<BLE_SYNC_CHUNK_HDR+2) return BAND_ENOMEM;

    size_t payload_len=0;
uint32_t last=0;

    int r=store_log_read(s->next_seq,out+BLE_SYNC_CHUNK_HDR,
                         room-BLE_SYNC_CHUNK_HDR-2,&payload_len,&last);

    if(r) return r;

    if(!payload_len){ if(len)*len=0;
return BAND_EAGAIN;
} /* caught up */
    put32(out,s->next_seq);
put32(out+4,last);

    put16(out+8,(uint16_t)payload_len);
out[10]=0;

    put16(out+BLE_SYNC_CHUNK_HDR+payload_len,
          band_crc16(out,BLE_SYNC_CHUNK_HDR+payload_len));

    s->sent_last=last;
s->next_seq=last+1;
s->in_flight++;

    if(len)*len=BLE_SYNC_CHUNK_HDR+payload_len+2;

    return BAND_OK;
}
int ble_sync_ack(ble_sync_t*s,uint32_t last_good){
    if(!s||!s->active) return BAND_EINVAL;

    if(last_good>s->sent_last) return BAND_EINVAL;
/* ACK beyond sent */
    if(last_good<s->acked_seq) return BAND_OK;
/* stale ACK */
    if(last_good<s->sent_last){ /* gap: retransmit from last_good+1 */
        s->next_seq=last_good+1;
s->in_flight=0;
}
    else s->in_flight=0;

    s->acked_seq=last_good;

    return BAND_OK;
}
bool ble_sync_done(const ble_sync_t*s){
    if(!s||!s->active) return true;

    uint32_t oldest=0,newest=0;

    if(store_log_range(&oldest,&newest)!=BAND_OK) return true;

    return s->acked_seq>=newest;
}
