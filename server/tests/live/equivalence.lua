-- Exercise real native bindings in an isolated world. No custom assets or permanent data.
local G=GLOBAL
local snap=G.rawget(G,"FrameLabSnapshot")
if not TEST.Check("FrameLab active",G.type(snap)=="function") then TEST.Done() return end
local a=snap()
local checks,failures,hash=0,0,0
local first
local reasons={}
local function observe(key,actual,expected)
    checks=checks+1
    if G.type(expected)=="number" and G.type(actual)=="number" then
        if G.math.abs(expected-actual)<.0001 then actual=expected end
    end
    if expected~=actual then
        failures=failures+1
        if not reasons[key] then
            local message=key.." got "..G.tostring(actual).." expected "..G.tostring(expected)
            reasons[key]=true
            first=first and first.." / "..message or message
        end
    end
    local str=key.."/"..G.tostring(actual)
    for k=1,#str do hash=(hash*131+G.string.byte(str,k))%2147483647 end
end
local function triple(key,x,y,z,ax,ay,az)
    observe(key..".x",ax,x)
    observe(key..".y",ay,y)
    observe(key..".z",az,z)
end
local function ent(network)
    local e=G.CreateEntity()
    e.entity:AddTransform()
    if network then e.entity:AddNetwork() end
    e.entity:SetCanSleep(false)
    e.persists=false
    return e
end
local e,f=ent(true),ent(true)
local reference=TEST.Spawn("flint",0,0)
local vars={
    {"net_bool",false,true},{"net_byte",52,254},{"net_tinybyte",3,7},{"net_smallbyte",33,63},
    {"net_shortint",-137,1996},{"net_ushortint",12,65530},{"net_int",-771499,123456789},
    {"net_uint",253,305419896},{"net_float",-.625,1.875},{"net_string","fl_1","fl_2"}
}
for _,row in G.ipairs(vars) do
    row[4]=G[row[1]](e.GUID,"fl."..row[1],"fl_dirty_"..row[1])
end
local related=G.net_entity(e.GUID,"fl.related","fl_related")
local hashed=G.net_hash(e.GUID,"fl.hash","fl_hash")
e.entity:SetPristine()
f.entity:SetPristine()
for round=1,6 do
    for _,row in G.ipairs(vars) do
        local v=row[4]
        v:set_local(row[2])
        observe(row[1]..".local",v:value(),row[2])
        v:set(row[3])
        v:set(row[3])
        observe(row[1]..".value",v:value(),row[3])
    end
    related:set_local(reference)
    observe("net_entity local",related:value()==reference,true)
    related:set(nil)
    observe("net_entity clear",related:value()==nil,true)
    related:set(reference)
    observe("net_entity remote",related:value()==reference,true)
    hashed:set_local("fl_hash_round")
    local v=hashed:value()
    hashed:set("fl_hash_round")
    observe("net_hash",hashed:value()==v,true)
end
e.Transform:SetPosition(2,0,-4)
f.entity:SetParent(e.entity)
f.Transform:SetPosition(.5,0,2)
triple("child",.5,0,2,f.Transform:GetLocalPosition())
observe("parent",f.entity:GetParent()==e,true)
f.entity:SetParent(nil)
observe("parent clear",f.entity:GetParent()==nil,true)
for i=1,128 do
    local x,z=(i%11)*1.5,(i%29)*.25
    e.Transform:SetPosition(x,0,z)
    triple("xyz",x,0,z,e.Transform:GetWorldPosition())
    e.Transform:SetScale(1,.75,1.25)
    triple("scale",1,.75,1.25,e.Transform:GetScale())
    e.Transform:SetRotation(i)
    observe("rot",e.Transform:GetRotation(),i)
    e:AddTag("fl_tag_a")
    e:AddTag("fl_tag_b")
    observe("has tag",e:HasTag("fl_tag_a"),true)
    observe("any tag",e:HasAnyTag("fl_no","fl_tag_b"),true)
    observe("all tags",e:HasAllTags("fl_tag_a","fl_tag_b"),true)
    e:RemoveTag("fl_tag_b")
    observe("remove tag",e:HasTag("fl_tag_b"),false)
    observe("GUID",G.Ents[e.entity:GetGUID()]==e,true)
