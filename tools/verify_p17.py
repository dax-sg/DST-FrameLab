"""Offline verification for the 768999 P17 candidate. No writes, game launch or network.
Run this copy from the source tree with "python -B tools/verify_p17.py <delivery>".
A verified bundle is not a performance or publication approval.
"""
from pathlib import Path
from hashlib import sha256
from statistics import median
import argparse
import json
import re
import zipfile

import profile_report as profile
from trip_guard import COMPONENTS, need, j

ROOT=Path(__file__).resolve().parents[1]


def sha(p):
    return sha256(p.read_bytes()).hexdigest()


def inventory(folder):
    need(folder.is_dir(),"missing "+folder.name)
    result={}
    for p in folder.rglob("*"):
        if getattr(p.lstat(),"st_file_attributes",0)&1024 or p.is_symlink():
            raise ValueError("links not allowed in the delivery")
        if p.is_file():
            name=p.relative_to(folder).as_posix()
            # Local Python imports after unpacking do not change the sources.
            if folder==ROOT and p.suffix==".pyc" and "__pycache__" in p.parts:
                continue
            result[name]=sha(p)
    return result


def check_zip(path,folder,files):
    expected={folder+"/"+k:v for k,v in files.items()}
    with zipfile.ZipFile(path) as z:
        names=z.namelist()
        need(len(names)==len(expected) and set(names)==set(expected),path.name+" layout")
        for item in z.infolist():
            need(item.file_size<=64*1024*1024 and sha256(z.read(item)).hexdigest()==expected[item.filename],
                 "archive mismatch "+item.filename)


def timed(row):
    a,b,c,d,e,f=row["event_clock_ms"]
    need(0<=a<b<c<d<e<f and
         [round(b-a,3),round(d-c,3),round(f-e,3)]==
         [row[k] for k in ("menu_to_hud_ms","down_ms","back_ms")],"event clocks")
    need([r["dest"] for r in row["phases"]]==["cave","forest"],"phase order")


def check_live(live,files,profile_report):
    need(live["functional"]=="passed" and live["release"]=="hold" and
         live["candidate_revision"]==81702 and live["game"]==768999,"scope")
    need(live["fixture_sha256"]==sha(ROOT/"server/tests/live/components_p17.lua"),"probe")
    trials=live["trial"]
    need(set(trials)=={"jmatch","study","final17"} and all(live["seed"][s]["files"]==11
         for s in ("Master","Caves")),"seed and runs")
    expected={s["role"]:s["sha256"] for s in profile_report["roles"]}
    for label,g in trials.items():
        active=label!="jmatch"
        need(g["firewall_removed"] and set(g["roles"])==({"Master","Caves","Client"} if active
             else {"Master","Caves"}),"lab processes")
        for who,r in g["roles"].items():
            need(r["code"]==0 and r["forced"] is False and r["focus"]==0 and r["vm_closes"]>0
                 and r["ordered_shutdown"],"shutdown")
            m=r["modules"]
            need(all(k in m for k in ("lua51ds.dll","injector.dll","winmm.dll")),"runtime")
            client=who=="Client"
            binary="dontstarve_steam_x64.exe" if client else "dontstarve_dedicated_server_nullrenderer_x64.exe"
            need(m[binary]==expected["client" if client else "host"],"program identity")
            if not client:
                t=r["components"]
                need(t["result"]==COMPONENTS and t["declarations_per_field"]==301 and
                     t["fields"]==(6 if active else 5) and t["repeated_network_warnings"]==301*t["fields"],
                     "component probe")
            if not active:
                need(not any(x.startswith("framelab") for x in m),"mixed control")
                continue
            key="FrameLabClient/FrameLabClient.dll" if client else "FrameLab/FrameLabWorld.dll"
            dll=key.split("/")[1].lower()
            need((m[dll]==files[key])==(label=="final17"),"wrong library")
            data=r["samples"]
            need(len(data)>=3 and all(x["health"]=="ok" and x["skip"]==x["disabled"]=="0"
                 for x in data),"health")
            if client:
                need("dst_animation_tween.dll" in m and r["panels"]>=4 and r["pauses"]==3,"menu or tween")
                need([v["dest"] for v in data]==["forest","cave","forest"],"route")
                for i,v in enumerate(data):
                    need(v["success"]==str(i) and v["fallback"]==v["physics"]=="0" and
                         v["joint"]==v["ready"]=="true" and v["build"]=="11500" and v["owner"]=="r3"
                         and int(v["saved"])>0 and int(v["tween"])>0,"client sample")
                timed(r["timing"])
            else:
                need(any(v["users"]=="1" for v in data) and all(v["rev"]=="81702" and v["build"]=="11200"
                     and v["phy"]=="0" and v["game"]=="768999" and v["saves"]=="ready"
                     and v["join"]==v["native"]==v["ai"]==v["brain"]=="true" for v in data),"shard")
    clean=lambda g:{k:v for k,v in g["settings"].items() if k!="probe"}
    need(clean(trials["study"])==clean(trials["final17"]),"different settings")
    down=trials["final17"]["roles"]["Client"]["timing"]["down_ms"]
    need(down==20851.743 and live["review_reasons"],"missing delay record")
    return down


