#pragma once

#include "util/math.h"

/// Strength of the end of track warning, from 0 (start) to 1 (full).
/// It grows over the first part of the warning time and then stays at full, so
/// that the flash is soon noticeable, whatever length was chosen.
inline double endOfTrackIntensity(
        double remainingSeconds, double warningTimeSeconds) {
    constexpr double kRampPortion = 0.15;
    if (warningTimeSeconds <= 0.0) {
        return 1.0;
    }
    const double elapsedPortion =
            (warningTimeSeconds - remainingSeconds) / warningTimeSeconds;
    return math_clamp(elapsedPortion / kRampPortion, 0.0, 1.0);
}
