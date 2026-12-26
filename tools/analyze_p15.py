"""Derive timing slices entirely offline. Event polling and QPC have separate origins.
Run with python -B tools/analyze_p15.py <records>. Durations are in milliseconds.
"""
from pathlib import Path
from statistics import median
import json
import sys


def gaps(names, points, scale=1000):
    if len(points)!=len(names)+1 or any(a>b for a,b in zip(points,points[1:])):
        raise ValueError("timing sequence")
    return {k: round((b-a)*scale, 4) for k,a,b in zip(names,points,points[1:])}


def compute(folder):
    def read(name):
        return json.loads((folder/name).read_text("utf-8-sig"))

    def measure(v):
        raw=read(v+"-test.json")
        c=read(v+"-client.json")
        s=read(v+"-server.json")
        elapsed=s["timing"]
        m=s["Master"]
        master=elapsed["origin_s"][0]
        actual=elapsed["total_s"]
        main=gaps(["controller","before_lua","lua1","between_lua","lua2","prefabs",
                   "backend","restoration","to_ready","confirmation"],
                  [0,master]+[master+i for i in [m["lua"][0],m["lua_ok"][0],m["lua"][1],
                   m["lua_ok"][1],m["load"][0],m["done"][0],m["listen"][0],m["ready"][0]]]+[actual])
        mobile=gaps(["request_to_lobby","lobby_to_spawn_request","spawn_request_to_hud"],
                    [raw["connect_ms"],c["LOBBY_ms"][0],c["SPAWN9_ms"][0],raw["hud_ms"][0]],1)
        client=gaps(["join_to_lua2","lua2","to_backend","backend","backend_to_lobby","lobby_to_hud"],
                    [c["join"][0],c["lua"][1],c["lua_ok"][1],c["load"][0],c["done"][0],
                    c["lobby"][0],c["hud"][0]])
        batch=raw["batch_rows"]
        summary={}
        for key in ["first","mid","endpart","us","cycles","cycle1","cycle2","cycle3","pf"]:
            series=sorted(b[key] for b in batch)
            summary[key]=dict(median=round(median(series),4), p95=series[(95*len(series)-1)//100],
                              max=series[-1],sum=round(sum(series),4))
        slower=max(batch,key=lambda b:b["us"])
        return dict(master_ms=main,join_qpc_ms=mobile,join_log_ms=client,query=summary,
                    heap_gain_KiB=round(median(b["heap1"]-b["heap0"] for b in batch),3),
                    median_cycles_per_us=round(median(b["cycles"]/b["us"] for b in batch),2),
                    peak_id=slower["i"],peak_cycles_per_us=round(slower["cycles"]/slower["us"],2),
                    retries=len(s["Caves"]["retry"]),first_dial_ms=round(s["first_dial_minus_listen_s"]*1000,4))
    def startup(v):
        measured=read("boot.json")[v]
        server=read(v+"-server.json")
        client=read(v+"-client.json")
        result={}
        for shard in ("Master","Caves"):
            r=measured[shard]["prefab"]
            x=server[shard]
            rounds=[]
            for i,one in enumerate(r):
                rounds.append(dict(stage=one["stage"],
                    lua_before_fl_ms=round(1000*(x["fl"][i]-x["lua"][i]),4),
                    lua_after_fl_ms=round(1000*(x["lua_ok"][i]-x["fl"][i]),4),
                    special_body_ms=round(one["special"]-one["special_read"]-one["special_register"],4),
                    dependency_root=one["slow"]))
            result[shard]=dict(rounds=rounds,
                sum_ms={k:round(sum(a[k] for a in r),4) for k in ("load","body","register","total","elapsed","special")},
                max_ms={k:max(a[k] for a in r) for k in ("file_max","load_max","reg_max")})
        result["client_lua2_ms"]={"to_fl":round(1000*(client["fl"][1]-client["lua"][1]),4),
                                 "after_fl":round(1000*(client["lua_ok"][1]-client["fl"][1]),4)}
        return result

    def tail(v):
        # CPU cycles are not a measure of descheduled time. Expose both
        # quantities for the SAME slow batch, instead of adding maxima.
        samples=read(v+"-test.json")["batch_rows"]
        peak=max(samples,key=lambda row:row["us"])
        result={}
        for label,t,c in [("entire","us","cycles"),("first","first","cycle1"),
                          ("mid","mid","cycle2"),("end","endpart","cycle3")]:
            typical=median(r[t] for r in samples)
            cycles=median(r[c] for r in samples)
            result[label]=dict(peak_us=peak[t],median_us=round(typical,4),
                wall_factor=round(peak[t]/typical,5),cycle_factor=round(peak[c]/cycles,5),
                median_cycles_per_us=round(median(r[c]/r[t] for r in samples),3),
                peak_cycles_per_us=round(peak[c]/peak[t],3))
        return result

    def pressure(v):
        rows=read(v+"-test.json")["batch_rows"]
        paths={}
        for field,cycles,start,stop in (
            ("one","cycleone","sw0","swone"), ("two","cycletwo","swone","sw1"),
            ("first","cycle1","sw0","sw1"), ("mid","cycle2","sw1","sw2"),
            ("endpart","cycle3","sw2","sw3"), ("us","cycles","sw0","sw3")
        ):
            slow=max(rows,key=lambda r:r[field])
            quiet=[r for r in rows if r[stop]==r[start]]
            switched=[r for r in rows if r[stop]>r[start]]
            def stats(samples):
                if not samples:
                    return {"n":0}
                us=sorted(r[field] for r in samples)
                return dict(n=len(samples),median_us=round(median(us),4),
                            p95_us=us[(95*len(us)-1)//100],max_us=us[-1],
                            median_cycles=median(s[cycles] for s in samples))
            paths[field]=dict(all=stats(rows),quiet=stats(quiet),switched=stats(switched),
                peak_batch=slow["i"],peak_switches=slow[stop]-slow[start],
                switches=sum(r[stop]-r[start] for r in rows))
        return paths
    def lua_start(v):
        trace=read(v+"-lua.json")
        result={}
        for role,values in trace.items():
            rows=values["marks"]
            def select(label):
                return [(t,c) for key,t,c in rows if key==label]
            result[role]=[]
            for b,f,d in zip(select("begin"),select("fl"),select("done"),strict=True):
                if not (b[0]<=f[0]<=d[0] and b[1]<=f[1]<=d[1]):
                    raise ValueError("unexpected early loader ordering")
                # The engine log marks are polled. Cycle counts come from
                # the created main thread, not from a Lua function timer.
                result[role].append(dict(
                    before_modmain_ms=round((f[0]-b[0])*1000,4),
                    after_modmain_ms=round((d[0]-f[0])*1000,4),
                    before_cycles=f[1]-b[1],after_cycles=d[1]-f[1]))
        return result
    out={k:dict(measure(k),startup=startup(k),tail=tail(k),pressure=pressure(k),lua_start=lua_start(k)) for k in ["P14","P15"]}
    out["change_ms"]={part:{k:round(out["P15"][part][k]-x,4) for k,x in out["P14"][part].items()}
                      for part in ["master_ms","join_qpc_ms","join_log_ms"]}
    return out


if __name__=="__main__":
    print(json.dumps(compute(Path(sys.argv[1])),indent=2))
