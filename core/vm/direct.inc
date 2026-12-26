static int fl_map_direct(void) {
    int count=0;
    memset(fl_map,0,sizeof(fl_map));
    for(unsigned j=1;j<sizeof(fl_method)/sizeof(fl_method[0]);j++) {
        unsigned idx=fl_method[j].cls;
        const char *name=fl_method[j].name;
        /* Upstream excludes SetParent because it can reenter the VM. Use Opt 13. */
        if(idx==SJ_WIN64_LUNA_ENTITY && !strcmp(name,"SetParent")) continue;
        uintptr_t start=g_srv_rvas->luna[idx].reg_table_rva;
        if(!start) continue;
        uintptr_t r=sj_win64_find_luna_reg_rva(g_srv_base,start,name);
        if(!r || !fl_reg_valid(idx,g_srv_base+r)) continue;
        size_t k=(r-start)/sizeof(SjLunaReg);
        if(k>=1024 || fl_map[idx][k]) continue;
        fl_map[idx][k]=(uint16_t)j;
        count++;
    }
    return count;
}
static inline int fl_number(cTValue *v) {return tvisnum(v) && isfinite(numV(v));}
static inline int fl_i32(cTValue *v) {return fl_number(v) && numV(v)>=-2147483648. && numV(v)<=2147483647.;}
static inline int fl_text(cTValue *v) {
    return tvisstr(v) && !memchr(strVdata(v),0,strV(v)->len);
}
static inline int fl_try_direct(lua_State *L,int idx,uintptr_t reg_rva,void *obj) {
    unsigned k=(unsigned)((reg_rva-g_srv_rvas->luna[idx].reg_table_rva)/sizeof(SjLunaReg));
    if(k>=1024) return -1;
    unsigned id=fl_map[idx][k];
    if(!id) return -1;
    TValue *b=L->base;
    int n=(int)(L->top-b);
    double out[3]={0.,0.,0.};
#if !FL_ROLE_CLIENT
    uint32_t tag_hash;
#endif /* FL_ROLE_CLIENT */
    int result;
    switch(id) {
#include "calls/entity.inc"
#include "calls/transform.inc"
#include "calls/physics.inc"
#include "calls/animation.inc"
#include "calls/network_map.inc"
#include "calls/lighting.inc"
#include "calls/netvars.inc"
#include "calls/extended.inc"
#include "calls/extended_links.inc"
      default: return -1;
    }
}
