"""Build in a disposable Linux directory so the course evidence stays untouched."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true", help="run kernel and desktop checks")
    args = parser.parse_args()
    root = Path(__file__).resolve().parent
    if sys.platform == "win32":
        return subprocess.call(["wsl.exe", "-d", "Ubuntu", "--exec", "python3", "-B",
                                "run.py", *sys.argv[1:]], cwd=root)
    for tool in ("cmake", "make", "aarch64-linux-gnu-gcc", "qemu-system-aarch64"):
        if not shutil.which(tool):
            raise SystemExit("Missing dependency: " + tool)
    with tempfile.TemporaryDirectory(prefix="minieuler-") as tmp:
        for name in ("desktop", "lab10", "tools"):
            shutil.copytree(root / name, Path(tmp) / name,
                            ignore=shutil.ignore_patterns("__pycache__", "node_modules"))
        def run(*cmd):
            subprocess.run(cmd, cwd=tmp, check=True)
        if args.check:
            run(sys.executable, "-B", "lab10/tests/check.py")
        run("cmake", "-S", "lab10/src", "-B", "out/desktop", "-DDESKTOP=ON",
            "-DCONTROL=OFF", "-DKERNEL_TESTS=OFF")
        run("cmake", "--build", "out/desktop", "--parallel", "6")
        if args.check:
            run(sys.executable, "-B", "desktop/check_sync.py")
        else:
            run(sys.executable, "-B", "desktop/server.py")


if __name__ == "__main__":
    sys.exit(main())
