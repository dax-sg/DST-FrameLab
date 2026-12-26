#include "cache.h"
#include <windows.h>
#include <stdlib.h>
#include <string.h>
FlSpatialCache fl_space;
int fl_space_open(FlSpatialCache *c,const void *owner) {
    if(!owner || !c)return 0;
    if(c->owner)return c->owner==owner;
    c->owner=owner;
    if(!c->epoch)c->epoch=1;
    ++c->generation;
    return 1;
}
void fl_space_reserve(FlSpatialCache *c,SjSrvFeCellSnapSlot *s,uint32_t count) {
    if(count<=s->cap || count>SJ_SRV_FE_CELL_SNAP_MAX_ENT)return;
    uint32_t cap=(count+31u)&~31u;
    SjSrvFePackedEnt *p=(SjSrvFePackedEnt*)realloc(s->items,cap*sizeof(*p));
    if(!p)return;
    if(!c->bytes)c->since_ms=GetTickCount64();
    c->bytes+=(cap-s->cap)*sizeof(*p);
    if(c->bytes>c->peak)c->peak=c->bytes;
    s->items=p;
    s->cap=cap;
}
/* Owner thread only, once entity teardown has completed. The large identity
   vectors and optional groups have no ownership. Their cleared headers make
   them unreadable until a full rebuild, without writing several MiB on exit. */
static void retire(FlSpatialCache *c) {
    for(unsigned i=0;i<SJ_SRV_FE_CELL_SNAP_SLOTS;++i)free(c->snaps[i].items);
    memset(c->snaps,0,sizeof(c->snaps));
    c->filled_pairs=0;
    memset(c->registry,0,sizeof(c->registry));
    memset(c->presence,0,sizeof(c->presence));
    memset(c->choices,0,sizeof(c->choices));
    c->repeat.ready=0;
    if(c->repeat.learned)memset(c->repeat.hint,0,sizeof(c->repeat.hint));
    memset(c->versions,0,sizeof(c->versions));
    memset(c->pos_epoch,0,sizeof(c->pos_epoch));
    c->added=c->add_clock=c->rollovers=0;
    c->last_size=0;
    c->released+=c->bytes;
    c->bytes=0;
    c->since_ms=0;
    ++c->epoch;
}
int fl_space_transfer(FlSpatialCache *c,const void *owner) {
    if(!c || !owner || c->owner!=owner)return 0;
    retire(c);
    ++c->generation;
    return 1;
}
int fl_space_close(FlSpatialCache *c,const void *owner) {
    if(!c || !owner || c->owner!=owner)return 0;
    c->owner=NULL;
    retire(c);
    return 1;
}
