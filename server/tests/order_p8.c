/* Offline only. A deliberately reversed native tie order distinguishes
   authority from our cell traversal. Not a simulation of DST timing. */
#include "bench144.c"
static unsigned callbacks;
static void *results768[768];
static void fake_init(SjMsvcTagSet *s) {
    memset(s,0,sizeof(*s));s->data=(uint32_t*)s->raw;s->cap=12;
}
static void fake_end(SjMsvcTagSet *s){(void)s;}
static uint8_t fake_has(const SjMsvcTagSet *s,const SjHashedStr *h){
    for(unsigned i=0;i<s->count;i++)if(s->data[i]==h->hash)return 1;
    return 0;
}
static void fake_add(SjMsvcTagSet *s,const SjHashedStr *h){
    if(s->count>=s->cap)abort();
    s->data[s->count++]=h->hash;
}
static void fake_parse(lua_State *L,SjMsvcTagSet *s) {
    int n=sj_srv_fe_parse_tag_tv(L->top-1,s->data,10);
    if(n<0)abort();
    s->count=(unsigned)n;
    --L->top;
}
static void fake_reserve(SjMsvcPtrVec *v,size_t hint){
    (void)hint;v->begin=v->end=results768;v->cap=results768+768;
}
static void fake_free(void *p){if(p!=results768)abort();}
static void fake_find(void *em,const float *q,float r,const SjMsvcTagSet *m,
    const SjMsvcTagSet *x,const SjMsvcTagSet *a,SjMsvcPtrVec *out){
    if(em!=manager || !m || !x || a)abort();
    ++callbacks;
    for(int i=767;i>=0;i--){
        SjMsvcTagSet *t=(SjMsvcTagSet*)(entity[i]+0x150);
        float *pos=(float*)(entity[i]+0x200);
        float dx=q[0]-pos[0],dz=q[2]-pos[2];
        if(entity[i][0x20c] || dx*dx+dz*dz>r*r)continue;
        if(fl_native_match_tags(t->data,t->count,m->data,m->count,
                  x->data,x->count,NULL,0))*out->end++=entity[i];
    }
}
LAB int order_setup(HMODULE h,lua_State *L){
    if(!attach_lab(h,L,"host"))return 0;
    prepare(23,719);
    if(!fl_space_open(&fl_space,L))return 0;
    g_srv_fe_inval_hooks_ok=1;
    g_srv_tagset_ctor=fake_init;g_srv_tagset_dtor=fake_end;
    g_srv_tagset_has=fake_has;g_srv_tagset_add=fake_add;
    g_srv_parse_tags=fake_parse;g_srv_vec_reserve=fake_reserve;
    g_srv_klei_free=fake_free;g_srv_entmgr_find=fake_find;
    *(SjMsvcSpatialCell **)(grid+16)=cells16+1;
    cells16[0].cx=cells16[0].cz=0;
    cells16[0].ents.end=members+768;
    for(int i=0;i<768;i++){
        float *pos=(float*)(entity[i]+0x200);
        pos[0]=pos[2]=1;pos[1]=0;
        SjMsvcTagSet *t=(SjMsvcTagSet*)(entity[i]+0x150);
        t->count=i%4?1:2;
        t->data[0]=sj_srv_string_hash_len("fl8load",7);
        t->data[1]=sj_srv_string_hash_len("fl8omit",7);
        if(t->count==2 && t->data[0]>t->data[1]){
            uint32_t a=t->data[0];t->data[0]=t->data[1];t->data[1]=a;
        }
    }
    return 1;
}
LAB unsigned perturb(unsigned which){
    if(which==1)++*(uint32_t*)(worldsim+0x90);
    if(which==2)entity[767][0x20c]=1;
    if(which==3){
        SjMsvcTagSet *t=(SjMsvcTagSet*)(entity[0]+0x150);
        t->count=1;t->data[0]=sj_srv_string_hash_len("fl8load",7);
        sj_srv_fe_on_remove_tag();
    }
    if(which==4)fl_space_transfer(&fl_space,fl_space.owner);
    if(which==5)g_srv_fe_inval_hooks_ok=0;
#ifdef FL_ORDER_SLOT_HINTS
    if(which==6){
        fl_space_transfer(&fl_space,fl_space.owner);
        g_srv_fe_inval_hooks_ok=1;
    }
    if(which==7)memset(fl_space.repeat.hint,0xff,sizeof(fl_space.repeat.hint));
#endif
    return callbacks;
}
