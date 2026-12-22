#include "game/GameApp.h"
#include "platform/win_platform.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cmath>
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

    struct ShopCharInfo {
        const char* openSprite;
        const char* closeSprite;
        int cost;
    };

    constexpr ShopCharInfo kShopChars[8] = {
        { "2x_char_minidash_open",    "2x_char_minidash_open",    0 },
        { "2x_char_demon_open",       "2x_char_demon_close",     10 },
        { "2x_char_jario_open",       "2x_char_jario_close",     15 },
        { "2x_char_slicker_open",     "2x_char_slicker_close",   20 },
        { "2x_char_star_open",        "2x_char_star_close",      25 },
        { "2x_char_stickmen_open",    "2x_char_stickmen_close",  30 },
        { "2x_char_zombie_open",      "2x_char_zombie_close",    35 },
        { "2x_char_possibleguy_open", "2x_char_possibleguy_close", 50 }
    };

    constexpr const char* kShopShortNames[8] = {
        "MINI DASH", "DEMON", "MR. JARIO", "SLICKER",
        "SUPERSTAR", "STICKMAN", "ZOMBIE", "POSSIBLE"
    };

    struct SecretCatalogItem {
        const char* sprite;
        const char* title;
    };

    // Exact 32 Secret Items matching GameRect.cpp kSecretItemSprites[0..31]
    constexpr SecretCatalogItem kSecretCatalog[32] = {
        { "secret_item_alien_egg",         "ALIEN EGG" },
        { "secret_item_angrybird",         "ANGRY BIRD" },
        { "secret_item_bejuweled",         "BEJEWELED GEM" },
        { "secret_item_bfg",               "BFG-9000" },
        { "secret_item_burger",            "SUPER BURGER" },
        { "secret_item_calculator",        "RETRO CALCULATOR" },
        { "secret_item_candy",             "SWEET CANDY" },
        { "secret_item_death_worm",        "DEATH WORM" },
        { "secret_item_finger",            "FOAM FINGER" },
        { "secret_item_fruit_ninja",       "FRUIT NINJA" },
        { "secret_item_hl_crowbar",        "CROWBAR" },
        { "secret_item_impossible",        "IMPOSSIBLE CUBE" },
        { "secret_item_joker",             "JOKER CARD" },
        { "secret_item_kenny",             "ORANGE PARKA" },
        { "secret_item_mario_cap",         "PLUMBER CAP" },
        { "secret_item_minecraft",         "CRAFT BLOCK" },
        { "secret_item_nemo",              "CLOWNFISH" },
        { "secret_item_nunchaku",          "NUNCHAKU" },
        { "secret_item_pacman",            "ARCADE CHOMPER" },
        { "secret_item_ring",              "ONE RING" },
        { "secret_item_predator_helmet",   "HUNTER HELMET" },
        { "secret_item_scissors",          "GOLDEN SCISSORS" },
        { "secret_item_scrabble",          "WORD TILE" },
        { "secret_item_shrek_cookie",      "GINGERBREAD" },
        { "secret_item_simpsons_doughnut", "PINK DONUT" },
        { "secret_item_splinter_cell",     "STEALTH GOGGLES" },
        { "secret_item_terminator",        "CYBORG SKULL" },
        { "secret_item_tetris",            "TETROMINO" },
        { "secret_item_toiletsink",        "PLUNGER" },
        { "secret_item_worms_sheep",       "SUPER SHEEP" },
        { "secret_item_zombie",            "ZOMBIE HEAD" },
        { "secret_item_knight",            "KNIGHT HELM" }
    };

    struct MissionDef {
        const char* title;
        const char* desc;
        const char* icon;
        int target;
    };

    constexpr int kMissionCount = 18;
    constexpr MissionDef kMissions[kMissionCount] = {
        { "WARMING UP",          "CLEAR 1 LEVEL",                    "2x_ach_ico_warmingup",          1 },
        { "I CAN DO THIS",       "CLEAR 18 LEVELS",                  "2x_ach_ico_icandothis",        18 },
        { "PRO GAMER",           "EARN 50 STARS",                    "2x_ach_ico_progamer",          50 },
        { "EPIC GAMER",          "EARN 150 STARS",                   "2x_ach_ico_epicgamer",        150 },
        { "I AM LEGEND",         "EARN 300 STARS",                   "2x_ach_ico_iamlegend",        300 },
        { "EASY PEASY",          "EARN 3 STARS ON 10 LEVELS",        "2x_ach_ico_easypeasy",         10 },
        { "FLASH",               "CLEAR 5 LEVELS IN UNDER 5S",       "2x_ach_ico_flash",              5 },
        { "SHROOM HUNTER",       "COLLECT 25 MUSHROOMS",             "2x_ach_ico_shroomhunter",      25 },
        { "SHROOM DESTROYER",    "COLLECT 100 MUSHROOMS",            "2x_ach_ico_shroomdestroyer",  100 },
        { "MAGIC FINDER",        "FIND 5 SECRET ITEMS",              "2x_ach_ico_magicfinder",        5 },
        { "KNOW ALL SECRETS",    "FIND ALL 32 SECRET ITEMS",         "2x_ach_ico_knowallsecrets",    32 },
        { "JUMPER",              "JUMP 250 TIMES",                   "2x_ach_ico_jumper",           250 },
        { "BALLOON MASTER",      "POP 25 BALLOONS",                  "2x_ach_ico_balloonmaster",     25 },
        { "TELEPORTATION",       "USE PORTALS 25 TIMES",             "2x_ach_ico_teleportation",     25 },
        { "SHIELDED",            "SURVIVE A HIT WITH SHIELD",        "2x_ach_ico_shielded",           1 },
        { "UNDYING",             "DIE 50 TIMES ACROSS LEVELS",       "2x_ach_ico_undying",           50 },
        { "HUMAN TORCH",         "DIE TO FIRE OR SHOCK 10 TIMES",    "2x_ach_ico_torch",             10 },
        { "POSSIBLE IMPOSSIBLE", "CLEAR THE POSSIBLE GAME",          "2x_ach_ico_possibleimpossible", 1 }
    };

    int GetMissionProgress(const SaveSystem& save, int idx) {
        switch (idx) {
            case 0:  return save.GetCompletedCount();
            case 1:  return save.GetCompletedCount();
            case 2:  return save.GetTotalStars();
            case 3:  return save.GetTotalStars();
            case 4:  return save.GetTotalStars();
            case 5:  return save.GetThreeStarCount();
            case 6:  return save.fastClearCount;
            case 7:  return save.lifetimeMushrooms;
            case 8:  return save.lifetimeMushrooms;
            case 9:  return save.GetSecretsCount();
            case 10: return save.GetSecretsCount();
            case 11: return save.totalJumps;
            case 12: return save.totalBalloons;
            case 13: return save.totalPortals;
            case 14: return save.totalShieldUses;
            case 15: return save.totalDeaths;
            case 16: return save.totalFireDeaths + save.totalElectricDeaths;
            case 17: return save.miniGameCleared ? 1 : 0;
            default: return 0;
        }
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

    if (enableAudioOutput) {
        WinPlatform::InitUserDataStorage();
    }
    m_save.Load(WinPlatform::GetDefaultSavePath());
    m_world.GetAudio().SetSfxVolume(m_save.sfxVolume);
    m_world.GetAudio().SetMusicVolume(m_save.musicVolume);
    m_world.GetAudio().SetSfxEnabled(enableAudioOutput && m_save.sfxEnabled);
    m_world.GetAudio().SetMusicEnabled(enableAudioOutput && m_save.musicEnabled);
    if (enableAudioOutput && m_save.widescreen) {
        WinPlatform::SetWidescreen(true, !m_save.fullscreen);
    }
    if (enableAudioOutput && m_save.fullscreen) {
        WinPlatform::SetFullscreen(true);
    }

    if (!m_save.IsCharUnlocked(m_save.selectedCharacter)) {
        m_save.selectedCharacter = 0;
    }
    m_world.SetCharacter(m_save.selectedCharacter);
    m_world.SetMagnetEnabled(m_save.magnetUnlocked && m_save.magnetEnabled);
    m_world.SetGhostEnabled(m_save.ghostEnabled);
    m_world.SetJuiceEnabled(m_save.fxJuiceEnabled);
    m_world.SetHitstopEnabled(enableAudioOutput);

    BuildWorldPacks();
    BuildLevelMetaAndUpgradeLegacyGold();
    RefreshGhostCache();
    if (const Texture* t = m_world.GetAtlases().LoadStandalone("images/2x_global_map_background.jpg")) {
        m_mapBgTex = *t;
    }
    if (const Texture* t = m_world.GetAtlases().LoadStandalone("images/2x_shop_background.jpg")) {
        m_shopBgTex = *t;
    }
    if (const Texture* t = m_world.GetAtlases().LoadStandalone("images/2x_achsecrets_background.png")) {
        m_achBgTex = *t;
    }

    if (!m_world.LoadLevel(1)) {
        m_world.LoadLevel(0);
    }
    m_prevLevelDeaths = 0;
    SyncCurrentWorldFromLevel(m_world.GetCurrentLevel());
    SetScreen(AppScreen::MainMenu);
    return true;
}

void GameApp::BuildLevelMetaAndUpgradeLegacyGold() {
    m_levelMetaCache.clear();
    m_maxEarnableStars = 0;
    std::string assetsRoot = WinPlatform::FindAssetsRoot();
    auto scanList = [&](const std::vector<int>& lvls) {
        for (int lv : lvls) {
            if (m_levelMetaCache.count(lv)) continue;
            LevelLoader::LevelMeta meta;
            if (LevelLoader::ReadLevelMeta(assetsRoot, lv, meta)) {
                m_levelMetaCache[lv] = meta;
                if (meta.hasExitDoor) m_maxEarnableStars += 3;
            }
        }
    };
    for (const auto& p : m_packs) {
        scanList(p.casualLevels);
        scanList(p.hardcoreLevels);
    }
    RunLegacyGoldUpgradeCheck();
}

void GameApp::RunLegacyGoldUpgradeCheck() {
    bool anyUpgraded = false;
    for (const auto& kv : m_levelMetaCache) {
        const LevelRecord* rec = m_save.GetRecord(kv.first);
        if (rec && rec->completed && rec->stars == 3 && rec->bestTime > 0.01f &&
            kv.second.goldTime > 0.5f && rec->bestTime <= kv.second.goldTime) {
            if (m_save.UpgradeRecordToGold(kv.first)) {
                anyUpgraded = true;
            }
        }
    }
    if (anyUpgraded && m_audioPlaybackAllowed) {
        m_save.Save();
    }
}

void GameApp::RefreshGhostCache() {
    m_cachedGhostLevels.clear();
    for (const auto& p : m_packs) {
        for (int lv : p.casualLevels) {
            if (World::HasSavedGhostFile(lv)) m_cachedGhostLevels.insert(lv);
        }
        for (int lv : p.hardcoreLevels) {
            if (World::HasSavedGhostFile(lv)) m_cachedGhostLevels.insert(lv);
        }
    }
}

void GameApp::SetScreen(AppScreen s) {
    AppScreen prev = m_screen;
    m_screen = s;
    m_menuMouseX = -1.0f;
    m_menuMouseY = -1.0f;
    if (s != AppScreen::Playing) {
        m_mouseIdleTimer = 0.0f;
        WinPlatform::SetCursorVisible(true);
        m_lastHorizDir = 0;
        m_prevRawLeft = false;
        m_prevRawRight = false;
        m_world.GetAudio().SetMusicPitchScale(1.0f);
    }
    if (s != AppScreen::Playing && s != AppScreen::Paused && s != AppScreen::LevelComplete &&
        !(s == AppScreen::CharacterShop && m_shopReturnScreen == AppScreen::Paused)) {
        AbortWorldRush();
    }
    if (s == AppScreen::LevelSelect) {
        RefreshGhostCache();
    }
    if (s == AppScreen::LevelEditor) {
        m_editorPlaytest = false;
        m_editor.Init(m_world.GetAtlases(), WinPlatform::FindAssetsRoot());
    }
    if (m_audioPlaybackAllowed && prev != s && s != AppScreen::Paused && prev != AppScreen::Paused) {
        m_fadeAlpha = 0.55f;
    }
    if (s == AppScreen::Paused) {
        m_pauseCursor = 0;
        if (prev != AppScreen::Paused) m_world.GetAudio().PlaySoundEffect("panel_move");
    }
    if (s == AppScreen::LevelComplete) {
        m_endCursor = 0;
        m_endAnimTimer = 0.0f;
        if (prev != AppScreen::LevelComplete) {
            m_world.GetAudio().PlaySoundEffect("teeth_panel1");
            if (!m_rushFinished && !m_lastWasPracticeRun && m_lastEarnedStars >= 4) {
                m_world.GetAudio().PlaySoundEffect("achievment_unlock");
            }
        }
    }
    SyncMusicForCurrentState();
}

void GameApp::ResolveSocd(bool rawLeft, bool rawRight, bool prevLeft, bool prevRight,
                          int& lastDir, bool& outLeft, bool& outRight) {
    if (rawLeft && !prevLeft) lastDir = -1;
    if (rawRight && !prevRight) lastDir = 1;
    if (rawLeft && rawRight) {
        if (lastDir < 0) { outLeft = true; outRight = false; }
        else if (lastDir > 0) { outLeft = false; outRight = true; }
        else { outLeft = false; outRight = false; }
    } else {
        outLeft = rawLeft;
        outRight = rawRight;
        if (!rawLeft && !rawRight) lastDir = 0;
        else if (rawLeft) lastDir = -1;
        else if (rawRight) lastDir = 1;
    }
}

void GameApp::SyncMusicForCurrentState() {
    if (!m_audioPlaybackAllowed) return;
    // Exact NDK SwitchSoundtrack: all menu/map/shop/secrets/missions screens play minidash_theme seamlessly!
    // (world_select.ogg is a 0.4s one-shot SFX triggered when selecting a world, NOT looping BGM!)
    if (m_screen == AppScreen::MainMenu || m_screen == AppScreen::WorldSelect ||
        m_screen == AppScreen::LevelSelect || m_screen == AppScreen::CharacterShop ||
        m_screen == AppScreen::SecretsGallery || m_screen == AppScreen::MissionsList ||
        m_screen == AppScreen::LevelEditor) {
        m_world.GetAudio().PlayMusic("minidash_theme");
    } else if (m_screen == AppScreen::Playing || m_screen == AppScreen::Paused || m_screen == AppScreen::LevelComplete) {
        if (m_selectedPack >= 0 && m_selectedPack < (int)m_packs.size()) {
            m_world.GetAudio().PlayMusic(m_packs[m_selectedPack].bgmTrack);
        }
    }
}

void GameApp::EvaluateMissions() {
    for (int i = 0; i < kMissionCount; ++i) {
        if (m_save.HasMission(i)) continue;
        if (GetMissionProgress(m_save, i) >= kMissions[i].target) {
            if (m_save.UnlockMission(i)) {
                m_missionToastTimer = 3.2f;
                m_missionToastTitle = kMissions[i].title;
                m_missionToastIcon = kMissions[i].icon;
                m_world.GetAudio().PlaySoundEffect("achievment_unlock");
            }
        }
    }
}

bool GameApp::LoadLevel(int lvl) {
    m_world.SetCharacter(m_save.selectedCharacter);
    m_world.SetMagnetEnabled(m_save.magnetUnlocked && m_save.magnetEnabled);
    m_world.SetGhostEnabled(m_save.ghostEnabled);
    m_world.SetJuiceEnabled(m_save.fxJuiceEnabled);
    m_world.SetHitstopEnabled(m_audioPlaybackAllowed);
    if (!m_world.LoadLevel(lvl)) return false;
    m_prevLevelDeaths = 0;
    if (!m_rushActive) {
        SyncCurrentWorldFromLevel(lvl);
    }
    return true;
}

