# Changes: MIKA for the Radtel RT-752

Newest first. What the current version does as a whole is on the [front page](README.md).

## v2.14

- **The top line is easy to read.** The edge of the case covers the first rows of the screen, about five when you look from above. The line at the top
  is now six rows lower, on every screen: battery, squelch and the titles of menus, lists and pages
- Everything else has moved together a little, so nothing is missing: as many lines in every list, and letters of the same size
- Tested in an emulator, not on a real radio yet

## v2.13

- **The spectrum scans the whole band, and then stops.** No signal stops it before the end. It says how far it is, and then how many peaks there are
- **UP and DOWN go from peak to peak** of the finished picture and play them, from the last one on to the first. If a peak has gone silent, it waits
  there until it comes back
- **UP or DOWN held: a new scan of the whole band,** from its start. So do 2 and 5 for another band, and opening the spectrum
- **6 and 9 go down to 0 dB,** instead of 7. At 0 dB every little peak counts
- "SEARCH" is now called "SCAN"
- Fixed: UP or DOWN pressed too early while a signal played left it at "SEARCH" for good
- Works on a real radio

## v2.12

- **Spectrum, 6 and 9:** the level a signal must have changes at once, by 3 dB for each press. The red line moves, and the number is at the top
  right for a moment. Before, one press did nothing, and more of them only showed after the next sweep
- **Spectrum, 2 and 5:** in another band it looks for a signal by itself, plays it, and keeps looking until there is one
- **Spectrum, UP and DOWN held:** a new search. It leaves the signal that plays and goes on in that direction until it finds another one
- While a signal plays, 6 and 9 also set how strong it has to stay
- Tried on a real radio: the level works at once. The search could hang, and stopped at signals before the whole band was seen

## v2.11

- **Low on 70 cm is about 1 W.** It measured 2.95 W with v2.9 and 0.59 W with v2.10. The new level lies between those two
- All other powers are as before
- Runs on a real radio, and Low on 70 cm measured 1.17 W there
- VOX and the weather alert, which have been there for longer, are confirmed on a real radio too

## v2.10

- **Low on 70 cm is about 1 W,** as on 2 m. It measured 2.95 W with v2.9. The new level is calculated from that measurement
- **GMRS channels 8 to 14 transmit with less power too,** so that they stay below Low and within the half watt they are allowed
- Medium and High, and everything on 2 m and 1.25 m, are as before
- Measured on one radio: Low on 70 cm makes 0.59 W, less than it should

## v2.9

- **Vibrates at every stop of the scan,** and for every other channel a signal comes in on. Before, five seconds had to pass without any signal,
  so the scan often stopped on a busy channel without it
- **Vibrates longer,** and you choose how long: half a second, 1 or 2 seconds, in menu 33 or in KITSUNE CPS 2.94. Choosing one lets you feel it.
  Before it was 0.3 seconds. If it was on, it is 1 second after the update
- On one channel, a signal that breaks up still vibrates once, until it was quiet for five seconds. Transmitting stops the vibration at once
- **The list of recordings doesn't flicker any more.** While one played, the whole screen was drawn anew every second; now it is only the time
- **Every other screen was checked for flicker** in the emulator. Lists (channels, zones, last heard, held keys), weather radio, copy frequency,
  DTMF code, channel name and a new band in the spectrum had some, and are drawn in one go now
- Runs on a real radio: the vibration, and recordings without flicker, are confirmed there
- Measured on one radio with this version: 12.5, 6.95 and 1.1 W on 2 m, 10.92, 6.65 and 2.95 W on 70 cm, and 0.35, 0.3 and 0.07 W on 1.25 m

## v2.8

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
- Runs on a real radio: the zone for each side, the menu, the recorder and the vibration worked there. The vibration was short, and the scan
  stopped on some channels without it

## v2.7

- **A channel can be in two zones**, such as Local and SHTF. Before, it could only be in one. In the menu, number 14 puts it in a zone or
  takes it out, and KITSUNE CPS 2.68 can do it too. With an older one, a channel you change there leaves both zones
