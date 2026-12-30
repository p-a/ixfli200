from itertools import groupby


def pack(data):
    """Write literal/repeat blocks with trailing counts for the backwards loader."""
    stream = bytearray()
    literals = bytearray()

    def flush():
        if literals:
            stream.extend(literals)
            stream.append(len(literals) - 1)
            literals.clear()

    for value, run in groupby(data):
        count = sum(1 for _ in run)
        if count >= 3:
            flush()
            while count:
                length = min(128, count)
                stream.extend((value, 0x80 + length - 1))
                count -= length
        else:
            for _ in range(count):
                literals.append(value)
                if len(literals) == 128:
                    flush()
    flush()
    return stream
