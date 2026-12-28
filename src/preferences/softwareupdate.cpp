#include "preferences/softwareupdate.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QtDebug>

#include "control/controlobject.h"
#include "control/controlproxy.h"
#include "moc_softwareupdate.cpp"
#include "notifications/notifications.h"

namespace {

const QString kGroup = QStringLiteral("[System]");
const QString kHelperPath = QStringLiteral("/opt/rx3-v1/lib/rx3-update/rx3-update");
const QString kRunPath = QStringLiteral("/run/rx3-bitedj-update/");
// Read by the start script after this program has ended
const QString kActionFile = QStringLiteral(".update-action");

// Page of [System],factory_reset_arm that shows the updates
constexpr double kUpdatePage = 2.0;
constexpr int kCheckTimeoutMillis = 60 * 1000;
constexpr int kDownloadTimeoutMillis = 30 * 60 * 1000;

QString installedVersion() {
    return qEnvironmentVariable("RX3_VERSION");
}

QString field(const QString& output, const QString& name) {
    const QStringList lines = output.split(QLatin1Char('\n'));
    for (const QString& line : lines) {
        if (line.startsWith(name + QLatin1Char('='))) {
            return line.mid(name.size() + 1).trimmed();
        }
    }
    return QString();
}

std::unique_ptr<ControlObject> makeControl(const QString& item) {
    return std::make_unique<ControlObject>(ConfigKey(kGroup, item));
}

} // namespace

QAtomicPointer<SoftwareUpdate> SoftwareUpdate::s_pInstance;

SoftwareUpdate::SoftwareUpdate(const QString& settingsPath, const QString& helperPath)
        : m_settingsPath(settingsPath),
          m_helperPath(helperPath.isEmpty() ? kHelperPath : helperPath),
          m_pCoSupported(makeControl(QStringLiteral("update_supported"))),
          m_pCoStage(makeControl(QStringLiteral("update_stage"))),
          m_pCoCheck(makeControl(QStringLiteral("update_check"))),
          m_pCoInstall(makeControl(QStringLiteral("update_install"))),
          m_pCoBack(makeControl(QStringLiteral("update_back"))),
          m_pCoBackAvailable(makeControl(QStringLiteral("update_back_available"))) {
    m_pCoSupported->set(!installedVersion().isEmpty() &&
                            QFileInfo(m_helperPath).isExecutable()
                    ? 1.0
                    : 0.0);
    m_pCoSupported->setReadOnly();
    m_pCoBackAvailable->setReadOnly();

    const auto onPress = [this](const std::unique_ptr<ControlObject>& pControl,
                                 void (SoftwareUpdate::*pSlot)()) {
        ControlObject* pCo = pControl.get();
        connect(pCo, &ControlObject::valueChanged, this, [this, pCo, pSlot](double value) {
            if (value > 0.0) {
                pCo->set(0.0);
                (this->*pSlot)();
            }
        });
    };
    onPress(m_pCoCheck, &SoftwareUpdate::check);
    onPress(m_pCoInstall, &SoftwareUpdate::install);
    onPress(m_pCoBack, &SoftwareUpdate::goBack);

    // Both are created by SystemSettings
    m_pPage = std::make_unique<ControlProxy>(
            ConfigKey(kGroup, QStringLiteral("factory_reset_arm")));
    m_pPage->connectValueChanged(this, &SoftwareUpdate::onPageChanged);
    m_pNotInUse = std::make_unique<ControlProxy>(
            ConfigKey(kGroup, QStringLiteral("factory_reset_enabled")));

    m_progressTimer.setInterval(500);
    connect(&m_progressTimer, &QTimer::timeout, this, &SoftwareUpdate::updateProgress);

    s_pInstance.storeRelease(this);
}

SoftwareUpdate::~SoftwareUpdate() {
    s_pInstance.storeRelease(nullptr);
    if (m_pProcess) {
        // Do not wait for a download. The service goes on without this program.
        m_pProcess->disconnect(this);
        m_pProcess->kill();
        m_pProcess->waitForFinished(500);
    }
}

