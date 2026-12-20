-- Appended only by verify_saves.py to the real FastJump chunk. Stock
-- callbacks come from the selected local archive. Engine actions are doubles.
local checks=0
local function test(ok,name)
    assert(ok,name)
    checks=checks+1
end
internals.UpgradeSaveFile=stock_upgrade
internals.DoInitGame=function(data)
    TheWorld=world()
    ModManager:SimPostInit(nil)
    received=data.map.qa and #data.map.qa or 0
end
test(stock_reader()~=nil,"stock reader not recognized")
do
    local sub={value=true,list={1,2,3}}
    TUNING.child=sub
    TUNING.other=sub
    sub.self=sub
    local copies={}
    snapshot={funcs={},input={},mod_config={},tuning_copies=copies,
        tuning=copy_data_table(TUNING,{},foreign_tables(),copies)}
    run_world_init(function()
        sub.value=false
        sub.new="forest"
        TUNING.flag=false
        sub.list[2]=nil
        sub.list[4]=4
        ModManager:SetPostEnv()
        TUNING.child=external
    end)
    sub.late=42
    restore_snapshot()
    test(TUNING.child==sub and sub==TUNING.other and sub.self==sub and external.left==true,"identity")
    test(sub.new==nil and TUNING.flag==nil and sub.value==true and sub.late==42,"field ownership")
    test(#sub.list==3 and sub.list[2]==2 and sub.list[4]==nil,"array")
    test(TUNING.registered==1 and sub.permanent==true,"VM registration")
end
local function status()return DSTFastJump.Diagnostics()end
local function check_reset(last,expected)
    local s=status()
    test(s.phase=="idle" and s.last==last,"expected "..last..", got "..s.last.." phase="..s.phase)
    test(s.successful==expected and not migration,"committed count")
end
local function dispatch()
    pending=nil
    local req={phase="queued"}
    migration=req
    load_map_in_place("sample",req)
    return req
end
local function complete(ok,text)
    local fn=assert(pending)
    fn(ok,text)
    return fn
end
local invalid="return {x="
dispatch()
local old=complete(true,invalid)
check_reset("read_failed",0)
test(resets==1 and timer.cancelled,"deferred parse failure")
old(true,invalid)
test(resets==1,"duplicate")
dispatch()
complete(false,nil)
check_reset("read_failed",0)
test(resets==2,"I/O")
sync=true
dispatch()
sync=false
check_reset("read_failed",0)
test(resets==3 and timer.cancelled,"immediate")
dispatch()
local stale=pending
timer.fn()
check_reset("read_timeout",0)
test(resets==4 and status().map_errors==4,"timeout")
dispatch()
stale(false,nil)
test(status().phase=="reading" and resets==4,"stale after timeout")
stale=pending
OnNetworkDisconnect()
test(timer.cancelled and status().last=="disconnect","disconnect")
dispatch()
stale(false,nil)
test(status().phase=="reading" and resets==4,"stale after disconnect")
complete(true,"return {map={prefab='cave'}}")
check_reset("invalid_meta",0)
dispatch()
complete(true,"return {meta={},ents={},map={prefab='cave'}}")
check_reset("invalid_map",0)
test(removed==0 and #ops==0,"bad shape before retirement")
local function data(prefab,event)
    return 'return {meta={saveversion=5.27},ents={},map={width=1,height=1,prefab="'..prefab..'",tiles="a",topology={ids={},edges={},nodes={},colours={},level_type="CAVE",overrides={specialevent="'..(event or "default")..'"}}}}'
end
local function roundtrip(text)
    ops={}
    dispatch()
    complete(true,text)
    test(timer.cancelled,"timer cleanup")
    return table.concat(ops,",")
end
local function baseline(text)
    local prev=Settings
    Settings=defaults()
    ops={}
    stock_assets("BACKEND",assert(loadstring(text))())
    Settings=prev
    return table.concat(ops,",")
end
local other=data("cave","hallowed_nights")
test(baseline(other):find("_event_backend",1,true),"event control")
test(roundtrip(other)=="" and removed==0,"event handoff")
check_reset("event_change",0)
local cave,forest=data("cave"),data("forest")
local expected=baseline(cave)
test(expected=="load cave,unload forest","stock world delta")
test(roundtrip(cave)==expected,"cave assets")
check_reset("success",1)
test(Settings.current_world_asset=="cave" and Settings.last_world_asset=="cave" and Settings.last_world_extraevents==Settings.current_world_extraevents,"committed cave")
test(roundtrip(forest)=="load forest,unload cave","forest assets")
check_reset("success",2)
test(roundtrip(forest)=="" and Settings.last_world_asset=="forest","same world")
check_reset("success",3)
-- A real VM compiler limit under the *same* guarded callback.
local rows=string.rep("{x=1},",65537)
local large=cave:gsub("width=1","width=1,qa={"..rows.."}")
local initial,message=RunInSandbox(large)
test(initial==nil and message:find("65536 constants",1,true),"true constant limit")
test(roundtrip(large)==expected and received==65537,"oversized jump")
check_reset("success",4)
test(status().map_recoveries==1 and FrameLabSaveStatus().last.jump,"scoped save reader")
test(roundtrip(forest)=="load forest,unload cave","second return")
check_reset("success",5)
local prior=ModManager.RemoveBadMod
local start=resets
failmod=true
roundtrip(cave)
check_reset("mod_init_failed",5)
test(status().reuse_disabled and resets==start+1 and clears==1,"bad mod fallback once")
test(#ModManager.failedmods==0 and ModManager.RemoveBadMod==prior,"restore bad-mod handler")
failmod=false
reuse_disabled=false
local before=removed
badcheck=true
roundtrip(forest)
check_reset("native_preflight",5)
test(status().reuse_disabled and removed==before and #ops==0,"preflight")
badcheck=false
reuse_disabled=false
badcleanup=true
test(roundtrip(forest)=="load forest,unload forest","rollback target load")
check_reset("cleanup_failed",5)
test(status().reuse_disabled and Settings.current_world_asset=="cave" and removed==before+1,"retirement failure")
test(inGamePlay==true,"synchronous handoff")
badcleanup=false
reuse_disabled=false
TheWorld=world()
DSTFastJump.Register("qa",{AfterEnter=function()error("failed observer")end})
roundtrip(forest)
check_reset("after_enter_failed",5)
test(status().reuse_disabled,"observer failure")
local stock=ShardGameIndex.GetSaveDataFile
ShardGameIndex.GetSaveDataFile=function() error("foreign reader called") end
dispatch()
check_reset("reader_unsupported",5)
ShardGameIndex.GetSaveDataFile=stock
test(status().map_errors==5,"read counters")
return string.format("%d checks, 5 commits, %d resets, 1 over-limit jump",checks,resets)
