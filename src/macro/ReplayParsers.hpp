#pragma once

#include "../chart/Chart.hpp"
#include <Geode/Geode.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace gdrhythm {

struct ReplayMetadata {
    double framerate = 240.0;
    std::uint64_t durationFrames = 0;
    bool platformer = false;
    std::string levelName;
};

struct ParsedReplay {
    ReplayMetadata metadata;
    std::vector<ReplayEvent> events;
};

class GDR2Parser {
public:
    [[nodiscard]] static geode::Result<ParsedReplay> parse(
        std::vector<std::uint8_t> const& bytes
    );
};

class GDRLegacyParser {
public:
    /// Accepts the legacy GDR JSON representation. Binary MessagePack is
    /// detected and rejected with a clear error rather than mis-decoded.
    [[nodiscard]] static geode::Result<ParsedReplay> parse(
        std::vector<std::uint8_t> const& bytes
    );
};

} // namespace gdrhythm
