/* Whole-cell necessary conditions for registered and ordinary spatial queries.
 * A set bit means "maybe", never "matched". Only a missing bit can skip a
 * cell. All matches still use the existing exact engine or v5 tag filtering.
 *
 * Re-read the complete, ordered vector of entity identities before trusting
 * a negative. Tag removals cannot turn absence into presence. Additions mark
 * their own bucket globally and force a conservative answer until a rebuild.
 * No saved pointer is ever dereferenced. No Lua values are retained here. */
#define FL_EMPTY_SLOTS 128u
#define FL_EMPTY_MAX 2048u
#define FL_REG_SLOTS 256u
typedef struct FlPresence {
    const SjMsvcSpatialCell *cell;
    uint64_t epoch, version;
    uint32_t count,groups_ready;
    uint64_t tags[64];
} FlPresence;
typedef struct FlRegKey {
    const global_State *g;
    const void *sim;
    uint32_t tag;
    int state;
} FlRegKey;
/* Each word covers one group of 64 consecutive members of a cell.
 * Hash collisions can leave extra candidates. No hit bypasses the exact tag
 * check, the current position, or the retired test. Additions invalidate the
 * corresponding negative evidence; deletions can only leave extra bits. */
#define FL_TAG_STRIDE 128u
FL_GLOBAL uint64_t fl_groups[FL_EMPTY_SLOTS][FL_EMPTY_MAX/64][FL_TAG_STRIDE];
FL_GLOBAL uint64_t fl_candidates,fl_not_selected,fl_group_uses;
FL_GLOBAL FlPresence fl_presence[FL_EMPTY_SLOTS];
FL_GLOBAL const void *fl_members[FL_EMPTY_SLOTS][FL_EMPTY_MAX];
FL_GLOBAL FlRegKey fl_reg_keys[FL_REG_SLOTS];
FL_GLOBAL uint64_t fl_empty_hit,fl_empty_test,fl_cell_hit,fl_cell_test;
FL_GLOBAL uint64_t fl_filter_candidates,fl_filter_excluded;
static void fl_reset_tags(void) {
    memset(fl_reg_keys,0,sizeof(fl_reg_keys));
    memset(fl_presence,0,sizeof(fl_presence));
}
static inline int fl_maybe_contains(const FlPresence *a,uint32_t tag) {
    unsigned i=fl_presence_slot(tag);
    return ((a->tags[i>>6]>>(i&63u))&1u) || fl_add_versions[i]>a->version;
}
static inline int fl_could_match(const FlPresence *a,const uint32_t *must,uint32_t nm,
                                const uint32_t *oneof,uint32_t no) {
    for(unsigned j=0;j<nm;j++)if(!fl_maybe_contains(a,must[j]))return 0;
    if(!no)return 1;
    for(unsigned j=0;j<no;j++)if(fl_maybe_contains(a,oneof[j]))return 1;
    return 0;
}
/* Equality only, so the eight-pointer groups can be reduced in parallel.
 * Unlike a fingerprint, every changed bit is retained until the final test. */
