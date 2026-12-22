#include "ui_feedback.h"
#include <string.h>

static int dnd;
static ui_item_t queue[8];
static size_t n_q;

int ui_feedback_init(void){dnd=0;
n_q=0;
memset(queue,0,sizeof queue);

    return BAND_OK;
}
uint8_t ui_priority_of(const ui_req_t*r){
    if(!r)return 9;

    switch(r->type){
    case UI_FALL_PROMPT:return 1;

    case UI_ALARM:return 2;

    case UI_WARNING:return 3;

    case UI_NOTIFY:return 4;

    case UI_SUCCESS:return 5;

    case UI_TICK:return 6;

    default:return 7;
}}
int ui_set_dnd(bool on){dnd=on;
return BAND_OK;
}
bool ui_dnd(void){return dnd!=0;
}
int ui_request(ui_req_t r){
    if(r.type==UI_NONE)return BAND_EINVAL;

    if(dnd&&r.type!=UI_ALARM&&r.type!=UI_FALL_PROMPT)return BAND_EPERM;

    if(n_q>=8){ /* evict lowest priority if newcomer outranks it */
        size_t worst=0;

        for(size_t i=1;i<n_q;i++)
            if(queue[i].priority>queue[worst].priority)worst=i;

        if(ui_priority_of(&r)>=queue[worst].priority)return BAND_ENOMEM;

        memmove(&queue[worst],&queue[worst+1],
                (n_q-worst-1)*sizeof(ui_item_t));
n_q--;
}
    queue[n_q].req=r;
queue[n_q].priority=ui_priority_of(&r);
n_q++;

    return BAND_OK;
}
int ui_next(ui_item_t*out){
    if(!out)return BAND_EINVAL;
if(!n_q)return BAND_EAGAIN;

    size_t best=0;

    for(size_t i=1;i<n_q;i++)
        if(queue[i].priority<queue[best].priority)best=i;

    *out=queue[best];

    memmove(&queue[best],&queue[best+1],(n_q-best-1)*sizeof(ui_item_t));

    n_q--;
return BAND_OK;
}
size_t ui_queued(void){return n_q;
}
