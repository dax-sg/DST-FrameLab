-- LuaJIT 2.1, run from client/. No game, filesystem writes or third-party code.
-- Each invocation creates a fresh environment. Native installation is modeled,
-- while the actual x64 plan and allocator guard are tested by tests/unit.c.
local root="localmod/FrameLabClient/"
local checks=0
local function check(ok,label) checks=checks+1 assert(ok,label) end
local function scenario(c)
    local wild="workshop-3858124859"
    local id=c.id or wild
    local folder="workshop-3856217180"
    local mods={folder,"workshop-3444078585"}
    if not c.absent then table.insert(mods,c.first and 1 or #mods+1,id) end
    if c.tween then table.insert(mods,"workshop-3844633071") end
    local text={}
    local function capture(s) text[#text+1]=tostring(s) end
    local g=setmetatable({ModManager={GetEnabledModNames=function() return mods end},
        CWD="G:/fixture/data",print=capture,TheSim={GetTick=function()return 1 end},
        LOC={GetLocaleCode=function()return c.lang or "en" end}},{__index=_G})
    if c.strictloc then g.LOC=setmetatable({},{__index=function()error("missing locale method") end}) end
    local opt={name="EnableRenderBatch",default=true,saved=c.saved,saved_client=c.saved_client}
    local info={name=c.title or "Other",plugin_id=c.plugin,configuration_options={opt}}
    g.KnownModIndex={GetModInfo=function(_,key) if key==id then return info end return {} end,
        IsModEnabled=function(_,k)return k==id and c.early end,
        IsModTempDisabled=function(_,k)return k==id and c.temp end}
    g.GetModConfigData=function(key,mod,localonly)
        assert(localonly and key=="EnableRenderBatch" and mod==id)
        return c.option
    end
    local files=0
    g.io={open=function(path,mode)
        check(mode=="rb" and path=="G:/fixture/mods/renamed/plugin.json","bounded manifest path")
        files=files+1
        return {read=function(_,n)check(n==8193,"size cap") return c.manifest end,close=function() end}
    end}
    g.json={decode=function(data)
        if data=="invalid" then error("invalid json") end
        return {id=data}
    end}
    local owner={modname=folder,GetModConfigData=function(key)
        return ({R3Batch=c.off and 0 or 1,R3Mask=1,HighViewBloom=1,SceneryMesh=2,AnimationBatch=1})[key]
    end}
    local ctx={is_client=true,is_windows=true,has_luajit=true,mod_env=owner,
        injector={DS_LUAJIT_get_workshop_dir=function()return "G:/fixture/content/322330" end}}
    local handoff=c.configured or c.dll or c.pinned or false
    local install=not handoff and not c.off
    local flags=(handoff and 64 or 0)+(c.dll and 128 or 0)+(c.tween and 1 or 0)
    local load,entered,armed=0,0,0
    local stopped=0
    local function q(k)
        if k==949 then stopped=stopped+1 end
        if k==951 then armed=armed+1 end
        return ({[0]=1,[16]=1,[36]=1,[48]=1,[930]=flags,[932]=11500,[936]=768736,[1381]=c.revision or 81704,
            [928]=c.dll and 1 or 0,[929]=(c.seen or c.configured) and 1 or 0,[934]=c.off and 0 or 1,[944]=c.off and 0 or 1,
            [950]=handoff and -2 or 1,[953]=install and 1 or 0,[749]=3,[73]=1,[933]=1})[k] or 0
    end
    g.package={loadlib=function(_,sym)
        if sym=="luaopen_framelab_prewarm" then return function()return true end end
        if sym=="luaopen_framelab_loading" then return function(join)
            load=load+1 check(join==1,"RAM loading unchanged")
            return c.layout or "join=1 jump=0 layout=layout-768736"
        end end
        assert(sym=="luaopen_framelab_dst")
        return function(client,tween,other,r3,mask,peer)
            entered=entered+1
            check(client and tween==not not c.tween and not other,"unrelated ownership")
            check(r3==not c.off and mask==r3,"retained preferences")
            check(peer==not not c.configured,"pre-registration signal "..id)
            if c.layout then return nil end
            return q
        end
    end}
    local env=setmetatable({GLOBAL=g,print=capture,AddSimPostInit=function()end,AddPlayerPostInit=function()end},{__index=_G})
    setfenv(dofile("tests/package_entry.lua")(root.."plugin_main.lua"),env)(ctx)
    check(entered==1 and load==1,"startup exactly once")
    if c.layout then
        check(g.FrameLabCompatibility().reason_code==c.reason,"native diagnostic")
        return
    end
    local s=g.FrameLabSnapshot()
    local k=s.compatibility
    check(k.native and k.version=="1.15.0" and k.native_build==11500,"version")
    check(k.wildrender==handoff and k.render_deferred==handoff,"effective guard")
    check(k.wildrender_dll==not not c.dll and k.wildrender_configured==not not c.configured,"DLL vs roster")
    check(k.restart_required==not not c.changed,"pending restart status")
    check(s.r3.installed==install and s.r3.ready==install and s.r3.selected==not c.off,"R3 preference and installed")
    if handoff then
        check(not g.FrameLabRenderControl(true) and armed==0,"cannot rearm reserved path")
        check(s.mesh_option==0 and s.batch_mode==0 and s.high_view_bloom==0,"no layered rendering")
        local cn=c.lang=="zh" or c.lang=="zhr" or c.lang=="zht"
        local str=table.concat(text,"\n")
        check(str:find(cn and "已为野生渲染加速" or "Rendering reserved for WildRender",1,true),"localized report")
        if not c.dll then check(str:find(cn and "未见" or "not loaded",1,true),"missing DLL warning") end
    end
    if c.manifest then check(files==1,"one manifest read") else check(files==0,"no unrelated file access") end
    if c.after then
        c.dll=true
        if c.after=="control" then check(not g.FrameLabRenderControl(true),"late control must refuse") end
        local stats=g.FrameLabSnapshot()
        local late=stats.compatibility
        check(late.wildrender and late.wildrender_dll and late.render_owner_changed and late.restart_required,"late owner")
        check(late.render_owner=="restart-required" and not late.render_deferred and not stats.r3.ready,"no false native handoff")
        check(not g.FrameLabRenderControl(true) and armed==0 and stopped==1,"pause once and never rearm")
        check(g.FrameLabCompatibility().restart_options=="WildRender","idempotent")
    end
    if c.source then check(k.wildrender_source==c.source,"detection source") end
end
for _,lang in ipairs({"zh","zhr","zht","en","fr","ja"}) do
    for _,first in ipairs({true,false}) do
        for _,off in ipairs({true,false}) do
            scenario{configured=true,dll=first,first=first,off=off,tween=true,lang=lang,source="workshop"}
        end
    end
end
scenario{absent=true}
scenario{absent=true,strictloc=true}
scenario{absent=true,after="control"}
scenario{absent=true,after="snapshot"}
scenario{absent=true,revision=-1,changed=true}
scenario{absent=true,revision=80500,changed=true}
scenario{absent=true,early=true,configured=true}
scenario{absent=true,early=true,temp=true}
scenario{absent=true,dll=true,source="dll"}
scenario{absent=true,dll=true,seen=true,changed=true,source="dll"}
scenario{absent=true,pinned=true,changed=true}
scenario{option=false}
scenario{option=false,dll=true,changed=true}
scenario{saved=false}
scenario{saved=true,saved_client=false}
scenario{saved=false,option=true,configured=true}
scenario{id="dst_render_batch",configured=true,source="mod"}
scenario{id="renamed",title="野生渲染加速",configured=true}
scenario{id="renamed",plugin="autonoelle.render_batch",configured=true,source="manifest"}
scenario{id="renamed",manifest="autonoelle.render_batch",configured=true,source="manifest"}
scenario{id="renamed",manifest="unrelated.mod"}
scenario{id="renamed",manifest="invalid"}
scenario{id="renamed",manifest=string.rep("x",8193)}
scenario{id="../outside"}
scenario{absent=true,layout="join=1 layout=public-lua",reason="game-layout"}
scenario{absent=true,layout="join=1 layout=layout-768736",reason="vm"}
scenario{absent=true,layout="join=1 layout=layout-768999",reason="vm"}
scenario{absent=true,layout="disabled",reason="unresolved"}
scenario{option=false,tween=true} -- new process, restore R3 with Tween
print("WildRender ownership and startup checks",checks)
