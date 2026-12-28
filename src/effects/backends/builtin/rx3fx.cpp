#include "effects/backends/builtin/rx3fx.h"

#include <Reverb.h>

#include <algorithm>
#include <cmath>

#include "effects/backends/effectmanifest.h"
#include "engine/effects/engineeffectparameter.h"
#include "util/defs.h"
#include "util/math.h"
#include "util/sample.h"

namespace {

struct Description {
    Rx3Fx fx;
    const char* pId;
    const char* pName;
    const char* pText;
    // Of the first parameter. For the Beat FX with a length in beats, seconds
    // is the longest time that the effect can handle.
    double minimum;
    double normal;
    double maximum;
    double seconds;
};

constexpr double kShortestBeats = 1.0 / 16;

constexpr Description kDescriptions[] = {
        {Rx3Fx::Delay, "delay", "DELAY", "Repeats the sound once", kShortestBeats, 0.5, 16, 4},
        {Rx3Fx::Echo, "echo", "ECHO", "Repeats the sound several times, quieter each time", kShortestBeats, 0.5, 16, 4},
        {Rx3Fx::PingPong, "pingpong", "PING PONG", "An echo that goes from left to right", kShortestBeats, 0.5, 16, 4},
        {Rx3Fx::Spiral, "spiral", "SPIRAL", "An echo with reverb. Its pitch bends when the length changes", kShortestBeats, 0.5, 16, 4},
        {Rx3Fx::Reverb, "reverb", "REVERB", "The sound of a room", 1, 50, 100, 0},
        {Rx3Fx::Trans, "trans", "TRANS", "Cuts the sound in time with the beat", kShortestBeats, 0.5, 16, 16},
        {Rx3Fx::Filter, "filter", "FILTER", "A filter that opens and closes in time with the beat", kShortestBeats, 4, 64, 32},
        {Rx3Fx::Flanger, "flanger", "FLANGER", "A flanger in time with the beat", kShortestBeats, 4, 64, 32},
        {Rx3Fx::Phaser, "phaser", "PHASER", "A phaser in time with the beat", kShortestBeats, 4, 64, 32},
        {Rx3Fx::Pitch, "pitch", "PITCH", "Changes the pitch, not the tempo", -50, 50, 100, 0},
        {Rx3Fx::SlipRoll, "sliproll", "SLIP ROLL", "Repeats a piece of the sound. A new length takes a new piece", kShortestBeats, 0.5, 16, 4},
        {Rx3Fx::Roll, "roll", "ROLL", "Repeats a piece of the sound. A new length keeps the piece", kShortestBeats, 0.5, 16, 4},
        {Rx3Fx::VinylBrake, "vinylbrake", "VINYL BRAKE", "Slows the sound down until it stops", kShortestBeats, 2, 16, 4},
        {Rx3Fx::Helix, "helix", "HELIX", "Repeats the sound and lays new sound over it. At full level it holds the loop", kShortestBeats, 0.5, 16, 4},
        {Rx3Fx::ColorSpace, "color.space", "SPACE", "Reverb. Left: mids and highs, right: mids and lows", -1, 0, 1, 0},
        {Rx3Fx::ColorDubEcho, "color.dubecho", "DUB ECHO", "Echo. Left: mids, right: highs", -1, 0, 1, 0},
        {Rx3Fx::ColorSweep, "color.sweep", "SWEEP", "Left: gate, right: band-pass filter", -1, 0, 1, 0},
        {Rx3Fx::ColorNoise, "color.noise", "NOISE", "Filtered white noise", -1, 0, 1, 0},
        {Rx3Fx::ColorCrush, "color.crush", "CRUSH", "Left: distortion, right: thin distortion", -1, 0, 1, 0},
};

const Description& description(Rx3Fx fx) {
    return kDescriptions[static_cast<int>(fx)];
}

bool isColor(Rx3Fx fx) {
    return fx >= Rx3Fx::ColorSpace;
}

bool usesReverb(Rx3Fx fx) {
    return fx == Rx3Fx::Reverb || fx == Rx3Fx::ColorSpace;
}

constexpr float kPi = 3.14159265f;
// The filters that move get new coefficients every so many frames.
constexpr int kFilterStep = 16;
// How far the COLOR knob has to be turned before it does something.
constexpr float kColorDeadZone = 0.03f;
constexpr double kDubEchoSeconds = 1.0;
constexpr float kPitchWindowSeconds = 0.06f;

int ringIndex(int position, int length) {
    return position < 0 ? position + length : position;
}

/// 0 at 0 and 1, 1 at 0.5
float swing(double phase) {
    return 0.5f - 0.5f * std::cos(2 * kPi * static_cast<float>(phase));
}

double fraction(double value) {
    return value - std::floor(value);
}

} // namespace

