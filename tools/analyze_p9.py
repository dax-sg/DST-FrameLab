"""Derive timing slices entirely offline. Event polling and QPC have separate origins.
Run with python -B tools/analyze_p9.py <records>. Durations are in milliseconds.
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
    out={k:measure(k) for k in ["P8","P9"]}
    out["change_ms"]={part:{k:round(out["P9"][part][k]-x,4) for k,x in out["P8"][part].items()}
                      for part in ["master_ms","join_qpc_ms","join_log_ms"]}
    return out


if __name__=="__main__":
    print(json.dumps(compute(Path(sys.argv[1])),indent=2))
