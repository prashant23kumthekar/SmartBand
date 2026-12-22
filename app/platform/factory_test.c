#include "factory_test.h"
#include <string.h>
static ft_step_fn fns[FT_COUNT];
static void *ctxs[FT_COUNT];

static const char *names[FT_COUNT]={"i2c_scan","sensor_ids","ppg_dc",
    "imu_selftest","haptic","led","flash","battery","ble_rf","write_cal"};

int factory_test_init(void){ memset(fns,0,sizeof fns);

    memset(ctxs,0,sizeof ctxs);
return BAND_OK;
}
int factory_test_register(ft_id_t id,ft_step_fn fn,void*ctx){
    if(id>=FT_COUNT||!fn) return BAND_EINVAL;

    fns[id]=fn;
ctxs[id]=ctx;
return BAND_OK;
}
int factory_test_run(ft_id_t id,ft_result_t*r){
    if(id>=FT_COUNT||!r) return BAND_EINVAL;

    r->id=id;
r->value=0;

    if(!fns[id]){ r->status=FT_SKIP;
return BAND_OK;
}
    int rc=fns[id](id,&r->value,ctxs[id]);

    r->status=(rc==BAND_OK)?FT_PASS:FT_FAIL;

    return BAND_OK;
}
int factory_test_run_all(ft_result_t*res,size_t cap,size_t*n,
                         uint32_t*pass,uint32_t*fail){
    if(!res||cap<FT_COUNT) return BAND_EINVAL;

    uint32_t p=0,f=0;

    for(int i=0;i<FT_COUNT;i++){ factory_test_run((ft_id_t)i,&res[i]);

        if(res[i].status==FT_PASS)p|=1u<<i;

        else if(res[i].status==FT_FAIL)f|=1u<<i;
}
    if(n)*n=FT_COUNT;
if(pass)*pass=p;
if(fail)*fail=f;

    return BAND_OK;
}
const char *factory_test_name(ft_id_t id){
    return id<FT_COUNT?names[id]:"?";
}
bool factory_test_all_passed(uint32_t pass,uint32_t fail){
    return fail==0&&pass==((1u<<FT_COUNT)-1u);
}
