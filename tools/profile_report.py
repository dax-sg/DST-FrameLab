"""Audit already supported Win64 builds, compare the next update, never patch it.

Example: python -B tools/profile_report.py --reference 768736 --out <new report>
Optionally supply --compare <older report>, --mods <packaged mods> --hashes <file>.
No game launch, library loading, signature search or profile creation.
"""
from __future__ import annotations
import argparse
from pathlib import Path
import json
import re
import sys

import check_game as game
from image_audit import Image, validate_image, digest, package, require, parse_receipt

ROOT=Path(__file__).resolve().parents[1]
LABELS={"client":"client","host":"server","dedicated":"dedicated"}
BY_ROLE={"client":("FrameLabClient","FrameLabClient.dll","1.15.0","client"),
         "server":("FrameLab","FrameLabWorld.dll","1.12.0","world")}
FAMILIES={
    "engine.h":"entity, VM and network",
    "physics.h":"physics",
    "layout.h":"native layout and calls",
    "loader.inc":"RAM loading",
    "mesh_single_1.inc":"animation",
    "scenery_1.inc":"scenery",
    "assets.inc":"resources"
}
def read(path):
    return path.read_text("utf-8-sig")


def baseline(version):
    folder=game.TABLE/version
    f=folder/"windows.json"
    if not f.is_file():
        return None
    plan=json.loads(read(f))
    require(plan["build"]==version and set(plan["roles"])=={"client","server"},"plan role or build")
    for name,h in plan["sources"].items():
        require(name in FAMILIES and game.sha(folder/name)==h,"stale profile "+name)
    require(set(plan["sources"])==set(n for n in FAMILIES if (folder/n).is_file()),"missing source hashes")
    return plan


def delta(records,a,b):
    if a not in records or b not in records:
        return {"source":a,"target":b,"review":["unrecognised profile"],"authorised":False}
    x,y=records[a],records[b]
    fields=sorted(k for k in set(x["physics"])|set(y["physics"])
                  if x["physics"].get(k)!=y["physics"].get(k))
    changed=[label for name,label in FAMILIES.items()
             if game.sha(game.TABLE/a/name)!=game.sha(game.TABLE/b/name)]
    def symbols(v):
        return dict(re.findall(r"(?m)^#define (FL_\w+)\s+(\S+)",read(game.TABLE/v/"layout.h")))
    u,v=symbols(a),symbols(b)
    return dict(source=a,target=b,review=changed,physics_fields=fields,
                layout_changes=sorted(k for k in set(u)|set(v) if u.get(k)!=v.get(k)),
                script_change=x["scripts_sha256"]!=y["scripts_sha256"])


def classify(records,row):
    which=LABELS[row["role"]]
    profile=row.get("profile")
    entry=records.get(profile, {})
    allowed={which}
    # The 768513 images were shared. Do not silently accept a swapped
    # dedicated/host executable when separate identities were recorded.
    if which=="dedicated" and not any(b["role"]=="dedicated" for b in entry.get("binaries",())):
        allowed.add("server")
    reasons=[]
    if not any(b["sha256"]==row["sha256"] and b["role"] in allowed for b in entry.get("binaries",())):
        reasons.append("unknown binary or unexpected role")
    if not profile or row["version_txt"]!=profile:reasons.append("game version mismatch")
    if not row["scripts_sha256"] or row["scripts_sha256"] not in entry.get("scripts_sha256",()):
        reasons.append("unreviewed scripts")
    return reasons


def one_image(records,row,path,reference,previous):
    shape=LABELS[row["role"]]
    result=dict(role=row["role"],build=row["version_txt"],sha256=row["sha256"],
                scripts=row["scripts_sha256"],review=classify(records,row),windows=None,
                bootstrap=row["bootstrap_matches_workshop"])
    result["delta"]=delta(records,reference,row["version_txt"])
    if path.is_file():
        data=path.read_bytes()
        require(digest(data)==row["sha256"],"image changed during inspection")
        im=Image(data)
        result["sections"]={k:digest(im.span(lo,n)) for k,(lo,hi,pos,n,flags) in im.sections.items()
                            if k in {".text",".rdata",".pdata",".reloc"} and n}
        if previous:
            old=previous.get("sections",{})
            result["changed_sections"]=[k for k in set(old)|set(result["sections"])
                                       if old.get(k)!=result["sections"].get(k)]
            result["changed_sections"].sort()
        if not result["review"]:
            plan=baseline(row["profile"])
            if plan:
                selected=plan["roles"]["client" if shape=="client" else "server"]
                require(selected["build"]==row["profile"],"mixed plan")
                require(row["sha256"] in plan["images"][shape],"unbound image")
                result["windows"]=validate_image(im,selected)
            else:
                result["review"].append("no audited instruction plan for this build")
    result["native_reviewed"]=not result["review"] and bool(result["windows"])
    result["bootstrap_ready"]=bool(result["bootstrap"]) and result["native_reviewed"]
    if not result["native_reviewed"]:
        result["review_modules"]=["native bindings","entity lifetime","physics","RAM loader","network"]
        if shape=="client":result["review_modules"]+=["render","animation"]
    return result


