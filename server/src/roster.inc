/* Build the normal update queue from plain LuaJIT table keys. The queue
 * is committed with the VM write barrier only when all entries validate.
 * The hook never executes a brain, changes its status, or schedules it. */
#define FL_BRAIN_LIMIT 2048u
static uint64_t fl_rosters,fl_roster_candidates,fl_roster_active,fl_roster_fallback;
enum {A_LIVE=1,A_QUEUE,A_SCRIPT,A_SLEEP,A_KEY,A_BODY,A_IND,A_ASLEEP,A_VALID,A_AWAKE,A_REG,A_END};
/* Keep the scratch frame off rejected small queues. The instance pointer
   dies before the proxy is used. Queue commit stays after all checks. */
static __attribute__((noinline)) int fl_collect_actors(lua_State *L,const TValue *a,
        GCtab *live,GCtab *queue,GCtab *cls,GCtab *mt) {
    struct Actor { const TValue *key; union { GCtab *inst; void *proxy; }; } actors[FL_BRAIN_LIMIT];
    _Static_assert(sizeof(actors[0])==2*sizeof(void*),"compact scratch");
    const Node *hash=noderef(live->node);
    unsigned count=0;
    /* LuaJIT iterates the array (empty here) then hash nodes by increasing
     * address. Ignore tombstones, not false values. No table may change. */
    for(unsigned i=0;i<=live->hmask;i++) {
        const Node *at=hash+i;
        if(tvisnil(&at->val))continue;
        if(count==FL_BRAIN_LIMIT || !tvistab(&at->key))return -1;
        GCtab *obj=tabV(&at->key);
        __builtin_prefetch(hashstr(obj,strV(a+A_KEY)),0,3);
        actors[count++].key=&at->key;
    }
    if(count<64)return -1;
    for(unsigned i=0;i<count;i++) {
        GCtab *ent=fl_ai_table(tabV(actors[i].key),a+A_KEY);
        if(!ent)return -1;
        __builtin_prefetch(hashstr(ent,strV(a+A_BODY)),0,3);
        __builtin_prefetch(hashstr(ent,strV(a+A_ASLEEP)),0,3);
        actors[i].inst=ent;
    }
    for(unsigned i=0;i<count;i++) {
        GCtab *ent=actors[i].inst;
        if(tabref(ent->metatable)!=cls || fl_tree_field(ent,a+A_ASLEEP))return -1;
        void *pr=fl_ai_proxy(ent,a+A_BODY,mt);
        if(!pr)return -1;
        actors[i].proxy=pr;
        __builtin_prefetch(pr,0,3);
    }
    unsigned active=0;
    for(unsigned i=0;i<count;i++) {
        void *pr=actors[i].proxy;
        if(sj_srv_dir_ent_is_valid(pr) && sj_srv_dir_ent_is_awake(pr)) {
            actors[active++].key=actors[i].key;
        }
    }
    /* A pre-sized array avoids allocation and resizing while the source
     * keys are temporarily referenced. Let Lua grow a small queue itself. */
    if(active>=queue->asize)return -1;
    for(unsigned i=0;i<active;i++) {
        *L->top++=*actors[i].key;
        lua_rawseti(L,A_QUEUE+1,(int)i+1);
    }
    ++fl_rosters;
    fl_roster_candidates+=count;
    fl_roster_active+=active;
    return (int)active;
}

