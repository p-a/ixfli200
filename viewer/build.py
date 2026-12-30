"""Reassemble the loader and four PAL templates. Only this tool needs Dropkick."""

import json
import re
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

SOURCE = Path(__file__).resolve().parent
sys.path.insert(0, str(SOURCE.parent / "src"))
from ixfli200.memory import page
from ixfli200.program import VIEWER, control, slots, variant


def raster(full):
    # Both fields execute the same instructions at different addresses.
    # Label each adjustable LDX/STX pair so the assembler locates its operands.
    lines = ["raster_a:"]
    changes = slots(0)
    for y in range(1, 200):
        if y % 2:
            reg, value = control(y + 1, full) or (0xD024, 0)
            if y + 1 in changes:
                lines.append(f"slot_{y + 1}:")
                reg = 0xD025
            lines.extend(["nop", f"ldx #{value}"])
        else:
            lines.append(f"stx ${reg:04x}")
        lines.extend(
            [
                f"lda #{16 * page(y, full) + 8}",
                "sta $d018",
                f"lda #{56 + y % 8}",
                "sta $d011",
            ]
        )
    return "\n".join(lines + ["jmp finish", ""])


def rebuild(assembler):
    def assemble(name, source):
        asm = work / (name + ".asm")
        prg = work / (name + ".prg")
        asm.write_text(source)
        subprocess.run(
            [assembler, asm, "-o", prg, "-symbolfiledir", work],
            cwd=work,
            check=True,
            stdout=subprocess.DEVNULL,
        )
        return prg.read_bytes()

    files = {}
    manifest = {}
    with TemporaryDirectory() as tmp:
        work = Path(tmp)
        loader = assemble("loader", (SOURCE / "loader.asm").read_text())
        assert loader[:2] == b"\x01\x08" and loader[-2:] == bytes(2)
        files["loader.prg"] = loader
        for black in (False, True):
            for full in (False, True):
                name = variant(black, full)
                source = (
                    f".const full={int(full)}\n.const black={int(black)}\n"
                    ".const raster_b=$1000\n"
                    + (SOURCE / "main.asm").read_text()
                    + raster(full)
                )
                prg = assemble(name, source)
                assert prg[:2] == b"\x00\x90" and len(prg) <= 4098
                files[name + ".bin"] = prg[2:]
                symbols = (work / (name + ".sym")).read_text()
                addresses = {
                    k: int(v, 16)
                    for k, v in re.findall(r"\.label (\w+)=\$([\da-fA-F]+)", symbols)
                }
                labels = (
                    "sprite_positions",
                    "sprite_msb",
                    "sprite_underlays",
                    "sprite_expanded",
                    "inks",
                    "raster_a",
                    "picture_complete",
                )
                offsets = {key: addresses[key] - 0x9000 for key in labels}
                offsets["slots"] = [
                    addresses[f"slot_{y}"] - addresses["raster_a"] for y in slots(0)
                ]
                manifest[name] = offsets
    VIEWER.mkdir(exist_ok=True)
    for name, data in files.items():
        (VIEWER / name).write_bytes(data)
    (VIEWER / "offsets.json").write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    rebuild(sys.argv[1] if len(sys.argv) > 1 else "dropkick")
