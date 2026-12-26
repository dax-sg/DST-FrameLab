-- P17.2: production loader factories, synthetic host only. Run from loading/.
-- A disk miss says nothing about scripts supplied by a mod's loader.
local function read(name)
    local f=assert(io.open("scripts/"..name..".lua","rb"))
    local body=f:read("*a")
    f:close()
    return body
end
local source=read("chunks").."\n"..read("modcatalog").."\n"..read("load768513")
local count,groups=0,0
local function check(v,label)
    count=count+1
    assert(v,label or ("virtual modules case "..count))
end
local function pack(...) return {n=select("#",...),...} end
local function same(a,b)
    check(a.n==b.n,"tuple length")
    for n=1,a.n do check(a[n]==b[n],"tuple index "..n) end
end

local function exercise(early,loader_kind,exists_kind,order)
    groups=groups+1
    local reg={}
    local owner={modname="Example",modinfo={version="1"}}
    local env=setmetatable({ModManager={mods={owner}}},{__index=_G})
    env._G=env
    local fs=0
    local calls,lookups,host_args,visible=0,0,nil,true
    local function no() end
    local function exists(path,...)
        lookups=lookups+1
        if path:match("%.tex$") then return false end
        if path:match("%.zip$") then return 1 end
        if visible then return 1,nil,"virtual" end
        return false
    end
    local function provider(path,...)
        calls=calls+1
        host_args=pack(path,...)
        if path:find("badchunk",1,true) then error("provider error",0) end
        if not visible then return nil,"actual miss",nil end
        local n=calls
        return function(x) return n,x end,nil,"origin",nil
    end
    env.kleiloadlua=provider
    env.kleifileexists=exists
    env.debug={getregistry=function()return reg end,getinfo=function(fn,...)
        local mode=(fn==provider and loader_kind) or (fn==exists and exists_kind)
        if mode=="unknown" then error("no inspection") end
        if mode=="C" then return {what="C"} end
        return debug.getinfo(fn,...)
    end}
    local first=function(x) return "stock",x end
    env.package={loaders={first}}
    env.kleiregistermods=function(...)return nil,"registered",... end
    local function control(op)
        if op=="sync" or op=="index" or op=="idle" then return "1" end
        if op=="check" then return nil end
        if op=="compile" or op=="prepare" then error("ineligible source") end
    end
    local function absent(f)
        fs=fs+1
        if f:find("mods",1,true) then return "1" end
    end
    local function chunk(f)
        if f=="scripts/normal.lua" then return function()return 42 end end
    end
    local function attach()
        setfenv(assert(loadstring(source,"@dstfast/load768513.lua")),env)(
            chunk,function(f) return f=="anim/plain.zip" end,no,no,no,no,no,absent,
            "0","0","0",no,no,"1","lua51DS.dll",early and "1" or "0",control)
    end
    attach()
    if early then
        check(env.kleiloadlua==provider)
        same(pack(env.package.loaders[1]("strict")),pack("stock","strict"))
        check(env.package.loaders[1]==first)
    end
    local installed=env.kleiloadlua
    check(reg.DSTFastLoadV3==installed and installed~=provider)
    if not early then attach();check(env.kleiloadlua==installed) end
    local outer=0
    if order=="late" then
        env.kleiloadlua=function(...)outer=outer+1;return installed(...) end
    end
    local paths={
        {"../mods/Example/scripts/brains/example.lua","Example","scripts/brains/example.lua"},
        {"../mods/workshop-123/scripts/prefabs/example.lua","workshop-123","scripts/prefabs/example.lua"},
        {"..\\mods\\Other\\scripts\\demo.lua","Other","scripts\\demo.lua"},
        {"../mods/Some Mod/scripts/virtual.lua","Some Mod","scripts/virtual.lua"},
        {"../mods/示例/scripts/示例.lua","示例","scripts/示例.lua"},
        {"./../mods/A/scripts/a.lua","A","scripts/a.lua"},
    }
    -- Run LuaJIT's real require(). The first mod has no such script. The
    -- next mod can supply it without a loose file. A second require uses
    -- package.loaded, and clearing this one module must permit a fresh load.
    -- Only this standalone fixture installs the temporary package searcher.
    do
        local key="framelab_qa/virtual_plant_brain"
        local m="workshop-123"
        local relative="scripts/"..key..".lua"
        local f="../mods/"..m.."/"..relative
        local saved=package.loaded[key]
        local before=calls
        local function search(name)
            if name~=key then return end
            visible=false
            local miss,why=env.kleiloadlua("../mods/Other/"..relative,"Other",relative)
            visible=true
            check(miss==nil and why=="actual miss","real miss must reach its owner")
            local fn=env.kleiloadlua(f,m,relative)
            check(type(fn)=="function","virtual module lost in require")
            return fn
        end
        package.loaded[key]=nil
        table.insert(package.loaders,1,search)
        local ok,msg=pcall(function()
            local v=require(key)
            check(v==before+2 and calls==before+2,"search order")
            check(require(key)==v and calls==before+2,"package.loaded")
            package.loaded[key]=nil
            check(require(key)==before+4 and calls==before+4,"late reload")
        end)
        table.remove(package.loaders,1)
        package.loaded[key]=saved
        check(ok,msg)
    end
    -- Seed cached false and true with non-script requests, then interleave
    -- positive, missing, newly-mounted and erroring virtual modules.
    local tex="../mods/Example/images/missing.tex"
    check(env.kleifileexists(tex)==false and env.kleifileexists(tex)==false)
    check(lookups==(exists_kind=="C" and 1 or 2),"asset negative ownership")
    local base=lookups
    check(env.kleifileexists("anim/plain.zip")==1 and env.kleifileexists("anim/plain.zip")==1)
    check(lookups-base==(exists_kind=="C" and 1 or 2),"asset positive ownership")
    for _,row in ipairs(paths) do
        local f,m,r=unpack(row)
        local previous=calls
        local n=lookups
        same(pack(env.kleifileexists(f,m,r)),pack(1,nil,"virtual"))
        check(lookups==n+1)
        local result=pack(env.kleiloadlua(f,m,r))
        check(type(result[1])=="function","virtual script hidden: "..f)
        same(host_args,pack(f,m,r))
        same(result,pack(result[1],nil,"origin",nil))
        same(pack(result[1]("v")),pack(previous+1,"v"))
        visible=false
        same(pack(env.kleiloadlua(f,nil,r)),pack(nil,"actual miss",nil))
        same(host_args,pack(f,nil,r))
        check(env.kleifileexists(f,m,r)==false)
        visible=true
        local fresh=env.kleiloadlua(f,m,r)
        check(type(fresh)=="function" and fresh~=result[1] and calls==previous+3)
        local a=env.kleiloadlua(f,nil,nil,1,nil)
        check(type(a)=="function")
        same(host_args,pack(f,nil,nil,1,nil))
    end
    local ok,err=pcall(env.kleiloadlua,"../mods/A/scripts/badchunk.lua")
    check(not ok and err=="provider error")
    check(outer==(order=="late" and calls or 0))
    local roster={owner}
    same(pack(env.kleiregistermods(roster,nil,8)),pack(nil,"registered",roster,nil,8))
    check(env.kleiloadlua("scripts/normal.lua")()==42,"vanilla RAM path")
    check(fs>0 or (loader_kind~="C" and exists_kind~="C"))
end
for _,early in ipairs({true,false}) do
    for _,l in ipairs({"Lua","C","unknown"}) do
        for _,e in ipairs({"Lua","C","unknown"}) do
            for _,o in ipairs({"early","late"}) do exercise(early,l,e,o) end
        end
    end
end
print("PASS virtual module loader",groups,count)
