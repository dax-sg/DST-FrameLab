local clock=G.rawget(G,"QAClock")
local statusjit=G.rawget(G,"QAStatus")
local snap=G.rawget(G,"FrameLabSnapshot")
local sim=G.TheSim
local function line(...) print("[CL13]",...) end
if not clock or not statusjit then line("timer_failed") G.TheSim:Quit() return end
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
-- Private A/B blocks, never an entry point of the shipped mod.
local loop={0,1,1,0}
local i,phase,n,drop,first,tstart=0,0,0,0,nil,nil
local t0,freq=clock()
local cmp={}
local function nextphase()
    i=i+1
    if i>16 then
        sim:SetFastAnimsEnabled(true)
        inst:StopWallUpdatingComponent(cmp)
        audit("finish")
        counters("finish")
        report("STABLE")
        status("GAME_DONE")
        inst:DoStaticTaskInTime(.3,function() sim:Quit() end)
        return
    end
    n,drop,tstart=0,3,nil
    phase=loop[(i-1)%4+1]
    sim:SetFastAnimsEnabled(phase==1)
end
function cmp:OnWallUpdate(dt)
    local now=clock()
    if i==0 then
        if now-t0>=10*freq then
            audit("start")
            counters("start")
            line("paired_frequency",freq)
            nextphase()
        end
        return
    end
    if drop>0 then drop=drop-1 return end
    if not tstart then first=snap() tstart=now return end
    n=n+1
    if n==22 then
        local last=snap()
        local function delta(k) return last[k]-first[k] end
        line("anim_pair",i,phase,n,tstart,now,delta(75),delta(76),delta(77),delta(78),delta(79),delta(5),delta(7),delta(47),delta(81))
        nextphase()
    end
end
G.TheCamera:SetDistance(38)
inst:StartWallUpdatingComponent(cmp)
