/* FrameLab Mesh R2. Win64 client, ordered layers within a single animation. */
static unsigned mx_enabled;
static uint64_t mx_stats[32];
#define MADD(k,n) fl_graphics_add(&mx_stats[k],(uint64_t)(n))
#define MCNT(k) fl_render_count(&mx_stats[k])
typedef struct MxUniforms {float value[10][16];} MxUniforms;
static const unsigned types10[10]={20,20,20,4,3,3,4,4,4,20};
static const unsigned widths10[10]={64,64,64,16,12,12,16,16,16,64};
static inline const SjUniformValEntry *mx_peek_binding(const void *shader,const void *defs,unsigned program,unsigned k){
    uint32_t h=(program*2654435761u)^(k*2246822519u);h^=h>>16;
    const SjUniformValSet *set=g_uc_val_cache.sets+(h&SJ_UC_VAL_MASK);
    for(unsigned w=0;w<2;w++){
        const SjUniformValEntry *e=set->way+w;
        if(e->valid&&e->gl_prog==program&&(unsigned)e->gl_loc==k&&e->shader==shader&&e->defs_base==defs&&
           e->byte_size==widths10[k]&&e->type==types10[k])return e;
    }
    return NULL;
}
static __attribute__((noinline)) unsigned mx_collect_ten(MxUniforms *out,const void *shader,const void *defs,unsigned program){
    unsigned mask=0;
    for(unsigned k=0;k<10;k++){
        const SjUniformValEntry *e=mx_peek_binding(shader,defs,program,k);
        if(e){memcpy(out->value[k],e->bytes,widths10[k]);mask|=1u<<k;}
    }
    return mask;
}
/* Transpose a local 4 x 4 matrix without changing the source pose. */
static void mx_trans(float *m) {
    __m128 a=_mm_loadu_ps(m+0),b=_mm_loadu_ps(m+4),c=_mm_loadu_ps(m+8),d=_mm_loadu_ps(m+12);
    _MM_TRANSPOSE4_PS(a,b,c,d);
    _mm_storeu_ps(m,a);_mm_storeu_ps(m+4,b);_mm_storeu_ps(m+8,c);_mm_storeu_ps(m+12,d);
}

#include "mesh_elig.inc"
#include "mesh_api.inc"
#include "mesh_shader.inc"
#include "mesh_geom.inc"
#include "mesh_compose.inc"
#include "mesh_single.inc"
#include "mesh_frame.inc"
#undef MADD
#undef MCNT
