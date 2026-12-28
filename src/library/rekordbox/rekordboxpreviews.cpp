#include "library/rekordbox/rekordboxpreviews.h"

#include <QCoreApplication>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QMetaObject>
#include <QPainter>
#include <QTableView>
#include <QtEndian>
#include <algorithm>

#include "moc_rekordboxpreviews.cpp"

namespace {

// In KiB. Several hundred rows, a fraction of what one loaded track takes.
constexpr int kCacheSize = 12 * 1024;
// About two screens of rows.
constexpr int kMaxRequests = 48;
constexpr int kRepaintMillis = 60;
constexpr int kMargin = 2;

/// The entries of the first section tagged `tag` in an ANLZ file. Skips from
/// header to header, so that only the wanted part of the file is read.
QByteArray readSection(const QString& path, const char* tag) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const auto number = [](const QByteArray& header, int offset) {
        return qFromBigEndian<quint32>(header.constData() + offset);
    };
    QByteArray header = file.read(12);
    if (header.size() != 12 || !header.startsWith("PMAI")) {
        return {};
    }
    qint64 pos = number(header, 4);
    while (file.seek(pos)) {
        header = file.read(12);
        if (header.size() != 12) {
            break;
        }
        const quint32 headerLength = number(header, 4);
        const quint32 length = number(header, 8);
        if (headerLength < 12 || length < headerLength || pos + length > file.size()) {
            break;
        }
        if (header.startsWith(tag)) {
            return file.seek(pos + headerLength) ? file.read(length - headerLength)
                                                 : QByteArray();
        }
        pos += length;
    }
    return {};
}

QImage drawWaveform(const QString& datPath, const QSize& size) {
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    const int height = size.height();

    // Calls `column(x, first, last)` for each pixel column with the entries
    // it covers.
    const auto forEachColumn = [&size](int count, auto column) {
        for (int x = 0; x < size.width(); ++x) {
            const int first = x * count / size.width();
            const int last = std::max(first + 1, (x + 1) * count / size.width());
            column(x, first, std::min(last, count));
        }
    };

    if (datPath.endsWith(QStringLiteral(".DAT"), Qt::CaseInsensitive)) {
        const QByteArray color = readSection(
                datPath.left(datPath.length() - 3) + QStringLiteral("EXT"), "PWV4");
        constexpr int kEntryBytes = 6;
        if (color.size() >= kEntryBytes) {
            const auto* pData = reinterpret_cast<const uchar*>(color.constData());
            forEachColumn(color.size() / kEntryBytes, [&](int x, int first, int last) {
                // Bytes 3 to 5 are the levels of red, green and blue, up to
                // 127. The blue one is also the height of the brighter front.
                const uchar* pBest = nullptr;
                int back = 0;
                for (int i = first; i < last; ++i) {
                    const uchar* pEntry = pData + i * kEntryBytes;
                    const int level = std::max({pEntry[3], pEntry[4], pEntry[5]});
                    if (!pBest || level > back) {
                        pBest = pEntry;
                        back = level;
                    }
                }
                if (back == 0) {
                    return;
                }
                const auto shade = [pBest, back](int brightest) {
                    return QColor(std::min(255, pBest[3] * brightest / back),
                            std::min(255, pBest[4] * brightest / back),
                            std::min(255, pBest[5] * brightest / back));
                };
                const int backHeight = std::max(1, std::min(back, 127) * height / 127);
                const int frontHeight = std::min<int>(pBest[5], 127) * height / 127;
                painter.fillRect(x, height - backHeight, 1, backHeight, shade(191));
                painter.fillRect(x, height - frontHeight, 1, frontHeight, shade(255));
            });
            return image;
        }
    }

    const QByteArray blue = readSection(datPath, "PWAV");
    if (blue.isEmpty()) {
        return {};
    }
    forEachColumn(blue.size(), [&](int x, int first, int last) {
        int level = 0;
        for (int i = first; i < last; ++i) {
            level = std::max(level, blue.at(i) & 0x1f);
        }
        const int columnHeight = std::max(1, level * height / 31);
        painter.fillRect(x, height - columnHeight, 1, columnHeight, QColor(0x4a, 0x90, 0xe8));
    });
    return image;
}

QImage readCover(const QString& path, const QSize& size) {
    QImageReader reader(path);
    // Decoding a JPEG at the wanted size is much cheaper than scaling it after.
    const QSize full = reader.size();
    if (full.isValid()) {
        reader.setScaledSize(full.scaled(size, Qt::KeepAspectRatio));
    }
    return reader.read();
}

} // namespace