QList<QString> rx3fx::beatFxIds() {
    QList<QString> ids;
    for (const auto& d : kDescriptions) {
        if (!isColor(d.fx)) {
            ids.append(id(d.fx));
        }
    }
    return ids;
}

QString rx3fx::id(Rx3Fx fx) {
    return QStringLiteral("rx3.") + QString::fromLatin1(description(fx).pId);
}

EffectManifestPointer rx3fx::manifest(Rx3Fx fx) {
    const Description& d = description(fx);
    EffectManifestPointer pManifest(new EffectManifest());
    pManifest->setId(id(fx));
    // The names on the player, not translated there either
    pManifest->setName(QString::fromLatin1(d.pName));
    pManifest->setShortName(QString::fromLatin1(d.pName));
    pManifest->setAuthor(QStringLiteral("Project Standalone"));
    pManifest->setVersion(QStringLiteral("1.0"));
    pManifest->setDescription(QString::fromLatin1(d.pText));
    pManifest->setHandlesLevel(!isColor(fx));
    pManifest->setMetaknobDefault(isColor(fx) ? 0.5 : 1.0);

    EffectManifestParameterPointer main = pManifest->addParameter();
    main->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    main->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    if (isColor(fx)) {
        main->setId("color");
        main->setName(QStringLiteral("COLOR"));
        main->setDefaultLinkType(EffectManifestParameter::LinkType::Linked);
        main->setNeutralPointOnScale(0.5);
    } else if (fx == Rx3Fx::Reverb) {
        main->setId("amount");
        main->setName(QStringLiteral("REVERB"));
    } else if (fx == Rx3Fx::Pitch) {
        main->setId("pitch");
        main->setName(QStringLiteral("PITCH"));
    } else {
        main->setId("beats");
        main->setName(QStringLiteral("BEAT"));
        main->setUnitsHint(EffectManifestParameter::UnitsHint::Beats);
    }
    main->setShortName(main->name());
    main->setRange(d.minimum, d.normal, d.maximum);

    if (isColor(fx)) {
        EffectManifestParameterPointer second = pManifest->addParameter();
        second->setId("parameter");
        second->setName(QStringLiteral("PARAMETER"));
        second->setShortName(second->name());
        second->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
        second->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
        second->setRange(0, 0.5, 1);
    }
    return pManifest;
}

