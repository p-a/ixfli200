"""Generate same-scale crops with nearest-neighbour enlargement."""

import json
from math import sqrt
from pathlib import Path
from shutil import copyfile
from zipfile import ZIP_DEFLATED, ZipFile

from PIL import Image, ImageDraw, ImageFilter, ImageFont


def rms(values):
    return round(sqrt(sum(x * x for x in values) / len(values)), 2) if values else None


def rgb_error(source, average):
    return rms(
        [
            a - b
            for a, b in zip(
                source.convert("RGB").tobytes(), average.convert("RGB").tobytes()
            )
        ]
    )


def metrics(folder):
    a, b = [
        Image.open(folder / (phase + ".png")).convert("L").tobytes() for phase in "ab"
    ]
    diff = [i - j for i, j in zip(a, b)]
    means = [
        sum(sum(diff[i + j : i + j + 4]) for j in (0, 192, 384, 576)) / 16
        for i in range(len(diff) - 579)
        if i % 192 <= 188
    ]
    # Measure spatial tone at a scale larger than individual dither dots.
    source = Image.open(folder / "source.png")
    average = Image.open(folder / "average.png")
    shadows = [i for i, y in enumerate(source.convert("L").tobytes()) if y < 50]
    target, result = [
        im.filter(ImageFilter.BoxBlur(1.5)).convert("L").tobytes()
        for im in (source, average)
    ]
    inks = json.loads((folder / "palettes.json").read_text())
    changes = [sum(i != j for i, j in zip(t, t[1:])) for t in inks]
    return dict(
        changes=changes,
        rgb_rms=rgb_error(source, average),
        local_luma_rms=rms(means),
        pixel_luma_rms=rms(diff),
        shadow_luma_rms=rms([diff[i] for i in shadows]),
        shadow_error_rms=rms([result[i] - target[i] for i in shadows]),
    )


NAMES = ["prism", "iris-dusk", "swallowtail", "dichroic"]
PRESETS = ["quiet", "loud"]


def sheet(images, titles, dest):
    width = 24 + 408 * len(titles)
    canvas = Image.new("RGB", (width, 1870), "#101317")
    draw = ImageDraw.Draw(canvas)

    def label(x, y, text, size, colour="white"):
        draw.text((x, y), text, font=ImageFont.load_default(size=size), fill=colour)

    for i, title in enumerate(titles):
        label(
            24 + 408 * i,
            20,
            title,
            25,
            "#91ddca" if title == "IXFLI-200 Loud" else "#bed9fa",
        )
    for i, name in enumerate(NAMES):
        y = 96 + 445 * i
        label(24, y - 30, name.replace("-", " ").title(), 21)
        for j, title in enumerate(titles):
            im = images[name][title]
            canvas.paste(
                im.resize((384, 400), Image.Resampling.NEAREST), (24 + 408 * j, y)
            )
    label(
        24,
        1836,
        "192 x 200   /   2x magnification     Static field averages do not show flicker.",
        16,
        "#bed9fa",
    )
    canvas.save(dest)


def compare(mode, build, combined):
    suffix = "" if mode == "black" else "-" + mode
    examples = Path("examples") / build.relative_to("build")
    images = {}
    results = {}
    for name in NAMES:
        folder = build / name
        source = Image.open(folder / "quiet" / "source.png").convert("RGB")
        assert (
            source.tobytes()
            == Image.open(folder / "loud" / "source.png").convert("RGB").tobytes()
        )
        with Image.open(Path("examples/mucsuifli") / (name + ".png")) as wide:
            crop = wide.crop((52, 0, 244, 200)).convert("RGB")
        images[name] = {"Source": source, "MUCSUIFLI Loud": crop}
        results[name] = {"mucsuifli_loud": {"rgb_rms": rgb_error(source, crop)}}
        for preset in PRESETS:
            d = folder / preset
            if json.loads((d / "layout.json").read_text())["surround"] != mode:
                raise ValueError(f"Expected {mode} surround in {d}")
            results[name][preset] = metrics(d)
            images[name]["IXFLI-200 " + preset.title()] = Image.open(
                d / "average.png"
            ).convert("RGB")
            for kind, filename, ext in [
                ("prg", "picture.prg", ".prg"),
                ("previews", "average.png", ".png"),
            ]:
                # Retain the original Quiet links.
                dest = examples / kind
                if preset == "loud":
                    dest /= preset
                dest.mkdir(parents=True, exist_ok=True)
                copyfile(d / filename, dest / (name + ext))
    for preset in PRESETS:
        with ZipFile(
            f"build/ixfli200{suffix}-{preset}.zip", "w", ZIP_DEFLATED
        ) as archive:
            for name in NAMES:
                prg = build / name / preset / "picture.prg"
                archive.write(prg, f"{name}{suffix}-{preset}.prg")
                combined.write(prg, f"{mode}/{name}-{preset}.prg")
    sheet(
        images,
        ["Source", "MUCSUIFLI Loud", "IXFLI-200 Loud", "IXFLI-200 Quiet"],
        examples / "comparison.png",
    )
    sheet(images, ["MUCSUIFLI Loud", "IXFLI-200 Loud"], build / "loud-comparison.png")
    (examples / "metrics.json").write_text(json.dumps(results, indent=2) + "\n")


if __name__ == "__main__":
    with ZipFile("build/ixfli200-examples.zip", "w", ZIP_DEFLATED) as archive:
        for mode in ("black", "grey", "black-7plus1"):
            root = Path("build") if mode == "black" else Path("build") / mode
            compare(mode, root, archive)
