# Zaxxon

The 1982 arcade game Zaxxon on the ColecoVision, run from your own ROM set. The plugin runs the arcade board's program as it is, and draws its picture and makes its sounds on the console.

## What it needs

- MAME's `zaxxon` ROM set, as `zaxxon.zip`. The cart's menu asks for it the first time. You can also put it on the card yourself, as `/ARCADE/zaxxon.zip`. The ROMs aren't in this repository or in the plugin.
- A USB game pad is optional. It needs a powered USB hub between it and the cart, because the cart can't power it.

## Controls

- Stick: the cabinet's flight stick. Pull back to climb, push forward to dive, left and right to turn
- Either fire button: shoot
- Keypad \* or #: put in a coin
- Keypad 1: start, one player
- Keypad 2: start, two players taking turns
- Keypad 3: the DIP switches (lives, bonus life, coins, sound)
- RESET, or both fire buttons and \* held for 2 seconds: back to the cart's menu

On a USB pad, the d-pad or left stick flies, any face button shoots, minus is the coin, plus starts, and Home opens the DIP switches. With two pads, pad 2's plus starts a game for two.

The DIP switches are kept on the card beside the ROM set, as `zaxxon.dip`. Changing one starts the game again.

## The picture

The arcade's monitor stands on its side and is taller than the console's picture. The play area is shown at 3/4 of its size in the middle of the screen. The scores, the altitude meter, the enemy count, your ships and the fuel gauge keep their own size around it.

The console has 15 colors, two to each row of 8 pixels, so the ground is simpler than the arcade's. Your plane, its shadow, the shots and the target's cross are the console's own sprites. The shadow turns dark blue over the floor's black squares, so you can always see it.

The background moves in steps of 2 pixels, up to 22 of them a second. The game itself runs at the arcade's speed.

## The sounds

The arcade board makes its sounds with analog circuits. MAME plays recordings of them, which aren't part of the ROM set and aren't included here. This plugin makes its own sounds on the console's sound chip: a zap, a siren, some alarms and a lot of noise. They start and stop when the arcade's do, but they don't sound the same.

## Credits

- How the board works, its video and what sets off its sounds: [MAME](https://github.com/mamedev/mame) 0.288's Zaxxon driver, by Nicola Salmoria and Stephane Humbert, BSD 3-Clause. The notes on its sound board are by Frank Palazzolo.
- The Z80: MAME 0.288's, by Juergen Buchmueller and Andrei I. Holub, BSD 3-Clause, from the starter kit's `lib/z80`
- Parrot Cart plugin template and SDK, by the Parrot Cart contributors, MIT: <https://github.com/plasticbugs/parrot-plugin-template>
- TinyUSB, by Ha Thach and contributors, MIT: <https://github.com/hathach/tinyusb>
- Raspberry Pi Pico SDK, BSD 3-Clause: <https://github.com/raspberrypi/pico-sdk>

Zaxxon is a trademark of its owner. This plugin isn't made or approved by them.

Source: <https://github.com/plasticbugs/parrot-plugin-zaxxon>

## License

BSD-3-Clause. See LICENSE. THIRD-PARTY.md lists the parts that came from other projects.

## Building

```sh
cmake -B build -G Ninja -DPICO_SDK_PATH=$HOME/pico-sdk
ninja -C build
```

makes `build/ZAXXON.CVP`. Copy it to `/PLUGINS/ARCADE` on the card.

| File | What |
|---|---|
| `src/zx.c` | the board: the Z80's memory, the latches, the coins, the 8255 |
| `src/zxpic.c` | its picture on the console |
| `src/zxsnd.c` | the sounds |
| `src/zxgame.c` | a list: a board frame, its picture and its sound |
| `src/main.c` | the card, the messages, the controls, the DIP page |

## Testing

`test/run.sh zaxxon zaxxon-noroms zaxxon-play zaxxon-dips` runs the plugin on a model of the console, then plays what it sent to the SDK's kernel in MAME. The last two play the game, so they need your own ROM set on a card image, and they're left out without it:

```sh
mkdir -p /tmp/card/ARCADE && cp zaxxon.zip /tmp/card/ARCADE
head -c 16 /dev/zero > /tmp/card/ARCADE/zaxxon.dip      # (the cart's menu makes this one)
tools/mkcard.sh /tmp/card /tmp/zaxxon-card.img fat32 mbr
ZAXXON_CARD=/tmp/zaxxon-card.img test/run.sh zaxxon zaxxon-noroms zaxxon-play zaxxon-dips
```

`test/zx/compare.sh zaxxon.zip OUT` compares the board with MAME 0.288, frame by frame, in the attract mode and in three recorded games. `test/zx/bench.sh zaxxon.zip OUT` counts what each list costs on the cart.
