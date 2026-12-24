#!/bin/bash
# Cross build for the Datafrog SF3500 (MIPS32r2, little endian, hard float, no SDL): ./build_sf3500.sh -> build-sf3500/akuji.mipsel
set -e
cd "$(dirname "$0")"
TC=${SF3500_TC:-$HOME/handhelds/sf3000-work/buildroot/output/host}
CC=$TC/bin/mips-mti-linux-gnu-gcc
OUT=${OUT:-build-sf3500}; mkdir -p "$OUT"
ARCH="-mips32r2 -mtune=74kc -mhard-float"
SRC="src/akuji.c src/game.c src/data.c src/world.c src/diag.c src/debug.c src/hud.c src/input.c src/script.c src/ui.c src/flow.c src/font.c src/music.c src/gfx.c src/lang.c src/fs.c src/overlay.c src/vm.c src/plat_sf3500.c src/audio.c src/sf3500/hwdisp.c src/sf3500/hwaudio.c src/sf3500/joykey.c gen/objs.c gen/dispatch.c"
$CC $ARCH -O2 -w -Isrc -Igen $SRC -o "$OUT/akuji.mipsel" -lm -lpthread -ldl
$TC/bin/mips-mti-linux-gnu-strip -o "$OUT/akuji.stripped.mipsel" "$OUT/akuji.mipsel"
ls -l "$OUT"/akuji*.mipsel
