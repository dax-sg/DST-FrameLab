-- Same ordered sequence of calls, independent of the number of server ticks.
local sim=G.TheSim
local snap=G.rawget(G,"FrameLabSnapshot")
if not snap then TEST.Invalid("native timer missing") return end
local wanted={"fl_130_a"}
local blocked={"fl_130_b"}
local any={"fl_130_c","fl_130_d"}
local none={"fl_130_empty"}
local noany={"fl_130_na","fl_130_nb"}
local registered=sim:RegisterFindTags(none)
local list={}
for i=1,1200 do
    local e=G.CreateEntity()
    e.entity:AddTransform()
    e.entity:SetCanSleep(false)
    e.Transform:SetPosition((i%40)*.7125-14,0,math.floor(i/40)*.7125-10)
    e:AddTag("fl_130_test")
    for j=1,7+i%13 do e:AddTag("fl_130_tag_"..j) end
    if i%3~=1 then e:AddTag(wanted[1]) end
    if i%7==0 then e:AddTag(blocked[1]) end
    if i%4==1 then e:AddTag(any[1]) end
    if i%9==2 then e:AddTag(any[2]) end
    list[i]=e
end
local function direct(n)
    local v=0
    for k=1,n do
        for i=1,1200 do
            local e=list[i]
            local ent=e.entity
            local x,y,z=e.Transform:GetWorldPosition()
            local t=sim:GetTick()
            local v1=ent:IsVisible()
            local v2=ent:IsAwake()
            local v3=ent:HasTag("fl_130_a")
            local v4=ent:HasTag("fl_130_nb")
            local v5=ent:IsValid()
            if t>0 and v1 and v2 and v5 and v3 and not v4 and x+z+y<500 then v=v+1 end
        end
    end
    return v
end
local function empty(n)
    local v=0
    for i=1,n do
        local r=sim:FindEntities_Registered(i%14-7,0,i%15-7,8,registered)
        v=v+#r
    end
    return v
end
local function multi(n)
    local v=0
    for i=1,n do
        local r=sim:FindEntities(i%14-7,0,i%15-7,12,nil,nil,noany)
        v=v+#r
    end
    return v
end
local function positive(n)
    local v=0
    for i=1,n do
        local r=sim:FindEntities(i%14-7,0,i%15-7,8,wanted,blocked,any)
        v=v+#r
    end
    return v
end
local function single(n)
    local v=0
    for i=1,n do
        local q=sim:FindEntities(i%14-7,0,i%15-7,8,wanted)
        v=v+#q
    end
    return v
end
local tests={{"leaf",direct,80},{"reg",empty,8000},{"missing",multi,4000},{"mixed",positive,2500},{"single",single,1200}}
local scores={}
for i=1,#tests do scores[i]={} end
local function batch(k)
    for j=1,#tests do
        local i=(k+j)%#tests+1
        local name,fn,n=G.unpack(tests[i])
        local t=snap()[1]
        local v=fn(n)
        local ms=snap()[1]-t
        if k>0 then scores[i][k]=ms end
        if k==1 then
            TEST.Metric(name.."_digest",v)
            if i==2 or i==3 then TEST.Equal(name.." empty",v,0)
            elseif i==1 then TEST.Equal(name.." predicates",v,n*800)
            else TEST.Check(name.." positive",v>0) end
        end
    end
    if k<7 then TEST.After(.08,function() batch(k+1)end) return end
    for i=1,#tests do
        local a=scores[i]
        G.table.sort(a)
        TEST.Metric(tests[i][1].."_ms",a[4])
        G.print("[QA_SAMPLES]",tests[i][1],G.table.concat(a,","))
    end
    for _,e in ipairs(list) do e:Remove() end
    TEST.Done()
end
TEST.After(.2,function() batch(0) end)