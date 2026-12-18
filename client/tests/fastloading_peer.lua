-- Optional integration fixture for BB-GOAT/dst_fastloading 1.3.1.
-- Run from client/ using a vetted local directory. The test loads only the
-- peer's Lua entry and migration handler. No networking or disk index.
local dir=assert(arg[1],"path to local dst_fastloading").."/"
local cases=0
local function run(enabled,first)
    local name="workshop-3833494568"
    local folder="workshop-3856217180"
    local g=setmetatable({print=function()end,rawget=rawget,setmetatable=setmetatable},{__index=_G})
    local installed,called,join,jump,warm
    local active={folder,name}
    if first then active[1],active[2]=active[2],active[1] end
    g.ModManager={GetEnabledModNames=function()return active end}
    g.GetModConfigData=function(key,id,client)
        assert(id==name and key=="fast_migration" and client==true)
        return enabled
    end
    local function stock(...) called=(called or 0)+1 return ... end
    for _,key in ipairs({"MigrateToServer","SimReset","SerializeUserSession","OnNetworkDisconnect",
        "IsMigrating","DeactivateWorld","DoRestart","GetTimeRealSeconds","InGamePlay","c_connect"}) do
        g[key]=stock
    end
    local peer={GLOBAL=g,print=g.print,type=type,ipairs=ipairs,string=string,tostring=tostring,
        GetModConfigData=function(key) return key=="fast_migration" and enabled end,
        require=function(module) assert(module=="screens/redux/connectingtogamepopup") return {} end,
        AddSimPostInit=function(cb) assert(not installed) installed=cb end}
    peer.env=peer
    peer.modimport=function(path)
        assert(path=="main/migration_runtime.lua")
        setfenv(assert(loadfile(dir..path)),peer)()
    end
    setfenv(assert(loadfile(dir.."modmain.lua")),peer)()
    assert((installed~=nil)==enabled and g.MigrateToServer==stock)
    local owner={modname=folder,GetModConfigData=function(key)
        if key=="FastJump" or key=="FastJoin" then return 1 end
    end}
    local ctx={is_windows=true,is_client=true,has_luajit=true,mod_env=owner,
        injector={DS_LUAJIT_get_workshop_dir=function()return "F:/fixture/content/322330" end}}
    g.package={loadlib=function(_,symbol)
        if symbol=="luaopen_framelab_prewarm" then return function()warm=true return true end end
        if symbol=="luaopen_framelab_loading" then
            return function(j,k) join,jump=j,k return "join="..j.." jump="..k end
        end
        assert(symbol=="luaopen_framelab_dst_768513")
        return function() return -59 end
    end}
    local env=setmetatable({GLOBAL=g},{__index=_G})
    setfenv(dofile("tests/package_entry.lua")("localmod/FrameLabClient/plugin_main.lua"),env)(ctx)
    assert(warm and join==1 and jump==(enabled and 0 or 1))
    if installed then installed() end
    assert((g.MigrateToServer~=stock)==enabled)
    -- No world in the fixture. The real peer must forward once in this case.
    local a,b,c,d,e=g.MigrateToServer("loopback",1,nil,"id","arg")
    assert(called==1 and a=="loopback" and b==1 and c==nil and d=="id" and e=="arg")
    cases=cases+1
end
for _,on in ipairs({false,true}) do run(on,false) run(on,true) end
print("Fastloading migration ownership cases",cases)