void GameApp::StartLevel(int lvl) {
    m_rushActive = false;
    m_rushFinished = false;
    if (LoadLevel(lvl)) {
        SetScreen(AppScreen::Playing);
    }
}

int GameApp::GetSecretIndexForLevel(int lvl) {
    // Exact 32 secret item locations verified across all 180 campaign levels (tid=99)
    switch (lvl) {
        case 1:   return 15; case 4:   return 8;  case 7:   return 4;  case 10:  return 19;
        case 16:  return 28; case 17:  return 12; case 27:  return 11; case 30:  return 27;
        case 31:  return 16; case 41:  return 18; case 53:  return 22; case 54:  return 2;
        case 59:  return 31; case 62:  return 10; case 64:  return 5;  case 68:  return 25;
        case 71:  return 3;  case 78:  return 14; case 87:  return 30; case 105: return 1;
        case 110: return 23; case 112: return 9;  case 114: return 29; case 118: return 24;
        case 126: return 20; case 131: return 7;  case 138: return 6;  case 158: return 0;
        case 168: return 21; case 174: return 13; case 182: return 26; case 195: return 17;
        default:  return -1;
    }
}

std::string GameApp::ActiveRushKey() const {
    if (m_selectedPack < 0 || m_selectedPack >= (int)m_packs.size()) return "world1_c";
    const WorldPack& p = m_packs[(size_t)m_selectedPack];
    return p.id + ((p.hasHardcore && m_hardcoreMode) ? "_h" : "_c");
}

void GameApp::ShowActionToast(const std::string& msg, const Color4& col) {
    m_actionToastText = msg;
    m_actionToastColor = col;
    m_actionToastTimer = 2.2f;
}

void GameApp::StartWorldRush() {
    if (m_selectedPack < 0 || m_selectedPack >= (int)m_packs.size()) return;
    if (m_packs[(size_t)m_selectedPack].id == "extra") return; // Extra contains dev/sandbox levels without exit doors
    const auto& lvls = ActiveLevelList();
    if (lvls.empty()) return;
    m_rushActive = true;
    m_rushFinished = false;
    m_rushWasNewBest = false;
    m_rushLevelIdx = 0;
    m_rushTotalTime = 0.0f;
    m_rushTotalDeaths = 0;
    if (LoadLevel(lvls[0])) {
        m_selectedSlot = 0;
        SetScreen(AppScreen::Playing);
        char buf[64];
        std::snprintf(buf, sizeof(buf), "WORLD RUSH STARTED  (1/%d)!", (int)lvls.size());
        ShowActionToast(buf, {1.0f, 0.86f, 0.25f, 1.0f});
    } else {
        m_rushActive = false;
    }
}

void GameApp::AbortWorldRush() {
    m_rushActive = false;
    m_rushFinished = false;
}

bool GameApp::QuickSwitchHero() {
    if (m_rushActive) {
        ShowActionToast("HERO LOCKED DURING WORLD RUSH", {1.0f, 0.58f, 0.34f, 1.0f});
        return false;
    }
    if (!m_world.CanQuickSwitchHero()) return false;
    int cur = m_save.selectedCharacter;
    for (int step = 1; step < 8; ++step) {
        int cand = (cur + step) % 8;
        if (m_save.IsCharUnlocked(cand)) {
            m_save.selectedCharacter = cand;
            m_world.SetCharacter(cand);
            m_world.GetAudio().PlaySoundEffect("character_appearance", 0.78f);
            if (m_audioPlaybackAllowed) m_save.Save();
            char buf[96];
            std::snprintf(buf, sizeof(buf), "HERO: %s - %s",
                          World::GetCharacterName(cand), World::GetCharacterAbilityDesc(cand));
            ShowActionToast(buf, {0.55f, 0.96f, 1.0f, 1.0f});
            return true;
        }
    }
    ShowActionToast("UNLOCK MORE HEROES IN SHOP [C]", {1.0f, 0.85f, 0.35f, 1.0f});
    return false;
}

void GameApp::ForceLevelCompleteForPreview(int earnedStars, float clearTime) {
    m_lastEarnedStars = earnedStars;
    m_lastClearTime = clearTime;
    m_lastMushrooms = 1;
    m_lastWasNewBest = true;
    m_lastWasWorldComplete = false;
    m_lastWasPracticeRun = false;
    m_lastPrevBestTime = 0.0f;
    m_rushFinished = false;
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
                    std::snprintf(buf, sizeof(buf), "%s C-%d", p.title.c_str(), (int)j + 1);
                } else {
                    std::snprintf(buf, sizeof(buf), "%s-%d", p.title.c_str(), (int)j + 1);
                }
                return buf;
            }
        }
        for (size_t j = 0; j < p.hardcoreLevels.size(); ++j) {
            if (p.hardcoreLevels[j] == cur) {
                char buf[64];
                std::snprintf(buf, sizeof(buf), "%s H-%d", p.title.c_str(), (int)j + 1);
                return buf;
            }
        }
    }
    char buf[32];
    std::snprintf(buf, sizeof(buf), "LVL %d", cur);
    return buf;
}

bool GameApp::PollMenuMouse(float& outMx, float& outMy, bool& outClicked) {
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    outMx = mx - (WinPlatform::GetBaseVirtualWidth() - 480.0f) * 0.5f;
    outMy = my;
    outClicked = WinPlatform::WasMousePressed(0);
    bool moved = (m_menuMouseX >= 0.0f) &&
                 (std::fabs(mx - m_menuMouseX) > 0.5f || std::fabs(my - m_menuMouseY) > 0.5f);
    m_menuMouseX = mx;
    m_menuMouseY = my;
    return moved || outClicked;
}

void GameApp::CycleCuratedLevel(int dir) {
    std::vector<int> allLevels;
    allLevels.reserve(180);
    for (const auto& p : m_packs) {
        for (int lv : p.casualLevels) allLevels.push_back(lv);
        if (p.hasHardcore) {
            for (int lv : p.hardcoreLevels) allLevels.push_back(lv);
        }
    }
    if (allLevels.empty()) return;
    int cur = m_world.GetCurrentLevel();
    int idx = -1;
    for (int i = 0; i < (int)allLevels.size(); ++i) {
        if (allLevels[i] == cur) { idx = i; break; }
    }
    int n = (int)allLevels.size();
    int nextIdx = (idx < 0) ? 0 : ((idx + dir % n + n) % n);
    StartLevel(allLevels[(size_t)nextIdx]);
}

void GameApp::UpdateMainMenu() {
    constexpr int kNumItems = 7;
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    auto triggerMenu = [&](int idx) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        if (idx == 0) {
            SetScreen(AppScreen::WorldSelect);
        } else if (idx == 1) {
            m_shopReturnScreen = AppScreen::MainMenu;
            SetScreen(AppScreen::CharacterShop);
        } else if (idx == 2) {
            SetScreen(AppScreen::SecretsGallery);
        } else if (idx == 3) {
            SetScreen(AppScreen::MissionsList);
        } else if (idx == 4) {
            SetScreen(AppScreen::LevelEditor);
        } else if (idx == 5) {
            StartLevel(20);
        } else if (idx == 6) {
            m_quit = true;
        }
    };

    for (int i = 0; i < kNumItems; ++i) {
        float bx = 135.0f;
        float by = 104.0f + i * 26.0f;
        if (PointInRect(mx, my, bx, by, 210.0f, 22.0f)) {
            if (allowHover) m_menuCursor = i;
            if (clicked) {
                triggerMenu(i);
                return;
            }
        }
    }

    if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed || wheel < -0.1f) {
        m_menuCursor = (m_menuCursor + 1) % kNumItems;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed || wheel > 0.1f) {
        m_menuCursor = (m_menuCursor + kNumItems - 1) % kNumItems;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        triggerMenu(m_menuCursor);
    } else if (WinPlatform::WasKeyPressed('E')) {
        triggerMenu(4);
    } else if (WinPlatform::WasKeyPressed('H')) {
        triggerMenu(5);
    } else if (WinPlatform::WasKeyPressed('C')) {
        triggerMenu(1);
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE)) {
        m_quit = true;
    }
}

void GameApp::UpdateWorldSelect() {
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    if (clicked && PointInRect(mx, my, 8.0f, 5.0f, 56.0f, 20.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(AppScreen::MainMenu);
        return;
    }
    if (clicked && PointInRect(mx, my, 206.0f, 5.0f, 70.0f, 20.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_shopReturnScreen = AppScreen::WorldSelect;
        SetScreen(AppScreen::CharacterShop);
        return;
    }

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
            if (allowHover) m_selectedPack = i;
            if (clicked) {
                m_world.GetAudio().PlaySoundEffect("world_select");
                SelectWorld(i, false);
                SetScreen(AppScreen::LevelSelect);
                return;
            }
        }
    }

    if (WinPlatform::WasKeyPressed('C')) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_shopReturnScreen = AppScreen::WorldSelect;
        SetScreen(AppScreen::CharacterShop);
        return;
    }

    if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed || wheel < -0.1f) {
        m_selectedPack = (m_selectedPack + 1) % (int)m_packs.size();
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed || wheel > 0.1f) {
        m_selectedPack = (m_selectedPack + (int)m_packs.size() - 1) % (int)m_packs.size();
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed) {
        if (m_selectedPack < 5) m_selectedPack = std::min(10, m_selectedPack + 5);
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed) {
        if (m_selectedPack >= 5) m_selectedPack = std::min(4, m_selectedPack - 5);
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        m_world.GetAudio().PlaySoundEffect("world_select");
        SelectWorld(m_selectedPack, false);
        SetScreen(AppScreen::LevelSelect);
        return;
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed(VK_BACK) || gp.backPressed) {
        SetScreen(AppScreen::MainMenu);
        return;
    }
}

void GameApp::UpdateLevelSelect() {
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    const WorldPack& pack = m_packs[m_selectedPack];
    const auto& lvls = ActiveLevelList();
    int count = (int)lvls.size();
    if (count <= 0) return;
    int cols = (count <= 9) ? 3 : 6;
    int rows = (count + cols - 1) / cols;

    if (clicked && PointInRect(mx, my, 10.0f, 8.0f, 60.0f, 24.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(AppScreen::WorldSelect);
        return;
    }
    const bool allowRush = (pack.id != "extra");
    const float rushBtnX = pack.hasHardcore ? 214.0f : 386.0f;
    const float rushBtnW = pack.hasHardcore ? 80.0f : 86.0f;
    if (allowRush && ((clicked && PointInRect(mx, my, rushBtnX, 8.0f, rushBtnW, 24.0f)) || WinPlatform::WasKeyPressed('G'))) {
        m_world.GetAudio().PlaySoundEffect("world_select");
        StartWorldRush();
        return;
    }
    if (pack.hasHardcore) {
        if (clicked && PointInRect(mx, my, 300.0f, 8.0f, 80.0f, 24.0f)) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            SelectWorld(m_selectedPack, false);
            return;
        }
        if (clicked && PointInRect(mx, my, 386.0f, 8.0f, 86.0f, 24.0f)) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            SelectWorld(m_selectedPack, true);
            return;
        }
        if (WinPlatform::WasKeyPressed(VK_TAB) || WinPlatform::WasKeyPressed('C') || WinPlatform::WasKeyPressed('H') || gp.shieldPressed || gp.slowMoPressed) {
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
            if (allowHover) m_selectedSlot = i;
            if (clicked) {
                m_world.GetAudio().PlaySoundEffect("mouseup");
                StartLevel(lvls[i]);
                return;
            }
        }
    }

    if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed || wheel < -0.1f) {
        m_selectedSlot = (m_selectedSlot + 1) % count;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed || wheel > 0.1f) {
        m_selectedSlot = (m_selectedSlot + count - 1) % count;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed) {
        if (m_selectedSlot + cols < count) m_selectedSlot += cols;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed) {
        if (m_selectedSlot - cols >= 0) m_selectedSlot -= cols;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        if (m_selectedSlot >= 0 && m_selectedSlot < count) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            StartLevel(lvls[m_selectedSlot]);
            return;
        }
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed(VK_BACK) || gp.backPressed) {
        SetScreen(AppScreen::WorldSelect);
        return;
    }
}

void GameApp::UpdateCharacterShop() {
    // Slots 0..7 = 8 Characters (incl. Possible Guy); Slots 8..10 = Shield (5), SlowMo (5), Shroom Magnet (15)
    constexpr int kTotalSlots = 11;
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    if (clicked && PointInRect(mx, my, 10.0f, 6.0f, 66.0f, 20.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(m_shopReturnScreen);
        return;
    }

    auto activateSlot = [&](int slot) {
        if (slot < 8) {
            if (m_save.IsCharUnlocked(slot)) {
                m_save.selectedCharacter = slot;
                m_world.SetCharacter(slot);
                m_save.Save();
                m_world.GetAudio().PlaySoundEffect("mouseup");
            } else if (m_save.totalMushrooms >= kShopChars[slot].cost) {
                m_save.totalMushrooms -= kShopChars[slot].cost;
                m_save.UnlockChar(slot);
                m_save.selectedCharacter = slot;
                m_world.SetCharacter(slot);
                m_save.Save();
                m_world.GetAudio().PlaySoundEffect("buy");
            } else {
                m_world.GetAudio().PlaySoundEffect("mouseover");
            }
        } else if (slot == 8) { // Buy Shield +1 (5 mushrooms)
            if (m_save.totalMushrooms >= 5) {
                m_save.totalMushrooms -= 5;
                m_save.shieldCount++;
                m_save.Save();
                m_world.GetAudio().PlaySoundEffect("buy");
            } else {
                m_world.GetAudio().PlaySoundEffect("mouseover");
            }
        } else if (slot == 9) { // Buy Slow-Mo +1 (5 mushrooms)
            if (m_save.totalMushrooms >= 5) {
                m_save.totalMushrooms -= 5;
                m_save.slowMoCount++;
                m_save.Save();
                m_world.GetAudio().PlaySoundEffect("buy");
            } else {
                m_world.GetAudio().PlaySoundEffect("mouseover");
            }
        } else if (slot == 10) { // Buy or Toggle Magnet (15 mushrooms)
            if (!m_save.magnetUnlocked) {
                if (m_save.totalMushrooms >= 15) {
                    m_save.totalMushrooms -= 15;
                    m_save.magnetUnlocked = true;
                    m_save.magnetEnabled = true;
                    m_world.SetMagnetEnabled(true);
                    m_save.Save();
                    m_world.GetAudio().PlaySoundEffect("buy");
                } else {
                    m_world.GetAudio().PlaySoundEffect("mouseover");
                }
            } else {
                m_save.magnetEnabled = !m_save.magnetEnabled;
                m_world.SetMagnetEnabled(m_save.magnetEnabled);
                m_save.Save();
                m_world.GetAudio().PlaySoundEffect("mouseup");
            }
        }
    };

    // Hit-test 8 character cards (row 1: y=50, w=54, gap=4 -> 10 + 8*54 + 7*4 = 470px)
    for (int i = 0; i < 8; ++i) {
        float x = 10.0f + i * 58.0f;
        float y = 50.0f;
        if (PointInRect(mx, my, x, y, 54.0f, 94.0f)) {
            if (allowHover) m_shopCursor = i;
            if (clicked) {
                activateSlot(i);
                return;
            }
        }
    }
    // Hit-test 3 powerup cards (row 2: y=174, w=144, h=84)
    for (int p = 0; p < 3; ++p) {
        float x = 14.0f + p * 154.0f;
        float y = 174.0f;
        if (PointInRect(mx, my, x, y, 144.0f, 84.0f)) {
            if (allowHover) m_shopCursor = 8 + p;
            if (clicked) {
                activateSlot(8 + p);
                return;
            }
        }
    }

    // Convenient [U] sandbox unlock-all-characters shortcut for instant testing / free play!
    if (WinPlatform::WasKeyPressed('U')) {
        m_save.UnlockAllChars();
        m_save.magnetUnlocked = true;
        m_save.magnetEnabled = true;
        m_world.SetMagnetEnabled(true);
        m_save.Save();
        m_world.GetAudio().PlaySoundEffect("achievment_unlock");
    }

    if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed || wheel < -0.1f) {
        m_shopCursor = (m_shopCursor + 1) % kTotalSlots;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed || wheel > 0.1f) {
        m_shopCursor = (m_shopCursor + kTotalSlots - 1) % kTotalSlots;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed) {
        if (m_shopCursor < 8) m_shopCursor = 8 + std::min(2, m_shopCursor / 3);
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed) {
        if (m_shopCursor >= 8) m_shopCursor = (m_shopCursor - 8) * 3;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        activateSlot(m_shopCursor);
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed(VK_BACK) || gp.backPressed) {
        SetScreen(m_shopReturnScreen);
    }
}

