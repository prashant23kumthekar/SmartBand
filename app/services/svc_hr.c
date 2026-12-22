#include "svc_hr.h"
#include <string.h>

static int enabled, have;
static hr_mode_t mode;
static hr_result_t last;

static uint32_t window_sum;
static uint16_t window_n;

int svc_hr_init(void){enabled=1;
have=0;
mode=HR_MODE_CONTINUOUS;

    window_sum=0;
window_n=0;
memset(&last,0,sizeof last);
return BAND_OK;
}
int svc_hr_enable(bool on){enabled=on;
return BAND_OK;
}
bool svc_hr_enabled(void){return enabled!=0;
}
int svc_hr_set_mode(hr_mode_t m){if(m>HR_MODE_WINDOWED)return BAND_EINVAL;

    mode=m;
window_sum=0;
window_n=0;
return BAND_OK;
}
int svc_hr_on_result(const hr_result_t*r){
    if(!r)return BAND_EINVAL;
if(!enabled)return BAND_ENODEV;

    hr_result_t o=*r;

    if(o.sqi<30||o.hr_x10<300||o.hr_x10>2200) o.valid=0;

    if(mode==HR_MODE_WINDOWED&&o.valid){
        window_sum+=o.hr_x10;
window_n++;

        if(window_n<20) return BAND_EAGAIN;
/* publish 1/window */
        o.hr_x10=(uint16_t)(window_sum/window_n);

        window_sum=0;
window_n=0;
}
    last=o;
have=1;
return evt_pub(CHAN_HR,&o);
}
int svc_hr_get_last(hr_result_t*r){if(!r)return BAND_EINVAL;

    if(!have)return BAND_ENODEV;
*r=last;
return BAND_OK;
}
