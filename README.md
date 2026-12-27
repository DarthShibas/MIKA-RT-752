<img src="images/icon.png" width="128" alt="MIKA">

# MIKA v2.0 for the Radtel RT-752

Free, open-source firmware for the Radtel RT-752, written from scratch. Independent and unofficial: not made or endorsed by Radtel.

> **Test version.** Receiving, transmitting on 2 m, 1.25 m and 70 cm, FM radio, RDS, spectrum and scan have worked on one real radio. Its power is in the table below. Make the full backup first: it brings the old
> firmware back. Try receiving first, then transmit briefly on low power into a dummy load or a good antenna.

## 999 channels, shared by A and B

**A and B no longer have separate lists of 256 channels.** There is one list of 999, and both sides use all of it: either side can be on
any channel, also both on the same one. A channel is saved once and works on A and on B.

| | Radtel's firmware | MIKA |
|---|---|---|
| Side A | its own 256 channels | all 999 |
| Side B | another 256 channels | all 999 |
| Different channels in all | 512 | **999** |

The channels that were on the radio are copied into the new list when MIKA first starts, side A's first and then side B's.

![Start, receiving, spectrum, channel list, weather, frequency copy, key list, last heard, standby screen and themes](images/screens.png)

## New in v2.0

- **Update mode with PTT**, as on all MIKA and KITSUNE radios: hold PTT and switch on. EXIT leaves it. The factory's loader still writes the
  program itself, with a dark screen; how its lamp behaves is up to it
- **MIKA reads and writes the memory itself** when a computer asks, in the words of the factory's loader, so other programs work too. The
  screen says PC LINK
- **The lamp flashes** green while a computer reads the radio, red while it writes, and green while the radio scans. **Scan lamp** (menu 29, and in
  KITSUNE CPS) switches the last one off
- The menu numbers after 28 are one higher: buttons begin at 35

## New in v1.9

- **The buttons and settings of all MIKA and KITSUNE radios are the same now.** Side key 1 power, held spectrum; side key 2 weather, held
  monitor; hold 0 for FM broadcast and 1 to scan; `#` channels or VFO; EXIT goes back, and on the main screen between A and B
- **The first start sets them once**, so buttons and settings you had changed go back to the standard: transmit limit 3 minutes, light
  30 seconds, dual watch on, scan goes on after the signal, key beep on, roger beep, VOX and weather alert off. The squelch,
  the theme, the zone, your channels and stations stay
- **40 FM stations** instead of 30
- The top right key is called EXIT now, as on the other radios (it was MODE). It changes between A and B; `#` changes between channels and VFO
- The key that opens FM or weather when held also closes it

## New in v1.8

- **Low, Medium, High, the same on every MIKA and KITSUNE radio:** low 1 W, medium about half of high but 2.5 to 4.5 W, high all the
  radio has. Low and medium used to be the factory's levels, 1.83 and 5.35 W on 2 m, 1.28 and 4.71 W on 70 cm
- GMRS channels 8 to 14 keep their half watt, which the law sets, whatever is chosen. They show LOW there

| Meant to be | High | Medium | Low |
|---|---|---|---|
| 2 m | 11.5 W | 4.5 W | 1 W |
| 70 cm | 8.5 W | 4.25 W | 1 W |

High is measured. Medium and low are calculated from the measurements below and wait for a meter. On 1.25 m the radio hasn't got a watt.

## New in v1.7

- The half-watt level of the GMRS channels at 467.5625 to 467.7125 MHz is higher: it measured 0.11 W, and now 0.29 to 0.3 W

## New in v1.6

- **GMRS power.** Measured on a real radio, low power on 70 cm is 1.28 W. That is too much for the seven channels at 467.5625 to
  467.7125 MHz, which allow half a watt (FCC 95.1767). They now have a level of their own below it, shown as 0.5 W, and always
  transmit narrow. The seven at 462.5625 to 462.7125 MHz, for 5 watts, use mid at most

### Measured power, up to v1.7

One radio, full battery, with the factory's own levels:

| | High | Mid | Low |
|---|---|---|---|
| 2 m | 11.5 W | 5.35 W | 1.83 W |
| 1.25 m | 0.24 W | 0.15 W | 0.06 W |
| 70 cm | 8.5 W | 4.71 W | 1.28 W |

The radio has no power stage of its own for 1.25 m: the 2 m one does it, as with Radtel's firmware.

## New in v1.5

- **30 FM stations with names** instead of ten presets; those are taken over at the first start. KITSUNE CPS has them on its FM memory
  page. A station saved on the radio gets its call letters if it sends RDS
- **FM radio has the same keys on all MIKA and KITSUNE radios:** UP and DOWN tune by 0.1 MHz, held they look for a station, `*` looks
  for the next one up, `#` changes to the list and back, MENU saves the station or takes it out, digits type a frequency
