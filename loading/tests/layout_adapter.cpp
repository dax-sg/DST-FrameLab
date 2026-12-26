// Offline helper. No game links, resources, downloads or disk cache.
#include "layout_runs.hpp"
#include "function_index.hpp"
#include <cstring>
#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C"
#endif
EXPORT size_t encode(const char* key,const char* bytes,size_t len,char* dst,unsigned* counts) {
    fl8::layout::Size v{};
    std::string s;
    if(!fl8::layout::prepare(dst768513::names::bundle,key,{bytes,len},s,v))return 0;
    if(s.size()>=len)return len+1;
    std::memcpy(dst,s.data(),s.size());
    counts[0]=v.cells;counts[1]=v.zeros;counts[2]=v.runs;
    return s.size();
}
EXPORT int negative(){
    std::string t="return {\n      name = \"BG_TILES\",\n      data = {";
    for(int i=0;i<650;++i)t+="0, ";
    t+="0} }";
    auto name="scripts/map/static_layouts/sample.lua";
    using namespace dst768513::names;
    fl8::layout::Size info{1,2,3};
    std::string out="safe";
    auto miss=[&](auto a,auto n,const auto& s){
        return !fl8::layout::prepare(a,n,s,out,info) && out=="safe" &&
            info.cells==1 && info.zeros==2 && info.runs==3;
    };
    if(!miss("",name,t)||!miss(bundle,"scripts/main.lua",t)||
       !miss(bundle,"scripts/map/static_layouts/../other.lua",t)||
       !miss(bundle,name,"return {}")||!miss(bundle,name,t+t))return 0;
    for(const auto* p:{"1+1","[1]=2","nil","1.0","x","-4","53","00","1 1",",0","\r ","1e5","true","\"1\"","0;0","0,,"}){
        auto bad=t;
        bad.replace(bad.rfind("0}"),1,p);
        if(!miss(bundle,name,bad))return 0;
    }
    // Complete 4-token groups on the cell ceiling; separators and CRLF
    // after a group must have exactly the same validity as scalar parsing.
    for(const auto* suffix:{"0, 0, 0, 0, 00","0, 0, 0, 0, 53","0, 0, 0, 0, ,","0, 0, 0, 0, \r0"}){
        auto bad=t;
        bad.replace(bad.rfind("0}"),1,suffix);
        if(!miss(bundle,name,bad))return 0;
    }
    auto large=t.substr(0,t.find("data = {")+8);
    for(size_t i=0;i<524288;++i)large+="0, ";
    auto over=large+"0, 0, 0, 0, } }";
    if(!miss(bundle,name,over)||!miss(bundle,name,large+"0} }"))return 0;
    if(!fl8::layout::prepare(bundle,name,large+"\r\n} }",out,info)||
       info.cells!=524288||info.zeros!=524288||info.runs!=1)return 0;
    return fl8::layout::prepare(bundle,name,t,out,info) && info.cells==651;
}