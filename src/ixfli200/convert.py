import argparse
import json
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageOps

from .program import build, slots
from .memory import bitmap, init, screen, sprite

ROOT = Path(__file__).resolve().parent
BIN = (
    ROOT / "bin" if getattr(sys, "frozen", False) else ROOT.parents[1] / "build" / "bin"
)
FITTER = BIN / ("fit.exe" if sys.platform == "win32" else "fit")
PAL = json.loads((ROOT / "data" / "palettes.json").read_text())


def luma(rgb):
    return sum(i * j for i, j in zip(rgb, (0.299, 0.587, 0.114)))


def yuv(rgb):
    y = luma(rgb)
    return y, rgb[0] - y, rgb[2] - y


def segments():
    for f in range(2):
        for r in range(10):
            times = [0] + [y for y, k in slots(f).items() if k == r] + [200]
            for a, b in zip(times, times[1:]):
                yield f, r, a, b


def prepare(source):
    with Image.open(source) as image:
        rgba = ImageOps.exif_transpose(image).convert("RGBA")
        rgb = Image.new("RGB", rgba.size)
        rgb.paste(rgba, mask=rgba.getchannel("A"))
        if rgb.size == (192, 200):
            return rgb
        wide = ImageOps.fit(rgb, (296, 200), Image.Resampling.LANCZOS)
    return wide.crop((52, 0, 244, 200))


BAYER = ((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))
DARK_INK = 92.0  # Approximate luma of the darkest non-black VIC inks.


