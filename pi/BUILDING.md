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
- `latest.txt`, which tells the Pi about it:

  ```
  version=0.11
  size=(size of the deb in bytes)
  sha256=(sha256sum of the deb)
  notes=(what is new, in at most 90 characters)
  ```

- `VERSION/rx3-bitedj-VERSION.zip` for the first installation: the deb, `install.sh`, `README.md`, `rx3-speedtest.py` and `SHA256SUMS`, with `@VERSION@` filled in

Name the commit on `main` that the version was built from in the README of that branch. GitHub can show the old `latest.txt` for about five minutes.
