-- Sparse mandatory tags in populated cells, calls with no intervening tick.
local sim=G.TheSim
local snapshot=G.rawget(G,"FrameLabSnapshot")
local tag="framelab_required_130q"
local key={tag}
local id=sim:RegisterFindTags(key)
local id2=sim:RegisterFindTags(key,{"fl_block_130q"},{"fl_include_130q","fl_other_130q"})
local first=snapshot and snapshot()
local entities={}
local baseline=G.rawget(G,"Ents")
local ops,bad,msg,hash=0,0,nil,11
local function ck(ok,s)
    ops=ops+1
    if not ok then bad=bad+1 msg=msg or s end
end
local function make(n)
    local e=G.CreateEntity()
    e.entity:AddTransform()
    e.entity:SetCanSleep(false)
    e.Transform:SetPosition(-4+(n%10)*.375,0,-4+math.floor(n/10)*.375)
    entities[n]=e
    return e
end
for i=1,100 do make(i) end
local function query(x,y,z,r,want,comment)
    local q=sim:FindEntities_Registered(x,y,z,r,id)
    local o=sim:FindEntities(x,y,z,r,key)
    hash=(hash*32749+#q*31+#o)%2147483629
    ck(#q==#want and #o==#want,comment.." n "..#q.." "..#o.."/"..#want)
    for j,e in ipairs(want) do
        ck(q[j]==e and o[j]==e and baseline[e.GUID]==e,comment.." ordered "..j)
    end
    return q
end
local function q(a,s)return query(-4,0,-4,7.125,a,s)end
TEST.After(.1,function()
    local a,b,c=entities[3],entities[46],entities[89]
    local t=q({},"initial")
    t[1]=a
    local fresh=q({},"independent")
    ck(t~=fresh and t[1]==a,"table alias")
    for i=1,48 do
        a:AddTag(tag)
        q({a},"added")
        b:AddTag(tag)
        q({a,b},"added second")
        a:RemoveTag(tag)
        q({b},"removed first")
        b:RemoveTag(tag)
        q({},"removed second")
        q({},"cached again")
    end
    a:AddTag(tag)
    a:AddTag("fl_include_130q")
    local function mixed()return sim:FindEntities_Registered(-4,0,-4,7.125,id2) end
    ck(mixed()[1]==a,"combined tags")
    a:AddTag("fl_block_130q")
    ck(#mixed()==0,"excluded")
    a:RemoveTag("fl_block_130q")
    ck(mixed()[1]==a,"unblocked")
    a.Transform:SetPosition(71,0,23)
    q({},"exit")
    query(71,0,23,.1,{a},"destination")
    a.Transform:SetPosition(-4,0,-4)
    q({a},"return")
    a.Transform:SetPosition(-4,24,-4)
    q({},"vertical exit")
    query(-4,24,-4,.25,{a},"vertical")
    a.Transform:SetPosition(-4,0,-4)
    q({a},"vertical return")
    c:AddTag(tag)
    q({a,c},"two")
    a:Remove()
    c:RemoveTag(tag)
    TEST.After(.25,function()
        q({},"despawned")
        local d=make(101)
        d:AddTag(tag)
        d.Transform:SetPosition(-3.5,0,-3.5)
        q({d},"allocated")
        d:RemoveTag(tag)
        q({},"vacant")
        key[1]="fl_other_130q"
        b:AddTag(tag)
        ck(sim:FindEntities_Registered(-4,0,-4,7.125,id)[1]==b,"immutable registration")
        key[1]=tag
        q({b},"restored")
        for _,e in ipairs(entities) do if e:IsValid() then e:Remove() end end
        TEST.After(.2,function()
            q({},"retired")
            TEST.Metric("index_ops",ops) TEST.Metric("index_fail",bad) TEST.Metric("index_digest",hash)
            TEST.Check("fresh ordered exact results",bad==0,msg or "ok")
            if first and first[61]==1 then
                local last=snapshot()
                TEST.Metric("empty_hit",last[63]-first[63])
                TEST.Metric("cells_hit",last[65]-first[65])
                TEST.Check("observed negative filter",last[63]>first[63] and last[65]>first[65])
            end
            TEST.Done()
        end)
    end)
end)