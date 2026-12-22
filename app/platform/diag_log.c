#include "diag_log.h"
#include <string.h>
static diag_blob_t blob;

int diag_init(void){ memset(&blob,0,sizeof blob);
return BAND_OK;
}
void diag_inc(diag_id_t id){ diag_add(id,1);
}
void diag_add(diag_id_t id,uint32_t n){ if(id<DIAG_MAX) blob.count[id]+=n;
}
uint32_t diag_get(diag_id_t id){ return id<DIAG_MAX?blob.count[id]:0;
}
int diag_snapshot(diag_blob_t*out){ if(!out)return BAND_EINVAL;
*out=blob;

    return BAND_OK;
}
size_t diag_encode(const diag_blob_t*b,uint8_t*out,size_t cap){
    if(!b||!out||cap<sizeof b->count) return 0;

    for(int i=0;i<DIAG_MAX;i++) for(int j=0;j<4;j++)
        out[i*4+j]=(uint8_t)(b->count[i]>>(8*j));

    return sizeof b->count;
}
