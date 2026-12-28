// The Beat FX and Sound Color FX of the RX3 skin (rx3fx.cpp, soundcolorfx.cpp)
#include "effects/backends/builtin/rx3fx.h"

#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "control/controlobject.h"
#include "effects/backends/builtin/cfxfiltereffect.h"
#include "effects/backends/effectmanifest.h"
#include "effects/backends/effectsbackendmanager.h"
#include "effects/chains/quickeffectchain.h"
#include "effects/effectslot.h"
#include "effects/effectsmanager.h"
#include "effects/visibleeffectslist.h"
#include "engine/channelhandle.h"
#include "engine/effects/engineeffectparameter.h"
#include "test/mixxxtest.h"

namespace {

constexpr int kSampleRate = 44100;
constexpr int kFrames = 512;
// 120 BPM
constexpr int kBeat = kSampleRate / 2;

/// Runs one effect on a signal, as the engine would.
class Runner {
  public:
    explicit Runner(Rx3Fx fx)
            : m_fx(fx),
              m_effect(fx) {
        const auto pManifest = rx3fx::manifest(fx);
        QMap<QString, EngineEffectParameterPointer> parameters;
        for (const auto& pParameter : pManifest->parameters()) {
            auto pEngine = EngineEffectParameterPointer(new EngineEffectParameter(pParameter));
            pEngine->setValue(pParameter->getDefault());
            parameters.insert(pParameter->id(), pEngine);
            m_parameters.append(pEngine);
        }
        m_effect.loadEngineEffectParameters(parameters);
        const mixxx::EngineParameters engine(mixxx::audio::SampleRate(kSampleRate), kFrames);
        ChannelHandleAndGroup channel(m_factory.getOrCreateHandle("[Channel1]"), "[Channel1]");
        m_channel = channel.handle();
        m_effect.initialize({channel}, {channel}, engine);
    }

    void set(int parameter, double value) {
        m_parameters.at(parameter)->setValue(value);
    }
    double level = 1.0;

    std::vector<float> run(const std::vector<float>& in) {
        const mixxx::EngineParameters engine(mixxx::audio::SampleRate(kSampleRate), kFrames);
        std::vector<float> out(in.size());
        for (size_t i = 0; i + 2 * kFrames <= in.size(); i += 2 * kFrames) {
            GroupFeatureState features;
            features.beat_length = GroupFeatureBeatLength{0.5, 1.0};
            m_frame += kFrames;
            features.beat_fraction_buffer_end =
                    static_cast<double>(m_frame % kBeat) / kBeat;
            features.level = level;
            m_effect.process(m_channel,
                    m_channel,
                    &in[i],
                    &out[i],
                    engine,
                    m_started ? EffectEnableState::Enabled : EffectEnableState::Enabling,
                    features);
            m_started = true;
        }
        return out;
    }

