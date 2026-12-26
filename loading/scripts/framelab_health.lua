-- Shared, stock Lua 5.1 entry. Does not require jit/ffi, open DLLs, change
-- options, walk directories, or touch the simulation. The UI is client-only.
local G=GLOBAL
local env=G.getfenv(1)
local raw,put,kind,pcall,pairs,ipairs=G.rawget,G.rawset,G.type,G.pcall,G.pairs,G.ipairs
local str,num,format,floor=G.tostring,G.tonumber,G.string.format,G.math.floor
local role=raw(env,"FrameLabStatusRole")
local client=role=="client"
local version=client and "1.15.0" or "1.12.0"
local expected=client and 11500 or 11200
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
local function finite(n)
    return kind(n)=="number" and n==n and n>-1e100 and n<1e100 and n or nil
end
local function invoke(t,k,...) return t[k](t,...) end
local function method(t,k,...)
    if kind(t)=="table" then return call(invoke,t,k,...) end
end
local function is_chinese(code)
    if kind(code)~="string" then return false end
    code=code:lower():gsub("_","-")
    return code=="zh" or code=="zhr" or code=="zht" or code=="chs" or code=="cht"
        or code=="schinese" or code=="tchinese" or code=="chinese"
        or code:sub(1,3)=="zh-" or code=="chinese-simplified" or code=="chinese-traditional"
end
local function lang()
    local code=call(field(global("LOC"),"GetLocaleCode"))
    local tr=field(global("LanguageTranslator"),"defaultlang")
    local env=global("locale")
    return is_chinese(code) or is_chinese(env) or is_chinese(tr)
        or (not code and not env and not tr and (info.name or ""):find("优化",1,true)~=nil)
