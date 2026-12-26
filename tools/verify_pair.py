"""Read-only checks for the archived same-world FrameLab audit. Python 3.10+."""
from pathlib import Path
import argparse
import hashlib
import json
import math
import re
ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument("folder",nargs="?",type=Path,default=Path(__file__).resolve().parent)
for item in ("p5","p61"):
    ap.add_argument("--"+item,type=Path,help="optional staged mods directory")
ap.add_argument("--pre-clean",action="store_true",help="during test collection only")
args=ap.parse_args()
ROOT = args.folder.resolve(strict=True)
def read(name):
    return json.loads((ROOT/name).read_text('utf-8-sig'))
def require(value, name):
    if not value:
        raise RuntimeError(name)
def close(a,b):
    return math.isclose(a,b,abs_tol=0.00001)
from analyze_scheduler import load as load_trace, summary as summarize
scheduler=read("scheduler-summary.json")
for key in ("seed","P5","trial80602","P61"):
    raw=load_trace(ROOT/("scheduler-"+key+".json.gz"))
    require(summarize(raw)==scheduler[key],key+" scheduler summary")
    if key!="seed":
        require(not scheduler[key]["common_cycle_plateaus"],key+" simultaneous cycle plateau")
    else:
        require(scheduler[key]["common_cycle_plateaus"],"generation control retained")
summary=read("metrics.json")
details=read("runtime-details.json")
packages=read("package-integrity.json")
origin=read("P5-test.json")
for name, cb, sb in (("P5",11300,11100),("P61",11300,11100)):
    d=read(name+"-test.json")
    path=getattr(args,name.lower())
    if path:
        rows={f.relative_to(path).as_posix():hashlib.sha256(f.read_bytes()).hexdigest()
              for f in path.rglob("*") if f.is_file()}
        require(rows==d['runtime_files'],name+" package")
    ph=read(name+"-server.json")
    c=read(name+"-client.json")
    m=d['measurements']
    require(len(d["save_hashes"])>=16 and origin["save_hashes"]==d["save_hashes"]==ph["frozen_inputs"],"save identity")
    require(ph['modoverrides_sha256']==read("P5-server.json")['modoverrides_sha256'],"shard configs")
    require(d['config']==origin['config'] and d['client']['build']==cb and d['client']['game']==768736,"version and options")
    require(d['firewall']=='removed' and set(d['exit'])=={'Client','Master','Caves'},"session")
    require(d['panel'][-1]=='PANEL true true',"panel")
    for role,state in d['exit'].items():
        require(not state['forced'] and state['code']==state['focus']==0,role+" exit")
        libs=d['modules'][role]
        require(all(x['isolated'] for x in libs.values()),"isolated libraries")
        which="client" if role=='Client' else "server"
        dll=packages['dll'][name][which]
        require(dll['sha']==libs[dll['name'].lower()]['sha'],"actual DLL")
        for leaf in ["injector.dll","lua51ds.dll"]+(["dst_animation_tween.dll"] if which=="client" else []):
            require(libs[leaf]==origin['modules'][role][leaf],leaf)
    tick={}
    for group in d["raw_ticks"].values():
        for row in group:
            key,*parts=row.split()
            r=dict(v.split("=",1) for v in parts)
            require(int(r["build"])==sb and r["physics"]==r["skip"]==r["delta"]=="0" and r["players"]==r["runtime"]=="1","tick")
            tick[key]=r
    require(len(tick)==6,"three tick windows")
    samples=d["samples"]
    require([s["dest"] for s in samples]==["forest","cave","forest"],"visits")
    for i,s in enumerate(samples,1):
        a,b=tick["A"+str(i)],tick["B"+str(i)]
        require(s["ticks"]>0 and s["frames"]>0 and s["duration"]>0 and s["server_elapsed_ms"]>0,"sample window")
        require(s["ticks"]==int(b["tick"])-int(a["tick"]),"tick difference")
        require(close(s["server_elapsed_ms"],float(b["ms"])-float(a["ms"])),"tick interval")
        require(s["success"]==i-1 and s["fallback"]==s["physics"]==s["skip"]==s['disabled']==0 and s['ready'],"transfer")
        require(s["build"]==cb and s["health"]=="ok" and s["owner"]=="r3","client active")
        require(s["r3"]==3 and s["joint"] and min(s['elements'],s['tween'],s['saved'])>0,"R3 and tween")
        if name in ("P5","P61"):
            r=s["modules"]
            require(r["native"]==13 and r["loading"]==6 and r['sites']==s['sites'] and r["transfer"]==r['bind']==1,"module count")
    hud=d['hud_ms']
    moves=d['migration_ms']
    expected={"pair":ph['timing']['total_s'],"join":(hud[0]-d['connect_ms'])/1000,
              "cave":(hud[1]-moves[0])/1000,"return":(hud[2]-moves[1])/1000}
    for k,n,t in [('fps','frames','duration'),('tps','ticks','server_elapsed_ms')]:
        expected[k]=1000*sum(row[n] for row in samples)/sum(row[t] for row in samples)
    require(abs(m["menu"]-c['menu'][0])<.1,"menu observation")
    require(all(close(m[k],v) and v>0 for k,v in expected.items()),"recomputed metrics")
    require(m==summary['measured'][name],"metrics table")
    for shard in ["Master","Caves"]:
        obj=ph[shard]
        require(close(obj['done'][0]-obj['load'][0],obj['backend_s']),"backend")
        require(close(obj['topology'][0]-obj['done'][0],obj['backend_end_to_topology_start_s']),"world")
        require(len(obj["lua"])==len(obj["lua_ok"])==len(obj["lua_durations"])==2,"VMs")
        require(all(close(end-start,total) for start,end,total in zip(obj["lua"],obj["lua_ok"],obj["lua_durations"])),"Lua")
    gap=ph["timing"]["actual"]+ph['Caves']['dial'][0]-ph['Master']['listen'][0]
    require(close(gap,ph['first_dial_minus_listen_s']),"dial alignment")
    cache=details[name]['ram_first_assets']
    require(cache['live']==cache['pre_errors']==cache['decode_errors']==0,"retired animation buffers")
    require(details[name]["temporary"]["bytes"]==details[name]["temporary"]["blocks"]==0,"retired texture pool")
    require(details[name]['cache']['errors']==details[name]['ram_first_assets']['mismatch']==0,"cache")
    if name=="P61":
        require(packages['P61_runtime_hashes']==d['runtime_files'] and packages["rebuilt_identical"],"rebuild")
        require(details[name]["revision"]==80603,"P61 revision")
        require(all(records and set(records)=={80603} for records in details[name]['runtime_revisions'].values()),"loaded P61 revisions")
        phases=details[name]["jump_phases"]
        require([r["target"] for r in phases]==["cave","forest"],"phase coverage")
        require(all(all(math.isfinite(v) and v>=0 for k,v in row.items() if k!="target") for row in phases),"phase values")
    print(name," ".join("%s=%.4f"%(k,v) for k,v in m.items()))
    net=read("connection-phases.json")[name]
    require(all(len(net[x]['handshake'])==1 for x in ('join','cave','return')),"three handshakes")
    for k in ("join","cave","return"):
        r=net[k]
        if r["resume"] and r["notification"]:
            require(close(r['notification'][0]-r['resume'][0],r['resume_to_notification']),"resume markers")
