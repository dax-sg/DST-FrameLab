"""Offline verification for the 768999 P17.1 candidate. No writes, game launch or network.
Run this copy from the source tree with "python -B tools/verify_p171.py <delivery>".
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
import analyze_scheduler as scheduler
from trip_guard import need, j
from math import isfinite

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



# Local evidence checks only. No game-side timer, retry or fallback is introduced.
def wait_flags(total_ms, connect_ms, ready_gap_ms):
    values=(total_ms,connect_ms,ready_gap_ms)
    need(all(isfinite(v) and 0<=v for v in values) and total_ms>0 and
         total_ms>=max(connect_ms,ready_gap_ms),"invalid wait interval")
    return [k for k,x,limit in zip(("transfer","connect","ready"),values,(5000,2000,2000))
            if x>=limit]


def history(data):
    need(data["live_sha256"]=="338cca4a97564e2d77b3a6a17ab1486daa90998ccfee2121a24fe5babd335ddc","previous receipt")
    for key,expected in (("study",[]),("final17",["transfer","connect","ready"])):
        x=data["trials"][key]
        s=x["client_log_seconds"]
        a,b,c=x["clock_probe_ms"]
        ticks=x["master_ticks"][3]-x["master_ticks"][2]
        need(round(b-c-a,3)==x["end1_to_begin3_ms"] and ticks==x["end1_to_in3_ticks"]
             and round(b-c-a-ticks*1000/30,3)==x["wall_minus_tick_ms"],"archived tick interval")
        ph=x["phase_ms"]
        need(round(sum(ph[k] for k in ("read","validate","init")),3)==x["read_validate_init_ms"]
             and round(x["archive_clock_ms"][3]-x["archive_clock_ms"][2],3)==x["down_ms"],"old measurements")
        need(wait_flags(x["down_ms"],ph["connect"],(s["resume"]-s["ready"])*1000)==expected,"archived stall")
    old=data["trials"]["final17"]
    need(old["down_ms"]==20851.743 and old["phase_ms"]["connect"]==8662.355 and
         old["read_validate_init_ms"]==165.25 and old["wall_minus_tick_ms"]>18000,"historical sample")


def check_trip(group, trace, client):
    rows=group["transfers"]
    hud=client["hud"]
    polls=trace["events"]
    event=lambda k:[t for tag,t in polls if k==tag]
    need(len(hud)==len(event("hud"))==5 and len(rows)==len(event("ready"))==4
         and [m["dest"] for m in rows]==["cave","forest"]*2,"visits")
    need(client["menu"]<client["join"]<hud[0] and all(round(hud[0]-client[k],3)==client[k+"_to_hud_ms"]
         for k in ("menu","join")),"join clock")
    for i,m in enumerate(rows):
        start=m["move"]
        end=hud[i+1]
        ready=event("ready")[i]
        need(hud[i]<float(client["samples"][i]["ms"])<start<ready<end<float(client["samples"][i+1]["ms"])
             and m["hud"]==end and m["ms"]==round(end-start,3),"migration clock")
        def after(tag,t):
            hits=[v for v in event(tag) if t<=v<=event("hud")[i+1]]
            need(hits,"missing "+tag)
            return hits[0]
        # Ignore any stale resume while leaving the old world.
        connected=after("connected",start)
        request=after("resume",ready)
        ack=after("ack",request)
        need(start<=connected<=ready<=request<=ack<=end+360 and abs(event("hud")[i+1]-end)<360,
             "log samples outside visit")
        need([round(b-a,3) for a,b in ((connected,ready),(ready,request),(request,ack))]==
             [m[k+"_ms"] for k in ("received_to_ready","ready_to_request","request_to_ack")],"poll intervals")
        ph=m["phases"]
        need(set(ph)==set("prepare retire drain connect queue read validate assets release reset init enter".split())
             and all(isfinite(v) and 0<=v<=m["ms"] for v in ph.values()),"phase")
        flags=wait_flags(m["ms"],ph["connect"],m["ready_to_request_ms"])
        need(not flags,("review local transfer",i+1,flags))
        for role,stats in group["scheduler"]["roles"].items():
            base=trace["origin_ms"]+trace["starts"][role]*1000
            for row in stats["initial_thread_unchanged"]:
                need(base+row["end"]*1000<start or base+row["begin"]*1000>end,"thread span overlaps transfer")


def check_server(role,r,cl,rev,build):
    visits=[1,3,5] if role=="Master" else [2,4]
    need(set(r["samples"])=={"online","exit"}|{k+str(n) for n in visits for k in ("in","end")},"role visits")
    required=dict(game="768999",rev=str(rev),native="true",build=str(build),skip="0",phy="0",
                  disabled="0",health="ok",join="true",saves="ready",ai="true",brain="true")
    need(all(required.items()<=s.items() for s in r["samples"].values()) and
         all(r["samples"]["in"+str(i)]["users"]=="1" for i in visits),"server health")
    pulses=r["pulses"]
    need(all(t[4]==0 for t in pulses),"skipped substeps")
    lo,hi=cl["hud"][0],float(cl["samples"][-1]["ms"])
    active=[x for x in pulses if lo<=x[0]<=hi]
    need(len(active)>2 and active[0][0]-lo<1000 and hi-active[-1][0]<1000,"pulse coverage")
    gaps=[v[0]-u[0] for u,v in zip(active,active[1:])]
    need(0<min(gaps)<=max(gaps)<1000 and all(a[1]<b[1] for a,b in zip(active,active[1:])),"pulse gap")
    tps=(active[-1][1]-active[0][1])*1000/(active[-1][0]-active[0][0])
    need(r["active"]==dict(count=len(active),start=active[0][0],end=active[-1][0],tps=round(tps,4),
                           max_gap_ms=round(max(gaps),3)),"pulse summary")


def check_client(c,rev,build):
    need(len(c["paths"])==len(c["samples"])==5,"client sample count")
    for i,(s,path) in enumerate(zip(c["samples"],c["paths"])):
        expected=dict(build=str(build),n=str(i+1),success=str(i),owner="r3",r3="3",joint="true",
                      disabled="0",health="ok",skip="0",physics="0",phase="idle",fallback="0",
                      dest="forest" if i%2==0 else "cave",ready="true",host="3.7.1")
        need(expected.items()<=s.items() and all(int(s[k])>0 for k in ("tween","elements","saved","frames")),
             "client health")
        need(dict(n=str(i+1),revision=str(rev),saves="ready",assets="true",jump="true",join="true").items()
             <=path.items(),"client paths")
    fps=1000*sum(int(s["frames"]) for s in c["samples"])/sum(float(s["duration"]) for s in c["samples"])
    need(round(fps,4)==c["fps"],"weighted FPS")
    need(len(c["panels"])==6 and all(p["pages"]=="7" and p["controls"]=="passed" for p in c["panels"]) and
         len(c["pauses"])==5 and all(p["controls"]==p["rebuilt"]=="passed" for p in c["pauses"]),"menu")
    need([x[0] for x in c["chunks"] if x[1]==100 and x[2]==x[3]]==list(range(5)),"download completeness")


def check_live(ev,files,profile_report):
    live=j(ev/"live.json")
    need((live["revision"],live["base_revision"],live["game"],live["release"])==(81703,81605,768999,"hold"),"scope")
    history(live["prior"])
    runs=live["trial"]
    need(set(runs)=={"public","fix","seed"},"test arms")
    p,f=runs["public"],runs["fix"]
    need(p["seed"]==f["seed"] and p["settings"]==f["settings"] and all(p["seed"][r]["count"]==11
         for r in ("Master","Caves")),"matched seed and config")
    need(p["roles"]["Client"]["chunks"]==f["roles"]["Client"]["chunks"],"matched transfer lengths")
    control=sha256(json.dumps(p["products"],sort_keys=True).encode()).hexdigest()
    need(control=="a9b7b5dd5bc7f15813c8ce97fa1e1b509e66e9f2260609b33ab42c4b63d2f874" and
         f["products"]==files and set(p["products"])==set(files),"workshop and tested files")
    need([live["baseline_workshop"][k]["manifest"] for k in ("client","server")]==
         ["349433257358759231","714005284678999405"],"workshop manifests")
    images={x["role"]:x["sha256"] for x in profile_report["roles"]}
    runtime=runs["seed"]["roles"]["Master"]["modules"]
    for name,g in runs.items():
        active=name!="seed"
        roles=g["roles"]
        need(set(roles)==({"Client","Master","Caves"} if active else {"Master","Caves"}) and
             g["loopback"] and g["firewall_rules_removed"]==(4 if active else 2),"isolated run")
        for role,r in roles.items():
            need(r["code"]==0 and r["forced"] is False and r["focus"]==0 and
                 r["vm_closes"]>=1 and r["ordered_shutdown"],"shutdown")
            m=r["modules"]
            client=role=="Client"
            exe="dontstarve_steam_x64.exe" if client else "dontstarve_dedicated_server_nullrenderer_x64.exe"
            need(m[exe]==images["client" if client else "host"],"game identity")
            need(all(m[k]==runtime[k] for k in ("lua51ds.dll","winmm.dll","injector.dll")),"runtime")
            if not active:
                need(not any(k.startswith("framelab") for k in m),"seed contamination")
                continue
            key="FrameLabClient/FrameLabClient.dll" if client else "FrameLab/FrameLabWorld.dll"
            need(m[key.split("/")[1].lower()]==g["products"][key],"loaded DLL")
            if client:
                need(m["dst_animation_tween.dll"]==p["roles"]["Client"]["modules"]["dst_animation_tween.dll"],
                     "workshop tween")
        if active:
            rev,cb,sb=(81605,11401,11102) if name=="public" else (81703,11500,11200)
            client=roles["Client"]
            check_client(client,rev,cb)
            for role in ("Master","Caves"):
                check_server(role,roles[role],client,rev,sb)
            path=ev/("scheduler-"+name+".json.gz")
            need(g["markers_match"] and sha(path)==g["trace_sha256"],"sample file")
            tr=scheduler.load(path)
            start=tr["origin_ms"]+1000*tr["starts"]["Client"]
            need(0<client["process_to_menu_ms"]==round(client["menu"]-start,3),"startup clock")
            info=scheduler.summary(tr,0.8,0.7)
            need(not tr["errors"] and info==g["scheduler"] and not info["common_cycle_plateaus"] and
                 set(info["roles"])==set(roles),"scheduler capture")
            for r in info["roles"].values():
                need(not any(r[k] for k in ("stationary_cycles","suspended_thread_samples",
                                            "wait_chain_cycles","blind_gaps")),"review scheduling")
            check_trip(g,tr,client)
            print(name,"ms", [x["ms"] for x in g["transfers"]], "FPS",client["fps"])


def check_bench(ev):
    evidence=j(ev/"benchmarks.json")
    need(evidence["revision"]==dict(p164=81605,p17=81702,final=81703),"benchmark revisions")
    for group,fixture in (("direct","measure_p17.c"),("extended","measure_p171.c")):
        data=evidence[group]
        need(sha(ROOT/"tools"/fixture)==data["fixture_sha256"] and len(data["total"])==1,"benchmark fixture")
        keys={f"build{i}" for i in range(5)}|{f"cell{i}" for i in range(3)}
        if group=="extended":
            keys|={"cell3","cell4"}|{f"call{i}" for i in range(5)}
        for name in evidence["revision"]:
            rows=data["raw"][name]
            need(len(rows)==9 and all(set(s)==keys and all(0<x<1e7 for x in s.values()) for s in rows)
                 and {k:round(median(row[k] for row in rows),3) for k in keys}==data["median"][name],"median")


def check(out,preview=False):
    ev=out/"04-核验"
    mods=out/"01-本地模组"
    archives=out/"03-压缩包"
    src=j(ev/"source-files.json")
    need(src==inventory(ROOT),"source tree / manifest")
    need(all(not k.lower().endswith((".dll",".exe",".log",".zip",".o",".obj",".pyc")) for k in src),"source archive")
    need("#define FL_REVISION 81703" in (ROOT/"core/runtime/revision.h").read_text("utf-8"),"revision")
    files=j(ev/"mod-files.json")
    need(inventory(mods)==files and len(files)==46,"mod files")
    need(j(ev/"packages.json")==inventory(archives) and len(inventory(archives))==3,"package digests")
    check_zip(archives/"FrameLab-P17.1-768999-仅源码.zip",j(ev/"candidate.json")["source_folder"],src)
    for name,version,dll,package in (
        ("FrameLabClient","1.15.0","FrameLabClient.dll","FrameLabClient-1.15.0-P17.1-768999.zip"),
        ("FrameLab","1.12.0","FrameLabWorld.dll","FrameLab-Server-1.12.0-P17.1-768999.zip")):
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
         o["syntax"]=="语法错误 0" and "Ran 12 tests" in o["lab_tools"] and o["lab_tools"].endswith("OK"),"offline")
    for role,count in (("client",958354),("server",1088300)):
        r=o["role"][role]
        need(r["kernel"]==count and "11232 cases, 0 differences" in r["physics"]
             and "10000 scalar differential queries, 0 discrepancies" in r["query"],"native")
    for k,t in o["compared_to_p164"].items():
        need(t and inventory(ROOT/k)==t,"baseline "+k)
    need(o["delay_fixture"]==sha(ROOT/"loading/tests/jump/checks.lua"),"delayed handoff fixture")
    for name in ("game","ds"):
        logs=o["synthetic"][name]
        need(all("jump "+v+" 150 checks" in logs[i] for i,v in enumerate(("on","off")))
             and "650000 cells" in logs[2],"jump fixture")
    for k,t in o["unchanged_from_p17"].items():
        need(t and inventory(ROOT/k)==t,"P17 "+k)
    need(o["matching_build_source_count"]==441 and all(p["packages"][k]["sha256"] in "\n".join(o["package_check"])
         for k in ("client","server")),"compiled source or checked package")
    check_bench(ev)
    check_live(ev,files,p)
    if not preview:
        cleanup=j(ev/"cleanup.json")
        need(all(cleanup[x] for x in ("scratch_removed","installed_markers_match","processes_closed",
             "firewall_removed","zero_focus")),"cleanup")
        need(cleanup["hardlinks"]==cleanup["reparse_points"]==0 and cleanup["base_matches"] and
             cleanup["revision"]==81703 and set(cleanup["groups"])=={"seed","public","fix"},"cleanup scope")
        sums=(out/"SHA256SUMS.txt").read_text("utf-8").splitlines()
        want=inventory(out)
        want.pop("SHA256SUMS.txt")
        need(sorted(sums)==sorted(v+"  "+k for k,v in want.items()),"delivery checksum")
    print("Verified",len(src),"source files,",len(files),"mod files, 3 archives.",
          "Preview only." if preview else "Cleanup verified.")
    print("HOLD - 20851.743 ms historical sample caught. Cause unresolved. No publication.")


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("delivery",type=Path)
    cli.add_argument("--before-cleanup",action="store_true",help="skip the final cleanup receipt and checksums")
    args=cli.parse_args()
    check(args.delivery.resolve(strict=True),args.before_cleanup)
