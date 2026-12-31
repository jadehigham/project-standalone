#pragma once

#include <QFutureWatcher>
#include <QImage>
#include <QList>
#include <QObject>
#include <QString>
#include <memory>

#include "preferences/usersettings.h"
#include "util/usblogo.h"

class ControlObject;
class ControlPushButton;

/// The logo on the loading screen, picked in MENU > SYSTEM.
///
/// A logo picked from a USB drive is copied into the settings folder, so that it
/// is there from the start and without the drive, until it is deleted or another
/// one takes its place. It is kept while one of the other choices is in use.
class LoadingLogo : public QObject {
    Q_OBJECT
  public:
    enum class Choice {
        /// The logo of the first drive that has one, else our own
        Automatic,
        /// Always our own
        Standalone,
        /// The copy in the settings folder
        Saved,
    };

    explicit LoadingLogo(UserSettingsPointer pConfig);
    ~LoadingLogo() override;

    static LoadingLogo* tryInstance() {
        return s_pInstance;
    }

    /// Also work without an instance, which the loading screen comes before.
    static Choice choice(const UserSettingsPointer& pConfig);
    static mixxx::UsbLogo saved(const UserSettingsPointer& pConfig);

    Choice choice() const {
        return choice(m_pConfig);
    }
    /// Its image is null when there is none.
    const mixxx::UsbLogo& saved() const {
        return m_saved;
    }
    /// Logos on the drives that are plugged in, without the saved one
    QList<mixxx::UsbLogo> onDrives() const;

    void choose(Choice choice);
    /// Copies this logo and uses it from now on.
    void save(const mixxx::UsbLogo& logo);
    void deleteSaved();

  public slots:
    /// Looks at the drives again, in the background.
    void scan();

  signals:
    void changed();

  private:
    void setChoice(Choice choice);
    void publish();

    static LoadingLogo* s_pInstance;

    const UserSettingsPointer m_pConfig;
    mixxx::UsbLogo m_saved;
    QList<mixxx::UsbLogo> m_onDrives;
    QFutureWatcher<QList<mixxx::UsbLogo>> m_scan;
    bool m_scanAgain = false;
    /// [BiteDJ],loading_logo_saved: there is one to delete
    std::unique_ptr<ControlObject> m_pCoSaved;
    /// [BiteDJ],loading_logo_delete
    std::unique_ptr<ControlPushButton> m_pCoDelete;
};
