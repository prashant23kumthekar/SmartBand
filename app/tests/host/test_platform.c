/* Host tests: platform + services + application (plan 21.2/23/25/26/33/35/37).
 * Build via app/tests/host/Makefile target test_platform. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#include "store_log.h"
#include "store_cfg.h"
#include "store_cal.h"
#include "sec_keys.h"
#include "pwr_mgr.h"
#include "time_sync.h"
#include "sensor_hub.h"
#include "ble_core.h"
#include "ble_hrs.h"
#include "ble_band_svc.h"
#include "ble_dfu.h"
#include "fault_handler.h"
#include "factory_test.h"
#include "svc_wear.h"
#include "svc_hr.h"
#include "svc_hrv.h"
#include "svc_activity.h"
#include "svc_stats.h"
#include "band_fsm.h"
#include "meas_scheduler.h"
#include "ui_feedback.h"
#include "app_main.h"

static int hr_seen; static uint16_t hr_last_x10;
static void on_hr(band_chan_t ch,const void*m,void*ctx){
    (void)ch;(void)ctx; const hr_result_t*r=m;
    hr_seen++; hr_last_x10=r->hr_x10; }
static int wear_seen; static wear_state_t wear_last;
static void on_wear(band_chan_t ch,const void*m,void*ctx){
    (void)ch;(void)ctx; const wear_evt_t*e=m;
    wear_seen++; wear_last=e->state; }

static void test_evt_bus(void){
    assert(evt_bus_init()==0);
    assert(evt_chan_msg_size(CHAN_PPG)==sizeof(ppg_batch_t));
    assert(evt_chan_msg_size(CHAN_LIGHT)==sizeof(light_hourly_t));
    assert(strcmp(evt_chan_name(CHAN_PROX),"chan_prox")==0);
    assert(evt_sub(CHAN_HR,on_hr,NULL)==0);
    assert(evt_sub(CHAN_HR,on_hr,NULL)==0); /* idempotent */
    assert(evt_sub_count(CHAN_HR)==1);
    hr_result_t r; memset(&r,0,sizeof r);
    r.t_us=1000;r.hr_x10=720;r.sqi=90;r.valid=1;
    assert(evt_pub(CHAN_HR,&r)==0);
    assert(hr_seen==1&&hr_last_x10==720);
    assert(evt_pub_len(CHAN_HR,&r,3)==BAND_EINVAL); /* size checked */
    assert(evt_pub((band_chan_t)99,&r)==BAND_EINVAL);
    assert(evt_unsub(CHAN_HR,on_hr,NULL)==0);
    assert(evt_pub(CHAN_HR,&r)==0&&hr_seen==1);
    printf("evt_bus ok\n"); }

