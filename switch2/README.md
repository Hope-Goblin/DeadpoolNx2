# deadpool-nx for Switch 2 (kaiHEN): notes

A Switch 2 build of [BanhMi93P/deadpool-nx](https://github.com/BanhMi93P/deadpool-nx) (GPL-3.0). The Switch 2 layer
comes from [brendongl/blur-nx](https://github.com/brendongl/blur-nx) and
[RAM-1EL/murasama](https://github.com/RAM-1EL/murasama), on ouncebrew's libounce, drako3d and uam2.

## Status (24 December 2026)

- Built from a real default.xex and running on a Switch 2 with kaiHEN, at 30 fps; brief stops when a new effect has to be
  compiled. Built on deadpool-nx 1.0.3 (`34b31809`).
- The NAND guard passes. The system call audit lists only `svcUnmapTransferMemory`, which is linked but never called, as
  in blur-nx.
- How to build and install it: the [README](../README.md).

## What differs from the Switch 1 build

- Memory: one 3 GB arena; the views at 0xC0000000 and 0xE0000000 are redirected to the physical range by arithmetic.
- Renderer: deko3d's calls go to drako3d; shaders are compiled for the Switch 2 on the console and kept in
  `deko3d_shaders_sw2_f*.bin`. The Switch 1's `deko3d_shaders.bin` is never read.
- `RexSwitchSanitizeThreadTls` does nothing: its offsets are libnx's and would wipe libounce's live thread slots.
- Sound goes through audren. The intro video plays without sound (it used audout, which may be missing).
- No 20 % limit on the sound decoder, game threads may use core 3, pushed constants off, no clock changes, and no
  Atmosphere files written.

- `deko3d_glsl.bin` must be version 2, with the shader table inside. The Switch 1 release's is version 1 and leans on a
  table in its own .nro; with it, graphics are missing.

## SD card

    /switch/deadpool-nx-sw2/deadpool-sw2.nro
    /switch/deadpool-nx-sw2/deko3d_glsl.bin      converted with switch2/shaders/convert_release_shaders.py
    /switch/deadpool-nx-sw2/deko3d_shaders_sw2_f1471.bin   optional, switch2/shaders/build_shader_cache.py
    /switch/deadpool-nx/game/default.xex         your extracted game
    /switch/deadpool-nx/game/TransGame/...

The game folder can also be `/switch/deadpool-nx-sw2/game`. Start it from the Homebrew Menu opened by holding R on a
game, for the full memory.

**Never start the Switch 1 `deadpool.nro` on a Switch 2** (blur-nx's: a black screen and HOME stops responding).

## When it does not start

- `/switch/deadpool-nx-sw2/boot.txt` lists each start-up step reached; the last line is where it stopped
  (`boot_precedent.txt` is the run before).
- `/switch/deadpool-nx-sw2/logs/` has the logs; "ARENA ESCAPE" there names a memory access that missed the redirect.
- A file `stop.txt` with a number N in it makes the program close itself after step N.
