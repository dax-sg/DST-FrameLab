#pragma once
#include "function_index.hpp"
#include <string>
#include <string_view>

// Pin this adapter to the reviewed stock script and the matching read-only
// ZIP. No mod directory, metadata result or Lua reference survives the call.
namespace fl11::directory {
inline constexpr std::string_view body{"\x34\x6e\xbf\xfb\x29\x33\x81\xa0\xb4\xb5\xa5\x8b\xe1\xd5\x44\xae\x32\x9f\xd9\xd9\x87\xe4\x00\xd6\xe8\x3f\xd3\xc8\xa6\x14\x9e\xff",32};
inline constexpr std::string_view helper=R"FL(
 local fl_set,fl_has,fl_pairs=nil,nil,nil
 local function fl_present(key)
   if fl_set and fl_has==table.contains and fl_pairs==pairs and type(key)=="string" then return fl_set[key] end
   return table.contains(modnames,key)
 end
 if type(pcall)=="function" then pcall(function()
   local d=rawget(_G,"debug")
   local info=type(d)=="table" and rawget(d,"getinfo")
   local contains=type(table)=="table" and rawget(table,"contains")
   local function native(f) return type(f)=="function" and info(f,"S").what=="C" end
   if type(info)=="function" and type(contains)=="function" and native(info)
      and native(pairs) and native(next) and native(getmetatable)
      and type(modnames)=="table" and not getmetatable(modnames) and #modnames>=32
      and type(self.savedata.known_mods)=="table" and not getmetatable(self.savedata.known_mods)
      and type(self.forceddirs)=="table" and not getmetatable(self.forceddirs)
      and native(TheSim.GetModDirectoryNames) and native(getfenv) and getfenv(contains)==_G then
     local meta=info(contains,"S")
     if meta.what=="Lua" and meta.linedefined==121 and meta.lastlinedefined==130
        and (meta.source=="@scripts/util.lua" or meta.source=="scripts/util.lua"
             or meta.source=="@scripts\\util.lua" or meta.source=="scripts\\util.lua") then
       local seen={}
       for _,v in next,modnames do
         if type(v)~="string" then seen=nil break end
         seen[v]=true
       end
       fl_set,fl_has,fl_pairs=seen,contains,pairs
     end
   end
 end) end
)FL";
inline bool build(std::string_view archive,std::string_view text,std::string& out,bool trace=false) {
    if(!dst768513::names::accepts_bundle(archive) || text.size()!=41568 ||
       dst768513::ram::digest(text)!=body)return false;
    constexpr std::string_view anchor="local modnames = TheSim:GetModDirectoryNames()";
    constexpr std::string_view test="table.contains(modnames, modname)";
    constexpr std::string_view after="if moddata.temp_enabled then";
    const auto a=text.find(anchor), b=text.find(test), c=text.find(after,b);
    if(a==text.npos || b==text.npos || c==text.npos || a+anchor.size()>=b || c<=b)return false;
    // Retain original line numbers. Metamethods, a changed predicate or a
    // custom enumerator always go via the original test. Drop the set before
    // the first reentrant metadata load inside the membership loop.
    std::string init(helper);
    std::replace(init.begin(),init.end(),'\n',' ');
    if(trace) init.append(R"FL( if type(pcall)=="function" then pcall(function() print("[FL11_DIRECTORY] used="..(fl_set and 1 or 0).." size="..#modnames) end) end )FL");
    std::string result;
    result.reserve(text.size()+init.size()+240);
    result.append(text.substr(0,a+anchor.size()));
    result.append(init);
    result.append(text.substr(a+anchor.size(),b-a-anchor.size()));
    result.append("fl_present(modname)");
    result.append(text.substr(b+test.size(),c+after.size()-b-test.size()));
    result.append(" fl_set=nil ");
    result.append(text.substr(c+after.size()));
    out.swap(result);
    return true;
}
}
