"""Recompute aggregate memory windows only, without reading any process."""
from pathlib import Path
import json, statistics

MIB=1<<20

def compute_windows(path, version):
    def load(suffix):
        return json.loads((Path(path)/(version+"-"+suffix+".json")).read_text("utf-8-sig"))
    samples=load("memory")["Client"]
    probes=load("regions")
    marks=probes["markers"]
    owners=probes["owners"]
    sizes=probes["scans"]
    if len(sizes)<20 or any(len(row)!=64 for row in sizes):
        raise ValueError("Missing private charge samples")
    if any(a[0]>=b[0] or a[4]>b[4] for a,b in zip(sizes,sizes[1:])):
        raise ValueError("Invalid monotonic high-water mark")
    if [(r["segment"],r["step"]) for r in owners]!=[(s,i)for s in [1,2,3]for i in range(5)]:
        raise ValueError("Missing owner data")
    def view(a,b):
        rows=[r for r in samples if a<=r[0]<b]
        if not rows: raise ValueError("Missing samples")
        high=max(rows,key=lambda r:r[3])
        return dict(n=len(rows),sample_peak_MiB=round(high[3]/MIB,3),
                    median_MiB=round(statistics.median(r[3] for r in rows)/MIB,3),
                    last_MiB=round(rows[-1][3]/MIB,3),peak_at_s=high[0],
                    peak_WS_MiB=round(max(r[1] for r in rows)/MIB,3))
    def nearest(t):
        r=min(sizes,key=lambda row:abs(t-row[0]))
        return dict(t=r[0],cost_ms=r[1],charge_MiB=round(r[2]/MIB,3),
                    charge_after_MiB=round(r[3]/MIB,3),watermark_MiB=round(r[4]/MIB,3),
                    private_buckets_MiB=[round(r[k]/MIB,3)for k in range(10,58,4)],
                    mapped_MiB=round(r[58]/MIB,3), image_MiB=round(r[62]/MIB,3))
    bands={}
    for name,n in (("ground",1),("cave",2),("return",3)):
        a,b=marks["HUD"][n-1],marks["END"][n-1]
        rows=[r for r in owners if r["segment"]==n]
        bands[name]=dict(**view(a,b),start_s=a,stop_s=b,
                    r3_max_MiB=round(max(r["r3"]for r in rows)/MIB,3),
                    r3_first_bytes=rows[0]["r3"],r3_last_bytes=rows[-1]["r3"],
                    lua_first_MiB=round(rows[0]["lua_kib"]/1024,3),
                    lua_last_MiB=round(rows[-1]["lua_kib"]/1024,3),
                    anim_bytes=max(r["anim"]for r in rows),zip_bytes=max(r["zip"]for r in rows),
                    pools_bytes=max(r["pools"]for r in rows),physics_bytes=max(r["physics"]for r in rows),
                    first=nearest(a),last=nearest(b))
    ret=marks["HUD"][2]
    post=view(ret,float("inf"))
    peak=max(r[4] for r in sizes)
    t=next(r[0] for r in sizes if r[4]==peak)
    return dict(hud=bands,from_return=post,return_transit=view(marks["END"][1],ret),
                observed_high_water_MiB=round(peak/MIB,3),first_observed_s=t,first_observed_after_HUD3_s=round(t-ret,5),
                sampled_peak=nearest(post["peak_at_s"]),first_watermark=nearest(t),final_scan=nearest(sizes[-1][0]),
                region_scans=len(sizes),median_region_scan_ms=round(statistics.median(r[1] for r in sizes),3))

if __name__=="__main__":
    import sys
    print(json.dumps({v:compute_windows(sys.argv[1],v) for v in ["P11","P12"]},indent=2))
