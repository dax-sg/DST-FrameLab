#pragma once
/* One bounded, nonblocking observation window after owner close and a
 * subsequent VM creation. No Lua call is made on either lifecycle event.
 * A distinct busy value prevents a nested call or cancellation from
 * reopening an already closed window. All transitions use Win32 LONG. */
enum { FL_SHARD_BUSY=-2, FL_SHARD_NEXT=-1, FL_SHARD_CLOSED=0, FL_SHARD_TRIES=32 };
static inline void fl_window_reset(volatile LONG *slot,int expect_new_vm) {
    InterlockedExchange(slot,expect_new_vm?FL_SHARD_NEXT:FL_SHARD_CLOSED);
}
static inline void fl_window_open(volatile LONG *slot) {
    InterlockedCompareExchange(slot,FL_SHARD_TRIES,FL_SHARD_NEXT);
}
static inline LONG fl_window_take(volatile LONG *slot) {
    LONG left=InterlockedCompareExchange(slot,0,0);
    if(left<=0 || left>FL_SHARD_TRIES)return 0;
    return InterlockedCompareExchange(slot,FL_SHARD_BUSY,left)==left?left:0;
}
static inline void fl_window_done(volatile LONG *slot,LONG left,int pending) {
    if(left>0 && left<=FL_SHARD_TRIES)
        InterlockedCompareExchange(slot,pending?left-1:FL_SHARD_CLOSED,FL_SHARD_BUSY);
}
