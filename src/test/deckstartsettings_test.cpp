// Whether the decks start with key lock and quantize on ([BiteDJ],start_keylock
// and start_quantize, General settings tab).
#include "engine/deckstartsettings.h"

#include <gtest/gtest.h>

#include <memory>

#include "control/controlobject.h"
#include "engine/controls/quantizecontrol.h"
#include "test/mockedenginebackendtest.h"

namespace {

// The mocked decks are built in the base constructor and have key lock switched
// off by it, so the tests build a deck of their own, as a start does.
class DeckStartSettingsTest : public MockedEngineBackendTest {
  protected:
    bool startsWithKeylock(const QString& group) {
        EngineBuffer buffer(group, config(), m_pChannel1, m_pEngineMixer.get());
        return ControlObject::toBool(ConfigKey(group, QStringLiteral("keylock")));
    }

    bool startsWithQuantize(const QString& group) {
        QuantizeControl quantize(group, config());
        return ControlObject::toBool(ConfigKey(group, QStringLiteral("quantize")));
    }
};

const QString kDeck = QStringLiteral("[Channel4]");
const QString kSampler = QStringLiteral("[Sampler9]");

TEST_F(DeckStartSettingsTest, BothAreOnWhenNothingIsStored) {
    EXPECT_TRUE(startsWithKeylock(kDeck));
    EXPECT_TRUE(startsWithQuantize(kDeck));
}

TEST_F(DeckStartSettingsTest, EachFollowsItsOwnSetting) {
    config()->setValue(kStartKeylockConfigKey, false);
    EXPECT_FALSE(startsWithKeylock(kDeck));
    EXPECT_TRUE(startsWithQuantize(kDeck));

    config()->setValue(kStartKeylockConfigKey, true);
    config()->setValue(kStartQuantizeConfigKey, false);
    EXPECT_TRUE(startsWithKeylock(kDeck));
    EXPECT_FALSE(startsWithQuantize(kDeck));
}

TEST_F(DeckStartSettingsTest, SamplersKeepTheirFixedDefaults) {
    config()->setValue(kStartKeylockConfigKey, true);
    config()->setValue(kStartQuantizeConfigKey, false);
    EXPECT_FALSE(startsWithKeylock(kSampler));
    EXPECT_TRUE(startsWithQuantize(kSampler));
}

TEST_F(DeckStartSettingsTest, SettingsAreSavedUnlikeTheDeckButtons) {
    EXPECT_FALSE(isSessionOnlyConfigKey(kStartKeylockConfigKey));
    EXPECT_FALSE(isSessionOnlyConfigKey(kStartQuantizeConfigKey));
}

} // namespace
