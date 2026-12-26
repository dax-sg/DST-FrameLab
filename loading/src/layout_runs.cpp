#include "layout_runs.hpp"
#include "function_index.hpp"
#include <charconv>
#include <cstring>

namespace fl8::layout {
namespace {
constexpr std::string_view prefix="scripts/map/static_layouts/";
constexpr std::string_view marker="\n      data = {";
constexpr std::string_view decoder=
    "(function() local a={";
constexpr std::string_view finish=
    "} local t={} local i=1 for j=1,#a do local v=a[j] "
    "if v<0 then for k=i,i-v-1 do t[k]=0 end i=i-v "
    "else t[i]=v i=i+1 end end return t end)()";
constexpr bool digit(char c) { return c>='0' && c<='9'; }
constexpr bool blank(char c) { return c==' ' || c=='\n' || c=='\r' || c=='\t'; }
}
// This is plain Lua source. Preserve the file label, line count, outer
// constructors, every metadata field, and the order of module execution.
// A run is strictly negative so that even a single zero is unambiguous.
// Reject unknown input instead of attempting to interpret Lua syntax.
bool prepare(std::string_view archive, std::string_view name, std::string_view source,
             std::string& out, Size& size) noexcept try {
    if(!dst768513::names::accepts_bundle(archive) || !name.starts_with(prefix) ||
       !name.ends_with(".lua") || name.size()>256 || name.find("..")!=name.npos ||
       source.size()<1500 || source.size()>(2u<<20) || !source.starts_with("return {"))return false;
    const auto pos=source.find(marker);
    if(pos==source.npos || source.find(marker,pos+1)!=source.npos ||
       source.find("name = \"BG_TILES\"")>=pos)return false;
    const auto start=pos+marker.size();
    const auto end=source.find('}',start);
    if(end==source.npos || end-start<1450)return false;
    Size candidate{};
    unsigned pending=0,newlines=0;
    std::string tmp;
    tmp.reserve(source.size()-end+start+(end-start)/4);
    tmp.append(source.substr(0,start-1));
    tmp.append(decoder);
    const auto pre=tmp.size();
    auto flush=[&](){
        if(pending>4){
            ++candidate.runs;
            char number[16];
            auto result=std::to_chars(number,number+sizeof(number),pending);
            tmp.push_back('-');tmp.append(number,result.ptr);tmp.push_back(',');
        }else for(unsigned i=0;i<pending;++i)tmp.append("0,");
        pending=0;
    };
    bool need=true;
    for(size_t i=start;i<end;){
        const char c=source[i];
        // Whole tokens only. No newline, leading digit, trailing separator
        // or range check is elided. Non-canonical input uses the scalar path.
        constexpr std::string_view group="0, 0, 0, 0, ";
        if(c=='0' && need && end-i>=group.size() &&
           std::memcmp(source.data()+i,group.data(),group.size())==0){
            if(candidate.cells>524288-4)return false;
            candidate.cells+=4;candidate.zeros+=4;pending+=4;
            i+=group.size();
        }else if(blank(c)){
            if(c=='\n')++newlines;
            if(c=='\r' && (i+1>=end || source[i+1]!='\n'))return false;
            ++i;
        }else if(c==',' && !need){
            need=true;++i;
        }else if(need && digit(c)){
            const auto at=i;
            unsigned value=0;
            do{
                value=value*10+unsigned(source[i++]-'0');
                if(value>52)return false;
            }while(i<end && digit(source[i]));
            if((i-at>1 && c=='0') || ++candidate.cells>524288)return false;
            if(value==0){
                ++pending;++candidate.zeros;
            }else{
                flush();tmp.append(source.substr(at,i-at));tmp.push_back(',');
            }
            need=false;
        }else return false;
    }
    flush();
    if(candidate.cells<500 || !candidate.runs || candidate.zeros*2<candidate.cells ||
       (tmp.size()-pre+finish.size()+decoder.size()+newlines)*2>=end-start)return false;
    tmp.append(finish);
    tmp.append(newlines,'\n');
    tmp.append(source.substr(end+1));
    size=candidate;
    out.swap(tmp);
    return true;
} catch(...) {return false;}
}
