#include "../src/chart/ChartGenerator.hpp"
#include "../src/chart/Judgement.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

int main() {
    using namespace gdrhythm;

    std::vector<ReplayEvent> events{
        {100'000, 1, true},
        {100'000, 1, true}, // Equal timestamps must remain separate notes.
        {150'000, 1, false},
        {200'000, 2, true},
        {300'000, 1, true}
    };

    auto chart = ChartGenerator::generate(events);
    assert(chart.notes.size() == 3);
    assert(chart.notes[0].timestampUs == 100'000);
    assert(chart.notes[1].timestampUs == 100'000);
    assert(chart.notes[2].timestampUs == 300'000);

    JudgementEngine engine(chart.notes.size());

    auto first = engine.press(chart, 101'000);
    assert(first.judgement == Judgement::Perfect);
    assert(first.noteIndex == 0);
    assert(first.offsetUs == 1'000);

    auto second = engine.press(chart, 100'000);
    assert(second.judgement == Judgement::Perfect);
    assert(second.noteIndex == 1);

    auto misses = engine.collectMisses(chart, 500'000);
    assert(misses.size() == 1);
    assert(misses[0] == 2);
    assert(engine.isJudged(2));

    auto noNote = engine.press(chart, 600'000);
    assert(noNote.judgement == Judgement::None);

    return 0;
}
