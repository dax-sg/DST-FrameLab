"""Run build.ps1 against a verified ASCII-path mirror. Standard Windows Python 3.10+."""
from pathlib import Path
import argparse, hashlib, os, shutil, subprocess, sys

def require(ok, why):
    if not ok:raise SystemExit(str(why))

def sync(base, destination):
    base=base.resolve(strict=True)
    dest=destination.absolute()
    require(str(dest).isascii() and dest==dest.resolve(), "Use a plain ASCII working directory")
    require(dest!=base and base not in dest.parents and dest not in base.parents, "Use a separate build root")
    files={}
    for item in ("build.ps1","CMakeLists.txt","client","server","core","loading","profiles","tools"):
        src=base/item
        for f in ([src] if src.is_file() else src.rglob("*")):
            require(f.resolve()==f and not f.lstat().st_file_attributes&0x400, f)
            key=f.relative_to(base)
            if not f.is_file() or "__pycache__" in key.parts or f.suffix==".pyc":continue
            files[key]=hashlib.sha256(f.read_bytes()).digest()
    manifest=hashlib.sha256("\n".join(sorted(k.as_posix() for k in files)).encode()).hexdigest()
    tag=dest/".framelab-source"
    if not dest.exists():dest.mkdir(parents=True)
    marker=str(base)+"\n"+manifest
    if not any(dest.iterdir()):tag.write_text(marker,encoding="utf-8")
    require(tag.is_file() and tag.resolve()==tag and tag.read_text(encoding="utf-8")==marker,
            "Unowned directory or changed file set. Choose a new --work directory.")
    mirror=dest/"src"
    for folder in (dest,mirror,dest/"build"):
        require(folder.resolve()==folder,"Unexpected redirect")
    if mirror.exists():
        for f in mirror.rglob("*"):
            require(f.resolve()==f and not f.lstat().st_file_attributes&0x400 and
                    (f.is_dir() or (f.relative_to(mirror) in files and f.stat().st_nlink==1)),f)
    updated=0
    for key,digest in files.items():
        dst=mirror/key
        require(dst.resolve()==dst and mirror in dst.parents,dst)
        if not dst.exists() or hashlib.sha256(dst.read_bytes()).digest()!=digest:
            dst.parent.mkdir(parents=True,exist_ok=True)
            data=(base/key).read_bytes()
            require(hashlib.sha256(data).digest()==digest,"Source changed while copying")
            dst.write_bytes(data)
            require(hashlib.sha256(dst.read_bytes()).digest()==digest,dst)
            updated+=1
    print("FrameLab verified",len(files),"updated",updated,flush=True)
    return mirror

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--work",type=Path,required=True)
    p.add_argument("--tests",action="store_true")
    p.add_argument("--sync-only",action="store_true")
    a=p.parse_args()
    mirror=sync(Path(__file__).resolve().parents[1],a.work)
    if not a.sync_only:
        shell=os.environ.get("FL_PWSH") or shutil.which("pwsh.exe") or str(Path(os.environ["SystemRoot"])/"System32/WindowsPowerShell/v1.0/powershell.exe")
        cmd=[shell,"-NoProfile","-NonInteractive","-File",str(mirror/"build.ps1"),
             "-BuildDir",str(mirror.parent/"build")]
        if a.tests:cmd.append("-RunTests")
        sys.exit(subprocess.call(cmd))
