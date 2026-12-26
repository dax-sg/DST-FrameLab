-- Runs inside the owner VM. Positive answers are learned only from Klei.
-- There is no global API for opening paths, compiling supplied bytes or
-- injecting a loader. Prepared closures are private and handed out once.
local function mod_catalog(control, check, registry, engine, exists)
    if type(control)~="function" then return end
    local g=_G
    local rawget,rawset,pcall,type,select=rawget,rawset,pcall,type,select
    local sub,find,tonumber=string.sub,string.find,tonumber
    local unpack=unpack or table.unpack
    local tail=registry and rawget(registry,"DSTFastTailModeV3")
    local function current_mode()
        if type(tail)~="function" or rawget(registry,"DSTFastTailModeV3")~=tail then return end
        local ok,mode=pcall(tail)
        if ok and (mode=="0" or mode=="1") then return mode end
    end
    local info=debug and debug.getinfo
    local function kind(fn)
        if type(info)~="function" then return end
        local ok,t=pcall(info,fn,"S")
        if ok and type(t)=="table" then return t.what,t.source end
    end
    local trusted=kind(engine)=="C"
    local active,policy=false,nil
    local trusted_exists=kind(exists)=="C"
    local indexed=control("index")=="1"
    local function approved(...)
        local first=...
        return select("#",...)==1 and (first==true or first==1)
    end
    local reasons={}
    local function reason(name)
        reasons[name]=(reasons[name] or 0)+1
    end
    local function snapshot()
        local state={reasons={},native=trusted,check=check=="1",mode=current_mode(),
            policy=policy~=nil,watcher=type(tail)=="function"}
        for key,value in pairs(reasons) do state.reasons[key]=value end
        local stats=control("stats") or ""
        for key,value in string.gmatch(stats,"([%w_]+)=(%d+)") do state[key]=tonumber(value) end
        return state
    end
    local hits,proofs,prepared={},{},{}
    local nanswers,ncompiled,nproof=0,0,0
    local queue,queued,likely={},{},{}
    local first,last,held,replay=1,0,0,true
    -- Store a bounded set of successful call shapes for the owner VM.
    -- A replay hint never substitutes for a matching Klei authorization.
    local shapes,shapeCount={},0
    local function enqueue(path,id,...)
        if queued[id] or prepared[id] or last-first>=95 then return end
        last=last+1
        queue[last]={id=id,n=select("#",...)+1,path,...}
        queued[id]=true
    end
    local function valid(s)
        return type(s)=="string" and #s>0 and #s<=4095 and not find(s,"%z")
    end
    local function modpath(path)
        return valid(path) and (sub(path,1,8)=="../mods/" or sub(path,1,8)=="..\\mods\\")
    end
    local function reset()
        hits,proofs,prepared={},{},{}
        nanswers,ncompiled,nproof=0,0,0
        queue,queued,likely={},{},{}
        first,last,held,replay=1,0,0,true
        shapes,shapeCount={},0
    end
    local function sync(mods)
        if type(mods)~="table" then return end
        local rows={}
        for i=1,math.min(512,#mods) do
            local item=rawget(mods,i)
            local name=type(item)=="table" and rawget(item,"modname")
            local details=type(item)=="table" and rawget(item,"modinfo")
            if valid(name) and #name<=128 and not find(name,"[%c/\\]") then
                local version=type(details)=="table" and rawget(details,"version")
                local client=type(details)=="table" and rawget(details,"client_only_mod")
                if type(version)=="number" then version=tostring(version) end
                if not valid(version) or find(version,"%c") then version="" end
                rows[#rows+1]=name.."\t"..(client and "C." or "S.")..sub(version,1,192)
            end
        end
        reset()
        local sim=rawget(g,"TheNet")
        local role="world"
        if sim then
            local ok,dedicated=pcall(function() return sim:IsDedicated() end)
            if ok then role=dedicated and "shard" or "client" end
        end
        active=control("sync",role,table.concat(rows,"\n"))=="1"
    end
    local function safely_sync(mods)
        if not pcall(sync,mods) then active=false;reset();control("mark","X") end
    end
    local register=rawget(g,"kleiregistermods")
    if type(register)=="function" then
        rawset(g,"kleiregistermods",function(mods,...)
            local function done(...)
                safely_sync(mods)
                return ...
            end
            return done(register(mods,...))
        end)
    end
    local manager=rawget(g,"ModManager")
    if type(manager)=="table" then safely_sync(rawget(manager,"mods")) end
    local function identify(path,...)
        if not active or not modpath(path) or select("#",...)>2 then return end
        local m,r=...
        if m~=nil and not valid(m) or r~=nil and not valid(r) then return end
        local id=control("check",path,m or "",r or "")
        if not id then return end
        return id.."\0"..path.."\0"..(m or "").."\0"..(r or "").."\0"..select("#",...)
    end
    local function permission(path,...)
        if not indexed then return exists(path,...) end
        local id=identify(path,...)
        if not id then return exists(path,...) end
        local v=hits[id]
        if v~=nil and trusted_exists and check~="1" then control("mark","P");return v end
        local function save(...)
            local first=...
            if select("#",...)==1 and (first==true or first==1) then
                if nanswers>=4096 then hits={};nanswers=0 end
                if v~=nil and v~=first then control("mark","X") end
                hits[id]=first;nanswers=nanswers+1
                control("observe",path)
                control("mark","V")
            else
                hits[id]=nil
                if v~=nil then control("mark","X") end
            end
            return ...
        end
        return save(exists(path,...))
    end
    local function legal(path)
        if not policy or not trusted or check=="1" or not modpath(path) or
           not find(path,"^%.%./mods/[^/]+/scripts/.+%.lua$") then return false end
        local ok,yes=pcall(policy,path)
        return ok and yes==true
    end
    local function record(path,id,token,args,...)
        local chunk=...
        if id and token and select("#",...)==1 and type(chunk)=="function" then
            local what,label=kind(chunk)
            -- DS strips the leading @ in debug.getinfo. PUC and stock LJ keep it.
            if what=="main" and (label==path or label=="@"..path) and control("token",path)==token then
                if nproof>=2048 then reset() end
                if not proofs[id] then nproof=nproof+1 end
                proofs[id]=token
                if likely[path] then
                    enqueue(path,id,unpack(args,1,args.n))
                elseif replay and shapeCount<128 and #path<=512 then
                    local items=shapes[path]
                    if not items then items={};shapes[path]=items end
                    if not items[id] then items[id]=args;shapeCount=shapeCount+1 end
                end
            end
        end
        return ...
    end
    local function prepare(path,...)
        if ncompiled>=48 or not legal(path) then return false end
        local id=identify(path,...)
        if not id or prepared[id] or not proofs[id] then return false end
        local mode=current_mode()
        if not mode then return false end
        if not trusted_exists or not approved(exists(path,...)) then return false end
        local token=proofs[id]
        local limit=math.min(262144,4194304-held)
        if limit<1 then return false end
        local fn,len=control("prepare",path,token,tostring(limit))
        len=tonumber(len)
        if type(fn)~="function" or not len or len<1 or len>limit or mode~=current_mode() then return false end
        ncompiled=ncompiled+1
        prepared[id]={fn,token,len,mode}
        held=held+len
        control("mark","J")
        return true
    end
    -- Compile at most one previously authorized, likely-to-repeat chunk
    -- per frame. The I/O worker never calls the VM. No Lua code is executed.
    local function pump()
        if not active or not policy or not trusted or check=="1" then return false end
        if replay and control("idle")=="1" then
            for i=1,4 do
                local path=control("next")
                if not path then replay=false;shapes={};shapeCount=0;break end
                likely[path]=true
                local items=shapes[path]
                if items then
                    for id,args in pairs(items) do
                        if proofs[id] then enqueue(path,id,unpack(args,1,args.n)) end
                        shapeCount=shapeCount-1
                    end
                    shapes[path]=nil
                end
            end
        end
        if first>last then return false end
        local args=queue[first]
        queued[args.id]=nil;queue[first]=nil;first=first+1
        if first>last then first,last=1,0 end
        return prepare(unpack(args,1,args.n))
    end
    local function tick()
        if not replay and first>last then return false end
        local ok,value=pcall(pump)
        if not ok then
            control("mark","X")
            replay=false;queue,queued={},{};first,last=1,0
        end
        return ok and value
    end
    local function load(path,...)
        local id=identify(path,...)
        if not id then reason("unqualified");return engine(path,...) end
        if not legal(path) then
            control("observe",path)
            reason("host_policy");return engine(path,...)
        end
        -- The native compiler already checks current identity, content,
        -- policy, size and source format. For a repeat, avoid another file
        -- open just to ask for the same token immediately before compilation.
        local proof=proofs[id]
        if proof and trusted_exists and approved(exists(path,...)) then
            local saved=prepared[id]
            if saved then
                prepared[id]=nil;ncompiled=ncompiled-1
                held=held-saved[3]
                if proof==saved[2] and saved[4]==current_mode() and control("token",path)==proof then
                    enqueue(path,id,...)
                    control("mark","C");return saved[1]
                end
            end
            local fn=control("compile",path,proof)
            if type(fn)=="function" then enqueue(path,id,...);control("mark","D");return fn end
        end
        local token,format=control("token",path)
        if not token or format~="plain" then
            control("observe",path)
            reason(format=="packed" and "archive" or "not_ready")
            return engine(path,...)
        end
        reason(proofs[id] and "revalidate" or "first_load")
        control("mark","F")
        return record(path,id,token,{n=select("#",...),...},engine(path,...))
    end
    local function connect(allow)
        if type(allow)=="function" and not policy then policy=allow end
    end
    if registry then registry.DSTFastCatalogConnectV5=connect end
    if rawget(g,"DSTFastLoading")==nil then
        rawset(g,"DSTFastLoading",{
            FrameLabOwner="framelab.windows.v6",
            Status=function() return control("stats") end,Diagnostics=snapshot,
            Report=function() control("report");return control("stats") end,
            Prepare=prepare,Pump=tick,
            Ready=function() return control("idle")=="1" end,
        })
    end
    return {load=load,exists=permission,modpath=modpath,prepare=prepare,pump=tick,
        native_loader=trusted,native_exists=trusted_exists}
end
