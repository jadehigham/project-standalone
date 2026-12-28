#!/bin/sh
# Installs or updates Project Standalone (BiteDJ). Run it with:  sh install.sh
set -e
VERSION=@VERSION@
cd "$(dirname "$0")"
stop() { echo; echo "NOT INSTALLED: $1"; exit 1; }
echo "Project Standalone $VERSION"
echo "Installed now: $(dpkg-query -W -f='${Version}' rx3-bitedj 2>/dev/null || echo none)"
[ "$(dpkg --print-architecture)" = arm64 ] || stop "this needs 64-bit Raspberry Pi OS. Yours is $(dpkg --print-architecture)."
CODENAME=$(. /etc/os-release; echo "$VERSION_CODENAME")
[ "$CODENAME" = trixie ] || stop "this needs Raspberry Pi OS based on Debian 13 (trixie). Yours is $CODENAME."
DEB="rx3-bitedj_${VERSION}_arm64.deb"
[ -f "$DEB" ] || stop "$DEB is missing next to this script. Unzip the download again."
sha256sum --status -c SHA256SUMS || stop "$DEB is damaged. Copy the download to the Pi again."

# An open program would stay on the old version until it is closed.
if pgrep -f '^/opt/rx3-v1/bin/mixxx' >/dev/null; then
    echo "Closing the version that is open."
    sudo pkill -f '^/opt/rx3-v1/bin/mixxx' || true
    n=0
    while pgrep -f '^/opt/rx3-v1/bin/mixxx' >/dev/null && [ $n -lt 15 ]; do sleep 1; n=$((n + 1)); done
    ! pgrep -f '^/opt/rx3-v1/bin/mixxx' >/dev/null || stop "the open version does not close. Restart the Pi and run this again."
fi

# An update needs nothing from the internet, so go on without it.
sudo apt-get update || echo "No internet. Going on without it."
# The installer may not read the folder this is in, such as the boot partition.
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
cp "$DEB" "$TMP/"
chmod 755 "$TMP"
chmod 644 "$TMP/$DEB"
sudo apt-get install -y --allow-downgrades "$TMP/$DEB" || stop "see the messages above."
NOW=$(dpkg-query -W -f='${Version}' rx3-bitedj 2>/dev/null || true)
[ "$NOW" = "$VERSION" ] || stop "the Pi still has version ${NOW:-none}."

# Kept so that an update over Wi-Fi can be undone
sudo mkdir -p /var/lib/rx3-bitedj
sudo cp "$DEB" /var/lib/rx3-bitedj/current.deb

# The logo while the Pi starts. The program works without it, so a problem here
# is only reported.
THEME=project-standalone
if command -v plymouth-set-default-theme >/dev/null 2>&1; then
    OLD=$(plymouth-set-default-theme || true)
    echo "Setting the start-up logo. This takes a minute or two."
    if [ "$OLD" != "$THEME" ]; then
        echo "$OLD" | sudo tee /var/lib/rx3-bitedj/old-theme >/dev/null
    fi
    if ! sudo plymouth-set-default-theme -R "$THEME"; then
        echo "The start-up logo could not be set. Going back to the old one."
        [ -z "$OLD" ] || sudo plymouth-set-default-theme -R "$OLD" || true
    fi
    grep -qw splash /boot/firmware/cmdline.txt 2>/dev/null ||
        echo "The start-up picture is turned off on this Pi: sudo raspi-config > System Options > Splash Screen."
else
    echo "This Pi has no start-up picture, so the logo only shows while the program loads."
fi
if [ -d /etc/lightdm ] && ! grep -rqs '^autologin-user=.' /etc/lightdm; then
    echo "To open it at power-on, let the Pi log in by itself: sudo raspi-config > System Options > Auto Login."
fi

echo
echo "INSTALLED: Project Standalone $NOW"
echo "It opens by itself when the Pi turns on. To start it now:  rx3-bitedj"
echo "The version is also shown while it loads, and in MENU > SYSTEM."
echo "From now on, update it over Wi-Fi: MENU > SYSTEM > UPDATES."