- **Spectrum:** a new band, FM RADIO. It shows the stations, plays them through the FM chip, and MENU goes on with the FM page

## New in v1.4

- **VOX** (menu 38): speaking switches the transmitter on. Five levels, 5 for a quiet voice; menu 39 sets how long it stays on after
  the last word. It doesn't start while something is received, in the menu, or on a channel that only receives, and it stops after
  the TX time limit, or after 3 minutes without one. With VOX on, dual watch and the battery saver rest
- **Recorder** (menu 40): records the calls you receive, with the channel's name, up to about 4 minutes 45 seconds in all. When it
  is full, the oldest go. Listen to them in menu 41: MENU plays, `*` deletes. Overs less than 2.5 seconds apart are one recording
- Both, and the list, can be put on any button

## New in v1.3

- **RDS shows only real stations.** Without RDS, or with a weak signal, the FM chip finds data in the noise, and random call letters
  and kinds of program appeared. Now nothing is shown until the same station number has come several times, and a name only when it
  has come twice

## New in v1.2

- **Settings are saved at once.** Up to v1.1 it took about four seconds, so a theme or another setting was lost when the radio was
  switched off sooner, and the start screen came up in the old theme. Every save is now read back and checked

## New in v1.1

- **Scan:** when it stops on a station, the knob or UP and DOWN go on scanning in that direction. EXIT (top right) ends the scan on
  the station that is heard, or else on the channel it is at. The scan waits while a key is held
- **RDS:** a station's name changes as a whole instead of letter by letter. When a station sends pieces of its text in place of a
  name, the call letters are shown. The text is complete sooner
- Spectrum: the first picture of a band is at the right height at once

## New in v1.0

- **Spectrum repaired.** It read the signal meter before the meter had settled on the new frequency, so the bars jumped. Now it
  measures how long the meter needs on each band, holds the receiver's gain still, and the scale and the red line stand still too
- The scan shows every channel. Before, it stopped at all of them but drew only every fourth one
- The 70 cm band of the spectrum is 420 to 480 MHz. 33 cm and 23 cm are new
- Transmits on 1.25 m, 222 to 225 MHz, with the VHF power stage, as Radtel's firmware does
- Receives 18 to 660 and 840 to 1300 MHz, the radio chip's whole range. The radio is made for 136 to 174 and 400 to 480 MHz: expect
  weaker reception elsewhere. Type 33 cm frequencies as usual; 23 cm comes from the spectrum (MENU) or a channel made in the CPS

## New in v0.9
- **RDS** in the FM page: the station's name, its US call letters, the kind of program, and the text with the song or show
- The right yellow key, held, opens a list of zones with **All channels** at the top. No channel has to be in a zone
- The battery shows 100 % from 8.2 V. The charger ends at 8.4 V, but a full pack settles near 8.2 V once the radio runs on it

## New in v0.8
- **Real FM broadcast**, 87.5 to 108 MHz. The radio has a separate FM chip (RDA5807). The factory's firmware can use it too, but
  its menu 35 is switched off. Hold 0 or the left yellow key. * and # find the next station, digits tune, MENU saves one of ten
  presets, the yellow keys go through them. A call stops the music, and it comes back afterwards. If the chip isn't there, MIKA
  says so

## New in v0.7
- **Battery and transmitting.** The battery was never measured: the converter wasn't told that software starts it. The sign showed
  nothing, and because MIKA doesn't transmit with an empty battery, it refused to transmit at all
- One click of the knob is one step. It rests every half cycle of its contacts, and is now read by the clock interrupt
- No flashing during a scan: parts of the screen are put together in memory first. Drawing is twice as fast
- The VFO transmits on the 30 GMRS channels too. The seven between the repeater inputs always get half a watt and narrow, the seven at 462 MHz medium at most
- FM broadcast through the normal receiver is out: it can't take in signals that wide, so there was only noise

## New in v0.6
- 999 channels instead of 512. They are in a part of the memory chip that the factory's firmware doesn't use; on the first start
  the channels are copied, and the factory's own lists stay as they are
- Ten zones with names. Knob, round pad, channel list and scan stay inside the chosen one. Hold the right yellow key for the next
- Scan resumes after the signal, after 5 seconds, or stays (menu 16)
- Vibration when a signal comes after a quiet time (menu 30), off as standard
- Automatic repeater shift in the VFO by the US band plan (menu 9)

## New in v0.5
- **Audio.** v0.1 to v0.4 never switched on the radio chip's audio output, so nothing was heard. The emulator now checks for it
- The keys match what is printed on them: hold * to lock, # for channels or VFO, the yellow keys for the channel list and A/B
- LEFT on the round pad works like DOWN, RIGHT like UP
- FM broadcast, 87.5 to 108 MHz, with seek and ten presets. The radio has no broadcast receiver: this is the normal one with
  its widest filter, so stations can sound rough

