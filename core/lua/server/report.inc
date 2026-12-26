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
local function snapshot(mode)
    if mode=="panel" then
        return {ai=ai_find,brain_queue=ai_queue,pacing_recoveries=q(933),catching_up=q(935)==1,
            cpu_split=cpu_state,jit=jit_status()}
    end
    local out=counters(105)
    out.compatibility=compatibility()
    out.saves=save_status()
    out.loading=loading_status
    out.tick=G.TheSim:GetTick()
    out.jit=jit_status()
    out.trace_cache=trace_cache
    out.cpu_split=cpu_state
    out.ai=ai_find
    out.brain_queue=ai_queue
    out.pacing_recoveries,out.stock_capped_ms,out.catching_up=q(933),q(934),q(935)==1
    return out
end
local prev
local function report()
    restart_notice()
    print("[FrameLab] version=1.12.0 native_build="..G.tostring(build).." compat="..G.tostring(code))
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
    print(fmt("[FrameLab] VM=%d jit=%s mode=%d methods=%.0f/%.0f zip=%.0f GUID_errors=%.0f v=1.12.0 mod=1",
        s[36],G.tostring(s.jit),s[58],s[59],s[42],s[41],s[47]))
    prev=s
end
G.rawset(G,"FrameLabSnapshot",snapshot)
G.rawset(G,"c_framelab",report)
