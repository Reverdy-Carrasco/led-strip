# led strip

An [open-field](https://github.com/LaP0573/open-field) pack for the OP-1 Field (OS 1.7.3). Waves of light on the side LEDs while your OP-1 talks to a computer: red up when it receives, white down when it sends.

<img src="picture.png" alt="The LED strip, a red wave going up and a white wave going down" width="300">

## What it does

While MTP is open:

- The lowest red LED pulses twice a second, the top white one once a second, in step.
- When the unit receives a file, red waves run up. When it sends one, white waves run down. They last as long as the copy.
- The mode opens and closes with one wave of each. Then the LEDs show the volume again.

It also fixes a bug of the original OS: opening MTP or disk mode during playback left the LEDs frozen as they were.

In disk mode, the LEDs pulse but do not follow the copies: the pack stays away from the disk's data. Browsing folders makes no wave.

## Install

The pack needs open-field's base pack (`base.pack`).

1. Copy [`out/led strip.pack`](out/led%20strip.pack) into `packs/`, in MTP mode.
2. Restart the unit.

If the unit does not start, hold `Help` at boot to disable all packs, then delete the file.

## State

**Version 1, 29 December 2026.** Validated on an OP-1 Field, in MTP and in disk mode. Also checked in the [op1emu](https://github.com/atticusmas/op1emu) emulator with base 88, with real MTP copies, alone and next to eleven other packs.

**Disk mode** has a bug of its own in OS 1.7.3, with or without this pack: it can damage the files you copy and delete your presets. Install [disk mode fix](https://github.com/Reverdy-Carrasco/disk-mode-fix) before you use it.

## How it works

The 14 LEDs are independent, with 256 levels each. The OS sends them to the keyboard controller in one message. The pack keeps the time of the OS's own level meter, which runs with the audio, so the waves stay smooth while USB connects.

It changes four places of OS 1.7.3:

| Address | Role |
|---|---|
| `0x8c0c75c8` | MTP or disk mode opens: the waves start |
| `0x8c0d8970` | The level meter's turn, every 29 ms: the waves move on |
| `0x8491aae8` | MTP reads a file: marks it, then calls the OS's function |
| `0x8491aaec` | MTP writes a file: same |

## Build

In an open-field checkout with the open-xy toolchain, copy `examples/led-strip/` into its `examples/`, then:

```bash
python3 -I tools/table_build.py --profile examples/led-strip/profile.json --all
python3 -I tools/pack_build.py card \
    --recipe examples/led-strip/recipe.json \
    --out examples/led-strip/led-strip_card.s
python3 -I tools/pack_build.py build3 \
    --recipe examples/led-strip/recipe.json \
    --profile profiles/op1f-1.7.3.json \
    --out "out/led strip.pack"
```

Built with open-field commit `f30430a` and open-xy commit `f10f6bd`.

No firmware binary is in this repository.

## License

MIT, see [LICENSE](LICENSE). By Reverdy-Carrasco, on top of [open-field](https://github.com/LaP0573/open-field).
