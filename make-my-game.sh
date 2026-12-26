#!/bin/bash
# Run by "MAKE MY GAME.bat" in the image of switch2/docker. /source: this download, read only; /port: a volume of Docker's
# with a copy of it, where the build goes; /game: the player's game, read only; /result: the "out" folder.
set -euo pipefail
S=out/sd/switch/deadpool-nx-sw2
# another version of the source: copied again. Otherwise the files keep their times, and only what is missing is built
key=$(cd /source && find app/src switch2 tools -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum | sha256sum | cut -d' ' -f1)
if [ "$(cat /port/.copied 2>/dev/null)" != "$key" ]; then
    echo "=== Copying the source to where it builds fast (some minutes)"
    tar -C /source --exclude=./out --exclude='./*.zip' -cf - . | tar -C /port -xf - --no-same-owner
    echo "$key" > /port/.copied
fi
cd /port
bash switch2/make.sh
if [ ! -s $S/deko3d_glsl.bin ]; then
    echo; echo "=== The shaders, from $SHADERS"
    python3 switch2/shaders/convert_release_shaders.py "/source/$SHADERS" $S/new.bin && mv $S/new.bin $S/deko3d_glsl.bin
fi
echo; echo "=== Compiling the shaders, so that the console does not have to (about 40 minutes the first time)"
python3 switch2/shaders/build_shader_cache.py $S/deko3d_glsl.bin $S/deko3d_shaders_sw2_f1471.bin
mkdir -p /result/sd
rm -f /result/sd/switch/deadpool-sw2.nro      # the launcher's place before 1.0.3-nx2.2
cp -r out/sd/switch out/sd/deadpool-game /result/sd/
