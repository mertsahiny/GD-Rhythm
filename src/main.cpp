#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

#include "macro/ReplayParsers.hpp"
#include "ui/RhythmOverlay.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#ifdef GEODE_IS_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <commdlg.h>
#endif

using namespace geode::prelude;

namespace {

gdrhythm::RhythmOverlay* g_overlay = nullptr;
geode::ListenerHandle g_keyListener;

#ifdef GEODE_IS_WINDOWS
std::optional<std::filesystem::path> chooseReplayFile() {
    wchar_t filename[MAX_PATH]{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.lpstrFilter =
        L"GD Replay files (*.gdr;*.gdr2;*.gdr.json)\0*.gdr;*.gdr2;*.gdr.json\0"
        L"All files (*.*)\0*.*\0";
    dialog.lpstrFile = filename;
    dialog.nMaxFile = MAX_PATH;
    dialog.lpstrTitle = L"Load GD Rhythm replay";
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&dialog)) return std::filesystem::path(filename);
    return std::nullopt;
}
#endif

void loadReplay() {
#ifdef GEODE_IS_WINDOWS
    if (!g_overlay) return;
    auto path = chooseReplayFile();
    if (!path) return;

    std::ifstream file(*path, std::ios::binary);
    if (!file) {
        g_overlay->setStatus("Could not open replay file.");
        return;
    }
    std::vector<std::uint8_t> bytes(
        std::istreambuf_iterator<char>(file), {}
    );
    const auto extension = path->extension().string();
    auto parsed = extension == ".gdr2"
        ? gdrhythm::GDR2Parser::parse(bytes)
        : gdrhythm::GDRLegacyParser::parse(bytes);

    if (!parsed) {
        auto error = parsed.unwrapErr();
        g_overlay->setStatus(fmt::format("Import failed: {}", error));
        log::error("GD Rhythm import failed: {}", error);
        return;
    }
    g_overlay->load(parsed.unwrap());
#else
    if (g_overlay) {
        g_overlay->setStatus("Replay file picker is currently implemented for Windows builds.");
    }
#endif
}

} // namespace

class $modify(GDRhythmPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        auto overlay = gdrhythm::RhythmOverlay::create();
        if (overlay) {
            this->addChild(overlay, 1000);
            g_overlay = overlay;
        }
        return true;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (g_overlay == nullptr) return;
        if (!m_isPaused) g_overlay->advance(dt);
    }

    void resetLevel() {
        if (g_overlay) g_overlay->resetClock();
        PlayLayer::resetLevel();
    }

    void onQuit() {
        if (g_overlay) g_overlay = nullptr;
        PlayLayer::onQuit();
    }
};

class $modify(GDRhythmGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        // Button 1 is Geometry Dash's jump input. This observes the actual
        // manually delivered game input; it never creates or replays inputs.
        if (down && button == 1 && isPlayer1 && g_overlay) {
            g_overlay->manualPress();
        }
    }
};

$on_mod(Loaded) {
#ifdef GEODE_IS_WINDOWS
    g_keyListener = KeyboardInputEvent().listen([](KeyboardInputData& data) {
        if (data.key == KEY_F6 &&
            data.action == KeyboardInputData::Action::Press &&
            g_overlay != nullptr) {
            loadReplay();
            return true;
        }
        return false;
    });
#endif
    log::info("GD Rhythm loaded. Press F6 in a level to import a .gdr or .gdr2 chart.");
}
