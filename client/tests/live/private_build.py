"""Build modified rendering probes in a private copy of the integrated tree."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import zipfile


def private_client(client, prefix):
    root = client.parent
    if client.name != "client" or not (root / "build.ps1").is_file():
        raise ValueError("Pass the client folder of the integrated FrameLab source")
    work = Path(tempfile.mkdtemp(prefix=prefix))
    for folder in ("client", "server", "loading", "core", "profiles", "tools"):
        shutil.copytree(root / folder, work / folder, ignore=shutil.ignore_patterns(
            "out", "release", "build", "*.dll", "*.zip", "*.exe", "*.pdb", "__pycache__"))
    for path in root.iterdir():
        if path.is_file() and path.suffix.lower() in {".ps1", ".txt", ".md", ".cmake", ".cmd"}:
            shutil.copyfile(path, work / path.name)
    return work / "client"


def package(client, zig, output):
    root = client.parent
    subprocess.run(["cmake", "-DFL_WRITE=ON", "-P", "tools/compose.cmake"], cwd=root,check=True)
    shell = shutil.which("pwsh.exe") or "powershell.exe"
    zig = str(Path(shutil.which(zig) or zig).resolve(strict=True))
    subprocess.run([shell, "-NoProfile", "-File", str(root / "build.ps1"),
                    "-Zig", zig, "-BuildDir", str(root / "out")], cwd=root, check=True)
    mod = root / "out/stage/mods/FrameLabClient"
    if not (mod / "FrameLabClient.dll").is_file():
        raise FileNotFoundError(mod)
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(mod.rglob("*")):
            if path.is_file():
                archive.write(path, path.relative_to(mod.parent))
