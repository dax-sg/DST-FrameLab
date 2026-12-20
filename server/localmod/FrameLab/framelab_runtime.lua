-- Loaded by the LuaJIT2 package reader after the optional prewarm.
local ctx = ...
local G, owner = GLOBAL, ctx.mod_env
return function(pkg, dll, skip, join, profile, compat)
compat=compat or {}
local entry, reason = pkg.loadlib(dll, "luaopen_framelab_dst")
-- Resolve both exports on the same DLL. The loader may be absent in an old
-- package. A failed loader must leave the normal FrameLab entry usable.
local function start_loading()
    if compat.external then return "standalone-present" end
    local load = pkg.loadlib(dll, "luaopen_framelab_loading")
    if G.type(load) ~= "function" then return "unavailable" end
    local status, changed = load(join, 0, 0, 0, 0, profile)
    if G.type(status) == "string" and status ~= "" then return status, changed end
    return "invalid status"
end
local loading_ok, loading_status, pending = G.pcall(start_loading)
if G.type(pending)~="string" then pending="" end
if not loading_ok then loading_status = "initialization failed" end
G.rawset(G,"FrameLabLoadingStatus",function() return loading_status end)
local function connect_loader()
    if G.type(loading_status)~="string" or not loading_status:find("join=1",1,true) then return end
    local dbg=G.rawget(G,"debug")
    local reg=dbg and dbg.getregistry and dbg.getregistry()
    local connect=reg and G.rawget(reg,"DSTFastCatalogConnectV5")
    local gate=ctx.game_lua_injector
    if G.type(connect)=="function" and G.type(gate)=="table" then
        local raw,kind=G.rawget,G.type
        connect(function(path)
            local moves=raw(gate,"relocations")
            local patches=raw(gate,"injectors")
            return kind(moves)=="table" and kind(patches)=="table"
                and not raw(moves,path) and not raw(patches,path)
        end)
    end
    local instance=G.rawget(G,"DSTFastLoading")
    if G.type(instance)=="table" and G.type(instance.Diagnostics)=="function" then
        G.rawset(G,"FrameLabLoadingDiagnostics",instance.Diagnostics)
    end
end
local connected=G.pcall(connect_loader)
if not connected then G.print("[FrameLabLoading] policy unavailable, using host scripts") end
G.print("[FrameLabLoading]", loading_status)
-- RAM-only save recovery owns only stock public callbacks. It also works
-- if a future executable or an old native module is refused.
if G.rawget(G,"ShardIndex") or G.rawget(G,"SaveIndex") then
    local ok=G.pcall(function()
        local install=ctx.import("framelab_world.lua")
        install(compat.save_mode or 1,ctx.is_client==true)
    end)
    if not ok then G.print("[FrameLabSave] reader unavailable, keeping stock callbacks") end
end
local function portable(why,category,code)
    G.rawset(G,"FrameLabCompatibility",function()
        local fn=G.rawget(G,"FrameLabSaveStatus")
        local ok,state
        if G.type(fn)=="function" then ok,state=G.pcall(fn) end
        return {version="1.10.0",game_build=0,native=false,reason_code=category or "module",
            native_code=code,restart_required=pending~="",restart_options=pending,standalone=compat.external==true,duplicate=compat.duplicate==true,loading_peer=compat.loading_peer==true,jump_deferred=compat.jump_deferred==true,reason=G.tostring(why),loading=loading_status,
            save_state=ok and G.type(state)=="table" and state.state or "unavailable"}
    end)
    if category=="native-rejected" then return skip(why) end
    G.print("[FrameLabCompat] 原生入口未启用，保留可用的加载及存档路径。Native inactive. "..G.tostring(why))
end
if G.type(entry)~="function" then return portable(reason or "missing DLL export") end
local q = entry(ctx.is_client, compat.tween==true, compat.external==true)
if q==nil then
    local kind=loading_status:find("layout=public-lua",1,true) and "game-layout"
        or loading_status:match("layout=layout%-%d+") and "vm" or "unresolved"
    return portable("unknown executable or unsupported LuaJIT2 ABI",kind)
