-- Offline unscored diagnostic only. Evaluate each decision once.
-- All four variants use the exact same DLL, scene and tree implementation.
local sliceRows, sliceClock, sliceActive, sliceMode, sliceCount, sliceDraws
local queryCalls, queryTime, inTick
local function import_up(f,key)
    for i=1,60 do
        local k,v=debug.getupvalue(f,i)
        if not k then break end
        if k==key then return v end
    end
    error("missing upvalue "..key)
end
local function return_count(t,...)
    queryTime=queryTime+(sliceClock(1)-t)
    return ...
end
local function install_slices()
    if sliceClock then return end
    local active=assert(BrainWrangler.Update)
    local orig=import_up(active,"update")
    local fast=assert(FindEntity)
    local saved=import_up(fast,"old")
    local q=import_up(FrameLabSnapshot,"q")
    assert(q(102)==1 and q(103)==1 and q(58)==0)
    sliceClock=q
    rawset(_G,"FindEntity",function(...)
        if not inTick then return fast(...) end
        queryCalls=queryCalls+1
        if sliceMode%2==1 then return return_count(q(1),fast(...)) end
        return return_count(q(1),saved(...))
    end)
    local function game(self,tick,...)
        local t=q(1)
        if sliceMode>=2 then active(self,tick,...) else orig(self,tick,...) end
        return q(1)-t
    end
    BrainWrangler.Update=function(self,tick,...)
        if not sliceActive then return active(self,tick,...) end
        sliceCount=sliceCount+1
        sliceMode=assert(sliceDraws[sliceCount])
        local treeN,food0,spider0,queue0,bt0,q0,items0=q(70),q(92),q(93),q(98),q(69),q(37),q(100)
        local r={tick,sliceMode,q(17),q(18),q(23),q(3),q(4),q(5),q(1)}
        inTick,queryTime,queryCalls=true,0,0
        r[10]=game(self,tick,...)
        inTick=false
        r[11],r[12]=queryTime,queryCalls
        r[13],r[14],r[15]=q(70)-treeN,q(92)-food0,q(93)-spider0
        r[16],r[17],r[18],r[19]=q(98)-queue0,q(69)-bt0,q(37)-q0,q(100)-items0
        sliceRows[sliceCount]=r
    end
end
local function sliceInit(seed)
    install_slices()
    sliceRows,sliceCount,sliceDraws={},0,{}
    local random=seed
    for k=1,224 do
        local order={0,1,2,3}
        for i=4,2,-1 do
            random=(random*48271)%2147483647
            local index=(random%i)+1
            order[i],order[index]=order[index],order[i]
        end
        for i=1,4 do sliceDraws[#sliceDraws+1]=order[i] end
    end
end
local function sliceRead(a,b)
    assert(not sliceActive and a>=1 and b>=a and b-a<100)
    local out={}
    for i=a,math.min(b,#sliceRows) do out[#out+1]=sliceRows[i] end
    return out
end
