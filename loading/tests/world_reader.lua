-- Run from loading/ with LuaJIT, including -joff. Real game callback replay
-- is covered separately by tests/verify_saves.py.
local checks=0
local function check(x,why) checks=checks+1;assert(x,why) end
local source=[[
local function OnLoadSaveDataFile(file,cb,ok,str)
    assert(ok)
    local result,data=RunInSandbox(str)
    assert(result,"Corrupt Save file")
    cb(data)
end
function Index:GetSaveDataFile(file,cb)
    return TheSim:GetPersistentString(file,function(ok,s) OnLoadSaveDataFile(file,cb,ok,s) end)
end
function Index:GetSaveData(cb)
    return TheSim:GetPersistentStringInClusterSlot(1,"Master","slot",function(ok,s) OnLoadSaveDataFile("slot",cb,ok,s) end)
end
]]
local limit='test:1: main function has more than 65536 constants'
local good='return {meta={saveversion=5.27},map={width=1,height=1,tiles="a",prefab="cave",topology={ids={},colours={},edges={},nodes={},level_type="SURVIVAL",overrides={}}},ents={}}'
local function instance(mode,client,changed,clocklib)
    local pending,calls,received,log=nil,0,nil,{}
    local api={TheSim={},SaveIndex={},ShardIndex={},print=function(s)log[#log+1]=s end}
    setmetatable(api,{__index=_G})
    api.GLOBAL=api
    api.os=clocklib or os
    api.debug=debug;api.getfenv=getfenv;api.setfenv=setfenv
    api.DSTFastJump={Status=function() return "reading" end,FrameLabOwner="framelab.windows.v6"}
    function api.TheSim:GetPersistentString(_,cb) pending=cb;return true,nil,9 end
    function api.TheSim:GetPersistentStringInClusterSlot(_,_,_,cb) pending=cb;return true,nil,7 end
    local normal={map={prefab="forest"}}
    function api.RunInSandbox(s) if s=="normal" then return true,normal end;return nil,limit end
    local first=api.RunInSandbox
    for _,index in ipairs({"ShardIndex","SaveIndex"}) do
        api.Index=api[index]
        local filename=changed and "foreign" or index:lower()
        setfenv(assert(loadstring(source,"@scripts/"..filename..".lua")),api)()
    end
    local method=api.ShardIndex.GetSaveDataFile
    local init=setfenv(assert(loadfile("scripts/framelab_world.lua")),api)()
    check(init(mode,client));check(not init(mode,client))
    check(api.RunInSandbox==first and api.ShardIndex.GetSaveDataFile==method)
    local function receive(data) calls=calls+1;received=data end
    local function read(s,success,index,slot)
        local prev=calls
        local a,b,c
        if slot then a,b,c=api[index or "ShardIndex"]:GetSaveData(receive)
        else a,b,c=api[index or "ShardIndex"]:GetSaveDataFile("file",receive) end
        check(a==true and b==nil and c==(slot and 7 or 9) and calls==prev)
        local ok,err=pcall(pending,true,s)
        check(ok==success and (success or tostring(err):find("Corrupt Save file",1,true)),tostring(err))
        check(calls==prev+(success and 1 or 0))
        if success then return received end
    end
    return api,read,normal,log
end
local off,original=instance(0,false)
original(good,false)
check(off.FrameLabSaveStatus().state=="off" and off.FrameLabSaveStatus().reads==0)
local packet='return {meta={saveversion=5.27},ents={},map={width=1,height=1,prefab="cave",topology={ids={},colours={},edges={},nodes={},level_type="SURVIVAL",overrides={}},tiles="",tiledata="VlJTTgABAAAAAAA=",nodeidtilemap="VlJTTgABAAAAAAA="}}'
local srv,serverRead=instance(1,false)
serverRead(packet,false)
check(srv.FrameLabSaveStatus().last.reason=="structure")
local cli,network=instance(1,true)
network(packet,true)
check(cli.FrameLabSaveStatus().last.network_layers)
network(packet:gsub('height=1','height=5'),false)
network(packet:gsub('VlJTTgAB','invalid!'),false)
network(packet:gsub('AAA=','AA=='),false)
network(packet:gsub('topology=%b{}%,',''),false)
check(cli.FrameLabSaveStatus().recovered==1 and cli.FrameLabSaveStatus().failed==4)
local changed,foreign=instance(1,false,true)
foreign(good,false)
check(changed.FrameLabSaveStatus().state=="unavailable")
local api,read,normal,log=instance(1,true)
check(api.FrameLabSaveStatus().state=="ready")
check(read("normal",true)==normal and #log==0)
check(read(good,true,"SaveIndex",true).map.prefab=="cave")
local info=api.FrameLabSaveStatus()
check(info.reads==2 and info.jump_reads==2 and info.recovered==1 and info.last.index=="SaveIndex")
info.last.result="tampered"
check(api.FrameLabSaveStatus().last.result=="recovered")
check(read(good.."\n\0",true).map.width==1)
local function wrapped(body,key)
    return 'local savedata={} local tablefunctions={} savedata["ents"]={} tablefunctions["meta_fn"]=function() return {saveversion=5.27} end savedata["meta"]=tablefunctions["meta_fn"]() tablefunctions["map_fn"]=function() return '..body..
        ' end savedata["map"]=tablefunctions["'..(key or "map_fn")..'"]() return savedata'
end
local map='{width=8,height=8,tiles="abc",prefab="forest",topology={ids={},colours={},edges={},nodes={},level_type="SURVIVAL",overrides={}}}'
check(read(wrapped(map),true).map.width==8)
local bad={good.." trailing", good.."\0\0",good:sub(1,-2),good.." ; run()",string.char(27).."Lua",
    "return {map={}}","return {map={width=1,height=1,prefab=\"cave\"}}","return {map="..map..",ents=2}",
    "return {map="..map..",ents={spider=false}}","return {map="..map..",map="..map.."}",
    'return {map='..map..',x=(function() return 1 end)()}',wrapped(map,"different"),
    wrapped(map):gsub("map_fn","other_fn"),"return "..string.rep("{",97)..string.rep("}",97)}
for _,fragment in ipairs({'1e999','+1','0x22','nil','1/0','1..3','[=[foo]=]','"cut','"\\999"','fn()',
        '{true=1}','{false,[1]=3}','{x=false,x=true}','{1, -- comment\n2}'}) do
    bad[#bad+1]="return {map="..map..",v="..fragment.."}"
end
for _,s in ipairs(bad) do
    read(s,false)
    check(api.FrameLabSaveStatus().last.result=="rejected")
end
for _,pair in ipairs({{false,limit},{nil,limit.."!"},{nil,"binary bytecode prohibited"},{nil,"other"}}) do
    api.RunInSandbox=function()return pair[1],pair[2]end
    read(good,false)
    check(api.FrameLabSaveStatus().last.result=="failed")
end
local rich='return {ents={},map='..map..',meta={false,true,[false]=4,["local"]={x=-1.5e+3,s="a\\"b\\\\c\\000\\010",t="\\228\\184\\173\\230\\150\\135"},[4]=12345}}'
local details,run,_,output=instance(2,false)
local parsed=run(rich,true,"ShardIndex",true)
local expected=assert(loadstring(rich))()
for k,v in pairs(expected.meta["local"]) do check(parsed.meta["local"][k]==v) end
check(parsed.meta[1]==false and parsed.meta[false]==4 and parsed.meta[4]==12345)
check(details.FrameLabSaveStatus().last.jump==false)
details.c_framelab_save()
check(#output==3 and not table.concat(output):find("12345",1,true))
local huge='return {meta={saveversion=5.27},ents={},map={topology={ids={},colours={},edges={},nodes={},level_type="SURVIVAL",overrides={}},width=2,height=2,tiles="a",prefab="cave",points={'..string.rep('{x=1},',65537)..'}}}'
details.RunInSandbox=function(text)
    local fn,err=loadstring(text)
    if not fn then return nil,err end
    return true,fn()
end
local data=run(huge,true)
check(#data.map.points==65537 and data.map.points[1]~=data.map.points[65537])
check(details.FrameLabSaveStatus().last.result=="recovered")
check(details.FrameLabSaveStatus().last.phase=="decoded")
for _,client in ipairs({true,false}) do
    local g,dispatch=instance(1,client)
    for _,key in ipairs({"meta","ents","topology","ids","colours","edges","nodes","level_type","overrides"}) do
        dispatch((good:gsub(key.."=","missing=")),false)
        local state=g.FrameLabSaveStatus()
        check(state.last.phase=="failed" and state.recovered==0 and state.decoded==0)
    end
    dispatch((good:gsub("saveversion=5.27","saveversion=false")),false)
    dispatch((good:gsub("ents={}","ents={bat=false}")),false)
    check(g.FrameLabSaveStatus().last.reason=="entity_group")
    local old=good:gsub("saveversion=5.27",""):gsub(",overrides={}","")
    check(dispatch(old,true).map.topology.overrides==nil)
    local status=g.FrameLabSaveStatus()
    check(status.last.result=="awaiting_upgrade" and status.last.phase=="decoded" and status.decoded==1 and status.recovered==0)
end
-- Inject faults before binding the reader, including a bad second reading.
-- Ordinary callbacks and genuine parser errors must keep the same semantics.
local timer_cases=0
for _,client in ipairs({true,false}) do
    for _,index in ipairs({"ShardIndex","SaveIndex"}) do
        local slot=index=="SaveIndex"
        local clockless,dispatch,original=instance(1,client,false,{})
        check(dispatch("normal",true,index,slot)==original and clockless.FrameLabSaveStatus().last.ms==0)
        for _,fault in ipairs({"throw","missing","table","nan","infinite","negative","overflow","backwards"}) do
            local at,n
            local function clock()
                n=n+1
                if n~=at then return n end
                if fault=="throw" then error("clock failed") end
                if fault=="table" then return {} end
                if fault=="nan" then return 0/0 end
                if fault=="infinite" then return math.huge end
                if fault=="negative" then return -1 end
                if fault=="overflow" then return 1e307 end
                if fault=="backwards" then return 0 end
            end
            local g,send,stock=instance(1,client,false,{clock=clock})
            for _,text in ipairs({"normal",good}) do
                local length=text=="normal" and 3 or 5
                for step=1,length do
                    at,n=step,0
                    local result=send(text,true,index,slot)
                    check(text=="normal" and result==stock or text==good and result.map.prefab=="cave")
                    local s=g.FrameLabSaveStatus()
                    check(s.failed==0 and s.total_ms>=0 and s.total_ms<math.huge)
                    local function duration(first,last)
                        if at==last or at==first and fault~="backwards" then return 0 end
                        return (last-(at==first and 0 or first))*1000
                    end
                    check(s.last.ms==duration(1,length) and s.last.compile_run_ms==duration(1,2))
                    check(s.last.decode_ms==(length==5 and duration(3,4) or 0))
                    timer_cases=timer_cases+1
                end
            end
            at,n=0,0
            check(send("normal",true,index,slot)==stock and g.FrameLabSaveStatus().last.ms==2000)
            at,n=1,0
            send("not a save",false,index,slot)
            check(g.FrameLabSaveStatus().last.result=="rejected")
        end
    end
end
print("FrameLab world reader checks",checks,"negative fixtures",#bad,"clock faults",timer_cases)
