#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QString>
#include <memory>

class ControlObject;

/// The "Open at power-on" switch in MENU > SYSTEM.
///
/// The desktop starts "rx3-bitedj --autostart" at every login, and that start
/// script does nothing while the file "no-autostart" is in the settings folder.
/// "rx3-bitedj autostart on|off" removes and creates the same file. The file is
/// the only place where the choice is stored, so the two always agree:
/// [System],power_on_start follows the file, also when it changes while this
/// program is open.
///
/// Without the package (RX3_VERSION is not set) nothing opens this program at
/// power-on, and [System],power_on_start_supported is 0.
class PowerOnStart : public QObject {
    Q_OBJECT
  public:
    explicit PowerOnStart(const QString& settingsPath);
    ~PowerOnStart() override;

  private:
    void onSwitched(double value);
    void readFile();

    const QString m_filePath;
    QFileSystemWatcher m_watcher;
    std::unique_ptr<ControlObject> m_pCoSupported;
    std::unique_ptr<ControlObject> m_pCoEnabled;
};
