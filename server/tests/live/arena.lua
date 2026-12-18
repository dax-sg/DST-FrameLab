-- Disposable Win64 offline server benchmark, game 768513 only.
local sj=G.rawget(G,"starvejit")
local status=(sj and sj.status) or G.rawget(G,"Spider1000JitActive")
local ok,on=G.pcall(status)
TEST.Check("read JIT status",ok and on)
TEST.Metric("sj",sj and 1 or 0)
TEST.Metric("jit",(ok and on) and 1 or 0)
TEST.Metric("cycle",TheWorld.state.cycles)
TEST.Metric("players",#G.AllPlayers)
TEST.Check("no players",#G.AllPlayers==0)
if sj then G.print("[SJVERSION]",sj.version) end
local pkg=G.rawget(G,"package")
--[[CLOCK]]
local map=TheWorld.Map
local function origin()
    for r=0,12 do
        for i=-r,r do
            for j=-r,r do
                if math.abs(i)==r or math.abs(j)==r then
                    local x,z=i*16,j*16
                    local land=true
                    for dx=-28,28,4 do
                        for dz=-28,28,4 do
                            if dx*dx+dz*dz<=28*28 and not map:IsPassableAtPoint(x+dx,0,z+dz) then land=false break end
                        end
                        if not land then break end
                    end
                    if land then return x,z end
                end
            end
        end
    end
end
local x,z=origin()
if not x then TEST.Invalid("arena on land") return end
TEST.Metric("x",x)
TEST.Metric("z",z)
local ctx={}
local GetTick=G.GetTick
local SpawnPrefab=G.SpawnPrefab
local function spawn_all()
    local p=G.CreateEntity()
    p.entity:AddTransform()
    p.Transform:SetPosition(x,0,z)
    p.persists=false
    p:AddTag("notarget")
    p:AddTag("NOCLICK")
    local px,py,pz=p.Transform:GetWorldPosition()
    --[[RINGS]]
    -- Protect only the static plants against the fire loss observed during diagnostics.
    local protected=0
    for _,e in ipairs(spawned) do
        if e.prefab=="flower" or e.prefab=="berrybush" then
            e:AddTag("fireimmune")
            protected=protected+1
        end
    end
    TEST.Equal("protected plants",protected,200)
    TEST.Metric("plants",protected)
    ctx._sj_s1504=spawned
    ctx._sj_s1504_turrets=turrets
    ctx._sj_s1504_catapults=catapults
    return #spawned
end
local function state()
    local _G=ctx
    --[[CHECK]]
end
local previous=nil
local function audit(tag)
    local v=state()
    local sleeping=0
    for _,e in ipairs(ctx._sj_s1504) do
        if e:IsValid() and e:IsAsleep() then sleeping=sleeping+1 end
    end
    if #v.missing>0 then G.print("[ARENA_LOSS]",tag,G.table.concat(v.missing,",")) end
    TEST.Metric(tag.."_asleep",sleeping)
    for k,val in pairs(v) do
        if type(val)=="number" then TEST.Metric(tag.."_"..k,val) end
    end
    TEST.Check(tag.." awake",sleeping==0,sleeping)
    TEST.Check(tag.." day",v.phase=="day",v.phase)
    TEST.Check(tag.." complete",v.alive==1504 and #v.missing==0,v.alive)
    TEST.Check(tag.." active",v.catapults_active_mode==38,v.catapults_active_mode)
    TEST.Check(tag.." powered",v.catapults_powered==38,v.catapults_powered)
    TEST.Check(tag.." engaged",v.fighting>0 and v.catapults_with_target>0 and v.eyeturrets_with_target>0,v.fighting)
    if previous then
        TEST.Check(tag.." catapult progress",v.catapults_latest_cooldown>previous.catapults_latest_cooldown)
        TEST.Check(tag.." turret progress",v.eyeturrets_latest_cooldown>previous.eyeturrets_latest_cooldown)
    end
    previous=v
end
local cmp,ent={},{}
ent.wallupdatecomponents={[cmp]=true}
local starttick,prev,times,advances=nil,nil,{},{}
local elapsed,warm,count,periodic=0,0,0,0
local open,finished=false,false
local ticktask
local function finish()
    finished=true
    G.WallUpdatingEnts[ent]=nil
    ticktask:Cancel()
    end_reading()
    G.print("[WEB1000] END")
    local lasttick=GetTick()
    TEST.Metric("ticks_at_start",starttick)
    TEST.Metric("ticks_at_end",lasttick)
    TEST.Metric("total_ticks",lasttick-starttick)
    TEST.Metric("periodic",periodic)
    TEST.Metric("total_wall_ms",elapsed*1000)
    TEST.Metric("warm_ms",warm*1000)
    TEST.Metric("wall_updates",#times)
    TEST.Metric("total_tps",(lasttick-starttick)/elapsed)
    TEST.Metric("outer_hz",#times/elapsed)
    TEST.Metric("interval_ms",elapsed*1000/#times)
    TEST.Check("measured window",elapsed>=20 and elapsed<21.1)
    TEST.Check("progress",lasttick>starttick and periodic>0)
    TEST.Check("JIT remains enabled",status())
    audit("finish")
    for i=1,#times,20 do
        local a={}
        for j=i,math.min(i+19,#times) do
            a[#a+1]=G.string.format("%.6f/%d",times[j],advances[j])
        end
        G.print("[ARENA_SERIES]",G.table.concat(a,","))
    end
    TEST.Done()
end
local function update(dt)
    if not open then
        count=count+1
        if count==1 then return end
        warm=warm+dt
        if warm<10 then return end
        audit("start")
        starttick=GetTick()
        prev=starttick
        G.print("[WEB1000] BEGIN")
        begin_reading()
        open=true
        return
    end
    local now=GetTick()
    elapsed=elapsed+dt
    times[#times+1]=dt*1000
    advances[#advances+1]=now-prev
    prev=now
    if elapsed>=20 then finish() end
end
function cmp:OnWallUpdate(dt)
    if finished then return end
    local good,err=G.pcall(update,dt)
    if not good then
        finished=true
        G.WallUpdatingEnts[ent]=nil
        TEST.Invalid(err)
    end
end
TheWorld:PushEvent("ms_setphase","day")
TEST.After(1,function()
    TEST.Metric("ambient",#G.TheSim:FindEntities(x,0,z,28))
    local n=spawn_all()
    TEST.Metric("spawned",n)
    TEST.Metric("count",n)
    TEST.Check("expected 1504 actors",n==1504)
    TEST.Check("expected towers",#ctx._sj_s1504_turrets==50 and #ctx._sj_s1504_catapults==38)
    audit("initial")
    ticktask=TheWorld:DoPeriodicTask(FRAMES,function() if open and not finished then periodic=periodic+1 end end)
    G.WallUpdatingEnts[ent]=ent
end)
