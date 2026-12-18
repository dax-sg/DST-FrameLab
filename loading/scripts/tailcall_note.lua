-- jit.util.disabletailcall is a DST extension. Standard LuaJIT may
-- have jit.util without this function. Never request/load jit.util here.
local note = ...
if type(note) ~= "function" or type(package) ~= "table" then return "0" end
local pcall, rawget, rawset, type = pcall, rawget, rawset, type
local pkg, loaded, preload = package, package.loaded, package.preload
if type(loaded) ~= "table" or type(preload) ~= "table" then return "0" end
local reg
if type(debug)=="table" and type(debug.getregistry)=="function" then
    local ok, t = pcall(debug.getregistry)
    if ok and type(t)=="table" then reg=t end
end
-- Reattachment in the same VM must not stack wrappers or reset the mode.
if not reg or rawget(reg,"DSTFastTailModeV3") ~= nil then return "0" end

local mode, library, installed, waiting = "0"
local key = "jit.util"
local function current()
    -- A dynamic callback can have side effects or different results per
    -- script. Only the real Lua compiler should run it. Bypass cached code.
    if rawget(reg,"LJ_DS_dynamic_tailcall_cb") then return nil end
    if package~=pkg or rawget(pkg,"loaded")~=loaded or rawget(pkg,"preload")~=preload then return nil end
    local u = rawget(loaded,key)
    if library then
        if library~=u or rawget(library,"disabletailcall")~=installed then return nil end
    elseif u or rawget(preload,key)~=waiting then
        return nil
    end
    return mode
end
local function wrap(u)
    if type(u)~="table" then mode=nil return false end
    if library==u and rawget(u,"disabletailcall")==installed then return true end
    local fn=rawget(u,"disabletailcall")
    library, installed = u, nil
    if fn==nil then return false end
    if type(fn)~="function" then mode=nil return false end
    local function completed(v,...)
        mode=(v==true and "1") or (v==false and "0") or nil
        -- Keep the original HostV2 boolean first. The second argument can be
        -- read by the minimal client Lua API without lua_toboolean.
        pcall(note,v==true,mode or "?")
        return ...
    end
    installed=function(...)
        -- Only successful calls affect a cached chunk. Preserve all the
        -- original results (including nils) and propagate original errors.
        local v=...
        return completed(v,fn(...))
    end
    rawset(u,"disabletailcall",installed)
    return true
end
local watched=false
local u=rawget(loaded,key)
if u then
    watched=wrap(u)
    -- When an existing DS runtime attached us late, disabletailcall might
    -- already have run. Its value cannot be queried from standard Lua.
    if watched then mode=nil end
else
    local open=rawget(preload,key)
    if type(open)=="function" then
        local function finish(...)
            local module=...
            wrap(module or rawget(loaded,key))
            return ...
        end
        waiting=function(...) return finish(open(...)) end
        rawset(preload,key,waiting)
        watched=true
    end
end
rawset(reg,"DSTFastTailModeV3",current)
return watched and "1" or "0"
