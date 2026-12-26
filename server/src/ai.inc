/* FindEntity fast rejection, restricted to known side-effect-free tests.
 * The query and the iterator are still constructed by Lua. Neither the
 * order nor the result table is changed. Stop BEFORE the first candidate
 * that might pass or run unrecognised code; Lua handles that item and all
 * remaining items, even after callback re-entry. No GC pointers retained. */
static uint64_t fl_ai_food,fl_ai_threat,fl_ai_skipped_food,fl_ai_skipped_threat;
static uint64_t fl_ai_guard,fl_ai_end,fl_ai_tail,fl_ai_visible;
enum {
    A_LIST=1,A_ACTOR,A_CAN,A_TEST,A_METHOD,A_ENTITY,A_COMPONENTS,A_EDIBLE,
    A_EATER,A_INDEX,A_EQ,A_LOCK,A_VISIBLE,A_TAG,A_PROPS,A_EATFN,A_TESTFN,
    A_DIET,A_SPITTER,A_CLASS,A_NARGS
};
static inline GCtab *fl_ai_table(GCtab *t,const TValue *key) {
    const TValue *v=fl_tree_field(t,key);
    return v && tvistab(v)?tabV(v):NULL;
}
static inline int fl_ai_same(GCtab *t,const TValue *key,const TValue *want) {
    const TValue *v=fl_tree_field(t,key);
    return v && v->u64==want->u64;
}
/* An ordinary class.lua property reader. CanEat and TestFood must be the
 * class methods, not instance overrides, property callbacks or inherited
 * methods. Reading the diet cannot trigger any script before TestFood. */
static inline int fl_ai_eater(GCtab *actor,const TValue *a) {
    GCtab *comp=fl_ai_table(actor,a+A_COMPONENTS);
    if(!comp || tabref(comp->metatable))return 0;
    GCtab *e=fl_ai_table(comp,a+A_EATER);
    if(!e || fl_tree_field(e,a+A_EATFN) || fl_tree_field(e,a+A_TESTFN))return 0;
    GCtab *mt=tabref(e->metatable);
    if(!mt || fl_tree_field(mt,a+A_LOCK) ||
        !fl_ai_same(mt,a+A_INDEX,a+A_METHOD) ||
        !fl_ai_same(mt,a+A_EATFN,a+A_CAN) ||
        !fl_ai_same(mt,a+A_TESTFN,a+A_TEST))return 0;
    GCtab *props=fl_ai_table(e,a+A_PROPS);
    if(!props || tabref(props->metatable) || fl_tree_field(props,a+A_EATFN) ||
       fl_tree_field(props,a+A_TESTFN))return 0;
    GCtab *diet=fl_ai_table(props,a+A_DIET);
    return diet && !tabref(diet->metatable);
}
/* Use only the currently registered Entity userdata and its exact leaf.
 * A replacement method on the class, a Lua wrapper, a different metatable
 * or a foreign closure with the same name must not be bypassed. */
