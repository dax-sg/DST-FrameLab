-- Isolated offline world only. Call stability(GLOBAL,true) on a spawned
-- client and stability(_G,false) on the dedicated server after joining.
local function stability(G,client)
    local check=G.assert
    local snap=check(G.rawget(G,"FrameLabSnapshot"),"snapshot")
    local s=snap()
    check(s[0]==1 and s[36]==1 and s[48]==1 and s[58]==0 and s.jit,"startup")
    check(s[16]==(client and 1 or 0),"host type")
    local q
    if G.debug and G.debug.getupvalue then
        for i=1,12 do
            local key,value=G.debug.getupvalue(snap,i)
            if key=="q" then q=value break end
        end
    end
    local ids={1159,1105,1016,1022,1028,1047,1232}
    local counts={}
    if q then for i,k in G.ipairs(ids) do counts[i]=q(k) end end
    local p=check(client and G.ThePlayer or G.AllPlayers[1],"player")
    local x,y,z=p.Transform:GetWorldPosition()
    local function fresh()
        local e=G.CreateEntity()
        e.persists=false
        e.entity:AddTransform()
        e.entity:SetCanSleep(false)
        return e
    end
    local e,b=fresh(),fresh()
    e.entity:AddAnimState()
    e.entity:AddFollower()
    e.AnimState:SetBank("spider")
    e.AnimState:SetBuild("spider_build")
    e.AnimState:PlayAnimation("idle",true)
    for i=1,3 do
        e.Follower:FollowSymbol(p.GUID,"swap_body",0,0,0)
        check(e.Follower:IsFollowing(),"attach")
        e.Follower:StopFollowing()
        check(not e.Follower:IsFollowing(),"detach")
        e.AnimState:SetHaunted(true)
        e.AnimState:SetHaunted(false)
    end
    e.Transform:SetPosition(x,y,z)
    local function at(t)
        local a,b1,c=t:GetWorldPosition()
        check(G.math.abs(a-x)<0.01 and G.math.abs(c-z)<0.01,"position")
    end
    at(e.Transform)
    e.Transform:SetFourFaced()
    e.Transform:SetFourFaced()
    e.Transform:SetRotation(90)
    check(G.math.abs(e.Transform:GetRotation()-90)<.01,"rotation")
    e.entity:SetParent(b.entity)
    check(e.entity:GetParent()==b,"parent")
    e.entity:SetParent(nil)
    check(e.entity:GetParent()==nil,"detach parent")
    b.entity:AddPhysics()
    b.Physics:SetMass(1)
    b.Physics:SetSphere(.2)
    local function trips() return q and q(1047) or 0 end
    local t0=trips()
    b.Physics:Teleport(x,y,z)
    at(b.Transform)
    local t1=trips()
    x=x+.25
    b.Physics:Teleport(x,y,z)
    at(b.Transform)
    local t2=trips()
    local c=fresh()
    e.entity:SetParent(b.entity)
    c.entity:SetParent(e.entity)
    check(e.entity:GetParent()==b and c.entity:GetParent()==e,"chain")
    x=x+.25
    b.Physics:Teleport(x,y,z)
    at(b.Transform)
    local t3=trips()
    c.entity:SetParent(nil)
    e.entity:SetParent(nil)
    x=x+.25
    b.Physics:Teleport(x,y,z)
    at(b.Transform)
    local t4=trips()
    x=x+3
    b.Physics:Teleport(x,y,z)
    at(b.Transform)
    G.print(G.string.format("[FL117] teleport client=%d direct=%d,%d,%d,%d,%d",
        s[16],t1-t0,t2-t1,t3-t2,t4-t3,trips()-t4))
    c:Remove()
    e:Remove()
    b:Remove()
    check(not c:IsValid() and not e:IsValid() and not b:IsValid(),"remove")
    if q then for i,k in G.ipairs(ids) do counts[i]=q(k)-counts[i] end end
    local t=snap()
    check(t[0]==1 and t[7]==0 and t[47]==0 and t[58]==0,"final counters")
    G.print(G.string.format("[FL117] ok client=%d physics=%d dropped=%d guid=%d calls=%s",
        t[16],t[58],t[7],t[47],q and G.table.concat(counts,",") or "unavailable"))
end
