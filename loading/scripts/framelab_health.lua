-- Shared, stock Lua 5.1 entry. Does not require jit/ffi, open DLLs, change
-- options, walk directories, or touch the simulation. The UI is client-only.
local G=GLOBAL
local env=G.getfenv(1)
local raw,put,kind,pcall,pairs,ipairs=G.rawget,G.rawset,G.type,G.pcall,G.pairs,G.ipairs
local str,num,format,floor=G.tostring,G.tonumber,G.string.format,G.math.floor
local role=raw(env,"FrameLabStatusRole")
local client=role=="client"
local version=client and "1.12.0" or "1.10.0"
local expected=client and 11200 or 11000
local folder=raw(env,"modname") or ""
local info=raw(env,"modinfo") or {}
local workshop=client and "3856217180" or "3856217184"
local function global(key) return raw(G,key) end
local function field(t,k) if kind(t)=="table" then return raw(t,k) end return nil end
local function call(fn,...)
    if kind(fn)=="function" then
        local ok,v=pcall(fn,...)
        if ok then return v end
    end
    return nil
end
local function obj(t) return kind(t)=="table" and t or {} end
local function method(t,k,...)
    if kind(t)=="table" then return call(t[k],t,...) end
end
local function lang()
    local code=call(field(global("LOC"),"GetLocaleCode")) or global("locale")
        or field(global("LanguageTranslator"),"defaultlang")
    if not code and (info.name or ""):find("优化",1,true) then code="zh" end
    return code=="zh" or code=="zhr" or code=="zht"
end
local function opt(k,d)
    local v=call(raw(env,"GetModConfigData"),k,client)
    return kind(v)=="number" and v or d
end
local function semver(b)
    if kind(b)=="number" and b>0 and b<1000000 and b%1==0 then
        return format("%d.%d.%d",floor(b/10000),floor(b/100)%100,b%100)
    end
end
local function bit(mask,b) return kind(mask)=="number" and mask%(b*2)>=b end
local function api_owner(api)
    if kind(field(api,"Status"))=="function" then
        return field(api,"FrameLabOwner")=="framelab.windows.v6" and "own" or "other"
    end
end
-- Snapshot only DST's published metadata. Indexed, enabled and actually
-- executing are intentionally separate. An index is not a Steam receipt.
local known={
    ["workshop-3444078585"]="host",dontstarveluajit2="host",
    ["workshop-3853257361"]="sj",starvejit="sj",
    ["workshop-3846243786"]="installer",["workshop-3833494568"]="peer",dstfastloading="peer",
    ["workshop-3858124859"]="wild",dstrenderbatch="wild",
    ["workshop-3844633071"]="tween",dstanimationtween="tween",
}
known["workshop-"..workshop]="self"
known[client and "framelabclient" or "framelab"]="self"
local function roster()
    local index,manager=global("KnownModIndex"),global("ModManager")
    local out,active,seen={},{},{}
    local function inspect(id)
        if kind(id)~="string" or seen[id] then return end
        seen[id]=true
        local key=id:lower()
        local tag=known[key] or known[key:gsub("[_%- ]","")]
        local meta=obj(method(index,"GetModInfo",id))
        local title=field(meta,"name")
        title=kind(title)=="string" and title:lower():gsub("%s","") or ""
        if id==folder then tag="self"
        elseif not tag then
            if title== (client and "framelabclient" or "framelabserver")
              or title:find(client and "framelab·客户端优化" or "framelab·服务端优化",1,true) then tag="self"
            elseif title:find("dontstarveluajit2",1,true) then tag="host"
            elseif title=="starvejit" then tag="sj"
            elseif key:find("hypersmooth",1,true) or key:find("240fps",1,true)
              or title:find("hypersmooth",1,true) or title:find("240fps",1,true)
              or title:find("240补帧",1,true) then tag="legacy" end
        end
        if tag then
            local row=out[tag] or {count=0,enabled_count=0}
            local on=id==folder or active[id] or method(index,"IsModEnabledAny",id)==true
            if on or not row.version then row.version=field(meta,"version") or row.version end
            row.count=row.count+1
            if on then row.enabled=true row.enabled_count=row.enabled_count+1 end
            out[tag]=row
        end
    end
    for _,id in pairs(obj(method(manager,"GetEnabledModNames"))) do
        if kind(id)=="string" then active[id]=true end
    end
    for id in pairs(active) do inspect(id) end
    for _,id in pairs(obj(method(index,"GetModNames"))) do inspect(id) end
    for id in pairs(known) do
        if id:find("^workshop%-") and not seen[id] and method(index,"GetModInfo",id) then inspect(id) end
    end
    inspect(folder)
    return out
