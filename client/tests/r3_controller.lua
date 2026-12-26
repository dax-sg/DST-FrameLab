-- Execute the shipped entry with ordered mod lists and a controllable world.
local count=0
local function test(value,label) count=count+1 assert(value,label) end
local root="localmod/FrameLabClient/"
local info={}
setfenv(assert(loadfile(root.."modinfo.lua")),info)()
local opts={}
for _,v in ipairs(info.configuration_options) do opts[v.name]=v.default end
test(info.version=="1.15.0" and opts.R3Batch==0 and opts.SceneryMesh==2 and opts.AnimationBatch==1,"old defaults")
test(opts.FastJump==0 and opts.FastJoin==1 and opts.FastMemory==256 and opts.HighViewBloom==0,"loading unchanged")
local function run(value,order,reason)
    local folder="workshop-3856217180"
    local tween="workshop-3844633071"
    local mods={folder,"workshop-3444078585"}
    if order==1 then table.insert(mods,1,tween) elseif order==2 then mods[3]=tween end
    local selected=value==1
    local changed=reason=="changed"
    local pinned=selected~=changed
    local ok=selected and not reason
    local owner={modname=folder,GetModConfigData=function(k,local_only)
        test(local_only,"client scope")
        if k=="R3Batch" then return value end
        return nil
    end}
    local g=setmetatable({print=function()end,TheSim={GetTick=function() return 1 end}},{__index=_G})
    if order==3 then g.DST_ANIMATION_TWEEN={GetStats=function()return {enabled=true}end} end
    g.ModManager={GetEnabledModNames=function()return mods end}
    g.KnownModIndex={GetModInfo=function()return {}end}
    local starts,stops,requests=0,0,0
    local recovery=0
    g.GetModConfigData=function(name,id,local_only)
        if id=="workshop-3444078585" and local_only then
            if name=="EnableRenderFps" then return true end
            if name=="TargetRenderFPS" then return 165 end
        end
    end
    local counting,failure
    local function q(k)
        if k==915 then return recovery end
        if failure and k==950 then return failure end
        if failure and k==954 then return 1 end -- stale native request
        if counting then
            if k==950 then return 3 end
            if k==954 then return 1 end
            if k==961 or k==962 then return counting end
        end
        if k==1381 then return 81704 end
        if k==932 then return reason=="old" and 10801 or 11500 end
        if k==934 then return pinned and 1 or 0 end
        if k==950 then return (ok or (changed and pinned)) and 1 or (reason=="old" or changed) and 0 or reason or 0 end
        if k==953 then return (ok or (changed and pinned)) and 1 or 0 end
        if k==949 then stops=stops+1 return 0 end
        if k==951 then starts=starts+1 return 1 end
        if k==952 then requests=requests+1 return 1 end
        if k==962 then return 321 end
        if k==0 or k==36 or k==48 or k==16 then return 1 end
        return 0
    end
    local maincalls=0
    g.package={loadlib=function(_,sym)
        if sym=="luaopen_framelab_prewarm" then return function()return true end end
        if sym=="luaopen_framelab_loading" then return function()return "join=1" end end
        return function(role,anim,other,r3)
            test(role and not other and r3==selected,"R3 native option")
            test(anim==(order~=0),"tween order")
            maincalls=maincalls+1
            return q
        end
    end}
    local inits={}
    local function hook(f)inits[#inits+1]=f end
    local env=setmetatable({GLOBAL=g,print=g.print,AddSimPostInit=hook,AddPlayerPostInit=hook},{__index=_G})
    local ctx={is_client=true,is_windows=true,has_luajit=true,mod_env=owner,
        injector={DS_LUAJIT_get_workshop_dir=function()return "G:/fixture/content/322330" end}}
    local fn=setfenv(dofile("tests/package_entry.lua")(root.."plugin_main.lua"),env)
    fn(ctx)
    test(maincalls==1,"one runtime")
    local report=g.FrameLabRenderStats()
    test(report.installed==(ok or (changed and pinned)) and report.selected==selected and report.tween==(order~=0),"selected vs installed")
    test(report.ready==ok and report.restart_required==changed,"native state separated from selection")
    local note=g.FrameLabCompatibility()
    test(note.restart_required==(changed or reason=="old"),"restart only on version or settings drift")
    if changed then
        test(note.restart_options=="R3Batch" and report.startup_selected==pinned,"R3 restart reason")
        test(stops==(pinned and 1 or 0),"disable stale R3 immediately")
    end
    test(report.tween_api==(order==3) and g.FrameLabCompatibility().animation_tween_api==(order==3),"roster is not runtime")
    test(g.FrameLabTweenStatus()==(order==0 and "not-detected" or order==3 and "unavailable" or "no-api"),"initial tween status")
    local saved_api=g.DST_ANIMATION_TWEEN
    local reads=0
    g.DST_ANIMATION_TWEEN={GetStats=function() reads=reads+1 return {installed=true,enabled=true} end}
    test(g.FrameLabRenderStats().tween_api and reads==0,"late API, no polling")
    test(g.FrameLabTweenStatus()=="active" and reads==1,"explicit status")
    g.DST_ANIMATION_TWEEN.GetStats=function() return {installed=true,enabled=false} end
    test(g.FrameLabTweenStatus()=="disabled","disabled tween")
    g.DST_ANIMATION_TWEEN.GetStats=function() return {installed=false} end
    test(g.FrameLabTweenStatus()=="not-installed","rejected tween")
    g.DST_ANIMATION_TWEEN.GetStats=function() error("unavailable") end
    test(g.FrameLabTweenStatus()=="unavailable","failed status")
    if ok then
        local world=g.TheWorld
        g.TheWorld={}
        g.DST_ANIMATION_TWEEN.GetStats=function()
            return {installed=true,enabled=true,interpolated_frames=counting,tweened_elements=counting*100,sprite_swap_matches=13,frame_geometry_frames=17}
        end
        counting=4
        local a=g.FrameLabTweenSample()
        test(a.complete and not a.joint_active and not g.FrameLabTweenSample(a).joint_active,"idle counters")
        counting=5
        test(g.FrameLabRenderStats().fps_target==165,"host FPS is read-only")
        test(g.FrameLabTweenSample(a).joint_active,"joint activity")
        local loop=g.FrameLabTweenSample()
        test(loop.sprite_swap_matches==13 and loop.frame_geometry_frames==17,"optional counters")
        test(g.FrameLabTweenSample(loop).activity=="idle","idle animation")
        recovery=recovery+1
        test(g.FrameLabTweenSample(a).activity=="warming","context loss resets interval")
        recovery=0
        g.TheWorld={}
        test(not g.FrameLabTweenSample(a).joint_active,"world boundary")
        local b=g.FrameLabTweenSample()
        counting=1
        test(not g.FrameLabTweenSample(b).joint_active,"counter reset")
        counting=0/0
        test(not g.FrameLabTweenSample().complete,"malformed counters")
        counting=6
        g.DST_ANIMATION_TWEEN.GetStats=function()
            return {installed=true,enabled=true,interpolated_frames=10,tweened_elements=4000}
        end
        test(not g.FrameLabTweenSample(b).joint_active,"different tween instance")
        counting=nil
        g.TheWorld=world
    end
    g.DST_ANIMATION_TWEEN=saved_api
    report.saved=99
    test(g.FrameLabRenderStats().saved==321,"stats are copies")
    test(not g.FrameLabRenderControl(true),"no frontend activation")
    local function world(master)
        local w={ismastersim=master,ListenForEvent=function(self,name,f)
            if name=="onremove" then self.remove=f end
        end}
        g.TheWorld=w
        for _,f in ipairs(inits) do f(w) end
        return w
    end
    world(true)
    test(starts==0,"server blocked")
    local first=world(false)
    test(starts==(ok and 1 or 0),"one activation per world")
    if ok then
        test(not g.FrameLabRenderControl(1),"strict boolean")
        test(g.FrameLabRenderControl(false) and requests==1,"pause")
        test(g.FrameLabRenderControl(true) and starts==2,"resume")
        local next_world=world(false)
        test(stops==1 and starts==3,"transition")
        first.remove()
        test(stops==1,"stale remove ignored")
        failure=-7
        local stats=g.FrameLabRenderStats()
        local compat=g.FrameLabCompatibility()
        test(stats.status==-7 and not stats.ready and not stats.requested and stats.installed,"runtime failure")
        test(compat.r3_status==-7 and not compat.r3_ready and not compat.r3_requested and compat.render_owner=="default","owner fallback")
        test(not g.FrameLabRenderControl(true) and starts==3,"no reactivation")
        next_world.remove()
        test(stops==2 and not g.FrameLabRenderControl(true),"stop on removal")
        failure=nil
        for _,fault in ipairs({"throw","refuse","removed"}) do
            local stale,remove
            local w={ismastersim=false}
            g.TheWorld=w
            function w:ListenForEvent(_,cb)
                stale=cb
                if fault=="throw" then error("late registration") end
                if fault=="refuse" then return false end
                cb()
            end
            local before=starts
            test(pcall(inits[1]) and starts==before,"no submission with a rejected listener")
            function w:ListenForEvent(_,cb) remove=cb end
            inits[2]()
            test(starts==before+1 and remove,"new owner can retry")
            local count=stops
            stale()
            test(stops==count,"retired listener cannot stop retry")
            remove()
            test(stops==count+1,"accepted listener can stop retry")
        end
    else
        test(not g.FrameLabRenderControl(true) and starts==0,"unsupported mode stays off")
    end
    fn(ctx)
    test(maincalls==1,"duplicate guard")
end
for i=0,3 do
    run(nil,i)
    run(0,i,"changed")
    run(1,i,"changed")
    for _,v in ipairs({0,1,"1",true,-1,1.5,2}) do run(v,i) end
    for _,why in ipairs({-2,-3,-9,"old"}) do run(1,i,why) end
end
print("FrameLab R3 controller checks",count)
