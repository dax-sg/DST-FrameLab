local clock=G.rawget(G,"QAClock")
local statusjit=G.rawget(G,"QAStatus")
local snap=G.rawget(G,"FrameLabSnapshot")
local sim=G.TheSim
local function line(...) print("[CL13]",...) end
if not clock or not statusjit then line("timer_failed") G.TheSim:Quit() return end
local function audit(label)
    local x,y,z=inst.Transform:GetWorldPosition()
    local all=sim:FindEntities(x,y,z,32)
    local w,h=sim:GetScreenSize()
    local s,c,f,v,awake,other=0,0,0,0,0,0
    for _,e in G.ipairs(all) do
        if e.prefab=="spider" or e.prefab=="treasurechest" or e.prefab=="firepit" then
            if e.prefab=="spider" then s=s+1 elseif e.prefab=="treasurechest" then c=c+1 else f=f+1 end
            local u,r=sim:GetScreenPos(e.Transform:GetWorldPosition())
            if u and r and u>=0 and r>=0 and u<w and r<h and e.entity:IsVisible() then v=v+1 end
            if not e:IsAsleep() then awake=awake+1 end
        else other=other+1 end
    end
    line("audit",label,s,c,f,v,awake,other,w,h,statusjit() and 1 or 0,inst.HUD~=nil and 1 or 0,G.TheCamera:GetDistance())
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
