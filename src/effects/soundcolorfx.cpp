#include "effects/soundcolorfx.h"

#include "control/controlobject.h"
#include "control/controlpotmeter.h"
#include "control/controlproxy.h"
#include "effects/backends/builtin/cfxfiltereffect.h"
#include "effects/backends/builtin/rx3fx.h"
#include "effects/backends/effectsbackendmanager.h"
#include "effects/chains/quickeffectchain.h"
#include "effects/effectslot.h"
#include "effects/effectsmanager.h"
#include "effects/presets/effectchainpreset.h"

namespace {
const ConfigKey kSelectKey(QStringLiteral("[BiteDJ]"), QStringLiteral("color_fx"));
const ConfigKey kParameterKey(
        QStringLiteral("[BiteDJ]"), QStringLiteral("color_fx_parameter"));
// Without a choice the decks have the filter that they always had.
constexpr int kFilter = 6;

QString effectId(int selected) {
    switch (selected) {
    case 1:
        return rx3fx::id(Rx3Fx::ColorSpace);
    case 2:
        return rx3fx::id(Rx3Fx::ColorDubEcho);
    case 3:
        return rx3fx::id(Rx3Fx::ColorSweep);
    case 4:
        return rx3fx::id(Rx3Fx::ColorNoise);
    case 5:
        return rx3fx::id(Rx3Fx::ColorCrush);
    case kFilter:
        return CFXFilterEffect::getId();
    default:
        return QString();
    }
}
} // namespace

SoundColorFx::SoundColorFx(EffectsManager* pEffectsManager, UserSettingsPointer pConfig)
        : m_pEffectsManager(pEffectsManager),
          m_pConfig(pConfig),
          m_pSelect(std::make_unique<ControlObject>(kSelectKey)),
          m_pParameter(std::make_unique<ControlPotmeter>(kParameterKey)) {
    m_pSelect->set(m_pConfig->getValue(kSelectKey, kFilter));
    m_pParameter->setDefaultValue(0.5);
    m_pParameter->set(m_pConfig->getValue(kParameterKey, 0.5));
    QObject::connect(m_pSelect.get(),
            &ControlObject::valueChanged,
            m_pSelect.get(),
            [this](double value) {
                m_pConfig->setValue(kSelectKey, static_cast<int>(value));
                for (const auto& pChain : m_pEffectsManager->quickEffectChains()) {
                    load(pChain);
                }
            });
    QObject::connect(m_pParameter.get(),
            &ControlObject::valueChanged,
            m_pParameter.get(),
            [this](double value) {
                m_pConfig->setValue(kParameterKey, value);
                for (const auto& pChain : m_pEffectsManager->quickEffectChains()) {
                    applyParameter(pChain);
                }
            });
}

SoundColorFx::~SoundColorFx() = default;

void SoundColorFx::restore(const QuickEffectChainPointer& pChain) {
    if (m_pConfig->exists(kSelectKey) || m_pConfig->exists(kParameterKey)) {
        load(pChain);
    }
}

void SoundColorFx::load(const QuickEffectChainPointer& pChain) {
    if (!pChain) {
        return;
    }
    const EffectManifestPointer pManifest =
            m_pEffectsManager->getBackendManager()->getManifest(
                    effectId(static_cast<int>(m_pSelect->get())),
                    EffectBackendType::BuiltIn);
    // The knob on the deck stays where it is.
    const double knob = pChain->getSuperParameter();
    pChain->loadChainPreset(pManifest ? EffectChainPresetPointer::create(pManifest)
                                      : EffectChainPresetPointer::create());
    pChain->setSuperParameter(knob, true);
    applyParameter(pChain);
}

void SoundColorFx::applyParameter(const QuickEffectChainPointer& pChain) {
    const auto pSlot = pChain ? pChain->getEffectSlot(0) : nullptr;
    if (!pSlot || !pSlot->isLoaded()) {
        return;
    }
    // The second parameter of all of them: PARAMETER, or the filter's resonance
    ControlProxy parameter(ConfigKey(pSlot->getGroup(), QStringLiteral("parameter2")));
    parameter.setParameter(m_pParameter->get());
}
