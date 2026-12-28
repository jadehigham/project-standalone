#pragma once

#include <cmath>
#include <optional>

#include "audio/frame.h"
#include "audio/types.h"
#include "track/beats.h"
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

/// Brightness of the end of track flash, from 0 to 1, for a flash that lights
/// up on the beats of the track and fades until the next one. `position` is
/// where the playhead is and `rateRatio` how fast the track is played.
///
/// Above 180 beats per minute it lights up on every other beat only: more than
/// three red flashes per second can trigger seizures (WCAG 2.3.1).
///
/// Returns nothing if there are no beats to follow.
inline std::optional<double> endOfTrackBeatFlash(const mixxx::BeatsPointer& pBeats,
        mixxx::audio::FramePos position,
        mixxx::audio::SampleRate sampleRate,
        double rateRatio) {
    constexpr double kMaxFlashesPerSecond = 3.0;
    if (!pBeats || !position.isValid() || !sampleRate.isValid()) {
        return std::nullopt;
    }
    // First beat at or after the position, moved back to the last beat at or
    // before it.
    auto it = pBeats->iteratorFrom(position);
    if (it == pBeats->cbegin() || it == pBeats->cend()) {
        return std::nullopt;
    }
    if (*it > position) {
        --it;
    }
    const double beatLengthFrames = it.beatLengthFrames();
    if (!(beatLengthFrames > 0.0)) {
        return std::nullopt;
    }
    const double phase = math_clamp((position - *it) / beatLengthFrames, 0.0, 1.0);

    // The small margin keeps a track of exactly 180 BPM on every beat.
    const double beatsPerSecond =
            sampleRate.toDouble() * std::abs(rateRatio) / beatLengthFrames;
    int stride = 1;
    while (stride < 16 && beatsPerSecond / stride > kMaxFlashesPerSecond + 0.001) {
        stride *= 2;
    }
    int beatInStride = 0;
    if (stride > 1) {
        // Counted from the downbeat, so that the flash is on beats 1 and 3.
        const int beatIndex =
                it - pBeats->iteratorFrom(pBeats->downbeatAnchorAt(position));
        beatInStride = ((beatIndex % stride) + stride) % stride;
    }
    return 1.0 - (beatInStride + phase) / stride;
}
