-- Isolated server case. All six bodies are temporary entities, never game units.
-- Run under tests/replay_fixture.lua in a disposable offline ground world.
local snap=G.rawget(G,"FrameLabSnapshot")
local status=G.rawget(G,"Spider1000JitActive")
local C=G.COLLISION
local function land()
    for radius=0,12 do
        for dx=-radius,radius do
            for dz=-radius,radius do
                if math.abs(dx)==radius or math.abs(dz)==radius then
                    local x,z=16*dx,16*dz
                    local valid=true
                    for i=-10,10,2 do
                        for j=-10,10,2 do
                            if not TheWorld.Map:IsPassableAtPoint(x+i,0,z+j) then valid=false break end
                        end
                        if not valid then break end
                    end
                    if valid then return x,z end
                end
            end
        end
    end
end
local x,z=land()
if not x then TEST.Invalid("no ground") return end
local bodies,by_id,contacts={}, {}, {}
local slow=G.rawget(G,"FrameLabMotionSlow")==true
local began=nil
local records={}
local function contact(a,b,ax,ay,az,bx,by,bz,nx,ny,nz,life)
    local ia,ib=by_id[a],by_id[b]
    if ia and ib and ia~=ib then
        local k=math.min(ia,ib)*10+math.max(ia,ib)
        if not contacts[k] then contacts[k]=G.TheSim:GetTick() end
        if ia<ib and (k==12 or k==34) then
            records[#records+1]=G.string.format("%d,%d,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%d",
                G.TheSim:GetTick()-began,k,ax,ay,az,bx,by,bz,nx,ny,nz,life)
        end
    end
end
local function add(i,offset,up,lane,vx,vy,static)
    local e=G.CreateEntity()
    e.entity:AddTransform()
    e.entity:SetCanSleep(false)
    e.persists=false
    bodies[i]=e
    by_id[e]=i
    local p=static and G.MakeObstaclePhysics(e,.5,2) or G.MakeInventoryPhysics(e,1,.375)
    p:SetCollisionGroup(C.SANITY)
    p:SetCollisionMask(C.GROUND,C.SANITY)
    p:SetFriction(0)
    p:SetRestitution(.85)
    p:SetDamping(0)
    p:Teleport(x+offset,up,z+lane)
    if not static then
        p:SetCollisionCallback(contact)
        if i==6 then p:SetMotorVel(vx,0,0) else p:SetVel(vx,vy,0) end
    end
    return e
end
add(1,-2,.4,-6,3,0)
add(2,2,.4,-6,-3,0)
add(3,-3,.4,-1,4,0)
add(4,0,0,-1,0,0,true)
add(5,0,4,4,0,-1)
add(6,-4,.4,9,2,0)
local start=G.TheSim:GetTick()
began=start
local a=snap and snap()
local samples={}
local count=0
local spins=0
local delay_ms=0
local library=G.rawget(G,"os")
local clock=library and library.clock
local ids={1,2,3,5,6}
TEST.Metric("x",x)
TEST.Metric("z",z)
TEST.Metric("start",start)
TEST.Metric("jit",status and status() and 1 or 0)
TEST.Metric("players",#G.AllPlayers)
TEST.Metric("bodies",#bodies)
TEST.Metric("slow",slow and 1 or 0)
if a then
    TEST.Metric("flags",a[14])
    TEST.Metric("sites",a[15])
    TEST.Metric("mode",a[58])
    TEST.Metric("abi",a[36])
end
local function sample()
    local t=G.TheSim:GetTick()-start
    TEST.Check("order "..t,t==count,t)
    local row={}
    for _,i in ipairs(ids) do
        local e=bodies[i]
        local px,py,pz=e.Transform:GetWorldPosition()
        local vx,vy,vz=e.Physics:GetVelocity()
        row[#row+1]=G.string.format("%.9g,%.9g,%.9g,%.9g,%.9g,%.9g",px,py,pz,vx,vy,vz)
    end
    count=count+1
    samples[#samples+1]=G.table.concat(row,",")
    if t<120 then
        if slow and t>=8 and t<28 then
            G.assert(G.type(clock)=="function","test clock unavailable")
            local now=clock()
            local loops=0
            repeat
                loops=loops+1
                local q=0
                for j=1,20000 do q=q+math.sqrt(j) end
                if q<0 then G.error("invalid") end
            until clock()-now>=.041 or loops>=7500
            local ms=(clock()-now)*1000
            TEST.Check("stall reached "..t,ms>=40.99 and ms<500,ms)
            delay_ms=delay_ms+ms
            spins=spins+1
        end
        TEST.After(FRAMES,sample)
        return
    end
    local b=snap and snap()
    TEST.Metric("total_ticks",t)
    TEST.Metric("spins",spins)
    TEST.Metric("added_wait_ms",delay_ms)
    TEST.Metric("samples",count)
    TEST.Metric("hit12",contacts[12] and contacts[12]-start or -1)
    TEST.Metric("hit34",contacts[34] and contacts[34]-start or -1)
    TEST.Check("120 logic frames",t==120)
    TEST.Check("121 samples",count==121)
    TEST.Check("two spheres collided",contacts[12]~=nil)
    TEST.Check("sphere hit obstacle",contacts[34]~=nil)
    if a then
        for _,k in ipairs({2,3,4,5,6,7,18,20,29,47,72,73,74}) do
            if a[k] and b[k] then TEST.Metric("fl_"..k,b[k]-a[k]) end
        end
        TEST.Check("two substeps",b[5]-a[5]==t*2 and b[4]-a[4]==t*2)
        TEST.Check("no skip",b[7]==a[7] and a[58]==0)
        TEST.Check("no multi tick",b[20]==a[20])
        TEST.Check("marked stalls",not slow or spins==20)
    end
    TEST.Check("contacts exported",#records>=2,#records)
    for i,row in ipairs(records) do G.print("[FLCONTACT]",i,row) end
    for i,row in ipairs(samples) do G.print("[FLMOTION]",i-1,row) end
    for i,e in ipairs(bodies) do
        if i~=4 then e.Physics:SetCollisionCallback(nil) end
        e:Remove()
    end
    TEST.Done()
end
sample()