void GameApp::UpdateSecretsGallery() {
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    if (clicked && PointInRect(mx, my, 10.0f, 6.0f, 66.0f, 20.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(AppScreen::MainMenu);
        return;
    }

    for (int i = 0; i < 32; ++i) {
        int r = i / 8;
        int c = i % 8;
        float x = 16.0f + c * 57.0f;
        float y = 44.0f + r * 58.0f;
        if (PointInRect(mx, my, x, y, 50.0f, 50.0f)) {
            if (allowHover) m_secretCursor = i;
        }
    }

    if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed) {
        m_secretCursor = (m_secretCursor + 1) % 32;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed) {
        m_secretCursor = (m_secretCursor + 31) % 32;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed || wheel < -0.1f) {
        m_secretCursor = (m_secretCursor + 8) % 32;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed || wheel > 0.1f) {
        m_secretCursor = (m_secretCursor + 24) % 32;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed(VK_BACK) || gp.backPressed) {
        SetScreen(AppScreen::MainMenu);
    }
}

void GameApp::UpdateMissionsList() {
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    if (clicked && PointInRect(mx, my, 10.0f, 6.0f, 66.0f, 20.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(AppScreen::MainMenu);
        return;
    }
    if (clicked && PointInRect(mx, my, 354.0f, 6.0f, 54.0f, 20.0f)) {
        m_missionPage = 0;
        if (m_missionCursor >= 10) m_missionCursor = 0;
        m_world.GetAudio().PlaySoundEffect("mouseup");
        return;
    }
    if (clicked && PointInRect(mx, my, 414.0f, 6.0f, 56.0f, 20.0f)) {
        m_missionPage = 1;
        if (m_missionCursor < 10) m_missionCursor = 10;
        m_world.GetAudio().PlaySoundEffect("mouseup");
        return;
    }

    int pageStart = (m_missionPage == 0) ? 0 : 10;
    int pageEnd   = (m_missionPage == 0) ? 10 : kMissionCount;
    for (int i = pageStart; i < pageEnd; ++i) {
        int local = i - pageStart;
        int c = local % 2;
        int r = local / 2;
        float x = 12.0f + c * 230.0f;
        float y = 40.0f + r * 47.0f;
        if (PointInRect(mx, my, x, y, 224.0f, 41.0f)) {
            if (allowHover) m_missionCursor = i;
        }
    }

    if (wheel < -0.1f && m_missionPage == 0) {
        m_missionPage = 1;
        m_missionCursor = 10;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (wheel > 0.1f && m_missionPage == 1) {
        m_missionPage = 0;
        m_missionCursor = 0;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_TAB) || WinPlatform::WasKeyPressed(VK_NEXT) || WinPlatform::WasKeyPressed(VK_PRIOR)) {
        m_missionPage = 1 - m_missionPage;
        m_missionCursor = (m_missionPage == 0) ? 0 : 10;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed) {
        m_missionCursor = (m_missionCursor + 1) % kMissionCount;
        m_missionPage = (m_missionCursor < 10) ? 0 : 1;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed) {
        m_missionCursor = (m_missionCursor + kMissionCount - 1) % kMissionCount;
        m_missionPage = (m_missionCursor < 10) ? 0 : 1;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed) {
        m_missionCursor = (m_missionCursor + 2) % kMissionCount;
        m_missionPage = (m_missionCursor < 10) ? 0 : 1;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed) {
        m_missionCursor = (m_missionCursor + kMissionCount - 2) % kMissionCount;
        m_missionPage = (m_missionCursor < 10) ? 0 : 1;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed(VK_BACK) || gp.backPressed) {
        SetScreen(AppScreen::MainMenu);
    }
}

void GameApp::UpdatePaused() {
    constexpr int kNumOpts = 13;
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    auto triggerOpt = [&](int idx) {
        if (idx == 0) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            SetScreen(AppScreen::Playing);
        } else if (idx == 1) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            if (m_rushActive) {
                StartWorldRush();
            } else {
                m_world.RestartLevel();
                m_prevLevelDeaths = m_world.GetDeaths();
                SetScreen(AppScreen::Playing);
            }
        } else if (idx == 2) {
            // Exact NDK helpDialog (0x39fbe): Skip Level for 3 Mushrooms! (Disabled during World Rush)
            if (!m_rushActive && m_world.HasExitDoor() && !m_world.IsMiniGame() && m_save.totalMushrooms >= 3) {
                m_save.totalMushrooms -= 3;
                m_save.Save();
                m_world.GetAudio().PlaySoundEffect("buy");
                const auto& lvls = ActiveLevelList();
                if (m_selectedSlot + 1 < (int)lvls.size()) {
                    StartLevel(lvls[m_selectedSlot + 1]);
                } else {
                    SetScreen(AppScreen::LevelSelect);
                }
            } else {
                m_world.GetAudio().PlaySoundEffect("mouseover");
            }
        } else if (idx == 3) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            m_shopReturnScreen = AppScreen::Paused;
            SetScreen(AppScreen::CharacterShop);
        } else if (idx == 4) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            if (m_editorPlaytest) {
                SetScreen(AppScreen::LevelEditor);
            } else {
                AbortWorldRush();
                int prevSlot = m_selectedSlot;
                SelectWorld(m_selectedPack, m_hardcoreMode);
                m_selectedSlot = prevSlot;
                SetScreen(AppScreen::LevelSelect);
            }
        } else if (idx == 5) {
            m_save.sfxEnabled = !m_save.sfxEnabled;
            if (m_save.sfxEnabled && m_save.sfxVolume <= 0.01f) {
                m_save.sfxVolume = 0.50f;
                m_world.GetAudio().SetSfxVolume(m_save.sfxVolume);
            }
            m_world.GetAudio().SetSfxEnabled(m_audioPlaybackAllowed && m_save.sfxEnabled);
            m_world.GetAudio().PlaySoundEffect("mouseup");
            m_save.Save();
        } else if (idx == 6) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            m_save.musicEnabled = !m_save.musicEnabled;
            if (m_save.musicEnabled && m_save.musicVolume <= 0.01f) {
                m_save.musicVolume = 0.50f;
                m_world.GetAudio().SetMusicVolume(m_save.musicVolume);
            }
            m_world.GetAudio().SetMusicEnabled(m_audioPlaybackAllowed && m_save.musicEnabled);
            m_save.Save();
            if (m_save.musicEnabled) SyncMusicForCurrentState();
        } else if (idx == 7) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            m_save.ghostEnabled = !m_save.ghostEnabled;
            m_world.SetGhostEnabled(m_save.ghostEnabled);
            m_save.Save();
        } else if (idx == 8) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            m_save.fxJuiceEnabled = !m_save.fxJuiceEnabled;
            m_world.SetJuiceEnabled(m_save.fxJuiceEnabled);
            m_save.Save();
        } else if (idx == 9) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            WinPlatform::ToggleFullscreen();
            m_save.fullscreen = WinPlatform::IsFullscreen();
            m_save.Save();
        } else if (idx == 10) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            m_save.widescreen = !m_save.widescreen;
            WinPlatform::SetWidescreen(m_save.widescreen, !WinPlatform::IsFullscreen());
            m_save.Save();
        } else if (idx == 11) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            m_save.showFps = !m_save.showFps;
            m_save.Save();
        } else if (idx == 12) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            AbortWorldRush();
            SetScreen(AppScreen::MainMenu);
        }
    };

    float panelX = 122.0f, panelY = 6.0f, btnW = 236.0f, btnH = 19.0f;
    for (int i = 0; i < kNumOpts; ++i) {
        float by = panelY + 26.0f + i * 21.2f;
        if (PointInRect(mx, my, panelX + 10.0f, by, btnW - 20.0f, btnH)) {
            if (allowHover) m_pauseCursor = i;
            if (clicked) {
                triggerOpt(i);
                return;
            }
        }
    }

    // Left/Right volume sliders for SFX (5) & BGM (6)
    bool decVol = WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed;
    bool incVol = WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed;
    if ((decVol || incVol) && (m_pauseCursor == 5 || m_pauseCursor == 6)) {
        float delta = incVol ? 0.10f : -0.10f;
        if (m_pauseCursor == 5) {
            m_save.sfxVolume = std::max(0.0f, std::min(1.0f, m_save.sfxVolume + delta));
            m_save.sfxEnabled = (m_save.sfxVolume > 0.01f);
            m_world.GetAudio().SetSfxVolume(m_save.sfxVolume);
            m_world.GetAudio().SetSfxEnabled(m_audioPlaybackAllowed && m_save.sfxEnabled);
            m_world.GetAudio().PlaySoundEffect("mouseover");
        } else {
            m_save.musicVolume = std::max(0.0f, std::min(1.0f, m_save.musicVolume + delta));
            m_save.musicEnabled = (m_save.musicVolume > 0.01f);
            m_world.GetAudio().SetMusicVolume(m_save.musicVolume);
            m_world.GetAudio().SetMusicEnabled(m_audioPlaybackAllowed && m_save.musicEnabled);
            if (m_save.musicEnabled) SyncMusicForCurrentState();
        }
        m_save.Save();
        return;
    }
    if ((decVol || incVol) && m_pauseCursor >= 7 && m_pauseCursor <= 11) {
        triggerOpt(m_pauseCursor);
        return;
    }

    if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed('P') || gp.pausePressed || gp.backPressed) {
        SetScreen(AppScreen::Playing);
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed || wheel < -0.1f) {
        m_pauseCursor = (m_pauseCursor + 1) % kNumOpts;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed || wheel > 0.1f) {
        m_pauseCursor = (m_pauseCursor + kNumOpts - 1) % kNumOpts;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        triggerOpt(m_pauseCursor);
    }
}

void GameApp::UpdateLevelComplete() {
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);

    auto triggerEnd = [&](int idx) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        if (m_rushFinished) {
            m_rushActive = false;
            m_rushFinished = false;
            m_world.ClearLevelComplete();
            if (idx == 0 || idx == 1) {
                StartWorldRush();
            } else {
                SelectWorld(m_selectedPack, m_hardcoreMode);
                SetScreen(AppScreen::LevelSelect);
            }
            return;
        }
        if (idx == 0) {
            if (m_editorPlaytest) {
                m_world.ClearLevelComplete();
                SetScreen(AppScreen::LevelEditor);
                return;
            }
            if (m_world.IsMiniGame()) {
                m_world.ClearLevelComplete();
                SetScreen(AppScreen::MainMenu);
                return;
            }
            const auto& lvls = ActiveLevelList();
            if (m_selectedSlot + 1 < (int)lvls.size()) {
                StartLevel(lvls[m_selectedSlot + 1]);
            } else {
                int prevSlot = m_selectedSlot;
                m_world.ClearLevelComplete();
                SelectWorld(m_selectedPack, m_hardcoreMode);
                m_selectedSlot = prevSlot;
                SetScreen(AppScreen::LevelSelect);
            }
        } else if (idx == 1) {
            m_world.RestartLevel();
            m_prevLevelDeaths = m_world.GetDeaths();
            SetScreen(AppScreen::Playing);
        } else if (idx == 2) {
            m_world.ClearLevelComplete();
            if (m_world.IsMiniGame()) {
                SetScreen(AppScreen::MainMenu);
            } else {
                int prevSlot = m_selectedSlot;
                SelectWorld(m_selectedPack, m_hardcoreMode);
                m_selectedSlot = prevSlot;
                SetScreen(AppScreen::LevelSelect);
            }
        }
    };

    float btnY = 210.0f, btnW = 92.0f, btnH = 26.0f;
    float xs[3] = { 92.0f, 194.0f, 296.0f };
    for (int i = 0; i < 3; ++i) {
        if (PointInRect(mx, my, xs[i], btnY, btnW, btnH)) {
            if (allowHover) m_endCursor = i;
            if (clicked) {
                triggerEnd(i);
                return;
            }
        }
    }

    if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed) {
        m_endCursor = (m_endCursor + 1) % 3;
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed) {
        m_endCursor = (m_endCursor + 2) % 3;
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        triggerEnd(m_endCursor);
    } else if (WinPlatform::WasKeyPressed('R') || gp.restartPressed) {
        triggerEnd(1);
    } else if (WinPlatform::WasKeyPressed('M') || WinPlatform::WasKeyPressed(VK_ESCAPE) || gp.backPressed) {
        triggerEnd(2);
    }
}

