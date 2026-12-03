#!/bin/sh
# build_host.sh OUT -- zx_host, the board on the Mac
set -e
kit=$(cd "$(dirname "$0")/../.." && pwd)
cc -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -Wno-unused-label -Wno-unused-variable -Wno-unused-but-set-variable ${ZX_CFLAGS:-} -DARC_ROMS_NO_CARD \
    -I"$kit/src" -I"$kit/lib" -I"$kit/tools/mame-compare" -I"$kit/sdk/firmware/revc/sdk" \
    "$kit/test/zx/zx_host.c" "$kit/src/zx.c" "$kit/lib/arcade/arcroms.c" "$kit/lib/resnet/resnet.c" "$kit/sdk/firmware/revc/sdk/swzip.c" \
    -lm -o "$1"
