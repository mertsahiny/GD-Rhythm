#pragma once

#include "../chart/Chart.hpp"
#include "../chart/ChartGenerator.hpp"
#include "../chart/Judgement.hpp"
#include "../macro/ReplayParsers.hpp"

#include <Geode/Geode.hpp>
#include <vector>

namespace gdrhythm {

class RhythmOverlay final : public cocos2d::CCLayer {
public:
    static RhythmOverlay* create();
    bool init() override;

    void load(ParsedReplay replay);
    void advance(float dt);
    void manualPress();
    void resetClock();
    void setStatus(std::string const& message);

private:
    void rebuildNotes();
    void refreshHud();

    Chart m_chart;
    JudgementEngine m_judgements;
    std::vector<cocos2d::CCLayerColor*> m_noteSprites;
    cocos2d::CCLayerColor* m_lane = nullptr;
    cocos2d::CCLayerColor* m_hitLine = nullptr;
    cocos2d::CCLabelBMFont* m_title = nullptr;
    cocos2d::CCLabelBMFont* m_judgementLabel = nullptr;
    cocos2d::CCLabelBMFont* m_statsLabel = nullptr;
    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;

    double m_clockSeconds = 0.0;
    float m_scrollSpeed = 420.f;
    double m_offsetSeconds = 0.0;
    float m_hitLineY = 100.f;
    int m_combo = 0;
    int m_maxCombo = 0;
    int m_judgedCount = 0;
    int m_misses = 0;
    int m_perfect = 0;
    int m_great = 0;
    int m_good = 0;
    int m_bad = 0;
    double m_accuracyPoints = 0.0;
    bool m_hasChart = false;
};

} // namespace gdrhythm
