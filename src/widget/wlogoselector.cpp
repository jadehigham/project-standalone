#include "widget/wlogoselector.h"

#include <QAbstractItemView>
#include <QIcon>
#include <QPixmap>
#include <QStyle>
#include <QStyledItemDelegate>

#include "moc_wlogoselector.cpp"
#include "preferences/loadinglogo.h"
#include "widget/touchscrollfilter.h"

namespace {

constexpr QSize kIconSize(48, 34);
constexpr int kChoiceRole = Qt::UserRole;
constexpr int kImageRole = Qt::UserRole + 1;
constexpr int kNameRole = Qt::UserRole + 2;
// Not one of LoadingLogo::Choice: a logo that is only on a drive so far
constexpr int kOnDrive = -1;

QIcon iconOf(const QImage& image) {
    return QIcon(QPixmap::fromImage(
            image.scaled(kIconSize, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
}

} // namespace

WLogoSelector::WLogoSelector(QWidget* pParent)
        : QComboBox(pParent),
          WBaseWidget(this) {
    setFocusPolicy(Qt::ClickFocus);
    setIconSize(kIconSize);
    setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    connect(this, QOverload<int>::of(&QComboBox::activated), this, &WLogoSelector::pick);
    if (LoadingLogo* pLogo = LoadingLogo::tryInstance()) {
        connect(pLogo, &LoadingLogo::changed, this, &WLogoSelector::rebuild);
    }
}

void WLogoSelector::setup(const QDomNode& /*node*/, const SkinContext& /*context*/) {
    // The default delegate ignores the height of the rows in the style sheet.
    setItemDelegate(new QStyledItemDelegate(this));
    TouchScrollFilter::install(view());
    rebuild();
}

void WLogoSelector::showEvent(QShowEvent* pEvent) {
    QComboBox::showEvent(pEvent);
    // A picture may have been put on a drive since the last time.
    if (LoadingLogo* pLogo = LoadingLogo::tryInstance()) {
        pLogo->scan();
    }
}

void WLogoSelector::showPopup() {
    m_isOpen = true;
    // The list was made before the skin had its style sheet, and keeps the
    // colours from then otherwise.
    view()->style()->unpolish(view());
    view()->style()->polish(view());
    QComboBox::showPopup();
}

void WLogoSelector::hidePopup() {
    QComboBox::hidePopup();
    m_isOpen = false;
    if (m_isOutdated) {
        // Not at once: the tap that closed the list still has to be handled.
        QMetaObject::invokeMethod(this, &WLogoSelector::rebuild, Qt::QueuedConnection);
    }
}

void WLogoSelector::rebuild() {
    // The rows must not move under the finger.
    if (m_isOpen) {
        m_isOutdated = true;
        return;
    }
    m_isOutdated = false;
    clear();
    const LoadingLogo* pLogo = LoadingLogo::tryInstance();
    if (!pLogo) {
        return;
    }
    const auto add = [this](const QString& text, int choice) {
        addItem(text);
        setItemData(count() - 1, choice, kChoiceRole);
    };
    add(tr("Automatic (USB)"), static_cast<int>(LoadingLogo::Choice::Automatic));
    add(QStringLiteral("Project Standalone"),
            static_cast<int>(LoadingLogo::Choice::Standalone));
    const mixxx::UsbLogo& saved = pLogo->saved();
    if (!saved.image.isNull()) {
        add(tr("%1 (saved)").arg(saved.name), static_cast<int>(LoadingLogo::Choice::Saved));
        setItemIcon(count() - 1, iconOf(saved.image));
    }
    const QList<mixxx::UsbLogo> logos = pLogo->onDrives();
    for (const mixxx::UsbLogo& logo : logos) {
        add(logo.name, kOnDrive);
        setItemIcon(count() - 1, iconOf(logo.image));
        setItemData(count() - 1, logo.image, kImageRole);
        setItemData(count() - 1, logo.name, kNameRole);
    }
    setCurrentIndex(findData(static_cast<int>(pLogo->choice()), kChoiceRole));
}

void WLogoSelector::pick(int index) {
    LoadingLogo* pLogo = LoadingLogo::tryInstance();
    if (!pLogo || index < 0) {
        return;
    }
    const int choice = itemData(index, kChoiceRole).toInt();
    if (choice == kOnDrive) {
        pLogo->save({itemData(index, kNameRole).toString(),
                itemData(index, kImageRole).value<QImage>()});
    } else {
        pLogo->choose(static_cast<LoadingLogo::Choice>(choice));
    }
}
