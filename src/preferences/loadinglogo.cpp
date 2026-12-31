#include "preferences/loadinglogo.h"

#include <QDir>
#include <QFile>
#include <QtConcurrentRun>
#include <QtDebug>
#include <cstdio>

#include "control/controlobject.h"
#include "control/controlpushbutton.h"
#include "moc_loadinglogo.cpp"
#include "preferences/systemsettings.h"

namespace {

const QString kGroup = QStringLiteral("[BiteDJ]");
const ConfigKey kChoiceKey(kGroup, QStringLiteral("loading_logo"));
const ConfigKey kNameKey(kGroup, QStringLiteral("loading_logo_name"));

QString imagePath(const UserSettingsPointer& pConfig) {
    return QDir(pConfig->getSettingsPath()).filePath(QStringLiteral("loading-logo.png"));
}

/// The start script shows this one if it is there, so only while it is in use.
QString splashPath(const UserSettingsPointer& pConfig) {
    return QDir(pConfig->getSettingsPath()).filePath(QStringLiteral("loading-logo.ppm"));
}

} // namespace

// static
LoadingLogo* LoadingLogo::s_pInstance = nullptr;

LoadingLogo::LoadingLogo(UserSettingsPointer pConfig)
        : m_pConfig(pConfig),
          m_saved(saved(pConfig)),
          m_pCoSaved(std::make_unique<ControlObject>(
                  ConfigKey(kGroup, QStringLiteral("loading_logo_saved")))),
          m_pCoDelete(std::make_unique<ControlPushButton>(
                  ConfigKey(kGroup, QStringLiteral("loading_logo_delete")))) {
    s_pInstance = this;
    m_pCoSaved->setReadOnly();
    connect(m_pCoDelete.get(), &ControlObject::valueChanged, this, [this](double value) {
        if (value > 0) {
            deleteSaved();
        }
    });
    connect(&m_scan, &QFutureWatcherBase::finished, this, [this] {
        m_onDrives = m_scan.result();
        emit changed();
        if (m_scanAgain) {
            scan();
        }
    });
    if (SystemSettings* pSystem = SystemSettings::tryInstance()) {
        connect(pSystem, &SystemSettings::usbRowsChanged, this, &LoadingLogo::scan);
    }
    publish();
}

LoadingLogo::~LoadingLogo() {
    s_pInstance = nullptr;
}

// static
LoadingLogo::Choice LoadingLogo::choice(const UserSettingsPointer& pConfig) {
    const QString choice = pConfig->getValueString(kChoiceKey);
    if (choice == QStringLiteral("standalone")) {
        return Choice::Standalone;
    }
    if (choice == QStringLiteral("saved") && QFile::exists(imagePath(pConfig))) {
        return Choice::Saved;
    }
    return Choice::Automatic;
}

// static
mixxx::UsbLogo LoadingLogo::saved(const UserSettingsPointer& pConfig) {
    const QString path = imagePath(pConfig);
    if (!QFile::exists(path)) {
        return {};
    }
    const QImage image(path);
    if (image.isNull()) {
        return {};
    }
    return {pConfig->getValueString(kNameKey), image.convertToFormat(QImage::Format_ARGB32)};
}

QList<mixxx::UsbLogo> LoadingLogo::onDrives() const {
    QList<mixxx::UsbLogo> logos;
    for (const mixxx::UsbLogo& logo : m_onDrives) {
        if (logo.name != m_saved.name || logo.image != m_saved.image) {
            logos.append(logo);
        }
    }
    return logos;
}

void LoadingLogo::choose(Choice choice) {
    if (choice == Choice::Saved && m_saved.image.isNull()) {
        return;
    }
    setChoice(choice);
    publish();
}

void LoadingLogo::save(const mixxx::UsbLogo& logo) {
    const QString path = imagePath(m_pConfig);
    const QString partial = path + QStringLiteral(".part");
    if (!logo.image.save(partial, "PNG") ||
            std::rename(QFile::encodeName(partial).constData(),
                    QFile::encodeName(path).constData()) != 0) {
        qWarning() << "Can't save the logo" << path;
        QFile::remove(partial);
        publish();
        return;
    }
    m_saved = logo;
    m_pConfig->setValue(kNameKey, logo.name);
    setChoice(Choice::Saved);
    publish();
}

void LoadingLogo::deleteSaved() {
    QFile::remove(imagePath(m_pConfig));
    m_saved = {};
    m_pConfig->setValue(kNameKey, QString());
    // Not to Automatic: with the drive still plugged in, that would go on
    // showing the logo that was just deleted.
    setChoice(m_pConfig->getValueString(kChoiceKey) == QStringLiteral("saved")
                    ? Choice::Standalone
                    : choice());
    publish();
}

void LoadingLogo::setChoice(Choice choice) {
    QString value;
    switch (choice) {
    case Choice::Automatic:
        value = QStringLiteral("auto");
        break;
    case Choice::Standalone:
        value = QStringLiteral("standalone");
        break;
    case Choice::Saved:
        value = QStringLiteral("saved");
        break;
    }
    m_pConfig->setValue(kChoiceKey, value);
    // The unit is switched off by pulling the plug.
    m_pConfig->save();
    if (choice == Choice::Saved) {
        mixxx::UsbLogo::writeSplash(
                m_saved.image, splashPath(m_pConfig), mixxx::UsbLogo::screenSize());
    } else {
        QFile::remove(splashPath(m_pConfig));
    }
}

void LoadingLogo::publish() {
    m_pCoSaved->forceSet(m_saved.image.isNull() ? 0.0 : 1.0);
    emit changed();
}

void LoadingLogo::scan() {
    if (m_scan.isRunning()) {
        m_scanAgain = true;
        return;
    }
    m_scanAgain = false;
    m_scan.setFuture(QtConcurrent::run(&mixxx::UsbLogo::readAll));
}