static inline int fl_ai_leaf(lua_State *L,GCtab *methods,const TValue *name,unsigned id) {
    const TValue *v=fl_tree_field(methods,name);
    if(!v || !tvisfunc(v))return 0;
    const GCfunc *fn=funcV(v);
    const int i=SJ_WIN64_LUNA_ENTITY;
    if(!iscfunc(fn) || (uintptr_t)fn->c.f!=g_srv_base+g_srv_luna[i].thunk_rva ||
       fn->c.nupvalues<1 || !tvislightud(fn->c.upvalue))return 0;
    const SjLunaReg *reg=(const SjLunaReg *)lightudV(G(L),fn->c.upvalue);
    if(!reg || !fl_reg_valid(i,(uintptr_t)reg) || !reg->mfunc)return 0;
    uintptr_t index=((uintptr_t)reg-g_srv_base-g_srv_rvas->luna[i].reg_table_rva)/sizeof(*reg);
    return index<1024 && fl_map[i][index]==id;
}
static inline void *fl_ai_proxy(GCtab *t,const TValue *key,const GCtab *mt) {
    const TValue *v=fl_tree_field(t,key);
    if(!v || !tvisudata(v))return NULL;
    const GCudata *ud=udataV(v);
    if(tabref(ud->metatable)!=mt || ud->len<0x18u)return NULL;
    void *const *data=(void *const *)uddata(ud);
    return (uintptr_t)data[1]==g_srv_base+g_srv_luna[SJ_WIN64_LUNA_ENTITY].tag_rva?data[0]:NULL;
}
static int fl_ai_prefix(lua_State *L) {
    if(!fl_vm_ok(L) || !g_srv_rvas || !g_srv_base || !g_srv_direct_verified ||
       !(fl_context.process.flags&FL_DIRECT) || !(fl_context.process.flags&FL_LUNA) || L->top!=L->base+A_NARGS)return 0;
    const TValue *a=L->base;
    if(!tvistab(a+A_LIST) || !tvistab(a+A_ACTOR) || !tvisfunc(a+A_METHOD))return 0;
    for(int j=A_ENTITY;j<A_NARGS;j++)if(!tvisstr(a+j))return 0;
    GCtab *list=tabV(a+A_LIST),*actor=tabV(a+A_ACTOR);
    if(tabref(list->metatable) || list->hmask || list->asize<9)return 0;
    int food=tvisfunc(a+A_CAN) && tvisfunc(a+A_TEST);
    if(!food && (!tvisnil(a+A_CAN) || !tvisnil(a+A_TEST)))return 0;
    if(food)++fl_ai_food;else ++fl_ai_threat;
    ++fl_ai_guard;
    GCtab *klass=tabref(actor->metatable);
    if(!klass || fl_tree_field(klass,a+A_EQ) || !tvistab(registry(L)))return 0;
    GCtab *mt=fl_ai_table(tabV(registry(L)),a+A_CLASS);
    if(!mt || g_srv_luna[SJ_WIN64_LUNA_ENTITY].cached_mt!=mt)return 0;
    GCtab *methods=fl_ai_table(mt,a+A_INDEX);
    if(!methods || !fl_ai_leaf(L,methods,a+A_VISIBLE,4))return 0;
    void *hunter=NULL;
    uint32_t hash=0;
    if(food) {
        if(!fl_ai_eater(actor,a))return 0;
    } else {
        if(fl_tree_field(actor,a+A_TAG) || fl_ai_table(klass,a+A_INDEX)!=klass ||
           !fl_ai_same(klass,a+A_TAG,a+A_METHOD) || !fl_ai_leaf(L,methods,a+A_TAG,5) ||
           !fl_checked_tag(strV(a+A_SPITTER),&hash))return 0;
        hunter=fl_ai_proxy(actor,a+A_ENTITY,mt);
        if(!hunter || sj_srv_dir_ent_has_tag(hunter,hash))return 0;
    }
    --fl_ai_guard;
    /* The caller has consumed the first four slots with stock checks. */
    const unsigned first=5;
    unsigned i=first;
    const TValue *arr=tvref(list->array);
    for(;i<list->asize;i++) {
        const TValue *v=arr+i;
        if(!tvistab(v))break;
        if(v->u64==a[A_ACTOR].u64)continue;
        GCtab *item=tabV(v);
        if(tabref(item->metatable)!=klass)break;
        if(i+4<list->asize && tvistab(arr+i+4)) {
            GCtab *next=tabV(arr+i+4);
            const Node *np=noderef(next->node);
            __builtin_prefetch(np+(next->hmask&strV(a+A_ENTITY)->sid),0,3);
            if(food)__builtin_prefetch(np+(next->hmask&strV(a+A_COMPONENTS)->sid),0,3);
        }
        if(food) {
            GCtab *c=fl_ai_table(item,a+A_COMPONENTS);
            if(!c || tabref(c->metatable) || fl_tree_field(c,a+A_EDIBLE))break;
        }
        void *p=fl_ai_proxy(item,a+A_ENTITY,mt);
        if(!p)break;
        int visible=sj_srv_dir_ent_is_visible(p);
        if(visible<0)break;
        ++fl_ai_visible;
    }
    if(food) fl_ai_skipped_food+=i-first;
    else fl_ai_skipped_threat+=i-first;
    if(i==list->asize || tvisnil(arr+i))++fl_ai_end;
    else ++fl_ai_tail;
    return (int)(i-first);
}
