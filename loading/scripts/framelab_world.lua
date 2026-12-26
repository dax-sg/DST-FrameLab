-- FrameLab Windows | imported by the LuaJIT2 package reader, both roles.
-- No input is evaluated here. Only enter the slow path after a compiler limit.
-- No disk I/O, retained source strings, Lua bytecode, callbacks from input or writes.
local G=GLOBAL
local string,table,math=G.string,G.table,G.math
local type,tonumber,error,pcall=G.type,G.tonumber,G.error,G.pcall
local rawget,rawset,pairs,select=G.rawget,G.rawset,G.pairs,G.select
local os=rawget(G,"os")
local clock=type(os)=="table" and rawget(os,"clock")
local byte,sub,find,match,char=string.byte,string.sub,string.find,string.match,string.char
local concat,number,huge=table.concat,tonumber,math.huge
local kind,fail,protect=type,error,pcall
local limits={bytes=128*1024*1024,depth=96,values=4000000,tables=400000}
local escapes={a="\a",b="\b",f="\f",n="\n",r="\r",t="\t",v="\v",
    ['"']='"',["'"]="'",["\\"]="\\",["\n"]="\n"}
local reserved={}
for k in ("and break do else elseif end false for function if in local nil not or repeat return then true until while"):gmatch("%a+") do reserved[k]=true end