static uint8_t flash_buf[512]; /* 2 sectors x 256 */
static void test_store(void){
    memset(flash_buf,0xFF,sizeof flash_buf);
    assert(store_log_init(flash_buf,sizeof flash_buf,256)==0);
    minute_stats_t m; memset(&m,0,sizeof m);
    m.utc_s=1700000000;m.hr_avg=72;m.hr_min=60;m.hr_max=90;m.sqi=88;
    m.steps=120;m.cls=ACT_WALK;m.kcal_x10=48;m.wear_pct=100;
    m.rmssd_ms=42;m.spo2=98;m.resp_x10=140;m.batt=80;
    uint32_t seq=0;
    assert(store_log_append_minute(&m,12,2,100,&seq)==0&&seq==1);
    event_rec_t ev;ev.code=7;ev.arg=123;ev.t_us=999;
    assert(store_log_append_event(&ev,m.utc_s,&seq)==0&&seq==2);
    gap_rec_t g;g.from_seq=3;g.to_seq=5;g.dropped=3;
    g.reason=GAP_REASON_FIFO_OVF;
    assert(store_log_append_gap(&g,m.utc_s,&seq)==0&&seq==3);
    uint8_t buf[512]; size_t len=0; uint32_t last=0;
    assert(store_log_read(1,buf,sizeof buf,&len,&last)==0);
    assert(last==3&&len==(12+19+2)+(12+14+2)+(12+13+2));
    rec_hdr_t h; const uint8_t*p=NULL;
    int used=store_log_decode(buf,len,&h,&p);
    assert(used==33&&h.type==REC_MINUTE_STATS&&h.ver==2&&h.seq==1);
    minute_stats_t d; uint8_t pi,fit,prox;
    assert(store_log_decode_minute(p,h.len,&d,&pi,&fit,&prox)==0);
    assert(d.hr_avg==72&&d.steps==120&&d.cls==ACT_WALK&&d.rmssd_ms==42);
    assert(pi==12&&fit==2&&prox==100);
    used=store_log_decode(buf+33,len-33,&h,&p);
    assert(used==28&&h.type==REC_EVENT);
    event_rec_t de; assert(store_log_decode_event(p,h.len,&de)==0);
    assert(de.code==7&&de.arg==123&&de.t_us==999);
    /* CRC corruption is detected */
    buf[20]^=0xFF;
    assert(store_log_decode(buf,len,&h,&p)==BAND_EIO);
    buf[20]^=0xFF;
    /* ring wrap: 33 B records, 7/sector; append past capacity */
    for(int i=0;i<20;i++)
        assert(store_log_append_minute(&m,0,0,0,&seq)==0);
    uint32_t oldest=0,newest=0;
    assert(store_log_range(&oldest,&newest)==0);
    assert(newest==23&&oldest>1);          /* oldest sector dropped */
    assert(store_log_dropped()>0);
    assert(store_log_read(oldest,buf,sizeof buf,&len,&last)==0);
    assert(last==newest);
    /* every record in the read-back decodes and seqs are consecutive */
    size_t off=0; uint32_t expect=oldest;
    while(off<len){ int u=store_log_decode(buf+off,len-off,&h,&p);
        assert(u>0&&h.seq==expect); expect++; off+=(size_t)u; }
    assert(expect==newest+1);
    /* re-init rescans and resumes seq */
    assert(store_log_init(flash_buf,sizeof flash_buf,256)==0);
    assert(store_log_append_event(&ev,m.utc_s,&seq)==0&&seq==newest+1);
    /* erase_upto frees acknowledged sectors */
    assert(store_log_erase_upto(newest)==0);
    printf("store_log ok (oldest=%u newest=%u dropped=%u)\n",
           oldest,newest,store_log_dropped()); }

static void test_cfg_cal_keys(void){
    static uint8_t cfgbuf[2048],calbuf[1024];
    memset(cfgbuf,0xFF,sizeof cfgbuf);memset(calbuf,0xFF,sizeof calbuf);
    assert(store_cfg_init(cfgbuf,sizeof cfgbuf)==0);
    assert(store_cfg_get()->goals.steps==8000);
    band_cfg_t c=*store_cfg_get(); c.goals.steps=10000;
    assert(store_cfg_update(&c)==0);
    assert(store_cfg_init(cfgbuf,sizeof cfgbuf)==0); /* persisted */
    assert(store_cfg_get()->goals.steps==10000);
    c.haptic_pct=200; assert(store_cfg_update(&c)==BAND_EINVAL);
    assert(sec_keys_init()==0);
    uint8_t key[16]; for(int i=0;i<16;i++)key[i]=(uint8_t)(i+1);
    assert(sec_keys_provision(SEC_SLOT_OOB,key,16)==0);
    assert(sec_keys_verify(SEC_SLOT_OOB,key,16)==0);
    key[0]^=1; assert(sec_keys_verify(SEC_SLOT_OOB,key,16)==BAND_EPERM);
    key[0]^=1;
    assert(store_cal_init(calbuf,sizeof calbuf)==0);
    cal_data_t cal; memset(&cal,0,sizeof cal);
    memcpy(cal.serial,"SB0001",7);cal.hw_rev=2;
    cal.spo2_a=110.0f;cal.spo2_b=-25.0f;cal.spo2_c=0.0f;
    cal.prox_thresh=8;cal.pilot_pa=0x10;
    assert(store_cal_write_factory(&cal,key)==0);
    cal_data_t got; assert(store_cal_get(&got)==0);
    assert(strcmp(got.serial,"SB0001")==0&&got.spo2_a==110.0f);
    uint8_t bad[16]={0};
    assert(store_cal_write_factory(&cal,bad)==BAND_EPERM); /* rewrite locked */
    printf("cfg/cal/keys ok\n"); }

