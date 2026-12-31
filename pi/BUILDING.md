# Building the package for the Pi

The package is cross-compiled on a PC in a Debian 13 (trixie) system for amd64 that has the packages of `dependencies.sh`.

`mkdeb.sh` expects these folders:

- `/w/v1`: the build folder, made by `configure.sh v1` from the source in `/src/v1/s`, with `tc.cmake` in `/w`
- `/w/pkg`: this folder

```
ninja -C /w/v1 mixxx
VERSION=0.11 bash /w/pkg/mkdeb.sh v1 bitedj BiteDJ
```

The result is `/w/rx3-bitedj_0.11_arm64.deb`.

## Releasing an update

Updates are on the branch `updates`, which has nothing else on it. A new version needs these files there, in one commit:

- `VERSION/rx3-bitedj_VERSION_arm64.deb`. Never change it afterwards.
- What is new goes at the top of `PATCHNOTES.md` on `main`, before the version is published. The screen with the updates links there. Only 0.12.8 and older show `notes`.
- `latest.txt`, which tells the Pi about it:

  ```
  version=0.11
  size=(size of the deb in bytes)
  sha256=(sha256sum of the deb)
  notes=Patch notes: github.com/jadehigham/project-standalone/blob/main/PATCHNOTES.md
  ```

- `VERSION/rx3-bitedj-VERSION.zip` for the first installation: the deb, `install.sh`, `README.md`, `rx3-speedtest.py` and `SHA256SUMS`, with `@VERSION@` filled in

Name the commit on `main` that the version was built from in the README of that branch. GitHub can show the old `latest.txt` for about five minutes.

## Version numbers

A small update adds a third number: 0.12.1, 0.12.2. A big one is 1.0, and small ones after it are 1.0.1, 1.0.2. The Pi compares them part by part, so 0.112 would be newer than 0.13.

## Several features in one update

- Each feature has its own branch, cut from `main`, with only that feature on it.
- A feature branch does not change `VERSION` in `mkdeb.sh` and does not touch the branch `updates`.
- Settings are kept on the Pi over an update. If a feature changes a default in `settings-v1`, it also needs a one-time step in `launcher.in`, like `.centre-playhead`.
- New settings have to fit a 1024x600 touchscreen, in `res/skins/RX3/settings.xml`.
- The finished branches are merged into `main`, tested together and published as one version.

## Commits

Commits are made with a noreply address, never a private one. Each commit for `main` ends with this line, next to the line of whoever else worked on it, so that it counts for the owner of this page:

```
Co-authored-by: jadehigham <355032730+jadehigham@users.noreply.github.com>
```

Do not add a `Claude-Session:` line or any other link to a claude.ai session, and take it out of the messages of branches that are merged.