static inline int fl_same_members(const void *const *old,void *const *live,size_t count) {
    __m128i low=_mm_setzero_si128(),high=_mm_setzero_si128();
    size_t i=0;
    for(;i+8<=count;i+=8){
        const __m128i *a=(const __m128i *)(old+i),*b=(const __m128i *)(live+i);
        __m128i x0=_mm_xor_si128(_mm_loadu_si128(a),_mm_loadu_si128(b));
        __m128i x1=_mm_xor_si128(_mm_loadu_si128(a+1),_mm_loadu_si128(b+1));
        __m128i x2=_mm_xor_si128(_mm_loadu_si128(a+2),_mm_loadu_si128(b+2));
        __m128i x3=_mm_xor_si128(_mm_loadu_si128(a+3),_mm_loadu_si128(b+3));
        low=_mm_or_si128(low,_mm_or_si128(x0,x2));
        high=_mm_or_si128(high,_mm_or_si128(x1,x3));
    }
    if(_mm_movemask_epi8(_mm_cmpeq_epi8(_mm_or_si128(low,high),_mm_setzero_si128()))!=0xffff)return 0;
    for(;i<count;i++)if(old[i]!=live[i])return 0;
    return 1;
}
static int fl_exclude_cell(const SjMsvcSpatialCell *cell,const uint32_t *must,uint32_t nm,
                           const uint32_t *oneof,uint32_t no) {
    void *const *start=cell->ents.begin;
    void *const *end=cell->ents.end;
    if(start==end) return 1;
    if(!start || !end || end<start || end-start>FL_EMPTY_MAX)return 0;
    size_t count=(size_t)(end-start);
    unsigned slot=((uint32_t)cell->cx*17u+(uint32_t)cell->cz)&(FL_EMPTY_SLOTS-1u);
    FlPresence *a=&fl_presence[slot];
    ++fl_cell_test;
    if(a->cell==cell && a->count==count && a->epoch==(g_srv_fe_cell_epoch-fl_tag_rollovers)) {
        if(fl_could_match(a,must,nm,oneof,no))return 0;
        if(fl_same_members(fl_members[slot],start,count)) {
            ++fl_cell_hit;
            return 1;
        }
    }
    a->cell=NULL;
    memset(a->tags,0,sizeof(a->tags));
    a->groups_ready=fl_groups_enabled && count>=24u;
    if(a->groups_ready)memset(fl_groups[slot],0,((count+63u)>>6)*sizeof(fl_groups[slot][0]));
    for(size_t i=0;i<count;i++) {
        if(!start[i])return 0;
        const SjMsvcTagSet *t=(const SjMsvcTagSet *)((const uint8_t*)start[i]+0x150);
        if(t->count && !t->data)return 0;
        for(unsigned m=0;m<t->count;m++) {
            unsigned id=fl_presence_slot(t->data[m]);
            a->tags[id>>6]|=1ull<<(id&63u);
            if(a->groups_ready)fl_groups[slot][i>>6][id&(FL_TAG_STRIDE-1u)]|=1ull<<(i&63u);
        }
    }
    a->cell=cell;
    a->count=(uint32_t)count;
    a->epoch=(g_srv_fe_cell_epoch-fl_tag_rollovers);
    a->version=fl_add_clock;
    memcpy(fl_members[slot],start,count*sizeof(void*));
    return !fl_could_match(a,must,nm,oneof,no);
}
static int fl_cell_lacks(const SjMsvcSpatialCell *cell,uint32_t tag) {
    return fl_exclude_cell(cell,&tag,1,NULL,0);
}
/* The complete rectangle is a superset of the engine's circle. Deliberately
 * ignore height, distance and excluded tags: they can only remove candidates. */
static int fl_no_required_tag(const SjMsvcSpatialCell *beg,const SjMsvcSpatialCell *end,
                              float size,float x,float z,float r,uint32_t tag) {
    if(!beg || !end || beg>=end || !(size>0.f) || !isfinite(size) ||
       !(r>=0.f) || !isfinite(r) || !isfinite(x) || !isfinite(z)) return 0;
    float left=(x-r)/size, right=(x+r)/size, low=(z-r)/size, high=(z+r)/size;
    if(!(left>=-8388608.f && right<8388608.f && low>=-8388608.f && high<8388608.f)) return 0;
    int32_t x0=(int32_t)floorf(left), x1=(int32_t)floorf(right);
    int32_t z0=(int32_t)floorf(low), z1=(int32_t)floorf(high);
    if (x1-x0>16 || z1-z0>16) return 0;
    const SjMsvcSpatialCell *c=sj_srv_spatial_lower_bound(beg,end,x0,z0);
    while(c<end && c->cx<=x1) {
        if(c->cz<z0) c=sj_srv_spatial_lower_bound(c+1,end,c->cx,z0);
        else if(c->cz>z1) c=sj_srv_spatial_lower_bound(c+1,end,c->cx+1,z0);
        else {if(!fl_cell_lacks(c,tag))return 0; ++c;}
    }
    return 1;
}

static const uint64_t (*fl_group_filter(const SjMsvcSpatialCell *cell,size_t cnt,uint32_t tag))[FL_TAG_STRIDE]{
    unsigned slot=((uint32_t)cell->cx*17u+(uint32_t)cell->cz)&(FL_EMPTY_SLOTS-1u);
    const FlPresence *a=&fl_presence[slot];
    const unsigned id=fl_presence_slot(tag);
    if(!a->groups_ready || a->cell!=cell || a->count!=cnt || a->epoch!=g_srv_fe_cell_epoch-fl_tag_rollovers ||
       fl_add_versions[id]>a->version || !fl_same_members(fl_members[slot],cell->ents.begin,cnt))return NULL;
    return fl_groups[slot];
}