- **Switched on, the radio starts in the zone you chose**, on a channel of that zone, also after KITSUNE CPS changed the channels in it. If
  nothing is left in it, it goes to All channels
- **The zone's name is on the main screen**, instead of Z and a number
- Runs on a real radio: reading, writing and the 200 channels of the list SHTF 200 worked there. Starting in the zone and two zones for a
  channel were tested in an emulator

## v2.6

- **Firmware updates need PTT:** hold PTT and switch on, or the radio refuses. Until now a computer could also start an update while the
  radio was switched on normally
- When it refuses, nothing is changed. The screen says "Hold PTT and switch on", and KITSUNE CPS 2.61 explains it too
- "Update mode" is gone from the menu, because it worked without PTT. The other menu numbers stay, only About moved up to 65
- Reading and writing channels, and the full backup, still work with the radio switched on normally
- Installing with PTT held works on a real radio, with every version since. The refusal without PTT was tested in an emulator

## v2.5

- **Allow**, number 15 in the menu, decides for each channel: **Receive only**, or **Receive + transmit**. It is the same setting as
  "Allow" on the Channels page of KITSUNE CPS, and it is saved at once
- **Standard:** channels in the US amateur bands and on GMRS transmit, all others only receive until you choose otherwise. This now also
  goes for channels nobody has chosen for, such as those copied from Radtel's list. Before, they transmitted
- What you have chosen before, in KITSUNE CPS or by saving a channel on the radio, stays as it is
- The menu numbers from Zone on are one higher
- Tested in an emulator, and running on one real radio without problems so far

## v2.4

The whole program was read line by line, for mistakes and for what is no longer needed.

- **Medium is half of High**, the rule for all MIKA and KITSUNE radios: 5.75 W on 2 m instead of 4.5 W. On 70 cm it already was
- **Monitor** opens the side that is chosen. With dual watch on, it often opened the other one
- **Dual watch off:** the radio goes back to the chosen side. It could stay on the other one, also after PTT for side B
- **After deleting a channel**, `#` goes to the next channel. Before, it stayed in the VFO and moved its frequency by a step. Zones had the same mistake
- **Looking at a setting without changing it** leaves it alone. Before, MENU twice on Repeater shift removed a shift the menu doesn't have
- **1.25 m repeaters:** the shift of 1.6 MHz is in the menu, and automatic from 223.85 MHz
- **Recorder:** a call that is being recorded when a computer connects is kept up to its end
- **PTT while the spectrum plays FM radio** has the transmitter's supply on from the first moment, and a DTMF code can be sent with a
  side key that is PTT for side B
- **Gone:** the code that took over settings from v0.1 to v0.4. Who still has one of these begins with the standard settings; the channels stay
- Tried in an emulator first, and on a real radio since v2.5

## v2.3

- **FM stations look the same on every radio:** `#` goes from the frequency to the station list and back, on the same screen. The number, like
  1/6, is at the top right, and the name under the frequency. The dial has marks, and what RDS says is below it
- **FIRMWARE UPDATE** instead of UPDATE MODE. That screen and PC LINK look and say the same as on the RT-890
- Tried in an emulator first, and on a real radio since v2.5

## v2.2

- **The startup beep has its own switch**, "Start: tone" (menu 31, and in KITSUNE CPS). Before, it went with the key beep. If you had the key beep off, the
  radio stays silent when it starts
- The menu lines behind it moved down by one: vibrate is 32 now, VOX 40, the recorder 42 and 43

## v2.1

- **The start picture is the Shiba Inu** of the new icon, in place of the fox, in all twelve themes

## v2.0

- **Update mode with PTT**, as on all MIKA and KITSUNE radios: hold PTT and switch on. EXIT leaves it. The factory's loader still writes the
  program itself, with a dark screen; how its lamp behaves is up to it
- **MIKA reads and writes the memory itself** when a computer asks, in the words of the factory's loader, so other programs work too. The
  screen says PC LINK
