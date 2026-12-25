#include "game/InkEdition.h"
#include "game/World.h"
#include "engine/HgeFont.h"
#include "engine/AudioSystem.h"
#include "engine/InputConfig.h"
#include "engine/Loc.h"
#include "engine/UiTheme.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string_view>

namespace {
    bool PointInRect(float px, float py, float x, float y, float w, float h) {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }

    float FitFontScale(const HgeFont& font, std::string_view text, float baseScale,
                       float maxW, float maxH = 0.0f, float* outWidth = nullptr) {
        if (text.empty()) {
            if (outWidth) *outWidth = 0.0f;
            return baseScale;
        }
        float sc = baseScale;
        if (maxH > 1.0f) {
            float lh1 = font.GetLineHeight(1.0f);
            if (lh1 > 0.01f && sc * lh1 > maxH) {
                sc = std::max(0.11f, maxH / lh1);
            }
        }
        if (maxW <= 1.0f) {
            if (outWidth) *outWidth = font.GetStringWidth(text, sc);
            return sc;
        }
        float w = font.GetStringWidth(text, sc);
        if (w <= maxW) {
            if (outWidth) *outWidth = w;
            return sc;
        }
        float w1 = font.GetStringWidth(text, sc * 0.86f);
        if (w1 <= maxW) {
            if (outWidth) *outWidth = w1;
            return sc * 0.86f;
        }
        float w2 = font.GetStringWidth(text, sc * 0.74f);
        if (w2 <= maxW) {
            if (outWidth) *outWidth = w2;
            return sc * 0.74f;
        }
        float fitSc = std::max(0.11f, sc * (maxW / std::max(1.0f, w)) * 0.98f);
        if (outWidth) *outWidth = font.GetStringWidth(text, fitSc);
        return fitSc;
    }

    void DrawInkSunDisc(float cx, float cy, float r, const Color4& coreCol, const Color4& edgeCol) {
        constexpr int kSegs = 20;
        constexpr float kTwoPi = 6.2831853f;
        for (int i = 0; i < kSegs; ++i) {
            float a0 = (float)i * (kTwoPi / (float)kSegs);
            float a1 = (float)(i + 1) * (kTwoPi / (float)kSegs);
            WinPlatform::DrawTriangle(cx, cy, coreCol,
                                      cx + std::cos(a0) * r, cy + std::sin(a0) * r, edgeCol,
                                      cx + std::cos(a1) * r, cy + std::sin(a1) * r, edgeCol);
        }
    }

    void DrawTerminalScanlines(float x, float y, float w, float h, float alpha = 0.045f, float step = 3.0f) {
        const Color4 sc{0.01f, 0.015f, 0.03f, alpha};
        for (float sy = y; sy < y + h; sy += step) {
            WinPlatform::DrawQuad(x, sy, w, 1.0f, sc);
        }
    }

    void DrawCornerTicks(float x, float y, float w, float h, float len, float thick, const Color4& col) {
        WinPlatform::DrawQuad(x, y, len, thick, col);
        WinPlatform::DrawQuad(x, y, thick, len, col);
        WinPlatform::DrawQuad(x + w - len, y, len, thick, col);
        WinPlatform::DrawQuad(x + w - thick, y, thick, len, col);
        WinPlatform::DrawQuad(x, y + h - thick, len, thick, col);
        WinPlatform::DrawQuad(x, y + h - len, thick, len, col);
        WinPlatform::DrawQuad(x + w - len, y + h - thick, len, thick, col);
        WinPlatform::DrawQuad(x + w - thick, y + h - len, thick, len, col);
    }

    constexpr int kHubVisRows = 11;
    constexpr float kHubListX = 12.0f;
    constexpr float kHubListY = 32.0f;
    constexpr float kHubListW = 186.0f;
    constexpr float kHubListH = 258.0f;
    constexpr float kHubFilterY = 58.0f;
    constexpr float kHubFilterH = 16.0f;
    constexpr float kHubRowsTopY = 78.0f;
    constexpr float kHubRowH = 17.5f;
    constexpr float kHubRowPitch = 18.5f;

    bool IsBossStageId(int stageId) {
        return stageId == 3 || stageId == 9 || stageId == 19 || stageId == 20 || stageId == 21 ||
               stageId == 22 || stageId == 23 || stageId == 24 || stageId == 25 || stageId == 26 ||
               stageId == 27 || stageId == 37 || stageId == 43;
    }

    bool IsPuzzleStageId(int stageId) {
        return (stageId >= 28 && stageId <= 36) || stageId == 42 || stageId == 46 || stageId == 47;
    }

    // Crisp single-pass Ink HUD text: dark pine-soot / vermilion on light paper, clean shadow only when night/effectMode==0
    float DrawInkHudText(const HgeFont& font, float x, float y, float h,
                         std::string_view text, float baseScale, const Color4& col,
                         bool lightPaper, float maxW = 240.0f) {
        float tw = 0.0f;
        float sc = FitFontScale(font, text, baseScale, std::max(8.0f, maxW), std::max(4.0f, h), &tw);
        float th = font.GetLineHeight(sc);
        float dy = y + (h - th) * 0.5f;
        if (lightPaper) {
            font.Render(x, dy, text, sc, col);
        } else if (font.GetEffectMode() != 0) {
            font.Render(x, dy, text, sc, col);
        } else {
            font.Render(x + 0.5f, dy + 0.5f, text, sc, {0.01f, 0.02f, 0.05f, 0.72f * col.a});
            font.Render(x, dy, text, sc, col);
        }
        return tw;
    }
}

void InkEditionSession::Init(const std::string& savePath) {
    m_stages.clear();
    for (int i = 0; i < InkStageBuilder::GetStageCount(); ++i) {
        const InkStageMeta& sm = InkStageBuilder::GetStageMeta(i);
        m_stages.push_back({ sm.id, sm.mood, sm.bgIdx, sm.nameEn, sm.nameZh, sm.tagEn, sm.tagZh,
                             sm.goldTime, sm.star3Time, sm.star2Time });
    }
    m_records.assign(m_stages.size(), {});
    m_bossRushStages.clear();
    for (int i = 0; i < (int)m_stages.size(); ++i) {
        if (IsBossStageId(m_stages[(size_t)i].stageId)) {
            m_bossRushStages.push_back(i);
        }
    }
    m_bossRushActive = false;
    m_bossRushFinished = false;
    m_bossRushWasNewBest = false;
    m_bossRushIndex = 0;
    m_bossRushTime = 0.0f;
    m_bossRushDeaths = 0;
    m_bossRushCleared = false;
    m_bossRushBestTime = 0.0f;
    m_bossRushBestDeaths = 999;
    m_bossRushNoDeath = false;
    m_stageIndex = 0;
    m_hubScroll = 0;
    m_hubFilter = 0;
    m_uiSkin = UiTheme::Celeste;
    m_active = false;
    m_savePath = savePath;
    if (!m_savePath.empty()) {
        LoadSave(m_savePath);
    }
}

namespace {
    const InputConfig* g_inkInputCfg = nullptr;
}

void SetInkEditionInputConfig(const InputConfig* cfg) {
    g_inkInputCfg = cfg;
}

bool InkEditionSession::LoadSave(const std::string& path) {
    if (path.empty()) return false;
    std::ifstream in(path);
    if (!in.is_open()) return false;
    std::string line;
    bool loadedAny = false;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        if (line.rfind("ui_skin=", 0) == 0) {
            try {
                int sk = std::stoi(line.substr(8));
                m_uiSkin = std::max(0, std::min(UiTheme::kSkinCount - 1, sk));
                loadedAny = true;
            } catch (...) {}
            continue;
        }
        std::istringstream iss(line);
        std::string key;
        iss >> key;
        if (key == "ui_skin") {
            int sk = UiTheme::Celeste;
            if (iss >> sk) {
                m_uiSkin = std::max(0, std::min(UiTheme::kSkinCount - 1, sk));
                loadedAny = true;
            }
        } else if (key == "boss_rush") {
            int cl = 0, bd = 999, nd = 0;
            float bt = 0.0f;
            if (iss >> cl >> bt >> bd >> nd) {
                m_bossRushCleared = (cl != 0);
                m_bossRushBestTime = std::max(0.0f, bt);
                m_bossRushBestDeaths = std::max(0, bd);
                m_bossRushNoDeath = (nd != 0);
                loadedAny = true;
            }
        } else if (key == "stage") {
            int sid = -1, cleared = 0, stars = 0, noDeath = 0, allPearls = 0, bestPearls = 0;
            float bestTime = 0.0f;
            if (iss >> sid >> cleared >> stars >> bestTime) {
                iss >> noDeath >> allPearls >> bestPearls;
                for (size_t i = 0; i < m_stages.size(); ++i) {
                    if (m_stages[i].stageId == sid && i < m_records.size()) {
                        InkStageRecord& rec = m_records[i];
                        rec.cleared = (cleared != 0);
                        rec.bestStars = std::max(0, std::min(4, stars));
                        rec.bestTime = std::max(0.0f, bestTime);
                        rec.noDeath = (noDeath != 0);
                        rec.allPearls = (allPearls != 0);
                        rec.bestPearls = std::max(0, bestPearls);
                        loadedAny = true;
                        break;
                    }
                }
            }
        }
    }
    return loadedAny || true;
}

bool InkEditionSession::Save(const std::string& path) const {
    const std::string& target = path.empty() ? m_savePath : path;
    if (target.empty()) return false;
    std::ofstream out(target, std::ios::trunc);
    if (!out.is_open()) return false;
    out << "version=1\n";
    out << "ui_skin=" << m_uiSkin << "\n";
    if (m_bossRushCleared) {
        out << "boss_rush 1 " << m_bossRushBestTime << " " << m_bossRushBestDeaths << " " << (m_bossRushNoDeath ? 1 : 0) << "\n";
    }
    for (size_t i = 0; i < m_stages.size() && i < m_records.size(); ++i) {
        const InkStageDef& st = m_stages[i];
        const InkStageRecord& rec = m_records[i];
        if (!rec.cleared && rec.bestPearls == 0) continue;
        out << "stage " << st.stageId << " "
            << (rec.cleared ? 1 : 0) << " "
            << rec.bestStars << " "
            << rec.bestTime << " "
            << (rec.noDeath ? 1 : 0) << " "
            << (rec.allPearls ? 1 : 0) << " "
            << rec.bestPearls << "\n";
    }
    return out.good();
}

const InkStageRecord* InkEditionSession::GetRecord(int stageIdx) const {
    if (stageIdx < 0 || stageIdx >= (int)m_records.size()) return nullptr;
    return &m_records[(size_t)stageIdx];
}

int InkEditionSession::GetClearedCount() const {
    int cnt = 0;
    for (const auto& rec : m_records) {
        if (rec.cleared) cnt++;
    }
    return cnt;
}

bool InkEditionSession::EnterStage(int stageIdx, World& world, bool allowAudio, bool juiceEnabled, bool hitstopEnabled) {
    (void)allowAudio;
    if (m_stages.empty()) Init();
    m_stageIndex = std::max(0, std::min((int)m_stages.size() - 1, stageIdx));
    const int maxScroll = std::max(0, (int)m_stages.size() - 4);
    if (m_stageIndex < m_hubScroll) m_hubScroll = m_stageIndex;
    if (m_stageIndex > m_hubScroll + 3) m_hubScroll = m_stageIndex - 3;
    m_hubScroll = std::max(0, std::min(maxScroll, m_hubScroll));
    const InkStageDef& st = m_stages[(size_t)m_stageIndex];
    LevelFileData stageData;
    if (!InkStageBuilder::BuildStage(st.stageId, stageData)) return false;

    m_active = true;
    m_customPlaytest = false;
    m_customDisplayName.clear();
    // Strict edition isolation: fixed Wanderer hero, no Classic shop Magnet or Classic PB Ghosts
    world.SetCharacter(0);
    world.SetMagnetEnabled(false);
    world.SetGhostEnabled(false);
    world.SetJuiceEnabled(juiceEnabled);
    world.SetHitstopEnabled(hitstopEnabled);
    world.SetInkStageMood(st.mood);
    world.SetInkStageBgIdx(st.bgIdx);
    world.SetInkEngineStage(true);
    if (!world.LoadLevelFromData(stageData, 1, true)) {
        Exit(world);
        return false;
    }
    return true;
}

