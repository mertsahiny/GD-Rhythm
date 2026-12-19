#pragma once

#include "Chart.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace gdrhythm {

enum class Judgement {
    Perfect,
    Great,
    Good,
    Bad,
    Miss,
    None
};

struct JudgementWindows {
    std::uint64_t perfectUs = 22'000;
    std::uint64_t greatUs = 45'000;
    std::uint64_t goodUs = 90'000;
    std::uint64_t badUs = 135'000;
};

struct JudgementResult {
    Judgement judgement = Judgement::None;
    std::size_t noteIndex = 0;
    std::int64_t offsetUs = 0;
};

/// Tracks which chart notes have been hit and assigns the closest eligible note.
class JudgementEngine {
public:
    explicit JudgementEngine(std::size_t noteCount = 0);

    void reset(std::size_t noteCount);
    [[nodiscard]] JudgementResult press(
        Chart const& chart,
        std::uint64_t inputTimeUs,
        JudgementWindows const& windows = {}
    );

    /// Marks notes that have passed the Bad window as misses.
    [[nodiscard]] std::vector<std::size_t> collectMisses(
        Chart const& chart,
        std::uint64_t currentTimeUs,
        JudgementWindows const& windows = {}
    );

    [[nodiscard]] bool isJudged(std::size_t index) const;

private:
    std::vector<bool> m_judged;
};

} // namespace gdrhythm