end
local light=e.entity:AddLight()
light:SetRadius(3.5)
light:SetFalloff(.5)
light:SetIntensity(.75)
-- The native light stores 8-bit colour channels.
light:SetColour(.2,.4,.8)
light:Enable(true)
observe("enabled",light:IsEnabled(),true)
observe("radius",light:GetRadius(),3.5)
observe("falloff",light:GetFalloff(),.5)
observe("intensity",light:GetIntensity(),.75)
triple("light",.2,.4,.8,light:GetColour())
light:Enable(false)
local C=G.COLLISION
local bodies={}
for i=1,96 do
    local m=ent(false)
    local p=G.MakeInventoryPhysics(m,1,.375)
    p:SetDamping(0)
    p:SetFriction(0)
    p:SetRestitution(0)
    p:SetCollisionMask(C.WORLD)
    observe("mask",p:GetCollisionMask(),C.WORLD)
    p:CollidesWith(C.ITEMS)
    observe("collide mask",p:GetCollisionMask(),C.WORLD+C.ITEMS)
    p:ClearCollidesWith(C.ITEMS)
    observe("clear mask",p:GetCollisionMask(),C.WORLD)
    p:SetCollisionGroup(C.ITEMS)
    observe("group",p:GetCollisionGroup(),C.ITEMS)
    p:SetMass(2)
    observe("mass",p:GetMass(),2)
    p:SetSphere(.375)
    observe("sphere",p:GetRadius(),.375)
    p:SetCapsule(.375,1)
    observe("capsule",p:GetRadius(),.375)
    p:SetSphere(.375)
    p:SetActive(false)
    p:SetActive(true)
    observe("active",p:IsActive(),true)
    local x,z=(i%12)*1.25-6,G.math.floor(i/12)*1.25-7
    p:Teleport(x,.5,z)
    p:SetMotorVel(2,0,0)
    triple("motor",2,0,0,p:GetMotorVel())
    bodies[i]={m,x,z}
end
TEST.Metric("flags",a[14])
TEST.Metric("abi",a[36])
TEST.Metric("mode",a[58])
TEST.Metric("sync_checks",checks)
TEST.Metric("sync_failures",failures)
TEST.Metric("digest",hash)
TEST.Check("transforms, masks, network and parents",failures==0,first or "ok")
local before=snap()
TEST.After(2,function()
    local after=snap()
    local min,max,total,bad=1e6,-1e6,0,0
    for i,row in G.ipairs(bodies) do
        local m=row[1]
        local x,y,z=m.Transform:GetWorldPosition()
        local dx=x-row[2]
        total=total+dx
        min=G.math.min(min,dx)
        max=G.math.max(max,dx)
        if G.math.abs(z-row[3])>.05 or dx<=0 or not m:IsValid() or G.Ents[m.GUID]~=m then bad=bad+1 end
        m.Physics:Stop()
        m:Remove()
    end
    TEST.Metric("min_dx",min) TEST.Metric("max_dx",max) TEST.Metric("mean_dx",total/#bodies)
    TEST.Metric("invalid_motion",bad)
    TEST.Metric("steps",after[5]-before[5])
    TEST.Metric("skipped",after[7]-before[7])
    TEST.Metric("ticks",after.tick-before.tick)
    TEST.Metric("direct",after[40]-a[40])
    TEST.Metric("used_methods",after[59])
    TEST.Metric("zip",after[41])
    TEST.Check("all bodies move",bad==0,bad)
    if a[58]==0 then TEST.Check("two seconds of motion",min>3.85 and max<4.15,min) end
    TEST.Check("position agreement",max-min<.03,max-min)
    related:set(nil)
    reference:Remove()
    f:Remove()
    e:Remove()
    TEST.After(.25,function()
        local left=0
        for _,row in G.ipairs(bodies) do if row[1]:IsValid() or G.Ents[row[1].GUID] then left=left+1 end end
        TEST.Equal("all retired",left,0)
        TEST.Equal("GUID mismatches",snap()[47],0)
        TEST.Done()
    end)
end)