def check(out,preview=False):
    ev=out/"04-核验"
    mods=out/"01-本地模组"
    archives=out/"03-压缩包"
    src=j(ev/"source-files.json")
    need(src==inventory(ROOT),"source tree / manifest")
    need(all(not k.lower().endswith((".dll",".exe",".log",".zip",".o",".obj",".pyc")) for k in src),"source archive")
    need("#define FL_REVISION 81702" in (ROOT/"core/runtime/revision.h").read_text("utf-8"),"revision")
    files=j(ev/"mod-files.json")
    need(inventory(mods)==files and len(files)==46,"mod files")
    need(j(ev/"packages.json")==inventory(archives) and len(inventory(archives))==3,"package digests")
    check_zip(archives/"FrameLab-P17-768999-仅源码.zip",j(ev/"candidate.json")["source_folder"],src)
    for name,version,dll,package in (
        ("FrameLabClient","1.15.0","FrameLabClient.dll","FrameLabClient-1.15.0-P17-768999.zip"),
        ("FrameLab","1.12.0","FrameLabWorld.dll","FrameLab-Server-1.12.0-P17-768999.zip")):
        sub=inventory(mods/name)
        need(len(sub)==23 and [x for x in sub if x.lower().endswith(".dll")]==[dll],"DLL count")
        s=(mods/name/"modinfo.lua").read_text(encoding="utf-8-sig")
        need('version = "'+version+'"' in s and 'author = "大雄(山哥)"' in s and
             "local function languages(ch, en)" in s,"metadata")
        check_zip(archives/package,name,sub)
    p=j(ev/"profile.json")
    need(p["passed"] and p["compiled_plans"] and p["complete"] and p["aligned"] and
         not p["all_bootstraps_ready"] and p["luajit2"]=="3.7.1" and p["tween"]=="0.1.14","static audit")
    need([(r["role"],r["build"],r["windows"]["logical"],r["bootstrap_ready"]) for r in p["roles"]]==
         [("client","768999",121,True),("host","768999",107,True),("dedicated","768999",107,False)],"images")
    need(profile.audit_packages(mods,ev/"mod-files.json")==p["packages"],"package image")
    for name in ("host","dedicated"):
        profile.check_plan_logs("768999",*((ev/"plans"/(side+"-"+name+".txt")).read_text("utf-8")
            for side in ("client","server")))
    o=j(ev/"offline.json")
    need(len(o["return_codes"])==21 and not any(o["return_codes"].values()) and
         o["build"]=="100% tests passed out of 29" and o["package_matches"] and
         o["failed_control_rejected"] and "Ran 12 tests" in o["lab_tools"] and o["lab_tools"].endswith("OK"),"offline")
    for role,count in (("client",958223),("server",1088169)):
        r=o["role"][role]
        need(r["kernel"]==count and "11232 cases, 0 differences" in r["physics"]
             and "10000 scalar differential queries, 0 discrepancies" in r["query"],"native")
    for k,t in o["compared_to_p164"].items():
        need(t and inventory(ROOT/k)==t,"baseline "+k)
    for name in ("game","ds"):
        logs=o["synthetic"][name]
        need(all("jump "+v+" 145 checks" in logs[i] for i,v in enumerate(("on","off")))
             and "650000 cells" in logs[2],"jump fixture")
    data=j(ev/"benchmarks.json")
    need(sha(ROOT/"tools/measure_p17.c")==data["fixture_sha256"] and len(data["total"])==1,"benchmark")
    for name in ("p164","p17final"):
        rr=data["raw"][name]
        need(len(rr)==9 and {k:round(median(row[k] for row in rr),3) for k in data["key"]}==
             data["median"][name],"benchmark medians")
    study=j(ev/"cache-study.json")["counts"]
    need(all(x[1]==x[4] and 0<=min(x[1:])<=max(x[1:])<=x[0] for group in study.values() for x in group.values()),"model")
    down=check_live(j(ev/"live.json"),files,p)
    if not preview:
        cleanup=j(ev/"cleanup.json")
        need(all(cleanup[x] for x in ("scratch_removed","installed_markers_match","processes_closed",
             "firewall_removed","zero_focus")),"cleanup")
        sums=(out/"SHA256SUMS.txt").read_text("utf-8").splitlines()
        want=inventory(out)
        want.pop("SHA256SUMS.txt")
        need(sorted(sums)==sorted(v+"  "+k for k,v in want.items()),"delivery checksum")
    print("Verified",len(src),"source files,",len(files),"mod files, 3 archives.",
          "Preview only." if preview else "Cleanup verified.")
    print("HOLD - observed descent",down,"ms. Dedicated bootstrap unverified. No publication.")


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("delivery",type=Path)
    cli.add_argument("--before-cleanup",action="store_true",help="skip the final cleanup receipt and checksums")
    args=cli.parse_args()
    check(args.delivery.resolve(strict=True),args.before_cleanup)
