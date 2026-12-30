#include "widget/wrx3panels.h"

#include <QDir>
#include <QFile>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QTableView>
#include <QtEndian>

#include "control/controlobject.h"
#include "moc_wrx3panels.cpp"
#include "preferences/systemsettings.h"
#include "recording/recordingmanager.h"
#include "skin/legacy/skincontext.h"
#include "util/math.h"
#include "widget/wsearchlineedit.h"

namespace {

const QColor kPanel(0x1d, 0x1d, 0x1d);
const QColor kHead(0x33, 0x33, 0x33);
const QColor kHeadText(0xb4, 0xb4, 0xb4);
const QColor kText(0xf2, 0xf2, 0xf2);
const QColor kBlue(0x2b, 0x73, 0xd5);
const QColor kButton(0x26, 0x2a, 0x27);
const QColor kButtonEdge(0x6b, 0x71, 0x6c);
const QColor kRed(0xe8, 0x50, 0x2e);
const QColor kOlive(0x7d, 0x82, 0x7a);

constexpr int kEjectConfirmMs = 3000;
constexpr int kSourceRowPitch = 62;
constexpr int kFileRowHeight = 44;

QFont uiFont(int pixelSize, QFont::Weight weight = QFont::Normal) {
    QFont font(QStringLiteral("Inter"));
    font.setPixelSize(pixelSize);
    font.setWeight(weight);
    return font;
}

QFont listFont(int pixelSize) {
    QFont font(QStringLiteral("Noto Sans"));
    font.setPixelSize(pixelSize);
    return font;
}

void text(QPainter* pPainter,
        const QRect& rect,
        int flags,
        const QString& string,
        const QFont& font,
        const QColor& color) {
    pPainter->setFont(font);
    pPainter->setPen(color);
    pPainter->drawText(rect,
            flags | Qt::AlignVCenter | Qt::TextSingleLine,
            pPainter->fontMetrics().elidedText(string, Qt::ElideRight, rect.width()));
}

QString gigabytes(qint64 bytes) {
    return QString::number(static_cast<double>(bytes) / 1e9, 'f', 1) + QStringLiteral(" GB");
}

QString clock(int seconds) {
    return QStringLiteral("%1:%2")
            .arg(seconds / 60, 2, 10, QLatin1Char('0'))
            .arg(seconds % 60, 2, 10, QLatin1Char('0'));
}

/// Length of a WAV file from its header, empty for anything else.
QString wavLength(const QFileInfo& info) {
    if (info.suffix().compare(QLatin1String("wav"), Qt::CaseInsensitive) != 0) {
        return QString();
    }
    QFile file(info.filePath());
    if (!file.open(QIODevice::ReadOnly)) {
        return QString();
    }
    const QByteArray head = file.read(44);
    if (head.size() < 44 || !head.startsWith("RIFF")) {
        return QString();
    }
    const quint32 bytesPerSecond = qFromLittleEndian<quint32>(head.constData() + 28);
    if (bytesPerSecond == 0) {
        return QString();
    }
    return clock(static_cast<int>(info.size() / bytesPerSecond));
}

} // namespace

WRx3Panel::WRx3Panel(QWidget* pParent)
        : WWidget(pParent),
          m_pressedId(-1) {
}

void WRx3Panel::setup(const QDomNode& /*node*/, const SkinContext& /*context*/) {
}

void WRx3Panel::paintEvent(QPaintEvent* /*pEvent*/) {
    QPainter painter(this);
    m_targets.clear();
    paintPanel(&painter);
}

void WRx3Panel::addTarget(int id, const QRect& rect) {
    m_targets.append(Target{id, rect});
}

int WRx3Panel::targetAt(const QPoint& pos) const {
    for (const Target& target : m_targets) {
        if (target.rect.contains(pos)) {
            return target.id;
        }
    }
    return -1;
}

void WRx3Panel::cancelPress() {
    if (m_pressedId >= 0) {
        m_pressedId = -1;
        update();
    }
}

void WRx3Panel::mousePressEvent(QMouseEvent* pEvent) {
    m_pressedId = targetAt(pEvent->position().toPoint());
    pEvent->accept();
    update();
}

void WRx3Panel::mouseReleaseEvent(QMouseEvent* pEvent) {
    const int id = m_pressedId;
    m_pressedId = -1;
    pEvent->accept();
    update();
    if (id >= 0 && targetAt(pEvent->position().toPoint()) == id) {
        tapped(id);
    }
}

