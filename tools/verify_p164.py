"""Offline file and evidence checks for P16.4. No game launch or writes."""
import argparse, hashlib, json, zipfile
from pathlib import Path

def require(ok, message):
    if not ok: raise ValueError(message)
def digest(data): return hashlib.sha256(data).hexdigest()
def tree(root):
    require(root.is_dir(),str(root))
    values={}
    for p in root.rglob("*"):
        require(p.resolve()==p and not (getattr(p.lstat(),"st_file_attributes",0)&1024),str(p))
        if p.is_file():values[p.relative_to(root).as_posix()]=digest(p.read_bytes())
    return values
def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("delivery",type=Path)
    ap.add_argument("--source",type=Path)
    args=ap.parse_args()
    base=args.delivery.resolve()
    proof=base/"04-核验"
    def load(file):return json.loads((proof/file).read_text(encoding="utf-8"))
    src=load("source-files.json")
    mods=load("mod-files.json")
    packs=load("packages.json")
    require(tree(base/"01-本地模组")==mods,"installed package mismatch")
    require(set(packs)=={"FrameLabClient","FrameLab","source"} and len(mods)==46,"manifest mismatch")
    require(not any(p.lower().endswith((".dll",".exe",".log",".zip",".dmp",".pyc")) for p in src),"source-only content")
    if args.source:require(tree(args.source.resolve())==src,"source manifest")
    for role,package in packs.items():
        expected=src if role=="source" else {p.split("/",1)[1]:h for p,h in mods.items() if p.startswith(role+"/")}
        if role!="source":require(len(expected)==23 and sum(p.endswith(".dll") for p in expected)==1,"DLL count")
        require(len(expected)==package["count"],"count")
        p=base/"03-压缩包"/package["filename"]
        require(digest(p.read_bytes())==package["sha256"],"archive checksum")
        pref=package["prefix"]+"/"
        with zipfile.ZipFile(p) as z:
            require(len(z.namelist())==len(expected) and set(z.namelist())=={pref+k for k in expected},"archive members")
            for key,h in expected.items():require(digest(z.read(pref+key))==h,key)
    changes=load("changes-from-81604.json")
    require(changes["baseline"]==81604 and changes["candidate"]==81605 and not changes["deleted"],"history")
    require(not any(k.startswith(("core/physics/","profiles/")) for k in changes["changed"]+changes["new"]),"physics/profile changes")
    offline=load("offline.json")
    require(offline["ctest"]=={"passed":29,"total":29} and offline["checks"] and not any(offline["checks"].values()),"offline checks")
    for rev,flag in [("81604",1),("81605",0)]:
        for role in ("client","server"):
            case=offline["owner"][rev][role]
            require(case==dict(foreign_changed=flag,early_changed=flag,same_owner=1,reopened=1),"owner regression")
    diagnosis=load("diagnosis.json")
    require(diagnosis["historical_caves"]["field"]=="xoffset" and len(diagnosis["historical_caves"]["frames"])==18,"old crash")
    require(len(diagnosis["current_master"]["frames"])==10 and diagnosis["current_master"]["frame_current"]=="0x11dffe","new crash")
    require(diagnosis["current_master"]["loaded"]["framelabworld.dll"]==mods["FrameLab/FrameLabWorld.dll"],"incident binary")
    live=load("live.json")["runs"]
    require(set(live)=={"vanilla","onlyjit","baseline","candidate","recheck"},"all trials, including failure")
    for tag,r in live.items():
        require(r["firewall"]=="removed" and r["marker_ok"],tag)
        if tag!="vanilla":require(r["seed"]==live["onlyjit"]["seed"] and len(r["seed"])==2,"save mismatch")
        for side,row in r["exit"].items():
            expected=4294967295 if (tag,side)==("candidate","Master") else 0
            require(not row["forced"] and not row["focus"] and row["code"]==expected,"exit "+tag)
        if tag=="candidate":continue
        for side in ("Master","Caves"):
            m=r["modules"][side]
            require(("framelabworld.dll" in m)==(tag in ("baseline","recheck")),"server identity")
            require(("lua51ds.dll" in m)==(tag!="vanilla"),"VM comparison")
    retry=live["recheck"]
    for who,dll in [("Master","FrameLab/FrameLabWorld.dll"),("Caves","FrameLab/FrameLabWorld.dll"),("Client","FrameLabClient/FrameLabClient.dll")]:
        require(retry["modules"][who][dll.split("/")[-1].lower()]==mods[dll],who)
    for who in ["Master","Caves"]:
        lines=retry["samples"][who]
        require(any("users=1" in s for s in lines) and all(all(k in s for k in ("game=768999","rev=81605","native=true","skip=0","phy=0","disabled=0","health=ok")) for s in lines),"server "+who)
    lines="\n".join(retry["samples"]["Client"])
    require("PASS trip" in lines and lines.count("joint=true")>=3 and lines.count("controls=passed")>=7,"client trip")
    require("dst_animation_tween.dll" in retry["modules"]["Client"],"animation tween")
    manifest=base/"SHA256SUMS.txt"
    if manifest.exists():
        expected={t[66:]:t[:64] for t in manifest.read_text(encoding="utf8").splitlines() if t}
        files=tree(base)
        del files[manifest.name]
        require(files==expected,"delivery tree mismatch")
        require(load("cleanup.json")["removed"],"scratch not removed")
    print("PASS P16.4 file integrity, regression evidence, both crash records and retry")
    print("C1.14.1 / S1.11.2 |",len(src),"source files |",len(mods),"runtime files")
    print("Local only. The two native incidents remain unattributed.")
if __name__=="__main__":main()
