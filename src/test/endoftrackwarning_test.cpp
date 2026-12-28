#include <gtest/gtest.h>

#include "control/controlobject.h"
#include "test/mixxxtest.h"
#include "waveform/renderers/endoftrackintensity.h"
#include "waveform/waveformwidgetfactory.h"

namespace {

const ConfigKey kWarningTimeControl(QStringLiteral("[Waveform]"),
        QStringLiteral("end_of_track_warning_time"));
const ConfigKey kWarningTimeConfig(QStringLiteral("[Waveform]"),
        QStringLiteral("EndOfTrackWarningTime"));

class EndOfTrackWarningTest : public MixxxTest {
  protected:
    void SetUp() override {
        startFactory();
    }

    void TearDown() override {
        WaveformWidgetFactory::destroy();
    }

    void startFactory() {
        WaveformWidgetFactory::createInstance();
        WaveformWidgetFactory::instance()->setConfig(config());
    }

    void restartFactory() {
        WaveformWidgetFactory::destroy();
        startFactory();
    }

    int warningTime() const {
        return WaveformWidgetFactory::instance()->getEndOfTrackWarningTime();
    }
};

TEST_F(EndOfTrackWarningTest, StartsAtThirtySeconds) {
    EXPECT_EQ(30, warningTime());
    EXPECT_EQ(30.0, ControlObject::get(kWarningTimeControl));
}

TEST_F(EndOfTrackWarningTest, ControlChangesTheTimeAndIsKept) {
    for (const int seconds : {15, 45, 60, 30}) {
        ControlObject::set(kWarningTimeControl, seconds);
        EXPECT_EQ(seconds, warningTime());
        EXPECT_EQ(seconds, config()->getValue(kWarningTimeConfig, 0));

        restartFactory();
        EXPECT_EQ(seconds, warningTime());
        EXPECT_EQ(seconds, ControlObject::get(kWarningTimeControl));
    }
}

// The buttons in the skin ask for 0 when the lit one is tapped again.
TEST_F(EndOfTrackWarningTest, TappingTheChosenTimeAgainKeepsIt) {
    ControlObject::set(kWarningTimeControl, 15);
    ControlObject::set(kWarningTimeControl, 0);
    EXPECT_EQ(15, warningTime());
    EXPECT_EQ(15.0, ControlObject::get(kWarningTimeControl));
    EXPECT_EQ(15, config()->getValue(kWarningTimeConfig, 0));
}

TEST_F(EndOfTrackWarningTest, ControlFollowsThePreferences) {
    WaveformWidgetFactory::instance()->setEndOfTrackWarningTime(45);
    EXPECT_EQ(45.0, ControlObject::get(kWarningTimeControl));
}

TEST(EndOfTrackIntensityTest, IsFullAfterFifteenPercentOfTheTime) {
    for (const double seconds : {15.0, 30.0, 45.0, 60.0}) {
        EXPECT_NEAR(0.0, endOfTrackIntensity(seconds, seconds), 1e-9);
        EXPECT_NEAR(0.5, endOfTrackIntensity(seconds * 0.925, seconds), 1e-9);
        EXPECT_NEAR(1.0, endOfTrackIntensity(seconds * 0.85, seconds), 1e-9);
        EXPECT_EQ(1.0, endOfTrackIntensity(seconds * 0.5, seconds));
        EXPECT_EQ(1.0, endOfTrackIntensity(0.0, seconds));
    }
}

} // namespace
