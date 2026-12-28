# Project Standalone @VERSION@

A touchscreen DJ player for the Raspberry Pi 3B, built on BiteDJ and Mixxx. The source is on the GitHub page it was downloaded from.

## You need

- 64-bit Raspberry Pi OS **with desktop**, the current version (Debian 13, "trixie"). The installer stops with a message if yours is different.
- Your music USB, exported from rekordbox with the normal Device Library (not OneLibrary only).

## Install or update

Copy the zip to your home folder on the Pi. Then in Terminal:

```
cd ~
unzip -o rx3-bitedj-@VERSION@.zip
sh rx3-bitedj-@VERSION@/install.sh
```

If your Mac already unpacked the zip, copy the folder `rx3-bitedj-@VERSION@` to your home folder instead and leave out the `unzip` line.

The last lines must say **INSTALLED: Project Standalone @VERSION@**. Anything else starts with **NOT INSTALLED** and says why. Your settings are kept.

## Opening at power-on

It opens by itself when the Pi turns on and logs in to the desktop.

- Turn that off or on: **MENU > SYSTEM > OPEN AT POWER-ON**
- The same in Terminal: `rx3-bitedj autostart off` or `rx3-bitedj autostart on`
- Go to the desktop: **MENU > SYSTEM > POWER > DESKTOP**, or **Alt+F4** on a keyboard. **SHUT DOWN** in that menu turns the whole Pi off.
- Start it by hand: `rx3-bitedj`. From another computer over SSH this opens it on the screen of the Pi, and it closes when you disconnect.
- See the version: `rx3-bitedj version`, or **MENU > SYSTEM**

## Updates over Wi-Fi

Tap **MENU > SYSTEM > UPDATES**. If there is a newer version, tap **INSTALL**. It downloads, closes, installs and opens again by itself. Keep the power on until it is back.

- It does not install while a track plays or a recording runs.
- **GO BACK** in the same place returns to the version from before the last update. If an update does not start properly, that happens by itself after a few minutes.
- If the Pi has no screen to open on, such as before the desktop is up, it says so and the update stays.
- From the terminal: `rx3-bitedj go-back`

## First start

1. Plug in the FLX4 and turn the volume down, then start it.
2. Pick the FLX4 for sound: **MENU > AUDIO**, then **APPLY**. Master is channels 1-2, headphones are channels 3-4.
3. If the FLX4's buttons do nothing: **MENU > DEVICE** and tap it.

If the desktop pops up a "removable medium" window over the screen, open the File Manager's preferences, go to Volume Management, and turn off showing options for inserted media.

## Browse

**BROWSE** works like the browse menu of a CDJ: pick a category on the left, then go down the lists to the tracks. The arrow above the list goes back.

- Several USBs: the buttons at the top right switch between them. Each USB keeps its own library, and the category stays open.
- **KEY** lists every key with the keys that work with it. The ones that match the track on the deck are green, and **ALL** shows all tracks in those keys at once. In a list of tracks, the matching keys have a green box.
- A key matches if it is the same, one step to either side on the Camelot wheel, or its relative major or minor. Change that in **MENU > LIBRARY** with **MATCH**.
- **HISTORY** lists the sets played with BiteDJ, not those of other players.
- A USB without a rekordbox library shows its folders.

## Artwork and waveforms in the track list

They come from what rekordbox exported to the USB. Change or hide them in **MENU > LIBRARY**: **WAVE** sets the size of the waveform and **ARTWORK** turns the covers on or off.

## Playhead

**MENU > GENERAL > PLAYHEAD** puts it on the left, in the middle or on the right of both waveforms. Left shows the most of what comes next.

## Effects

Tap **FX** next to the waveforms. **COLOR FX** and **BEAT FX** on the left switch between the two pages.

**Beat FX**, in the order of the XDJ-RX3: DELAY, ECHO, PING PONG, SPIRAL, REVERB, TRANS, FILTER, FLANGER, PHASER, PITCH, SLIP ROLL, ROLL, VINYL BRAKE, HELIX.

- The length goes from 1/16 to 16 beats, or to 64 for FILTER, FLANGER and PHASER. REVERB and PITCH have percentages instead.
- When a length is longer than the effect can hold at this tempo (4 seconds for the echoes and rolls), it uses half of it.
- On the FLX4: FX SELECT, the BEAT buttons, LEVEL/DEPTH and ON/OFF.

**Sound Color FX**: SPACE, DUB ECHO, SWEEP, NOISE, CRUSH, FILTER. One at a time for both decks, on the FLX4's CFX knobs. PARAMETER is on the screen, and on LEVEL/DEPTH while SHIFT is held.

The names, order and ranges are those of the XDJ-RX3. The sound is made here, so it is close but not the same.

## Keys

| Key | What it does |
|---|---|
| D / L | Play or pause deck 1 / deck 2 |
| Insert | SOURCE page |
| Pause | BROWSE page |
| Scroll Lock | MENU page |
| F9, held for a second | Eject USB 1 |
| F10, held for a second | Eject USB 2 |
| F12, held for a second | Save the recording and eject the REC USB |

Pressing the key of the page that is open goes back to the play screen.

The eject keys belong to USB sockets, and you choose them once: plug a USB into the socket you want for USB 1, with no other USB plugged in, and hold **F9** until the screen says it is set up. Add a USB in the next socket and hold **F10**, then the same with **F12** for recordings. A USB in the REC socket is then used for recordings by itself.

## Without the FLX4

Pick the Pi's headphone socket or HDMI in **MENU > AUDIO**. Press **D** or **L** on a keyboard, or tap the **DECK 1** or **DECK 2** tile next to the track title, to play and pause.

## Speed test

`python3 rx3-speedtest.py bitedj` starts it and measures how smooth it runs. Use it for about 10 minutes, then go to the desktop. The summary is saved in the `rx3-results` folder in your home folder.

## Removing it

`sudo apt remove rx3-bitedj` also gives the Pi its old start-up picture back.
