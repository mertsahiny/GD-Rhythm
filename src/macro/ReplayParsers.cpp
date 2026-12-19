#include "ReplayParsers.hpp"
#include "MsgPack.hpp"

#include <matjson.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <string_view>

namespace gdrhythm {
namespace {

class Reader {
public:
    explicit Reader(std::vector<std::uint8_t> const& data) : m_data(data) {}

    bool readByte(std::uint8_t& out) {
        if (m_pos >= m_data.size()) return false;
        out = m_data[m_pos++];
        return true;
    }

    bool readVarint(std::uint64_t& out) {
        out = 0;
        unsigned shift = 0;
        while (shift < 64) {
            std::uint8_t byte;
            if (!readByte(byte)) return false;
            if (shift == 63 && (byte & 0x7e)) return false;
            out |= static_cast<std::uint64_t>(byte & 0x7f) << shift;
            if (!(byte & 0x80)) return true;
            shift += 7;
        }
        return false;
    }

    bool readCString(std::string& out) {
        out.clear();
        while (m_pos < m_data.size()) {
            auto c = m_data[m_pos++];
            if (c == 0) return true;
            out.push_back(static_cast<char>(c));
        }
        return false;
    }

    bool skip(std::uint64_t count) {
        if (count > m_data.size() - m_pos) return false;
        m_pos += static_cast<std::size_t>(count);
        return true;
    }

