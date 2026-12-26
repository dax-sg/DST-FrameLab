#include "../../core/runtime/resource_report.h"
#include "../../core/runtime/revision.h"
#include "../../core/physics/slab.h"
#include "../../core/spatial/cache.h"
#include "resources.hpp"
#include "work_budget.hpp"
extern "C" int fl_resource_report(FlResourceReport* report) try {
    if(!report)return 0;
    static_assert(fl8::PoolCount==7);
    auto& a=report->field;
    a[0]=FL_REVISION;
    for(unsigned i=0;i<fl8::PoolCount;++i) {
        const auto p=fl8::resources[i].read();
        unsigned k=i*4+1;
        a[k]=p.live;a[k+1]=p.peak;
        a[k+2]=p.live ? GetTickCount64()-p.since : 0;
        a[k+3]=p.released;
    }
    // VM owner thread only. No callbacks until after all native reads.
    a[29]=fl_space.bytes;a[30]=fl_space.peak;
    a[31]=fl_space.bytes ? GetTickCount64()-fl_space.since_ms : 0;
    a[32]=fl_space.released;
    const auto slabs=fl_slab_stats();
    a[33]=slabs.live;a[34]=slabs.committed;a[35]=slabs.peak;
    a[36]=slabs.operations;a[37]=slabs.contended;
    a[39]=fl_space.generation;
    const auto w=dst768513::work::snapshot();
    const auto& u=w.usage;
    a[41]=u.limit;a[42]=u.active;a[43]=u.peak;a[44]=u.queued;
    a[45]=u.admissions;a[46]=u.lockSlow;a[47]=u.lockNs;
    a[48]=u.occupiedNs;a[49]=u.spanNs;a[50]=u.signalled;
    a[51]=sizeof(fl_space);
#ifdef FL_LOADING_CLIENT
    a[52]=0;
#else
    a[52]=sizeof(fl_server_groups);
#endif
    static_assert(52+4*unsigned(dst768513::work::Kind::Count)==FL_RESOURCE_COUNT);
    unsigned k=53;
    for(auto const& g:w.groups) {
        a[k++]=g.grants;a[k++]=g.waits;a[k++]=g.micros;a[k++]=g.cancelled;
    }
    return 1;
} catch(...) {return 0;}
