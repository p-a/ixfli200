# IXFLI-200

**Interlaced eXtended Flexible Line Interpretation — 200 lines**

`ixfli200` converts an image into a standalone **192 × 200** picture for the PAL Commodore 64. The silent viewer alternates two fields. Each field has its own hires FLI bitmap, multicolour sprite underlays, sprite palette and raster colour changes.

## Three display modes

| Mode | Sprite coverage | Underlay samples per field (Quiet / Loud) | Adjustable sprite inks |
| --- | --- | --- | ---: |
| **Black split** (default) | Sprite 0 masks the FLI bug and covers the first 24 picture pixels. Seven normal sprites cover the rest. | 90 × 100 / 90 × 200 | 9 |
| **Black 7+1** (`--surround black-7plus1`) | One dedicated hires sprite masks the FLI bug. Six normal underlays and one expanded underlay cover the picture. | 84 × 100 / 84 × 200 | 9 |
| **Grey** (`--surround grey`) | Eight normal sprites cover the picture at uniform two-pixel spacing. | 96 × 100 / 96 × 200 | 10 |

All three modes keep the full 192 × 200 hires bitmap and work with either **Quiet** or **Loud**. Both black modes give a completely black surround. Split uses wider colour samples in the leftmost 24 pixels. The original 7+1 mode places a 48-pixel strip of wider samples where the converter finds the smallest change to the picture. Grey preserves the original underlay resolution.

**Flicker warning** — The fields alternate at about 50 Hz. The repeating pair can flicker strongly at approximately 25 Hz. The PNG previews show the average of both fields.

## Standalone converter

