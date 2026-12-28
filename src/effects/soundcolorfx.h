#pragma once

#include <memory>

#include "effects/defs.h"
#include "preferences/usersettings.h"

class ControlObject;
class ControlPotmeter;
class EffectsManager;

/// The Sound Color FX buttons of the RX3 skin. One effect at a time, on the
/// COLOR (CFX) knob of every deck, and one PARAMETER for all of them.
///
///   [BiteDJ],color_fx            0 off, then SPACE, DUB ECHO, SWEEP, NOISE,
///                                CRUSH, FILTER
///   [BiteDJ],color_fx_parameter  0 to 1
///
/// Both are kept in mixxx.cfg.
class SoundColorFx {
  public:
    SoundColorFx(EffectsManager* pEffectsManager, UserSettingsPointer pConfig);
    ~SoundColorFx();

    /// Puts the saved choice on a deck that was just set up.
    void restore(const QuickEffectChainPointer& pChain);

  private:
    void load(const QuickEffectChainPointer& pChain);
    void applyParameter(const QuickEffectChainPointer& pChain);

    EffectsManager* m_pEffectsManager;
    UserSettingsPointer m_pConfig;
    std::unique_ptr<ControlObject> m_pSelect;
    std::unique_ptr<ControlPotmeter> m_pParameter;
};
