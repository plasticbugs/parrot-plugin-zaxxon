#!/bin/sh
# bench.sh ZAXXON.ZIP OUT [LISTS] [armcount.py's options] -- what the lists of
# the recorded game (play1.txt) cost on the cart's M33. armcount's Python
# is ARMCOUNT_PY, or ~/armcount-venv's (docs/testing.md).
set -e
here=$(cd "$(dirname "$0")" && pwd); r=$(cd "$here/../.." && pwd)
zip=${1:?usage: bench.sh ZAXXON.ZIP OUT [LISTS] [options]}; out=${2:?usage: bench.sh ZAXXON.ZIP OUT [LISTS] [options]}; lists=${3:-18000}
[ $# -ge 3 ] && shift 3 || shift 2
python3 "$here/inputs.py" "$here/${ZX_PLAY:-play1.txt}" "$out/play.bin"
l=$r/lib
# the files and their flags as CMakeLists.txt has them
"$r/tools/armcount/build.sh" "$out/bench.elf" "$here/bench.c" "$r/src/zxsnd.c" "$l/arcade/arclist.c" "$l/arcade/arcdac.c" \
    "$l/arcade/arcroms.c" "$r/sdk/firmware/revc/sdk/swzip.c" \
    --hot "$r/src/zx.c" "$r/src/zxpic.c" "$r/src/zxgame.c" "$l/arcade/arcscreen.c" -- -O3 -I"$r/src" -DZ80_COMPACT=1 -DZ80_NO_TRACE=1 -DARC_ROMS_NO_CARD
"${ARMCOUNT_PY:-$HOME/armcount-venv/bin/python3}" "$r/tools/armcount/armcount.py" "$out/bench.elf" \
    --load bench_data="$zip" --load bench_play="$out/play.bin" --lists "$lists" --from 2 "$@"
