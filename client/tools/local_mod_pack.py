"""Compatibility entry point. See BUILD.md in the repository root."""
from pathlib import Path
import argparse
import subprocess
import sys


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", action="store_true", help="Accepted for older callers. Always builds.")
    parser.add_argument("--runtime-only", action="store_true", help="Runtime packaging is the default.")
    parser.add_argument("--zig")
    parser.add_argument("--verify", action="store_true")
    parser.add_argument("--run-tests", action="store_true")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    cmd = [sys.executable, "-B", str(root / "build.py"), "--target", "client"]
    if args.zig:
        cmd.extend(["--zig", args.zig])
    if args.verify:
        cmd.append("--verify")
    if args.run_tests:
        cmd.append("--run-tests")
    subprocess.run(cmd, cwd=root, check=True)
