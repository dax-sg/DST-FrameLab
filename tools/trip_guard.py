"""Reduce the P17 isolated Win64 lab output to non-identifying evidence.
Requires the private controller's process exits and module inventory. A local
copy of these logs alone cannot establish that any executable exited safely.
"""
from pathlib import Path
import argparse
import hashlib
import json
import re

CLIENT="Client"
SHARDS=("Master","Caves")
STAMP=re.compile(r"^\[\d+:\d\d:\d\d\]:\s?(.*)$")
COMPONENTS="true/true/true/true/true/true/true/true/string/string/false/1/true/true"


def need(ok,why):
    if not ok:raise ValueError(str(why))


def j(f):
    return json.loads(f.read_text("utf-8-sig"))


def lines(text):
    return [m[1].strip() for r in text.splitlines() if (m:=STAMP.fullmatch(r))
            and not m[1].lstrip().startswith("RemoteCommandInput:")]


def exit_proof(role, text, status):
    need(status["code"]==0 and status["forced"] is False and status["focus"]==0,
         role+" process termination/focus")
    log=lines(text)
    need(log and log[-1]=="Shutting down" and log.count("Shutting down")==1,role+" final shutdown")
    close=[i for i,x in enumerate(log) if re.fullmatch(r"lua_close took [0-9.]+ seconds",x)]
    done=[i for i,x in enumerate(log) if x=="CurlRequestManager::ClientThread::Main() complete"]
    need(close and done and close[-1]<done[-1]<len(log)-1,role+" teardown order")
    need(not re.search(r"LUA ERROR|MOD ERROR:|Error loading mod!|ACCESS_VIOLATION|EXCEPTION_[A-Z]+|0xc0000409|Lua stack traceback|Server failed to start!",text,re.I),
         role+" runtime error")
    if role!=CLIENT:
        shutdown=[i for i,x in enumerate(log) if re.fullmatch(r"c_shutdown\s+false",x)]
        need(len(shutdown)==1 and shutdown[-1]<close[-1],role+" shutdown command")
        need(any(re.fullmatch(r"\[FL8_READY\]\s+true\s+true\s+\d+\s+(function|nil)",x) for x in log),role+" paired entrance")
    else:
        need(any(x=="[FL8] PASS trip" for x in log[:close[-1]]),"client round trip before teardown")
    return dict(**status,vm_closes=len(close),ordered_shutdown=True)


def metrics(line):
    return dict(re.findall(r"(\w+)=([^\s]+)",line))


def component_proof(text,active):
    logs=lines(text)
    matches=[x.split(None,1)[-1] for x in logs if x.startswith("[FL17_COMP]")]
    need(matches==[COMPONENTS],"unexpected component behaviour")
    names=["actioncomponents","inherentactions","inherentsceneaction","inherentscenealtaction",
           "modactioncomponentsDontStarveLuaJit2"]
    if active:names.append("modactioncomponentsFrameLab")
    warns=[x for x in logs if x.startswith('[Net] duplicate lua network variable "')]
    variables=re.findall(r'duplicate lua network variable "(.+?)" in entity',"\n".join(warns))
    need(len(variables)==len(warns)==301*len(names) and
         all(variables.count(k)==301 for k in names),"unexpected network declarations")
    need(all("scripts/entityscript.lua" in w for w in warns),"warning outside stock AddNetwork")
    need(not any("[string " in x and x not in warns for x in logs),"unclassified Lua diagnostics")
    return dict(result=matches[0],repeated_network_warnings=len(variables),
                declarations_per_field=301,fields=len(names))