// static
QString SoftwareUpdate::errorText(const QString& reason) {
    if (reason == QStringLiteral("offline")) {
        return tr("No internet. Connect the Pi to Wi-Fi and try again.");
    }
    if (reason == QStringLiteral("secure")) {
        return tr("No safe connection. Check that the clock of the Pi is right.");
    }
    if (reason == QStringLiteral("interrupted")) {
        return tr("The download stopped. Check the Wi-Fi and try again.");
    }
    if (reason == QStringLiteral("damaged")) {
        return tr("The download was damaged, so it was not installed. Try again.");
    }
    if (reason == QStringLiteral("disk")) {
        return tr("The SD card is too full for the update.");
    }
    if (reason == QStringLiteral("busy")) {
        return tr("Another update is still running. Try again in a minute.");
    }
    if (reason == QStringLiteral("current")) {
        return tr("You have the newest version.");
    }
    if (reason == QStringLiteral("rights")) {
        return tr("The Pi did not allow the update.");
    }
    if (reason == QStringLiteral("missing")) {
        return tr("No update could be found.");
    }
    return tr("The update page did not answer as expected. Try again later.");
}

void SoftwareUpdate::reportResult() {
    const QString result = qEnvironmentVariable("RX3_UPDATE_RESULT");
    qunsetenv("RX3_UPDATE_RESULT");
    Notifications* pNotifications = Notifications::tryInstance();
    if (result.isEmpty() || !pNotifications) {
        return;
    }
    if (result == QStringLiteral("installed")) {
        pNotifications->publish(tr("Updated to version %1").arg(installedVersion()),
                Notifications::Severity::Info);
    } else if (result == QStringLiteral("back")) {
        pNotifications->publish(tr("This is version %1 again").arg(installedVersion()),
                Notifications::Severity::Info);
    } else if (result == QStringLiteral("broken")) {
        pNotifications->publishSticky(
                tr("The update did not start properly, so version %1 is back.")
                        .arg(installedVersion()),
                Notifications::Severity::Warning);
    } else {
        pNotifications->publishSticky(
                tr("The update could not be installed. This is still version %1.")
                        .arg(installedVersion()),
                Notifications::Severity::Warning);
    }
}

void SoftwareUpdate::onPageChanged(double page) {
    if (page != kUpdatePage) {
        if (m_pCoStage->get() == static_cast<double>(Stage::ConfirmBack)) {
            setStage(Stage::Idle, QString());
        }
        return;
    }
    if (m_pCoStage->get() == static_cast<double>(Stage::Busy)) {
        return;
    }
    readPreviousVersion();
    check();
}

void SoftwareUpdate::check() {
    if (m_pProcess || m_pCoSupported->get() == 0.0) {
        return;
    }
    m_availableVersion.clear();
    setStage(Stage::Busy, tr("Checking for updates..."));
    runHelper({m_helperPath, QStringLiteral("check")},
            kCheckTimeoutMillis,
            [this](bool ok, const QString& output) {
                if (!ok) {
                    setStage(Stage::Idle, errorText(field(output, QStringLiteral("error"))));
                    return;
                }
                if (field(output, QStringLiteral("newer")) != QStringLiteral("1")) {
                    setStage(Stage::Idle, errorText(QStringLiteral("current")));
                    return;
                }
                m_availableVersion = field(output, QStringLiteral("version"));
                QString status = tr("Version %1 is ready to install.").arg(m_availableVersion);
                const QString notes = field(output, QStringLiteral("notes"));
                if (!notes.isEmpty()) {
                    status += QLatin1Char('\n') + notes;
                }
                setStage(Stage::Available, status);
            });
}

bool SoftwareUpdate::isInUse() const {
    return m_pNotInUse->get() == 0.0;
}

void SoftwareUpdate::install() {
    if (m_pProcess || m_availableVersion.isEmpty()) {
        return;
    }
    if (isInUse()) {
        setStage(Stage::Available, tr("Stop the music and recording first, then tap Install."));
        return;
    }
    setStage(Stage::Busy, tr("Downloading version %1...").arg(m_availableVersion));
    m_progressTimer.start();
    runHelper({QStringLiteral("systemctl"),
                      QStringLiteral("--no-ask-password"),
                      QStringLiteral("start"),
                      QStringLiteral("rx3-bitedj-update@download.service")},
            kDownloadTimeoutMillis,
            [this](bool ok, const QString& output) {
                m_progressTimer.stop();
                if (!ok) {
                    QFile errorFile(kRunPath + QStringLiteral("error"));
                    QString reason = QStringLiteral("rights");
                    if (errorFile.open(QIODevice::ReadOnly)) {
                        reason = QString::fromUtf8(errorFile.readAll()).trimmed();
                    } else {
                        qWarning() << "SoftwareUpdate: cannot start the download:" << output;
                    }
                    setStage(Stage::Available, errorText(reason));
                    return;
                }
                leaveTo(QStringLiteral("install"));
            });
}

