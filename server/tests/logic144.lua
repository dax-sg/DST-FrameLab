-- The standalone VM already holds the stock class and behaviour tree scripts.
assert(BT.Update~=stock_update,"stock BT adapter did not activate")
assert(type(FrameLabSnapshot)=="function" and FrameLabSnapshot()[75]==1)
local initialCounters=FrameLabSnapshot()
for k=81,105 do assert(initialCounters[k]>=0 and initialCounters[k]==lab_q(k)) end
c_framelab()
local step,comparisons=0,0
function GetTime()return step/30 end
function FunctionOrValue(v)return type(v)=="function" and v() or v end
local function make_brain()
    local inst={calls=0}
    function inst:ListenForEvent(ev,fn)self.event=fn end
    function inst:RemoveEventCallback(ev,fn)assert(fn==self.event);self.event=nil end
    local ev=EventNode(inst,"wake",WaitNode(.1),4)
    local function work()inst.calls=inst.calls+1 end
    local seq=SequenceNode({ConditionNode(function()return step%13<5 end),ActionNode(work),WaitNode(.08)})
    local choice=SelectorNode({ConditionNode(function()return step%4==1 end),WaitNode(.07)})
    local par=ParallelNode({ConditionNode(function()return true end),choice})
    local root=PriorityNode({ev,seq,par},.1,true)
    return BT(inst,root),inst
end
local function equal(a,b)
    comparisons=comparisons+1
    for _,k in ipairs({"name","status","lastresult","nextupdatetime","triggered","idx","lasttime","wake_time"}) do
        assert(a[k]==b[k],"node mismatch "..a.name.." "..k.." at "..step)
    end
    if a.children then for i,kid in ipairs(a.children)do equal(kid,b.children[i])end end
end
local a,x=make_brain()
local b,y=make_brain()
local start=lab_q(69)
for i=1,3000 do
    step=i
    if i%11==0 then x.event(x,step);y.event(y,step) end
    if i%19==0 then a:ForceUpdate();b:ForceUpdate() end
    assert(a:GetSleepTime()==b:GetSleepTime())
    stock_update(a);b:Update()
    assert(a:GetSleepTime()==b:GetSleepTime() and x.calls==y.calls and a.forceupdate==b.forceupdate)
    equal(a.root,b.root)
    if i%47==0 then a:Reset();b:Reset() end
    if i%131==0 then collectgarbage("collect") end
end
assert(lab_q(69)-start==3000,"stock status path not taken")
assert(x.calls>0 and x.calls==y.calls)
a:Stop();b:Stop();assert(x.event==nil and y.event==nil)
local fired=0
local child=b.root.children[3].children[2]
child.SaveStatus=function(self)
    fired=fired+1
    assert(b.root.lastresult==b.root.status)
    BehaviourNode.SaveStatus(self)
end
local begin=lab_q(69)
b:Update();assert(fired==1 and lab_q(69)==begin)
child.SaveStatus=nil
local prev=pairs
pairs=function(t)return prev(t) end
b:Update();assert(lab_q(69)==begin)
pairs=prev
b:Update();assert(lab_q(69)==begin+1)
print("Stock tree 144",tostring(jit.status()),comparisons,"node comparisons",x.calls,"actions, fallback OK")

local function guid(i)return i<=32 and i or i+100000 end
local function fill()
    local t={}
    for i=1,2053 do t[guid(i)]={id=i} end
    return t
end
local function all(i)return true end
local function filtered(i)return i%3==0 and i%11~=0 and (i%5==0 or i%7==0) end
local function match(t,n,predicate)
    assert(type(t)=="table")
    local j=0
    for i=2054-n,2053 do if predicate(i) then
        j=j+1;assert(t[j]==Ents[guid(i)],"GUID order "..i)
    end end
    assert(t[j+1]==nil)
    return j
end
local total=0
for k=1,12 do
    Ents=fill()
    if k%3==0 then Ents[guid(1707)]=nil end
    if k%4==0 then setmetatable(Ents,{__index=function()error("unexpected index")end});Ents[guid(1707)]={id=1707} end
    for _,n in ipairs({1,23,24,25,85,512,2048,2049,2053})do
        total=total+match(lab_find(n,0,0,0,8),n,all)
        total=total+match(lab_find(n,0,0,0,8,{"_combat","character","character"},{"sleepy"},{"merm","monster"}),n,filtered)
    end
    collectgarbage("collect")
