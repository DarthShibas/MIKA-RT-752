<img src="images/icon.png" width="128" alt="MIKA">

# MIKA v2.8 for the Radtel RT-752

Free, open-source firmware for the Radtel RT-752, written from scratch. Independent and unofficial: not made or endorsed by Radtel.

**This is a personal project.** Anyone is welcome to use it, at their own risk.

> **How far it is tested.** v2.7 runs on one real radio: it was installed, read and written there, and the list SHTF 200
> went in as a zone. The zone for each side and the new menu of v2.8 have run in an emulator. Receiving, transmitting on 2 m, 1.25 m and
> 70 cm, FM radio, RDS, scan and the themes were tried one by one; VOX and the recorder weren't. Every version is tested in an
> emulator. Make the full backup first: it brings the old firmware back. Try receiving first, then transmit briefly on low power into a
> dummy load or a good antenna.

![Start picture, main screen with a zone on A and on B, receiving, channel list, the menu with its groups, settings and choices, spectrum, weather radio, FM radio and key list](images/screens.png)

## Highlights

- **999 channels, shared by A and B**, instead of 256 for each side. Names, zones, and a channel list on the screen
- **A zone for A and another for B,** such as LOCAL and SHTF, with the names on the screen. A channel can be in none, one or two of the ten zones
- **A menu that is easy to read:** groups, large letters, and a list of all the choices for each setting
- **Spectrum** of one whole band at a time. UP and DOWN go from signal to signal, not to noise, and play what is there
- **FM broadcast with RDS:** 40 stations with names, the song or show, and the call letters. `#` goes from the frequency to the station list
- **Weather radio** that finds the strongest NOAA channel, and an alert that listens for the 1050 Hz tone
- **Recorder** for the calls you receive, up to about 4 minutes 45 seconds, and **VOX**
- **Copy frequency:** finds the frequency and the CTCSS or DCS tone of a radio that transmits close by
- **Twelve color themes**, and a very dim standby screen
- **The same buttons, settings and three powers** as every MIKA and KITSUNE radio. Every button can be changed
- **Hold PTT and switch on** to update, and only then. The lamp shows reading, writing and scanning

![Receiving in all twelve themes](images/themes.png)

### 999 channels

| | Radtel's firmware | MIKA |
|---|---|---|
| Side A | its own 256 channels | all 999 |
| Side B | another 256 channels | all 999 |
| Different channels in all | 512 | **999** |

Either side can be on any channel, also both on the same one. A channel is saved once and works on A and on B. The channels that were
on the radio are copied into the new list when MIKA first starts: 1-250 were side A and 251-500 side B, 501-506 the last six of A and
507-512 the last six of B. Radtel's own firmware still finds its lists as they were.

### Everything else

- Spectrum bands: 10 m, 6 m, FM radio, aircraft, 2 m, two emergency service bands, weather, 1.25 m, 70 cm, GMRS, 33 cm, 23 cm
- FM wide and narrow, AM on the air band, 18 to 660 and 840 to 1300 MHz receive. The radio is made for 136 to 174 and 400 to 480 MHz:
  expect weaker reception elsewhere
- CTCSS and DCS, automatic repeater shift by the US band plan, listening on a repeater's input, last heard, DTMF codes, roger beep
- Each channel can be set to receive only, or to receive and transmit, on the radio and in KITSUNE CPS
- The radio starts in the zones you chose last. Typing a channel number works outside them too
- Scan goes on after the signal, after 5 seconds, or stays. UP and DOWN go on in that direction, EXIT ends it where it is
- Both sides on one screen, S meter, transmit clock, five brightness levels, five microphone levels, vibration
- Dual watch, battery saver, transmit time limit, busy lock, quiet tail, key lock, menu time out, PTT for side B

## New in v2.8

- **A and B have a zone each,** such as LOCAL on A and SHTF on B. Hold yellow right, or go to menu 16, for the zone of the side in use: the
  screen says Zone A or Zone B. UP, DOWN, the channel list and the scan stay in the zone of their side. After the update both start in the
  zone you had
- **The name of the zone is on each side** of the main screen, and All channels when none is chosen. While a side receives or transmits, its
  meter is there. A plus means that the channel is in another zone too. It is dimmed on a channel outside the zone
- **New menu, in groups:** Channel, Receiving, Transmitting, Sounds, Screen, Buttons, About. Larger letters, and the setting you are on shows
  its value just as large
- **Lists of choices:** MENU shows all there is to choose, with a mark at the one that is set. UP and DOWN go through them, MENU takes one, EXIT
  leaves it as it was. Settings with only On and Off change at once
- **Tones can be typed:** 885 for 88.5 Hz, 023 for D023N. The zones of a channel are a list to tick
- The numbers of the settings are the same as before. Typing one in the menu goes straight to it. Yellow left and right turn a page in the lists,
  held EXIT closes the menu
- KITSUNE CPS 2.92 has a zone for each side on its Settings page. An older one sets only the zone of A
- Tested in an emulator, not on a real radio yet

All versions are in [CHANGELOG.md](CHANGELOG.md).

## Install

