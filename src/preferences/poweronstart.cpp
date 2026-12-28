#include "preferences/poweronstart.h"

#include <QDir>
#include <QFile>
#include <QtDebug>

#include "control/controlobject.h"
#include "moc_poweronstart.cpp"
#include "notifications/notifications.h"

namespace {

const QString kGroup = QStringLiteral("[System]");
// Read by the start script, see pi/launcher.in
const QString kOffFile = QStringLiteral("no-autostart");

} // namespace

PowerOnStart::PowerOnStart(const QString& settingsPath)
        : m_filePath(QDir(settingsPath).filePath(kOffFile)),
          m_pCoSupported(std::make_unique<ControlObject>(
                  ConfigKey(kGroup, QStringLiteral("power_on_start_supported")))),
          m_pCoEnabled(std::make_unique<ControlObject>(
                  ConfigKey(kGroup, QStringLiteral("power_on_start")))) {
    const bool supported = !qEnvironmentVariableIsEmpty("RX3_VERSION");
    m_pCoSupported->set(supported ? 1.0 : 0.0);
    m_pCoSupported->setReadOnly();
    if (!supported) {
        return;
    }

    readFile();
    connect(m_pCoEnabled.get(),
            &ControlObject::valueChanged,
            this,
            &PowerOnStart::onSwitched);
    connect(&m_watcher,
            &QFileSystemWatcher::directoryChanged,
            this,
            &PowerOnStart::readFile);
    m_watcher.addPath(settingsPath);
}

PowerOnStart::~PowerOnStart() = default;

void PowerOnStart::onSwitched(double value) {
    QFile file(m_filePath);
    const bool ok = value > 0.0
            ? !file.exists() || file.remove()
            : file.open(QIODevice::WriteOnly);
    if (!ok) {
        qWarning() << "PowerOnStart: cannot change" << m_filePath << file.errorString();
        if (Notifications* pNotifications = Notifications::tryInstance()) {
            pNotifications->publish(
                    tr("Could not save this. The SD card may be full."),
                    Notifications::Severity::Warning);
        }
    }
    // Show what the next power-on will do, also when that did not work
    readFile();
}

void PowerOnStart::readFile() {
    m_pCoEnabled->set(QFile::exists(m_filePath) ? 0.0 : 1.0);
}
