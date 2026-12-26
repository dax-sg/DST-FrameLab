#include "vm_owner.hpp"
#include <cstdio>
#include <initializer_list>
struct lua_State { int marker; };
extern "C" {
#define FL_BUILD(id) FlNativeContext fl_context_##id{};
#include "../../profiles/variants.def"
#undef FL_BUILD
}
#define CHECK(test) do { if(!(test)) { std::fprintf(stderr,"vm owner: %d\n",__LINE__);return 1; } } while(0)
int main(){
    lua_State a{1},b{2};
    FlNativeContext* const slots[]={
#define FL_BUILD(id) &fl_context_##id,
#include "../../profiles/variants.def"
#undef FL_BUILD
    };
    CHECK(!fl8::accepts_loader_vm(nullptr));
    for(auto* c:slots){
        CHECK(fl8::accepts_loader_vm(&a));
        CHECK(fl8::accepts_loader_vm(&b)); // public loader without native binding
        CHECK(!c->vm.owner);
        for(int abi:{1,2}){
            c->vm.abi=abi;
            c->vm.owner=&a;
            CHECK(fl8::accepts_loader_vm(&a));
            CHECK(!fl8::accepts_loader_vm(&b));
            CHECK(c->vm.owner==&a && c->vm.abi==abi);
            c->vm.owner=nullptr; // matching close, then ReloadSim
            CHECK(fl8::accepts_loader_vm(&b));
            c->vm.owner=&b;
            CHECK(!fl8::accepts_loader_vm(&a));
            CHECK(fl8::accepts_loader_vm(&b));
            c->vm={};
        }
    }
    std::puts("owner guard: all profiles and both ABIs passed");
}
