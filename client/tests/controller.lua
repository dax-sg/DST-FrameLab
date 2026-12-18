-- Standalone LuaJIT tests for the actual plugin entry. No DLL or game required.
local path = "localmod/FrameLabClient/plugin_main.lua"
local count=0
local function check(condition,label)
    count=count+1
    assert(condition,label)
end
local function run(opt)
    local probes=0
    local state={[0]=1,[16]=1,[36]=1,[48]=1,[73]=1}
    for k,v in pairs(opt.state or {}) do state[k]=v end
    local function query(k)
        if k==80 then probes=probes+1 return opt.mask or 2047 end
        return state[k] or 0
    end
    local function previous(p,resolve,user,...)
        if not p then return user,... end
        if p.assets and resolve then
            for _,a in ipairs(p.assets) do
                local first,second,third=resolve(p,a,1,2)
                check(first==true and second==nil and third==1,"resolver return tuple")
                a.tag=a.param
            end
        end
        if opt.fail then error(opt.fail,0) end
        return user,...
    end
    local function noop() end
    local g=setmetatable({RegisterPrefabsImpl=previous,ALT_RENDERPATH=opt.alt or 1,
        print=noop,CWD="C:/Example/data",TheSim={GetTick=function()return 42 end},
        softresolvefilepath=function(file,force,first)
            check(force==true and first=="search/","resolver context")
            if opt.throw then error("test lookup error") end
            if file==opt.shadow then return "other/"..file end
            if file==opt.missing then return nil end
            return file
        end,package={loadlib=function(_,symbol)
            if symbol=="luaopen_framelab_loading" then return function()return "fixture" end end
            return function() return query end
        end}},{__index=_G})
    local owner={modname="FrameLabClient",GetModConfigData=function(key,client)
        if key:match("^Fast") or key=="CpuSplit" then return nil end
        check(key=="AnimationBatch" and client==true,"read only local setting")
        if opt.bad then error("no config") end
        return opt.mode
    end}
    if opt.unknown then owner.GetModConfigData=nil end
    local function plugin()
        local fn=dofile("tests/package_entry.lua")(path)
        setfenv(fn,setmetatable({GLOBAL=g,print=noop},{__index=_G}))
        fn({has_luajit=true,is_windows=true,is_client=not opt.server,mod_env=owner})
    end
    plugin()
    local handler=g.RegisterPrefabsImpl
    plugin()
    check(handler==g.RegisterPrefabsImpl,"no double wrapping")
    if opt.off then
        check(handler==previous and probes==(opt.mask~=nil and 1 or 0),"disabled or incompatible")
        return
    end
    check(handler~=previous and probes==1,"one asset selection per context")
    local function asset(file,t,v) return {file="anim/"..file..".zip",type=t or "ANIM",param=v} end
    local a,b,c=asset("spider_build"),asset("spider_warrior_build"),asset("bee_build")
    local d,e,f=asset("spider_build","ATLAS"),asset("frog","ANIM",0),asset("modded")
    local p={assets={a,b,c,d,e,f},search_asset_first_path="search/"}
    local function resolve(k,obj,x,y)
        check(k==p and x==1 and y==2,"resolver arguments")
        if opt.late and obj==a then obj.file="other/spider_build.zip" end
        if opt.explicit and obj==b then obj.param=6 end
        return true,nil,1
    end
    local ok,u,v,w=pcall(handler,p,resolve,41,nil,43)
    check(a.param==nil and b.param==(opt.explicit and 6 or nil) and c.param==nil,"restore shared assets")
    if opt.fail then
        check(not ok and u==opt.fail,"propagate original error")
        return
    end
    check(ok and u==41 and v==nil and w==43,"register arguments and returns")
    local hits=(a.tag==1 and 1 or 0)+(b.tag==1 and 2 or 0)+(c.tag==1 and 4 or 0)
    check(hits==opt.expect,"eligible builds and redirects")
    check(d.tag==nil and e.tag==0 and f.tag==nil,"leave foreign, explicit and unknown assets")
    local snap=g.FrameLabSnapshot()
    check(snap.batch_mode==opt.mode and snap.batch_files==opt.files,"snapshot")
    check(snap.batch_registered==((a.tag==1 and 1 or 0)+(b.tag==1 and 1 or 0)+(c.tag==1 and 1 or 0)),"tag count")
    check(handler(nil,nil,12)==12,"forward unrelated calls")
    g.c_framelab()
    g.c_framelab()
end
for _,v in ipairs({{mode=0},{mode=3},{mode="1"},{bad=true},{unknown=true},{server=true},{alt=2},
    {mode=1,mask=0},{mode=2,mask=4},{mode=1,state={[16]=0}},{mode=1,state={[48]=0}},
    {mode=1,state={[36]=2,[48]=2}},{mode=1,state={[73]=0}}}) do v.off=true run(v) end
run{mode=1,expect=7,files=11}
run{mode=2,expect=3,files=2}
run{mode=1,mask=2045,expect=5,files=10}
run{mode=1,mask=5,expect=5,files=2}
run{mode=1,shadow="anim/ds_spider_basic.zip",expect=4,files=11}
run{mode=1,shadow="anim/bee_build.zip",expect=3,files=11}
run{mode=1,shadow="shaders/anim_skinned.ksh",expect=0,files=11}
run{mode=1,missing="anim/ds_spider_warrior.zip",expect=5,files=11}
run{mode=1,throw=true,expect=0,files=11}
run{mode=1,late=true,explicit=true,expect=4,files=11}
run{mode=1,fail={}}
print("Lua controller: "..count.." checks passed")
