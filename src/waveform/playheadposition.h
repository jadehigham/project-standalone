#pragma once

#include <cmath>

/// The three places for the play marker that [Waveform],playhead_position
/// offers: 0 left, 1 middle, 2 right. They are stored as the fraction of the
/// waveform's width in [Waveform],PlayMarkerPosition.
namespace mixxx {
namespace playheadposition {

constexpr double kLeft = 0.237;
constexpr double kMiddle = 0.5;
constexpr double kRight = 1.0 - kLeft;

/// Anything that is not one of the three choices is the middle.
inline double fractionFromChoice(double choice) {
    if (choice == 0.0) {
        return kLeft;
    }
    return choice == 2.0 ? kRight : kMiddle;
}

/// The closest choice, so that a position set elsewhere still lights a button.
inline int choiceFromFraction(double fraction) {
    if (fraction < (kLeft + kMiddle) / 2) {
        return 0;
    }
    return fraction > (kMiddle + kRight) / 2 ? 2 : 1;
}

} // namespace playheadposition
} // namespace mixxx
