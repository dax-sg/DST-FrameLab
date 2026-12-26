"""Compare reviewed stock startup and shard routines in an isolated Lua VM."""
import argparse
import hashlib
import json
import re
import subprocess
import zipfile
from pathlib import Path

HERE=Path(__file__).resolve().parent

# Only the precise scripts.zip inputs used for these source-level adapters.
# Deliberately independent of the separate Windows executable profiles.
SCRIPT_BUILDS = {
    "2ca690d9a8467c8bb92f8e19210d29f731fc31e4529edb66bd57257a420a6aa3": "768736",
    "fd918a5b4055b30a0e1da3872f67141b3a56983e242ee21e9485411313318125": "768999",
    "d8be19a6990d2561a917a86fca9676a604a10bcf791c8c476715def0d15b7292": "768999",
}

def reviewed_build(path):
    digest = hashlib.sha256(Path(path).read_bytes()).hexdigest()
    build = SCRIPT_BUILDS.get(digest)
    if build is None:
        raise ValueError("Unreviewed scripts.zip: "+digest)
    return build

def fixture_for_build(name, build):
    # Adapt only the harness literals, before any stock or product code is inserted.
    data = (HERE/name).read_text("utf-8")
    key = 'mode=="build" and 1 or 768736' if name=="pair_p13.lua" else "install(768736"
    if key not in data:
        raise ValueError("Missing build fixture in "+name)
    return data.replace(key, key.replace("768736", build))

def stock(z, name, lines, prefix="", suffix=""):
    data=z.read("scripts/"+name+".lua").decode("utf-8-sig").splitlines()
    body=[""]*len(data)
    for start,end in lines:
        body[start-1:end]=data[start-1:end]
    body[0]=prefix+body[0]
    return 'attach([====[\n'+'\n'.join(body)+'\n'+suffix+'\n]====],"@scripts/'+name+'.lua")\n'

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--scripts",type=Path,required=True)
    p.add_argument("--lua",default="luajit")
    p.add_argument("--profile-assets",action="store_true",help="Compare literal asset names, no game required")
    args=p.parse_args()
    build = reviewed_build(args.scripts)
    print("Checking stock startup and shard notifications for", build, flush=True)
    with zipfile.ZipFile(args.scripts) as z:
        if args.profile_assets:
            # Only literal ASCII pairs. Never execute a prefab in this test.
            match=re.compile(r"""\bAsset\s*\(\s*['"]([A-Z_]+)['"]\s*,\s*['"]([a-zA-Z0-9/._@ -]+)['"]\s*\)""")
            literals=[(a,b) for name in z.namelist()
                      if name.startswith("scripts/prefabs/") and name.endswith(".lua")
                      for a,b in match.findall(z.read(name).decode("utf-8-sig","replace"))]
            assert literals
            fixture="\n".join("addpair("+json.dumps(a)+","+json.dumps(b)+")" for a,b in literals)
            perf=(HERE/"asset_profile.lua").read_text("utf-8").replace("-- @LITERALS",fixture)
        # Only use the reviewed callback when the actual line numbers match.
        main=z.read("scripts/mainfunctions.lua").decode("utf-8-sig").splitlines()
        logic=z.read("scripts/gamelogic.lua").decode("utf-8-sig").splitlines()
        assert "local function DoInitGame(" in logic[811] and logic[1019].strip()=="end"
        assert "TheNet:DoneLoadingMap" in logic[1013] and "NotifyLoadingState( LoadingStates.DoneLoading )" in logic[1016]
        body=[""]*1021
        for n in [812,1014,1017,1020]:body[n-1]=logic[n-1]
        body[-1]="return DoInitGame"
        pair=(HERE.parents[1]/"core/lua/server/pair.inc").read_text("utf-8").split("    G.pcall(local_pair)",1)[0]
        pair+="    local_pair()"
        pairs=fixture_for_build("pair_p13.lua",build).replace("-- @PAIR",pair)
        pairs=pairs.replace("-- @CALLER","\n".join(body))
        pairs=pairs.replace("-- @MAINFUNCTIONS","\n"*2203+"\n".join(main[2203:2248]))
        payload=stock(z,"main",[(128,153),(163,167)])
        payload+=stock(z,"mods",[(228,234),(818,838)])
        wrappers=stock(z,"mods",[(153,166),(228,234),(818,838)])
        world=stock(z,"maputil",[(1,10),(230,390)])
        payload+=world
        payload+=stock(z,"util",[(212,220),(587,652)],"local memoizedFilePaths={} ")
        payload+=stock(z,"componentactions",[(3192,3214)],
                       "local ACTION_COMPONENT_IDS,MOD_ACTION_COMPONENT_IDS=ids,extra_ids ")
        payload+=stock(z,"entityscript",[(52,60),(632,668),(1972,2022)],"local Components=component_definitions ")
        payload+=stock(z,"mainfunctions",[(95,124),(450,510)])
        population=stock(z,"mainfunctions",[(429,437),(450,510)])
        population+=stock(z,"entityscript",[(1198,1229),(1972,2022)])
    source=fixture_for_build("startup.lua",build).replace("-- @STOCK",payload).replace("-- @ORACLE_COPY",world)
    extra=(HERE.parents[1]/"server/localmod/FrameLab/framelab_population.lua").read_text("utf-8")
    source=source.replace("-- @P5STOCK",population).replace("-- @P5MODULE",extra)
    subject=(HERE.parent/"scripts/framelab_startup.lua").read_text("utf-8")
    source=source.replace("-- @P2","local install=assert(loadstring([====[\n"+subject+"\n]====]))()")
    prefix=source.split("local sim\ninstall("+build+",query,detail",1)[0]
    assert len(prefix)<len(source)
    if args.profile_assets:
        sample=source.split("local cases=0",1)[0].replace("0--[[DETAIL]]","0")+perf
        for flags in ([],["-joff"]):
            subprocess.run([args.lua,*flags,"-"],input=sample.encode(),check=True,cwd=HERE,
                           creationflags=getattr(subprocess,"CREATE_NO_WINDOW",0))
        return
    scenario=fixture_for_build("lifecycle.lua",build)
    for flags in ([],["-joff"]):
        subprocess.run([args.lua,*flags,"-"],input=pairs.encode(),check=True,cwd=HERE,
                       creationflags=getattr(subprocess,"CREATE_NO_WINDOW",0))
        subprocess.run([args.lua,*flags,"-"],input=(prefix+wrappers+scenario).encode(),check=True,cwd=HERE,
                       creationflags=getattr(subprocess,"CREATE_NO_WINDOW",0))
        for mode in ("1","0"):
            subprocess.run([args.lua,*flags,"-"],input=source.replace("0--[[DETAIL]]",mode).encode(),check=True,cwd=HERE,
                           creationflags=getattr(subprocess,"CREATE_NO_WINDOW",0))

if __name__=="__main__":
    main()