end
-- Machine codes remain available in the raw APIs. The UI translates
-- every reason emitted by the transfer and save readers.
local reasonText={
    none="无",normal="正常",failed="失败",rejected="未通过校验",recovered="已恢复",awaiting_upgrade="等待升级",
    unavailable="不可用",off="关闭",bound="已绑定",unsupported="不支持",missing="缺失",changed="已变化",
    no_world="世界未就绪",incompatible_source="来源世界不兼容",reader_unsupported="读取器不兼容",
    tuning_changed="世界参数变化",native_preflight="原生预检未通过",source_veto="来源模组未允许复用",
    cleanup_failed="清理失败",save_failed="保存失败",schedule_failed="调度失败",disconnect="已断开",
    connect_failed="连接失败",world_changed="世界已切换",teardown_failed="旧世界退出失败",
    load_failed="载入失败",read_failed="读取失败",read_timeout="读图超时",timer_unavailable="计时器不可用",
    unsupported_target="目标世界不支持",incompatible_target="目标世界不兼容",target_veto="目标模组未允许复用",
    invalid_meta="世界元数据无效",invalid_map="地图校验失败",module_reload_failed="脚本重载失败",
    asset_load_failed="资源载入失败",asset_state="资源状态不一致",mod_init_failed="模组初始化失败",
    world_missing="目标世界未就绪",after_enter_failed="进入后回调失败",load_superseded="读图请求被替代",
    config="配置变化",event_change="活动变化",thread="线程状态变化",threads="线程状态变化",
    runtime="运行入口",enter="启动中",module="模块不可用",["game-layout"]="程序未匹配",
    ["native-rejected"]="原生拒绝",unresolved="状态未知",host="前置未就绪",["host-api"]="前置接口",
    duplicate="重复副本",path="目录",workshop="工坊路径",folder="目录名",loadlib="加载接口",
}
local cached
local function refresh() cached=obj(call(roster)) end
local function collect(details,previous)
    if not cached then refresh() end
    local list=cached
    local zh=lang()
    local function tr(a,b) if zh then return a else return b end end
    local yes,no,unknown=tr("是","Yes"),tr("否","No"),tr("未知","Unknown")
    local on,off,partial,back=tr("已运行","Active"),tr("关闭","Off"),tr("部分生效","Partial"),tr("已回退","Fallback")
    local ready,paused,away=tr("就绪","Ready"),tr("已暂停","Paused"),tr("已让出","Deferred")
    local enabled,listed,absent=tr("已启用","Enabled"),tr("仅收录","Indexed only"),tr("未检测到","Not detected")
    local function flag(x) return x and yes or no end
    local function state(key,extra) return (extra or field(list[key],"enabled")) and enabled or list[key] and listed or absent end
    local boot=obj(global("FrameLabBoot_"..role))
    local meta=info.version
    local compat=obj(call(global("FrameLabCompatibility")))
    local build=num(compat.native_build)
    local native=compat.native==true
    local arch,platform=global("APP_ARCHITECTURE"),global("PLATFORM")
    local game=num(global("APP_VERSION"))
    local profile=num(compat.game_build) or 0
    local supported=game==765779 or game==768513 or game==768736
    local proof=boot.host==true or native or compat.version~=nil
    local host=field(list.host,"version")
    local hostActive=field(list.host,"enabled")
    local duplicate=boot.duplicate or compat.duplicate or (field(list.self,"enabled_count") or 0)>1
    local sj=field(global("starvejit"),"version")~=nil or boot.stage=="starvejit"
    local loadOwner=api_owner(global("DSTFastLoading"))
    local jump=global("DSTFastJump")
    local jumpOwner=api_owner(jump)
    local standalone=compat.standalone or loadOwner=="other" or jumpOwner=="other"
    local loading=call(global("FrameLabLoadingStatus")) or compat.loading
    loading=kind(loading)=="string" and loading or ""
    local join=loading:find("join=1",1,true)~=nil
    local fast=loading:find("jump=1",1,true)~=nil
    local save=obj(call(global("FrameLabSaveStatus")))
    local mask=num(compat.disabled_mask) or 0
    local flags=num(compat.feature_mask)
    local visible=global("TheWorld")~=nil
    local wild=client and (compat.render_deferred or compat.wildrender)
    local restart=compat.restart_required or (meta and meta~=version) or (boot.version and boot.version~=version)
        or (compat.version and compat.version~=version) or (build and build>0 and build~=expected)
        or (boot.folder and boot.folder~=folder) or (native and game and profile>0 and game~=profile)
    local code=compat.reason_code or boot.stage
    local status,label,hint,tone
    local function set(k,t,h,c) status,label,hint,tone=k,t,h,c end
    local relaunch=tr("完全退出游戏再启动，专服请重启当前分片。","Quit and relaunch the game or restart this shard.")
    local verify=tr("核对前置与模组版本、DLL 和启动日志，再重启。","Check the host, mod files, DLL and startup log. Then relaunch.")
    local unavailable=tr("未运行","Inactive")
    local hstatus=proof and tr("已握手","Connected") or state("host")
    local active_path=join or fast or save.state=="ready" or save.state=="partial"
    local function severe(k,t,h) set(k,t,h,"bad") end
    local badhost={[-44]=true,[-54]=true,[-56]=true,[-60]=true}
    local r3bad=client and not wild and compat.r3_selected and not compat.r3_ready
    local missing=not native or (opt("FastJoin",1)==1 and not join and not standalone)
        or (client and opt("FastJump",0)==1 and not fast and not compat.jump_deferred and not standalone)
        or (opt("LargeSaveMode",1)~=0 and save.state~="ready")
    if (arch and arch~="x64") or (kind(platform)=="string" and not platform:match("^WIN")) then
        severe("platform",tr("需 Windows 64 位","Windows x64 required"),tr("请启动 Windows 64 位版游戏。","Start the 64-bit Windows game."))
    elseif sj then
        severe("conflict",tr("引擎冲突","Engine conflict"),tr("StarveJIT 正在运行。只保留一套引擎并重启。","StarveJIT is running. Use one engine and relaunch."))
    elseif duplicate or code=="duplicate" or compat.native_code==-55 then
        severe("duplicate",tr("重复启用","Duplicate copies"),tr("关闭同一端多余的 FrameLab 副本并重启。","Disable duplicate copies for this role and relaunch."))
    elseif restart then
        set("restart",tr("需要重启","Restart required"),relaunch,"warn")
    elseif code=="host-api" or code=="loadlib" or code=="vm" or badhost[compat.native_code] then
        severe("host-api",tr("前置接口不兼容","Host API mismatch"),tr("核对 DontStarveLuaJIT2 插件接口和 VM。已验证 3.7.0。","Check the DontStarveLuaJIT2 plugin API and VM. Tested with 3.7.0."))
    elseif not proof then
        if code=="host" then
            severe("host",tr("前置未就绪","Host not ready"),tr("检查前置的 LuaJIT 模式和 Windows 版本并重启。","Check the LuaJIT VM and Windows build, then relaunch."))
        elseif hostActive then
            severe("no-handshake",tr("前置未响应","Host not responding"),tr("前置已启用。检查安装步骤、插件设置和启动日志，然后重启。","Enabled. Check host installation, plugin settings and log. Relaunch."))
        elseif list.host then
            severe("disabled",tr("前置未启用","Host disabled"),tr("启用 DontStarveLuaJIT2 并按说明安装，完成后重启。","Enable DontStarveLuaJIT2, follow its setup guide and relaunch."))
        else
            severe("missing",tr("未检测到前置","Host not detected"),tr("检查并启用 DontStarveLuaJIT2（工坊 3444078585）。","Check and enable DontStarveLuaJIT2 (Workshop 3444078585)."))
        end
    elseif not native and (code=="game-layout" or game and not supported and code~="module") then
        set("profile",tr("等待适配","Build not matched"),tr("当前程序未匹配原生配置。查看功能页确认可用路径。","No matching native profile. See Features for remaining paths."),"warn")
    elseif code=="folder" or code=="path" or code=="workshop" then
        severe("path",tr("目录不可用","Invalid mod folder"),tr("核对工坊文件或本地英文目录名。","Verify Workshop files or use an ASCII mod folder."))
    elseif not native then
        set("native",active_path and partial or tr("原生未启动","Native inactive"),verify,active_path and "warn" or "bad")
    elseif (num(compat.skipped_steps) or 0)>0 or compat.physics_mode==2 then
        severe("physics",tr("检查物理设置","Check physics"),tr("发现子步限制或跳步，请检查物理设置。","A substep cap or skipped steps were detected. Check physics settings."))
    elseif missing or r3bad or (num(compat.fallback_count) or 0)>0 or standalone or compat.jump_deferred
      or (wild and not compat.wildrender_dll) or (not wild and (compat.shader_unavailable
      or compat.bloom_unavailable or compat.draw_unavailable and not compat.animation_tween)) then
        set("partial",partial,tr("请查看功能和兼容页。已让出的入口不会重复接管。","Check Features and Compatibility for deferred or fallback paths."),"warn")
    elseif wild then
        set("shared",tr("兼容模式","Compatible"),tr("野生渲染加速持有绘制入口，FrameLab 已让出渲染。","WildRender owns drawing. FrameLab rendering is deferred."),"ok")
    else
        set("ok",tr("已生效","Running"),tr("原生模块已运行。仅打开详情时采集详细统计。","Native module is running. Detailed counters are read on demand."),"ok")
    end
    local out={status=status,label=label,tone=tone,hint=hint,chinese=zh,role=role,version=version,
        declared=meta,native=native,build=build,dll_version=semver(build),game=game,profile=profile,
        host_version=host,provider=boot.provider,host_active=proof,host_enabled=hostActive==true,
        host_known=list.host~=nil,folder=folder,duplicate=duplicate==true,restart=restart==true,
        code=code,native_code=compat.native_code,mask=mask,flags=flags,
        wild=wild==true,standalone=standalone==true,join=join,jump=fast,saves=save.state,
        in_world=visible,skipped=compat.skipped_steps}
    if not details then return out end
    local pages,rows={}
    out.pages=pages
    local function page(a,b)
        rows={}
        pages[#pages+1]={title=tr(a,b),rows=rows}
    end
    local function row(a,b,v,t)
        rows[#rows+1]={key=tr(a,b),value=str(v or unknown),tone=t}
    end
    local function val(n) return n==nil and "-" or str(n) end
    local function pair(a,b) return val(a).." / "..val(b) end
    local function mb(x) return kind(x)=="number" and format("%.2f",x/1048576) or "-" end
    local function ms(x) return kind(x)=="number" and format("%.2f ms",x) or "-" end
    local function explain(k)
        if kind(k)~="string" then return "-" end
        if zh and reasonText[k] then return reasonText[k] end
        return (k:gsub("_"," "))
    end
    local function feature(b)
        if not native or bit(mask,b) then return back end
        if not flags then return unknown end
        return bit(flags,b) and on or off
    end
    local function missing_state(is_on,wanted) return is_on and on or (wanted and back or off) end
    local snap=obj(call(global("FrameLabSnapshot")))
    local ram=obj(call(global("FrameLabLoadingDiagnostics")))
    local j=jumpOwner=="own" and obj(call(field(jump,"Diagnostics"))) or {}
    local source=boot.folder or folder
    local origin=source:match("^workshop%-%d+$") and tr("工坊","Workshop") or tr("本地","Local")
    local saveState=({ready=ready,partial=partial,unavailable=back,off=off})[save.state] or unavailable
    local joinState=standalone and away or missing_state(join,opt("FastJoin",1)==1)
    local jumping=j.phase and j.phase~="idle"
    local jumpState=(standalone or compat.jump_deferred) and away or j.reuse_disabled and back
        or jumping and tr("切换中","In transit") or fast and (jumpOwner=="own" and ready or enabled)
        or missing_state(false,opt("FastJump",0)==1)
    local activewild=compat.wildrender_dll==true
    local tween=compat.animation_tween or field(list.tween,"enabled")
    local r3=not native and unavailable or wild and away or not compat.r3_selected and off
        or not compat.r3_ready and back or (compat.r3_status==3 and compat.r3_requested and on or ready)
    local bloom=wild and away or missing_state((snap.high_view_bloom or 0)>0,client and opt("HighViewBloom",0)>0)
    local envname=jumping and tr("切换中","In transit") or not visible and tr("主菜单","Menu")
        or call(function() return global("TheWorld"):HasTag("cave") end) and tr("洞穴","Caves") or tr("地面","Surface")
    out.context=envname
    page("运行环境","Runtime")
    row("信息文件 / 脚本","Mod info / script",pair(meta,version))
    row("运行 DLL / 构建号","DLL / build",pair(out.dll_version,build),native and not restart and "ok" or "warn")
    row("游戏 / 原生配置","Game / profile",pair(game,profile>0 and profile or nil))
    row("平台 / 进程","Platform / arch",pair(platform,arch))
    row("前置文件 / 运行版本","Host files / runtime",pair(host,boot.provider))
    row("DontStarveLuaJIT2","DontStarveLuaJIT2",hstatus,proof and "ok" or "bad")
    row("加载来源","Source",origin.."  "..source)
    row("需要重启","Restart required",flag(restart)..(restart and compat.restart_options and ("  "..compat.restart_options) or ""),restart and "warn" or nil)
    row("入口 / 原生代码","Entry / native code",pair(native and on or explain(code),compat.native_code or compat.last_rejection))
    page("功能与回退","Features")
    row("原生物理 / 跳过子步","Physics / skipped steps",pair(feature(1),compat.skipped_steps),compat.skipped_steps==0 and "ok" or "warn")
    row("空间查询 / 实体优化","Spatial / entities",pair(feature(32768),feature(16384)))
    -- The RAM loader can own ZIP reads while FL_ZIP (legacy) is off.
    -- Keep its actual counter on the RAM page, separate from that bit.
    row("Lua 直调 / 旧解压入口","Direct Lua / legacy ZIP",pair(feature(131072),feature(262144)))
    row("快速进服","Fast join",joinState)
    row("大型存档恢复","Large save recovery",saveState)
    if client then
        row("快速跳转","Fast transfer",jumpState)
        row("R3 / 高空泛光","R3 / adaptive bloom",pair(r3,bloom))
    else
        row("生物寻敌 / 行为树","AI search / brain queue",pair(snap.ai and on or unavailable,snap.brain_queue and on or unavailable))
        row("节奏恢复 / 追赶","Pacing / catch-up",pair(snap.pacing_recoveries,flag(snap.catching_up)))
    end
    row("运行掩码 / 关闭掩码","Active / disabled mask",pair(flags,mask))
    row("局部重试 / 最近拒绝码","Retries / last rejection",pair(compat.fallback_count,compat.last_rejection))
    page("兼容性","Compatibility")
    row("FrameLab 已启用 / 收录","Copies active / indexed",pair(field(list.self,"enabled_count"),field(list.self,"count")),duplicate and "bad" or nil)
    row("StarveJIT", "StarveJIT",sj and on or state("sj",compat.starvejit_companion),sj and "bad" or nil)
    row("独立加速安装包","Standalone installer",state("installer",compat.loading_companion))
    row("独立加载 / 跳转入口","Standalone loader / jump",standalone and on or absent)
    row("快速加载 / 跨世界","Fast Loading / migration",state("peer",compat.loading_peer)..(compat.jump_deferred and " / "..away or ""))
    row("额外代理 DLL","Extra proxy DLL",native and flag(compat.local_proxy) or unknown,compat.local_proxy and "warn" or nil)
    if client then
        row("野生渲染加速","WildRender",activewild and tr("DLL 已加载","DLL loaded") or state("wild",compat.wildrender_configured))
        row("DST 动画补帧","Animation Tween",compat.animation_tween_api and tr("接口已就绪","API ready") or state("tween",tween))
        row("240FPS / HyperSmooth","240FPS / HyperSmooth",state("legacy",compat.legacy_animation),compat.legacy_animation and "warn" or nil)
    end
    if client then
        page("渲染与补帧","Rendering & Tween")
        local r=obj(snap.r3 or call(global("FrameLabRenderStats")))
        local sample=visible and not jumping and call(global("FrameLabTweenSample"),previous) or nil
        out.sample=sample
        sample=obj(sample)
        local wait=tr("入场后采样","Sample in world")
        local ts=({active=on,disabled=off,["no-api"]=tr("无接口","No API"),
            ["not-installed"]=tr("未挂接","Not installed"),["not-detected"]=absent,unavailable=unknown})[sample.state]
        local joint=wild and away or not visible and wait or jumping and envname
            or not compat.r3_selected and off or not sample.complete and tr("未确认","Unconfirmed")
            or sample.joint_active and tr("同时生效","Both active") or tr("等待计数增长","Waiting for activity")
        local backend=r.gles==2 and "GLES2" or r.gles==3 and "GLES3" or "-"
        local route=compat.render_owner_changed and tr("待重启","Restart") or wild and (activewild and "WildRender" or away)
            or compat.r3_ready and "R3" or tr("默认","Default")
        local r2=(wild or tween or compat.r3_selected or compat.r3_startup_selected) and paused
            or (snap.mesh_option or 0)>0 and (snap.mesh_requested==1 and on or ready) or off
        row("绘制入口 / R3 后端","Owner / R3 backend",pair(route,backend))
        row("R3 状态 / 状态码","R3 / code",pair(r3,r.status))
        row("动画补帧 / 联动","Tween / joint output",pair(ts or (not visible and wait or unknown),joint),sample.joint_active and "ok" or nil)
        row("R2 / R3 请求","R2 / R3 request",pair(r2,flag(r.requested)))
        row("合批 / 节省绘制","Batches / draws saved",pair(r.batches,r.saved))
        row("几何命中 / 未命中","Geometry hits / misses",pair(r.geometry_hits,r.geometry_misses))
        row("缓存淘汰 / 缓存 MiB","Evictions / cache MiB",pair(r.evictions,mb(r.cache_bytes)))
        row("布局 / 着色器回退","Layout / shader fallback",pair(r.layout_fallback,r.shader_fallback))
        row("缓冲回退 / 失败","Buffer fallback / failures",pair(r.buffer_fallback,r.failures))
    end
    page("纯内存加载","RAM loading")
    row("资源目录 / 上限 MiB","Catalog / limit MiB",pair(mb(ram.bytes),mb(ram.limit)))
    row("共享缓存 MiB","Shared cache MiB",mb(ram.cache_bytes))
    row("脚本命中 / 未命中","Script hits / misses",pair(ram.source_hits,ram.script_miss))
    row("压缩包命中 / 快速解压次数","ZIP hits / fast inflates",pair(ram.zip_hits,ram.fast_inflate))
    row("预读失败 / 拒绝","Read failures / denied",pair(ram.failed,ram.denied))
    if client then
        row("动画缓存 / 上限 MiB","Animation / limit MiB",pair(mb(ram.anim_live),mb(ram.anim_cap)))
        row("动画命中 / 等待未中","Anim hits / wait misses",pair(ram.anim_stream_hits,ram.anim_wait_misses))
        row("动画失败 / 不匹配","Anim failures / mismatch",pair(ram.anim_bad,ram.anim_mismatch))
        row("动画峰值 MiB","Anim peak MiB",mb(ram.anim_peak))
    end
    page("存档与跳转","Saves & transfers")
    local last=obj(save.last)
    row("存档读取 / 失败","Save reads / failures",pair(save.reads,save.failed))
    row("超限 / 已恢复","Over limit / recovered",pair(save.limits,save.recovered))
    row("最近读取 / 解析","Last read / decode",pair(ms(last.ms),ms(last.decode_ms)))
    row("数据量 MiB / 结果","Read MiB / result",pair(mb(last.bytes),explain(last.result)))
    if client then
        row("下洞 / 回地面成功","To caves / to surface",pair(j.cave_success,j.forest_success))
        row("跳转成功 / 尝试","Transfers / attempts",pair(j.successful,j.attempts))
        row("跳转读图 / 读取失败","Map read / errors",pair(ms(j.map_ms),j.map_errors))
        row("跳转恢复 / 回退","Recovered / fallbacks",pair(j.map_recoveries,j.fallbacks))
        row("上次回退原因","Last fallback",explain(j.last_fallback),j.last_fallback and j.last_fallback~="none" and "warn" or nil)
    else
        row("世界 / 旧版读取器","Shard / legacy reader",pair(explain(save.shard),explain(save.legacy)))
        row("读取峰值 MiB","Peak read MiB",mb(save.peak_bytes))
        row("累计读取耗时","Total read time",ms(save.total_ms))
    end
    return out
end
-- Do not claim ownership twice, even if two copies register before the host.
local key="FrameLabHealth_"..role
if global(key) then return end
put(G,key,collect)
local function summary(full)
    refresh()
    local d=collect(full)
    G.print(format("[FrameLabHealth] %s %s status=%s host=%s dll=%s profile=%s disabled=%d %s  %s",
        role,version,d.status,str(d.host_active),str(d.build),str(d.profile),d.mask,d.label,d.hint))
    if full then
        for _,p in ipairs(d.pages) do
            for _,v in ipairs(p.rows) do G.print("[FrameLabHealth] "..p.title.." | "..v.key.." = "..v.value) end
        end
    end
    return d
end
if client or not global("FrameLabHealth") then
    put(G,"FrameLabHealth",collect)
    put(G,"c_framelab_health",function() return summary(true) end)
end
if client then
    put(env,"FrameLabStatusUI",{get=collect,refresh=refresh,show=opt("StatusPanel",1)~=0})
else
    put(G,"c_framelab_shard",function() return summary(true) end)
    local init=raw(env,"AddSimPostInit")
    if kind(init)=="function" then
        init(function()
            local world=global("TheWorld")
            if world and world.ismastersim then
                local success=pcall(summary,false)
                if not success then G.print("[FrameLabHealth] shard status unavailable") end
            end
        end)
    end
end
