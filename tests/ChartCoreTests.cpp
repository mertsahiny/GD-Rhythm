#include "../src/chart/ChartGenerator.hpp"
#include "../src/chart/Judgement.hpp"
#include "../src/macro/MsgPack.hpp"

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

    // A small MessagePack replay-like map: framerate plus one input.
    std::vector<std::uint8_t> packed{
        0x82,
        0xa9, 'f','r','a','m','e','r','a','t','e', 0xcc, 240,
        0xa6, 'i','n','p','u','t','s', 0x91, 0x84,
        0xa5, 'f','r','a','m','e', 0x01,
        0xa6, 'b','u','t','t','o','n', 0x01,
        0xa7, 'p','l','a','y','e','r','2', 0xc2,
        0xa4, 'd','o','w','n', 0xc3
    };
    msgpack::Value root;
    msgpack::Reader reader(packed);
    assert(reader.parse(root));
    assert(root.type == msgpack::Value::Type::Map);
    assert(root.get("framerate")->asUnsigned() == 240);
    auto inputs = root.get("inputs");
    assert(inputs && inputs->type == msgpack::Value::Type::Array);
    assert(inputs->array.size() == 1);
    assert(inputs->array[0].get("down")->asBool());

    return 0;
}
