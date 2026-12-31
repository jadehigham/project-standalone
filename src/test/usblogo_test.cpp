#include "util/usblogo.h"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>

#include "control/controlobject.h"
#include "preferences/loadinglogo.h"
#include "test/mixxxtest.h"

namespace {

class UsbLogoTest : public testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(m_drive.isValid());
    }

    void save(const QString& name, const QSize& size, QColor color, const char* format) {
        QImage image(size, QImage::Format_RGB32);
        image.fill(color);
        ASSERT_TRUE(image.save(m_drive.filePath(name), format));
    }

    QImage read() const {
        return mixxx::UsbLogo::read(m_drive.path());
    }

    QTemporaryDir m_drive;
};

TEST_F(UsbLogoTest, NoPicture) {
    EXPECT_TRUE(read().isNull());
    // Other pictures on the drive are not a logo.
    save(QStringLiteral("cover.jpg"), QSize(100, 100), Qt::red, "JPG");
    EXPECT_TRUE(read().isNull());
}

TEST_F(UsbLogoTest, RekordboxPictureFitsAndComesFirst) {
    save(QStringLiteral("logo.png"), QSize(100, 100), Qt::blue, "PNG");
    EXPECT_EQ(QSize(100, 100), read().size());
    save(QStringLiteral("rekordbox_customimage.jpeg"), QSize(800, 800), Qt::red, "JPG");
    const QImage logo = read();
    EXPECT_EQ(QSize(393, 393), logo.size());
    EXPECT_GT(qRed(logo.pixel(200, 200)), 200);
}

TEST_F(UsbLogoTest, WidePictureFits) {
    save(QStringLiteral("logo.jpg"), QSize(2000, 500), Qt::red, "JPG");
    EXPECT_EQ(QSize(560, 140), read().size());
}

TEST_F(UsbLogoTest, DamagedPictureIsSkipped) {
    QFile file(m_drive.filePath(QStringLiteral("rekordbox_customimage.jpeg")));
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write("not a picture");
    file.close();
    EXPECT_TRUE(read().isNull());
    save(QStringLiteral("logo.png"), QSize(100, 100), Qt::blue, "PNG");
    EXPECT_EQ(QSize(100, 100), read().size());
}

class LoadingLogoTest : public MixxxTest {
  protected:
    bool hasSplash() const {
        return QFile::exists(QDir(config()->getSettingsPath())
                        .filePath(QStringLiteral("loading-logo.ppm")));
    }
};

TEST_F(LoadingLogoTest, SavedUntilDeleted) {
    QImage image(QSize(200, 100), QImage::Format_ARGB32);
    image.fill(Qt::red);
    {
        LoadingLogo logo(config());
        EXPECT_EQ(LoadingLogo::Choice::Automatic, logo.choice());
        logo.save({QStringLiteral("MUSIC"), image});
        EXPECT_EQ(LoadingLogo::Choice::Saved, logo.choice());
        EXPECT_TRUE(hasSplash());
    }
    // The next start, without the drive
    LoadingLogo logo(config());
    EXPECT_EQ(LoadingLogo::Choice::Saved, logo.choice());
    EXPECT_EQ(QStringLiteral("MUSIC"), logo.saved().name);
    EXPECT_EQ(image, logo.saved().image);
    EXPECT_EQ(1.0, ControlObject::get(ConfigKey("[BiteDJ]", "loading_logo_saved")));

    // Another choice keeps it to go back to.
    logo.choose(LoadingLogo::Choice::Standalone);
    EXPECT_FALSE(hasSplash());
    logo.choose(LoadingLogo::Choice::Saved);
    EXPECT_TRUE(hasSplash());

    ControlObject::set(ConfigKey("[BiteDJ]", "loading_logo_delete"), 1.0);
    EXPECT_EQ(LoadingLogo::Choice::Standalone, logo.choice());
    EXPECT_TRUE(logo.saved().image.isNull());
    EXPECT_FALSE(hasSplash());
    EXPECT_EQ(0.0, ControlObject::get(ConfigKey("[BiteDJ]", "loading_logo_saved")));
}

} // namespace
