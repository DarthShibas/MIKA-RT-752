<img src="images/icon.png" width="128" alt="MIKA">

# MIKA v2.13 for the Radtel RT-752

Free, open-source firmware for the Radtel RT-752, written from scratch. Independent and unofficial: not made or endorsed by Radtel.

**This is a personal project.** Anyone is welcome to use it, at their own risk.

> **How far it is tested.** v2.12 runs on one real radio. Receiving, transmitting on 2 m, 1.25 m and 70 cm, VOX, FM radio, RDS, weather
> alert, scan, the themes, the zone for each side, the menu, the recorder, the vibration, and reading and writing were tried there one by
> one, and the power was measured. The new way the spectrum works in v2.13 has run in an emulator. Make the full backup first: it brings
> the old firmware back. Try receiving first, then transmit briefly on low power into a dummy load or a good antenna.

![Start picture, main screen with a zone on A and on B, receiving, channel list, the menu with its groups, settings and choices, spectrum, weather radio, FM radio and key list](images/screens.png)

## Highlights

- **999 channels, shared by A and B**, instead of 256 for each side. Names, zones, and a channel list on the screen
- **A zone for A and another for B,** such as LOCAL and SHTF, with the names on the screen. A channel can be in none, one or two of the ten zones
- **A menu that is easy to read:** groups, large letters, and a list of all the choices for each setting
- **Spectrum:** scans one whole band to its end, shows it as a picture and says how many peaks there are. UP and DOWN go from peak to peak and
  play them. Held, or in another band: a new scan
- **FM broadcast with RDS:** 40 stations with names, the song or show, and the call letters. `#` goes from the frequency to the station list
- **Weather radio** that finds the strongest NOAA channel, and an alert that listens for the 1050 Hz tone
- **Recorder** for the calls you receive, up to about 4 minutes 45 seconds. KITSUNE CPS 2.95 gets them to the Mac and saves them as sound files
- **VOX,** with five levels
- **Copy frequency:** finds the frequency and the CTCSS or DCS tone of a radio that transmits close by
- **Twelve color themes**, and a very dim standby screen
- **The same buttons, settings and three powers** as every MIKA and KITSUNE radio. Almost every button can be changed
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
- Both sides on one screen, S meter, transmit clock, five brightness levels, five microphone levels
- Startup beep and key beep, each with its own switch
- Vibration when a signal comes, for half a second, one or two seconds, and at every stop of the scan
- Dual watch, battery saver, transmit time limit, busy lock, quiet tail, key lock, menu time out, PTT for side B

## New in v2.13

- **The spectrum scans the whole band, and then stops.** No signal stops it before the end. It says how far it is, and then how many peaks there are
- **UP and DOWN go from peak to peak** of the finished picture and play them, from the last one on to the first. If a peak has gone silent, it waits
  there until it comes back
- **UP or DOWN held: a new scan of the whole band,** from its start. So do 2 and 5 for another band, and opening the spectrum
- **6 and 9 go down to 0 dB,** instead of 7. At 0 dB every little peak counts
- "SEARCH" is now called "SCAN"
- Fixed: UP or DOWN pressed too early while a signal played left it at "SEARCH" for good
- Tested in an emulator, not on a real radio yet

All versions are in [CHANGELOG.md](CHANGELOG.md).

## Install

1. Get [KITSUNE CPS](https://github.com/DarthShibas/KITSUNE-Amateur-Radio-CPS) for the Mac and choose **Radtel RT-752**.
2. Open **Firmware** and make the full backup, with the radio switched on normally.
3. **Update mode:** switch off, hold **PTT**, and switch on. The screen says FIRMWARE UPDATE. A radio that still has Radtel's firmware is
   just switched on. Switched on normally, MIKA refuses an update.
4. Choose **Install MIKA v2.13**. The factory's loader writes it, with a dark screen.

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
| Round pad, knob | Channel or frequency | The pad keeps going |
| `*` | Scan | Lock the keys |
| `#` | Channels or VFO | Listen on the repeater's input |
| 0-9 | Channel number, or frequency in kHz (146520) | 0 FM broadcast, 1 scan, 2 switch A/B, 3 channels or VFO, 4 copy frequency, 5 weather, 6 power, 7 VOX, 8 listen on the repeater's input, 9 last heard |

**In the channel list:** digits jump to a channel, `*` takes it out of the scan or puts it back in, MENU goes there. In the list of recordings, MENU
plays one and stops it, and `*` deletes it.

**In the weather radio:** UP, DOWN and 1 to 7 choose the channel, and `*` keeps it silent until there is an alert.

**In the spectrum:** opening it, or another band with 2 and 5, scans the whole band once, from its lower end to its upper end. A signal doesn't
stop it. Then the picture stays, and UP and DOWN go from peak to peak and play what is there. If a peak has gone silent, it waits there until it
comes back. UP or DOWN held scans the whole band again. 6 and 9 raise and lower the red line, 3 dB each, from 0 to 40 dB above the noise: what is
above it counts as a peak. 3 FM or AM, 7 silence, MENU takes the peak along, EXIT leaves.

**In the FM radio:** UP, DOWN and the knob tune, or go through the list; held, they look for a station. `*` the next one up, `#` list or
frequency (in the list, its number is at the top right), MENU saves or removes, digits type a frequency, EXIT or hold 0 leaves. The yellow keys always go through the list.

**In the menu:** UP, DOWN and the knob move, MENU goes in, shows the choices and takes one, EXIT goes back, held it closes the menu. Yellow left and
right turn a page; in the list of groups, yellow right switches between A and B, for the settings of the channel and the zone. Digits go to
a setting by its number, which is at the top right and behind the setting in KITSUNE CPS. For a tone they are the tone, for Save to channel the channel.

All settings are in the radio's menu and in KITSUNE CPS, in the same groups.

## Transmit power

| | Low | Medium | High |
|---|---|---|---|
| 2 m | 1.1 W | 6.95 W | 12.5 W |
| 70 cm | 1.17 W | 6.65 W | 10.92 W |
| 1.25 m | 0.07 W | 0.3 W | 0.35 W |

Low is about 1 W, Medium about half of High, and High all the radio has, as on every MIKA and KITSUNE radio. Nothing else can be chosen. All of
them are measured on one radio. For 1.25 m the radio has no power stage of its own.

GMRS channels 8 to 14 (467.5625 to 467.7125 MHz) always transmit narrow, with a level of their own, because FCC 95.1767 allows only half a
watt there. It is set well below Low to stay inside that limit, and hasn't been measured, so expect a short range on these seven channels.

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
- No date or time with a recording: the radio has no clock
- Frequencies from 1000 MHz can't be typed. The spectrum goes there, and channels from the CPS
- With VOX on, dual watch and the battery saver pause: the radio has to listen to the microphone all the time
- How the lamp behaves while the factory's loader writes the firmware is up to that loader

## Build

`source/build.sh` makes the same file as in `firmware/`, byte for byte, with clang 18. `source/emulator` runs a firmware image on
the computer; `source/tools/test.py` checks the transmitter's safety rules, the powers and the keys with it, `cable.py` reading and
writing, `zones.py` the zones, `menu.py` the menu, `flicker.py` every screen for flicker, and `sounds.py` the beeps (it also needs the firmware file
of v2.1). No backup of a radio is needed: `fixture.py` makes up the memory.

```
gcc -O2 -w -o emu752 source/emulator/emu752.c -lm
python3 source/tools/fixture.py mcu.bin spi.bin firmware/MIKA_v2.13_RT-752.bin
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