bool InkEditionSession::EnterCustomStage(const LevelFileData& data, int mood, int bgIdx,
                                         const std::string& displayName, World& world,
                                         bool allowAudio, bool juiceEnabled, bool hitstopEnabled) {
    (void)allowAudio;
    if (!data.valid || data.rects.empty()) return false;
    if (m_stages.empty()) Init();
    m_active = true;
    m_customPlaytest = true;
    m_customDisplayName = displayName;
    world.SetCharacter(0);
    world.SetMagnetEnabled(false);
    world.SetGhostEnabled(false);
    world.SetJuiceEnabled(juiceEnabled);
    world.SetHitstopEnabled(hitstopEnabled);
    world.SetInkStageMood(std::max(0, std::min(13, mood)));
    world.SetInkStageBgIdx(std::max(0, std::min(16, bgIdx)));
    world.SetInkEngineStage(true);
    if (!world.LoadLevelFromData(data, 1, true)) {
        Exit(world);
        return false;
    }
    return true;
}

void InkEditionSession::Exit(World& world) {
    m_customPlaytest = false;
    m_customDisplayName.clear();
    AbortBossRush();
    if (m_active || world.IsInkEngineStage()) {
        m_active = false;
        world.SetInkEngineStage(false);
    }
}

bool InkEditionSession::StartBossRush(World& world, bool allowAudio, bool juiceEnabled, bool hitstopEnabled) {
    if (m_stages.empty()) Init();
    if (m_bossRushStages.empty()) return false;
    m_bossRushActive = true;
    m_bossRushFinished = false;
    m_bossRushWasNewBest = false;
    m_bossRushIndex = 0;
    m_bossRushTime = 0.0f;
    m_bossRushDeaths = 0;
    if (!EnterStage(m_bossRushStages[0], world, allowAudio, juiceEnabled, hitstopEnabled)) {
        AbortBossRush();
        return false;
    }
    return true;
}

bool InkEditionSession::AdvanceBossRush(World& world, bool allowAudio, bool juiceEnabled, bool hitstopEnabled, bool persistToDisk) {
    if (!m_bossRushActive) return false;
    if (m_bossRushIndex + 1 < (int)m_bossRushStages.size()) {
        m_bossRushIndex++;
        if (EnterStage(m_bossRushStages[(size_t)m_bossRushIndex], world, allowAudio, juiceEnabled, hitstopEnabled)) {
            return true;
        }
    }
    // Pantheon complete!
    m_bossRushFinished = true;
    m_bossRushWasNewBest = (!m_bossRushCleared || m_bossRushBestTime <= 0.01f || m_bossRushTime < m_bossRushBestTime);
    m_bossRushCleared = true;
    if (m_bossRushWasNewBest) m_bossRushBestTime = m_bossRushTime;
    if (m_bossRushDeaths < m_bossRushBestDeaths) m_bossRushBestDeaths = m_bossRushDeaths;
    if (m_bossRushDeaths == 0) m_bossRushNoDeath = true;
    if (persistToDisk && !m_savePath.empty()) {
        Save();
    }
    return false;
}

void InkEditionSession::AbortBossRush() {
    m_bossRushActive = false;
    m_bossRushFinished = false;
    m_bossRushWasNewBest = false;
}

void InkEditionSession::TickBossRush(float dt, int deltaDeaths) {
    if (!m_bossRushActive || m_bossRushFinished) return;
    if (dt > 0.0f) m_bossRushTime += dt;
    if (deltaDeaths > 0) m_bossRushDeaths += deltaDeaths;
}

const char* InkEditionSession::GetCurrentBossRushName(bool zh) const {
    if (m_bossRushIndex < 0 || m_bossRushIndex >= (int)m_bossRushStages.size()) return zh ? "首领" : "BOSS";
    const int sIdx = m_bossRushStages[(size_t)m_bossRushIndex];
    if (sIdx < 0 || sIdx >= (int)m_stages.size()) return zh ? "首领" : "BOSS";
    return zh ? m_stages[(size_t)sIdx].tagZh : m_stages[(size_t)sIdx].tagEn;
}

void InkEditionSession::RecordClear(float clearTime, int earnedStars, int deaths,
                                    int collectedPearls, int totalPearls,
                                    bool isUnranked, bool persistToDisk,
                                    float& outPrevBestTime, bool& outWasNewBest) {
    if (isUnranked || m_customPlaytest || m_stageIndex < 0 || m_stageIndex >= (int)m_records.size()) {
        return;
    }
    InkStageRecord& rec = m_records[(size_t)m_stageIndex];
    outPrevBestTime = (rec.cleared && rec.bestTime > 0.01f) ? rec.bestTime : 0.0f;
    outWasNewBest = (!rec.cleared || rec.bestTime <= 0.01f || clearTime < rec.bestTime);
    rec.cleared = true;
    if (rec.bestTime <= 0.01f || clearTime < rec.bestTime) rec.bestTime = clearTime;
    if (earnedStars > rec.bestStars) rec.bestStars = earnedStars;
    if (deaths == 0) rec.noDeath = true;
    if (collectedPearls > rec.bestPearls) rec.bestPearls = collectedPearls;
    if (totalPearls > 0 && collectedPearls >= totalPearls) rec.allPearls = true;
    if (persistToDisk && !m_savePath.empty()) {
        Save();
    }
}

const char* InkEditionSession::ResolveBgmTrack(const World& world) const {
    const int m = world.GetInkMood();
    return (m == 2 || m == 3) ? "ink_bgm_storm" : "ink_bgm_guqin";
}

bool InkEditionSession::IsLightHudSurface(const World& world) const {
    const int m = world.GetInkMood();
    return m_active && (m == 0 || m == 4 || m == 5 || m == 7 || m == 8 || m == 10);
}

void InkEditionSession::PollPlayingInput(const World& world, float mx, float my, bool mouseInHudBtn,
                                         bool left, bool right, const GamepadState& gp,
                                         bool& outDashPressed, bool& outAttackPressed,
                                         float& outAttackAngleRad, bool& outAttackHasAngle) const {
    outDashPressed = false;
    outAttackPressed = false;
    outAttackAngleRad = 0.0f;
    outAttackHasAngle = false;

    auto wasBoundPressed = [&](InputAction a, bool& outUsedMouse) -> bool {
        outUsedMouse = false;
        if (!g_inkInputCfg) return false;
        const ActionBinding& b = g_inkInputCfg->GetBinding(a);
        const int codes[2] = { b.primary, b.secondary };
        for (int c : codes) {
            if (c == kBindNone) continue;
            if (InputConfig::IsMouseBind(c)) {
                if (!mouseInHudBtn && InputConfig::WasCodePressed(c)) {
                    outUsedMouse = true;
                    return true;
                }
            } else if (InputConfig::WasCodePressed(c)) {
                return true;
            }
        }
        return false;
    };

    if (g_inkInputCfg) {
        bool dashMouse = false;
        outDashPressed = wasBoundPressed(InputAction::DashSpecial, dashMouse) || gp.specialPressed;
        bool atkMouse = false;
        const bool atkKeyOrMouse = wasBoundPressed(InputAction::SlashAttack, atkMouse);
        if (atkKeyOrMouse && atkMouse) {
            const float effZoom = world.GetEffectiveZoom();
            const float worldMx = world.GetCamX() + mx / effZoom;
            const float worldMy = world.GetCamY() + my / effZoom;
            outAttackAngleRad = std::atan2(worldMy - world.GetHeroY(), worldMx - world.GetHeroX());
            outAttackHasAngle = true;
            outAttackPressed = true;
        } else if (atkKeyOrMouse || gp.shieldPressed) {
            const bool moveUp = g_inkInputCfg->IsActionDown(InputAction::LookUp) || gp.up;
            const bool moveDown = g_inkInputCfg->IsActionDown(InputAction::LookDown) || gp.down;
            const float aimX = (right ? 1.0f : 0.0f) - (left ? 1.0f : 0.0f);
            const float aimY = (moveDown ? 1.0f : 0.0f) - (moveUp ? 1.0f : 0.0f);
            if (aimX != 0.0f || aimY != 0.0f) {
                outAttackAngleRad = std::atan2(aimY, aimX);
                outAttackHasAngle = true;
            }
            outAttackPressed = true;
        }
        return;
    }

    outDashPressed = WinPlatform::WasKeyPressed('X') ||
                     WinPlatform::WasKeyPressed(VK_SHIFT) ||
                     WinPlatform::WasKeyPressed('C') ||
                     gp.specialPressed ||
                     (!mouseInHudBtn && WinPlatform::WasMousePressed(1));

    if (!mouseInHudBtn && WinPlatform::WasMousePressed(0)) {
        const float effZoom = world.GetEffectiveZoom();
        const float worldMx = world.GetCamX() + mx / effZoom;
        const float worldMy = world.GetCamY() + my / effZoom;
        outAttackAngleRad = std::atan2(worldMy - world.GetHeroY(), worldMx - world.GetHeroX());
        outAttackHasAngle = true;
        outAttackPressed = true;
    } else if (WinPlatform::WasKeyPressed('J')) {
        const bool moveUp = WinPlatform::IsKeyDown(VK_UP) || WinPlatform::IsKeyDown('W') || gp.up;
        const bool moveDown = WinPlatform::IsKeyDown(VK_DOWN) || WinPlatform::IsKeyDown('S') || gp.down;
        const float aimX = (right ? 1.0f : 0.0f) - (left ? 1.0f : 0.0f);
        const float aimY = (moveDown ? 1.0f : 0.0f) - (moveUp ? 1.0f : 0.0f);
        if (aimX != 0.0f || aimY != 0.0f) {
            outAttackAngleRad = std::atan2(aimY, aimX);
            outAttackHasAngle = true;
        }
        outAttackPressed = true;
    }
}

std::vector<int> InkEditionSession::BuildFilteredIndices() const {
    std::vector<int> out;
    out.reserve(m_stages.size());
    for (int i = 0; i < (int)m_stages.size(); ++i) {
        const int sid = m_stages[(size_t)i].stageId;
        const bool isBoss = IsBossStageId(sid);
        const bool isPuzzle = IsPuzzleStageId(sid);
        if (m_hubFilter == 1 && (isBoss || isPuzzle)) continue;
        if (m_hubFilter == 2 && !isPuzzle) continue;
        if (m_hubFilter == 3 && !isBoss) continue;
        out.push_back(i);
    }
    if (out.empty()) {
        for (int i = 0; i < (int)m_stages.size(); ++i) out.push_back(i);
    }
    return out;
}

void InkEditionSession::SetUiSkin(int skinIdx, bool persist) {
    m_uiSkin = std::max(0, std::min(UiTheme::kSkinCount - 1, skinIdx));
    if (persist) {
        Save();
    }
}