**[Download IXFLI-200 v0.1.0](https://github.com/p-a/ixfli200/releases/tag/v0.1.0)** · [SHA-256 checksums](https://github.com/p-a/ixfli200/releases/download/v0.1.0/SHA256SUMS)

Extract the archive for your platform and open a terminal in the extracted folder. The executable bundles Python, Pillow, the native fitter and the PAL viewer. No installation or assembler is needed.

| Platform | Archive |
| --- | --- |
| macOS Apple Silicon | [`ixfli200-macos-arm64.tar.gz`](https://github.com/p-a/ixfli200/releases/download/v0.1.0/ixfli200-macos-arm64.tar.gz) |
| macOS Intel | [`ixfli200-macos-x86_64.tar.gz`](https://github.com/p-a/ixfli200/releases/download/v0.1.0/ixfli200-macos-x86_64.tar.gz) |
| Linux x86-64 | [`ixfli200-linux-x86_64.tar.gz`](https://github.com/p-a/ixfli200/releases/download/v0.1.0/ixfli200-linux-x86_64.tar.gz) |
| Windows x64 | [`ixfli200-windows-x86_64.zip`](https://github.com/p-a/ixfli200/releases/download/v0.1.0/ixfli200-windows-x86_64.zip) |

On macOS or Linux, run `./ixfli200 photo.png -p all`. In Windows PowerShell, run `.\ixfli200.exe photo.png -p all`. The two C64 programs appear in `build/photo/quiet/` and `build/photo/loud/`. Use `--output-dir` to choose another folder.

The executable unpacks its runtime to a temporary directory on launch. Mac builds are ad hoc signed and have no notarization. Windows builds are unsigned.

## Try the pictures

Open a PRG in PAL VICE or load it from disk on a PAL C64 and type `RUN`. Each picture stays on screen until reset.

**Quiet** is the default. It keeps the original reduced-flicker conversion and uses ordered dithering in deep shadows. **Loud** prioritises fine shading and colour. It allows field pairs to differ by up to 210 luma levels on both PAL palettes and can flicker strongly.

| Picture | Black split | Black 7+1 | Grey |
| --- | --- | --- | --- |
| Prism | [Quiet](examples/prg/prism.prg) · [Loud](examples/prg/loud/prism.prg) | [Quiet](examples/black-7plus1/prg/prism.prg) · [Loud](examples/black-7plus1/prg/loud/prism.prg) | [Quiet](examples/grey/prg/prism.prg) · [Loud](examples/grey/prg/loud/prism.prg) |
| Iris Dusk | [Quiet](examples/prg/iris-dusk.prg) · [Loud](examples/prg/loud/iris-dusk.prg) | [Quiet](examples/black-7plus1/prg/iris-dusk.prg) · [Loud](examples/black-7plus1/prg/loud/iris-dusk.prg) | [Quiet](examples/grey/prg/iris-dusk.prg) · [Loud](examples/grey/prg/loud/iris-dusk.prg) |
| Swallowtail | [Quiet](examples/prg/swallowtail.prg) · [Loud](examples/prg/loud/swallowtail.prg) | [Quiet](examples/black-7plus1/prg/swallowtail.prg) · [Loud](examples/black-7plus1/prg/loud/swallowtail.prg) | [Quiet](examples/grey/prg/swallowtail.prg) · [Loud](examples/grey/prg/loud/swallowtail.prg) |
| Dichroic | [Quiet](examples/prg/dichroic.prg) · [Loud](examples/prg/loud/dichroic.prg) | [Quiet](examples/black-7plus1/prg/dichroic.prg) · [Loud](examples/black-7plus1/prg/loud/dichroic.prg) | [Quiet](examples/grey/prg/dichroic.prg) · [Loud](examples/grey/prg/loud/dichroic.prg) |

Each row uses the same source crop for all six versions. The [black split](examples/previews), [black 7+1](examples/black-7plus1/previews) and [grey](examples/grey/previews) previews show the picture area only. Run the PRGs to see the surrounds.

## Comparison with MUCSUIFLI Loud

The comparison below uses black split. The same comparison and measurements are available for [black 7+1](examples/black-7plus1/comparison.png) ([metrics](examples/black-7plus1/metrics.json)) and [grey](examples/grey/comparison.png) ([metrics](examples/grey/metrics.json)).

All four columns use the same centre 192 pixels of the 296 × 200 [MUCSUIFLI](https://github.com/p-a/mucsuifli) composition. The reference PRGs are from [MUCSUIFLI commit `4bece58`](https://github.com/p-a/mucsuifli/commit/4bece582943151a33d6a548d206b066eb8ee5fea). Their two-field means matched the [reference previews](examples/mucsuifli) in VICE.

![Source, MUCSUIFLI Loud, IXFLI-200 Loud and Quiet at twice native size](examples/comparison.png)

| Picture | RGB error MUCSUIFLI Loud | RGB error IXFLI-200 Loud | Local luma MUCSUIFLI Loud | Local luma IXFLI-200 Loud | Local luma IXFLI-200 Quiet |
| --- | ---: | ---: | ---: | ---: | ---: |
| Prism | 33.69 | 25.23 | 5.94 | 6.40 | 4.77 |
| Iris Dusk | 31.52 | 23.85 | 5.75 | 6.38 | 4.94 |
| Swallowtail | 32.87 | 23.99 | 5.44 | 6.99 | 4.38 |
| Dichroic | 32.56 | 21.56 | 5.09 | 5.61 | 3.25 |

RGB error is the root mean square difference between the average preview and source crop over all channels. Local luma is the RMS difference in field brightness averaged over every overlapping 4 × 4 window. Both measures use the C64C palette and a 0–255 scale. Lower is better. These comparisons include tone mapping, dithering and colour search. A lower RGB error alone cannot establish that a display mode is superior. Static averages hide flicker, and the local luma measure misses chroma changes.

[Detailed measurements](examples/metrics.json) include per-pixel luma changes and shadow statistics for source luma below 50. Shadow error compares the average preview with the source after a 1.5-pixel box blur on both.

## How it works

The viewer runs on raster lines 48–247. The 24 visible character columns each have two hires colours per line. Black split starts at VIC X=144. Black 7+1 and grey start at X=152. The source crop stays the same.

In black split, sprite 0 is X-expanded to 48 pixels. Its first six multicolour samples use selector `%10` with the individual sprite colour fixed to black. They cover the FLI bug at X=120–143 behind the cleared bitmap. The other six samples supply picture colour at X=144–167. Each spans four pixels. Sprites 1–7 retain two-pixel samples. The converter refits the bitmap bits and sprite selectors in the first 24 pixels of both fields together, keeping the screen colours. It records the mode in `layout.json`.

In black 7+1 the dedicated black foreground sprite covers VIC X=104–151. The converter tries all 14 ways to expand a neighbouring underlay into the vacated strip. It records the selected sprite indices as `mask` and `wide` in `layout.json`.

Both presets use vertical sprite expansion and restart the sprites every 42 lines. Quiet repeats each row of sprite samples twice. Loud uses independent samples on all 200 lines. Loud in all modes and Quiet in black split start sprite DMA one line early, permute the first eight screen pages and use separate sprite pointers on successive rows. This lets the VIC fetch different data even when its internal row counter repeats, without sprite crunching. In both black modes blank pointers suppress the extra line above the picture.

Each field uses two VIC banks, switching after 104 lines. Of 99 available register writes, 32 retrigger the sprites and one switches banks. Quiet uses a fixed register order for the 66 remaining writes. Loud searches for useful split points and chooses register assignments per picture and field. The ink change counts in the metrics files exclude unchanged writes.

Loud adapts the MUCSUIFLI colour and temporal penalties to the new layout. It uses local contrast, spatial error feedback and 20 refinement passes. Each sprite pixel search considers 16 selector pairs and 16 bitmap masks. Quiet retains the previous field fit and 8 × 8 shadow dither.

IXFLI-200 builds on Dane’s IXFLI technique. The standalone player uses its own layout and does not read or write Dane’s editor files.

## Repository layout

| Directory | Contents |
| --- | --- |
| [src/ixfli200](src/ixfli200) | Python converter, configuration in `data/` and bundled PAL code in `viewer/` |
| [native](native) | C++ colour fitting and refinement |
| [viewer](viewer) | 6510 assembly sources and the [Dropkick](https://github.com/p-a/dropkick) rebuild script |
| [examples](examples) | Source images, previews and standalone C64 pictures |
| [tests](tests) | Converter and PAL emulator checks |
| [tools](tools) | Standalone builds, example comparisons and ZIP packaging |

## Build and verify

Use Python 3.10+, Pillow 10.1+, a C++17 compiler and Make. Run `make` once to build the native fitter in `build/bin/`. **Conversion works without Dropkick.** VICE x64sc 3.10 is needed only for emulator checks.

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install 'Pillow>=10.1'
make
./ixfli200 photo.png
./ixfli200 -p loud photo.png
./ixfli200 -p all photo.png
./ixfli200 --surround black-7plus1 --output-dir build/black-7plus1 -p all photo.png
./ixfli200 --surround grey --output-dir build/grey -p all photo.png
```

The converter writes `build/photo/<preset>/picture.prg`, a target crop, two indexed fields, the average PNG and per-line palettes. Use `--output-dir build/grey` to keep grey conversions alongside black ones. Reusing the same output directory, stem and preset replaces these outputs. Supply a 192 × 200 input for exact framing. Other sizes use the comparison crop described above.

`make examples` generates all 24 PRGs, previews and comparison sheets. The complete set is in `build/ixfli200-examples.zip`, grouped by surround. Separate Quiet and Loud archives use the prefixes `ixfli200-`, `ixfli200-black-7plus1-` and `ixfli200-grey-` in `build/`.

`make test` rebuilds the examples and generates a deterministic test pattern for each preset with a split sprite and a hires overlay. It checks both patterns and all 24 PRGs on the PAL C64 and C64C models, comparing 12 consecutive fields pixel for pixel at 19,656 cycles per field. For black surrounds it also checks every pixel outside the image for palette index zero.

### Build a standalone archive manually

Use a fresh Python 3.12 or 3.13 virtual environment on the target OS and architecture. Install the Xcode command line tools on macOS, a C++17 compiler and binutils on Linux, or use an x64 Visual Studio Developer PowerShell on Windows. Run these commands from the repository root.

```sh
python -m pip install -r tools/standalone-requirements.txt
python tools/standalone.py
```

The script compiles the fitter and writes one archive to `dist/standalone/`. On macOS, `--arch x86_64` or `--arch arm64` selects a target if Python and all native dependencies support it. Use `--fitter` with the path to an existing target-specific `fit` or `fit.exe` to skip compilation.

Run `python tests/check_standalone.py ARCHIVE --all-modes` with the archive path on the target system. This extracts the bundle and converts Prism in both presets and all three surrounds with an empty `PATH`.

### Viewer development

The converter selects one of four preassembled PAL templates for the surround and sprite timing. It fills in the sprite positions and initial inks, then patches two independent copies of the raster code with each field’s colour changes.

Run `make unit` to check the packed programs against their original Dropkick builds with an empty `PATH`. After changing the assembly or raster timing, run `make viewer` with [Dropkick](https://github.com/p-a/dropkick) on your path or `make viewer DROPKICK=/path/to/dropkick`. Check the regenerated files in [src/ixfli200/viewer](src/ixfli200/viewer) along with the sources.

## Credits and licence

- **Algorithm / Algotech** — [MUCSU-FLI-SUPER](https://csdb.dk/release/?id=266353)
- **Copyfault / The Obsessed Maniacs** — [The Other Lines](https://csdb.dk/release/?id=109144)
- **Dane / Booze Design** — [XFLI (Digital Magic)](https://csdb.dk/release/?id=12042)

The Loud refinement search, loader, interrupt setup, packing code, palettes and VICE checks build on MUCSUIFLI. The [MIT licence](LICENSE) covers the code. Example artwork, including its previews and embedded picture data, is excluded.
