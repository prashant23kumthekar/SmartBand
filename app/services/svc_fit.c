#include "svc_fit.h"
#include <string.h>

static int enabled,have;
static fit_status_t last;

int svc_fit_init(void){enabled=1;
have=0;
memset(&last,0,sizeof last);

    return BAND_OK;
}
int svc_fit_enable(bool on){enabled=on;
return BAND_OK;
}
bool svc_fit_enabled(void){return enabled!=0;
}
fit_class_t svc_fit_evaluate(const fit_input_t*in){
    if(!in||in->motion>70)return FITC_UNKNOWN;

    if(in->pi_x100<10&&in->ambient_pct>30)return FITC_LOOSE;

    if(in->dc>450000&&in->pi_x100<20)return FITC_TIGHT;

    if(in->pi_x100>=20&&in->dc>=10000&&in->dc<=450000)return FITC_OK;

    return FITC_LOOSE;
}
int svc_fit_start_check(uint8_t s){
    if(s<3||s>30)return BAND_EINVAL;
return BAND_OK;
}
int svc_fit_on_input(uint64_t t,const fit_input_t*in){
    if(!in)return BAND_EINVAL;
if(!enabled)return BAND_ENODEV;

    fit_class_t c=svc_fit_evaluate(in);

    fit_status_t s;
s.t_us=t;
s.fit_ok=(uint8_t)(c==FITC_OK);

    s.quality=(uint8_t)c;

    last=s;
have=1;
return evt_pub(CHAN_FIT,&s);
}
int svc_fit_get(fit_status_t*s){if(!s)return BAND_EINVAL;

    if(!have)return BAND_ENODEV;
*s=last;
return BAND_OK;
}