end
local function opt(k,d)
    local v=call(raw(env,"GetModConfigData"),k,client)
    return finite(v) or d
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
local function collect(details,previous,selected)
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
    local supported=game==765779 or game==768513 or game==768736 or game==768999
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
    local publicOnly=loading:find("layout=public-lua",1,true)~=nil
    local assets=client and loading:find("assets_requested=1",1,true)~=nil
    local wantsAssets=client and join and opt("FastAssets",1)==1
    local assetsMiss=wantsAssets and not assets and loading:find("assets_requested=0",1,true)~=nil
    local peerJump=client and compat.jump_deferred==true
    local r3Wanted=client and (compat.r3_selected==true or (compat.r3_selected==nil and opt("R3Batch",0)==1))
    local save=obj(call(global("FrameLabSaveStatus")))
    local mask=finite(num(compat.disabled_mask)) or 0
    local flags=finite(num(compat.feature_mask))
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
    local r3bad=r3Wanted and not wild and not compat.r3_ready
    local missing=not native or assetsMiss or (opt("FastJoin",1)==1 and not join and not standalone)
        or (client and opt("FastJump",0)==1 and not fast and not peerJump and not standalone)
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
        severe("host-api",tr("前置接口不兼容","Host API mismatch"),tr("核对 DontStarveLuaJIT2 插件接口和 VM。已验证 3.7.1。","Check the DontStarveLuaJIT2 plugin API and VM. Tested with 3.7.1."))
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
        set("profile",tr("原生版本未匹配","Build not matched"),
            join and tr("脚本加载仍可用。请更新适配此游戏版本的 FrameLab。","Script loading remains available. Check for a compatible FrameLab update.")
            or tr("当前游戏未匹配原生配置。请核对游戏和模组版本。","Native profile unavailable. Check your game and mod versions."),"warn")
    elseif code=="folder" or code=="path" or code=="workshop" then
        severe("path",tr("目录不可用","Invalid mod folder"),tr("核对工坊文件或本地英文目录名。","Verify Workshop files or use an ASCII mod folder."))
    elseif not native then
        set("native",active_path and partial or tr("原生未启动","Native inactive"),verify,active_path and "warn" or "bad")
    elseif (num(compat.skipped_steps) or 0)>0 or compat.physics_mode==2 then
        severe("physics",tr("检查物理设置","Check physics"),tr("发现子步限制或跳步，请检查物理设置。","A substep cap or skipped steps were detected. Check physics settings."))
    elseif missing or r3bad or (num(compat.fallback_count) or 0)>0 or standalone
      or (wild and not compat.wildrender_dll) or (not wild and (compat.shader_unavailable
      or compat.bloom_unavailable or compat.draw_unavailable and not compat.animation_tween)) then
        set("partial",partial,tr("请查看功能和兼容页。已让出的入口不会重复接管。","Check Features and Compatibility for deferred or fallback paths."),"warn")
    elseif peerJump then
        set("shared",tr("兼容模式","Compatible"),tr("快速加载负责跨世界跳转。如需切回，请关闭对方的快速穿越世界并重启。",
            "Fast Loading handles transfers. To switch, disable its fast migration and restart."),"ok")
    elseif wild then
        set("shared",tr("兼容模式","Compatible"),tr("野生渲染加速持有绘制入口，FrameLab 已让出渲染。","WildRender owns drawing. FrameLab rendering is deferred."),"ok")
    else
        set("ok",tr("已生效","Running"),tr("原生模块已运行。仅打开详情时采集详细统计。","Native module is running. Detailed counters are read on demand."),"ok")
    end
    local out={status=status,label=label,tone=tone,hint=hint,chinese=zh,role=role,version=version,
        declared=meta,native=native,build=build,revision=num(compat.revision),dll_version=semver(build),game=game,profile=profile,
        host_version=host,provider=boot.provider,host_active=proof,host_enabled=hostActive==true,
        host_known=list.host~=nil,folder=folder,duplicate=duplicate==true,restart=restart==true,
        code=code,native_code=compat.native_code,mask=mask,flags=flags,
        wild=wild==true,standalone=standalone==true,join=join,jump=fast,saves=save.state,
        in_world=visible,skipped=compat.skipped_steps,public_only=publicOnly,assets_requested=assets,
        jump_deferred=peerJump}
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
        if not native then return status=="profile" and tr("未适配","Unmatched") or unavailable end
        if bit(mask,b) then return back end
        if not flags then return unknown end
        return bit(flags,b) and on or off
    end
    local function missing_state(is_on,wanted) return is_on and on or (wanted and back or off) end
    local snap=obj(call(global("FrameLabSnapshot"),"panel"))
    local ram=obj(call(global("FrameLabLoadingDiagnostics")))
    local j=jumpOwner=="own" and obj(call(field(jump,"Diagnostics"))) or {}
    local source=kind(boot.folder)=="string" and boot.folder or folder
    local origin=source:match("^workshop%-%d+$") and tr("工坊","Workshop") or tr("本地","Local")
    local saveState=({ready=ready,partial=partial,unavailable=back,off=off})[save.state] or unavailable
    -- assets_requested describes the startup request. The actual resource
    -- hooks are independent, and the animation stream requires the ZIP hook.
    local resourceBits=client and assets and finite(ram.features) or nil
    local zipDeferred=resourceBits~=nil and resourceBits>0 and not bit(resourceBits,1)
    local noResources=resourceBits==0 or assetsMiss
    local animLive=(finite(ram.anim_cap) or 0)>0
    out.resource_mask,out.resource_zip_deferred=resourceBits,zipDeferred
    out.animation_cache=animLive and not zipDeferred and not noResources
    local joinState=standalone and away or (join and publicOnly) and tr("仅脚本加载","Scripts only")
        or zipDeferred and tr("脚本运行，资源 ZIP 让出","Scripts, asset ZIP deferred")
        or noResources and tr("脚本运行，资源回退","Scripts, prefetch fallback")
        or (join and assets and animLive) and tr("脚本与资源预取","Scripts + prefetch")
        or (join and assets) and tr("脚本运行，预取已请求","Scripts, prefetch requested")
        or join and tr("脚本加载","Script loading") or missing_state(false,opt("FastJoin",1)==1)
    local jumping=j.phase and j.phase~="idle"
    local jumpState=peerJump and tr("由快速加载接管","Handled by Fast Loading")
        or standalone and away or j.reuse_disabled and back
        or jumping and tr("切换中","In transit") or fast and (jumpOwner=="own" and ready or enabled)
        or missing_state(false,opt("FastJump",0)==1)
    local activewild=compat.wildrender_dll==true
    local tween=compat.animation_tween or field(list.tween,"enabled")
    local waiting=tr("待进入世界","Waiting for world")
    local r3=wild and away or not r3Wanted and off or not native and unavailable
        or not compat.r3_ready and back or not visible and waiting
        or compat.r3_status==3 and compat.r3_requested and tr("已合批","Batched")
        or compat.r3_status==1 and tr("已安装","Installed")
        or compat.r3_requested==false and paused or ready
    local adaptive=obj(snap.bloom)
    local bloom=wild and away or not client and off
        or (finite(snap.high_view_bloom) or 0)>0 and (adaptive.enabled==false and paused
            or adaptive.attached==true and on or ready)
        or missing_state(false,opt("HighViewBloom",0)>0)
    local envname=jumping and tr("切换中","In transit") or not visible and tr("主菜单","Menu")
        or call(function() return global("TheWorld"):HasTag("cave") end) and tr("洞穴","Caves") or tr("地面","Surface")
    out.context=envname
    local cpu=({off=off,idle=tr("空闲","Idle"),waiting=tr("等待配对","Waiting"),
        active=on,unsupported=tr("不支持","Unsupported"),restricted=tr("受限","Restricted"),
        external=tr("外部控制","External"),busy=tr("占用中","Busy"),system_error=tr("系统错误","OS error"),
        restore_failed=tr("恢复失败","Restore failed"),unavailable=unavailable})[snap.cpu_split]
        or (opt("CpuSplit",0)==1 and unavailable or off)
    local jitState=snap.jit==true and on or snap.jit==false and (visible and off or tr("菜单关闭","Off in menu")) or unknown
    out.cpu_split,out.jit=snap.cpu_split,snap.jit
    page("运行环境","Runtime")
    row("信息文件 / 脚本","Mod info / script",pair(meta,version))
    row("运行 DLL / 构建号","DLL / build",pair(out.dll_version,out.revision and out.revision>0 and out.revision or build),native and not restart and "ok" or "warn")
    row("游戏 / 原生配置","Game / profile",pair(game,profile>0 and profile or nil))
    row("平台 / 架构 / JIT","Platform / arch / JIT",pair(platform,arch).." / "..jitState)
    row("前置文件 / 运行版本","Host files / runtime",pair(host,boot.provider))
    row("DontStarveLuaJIT2","DontStarveLuaJIT2",hstatus,proof and "ok" or "bad")
    row("加载来源","Source",origin.."  "..source)
    row("需要重启","Restart required",flag(restart)..(restart and compat.restart_options and ("  "..compat.restart_options) or ""),restart and "warn" or nil)
    row("入口 / 原生代码","Entry / native code",pair(native and on or explain(code),compat.native_code or compat.last_rejection))
    page("功能与回退","Features")
    row("原生物理 / 跳过子步","Physics / skipped steps",pair(feature(1),compat.skipped_steps),compat.skipped_steps==0 and "ok" or "warn")
    row("空间查询 / 实体优化","Spatial / entities",pair(feature(32768),feature(16384)))
    -- The old ZIP hook is intentionally off when the RAM loader owns the ZIP.
    local archive=standalone and away or join and tr("内存加载","RAM loader")
        or bit(flags,262144) and feature(262144)==on and tr("旧入口","Legacy") or feature(262144)
    row("Lua 直调 / 脚本包","Direct Lua / script ZIP",pair(feature(131072),archive))
    row("快速进服","Fast join",joinState)
    row("大型存档恢复","Large save recovery",saveState)
    if client then
        row("快速跳转","Fast transfer",jumpState)
        row("R3 / 高空泛光","R3 / adaptive bloom",pair(r3,bloom))
    else
        row("生物寻敌 / 行为树","AI search / brain queue",pair(snap.ai and on or (native and not visible and waiting or unavailable),snap.brain_queue and on or (native and not visible and waiting or unavailable)))
        row("节奏恢复 / 追赶","Pacing / catch-up",pair(snap.pacing_recoveries,flag(snap.catching_up)))
    end
    row("运行掩码 / 关闭掩码","Active / disabled mask",pair(flags,mask))
    row("CPU 分核 / 重试 / 拒绝码","CPU split / retries / code",cpu.." / "..pair(compat.fallback_count,compat.last_rejection))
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
        local sample=(selected==nil or selected==4) and visible and not jumping and call(global("FrameLabTweenSample"),previous) or nil
        out.sample=sample
        sample=obj(sample)
        local wait=tr("入场后采样","Sample in world")
        local ts=({active=on,disabled=off,["no-api"]=tr("无接口","No API"),
            ["not-installed"]=tr("未挂接","Not installed"),["not-detected"]=absent,unavailable=unknown})[sample.state]
        local joint=wild and away or not r3Wanted and off or not native and unavailable or not visible and wait or jumping and envname
            or not sample.complete and tr("未确认","Unconfirmed")
            or sample.joint_active and tr("同时生效","Both active")
            or sample.activity=="reset" and tr("计数重置","Reset")
            or sample.activity=="idle" and tr("暂无新帧","Idle") or tr("等待计数增长","Waiting for activity")
        local backend=r.gles==2 and "GLES2" or r.gles==3 and "GLES3" or "-"
        local route=compat.render_owner_changed and tr("待重启","Restart") or wild and (activewild and "WildRender" or away)
            or compat.r3_ready and "R3" or tr("默认","Default")
        local r2=(wild or tween or compat.r3_selected or compat.r3_startup_selected) and paused
            or not native and unavailable or (finite(snap.mesh_option) or 0)>0 and (snap.mesh_requested==1 and on or ready) or off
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
    row("压缩包命中 / 快速解压次数","ZIP hits / fast inflates",pair(zipDeferred and away or ram.zip_hits,ram.fast_inflate))
    row("预读失败 / 拒绝","Read failures / denied",pair(ram.failed,ram.denied))
    if client and (zipDeferred or noResources or (not assets and not animLive)) then
        local why=zipDeferred and tr("已停用，未接管资源 ZIP","Inactive, no asset ZIP hook")
            or standalone and away or publicOnly and tr("未适配","Unmatched") or noResources and back
            or (not join and opt("FastJoin",1)==1 and unavailable or off)
        row("动画预取","Animation prefetch",why)
        if resourceBits and resourceBits>0 then
            local function resource(b) return bit(resourceBits,b) and on or unavailable end
            row("内存填充 / 音频","Memory fill / sound",pair(resource(2),resource(4)))
            row("着色器 / 纹理复用","Shaders / texture reuse",pair(resource(8),resource(32)))
            row("纹理复用次数","Texture reuses",val(ram.texture_reuse))
        end
    elseif client then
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
    if client then
        page("帧时间与恢复","Frame timing & recovery")
        local r=obj(snap.r3)
        local live=(finite(r.samples) or 0)>0
        local function us(a) return live and finite(a) and format("%.2f",a/1000) or "-" end
        local target=r.fps_target==0 and off or val(finite(r.fps_target))
        local actual=live and finite(r.present_fps) and format("%.1f",r.present_fps) or "-"
        local state=wild and away or not r3Wanted and off or not native and unavailable or not compat.r3_ready and back
            or r.minimized==1 and tr("已最小化","Minimized")
            or not visible and waiting or not r.requested and paused or r.recovering==1 and tr("等待稳定","Stabilizing")
            or r.status==3 and tr("已合批","Batched") or tr("等待绘制","Waiting")
        row("前置目标 / 提交 FPS","Host target / present FPS",pair(target,actual))
        row("提交间隔 P50 / P95 毫秒","Present P50 / P95 ms",pair(us(r.p50_us),us(r.p95_us)))
        row("P99 / 最大间隔 毫秒","P99 / maximum ms",pair(us(r.p99_us),us(r.worst_us)))
        row("有效间隔数","Interval samples",val(r.samples))
        row("累计 ≥50 毫秒 / ≥2 秒断档","Hitches / gaps (50 ms / 2 s)",pair(r.hitches,r.gaps))
        row("R3 提交状态","R3 submission",state)
        row("上下文变更 / 恢复","Context changes / recoveries",pair(r.context_changes,r.recoveries))
        row("最小化后恢复","Resumes",val(r.resumes))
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
-- On demand only. Numbers refer to initialization, not per-frame cost.
-- Do not poll a third-party profiler or rebuild the status panel here.
-- Query this only from the diagnostics command, never from OnUpdate.
local function resources(revision,verbose,zh)
    local t=call(global("FrameLabResourceBatch"))
    if kind(t)~="table" or raw(t,0)~=revision then return end
    for i=1,68 do
        local n=raw(t,i)
        if kind(n)~="number" or not (n>=0 and n<1e20) then return end
    end
    local pools=zh and {"脚本包","模组脚本","模组媒体","动画窗口","纹理","着色器","本地内容","空间快照"}
        or {"Scripts ZIP","Mod scripts","Mod media","Animation window","Textures","Shaders","Local content","Spatial snapshots"}
    local out={pools={},vm=t[38],world=t[39],abi=t[40],static_bytes=t[51]+t[52],
        physics={live=t[33],committed=t[34],sum_peaks=t[35],operations=t[36],slow=t[37]},
        work={limit=t[41],active=t[42],peak=t[43],queue_peak=t[44],locks=t[45],slow=t[46],
              wait_ns=t[47],occupied_ns=t[48],span_ns=t[49],signals=t[50],kinds={}}}
    for i,name in ipairs(pools) do
        local k=1+(i-1)*4
        out.pools[i]={name=name,live=t[k],peak=t[k+1],age_ms=t[k+2],released=t[k+3]}
        if verbose then G.print(format(zh and "[FrameLab] %s 当前 %.2f 峰值 %.2f MiB 持续 %.1f 秒 已释放 %.2f MiB"
            or "[FrameLab] %s live %.2f peak %.2f MiB nonempty %.1f s released %.2f MiB",
            name,t[k]/1048576,t[k+1]/1048576,t[k+2]/1000,t[k+3]/1048576)) end
    end
    for i,name in ipairs({"scripts","catalog","animation","hints"}) do
        local k=53+(i-1)*4
        out.work.kinds[name]={jobs=t[k],waits=t[k+1],wait_us=t[k+2],cancelled=t[k+3]}
    end
    if t[49]>0 and t[41]>0 then out.work.utilization=t[48]/t[49]/t[41] end
    if verbose then
        G.print(format(zh and "[FrameLab] 预读名额峰值 %d/%d 忙时利用率 %s 锁慢路径 %d/%d 等待 %.3f 毫秒"
            or "[FrameLab] Peak workers %d/%d occupied while busy %s slow locks %d/%d wait %.3f ms",
            t[43],t[41],out.work.utilization and format("%.1f%%",100*out.work.utilization) or "-",t[46],t[45],t[47]/1e6))
        G.print(format(zh and "[FrameLab] 物理池当前 %.2f 已提交 %.2f MiB 锁慢路径 %d/%d VM 代次 %d 世界代次 %d"
            or "[FrameLab] Bullet live %.2f committed %.2f MiB slow locks %d/%d VM generation %d world generation %d",
            t[33]/1048576,t[34]/1048576,t[37],t[36],t[38],t[39]))
    end
    return out
