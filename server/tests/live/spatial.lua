-- Independent expected membership, live engine references, both query APIs.
local G=GLOBAL
local sim=G.TheSim
local snaps=G.rawget(G,"FrameLabSnapshot")
local entities={}
local keep={"fl_query_765779"}
local without={"fl_no"}
local any={"fl_a","fl_b"}
local filt=sim:RegisterFindTags(keep, without, any)
local all=sim:RegisterFindTags(keep)
local checks,calls,compared,disagree,order,removed=0,0,0,0,0,0
local digest=0
local first
local function mismatch(txt)
    disagree=disagree+1
    if not first then first=txt end
end
local function build(i)
    local inst=G.CreateEntity()
    inst.entity:AddTransform()
    inst.entity:SetCanSleep(false)
    local x,z=((i*29)%71)-35+(i%3)*.125,((i*17)%73)-36
    inst.Transform:SetPosition(x,0,z)
    inst:AddTag(keep[1])
    if i%2==0 then inst:AddTag("fl_a") end
    if i%3==0 then inst:AddTag("fl_b") end
    if i%5==0 then inst:AddTag("fl_no") end
    entities[i]={e=inst,x=x,z=z,a=i%2==0,b=i%3==0,no=i%5==0}
    if G.Ents[inst.GUID]~=inst or not inst.entity:IsValid() or inst.entity:GetGUID()~=inst.GUID then
        mismatch("bad GUID on creation "..i)
    end
end
local function check(qx,qz,rad,filter,registered)
    local q
    if registered then q=sim:FindEntities_Registered(qx,0,qz,rad,filter and filt or all)
    elseif filter then q=sim:FindEntities(qx,0,qz,rad,keep,without,any)
    else q=sim:FindEntities(qx,0,qz,rad,keep) end
    calls=calls+1
    local found,dist={},-1
    for _,inst in ipairs(q) do
        local guid=inst.GUID
        if found[guid] or G.Ents[guid]~=inst or not inst:IsValid() then mismatch("stale or repeated "..guid) end
        found[guid]=true
        local x,y,z=inst.Transform:GetWorldPosition()
        local d=(x-qx)^2+(z-qz)^2
        if d<dist-.0001 then order=order+1 end
        dist=d
    end
    local n=0
    for i,r in ipairs(entities) do
        local ok=not r.dead and (not filter or (not r.no and (r.a or r.b)))
            and ((r.x-qx)^2+(r.z-qz)^2<rad*rad)
        if ok then n=n+1 end
        if ok~=(found[r.e.GUID]==true) then mismatch("membership call="..calls.." i="..i.." want="..tostring(ok).." registered="..tostring(registered)) end
        compared=compared+1
    end
    if n~=#q then mismatch("size call="..calls.." got="..#q.." want="..n) end
    digest=(digest*65599+#q)%2147483629
end
local function phase(k)
    for i=0,9 do
        local x,z=((i*157)%37)-18,((i*19)%47)-23
        local rad=i==0 and 130.15 or (7.134+i*3.75)
        for _,filter in ipairs({false,true}) do
            check(x,z,rad,filter,false)
            check(x,z,rad,filter,true)
        end
    end
    checks=checks+1
end
for i=1,333 do build(i) end
TEST.After(0.3,function()
    phase(1)
    phase(2)
    for i,r in ipairs(entities) do
        if i%4==0 then
            r.x=r.x+50.25 r.z=r.z-14.375
            r.e.Transform:SetPosition(r.x,0,r.z)
        elseif i%4==1 then
            r.no=not r.no
            if r.no then r.e:AddTag("fl_no") else r.e:RemoveTag("fl_no") end
        elseif i%4==2 then
            r.a=false r.e:RemoveTag("fl_a")
        else
            r.b=true r.e:AddTag("fl_b")
        end
    end
    phase(3)
    for i,r in ipairs(entities) do
        if i%6==0 then r.e:Remove() r.dead=true removed=removed+1 end
    end
    for i=334,447 do build(i) end
    TEST.After(.3,function()
        phase(4)
        local junk={}
        for i=1,20000 do junk[i]={a=i,b="FL"..i} end
        junk=nil
        if G.collectgarbage then G.collectgarbage("collect") end
        phase(5)
        for _,r in ipairs(entities) do if not r.dead then r.e:Remove() end end
        TEST.After(.25,function()
            TEST.Equal("removed entities not cached",#sim:FindEntities(0,0,0,512,keep),0)
            TEST.Equal("phases",checks,5)
            TEST.Check("membership, tag mutation, GUID and liveness",disagree==0,first or "ok")
            TEST.Check("ascending distance",order==0,order)
            TEST.Metric("calls",calls) TEST.Metric("compared",compared) TEST.Metric("removed",removed)
            TEST.Metric("mismatch",disagree) TEST.Metric("order",order) TEST.Metric("digest",digest)
            if snaps then
                local st=snaps()
                TEST.Metric("jit",st.jit) TEST.Metric("abi",st[36]) TEST.Metric("fast_find",st[37]) TEST.Metric("reg_fast",st[49])
                TEST.Metric("created",st[46]) TEST.Metric("guid_miss",st[47])
                TEST.Check("ABI matches",st[36]==st[48] and st[36]>0)
                TEST.Equal("GUID preallocation",st[47],0)
            end
            TEST.Done()
        end)
    end)
end)
