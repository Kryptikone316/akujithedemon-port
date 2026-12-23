#!/bin/sh
set -u

PORT_DIR=/mnt/sdcard/roms/ports/akujithedemon
cd "$PORT_DIR"
rm -f /mnt/sdcard/cubegm/port_error.txt

# Output goes to log.txt, ending with an exit code line. The previous run's log is kept as log.prev.txt, and the
# log of any run shorter than 10 seconds (a launch that dropped back to the front-end) as log.short.txt.
[ -f log.txt ] && cp log.txt log.prev.txt
: > log.txt
rc=0
t0=$(date +%s)
"$PORT_DIR/akuji.mipsel" "$PORT_DIR/gamedata" < /dev/null >> log.txt 2>&1 || rc=$?
echo "EXIT CODE: $rc" >> log.txt
t1=$(date +%s)
if [ $((t1 - t0)) -lt 10 ]; then cp log.txt log.short.txt; fi
exit "$rc"