void GameApp::Update(float dt) {
    if (m_missionToastTimer > 0.0f) {
        m_missionToastTimer = std::max(0.0f, m_missionToastTimer - dt);
    }
    if (m_actionToastTimer > 0.0f) {
        m_actionToastTimer = std::max(0.0f, m_actionToastTimer - dt);
    }
    if (m_fadeAlpha > 0.0f) {
        m_fadeAlpha = std::max(0.0f, m_fadeAlpha - 4.5f * dt);
    }

    // Auto-pause cleanly when Alt-Tab / focus loss occurs during interactive gameplay
    if (WinPlatform::PopFocusLostFlag()) {
        m_lastHorizDir = 0;
        m_prevRawLeft = false;
        m_prevRawRight = false;
        if (m_screen == AppScreen::Playing && m_audioPlaybackAllowed) {
            SetScreen(AppScreen::Paused);
            return;
        }
    }

    if (WinPlatform::WasKeyPressed(VK_F1)) {
        m_debugOverlay = !m_debugOverlay;
    }
    // Global 16:9 Widescreen toggle: F10
    if (WinPlatform::WasKeyPressed(VK_F10)) {
        m_save.widescreen = !m_save.widescreen;
        WinPlatform::SetWidescreen(m_save.widescreen, !WinPlatform::IsFullscreen());
        m_save.Save();
        return;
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
        UpdateMainMenu();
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
    if (m_screen == AppScreen::CharacterShop) {
        UpdateCharacterShop();
        return;
    }
    if (m_screen == AppScreen::SecretsGallery) {
        UpdateSecretsGallery();
        return;
    }
    if (m_screen == AppScreen::MissionsList) {
        UpdateMissionsList();
        return;
    }
    if (m_screen == AppScreen::LevelEditor) {
        bool wantPlaytest = false, wantMenu = false;
        m_editor.Update(dt, m_world.GetAtlases(), wantPlaytest, wantMenu);
        if (wantMenu) {
            SetScreen(AppScreen::MainMenu);
        } else if (wantPlaytest) {
            m_editorPlaytest = true;
            m_rushActive = false;
            m_rushFinished = false;
            m_world.SetCharacter(m_save.selectedCharacter);
            m_world.SetMagnetEnabled(m_save.magnetUnlocked && m_save.magnetEnabled);
            m_world.SetGhostEnabled(false);
            m_world.SetJuiceEnabled(m_save.fxJuiceEnabled);
            m_world.SetHitstopEnabled(m_audioPlaybackAllowed);
            if (m_world.LoadLevelFromData(m_editor.GetLevelData(), m_editor.GetThemeWorldLevel(), true)) {
                m_prevLevelDeaths = 0;
                SetScreen(AppScreen::Playing);
                ShowActionToast("PLAYTEST MODE  -  PRESS [F5] TO EDIT", {0.42f, 1.0f, 0.56f, 1.0f});
            } else {
                m_editorPlaytest = false;
                ShowActionToast("LEVEL EMPTY - ADD BLOCKS FIRST", {1.0f, 0.45f, 0.35f, 1.0f});
            }
        }
        return;
    }
    if (m_screen == AppScreen::Paused) {
        UpdatePaused();
        return;
    }
    if (m_screen == AppScreen::LevelComplete) {
        m_endAnimTimer += dt;
        UpdateLevelComplete();
        return;
    }

    // Playing state
    const auto& gp = WinPlatform::GetGamepad();
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);

    // Auto-hide idle mouse cursor during active gameplay, restore immediately on movement or click
    if (m_audioPlaybackAllowed) {
        bool mouseMoved = (std::fabs(mx - m_lastMouseX) > 0.5f || std::fabs(my - m_lastMouseY) > 0.5f);
        if (mouseMoved || WinPlatform::IsMouseDown(0) || WinPlatform::IsMouseDown(1)) {
            m_lastMouseX = mx;
            m_lastMouseY = my;
            m_mouseIdleTimer = 0.0f;
            WinPlatform::SetCursorVisible(true);
        } else {
            m_mouseIdleTimer += dt;
            if (m_mouseIdleTimer >= 2.5f) {
                WinPlatform::SetCursorVisible(false);
            }
        }
    }

    const float pauseBtnX = baseW - 124.0f;
    const float mapBtnX   = baseW - 68.0f;
    if (WinPlatform::WasMousePressed(0)) {
        if (PointInRect(mx, my, mapBtnX, 4.0f, 62.0f, 20.0f)) {
            if (m_editorPlaytest) {
                SetScreen(AppScreen::LevelEditor);
            } else {
                int prevSlot = m_selectedSlot;
                SelectWorld(m_selectedPack, m_hardcoreMode);
                m_selectedSlot = prevSlot;
                SetScreen(AppScreen::LevelSelect);
            }
            return;
        }
        if (PointInRect(mx, my, pauseBtnX, 4.0f, 52.0f, 20.0f)) {
            SetScreen(AppScreen::Paused);
            return;
        }
    }

    if (m_editorPlaytest && WinPlatform::WasKeyPressed(VK_F5)) {
        SetScreen(AppScreen::LevelEditor);
        return;
    }

    if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed('P') || gp.pausePressed) {
        SetScreen(AppScreen::Paused);
        return;
    }
    if (WinPlatform::WasKeyPressed('M') || WinPlatform::WasKeyPressed(VK_TAB)) {
        int prevSlot = m_selectedSlot;
        SelectWorld(m_selectedPack, m_hardcoreMode);
        m_selectedSlot = prevSlot;
        SetScreen(AppScreen::LevelSelect);
        return;
    }
    if (WinPlatform::WasKeyPressed('R') || gp.restartPressed) {
        m_world.RestartLevel();
        m_prevLevelDeaths = m_world.GetDeaths();
    }
    // Definitive Edition: [Q] Quick-Switch Unlocked Hero, [K] Place Practice Checkpoint, [L] Clear Checkpoint
    if (WinPlatform::WasKeyPressed('Q')) {
        QuickSwitchHero();
    }
    if (WinPlatform::WasKeyPressed('K')) {
        if (m_rushActive) {
            ShowActionToast("CHECKPOINTS DISABLED IN WORLD RUSH", {1.0f, 0.55f, 0.35f, 1.0f});
        } else if (m_world.PlaceCheckpoint()) {
            ShowActionToast("PRACTICE CHECKPOINT SET  [L: CLEAR]", {0.35f, 0.96f, 1.0f, 1.0f});
        }
    }
    if (WinPlatform::WasKeyPressed('L') && m_world.HasCheckpoint()) {
        m_world.ClearCheckpoint();
        ShowActionToast("CHECKPOINT CLEARED  [R: RANKED RUN]", {0.88f, 0.94f, 1.0f, 1.0f});
    }
    // Powerups: [E] / Gamepad LB = Shield, [F] / Gamepad RB = Slow Motion
    if ((WinPlatform::WasKeyPressed('E') || gp.shieldPressed) && m_save.shieldCount > 0 && !m_world.HasActiveShield()) {
        if (m_world.ActivateShield()) {
            m_save.shieldCount--;
            m_save.Save();
        }
    }
    if ((WinPlatform::WasKeyPressed('F') || gp.slowMoPressed) && m_save.slowMoCount > 0 && !m_world.IsTimeSlowActive()) {
        if (m_rushActive) {
            ShowActionToast("SLOW-MO DISABLED IN WORLD RUSH", {1.0f, 0.58f, 0.34f, 1.0f});
        } else if (m_world.ActivateTimeSlow()) {
            m_save.slowMoCount--;
            m_save.Save();
        }
    }

    if (WinPlatform::WasKeyPressed(VK_OEM_6) || WinPlatform::WasKeyPressed(VK_NEXT)) {
        CycleCuratedLevel(1);
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_OEM_4) || WinPlatform::WasKeyPressed(VK_PRIOR)) {
        CycleCuratedLevel(-1);
        return;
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

    bool rawLeft = WinPlatform::IsKeyDown(VK_LEFT) || WinPlatform::IsKeyDown('A') || gp.left;
    bool rawRight = WinPlatform::IsKeyDown(VK_RIGHT) || WinPlatform::IsKeyDown('D') || gp.right;
    bool left = false, right = false;
    ResolveSocd(rawLeft, rawRight, m_prevRawLeft, m_prevRawRight, m_lastHorizDir, left, right);
    m_prevRawLeft = rawLeft;
    m_prevRawRight = rawRight;

    bool mouseInHudBtn = PointInRect(mx, my, pauseBtnX, 4.0f, 118.0f, 20.0f);
    bool miniClickPress = m_world.IsMiniGame() && WinPlatform::WasMousePressed(0) && !mouseInHudBtn;
    bool miniClickHold = m_world.IsMiniGame() && WinPlatform::IsMouseDown(0) && !mouseInHudBtn;
    bool jumpPressed = WinPlatform::WasKeyPressed(VK_SPACE) ||
                       WinPlatform::WasKeyPressed(VK_UP) ||
                       WinPlatform::WasKeyPressed('W') ||
                       WinPlatform::WasKeyPressed('Z') ||
                       gp.jumpPressed ||
                       miniClickPress;
    bool jumpHeld = WinPlatform::IsKeyDown(VK_SPACE) ||
                    WinPlatform::IsKeyDown(VK_UP) ||
                    WinPlatform::IsKeyDown('W') ||
                    WinPlatform::IsKeyDown('Z') ||
                    gp.jumpDown ||
                    miniClickHold;
    bool specialPressed = WinPlatform::WasKeyPressed('X') ||
                          WinPlatform::WasKeyPressed(VK_SHIFT) ||
                          WinPlatform::WasKeyPressed('C') ||
                          gp.specialPressed;

    m_world.Update(dt, left, right, jumpPressed, jumpHeld, specialPressed);
    if (m_rushActive && !m_rushFinished && !m_world.IsLevelComplete()) {
        m_rushTotalTime += dt;
    }

    // Track lifetime mission counters (deaths, jumps, balloons, portals, fire/electric, shield)
    bool statsChanged = false;
    int curDeaths = m_world.GetDeaths();
    if (curDeaths > m_prevLevelDeaths) {
        int deltaD = curDeaths - m_prevLevelDeaths;
        m_save.totalDeaths += deltaD;
        if (m_rushActive) m_rushTotalDeaths += deltaD;
        m_prevLevelDeaths = curDeaths;
        statsChanged = true;
    }
    int dJumps = m_world.PopJumpsDelta();
    int dBal   = m_world.PopBalloonsDelta();
    int dPort  = m_world.PopPortalsDelta();
    int dFire  = m_world.PopFireDeathsDelta();
    int dElec  = m_world.PopElectricDeathsDelta();
    if (dJumps > 0) { m_save.totalJumps += dJumps; statsChanged = true; }
    if (dBal   > 0) { m_save.totalBalloons += dBal; statsChanged = true; }
    if (dPort  > 0) { m_save.totalPortals += dPort; statsChanged = true; }
    if (dFire  > 0) { m_save.totalFireDeaths += dFire; statsChanged = true; }
    if (dElec  > 0) { m_save.totalElectricDeaths += dElec; statsChanged = true; }
    if (m_world.PopShieldConsumedFlag()) {
        m_save.totalShieldUses++;
        m_save.Save();
        statsChanged = true;
    }
    if (statsChanged) {
        EvaluateMissions();
    }

    int foundSecret = m_world.PopNewlyFoundSecret();
    if (foundSecret >= 0) {
        m_save.RecordSecret(foundSecret);
        EvaluateMissions();
    }

    const float completeDelay = m_rushActive ? 0.50f : 0.75f;
    if (m_world.IsLevelComplete() && m_world.GetCompleteTimer() >= completeDelay) {
        int curLvl = m_world.GetCurrentLevel();
        const LevelRecord* prevRec = m_save.GetRecord(curLvl);
        m_lastPrevBestTime = (prevRec && prevRec->completed && prevRec->bestTime > 0.01f) ? prevRec->bestTime : 0.0f;
        m_lastWasPracticeRun = m_world.UsedPracticeCheckpoint();
        m_lastEarnedStars = m_world.ComputeEarnedStars();
        m_lastClearTime = m_world.GetLevelTime();
        m_lastMushrooms = m_world.GetCollected();
        m_lastWasNewBest = !m_lastWasPracticeRun &&
                           (!prevRec || !prevRec->completed || prevRec->bestTime <= 0.01f || m_lastClearTime < prevRec->bestTime);

        if (!m_lastWasPracticeRun && !m_editorPlaytest) {
            bool wasWorldAlreadyComplete = !m_world.IsMiniGame();
            if (wasWorldAlreadyComplete) {
                for (int lv : ActiveLevelList()) {
                    const LevelRecord* r = m_save.GetRecord(lv);
                    if (!r || !r->completed) { wasWorldAlreadyComplete = false; break; }
                }
            }
            if (m_audioPlaybackAllowed && (m_lastWasNewBest || m_cachedGhostLevels.count(curLvl) == 0)) {
                if (m_world.SaveCurrentRunAsGhost(m_lastClearTime)) {
                    m_cachedGhostLevels.insert(curLvl);
                    m_world.LoadPbGhost(curLvl);
                }
            }
            m_save.RecordCompletion(curLvl, m_lastEarnedStars, m_lastClearTime, m_lastMushrooms);
            m_save.totalMushrooms += m_lastMushrooms;
            m_save.lifetimeMushrooms += m_lastMushrooms;
            if (!m_world.IsMiniGame() && m_world.HasExitDoor() && m_lastClearTime <= 5.0f) {
                m_save.fastClearCount++;
            }
            if (m_world.IsMiniGame()) {
                m_save.miniGameCleared = true;
                m_save.UnlockChar(7); // Exact NDK helpDialog (0x3a00e): beating The Possible Game unlocks Possible Guy!
            }
            m_save.Save();
            EvaluateMissions();

            bool isNowWorldComplete = !m_world.IsMiniGame();
            if (isNowWorldComplete) {
                for (int lv : ActiveLevelList()) {
                    const LevelRecord* r = m_save.GetRecord(lv);
                    if (!r || !r->completed) { isNowWorldComplete = false; break; }
                }
            }
            m_lastWasWorldComplete = (!wasWorldAlreadyComplete && isNowWorldComplete);
        } else {
            m_lastWasWorldComplete = false;
        }

        // World Rush continuous gauntlet: auto-advance seamlessly or show Rush Finish screen!
        if (m_rushActive) {
            const auto& lvls = ActiveLevelList();
            if (m_rushLevelIdx + 1 < (int)lvls.size()) {
                m_rushLevelIdx++;
                if (LoadLevel(lvls[(size_t)m_rushLevelIdx])) {
                    m_selectedSlot = m_rushLevelIdx;
                    SyncMusicForCurrentState();
                    char rbuf[64];
                    std::snprintf(rbuf, sizeof(rbuf), "RUSH %d/%d  -  %.2fs",
                                  m_rushLevelIdx + 1, (int)lvls.size(), m_rushTotalTime);
                    ShowActionToast(rbuf, {1.0f, 0.88f, 0.25f, 1.0f});
                    return;
                }
            }
            // Completed the final level of the World Rush!
            m_rushFinished = true;
            m_rushWasNewBest = m_save.RecordRushCompletion(ActiveRushKey(), m_rushTotalTime);
            m_world.GetAudio().PlaySoundEffect("world_complete_with_applause");
            SetScreen(AppScreen::LevelComplete);
            return;
        }

        if (m_lastWasWorldComplete) {
            m_world.GetAudio().PlaySoundEffect("world_complete_with_applause");
        }
        SetScreen(AppScreen::LevelComplete);
    }
}

void GameApp::DrawMainMenu() {
    m_world.Draw(false);
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    WinPlatform::SetOrthoProjection(baseW, baseH);
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.04f, 0.06f, 0.12f, 0.78f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();

    atl.DrawSpriteCentered("2x_logo_minidash", ox + 240.0f, 56.0f, 0.44f, 0.44f);

    // Top-right progress summary badge
    char stats[96];
    std::snprintf(stats, sizeof(stats), "STARS %d  MUSH %d  SEC %d/32",
                  m_save.GetTotalStars(), m_save.totalMushrooms, m_save.GetSecretsCount());
    WinPlatform::DrawQuad(baseW - 238.0f, 6.0f, 232.0f, 17.0f, {0.0f, 0.0f, 0.0f, 0.58f});
    font.Render(baseW - 232.0f, 8.0f, stats, 0.24f, {1.0f, 0.90f, 0.35f, 1.0f});

    // Active hero badge top-left
    WinPlatform::DrawQuad(6.0f, 6.0f, 134.0f, 17.0f, {0.0f, 0.0f, 0.0f, 0.58f});
    char heroTag[64];
    std::snprintf(heroTag, sizeof(heroTag), "HERO: %s", World::GetCharacterName(m_save.selectedCharacter));
    font.Render(11.0f, 8.0f, heroTag, 0.24f, {0.65f, 0.96f, 1.0f, 1.0f});

    char secLbl[48], misLbl[48];
    std::snprintf(secLbl, sizeof(secLbl), "SECRETS GALLERY  (%d/32)", m_save.GetSecretsCount());
    std::snprintf(misLbl, sizeof(misLbl), "MISSIONS  (%d/18)", m_save.GetCompletedMissionsCount());

    std::string items[7] = {
        "PLAY WORLDS  (180 LEVELS)",
        "CHARACTERS & SHOP",
        secLbl,
        misLbl,
        "LEVEL EDITOR  [E]",
        "THE POSSIBLE GAME  [H]",
        "QUIT GAME"
    };

    for (int i = 0; i < 7; ++i) {
        float bx = ox + 135.0f;
        float by = 104.0f + i * 26.0f;
        bool sel = (i == m_menuCursor);
        Color4 border = sel ? Color4{1.0f, 0.88f, 0.22f, 1.0f} : Color4{0.30f, 0.40f, 0.56f, 0.80f};
        Color4 bg = sel
            ? (i == 0 ? Color4{0.18f, 0.52f, 0.26f, 0.96f}
                      : (i == 4 ? Color4{0.52f, 0.34f, 0.12f, 0.96f} : Color4{0.20f, 0.36f, 0.58f, 0.96f}))
            : Color4{0.10f, 0.14f, 0.22f, 0.88f};
        WinPlatform::DrawQuad(bx - 1.5f, by - 1.5f, 213.0f, 25.0f, border);
        WinPlatform::DrawQuad(bx, by, 210.0f, 22.0f, bg);
        font.Render(bx + 14.0f, by + 4.0f, items[i].c_str(), 0.27f,
                    sel ? Color4{1.0f, 0.96f, 0.42f, 1.0f} : Color4{0.92f, 0.95f, 1.0f, 1.0f});
    }

    WinPlatform::DrawQuad(0.0f, 294.0f, baseW, 26.0f, {0.0f, 0.0f, 0.0f, 0.72f});
    font.Render(ox + 12.0f, 300.0f, "WASD/ARROWS/PAD: MOVE  -  SPACE/Z: JUMP  -  X: SPECIAL  -  F10: 16:9  -  F11: FULL",
                0.215f, {0.82f, 0.90f, 1.0f, 1.0f});
}