local function parse(s,info,isclient)
    local pos,n,values,tables=1,#s,0,0
    local function stop(reason)
        info.offset=pos
        info.reason=reason or "format"
        fail(false,0)
    end
    if byte(s,n)==0 then n=n-1 end -- One native file terminator is permitted.
    local function peek()
        local c=byte(s,pos)
        while c==32 or c==9 or c==10 or c==13 do
            pos=pos+1
            c=byte(s,pos)
        end
        return c
    end
    local function need(c)
        if peek()~=c then stop() end
        pos=pos+1
    end
    local function word()
        peek()
        local v=match(s,"^[a-zA-Z_][a-zA-Z_0-9]*",pos)
        if not v then stop() end
        pos=pos+#v
        return v
    end
    local function keyword(v) if word()~=v then stop() end end
    local function quoted()
        need(34)
        local pieces
        while pos<=n do
            local cut=find(s,'["\\\r\n%z]',pos)
            if not cut then stop() end
            local section=sub(s,pos,cut-1)
            pos=cut+1
            local c=byte(s,cut)
            if c==34 then
                if not pieces then return section end
                pieces[#pieces+1]=section
                return concat(pieces)
            end
            if c~=92 then stop() end
            if not pieces then pieces={} end
            if #pieces>=131072 then stop("escape_limit") end
            pieces[#pieces+1]=section
            local key=sub(s,pos,pos)
            local value=escapes[key]
            if value then
                pos=pos+1
            elseif key=="\r" and byte(s,pos+1)==10 then
                value="\n"
                pos=pos+2
            else
                local dec=match(s,"^%d%d?%d?",pos)
                if not dec or number(dec)>255 then stop() end
                value=char(number(dec))
                pos=pos+#dec
            end
            pieces[#pieces+1]=value
        end
        stop()
    end
    local function numeric()
        local start=pos
        if byte(s,pos)==45 then pos=pos+1 end
        local function digits()
            local before=pos
            while true do
                local c=byte(s,pos)
                if not c or c<48 or c>57 then break end
                pos=pos+1
            end
            if before==pos then stop() end
        end
        digits()
        if byte(s,pos)==46 then pos=pos+1;digits() end
        local c=byte(s,pos)
        if c==69 or c==101 then
            pos=pos+1
            c=byte(s,pos)
            if c==45 or c==43 then pos=pos+1 end
            digits()
        end
        if pos-start>64 then stop() end
        local v=number(sub(s,start,pos-1))
        if not v or v~=v or v==huge or v==-huge then stop() end
        return v
    end
    local function atom(c)
        if c==34 then return quoted() end
        if c and (c==45 or (c>=48 and c<=57)) then return numeric() end
        local name=word()
        if name=="true" then return true end
        if name=="false" then return false end
        stop()
    end
    local function literal(depth)
        if depth>limits.depth then stop("depth_limit") end
        if tables>=limits.tables then stop("table_limit") end
        tables=tables+1
        need(123)
        local obj,index={},1
        while peek()~=125 do
            values=values+1
            if values>limits.values then stop("field_limit") end
            local c,key=peek()
            if not c then stop() end
            if c==91 then
                pos=pos+1
                key=atom(peek())
                need(93)
                need(61)
            elseif c==95 or (c>=65 and c<=90) or (c>=97 and c<=122) then
                local start=pos
                key=word()
                if key=="true" or key=="false" then
                    pos,key=start,nil
                elseif reserved[key] then
                    stop()
                else need(61) end
            end
            if key==nil then key=index;index=index+1 end
            if obj[key]~=nil then stop("duplicate") end
            c=peek()
            if c==123 then obj[key]=literal(depth+1) else obj[key]=atom(c) end
            c=peek()
            if c==44 then pos=pos+1 elseif c~=125 then stop() end
        end
        pos=pos+1
        return obj
    end
    -- Build 768513 emits a definition immediately followed by exactly one
    -- reference. In particular a prefab group uses ents_<name>_fn, not a
    -- nested function table. Reject cross-references and unused definitions.
    local function slot()
        need(91);local key=quoted();need(93)
        if #key>2048 or #key==0 then stop("section_key") end
        return key
    end
    local function empty()
        need(61);need(123);need(125)
    end
    local function world()
        keyword("savedata");empty()
        keyword("local");keyword("tablefunctions");empty()
        local result,seen={},{}
        while true do
            local name=word()
            if name=="return" then break end
            info.sections=info.sections+1
            if info.sections>100000 then stop("section_limit") end
            if name=="savedata" then
                if slot()~="ents" or result.ents then stop("section") end
                empty()
                result.ents={}
            elseif name=="tablefunctions" then
                local id=slot()
                if seen[id] then stop("duplicate") end
                seen[id]=true
                need(61);keyword("function");need(40);need(41);keyword("return")
                local payload=literal(1)
                keyword("end");keyword("savedata")
                local key=slot()
                local dest,expected=result,key.."_fn"
                if peek()==91 then
                    if key~="ents" or not result.ents then stop("section") end
                    dest,key=result.ents,slot()
                    expected="ents_"..key.."_fn"
                end
                need(61);keyword("tablefunctions")
                if id~=expected or slot()~=id then stop("reference") end
                need(40);need(41)
                if dest[key]~=nil then stop("duplicate") end
                dest[key]=payload
            else stop("section") end
        end
        keyword("savedata")
        return result
    end
    local token=word()
    local result
    if token=="return" then
        result=literal(1)
    elseif token=="local" then
        result=world()
    else stop("envelope") end
    peek()
    if pos~=n+1 then stop("trailing") end
    local map=result.map
    if kind(map)~="table" or kind(map.prefab)~="string" or #map.prefab==0
        or kind(map.width)~="number" or map.width<=0 or map.width%1~=0
        or kind(map.height)~="number" or map.height<=0 or map.height%1~=0
        or kind(map.tiles)~="string"
        or (result.mods~=nil and kind(result.mods)~="table") then stop("structure") end
    -- Only the bounded constant-limit path reaches here. Stock reads stay untouched.
    -- UpgradeSaveFile reads meta before the first upgrade. The v1 upgrade
    -- can supply missing overrides, but cannot manufacture a topology.
    if kind(result.meta)~="table" then stop("meta") end
    local version=result.meta.saveversion
    if version~=nil and kind(version)~="number" then stop("saveversion") end
    if kind(result.ents)~="table" then stop("entities") end
    local topo=map.topology
    if kind(topo)~="table" or kind(topo.ids)~="table" or kind(topo.colours)~="table"
        or kind(topo.edges)~="table" or kind(topo.nodes)~="table" or not topo.level_type then
        stop("topology")
    end
    if kind(topo.overrides)~="table" then
        if topo.overrides~=nil or (version and version>=1) then stop("overrides") end
        info.needs_upgrade=true
    end
    -- In 768513 client_temp/server_save has empty tiles. Its two encoded
    -- layers hold a 9-byte VRSN header and 2 bytes per cell, before base64.
    -- The server's on-disk named sections never use this exception.
    if map.tiles=="" then
        if not isclient or token~="return" or kind(map.topology)~="table" then stop("structure") end
        local raw_size=map.width*map.height*2+9
        local encoded_size=math.ceil(raw_size/3)*4
        local padding=(3-raw_size%3)%3
        local function layer(v)
            return kind(v)=="string" and #v==encoded_size and sub(v,1,8)=="VlJTTgAB"
                and not find(v,"[^a-zA-Z0-9+/=]")
                and (find(v,"=",1,true) or #v+1)==#v-padding+1
                and (padding==0 or sub(v,-padding)==string.rep("=",padding))
        end
        if not layer(map.tiledata) or not layer(map.nodeidtilemap) then stop("network_layers") end
        info.network_layers=true
    end
    for key,group in pairs(result.ents) do
        if kind(key)~="string" or kind(group)~="table" then stop("entity_group") end
    end
    info.fields,info.tables=values,tables
    return result
end

-- Only OnLoadSaveDataFile sees this RunInSandbox binding. Keep both public
-- methods, their asynchronous callbacks, all checks and the caller's sandbox.
local function copy(src)
    local dst={}
    for k,v in pairs(src) do dst[k]=v end
    return dst
end
local function constant_limit(why)
    if kind(why)~="string" or #why>1024 then return false end
    return match(why,": main function has more than 65536 constants$") or
        match(why,": function at line %d+ has more than 65536 constants$")
end
-- The optional diagnostic clock may be absent or replaced by another mod.
-- Never let its failure suppress a stock save callback or time it from zero.
local function now()
    if kind(clock)~="function" then return nil end
    local ok,value=protect(clock)
    if ok and kind(value)=="number" then
        local ms=value*1000
        if ms>=0 and ms<huge then return ms end
    end
end
local function elapsed(first,last)
    return first and last and last>=first and last-first or 0
end
local function target_name(t)
    if kind(t)~="table" then return "unknown" end
    local m=rawget(t,"map")
    local prefab=kind(m)=="table" and rawget(m,"prefab")
    if prefab=="forest" or prefab=="cave" then return prefab end
    return "other"
end
local function reader(fn,index,stats,mode,isclient)
    local prior=G.getfenv(fn)
    if kind(prior)~="table" or kind(prior.RunInSandbox)~="function" then return false end
    local function finish(text,start,...)
        local ok,data=...
        local compiled=now()
        local info={index=index,bytes=kind(text)=="string" and #text or 0,
            result=ok and "normal" or "failed",reason=ok and "none" or (ok==nil and "compile" or "runtime"),
            offset=0,tables=0,fields=0,sections=0,compile_run_ms=elapsed(start,compiled),decode_ms=0,jump=false}
        if isclient then
            local jump=rawget(G,"DSTFastJump")
            if kind(jump)=="table" and rawget(jump,"FrameLabOwner")=="framelab.windows.v6"
                    and kind(rawget(jump,"Status"))=="function" then
                local valid,phase=protect(jump.Status)
                info.jump=valid and phase=="reading"
            end
        end
        if ok==nil and constant_limit(data) then
            stats.limits=stats.limits+1
            info.result,info.reason="rejected","unsupported"
            if kind(text)~="string" or byte(text,1)==27 then
                info.reason="binary"
            elseif #text>limits.bytes then
                info.reason="byte_limit"
            else
                local before=now()
                local valid,result=protect(parse,text,info,isclient)
                info.decode_ms=elapsed(before,now())
                if valid and kind(result)=="table" then
                    ok,data=true,result
                    -- Parsing cannot certify DoInitGame. Only the jump transaction
                    -- may report a world ready, after its final validation and hooks.
                    info.result,info.reason=info.needs_upgrade and "awaiting_upgrade" or "recovered","constant_limit"
                    stats.decoded=stats.decoded+1
                    if not info.needs_upgrade then stats.recovered=stats.recovered+1 end
                end
            end
        end
        info.phase=ok and "decoded" or "failed"
        info.ms=elapsed(start,now())
        info.world=ok and target_name(data) or "unknown"
        stats.reads=stats.reads+1
        if info.jump then stats.jump_reads=stats.jump_reads+1 end
        if not ok then stats.failed=stats.failed+1 end
        stats.bytes=stats.bytes+info.bytes
        stats.total_ms=stats.total_ms+info.ms
        stats.peak_bytes=math.max(stats.peak_bytes,info.bytes)
        stats.last=info
        if mode==2 or info.result~="normal" then
            -- Do not log filenames, snippets of user saves, IDs or compiler strings.
            protect(G.print,string.format("[FrameLabSave] %s index=%s world=%s jump=%s bytes=%d ms=%.2f decode_ms=%.2f fields=%d tables=%d reason=%s offset=%d phase=%s",
                info.result,index,info.world,G.tostring(info.jump),info.bytes,info.ms,info.decode_ms,
                info.fields,info.tables,info.reason,info.offset,info.phase))
        end
        if info.result=="recovered" or info.result=="awaiting_upgrade" then return true,data,select(3,...) end
        return ...
    end
    local function read(text,...)
        local start=now()
        return finish(text,start,prior.RunInSandbox(text,...))
    end
    local scoped=G.setmetatable({RunInSandbox=read},{__index=prior,__newindex=prior})
    G.setfenv(fn,scoped)
    return G.getfenv(fn)==scoped
end

local function bind(index,file,line,stats,mode,isclient)
    local dbg=rawget(G,"debug")
    local class=rawget(G,index)
    if kind(class)~="table" or kind(dbg)~="table" or kind(dbg.getupvalue)~="function"
        or kind(dbg.getinfo)~="function" or kind(rawget(G,"getfenv"))~="function"
        or kind(rawget(G,"setfenv"))~="function" then return "unavailable" end
    local cb
    for _,key in G.ipairs({"GetSaveDataFile","GetSaveData"}) do
        local method=class[key]
        if kind(method)=="function" then
            for i=1,32 do
                local name,f=dbg.getupvalue(method,i)
                if not name then break end
                if kind(f)=="function" and (name=="OnLoadSaveDataFile" or name=="") then
                    local source=dbg.getinfo(f,"S")
                    local path=source and source.source and source.source:gsub("\\","/"):gsub("^@","")
                    if path and (path=="scripts/"..file or path:sub(-#file-9)=="/scripts/"..file)
                            and (name=="OnLoadSaveDataFile" or source.linedefined==line) then
                        if cb and cb~=f then return "ambiguous" end
                        cb=f
                    end
                end
            end
        end
    end
    if not cb then return "unmatched" end
    return reader(cb,index,stats,mode,isclient) and "bound" or "unavailable"
end

return function(mode,isclient)
    local prior=rawget(G,"FrameLabSaveStatus")
    if prior~=nil then return false end
    local stats={mode=mode,role=isclient and "client" or "server",state="off",reads=0,failed=0,
        limits=0,decoded=0,recovered=0,jump_reads=0,bytes=0,total_ms=0,peak_bytes=0,shard="off",legacy="off"}
    local function status()
        local result=copy(stats)
        if stats.last then result.last=copy(stats.last) end
        return result
    end
    local function attach(index,file,line)
        local ok,result=protect(bind,index,file,line,stats,mode,isclient)
        return ok and result or "incompatible"
    end
    if mode==1 or mode==2 then
        stats.shard=attach("ShardIndex","shardindex.lua",196)
        stats.legacy=attach("SaveIndex","saveindex.lua",301)
        if stats.shard=="bound" and stats.legacy=="bound" then stats.state="ready"
        elseif stats.shard=="bound" or stats.legacy=="bound" then stats.state="partial"
        else stats.state="unavailable" end
    end
    local function report()
        local a=stats.last or {}
        G.print(string.format("[FrameLabSave] state=%s shard=%s legacy=%s mode=%d reads=%d jump=%d limits=%d recovered=%d failed=%d last=%s world=%s bytes=%d ms=%.2f reason=%s",
            stats.state,stats.shard,stats.legacy,mode,stats.reads,stats.jump_reads,stats.limits,
            stats.recovered,stats.failed,a.result or "none",a.world or "none",a.bytes or 0,a.ms or 0,a.reason or "none"))
    end
    rawset(G,"FrameLabSaveStatus",status)
    if rawget(G,"c_framelab_save")==nil then rawset(G,"c_framelab_save",report) end
    if mode==2 or stats.state=="partial" or stats.state=="unavailable" then report() end
    return true
end
