-- Lua entry for the external mod API of DontStarveLuaJIT2 3.6.1.
-- Opens only the module bundled with the enabled owner. No files are installed.
local ctx = ...
local G = GLOBAL
local function skip(why)
    G.print("[FrameLab] 本地模组未启动，" .. G.tostring(why))
end
if not ctx or not ctx.has_luajit or not ctx.is_windows then return skip("需要 Windows x64 和 LuaJIT2") end
if ctx.is_client ~= false then return end
if G.rawget(G,"WORLDGEN_MAIN") ~= nil then return end
if G.rawget(G,"FrameLabSnapshot") or G.rawget(G,"c_framelab") then return skip("检测到已运行的 FrameLab") end
local owner = ctx.mod_env
local folder = owner and G.rawget(owner, "modname")
if G.type(folder) ~= "string" or not folder:match("^[%w_%-]+$") then return skip("请保留英文模组文件夹名") end
local root
local workshop_id = folder:match("^workshop%-(%d+)$")
if workshop_id then
    local host = ctx.injector
    local getter = host and host.DS_LUAJIT_get_workshop_dir
    local workshop = G.type(getter)=="function" and getter()
    if G.type(workshop)=="string" and #workshop>0 then root=workshop:gsub("[/\\]+$","") .. "/" .. workshop_id end
else
    local cwd = G.rawget(G,"CWD")
    if G.type(cwd)=="string" then
        local game = cwd:gsub("\\","/"):gsub("/+$",""):match("^(.*)/[dD][aA][tT][aA]$")
        if game and game:match("^%a:/") then root = game.."/mods/"..folder end
    end
end
if not root then return skip("无法识别当前模组目录") end
local pkg = G.rawget(G,"package")
if not pkg or G.type(pkg.loadlib)~="function" then return skip("当前 LuaJIT2 未提供 package.loadlib") end
local entry, reason = pkg.loadlib(root.."/FrameLabWorld.dll", "luaopen_framelab_dst_765779")
if G.type(entry)~="function" then return skip(reason or "缺少模组 DLL") end
local q = entry(ctx.is_client)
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
    return skip(why..(q and "，代码 "..G.tostring(q) or ""))
end
local jit_status=require("jit").status
local fmt = G.string.format
print(fmt("[FrameLab] profile=765779 state=%d client=%d runtime=%d jit=%s features=%d sites=%d physics_mode=%d v=1.4.2 mod=1",
    q(0),q(16),q(36),G.tostring(jit_status()),q(14),q(15),q(58)))
if q(0) ~= 1 then return end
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
local function snapshot()
    local out={tick=G.TheSim:GetTick(), jit=jit_status(),trace_cache=trace_cache}
    for k=0,80 do out[k]=q(k) end
    return out
end
local prev
local function report()
    local s=snapshot()
    if prev then
        local ticks=s.tick-prev.tick
        local ms=s[1]-prev[1]
        print(fmt("[FrameLab] ticks=%d TPS=%.2f Bullet_ms/tick=%.3f steps=%.0f skipped=%.0f bursts=%.0f deferred_ms=%.2f lost_ms=%.2f queries=%.0f direct=%.0f",
            ticks,ms>0 and 1000*ticks/ms or 0,ticks>0 and (s[3]-prev[3])/ticks or 0,
            s[5]-prev[5],s[7]-prev[7],s[20]-prev[20],s[28],s[29]-prev[29],s[37]-prev[37],s[40]-prev[40]))
        print(fmt("[FrameLab] tag_groups=%d scans=%.0f rejected=%.0f/%.0f",
            s[80],s[77]-prev[77],s[79]-prev[79],s[78]-prev[78]))
        print(fmt("[FrameLab] tree_walks=%.0f pairs=%.0f tree_fallback=%.0f status=%.0f/%.0f nodes=%.0f changes=%.0f",
            s[72]-prev[72],s[73]-prev[73],s[74]-prev[74],s[69]-prev[69],s[68]-prev[68],
            s[70]-prev[70],s[71]-prev[71]))
        print(fmt("[FrameLab] trace_cache=%s tag_index=%d registered_empty=%.0f/%.0f skipped_candidates=%.0f/%.0f",
            G.tostring(s.trace_cache),s[61],s[63]-prev[63],s[62]-prev[62],s[67]-prev[67],s[66]-prev[66]))
    else
        print(fmt("[FrameLab] 开始采样，起始帧 %d。过几秒再执行 c_framelab() 查看结果。",s.tick))
    end
    print(fmt("[FrameLab] VM=%d jit=%s mode=%d methods=%.0f/%.0f zip=%.0f GUID_errors=%.0f v=1.4.2 mod=1",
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

