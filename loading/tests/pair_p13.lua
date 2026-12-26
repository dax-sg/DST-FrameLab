-- Inject only the stock DoneLoading notification body. Its caller is a
-- minimal line-faithful stand-in for DoInitGame, never a real world.
local pair_code=[====[
-- @PAIR
]====]
local total=0
local function trial(mode)
    local role=mode=="caves" and "Caves" or "Master"
    local ops,tick,enter={},nil,nil
    local function log(s)ops[#ops+1]=s end
    local world={ismastersim=true,ismastershard=role=="Master",HasTag=function(_,s)return s=="cave"end}
    function world:DoStaticTaskInTime(t,fn)
        assert(t==0 and not tick)
        tick=fn
        if mode=="inline" then fn() end
        if mode=="declined" then return nil end
        if mode=="error" then error("scheduler") end
        return {}
    end
    local G=setmetatable({TheWorld=world,debug=debug,TheNet={
        GetIsClient=function()return false end,GetIsServer=function()return true end,
        DoneLoadingMap=function()log("map")end,
        NotifyLoadingState=function(_,val)
            if mode=="throw" then error("stock error") end
            log(tostring(val))
        end},json={encode=function()return "null"end}},{__index=_G})
    local function chunk(src,name)
        return setfenv(assert(loadstring(src,"@scripts/"..name..".lua")),G)
    end
    chunk([====[
-- @MAINFUNCTIONS
]====],"mainfunctions")()
    local foreign=function(...)return ...end
    if mode=="foreign" then G.NotifyLoadingState=foreign end
    if mode=="missing" then G.debug=false end
    local old=G.NotifyLoadingState
    local loader={loadlib=function(_,key)
        assert(key=="luaopen_framelab_pair")
        return function()return role,function(cmd)log(cmd)end end
    end}
    local function reg(f)
        assert(not enter);enter=f
        if mode=="refused_init" then return false end
    end
    local head="local G,pkg,AddSimPostInit,game_build=...;local profile,join,pending,compat=0,1,'',{};"
    chunk(head..pair_code,"test")(G,loader,reg,mode=="build" and 1 or 768736)
    enter()
    if mode=="refused_init" then
        assert(not tick and table.concat(ops,"/")=="cancel" and G.NotifyLoadingState==old,
            "declined SimPostInit did not release the pair")
        return
    end
    if role=="Caves" then assert(table.concat(ops)=="await" and not tick and G.NotifyLoadingState==old);return end
    local installed=G.NotifyLoadingState
    if mode=="inline" or mode=="declined" or mode=="error" then
        local expected=mode=="inline" and "post/tick" or "post/cancel"
        assert(installed==old and table.concat(ops,"/")==expected,"terminal signal: "..mode)
        tick();enter();tick()
        assert(table.concat(ops,"/")==expected,"late pair callback")
        return
    end
    if mode=="foreign" or mode=="missing" or mode=="build" then
        assert(installed==old);tick();assert(table.concat(ops,"/")=="post/tick");return
    end
    assert(installed~=old)
    if mode=="repeat_init" then
        enter()
        assert(G.NotifyLoadingState==installed and table.concat(ops,"/")=="post","repeat postinit")
        tick();tick()
        assert(G.NotifyLoadingState==old and table.concat(ops,"/")=="post/tick","repeat tick")
        return
    end
    if mode=="later" then G.NotifyLoadingState=foreign end
    if mode=="changed" then G.TheWorld={} end
    if mode=="states" then G.LoadingStates={DoneLoading=4} end
    if mode=="direct" then G.NotifyLoadingState(4) end
    local call=chunk([====[
-- @CALLER
]====],mode=="wrong" and "other" or "gamelogic")()
    if mode=="ok" or mode=="throw" then
        local ok,err=pcall(call)
        assert(ok==(mode=="ok") and (ok or tostring(err):find("stock error")))
        assert(G.NotifyLoadingState==old)
    elseif mode~="timeout" and mode~="direct" then call() end
    tick()
    assert(G.NotifyLoadingState==(mode=="later" and foreign or old))
    local actual=table.concat(ops,"/")
    if mode=="ok" then assert(actual=="post/map/4/loaded/tick",actual)
    else assert(not actual:find("loaded") and ops[#ops]=="tick",actual) end
    if mode~="throw" then installed(4) end
    local seen=0
    for _,v in ipairs(ops)do if v=="loaded" then seen=seen+1 end end
    assert(seen==(mode=="ok" and 1 or 0))
end
for _,m in ipairs({"caves","ok","timeout","foreign","later","wrong","throw","changed","missing","build","states","direct","inline","declined","error","repeat_init","refused_init"})do
    trial(m)
    total=total+1
end
print("P13 local pair PASS",total,jit.status() and "on" or "off")