void WRx3Panel::paintButton(QPainter* pPainter,
        int id,
        const QRect& rect,
        const QString& label,
        const QColor& fill,
        const QColor& textColor,
        int pixelSize) {
    pPainter->fillRect(rect, isPressed(id) ? kBlue : fill);
    pPainter->setPen(kButtonEdge);
    pPainter->drawRect(rect.adjusted(0, 0, -1, -1));
    text(pPainter,
            rect.adjusted(4, 0, -4, 0),
            Qt::AlignHCenter,
            label,
            uiFont(pixelSize, QFont::Medium),
            isPressed(id) ? kText : textColor);
    addTarget(id, rect);
}

// static
void WRx3Panel::paintUsbIcon(QPainter* pPainter, const QRect& rect) {
    const int w = rect.width();
    const int h = rect.height();
    pPainter->fillRect(QRect(rect.x() + w / 4, rect.y(), w - 2 * (w / 4), h / 3), kText);
    pPainter->fillRect(QRect(rect.x(), rect.y() + h / 3, w, h - h / 3), kText);
}

// ---------------------------------------------------------------- SOURCE

namespace {
constexpr int kTargetRecordHere = 100;
constexpr int kTargetEject = 101;
} // namespace

WRx3Source::WRx3Source(QWidget* pParent)
        : WRx3Panel(pParent),
          m_selected(0),
          m_ejecting(false) {
    m_ejectArmed.setSingleShot(true);
    m_ejectArmed.setInterval(kEjectConfirmMs);
    connect(&m_ejectArmed, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    if (SystemSettings* pSettings = SystemSettings::tryInstance()) {
        connect(pSettings, &SystemSettings::usbRowsChanged, this, &WRx3Source::refreshDrives);
        connect(pSettings, &SystemSettings::driveInfoChanged, this, &WRx3Source::refreshDrives);
        connect(pSettings, &SystemSettings::usbRecordingChanged, this, &WRx3Source::refreshDrives);
    }
    refreshDrives();
}

void WRx3Source::showEvent(QShowEvent* pEvent) {
    refreshDrives();
    WRx3Panel::showEvent(pEvent);
}

void WRx3Source::refreshDrives() {
    const QString selected =
            m_selected < m_rows.size() ? m_rows.at(m_selected).mountPoint : QString();
    m_rows.clear();
    m_selected = 0;
    if (SystemSettings* pSettings = SystemSettings::tryInstance()) {
        const int count = pSettings->usbRowLabels().size();
        for (int i = 0; i < count; ++i) {
            const SystemSettings::DriveInfo info = pSettings->driveInfo(i);
            m_rows.append(Row{info.label,
                    info.mountPoint,
                    info.hasRekordbox,
                    info.songs,
                    info.playlists,
                    info.bytesTotal,
                    info.bytesFree,
                    info.isLibraryDamaged});
            if (info.mountPoint == selected) {
                m_selected = i;
            }
        }
    }
    if (m_rows.isEmpty() || m_rows.at(m_selected).mountPoint != selected) {
        // An armed eject must never act on a drive it wasn't armed for.
        m_ejectArmed.stop();
    }
    update();
}

void WRx3Source::paintPanel(QPainter* pPainter) {
    SystemSettings* pSettings = SystemSettings::tryInstance();
    const int target = pSettings ? pSettings->recordTargetRow() : -1;
    const int recording = pSettings ? pSettings->recordingRowIndex() : -1;

    pPainter->fillRect(rect(), Qt::black);
    pPainter->fillRect(QRect(0, 0, 588, 28), kHead);
    pPainter->fillRect(QRect(594, 0, width() - 594, 28), kHead);
    text(pPainter, QRect(14, 0, 300, 28), Qt::AlignLeft, tr("DEVICE NAME"), uiFont(13), kHeadText);
    text(pPainter, QRect(608, 0, 300, 28), Qt::AlignLeft, tr("INFO"), uiFont(13), kHeadText);

    for (int i = 0; 28 + i * kSourceRowPitch < height(); ++i) {
        const QRect row(0, 28 + i * kSourceRowPitch, 588, kSourceRowPitch - 2);
        if (i >= m_rows.size()) {
            pPainter->fillRect(row, kPanel);
            continue;
        }
        const Row& drive = m_rows.at(i);
        pPainter->fillRect(row, i == m_selected || isPressed(i) ? kBlue : kPanel);
        static const QColor kChips[] = {QColor(0x1f, 0x6e, 0x80),
                QColor(0x8a, 0x52, 0x14),
                QColor(0x4b, 0x6a, 0x2c),
                QColor(0x5a, 0x45, 0x80)};
        pPainter->fillRect(QRect(0, row.y(), 78, row.height()), kChips[i % 4]);
        paintUsbIcon(pPainter, QRect(32, row.y() + 10, 14, 20));
        text(pPainter,
                QRect(0, row.y() + 34, 78, 18),
                Qt::AlignHCenter,
                pSettings ? pSettings->usbRowBadge(i) : QString(),
                uiFont(14, QFont::Medium),
                kText);
        QStringList tags;
        if (drive.hasRekordbox) {
            tags << (drive.songs < 0 ? tr("Reading rekordbox") : QStringLiteral("rekordbox"));
        }
        if (i == recording) {
            tags << tr("Recording");
        } else if (i == target) {
            tags << tr("Records here");
        }
        text(pPainter, QRect(94, row.y(), 270, row.height()), Qt::AlignLeft, drive.label, listFont(20), kText);
        text(pPainter,
                QRect(364, row.y(), 206, row.height()),
                Qt::AlignRight,
                tags.join(QStringLiteral(" / ")),
                uiFont(15),
                kText);
        addTarget(i, row);
    }

    pPainter->fillRect(QRect(594, 28, width() - 594, height() - 28), kPanel);
    if (m_rows.isEmpty()) {
        text(pPainter,
                QRect(608, 52, width() - 622, 30),
                Qt::AlignLeft,
                tr("Plug in a USB stick"),
                listFont(18),
                kText);
        return;
    }
    const Row& drive = m_rows.at(m_selected);
    const QString pending = tr("Reading");
    const QList<QPair<QString, QString>> lines{
            {tr("Library"),
                    drive.isLibraryDamaged   ? tr("Damaged")
                            : drive.hasRekordbox ? QStringLiteral("rekordbox")
                                                 : tr("Files only")},
            {tr("Songs"),
                    !drive.hasRekordbox       ? QStringLiteral("-")
                            : drive.songs < 0 ? pending
                                              : QString::number(drive.songs)},
            {tr("Playlists"),
                    !drive.hasRekordbox           ? QStringLiteral("-")
                            : drive.playlists < 0 ? pending
                                                  : QString::number(drive.playlists)},
            {tr("Total"), gigabytes(drive.bytesTotal)},
            {tr("Available"), gigabytes(drive.bytesFree)}};
    for (int i = 0; i < lines.size(); ++i) {
        const QRect line(608, 34 + i * 40, width() - 622, 40);
        text(pPainter, line, Qt::AlignLeft, lines.at(i).first, uiFont(14), kHeadText);
        text(pPainter, line, Qt::AlignRight, lines.at(i).second, uiFont(18), kText);
        pPainter->fillRect(QRect(line.x(), line.bottom(), line.width(), 1), Qt::black);
    }

    const bool isTarget = m_selected == target;
    paintButton(pPainter,
            kTargetRecordHere,
            QRect(608, 252, width() - 622, 56),
            isTarget ? tr("RECORDS TO THIS USB") : tr("RECORD TO THIS USB"),
            isTarget ? kOlive : kButton,
            isTarget ? QColor(Qt::black) : kText,
            17);
    paintButton(pPainter,
            kTargetEject,
            QRect(608, 320, width() - 622, 56),
            m_ejecting                      ? tr("EJECTING")
                    : m_ejectArmed.isActive() ? tr("TAP AGAIN TO EJECT")
                                              : tr("EJECT"),
            m_ejectArmed.isActive() ? kRed : kButton,
            m_ejectArmed.isActive() ? QColor(Qt::black) : kText,
            17);
}

void WRx3Source::tapped(int id) {
    SystemSettings* pSettings = SystemSettings::tryInstance();
    if (!pSettings || m_ejecting || m_rows.isEmpty()) {
        return;
    }
    if (id == kTargetRecordHere) {
        m_ejectArmed.stop();
        pSettings->setRecordTargetRow(m_selected);
        return;
    }
    if (id == kTargetEject) {
        if (!m_ejectArmed.isActive()) {
            m_ejectArmed.start();
            update();
            return;
        }
        m_ejectArmed.stop();
        // Ejecting holds this thread for up to a few seconds while the track
        // files close, so say so first.
        m_ejecting = true;
        repaint();
        pSettings->ejectRow(m_selected);
        m_ejecting = false;
        refreshDrives();
        return;
    }
    if (id < m_rows.size()) {
        m_ejectArmed.stop();
        m_selected = id;
        update();
        pSettings->openRow(id);
    }
}

// ---------------------------------------------------------------- REC

namespace {
constexpr int kTargetRecord = 0;
constexpr int kTargetChange = 1;
constexpr int kTargetPageUp = 2;
constexpr int kTargetPageDown = 3;
} // namespace

WRx3Record::WRx3Record(QWidget* pParent, RecordingManager* pRecordingManager)
        : WRx3Panel(pParent),
          m_page(0),
          m_pRecordingManager(pRecordingManager) {
    connect(m_pRecordingManager,
            &RecordingManager::durationRecorded,
            this,
            [this](const QString& duration) {
                if (duration != m_duration) {
                    m_duration = duration;
                    update();
                }
            });
    connect(m_pRecordingManager, &RecordingManager::isRecording, this, [this](bool active) {
        if (!active) {
            m_duration.clear();
        }
        // The recorder closes its file after it reports the stop.
        QTimer::singleShot(500, this, &WRx3Record::refreshFiles);
        update();
    });
    if (SystemSettings* pSettings = SystemSettings::tryInstance()) {
        connect(pSettings, &SystemSettings::usbRowsChanged, this, &WRx3Record::refreshFiles);
        connect(pSettings, &SystemSettings::driveInfoChanged, this, &WRx3Record::refreshFiles);
        connect(pSettings, &SystemSettings::usbRecordingChanged, this, &WRx3Record::refreshFiles);
    }
}

void WRx3Record::showEvent(QShowEvent* pEvent) {
    refreshFiles();
    WRx3Panel::showEvent(pEvent);
}

void WRx3Record::refreshFiles() {
    if (!isVisible()) {
        return;
    }
    m_files.clear();
    SystemSettings* pSettings = SystemSettings::tryInstance();
    const int row = pSettings ? pSettings->recordTargetRow() : -1;
    if (row >= 0) {
        const QDir dir(QDir(pSettings->driveInfo(row).mountPoint).filePath(QStringLiteral("Recordings")));
        const QFileInfoList files = dir.entryInfoList(QDir::Files, QDir::Time);
        for (const QFileInfo& info : files) {
            if (info.suffix() == QLatin1String("cue")) {
                continue;
            }
            m_files.append(File{info.fileName(),
                    wavLength(info),
                    QStringLiteral("%1 MB").arg((info.size() + 500000) / 1000000)});
        }
    }
    m_page = 0;
    update();
}

void WRx3Record::paintPanel(QPainter* pPainter) {
    SystemSettings* pSettings = SystemSettings::tryInstance();
    const bool recording = m_pRecordingManager->isRecordingActive() ||
            (pSettings && pSettings->recordingRowIndex() >= 0);
    const int target = pSettings ? pSettings->recordTargetRow() : -1;

    pPainter->fillRect(rect(), Qt::black);
    pPainter->fillRect(QRect(6, 4, 336, height() - 8), QColor(0x19, 0x1b, 0x1a));
    pPainter->fillRect(QRect(6, 4, 336, 24), QColor(0x2d, 0x33, 0x2f));
    pPainter->fillRect(QRect(6, 28, 336, 2), QColor(0x35, 0x60, 0x6b));
    text(pPainter, QRect(16, 4, 300, 24), Qt::AlignLeft, tr("MASTER REC"), uiFont(13, QFont::Medium), QColor(0xd4, 0xd4, 0xd4));

    const QRect display(20, 46, 308, 128);
    pPainter->fillRect(display, QColor(0x09, 0x09, 0x09));
    pPainter->setPen(QColor(0x3a, 0x3d, 0x3b));
    pPainter->drawRect(display.adjusted(0, 0, -1, -1));
    text(pPainter,
            QRect(35, 58, 280, 20),
            Qt::AlignLeft,
            recording            ? tr("RECORDING")
                    : target < 0 ? tr("NO USB TO RECORD TO")
                                 : tr("READY"),
            uiFont(15, QFont::Medium),
            recording ? kRed : QColor(0xc8, 0xc8, 0xc8));
    text(pPainter,
            QRect(35, 88, 280, 76),
            Qt::AlignLeft,
            m_duration.isEmpty() ? QStringLiteral("00:00") : m_duration,
            uiFont(m_duration.size() > 5 ? 52 : 64, QFont::Light),
            recording ? kText : QColor(0x9a, 0x9a, 0x9a));

    const QRect button(20, 188, 308, 104);
    paintButton(pPainter,
            kTargetRecord,
            button,
            QString(),
            recording ? QColor(0x8c, 0x22, 0x10) : kButton,
            kText,
            26);
    pPainter->setPen(Qt::NoPen);
    const bool usable = recording || target >= 0;
    if (recording) {
        pPainter->fillRect(QRect(96, 228, 24, 24), kText);
    } else {
        pPainter->setRenderHint(QPainter::Antialiasing);
        pPainter->setBrush(usable ? QColor(0xff, 0x4a, 0x2e) : QColor(0x5a, 0x5a, 0x5a));
        pPainter->drawEllipse(QRect(96, 226, 28, 28));
        pPainter->setRenderHint(QPainter::Antialiasing, false);
        pPainter->setBrush(Qt::NoBrush);
    }
    text(pPainter,
            QRect(140, 188, 180, 104),
            Qt::AlignLeft,
            recording ? tr("STOP") : tr("RECORD"),
            uiFont(26, QFont::Medium),
            usable ? kText : QColor(0x8a, 0x8a, 0x8a));

    pPainter->fillRect(QRect(20, 306, 308, 1), QColor(0x3a, 0x3d, 0x3b));
    paintUsbIcon(pPainter, QRect(22, 324, 22, 36));
    const QString label = pSettings ? pSettings->recordTargetLabel() : QString();
    text(pPainter,
            QRect(64, 320, 172, 18),
            Qt::AlignLeft,
            target < 0 && !label.isEmpty() ? tr("NOT PLUGGED IN") : tr("SAVES TO USB STICK"),
            uiFont(13),
            QColor(0xa6, 0xa6, 0xa6));
    text(pPainter,
            QRect(64, 338, 172, 30),
            Qt::AlignLeft,
            label.isEmpty() ? tr("No stick") : label,
            uiFont(22, QFont::Medium),
            kText);
    paintButton(pPainter, kTargetChange, QRect(244, 322, 84, 46), tr("CHANGE"), kButton, kText, 14);
    text(pPainter,
            QRect(20, 380, 308, 24),
            Qt::AlignLeft,
            tr("Stop recording before you unplug the stick."),
            listFont(14),
            QColor(0xc8, 0xc8, 0xc8));

    // The list
    const int left = 350;
    const int right = width() - 6;
    pPainter->fillRect(QRect(left, 4, right - left, 44), kHead);
    text(pPainter, QRect(left + 14, 4, 200, 44), Qt::AlignLeft, tr("RECORDINGS"), uiFont(14), kHeadText);
    const int perPage = (height() - 48) / kFileRowHeight;
    const int pages = (static_cast<int>(m_files.size()) + perPage - 1) / perPage;
    int columnsRight = right;
    if (pages > 1) {
        columnsRight = right - 128;
        paintButton(pPainter, kTargetPageUp, QRect(right - 126, 4, 62, 44), QStringLiteral("\u25B2"), kHead, m_page > 0 ? kText : QColor(0x70, 0x70, 0x70), 16);
        paintButton(pPainter, kTargetPageDown, QRect(right - 62, 4, 62, 44), QStringLiteral("\u25BC"), kHead, m_page < pages - 1 ? kText : QColor(0x70, 0x70, 0x70), 16);
    }
    text(pPainter, QRect(columnsRight - 224, 4, 100, 44), Qt::AlignRight, tr("LENGTH"), uiFont(14), kHeadText);
    text(pPainter, QRect(columnsRight - 116, 4, 100, 44), Qt::AlignRight, tr("SIZE"), uiFont(14), kHeadText);
    if (m_files.isEmpty()) {
        text(pPainter,
                QRect(left + 14, 60, right - left - 28, 30),
                Qt::AlignLeft,
                target < 0 ? tr("Plug in a USB stick to record to") : tr("Nothing recorded on this stick yet"),
                listFont(17),
                QColor(0xa6, 0xa6, 0xa6));
    }
    for (int i = 0; i < perPage && m_page * perPage + i < m_files.size(); ++i) {
        const File& file = m_files.at(m_page * perPage + i);
        const QRect row(left, 48 + i * kFileRowHeight, right - left, kFileRowHeight);
        pPainter->fillRect(row, i % 2 ? QColor(0x2a, 0x2a, 0x2a) : QColor(Qt::black));
        text(pPainter, QRect(left + 14, row.y(), columnsRight - left - 250, row.height()), Qt::AlignLeft, file.name, listFont(17), kText);
        text(pPainter, QRect(columnsRight - 224, row.y(), 100, row.height()), Qt::AlignRight, file.length, listFont(17), kText);
        text(pPainter, QRect(columnsRight - 116, row.y(), 100, row.height()), Qt::AlignRight, file.size, listFont(17), kText);
    }
}

void WRx3Record::tapped(int id) {
    SystemSettings* pSettings = SystemSettings::tryInstance();
    if (!pSettings) {
        return;
    }
    switch (id) {
    case kTargetRecord: {
        const int running = pSettings->recordingRowIndex();
        const int row = running >= 0 ? running : pSettings->recordTargetRow();
        if (row >= 0) {
            pSettings->toggleRecordRow(row);
        } else if (m_pRecordingManager->isRecordingActive()) {
            m_pRecordingManager->stopRecording();
        }
        break;
    }
    case kTargetChange: {
        const int count = pSettings->usbRowLabels().size();
        if (count > 0 && pSettings->recordingRowIndex() < 0) {
            pSettings->setRecordTargetRow((pSettings->recordTargetRow() + 1) % count);
        }
        break;
    }
    case kTargetPageUp:
        m_page = qMax(0, m_page - 1);
        update();
        break;
    case kTargetPageDown: {
        const int perPage = (height() - 48) / kFileRowHeight;
        if ((m_page + 1) * perPage < m_files.size()) {
            ++m_page;
        }
        update();
        break;
    }
    default:
        break;
    }
}

// ---------------------------------------------------------------- keyboard

namespace {
// Above every QChar a key can carry.
constexpr int kKeyDigits = 0x10000;
constexpr int kKeyBackspace = 0x10001;
constexpr int kKeyClear = 0x10002;
} // namespace

WRx3Keyboard::WRx3Keyboard(QWidget* pParent)
        : WRx3Panel(pParent),
          m_digits(false) {
}

WSearchLineEdit* WRx3Keyboard::searchBox() {
    if (!m_pSearchBox) {
        m_pSearchBox = window()->findChild<WSearchLineEdit*>();
    }
    return m_pSearchBox;
}

void WRx3Keyboard::paintPanel(QPainter* pPainter) {
    pPainter->fillRect(rect(), QColor(0x20, 0x22, 0x21));
    const QColor key(0x36, 0x3a, 0x37);
    const QString rows[2][3] = {
            {QStringLiteral("QWERTYUIOP"), QStringLiteral("ASDFGHJKL"), QStringLiteral("ZXCVBNM")},
            {QStringLiteral("1234567890"), QStringLiteral("-&'()/+#,"), QStringLiteral(".!?_:\"*")}};
    const int starts[3] = {115, 155, 235};
    for (int r = 0; r < 3; ++r) {
        const QString& keys = rows[m_digits ? 1 : 0][r];
        for (int i = 0; i < keys.size(); ++i) {
            paintButton(pPainter,
                    keys.at(i).unicode(),
                    QRect(starts[r] + i * 80, 8 + r * 58, 73, 53),
                    QString(keys.at(i)),
                    key,
                    kText,
                    20);
        }
    }
    paintButton(pPainter, kKeyBackspace, QRect(924, 8, 84, 53), QStringLiteral("\u232B"), key, kText, 22);
    paintButton(pPainter, kKeyClear, QRect(910, 66, 98, 53), tr("CLEAR"), key, kText, 17);
    paintButton(pPainter, ' ', QRect(910, 124, 98, 53), tr("SPACE"), key, kText, 17);
    paintButton(pPainter, kKeyDigits, QRect(14, 124, 98, 53), m_digits ? QStringLiteral("ABC") : QStringLiteral("123"), key, kText, 18);
}

void WRx3Keyboard::tapped(int id) {
    if (id == kKeyDigits) {
        m_digits = !m_digits;
        update();
        return;
    }
    WSearchLineEdit* pSearch = searchBox();
    QLineEdit* pEdit = pSearch && pSearch->isEnabled() ? pSearch->lineEdit() : nullptr;
    if (!pEdit) {
        return;
    }
    pEdit->deselect();
    pEdit->end(false);
    switch (id) {
    case kKeyBackspace:
        pEdit->backspace();
        break;
    case kKeyClear:
        pEdit->clear();
        break;
    default:
        pEdit->insert(QString(QChar(id)).toLower());
        break;
    }
}

// ---------------------------------------------------------------- LOAD 1 / 2

namespace {
constexpr int kLoadButtonsWidth = 272;
constexpr int kLoadButtonsHeight = 60;
} // namespace

WRx3LoadButtons::WRx3LoadButtons(QTableView* pTable)
        : WRx3Panel(pTable->viewport()),
          m_pTable(pTable) {
    hide();
    pTable->viewport()->installEventFilter(this);
    connect(pTable->verticalScrollBar(),
            &QScrollBar::valueChanged,
            this,
            &WRx3LoadButtons::follow);
}

void WRx3LoadButtons::watchSelection() {
    // setModel() gives the table a new selection model.
    QItemSelectionModel* pSelection = m_pTable->selectionModel();
    if (!pSelection || m_pWatchedSelection == pSelection) {
        return;
    }
    m_pWatchedSelection = pSelection;
    connect(pSelection,
            &QItemSelectionModel::selectionChanged,
            this,
            &WRx3LoadButtons::follow);
    connect(m_pTable->model(),
            &QAbstractItemModel::modelReset,
            this,
            &WRx3LoadButtons::follow,
            Qt::QueuedConnection);
}

void WRx3LoadButtons::follow() {
    watchSelection();
    const QModelIndexList rows = m_pTable->selectionModel()
            ? m_pTable->selectionModel()->selectedRows()
            : QModelIndexList();
    if (rows.size() != 1) {
        hide();
        return;
    }
    const int row = rows.first().row();
    const int y = m_pTable->rowViewportPosition(row);
    const int h = m_pTable->rowHeight(row);
    const QWidget* pViewport = m_pTable->viewport();
    if (y + h <= 0 || y >= pViewport->height()) {
        hide();
        return;
    }
    // Taller than the row, so that a finger finds them.
    const int height = math_max(h, kLoadButtonsHeight);
    const int top = math_clamp(
            y + (h - height) / 2, 0, math_max(0, pViewport->height() - height));
    setGeometry(pViewport->width() - kLoadButtonsWidth, top, kLoadButtonsWidth, height);
    show();
    raise();
}

bool WRx3LoadButtons::eventFilter(QObject* pObject, QEvent* pEvent) {
    // Scrolling a table also scrolls the children of its viewport.
    if (pEvent->type() == QEvent::Paint || pEvent->type() == QEvent::Resize) {
        QMetaObject::invokeMethod(this, &WRx3LoadButtons::follow, Qt::QueuedConnection);
    }
    return WRx3Panel::eventFilter(pObject, pEvent);
}

void WRx3LoadButtons::paintPanel(QPainter* pPainter) {
    pPainter->fillRect(rect(), kBlue);
    for (int deck = 1; deck <= 2; ++deck) {
        const QRect half((deck - 1) * kLoadButtonsWidth / 2, 0, kLoadButtonsWidth / 2, height());
        const QRect face = half.adjusted(4, 4, -4, -4);
        pPainter->fillRect(face, isPressed(deck) ? QColor(Qt::white) : QColor(0xe4, 0xe4, 0xe4));
        text(pPainter,
                face,
                Qt::AlignHCenter,
                tr("LOAD %1").arg(deck),
                uiFont(19, QFont::DemiBold),
                QColor(0x1c, 0x1c, 0x1c));
        addTarget(deck, half);
    }
}

void WRx3LoadButtons::tapped(int id) {
    const ConfigKey key(QStringLiteral("[Channel%1]").arg(id), QStringLiteral("LoadSelectedTrack"));
    ControlObject::set(key, 1.0);
    ControlObject::set(key, 0.0);
}
