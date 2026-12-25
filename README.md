<img src="images/icon.png" width="128" alt="MIKA">

# MIKA v0.1 for the Radtel RT-752

Free, open-source firmware for the Radtel RT-752, written from scratch. Independent and unofficial: not made or endorsed by Radtel.

> **First test version. It has run in an emulator only, not yet on a real radio.** Make the full backup first: it brings the old
> firmware back. Try receiving first, then transmit briefly on low power into a dummy load or a good antenna.

![Start, transmitting, spectrum, and the twelve themes](images/screens.png)

## What's in it
- Both sides on one screen: big frequency, name, tone, shift, power and signal meter. Receiving is green, transmitting red
- Twelve color themes, the same as on the other MIKA radio, with Night Red and Night Green
- Uses the 2 x 250 channels that are already on the radio
- FM wide and narrow, AM on the air band, 18 to 580 MHz receive
- CTCSS and DCS, repeater shift, three power levels, dual watch, scan
- Spectrum with waterfall, 200 kHz to 8 MHz wide
- Battery percentage and voltage, transmit time limit, busy lock, quiet tail, key lock, side key functions, PTT for side B

## Transmitting
- The VFO transmits in 144-148 and 420-450 MHz only. Channels may use 136-174 and 400-480 MHz
- A channel saved on the radio outside the US amateur bands is receive only. The CPS can change that
- Never on the air band, in AM or on the US weather channels
- If the program crashes or hangs, the transmitter goes off and the radio restarts (within 2 seconds)

Transmit only where you are licensed to.

## Not in it yet
Voice prompts, recording, VOX, DTMF, scrambler, compander, vibration, frequency copy, busy lamp settings, dimming the light.

## Install
Use [KITSUNE CPS](https://github.com/DarthShibas/KITSUNE-RT-4D) 1.9 or newer: choose **Radtel RT-752**, open **Firmware**, make the
full backup, then choose **Install MIKA v0.1**. No keys to hold.

If the radio isn't found, or an update was interrupted: switch it off, **hold PTT and both side keys, and switch it on**. That is
the update mode. It is never overwritten, so an update can always be repeated.

**Going back:** in the same place, choose **Install another .bin** and take your full backup.

## Keys
| Key | | Held down | |
|---|---|---|---|
| UP, DOWN, knob | Channel or frequency | 1 | Scan |
| 0-9 | Channel number, or frequency in kHz (146520) | 2 | Spectrum |
| MODE | Channels or VFO; also EXIT | 4 | Power |
| A/B | Other side | 5 | Monitor |
| MENU | Menu | 7 | Night Red |
| * | Scan | 8 | Next theme |
| Side keys | Monitor, Scan (menu 20 and 21) | # | Lock |

In the spectrum: UP and DOWN move, 1 and 3 change the width, MENU tunes to the strongest signal, MODE leaves.

## Build
`source/build.sh` makes the same file as in `firmware/`, byte for byte, with clang 18. `source/emulator` runs a firmware image on
the computer; `source/tools/test.py` checks the transmitter's safety rules with it. The emulator needs a full backup of a radio.

## License
Apache License 2.0. See `LICENSE` and `NOTICE.txt`.
