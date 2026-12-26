"""Compare the actual Lua loading entry with two VM identities, using fake host callbacks.
Run with a C++20 compiler. No DLL injection or live game process is used.
"""
from pathlib import Path
import argparse, subprocess, tempfile, os, json
def fixture(src):
    code=(src/"loading/src/embedded.cpp").read_text(encoding="utf8")
    start=code.index("DST_EXPORT int luaopen_framelab_loading(")
    end=code.index('}catch(...){trace("Loading unavailable for current VM");return 0;}',start)
    fn=code[start:code.index('\n',end)]
    join=(src/"loading/src/join768513.cpp").read_text(encoding="utf8")
    beg=join.index('int begin_cache(')
    early=join[beg:join.index('    fs::path data=',beg)]
    return r'''
#include <atomic>
#include <cstdio>
#include "core/runtime/context.h"
struct lua_State{int id;};
#if __has_include("loading/src/vm_owner.hpp")
#include "loading/src/vm_owner.hpp"
#endif
extern "C" {
#define FL_BUILD(id) FlNativeContext fl_context_##id{};
#include "profiles/variants.def"
#undef FL_BUILD
}
#define DST_EXPORT
struct Config {unsigned join=1,workers=2,mb=256;} cfg, first_request;
const char *layout="fixture",*inactive=nullptr;
std::atomic<bool> owns{false};
bool configured=false,jumping=false,earlyCallbacks=false,assets=false;
namespace fl8 {constexpr int Bind=0; struct Timer{Timer(int){} void done(bool){}};}
namespace dstjit {bool ready(){return true;}struct API{struct Lua{int gettop(lua_State*){return 0;} void pushstring(lua_State*,const char*){} void pushcclosure(lua_State*,int(*)(lua_State*),int){}}lua;} api;}
namespace dst768513::profile{int active(){return 0;}}
void trace(const char*,...){}
bool GetModuleHandleW(const wchar_t*){return true;}
unsigned number(lua_State*,int,int,int){return 0;}
void cancel_prime(){}
const char* start(Config){return nullptr;}
int requests=0,stages=0,binds=0;
Config read_request(lua_State*){++requests;return {};}
int respond(lua_State*,const char*,Config){return 1;}
bool fl_server_pack_stage(lua_State*){++stages;return true;}
void fl_server_pack_ready(lua_State*){}
int finish_server_pack(lua_State*){return 0;}
struct Simulation{lua_State* lua;};
struct Game{int lua=1,pushlstring=1;};
struct HostV2{int log=1,bin_dir=1;};
bool api_ok(const int*){return true;}
constexpr int INVALID=-1,BUSY=-6;
struct Cache{lua_State* owner=nullptr;}store;
''' + early + r'''
    // Fixture boundary immediately before the production code changes the cache.
    ++binds;c.owner=L;return 0;
}catch(...){return INVALID;}
int bind(lua_State* L,bool e){Simulation s{L};Game g{};HostV2 h{};return begin_cache(&s,&g,&h,e);}
bool attach(lua_State* L){return bind(L,false)==0;}
''' + fn + r'''
int main(){
    lua_State a{1},b{2};
    auto &active=fl_context_768999.vm.owner;
    if(luaopen_framelab_loading(&a)!=1||!owns||store.owner!=&a)return 2;
    active=&a;
    if(luaopen_framelab_loading(&a)!=1||!owns||store.owner!=&a)return 3;
    int r=requests,s=stages,k=binds;
    int wrong=luaopen_framelab_loading(&b);
    bool changed=store.owner!=&a||!owns||requests!=r||stages!=s||binds!=k||wrong!=0;
    store.owner=&a;
    bool early_changed=bind(&b,true)!=BUSY||store.owner!=&a;
    active=nullptr;store.owner=nullptr;
    bool reopen=luaopen_framelab_loading(&b)==1&&store.owner==&b&&owns;
    std::printf("{\"foreign_changed\":%d,\"early_changed\":%d,\"same_owner\":1,\"reopened\":%d}\n",int(changed),int(early_changed),int(reopen));
    return reopen?0:4;
}
'''
def main():
    p=argparse.ArgumentParser()
    p.add_argument("source",type=Path)
    p.add_argument("--cxx",default="g++")
    p.add_argument("--expect-old-failure",action="store_true")
    a=p.parse_args()
    root=a.source.resolve()
    with tempfile.TemporaryDirectory(prefix="frame-owner-") as scratch:
        f=Path(scratch)/"check.cpp"
        f.write_text(fixture(root),encoding="utf8")
        for role in ("client","server"):
            exe=f.with_name(role+".exe")
            cmd=[a.cxx,"-std=c++20","-I",str(root),str(f),"-o",str(exe)]
            if role=="client":cmd+=["-DFL_LOADING_CLIENT"]
            subprocess.run(cmd,check=True)
            res=json.loads(subprocess.check_output([str(exe)]))
            print(role,json.dumps(res))
            x=int(a.expect_old_failure)
            if res!=dict(foreign_changed=x,early_changed=x,same_owner=1,reopened=1):
                raise SystemExit("unexpected ownership result")
if __name__=="__main__":main()
