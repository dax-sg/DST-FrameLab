-- Test-only server mod for a disposable loopback cluster. No player data.
-- Load the same test on vanilla and the candidate, then compare the records.
local G=GLOBAL
local function log(s) G.print("[FL7] "..s) end
local function check(x,what) if not x then G.error(what,2) end end
local function safe(fn)
    local ok,why=G.pcall(fn)
    if not ok then log("FAIL "..G.tostring(why)) end
end
local function run()
    local world=G.TheWorld
    local shard=world:HasTag("cave") and "Caves" or "Master"
    local S=world.state
    local season=S.season
    check(season and S["is"..season] and S.elapseddaysinseason~=nil and S.remainingdaysinseason~=nil,"season fields")
    log("SEASON "..shard.." "..season.." "..G.tostring(S.elapseddaysinseason).." "..G.tostring(S.remainingdaysinseason))
    local chest=G.require("components/container")
    local slots={}
    for k=1,12 do slots[k]={key=k} end
    for _,k in G.ipairs({2,3,7,9,10}) do slots[k]=nil end
    local expected={}
    for _,item in G.pairs(slots) do expected[#expected+1]=item.key end
    local order={}
    local chosen=chest.FindItems({slots=slots},function(v)
        order[#order+1]=v.key
        return v.key%2==0
    end)
    check(#expected==7 and #chosen==4 and G.table.concat(expected,",")==G.table.concat(order,","),"sparse slot traversal")
    local pos=0
    for _,key in G.ipairs(order) do
        if key%2==0 then pos=pos+1 check(chosen[pos].key==key,"slot filter order") end
    end
    log("SLOTS "..G.table.concat(order,","))
    local x,z
    for n=0,40 do
        for i=-n,n do
            for j=-n,n do
                local a,b=i*4,j*4
                if world.Map:IsPassableAtPoint(a,0,b) and world.Map:IsPassableAtPoint(a+1,0,b) and
                   world.Map:IsPassableAtPoint(a-1,0,b) then x,z=a,b break end
            end
            if x then break end
        end
        if x then break end
    end
    check(x,"no passable tile")
    local function body()
        local e=G.CreateEntity()
        e.entity:AddTransform()
        e.entity:SetCanSleep(false)
        e.persists=false
        e.Transform:SetPosition(x,0,z)
        return e
    end
    local parent,child=body(),body()
    child.entity:SetParent(parent.entity)
    child.Transform:SetRotation(45)
    check(child.entity:GetParent()==parent,"parent")
    child.entity:SetParent(nil)
    parent:Remove()
    check(not parent:IsValid() and child:IsValid() and not child.entity:GetParent(),"parent removal")
    child.Transform:SetRotation(90)
    check(G.math.abs(child.Transform:GetRotation()-90)<0.01,"rotation after detach")
    child:Remove()
    check(not child:IsValid(),"remove child")
    log("PARENT detached rotated removed")
    local a,b=body(),body()
    local A,B=G.MakeInventoryPhysics(a,1,.375),G.MakeObstaclePhysics(b,.5,2)
    for _,p in G.ipairs({A,B}) do
        p:SetCollisionGroup(G.COLLISION.SANITY)
        p:SetCollisionMask(G.COLLISION.SANITY,G.COLLISION.GROUND)
        p:SetFriction(0)
        p:SetRestitution(0)
    end
    B:Teleport(x,0,z)
    A:Teleport(x-1,.39,z)
    local hits,unique,last,maxlife=0,0,nil,0
    A:SetCollisionCallback(function(first,other,ax,ay,az,bx,by,bz,nx,ny,nz,life)
        if first==a and other==b then
            local t=G.TheSim:GetTick()
            hits=hits+1
            if last~=t then unique=unique+1 last=t end
            maxlife=G.math.max(maxlife,life or 0)
        end
    end)
    A:SetMotorVel(2,0,0)
    world:DoTaskInTime(1.2,function()
        safe(function()
            A:SetCollisionCallback(nil)
            a:Remove() b:Remove()
            log("CONTACT "..shard.." callbacks="..hits.." ticks="..unique.." life="..maxlife)
            check(hits>=2 and unique>=2,"no sustained contact")
            local snap=G.rawget(G,"FrameLabSnapshot")
            if snap then
                local t=snap()
                check(t[7]==0 and t[58]==0 and t[47]==0,"substep or GUID drift")
                log("NATIVE "..shard.." profile="..G.tostring(t.compatibility.game_build).." skipped="..t[7].." mode="..t[58])
            end
            log("DONE "..shard)
        end)
    end)
end
AddSimPostInit(function()
    if G.TheWorld.ismastersim then G.TheWorld:DoTaskInTime(.65,function() safe(run) end) end
end)