void GameApp::DrawWorldSelect() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    WinPlatform::SetOrthoProjection(baseW, baseH);
    if (m_mapBgTex.id) {
        WinPlatform::DrawTexturedQuad(m_mapBgTex.id, 0.0f, 0.0f, baseW, baseH,
                                      0.0f, 0.0f, 1.0f, 1.0f, {0.85f, 0.88f, 0.92f, 1.0f});
    }
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.04f, 0.06f, 0.12f, 0.55f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();

    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, 30.0f, {0.0f, 0.0f, 0.0f, 0.68f});
    WinPlatform::DrawQuad(ox + 8.0f, 5.0f, 56.0f, 20.0f, {0.22f, 0.30f, 0.45f, 0.95f});
    font.Render(ox + 14.0f, 8.0f, "< MENU", 0.25f, {1, 1, 1, 1});
    font.Render(ox + 72.0f, 7.0f, "SELECT WORLD", 0.30f, {1.0f, 0.92f, 0.35f, 1.0f});

    WinPlatform::DrawQuad(ox + 206.0f, 5.0f, 70.0f, 20.0f, {0.20f, 0.42f, 0.28f, 0.95f});
    font.Render(ox + 212.0f, 8.0f, "SHOP [C]", 0.25f, {1.0f, 0.96f, 0.45f, 1.0f});

    char starHud[64];
    std::snprintf(starHud, sizeof(starHud), "STARS %d/%d  SEC %d/32", m_save.GetTotalStars(), m_maxEarnableStars, m_save.GetSecretsCount());
    font.Render(ox + 284.0f, 7.0f, starHud, 0.26f, {1.0f, 0.88f, 0.25f, 1.0f});

    font.Render(ox + 14.0f, 36.0f, "MAIN WORLDS & EXTRA", 0.28f, {0.82f, 0.92f, 1.0f, 1.0f});
    font.Render(ox + 14.0f, 158.0f, "BONUS WORLDS 1 - 6  (54 LEVELS: 151 - 209)", 0.28f, {1.0f, 0.85f, 0.40f, 1.0f});

    for (int i = 0; i < (int)m_packs.size(); ++i) {
        const WorldPack& p = m_packs[i];
        float x, y, w, h;
        if (i < 5) {
            w = 82.0f; h = 92.0f;
            float gap = 10.0f;
            float totalW = 5 * w + 4 * gap;
            x = ox + (480.0f - totalW) * 0.5f + i * (w + gap);
            y = 54.0f;
        } else {
            int b = i - 5;
            w = 72.0f; h = 96.0f;
            float gap = 6.0f;
            float totalW = 6 * w + 5 * gap;
            x = ox + (480.0f - totalW) * 0.5f + b * (w + gap);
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

    WinPlatform::DrawQuad(0.0f, 288.0f, baseW, 32.0f, {0.0f, 0.0f, 0.0f, 0.74f});
    const WorldPack& sp = m_packs[m_selectedPack];
    int pStars = m_save.GetStarsForLevels(sp.casualLevels) + m_save.GetStarsForLevels(sp.hardcoreLevels);
    int pGold  = m_save.GetGoldForLevels(sp.casualLevels) + m_save.GetGoldForLevels(sp.hardcoreLevels);
    int pMax = 0;
    for (int lv : sp.casualLevels) {
        auto it = m_levelMetaCache.find(lv);
        if (it != m_levelMetaCache.end() && it->second.hasExitDoor) pMax += 3;
    }
    for (int lv : sp.hardcoreLevels) {
        auto it = m_levelMetaCache.find(lv);
        if (it != m_levelMetaCache.end() && it->second.hasExitDoor) pMax += 3;
    }
    char selBuf[160];
    if (pGold > 0) {
        std::snprintf(selBuf, sizeof(selBuf), "%s - %s  (%d/%d*  %d GOLD)  -  HERO: %s",
                      sp.title.c_str(), sp.subtitle.c_str(), pStars, pMax, pGold, World::GetCharacterName(m_save.selectedCharacter));
    } else {
        std::snprintf(selBuf, sizeof(selBuf), "%s - %s  (%d/%d STARS)  -  HERO: %s",
                      sp.title.c_str(), sp.subtitle.c_str(), pStars, pMax, World::GetCharacterName(m_save.selectedCharacter));
    }
    font.Render(ox + 12.0f, 296.0f, selBuf, 0.25f, {1.0f, 0.95f, 0.45f, 1.0f});
}

void GameApp::DrawLevelSelect() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    WinPlatform::SetOrthoProjection(baseW, baseH);
    if (m_levelBgTex.id) {
        WinPlatform::DrawTexturedQuad(m_levelBgTex.id, 0.0f, 0.0f, baseW, baseH,
                                      0.0f, 0.0f, 1.0f, 1.0f, {0.82f, 0.85f, 0.90f, 1.0f});
    }
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.04f, 0.06f, 0.12f, 0.48f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();
    const WorldPack& pack = m_packs[m_selectedPack];
    const auto& lvls = ActiveLevelList();
    int count = (int)lvls.size();
    int cols = (count <= 9) ? 3 : 6;
    int rows = (count + cols - 1) / cols;

    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, 38.0f, {0.0f, 0.0f, 0.0f, 0.68f});
    WinPlatform::DrawQuad(ox + 10.0f, 8.0f, 60.0f, 22.0f, {0.22f, 0.30f, 0.45f, 0.95f});
    font.Render(ox + 16.0f, 12.0f, "< BACK", 0.25f, {1.0f, 1.0f, 1.0f, 1.0f});

    std::string hdr = pack.hasHardcore ? (pack.title + (m_hardcoreMode ? " [H]" : " [C]"))
                                       : (pack.title + " - " + pack.subtitle);
    font.Render(ox + 78.0f, 12.0f, hdr.c_str(), 0.25f, {1.0f, 0.92f, 0.35f, 1.0f});

    // Definitive Edition: WORLD RUSH continuous speedrun gauntlet button (all 10 exit-door campaign/bonus worlds)
    const bool allowRush = (pack.id != "extra");
    if (allowRush) {
        const float rushBtnX = ox + (pack.hasHardcore ? 214.0f : 386.0f);
        const float rushBtnW = pack.hasHardcore ? 80.0f : 86.0f;
        WinPlatform::DrawQuad(rushBtnX - 1.0f, 7.0f, rushBtnW + 2.0f, 24.0f, {1.0f, 0.80f, 0.22f, 0.92f});
        WinPlatform::DrawQuad(rushBtnX, 8.0f, rushBtnW, 22.0f, {0.68f, 0.32f, 0.08f, 0.96f});
        font.Render(rushBtnX + 8.0f, 12.0f, "RUSH [G]", 0.24f, {1.0f, 0.96f, 0.55f, 1.0f});
    }

    if (pack.hasHardcore) {
        Color4 cBg = !m_hardcoreMode ? Color4{0.18f, 0.62f, 0.28f, 0.95f} : Color4{0.15f, 0.18f, 0.24f, 0.9f};
        Color4 hBg = m_hardcoreMode ? Color4{0.78f, 0.20f, 0.20f, 0.95f} : Color4{0.15f, 0.18f, 0.24f, 0.9f};
        WinPlatform::DrawQuad(ox + 300.0f, 8.0f, 80.0f, 22.0f, cBg);
        font.Render(ox + 312.0f, 12.0f, "CASUAL", 0.24f, {1, 1, 1, 1});
        WinPlatform::DrawQuad(ox + 386.0f, 8.0f, 86.0f, 22.0f, hBg);
        font.Render(ox + 393.0f, 12.0f, "HARDCORE", 0.24f, {1, 1, 1, 1});
    }

    float btnW = (cols == 3) ? 74.0f : 62.0f;
    float btnH = 56.0f;
    float gapX = (cols == 3) ? 26.0f : 12.0f;
    float gapY = 16.0f;
    float totalW = cols * btnW + (cols - 1) * gapX;
    float totalH = rows * btnH + (rows - 1) * gapY;
    float startX = ox + (480.0f - totalW) * 0.5f;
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
        bool isGold = (stars >= 4);

        Color4 border = sel ? Color4{1.0f, 0.94f, 0.28f, 1.0f}
                            : (isGold ? Color4{1.0f, 0.78f, 0.14f, 0.98f}
                                      : (done ? Color4{0.35f, 0.92f, 0.45f, 0.9f} : Color4{0.40f, 0.48f, 0.62f, 0.85f}));
        Color4 bg = sel ? Color4{0.20f, 0.30f, 0.48f, 0.94f}
                        : (isGold ? Color4{0.26f, 0.20f, 0.06f, 0.92f} : Color4{0.10f, 0.14f, 0.22f, 0.86f});
        WinPlatform::DrawQuad(bx - 2.0f, by - 2.0f, btnW + 4.0f, btnH + 4.0f, border);
        WinPlatform::DrawQuad(bx, by, btnW, btnH, bg);

        // Exact NDK DrawLevelBox (0x0004b1fe..0x0004b522):
        // stars == 4 -> GOLD tile (2x_map_button_level_gold, Golden Gamepad with NO overlaid green stars!)
        // stars == 1..3 -> normal tile (2x_map_button_level_std) + 1..3 green D-pad stars
        // unbeaten -> open tile (2x_map_button_level_open) + 3 dim sockets
        const char* tileSpr = isGold ? "2x_map_button_level_gold"
                                     : (done ? "2x_map_button_level_std" : "2x_map_button_level_open");
        atl.DrawSpriteCentered(tileSpr, bx + btnW * 0.5f, by + btnH * 0.48f, 0.39f, 0.39f);

        char numBuf[16];
        std::snprintf(numBuf, sizeof(numBuf), "%d", i + 1);
        float numX = bx + btnW * 0.5f - (i + 1 >= 10 ? 10.0f : 5.0f);
        float numY = by + 7.0f;
        font.Render(numX + 1.0f, numY + 1.0f, numBuf, 0.38f, {0.10f, 0.06f, 0.02f, 0.85f});
        font.Render(numX, numY, numBuf, 0.38f,
                    isGold ? Color4{1.0f, 0.99f, 0.88f, 1.0f} : Color4{1.0f, 1.0f, 1.0f, 1.0f});

        if (!isGold) {
            for (int s = 0; s < 3; ++s) {
                float sx = bx + btnW * 0.5f + (s - 1) * 12.2f;
                float sy = by + btnH - 14.5f;
                if (s < stars) {
                    atl.DrawSpriteCentered("2x_fxend_star", sx, sy, 0.125f, 0.125f, 0.0f, {1.0f, 1.0f, 1.0f, 1.0f});
                } else if (!done) {
                    atl.DrawSpriteCentered("2x_fxend_star", sx, sy, 0.115f, 0.115f, 0.0f, {0.25f, 0.28f, 0.36f, 0.55f});
                }
            }
        }

        // Definitive Edition: Mushroom collected badge (top-left), PB Ghost badge (mid-left) & Secret Radar pip (top-right)
        auto metaIt = m_levelMetaCache.find(lvls[i]);
        if (metaIt != m_levelMetaCache.end() && metaIt->second.totalMushrooms > 0) {
            bool gotAllMush = (rec && rec->completed && rec->bestMushrooms >= metaIt->second.totalMushrooms);
            Color4 mTint = gotAllMush ? Color4{1.0f, 1.0f, 1.0f, 1.0f} : Color4{0.22f, 0.25f, 0.34f, 0.45f};
            atl.DrawSpriteCentered("2x_map_button_mushroom", bx + 9.0f, by + 10.0f, 0.24f, 0.24f, 0.0f, mTint);
        }
        int secIdx = GetSecretIndexForLevel(lvls[i]);
        if (secIdx >= 0) {
            bool found = m_save.HasSecret(secIdx);
            Color4 secBg = found ? Color4{0.96f, 0.78f, 0.16f, 0.96f} : Color4{0.16f, 0.56f, 0.72f, 0.92f};
            WinPlatform::DrawRotatedQuad(bx + btnW - 8.0f, by + 8.0f, 9.0f, 9.0f, 45.0f, secBg);
            font.Render(bx + btnW - 10.5f, by + 3.0f, found ? "S" : "?", 0.18f,
                        found ? Color4{0.12f, 0.08f, 0.02f, 1.0f} : Color4{1.0f, 0.98f, 0.65f, 1.0f});
        }
        if (m_cachedGhostLevels.count(lvls[i]) > 0) {
            WinPlatform::DrawQuad(bx + 3.0f, by + 19.0f, 9.0f, 9.0f, {0.10f, 0.42f, 0.56f, 0.90f});
            font.Render(bx + 4.5f, by + 19.2f, "G", 0.16f, {0.48f, 0.98f, 1.0f, 1.0f});
        }
    }

    WinPlatform::DrawQuad(0.0f, 294.0f, baseW, 26.0f, {0.0f, 0.0f, 0.0f, 0.72f});
    if (m_selectedSlot >= 0 && m_selectedSlot < count) {
        int lid = lvls[m_selectedSlot];
        const LevelRecord* rec = m_save.GetRecord(lid);
        int secIdx = GetSecretIndexForLevel(lid);
        const char* secTag = (secIdx < 0) ? "" : (m_save.HasSecret(secIdx) ? "  [SEC:OK]" : "  [SEC:?]");
        char mushTag[28]{};
        auto metaIt = m_levelMetaCache.find(lid);
        if (metaIt != m_levelMetaCache.end() && metaIt->second.totalMushrooms > 0) {
            int gotM = (rec && rec->completed) ? std::min(rec->bestMushrooms, metaIt->second.totalMushrooms) : 0;
            std::snprintf(mushTag, sizeof(mushTag), "  [MUSH:%d/%d]", gotM, metaIt->second.totalMushrooms);
        }
        float rushPb = allowRush ? m_save.GetRushBestTime(ActiveRushKey()) : 0.0f;
        char rushTag[32]{};
        if (rushPb > 0.01f) std::snprintf(rushTag, sizeof(rushTag), "  RUSH PB:%.1fs", rushPb);
        const char* rushHint = allowRush ? "  -  [G] RUSH" : "  -  ENTER:PLAY";
        char bar[180];
        Color4 barCol{ 0.92f, 0.95f, 1.0f, 1.0f };
        if (rec && rec->completed) {
            if (rec->stars >= 4) {
                std::snprintf(bar, sizeof(bar), "LVL %d  BEST:%.2fs  [GOLD]%s%s%s%s",
                              lid, rec->bestTime, mushTag, secTag, rushTag, rushHint);
                barCol = { 1.0f, 0.92f, 0.42f, 1.0f };
            } else {
                std::snprintf(bar, sizeof(bar), "LVL %d  BEST:%.2fs  %d/3*%s%s%s%s",
                              lid, rec->bestTime, rec->stars, mushTag, secTag, rushTag, rushHint);
            }
        } else {
            std::snprintf(bar, sizeof(bar), "LVL %d  UNBEATEN%s%s%s%s",
                          lid, mushTag, secTag, rushTag, allowRush ? "  -  ENTER:PLAY  [G] RUSH" : "  -  ENTER:PLAY");
        }
        font.Render(ox + 12.0f, 300.0f, bar, 0.215f, barCol);
    }
}

