#include "store_cfg.h"
#include "store_log.h"
#include <string.h>
/* KV entry: key u16, len u16, crc16 u16, pad u16, value[len] padded to 4.
 * key 0x0000=deleted, 0xFFFF=erased/end. Update same-size in place, else
 * append new entry and tombstone the old (wear-friendly on NVS target). */
static uint8_t *kv_buf;
static size_t kv_bytes;

static void put16(uint8_t*p,uint16_t v){p[0]=(uint8_t)v;
p[1]=(uint8_t)(v>>8);
}
static uint16_t get16(const uint8_t*p){return (uint16_t)(p[0]|(p[1]<<8));
}
static size_t entry_total(uint16_t len){ return 8+((len+3u)&~3u);
}
static int kv_init_buf(uint8_t*b,size_t n){
    if(!b||n<64) return BAND_EINVAL;
kv_buf=b;
kv_bytes=n;
return BAND_OK;
}
static uint8_t *kv_find(uint16_t key){
    size_t off=0;

    while(off+8<=kv_bytes){ uint16_t k=get16(kv_buf+off);

        if(k==0xFFFF) break;

        uint16_t len=get16(kv_buf+off+2);

        if(off+entry_total(len)>kv_bytes) break;

        if(k==key && band_crc16(kv_buf+off+8,len)==get16(kv_buf+off+4))
            return kv_buf+off;

        off+=entry_total(len);
}
    return NULL;
}
static size_t kv_end(void){ size_t off=0;

    while(off+8<=kv_bytes){ uint16_t k=get16(kv_buf+off);

        if(k==0xFFFF) break;

        uint16_t len=get16(kv_buf+off+2);

        if(off+entry_total(len)>kv_bytes) break;

        off+=entry_total(len);
}
    return off;
}
static int kv_set(uint16_t key,const void*val,uint16_t len){
    if(!kv_buf) return BAND_ENODEV;

    if(!key||key==0xFFFF||(len&&!val)) return BAND_EINVAL;

    uint8_t *old=kv_find(key);

    if(old&&get16(old+2)==len){
        if(len)memcpy(old+8,val,len);

        put16(old+4,band_crc16(old+8,len));
return BAND_OK;
}
    size_t off=kv_end();

    if(off+entry_total(len)>kv_bytes) return BAND_ENOMEM;

    if(old) put16(old,0);

    uint8_t *e=kv_buf+off;
memset(e,0,entry_total(len));

    put16(e,key);
put16(e+2,len);

    if(len)memcpy(e+8,val,len);

    put16(e+4,band_crc16(e+8,len));
return BAND_OK;
}
static int kv_get(uint16_t key,void*out,uint16_t cap,uint16_t*len_out){
    if(!kv_buf) return BAND_ENODEV;

    uint8_t *e=kv_find(key);
if(!e) return BAND_ENODEV;

    uint16_t len=get16(e+2);

    if(len_out)*len_out=len;

    if(out){ if(cap<len) return BAND_ENOMEM;
memcpy(out,e+8,len);
}
    return BAND_OK;
}

static band_cfg_t cfg;
static void (*cfg_cb)(const band_cfg_t*,void*);

static void *cfg_ctx;

void store_cfg_defaults(band_cfg_t*c){ memset(c,0,sizeof *c);

    c->user.age=30;
c->user.height_cm=170;
c->user.weight_dkg=700;
c->user.hr_max=190;

    c->goals.steps=8000;
c->goals.active_min=30;
c->goals.sleep_min=420;

    c->sedentary_min=60;
c->sleep_start_h=23;
c->sleep_end_h=7;

    c->notif_mask=0xFFFFFFFFu;
c->haptic_pct=70;
}
static int cfg_valid(const band_cfg_t*c){
    if(c->user.age>120||c->user.height_cm<80||c->user.height_cm>250) return 0;

    if(c->user.weight_dkg<200||c->user.weight_dkg>3000) return 0;

    if(c->haptic_pct>100||c->sleep_start_h>23||c->sleep_end_h>23) return 0;

    for(int i=0;i<8;i++) if(c->alarms[i].hour>23||c->alarms[i].min>59) return 0;

    return 1;
}
int store_cfg_init(uint8_t*b,size_t n){ int r=kv_init_buf(b,n);
if(r)return r;

    uint16_t len=0;

    if(kv_get(CFG_KEY_BAND,&cfg,sizeof cfg,&len)!=BAND_OK||len!=sizeof cfg
       ||!cfg_valid(&cfg)){ store_cfg_defaults(&cfg);

        return kv_set(CFG_KEY_BAND,&cfg,sizeof cfg);
}
    return BAND_OK;
}
const band_cfg_t *store_cfg_get(void){ return &cfg;
}
int store_cfg_update(const band_cfg_t*c){
    if(!c||!cfg_valid(c)) return BAND_EINVAL;

    int r=kv_set(CFG_KEY_BAND,c,sizeof *c);
if(r) return r;

    cfg=*c;
if(cfg_cb)cfg_cb(&cfg,cfg_ctx);
return BAND_OK;
}
int store_cfg_register_cb(void(*cb)(const band_cfg_t*,void*),void*ctx){
    cfg_cb=cb;
cfg_ctx=ctx;
return BAND_OK;
}
int store_cfg_kv_set(uint16_t k,const void*v,uint16_t l){return kv_set(k,v,l);
}
int store_cfg_kv_get(uint16_t k,void*o,uint16_t c,uint16_t*l){return kv_get(k,o,c,l);
}