    bool good() const { return m_pos <= m_data.size(); }

private:
    std::vector<std::uint8_t> const& m_data;
    std::size_t m_pos = 0;
};

bool readBool(Reader& r, bool& out) {
    std::uint8_t value;
    if (!r.readByte(value) || value > 1) return false;
    out = value != 0;
    return true;
}

std::uint64_t framesToUs(std::uint64_t frame, double fps) {
    return static_cast<std::uint64_t>(
        std::llround(static_cast<long double>(frame) * 1'000'000.0L / fps)
    );
}

} // namespace

geode::Result<ParsedReplay> GDR2Parser::parse(
    std::vector<std::uint8_t> const& bytes
) {
    Reader r(bytes);
    std::uint8_t magic[3]{};
    for (auto& b : magic) {
        if (!r.readByte(b)) return geode::Err("Truncated GDR2 header.");
    }
    if (magic[0] != 'G' || magic[1] != 'D' || magic[2] != 'R') {
        return geode::Err("Not a GDR2 file: missing GDR magic.");
    }

    std::uint64_t version = 0;
    std::string inputTag;
    if (!r.readVarint(version) || version != 1 || !r.readCString(inputTag)) {
        return geode::Err("Unsupported or invalid GDR2 header version.");
    }

    ParsedReplay replay;
    std::string author, description, botName;
    std::uint64_t value = 0;

    if (!r.readCString(author) || !r.readCString(description) ||
        !r.readVarint(replay.metadata.durationFrames) ||
        !r.readVarint(value)) {
        return geode::Err("Truncated GDR2 metadata.");
    }

    // Game version was read above; the next field is the replay frame rate.
    if (!r.readVarint(value)) {
        return geode::Err("Truncated GDR2 metadata.");
    }
    replay.metadata.framerate = static_cast<double>(value);
    if (replay.metadata.framerate <= 0.0 || replay.metadata.framerate > 10000.0) {
        return geode::Err("GDR2 contains an invalid frame rate.");
    }

    // Seed, coins, LDM, platformer.
    std::uint64_t seed = 0, coins = 0;
    bool ldm = false;
    if (!r.readVarint(seed) || !r.readVarint(coins) ||
        !readBool(r, ldm) || !readBool(r, replay.metadata.platformer) ||
        !r.readCString(botName) || !r.readVarint(value)) {
        return geode::Err("Truncated GDR2 bot metadata.");
    }
    std::uint64_t levelId = 0, extensionSize = 0;
    if (!r.readVarint(levelId) || !r.readCString(replay.metadata.levelName) ||
        !r.readVarint(extensionSize) || !r.skip(extensionSize)) {
        return geode::Err("Invalid GDR2 level metadata.");
    }

    std::uint64_t deathCount = 0;
    if (!r.readVarint(deathCount) || deathCount > 10'000'000) {
        return geode::Err("Invalid GDR2 death-frame table.");
    }
    for (std::uint64_t i = 0, frame = 0; i < deathCount; ++i) {
        std::uint64_t delta = 0;
        if (!r.readVarint(delta) || delta > std::numeric_limits<std::uint64_t>::max() - frame) {
            return geode::Err("Invalid GDR2 death-frame delta.");
        }
        frame += delta;
    }

    std::uint64_t inputCount = 0, p1Count = 0;
    if (!r.readVarint(inputCount) || !r.readVarint(p1Count) ||
        inputCount > 20'000'000 || p1Count > inputCount) {
        return geode::Err("Invalid GDR2 input counts.");
    }

    replay.events.reserve(static_cast<std::size_t>(inputCount));
    std::uint64_t frameP1 = 0;
    std::uint64_t frameP2 = 0;
    for (std::uint64_t i = 0; i < inputCount; ++i) {
        std::uint64_t packed = 0;
        if (!r.readVarint(packed)) return geode::Err("Truncated GDR2 input data.");

        std::uint64_t extensionBytes = 0;
        if (!inputTag.empty()) {
            if (!r.readVarint(extensionBytes) || !r.skip(extensionBytes)) {
                return geode::Err("Invalid GDR2 input extension.");
            }
        }

        const bool player2 = i >= p1Count;
        const bool down = (packed & 0x2) != 0;
        const std::uint64_t frameDelta = packed >> (replay.metadata.platformer ? 4 : 2);
        auto& frame = player2 ? frameP2 : frameP1;
        if (frameDelta > std::numeric_limits<std::uint64_t>::max() - frame) {
            return geode::Err("GDR2 input frame overflow.");
        }
        frame += frameDelta;

        // In platformer mode button IDs share the packed field. GD Rhythm's
        // one-key chart is for jump presses, so only button ID 1 is charted.
        bool isJump = true;
        if (replay.metadata.platformer) {
            const auto button = static_cast<std::uint8_t>((packed >> 2) & 0x3);
            isJump = button == 1;
        }

        if (!player2 && down && isJump) {
            replay.events.push_back({
                .timestampUs = framesToUs(frame, replay.metadata.framerate),
                .player = 1,
                .isPress = true
            });
        } else if (player2 && down && isJump) {
            replay.events.push_back({
                .timestampUs = framesToUs(frame, replay.metadata.framerate),
                .player = 2,
                .isPress = true
            });
        }
    }

    std::stable_sort(replay.events.begin(), replay.events.end(),
        [](auto const& a, auto const& b) { return a.timestampUs < b.timestampUs; });
    return geode::Ok(std::move(replay));
}

geode::Result<ParsedReplay> GDRLegacyParser::parse(
    std::vector<std::uint8_t> const& bytes
) {
    if (bytes.empty()) return geode::Err("The GDR file is empty.");

    std::string source(bytes.begin(), bytes.end());
    auto parsed = matjson::parse(source);
    ParsedReplay replay;
    if (parsed) {
        auto const& root = parsed.unwrap();
        if (!root.isObject()) return geode::Err("Legacy GDR JSON root must be an object.");

        auto const& fps = root["framerate"];
        if (fps.isNumber()) replay.metadata.framerate = fps.asDouble().unwrapOr(240.0);

        auto const& level = root["levelInfo"];
        if (level.isObject()) {
            auto const& name = level["name"];
            if (name.isString()) replay.metadata.levelName = name.asString().unwrapOr("");
        }

        auto const& inputs = root["inputs"];
        if (!inputs.isArray()) return geode::Err("Legacy GDR is missing its inputs array.");
        auto inputArray = inputs.asArray();
        if (!inputArray) return geode::Err("Legacy GDR inputs array is invalid.");

        for (auto const& input : inputArray.unwrap()) {
            if (!input.isObject()) continue;
            auto const& frame = input["frame"];
            auto const& button = input["button"];
            auto const& player2 = input["player2"];
            auto const& down = input["down"];
            if (!frame.isNumber() || !button.isNumber() || !down.isBool()) continue;

            const bool isP2 = player2.isBool() && player2.asBool().unwrapOr(false);
            const bool pressed = down.asBool().unwrapOr(false);
            const auto buttonId = button.asInt().unwrapOr(1);
            if (pressed && buttonId == 1) {
                auto frameNumber = frame.asUInt().unwrapOr(0);
                replay.metadata.durationFrames = std::max(replay.metadata.durationFrames, frameNumber);
                replay.events.push_back({
                    .timestampUs = framesToUs(frameNumber, replay.metadata.framerate),
                    .player = static_cast<std::uint8_t>(isP2 ? 2 : 1),
                    .isPress = true
                });
            }
        }
    } else {
        msgpack::Value root;
        msgpack::Reader reader(bytes);
        if (!reader.parse(root) || root.type != msgpack::Value::Type::Map) {
            return geode::Err("Legacy .gdr is neither valid JSON nor supported MessagePack.");
        }
        auto const* fps = root.get("framerate");
        auto const* level = root.get("levelInfo");
        auto const* inputs = root.get("inputs");
        // Some MessagePack encoders serialize structs as positional arrays
        // instead of maps. Support the documented Replay field order too.
        if (root.type == msgpack::Value::Type::Array && root.array.size() > 11) {
            fps = &root.array[5];       // framerate
            level = &root.array[10];    // levelInfo
            inputs = &root.array[11];   // inputs
        }
        if (fps) replay.metadata.framerate = fps->asNumber(240.0);
        if (level) {
            auto const* name = level->get("name");
            if (!name && level->type == msgpack::Value::Type::Array && level->array.size() > 1) {
                name = &level->array[1];
            }
            if (name && name->type == msgpack::Value::Type::String) {
                replay.metadata.levelName = name->string;
            }
        }
        if (!inputs || inputs->type != msgpack::Value::Type::Array) {
            return geode::Err("Legacy MessagePack GDR is missing its inputs array.");
        }
        for (auto const& input : inputs->array) {
            const msgpack::Value* frame = input.get("frame");
            const msgpack::Value* button = input.get("button");
            const msgpack::Value* player2 = input.get("player2");
            const msgpack::Value* down = input.get("down");
            if (input.type == msgpack::Value::Type::Array && input.array.size() >= 4) {
                frame = &input.array[0];
                button = &input.array[1];
                player2 = &input.array[2];
                down = &input.array[3];
            }
            if (!frame || !button || !down) continue;
            auto frameNumber = frame->asUnsigned();
            const bool pressed = down->asBool();
            const bool isP2 = player2 && player2->asBool();
            if (pressed && button->asUnsigned(1) == 1) {
                replay.metadata.durationFrames = std::max(replay.metadata.durationFrames, frameNumber);
                replay.events.push_back({
                    .timestampUs = framesToUs(frameNumber, replay.metadata.framerate),
                    .player = static_cast<std::uint8_t>(isP2 ? 2 : 1),
                    .isPress = true
                });
            }
        }
    }
    if (replay.metadata.framerate <= 0.0 || replay.metadata.framerate > 10000.0) {
        return geode::Err("Legacy GDR has an invalid frame rate.");
    }
    std::stable_sort(replay.events.begin(), replay.events.end(),
        [](auto const& a, auto const& b) { return a.timestampUs < b.timestampUs; });
    return geode::Ok(std::move(replay));
}

} // namespace gdrhythm