void GameApp::DrawCharacterShop() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    WinPlatform::SetOrthoProjection(baseW, baseH);
    const Texture& bgTex = m_shopBgTex.id ? m_shopBgTex : m_mapBgTex;
    if (bgTex.id) {
        WinPlatform::DrawTexturedQuad(bgTex.id, 0.0f, 0.0f, baseW, baseH,
                                      0.0f, 0.0f, 1.0f, 1.0f, {0.82f, 0.85f, 0.90f, 1.0f});
    }
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.04f, 0.06f, 0.12f, 0.62f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();

    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, 32.0f, {0.0f, 0.0f, 0.0f, 0.72f});
    WinPlatform::DrawQuad(ox + 10.0f, 6.0f, 66.0f, 20.0f, {0.22f, 0.30f, 0.45f, 0.95f});
    font.Render(ox + 17.0f, 9.0f, "< BACK", 0.26f, {1, 1, 1, 1});
    font.Render(ox + 88.0f, 8.0f, "CHARACTERS & POWER-UP SHOP", 0.30f, {1.0f, 0.92f, 0.35f, 1.0f});

    atl.DrawSpriteCentered("2x_gui_mushroom", ox + 392.0f, 16.0f, 0.40f, 0.40f);
    char mushBuf[32];
    std::snprintf(mushBuf, sizeof(mushBuf), "%d", m_save.totalMushrooms);
    font.Render(ox + 406.0f, 8.0f, mushBuf, 0.32f, {1.0f, 0.94f, 0.40f, 1.0f});

    font.Render(ox + 12.0f, 35.0f, "HEROES (8 PLAYABLE CHARACTERS)", 0.25f, {0.75f, 0.92f, 1.0f, 1.0f});

    for (int i = 0; i < 8; ++i) {
        float x = ox + 10.0f + i * 58.0f;
        float y = 50.0f;
        bool sel = (m_shopCursor == i);
        bool owned = m_save.IsCharUnlocked(i);
        bool equipped = (m_save.selectedCharacter == i);
        Color4 border = sel ? Color4{1.0f, 0.88f, 0.20f, 1.0f}
                            : (equipped ? Color4{0.30f, 0.96f, 0.48f, 0.95f} : Color4{0.35f, 0.42f, 0.56f, 0.85f});
        Color4 bg = sel ? Color4{0.20f, 0.32f, 0.50f, 0.95f} : Color4{0.09f, 0.12f, 0.20f, 0.88f};
        WinPlatform::DrawQuad(x - 1.5f, y - 1.5f, 57.0f, 97.0f, border);
        WinPlatform::DrawQuad(x, y, 54.0f, 94.0f, bg);

        const char* spr = owned ? kShopChars[i].openSprite : kShopChars[i].closeSprite;
        atl.DrawSprite(spr, x + 5.0f, y + 4.0f, 44.0f, 48.0f);

        font.Render(x + 3.0f, y + 60.0f, kShopShortNames[i], 0.175f, {1.0f, 1.0f, 1.0f, 1.0f});
        if (equipped) {
            font.Render(x + 5.0f, y + 76.0f, "ACTIVE", 0.195f, {0.35f, 1.0f, 0.45f, 1.0f});
        } else if (owned) {
            font.Render(x + 8.0f, y + 76.0f, "EQUIP", 0.195f, {0.72f, 0.92f, 1.0f, 1.0f});
        } else {
            char costBuf[24];
            std::snprintf(costBuf, sizeof(costBuf), "%d MUSH", kShopChars[i].cost);
            font.Render(x + 4.0f, y + 76.0f, costBuf, 0.19f, {1.0f, 0.82f, 0.32f, 1.0f});
        }
    }

    font.Render(ox + 12.0f, 156.0f, "POWER-UPS  (USE IN-GAME: [E] SHIELD  [F] SLOW-MO)", 0.25f, {1.0f, 0.86f, 0.42f, 1.0f});

    struct PowerCard { const char* title; const char* icon; std::string sub; std::string price; };
    char shSub[32], slSub[32];
    std::snprintf(shSub, sizeof(shSub), "OWNED: %d  ([E])", m_save.shieldCount);
    std::snprintf(slSub, sizeof(slSub), "OWNED: %d  ([F])", m_save.slowMoCount);
    PowerCard cards[3] = {
        { "SHIELD",        "2x_shop_ico_shield", shSub, "BUY +1 : 5 MUSH" },
        { "SLOW MOTION",   "2x_shop_ico_time",   slSub, "BUY +1 : 5 MUSH" },
        { "SHROOM MAGNET", "2x_shop_ico_magnet",
          m_save.magnetUnlocked ? (m_save.magnetEnabled ? "STATUS: ON" : "STATUS: OFF") : "PULLS MUSHROOMS",
          m_save.magnetUnlocked ? "CLICK TO TOGGLE" : "UNLOCK : 15 MUSH" }
    };

    for (int p = 0; p < 3; ++p) {
        float x = ox + 14.0f + p * 154.0f;
        float y = 174.0f;
        bool sel = (m_shopCursor == 8 + p);
        Color4 border = sel ? Color4{1.0f, 0.88f, 0.20f, 1.0f} : Color4{0.35f, 0.45f, 0.60f, 0.85f};
        Color4 bg = sel ? Color4{0.18f, 0.30f, 0.46f, 0.96f} : Color4{0.09f, 0.13f, 0.22f, 0.88f};
        WinPlatform::DrawQuad(x - 1.5f, y - 1.5f, 147.0f, 87.0f, border);
        WinPlatform::DrawQuad(x, y, 144.0f, 84.0f, bg);

        atl.DrawSprite(cards[p].icon, x + 6.0f, y + 20.0f, 44.0f, 41.0f);
        if (p == 0 || p == 1) {
            int cnt = (p == 0) ? m_save.shieldCount : m_save.slowMoCount;
            char badge[16];
            std::snprintf(badge, sizeof(badge), "%d", cnt);
            float bx = (cnt >= 10) ? (x + 34.0f) : (x + 37.5f);
            font.Render(bx, y + 21.5f, badge, 0.19f, {0.10f, 0.16f, 0.28f, 1.0f});
        }
        font.Render(x + 56.0f, y + 12.0f, cards[p].title, 0.23f, {1.0f, 0.95f, 0.45f, 1.0f});
        font.Render(x + 56.0f, y + 36.0f, cards[p].sub.c_str(), 0.21f, {0.82f, 0.94f, 1.0f, 1.0f});
        font.Render(x + 56.0f, y + 58.0f, cards[p].price.c_str(), 0.20f, {0.42f, 1.0f, 0.56f, 1.0f});
    }

    // Bottom detail & help bar
    WinPlatform::DrawQuad(0.0f, 272.0f, baseW, 48.0f, {0.0f, 0.0f, 0.0f, 0.78f});
    std::string detail;
    if (m_shopCursor < 8) {
        detail = std::string(World::GetCharacterName(m_shopCursor)) + " : " + World::GetCharacterAbilityDesc(m_shopCursor);
    } else if (m_shopCursor == 8) {
        detail = "SHIELD : SURVIVE 1 HAZARD HIT + 2.0S INVULNERABILITY  (PRESS [E] IN-GAME)";
    } else if (m_shopCursor == 9) {
        detail = "SLOW MOTION : 0.5X TIME SCALE FOR 8 SECONDS  (PRESS [F] IN-GAME)";
    } else {
        detail = "SHROOM MAGNET : AUTOMATICALLY PULLS NEARBY MUSHROOMS TOWARD HERO";
    }
    font.Render(ox + 12.0f, 278.0f, detail.c_str(), 0.24f, {1.0f, 0.96f, 0.45f, 1.0f});
    font.Render(ox + 12.0f, 298.0f, "ENTER/CLICK: EQUIP OR BUY  -  [U]: UNLOCK ALL HEROES & MAGNET  -  ESC: BACK",
                0.22f, {0.80f, 0.88f, 0.98f, 1.0f});
}

void GameApp::DrawSecretsGallery() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    WinPlatform::SetOrthoProjection(baseW, baseH);
    const Texture& bgTex = m_achBgTex.id ? m_achBgTex : m_mapBgTex;
    if (bgTex.id) {
        WinPlatform::DrawTexturedQuad(bgTex.id, 0.0f, 0.0f, baseW, baseH,
                                      0.0f, 0.0f, 1.0f, 1.0f, {0.82f, 0.86f, 0.92f, 1.0f});
    }
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.04f, 0.06f, 0.12f, 0.62f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();

    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, 32.0f, {0.0f, 0.0f, 0.0f, 0.72f});
    WinPlatform::DrawQuad(ox + 10.0f, 6.0f, 66.0f, 20.0f, {0.22f, 0.30f, 0.45f, 0.95f});
    font.Render(ox + 17.0f, 9.0f, "< BACK", 0.26f, {1, 1, 1, 1});

    char hdr[64];
    std::snprintf(hdr, sizeof(hdr), "SECRET ITEMS GALLERY  (%d / 32 FOUND)", m_save.GetSecretsCount());
    font.Render(ox + 90.0f, 8.0f, hdr, 0.30f, {1.0f, 0.90f, 0.30f, 1.0f});

    for (int i = 0; i < 32; ++i) {
        int r = i / 8;
        int c = i % 8;
        float x = ox + 16.0f + c * 57.0f;
        float y = 44.0f + r * 58.0f;
        bool sel = (i == m_secretCursor);
        bool found = m_save.HasSecret(i);

        Color4 border = sel ? Color4{1.0f, 0.88f, 0.20f, 1.0f}
                            : (found ? Color4{0.95f, 0.78f, 0.24f, 0.90f} : Color4{0.28f, 0.34f, 0.46f, 0.80f});
        Color4 bg = found ? Color4{0.18f, 0.16f, 0.08f, 0.92f} : Color4{0.08f, 0.10f, 0.16f, 0.86f};
        WinPlatform::DrawQuad(x - 1.5f, y - 1.5f, 53.0f, 53.0f, border);
        WinPlatform::DrawQuad(x, y, 50.0f, 50.0f, bg);

        if (found) {
            atl.DrawSpriteCentered(kSecretCatalog[i].sprite, x + 25.0f, y + 25.0f, 0.48f, 0.48f);
        } else {
            atl.DrawSpriteCentered(kSecretCatalog[i].sprite, x + 25.0f, y + 25.0f, 0.46f, 0.46f, 0.0f,
                                   {0.08f, 0.10f, 0.14f, 0.65f});
            font.Render(x + 20.0f, y + 16.0f, "?", 0.38f, {0.48f, 0.56f, 0.70f, 0.85f});
        }
    }

    WinPlatform::DrawQuad(0.0f, 282.0f, baseW, 38.0f, {0.0f, 0.0f, 0.0f, 0.78f});
    bool curFound = m_save.HasSecret(m_secretCursor);
    char foot[128];
    std::snprintf(foot, sizeof(foot), "#%02d  %s  -  %s  -  ESC: BACK",
                  m_secretCursor + 1,
                  curFound ? kSecretCatalog[m_secretCursor].title : "LOCKED SECRET",
                  curFound ? "COLLECTED!" : "HIDDEN IN LEVELS ACROSS WORLDS 1-3");
    font.Render(ox + 14.0f, 294.0f, foot, 0.24f, curFound ? Color4{1.0f, 0.94f, 0.40f, 1.0f} : Color4{0.80f, 0.86f, 0.96f, 1.0f});
}

void GameApp::DrawMissionsList() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    WinPlatform::SetOrthoProjection(baseW, baseH);
    const Texture& bgTex = m_achBgTex.id ? m_achBgTex : m_mapBgTex;
    if (bgTex.id) {
        WinPlatform::DrawTexturedQuad(bgTex.id, 0.0f, 0.0f, baseW, baseH,
                                      0.0f, 0.0f, 1.0f, 1.0f, {0.82f, 0.86f, 0.92f, 1.0f});
    }
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.04f, 0.06f, 0.12f, 0.62f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();

    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, 32.0f, {0.0f, 0.0f, 0.0f, 0.72f});
    WinPlatform::DrawQuad(ox + 10.0f, 6.0f, 66.0f, 20.0f, {0.22f, 0.30f, 0.45f, 0.95f});
    font.Render(ox + 17.0f, 9.0f, "< BACK", 0.26f, {1, 1, 1, 1});

    char hdr[64];
    std::snprintf(hdr, sizeof(hdr), "MISSIONS (%d/18)  PG %d/2", m_save.GetCompletedMissionsCount(), m_missionPage + 1);
    font.Render(ox + 88.0f, 8.0f, hdr, 0.29f, {1.0f, 0.90f, 0.30f, 1.0f});

    Color4 p1Bg = (m_missionPage == 0) ? Color4{0.20f, 0.52f, 0.28f, 0.95f} : Color4{0.18f, 0.24f, 0.36f, 0.92f};
    Color4 p2Bg = (m_missionPage == 1) ? Color4{0.20f, 0.52f, 0.28f, 0.95f} : Color4{0.18f, 0.24f, 0.36f, 0.92f};
    WinPlatform::DrawQuad(ox + 354.0f, 6.0f, 54.0f, 20.0f, p1Bg);
    font.Render(ox + 362.0f, 9.0f, "PG 1", 0.25f, {1, 1, 1, 1});
    WinPlatform::DrawQuad(ox + 414.0f, 6.0f, 56.0f, 20.0f, p2Bg);
    font.Render(ox + 422.0f, 9.0f, "PG 2", 0.25f, {1, 1, 1, 1});

    int pageStart = (m_missionPage == 0) ? 0 : 10;
    int pageEnd   = (m_missionPage == 0) ? 10 : kMissionCount;
    for (int i = pageStart; i < pageEnd; ++i) {
        int local = i - pageStart;
        int c = local % 2;
        int r = local / 2;
        float x = ox + 12.0f + c * 230.0f;
        float y = 40.0f + r * 47.0f;
        bool sel = (i == m_missionCursor);
        bool done = m_save.HasMission(i);
        int prog = std::min(kMissions[i].target, GetMissionProgress(m_save, i));
        float pct = (kMissions[i].target > 0) ? ((float)prog / (float)kMissions[i].target) : 0.0f;

        Color4 border = sel ? Color4{1.0f, 0.88f, 0.22f, 1.0f}
                            : (done ? Color4{0.35f, 0.94f, 0.46f, 0.95f} : Color4{0.32f, 0.40f, 0.54f, 0.80f});
        Color4 bg = done ? Color4{0.10f, 0.22f, 0.14f, 0.92f} : Color4{0.09f, 0.12f, 0.20f, 0.88f};
        WinPlatform::DrawQuad(x - 1.0f, y - 1.0f, 226.0f, 43.0f, border);
        WinPlatform::DrawQuad(x, y, 224.0f, 41.0f, bg);

        Color4 icoCol = done ? Color4{1, 1, 1, 1} : Color4{0.48f, 0.52f, 0.58f, 0.78f};
        atl.DrawSpriteCentered(kMissions[i].icon, x + 21.0f, y + 20.0f, 0.40f, 0.40f, 0.0f, icoCol);

        font.Render(x + 42.0f, y + 4.0f, kMissions[i].title, 0.22f,
                    done ? Color4{0.42f, 1.0f, 0.52f, 1.0f} : Color4{1.0f, 0.96f, 0.65f, 1.0f});
        font.Render(x + 42.0f, y + 17.0f, kMissions[i].desc, 0.18f, {0.82f, 0.88f, 0.96f, 1.0f});

        // Progress bar
        WinPlatform::DrawQuad(x + 42.0f, y + 32.0f, 130.0f, 4.0f, {0.16f, 0.20f, 0.28f, 0.95f});
        WinPlatform::DrawQuad(x + 42.0f, y + 32.0f, 130.0f * pct, 4.0f,
                              done ? Color4{0.35f, 1.0f, 0.45f, 1.0f} : Color4{1.0f, 0.82f, 0.22f, 1.0f});

        char pbuf[24];
        if (done) std::snprintf(pbuf, sizeof(pbuf), "DONE!");
        else std::snprintf(pbuf, sizeof(pbuf), "%d/%d", prog, kMissions[i].target);
        font.Render(x + 176.0f, y + 25.0f, pbuf, 0.19f,
                    done ? Color4{0.42f, 1.0f, 0.52f, 1.0f} : Color4{0.92f, 0.95f, 1.0f, 1.0f});
    }

    WinPlatform::DrawQuad(0.0f, 294.0f, baseW, 26.0f, {0.0f, 0.0f, 0.0f, 0.72f});
    font.Render(ox + 12.0f, 300.0f, "TAB / WHEEL / PG 1-2: SWITCH PAGE  -  UNLOCK MILESTONE BADGES  -  ESC: BACK",
                0.215f, {0.84f, 0.92f, 1.0f, 1.0f});
}

