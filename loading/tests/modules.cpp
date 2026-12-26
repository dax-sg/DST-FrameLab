#include "../../core/runtime/modules.h"
#include "load_metrics.hpp"
#include "memory_budget.hpp"
#include "lifecycle.hpp"
#include <cstdio>
#include <climits>
#define CHECK(test) do {if(!(test)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#test);return 1;}} while(0)
static int sites;
static int step(int,int){++sites;return 1;}
static int optional(int flags,int){if(flags&4)return -27;sites+=2;return 1;}
static int64_t stamp(){static int64_t x;return ++x;}
static FlModules independent;
static FlPipeline pipeline;
static int recursive(int,int){
    if(fl_stage_pipeline(&independent,&pipeline)!=-5)return -8;
    fl_module_publish(&independent,1,1);
    return independent.samples[FLM_PUBLISH].state==FLM_OFF ? 1 : -8;
}
int main(){
    int active=0;
    pipeline.features=&active; pipeline.sites=&sites; pipeline.now=stamp;
    for(auto& f:pipeline.start)f=step;
    pipeline.start[FLM_CLOCK]=recursive;
    pipeline.start[FLM_RENDER]=nullptr;
    pipeline.client=1;
    CHECK(fl_stage_pipeline(&independent,&pipeline)==-5 && !sites && !independent.rounds);
    pipeline.client=0;
    CHECK(fl_stage_pipeline(&independent,&pipeline)==1 && !sites && independent.rounds==1);
    pipeline.client=1;pipeline.start[FLM_RENDER]=step;pipeline.independent_render=1;
    CHECK(fl_stage_pipeline(&independent,&pipeline)==1 && sites==2 && independent.rounds==2);
    CHECK(!independent.staging && independent.samples[FLM_RENDER].state==FLM_READY);
    active=FL_DIRECT;
    CHECK(fl_stage_pipeline(&independent,&pipeline)==-5 && sites==2);
    sites=0;
    FlModules state{};
    FlModuleStep steps[]={{0,step,0},{1,step,1},{2|4,optional,0},{8,step,0}};
    int flags=7;
    CHECK(fl_run_modules(&state,steps,4,&flags,0,&sites,stamp)==-27);
    CHECK(state.samples[1].calls==0 && state.samples[2].error==-27);
    sites=0;flags=3;
    CHECK(fl_run_modules(&state,steps,4,&flags,0,&sites,stamp)==1);
    CHECK(state.rounds==2 && state.samples[2].state==FLM_PARTIAL && state.samples[2].hooks==2);
    CHECK(state.samples[0].hooks==1 && state.samples[0].calls==2);
    CHECK(state.samples[3].state==FLM_OFF && !state.samples[3].calls);
    CHECK(fl_module_read(&state,1303,0.125)==0.25 && fl_module_read(&state,1300,1)==13);
    CHECK(fl_module_read(&state,INT_MIN,1)==-1 && fl_module_read(&state,1459,1)==-1);
    fl_module_yield(&state,FLM_RENDER);
    CHECK(state.samples[FLM_RENDER].state==FLM_YIELD);
    fl_module_publish(&state,0,2);
    CHECK(state.samples[0].hooks==0 && state.samples[2].state==FLM_REJECTED);
    CHECK(state.samples[FLM_PUBLISH].error==-18);
    state={};flags=1;sites=0;
    CHECK(fl_run_modules(&state,steps,4,&flags,1,&sites,stamp)==1 && sites==2);
    fl_module_publish(&state,1,8);
    CHECK(state.samples[FLM_PUBLISH].state==FLM_READY && state.samples[FLM_PUBLISH].ticks==8);
    CHECK(fl_module_read(&state,FL_REVISION_KEY,1)==FL_REVISION);
    CHECK(fl_run_modules(&state,steps,4,&flags,1,&sites,stamp)==-5);
    fl_module_abort(&state,-43);
    CHECK(state.samples[FLM_PUBLISH].state==FLM_READY);
    state={};sites=0;
    CHECK(fl_run_modules(&state,steps,4,&flags,1,&sites,stamp)==1);
    fl_module_abort(&state,-43);
    fl_module_abort(&state,-18);
    fl_module_publish(&state,1,17);
    CHECK(state.samples[0].state==FLM_REJECTED && !state.samples[0].hooks);
    CHECK(state.samples[FLM_PUBLISH].error==-43 && !state.samples[FLM_PUBLISH].calls);
    CHECK(fl_failed_group(-15)==(16|32|FL_CACHE) && fl_failed_group(-26)==(FL_SPATIAL|FL_CACHE));
    CHECK(fl_failed_group(-33)==(FL_NET|FL_VIS|FL_FIFO) && fl_failed_group(-28)==(FL_LUNA|FL_DIRECT));
    CHECK(!fl_failed_group(-43) && !fl_valid_features(FL_DIRECT) && fl_valid_features(FL_ALL));
    for(int i=0;i<256;++i)CHECK(fl_valid_features(i)==
        ((!(i&64) || (i&1)) && (!(i&32) || (i&16))));
    int cases=0;
    for(unsigned bits=0;bits<8;++bits)for(unsigned tier=0;tier<3;++tier)
    for(unsigned flags=0;flags<4;++flags){
        bool join=bits&1,jump=bits&2,asset=bits&4,registered=flags&1,enabled=flags&2;
        auto policy=fl8::plan({join,jump,asset},tier==1,tier==2);
        auto active=policy.active(enabled,registered);
        CHECK(policy.callbacks(registered)==((join&&tier>0)||(jump&&registered&&tier==2)));
        CHECK(active.bind==join && active.early==(join&&enabled&&tier>0));
        CHECK(active.transfer==(jump&&registered&&enabled&&tier==2));
        CHECK(active.resources==(join&&asset&&enabled&&tier==2));
        ++cases;
    }
    CHECK(fl8::read(-1)==-1 && fl8::read(18)==-1);
    {fl8::Timer q(fl8::Bind);q.done(true);}
    CHECK(fl8::read(12)==1 && fl8::read(13)>=0 && fl8::read(14)==1);
    unsigned budgets=0;
    for(unsigned free:{0,1023,1024,2303,2304,3072,4095,4096,6144,8192,12288,65535})
    for(unsigned cap:{0,64,128,256,512,768})for(unsigned flags=0;flags<4;++flags){
        auto b=dst768513::ram_budget::split(free,cap,flags&1,flags&2);
        CHECK(b.catalog+b.animation<=cap && b.catalog<=96 && b.scripts<=32);
        if(!(flags&1)||free<2304)CHECK(!b.catalog&&!b.animation);
        if(!(flags&2))CHECK(!b.catalog);
        ++budgets;
    }
    std::printf("PASS V8 module lifecycle, %d loading cases, %u RAM cases\n",cases,budgets);
}
