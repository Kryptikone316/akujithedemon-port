#!/bin/bash
# package.sh: assembles the download in dist/ (the game itself is NOT included: the player supplies it).
# Needs ./build_sf3500.sh first, and english.ovl (tools/mkoverlay.py, from the Japanese and English folders).
set -euo pipefail
cd "$(dirname "$0")"
VERSION=${VERSION:-0.1.0}
BIN=build-sf3500/akuji.stripped.mipsel
FONT=${FONT:-/usr/share/fonts/liberation-fonts/LiberationSans-Regular.ttf}
[ -f "$BIN" ] || { echo "build first: ./build_sf3500.sh" >&2; exit 1; }
mkdir -p dist
STAGE=$(mktemp -d dist/stage.XXXXXX)
P=$STAGE/akujithedemon
mkdir -p "$P/gamedata" "$P/licenses" "$STAGE/.res"
cp "package-src/Akuji the Demon.sh" "$STAGE/"
cp "$BIN" "$P/akuji.mipsel"
cp package-src/run.sh package-src/README.txt package-src/NOTICE.md package-src/boxart.png "$P/"
cp package-src/licenses/*.txt "$P/licenses/"
mkdir -p "$P/lang"; for f in lang/*.txt lang/*.ttf; do cp "$f" "$P/lang/"; done
cp english.ovl "$P/"; cp soundfont/TimGM6mb.sf2 "$P/soundfont.sf2"; cp "$FONT" "$P/font.ttf"
cp package-src/boxart.png "$STAGE/.res/Akuji the Demon.png"
echo "Copy the game's download (akuji.zip or akuji_ver101.zip) into this folder. See ../README.txt." > "$P/gamedata/PUT-THE-GAME-HERE.txt"
chmod +x "$STAGE/Akuji the Demon.sh" "$P/run.sh" "$P/akuji.mipsel"
OUT=dist/akuji-the-demon-sf3500-v$VERSION.zip
rm -f "$OUT"
python3 -I - "$STAGE" "$OUT" <<'PY'
import os, sys, zipfile
stage, out = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
    for root, dirs, files in os.walk(stage):
        dirs.sort()
        for name in sorted(files):
            path = os.path.join(root, name)
            z.write(path, os.path.relpath(path, stage))
PY
echo "$OUT ($(stat -c %s "$OUT") bytes); unpacked copy in $STAGE"
