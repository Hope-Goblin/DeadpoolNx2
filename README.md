<div align=center>
<img src="app/icon.jpg" alt="Deadpool" width="25%">
<h1>DeadpoolNx2: Deadpool for the Nintendo Switch 2</h1>
<b>A Switch 2 (kaiHEN) build of <a href="https://github.com/BanhMi93P/deadpool-nx">deadpool-nx by BanhMi93P</a></b>
</div>

> [!TIP]
> **[Open the latest release](https://github.com/Hope-Goblin/DeadpoolNx2/releases/latest)** and download **`DeadpoolNx2-1.0.3-nx2.2-SD.zip`** under **Assets**.
> The SD ZIP includes both programs and the shaders. **No compilation required.** You supply your own Xbox 360 copy of Deadpool (Title ID `415608EC`).

## Install and play

Already playing on this card? [Back up your saves](#updating) before updating.

1. **Extract the SD ZIP to the root of your exFAT SD card.** Merge folders if prompted. You should see `/switch/` and `/deadpool-game/` side by side.
2. **Put your game in `/deadpool-game/`**, next to `GAME FILES GO HERE.txt`. Choose **one** of the two options below.
3. **Hold R** while starting an installed game to open the Homebrew Menu. Choose **Deadpool** and press **A** to install. If you installed from an ISO, press **A** to keep the ISO or **X** to delete it from the card. Keep it if it's your only copy.

| Your Xbox 360 copy | Example path on the SD card | Free space before setup |
| --- | --- | --- |
| Disc image | `/deadpool-game/Deadpool.iso` | About 15 GB |
| Extracted disc folder | `/deadpool-game/Deadpool/` with `default.xex` and `TransGame/` inside | About 7 GB |

**Leave `/switch/deadpool-nx-sw2/` as extracted.** The launcher (`deadpool-nx-sw2.nro`), game program (`deadpool-sw2.nro`) and both shader files belong together. Ignore any note left there by an older ZIP.

## Updating

Back up `/switch/deadpool-nx-sw2/` first. Extract the latest **`-SD.zip`** to the root of the card, merging folders and replacing matching files. Leave your installed game and saves in place. Older installations can keep the game in `/switch/deadpool-nx/game/`.

If you see two Deadpool entries after upgrading from 1.0.3-nx2.1 or earlier, remove only the old launcher at `/switch/deadpool-sw2.nro`. **Keep** the larger `/switch/deadpool-nx-sw2/deadpool-sw2.nro`.

> [!IMPORTANT]
> **The port is BanhMi93P's work.** They brought *Deadpool* (Xbox 360, 2013) to the Nintendo Switch: the renderer fixes,
> the shaders, the button icons, the DLC support and everything else that makes the game play. This fork makes the same
> port compile and run on the **Switch 2**, and nothing more. If you enjoy it, thank them:
> **[github.com/BanhMi93P/deadpool-nx](https://github.com/BanhMi93P/deadpool-nx)**. To play on a **Switch 1**, use
> their version, not this one.

## State

- Based on deadpool-nx **1.0.3**. Runs on a real Switch 2 with kaiHEN, at the original's 30 fps.
- Tested on one console only, and not played to the end. DLC is untested.
- The author's intro video plays without sound.
- The SD ZIP includes precompiled shaders. You may still see a brief pause the first time a new effect appears.

## Supported game formats

The **Xbox 360** version of *Deadpool* (2013), Title ID `415608EC`. Not the PS3, PC, PS4 or Xbox One versions.

| You have | Accepted | What to do with it |
| --- | --- | --- |
| **The disc's files in a folder** (`default.xex` and `TransGame/`), about 5 GB | **Yes** | Copy the entire folder into `/deadpool-game/` |
| **The disc image** (`.iso`) | **Yes** | Copy the ISO directly into `/deadpool-game/` |
| The disc image in a `.7z`, `.zip` or `.rar` | After unpacking | Extract the ISO from the archive and copy it into `/deadpool-game/` |
| A game downloaded to an Xbox 360 (a folder with `.data` files) | No | Only the disc's files work |
| DLC, as the Xbox 360 keeps it | Untested | See [README-switch1.md](README-switch1.md#dlc) |

### Extracting the disc yourself (optional)

The launcher can unpack the ISO on the console. If you prefer, you can extract it on your computer first. This reduces the space needed on your card to about 7 GB.

1. Get [extract-xiso](https://github.com/XboxDev/extract-xiso/releases) for your system.
2. In a terminal, in the folder with your ISO:

   ```sh
   extract-xiso -x Deadpool.iso
   ```

   It makes a folder `Deadpool` next to the ISO, and leaves the ISO as it is.
3. Check that `default.xex` and `TransGame/` are directly inside that folder. `$SystemUpdate` is not needed and can be deleted.
4. Copy the folder to the SD card as `/deadpool-game/Deadpool/`, without the ISO.
5. Open **Deadpool** from the Homebrew Menu and press **A**. The installer moves the extracted files into `/switch/deadpool-nx-sw2/game/`. Leave the installed files there.

## Optional source build

Skip this section if you used the SD ZIP. These instructions are for building the port yourself.

<details>
<summary>Optional build from source on Linux or WSL</summary>

For a source build, use a Switch 2 with [kaiHEN](https://github.com/ouncebrew), your own Xbox 360 copy of the game extracted to a folder
(`default.xex` and `TransGame/`, Title ID `415608EC`), and a PC with [Docker](https://www.docker.com) and plenty
of free disk space. To prepare the folder from an ISO for this build, use `extract-xiso -x Deadpool.iso`
([extract-xiso](https://github.com/XboxDev/extract-xiso)). `$SystemUpdate` is optional.

**1. Get the source and the toolchain** (the image takes a while the first time)

```sh
git clone https://github.com/Hope-Goblin/DeadpoolNx2 && cd DeadpoolNx2
docker build -t deadpool-sw2 switch2/docker
```

**2. Build the program from your game**

```sh
docker run --rm -it -v "$PWD:/port" -v "/path/to/your/game:/game:ro" deadpool-sw2 bash switch2/make.sh
```

If it stops, run it again and it goes on from there. `-e JOBS=2` uses less memory.

**3. Convert the shaders.** Download the **v1.0.3** release zip from
[BanhMi93P's releases](https://github.com/BanhMi93P/deadpool-nx/releases) into this folder. Its `deko3d_glsl.bin` does not
work as it is on this build (missing graphics), so convert it:

```sh
docker run --rm -v "$PWD:/port" deadpool-sw2 python3 switch2/shaders/convert_release_shaders.py \
    THE-RELEASE.zip out/sd/switch/deadpool-nx-sw2/deko3d_glsl.bin
```

**4. Optional, recommended: compile the shaders on the PC** (about 29,000; roughly 40 minutes on two cores)

```sh
docker run --rm -v "$PWD:/port" deadpool-sw2 python3 switch2/shaders/build_shader_cache.py \
    out/sd/switch/deadpool-nx-sw2/deko3d_glsl.bin out/sd/switch/deadpool-nx-sw2/deko3d_shaders_sw2_f1471.bin
```

**5. Copy to the SD card**: the contents of `out/sd` to its root, and your disc image into `deadpool-game`.

```text
/switch/deadpool-nx-sw2/
  deadpool-nx-sw2.nro                the launcher, which the Homebrew Menu shows
  deadpool-sw2.nro                   the program, which the launcher starts
  deko3d_glsl.bin                    (step 3)
  deko3d_shaders_sw2_f1471.bin       (step 4; the console adds to it)
/deadpool-game/
  Deadpool.iso                       your disc image, or the folder with its files
```

Keep a copy of `out/sd` for future installations, and do not share it: it is made from your copy of the game. Follow the launch instructions at the top of this page.

</details>

> [!WARNING]
> **Never start the Switch 1 `deadpool.nro` on a Switch 2.** Switch 1 programs of this kind can freeze the console.

Controls, languages, settings and DLC are as in BanhMi93P's own README, kept here unchanged:
**[README-switch1.md](README-switch1.md)**. Its folders and downloads are for the Switch 1.

## What was changed

Changes made in December 2026 by HopeGoblin, with Claude (Anthropic's AI) writing the code. All of them are in the commits
after BanhMi93P's `34b31809`; what differs and why is in [switch2/README.md](switch2/README.md). In short: memory
without address mapping, drako3d in place of deko3d, shaders compiled for the Switch 2's GPU, and the toolchain.

Problem on a Switch 2? Report it **here**, not to BanhMi93P.

## Credits

- **[BanhMi93P](https://github.com/BanhMi93P/deadpool-nx)**: the Deadpool port this is built on.
- **[brendongl](https://github.com/brendongl/blur-nx)**: the Switch 2 layer, first made for blur-nx.
- **[RAM-1EL](https://github.com/RAM-1EL/murasama)**: murasama, the other source of that layer.
- **[ouncebrew](https://github.com/ouncebrew)**: libounce, ounce-devkit, drako3d, drakotools and uam2. Without them
  there is no Switch 2 homebrew like this.
- **[ChanseyIsTheBest](https://github.com/ChanseyIsTheBest)**: `renut_nx_ultimate_base` and blur-nx, the base of both.
- Tom Clay (ReXGlue), the Xenia team, masterspike52 (reNut), StevensND, hedge-dev, renderbag, fincs, devkitPro and
  switchbrew: the [original credits](README-switch1.md#credits) apply in full.
- **High Moon Studios and Activision**: the game.

## Legal

GPL-3.0 ([LICENSE](LICENSE)), as the original; the SDK keeps its BSD-3-Clause license, and other parts theirs
([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)). Two of the original's files, `app/src/boot_sec.cpp` and `.h` (its
intro video), carry their own "Proprietary" header; they are BanhMi93P's.

Unofficial and fan-made. No affiliation with Activision, Marvel, High Moon Studios, Microsoft or Nintendo. "Deadpool" is a
trademark of Marvel Characters, Inc. You need your own legally obtained copy of the game. Homebrew is at your own risk
and can get a console banned.
