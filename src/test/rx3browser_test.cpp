// The BROWSE page of the RX3 skin on a drive without a rekordbox library, where
// it lists the folders of the drive itself.
#include "library/rx3browser.h"

#include <gtest/gtest.h>

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>

#include "test/mixxxtest.h"

namespace {

class Rx3BrowserTest : public MixxxTest {
  protected:
    Rx3BrowserTest()
            : m_browser(nullptr, nullptr, nullptr, nullptr) {
    }

    void SetUp() override {
        ASSERT_TRUE(m_drive.isValid());
        const QDir drive(m_drive.path());
        for (const char* folder : {"Set 10", "Set 2/Old", "lost+found", "System Volume Information"}) {
            ASSERT_TRUE(drive.mkpath(QString::fromLatin1(folder)));
        }
        for (const char* name : {"a.mp3", "b.mp3", "cover.jpg"}) {
            QFile file(drive.filePath(QString::fromLatin1(name)));
            ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        }
    }

    void waitUntilRead() {
        QElapsedTimer timer;
        timer.start();
        while (m_browser.isReading() && timer.elapsed() < 10000) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        }
        ASSERT_FALSE(m_browser.isReading());
    }

    QStringList names() const {
        QStringList names;
        for (const auto& entry : m_browser.entries()) {
            names.append(entry.text);
        }
        return names;
    }

    QTemporaryDir m_drive;
    Rx3Browser m_browser;
};

TEST_F(Rx3BrowserTest, ListsTheFoldersOfADriveWithoutLibrary) {
    m_browser.openFiles(m_drive.path());
    EXPECT_TRUE(m_browser.isReading());
    waitUntilRead();
    EXPECT_EQ(m_browser.pane(), Rx3Browser::Pane::List);
    EXPECT_EQ(m_browser.category(), Rx3Browser::Category::Folder);
    ASSERT_EQ(m_browser.entries().size(), 3);
    EXPECT_EQ(m_browser.entries().at(0).kind, Rx3Browser::Entry::Kind::Tracks);
    EXPECT_EQ(m_browser.entries().at(0).count, 2);
    EXPECT_EQ(names().mid(1), QStringList({"Set 2", "Set 10"}));
    EXPECT_FALSE(m_browser.canGoBack());

    m_browser.enter(1);
    waitUntilRead();
    EXPECT_EQ(names(), QStringList{"Old"});
    EXPECT_TRUE(m_browser.canGoBack());

    EXPECT_TRUE(m_browser.back());
    waitUntilRead();
    EXPECT_EQ(m_browser.returnEntry(), 1);
    EXPECT_EQ(m_browser.entries().size(), 3);
    EXPECT_FALSE(m_browser.back());
}

TEST_F(Rx3BrowserTest, LeavesAnEjectedDrive) {
    m_browser.openFiles(m_drive.path());
    // While it is still being read
    m_browser.slotMountEjected(m_drive.path());
    EXPECT_FALSE(m_browser.isReading());
    QCoreApplication::processEvents();
    EXPECT_TRUE(m_browser.mountPoint().isEmpty());
    EXPECT_TRUE(m_browser.entries().isEmpty());
}

} // namespace
