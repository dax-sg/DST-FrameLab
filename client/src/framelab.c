/* FrameLab, an external DontStarveLuaJIT2 package for DST x64. */
#ifndef _WIN64
#error Requires Windows x64
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <emmintrin.h>
#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdbool.h>
#include "PluginSdk.h"
#define SJ_SRV_API static __attribute__((unused))
#define LJ_DS_REGISTRY2 1
#define LUAJIT_NUMMODE 1
#include "lj/lua.h"
#include "lj/lauxlib.h"
#include "lj/lj_obj.h"
#include "lj/lj_tab.h"
#include "lj/lj_gc.h"
typedef void (*sj_dst_opt_srv_log_fn)(const char*,...);
typedef sj_dst_opt_srv_log_fn sj_dst_opt_log_fn;
typedef void (*sj_dst_opt_sim_gc_cb_fn)(void*,lua_State*);
#include "profiles.h"
#include "shared.h"
#include "types.h"
#include "guard.h"
FL_GLOBAL int fl_client, fl_state, fl_flags, fl_abi, fl_render_fast;
enum {
    FL_COMPAT_TWEEN=1, FL_COMPAT_DRAW=2, FL_COMPAT_SHADER=4,
    FL_COMPAT_BLOOM=8, FL_COMPAT_PROXY=16, FL_COMPAT_EXTERNAL_LOAD=32,
    FL_COMPAT_WILD=64, FL_COMPAT_WILD_DLL=128
};
FL_GLOBAL int fl_compat FL_INIT(0);
static volatile LONG fl_started;
static void fl_log(const char *fmt,...) {
    va_list args;
    va_start(args,fmt);
    fputs("[FrameLab] ",stderr);
    vfprintf(stderr,fmt,args);
    fputc('\n',stderr);
    va_end(args);
}
enum {
    FL_DEFER=1<<10, FL_DESER=1<<11, FL_SLAB=1<<12,
    FL_MATH=1<<13, FL_ENT=1<<14, FL_SPATIAL=1<<15,
    FL_LUNA=1<<16, FL_DIRECT=1<<17, FL_ZIP=1<<18,
    FL_ANIM=1<<19, FL_PROXY=1<<20, FL_NET=1<<21,
    FL_NV=1<<22, FL_VIS=1<<23, FL_CACHE=1<<24,
    FL_FIFO=1<<25, FL_BLOOM=1<<26, FL_UNIFORM=1<<27,
    FL_ALL=(1<<28)-1
};
#define FL_RESOLVE(x) do { fl_api_##x=(__typeof__(fl_api_##x))(void*)GetProcAddress(library,#x); \
    if (!fl_api_##x) { fl_log("Missing API %s",#x); return 0; } } while(0)
extern void lua_setfuncchunkname(lua_State*,int,const char*);
#include "api.inc"
#include "guid.h"
#include "support.inc"
#include "apply.inc"
#include "vm.inc"
#include "pairs.inc"
#if !LJ_HASGCARENA
#include "config.inc"
#endif
#include "meter.inc"
#include "timing.inc"
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wunused-variable"
/* Graphics counters have a single render writer. Snapshots may be read from Lua. */
static uint64_t fl_uniforms,fl_trimmed,fl_bloom_skip,fl_bloom_draw;
static uint64_t fl_anim_draws,fl_bone_calls,fl_anim_uniforms,fl_bone_sent,fl_bone_requested;
static unsigned fl_anim_nesting;
static inline void fl_graphics_add(uint64_t *counter,uint64_t delta) {
    __atomic_store_n(counter,__atomic_load_n(counter,__ATOMIC_RELAXED)+delta,__ATOMIC_RELAXED);
}
static uint64_t fl_packets,fl_serializations;
static uint64_t fl_same_frame_packets,fl_receive_yields,fl_deferred_yields,fl_resumed_bodies;
static inline void fl_render_count(uint64_t *counter) {
    __atomic_store_n(counter,__atomic_load_n(counter,__ATOMIC_RELAXED)+1,__ATOMIC_RELAXED);
}
#include "engine.inc"
static int r3_selected;
#include "client.inc"
#if !LJ_HASGCARENA
#include "r3.inc"
#endif
#pragma clang diagnostic pop
#include "direct.inc"
#include "arena_dispatch.inc"
#if defined(FL_LINKED)
#include "lj_dispatch.h"
#if LJ_HASGCARENA
int fl_gen_jit_flag(lua_State *L) { return !!(L2J(L)->flags & JIT_F_ON); }
#else
int fl_gen_jit_flag(lua_State *L);
#endif
#endif
#if !LJ_HASGCARENA
#include "animation140.inc"
#include "plan.inc"
#include "query.inc"
#include "entry.inc"

#endif
