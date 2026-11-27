#include "game/GameApp.h"
#include "platform/win_platform.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cstdio>

namespace {
    bool PointInRect(float px, float py, float x, float y, float w, float h) {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }

    std::vector<int> MakeRange(int a, int b) {
        std::vector<int> v;
        for (int i = a; i <= b; ++i) v.push_back(i);
        return v;
    }
}

void GameApp::BuildWorldPacks() {
    m_packs.clear();

    WorldPack tut;
    tut.id = "tutorial";
    tut.title = "TUTORIAL";
    tut.subtitle = "BOOT CAMP (7)";
    tut.iconSprite = "2x_global_map_world_0";
    tut.bgCasual = "images/2x_background_wt.jpg";
    tut.bgmTrack = "music_gameplay_01";
    tut.casualLevels = MakeRange(41, 47);
    m_packs.push_back(tut);

    WorldPack w1;
    w1.id = "world1";
    w1.title = "WORLD 1";
    w1.subtitle = "DOODLE LAND (18+18)";
    w1.iconSprite = "2x_global_map_world_1";
    w1.bgCasual = "images/2x_map_back_world1_casual.jpg";
    w1.bgHardcore = "images/2x_map_back_world1_hardcore.jpg";
    w1.bgmTrack = "music_gameplay_01";
    w1.hasHardcore = true;
    w1.casualLevels = MakeRange(1, 18);
    w1.hardcoreLevels = MakeRange(21, 38);
    m_packs.push_back(w1);

    WorldPack w2;
    w2.id = "world2";
    w2.title = "WORLD 2";
    w2.subtitle = "INDUSTRIAL ZONE (18+18)";
    w2.iconSprite = "2x_global_map_world_2";
    w2.bgCasual = "images/2x_map_back_world2_casual.jpg";
    w2.bgHardcore = "images/2x_map_back_world2_hardcore.jpg";
    w2.bgmTrack = "music_gameplay_02";
    w2.hasHardcore = true;
    w2.casualLevels = MakeRange(51, 68);
    w2.hardcoreLevels = MakeRange(71, 88);
    m_packs.push_back(w2);

    WorldPack w3;
    w3.id = "world3";
    w3.title = "WORLD 3";
    w3.subtitle = "CLAY TOWN (18+18)";
    w3.iconSprite = "2x_global_map_world_3";
    w3.bgCasual = "images/2x_map_back_world3_casual.jpg";
    w3.bgHardcore = "images/2x_map_back_world3_hardcore.jpg";
    w3.bgmTrack = "music_gameplay_3";
    w3.hasHardcore = true;
    w3.casualLevels = MakeRange(101, 118);
    w3.hardcoreLevels = MakeRange(121, 138);
    m_packs.push_back(w3);

    WorldPack extra;
    extra.id = "extra";
    extra.title = "EXTRA";
    extra.subtitle = "11 SECRET LEVELS";
    extra.iconSprite = "2x_global_map_gift";
    extra.bgCasual = "images/2x_global_map_background.jpg";
    extra.bgmTrack = "music_gameplay_01";
    extra.casualLevels = {0, 19, 20, 39, 40, 89, 96, 97, 98, 99, 149};
    m_packs.push_back(extra);

    const char* bonusSub[6] = {
        "RETRO CITY", "MINI BOY", "8 BIT",
        "BLACK & WHITE", "POCKET ZX", "ONLY ONE"
    };
    const char* bonusBg[6] = {
        "images/2x_map_back_world_bonus1.jpg",
        "images/2x_map_back_world_bonus2.jpg",
        "images/2x_map_back_world_bonus3.jpg",
        "images/2x_map_back_world_bonus4.jpg",
        "images/2x_map_back_world_bonus5.jpg",
        "images/2x_map_back_world_bonus6.png"
    };
    const char* bonusBgm[6] = {
        "music_bonusworld_01",
        "music_bonusworld_02",
        "music_bonusworld_03",
        "music_bonusworld_04",
        "music_bonusworld_05",
        "music_bonusworld_05"
    };
    for (int b = 0; b < 6; ++b) {
        WorldPack bp;
        bp.id = "bonus" + std::to_string(b + 1);
        bp.title = "BONUS " + std::to_string(b + 1);
        bp.subtitle = bonusSub[b];
        bp.iconSprite = "2x_global_map_bonus_world_" + std::to_string(b + 1);
        bp.bgCasual = bonusBg[b];
        bp.bgmTrack = bonusBgm[b];
        bp.isBonus = true;
        int startLvl = 151 + b * 10;
        bp.casualLevels = MakeRange(startLvl, startLvl + 8);
        m_packs.push_back(bp);
    }
}

bool GameApp::Init(bool enableAudioOutput) {
    m_audioPlaybackAllowed = enableAudioOutput;
    WinPlatform::SetVirtualResolution(480.0f, 320.0f);
    std::string assetsRoot = WinPlatform::FindAssetsRoot();
    if (!m_world.Init(assetsRoot)) return false;

    m_save.Load("minidash_save.cfg");
    m_world.GetAudio().SetSfxEnabled(enableAudioOutput && m_save.sfxEnabled);
    m_world.GetAudio().SetMusicEnabled(enableAudioOutput && m_save.musicEnabled);
    if (enableAudioOutput && m_save.fullscreen) {
        WinPlatform::SetFullscreen(true);
    }

    BuildWorldPacks();
    if (const Texture* t = m_world.GetAtlases().LoadStandalone("images/2x_global_map_background.jpg")) {
        m_mapBgTex = *t;
    }

    if (!m_world.LoadLevel(1)) {
        m_world.LoadLevel(0);
    }
    SyncCurrentWorldFromLevel(m_world.GetCurrentLevel());
    SetScreen(AppScreen::WorldSelect);
    return true;
}