static int fl_ai_roster(lua_State *L) {
    if(!fl_vm_ok(L) || !g_srv_rvas || !g_srv_base || !g_srv_direct_verified ||
       !(fl_context.process.flags&FL_DIRECT) || !(fl_context.process.flags&FL_LUNA) || L->top!=L->base+A_END ||
       mref(L->maxstack,TValue)-L->top<1)return -1;
    const TValue *a=L->base;
    if(!tvistab(a+A_LIVE) || !tvistab(a+A_QUEUE) || !tvistab(a+A_SCRIPT) ||
       !tvisfunc(a+A_SLEEP) || !tvistab(registry(L)))return -1;
    for(int j=A_KEY;j<A_END;j++)if(!tvisstr(a+j))return -1;
    GCtab *live=tabV(a+A_LIVE), *queue=tabV(a+A_QUEUE), *cls=tabV(a+A_SCRIPT);
    if(tabref(live->metatable) || tabref(queue->metatable) || live==queue ||
       live->hmask<63 || live->hmask>16383 || live->asize>1 || queue->asize<65 ||
       (live->asize && !tvisnil(arrayslot(live,0))))return -1;
    if(fl_ai_table(cls,a+A_IND)!=cls || !fl_ai_same(cls,a+A_ASLEEP,a+A_SLEEP))return -1;
    GCtab *mt=fl_ai_table(tabV(registry(L)),a+A_REG);
    if(!mt || g_srv_luna[SJ_WIN64_LUNA_ENTITY].cached_mt!=mt)return -1;
    GCtab *methods=fl_ai_table(mt,a+A_IND);
    if(!methods || !fl_ai_leaf(L,methods,a+A_VALID,2) || !fl_ai_leaf(L,methods,a+A_AWAKE,3))return -1;
    return fl_collect_actors(L,a,live,queue,cls,mt);
}

/* Small, advisory reads for the upcoming queue slice. A callback may
 * replace the queue, an actor or its brain at any point. Use raw table
 * memory only during this call, never retain it or use it for decisions.
 * No load via a userdata pointer, class lookup, callback or VM write. */
#define FL_LOOKAHEAD 8u
static uint64_t fl_brain_hints;
static void fl_prefetch_brains(lua_State *L) {
    enum { P_QUEUE=1,P_FIRST,P_COUNT,P_INST,P_BT,P_ROOT,P_COMP,P_SG,P_TX,P_ENTITY,P_PHYS,
           P_COMBAT,P_LOCO,P_CHILD,P_STATUS,P_LAST,P_END };
    if(!fl_vm_ok(L) || L->top!=L->base+P_END)return;
    const TValue *a=L->base;
    if(!tvistab(a+P_QUEUE) || !fl_i32(a+P_FIRST) || !fl_i32(a+P_COUNT))return;
    int first=(int)numV(a+P_FIRST);
    int count=(int)numV(a+P_COUNT);
    GCtab *queue=tabV(a+P_QUEUE);
    if(first<1 || first>count || count>(int)FL_BRAIN_LIMIT ||
       tabref(queue->metatable) || (unsigned)count>=queue->asize)return;
    for(int j=P_INST;j<P_END;j++)if(!tvisstr(a+j))return;
    int n=count-first+1;
    if(n>(int)FL_LOOKAHEAD)n=FL_LOOKAHEAD;
    GCtab *group[FL_LOOKAHEAD],*entities[FL_LOOKAHEAD],*trees[FL_LOOKAHEAD];
    unsigned m=0;
    for(int i=0;i<n;++i) {
        const TValue *value=arrayslot(queue,first+i);
        if(!tvistab(value))continue;
        GCtab *brain=tabV(value);
        __builtin_prefetch(hashstr(brain,strV(a+P_INST)),0,3);
        __builtin_prefetch(hashstr(brain,strV(a+P_BT)),0,3);
        group[m++]=brain;
    }
    for(unsigned j=0;j<m;j++) {
        GCtab *inst=entities[j]=fl_ai_table(group[j],a+P_INST);
        GCtab *bt=trees[j]=fl_ai_table(group[j],a+P_BT);
        if(bt)__builtin_prefetch(hashstr(bt,strV(a+P_ROOT)),0,3);
        if(inst)for(int k=P_COMP;k<P_COMBAT;k++) {
            __builtin_prefetch(hashstr(inst,strV(a+k)),0,3);
        }
    }
    for(unsigned j=0;j<m;j++) {
        GCtab *comp=entities[j]?fl_ai_table(entities[j],a+P_COMP):NULL;
        GCtab *root=trees[j]?fl_ai_table(trees[j],a+P_ROOT):NULL;
        if(comp) {
            __builtin_prefetch(hashstr(comp,strV(a+P_COMBAT)),0,3);
            __builtin_prefetch(hashstr(comp,strV(a+P_LOCO)),0,3);
        }
        if(root)for(int k=P_CHILD;k<P_END;++k) {
            __builtin_prefetch(hashstr(root,strV(a+k)),0,3);
        }
    }
    ++fl_brain_hints;
}
