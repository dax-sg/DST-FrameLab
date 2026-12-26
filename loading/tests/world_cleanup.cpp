// Use only owned fixture objects. Exercise the exact native Lua return contract.
#include "../src/world768513.cpp"
struct lua_State {const char* arg{};const char* result{};};
const char* fl_build_label() noexcept {return "layout-fixture";}
extern "C" int dst_fastjump_attach(lua_State*,const Lua51*,const WorldAPI*){return 0;}
using namespace dst768513;
static int flushed,freed,destroyed,buffers;
static RoadManager fixture{};
static void sink(const char*,...){}
#define EXPECT(cond) do{if(!(cond))return __LINE__;}while(0)
int main(){
    lua_State state{};
    Game g{};
    g.lua.gettop=[](lua_State* s){return int(s->arg!=nullptr);};
    g.lua.tolstring=[](lua_State* s,int,size_t* n){*n=std::strlen(s->arg);return s->arg;};
    g.lua.pushstring=[](lua_State* s,const char* str){s->result=str;};
    g.flush=[](Entities*){++flushed;};
    g.destroy=[](Mesh*){++destroyed;};g.dispose=[](void*){++freed;};
    g.roads=[](Entities*){return &fixture;};
    g.release_buffer=[](void*,int){++buffers;};
    Collision collisions{};
    Simulation sim{};sim.lua=&state;sim.collision=&collisions;
    sim.entities=reinterpret_cast<Entities*>(&sim);
    game=&g;world=&sim;logline=sink;
    auto run=[&](CFunction fn,const char* arg,const char* expected){
        state={arg,nullptr};int n=fn(&state);
        return expected?(n==1&&state.result&&!std::strcmp(state.result,expected)):(!n&&!state.result);
    };
    EXPECT(fl_space_open(&fl_space,&state));
    fl_space_reserve(&fl_space,fl_space.snaps,64);
    EXPECT(run(flush,"check","ok")&&run(flush,"typo",nullptr)&&!flushed);
    EXPECT(fl_space.bytes && fl_space.generation==1);
    EXPECT(run(flush,nullptr,"ok")&&flushed==1);
    EXPECT(!fl_space.bytes && fl_space.generation==2 && fl_space.owner==&state);
    EXPECT(fl_space_close(&fl_space,&state));
    EXPECT(run(collision,"check","empty")&&run(roads,nullptr,"empty"));
    Mesh* meshes[]={reinterpret_cast<Mesh*>(&collisions)};
    collisions.meshes={meshes,meshes+1,meshes};
    EXPECT(run(collision,"check",nullptr)&&run(collision,nullptr,nullptr)&&!freed&&!destroyed);
    collisions.meshes.limit=meshes+1;
    EXPECT(run(collision,"check","ok")&&collisions.meshes.size()==1&&!freed&&!destroyed);
    EXPECT(run(collision,nullptr,"ok")&&destroyed==1&&freed==1&&!collisions.meshes.size());
    Section parts[1]{};
    fixture.sections={parts,parts+1,parts};
    EXPECT(run(roads,"check",nullptr)&&run(roads,nullptr,nullptr));
    fixture.sections.limit=parts+1;
    EXPECT(run(roads,"check",nullptr)&&run(roads,nullptr,nullptr));
    Renderer renderer{};fixture.renderer=&renderer;
    EXPECT(run(roads,"check",nullptr)&&fixture.sections.size()==1);
    renderer.buffers=&fixture;
    EXPECT(run(roads,"check","ok")&&!buffers&&fixture.sections.size()==1);
    EXPECT(run(roads,nullptr,"ok")&&buffers==4&&!fixture.sections.size());
    EXPECT(run(roads,nullptr,"empty")&&buffers==4);
    sim.entities=nullptr;sim.collision=nullptr;
    EXPECT(run(roads,"check",nullptr)&&run(flush,nullptr,nullptr)&&run(collision,"check",nullptr));
    return 0;
}
