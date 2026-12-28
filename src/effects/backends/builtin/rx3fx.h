#pragma once

#include <QList>
#include <QMap>
#include <QString>
#include <array>
#include <memory>
#include <vector>

#include "effects/backends/effectprocessor.h"
#include "engine/engine.h"
#include "util/class.h"

class MixxxPlateX2;

/// The effects of the player that the RX3 skin follows: its 14 Beat FX in the
/// order of its selector, and its Sound Color FX. Names, beat ranges and what
/// the knobs do follow the manual of that player. The sound is our own.
/// FILTER, the sixth Sound Color FX, is CFXFilterEffect.
enum class Rx3Fx {
    Delay,
    Echo,
    PingPong,
    Spiral,
    Reverb,
    Trans,
    Filter,
    Flanger,
    Phaser,
    Pitch,
    SlipRoll,
    Roll,
    VinylBrake,
    Helix,
    ColorSpace,
    ColorDubEcho,
    ColorSweep,
    ColorNoise,
    ColorCrush,
};

namespace rx3fx {

/// Ids of the Beat FX in the order of the selector.
QList<QString> beatFxIds();
QString id(Rx3Fx fx);
EffectManifestPointer manifest(Rx3Fx fx);

/// State variable filter, stable while its frequency moves.
struct Svf {
    void set(float frequency, float q, float sampleRate);
    void process(float in, float* pLow, float* pBand, float* pHigh) {
        const float v3 = in - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1;
        ic2 = 2 * v2 - ic2;
        *pLow = v2;
        // 0 dB at the centre whatever the Q
        *pBand = k * v1;
        *pHigh = in - k * v1 - v2;
    }
    void reset() {
        ic1 = ic2 = 0;
    }
    float a1 = 0, a2 = 0, a3 = 0, k = 1;
    float ic1 = 0, ic2 = 0;
};

} // namespace rx3fx

class Rx3FxState : public EffectState {
  public:
    explicit Rx3FxState(const mixxx::EngineParameters& engineParameters);
    ~Rx3FxState() override;

    /// Takes the memory that the effect needs, not in the audio thread.
    void prepare(Rx3Fx fx, double sampleRate);

    void clear();

    // Recorded or delayed sound, interleaved stereo.
    std::vector<float> ring;
    int ringFrames = 0;
    int writePos = 0;

    // Beats since the effect was switched on, in step with the beat grid.
    double beats = 0;
    bool running = false;

    float level = 0;
    float delay = 0;
    // For the jump at a loop point or a new length: what is left of the
    // difference to the sound before it.
    float last[2] = {0, 0};
    float residual[2] = {0, 0};

    // Loops: frames recorded, position and length
    int recorded = 0;
    int position = 0;
    int length = 0;

    double speedLag = 0;
    double braked = 0;
    float gate = 1;
    float envelope = 0;
    float shiftPhase = 0;
    float shiftMix = 0;
    float feedback[2] = {0, 0};
    std::array<std::array<float, 6>, 2> allpass{};
    std::array<std::vector<float>, 4> diffuser;
    std::array<int, 4> diffuserPos{};
    rx3fx::Svf filter[2];
    std::vector<float> buffer;
    std::unique_ptr<MixxxPlateX2> pReverb;
    float reverbSampleRate = 0;
    float reverbSend = 0;
    float held[2] = {0, 0};
    int holdCount = 0;
    unsigned int noise = 0x1234567;
};

class Rx3FxEffectBase : public EffectProcessorImpl<Rx3FxState> {
  public:
    explicit Rx3FxEffectBase(Rx3Fx fx)
            : m_fx(fx) {
    }
    ~Rx3FxEffectBase() override = default;

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(
            Rx3FxState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  protected:
    Rx3FxState* createSpecificState(
            const mixxx::EngineParameters& engineParameters) override {
        auto* pState = new Rx3FxState(engineParameters);
        pState->prepare(m_fx, engineParameters.sampleRate());
        return pState;
    }

  private:
    struct Block;
    void processDelays(Rx3FxState* pState, const Block& b);
    void processSpiral(Rx3FxState* pState, const Block& b);
    void processReverb(Rx3FxState* pState, const Block& b);
    void processTrans(Rx3FxState* pState, const Block& b);
    void processFilter(Rx3FxState* pState, const Block& b);
    void processFlanger(Rx3FxState* pState, const Block& b);
    void processPhaser(Rx3FxState* pState, const Block& b);
    void processPitch(Rx3FxState* pState, const Block& b);
    void processRoll(Rx3FxState* pState, const Block& b);
    void processVinylBrake(Rx3FxState* pState, const Block& b);
    void processSpace(Rx3FxState* pState, const Block& b);
    void processDubEcho(Rx3FxState* pState, const Block& b);
    void processSweep(Rx3FxState* pState, const Block& b);
    void processNoise(Rx3FxState* pState, const Block& b);
    void processCrush(Rx3FxState* pState, const Block& b);

    const Rx3Fx m_fx;
    // Beat FX: the length in beats, the reverb level or the pitch.
    // Sound Color FX: the COLOR knob, and the PARAMETER knob.
    EngineEffectParameterPointer m_pMain;
    EngineEffectParameterPointer m_pSecond;

    DISALLOW_COPY_AND_ASSIGN(Rx3FxEffectBase);
};

template<Rx3Fx fx>
class Rx3FxEffect final : public Rx3FxEffectBase {
  public:
    Rx3FxEffect()
            : Rx3FxEffectBase(fx) {
    }
    static QString getId() {
        return rx3fx::id(fx);
    }
    static EffectManifestPointer getManifest() {
        return rx3fx::manifest(fx);
    }
};
