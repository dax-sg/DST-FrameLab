"""Recompute the 768736 V8 P4/P5 paired local report with optional package verification."""
import argparse
import hashlib
import json
from pathlib import Path

def check(cond,label):
    if not cond:raise ValueError(label)

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("report",type=Path)
    ap.add_argument("--baseline",type=Path,help="V8 P4 mods folder (optional)")
    ap.add_argument("--mods",type=Path,help="V8 P5 mods folder (optional)")
    ap.add_argument("--phases",type=Path,help="server-phases.json containing the matching shard runs")
    args=ap.parse_args()
    doc=json.loads(args.report.read_text("utf-8-sig"))
    x,y=doc["p4"],doc["p5"]
    check(x["config"]==y["config"],"different options or probe")
    check(x["save_hashes"] and x["save_hashes"]==y["save_hashes"],"different starting saves")
    for variant,client,server in (("p4",11300,11100),("p5",11300,11100)):
        data=doc[variant]
        check(data["client"]["build"]==client and data["firewall"]=="removed","build or cleanup")
        check(all(e["code"]==0 and not e["forced"] and not e["focus"] for e in data["exit"].values()),"exit/focus")
        for role in ("Client","Master","Caves"):
            mods=data["modules"][role]
            check(all(entry["isolated"] for entry in mods.values()),"unverified module path")
            for name in ("lua51ds.dll","injector.dll")+(("dst_animation_tween.dll",) if role=="Client" else ()):
                check(mods[name]==x["modules"][role][name],name)
            directory=args.mods if variant=="p5" else args.baseline
            if directory:
                root=directory/("FrameLabClient" if role=="Client" else "FrameLab")
                files=list(root.rglob("*.dll"))
                check(len(files)==1 and hashlib.sha256(files[0].read_bytes()).hexdigest()==mods[files[0].name.lower()]["sha"],role)
        a,b,c=data["hud_ms"]
        d,e=data["migration_ms"]
        timings={"join":(a-data["connect_ms"])/1000,"cave":(b-d)/1000,"return":(c-e)/1000}
        ticks={}
        for group in data["raw_ticks"].values():
            for row in group:
                key,*fields=row.split()
                rec=dict(pair.split("=",1) for pair in fields)
                check(int(rec["build"])==server and rec["physics"]==rec["skip"]=="0","server physics")
                check(rec["players"]==rec["runtime"]=="1" and rec["delta"]=="0","server state")
                ticks[key]=rec
        samples=data["samples"]
        check([r["dest"] for r in samples]==["forest","cave","forest"],"visits")
        for i,r in enumerate(samples,1):
            start,end=ticks["A"+str(i)],ticks["B"+str(i)]
            check(int(end["tick"])-int(start["tick"])==r["ticks"],"tick difference")
            check(abs(float(end["ms"])-float(start["ms"])-r["server_elapsed_ms"])<0.002,"tick clock")
            check(r["success"]==i-1 and r["fallback"]==r["skip"]==r["physics"]==0,"transfer")
            check(r["r3"]==3 and r["joint"] and r["tween"]>0 and r["elements"]>0 and r["saved"]>0,"render")
            m=r["modules"]
            check(m["sites"]==r["sites"] and m["transfer"]==m["bind"]==1,"dispatch")
        for key,count,ms in (("fps","frames","duration"),("tps","ticks","server_elapsed_ms")):
            timings[key]=1000*sum(r[count] for r in samples)/sum(r[ms] for r in samples)
        check(all(abs(t-data["measurements"][k])<0.00001 and t>0 for k,t in timings.items()),"timing mismatch")
        print(variant, {k:round(t,4) for k,t in timings.items()})
    required={"menu","pair","join","cave","return","fps","tps"}
    check(required==set(doc["P5_minus_P4"]),"missing metric")
    for v in (x,y):
        check(v["measurements"]["pair"]>0 and v["measurements"]["menu"]>0,"startup")
        check(v["client"]["workers"]==2 and v["client"]["ram_mb"]==256,"preload options")
        check(v["modules"]["Master"]["framelabworld.dll"]==v["modules"]["Caves"]["framelabworld.dll"],"shard identity")
    check(x["modules"]["Client"]==y["modules"]["Client"],"client image or dependencies changed")
    check(x["modules"]["Master"]["framelabworld.dll"]!=y["modules"]["Master"]["framelabworld.dll"],"same server")
    changed={k for k in set(x["runtime_files"])|set(y["runtime_files"]) if x["runtime_files"].get(k)!=y["runtime_files"].get(k)}
    check(changed=={"FrameLab/FrameLabWorld.dll","FrameLab/framelab_runtime.lua","FrameLab/framelab_population.lua"},"unexpected file changes")
    for parent,variant in [(args.baseline,x),(args.mods,y)]:
        if parent:
            actual={p.relative_to(parent).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in parent.rglob("*") if p.is_file()}
            check(actual==variant["runtime_files"],"not the tested mod set")
    for k,t in doc["P5_minus_P4"].items():
        check(abs(y["measurements"][k]-x["measurements"][k]-t)<0.00001,"delta "+k)
    if args.phases:
        phase=json.loads(args.phases.read_text("utf-8-sig"))
        for name,side in (("P4",x),("P5",y)):
            run=phase[name]
            ground,cave=run["Master"],run["Caves"]
            timing=run["timing"]
            u,v=timing["origin_s"]
            check(abs((v-u)-timing["actual"])<0.00002,"clock alignment")
            check(run["server_module"]==side["modules"]["Master"]["framelabworld.dll"],"server identity")
            check(run["modoverrides_sha256"]==phase["P4"]["modoverrides_sha256"],"server options")
            check(0<=u<=v and all(proc["code"]==0 and not proc["forced"] and not proc["focus"]
                  for proc in run["shutdown"].values()),"process state")
            t=max(u+ground["ready"][0],v+cave["ready"][0])
            check(-.001<=timing["total_s"]-t<.25 and run["pair_s"]==timing["total_s"],"pair clock")
            check(timing["mode"]=="sync" and timing["target"]==0 and
                  run["pair_s"]==side["measurements"]["pair"],"paired default starts")
            check(run["frozen_inputs"]==side["save_hashes"],"pair source files")
            gap=timing["actual"]+cave["dial"][0]-ground["listen"][0]
            check(abs(gap-run["first_dial_minus_listen_s"])<.00001,"first dial")
            retry=cave.get("retry",[])
            check(len(cave["dial"])==1+len(retry),"dial count")
            check([round(b-a,4) for a,b in zip(retry,cave["dial"][1:])]==run["retry_intervals_s"],"retry")
            print(name,"ready",run["pair_s"],"first dial minus listen",round(gap,4),"retries",len(retry))
            for who in ("Master","Caves"):
                stats=run[who]
                check(stats["name_index"]==(["stock","stock"] if name=="P4" else ["stock","deferred"]),"name policy")
                check(len(stats["lua"])==len(stats["lua_ok"])==len(stats["lua_durations"])==2,"two Lua phases")
                for begin,end,dt in zip(stats["lua"],stats["lua_ok"],stats["lua_durations"]):
                    check(end>begin and abs(end-begin-dt)<0.00002,"Lua span")
                check(abs(sum(stats["lua_durations"])-stats["lua_to_success_s"])<0.00002,"Lua total")
                duration=stats["topology"][0]-stats["done"][0]
                check(duration>0 and abs(duration-stats["backend_end_to_topology_start_s"])<0.00002,"restore span")
                check(abs(stats["done"][0]-stats["load"][0]-stats["backend_s"])<0.00002,"backend")
                check(stats["scope"]["release_errors"]==0 and stats["scope"]["timing"]==0,"scope")
                check(stats["scope"]==phase["P4"][who]["scope"],"different startup counters")
                check(stats["reconstruction"]==phase["P4"][who]["reconstruction"],"graph or prefab mismatch")
                if name=="P5":
                    check(len(stats["handoff"])==1 and stats["lua"][1]<=stats["handoff"][0]<=stats["lua_ok"][1],"handoff timing")
                    pop=stats["entities"][0]
                    check(pop["rows"]>0 and pop["lists"]>0 and pop["boundary"]=="post","population")
                    check(len(stats["link"])==1,"shard startup event")
            if name=="P5":
                link=cave["link"][0]
                check(link["caves"] in ("tick","post") and 0<=link["wait_ms"]<2400,"rendezvous")
                check(ground["link"][0]["master"]=="tick","Master update")
                check(gap>=0 and len(retry)==0,"early connection")
    print("PASS: identical save and mod settings, two complete trips and verified timings")

if __name__=="__main__":
    main()
