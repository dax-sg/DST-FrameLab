// Resource lifetime for an in-place DST shard change.
#include <windows.h>
#include <cstring>
#include "options.hpp"
#include "client768513.hpp"
namespace dst768513 {
template<class T> struct List {
    T *first,*last,*limit;
    bool valid()const{
        auto p=uintptr_t(first),q=uintptr_t(last),end=uintptr_t(limit);
        return (p||!end) && p<=q && q<=end && end-p<=512ull*1024*1024 &&
               (q-p)%sizeof(T)==0 && (end-p)%sizeof(T)==0;
    }
    size_t size()const{return (uintptr_t(last)-uintptr_t(first))/sizeof(T);}
    void clear(){last=first;}
};
struct VertexStream { char data[24];int id;char tail[16]; };
struct Section { VertexStream handles[4]; };
struct Curve { unsigned long long header;char* data; };
struct Path {Curve curves[4];};
struct Renderer {char pad[0x1a8]; void* buffers;};
struct Shared {
    struct Methods {void* unused; void(*dispose)(Shared*);void(*destroy)(Shared*);};
    Methods* methods;
    volatile LONG owners,refs;
    void release() {
        if(InterlockedDecrement(&owners)==0){
            methods->dispose(this);
            if(InterlockedDecrement(&refs)==0)methods->destroy(this);
        }
    }
};
struct RoadManager {
    char pad[0x100];
    struct Range {void *begin,*end,*limit;void clear(){end=begin;}};
    Range edges;
    int selected;
    char reserved[12];
    Range vertices;
    char reserved2[8];
    List<Path> paths;
    Renderer* renderer;
    char reserved3[8];
    void* texture;
    Shared* texture_ref;
    char reserved4[8];
    Range batches;
    char reserved5[8];
    List<Section> sections;
};
struct Collision {char pad[0x50]; List<Mesh*> meshes;};
static_assert(sizeof(Path)==64 && sizeof(Section)==176 && offsetof(VertexStream,id)==24);
static_assert(offsetof(RoadManager,paths)==0x148 && offsetof(RoadManager,renderer)==0x160
              && offsetof(RoadManager,sections)==0x1a8 && offsetof(RoadManager,texture_ref)==0x178
              && offsetof(RoadManager,batches)==0x188 && offsetof(RoadManager,selected)==0x118);
namespace {
Simulation* world{};
const Game* game{};
Log logline{};
bool tracing=false;
uint64_t previous=0;
void event(const char* part){
    if(!tracing)return;
    auto now=GetTickCount64();
    logline("FASTJUMP_TRACE %s elapsed_ms=%llu thread=%lu",part,now-previous,GetCurrentThreadId());
    previous=now;
}
// VM setup is allowed to occur on the loading thread. The shard-switch
// callback belongs to the game's simulation and can run in a Lua coroutine.
bool current(lua_State* L){
    return world && game && world->lua && L;
}
int flush(lua_State* L){
    if(current(L)&&world->entities){game->flush(world->entities);event("flush");logline("entities flushed");}
    return 0;
}
int collision(lua_State* L){
    if(!current(L)||!world->collision)return 0;
    auto& list=world->collision->meshes;
    if(!list.valid()){logline("unexpected collision layout");return 0;}
    size_t count=list.size();
    for(auto it=list.first;it!=list.last;++it){
        if(*it){game->destroy(*it);game->dispose(*it);}
    }
    list.clear();
    event("collision");
    logline("collision cleared: %zu meshes",count);
    return 0;
}
int roads(lua_State* L){
    if(!current(L)||!world->entities)return 0;
    auto* r=game->roads(world->entities);
    if(!r||!r->sections.valid()||!r->paths.valid()){logline("unexpected road layout");return 0;}
    const size_t paths=r->paths.size(),parts=r->sections.size();
    if(r->renderer && parts) {
        auto* buffers=r->renderer->buffers;
        for(auto it=r->sections.first;it!=r->sections.last;++it)
            for(auto& v:it->handles)game->release_buffer(buffers,v.id);
    }
    r->sections.clear();
    for(auto it=r->paths.first;it!=r->paths.last;++it)for(auto& c:it->curves){
        if(c.data)game->dispose(c.data-4);
        c.data=nullptr;
    }
    r->paths.clear();
    r->vertices.clear();
    r->edges.clear();
    r->selected=-1;
    if(r->texture_ref)r->texture_ref->release();
    r->texture=nullptr;r->texture_ref=nullptr;
    r->batches.clear();
    event("roads");
    logline("roads cleared: %zu paths, %zu sections",paths,parts);
    return 0;
}
int reset_error(lua_State* L){
    if(current(L)){game->reset_error();logline("pending Lua error reset");}
    return 0;
}
}
int start(Simulation* s,const Game* bindings,Log output) {
    if(!s||!s->lua||!bindings||!output)return INVALID;
    world=s;game=bindings;logline=output;
    tracing=setting("FASTJUMP_TRACE",0);
    previous=GetTickCount64();
    char mode[64]{};
    auto len=GetEnvironmentVariableA("FASTJUMP_DEBUG",mode,sizeof mode);
    if(!len||len>=sizeof mode)mode[0]=0;
    WorldAPI ops{flush,roads,collision,reset_error,mode,"DST Steam 768513 / C++ source"};
    return dst_fastjump_attach(s->lua,&bindings->lua,&ops);
}
}
