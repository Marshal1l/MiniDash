#include "game/InkEdition.h"
#include "game/World.h"
#include "engine/HgeFont.h"
#include "engine/AudioSystem.h"
#include "engine/Loc.h"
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
        m_stages.push_back({ sm.id, sm.mood, sm.nameEn, sm.nameZh, sm.tagEn, sm.tagZh,
                             sm.goldTime, sm.star3Time, sm.star2Time });
    }
    m_records.assign(m_stages.size(), {});
    m_stageIndex = 0;
    m_active = false;
    m_savePath = savePath;
    if (!m_savePath.empty()) {
        LoadSave(m_savePath);
    }
}

bool InkEditionSession::LoadSave(const std::string& path) {
    if (path.empty()) return false;
    std::ifstream in(path);
    if (!in.is_open()) return false;
    std::string line;
    bool loadedAny = false;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        std::string key;
        iss >> key;
        if (key == "stage") {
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
    const InkStageDef& st = m_stages[(size_t)m_stageIndex];
    LevelFileData stageData;
    if (!InkStageBuilder::BuildStage(st.stageId, stageData)) return false;

    m_active = true;
    // Strict edition isolation: fixed Wanderer hero, no Classic shop Magnet or Classic PB Ghosts
    world.SetCharacter(0);
    world.SetMagnetEnabled(false);
    world.SetGhostEnabled(false);
    world.SetJuiceEnabled(juiceEnabled);
    world.SetHitstopEnabled(hitstopEnabled);
    world.SetInkStageMood(st.mood);
    world.SetInkEngineStage(true);
    if (!world.LoadLevelFromData(stageData, 1, true)) {
        Exit(world);
        return false;
    }
    return true;
}

void InkEditionSession::Exit(World& world) {
    if (m_active || world.IsInkEngineStage()) {
        m_active = false;
        world.SetInkEngineStage(false);
    }
}

void InkEditionSession::RecordClear(float clearTime, int earnedStars, int deaths,
                                    int collectedPearls, int totalPearls,
                                    bool isUnranked, bool persistToDisk,
                                    float& outPrevBestTime, bool& outWasNewBest) {
    if (isUnranked || m_stageIndex < 0 || m_stageIndex >= (int)m_records.size()) {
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
    return (world.GetInkMood() >= 2) ? "ink_bgm_storm" : "ink_bgm_guqin";
}

bool InkEditionSession::IsLightHudSurface(const World& world) const {
    return m_active && (world.GetInkMood() < 2);
}

void InkEditionSession::PollPlayingInput(const World& world, float mx, float my, bool mouseInHudBtn,
                                         bool left, bool right, const GamepadState& gp,
                                         bool& outDashPressed, bool& outAttackPressed,
                                         float& outAttackAngleRad, bool& outAttackHasAngle) const {
    outDashPressed = WinPlatform::WasKeyPressed('X') ||
                     WinPlatform::WasKeyPressed(VK_SHIFT) ||
                     WinPlatform::WasKeyPressed('C') ||
                     gp.specialPressed ||
                     (!mouseInHudBtn && WinPlatform::WasMousePressed(1));
    outAttackPressed = false;
    outAttackAngleRad = 0.0f;
    outAttackHasAngle = false;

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

InkHubAction InkEditionSession::UpdateHub(float mx, float my, bool clicked, bool allowHover, float wheel,
                                          const GamepadState& gp, AudioSystem& audio, int& outStageToStart) {
    outStageToStart = m_stageIndex;
    const int stageCount = (int)m_stages.size();
    if (stageCount <= 0) return InkHubAction::None;

    if (clicked && PointInRect(mx, my, 8.0f, 4.0f, 80.0f, 18.0f)) {
        audio.PlaySoundEffect("mouseup");
        return InkHubAction::GoLauncher;
    }
    for (int i = 0; i < stageCount; ++i) {
        float ry = 68.0f + (float)i * 53.0f;
        if (PointInRect(mx, my, 24.0f, ry, 180.0f, 47.0f)) {
            if (allowHover) m_stageIndex = i;
            if (clicked) {
                audio.PlaySoundEffect("mouseup");
                outStageToStart = i;
                return InkHubAction::StartStage;
            }
        }
    }
    if (clicked && PointInRect(mx, my, 234.0f, 234.0f, 138.0f, 38.0f)) {
        audio.PlaySoundEffect("mouseup");
        outStageToStart = m_stageIndex;
        return InkHubAction::StartStage;
    }
    if (clicked && PointInRect(mx, my, 378.0f, 234.0f, 76.0f, 38.0f)) {
        audio.PlaySoundEffect("mouseup");
        return InkHubAction::OpenTuning;
    }

    if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed || wheel < -0.1f) {
        m_stageIndex = (m_stageIndex + 1) % stageCount;
        audio.PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed || wheel > 0.1f) {
        m_stageIndex = (m_stageIndex + stageCount - 1) % stageCount;
        audio.PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        audio.PlaySoundEffect("mouseup");
        outStageToStart = m_stageIndex;
        return InkHubAction::StartStage;
    } else if (WinPlatform::WasKeyPressed('1') && stageCount >= 1) {
        outStageToStart = 0;
        return InkHubAction::StartStage;
    } else if (WinPlatform::WasKeyPressed('2') && stageCount >= 2) {
        outStageToStart = 1;
        return InkHubAction::StartStage;
    } else if (WinPlatform::WasKeyPressed('3') && stageCount >= 3) {
        outStageToStart = 2;
        return InkHubAction::StartStage;
    } else if (WinPlatform::WasKeyPressed('4') && stageCount >= 4) {
        outStageToStart = 3;
        return InkHubAction::StartStage;
    } else if (WinPlatform::WasKeyPressed('J')) {
        audio.PlaySoundEffect("mouseup");
        return InkHubAction::OpenJukebox;
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || gp.backPressed) {
        audio.PlaySoundEffect("mouseup");
        return InkHubAction::GoLauncher;
    }
    return InkHubAction::None;
}

void InkEditionSession::DrawMiniWandererBadge(float x, float y) {
    WinPlatform::DrawQuad(x, y, 13.0f, 14.0f, {0.14f, 0.15f, 0.14f, 0.90f});
    WinPlatform::DrawQuad(x + 1.0f, y + 1.0f, 11.0f, 12.0f, {0.95f, 0.93f, 0.86f, 0.96f});
    WinPlatform::DrawQuad(x + 4.3f, y + 6.3f, 4.4f, 5.2f, {0.09f, 0.10f, 0.10f, 0.96f});
    WinPlatform::DrawQuad(x + 2.0f, y + 4.7f, 9.0f, 1.6f, {0.08f, 0.09f, 0.09f, 0.98f});
    WinPlatform::DrawQuad(x + 4.0f, y + 3.0f, 5.0f, 2.0f, {0.18f, 0.20f, 0.19f, 0.96f});
    WinPlatform::DrawQuad(x + 2.6f, y + 7.0f, 2.4f, 1.6f, {0.90f, 0.16f, 0.11f, 0.96f});
}

void InkEditionSession::DrawHubContent(const HgeFont& font, float uiAnimTimer, float baseW, float baseH) const {
    const float ox = (baseW - 480.0f) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(uiAnimTimer * 4.8f);

    // 1. Standalone Xuan-paper & Song Shan-Shui full-screen backdrop
    WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, baseH,
                                  {0.96f, 0.94f, 0.88f, 1.0f}, {0.91f, 0.89f, 0.82f, 1.0f});
    DrawInkSunDisc(ox + 412.0f, 70.0f, 36.0f, {0.90f, 0.34f, 0.24f, 0.50f}, {0.90f, 0.34f, 0.24f, 0.0f});
    WinPlatform::DrawTriangle(0.0f, baseH, ox + 110.0f, 152.0f, ox + 290.0f, baseH, {0.48f, 0.60f, 0.58f, 0.20f});
    WinPlatform::DrawTriangle(ox + 150.0f, baseH, ox + 350.0f, 128.0f, baseW, baseH, {0.36f, 0.49f, 0.47f, 0.24f});
    WinPlatform::DrawTriangle(ox + 280.0f, baseH, ox + 455.0f, 178.0f, baseW + 40.0f, baseH, {0.22f, 0.36f, 0.34f, 0.22f});
    for (int i = 0; i < 8; ++i) {
        float px = std::fmod((float)i * 78.0f + uiAnimTimer * (12.0f + (float)(i % 3) * 4.0f), baseW + 30.0f) - 15.0f;
        float py = std::fmod((float)i * 44.0f + uiAnimTimer * (9.0f + (float)(i % 2) * 5.0f), baseH + 20.0f) - 10.0f;
        float ang = uiAnimTimer * 28.0f + (float)i * 45.0f;
        if (i & 1) {
            float rad = ang * (3.14159265f / 180.0f);
            float fx = std::cos(rad), fy = std::sin(rad), rx = -fy, ry = fx;
            WinPlatform::DrawPolyQuad(px - fx * 6.0f, py - fy * 6.0f, {0.14f, 0.30f, 0.24f, 0.45f},
                                      px - rx * 1.6f, py - ry * 1.6f, {0.14f, 0.30f, 0.24f, 0.45f},
                                      px + fx * 6.0f, py + fy * 6.0f, {0.22f, 0.42f, 0.34f, 0.30f},
                                      px + rx * 1.6f, py + ry * 1.6f, {0.14f, 0.30f, 0.24f, 0.45f});
        } else {
            WinPlatform::DrawTriangle(px, py - 3.5f, {1.0f, 0.80f, 0.84f, 0.55f},
                                      px - 3.2f, py + 2.2f, {0.96f, 0.58f, 0.68f, 0.50f},
                                      px + 3.2f, py + 2.2f, {0.96f, 0.58f, 0.68f, 0.50f});
        }
    }

    // 2. Left Panel: Stage List (ox+16, 36, 196, 250)
    const int clearedCnt = GetClearedCount();
    const float lx = ox + 16.0f, ly = 36.0f, lw = 196.0f, lh = 250.0f;
    WinPlatform::DrawQuad(lx + 2.0f, ly + 2.5f, lw, lh, {0.0f, 0.0f, 0.0f, 0.14f});
    WinPlatform::DrawQuad(lx, ly, lw, lh, {0.18f, 0.20f, 0.19f, 0.88f});
    WinPlatform::DrawGradientQuad(lx + 1.5f, ly + 1.5f, lw - 3.0f, lh - 3.0f,
                                  {0.98f, 0.96f, 0.90f, 0.97f}, {0.93f, 0.90f, 0.83f, 0.97f});
    WinPlatform::DrawQuad(lx + 10.0f, ly + 8.0f, 16.0f, 16.0f, {0.82f, 0.16f, 0.11f, 0.96f});
    const char* hdrSeal = Loc::L("I", "墨");
    float hsSc = FitFontScale(font, hdrSeal, Loc::IsZh() ? 0.22f : 0.18f, 12.0f, 12.0f);
    font.Render(lx + 18.0f - font.GetStringWidth(hdrSeal, hsSc) * 0.5f,
                ly + 16.0f - font.GetLineHeight(hsSc) * 0.5f, hdrSeal, hsSc, {0.99f, 0.96f, 0.88f, 1.0f});
    const char* listHdr = Loc::L("INK STAGES", "水墨关卡");
    float lhSc = FitFontScale(font, listHdr, 0.26f, 110.0f, 18.0f);
    font.Render(lx + 31.0f, ly + 16.0f - font.GetLineHeight(lhSc) * 0.5f, listHdr, lhSc, {0.11f, 0.11f, 0.10f, 1.0f});
    char cntBuf[24];
    std::snprintf(cntBuf, sizeof(cntBuf), "%d/%d", clearedCnt, (int)m_stages.size());
    float cntSc = FitFontScale(font, cntBuf, 0.21f, 40.0f, 16.0f);
    font.Render(lx + lw - 10.0f - font.GetStringWidth(cntBuf, cntSc),
                ly + 16.0f - font.GetLineHeight(cntSc) * 0.5f, cntBuf, cntSc, {0.78f, 0.16f, 0.11f, 1.0f});
    WinPlatform::DrawQuad(lx + 10.0f, ly + 27.0f, lw - 20.0f, 1.0f, {0.20f, 0.22f, 0.21f, 0.30f});

    for (size_t i = 0; i < m_stages.size(); ++i) {
        const auto& st = m_stages[i];
        const InkStageRecord rec = (i < m_records.size()) ? m_records[i] : InkStageRecord{};
        const bool sel = ((int)i == m_stageIndex);
        const float rrx = ox + 24.0f, rry = 68.0f + (float)i * 53.0f, rrw = 180.0f, rrh = 47.0f;

        if (sel) {
            WinPlatform::DrawQuad(rrx - 1.5f, rry - 1.5f, rrw + 3.0f, rrh + 3.0f, {0.94f, 0.68f, 0.22f, 0.32f + 0.20f * pulse});
        }
        WinPlatform::DrawQuad(rrx, rry, rrw, rrh, sel ? Color4{0.82f, 0.16f, 0.11f, 0.96f} : Color4{0.24f, 0.26f, 0.25f, 0.64f});
        WinPlatform::DrawGradientQuad(rrx + 1.5f, rry + 1.5f, rrw - 3.0f, rrh - 3.0f,
                                      sel ? Color4{0.99f, 0.95f, 0.87f, 0.99f} : Color4{0.95f, 0.93f, 0.86f, 0.95f},
                                      sel ? Color4{0.96f, 0.88f, 0.78f, 0.99f} : Color4{0.91f, 0.89f, 0.81f, 0.95f});
        const Color4 moodAccent = (st.mood == 3) ? Color4{0.76f, 0.13f, 0.16f, 0.98f}
                                : (st.mood == 2) ? Color4{0.18f, 0.28f, 0.44f, 0.96f}
                                : (st.mood == 1) ? Color4{0.82f, 0.32f, 0.14f, 0.96f}
                                                 : Color4{0.18f, 0.48f, 0.42f, 0.96f};
        WinPlatform::DrawQuad(rrx + 7.0f, rry + 10.5f, 26.0f, 26.0f, (sel || rec.cleared) ? Color4{0.80f, 0.16f, 0.11f, 0.96f} : moodAccent);
        WinPlatform::DrawQuad(rrx + 1.5f, rry + 1.5f, 4.0f, rrh - 3.0f, moodAccent);
        char numBuf[8];
        std::snprintf(numBuf, sizeof(numBuf), "%02d", (int)i + 1);
        float nSc = FitFontScale(font, numBuf, 0.23f, 20.0f, 18.0f);
        font.Render(rrx + 20.0f - font.GetStringWidth(numBuf, nSc) * 0.5f,
                    rry + 23.5f - font.GetLineHeight(nSc) * 0.5f, numBuf, nSc, {0.99f, 0.96f, 0.88f, 1.0f});

        const char* sName = Loc::L(st.nameEn, st.nameZh);
        const char* sTag  = Loc::L(st.tagEn, st.tagZh);
        float snSc = FitFontScale(font, sName, 0.255f, 88.0f, 16.0f);
        float stSc = FitFontScale(font, sTag,  0.195f, 88.0f, 13.0f);
        font.Render(rrx + 39.0f, rry + 8.0f, sName, snSc, sel ? Color4{0.76f, 0.14f, 0.10f, 1.0f} : Color4{0.11f, 0.11f, 0.10f, 1.0f});
        font.Render(rrx + 39.0f, rry + 26.0f, sTag, stSc, moodAccent);

        if (rec.cleared) {
            Color4 diaCol = (rec.bestStars >= 4) ? Color4{0.88f, 0.66f, 0.18f, 0.98f} : Color4{0.20f, 0.56f, 0.46f, 0.96f};
            WinPlatform::DrawRotatedQuad(rrx + rrw - 14.0f, rry + 14.0f, 6.5f, 6.5f, 45.0f, diaCol);
            if (rec.noDeath) {
                WinPlatform::DrawQuad(rrx + rrw - 28.0f, rry + 10.5f, 6.8f, 6.8f, {0.86f, 0.16f, 0.11f, 0.96f});
                WinPlatform::DrawQuad(rrx + rrw - 26.4f, rry + 12.1f, 3.6f, 3.6f, {0.98f, 0.84f, 0.34f, 0.96f});
            }
            if (rec.allPearls) {
                WinPlatform::DrawRotatedQuad(rrx + rrw - 37.5f, rry + 14.0f, 5.2f, 5.2f, 45.0f, {0.90f, 0.18f, 0.12f, 0.96f});
                WinPlatform::DrawQuad(rrx + rrw - 38.6f, rry + 12.9f, 2.2f, 2.2f, {1.0f, 0.90f, 0.56f, 0.94f});
            }
            char btBuf[20];
            std::snprintf(btBuf, sizeof(btBuf), "%.2fs", rec.bestTime);
            float btSc = FitFontScale(font, btBuf, 0.18f, 52.0f, 12.0f);
            font.Render(rrx + rrw - 7.0f - font.GetStringWidth(btBuf, btSc), rry + 27.0f, btBuf, btSc, {0.56f, 0.20f, 0.16f, 1.0f});
        } else {
            const char* readyTxt = (st.mood == 3) ? Loc::L("BOSS", "首领") : Loc::L("READY", "待挑战");
            float rdSc = FitFontScale(font, readyTxt, 0.18f, 48.0f, 13.0f);
            Color4 rdCol = (st.mood == 3) ? Color4{0.76f, 0.13f, 0.16f, 0.94f} : Color4{0.36f, 0.38f, 0.36f, 0.85f};
            font.Render(rrx + rrw - 8.0f - font.GetStringWidth(readyTxt, rdSc),
                        rry + 23.5f - font.GetLineHeight(rdSc) * 0.5f, readyTxt, rdSc, rdCol);
        }
    }

    // 3. Right Panel: Selected Stage Preview & Launch (ox+224, 36, 240, 250)
    const float rx = ox + 224.0f, ry = 36.0f, rw = 240.0f, rh = 250.0f;
    WinPlatform::DrawQuad(rx + 2.0f, ry + 2.5f, rw, rh, {0.0f, 0.0f, 0.0f, 0.14f});
    WinPlatform::DrawQuad(rx, ry, rw, rh, {0.18f, 0.20f, 0.19f, 0.88f});
    WinPlatform::DrawGradientQuad(rx + 1.5f, ry + 1.5f, rw - 3.0f, rh - 3.0f,
                                  {0.98f, 0.96f, 0.90f, 0.97f}, {0.93f, 0.90f, 0.83f, 0.97f});

    const int si = std::max(0, std::min((int)m_stages.size() - 1, m_stageIndex));
    const auto& curSt = m_stages[(size_t)si];
    const float pvX = ox + 234.0f, pvY = 46.0f, pvW = 220.0f, pvH = 108.0f;
    WinPlatform::DrawQuad(pvX - 1.0f, pvY - 1.0f, pvW + 2.0f, pvH + 2.0f, {0.14f, 0.16f, 0.15f, 0.88f});
    if (curSt.mood == 3) {
        WinPlatform::DrawGradientQuad(pvX, pvY, pvW, pvH, {0.06f, 0.02f, 0.04f, 1.0f}, {0.18f, 0.05f, 0.07f, 1.0f});
        DrawInkSunDisc(pvX + 150.0f, pvY + 34.0f, 28.0f, {0.96f, 0.20f, 0.14f, 0.88f}, {0.68f, 0.06f, 0.08f, 0.0f});
        DrawInkSunDisc(pvX + 150.0f, pvY + 34.0f, 17.0f, {1.0f, 0.62f, 0.38f, 0.65f}, {0.90f, 0.14f, 0.12f, 0.0f});
        WinPlatform::DrawTriangle(pvX, pvY + pvH, pvX + 58.0f, pvY + 54.0f, pvX + 128.0f, pvY + pvH, {0.14f, 0.06f, 0.09f, 0.84f});
        WinPlatform::DrawTriangle(pvX + 92.0f, pvY + pvH, pvX + 172.0f, pvY + 46.0f, pvX + pvW, pvY + pvH, {0.10f, 0.04f, 0.06f, 0.90f});
    } else if (curSt.mood == 2) {
        WinPlatform::DrawGradientQuad(pvX, pvY, pvW, pvH, {0.06f, 0.09f, 0.16f, 1.0f}, {0.14f, 0.19f, 0.28f, 1.0f});
        DrawInkSunDisc(pvX + 180.0f, pvY + 24.0f, 15.0f, {0.82f, 0.88f, 0.96f, 0.78f}, {0.42f, 0.56f, 0.76f, 0.0f});
        WinPlatform::DrawTriangle(pvX, pvY + pvH, pvX + 64.0f, pvY + 48.0f, pvX + 138.0f, pvY + pvH, {0.14f, 0.20f, 0.28f, 0.82f});
        WinPlatform::DrawTriangle(pvX + 80.0f, pvY + pvH, pvX + 150.0f, pvY + 38.0f, pvX + pvW, pvY + pvH, {0.09f, 0.14f, 0.20f, 0.88f});
    } else if (curSt.mood == 1) {
        WinPlatform::DrawGradientQuad(pvX, pvY, pvW, pvH, {0.95f, 0.78f, 0.56f, 1.0f}, {0.98f, 0.56f, 0.34f, 1.0f});
        DrawInkSunDisc(pvX + 168.0f, pvY + 38.0f, 22.0f, {0.98f, 0.36f, 0.18f, 0.78f}, {0.98f, 0.54f, 0.22f, 0.0f});
        WinPlatform::DrawTriangle(pvX, pvY + pvH, pvX + 68.0f, pvY + 46.0f, pvX + 144.0f, pvY + pvH, {0.42f, 0.26f, 0.26f, 0.68f});
        WinPlatform::DrawTriangle(pvX + 82.0f, pvY + pvH, pvX + 150.0f, pvY + 38.0f, pvX + pvW, pvY + pvH, {0.26f, 0.16f, 0.18f, 0.76f});
    } else {
        WinPlatform::DrawGradientQuad(pvX, pvY, pvW, pvH, {0.97f, 0.95f, 0.89f, 1.0f}, {0.88f, 0.87f, 0.81f, 1.0f});
        DrawInkSunDisc(pvX + 176.0f, pvY + 26.0f, 17.0f, {0.92f, 0.34f, 0.22f, 0.68f}, {0.92f, 0.34f, 0.22f, 0.0f});
        WinPlatform::DrawTriangle(pvX, pvY + pvH, pvX + 68.0f, pvY + 46.0f, pvX + 144.0f, pvY + pvH, {0.46f, 0.58f, 0.56f, 0.30f});
        WinPlatform::DrawTriangle(pvX + 82.0f, pvY + pvH, pvX + 150.0f, pvY + 38.0f, pvX + pvW, pvY + pvH, {0.32f, 0.46f, 0.44f, 0.34f});
    }

    auto drawMiniCliff = [&](float x, float y, float w, float h) {
        Color4 bodyCol = (curSt.mood == 3) ? Color4{0.16f, 0.10f, 0.13f, 1.0f}
                       : (curSt.mood == 2) ? Color4{0.18f, 0.23f, 0.29f, 1.0f}
                       : (curSt.mood == 1) ? Color4{0.58f, 0.44f, 0.34f, 1.0f}
                                           : Color4{0.67f, 0.73f, 0.70f, 1.0f};
        Color4 rimCol  = (curSt.mood == 3) ? Color4{0.72f, 0.18f, 0.18f, 0.56f}
                       : (curSt.mood == 2) ? Color4{0.34f, 0.52f, 0.64f, 0.58f}
                       : (curSt.mood == 1) ? Color4{0.86f, 0.48f, 0.22f, 0.60f}
                                           : Color4{0.18f, 0.48f, 0.40f, 0.50f};
        WinPlatform::DrawQuad(x, y, w, h, bodyCol);
        WinPlatform::DrawGradientQuad(x, y + 1.0f, w, std::min(12.0f, h - 1.0f), rimCol, {rimCol.r, rimCol.g, rimCol.b, 0.0f});
        WinPlatform::DrawQuad(x, y, w, 2.0f, {0.08f, 0.09f, 0.09f, 0.94f});
        WinPlatform::DrawQuad(x, y, 2.0f, h, {0.08f, 0.09f, 0.09f, 0.94f});
        WinPlatform::DrawQuad(x + w - 2.0f, y, 2.0f, h, {0.08f, 0.09f, 0.09f, 0.94f});
    };
    auto drawMiniLantern = [&](float lxp, float lyp) {
        DrawInkSunDisc(lxp, lyp, 10.0f, {1.0f, 0.54f, 0.20f, 0.34f}, {1.0f, 0.54f, 0.20f, 0.0f});
        WinPlatform::DrawQuad(lxp - 4.0f, lyp - 5.0f, 8.0f, 10.0f, {0.96f, 0.24f, 0.12f, 0.96f});
        WinPlatform::DrawQuad(lxp - 2.0f, lyp - 2.5f, 4.0f, 5.0f, {1.0f, 0.86f, 0.42f, 0.95f});
        WinPlatform::DrawQuad(lxp - 0.8f, lyp + 5.0f, 1.6f, 5.0f, {0.94f, 0.18f, 0.12f, 0.90f});
    };
    auto drawMiniGate = [&](float gx, float gy) {
        WinPlatform::DrawQuad(gx + 2.0f, gy + 4.0f, 22.0f, 26.0f, {0.96f, 0.92f, 0.84f, 0.88f});
        WinPlatform::DrawRotatedQuad(gx + 13.0f, gy + 17.0f, 12.0f, 12.0f, uiAnimTimer * 44.0f, {0.94f, 0.76f, 0.30f, 0.85f});
        WinPlatform::DrawQuad(gx + 1.0f, gy + 2.0f, 4.0f, 28.0f, {0.86f, 0.16f, 0.11f, 0.98f});
        WinPlatform::DrawQuad(gx + 21.0f, gy + 2.0f, 4.0f, 28.0f, {0.86f, 0.16f, 0.11f, 0.98f});
        WinPlatform::DrawQuad(gx - 3.0f, gy + 1.0f, 32.0f, 3.8f, {0.86f, 0.16f, 0.11f, 0.98f});
        WinPlatform::DrawQuad(gx - 5.0f, gy - 2.0f, 36.0f, 2.8f, {0.10f, 0.10f, 0.10f, 0.96f});
    };
    auto drawMiniHero = [&](float hx, float hy) {
        WinPlatform::DrawTriangle(hx - 14.0f, hy - 1.0f, hx - 2.0f, hy - 3.0f, hx - 2.0f, hy + 1.0f, {0.94f, 0.16f, 0.11f, 0.90f});
        WinPlatform::DrawPolyQuad(hx - 3.0f, hy - 3.0f, {0.07f, 0.08f, 0.08f, 1.0f},
                                  hx + 3.0f, hy - 3.0f, {0.07f, 0.08f, 0.08f, 1.0f},
                                  hx + 5.0f, hy + 7.5f, {0.07f, 0.08f, 0.08f, 1.0f},
                                  hx - 5.0f, hy + 7.5f, {0.07f, 0.08f, 0.08f, 1.0f});
        WinPlatform::DrawTriangle(hx - 9.5f, hy - 4.0f, hx + 9.5f, hy - 4.0f, hx, hy - 10.5f, {0.08f, 0.09f, 0.09f, 1.0f});
    };

    if (si == 0) {
        drawMiniCliff(pvX + 8.0f, pvY + 74.0f, 64.0f, 34.0f);
        WinPlatform::DrawQuad(pvX + 76.0f, pvY + 74.0f, 30.0f, 6.0f, {0.72f, 0.58f, 0.36f, 0.96f});
        drawMiniCliff(pvX + 114.0f, pvY + 62.0f, 98.0f, 46.0f);
        drawMiniLantern(pvX + 91.0f, pvY + 48.0f + 2.0f * std::sin(uiAnimTimer * 3.0f));
        drawMiniGate(pvX + 156.0f, pvY + 32.0f);
        drawMiniHero(pvX + 36.0f, pvY + 66.0f);
    } else if (si == 1) {
        drawMiniCliff(pvX + 8.0f, pvY + 68.0f, 52.0f, 40.0f);
        drawMiniCliff(pvX + 68.0f, pvY + 76.0f, 38.0f, 10.0f);
        drawMiniCliff(pvX + 122.0f, pvY + 86.0f, 46.0f, 22.0f);
        drawMiniCliff(pvX + 158.0f, pvY + 58.0f, 54.0f, 50.0f);
        drawMiniLantern(pvX + 96.0f, pvY + 46.0f + 2.0f * std::sin(uiAnimTimer * 3.1f));
        drawMiniLantern(pvX + 132.0f, pvY + 38.0f + 2.0f * std::sin(uiAnimTimer * 3.1f + 1.2f));
        drawMiniGate(pvX + 174.0f, pvY + 28.0f);
        drawMiniHero(pvX + 30.0f, pvY + 60.0f);
    } else if (si == 2) {
        drawMiniCliff(pvX + 8.0f, pvY + 78.0f, 42.0f, 30.0f);
        drawMiniCliff(pvX + 62.0f, pvY + 24.0f, 18.0f, 84.0f);
        drawMiniCliff(pvX + 122.0f, pvY + 24.0f, 18.0f, 84.0f);
        drawMiniCliff(pvX + 162.0f, pvY + 48.0f, 50.0f, 60.0f);
        drawMiniLantern(pvX + 98.0f, pvY + 60.0f + 2.0f * std::sin(uiAnimTimer * 3.2f));
        drawMiniLantern(pvX + 102.0f, pvY + 36.0f + 2.0f * std::sin(uiAnimTimer * 3.2f + 1.5f));
        drawMiniHero(pvX + 26.0f, pvY + 70.0f);
        drawMiniGate(pvX + 174.0f, pvY + 18.0f);
    } else {
        // Blood-Moon Temple Courtyard boss preview
        drawMiniCliff(pvX, pvY + 86.0f, pvW, 22.0f);
        drawMiniCliff(pvX, pvY + 12.0f, 14.0f, 74.0f);
        drawMiniCliff(pvX - 4.0f, pvY + 8.0f, 32.0f, 6.0f);
        drawMiniCliff(pvX + pvW - 14.0f, pvY + 12.0f, 14.0f, 74.0f);
        drawMiniCliff(pvX + pvW - 28.0f, pvY + 8.0f, 32.0f, 6.0f);
        drawMiniLantern(pvX + 78.0f, pvY + 44.0f + 2.0f * std::sin(uiAnimTimer * 3.0f));
        drawMiniLantern(pvX + 140.0f, pvY + 44.0f + 2.0f * std::sin(uiAnimTimer * 3.0f + 1.1f));
        drawMiniHero(pvX + 48.0f, pvY + 78.0f);
        // Mini armored Ink Boss silhouette + 5 floating crimson seals
        const float bx = pvX + 162.0f, by = pvY + 86.0f;
        WinPlatform::DrawPolyQuad(bx - 8.0f, by - 24.0f, {0.06f, 0.05f, 0.07f, 1.0f},
                                  bx + 8.0f, by - 24.0f, {0.06f, 0.05f, 0.07f, 1.0f},
                                  bx + 12.0f, by, {0.05f, 0.04f, 0.06f, 1.0f},
                                  bx - 12.0f, by, {0.05f, 0.04f, 0.06f, 1.0f});
        WinPlatform::DrawTriangle(bx - 10.0f, by - 28.0f, bx - 4.0f, by - 24.0f, bx - 6.0f, by - 36.0f, {0.08f, 0.06f, 0.08f, 1.0f});
        WinPlatform::DrawTriangle(bx + 10.0f, by - 28.0f, bx + 4.0f, by - 24.0f, bx + 6.0f, by - 36.0f, {0.08f, 0.06f, 0.08f, 1.0f});
        WinPlatform::DrawQuad(bx - 5.0f, by - 29.0f, 3.0f, 2.0f, {0.98f, 0.24f, 0.16f, 0.98f});
        WinPlatform::DrawQuad(bx + 2.0f, by - 29.0f, 3.0f, 2.0f, {0.98f, 0.24f, 0.16f, 0.98f});
        WinPlatform::DrawRotatedQuad(bx - 14.0f, by - 16.0f, 24.0f, 2.2f, 28.0f, {0.96f, 0.26f, 0.16f, 0.95f});
        for (int s = 0; s < 5; ++s) {
            float sx = bx + ((float)s - 2.0f) * 9.0f;
            float sy = by - 46.0f - std::sin((float)s * 0.78f + 0.0f) * 4.0f + std::sin(uiAnimTimer * 4.0f + (float)s) * 1.5f;
            WinPlatform::DrawRotatedQuad(sx, sy, 5.2f, 5.2f, 45.0f, {0.96f, 0.74f, 0.26f, 0.96f});
            WinPlatform::DrawRotatedQuad(sx, sy, 3.4f, 3.4f, 45.0f, {0.90f, 0.16f, 0.12f, 0.98f});
        }
    }

    const InkStageRecord curRec = ((size_t)si < m_records.size()) ? m_records[(size_t)si] : InkStageRecord{};
    char titleLine[80];
    std::snprintf(titleLine, sizeof(titleLine), "%s · %s", Loc::L(curSt.nameEn, curSt.nameZh), Loc::L(curSt.tagEn, curSt.tagZh));
    float tlSc = FitFontScale(font, titleLine, 0.295f, 220.0f, 20.0f);
    font.Render(rx + 12.0f, ry + 122.0f, titleLine, tlSc, {0.11f, 0.11f, 0.10f, 1.0f});
    WinPlatform::DrawQuad(rx + 12.0f, ry + 142.0f, 216.0f, 1.0f, {0.20f, 0.22f, 0.21f, 0.26f});

    char paceBuf[80];
    std::snprintf(paceBuf, sizeof(paceBuf), Loc::L("GOLD <= %.1fs  ·  3* <= %.1fs", "金牌 <= %.1fs  ·  3星 <= %.1fs"),
                  curSt.goldTime, curSt.star3Time);
    float pcSc = FitFontScale(font, paceBuf, 0.205f, 216.0f, 15.0f);
    font.Render(rx + 12.0f, ry + 147.0f, paceBuf, pcSc, {0.20f, 0.38f, 0.34f, 1.0f});

    char bestBuf[96];
    if (curRec.cleared) std::snprintf(bestBuf, sizeof(bestBuf), Loc::L("BEST: %.2fs", "最佳记录: %.2fs"), curRec.bestTime);
    else                std::snprintf(bestBuf, sizeof(bestBuf), "%s", Loc::L("BEST: --", "最佳记录: --"));
    float bsSc = FitFontScale(font, bestBuf, 0.215f, 118.0f, 15.0f);
    font.Render(rx + 12.0f, ry + 162.0f, bestBuf, bsSc, {0.62f, 0.20f, 0.14f, 1.0f});
    // Compact badge pills for persisted No-Hit & All-Pearls records
    float bpx = rx + 124.0f;
    if (curRec.noDeath) {
        const char* nhTxt = Loc::L("NO-HIT", "无伤");
        WinPlatform::DrawQuad(bpx, ry + 161.5f, 44.0f, 12.5f, {0.82f, 0.16f, 0.11f, 0.94f});
        float nhSc = FitFontScale(font, nhTxt, 0.165f, 40.0f, 10.5f);
        font.Render(bpx + (44.0f - font.GetStringWidth(nhTxt, nhSc)) * 0.5f,
                    ry + 167.8f - font.GetLineHeight(nhSc) * 0.5f, nhTxt, nhSc, {0.99f, 0.96f, 0.88f, 1.0f});
        bpx += 47.0f;
    }
    if (curRec.allPearls) {
        const char* apTxt = Loc::L("PEARLS", "全珠");
        WinPlatform::DrawQuad(bpx, ry + 161.5f, 46.0f, 12.5f, {0.86f, 0.62f, 0.18f, 0.96f});
        float apSc = FitFontScale(font, apTxt, 0.165f, 42.0f, 10.5f);
        font.Render(bpx + (46.0f - font.GetStringWidth(apTxt, apSc)) * 0.5f,
                    ry + 167.8f - font.GetLineHeight(apSc) * 0.5f, apTxt, apSc, {0.16f, 0.11f, 0.06f, 1.0f});
    } else if (!curRec.cleared && curSt.mood == 3) {
        const char* bsTag = Loc::L("PARRY DUEL", "弹反首领战");
        WinPlatform::DrawQuad(bpx + 18.0f, ry + 160.0f, 74.0f, 15.0f, {0.68f, 0.12f, 0.14f, 0.94f});
        float btSc = FitFontScale(font, bsTag, 0.19f, 68.0f, 12.5f);
        font.Render(bpx + 18.0f + (74.0f - font.GetStringWidth(bsTag, btSc)) * 0.5f,
                    ry + 167.5f - font.GetLineHeight(btSc) * 0.5f, bsTag, btSc, {0.99f, 0.95f, 0.88f, 1.0f});
    }
    const char* ctrlHint = Loc::L("A/D: MOVE · SPACE: JUMP · LMB/J: SLASH/PARRY · SHIFT: DASH",
                                  "A/D: 移动 · 空格: 跳 · 左键/J: 挥斩弹反 · Shift: 瞬闪");
    float chSc = FitFontScale(font, ctrlHint, 0.185f, 216.0f, 14.0f);
    font.Render(rx + 12.0f, ry + 179.0f, ctrlHint, chSc, {0.30f, 0.36f, 0.34f, 0.92f});

    WinPlatform::DrawQuad(ox + 233.0f, 233.0f, 140.0f, 40.0f, {0.54f, 0.09f, 0.06f, 0.98f});
    WinPlatform::DrawQuad(ox + 234.0f, 234.0f, 138.0f, 38.0f, {0.82f, 0.16f, 0.11f, 0.98f});
    const char* playTxt = Loc::L("PLAY [ENTER]", "开始关卡 [回车]");
    float plSc = FitFontScale(font, playTxt, 0.255f, 128.0f, 28.0f);
    font.Render(ox + 234.0f + (138.0f - font.GetStringWidth(playTxt, plSc)) * 0.5f,
                234.0f + (38.0f - font.GetLineHeight(plSc)) * 0.5f, playTxt, plSc, {0.99f, 0.96f, 0.89f, 1.0f});

    WinPlatform::DrawQuad(ox + 377.0f, 233.0f, 78.0f, 40.0f, {0.10f, 0.12f, 0.11f, 0.96f});
    WinPlatform::DrawQuad(ox + 378.0f, 234.0f, 76.0f, 38.0f, {0.20f, 0.28f, 0.26f, 0.96f});
    const char* tuneTxt = Loc::L("TUNE [F5]", "调试 [F5]");
    float tnSc = FitFontScale(font, tuneTxt, 0.23f, 68.0f, 26.0f);
    font.Render(ox + 378.0f + (76.0f - font.GetStringWidth(tuneTxt, tnSc)) * 0.5f,
                234.0f + (38.0f - font.GetLineHeight(tnSc)) * 0.5f, tuneTxt, tnSc, {0.96f, 0.94f, 0.88f, 1.0f});
}

void InkEditionSession::DrawPlayingHud(const World& world, const HgeFont& font, float baseW) const {
    const int mood = world.GetInkMood();
    const bool lightPaper = (mood < 2);

    // Mood-matched soft edge scrims
    if (mood == 3) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 32.0f,
                                      {0.08f, 0.03f, 0.05f, 0.72f}, {0.08f, 0.03f, 0.05f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 288.0f, baseW, 32.0f,
                                      {0.08f, 0.03f, 0.05f, 0.0f}, {0.08f, 0.03f, 0.05f, 0.74f});
    } else if (mood == 2) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 30.0f,
                                      {0.04f, 0.07f, 0.12f, 0.64f}, {0.04f, 0.07f, 0.12f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 290.0f, baseW, 30.0f,
                                      {0.04f, 0.07f, 0.12f, 0.0f}, {0.04f, 0.07f, 0.12f, 0.68f});
    } else if (mood == 1) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 34.0f,
                                      {0.96f, 0.87f, 0.72f, 0.86f}, {0.96f, 0.87f, 0.72f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 286.0f, baseW, 34.0f,
                                      {0.96f, 0.87f, 0.72f, 0.0f}, {0.96f, 0.87f, 0.72f, 0.86f});
    } else {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 34.0f,
                                      {0.96f, 0.94f, 0.88f, 0.92f}, {0.96f, 0.94f, 0.88f, 0.0f});
        WinPlatform::DrawGradientQuad(0.0f, 286.0f, baseW, 34.0f,
                                      {0.96f, 0.94f, 0.88f, 0.0f}, {0.96f, 0.94f, 0.88f, 0.90f});
    }

    const Color4 inkMain   = lightPaper ? Color4{0.10f, 0.11f, 0.10f, 0.98f} : Color4{0.95f, 0.97f, 1.0f, 0.94f};
    const Color4 inkRed    = lightPaper ? Color4{0.74f, 0.14f, 0.10f, 0.98f} : Color4{1.0f, 0.78f, 0.70f, 0.94f};
    const Color4 inkPine   = lightPaper ? Color4{0.12f, 0.36f, 0.28f, 0.98f} : Color4{0.48f, 1.0f, 0.64f, 0.96f};
    const Color4 inkMuted  = lightPaper ? Color4{0.26f, 0.28f, 0.27f, 0.72f} : Color4{0.76f, 0.82f, 0.88f, 0.60f};
    const Color4 sepCol    = lightPaper ? Color4{0.20f, 0.20f, 0.18f, 0.36f} : Color4{1.0f, 1.0f, 1.0f, 0.28f};
    auto drawSep = [&](float x) { WinPlatform::DrawQuad(x, 6.8f, 0.8f, 7.2f, sepCol); };

    // Top-left stage label, pace diamond, timer, deaths, and cinnabar pearl count
    float cx = 7.0f;
    char inkBuf[32];
    std::snprintf(inkBuf, sizeof(inkBuf), Loc::L("INK %d", "水墨 %d"), m_stageIndex + 1);
    cx += DrawInkHudText(font, cx, 3.0f, 14.0f, inkBuf, 0.20f, inkMain, lightPaper, 84.0f) + 6.0f;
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

    // Top-center Boss Seal Tracker during Blood-Moon Temple duel
    if (world.IsInkBossActive() && world.GetInkBossHp() > 0) {
        const float midX = baseW * 0.5f;
        const int maxHp = std::max(1, world.GetInkBossMaxHp());
        const int hp = std::max(0, std::min(maxHp, world.GetInkBossHp()));
        const char* bTitle = Loc::L("BLOOD-MOON BLADE", "墨铠剑魔");
        float btW = 0.0f;
        float btSc = FitFontScale(font, bTitle, 0.18f, 110.0f, 11.0f, &btW);
        DrawInkHudText(font, midX - btW * 0.5f, 1.0f, 11.0f, bTitle, btSc, {1.0f, 0.84f, 0.68f, 0.96f}, false, 110.0f);
        const float spacing = 12.5f;
        const float startX = midX - (float)(maxHp - 1) * spacing * 0.5f;
        for (int i = 0; i < maxHp; ++i) {
            float sx = startX + (float)i * spacing;
            float sy = 20.5f;
            if (i < hp) {
                WinPlatform::DrawRotatedQuad(sx, sy, 8.2f, 8.2f, 45.0f, {0.96f, 0.76f, 0.28f, 0.96f});
                WinPlatform::DrawRotatedQuad(sx, sy, 5.6f, 5.6f, 45.0f, {0.90f, 0.16f, 0.12f, 0.98f});
                WinPlatform::DrawQuad(sx - 1.0f, sy - 1.0f, 2.0f, 2.0f, {1.0f, 0.92f, 0.60f, 0.92f});
            } else {
                WinPlatform::DrawRotatedQuad(sx, sy, 7.0f, 7.0f, 45.0f, {0.26f, 0.18f, 0.20f, 0.70f});
                WinPlatform::DrawRotatedQuad(sx, sy, 4.6f, 4.6f, 45.0f, {0.06f, 0.04f, 0.05f, 0.82f});
            }
        }
    }

    // Bottom-left: Wanderer badge + Dash pip + Slash pip (NO Classic shop powerups!)
    float bx = 7.0f;
    DrawMiniWandererBadge(bx, 302.5f);
    bx += 18.0f;

    const bool dashReady = (world.GetInkDashCharges() > 0);
    const Color4 dOuter = dashReady ? Color4{0.92f, 0.20f, 0.12f, 0.98f} : Color4{0.34f, 0.40f, 0.46f, 0.62f};
    const Color4 dInner = dashReady ? Color4{1.0f, 0.84f, 0.36f, 0.98f} : Color4{0.18f, 0.22f, 0.26f, 0.40f};
    WinPlatform::DrawRotatedQuad(bx + 4.8f, 309.5f, 7.6f, 7.6f, 45.0f, dOuter);
    WinPlatform::DrawRotatedQuad(bx + 4.8f, 309.5f, 3.8f, 3.8f, 45.0f, dInner);
    bx += 11.5f;
    bx += DrawInkHudText(font, bx, 302.5f, 14.0f, Loc::L("SHIFT", "瞬闪"), 0.175f,
                         dashReady ? (lightPaper ? inkRed : Color4{1.0f, 0.86f, 0.36f, 0.98f}) : inkMuted,
                         lightPaper, 36.0f) + 8.0f;

    const bool slashReady = (world.GetInkSlashCooldown() <= 0.01f);
    const Color4 sBlade = slashReady ? Color4{0.99f, 0.95f, 0.84f, 0.98f} : Color4{0.44f, 0.48f, 0.52f, 0.58f};
    const Color4 sEdge  = slashReady ? Color4{0.94f, 0.19f, 0.12f, 0.98f} : Color4{0.24f, 0.26f, 0.30f, 0.44f};
    WinPlatform::DrawRotatedQuad(bx + 4.8f, 309.5f, 9.6f, 2.2f, -38.0f, sEdge);
    WinPlatform::DrawRotatedQuad(bx + 5.3f, 309.0f, 7.8f, 1.1f, -38.0f, sBlade);
    bx += 11.5f;
    DrawInkHudText(font, bx, 302.5f, 14.0f, Loc::L("LMB/J", "挥斩"), 0.175f,
                   slashReady ? inkMain : inkMuted, lightPaper, 40.0f);

    // Bottom-right quiet whisper (NO Classic [Q] hero-swap hint!)
    char rPill[48];
    Color4 rCol = inkMuted;
    float rSc = 0.175f;
    bool rHighlight = false;
    if (world.GetTuning().HasGameplayModifiers()) {
        std::snprintf(rPill, sizeof(rPill), Loc::L("SANDBOX %d · F5", "沙盒 %d · F5"),
                      world.GetTuning().CountModified());
        rCol = lightPaper ? inkRed : Color4{1.0f, 0.82f, 0.30f, 0.96f};
        rSc = 0.185f;
        rHighlight = true;
    } else if (world.HasCheckpoint()) {
        std::snprintf(rPill, sizeof(rPill), "%s", Loc::L("PRACTICE · L:CLR", "练习中 · L:清除"));
        rCol = lightPaper ? inkPine : Color4{0.42f, 0.96f, 1.0f, 0.96f};
        rSc = 0.185f;
        rHighlight = true;
    } else {
        std::snprintf(rPill, sizeof(rPill), "%s", Loc::L("K · F5", "K 存档 · F5 调试"));
    }
    float tw = 0.0f;
    float fitSc = FitFontScale(font, rPill, rSc, 160.0f, 13.0f, &tw);
    DrawInkHudText(font, baseW - 7.0f - tw, 303.0f, 13.0f, rPill, fitSc, rCol, lightPaper, 160.0f);
    if (rHighlight) {
        WinPlatform::DrawQuad(baseW - 7.0f - tw, 315.4f, tw, 1.2f, {rCol.r, rCol.g, rCol.b, 0.72f});
    }
}