RekordboxPreviews& RekordboxPreviews::instance() {
    // Ends with the application, before the pixmaps lose it.
    static RekordboxPreviews* s_pInstance = new RekordboxPreviews;
    return *s_pInstance;
}

RekordboxPreviews::RekordboxPreviews()
        : QObject(qApp),
          m_cache(kCacheSize) {
    m_pool.setMaxThreadCount(1);
    m_pool.setThreadPriority(QThread::LowestPriority);
    m_loadedTimer.setSingleShot(true);
    m_loadedTimer.setInterval(kRepaintMillis);
    connect(&m_loadedTimer, &QTimer::timeout, this, &RekordboxPreviews::loaded);
}

const QPixmap* RekordboxPreviews::get(Kind kind,
        const QString& path,
        const QSize& size,
        bool load,
        bool* pMissing) {
    *pMissing = false;
    if (path.isEmpty() || size.isEmpty()) {
        return nullptr;
    }
    const QString key = QStringLiteral("%1|%2x%3|%4")
                                .arg(static_cast<int>(kind))
                                .arg(size.width())
                                .arg(size.height())
                                .arg(path);
    if (const QPixmap* pPixmap = m_cache.object(key)) {
        return pPixmap->isNull() ? nullptr : pPixmap;
    }
    *pMissing = true;
    if (!load || key == m_loadingKey) {
        return nullptr;
    }
    // Painted again before it was its turn: move it to the front.
    m_requests.removeIf([&key](const Request& request) { return request.key == key; });
    m_requests.prepend(Request{key, kind, path, size});
    if (m_requests.size() > kMaxRequests) {
        m_requests.removeLast();
    }
    startNext();
    return nullptr;
}

void RekordboxPreviews::startNext() {
    if (!m_loadingKey.isEmpty() || m_requests.isEmpty()) {
        return;
    }
    const Request request = m_requests.takeFirst();
    m_loadingKey = request.key;
    m_pool.start([this, request, generation = m_generation] {
        const QImage image = request.kind == Kind::Cover
                ? readCover(request.path, request.size)
                : drawWaveform(request.path, request.size);
        QMetaObject::invokeMethod(
                this,
                [this, request, generation, image] {
                    m_loadingKey.clear();
                    if (generation == m_generation) {
                        // A null pixmap records that the drive has none.
                        const auto kib = static_cast<int>(image.sizeInBytes() / 1024);
                        m_cache.insert(request.key,
                                new QPixmap(QPixmap::fromImage(image)),
                                kib + 1);
                        if (!m_loadedTimer.isActive()) {
                            m_loadedTimer.start();
                        }
                    }
                    startNext();
                },
                Qt::QueuedConnection);
    });
}

void RekordboxPreviews::clear() {
    ++m_generation;
    m_requests.clear();
    m_cache.clear();
}

RekordboxPreviewDelegate::RekordboxPreviewDelegate(
        QTableView* pTableView, RekordboxPreviews::Kind kind)
        : TableItemDelegate(pTableView),
          m_kind(kind) {
    connect(&RekordboxPreviews::instance(), &RekordboxPreviews::loaded, this, [this] {
        m_pTableView->viewport()->update();
    });
}

void RekordboxPreviewDelegate::slotCachedOnly(bool cachedOnly) {
    m_cachedOnly = cachedOnly;
    if (!cachedOnly && m_missed) {
        m_missed = false;
        m_pTableView->viewport()->update();
    }
}

void RekordboxPreviewDelegate::paintItem(QPainter* pPainter,
        const QStyleOptionViewItem& option,
        const QModelIndex& index) const {
    paintItemBackground(pPainter, option, index);
    QRect area = option.rect.adjusted(kMargin, kMargin, -kMargin, -kMargin);
    if (m_kind == RekordboxPreviews::Kind::Cover) {
        const int side = std::min(area.width(), area.height());
        area = QRect(area.left() + (area.width() - side) / 2,
                area.top() + (area.height() - side) / 2,
                side,
                side);
    } else {
        area.adjust(kMargin, kMargin, -kMargin, -kMargin);
    }
    bool missing = false;
    const QPixmap* pPixmap = RekordboxPreviews::instance().get(m_kind,
            index.data(Qt::DisplayRole).toString(),
            area.size(),
            !m_cachedOnly,
            &missing);
    if (pPixmap) {
        pPainter->drawPixmap(area.left() + (area.width() - pPixmap->width()) / 2,
                area.top() + (area.height() - pPixmap->height()) / 2,
                *pPixmap);
        return;
    }
    m_missed |= missing && m_cachedOnly;
    if (m_kind == RekordboxPreviews::Kind::Cover) {
        pPainter->fillRect(area, QColor(0x33, 0x33, 0x33));
    }
}
