#!/usr/bin/env python3
"""deko3d_glsl.bin of the Switch 1 release -> the one the Switch 2 build reads.

    python3 switch2/shaders/convert_release_shaders.py deadpool-nx-v1.0.3.zip deko3d_glsl.bin

The Switch 1 package (version 1) holds only the shaders' text; the table that describes them is inside deadpool.nro. The
Switch 2 build takes both from the package (version 2). This reads the table out of the .nro as data (it runs nothing),
checks every entry against the package, and writes a version 2 package. The result is derived from the game: keep it to
yourself.
"""
import struct
import sys
import zipfile

ENTRY = 120          # ShaderCacheEntry: u64 hash, 28 u32
TAG = b'renut7-bnxglsl1'.ljust(16, b'\0')


def read_release(path):
    with zipfile.ZipFile(path) as z:
        find = lambda end: z.read(next(n for n in z.namelist() if n.endswith(end)))
        return find('deadpool.nro'), find('deko3d_glsl.bin')


def convert(nro, package):
    magic, version, count, dict_size, table_at, data_at, _, _ = struct.unpack_from('<4s7I', package, 0)
    if magic != b'BDKG' or version != 1:
        sys.exit(f'deko3d_glsl.bin is not a version 1 package (version {version})')
    hashes = [struct.unpack_from('<Q', package, table_at + 56 * i)[0] for i in range(count)]

    # The table: the same hashes in the same order, 120 bytes apart.
    base, at = None, -1
    while (at := nro.find(struct.pack('<Q', hashes[0]), at + 1)) >= 0:
        if at + ENTRY * count <= len(nro) and all(
                struct.unpack_from('<Q', nro, at + ENTRY * i)[0] == h for i, h in enumerate(hashes)):
            base = at
            break
    if base is None:
        sys.exit('no shader table in deadpool.nro that matches deko3d_glsl.bin: not from the same release?')
    table = [struct.unpack_from('<Q28I', nro, base + ENTRY * i) for i in range(count)]
    n_inputs = max(t[24] + t[25] for t in table)
    n_literals = max(t[26] + t[27] for t in table)

    # Before it, the vertex inputs, and before those the literals, with some padding. Each has one place that fits.
    def input_ok(at):
        for t in table:
            q = [nro[at + 8 * i:at + 8 * i + 3] for i in range(t[24], t[24] + t[25])]
            if len({x[:2] for x in q}) != len(q) or any(x[2] != 95 or x[0] > 13 for x in q):
                return False
        return True

    def literal_ok(at):
        for t in table:
            regs = [struct.unpack_from('<I', nro, at + 20 * i)[0] for i in range(t[26], t[26] + t[27])]
            if any(r >= 512 for r in regs) or any(a >= b for a, b in zip(regs, regs[1:])):
                return False
        return True

    inputs = [a for a in range(base - 8 * n_inputs - 64, base - 8 * n_inputs + 1, 8) if input_ok(a)]
    if len(inputs) != 1:
        sys.exit(f'vertex inputs: {len(inputs)} places fit, 1 expected')
    end = inputs[0] - 20 * n_literals
    literals = [a for a in range(end - 64, end + 1, 4) if literal_ok(a)]
    if len(literals) != 1:
        sys.exit(f'literals: {len(literals)} places fit, 1 expected')

    info = TAG + struct.pack('<2I', n_inputs, n_literals)
    info += b''.join(struct.pack('<24I', *t[5:29]) for t in table)
    info += nro[inputs[0]:inputs[0] + 8 * n_inputs] + nro[literals[0]:literals[0] + 20 * n_literals]
    info_at = len(package) + -len(package) % 8
    out = struct.pack('<4s7I', b'BDKG', 2, count, dict_size, table_at, data_at, info_at, len(info)) + package[32:]
    print(f'{count} shaders, {n_inputs} vertex inputs, {n_literals} literals')
    return out.ljust(info_at, b'\0') + info


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    result = convert(*read_release(sys.argv[1]))
    with open(sys.argv[2], 'wb') as f:
        f.write(result)
