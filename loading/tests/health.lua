-- Run from loading/. The same harness runs against both roles and stock
-- Lua syntax with no jit library or loader in the simulated game globals.
local checks=0
local function check(x,why) checks=checks+1 assert(x,why or "assertion "..checks) end
local chunk=assert(loadfile("scripts/framelab_health.lua"))
for _,client in ipairs({true,false}) do
    local folder=client and "FrameLabClient" or "FrameLab"
    local role=client and "client" or "server"
    local v=client and "1.12.0" or "1.10.0"
    local b=client and 11200 or 11000
    local info={version=v}
    local files,selected={},{}
    local key="workshop-3444078585"
    local g={type=type,rawget=rawget,rawset=rawset,pcall=pcall,getfenv=getfenv,pairs=pairs,ipairs=ipairs,
        string=string,math=math,tostring=tostring,tonumber=tonumber,print=function() end,
        PLATFORM="WIN32_STEAM",APP_ARCHITECTURE="x64",APP_VERSION="768736",
        ModManager={GetEnabledModNames=function() return selected end},
        KnownModIndex={
            GetModNames=function() local l={} for k in pairs(files) do table.insert(l,k) end return l end,
            GetModInfo=function(_,id) return files[id] end,
        }}
    local env={GLOBAL=g,modinfo=info,modname=folder,FrameLabStatusRole=role,
        AddSimPostInit=function(fn) g.start=fn end,GetModConfigData=function(k) if k=="StatusPanel" then return 0 end end}
    setfenv(chunk,env)()
    check(client and env.FrameLabStatusUI.show==false or not client and not env.FrameLabStatusUI)
    local get=g.FrameLabHealth
    local function status(want)
        local d=g.c_framelab_health()
        check(d.status==want,d.status.." expected "..want)
        check(#d.pages==(client and 6 or 5))
        for _,page in ipairs(d.pages) do
            check(#page.rows<=9 and #page.rows>0)
            for _,row in ipairs(page.rows) do check(type(row.value)=="string" and row.key~="") end
        end
        return d
    end
    check(not status("missing").host_active)
    files[key]={version="3.7.0"}
    check(status("disabled").host_known)
    selected[1]=key
    check(status("no-handshake").host_enabled)
    g.APP_ARCHITECTURE="x32" status("platform") g.APP_ARCHITECTURE="x64"
    g.PLATFORM="LINUX_STEAM" status("platform") g.PLATFORM="WIN32_STEAM"
    local boot={version=v,folder=folder,stage="host-api",host=true}
    g["FrameLabBoot_"..role]=boot
    status("host-api")
    boot.stage="runtime"
    local k={version=v,native=false,reason_code="module",game_build=0}
    g.FrameLabCompatibility=function() return k end
    status("native")
    k.reason_code="game-layout" g.APP_VERSION=999999
    g.FrameLabLoadingStatus=function() return "join=1 jump=0" end
    check(status("profile").join)
    g.APP_VERSION="768736" k.reason_code="native-rejected" k.native_code=-54 status("host-api")
    k.reason_code=nil k.native_code=nil k.native=true k.native_build=b k.game_build=768736
    k.feature_mask=32769 k.physics_mode=0 k.skipped_steps=0
    g.FrameLabSaveStatus=function() return {state="ready",last={bytes=3145728,ms=12.5}} end
    check(status("ok").dll_version==v)
    info.version="1.5.3" check(status("restart").restart) info.version=v
    k.native_build=b-1 status("restart") k.native_build=b
    k.restart_required=true status("restart") k.restart_required=false
    k.skipped_steps=1 status("physics") k.skipped_steps=0
    k.disabled_mask=32768 k.fallback_count=1 status("partial")
    k.disabled_mask=0 k.fallback_count=0
    local copy="workshop-"..(client and "3856217180" or "3856217184")
    files[copy]={version=v} status("ok")
    selected[2]=copy status("duplicate") selected[2]=nil
    selected[2]="workshop-3853257361" status("ok")
    g.starvejit={version="1"} status("conflict") g.starvejit=nil
    g.DSTFastJump={Status=function() end} status("partial")
    g.DSTFastJump.FrameLabOwner="framelab.windows.v6"
    g.DSTFastJump.Diagnostics=function() return {cave_success=2,forest_success=1,successful=3,attempts=4,fallbacks=1,last_fallback="native_preflight"} end
    status("ok")
    for _,lang in ipairs({"en","fr","zh","zhr","zht","default"}) do
        g.locale=lang~="default" and lang or nil
        local d=get(true)
        local zh=lang:sub(1,2)=="zh"
        check(d.chinese==zh)
        check(d.label==(zh and "已生效" or "Running"))
        check(d.pages[1].title==(zh and "运行环境" or "Runtime"))
    end
    if client then
        k.r3_selected=true k.r3_ready=true
        k.wildrender_dll=true k.render_deferred=true
        check(status("shared").wild)
        k.wildrender_dll=false status("partial")
        k.render_deferred=false
        local hits=0
        g.FrameLabTweenSample=function(old) hits=hits+1 return {complete=true,joint_active=old~=nil,state="active"} end
        g.FrameLabSnapshot=function() return {r3={status=3,gles=2}} end
        g.FrameLabLoadingDiagnostics=function() return {anim_cap=1048576,anim_live=524288} end
        get(true) check(hits==0)
        g.TheWorld={} get(false) check(hits==0)
        local d=get(true) check(not d.sample.joint_active)
        d=get(true,d.sample) check(d.sample.joint_active and hits==2)
        check(d.pages[5].rows[6].value=="0.50 / 1.00")
        g.FrameLabLoadingDiagnostics=function() return {zip_hits=12353,fast_inflate=4117} end
        d=get(true)
        check(d.pages[2].rows[3].key=="Direct Lua / legacy ZIP")
        check(d.pages[5].rows[4].value=="12353 / 4117")
        g.locale="zh"
        d=get(true)
        check(d.pages[2].rows[3].key=="Lua 直调 / 旧解压入口")
        check(d.pages[5].rows[4].key=="压缩包命中 / 快速解压次数")
        check(d.pages[6].rows[9].value=="原生预检未通过")
        g.locale=nil
        check(d.pages[6].rows[5].value=="2 / 1")
        g.FrameLabTweenSample=error
        check(get(true).sample==nil)
    else
        g.TheWorld={ismastersim=true}
        g.start()
        check(g.c_framelab_shard().role=="server")
    end
    g.FrameLabSnapshot=error g.FrameLabSaveStatus=error
    status("partial")
    check(g.FrameLabHealth==get)
end
print("FrameLab health checks",checks)