static void test_pwr_time(void){
    assert(pwr_init()==0);
    assert(pwr_update(50,false,250,0)==0&&pwr_state()==PWR_NORMAL);
    assert(pwr_update(10,false,250,0)==0&&pwr_state()==PWR_LOW);
    assert(pwr_update(11,false,250,0)==0&&pwr_state()==PWR_LOW); /* hyst */
    assert(pwr_update(13,false,250,0)==0&&pwr_state()==PWR_NORMAL);
    assert(pwr_update(5,false,250,0)==0&&pwr_state()==PWR_CRITICAL);
    assert(pwr_profile_hint()==PROF_LOW_BATT);
    assert(pwr_led_cap_ma(PWR_LED_GREEN)==4);
    assert(pwr_update(5,true,250,0)==0&&pwr_state()==PWR_CHARGING);
    assert(time_sync_init()==0);
    assert(time_set_utc(1700000000,330,1000000)==0);
    assert(time_utc_now_at(1000000+60000000ull)==1700000060);
    uint8_t h,mi,s;
    assert(time_local_hms_at(1000000,&h,&mi,&s)==0);
    /* second sync 1 h later, RTC 2 s slow -> +~556ppm clamped to 500 */
    assert(time_set_utc(1700000000+3602,330,1000000+3600000000ull)==0);
    assert(time_drift_ppm()==500);
    printf("pwr/time ok\n"); }

static void test_sensor_hub(void){
    assert(sensor_hub_init()==0);
    const sensor_profile_cfg_t*cfg=sensor_hub_profile_cfg(PROF_P3_SLEEP);
    assert(cfg&&cfg->sps==50&&cfg->n_exp==3&&cfg->exp[1]==EXP_RED);
    assert(sensor_hub_apply_profile(PROF_P1_IDLE)==0);
    /* fs estimator: 50 frames per 1.0 s at nominal 50 Hz */
    assert(sensor_hub_fs_update(1000000,50,50)==0);
    assert(sensor_hub_fs_update(2000000,50,50)==0);
    assert(sensor_hub_fs_est_x100()==5000);
    ppg_frame_t f; memset(&f,0,sizeof f);
    for(int i=0;i<72;i++){f.t_us=(uint64_t)i*20000;f.pd1[0]=100000;
        assert(sensor_hub_push_frame(&f,0)==0);}
    sensor_hub_stats_t st; assert(sensor_hub_get_stats(&st)==0);
    assert(st.ppg_batches==1); /* auto-flush at 72 */
    printf("sensor_hub ok\n"); }

