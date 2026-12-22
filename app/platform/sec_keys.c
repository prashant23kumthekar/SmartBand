#include "sec_keys.h"
#include <string.h>
static uint8_t keys[SEC_SLOT_COUNT][32];

static const uint8_t slot_len[SEC_SLOT_COUNT]={16,32,16};

static uint8_t provisioned[SEC_SLOT_COUNT];

void sec_zeroise(void*p,size_t n){ volatile uint8_t*v=p;
while(n--)*v++=0;
}
bool sec_ct_equal(const void*a,const void*b,size_t n){
    const uint8_t*x=a,*y=b;
uint8_t d=0;

    for(size_t i=0;i<n;i++) d|=(uint8_t)(x[i]^y[i]);

    return d==0;
}
int sec_keys_init(void){ sec_zeroise(keys,sizeof keys);

    memset(provisioned,0,sizeof provisioned);
return BAND_OK;
}
size_t sec_slot_len(sec_slot_t s){ return s<SEC_SLOT_COUNT?slot_len[s]:0;
}
bool sec_keys_is_provisioned(sec_slot_t s){
    return s<SEC_SLOT_COUNT&&provisioned[s];
}
int sec_keys_provision(sec_slot_t s,const uint8_t*key,size_t len){
    if(s>=SEC_SLOT_COUNT||!key||len!=slot_len[s]) return BAND_EINVAL;

    uint8_t any=0;
for(size_t i=0;i<len;i++)any|=key[i];

    if(!any) return BAND_EINVAL;
/* all-zero is never a real key */
    memcpy(keys[s],key,len);
provisioned[s]=1;
return BAND_OK;
}
int sec_keys_get(sec_slot_t s,uint8_t*out,size_t len){
    if(s>=SEC_SLOT_COUNT||!out||len!=slot_len[s]) return BAND_EINVAL;

    if(!provisioned[s]) return BAND_ENODEV;

    memcpy(out,keys[s],len);
return BAND_OK;
}
int sec_keys_get_oob(uint8_t out[16]){ return sec_keys_get(SEC_SLOT_OOB,out,16);
}
int sec_keys_get_log_key(uint8_t out[32]){ return sec_keys_get(SEC_SLOT_LOG,out,32);
}
int sec_keys_verify(sec_slot_t s,const uint8_t*cand,size_t len){
    if(s>=SEC_SLOT_COUNT||!cand||len!=slot_len[s]) return BAND_EINVAL;

    if(!provisioned[s]) return BAND_ENODEV;

    return sec_ct_equal(cand,keys[s],len)?BAND_OK:BAND_EPERM;
}
int sec_keys_erase(sec_slot_t s){
    if(s>=SEC_SLOT_COUNT) return BAND_EINVAL;

    sec_zeroise(keys[s],sizeof keys[s]);
provisioned[s]=0;
return BAND_OK;
}
