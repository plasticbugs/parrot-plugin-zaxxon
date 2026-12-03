#!/bin/sh
# build_pic.sh OUT [CFLAGS...] -- the Mac's picture host (pic_host.c)
set -e
here=$(cd "$(dirname "$0")" && pwd); r=$here/../..; out=$1; shift
cc -O2 -Wall -Wextra -DARC_ROMS_NO_CARD "$@" -I"$r/src" -I"$here" -I"$r/lib" -I"$r/sdk/firmware/revc/sdk" -I"$r/tools/mame-compare" \
    "$here/pic_host.c" "$r/src/zx.c" "$r/src/zxpic.c" "$r/src/zxgame.c" "$r/src/zxsnd.c" "$r/lib/z80/z80.c" "$r/lib/arcade/arcroms.c" "$r/lib/arcade/arcscreen.c" \
    "$r/lib/arcade/arclist.c" "$r/lib/arcade/arcdac.c" "$r/sdk/firmware/revc/sdk/swzip.c" -o "$out"
