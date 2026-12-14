/* Compare the optimized explicit stack to a separate scalar recursive
 * traversal. Use the actual callback, policy field and counter layout. */
static FlNodePair tt_expected[65536];
static unsigned tt_len,tt_seen,tt_mode,tt_diff,tt_slow_count;
static uint32_t tt_seed=1717u;
static unsigned tt_random(void) {
    tt_seed=tt_seed*1664525u+1013904223u;
    return tt_seed;
}
static SjSrvBtPair *tt_record(void *cache,void *pa,void *pb) {
    (void)cache;
    if(tt_seen>=tt_len || tt_expected[tt_seen].a!=pa || tt_expected[tt_seen].b!=pb) ++tt_diff;
    ++tt_seen;
    return NULL;
}
static void tt_ref(void *tree,const FlBoundsNode *a,const FlBoundsNode *b,void *p) {
    if(!a || !b)return;
    if(a==b){
        if(a->right){
            tt_ref(tree,a->left,a->right,p);
            tt_ref(tree,a->right,a->right,p);
            tt_ref(tree,a->left,a->left,p);
        }
        return;
    }
    for(int i=0;i<3;i++)if(a->hi[i]<b->lo[i] || b->hi[i]<a->lo[i])return;
    if(a->right && b->right) {
        tt_ref(tree,a->right,b->right,p);
        tt_ref(tree,a->left,b->right,p);
        tt_ref(tree,a->right,b->left,p);
        tt_ref(tree,a->left,b->left,p);
    }else if(a->right) {
        tt_ref(tree,a->right,b,p);
        tt_ref(tree,a->left,b,p);
    }else if(b->right) {
        tt_ref(tree,a,b->right,p);
        tt_ref(tree,a,b->left,p);
    }else if(tt_mode) {
        fl_tt_emit(p,(void*)a->left,(void*)b->left);
    }else{
        if(tt_len<65536)tt_expected[tt_len++]=(FlNodePair){a->left,b->left};
        else ++tt_diff;
    }
}
static void tt_slow(void *tree,const FlBoundsNode *a,const FlBoundsNode *b,void *p){
    ++tt_slow_count;
    tt_ref(tree,a,b,p);
}
static FlBoundsNode tt_buf[1024];
static unsigned tt_used;
static FlBoundsNode *tt_build(unsigned leaves,int chain,int dense){
    FlBoundsNode *n=&tt_buf[tt_used++];
    memset(n,0,sizeof(*n));
    if(leaves==1){
        n->left=n;
        for(int i=0;i<3;i++){
            n->lo[i]=dense?0.f:(float)(tt_random()%40u);
            n->hi[i]=n->lo[i]+(dense?1.f:(float)(tt_random()%15u));
        }
    }else{
        unsigned split=chain?1u:1u+(tt_random()%(leaves-1u));
        n->left=tt_build(split,chain,dense);
        n->right=tt_build(leaves-split,chain,dense);
        for(int i=0;i<3;i++){
            n->lo[i]=fminf(n->left->lo[i],n->right->lo[i]);
            n->hi[i]=fmaxf(n->left->hi[i],n->right->hi[i]);
        }
    }
    /* Disjoint fourth lanes must have no influence on the geometric test. */
    n->lo[3]=n->hi[3]=(float)tt_used;
    return n;
}
static void tt_compare(FlBoundsNode *a,FlBoundsNode *b){
    void *vtable[2]={NULL,(void*)tt_record};
    void **cache=vtable;
    _Alignas(16) uint8_t bp[272]={0};
    uint8_t *owner=bp;
    *(void**)(bp+0xe0)=&cache;
    uint32_t *n=(uint32_t*)(bp+0xfc);
    *n=11;
    tt_len=tt_diff=tt_seen=tt_mode=0;
    tt_ref(NULL,a,b,&owner);
    tt_mode=1;
    fl_tt_walk(NULL,a,b,&owner);
    CHECK(tt_len==tt_seen && tt_diff==0,"ordered broadphase proxy differential");
    CHECK(*n==11u+tt_len,"all pair policy increments");
}
static void test_treepairs(void) {
    FlOverlap orig=fl_tt_orig;
    fl_tt_orig=tt_slow;
    unsigned long long comparisons=0;
    for(unsigned i=0;i<320;i++) {
        tt_used=0;
        FlBoundsNode *a=tt_build(1u+(tt_random()%86u),0,i%5==0);
        FlBoundsNode *b=tt_build(1u+(tt_random()%102u),0,i%5==0);
        tt_compare(a,a);comparisons+=tt_len;
        tt_compare(a,b);comparisons+=tt_len;
    }
    tt_used=0;
    FlBoundsNode *a=tt_build(150,1,1),*b=tt_build(148,1,1);
    unsigned before=tt_slow_count;
    tt_compare(a,b); comparisons+=tt_len;
    CHECK(tt_slow_count>before && tt_len==150u*148u,"over-deep traversal delegated without loss");
    tt_compare(a,a); comparisons+=tt_len;
    CHECK(tt_len==150u*149u/2u,"self traversal has exactly one emission per pair");
    tt_used=0;
    a=tt_build(1,0,1);b=tt_build(1,0,1);
    b->lo[0]=a->hi[0];tt_compare(a,b);CHECK(tt_len==1,"inclusive touching faces");
    a->hi[0]=NAN;tt_compare(a,b);CHECK(tt_len==1,"unordered comparison");
    b->lo[1]=2.f;tt_compare(a,b);CHECK(tt_len==0,"disjoint axis");
    before=tt_slow_count;
    fl_tt_test(NULL,NULL,NULL,NULL);
    CHECK(tt_slow_count==before+1,"missing tree fallback");
    fl_tt_orig=orig;
    CHECK(!fl_tree_save(NULL),"unbound state rejected");
    printf("Ordered broadphase fixture: %llu emitted pairs plus boundary cases\n",comparisons);
}