void InkEditionSession::SetHubFilter(int filter) {
    m_hubFilter = std::max(0, std::min(3, filter));
    const std::vector<int> vis = BuildFilteredIndices();
    if (vis.empty()) return;
    bool found = false;
    int pos = 0;
    for (int k = 0; k < (int)vis.size(); ++k) {
        if (vis[(size_t)k] == m_stageIndex) { found = true; pos = k; break; }
    }
    if (!found) {
        m_stageIndex = vis[0];
        pos = 0;
    }
    const int maxScroll = std::max(0, (int)vis.size() - kHubVisRows);
    m_hubScroll = std::max(0, std::min(maxScroll, pos - kHubVisRows / 2));
}

InkHubAction InkEditionSession::UpdateHub(float mx, float my, bool clicked, bool allowHover, float wheel,
                                          const GamepadState& gp, AudioSystem& audio, int& outStageToStart) {
    outStageToStart = m_stageIndex;
    const int totalStages = (int)m_stages.size();
    if (totalStages <= 0) return InkHubAction::None;

    auto ensureVisible = [&]() {
        const std::vector<int> f = BuildFilteredIndices();
        const int fCount = (int)f.size();
        const int maxScroll = std::max(0, fCount - kHubVisRows);
        int curPos = 0;
        bool inList = false;
        for (int k = 0; k < fCount; ++k) {
            if (f[(size_t)k] == m_stageIndex) { curPos = k; inList = true; break; }
        }
        if (!inList && fCount > 0) {
            m_stageIndex = f[0];
            curPos = 0;
        }
        if (curPos < m_hubScroll) m_hubScroll = curPos;
        if (curPos >= m_hubScroll + kHubVisRows) m_hubScroll = curPos - kHubVisRows + 1;
        m_hubScroll = std::max(0, std::min(maxScroll, m_hubScroll));
    };
    ensureVisible();

    if (clicked && PointInRect(mx, my, 8.0f, 4.0f, 80.0f, 18.0f)) {
        audio.PlaySoundEffect("mouseup");
        return InkHubAction::GoLauncher;
    }

    // 4 Filter tabs inside left panel: ALL / RUN / PUZZLE / BOSS
    const float tabW = (kHubListW - 16.0f) / 4.0f;
    for (int t = 0; t < 4; ++t) {
        if (clicked && PointInRect(mx, my, kHubListX + 8.0f + (float)t * tabW, kHubFilterY, tabW, kHubFilterH)) {
            if (m_hubFilter != t) {
                SetHubFilter(t);
                audio.PlaySoundEffect("mouseover");
            }
            return InkHubAction::None;
        }
    }

    std::vector<int> filtered = BuildFilteredIndices();
    const int fCount = (int)filtered.size();
    const int maxScroll = std::max(0, fCount - kHubVisRows);

    for (int vis = 0; vis < kHubVisRows && (m_hubScroll + vis) < fCount; ++vis) {
        const int stageIdx = filtered[(size_t)(m_hubScroll + vis)];
        const float ry = kHubRowsTopY + (float)vis * kHubRowPitch;
        if (PointInRect(mx, my, kHubListX + 6.0f, ry, kHubListW - 16.0f, kHubRowH)) {
            if (allowHover) m_stageIndex = stageIdx;
            if (clicked) {
                audio.PlaySoundEffect("mouseup");
                outStageToStart = stageIdx;
                return InkHubAction::StartStage;
            }
        }
    }

    // Right floating Pantheon Boss Rush button (top-right of showcase) + bottom action buttons
    if (clicked && PointInRect(mx, my, 340.0f, 44.0f, 124.0f, 26.0f)) {
        audio.PlaySoundEffect("mouseup");
        return InkHubAction::StartBossRush;
    }
    if (clicked && PointInRect(mx, my, 214.0f, 240.0f, 114.0f, 34.0f)) {
        audio.PlaySoundEffect("mouseup");
        outStageToStart = m_stageIndex;
        return InkHubAction::StartStage;
    }
    if (clicked && PointInRect(mx, my, 334.0f, 240.0f, 68.0f, 34.0f)) {
        audio.PlaySoundEffect("mouseup");
        return InkHubAction::OpenEditor;
    }
    if (clicked && PointInRect(mx, my, 408.0f, 240.0f, 56.0f, 34.0f)) {
        audio.PlaySoundEffect("mouseup");
        return InkHubAction::OpenTuning;
    }

    int curPos = 0;
    for (int k = 0; k < fCount; ++k) {
        if (filtered[(size_t)k] == m_stageIndex) { curPos = k; break; }
    }

    if (WinPlatform::WasKeyPressed('Q') || WinPlatform::WasKeyPressed(VK_TAB)) {
        SetHubFilter((m_hubFilter + 1) % 4);
        audio.PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed) {
        curPos = (curPos + 1) % fCount;
        m_stageIndex = filtered[(size_t)curPos];
        ensureVisible();
        audio.PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed) {
        curPos = (curPos + fCount - 1) % fCount;
        m_stageIndex = filtered[(size_t)curPos];
        ensureVisible();
        audio.PlaySoundEffect("mouseover");
    } else if (wheel < -0.1f) {
        if (m_hubScroll < maxScroll) {
            m_hubScroll = std::min(maxScroll, m_hubScroll + 2);
            if (curPos < m_hubScroll) m_stageIndex = filtered[(size_t)m_hubScroll];
        } else if (curPos + 1 < fCount) {
            m_stageIndex = filtered[(size_t)(curPos + 1)];
        }
        audio.PlaySoundEffect("mouseover");
    } else if (wheel > 0.1f) {
        if (m_hubScroll > 0) {
            m_hubScroll = std::max(0, m_hubScroll - 2);
            if (curPos >= m_hubScroll + kHubVisRows) m_stageIndex = filtered[(size_t)(m_hubScroll + kHubVisRows - 1)];
        } else if (curPos > 0) {
            m_stageIndex = filtered[(size_t)(curPos - 1)];
        }
        audio.PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        audio.PlaySoundEffect("mouseup");
        outStageToStart = m_stageIndex;
        return InkHubAction::StartStage;
    } else if (WinPlatform::WasKeyPressed('R')) {
        audio.PlaySoundEffect("mouseup");
        return InkHubAction::StartBossRush;
    } else if (WinPlatform::WasKeyPressed('E')) {
        audio.PlaySoundEffect("mouseup");
        return InkHubAction::OpenEditor;
    } else if (WinPlatform::WasKeyPressed('J')) {
        audio.PlaySoundEffect("mouseup");
        return InkHubAction::OpenJukebox;
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || gp.backPressed) {
        audio.PlaySoundEffect("mouseup");
        return InkHubAction::GoLauncher;
    } else {
        for (int k = 0; k < 9 && k < totalStages; ++k) {
            if (WinPlatform::WasKeyPressed('1' + k)) {
                m_hubFilter = 0;
                m_stageIndex = k;
                ensureVisible();
                outStageToStart = k;
                return InkHubAction::StartStage;
            }
        }
        if (totalStages >= 10 && WinPlatform::WasKeyPressed('0')) {
            m_hubFilter = 0;
            m_stageIndex = 9;
            ensureVisible();
            outStageToStart = 9;
            return InkHubAction::StartStage;
        }
    }
    return InkHubAction::None;
}

void InkEditionSession::DrawMiniWandererBadge(float x, float y) {
    WinPlatform::DrawQuad(x, y, 13.0f, 14.0f, {0.361f, 0.882f, 0.902f, 0.78f});
    WinPlatform::DrawQuad(x + 1.0f, y + 1.0f, 11.0f, 12.0f, {0.090f, 0.071f, 0.125f, 0.98f});
    WinPlatform::DrawTriangle(x + 2.0f, y + 6.2f, x + 11.0f, y + 6.2f, x + 6.5f, y + 2.6f, {0.30f, 0.26f, 0.40f, 0.98f});
    WinPlatform::DrawTriangle(x + 2.2f, y + 7.6f, x + 6.0f, y + 6.8f, x + 5.6f, y + 9.2f, {1.000f, 0.310f, 0.416f, 1.0f});
    WinPlatform::DrawPolyQuad(x + 4.4f, y + 7.0f, {0.20f, 0.18f, 0.28f, 0.98f},
                              x + 8.6f, y + 7.0f, {0.20f, 0.18f, 0.28f, 0.98f},
                              x + 9.6f, y + 12.0f, {0.14f, 0.12f, 0.20f, 0.98f},
                              x + 3.4f, y + 12.0f, {0.14f, 0.12f, 0.20f, 0.98f});
    WinPlatform::DrawQuad(x + 5.4f, y + 6.3f, 4.0f, 1.2f, {0.361f, 0.882f, 0.902f, 1.0f});
}

