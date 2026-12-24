#!/usr/bin/env python3
"""Compiles the game's shaders for the Switch 2 on the PC, so the console does not stop to do it.

    python3 switch2/shaders/build_shader_cache.py deko3d_glsl.bin deko3d_shaders_sw2_f1471.bin [--console old.bin]
        [--jobs 4] [--limit N]

deko3d_glsl.bin is the version 2 package of convert_release_shaders.py. The output goes next to the .nro on the SD card.
With --console, the entries of the console's own file come first. Run it again after a stop: it goes on where it was.
Needs uam2 and glslangValidator in the PATH and Python's zstandard (all in the image of switch2/docker/Dockerfile).
For each shader: the plain text, plus the constants the game's draws wait for (990, 977; 932, 905). The keys and the
code are the ones the console makes (120 of 120 compared were identical). Derived from the game: keep it to yourself.
"""
import argparse
import os
import re
import struct
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor

import zstandard

HEAD = b'BDKC' + struct.pack('<I', 1) + b'uam110-sw8-bnx4\0'  # banjo_renut_deko3d.cpp, kCacheTag
DEFINE = re.compile(r'#define SPIRV_CROSS_CONSTANT_ID_(\d+) (\w+)')
VARIANTS = {
    'frag': [[], [(990, 1)], [(977, 1)], [(977, 1), (990, 1)]],
    'vert': [[], [(932, 5)], [(905, 0)], [(905, 0), (932, 5)]],
}
FNV_C = '''#include <stdint.h>
#include <stddef.h>
uint64_t fnv(const char *p, size_t n) {
  uint64_t h = 0xcbf29ce484222325ull;
  for (size_t i = 0; i < n; i++) { h ^= (uint8_t)p[i]; h *= 0x100000001b3ull; }
  return h;
}'''


def make_fnv(folder):
    import ctypes
    source, library = os.path.join(folder, 'fnv.c'), os.path.join(folder, 'fnv.so')
    with open(source, 'w') as f:
        f.write(FNV_C)
    subprocess.run(['cc', '-O3', '-shared', '-fPIC', '-o', library, source], check=True)
    fnv = ctypes.CDLL(library).fnv
    fnv.restype, fnv.argtypes = ctypes.c_uint64, [ctypes.c_char_p, ctypes.c_size_t]
    return lambda text: fnv(text, len(text))


def read_package(path):
    data = open(path, 'rb').read()
    magic, version, count, dict_size, table_at, data_at, _, _ = struct.unpack_from('<4s7I', data, 0)
    if magic != b'BDKG':
        raise SystemExit(f'{path} is not a shader package')
    reader = zstandard.ZstdDecompressor(dict_data=zstandard.ZstdCompressionDict(data[32:32 + dict_size]))
    for i in range(count):
        _, offset, packed, size, stage = struct.unpack_from('<Q4I', data, table_at + 56 * i)
        text = reader.decompress(data[data_at + offset:data_at + offset + packed], max_output_size=size)
        yield {0: 'vert', 4: 'frag'}[stage], text.rstrip(b'\0').decode()


def read_cache(path):
    """The whole records of a cache file, and where the last one ends."""
    data, at, records = open(path, 'rb').read(), len(HEAD), {}
    if data[:len(HEAD)] != HEAD:
        raise SystemExit(f'{path} is not a shader cache of this build')
    while at + 16 <= len(data):
        key, size = struct.unpack_from('<QI', data, at)
        if size < 64 or at + 12 + size > len(data) or data[at + 12:at + 16] != b'DKSH':
            break
        records[key] = data[at + 12:at + 12 + size]
        at += 12 + size
    return records, at


def to_vulkan(text):
    """As switch2/drako/vulkan_glsl.hpp."""
    lines = re.sub(r'gl_PointSize[^;=]*=[^;]*;', '', text).split('\n')
    at = 1
    while lines[at].startswith('#extension'):
        at += 1
    lines[at:at] = ['#define gl_VertexID gl_VertexIndex', '#define gl_InstanceID gl_InstanceIndex']
    return '\n'.join(lines)


def compile_one(job):
    key, stage, text, folder = job
    base = os.path.join(folder, f'{key:016x}')
    source, spirv, dksh = f'{base}.{stage}', base + '.spv', base + '.dksh'
    with open(source, 'w') as f:
        f.write(to_vulkan(text))
    run = subprocess.run(['glslangValidator', '-V', '--target-env', 'vulkan1.1', '--aml', '-S', stage, '-o', spirv,
                          source], capture_output=True, text=True)
    if run.returncode == 0:
        run = subprocess.run(['uam2', '-s', stage, '-o', dksh, spirv], capture_output=True, text=True)
    code = open(dksh, 'rb').read() if os.path.exists(dksh) else b''
    for path in (source, spirv, dksh):
        if os.path.exists(path):
            os.remove(path)
    return key, code, (run.stdout + run.stderr)[-300:]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('package')
    parser.add_argument('out')
    parser.add_argument('--console')
    parser.add_argument('--jobs', type=int, default=os.cpu_count())
    parser.add_argument('--limit', type=int, default=0, help='stop after this many (a trial)')
    args = parser.parse_args()

    if os.path.exists(args.out):
        done, end = read_cache(args.out)
        os.truncate(args.out, end)
    else:
        done = read_cache(args.console)[0] if args.console else {}
        with open(args.out, 'wb') as f:
            f.write(HEAD + b''.join(struct.pack('<QI', k, len(d)) + d for k, d in done.items()))
    with tempfile.TemporaryDirectory() as folder:
        fnv, jobs, seen = make_fnv(folder), [], set(done)
        for stage, text in read_package(args.package):
            ids = {int(a): int(b.rstrip('u'), 0) for a, b in DEFINE.findall(text)}
            first = text.index('\n') + 1
            for variant in VARIANTS[stage]:
                if any(i not in ids or ids[i] == v for i, v in variant):
                    continue
                full = text[:first] + ''.join(
                    f'#define SPIRV_CROSS_CONSTANT_ID_{i} {v}u\n' for i, v in variant) + text[first:]
                key = fnv(full.encode())
                if key not in seen:
                    seen.add(key)
                    jobs.append((key, stage, full, folder))
        jobs = jobs[:args.limit] if args.limit else jobs
        print(f'{len(done)} there, {len(jobs)} to compile', flush=True)
        failed = 0
        with ThreadPoolExecutor(args.jobs) as pool, open(args.out, 'ab') as out:
            for i, (key, code, message) in enumerate(pool.map(compile_one, jobs), 1):
                if code[:4] == b'DKSH' and len(code) >= 64:
                    out.write(struct.pack('<QI', key, len(code)) + code)
                else:
                    failed += 1
                    print(f'{key:016x} failed: {message}', flush=True)
                if i % 500 == 0:
                    out.flush()
                    print(f'{i} of {len(jobs)}', flush=True)
        print(f'done, {failed} failed')


if __name__ == '__main__':
    main()
