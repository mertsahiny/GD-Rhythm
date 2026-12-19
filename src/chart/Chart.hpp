#pragma once

#include <cstdint>
#include <vector>

namespace gdrhythm {

/// A normalized input event produced by a replay-format parser.
/// Timestamps are absolute microseconds from the beginning of the replay.
struct ReplayEvent {
    std::uint64_t timestampUs = 0;
    std::uint8_t player = 1;
    bool isPress = false;
};

/// A single tap note in the one-lane chart.
struct ChartNote {
    std::uint64_t timestampUs = 0;
};

struct ChartOptions {
    /// Geometry Dash player number whose presses should become notes.
    std::uint8_t player = 1;
};

struct Chart {
    std::vector<ChartNote> notes;
};

} // namespace gdrhythm