end
local function modules(verbose)
    local q=global("FrameLabModuleMetric")
    local zh=lang()
    local batch=call(global("FrameLabMetricBatch"))
    if kind(batch)~="table" or raw(batch,1300)~=13 then batch=nil end
    local function get(key)
        local value=batch and raw(batch,key) or call(q,key)
        return kind(value)=="number" and value==value and value or 0
    end
    local out={role=role,version=version,ready=get(1300)==13,native={},loading={}}
    if not out.ready then
        if verbose then G.print(zh and "[FrameLab] 模块统计暂不可用" or "[FrameLab] Module statistics unavailable") end
        return out
    end
    out.rounds=get(1301)
    out.pages=get(1380)
    out.revision=get(1381)
    out.resources=resources(out.revision,verbose,zh)
    out.sites=0
    local names=zh and {"时钟","物理","数学","实体","空间查询","方法分派","脚本读取","动画","代理","网络同步","帧调度","渲染","提交"}
        or {"Clock","Physics","Math","Entities","Spatial","VM dispatch","Archive","Animation","Proxy","Replication","Pacing","Render","Commit"}
    local states=zh and {"关闭","就绪","部分启用","回退","让位"} or {"off","ready","partial","fallback","yield"}
    for i,name in ipairs(names) do
        local k=1302+(i-1)*5
        local m={name=name,state=get(k),ms=get(k+1),sites=get(k+2),calls=get(k+3),error=get(k+4)}
        m.status=states[1+m.state] or "?"
        out.native[i]=m
        out.sites=out.sites+m.sites
        if verbose then G.print(format(zh and "[FrameLab] %s %s %.3f 毫秒 位点=%d 次数=%d 错误=%d"
            or "[FrameLab] %s %s %.3f ms sites=%d calls=%d error=%d",name,m.status,m.ms,m.sites,m.calls,m.error)) end
    end
    local phases=zh and {"提前预读","进服预读","跨层注册","资源调度","虚拟机绑定","版本识别"}
        or {"Prewarm","Join preload","Transfer registration","Asset dispatch","VM attach","Identification"}
    local labels=zh and {"不适用","回退","未请求","就绪","已调度"} or {"unsupported","fallback","idle","ready","busy"}
    for i,name in ipairs(phases) do
        local k=1400+(i-1)*3
        local m={name=name,state=get(k),ms=get(k+1),calls=get(k+2)}
        m.status=labels[m.state+3] or "?"
        out.loading[i]=m
        if verbose then G.print(format(zh and "[FrameLab] %s %s %.3f 毫秒 次数=%d"
            or "[FrameLab] %s %s %.3f ms calls=%d",name,m.status,m.ms,m.calls)) end
    end
    if verbose then G.print(format(zh and "[FrameLab] 启动规划=%d 位点=%d 内存页=%d 构建=%d"
        or "[FrameLab] Plans=%d sites=%d pages=%d revision=%d",out.rounds,out.sites,out.pages,out.revision)) end
    return out
end
put(G,"FrameLabModules_"..role,modules)
if client or not global("FrameLabHealth") then
    put(G,"FrameLabModules",modules)
    put(G,"c_framelab_modules",function() return modules(true) end)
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
