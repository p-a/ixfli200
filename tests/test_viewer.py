"""Check the packed viewer against the original Dropkick conversion path."""

import hashlib
import os
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

from ixfli200.program import build, slots
from ixfli200.memory import init


def picture(out, preset, mode, mask=8, wide=8):
    full = preset == "loud" or mode == "black"
    fields = [init(full, mode != "grey") for _ in range(2)]
    palettes = []
    for field in range(2):
        ink = bytearray(range(10))
        schedule = slots(field)
        lines = []
        for y in range(200):
            if y in schedule:
                # Loud can target a different register in every available slot.
                reg = (schedule[y] + (preset == "loud")) % 10
                ink[reg] = (ink[reg] + 3 + field) % 16
            lines.append(bytes(ink))
        palettes.append(lines)
    build(out, fields, palettes, preset, mode, mask, wide)
    return hashlib.sha256((out / "picture.prg").read_bytes()).hexdigest()


# Captured before replacing the per-image assembler. Exercise all timing
# variants and both orientations of a mask across the X=256 boundary.
EXPECTED = {
    (
        "quiet",
        "black",
    ): "d1ff930dbf170b6867e31d44b9f07da2a5be92502494909f5e304748f5b7c0bb",
    (
        "quiet",
        "grey",
    ): "fe67ad04f1341c633810731561977033d605482d3059e90fb9e88c72b8faa87d",
    (
        "loud",
        "grey",
    ): "4aa4909a6f78a670e3f8b7e5c36153002ce305d039cbd72e19afcf6282151d21",
    (
        "quiet",
        "black-7plus1",
        4,
        5,
    ): "1819c19304f1c2cba4cf3113bafc12f0d7127e2d2bf07d269c0e33d7b4030351",
    (
        "loud",
        "black-7plus1",
        5,
        4,
    ): "f7f0f70882177e415fc6bdc62aeeccebba9fa04fc2ac9d5a4a42aa2bd1ada40b",
}


class ViewerTest(unittest.TestCase):
    @patch.dict(os.environ, {"PATH": ""})
    def test_packed_programs_without_assembler(self):
        with TemporaryDirectory() as tmp:
            for case, digest in EXPECTED.items():
                with self.subTest(case=case):
                    self.assertEqual(picture(Path(tmp), *case), digest)
