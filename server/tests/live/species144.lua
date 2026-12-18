-- Privately loaded, non-scoring. The original functions make all decisions.
local specOn,specFrame,specKind,specTable,specTimes,specRows,specN
local function speciesInit()
    if specTimes then specN,specRows=0,{};return end
    local function get(f,k)
        for j=1,32 do
            local key,v=debug.getupvalue(f,j)
            if key==k then return v end
            if not key then break end
        end
    end
    local q=assert(get(FrameLabSnapshot,"q"))
    assert(q(102)==1 and q(103)==1 and q(58)==0)
    local m,bt,fe=assert(BrainWrangler.Update),assert(BT.Update),assert(FindEntity)
    specTimes=q
    specN,specRows=0,{}
    local function group(kind)
        local row=specTable[kind]
        if not row then
            row={0,0,0,0}
            specTable[kind]=row
        end
        return row
    end
    local function finish(row,t,...)
        row[4]=row[4]+(q(1)-t)
        row[3]=row[3]+1
        return ...
    end
    rawset(_G,"FindEntity",function(...)
        if not specFrame then return fe(...) end
        return finish(specKind or group("other_brain"),q(1),fe(...))
    end)
    BT.Update=function(self,...)
        if not specFrame then return bt(self,...) end
        local obj=rawget(self,"inst")
        local kind=type(obj)=="table" and rawget(obj,"prefab") or "unknown"
        local cur=group(kind or "unknown")
        local prev=specKind
        if prev then specFrame[9]=specFrame[9]+1 end
        specKind=cur
        local t=q(1)
        bt(self,...)
        cur[2]=cur[2]+(q(1)-t)
        cur[1]=cur[1]+1
        specKind=prev
    end
    BrainWrangler.Update=function(self,tick,...)
        if not specOn then return m(self,tick,...) end
        local c,trees,nodes=q(37),q(69),q(70)
        local data={}
        local row={tick,q(23),q(5),0,0,0,0,data,0}
        specTable,specFrame=data,row
        local t=q(1)
        m(self,tick,...)
        row[4]=q(1)-t
        specFrame,specTable=nil,nil
        row[5],row[6],row[7]=q(37)-c,q(69)-trees,q(70)-nodes
        specN=specN+1
        specRows[specN]=row
    end
end
local function speciesRead(a,b)
    assert(not specOn and a>=1 and b>=a and b-a<40)
    local data={}
    for i=a,math.min(b,#specRows) do data[#data+1]=specRows[i] end
    return data
end