void InkEditionSession::DrawHubContent(const World& world, const HgeFont& font, float uiAnimTimer, float baseW, float baseH) const {
    const float ox = (baseW - 480.0f) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(uiAnimTimer * 4.4f);
    const int stageCount = (int)m_stages.size();
    const int si = std::max(0, std::min(stageCount - 1, m_stageIndex));
    const auto& curSt = m_stages[(size_t)si];
    const bool isBossCur = IsBossStageId(curSt.stageId);
    const bool isPuzzleCur = IsPuzzleStageId(curSt.stageId);
    const InkStageRecord curRec = ((size_t)si < m_records.size()) ? m_records[(size_t)si] : InkStageRecord{};
    const UiTheme::SkinPalette& pal = UiTheme::GetPalette(m_uiSkin);

    // 1. Full-bleed dynamic mountain backdrop with theme-matched vignette scrim
    const Texture& stageBg = world.GetInkCyberBg(curSt.bgIdx);
    const Texture& fallbackBg = world.GetInkCyberBg(4);
    const Texture& bgTex = (stageBg.id != 0) ? stageBg : fallbackBg;
    if (bgTex.id != 0) {
        WinPlatform::DrawTexturedQuad(bgTex.id, 0.0f, 0.0f, baseW, baseH, 0.0f, 0.0f, 1.0f, 1.0f, {1.0f, 1.0f, 1.0f, 1.0f});
        WinPlatform::DrawGradientQuadH(0.0f, 0.0f, baseW * 0.78f, baseH,
                                       {pal.scrim.r, pal.scrim.g, pal.scrim.b, pal.isLight ? 0.82f : 0.80f},
                                       {pal.scrim.r, pal.scrim.g, pal.scrim.b, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, baseH * 0.30f, baseW, baseH * 0.70f,
                                      {pal.scrim.r, pal.scrim.g, pal.scrim.b, 0.0f},
                                      {pal.scrim.r, pal.scrim.g, pal.scrim.b, pal.isLight ? 0.72f : 0.90f});
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 52.0f,
                                      {pal.scrim.r, pal.scrim.g, pal.scrim.b, pal.isLight ? 0.42f : 0.56f},
                                      {pal.scrim.r, pal.scrim.g, pal.scrim.b, 0.0f});
    } else {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, baseH, pal.panelTop, pal.barBot);
    }
    // Subtle drifting ambient motes (warm cream/gold on dark, delicate jade/cream on light)
    for (int i = 0; i < 10; ++i) {
        float px = std::fmod((float)i * 64.0f + uiAnimTimer * (12.0f + (float)(i % 3) * 4.5f), baseW + 24.0f) - 12.0f;
        float py = std::fmod((float)i * 38.0f + std::sin(uiAnimTimer * 1.4f + (float)i) * 14.0f + baseH, baseH);
        float r = (i % 3 == 0) ? 2.4f : 1.7f;
        Color4 c = (i % 4 == 0)
            ? Color4{pal.gold.r, pal.gold.g, pal.gold.b, pal.isLight ? 0.24f : 0.34f}
            : (pal.isLight ? Color4{pal.accent.r, pal.accent.g, pal.accent.b, 0.16f} : Color4{pal.text.r, pal.text.g, pal.text.b, 0.30f});
        DrawInkSunDisc(px, py, r, c, {c.r, c.g, c.b, 0.0f});
    }

    // 2. Left Floating Chapter Panel
    const float lx = ox + kHubListX, ly = kHubListY, lw = kHubListW, lh = kHubListH;
    WinPlatform::DrawQuad(lx + 2.5f, ly + 3.5f, lw, lh, pal.shadow);
    WinPlatform::DrawQuad(lx, ly, lw, lh, pal.border);
    WinPlatform::DrawGradientQuad(lx + 1.0f, ly + 1.0f, lw - 2.0f, lh - 2.0f, pal.panelTop, pal.panelBot);
    WinPlatform::DrawQuad(lx + 1.0f, ly + 1.0f, lw - 2.0f, 1.5f, {pal.text.r, pal.text.g, pal.text.b, pal.isLight ? 0.08f : 0.16f});

    // Header: primary seal + CHAPTERS + cleared/total
    const int clearedCnt = GetClearedCount();
    WinPlatform::DrawQuad(lx + 9.0f, ly + 8.0f, 13.0f, 13.0f, pal.primary);
    WinPlatform::DrawQuad(lx + 9.0f, ly + 20.0f, 13.0f, 1.5f, pal.primaryBevel);
    const char* hdrSeal = Loc::L("I", "墨");
    float hsSc = FitFontScale(font, hdrSeal, Loc::IsZh() ? 0.185f : 0.16f, 10.0f, 10.0f);
    font.Render(lx + 15.5f - font.GetStringWidth(hdrSeal, hsSc) * 0.5f,
                ly + 14.0f - font.GetLineHeight(hsSc) * 0.5f, hdrSeal, hsSc, pal.primaryText);
    const char* listHdr = Loc::L("CHAPTERS", "关卡目录");
    float lhSc = FitFontScale(font, listHdr, 0.23f, 96.0f, 15.0f);
    font.Render(lx + 27.0f, ly + 14.0f - font.GetLineHeight(lhSc) * 0.5f, listHdr, lhSc, pal.text);
    char cntBuf[24];
    std::snprintf(cntBuf, sizeof(cntBuf), "%d/%d", clearedCnt, stageCount);
    float cntSc = FitFontScale(font, cntBuf, 0.195f, 44.0f, 14.0f);
    font.Render(lx + lw - 9.0f - font.GetStringWidth(cntBuf, cntSc),
                ly + 14.0f - font.GetLineHeight(cntSc) * 0.5f, cntBuf, cntSc, pal.gold);

    // Crisp accent->gold progress bar
    const float progFrac = (stageCount > 0) ? ((float)clearedCnt / (float)stageCount) : 0.0f;
    WinPlatform::DrawQuad(lx + 9.0f, ly + 23.5f, lw - 18.0f, 2.2f, pal.line);
    if (progFrac > 0.001f) {
        WinPlatform::DrawGradientQuadH(lx + 9.0f, ly + 23.5f, (lw - 18.0f) * progFrac, 2.2f,
                                       pal.accent, pal.gold);
    }

    // 4 Filter Tabs: ALL / RUN / PUZZLE / BOSS
    int runTotal = 0, puzzleTotal = 0, bossTotal = 0;
    for (const auto& s : m_stages) {
        if (IsBossStageId(s.stageId)) bossTotal++;
        else if (IsPuzzleStageId(s.stageId)) puzzleTotal++;
        else runTotal++;
    }
    char tabLbl[4][24];
    std::snprintf(tabLbl[0], sizeof(tabLbl[0]), Loc::L("ALL %d", "全 %d"), stageCount);
    std::snprintf(tabLbl[1], sizeof(tabLbl[1]), Loc::L("RUN %d", "跑 %d"), runTotal);
    std::snprintf(tabLbl[2], sizeof(tabLbl[2]), Loc::L("PZL %d", "谜 %d"), puzzleTotal);
    std::snprintf(tabLbl[3], sizeof(tabLbl[3]), Loc::L("BOS %d", "王 %d"), bossTotal);
    const float tabW = (lw - 16.0f) / 4.0f;
    for (int t = 0; t < 4; ++t) {
        const float tx = lx + 8.0f + (float)t * tabW;
        const bool act = (m_hubFilter == t);
        if (act) {
            const Color4 tabCol = (t == 3) ? pal.primary : ((t == 2) ? pal.gold : pal.accent);
            const Color4 tabTint{tabCol.r, tabCol.g, tabCol.b, pal.isLight ? 0.16f : 0.24f};
            WinPlatform::DrawQuad(tx + 1.0f, kHubFilterY, tabW - 2.0f, kHubFilterH, tabTint);
            WinPlatform::DrawQuad(tx + 2.0f, kHubFilterY + kHubFilterH - 2.0f, tabW - 4.0f, 2.0f, tabCol);
        }
        float tSc = FitFontScale(font, tabLbl[t], 0.165f, tabW - 3.0f, 12.0f);
        font.Render(tx + (tabW - font.GetStringWidth(tabLbl[t], tSc)) * 0.5f,
                    kHubFilterY + (kHubFilterH - font.GetLineHeight(tSc)) * 0.5f,
                    tabLbl[t], tSc, act ? pal.text : pal.mute);
    }
    WinPlatform::DrawQuad(lx + 8.0f, kHubFilterY + kHubFilterH + 0.5f, lw - 16.0f, 1.0f, pal.line);

    // 11 Sleek Borderless Rows
    const std::vector<int> filtered = BuildFilteredIndices();
    const int fCount = (int)filtered.size();
    const int maxScroll = std::max(0, fCount - kHubVisRows);
    const int clampedScroll = std::max(0, std::min(maxScroll, m_hubScroll));

    for (int vis = 0; vis < kHubVisRows && (clampedScroll + vis) < fCount; ++vis) {
        const int idx = filtered[(size_t)(clampedScroll + vis)];
        const auto& st = m_stages[(size_t)idx];
        const InkStageRecord rec = ((size_t)idx < m_records.size()) ? m_records[(size_t)idx] : InkStageRecord{};
        const bool sel = (idx == m_stageIndex);
        const bool isBossRow = IsBossStageId(st.stageId);
        const bool isPuzzleRow = IsPuzzleStageId(st.stageId);
        const float rrx = lx + 6.0f + (sel ? 2.0f : 0.0f);
        const float rry = kHubRowsTopY + (float)vis * kHubRowPitch;
        const float rrw = lw - 16.0f - (sel ? 2.0f : 0.0f);

        if (sel) {
            WinPlatform::DrawQuad(rrx + 1.0f, rry + 1.5f, rrw, kHubRowH, pal.shadow);
            const Color4 rowTint = isBossRow ? pal.primary : (isPuzzleRow ? pal.gold : pal.accent);
            const Color4 rowA = (isBossRow || isPuzzleRow)
                ? Color4{rowTint.r * 0.28f + pal.panelTop.r * 0.72f,
                         rowTint.g * 0.28f + pal.panelTop.g * 0.72f,
                         rowTint.b * 0.28f + pal.panelTop.b * 0.72f, 0.94f}
                : pal.rowSelA;
            WinPlatform::DrawGradientQuadH(rrx, rry, rrw, kHubRowH, rowA, pal.rowSelB);
            WinPlatform::DrawQuad(rrx, rry, 3.0f, kHubRowH,
                                  isBossRow ? pal.primary : (isPuzzleRow ? pal.gold : Color4{pal.accent.r, pal.accent.g, pal.accent.b, 0.85f + 0.15f * pulse}));
        } else {
            WinPlatform::DrawQuad(rrx + 4.0f, rry + kHubRowH, rrw - 6.0f, 0.8f, pal.line);
        }

        // Index
        char numBuf[8];
        std::snprintf(numBuf, sizeof(numBuf), "%02d", idx + 1);
        float nSc = FitFontScale(font, numBuf, 0.19f, 18.0f, 13.0f);
        font.Render(rrx + 7.0f, rry + (kHubRowH - font.GetLineHeight(nSc)) * 0.5f,
                    numBuf, nSc, sel ? (isBossRow ? pal.primary : (isPuzzleRow ? pal.gold : pal.accent)) : pal.mute);

        // Clean 2-char stage title
        const char* sTag = Loc::L(st.tagEn, st.tagZh);
        float stSc = FitFontScale(font, sTag, 0.225f, 74.0f, 14.0f);
        font.Render(rrx + 28.0f, rry + (kHubRowH - font.GetLineHeight(stSc)) * 0.5f,
                    sTag, stSc, sel ? pal.text : pal.sub);

        // Compact Boss / Puzzle stamp in ALL tab
        if ((isBossRow || isPuzzleRow) && m_hubFilter == 0) {
            const char* bTag = isBossRow ? Loc::L("B", "王") : Loc::L("P", "谜");
            const Color4 stampBg = isBossRow ? pal.primary : pal.gold;
            const Color4 stampFg = isBossRow ? pal.primaryText : Color4{0.08f, 0.06f, 0.04f, 1.0f};
            float btSc = FitFontScale(font, bTag, 0.155f, 14.0f, 11.0f);
            float bxDot = rrx + 100.0f;
            WinPlatform::DrawQuad(bxDot, rry + 3.5f, 11.0f, 10.5f, {stampBg.r, stampBg.g, stampBg.b, sel ? 1.0f : 0.82f});
            font.Render(bxDot + (11.0f - font.GetStringWidth(bTag, btSc)) * 0.5f,
                        rry + (kHubRowH - font.GetLineHeight(btSc)) * 0.5f,
                        bTag, btSc, stampFg);
        }

        // Right status: gold/accent gem + best time
        if (rec.cleared) {
            Color4 diaCol = (rec.bestStars >= 4) ? pal.gold : pal.accent;
            WinPlatform::DrawRotatedQuad(rrx + rrw - 42.0f, rry + kHubRowH * 0.5f, 5.2f, 5.2f, 45.0f, diaCol);
            char btBuf[16];
            std::snprintf(btBuf, sizeof(btBuf), "%.1fs", rec.bestTime);
            float btSc = FitFontScale(font, btBuf, 0.175f, 34.0f, 12.0f);
            font.Render(rrx + rrw - 4.0f - font.GetStringWidth(btBuf, btSc),
                        rry + (kHubRowH - font.GetLineHeight(btSc)) * 0.5f,
                        btBuf, btSc, (rec.bestStars >= 4) ? pal.gold : pal.sub);
        } else {
            WinPlatform::DrawQuad(rrx + rrw - 43.2f, rry + kHubRowH * 0.5f - 1.2f, 2.4f, 2.4f, pal.mute);
            const char* dashTxt = "--";
            float dSc = FitFontScale(font, dashTxt, 0.17f, 24.0f, 11.0f);
            font.Render(rrx + rrw - 6.0f - font.GetStringWidth(dashTxt, dSc),
                        rry + (kHubRowH - font.GetLineHeight(dSc)) * 0.5f,
                        dashTxt, dSc, pal.mute);
        }
    }

    // Crisp slim scrollbar
    if (fCount > kHubVisRows) {
        const float trX = lx + lw - 6.5f, trY = kHubRowsTopY + 1.0f, trW = 2.6f, trH = kHubVisRows * kHubRowPitch - 3.0f;
        WinPlatform::DrawQuad(trX, trY, trW, trH, pal.line);
        const float thumbH = std::max(18.0f, trH * ((float)kHubVisRows / (float)fCount));
        const float frac = (maxScroll > 0) ? ((float)clampedScroll / (float)maxScroll) : 0.0f;
        WinPlatform::DrawQuad(trX, trY + (trH - thumbH) * frac, trW, thumbH, pal.accent);
    }

    // 3. Right Floating Chapter Showcase over stage backdrop
    const float rx = ox + 214.0f;
    const float rw = 250.0f;

    char badgeBuf[48];
    std::snprintf(badgeBuf, sizeof(badgeBuf), "%s  ·  %s",
                  Loc::L(curSt.nameEn, curSt.nameZh),
                  isBossCur ? Loc::L("BOSS DUEL", "首领战")
                            : (isPuzzleCur ? Loc::L("PUZZLE", "解谜关") : Loc::L("CHAPTER", "跑酷关")));
    const Color4 badgeAcc = isBossCur ? pal.primary : (isPuzzleCur ? pal.gold : pal.accent);
    float bgSc = FitFontScale(font, badgeBuf, 0.195f, 104.0f, 14.0f);
    float bgW = font.GetStringWidth(badgeBuf, bgSc) + 16.0f;
    WinPlatform::DrawQuad(rx + 1.5f, 48.0f, bgW, 17.5f, pal.shadow);
    WinPlatform::DrawQuad(rx, 46.0f, bgW, 17.5f, {pal.cardTop.r, pal.cardTop.g, pal.cardTop.b, 0.90f});
    WinPlatform::DrawQuad(rx, 46.0f, 2.8f, 17.5f, badgeAcc);
    font.Render(rx + 8.5f, 54.8f - font.GetLineHeight(bgSc) * 0.5f, badgeBuf, bgSc, pal.text);

    // Top-right Cyber-Ink 13-Boss Pantheon Rush card (试炼堂 [R])
    {
        const float px = ox + 340.0f, py = 44.0f, pw = 124.0f, ph = 26.0f;
        WinPlatform::DrawQuad(px + 1.5f, py + 2.5f, pw, ph, pal.shadow);
        WinPlatform::DrawQuad(px, py, pw, ph, pal.gold);
        WinPlatform::DrawGradientQuad(px + 1.2f, py + 1.2f, pw - 2.4f, ph - 2.4f, pal.primary, pal.primaryBot);
        WinPlatform::DrawQuad(px + 1.2f, py + 1.2f, pw - 2.4f, 1.2f, {1.0f, 1.0f, 1.0f, pal.isLight ? 0.25f : 0.42f});
        const char* pTxt = Loc::L("PANTHEON  [R]", "首领试炼堂 [R]");
        float ptSc = FitFontScale(font, pTxt, 0.195f, pw - 10.0f, 14.0f);
        font.Render(px + (pw - font.GetStringWidth(pTxt, ptSc)) * 0.5f,
                    py + 8.5f - font.GetLineHeight(ptSc) * 0.5f, pTxt, ptSc, pal.primaryText);
        char pSub[48];
        if (m_bossRushCleared) {
            int mins = (int)(m_bossRushBestTime / 60.0f);
            float secs = m_bossRushBestTime - (float)mins * 60.0f;
            std::snprintf(pSub, sizeof(pSub), m_bossRushNoDeath
                          ? Loc::L("BEST %02d:%04.1f NO-HIT", "最佳 %02d:%04.1f 无伤")
                          : Loc::L("BEST %02d:%04.1f · D%d", "最佳 %02d:%04.1f · 死%d"),
                          mins, secs, m_bossRushBestDeaths);
        } else {
            std::snprintf(pSub, sizeof(pSub), Loc::L("%d BOSS GAUNTLET", "%d 首领连战挑战"), (int)m_bossRushStages.size());
        }
        float psSc = FitFontScale(font, pSub, 0.150f, pw - 8.0f, 10.0f);
        font.Render(px + (pw - font.GetStringWidth(pSub, psSc)) * 0.5f,
                    py + 19.5f - font.GetLineHeight(psSc) * 0.5f, pSub, psSc, pal.gold);
    }

    // Boss HP crystal seals
    if (isBossCur) {
        int sealCnt = 5;
        if (curSt.stageId == 9)       sealCnt = 6;
        else if (curSt.stageId == 19) sealCnt = 7;
        else if (curSt.stageId == 20) sealCnt = 9;
        else if (curSt.stageId == 21) sealCnt = 8;
        else if (curSt.stageId == 22) sealCnt = 9;
        else if (curSt.stageId == 23) sealCnt = 11;
        else if (curSt.stageId == 24) sealCnt = 12;
        else if (curSt.stageId == 25) sealCnt = 10;
        else if (curSt.stageId == 26) sealCnt = 13;
        else if (curSt.stageId == 27) sealCnt = 12;
        else if (curSt.stageId == 37) sealCnt = 10;
        else if (curSt.stageId == 43) sealCnt = 11;
        const float sp = (sealCnt >= 12) ? 9.5f : 11.2f;
        for (int s = 0; s < sealCnt; ++s) {
            float sx = rx + 6.0f + (float)s * sp;
            float sy = 73.5f + std::sin(uiAnimTimer * 3.8f + (float)s * 0.7f) * 1.3f;
            WinPlatform::DrawRotatedQuad(sx, sy, 6.2f, 6.2f, 45.0f, pal.gold);
            WinPlatform::DrawRotatedQuad(sx, sy, 3.8f, 3.8f, 45.0f, pal.primary);
        }
    }

    // Bold floating hero title with crisp shadow (dark cream on dark themes, bright cream+dark outline shadow on light themes over mountain art)
    const char* heroTitle = Loc::L(curSt.tagEn, curSt.tagZh);
    const float heroScale = Loc::IsZh() ? 0.66f : 0.48f;
    float htSc = FitFontScale(font, heroTitle, heroScale, rw - 6.0f, 50.0f);
    float htY = 146.0f;
    font.Render(rx + 1.2f, htY + 1.5f, heroTitle, htSc, {0.03f, 0.02f, 0.06f, 0.80f});
    font.Render(rx, htY, heroTitle, htSc, pal.heroText);

    // Crisp ribbon underline
    WinPlatform::DrawGradientQuadH(rx, 195.0f, 156.0f, 2.2f, badgeAcc, {badgeAcc.r, badgeAcc.g, badgeAcc.b, 0.0f});

    // Gold / Best readout (keep legible over both light & dark right scrims)
    char statsLine[96];
    if (curRec.cleared) {
        std::snprintf(statsLine, sizeof(statsLine), Loc::L("GOLD %.1fs   ·   BEST %.2fs", "金牌 %.1fs   ·   最佳 %.2fs"),
                      curSt.goldTime, curRec.bestTime);
    } else {
        std::snprintf(statsLine, sizeof(statsLine), Loc::L("GOLD %.1fs   ·   3* %.1fs", "金牌 %.1fs   ·   3星 %.1fs"),
                      curSt.goldTime, curSt.star3Time);
    }
    float stLineSc = FitFontScale(font, statsLine, 0.21f, rw, 15.0f);
    const Color4 statsShadow = pal.isLight ? Color4{0.98f, 0.97f, 0.94f, 0.72f} : Color4{0.03f, 0.02f, 0.06f, 0.78f};
    const Color4 statsCol = pal.isLight ? pal.text : pal.gold;
    font.Render(rx + 0.9f, 202.9f, statsLine, stLineSc, statsShadow);
    font.Render(rx, 202.0f, statsLine, stLineSc, statsCol);

    float pillX = rx;
    if (curRec.noDeath) {
        const char* nh = Loc::L("NO-HIT", "无伤");
        WinPlatform::DrawQuad(pillX, 221.0f, 38.0f, 13.0f, pal.primaryBevel);
        WinPlatform::DrawQuad(pillX, 219.5f, 38.0f, 13.0f, pal.primary);
        float s = FitFontScale(font, nh, 0.16f, 34.0f, 10.5f);
        font.Render(pillX + (38.0f - font.GetStringWidth(nh, s)) * 0.5f,
                    226.0f - font.GetLineHeight(s) * 0.5f, nh, s, pal.primaryText);
        pillX += 42.0f;
    }
    if (curRec.allPearls) {
        const char* ap = Loc::L("PEARLS", "全珠");
        WinPlatform::DrawQuad(pillX, 221.0f, 38.0f, 13.0f, pal.accentBevel);
        WinPlatform::DrawQuad(pillX, 219.5f, 38.0f, 13.0f, pal.accent);
        float s = FitFontScale(font, ap, 0.16f, 34.0f, 10.5f);
        font.Render(pillX + (38.0f - font.GetStringWidth(ap, s)) * 0.5f,
                    226.0f - font.GetLineHeight(s) * 0.5f, ap, s, pal.accentText);
        pillX += 42.0f;
    }
    const char* ctrlHint = (pillX > rx)
        ? Loc::L("LMB/J SLASH · SHIFT DASH", "左键/J 斩 · Shift 闪")
        : Loc::L("A/D MOVE · SPACE JUMP · LMB/J SLASH · SHIFT DASH", "A/D 移动 · 空格 跳 · 左键/J 斩 · Shift 闪");
    float chSc = FitFontScale(font, ctrlHint, 0.175f, rx + rw - pillX, 13.0f);
    float chY = 226.0f - font.GetLineHeight(chSc) * 0.5f;
    font.Render(pillX + 0.8f, chY + 0.8f, ctrlHint, chSc,
                pal.isLight ? Color4{0.98f, 0.97f, 0.94f, 0.80f} : Color4{0.03f, 0.02f, 0.06f, 0.82f});
    font.Render(pillX, chY, ctrlHint, chSc,
                pal.isLight ? pal.text : Color4{pal.text.r * 0.90f, pal.text.g * 0.89f, pal.text.b * 0.96f, 0.95f});

    // Tactile Bevel Action Buttons (y = 240..274)
    WinPlatform::DrawQuad(ox + 214.0f, 242.5f, 114.0f, 34.0f, pal.primaryBevel);
    WinPlatform::DrawGradientQuad(ox + 214.0f, 240.0f, 114.0f, 33.0f, pal.primary, pal.primaryBot);
    WinPlatform::DrawQuad(ox + 214.0f, 240.0f, 114.0f, 1.5f, {1.0f, 1.0f, 1.0f, pal.isLight ? 0.25f : 0.45f});
    const char* playTxt = Loc::L("PLAY  [ENTER]", "开始  [回车]");
    float plSc = FitFontScale(font, playTxt, 0.245f, 102.0f, 22.0f);
    font.Render(ox + 214.0f + (114.0f - font.GetStringWidth(playTxt, plSc)) * 0.5f,
                240.0f + (33.0f - font.GetLineHeight(plSc)) * 0.5f, playTxt, plSc, pal.primaryText);

    WinPlatform::DrawQuad(ox + 334.0f, 242.0f, 68.0f, 33.5f, pal.shadow);
    WinPlatform::DrawQuad(ox + 334.0f, 240.0f, 68.0f, 33.0f, {pal.accent.r, pal.accent.g, pal.accent.b, 0.82f});
    WinPlatform::DrawQuad(ox + 335.2f, 241.2f, 65.6f, 30.6f, pal.cardTop);
    const char* editTxt = Loc::L("EDITOR [E]", "编辑 [E]");
    float edSc = FitFontScale(font, editTxt, 0.21f, 60.0f, 20.0f);
    font.Render(ox + 334.0f + (68.0f - font.GetStringWidth(editTxt, edSc)) * 0.5f,
                240.0f + (33.0f - font.GetLineHeight(edSc)) * 0.5f, editTxt, edSc, pal.accent);

    WinPlatform::DrawQuad(ox + 408.0f, 242.0f, 56.0f, 33.5f, pal.shadow);
    WinPlatform::DrawQuad(ox + 408.0f, 240.0f, 56.0f, 33.0f, pal.border);
    WinPlatform::DrawQuad(ox + 409.2f, 241.2f, 53.6f, 30.6f, pal.panelTop);
    const char* tuneTxt = Loc::L("TUNE [F5]", "调试 [F5]");
    float tnSc = FitFontScale(font, tuneTxt, 0.205f, 48.0f, 20.0f);
    font.Render(ox + 408.0f + (56.0f - font.GetStringWidth(tuneTxt, tnSc)) * 0.5f,
                240.0f + (33.0f - font.GetLineHeight(tnSc)) * 0.5f, tuneTxt, tnSc, pal.text);
}