void GameApp::SetScreen(AppScreen s) {
    m_screen = s;
    if (s == AppScreen::Paused) m_pauseCursor = 0;
    if (s == AppScreen::LevelComplete) m_endCursor = 0;
    SyncMusicForCurrentState();
}

void GameApp::SyncMusicForCurrentState() {
    if (!m_audioPlaybackAllowed) return;
    if (m_screen == AppScreen::MainMenu) {
        m_world.GetAudio().PlayMusic("minidash_theme");
    } else if (m_screen == AppScreen::WorldSelect || m_screen == AppScreen::LevelSelect) {
        m_world.GetAudio().PlayMusic("world_select");
    } else if (m_screen == AppScreen::Playing || m_screen == AppScreen::Paused || m_screen == AppScreen::LevelComplete) {
        if (m_selectedPack >= 0 && m_selectedPack < (int)m_packs.size()) {
            m_world.GetAudio().PlayMusic(m_packs[m_selectedPack].bgmTrack);
        }
    }
}

bool GameApp::LoadLevel(int lvl) {
    if (!m_world.LoadLevel(lvl)) return false;
    SyncCurrentWorldFromLevel(lvl);
    return true;
}

void GameApp::StartLevel(int lvl) {
    if (LoadLevel(lvl)) {
        SetScreen(AppScreen::Playing);
    }
}

void GameApp::ForceLevelCompleteForPreview(int earnedStars, float clearTime) {
    m_lastEarnedStars = earnedStars;
    m_lastClearTime = clearTime;
    m_lastMushrooms = 1;
    m_screen = AppScreen::LevelComplete;
    m_endCursor = 0;
}

void GameApp::SelectWorld(int packIdx, bool hardcore) {
    if (packIdx < 0 || packIdx >= (int)m_packs.size()) return;
    m_selectedPack = packIdx;
    m_hardcoreMode = m_packs[packIdx].hasHardcore ? hardcore : false;
    m_selectedSlot = 0;
    const std::string& bgPath = (m_hardcoreMode && !m_packs[packIdx].bgHardcore.empty())
                                    ? m_packs[packIdx].bgHardcore
                                    : m_packs[packIdx].bgCasual;
    if (bgPath != m_loadedLevelBgPath) {
        m_loadedLevelBgPath = bgPath;
        if (const Texture* t = m_world.GetAtlases().LoadStandalone(bgPath)) {
            m_levelBgTex = *t;
        } else {
            m_levelBgTex = m_mapBgTex;
        }
    }
}

void GameApp::SyncCurrentWorldFromLevel(int lvl) {
    for (int i = 0; i < (int)m_packs.size(); ++i) {
        const auto& c = m_packs[i].casualLevels;
        for (int j = 0; j < (int)c.size(); ++j) {
            if (c[j] == lvl) {
                SelectWorld(i, false);
                m_selectedSlot = j;
                return;
            }
        }
        const auto& h = m_packs[i].hardcoreLevels;
        for (int j = 0; j < (int)h.size(); ++j) {
            if (h[j] == lvl) {
                SelectWorld(i, true);
                m_selectedSlot = j;
                return;
            }
        }
    }
}

const std::vector<int>& GameApp::ActiveLevelList() const {
    const WorldPack& p = m_packs[m_selectedPack];
    if (m_hardcoreMode && p.hasHardcore && !p.hardcoreLevels.empty()) {
        return p.hardcoreLevels;
    }
    return p.casualLevels;
}

std::string GameApp::FormatCurrentLevelLabel() const {
    int cur = m_world.GetCurrentLevel();
    for (const auto& p : m_packs) {
        for (size_t j = 0; j < p.casualLevels.size(); ++j) {
            if (p.casualLevels[j] == cur) {
                char buf[64];
                if (p.hasHardcore) {
                    std::snprintf(buf, sizeof(buf), "%s C-%d (LVL %d)", p.title.c_str(), (int)j + 1, cur);
                } else {
                    std::snprintf(buf, sizeof(buf), "%s-%d (LVL %d)", p.title.c_str(), (int)j + 1, cur);
                }
                return buf;
            }
        }
        for (size_t j = 0; j < p.hardcoreLevels.size(); ++j) {
            if (p.hardcoreLevels[j] == cur) {
                char buf[64];
                std::snprintf(buf, sizeof(buf), "%s H-%d (LVL %d)", p.title.c_str(), (int)j + 1, cur);
                return buf;
            }
        }
    }
    char buf[32];
    std::snprintf(buf, sizeof(buf), "LVL %d", cur);
    return buf;
}

void GameApp::UpdateWorldSelect() {
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    bool clicked = WinPlatform::WasMousePressed(0);

    auto getCardRect = [](int idx, float& x, float& y, float& w, float& h) {
        if (idx < 5) {
            w = 82.0f; h = 92.0f;
            float gap = 10.0f;
            float totalW = 5 * w + 4 * gap;
            float startX = (480.0f - totalW) * 0.5f;
            x = startX + idx * (w + gap);
            y = 54.0f;
        } else {
            int b = idx - 5;
            w = 72.0f; h = 96.0f;
            float gap = 6.0f;
            float totalW = 6 * w + 5 * gap;
            float startX = (480.0f - totalW) * 0.5f;
            x = startX + b * (w + gap);
            y = 178.0f;
        }
    };

    for (int i = 0; i < (int)m_packs.size(); ++i) {
        float x, y, w, h;
        getCardRect(i, x, y, w, h);
        if (PointInRect(mx, my, x, y, w, h)) {
            m_selectedPack = i;
            if (clicked) {
                m_world.GetAudio().PlaySoundEffect("mouseup");
                SelectWorld(i, false);
                SetScreen(AppScreen::LevelSelect);
                return;
            }
        }
    }

    if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D')) {
        m_selectedPack = (m_selectedPack + 1) % (int)m_packs.size();
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A')) {
        m_selectedPack = (m_selectedPack + (int)m_packs.size() - 1) % (int)m_packs.size();
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S')) {
        if (m_selectedPack < 5) m_selectedPack = std::min(10, m_selectedPack + 5);
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W')) {
        if (m_selectedPack >= 5) m_selectedPack = std::min(4, m_selectedPack - 5);
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SelectWorld(m_selectedPack, false);
        SetScreen(AppScreen::LevelSelect);
        return;
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE)) {
        SetScreen(AppScreen::MainMenu);
        return;
    }
}

