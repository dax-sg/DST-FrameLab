/* Dedicated Win64 build 768513. Broadphase candidate generation only.
 * Keep Bullet's ordered traversal of the two dynamic bounding-box trees.
 * No time, position, filter, solver or manifold changes. Reference order
 * checked against Bullet btDbvt::collideTTpersistentStack (see licenses)
 * and against the unmodified routine with a paired observer in QA. */
typedef struct FlBoundsNode {
    float lo[4],hi[4];
    const void *parent;
    const struct FlBoundsNode *left,*right;
} FlBoundsNode;
_Static_assert(offsetof(FlBoundsNode,left)==0x28 && offsetof(FlBoundsNode,right)==0x30,"Win64 DBVT");
typedef struct FlNodePair { const FlBoundsNode *a,*b; } FlNodePair;
typedef void (*FlOverlap)(void*,const FlBoundsNode*,const FlBoundsNode*,void*);
static FlOverlap fl_tt_orig;
static uint64_t fl_tt_calls,fl_tt_pairs,fl_tt_slow;
static inline int fl_tt_intersects(const FlBoundsNode *a,const FlBoundsNode *b) {
    __m128 l=_mm_cmplt_ps(_mm_loadu_ps(a->hi),_mm_loadu_ps(b->lo));
    __m128 r=_mm_cmplt_ps(_mm_loadu_ps(b->hi),_mm_loadu_ps(a->lo));
    return !(_mm_movemask_ps(_mm_or_ps(l,r))&7);
}
static inline void fl_tt_emit(void *policy,void *pa,void *pb) {
    uint8_t *bp=*(uint8_t**)policy;
    void *cache=*(void**)(bp+0xe0);
    srv_bt_add_fn add=(srv_bt_add_fn)(*(void***)cache)[1];
    add(cache,pa,pb);
    ++*(uint32_t*)(*(uint8_t**)policy+0xfc);
}
/* Pop from the end. Descend to the final branch directly, without pushing
 * and then immediately loading a new work item. Each test uses live bounds.
 * Even a pathologically deep tree is processed to completion. */
static void fl_tt_walk(void *tree,const FlBoundsNode *a,const FlBoundsNode *b,void *policy) {
    FlNodePair pending[128]; unsigned depth=0,pairs=0;
    for(;;) {
        if(depth>125) {
            ++fl_tt_slow;
            fl_tt_orig(tree,a,b,policy);
        } else if(a==b) {
            if(a->right) {
                const FlBoundsNode *zero=a->left,*one=a->right;
                pending[depth++]=(FlNodePair){zero,zero};
                pending[depth++]=(FlNodePair){one,one};
                a=zero; b=one;
                continue;
            }
        } else if(fl_tt_intersects(a,b)) {
            const FlBoundsNode *ar=a->right,*br=b->right;
            if(ar) {
                if(br) {
                    pending[depth++]=(FlNodePair){a->left,b->left};
                    pending[depth++]=(FlNodePair){ar,b->left};
                    pending[depth++]=(FlNodePair){a->left,br};
                    b=br;
                } else {
                    pending[depth++]=(FlNodePair){a->left,b};
                }
                a=ar;
                continue;
            }
            if(br) {
                pending[depth++]=(FlNodePair){a,b->left};
                b=br;
                continue;
            }
            fl_tt_emit(policy,(void*)a->left,(void*)b->left);
            ++pairs;
        }
        if(!depth)break;
        --depth; a=pending[depth].a; b=pending[depth].b;
    }
    fl_tt_pairs+=pairs;
}
static void fl_tt_test(void *tree,const FlBoundsNode *a,const FlBoundsNode *b,void *policy) {
    uint8_t *bp=policy?*(uint8_t**)policy:NULL;
    void *cache=bp?*(void**)(bp+0xe0):NULL;
    if (!tree || !a || !b || !cache ||
        *(uintptr_t*)cache!=g_srv_base+g_srv_rvas->bullet.cache_vtable ||
        (*(void***)cache)[1]!=(void*)sj_srv_bt_add_hook ||
        *(int32_t*)((uint8_t*)tree+0x24)<128) {
        ++fl_tt_slow;
        fl_tt_orig(tree,a,b,policy);
        return;
    }
    ++fl_tt_calls;
    fl_tt_walk(tree,a,b,policy);
}

static int fl_prepare_tree_pairs(void) {
#if FL_GAME_BUILD == 765779
    const uintptr_t calls[]={0x3919f5u,0x391a09u,0x391bf3u,0x391c11u};
    const uintptr_t routine=0x390ee0u;
#elif FL_GAME_BUILD == 768513
    const uintptr_t calls[]={0x396065u,0x396079u,0x396263u,0x396281u};
    const uintptr_t routine=0x395550u;
#else
    const uintptr_t calls[]={0x396025u,0x396039u,0x396223u,0x396241u};
    const uintptr_t routine=0x395510u;
#endif
    /* Verified SHA and original cache table are required by fl_plan_all. */
    if(g_srv_rvas->is_client)return 0;
    uint8_t *entry=sj_srv_alloc_island_bytes(16);
    if (!entry) return 0;
    static const uint8_t redirect[6]={0xff,0x25,0,0,0,0};
    FlOverlap fn=fl_tt_test;
    memcpy(entry,redirect,sizeof(redirect));
    memcpy(entry+6,&fn,sizeof(fn));

    for(unsigned i=0;i<4;i++) {
        uintptr_t call=calls[i];
        uint8_t expected[5]={0xe8};
        int32_t disp=(int32_t)((intptr_t)routine-(intptr_t)(call+5));
        memcpy(expected+1,&disp,4);
        if(!sj_srv_patch_call_rel32_to_stub(call,expected,entry,"Bullet::tree traversal"))return 0;
    }
    fl_tt_orig=(FlOverlap)(g_srv_base+routine);
    return 1;
}
