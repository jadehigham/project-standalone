# Patch notes

What is new in each version of Project Standalone, newest first. Install updates on the Pi from **MENU > SYSTEM > UPDATES**; it always goes straight to the newest version.

## 0.12.9 (1 January 2027)

- **Lighter.** Less work for the processor while the decks are paused, faster loading of the mini waveforms, less memory, and a smaller download. It looks the same.
- **Patch notes.** MENU > SYSTEM > UPDATES shows a link and a QR code to this page.
- Fixed: it closed when the remote shell or terminal it was started from went away.
- Fixed: a rare crash while closing.
- It does not open while an update is being installed.

## 0.12.8 (31 December 2026)

- **MASTER button on each deck.** The deck that started first is the master, until it stops or its channel fader is at zero while the other deck plays. Tap MASTER to pick a deck yourself.
- **Green tracks follow the master.** The keys marked green in BROWSE, and the KEY page, go with the master deck.
- **Your own loading logo.** MENU > SYSTEM > LOGO lists the logos on your USB drives (the picture set in rekordbox, or a `logo.png` or `logo.jpg` on the drive). A picked logo is kept without the drive, until you delete it.

## 0.12.7 (31 December 2026)

- The two decks sit closer together, and the artwork is level with the BPM box.
- A search without a match says "No tracks found".
- The SCREEN 0/180 setting is gone, because it did nothing on Raspberry Pi OS.

## 0.12.6 (30 December 2026)

- Calmer mini waveforms at the bottom of the decks. The sound is not changed.
- Fixed: a crash on empty or damaged songs with cue points.
- Fixed: a freeze when LOOP IN is pressed while a song loads.
- Fixed: RESET in MENU > SYSTEM works.
- A damaged rekordbox library is named in BROWSE and SOURCE.

## 0.12.5 (28 December 2026)

- New BROWSE page that works like the browse menu of a CDJ, with buttons to switch between USB drives.
- Tracks in a matching key are marked green.
- Fixed: the screen could freeze while a USB drive was read in.

## 0.12.4 (28 December 2026)

- Bigger buttons in the top bar.
- Fixed: the program closed when a USB drive dropped out while a song loaded.
- Safer start: closing it while it loads no longer undoes an update.

## 0.12.3 (28 December 2026)

- Always opens on the player screen.
- The warning at the end of a track flashes on the beat.

## 0.12.2 (28 December 2026)

- Beat FX and Sound Color FX like on the XDJ-RX3.
- Choose how long before the end of a track the warning starts: 15, 30, 45 or 60 seconds.
- Choose if decks start with key lock and quantize on.
- Choose if it opens when the Pi turns on.

## 0.12.1 (28 December 2026)

- Choose where the playhead sits: left, middle or right.

## 0.12 (28 December 2026)

- The playhead is in the centre of the waveforms.

## 0.11 (28 December 2026)

- Updates over Wi-Fi, and a way back to the version from before.
