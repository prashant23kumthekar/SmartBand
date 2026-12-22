#include "svc_resp.h"
#include <string.h>

static int enabled,have;
static resp_result_t last;
static uint32_t smooth_x10;

int svc_resp_init(void){enabled=1;
have=0;
smooth_x10=0;

    memset(&last,0,sizeof last);
return BAND_OK;
}
int svc_resp_enable(bool on){enabled=on;
return BAND_OK;
}
bool svc_resp_enabled(void){return enabled!=0;
}
int svc_resp_on_result(const resp_result_t*r){
    if(!r)return BAND_EINVAL;
if(!enabled)return BAND_ENODEV;

    if(r->resp_x10<40||r->resp_x10>400||r->conf<30) return BAND_EAGAIN;

    smooth_x10=smooth_x10?(3*smooth_x10+r->resp_x10)/4:r->resp_x10;

    resp_result_t o=*r;
o.resp_x10=(uint16_t)smooth_x10;

    last=o;
have=1;
return evt_pub(CHAN_RESP,&o);
}
int svc_resp_get_last(resp_result_t*r){if(!r)return BAND_EINVAL;

    if(!have)return BAND_ENODEV;
*r=last;
return BAND_OK;
}
