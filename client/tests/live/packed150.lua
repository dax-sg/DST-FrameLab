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
    inst:DoStaticTaskInTime(.3,function() G.TheSim:Quit() end)
end
function cmp:OnWallUpdate(dt)
    local now=clock()
    if not start then
        local elapsed=(now-t0)/freq
        if elapsed>=10 and after==0 then
            after=1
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
