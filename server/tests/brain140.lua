-- An independent model for comparing the stock forward traversal with the
-- native status publication. Test this with the actual LuaJIT2 DLL.
local function save(n)
    n.lastresult=n.status
    if n.children then
        for _,child in pairs(n.children) do child:SaveStatus() end
    end
end
local function run(n)
    return try_status(900,n,save,"status","lastresult","children","SaveStatus","__index")
end
local classes={}
for j=1,12 do
    local mt={SaveStatus=save}
    mt.__index=mt
    classes[j]=mt
end
local function node(i)
    return setmetatable({status="running",lastresult="ready"},classes[1+(i or 0)%12])
end
local function create(count)
    local arr={}
    for i=1,count do
        local x=node(i)
        if i%3==0 then x.status="wait" end
        if i%5==0 then x.lastresult=x.status end
        if i>1 then
            local parent=arr[math.floor((i-2)/4)+1]
            local t=parent.children or {}
            t[#t+1]=x
            parent.children=t
        end
        arr[i]=x
    end
    return arr
end
local function untouched(root)
    local prev=root.lastresult
    assert(run(root)==false)
    assert(root.lastresult==prev,"modified root before falling back")
end
local visits=0
local function compare(n,mutations)
    local control,subject=create(n),create(n)
    assert(run(subject[1])==(n<=192))
    if n>192 then
        for i=1,n do assert(subject[i].lastresult==control[i].lastresult) end
        return
    end
    for rep=1,mutations do
        local k=1+rep*31%n
        local state=string.format("state-%d/%d",rep,n)
        control[k].status=state
        subject[k].status=state
        if rep%7==0 then
            local p=subject[k]
            for j=1,37 do p["extra"..j]=j end
            collectgarbage("step",1)
        end
        control[1]:SaveStatus()
        assert(run(subject[1])==true)
        if rep%23==0 then collectgarbage("collect") end
        for i=1,n do
            local a,b=subject[i],control[i]
            assert(a.status==b.status and a.lastresult==b.lastresult)
            visits=visits+1
        end
    end
end
for _,n in ipairs({1,2,7,28,63,80,191,192,193,204}) do compare(n,100) end
local function retry(mutate)
    local t=create(41)
    mutate(t[41],t[1])
    untouched(t[1])
    for i=1,40 do
        assert(t[i].lastresult==(i%5==0 and t[i].status or "ready"),"partial write")
    end
end
retry(function(x)x.lastresult=nil end)
retry(function(x)x.status=false end)
retry(function(x)x.status=nil end)
retry(function(x)x.lastresult={} end)
retry(function(x)x.children=3 end)
retry(function(x)x.children={node(),true} end)
retry(function(x)x.children={custom=node()} end)
retry(function(x)x.children=setmetatable({node()},{}) end)
retry(function(x)setmetatable(x,nil)end)
retry(function(x)setmetatable(x,{__index=function() error("index ran") end})end)
retry(function(x)setmetatable(x,{__index=classes[1]})end)
retry(function(x)
    local mt={SaveStatus=save,children={node()}}
    mt.__index=mt
    setmetatable(x,mt)
end)
retry(function(x)
    local mt={SaveStatus=save}
    mt.__index=mt
    setmetatable(mt,{__index=function()error("fallback side effect")end})
    setmetatable(x,mt)
end)
retry(function(x)x.SaveStatus=save end)
retry(function(x)x.SaveStatus=function()error("override ran")end end)
retry(function(x,r)x.children={r} end)
do
    local t=create(41)
    local count=0
    t[41].SaveStatus=function(self)
        count=count+1
        assert(t[1].lastresult==t[1].status)
        self.lastresult="override"
    end
    if not run(t[1]) then t[1]:SaveStatus() end
    assert(count==1 and t[41].lastresult=="override")
    t[41].SaveStatus=nil
    assert(run(t[1]))
    local original=classes[7].SaveStatus
    classes[7].SaveStatus=function() error("custom class") end
    untouched(t[1])
    classes[7].SaveStatus=original
    assert(run(t[1]))
    t[1].children={t[4],t[4],t[2]}
    t[1].children[2]=nil
    t[4].status="changed"
    assert(run(t[1]) and t[4].lastresult=="changed")
    assert(not try_status(t[1]))
    assert(not run("invalid"))
    assert(not coroutine.wrap(run)(t[1]))
end
print("Status differential",visits,"comparisons passed")

