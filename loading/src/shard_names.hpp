#pragma once
// Use only in the second stock server VM. The game's searcher still chooses
// the file, compiles the original and records its timestamp. A matching load
// can then use the same reviewed name collector as the client. Do not install
// a preload module, change the host's loader, or write to package.loaded.
namespace dst768513::names {
inline constexpr char next_world[] = R"FLBOOT(
local candidate=...
local raw,put,t,meta,select,protect=rawget,rawset,type,getmetatable,select,pcall
local g=_G
local pkg,dbg=raw(g,"package"),raw(g,"debug")
local glob=raw(g,"getfenv")
if t(pkg)~="table" or t(dbg)~="table" or t(glob)~="function" or
    t(raw(dbg,"getinfo"))~="function" or t(candidate)~="function" or
    raw(g,"WORLDGEN_MAIN")~=nil or raw(g,"DataDumper")~=nil or
    raw(g,"DSTFastLoading")~=nil or raw(g,"starvejit")~=nil or
    t(raw(g,"TheSim"))~="userdata" or t(raw(g,"RequiredFilesForReload"))~="table" then return "guard" end
local loaders,loaded,preload=raw(pkg,"loaders"),raw(pkg,"loaded"),raw(pkg,"preload")
if t(loaders)~="table" or meta(loaders)~=nil or t(loaded)~="table" or
    t(preload)~="table" or raw(loaded,"dumper")~=nil or raw(preload,"dumper")~=nil then return "foreign" end
local original=raw(loaders,2)
local info=dbg.getinfo
local function stock(fn,path,what,first,last)
    if t(fn)~="function" or glob(fn)~=g then return false end
    local s=info(fn,"S")
    if not s or s.what~=what or (first and (s.linedefined~=first or s.lastlinedefined~=last)) then return false end
    local source=s.source:gsub("\\","/"):gsub("^@",""):gsub("^%./","")
    return source==path
end
if not stock(original,"scripts/main.lua","Lua",129,152) then return "searcher" end
local k=raw(g,"kleiloadlua")
if t(k)~="function" or info(k,"S").what~="C" then return "loader" end
local function same()
    return raw(g,"kleiloadlua")==k and raw(g,"package")==pkg and raw(pkg,"loaders")==loaders
       and raw(g,"DataDumper")==nil and raw(g,"WORLDGEN_MAIN")==nil and
       raw(g,"DSTFastLoading")==nil and raw(g,"starvejit")==nil and
       raw(pkg,"loaded")==loaded and raw(pkg,"preload")==preload and raw(preload,"dumper")==nil and
       raw(g,"debug")==dbg and raw(dbg,"getinfo")==info
end
local intercept
local function checked(...)
    if select("#",...)==1 and same() and raw(loaders,2)==original then
        local fn=...
        local ok,valid=protect(stock,fn,"scripts/dumper.lua","main")
        if ok and valid then return candidate end
    end
    return ...
end
local budget=640
intercept=function(...)
    local id=...
    budget=budget-1
    if raw(loaders,2)~=intercept then return original(...) end
    if id=="dumper" or id=="input" or budget<=0 or not same() then
        put(loaders,2,original)
        if id=="dumper" and select("#",...)==1 and budget>0 and same() then
            return checked(original(...))
        end
    end
    return original(...)
end
put(loaders,2,intercept)
return "armed"
)FLBOOT";
}
