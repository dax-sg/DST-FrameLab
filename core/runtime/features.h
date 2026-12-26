#pragma once
/* Stable feature bits used by the native INI, the plan and recovery. */
enum {
    FL_DEFER=1<<10, FL_DESER=1<<11, FL_SLAB=1<<12,
    FL_MATH=1<<13, FL_ENT=1<<14, FL_SPATIAL=1<<15,
    FL_LUNA=1<<16, FL_DIRECT=1<<17, FL_ZIP=1<<18,
    FL_ANIM=1<<19, FL_PROXY=1<<20, FL_NET=1<<21,
    FL_NV=1<<22, FL_VIS=1<<23, FL_CACHE=1<<24,
    FL_FIFO=1<<25, FL_BLOOM=1<<26, FL_UNIFORM=1<<27,
    FL_ALL=(1<<28)-1
};
