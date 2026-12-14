-- Private fixture. Pure LuaJIT2 also executes this exact driver, without the FrameLab module.
local snap=G.rawget(G,"FrameLabSnapshot")
local function sample()
    local s=snap and snap() or {tick=G.TheSim:GetTick()}
    s.real=G.TheSim:GetRealTime()
    return s
end
local status=G.rawget(G,"Spider1000JitActive")
local jitok,jiton=G.pcall(status)
TEST.Check("read JIT status",jitok and jiton)
local init=sample()
TEST.Metric("instrumented",snap and 1 or 0)
TEST.Metric("jit",((jitok and jiton) or init.jit) and 1 or 0)
TEST.Metric("cycle",TheWorld.state.cycles)
TEST.Metric("players",#G.AllPlayers)
TEST.Metric("entities_before",G.GetTableSize and G.GetTableSize(G.Ents) or -1)
if snap then
    TEST.Metric("flags",init[14])
    TEST.Metric("sites",init[15])
    TEST.Metric("abi",init[36])
    TEST.Metric("mode",init[58])
    TEST.Check("host",init[0]==1 and init[16]==0 and init[36]==1 and init[48]==1)
    TEST.Check("jit running",init.jit)
    TEST.Check("default substeps",init[58]==0)
end
local map=TheWorld.Map
local function origin()
    for r=0,10 do
        for i=-r,r do
            for j=-r,r do
                if math.abs(i)==r or math.abs(j)==r then
                    local x,z=i*16,j*16
                    local land=true
                    for dx=-20,20,4 do
                        for dz=-20,20,4 do
                            if not map:IsPassableAtPoint(x+dx,0,z+dz) then land=false break end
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
if not x then TEST.Invalid("Could not place the arena") return end
TEST.Metric("x",x)
TEST.Metric("z",z)
local mobs={}
local positions={}
local function census()
    local asleep, velocity, changed = 0,0,0
    local alive,awake,active,moving,target=0,0,0,0,0
    for _,m in ipairs(mobs) do
        if m:IsValid() and m.prefab=="spider" and not m.components.health:IsDead() then
            alive=alive+1
            if m.brain and not m:IsAsleep() then awake=awake+1 end
            if m.Physics and m.Physics:IsActive() then active=active+1 end
            if m.sg and m.sg:HasStateTag("moving") then moving=moving+1 end
            if m.components.sleeper and m.components.sleeper:IsAsleep() then asleep=asleep+1 end
            local vx,vy,vz=m.Physics:GetVelocity()
            if vx*vx+vz*vz>0.01 then velocity=velocity+1 end
            local px,py,pz=m.Transform:GetWorldPosition()
            local old=positions[m]
            if old and ((px-old[1])^2+(pz-old[2])^2)>0.04 then changed=changed+1 end
            positions[m]={px,pz}
            if m.components.combat.target then target=target+1 end
        end
    end
    return {alive=alive,awake=awake,active=active,moving=moving,target=target,asleep=asleep,velocity=velocity,changed=changed}
end
local counts={}
local stats={}
local function metrics(label,a,b)
    local ticks=b.tick-a.tick
    local function M(k,v) TEST.Metric(label.."_"..k,v) end
    local function d(k) return b[k]-a[k] end
    M("ticks",ticks)
    M("wall_ms",d("real"))
    M("tps",ticks*1000/d("real"))
    TEST.Check(label.." wall",d("real")>0 and ticks>0)
    if snap then
        M("qpc_ms",d(1))
        M("qpc_tps",ticks*1000/d(1))
        M("phys_ms",d(3))
        M("phys_ms_per_tick",d(3)/ticks)
        M("phys_ms_per_step",d(3)/d(5))
        M("substeps",d(5))
        M("step_requests",d(4))
        M("skips",d(7))
        M("calls",d(2))
        M("fixed_ms_per_tick",d(23)/ticks)
        M("cpu_ms_per_tick",d(35)/ticks)
        M("bursts",d(20))
        M("lost_ms",d(29))
        M("direct_calls",d(40))
        M("queries",d(37))
        TEST.Check(label.." counted",d(2)>0 and d(3)>0 and d(5)>0)
        TEST.Check(label.." two substeps",math.abs(d(5)-ticks*2)<=8,d(5))
        TEST.Check(label.." no skips",d(7)==0 and d(5)==d(4))
        TEST.Check(label.." GUID matches",d(47)==0)
    end
end
local function record()
    counts[1]=census()
    TEST.Metric("night",TheWorld.state.isnight and 1 or 0)
    TEST.Metric("sleeper_start",counts[1].asleep)
    TEST.Metric("sg_moving_start",counts[1].moving)
    TEST.Metric("velocity_start",counts[1].velocity)
    TEST.Check("night at start",TheWorld.state.isnight and not TheWorld.state.iscaveday)
    TEST.Metric("entities_at_start",G.GetTableSize and G.GetTableSize(G.Ents) or -1)
    TEST.Metric("count",#mobs)
    TEST.Metric("start_awake",counts[1].awake)
    TEST.Metric("start_active",counts[1].active)
    G.print("[WEB1000] BEGIN")
    stats[1]=sample()
    local i=1
    local function take()
        i=i+1
        stats[i]=sample()
        if i==5 then G.print("[WEB1000] END") end
        counts[i]=census()
        TEST.Check("night "..i,TheWorld.state.isnight)
        if i<5 then
            TEST.After(10,take)
            return
        end
        for j=1,5 do
            local c=counts[j]
            for k,v in pairs(c) do TEST.Metric("c"..j.."_"..k,v) end
            TEST.Check("1000 alive "..j,c.alive==1000)
            TEST.Check("1000 awake "..j,c.awake==1000)
            TEST.Check("1000 active "..j,c.active==1000)
            if j>1 then
                TEST.Check("still moving "..j,c.changed>0)
                metrics("part"..(j-1),stats[j-1],stats[j])
            end
        end
        TEST.Check("JIT remains enabled",status())
        metrics("total",stats[1],stats[5])
        TEST.Check("duration",stats[5].tick-stats[1].tick==1200)
        TEST.Done()
    end
    TEST.After(10,take)
end
local index=1
local function batch()
    for k=index,math.min(index+39,1000) do
        local px=x+((k-1)%40-19.5)
        local pz=z+(math.floor((k-1)/40)-12)
        local m=TEST.Spawn("spider",px,pz)
        if not m or not m.Physics or not m.brainfn then TEST.Invalid("spider incomplete") return end
        m.entity:SetCanSleep(false)
        m.components.health:SetInvincible(true)
        mobs[#mobs+1]=m
    end
    index=index+40
    if index<=1000 then TEST.After(2*FRAMES,batch)
    else
        TEST.Metric("spawned",#mobs)
        TEST.After(6,record)
    end
end
TheWorld:PushEvent("ms_setphase","night")
TEST.After(1,function()
    math.randomseed(765779)
    batch()
end)
