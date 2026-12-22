#include "ble_ancs.h"
#include <string.h>
static uint32_t filter_mask;

static void (*cb_fn)(const ancs_notif_t*,void*);
static void *cb_ctx;

int ble_ancs_init(void){filter_mask=0xFFFFFFFFu;
cb_fn=NULL;
cb_ctx=NULL;

    return BAND_OK;
}
int ble_ancs_set_filter(uint32_t m){filter_mask=m;
return BAND_OK;
}
uint32_t ble_ancs_filter(void){return filter_mask;
}
int ble_ancs_register_cb(void(*cb)(const ancs_notif_t*,void*),void*ctx){
    cb_fn=cb;
cb_ctx=ctx;
return BAND_OK;
}
int ble_ancs_inject(const ancs_notif_t*n){
    if(!n||n->category>=ANCS_CAT_COUNT) return BAND_EINVAL;

    if(!(filter_mask&(1u<<n->category))) return BAND_EPERM;

    if(cb_fn)cb_fn(n,cb_ctx);

    return BAND_OK;
}
