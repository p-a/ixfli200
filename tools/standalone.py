"""Build one self-contained IXFLI-200 executable for the selected platform."""

import argparse
import os
import platform
import shutil
import subprocess
import sys
import sysconfig
from importlib.metadata import distribution
from pathlib import Path
from tempfile import TemporaryDirectory

import PyInstaller.__main__

ROOT = Path(__file__).resolve().parents[1]
PACKAGE = ROOT / "src" / "ixfli200"
WINDOWS = sys.platform == "win32"


def notices(bundle):
    folder = bundle / "licenses"
    folder.mkdir()
    shutil.copyfile(ROOT / "LICENSE", folder / "IXFLI-200.txt")
    python = Path(sysconfig.get_path("stdlib")) / "LICENSE.txt"
    if not python.is_file():
        python = Path(sys.base_prefix) / "LICENSE.txt"
    shutil.copyfile(python, folder / "Python.txt")
    for package, filename in (("Pillow", "LICENSE"), ("PyInstaller", "COPYING.txt")):
        files = distribution(package).files
        license_file = next(f for f in files if f.name == filename)
        shutil.copyfile(license_file.locate(), folder / f"{package}.txt")


def compile_fitter(work, arch):
    source = ROOT / "native" / "fit.cpp"
    target = work / ("fit.exe" if WINDOWS else "fit")
    compiler = os.environ.get("CXX", "cl" if WINDOWS else "c++")
    if Path(compiler).stem.lower() == "cl":
        args = ["/nologo", "/O2", "/EHsc", "/std:c++17", "/MT", source, f"/Fe{target}"]
    else:
        args = ["-O3", "-std=c++17", source, "-o", target]
        if sys.platform == "darwin":
            args.extend(["-arch", arch])
        elif WINDOWS:
            args.append("-static")
    subprocess.run([compiler, *args], cwd=work, check=True)
    return target


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fitter", type=Path, help="Prebuilt native fit executable")
    machine = platform.machine().lower()
    arch = {"amd64": "x86_64", "aarch64": "arm64"}.get(machine, machine)
    if sys.platform == "darwin":
        parser.add_argument("--arch", choices=("arm64", "x86_64"), default=arch)
    options = parser.parse_args()
    arch = getattr(options, "arch", arch)
    system = {"darwin": "macos", "win32": "windows", "linux": "linux"}[sys.platform]
    target = ROOT / "dist" / "standalone" / f"ixfli200-{system}-{arch}"
    target.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory() as tmp:
        work = Path(tmp)
        bundle = work / "bundle"
        fitter = (
            options.fitter.resolve() if options.fitter else compile_fitter(work, arch)
        )
        if fitter.name != ("fit.exe" if WINDOWS else "fit") or not fitter.is_file():
            parser.error("Expected a native fit executable (fit.exe on Windows)")
        args = [
            "--clean",
            "--noconfirm",
            "--onefile",
            "--noupx",
            "--name",
            "ixfli200",
            "--paths",
            str(PACKAGE.parent),
            "--distpath",
            str(bundle),
            "--workpath",
            str(work / "work"),
            "--specpath",
            str(work),
            "--exclude-module",
            "tkinter",
            "--add-data",
            f"{PACKAGE / 'data'}:ixfli200/data",
            "--add-data",
            f"{PACKAGE / 'viewer'}:ixfli200/viewer",
            "--add-binary",
            f"{fitter}:ixfli200/bin",
        ]
        if sys.platform == "darwin":
            args.extend(["--target-arch", arch])
        PyInstaller.__main__.run([*args, str(PACKAGE / "__main__.py")])
        notices(bundle)
        archive = shutil.make_archive(
            str(target), "zip" if WINDOWS else "gztar", bundle
        )
        print(f"Built {archive}")


if __name__ == "__main__":
    main()