for a,b in (("P5","P61"),):
    for key,ref in summary['measured'][a].items():
        delta=summary["measured"][b][key]-ref
        obs=summary[b+"_vs_"+a][key]
        require(close(delta,obs["delta"]) and abs(100*delta/ref-obs["percent"])<.001,key)
q=read("isolation.json")
roles=[s["session"] for s in q["sessions"]]
require(all(roles.count(r)==1 for r in ["seed","P5","P61","trial80602"]),"measured sessions")
require(set(roles)<= {"seed","P5","P61","trial80602"} and q["postcheck"]["sessions"]==len(roles),"disclosed sessions")
trial=read('trial-80602-test.json')
require(trial['config']==origin['config'] and trial['save_hashes']==origin['save_hashes'],"trial inputs")
require(read('trial-80602-details.json')['runtime']['revision']==80602,"pilot revision")
require(trial['runtime_files']!=packages['P61_runtime_hashes'],"pilot kept separate")
own=read("lifecycle.json")
require(own['P61']['handoffs']==1 and own['P61']['next_vm']['stale']==0,"preserved animation window")
require(own['trial80602']['next_vm']['stale']>0 and own['trial80602']['resumes']==1,"superseded memory regression")
for version in ('P5','P61','trial80602'):
    require(all(r['disconnects']==r['reconnects']==0 for r in own[version]['processes'].values()),"connection")
    require(all(r['wait_ms']==0 for r in own[version]['early_script_adoptions']),"early script wait")
require(all(not e["forced"] and not e["focus"] and e["code"]==0 for s in q["sessions"] for e in s["processes"].values()),"process cleanup")
require(all(s['status']=="removed" and s["loopback"]=="127.0.0.1" for s in q["sessions"]),"firewall")
require(all(v==0 for k,v in q['postcheck'].items() if k.startswith("remaining_")),"postcheck")
seed,=[x for x in q['sessions'] if x['session']=='seed']
require(set(seed["processes"])=={"Master","Caves"},"seed")
if not args.pre_clean:
    clean=read("cleanup.json")
    require(clean["removed"] and not clean["remaining_firewall_rules"] and not clean["remaining_test_processes"],"scratch cleanup")
manifest=ROOT/'SHA256SUMS.txt'
if manifest.is_file():
    paths=[]
    for line in manifest.read_text("utf-8").splitlines():
        digest,file=line.split("  ",1)
        p=(ROOT/file).resolve()
        require(p.parent==ROOT and hashlib.sha256(p.read_bytes()).hexdigest()==digest,file)
        paths.append(file)
    require(len(set(paths))==len(paths) and {p.name for p in ROOT.iterdir() if p.is_file() and p!=manifest}==set(paths),"manifest completeness")
    print(len(paths),"archived files verified")
print("PASS identical inputs, measured visits, timing and physics", "(pre-clean)" if args.pre_clean else "and cleanup")