static void test_scheduler_fsm(void){
    meas_inputs_t in; memset(&in,0,sizeof in);
    in.wear=WEAR_OFF;in.soc_pct=80;
    assert(meas_select_profile(&in)==PROF_P0_OFF_WRIST);
    in.wear=WEAR_ON;in.act=ACT_STILL;
    assert(meas_select_profile(&in)==PROF_P1_IDLE);
    in.act=ACT_RUN;
    assert(meas_select_profile(&in)==PROF_P2_ACTIVE);
    in.act=ACT_STILL;in.sleep=SLEEP_DEEP;
    assert(meas_select_profile(&in)==PROF_P3_SLEEP);
    in.sleep=SLEEP_AWAKE;in.spot_req=true;
    assert(meas_select_profile(&in)==PROF_P4_SPOT_SPO2);
    in.spot_req=false;in.soc_pct=5;
    assert(meas_select_profile(&in)==PROF_LOW_BATT);
    in.soc_pct=80;in.dfu_req=true;
    assert(meas_select_profile(&in)==PROF_DFU);
    in.dfu_req=false;in.wear=WEAR_OFF;in.spot_req=true;
    assert(meas_select_profile(&in)==PROF_P0_OFF_WRIST); /* no spot off-wrist */
    assert(meas_p1_window_s(90,false)==30);
    assert(meas_p1_window_s(20,false)==60);
    assert(meas_p1_window_s(90,true)==0);
    assert(meas_p3_spo2_spot_due(80,300)&&!meas_p3_spo2_spot_due(20,300));
    /* FSM transitions */
    assert(meas_scheduler_init()==0);
    assert(band_fsm_init()==0);
    assert(band_fsm_state()==ST_OFF_WRIST);
    assert(band_fsm_post(EV_WEAR_ON,0)==0);
    assert(band_fsm_state()==ST_WORN_IDLE);
    assert(meas_get_profile()==PROF_P1_IDLE);
    assert(band_fsm_post(EV_MOTION_SUSTAINED,0)==0);
    assert(band_fsm_state()==ST_ACTIVE&&meas_get_profile()==PROF_P2_ACTIVE);
    assert(band_fsm_post(EV_STILL_5MIN,0)==0);
    assert(band_fsm_state()==ST_WORN_IDLE);
    assert(band_fsm_post(EV_SLEEP_ON,0)==0);
    assert(band_fsm_state()==ST_SLEEP&&meas_get_profile()==PROF_P3_SLEEP);
    assert(band_fsm_post(EV_WEAR_OFF,0)==0);
    assert(band_fsm_state()==ST_OFF_WRIST);
    assert(band_fsm_post(EV_DFU_REQ,0)==BAND_EPERM); /* gate closed */
    assert(band_fsm_set_dfu_allowed(true)==0);
    assert(band_fsm_post(EV_DFU_REQ,0)==0&&band_fsm_state()==ST_DFU);
    assert(meas_get_profile()==PROF_DFU);
    assert(band_fsm_post(EV_DFU_DONE,0)==0);
    assert(band_fsm_post(EV_BATT_CRIT,0)==0);
    assert(band_fsm_state()==ST_LOW_BATT);
    assert(band_fsm_post(EV_CHARGER_ON,0)==0);
    assert(band_fsm_state()==ST_CHARGING);
    assert(band_fsm_post(EV_CHARGER_OFF,0)==0);
    assert(band_fsm_state()==ST_OFF_WRIST);
    printf("scheduler/fsm ok\n"); }

static void test_stats_hrv_wear(void){
    assert(evt_bus_init()==0);
    assert(svc_wear_init()==0);
    assert(svc_hr_init()==0);
    assert(svc_hrv_init()==0);
    assert(svc_activity_init()==0);
    assert(svc_stats_init()==0);
    assert(evt_sub(CHAN_WEAR,on_wear,NULL)==0);
    wear_seen=0;
    for(int i=0;i<3;i++)
        assert(svc_wear_on_probe((uint64_t)i*1000000,true,100000,100)==0);
    assert(svc_wear_get()==WEAR_ON&&wear_seen==1&&wear_last==WEAR_ON);
    /* HR through svc_hr -> chan_hr -> svc_stats aggregation */
    for(int i=0;i<60;i++){ hr_result_t r;memset(&r,0,sizeof r);
        r.t_us=(uint64_t)i*1000000;r.hr_x10=(uint16_t)(600+i*10);
        r.sqi=90;r.valid=1; assert(svc_hr_on_result(&r)==0); }
    activity_t a;memset(&a,0,sizeof a);
    a.cls=ACT_WALK;a.steps_delta=100;a.cadence_spm=100;
    assert(svc_stats_on_activity(&a)==0);
    spo2_result_t sp;memset(&sp,0,sizeof sp);sp.spo2=97;sp.quality=90;
    assert(svc_stats_on_spo2(&sp)==0);
    minute_stats_t m;
    assert(svc_stats_flush(1700000060,&m)==0);
    assert(m.hr_min==60&&m.hr_max==119);
    assert(m.hr_avg>=89&&m.hr_avg<=90);
    assert(m.steps==100&&m.spo2==97&&m.wear_pct==100&&m.sqi==90);
    assert(m.kcal_x10>=40);
    /* HRV: constant 800 ms IBI -> RMSSD 0, mean HR 75 */
    for(int i=0;i<40;i++){beat_t b;b.t_us=(uint64_t)i*800000;
        b.ibi_ms=800;b.conf=90;assert(svc_hrv_on_beat(&b)==0);}
    hrv_window_t w;
    assert(svc_hrv_compute(40000000,&w)==0);
    assert(w.rmssd_ms==0&&w.sdnn_ms==0&&w.mean_hr==75&&w.valid_pct==100);
    /* activity step wrap */
    assert(svc_activity_on_steps(0,65530,ACT_WALK)==0);
    assert(svc_activity_on_steps(1000000,10,ACT_WALK)==0);
    activity_t ga;assert(svc_activity_get(&ga)==0);
    assert(ga.steps_delta==16);
    printf("stats/hrv/wear ok\n"); }

