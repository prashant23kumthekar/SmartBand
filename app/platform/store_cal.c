#include "store_cal.h"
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

#define CAL_KEY 0xCA01
static uint8_t unlock[16];
static int unlock_set;

uint16_t store_cal_crc(const cal_data_t*c){
    cal_data_t t=*c;
t.crc=0;

    return band_crc16((const uint8_t*)&t,sizeof t);
}
int store_cal_init(uint8_t*b,size_t n){ return kv_init_buf(b,n);
}
int store_cal_provision_unlock(const uint8_t key[16]){
    if(!key) return BAND_EINVAL;
memcpy(unlock,key,16);
unlock_set=1;
return BAND_OK;
}
int store_cal_get(cal_data_t*c){ if(!c)return BAND_EINVAL;

    uint16_t len=0;
int r=kv_get(CAL_KEY,c,sizeof *c,&len);

    if(r) return r;

    if(len!=sizeof *c||store_cal_crc(c)!=c->crc) return BAND_EIO;

    return BAND_OK;
}
int store_cal_write_factory(const cal_data_t*c,const uint8_t key[16]){
    if(!c||!key) return BAND_EINVAL;

    cal_data_t existing;

    if(store_cal_get(&existing)==BAND_OK){ /* rewrite needs provisioned key */
        if(!unlock_set||!sec_ct_equal(key,unlock,16)) return BAND_EPERM;
}
    cal_data_t t=*c;
t.crc=store_cal_crc(&t);

    return kv_set(CAL_KEY,&t,sizeof t);
}
