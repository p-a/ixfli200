"""Exercise the split mask, sprite selectors and hires overlay in both presets."""

from random import Random
from pathlib import Path
from PIL import Image
from ixfli200.memory import init, sprite, bitmap, screen
from ixfli200.program import build
from ixfli200.convert import PAL

rng = Random(100)
for preset in ("loud", "quiet"):
    out = Path("build/pattern") / preset
    out.mkdir(parents=True, exist_ok=True)
    full = True
    (out / "layout.json").write_text('{"surround":"black"}')
    fields = []
    inks = []
    for phase in "ab":
        m = init(full, True)
        p = bytes([1, 2, 0, 4, 5, 6, 7, 8, 9, 10])
        used = set()
        frame = bytearray()
        for y in range(200):
            if preset == "loud" or y % 2 == 0:
                samples = [2] * 6 + [rng.randrange(4) for _ in range(90)]
            for x in range(24):
                addr = sprite(m, y, x, full)
                assert addr not in used
                used.add(addr)
                m[addr] = sum(samples[x * 4 + j] << (6 - 2 * j) for j in range(4))
            for x in range(24):
                m[bitmap(y, x, True)] = bits = rng.randrange(256)
                m[screen(y, x, full, True)] = 0xDE
                for i in range(8):
                    j = x * 8 + i
                    sel = samples[6 + j // 4 if j < 24 else j // 2]
                    frame.append(
                        13 if bits & (128 >> i) else [14, 1, p[2 + x // 3], 2][sel]
                    )
        im = Image.frombytes("P", (192, 200), bytes(frame))
        im.putpalette(bytes(c for rgb in PAL["c64c"] for c in rgb))
        im.save(out / (phase + ".png"))
        fields.append(m)
        inks.append([p] * 200)
    build(out, fields, inks, preset, "black")
