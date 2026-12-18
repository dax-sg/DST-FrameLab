-- CMake prepends this factory to both loaders. Only a fresh closure from the
-- current VM's parser may be returned. Never cache a live Lua function.
local function compiler(source,read,write,meter,enabled,owner)
    local globals,kind,safe,raw=_G,type,pcall,rawget
    local strlib,parse=string,loadstring
    local dump=kind(strlib)=="table" and raw(strlib,"dump")
    local jit=raw(globals,"jit")
    local function field(k)
        local v=kind(jit)=="table" and raw(jit,k)
        return (kind(v)=="string" or kind(v)=="number") and tostring(v) or ""
    end
    local version,arch,os,version_num=field("version"),field("arch"),field("os"),field("version_num")
    local is_jit=version:sub(1,6)=="LuaJIT" or owner=="luajit" or owner=="lua51.dll" or owner=="luajit.dll"
    local format,reason="source","disabled"
    local hits,requests,compiled,skipped,rejected=0,0,0,0,0
    local function status()
        -- A snapshot of this loader, unlike the DLL-wide RAM counters. A
        -- fetched byte array is a hit only after the VM accepts the function.
        return {format=format,reason=reason,owner=owner,version=version,arch=arch,os=os,
            hits=hits,requests=requests,compiled=compiled,bypassed=skipped,rejected=rejected}
    end
    local function direct(path,text)
        requests=requests+1
        local fn,err=source(path,text)
        if kind(fn)=="function" then compiled=compiled+1 end
        return fn,fn and "source" or err
    end
    local function source_only(why,tag)
        reason=why
        if tag then meter(tag) end
        return direct,status
    end
    if enabled=="0" then return source_only("disabled") end
    -- DontStarveLuaJIT2 3.6.1 reserves native binary input for private VM
    -- tools. Its public mod-facing dump can call a PUC bridge. Do not call
    -- that bridge, change VM policy, or replace a fresh chunk with a wrapper.
    if owner=="lua51DS.dll" or owner=="lua51DS_gengc.dll" then
        return source_only("dst-policy","R")
    end
    if kind(dump)~="function" or kind(parse)~="function" or kind(safe)~="function" then
        return source_only("missing-api","U")
    end
    local ok,signature,why=safe(function()
        local sample=parse("return 765779","=dstfast_memory_test")
        if kind(sample)~="function" then return nil,"source-rejected" end
        local bytes=dump(sample)
        if kind(bytes)~="string" or #bytes>3072 or #bytes<5 then return nil,"invalid-dump" end
        local prefix=bytes:sub(1,4)
        if bytes:sub(1,3)~="\27LJ" and (is_jit or prefix~="\27Lua") then
            return nil,"foreign-format"
        end
        local chunk=parse(bytes,"=dstfast_memory_test")
        if kind(chunk)~="function" or sample==chunk or chunk()~=765779 then
            return nil,"reload-rejected"
        end
        return bytes
    end)
    if not ok or not signature then return source_only(why or "probe-failed","R") end
    local lj=signature:sub(1,3)=="\27LJ"
    local reg
    if kind(debug)=="table" and kind(debug.getregistry)=="function" then
        local have,t=safe(debug.getregistry)
        if have and kind(t)=="table" then reg=t end
    end
    local probe=reg and raw(reg,"DSTFastTailModeV3")
    if lj and kind(probe)~="function" then return source_only("tail-state-unavailable","R") end
    local function mode()
        if raw(globals,"loadstring")~=parse or raw(globals,"string")~=strlib or raw(strlib,"dump")~=dump then
            return nil
        end
        if not lj then return "0" end
        if raw(globals,"jit")~=jit or raw(reg,"DSTFastTailModeV3")~=probe then return nil end
        local valid,m=safe(probe)
        if valid and (m=="0" or m=="1") then return m end
    end
    local function part(s) return #s..":"..s end
    local identity="DSTFast.V5"..part(owner or "host")..part(_VERSION)..part(signature)
        ..part(version)..part(version_num)..part(arch)..part(os)
    if #identity>=4096 then return source_only("runtime-id-too-long","R") end
    format,reason=lj and "luajit" or "lua51","roundtrip"
    meter("Y")
    if not read or not write then
        -- Only standalone pure-Lua fixtures lack the native RAM store.
        local localdata,used={},0
        local function testkey(path,key,text) return part(key)..part(path)..(text or "") end
        read=function(path,key,text) return localdata[testkey(path,key,text)] end
        write=function(path,key,text,bytes)
            local id=testkey(path,key,text)
            if not localdata[id] and #id+#bytes+used<=16777216 then
                localdata[id]=bytes
                used=used+#id+#bytes
            end
        end
    end
    local prefix=signature:sub(1,lj and 4 or 5)
    local function matches(bytes)
        return kind(bytes)=="string" and #bytes<=16777216 and bytes:sub(1,#prefix)==prefix
    end
    local function compile(path,text)
        if format=="source" then return direct(path,text) end
        local m=mode()
        if not m then
            skipped=skipped+1
            meter("B")
            return direct(path,text)
        end
        local key=identity..m
        local bytes=read(path,key,text)
        if bytes then
            if matches(bytes) and mode()==m then
                local accepted,fn=safe(parse,bytes,"@"..path)
                if accepted and kind(fn)=="function" and mode()==m then
                    hits,requests=hits+1,requests+1
                    meter("H")
                    return fn,"hit"
                end
            end
            -- A policy can change after the startup probe. Continue via the
            -- source loader for this VM without repeatedly parsing a bad blob.
            rejected=rejected+1
            format,reason="source","cached-chunk-rejected"
            meter("R")
            return direct(path,text)
        end
        local fn,detail=direct(path,text)
        if kind(fn)=="function" and mode()==m then
            local saved,blob=safe(dump,fn)
            if saved and matches(blob) and mode()==m then write(path,key,text,blob) end
        end
        return fn,detail
    end
    return compile,status
end
