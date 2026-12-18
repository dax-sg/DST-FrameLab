/* Inspect a bounded plain tree breadth first so sibling field reads can
 * overlap. The next links reproduce stock preorder for writes. Validate all
 * nodes before committing changed (node, status) pairs through the Lua API.
 * No table addresses survive this call. */
#define FL_VISIT_LIMIT 192u
_Static_assert(FL_VISIT_LIMIT<255u,"preorder sentinel must remain free");
FL_GLOBAL uint64_t fl_tree_calls,fl_tree_hits,fl_tree_nodes,fl_tree_writes;
static inline cTValue *fl_at_key(const Node *n,uint64_t key) {
    do {
        if(n->key.u64==key)return tvisnil(&n->val)?NULL:&n->val;
    } while((n=nextnode(n)));
    return NULL;
}
static inline cTValue *fl_tree_field(GCtab *t,cTValue *s) {
    return fl_at_key(hashstr(t,strV(s)),s->u64);
}
static inline int fl_plain_class(GCtab *mt,cTValue *k) {
    if(!mt)return 0;
    cTValue *index=fl_tree_field(mt,k+7);
    if(!index||!tvistab(index)||tabV(index)!=mt)return 0;
    GCtab *parent=tabref(mt->metatable);
    if(fl_tree_field(mt,k+5)||(parent && fl_tree_field(parent,k+7)))return 0;
    cTValue *save=fl_tree_field(mt,k+6);
    return save && save->u64==k[2].u64;
}
/* The interned keys are rooted by this call. Compute their VM hash seeds
 * once, but always resolve each node's current hash mask and full chain. */
static int fl_tree_save(lua_State *L) {
    if (!fl_vm_ok(L) || L->top!=L->base+8 || !tvisfunc(L->base+2) || !tvistab(L->base+1))return 0;
    for(int i=3;i<8;i++)if(!tvisstr(L->base+i))return 0;
    if (mref(L->maxstack,TValue)-L->top<3) return 0;
    ++fl_tree_calls;
    cTValue *k=L->base;
    typedef struct FlStatusWrite { cTValue *node,*status; } FlStatusWrite;
    /* Discover siblings together to overlap cold reads. The 'next'
     * chain is preorder, independent of the order we validate storage.
     * Slot indices refer only to this call's bounded work array. */
    _Static_assert(FL_VISIT_LIMIT<255,"tree link width");
    struct Slot { cTValue *node; uint8_t next,write; } walk[FL_VISIT_LIMIT];
    FlStatusWrite pending[FL_VISIT_LIMIT];
    GCtab *classes[32]={NULL};
    const uint32_t status=strV(k+3)->sid,lastkey=strV(k+4)->sid;
    const uint32_t children=strV(k+5)->sid,save=strV(k+6)->sid;
    const uint64_t ks=k[3].u64, kl=k[4].u64, kc=k[5].u64, kf=k[6].u64;
    unsigned count=1,dirty=0;
    walk[0].node=k+1;
    walk[0].next=255;
    for(unsigned idx=0;idx<count;idx++) {
        cTValue *current=walk[idx].node;
        GCtab *t=tabV(current);
        GCtab *mt=tabref(t->metatable);
        unsigned slot=(unsigned)(((uintptr_t)mt>>5)&31u);
        if(!mt)return 0;
        if (classes[slot]!=mt) {
            if (!fl_plain_class(mt,k))return 0;
            classes[slot]=mt;
        }
        const Node *base=noderef(t->node);
        const uint32_t mask=t->hmask;
        cTValue *active=fl_at_key(base+(mask&status),ks);
        cTValue *last=fl_at_key(base+(mask&lastkey),kl);
        if(!active || !last || !tvisstr(active) || !tvisstr(last) ||
           fl_at_key(base+(mask&save),kf))return 0;
        if(active->u64!=last->u64) {
            pending[dirty]=(FlStatusWrite){current,active};
            walk[idx].write=(uint8_t)(++dirty);
        } else walk[idx].write=0;
        cTValue *kids=fl_at_key(base+(mask&children),kc);
        if(!kids)continue;
        if(!tvistab(kids))return 0;
        GCtab *a=tabV(kids);
        if(tabref(a->metatable)||a->hmask || a->asize>FL_VISIT_LIMIT+1)return 0;
        unsigned prev=idx,after=walk[idx].next;
        /* As in raw pairs on a plain array, visit slot 0 and skip holes. */
        for(unsigned j=0;j<a->asize;j++) {
            cTValue *v=arrayslot(a,j);
            if(tvisnil(v))continue;
            if(!tvistab(v) || count==FL_VISIT_LIMIT)return 0;
            GCtab *kid=tabV(v);
            const Node *nodes=noderef(kid->node);
            const uint32_t m=kid->hmask;
            __builtin_prefetch(nodes+(m&status),0,3);
            __builtin_prefetch(nodes+(m&children),0,3);
            __builtin_prefetch(nodes+(m&lastkey),0,3);
            __builtin_prefetch(nodes+(m&save),0,3);
            walk[prev].next=(uint8_t)count;
            walk[count].node=v;
            prev=count++;
        }
        walk[prev].next=(uint8_t)after;
    }
    unsigned at_idx=0;
    for(unsigned done=0;done<dirty;done++) {
        unsigned i=0;
        if(dirty>1) {
            while(!walk[at_idx].write)at_idx=walk[at_idx].next;
            i=walk[at_idx].write-1u;
            at_idx=walk[at_idx].next;
        }
        /* LuaJIT guarantees a minimum C call stack reserve. All three
         * values are rooted by the arguments. Only overwrite a non-nil
         * existing key, using the VM's own write barrier. */
        TValue *at=L->top;
        at[0]=*pending[i].node;
        at[1]=k[4];
        at[2]=*pending[i].status;
        L->top=at+3;
        lua_rawset(L,-3);
        L->top--;
    }
    fl_tree_writes+=dirty;
    ++fl_tree_hits;
    fl_tree_nodes+=count;
    return 1;
}
