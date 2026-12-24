# deadpool-nx for Switch 2 (kaiHEN): notes

A Switch 2 build of [BanhMi93P/deadpool-nx](https://github.com/BanhMi93P/deadpool-nx) (GPL-3.0). The Switch 2 layer
comes from [brendongl/blur-nx](https://github.com/brendongl/blur-nx) and
[RAM-1EL/murasama](https://github.com/RAM-1EL/murasama), on ouncebrew's libounce, drako3d and uam2.

## Status (22 December 2026)

- Compiles and links for the Switch 2 with a stand-in for the game's own code. The NAND guard passes, and the system
  call audit lists only `tmemUnmap`, as in blur-nx.
- NOT yet built from the real default.xex, and NOT yet run on a console.

## What differs from the Switch 1 build

- Memory: one 3 GB arena; the views at 0xC0000000 and 0xE0000000 are redirected to the physical range by arithmetic.
- Renderer: deko3d's calls go to drako3d; shaders are compiled for the Switch 2 on the console and kept in
  `deko3d_shaders_sw2_f*.bin`. The Switch 1's `deko3d_shaders.bin` is never read.
- `RexSwitchSanitizeThreadTls` does nothing: its offsets are libnx's and would wipe libounce's live thread slots.
- Sound goes through audren. The intro video plays without sound (it used audout, which may be missing).
- No 20 % limit on the sound decoder, game threads may use core 3, pushed constants off, no clock changes, and no
  Atmosphere files written.

## SD card

    /switch/deadpool-nx-sw2/deadpool-sw2.nro
    /switch/deadpool-nx-sw2/deko3d_glsl.bin      from the Switch 1 release (NOT deko3d_shaders.bin)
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
