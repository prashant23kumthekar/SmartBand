#include "evt_bus.h"
#include <string.h>
typedef struct { evt_cb_t cb;
void *ctx;
} sub_t;

static sub_t subs[CHAN_COUNT][EVT_MAX_SUBS_PER_CHAN];

static uint8_t nsub[CHAN_COUNT];

static uint32_t npub[CHAN_COUNT];

static const struct { const char *name;
size_t size;
} chan_info[CHAN_COUNT] = {
    {"chan_ppg",sizeof(ppg_batch_t)},{"chan_imu",sizeof(imu_batch_t)},
    {"chan_imu_evt",sizeof(imu_evt_t)},{"chan_hr",sizeof(hr_result_t)},
    {"chan_beat",sizeof(beat_t)},{"chan_hrv",sizeof(hrv_window_t)},
    {"chan_spo2",sizeof(spo2_result_t)},{"chan_resp",sizeof(resp_result_t)},
    {"chan_wear",sizeof(wear_evt_t)},{"chan_activity",sizeof(activity_t)},
    {"chan_sleep",sizeof(sleep_state_t)},{"chan_gesture",sizeof(gesture_evt_t)},
    {"chan_fall",sizeof(fall_evt_t)},{"chan_power",sizeof(power_evt_t)},
    {"chan_ble",sizeof(ble_state_t)},{"chan_cmd",sizeof(band_cmd_t)},
    {"chan_profile",sizeof(profile_req_t)},{"chan_minute",sizeof(minute_stats_t)},
    {"chan_ui",sizeof(ui_req_t)},{"chan_prox",sizeof(prox_evt_t)},
    {"chan_vascular",sizeof(vascular_summary_t)},{"chan_rhythm",sizeof(rhythm_evt_t)},
    {"chan_breath",sizeof(breath_summary_t)},{"chan_fit",sizeof(fit_status_t)},
    {"chan_light",sizeof(light_hourly_t)},
};

int evt_bus_init(void){ memset(subs,0,sizeof subs);
memset(nsub,0,sizeof nsub);

    memset(npub,0,sizeof npub);
return BAND_OK;
}
static int valid(band_chan_t c){ return c>=0 && c<CHAN_COUNT;
}
int evt_sub(band_chan_t ch, evt_cb_t cb, void *ctx){
    if(!valid(ch)||!cb) return BAND_EINVAL;

    for(int i=0;i<nsub[ch];i++) if(subs[ch][i].cb==cb&&subs[ch][i].ctx==ctx) return BAND_OK;

    if(nsub[ch]>=EVT_MAX_SUBS_PER_CHAN) return BAND_ENOMEM;

    subs[ch][nsub[ch]].cb=cb;
subs[ch][nsub[ch]].ctx=ctx;
nsub[ch]++;
return BAND_OK;
}
int evt_unsub(band_chan_t ch, evt_cb_t cb, void *ctx){
    if(!valid(ch)||!cb) return BAND_EINVAL;

    for(int i=0;i<nsub[ch];i++) if(subs[ch][i].cb==cb&&subs[ch][i].ctx==ctx){
        memmove(&subs[ch][i],&subs[ch][i+1],(size_t)(nsub[ch]-i-1)*sizeof(sub_t));

        nsub[ch]--;
return BAND_OK;
}
    return BAND_ENODEV;
}
int evt_pub_len(band_chan_t ch, const void *msg, size_t len){
    if(!valid(ch)||!msg) return BAND_EINVAL;

    if(len!=chan_info[ch].size) return BAND_EINVAL;

    npub[ch]++;

    /* snapshot count: callbacks may subscribe/unsubscribe during dispatch */
    uint8_t n=nsub[ch];

    for(int i=0;i<n;i++) subs[ch][i].cb(ch,msg,subs[ch][i].ctx);

    return BAND_OK;
}
int evt_pub(band_chan_t ch, const void *msg){
    if(!valid(ch)) return BAND_EINVAL;

    return evt_pub_len(ch,msg,chan_info[ch].size);
}
size_t evt_chan_msg_size(band_chan_t ch){ return valid(ch)?chan_info[ch].size:0;
}
const char *evt_chan_name(band_chan_t ch){ return valid(ch)?chan_info[ch].name:"?";
}
uint32_t evt_pub_count(band_chan_t ch){ return valid(ch)?npub[ch]:0;
}
uint8_t evt_sub_count(band_chan_t ch){ return valid(ch)?nsub[ch]:0;
}