static int echo_cmd(const uint8_t*req,size_t len,uint8_t*rsp,size_t*rsp_len){
    if(len>*rsp_len)return BAND_ENOMEM;
    memcpy(rsp,req,len);*rsp_len=len;return BAND_OK; }

static void test_ble(void){
    uint8_t buf[64]; uint16_t rr[2]={1024,512};
    int n=ble_hrs_encode(buf,sizeof buf,72,rr,2,true);
    assert(n==1+1+4);
    assert(buf[0]==(0x04|0x10)&&buf[1]==72);
    uint16_t hr=0,rr_out[4];uint8_t n_rr=0;bool contact=false;
    assert(ble_hrs_decode(buf,(size_t)n,&hr,rr_out,4,&n_rr,&contact)==0);
    assert(hr==72&&n_rr==2&&rr_out[0]==1024&&rr_out[1]==512&&contact);
    n=ble_hrs_encode(buf,sizeof buf,300,NULL,0,false);
    assert(n==3&&(buf[0]&1)&&buf[1]==44&&buf[2]==1);
    /* GATT table */
    assert(ble_core_init()==0);
    size_t nsvc=0; const gatt_service_t*t=ble_core_gatt_table(&nsvc);
    assert(nsvc==7&&strcmp(t[0].uuid,"0x180D")==0);
    assert(strcmp(t[5].uuid,BAND_SVC_UUID)==0&&t[5].n_chars==6);
    /* CMD dispatch */
    assert(ble_band_svc_init()==0);
    assert(ble_band_svc_register_cmd(OP_GET_INFO,echo_cmd)==0);
    uint8_t frame[4]={OP_GET_INFO,0x42,0xAA,0xBB};
    uint8_t evt[16];size_t evt_len=0;
    assert(ble_band_svc_dispatch(frame,4,evt,sizeof evt,&evt_len)==0);
    assert(evt_len==4&&evt[0]==0x42&&evt[1]==0&&evt[2]==0xAA);
    frame[0]=0x7F;
    assert(ble_band_svc_dispatch(frame,4,evt,sizeof evt,&evt_len)==0);
    assert(evt[1]==1); /* unsupported opcode status */
    /* DFU gate */
    assert(ble_dfu_init()==0);
    assert(ble_dfu_update_gate(80,false,true)==0&&ble_dfu_allowed());
    assert(ble_dfu_update_gate(30,false,true)==0&&!ble_dfu_allowed());
    assert(ble_dfu_update_gate(80,true,true)==0&&!ble_dfu_allowed());
    printf("ble ok\n"); }

