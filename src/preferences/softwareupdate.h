#pragma once

#include <QAtomicPointer>
#include <QObject>
#include <QString>
#include <QTimer>
#include <functional>
#include <memory>

class ControlObject;
class ControlProxy;
class QProcess;

/// Checks for updates of the installed package and starts them, for the
/// UPDATES page in the footer of MENU > SYSTEM.
///
/// The work is done by the helper program rx3-update (see packaging/update).
/// Everything that changes the system runs there as root in a systemd service,
/// which decides by itself where updates come from. Installing replaces this
/// program, so it only leaves a note for the start script and quits. The start
/// script installs, and opens the program again.
///
/// Without the package (RX3_VERSION is not set) nothing can be updated, and
/// [System],update_supported is 0.
class SoftwareUpdate : public QObject {
    Q_OBJECT
  public:
    /// Values of [System],update_stage, which selects the buttons to show
    enum class Stage {
        Idle = 0,
        Available = 1,
        Busy = 2,
        ConfirmBack = 3,
    };

    explicit SoftwareUpdate(
            const QString& settingsPath,
            const QString& helperPath = QString());
    ~SoftwareUpdate() override;

    static SoftwareUpdate* tryInstance() {
        return s_pInstance.loadAcquire();
    }

    QString status() const {
        return m_status;
    }

    /// The sentence for a reason that the helper program or systemd gave
    static QString errorText(const QString& reason);

    /// Tells how the update went that ended with this start of the program
    void reportResult();

  signals:
    void statusChanged(const QString& status);

  private:
    void onPageChanged(double page);
    void check();
    void install();
    void goBack();
    void leaveTo(const QString& step);
    void runHelper(const QStringList& arguments,
            int timeoutMillis,
            std::function<void(bool ok, const QString& output)> done);
    void updateProgress();
    void readPreviousVersion();
    void setStage(Stage stage, const QString& status);
    bool isInUse() const;

    static QAtomicPointer<SoftwareUpdate> s_pInstance;

    const QString m_settingsPath;
    const QString m_helperPath;
    QString m_status;
    QString m_availableVersion;
    QString m_previousVersion;
    QProcess* m_pProcess = nullptr;
    QTimer m_progressTimer;

    std::unique_ptr<ControlObject> m_pCoSupported;
    std::unique_ptr<ControlObject> m_pCoStage;
    std::unique_ptr<ControlObject> m_pCoCheck;
    std::unique_ptr<ControlObject> m_pCoInstall;
    std::unique_ptr<ControlObject> m_pCoBack;
    std::unique_ptr<ControlObject> m_pCoBackAvailable;
    std::unique_ptr<ControlProxy> m_pPage;
    std::unique_ptr<ControlProxy> m_pNotInUse;
};