void rx3fx::Svf::set(float frequency, float q, float sampleRate) {
    const float g = std::tan(kPi * math_min(frequency / sampleRate, 0.45f));
    k = 1 / q;
    a1 = 1 / (1 + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

Rx3FxState::Rx3FxState(const mixxx::EngineParameters& engineParameters)
        : EffectState(engineParameters) {
}

Rx3FxState::~Rx3FxState() = default;

void Rx3FxState::prepare(Rx3Fx fx, double sampleRate) {
    double seconds = 0;
    switch (fx) {
    case Rx3Fx::Flanger:
        seconds = 0.02;
        break;
    case Rx3Fx::Pitch:
        seconds = kPitchWindowSeconds;
        break;
    case Rx3Fx::ColorDubEcho:
        seconds = kDubEchoSeconds;
        break;
    case Rx3Fx::Reverb:
    case Rx3Fx::Trans:
    case Rx3Fx::Filter:
    case Rx3Fx::Phaser:
        break;
    default:
        seconds = description(fx).seconds;
    }
    if (seconds > 0) {
        ringFrames = static_cast<int>(seconds * sampleRate) + 16;
        ring.resize(ringFrames * 2);
    }
    if (fx == Rx3Fx::Spiral) {
        const double times[] = {0.0113, 0.0171, 0.0127, 0.0193};
        for (int i = 0; i < 4; ++i) {
            diffuser[i].resize(static_cast<int>(times[i] * sampleRate) + 1);
        }
    }
    if (usesReverb(fx)) {
        pReverb = std::make_unique<MixxxPlateX2>();
        reverbSampleRate = static_cast<float>(sampleRate);
        pReverb->init(reverbSampleRate);
        buffer.resize(kMaxEngineSamples);
    }
}

void Rx3FxState::clear() {
    std::fill(ring.begin(), ring.end(), 0.0f);
    for (auto& line : diffuser) {
        std::fill(line.begin(), line.end(), 0.0f);
    }
    diffuserPos = {};
    allpass = {};
    writePos = recorded = position = length = holdCount = 0;
    beats = speedLag = braked = 0;
    level = delay = envelope = shiftPhase = shiftMix = reverbSend = 0;
    gate = 1;
    for (int c = 0; c < 2; ++c) {
        last[c] = residual[c] = feedback[c] = held[c] = 0;
        filter[c].reset();
    }
    if (pReverb) {
        pReverb->activate();
    }
}

/// One audio buffer
struct Rx3FxEffectBase::Block {
    const CSAMPLE* pIn;
    CSAMPLE* pOut;
    int frames;
    float sampleRate;
    // First parameter, and the time it stands for if it is in beats
    float main;
    float second;
    double period;
    int periodFrames;
    double beatsPerFrame;
    // LEVEL/DEPTH at the first frame, and its change per frame
    float level;
    float levelStep;
    float levelEnd;

    float levelAt(int i) const {
        return level + levelStep * i;
    }
    double phaseAt(double beats, int i) const {
        return fraction((beats + beatsPerFrame * i) / period);
    }
};

void Rx3FxEffectBase::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    const auto parameterIds = parameters.keys();
    for (const auto& parameterId : parameterIds) {
        if (parameterId == QStringLiteral("parameter")) {
            m_pSecond = parameters.value(parameterId);
        } else {
            m_pMain = parameters.value(parameterId);
        }
    }
}

void Rx3FxEffectBase::processChannel(
        Rx3FxState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Block b;
    b.pIn = pInput;
    b.pOut = pOutput;
    b.frames = engineParameters.framesPerBuffer();
    b.sampleRate = static_cast<float>(engineParameters.sampleRate());
    b.main = static_cast<float>(m_pMain->value());
    b.second = m_pSecond ? static_cast<float>(m_pSecond->value()) : 0;

    // Without a track that has a beat grid: 120 BPM
    double beatSeconds = 0.5;
    if (groupFeatures.beat_length.has_value() && groupFeatures.beat_length->seconds > 0) {
        beatSeconds = math_clamp(groupFeatures.beat_length->seconds, 0.1, 4.0);
    }
    b.beatsPerFrame = 1 / (beatSeconds * b.sampleRate);

    const bool starting = enableState == EffectEnableState::Enabling || !pState->running;
    if (starting) {
        pState->clear();
        pState->running = true;
    }
    const float level = static_cast<float>(math_clamp(groupFeatures.level, 0.0, 1.0));
    b.level = starting ? level : pState->level;
    b.levelEnd = level;
    b.levelStep = (level - b.level) / b.frames;
    pState->level = level;

    // Follow the beat grid of the track, also after a jump in it.
    double beatsEnd = pState->beats + b.frames * b.beatsPerFrame;
    if (groupFeatures.beat_fraction_buffer_end.has_value()) {
        const double beatFraction = *groupFeatures.beat_fraction_buffer_end;
        beatsEnd = std::round(beatsEnd - beatFraction) + beatFraction;
        if (starting) {
            beatsEnd = beatFraction;
        }
        pState->beats = beatsEnd - b.frames * b.beatsPerFrame;
    }

    const double longest = description(m_fx).seconds;
    b.period = 1;
    b.periodFrames = 1;
    if (longest > 0) {
        b.period = math_max(static_cast<double>(b.main), kShortestBeats);
        // Too long at this tempo: stay in time with half of it
        while (b.period * beatSeconds > longest) {
            b.period /= 2;
        }
        b.periodFrames = math_max(
                static_cast<int>(b.period * beatSeconds * b.sampleRate), 1);
        if (pState->ringFrames > 0) {
            b.periodFrames = math_min(b.periodFrames, pState->ringFrames - 1);
        }
    }

    switch (m_fx) {
    case Rx3Fx::Delay:
    case Rx3Fx::Echo:
    case Rx3Fx::PingPong:
    case Rx3Fx::Helix:
        processDelays(pState, b);
        break;
    case Rx3Fx::Spiral:
        processSpiral(pState, b);
        break;
    case Rx3Fx::Reverb:
        processReverb(pState, b);
        break;
    case Rx3Fx::Trans:
        processTrans(pState, b);
        break;
    case Rx3Fx::Filter:
        processFilter(pState, b);
        break;
    case Rx3Fx::Flanger:
        processFlanger(pState, b);
        break;
    case Rx3Fx::Phaser:
        processPhaser(pState, b);
        break;
    case Rx3Fx::Pitch:
        processPitch(pState, b);
        break;
    case Rx3Fx::SlipRoll:
    case Rx3Fx::Roll:
        processRoll(pState, b);
        break;
    case Rx3Fx::VinylBrake:
        processVinylBrake(pState, b);
        break;
    case Rx3Fx::ColorSpace:
        processSpace(pState, b);
        break;
    case Rx3Fx::ColorDubEcho:
        processDubEcho(pState, b);
        break;
    case Rx3Fx::ColorSweep:
        processSweep(pState, b);
        break;
    case Rx3Fx::ColorNoise:
        processNoise(pState, b);
        break;
    case Rx3Fx::ColorCrush:
        processCrush(pState, b);
        break;
    }

    pState->beats = beatsEnd;
    if (enableState == EffectEnableState::Disabling) {
        // EngineEffect fades to the dry signal. Start afresh the next time.
        pState->running = false;
    }
}

// DELAY, ECHO, PING PONG and HELIX: LEVEL adds the repeats to the sound.
void Rx3FxEffectBase::processDelays(Rx3FxState* pState, const Block& b) {
    const int size = pState->ringFrames;
    float* pRing = pState->ring.data();
    const int delay = b.periodFrames;
    const int oldDelay = pState->delay > 0 ? static_cast<int>(pState->delay) : delay;
    // HELIX at full level holds what it has, and nothing else is heard.
    const bool hold = m_fx == Rx3Fx::Helix && b.levelEnd > 0.98f;
    const float inTarget = hold ? 0.0f : 1.0f;
    float inGain = pState->gate;
    for (int i = 0; i < b.frames; ++i) {
        const float level = b.levelAt(i);
        const float inL = b.pIn[2 * i];
        const float inR = b.pIn[2 * i + 1];
        const int read = 2 * ringIndex(pState->writePos - delay, size);
        float wetL = pRing[read];
        float wetR = pRing[read + 1];
        if (oldDelay != delay) {
            const float mix = static_cast<float>(i) / b.frames;
            const int old = 2 * ringIndex(pState->writePos - oldDelay, size);
            wetL = pRing[old] + (wetL - pRing[old]) * mix;
            wetR = pRing[old + 1] + (wetR - pRing[old + 1]) * mix;
        }
        float putL = inL;
        float putR = inR;
        // Past the middle the track makes room for the repeats. On a steady
        // beat they all add up, and would be far too loud otherwise.
        float dry = 1 - 0.5f * math_max(0.0f, 2 * level - 1);
        float wet = 0.7f * math_min(1.0f, 2 * level);
        switch (m_fx) {
        case Rx3Fx::Echo: {
            const float feedback = 0.3f + 0.3f * level;
            putL += wetL * feedback;
            putR += wetR * feedback;
            break;
        }
        case Rx3Fx::PingPong:
            // Everything goes in on the left, and changes sides each time.
            putL = 0.45f * (inL + inR) + wetR * 0.55f;
            putR = wetL;
            break;
        case Rx3Fx::Helix: {
            inGain += (inTarget - inGain) * 0.002f;
            const float feedback = 0.5f + 0.3f * level;
            const float held = 1 - inGain;
            const float overlay = inGain * (1 - 0.7f * level);
            putL = inL * overlay + wetL * (feedback + (1 - feedback) * held);
            putR = inR * overlay + wetR * (feedback + (1 - feedback) * held);
            dry *= inGain;
            wet = math_min(1.0f, 1.2f * level);
            break;
        }
        default:
            break;
        }
        pRing[2 * pState->writePos] = SampleUtil::clampSample(putL);
        pRing[2 * pState->writePos + 1] = SampleUtil::clampSample(putR);
        if (++pState->writePos >= size) {
            pState->writePos = 0;
        }
        b.pOut[2 * i] = inL * dry + wetL * wet;
        b.pOut[2 * i + 1] = inR * dry + wetR * wet;
    }
    pState->gate = inGain;
    pState->delay = static_cast<float>(delay);
}

// The tape moves on to a new length, which bends the pitch.
void Rx3FxEffectBase::processSpiral(Rx3FxState* pState, const Block& b) {
    const int size = pState->ringFrames;
    float* pRing = pState->ring.data();
    const float target = static_cast<float>(math_min(b.periodFrames, size - 2));
    float delay = pState->delay > 0 ? pState->delay : target;
    const float glide = 1 / (0.15f * b.sampleRate);
    for (int i = 0; i < b.frames; ++i) {
        const float level = b.levelAt(i);
        // Never faster than the tape itself, so that nothing plays backwards
        delay += math_clamp((target - delay) * glide, -0.8f, 0.8f);
        const int whole = static_cast<int>(delay);
        const float part = delay - whole;
        const int read0 = 2 * ringIndex(pState->writePos - whole, size);
        const int read1 = 2 * ringIndex(pState->writePos - whole - 1, size);
        const float dry = math_min(1.0f, 2 - 2 * level);
        const float wet = math_min(1.0f, 2 * level);
        const float feedback = 0.3f + 0.5f * level;
        for (int c = 0; c < 2; ++c) {
            float sound = pRing[read0 + c] + (pRing[read1 + c] - pRing[read0 + c]) * part;
            for (int stage = 0; stage < 2; ++stage) {
                const int n = 2 * stage + c;
                auto& line = pState->diffuser[n];
                int& pos = pState->diffuserPos[n];
                const float old = line[pos];
                const float put = sound - 0.6f * old;
                line[pos] = put;
                sound = old + 0.6f * put;
                if (++pos >= static_cast<int>(line.size())) {
                    pos = 0;
                }
            }
            const float in = b.pIn[2 * i + c];
            pRing[2 * pState->writePos + c] = SampleUtil::clampSample(
                    in * (1 - 0.5f * level) + sound * feedback);
            b.pOut[2 * i + c] = in * dry + sound * wet;
        }
        if (++pState->writePos >= size) {
            pState->writePos = 0;
        }
    }
    pState->delay = delay;
}

void Rx3FxEffectBase::processReverb(Rx3FxState* pState, const Block& b) {
    if (pState->reverbSampleRate != b.sampleRate) {
        pState->pReverb->setSamplerate(b.sampleRate);
        pState->reverbSampleRate = b.sampleRate;
    }
    const float amount = b.main / 100;
    pState->pReverb->processBuffer(b.pIn,
            pState->buffer.data(),
            b.frames * 2,
            1,
            0.2f + 0.8f * amount,
            0.4f - 0.3f * amount,
            1,
            1);
    const float gain = 0.7f + 0.6f * amount;
    for (int i = 0; i < b.frames; ++i) {
        const float level = b.levelAt(i);
        const float dry = math_min(1.0f, 2 - 2 * level);
        const float wet = math_min(1.0f, 2 * level) * gain;
        for (int c = 0; c < 2; ++c) {
            b.pOut[2 * i + c] = b.pIn[2 * i + c] * dry + pState->buffer[2 * i + c] * wet;
        }
    }
}

void Rx3FxEffectBase::processTrans(Rx3FxState* pState, const Block& b) {
    const float slew = 1 / (0.0015f * b.sampleRate);
    for (int i = 0; i < b.frames; ++i) {
        const float level = b.levelAt(i);
        // Up to the middle the cuts get deeper, then longer.
        const float depth = math_min(1.0f, 2 * level);
        const float open = 0.5f - 0.3f * math_max(0.0f, 2 * level - 1);
        const float target = b.phaseAt(pState->beats, i) < open ? 1.0f : 1 - depth;
        pState->gate += (target - pState->gate) * slew;
        b.pOut[2 * i] = b.pIn[2 * i] * pState->gate;
        b.pOut[2 * i + 1] = b.pIn[2 * i + 1] * pState->gate;
    }
}

void Rx3FxEffectBase::processFilter(Rx3FxState* pState, const Block& b) {
    for (int i = 0; i < b.frames; ++i) {
        const float level = b.levelAt(i);
        if (i % kFilterStep == 0) {
            const float closed = swing(b.phaseAt(pState->beats, i)) * level;
            const float frequency = 18000 * std::pow(150.0f / 18000, closed);
            for (auto& filter : pState->filter) {
                filter.set(frequency, 0.8f + 1.7f * level, b.sampleRate);
            }
        }
        const float wet = math_min(1.0f, 10 * level);
        for (int c = 0; c < 2; ++c) {
            const float in = b.pIn[2 * i + c];
            float low, band, high;
            pState->filter[c].process(in, &low, &band, &high);
            b.pOut[2 * i + c] = in + (low - in) * wet;
        }
    }
}

void Rx3FxEffectBase::processFlanger(Rx3FxState* pState, const Block& b) {
    const int size = pState->ringFrames;
    float* pRing = pState->ring.data();
    for (int i = 0; i < b.frames; ++i) {
        const float level = b.levelAt(i);
        const float seconds = 0.0005f + 0.0065f * swing(b.phaseAt(pState->beats, i));
        const float delay = seconds * b.sampleRate;
        const int whole = static_cast<int>(delay);
        const float part = delay - whole;
        const int read0 = 2 * ringIndex(pState->writePos - whole, size);
        const int read1 = 2 * ringIndex(pState->writePos - whole - 1, size);
        const float gain = 1 / (1 + 0.6f * level);
        for (int c = 0; c < 2; ++c) {
            const float in = b.pIn[2 * i + c];
            const float sound = pRing[read0 + c] +
                    (pRing[read1 + c] - pRing[read0 + c]) * part;
            pRing[2 * pState->writePos + c] =
                    SampleUtil::clampSample(in + sound * 0.6f * level);
            b.pOut[2 * i + c] = (in + sound * level) * gain;
        }
        if (++pState->writePos >= size) {
            pState->writePos = 0;
        }
    }
}

void Rx3FxEffectBase::processPhaser(Rx3FxState* pState, const Block& b) {
    float a = 0;
    for (int i = 0; i < b.frames; ++i) {
        const float level = b.levelAt(i);
        if (i % kFilterStep == 0) {
            const float frequency = 200 * std::pow(20.0f, swing(b.phaseAt(pState->beats, i)));
            const float t = std::tan(kPi * frequency / b.sampleRate);
            a = (t - 1) / (t + 1);
        }
        for (int c = 0; c < 2; ++c) {
            const float in = b.pIn[2 * i + c];
            float sound = in + pState->feedback[c] * 0.6f * level;
            for (float& memory : pState->allpass[c]) {
                const float out = a * sound + memory;
                memory = sound - a * out;
                sound = out;
            }
            pState->feedback[c] = SampleUtil::clampSample(sound);
            b.pOut[2 * i + c] = in + (sound - in) * 0.5f * level;
        }
    }
}

// Two read heads that take turns
void Rx3FxEffectBase::processPitch(Rx3FxState* pState, const Block& b) {
    const int size = pState->ringFrames;
    float* pRing = pState->ring.data();
    const float window = static_cast<float>(size - 8);
    for (int i = 0; i < b.frames; ++i) {
        // LEVEL goes from the original pitch to the chosen one.
        const float shift = b.main / 100 * b.levelAt(i);
        pState->shiftMix += ((std::fabs(shift) > 0.004f ? 1.0f : 0.0f) - pState->shiftMix) * 0.002f;
        pState->shiftPhase -= shift / window;
        pState->shiftPhase -= std::floor(pState->shiftPhase);
        float wet[2] = {0, 0};
        pRing[2 * pState->writePos] = b.pIn[2 * i];
        pRing[2 * pState->writePos + 1] = b.pIn[2 * i + 1];
        for (int head = 0; head < 2; ++head) {
            float phase = pState->shiftPhase + 0.5f * head;
            if (phase >= 1) {
                phase -= 1;
            }
            const float delay = phase * window;
            const int whole = static_cast<int>(delay);
            const float part = delay - whole;
            const int read0 = 2 * ringIndex(pState->writePos - whole, size);
            const int read1 = 2 * ringIndex(pState->writePos - whole - 1, size);
            // Close to a sine, and the two add up to one
            const float x = 1 - std::fabs(2 * phase - 1);
            const float gain = x * x * (3 - 2 * x);
            for (int c = 0; c < 2; ++c) {
                wet[c] += gain * (pRing[read0 + c] + (pRing[read1 + c] - pRing[read0 + c]) * part);
            }
        }
        if (++pState->writePos >= size) {
            pState->writePos = 0;
        }
        for (int c = 0; c < 2; ++c) {
            const float in = b.pIn[2 * i + c];
            b.pOut[2 * i + c] = in + (wet[c] - in) * pState->shiftMix;
        }
    }
}

void Rx3FxEffectBase::processRoll(Rx3FxState* pState, const Block& b) {
    const int size = pState->ringFrames;
    float* pRing = pState->ring.data();
    bool jumped = false;
    if (m_fx == Rx3Fx::SlipRoll && pState->length != 0 && pState->length != b.periodFrames &&
            std::abs(pState->length - b.periodFrames) > b.periodFrames / 20) {
        // Another length, not just a small change of tempo: take a new piece
        pState->recorded = 0;
        pState->position = 0;
        jumped = true;
    }
    pState->length = b.periodFrames;
    for (int i = 0; i < b.frames; ++i) {
        if (pState->recorded < size) {
            pRing[2 * pState->recorded] = b.pIn[2 * i];
            pRing[2 * pState->recorded + 1] = b.pIn[2 * i + 1];
            ++pState->recorded;
        }
        if (pState->position >= pState->length) {
            pState->position = pState->position % pState->length;
            jumped = true;
        }
        const float level = b.levelAt(i);
        for (int c = 0; c < 2; ++c) {
            const float in = b.pIn[2 * i + c];
            float sound = pRing[2 * pState->position + c];
            if (jumped) {
                pState->residual[c] = pState->last[c] - sound;
            }
            sound += pState->residual[c];
            pState->residual[c] *= 0.985f;
            pState->last[c] = sound;
            b.pOut[2 * i + c] = in + (sound - in) * level;
        }
        jumped = false;
        ++pState->position;
    }
}

void Rx3FxEffectBase::processVinylBrake(Rx3FxState* pState, const Block& b) {
    const int size = pState->ringFrames;
    float* pRing = pState->ring.data();
    for (int i = 0; i < b.frames; ++i) {
        const float level = b.levelAt(i);
        pRing[2 * pState->writePos] = b.pIn[2 * i];
        pRing[2 * pState->writePos + 1] = b.pIn[2 * i + 1];
        pState->braked = math_min(1.0, pState->braked + 1.0 / b.periodFrames);
        const double speed = 1 - pState->braked * level;
        pState->speedLag += 1 - speed;
        bool jumped = false;
        if (level < 0.01f && pState->speedLag > 0) {
            // LEVEL turned down: back to the track
            pState->speedLag = 0;
            jumped = true;
        } else if (pState->speedLag > size - 4) {
            // Only slowed down for so long that the memory is full
            pState->speedLag -= size / 2;
            jumped = true;
        }
        const int whole = static_cast<int>(pState->speedLag);
        const float part = static_cast<float>(pState->speedLag - whole);
        const int read0 = 2 * ringIndex(pState->writePos - whole, size);
        const int read1 = 2 * ringIndex(pState->writePos - whole - 1, size);
        const float gain = static_cast<float>(math_min(1.0, speed * 10));
        for (int c = 0; c < 2; ++c) {
            float sound = gain * (pRing[read0 + c] + (pRing[read1 + c] - pRing[read0 + c]) * part);
            if (jumped) {
                pState->residual[c] = pState->last[c] - sound;
            }
            sound += pState->residual[c];
            pState->residual[c] *= 0.985f;
            pState->last[c] = sound;
            b.pOut[2 * i + c] = sound;
        }
        if (++pState->writePos >= size) {
            pState->writePos = 0;
        }
    }
}

// Sound Color FX: b.main is the COLOR knob, -1 to 1 with nothing at 0, and
// b.second the PARAMETER knob.

void Rx3FxEffectBase::processSpace(Rx3FxState* pState, const Block& b) {
    if (pState->reverbSampleRate != b.sampleRate) {
        pState->pReverb->setSamplerate(b.sampleRate);
        pState->reverbSampleRate = b.sampleRate;
    }
    const float amount = std::fabs(b.main);
    const float send = amount < kColorDeadZone ? 0 : amount;
    const bool left = b.main < 0;
    for (auto& filter : pState->filter) {
        filter.set(left ? 500.0f : 1800.0f, 0.7f, b.sampleRate);
    }
    for (int i = 0; i < b.frames; ++i) {
        for (int c = 0; c < 2; ++c) {
            float low, band, high;
            pState->filter[c].process(b.pIn[2 * i + c], &low, &band, &high);
            pState->buffer[2 * i + c] = left ? high : low;
        }
    }
    pState->pReverb->processBuffer(pState->buffer.data(),
            b.pOut,
            b.frames * 2,
            1,
            0.25f + 0.75f * b.second,
            0.2f,
            send,
            pState->reverbSend);
    pState->reverbSend = send;
    for (int i = 0; i < b.frames * 2; ++i) {
        b.pOut[i] = b.pIn[i] + 1.2f * b.pOut[i];
    }
}

void Rx3FxEffectBase::processDubEcho(Rx3FxState* pState, const Block& b) {
    const int size = pState->ringFrames;
    float* pRing = pState->ring.data();
    // Half a beat, or shorter when that is too long
    double beats = 0.5;
    while (beats / b.beatsPerFrame > size - 1) {
        beats /= 2;
    }
    const int delay = static_cast<int>(beats / b.beatsPerFrame);
    const int oldDelay = pState->delay > 0 ? static_cast<int>(pState->delay) : delay;
    const float amount = std::fabs(b.main);
    const float target = amount < kColorDeadZone ? 0 : amount;
    const bool left = b.main < 0;
    for (auto& filter : pState->filter) {
        filter.set(left ? 900.0f : 3000.0f, 0.7f, b.sampleRate);
    }
    const float feedback = 0.3f + 0.6f * b.second;
    const float step = (target - pState->reverbSend) / b.frames;
    for (int i = 0; i < b.frames; ++i) {
        const float send = pState->reverbSend + step * i;
        const float mix = static_cast<float>(i) / b.frames;
        const int read = 2 * ringIndex(pState->writePos - delay, size);
        const int old = 2 * ringIndex(pState->writePos - oldDelay, size);
        for (int c = 0; c < 2; ++c) {
            const float in = b.pIn[2 * i + c];
            float low, band, high;
            pState->filter[c].process(in, &low, &band, &high);
            const float sound = pRing[old + c] + (pRing[read + c] - pRing[old + c]) * mix;
            pRing[2 * pState->writePos + c] = SampleUtil::clampSample(
                    (left ? band : high) * send + sound * feedback);
            b.pOut[2 * i + c] = in + sound;
        }
        if (++pState->writePos >= size) {
            pState->writePos = 0;
        }
    }
    pState->reverbSend = target;
    pState->delay = static_cast<float>(delay);
}

void Rx3FxEffectBase::processSweep(Rx3FxState* pState, const Block& b) {
    const float amount = std::fabs(b.main);
    const bool gate = b.main < -kColorDeadZone;
    const bool filter = b.main > kColorDeadZone;
    // The gate lets through what is louder than this.
    const float threshold = 0.9f * amount * amount;
    const float attack = 1 / (0.001f * b.sampleRate);
    const float release = 1 / (0.04f * b.sampleRate);
    for (auto& f : pState->filter) {
        f.set(1000, 0.3f * std::pow(20.0f, amount), b.sampleRate);
    }
    const float strength = 0.5f + 0.5f * b.second;
    for (int i = 0; i < b.frames; ++i) {
        const float peak = math_max(std::fabs(b.pIn[2 * i]), std::fabs(b.pIn[2 * i + 1]));
        pState->envelope += (peak - pState->envelope) *
                (peak > pState->envelope ? attack : release);
        const float open = !gate || pState->envelope > threshold ? 1.0f : 1 - strength;
        pState->gate += (open - pState->gate) * (open > pState->gate ? attack : release);
        const float wetTarget = filter ? math_min(1.0f, 4 * amount) * strength : 0;
        pState->shiftMix += (wetTarget - pState->shiftMix) * 0.002f;
        for (int c = 0; c < 2; ++c) {
            const float in = b.pIn[2 * i + c];
            float low, band, high;
            pState->filter[c].process(in, &low, &band, &high);
            b.pOut[2 * i + c] = (in + (band - in) * pState->shiftMix) * pState->gate;
        }
    }
}

void Rx3FxEffectBase::processNoise(Rx3FxState* pState, const Block& b) {
    const float amount = std::fabs(b.main);
    const bool left = b.main < 0;
    const float frequency = left ? 16000 * std::pow(200.0f / 16000, amount)
                                 : 100 * std::pow(80.0f, amount);
    for (auto& filter : pState->filter) {
        filter.set(frequency, 1.5f, b.sampleRate);
    }
    const float target = amount < kColorDeadZone ? 0 : 0.5f * b.second * math_min(1.0f, 4 * amount);
    for (int i = 0; i < b.frames; ++i) {
        pState->envelope += (target - pState->envelope) * 0.002f;
        for (int c = 0; c < 2; ++c) {
            pState->noise = pState->noise * 1664525u + 1013904223u;
            const float noise = static_cast<float>(static_cast<int>(pState->noise)) / 2147483648.0f;
            float low, band, high;
            pState->filter[c].process(noise, &low, &band, &high);
            b.pOut[2 * i + c] = b.pIn[2 * i + c] + (left ? low : high) * pState->envelope;
        }
    }
}

void Rx3FxEffectBase::processCrush(Rx3FxState* pState, const Block& b) {
    const float amount = std::fabs(b.main);
    const bool right = b.main > 0;
    // Fewer steps, fewer samples and more drive
    const float steps = std::pow(2.0f, 11 - 8 * amount);
    const int hold = 1 + static_cast<int>(amount * 11 * b.sampleRate / 44100);
    const float drive = 1 + 3 * amount;
    const float gain = 1 / (1 + 0.8f * amount);
    for (auto& filter : pState->filter) {
        filter.set(right ? 30 * std::pow(60.0f, amount) : 30.0f, 0.7f, b.sampleRate);
    }
    const float target = amount < kColorDeadZone
            ? 0
            : math_min(1.0f, 4 * amount) * (0.3f + 0.7f * b.second);
    for (int i = 0; i < b.frames; ++i) {
        pState->shiftMix += (target - pState->shiftMix) * 0.002f;
        const bool sample = --pState->holdCount <= 0;
        if (sample) {
            pState->holdCount = hold;
        }
        for (int c = 0; c < 2; ++c) {
            const float in = b.pIn[2 * i + c];
            if (sample) {
                const float driven = in * drive;
                const float shaped = driven / (1 + std::fabs(driven) * 0.5f);
                pState->held[c] = std::round(shaped * steps) / steps;
            }
            float low, band, high;
            pState->filter[c].process(pState->held[c], &low, &band, &high);
            const float wet = (right ? high : pState->held[c]) * gain;
            b.pOut[2 * i + c] = in + (wet - in) * pState->shiftMix;
        }
    }
}
