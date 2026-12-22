#include "svc_rhythm.h"
#include <string.h>

static int enabled,have;
static rhythm_evt_t last;

static uint16_t prev_ibi;
static uint16_t n_beats,n_jumps;

int svc_rhythm_init(void){enabled=1;
have=0;
prev_ibi=0;
n_beats=0;
n_jumps=0;

    memset(&last,0,sizeof last);
return BAND_OK;
}
int svc_rhythm_enable(bool on){enabled=on;
return BAND_OK;
}
bool svc_rhythm_enabled(void){return enabled!=0;
}
int svc_rhythm_spot_check(uint8_t s){
    if(s<30||s>90)return BAND_EINVAL;

    prev_ibi=0;
n_beats=0;
n_jumps=0;
return BAND_OK;
}
int svc_rhythm_on_beat(const beat_t*b,uint8_t sqi,bool still){
    if(!b)return BAND_EINVAL;
if(!enabled)return BAND_ENODEV;

    if(!still||sqi<50||b->conf<50)return BAND_EAGAIN;

    if(prev_ibi){uint16_t d=b->ibi_ms>prev_ibi?b->ibi_ms-prev_ibi
                                             :prev_ibi-b->ibi_ms;

        if(d*5>prev_ibi)n_jumps++;
} /* >20% successive change */
    prev_ibi=b->ibi_ms;
n_beats++;
return BAND_OK;
}
int svc_rhythm_evaluate(uint64_t t,rhythm_evt_t*out){
    if(n_beats<20)return BAND_EAGAIN;

    rhythm_evt_t e;
e.t_us=t;

    e.irregular=(uint8_t)(n_jumps*4>n_beats);
/* >25% jumps */
    e.conf=(uint8_t)(n_beats>100?100:n_beats);

    if(out)*out=e;

    n_beats=0;
n_jumps=0;
prev_ibi=0;

    last=e;
have=1;

    if(e.irregular)return evt_pub(CHAN_RHYTHM,&e);

    return BAND_OK;
}
int svc_rhythm_get_last(rhythm_evt_t*e){if(!e)return BAND_EINVAL;

    if(!have)return BAND_ENODEV;
*e=last;
return BAND_OK;
}