def timings(client, master, caves):
    """QPC milliseconds (same machine). Durations are a different result from functional status."""
    events=lines(client)
    def matches(pattern,items):
        return [m.groups() for text in items if (m:=re.fullmatch(pattern,text))]
    menu=matches(r"\[FL8\] MENU ms=(\d+\.\d+)(?: .*)?",events)
    hud=matches(r"\[FL8\] HUD (\d+) ms=(\d+\.\d+)",events)
    need(len(menu)==1 and [n for n,_ in hud]==["1","2","3"],"incomplete/duplicate visit clocks")
    move=[]
    for log in (master,caves):
        stamps=matches(r"\[FL8_MOVE\]\s+true\s+(\d+\.\d+)",lines(log))
        need(len(stamps)==1,"missing/duplicate migration clock")
        move.append(float(stamps[0][0]))
    stamps=[float(menu[0][0]),*(float(t) for _,t in hud)]
    need(0<=stamps[0]<stamps[1]<move[0]<stamps[2]<move[1]<stamps[3]<float("inf"),
         "event clocks do not describe a round trip")
    phases=[]
    for text in events:
        if re.match(r"^\[FastJump\]\s+P6 target=",text):
            data=metrics(text)
            dest=data.pop("target")
            need(all(k in data for k in ("connect","read","validate","init")),"missing phase")
            row={k:float(v) for k,v in data.items()}
            need(all(0<=v<float("inf") for v in row.values()),"invalid phase")
            phases.append(dict(dest=dest,ms=row))
    need([p["dest"] for p in phases]==["cave","forest"],"jump phase order")
    times=[round(t-s,3) for s,t in zip([stamps[0],*move],stamps[1:])]
    need(all(max(p["ms"].values())<=dt+1 for p,dt in zip(phases,times[1:])),"phase exceeds full jump")
    return dict(menu_to_hud_ms=times[0],down_ms=times[1],back_ms=times[2],phases=phases,
                event_clock_ms=[stamps[0],stamps[1],move[0],stamps[2],move[1],stamps[3]])


def check(run, packages=None):
    active=bool(packages)
    names=list(SHARDS)+([CLIENT] if active else [])
    status=j(run/"exit.json")
    need(set(status)==set(names),"process set")
    need(j(run/"firewall.json")["status"]=="removed","temporary firewall cleanup")
    records={}
    for name in names:
        text=(run/(name+".txt")).read_text("utf-8",errors="replace")
        row=exit_proof(name,text,status[name])
        modules=j(run/(name+"-modules.json"))
        need(all(k in modules for k in ("lua51ds.dll","winmm.dll","injector.dll")),name+" prerequisite")
        row["modules"]=modules
        if active:
            wanted="FrameLabClient/FrameLabClient.dll" if name==CLIENT else "FrameLab/FrameLabWorld.dll"
            need(modules.get(wanted.split("/")[1].lower())==packages[wanted],name+" package mismatch")
        else:
            need("framelabworld.dll" not in modules and "framelabclient.dll" not in modules,"control contamination")
        if name!=CLIENT:
            row["components"]=component_proof(text,active)
            if active:
                samples=[metrics(x) for x in lines(text) if x.startswith("[FL17] ")]
                required=dict(native="true",rev="81704",game="768999",build="11200",skip="0",
                              phy="0",disabled="0",health="ok",join="true",saves="ready",ai="true",brain="true")
                need(len(samples)>=3 and all(required.items()<=t.items() for t in samples),name+" health")
                need(any(t["users"]=="1" for t in samples),name+" no player")
                row["samples"]=samples
        else:
            events=lines(text)
            need("dst_animation_tween.dll" in modules,"tween missing")
            data=[metrics(x) for x in events if x.startswith("[FL8] SAMPLE ")]
            need([s["dest"] for s in data]==["forest","cave","forest"],"visits")
            for n,s in enumerate(data):
                need(s["joint"]=="true" and int(s["tween"])>0 and int(s["saved"])>0
                     and s["build"]=="11500" and s["health"]=="ok" and s["ready"]=="true"
                     and s["owner"]=="r3" and s["success"]==str(n) and s["fallback"]=="0"
                     and s["skip"]==s["physics"]==s["disabled"]=="0","client state")
            row["samples"]=data
            row["timing"]=timings(text,*[(run/(shard+".txt")).read_text(encoding="utf-8-sig",errors="replace") for shard in SHARDS])
            row["panels"]=sum(x.startswith("[FL8] PANEL pages=7 ") and "controls=passed" in x for x in events)
            row["pauses"]=sum(x.startswith("[FL8] PAUSE n=") and "rebuilt=passed" in x for x in events)
            need(row["panels"]>=4 and row["pauses"]==3,"status controls")
        records[name]=row
    return records


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("--hashes",type=Path,help="omit for a LuaJIT2-only run")
    a=p.parse_args()
    print(json.dumps(check(a.run,j(a.hashes) if a.hashes else None),indent=2))
