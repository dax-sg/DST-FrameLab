-- The compiler factory is prepended from chunks.lua by CMake.
local getchunk,present,report,report_assets,reuse_po,save_po,meter,absent,tracing,check,po_enabled,
      read_chunk,write_chunk,cache_enabled,owner,early,control=...
local function attach()
    local load, exists = kleiloadlua, kleifileexists
    if type(load)~="function" then return end
    local registry=debug and debug.getregistry and debug.getregistry()
    if registry and registry.DSTFastLoadV3==load then return end
    local compile,mode=compiler(getchunk,read_chunk,write_chunk,meter,cache_enabled,owner)
    -- The DS host accepts text only. Keep the direct source function in
    -- this hot path. Other runtimes keep their round-trip and policy checks.
    if mode().reason~="dst-policy" then getchunk=compile end
    -- Keep only the translated string pairs. Never evaluate cache contents.
    local function translation_cache()
        local tr=Translator
        if not tr or type(tr.LoadPOFile)~="function" or type(tr.ConvertEscapeCharactersToRaw)~="function" then return end
        if registry and registry.DSTFastPO4==tr then return end
        local read, converter = Translator.LoadPOFile, Translator.ConvertEscapeCharactersToRaw
        local function unpack_po(blob)
            local t,i={},1
            while i<=#blob do
                local sep=string.find(blob,"\0",i,true)
                local last=sep and string.find(blob,"\0",sep+1,true)
                if not last then return end
                t[string.sub(blob,i,sep-1)]=string.sub(blob,sep+1,last-1)
                i=last+1
            end
            return t
        end
        Translator.LoadPOFile=function(self,file,lang)
            if type(file)~="string" or type(lang)~="string" or
                self.ConvertEscapeCharactersToRaw~=converter then return read(self,file,lang) end
            local path=resolvefilepath(file)
            if type(path)~="string" or type(self.languages)~="table" or not path:match("%.po$") then
                return read(self,file,lang)
            end
            local blob,stamp=reuse_po(path,lang,file)
            if not blob then return read(self,file,lang) end
            local strings=#blob>0 and unpack_po(blob)
            if strings then
                self.languages[lang]=strings
                self.defaultlang=lang
                return
            end
            local prior=self.languages[lang]
            local result=read(self,file,lang)
            strings=self.languages[lang]
            if stamp and strings~=prior and type(strings)=="table" and self.defaultlang==lang then
                local fields={}
                for k,v in pairs(strings) do
                    if type(k)~="string" or type(v)~="string" or string.find(k,"\0",1,true) or string.find(v,"\0",1,true) then
                        return result
                    end
                    fields[#fields+1]=k
                    fields[#fields+1]=v
                end
                if #fields>0 then
                    fields[#fields+1]=""
                    save_po(path,lang,file,table.concat(fields,"\0"),stamp)
                end
            end
            return result
        end
        if registry then registry.DSTFastPO4=tr end
    end
    if early~="1" and po_enabled=="1" and rawget(_G,"Translator") then translation_cache() end
    local mods=mod_catalog(control,check,registry,load,exists)
    -- A directory snapshot describes loose files only. A mod may provide
    -- modules from its own archive or an in-memory searcher. Never let a
    -- physical miss stand in for the host's Lua result, even for C loaders.
    local native_loader=mods and mods.native_loader
    local native_exists=mods and mods.native_exists
    local type, sub, find = type, string.sub, string.find
    local function missing(filename,manifest,relative,...)
        if type(filename)~="string" or (manifest~=nil and type(manifest)~="string")
            or (relative~=nil and type(relative)~="string") or select("#",...)~=0 then return false end
        if sub(filename,1,1)~="." then return false end
        local prefix=sub(filename,1,2)
        return (prefix==".." or prefix=="./" or prefix==".\\") and absent(filename,manifest or "",relative or "")
    end
    local function vanilla(path,manifest,...)
        if manifest~=nil or type(path)~="string" then return false end
        local relative=...
        return select("#",...)<=1 and (relative==nil or relative==path)
    end
    local function measured(tag,...)
        meter(tag)
        return ...
    end
    -- The supported game returns 1/nil. A host can use booleans instead.
    -- Learn the exact representation from the first real call for each branch.
    -- If it returns more than one value or disagrees, keep delegating that branch.
    local results,verified={},{}
    local function checked(expected,...)
        local actual=...
        if expected ~= (not not actual) then
            meter('!')
            verified[expected]=false
        elseif select("#",...)==1 and (actual==true or actual==1 or actual==false or actual==nil) then
            if verified[expected]==nil then
                results[expected]=actual
                verified[expected]=true
            end
        else
            verified[expected]=false
        end
        return ...
    end
    kleiloadlua = function(...)
        local filename,manifest=...
        -- Bare Klei scripts cannot be mod-catalog paths. Keep the original
        -- argument tuple for every fallback, including aliases and manifests.
        local prefix=type(filename)=="string" and sub(filename,1,1)
        if prefix=="." then
            if not native_loader or missing(...) then return load(...) end
            if mods and mods.modpath(filename) then return mods.load(...) end
        end
        if vanilla(...) and
            (sub(filename,1,8)=="scripts/" or sub(filename,1,8)=="scripts\\" or sub(filename,1,2)=="./" or sub(filename,1,2)==".\\") then
            -- Main and worldgen are owned by the host and can require an injected environment.
            if filename=="scripts/main.lua" or filename=="scripts/worldgen_main.lua" then
                return load(...)
            end
            local fn = getchunk(filename)
            local canonical=filename
            if fn~=nil and (sub(filename,1,1)=="." or find(filename,"\\",1,true)) then
                canonical=filename:gsub("\\","/"):gsub("^%./","")
            end
            if fn ~= nil and canonical=="scripts/translator.lua" then
                return function(...)
                    local function finish(...)
                        if po_enabled=="1" and Translator and Translator.LoadPOFile then translation_cache() end
                        return ...
                    end
                    return finish(fn(...))
                end
            end
            if fn ~= nil and canonical=="scripts/update.lua" then
                return function(...)
                    local function finish(...)
                        local wall = WallUpdate
                        if type(wall)=="function" then
                            local last=false
                            local function observe(...)
                                if mods then mods.pump() end
                                local player=rawget(_G,"ThePlayer")
                                if player and player.HUD and player~=last then
                                    last=player
                                    report()
                                    report_assets()
                                    local snapshot=rawget(_G,"FrameLabStartupStats")
                                    if type(snapshot)=="function" then
                                        local ok,info=pcall(snapshot)
                                        if ok and type(info)=="table" then
                                            print("[FrameLabReady]",info.lua,info.files,info.filemiss,info.plans,
                                                info.backend,info.prefabs,info.restores,info.topology,info.graphs,info.pruned)
                                        end
                                    end
                                elseif not player then
                                    last=false
                                end
                                return wall(...)
                            end
                            WallUpdate=observe
                        end
                        return ...
                    end
                    return finish(fn(...))
                end
            end
            if fn ~= nil then return fn end
        end
        if tracing=="1" then
            meter(manifest and 'e' or 'a')
            return measured(manifest and 'f' or 'b',load(...))
        end
        return load(...)
    end
    -- Never substitute a cached boolean for a foreign existence hook.
    if native_exists and type(exists) == "function" then
        kleifileexists = function(...)
            local filename,manifest=...
            if type(filename)=="string" and sub(filename,1,1)=="." then
                if not native_loader and sub(filename,-4)==".lua" then return exists(...) end
                if missing(...) then
                    if sub(filename,-4)==".lua" then return exists(...) end
                    if check=="1" or not verified[false] then return checked(false,exists(...)) end
                    return results[false]
                end
                if mods and mods.modpath(filename) then return mods.exists(...) end
            end
            if vanilla(...) and present(filename) then
                if check=="1" or not verified[true] then return checked(true,exists(...)) end
                return results[true]
            end
            if tracing=="1" then
                meter(manifest and 'g' or 'c')
                return measured(manifest and 'h' or 'd',exists(...))
            end
            return exists(...)
        end
    end
    if early~="1" and mods and type(rawget(_G,"WallUpdate"))=="function" then
        local wall=WallUpdate
        WallUpdate=function(...) mods.pump();return wall(...) end
    end
    if registry then registry.DSTFastLoadV3=kleiloadlua end
    report()
end
-- 768513 calls require("strict") immediately after inserting the Klei
-- searcher. Leave both C entry points untouched until the VM has installed
-- its own loading policy. Never reorder or remove any other searcher.
if early=="1" then
    local loaders=package and package.loaders
    local old=loaders and loaders[1]
    if type(old)~="function" then return end
    local function first(name,...)
        if name=="strict" and loaders[1]==first then
            loaders[1]=old
            attach()
        end
        return old(name,...)
    end
    loaders[1]=first
else
    attach()
end
