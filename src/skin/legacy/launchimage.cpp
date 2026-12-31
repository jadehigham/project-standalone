#include "skin/legacy/launchimage.h"

#include <QDate>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QProgressBar>
#include <QStyleOption>
#include <QVBoxLayout>

#include "moc_launchimage.cpp"
#include "preferences/loadinglogo.h"
#include "util/usblogo.h"
#include "util/versionstore.h"

LaunchImage::LaunchImage(QWidget* pParent, const QString& styleSheet)
        : QWidget(pParent) {
    if (styleSheet.isEmpty()) {
        setStyleSheet(
                "LaunchImage { background-color: #202020; }"
                "QLabel { "
                "image: url(:/images/mixxx-icon-logo-symbolic.svg);"
                "padding:0;"
                "margin:0;"
                "border:none;"
                "min-width: 236px;"
                "min-height: 48px;"
                "max-width: 236px;"
                "max-height: 48px;"
                "}"
                "QProgressBar {"
                "background-color: #202020; "
                "border:none;"
                "min-width: 236px;"
                "min-height: 3px;"
                "max-width: 236px;"
                "max-height: 3px;"
                "}"
                "QProgressBar::chunk { background-color: #f3efed; }");
    } else {
        setStyleSheet(styleSheet);
    }

    m_pLabel = new QLabel(this);
    m_pLabel->setAlignment(Qt::AlignCenter);

    m_pProgressBar = new QProgressBar(this);
    m_pProgressBar->setTextVisible(false);

    QHBoxLayout* hbox = new QHBoxLayout(this);
    QVBoxLayout* vbox = new QVBoxLayout();
    vbox->addStretch();
    vbox->addWidget(m_pLabel);
    vbox->addWidget(m_pProgressBar);
    vbox->addStretch();
    hbox->addStretch();
    hbox->addLayout(vbox);
    hbox->addStretch();
}

LaunchImage::~LaunchImage() = default;

void LaunchImage::progress(int value, const QString& serviceName) {
    m_pProgressBar->setValue(value);
    // TODO: show serviceName
    Q_UNUSED(serviceName);

    // At the end the player screen is up right away, a new logo would only flash.
    if (m_pUsbLogoSearch && value < 100) {
        showLogo(m_pUsbLogoSearch->take());
    }
}

void LaunchImage::showChosenLogo(const UserSettingsPointer& pConfig) {
    switch (LoadingLogo::choice(pConfig)) {
    case LoadingLogo::Choice::Automatic:
        m_pUsbLogoSearch = std::make_unique<mixxx::UsbLogoSearch>();
        break;
    case LoadingLogo::Choice::Saved:
        showLogo(LoadingLogo::saved(pConfig).image);
        break;
    case LoadingLogo::Choice::Standalone:
        break;
    }
}

void LaunchImage::showLogo(const QImage& logo) {
    if (logo.isNull()) {
        return;
    }
    QPixmap pixmap = QPixmap::fromImage(logo);
    // The style sheet of the skin sets how large the image may be.
    m_pLabel->ensurePolished();
    const QSize maxSize = m_pLabel->maximumSize();
    if (pixmap.width() > maxSize.width() || pixmap.height() > maxSize.height()) {
        pixmap = pixmap.scaled(maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    m_pLabel->setStyleSheet(QStringLiteral("image: none;"));
    m_pLabel->setPixmap(pixmap);
}

void LaunchImage::paintEvent(QPaintEvent *)
{
    QStyleOption opt;
    opt.initFrom(this);
    QPainter p(this);
    style()->drawPrimitive(QStyle::PE_Widget, &opt, &p, this);

    const QString package = VersionStore::packageName();
    if (!package.isEmpty()) {
        QFont versionFont = font();
        versionFont.setPixelSize(16);
        p.setFont(versionFont);
        p.setPen(QColor(0xa6, 0xa6, 0xa6));
        p.drawText(rect().adjusted(0, 0, 0, -16),
                Qt::AlignHCenter | Qt::AlignBottom,
                package);
    }
}
