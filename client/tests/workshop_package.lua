-- Exercise the staged folders through the upstream LuaJIT2 package loader.
-- Arguments: package_load.lua, client directory, server directory.
local host = assert(loadfile(assert(arg[1])))()
local count = 0
for _,client in ipairs({true,false}) do
    local base = assert(arg[client and 2 or 3]).."/"
    local id = client and "3856217180" or "3856217184"
    local mod = client and "framelab.windows.client" or "framelab.windows.world"
    local dll = client and "FrameLabClient.dll" or "FrameLabWorld.dll"
    local version = client and "1.15.0" or "1.12.0"
    local function read(file)
        assert(not file:find("[/\\]"))
        local f = assert(io.open(base..file,"rb"))
        local data = f:read("*a")
        f:close()
        return data
    end
    local manifest = read("plugin.json")
    assert(manifest:match('"id"%s*:%s*"([^"]+)"') == mod)
    local entry = assert(manifest:match('"entry"%s*:%s*"([^"]+)"'))
    local info = {}
    assert(loadstring(read("framelab_world.lua"), "@framelab_world.lua"))
    setfenv(assert(loadstring(read("modinfo.lua"))),info)()
    assert(info.version==version and info.client_only_mod==client)
    assert(info.server_only_mod==not client and not info.all_clients_require_mod)
    assert(info.icon=="modicon.tex" and info.icon_atlas=="modicon.xml")
    assert(read(info.icon_atlas):find('name="modicon.tex"',1,true) and read(info.icon):sub(1,4)=="KTEX")
    assert(read(dll):sub(1,2)=="MZ")
    for _,mode in ipairs({"default","off","override","stale"}) do
        local config = {}
        for _,o in ipairs(info.configuration_options) do
            assert(config[o.name]==nil)
            local selected = false
            for _,value in ipairs(o.options) do
                if value.data==o.default then selected=true end
            end
            assert(selected and o.label)
            config[o.name]=o.default
        end
        assert(config.FastJoin==1 and config.CpuSplit==0 and config.FastProfile==0 and config.LargeSaveMode==1)
        if client then
            assert(config.FastJump==0 and config.FastWorkers==2 and config.FastAssets==1)
            assert(config.FastMemory==256 and config.HighViewBloom==0)
        else
            assert(config.FastJump==nil and config.FastAssets==nil)
        end
        if mode=="off" then config.FastJoin=0 end
        if mode=="override" and client then
            config.FastJump,config.FastAssets,config.FastWorkers,config.FastMemory=1,0,4,128
        end
        if mode=="stale" then config={} end
        local owner={modname="workshop-"..id,GetModConfigData=function(n,is_client)
            assert(is_client==client)
            return config[n]
        end}
        local events,args={},nil
        local function note(key) events[#events+1]=key end
        local g=setmetatable({print=function()end},{__index=_G})
        g.package={loadlib=function(file,symbol)
            assert(file=="F:/custom/content/322330/"..id.."/"..dll)
            if symbol=="luaopen_framelab_prewarm" then
                return function(...) note("prewarm") return true end
            elseif symbol=="luaopen_framelab_loading" then
                return function(...) args={...} note("loader") return "mock" end
            end
            assert(symbol=="luaopen_framelab_dst")
            return function(c) assert(c==client) note("engine") return -59 end
        end}
        local descriptor={is_client=client,is_windows=true,has_luajit=true,config={},
            requires={"vm.luajit"},provides={},root=base,entry_file=entry}
        local api={read=function(name) note(name) return read(name) end,
            new_environment=function(env)
                assert(env==owner)
                return setmetatable({GLOBAL=g},{__index=_G})
            end,
            native_services={},injector={DS_LUAJIT_get_workshop_dir=function()
                return "F:/custom/content/322330/"
            end}}
        local result,err=host.run_lua_face(descriptor,owner,api)
        assert(result=="ran",tostring(err))
        local expected=entry..(mode=="off" and "," or ",prewarm,").."framelab_runtime.lua,loader,engine"
        assert(table.concat(events,",")==expected and args and #args==(client and 6 or 7))
        assert(args[1]==(mode=="off" and 0 or 1) and args[6]==0)
        if client then
            local changed=mode=="override"
            assert(args[2]==(changed and 1 or 0) and args[3]==(changed and 0 or 1))
            assert(args[4]==(changed and 4 or 2) and args[5]==(changed and 128 or 256))
        else
            assert(args[2]+args[3]+args[4]+args[5]==0 and args[7]==1)
        end
        count=count+1
    end
end
print("Workshop package reader scenarios",count)
