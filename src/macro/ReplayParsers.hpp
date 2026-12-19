#pragma once

#include "../chart/Chart.hpp"

#include <Geode/Geode.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace gdrhythm {

struct ReplayMetadata {
    std::uint64_t durationFrames = 0;
    double framerate = 240.0;
    bool platformer = false;
    std::string levelName;
};

struct ParsedReplay {
    ReplayMetadata metadata;
    std::vector<ReplayEvent> events;
};

class GDRLegacyParser {
public:
    static geode::Result<ParsedReplay> parse(
        std::vector<std::uint8_t> const& bytes
    );
};

class GDR2Parser {
public:
    static geode::Result<ParsedReplay> parse(
        std::vector<std::uint8_t> const& bytes
    );
};

} // namespace gdrhythm
