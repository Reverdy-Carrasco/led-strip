# led strip

Waves of light on the side LEDs while your OP-1 talks to a computer. It also fixes the LEDs that freeze when MTP opens during playback.

## What you see

- **Connected:** the lowest red LED pulses twice a second, the top white one once a second.
- **Receiving a file:** red waves run up.
- **Sending a file:** white waves run down.
- **Opening and closing:** one wave of each.

After the last wave, the LEDs show the volume again.

## Good to know

- Browsing folders makes no wave, only copying files does.
- In disk mode, the LEDs pulse but do not follow the copies.
- Disk mode has a bug of its own, with or without this pack, that can delete your presets: install `disk mode fix` before you use it.
- There is nothing to set.