static void test_sync(void){
    static uint8_t sflash[8192];
    memset(sflash,0xFF,sizeof sflash);
    assert(store_log_init(sflash,sizeof sflash,4096)==0);
    minute_stats_t m;memset(&m,0,sizeof m);m.utc_s=1700000000;m.hr_avg=70;
    for(int i=0;i<10;i++)assert(store_log_append_minute(&m,0,0,0,NULL)==0);
    ble_sync_t s; assert(ble_sync_begin(&s,1,128)==0);
    uint8_t chunk[256];size_t clen=0;uint32_t acked=0;int chunks=0;
    while(ble_sync_next_chunk(&s,chunk,sizeof chunk,&clen)==0){
        assert(clen>13);
        uint32_t first=chunk[0]|(chunk[1]<<8)|(chunk[2]<<16)|
                       ((uint32_t)chunk[3]<<24);
        uint32_t last=chunk[4]|(chunk[5]<<8)|(chunk[6]<<16)|
                      ((uint32_t)chunk[7]<<24);
        assert(first==acked+1&&last>=first);
        uint16_t crc=chunk[clen-2]|(chunk[clen-1]<<8);
        assert(band_crc16(chunk,clen-2)==crc);
        acked=last;chunks++;
        assert(ble_sync_ack(&s,acked)==0);
        assert(chunks<20); }
    assert(acked==10&&ble_sync_done(&s));
    /* gap ACK forces retransmit from last_good+1 */
    assert(ble_sync_begin(&s,1,128)==0);
    assert(ble_sync_next_chunk(&s,chunk,sizeof chunk,&clen)==0);
    assert(ble_sync_ack(&s,0)==0);
    assert(s.next_seq==1);
    printf("sync ok (%d chunks)\n",chunks); }

static void test_misc_platform(void){
    assert(fault_init()==0);
    assert(fault_register_thread(HB_ACQ,1500,0)==0);
    fault_heartbeat(HB_ACQ,1000000);
    assert(fault_watchdog_feed_ok(2000000));
    assert(!fault_watchdog_feed_ok(3000000));
    assert(fault_stale_mask(3000000)==(1u<<HB_ACQ));
    reset_info_t ri;memset(&ri,0,sizeof ri);
    ri.reason=RESET_WATCHDOG;ri.pc=0x08001234;ri.lr=0x08005678;
    ri.uptime_us=123456789;ri.hb_stale_mask=1;
    uint8_t rec[32];size_t rlen=0;
    assert(fault_record(&ri,rec,sizeof rec,&rlen)==0);
    reset_info_t rd;assert(fault_decode_record(rec,rlen,&rd)==0);
    assert(rd.pc==ri.pc&&rd.uptime_us==ri.uptime_us);
    assert(factory_test_init()==0);
    ft_result_t res[FT_COUNT];size_t n=0;uint32_t pass=0,fail=0;
    assert(factory_test_run_all(res,FT_COUNT,&n,&pass,&fail)==0);
    assert(n==FT_COUNT&&pass==0&&fail==0); /* unregistered = SKIP */
    assert(!factory_test_all_passed(pass,fail));
    /* UI queue + DND */
    assert(ui_feedback_init()==0);
    ui_req_t u;u.t_us=0;u.led_pattern=0;
    u.type=UI_NOTIFY;assert(ui_request(u)==0);
    u.type=UI_FALL_PROMPT;assert(ui_request(u)==0);
    ui_item_t item;assert(ui_next(&item)==0);
    assert(item.req.type==UI_FALL_PROMPT); /* priority first */
    assert(ui_set_dnd(true)==0);
    u.type=UI_NOTIFY;assert(ui_request(u)==BAND_EPERM);
    u.type=UI_ALARM;assert(ui_request(u)==0);
    printf("misc platform ok\n"); }

static void test_app_boot(void){
    assert(app_main_init()==0);
    assert(app_self_test()==0);
    assert(app_main_start()==0);
    assert(ble_core_adv_mode()==ADV_SLOW);
    printf("app boot ok\n"); }

int main(void){
    test_evt_bus();
    test_store();
    test_cfg_cal_keys();
    test_pwr_time();
    test_sensor_hub();
    test_scheduler_fsm();
    test_stats_hrv_wear();
    test_ble();
    test_sync();
    test_misc_platform();
    test_app_boot();
    printf("test_platform: ALL PASS\n");
    return 0; }
