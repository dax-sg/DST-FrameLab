/* FrameLab 1.11, ordered animation submission for the Win64 client.
 * No access to game entity storage, animation time, Lua state or tween entry.
 * Only a verified stock program can start a queue. The original driver receives
 * every state update. GL objects, queue and staging storage have one owner.
 */
enum {
    R3_CALLS=64, R3_VERTS=12288, R3_MATS=8, R3_PAGES=12, R3_UNITS=32,
    R3_BONE_VECTORS=192, R3_INPUTS=16384, R3_INPUT_BYTES=24*1024*1024,
    R3_ES2_BYTES=64*1024*1024,
    R3_PROGS=256, R3_FRAMES=120, R3_MESH_SLOTS=256, R3_MESH_VERTS=48,
    R3_ARRAY=0x8892, R3_INDEX=0x8893, R3_TEX=0x0de1, R3_UNIT=0x84c0,
    R3_VERTEX=0x8b31, R3_PIXEL=0x8b30
};
/* These are cumulative, except the explicitly documented gauges. */
enum {
    R3_IN, R3_MERGES, R3_SAVED, R3_SKIN, R3_BLOOM, R3_MULTITEX, R3_MULTIMAT,
    R3_TRANSPARENT, R3_NATIVE, R3_REPLAYS, R3_HITS, R3_MISSES, R3_EVICTS, R3_DIRTY,
    R3_FRAMENO, R3_P50, R3_P95, R3_MAXSLOTS, R3_MEM, R3_SAMPLER, R3_STATE, R3_LIMIT,
    R3_FAILED, R3_UNSUPPORTED, R3_BADBUFFER, R3_FORMAT, R3_SINGLE, R3_REPEATED,
    R3_SHADERFAIL, R3_ALPHACHECK, R3_BARRIERS, R3_SKIN_IN, R3_BLOOM_IN, R3_SOURCES,
    R3_CAPTURES, R3_CPU_US, R3_GEO_HIT, R3_GEO_MISS, R3_MASKED, R3_STABLE_STATE,
    R3_P99, R3_PRESENT_MHZ, R3_HITCHES, R3_WORST, R3_SAMPLES, R3_RECOVERED,
    R3_WAIT, R3_ICONIC, R3_RESUMED, R3_GAPS, R3_CHANGED, R3_COUNTERS
};
static uint64_t r3_counters[R3_COUNTERS];
#define R3_ADD(k,n) fl_graphics_add(&r3_counters[(k)],(n))
#define R3_INC(k) fl_render_count(&r3_counters[(k)])
#define R3_SET(k,n) __atomic_store_n(&r3_counters[(k)],(uint64_t)(n),__ATOMIC_RELAXED)
static int r3_mask_opt,r3_api_level;
static int r3_installed,r3_wanted,r3_state,r3_reset,r3_sampling;
static void r3_status(int v){
    __atomic_store_n(&r3_state,v,__ATOMIC_RELEASE);
    if(v<0)__atomic_store_n(&r3_wanted,0,__ATOMIC_RELEASE);
}
static int r3_read_status(void){return __atomic_load_n(&r3_state,__ATOMIC_ACQUIRE);}
static double r3_query(int key) {
    if(key>=910 && key<910+R3_COUNTERS-R3_P99)
        return (double)__atomic_load_n(&r3_counters[R3_P99+key-910],__ATOMIC_RELAXED);
    switch(key){
        case 950:return r3_read_status();
        case 951:case 952:
            if(!r3_installed||r3_read_status()<0||fl_context.process.state!=1||!fl_context.process.client||(fl_context.process.compat&FL_COMPAT_WILD))return 0;
            __atomic_store_n(&r3_sampling,1,__ATOMIC_RELEASE);
            __atomic_store_n(&r3_wanted,key==951,__ATOMIC_RELEASE);
            /* A render failure can race this simulation-thread request. */
            if(r3_read_status()<0){__atomic_store_n(&r3_wanted,0,__ATOMIC_RELEASE);return 0;}
            return 1;
        case 953:return r3_installed;
        case 954:return r3_read_status()>0 && __atomic_load_n(&r3_wanted,__ATOMIC_ACQUIRE);
        case 955:return __atomic_load_n(&mx_stats[23],__ATOMIC_RELAXED);
        case 956:return __atomic_load_n(&mx_stats[8],__ATOMIC_RELAXED);
        case 957:return __atomic_load_n(&mx_stats[9],__ATOMIC_RELAXED);
        case 958:return __atomic_load_n(&mx_stats[10],__ATOMIC_RELAXED);
        case 959:return __atomic_load_n(&mx_stats[24],__ATOMIC_RELAXED);
        default:if(key>=960&&key<960+R3_COUNTERS)return (double)__atomic_load_n(&r3_counters[key-960],__ATOMIC_RELAXED);
    }
    return 0;
}
static void r3_leave_world(void){
    __atomic_store_n(&r3_sampling,0,__ATOMIC_RELEASE);
    __atomic_store_n(&r3_wanted,0,__ATOMIC_RELEASE);
    __atomic_add_fetch(&r3_reset,1,__ATOMIC_RELEASE);
}
typedef struct R3GL {
#define R3_DECL(t,n,a) t (*n)a;
    MX_FN(R3_DECL)
#undef R3_DECL
    int (*GetAttribLocation)(unsigned,const char*);
    void (*DisableVertexAttribArray)(unsigned);
    void (*GetShaderSource)(unsigned,int,int*,char*);
    void (*GetShaderInfoLog)(unsigned,int,int*,char*);
    void (*GetProgramInfoLog)(unsigned,int,int*,char*);
    void (*Uniform1i)(int,int);
    void (*ActiveTexture)(unsigned);
    void (*BindTexture)(unsigned,unsigned);
    void (*DrawElements)(unsigned,int,unsigned,const void*);
    unsigned char (*IsEnabled)(unsigned);
    void *(*MapBufferRange)(unsigned,intptr_t,intptr_t,unsigned);
    unsigned char (*UnmapBuffer)(unsigned);
} R3GL;
static R3GL r3g;
typedef struct R3Vertex {float xyuv[4];uint16_t key[4];} R3Vertex;
_Static_assert(sizeof(R3Vertex)==24,"R3 vertex layout");
typedef struct R3Mat {float params[3],colour[16];} R3Mat;
typedef struct R3Original {
    unsigned source,indices,mode,type;
    uintptr_t vertex_offset,index_offset;
    int first,count;
    uint16_t mat,bone,base[2],nbones;
} R3Original;
typedef struct R3Stream {
    unsigned id;
    unsigned size:31,quads:1; /* logical bytes (max 4 MiB) and storage mode */
    uint64_t tick,order;
    unsigned char *bytes;
} R3Stream;
enum { R3_P, R3_V, R3_PV, R3_TIME, R3_FLOAT, R3_LIGHT, R3_OCEAN, R3_BLEND,
       R3_WORLD, R3_PARAMS, R3_COLOUR, R3_BONES, R3_FIELDS };
