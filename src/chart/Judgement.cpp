#include "Judgement.hpp"

#include <algorithm>
#include <cstdlib>

namespace gdrhythm {

namespace {
std::uint64_t distance(std::uint64_t a, std::uint64_t b) {
    return a > b ? a - b : b - a;
}

Judgement classify(std::uint64_t delta, JudgementWindows const& w) {
    if (delta <= w.perfectUs) return Judgement::Perfect;
    if (delta <= w.greatUs) return Judgement::Great;
    if (delta <= w.goodUs) return Judgement::Good;
    if (delta <= w.badUs) return Judgement::Bad;
    return Judgement::None;
}
}

JudgementEngine::JudgementEngine(std::size_t noteCount) {
    reset(noteCount);
}

void JudgementEngine::reset(std::size_t noteCount) {
    m_judged.assign(noteCount, false);
}

JudgementResult JudgementEngine::press(
    Chart const& chart,
    std::uint64_t inputTimeUs,
    JudgementWindows const& windows
) {
    if (m_judged.size() != chart.notes.size()) {
        reset(chart.notes.size());
    }

    std::size_t bestIndex = chart.notes.size();
    std::uint64_t bestDistance = windows.badUs + 1;

    for (std::size_t i = 0; i < chart.notes.size(); ++i) {
        if (m_judged[i]) continue;
        auto const delta = distance(chart.notes[i].timestampUs, inputTimeUs);
        if (delta <= windows.badUs && delta < bestDistance) {
            bestDistance = delta;
            bestIndex = i;
        }
    }

    if (bestIndex == chart.notes.size()) {
        return {};
    }

    m_judged[bestIndex] = true;
    auto const noteTime = chart.notes[bestIndex].timestampUs;
    auto const offset = static_cast<std::int64_t>(inputTimeUs) -
                        static_cast<std::int64_t>(noteTime);

    return {
        .judgement = classify(bestDistance, windows),
        .noteIndex = bestIndex,
        .offsetUs = offset
    };
}

std::vector<std::size_t> JudgementEngine::collectMisses(
    Chart const& chart,
    std::uint64_t currentTimeUs,
    JudgementWindows const& windows
) {
    if (m_judged.size() != chart.notes.size()) {
        reset(chart.notes.size());
    }

    std::vector<std::size_t> misses;
    for (std::size_t i = 0; i < chart.notes.size(); ++i) {
        if (!m_judged[i] &&
            currentTimeUs > chart.notes[i].timestampUs &&
            currentTimeUs - chart.notes[i].timestampUs > windows.badUs) {
            m_judged[i] = true;
            misses.push_back(i);
        }
    }
    return misses;
}

bool JudgementEngine::isJudged(std::size_t index) const {
    return index < m_judged.size() && m_judged[index];
}

} // namespace gdrhythm