  private:
    const Rx3Fx m_fx;
    Rx3FxEffectBase m_effect;
    ChannelHandleFactory m_factory;
    ChannelHandle m_channel;
    QList<EngineEffectParameterPointer> m_parameters;
    qint64 m_frame = 0;
    bool m_started = false;
};

std::vector<float> sine(double seconds, double frequency, float gain = 0.5f) {
    const int frames = static_cast<int>(seconds * kSampleRate) / kFrames * kFrames;
    std::vector<float> samples(frames * 2);
    for (int i = 0; i < frames; ++i) {
        samples[2 * i] = samples[2 * i + 1] =
                gain * static_cast<float>(std::sin(2 * M_PI * frequency * i / kSampleRate));
    }
    return samples;
}

std::vector<float> click(double seconds) {
    auto samples = sine(seconds, 0);
    samples[0] = samples[1] = 0.8f;
    return samples;
}

double loudness(const std::vector<float>& samples, double start, double end, int channel = 0) {
    const int from = static_cast<int>(start);
    const int to = static_cast<int>(end);
    double sum = 0;
    for (int i = from; i < to; ++i) {
        sum += samples[2 * i + channel] * samples[2 * i + channel];
    }
    return std::sqrt(sum / (to - from));
}

double pitchOf(const std::vector<float>& samples, double start, double end) {
    const int from = static_cast<int>(start);
    const int to = static_cast<int>(end);
    int crossings = 0;
    for (int i = from + 1; i < to; ++i) {
        crossings += samples[2 * i - 2] < 0 && samples[2 * i] >= 0;
    }
    return static_cast<double>(crossings) * kSampleRate / (to - from);
}

const QList<Rx3Fx> kAll = {
        Rx3Fx::Delay,
        Rx3Fx::Echo,
        Rx3Fx::PingPong,
        Rx3Fx::Spiral,
        Rx3Fx::Reverb,
        Rx3Fx::Trans,
        Rx3Fx::Filter,
        Rx3Fx::Flanger,
        Rx3Fx::Phaser,
        Rx3Fx::Pitch,
        Rx3Fx::SlipRoll,
        Rx3Fx::Roll,
        Rx3Fx::VinylBrake,
        Rx3Fx::Helix,
        Rx3Fx::ColorSpace,
        Rx3Fx::ColorDubEcho,
        Rx3Fx::ColorSweep,
        Rx3Fx::ColorNoise,
        Rx3Fx::ColorCrush,
};

TEST(Rx3FxTest, TheSelectorHasTheOrderOfThePlayer) {
    QStringList names;
    for (const auto fx : kAll.first(14)) {
        names.append(rx3fx::manifest(fx)->displayName());
        EXPECT_EQ(rx3fx::id(fx), rx3fx::beatFxIds().at(names.size() - 1));
    }
    EXPECT_EQ(names.join(","),
            "DELAY,ECHO,PING PONG,SPIRAL,REVERB,TRANS,FILTER,FLANGER,PHASER,PITCH,"
            "SLIP ROLL,ROLL,VINYL BRAKE,HELIX");
    EXPECT_EQ(rx3fx::beatFxIds().size(), 14);
}

TEST(Rx3FxTest, NothingChangesWithLevelOrColorAtZero) {
    const auto in = sine(2, 440);
    for (const auto fx : kAll) {
        Runner runner(fx);
        // The Sound Color FX start with COLOR in the middle.
        runner.level = 0;
        const auto out = runner.run(in);
        for (size_t i = 0; i < in.size(); ++i) {
            ASSERT_NEAR(in[i], out[i], 0.002)
                    << rx3fx::id(fx).toStdString() << " sample " << i;
        }
    }
}

TEST(Rx3FxTest, EveryEffectChangesTheSoundAndStaysInBounds) {
    auto in = sine(6, 440, 0.4f);
    const auto high = sine(6, 3500, 0.3f);
    for (size_t i = 0; i < in.size(); ++i) {
        // On for a quarter of a beat, then off. Every beat is a bit louder, or
        // a loop would sound just like the track.
        const auto beat = i / 2 / kBeat;
        const bool on = (i / 2) % kBeat < kBeat / 4;
        in[i] = on ? (in[i] + high[i]) * (0.4f + 0.05f * beat) : 0;
    }
    for (const auto fx : kAll) {
        const auto pMain = rx3fx::manifest(fx)->parameters().first();
        for (const double main : {pMain->getMinimum(), pMain->getDefault(), pMain->getMaximum()}) {
            for (const double other : {0.0, 0.5, 1.0}) {
                Runner runner(fx);
                runner.set(0, main);
                const bool color = pMain->id() == QStringLiteral("color");
                if (color) {
                    runner.set(1, other);
                } else {
                    runner.level = other;
                }
                const auto out = runner.run(in);
                double difference = 0;
                float peak = 0;
                for (size_t i = 0; i < in.size(); ++i) {
                    ASSERT_FALSE(out[i] != out[i]);
                    peak = std::max(peak, std::fabs(out[i]));
                    difference += std::fabs(out[i] - in[i]);
                }
                EXPECT_LT(peak, 4) << rx3fx::id(fx).toStdString() << " " << main << " " << other;
                if (other == 1.0 && (!color || main != 0)) {
                    EXPECT_GT(difference / in.size(), 0.002)
                            << rx3fx::id(fx).toStdString() << " " << main;
                }
            }
        }
    }
}

TEST(Rx3FxTest, DelayRepeatsOnceAndEchoSeveralTimes) {
    const auto in = click(3);
    Runner delay(Rx3Fx::Delay);
    Runner echo(Rx3Fx::Echo);
    delay.set(0, 0.75);
    echo.set(0, 0.75);
    const auto one = delay.run(in);
    const auto more = echo.run(in);
    const int step = kBeat * 3 / 4;
    EXPECT_NEAR(one[2 * step], 0.56, 0.01);
    EXPECT_NEAR(one[4 * step], 0, 0.001);
    EXPECT_NEAR(more[2 * step], 0.56, 0.01);
    EXPECT_NEAR(more[4 * step], 0.336, 0.01);
    EXPECT_NEAR(more[6 * step], 0.202, 0.01);
}

TEST(Rx3FxTest, RepeatsDoNotPileUpOnASteadyBeat) {
    // The worst case: every repeat falls exactly on the same sound.
    const auto in = sine(6, 440, 0.4f);
    for (const auto fx : {Rx3Fx::Delay, Rx3Fx::Echo, Rx3Fx::PingPong, Rx3Fx::Spiral, Rx3Fx::Helix}) {
        for (const double level : {0.25, 0.5, 0.75, 0.95, 1.0}) {
            Runner runner(fx);
            runner.set(0, 0.5);
            runner.level = level;
            float peak = 0;
            for (const float sample : runner.run(in)) {
                peak = std::max(peak, std::fabs(sample));
            }
            EXPECT_LT(peak, 0.4 * 2.5) << rx3fx::id(fx).toStdString() << " " << level;
        }
    }
}

TEST(Rx3FxTest, PingPongChangesSides) {
    Runner runner(Rx3Fx::PingPong);
    runner.set(0, 0.5);
    const auto out = runner.run(click(2));
    EXPECT_GT(out[2 * (kBeat / 2)], 0.5);
    EXPECT_NEAR(out[2 * (kBeat / 2) + 1], 0, 0.001);
    EXPECT_NEAR(out[2 * kBeat], 0, 0.001);
    EXPECT_GT(out[2 * kBeat + 1], 0.5);
}

TEST(Rx3FxTest, TransCutsInTimeWithTheBeat) {
    Runner runner(Rx3Fx::Trans);
    runner.set(0, 1);
    runner.level = 0.5;
    const auto out = runner.run(sine(3, 440));
    for (int beat = 1; beat < 5; ++beat) {
        const int start = beat * kBeat;
        EXPECT_NEAR(loudness(out, start + kBeat / 8, start + kBeat * 3 / 8), 0.354, 0.01);
        EXPECT_NEAR(loudness(out, start + kBeat * 5 / 8, start + kBeat * 7 / 8), 0, 0.001);
    }
}

TEST(Rx3FxTest, PitchGoesUpAndDown) {
    const auto in = sine(3, 440);
    for (const auto& [percent, expected] : {std::pair(100.0, 880.0), {50.0, 660.0}, {-50.0, 220.0}}) {
        Runner runner(Rx3Fx::Pitch);
        runner.set(0, percent);
        const auto out = runner.run(in);
        EXPECT_NEAR(pitchOf(out, kSampleRate, 2 * kSampleRate), expected, expected * 0.04);
    }
}

TEST(Rx3FxTest, RollKeepsItsPieceAndSlipRollTakesANewOne) {
    // 300 Hz for two beats, then 900 Hz
    auto in = sine(4, 300);
    const auto later = sine(4, 900);
    std::copy(later.begin() + 4 * kBeat, later.end(), in.begin() + 4 * kBeat);
    for (const auto fx : {Rx3Fx::Roll, Rx3Fx::SlipRoll}) {
        Runner runner(fx);
        runner.set(0, 1);
        const size_t half = in.size() / 2;
        const size_t cut = half / (2 * kFrames) * (2 * kFrames);
        const auto first = runner.run({in.begin(), in.begin() + cut});
        // Still the first beat, long after the track went on to 900 Hz
        EXPECT_NEAR(pitchOf(first, 3 * kBeat, 3 * kBeat + 10000), 300, 15);
        runner.set(0, 0.5);
        const auto second = runner.run({in.begin() + cut, in.end()});
        EXPECT_NEAR(pitchOf(second, 2 * kBeat, 2 * kBeat + 10000),
                fx == Rx3Fx::Roll ? 300 : 900,
                45);
    }
}

TEST(Rx3FxTest, VinylBrakeSlowsDownAndStops) {
    Runner runner(Rx3Fx::VinylBrake);
    runner.set(0, 4);
    const auto out = runner.run(sine(4, 440));
    EXPECT_NEAR(pitchOf(out, 1.9 * kBeat, 2.1 * kBeat), 220, 25);
    EXPECT_NEAR(loudness(out, 4.2 * kBeat, 6 * kBeat), 0, 0.001);
}

TEST(Rx3FxTest, HelixHoldsAtFullLevel) {
    Runner runner(Rx3Fx::Helix);
    runner.set(0, 1);
    runner.level = 0.6;
    runner.run(sine(1, 440));
    runner.level = 1;
    const auto out = runner.run(sine(4, 0));
    EXPECT_GT(loudness(out, 6 * kBeat, 7 * kBeat), 0.1);
}

TEST(Rx3FxTest, FilterClosesHalfwayThroughItsCycle) {
    Runner runner(Rx3Fx::Filter);
    runner.set(0, 4);
    const auto out = runner.run(sine(4, 6000));
    EXPECT_GT(loudness(out, 3.95 * kBeat, 4.05 * kBeat), 0.2);
    EXPECT_LT(loudness(out, 1.95 * kBeat, 2.05 * kBeat), 0.01);
}

TEST(Rx3FxTest, TooLongForTheMemoryStaysOnTheBeat) {
    // 16 beats at 120 BPM are 8 seconds, the player goes up to 4.
    Runner runner(Rx3Fx::Delay);
    runner.set(0, 16);
    const auto out = runner.run(click(5));
    EXPECT_NEAR(out[2 * 8 * kBeat], 0.56, 0.01);
}

class SoundColorFxTest : public MixxxTest {
  protected:
    void create() {
        m_pFactory = std::make_shared<ChannelHandleFactory>();
        m_pEffectsManager = std::make_unique<EffectsManager>(config(), m_pFactory);
        ChannelHandleAndGroup output(
                m_pFactory->getOrCreateHandle("[MasterOutput]"), "[MasterOutput]");
        m_pEffectsManager->registerOutputChannel(output);
        m_pEffectsManager->registerInputChannel(output);
        for (const auto* pName : {"[Channel1]", "[Channel2]"}) {
            ChannelHandleAndGroup deck(m_pFactory->getOrCreateHandle(pName), pName);
            m_pEffectsManager->registerInputChannel(deck);
            m_pEffectsManager->addDeck(deck);
        }
        m_pEffectsManager->setup();
    }
    EffectSlotPointer slot(const QString& deck) {
        return m_pEffectsManager->getQuickEffectChain(deck)->getEffectSlot(0);
    }

