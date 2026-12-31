# Project Standalone

A touchscreen DJ player for the Raspberry Pi 3B, built on [BiteDJ](https://github.com/TeamDeckshark/bitedj) and [Mixxx](https://mixxx.org).

It reads USB drives exported from rekordbox, and is made for a 7 inch 1024x600 touchscreen and a Pioneer DDJ-FLX4 controller.

![Play screen](pi/screenshots/play.png)
![Browse page](pi/screenshots/browse.png)

## What it adds to BiteDJ

- A new skin in the style of all-in-one DJ players, with pages for the source, tracks, playlists, search, shortcuts and settings
- Reading the rekordbox library from the USB, with covers and waveforms in the track list. The tracks leave the list as soon as the USB is ejected
- Recording to a USB of your choice
- Scratching by dragging the waveform on the screen
- Opening by itself when the Pi turns on, with its own start-up picture
- Updates over Wi-Fi, and a way back to the version from before

## Install

### You need

- A Raspberry Pi (tried on a 3B) with **64-bit Raspberry Pi OS with desktop**, based on Debian 13 (trixie). The installer stops with a message on any other system.
- Wi-Fi or a network cable, for the download.
- A USB drive exported from rekordbox with the normal Device Library (not OneLibrary only).
- A Pioneer DDJ-FLX4.

To check the system, open **Terminal** on the Pi and run this. It must answer `trixie` and `arm64`:

```
. /etc/os-release; echo $VERSION_CODENAME; dpkg --print-architecture
```

### Install it

Paste this in Terminal on the Pi. It always gets the newest version:

```
cd ~
VERSION=$(curl -fsSL https://raw.githubusercontent.com/jadehigham/project-standalone/updates/latest.txt | sed -n 's/^version=//p')
curl -fLO https://raw.githubusercontent.com/jadehigham/project-standalone/updates/$VERSION/rx3-bitedj-$VERSION.zip
unzip -o rx3-bitedj-$VERSION.zip
sh rx3-bitedj-$VERSION/install.sh
```

It is done when the last lines say **INSTALLED: Project Standalone**. If they say **NOT INSTALLED**, the reason is behind it.

### Play the first track

1. Plug in the FLX4 and the USB drive, and turn the volume down.
2. Restart the Pi. The player opens by itself when the Pi logs in to the desktop. To start it by hand, run `rx3-bitedj`.
3. Tap **MENU > AUDIO**, pick the FLX4 and tap **APPLY**. Master is channels 1-2, headphones are channels 3-4.
4. If the buttons of the FLX4 do nothing, tap it in **MENU > DEVICE**.
5. Tap **BROWSE**, tap a track, then **LOAD 1**, and press play on the FLX4.

After that it updates itself from **MENU > SYSTEM > UPDATES**. Everything else, such as effects, keys and removing it, is in the [guide](pi/README.md#opening-at-power-on).

This is a hobby project. It has been used on one Raspberry Pi 3B so far, so try it at home before you play out with it.

## Source

This is the source of BiteDJ at commit [`2f97f4ec`](https://github.com/TeamDeckshark/bitedj/commit/2f97f4ec) with the changes on top, one commit each. The README of BiteDJ is in [README-BiteDJ.md](README-BiteDJ.md).

- `res/skins/RX3`: the skin
- `pi`: everything around the program on the Pi, such as the start script, the updates and the installer
- [`pi/BUILDING.md`](pi/BUILDING.md): how to build it

## Credits and licence

Nearly all of this is the work of the Mixxx Development Team, and of Deckshark and the contributors of BiteDJ. The full list is in [LICENSE](LICENSE).

It is free software under the GNU General Public License, version 2 or later, like Mixxx and BiteDJ. It comes without any warranty.

Project Standalone is not made or supported by AlphaTheta, Pioneer DJ, Deckshark or the Mixxx team. rekordbox, Pioneer DJ and DDJ-FLX4 are names of AlphaTheta Corporation.
