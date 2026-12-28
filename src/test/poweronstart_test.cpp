#include "preferences/poweronstart.h"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <memory>

#include "control/controlobject.h"
#include "test/mixxxtest.h"

namespace {

const ConfigKey kEnabled(QStringLiteral("[System]"), QStringLiteral("power_on_start"));
const ConfigKey kSupported(
        QStringLiteral("[System]"), QStringLiteral("power_on_start_supported"));

class PowerOnStartTest : public MixxxTest {
  protected:
    void SetUp() override {
        qputenv("RX3_VERSION", "0.12");
        ASSERT_TRUE(m_settings.isValid());
    }

    void TearDown() override {
        qunsetenv("RX3_VERSION");
    }

    void start() {
        m_pStart = std::make_unique<PowerOnStart>(m_settings.path());
    }

    QString offFile() const {
        return m_settings.filePath(QStringLiteral("no-autostart"));
    }

    /// What "rx3-bitedj autostart off" does
    void createOffFile() {
        QFile file(offFile());
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    }

    bool becomes(double expected) {
        QElapsedTimer timer;
        timer.start();
        while (ControlObject::get(kEnabled) != expected && timer.elapsed() < 5000) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        }
        return ControlObject::get(kEnabled) == expected;
    }

    QTemporaryDir m_settings;
    std::unique_ptr<PowerOnStart> m_pStart;
};

TEST_F(PowerOnStartTest, IsOnWithoutTheFile) {
    start();
    EXPECT_EQ(1.0, ControlObject::get(kSupported));
    EXPECT_EQ(1.0, ControlObject::get(kEnabled));
}

TEST_F(PowerOnStartTest, IsOffWithTheFile) {
    createOffFile();
    start();
    EXPECT_EQ(0.0, ControlObject::get(kEnabled));
}

TEST_F(PowerOnStartTest, SwitchCreatesAndRemovesTheFile) {
    start();
    ControlObject::set(kEnabled, 0.0);
    EXPECT_TRUE(QFile::exists(offFile()));
    EXPECT_EQ(0.0, ControlObject::get(kEnabled));
    ControlObject::set(kEnabled, 1.0);
    EXPECT_FALSE(QFile::exists(offFile()));
    EXPECT_EQ(1.0, ControlObject::get(kEnabled));
}

TEST_F(PowerOnStartTest, FollowsTheTerminalCommand) {
    start();
    createOffFile();
    EXPECT_TRUE(becomes(0.0));
    ASSERT_TRUE(QFile::remove(offFile()));
    EXPECT_TRUE(becomes(1.0));
}

TEST_F(PowerOnStartTest, GoesBackWhenItCannotBeSaved) {
    start();
    ASSERT_TRUE(m_settings.remove());
    ControlObject::set(kEnabled, 0.0);
    EXPECT_EQ(1.0, ControlObject::get(kEnabled));
}

TEST_F(PowerOnStartTest, IsNotOfferedWithoutThePackage) {
    qunsetenv("RX3_VERSION");
    start();
    EXPECT_EQ(0.0, ControlObject::get(kSupported));
}

} // namespace
