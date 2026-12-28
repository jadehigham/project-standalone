# Project Standalone

A touchscreen DJ player for the Raspberry Pi 3B, built on [BiteDJ](https://github.com/TeamDeckshark/bitedj) and [Mixxx](https://mixxx.org).

It reads USB drives exported from rekordbox, and is made for a 7 inch 1024x600 touchscreen and a Pioneer DDJ-FLX4 controller.

![Play screen](pi/screenshots/play.png)
![Track list](pi/screenshots/browse.png)

## What it adds to BiteDJ

- A new skin in the style of all-in-one DJ players, with pages for the source, tracks, playlists, search, shortcuts and settings
- Reading the rekordbox library from the USB, with covers and waveforms in the track list. The tracks leave the list as soon as the USB is ejected
- Recording to a USB of your choice
- Scratching by dragging the waveform on the screen
- Opening by itself when the Pi turns on, with its own start-up picture
- Updates over Wi-Fi, and a way back to the version from before

## Install

You need 64-bit Raspberry Pi OS with desktop, based on Debian 13 (trixie). Download the zip of the newest version from the [`updates` branch](https://github.com/jadehigham/project-standalone/tree/updates) to your home folder on the Pi. Then, for version 0.11:

```
cd ~
unzip -o rx3-bitedj-0.11.zip
sh rx3-bitedj-0.11/install.sh
```

 After that it updates itself from **MENU > SYSTEM > UPDATES**.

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
