# Zaxxon: The 1982 arcade game Zaxxon on the ColecoVision, run from your own ROM set.
#
#   cmake -B build -G Ninja -DPICO_SDK_PATH=$HOME/pico-sdk
#   ninja -C build                     -> build/ZAXXON.CVP
#
# and copy the .CVP into the card's /PLUGINS folder (docs/getting-started.md).
# Made by tools/new-plugin.py.
cmake_minimum_required(VERSION 3.13)
include(cmake/parrotcart.cmake)
project(zaxxon C CXX ASM)
parrotcart_init()

# The same source makes the same file, whenever and wherever it's built (your
# Mac today, GitHub's release build tomorrow): __DATE__ and __TIME__ come from
# SOURCE_DATE_EPOCH, fixed here (2026-12-03).
set(BUILD_EPOCH 1796256000)
set(CMAKE_C_COMPILER_LAUNCHER ${CMAKE_COMMAND} -E env SOURCE_DATE_EPOCH=${BUILD_EPOCH})
set(CMAKE_CXX_COMPILER_LAUNCHER ${CMAKE_COMMAND} -E env SOURCE_DATE_EPOCH=${BUILD_EPOCH})

add_executable(zaxxon src/main.c src/zxgame.c src/zx.c src/zxpic.c src/zxsnd.c
    ${PARROTCART_DIR}/lib/arcade/arclist.c ${PARROTCART_DIR}/lib/arcade/arcdac.c
    ${PARROTCART_DIR}/lib/arcade/arcscreen.c ${PARROTCART_DIR}/lib/arcade/arcroms.c
    ${PARROTCART_DIR}/lib/dips/dips.c ${PARROTCART_DIR}/lib/dips/dipscard.c
    ${PARROTCART_SDK}/sdk/swzip.c)
# (the board, the picture and the lists: everything that runs each TV frame)
set_source_files_properties(src/zx.c src/zxpic.c src/zxgame.c ${PARROTCART_DIR}/lib/arcade/arcscreen.c
    PROPERTIES COMPILE_OPTIONS "-O3;-fno-data-sections")
target_compile_definitions(zaxxon PRIVATE Z80_COMPACT=1 Z80_NO_TRACE=1)   # (12 KB less code than the core's usual build)
parrotcart_frames(zaxxon)           # plain lists, one a TV frame: tones and noise, no samples

# The features (docs/features.md). Each one links its code, sets up the
# USB port with only what it needs, and puts its flag in the .CVP's USES:
#   PADS KEYBOARD MOUSE MIDI_IN   the USB port as a host, through a powered hub
#   MIDI_OUT                      the USB port as a MIDI device, on a computer
#   PSRAM                         the 8 MB PSRAM
#   CARD                          the card: files and saves (a plugin with
#                                 OPENS needs it to read its file)
# To add one later, add its word here and its code to src/main.c.
cvcart_features(zaxxon PADS PSRAM CARD)

# The plugin (docs/plugin-rules.md): the ID is yours for good; the version
# is the release's tag without its v. The menu asks for the ROM set it
# NEEDS, and makes the DIP page's file beside it (USES dips).
cvcart_plugin(zaxxon ID parrotcart.zaxxon NAME "Zaxxon" VERSION 0.1.1 BY "Parrot Cart"
              NEEDS /ARCADE/zaxxon.zip USES dips
              ICON src/icon.txt README CART-README.md FILE ZAXXON.CVP)
