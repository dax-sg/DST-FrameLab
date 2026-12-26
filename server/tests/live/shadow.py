def install(tweak):
    tweak("../../core/spatial/index.inc",'#include "../../server/src/tag_index.inc"',r'''
FL_GLOBAL uint64_t verified_vectors,verified_entities,verified_reg,verification_failures;
static int fl_original_registered(void *obj,lua_State *L);
static void fl_check_absence(const SjMsvcSpatialCell *c,const uint32_t *must,uint32_t n,
                                            const uint32_t *any,uint32_t no){
    ++verified_vectors;
    for(void *const *e=c->ents.begin;e<c->ents.end;e++){
        const SjMsvcTagSet *ts=(const SjMsvcTagSet *)((const uint8_t *)*e+0x150);
        ++verified_entities;
        int ok=1;
        for(unsigned k=0;k<n;k++){
            int seen=0;
            for(unsigned j=0;j<ts->count;j++)if(ts->data[j]==must[k]){seen=1;break;}
            if(!seen){ok=0;break;}
        }
        if(ok && no){
            int seen=0;
            for(unsigned j=0;j<ts->count;j++)for(unsigned k=0;k<no;k++)if(ts->data[j]==any[k])seen=1;
            ok=seen;
        }
        if(ok)++verification_failures;
    }
}
#include "../../server/src/tag_index.inc"''')
    tweak("../../core/spatial/index.inc",'            fl_filter_excluded+=cnt_sz;', '            fl_check_absence(cell,must,n_must,oneof,n_oneof);\n            fl_filter_excluded+=cnt_sz;')
    tweak("../../core/vm/dispatch.inc",'                  fl_try_registered_empty(obj,L)) return 1;',r'''                  fl_try_registered_empty(obj,L)) {
                /* Hand the five original arguments to the untouched game implementation.
                 * Use its table as the actual return. No original engine call is elided. */
                memmove(L->base,L->base+1,sizeof(TValue)*5);
                L->top=L->base+5;
                return fl_original_registered(obj,L);
              }''')
    tweak("../../core/vm/proxy.inc",'static SjMsvcPtrVec g_srv_fereg_vec = { NULL, NULL, NULL, NULL };',r'''static int fl_original_registered(void *obj,lua_State *L) {
    int rc=g_srv_orig_find_ents_reg(obj,L);
    ++verified_reg;
    if(rc!=1 || L->top<=L->base || !tvistab(L->top-1)) ++verification_failures;
    else{
        const GCtab *t=tabV(L->top-1);
        for(unsigned i=0;i<t->asize;i++)if(!tvisnil(arrayslot(t,i)))++verification_failures;
        if(t->hmask)for(unsigned i=0;i<=t->hmask;i++)if(!tvisnil(&noderef(t->node)[i].val))++verification_failures;
    }
    return rc;
}
static SjMsvcPtrVec g_srv_fereg_vec = { NULL, NULL, NULL, NULL };''')
    tweak("../../core/native/query.inc",'case 59: {',r'''case 59: {
#if !FL_ROLE_CLIENT
            fl_log("VALIDATION registered=%llu vectors=%llu entities=%llu failures=%llu",verified_reg,verified_vectors,verified_entities,verification_failures);
#endif''')
