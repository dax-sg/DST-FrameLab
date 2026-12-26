#include "validate.h"
#include <string.h>

/* This unit owns replay transitions and copied GUID order only. Live
 * reads, layout offsets and bounded tag comparisons live in validate.c. */
static int fl_repeat_equal(const FlRepeatKey *a,const FlRepeatKey *b) {
    return !memcmp(a,b,sizeof(*a));
}
size_t fl_repeat_match(FlRepeat *r,const FlRepeatKey *k,const SjMsvcSpatialCell *begin,
                       const SjMsvcSpatialCell *end,uint32_t *out){
    if(r->ready!=2 || r->key.shape!=k->shape)return 0;
    if(!r->remaining || !fl_repeat_equal(&r->key,k)) {
        r->ready=0;++r->expired;return 0;
    }
    if(!fl_grid_validate(r,k,begin,end)){
        ++r->changed;r->ready=0;return 0;
    }
    /* Copy before allocating a Lua table. A finalizer can query again. */
    memcpy(out,r->order,r->count*sizeof(*out));
    --r->remaining;++r->hits;
    return r->count;
}
/* Prove that every returned GUID belongs to the region being checked.
   Two matching searches alone are insufficient if a native visitor also
   includes a remote object. A bounded collision search fails closed. */
static int fl_covered_order(FlRepeat *r) {
    uint16_t slots[4096]={0};
    for(unsigned i=0;i<r->items;i++){
        uint32_t id=r->data[i].id;
        unsigned h=(id*2654435761u)>>20,probes=0;
        while(slots[h]){
            if(++probes>=32u || r->data[slots[h]-1].id==id)return 0;
            h=(h+1u)&4095u;
        }
        slots[h]=(uint16_t)(i+1);
    }
    uint32_t high=0;
    for(unsigned i=0;i<r->count;i++){
        uint32_t id=r->order[i];
        if(id>high)high=id;
        unsigned h=(id*2654435761u)>>20;
        for(unsigned p=0;;p++){
            if(p==32u || !slots[h])return 0;
            uint16_t index=slots[h]&0x7fffu;
            if(r->data[index-1].id==id){
                if((slots[h]&0x8000u) || r->data[index-1].hidden)return 0;
                slots[h]|=0x8000u;
                break;
            }
            h=(h+1u)&4095u;
        }
    }
    r->max_id=high;
    return 1;
}
void fl_repeat_observe(FlRepeat *r,const FlRepeatKey *k,const SjMsvcSpatialCell *begin,
                       const SjMsvcSpatialCell *end,const uint32_t *ids,size_t n){
    if(!ids || n<FL_REPLAY_MIN || n>FL_REPLAY_MAX || k->nm>4 || k->nc>4 || k->no>4) {
        r->ready=0;++r->limits;return;
    }
    if(r->ready==1 && fl_repeat_equal(&r->key,k) && fl_grid_validate(r,k,begin,end)) {
        if(r->count!=n || memcmp(ids,r->order,n*sizeof(*ids))){
            ++r->disagree;r->ready=0;return;
        }
        if(!fl_covered_order(r)){++r->limits;r->ready=0;return;}
        ++r->learned;r->remaining=FL_REPLAY_BURST;r->ready=2;
        return;
    }
    r->ready=0;
    r->count=(unsigned)n;
    if(!fl_grid_capture(r,k,begin,end)){++r->limits;return;}
    memcpy(&r->key,k,sizeof(*k));
    memcpy(r->order,ids,n*sizeof(*ids));
    r->ready=1;
}