void GameApp::UpdateLevelSelect() {
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    bool clicked = WinPlatform::WasMousePressed(0);

    const WorldPack& pack = m_packs[m_selectedPack];
    const auto& lvls = ActiveLevelList();
    int count = (int)lvls.size();
    int cols = (count <= 9) ? 3 : 6;
    int rows = (count + cols - 1) / cols;

    if (clicked && PointInRect(mx, my, 10.0f, 8.0f, 70.0f, 24.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(AppScreen::WorldSelect);
        return;
    }
    if (pack.hasHardcore) {
        if (clicked && PointInRect(mx, my, 276.0f, 8.0f, 92.0f, 24.0f)) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            SelectWorld(m_selectedPack, false);
            return;
        }
        if (clicked && PointInRect(mx, my, 376.0f, 8.0f, 94.0f, 24.0f)) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            SelectWorld(m_selectedPack, true);
            return;
        }
        if (WinPlatform::WasKeyPressed(VK_TAB) || WinPlatform::WasKeyPressed('C') || WinPlatform::WasKeyPressed('H')) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            SelectWorld(m_selectedPack, !m_hardcoreMode);
            return;
        }
    }

    float btnW = (cols == 3) ? 74.0f : 62.0f;
    float btnH = 56.0f;
    float gapX = (cols == 3) ? 26.0f : 12.0f;
    float gapY = 16.0f;
    float totalW = cols * btnW + (cols - 1) * gapX;
    float totalH = rows * btnH + (rows - 1) * gapY;
    float startX = (480.0f - totalW) * 0.5f;
    float startY = 58.0f + std::max(0.0f, (226.0f - totalH) * 0.5f);

    for (int i = 0; i < count; ++i) {
        int r = i / cols;
        int c = i % cols;
        float bx = startX + c * (btnW + gapX);
        float by = startY + r * (btnH + gapY);
        if (PointInRect(mx, my, bx, by, btnW, btnH)) {
            m_selectedSlot = i;
            if (clicked) {
                m_world.GetAudio().PlaySoundEffect("mouseup");
                StartLevel(lvls[i]);
                return;
            }
        }
    }

    if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D')) {
        m_selectedSlot = (m_selectedSlot + 1) % count;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A')) {
        m_selectedSlot = (m_selectedSlot + count - 1) % count;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S')) {
        if (m_selectedSlot + cols < count) m_selectedSlot += cols;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W')) {
        if (m_selectedSlot - cols >= 0) m_selectedSlot -= cols;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE)) {
        if (m_selectedSlot >= 0 && m_selectedSlot < count) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            StartLevel(lvls[m_selectedSlot]);
            return;
        }
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed(VK_BACK)) {
        SetScreen(AppScreen::WorldSelect);
        return;
    }
}

void GameApp::UpdatePaused() {
    constexpr int kNumOpts = 8;
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    bool clicked = WinPlatform::WasMousePressed(0);

    auto triggerOpt = [&](int idx) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        if (idx == 0) {
            SetScreen(AppScreen::Playing);
        } else if (idx == 1) {
            m_world.RestartLevel();
            SetScreen(AppScreen::Playing);
        } else if (idx == 2) {
            SelectWorld(m_selectedPack, m_hardcoreMode);
            SetScreen(AppScreen::LevelSelect);
        } else if (idx == 3) {
            m_save.sfxEnabled = !m_save.sfxEnabled;
            m_world.GetAudio().SetSfxEnabled(m_audioPlaybackAllowed && m_save.sfxEnabled);
            m_save.Save();
        } else if (idx == 4) {
            m_save.musicEnabled = !m_save.musicEnabled;
            m_world.GetAudio().SetMusicEnabled(m_audioPlaybackAllowed && m_save.musicEnabled);
            m_save.Save();
            if (m_save.musicEnabled) SyncMusicForCurrentState();
        } else if (idx == 5) {
            WinPlatform::ToggleFullscreen();
            m_save.fullscreen = WinPlatform::IsFullscreen();
            m_save.Save();
        } else if (idx == 6) {
            m_save.showFps = !m_save.showFps;
            m_save.Save();
        } else if (idx == 7) {
            m_quit = true;
        }
    };

    float panelX = 135.0f, panelY = 24.0f, btnW = 210.0f, btnH = 24.0f;
    for (int i = 0; i < kNumOpts; ++i) {
        float by = panelY + 34.0f + i * 28.0f;
        if (PointInRect(mx, my, panelX + 10.0f, by, btnW - 20.0f, btnH)) {
            m_pauseCursor = i;
            if (clicked) {
                triggerOpt(i);
                return;
            }
        }
    }

    if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed('P')) {
        SetScreen(AppScreen::Playing);
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S')) {
        m_pauseCursor = (m_pauseCursor + 1) % kNumOpts;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W')) {
        m_pauseCursor = (m_pauseCursor + kNumOpts - 1) % kNumOpts;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE)) {
        triggerOpt(m_pauseCursor);
    }
}

