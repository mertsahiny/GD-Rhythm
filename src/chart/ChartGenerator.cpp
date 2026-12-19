#include "ChartGenerator.hpp"

#include <algorithm>

namespace gdrhythm {

Chart ChartGenerator::generate(
    std::vector<ReplayEvent> const& events,
    ChartOptions const& options
) {
    Chart chart;
    chart.notes.reserve(events.size());

    for (auto const& event : events) {
        if (event.player != options.player || !event.isPress) {
            continue;
        }

        chart.notes.push_back(ChartNote{
            .timestampUs = event.timestampUs
        });
    }

    // Replay files should already be chronological, but sorting here makes
    // the chart generator robust to parsers that emit events out of order.
    // stable_sort preserves the original order of events with equal times.
    std::stable_sort(
        chart.notes.begin(),
        chart.notes.end(),
        [](ChartNote const& lhs, ChartNote const& rhs) {
            return lhs.timestampUs < rhs.timestampUs;
        }
    );

    return chart;
}

} // namespace gdrhythm
