#include "svc_notify.h"
#include <string.h>

static int enabled,dnd;
static uint32_t mask,shown,suppressed;

static uint64_t last_shown_us;

int svc_notify_init(void){enabled=1;
dnd=0;
mask=0xFFFFFFFFu;
shown=0;

    suppressed=0;
last_shown_us=0;
return BAND_OK;
}
int svc_notify_enable(bool on){enabled=on;
return BAND_OK;
}
bool svc_notify_enabled(void){return enabled!=0;
}
int svc_notify_set_mask(uint32_t m){mask=m;
return BAND_OK;
}
int svc_notify_set_dnd(bool on){dnd=on;
return BAND_OK;
}
int svc_notify_push(const notif_t*n,uint64_t t){
    if(!n)return BAND_EINVAL;
if(!enabled)return BAND_ENODEV;

    int urgent=n->category==NOTIF_CAT_FALL||n->category==NOTIF_CAT_ALARM;

    if(!urgent){
        if(n->category<32&&!(mask&(1u<<n->category))){
            suppressed++;
return BAND_EPERM;
}
        if(dnd){suppressed++;
return BAND_EPERM;
}
        if(last_shown_us&&t-last_shown_us<5000000ull){
            suppressed++;
return BAND_EAGAIN;
} /* 5 s rate limit */
    }
    last_shown_us=t;
shown++;

    ui_req_t u;
u.t_us=t;
u.type=urgent?UI_WARNING:UI_NOTIFY;
u.led_pattern=0;

    return evt_pub(CHAN_UI,&u);
}
uint32_t svc_notify_shown(void){return shown;
}
uint32_t svc_notify_suppressed(void){return suppressed;
}
