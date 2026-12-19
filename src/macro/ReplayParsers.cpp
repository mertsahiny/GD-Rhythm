#include "ReplayParsers.hpp"
#include "MsgPack.hpp"

#include <matjson.hpp>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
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
            std::uint8_t byte = 0;
            if (!readByte(byte)) return false;
            if (shift == 63 && (byte & 0x7e)) return false;
            out |= static_cast<std::uint64_t>(byte & 0x7f) << shift;
            if ((byte & 0x80) == 0) return true;
            shift += 7;
        }
        return false;
    }

    bool readString(std::string& out) {
        std::uint64_t length = 0;
        if (!readVarint(length) || length > 0xffff ||
            length > m_data.size() - m_pos) {
            return false;
        }
        out.assign(
            reinterpret_cast<char const*>(m_data.data() + m_pos),
            static_cast<std::size_t>(length)
        );
        m_pos += static_cast<std::size_t>(length);
        return true;
    }

    bool readBool(bool& out) {
        std::uint8_t value = 0;
        if (!readByte(value) || value > 1) return false;
        out = value != 0;
        return true;
    }

    bool readFloat(float& out) {
        std::uint64_t bits = 0;
        if (!readBigEndian(4, bits)) return false;
        out = std::bit_cast<float>(static_cast<std::uint32_t>(bits));
        return true;
    }

    bool readDouble(double& out) {
        std::uint64_t bits = 0;
        if (!readBigEndian(8, bits)) return false;
        out = std::bit_cast<double>(bits);
        return true;
    }

    bool skip(std::uint64_t count) {
        if (count > m_data.size() - m_pos) return false;
        m_pos += static_cast<std::size_t>(count);
        return true;
    }

    bool empty() const { return m_pos == m_data.size(); }

private:
    bool readBigEndian(std::size_t count, std::uint64_t& out) {
        if (count > 8 || count > m_data.size() - m_pos) return false;
        out = 0;
        for (std::size_t i = 0; i < count; ++i) {
            out = (out << 8) | m_data[m_pos++];
        }
        return true;
    }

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
    if (!r.readVarint(version) || !r.readString(inputTag)) {
        return geode::Err("Truncated or invalid GDR2 header.");
    }
    if (version != 2) {
        return geode::Err(fmt::format(
            "Unsupported GDR2 format version {} (expected version 2).", version
        ));
    }

    // GDR2 uses length-prefixed strings, a big-endian IEEE-754 float for
    // duration, a varint game version, and a big-endian double for framerate.
    std::string author;
    std::string description;
    float durationSeconds = 0.f;
    std::uint64_t gameVersion = 0;
    double framerate = 0.0;
    std::uint64_t seed = 0;
    std::uint64_t coins = 0;
    bool ldm = false;
    bool platformer = false;
    std::string botName;
    std::uint64_t botVersion = 0;
    std::uint64_t levelId = 0;

    if (!r.readString(author) ||
        !r.readString(description) ||
        !r.readFloat(durationSeconds) ||
        !r.readVarint(gameVersion) ||
        !r.readDouble(framerate) ||
        !r.readVarint(seed) ||
        !r.readVarint(coins) ||
        !r.readBool(ldm) ||
        !r.readBool(platformer) ||
        !r.readString(botName) ||
        !r.readVarint(botVersion) ||
        !r.readVarint(levelId)) {
        return geode::Err("Truncated or invalid GDR2 replay metadata.");
    }

    ParsedReplay replay;
    if (!r.readString(replay.metadata.levelName)) {
        return geode::Err("Invalid GDR2 level name.");
    }
    if (!std::isfinite(durationSeconds) || durationSeconds < 0.f ||
        !std::isfinite(framerate) || framerate <= 0.0 || framerate > 10000.0) {
        return geode::Err("GDR2 contains an invalid duration or frame rate.");
    }
    replay.metadata.framerate = framerate;
    replay.metadata.platformer = platformer;

    const long double durationFrames =
        static_cast<long double>(durationSeconds) * static_cast<long double>(framerate);
    if (durationFrames > static_cast<long double>(std::numeric_limits<std::uint64_t>::max())) {
        return geode::Err("GDR2 duration is too large.");
    }
    replay.metadata.durationFrames = static_cast<std::uint64_t>(std::llround(durationFrames));

    std::uint64_t replayExtensionSize = 0;
    if (!r.readVarint(replayExtensionSize) || !r.skip(replayExtensionSize)) {
        return geode::Err("Invalid GDR2 replay extension block.");
    }

    std::uint64_t deathCount = 0;
    if (!r.readVarint(deathCount) || deathCount > 10'000'000) {
        return geode::Err("Invalid GDR2 death-frame table.");
    }
    std::uint64_t deathFrame = 0;
    for (std::uint64_t i = 0; i < deathCount; ++i) {
        std::uint64_t delta = 0;
        if (!r.readVarint(delta) ||
            delta > std::numeric_limits<std::uint64_t>::max() - deathFrame) {
            return geode::Err("Invalid GDR2 death-frame delta.");
        }
        deathFrame += delta;
    }

    std::uint64_t inputCount = 0;
    std::uint64_t p1Count = 0;
    if (!r.readVarint(inputCount) || !r.readVarint(p1Count) ||
        inputCount > 20'000'000 || p1Count > inputCount) {
        return geode::Err("Invalid GDR2 input counts.");
    }

    replay.events.reserve(static_cast<std::size_t>(inputCount));
    std::uint64_t frameP1 = 0;
    std::uint64_t frameP2 = 0;
    const bool hasInputExtensions = !inputTag.empty();

    for (std::uint64_t i = 0; i < inputCount; ++i) {
        std::uint64_t packed = 0;
        if (!r.readVarint(packed)) {
            return geode::Err("Truncated GDR2 input data.");
        }

        // Custom input payloads are length-prefixed and must be skipped even
        // when this importer does not understand the input extension tag.
        if (hasInputExtensions) {
            std::uint64_t inputExtensionSize = 0;
            if (!r.readVarint(inputExtensionSize) || !r.skip(inputExtensionSize)) {
                return geode::Err("Invalid GDR2 input extension.");
            }
        }

        const bool player2 = i >= p1Count;
        const bool down = (packed & 1u) != 0;
        const std::uint64_t frameDelta = platformer ? (packed >> 3) : (packed >> 1);
        const std::uint8_t button = platformer
            ? static_cast<std::uint8_t>((packed >> 1) & 0x3u)
            : 1u;
        auto& frame = player2 ? frameP2 : frameP1;
        if (frameDelta > std::numeric_limits<std::uint64_t>::max() - frame) {
            return geode::Err("GDR2 input frame overflow.");
        }
        frame += frameDelta;

        // Non-platformer GDR2 inputs are always jump inputs. In platformer
        // mode the two-bit button field identifies jump (1), left (2), right (3).
        if (down && button == 1) {
            replay.events.push_back({
                .timestampUs = framesToUs(frame, framerate),
                .player = static_cast<std::uint8_t>(player2 ? 2 : 1),
                .isPress = true
            });
        }
    }

    if (!r.empty()) {
        return geode::Err("GDR2 file contains unexpected trailing data.");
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