void GameApp::UpdateLevelComplete() {
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    bool clicked = WinPlatform::WasMousePressed(0);

    auto triggerEnd = [&](int idx) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        if (idx == 0) {
            // Next level in pack or back to LevelSelect
            const auto& lvls = ActiveLevelList();
            if (m_selectedSlot + 1 < (int)lvls.size()) {
                StartLevel(lvls[m_selectedSlot + 1]);
            } else {
                m_world.ClearLevelComplete();
                SelectWorld(m_selectedPack, m_hardcoreMode);
                SetScreen(AppScreen::LevelSelect);
            }
        } else if (idx == 1) {
            m_world.RestartLevel();
            SetScreen(AppScreen::Playing);
        } else if (idx == 2) {
            m_world.ClearLevelComplete();
            SelectWorld(m_selectedPack, m_hardcoreMode);
            SetScreen(AppScreen::LevelSelect);
        }
    };

    float btnY = 202.0f, btnW = 92.0f, btnH = 26.0f;
    float xs[3] = { 92.0f, 194.0f, 296.0f };
    for (int i = 0; i < 3; ++i) {
        if (PointInRect(mx, my, xs[i], btnY, btnW, btnH)) {
            m_endCursor = i;
            if (clicked) {
                triggerEnd(i);
                return;
            }
        }
    }

    if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D')) {
        m_endCursor = (m_endCursor + 1) % 3;
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A')) {
        m_endCursor = (m_endCursor + 2) % 3;
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE)) {
        triggerEnd(m_endCursor);
    } else if (WinPlatform::WasKeyPressed('R')) {
        triggerEnd(1);
    } else if (WinPlatform::WasKeyPressed('M') || WinPlatform::WasKeyPressed(VK_ESCAPE)) {
        triggerEnd(2);
    }
}

void GameApp::Update(float dt) {
    if (WinPlatform::WasKeyPressed(VK_F1)) {
        m_debugOverlay = !m_debugOverlay;
    }
    // Global Fullscreen toggle: F11 or Alt+Enter
    if (WinPlatform::WasKeyPressed(VK_F11) ||
        (WinPlatform::IsKeyDown(VK_MENU) && WinPlatform::WasKeyPressed(VK_RETURN))) {
        WinPlatform::ToggleFullscreen();
        m_save.fullscreen = WinPlatform::IsFullscreen();
        m_save.Save();
        return;
    }

    if (m_screen == AppScreen::MainMenu) {
        float mx = 0.0f, my = 0.0f;
        WinPlatform::GetMousePos(mx, my);
        bool clicked = WinPlatform::WasMousePressed(0);
        if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) ||
            (clicked && PointInRect(mx, my, 130.0f, 175.0f, 220.0f, 36.0f))) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            SetScreen(AppScreen::WorldSelect);
        }
        if (WinPlatform::WasKeyPressed('H') ||
            (clicked && PointInRect(mx, my, 155.0f, 218.0f, 170.0f, 26.0f))) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            StartLevel(20);
        }
        if (WinPlatform::WasKeyPressed(VK_ESCAPE)) {
            m_quit = true;
        }
        return;
    }

    if (m_screen == AppScreen::WorldSelect) {
        UpdateWorldSelect();
        return;
    }
    if (m_screen == AppScreen::LevelSelect) {
        UpdateLevelSelect();
        return;
    }
    if (m_screen == AppScreen::Paused) {
        UpdatePaused();
        return;
    }
    if (m_screen == AppScreen::LevelComplete) {
        UpdateLevelComplete();
        return;
    }

    // Playing state
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    if (WinPlatform::WasMousePressed(0)) {
        if (PointInRect(mx, my, 412.0f, 4.0f, 62.0f, 20.0f)) {
            SelectWorld(m_selectedPack, m_hardcoreMode);
            SetScreen(AppScreen::LevelSelect);
            return;
        }
        if (PointInRect(mx, my, 356.0f, 4.0f, 52.0f, 20.0f)) {
            SetScreen(AppScreen::Paused);
            return;
        }
    }

    if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed('P')) {
        SetScreen(AppScreen::Paused);
        return;
    }
    if (WinPlatform::WasKeyPressed('M') || WinPlatform::WasKeyPressed(VK_TAB)) {
        SelectWorld(m_selectedPack, m_hardcoreMode);
        SetScreen(AppScreen::LevelSelect);
        return;
    }
    if (WinPlatform::WasKeyPressed('R')) {
        m_world.RestartLevel();
    }
    if (WinPlatform::WasKeyPressed(VK_OEM_6) || WinPlatform::WasKeyPressed(VK_NEXT)) {
        const auto& lvls = ActiveLevelList();
        if (m_selectedSlot + 1 < (int)lvls.size()) {
            StartLevel(lvls[m_selectedSlot + 1]);
        } else {
            m_world.LoadNextValidLevel(1);
            SyncCurrentWorldFromLevel(m_world.GetCurrentLevel());
            SyncMusicForCurrentState();
        }
    }
    if (WinPlatform::WasKeyPressed(VK_OEM_4) || WinPlatform::WasKeyPressed(VK_PRIOR)) {
        const auto& lvls = ActiveLevelList();
        if (m_selectedSlot > 0) {
            StartLevel(lvls[m_selectedSlot - 1]);
        } else {
            m_world.LoadNextValidLevel(-1);
            SyncCurrentWorldFromLevel(m_world.GetCurrentLevel());
            SyncMusicForCurrentState();
        }
    }
    if (WinPlatform::WasKeyPressed('1')) StartLevel(1);
    if (WinPlatform::WasKeyPressed('2')) StartLevel(51);
    if (WinPlatform::WasKeyPressed('3')) StartLevel(101);
    if (WinPlatform::WasKeyPressed('4')) StartLevel(41);
    if (WinPlatform::WasKeyPressed('5')) StartLevel(151);
    if (WinPlatform::WasKeyPressed('6')) StartLevel(161);
    if (WinPlatform::WasKeyPressed('7')) StartLevel(171);
    if (WinPlatform::WasKeyPressed('8')) StartLevel(181);
    if (WinPlatform::WasKeyPressed('9')) StartLevel(191);
    if (WinPlatform::WasKeyPressed('0')) StartLevel(201);

    bool left = WinPlatform::IsKeyDown(VK_LEFT) || WinPlatform::IsKeyDown('A');
    bool right = WinPlatform::IsKeyDown(VK_RIGHT) || WinPlatform::IsKeyDown('D');
    bool mouseInHudBtn = PointInRect(mx, my, 356.0f, 4.0f, 118.0f, 20.0f);
    bool miniClickPress = m_world.IsMiniGame() && WinPlatform::WasMousePressed(0) && !mouseInHudBtn;
    bool miniClickHold = m_world.IsMiniGame() && WinPlatform::IsMouseDown(0) && !mouseInHudBtn;
    bool jumpPressed = WinPlatform::WasKeyPressed(VK_SPACE) ||
                       WinPlatform::WasKeyPressed(VK_UP) ||
                       WinPlatform::WasKeyPressed('W') ||
                       WinPlatform::WasKeyPressed('Z') ||
                       miniClickPress;
    bool jumpHeld = WinPlatform::IsKeyDown(VK_SPACE) ||
                    WinPlatform::IsKeyDown(VK_UP) ||
                    WinPlatform::IsKeyDown('W') ||
                    WinPlatform::IsKeyDown('Z') ||
                    miniClickHold;

    m_world.Update(dt, left, right, jumpPressed, jumpHeld);

    int foundSecret = m_world.PopNewlyFoundSecret();
    if (foundSecret >= 0) {
        m_save.RecordSecret(foundSecret);
    }

    if (m_world.IsLevelComplete() && m_world.GetCompleteTimer() >= 0.75f) {
        m_lastEarnedStars = m_world.ComputeEarnedStars();
        m_lastClearTime = m_world.GetLevelTime();
        m_lastMushrooms = m_world.GetCollected();
        m_save.RecordCompletion(m_world.GetCurrentLevel(), m_lastEarnedStars, m_lastClearTime, m_lastMushrooms);
        SetScreen(AppScreen::LevelComplete);
    }
}