void InkEditionSession::DrawPlayingHud(const World& world, const HgeFont& font, float baseW) const {
    const int mood = world.GetInkMood();
    const bool lightPaper = (mood == 0 || mood == 4 || mood == 5 || mood == 7 || mood == 8 || mood == 10);

    // Mood-matched soft edge scrims with subtle Cyber-Ink / daylight hairline accents
    if (mood == 13) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 32.0f,
                                      {0.05f, 0.04f, 0.13f, 0.78f}, {0.05f, 0.04f, 0.13f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 288.0f, baseW, 32.0f,
                                      {0.05f, 0.04f, 0.13f, 0.0f}, {0.05f, 0.04f, 0.13f, 0.78f});
        WinPlatform::DrawQuad(0.0f, 19.5f, baseW, 0.9f, {0.96f, 0.80f, 0.36f, 0.40f});
    } else if (mood == 12) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 32.0f,
                                      {0.09f, 0.03f, 0.02f, 0.82f}, {0.09f, 0.03f, 0.02f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 288.0f, baseW, 32.0f,
                                      {0.09f, 0.03f, 0.02f, 0.0f}, {0.09f, 0.03f, 0.02f, 0.82f});
        WinPlatform::DrawQuad(0.0f, 19.5f, baseW, 0.9f, {1.00f, 0.48f, 0.14f, 0.42f});
    } else if (mood == 11) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 32.0f,
                                      {0.02f, 0.11f, 0.16f, 0.78f}, {0.02f, 0.11f, 0.16f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 288.0f, baseW, 32.0f,
                                      {0.02f, 0.11f, 0.16f, 0.0f}, {0.02f, 0.11f, 0.16f, 0.78f});
        WinPlatform::DrawQuad(0.0f, 19.5f, baseW, 0.9f, {0.16f, 0.92f, 0.98f, 0.40f});
    } else if (mood == 10) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 32.0f,
                                      {0.91f, 0.96f, 0.92f, 0.86f}, {0.91f, 0.96f, 0.92f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 288.0f, baseW, 32.0f,
                                      {0.91f, 0.96f, 0.92f, 0.0f}, {0.91f, 0.96f, 0.92f, 0.82f});
        WinPlatform::DrawQuad(0.0f, 19.5f, baseW, 0.9f, {0.18f, 0.68f, 0.48f, 0.44f});
    } else if (mood == 9) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 32.0f,
                                      {0.07f, 0.04f, 0.14f, 0.76f}, {0.07f, 0.04f, 0.14f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 288.0f, baseW, 32.0f,
                                      {0.07f, 0.04f, 0.14f, 0.0f}, {0.07f, 0.04f, 0.14f, 0.76f});
        WinPlatform::DrawQuad(0.0f, 19.5f, baseW, 0.9f, {0.88f, 0.44f, 1.0f, 0.44f});
    } else if (mood == 8) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 32.0f,
                                      {0.98f, 0.95f, 0.86f, 0.88f}, {0.98f, 0.95f, 0.86f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 288.0f, baseW, 32.0f,
                                      {0.98f, 0.95f, 0.86f, 0.0f}, {0.98f, 0.95f, 0.86f, 0.84f});
        WinPlatform::DrawQuad(0.0f, 19.5f, baseW, 0.9f, {0.82f, 0.60f, 0.14f, 0.48f});
    } else if (mood == 7) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 32.0f,
                                      {0.92f, 0.97f, 1.0f, 0.86f}, {0.92f, 0.97f, 1.0f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 288.0f, baseW, 32.0f,
                                      {0.92f, 0.97f, 1.0f, 0.0f}, {0.92f, 0.97f, 1.0f, 0.84f});
        WinPlatform::DrawQuad(0.0f, 19.5f, baseW, 0.9f, {0.18f, 0.74f, 0.92f, 0.44f});
    } else if (mood == 4) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 32.0f,
                                      {0.97f, 0.95f, 0.88f, 0.88f}, {0.97f, 0.95f, 0.88f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 288.0f, baseW, 32.0f,
                                      {0.97f, 0.95f, 0.88f, 0.0f}, {0.97f, 0.95f, 0.88f, 0.84f});
        WinPlatform::DrawQuad(0.0f, 19.5f, baseW, 0.9f, {0.86f, 0.66f, 0.18f, 0.42f});
    } else if (mood == 5) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 32.0f,
                                      {0.99f, 0.92f, 0.92f, 0.86f}, {0.99f, 0.92f, 0.92f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 288.0f, baseW, 32.0f,
                                      {0.99f, 0.92f, 0.92f, 0.0f}, {0.99f, 0.92f, 0.92f, 0.82f});
        WinPlatform::DrawQuad(0.0f, 19.5f, baseW, 0.9f, {0.88f, 0.34f, 0.48f, 0.38f});
    } else if (mood == 6) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 32.0f,
                                      {0.03f, 0.16f, 0.16f, 0.72f}, {0.03f, 0.16f, 0.16f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 288.0f, baseW, 32.0f,
                                      {0.03f, 0.16f, 0.16f, 0.0f}, {0.03f, 0.16f, 0.16f, 0.72f});
        WinPlatform::DrawQuad(0.0f, 19.5f, baseW, 0.9f, {0.22f, 0.98f, 0.78f, 0.40f});
    } else if (mood == 3) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 32.0f,
                                      {0.08f, 0.02f, 0.05f, 0.80f}, {0.08f, 0.02f, 0.05f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 288.0f, baseW, 32.0f,
                                      {0.08f, 0.02f, 0.05f, 0.0f}, {0.08f, 0.02f, 0.05f, 0.82f});
        WinPlatform::DrawQuad(0.0f, 20.0f, baseW, 0.8f, {1.0f, 0.18f, 0.34f, 0.28f});
    } else if (mood == 2) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 30.0f,
                                      {0.03f, 0.06f, 0.12f, 0.76f}, {0.03f, 0.06f, 0.12f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 290.0f, baseW, 30.0f,
                                      {0.03f, 0.06f, 0.12f, 0.0f}, {0.03f, 0.06f, 0.12f, 0.78f});
        WinPlatform::DrawQuad(0.0f, 19.5f, baseW, 0.8f, {0.10f, 0.96f, 1.0f, 0.28f});
    } else if (mood == 1) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 32.0f,
                                      {0.10f, 0.05f, 0.12f, 0.76f}, {0.10f, 0.05f, 0.12f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 288.0f, baseW, 32.0f,
                                      {0.10f, 0.05f, 0.12f, 0.0f}, {0.10f, 0.05f, 0.12f, 0.78f});
        WinPlatform::DrawQuad(0.0f, 19.5f, baseW, 0.8f, {1.0f, 0.30f, 0.58f, 0.26f});
    } else {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 34.0f,
                                      {0.96f, 0.94f, 0.88f, 0.92f}, {0.96f, 0.94f, 0.88f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 286.0f, baseW, 34.0f,
                                      {0.96f, 0.94f, 0.88f, 0.0f}, {0.96f, 0.94f, 0.88f, 0.90f});
        WinPlatform::DrawQuad(0.0f, 19.5f, baseW, 0.8f, {0.08f, 0.78f, 0.86f, 0.28f});
    }

    const Color4 inkMain   = lightPaper ? Color4{0.10f, 0.11f, 0.10f, 0.98f} : Color4{0.95f, 0.97f, 1.0f, 0.94f};
    const Color4 inkRed    = lightPaper ? Color4{0.74f, 0.14f, 0.10f, 0.98f} : Color4{1.0f, 0.78f, 0.70f, 0.94f};
    const Color4 inkPine   = lightPaper ? Color4{0.12f, 0.36f, 0.28f, 0.98f} : Color4{0.48f, 1.0f, 0.64f, 0.96f};
    const Color4 inkMuted  = lightPaper ? Color4{0.26f, 0.28f, 0.27f, 0.72f} : Color4{0.76f, 0.82f, 0.88f, 0.60f};
    const Color4 sepCol    = lightPaper ? Color4{0.20f, 0.20f, 0.18f, 0.36f} : Color4{1.0f, 1.0f, 1.0f, 0.28f};
    auto drawSep = [&](float x) { WinPlatform::DrawQuad(x, 6.8f, 0.8f, 7.2f, sepCol); };

    // Top-left stage label, pace diamond, timer, deaths, and cinnabar pearl count
    float cx = 7.0f;
    char inkBuf[48];
    if (m_bossRushActive) {
        const bool tightHdr = (baseW <= 490.0f);
        std::snprintf(inkBuf, sizeof(inkBuf), Loc::L("PANTHEON %d/%d", "试炼 %d/%d"),
                      m_bossRushIndex + 1, std::max(1, (int)m_bossRushStages.size()));
        float bTw = 0.0f;
        const float maxBadgeTw = tightHdr ? 58.0f : 72.0f;
        FitFontScale(font, inkBuf, tightHdr ? 0.185f : 0.195f, maxBadgeTw, 14.0f, &bTw);
        const float badgeW = bTw + 8.0f;
        WinPlatform::DrawQuad(cx - 2.0f, 3.0f, badgeW, 14.0f, {0.72f, 0.14f, 0.18f, 0.90f});
        WinPlatform::DrawQuad(cx - 2.0f, 16.0f, badgeW, 1.2f, {1.0f, 0.86f, 0.30f, 0.96f});
        DrawInkHudText(font, cx + 2.0f, 3.0f, 14.0f, inkBuf, tightHdr ? 0.185f : 0.195f, {1.0f, 0.96f, 0.84f, 1.0f}, false, maxBadgeTw);
        cx += badgeW + (tightHdr ? 2.5f : 4.0f);
        drawSep(cx); cx += (tightHdr ? 4.0f : 6.0f);
        int mins = (int)(m_bossRushTime / 60.0f);
        float secs = m_bossRushTime - (float)mins * 60.0f;
        char rtBuf[32];
        std::snprintf(rtBuf, sizeof(rtBuf), "%02d:%04.1f", mins, secs);
        cx += DrawInkHudText(font, cx, 3.0f, 14.0f, rtBuf, tightHdr ? 0.185f : 0.20f, lightPaper ? inkRed : Color4{1.0f, 0.90f, 0.32f, 0.98f}, lightPaper, tightHdr ? 48.0f : 60.0f) + (tightHdr ? 4.0f : 7.0f);
        drawSep(cx); cx += (tightHdr ? 4.0f : 6.0f);
        char rdBuf[24];
        std::snprintf(rdBuf, sizeof(rdBuf), "D %d", m_bossRushDeaths);
        DrawInkHudText(font, cx, 3.0f, 14.0f, rdBuf, tightHdr ? 0.18f : 0.195f, inkMain, lightPaper, 32.0f);
    } else {
        if (m_customPlaytest) {
            std::string dn = m_customDisplayName.empty() ? Loc::L("LEVEL", "关卡") : m_customDisplayName;
            if (dn.size() > 9) dn = dn.substr(0, 8) + ".";
            std::snprintf(inkBuf, sizeof(inkBuf), Loc::L("CUST:%s", "自制:%s"), dn.c_str());
        } else {
            std::snprintf(inkBuf, sizeof(inkBuf), Loc::L("INK %d", "水墨 %d"), m_stageIndex + 1);
        }
        cx += DrawInkHudText(font, cx, 3.0f, 14.0f, inkBuf, 0.20f, inkMain, lightPaper, 96.0f) + 6.0f;
        drawSep(cx); cx += 6.0f;

        float t = world.GetLevelTime();
        char tBuf[32];
        Color4 tCol = inkMain;
        if (t <= world.GetStarTimeGold()) {
            WinPlatform::DrawRotatedQuad(cx + 4.5f, 10.0f, 7.2f, 7.2f, 45.0f, {0.14f, 0.14f, 0.13f, 0.90f});
            WinPlatform::DrawRotatedQuad(cx + 4.5f, 10.0f, 5.4f, 5.4f, 45.0f, {0.88f, 0.66f, 0.18f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx + 4.5f, 10.0f, 2.4f, 2.4f, 45.0f, {0.86f, 0.18f, 0.12f, 0.96f});
            cx += 12.0f;
            tCol = lightPaper ? inkRed : Color4{1.0f, 0.90f, 0.30f, 0.98f};
            std::snprintf(tBuf, sizeof(tBuf), "%.1f/%.1f", t, world.GetStarTimeGold());
        } else if (t <= world.GetStarTime3()) {
            WinPlatform::DrawRotatedQuad(cx + 4.5f, 10.0f, 6.8f, 6.8f, 45.0f, {0.14f, 0.14f, 0.13f, 0.86f});
            WinPlatform::DrawRotatedQuad(cx + 4.5f, 10.0f, 4.8f, 4.8f, 45.0f, {0.22f, 0.56f, 0.46f, 0.96f});
            cx += 11.0f;
            tCol = inkPine;
            std::snprintf(tBuf, sizeof(tBuf), "%.1f/%.0f", t, world.GetStarTime3());
        } else if (t <= world.GetStarTime2()) {
            WinPlatform::DrawRotatedQuad(cx + 4.5f, 10.0f, 6.4f, 6.4f, 45.0f, {0.14f, 0.14f, 0.13f, 0.84f});
            WinPlatform::DrawRotatedQuad(cx + 4.5f, 10.0f, 4.4f, 4.4f, 45.0f, {0.82f, 0.60f, 0.22f, 0.96f});
            cx += 11.0f;
            tCol = lightPaper ? inkRed : Color4{1.0f, 0.86f, 0.36f, 0.95f};
            std::snprintf(tBuf, sizeof(tBuf), "%.1f/%.0f", t, world.GetStarTime2());
        } else {
            std::snprintf(tBuf, sizeof(tBuf), "%.1fs", t);
        }
        cx += DrawInkHudText(font, cx, 3.0f, 14.0f, tBuf, 0.20f, tCol, lightPaper, 76.0f) + 7.0f;
        drawSep(cx); cx += 6.0f;

        char dBuf[24];
        std::snprintf(dBuf, sizeof(dBuf), "D %d", world.GetDeaths());
        cx += DrawInkHudText(font, cx, 3.0f, 14.0f, dBuf, 0.195f, inkMain, lightPaper, 36.0f) + 7.0f;

        if (world.GetTotalCollectibles() > 0) {
            drawSep(cx); cx += 6.0f;
            WinPlatform::DrawRotatedQuad(cx + 5.0f, 10.0f, 7.6f, 7.6f, 45.0f, {0.90f, 0.68f, 0.24f, 0.88f});
            WinPlatform::DrawRotatedQuad(cx + 5.0f, 10.0f, 5.4f, 5.4f, 0.0f, {0.88f, 0.17f, 0.11f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx + 5.0f, 10.0f, 5.2f, 5.2f, 45.0f, {0.88f, 0.17f, 0.11f, 0.98f});
            WinPlatform::DrawQuad(cx + 3.4f, 8.2f, 1.6f, 1.6f, {1.0f, 0.90f, 0.56f, 0.92f});
            cx += 12.0f;
            char mBuf[24];
            std::snprintf(mBuf, sizeof(mBuf), "%d/%d", world.GetCollected(), world.GetTotalCollectibles());
            DrawInkHudText(font, cx, 3.0f, 14.0f, mBuf, 0.20f, lightPaper ? inkRed : Color4{1.0f, 0.94f, 0.46f, 0.96f}, lightPaper, 42.0f);
        }
    }

    // Top-center Boss Seal Tracker during all 5 Boss duels (with sleek obsidian pill for bright-arena legibility)
    if (world.IsInkBossActive() && world.GetInkBossHp() > 0) {
        const float midX = baseW * 0.5f;
        const int maxHp = std::max(1, world.GetInkBossMaxHp());
        const int hp = std::max(0, std::min(maxHp, world.GetInkBossHp()));
        const int bType = world.GetInkBossType();
        const char* bTitle = (bType == 1) ? Loc::L("ARCHON", "墨傀")
                           : (bType == 2) ? Loc::L("FAN", "扇客")
                           : (bType == 3) ? Loc::L("WEAVER", "蛛姬")
                           : (bType == 4) ? Loc::L("SHOGUN", "天尊")
                           : (bType == 5) ? Loc::L("DICE", "骰魔")
                           : (bType == 6) ? Loc::L("DRAKE", "龙辇")
                           : (bType == 7) ? Loc::L("OPERA", "傀师")
                           : (bType == 8) ? Loc::L("LOTUS", "毒莲")
                           : (bType == 9) ? Loc::L("GALLEON", "妖舰")
                           : (bType == 10)? Loc::L("TWINS", "双煞")
                           : (bType == 11)? Loc::L("DRUM", "鼓魔")
                           : (bType == 12)? Loc::L("MIRROR", "镜剑")
                                          : Loc::L("BLADE", "剑魔");
        Color4 titleCol{1.0f, 0.84f, 0.68f, 0.98f};
        Color4 outerCol{0.96f, 0.76f, 0.28f, 0.96f};
        Color4 innerCol{0.90f, 0.16f, 0.12f, 0.98f};
        if (bType == 1) { titleCol = {0.42f, 0.96f, 1.0f, 0.98f}; outerCol = {0.14f, 0.96f, 1.0f, 0.98f}; innerCol = {1.0f, 0.22f, 0.44f, 0.98f}; }
        else if (bType == 2) { titleCol = {1.0f, 0.64f, 0.80f, 0.98f}; outerCol = {0.14f, 0.96f, 1.0f, 0.98f}; innerCol = {1.0f, 0.30f, 0.56f, 0.98f}; }
        else if (bType == 3) { titleCol = {0.92f, 0.68f, 1.0f, 0.98f}; outerCol = {0.90f, 0.44f, 1.0f, 0.98f}; innerCol = {0.98f, 0.80f, 0.30f, 0.98f}; }
        else if (bType == 4) { titleCol = {1.0f, 0.88f, 0.46f, 0.98f}; outerCol = {0.98f, 0.78f, 0.24f, 0.98f}; innerCol = {0.94f, 0.18f, 0.16f, 0.98f}; }
        else if (bType == 5) { titleCol = {1.0f, 0.56f, 0.86f, 0.98f}; outerCol = {1.0f, 0.24f, 0.72f, 0.98f}; innerCol = {0.98f, 0.84f, 0.28f, 0.98f}; }
        else if (bType == 6) { titleCol = {1.0f, 0.72f, 0.36f, 0.98f}; outerCol = {1.0f, 0.50f, 0.16f, 0.98f}; innerCol = {0.14f, 0.96f, 1.0f, 0.98f}; }
        else if (bType == 7) { titleCol = {0.42f, 0.98f, 0.74f, 0.98f}; outerCol = {0.98f, 0.80f, 0.24f, 0.98f}; innerCol = {0.20f, 0.94f, 0.66f, 0.98f}; }
        else if (bType == 8) { titleCol = {0.48f, 1.0f, 0.72f, 0.98f}; outerCol = {0.13f, 0.94f, 0.53f, 0.98f}; innerCol = {1.0f, 0.16f, 0.41f, 0.98f}; }
        else if (bType == 9) { titleCol = {0.46f, 0.94f, 1.0f, 0.98f}; outerCol = {0.09f, 0.92f, 1.0f, 0.98f}; innerCol = {0.72f, 0.30f, 1.0f, 0.98f}; }
        else if (bType == 12) { titleCol = {0.82f, 0.96f, 1.0f, 0.98f}; outerCol = {0.98f, 0.84f, 0.34f, 0.98f}; innerCol = {0.22f, 0.88f, 1.0f, 0.98f}; }
        const UiTheme::SkinPalette& pal = UiTheme::GetPalette(m_uiSkin);
        const InkBossState& bs = world.GetInkState().boss;
        const float delayedHp = std::max((float)hp, std::min((float)maxHp, bs.delayedHp));
        const float spacing = (maxHp >= 13) ? 7.6f : ((maxHp >= 11) ? 8.2f : ((maxHp >= 9) ? 10.0f : ((maxHp >= 8) ? 11.2f : 12.2f)));
        const float extraGap = (bType == 10) ? 10.0f : 0.0f;
        const float pillW = std::max(108.0f, (float)maxHp * spacing + 22.0f + extraGap);
        WinPlatform::DrawQuad(midX - pillW * 0.5f, 1.5f, pillW, 27.0f, {pal.barTop.r, pal.barTop.g, pal.barTop.b, 0.88f});
        // Continuous Boss Delayed Damage Bar along pill base (viscous white/crimson chunk draining toward live HP!)
        const float barX = midX - pillW * 0.5f + 5.0f;
        const float barW = pillW - 10.0f;
        const float barY = 25.4f;
        const float barH = 2.6f;
        const float liveFrac = std::max(0.0f, std::min(1.0f, (float)hp / (float)maxHp));
        const float delayFrac = std::max(liveFrac, std::min(1.0f, delayedHp / (float)maxHp));
        WinPlatform::DrawQuad(barX, barY, barW, barH, {0.04f, 0.05f, 0.08f, 0.82f});
        if (delayFrac > liveFrac + 0.002f) {
            const Color4 trailCol = (bs.delayedHpHold > 0.01f)
                ? Color4{1.0f, 0.96f, 0.88f, 0.98f}
                : Color4{1.0f, 0.42f, 0.36f, 0.96f};
            WinPlatform::DrawQuad(barX + barW * liveFrac, barY, barW * (delayFrac - liveFrac), barH, trailCol);
        }
        WinPlatform::DrawQuad(barX, barY, barW * liveFrac, barH, innerCol);
        float btW = 0.0f;
        float btSc = FitFontScale(font, bTitle, 0.18f, pillW - 10.0f, 11.0f, &btW);
        DrawInkHudText(font, midX - btW * 0.5f, 1.8f, 11.0f, bTitle, btSc, pal.text, pal.isLight, pillW - 10.0f);
        const float dOut = (maxHp >= 11) ? 6.6f : 8.0f;
        const float dIn  = (maxHp >= 11) ? 4.4f : 5.4f;
        const float dOff = (maxHp >= 11) ? 5.6f : 6.8f;
        if (bType == 10) {
            // Dual-color segmented tracker: 6 Crimson (赤刃) | gold divider | 6 Glacier-Cyan (青鸢)
            const int mMax = std::max(1, world.GetInkBossMainMaxHp());
            const int mHp  = std::max(0, std::min(mMax, world.GetInkBossMainHp()));
            const int tMax = std::max(1, world.GetInkBossTwinMaxHp());
            const int tHp  = std::max(0, std::min(tMax, world.GetInkBossTwinHp()));
            const float sy = 19.2f;
            const float leftEnd = midX - 8.0f;
            const float rightStart = midX + 8.0f;
            WinPlatform::DrawQuad(midX - 0.6f, 15.5f, 1.2f, 7.2f, pal.gold);
            for (int i = 0; i < mMax; ++i) {
                const float sx = leftEnd - (float)(mMax - 1 - i) * spacing;
                if (i < mHp) {
                    WinPlatform::DrawRotatedQuad(sx, sy, dOut, dOut, 45.0f, pal.gold);
                    WinPlatform::DrawRotatedQuad(sx, sy, dIn, dIn, 45.0f, { 1.0f, 0.22f, 0.36f, 1.0f });
                    WinPlatform::DrawQuad(sx - 0.8f, sy - 0.8f, 1.6f, 1.6f, { 1.0f, 0.98f, 0.94f, 1.0f });
                } else {
                    WinPlatform::DrawRotatedQuad(sx, sy, dOff, dOff, 45.0f, pal.line);
                    WinPlatform::DrawRotatedQuad(sx, sy, dIn - 1.0f, dIn - 1.0f, 45.0f, {pal.barTop.r, pal.barTop.g, pal.barTop.b, 0.90f});
                }
            }
            for (int i = 0; i < tMax; ++i) {
                const float sx = rightStart + (float)i * spacing;
                if (i < tHp) {
                    WinPlatform::DrawRotatedQuad(sx, sy, dOut, dOut, 45.0f, pal.gold);
                    WinPlatform::DrawRotatedQuad(sx, sy, dIn, dIn, 45.0f, { 0.18f, 0.96f, 1.0f, 1.0f });
                    WinPlatform::DrawQuad(sx - 0.8f, sy - 0.8f, 1.6f, 1.6f, { 1.0f, 0.99f, 0.96f, 1.0f });
                } else {
                    WinPlatform::DrawRotatedQuad(sx, sy, dOff, dOff, 45.0f, pal.line);
                    WinPlatform::DrawRotatedQuad(sx, sy, dIn - 1.0f, dIn - 1.0f, 45.0f, {pal.barTop.r, pal.barTop.g, pal.barTop.b, 0.90f});
                }
            }
        } else {
            const float startX = midX - (float)(maxHp - 1) * spacing * 0.5f;
            for (int i = 0; i < maxHp; ++i) {
                float sx = startX + (float)i * spacing;
                float sy = 19.2f;
                if (i < hp) {
                    WinPlatform::DrawRotatedQuad(sx, sy, dOut, dOut, 45.0f, pal.gold);
                    WinPlatform::DrawRotatedQuad(sx, sy, dIn, dIn, 45.0f, pal.primary);
                    WinPlatform::DrawQuad(sx - 0.8f, sy - 0.8f, 1.6f, 1.6f, pal.primaryText);
                } else if ((float)i < delayedHp) {
                    const float df = std::max(0.0f, std::min(1.0f, delayedHp - (float)i));
                    const Color4 dTrail = (bs.delayedHpHold > 0.01f)
                        ? Color4{1.0f, 0.96f, 0.88f, 0.92f}
                        : Color4{1.0f, 0.44f, 0.36f, 0.85f * df};
                    WinPlatform::DrawRotatedQuad(sx, sy, dOut * (0.72f + 0.28f * df), dOut * (0.72f + 0.28f * df), 45.0f, dTrail);
                } else {
                    WinPlatform::DrawRotatedQuad(sx, sy, dOff, dOff, 45.0f, pal.line);
                    WinPlatform::DrawRotatedQuad(sx, sy, dIn - 1.0f, dIn - 1.0f, 45.0f, {pal.barTop.r, pal.barTop.g, pal.barTop.b, 0.90f});
                }
            }
        }
    }

    // 120 BPM Rhythm Beat Rail HUD during Boss #12 (鼓魔 / DRUM)
    if (world.IsInkBossActive() && world.GetInkBossHp() > 0 && world.GetInkBossType() == 11) {
        const float midX = baseW * 0.5f;
        const float railY = 308.0f;
        const float halfW = 76.0f;
        const float beatFrac = std::fmod(world.GetInkBossBeatClock(), 0.50f) / 0.50f;
        const float bp = world.GetInkBossBeatPulse();
        // Subtle rhythmic screen-edge pulse frame
        if (bp > 0.04f) {
            const Color4 edgeC{ 1.0f, 0.78f, 0.24f, 0.22f * bp };
            WinPlatform::DrawQuad(0.0f, 0.0f, baseW, 2.5f, edgeC);
            WinPlatform::DrawQuad(0.0f, 317.5f, baseW, 2.5f, edgeC);
            WinPlatform::DrawQuad(0.0f, 0.0f, 2.5f, 320.0f, edgeC);
            WinPlatform::DrawQuad(baseW - 2.5f, 0.0f, 2.5f, 320.0f, edgeC);
        }
        // Sleek frosted center rhythm track
        WinPlatform::DrawQuad(midX - halfW - 4.0f, railY - 6.5f, halfW * 2.0f + 8.0f, 13.0f, { 0.05f, 0.04f, 0.08f, 0.80f });
        WinPlatform::DrawQuad(midX - halfW, railY - 0.8f, halfW * 2.0f, 1.6f, { 0.98f, 0.80f, 0.24f, 0.34f });
        // Converging twin beat pips (2 beats visible per side -> meet at center on exact downbeat!)
        for (int k = 0; k < 2; ++k) {
            const float distFrac = (1.0f - beatFrac + (float)k) * 0.50f;
            if (distFrac > 1.0f) continue;
            const float offX = distFrac * halfW;
            const float aPip = 1.0f - distFrac * 0.65f;
            const Color4 pipC = (k == 0) ? Color4{ 0.16f, 0.86f, 1.0f, aPip } : Color4{ 0.98f, 0.78f, 0.24f, aPip * 0.75f };
            WinPlatform::DrawQuad(midX - offX - 1.5f, railY - 4.0f, 3.0f, 8.0f, pipC);
            WinPlatform::DrawQuad(midX + offX - 1.5f, railY - 4.0f, 3.0f, 8.0f, pipC);
        }
        // Pulsing central Taiko beat jewel
        const float dia = 7.5f + bp * 3.8f;
        WinPlatform::DrawRotatedQuad(midX, railY, dia + 2.2f, dia + 2.2f, 45.0f, { 0.04f, 0.03f, 0.06f, 0.95f });
        WinPlatform::DrawRotatedQuad(midX, railY, dia, dia, 45.0f, { 1.0f, 0.80f, 0.26f, 0.98f });
        WinPlatform::DrawRotatedQuad(midX, railY, dia * 0.5f, dia * 0.5f, 45.0f, { 1.0f, 0.24f, 0.36f, 0.98f });
    }

    // Bottom-left: Theme-harmonized sleek frosted skill badge pill with adaptive KB/Mouse/Gamepad prompts
    const bool zh = Loc::IsZh();
    const std::string dashPrompt = g_inkInputCfg ? g_inkInputCfg->GetPromptLabel(InputAction::DashSpecial, zh) : std::string("SHIFT");
    const std::string slashPrompt = g_inkInputCfg ? g_inkInputCfg->GetPromptLabel(InputAction::SlashAttack, zh) : std::string(zh ? "左键" : "LMB");
    const std::string dashLblStr = zh ? ("瞬闪 " + dashPrompt) : dashPrompt;
    const std::string slashLblStr = zh ? ("挥斩 " + slashPrompt) : slashPrompt;
    const UiTheme::SkinPalette& hudPal = UiTheme::GetPalette(m_uiSkin);
    const float skillPillW = zh ? 152.0f : 132.0f;
    WinPlatform::DrawQuad(4.0f, 300.5f, skillPillW, 17.5f, {hudPal.barTop.r, hudPal.barTop.g, hudPal.barTop.b, 0.84f});
    WinPlatform::DrawQuad(4.0f, 317.0f, skillPillW, 1.2f, {hudPal.accent.r, hudPal.accent.g, hudPal.accent.b, 0.68f});
    float bx = 7.0f;
    DrawMiniWandererBadge(bx, 302.5f);
    bx += 18.0f;

    const bool dashReady = (world.GetInkDashCharges() > 0);
    const Color4 dOuter = dashReady ? hudPal.accent : Color4{0.34f, 0.40f, 0.46f, 0.62f};
    const Color4 dInner = dashReady ? hudPal.primary : Color4{0.18f, 0.22f, 0.26f, 0.40f};
    WinPlatform::DrawRotatedQuad(bx + 4.8f, 309.5f, 7.6f, 7.6f, 45.0f, dOuter);
    WinPlatform::DrawRotatedQuad(bx + 4.8f, 309.5f, 3.8f, 3.8f, 45.0f, dInner);
    bx += 11.5f;
    bx += DrawInkHudText(font, bx, 302.5f, 14.0f, dashLblStr, 0.17f,
                         dashReady ? (hudPal.isLight ? hudPal.text : hudPal.accent) : hudPal.mute,
                         hudPal.isLight, zh ? 48.0f : 38.0f) + 7.0f;

    const bool slashReady = (world.GetInkSlashCooldown() <= 0.01f);
    const Color4 sBlade = slashReady ? hudPal.text : Color4{0.44f, 0.48f, 0.52f, 0.58f};
    const Color4 sEdge  = slashReady ? hudPal.accent : Color4{0.24f, 0.26f, 0.30f, 0.44f};
    WinPlatform::DrawRotatedQuad(bx + 4.8f, 309.5f, 9.6f, 2.2f, -38.0f, sEdge);
    WinPlatform::DrawRotatedQuad(bx + 5.3f, 309.0f, 7.8f, 1.1f, -38.0f, sBlade);
    bx += 11.5f;
    DrawInkHudText(font, bx, 302.5f, 14.0f, slashLblStr, 0.17f,
                   slashReady ? hudPal.text : hudPal.mute, hudPal.isLight, zh ? 50.0f : 42.0f);

    // Bottom-right quiet adaptive whisper (NO Classic [Q] hero-swap hint!)
    char rPill[64];
    Color4 rCol = inkMuted;
    float rSc = 0.175f;
    bool rHighlight = false;
    if (world.GetTuning().HasGameplayModifiers()) {
        std::snprintf(rPill, sizeof(rPill), Loc::L("SANDBOX %d · %s", "沙盒 %d · %s"),
                      world.GetTuning().CountModified(), m_customPlaytest ? "F6" : "F5");
        rCol = lightPaper ? inkRed : Color4{1.0f, 0.82f, 0.30f, 0.96f};
        rSc = 0.185f;
        rHighlight = true;
    } else if (world.HasCheckpoint()) {
        std::snprintf(rPill, sizeof(rPill), "%s", Loc::L("PRACTICE · L:CLR", "练习中 · L:清除"));
        rCol = lightPaper ? inkPine : Color4{0.42f, 0.96f, 1.0f, 0.96f};
        rSc = 0.185f;
        rHighlight = true;
    } else if (m_customPlaytest) {
        std::snprintf(rPill, sizeof(rPill), "%s", Loc::L("PLAYTEST · F5:EDIT", "试玩中 · F5:编辑"));
        rCol = lightPaper ? inkPine : Color4{0.46f, 1.0f, 0.68f, 0.96f};
        rSc = 0.185f;
        rHighlight = true;
    } else {
        const std::string cpKey = g_inkInputCfg ? g_inkInputCfg->GetPromptLabel(InputAction::Checkpoint, zh) : std::string("K");
        const std::string pkKey = g_inkInputCfg ? g_inkInputCfg->GetPromptLabel(InputAction::PeekCamera, zh) : std::string("ALT");
        std::snprintf(rPill, sizeof(rPill), Loc::L("%s:CP · %s:PEEK · F5", "%s 存档 · %s 窥视 · F5"),
                      cpKey.c_str(), pkKey.c_str());
    }
    float tw = 0.0f;
    float fitSc = FitFontScale(font, rPill, rSc, 160.0f, 13.0f, &tw);
    DrawInkHudText(font, baseW - 7.0f - tw, 303.0f, 13.0f, rPill, fitSc, rCol, lightPaper, 160.0f);
    if (rHighlight) {
        WinPlatform::DrawQuad(baseW - 7.0f - tw, 315.4f, tw, 1.2f, {rCol.r, rCol.g, rCol.b, 0.72f});
    }
}