    std::shared_ptr<ChannelHandleFactory> m_pFactory;
    std::unique_ptr<EffectsManager> m_pEffectsManager;
};

TEST_F(SoundColorFxTest, OneButtonSetsBothDecksAndIsRemembered) {
    const ConfigKey select("[BiteDJ]", "color_fx");
    const ConfigKey parameter("[BiteDJ]", "color_fx_parameter");
    create();
    EXPECT_EQ(ControlObject::get(select), 6);
    EXPECT_EQ(slot("[Channel1]")->getManifest()->id(), CFXFilterEffect::getId());

    // The knob on the deck does not move when the effect changes.
    m_pEffectsManager->getQuickEffectChain("[Channel1]")->setSuperParameter(0.8, true);
    ControlObject::set(select, 2);
    ControlObject::set(parameter, 0.9);
    for (int start = 0; start < 2; ++start) {
        for (const auto* pDeck : {"[Channel1]", "[Channel2]"}) {
            EXPECT_EQ(slot(pDeck)->getManifest()->id(), rx3fx::id(Rx3Fx::ColorDubEcho));
            EXPECT_NEAR(ControlObject::get(ConfigKey(slot(pDeck)->getGroup(), "parameter2")), 0.9, 1e-6);
        }
        if (start == 0) {
            EXPECT_NEAR(m_pEffectsManager->getQuickEffectChain("[Channel1]")->getSuperParameter(), 0.8, 1e-6);
            EXPECT_NEAR(ControlObject::get(ConfigKey(slot("[Channel1]")->getGroup(), "parameter1")), 0.6, 1e-6);
            m_pEffectsManager.reset();
            create();
        }
    }
    ControlObject::set(select, 0);
    EXPECT_FALSE(slot("[Channel1]")->isLoaded());
    ControlObject::set(select, 6);
    EXPECT_EQ(slot("[Channel2]")->getManifest()->id(), CFXFilterEffect::getId());
    m_pEffectsManager.reset();
}

TEST_F(SoundColorFxTest, AnEffectFromBeforeMakesPlaceForEcho) {
    create();
    m_pEffectsManager->getStandardEffectChain(0)->getEffectSlot(0)->loadEffectWithDefaults(m_pEffectsManager->getBackendManager()->getManifest(
            QStringLiteral("org.mixxx.effects.echo"), EffectBackendType::BuiltIn));
    m_pEffectsManager.reset();
    create();
    auto pNew = m_pEffectsManager->getStandardEffectChain(0)->getEffectSlot(0);
    ASSERT_TRUE(pNew->isLoaded());
    EXPECT_EQ(pNew->getManifest()->id(), rx3fx::id(Rx3Fx::Echo));
    EXPECT_EQ(m_pEffectsManager->getVisibleEffectsList()->getList().size(), 14);

    // The length chosen for an effect comes back with it.
    const ConfigKey beats(pNew->getGroup(), "parameter1_beat_period");
    ControlObject::set(beats, 0.75);
    EXPECT_EQ(ControlObject::get(beats), 0.75);
    ControlObject::set(ConfigKey(pNew->getGroup(), "next_effect"), 1);
    EXPECT_EQ(pNew->getManifest()->displayName(), "PING PONG");
    ControlObject::set(ConfigKey(pNew->getGroup(), "prev_effect"), 1);
    EXPECT_EQ(ControlObject::get(beats), 0.75);
    pNew.reset();
    m_pEffectsManager.reset();
}

} // namespace
