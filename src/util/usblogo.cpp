#include "util/usblogo.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QPainter>
#include <QScreen>
#include <QStringList>
#include <QtDebug>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <utility>

#include "preferences/systemsettings.h"

namespace mixxx {

namespace {

constexpr qint64 kMaxFileSize = 20 * 1024 * 1024;
constexpr int kMaxSide = 8000;
constexpr auto kSearchInterval = std::chrono::milliseconds(300);
// The logo is this much above the middle of the screen, because of the progress
// bar below it. The same as in pi/splash/screen.png.
constexpr int kAboveMiddle = 22;

} // namespace

// static
QImage UsbLogo::read(const QString& drive) {
    const QDir dir(drive);
    for (const auto& name : {QStringLiteral("rekordbox_customimage.jpeg"),
                 QStringLiteral("logo.png"),
                 QStringLiteral("logo.jpg"),
                 QStringLiteral("logo.jpeg")}) {
        const QFileInfo file(dir.filePath(name));
        if (!file.isFile() || file.size() > kMaxFileSize) {
            continue;
        }
        QImageReader reader(file.filePath());
        reader.setDecideFormatFromContent(true);
        reader.setAutoTransform(true);
        const QSize size = reader.size();
        if (size.isEmpty() || size.width() > kMaxSide || size.height() > kMaxSide) {
            qWarning() << "Not a usable logo:" << file.filePath() << size;
            continue;
        }
        // Reading a photo at a smaller size is much faster. This size is from
        // before a rotation, so it is only made to fit exactly after that.
        const int longest = std::max(kMaxSize.width(), kMaxSize.height());
        if (size.width() > longest || size.height() > longest) {
            reader.setScaledSize(size.scaled(longest, longest, Qt::KeepAspectRatio)
                            .expandedTo(QSize(1, 1)));
        }
        QImage logo = reader.read();
        if (logo.isNull()) {
            qWarning() << "Can't read the logo" << file.filePath() << reader.errorString();
            continue;
        }
        // Small pictures keep their size, they would only get blurry.
        if (logo.width() > kMaxSize.width() || logo.height() > kMaxSize.height()) {
            logo = logo.scaled(kMaxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        return logo.convertToFormat(QImage::Format_ARGB32);
    }
    return QImage();
}

// static
QList<UsbLogo> UsbLogo::readAll() {
    QList<UsbLogo> logos;
    const QStringList drives = SystemSettings::usbMountPoints();
    for (const QString& drive : drives) {
        const QImage image = read(drive);
        if (!image.isNull()) {
            logos.append(UsbLogo{QFileInfo(drive).fileName(), image});
        }
    }
    return logos;
}

// static
bool UsbLogo::writeSplash(const QImage& logo, const QString& path, const QSize& screen) {
    QImage picture(screen, QImage::Format_RGB888);
    picture.fill(Qt::black);
    QPainter painter(&picture);
    QImage plain = logo;
    plain.setDevicePixelRatio(1);
    painter.drawImage((screen.width() - plain.width()) / 2,
            (screen.height() - plain.height()) / 2 - kAboveMiddle,
            plain);
    painter.end();
    // rx3-splash waits for the file, so all of it has to appear in one go.
    const QString partial = path + QStringLiteral(".part");
    if (picture.save(partial, "PPM") &&
            std::rename(QFile::encodeName(partial).constData(),
                    QFile::encodeName(path).constData()) == 0) {
        return true;
    }
    qWarning() << "Can't write the start-up picture" << path;
    QFile::remove(partial);
    return false;
}

// static
QSize UsbLogo::screenSize() {
    const QScreen* pScreen = QGuiApplication::primaryScreen();
    return pScreen ? pScreen->size() * pScreen->devicePixelRatio() : QSize(1024, 600);
}

struct UsbLogoSearch::State {
    std::atomic<bool> stop{false};
    std::mutex mutex;
    QImage logo;
};

UsbLogoSearch::UsbLogoSearch()
        : m_pState(std::make_shared<State>()) {
    const QString splashPath = qEnvironmentVariable("RX3_SPLASH_NEXT");
    const QSize screen = UsbLogo::screenSize();
    // Not joined: it must not hold up the program when a drive does not answer.
    std::thread([pState = m_pState, splashPath, screen] {
        while (!pState->stop) {
            const QList<UsbLogo> logos = UsbLogo::readAll();
            if (!logos.isEmpty() && !pState->stop) {
                const UsbLogo& logo = logos.first();
                qInfo() << "Showing the logo of" << logo.name;
                {
                    const std::lock_guard<std::mutex> lock(pState->mutex);
                    pState->logo = logo.image;
                }
                if (!splashPath.isEmpty()) {
                    UsbLogo::writeSplash(logo.image, splashPath, screen);
                }
                return;
            }
            std::this_thread::sleep_for(kSearchInterval);
        }
    }).detach();
}

UsbLogoSearch::~UsbLogoSearch() {
    m_pState->stop = true;
}

QImage UsbLogoSearch::take() {
    const std::lock_guard<std::mutex> lock(m_pState->mutex);
    return std::exchange(m_pState->logo, QImage());
}

} // namespace mixxx
