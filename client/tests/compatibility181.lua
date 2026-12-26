-- Compatibility checks run with both the compiler and interpreter. No game.
local count=0
local function check(v,msg) count=count+1;assert(v,msg) end
local function run(client,mode)
    local folder=client and "workshop-3856217180" or "workshop-3856217184"
    local dir=client and "localmod/FrameLabClient/" or "../server/localmod/FrameLab/"
    local other=client and "workshop-3856217184" or "workshop-3856217180"
    local owner={modname=folder,GetModConfigData=function() return nil end}
    local ctx={is_windows=true,has_luajit=true,is_client=client,mod_env=owner,
        injector={DS_LUAJIT_get_workshop_dir=function() return "G:/test/content/322330" end}}
    local messages,seen={},{}
    local function record(s) messages[#messages+1]=s end
    local g=setmetatable({print=record,TheSim={GetTick=function()return 0 end}},{__index=_G})
    local env=setmetatable({GLOBAL=g,print=record,AddSimPostInit=function()end},{__index=_G})
    local deferred={}
    local mode_init=mode:match("^init_")
    if mode:match("^jit_") then
        env.require=function(key)
            if key~="jit" then return require(key) end
            if mode=="jit_missing" then error("hidden jit") end
            if mode=="jit_invalid" then return true end
            return {status=function()
                if mode=="jit_error" then error("stale status") end
                if mode=="jit_malformed" then return 0 end
                return false,"interpreter"
            end}
        end
    elseif mode_init then
        if mode=="init_missing" then
            env.AddSimPostInit=nil
            setmetatable(env,{__index=function(_,k)
                if k=="AddSimPostInit" then error("undeclared optional post-init") end
                return _G[k]
            end})
        else
            env.AddSimPostInit=function(fn)
                deferred[#deferred+1]=fn
                if mode=="init_error" then error("late refusal") end
                if mode=="init_declined" then return false end
            end
        end
    end
    local list={folder,other,"workshop-3444078585"}
    local tweenID="workshop-3844633071"
    g.ModManager={GetEnabledModNames=function() return list end}
    g.KnownModIndex={GetModInfo=function(_,id)
        if id==tweenID or id=="copy" then return {name="DST动画补帧"} end
        return {}
    end}
    if mode=="listed" then list[#list+1]=tweenID
    elseif mode=="late" then g.ModManager.modnames={tweenID}
    elseif mode=="local" then list[#list+1]="copy"
    elseif mode=="running" then g.DST_ANIMATION_TWEEN={}
    elseif mode=="world" or mode=="mixed" then
        g.DSTFastLoading={FrameLabOwner="framelab.windows.v6",Status=function()return "ready"end}
        g.DSTFastJump={FrameLabOwner=mode=="world" and "framelab.windows.v6" or nil,Status=function()return "idle"end}
    elseif mode=="standalone" then g.DSTFastLoading={Status=function() return "ready" end}
    elseif mode=="jump" then g.DSTFastJump={Status=function()return "idle"end}
    elseif mode=="duplicate" then list[#list+1]=client and "FrameLabClient" or "FrameLab"
    elseif mode=="companion" then list[#list+1]="workshop-3846243786";list[#list+1]="workshop-3853257361"
    elseif mode=="starve" then g.starvejit={version="1.2.7"}
    elseif mode=="previous" then g.FrameLabSnapshot=function()return{}end
    elseif mode=="legacy" then list[#list+1]="HyperSmooth_240FPS"
    elseif mode=="fault" then
        g.ModManager.GetEnabledModNames=function() error("missing") end
        g.ModManager.mods={{modname="copy",modinfo={name="DST动画补帧"}}}
    end
    local peer=mode:sub(1,5)=="peer_"
    if peer then
        local id=mode=="peer_folder" and "dst_fastloading" or
            (mode=="peer_local" or mode=="peer_other") and "copyFast" or "workshop-3833494568"
        if mode~="peer_subscribed" then list[#list+1]=id end
        local opt={name="fast_migration",default=true}
        if mode=="peer_saved" then opt.saved=false end
        if mode=="peer_local" then opt.saved=true opt.saved_client=false end
        g.KnownModIndex.GetModInfo=function(_,key)
            if key~=id or mode=="peer_unknown" then return {} end
            return {name="快速加载",configuration_options=mode=="peer_other" and {} or {opt}}
        end
        local reads=0
        g.GetModConfigData=function(name,key,scope)
            if key=="workshop-3444078585" then
                seen.fps=(seen.fps or 0)+1
                if client and scope and (name=="EnableRenderFps" or name=="TargetRenderFPS") then
                    return name=="EnableRenderFps" and true or 144
                end
                seen.invalid_fps=true
                return
            end
            reads=reads+1
            check(client and name=="fast_migration" and scope and key==id,"peer client config")
            if mode=="peer_unknown" then error("settings not ready") end
            if mode=="peer_off" then return false end
            if mode=="peer_on" then return true end
        end
        owner.GetModConfigData=function(name)
            if name=="FastJump" then return mode=="peer_disabled" and 0 or 1 end
        end
        g.ModManager.enabledmods=list
        seen.reads=function() return reads end
    end
    local function q(k)
        if mode_init and k==75 then
            seen.bt=(seen.bt or 0)+1
            return 1
        end
        if k==0 or k==36 or k==48 or k==942 or (k==16 and client) then return 1 end
        if k==930 and mode=="native" then return client and 62 or 48 end
        if k==931 then return 4 end
        return 0
    end
    g.package={loadlib=function(_,sym)
        if sym=="luaopen_framelab_prewarm" then return function()seen.pre=true return true end end
        if sym=="luaopen_framelab_loading" then return function(join,jump)seen.loader=true seen.join=join seen.jump=jump return mode=="native" and "standalone-present" or "ready" end end
        return function(c,tween,standalone)
            check(c==client,"role")
            seen.engine=(seen.engine or 0)+1
            seen.tween,seen.standalone=tween,standalone
            return q
        end
    end}
    local function start()
        setfenv(dofile("tests/package_entry.lua")(dir.."plugin_main.lua"),env)(ctx)
    end
    start()
    if mode=="starve" or mode=="previous" then
        check(not seen.pre and not seen.loader and not seen.engine,"conflicting runtime blocked before load")
        check(#messages>0,"diagnostic")
        return
    end
    local tween=client and (mode=="listed" or mode=="late" or mode=="local" or mode=="running" or mode=="fault")
    local ext=mode=="standalone" or mode=="jump" or mode=="mixed"
    check(seen.tween==tween and seen.standalone==ext,"ownership "..mode)
    check((not seen.pre)==ext and (not seen.loader)==ext,"prewarm and loader agree")
    local s=g.FrameLabSnapshot()
    local a=s.compatibility
    if mode=="jit_off" then
        check(s.jit==false,"interpreter is a valid status")
    elseif mode:match("^jit_") then
        check(s.jit==nil,"unavailable JIT diagnostics must not block the VM")
    elseif mode_init then
        local before=seen.bt
        for _,cb in ipairs(deferred) do cb() end
        check(#deferred==(mode=="init_missing" and 0 or 1),"server behaviour registration")
        check(seen.bt==before+(mode=="init_ok" and 1 or 0),"stale registration")
    end
    check(a.animation_tween==tween and a.standalone==(ext or mode=="native"),"report")
    check(a.duplicate==(mode=="duplicate"),"do not flag the other FrameLab role")
    check(a.legacy_animation==(client and mode=="legacy"),"legacy alert")
    check(a.loading_companion==(mode=="companion") and a.starvejit_companion==(mode=="companion"),"installer only")
    if mode=="native" then
        check(a.local_proxy and (not client or (a.draw_unavailable and a.shader_unavailable and a.bloom_unavailable)),"flags")
    end
    if client then check(s.same_frame_packets==4,"FIFO stats") end
    if peer then
        local detected=client and mode~="peer_subscribed" and mode~="peer_other"
        local yield_jump=detected and mode~="peer_disabled" and mode~="peer_saved" and
            mode~="peer_local" and mode~="peer_off"
        check(seen.pre and seen.join==1,"keep RAM prewarm")
        check(seen.jump==((client and not yield_jump and mode~="peer_disabled") and 1 or 0),"migration owner "..mode)
        check((a.loading_peer==true)==detected and (a.jump_deferred==true)==yield_jump,"report migration "..mode)
        if detected then check(seen.reads()==1,"peer read once") end
        check(not seen.invalid_fps and (seen.fps or 0)==(client and 2 or 0),"host settings only on client")
        if not client or mode=="peer_subscribed" then check(seen.reads()==0,"unrelated config") end
    end
    a.animation_tween=not tween
    check(g.FrameLabCompatibility().animation_tween==tween,"read-only snapshot isolation")
    start()
    check(seen.engine==1,"duplicate guard")
end
for _,client in ipairs({true,false}) do
    for _,mode in ipairs({"subscribed","listed","late","local","running","fault","companion","legacy",
        "standalone","jump","world","mixed","native","duplicate","starve","previous",
        "jit_missing","jit_invalid","jit_error","jit_malformed","jit_off",
        "peer_on","peer_off","peer_unknown","peer_disabled","peer_folder","peer_other",
        "peer_local","peer_saved","peer_subscribed"}) do run(client,mode) end
end
for _,mode in ipairs({"init_ok","init_missing","init_error","init_declined"}) do run(false,mode) end
print("FrameLab compatibility checks",count)

