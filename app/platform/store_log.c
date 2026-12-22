#include "store_log.h"
#include <string.h>
static uint8_t *flash;
static size_t flash_bytes, sector_bytes, write_off;

static uint32_t next_seq, dropped;

uint16_t band_crc16(const uint8_t *d, size_t n){ uint16_t c=0xFFFF;

    for(size_t i=0;i<n;i++){ c^=(uint16_t)d[i]<<8;

        for(int b=0;b<8;b++) c=(c&0x8000)?(uint16_t)((c<<1)^0x1021):(uint16_t)(c<<1);
}
    return c;
}
static void put16(uint8_t*p,uint16_t v){p[0]=(uint8_t)v;
p[1]=(uint8_t)(v>>8);
}
static void put32(uint8_t*p,uint32_t v){for(int i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));
}
static void put64(uint8_t*p,uint64_t v){for(int i=0;i<8;i++)p[i]=(uint8_t)(v>>(8*i));
}
static uint16_t get16(const uint8_t*p){return (uint16_t)(p[0]|(p[1]<<8));
}
static uint32_t get32(const uint8_t*p){uint32_t v=0;
for(int i=0;i<4;i++)v|=(uint32_t)p[i]<<(8*i);
return v;
}
static uint64_t get64(const uint8_t*p){uint64_t v=0;
for(int i=0;i<8;i++)v|=(uint64_t)p[i]<<(8*i);
return v;
}
int store_log_decode(const uint8_t *buf, size_t len, rec_hdr_t *hdr, const uint8_t **payload){
    if(!buf||len<REC_HDR_LEN+2) return BAND_EINVAL;

    rec_hdr_t h;
h.type=buf[0];
h.ver=buf[1];
h.len=get16(buf+2);

    h.seq=get32(buf+4);
h.utc_s=get32(buf+8);

    if(h.type==0xFF||h.type==0) return BAND_ENODEV;

    size_t total=(size_t)REC_HDR_LEN+h.len+2;

    if(len<total) return BAND_EINVAL;

    if(band_crc16(buf,REC_HDR_LEN+h.len)!=get16(buf+REC_HDR_LEN+h.len)) return BAND_EIO;

    if(hdr)*hdr=h;
if(payload)*payload=buf+REC_HDR_LEN;

    return (int)total;
}
/* Walk valid records in physical (== seq) order starting at oldest sector.
 * cb returns nonzero to stop. Returns count visited. */
typedef int (*walk_cb)(size_t off, const rec_hdr_t *h, size_t total, void *ctx);

static size_t sector_of(size_t off){ return off/sector_bytes;
}
static int scan_sector(size_t sec, walk_cb cb, void *ctx, int *stop){
    size_t off=sec*sector_bytes, end=off+sector_bytes;
int cnt=0;

    while(off+REC_HDR_LEN+2<=end){
        if(flash[off]==0xFF) break;
/* erased tail */
        rec_hdr_t h;
int t=store_log_decode(flash+off,end-off,&h,NULL);

        if(t<0) break;
/* torn/corrupt: truncate sector here (plan 23.4) */
        cnt++;
if(cb&&cb(off,&h,(size_t)t,ctx)){ *stop=1;
break;
}
        off+=(size_t)t;

    }
    return cnt;
}
struct range_ctx{ uint32_t oldest,newest;
size_t newest_end;
int any;
};

