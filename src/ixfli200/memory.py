def page(y, full=False):
    # Full mode starts DMA a row early. This permutation keeps each (pointer,
    # counter) pair unique across the first 105 fetches, including row 0.
    if full and y < 8:
        return (6, 0, 1, 2, 3, 4, 5, 7)[y]
    return y % 8 if y < 104 else (8, 9, 10, 11, 0, 1, 2, 3)[y % 8]


def bank(y):
    return 16384 if y < 104 else 0


def screen(y, x, full=False, split=False):
    return bank(y) + 1024 * page(y, full) + 40 * (y // 8) + 16 - split + x


def bitmap(y, x, split=False):
    return bank(y) + 8192 + 320 * (y // 8) + 8 * (16 - split + x) + y % 8


def init(full=False, black=False):
    mem = bytearray(32768)
    # Quiet without a split sprite pairs pages to share blocks. Full mode gives each page its own
    # eight blocks so repeated Y counters can display different pixels.
    for top in (True, False):
        base = 16384 if top else 0
        blocks = (
            list(range(0x3100, 0x3900, 64))
            if top
            else [p * 1024 + i * 64 for p in (1, 2, 3, 8) for i in range(8)]
        )
        if full:
            if top:
                # After the upper bitmap and above the last live matrix row.
                blocks = list(range(0x3040, 0x3C40, 64)) + [
                    p * 1024 + i for p in range(8) for i in (0x240, 0x280)
                ]
            else:
                blocks = [
                    p * 1024 + i * 64 for p in (1, 2, 3, 8, 9, 10, 11) for i in range(8)
                ]
                # Eight extra blocks occupy hidden left bitmap columns.
                blocks.extend(0x2000 + 320 * r for r in range(13, 21))
        for n in range(8):
            addr = base + 1024 * page(n if top else n + 104) + 1016
            group = n if full else ((n + 1) % 8) // 2
            mem[addr : addr + 8] = bytes(
                a // 64 for a in blocks[group * 8 : group * 8 + 8]
            )
    if black:
        return mem
    for y in range(200):
        for x in range(-16, 0):
            mem[screen(y, x)] = mem[bitmap(y, x)] = 255
    return mem


def sprite(m, y, x, full=False):
    # DMA precedes the D018 write and the bank switch on line 104.
    prev = max(0, y - 1)
    ptr = bank(prev) + 1024 * page(prev, full) + 1016 + x // 3
    return bank(prev) + 64 * m[ptr] + 3 * (((y + full) // 2) % 21) + x % 3