void GameApp::DrawPausedOverlay() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    WinPlatform::SetOrthoProjection(baseW, baseH);
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.02f, 0.04f, 0.08f, 0.68f});

    float px = ox + 122.0f, py = 6.0f, pw = 236.0f, ph = 308.0f;
    WinPlatform::DrawQuad(px - 2.0f, py - 2.0f, pw + 4.0f, ph + 4.0f, {1.0f, 0.88f, 0.25f, 0.95f});
    WinPlatform::DrawQuad(px, py, pw, ph, {0.08f, 0.11f, 0.18f, 0.96f});

    const HgeFont& font = m_world.GetFont();
    font.Render(px + (m_rushActive ? 54.0f : 74.0f), py + 4.0f,
                m_rushActive ? "RUSH PAUSED" : "PAUSED", 0.32f, {1.0f, 0.92f, 0.35f, 1.0f});

    char skipLbl[48], sfxLbl[48], bgmLbl[48];
    if (m_rushActive || !m_world.HasExitDoor() || m_world.IsMiniGame()) {
        std::snprintf(skipLbl, sizeof(skipLbl), "SKIP LEVEL  (N/A)");
    } else {
        std::snprintf(skipLbl, sizeof(skipLbl), "SKIP LEVEL  (3 MUSH - %d)", m_save.totalMushrooms);
    }
    if (m_save.sfxEnabled) std::snprintf(sfxLbl, sizeof(sfxLbl), "SFX VOL: < %d%% >", (int)std::round(m_save.sfxVolume * 100.0f));
    else std::snprintf(sfxLbl, sizeof(sfxLbl), "SFX VOL: MUTED (< >)");
    if (m_save.musicEnabled) std::snprintf(bgmLbl, sizeof(bgmLbl), "BGM VOL: < %d%% >", (int)std::round(m_save.musicVolume * 100.0f));
    else std::snprintf(bgmLbl, sizeof(bgmLbl), "BGM VOL: MUTED (< >)");

    std::string labels[13] = {
        "RESUME  [ESC]",
        m_rushActive ? "RESTART FULL RUSH" : "RESTART LEVEL  [R]",
        skipLbl,
        "CHARACTERS & SHOP  [Q:SWAP]",
        m_rushActive ? "ABORT RUSH -> MAP  [M]" : (m_editorPlaytest ? "BACK TO EDITOR  [F5]" : "LEVEL / WORLD MAP  [M]"),
        sfxLbl,
        bgmLbl,
        std::string("PB GHOST REPLAY: ") + (m_save.ghostEnabled ? "ON" : "OFF"),
        std::string("VISUAL FX & JUICE: ") + (m_save.fxJuiceEnabled ? "HIGH" : "CLASSIC"),
        std::string("FULLSCREEN: ") + (WinPlatform::IsFullscreen() ? "ON" : "OFF") + "  [F11]",
        std::string("WIDESCREEN 16:9: ") + (WinPlatform::IsWidescreen() ? "ON" : "OFF") + " [F10]",
        std::string("SHOW FPS: ") + (m_save.showFps ? "ON" : "OFF"),
        "MAIN MENU"
    };

    for (int i = 0; i < 13; ++i) {
        float by = py + 26.0f + i * 21.2f;
        bool sel = (i == m_pauseCursor);
        Color4 bg = sel ? Color4{0.22f, 0.46f, 0.72f, 0.96f} : Color4{0.14f, 0.18f, 0.28f, 0.92f};
        WinPlatform::DrawQuad(px + 10.0f, by, pw - 20.0f, 19.0f, bg);
        font.Render(px + 15.0f, by + 3.0f, labels[i].c_str(), 0.21f,
                    sel ? Color4{1.0f, 0.95f, 0.40f, 1.0f} : Color4{0.92f, 0.95f, 1.0f, 1.0f});
    }
}

