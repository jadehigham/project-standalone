#include "widget/wrx3browse.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

#include "library/harmonicmatch.h"
#include "moc_wrx3browse.cpp"
#include "preferences/systemsettings.h"
#include "util/math.h"

namespace {

const QColor kPanel(0x1c, 0x1c, 0x1c);
const QColor kAlternate(0x2a, 0x2a, 0x2a);
const QColor kHead(0x33, 0x33, 0x33);
const QColor kDim(0xb4, 0xb4, 0xb4);
const QColor kText(0xf2, 0xf2, 0xf2);
const QColor kOff(0x6a, 0x6a, 0x6a);
const QColor kBlue(0x2b, 0x73, 0xd5);
const QColor kPressed(0x4b, 0x51, 0x4a);
const QColor kButtonEdge(0x6b, 0x71, 0x6c);

// A finger moves a little while it taps.
constexpr int kDragDistance = 12;
constexpr int kFlickTickMs = 16;

constexpr int kRailPitch = 49;
constexpr int kRowHeight = 49;
constexpr int kHeadingHeight = 30;
constexpr int kLettersWidth = 40;
constexpr int kLettersFromEntries = 30;

constexpr int kTargetBack = 100;

QFont uiFont(int pixelSize, QFont::Weight weight = QFont::Medium) {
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

const QString kLetters = QStringLiteral("#ABCDEFGHIJKLMNOPQRSTUVWXYZ");

/// Position in kLetters of the letter a name is listed under.
int letterOf(const QString& name) {
    if (name.isEmpty()) {
        return 0;
    }
    // An accent is a character of its own after this.
    const QChar first = name.left(1).normalized(QString::NormalizationForm_D).at(0).toUpper();
    const int letter = first.unicode() - 'A' + 1;
    if (letter >= 1 && letter < kLetters.size()) {
        return letter;
    }
    return first.isLetter() ? static_cast<int>(kLetters.size()) : 0;
}

} // namespace

// ------------------------------------------------------------- scrolling

WRx3ScrollPanel::WRx3ScrollPanel(QWidget* pParent)
        : WRx3Panel(pParent),
          m_offset(0),
          m_pressY(0),
          m_pressOffset(0),
          m_lastY(0),
          m_scrolling(false),
          m_speed(0) {
    m_flick.setInterval(kFlickTickMs);
    connect(&m_flick, &QTimer::timeout, this, &WRx3ScrollPanel::flickOn);
}

void WRx3ScrollPanel::setOffset(int offset) {
    offset = math_clamp(offset, 0, math_max(0, contentHeight() - height()));
    if (offset != m_offset) {
        m_offset = offset;
        update();
    }
}

void WRx3ScrollPanel::stopScrolling() {
    m_flick.stop();
    m_scrolling = false;
    m_speed = 0;
}

void WRx3ScrollPanel::mousePressEvent(QMouseEvent* pEvent) {
    const bool wasMoving = m_flick.isActive();
    stopScrolling();
    m_pressY = pEvent->position().toPoint().y();
    m_pressOffset = m_offset;
    m_lastY = m_pressY;
    m_sinceMove.start();
    WRx3Panel::mousePressEvent(pEvent);
    if (wasMoving) {
        // This touch is only to stop it.
        cancelPress();
    }
}

void WRx3ScrollPanel::mouseMoveEvent(QMouseEvent* pEvent) {
    pEvent->accept();
    if (!(pEvent->buttons() & Qt::LeftButton)) {
        return;
    }
    const int y = pEvent->position().toPoint().y();
    if (!m_scrolling && std::abs(y - m_pressY) < kDragDistance) {
        return;
    }
    m_scrolling = true;
    cancelPress();
    const qint64 elapsed = math_max<qint64>(1, m_sinceMove.restart());
    const double speed = static_cast<double>(m_lastY - y) / static_cast<double>(elapsed);
    m_speed = 0.6 * m_speed + 0.4 * speed;
    m_lastY = y;
    setOffset(m_pressOffset + m_pressY - y);
}

void WRx3ScrollPanel::mouseReleaseEvent(QMouseEvent* pEvent) {
    WRx3Panel::mouseReleaseEvent(pEvent);
    if (m_scrolling && m_sinceMove.elapsed() < 80 && std::abs(m_speed) > 0.1) {
        m_flick.start();
    }
    m_scrolling = false;
}

void WRx3ScrollPanel::flickOn() {
    const int before = m_offset;
    setOffset(m_offset + static_cast<int>(std::lround(m_speed * kFlickTickMs)));
    m_speed *= 0.965;
    if (m_offset == before || std::abs(m_speed) < 0.05) {
        stopScrolling();
    }
}

void WRx3ScrollPanel::wheelEvent(QWheelEvent* pEvent) {
    stopScrolling();
    setOffset(m_offset - pEvent->angleDelta().y());
    pEvent->accept();
}

void WRx3ScrollPanel::resizeEvent(QResizeEvent* pEvent) {
    WRx3Panel::resizeEvent(pEvent);
    setOffset(m_offset);
}

// ------------------------------------------------------------ categories

WRx3BrowseRail::WRx3BrowseRail(QWidget* pParent, Rx3Browser* pBrowser)
        : WRx3ScrollPanel(pParent),
          m_pBrowser(pBrowser) {
    connect(m_pBrowser, &Rx3Browser::placeChanged, this, &WRx3BrowseRail::showCategory);
}

void WRx3BrowseRail::showCategory() {
    const int top = static_cast<int>(m_pBrowser->category()) * kRailPitch;
    // The top of it, if there is no room for all of it
    setOffset(math_min(math_max(offset(), top + kRailPitch - height()), top));
    update();
}

void WRx3BrowseRail::resizeEvent(QResizeEvent* pEvent) {
    WRx3ScrollPanel::resizeEvent(pEvent);
    showCategory();
}

int WRx3BrowseRail::contentHeight() const {
    return static_cast<int>(Rx3Browser::Category::Count) * kRailPitch;
}

void WRx3BrowseRail::paintPanel(QPainter* pPainter) {
    pPainter->fillRect(rect(), Qt::black);
    const bool files = m_pBrowser->hasFilesOnly();
    for (int i = 0; i < static_cast<int>(Rx3Browser::Category::Count); ++i) {
        const QRect row(0, i * kRailPitch - offset(), width(), kRailPitch - 2);
        if (!row.intersects(rect())) {
            continue;
        }
        const auto category = static_cast<Rx3Browser::Category>(i);
        const bool open = !m_pBrowser->mountPoint().isEmpty() &&
                m_pBrowser->category() == category;
        pPainter->fillRect(row, open ? kBlue : isPressed(i) ? kPressed : kPanel);
        text(pPainter,
                row.adjusted(14, 0, -4, 0),
                Qt::AlignLeft,
                Rx3Browser::categoryName(category),
                uiFont(16, QFont::DemiBold),
                files && !open ? kOff : kText);
        addTarget(i, row);
    }
    // There is more below or above.
    const int hidden = contentHeight() - height();
    if (hidden > 0) {
        const int length = height() * height() / contentHeight();
        pPainter->fillRect(
                QRect(width() - 4, (height() - length) * offset() / hidden, 4, length), kDim);
    }
}

void WRx3BrowseRail::tapped(int id) {
    m_pBrowser->openCategory(static_cast<Rx3Browser::Category>(id));
}

// ------------------------------------------------------------ the header

WRx3BrowseHeader::WRx3BrowseHeader(QWidget* pParent, Rx3Browser* pBrowser)
        : WRx3Panel(pParent),
          m_pBrowser(pBrowser) {
    connect(m_pBrowser, &Rx3Browser::placeChanged, this, qOverload<>(&QWidget::update));
    if (SystemSettings* pSettings = SystemSettings::tryInstance()) {
        connect(pSettings, &SystemSettings::usbRowsChanged, this, &WRx3BrowseHeader::refreshDrives);
        connect(pSettings,
                &SystemSettings::driveInfoChanged,
                this,
                &WRx3BrowseHeader::refreshDrives);
    }
    refreshDrives();
}

void WRx3BrowseHeader::showEvent(QShowEvent* pEvent) {
    refreshDrives();
    WRx3Panel::showEvent(pEvent);
}

void WRx3BrowseHeader::refreshDrives() {
    // A tap must not reach a drive that has moved under the finger.
    cancelPress();
    m_drives.clear();
    if (SystemSettings* pSettings = SystemSettings::tryInstance()) {
        const int count = pSettings->usbRowLabels().size();
        for (int i = 0; i < count; ++i) {
            const SystemSettings::DriveInfo info = pSettings->driveInfo(i);
            m_drives.append(Drive{pSettings->usbRowBadge(i),
                    info.label,
                    info.mountPoint,
                    info.hasRekordbox && info.songs < 0});
        }
    }
    update();
}

void WRx3BrowseHeader::paintPanel(QPainter* pPainter) {
    pPainter->fillRect(rect(), QColor(0x26, 0x2a, 0x27));
    int left = 14;
    if (m_pBrowser->canGoBack()) {
        const QRect button(0, 0, 64, height());
        pPainter->fillRect(button, isPressed(kTargetBack) ? kBlue : QColor(0x3c, 0x42, 0x3d));
        text(pPainter,
                button.adjusted(0, -4, 0, 0),
                Qt::AlignHCenter,
                QStringLiteral("\u2039"),
                uiFont(34),
                kText);
        addTarget(kTargetBack, button);
        left = 78;
    }

    const int count = static_cast<int>(m_drives.size());
    int right = width() - 4;
    if (count > 0) {
        const int pitch = math_min(174, 500 / count);
        const int first = width() - count * pitch;
        for (int i = 0; i < count; ++i) {
            const Drive& drive = m_drives.at(i);
            const QRect button(first + i * pitch, 2, pitch - 4, height() - 4);
            const bool open = drive.mountPoint == m_pBrowser->mountPoint();
            pPainter->fillRect(button,
                    open               ? kBlue
                            : isPressed(i) ? kPressed
                                           : kPanel);
            pPainter->setPen(open ? kText : kButtonEdge);
            pPainter->drawRect(button.adjusted(0, 0, -1, -1));
            paintUsbIcon(pPainter, QRect(button.x() + 10, button.y() + 12, 12, 19));
            const int x = button.x() + 32;
            text(pPainter,
                    QRect(x, button.y() + 4, button.right() - x - 4, 14),
                    Qt::AlignLeft,
                    drive.reading ? tr("READING") : drive.badge,
                    uiFont(11),
                    open ? kText : kDim);
            text(pPainter,
                    QRect(x, button.y() + 18, button.right() - x - 4, 22),
                    Qt::AlignLeft,
                    drive.label,
                    uiFont(16),
                    kText);
            addTarget(i, button);
        }
        right = first - 10;
    }
    text(pPainter,
            QRect(left, 0, right - left, height()),
            Qt::AlignLeft,
            m_pBrowser->title(),
            uiFont(18),
            kText);
}

void WRx3BrowseHeader::tapped(int id) {
    if (id == kTargetBack) {
        m_pBrowser->back();
    } else if (id < m_drives.size() && !m_drives.at(id).reading) {
        m_pBrowser->switchDrive(m_drives.at(id).mountPoint);
    }
}

// -------------------------------------------------------------- the list

WRx3BrowseList::WRx3BrowseList(QWidget* pParent, Rx3Browser* pBrowser)
        : WRx3ScrollPanel(pParent),
          m_pBrowser(pBrowser),
          m_tops{0},
          m_selected(-1),
          m_letter(-1) {
    setFocusPolicy(Qt::StrongFocus);
    connect(m_pBrowser, &Rx3Browser::placeChanged, this, &WRx3BrowseList::slotPlaceChanged);
    connect(m_pBrowser, &Rx3Browser::entriesChanged, this, &WRx3BrowseList::slotEntriesChanged);
}

// static
bool WRx3BrowseList::canEnter(const Rx3Browser::Entry& entry) {
    return entry.kind == Rx3Browser::Entry::Kind::List ||
            entry.kind == Rx3Browser::Entry::Kind::Tracks;
}

void WRx3BrowseList::layoutRows() {
    m_tops.clear();
    int y = 0;
    for (const auto& entry : m_pBrowser->entries()) {
        m_tops.append(y);
        y += entry.kind == Rx3Browser::Entry::Kind::Heading ? kHeadingHeight : kRowHeight;
    }
    m_tops.append(y);
}

int WRx3BrowseList::contentHeight() const {
    return m_tops.last();
}

void WRx3BrowseList::slotPlaceChanged() {
    if (m_pBrowser->pane() != Rx3Browser::Pane::List) {
        return;
    }
    stopScrolling();
    cancelPress();
    m_letter = -1;
    layoutRows();
    m_selected = m_pBrowser->returnEntry();
    if (m_selected >= m_pBrowser->entries().size()) {
        m_selected = -1;
    }
    setOffset(0);
    if (m_selected >= 0) {
        // Back where the finger was
        setOffset(m_tops.at(m_selected) - height() / 2);
    }
    update();
}

void WRx3BrowseList::slotEntriesChanged() {
    // The rows moved under the finger.
    cancelPress();
    layoutRows();
    if (m_selected >= m_pBrowser->entries().size()) {
        m_selected = -1;
    }
    setOffset(offset());
    update();
}

void WRx3BrowseList::showEvent(QShowEvent* pEvent) {
    WRx3ScrollPanel::showEvent(pEvent);
    setFocus();
}

bool WRx3BrowseList::hasLetters() const {
    return m_pBrowser->isAlphabetical() &&
            m_pBrowser->entries().size() >= kLettersFromEntries;
}

void WRx3BrowseList::paintPanel(QPainter* pPainter) {
    pPainter->fillRect(rect(), Qt::black);
    const QList<Rx3Browser::Entry>& entries = m_pBrowser->entries();
    if (entries.isEmpty()) {
        const SystemSettings* pSettings = SystemSettings::tryInstance();
        text(pPainter,
                QRect(18, 24, width() - 36, 30),
                Qt::AlignLeft,
                m_pBrowser->mountPoint().isEmpty() ? tr("Plug in a USB stick")
                        : m_pBrowser->isReading()  ? tr("Reading this USB stick...")
                        : pSettings && pSettings->hasUnreadableLibrary(m_pBrowser->mountPoint())
                        ? SystemSettings::unreadableLibraryText()
                        : tr("Nothing here on this USB stick"),
                listFont(19),
                kDim);
        return;
    }
    const int right = hasLetters() ? width() - kLettersWidth : width();
    // The first row that is in view
    const auto first = std::upper_bound(m_tops.cbegin(), m_tops.cend(), offset());
    for (int i = static_cast<int>(first - m_tops.cbegin()) - 1;
            i >= 0 && i < entries.size() && m_tops.at(i) - offset() < height();
            ++i) {
        const Rx3Browser::Entry& entry = entries.at(i);
        const QRect row(0, m_tops.at(i) - offset(), right, m_tops.at(i + 1) - m_tops.at(i));
        if (entry.kind == Rx3Browser::Entry::Kind::Heading) {
            pPainter->fillRect(row, kHead);
            text(pPainter,
                    row.adjusted(14, 0, -14, 0),
                    Qt::AlignLeft,
                    entry.text,
                    uiFont(14),
                    kText);
            continue;
        }
        const bool lit = i == m_selected || isPressed(i);
        pPainter->fillRect(row, lit ? kBlue : i % 2 ? kAlternate : QColor(Qt::black));
        const QColor color = canEnter(entry) ? kText : kOff;
        int left = 16;
        if (!entry.key.isEmpty()) {
            const QRect box(12, row.y() + 7, 92, row.height() - 14);
            if (entry.keyMatches) {
                pPainter->fillRect(box, HarmonicMatch::kMatchColor);
            } else {
                pPainter->setPen(kButtonEdge);
                pPainter->drawRect(box.adjusted(0, 0, -1, -1));
            }
            text(pPainter,
                    box,
                    Qt::AlignHCenter,
                    entry.key,
                    uiFont(18, QFont::DemiBold),
                    entry.keyMatches ? QColor(Qt::black) : color);
            left = 116;
        } else if (entry.color.isValid()) {
            pPainter->fillRect(QRect(16, row.y() + 14, 21, 21), entry.color);
            left = 52;
        }
        text(pPainter,
                QRect(right - 30, row.y(), 20, row.height()),
                Qt::AlignRight,
                canEnter(entry) ? QStringLiteral("\u203A") : QString(),
                uiFont(24),
                lit ? kText : kDim);
        int end = right - 44;
        if (entry.count >= 0) {
            const QString count = entry.count == 0 ? tr("no tracks")
                    : entry.count == 1             ? tr("1 track")
                                                   : tr("%1 tracks").arg(entry.count);
            text(pPainter,
                    QRect(end - 120, row.y(), 120, row.height()),
                    Qt::AlignRight,
                    count,
                    listFont(16),
                    lit ? kText : kDim);
            end -= 130;
        }
        text(pPainter,
                QRect(left, row.y(), end - left, row.height()),
                Qt::AlignLeft,
                entry.key.isEmpty() ? entry.text : entry.detail,
                listFont(19),
                color);
        if (canEnter(entry)) {
            addTarget(i, row.intersected(rect()));
        }
    }

    if (!hasLetters()) {
        const int hidden = contentHeight() - height();
        if (hidden > 0) {
            const int length = math_max(40, height() * height() / contentHeight());
            pPainter->fillRect(
                    QRect(width() - 5, (height() - length) * offset() / hidden, 5, length), kDim);
        }
        return;
    }
    pPainter->fillRect(QRect(right, 0, kLettersWidth, height()), kPanel);
    const int count = static_cast<int>(kLetters.size());
    for (int i = 0; i < count; ++i) {
        const int top = i * height() / count;
        text(pPainter,
                QRect(right, top, kLettersWidth, (i + 1) * height() / count - top),
                Qt::AlignHCenter,
                kLetters.mid(i, 1),
                uiFont(13),
                i == m_letter ? kText : kDim);
    }
    if (m_letter >= 0) {
        const QRect bubble(right - 110, height() / 2 - 45, 90, 90);
        pPainter->fillRect(bubble, kBlue);
        text(pPainter,
                bubble,
                Qt::AlignHCenter,
                kLetters.mid(m_letter, 1),
                uiFont(54, QFont::DemiBold),
                kText);
    }
}

void WRx3BrowseList::jumpToLetter(int y) {
    const int count = static_cast<int>(kLetters.size());
    m_letter = math_clamp(y * count / math_max(1, height()), 0, count - 1);
    const QList<Rx3Browser::Entry>& entries = m_pBrowser->entries();
    int target = 0;
    if (m_letter > 0) {
        target = static_cast<int>(entries.size()) - 1;
        for (int i = 0; i < entries.size(); ++i) {
            // "All tracks" and names that are not known are not in the order.
            if (!entries.at(i).condition.values.value(0).toString().isEmpty() &&
                    letterOf(entries.at(i).text) >= m_letter) {
                target = i;
                break;
            }
        }
    }
    setOffset(m_tops.at(target));
    update();
}

void WRx3BrowseList::mousePressEvent(QMouseEvent* pEvent) {
    if (hasLetters() && pEvent->position().x() >= width() - kLettersWidth) {
        stopScrolling();
        cancelPress();
        jumpToLetter(pEvent->position().toPoint().y());
        pEvent->accept();
        return;
    }
    WRx3ScrollPanel::mousePressEvent(pEvent);
}

void WRx3BrowseList::mouseMoveEvent(QMouseEvent* pEvent) {
    if (m_letter >= 0) {
        jumpToLetter(pEvent->position().toPoint().y());
        pEvent->accept();
        return;
    }
    WRx3ScrollPanel::mouseMoveEvent(pEvent);
}

void WRx3BrowseList::mouseReleaseEvent(QMouseEvent* pEvent) {
    if (m_letter >= 0) {
        m_letter = -1;
        update();
        pEvent->accept();
        return;
    }
    WRx3ScrollPanel::mouseReleaseEvent(pEvent);
}

void WRx3BrowseList::tapped(int id) {
    m_pBrowser->enter(id);
}

void WRx3BrowseList::ensureVisible(int row) {
    if (m_tops.at(row) < offset()) {
        setOffset(m_tops.at(row));
    } else if (m_tops.at(row + 1) > offset() + height()) {
        setOffset(m_tops.at(row + 1) - height());
    }
}

void WRx3BrowseList::moveSelection(int steps) {
    const QList<Rx3Browser::Entry>& entries = m_pBrowser->entries();
    const int direction = steps < 0 ? -1 : 1;
    stopScrolling();
    for (int left = std::abs(steps); left > 0; --left) {
        int row = m_selected < 0 && direction < 0 ? 0 : m_selected;
        do {
            row += direction;
        } while (row >= 0 && row < entries.size() && !canEnter(entries.at(row)));
        if (row < 0 || row >= entries.size()) {
            break;
        }
        m_selected = row;
    }
    if (m_selected >= 0) {
        ensureVisible(m_selected);
        // Headings above the first row
        if (std::none_of(entries.cbegin(), entries.cbegin() + m_selected, canEnter)) {
            setOffset(0);
        }
    }
    update();
}

void WRx3BrowseList::enterSelection() {
    if (m_selected >= 0) {
        m_pBrowser->enter(m_selected);
        if (m_selected < 0) {
            // The next press opens the first row of the new list.
            moveSelection(1);
        }
    }
}

void WRx3BrowseList::back() {
    m_pBrowser->back();
}

void WRx3BrowseList::keyPressEvent(QKeyEvent* pEvent) {
    switch (pEvent->key()) {
    case Qt::Key_Up:
        moveSelection(-1);
        break;
    case Qt::Key_Down:
        moveSelection(1);
        break;
    case Qt::Key_PageUp:
        moveSelection(-8);
        break;
    case Qt::Key_PageDown:
        moveSelection(8);
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        enterSelection();
        break;
    case Qt::Key_Backspace:
        back();
        break;
    default:
        WRx3ScrollPanel::keyPressEvent(pEvent);
        break;
    }
}