static int range_cb(size_t off,const rec_hdr_t*h,size_t total,void*ctx){
    struct range_ctx*r=ctx;

    if(!r->any||h->seq<r->oldest)r->oldest=h->seq;

    if(!r->any||h->seq>=r->newest){r->newest=h->seq;
r->newest_end=off+total;
}
    r->any=1;
return 0;
}
static void rescan(struct range_ctx *r){
    memset(r,0,sizeof *r);
int stop=0;

    for(size_t s=0;s<flash_bytes/sector_bytes&&!stop;s++) scan_sector(s,range_cb,r,&stop);
}
int store_log_init(uint8_t *f, size_t bytes, size_t sector){
    if(!f||sector<64||bytes<2*sector||bytes%sector) return BAND_EINVAL;

    flash=f;
flash_bytes=bytes;
sector_bytes=sector;
dropped=0;

    struct range_ctx r;
rescan(&r);

    next_seq=r.any?r.newest+1:1;

    write_off=r.any?r.newest_end:0;

    /* if newest sector tail is torn (non-erased garbage), skip to next sector */
    if(r.any && write_off<flash_bytes && flash[write_off]!=0xFF)
        write_off=(sector_of(write_off)+1)*sector_bytes%flash_bytes;

    return BAND_OK;
}
int store_log_format(void){ if(!flash)return BAND_ENODEV;

    memset(flash,0xFF,flash_bytes);
write_off=0;
next_seq=1;
dropped=0;
return BAND_OK;
}
int store_log_append(uint8_t type,uint8_t ver,const void*payload,uint16_t len,
                     uint32_t utc_s,uint32_t*seq_out){
    if(!flash) return BAND_ENODEV;

    if(!type||type==0xFF||(len&&!payload)) return BAND_EINVAL;

    size_t total=(size_t)REC_HDR_LEN+len+2;

    if(total>sector_bytes) return BAND_EINVAL;

    size_t sec_end=(sector_of(write_off)+1)*sector_bytes;

    if(write_off+total>sec_end){ /* move to next sector, erasing it (NOR) */
        size_t ns=(sector_of(write_off)+1)%(flash_bytes/sector_bytes);

        struct range_ctx before;
rescan(&before);

        memset(flash+ns*sector_bytes,0xFF,sector_bytes);

        write_off=ns*sector_bytes;

        if(before.any){ struct range_ctx after;
rescan(&after);

            if(after.any&&after.oldest>before.oldest)
                dropped+=after.oldest-before.oldest;
}
    }
    uint8_t *p=flash+write_off;

    p[0]=type;
p[1]=ver;
put16(p+2,len);
put32(p+4,next_seq);
put32(p+8,utc_s);

    if(len) memcpy(p+REC_HDR_LEN,payload,len);

    put16(p+REC_HDR_LEN+len,band_crc16(p,REC_HDR_LEN+len));

    write_off+=total;

    if(seq_out)*seq_out=next_seq;

    next_seq++;
return BAND_OK;
}
int store_log_append_minute(const minute_stats_t*m,uint8_t pi,uint8_t fit,
                            uint8_t prox,uint32_t*seq_out){
    if(!m) return BAND_EINVAL;

    uint8_t p[REC_MINUTE_PAYLOAD_LEN];

    p[0]=m->hr_avg;
p[1]=m->hr_min;
p[2]=m->hr_max;
p[3]=m->sqi;

    put16(p+4,m->steps);
p[6]=(uint8_t)m->cls;
put16(p+7,m->kcal_x10);

    p[9]=m->wear_pct;
put16(p+10,m->rmssd_ms);
p[12]=m->spo2;

    put16(p+13,m->resp_x10);
p[15]=m->batt;
p[16]=pi;
p[17]=fit;
p[18]=prox;

    return store_log_append(REC_MINUTE_STATS,2,p,sizeof p,m->utc_s,seq_out);
}
int store_log_decode_minute(const uint8_t*p,uint16_t len,minute_stats_t*m,
                            uint8_t*pi,uint8_t*fit,uint8_t*prox){
    if(!p||!m||len<16) return BAND_EINVAL;

    memset(m,0,sizeof *m);

    m->hr_avg=p[0];
m->hr_min=p[1];
m->hr_max=p[2];
m->sqi=p[3];

    m->steps=get16(p+4);
m->cls=(act_class_t)p[6];
m->kcal_x10=get16(p+7);

    m->wear_pct=p[9];
m->rmssd_ms=get16(p+10);
m->spo2=p[12];

    m->resp_x10=get16(p+13);
m->batt=p[15];

    if(pi)*pi=len>16?p[16]:0;
if(fit)*fit=len>17?p[17]:0;
if(prox)*prox=len>18?p[18]:0;

    return BAND_OK;
}
int store_log_append_event(const event_rec_t*e,uint32_t utc,uint32_t*seq_out){
    if(!e) return BAND_EINVAL;
uint8_t p[REC_EVENT_PAYLOAD_LEN];

    put16(p,e->code);
put32(p+2,e->arg);
put64(p+6,e->t_us);

    return store_log_append(REC_EVENT,1,p,sizeof p,utc,seq_out);
}
int store_log_decode_event(const uint8_t*p,uint16_t len,event_rec_t*e){
    if(!p||!e||len<REC_EVENT_PAYLOAD_LEN) return BAND_EINVAL;

    e->code=get16(p);
e->arg=get32(p+2);
e->t_us=get64(p+6);
return BAND_OK;
}
int store_log_append_gap(const gap_rec_t*g,uint32_t utc,uint32_t*seq_out){
    if(!g) return BAND_EINVAL;
uint8_t p[REC_GAP_PAYLOAD_LEN];

    put32(p,g->from_seq);
put32(p+4,g->to_seq);
put32(p+8,g->dropped);
p[12]=g->reason;

    return store_log_append(REC_GAP,1,p,sizeof p,utc,seq_out);
}
int store_log_decode_gap(const uint8_t*p,uint16_t len,gap_rec_t*g){
    if(!p||!g||len<REC_GAP_PAYLOAD_LEN) return BAND_EINVAL;

    g->from_seq=get32(p);
g->to_seq=get32(p+4);
g->dropped=get32(p+8);

    g->reason=p[12];
return BAND_OK;
}
struct read_ctx{ uint32_t from;
uint8_t*buf;
size_t max,used;
uint32_t last;
};