void GameApp::DrawLevelCompleteOverlay() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    WinPlatform::SetOrthoProjection(baseW, baseH);
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.02f, 0.04f, 0.08f, 0.72f});

    const bool isGoldClear = (!m_rushFinished && !m_lastWasPracticeRun && m_lastEarnedStars >= 4);
    const Color4 frameCol = (m_rushFinished || isGoldClear)
        ? Color4{1.0f, 0.84f, 0.16f, 0.98f}
        : (m_lastWasPracticeRun ? Color4{0.35f, 0.92f, 1.0f, 0.96f}
                                : (m_lastEarnedStars == 3 ? Color4{0.32f, 0.94f, 0.44f, 0.96f}
                                                          : Color4{0.42f, 0.74f, 0.96f, 0.94f}));

    float px = ox + 76.0f, py = 42.0f, pw = 328.0f, ph = 212.0f;
    WinPlatform::DrawQuad(px - 2.0f, py - 2.0f, pw + 4.0f, ph + 4.0f, frameCol);
    WinPlatform::DrawQuad(px, py, pw, ph, {0.08f, 0.12f, 0.20f, 0.96f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();

    // Rotating additive sunbeams behind award showcase: radiant gold for GOLD/Rush, subtle green/cool for 1..3 stars
    const Color4 beamCol1 = (m_rushFinished || isGoldClear) ? Color4{1.0f, 0.88f, 0.32f, 0.56f}
                          : (m_lastEarnedStars == 3 ? Color4{0.38f, 1.0f, 0.50f, 0.34f}
                                                    : Color4{0.45f, 0.80f, 1.0f, 0.24f});
    const Color4 beamCol2 = (m_rushFinished || isGoldClear) ? Color4{1.0f, 0.96f, 0.62f, 0.36f}
                          : Color4{0.62f, 0.92f, 1.0f, 0.18f};
    WinPlatform::SetAdditiveBlending(true);
    atl.DrawSpriteCentered("2x_fxend_beams", ox + 240.0f, py + 82.0f, 0.36f, 0.36f, m_endAnimTimer * 28.0f, beamCol1);
    atl.DrawSpriteCentered("2x_fxend_beams", ox + 240.0f, py + 82.0f, 0.30f, 0.30f, -m_endAnimTimer * 18.0f + 22.5f, beamCol2);
    WinPlatform::SetAdditiveBlending(false);

    // Top banner: authentic NDK 4-tier art text (PERFECT TIME!! / GREAT SCORE! / DECENT WIN! / BASIC VICTORY)
    if (m_rushFinished || m_lastWasPracticeRun || m_lastWasWorldComplete || m_editorPlaytest || m_world.IsMiniGame()) {
        const char* title = m_rushFinished ? "WORLD RUSH COMPLETE!"
                                           : (m_editorPlaytest ? "CUSTOM LEVEL CLEARED!"
                                           : (m_world.IsMiniGame() ? "MINI-GAME VICTORY!"
                                           : (m_lastWasPracticeRun ? "PRACTICE CLEAR!" : "WORLD COMPLETE!")));
        float titleX = (m_rushFinished || m_editorPlaytest) ? (px + 28.0f)
                     : (m_world.IsMiniGame() ? (px + 42.0f) : (px + 66.0f));
        Color4 titleCol = (m_rushFinished || m_lastWasWorldComplete || m_world.IsMiniGame()) ? Color4{1.0f, 0.92f, 0.28f, 1.0f}
                                                                                             : (m_editorPlaytest ? Color4{0.42f, 1.0f, 0.56f, 1.0f}
                                                                                                                 : Color4{0.42f, 0.96f, 1.0f, 1.0f});
        font.Render(titleX, py + 12.0f, title, (m_rushFinished || m_editorPlaytest) ? 0.41f : 0.46f, titleCol);
    } else {
        const char* rankBanner = (m_lastEarnedStars >= 4) ? "2x_fxend_text_star4"
                               : (m_lastEarnedStars == 3) ? "2x_fxend_text_star3"
                               : (m_lastEarnedStars == 2) ? "2x_fxend_text_star2"
                                                          : "2x_fxend_text_star1";
        atl.DrawSpriteCentered(rankBanner, ox + 240.0f, py + 24.0f, 0.56f, 0.56f);
    }

    if ((m_rushFinished && m_rushWasNewBest) || (!m_rushFinished && m_lastWasNewBest)) {
        atl.DrawSpriteCentered("2x_fxend_red_newrecord", px + pw - 34.0f, py + 44.0f, 0.42f, 0.42f, -10.0f);
    }

    // Centerpiece award: UNMISTAKABLY distinct Golden Gamepad for GOLD (4) vs 1/2/3 Green D-Pad Stars!
    if (m_rushFinished || isGoldClear || m_world.IsMiniGame()) {
        float pulse = 1.0f + 0.045f * std::sin(m_endAnimTimer * 5.0f);
        atl.DrawSpriteCentered("2x_cross_joystick_panel_gold", ox + 240.0f, py + 76.0f, 0.36f, 0.32f, 0.0f, {1.0f, 0.96f, 0.80f, 0.38f});
        atl.DrawSpriteCentered("2x_fxend_goldpad", ox + 240.0f, py + 74.0f, 0.74f * pulse, 0.74f * pulse, -4.0f);
        WinPlatform::SetAdditiveBlending(true);
        atl.DrawSpriteCentered("2x_fxend_fxstar", ox + 178.0f, py + 62.0f, 0.30f, 0.30f, m_endAnimTimer * 45.0f, {1.0f, 0.94f, 0.42f, 0.85f});
        atl.DrawSpriteCentered("2x_fxend_fxstar", ox + 302.0f, py + 84.0f, 0.26f, 0.26f, -m_endAnimTimer * 55.0f, {1.0f, 0.94f, 0.42f, 0.85f});
        WinPlatform::SetAdditiveBlending(false);
        const char* subTag = m_rushFinished ? "GOLDEN RUSH TROPHY!"
                           : (m_world.IsMiniGame() ? "POSSIBLE GAME TROPHY!" : "GOLD GAMEPAD MEDAL!");
        font.Render(ox + 172.0f, py + 104.0f, subTag, 0.23f, {1.0f, 0.92f, 0.30f, 1.0f});
    } else {
        int showStars = std::max(1, std::min(3, m_lastEarnedStars));
        for (int s = 0; s < 3; ++s) {
            float sx = ox + 240.0f + (s - 1) * 58.0f;
            float sy = py + 76.0f;
            Color4 stCol = (s < showStars) ? Color4{1.0f, 1.0f, 1.0f, 1.0f} : Color4{0.20f, 0.24f, 0.32f, 0.55f};
            atl.DrawSpriteCentered("2x_fxend_star", sx, sy, 0.38f, 0.38f, 0.0f, stCol);
        }
        char tierTag[48];
        if (m_editorPlaytest) {
            std::snprintf(tierTag, sizeof(tierTag), "CUSTOM LEVEL PLAYTEST");
        } else if (m_lastWasPracticeRun) {
            std::snprintf(tierTag, sizeof(tierTag), "PRACTICE RUN  (UNRANKED)");
        } else {
            std::snprintf(tierTag, sizeof(tierTag), "%d / 3 STARS  (BEAT %.1fs FOR GOLD!)",
                          showStars, m_world.GetStarTimeGold());
        }
        font.Render(px + 54.0f, py + 104.0f, tierTag, 0.205f,
                    (m_lastWasPracticeRun || m_editorPlaytest) ? Color4{0.42f, 0.96f, 1.0f, 1.0f}
                                                               : (showStars == 3 ? Color4{0.48f, 1.0f, 0.56f, 1.0f} : Color4{0.84f, 0.92f, 1.0f, 1.0f}));
    }

    if (m_rushFinished) {
        int mins = (int)(m_rushTotalTime / 60.0f);
        float secs = m_rushTotalTime - (float)mins * 60.0f;
        char r1[128], r2[128];
        std::snprintf(r1, sizeof(r1), "RUSH TIME: %02d:%05.2f   LEVELS: %d   DEATHS: %d",
                      mins, secs, (int)ActiveLevelList().size(), m_rushTotalDeaths);
        font.Render(px + 18.0f, py + 122.0f, r1, 0.23f, {1.0f, 0.95f, 0.85f, 1.0f});
        float bestR = m_save.GetRushBestTime(ActiveRushKey());
        std::snprintf(r2, sizeof(r2), "%s   BEST RUSH: %.2fs",
                      m_rushWasNewBest ? "NEW WORLD RUSH RECORD!" : "WORLD RUSH CLEARED!",
                      bestR > 0.01f ? bestR : m_rushTotalTime);
        font.Render(px + 18.0f, py + 139.0f, r2, 0.22f, {0.48f, 1.0f, 0.56f, 1.0f});
    } else if (m_editorPlaytest) {
        char e1[128];
        std::snprintf(e1, sizeof(e1), "CLEAR TIME: %.2fs   DEATHS: %d   MUSHROOMS: %d/%d",
                      m_lastClearTime, m_world.GetDeaths(), m_lastMushrooms, m_world.GetTotalCollectibles());
        font.Render(px + 14.0f, py + 122.0f, e1, 0.215f, {1.0f, 0.95f, 0.85f, 1.0f});
        font.Render(px + 14.0f, py + 139.0f, "PRESS [F5] OR [ENTER] TO RETURN TO LEVEL EDITOR",
                    0.21f, {0.48f, 1.0f, 0.56f, 1.0f});
    } else if (m_world.IsMiniGame()) {
        char mg1[128];
        std::snprintf(mg1, sizeof(mg1), "THE POSSIBLE GAME CLEARED!   TIME: %.2fs   DEATHS: %d",
                      m_lastClearTime, m_world.GetDeaths());
        font.Render(px + 14.0f, py + 122.0f, mg1, 0.205f, {1.0f, 0.95f, 0.85f, 1.0f});
        font.Render(px + 14.0f, py + 139.0f, "REWARD UNLOCKED: POSSIBLE GUY  (AVAILABLE IN SHOP [C])",
                    0.20f, {0.48f, 1.0f, 0.56f, 1.0f});
    } else {
        char stat1[128];
        std::snprintf(stat1, sizeof(stat1), "TIME: %.2fs  (GOLD<=%.1fs  3*<=%.1fs  2*<=%.1fs)",
                      m_lastClearTime, m_world.GetStarTimeGold(), m_world.GetStarTime3(), m_world.GetStarTime2());
        font.Render(px + 14.0f, py + 122.0f, stat1, 0.215f, {1.0f, 0.95f, 0.85f, 1.0f});

        if (m_lastWasPracticeRun) {
            font.Render(px + 14.0f, py + 139.0f, "PRACTICE CHECKPOINT USED - PB/STARS NOT SAVED",
                        0.215f, {0.42f, 0.96f, 1.0f, 1.0f});
        } else {
            const LevelRecord* rec = m_save.GetRecord(m_world.GetCurrentLevel());
            char splitTag[40]{};
            if (m_lastPrevBestTime > 0.01f) {
                float diff = m_lastClearTime - m_lastPrevBestTime;
                std::snprintf(splitTag, sizeof(splitTag), " (%+.2fs)", diff);
            }
            char stat2[128];
            std::snprintf(stat2, sizeof(stat2), "MUSHROOMS: %d/%d  -  BEST: %.2fs%s",
                          m_lastMushrooms, m_world.GetTotalCollectibles(),
                          (rec && rec->completed) ? rec->bestTime : m_lastClearTime, splitTag);
            font.Render(px + 14.0f, py + 139.0f, stat2, 0.22f, {0.75f, 0.92f, 1.0f, 1.0f});
        }
    }

    const char* btnLabels[3] = {
        m_rushFinished ? "RUSH AGAIN" : (m_editorPlaytest ? "EDITOR [F5]" : (m_world.IsMiniGame() ? "MENU [ENTER]" : "NEXT [ENTER]")),
        m_rushFinished ? "RETRY [R]" : "REPLAY [R]",
        m_world.IsMiniGame() ? "MAIN [M]" : "MAP [M]"
    };
    float xs[3] = { ox + 92.0f, ox + 194.0f, ox + 296.0f };
    for (int i = 0; i < 3; ++i) {
        bool sel = (i == m_endCursor);
        Color4 bg = sel ? Color4{0.20f, 0.56f, 0.30f, 0.96f} : Color4{0.16f, 0.22f, 0.34f, 0.92f};
        WinPlatform::DrawQuad(xs[i], 210.0f, 92.0f, 26.0f, bg);
        font.Render(xs[i] + 8.0f, 216.0f, btnLabels[i], 0.25f,
                    sel ? Color4{1.0f, 0.96f, 0.40f, 1.0f} : Color4{1.0f, 1.0f, 1.0f, 1.0f});
    }
}

void GameApp::DrawMissionToast() {
    if (m_missionToastTimer <= 0.0f) return;
    const float ox = (WinPlatform::GetBaseVirtualWidth() - 480.0f) * 0.5f;
    float alpha = std::min(1.0f, m_missionToastTimer * 1.5f);
    WinPlatform::DrawQuad(ox + 112.0f, 28.0f, 256.0f, 30.0f, {0.06f, 0.16f, 0.10f, 0.90f * alpha});
    WinPlatform::DrawQuad(ox + 112.0f, 28.0f, 256.0f, 2.0f, {0.35f, 1.0f, 0.48f, alpha});
    WinPlatform::DrawQuad(ox + 112.0f, 56.0f, 256.0f, 2.0f, {0.35f, 1.0f, 0.48f, alpha});
    if (!m_missionToastIcon.empty()) {
        m_world.GetAtlases().DrawSpriteCentered(m_missionToastIcon, ox + 130.0f, 43.0f, 0.32f, 0.32f, 0.0f, {1, 1, 1, alpha});
    }
    std::string msg = "MISSION UNLOCKED: " + m_missionToastTitle;
    m_world.GetFont().Render(ox + 148.0f, 36.0f, msg.c_str(), 0.24f, {0.48f, 1.0f, 0.56f, alpha});
}

void GameApp::DrawActionToast() {
    if (m_actionToastTimer <= 0.0f || m_actionToastText.empty()) return;
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    float alpha = std::min(1.0f, m_actionToastTimer * 2.2f);
    const HgeFont& font = m_world.GetFont();
    float textW = font.GetStringWidth(m_actionToastText.c_str(), 0.23f);
    float boxW = std::min(baseW - 24.0f, textW + 20.0f);
    float bx = (baseW - boxW) * 0.5f;
    float by = 268.0f;
    Color4 col = m_actionToastColor;
    col.a *= alpha;
    WinPlatform::DrawQuad(bx, by, boxW, 20.0f, {0.04f, 0.08f, 0.14f, 0.84f * alpha});
    WinPlatform::DrawQuad(bx, by, boxW, 1.5f, col);
    font.Render(bx + 10.0f, by + 4.5f, m_actionToastText.c_str(), 0.23f, col);
}

void GameApp::Draw() {
    auto drawFade = [&]() {
        if (m_fadeAlpha > 0.005f) {
            WinPlatform::SetOrthoProjection(WinPlatform::GetBaseVirtualWidth(), WinPlatform::GetBaseVirtualHeight());
            WinPlatform::DrawQuad(0.0f, 0.0f, WinPlatform::GetBaseVirtualWidth(), WinPlatform::GetBaseVirtualHeight(),
                                  {0.02f, 0.03f, 0.06f, m_fadeAlpha});
        }
    };

    if (m_screen == AppScreen::MainMenu) {
        DrawMainMenu();
        DrawMissionToast();
        drawFade();
        return;
    }
    if (m_screen == AppScreen::WorldSelect) {
        DrawWorldSelect();
        DrawMissionToast();
        drawFade();
        return;
    }
    if (m_screen == AppScreen::LevelSelect) {
        DrawLevelSelect();
        DrawMissionToast();
        drawFade();
        return;
    }
    if (m_screen == AppScreen::CharacterShop) {
        DrawCharacterShop();
        DrawMissionToast();
        drawFade();
        return;
    }
    if (m_screen == AppScreen::SecretsGallery) {
        DrawSecretsGallery();
        DrawMissionToast();
        drawFade();
        return;
    }
    if (m_screen == AppScreen::MissionsList) {
        DrawMissionsList();
        DrawMissionToast();
        drawFade();
        return;
    }
    if (m_screen == AppScreen::LevelEditor) {
        m_editor.Draw(m_world.GetAtlases(), m_world.GetFont());
        DrawActionToast();
        drawFade();
        return;
    }

    m_world.Draw(m_debugOverlay);

    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();
    if (!m_world.IsMiniGame()) {
        std::string lbl = FormatCurrentLevelLabel();
        WinPlatform::DrawQuad(6.0f, 5.0f, 344.0f, 19.0f, {0.0f, 0.0f, 0.0f, 0.54f});
        if (m_rushActive) {
            char rHdr[48];
            std::snprintf(rHdr, sizeof(rHdr), "RUSH %d/%d", m_rushLevelIdx + 1, (int)ActiveLevelList().size());
            font.Render(10.0f, 8.0f, rHdr, 0.28f, {1.0f, 0.84f, 0.24f, 1.0f});
            int mins = (int)(m_rushTotalTime / 60.0f);
            float secs = m_rushTotalTime - (float)mins * 60.0f;
            char rtBuf[32];
            std::snprintf(rtBuf, sizeof(rtBuf), "%02d:%05.2f", mins, secs);
            font.Render(122.0f, 8.0f, rtBuf, 0.28f, {0.42f, 1.0f, 0.58f, 1.0f});
            char rdBuf[24];
            std::snprintf(rdBuf, sizeof(rdBuf), "D %d", m_rushTotalDeaths);
            font.Render(220.0f, 8.0f, rdBuf, 0.28f, {1.0f, 0.82f, 0.82f, 1.0f});
            font.Render(272.0f, 8.0f, lbl.c_str(), 0.22f, {0.84f, 0.92f, 1.0f, 1.0f});
        } else {
            font.Render(10.0f, 8.0f, lbl.c_str(), 0.28f, {0.92f, 0.96f, 1.0f, 1.0f});

            // Live color-coded 4-tier par timer (GOLD -> 3-STAR -> 2-STAR -> 1-STAR)
            float t = m_world.GetLevelTime();
            char tBuf[32];
            Color4 tCol{ 1.0f, 0.72f, 0.65f, 1.0f };
            if (t <= m_world.GetStarTimeGold()) {
                tCol = { 1.0f, 0.88f, 0.20f, 1.0f };
                std::snprintf(tBuf, sizeof(tBuf), "T %.1f/%.1fG", t, m_world.GetStarTimeGold());
            } else if (t <= m_world.GetStarTime3()) {
                tCol = { 0.38f, 1.0f, 0.50f, 1.0f };
                std::snprintf(tBuf, sizeof(tBuf), "T %.1f/%.0f*", t, m_world.GetStarTime3());
            } else if (t <= m_world.GetStarTime2()) {
                tCol = { 1.0f, 0.84f, 0.32f, 1.0f };
                std::snprintf(tBuf, sizeof(tBuf), "T %.1f/%.0f*", t, m_world.GetStarTime2());
            } else {
                std::snprintf(tBuf, sizeof(tBuf), "T %.1fS", t);
            }
            font.Render(120.0f, 8.0f, tBuf, 0.265f, tCol);

            char dBuf[24];
            std::snprintf(dBuf, sizeof(dBuf), "D %d", m_world.GetDeaths());
            font.Render(220.0f, 8.0f, dBuf, 0.28f, {1.0f, 0.85f, 0.85f, 1.0f});

            if (m_world.HasExitDoor()) {
                atl.DrawSpriteCentered("2x_gui_mushroom", 282.0f, 14.0f, 0.32f, 0.32f);
                char mBuf[24];
                std::snprintf(mBuf, sizeof(mBuf), "%d/%d", m_world.GetCollected(), m_world.GetTotalCollectibles());
                font.Render(294.0f, 8.0f, mBuf, 0.28f, {1.0f, 0.94f, 0.42f, 1.0f});
            } else {
                font.Render(266.0f, 8.0f, "[SANDBOX]", 0.25f, {0.72f, 0.90f, 1.0f, 1.0f});
            }
        }

        // Bottom-left active hero ability & powerup HUD bar (compact spacing when no cooldown bar)
        const bool hasSpecialCd = (m_world.GetSpecialMaxCooldown() > 0.05f);
        const float hudBarW = hasSpecialCd ? (m_world.IsMagnetEnabled() ? 292.0f : 262.0f)
                                           : (m_world.IsMagnetEnabled() ? 242.0f : 210.0f);
        WinPlatform::DrawQuad(6.0f, 297.0f, hudBarW, 18.0f, {0.0f, 0.0f, 0.0f, 0.50f});
        font.Render(10.0f, 300.0f, World::GetCharacterName(m_world.GetCharacter()), 0.23f, {0.75f, 0.95f, 1.0f, 1.0f});

        float curX = 92.0f;
        if (hasSpecialCd) {
            float cd = m_world.GetSpecialCooldown();
            float pct = 1.0f - std::min(1.0f, cd / m_world.GetSpecialMaxCooldown());
            WinPlatform::DrawQuad(curX, 303.0f, 44.0f, 6.0f, {0.18f, 0.22f, 0.30f, 0.92f});
            WinPlatform::DrawQuad(curX, 303.0f, 44.0f * pct, 6.0f,
                                  (cd <= 0.01f) ? Color4{0.35f, 1.0f, 0.48f, 1.0f} : Color4{1.0f, 0.65f, 0.22f, 1.0f});
            curX += 52.0f;
        }

        char shHud[24];
        std::snprintf(shHud, sizeof(shHud), "[E]SH:%d", m_save.shieldCount);
        font.Render(curX, 300.0f, shHud, 0.22f,
                    m_world.HasActiveShield() ? Color4{0.35f, 1.0f, 1.0f, 1.0f} : Color4{0.84f, 0.88f, 0.94f, 1.0f});
        curX += 60.0f;

        char slHud[28];
        Color4 slCol = {0.84f, 0.88f, 0.94f, 1.0f};
        if (m_rushActive) {
            std::snprintf(slHud, sizeof(slHud), "[F]SL:LOCK");
            slCol = {0.48f, 0.52f, 0.58f, 0.78f};
        } else if (m_world.IsTimeSlowActive()) {
            std::snprintf(slHud, sizeof(slHud), "[F]SL:%.1f", m_world.GetTimeSlowRemaining());
            slCol = {0.40f, 0.85f, 1.0f, 1.0f};
        } else {
            std::snprintf(slHud, sizeof(slHud), "[F]SL:%d", m_save.slowMoCount);
        }
        font.Render(curX, 300.0f, slHud, 0.22f, slCol);
        curX += 58.0f;

        if (m_world.IsMagnetEnabled()) {
            font.Render(curX, 300.0f, "MAG", 0.21f, {1.0f, 0.86f, 0.28f, 1.0f});
        }

        // Bottom-right Definitive Edition status pill (Practice Checkpoint / Rush / Editor / PB Ghost pace)
        char rPill[48];
        Color4 rPillCol{ 0.78f, 0.86f, 0.96f, 1.0f };
        if (m_world.HasCheckpoint()) {
            std::snprintf(rPill, sizeof(rPill), "[PRACTICE - L:CLR]");
            rPillCol = { 0.35f, 0.96f, 1.0f, 1.0f };
        } else if (m_rushActive) {
            std::snprintf(rPill, sizeof(rPill), "[R]RETRY  PURE RUSH");
            rPillCol = { 1.0f, 0.88f, 0.35f, 1.0f };
        } else if (m_editorPlaytest) {
            std::snprintf(rPill, sizeof(rPill), "[F5]EDITOR  [K]CP");
            rPillCol = { 0.48f, 1.0f, 0.56f, 1.0f };
        } else if (m_world.IsGhostEnabled() && m_world.HasPbGhost()) {
            std::snprintf(rPill, sizeof(rPill), "PB %.2fs  [Q]HERO", m_world.GetPbGhostTime());
            rPillCol = { 0.48f, 0.96f, 1.0f, 1.0f };
        } else {
            std::snprintf(rPill, sizeof(rPill), "[Q]HERO  [K]CP");
        }
        float pillW = std::max(114.0f, font.GetStringWidth(rPill, 0.205f) + 12.0f);
        WinPlatform::DrawQuad(baseW - pillW - 6.0f, 297.0f, pillW, 18.0f, {0.0f, 0.0f, 0.0f, 0.50f});
        font.Render(baseW - pillW, 300.0f, rPill, 0.205f, rPillCol);
    }

    // Clickable PAUSE & MAP buttons anchored to HUD top-right (works cleanly in 3:2 and 16:9!)
    const float pauseBtnX = baseW - 124.0f;
    const float mapBtnX   = baseW - 68.0f;
    WinPlatform::DrawQuad(pauseBtnX, 5.0f, 52.0f, 19.0f, {0.14f, 0.20f, 0.32f, 0.78f});
    font.Render(pauseBtnX + 5.0f, 7.0f, "ESC", 0.28f, {0.90f, 0.95f, 1.0f, 1.0f});
    WinPlatform::DrawQuad(mapBtnX, 5.0f, 62.0f, 19.0f, {0.10f, 0.16f, 0.28f, 0.78f});
    font.Render(mapBtnX + 6.0f, 7.0f, m_editorPlaytest ? "EDIT F5" : "MAP [M]", 0.28f, {1.0f, 0.92f, 0.35f, 1.0f});

    // Optional real-time FPS / frame-time badge (SHOW FPS in pause menu or F1 debug mode)
    if (m_save.showFps || m_debugOverlay) {
        char fpsBuf[64];
        std::snprintf(fpsBuf, sizeof(fpsBuf), "%.0f FPS %.1fMS %dHZ",
                      WinPlatform::GetFps(), WinPlatform::GetFrameTimeMs(),
                      WinPlatform::GetDisplayRefreshRate());
        WinPlatform::DrawQuad(baseW - 164.0f, 27.0f, 158.0f, 16.0f, {0.0f, 0.0f, 0.0f, 0.58f});
        font.Render(baseW - 159.0f, 29.0f, fpsBuf, 0.24f, {0.40f, 1.0f, 0.55f, 1.0f});
    }

    if (m_screen == AppScreen::Paused) {
        DrawPausedOverlay();
    } else if (m_screen == AppScreen::LevelComplete) {
        DrawLevelCompleteOverlay();
    }

    DrawMissionToast();
    DrawActionToast();
    drawFade();
}

void GameApp::Shutdown() {
    if (m_audioPlaybackAllowed) {
        m_save.Save();
    }
    m_world.Shutdown();
}
