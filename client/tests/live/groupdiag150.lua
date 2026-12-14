local sj=G.rawget(G,"starvejit")
local statusjit=(sj and sj.status) or G.rawget(G,"QAStatus")
local snap=G.rawget(G,"FrameLabSnapshot")
local sim=G.TheSim
local function line(...) print("[CL13]",...) end
local take,flush=G.rawget(G,"QATake"),G.rawget(G,"QAFlush")
if sj then
    local function init()
local root=G.CWD:gsub("\\","/"):gsub("/+$",""):match("^(.*)/[dD][aA][tT][aA]$")
local function gettimer(name)
    if root and G.package and G.package.loadlib then
        return G.package.loadlib(root.."/mods/FLProbe130/sampleclock.dll",name)
    end
end
local take=gettimer("count_sample")
local flush=gettimer("finish_samples")

        return take,flush
    end
    take,flush=init()
end
if not statusjit or G.type(take)~="function" or G.type(flush)~="function" then
   line("timer_failed",G.type(take),G.type(flush),G.type(statusjit),sj and sj.version)
   G.TheSim:Quit() return
end
line("engine",sj and sj.version or "LuaJIT2",statusjit() and 1 or 0)
local function clock() return sim:GetRealTime(),1000 end
local forms={
    {"spider","spider_build","walk_loop","atk","body"},
    {"spider","spider_warrior_build","warrior_atk","walk_loop","body"},
    {"bee","bee_build","walk_loop","atk","body"},
    {"bee","bee_angry_build","idle_angry","walk_loop","body"},
    {"frog","frog","idle","atk","frogfoot"},
    {"butterfly","butterfly_basic","idle","idle_flight_loop","butterfly_leg"},
    {"bat","bat_basic","fly_loop","atk","bat_foot"},
    {"smallbird","smallbird_basic","walk_loop","atk","beak"},
    {"penguin","penguin_build","idle_loop","atk","beak"},
    {"hound","hound_ocean","run_loop","atk","hound_body"},
    {"pigman","pig_build","walk_loop","idle_happy","pig_arm"},
}
-- 11 original builds x 40 client-only animation players. No brain or physics.
local actors={}
local x0,y0,z0=inst.Transform:GetWorldPosition()
for k,f in G.ipairs(forms) do
    for j=0,39 do
        local index=40*(k-1)+j
        local e=G.CreateEntity()
        e.entity:AddTransform()
        e.entity:AddAnimState()
        e.entity:SetCanSleep(false)
        e.persists=false
        local x,z=(index%22-10.5)*.76,(G.math.floor(index/22)-9.5)*.76
        e.Transform:SetPosition(x0+x,0,z0+z)
        e.Transform:SetFourFaced()
        e.Transform:SetRotation((j%4)*90)
        local a=e.AnimState
        local clip=f[3+G.math.floor(j/4)%2]
        a:SetBank(f[1])
        a:SetBuild(f[2])
        a:PlayAnimation(clip,true)
        actors[#actors+1]={e,f[2],clip}
    end
end
local probe={}
local function observe()
    for i,row in G.ipairs(actors) do
        local v=row[1].AnimState:GetCurrentAnimationFrame()
        if not probe[i] then probe[i]={v,false} end
        if probe[i][1]~=v then probe[i][2]=true end
    end
end
-- Vary the offsets so a four-tick loop cannot alias a four-tick timer.
for _,t in G.ipairs({3,3.07,3.18,3.34,3.55,3.79,4.1,4.47}) do inst:DoStaticTaskInTime(t,observe) end
local function audit(label)
    local w,h=sim:GetScreenSize()
    local valid,animated,build,shown,awake=0,0,0,0,0
    for i,row in G.ipairs(actors) do
        local e=row[1]
        if e:IsValid() and e.AnimState:IsCurrentAnimation(row[3]) then valid=valid+1 end
        if e.AnimState:GetBuild()==row[2] then build=build+1 end
        local u,r=sim:GetScreenPos(e.Transform:GetWorldPosition())
        if u and r and u>=0 and r>=0 and u<w and r<h and e.entity:IsVisible() then shown=shown+1 end
        if not e:IsAsleep() then awake=awake+1 end
        if probe[i] and probe[i][2] then animated=animated+1 end
    end
    line("audit",label,valid,build,animated,shown,awake,0,w,h,statusjit() and 1 or 0,inst.HUD~=nil and 1 or 0,G.TheCamera:GetDistance())
end
local function counters(label)
    if not snap then return end
    local s=snap()
    local vals={}
    for _,n in G.ipairs({2,5,7,37,40,47,52,53,54,55,56,58,61,62,63,64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79}) do
        if s[n] then vals[#vals+1]=n.."="..s[n] end
    end
    line("batchstate",label,s.batch_mode or -1,s.batch_files or -1,s.batch_registered or -1,s.batch_skipped or -1)
    line("counters",label,s.trace_cache and 1 or 0,G.table.concat(vals,","))
end
local t0,freq=clock()
local after=0
local start,prev,starttick
local rows={}
local cmp={}
local function done(q,tick)
    inst:StopWallUpdatingComponent(cmp)
    flush()
    line("end",q,tick,#rows)
    counters("finish")
    audit("finish")
    for j=1,#rows,14 do
        local out={}
        for k=j,G.math.min(j+13,#rows) do
            local r=rows[k]
            out[#out+1]=G.string.format("%.0f,%.6f,%d",r[1],r[2],r[3])
        end
        line("DTSEQ",G.table.concat(out,";"))
    end
    report("STABLE")
    status("GAME_DONE")
    flmemory("end")
    inst:DoStaticTaskInTime(5,function() flmemory("post",false) end)
    inst:DoStaticTaskInTime(11,function() flmemory("later") local f=G.rawget(G,"c_framelab") if f then f() end report("FINAL") G.TheSim:Quit() end)
end
function cmp:OnWallUpdate(dt)
    local now=clock()
    if not start then
        local elapsed=(now-t0)/freq
        if elapsed>=10 and after==0 then
            after=1
            flmemory("warm")
            audit("start")
            counters("start")
            return
        elseif after==1 then
            take()
            start,prev,starttick=now,now,sim:GetTick()
            line("start",now,freq,starttick)
        end
        return
    end
    take()
    local tick=sim:GetTick()
    rows[#rows+1]={now-prev,dt*1000,tick}
    prev=now
    if now-start>=freq*18 then done(now,tick) end
end
G.TheCamera:SetDistance(38)
inst:StartWallUpdatingComponent(cmp)
