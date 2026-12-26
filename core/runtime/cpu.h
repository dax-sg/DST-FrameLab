#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
enum {
    FL_CPU_IDLE=0, FL_CPU_WAIT=1, FL_CPU_ACTIVE=2,
    FL_CPU_UNSUPPORTED=-1, FL_CPU_RESTRICTED=-2, FL_CPU_CHANGED=-3,
    FL_CPU_SYSTEM=-4, FL_CPU_BUSY=-5, FL_CPU_INPUT=-6, FL_CPU_RESTORE=-7
};
uint64_t fl_cpu_tag(const char *world, size_t nw, const char *player, size_t np);
bool fl_cpu_peer(bool client, uint64_t key);
int fl_cpu_leave(int reason);
void fl_cpu_close(void);
int fl_cpu_tick(bool client, uint64_t key);