void SoftwareUpdate::goBack() {
    if (m_pProcess || m_previousVersion.isEmpty()) {
        return;
    }
    if (m_pCoStage->get() != static_cast<double>(Stage::ConfirmBack)) {
        setStage(Stage::ConfirmBack,
                tr("Go back to version %1? Your settings stay.").arg(m_previousVersion));
        return;
    }
    leaveTo(QStringLiteral("back"));
}

void SoftwareUpdate::leaveTo(const QString& step) {
    // The music may have been started during the download
    if (isInUse()) {
        setStage(step == QStringLiteral("back") ? Stage::ConfirmBack : Stage::Available,
                tr("Stop the music and recording first, then try again."));
        return;
    }
    QFile action(QDir(m_settingsPath).filePath(kActionFile));
    if (!action.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
            action.write(step.toUtf8()) < 0) {
        qWarning() << "SoftwareUpdate: cannot write" << action.fileName() << action.errorString();
        setStage(Stage::Idle, errorText(QStringLiteral("disk")));
        return;
    }
    action.close();
    setStage(Stage::Busy, tr("Closing to install it. It opens again by itself."));
    ControlObject::set(ConfigKey(kGroup, QStringLiteral("quit")), 1.0);
}

void SoftwareUpdate::runHelper(const QStringList& arguments,
        int timeoutMillis,
        std::function<void(bool, const QString&)> done) {
    auto* pProcess = new QProcess(this);
    m_pProcess = pProcess;
    pProcess->setProcessChannelMode(QProcess::MergedChannels);
    const auto finish = [this, pProcess, done](bool ok) {
        if (m_pProcess != pProcess) {
            return;
        }
        m_pProcess = nullptr;
        pProcess->deleteLater();
        done(ok, QString::fromUtf8(pProcess->readAll()));
    };
    connect(pProcess,
            &QProcess::finished,
            this,
            [finish](int exitCode, QProcess::ExitStatus status) {
                finish(status == QProcess::NormalExit && exitCode == 0);
            });
    connect(pProcess, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            finish(false);
        }
    });
    QTimer::singleShot(timeoutMillis, pProcess, &QProcess::kill);
    pProcess->start(arguments.first(), arguments.mid(1));
}

void SoftwareUpdate::updateProgress() {
    QFile progress(kRunPath + QStringLiteral("progress"));
    if (!progress.open(QIODevice::ReadOnly)) {
        return;
    }
    const QString line = QString::fromUtf8(progress.readAll()).trimmed();
    const qint64 total = line.section(QLatin1Char(' '), 0, 0).toLongLong();
    if (total <= 0) {
        return;
    }
    const qint64 done = QFileInfo(line.section(QLatin1Char(' '), 1)).size();
    setStage(Stage::Busy,
            tr("Downloading version %1: %2%")
                    .arg(m_availableVersion)
                    .arg(qBound(Q_INT64_C(0), done * 100 / total, Q_INT64_C(100))));
}

void SoftwareUpdate::readPreviousVersion() {
    m_previousVersion.clear();
    if (m_pCoSupported->get() > 0.0) {
        // Reads the header of one local file
        QProcess process;
        process.start(m_helperPath, {QStringLiteral("previous")});
        if (process.waitForFinished(2000) && process.exitCode() == 0) {
            m_previousVersion = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
        }
    }
    m_pCoBackAvailable->forceSet(m_previousVersion.isEmpty() ? 0.0 : 1.0);
}

void SoftwareUpdate::setStage(Stage stage, const QString& status) {
    m_pCoStage->set(static_cast<double>(stage));
    if (m_status != status) {
        m_status = status;
        emit statusChanged(status);
    }
}