def check_plan_logs(build, client_text, server_text):
    expected=baseline(build)
    require(expected is not None,"no reference plan")
    for name,text in (("client",client_text),("server",server_text)):
        actual=parse_receipt(text)[name]
        require(actual==expected["roles"][name],f"plan drift: {name}")
    return True


def audit_packages(mods,hashes):
    expected=json.loads(read(hashes))
    files={x.relative_to(mods).as_posix():game.sha(x) for x in mods.rglob("*") if x.is_file()}
    require(files==expected and len(files)==46,"incomplete package, stale pair or hash mismatch")
    result={}
    for who,(folder,dll,version,suffix) in BY_ROLE.items():
        d=mods/folder
        require(len([x for x in files if x.startswith(folder+"/")])==23 and
                [x.name for x in d.rglob("*.dll")]==[dll],"single DLL layout")
        require(game.mod_version(d)==version and version in read(d/"plugin_main.lua") and
                version in read(d/"framelab_runtime.lua"),"entry version")
        cfg=json.loads(read(d/"plugin.json"))
        require(cfg["id"]=="framelab.windows."+suffix and cfg["lua"]["entry"]=="plugin_main.lua"
                and "vm.luajit" in cfg["lua"]["requires"],"plugin owner")
        result[who]=package(d/dll,who,version)
        require(result[who]["sha256"]==files[folder+"/"+dll],"DLL changed during read")
    return result


def inspect(libraries,reference="768736",previous=None):
    records=game.manifest()
    require(reference in records,"unknown reference")
    runtime=game.preflight(libraries)
    olds={row["role"]:row for row in (previous or {}).get("roles",[])}
    result={"schema":1,"roles":[],"warnings":list(runtime["warnings"]),
            "luajit2":runtime["luajit2"]["version"],"tween":runtime["workshop_tween"]["version"]}
    for item in runtime["programs"]:
        role=item["role"]
        name="Don't Starve Together"+(" Dedicated Server" if role=="dedicated" else "")
        folder=next((x/"common"/name for x in libraries if (x/"common"/name).is_dir()),
                    libraries[0]/"common"/name)
        try:
            row=one_image(records,item,folder/"bin64"/item["executable"],reference,olds.get(role))
        except (OSError,ValueError,KeyError,TypeError,ImportError) as err:
            row=dict(role=role,build=item["version_txt"],native_reviewed=False,
                     bootstrap_ready=False,review=[str(err)])
        result["roles"].append(row)
    builds={r["build"] for r in result["roles"]}
    result["complete"]=set(LABELS)=={r["role"] for r in result["roles"]}
    result["aligned"]=len(builds)==1
    result["passed"]=bool(result["complete"] and result["aligned"] and
                         all(r["native_reviewed"] for r in result["roles"]))
    result["all_bootstraps_ready"]=bool(result["passed"] and runtime["eligible"] and
                        all(r["bootstrap_ready"] for r in result["roles"]))
    result["scope"]="Static checks only. No version is enabled by this report."
    return result


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--steamapps",type=Path,action="append")
    p.add_argument("--reference",default="768736")
    p.add_argument("--compare",type=Path)
    p.add_argument("--mods",type=Path)
    p.add_argument("--hashes",type=Path)
    p.add_argument("--plans",nargs=2,type=Path,metavar=("CLIENT_LOG","SERVER_LOG"))
    p.add_argument("--out",type=Path)
    a=p.parse_args()
    libraries=a.steamapps or list(game.library_paths())
    if not libraries:p.error("supply --steamapps")
    if bool(a.mods)!=bool(a.hashes):p.error("--mods requires --hashes and vice versa")
    result=inspect(libraries,a.reference,json.loads(read(a.compare)) if a.compare else None)
    try:
        if a.mods:result["packages"]=audit_packages(a.mods,a.hashes)
        if a.plans:
            require(result["passed"],"review images before comparing plans")
            result["compiled_plans"]=check_plan_logs(result["roles"][0]["build"],*map(read,a.plans))
    except (OSError,ValueError,KeyError,TypeError) as ex:
        result.update(passed=False,reason=str(ex))
    text=json.dumps(result,ensure_ascii=False,indent=2)
    if a.out:
        path=a.out.absolute()
        require(path==path.resolve() and all(not path.is_relative_to(x.resolve()) for x in libraries),
                "use a new file outside game libraries")
        with path.open("x",encoding="utf-8") as f:f.write(text+"\n")
        print("PASS" if result["passed"] else "REVIEW",path)
        for w in result["warnings"]:print(w)
    else:print(text)
    return 0 if result["passed"] else 2


if __name__=="__main__":
    sys.exit(main())
