#include "RhythmOverlay.hpp"

#include <algorithm>
#include <cmath>

using namespace cocos2d;
using namespace geode::prelude;

namespace gdrhythm {

RhythmOverlay* RhythmOverlay::create() {
    auto ret = new RhythmOverlay();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool RhythmOverlay::init() {
    if (!CCLayer::init()) return false;

    m_scrollSpeed = static_cast<float>(Mod::get()->getSettingValue<double>("scroll-speed"));
    m_offsetSeconds = Mod::get()->getSettingValue<double>("timing-offset") / 1000.0;
    this->setVisible(Mod::get()->getSettingValue<bool>("show-chart"));

    auto size = CCDirector::get()->getWinSize();
    this->setContentSize(size);
    this->setZOrder(900);

    const float laneWidth = 76.f;
    const float laneHeight = size.height * 0.72f;
    const float laneX = size.width * 0.80f;
    m_hitLineY = (size.height - laneHeight) / 2.f + 78.f;

    m_lane = CCLayerColor::create(ccc4(14, 18, 28, 165), laneWidth, laneHeight);
    if (!m_lane) return false;
    m_lane->setPosition({laneX, (size.height - laneHeight) / 2.f});
    this->addChild(m_lane);

    m_hitLine = CCLayerColor::create(ccc4(245, 245, 255, 230), laneWidth + 18.f, 4.f);
    if (!m_hitLine) return false;
    m_hitLine->setPosition({laneX - 9.f, m_hitLineY});
    this->addChild(m_hitLine);

    m_title = CCLabelBMFont::create("GD RHYTHM | ASSISTED", "bigFont.fnt");
    m_title->setScale(0.38f);
    m_title->setAnchorPoint({0.f, 0.5f});
    m_title->setPosition({laneX - 12.f, size.height - 34.f});
    this->addChild(m_title);

    m_judgementLabel = CCLabelBMFont::create("READY", "bigFont.fnt");
    m_judgementLabel->setScale(0.48f);
    m_judgementLabel->setPosition({laneX + laneWidth / 2.f, m_hitLineY - 34.f});
    this->addChild(m_judgementLabel);

    m_statsLabel = CCLabelBMFont::create("COMBO 0", "chatFont.fnt");
    m_statsLabel->setScale(0.48f);
    m_statsLabel->setAnchorPoint({0.5f, 0.5f});
    m_statsLabel->setPosition({laneX + laneWidth / 2.f, m_hitLineY - 58.f});
    this->addChild(m_statsLabel);

    m_statusLabel = CCLabelBMFont::create("ASSISTED CHART  |  F6: LOAD REPLAY", "chatFont.fnt");
    m_statusLabel->setScale(0.42f);
    m_statusLabel->setAnchorPoint({1.f, 0.f});
    m_statusLabel->setPosition({size.width - 14.f, 16.f});
    this->addChild(m_statusLabel);

    return true;
}

void RhythmOverlay::load(ParsedReplay replay) {
    ChartOptions options;
    options.player = 1;
    m_chart = ChartGenerator::generate(replay.events, options);
    m_judgements.reset(m_chart.notes.size());

    m_clockSeconds = 0.0;
    m_combo = m_maxCombo = m_judgedCount = m_misses = 0;
    m_perfect = m_great = m_good = m_bad = 0;
    m_accuracyPoints = 0.0;
    m_hasChart = true;

    if (m_title) {
        auto label = replay.metadata.levelName.empty()
            ? std::string("GD RHYTHM | ASSISTED")
            : replay.metadata.levelName + " | ASSISTED";
        m_title->setString(label.c_str());
    }
    this->rebuildNotes();
    this->setStatus(fmt::format("ASSISTED | Loaded {} notes | F6: change replay", m_chart.notes.size()));
    this->refreshHud();
}

void RhythmOverlay::rebuildNotes() {
    for (auto* sprite : m_noteSprites) {
        if (sprite) sprite->removeFromParentAndCleanup(true);
    }
    m_noteSprites.clear();

    if (!m_lane || m_chart.notes.empty()) return;
    if (m_chart.notes.size() > 20000) {
        this->setStatus("Replay has over 20,000 notes; chart display capped for performance.");
    }

    const auto count = std::min<std::size_t>(m_chart.notes.size(), 20000);
    m_noteSprites.reserve(count);
    const float x = m_lane->getPositionX() + m_lane->getContentSize().width / 2.f;
    for (std::size_t i = 0; i < count; ++i) {
        auto note = CCLayerColor::create(ccc4(65, 190, 255, 255), 52.f, 12.f);
        if (!note) continue;
        note->setPosition({x - 26.f, -100.f});
        note->setVisible(false);
        this->addChild(note);
        m_noteSprites.push_back(note);
    }
}

void RhythmOverlay::advance(float dt) {
    if (!m_hasChart || !std::isfinite(dt) || dt <= 0.f) return;
    m_scrollSpeed = static_cast<float>(Mod::get()->getSettingValue<double>("scroll-speed"));
    m_offsetSeconds = Mod::get()->getSettingValue<double>("timing-offset") / 1000.0;
    this->setVisible(Mod::get()->getSettingValue<bool>("show-chart"));
    m_clockSeconds += std::min<double>(dt, 0.1);

    const double nowUs = std::max(0.0, (m_clockSeconds - m_offsetSeconds) * 1'000'000.0);
    auto misses = m_judgements.collectMisses(
        m_chart, static_cast<std::uint64_t>(nowUs)
    );
    for (auto index : misses) {
        ++m_misses;
        ++m_judgedCount;
        m_combo = 0;
        if (index < m_noteSprites.size()) m_noteSprites[index]->setVisible(false);
    }

    const float laneX = m_lane->getPositionX() + m_lane->getContentSize().width / 2.f;
    const float top = m_lane->getPositionY() + m_lane->getContentSize().height;
    const float bottom = m_lane->getPositionY();
    const auto count = std::min(m_noteSprites.size(), m_chart.notes.size());
    for (std::size_t i = 0; i < count; ++i) {
        auto* sprite = m_noteSprites[i];
        if (!sprite || m_judgements.isJudged(i)) {
            if (sprite) sprite->setVisible(false);
            continue;
        }
        const double noteSeconds = static_cast<double>(m_chart.notes[i].timestampUs) / 1'000'000.0;
        const float y = m_hitLineY + static_cast<float>((noteSeconds + m_offsetSeconds - m_clockSeconds) * m_scrollSpeed);
        const bool visible = y >= bottom - 18.f && y <= top + 18.f;
        sprite->setVisible(visible);
        if (visible) sprite->setPosition({laneX - 26.f, y});
    }
    this->refreshHud();
}

void RhythmOverlay::manualPress() {
    if (!m_hasChart) return;
    const double judgementTime = std::max(0.0, (m_clockSeconds - m_offsetSeconds) * 1'000'000.0);
    auto result = m_judgements.press(
        m_chart, static_cast<std::uint64_t>(judgementTime)
    );

    switch (result.judgement) {
        case Judgement::Perfect: ++m_perfect; ++m_combo; m_accuracyPoints += 1.0; break;
        case Judgement::Great: ++m_great; ++m_combo; m_accuracyPoints += 0.8; break;
        case Judgement::Good: ++m_good; ++m_combo; m_accuracyPoints += 0.5; break;
        case Judgement::Bad: ++m_bad; ++m_combo; m_accuracyPoints += 0.2; break;
        case Judgement::Miss: ++m_misses; m_combo = 0; break;
        case Judgement::None: return;
    }
    ++m_judgedCount;
    m_maxCombo = std::max(m_maxCombo, m_combo);
    if (result.noteIndex < m_noteSprites.size()) m_noteSprites[result.noteIndex]->setVisible(false);

    const char* text = "MISS";
    switch (result.judgement) {
        case Judgement::Perfect: text = "PERFECT"; break;
        case Judgement::Great: text = "GREAT"; break;
        case Judgement::Good: text = "GOOD"; break;
        case Judgement::Bad: text = "BAD"; break;
        default: break;
    }
    if (m_judgementLabel) m_judgementLabel->setString(text);
    this->refreshHud();
}

void RhythmOverlay::resetClock() {
    m_clockSeconds = 0.0;
    m_judgements.reset(m_chart.notes.size());
    m_combo = m_maxCombo = m_judgedCount = m_misses = 0;
    m_perfect = m_great = m_good = m_bad = 0;
    m_accuracyPoints = 0.0;
    if (m_judgementLabel) m_judgementLabel->setString("READY");
    this->refreshHud();
}

void RhythmOverlay::setStatus(std::string const& message) {
    if (m_statusLabel) m_statusLabel->setString(message.c_str());
}

void RhythmOverlay::refreshHud() {
    if (!m_statsLabel) return;
    const double accuracy = m_judgedCount
        ? (m_accuracyPoints / static_cast<double>(m_judgedCount)) * 100.0
        : 100.0;
    auto text = fmt::format(
        "COMBO {}  MAX {}\nACC {:.2f}%\nP {}  G {}  GD {}  B {}  M {}",
        m_combo, m_maxCombo, accuracy, m_perfect, m_great, m_good, m_bad, m_misses
    );
    m_statsLabel->setString(text.c_str());
}

} // namespace gdrhythm