static int read_cb(size_t off,const rec_hdr_t*h,size_t total,void*ctx){
    struct read_ctx*r=ctx;

    if(h->seq<r->from) return 0;

    if(r->used+total>r->max) return 1;

    memcpy(r->buf+r->used,flash+off,total);
r->used+=total;
r->last=h->seq;

    return 0;
}
int store_log_read(uint32_t from_seq,uint8_t*buf,size_t max,size_t*out_len,
                   uint32_t*last_seq){
    if(!flash) return BAND_ENODEV;

    if(!buf&&max) return BAND_EINVAL;

    struct range_ctx rg;
rescan(&rg);

    struct read_ctx r;
r.from=from_seq;
r.buf=buf;
r.max=max;
r.used=0;
r.last=0;

    if(rg.any){
        /* physical order from oldest record's sector, wrapping, is seq order */
        size_t start_sec=0;
/* find sector holding oldest */
        for(size_t s=0;s<flash_bytes/sector_bytes;s++){
            struct range_ctx one;
memset(&one,0,sizeof one);
int stop=0;

            scan_sector(s,range_cb,&one,&stop);

            if(one.any&&one.oldest==rg.oldest){ start_sec=s;
break;
} }
        size_t nsec=flash_bytes/sector_bytes;

        for(size_t i=0;i<nsec;i++){ int stop=0;

            scan_sector((start_sec+i)%nsec,read_cb,&r,&stop);
if(stop)break;
}
    }
    if(out_len)*out_len=r.used;
if(last_seq)*last_seq=r.last;

    return BAND_OK;
}
struct maxseq_ctx{ uint32_t max;
int any;
};

static int maxseq_cb(size_t off,const rec_hdr_t*h,size_t t,void*ctx){
    (void)off;
(void)t;
struct maxseq_ctx*m=ctx;

    if(!m->any||h->seq>m->max)m->max=h->seq;
m->any=1;
return 0;
}
int store_log_erase_upto(uint32_t seq){
    if(!flash) return BAND_ENODEV;

    for(size_t s=0;s<flash_bytes/sector_bytes;s++){
        if(s==sector_of(write_off%flash_bytes)) continue;
/* never erase head */
        struct maxseq_ctx m;
memset(&m,0,sizeof m);
int stop=0;

        scan_sector(s,maxseq_cb,&m,&stop);

        if(m.any&&m.max<=seq) memset(flash+s*sector_bytes,0xFF,sector_bytes);
}
    return BAND_OK;
}
int store_log_range(uint32_t*oldest,uint32_t*newest){
    if(!flash) return BAND_ENODEV;

    struct range_ctx r;
rescan(&r);

    if(oldest)*oldest=r.any?r.oldest:0;

    if(newest)*newest=r.any?r.newest:0;

    return BAND_OK;
}
size_t store_log_free_bytes(void){
    if(!flash) return 0;

    size_t sec_end=(sector_of(write_off)+1)*sector_bytes;

    return (sec_end-write_off)+(flash_bytes-sector_bytes);
/* head tail + erasable */
}
uint32_t store_log_dropped(void){ return dropped;
}
