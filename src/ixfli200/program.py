"""Patch the bundled PAL viewer and pack a standalone BASIC PRG."""

import json
from pathlib import Path

from .pack import pack

VIEWER = Path(__file__).resolve().parent / "viewer"


def variant(black, full):
    colour = "black" if black else "grey"
    return colour + ("_full" if full else "_paired")


def control(y, full=False):
    # The bank switch and four sprite retriggers take priority over inks.
    if y == 104:
        return 0xDD02, 2
    if y % 2 == 0 and 4 <= y % 42 <= 18 and y < 168:
        return 0xD001 + y % 42 - 4, 47 - full + 42 * (y // 42 + 1)
    return None


def slots(f):
    available = [y for y in range(2, 200, 2) if not control(y)]
    return {y: (i * 3 + 5 * f + 2) % 10 for i, y in enumerate(available)}


def raster(template, offsets, f, inks, full):
    code = bytearray(template)
    schedule = slots(f)
    for y in range(1, 200):
        changed = [r for r in range(10) if inks[y][r] != inks[y - 1][r]]
        if changed:
            if len(changed) != 1 or y not in schedule:
                raise ValueError(f"Impossible sprite palette change on row {y}")
            if full:
                schedule[y] = changed[0]
            elif schedule[y] != changed[0]:
                raise ValueError(f"Unexpected Quiet register on row {y}")
    # Each LDX #ink precedes STX $D025 by one raster line. Only the immediate
    # value and the low byte of the register address vary by picture.
    for (y, index), offset in zip(schedule.items(), offsets, strict=True):
        if (
            code[offset : offset + 3] != b"\xea\xa2\x00"
            or code[offset + 13 : offset + 16] != b"\x8e\x25\xd0"
        ):
            raise ValueError(f"Invalid viewer slot on row {y}")
        code[offset + 2] = inks[y][index]
        code[offset + 14] = 0x25 + index
    return code


def build(out, fields, palettes, preset, mode, mask=8, wide=8):
    # The split sprite must mask the very first scanline even in Quiet.
    split = mode == "black"
    full = split or preset == "loud"
    positions = [152 + 24 * i for i in range(8)]
    expanded = 0
    underlays = 0xFF
    if split:
        positions = [120] + [144 + 24 * i for i in range(1, 8)]
        expanded = 1
    elif mode == "black-7plus1":
        positions[wide] = positions[min(mask, wide)]
        positions[mask] = 104
        expanded = (1 << mask) | (1 << wide)
        underlays ^= 1 << mask
    msb = sum(1 << i for i, x in enumerate(positions) if x >= 256)
    ram = bytearray(fields[0] + fields[1])
    # At line 248 switch to pointers in the hidden bitmap columns.
    for off in (0, 32768):
        ram[off + 0x63F8 : off + 0x6400] = bytes([0xFD]) * 8
    name = variant(mode != "grey", full)
    offsets = json.loads((VIEWER / "offsets.json").read_text())[name]
    player = bytearray((VIEWER / (name + ".bin")).read_bytes())
    loader = (VIEWER / "loader.prg").read_bytes()
    # Each sprite setup is two LDA immediate / STA absolute pairs.
    for i, x in enumerate(positions):
        player[offsets["sprite_positions"] + 10 * i + 1] = x & 255
    player[offsets["sprite_msb"] + 1] = msb
    player[offsets["sprite_underlays"] + 1] = underlays
    player[offsets["sprite_expanded"] + 1] = expanded
    pos = offsets["inks"]
    player[pos : pos + 20] = palettes[0][0] + palettes[1][0]
    start = offsets["raster_a"]
    for f, address in enumerate((0x9000 + start, 0x1000)):
        code = raster(player[start:], offsets["slots"], f, palettes[f], full)
        ram[address : address + len(code)] = code
    ram[0x9000 : 0x9000 + start] = player[:start]
    address = 0x9000 + offsets["picture_complete"]
    (out / "picture_complete.txt").write_text(f"{address:04x}\n")
    # Stage low memory in the unused tails of the upper screen pages.
    for i in range(14):
        dst = 0x42C0 + (i % 8) * 1024 + (i // 8) * 32768
        assert not any(ram[dst : dst + 256])
        ram[dst : dst + 256] = ram[(i + 2) * 256 : (i + 3) * 256]
    stream = pack(ram[0x1000:0xFC40])
    end = 0x801 + len(loader) - 2 + len(stream)
    assert end < 0xD000 and not any(ram[0xFC40:])
    (out / "picture.prg").write_bytes(loader[:-2] + end.to_bytes(2, "little") + stream)
