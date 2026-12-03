#!/bin/sh
# compare.sh ZAXXON.ZIP OUT [attract|play1|play0|two ...] -- the board (src/zx.c)
# against MAME 0.288 (headless, as tools/mame-compare runs it), frame by
# frame: its RAM, its latches, the Z80's registers, the picture, and every
# write to the sound ports with its time; then the sounds those writes set
# off in the plugin against the driver's rules. attract: 3,600 frames with
# nothing pressed. play1: a recorded game of five minutes (zx_bot.c made it).
# play0: a short one, with planes lost. two: a game for two players, who take
# turns. Exits 1 if anything differs.
set -e
here=$(cd "$(dirname "$0")" && pwd); r=$(cd "$here/../.." && pwd)
zip=${1:?usage: compare.sh ZAXXON.ZIP OUT [attract|play1|play0 ...]}; out=${2:?usage: compare.sh ZAXXON.ZIP OUT [attract|play1|play0 ...]}; shift 2
[ $# -gt 0 ] || set -- attract play1 play0 two
mkdir -p "$out"
"$here/build_host.sh" "$out/zx_host"
cc -std=gnu11 -O2 -Wall -Wextra -I"$r/src" -I"$r/sim" -I"$r/sdk/firmware/revc/sdk" "$here/snd_host.c" "$r/src/zxsnd.c" "$r/sim/psg.c" -lm -o "$out/snd_host"
c=$r/tools/mame-compare; bad=0
for run; do
    case $run in
        attract) frames=3600 every=30 script= ;;
        play1) frames=18000 every=50 script=$here/play1.txt ;;
        play0) frames=3600 every=30 script=$here/play0.txt ;;
        two) frames=7200 every=60 script=$here/two.txt ;;
        *) echo "compare.sh: no run called $run" >&2; exit 2 ;;
    esac
    o=$out/$run; mkdir -p "$o"
    echo "== $run: $frames frames"
    "$c/mame-dump.sh" "$here/zaxxon.desc" "$o" -roms "$zip" -frames $frames -pixevery $every ${script:+-script "$script"} >"$o/mame.txt" 2>&1 || { tail -5 "$o/mame.txt"; exit 1; }
    "$out/zx_host" "$zip" "$o" -frames $frames -pixevery $every ${script:+-script "$script"}
    python3 "$c/compare.py" "$here/zaxxon.desc" "$o/mame.dump" "$o/model.dump" "$o/mame.pix" "$o/model.pix" --taps "$o/mame.taps" "$o/model.taps" || bad=1
    "$out/snd_host" triggers "$o/mame.taps" >"$o/triggers.txt"
    python3 "$here/triggers.py" "$o/mame.taps" "$o/triggers.txt" || bad=1
done
exit $bad