## New in v0.4
You choose what the buttons do: press and hold of the side keys, * and A/B, and hold of MODE and 0 to 9. UP and DOWN can be
swapped and the knob reversed. On the radio in the menu from 34 on, or on the Buttons page of KITSUNE CPS 2.14, which also has
all the other settings now. Settings and channels from v0.3 stay.

## Repaired in v0.3
v0.1 and v0.2 left the screen dark and the vibration motor on. The display commands got out of step on the real chip, and the
motor hangs on a switch line that was held on. Both are fixed, and the emulator now has the chip's real SPI buffers.
**To install over v0.1 or v0.2: switch off, hold PTT and both side keys, switch on, let go, then choose Install.**

## What's in it
- **One list of 999 channels** for both sides instead of 256 for each. Where the old ones are: 1-250 were side A and 251-500 side B,
  501-506 the last six of A and 507-512 the last six of B. Radtel's own firmware still finds its lists as they were
- **Channel list** on the screen, channel names that can be typed on the radio, saving to the first free channel
- **Spectrum** of one whole band: 10 m, 6 m, aircraft, 2 m, two emergency service bands, weather, 1.25 m, 70 cm, GMRS, 33 cm, 23 cm. UP and DOWN go
  from signal to signal, not to noise, and play what is there
- **Weather radio:** finds the strongest NOAA channel. *Alert only* stays silent until the 1050 Hz alert tone; *Weather alert* in
  the menu checks for it every few seconds while the radio does its normal work
- **Copy frequency:** finds the frequency and the CTCSS or DCS tone of a radio that transmits close by
- **Last heard**, listening on a repeater's input, DTMF codes, roger beep, five microphone levels
- Both sides on one screen, S meter, transmit clock, five brightness levels, twelve color themes, and a very dim standby screen in white
- FM wide and narrow, AM on the air band, 18 to 660 and 840 to 1300 MHz receive, CTCSS and DCS, repeater shift, three power levels, dual watch, scan
- Menu time out, battery saver, transmit time limit, busy lock, quiet tail, key lock, side key functions, PTT for side B

## Transmitting
- The VFO transmits in 144-148, 222-225 and 420-450 MHz only. Channels may use 136-174, 222-225 and 400-480 MHz
- 33 cm and 23 cm only receive
- A channel saved on the radio outside the US amateur bands and GMRS is receive only. The CPS can change that
- Never on the air band, in AM or on the US weather channels
- If the program crashes or hangs, the transmitter goes off and the radio restarts (within 2 seconds)

Transmit only where you are licensed to.

## Not in it yet
Voice prompts. There is no scrambler: it isn't allowed on the amateur bands.

## Install
Use [KITSUNE CPS](https://github.com/DarthShibas/KITSUNE-RT-4D): choose **Radtel RT-752**, open **Firmware**, make the
full backup, then choose **Install MIKA v2.0**. Hold PTT while switching the radio on: the screen says UPDATE MODE.

If the radio doesn't start, or an update was interrupted: switch it off, **hold PTT and both side keys, and switch it on**. That is
the update mode. It is never overwritten, so an update can always be repeated.

**Going back:** in the same place, choose **Install another .bin** and take your full backup.

## Keys
These are the standard ones. The Buttons page of KITSUNE CPS and the menu from 35 on change most of them.

| Key | Press | Hold |
|---|---|---|
| Top left (one bar) | Menu | List of what the keys do when held |
| Top right (two bars), EXIT | Back; switch between A and B | DTMF code |
| Yellow left | Channel list | FM broadcast |
| Yellow right | Switch between A and B | Zones |
| Round pad, knob | Channel or frequency | Keeps going |
| * | Scan | Lock the keys |
| # | Channels or VFO | Listen on the repeater's input |
| Side key 1, upper | Power | Spectrum |
| Side key 2, lower | Weather | Monitor |
| 0-9 | Channel number, or frequency in kHz (146520) | 0 FM broadcast, 1 scan, 2 switch A/B, 3 channels or VFO, 4 copy frequency, 5 weather, 6 power, 7 VOX, 8 listen on the repeater's input, 9 last heard |

In the spectrum: UP and DOWN go to the next signal, 2 and 5 change the band, 6 and 9 the level a signal must have, 3 FM or AM,
7 lets go of a signal, MENU takes it along, EXIT leaves.

In the FM radio: UP, DOWN and the knob tune, or go through the list; hold UP or DOWN to look for a station; * the next one up, # list or
frequency, MENU save or remove, EXIT or hold 0 leaves. The yellow keys always go through the list.

## Build
`source/build.sh` makes the same file as in `firmware/`, byte for byte, with clang 18. `source/emulator` runs a firmware image on
the computer; `source/tools/test.py` checks the transmitter's safety rules with it. The emulator needs a full backup of a radio, or
a stand-in with calibration values at 0x2200 and channels at 0x8000 of the 4 MB file.

## License
Apache License 2.0. See `LICENSE` and `NOTICE.txt`.
