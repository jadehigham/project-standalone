#!/bin/bash
# inside tx chroot: mkdeb.sh v1 bitedj "desc"
set -e; V=$1 N=$2 MORE= VERSION=${VERSION:-0.12.9}; D=/w/deb-$N; rm -rf "$D"; mkdir -p "$D"
DESTDIR=$D cmake --install /w/$V --strip >/w/inst-$V.log
# Not needed on this unit: the 38 MB manual of Mixxx and its keyboard sheet, and
# in v1 the files for controllers of other makers, which are all read at every
# start, with the scripts that only those use.
rm -f $D/opt/rx3-$V/share/doc/mixxx/Mixxx-Manual.pdf $D/opt/rx3-$V/share/doc/mixxx/Mixxx-Keyboard-Shortcuts.pdf
if [ $V = v1 ]; then
    find $D/opt/rx3-$V/share/mixxx/controllers -maxdepth 1 \( -name '*.midi.xml' -o -name '*.hid.xml' -o -name '*.bulk.xml' \) ! -name 'Pioneer*' ! -name 'bitedj*' -delete
    (
        cd $D/opt/rx3-$V/share/mixxx/controllers
        for script in *.js; do
            # The app itself loads this one for every controller
            [ "$script" = common-controller-scripts.js ] && continue
            grep -qF "\"$script\"" ./*.xml || rm -f "$script"
        done
    )
fi
P=$D/opt/rx3-$V; mkdir -p $P/defaults $D/DEBIAN $D/usr/bin $D/usr/share/applications $D/usr/share/doc/rx3-$N $D/etc/security/limits.d
cp -r /w/pkg/settings-$V/. $P/defaults/
sed "s/@NAME@/$N/g; s/@V@/$V/g; s/@VERSION@/$VERSION/g" /w/pkg/launcher.in > $D/usr/bin/rx3-$N; chmod 755 $D/usr/bin/rx3-$N
printf '[Desktop Entry]\nType=Application\nName=Project Standalone (%s)\nExec=rx3-%s\nTerminal=false\nCategories=AudioVideo;Audio;\n' "$3" $N > $D/usr/share/applications/rx3-$N.desktop
if [ $V = v1 ]; then
    # Open at power-on, and the logo until then.
    aarch64-linux-gnu-gcc -O2 -s -Wall -Wextra -o $P/bin/rx3-splash /w/pkg/splash/rx3-splash.c -lX11
    cp /w/pkg/splash/screen.ppm $P/share/splash.ppm
    mkdir -p $D/etc/xdg/autostart $D/usr/share/plymouth/themes/project-standalone
    printf '[Desktop Entry]\nType=Application\nName=Project Standalone\nTryExec=rx3-%s\nExec=rx3-%s --autostart\nTerminal=false\nNoDisplay=true\n' $N $N > $D/etc/xdg/autostart/rx3-$N.desktop
    cp /w/pkg/plymouth/* $D/usr/share/plymouth/themes/project-standalone/
    # Updates over Wi-Fi
    cp /w/pkg/splash/updating.ppm $P/share/
    mkdir -p $P/lib/rx3-update $D/usr/lib/systemd/system $D/usr/share/polkit-1/rules.d
    cp /w/pkg/update/rx3-update /w/pkg/update/update.conf $P/lib/rx3-update/
    chmod 755 $P/lib/rx3-update/rx3-update
    cp /w/pkg/update/rx3-bitedj-update@.service $D/usr/lib/systemd/system/
    cp /w/pkg/update/50-rx3-bitedj.rules $D/usr/share/polkit-1/rules.d/
    chmod 644 $D/usr/lib/systemd/system/* $D/usr/share/polkit-1/rules.d/* $P/lib/rx3-update/update.conf
    cp /w/pkg/postinst-v1 $D/DEBIAN/postinst; chmod 755 $D/DEBIAN/postinst
    MORE=", curl, ca-certificates, polkitd, systemd"
    cp /w/pkg/prerm-v1 $D/DEBIAN/prerm; chmod 755 $D/DEBIAN/prerm
fi
printf '@audio - rtprio 90\n@audio - memlock unlimited\n' > $D/etc/security/limits.d/rx3-$N.conf
cp /w/pkg/copyright-$V $D/usr/share/doc/rx3-$N/copyright
mkdir -p /w/s-$N/debian; printf 'Source: rx3\n\nPackage: rx3\nArchitecture: arm64\n' > /w/s-$N/debian/control
cd /w/s-$N; DEPS=$(DEB_HOST_ARCH=arm64 dpkg-shlibdeps -O -e$P/bin/mixxx 2>/w/shl-$N.log | sed 's/^shlibs:Depends=//')
DEPS=$(echo "$DEPS" | sed "s/7:7\.1\.[0-9]*/7:7.1/g")
cat > $D/DEBIAN/control <<C
Package: rx3-$N
Version: $VERSION
Architecture: arm64
Maintainer: Project Standalone <project-standalone@localhost>
Installed-Size: $(du -sk $D | cut -f1)
Section: sound
Priority: optional
Depends: $DEPS, libqt6sql6-sqlite, qt6-qpa-plugins, qt6-svg-plugins, libqt6svg6, fonts-inter, fonts-noto-core, udisks2, udiskie, procps, xwayland$MORE
Description: Touchscreen DJ player for the Raspberry Pi (Project Standalone)
 Built on BiteDJ and Mixxx, for a 1024x600 touchscreen.
C
echo /etc/security/limits.d/rx3-$N.conf > $D/DEBIAN/conffiles
[ $V != v1 ] || echo /etc/xdg/autostart/rx3-$N.desktop >> $D/DEBIAN/conffiles
chown -R root:root $D; dpkg-deb -Zxz --build $D /w/rx3-${N}_${VERSION}_arm64.deb; cat $D/DEBIAN/control