def shade(x, y, lum, u, v, value, edge):
    # Below luma 32, represent shades with spatial coverage. Fade back to
    # the usual two-field target by 86 to avoid a hard contour.
    shadow = min(1, max(0, (86 - lum) / 54))
    rank = BAYER[y % 4][x % 4]
    quadrant = ((0, 2), (3, 1))[y // 4 % 2][x // 4 % 2]
    threshold = (4 * rank + quadrant + 0.5) / 64
    dark = max(0, lum + edge * 0.75)
    level = DARK_INK if dark > DARK_INK * threshold else 0
    lit = value + (1.6 + 1.5 * shadow) * (rank - 7.5)
    # Concentrate chroma on the lit dots, limiting gain near black.
    chroma = 1.05 * (1 - shadow) + shadow * min(3.5, level / max(1, lum))
    return (1 - shadow) * lit + shadow * level, u * chroma, v * chroma


def fit(source, preset, mode):
    from PIL import ImageFilter

    local = source.convert("L").filter(ImageFilter.BoxBlur(3))

    def row(v):
        return " ".join(map(str, v))

    data = [
        row(yuv([(a + b) / 2 for a, b in zip(x, z)])) for x, z in zip(*PAL.values())
    ]
    loud = preset == "loud"
    if loud:
        for i in range(16):
            data.append(
                row(
                    max(abs(luma(p[i]) - luma(p[j])) for p in PAL.values())
                    for j in range(16)
                )
            )
        broad = source.convert("L").filter(ImageFilter.BoxBlur(12))
    for y in range(200):
        for x in range(192):
            lum, u, v = yuv(source.getpixel((x, y)))
            lift = 0.54 * max(0, min((lum - 4) * 0.43, (255 - lum) * 0.365))
            if loud:
                surround = (local.getpixel((x, y)) + broad.getpixel((x, y))) / 2
                edge = max(-26, min(36, 0.28 * (lum - surround)))
                value = (
                    lum + edge + 0.18 * lift + 1.0 * min(lum / 45, (255 - lum) / 200)
                )
                # In dark areas favour spatial coverage over lifting the black floor.
                value -= min(1, max(0, (86 - lum) / 54)) * (value - lum - edge)
                # Spatial error feedback in the native search provides the dither.
                data.append(row((value, u * 1.08, v * 1.08)))
            else:
                edge = max(-26, min(36, 0.53 * (lum - local.getpixel((x, y)))))
                value = lum + lift + edge + 12 * min(lum / 45, (255 - lum) / 200)
                data.append(row(shade(x, y, lum, u, v, value, edge)))
    schedule = list(segments())
    data.extend([str(len(schedule)), *map(row, schedule)])
    if mode == "black":
        data.extend(map(row, PAL["c64c"]))
    return subprocess.check_output(
        [FITTER, preset, mode],
        input="\n".join(data).encode(),
    )


def column(x, split, mask, wide):
    # Physical sprite byte and starting bit for one 8-pixel bitmap column.
    if split and x < 3:
        offset = x + 3
        wide = 0
    elif x // 3 in (mask, wide):
        offset = x - 3 * min(mask, wide)
    else:
        return x, 6, 2
    return 3 * wide + offset // 2, 6 - 4 * (offset % 2), 4


def decode(m, inks, full, split, columns):
    out = bytearray()
    for y, p in enumerate(inks):
        for x in range(24):
            b = m[bitmap(y, x, split)]
            c = m[screen(y, x, full, split)]
            physical, shift, width = columns[x]
            strip = physical // 3
            s = m[sprite(m, y, physical, full)]
            colours = [c & 15, p[0], p[2 + strip], p[1]]
            for j in range(8):
                out.append(
                    c >> 4
                    if b & (128 >> j)
                    else colours[(s >> (shift - 2 * (j // width))) & 3]
                )
    return out


def convert(source, out, preset, mode):
    out.mkdir(exist_ok=True, parents=True)
    target = prepare(source)
    target.save(out / "source.png")
    raw = fit(target, preset, mode)
    split = mode == "black"
    mask = wide = 8
    layout = dict(surround=mode)
    if split:
        layout.update(split_sprite=0)
    elif mode == "black-7plus1":
        # The original fitter inserts its chosen mask and neighbour after the ink tables.
        mask, wide = raw[4000:4002]
        if max(mask, wide) > 7 or abs(mask - wide) != 1:
            raise ValueError("Invalid sprite mask assignment")
        raw = raw[:4000] + raw[4002:]
        layout.update(mask=mask, wide=wide)
    columns = [column(x, split, mask, wide) for x in range(24)]
    (out / "layout.json").write_text(json.dumps(layout) + "\n")
    stride = 6 if preset == "loud" else 5
    assert len(raw) == 4000 + 4800 * stride
    fields = []
    frames = []
    palettes = []
    for f, phase in enumerate("ab"):
        inks = [raw[i : i + 10] for i in range(f * 2000, (f + 1) * 2000, 10)]
        full = split or preset == "loud"
        m = init(full, mode != "grey")
        if mode != "grey":
            index = 2 if split else 2 + mask
            inks = [row[:index] + bytes(1) + row[index + 1 :] for row in inks]
            for y in range(200):
                if split:
                    # Six black %10 samples precede the picture.
                    m[sprite(m, y, 0, full)] = 0xAA
                    m[sprite(m, y, 1, full)] = 0xA0
                else:
                    for x in range(3 * mask, 3 * mask + 3):
                        m[sprite(m, y, x, full)] = 255
        for y in range(0, 200, 2):
            for x in range(24):
                i = 4000 + (y // 2 * 24 + x) * (2 * stride) + f * stride
                for j in (0, 1):
                    m[screen(y + j, x, full, split)], m[bitmap(y + j, x, split)] = raw[
                        i + j * 2 : i + j * 2 + 2
                    ]
                    value = raw[i + 4 + (j if preset == "loud" else 0)]
                    physical, shift, width = columns[x]
                    address = sprite(m, y + j, physical, full)
                    if width == 4:
                        nibble = ((value >> 4) & 12) | ((value >> 2) & 3)
                        m[address] |= nibble << (shift - 2)
                    else:
                        m[address] = value
        frame = decode(m, inks, full, split, columns)
        im = Image.frombytes("P", (192, 200), bytes(frame))
        im.putpalette(bytes(c for rgb in PAL["c64c"] for c in rgb))
        im.save(out / (phase + ".png"))
        frames.append(im.convert("RGB"))
        fields.append(m)
        palettes.append(inks)
    Image.blend(*frames, 0.5).save(out / "average.png")
    (out / "palettes.json").write_text(
        json.dumps([[list(p) for p in field] for field in palettes], indent=1)
    )
    build(out, fields, palettes, preset, mode, mask, wide)


def main():
    parser = argparse.ArgumentParser(
        prog="ixfli200",
        description="Convert images to standalone IXFLI-200 pictures for the PAL Commodore 64.",
    )
    parser.add_argument(
        "-p",
        "--preset",
        choices=["loud", "quiet", "all"],
        default="quiet",
        help="picture preset (default: quiet)",
    )
    parser.add_argument("sources", nargs="+", type=Path, help="input image files")
    parser.add_argument(
        "--surround",
        choices=["black", "grey", "black-7plus1"],
        default="black",
        help="surround layout (default: black)",
    )
    parser.add_argument(
        "--output-dir",
        type=Path,
        default=Path("build"),
        help="root directory for converted pictures (default: build)",
    )
    args = parser.parse_args()
    for name in args.sources:
        for preset in ["quiet", "loud"] if args.preset == "all" else [args.preset]:
            convert(
                name,
                args.output_dir / name.stem / preset,
                preset,
                args.surround,
            )


if __name__ == "__main__":
    main()