- **The lamp flashes** green while a computer reads the radio, red while it writes, and green while the radio scans. **Scan lamp** (menu 29, and in
  KITSUNE CPS) switches the last one off
- The menu numbers after 28 are one higher: buttons begin at 35

## v1.9

- **The buttons and settings of all MIKA and KITSUNE radios are the same now.** Side key 1 power, held spectrum; side key 2 weather, held
  monitor; hold 0 for FM broadcast and 1 to scan; `#` channels or VFO; EXIT goes back, and on the main screen between A and B
- **The first start sets them once**, so buttons and settings you had changed go back to the standard: transmit limit 3 minutes, light
  30 seconds, dual watch on, scan goes on after the signal, key beep on, roger beep, VOX and weather alert off. The squelch,
  the theme, the zone, your channels and stations stay
- **40 FM stations** instead of 30
- The top right key is called EXIT now, as on the other radios (it was MODE). It changes between A and B; `#` changes between channels and VFO
- The key that opens FM or weather when held also closes it

## v1.8

- **Low, Medium, High, the same on every MIKA and KITSUNE radio:** low 1 W, medium about half of high but 2.5 to 4.5 W, high all the
  radio has. Low and medium used to be the factory's levels, 1.83 and 5.35 W on 2 m, 1.28 and 4.71 W on 70 cm
- GMRS channels 8 to 14 keep their half watt, which the law sets, whatever is chosen. They show LOW there

| Meant to be | High | Medium | Low |
|---|---|---|---|
| 2 m | 11.5 W | 4.5 W | 1 W |
| 70 cm | 8.5 W | 4.25 W | 1 W |

High is measured. Medium and low are calculated from the measurements below and wait for a meter. On 1.25 m the radio hasn't got a watt.

## v1.7

- The half-watt level of the GMRS channels at 467.5625 to 467.7125 MHz is higher: it measured 0.11 W, and now 0.29 to 0.3 W

## v1.6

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

## v1.5

- **30 FM stations with names** instead of ten presets; those are taken over at the first start. KITSUNE CPS has them on its FM memory
  page. A station saved on the radio gets its call letters if it sends RDS
- **FM radio has the same keys on all MIKA and KITSUNE radios:** UP and DOWN tune by 0.1 MHz, held they look for a station, `*` looks
  for the next one up, `#` changes to the list and back, MENU saves the station or takes it out, digits type a frequency
- **Spectrum:** a new band, FM RADIO. It shows the stations, plays them through the FM chip, and MENU goes on with the FM page

## v1.4

- **VOX** (menu 38): speaking switches the transmitter on. Five levels, 5 for a quiet voice; menu 39 sets how long it stays on after
  the last word. It doesn't start while something is received, in the menu, or on a channel that only receives, and it stops after
  the TX time limit, or after 3 minutes without one. With VOX on, dual watch and the battery saver rest
- **Recorder** (menu 40): records the calls you receive, with the channel's name, up to about 4 minutes 45 seconds in all. When it
  is full, the oldest go. Listen to them in menu 41: MENU plays, `*` deletes. Overs less than 2.5 seconds apart are one recording
- Both, and the list, can be put on any button

## v1.3

- **RDS shows only real stations.** Without RDS, or with a weak signal, the FM chip finds data in the noise, and random call letters
  and kinds of program appeared. Now nothing is shown until the same station number has come several times, and a name only when it
  has come twice

## v1.2

- **Settings are saved at once.** Up to v1.1 it took about four seconds, so a theme or another setting was lost when the radio was
  switched off sooner, and the start screen came up in the old theme. Every save is now read back and checked

## v1.1

- **Scan:** when it stops on a station, the knob or UP and DOWN go on scanning in that direction. EXIT (top right) ends the scan on
  the station that is heard, or else on the channel it is at. The scan waits while a key is held
- **RDS:** a station's name changes as a whole instead of letter by letter. When a station sends pieces of its text in place of a
  name, the call letters are shown. The text is complete sooner
