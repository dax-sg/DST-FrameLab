// Optional read-only test against an isolated game data tree.
#include "../src/lookup.hpp"
#include <iostream>
using namespace dst768513;
int main(int argc,char** argv){
    if(argc!=2)return 1;
    const auto dir=fs::absolute(argv[1]);
    Lookup x;x.init(dir);
    const std::string test="anim/scroll_arrow.zip";
    if(!x.enabled||!x.present(test)||x.linkedHits!=1)return 2;
    if(!x.present(test)||x.linkedHits!=2)return 3;
    for(auto name:{"anim/never_a_real_fixture.zip","anim/scroll_arrow.lua","anim/SCROLL_ARROW.zip",
          "anim/../scripts/main.lua","../mods/Other/scripts/init.lua","scripts/linked.lua"})
        if(x.present(name))return 4;
    SetEnvironmentVariableA("DSTFAST_LINKED_ASSETS","0");
    Lookup disabled;disabled.init(dir);
    if(disabled.present(test))return 5;
    std::cout<<"PASS local read-only junction, exact case, disabled, traversal, missing and non-resource\n";
}
