#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define FL_ORDER_SLOT_HINTS 1
struct SjMsvcSpatialCell;
enum { FL_REPLAY_MIN=128, FL_REPLAY_MAX=1536, FL_REPLAY_TAGS=12288,
       FL_REPLAY_CELLS=64, FL_REPLAY_BURST=62 };
/* A candidate is identified by exact, canonical float inputs and every
   parsed tag. Hashes are used only to reject unrelated shapes early. */
typedef struct FlRepeatKey {
    uintptr_t grid, manager;
    uint64_t frame, generation, epoch;
    float x,y,z,r,cell;
    uint32_t shape, nm,nc,no;
    uint32_t tags[12];
} FlRepeatKey;
typedef struct FlRepeatItem {
    uintptr_t identity;
    uint32_t xyz[3],id,tags,hidden;
    /* One or two tags inline. Longer lists keep an offset into values. */
    uint32_t small[2];
} FlRepeatItem;
typedef struct FlRepeatCell {
    int32_t x,z;
    uint32_t size;
} FlRepeatCell;
typedef struct FlRepeat {
    uint64_t learned,hits,changed,disagree,limits,expired;
    uint32_t ready,count,cells,items,tags,remaining,max_id;
    FlRepeatKey key;
    FlRepeatCell regions[FL_REPLAY_CELLS];
    FlRepeatItem data[FL_REPLAY_MAX];
    uint32_t values[FL_REPLAY_TAGS];
    uint32_t order[FL_REPLAY_MAX];
    /* Indices only, never a VM pointer, key or value. Treat as untrusted
       even after an allocation, a transfer, or a new owner. */
    uint32_t hint[FL_REPLAY_MAX];
} FlRepeat;
size_t fl_repeat_match(FlRepeat*,const FlRepeatKey*,const struct SjMsvcSpatialCell*,const struct SjMsvcSpatialCell*,uint32_t*);
void fl_repeat_observe(FlRepeat*,const FlRepeatKey*,const struct SjMsvcSpatialCell*,const struct SjMsvcSpatialCell*,const uint32_t*,size_t);
#ifdef __cplusplus
}
#endif
