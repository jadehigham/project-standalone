#include "util/mappedfileguard.h"

#include <gtest/gtest.h>

#include <QFile>
#include <QTemporaryDir>
#include <csignal>
#include <vector>

#include "sources/soundsourceproxy.h"
#include "test/mixxxtest.h"
#include "test/soundsourceproviderregistration.h"
#include "track/track.h"

// A page past the end of a file that was cut short fails just like a page
// that can't be read from a drive.
#ifdef Q_OS_LINUX

namespace {

constexpr qint64 kPage = 65536;

class MappedFileGuardTest : public MixxxTest, SoundSourceProviderRegistration {
  protected:
    QString filePath(const QString& name) const {
        return m_dir.filePath(name);
    }

    QTemporaryDir m_dir;
};

TEST_F(MappedFileGuardTest, FailedPageReadsAsZeros) {
    QFile file(filePath(QStringLiteral("data")));
    ASSERT_TRUE(file.open(QIODevice::ReadWrite));
    ASSERT_EQ(4 * kPage, file.write(QByteArray(4 * kPage, 'x')));
    ASSERT_TRUE(file.flush());
    uchar* pData = file.map(0, 4 * kPage);
    ASSERT_NE(nullptr, pData);
    const volatile uchar* pRead = pData;
    {
        mixxx::MappedFileGuard guard(pData, 4 * kPage);
        EXPECT_EQ('x', pRead[3 * kPage]);
        EXPECT_FALSE(guard.failed());

        ASSERT_TRUE(QFile::resize(file.fileName(), kPage));
        EXPECT_EQ(0, pRead[2 * kPage + 5]);
        EXPECT_TRUE(guard.failed());
        EXPECT_EQ(0, pRead[4 * kPage - 1]);
        EXPECT_EQ('x', pRead[0]);
    }
    EXPECT_TRUE(file.unmap(pData));
}

TEST_F(MappedFileGuardTest, OtherMappingsAreNotAffected) {
    QFile gone(filePath(QStringLiteral("gone")));
    QFile kept(filePath(QStringLiteral("kept")));
    ASSERT_TRUE(gone.open(QIODevice::ReadWrite));
    ASSERT_TRUE(kept.open(QIODevice::ReadWrite));
    gone.write(QByteArray(kPage, 'g'));
    kept.write(QByteArray(kPage, 'k'));
    ASSERT_TRUE(gone.flush() && kept.flush());
    uchar* pGone = gone.map(0, kPage);
    uchar* pKept = kept.map(0, kPage);
    mixxx::MappedFileGuard goneGuard(pGone, kPage);
    mixxx::MappedFileGuard keptGuard(pKept, kPage);

    ASSERT_TRUE(QFile::resize(gone.fileName(), 0));
    EXPECT_EQ(0, *const_cast<const volatile uchar*>(pGone));
    EXPECT_TRUE(goneGuard.failed());
    EXPECT_FALSE(keptGuard.failed());
    EXPECT_EQ('k', *const_cast<const volatile uchar*>(pKept));
}

TEST_F(MappedFileGuardTest, UnguardedAccessStillEndsTheProgram) {
    QFile file(filePath(QStringLiteral("data")));
    ASSERT_TRUE(file.open(QIODevice::ReadWrite));
    file.write(QByteArray(kPage, 'x'));
    ASSERT_TRUE(file.flush());
    uchar* pData = file.map(0, kPage);
    {
        mixxx::MappedFileGuard guard(pData, kPage);
    }
    ASSERT_TRUE(QFile::resize(file.fileName(), 0));
    EXPECT_EXIT(static_cast<void>(*const_cast<const volatile uchar*>(pData)),
            testing::KilledBySignal(SIGBUS),
            "");
}

TEST_F(MappedFileGuardTest, Mp3OnLostDriveFailsToReadAndCanBeReopened) {
    const QString original = getTestDir().filePath(
            QStringLiteral("id3-test-data/cover-test-vbr.mp3"));
    const QString path = filePath(QStringLiteral("track.mp3"));
    ASSERT_TRUE(QFile::copy(original, path));
    ASSERT_TRUE(QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner));

    const auto open = [&path] {
        return SoundSourceProxy(Track::newTemporary(path)).openAudioSource();
    };
    std::vector<CSAMPLE> buffer(2 * 4096);
    const auto read = [&buffer](const mixxx::AudioSourcePointer& pSource) {
        return pSource
                ->readSampleFrames(mixxx::WritableSampleFrames(
                        mixxx::IndexRange::forward(0, 4096),
                        mixxx::SampleBuffer::WritableSlice(
                                buffer.data(), buffer.size())))
                .frameIndexRange()
                .length();
    };

    auto pSource = open();
    ASSERT_TRUE(pSource);
    ASSERT_EQ(4096, read(pSource));
    const std::vector<CSAMPLE> expected = buffer;

    // The drive drops out...
    ASSERT_TRUE(QFile::resize(path, 0));
    EXPECT_EQ(0, read(pSource));
    EXPECT_EQ(0, read(pSource));

    // ...and comes back.
    ASSERT_TRUE(QFile::remove(path));
    ASSERT_TRUE(QFile::copy(original, path));
    pSource = open();
    ASSERT_TRUE(pSource);
    ASSERT_EQ(4096, read(pSource));
    EXPECT_EQ(expected, buffer);
}

} // namespace

#endif