end
assert(lab_find(25,0,0,0,8,{"a\0b"})==false)
assert(lab_find(25,0,0,0,8,setmetatable({},{}))==false)
assert(lab_find(25,0,0,0,8,{"a",nil,"b"})==false)
local e,keys=fill(),{0,1,4,32,33,1048576,2147483647,2147483648,4294967295}
for i=1,2048 do keys[#keys+1]=guid(i)end
for pass=1,15 do
    for j=1,#keys,19 do e[keys[j]]=(pass%2==1 and {} or nil)end
    e[-0.0]=true;e[4294967295]="large"
    assert(lab_lookup(e,keys)==#keys)
    collectgarbage("step",1)
end
print("Live Lua tables 144",total,"ordered slots and",15*#keys,"numeric lookups passed")
-- Exercise a new host order on every ambiguous request, including repeat
-- dispatch through the order-choice cache. Never reuse a previous result.
local ties,slots,before,hints=0,0,lab_q(89),lab_q(104)
for _,n in ipairs({2,23,24,257,511,2048,2049,2053}) do
    Ents=fill()
    if n%2==0 then setmetatable(Ents,{__index=function()error("unexpected index")end}) end
    for k=1,18 do
        ties=ties+1
        if k%4==0 then Ents[guid(2052)]={id=2052} end
        local result=lab_equal(n,0,0,0,8)
        assert(type(result)=="table" and #result==n)
        for j=0,n-1 do
            local id=2053-((j+ties)%n)
            assert(result[j+1]==Ents[guid(id)],"host order changed")
        end
        slots=slots+n
    end
end
assert(lab_q(89)-before==ties and lab_q(104)>hints)
print("Host order 144",ties,"callbacks",slots,"ordered slots passed")
local last=FrameLabSnapshot()
for k=81,105 do assert(last[k]>=initialCounters[k] and last[k]==lab_q(k)) end
assert(last[86]>initialCounters[86] and last[87]>initialCounters[87],"missing multi-tag counters")
local log,save={},print
print=function(msg)log[#log+1]=msg end
c_framelab()
print=save
local output=table.concat(log,"\n")
assert(output:find("tag_and="..(last[86]-initialCounters[86]).." tag_any="..(last[87]-initialCounters[87]),1,true))
assert(output:find("motion_joined=",1,true) and output:find("native_order=",1,true))
assert(output:find("v=1.10.0 mod=1",1,true))
assert(not output:find("candidate=",1,true), "release entry must not log a candidate tag")
print("Counters 81..105 and report deltas OK",last[86]-initialCounters[86],last[87]-initialCounters[87])

-- Order- and failure-sensitive cases with the same SaveStatus as the game.
do
    local save=BehaviourNode.SaveStatus
    local function call(t)
        return lab_q(900,t,save,"status","lastresult","children","SaveStatus","__index")
    end
    local function n()
        return setmetatable({status="RUNNING",lastresult="READY"},BehaviourNode)
    end
    local function make(total)
        local t={}
        for i=1,total do
            local fresh=n()
            fresh.status=i%3==0 and "FAILED" or "RUNNING"
            if i%11==0 then fresh.lastresult=fresh.status end
            if i>1 then
                local p=t[1+math.floor((i-2)/4)]
                p.children=p.children or {}
                p.children[1+#p.children]=fresh
            end
            t[i]=fresh
        end
        return t
    end
    for _,size in ipairs({1,2,3,7,15,36,49,85,127,191,192}) do
        local t=make(size)
        assert(call(t[1])==1)
        for i=1,size do assert(t[i].lastresult==t[i].status) end
        t[size].status="SUCCESS"
        assert(call(t[1])==1 and t[size].lastresult=="SUCCESS")
    end
    local a,b,c,d=n(),n(),n(),n()
    a.children={b,c,d}
    a.children[0]=n()
    a.children[2]=nil
    assert(call(a)==1 and a.children[0].lastresult=="RUNNING" and d.lastresult=="RUNNING" and c.lastresult=="READY")
    local many=make(193)
    assert(call(many[1])==0 and many[1].lastresult=="READY")
    local graph=make(21)
    graph[21].children={graph[1]}
    assert(call(graph[1])==0 and graph[1].lastresult=="READY")
    graph[21].children=nil
    graph[12].children={graph[9]}
    assert(call(graph[1])==1 and graph[9].lastresult==graph[9].status)
    -- Late failure after seeing many changed ancestors must commit nothing.
    local t=make(188)
    local called=0
    t[187].SaveStatus=function(node)
        called=called+1
        assert(t[1].lastresult==t[1].status)
        save(node)
    end
    assert(call(t[1])==0 and called==0)
    for i=1,188 do
        if i%11~=0 then assert(t[i].lastresult=="READY") end
    end
    t[1]:SaveStatus()
    assert(called==1)
    local m=make(81)
    setmetatable(m[16].children,{__index=function()error("unexpected index")end})
    assert(call(m[1])==0 and m[1].lastresult=="READY")
    print("Tree capacity, zero/hole, shared node, cycle, late callback, and atomic fallback OK")
end
