/* Pure physical-core selection. Bit numbers always come from the OS.
   Neither role is allowed to use a sibling of a core assigned to the other. */
#ifndef FRAMELAB_CPU_TOPOLOGY_H
#define FRAMELAB_CPU_TOPOLOGY_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

typedef struct {
    uint64_t threads;
    unsigned performance;
} FlCpuCore;
typedef struct {
    uint64_t all, server, client;
} FlCpuPlan;

static uint64_t fl_cpu_first(uint64_t bits) { return bits & (0ULL - bits); }

static bool fl_cpu_plan(const FlCpuCore *cores, size_t count, uint64_t system, FlCpuPlan *out) {
    if (!cores || !out || count < 4 || count > 64 || !system) return false;
    uint64_t seen = 0, fast[64];
    unsigned top = 0;
    bool threaded = false;
    for (size_t i=0; i<count; ++i) {
        uint64_t bits = cores[i].threads;
        if (!bits || (seen & bits)) return false;
        seen |= bits;
        if (cores[i].performance > top) {
            top = cores[i].performance;
            threaded = false;
        }
        if (cores[i].performance == top && bits != fl_cpu_first(bits)) threaded = true;
    }
    if (seen != system) return false;
    /* If the OS reports one class on a hybrid SMT machine, favour the cores
       with siblings. Never use ambiguous small pools or split an SMT core. */
    size_t n = 0;
    for (size_t i=0; i<count; ++i) {
        uint64_t bits = cores[i].threads;
        if (cores[i].performance != top || (threaded && bits == fl_cpu_first(bits))) continue;
        size_t j=n++;
        while (j && fl_cpu_first(fast[j-1]) > fl_cpu_first(bits)) {
            fast[j] = fast[j-1];
            --j;
        }
        fast[j] = bits;
    }
    if (n < 4) return false;
    size_t reserve = n < 8 ? n/2 : 4;
    uint64_t server = 0, client = system;
    /* Use the end of each half so that the first core and at least half the
       fast cores remain available to rendering. One logical CPU per server core. */
    for (size_t i=0; i<reserve; ++i) {
        size_t slot = i < reserve/2 ? n/2 - 1 - i : n - 1 - (i - reserve/2);
        server |= fl_cpu_first(fast[slot]);
        client &= ~fast[slot];
    }
    if (!server || !client || (server & client)) return false;
    *out = (FlCpuPlan){system,server,client};
    return true;
}
#endif
