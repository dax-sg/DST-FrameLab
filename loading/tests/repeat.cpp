// No game process. Exact membership, tag and rank invariants for both roles.
#include "../../core/spatial/cache.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <windows.h>
#define CHECK(x) do {++checked;if(!(x)){std::fprintf(stderr,"order check line %d\n",__LINE__);return 1;}}while(0)
struct alignas(16) Entity {
    unsigned char prefix[8];
    uint32_t guid;
    unsigned char gap[0x150-12];
    SjMsvcTagSet t;
    unsigned char rest[0x200-0x150-sizeof(SjMsvcTagSet)];
    float pos[3];
    unsigned char hidden;
};
static_assert(offsetof(Entity,t)==0x150 && offsetof(Entity,pos)==0x200 && offsetof(Entity,hidden)==0x20c);
int main(){
    int checked=0;
    auto& r=fl_space.repeat;
    static Entity all[768];
    static void *list[768];
    static uint32_t tags[768][4];
    uint32_t ids[576],out[FL_REPLAY_MAX];
    SjMsvcSpatialCell cells[2]={};
    for(unsigned j=0;j<2;++j){
        cells[j].cx=j;cells[j].ents.begin=list+j*384;
        cells[j].ents.end=cells[j].ents.begin+384;
    }
    for(int j=0;j<768;++j) {
        auto& e=all[j];
        list[j]=&e;e.guid=30000+j;
        e.t.data=tags[j];e.t.count=1+(j%4);
        tags[j][0]=100;tags[j][1]=300;tags[j][2]=401;tags[j][3]=800;
        e.pos[0]=float(j%16);e.pos[2]=float(j%7);
        e.hidden=(j>=576);
        if(j<576)ids[j]=30000+575-j;
    }
    FlRepeatKey key{};
    key.x=7;key.z=1;key.cell=8;key.r=8;key.nm=1;key.tags[0]=100;
    key.generation=2;key.epoch=1;key.frame=113;
    auto observe=[&](){fl_repeat_observe(&r,&key,cells,cells+2,ids,576);};
    auto learn=[&](){r.ready=0;observe();observe();};
    auto use=[&](){return fl_repeat_match(&r,&key,cells,cells+2,out);};
    observe();CHECK(!use());observe();
    CHECK(r.max_id==30575);
    all[575].guid=ids[0]=90001;
    learn();CHECK(r.max_id==90001 && use()==576 && out[0]==90001);
    all[575].guid=ids[0]=30575;
    learn();
    for(int j=0;j<FL_REPLAY_BURST;++j){
        CHECK(use()==576 && !std::memcmp(ids,out,sizeof(ids)));out[1]=0;
    }
    CHECK(!use());
    r.ready=0;observe();std::swap(ids[4],ids[5]);observe();CHECK(!use() && r.disagree==1);
    for(unsigned j=0;j<768;++j){
        auto& e=all[j];
        learn();CHECK(use()==576);++e.guid;CHECK(!use());--e.guid;
        learn();e.pos[j%3]+=.5f;CHECK(!use());e.pos[j%3]-=.5f;
        learn();e.hidden^=1;CHECK(!use());e.hidden^=1;
        learn();++e.t.data[j%4];CHECK(!use());--e.t.data[j%4];
        learn();--e.t.count;CHECK(!use());++e.t.count;
        learn();std::swap(list[j],list[j^1]);CHECK(!use());std::swap(list[j],list[j^1]);
    }
    // Exercise transitions across every inline/offset boundary, missing
    // storage and the shared cap (inline values also count towards it).
    auto& t=all[0].t;
    for(unsigned n=0;n<4;++n){
        t.count=n;learn();CHECK(use()==576);++t.count;CHECK(!use());
        if(n){t.count=n;learn();t.data=nullptr;CHECK(!use());learn();CHECK(!use());t.data=tags[0];}
    }
    // Put every possible last tag right against an inaccessible page.
    // Exercise both positive and negative comparisons and an excluded member.
    SYSTEM_INFO si{};GetSystemInfo(&si);
    const size_t page=si.dwPageSize;
    auto area=static_cast<unsigned char*>(
        VirtualAlloc(nullptr,2*page,MEM_RESERVE,PAGE_NOACCESS));
    CHECK(area && VirtualAlloc(area,page,MEM_COMMIT,PAGE_READWRITE)==area);
    auto last=reinterpret_cast<uint32_t*>(area+page);
    for(auto j:{0,767}){
        auto& tags_live=all[j].t;
        auto saved=tags_live;
        for(unsigned n=0;n<=32;++n){
            tags_live.data=n?last-n:nullptr;
            tags_live.count=n;
            for(unsigned a=0;a<n;a++)tags_live.data[a]=100+3*a;
            learn();CHECK(use()==576 && !std::memcmp(ids,out,sizeof(ids)));
            for(unsigned a=0;a<n;a++){
                learn();tags_live.data[a]^=1;CHECK(!use());tags_live.data[a]^=1;
            }
        }
        tags_live=saved;
    }
    CHECK(VirtualFree(area,0,MEM_RELEASE));
    // With long strides the speculative reads must still use live members.
    static Entity distant[768];
    for(unsigned j=0;j<768;++j){
        auto& e=distant[(j*251u+173u)%768u];
        e=all[j];list[j]=&e;
    }
    learn();CHECK(use()==576 && !std::memcmp(ids,out,sizeof(ids)));
    for(unsigned j=0;j<768;j+=7){
        auto* member=list[j];
        auto* current=static_cast<Entity*>(member);
        learn();current->hidden^=1;CHECK(!use());current->hidden^=1;
        learn();list[j]=nullptr;CHECK(!use());list[j]=member;
        learn();list[j]=all+j;CHECK(!use());list[j]=member;
    }
    for(unsigned j=0;j<768;++j)list[j]=all+j;
    static uint32_t many[FL_REPLAY_TAGS]{};
    unsigned other=0;
    for(unsigned j=1;j<768;++j)other+=all[j].t.count;
    t.data=many;t.count=FL_REPLAY_TAGS-other;
    learn();CHECK(use()==576 && r.tags==FL_REPLAY_TAGS);
    ++many[t.count-1];CHECK(!use());++t.count;learn();CHECK(!use());
    t.data=tags[0];t.count=1;
    auto old=ids[3];
    ids[3]=ids[2];learn();CHECK(!use()); // duplicate result
    ids[3]=90001;learn();CHECK(!use()); // outside the checked grid
    ids[3]=all[717].guid;learn();CHECK(!use()); // hidden result
    ids[3]=old;
    all[691].guid=all[690].guid;learn();CHECK(!use());++all[691].guid;
    learn();++key.epoch;CHECK(!use());learn();++key.generation;CHECK(!use());
    learn();++key.frame;CHECK(!use());learn();++key.tags[0];CHECK(!use());
    learn();key.z+=.0001f;CHECK(!use());learn();++key.grid;CHECK(!use());
    learn();cells[1].cz=1;CHECK(!use());cells[1].cz=0;
    learn();--cells[1].ents.end;CHECK(!use());++cells[1].ents.end;
    learn();all[0].t.count=FL_REPLAY_TAGS+1;CHECK(!use());all[0].t.count=1;
    learn();fl_repeat_observe(&r,&key,cells,cells+2,ids,FL_REPLAY_MIN-1);CHECK(!use());
    learn();fl_repeat_observe(&r,&key,cells,cells+2,ids,FL_REPLAY_MAX+1);CHECK(!use());
    learn();CHECK(fl_space_open(&fl_space,&r) && fl_space_transfer(&fl_space,&r) && !use());
    learn();CHECK(fl_space_close(&fl_space,&r) && !use());
    std::printf("PASS rank checks=%d changes=%llu disagreement=%llu limit=%llu\n",checked,r.changed,r.disagree,r.limits);
    return 0;
}
