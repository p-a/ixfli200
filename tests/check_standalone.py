"""Extract and exercise an IXFLI-200 standalone archive on its target platform."""

import argparse
import os
import shutil
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]


def verify(archive, modes):
    with TemporaryDirectory() as tmp:
        work = Path(tmp)
        install = work / "standalone ü"
        shutil.unpack_archive(archive, install)
        exe = install / ("ixfli200.exe" if os.name == "nt" else "ixfli200")
        env = os.environ.copy()
        env["PATH"] = ""
        for key in ("PYTHONHOME", "PYTHONPATH", "VIRTUAL_ENV"):
            env.pop(key, None)
        for mode in modes:
            output = work / mode
            subprocess.run(
                [
                    exe,
                    ROOT / "examples/sources/prism.png",
                    "-p",
                    "all",
                    "--surround",
                    mode,
                    "--output-dir",
                    output,
                ],
                cwd=work,
                env=env,
                check=True,
            )
            for preset in ("quiet", "loud"):
                folder = output / "prism" / preset
                prg = (folder / "picture.prg").read_bytes()
                if not prg.startswith(b"\x01\x08") or len(prg) < 10000:
                    raise ValueError(f"Invalid PRG for {mode} {preset}")
                for preview in ("a.png", "b.png", "average.png"):
                    if (
                        not (folder / preview)
                        .read_bytes()
                        .startswith(b"\x89PNG\r\n\x1a\n")
                    ):
                        raise ValueError(f"Invalid {preview} for {mode} {preset}")
                print(f"Passed {mode} {preset}", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--all-modes", action="store_true")
    args = parser.parse_args()
    verify(
        args.archive, ["black", "grey", "black-7plus1"] if args.all_modes else ["black"]
    )
