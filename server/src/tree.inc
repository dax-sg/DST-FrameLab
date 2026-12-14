/* Validate a complete, plain tree before committing any write. A short worklist
 * lets the CPU fetch hash slots for future nodes while working on this node.
 * The next[] links restore the engine's depth-first pre-order when publishing
 * results. Tables and strings are kept reachable by the arguments throughout.
 * No retained table addresses or borrowed Lua objects after this call. */
#define FL_VISIT_LIMIT 192u
FL_GLOBAL uint64_t fl_tree_calls,fl_tree_hits,fl_tree_nodes,fl_tree_writes;
static inline cTValue *fl_tree_field(GCtab *t,cTValue *s) {
    const Node *n=hashstr(t,strV(s));
    do {
        if (n->key.u64==s->u64) return tvisnil(&n->val)?NULL:&n->val;
    } while((n=nextnode(n)));
    return NULL;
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
#ifndef FL_AHEAD
#define FL_AHEAD 5
#endif
static int fl_tree_save(lua_State *L) {
    if (!fl_vm_ok(L) || L->top!=L->base+8 || !tvisfunc(L->base+2) || !tvistab(L->base+1))return 0;
    for(int i=3;i<8;i++)if(!tvisstr(L->base+i))return 0;
    if (mref(L->maxstack,TValue)-L->top<3) return 0;
    ++fl_tree_calls;
    cTValue *k=L->base;
    cTValue *node[FL_VISIT_LIMIT],*pending[FL_VISIT_LIMIT];
    uint8_t next[FL_VISIT_LIMIT];
    GCtab *classes[16]={NULL};
    unsigned count=1;
    node[0]=k+1;
    next[0]=255;
    for(unsigned i=0;i<count;i++) {
#if FL_AHEAD>0
        if (i+FL_AHEAD<count) {
            GCtab *ahead=tabV(node[i+FL_AHEAD]);
            __builtin_prefetch(hashstr(ahead,strV(k+3)),0,3);
            __builtin_prefetch(hashstr(ahead,strV(k+4)),0,3);
            __builtin_prefetch(hashstr(ahead,strV(k+5)),0,3);
            __builtin_prefetch(hashstr(ahead,strV(k+6)),0,3);
        }
#endif
        GCtab *t=tabV(node[i]);
        GCtab *mt=tabref(t->metatable);
        unsigned slot=(unsigned)(((uintptr_t)mt>>5)&15u);
        if(!mt)return 0;
        if (classes[slot]!=mt) {
            if (!fl_plain_class(mt,k))return 0;
            classes[slot]=mt;
        }
        cTValue *active=fl_tree_field(t,k+3);
        cTValue *last=fl_tree_field(t,k+4);
        if(!active || !last || !tvisstr(active) || !tvisstr(last) || fl_tree_field(t,k+6))return 0;
        pending[i]=active->u64==last->u64?NULL:active;
        cTValue *kids=fl_tree_field(t,k+5);
        if(!kids)continue;
        if(!tvistab(kids))return 0;
        GCtab *a=tabV(kids);
        if(tabref(a->metatable)||a->hmask || a->asize>FL_VISIT_LIMIT+1)return 0;
        unsigned tail=i;
        uint8_t back=next[i];
        for(unsigned j=0;j<a->asize;j++) {
            cTValue *v=arrayslot(a,j);
            if(tvisnil(v))continue;
            if(!tvistab(v) || count==FL_VISIT_LIMIT)return 0;
#if FL_AHEAD>0
            __builtin_prefetch(tabV(v),0,3);
#endif
            node[count]=v;
            next[tail]=(uint8_t)count;
            tail=count++;
        }
        next[tail]=back;
    }
    for(unsigned i=0;i!=255;i=next[i]) {
        if(!pending[i])continue;
        /* LuaJIT guarantees a minimum C call stack reserve. All three
         * values are rooted by the arguments. Only overwrite a non-nil
         * existing key, using the VM's own write barrier. */
        TValue *at=L->top;
        at[0]=*node[i];
        at[1]=k[4];
        at[2]=*pending[i];
        L->top=at+3;
        lua_rawset(L,-3);
        L->top--;
        ++fl_tree_writes;
    }
    ++fl_tree_hits;
    fl_tree_nodes+=count;
    return 1;
}