- Spectrum: the first picture of a band is at the right height at once

## v1.0

- **Spectrum repaired.** It read the signal meter before the meter had settled on the new frequency, so the bars jumped. Now it
  measures how long the meter needs on each band, holds the receiver's gain still, and the scale and the red line stand still too
- The scan shows every channel. Before, it stopped at all of them but drew only every fourth one
- The 70 cm band of the spectrum is 420 to 480 MHz. 33 cm and 23 cm are new
- Transmits on 1.25 m, 222 to 225 MHz, with the VHF power stage, as Radtel's firmware does
- Receives 18 to 660 and 840 to 1300 MHz, the radio chip's whole range. The radio is made for 136 to 174 and 400 to 480 MHz: expect
  weaker reception elsewhere. Type 33 cm frequencies as usual; 23 cm comes from the spectrum (MENU) or a channel made in the CPS

## v0.9

- **RDS** in the FM page: the station's name, its US call letters, the kind of program, and the text with the song or show
- The right yellow key, held, opens a list of zones with **All channels** at the top. No channel has to be in a zone
- The battery shows 100 % from 8.2 V. The charger ends at 8.4 V, but a full pack settles near 8.2 V once the radio runs on it

## v0.8

- **Real FM broadcast**, 87.5 to 108 MHz. The radio has a separate FM chip (RDA5807). The factory's firmware can use it too, but
  its menu 35 is switched off. Hold 0 or the left yellow key. * and # find the next station, digits tune, MENU saves one of ten
  presets, the yellow keys go through them. A call stops the music, and it comes back afterwards. If the chip isn't there, MIKA
  says so

## v0.7

- **Battery and transmitting.** The battery was never measured: the converter wasn't told that software starts it. The sign showed
  nothing, and because MIKA doesn't transmit with an empty battery, it refused to transmit at all
- One click of the knob is one step. It rests every half cycle of its contacts, and is now read by the clock interrupt
- No flashing during a scan: parts of the screen are put together in memory first. Drawing is twice as fast
- The VFO transmits on the 30 GMRS channels too. The seven between the repeater inputs always get half a watt and narrow, the seven at 462 MHz medium at most
- FM broadcast through the normal receiver is out: it can't take in signals that wide, so there was only noise

## v0.6

- 999 channels instead of 512. They are in a part of the memory chip that the factory's firmware doesn't use; on the first start
  the channels are copied, and the factory's own lists stay as they are
- Ten zones with names. Knob, round pad, channel list and scan stay inside the chosen one. Hold the right yellow key for the next
- Scan resumes after the signal, after 5 seconds, or stays (menu 16)
- Vibration when a signal comes after a quiet time (menu 30), off as standard
- Automatic repeater shift in the VFO by the US band plan (menu 9)

## v0.5

- **Audio.** v0.1 to v0.4 never switched on the radio chip's audio output, so nothing was heard. The emulator now checks for it
- The keys match what is printed on them: hold * to lock, # for channels or VFO, the yellow keys for the channel list and A/B
- LEFT on the round pad works like DOWN, RIGHT like UP
- FM broadcast, 87.5 to 108 MHz, with seek and ten presets. The radio has no broadcast receiver: this is the normal one with
  its widest filter, so stations can sound rough

## v0.4

You choose what the buttons do: press and hold of the side keys, * and A/B, and hold of MODE and 0 to 9. UP and DOWN can be
swapped and the knob reversed. On the radio in the menu from 34 on, or on the Buttons page of KITSUNE CPS 2.14, which also has
all the other settings now. Settings and channels from v0.3 stay.

## v0.3

v0.1 and v0.2 left the screen dark and the vibration motor on. The display commands got out of step on the real chip, and the
motor hangs on a switch line that was held on. Both are fixed, and the emulator now has the chip's real SPI buffers.
**To install over v0.1 or v0.2: switch off, hold PTT and both side keys, switch on, let go, then choose Install.**