end
if G.type(q)~="function" then
    local reasons={
        [-1]="游戏映射范围不可读", [-5]="优化配置不兼容", [-8]="不支持当前多线程物理模式",
        [-9]="Lua 方法表布局不兼容", [-10]="物理步进特征码或虚表不匹配",
        [-14]="物理形状补丁点不匹配", [-17]="物理同步补丁点不匹配",
        [-19]="逻辑帧更新补丁点不匹配", [-26]="空间查询补丁点不匹配",
        [-28]="Lua 调用入口不匹配", [-29]="Lua 直调特征码不匹配",
        [-30]="脚本加载或解压入口不匹配", [-41]="着色器或动画上传入口不匹配",
        [-73]="服务端碰撞树调用点不匹配", [-18]="提交前补丁点发生变化或写入失败",
        [-37]="无法读取系统时钟", [-42]="缺少 Lua 事件接口", [-43]="注册 Lua 事件失败",
        [-44]="缺少 LuaJIT2 VM 接口", [-51]="已有其他 Lua 状态在使用本模组",
        [-54]="缺少 LuaJIT2 服务接口", [-55]="检测到重复的 FrameLab 插件",
        [-56]="缺少 Lua 事件订阅接口", [-57]="无法保留模组 DLL",
        [-58]="引擎初始化失败", [-59]="客户端与服务端模组不匹配", [-60]="绑定 Lua VM 失败",
    }
    local why = reasons[q] or (G.type(q)=="number" and "补丁特征码或安装条件不匹配" or "LuaJIT2 接口或 VM 布局不兼容")
    local code=G.type(q)=="number" and q or nil
    return portable(why..(code and "，代码 "..G.tostring(code) or ""),"native-rejected",code)
end
-- Native checks also cover the case where an unknown mod got there first.
local build=q(932)
local game_build=q(936) or 0
local disabled_mask,retries,last_rejection=q(937) or 0,q(938) or 0,q(939) or 0
if retries>0 then
    G.print("[FrameLabCompat] 原生功能已局部回退 / Partial fallback",disabled_mask,retries,last_rejection)
end
local code=q(930)
if G.type(code)~="number" or code<0 or code>63 then code=0 end
local function flagged(bit) return code%(bit*2)>=bit end
local function notice(message) G.print("[FrameLabCompat] "..message) end
if build and build>0 and build~=11000 then
    pending=pending=="" and "DLL" or pending..",DLL"
end
local function restart_notice()
    if pending=="" then return end
    notice("更改尚未生效，请重启当前分片。Restart this shard to apply changes. "..pending)
end
restart_notice()
local tween=compat.tween or flagged(1)
local standalone=compat.external or flagged(32) or loading_status=="standalone-present"
if tween then notice("检测到 DST动画补帧，保留其绘制入口，关闭依赖该入口的 R2 和动画批处理") end
if flagged(2) then notice("动画绘制入口不可用，已让出绘制、R2 和动画批处理") end
if flagged(4) then notice("着色器入口不可用，已跳过着色器缓存及相关绘制优化") end
if flagged(8) then notice("泛光绘制入口不可用，已跳过泛光剔除") end
if flagged(16) then notice("游戏目录中已加载额外代理 DLL，请核对旧补帧、StarveJIT 或独立加速器的安装情况，未修改文件") end
if standalone then notice("独立快速进服或快速跳转正在运行，内置加载器已让出入口") end
local function compatibility()
    return {version="1.10.0", native_build=build, game_build=game_build, native=q(0)==1, feature_mask=q(14), physics_mode=q(58), skipped_steps=q(7), disabled_mask=disabled_mask, fallback_count=retries, last_rejection=last_rejection, flags=code, restart_required=pending~="", restart_options=pending, animation_tween=tween, standalone=standalone,
        draw_unavailable=flagged(2), shader_unavailable=flagged(4), bloom_unavailable=flagged(8),
        local_proxy=flagged(16), duplicate=compat.duplicate==true, legacy_animation=compat.legacy==true,
        starvejit_companion=compat.sj==true, loading_companion=compat.installer==true}
end
G.rawset(G,"FrameLabCompatibility",compatibility)
local jit_status=require("jit").status
local fmt = G.string.format
print(fmt("[FrameLab] profile=%d state=%d client=%d runtime=%d jit=%s features=%d sites=%d physics_mode=%d v=1.10.0 mod=1",
    game_build,q(0),q(16),q(36),G.tostring(jit_status()),q(14),q(15),q(58)))