void GameApp::DrawWorldSelect() {
    WinPlatform::SetOrthoProjection(480.0f, 320.0f);
    if (m_mapBgTex.id) {
        WinPlatform::DrawTexturedQuad(m_mapBgTex.id, 0.0f, 0.0f, 480.0f, 320.0f,
                                      0.0f, 0.0f, 1.0f, 1.0f, {0.85f, 0.88f, 0.92f, 1.0f});
    }
    WinPlatform::DrawQuad(0.0f, 0.0f, 480.0f, 320.0f, {0.04f, 0.06f, 0.12f, 0.55f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();

    WinPlatform::DrawQuad(0.0f, 0.0f, 480.0f, 30.0f, {0.0f, 0.0f, 0.0f, 0.65f});
    font.Render(10.0f, 6.0f, "SELECT WORLD  (MAIN + BONUS)", 0.31f, {1.0f, 0.92f, 0.35f, 1.0f});

    char starHud[64];
    std::snprintf(starHud, sizeof(starHud), "STARS %d/540  SEC %d/32", m_save.GetTotalStars(), m_save.GetSecretsCount());
    font.Render(284.0f, 7.0f, starHud, 0.27f, {1.0f, 0.88f, 0.25f, 1.0f});

    font.Render(14.0f, 36.0f, "MAIN WORLDS & EXTRA", 0.28f, {0.82f, 0.92f, 1.0f, 1.0f});
    font.Render(14.0f, 158.0f, "BONUS WORLDS 1 - 6  (54 LEVELS: 151 - 209)", 0.28f, {1.0f, 0.85f, 0.40f, 1.0f});

    for (int i = 0; i < (int)m_packs.size(); ++i) {
        const WorldPack& p = m_packs[i];
        float x, y, w, h;
        if (i < 5) {
            w = 82.0f; h = 92.0f;
            float gap = 10.0f;
            float totalW = 5 * w + 4 * gap;
            x = (480.0f - totalW) * 0.5f + i * (w + gap);
            y = 54.0f;
        } else {
            int b = i - 5;
            w = 72.0f; h = 96.0f;
            float gap = 6.0f;
            float totalW = 6 * w + 5 * gap;
            x = (480.0f - totalW) * 0.5f + b * (w + gap);
            y = 178.0f;
        }

        bool sel = (i == m_selectedPack);
        Color4 border = sel ? Color4{1.0f, 0.88f, 0.20f, 1.0f} : Color4{0.35f, 0.45f, 0.60f, 0.85f};
        Color4 bg = sel ? Color4{0.18f, 0.28f, 0.44f, 0.96f} : Color4{0.08f, 0.11f, 0.18f, 0.86f};
        WinPlatform::DrawQuad(x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, border);
        WinPlatform::DrawQuad(x, y, w, h, bg);

        if (p.id == "extra") {
            atl.DrawSprite(p.iconSprite, x + 10.0f, y + 6.0f, w - 20.0f, h - 36.0f);
            font.Render(x + 18.0f, y + h - 26.0f, "EXTRA", 0.28f, sel ? Color4{1, 0.95f, 0.4f, 1} : Color4{1, 1, 1, 1});
            font.Render(x + 12.0f, y + h - 13.0f, "11 SECRET", 0.21f, {0.82f, 0.90f, 1.0f, 1.0f});
        } else {
            atl.DrawSprite(p.iconSprite, x + 2.0f, y + 2.0f, w - 4.0f, h - 4.0f);
        }
    }

    WinPlatform::DrawQuad(0.0f, 288.0f, 480.0f, 32.0f, {0.0f, 0.0f, 0.0f, 0.74f});
    const WorldPack& sp = m_packs[m_selectedPack];
    int pStars = m_save.GetStarsForLevels(sp.casualLevels) + m_save.GetStarsForLevels(sp.hardcoreLevels);
    int pMax = ((int)sp.casualLevels.size() + (int)sp.hardcoreLevels.size()) * 3;
    char selBuf[128];
    std::snprintf(selBuf, sizeof(selBuf), "%s - %s  (%d/%d STARS)  |  F11: FULLSCREEN",
                  sp.title.c_str(), sp.subtitle.c_str(), pStars, pMax);
    font.Render(12.0f, 296.0f, selBuf, 0.26f, {1.0f, 0.95f, 0.45f, 1.0f});
}

void GameApp::DrawLevelSelect() {
    WinPlatform::SetOrthoProjection(480.0f, 320.0f);
    if (m_levelBgTex.id) {
        WinPlatform::DrawTexturedQuad(m_levelBgTex.id, 0.0f, 0.0f, 480.0f, 320.0f,
                                      0.0f, 0.0f, 1.0f, 1.0f, {0.82f, 0.85f, 0.90f, 1.0f});
    }
    WinPlatform::DrawQuad(0.0f, 0.0f, 480.0f, 320.0f, {0.04f, 0.06f, 0.12f, 0.48f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();
    const WorldPack& pack = m_packs[m_selectedPack];
    const auto& lvls = ActiveLevelList();
    int count = (int)lvls.size();
    int cols = (count <= 9) ? 3 : 6;
    int rows = (count + cols - 1) / cols;

    WinPlatform::DrawQuad(0.0f, 0.0f, 480.0f, 38.0f, {0.0f, 0.0f, 0.0f, 0.68f});
    WinPlatform::DrawQuad(10.0f, 8.0f, 70.0f, 22.0f, {0.22f, 0.30f, 0.45f, 0.95f});
    font.Render(20.0f, 12.0f, "< BACK", 0.28f, {1.0f, 1.0f, 1.0f, 1.0f});

    std::string hdr = pack.title + " - " + pack.subtitle;
    if (pack.hasHardcore) hdr += m_hardcoreMode ? " [H]" : " [C]";
    font.Render(90.0f, 11.0f, hdr.c_str(), 0.28f, {1.0f, 0.92f, 0.35f, 1.0f});

    if (pack.hasHardcore) {
        Color4 cBg = !m_hardcoreMode ? Color4{0.18f, 0.62f, 0.28f, 0.95f} : Color4{0.15f, 0.18f, 0.24f, 0.9f};
        Color4 hBg = m_hardcoreMode ? Color4{0.78f, 0.20f, 0.20f, 0.95f} : Color4{0.15f, 0.18f, 0.24f, 0.9f};
        WinPlatform::DrawQuad(276.0f, 8.0f, 92.0f, 22.0f, cBg);
        font.Render(292.0f, 12.0f, "CASUAL", 0.26f, {1, 1, 1, 1});
        WinPlatform::DrawQuad(376.0f, 8.0f, 94.0f, 22.0f, hBg);
        font.Render(386.0f, 12.0f, "HARDCORE", 0.26f, {1, 1, 1, 1});
    }

    float btnW = (cols == 3) ? 74.0f : 62.0f;
    float btnH = 56.0f;
    float gapX = (cols == 3) ? 26.0f : 12.0f;
    float gapY = 16.0f;
    float totalW = cols * btnW + (cols - 1) * gapX;
    float totalH = rows * btnH + (rows - 1) * gapY;
    float startX = (480.0f - totalW) * 0.5f;
    float startY = 58.0f + std::max(0.0f, (226.0f - totalH) * 0.5f);

    for (int i = 0; i < count; ++i) {
        int r = i / cols;
        int c = i % cols;
        float bx = startX + c * (btnW + gapX);
        float by = startY + r * (btnH + gapY);
        bool sel = (i == m_selectedSlot);
        const LevelRecord* rec = m_save.GetRecord(lvls[i]);
        bool done = (rec && rec->completed);
        int stars = done ? rec->stars : 0;

        Color4 border = sel ? Color4{1.0f, 0.88f, 0.20f, 1.0f} : (done ? Color4{0.35f, 0.92f, 0.45f, 0.9f} : Color4{0.40f, 0.48f, 0.62f, 0.85f});
        Color4 bg = sel ? Color4{0.20f, 0.30f, 0.48f, 0.94f} : Color4{0.10f, 0.14f, 0.22f, 0.86f};
        WinPlatform::DrawQuad(bx - 2.0f, by - 2.0f, btnW + 4.0f, btnH + 4.0f, border);
        WinPlatform::DrawQuad(bx, by, btnW, btnH, bg);

        const char* tileSpr = (stars >= 3) ? "2x_map_button_level_gold" : "2x_map_button_level_open";
        atl.DrawSpriteCentered(tileSpr, bx + btnW * 0.5f, by + btnH * 0.42f, 0.38f, 0.38f);

        char numBuf[16];
        std::snprintf(numBuf, sizeof(numBuf), "%d", i + 1);
        font.Render(bx + btnW * 0.5f - (i + 1 >= 10 ? 10.0f : 5.0f), by + 9.0f, numBuf, 0.40f, {1.0f, 1.0f, 1.0f, 1.0f});

        // Draw 3 small star slots at bottom of tile using official 40x39 2x_global_map_star
        for (int s = 0; s < 3; ++s) {
            float sx = bx + btnW * 0.5f + (s - 1) * 14.0f;
            float sy = by + btnH - 10.0f;
            Color4 stCol = (s < stars) ? Color4{1.0f, 1.0f, 1.0f, 1.0f} : Color4{0.25f, 0.28f, 0.36f, 0.55f};
            atl.DrawSpriteCentered("2x_global_map_star", sx, sy, 0.28f, 0.28f, 0.0f, stCol);
        }
    }

    WinPlatform::DrawQuad(0.0f, 294.0f, 480.0f, 26.0f, {0.0f, 0.0f, 0.0f, 0.68f});
    if (m_selectedSlot >= 0 && m_selectedSlot < count) {
        int lid = lvls[m_selectedSlot];
        const LevelRecord* rec = m_save.GetRecord(lid);
        char bar[128];
        if (rec && rec->completed) {
            std::snprintf(bar, sizeof(bar), "LVL %d  BEST: %.2fs  STARS: %d/3  |  ENTER: PLAY  ESC: BACK",
                          lid, rec->bestTime, rec->stars);
        } else {
            std::snprintf(bar, sizeof(bar), "LVL %d  NOT CLEARED  |  ENTER/CLICK: PLAY  ESC: BACK", lid);
        }
        font.Render(14.0f, 300.0f, bar, 0.25f, {0.92f, 0.95f, 1.0f, 1.0f});
    }
}

void GameApp::DrawPausedOverlay() {
    WinPlatform::SetOrthoProjection(480.0f, 320.0f);
    WinPlatform::DrawQuad(0.0f, 0.0f, 480.0f, 320.0f, {0.02f, 0.04f, 0.08f, 0.68f});

    float px = 135.0f, py = 24.0f, pw = 210.0f, ph = 270.0f;
    WinPlatform::DrawQuad(px - 2.0f, py - 2.0f, pw + 4.0f, ph + 4.0f, {1.0f, 0.88f, 0.25f, 0.95f});
    WinPlatform::DrawQuad(px, py, pw, ph, {0.08f, 0.11f, 0.18f, 0.95f});

    const HgeFont& font = m_world.GetFont();
    font.Render(px + 62.0f, py + 8.0f, "PAUSED", 0.42f, {1.0f, 0.92f, 0.35f, 1.0f});

    std::string labels[8] = {
        "RESUME  [ESC]",
        "RESTART LEVEL  [R]",
        "LEVEL / WORLD MAP  [M]",
        std::string("SFX: ") + (m_save.sfxEnabled ? "ON" : "OFF"),
        std::string("MUSIC: ") + (m_save.musicEnabled ? "ON" : "OFF"),
        std::string("FULLSCREEN: ") + (WinPlatform::IsFullscreen() ? "ON" : "OFF") + "  [F11]",
        std::string("SHOW FPS: ") + (m_save.showFps ? "ON" : "OFF") + "  [F1]",
        "QUIT GAME"
    };

    for (int i = 0; i < 8; ++i) {
        float by = py + 34.0f + i * 28.0f;
        bool sel = (i == m_pauseCursor);
        Color4 bg = sel ? Color4{0.22f, 0.46f, 0.72f, 0.96f} : Color4{0.14f, 0.18f, 0.28f, 0.92f};
        WinPlatform::DrawQuad(px + 10.0f, by, pw - 20.0f, 24.0f, bg);
        font.Render(px + 20.0f, by + 5.0f, labels[i].c_str(), 0.27f,
                    sel ? Color4{1.0f, 0.95f, 0.40f, 1.0f} : Color4{0.92f, 0.95f, 1.0f, 1.0f});
    }
}

void GameApp::DrawLevelCompleteOverlay() {
    WinPlatform::SetOrthoProjection(480.0f, 320.0f);
    WinPlatform::DrawQuad(0.0f, 0.0f, 480.0f, 320.0f, {0.02f, 0.04f, 0.08f, 0.72f});

    float px = 76.0f, py = 54.0f, pw = 328.0f, ph = 194.0f;
    WinPlatform::DrawQuad(px - 2.0f, py - 2.0f, pw + 4.0f, ph + 4.0f, {1.0f, 0.86f, 0.22f, 0.98f});
    WinPlatform::DrawQuad(px, py, pw, ph, {0.08f, 0.12f, 0.20f, 0.96f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();

    font.Render(px + 66.0f, py + 12.0f, "LEVEL COMPLETE!", 0.46f, {0.35f, 1.0f, 0.45f, 1.0f});

    // Big 1-3 earned stars row (using official golden 2x_global_map_star)
    for (int s = 0; s < 3; ++s) {
        float sx = 240.0f + (s - 1) * 58.0f;
        float sy = py + 72.0f;
        Color4 stCol = (s < m_lastEarnedStars) ? Color4{1.0f, 1.0f, 1.0f, 1.0f} : Color4{0.22f, 0.26f, 0.34f, 0.55f};
        atl.DrawSpriteCentered("2x_global_map_star", sx, sy, 1.05f, 1.05f, 0.0f, stCol);
    }

    char stat1[128];
    std::snprintf(stat1, sizeof(stat1), "TIME: %.2fs   (3-STAR <= %.1fs   2-STAR <= %.1fs)",
                  m_lastClearTime, m_world.GetStarTime3(), m_world.GetStarTime2());
    font.Render(px + 18.0f, py + 106.0f, stat1, 0.25f, {1.0f, 0.95f, 0.85f, 1.0f});

    const LevelRecord* rec = m_save.GetRecord(m_world.GetCurrentLevel());
    char stat2[128];
    std::snprintf(stat2, sizeof(stat2), "MUSHROOMS: %d/%d   |   BEST TIME: %.2fs   |   SAVED!",
                  m_lastMushrooms, m_world.GetTotalCollectibles(),
                  (rec && rec->completed) ? rec->bestTime : m_lastClearTime);
    font.Render(px + 18.0f, py + 124.0f, stat2, 0.24f, {0.75f, 0.92f, 1.0f, 1.0f});

    const char* btnLabels[3] = { "NEXT [ENTER]", "REPLAY [R]", "MAP [M]" };
    float xs[3] = { 92.0f, 194.0f, 296.0f };
    for (int i = 0; i < 3; ++i) {
        bool sel = (i == m_endCursor);
        Color4 bg = sel ? Color4{0.20f, 0.56f, 0.30f, 0.96f} : Color4{0.16f, 0.22f, 0.34f, 0.92f};
        WinPlatform::DrawQuad(xs[i], 202.0f, 92.0f, 26.0f, bg);
        font.Render(xs[i] + 8.0f, 208.0f, btnLabels[i], 0.25f,
                    sel ? Color4{1.0f, 0.96f, 0.40f, 1.0f} : Color4{1.0f, 1.0f, 1.0f, 1.0f});
    }
}

void GameApp::Draw() {
    if (m_screen == AppScreen::WorldSelect) {
        DrawWorldSelect();
        return;
    }
    if (m_screen == AppScreen::LevelSelect) {
        DrawLevelSelect();
        return;
    }

    m_world.Draw(m_debugOverlay);

    const HgeFont& font = m_world.GetFont();
    std::string lbl = FormatCurrentLevelLabel();
    char hud[180];
    std::snprintf(hud, sizeof(hud), "%s  T %.1f  D %d  I %d",
                  lbl.c_str(), m_world.GetLevelTime(),
                  m_world.GetDeaths(), m_world.GetCollected());
    WinPlatform::DrawQuad(6.0f, 5.0f, 344.0f, 19.0f, {0.0f, 0.0f, 0.0f, 0.48f});
    font.Render(10.0f, 7.0f, hud, 0.33f, {1.0f, 1.0f, 1.0f, 1.0f});

    // Clickable PAUSE & MAP buttons on HUD top-right
    WinPlatform::DrawQuad(356.0f, 5.0f, 52.0f, 19.0f, {0.14f, 0.20f, 0.32f, 0.78f});
    font.Render(361.0f, 7.0f, "ESC", 0.28f, {0.90f, 0.95f, 1.0f, 1.0f});
    WinPlatform::DrawQuad(412.0f, 5.0f, 62.0f, 19.0f, {0.10f, 0.16f, 0.28f, 0.78f});
    font.Render(418.0f, 7.0f, "MAP [M]", 0.28f, {1.0f, 0.92f, 0.35f, 1.0f});

    // Optional real-time FPS / frame-time badge (SHOW FPS in pause menu or F1 debug mode)
    if (m_save.showFps || m_debugOverlay) {
        char fpsBuf[64];
        std::snprintf(fpsBuf, sizeof(fpsBuf), "%.0f FPS %.1fMS %dHZ",
                      WinPlatform::GetFps(), WinPlatform::GetFrameTimeMs(),
                      WinPlatform::GetDisplayRefreshRate());
        WinPlatform::DrawQuad(316.0f, 27.0f, 158.0f, 16.0f, {0.0f, 0.0f, 0.0f, 0.58f});
        font.Render(321.0f, 29.0f, fpsBuf, 0.24f, {0.40f, 1.0f, 0.55f, 1.0f});
    }

    if (m_screen == AppScreen::Paused) {
        DrawPausedOverlay();
    } else if (m_screen == AppScreen::LevelComplete) {
        DrawLevelCompleteOverlay();
    } else if (m_screen == AppScreen::MainMenu) {
        WinPlatform::DrawQuad(0.0f, 0.0f, 480.0f, 320.0f, {0.05f, 0.07f, 0.12f, 0.84f});
        m_world.GetAtlases().DrawSpriteCentered("2x_logo_minidash", 240.0f, 102.0f, 0.5f, 0.5f);
        WinPlatform::DrawQuad(135.0f, 176.0f, 210.0f, 32.0f, {0.18f, 0.45f, 0.24f, 0.92f});
        font.Render(156.0f, 184.0f, "PRESS ENTER / CLICK PLAY", 0.34f, {1.0f, 0.95f, 0.35f, 1.0f});
        WinPlatform::DrawQuad(155.0f, 218.0f, 170.0f, 26.0f, {0.22f, 0.28f, 0.48f, 0.92f});
        font.Render(169.0f, 224.0f, "H: THE POSSIBLE GAME", 0.27f, {0.65f, 0.95f, 1.0f, 1.0f});
        font.Render(36.0f, 256.0f, "1-4: MAIN/TUT  5-0: BONUS 1-6  ESC: PAUSE  F11: FULLSCREEN", 0.24f, {0.82f, 0.88f, 0.96f, 1.0f});
    }
}

void GameApp::Shutdown() {
    m_save.Save();
    m_world.Shutdown();
}
