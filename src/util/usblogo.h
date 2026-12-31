#pragma once

#include <QImage>
#include <QList>
#include <QSize>
#include <QString>
#include <memory>

namespace mixxx {

/// The DJ's own picture on a USB drive, to show while the program loads.
///
/// rekordbox puts the picture for the jog display of a player in the root of a
/// drive, as rekordbox_customimage.jpeg. A picture called logo.png, logo.jpg or
/// logo.jpeg next to it works as well, for drives made without rekordbox.
struct UsbLogo {
    /// Name of the drive
    QString name;
    QImage image;

    /// No logo is larger than this, the size of our own on the loading screen.
    static constexpr QSize kMaxSize = QSize(560, 393);

    /// The picture in the folder `drive`, no larger than kMaxSize. Null when
    /// there is none or it can't be read.
    static QImage read(const QString& drive);

    /// The logos of all drives that are plugged in. Reads the drives, so it is
    /// not for the GUI thread.
    static QList<UsbLogo> readAll();

    /// Makes a picture of the whole screen of it, as a file for rx3-splash. That
    /// covers this program during the first part of loading (pi/launcher.in).
    static bool writeSplash(const QImage& logo, const QString& path, const QSize& screen);
    /// Size of the screen. Only for the GUI thread.
    static QSize screenSize();
};

/// Looks for a drive with a logo until there is one or this object goes away.
/// That happens on a thread of its own: right after power-on the drives are not
/// mounted yet, and a bad drive may take long to answer.
class UsbLogoSearch {
  public:
    UsbLogoSearch();
    ~UsbLogoSearch();

    /// The picture, once, as soon as it was found. Null before and after that.
    QImage take();

  private:
    struct State;
    std::shared_ptr<State> m_pState;
};

} // namespace mixxx
