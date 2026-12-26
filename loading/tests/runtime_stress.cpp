// Linked production objects, no game process and no real world pointers.
#include "../../core/spatial/cache.h"
#include "../../core/spatial/order.h"
#include "../../core/physics/slab.h"
#include "../../core/physics/adjacency.h"
#include "../../core/runtime/resource_report.h"
#include "../../core/runtime/revision.h"
#include "../../profiles/capabilities.h"
#include "resources.hpp"
#include "work_budget.hpp"
#include <cstdio>
#include <thread>
#include <vector>
#include <algorithm>
#include <cstring>
#include <atomic>
#include <array>
#include <random>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"stress line %d\n",__LINE__);return 1;}}while(0)
static_assert(!flprofile::has(0,FL_CAP_NAMES) && !flprofile::has(999999,FL_CAP_SHARDS));
static_assert(!flprofile::has(768513,FL_CAP_NAMES) && flprofile::has(768736,FL_CAP_SHARDS|FL_CAP_NAMES));
int main(){
    unsigned a=0,b=0;
    auto& c=fl_space;
    constexpr unsigned rounds=512;
    size_t sum=0;
    for(unsigned i=0;i<rounds;++i){
        auto* owner=i%2?&a:&b;
        auto* other=i%2?&b:&a;
        CHECK(fl_space_open(&c,owner) && fl_space_open(&c,owner));
        CHECK(!fl_space_open(&c,other) && c.generation==2*i+1);
        unsigned n=(i%32==0)?64:8;
        for(unsigned j=0;j<n;++j){
            auto& s=c.snaps[j];
            fl_space_reserve(&c,&s,2049);
            CHECK(!s.cap && !s.items);
            fl_space_reserve(&c,&s,i%32?1+i%100:2048);
            CHECK(s.items && s.cap<=2048 && !(s.cap%32));
            s.items[0].guid=i+1;
            s.items[s.cap-1].guid=42;
            c.registry[j].g=owner;
            c.presence[j].groups_ready=1;
            c.versions[j]=23;
            c.choices[j].uses=15;
            c.pos_epoch[j]=18;
        }
        CHECK(!fl_space_close(&c,other) && !fl_space_transfer(&c,other));
        CHECK(c.bytes && c.snaps[0].items[0].guid==i+1);
        sum+=c.bytes;
        CHECK(fl_space_transfer(&c,owner) && !c.bytes && !c.since_ms);
        CHECK(!c.registry[0].g && !c.presence[0].groups_ready && !c.versions[0] &&
              !c.choices[0].uses && !c.pos_epoch[0] && !c.snaps[0].items);
        fl_space_reserve(&c,c.snaps,77);
        sum+=c.bytes;
        CHECK(fl_space_close(&c,owner) && !fl_space_close(&c,owner) &&
              !fl_space_transfer(&c,owner) && !c.bytes && !c.owner && c.released==sum);
    }
    CHECK(c.peak==64*2048*sizeof(SjSrvFePackedEnt));
    // Both capacity boundaries, near values, equal keys, signed zero and
    // broad exponents. The entire payload, including GUID tie order, matters.
    std::mt19937 engine(7713);
    unsigned sorts=0;
    for(unsigned n:{0,1,23,24,25,112,383,384,385,512,1023,1024,1800,2048,2049,4095,4096,4097,8192}){
        std::vector<SjSrvFindEntItem> v(n);
        for(int j=0;j<24;++j){
            for(unsigned k=0;k<n;++k){
                float d=(engine()%5000)*0.025f;
                if(j%3==1)d=k%5?d*1.e12f:d*1.e-8f;
                if(j%3==2)d=k%2?4.0f:1.0f;
                if(k%31==0)d=k%2?0.f:-0.f;
                v[k]={d,k};
            }
            auto expected=v;
            std::stable_sort(expected.begin(),expected.end(),[](auto x,auto y){return x.dist2<y.dist2;});
            sj_srv_find_ent_radix_sort(v.data(),v.size());
            CHECK(!n || !std::memcmp(v.data(),expected.data(),n*sizeof(v[0])));
            ++sorts;
        }
    }
    SjSrvBtAdj adj{};
    sj_srv_adj_init(&adj);
    CHECK(!sj_srv_adj_insert_pair(&adj,-1,1,2) && !sj_srv_adj_insert_pair(&adj,INT32_MAX,1,2));
    for(int i=0;i<512;i++)CHECK(sj_srv_adj_insert_pair(&adj,i,i*256,i*256+1));
    for(int i=511;i>=0;i--){
        CHECK(sj_srv_adj_head(&adj,i*256)==2*i);
        sj_srv_adj_remove_swap(&adj,i,i,i*256,i*256+1,0,0);
        CHECK(sj_srv_adj_head(&adj,i*256)==-1);
    }
    sj_srv_adj_clear(&adj);
    CHECK(sj_srv_adj_insert_pair(&adj,0,0,1) && sj_srv_adj_head(&adj,1)==1);
    sj_srv_adj_free(&adj);
    auto alloc1=+[](size_t n,int a)->void*{return _aligned_malloc(n,size_t(a));};
    auto alloc2=+[](size_t n,int a)->void*{return _aligned_malloc(n+32,size_t(a));};
    auto release=+[](void* p){_aligned_free(p);};
    CHECK(fl_slab_prepare(alloc1,release) && !fl_slab_prepare(alloc2,release));
    fl_slab_cancel();
    CHECK(fl_slab_prepare(alloc2,release));
    fl_slab_publish();fl_slab_cancel();
    CHECK(!fl_slab_prepare(alloc1,release) && fl_slab_prepare(alloc2,release));
    using namespace dst768513;
    std::atomic<int> errors{};
    {
        std::array<std::jthread,8> workers;
        for(auto& t:workers)t=std::jthread([&]{
            for(int i=0;i<2048;i++){
                work::Lease lane(static_cast<work::Kind>(i%4));
                if(!lane)++errors;
                auto* ptr=sj_srv_bt_slab_alloc(64u<<(i%4),16);
                if(!ptr)++errors;
                fl8::add(fl8::CatalogText,64);
                if(i%16==0)std::this_thread::yield();
                fl8::drop(fl8::CatalogText,64);
                sj_srv_bt_slab_free(ptr);
            }
        });
    }
    FlResourceReport result{};
    CHECK(fl_resource_report(&result));
    auto& f=result.field;
    CHECK(!errors && f[0]==FL_REVISION && f[5]==0 && f[6]>=64 && !f[7] && f[8]==8*2048*64);
    CHECK(!f[29] && f[30]==c.peak && !f[31] && f[32]==sum);
    CHECK(!f[33] && f[34]<=SJ_BT_SLAB_ARENA_BYTES && f[35]>0 && f[36]==32768 && f[37]<=f[36]);
    CHECK(f[39]==2*rounds && !f[42] && f[43] && f[43]<=f[41] && f[45]==32768 && f[46]<=f[45]);
    CHECK(f[48]>=f[49] && f[49] && f[48]<=f[49]*f[41]);
    for(unsigned i=53;i<=65;i+=4)CHECK(f[i]==4096 && f[i+1]<=f[i] && f[i+3]==0);
    std::printf("PASS owners=%u transfers=%u peak_bytes=%llu released_bytes=%llu sorts=%u jobs=16384 slab_ops=32768\n",
                rounds,rounds,c.peak,sum,sorts);
}
