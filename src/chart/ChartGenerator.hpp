#pragma once

#include "Chart.hpp"

namespace gdrhythm {

/// Converts normalized replay events into a one-lane chart.
///
/// Every press event for the selected player becomes one note.
/// Releases are ignored. Notes with identical or very close timestamps
/// remain separate; no snapping, merging, or debounce is performed.
class ChartGenerator {
public:
    [[nodiscard]] static Chart generate(
        std::vector<ReplayEvent> const& events,
        ChartOptions const& options = {}
    );
};

} // namespace gdrhythm
