#include "preferences/softwareupdate.h"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <memory>

#include "control/controlobject.h"
#include "test/mixxxtest.h"

namespace {

ConfigKey key(const char* item) {
    return ConfigKey(QStringLiteral("[System]"), QString::fromLatin1(item));
}

class SoftwareUpdateTest : public MixxxTest {
  protected:
    void SetUp() override {
        qputenv("RX3_VERSION", "0.11");
        m_pPage = std::make_unique<ControlObject>(key("factory_reset_arm"));
        m_pNotInUse = std::make_unique<ControlObject>(key("factory_reset_enabled"));
        m_pNotInUse->set(1.0);
        m_pQuit = std::make_unique<ControlObject>(key("quit"));
    }

    void TearDown() override {
        qunsetenv("RX3_VERSION");
    }

    /// A stand-in for the helper program
    void start(const QByteArray& script) {
        const QString path = getTestDataDir().filePath(QStringLiteral("helper"));
        QFile file(path);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.write("#!/bin/sh\n" + script);
        file.close();
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        m_pUpdate = std::make_unique<SoftwareUpdate>(getTestDataDir().path(), path);
    }

    void openPage() {
        m_pPage->set(2.0);
        QElapsedTimer timer;
        timer.start();
        while (ControlObject::get(key("update_stage")) == 2.0 && timer.elapsed() < 5000) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        }
    }

    QString action() const {
        QFile file(getTestDataDir().filePath(QStringLiteral(".update-action")));
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
    }

    std::unique_ptr<ControlObject> m_pPage;
    std::unique_ptr<ControlObject> m_pNotInUse;
    std::unique_ptr<ControlObject> m_pQuit;
    std::unique_ptr<SoftwareUpdate> m_pUpdate;
};

TEST_F(SoftwareUpdateTest, OffersANewerVersion) {
    start("[ $1 = check ] && printf 'version=0.12\\nnotes=Faster\\nnewer=1\\n'\n");
    openPage();
    EXPECT_EQ(1.0, ControlObject::get(key("update_stage")));
    EXPECT_EQ(QStringLiteral("Version 0.12 is ready to install.\nFaster"), m_pUpdate->status());
    EXPECT_EQ(0.0, ControlObject::get(key("update_back_available")));
}

TEST_F(SoftwareUpdateTest, SaysWhenThereIsNothingNew) {
    start("[ $1 = check ] && printf 'version=0.11\\nnotes=\\nnewer=0\\n'\n");
    openPage();
    EXPECT_EQ(0.0, ControlObject::get(key("update_stage")));
    EXPECT_EQ(QStringLiteral("You have the newest version."), m_pUpdate->status());
}

TEST_F(SoftwareUpdateTest, SaysWhyACheckFailed) {
    start("echo 'curl: (6) Could not resolve host'; echo error=offline; exit 1\n");
    openPage();
    EXPECT_EQ(0.0, ControlObject::get(key("update_stage")));
    EXPECT_EQ(SoftwareUpdate::errorText(QStringLiteral("offline")), m_pUpdate->status());
}

TEST_F(SoftwareUpdateTest, DoesNotInstallWhileInUse) {
    start("printf 'version=0.12\\nnewer=1\\n'\n");
    openPage();
    m_pNotInUse->set(0.0);
    ControlObject::set(key("update_install"), 1.0);
    EXPECT_EQ(1.0, ControlObject::get(key("update_stage")));
    EXPECT_TRUE(m_pUpdate->status().startsWith(QStringLiteral("Stop the music")));
}

TEST_F(SoftwareUpdateTest, GoesBackAfterAsking) {
    start("[ $1 = previous ] && echo 0.10 && exit\nprintf 'version=0.11\\nnewer=0\\n'\n");
    openPage();
    EXPECT_EQ(1.0, ControlObject::get(key("update_back_available")));
    ControlObject::set(key("update_back"), 1.0);
    EXPECT_EQ(3.0, ControlObject::get(key("update_stage")));
    EXPECT_EQ(0.0, m_pQuit->get());

    m_pNotInUse->set(0.0);
    ControlObject::set(key("update_back"), 1.0);
    EXPECT_EQ(QString(), action());

    m_pNotInUse->set(1.0);
    ControlObject::set(key("update_back"), 1.0);
    EXPECT_EQ(QStringLiteral("back"), action());
    EXPECT_EQ(1.0, m_pQuit->get());
}

TEST_F(SoftwareUpdateTest, IsNotOfferedWithoutThePackage) {
    qunsetenv("RX3_VERSION");
    start("exit 1\n");
    EXPECT_EQ(0.0, ControlObject::get(key("update_supported")));
}

} // namespace
