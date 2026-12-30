"""Check an installed converter's PRG on both PAL VIC-II models in VICE 3.10."""

import argparse
import itertools
import json
import re
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

from PIL import Image, ImageChops


def verify(vice, folder, model):
    layout = json.loads((folder / "layout.json").read_text())
    with TemporaryDirectory() as work:
        root = Path(work)
        # Both IRQs use the same return. Skip the line-zero IRQ each time.
        address = (folder / "picture_complete.txt").read_text().strip()
        commands = [f"break exec ${address}"]
        for i in range(12):
            commands.extend(["g", "g", f'screenshot "frame{i}.bmp" 0'])
        (root / "check.mon").write_text("\n".join(commands + ["quit", ""]))
        with (root / "log").open("w") as log:
            result = subprocess.run(
                [
                    vice,
                    "-default",
                    "+saveres",
                    "-console",
                    "-warp",
                    "+sound",
                    "-model",
                    model,
                    "-VICIIborders",
                    "1",
                    "-initbreak",
                    "reset",
                    "-moncommands",
                    "check.mon",
                    "-monlog",
                    "-monlogname",
                    "trace",
                    "-limitcycles",
                    "24000000",
                    "-autostartprgmode",
                    "1",
                    "-autostart",
                    str(folder.resolve() / "picture.prg"),
                ],
                cwd=work,
                stdout=log,
                stderr=subprocess.STDOUT,
                timeout=60,
                check=False,
            )
        trace = (root / "trace").read_text(errors="replace")
        if result.returncode or not (root / "frame11.bmp").exists():
            raise RuntimeError(
                trace[-500:] + (root / "log").read_text(errors="replace")[-600:]
            )
        cycles = [
            int(x) for x in re.findall(rf"(?im)^\.C:{address} .*? (\d+)\s*$", trace)
        ][1::2]
        assert len(cycles) == 12 and all(
            b - a == 312 * 63 for a, b in itertools.pairwise(cycles)
        ), cycles
        for i in range(12):
            with (
                Image.open(root / f"frame{i}.bmp") as screen,
                Image.open(folder / ("ab"[i % 2] + ".png")) as field,
            ):
                left = 168 if layout["surround"] == "black" else 176
                viewport = (left, 40, left + 192, 240)
                actual = screen.crop(viewport)
                if layout["surround"] != "grey":
                    # VIC palette index zero is black. Inspect the complete
                    # captured frame outside the picture on every field.
                    screen.paste(0, viewport)
                    if screen.getbbox():
                        raise AssertionError(
                            (model, folder, i, "surround", screen.getbbox())
                        )
                if actual.tobytes() != field.tobytes():
                    raise AssertionError(
                        (
                            model,
                            folder,
                            i,
                            ImageChops.difference(actual, field).getbbox(),
                        )
                    )
        print(model, folder, "12 alternating fields and PAL cadence verified")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vice", default="x64sc")
    parser.add_argument("folders", nargs="+", type=Path)
    args = parser.parse_args()
    for folder in args.folders:
        for model in ("c64", "c64c"):
            verify(args.vice, folder, model)
