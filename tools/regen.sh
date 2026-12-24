#!/bin/sh
# regenerate gen/objs.c from the decompile; functions listed with -x are hand-written (src/world.c, src/hud.c, src/gen_fix.c)
cd "$(dirname "$0")/.." || exit 1
python3 tools/gen.py gen/objs.c 457000-461f00 45114c 451164 45117c 4513e0 456b4c 456e0c \
  -x4608bc -x461ba8 -x458138 $(cat tools/skip.txt 2>/dev/null) "$@"
