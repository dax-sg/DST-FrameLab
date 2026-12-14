local stats=G.rawget(G,'c_framelab')
local sample=G.rawget(G,'c_framelab_sample')
if stats then stats() end
if sample then sample(4) sample(5) end
local TEST={}
function TEST.After(dt,fn) inst:DoStaticTaskInTime(dt,fn) end
function TEST.Metric(name,x) print('[CL13] metric',name,x) end
function TEST.Check(name,ok,detail) print('[CL13] check',name,ok and 'OK' or 'FAILED',detail or '') end
function TEST.Done() print('[CL13] queries_done') end
inst:DoStaticTaskInTime(3,function()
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
end)
local frames=0
local total=0
local wall={OnWallUpdate=function(_,dt)
    frames=frames+1
    total=total+dt
end}
inst:StartWallUpdatingComponent(wall)
local start=G.GetTimeReal()
inst:DoStaticTaskInTime(10,function()
    inst:StopWallUpdatingComponent(wall)
    local elapsed=(G.GetTimeReal()-start)/1000
    local w,h=G.TheSim:GetScreenSize()
    log(G.string.format("BGSAMPLE count=%d duration=%.4f wallDt=%.4f rate=%.2f size=%dx%d",frames,elapsed,total,frames/elapsed,w,h))
    if stats then stats() end
    report("STABLE")
    status("GAME_DONE")
    G.TheSim:Quit()
end)

-- Repeated, identically shaped requests must resolve the live membership.
inst:DoStaticTaskInTime(6,function()
    local sim=G.TheSim
    local snap=G.rawget(G,"FrameLabSnapshot")
    local before=snap and snap()
    local tag="fl_mirror_live_130"
    local must,cant,one={tag},{"fl_mirror_excluded"},{"fl_mirror_any","fl_mirror_alt"}
    local a=sim:RegisterFindTags(must)
    local b=sim:RegisterFindTags(must,cant,one)
    local list={}
    for i=1,80 do
        local e=G.CreateEntity()
        e.entity:AddTransform()
        e.entity:SetCanSleep(false)
        e.Transform:SetPosition(-8+(i%2==0 and 1 or -1),0,-8)
        e:AddTag(tag)
        e:AddTag("fl_mirror_any")
        list[i]=e
    end
    local calls,fail=0,0
    local function check(q,r,want)
        calls=calls+1
        if #q~=#r or #r~=want then fail=fail+1 return end
        for j=1,want do
            if not q[j] or q[j]~=r[j] then fail=fail+1 return end
        end
    end
    local function compare(w1,w2)
        check(sim:FindEntities(-8,0,-8,8,must),sim:FindEntities_Registered(-8,0,-8,8,a),w1)
        check(sim:FindEntities(-8,0,-8,8,must,cant,one),sim:FindEntities_Registered(-8,0,-8,8,b),w2)
    end
    for k=1,18 do
        local e=list[k]
        compare(80,80)
        e:RemoveTag(tag)
        compare(79,79)
        e:AddTag(tag)
        e:AddTag("fl_mirror_excluded")
        compare(80,79)
        e:RemoveTag("fl_mirror_excluded")
        e.Transform:SetPosition(-24,0,-8)
        compare(79,79)
        e.Transform:SetPosition(-7,0,-8)
    end
    for i,e in ipairs(list) do e:RemoveTag(tag) end
    compare(0,0)
    list[61]:AddTag(tag)
    compare(1,1)
    for _,e in ipairs(list) do e:Remove() end
    local after=snap and snap()
    TEST.Metric("repeat_calls",calls)
    TEST.Metric("repeat_fail",fail)
    if after and after[72] then TEST.Metric("native_order",after[72]-before[72]) end
    TEST.Check("tied order and current membership",fail==0)
end)
