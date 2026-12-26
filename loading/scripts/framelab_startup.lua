-- FrameLab V8 P13. Imported after the verified native loader has attached.
-- No disk cache, game file edits, borrowed entities or VM bytecode.
local G=GLOBAL
local raw,put,kind,meta,select,next,protect=G.rawget,G.rawset,G.type,G.getmetatable,G.select,G.next,G.pcall
local str,tab=G.string,G.table
local dbg=raw(G,"debug")
local function plain(t) return kind(t)=="table" and meta(t)==nil end
local function stock(fn,file,first,last)
    if kind(fn)~="function" or not dbg or kind(dbg.getinfo)~="function" then return false end
    local s=dbg.getinfo(fn,"S")
    if not s or s.what~="Lua" or s.linedefined~=first or s.lastlinedefined~=last then return false end
    local path=s.source:gsub("\\","/"):gsub("^@","")
    return (path=="scripts/"..file or path:sub(-9-#file)=="/scripts/"..file)
        and not path:find("/mods/",1,true) and G.getfenv(fn)==G
end
local function mark(fn,field,stats)
    local ok,state=protect(fn,stats)
    stats[field]=ok and state or "guard"
end
-- Only the regular prefab loadfile route is specialized. Resolve every
-- mod in order using the live Klei entry. Never reuse another call's closure.
local function plan(path,root)
    if kind(path)~="string" or #path>65536 or root~="../mods/" then return end
    local routes={}
    for pattern in path:gmatch("[^;]+") do
        if #routes>=256 then return end
        if pattern=="scripts\\?.lua" or pattern=="scriptlibs\\?.lua" then
            routes[#routes+1]={prefix=pattern:sub(1,-7).."/"}
        else
            local folder=pattern:match("^%.%./mods/([%w_%-]+)\\scripts\\%?%.lua$")
            if not folder then return end
            routes[#routes+1]={prefix=root..folder.."/scripts/",manifest=folder}
        end
    end
    if #routes>0 then return routes end
end
-- One boot only. Restore only the slots that still point to us. No world,
-- save record, callback result or entity goes into the public snapshot.
local release,arm,stock_post,active_post,collect
local closed,finish=false,nil
local undo={}
-- FastJump captures the first world before SimPostInit. Teach it the
-- original function for each temporary slot. Never publish world objects.
local transient={}
local markKey="FrameLabStartupTransientV8"
local function replace(owner,key,prior,fn,clear)
    if closed or raw(owner,key)~=prior then return false end
    undo[#undo+1]=function()
        -- A later mod may keep our wrapper in its own chain. It becomes a
        -- transparent pass-through, even when it no longer owns the slot.
        if raw(owner,key)==fn then put(owner,key,prior) end
        if clear then clear() end
    end
    transient[fn]=prior
    put(owner,key,fn)
    return true
end
local function boot_scope(stats,q,detail)
    if closed or not dbg or kind(dbg.getupvalue)~="function" then return end
    -- A valid first reading does not guarantee the next one. Protect only
    -- the optional clock, never the original game call or any of its returns.
    local function read_clock()
        local ok,ms=protect(q,1)
        if ok and kind(ms)=="number" and ms>=0 and ms<G.math.huge then return ms end
    end
    local function record(timer,calls,start,...)
        local stop=start and read_clock()
        if stop and stop>=start then
            stats[timer]=stats[timer]+(stop-start)
            stats[calls]=stats[calls]+1
        end
        return ...
    end
    if detail and not read_clock() then detail=false end
    stats.detailed=detail
    local closing={}
    local active=true
    local function remember(fn) closing[#closing+1]=fn end
    local function patch(owner,key,old,fn)
        if raw(owner,key)~=old then return false end
        remember(function()
            if raw(owner,key)==fn then put(owner,key,old) end
        end)
        transient[fn]=old
        put(owner,key,fn)
        return true
    end
    local function captured(fn,wanted)
        if kind(fn)~="function" then return end
        for i=1,24 do
            local name,v=dbg.getupvalue(fn,i)
            if not name then break end
            if name==wanted then return v,i end
        end
    end
    local function asset_paths()
        local resolve=raw(G,"resolvefilepath")
        if not stock(resolve,"util.lua",638,645) or kind(dbg.setupvalue)~="function" then return "foreign" end
        local internal=captured(resolve,"resolvefilepath_internal")
        if not stock(internal,"util.lua",624,628) then return "unknown" end
        local old,k=captured(internal,"softresolvefilepath_internal")
        if not stock(old,"util.lua",587,622) or kind(raw(G,"ipairs_reverse"))~="function" then return "unknown" end
        -- Never cache a resolved or missing file. Klei's memo table and
        -- invalidation still own the final decision. Cache only prefix text.
        local roots,count={},0
        local reverse=raw(G,"ipairs_reverse")
        local direct=stock(reverse,"util.lua",218,220) and
            stock(captured(reverse,"reverse_next"),"util.lua",212,216)
        local sub,find,gsub=str.sub,str.find,str.gsub
        local function path(file,force,priority)
            if not active or G.string~=str or str.sub~=sub or str.find~=find or str.gsub~=gsub
               or kind(file)~="string" or str.sub(file,1,1)=="/"
               or str.find(file,"\\",1,true) or priority or force then
                return old(file,force,priority)
            end
            if G.IsConsole() then return file end
            local search=G.package.assetpath
            if not direct or G.ipairs_reverse~=reverse or not plain(search) then
                return old(file,force,priority)
            end
            stats.paths=stats.paths+1
            for i=#search,1,-1 do
                local where=search[i]
                local source=where.path
                local prefix=roots[source]
                if prefix==nil then
                    prefix=str.gsub(source,"\\","/")
                    if count<128 and #source<1024 then
                        roots[source]=prefix
                        count=count+1
                        stats.prefixes=count
                    end
                end
                local name=prefix..file
                if G.kleifileexists(name,where.manifest,file) then return name end
            end
            if G.kleifileexists(file) then return file end
            return nil
        end
        remember(function()
            local _,value=dbg.getupvalue(internal,k)
            if value==path then dbg.setupvalue(internal,k,old) end
            roots={}
        end)
        if not dbg.setupvalue(internal,k,path) then return "guard" end
        return "ready"
    end
    -- The first byte in ".ogv", ".dyn" and ".fev" is a wildcard in
    -- the stock test. Plain matching from byte TWO preserves that rule.
    -- Keep the live dedicated decision, exact file path, and all original
    -- resolve, OnAssetPathResolve, post-init and registration calls.
    local function asset_filter()
        local original=raw(G,"ShouldIgnoreResolve")
        local strings=meta("")
        local find=str.find
        if not stock(original,"mainfunctions.lua",95,124) or kind(strings)~="table"
           or raw(strings,"__index")~=str or kind(find)~="function"
           or dbg.getinfo(find,"S").what~="C" then return "foreign" end
        local function ignore(file,asset,...)
            if not active or kind(file)~="string" or kind(asset)~="string" or
               raw(strings,"__index")~=str or str.find~=find or G.string~=str then
                return original(file,asset,...)
            end
            if asset=="INV_IMAGE" or asset=="MINIMAP_IMAGE" then return true end
            local packageRef=asset=="PKGREF"
            if packageRef and find(file,"dyn",2,true) then return true end
            if not G.TheNet:IsDedicated() then return false end
            if asset=="SOUNDPACKAGE" or asset=="SOUND" then return true end
            if find(file,"ogv",2,true) or (packageRef and find(file,"fev",2,true))
                or find(file,"fsb",1,true) then return true end
            return false
        end
        return patch(G,"ShouldIgnoreResolve",original,ignore) and "ready" or "owner"
    end
    local function assets()
        local sim,cls=raw(G,"TheSim"),raw(G,"Sim")
        local mt=meta(sim)
        if kind(mt)~="table" or kind(cls)~="table" or raw(mt,"__index")~=cls then return "foreign" end
        local original=raw(cls,"LoadPrefabs")
        if kind(original)~="function" or sim.LoadPrefabs~=original or dbg.getinfo(original,"S").what~="C" then return "owner" end
        local depth=0
        local function finish(key,t,...)
            depth=0
            return record(key,"loads",t,...)
        end
        local function measure(self,group,...)
            local settings=raw(G,"Settings")
            if not active or depth~=0 or self~=sim or not plain(group) or kind(settings)~="table"
               or settings.current_asset_set~="BACKEND" then return original(self,group,...) end
            local key="extra_ms"
            if group==raw(G,"RECIPE_PREFABS") then key="recipes_ms"
            elseif group==raw(G,"FESTIVAL_EVENT_BACKEND_PREFABS") then key="festival_ms"
            elseif group[1] and group[1]==settings.current_world_asset then key="world_ms" end
            depth=1
            local t=read_clock()
            return finish(key,t,original(self,group,...))
        end
        return patch(cls,"LoadPrefabs",original,measure) and "ready" or "owner"
    end
    local function actions()
        local cls=raw(G,"EntityScript")
        if kind(cls)~="table" then return "unknown" end
        local original=raw(cls,"RegisterComponentActions")
        if not stock(original,"componentactions.lua",3192,3214) then return "foreign" end
        local ids=captured(original,"ACTION_COMPONENT_IDS")
        local custom=captured(original,"MOD_ACTION_COMPONENT_IDS")
        if not plain(ids) or not plain(custom) then return "unknown" end
        -- Skip only a proven empty registration. The maps are read live so
        -- late mod action registration is visible to the very next component.
        local function register(self,name,...)
            if active and raw(G,"POPULATING")==true and meta(ids)==nil and raw(ids,name)==nil and next(custom)==nil
                and meta(custom)==nil then
                stats.action_empty=stats.action_empty+1
                return
            end
            return original(self,name,...)
        end
        return patch(cls,"RegisterComponentActions",original,register) and "ready" or "owner"
    end
    -- Keep the component class owned by Klei. A loaded class can be read from
    -- the live upvalue, but an initial require or a duplicate must go to stock.
    -- Do not retain components, postinit lists or instances in this module.
    local function components()
        local cls=raw(G,"EntityScript")
        if kind(cls)~="table" then return "unknown" end
        local original=raw(cls,"AddComponent")
        if not stock(original,"entityscript.lua",632,668) then return "foreign" end
        local load=captured(original,"LoadComponent")
        if not stock(load,"entityscript.lua",52,60) then return "foreign" end
        local definitions=captured(load,"Components")
        local mgr=raw(G,"ModManager")
        if not plain(definitions) or kind(mgr)~="table" then return "unknown" end
        local lookup=mgr.GetMod
        local post=mgr.GetPostInitFns
        -- maputil can become visible while our temporary dispatch is active.
        -- Only trust that exact dispatcher, and check the live method again
        -- after each constructor, including any late third-party wrapper.
        if active_post and post==active_post then post=stock_post end
        if not stock(lookup,"mods.lua",228,234) or not stock(post,"mods.lua",818,838) then return "foreign" end
        local lower=str.lower
        local function add(self,name,...)
            if select("#",...)~=0 then return original(self,name,...) end
            if not active or raw(G,"POPULATING")~=true or kind(name)~="string" or
                kind(self)~="table" or G.string~=str or str.lower~=lower or meta(definitions)~=nil then
                return original(self,name)
            end
            local build=definitions[name]
            local shadow=raw(self,"lower_components_shadow")
            if not build or kind(shadow)~="table" or meta(shadow)~=nil then
                return original(self,name)
            end
            local key=lower(name)
            if shadow[key]~=nil then return original(self,name) end
            -- Re-read state after user code. A constructor may register a new
            -- postinit, change the manager, or even replace the component table.
            self:ReplicateComponent(name)
            local instance=build(self)
            self.components[name]=instance
            self.lower_components_shadow[key]=true
            local manager=G.ModManager
            local fns
            if collect and manager==mgr and manager.GetMod==lookup then
                local current=manager.GetPostInitFns
                if current==post or current==active_post then
                    fns=collect("ComponentPostInit",name)
                    if fns==nil then fns=post(manager,"ComponentPostInit",name) end
                end
            end
            if fns==nil then fns=manager:GetPostInitFns("ComponentPostInit",name) end
            if fns==false then
                stats.component_empty=stats.component_empty+1
            else
                for _,fn in G.ipairs(fns) do fn(instance,self) end
            end
            self:RegisterComponentActions(name)
            return instance
        end
        return patch(cls,"AddComponent",original,add) and "ready" or "owner"
    end
    local function watch(owner,name,file,first,last,calls,timer)
        if kind(owner)~="table" then return false end
        local fn=raw(owner,name)
        if not stock(fn,file,first,last) then return false end
        local inside=false
        local function finish(t,...)
            inside=false
            return record(timer,calls,t,...)
        end
        local function measured(...)
            if not active or inside or raw(G,"POPULATING")~=true then return fn(...) end
            inside=true
            local t=read_clock()
            return finish(t,fn(...))
        end
        return patch(owner,name,fn,measured)
    end
    local function entities()
        local cls=raw(G,"EntityScript")
        local a=watch(G,"SpawnSaveRecord","mainfunctions.lua",464,510,"entities","spawn_ms")
        local b=watch(cls,"SetPersistData","entityscript.lua",1987,2022,"loads_data","data_ms")
        local c=watch(cls,"LoadPostPass","entityscript.lua",1972,1985,"posts","post_ms")
        return a and b and c and "ready" or "partial"
    end
    release=function()
        if not active then return end
        active=false
        for i=#closing,1,-1 do
            if not protect(closing[i]) then stats.restore_errors=stats.restore_errors+1 end
        end
        closing={}
        release=nil
        stats.closed=true
        G.print("[FrameLabInit]",str.format(
            "timing=%d path=%s paths=%d components=%s empty_post=%d empty_actions=%d release_errors=%d",
            detail and 1 or 0,stats.asset_paths,stats.paths,stats.components,stats.component_empty,
            stats.action_empty,stats.restore_errors).." filter="..stats.filter)
        if not detail then return end
        G.print("[FrameLabBoot]",str.format(
            "path=%s paths=%d roots=%d groups=%s calls=%d world_ms=%.3f recipes_ms=%.3f festival_ms=%.3f extra_ms=%.3f",
            stats.asset_paths,stats.paths,stats.prefixes,stats.groups,stats.loads,stats.world_ms,stats.recipes_ms,stats.festival_ms,stats.extra_ms))
        G.print("[FrameLabRestore]",str.format(
            "state=%s entities=%d spawn_ms=%.3f data=%d data_ms=%.3f post=%d post_ms=%.3f actions=%s empty=%d release_errors=%d",
            stats.entities_state,stats.entities,stats.spawn_ms,stats.loads_data,stats.data_ms,stats.posts,stats.post_ms,
            stats.actions,stats.action_empty,stats.restore_errors))
    end
    mark(asset_paths,"asset_paths",stats)
    mark(asset_filter,"filter",stats)
    mark(actions,"actions",stats)
    mark(components,"components",stats)
    stats.groups,stats.entities_state="off","off"
    if detail then
        mark(assets,"groups",stats)
        mark(entities,"entities_state",stats)
    end
    return "ready"
end

local topology
local function files(stats)
    local original=raw(G,"loadfile")
    local loader=raw(G,"kleiloadlua")
    local pkg=raw(G,"package")
    if not stock(original,"main.lua",163,167) or kind(pkg)~="table" or kind(pkg.loaders)~="table"
        or kind(loader)~="function" or kind(dbg.getupvalue)~="function" then return "foreign" end
    local _,search=dbg.getupvalue(original,1)
    if not stock(search,"main.lua",129,152) or pkg.loaders[2]~=search then return "searcher" end
    local reg=dbg.getregistry()
    if not reg or reg.DSTFastLoadV3~=loader then return "owner" end
    -- LuaJIT2 may add a forwarding loader after plugin_main. Never call an
    -- inner loader directly. Its policy must still see every candidate.
    local forwarding
    local function attached(active)
        if active==loader or (active~=nil and active==forwarding) then return true end
        if kind(active)~="function" then return false end
        for n=1,24 do
            local name,fn=dbg.getupvalue(active,n)
            if not name then break end
            if fn==loader and (name=="_kleiloadlua" or name=="load" or name=="") then
                forwarding=active
                return true
            end
        end
        return false
    end
    local prior,root,routes
    local function read(file,...)
        if closed then return original(file,...) end
        if stats.topology=="pending" and raw(G,"ReconstructTopology") then mark(topology,"topology",stats) end
        if kind(file)~="string" or #file>255 or select("#",...)~=0 or
           not file:match("^prefabs/[%w_%-]+$") or file:find(".lua") or
           reg.DSTFastLoadV3~=loader or not attached(raw(G,"kleiloadlua")) or raw(G,"package")~=pkg or
           kind(pkg.loaders)~="table" or pkg.loaders[2]~=search or G.string~=str then
            return original(file,...)
        end
        local path,mods=pkg.path,raw(G,"MODS_ROOT")
        if prior~=path or root~=mods then
            prior,root,routes=path,mods,plan(path,mods)
            stats.plans=stats.plans+1
        end
        if not routes then return original(file,...) end
        local suffix=file..".lua"
        local relative="scripts/"..suffix
        for i=1,#routes do
            local entry=routes[i]
            local name=entry.prefix..suffix
            local result=G.kleiloadlua(name,entry.manifest,relative)
            if result then
                local stamp=G.TheSim:GetFileModificationTime(name)
                G.RequiredFilesForReload[name]=stamp
                stats.files=stats.files+1
                return result
            end
        end
        -- Retain Klei's single string failure without running any loader twice.
        local err={}
        for i=1,#routes do
            err[i]="\n\tno file '"..routes[i].prefix..suffix.."' (checked with custom loader)"
        end
        stats.filemiss=stats.filemiss+1
        return tab.concat(err)
    end
    return replace(G,"loadfile",original,read,function()
        routes,prior,root,forwarding=nil,nil,nil,nil
    end) and "ready" or "owner"
end

-- Only a dense, stock graph may use an incidence index. Klei still decides
-- which edges to reject, how to test a path, and how to build neighbours.
-- The reverse lists are valid for one reconstruction only.
local function incidences(nodes)
    if not plain(nodes) then return end
    local n=#nodes
    if n<8 or n>32768 then return end
    local index,visits={},0
    for k in next,nodes do
        if kind(k)~="number" or k<1 or k>n or k%1~=0 then return end
    end
    for i=1,n do
        local node=nodes[i]
        if not plain(node) then return end
        local edges=raw(node,"validedges")
        if not plain(edges) then return end
        local size=#edges
        if size>8192 or visits+size>262144 then return end
        visits=visits+size
        for j=1,size do
            local id=edges[j]
            if kind(id)~="number" or id<1 or id>262144 or id%1~=0 then return end
            local row=index[id]
            if row==nil then row={};index[id]=row end
            if row[#row]~=edges then row[#row+1]=edges end
        end
    end
    return index
end

topology=function(stats)
    local old=raw(G,"ReconstructTopology")
    if old==nil then return "pending" end
    if not stock(old,"maputil.lua",230,390) or kind(dbg.getupvalue)~="function" or
       kind(dbg.setupvalue)~="function" then return "foreign" end
    local slot,remove
    for k=1,12 do
        local name,fn=dbg.getupvalue(old,k)
        if not name then break end
        if (name=="RemoveEdge" or name=="") and stock(fn,"maputil.lua",1,10) then
            if slot then return "ambiguous" end
            slot,remove=k,fn
        end
    end
    if not slot then return "unknown" end
    -- Keep the same removal closure across rebuilds. Per-map state is
    -- installed only while we own the slot and is always dropped on exit.
    local busy,owner,index,previous=false,nil,false,nil
    local function cut(nodes,id)
        if nodes~=owner or index==false or kind(id)~="number" then return remove(nodes,id) end
        -- Stock maputil visits edges in strictly descending order.
        -- Rebuilds, malformed or re-entrant data use the original removal.
        if previous and id>=previous then index=false;return remove(nodes,id) end
        previous=id
        if index==nil then
            index=incidences(nodes) or false
            if index then stats.graphs=stats.graphs+1 end
        end
        local row=index and index[id]
        if not row then return remove(nodes,id) end
        for i=1,#row do
            local edges=row[i]
            for j=#edges,1,-1 do
                if edges[j]==id then tab.remove(edges,j) end
            end
        end
        index[id]=nil
        stats.pruned=stats.pruned+1
    end
    local function rebuild(graph,...)
        if closed then return old(graph,...) end
        if release and raw(G,"POPULATING")==true then protect(release) end
        local _,current=dbg.getupvalue(old,slot)
        if busy or current~=remove or not plain(graph) or not plain(graph.nodes) or
           raw(G,"POPULATING")~=true or #graph.nodes<8 or #graph.nodes>32768 or
           raw(G,"ReconstructTopology")~=rebuild then return old(graph,...) end
        local changed,tag=protect(dbg.setupvalue,old,slot,cut)
        if not changed or tag==nil then return old(graph,...) end
        busy,owner,index,previous=true,graph.nodes,nil,nil
        local function restore()
            local _,owned=dbg.getupvalue(old,slot)
            if owned==cut then dbg.setupvalue(old,slot,remove) end
        end
        local function done(ok,...)
            busy,owner,index,previous=false,nil,false,nil
            if not protect(restore) then stats.restore_errors=stats.restore_errors+1 end
            if not ok then
                if finish then finish("error") end
                return G.error((...),0)
            end
            return ...
        end
        return done(protect(old,graph,...))
    end
    if not replace(G,"ReconstructTopology",old,rebuild) then return "owner" end
    if arm then arm();arm=nil end
    return "ready"
end

-- Only names, in ordinal order, are remembered. A live list is read on each
-- query. No cached absence, callback, component or mutable result list.
local function backend(stats)
    local manager=raw(G,"ModManager")
    if kind(manager)~="table" then return "unavailable" end
    local original,lookup=manager.GetPostInitFns,manager.GetMod
    if not stock(original,"mods.lua",818,838) or not stock(lookup,"mods.lua",228,234) then
        return "foreign"
    end
    local owner=raw(manager,"GetPostInitFns") and manager or meta(manager)
    if kind(owner)~="table" or raw(owner,"GetPostInitFns")~=original then return "owner" end
    local ipairs=G.ipairs
    local function builtin(f)
        return kind(f)=="function" and dbg.getinfo(f,"S").what=="C"
    end
    if not builtin(ipairs) then return "foreign" end
    local wrapper,slot
    if kind(dbg.getupvalue)=="function" then
        for i=1,16 do
            local name,fn=dbg.getupvalue(original,i)
            if not name then break end
            if (name=="runmodfn" or name=="") and stock(fn,"mods.lua",153,166) then
                if slot then return "ambiguous" end
                wrapper,slot=fn,i
            end
        end
    end
    local insert=tab.insert
    if not builtin(insert) then wrapper=nil end
    local order={}
    -- nil delegates to stock. false means a proven empty list. Otherwise
    -- return fresh closures made by Klei's actual runmodfn in the same order.
    collect=function(group,id)
        local names,mods=raw(manager,"enabledmods"),raw(manager,"mods")
        -- Keep the ordinary empty path in this loop. World restoration
        -- runs the same checks after every component constructor, including
        -- when JIT compilation is off. Never memoize absence or mod tables.
        if G.ipairs~=ipairs or kind(names)~="table" or meta(names)~=nil or
            kind(mods)~="table" or meta(mods)~=nil then return end
        local list,reason
        local i=1
        while true do
            local name=names[i]
            if name==nil then break end
            local m=mods[i]
            if kind(m)~="table" or kind(name)~="string" or raw(m,"modname")~=name then return end
            if order[name]~=i then
                if order[name]~=nil or i>4096 then return end
                order[name]=i
            end
            local rows=raw(m,"postinitfns")
            if kind(rows)~="table" or meta(rows)~=nil then return end
            local byname=rows[group]
            if byname~=nil then
                if kind(byname)~="table" or meta(byname)~=nil then return end
                local fns=byname
                if id~=nil then fns=byname[id] end
                if fns~=nil then
                    if kind(fns)~="table" or meta(fns)~=nil then return end
                    if fns[1]~=nil then
                        if not list then
                            if not wrapper or G.table~=tab or tab.insert~=insert then return end
                            local _,live=dbg.getupvalue(original,slot)
                            if live~=wrapper then return end
                            list={}
                            reason=id and group..": "..id or group
                        end
                        for _,fn in ipairs(fns) do insert(list,wrapper(fn,m,reason)) end
                    end
                end
            end
            i=i+1
        end
        if list then stats.handlers=stats.handlers+1;return list end
        return false
    end
    local function resolve(self,group,id,...)
        if closed then return original(self,group,id,...) end
        if stats.topology=="pending" and raw(G,"ReconstructTopology") then mark(topology,"topology",stats) end
        if stats.topology~="pending" and self==manager and group=="PrefabPostInit"
           and plain(raw(manager,"mods")) and #manager.mods<16 then
            if raw(owner,"GetPostInitFns")==resolve then put(owner,"GetPostInitFns",original) end
            stats.backend="stock-small"
            return original(self,group,id,...)
        end
        local prefab=group=="PrefabPostInit"
        local any=group=="PrefabPostInitAny" and id==nil
        if self~=manager or self.GetMod~=lookup or select("#",...)~=0 or
           not (prefab or (raw(G,"POPULATING")==true and (group=="ComponentPostInit" or any))) or
           (not any and kind(id)~="string") then return original(self,group,id,...) end
        local result=collect(group,id)
        if result==nil then return original(self,group,id,...) end
        if result then return result end
        if prefab then stats.prefabs=stats.prefabs+1 else stats.restores=stats.restores+1 end
        return {}
    end
    if not replace(owner,"GetPostInitFns",original,resolve,function() order={} end) then
        collect=nil
        return "owner"
    end
    stock_post,active_post=original,resolve
    return "ready"
end

return function(build,q,profile,register)
    if closed or (build~=768736 and build~=768999) or raw(G,"FrameLabStartupStats")~=nil then return end
    local stats={handlers=0,files=0,filemiss=0,plans=0,prefabs=0,restores=0,graphs=0,pruned=0}
    for _,k in G.ipairs({"paths","prefixes","loads","world_ms","recipes_ms","festival_ms","extra_ms",
        "entities","spawn_ms","loads_data","data_ms","posts","post_ms","action_empty","component_empty","restore_errors"}) do stats[k]=0 end
    -- Register the independent boundary BEFORE writing the first slot. A
    -- mod may replace ReconstructTopology, or a saved map may skip it.
    if kind(register)~="function" or not dbg or kind(dbg.getregistry)~="function" then return end
    local available,registry=protect(dbg.getregistry)
    if not available or kind(registry)~="table" or raw(registry,markKey)~=nil then return end
    finish=function(reason)
        if closed then return end
        closed=true
        if release and not protect(release) then stats.restore_errors=stats.restore_errors+1 end
        for i=#undo,1,-1 do
            if not protect(undo[i]) then stats.restore_errors=stats.restore_errors+1 end
        end
        if raw(registry,markKey)==transient then put(registry,markKey,nil) end
        transient=nil
        undo,arm,release,collect,stock_post,active_post,finish=nil,nil,nil,nil,nil,nil,nil
        stats.closed,stats.finished,stats.boundary=true,true,reason
        G.print("[FrameLabScope]",reason,stats.restore_errors,stats.handlers,stats.prefabs,stats.restores)
    end
    local ok,accepted=protect(register,function() if finish then finish("sim") end end)
    if not ok or accepted==false or closed then finish=nil;return end
    put(registry,markKey,transient)
    arm=function()
        mark(function() return boot_scope(stats,q,profile==1 or profile==true) end,"boot",stats)
    end
    mark(files,"lua",stats)
    mark(topology,"topology",stats)
    mark(backend,"backend",stats)
    local function snapshot()
        local copy={}
        for k,v in next,stats do copy[k]=v end
        return copy
    end
    -- Reads only the type of the private table, never the names or functions.
    local dumper=raw(G,"DataDumper")
    stats.name_index="stock"
    if kind(dumper)=="function" and dbg and kind(dbg.getupvalue)=="function" then
        for i=1,20 do
            local key,value=dbg.getupvalue(dumper,i)
            if not key then break end
            if key=="c_functions" and kind(value)=="table" then
                local mt=meta(value)
                if kind(mt)=="table" and raw(mt,"__mode")=="k" and kind(raw(mt,"__index"))=="function" then
                    stats.name_index="deferred"
                end
                break
            end
        end
    end
    put(G,"FrameLabStartupStats",snapshot)
    G.print("[FrameLabStartup]",stats.lua,stats.backend,stats.topology,stats.name_index)
end
