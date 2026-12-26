-- Run from loading/. The same harness runs against both roles and stock
-- Lua syntax with no jit library or loader in the simulated game globals.
local checks=0
local function check(x,why) checks=checks+1 assert(x,why or "assertion "..checks) end
local chunk=assert(loadfile("scripts/framelab_health.lua"))
for _,client in ipairs({true,false}) do
    local folder=client and "FrameLabClient" or "FrameLab"
    local role=client and "client" or "server"
    local v=client and "1.15.0" or "1.12.0"
    local b=client and 11500 or 11200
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
    check(not g.c_framelab_modules().ready)
    g.FrameLabModuleMetric=function(k)
        return ({[1300]=13,[1301]=2,[1302]=1,[1303]=2.25,[1304]=5,[1357]=4,[1380]=4,[1406]=-2})[k] or 0
    end
    for _,lang in ipairs({"en","zh","zhr","zht"}) do
        g.locale=lang
        local m=g.c_framelab_modules()
        check(m.ready and m.rounds==2 and m.pages==4 and m.sites==5 and m.role==role)
        check(#m.native==13 and #m.loading==6 and m.native[1].ms==2.25)
        check(m.native[12].status==(lang=="en" and "yield" or "让位"))
        check(m.loading[3].status==(lang=="en" and "unsupported" or "不适用"))
    end
    g.locale=nil
    local batches=0
    g.FrameLabMetricBatch=function()
        batches=batches+1
        local v={[1300]=13,[1301]=1,[1381]=81704}
        for i=1302,1366 do v[i]=0 end
        for i=1400,1417 do v[i]=0 end
        v[1380]=7
        return v
    end
    g.FrameLabModuleMetric=function()error("unexpected scalar metric")end
    local batch=g.FrameLabModules()
    check(batch.ready and batch.pages==7 and batch.revision==81704 and batches==1)
    batch.native[1].sites=900
    check(g.FrameLabModules().native[1].sites==0 and batches==2)
    local report={[0]=81704}
    for i=1,68 do report[i]=0 end
    report[29],report[30],report[39]=4096,65536,7
    report[41],report[48],report[49]=2,3,2
    g.FrameLabResourceBatch=function() return report end
    for _,language in ipairs({"zh","en"}) do
        g.locale=language
        local s=g.FrameLabModules(true).resources
        check(s.pools[8].name==(language=="zh" and "空间快照" or "Spatial snapshots"))
        check(s.pools[8].live==4096 and s.world==7 and s.work.utilization==.75)
        s.pools[8].live=0
        check(g.FrameLabModules().resources.pools[8].live==4096)
    end
    g.locale=nil
    report[1]=-1
    check(not g.FrameLabModules().resources)
    report[1]=0 report[0]=80603
    check(not g.FrameLabModules().resources)
    g.FrameLabResourceBatch=nil
    g.FrameLabMetricBatch=nil
    g.FrameLabModuleMetric=error
    check(not g.FrameLabModules().ready)
    g.FrameLabModuleMetric=nil
    local get=g.FrameLabHealth
    local function status(want)
        local d=g.c_framelab_health()
        check(d.status==want,d.status.." expected "..want)
        check(#d.pages==(client and 7 or 5))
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
    local savedLoader=g.FrameLabLoadingStatus
    local originalOptions=env.GetModConfigData
    g.APP_VERSION="768999" k.game_build=768999
    g.FrameLabLoadingStatus=function() return "join=1 jump=0 early=1 assets_requested=1 workers=2 ram_mb=256 profile=0 layout=layout-768999" end
    local normal=status("ok")
    check(normal.pages[2].rows[3].value=="Off / RAM loader")
    check(normal.pages[2].rows[4].value==(client and "Scripts, prefetch requested" or "Script loading"))
    g.FrameLabSnapshot=function() return {cpu_split="active",jit=true,high_view_bloom=2,bloom={enabled=true,attached=true}} end
    local liveReport=get(true)
    check(liveReport.pages[1].rows[4].value=="WIN32_STEAM / x64 / Active")
    check(liveReport.pages[2].rows[9].value:find("Active / ",1,true)==1)
    check(liveReport.cpu_split=="active" and liveReport.jit==true)
    if client then
        g.FrameLabLoadingDiagnostics=function()return {features=62,zip_hits=0,texture_reuse=93}end
        local peerReport=get(true)
        check(peerReport.pages[2].rows[4].value=="Scripts, asset ZIP deferred")
        check(peerReport.resource_zip_deferred and not peerReport.animation_cache)
        check(peerReport.pages[5].rows[4].value=="Deferred / -")
        check(peerReport.pages[5].rows[6].value=="Inactive, no asset ZIP hook")
        check(peerReport.pages[5].rows[9].value=="93")
        check(peerReport.pages[2].rows[7].value=="Off / Active")
        g.FrameLabLoadingDiagnostics=function()return {features=127,anim_cap=1048576,anim_live=1024}end
        local owned=get(true)
        check(owned.animation_cache and not owned.resource_zip_deferred)
        check(owned.pages[2].rows[4].value=="Scripts + prefetch")
        g.FrameLabLoadingDiagnostics=function()return {features=0}end
        check(get(true).pages[2].rows[4].value=="Scripts, prefetch fallback")
        g.FrameLabLoadingDiagnostics=nil
    end
    g.FrameLabSnapshot=nil
    check(normal.assets_requested==client and not normal.public_only)
    k.native=false k.game_build=0 k.reason_code="native-rejected"
    check(status("native").label=="Partial")
    k.reason_code="game-layout"
    g.FrameLabLoadingStatus=function() return "join=1 jump=0 early=0 assets_requested=0 workers=0 ram_mb=0 profile=0 layout=public-lua" end
    local portable=status("profile")
    check(portable.public_only and not portable.assets_requested)
    check(portable.pages[2].rows[4].value=="Scripts only")
    check(portable.pages[2].rows[2].value=="Unmatched / Unmatched")
    g.locale="zh"
    k.jump_deferred=client
    local z=get(true)
    check(z.pages[2].rows[4].value=="仅脚本加载")
    if client then
        check(z.pages[2].rows[6].value=="由快速加载接管")
        check(z.pages[2].rows[7].value=="关闭 / 关闭")
        env.GetModConfigData=function(k) if k=="R3Batch" then return 1 end end
        check(get(true).pages[2].rows[7].value=="未运行 / 关闭")
        env.GetModConfigData=originalOptions
    end
    g.locale=nil
    k.native=true k.game_build=768999 k.reason_code=nil
    g.FrameLabLoadingStatus=function() return "join=1 jump=0 early=1 assets_requested=0 workers=0 layout=layout-768999" end
    if client then
        check(status("partial").pages[2].rows[4].value=="Scripts, prefetch fallback")
        env.GetModConfigData=function(k) if k=="FastAssets" then return 0 end end
        check(status("shared").pages[2].rows[6].value=="Handled by Fast Loading")
        k.r3_selected=true k.r3_ready=true
        local w=get(true)
        check(w.pages[2].rows[7].value=="Waiting for world / Off")
        check(w.pages[7].rows[6].value=="Waiting for world")
        g.FrameLabSnapshot=function() return {r3={samples="bad",present_fps={}},mesh_option="bad",high_view_bloom={}} end
        check(get(true).pages[7].rows[1].value=="- / -")
        g.FrameLabSnapshot=nil
        k.r3_selected=nil k.r3_ready=nil
    else
        check(status("ok").pages[2].rows[4].value=="Script loading")
    end
    g.FrameLabLoadingStatus=savedLoader
    env.GetModConfigData=originalOptions
    k.jump_deferred=nil
    g.APP_VERSION="768736" k.game_build=768736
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
    g.LOC={GetLocaleCode=function()return "en" end}
    for _,code in ipairs({"schinese","tchinese","zh_CN","zh-TW","chs","cht","zhr","zht","zh-Hans"}) do
        g.LanguageTranslator={defaultlang=code}
        check(get(true).chinese==true,code)
    end
    g.LanguageTranslator={defaultlang="fr"}
    check(get(true).chinese==false)
    g.LOC,g.LanguageTranslator=nil,nil
    if client then
        k.r3_selected=true k.r3_ready=true
        k.wildrender_dll=true k.render_deferred=true
        check(status("shared").wild)
        k.wildrender_dll=false status("partial")
        k.render_deferred=false
        local hits=0
        g.FrameLabTweenSample=function(old) hits=hits+1 return {complete=true,joint_active=old~=nil,state="active"} end
        g.FrameLabSnapshot=function() return {r3={status=3,gles=2,requested=true,fps_target=144,
            samples=120,present_fps=143.996,p99_us=7310,worst_us=9211,recoveries=2,context_changes=3}} end
        g.FrameLabLoadingDiagnostics=function() return {anim_cap=1048576,anim_live=524288} end
        get(true) check(hits==0)
        g.TheWorld={} get(false) check(hits==0)
        local d=get(true) check(not d.sample.joint_active)
        d=get(true,d.sample) check(d.sample.joint_active and hits==2)
        check(d.pages[5].rows[6].value=="0.50 / 1.00")
        local timing=get(true,nil,7).pages[7]
        check(hits==2 and timing.rows[1].value=="144 / 144.0" and timing.rows[3].value=="7.31 / 9.21")
        check(timing.rows[7].value=="3 / 2")
        g.FrameLabLoadingDiagnostics=function() return {zip_hits=12353,fast_inflate=4117} end
        d=get(true)
        check(d.pages[2].rows[3].key=="Direct Lua / script ZIP")
        check(d.pages[5].rows[4].value=="12353 / 4117")
        g.locale="zh"
        d=get(true)
        check(d.pages[2].rows[3].key=="Lua 直调 / 脚本包")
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