typedef struct R3Program {
    unsigned id,linked;
    int ready,skin,bloom,loc[R3_FIELDS],to[R3_FIELDS],page,light,ocean;
    int sampler[5],sampler_loc[5],pose_limit,bone_limit,mat_limit;
    float value[R3_FIELDS][16],bone[64][4],sent[R3_WORLD][16];
    unsigned uploaded;
} R3Program;
typedef struct R3Queue {
    unsigned calls,verts,pages,mats,bones;
    unsigned ids[R3_PAGES];
    R3Original input[R3_CALLS];
    float pose[R3_CALLS][16],palette[R3_BONE_VECTORS][4];
    R3Mat mat[R3_MATS];
    R3Vertex vertices[R3_VERTS];
} R3Queue;
typedef struct R3Mesh {
    R3Original src;
    uint64_t epoch;
    int skin;
    unsigned count,bones;
    float xyuv[R3_MESH_VERTS][4];
} R3Mesh;
typedef struct R3Renderer {
    int es2,has_divisor,masked;
    uint64_t geometry_epoch;
    R3Mesh meshes[R3_MESH_SLOTS];
    void *context,*capture_context;
    unsigned epoch;
    int failed,enabled,attrib_valid,attrib_enabled,guard_valid,transparent_ok;
    int max_units,slots,units[R3_PAGES],cur,program,element,texture[R3_UNITS];
    unsigned vertex;
    uintptr_t offset;
    unsigned vao,vbo;
    R3Program known[R3_PROGS],*shader;
    R3Queue q;
    unsigned char indices[R3_VERTS*4];
    unsigned used,hand,evict_at;
    uint64_t access,clock_ms,reap_ms;
    uint64_t last_present,frequency,interval_sum;
    unsigned frame_samples[R3_FRAMES],ordered_samples[R3_FRAMES],sample_count,sample_at;
    struct {unsigned id,seen;int value[4];} filters[128];
    /* Last member by design. A same-context ES2 pause clears the prefix
       without allocating or copying the immutable stream directory. */
    R3Stream sources[R3_INPUTS];
} R3Renderer;
_Static_assert(offsetof(R3Renderer,sources)+sizeof(((R3Renderer*)0)->sources)==sizeof(R3Renderer),"R3 source tail");
static R3Renderer *r3_render;
static DWORD r3_thread;
static unsigned r3_pending_error;
static void *(*r3_current)(void);
static inline R3Renderer *r3_owner(void){
    return __atomic_load_n(&r3_thread,__ATOMIC_ACQUIRE)==GetCurrentThreadId()?r3_render:NULL;
}
static inline R3Renderer *r3_active(void){
    R3Renderer *r=r3_owner();
    return r&&r->enabled&&r3_current()==r->context?r:NULL;
}
static void r3_stop(R3Renderer *r,int code) {
    R3_SET(R3_WAIT,0);
    if(!r->failed){fl_log("R3 fallback %d",code);R3_INC(R3_FAILED);r3_status(code);}
    r->failed=code;r->enabled=0;
}
static void r3_flush(R3Renderer *r,int reason);
#include "r3_program.inc"
#include "r3_stream.inc"
#include "r3_geometry.inc"
#include "r3_es2.inc"
#include "r3_submit.inc"
#include "r3_events.inc"
#include "r3_bind.inc"
