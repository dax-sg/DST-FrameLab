-- Isolated LuaJIT fixture. The mock host reports two native entry points.
-- The test never attaches to a running game or alters the host interpreter.
local function read(name)
    local f=assert(io.open(name,"rb"))
    local s=f:read("*a")
    f:close()
    return s
end
local checks=0
local function verify(test)
    checks=checks+1
    assert(test, "check "..checks)
end
local file,folder,rel="../mods/Alpha/scripts/test.lua","Alpha","scripts/test.lua"
local env=setmetatable({},{__index=_G});env._G=env
local mode,token,value,allowed,visible="0","initial",100,true,true
local report,events,marks,registry={},{},{},{}
local calls,prepared,policy=0,0,true
local function closure()
    return assert(loadstring("return "..value..", ...","@"..file))
end
local function host(path,...)
    calls=calls+1
    if not visible or path~=file then return nil,"host",nil end
    return closure()
end
local function exists(path,...)
    if path==file and visible then return 1 end
end
env.debug={getinfo=function(fn,...)
    if fn==host or fn==exists then return {what="C"} end
    return debug.getinfo(fn,...)
end}
env.ModManager={mods={{modname=folder,modinfo={version="1.0"}}}}
env.kleiregistermods=function() return 2,nil,7 end
registry.DSTFastTailModeV3=function() return mode end
local function control(cmd,path,a,b)
    events[cmd]=(events[cmd] or 0)+1
    if cmd=="index" or cmd=="sync" or cmd=="idle" then return "1" end
    if cmd=="stats" then return "features=0" end
    if cmd=="mark" then marks[path]=(marks[path] or 0)+1 end
    if cmd=="check" and path==file and (a==folder or a=="") and (b==rel or b=="") then return "ok" end
    if cmd=="next" and events.next==1 then return file end
    if cmd=="token" and path==file then return token,"plain","22" end
    if cmd=="prepare" and path==file and a==token then
        verify(tonumber(b)<=262144)
        prepared=prepared+1
        return closure(),"22"
    end
    if cmd=="compile" and path==file and a==token then return closure() end
end
local factory=setfenv(assert(loadstring(read("scripts/modcatalog.lua").."\nreturn mod_catalog")),env)()
local loader=factory(control,"0",registry,host,exists)
registry.DSTFastCatalogConnectV5(function(path) return policy and path==file end)
local first=loader.load(file,folder,rel)
verify(calls==1 and first()==100)
-- The replay path carries no arguments. Only the exact approved request
-- may consume this prepared function, even if a plain call is made first.
verify(loader.pump() and prepared==1)
local plain=loader.load(file)
verify(calls==2 and plain~=first and not marks.C)
local second=loader.load(file,folder,rel)
verify(marks.C==1 and second~=first and calls==2)
local a,b,c,d=second(133,nil,"ok")
verify(a==100 and b==133 and c==nil and d=="ok")
local before=events.token
local direct=loader.load(file,folder,rel)
verify(marks.D==1 and direct~=second and events.token==before)
verify(loader.prepare(file,folder,rel))
mode="1"
local fresh=loader.load(file,folder,rel)
verify(fresh~=direct and marks.C==1 and marks.D==2)
verify(loader.prepare(file,folder,rel))
token,value="changed",102
local other=loader.load(file,folder,rel)
verify(calls==3 and other()==102 and marks.C==1 and marks.D==2)
policy=false
verify(not loader.prepare(file,folder,rel))
verify(loader.load(file,folder,rel)()==102 and calls==4)
policy=true;visible=false
local function original(...) verify(select("#",...)==3 and select(2,...)=="host") end
original(loader.load(file,folder,rel))
visible=true
local count=calls
local x,y,z=env.kleiregistermods(env.ModManager.mods)
verify(x==2 and y==nil and z==7 and not loader.prepare(file,folder,rel))
verify(loader.load(file,folder,rel)()==102 and calls==count+1)
verify(loader.load(file,nil,nil)()==102 and calls==count+2)
original(loader.load("../mods/Other/scripts/test.lua"))
local compiler=assert(loadstring(read("scripts/chunks.lua").."\nreturn compiler"))()
for _,owner in ipairs({"lua51DS.dll","lua51DS_gengc.dll"}) do
    local probes=0
    local function forbidden() probes=probes+1;error("unexpected bytecode operation") end
    local source,status=compiler(closure,forbidden,forbidden,function(t) report[#report+1]=t end,"1",owner)
    local f,g=source(file),source(file)
    verify(f~=g and f()==102 and g()==102 and status().reason=="dst-policy" and probes==0)
end
print("PASS request shapes, VM policy, token, fresh closures, arguments, visibility, re-registration",checks)
