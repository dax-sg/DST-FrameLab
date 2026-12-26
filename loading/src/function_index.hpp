#pragma once
#include "ram_store.hpp"
#include <algorithm>
#include <string_view>
#include <string>

// Reviewed stock archives and exact text only. The engine still runs its
// own chunk, with its original source name and line numbers. No file changes.
// The only deferred work is the classification of a named function. Keep the
// original protected predicate, library traversal, alias order and save paths.
namespace dst768513::names {
inline constexpr std::string_view bundle{"\x2c\xa6\x90\xd9\xa8\x46\x7c\x8b\xb9\x2f\x8e\x19\x21\x0d\x29\xf7\x31\xfc\x31\xe4\x52\x9e\xdb\x66\xbd\x57\x25\x7a\x42\x0a\x6a\xa3",32};
// DST 768999 ships different ZIP containers for the game and dedicated
// installation. Both were checked member for member. Keep the 768736
// digest above for that build and retain each exact source check below.
inline constexpr std::string_view bundle_768999{"\xfd\x91\x8a\x5b\x40\x55\xb3\x0a\x0e\x1d\xa3\x87\x2f\x67\x14\x1b\x3a\x56\x98\x3e\x24\x2e\xe2\x1e\x94\x85\x41\x13\x13\x31\x81\x25",32};
inline constexpr std::string_view dedicated_768999{"\xd8\xbe\x19\xa6\x99\x0d\x25\x61\xa9\x17\xa8\x6f\xca\x96\x76\xa6\x04\xa1\x0b\xcf\x79\x1c\x8c\x47\x67\x15\xde\xf0\xd1\x5b\x72\x92",32};
inline constexpr bool accepts_bundle(std::string_view value) noexcept {
    return value==bundle || value==bundle_768999 || value==dedicated_768999;
}
static_assert(accepts_bundle(bundle) && accepts_bundle(bundle_768999) &&
              accepts_bundle(dedicated_768999) && !accepts_bundle({}) &&
              !accepts_bundle(bundle_768999.substr(0,31)));
inline constexpr std::string_view body{"\xaf\xa4\x4c\x96\x52\xee\x0a\xcd\x41\x62\x9b\x14\x3b\xdc\x94\x52\x67\x61\x55\x2b\x9e\x89\x64\x8a\x79\x88\x43\x82\x70\x19\x1d\xa0",32};

// Inserted as a single line before the original classification loop. Both
// tables have weak keys, so an unreferenced replaced mod function cannot be
// kept alive. Never retain a dump result, change a global or expose callbacks.
// Unsupported APIs or library shapes leave the original predicate in charge.
inline constexpr std::string_view collector=R"FLINDEX(
local function fl_prepare(dest)
    local info=type(debug)=="table" and rawget(debug,"getinfo")
    if type(info)~="function" or type(string)~="table" then return nil end
    local test,probe,write=pcall,string.dump,rawset
    local function native(fn)
        return type(fn)=="function" and info(fn,"S").what=="C"
    end
    if not native(info) or not native(test) or not native(probe)
        or not native(write) or not native(pairs) or not native(type)
        or not native(setmetatable) or not native(rawget) then return nil end
    local pending=setmetatable({},{__mode="k"})
    local function lookup(tab,fn)
        local label=pending[fn]
        if label==nil then return nil end
        local valid=test(probe,fn)
        pending[fn]=nil
        if not valid then write(tab,fn,label) return label end
    end
    local function collect(prefix,key,fn)
        local kt=type(key)
        if kt~="string" and kt~="number" then return false end
        pending[fn]=prefix..key
        return true
    end
    setmetatable(dest,{__index=lookup,__mode="k"})
    return collect
end
local fl_checked,fl_collect=pcall(fl_prepare,c_functions)
if not fl_checked then fl_collect=nil end
)FLINDEX";

inline bool build(std::string_view archive, std::string_view source, std::string& result) {
    if(!accepts_bundle(archive) || source.size()!=10369 || ram::digest(source)!=body)return false;
    constexpr std::string_view decl="local c_functions = {}";
    constexpr std::string_view pred="not pcall(string.dump, v) then";
    const auto line=source.find(decl);
    const auto at=source.find(pred);
    if(line==source.npos || at==source.npos || at<=line+decl.size())return false;
    std::string compact(collector);
    std::replace(compact.begin(),compact.end(),'\n',' ');
    std::string value;
    value.reserve(source.size()+compact.size()+64);
    value.append(source.substr(0,line+decl.size()));
    value.append(compact);
    value.append(source.substr(line+decl.size(),at-line-decl.size()));
    value.append("not (fl_collect and fl_collect(lib,k,v) or pcall(string.dump, v)) then");
    value.append(source.substr(at+pred.size()));
    result.swap(value);
    return true;
}
}