if q(0) ~= 1 then return end
-- Hook only the stock world callbacks. The mod must remain usable if
-- a different game build, package reader or script wrapper hides them.
local function save_status()
    local get=G.rawget(G,"FrameLabSaveStatus")
    if G.type(get)=="function" then
        local ok,result=G.pcall(get)
        if ok and G.type(result)=="table" then return result end
    end
    return {state="unavailable",mode=compat.save_mode}
end
-- BEGIN CPU SPLIT. The default path does not subscribe to any events or poll.
local cpu_state="off"
local function install_cpu_split()
    local client=ctx.is_client==true
    local getter=G.rawget(owner,"GetModConfigData")
    if G.type(getter)~="function" then return end
    local ok,option=G.pcall(getter,"CpuSplit",client)
    if not ok or option~=1 then return end
    local names={
        [0]="idle",[1]="waiting",[2]="active",[-1]="unsupported",[-2]="restricted",
        [-3]="external",[-4]="system_error",[-5]="busy",[-6]="unavailable",[-7]="restore_failed",
    }
    local function state(n)
        local nextstate=names[n] or "unavailable"
        if nextstate~=cpu_state then
            cpu_state=nextstate
            print("[FrameLab] cpu_split="..nextstate)
        end
    end
    if G.type(AddSimPostInit)~="function" or q(942)~=1 then state(-6) return end
    local active
    local function release(s)
        if not s or active~=s then return end
        active=nil
        state(q(941))
        if s.task then s.task:Cancel() s.task=nil end
    end
    local function poll(s)
        if active~=s or G.rawget(G,"TheWorld")~=s.world then release(s) return end
        local net=G.rawget(G,"TheNet")
        local session=net and net:GetSessionIdentifier()
        if G.type(session)~="string" or #session<8 or #session>128 then return q(941) end
        if client then
            local p=G.rawget(G,"ThePlayer")
            if s.awake and p and p:IsValid() and G.type(p.userid)=="string" and #p.userid>0 then
                return q(940,session,p.userid)
            end
        else
            local all=G.rawget(G,"AllPlayers")
            if all and #all>0 and #all<=128 then
                local users={}
                for _,p in G.ipairs(all) do
                    if p:IsValid() and G.type(p.userid)=="string" and #p.userid>0 then
                        users[#users+1]=p.userid
                    end
                end
                if #users>0 then return q(940,session,G.unpack(users)) end
            end
        end
        return q(941)
    end
    local function tick(s)
        if active~=s then return end
        local success,n=G.pcall(poll,s)
        if active~=s then return end
        if not success or G.type(n)~="number" or n<0 then
            release(s)
            if cpu_state~="restore_failed" then state(success and n or -6) end
        else
            state(n)
        end
    end
    state(0)
    AddSimPostInit(function()
        local w=G.rawget(G,"TheWorld")
        if active and active.world==w then return end
        release(active)
        if not w or (client and w.ismastersim) or (not client and not w.ismastersim) then return end
        if G.type(w.DoStaticPeriodicTask)~="function" or G.type(w.ListenForEvent)~="function" then state(-6) return end
        local s={world=w,awake=true}
        active=s
        w:ListenForEvent("onremove",function() release(s) end)
        if client then
            w:ListenForEvent("playeractivated",function(_,p)
                if p==G.rawget(G,"ThePlayer") then s.awake=true tick(s) end
            end)
            w:ListenForEvent("playerdeactivated",function(_,p)
                if active==s and (not G.rawget(G,"ThePlayer") or p==G.rawget(G,"ThePlayer")) then
                    s.awake=false
                    state(q(941))
                end
            end)
        else
            w:ListenForEvent("ms_playerleft",function()
                if active==s then tick(s) end
            end)
        end
        s.task=w:DoStaticPeriodicTask(1,function() tick(s) end,0)
    end)
end
install_cpu_split()
if cpu_state=="off" then print("[FrameLab] cpu_split=off") end
-- END CPU SPLIT
print(fmt("[FrameLab] BulletTree=%d TagGroups=%d",q(76),q(80)))
if q(36)<1 then print("[FrameLab] VM check failed. Lua fast paths disabled.") end
if q(58)==2 then print("[FrameLab] Strict Bullet cap active. Motion and collision fidelity may change.") end
-- LuaJIT2 applies its normal options after discovering external packages.
-- Apply only the two storage ceilings on the live server after that pass.
-- Leave JIT enablement, code generation flags, hotness, and GC to the host.
local trace_cache=false
if q(60)==1 and G.type(AddSimPostInit)=="function" then
    local function set_cache()
        if trace_cache or q(0)~=1 or q(36)~=q(48) or not (G.TheWorld and G.TheWorld.ismastersim) then return end
        local loaded, opt=G.pcall(require,"jit.opt")
        if loaded and G.type(opt)=="table" and G.type(opt.start)=="function" then
            trace_cache=G.pcall(opt.start,"maxtrace=16384","maxmcode=32768")
        end
        print("[FrameLab] trace_cache="..(trace_cache and "16384/32768KiB" or "host"))
    end
    AddSimPostInit(set_cache)
end
local ai_find,ai_queue=false,false
local function snapshot()
    local out={compatibility=compatibility(),saves=save_status(),loading=loading_status,tick=G.TheSim:GetTick(), jit=jit_status(),trace_cache=trace_cache,cpu_split=cpu_state}
    out.ai=ai_find
    out.brain_queue=ai_queue
    out.pacing_recoveries,out.stock_capped_ms,out.catching_up=q(933),q(934),q(935)==1
    for k=0,105 do out[k]=q(k) end
    return out
end
local prev
local function report()
    restart_notice()
    print("[FrameLab] version=1.10.0 native_build="..G.tostring(build).." compat="..G.tostring(code))
    print("[FrameLab] cpu_split="..cpu_state)
    local saves=G.rawget(G,"c_framelab_save")
    if G.type(saves)=="function" then G.pcall(saves) end
    local s=snapshot()
    if prev then
        local ticks=s.tick-prev.tick
        local ms=s[1]-prev[1]
        print(fmt("[FrameLab] ticks=%d TPS=%.2f Bullet_ms/tick=%.3f steps=%.0f skipped=%.0f bursts=%.0f deferred_ms=%.2f lost_ms=%.2f queries=%.0f direct=%.0f",
            ticks,ms>0 and 1000*ticks/ms or 0,ticks>0 and (s[3]-prev[3])/ticks or 0,
            s[5]-prev[5],s[7]-prev[7],s[20]-prev[20],s[28],s[29]-prev[29],s[37]-prev[37],s[40]-prev[40]))
        print(fmt("[FrameLab] catching_up=%s recoveries=%.0f stock_capped_ms=%.2f reset_ms=%.2f",
            G.tostring(s.catching_up),s.pacing_recoveries-prev.pacing_recoveries,
            s.stock_capped_ms-prev.stock_capped_ms,s[30]-prev[30]))
        print(fmt("[FrameLab] tag_groups=%d scans=%.0f rejected=%.0f/%.0f",
            s[80],s[77]-prev[77],s[79]-prev[79],s[78]-prev[78]))
        print(fmt("[FrameLab] motion_joined=%.0f cell_reuse=%.0f xyz_cells=%.0f xyz_items=%.0f retagged=%.0f",
            s[81]-prev[81],s[82]-prev[82],s[83]-prev[83],s[84]-prev[84],s[85]-prev[85]))
        print(fmt("[FrameLab] tag_and=%.0f tag_any=%.0f dense_scan=%.0f native_order=%.0f",
            s[86]-prev[86],s[87]-prev[87],s[88]-prev[88],s[89]-prev[89]))
        print(fmt("[FrameLab] FindEntity=%s food_rejects=%.0f spider_rejects=%.0f guards=%.0f lua_tail=%.0f order_hints=%.0f",
            G.tostring(s.ai),s[92]-prev[92],s[93]-prev[93],s[94]-prev[94],s[96]-prev[96],s[104]-prev[104]))
        print(fmt("[FrameLab] BrainQueue=%s batches=%.0f active=%.0f/%.0f lua_fallback=%.0f prefetch=%.0f",
            G.tostring(s.brain_queue),s[98]-prev[98],s[100]-prev[100],s[99]-prev[99],s[101]-prev[101],s[105]-prev[105]))
        print(fmt("[FrameLab] tree_walks=%.0f pairs=%.0f tree_fallback=%.0f status=%.0f/%.0f nodes=%.0f changes=%.0f",
            s[72]-prev[72],s[73]-prev[73],s[74]-prev[74],s[69]-prev[69],s[68]-prev[68],
            s[70]-prev[70],s[71]-prev[71]))
        print(fmt("[FrameLab] trace_cache=%s tag_index=%d registered_empty=%.0f/%.0f skipped_candidates=%.0f/%.0f",
            G.tostring(s.trace_cache),s[61],s[63]-prev[63],s[62]-prev[62],s[67]-prev[67],s[66]-prev[66]))
    else
        print(fmt("[FrameLab] 开始采样，起始帧 %d。过几秒再执行 c_framelab() 查看结果。",s.tick))
    end
    print(fmt("[FrameLab] VM=%d jit=%s mode=%d methods=%.0f/%.0f zip=%.0f GUID_errors=%.0f v=1.10.0 mod=1",
        s[36],G.tostring(s.jit),s[58],s[59],s[42],s[41],s[47]))
    prev=s
end
G.rawset(G,"FrameLabSnapshot",snapshot)
G.rawset(G,"c_framelab",report)

-- Publish the stock behavior tree's state only after a complete check.
-- Visit, Step, forceupdate and every fallback are left on the Lua side.
-- Replacing a core method or running a different script build disables it.
do
    local function install()
        if q(75)~=1 or q(36)~=1 then return end
        local util=require("jit.util")
        local function matches(f,first,last,code,keys)
            if G.type(f)~="function" or G.getfenv(f)~=G then return false end
            local info=util.funcinfo(f)
            if not info or info.linedefined~=first or info.lastlinedefined~=last or
               info.upvalues~=0 or info.gcconsts~=#keys or info.params~=1 or
               info.bytecodes~=1+#code or info.source~="scripts/behaviourtree.lua" then return false end
            for i=1,#code do if util.funcbc(f,i)~=code[i] then return false end end
            for i=1,#keys do if util.funck(f,-i)~=keys[i] then return false end end
            return true
        end
        local tree=G.rawget(G,"BT")
        local node=G.rawget(G,"BehaviourNode")
        if G.type(tree)~="table" or G.type(node)~="table" then return end
        local original=G.rawget(tree,"Update")
        local save=G.rawget(node,"SaveStatus")
        local pairs=G.rawget(G,"pairs")
        if G.type(pairs)~="function" or util.funcinfo(pairs).ffid~=5 or
           not matches(original,20,27,
               {313,66322,16843065,16908610,313,66322,16908601,16908610,313,66322,16974137,16908610,65835,262461,65611},
               {"root","Visit","SaveStatus","Step","forceupdate"}) or
           not matches(save,152,159,
               {65849,317,131385,65551,-2146893224,196918,131897,67240258,-2147285944,329746,84149817,16909890,50529350,2147157074,65611},
               {"lastresult","status","children","pairs","SaveStatus"}) then return end
        tree.Update=function(self)
            self.root:Visit()
            local root=self.root
            if pairs~=G.pairs or q(900,root,save,"status","lastresult","children","SaveStatus","__index")~=1 then
                root:SaveStatus()
            end
            self.root:Step()
            self.forceupdate=false
        end
        return true
    end
    if q(75)==1 and q(36)==1 then
        AddSimPostInit(function()
            local ok,installed=G.pcall(install)
            G.print("[FrameLab] BehaviourStatus="..(ok and installed and "1" or "0"))
        end)
    end
end


-- Refuse to narrow a query using prefab names or mod tags. Only these
-- stock bytecode shapes have a known, side-effect-free rejection prefix.
-- A missed match here only costs time. Other scripts use the saved entry.
local function install_find()
    local util=require("jit.util")
    local info,bc,key=util.funcinfo,util.funcbc,util.funck
    local raw,getmt,kind,env=G.rawget,G.getmetatable,G.type,G.getfenv
    local walk,equal=raw(G,"ipairs"),G.rawequal
    local old=raw(G,"FindEntity")
    local dbg=raw(G,"debug")
    local up=kind(dbg)=="table" and raw(dbg,"getupvalue")
    local loaded=raw(pkg,"loaded")
    if kind(loaded)~="table" or info(raw).ffid~=12 or info(getmt).ffid~=8 or
       info(walk).ffid~=7 or info(equal).ffid~=14 or info(kind).ffid~=3 or
       info(env).ffid~=10 then return false end
    if kind(up)~="function" or info(up).ffid~=135 then up=nil end
    local patterns={
    brains={"scripts/brain.lua",106,157,2,0,
        {569,33620536,131087,-2146499752,66358,132370,67240770,-2147088824,133177,133419,
         134613308,198713,133433,134613308,50529862,2146960978,825,1067,50398268,809,
         66614,132665,67241026,-2146433208,117705017,151324985,592658,151390521,33687874,589839,
         -2146891176,117705017,592658,151456057,33687874,589838,-2147284648,50332438,526649,151193404,
         50530118,2146305874,66601,197906,67113,-2145582003,526393,134678584,526649,2603,
         151456316,527122,134809913,16910658,527122,134875449,33687874,589839,-2146760104,723510,
         33622594,592385,-2146760104,3090,789049,527634,593426,17041986,-2147153320,-2147218856,
         3090,854585,527634,16976450,2145584207,65611},
        {"tickwaiters","pairs","updaters","instances","inst","entity","IsValid","IsAsleep","_safe_updaters","OnUpdate","GetSleepTime","GetTickTime","Sleep","Hibernate"}},
    asleep={"scripts/entityscript.lua",1498,1500,1,0,
        {313,66322,16843065,33685826,65811,131404},
        {"entity","IsAwake"}},

    find={"scripts/simutil.lua",31,42,6,0,
        {10,-2144663976,2066,1593,33687106,393231,-2144991400,67129,395282,100795961,
         67241538,198966,592658,151259449,396306,462098,527890,69394,200722,266514,
         332306,34146626,330294,592914,67242562,-2146366120,3588,-2146496680,235278137,987410,
         252120889,33689410,983055,-2146889640,522,-2147086504,134930,921874,4626,33754946,
         983055,-2147413928,134732,50531653,2146241874,65611},
        {"IsValid","Transform","GetWorldPosition","TheSim","FindEntities","ipairs","entity","IsVisible"}},
    index={"scripts/class.lua",28,34,2,0,
        {566,1042,66855,33751618,33620536,522,-2147351720,33620794,131916,131894,
         1298,33686338,50398008,131916},
        {"rawget","_","getmetatable"}},
    test={"scripts/components/eater.lua",288,302,3,0,
        {266,-2144730280,16778041,50398009,778,-2144992424,131894,132370,67240770,-2145384872,
         198710,461330,33687618,264199,-2146367400,133174,117770809,67242050,-2146825384,69394,
         17173817,462887,790802,269553702,33754434,851983,-2147348904,134443,134476,50531141,
         2146700114,-2146826152,68114,17172537,461607,461842,185338662,33753154,524303,-2147350184,
         133163,133196,50529861,2145257042,65611},
        {"components","edible","ipairs","type","table","types","HasTag","edible_"}},
    can={"scripts/components/eater.lua",320,322,2,0,
        {1042,569,66834,67129,262724,585},
        {"TestFood","caneat"}},
    tag={"scripts/entityscript.lua",572,574,2,0,
        {569,132114,33620537,66834,197188,585},
        {"entity","HasTag"}},
    edible={"scripts/brains/rabbitbrain.lua",31,37,2,0,
        {16777785,33620537,132114,33686073,1298,33751618,131087,-2145778856,569,33751609,
         131087,-2146041000,1042,262713,328999,33751618,131086,-2146631080,1042,393785,
         33686082,131087,-2146761896,1042,459321,33686082,66834,17236793,33686338,197124,
         -2147351976,66091,-2147417256,131627,131660},
        {"components","eater","CanEat","bait","HasTag","planted","IsOnPassablePoint","GetCurrentPlatform"}},
    infused={"scripts/brains/spiderbrain.lua",92,102,1,0,
        {786,313,66599,33751362,65551,-2147221160,131385,16974137,267,-2147352232,
         65835,131404,131385,16974137,66322,17039673,33685826,65550,-2147352232,65835,
         131404,131371,131404},
        {"HasTag","spider_spitter","components","acidinfusible","IsInfused"}},
    avoid={"scripts/brains/spiderbrain.lua",112,128,2,1,
        {557,66578,33686082,131086,-2147351976,66091,131660,16777785,33620537,33686073,
         522,-2147351720,516,-2147351720,66347,131916,66834,16974649,1554,263990,
         117770041,33817410,196623,-2146892712,16778041,50398009,197906,50725689,33686338,196622,
         -2147351720,66347,131916,131883,131916},
        {"components","combat","target","IsNear","TUNING","SPIDER_SPITTER_MELEE_RANGE","InCooldown"}},
}

    local function same(f,s,t)
        if kind(f)~="function" or env(f)~=G then return false end
        t=t or info(f)
        if not t or t.source~=s[1] or t.linedefined~=s[2] or t.lastlinedefined~=s[3] or
           t.params~=s[4] or t.upvalues~=s[5] or t.isvararg or
           (s==patterns.brains and (t.nconsts~=1 or key(f,0)~=1)) or (s~=patterns.brains and t.nconsts~=0) or
           t.bytecodes~=#s[6]+1 or t.gcconsts~=#s[7] then return false end
        for i=1,#s[6] do if bc(f,i)~=s[6][i] then return false end end
        for i=1,#s[7] do if key(f,-i)~=s[7][i] then return false end end
        return true
    end

    local function install_roster()
        local manager,actor=raw(G,"BrainWrangler"),raw(G,"EntityScript")
        local iter=raw(G,"pairs")
        if kind(manager)~="table" or kind(actor)~="table" or info(iter).ffid~=5 then return end
        local update,sleep=raw(manager,"Update"),raw(actor,"IsAsleep")
        if not same(sleep,patterns.asleep) or not same(update,patterns.brains) then return end
        local function run(self,tick,...)
            if env(update)~=G or kind(self)~="table" or G.pairs~=iter then return update(self,tick,...) end
            -- Keep wakeups, queue mutation and all decisions in script order.
            local due=self.tickwaiters[tick]
            if due then
                for brain in G.pairs(due) do
                    self.updaters[brain]=true
                    self.instances[brain]=self.updaters
                end
                self.tickwaiters[tick]=nil
            end
            local count=-1
            if G.pairs==iter then
                count=q(902,raw(self,"updaters"),raw(self,"_safe_updaters"),actor,sleep,
                        "inst","entity","__index","IsAsleep","IsValid","IsAwake","Entity") or -1
            end
            local use_hints=count>=0
            if count<0 then
                count=0
                for b in G.pairs(self.updaters) do
                    if b.inst.entity:IsValid() and not b.inst:IsAsleep() then
                        count=count+1
                        self._safe_updaters[count]=b
                    end
                end
            end
            for i=1,count do
                if use_hints and (i-1)%8==0 then
                    q(903,raw(self,"_safe_updaters"),i,count,"inst","bt","root",
                          "components","sg","Transform","entity","Physics",
                          "combat","locomotor","children","status","lastresult")
                end
                local b=self._safe_updaters[i]
                self._safe_updaters[i]=nil
                b:OnUpdate()
                local delay=b:GetSleepTime()
                if not delay then
                    self:Hibernate(b)
                elseif delay>G.GetTickTime() then
                    self:Sleep(b,delay)
                end
            end
        end
        manager.Update=run
        return true
    end
    if q(103)==1 then
        local ok,on=G.pcall(install_roster)
        ai_queue=ok and on or false
    end
    G.print("[FrameLab] BrainQueue="..(ai_queue and "1" or "0"))
    if q(102)~=1 or not same(old,patterns.find) then return false end

    local edible_proto,avoid,infused,retired
    local can,test,index,tag
    local function food_methods()
        local class=raw(loaded,"components/eater")
        if kind(class)~="table" then return end
        local c,t,i=raw(class,"CanEat"),raw(class,"TestFood"),raw(class,"__index")
        if same(c,patterns.can) and same(t,patterns.test) and same(i,patterns.index) then
            can,test,index=c,t,i
        end
    end
    local function threat_methods()
        local class=raw(G,"EntityScript")
        if kind(class)~="table" then return end
        local m=raw(class,"HasTag")
        if same(m,patterns.tag) then tag=m end
    end
    food_methods()
    threat_methods()
    local function accept(fn,food)
        if kind(fn)~="function" then return end
        if food then
            local t=info(fn)
            if not t or not t.proto then return end
            if edible_proto~=t.proto then
                if not same(fn,patterns.edible,t) then return end
                if not can then food_methods() end
                edible_proto=t.proto
            end
            return can~=nil
        end
        if not up or retired then return end
        if avoid and avoid~=fn then return end
        if not avoid then
            if not same(fn,patterns.avoid) then return end
            local _,f=up(fn,1)
            if not same(f,patterns.infused) then return end
            if not tag then threat_methods() end
            avoid,infused=fn,f
        end
        -- Some tracing VMs keep a specialized copy of a closed upvalue.
        -- Once another mod has rewritten this closure, leave even restored
        -- versions on the original call site for the rest of this world.
        local _,current=up(fn,1)
        if current~=infused then retired=true;return end
        return tag~=nil
    end
    local function prefix(list,inst,fn,food)
        if G.rawget~=raw or G.getmetatable~=getmt or env(fn)~=G then return 0 end
        local c,t,m
        if food then
            if env(index)~=G or env(test)~=G or env(can)~=G then return 0 end
            c,t,m=can,test,index
        else
            local _,now=up(fn,1)
            if now~=infused then retired=true;return 0 end
            if env(tag)~=G or env(now)~=G then return 0 end
            m=tag
        end
        return q(901,list,inst,c,t,m,"entity","components","edible","eater","__index","__eq",
                 "__metatable","IsVisible","HasTag","_","CanEat","TestFood","caneat","spider_spitter","Entity") or 0
    end
    local function find(inst,r,fn,must,cant,one,...)
        if must~=nil or one~=nil or fn==nil or (cant==nil and (retired or (avoid and avoid~=fn))) or env(old)~=G then
            return old(inst,r,fn,must,cant,one,...)
        end
        -- A changed closure must leave this wrapper before even the first
        -- four candidates. Otherwise an early hit could hide the rewrite.
        if cant==nil and avoid and fn==avoid then
            local _,current=up(fn,1)
            if current~=infused then
                retired=true
                return old(inst,r,fn,must,cant,one,...)
            end
        end
        if inst~=nil and inst:IsValid() then
            local x,y,z=inst.Transform:GetWorldPosition()
            local list=G.TheSim:FindEntities(x,y,z,r,must,cant,one)
            local it=G.ipairs
            local step,t,k=it(list)
            -- Leave very short searches and early hits on the Lua path.
            if it==walk and k==0 and equal(t,list) and kind(list)=="table" and getmt(list)==nil then
                for i=1,4 do
                    local v=raw(list,i)
                    if v==nil then return end
                    if v~=inst and v.entity:IsVisible() and fn(v,inst) then return v end
                end
                k=4
                if raw(list,9)~=nil then
                    local food=cant~=nil
                    if (not food or (kind(cant)=="table" and raw(cant,1)=="INLIMBO" and raw(cant,2)=="outofreach")) and
                       accept(fn,food) then k=k+prefix(list,inst,fn,food) end
                end
            end
            for _,v in step,t,k do
                if v~=inst and v.entity:IsVisible() and fn(v,inst) then return v end
            end
        end
    end
    if raw(G,"FindEntity")~=old then return false end
    G.rawset(G,"FindEntity",find)
    return true
end
if q(36)==1 and q(16)==0 and (q(102)==1 or q(103)==1) and G.type(AddSimPostInit)=="function" then
    AddSimPostInit(function()
        if not (G.TheWorld and G.TheWorld.ismastersim) then return end
        local ok,on=G.pcall(install_find)
        ai_find=ok and on or false
        G.print("[FrameLab] FindEntity="..(ai_find and "1" or "0"))
    end)
end
end
