"""Offline P14 / P15 acceptance, no network, process launch, game or writes."""
from pathlib import Path
import argparse, hashlib, json, zipfile
from analyze_p15 import compute

def need(ok, message):
    if not ok:
        raise ValueError(message)

def digest(data):
    return hashlib.sha256(data).hexdigest()

def files(path):
    return {f.relative_to(path).as_posix():digest(f.read_bytes()) for f in path.rglob("*") if f.is_file()}

def verify(folder, source, baseline):
    def read(key):
        return json.loads((folder/(key+".json")).read_text("utf-8-sig"))
    out=folder.parent
    mods=out/"01-本地模组"
    snapshots={"P14":files(baseline),"P15":files(mods)}
    src=files(source)
    need(snapshots["P15"]==read("mod-files") and src==read("source-files"),"source/runtime hashes")
    clean=read("rebuild")
    need(clean["clean_builds_match"] and all(src.get(k)==v for k,v in clean["sources"].items()),"rebuild")
    need(len(snapshots["P15"])==len(snapshots["P14"])==46,"runtime manifest")
    for k in ("FrameLab","FrameLabClient"):
        need(len(list((mods/k).rglob("*.dll")))==1,"one DLL per role")
    pack=read("packages")
    need(sorted(p["role"] for p in pack)==["client","server","source"],"package set")
    for p in pack:
        f=out/"03-压缩包"/p["file"]
        need(digest(f.read_bytes())==p["sha256"] and f.stat().st_size==p["size"],"zip digest")
        ref=src if p["role"]=="source" else files(mods/("FrameLab" if p["role"]=="server" else "FrameLabClient"))
        with zipfile.ZipFile(f) as z:
            need(len(ref)==len(z.infolist())==p["files"] and z.testzip() is None,"zip size or CRC")
            need({n.filename:digest(z.read(n)) for n in z.infolist()}==
                 {p["prefix"]+"/"+key:h for key,h in ref.items()},"zip manifest")
    ref=read("P14-test")
    need(len(ref["save_hashes"])==22 and digest((folder/"隔离用探针.lua.txt").read_bytes())==ref["config"]["probe"],"fixture")
    stamps=set()
    for label,rev in (("P14",81402),("P15",81501)):
        t=read(label+"-test")
        s=read(label+"-server")
        need(t["runtime_files"]==snapshots[label] and t["config"]==ref["config"],"configuration")
        need(s["frozen_inputs"]==t["save_hashes"]==ref["save_hashes"],"save inputs")
        need(s["pair_s"]==t["measurements"]["pair"] and len(s["Caves"]["dial"])==1 and not s["Caves"]["retry"],"shard link")
        need(t["firewall"]=="removed" and len(t["exit"])==3 and
             all(not (x["code"] or x["focus"] or x["forced"]) for x in t["exit"].values()),"isolation")
        need(t["client"]["game"]==768736 and t["menu_tween_active"],"game profile")
        for role in ("Master","Caves","Client"):
            images=t["modules"][role]
            binary="FrameLabClient/FrameLabClient.dll" if role=="Client" else "FrameLab/FrameLabWorld.dll"
            need(images[binary.split("/")[-1].lower()]["sha"]==snapshots[label][binary],"runtime DLL")
            need(all(u["isolated"] and (n.startswith("framelab") or u["sha"]==ref["modules"][role][n]["sha"])
                     for n,u in images.items()) and set(images)==set(ref["modules"][role]),"module set")
            need(t["resources"][role] and all(r["revision"]==rev and r["abi"]==1 for r in t["resources"][role]),"revision")
            if role!="Client":
                need(len(s[role]["account"])==7 and s[role]["account"][-1]["stage"]=="Post","scope")
                pack=s[role]["resident"][0]
                need(pack["decoded"]==51595838 and pack["retained"]==10602441 and pack["sources"]==4120,"script set")
                if rev in (81402,81501):
                    need(pack["pages_returned_bytes"]==40992768,"script handoff")
            if role=="Client":
                continue  # the two full scans run only on idle shards
            mem=read(label+"-"+role+"-partition")
            need(len(mem["large"])==2 and mem["large"][1][5]>=mem["large"][0][5]>0 and
                 all(row[5]>=max(row[3],row[4]) for row in mem["large"]),"process high water")
        need([r["dest"] for r in t["samples"]]==["forest","cave","forest"],"trip")
        for i,r in enumerate(t["samples"]):
            need(not (r["skip"] or r["physics"] or r["disabled"] or r["fallback"]) and
                 r["owner"]=="r3" and r["joint"] and r["tween"]>0 and r["success"]==i and r["health"]=="ok","client check")
        for who in ("Master","Caves"):
            extra=t["steady"][who]
            need(len(extra)==1,"one sustained sample on "+who)
            e=extra[0]
            need(e["calls"]==e["ticks"]*64==480*64 and e["hits"]==e["calls"]*576 and e["bad"]==0,"sustained correctness")
            need(e["native"]+e["replay"]==e["calls"] and 0<e["p50"]<=e["p95"]<=e["p99"]<=e["max"],"sustained counts")
        heavy=t["dense_server"][0]
        need(heavy["valid"] and not (heavy["skip"] or heavy["physics"] or heavy["bad"]) and
             heavy["sum"]==3317760 and len(t["batch_rows"])==heavy["batches"]==90,"pressure")
        for i,b in enumerate(t["batch_rows"],1):
            stamps.add(b["order"])
            need((b["i"],b["calls"],b["engine"],b["replay"],b["hits"])==(i,64,2,62,36864)
                 and not (b["diff"] or b["change"] or b["limit"]) and b["us"]>0,"query parity")
        need(abs(sum(r["us"] for r in t["batch_rows"])/1000-heavy["busy"])<0.02,"pressure timing")
        need(t["timing_clock"]==["true"] and t["profiling_closed"]==["1"],"test thread profiling scope")
        need(s["modoverrides_sha256"]==read("P14-server")["modoverrides_sha256"],"shard options")
        for who in ["Master","Caves"]:
            need(s[who]["name_index"]==["stock","deferred"],"VM handoff")
            need(len(read("slices")[label]["lua_start"][who])==2,"both Lua startup windows")
        for b in t["batch_rows"]:
            need(0<=b["sw0"]<=b["swone"]<=b["sw1"]<=b["sw2"]<=b["sw3"],"switch sequence")
            need(b["cycleone"]+b["cycletwo"]==b["cycle1"] and
                 b["cycle1"]+b["cycle2"]+b["cycle3"]==b["cycles"],"thread cycles")
            need(abs(b["one"]+b["two"]-b["first"])<0.004 and
                 abs(b["first"]+b["mid"]+b["endpart"]-b["us"])<0.005,"QPC identity")
    need(len(stamps)==1 and compute(folder)==read("slices"),"order and timing reconstruction")
    need(read("cleanup")["removed"] and read("isolation")["remaining_processes"]==0
         and read("isolation")["remaining_rules"]==0,"test cleanup")
    need(read("isolation")["formal_monitored_paths_unchanged"] and
         not read("isolation")["remaining_app_filters"],"isolation boundary")
    need(read("isolation")["sessions"]==3,"seed and two comparison runs")
    focused=read("native-pair")
    need(focused["repeat_objects"][1]==clean["repeat_sha"],"query object identity")
    need(focused["validator_objects"][1]==clean["validator_sha"],"validator identity")
    need(clean["counts"]==[28,28],"two clean test builds")
    soak=read("soak")
    a=soak["meta"]
    need((a["repeat"],a["validator"])==(clean["repeat_sha"],clean["validator_sha"]),"soak production modules")
    need(a["queries"]==a["frames"]*64==67108864 and a["transfers"]==len(soak["samples"])==1024 and
         a["items"]==a["queries"]*576 and a["checked_full_outputs"]==a["transfers"]*64,"synthetic coverage")
    need(all(s["block"]==i and s["layout"]==i%2 for i,s in enumerate(soak["samples"])),"soak samples")
    layout=read("layout")
    need(layout["files"]==343 and layout["changed"]==205 and layout["fields"]==744843 and
         layout["layout_sha"]==clean["layout_sha"] and layout["vm"]==a["vm"]==focused["vm"] and
         layout["scripts"]==read("boot-paths")["input_sha"],"layout and VM identities")
    need(read("client-index")["counts"]==[7] and
         all(s["indexed"]==7 for roles in read("script-handoff").values() for s in roles.values()),"index handoff")
    for mode,series in focused["measurements"].items():
        need(len(series["ns"])==24 and series["wins"]==sum(b<a for a,b in series["ns"]),"pair "+mode)
    need(read("boot-paths")["input_sha"]==read("preflight")["programs"][0]["scripts_sha256"],"archive identity")
    print("PASS P14 -> P15 | same 22 inputs and configuration | two trips | 90 x 64 x 576 per build | 480 extra ticks per shard | soak + hashes + cleanup")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("records",type=Path)
    p.add_argument("--source",type=Path,default=Path(__file__).resolve().parents[1])
    p.add_argument("--baseline",type=Path,required=True)
    a=p.parse_args()
    verify(a.records,a.source,a.baseline)