1. Get [KITSUNE CPS](https://github.com/DarthShibas/KITSUNE-Amateur-Radio-CPS) for the Mac and choose **Radtel RT-752**.
2. Open **Firmware** and make the full backup, with the radio switched on normally.
3. **Update mode:** switch off, hold **PTT**, and switch on. The screen says FIRMWARE UPDATE. A radio that still has Radtel's firmware is
   just switched on. Switched on normally, MIKA refuses an update.
4. Choose **Install MIKA v2.8**. The factory's loader writes it, with a dark screen.

**If an update broke off**, or the radio doesn't start: switch off, hold **PTT and both side keys**, and switch on. That mode is never
overwritten, so an update can always be repeated.

**Going back:** in the same place, choose **Install another .bin** and take your full backup.

## Buttons and settings

These are the standard ones. The Buttons page of KITSUNE CPS and the group Buttons in the menu change most of them.

| Key | Press | Hold |
|---|---|---|
| Side key 1, upper | Power | Spectrum |
| Side key 2, lower | Weather | Monitor |
| Top left (one bar), MENU | Menu | List of what the keys do when held |
| Top right (two bars), EXIT | Back; switch between A and B | DTMF code |
| Yellow left | Channel list | FM broadcast |
| Yellow right | Switch between A and B | Zone of the side in use |
| Round pad, knob | Channel or frequency | Keeps going |
| `*` | Scan | Lock the keys |
| `#` | Channels or VFO | Listen on the repeater's input |
| 0-9 | Channel number, or frequency in kHz (146520) | 0 FM broadcast, 1 scan, 2 switch A/B, 3 channels or VFO, 4 copy frequency, 5 weather, 6 power, 7 VOX, 8 listen on the repeater's input, 9 last heard |

**In the spectrum:** UP and DOWN next signal, 2 and 5 band, 6 and 9 the level a signal must have, 3 FM or AM, 7 lets go of a signal,
MENU takes it along, EXIT leaves.

**In the FM radio:** UP, DOWN and the knob tune, or go through the list; held, they look for a station. `*` the next one up, `#` list or
frequency (in the list, its number is at the top right), MENU saves or removes, digits type a frequency, EXIT or hold 0 leaves. The yellow keys always go through the list.

**In the menu:** UP, DOWN and the knob move, MENU goes in, shows the choices and takes one, EXIT goes back, held it closes the menu. Yellow left and
right turn a page; in the list of groups, yellow right switches between A and B, for the settings of the channel and the zone. Digits go to
a setting by its number, which is at the top right and behind the setting in KITSUNE CPS. For a tone they are the tone, for Save to channel the channel.

All settings are in the radio's menu and in KITSUNE CPS, in the same groups.

## Transmit power

| | Low | Medium | High |
|---|---|---|---|
| 2 m | 1 W | 5.75 W | **11.5 W** |
| 70 cm | 1 W | 4.25 W | **8.5 W** |
| 1.25 m | up to 0.24 W on any of them: the radio has no power stage for this band | | |

Low is 1 W, Medium half of High, and High all the radio has, as on every MIKA and KITSUNE radio. Nothing else can be chosen. Bold is
measured on one radio with a full battery. Low and Medium are calculated from measurements.
GMRS channels 8 to 14 (467.5625 to 467.7125 MHz) always transmit narrow and stay under half a watt, 0.29 to 0.3 W measured, as FCC
95.1767 asks.

## When it transmits

- The VFO transmits in 144-148, 222-225 and 420-450 MHz and on the 30 GMRS channels. Channels may use 136-174, 222-225 and 400-480 MHz
- 33 cm and 23 cm only receive
- Channels outside the US amateur bands and GMRS only receive, until you set **Allow** to Receive + transmit for that channel: menu 15,
  or the Channels page of KITSUNE CPS. It works the other way too: any channel can be set to receive only
- Never on the air band, in AM or on the US weather channels
- If the program crashes or hangs, the transmitter goes off and the radio restarts within 2 seconds

Transmit only where you are licensed to.

## What it can't do

- No voice prompts
- No scrambler: it isn't allowed on the amateur bands
- No digital voice: this is an analog radio
- Frequencies from 1000 MHz can't be typed. The spectrum goes there, and channels from the CPS
- With VOX on, dual watch and the battery saver pause: the radio has to listen to the microphone all the time
- How the lamp behaves while the factory's loader writes the firmware is up to that loader

## Build

`source/build.sh` makes the same file as in `firmware/`, byte for byte, with clang 18. `source/emulator` runs a firmware image on
the computer; `source/tools/test.py` checks the transmitter's safety rules, the powers and the keys with it, `cable.py` reading and
writing, `zones.py` the zones, `menu.py` the menu, and `sounds.py` the beeps (it also needs the firmware file of v2.1). No backup of a radio is needed: `fixture.py` makes up the memory.

```
gcc -O2 -w -o emu752 source/emulator/emu752.c -lm
python3 source/tools/fixture.py mcu.bin spi.bin firmware/MIKA_v2.8_RT-752.bin
python3 source/tools/test.py ./emu752 mcu.bin spi.bin
python3 source/tools/cable.py ./emu752 mcu.bin spi.bin
```

`tools/check_page.py` checks that this page belongs to the current version.

## The other radios

| Radio | Firmware |
|---|---|
| The Mac program for all of them | [KITSUNE-Amateur-Radio-CPS](https://github.com/DarthShibas/KITSUNE-Amateur-Radio-CPS) |
| Radtel RT-752 | [MIKA-RT-752](https://github.com/DarthShibas/MIKA-RT-752) |
| Radtel RT-890 | [MIKA-RT-890](https://github.com/DarthShibas/MIKA-RT-890) |
| Radtel RT-4D | [KITSUNE-RT-4D](https://github.com/DarthShibas/KITSUNE-RT-4D) |
| KSUN UV60D (Quansheng UV-K5) | [KITSUNE-UV-60D](https://github.com/DarthShibas/KITSUNE-UV-60D) |
| MIKA ATS25X1, a receiver | [MIKA-ATS25X1](https://github.com/DarthShibas/MIKA-ATS25X1) |

## License

Apache License 2.0. See `LICENSE` and `NOTICE.txt`.
