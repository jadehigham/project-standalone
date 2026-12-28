#pragma once

#include "preferences/configobject.h"
#include "preferences/usersettings.h"

// Bite DJ: whether the decks start with key lock and quantize on (General
// settings tab). The deck buttons themselves are never saved (see
// isSessionOnlyConfigKey), so these two are what a deck starts from. One
// setting for all decks, read once when a deck is built: a change applies from
// the next start and leaves the running decks alone. Samplers and the preview
// deck keep their fixed defaults.
inline const ConfigKey kStartKeylockConfigKey =
        ConfigKey(QStringLiteral("[BiteDJ]"), QStringLiteral("start_keylock"));
inline const ConfigKey kStartQuantizeConfigKey =
        ConfigKey(QStringLiteral("[BiteDJ]"), QStringLiteral("start_quantize"));
constexpr bool kStartKeylockDefault = true;
constexpr bool kStartQuantizeDefault = true;

inline bool isDeckGroup(const QString& group) {
    return group.startsWith(QLatin1String("[Channel"));
}

inline bool deckStartsWithKeylock(const QString& group, const UserSettingsPointer& pConfig) {
    return isDeckGroup(group) &&
            pConfig->getValue(kStartKeylockConfigKey, kStartKeylockDefault);
}

inline bool deckStartsWithQuantize(const QString& group, const UserSettingsPointer& pConfig) {
    return !isDeckGroup(group) ||
            pConfig->getValue(kStartQuantizeConfigKey, kStartQuantizeDefault);
}
