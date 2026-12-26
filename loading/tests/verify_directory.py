"""Check the exact pinned UpdateModInfo input and the fallback paths offline."""
import argparse
import hashlib
import json
import os
import subprocess
import zipfile
from verify_startup import reviewed_build

def main():
    p = argparse.ArgumentParser()
    for k in ("scripts", "adapter", "lua"):
        p.add_argument("--" + k, required=True)
    a = p.parse_args()
    reviewed_build(a.scripts)
    with zipfile.ZipFile(a.scripts) as z:
        raw = z.read("scripts/modindex.lua")
        util = z.read("scripts/util.lua").decode("utf-8-sig").splitlines()
    original = raw.decode("utf-8-sig")
    assert len(raw) == 41568
    candidate = subprocess.run([a.adapter, "--directory"],input=raw,
                                stdout=subprocess.PIPE,check=True).stdout.decode()
    assert original.count("\n") == candidate.count("\n")
    traced = subprocess.run([a.adapter, "--directory"],input=raw,env=dict(os.environ,FL11_TEST_TRACE="1"),
                             stdout=subprocess.PIPE,check=True).stdout.decode()
    assert "[FL11_DIRECTORY]" not in candidate and "[FL11_DIRECTORY]" in traced
    pred = "\n"*120 + "\n".join(util[120:130])
    chunk = lambda src: "\n".join(src.splitlines()[331:363])
    old = chunk(original)
    new = chunk(candidate)
    assert "fl_present(modname)" in new and "fl_set=nil" in new
    probe = new.replace("fl_set,fl_has,fl_pairs=seen,contains,pairs",
                        "fl_set,fl_has,fl_pairs=seen,contains,pairs if seen then counted=counted+1 end")
    code = "local pred,old,new,probe,trace=" + ",".join(map(json.dumps,(pred,old,new,probe,chunk(traced)))) + "\n" + r'''
assert(loadstring(pred,'@scripts/util.lua'))()
local base=table.contains
function modprint() end
local function run(src,n,mode)
    ModIndex={savedata={known_mods={}},forceddirs={forced=true}}
    assert(loadstring(src,'@scripts/modindex.lua'))()
    counted=0
    local names,record,keys={}, {}, ModIndex.savedata.known_mods
    local calls=0
    local saveddebug=debug
    table.contains=base
    for i=1,n do
        names[i]="folder_"..i
        keys[names[i]]={modinfo="old"}
    end
    names[n+1]=names[1]
    keys.missing={}; keys.forced={}; keys.tmp={temp_enabled=true}
    TheSim={GetModDirectoryNames=unpack,names}
    if mode=="custom" then
        table.contains=function(t,v) calls=calls+1 return v=="missing" or base(t,v) end
    elseif mode=="meta" then setmetatable(names,{})
    elseif mode=="enumerator" then TheSim.GetModDirectoryNames=function() return names end
    elseif mode=="debug" then debug=nil
    elseif mode=="blocked" then debug={getinfo=function() error("not supported") end}
    elseif mode=="known" then setmetatable(keys,{})
    elseif mode=="forced" then setmetatable(ModIndex.forceddirs,{})
    elseif mode=="mixed" then names[n+2]=4 end
    function ModIndex:LoadModInfo(name,prior)
        record[#record+1]=name..":"..tostring(prior)
        if mode=="temp" and name=="tmp" then
            names[1]="change"
            table.contains=function(t,v) calls=calls+1 return base(t,v) end
        end
        return "seen"..#record
    end
    ModIndex:UpdateModInfo()
    names[2]="newdir"
    ModIndex:UpdateModInfo()
    local state={}
    for k,v in pairs(keys) do state[#state+1]=k..":"..tostring(v.modinfo) end
    table.sort(state)
    debug=saveddebug
    table.contains=base
    return table.concat(record,"|")..";"..table.concat(state,"|")..";"..calls,counted
end
local cases,passes=0,0
for _,mode in ipairs({"stock","custom","meta","enumerator","debug","blocked","known","forced","mixed","temp"}) do
    for _,n in ipairs({1,30,31,32,64,300}) do
        local a=run(old,n,mode)
        local b=run(new,n,mode)
        local c,hits=run(probe,n,mode)
        local out,save=nil,print
        print=function(s) out=s end
        local d=run(trace,n,mode)
        print=save
        assert(out and out:find("[FL11_DIRECTORY]",1,true))
        assert(a==b and b==c and c==d,mode.." "..n)
        local expected=n>=31 and (mode=="stock" and 2 or mode=="temp" and 1 or 0) or 0
        assert(hits==expected,mode.." n="..n.." hits="..hits)
        cases=cases+1
        passes=passes+hits
    end
end
print(cases,passes)
'''
    result = {}
    for jit in ("-jon","-joff"):
        res=subprocess.run([a.lua,jit,"-"],input=code.encode(),stdout=subprocess.PIPE,check=True)
        cases,hits=map(int,res.stdout.split())
        assert cases==60 and hits==12
        result[jit]={"cases":cases,"indexed_calls":hits}
    print(json.dumps(dict(sha256=hashlib.sha256(raw).hexdigest(),
                          trace_parity=True,parity=result,lines=original.count("\n"),guard=True)))

if __name__ == "__main__":
    main()
