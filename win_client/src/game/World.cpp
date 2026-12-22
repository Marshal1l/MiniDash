#include "game/World.h"
#include "engine/Loc.h"
#include "engine/TypeMap.h"
#include "engine/ThemeCatalog.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
    constexpr float kFixedDt = 1.0f / 60.0f;
    constexpr float kMiniGameGravity = 3500.0f;    // SetupSprites tid=199 mini-game mode (0x50fd0..0x51006): g=3500 -> ~72.9px hop!
    constexpr float kWallSlideVy = 40.0f;          // gameRect::ProcessCharacter (0x0005bcdc)
    constexpr float kWaterGravityMul = 0.4f;       // gameRect::Process (0x0005c526): water timer [0x154] -> g * 0.4
    constexpr float kWaterMaxVy = 150.0f;          // gameRect::Process (0x0005c59e): water max fall = 150
    constexpr float kSandGravityMul = 2.0f;        // gameRect::Process (0x0005c53e): sand timer [0x164] -> g * 2.0
    constexpr float kSandSinkVy = 130.0f;          // gameRect::Process (0x0005c546): quicksand sink = +130 px/s
    constexpr float kMaxVy = 600.0f;               // gameRect::Process (0x0005c570)
    constexpr float kJumpVel = -300.0f;            // gameRect::Process (0x0005c7a2)
    constexpr float kJumpHoldDuration = 0.20f;     // gameRect::Jump (0x0005755e)
    constexpr float kMaxRunSpeed = 350.0f;         // ProcessKeyboardControls (0x00086a72)
    constexpr float kDpadAccelPerFrame = 90.0f;    // ProcessKeyboardControls (0x00086a78): g_dpad_acceleration=90/frame -> 350 in 4 frames
    constexpr float kWallJumpBase = 800.0f;        // gameRect::Jump (0x000575a6)
    constexpr float kJumpBufferTime = 0.10f;
    constexpr float kPi = 3.14159265f;
    constexpr float kRadToDeg = 57.2957795f;
    constexpr float kHeroMiniScaleMul = 0.70f;     // ProcessCustom (0x0005b18c): hero[0xb8] = 0.70f -> 0.336f
    constexpr float kHeroGiantScaleMul = 1.45f;    // Symmetric reciprocal of 0.70f for Giant (GrowPortal / Tuning)
    inline float GetHeroScaleMul(int sizeState) {
        return (sizeState < 0) ? kHeroMiniScaleMul : ((sizeState > 0) ? kHeroGiantScaleMul : 1.0f);
    }
    constexpr float kSaltoAngularVel = 23.0f;      // ProcessCharacter (0x0005bb08): 23.0 rad/s (~0.273s 360-deg flip)

    // Exact NDK LoadCharacter(0..7) & SetupSprites(199) specs verified from lib_mini_dash_ndk.so & binary .cfg atlases
    struct CharacterSpec {
        const char* name;
        const char* abilityDesc;
        float width, height;
        float miniWidth, miniHeight;
        float gravity;
        float baseScale;
        float speedMul;
        float jumpVel;
        float specialCooldown;
        const char* breathPrefix;      int breathFrames;
        const char* funPrefix;         int funFrames;
        const char* goPrefix;          int goFrames;
        const char* wallRestPrefix;    int wallRestFrames;
        const char* shlepokPrefix;     int shlepokFrames;
        const char* wallPrefix;        int wallFrames;
        const char* wallShlepokPrefix; int wallShlepokFrames;
        const char* goflyPrefix;       int goflyFrames;
        const char* flyPrefix;         int flyFrames;
        const char* bubblePrefix;      int bubbleFrames;
        const char* doorExitPrefix;    int doorExitFrames;
        const char* deathBoltPrefix;   int deathBoltFrames;
        const char* deathFirePrefix;   int deathFireFrames;
        const char* bloodPrefix;       int bloodFrames;
        const char* debrisPrefix;      int debrisFrames;
        const char* bloodDebrisPrefix; // 1-digit suffix (_1.._3)
        const char* mushGoPrefix;      int mushGoFrames;
        const char* mushFlyPrefix;     int mushFlyFrames;
        const char* mushWallPrefix;    int mushWallFrames;
    };

    constexpr CharacterSpec kCharSpecs[8] = {
        { "MINI DASH", "BALANCED ALL-ROUNDER", 13.0f, 23.0f, 8.0f, 15.0f, 1600.0f, 0.48f, 1.00f, -300.0f, 0.0f,
          "hero_breath_", 8, "hero_stay_std_", 14, "hero_go_normal_", 7, "hero_wall_rest_", 5,
          "hero_shlepok_", 10, "hero_wall_left_", 5, "hero_wall_left_shlepok_", 4, "hero_gofly_", 3,
          "hero_fly_", 4, "2x_bubble_fly_hero_", 11, "hero_door_exit_", 17, "hero_death_bolt_", 14,
          "hero_death_fire_", 14, "blood_", 12, "blood_hero_debris_", 3, "blood_debris_",
          "hero_mushroom_", 4, "hero_fly_mushroom_", 4, "hero_wall_mushroom_", 5 },
        { "DEMON", "FIRE DASH [X/SHIFT] + 1.1X RUN", 12.0f, 19.0f, 8.0f, 13.0f, 1600.0f, 0.46f, 1.10f, -300.0f, 2.5f,
          "b_demon_breath_", 6, "b_demon_breath_fun_", 15, "b_demon_go_", 8, "b_demon_wall_rest_", 5,
          "demon_shlepok_", 6, "demon_wall_", 4, "demon_wall_shlepok_", 4, "demon_gofly_", 2,
          "demon_fly_", 4, "b_demon_bubble_fly", 1, "b_demon_door_exit_", 16, "b_demon_death_bolt_", 14,
          "b_demon_death_fire_", 14, "b_demon_blood_", 12, "b_demon_blood_hero_debris_", 3, "b_demon_blood_debris_",
          "demon_go_mushroom_", 5, "demon_fly_mushroom_", 4, "b_demon_wall_mushroom_", 3 },
        { "MR. JARIO", "HOLD JUMP TO HOVER & HIGH JUMP", 12.0f, 18.0f, 8.0f, 12.0f, 2400.0f, 0.39f, 1.10f, -350.0f, 1.5f,
          "b_jario_breath_", 8, "b_jario_breath_fun_", 11, "b_jario_go_", 6, "b_jario_wall_rest_", 5,
          "b_jario_shlepok_", 7, "b_jario_wall_", 4, "b_jario_wall_shlepok_", 8, nullptr, 0,
          "b_jario_fly_", 4, "b_jario_bubble", 1, "b_jario_doorexit_", 16, "b_jario_death_bolt_", 14,
          "b_jario_death_fire_", 14, "b_jario_blood_", 12, "b_jario_blood_hero_debris_", 3, "b_jario_blood_debris_",
          "b_jario_mushroom_go_", 6, "b_jario_mushroom_fly_", 4, "b_jario_mushroom_wall_", 4 },
        { "SLICKER", "SKY ROCKET BURST [X/SHIFT]", 13.0f, 19.0f, 8.0f, 13.0f, 1400.0f, 0.42f, 0.90f, -300.0f, 2.0f,
          "b_slicker_breath_", 6, "b_slicker_breath_fun_", 13, "b_slicker_go_", 9, "b_slicker_wall_rest_", 5,
          "b_slicker_shlepok_", 8, "b_slicker_wall_", 4, "b_slicker_wall_shlepok_", 7, nullptr, 0,
          "b_slicker_fly_", 4, "b_slicker_bubble", 1, "b_slicker_door_exit_", 16, "b_slicker_death_bolt_", 14,
          "b_slicker_death_fire_", 14, "b_slicker_blood_", 12, "b_slicker_blood_hero_debris_", 3, "b_slicker_blood_debris_",
          "b_slicker_mushroom_go_", 8, "b_slicker_mushroom_fly_", 4, "b_slicker_mushroom_wall_", 4 },
        { "SUPERSTAR", "HALF GRAVITY + INSTANT DIVE [X]", 13.0f, 23.0f, 8.0f, 15.0f, 800.0f, 0.70f, 1.00f, -200.0f, 0.0f,
          "b_star_breath_", 6, "b_star_breath_fun_", 14, "b_star_go_", 6, "b_star_wall_rest_", 7,
          "b_star_shlepok_", 7, "b_star_wall_", 5, "b_star_wall_shlepok_", 4, nullptr, 0,
          "b_star_fly", 1, "b_star_bubble_fly_", 10, "b_star_door_exit_", 9, "b_star_death_bolt_", 15,
          "b_star_death_fire_", 14, "b_star_blood_", 12, "b_star_blood_hero_debris_", 3, "b_star_blood_debris_",
          "b_star_mushroom_", 6, "b_star_fly_mushroom", 1, "b_star_wall_mushroom_", 5 },
        { "STICKMAN", "WALL-PHASE BLINK [X] + 1.4X RUN", 13.0f, 19.0f, 8.0f, 13.0f, 1700.0f, 0.42f, 1.40f, -300.0f, 1.0f,
          "b_stickmen_breath_", 8, "b_stickmen_breath_fun_", 25, "b_stickmen_go_", 5, "b_stickmen_wall_rest_", 4,
          "b_stickmen_shlepok_", 6, "b_stickmen_wall_", 4, "b_stickmen_wall_shlepok_", 6, nullptr, 0,
          "b_stickmen_fly_", 4, "b_stickmen_bubble_fly", 1, "b_stickmen_door_exit_", 14, "b_stickmen_death_bolt_", 14,
          "b_stickmen_death_fire_", 14, "b_stickmen_blood_", 12, "b_stickmen_blood_hero_debris_", 3, "b_stickmen_blood_debris_",
          "b_stickmen_mushroom_go_", 5, "b_stickmen_mushroom_fly_", 4, "b_stickmen_mushroom_wall_", 4 },
        { "ZOMBIE BOY", "HEAVY GRAVITY FLIP ON JUMP", 13.0f, 20.0f, 8.0f, 14.0f, 4000.0f, 0.44f, 0.90f, -300.0f, 0.35f,
          "b_zombie_clay_stay_", 6, "b_zombie_clay_stay_", 6, "b_zombie_clay_go_", 5, "b_zombie_wall_rest_", 4,
          "b_zombie_clay_shlepok_", 5, "b_zombie_clay_wall", 1, "b_zombie_clay_wall_shlepok_", 5, nullptr, 0,
          "b_zombie_clay_fly", 1, "b_zombie_bubble", 1, "b_zombie_doorexit_", 12, "b_zombie_death_bolt_", 14,
          "b_zombie_death_fire_", 14, "b_zombie_clay_blood_", 10, "b_zombie_clay_debris_", 3, "b_zombie_clay_blood_debris_",
          "b_zombie_clay_mushroom_go_", 5, "b_zombie_clay_mushroom_fly", 1, "b_zombie_clay_mushroom_wall", 1 },
        { "POSSIBLE GUY", "SECRET MINIGAME HERO (HIGH-G HOP)", 20.0f, 15.0f, 13.0f, 10.0f, 3900.0f, 0.40f, 1.00f, -300.0f, 0.0f,
          "2x_hidgame_hero_b_boo", 1, "2x_hidgame_hero_b_boo", 1, "2x_hidgame_hero_b_boo", 1, "2x_hidgame_hero_b_boo", 1,
          "2x_hidgame_hero_b_boo", 1, "2x_hidgame_hero_b_boo", 1, "2x_hidgame_hero_b_boo", 1, nullptr, 0,
          "2x_hidgame_hero_b_boo", 1, "2x_hidgame_hero_b_boo", 1, "2x_hidgame_hero_b_boo", 1, "hero_death_bolt_", 14,
          "hero_death_fire_", 14, "blood_", 12, nullptr, 0, nullptr,
          nullptr, 0, nullptr, 0, nullptr, 0 }
    };

    const CharacterSpec& GetCharSpec(int id) {
        if (id < 0 || id >= 8) return kCharSpecs[0];
        return kCharSpecs[id];
    }

    std::string FormatSpriteFrame(const char* prefix, int frames, int frameIdx, bool clamp) {
        if (!prefix) return "hero_breath_01";
        if (frames <= 1) return prefix;
        int fi = std::max(0, frameIdx);
        int n = clamp ? std::min(frames, fi + 1) : ((fi % frames) + 1);
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%s%02d", prefix, n);
        return buf;
    }

    static constexpr const char* kJumpSfx[5] = { "jump1", "jump2", "jump3", "jump4", "jump5" };
    static constexpr const char* kJumpVoiceSfx[7] = { "jump_voice1", "jump_voice2", "jump_voice3", "jump_voice4", "jump_voice5", "jump_voice6", "jump_voice7" };
    static constexpr const char* kDblJumpSfx[4] = { "double_jump1", "double_jump2", "double_jump3", "double_jump4" };
    static constexpr const char* kDblJumpVoiceSfx[7] = { "double_jump_voice1", "double_jump_voice2", "double_jump_voice3", "double_jump_voice4", "double_jump_voice5", "double_jump_voice6", "double_jump_voice7" };
    static constexpr const char* kLandSfx[3] = { "land1", "land2", "land3" };
    static constexpr const char* kWallStickSfx[3] = { "stick_wall1", "stick_wall2", "stick_wall3" };
    static constexpr const char* kDeathSfx[3] = { "death1", "death2", "death3" };
    static constexpr const char* kDeathLightSfx[3] = { "death_light1", "death_light2", "death_light3" };
    static constexpr const char* kFallSfx[5] = { "character_fall1", "character_fall2", "character_fall3", "character_fall4", "character_fall5" };
    static constexpr const char* kWaterSfx[3] = { "water_splash", "water_splash1", "water_splash2" };
    static constexpr const char* kSandSfx[3] = { "sand_splash1", "sand_splash2", "sand_splash3" };
    static constexpr const char* kMonsterSfx[3] = { "teeth_monster", "teeth_monster1", "teeth_monster2" };
    static constexpr const char* kBirdSfx[9] = { "bird1", "bird2", "bird3", "bird5", "bird7", "bird9", "bird1x", "bird2x", "bird3x" };

    bool Overlaps(float ax1, float ay1, float ax2, float ay2,
                  float bx1, float by1, float bx2, float by2) {
        return ax1 < bx2 && ax2 > bx1 && ay1 < by2 && ay2 > by1;
    }

    bool CircleHitsBox(float cx, float cy, float r,
                       float bx1, float by1, float bx2, float by2) {
        float closestX = std::max(bx1, std::min(cx, bx2));
        float closestY = std::max(by1, std::min(cy, by2));
        float dx = cx - closestX;
        float dy = cy - closestY;
        return (dx * dx + dy * dy) < (r * r);
    }

    bool CapsuleHitsBox(float ax, float ay, float bx, float by, float r,
                        float bx1, float by1, float bx2, float by2) {
        constexpr int kSteps = 5;
        for (int s = 0; s <= kSteps; ++s) {
            float t = (float)s / (float)kSteps;
            float px = ax + (bx - ax) * t;
            float py = ay + (by - ay) * t;
            if (CircleHitsBox(px, py, r, bx1, by1, bx2, by2)) return true;
        }
        return false;
    }

    // Exact 0x24c AABB hazard hitbox from ProcessCustom (0x0005afa6..0x0005b094):
    // Horizontal spikes inset +2/-4 X and +9/-9 Y; rotated90 vertical spikes inset +8/-9 X and +6/-5 Y!
    bool HazardAabbHitsHero(const GameRect& r, float hx1, float hy1, float hx2, float hy2) {
        float rx1, rx2, ry1, ry2;
        if (!r.rotated90) {
            rx1 = r.x1 + 2.0f;
            rx2 = r.x2 - 4.0f;
            ry1 = r.y1 + 9.0f;
            ry2 = r.y2 - 9.0f;
            if (r.typeId == 476) { rx1 += 4.0f; rx2 -= 4.0f; ry1 += 4.0f; ry2 -= 4.0f; }
            else if (r.typeId == 477) { ry1 += 8.0f; ry2 -= 8.0f; }
        } else {
            rx1 = r.x1 + 8.0f;
            rx2 = r.x2 - 9.0f;
            ry1 = r.y1 + 6.0f;
            ry2 = r.y2 - 5.0f;
        }
        if (rx2 <= rx1) { rx1 = r.centerX - 1.5f; rx2 = r.centerX + 1.5f; }
        if (ry2 <= ry1) { ry1 = r.centerY - 1.5f; ry2 = r.centerY + 1.5f; }
        return Overlaps(hx1, hy1, hx2, hy2, rx1, ry1, rx2, ry2);
    }

    float WrapAngle(float a) {
        while (a > kPi) a -= 2.0f * kPi;
        while (a < -kPi) a += 2.0f * kPi;
        return a;
    }

    float RandRange(float lo, float hi) {
        return lo + (hi - lo) * ((float)std::rand() / (float)RAND_MAX);
    }
}

bool World::Init(const std::string& assetsRoot) {
    m_assetsRoot = assetsRoot;
    m_atlases.SetAssetsRoot(assetsRoot);

    m_atlases.LoadAtlas("world");
    m_atlases.LoadAtlas("allcommon");
    m_atlases.LoadAtlas("common_blocks");
    m_atlases.LoadAtlas("industrial_world");
    m_atlases.LoadAtlas("doodle_world");
    m_atlases.LoadAtlas("clay_world");
    m_atlases.LoadAtlas("tutorial_world");
    m_atlases.LoadAtlas("bonus_worlds");
    m_atlases.LoadAtlas("level0sprites");
    m_atlases.LoadAtlas("character_lowres");
    m_atlases.LoadAtlas("character_demon");
    m_atlases.LoadAtlas("character_jario");
    m_atlases.LoadAtlas("slicker");
    m_atlases.LoadAtlas("character_star");
    m_atlases.LoadAtlas("character_stickman");
    m_atlases.LoadAtlas("character_zombie");
    m_atlases.LoadAtlas("secret_items");
    m_atlases.LoadAtlas("shop");
    m_atlases.LoadAtlas("missions");
    m_atlases.LoadAtlas("options");

    RefreshFontPresets();
    ApplyFontConfig("nunito", 1.0f, 1);
    m_audio.Init(assetsRoot);
    m_atlases.LoadStandalone("images/2x_hidgame_hero_b_boo.png");
    m_atlases.LoadStandalone("images/2x_hidgame_hero_b_boo_eye.png");
    m_atlases.LoadStandalone("images/2x_water_bubble.png");
    m_atlases.LoadStandalone("images/2x_bonus7_brick_part_1.png");
    m_atlases.LoadStandalone("images/2x_bonus7_brick_part_2.png");
    m_atlases.LoadStandalone("images/2x_bonus7_brick_part_3.png");
    m_atlases.LoadStandalone("images/2x_bonus7_rocket_fx_1.png");
    m_atlases.LoadStandalone("images/2x_bonus7_rocket_fx_2.png");
    if (const Texture* t = m_atlases.LoadStandalone("images/background_w2_960x640_03.jpg")) m_bgTex = *t;
    return true;
}

void World::RefreshFontPresets() {
    auto resolveBundledFont = [&](const char* fileName) -> std::string {
        std::string cands[4] = {
            m_assetsRoot + "/fonts/" + fileName,
            WinPlatform::GetExeDir() + "/../assets/fonts/" + fileName,
            std::string("assets/fonts/") + fileName,
            std::string("win_client/assets/fonts/") + fileName
        };
        for (const auto& c : cands) {
            DWORD attr = GetFileAttributesA(c.c_str());
            if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
                return c;
            }
        }
        return "";
    };

    m_fontPresets.clear();
    m_fontPresets.push_back({ "nunito",      "NUNITO",         resolveBundledFont("Nunito-Bold.ttf"),        "",            false, false });
    m_fontPresets.push_back({ "outfit",      "OUTFIT",         resolveBundledFont("Outfit-Bold.ttf"),        "",            false, false });
    m_fontPresets.push_back({ "bahnschrift", "BAHNSCHRIFT",    "",                                           "Bahnschrift",        false, false });
    m_fontPresets.push_back({ "yahei",       "YAHEI / 微软雅黑", "",                                          "Microsoft YaHei UI", false, false });
    m_fontPresets.push_back({ "wenkai",      "WENKAI / 霞鹜文楷", resolveBundledFont("LXGWWenKaiLite-Medium.ttf"), "LXGW WenKai", false, false });
    m_fontPresets.push_back({ "fredoka",     "FREDOKA",        resolveBundledFont("Fredoka-SemiBold.ttf"),   "",            false, false });
    m_fontPresets.push_back({ "mono",        "JETBRAINS MONO", resolveBundledFont("JetBrainsMono-Bold.ttf"), "",            false, false });
    m_fontPresets.push_back({ "pixel",       "PIXEL ARCADE",   resolveBundledFont("Silkscreen-Regular.ttf"), "",            true,  false });
    m_fontPresets.push_back({ "classic",     "CLASSIC ORIG",   "",                                           "",            false, true  });

    // Discover user-dropped custom .ttf / .otf fonts in userdata/fonts/
    std::string customDir = WinPlatform::GetCustomFontsDir();
    std::string pattern = customDir + "\\*";
    WIN32_FIND_DATAA fd{};
    HANDLE h = FindFirstFileA(pattern.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            std::string fname = fd.cFileName;
            std::string low = fname;
            for (char& ch : low) if (ch >= 'A' && ch <= 'Z') ch = (char)(ch + 32);
            bool isFont = (low.size() >= 4 && (low.compare(low.size() - 4, 4, ".ttf") == 0 ||
                                               low.compare(low.size() - 4, 4, ".otf") == 0));
            if (!isFont) continue;
            std::string stem = fname.substr(0, fname.size() - 4);
            std::string label = stem;
            for (char& ch : label) {
                if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
                else if (ch == '_' || ch == '-') ch = ' ';
            }
            if (label.size() > 16) label = label.substr(0, 16);
            m_fontPresets.push_back({ "custom:" + fname, label, customDir + "/" + fname, "", false, false });
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
}

void World::ApplyFontConfig(const std::string& presetId, float userScale, int effectMode) {
    if (m_fontPresets.empty()) RefreshFontPresets();
    m_font.SetUserScale(userScale);
    m_font.SetEffectMode(effectMode);

    const FontPresetOption* chosen = nullptr;
    for (const auto& p : m_fontPresets) {
        if (p.id == presetId) { chosen = &p; break; }
    }
    if (!chosen) chosen = &m_fontPresets[0];

    bool ok = false;
    if (chosen->isClassic) {
        ok = m_font.IsClassicLoaded() || m_font.Load(m_assetsRoot, "2x_font_map_help");
    } else if (!chosen->ttfPath.empty() || !chosen->systemFamily.empty()) {
        ok = m_font.MatchesTrueType(chosen->ttfPath, chosen->systemFamily, chosen->pixelCrisp) ||
             m_font.LoadTrueType(chosen->ttfPath, chosen->systemFamily, chosen->pixelCrisp);
    }
    if (!ok) {
        // Fallback chain: Nunito -> Classic bitmap
        if (presetId != "nunito" && !m_fontPresets[0].ttfPath.empty()) {
            ok = m_font.LoadTrueType(m_fontPresets[0].ttfPath, "", false);
        }
        if (!ok) m_font.Load(m_assetsRoot, "2x_font_map_help");
    }
}

bool World::ImportCustomFontFile(const std::string& srcPath, std::string& outPresetId) {
    std::vector<uint8_t> rgba;
    int w = 0, h = 0;
    std::vector<FontBakedGlyph> baked;
    if (!WinPlatform::RasterizeTrueTypeAtlas(srcPath, "", 20, 1, false, rgba, w, h, baked)) {
        return false;
    }
    std::string dir = WinPlatform::GetCustomFontsDir();
    WinPlatform::EnsureDirectoryTree(dir);
    size_t pos = srcPath.find_last_of("\\/");
    std::string fname = (pos == std::string::npos) ? srcPath : srcPath.substr(pos + 1);
    std::string dst = dir + "/" + fname;
    char srcFull[MAX_PATH * 2]{}, dstFull[MAX_PATH * 2]{};
    DWORD srcLen = GetFullPathNameA(srcPath.c_str(), MAX_PATH * 2, srcFull, nullptr);
    DWORD dstLen = GetFullPathNameA(dst.c_str(), MAX_PATH * 2, dstFull, nullptr);
    bool sameFile = (srcLen > 0 && srcLen < MAX_PATH * 2 &&
                     dstLen > 0 && dstLen < MAX_PATH * 2 &&
                     _stricmp(srcFull, dstFull) == 0);
    if (!sameFile && !CopyFileA(srcPath.c_str(), dst.c_str(), FALSE)) {
        return false;
    }
    RefreshFontPresets();
    outPresetId = "custom:" + fname;
    return true;
}

const char* World::GetCharacterName(int charId) {
    if (Loc::IsZh()) {
        static constexpr const char* kNamesZh[8] = {
            "迷你冲刺", "恶魔小子", "马里奥先生", "粘液小子",
            "超级巨星", "火柴人", "僵尸男孩", "可能小子"
        };
        if (charId >= 0 && charId < 8) return kNamesZh[charId];
        return kNamesZh[0];
    }
    return GetCharSpec(charId).name;
}

const char* World::GetCharacterAbilityDesc(int charId) {
    if (Loc::IsZh()) {
        static constexpr const char* kDescZh[8] = {
            "均衡全能型角色",
            "火焰冲刺 [X/SHIFT] + 1.1x 移速",
            "按住跳跃滑翔浮空 + 高跳",
            "冲天火箭突进 [X/SHIFT] + 零速贴墙",
            "半倍重力 + 空中极速下砸 [X]",
            "穿墙瞬移闪现 [X] + 1.4x 移速",
            "重型重力 + 跳跃翻转重力",
            "隐藏小游戏角色 (高重力跳跃)"
        };
        if (charId >= 0 && charId < 8) return kDescZh[charId];
        return kDescZh[0];
    }
    return GetCharSpec(charId).abilityDesc;
}

void World::SetCharacter(int charId) {
    if (charId < 0 || charId >= 8) charId = 0;
    m_selectedCharacter = charId;
    m_hero.characterId = charId;
    ApplyCharacterStats();
}

void World::SetTuning(const WorldTuning& t) {
    int prevSizeOverride = m_tuning.sizeOverride;
    int prevBgOv = m_tuning.bgOverride;
    int prevThemeOv = m_tuning.themeOverride;
    int prevWeatherOv = m_tuning.weatherOverride;
    m_tuning = t;
    m_tuning.gameSpeed = std::max(0.25f, std::min(2.00f, m_tuning.gameSpeed));
    m_tuning.runSpeedMul = std::max(0.50f, std::min(2.00f, m_tuning.runSpeedMul));
    m_tuning.jumpPowerMul = std::max(0.60f, std::min(1.80f, m_tuning.jumpPowerMul));
    m_tuning.gravityMul = std::max(0.25f, std::min(2.00f, m_tuning.gravityMul));
    m_tuning.airJumps = std::max(0, std::min(99, m_tuning.airJumps));
    m_tuning.sizeOverride = std::max(0, std::min(3, m_tuning.sizeOverride));
    m_tuning.bgOverride = std::max(-1, std::min(ThemeCatalog::kBgCount - 1, m_tuning.bgOverride));
    m_tuning.themeOverride = std::max(-1, std::min(ThemeCatalog::kThemeCount - 1, m_tuning.themeOverride));
    m_tuning.bgmOverride = std::max(-1, std::min(ThemeCatalog::kBgmCount - 1, m_tuning.bgmOverride));
    m_tuning.weatherOverride = std::max(-1, std::min(5, m_tuning.weatherOverride));

    if (m_tuning.HasGameplayModifiers()) {
        m_usedTuningModifiers = true;
    }
    if (m_tuning.noCooldown) {
        m_hero.specialCooldown = 0.0f;
    }
    if (!m_isMiniGame && !m_hero.dead) {
        if (m_tuning.sizeOverride == 1) {
            SetHeroSize(-1, true);
        } else if (m_tuning.sizeOverride == 2) {
            SetHeroSize(0, true);
        } else if (m_tuning.sizeOverride == 3) {
            SetHeroSize(1, true);
        } else if (prevSizeOverride == 1 || prevSizeOverride == 3) {
            SetHeroSize(0, true);
        }
    }
    if (m_hero.onGround || m_hero.onCeiling || m_tuning.airJumps >= 99) {
        m_hero.jumpsRemaining = GetMaxAirJumps();
    } else {
        m_hero.jumpsRemaining = std::min(m_hero.jumpsRemaining, GetMaxAirJumps());
    }
    if (m_timeSlowTimer <= 0.0f && std::fabs(m_tuning.gameSpeed - 1.0f) < 0.001f) {
        m_audio.SetMusicPitchScale(1.0f);
    }
    if (prevBgOv != m_tuning.bgOverride || prevThemeOv != m_tuning.themeOverride || prevWeatherOv != m_tuning.weatherOverride) {
        ApplyVisualOverrides();
    }
}

void World::ApplyVisualOverrides() {
    if (!m_isMiniGame) {
        const int effBgId = (m_tuning.bgOverride >= 0)
            ? ThemeCatalog::GetBgCatalogEntry(m_tuning.bgOverride).bgId
            : m_levelBgId;
        if (effBgId != m_bgId || !m_bgTex.id) {
            m_bgId = effBgId;
            if (const Texture* t = m_atlases.LoadStandalone(GetBackgroundFilename(effBgId))) {
                m_bgTex = *t;
            } else {
                m_bgTex = Texture{};
            }
        }
        if (m_tuning.bgOverride >= 0) {
            m_bgTint = (effBgId == 10) ? Color4{ 1.0f, 1.0f, 240.0f / 255.0f, 1.0f } : Color4{ 1.0f, 1.0f, 1.0f, 1.0f };
        } else {
            m_bgTint = m_levelBgTint;
        }
    }

    const int skinTheme = GetActiveSkinThemeIdx();
    for (auto& r : m_rects) {
        if (skinTheme >= 0) {
            r.ApplyThemeSkin(skinTheme, m_atlases);
        } else {
            r.ClearThemeSkin();
            if (m_isCustomLevel) {
                r.ApplyCustomBoxFitIfNeeded(m_atlases);
            }
        }
    }

    const int effTheme = GetEffectiveThemeIdx();
    const int effWeather = (m_tuning.weatherOverride >= 0)
        ? m_tuning.weatherOverride
        : ThemeCatalog::GetThemeSpec(effTheme).weatherMode;
    if (effWeather != m_lastEffectiveWeather) {
        m_lastEffectiveWeather = effWeather;
        m_weather.clear();
        m_weatherSpawnTimer = 0.02f;
        m_lightningCooldown = 2.2f;
        m_lightningFlash = 0.0f;
        m_lightningFlashTimer = 0.0f;
        m_thunderDelayTimer = 0.0f;
        m_lightningBolt.clear();
    }
}

int World::GetEffectiveWeatherMode() const {
    const int effTheme = GetEffectiveThemeIdx();
    return (m_tuning.weatherOverride >= 0)
        ? m_tuning.weatherOverride
        : ThemeCatalog::GetThemeSpec(effTheme).weatherMode;
}

void World::TriggerLightning() {
    const float camZoom = GetEffectiveZoom();
    const float viewW = WinPlatform::GetBaseVirtualWidth() / camZoom;
    const float viewH = WinPlatform::GetBaseVirtualHeight() / camZoom;
    m_lightningCooldown = RandRange(4.8f, 9.2f);
    m_lightningFlashTimer = 0.26f;
    m_lightningFlash = 1.0f;
    m_thunderDelayTimer = 0.10f;
    m_lightningBolt.clear();
    float bx = m_camX + RandRange(viewW * 0.16f, viewW * 0.84f);
    float by = m_camY - 12.0f;
    const int segs = 7;
    const float segH = (viewH * 0.66f) / (float)segs;
    for (int s = 0; s < segs; ++s) {
        float nx = bx + RandRange(-22.0f, 22.0f);
        float ny = by + segH * RandRange(0.85f, 1.15f);
        m_lightningBolt.push_back({ bx, by, nx, ny });
        bx = nx;
        by = ny;
    }
}

void World::DebugTriggerLightning() {
    TriggerLightning();
}

int World::CountSkinnedRects() const {
    int n = 0;
    for (const auto& r : m_rects) {
        if (r.skinFitToBox && !r.skinSpriteOverride.empty()) n++;
    }
    return n;
}

std::string World::GetFirstSolidSkinSprite() const {
    for (const auto& r : m_rects) {
        if (r.kind == RectKind::Solid && r.mech == MechType::None && !r.isFreeSize &&
            r.skinFitToBox && !r.skinSpriteOverride.empty()) {
            return r.skinSpriteOverride;
        }
    }
    return "";
}

void World::ResetTuning() {
    WorldTuning def;
    SetTuning(def);
}

void World::DepenetrateHeroFromSolids(bool avoidHazards) {
    float heroW = m_hero.Width();
    float heroH = m_hero.Height();
    if (heroW <= 1.0f || heroH <= 1.0f || m_solidIndices.empty()) return;

    auto hitsAnyHazard = [&](float hx1, float hy1, float hx2, float hy2) {
        if (!avoidHazards) return false;
        for (size_t idx : m_triggerIndices) {
            const auto& hz = m_rects[idx];
            if (!hz.active || hz.kind != RectKind::Hazard) continue;
            if (hz.isCircularHazard) {
                if (CircleHitsBox(hz.centerX, hz.centerY, hz.hazardRadius, hx1 + 2.0f, hy1 + 2.0f, hx2 - 2.0f, hy2 - 2.0f)) {
                    return true;
                }
            } else if (hz.mech == MechType::Chainsaw) {
                if (CapsuleHitsBox(hz.rawX1, hz.rawY1, hz.rawX2, hz.rawY2, 20.0f, hx1 + 2.0f, hy1 + 2.0f, hx2 - 2.0f, hy2 - 2.0f)) {
                    return true;
                }
            } else if (HazardAabbHitsHero(hz, hx1, hy1, hx2, hy2)) {
                return true;
            }
        }
        return false;
    };

    for (int iter = 0; iter < 4; ++iter) {
        bool moved = false;
        for (size_t idx : m_solidIndices) {
            const auto& r = m_rects[idx];
            if (!r.active || !r.isSolid) continue;
            if (r.kind == RectKind::Hazard || r.kind == RectKind::Collectible ||
                r.kind == RectKind::SecretItem || r.kind == RectKind::ExitDoor || r.kind == RectKind::Portal) continue;
            if (Overlaps(m_hero.x1 + 0.5f, m_hero.y1 + 0.5f, m_hero.x2 - 0.5f, m_hero.y2 - 0.5f,
                         r.x1, r.y1, r.x2, r.y2)) {
                struct Cand { float nx1, ny1, dist; bool safe; };
                Cand cands[4] = {
                    { m_hero.x1, r.y2,        r.y2 - m_hero.y1, false },
                    { m_hero.x1, r.y1 - heroH, m_hero.y2 - r.y1, false },
                    { r.x2,      m_hero.y1,   r.x2 - m_hero.x1, false },
                    { r.x1 - heroW, m_hero.y1, m_hero.x2 - r.x1, false }
                };
                int bestIdx = -1;
                for (int k = 0; k < 4; ++k) {
                    cands[k].safe = !hitsAnyHazard(cands[k].nx1, cands[k].ny1, cands[k].nx1 + heroW, cands[k].ny1 + heroH);
                    if (bestIdx < 0) { bestIdx = k; continue; }
                    if (cands[k].safe != cands[bestIdx].safe) {
                        if (cands[k].safe) bestIdx = k;
                    } else if (cands[k].dist < cands[bestIdx].dist) {
                        bestIdx = k;
                    }
                }
                m_hero.x1 = cands[bestIdx].nx1;
                m_hero.y1 = cands[bestIdx].ny1;
                m_hero.x2 = m_hero.x1 + heroW;
                m_hero.y2 = m_hero.y1 + heroH;
                moved = true;
            }
        }
        if (!moved) break;
    }
}

void World::ApplyCharacterStats() {
    m_hero.characterId = m_selectedCharacter;
    const CharacterSpec& spec = GetCharSpec(m_selectedCharacter);
    float newW = 0.0f, newH = 0.0f;
    GetHeroDimsForSize(m_hero.sizeState, newW, newH);
    float cx = m_hero.CenterX();
    float bottomY = m_hero.y2;
    if (m_hero.Width() > 1.0f && m_hero.Height() > 1.0f) {
        m_hero.x1 = cx - newW * 0.5f;
        m_hero.x2 = m_hero.x1 + newW;
        m_hero.y2 = bottomY;
        m_hero.y1 = m_hero.y2 - newH;
        DepenetrateHeroFromSolids(false);
    }
    m_hero.specialMaxCooldown = spec.specialCooldown;
    m_hero.specialCooldown = 0.0f;
    m_hero.dashVx = 0.0f;
    m_hero.dashVy = 0.0f;
    m_hero.jarioFloatTimer = 0.0f;
    m_hero.teleporting = false;
    m_hero.gravityDir = 1.0f;
    m_hero.onCeiling = false;
    m_hero.onCeilingSubsteps = 0;
    m_hero.surfaceYDir = 1;
    m_standingRectIdx = -1;
    m_ceilingRectIdx = -1;
    m_wallRectIdx = -1;
    m_hero.heroAnimId = 0;
    m_hero.heroAnimFrame = 0.0f;
    m_heroPrevX1 = m_hero.x1;
    m_heroPrevY1 = m_hero.y1;
}

bool World::ActivateShield() {
    if (m_hero.hasShield || m_hero.dead || m_isMiniGame || m_levelComplete) return false;
    m_hero.hasShield = true;
    m_shieldPixX = m_hero.CenterX() - 14.0f;
    m_shieldPixY = m_hero.CenterY() - 16.0f;
    m_shieldPixFacingRight = m_hero.facingRight;
    SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 6, false);
    m_audio.PlaySoundEffect("character_appearance");
    return true;
}

bool World::ActivateTimeSlow() {
    if (m_timeSlowTimer > 0.5f || m_hero.dead || m_isMiniGame || m_levelComplete) return false;
    m_timeSlowTimer = 8.0f;
    m_timePixX = m_hero.CenterX() + 18.0f;
    m_timePixY = m_hero.CenterY() - 16.0f;
    m_timePixFacingRight = !m_hero.facingRight;
    TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 0.65f, 0.44f, {0.25f, 0.78f, 1.0f, 1.0f});
    m_audio.PlaySoundEffect("teleport_in");
    return true;
}

void World::SetShaderVfxConfig(bool enabled, float bloom, int retroFilter, int darkLight, float distortion, float audioReactive) {
    m_vfxEnabled = enabled;
    m_vfxBloom = std::max(0.0f, std::min(1.5f, bloom));
    m_vfxRetro = std::max(0, std::min(7, retroFilter));
    m_vfxDarkLight = std::max(0, std::min(3, darkLight));
    m_vfxDistortion = std::max(0.0f, std::min(1.5f, distortion));
    m_vfxAudioReactive = std::max(0.0f, std::min(1.5f, audioReactive));
}

void World::DebugSetAudioReactiveLevels(float bass, float mid, float high) {
    m_audioDebugOverride = true;
    m_audioDbgBass = std::max(0.0f, std::min(1.0f, bass));
    m_audioDbgMid = std::max(0.0f, std::min(1.0f, mid));
    m_audioDbgHigh = std::max(0.0f, std::min(1.0f, high));
    m_audioBassSmooth = m_audioDbgBass;
    m_audioMidSmooth = m_audioDbgMid;
    m_audioHighSmooth = m_audioDbgHigh;
}

void World::DebugClearAudioReactiveLevels() {
    m_audioDebugOverride = false;
}

void World::TriggerShockwave(float wx, float wy, float strength, float duration, const Color4& tint) {
    m_shockWorldX = wx;
    m_shockWorldY = wy;
    m_shockStrength = std::max(0.0f, std::min(1.0f, strength));
    m_shockMax = std::max(0.05f, duration);
    m_shockTimer = m_shockMax;
    m_shockTint = tint;
}

void World::DebugTriggerShockwave(float strength) {
    TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), strength, 0.48f, {0.28f, 0.92f, 1.0f, 1.0f});
    m_shockTimer = m_shockMax * 0.68f; // Mid-expansion ring for crisp preview
}

void World::TriggerShake(float mag, float duration) {
    if (mag >= m_shakeMag || duration > m_shakeTimer) {
        m_shakeMag = std::max(m_shakeMag, mag);
        m_shakeTimer = std::max(m_shakeTimer, duration);
    }
}

void World::TriggerHitFlash(const Color4& col, float duration) {
    m_hitFlashColor = col;
    m_hitFlashMax = std::max(0.01f, duration);
    m_hitFlashTimer = duration;
}

void World::TriggerSquash(float sx, float sy) {
    if (!m_juiceEnabled) return;
    m_squashX = sx;
    m_squashY = sy;
}

std::string World::ResolveHeroSpriteName(int charId, int animId, int animFrame, bool onSurface, bool onWall,
                                         bool inBubble, bool mushJoy, float jarioFloat, float vy, int flyVar) const {
    if (m_isMiniGame || charId == 7) {
        return "2x_hidgame_hero_b_boo";
    }
    const CharacterSpec& cspec = GetCharSpec(charId);
    int fi = std::max(0, animFrame);
    if (inBubble) {
        return FormatSpriteFrame(cspec.bubblePrefix, cspec.bubbleFrames, fi, false);
    }
    if (onWall) {
        if (mushJoy && cspec.mushWallPrefix) {
            return FormatSpriteFrame(cspec.mushWallPrefix, cspec.mushWallFrames, fi, false);
        }
        if (animId == 8) {
            return FormatSpriteFrame(cspec.wallShlepokPrefix, cspec.wallShlepokFrames, fi, true);
        }
        return FormatSpriteFrame(cspec.wallPrefix, cspec.wallFrames, fi, false);
    }
    if (!onSurface) {
        if (charId == 2 && jarioFloat > 0.0f && vy >= 50.0f) {
            return FormatSpriteFrame("b_jario_fly_control_", 6, fi, false);
        }
        if (mushJoy && cspec.mushFlyPrefix) {
            return FormatSpriteFrame(cspec.mushFlyPrefix, cspec.mushFlyFrames, fi, false);
        }
        if (animId == 28 && cspec.goflyPrefix && cspec.goflyFrames > 0) {
            return FormatSpriteFrame(cspec.goflyPrefix, cspec.goflyFrames, fi, true);
        }
        if (charId == 0) {
            int f = (fi % 4) + 1;
            static const char* kFlyPrefixes[5] = {
                "hero_fly_", "hero_fly2_", "hero_fly3_", "hero_fly4_", "hero_fly5_"
            };
            int vi = std::max(0, std::min(4, flyVar));
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%s%02d", kFlyPrefixes[vi], f);
            return m_atlases.FindSprite(buf) ? std::string(buf) : FormatSpriteFrame("hero_fly_", 4, f - 1, false);
        }
        return FormatSpriteFrame(cspec.flyPrefix, cspec.flyFrames, fi, false);
    }
    if (charId == 0) {
        if (mushJoy && (animId >= 1 && animId <= 3)) return FormatSpriteFrame("hero_mushroom_", 4, fi, false);
        if (mushJoy && animId == 5) return FormatSpriteFrame("hero_shlepok_mushroom_", 8, fi, true);
        char buf[40];
        switch (animId) {
            case 1:  std::snprintf(buf, sizeof(buf), "hero_go_veryslow_%02d", (fi % 12) + 1); break;
            case 2:  std::snprintf(buf, sizeof(buf), "hero_go_normal_%02d", (fi % 7) + 1); break;
            case 3:  std::snprintf(buf, sizeof(buf), "hero_go_fast_%02d", (fi % 4) + 1); break;
            case 4:  std::snprintf(buf, sizeof(buf), "hero_wall_rest_%02d", (fi % 5) + 1); break;
            case 5:  std::snprintf(buf, sizeof(buf), "hero_shlepok_%02d", std::min(10, fi + 1)); break;
            case 10: std::snprintf(buf, sizeof(buf), "hero_salto_%02d", std::min(12, fi + 1)); break;
            case 11: std::snprintf(buf, sizeof(buf), "hero_stay_bigeyes_%02d", std::min(13, fi + 1)); break;
            case 12: std::snprintf(buf, sizeof(buf), "hero_stay_std_%02d", std::min(14, fi + 1)); break;
            default: std::snprintf(buf, sizeof(buf), "hero_breath_%02d", (fi % 8) + 1); break;
        }
        return buf;
    }
    if (mushJoy && (animId >= 1 && animId <= 3) && cspec.mushGoPrefix) {
        return FormatSpriteFrame(cspec.mushGoPrefix, cspec.mushGoFrames, fi, false);
    }
    if (animId >= 1 && animId <= 3) return FormatSpriteFrame(cspec.goPrefix, cspec.goFrames, fi, false);
    if (animId == 4) return FormatSpriteFrame(cspec.wallRestPrefix, cspec.wallRestFrames, fi, false);
    if (animId == 5) return FormatSpriteFrame(cspec.shlepokPrefix, cspec.shlepokFrames, fi, true);
    if (animId >= 10 && animId <= 12) return FormatSpriteFrame(cspec.funPrefix, cspec.funFrames, fi, true);
    return FormatSpriteFrame(cspec.breathPrefix, cspec.breathFrames, fi, false);
}

void World::SetCameraZoom(float zoom, bool instant) {
    m_cameraZoom = std::max(0.40f, std::min(1.26f, zoom));
    if (instant) {
        const float baseW = WinPlatform::GetBaseVirtualWidth();
        const float baseH = WinPlatform::GetBaseVirtualHeight();
        if (m_displayZoom > 0.01f && std::fabs(m_cameraZoom - m_displayZoom) > 1e-4f) {
            m_camX += (baseW / m_displayZoom - baseW / m_cameraZoom) * 0.5f;
            m_camY += (baseH / m_displayZoom - baseH / m_cameraZoom) * 0.5f;
        }
        m_displayZoom = m_cameraZoom;
    }
}

bool World::IsHeroHiddenInUfo() const {
    if (m_hero.inUfoRectIdx < 0 || m_hero.inUfoRectIdx >= (int)m_rects.size()) return false;
    const GameRect& u = m_rects[(size_t)m_hero.inUfoRectIdx];
    return (u.ufoState == 1 && u.ufoAnimFrame >= 3.0f);
}

float World::GetActiveUfoDrift() const {
    if (m_hero.inUfoRectIdx < 0 || m_hero.inUfoRectIdx >= (int)m_rects.size()) return -1.0f;
    const GameRect& u = m_rects[(size_t)m_hero.inUfoRectIdx];
    return std::hypot(u.centerX - m_hero.CenterX(), u.centerY - m_hero.CenterY());
}

void World::SpawnHeroAfterimage(const Color4& tint, bool additive) {
    if (!m_juiceEnabled || m_hero.dead || m_hero.inCannonRectIdx >= 0 || m_hero.inUfoRectIdx >= 0) return;
    if (m_afterimages.size() >= 32) {
        m_afterimages.erase(m_afterimages.begin());
    }
    const CharacterSpec& cspec = GetCharSpec(m_selectedCharacter);
    const float sizeMul = GetHeroScaleMul(m_hero.sizeState);
    const bool onSurface = (m_hero.onGround || m_hero.onCeiling ||
                            m_hero.onGroundSubsteps > 0 || m_hero.onCeilingSubsteps > 0);
    const bool onWall = (!onSurface && m_hero.onWallSlideSubsteps > 0);
    const bool onCeil = (m_hero.onCeiling || (m_hero.onCeilingSubsteps > 0 && m_hero.surfaceYDir < 0) ||
                         (m_selectedCharacter == 6 && m_hero.gravityDir < 0.0f));
    Afterimage ai;
    ai.x = m_hero.CenterX();
    ai.y = m_hero.CenterY() - 2.0f;
    ai.maxLife = 0.22f;
    ai.life = 0.22f;
    ai.tint = tint;
    ai.additive = additive;
    if (m_isMiniGame || m_selectedCharacter == 7) {
        float sc = m_isMiniGame ? 0.34f : (0.40f * sizeMul);
        ai.sprite = "2x_hidgame_hero_b_boo";
        ai.sx = sc;
        ai.sy = (!m_isMiniGame && onCeil) ? -sc : sc;
        ai.angleDeg = m_miniGameAngle;
    } else {
        float sc = cspec.baseScale * sizeMul;
        ai.sprite = ResolveHeroSpriteName(m_selectedCharacter, m_hero.heroAnimId, (int)m_hero.heroAnimFrame,
                                          onSurface, onWall, m_hero.inBubbleRectIdx >= 0,
                                          m_hero.mushroomHappyTimer > 0.0f, m_hero.jarioFloatTimer,
                                          m_hero.vy, m_hero.heroFlyVariant);
        ai.sx = m_hero.facingRight ? sc : -sc;
        ai.sy = onCeil ? -sc : sc;
        if (!onSurface && !onWall && m_selectedCharacter != 6) {
            float spd = std::hypot(m_hero.vx + m_hero.dashVx, m_hero.vy + m_hero.dashVy);
            float airAng = (spd > 15.0f)
                ? ((std::atan2(m_hero.vy + m_hero.dashVy, m_hero.vx + m_hero.dashVx) + kPi * 0.5f) * kRadToDeg)
                : m_hero.lastAirAngleDeg;
            ai.angleDeg = airAng - m_hero.saltoSpinDir * m_hero.saltoRemaining * kRadToDeg;
        }
    }
    m_afterimages.push_back(std::move(ai));
}

namespace {
    struct GhostFileHeader {
        uint32_t magic;
        uint32_t version;
        int32_t levelId;
        float clearTime;
        uint32_t frameCount;
    };
    constexpr uint32_t kGhostMagic = 0x4847444Du; // "MDGH"

    std::string DefaultGhostPath(int levelIndex) {
        return WinPlatform::GetGhostsDir() + "/lvl_" + std::to_string(levelIndex) + ".gho";
    }
}

bool World::HasSavedGhostFile(int levelIndex) {
    std::string p = DefaultGhostPath(levelIndex);
    DWORD attr = GetFileAttributesA(p.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

bool World::SaveCurrentRunAsGhost(float clearTime, const std::string& customPath) const {
    if (m_currentRunGhost.size() < 2 || m_usedPracticeCheckpoint || clearTime <= 0.01f) return false;
    std::string path = customPath.empty() ? DefaultGhostPath(m_levelIndex) : customPath;
    size_t sep = path.find_last_of("\\/");
    if (sep != std::string::npos && sep > 0) {
        WinPlatform::EnsureDirectoryTree(path.substr(0, sep));
    }
    std::string tmpPath = path + ".tmp";
    FILE* f = std::fopen(tmpPath.c_str(), "wb");
    if (!f) return false;
    GhostFileHeader hdr{};
    hdr.magic = kGhostMagic;
    hdr.version = 1;
    hdr.levelId = m_levelIndex;
    hdr.clearTime = clearTime;
    hdr.frameCount = (uint32_t)m_currentRunGhost.size();
    bool ok = (std::fwrite(&hdr, sizeof(hdr), 1, f) == 1) &&
              (std::fwrite(m_currentRunGhost.data(), sizeof(GhostFrame), m_currentRunGhost.size(), f) == m_currentRunGhost.size());
    std::fflush(f);
    std::fclose(f);
    if (!ok || !MoveFileExA(tmpPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::remove(tmpPath.c_str());
        return false;
    }
    return true;
}

bool World::LoadPbGhost(int levelIndex, const std::string& customPath) {
    m_pbGhost.clear();
    m_pbGhostTime = 0.0f;
    std::string path = customPath.empty() ? DefaultGhostPath(levelIndex) : customPath;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    GhostFileHeader hdr{};
    if (std::fread(&hdr, sizeof(hdr), 1, f) != 1 ||
        hdr.magic != kGhostMagic || hdr.version != 1 ||
        hdr.levelId != levelIndex ||
        hdr.frameCount < 2 || hdr.frameCount > 8000 ||
        !(hdr.clearTime > 0.01f && hdr.clearTime <= 9999.0f)) {
        std::fclose(f);
        return false;
    }
    m_pbGhost.resize(hdr.frameCount);
    if (std::fread(m_pbGhost.data(), sizeof(GhostFrame), hdr.frameCount, f) != hdr.frameCount) {
        m_pbGhost.clear();
        std::fclose(f);
        return false;
    }
    std::fclose(f);
    m_pbGhostTime = hdr.clearTime;
    return true;
}

void World::RecordGhostSample() {
    if (m_usedPracticeCheckpoint || m_usedTuningModifiers || m_hero.dead || m_currentRunGhost.size() >= 6000) return;
    const bool onSurface = (m_hero.onGround || m_hero.onCeiling ||
                            m_hero.onGroundSubsteps > 0 || m_hero.onCeilingSubsteps > 0);
    const bool onWall = (!onSurface && m_hero.onWallSlideSubsteps > 0);
    const bool onCeil = (m_hero.onCeiling || (m_hero.onCeilingSubsteps > 0 && m_hero.surfaceYDir < 0) ||
                         (m_selectedCharacter == 6 && m_hero.gravityDir < 0.0f));
    GhostFrame gf;
    gf.t = m_levelTime;
    gf.x = m_hero.CenterX();
    gf.y = m_hero.CenterY();
    if (m_isMiniGame || m_selectedCharacter == 7) {
        gf.angleDeg = m_miniGameAngle;
    } else if (!onSurface && !onWall && m_selectedCharacter != 6) {
        float spd = std::hypot(m_hero.vx + m_hero.dashVx, m_hero.vy + m_hero.dashVy);
        float airAng = (spd > 15.0f)
            ? ((std::atan2(m_hero.vy + m_hero.dashVy, m_hero.vx + m_hero.dashVx) + kPi * 0.5f) * kRadToDeg)
            : m_hero.lastAirAngleDeg;
        gf.angleDeg = airAng - m_hero.saltoSpinDir * m_hero.saltoRemaining * kRadToDeg;
    } else {
        gf.angleDeg = 0.0f;
    }
    gf.charId = (uint8_t)std::max(0, std::min(7, m_selectedCharacter));
    gf.animId = (uint8_t)std::max(0, std::min(255, m_hero.heroAnimId));
    gf.animFrame = (uint8_t)std::max(0, std::min(255, (int)m_hero.heroAnimFrame));
    gf.flags = (m_hero.facingRight ? 1u : 0u) |
               (m_hero.sizeState < 0 ? 2u : 0u) |
               (onCeil ? 4u : 0u) |
               (onWall ? 8u : 0u) |
               ((!onSurface && !onWall) ? 16u : 0u) |
               ((m_hero.inCannonRectIdx >= 0 || m_hero.inUfoRectIdx >= 0) ? 32u : 0u) |
               (m_hero.sizeState > 0 ? 64u : 0u);
    m_currentRunGhost.push_back(gf);
}

void World::DrawGhost(float drawCamX, float drawCamY) {
    if (!m_ghostEnabled || m_pbGhost.size() < 2) return;
    float t = m_levelTime;
    if (t > m_pbGhost.back().t + 0.6f) return;

    // Binary search for current playback segment
    size_t lo = 0, hi = m_pbGhost.size() - 1;
    while (lo + 1 < hi) {
        size_t mid = (lo + hi) / 2;
        if (m_pbGhost[mid].t <= t) lo = mid;
        else hi = mid;
    }
    const GhostFrame& a = m_pbGhost[lo];
    const GhostFrame& b = m_pbGhost[hi];
    if ((a.flags & 32u) != 0) return; // Hidden while loaded inside a friendly HeroCannon
    float segDt = b.t - a.t;
    float f = (segDt > 1e-4f) ? std::max(0.0f, std::min(1.0f, (t - a.t) / segDt)) : 0.0f;
    float gx = a.x + (b.x - a.x) * f - drawCamX;
    float gy = a.y + (b.y - a.y) * f - drawCamY;
    float dAng = b.angleDeg - a.angleDeg;
    while (dAng > 180.0f) dAng -= 360.0f;
    while (dAng < -180.0f) dAng += 360.0f;
    float gAng = a.angleDeg + dAng * f;

    bool facingR = (a.flags & 1u) != 0;
    bool isMini  = (a.flags & 2u) != 0;
    bool onCeil  = (a.flags & 4u) != 0;
    bool onWall  = (a.flags & 8u) != 0;
    bool inAir   = (a.flags & 16u) != 0;
    bool isGiant = (a.flags & 64u) != 0;
    int cid = std::min(7, (int)a.charId);
    const CharacterSpec& cspec = GetCharSpec(cid);
    float sizeMul = isMini ? kHeroMiniScaleMul : (isGiant ? kHeroGiantScaleMul : 1.0f);
    float sc = (m_isMiniGame ? 0.34f : ((cid == 7) ? 0.40f * sizeMul : cspec.baseScale * sizeMul));
    std::string spr = ResolveHeroSpriteName(cid, a.animId, a.animFrame, !inAir && !onWall, onWall, false, false, 0.0f, 0.0f, 0);

    float fade = (t > m_pbGhost.back().t) ? std::max(0.0f, 1.0f - (t - m_pbGhost.back().t) / 0.6f) : 1.0f;
    WinPlatform::SetAdditiveBlending(true);
    m_atlases.DrawSpriteCentered("2x_mushroom_fx", gx, gy, 0.36f * sizeMul, 0.36f * sizeMul,
                                 m_globalTime * 55.0f, {0.32f, 0.92f, 1.0f, 0.24f * fade});
    WinPlatform::SetAdditiveBlending(false);

    Color4 ghostCol{ 0.45f, 0.94f, 1.0f, 0.46f * fade };
    float sx = (m_isMiniGame || cid == 7) ? sc : (facingR ? sc : -sc);
    float sy = onCeil ? -sc : sc;
    m_atlases.DrawSpriteCentered(spr, gx, gy - 2.0f, sx, sy, gAng, ghostCol);
    if (m_isMiniGame || cid == 7) {
        float eyeDx = m_isMiniGame ? 0.0f : (facingR ? 1.5f : -1.5f) * sizeMul;
        m_atlases.DrawSpriteCentered("2x_hidgame_hero_b_boo_eye", gx + eyeDx, gy - 2.0f, sx, sy, gAng, ghostCol);
    }
    m_font.Render(gx - 8.0f, gy - 22.0f, "PB", 0.22f, {0.42f, 0.96f, 1.0f, 0.72f * fade});
}

bool World::PlaceCheckpoint() {
    if (m_isMiniGame || m_hero.dead || m_levelComplete ||
        m_hero.inCannonRectIdx >= 0 || m_hero.cannonFlightRectIdx >= 0 ||
        m_hero.inUfoRectIdx >= 0 || m_hero.inBubbleRectIdx >= 0 || m_hero.teleporting) {
        return false;
    }
    m_cpActive = true;
    m_usedPracticeCheckpoint = true;
    m_cpX = m_hero.x1;
    m_cpY = m_hero.y1;
    m_cpSizeState = m_hero.sizeState;
    m_cpGravDir = m_hero.gravityDir;
    m_cpFacingRight = m_hero.facingRight;
    m_cpSwitchActivated = m_switchActivated;
    m_cpPhysTime = m_physTime;
    m_cpRectStates.resize(m_rects.size());
    for (size_t i = 0; i < m_rects.size(); ++i) {
        const GameRect& r = m_rects[i];
        RectCpState& st = m_cpRectStates[i];
        st.active = r.active;
        st.visible = r.visible;
        st.isSolid = r.isSolid;
        st.buttonPressed = r.buttonPressed;
        st.mechOn = r.mechOn;
        st.triggered = r.triggered;
        st.mechTimer = r.mechTimer;
        st.moveTimerX = r.moveTimerX;
        st.pauseTimerX = r.pauseTimerX;
        st.moveTimerY = r.moveTimerY;
        st.pauseTimerY = r.pauseTimerY;
        st.orbitTime = r.orbitTime;
        st.curMoveDirX = r.curMoveDirX;
        st.curMoveDirY = r.curMoveDirY;
        st.baseX1 = r.baseX1;
        st.baseY1 = r.baseY1;
        st.rawX1 = r.rawX1;
        st.rawY1 = r.rawY1;
        st.rawX2 = r.rawX2;
        st.rawY2 = r.rawY2;
    }
    SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 8, false);
    m_audio.PlaySoundEffect("take_secret", 0.75f);
    return true;
}

void World::ClearCheckpoint() {
    m_cpActive = false;
    m_cpRectStates.clear();
    m_audio.PlaySoundEffect("mouseup", 0.65f);
}

void World::RebuildBuckets() {
    m_solidIndices.clear();
    m_mechIndices.clear();
    m_triggerIndices.clear();
    m_waterSandIndices.clear();
    m_parentedIndices.clear();
    m_lightPropIndices.clear();

    for (size_t i = 0; i < m_rects.size(); ++i) {
        const GameRect& r = m_rects[i];
        if (r.typeId == 70 || r.typeId == 74 || r.typeId == 258) {
            m_lightPropIndices.push_back(i);
        }
        if (r.isSolid || r.origSolid || r.mech == MechType::ToggleBlock) {
            m_solidIndices.push_back(i);
        }
        if (r.parentIdx >= 0) {
            m_parentedIndices.push_back(i);
        }
        bool hasTrack = (r.moveDurationX > 0.01f || r.moveDurationY > 0.01f ||
                         (r.orbitSpeed > 0.001f && std::fabs(r.orbitRadius) > 0.5f));
        if (hasTrack || r.mech != MechType::None || r.kind == RectKind::CrumbleBlock ||
            r.kind == RectKind::Portal || r.typeId == 488) {
            m_mechIndices.push_back(i);
        }
        if (r.mech == MechType::Water || r.mech == MechType::Sand) {
            m_waterSandIndices.push_back(i);
        }
        if (r.isCircularHazard || r.mech == MechType::Chainsaw ||
            r.mech == MechType::ShrinkPortal || r.mech == MechType::GrowPortal ||
            r.mech == MechType::Balloon || r.mech == MechType::Bubble ||
            r.mech == MechType::ChasingEnemy || r.mech == MechType::Monster ||
            r.kind == RectKind::Hazard || r.kind == RectKind::BouncePad ||
            r.kind == RectKind::Portal || r.kind == RectKind::Collectible ||
            r.kind == RectKind::SecretItem || r.kind == RectKind::ExitDoor) {
            m_triggerIndices.push_back(i);
        }
    }
}

void World::Shutdown() {
    m_audio.Shutdown();
    m_font.Unload();
    m_atlases.Clear();
}

int World::ComputeEarnedStars() const {
    // Exact NDK AddLevelEndAnimation (0x0003cf8c..0x0003cfc4):
    // 4 = GOLD (Golden Gamepad, time <= t0), 3 = 3 stars (<= t1), 2 = 2 stars (<= t2), 1 = 1 star
    if (m_isMiniGame) return 4;
    if (m_levelTime <= m_starTimeGold) return 4;
    if (m_levelTime <= m_starTime3) return 3;
    if (m_levelTime <= m_starTime2) return 2;
    return 1;
}

int World::PopNewlyFoundSecret() {
    int idx = m_pendingSecretIdx;
    m_pendingSecretIdx = -1;
    return idx;
}

bool World::GetFirstSecretInfo(int& outIdx, std::string& outSprite, float& outX, float& outY) const {
    for (const auto& r : m_rects) {
        if (r.kind == RectKind::SecretItem) {
            outIdx = r.secretIndex;
            outSprite = r.spriteName;
            outX = r.CenterX();
            outY = r.CenterY();
            return true;
        }
    }
    return false;
}

int World::CountPortalsByType(int typeId) const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.kind == RectKind::Portal && r.typeId == typeId) cnt++;
    }
    return cnt;
}

int World::CountByMech(MechType m) const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.mech == m) cnt++;
    }
    return cnt;
}

int World::CountValidPortalPairs() const {
    int paired = 0;
    for (size_t i = 0; i < m_rects.size(); ++i) {
        const auto& r = m_rects[i];
        if (r.kind == RectKind::Portal && r.typeId == 654 &&
            r.portalPartnerIdx >= 0 && r.portalPartnerIdx < (int)m_rects.size() &&
            m_rects[(size_t)r.portalPartnerIdx].portalPartnerIdx == (int)i) {
            paired++;
        }
    }
    return paired / 2;
}

int World::CountSolidByType(int typeId) const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.typeId == typeId && r.active && r.isSolid) cnt++;
    }
    return cnt;
}

bool World::HasExitDoor() const {
    if (m_isMiniGame) return true;
    for (const auto& r : m_rects) {
        if (r.kind == RectKind::ExitDoor && r.active) return true;
    }
    return false;
}

void World::GetBonus3ToggleStats(int& outTotal420, int& outAnim420, int& outSolid420, int& outSolid421) const {
    outTotal420 = 0;
    outAnim420 = 0;
    outSolid420 = 0;
    outSolid421 = 0;
    for (const auto& r : m_rects) {
        if (r.typeId == 420) {
            outTotal420++;
            if (r.rawAnimSpeed > 0.001f) outAnim420++;
            if (r.isSolid) outSolid420++;
        } else if (r.typeId == 421 && r.isSolid && r.spriteName == "2x_bonus4_block_30x30a") {
            outSolid421++;
        }
    }
}

bool World::GetFirstRectColorByType(int typeId, Color4& outCol) const {
    for (const auto& r : m_rects) {
        if (r.typeId == typeId) {
            outCol = r.rectColor;
            return true;
        }
    }
    return false;
}

bool World::AreRectsSortedByLayer() const {
    for (size_t i = 1; i < m_rects.size(); ++i) {
        if (m_rects[i].layer < m_rects[i - 1].layer) return false;
    }
    return true;
}

int World::CountActiveBreakBricks() const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.mech == MechType::BreakBrick && r.active) cnt++;
    }
    return cnt;
}

int World::CountHiddenAlphaZero() const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.rectColor.a <= 0.002f) cnt++;
    }
    return cnt;
}

bool World::GetFirstMovingRollerState(float& outX, float& outY, int& outDirX, int& outDirY, float& outBaseX, float& outBaseY) const {
    for (const auto& r : m_rects) {
        if (r.parentIdx < 0 && r.mech == MechType::CrusherRoller &&
            (r.moveDurationX > 0.01f || r.moveDurationY > 0.01f)) {
            outX = r.rawX1;
            outY = r.rawY1;
            outDirX = r.curMoveDirX;
            outDirY = r.curMoveDirY;
            outBaseX = r.baseX1;
            outBaseY = r.baseY1;
            return true;
        }
    }
    return false;
}

bool World::GetRectCenterByUid(int uid, float& outX, float& outY) const {
    for (const auto& r : m_rects) {
        if (r.uid == uid) {
            outX = (r.x1 + r.x2) * 0.5f;
            outY = (r.y1 + r.y2) * 0.5f;
            return true;
        }
    }
    return false;
}

float World::GetMaxLinearTrackOutOfBounds() const {
    float maxOob = 0.0f;
    for (const auto& r : m_rects) {
        if (r.parentIdx >= 0) continue;
        if (r.moveDurationX > 0.01f && std::fabs(r.moveVelX) > 0.1f) {
            int dir = (r.moveDirX == 0) ? 1 : r.moveDirX;
            float endX = r.spawnRawX1 + (float)(r.resetOnLoopX ? dir : -dir) * r.moveVelX * r.moveDurationX;
            float lo = std::min(r.spawnRawX1, endX);
            float hi = std::max(r.spawnRawX1, endX);
            if (r.baseX1 < lo) maxOob = std::max(maxOob, lo - r.baseX1);
            if (r.baseX1 > hi) maxOob = std::max(maxOob, r.baseX1 - hi);
        }
        if (r.moveDurationY > 0.01f && std::fabs(r.moveVelY) > 0.1f) {
            int dir = (r.moveDirY == 0) ? 1 : r.moveDirY;
            float endY = r.spawnRawY1 + (float)(r.resetOnLoopY ? dir : -dir) * r.moveVelY * r.moveDurationY;
            float lo = std::min(r.spawnRawY1, endY);
            float hi = std::max(r.spawnRawY1, endY);
            if (r.baseY1 < lo) maxOob = std::max(maxOob, lo - r.baseY1);
            if (r.baseY1 > hi) maxOob = std::max(maxOob, r.baseY1 - hi);
        }
    }
    return maxOob;
}

void World::ApplyInitialTrackPositions() {
    auto snapRenderPrev = [](GameRect& r) {
        r.prevX1 = r.x1;
        r.prevY1 = r.y1;
        r.renderPrevX1 = r.x1;
        r.renderPrevY1 = r.y1;
        r.renderPrevRawX1 = r.rawX1;
        r.renderPrevRawY1 = r.rawY1;
        r.renderPrevRawX2 = r.rawX2;
        r.renderPrevRawY2 = r.rawY2;
        r.renderPrevAimAngle = r.curAimAngle;
        r.renderPrevMechTimer = r.mechTimer;
    };
    // 1. Place orbiting rects at exact t=0 orbit angle (0x00054518..0x000547b0)
    for (auto& r : m_rects) {
        if (r.parentIdx >= 0) continue;
        if (r.orbitSpeed > 0.001f && std::fabs(r.orbitRadius) > 0.5f) {
            float ang = r.orbitPhase;
            r.SetRawPos1(r.baseX1 + std::sin(ang) * r.orbitRadius,
                         r.baseY1 + std::cos(ang) * r.orbitRadius);
        }
        snapRenderPrev(r);
    }
    // 2. Sync parent-attached children (4 passes for chains up to 3+ deep, e.g. World 3 lvl 107)
    for (int pass = 0; pass < 4; ++pass) {
        for (auto& r : m_rects) {
            if (r.parentIdx >= 0 && r.parentIdx < (int)m_rects.size()) {
                const GameRect& p = m_rects[(size_t)r.parentIdx];
                r.SetRawPos1(p.rawX1 + r.parentOffsetX, p.rawY1 + r.parentOffsetY);
                snapRenderPrev(r);
            }
        }
    }
}

bool World::LoadLevel(int levelIndex) {
    LevelFileData data;
    if (!LevelLoader::LoadLevel(m_assetsRoot, levelIndex, data) || data.rects.empty()) {
        return false;
    }
    return LoadLevelFromData(data, levelIndex, false);
}

bool World::LoadLevelFromData(const LevelFileData& data, int worldThemeLevelIndex, bool isCustomLevel) {
    if (!data.valid || data.rects.empty()) return false;

    m_levelIndex = worldThemeLevelIndex;
    m_isCustomLevel = isCustomLevel;
    m_isMiniGame = (!isCustomLevel && worldThemeLevelIndex == 20);
    m_miniGameMaxX = 0.0f;
    m_miniGameBannerY = -50.0f;
    m_miniGameVictoryBlend = 0.0f;
    m_miniGameVictory = false;
    m_miniGameAngle = 0.0f;
    WorldId worldId = GetWorldIdForLevel(worldThemeLevelIndex);

    int32_t bgId = 10;
    int32_t bgR = 0, bgG = 0, bgB = 0;
    int32_t spawnX = 5000;
    int32_t spawnY = 5000;
    std::memcpy(&bgId, data.footer + 36, sizeof(int32_t));
    m_bgId = (int)bgId;
    std::memcpy(&bgR, data.footer + 40, sizeof(int32_t));
    std::memcpy(&bgG, data.footer + 44, sizeof(int32_t));
    std::memcpy(&bgB, data.footer + 48, sizeof(int32_t));
    std::memcpy(&spawnX, data.footer + 56, sizeof(int32_t));
    std::memcpy(&spawnY, data.footer + 60, sizeof(int32_t));
    if (spawnX == 0) spawnX = 5000;
    if (spawnY == 0) spawnY = 5000;

    // Exact DrawBackgrounds (0x860e2..0x86166): if footer[10] (bgR) != 0, tint background by (bgR, bgG, bgB)!
    if (!m_isMiniGame && bgR != 0) {
        auto clampC = [](int32_t v) { return (float)std::max(0, std::min(255, (int)v)) / 255.0f; };
        m_bgTint = { clampC(bgR), clampC(bgG), clampC(bgB), 1.0f };
    } else {
        m_bgTint = { 1.0f, 1.0f, 1.0f, 1.0f };
    }
    m_levelBgId = (int)bgId;
    m_levelBgTint = m_bgTint;

    int32_t mdthMagic = 0, mdthThemeIdx = 0, mdthSkinMode = 0;
    std::memcpy(&mdthMagic, data.footer + 528, sizeof(int32_t));
    if (mdthMagic == 0x4D445448) {
        std::memcpy(&mdthThemeIdx, data.footer + 536, sizeof(int32_t));
        std::memcpy(&mdthSkinMode, data.footer + 524, sizeof(int32_t));
        m_levelBaseThemeIdx = ThemeCatalog::ClampThemeIndex((int)mdthThemeIdx);
        m_levelSkinEnabled = (isCustomLevel && mdthSkinMode != 0);
    } else {
        m_levelBaseThemeIdx = ThemeCatalog::GetThemeIndexForLevelId(worldThemeLevelIndex);
        m_levelSkinEnabled = false;
    }
    m_lastEffectiveWeather = -1;

    // Parse official 4-tier star time thresholds from footer[160..172]:
    // t0 = GOLD / Golden Gamepad (4), t1 = 3-STAR (3), t2 = 2-STAR (2), t3 = 1-STAR ref (1)
    float t0 = 0, t1 = 0, t2 = 0, t3 = 0;
    std::memcpy(&t0, data.footer + 160, sizeof(float));
    std::memcpy(&t1, data.footer + 164, sizeof(float));
    std::memcpy(&t2, data.footer + 168, sizeof(float));
    std::memcpy(&t3, data.footer + 172, sizeof(float));
    m_starTime3    = (t1 > 1.0f && t1 < 600.0f) ? t1 : ((t0 > 1.0f && t0 < 600.0f) ? t0 * 1.3f : 15.0f);
    m_starTimeGold = (t0 > 0.5f && t0 < m_starTime3) ? t0 : (m_starTime3 * 0.72f);
    m_starTime2    = (t2 > m_starTime3 && t2 < 600.0f) ? t2 : (m_starTime3 * 1.5f);
    m_starTime1    = (t3 > m_starTime2 && t3 < 600.0f) ? t3 : (m_starTime2 * 1.5f);

    if (m_isMiniGame) {
        if (const Texture* t = m_atlases.LoadStandalone("images/2x_hidgame_background_gradient.png")) {
            m_bgTex = *t;
        } else {
            m_bgTex = Texture{};
        }
        m_atlases.LoadStandalone("images/2x_hidgame_line.png");
        m_atlases.LoadStandalone("images/2x_hidgame_hero_b_boo.png");
        m_atlases.LoadStandalone("images/2x_hidgame_hero_b_boo_eye.png");
    } else if (const Texture* t = m_atlases.LoadStandalone(GetBackgroundFilename(bgId))) {
        m_bgTex = *t;
    } else {
        m_bgTex = Texture{};
    }

    m_rects.clear();
    m_rects.reserve(data.rects.size());
    m_particles.clear();
    m_projectiles.clear();
    m_lasers.clear();
    m_worldTop = (float)spawnY;
    m_worldBottom = (float)spawnY;
    m_rawSpawnX = (float)spawnX;
    m_rawSpawnY = (float)spawnY;
    m_totalCollectibles = 0;

    for (size_t i = 0; i < data.rects.size(); ++i) {
        GameRect r;
        r.InitFromRaw(data.rects[i], (int)worldId, m_atlases);
        if (r.y1 < m_worldTop) m_worldTop = r.y1;
        if (r.y2 > m_worldBottom) m_worldBottom = r.y2;
        if (r.kind == RectKind::Collectible) m_totalCollectibles++;
        m_rects.push_back(r);
    }
    ApplyVisualOverrides();

    // Exact portal pairing from ProcessCustom (0x582a0..0x582e6 & 0x5ae4e):
    // param1 >= 0 -> rawRects[i + 1], param1 < 0 -> rawRects[i - 1] BEFORE layer sorting!
    // Handles both 2-way pairs (19 levels) AND 1-way warp markers (lvl 127)!
    for (size_t i = 0; i < m_rects.size(); ++i) {
        if (m_rects[i].uid == 0) m_rects[i].uid = -100000 - (int)i;
    }
    for (size_t i = 0; i < m_rects.size(); ++i) {
        if (m_rects[i].kind == RectKind::Portal && m_rects[i].typeId == 654) {
            int partnerRaw = (m_rects[i].param1 >= 0.0f) ? ((int)i + 1) : ((int)i - 1);
            if (partnerRaw >= 0 && partnerRaw < (int)m_rects.size()) {
                m_rects[i].portalPartnerUid = m_rects[(size_t)partnerRaw].uid;
            }
        }
    }

    std::stable_sort(m_rects.begin(), m_rects.end(), [](const GameRect& a, const GameRect& b) {
        return a.layer < b.layer;
    });

    // Resolve parentUid -> parentIdx + offsets & portalPartnerUid -> portalPartnerIdx
    for (size_t i = 0; i < m_rects.size(); ++i) {
        if (m_rects[i].parentUid != 0) {
            for (size_t j = 0; j < m_rects.size(); ++j) {
                if (j != i && m_rects[j].uid == m_rects[i].parentUid) {
                    m_rects[i].parentIdx = (int)j;
                    m_rects[i].parentOffsetX = m_rects[i].spawnRawX1 - m_rects[j].spawnRawX1;
                    m_rects[i].parentOffsetY = m_rects[i].spawnRawY1 - m_rects[j].spawnRawY1;
                    break;
                }
            }
        }
        if (m_rects[i].portalPartnerUid != 0) {
            for (size_t j = 0; j < m_rects.size(); ++j) {
                if (j != i && m_rects[j].uid == m_rects[i].portalPartnerUid) {
                    m_rects[i].portalPartnerIdx = (int)j;
                    break;
                }
            }
        }
    }

    // Apply exact t=0 orbit & parent positions BEFORE spawn depenetration!
    ApplyInitialTrackPositions();
    if (m_isMiniGame) {
        ApplyMiniGameOverrides();
        m_miniGameBannerY = -50.0f;
        m_miniGameVictoryBlend = 0.0f;
        m_miniGameVictory = false;
        m_miniGameAngle = 0.0f;

        GameRect floorRect;
        floorRect.rawX1 = 4800.0f;
        floorRect.rawY1 = 5040.0f;
        floorRect.rawX2 = std::max(17000.0f, m_miniGameMaxX + 600.0f);
        floorRect.rawY2 = 5080.0f;
        floorRect.spawnRawX1 = floorRect.rawX1;
        floorRect.spawnRawY1 = floorRect.rawY1;
        floorRect.spawnRawX2 = floorRect.rawX2;
        floorRect.spawnRawY2 = floorRect.rawY2;
        floorRect.x1 = floorRect.rawX1;
        floorRect.y1 = floorRect.rawY1;
        floorRect.x2 = floorRect.rawX2;
        floorRect.y2 = floorRect.rawY2;
        floorRect.spawnX1 = floorRect.x1;
        floorRect.spawnY1 = floorRect.y1;
        floorRect.spawnX2 = floorRect.x2;
        floorRect.spawnY2 = floorRect.y2;
        floorRect.prevX1 = floorRect.x1;
        floorRect.prevY1 = floorRect.y1;
        floorRect.renderPrevX1 = floorRect.x1;
        floorRect.renderPrevY1 = floorRect.y1;
        floorRect.centerX = (floorRect.x1 + floorRect.x2) * 0.5f;
        floorRect.centerY = (floorRect.y1 + floorRect.y2) * 0.5f;
        floorRect.kind = RectKind::Solid;
        floorRect.isSolid = true;
        floorRect.origSolid = true;
        floorRect.active = true;
        floorRect.visible = false;
        floorRect.layer = m_rects.empty() ? 0 : m_rects.back().layer;
        m_rects.push_back(floorRect);
    }

    // Build fast category buckets so 360Hz physics skips static Decor rects
    RebuildBuckets();

    // Exact RespawnCharacter (0x00057c08) + SetupSprites tid=199 (0x00050c1e):
    // top-left at (spawnX, spawnY); Char 0 = 13x23, MiniGame Possible Guy = 13x15
    const CharacterSpec& cspec = GetCharSpec(m_selectedCharacter);
    const float heroW = m_isMiniGame ? 13.0f : cspec.width;
    const float heroH = m_isMiniGame ? 15.0f : cspec.height;

    m_hero = GameRect{};
    m_hero.characterId = m_selectedCharacter;
    m_hero.specialMaxCooldown = cspec.specialCooldown;
    m_hero.x1 = m_rawSpawnX;
    m_hero.y1 = m_rawSpawnY;
    m_hero.x2 = m_hero.x1 + heroW;
    m_hero.y2 = m_hero.y1 + heroH;
    m_hero.isMini = false;
    m_hero.sizeState = 0;
    m_overlapSizePortalIdx = -1;
    m_sizePortalCooldown = 0.0f;
    m_hero.inBubbleRectIdx = -1;
    m_hero.inCannonRectIdx = -1;
    m_hero.cannonFlightRectIdx = -1;
    m_hero.inUfoRectIdx = -1;
    m_hero.iceSubsteps = 0;
    m_hero.heroAnimId = 0;
    m_hero.heroAnimFrame = 0.0f;
    m_hero.saltoRemaining = 0.0f;
    m_hero.gravityDir = 1.0f;

    // Safely depenetrate along minimum safe overlap axis if spawn slightly overlaps a static block
    DepenetrateHeroFromSolids(true);

    m_hero.spawnX1 = m_hero.x1;
    m_hero.spawnY1 = m_hero.y1;
    m_hero.spawnX2 = m_hero.x2;
    m_hero.spawnY2 = m_hero.y2;
    m_heroPrevX1 = m_hero.x1;
    m_heroPrevY1 = m_hero.y1;
    m_hero.kind = RectKind::PlayerSpawn;
    m_usedTuningModifiers = m_tuning.HasGameplayModifiers();
    if (!m_isMiniGame && m_tuning.sizeOverride == 1) {
        SetHeroSize(-1, true);
    } else if (!m_isMiniGame && m_tuning.sizeOverride == 2) {
        SetHeroSize(0, true);
    } else if (!m_isMiniGame && m_tuning.sizeOverride == 3) {
        SetHeroSize(1, true);
    }
    m_hero.jumpsRemaining = GetMaxAirJumps();

    m_displayZoom = m_cameraZoom;
    const float camZoom = GetEffectiveZoom();
    float viewW = WinPlatform::GetBaseVirtualWidth() / camZoom;
    float viewH = WinPlatform::GetBaseVirtualHeight() / camZoom;
    m_camX = m_hero.CenterX() - viewW * 0.5f;
    m_camY = m_hero.CenterY() - viewH * 0.5f;
    m_levelTime = 0.0f;
    m_physTime = 0.0f;
    m_deaths = 0;
    m_collected = 0;
    m_levelComplete = false;
    m_completeTimer = 0.0f;
    m_portalCooldown = 0.0f;
    m_runDustTimer = 0.0f;
    m_waterBubbleTimer = 0.4f;
    m_ufoSmokeTimer = 0.0f;
    m_physAccum = 0.0f;
    m_renderAlpha = 1.0f;
    m_queuedJumpPress = false;
    m_queuedSpecialPress = false;
    m_shakeTimer = 0.0f;
    m_shakeMag = 0.0f;
    m_hitFlashTimer = 0.0f;
    m_shockTimer = 0.0f;
    m_slowMoBlend = 0.0f;
    m_timeSlowTimer = 0.0f;
    m_shieldConsumedFlag = false;
    m_shieldPixX = m_hero.CenterX() - 14.0f;
    m_shieldPixY = m_hero.CenterY() - 16.0f;
    m_timePixX = m_hero.CenterX() + 18.0f;
    m_timePixY = m_hero.CenterY() - 16.0f;
    m_runDustTimer = 0.0f;
    m_waterBubbleTimer = 0.4f;
    m_ufoSmokeTimer = 0.0f;
    m_deltaJumps = 0;
    m_deltaBalloons = 0;
    m_deltaPortals = 0;
    m_deltaFireDeaths = 0;
    m_deltaElectricDeaths = 0;
    m_weather.clear();
    m_weatherSpawnTimer = 0.0f;
    m_birdSpawnTimer = 3.5f;
    m_lightningBolt.clear();
    m_lightningCooldown = 2.6f;
    m_lightningFlash = 0.0f;
    m_lightningFlashTimer = 0.0f;
    m_thunderDelayTimer = 0.0f;
    m_standingRectIdx = -1;
    m_ceilingRectIdx = -1;
    m_wallRectIdx = -1;
    m_switchActivated = false;
    m_prevInUfoBeam = false;
    m_pendingSecretIdx = -1;
    m_secretToastTimer = 0.0f;
    m_secretToastSprite.clear();
    m_cpActive = false;
    m_usedPracticeCheckpoint = false;
    m_cpFacingRight = true;
    m_cpSwitchActivated = false;
    m_cpPhysTime = 0.0f;
    m_cpRectStates.clear();
    m_afterimages.clear();
    m_deathMarkers.clear();
    m_hitstopTimer = 0.0f;
    m_squashX = 1.0f;
    m_squashY = 1.0f;
    m_afterimageTimer = 0.0f;
    m_currentRunGhost.clear();
    m_pbGhost.clear();
    m_pbGhostTime = 0.0f;
    m_ghostSampleAccum = 0.0f;
    m_audio.SetMusicPitchScale(1.0f);
    if (!isCustomLevel) {
        LoadPbGhost(worldThemeLevelIndex);
    }
    RecordGhostSample();
    if (!m_isMiniGame) {
        SpawnAnimatedFx(m_hero.CenterX(), m_hero.CenterY(), "hero_APPEAR_dust_", 8, 28.0f, 0.50f, 0.30f);
        m_audio.PlaySoundEffect("character_appearance", 0.65f);
    }
    return true;
}

void World::ApplyMiniGameOverrides() {
    m_miniGameMaxX = 0.0f;
    for (auto& r : m_rects) {
        if (r.typeId == 0) {
            // Synthetic invisible floorRect appended in LoadLevel(20): keep invisible & excluded from victory X!
            r.visible = false;
            continue;
        }
        m_miniGameMaxX = std::max(m_miniGameMaxX, r.x2);
        if (r.typeId == 472) {
            r.spriteName = "2x_hidgame_block_40x40";
            r.kind = RectKind::Solid;
            r.isSolid = true;
            r.mech = MechType::None;
        } else if (r.typeId == 473) {
            r.spriteName = "2x_hidgame_block_120x120";
            r.kind = RectKind::Solid;
            r.isSolid = true;
            r.mech = MechType::None;
        } else if (r.typeId == 474) {
            r.spriteName = "2x_hidgame_block_160x40";
            r.kind = RectKind::Solid;
            r.isSolid = true;
            r.mech = MechType::None;
        } else if (r.typeId == 475) {
            r.spriteName = "2x_hidgame_block_400x40";
            r.kind = RectKind::Solid;
            r.isSolid = true;
            r.mech = MechType::None;
        } else if (r.typeId == 476) {
            r.spriteName = "2x_hidgame_spike_40x40";
            r.kind = RectKind::Hazard;
            r.mech = MechType::None;
        } else if (r.typeId == 477) {
            r.spriteName = "2x_hidgame_water_40x40";
            r.kind = RectKind::Hazard;
            r.mech = MechType::None;
        } else if (r.typeId == 478) {
            r.spriteName = "2x_hidgame_block_160x40";
            r.kind = RectKind::Solid;
            r.isSolid = true;
            r.mech = MechType::None;
        } else if (r.typeId == 58) {
            r.active = false;
        }
    }
}

void World::RestartLevel() {
    for (auto& r : m_rects) {
        r.ResetMechanicState();
    }
    ApplyInitialTrackPositions();
    if (m_cpActive && m_cpRectStates.size() == m_rects.size()) {
        for (size_t i = 0; i < m_rects.size(); ++i) {
            GameRect& r = m_rects[i];
            const RectCpState& st = m_cpRectStates[i];
            bool hasTrack = (r.moveDurationX > 0.01f || r.moveDurationY > 0.01f ||
                             (r.orbitSpeed > 0.001f && std::fabs(r.orbitRadius) > 0.5f));
            if (r.mech == MechType::BreakBrick || r.mech == MechType::ToggleBlock ||
                r.mech == MechType::SwitchButton || r.kind == RectKind::CrumbleBlock ||
                r.typeId == 488 || hasTrack) {
                r.active = st.active;
                r.visible = st.visible;
                r.isSolid = st.isSolid;
                r.buttonPressed = st.buttonPressed;
                r.mechOn = st.mechOn;
                r.triggered = st.triggered;
                r.mechTimer = st.mechTimer;
                r.moveTimerX = st.moveTimerX;
                r.pauseTimerX = st.pauseTimerX;
                r.moveTimerY = st.moveTimerY;
                r.pauseTimerY = st.pauseTimerY;
                r.orbitTime = st.orbitTime;
                r.curMoveDirX = st.curMoveDirX;
                r.curMoveDirY = st.curMoveDirY;
                r.baseX1 = st.baseX1;
                r.baseY1 = st.baseY1;
                r.rawX1 = st.rawX1;
                r.rawY1 = st.rawY1;
                r.rawX2 = st.rawX2;
                r.rawY2 = st.rawY2;
                r.UpdateCoordinates();
                r.prevX1 = r.x1;
                r.prevY1 = r.y1;
                r.renderPrevX1 = r.x1;
                r.renderPrevY1 = r.y1;
                r.renderPrevRawX1 = r.rawX1;
                r.renderPrevRawY1 = r.rawY1;
                r.renderPrevRawX2 = r.rawX2;
                r.renderPrevRawY2 = r.rawY2;
                r.renderPrevAimAngle = r.curAimAngle;
                r.renderPrevMechTimer = r.mechTimer;
            }
        }
        // Sync entities parented to moving/orbiting platforms so frame 0 has no 1-frame snap.
        for (int pass = 0; pass < 4; ++pass) {
            for (size_t idx : m_parentedIndices) {
                GameRect& r = m_rects[idx];
                if (r.parentIdx >= 0 && r.parentIdx < (int)m_rects.size()) {
                    const GameRect& p = m_rects[(size_t)r.parentIdx];
                    r.SetRawPos1(p.rawX1 + r.parentOffsetX, p.rawY1 + r.parentOffsetY);
                    r.baseX1 = r.rawX1;
                    r.baseY1 = r.rawY1;
                    r.prevX1 = r.x1;
                    r.prevY1 = r.y1;
                    r.renderPrevX1 = r.x1;
                    r.renderPrevY1 = r.y1;
                    r.renderPrevRawX1 = r.rawX1;
                    r.renderPrevRawY1 = r.rawY1;
                    r.renderPrevRawX2 = r.rawX2;
                    r.renderPrevRawY2 = r.rawY2;
                    r.renderPrevAimAngle = r.curAimAngle;
                    r.renderPrevMechTimer = r.mechTimer;
                }
            }
        }
    }
    if (m_isMiniGame) {
        ApplyMiniGameOverrides();
        m_miniGameBannerY = -50.0f;
        m_miniGameVictoryBlend = 0.0f;
        m_miniGameVictory = false;
        m_miniGameAngle = 0.0f;
    }

    const CharacterSpec& cspec = GetCharSpec(m_selectedCharacter);
    const int cpSz = (!m_isMiniGame && m_cpActive) ? m_cpSizeState : 0;
    float heroW = 0.0f, heroH = 0.0f;
    GetHeroDimsForSize(cpSz, heroW, heroH);
    m_hero.characterId = m_selectedCharacter;
    m_hero.sizeState = cpSz;
    m_hero.isMini = (cpSz < 0);
    m_overlapSizePortalIdx = -1;
    m_sizePortalCooldown = 0.0f;
    m_hero.x1 = m_cpActive ? m_cpX : m_rawSpawnX;
    m_hero.y1 = m_cpActive ? m_cpY : m_rawSpawnY;
    m_hero.x2 = m_hero.x1 + heroW;
    m_hero.y2 = m_hero.y1 + heroH;
    DepenetrateHeroFromSolids(!m_cpActive);
    if (!m_cpActive) {
        m_hero.spawnX1 = m_hero.x1;
        m_hero.spawnY1 = m_hero.y1;
        m_hero.spawnX2 = m_hero.x2;
        m_hero.spawnY2 = m_hero.y2;
    }
    m_usedPracticeCheckpoint = m_cpActive;
    m_heroPrevX1 = m_hero.x1;
    m_heroPrevY1 = m_hero.y1;
    m_queuedJumpPress = false;
    m_queuedSpecialPress = false;
    m_renderAlpha = 1.0f;
    m_hero.vx = 0.0f;
    m_hero.vy = 0.0f;
    m_hero.inputVx = 0.0f;
    m_hero.inputActive = false;
    m_hero.wallJumpVx = 0.0f;
    m_hero.dashVx = 0.0f;
    m_hero.dashVy = 0.0f;
    m_hero.specialCooldown = 0.0f;
    m_hero.specialMaxCooldown = cspec.specialCooldown;
    m_hero.jarioFloatTimer = 0.0f;
    m_hero.teleporting = false;
    m_hero.gravityDir = 1.0f;
    m_hero.hasShield = false;
    m_hero.invulnTimer = 0.0f;
    m_hero.footstepTimer = 0.0f;
    m_hero.mushroomHappyTimer = 0.0f;
    m_hero.dashTrailTimer = 0.0f;
    m_hero.deathKind = 0;
    m_hero.deathAnimFrame = 0.0f;
    m_hero.jumpHoldTimer = 0.0f;
    m_hero.forcedJumpTimer = 0.0f;
    m_hero.jumpBufferTimer = 0.0f;
    m_hero.didDoubleJump = false;
    m_hero.dead = false;
    m_hero.deadTimer = 0.0f;
    m_hero.onGround = false;
    m_hero.onGroundSubsteps = 0;
    m_hero.onCeiling = false;
    m_hero.onCeilingSubsteps = 0;
    m_hero.surfaceYDir = 1;
    m_hero.onWallLeft = false;
    m_hero.onWallRight = false;
    m_hero.onWallJumpSubsteps = 0;
    m_hero.onWallSlideSubsteps = 0;
    m_hero.coyoteSubsteps = 0;
    m_hero.surfaceJumpUsed = false;
    m_hero.lastWallNormal = 0;
    m_usedTuningModifiers = m_tuning.HasGameplayModifiers();
    if (!m_isMiniGame && m_tuning.sizeOverride == 1) {
        SetHeroSize(-1, true);
    } else if (!m_isMiniGame && m_tuning.sizeOverride == 2) {
        SetHeroSize(0, true);
    } else if (!m_isMiniGame && m_tuning.sizeOverride == 3) {
        SetHeroSize(1, true);
    }
    m_hero.jumpsRemaining = GetMaxAirJumps();
    m_hero.inWater = false;
    m_hero.waterSubsteps = 0;
    m_hero.inSand = false;
    m_hero.sandSubsteps = 0;
    if (m_cpActive) {
        m_hero.gravityDir = m_cpGravDir;
    }
    m_hero.inBubbleRectIdx = -1;
    m_hero.inCannonRectIdx = -1;
    m_hero.cannonFlightRectIdx = -1;
    m_hero.inUfoRectIdx = -1;
    m_hero.iceSubsteps = 0;
    m_hero.heroAnimId = 0;
    m_hero.heroAnimFrame = 0.0f;
    m_hero.heroFlyVariant = 0;
    m_hero.facingRight = m_cpActive ? m_cpFacingRight : true;
    m_hero.saltoRemaining = 0.0f;
    m_hero.saltoSpinDir = 1.0f;
    m_hero.lastAirAngleDeg = 0.0f;

    m_particles.clear();
    m_afterimages.clear();
    m_projectiles.clear();
    m_lasers.clear();
    m_currentRunGhost.clear();
    m_ghostSampleAccum = 0.0f;
    m_hitstopTimer = 0.0f;
    m_squashX = 1.0f;
    m_squashY = 1.0f;
    m_afterimageTimer = 0.0f;
    m_portalCooldown = 0.0f;
    m_runDustTimer = 0.0f;
    m_waterBubbleTimer = 0.4f;
    m_ufoSmokeTimer = 0.0f;
    m_physAccum = 0.0f;
    m_physTime = m_cpActive ? m_cpPhysTime : 0.0f;
    m_timeSlowTimer = 0.0f;
    m_audio.SetMusicPitchScale(1.0f);
    m_shakeTimer = 0.0f;
    m_shakeMag = 0.0f;
    m_hitFlashTimer = 0.0f;
    m_shockTimer = 0.0f;
    m_slowMoBlend = 0.0f;
    m_standingRectIdx = -1;
    m_ceilingRectIdx = -1;
    m_wallRectIdx = -1;
    m_switchActivated = m_cpActive ? m_cpSwitchActivated : false;
    m_prevInUfoBeam = false;
    m_collected = 0;
    m_levelTime = 0.0f;
    m_levelComplete = false;
    m_completeTimer = 0.0f;
    RecordGhostSample();

    if (!m_isMiniGame && m_deaths > 0) {
        SpawnAnimatedFx(m_hero.CenterX(), m_hero.CenterY(), "hero_APPEAR_dust_", 8, 28.0f, 0.50f, 0.30f);
        m_audio.PlaySoundEffect("character_appearance", 0.75f);
    }

    // If hero died far from spawn (e.g., high vertical climb or huge level), snap camera closer so hero is immediately visible
    m_displayZoom = m_cameraZoom;
    const float camZoom = GetEffectiveZoom();
    float viewW = WinPlatform::GetBaseVirtualWidth() / camZoom;
    float viewH = WinPlatform::GetBaseVirtualHeight() / camZoom;
    float targetCamX = m_hero.CenterX() - viewW * 0.5f;
    float targetCamY = m_hero.CenterY() - viewH * 0.5f;
    if (std::hypot(targetCamX - m_camX, targetCamY - m_camY) > 420.0f) {
        m_camX = targetCamX;
        m_camY = targetCamY;
    }
}

void World::SpawnBurst(float x, float y, int count, bool isBlood) {
    constexpr size_t kMaxParticles = 320;
    const CharacterSpec& cspec = GetCharSpec(m_selectedCharacter);
    // Exact Die() charId==7 (0x53dd8..0x53e80): Possible Guy shatters into 20 tumbling cube blocks!
    if (isBlood && (m_isMiniGame || m_selectedCharacter == 7)) {
        for (int i = 0; i < 20; ++i) {
            if (m_particles.size() >= kMaxParticles) break;
            Particle p;
            p.x = x + RandRange(-8.0f, 8.0f);
            p.y = y + RandRange(-8.0f, 8.0f);
            p.vx = RandRange(-200.0f, 200.0f);
            p.vy = RandRange(-500.0f, 180.0f);
            p.maxLife = RandRange(0.45f, 0.85f);
            p.life = p.maxLife;
            p.scale = RandRange(0.10f, 0.20f);
            p.angleDeg = RandRange(0.0f, 360.0f);
            p.angularVel = RandRange(-480.0f, 480.0f);
            p.sprite = "2x_hidgame_hero_b_boo";
            p.gravity = true;
            m_particles.push_back(p);
        }
        return;
    }
    for (int i = 0; i < count; ++i) {
        if (m_particles.size() >= kMaxParticles) break;
        Particle p;
        p.x = x + RandRange(-6.0f, 6.0f);
        p.y = y + RandRange(-6.0f, 6.0f);
        if (isBlood) {
            p.vx = RandRange(-220.0f, 220.0f);
            p.vy = RandRange(-280.0f, -40.0f);
            p.maxLife = RandRange(0.35f, 0.68f);
            p.scale = RandRange(0.35f, 0.55f);
            p.angleDeg = RandRange(0.0f, 360.0f);
            p.angularVel = RandRange(-380.0f, 380.0f);
            if (i < 3 && cspec.debrisPrefix) {
                p.sprite = FormatSpriteFrame(cspec.debrisPrefix, cspec.debrisFrames, i, false);
                p.scale = RandRange(0.42f, 0.56f);
            } else if (i < 6 && cspec.bloodDebrisPrefix) {
                p.sprite = std::string(cspec.bloodDebrisPrefix) + std::to_string((i % 3) + 1);
                p.scale = RandRange(0.40f, 0.54f);
            } else {
                p.sprite = FormatSpriteFrame(cspec.bloodPrefix, cspec.bloodFrames, std::rand(), false);
            }
            p.gravity = true;
        } else {
            p.vx = RandRange(-55.0f, 55.0f);
            p.vy = RandRange(-75.0f, -15.0f);
            p.maxLife = RandRange(0.22f, 0.40f);
            p.scale = RandRange(0.30f, 0.48f);
            int idx = (std::rand() % 9) + 1;
            p.sprite = "smoke_run_0" + std::to_string(idx);
            p.gravity = false;
        }
        p.life = p.maxLife;
        m_particles.push_back(p);
    }
}

void World::SpawnAnimatedFx(float x, float y, const char* prefix, int count, float fps, float scale, float life, bool additive) {
    constexpr size_t kMaxParticles = 320;
    if (!prefix || count <= 0 || m_particles.size() >= kMaxParticles) return;
    Particle p;
    p.x = x;
    p.y = y;
    p.animPrefix = prefix;
    p.animCount = count;
    p.animFps = fps;
    p.animFrame = 0.0f;
    p.sprite = FormatSpriteFrame(prefix, count, 0, true);
    p.scale = scale;
    p.maxLife = life;
    p.life = life;
    p.fadeOut = false;
    p.additive = additive;
    m_particles.push_back(p);
}

void World::SpawnBrickDebris(const GameRect& r) {
    constexpr size_t kMaxParticles = 320;
    for (int i = 0; i < 6; ++i) {
        if (m_particles.size() >= kMaxParticles) break;
        Particle p;
        p.x = r.CenterX() + RandRange(-10.0f, 10.0f);
        p.y = r.CenterY() + RandRange(-6.0f, 6.0f);
        p.vx = RandRange(-140.0f, 140.0f);
        p.vy = RandRange(-220.0f, -50.0f);
        p.angleDeg = RandRange(0.0f, 360.0f);
        p.angularVel = RandRange(-420.0f, 420.0f);
        p.scale = RandRange(0.38f, 0.52f);
        p.maxLife = RandRange(0.45f, 0.72f);
        p.life = p.maxLife;
        p.gravity = true;
        if (r.typeId == 440) {
            p.sprite = "2x_bonus2_brick_debris";
        } else if (r.typeId == 481) {
            p.sprite = "2x_bonus7_brick_part_" + std::to_string((i % 3) + 1);
        } else {
            p.sprite = "2x_brick_debris_0" + std::to_string((i % 3) + 1);
        }
        m_particles.push_back(p);
    }
}

void World::KillHero(const char* sfxName, int deathKind) {
    if (m_hero.dead) return;

    if (m_tuning.invincible) {
        if (deathKind != 4) {
            if (m_hero.invulnTimer <= 0.0f) {
                m_hero.invulnTimer = 0.20f;
                SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 4, false);
            }
            return;
        }
        // Pitfall rescue bounce when Invincible is enabled
        if (m_hero.y1 > m_worldBottom + 120.0f) {
            m_hero.y1 = m_worldBottom + 90.0f;
            m_hero.y2 = m_hero.y1 + m_hero.Height();
            m_hero.vy = -560.0f;
            m_hero.jumpHoldTimer = 0.16f;
            m_hero.onGround = false;
            m_hero.onCeiling = false;
            m_hero.inCannonRectIdx = -1;
            m_hero.cannonFlightRectIdx = -1;
            m_hero.jumpsRemaining = std::max(1, GetMaxAirJumps());
            SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 8, false);
            m_audio.PlaySoundEffect("jump3");
        } else {
            m_hero.y1 = m_worldTop - 750.0f;
            m_hero.y2 = m_hero.y1 + m_hero.Height();
            m_hero.vy = 120.0f;
        }
        m_heroPrevY1 = m_hero.y1;
        return;
    }

    // Exact gameRect::Die (0x53f32): Shield & post-shield invuln / Stickman blink protect against non-pitfall hits!
    if (deathKind != 4) {
        if (m_hero.invulnTimer > 0.0f || m_hero.teleporting) {
            return;
        }
        if (m_hero.hasShield) {
            m_hero.hasShield = false;
            m_hero.invulnTimer = 2.0f;
            m_shieldConsumedFlag = true;
            m_hero.vy = std::min(m_hero.vy, -180.0f);
            SpawnAnimatedFx(m_hero.CenterX(), m_hero.CenterY(), "smoke_small_", 10, 28.0f, 0.55f, 0.36f);
            SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 8, false);
            TriggerShake(5.0f, 0.22f);
            TriggerHitFlash({0.28f, 0.88f, 1.0f, 0.30f}, 0.14f);
            TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 1.0f, 0.48f, {0.28f, 0.92f, 1.0f, 1.0f});
            if (m_juiceEnabled && m_hitstopEnabled) m_hitstopTimer = 0.030f;
            m_audio.PlaySoundEffect("shield_disappear");
            return;
        }
    }

    if (m_juiceEnabled && m_hitstopEnabled) m_hitstopTimer = 0.026f;
    if (m_deathMarkers.size() >= 12) {
        m_deathMarkers.erase(m_deathMarkers.begin());
    }
    m_deathMarkers.push_back({ m_hero.CenterX(), m_hero.CenterY(), deathKind });

    if (m_hero.inBubbleRectIdx >= 0 && m_hero.inBubbleRectIdx < (int)m_rects.size()) {
        auto& b = m_rects[(size_t)m_hero.inBubbleRectIdx];
        b.active = false;
        b.visible = false;
        b.respawnTimer = 3.0f;
    }
    if (m_hero.inUfoRectIdx >= 0 && m_hero.inUfoRectIdx < (int)m_rects.size()) {
        auto& u = m_rects[(size_t)m_hero.inUfoRectIdx];
        u.ufoState = 2;
        u.ufoAnimFrame = 0.0f;
    }
    m_hero.inBubbleRectIdx = -1;
    m_hero.inCannonRectIdx = -1;
    m_hero.cannonFlightRectIdx = -1;
    m_hero.inUfoRectIdx = -1;
    m_hero.iceSubsteps = 0;
    m_hero.isMini = false;
    m_hero.sizeState = 0;
    m_overlapSizePortalIdx = -1;
    m_sizePortalCooldown = 0.0f;
    m_hero.deathKind = deathKind;
    m_hero.deathAnimFrame = 0.0f;
    m_hero.dead = true;
    m_hero.deadTimer = (deathKind == 2 || deathKind == 3) ? 0.50f : 0.44f;
    if (deathKind == 1) {
        SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 14, true);
        TriggerShake(4.5f, 0.20f);
        TriggerHitFlash({1.0f, 0.14f, 0.10f, 0.26f}, 0.12f);
        TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 0.78f, 0.40f, {1.0f, 0.36f, 0.18f, 1.0f});
    } else if (deathKind == 2 || deathKind == 3) {
        SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 6, false);
        TriggerShake(5.5f, 0.25f);
        if (deathKind == 2) {
            TriggerHitFlash({0.42f, 0.85f, 1.0f, 0.30f}, 0.14f);
            TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 0.82f, 0.42f, {0.40f, 0.88f, 1.0f, 1.0f});
        } else {
            TriggerHitFlash({1.0f, 0.42f, 0.12f, 0.28f}, 0.14f);
            TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 0.82f, 0.42f, {1.0f, 0.46f, 0.16f, 1.0f});
        }
    } else {
        TriggerShake(3.0f, 0.15f);
        TriggerHitFlash({0.85f, 0.15f, 0.15f, 0.20f}, 0.10f);
        TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 0.60f, 0.36f, {1.0f, 0.30f, 0.22f, 1.0f});
    }
    m_hero.vx = 0.0f;
    m_hero.vy = 0.0f;
    m_hero.inputVx = 0.0f;
    m_hero.inputActive = false;
    m_hero.wallJumpVx = 0.0f;
    m_hero.dashVx = 0.0f;
    m_hero.dashVy = 0.0f;
    m_hero.teleporting = false;
    m_hero.jumpHoldTimer = 0.0f;
    m_hero.forcedJumpTimer = 0.0f;
    m_hero.onCeiling = false;
    m_hero.onCeilingSubsteps = 0;
    m_hero.onGroundSubsteps = 0;
    m_hero.onWallJumpSubsteps = 0;
    m_hero.onWallSlideSubsteps = 0;
    m_hero.coyoteSubsteps = 0;
    m_hero.saltoRemaining = 0.0f;
    m_hero.surfaceYDir = 1;
    m_hero.gravityDir = 1.0f;
    m_standingRectIdx = -1;
    m_ceilingRectIdx = -1;
    m_wallRectIdx = -1;
    m_deaths++;
    if (deathKind == 2) m_deltaElectricDeaths++;
    else if (deathKind == 3) m_deltaFireDeaths++;

    if (sfxName && std::strcmp(sfxName, "death1") == 0) {
        // Exact gameRect::Die (0x53f48..0x53f6e): Char 0 mixes death1..3 & death_light1..3; others use death_light1..3
        if (m_selectedCharacter == 0 && (std::rand() & 1)) {
            m_audio.PlaySoundVariant(kDeathSfx, 3);
        } else {
            m_audio.PlaySoundVariant(kDeathLightSfx, 3);
        }
    } else if (sfxName && std::strcmp(sfxName, "character_fall1") == 0) {
        m_audio.PlaySoundVariant(kFallSfx, 5);
    } else if (sfxName && std::strcmp(sfxName, "teeth_monster") == 0) {
        m_audio.PlaySoundVariant(kMonsterSfx, 3);
    } else {
        m_audio.PlaySoundEffect(sfxName ? sfxName : "death_light1");
    }
}

void World::GetHeroDimsForSize(int sizeState, float& outW, float& outH) const {
    if (m_isMiniGame) {
        outW = 13.0f;
        outH = 15.0f;
        return;
    }
    const CharacterSpec& cspec = GetCharSpec(m_selectedCharacter);
    if (sizeState < 0) {
        outW = cspec.miniWidth;
        outH = cspec.miniHeight;
    } else if (sizeState > 0) {
        outW = std::round(cspec.width * kHeroGiantScaleMul);
        outH = std::round(cspec.height * kHeroGiantScaleMul);
    } else {
        outW = cspec.width;
        outH = cspec.height;
    }
}

void World::SetHeroSize(int newSizeState, bool silent) {
    newSizeState = std::max(-1, std::min(1, newSizeState));
    if (m_hero.sizeState == newSizeState) return;
    int oldSize = m_hero.sizeState;
    float cx = m_hero.CenterX();
    float bottomY = m_hero.y2;
    float topY = m_hero.y1;
    bool onCeil = m_hero.onCeiling || (m_hero.gravityDir < 0.0f);
    m_hero.sizeState = newSizeState;
    m_hero.isMini = (newSizeState < 0);
    float newW = 0.0f, newH = 0.0f;
    GetHeroDimsForSize(newSizeState, newW, newH);
    m_hero.x1 = cx - newW * 0.5f;
    m_hero.x2 = m_hero.x1 + newW;
    if (onCeil) {
        m_hero.y1 = topY;
        m_hero.y2 = m_hero.y1 + newH;
    } else {
        m_hero.y2 = bottomY;
        m_hero.y1 = m_hero.y2 - newH;
    }

    // Safely depenetrate when growing larger near ceilings/floors/walls
    if (newSizeState > oldSize) {
        for (int iter = 0; iter < 4; ++iter) {
            bool moved = false;
            for (size_t idx : m_solidIndices) {
                const auto& r = m_rects[idx];
                if (!r.active || !r.isSolid) continue;
                if (Overlaps(m_hero.x1 + 0.5f, m_hero.y1 + 0.5f, m_hero.x2 - 0.5f, m_hero.y2 - 0.5f,
                             r.x1, r.y1, r.x2, r.y2)) {
                    float dUp    = m_hero.y2 - r.y1;
                    float dDown  = r.y2 - m_hero.y1;
                    float dLeft  = m_hero.x2 - r.x1;
                    float dRight = r.x2 - m_hero.x1;
                    float minD = std::min(std::min(dUp, dDown), std::min(dLeft, dRight));
                    if (minD == dUp)        { m_hero.y2 = r.y1; m_hero.y1 = m_hero.y2 - newH; }
                    else if (minD == dDown) { m_hero.y1 = r.y2; m_hero.y2 = m_hero.y1 + newH; }
                    else if (minD == dLeft) { m_hero.x2 = r.x1; m_hero.x1 = m_hero.x2 - newW; }
                    else                    { m_hero.x1 = r.x2; m_hero.x2 = m_hero.x1 + newW; }
                    moved = true;
                }
            }
            if (!moved) break;
        }
    }

    m_heroPrevX1 = m_hero.x1;
    m_heroPrevY1 = m_hero.y1;
    if (!silent) {
        SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), (newSizeState > oldSize) ? 12 : 8, false);
        m_audio.PlaySoundEffect((newSizeState > oldSize) ? "max" : "min");
        if (newSizeState > 0) {
            TriggerSquash(1.22f, 1.22f);
            if (m_juiceEnabled) TriggerShake(2.2f, 0.10f);
        }
    }
}

void World::SetHeroMini(bool mini, bool silent) {
    SetHeroSize(mini ? -1 : 0, silent);
}

void World::DebugTriggerBalloonBounce() {
    m_hero.vy = kJumpVel * m_tuning.jumpPowerMul;
    m_hero.jumpHoldTimer = kJumpHoldDuration;
    m_hero.forcedJumpTimer = kJumpHoldDuration;
    m_hero.onGround = false;
    m_hero.onGroundSubsteps = 0;
    m_hero.onCeiling = false;
    m_hero.onCeilingSubsteps = 0;
    m_hero.surfaceJumpUsed = true;
    m_hero.coyoteSubsteps = 0;
    m_hero.didDoubleJump = false;
    m_hero.saltoRemaining = 0.0f;
    m_hero.jumpsRemaining = GetMaxAirJumps();
    m_hero.heroAnimId = 28;
    m_hero.heroAnimFrame = 0.0f;
}

void World::DebugTeleportHero(float cx, float cy) {
    float hw = m_hero.Width();
    float hh = m_hero.Height();
    m_hero.x1 = cx - hw * 0.5f;
    m_hero.y1 = cy - hh * 0.5f;
    m_hero.x2 = m_hero.x1 + hw;
    m_hero.y2 = m_hero.y1 + hh;
    m_heroPrevX1 = m_hero.x1;
    m_heroPrevY1 = m_hero.y1;
    m_hero.vx = 0.0f;
    m_hero.vy = 0.0f;
    m_hero.inputVx = 0.0f;
    m_hero.wallJumpVx = 0.0f;
    m_hero.dashVx = 0.0f;
    m_hero.dashVy = 0.0f;
    m_hero.inBubbleRectIdx = -1;
    m_hero.inCannonRectIdx = -1;
    m_hero.cannonFlightRectIdx = -1;
    m_hero.inUfoRectIdx = -1;
}

void World::CastLaserRay(float ox, float oy, float dx, float dy, float maxDist, float& outX, float& outY) const {
    float bestT = maxDist;
    for (size_t idx : m_solidIndices) {
        const auto& r = m_rects[idx];
        if (!r.active || !r.isSolid) continue;
        if (r.mech == MechType::Laser || r.mech == MechType::Gun || r.mech == MechType::RocketLauncher) continue;
        // Skip only the mount block that literally contains the laser muzzle origin
        if (ox >= r.x1 && ox <= r.x2 && oy >= r.y1 && oy <= r.y2) continue;
        float tmin = 0.0f, tmax = bestT;
        if (std::fabs(dx) < 1e-5f) {
            if (ox < r.x1 || ox > r.x2) continue;
        } else {
            float tx1 = (r.x1 - ox) / dx;
            float tx2 = (r.x2 - ox) / dx;
            if (tx1 > tx2) std::swap(tx1, tx2);
            tmin = std::max(tmin, tx1);
            tmax = std::min(tmax, tx2);
            if (tmin > tmax) continue;
        }
        if (std::fabs(dy) < 1e-5f) {
            if (oy < r.y1 || oy > r.y2) continue;
        } else {
            float ty1 = (r.y1 - oy) / dy;
            float ty2 = (r.y2 - oy) / dy;
            if (ty1 > ty2) std::swap(ty1, ty2);
            tmin = std::max(tmin, ty1);
            tmax = std::min(tmax, ty2);
            if (tmin > tmax) continue;
        }
        if (tmin >= 0.0f && tmin < bestT) {
            bestT = tmin;
        }
    }
    outX = ox + dx * bestT;
    outY = oy + dy * bestT;
}

bool World::SegmentHitsBox(float x1, float y1, float x2, float y2,
                           float bx1, float by1, float bx2, float by2) const {
    float dx = x2 - x1;
    float dy = y2 - y1;
    float tmin = 0.0f, tmax = 1.0f;
    if (std::fabs(dx) < 1e-5f) {
        if (x1 < bx1 || x1 > bx2) return false;
    } else {
        float tx1 = (bx1 - x1) / dx;
        float tx2 = (bx2 - x1) / dx;
        if (tx1 > tx2) std::swap(tx1, tx2);
        tmin = std::max(tmin, tx1);
        tmax = std::min(tmax, tx2);
        if (tmin > tmax) return false;
    }
    if (std::fabs(dy) < 1e-5f) {
        if (y1 < by1 || y1 > by2) return false;
    } else {
        float ty1 = (by1 - y1) / dy;
        float ty2 = (by2 - y1) / dy;
        if (ty1 > ty2) std::swap(ty1, ty2);
        tmin = std::max(tmin, ty1);
        tmax = std::min(tmax, ty2);
        if (tmin > tmax) return false;
    }
    return tmin <= tmax && tmax >= 0.0f && tmin <= 1.0f;
}

void World::Update(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld, bool specialPressed) {
    // Latch jumpPressed & specialPressed BEFORE hitstop and fixed-step accumulator so inputs are never dropped!
    if (!m_hero.dead && !m_levelComplete) {
        if (jumpPressed) {
            m_queuedJumpPress = true;
        }
        if (specialPressed) {
            m_queuedSpecialPress = true;
        }
    }

    // Tactile micro-hitstop on shield break & lethal impact (interactive mode only)
    if (m_hitstopTimer > 0.0f) {
        m_hitstopTimer = std::max(0.0f, m_hitstopTimer - dt);
        if (m_shakeTimer > 0.0f) {
            m_shakeTimer = std::max(0.0f, m_shakeTimer - dt);
            if (m_shakeTimer <= 0.0f) m_shakeMag = 0.0f;
        }
        if (m_hitFlashTimer > 0.0f) {
            m_hitFlashTimer = std::max(0.0f, m_hitFlashTimer - dt);
        }
        if (m_shockTimer > 0.0f) {
            m_shockTimer = std::max(0.0f, m_shockTimer - dt);
        }
        return;
    }

    float speedScale = m_tuning.gameSpeed;
    if (m_timeSlowTimer > 0.0f) {
        m_timeSlowTimer = std::max(0.0f, m_timeSlowTimer - dt);
        speedScale *= 0.50f; // Exact ProcessAllRects (0x5cbf6): SlowMo scales simulation dt by 0.5!
        m_slowMoBlend = std::min(1.0f, m_slowMoBlend + dt * 7.5f);
    } else {
        m_slowMoBlend = std::max(0.0f, m_slowMoBlend - dt * 4.5f);
    }
    if (m_shockTimer > 0.0f) {
        m_shockTimer = std::max(0.0f, m_shockTimer - dt);
    }
    float simDt = dt * speedScale;
    if (speedScale < 0.92f) {
        m_audio.SetMusicPitchScale(std::max(0.65f, 0.56f + 0.44f * speedScale));
    } else if (speedScale > 1.08f) {
        m_audio.SetMusicPitchScale(std::min(1.25f, 1.0f + (speedScale - 1.0f) * 0.25f));
    } else {
        m_audio.SetMusicPitchScale(1.0f);
    }
    m_globalTime += simDt;
    if (m_secretToastTimer > 0.0f) {
        m_secretToastTimer = std::max(0.0f, m_secretToastTimer - dt);
    }
    if (m_shakeTimer > 0.0f) {
        m_shakeTimer = std::max(0.0f, m_shakeTimer - dt);
        if (m_shakeTimer <= 0.0f) m_shakeMag = 0.0f;
    }
    if (m_hitFlashTimer > 0.0f) {
        m_hitFlashTimer = std::max(0.0f, m_hitFlashTimer - dt);
    }

    // Spring-damp procedural squash & stretch cleanly back to (1, 1)
    float sqDecay = 1.0f - std::exp(-16.0f * dt);
    m_squashX += (1.0f - m_squashX) * sqDecay;
    m_squashY += (1.0f - m_squashY) * sqDecay;

    // Update decaying hero afterimage silhouettes
    for (size_t i = 0; i < m_afterimages.size();) {
        m_afterimages[i].life -= simDt;
        if (m_afterimages[i].life <= 0.0f) {
            m_afterimages[i] = m_afterimages.back();
            m_afterimages.pop_back();
        } else {
            ++i;
        }
    }

    UpdateWeather(simDt);

    for (size_t i = 0; i < m_particles.size();) {
        Particle& p = m_particles[i];
        p.life -= simDt;
        if (p.life <= 0.0f) {
            m_particles[i] = m_particles.back();
            m_particles.pop_back();
            continue;
        }
        if (p.gravity) p.vy += 700.0f * simDt;
        p.x += p.vx * simDt;
        p.y += p.vy * simDt;
        p.angleDeg += p.angularVel * simDt;
        if (p.animCount > 1 && !p.animPrefix.empty()) {
            p.animFrame += p.animFps * simDt;
            p.sprite = FormatSpriteFrame(p.animPrefix.c_str(), p.animCount, (int)p.animFrame, true);
        }
        ++i;
    }

    if (m_isMiniGame && m_miniGameVictory) {
        m_miniGameVictoryBlend = std::min(255.0f, m_miniGameVictoryBlend + 100.0f * dt);
        if (m_miniGameVictoryBlend >= 255.0f) {
            if (!m_levelComplete) {
                m_levelComplete = true;
                m_completeTimer = 0.0f;
                RecordGhostSample();
            } else {
                m_completeTimer += dt;
            }
        }
        return;
    }

    if (m_levelComplete) {
        m_completeTimer += dt;
        for (auto& r : m_rects) {
            if (r.kind == RectKind::ExitDoor && r.doorTriggered) {
                r.doorAnimFrame = std::min(28.0f, r.doorAnimFrame + 38.0f * dt);
                float pull = 1.0f - std::exp(-16.0f * dt);
                float dx = (r.centerX - m_hero.CenterX()) * pull;
                float dy = (r.centerY - m_hero.CenterY()) * pull;
                m_hero.x1 += dx; m_hero.x2 += dx;
                m_hero.y1 += dy; m_hero.y2 += dy;
                m_heroPrevX1 = m_hero.x1;
                m_heroPrevY1 = m_hero.y1;
            }
        }
        return;
    }

    if (m_hero.dead) {
        m_hero.deadTimer -= dt;
        m_hero.deathAnimFrame += 30.0f * dt;
        if (m_hero.deadTimer <= 0.0f) {
            RestartLevel();
        }
        return;
    }

    m_levelTime += simDt;

    m_physAccum += simDt;
    int physSteps = 0;
    const CharacterSpec& cspec = GetCharSpec(m_selectedCharacter);
    while (m_physAccum >= kFixedDt && physSteps < 6) {
        ++physSteps;
        // Snapshot pre-step positions & angles for smooth high-refresh visual interpolation
        m_heroPrevX1 = m_hero.x1;
        m_heroPrevY1 = m_hero.y1;
        for (size_t idx : m_mechIndices) {
            GameRect& r = m_rects[idx];
            r.renderPrevX1 = r.x1;
            r.renderPrevY1 = r.y1;
            r.renderPrevRawX1 = r.rawX1;
            r.renderPrevRawY1 = r.rawY1;
            r.renderPrevRawX2 = r.rawX2;
            r.renderPrevRawY2 = r.rawY2;
            r.renderPrevAimAngle = r.curAimAngle;
            r.renderPrevMechTimer = r.mechTimer;
        }
        for (size_t idx : m_parentedIndices) {
            GameRect& r = m_rects[idx];
            r.renderPrevX1 = r.x1;
            r.renderPrevY1 = r.y1;
            r.renderPrevRawX1 = r.rawX1;
            r.renderPrevRawY1 = r.rawY1;
            r.renderPrevRawX2 = r.rawX2;
            r.renderPrevRawY2 = r.rawY2;
        }
        for (auto& p : m_projectiles) {
            p.prevX = p.x;
            p.prevY = p.y;
        }

        bool jPress = m_queuedJumpPress;
        bool sPress = m_queuedSpecialPress;
        m_queuedJumpPress = false;
        m_queuedSpecialPress = false;
        // Exact ProcessKeyboardControls (0x86a10..0x86bd6): runs ONCE per 60Hz frame before ProcessAllRects!
        // Steps inputVx by +/-90 px/s per frame (reaches +/-350*speedMul in 4 frames), or syncs inputVx = base vx on release.
        const float maxRun = kMaxRunSpeed * cspec.speedMul * m_tuning.runSpeedMul;
        const float dpadAccel = kDpadAccelPerFrame * std::max(1.0f, m_tuning.runSpeedMul);
        if (!m_isMiniGame && m_hero.inCannonRectIdx < 0) {
            if (moveLeft && !moveRight) {
                m_hero.inputActive = true;
                m_hero.facingRight = false;
                m_hero.inputVx = std::max(-maxRun, m_hero.inputVx - dpadAccel);
            } else if (moveRight && !moveLeft) {
                m_hero.inputActive = true;
                m_hero.facingRight = true;
                m_hero.inputVx = std::min(maxRun, m_hero.inputVx + dpadAccel);
            } else {
                m_hero.inputActive = false;
                float envMul = 1.0f;
                if (m_hero.sizeState < 0)      envMul *= 1.50f;
                else if (m_hero.sizeState > 0) envMul *= 0.86f;
                if (m_hero.inWater) envMul *= 0.33f;
                if (m_hero.inSand)  envMul *= 0.50f;
                float baseVx = (envMul > 0.01f) ? (m_hero.vx / envMul) : m_hero.vx;
                m_hero.inputVx = std::max(-maxRun, std::min(maxRun, baseVx));
            }
        }
        for (size_t idx : m_mechIndices) {
            if (m_rects[idx].fallenTouchFrames > 0) m_rects[idx].fallenTouchFrames--;
        }
        const float subDt = kFixedDt / 6.0f;
        for (int s = 0; s < 6; ++s) {
            StepFixed(subDt, moveLeft, moveRight, jPress, jumpHeld, sPress);
            jPress = false;
            sPress = false;
            if (m_hero.dead || m_levelComplete) break;
        }
        if (!m_hero.dead && !m_levelComplete) {
            UpdateHeroAnimation(kFixedDt);
            // Sample 30Hz Speedrun PB Ghost trajectory
            m_ghostSampleAccum += kFixedDt;
            if (m_ghostSampleAccum >= (1.0f / 30.0f) - 1e-4f) {
                m_ghostSampleAccum = 0.0f;
                RecordGhostSample();
            }
            // Emit glowing kinetic afterimages during dashes, teleports, sky-bursts & cannon flight
            bool highEnergy = (std::fabs(m_hero.dashVx) > 220.0f || std::fabs(m_hero.dashVy) > 260.0f ||
                               m_hero.teleporting || m_hero.cannonFlightRectIdx >= 0);
            if (highEnergy) {
                m_afterimageTimer -= kFixedDt;
                if (m_afterimageTimer <= 0.0f) {
                    m_afterimageTimer = 0.032f;
                    Color4 tint{ 0.45f, 0.92f, 1.0f, 0.52f };
                    if (m_hero.cannonFlightRectIdx >= 0) tint = { 0.45f, 1.0f, 0.48f, 0.56f };
                    else if (m_selectedCharacter == 1)   tint = { 1.0f, 0.42f, 0.16f, 0.56f };
                    else if (m_selectedCharacter == 3)   tint = { 0.35f, 1.0f, 0.35f, 0.54f };
                    else if (m_selectedCharacter == 4)   tint = { 1.0f, 0.88f, 0.25f, 0.56f };
                    else if (m_selectedCharacter == 5)   tint = { 0.35f, 0.88f, 1.0f, 0.60f };
                    SpawnHeroAfterimage(tint, true);
                }
            } else {
                m_afterimageTimer = 0.0f;
            }
        }
        m_physAccum -= kFixedDt;
        if (m_hero.dead || m_levelComplete) {
            if (m_levelComplete) RecordGhostSample();
            m_heroPrevX1 = m_hero.x1;
            m_heroPrevY1 = m_hero.y1;
            m_physAccum = 0.0f;
            break;
        }
    }
    if (m_physAccum >= kFixedDt) {
        m_physAccum = 0.0f; // Prevent physics spiral-of-death after OS stalls
    }
    if (!std::isfinite(m_hero.x1) || !std::isfinite(m_hero.y1) ||
        !std::isfinite(m_hero.vx) || !std::isfinite(m_hero.vy)) {
        RestartLevel();
        return;
    }

    m_renderAlpha = std::max(0.0f, std::min(1.0f, m_physAccum / kFixedDt));

    float interpHeroX1 = m_hero.x1;
    float interpHeroY1 = m_hero.y1;
    if (std::fabs(m_hero.x1 - m_heroPrevX1) < 80.0f && std::fabs(m_hero.y1 - m_heroPrevY1) < 80.0f) {
        interpHeroX1 = m_heroPrevX1 + (m_hero.x1 - m_heroPrevX1) * m_renderAlpha;
        interpHeroY1 = m_heroPrevY1 + (m_hero.y1 - m_heroPrevY1) * m_renderAlpha;
    }
    float interpCX = interpHeroX1 + m_hero.Width() * 0.5f;
    float interpCY = interpHeroY1 + m_hero.Height() * 0.5f;

    if (std::fabs(m_cameraZoom - m_displayZoom) > 0.0005f) {
        float oldZ = m_displayZoom;
        float zLerp = 1.0f - std::exp(-14.0f * dt);
        m_displayZoom += (m_cameraZoom - m_displayZoom) * zLerp;
        if (std::fabs(m_cameraZoom - m_displayZoom) <= 0.0005f) m_displayZoom = m_cameraZoom;
        const float bW = WinPlatform::GetBaseVirtualWidth();
        const float bH = WinPlatform::GetBaseVirtualHeight();
        m_camX += (bW / oldZ - bW / m_displayZoom) * 0.5f;
        m_camY += (bH / oldZ - bH / m_displayZoom) * 0.5f;
    }
    const float camZoom = GetEffectiveZoom();
    float viewW = WinPlatform::GetBaseVirtualWidth() / camZoom;
    float viewH = WinPlatform::GetBaseVirtualHeight() / camZoom;
    // Exact DrawQuestMode (0x86fb2..0x87046): smooth velocity-based camera lead (0.16 * vx, 0.10 * vy)
    float lookX = std::max(-60.0f, std::min(60.0f, m_hero.vx * 0.16f + (m_hero.facingRight ? 18.0f : -18.0f)));
    float lookY = std::max(-48.0f, std::min(48.0f, m_hero.vy * 0.10f));
    float targetCamX = interpCX + lookX - viewW * 0.5f;
    float targetCamY = interpCY + lookY - viewH * 0.5f;
    float lerp = 1.0f - std::exp(-7.5f * dt);
    m_camX += (targetCamX - m_camX) * lerp;
    m_camY += (targetCamY - m_camY) * lerp;

    // Exact ProcessCharacter (0x5bd36..0x5be68): spring-lag Shield & Time-Slow Pixies!
    if (!m_isMiniGame && !m_hero.dead) {
        if (m_hero.hasShield) {
            float tx = interpCX + (m_hero.facingRight ? -15.0f : 15.0f);
            float ty = interpCY - 16.0f;
            float k = 1.0f - std::exp(-8.0f * simDt);
            m_shieldPixX += (tx - m_shieldPixX) * k;
            m_shieldPixY += (ty - m_shieldPixY) * k;
            if (std::fabs(tx - m_shieldPixX) > 1.5f) {
                m_shieldPixFacingRight = (tx > m_shieldPixX);
            }
        }
        if (m_timeSlowTimer > 0.0f) {
            float tx = interpCX + (m_hero.facingRight ? 17.0f : -17.0f);
            float ty = interpCY - 18.0f;
            float k = 1.0f - std::exp(-6.0f * simDt);
            m_timePixX += (tx - m_timePixX) * k;
            m_timePixY += (ty - m_timePixY) * k;
            if (std::fabs(tx - m_timePixX) > 1.5f) {
                m_timePixFacingRight = (tx > m_timePixX);
            }
        }
        if (m_hero.inWater) {
            m_waterBubbleTimer -= simDt;
            if (m_waterBubbleTimer <= 0.0f && m_particles.size() < 320) {
                m_waterBubbleTimer = RandRange(0.22f, 0.36f);
                Particle wb;
                wb.x = interpCX + RandRange(-5.0f, 5.0f);
                wb.y = m_hero.y1 + 2.0f;
                wb.vx = RandRange(-12.0f, 12.0f);
                wb.vy = RandRange(-65.0f, -42.0f);
                wb.scale = RandRange(0.28f, 0.44f);
                wb.maxLife = 0.65f; wb.life = 0.65f;
                wb.sprite = "2x_water_bubble";
                m_particles.push_back(wb);
            }
        } else {
            m_waterBubbleTimer = 0.08f;
        }
    }
}

void World::UpdateMechanics(float dt) {
    m_lasers.clear();

    // Pass 1: Record prevX1/prevY1 and update independent rects' exact ProcessAnimation tracks
    for (size_t i : m_mechIndices) {
        auto& r = m_rects[i];
        r.prevX1 = r.x1;
        r.prevY1 = r.y1;

        // Respawn inactive Balloon & Bubble timers
        if (!r.active) {
            if (r.mech == MechType::Balloon || r.mech == MechType::Bubble) {
                r.respawnTimer -= dt;
                if (r.respawnTimer <= 0.0f) {
                    r.active = true;
                    r.visible = true;
                    r.SetPosition(r.spawnX1, r.spawnY1);
                    r.renderPrevX1 = r.x1;
                    r.renderPrevY1 = r.y1;
                    SpawnBurst(r.CenterX(), r.CenterY(), 4, false);
                }
            }
            continue;
        }
        if (r.portalCooldown > 0.0f) {
            r.portalCooldown = std::max(0.0f, r.portalCooldown - dt);
        }

        // If hero is currently riding inside this Bubble, hero drives its position
        if (r.mech == MechType::Bubble && m_hero.inBubbleRectIdx == (int)i) {
            continue;
        }

        // Exact gameRect::ProcessAnimation (0x0005426c..0x00054842) for non-parented rects
        if (r.parentIdx < 0) {
            if (r.triggerOnApproach && !r.triggered) {
                if (std::fabs(m_hero.CenterX() - r.centerX) < (float)r.trigDistX &&
                    std::fabs(m_hero.CenterY() - r.centerY) < (float)r.trigDistY) {
                    r.triggered = true;
                }
            }

            if (r.triggered) {
                bool linearMoved = false;
                bool loopedX = false;
                bool loopedY = false;
                if (r.moveDurationX > 0.01f && std::fabs(r.moveVelX) > 0.1f) {
                    r.moveTimerX -= dt;
                    if (r.curMoveDirX == 0) r.curMoveDirX = r.moveDirX;
                    if (r.moveTimerX > 0.0f) {
                        r.baseX1 += (float)r.curMoveDirX * r.moveVelX * dt;
                        linearMoved = true;
                    } else if (r.pauseTimerX > 0.0f) {
                        r.pauseTimerX -= dt;
                    } else {
                        if (r.resetOnLoopX) {
                            r.baseX1 = r.spawnRawX1;
                            linearMoved = true;
                            loopedX = true;
                        } else {
                            r.curMoveDirX = -r.curMoveDirX;
                        }
                        r.moveTimerX = r.moveDurationX;
                        r.pauseTimerX = r.movePauseX;
                    }
                }
                if (r.moveDurationY > 0.01f && std::fabs(r.moveVelY) > 0.1f) {
                    r.moveTimerY -= dt;
                    if (r.curMoveDirY == 0) r.curMoveDirY = r.moveDirY;
                    if (r.moveTimerY > 0.0f) {
                        r.baseY1 += (float)r.curMoveDirY * r.moveVelY * dt;
                        linearMoved = true;
                    } else if (r.pauseTimerY > 0.0f) {
                        r.pauseTimerY -= dt;
                    } else {
                        if (r.resetOnLoopY) {
                            r.baseY1 = r.spawnRawY1;
                            linearMoved = true;
                            loopedY = true;
                        } else {
                            r.curMoveDirY = -r.curMoveDirY;
                        }
                        r.moveTimerY = r.moveDurationY;
                        r.pauseTimerY = r.movePauseY;
                    }
                }

                if (r.orbitSpeed > 0.001f && std::fabs(r.orbitRadius) > 0.5f) {
                    r.orbitTime += dt;
                    float ang = r.orbitPendulumMode
                        ? (std::sin(r.orbitTime * r.orbitSpeed * 0.1f) * r.orbitAmp + r.orbitPhase)
                        : (r.orbitTime * r.orbitSpeed * 0.05f + r.orbitPhase);
                    r.SetRawPos1(r.baseX1 + std::sin(ang) * r.orbitRadius,
                                 r.baseY1 + std::cos(ang) * r.orbitRadius);
                } else if (linearMoved) {
                    r.SetRawPos1(r.baseX1, r.baseY1);
                }
                if (loopedX) {
                    r.prevX1 = r.x1;
                    r.renderPrevX1 = r.x1;
                    r.renderPrevRawX1 = r.rawX1;
                    r.renderPrevRawX2 = r.rawX2;
                }
                if (loopedY) {
                    r.prevY1 = r.y1;
                    r.renderPrevY1 = r.y1;
                    r.renderPrevRawY1 = r.rawY1;
                    r.renderPrevRawY2 = r.rawY2;
                }
            }
        }
    }

    // Pass 2: Sync parent-attached children (4 passes for chains up to 3+ deep, e.g. World 3 lvl 107)
    for (int pass = 0; pass < 4; ++pass) {
        for (size_t i : m_parentedIndices) {
            auto& r = m_rects[i];
            if (pass == 0) {
                r.prevX1 = r.x1;
                r.prevY1 = r.y1;
            }
            if (!r.active || r.parentIdx < 0 || r.parentIdx >= (int)m_rects.size()) continue;
            const GameRect& par = m_rects[(size_t)r.parentIdx];
            r.SetRawPos1(par.rawX1 + r.parentOffsetX, par.rawY1 + r.parentOffsetY);
        }
    }
    for (size_t i : m_parentedIndices) {
        auto& r = m_rects[i];
        if (!r.active) continue;
        if (std::fabs(r.x1 - r.prevX1) > 80.0f) {
            r.prevX1 = r.x1;
            r.renderPrevX1 = r.x1;
            r.renderPrevRawX1 = r.rawX1;
            r.renderPrevRawX2 = r.rawX2;
        }
        if (std::fabs(r.y1 - r.prevY1) > 80.0f) {
            r.prevY1 = r.y1;
            r.renderPrevY1 = r.y1;
            r.renderPrevRawY1 = r.rawY1;
            r.renderPrevRawY2 = r.rawY2;
        }
    }

    // Shroom Magnet powerup: smoothly pull uncollected mushrooms within 150px toward hero!
    if (m_magnetEnabled && !m_isMiniGame && !m_hero.dead) {
        const float hcx = m_hero.CenterX();
        const float hcy = m_hero.CenterY();
        for (size_t i : m_triggerIndices) {
            auto& r = m_rects[i];
            if (!r.active || r.collected || r.kind != RectKind::Collectible) continue;
            float dx = hcx - r.centerX;
            float dy = hcy - r.centerY;
            float d2 = dx * dx + dy * dy;
            if (d2 > 4.0f && d2 < 150.0f * 150.0f) {
                float d = std::sqrt(d2);
                float step = 340.0f * dt;
                r.SetPosition(r.x1 + (dx / d) * step, r.y1 + (dy / d) * step);
            }
        }
    }

    // Pass 3: Interactive mechanic updates
    for (size_t i : m_mechIndices) {
        auto& r = m_rects[i];
        if (!r.active) continue;

        // Exact FallenBlock (tid=20, 68, 69, 468, ProcessCustom 0x5839a / 0x59198..0x591d4 & 0x5aeaa):
        // Only operates when solid (isPassable==0)! Sinks down at 200 px/s while touched; rises back at 40 px/s to spawnY1!
        if (r.kind == RectKind::CrumbleBlock && r.isSolid) {
            bool heroTouching = (r.fallenTouchFrames > 0) || (m_hero.onGround && m_standingRectIdx == (int)i);
            if (heroTouching) {
                r.SetPosition(r.x1, r.y1 + 200.0f * dt);
            } else if (r.y1 > r.spawnY1) {
                r.SetPosition(r.x1, std::max(r.spawnY1, r.y1 - 40.0f * dt));
            }
        }

        // Exact BreakBrick (tid=15, 440, 481, ProcessCustom 0x59248..0x5941c):
        // Triggered on ANY hero collision; shatters 0.15s later with debris burst & brick_cleave SFX!
        if (r.mech == MechType::BreakBrick && r.brickBreaking) {
            r.brickBreakTimer += dt;
            if (r.brickBreakTimer > 0.15f) {
                r.active = false;
                r.visible = false;
                r.isSolid = false;
                SpawnBrickDebris(r);
                SpawnBurst(r.CenterX(), r.CenterY(), 5, false);
                m_audio.PlaySoundEffect((std::rand() & 1) ? "brick_cleave_v2" : "brick_cleave_v1");
                continue;
            }
        }

        // Exact HeroCannon (tid=739 w3_goodturret, ProcessCustom 0x582ec / 0x5aee4 / 0x59460 / 0x5ad40 / 0x5af96):
        // Phase 1 (cannonHoldTimer > 0): hide hero at center, rotate curAimAngle -= param1 * dt * 0.05.
        // Phase 2 (-0.90 < cannonHoldTimer <= 0): fire hero in 0.90s zero-G ballistic flight at floor(animSpd*20)!
        if (r.mech == MechType::HeroCannon) {
            if (r.cannonCooldown > 0.0f) r.cannonCooldown -= dt;
            float launchSpd = (r.rawAnimSpeed > 1.0f) ? std::floor(r.rawAnimSpeed * 20.0f) : 400.0f;
            if (m_hero.inCannonRectIdx == (int)i) {
                r.cannonHoldTimer -= dt;
                if (r.cannonHoldTimer > 0.0f) {
                    r.curAimAngle = WrapAngle(r.curAimAngle - r.param1 * dt * 0.05f);
                    float hw = m_hero.Width();
                    float hh = m_hero.Height();
                    m_hero.x1 = r.centerX - hw * 0.5f;
                    m_hero.y1 = r.centerY - hh * 0.5f;
                    m_hero.x2 = m_hero.x1 + hw;
                    m_hero.y2 = m_hero.y1 + hh;
                    m_heroPrevX1 = m_hero.x1;
                    m_heroPrevY1 = m_hero.y1;
                } else {
                    m_hero.vx = std::sin(r.curAimAngle) * launchSpd;
                    m_hero.vy = -std::cos(r.curAimAngle) * launchSpd;
                    m_hero.wallJumpVx = 0.0f;
                    m_hero.dashVx = 0.0f;
                    m_hero.dashVy = 0.0f;
                    m_hero.inCannonRectIdx = -1;
                    m_hero.cannonFlightRectIdx = (int)i;
                    m_hero.jumpHoldTimer = -1.0f;
                    m_hero.forcedJumpTimer = 0.0f;
                    m_hero.jumpBufferTimer = 0.0f;
                    m_hero.onGround = false;
                    m_hero.onCeiling = false;
                    m_hero.jumpsRemaining = GetMaxAirJumps();
                    m_hero.heroAnimId = 28;
                    m_hero.heroAnimFrame = 0.0f;
                    r.cannonCooldown = 2.5f;
                    SpawnBurst(r.centerX, r.centerY, 8, false);
                    m_audio.PlaySoundEffect("canon_fire");
                }
            } else if (m_hero.cannonFlightRectIdx == (int)i) {
                r.cannonHoldTimer -= dt;
                if (r.cannonHoldTimer > -0.90f) {
                    m_hero.vx = std::sin(r.curAimAngle) * launchSpd;
                    m_hero.vy = -std::cos(r.curAimAngle) * launchSpd;
                    m_hero.wallJumpVx = 0.0f;
                    m_hero.dashVx = 0.0f;
                    m_hero.dashVy = 0.0f;
                    m_hero.jumpHoldTimer = -1.0f;
                } else {
                    m_hero.cannonFlightRectIdx = -1;
                }
            } else if (m_hero.inCannonRectIdx < 0 && r.cannonCooldown <= 0.0f) {
                float dx = r.centerX - m_hero.CenterX();
                float dy = r.centerY - m_hero.CenterY();
                if (dx * dx + dy * dy <= 960.0f) {
                    if (m_hero.inBubbleRectIdx >= 0 && m_hero.inBubbleRectIdx < (int)m_rects.size()) {
                        auto& b = m_rects[(size_t)m_hero.inBubbleRectIdx];
                        b.active = false;
                        b.visible = false;
                        b.respawnTimer = 3.0f;
                        m_hero.inBubbleRectIdx = -1;
                    }
                    if (m_hero.inUfoRectIdx >= 0 && m_hero.inUfoRectIdx < (int)m_rects.size()) {
                        auto& u = m_rects[(size_t)m_hero.inUfoRectIdx];
                        u.ufoState = 2;
                        u.ufoAnimFrame = 0.0f;
                        m_hero.inUfoRectIdx = -1;
                    }
                    if (std::fabs(r.aimAngle) > 0.01f) r.curAimAngle = r.aimAngle;
                    else if (r.rotated90) r.curAimAngle = r.flipY ? 1.5707963f : -1.5707963f;
                    else r.curAimAngle = r.flipX ? 3.1415926f : 0.0f;
                    m_hero.inCannonRectIdx = (int)i;
                    m_hero.cannonFlightRectIdx = -1;
                    r.cannonHoldTimer = (r.param2 > 1.0f) ? (r.param2 * 0.01f) : 0.8f;
                    m_hero.vx = 0.0f;
                    m_hero.vy = 0.0f;
                    m_hero.inputVx = 0.0f;
                    m_hero.inputActive = false;
                    m_hero.wallJumpVx = 0.0f;
                    m_hero.dashVx = 0.0f;
                    m_hero.dashVy = 0.0f;
                    m_hero.onGround = false;
                    m_hero.onCeiling = false;
                    m_hero.jumpHoldTimer = -1.0f;
                    m_hero.forcedJumpTimer = 0.0f;
                    m_hero.jumpBufferTimer = 0.0f;
                    float hw = m_hero.Width();
                    float hh = m_hero.Height();
                    m_hero.x1 = r.centerX - hw * 0.5f;
                    m_hero.y1 = r.centerY - hh * 0.5f;
                    m_hero.x2 = m_hero.x1 + hw;
                    m_hero.y2 = m_hero.y1 + hh;
                    m_heroPrevX1 = m_hero.x1;
                    m_heroPrevY1 = m_hero.y1;
                }
            }
            continue;
        }

        // Exact Conveyor / Elevator (tid=116, ProcessCustom 0x59b38..0x59bd4 & 0x5b7e0 / 0x5b8e6 / 0x5b996):
        // flipX != 0 forces -|param1| (left); flipX == 0 uses signed param1 directly!
        if (r.mech == MechType::Conveyor) {
            float spd = (std::fabs(r.param1) > 0.1f)
                ? (r.flipX ? -std::fabs(r.param1) : r.param1)
                : (r.flipX ? -100.0f : 100.0f);
            if (!r.rotated90) {
                float dx = 0.0f;
                if (m_hero.onGround && m_standingRectIdx == (int)i) dx = spd * dt;
                else if (m_hero.onCeiling && m_ceilingRectIdx == (int)i) dx = -spd * dt;
                if (std::fabs(dx) > 1e-4f) {
                    float nx1 = m_hero.x1 + dx;
                    float nx2 = m_hero.x2 + dx;
                    bool blocked = false;
                    for (size_t j : m_solidIndices) {
                        if (j == i || !m_rects[j].active || !m_rects[j].isSolid) continue;
                        if (Overlaps(nx1, m_hero.y1 + 1.0f, nx2, m_hero.y2 - 1.0f,
                                     m_rects[j].x1, m_rects[j].y1, m_rects[j].x2, m_rects[j].y2)) {
                            blocked = true;
                            break;
                        }
                    }
                    if (!blocked) {
                        m_hero.x1 = nx1;
                        m_hero.x2 = nx2;
                    }
                }
            } else if (Overlaps(m_hero.x1 - 2.0f, m_hero.y1, m_hero.x2 + 2.0f, m_hero.y2, r.x1, r.y1, r.x2, r.y2)) {
                float dy = (m_hero.CenterX() < r.centerX ? spd : -spd) * dt;
                if (std::fabs(dy) > 1e-4f) {
                    float ny1 = m_hero.y1 + dy;
                    float ny2 = m_hero.y2 + dy;
                    bool blocked = false;
                    for (size_t j : m_solidIndices) {
                        if (j == i || !m_rects[j].active || !m_rects[j].isSolid) continue;
                        if (Overlaps(m_hero.x1 + 1.0f, ny1, m_hero.x2 - 1.0f, ny2,
                                     m_rects[j].x1, m_rects[j].y1, m_rects[j].x2, m_rects[j].y2)) {
                            blocked = true;
                            break;
                        }
                    }
                    if (!blocked) {
                        m_hero.y1 = ny1;
                        m_hero.y2 = ny2;
                    }
                }
            }
        }

        // 1. Exact Bonus 3 ToggleBlock (tid=420, 0x000591da..0x00059210)
        if (r.mech == MechType::ToggleBlock) {
            if (r.rawAnimSpeed > 0.001f) {
                r.mechTimer += r.rawAnimSpeed * dt;
                if (r.mechTimer >= 2.0f) r.mechTimer -= 2.0f;
                r.mechOn = (((int)r.mechTimer % 2) == 1);
                r.isSolid = r.mechOn;
            } else {
                r.mechOn = false;
                r.isSolid = false;
            }
            continue;
        }

        if (r.mech != MechType::Gun && r.mech != MechType::RocketLauncher) {
            r.mechTimer += dt;
        }

        // 2. Continuous LavaPillar (tid=413) / Flamer (tid=260) / Bolter (tid=262, 264):
        // Exact ProcessCustom (0x5a054..0x5a076): always-active lethal hazards (0x240 electric / 0x241 fire)
        if (r.mech == MechType::LavaPillar || r.mech == MechType::Flamer || r.mech == MechType::Bolter) {
            r.mechOn = true;
            r.kind = RectKind::Hazard;
        }
        // 4. Periodic Gun / RocketLauncher (exact ProcessCustom 0x58578..0x58986 & SetupSprites):
        // fireTimer decrements every frame; active within |dx|<=500 && |dy|<=500; tracks hero if param1<100!
        else if (r.mech == MechType::Gun || r.mech == MechType::RocketLauncher) {
            if (m_switchActivated && r.typeId == 494) continue;
            r.mechTimer -= dt;
            float dxH = m_hero.CenterX() - r.centerX;
            float dyH = m_hero.CenterY() - r.centerY;
            if (std::fabs(dxH) <= 500.0f && std::fabs(dyH) <= 500.0f) {
                if (r.param1 < 100.0f) {
                    float targetAng = std::atan2(dyH, dxH);
                    float diff = WrapAngle(targetAng - r.curAimAngle);
                    r.curAimAngle = WrapAngle(r.curAimAngle + diff * std::min(1.0f, dt * 1.0f));
                }
                if (r.mechTimer < 0.0f) {
                    float reload = 2.0f;
                    if (r.typeId == 206) reload = 5.0f;
                    else if (r.typeId == 183) reload = 2.0f;
                    else if (r.typeId == 441 || r.typeId == 494) {
                        reload = (r.rawAnimSpeed > 0.1f) ? (r.rawAnimSpeed * 0.5f) : 2.0f;
                    }
                    r.mechTimer = reload;

                    float dx = std::cos(r.curAimAngle);
                    float dy = std::sin(r.curAimAngle);
                    Projectile proj;
                    float muzzle = (r.typeId == 206) ? 26.0f : 22.0f;
                    proj.x = r.centerX + dx * muzzle;
                    proj.y = r.centerY + dy * muzzle;
                    proj.prevX = proj.x;
                    proj.prevY = proj.y;
                    proj.isRocket = (r.mech == MechType::RocketLauncher);
                    proj.isBonusRocket = (r.typeId == 494);
                    if (r.typeId == 183) {
                        proj.speed = 500.0f; proj.turnRate = 0.0f; proj.life = 3.0f; proj.radius = 6.0f; proj.splashRadius = 18.0f;
                    } else if (r.typeId == 206) {
                        proj.speed = 300.0f; proj.turnRate = 2.0f; proj.life = 7.0f; proj.radius = 8.0f; proj.splashRadius = 18.0f;
                    } else if (r.typeId == 441) {
                        proj.speed = 450.0f; proj.turnRate = 0.0f; proj.life = 3.0f; proj.radius = 6.0f; proj.splashRadius = 21.0f;
                    } else { // tid=494 (Bonus 6 rocket)
                        proj.speed = 450.0f; proj.turnRate = 0.0f; proj.life = 3.0f; proj.radius = 8.0f; proj.splashRadius = 71.0f;
                    }
                    proj.vx = dx * proj.speed;
                    proj.vy = dy * proj.speed;
                    if (r.typeId == 206) proj.sprite = "2x_rocket_rocket";
                    else if (r.typeId == 183) proj.sprite = "2x_w2_gun_fireball_30x30";
                    else proj.sprite = proj.isRocket ? "2x_bonus7_rocket" : "2x_bonus2_gun_bullet";
                    if (m_projectiles.size() < 128) {
                        m_projectiles.push_back(proj);
                    }
                    if (r.typeId == 183 && m_particles.size() < 320) {
                        Particle puff;
                        puff.x = proj.x; puff.y = proj.y;
                        puff.vx = dx * 35.0f; puff.vy = dy * 35.0f;
                        puff.scale = 0.55f; puff.maxLife = 0.25f; puff.life = 0.25f;
                        puff.sprite = "2x_w2_gun_smoke_20x20";
                        m_particles.push_back(puff);
                    } else if (r.typeId == 441 && m_particles.size() < 320) {
                        Particle flash;
                        flash.x = proj.x; flash.y = proj.y;
                        flash.vx = dx * 18.0f; flash.vy = dy * 18.0f;
                        flash.angleDeg = r.curAimAngle * kRadToDeg + 180.0f;
                        flash.scale = 0.52f; flash.maxLife = 0.14f; flash.life = 0.14f;
                        flash.sprite = "2x_bonus2_gun_fire";
                        m_particles.push_back(flash);
                    }
                    const char* sfx = proj.isRocket ? "rocket_fire" : (r.typeId == 441 ? "canon_bonus" : "canon_fire");
                    m_audio.PlaySoundEffect(sfx);
                }
            }
        }
        // 5. World 3 Laser Gun (tid=651, exact ProcessCustom 0x58988..0x58cbe):
        // Activates & charges when hero is within param1+50, beam length = param1*1.8, tracks hero if animSpeed > 0!
        else if (r.mech == MechType::Laser) {
            float range = (std::fabs(r.param1) > 1.0f) ? std::fabs(r.param1) : 250.0f;
            float beamLen = range * 1.8f;
            bool inRange = (std::fabs(m_hero.CenterX() - r.centerX) <= range + 50.0f &&
                            std::fabs(m_hero.CenterY() - r.centerY) <= range + 50.0f);
            if (inRange) {
                r.laserCharge = std::min(1.0f, r.laserCharge + 2.0f * dt);
                if (r.rawAnimSpeed > 0.05f) {
                    float targetAng = std::atan2(m_hero.CenterY() - r.centerY, m_hero.CenterX() - r.centerX);
                    float diff = WrapAngle(targetAng - r.curAimAngle);
                    float maxStep = r.rawAnimSpeed * 0.1f * dt;
                    if (std::fabs(diff) <= maxStep) r.curAimAngle = targetAng;
                    else r.curAimAngle = WrapAngle(r.curAimAngle + (diff > 0.0f ? maxStep : -maxStep));
                }
            } else {
                r.laserCharge = std::max(0.0f, r.laserCharge - 2.0f * dt);
            }
            if (r.laserCharge > 0.15f) {
                float dx = std::cos(r.curAimAngle);
                float dy = std::sin(r.curAimAngle);
                LaserBeam lb;
                lb.x1 = r.centerX + dx * 16.0f;
                lb.y1 = r.centerY + dy * 16.0f;
                CastLaserRay(lb.x1, lb.y1, dx, dy, beamLen, lb.x2, lb.y2);
                lb.warning = (r.laserCharge < 0.85f);
                lb.active = (r.laserCharge >= 0.85f);
                m_lasers.push_back(lb);
            }
        }
        // 6. Sleeping ChasingEnemy (tid=195 & tid=467, exact ProcessCustom 0x58ff4..0x5909e & 0x59624..0x59748):
        // Wakes when |dx|<200 && |dy|<200, steers smoothly via curAimAngle at authored param1 speed, collides with solid walls!
        else if (r.mech == MechType::ChasingEnemy) {
            float dx = m_hero.CenterX() - r.centerX;
            float dy = m_hero.CenterY() - r.centerY;
            if (!r.chasingAwake) {
                if (std::fabs(dx) < 200.0f && std::fabs(dy) < 200.0f) {
                    r.chasingAwake = true;
                    r.curAimAngle = std::atan2(dy, dx);
                    m_audio.PlaySoundEffect("bonus_ufo");
                }
            } else {
                r.chasingBiting = (std::fabs(dx) < 89.0f && std::fabs(dy) < 89.0f);
                float targetAng = std::atan2(dy, dx);
                float diff = WrapAngle(targetAng - r.curAimAngle);
                r.curAimAngle = WrapAngle(r.curAimAngle + diff * std::min(1.0f, dt * 4.2f));

                float spd = (r.param1 > 1.0f) ? r.param1 : (r.typeId == 467 ? 60.0f : 130.0f);
                float stepX = std::cos(r.curAimAngle) * spd * dt;
                float stepY = std::sin(r.curAimAngle) * spd * dt;

                // Slide against solid walls (0xb5 = 1) so chasing monsters never phase through solid blocks!
                float nx1 = r.x1 + stepX;
                bool hitX = false;
                for (size_t j : m_solidIndices) {
                    if (j == i || !m_rects[j].active || !m_rects[j].isSolid) continue;
                    if (Overlaps(nx1 + 4.0f, r.y1 + 4.0f, nx1 + r.Width() - 4.0f, r.y2 - 4.0f,
                                 m_rects[j].x1, m_rects[j].y1, m_rects[j].x2, m_rects[j].y2)) {
                        hitX = true;
                        break;
                    }
                }
                if (!hitX) r.SetPosition(nx1, r.y1);

                float ny1 = r.y1 + stepY;
                bool hitY = false;
                for (size_t j : m_solidIndices) {
                    if (j == i || !m_rects[j].active || !m_rects[j].isSolid) continue;
                    if (Overlaps(r.x1 + 4.0f, ny1 + 4.0f, r.x2 - 4.0f, ny1 + r.Height() - 4.0f,
                                 m_rects[j].x1, m_rects[j].y1, m_rects[j].x2, m_rects[j].y2)) {
                        hitY = true;
                        break;
                    }
                }
                if (!hitY) r.SetPosition(r.x1, ny1);
                r.flipX = (std::cos(r.curAimAngle) > 0.0f);
            }
        }
        // 7. Patrol Monster (if it doesn't already have an authored movement track)
        else if (r.mech == MechType::Monster && r.moveDurationX <= 0.01f && r.moveDurationY <= 0.01f && r.orbitSpeed <= 0.001f) {
            float w = r.Width();
            float step = r.patrolDir * 55.0f * dt;
            float nx1 = r.x1 + step;
            float nx2 = nx1 + w;
            bool blocked = (std::fabs(nx1 - r.spawnX1) > 70.0f);
            if (!blocked) {
                for (size_t j : m_solidIndices) {
                    if (j == i || !m_rects[j].active || !m_rects[j].isSolid) continue;
                    if (Overlaps(nx1, r.y1 + 4.0f, nx2, r.y2 - 4.0f,
                                 m_rects[j].x1, m_rects[j].y1, m_rects[j].x2, m_rects[j].y2)) {
                        blocked = true;
                        break;
                    }
                }
            }
            if (blocked) {
                r.patrolDir = -r.patrolDir;
                r.flipX = (r.spriteName.find("monstr_") != std::string::npos) ? (r.patrolDir > 0.0f) : (r.patrolDir < 0.0f);
            } else {
                r.SetPosition(nx1, r.y1);
            }
        }
        // 8. Bear Trap (tid=196 kapkan, exact ProcessCustom 0x58cc0..0x58df4 & 0x5b27a):
        // Inset hitbox -> >0.1s dwell triggers 25fps snap (7 frames); kills at frame 3 if within 30px; re-arms at frame 6!
        else if (r.mech == MechType::Trap) {
            bool inTrigger = HazardAabbHitsHero(r, m_hero.x1, m_hero.y1, m_hero.x2, m_hero.y2);
            if (inTrigger) {
                r.trapTriggerTimer += dt;
                if (r.trapTriggerTimer > 0.10f && !r.trapTriggered) {
                    r.trapTriggered = true;
                    r.trapKillChecked = false;
                    r.trapAnimFrame = 0.0f;
                    m_audio.PlaySoundEffect("trap");
                }
            } else {
                r.trapTriggerTimer = 0.0f;
            }
            if (r.trapTriggered) {
                r.trapAnimFrame += 25.0f * dt;
                int fi = (int)r.trapAnimFrame;
                if (fi >= 3 && !r.trapKillChecked) {
                    r.trapKillChecked = true;
                    if (std::fabs(m_hero.CenterX() - r.centerX) < 30.0f &&
                        std::fabs(m_hero.CenterY() - r.centerY) < 30.0f) {
                        KillHero("trap");
                        if (m_hero.dead) return;
                    }
                }
                if (fi >= 6) {
                    r.trapTriggered = false;
                    r.trapKillChecked = false;
                    r.trapAnimFrame = 0.0f;
                }
            }
        }
        // 9. Flying Saucer / UFO (tid=179, exact ProcessCustom 0x5974e..0x59820 & 0x5b232..0x5b38c):
        // State 0 captures hero & launches upward; State 1 rides with hero (jumpHoldTimer=0.1s); State 2 animates out on Jump!
        else if (r.mech == MechType::Ufo) {
            if (r.ufoState == 0) {
                if (m_hero.inUfoRectIdx < 0 && m_hero.inBubbleRectIdx < 0 && m_hero.inCannonRectIdx < 0) {
                    float dx = m_hero.CenterX() - r.centerX;
                    float dy = m_hero.CenterY() - r.centerY;
                    if (dx * dx + dy * dy < 32.0f * 32.0f) {
                        r.ufoState = 1;
                        r.ufoAnimFrame = 0.0f;
                        m_hero.inUfoRectIdx = (int)i;
                        m_hero.cannonFlightRectIdx = -1;
                        m_hero.jumpsRemaining = GetMaxAirJumps();
                        m_hero.jumpHoldTimer = kJumpHoldDuration;
                        m_hero.vy = kJumpVel * m_tuning.jumpPowerMul;
                        m_hero.onGround = false;
                        m_hero.onCeiling = false;
                        m_hero.surfaceYDir = 1;
                        m_standingRectIdx = -1;
                        m_ceilingRectIdx = -1;
                        float hw = m_hero.Width();
                        float hh = m_hero.Height();
                        m_hero.x1 = r.centerX - hw * 0.5f;
                        m_hero.y1 = r.centerY - hh * 0.5f;
                        m_hero.x2 = m_hero.x1 + hw;
                        m_hero.y2 = m_hero.y1 + hh;
                        m_heroPrevX1 = m_hero.x1;
                        m_heroPrevY1 = m_hero.y1;
                        r.renderPrevX1 = r.x1;
                        r.renderPrevY1 = r.y1;
                        m_audio.PlaySoundEffect("jump_into_flying_saucer");
                        if (m_particles.size() < 320) {
                            Particle pf;
                            pf.x = r.centerX;
                            pf.y = r.centerY - 12.0f;
                            pf.vx = RandRange(-14.0f, 14.0f);
                            pf.vy = RandRange(-38.0f, -18.0f);
                            pf.scale = 0.42f;
                            pf.maxLife = 0.24f; pf.life = 0.24f;
                            pf.sprite = "2x_w2_ufo_smoke_20x20";
                            m_particles.push_back(pf);
                        }
                    }
                }
            } else if (r.ufoState == 1) {
                r.ufoAnimFrame += 25.0f * dt;
                r.SetPosition(m_hero.CenterX() - r.Width() * 0.5f, m_hero.CenterY() - r.Height() * 0.5f);
                r.curAimAngle = std::max(-0.22f, std::min(0.22f, m_hero.vx * 0.0006f));
                m_hero.jumpHoldTimer = 0.1f;
                m_ufoSmokeTimer -= dt;
                if (m_ufoSmokeTimer <= 0.0f && m_particles.size() < 320) {
                    m_ufoSmokeTimer = 0.07f;
                    Particle sm;
                    sm.x = r.centerX + RandRange(-8.0f, 8.0f);
                    sm.y = r.centerY + 18.0f;
                    sm.vx = -m_hero.vx * 0.08f + RandRange(-12.0f, 12.0f);
                    sm.vy = RandRange(28.0f, 52.0f);
                    sm.scale = RandRange(0.32f, 0.48f);
                    sm.maxLife = 0.28f; sm.life = 0.28f;
                    sm.sprite = "2x_w2_ufo_smoke_20x20";
                    m_particles.push_back(sm);
                }
            } else if (r.ufoState == 2) {
                r.ufoAnimFrame += 25.0f * dt;
                r.SetPosition(r.x1, r.y1 + 24.0f * dt);
                if (r.ufoAnimFrame >= 20.0f) {
                    r.active = false;
                    r.visible = false;
                }
            }
        }
        // 10. Pendulum Axe (harmonic arc around pendulumPivotX, pendulumPivotY)
        else if (r.mech == MechType::PendulumAxe) {
            float curAng = r.pendulumBaseAngle + std::sin(r.mechTimer * 2.2f) * 0.90f;
            float tipX = r.pendulumPivotX + std::cos(curAng) * r.pendulumLength;
            float tipY = r.pendulumPivotY + std::sin(curAng) * r.pendulumLength;
            r.x1 = tipX - 18.0f;
            r.x2 = tipX + 18.0f;
            r.y1 = tipY - 18.0f;
            r.y2 = tipY + 18.0f;
            r.centerX = tipX;
            r.centerY = tipY;
        }
        // 9. SwitchButton disabled deathballs in Bonus 6 lvl209
        else if (m_switchActivated && r.typeId == 488) {
            r.active = false;
            r.visible = false;
        }
        // 10. Reactive perched Bird (tid=204, exact ProcessCustom 0x59560..0x595da, 0x5b4c0, 0x5aca8):
        // Startles when |dx|<100 && |dy|<30, launches away at vx=280..400, vy=-300..-150 with chirp SFX!
        else if (r.mech == MechType::Bird) {
            if (r.birdState == 0) {
                if (std::fabs(r.x1 - m_hero.x1) < 100.0f && std::fabs(r.y1 - m_hero.y1) < 30.0f) {
                    r.birdState = 1;
                    r.birdAnimFrame = 0.0f;
                    float dir = (r.x1 >= m_hero.x1) ? 1.0f : -1.0f;
                    r.vx = dir * RandRange(280.0f, 400.0f);
                    r.vy = RandRange(-300.0f, -150.0f);
                    r.flipX = (r.vx < 0.0f);
                    m_audio.PlaySoundVariant(kBirdSfx, 9, 0.70f);
                }
            } else {
                r.birdAnimFrame += 15.0f * dt;
                r.SetPosition(r.x1 + r.vx * dt, r.y1 + r.vy * dt);
                if (std::fabs(r.x1 - m_hero.x1) > 1200.0f) {
                    r.active = false;
                    r.visible = false;
                }
            }
        }
    }

    // Carry hero along with moving platform/pipe they are standing on, ceiling-clinging to, or wall-clinging to!
    // Guard against vehicles/teleport and check solid blocking so platforms never shove hero deep inside adjacent walls.
    if (m_hero.inCannonRectIdx < 0 && m_hero.cannonFlightRectIdx < 0 &&
        m_hero.inBubbleRectIdx < 0 && m_hero.inUfoRectIdx < 0 && !m_hero.teleporting) {
        int carryIdx = -1;
        if (m_hero.onGround && m_standingRectIdx >= 0 && m_standingRectIdx < (int)m_rects.size()) {
            carryIdx = m_standingRectIdx;
        } else if (m_hero.onCeiling && m_ceilingRectIdx >= 0 && m_ceilingRectIdx < (int)m_rects.size()) {
            carryIdx = m_ceilingRectIdx;
        } else if (m_hero.onWallSlideSubsteps > 0 && m_wallRectIdx >= 0 && m_wallRectIdx < (int)m_rects.size()) {
            carryIdx = m_wallRectIdx;
        }
        if (carryIdx >= 0) {
            const GameRect& plat = m_rects[(size_t)carryIdx];
            if (plat.active) {
                float dx = plat.x1 - plat.prevX1;
                float dy = plat.y1 - plat.prevY1;
                if (std::fabs(dx) > 1e-4f && std::fabs(dx) < 80.0f) {
                    float nx1 = m_hero.x1 + dx;
                    float nx2 = m_hero.x2 + dx;
                    bool blockedX = false;
                    for (size_t j : m_solidIndices) {
                        if ((int)j == carryIdx || !m_rects[j].active || !m_rects[j].isSolid) continue;
                        if (Overlaps(nx1 + 0.5f, m_hero.y1 + 1.0f, nx2 - 0.5f, m_hero.y2 - 1.0f,
                                     m_rects[j].x1, m_rects[j].y1, m_rects[j].x2, m_rects[j].y2)) {
                            blockedX = true;
                            break;
                        }
                    }
                    if (!blockedX) {
                        m_hero.x1 = nx1;
                        m_hero.x2 = nx2;
                    }
                }
                if (std::fabs(dy) > 1e-4f && std::fabs(dy) < 80.0f) {
                    float ny1 = m_hero.y1 + dy;
                    float ny2 = m_hero.y2 + dy;
                    bool blockedY = false;
                    for (size_t j : m_solidIndices) {
                        if ((int)j == carryIdx || !m_rects[j].active || !m_rects[j].isSolid) continue;
                        if (Overlaps(m_hero.x1 + 1.0f, ny1 + 0.5f, m_hero.x2 - 1.0f, ny2 - 0.5f,
                                     m_rects[j].x1, m_rects[j].y1, m_rects[j].x2, m_rects[j].y2)) {
                            blockedY = true;
                            break;
                        }
                    }
                    if (!blockedY) {
                        m_hero.y1 = ny1;
                        m_hero.y2 = ny2;
                    }
                }
            }
        }
    }
}

void World::UpdateProjectiles(float dt) {
    for (size_t i = 0; i < m_projectiles.size();) {
        Projectile& p = m_projectiles[i];
        p.life -= dt;
        // Exact ProcessCustom (0x58eb4..0x58f20): homing rockets (tid=207, 0x1a0=1.0) steer smoothly toward hero!
        if (p.turnRate > 0.001f) {
            float curAng = std::atan2(p.vy, p.vx);
            float tgtAng = std::atan2(m_hero.CenterY() - p.y, m_hero.CenterX() - p.x);
            float diff = WrapAngle(tgtAng - curAng);
            curAng = WrapAngle(curAng + diff * std::min(1.0f, p.turnRate * dt));
            p.vx = std::cos(curAng) * p.speed;
            p.vy = std::sin(curAng) * p.speed;
        }
        p.x += p.vx * dt;
        p.y += p.vy * dt;

        // Rocket exhaust smoke/flame trail (2x_bonus7_rocket_fx_1..2 for Bonus 6, 2x_rocket_fx_1..2 otherwise)
        if (p.isRocket && (std::rand() % 6) == 0 && m_particles.size() < 320) {
            float invSpd = (p.speed > 1.0f) ? (1.0f / p.speed) : (1.0f / 300.0f);
            Particle fx;
            fx.x = p.x - p.vx * invSpd * 14.0f + RandRange(-3.0f, 3.0f);
            fx.y = p.y - p.vy * invSpd * 14.0f + RandRange(-3.0f, 3.0f);
            fx.vx = -p.vx * 0.12f; fx.vy = -p.vy * 0.12f;
            fx.scale = RandRange(0.28f, 0.42f);
            fx.maxLife = 0.18f; fx.life = 0.18f;
            fx.sprite = p.isBonusRocket
                ? ((std::rand() & 1) ? "2x_bonus7_rocket_fx_1" : "2x_bonus7_rocket_fx_2")
                : ((std::rand() & 1) ? "2x_rocket_fx_1" : "2x_rocket_fx_2");
            fx.additive = true;
            m_particles.push_back(fx);
        }

        bool remove = (p.life <= 0.0f);
        bool exploded = false;
        if (!remove && m_hero.inCannonRectIdx < 0) {
            if (Overlaps(p.x - p.radius, p.y - p.radius, p.x + p.radius, p.y + p.radius,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                if (p.isRocket) {
                    SpawnAnimatedFx(p.x, p.y, "2x_w2_explosion_60x60_", 7, 20.0f, 0.65f, 0.35f, true);
                    SpawnBurst(p.x, p.y, 8, false);
                    TriggerShake(4.0f, 0.18f);
                    m_audio.PlaySoundEffect("explosion");
                }
                KillHero(p.isRocket ? "death_fire" : "death1", p.isRocket ? 3 : 1);
                remove = true;
            }
        }
        if (!remove) {
            for (size_t idx : m_solidIndices) {
                auto& r = m_rects[idx];
                if (!r.active || !r.isSolid) continue;
                if (r.mech == MechType::Gun || r.mech == MechType::RocketLauncher) continue;
                if (Overlaps(p.x - p.radius * 0.6f, p.y - p.radius * 0.6f,
                             p.x + p.radius * 0.6f, p.y + p.radius * 0.6f,
                             r.x1, r.y1, r.x2, r.y2)) {
                    if (r.mech == MechType::BreakBrick) {
                        r.active = false;
                        r.visible = false;
                        r.isSolid = false;
                        SpawnBrickDebris(r);
                        SpawnBurst(r.CenterX(), r.CenterY(), 5, false);
                        float d = std::hypot(p.x - m_hero.CenterX(), p.y - m_hero.CenterY());
                        if (d < 520.0f) m_audio.PlaySoundEffect("brick_cleave_v2");
                    } else if (p.isRocket) {
                        SpawnAnimatedFx(p.x, p.y, "2x_w2_explosion_60x60_", 7, 20.0f, 0.65f, 0.35f, true);
                        SpawnBurst(p.x, p.y, 6, false);
                        float d = std::hypot(p.x - m_hero.CenterX(), p.y - m_hero.CenterY());
                        if (d < 420.0f) {
                            TriggerShake(2.8f, 0.14f);
                            m_audio.PlaySoundEffect("explosion");
                        }
                    }
                    exploded = true;
                    remove = true;
                    break;
                }
            }
        }
        // Exact gameRect::Die (0x53ea4..0x53f30): projectile explosion splash kills hero within splashRadius!
        if (exploded && !m_hero.dead && m_hero.inCannonRectIdx < 0 && p.splashRadius > 1.0f) {
            float sdx = p.x - m_hero.CenterX();
            float sdy = p.y - m_hero.CenterY();
            if (sdx * sdx + sdy * sdy < p.splashRadius * p.splashRadius) {
                KillHero(p.isRocket ? "death_fire" : "death1", p.isRocket ? 3 : 1);
            }
        }
        if (remove) {
            m_projectiles[i] = m_projectiles.back();
            m_projectiles.pop_back();
        } else {
            ++i;
        }
    }

    if (m_hero.inCannonRectIdx < 0) {
        for (const auto& lb : m_lasers) {
            if (!lb.active) continue;
            if (SegmentHitsBox(lb.x1, lb.y1, lb.x2, lb.y2,
                               m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("death_electric", 2);
                if (m_hero.dead) return;
            }
        }
    }
}

void World::StepFixed(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld, bool specialPressed) {
    m_physTime += dt;
    if (m_portalCooldown > 0.0f) m_portalCooldown -= dt;

    UpdateMechanics(dt);
    UpdateProjectiles(dt);
    if (m_hero.dead) return;

    UpdateHeroPhysics(dt, moveLeft, moveRight, jumpPressed, jumpHeld, specialPressed);
    ResolveCollisions(dt, moveLeft, moveRight, jumpHeld);
    if (m_hero.inUfoRectIdx >= 0 && m_hero.inUfoRectIdx < (int)m_rects.size()) {
        GameRect& u = m_rects[(size_t)m_hero.inUfoRectIdx];
        if (u.ufoState == 1) {
            u.SetPosition(m_hero.CenterX() - u.Width() * 0.5f, m_hero.CenterY() - u.Height() * 0.5f);
        }
    }
}

void World::PerformCharacterSpecial() {
    if (m_isMiniGame || m_hero.dead || m_hero.inCannonRectIdx >= 0 || m_hero.cannonFlightRectIdx >= 0 || m_hero.inBubbleRectIdx >= 0) return;
    const CharacterSpec& cspec = GetCharSpec(m_selectedCharacter);
    if (m_tuning.noCooldown) m_hero.specialCooldown = 0.0f;
    if (m_hero.specialCooldown > 0.0f) return;

    switch (m_selectedCharacter) {
        case 1: { // Demon: blazing horizontal fire dash (NDK 0x57228, dashVx = +/-1000)
            float dir = m_hero.facingRight ? 1.0f : -1.0f;
            m_hero.dashVx = dir * 1000.0f;
            m_hero.vy = std::min(m_hero.vy, 0.0f);
            m_hero.specialCooldown = cspec.specialCooldown;
            m_hero.dashTrailTimer = 0.0f;
            SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 6, false);
            m_audio.PlaySoundEffect("rocket_fire");
            break;
        }
        case 2: { // Mr. Jario: extra midair flutter boost
            if (!m_hero.onGround && !m_hero.onCeiling) {
                m_hero.jarioFloatTimer = 1.4f;
                m_hero.vy = std::min(m_hero.vy, 20.0f);
                m_hero.specialCooldown = cspec.specialCooldown;
                SpawnBurst(m_hero.CenterX(), m_hero.y2, 4, false);
                m_audio.PlaySoundVariant(kJumpSfx, 5);
            }
            break;
        }
        case 3: { // Slicker: massive upward sky-burst (NDK 0x5739c, dashVy = -2000)
            m_hero.dashVy = -2000.0f;
            m_hero.vy = 0.0f;
            m_hero.onGround = false;
            m_hero.onGroundSubsteps = 0;
            m_hero.onCeiling = false;
            m_hero.onCeilingSubsteps = 0;
            m_hero.coyoteSubsteps = 0;
            m_hero.surfaceJumpUsed = true;
            m_hero.specialCooldown = cspec.specialCooldown;
            m_hero.dashTrailTimer = 0.0f;
            m_hero.heroAnimId = 27;
            m_hero.heroAnimFrame = 0.0f;
            SpawnBurst(m_hero.CenterX(), m_hero.y2, 8, false);
            m_audio.PlaySoundEffect("baloon_pop");
            break;
        }
        case 4: { // Superstar: instant downward slam dive (exact NDK CustomJump 0x5737a: dashVy = +2000, cd=0)
            if (!m_hero.onGround) {
                m_hero.dashVy = 2000.0f;
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.onCeiling = false;
                m_hero.onCeilingSubsteps = 0;
                m_hero.surfaceYDir = 1;
                m_ceilingRectIdx = -1;
                m_hero.specialCooldown = cspec.specialCooldown;
                SpawnBurst(m_hero.CenterX(), m_hero.y1, 5, false);
                m_audio.PlaySoundEffect("jump3");
            }
            break;
        }
        case 5: { // Stickman: exact NDK CustomJump (0x57278..0x57342) wall-phasing blink up to 204px (or 160px open air)
            float dir = m_hero.facingRight ? 1.0f : -1.0f;
            float hw = m_hero.Width();
            float openBestX = m_hero.x1;
            bool hitWall = false;
            float firstWallDist = 999.0f;
            bool hasPhaseTarget = false;
            float phaseTargetX = m_hero.x1;
            for (float dist = 2.0f; dist <= 204.0f; dist += 2.0f) {
                float tx1 = m_hero.x1 + dir * dist;
                float tx2 = tx1 + hw;
                bool blocked = false;
                for (size_t idx : m_solidIndices) {
                    const auto& r = m_rects[idx];
                    if (!r.active || !r.isSolid) continue;
                    if (Overlaps(tx1 + 0.5f, m_hero.y1 + 0.5f, tx2 - 0.5f, m_hero.y2 - 0.5f,
                                 r.x1, r.y1, r.x2, r.y2)) {
                        blocked = true;
                        break;
                    }
                }
                if (!hitWall) {
                    if (blocked) {
                        hitWall = true;
                        firstWallDist = dist;
                    } else if (dist <= 160.0f) {
                        openBestX = tx1;
                    }
                } else if (!blocked && firstWallDist <= 90.0f) {
                    phaseTargetX = tx1;
                    hasPhaseTarget = true;
                    break;
                }
            }
            float bestX = (hasPhaseTarget ? phaseTargetX : openBestX);
            if (std::fabs(bestX - m_hero.x1) > 4.0f) {
                SpawnAnimatedFx(m_hero.CenterX(), m_hero.CenterY(), "hero_appear_bolt_", 5, 28.0f, 0.55f, 0.22f, true);
                m_hero.teleporting = true;
                m_hero.teleportTargetX = bestX;
                m_hero.vx = 0.0f;
                m_hero.vy = 0.0f;
                m_hero.specialCooldown = cspec.specialCooldown;
                m_audio.PlaySoundEffect("teleport_in");
            }
            break;
        }
        case 6: { // Zombie Boy: instant gravity flip on demand
            m_hero.gravityDir = -m_hero.gravityDir;
            m_hero.vy = 200.0f * m_hero.gravityDir;
            m_hero.jumpHoldTimer = -1.0f;
            m_hero.onGround = false;
            m_hero.onGroundSubsteps = 0;
            m_hero.onCeiling = false;
            m_hero.onCeilingSubsteps = 0;
            m_hero.coyoteSubsteps = 0;
            m_hero.surfaceJumpUsed = true;
            m_hero.surfaceYDir = (m_hero.gravityDir > 0.0f) ? 1 : -1;
            m_standingRectIdx = -1;
            m_ceilingRectIdx = -1;
            m_hero.specialCooldown = cspec.specialCooldown;
            SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 5, false);
            m_audio.PlaySoundVariant(kJumpSfx, 5);
            break;
        }
        default:
            break;
    }
    if (m_tuning.noCooldown) m_hero.specialCooldown = 0.0f;
}

void World::UpdateHeroPhysics(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld, bool specialPressed) {
    // Exact gameRect::Process (0x5c3e2..0x5c448) & ProcessCharacter (0x5baf6..0x5bd0e):
    // ALL contact/coyote/environment counters decrement ONCE PER SUBSTEP (360Hz, 6x per 60Hz frame)!
    if (m_hero.onGroundSubsteps > 0)    m_hero.onGroundSubsteps--;
    if (m_hero.onCeilingSubsteps > 0)   m_hero.onCeilingSubsteps--;
    if (m_hero.onWallJumpSubsteps > 0)  m_hero.onWallJumpSubsteps--;
    if (m_hero.onWallSlideSubsteps > 0) m_hero.onWallSlideSubsteps--;
    if (m_hero.coyoteSubsteps > 0)      m_hero.coyoteSubsteps--;
    if (m_hero.iceSubsteps > 0)         m_hero.iceSubsteps--;
    if (m_hero.waterSubsteps > 0)       m_hero.waterSubsteps--;
    if (m_hero.sandSubsteps > 0)        m_hero.sandSubsteps--;
    if (m_hero.forcedJumpTimer > 0.0f)  m_hero.forcedJumpTimer = std::max(0.0f, m_hero.forcedJumpTimer - dt);
    if (m_hero.specialCooldown > 0.0f)  m_hero.specialCooldown = std::max(0.0f, m_hero.specialCooldown - dt);
    if (m_tuning.noCooldown)            m_hero.specialCooldown = 0.0f;
    if (m_hero.invulnTimer > 0.0f)      m_hero.invulnTimer = std::max(0.0f, m_hero.invulnTimer - dt);
    if (m_hero.mushroomHappyTimer > 0.0f) m_hero.mushroomHappyTimer = std::max(0.0f, m_hero.mushroomHappyTimer - dt);
    if (m_hero.saltoRemaining > 0.0f) {
        m_hero.saltoRemaining = std::max(0.0f, m_hero.saltoRemaining - kSaltoAngularVel * dt);
    }

    if (jumpPressed || (m_isMiniGame && jumpHeld && m_hero.onGroundSubsteps > 0)) {
        m_hero.jumpBufferTimer = kJumpBufferTime;
    } else {
        m_hero.jumpBufferTimer -= dt;
    }

    if (specialPressed) {
        PerformCharacterSpecial();
    }

    // Locked inside friendly HeroCannon (tid=739) or in 0.90s ballistic cannon flight (NDK hero[0x74]):
    // cannon drives hero aim & zero-G launch velocity while ResolveCollisions still checks walls/triggers/doors.
    if (m_hero.inCannonRectIdx >= 0 || m_hero.cannonFlightRectIdx >= 0) {
        return;
    }

    // Stickman rapid blink-teleport zip (invulnerable while zipping to verified clear target)
    if (m_hero.teleporting) {
        float dx = m_hero.teleportTargetX - m_hero.x1;
        float step = 1800.0f * dt;
        float hw = m_hero.Width();
        if (std::fabs(dx) <= step) {
            m_hero.x1 = m_hero.teleportTargetX;
            m_hero.x2 = m_hero.x1 + hw;
            m_hero.teleporting = false;
            DepenetrateHeroFromSolids(false);
            m_heroPrevX1 = m_hero.x1;
            m_heroPrevY1 = m_hero.y1;
            SpawnAnimatedFx(m_hero.CenterX(), m_hero.CenterY(), "hero_appear_bolt_", 5, 28.0f, 0.55f, 0.22f, true);
            m_audio.PlaySoundEffect("teleport_out");
        } else {
            m_hero.x1 += (dx > 0.0f ? step : -step);
            m_hero.x2 = m_hero.x1 + hw;
        }
        m_hero.vx = 0.0f;
        m_hero.vy = 0.0f;
        return;
    }

    bool prevWater = m_hero.inWater;
    bool prevSand = m_hero.inSand;

    float hcx = m_hero.CenterX();

    for (size_t idx : m_waterSandIndices) {
        const auto& r = m_rects[idx];
        if (!r.active) continue;
        if (r.mech == MechType::Water) {
            // Exact ProcessCustom (0x5aaf8..0x5ab82): surface inset +29px, extends down by param1, sets timer=15 substeps
            float wy1 = (r.param2 > 100.0f) ? r.y1 : (r.y1 + 29.0f);
            float wy2 = r.y2 + std::max(0.0f, r.param1);
            if (wy2 <= wy1) wy1 = r.y1;
            if (Overlaps(m_hero.x1, m_hero.y1, m_hero.x2, m_hero.y2, r.x1, wy1, r.x2, wy2)) {
                m_hero.waterSubsteps = 15;
            }
        } else if (r.mech == MechType::Sand) {
            // Exact ProcessCustom (0x5ab82..0x5ac28): surface inset +29px, extends down by param1, sets timer=15 substeps
            float sy1 = (r.param2 > 100.0f) ? r.y1 : (r.y1 + 29.0f);
            float sy2 = r.y2 + std::max(0.0f, r.param1);
            if (sy2 <= sy1) sy1 = r.y1;
            if (Overlaps(m_hero.x1, m_hero.y1, m_hero.x2, m_hero.y2, r.x1, sy1, r.x2, sy2)) {
                m_hero.sandSubsteps = 15;
            }
        }
    }

    m_hero.inWater = (m_hero.waterSubsteps > 0);
    m_hero.inSand  = (m_hero.sandSubsteps > 0);

    if (m_hero.inWater && !prevWater) {
        m_audio.PlaySoundVariant(kWaterSfx, 3);
        SpawnAnimatedFx(hcx, m_hero.y2, "2x_water_splash_", 8, 28.0f, 0.50f, 0.30f);
    }
    if (m_hero.inSand && !prevSand) {
        m_audio.PlaySoundVariant(kSandSfx, 3);
        SpawnAnimatedFx(hcx, m_hero.y2, "2x_sand_40x40_splash_", 7, 24.0f, 0.50f, 0.30f);
    }

    if (m_hero.inSand) {
        m_hero.jumpsRemaining = std::max(2, GetMaxAirJumps()); // Exact gameRect::Process (0x0005c538): quicksand restores jumps=2 every substep
    }

    // Validate Bubble capture state (tid=205, 0x5b720)
    if (m_hero.inBubbleRectIdx >= 0) {
        if (m_hero.inBubbleRectIdx >= (int)m_rects.size() || !m_rects[(size_t)m_hero.inBubbleRectIdx].active) {
            m_hero.inBubbleRectIdx = -1;
        }
    }

    if (m_isMiniGame) {
        if (!m_hero.dead && !m_miniGameVictory && m_hero.x1 > m_miniGameMaxX + 200.0f) {
            m_miniGameVictory = true;
            m_audio.PlaySoundEffect("level_finished");
        }
        if (m_hero.x1 < m_hero.spawnX1 + 200.0f) {
            m_miniGameBannerY = std::min(0.0f, m_miniGameBannerY + 100.0f * dt);
        } else {
            m_miniGameBannerY = std::max(-50.0f, m_miniGameBannerY - 100.0f * dt);
        }
        if (!m_hero.onGround && !m_hero.onCeiling) {
            m_miniGameAngle += 360.0f * dt;
        } else {
            m_miniGameAngle = 0.0f;
        }
    } else if (m_selectedCharacter == 7) {
        if (!m_hero.onGround && !m_hero.onCeiling) {
            m_miniGameAngle += (m_hero.facingRight ? 360.0f : -360.0f) * dt;
        } else {
            m_miniGameAngle = 0.0f;
        }
    }

    // Exact gameRect::Process (0x0005c5b2): wallJumpVx *= 0.97 per substep (360Hz), zero below 100
    m_hero.wallJumpVx *= 0.97f;
    if (std::fabs(m_hero.wallJumpVx) < 100.0f) {
        m_hero.wallJumpVx = 0.0f;
    }

    // Demon dashVx (*0.99/substep) & Slicker/Superstar dashVy (*0.98/substep) decay & particle trails
    if (std::fabs(m_hero.dashVx) > 0.0f) {
        m_hero.dashVx *= 0.99f;
        if ((m_hero.inputActive && m_hero.inputVx * m_hero.dashVx < -10.0f) || std::fabs(m_hero.dashVx) < 50.0f) {
            m_hero.dashVx = 0.0f;
        } else if (std::fabs(m_hero.dashVx) > 220.0f) {
            m_hero.dashTrailTimer -= dt;
            if (m_hero.dashTrailTimer <= 0.0f && m_particles.size() < 320) {
                m_hero.dashTrailTimer = 0.025f;
                Particle fx;
                fx.x = m_hero.CenterX() - (m_hero.dashVx > 0.0f ? 8.0f : -8.0f);
                fx.y = m_hero.CenterY() + RandRange(-5.0f, 5.0f);
                fx.vx = -m_hero.dashVx * 0.12f; fx.vy = RandRange(-20.0f, 20.0f);
                fx.scale = RandRange(0.32f, 0.46f);
                fx.maxLife = 0.20f; fx.life = 0.20f;
                fx.sprite = (std::rand() & 1) ? "2x_rocket_fx_1" : "2x_rocket_fx_2";
                fx.additive = true;
                m_particles.push_back(fx);
            }
        }
    }
    if (std::fabs(m_hero.dashVy) > 0.0f) {
        m_hero.dashVy *= 0.98f;
        if (std::fabs(m_hero.dashVy) < 100.0f) {
            m_hero.dashVy = 0.0f;
        } else if (m_selectedCharacter == 3 && m_hero.dashVy < -250.0f) {
            m_hero.dashTrailTimer -= dt;
            if (m_hero.dashTrailTimer <= 0.0f && m_particles.size() < 320) {
                m_hero.dashTrailTimer = 0.022f;
                Particle fx;
                fx.x = m_hero.CenterX() + RandRange(-5.0f, 5.0f);
                fx.y = m_hero.y2;
                fx.vx = RandRange(-25.0f, 25.0f); fx.vy = 60.0f;
                fx.scale = RandRange(0.38f, 0.52f);
                fx.maxLife = 0.26f; fx.life = 0.26f;
                fx.sprite = "b_slicker_smoke";
                m_particles.push_back(fx);
            }
        }
    }

    // Exact environmental horizontal multiplier (Process 0x0005c946..0x0005c9a8): mini 1.5x, water 0.33x, sand 0.50x
    float envMul = 1.0f;
    if (m_hero.sizeState < 0)      envMul *= 1.50f;
    else if (m_hero.sizeState > 0) envMul *= 0.86f;
    if (m_hero.inWater) envMul *= 0.33f;
    if (m_hero.inSand)  envMul *= 0.50f;
    if (m_hero.inBubbleRectIdx >= 0) envMul *= 0.70f;

    auto applyHorizontalVelocity = [&]() {
        if (m_isMiniGame) {
            m_hero.facingRight = true;
            float mgSpd = 290.0f * m_tuning.runSpeedMul;
            m_hero.vx = mgSpd;
            m_hero.inputVx = mgSpd;
            m_hero.wallJumpVx = 0.0f;
            return;
        }
        if (m_hero.inputActive) {
            // Exact gameRect::Process (0x0005c8d8..0x0005c91e):
            // Steering AWAY from wall (same sign as wallJumpVx) immediately cancels wallJumpVx!
            if ((m_hero.inputVx > 0.0f && m_hero.wallJumpVx > 0.0f) ||
                (m_hero.inputVx < 0.0f && m_hero.wallJumpVx < 0.0f)) {
                m_hero.wallJumpVx = 0.0f;
            }
            // Exact 0x0005c920..0x0005c9d4: when clinging to a wall (anim 7/9) with no kick, push gently (signOf(inputVx));
            // otherwise vx = (inputVx + wallJumpVx) * envMul!
            bool wallClingPush = (m_hero.onWallSlideSubsteps > 0 && !m_hero.onGround && !m_hero.onCeiling &&
                                  ((m_hero.onWallRight && moveRight) || (m_hero.onWallLeft && moveLeft)) &&
                                  std::fabs(m_hero.wallJumpVx) < 1.0f);
            if (wallClingPush) {
                float dirSign = (m_hero.inputVx > 0.0f) ? 1.0f : ((m_hero.inputVx < 0.0f) ? -1.0f : 0.0f);
                m_hero.vx = (dirSign + m_hero.wallJumpVx) * envMul;
            } else {
                m_hero.vx = (m_hero.inputVx + m_hero.wallJumpVx) * envMul;
            }
        } else {
            // Exact gameRect::ProcessCharacter (0x0005bab8..0x0005bbd0):
            // No direction key held: wallJumpVx still carries hero; otherwise damp *0.97 (>50) or *0.86 (<=50) per substep!
            if (std::fabs(m_hero.wallJumpVx) > 0.0f) {
                m_hero.vx = m_hero.wallJumpVx * envMul;
            } else {
                float baseDamp = (std::fabs(m_hero.vx) > 50.0f) ? 0.97f : 0.86f;
                if (m_hero.inWater || m_hero.inSand) baseDamp = 0.86f;
                m_hero.vx *= baseDamp;
                if (std::fabs(m_hero.vx) < 1.5f) m_hero.vx = 0.0f;
            }
        }
    };

    applyHorizontalVelocity();

    // Running footsteps (0.27s) & dust puffs (0.12s, exact ProcessCharacter 0x5bee4)
    if (!m_isMiniGame && (m_hero.onGround || m_hero.onCeiling) && std::fabs(m_hero.vx) >= 65.0f) {
        m_hero.footstepTimer -= dt;
        if (m_hero.footstepTimer <= 0.0f) {
            m_hero.footstepTimer = 0.27f;
            const bool grass = ThemeCatalog::GetThemeSpec(GetEffectiveThemeIdx()).grassStep;
            const char* stepSfx = grass ? "run_grass" : "run_solid";
            m_audio.PlaySoundEffect(stepSfx, 0.42f);
        }
        m_runDustTimer -= dt;
        if (m_runDustTimer <= 0.0f && m_particles.size() < 320) {
            m_runDustTimer = 0.12f;
            Particle dust;
            dust.x = m_hero.CenterX() + RandRange(-3.0f, 3.0f);
            dust.y = m_hero.onCeiling ? m_hero.y1 : m_hero.y2;
            dust.vx = -m_hero.vx * 0.12f;
            dust.vy = m_hero.onCeiling ? 18.0f : -18.0f;
            dust.scale = 0.28f;
            dust.maxLife = 0.22f; dust.life = 0.22f;
            dust.sprite = "smoke_run_0" + std::to_string((std::rand() % 9) + 1);
            m_particles.push_back(dust);
        }
    } else {
        m_hero.footstepTimer = 0.08f;
        m_runDustTimer = 0.05f;
    }

    const CharacterSpec& cspecPhys = GetCharSpec(m_selectedCharacter);
    const float heroJumpVel = (m_isMiniGame ? kJumpVel : cspecPhys.jumpVel) * m_tuning.jumpPowerMul;

    // Exact Bubble (tid=205, ProcessCustom 0x59854..0x598a8):
    // Carries hero at vx = param2 + inputVx * 0.1f, vy = -param1 * 0.5f until Jump pops it!
    if (m_hero.inBubbleRectIdx >= 0) {
        auto& b = m_rects[(size_t)m_hero.inBubbleRectIdx];
        if (m_hero.jumpBufferTimer > 0.0f) {
            b.active = false;
            b.visible = false;
            b.respawnTimer = 3.0f;
            m_hero.inBubbleRectIdx = -1;
            m_hero.vy = heroJumpVel;
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.onGround = false;
            m_hero.onGroundSubsteps = 0;
            m_hero.onCeiling = false;
            m_hero.onCeilingSubsteps = 0;
            m_hero.coyoteSubsteps = 0;
            m_hero.surfaceJumpUsed = true;
            m_hero.didDoubleJump = false;
            m_hero.saltoRemaining = 0.0f;
            m_hero.jumpsRemaining = GetMaxAirJumps();
            m_hero.jumpBufferTimer = 0.0f;
            m_hero.heroAnimId = 28;
            m_hero.heroAnimFrame = 0.0f;
            m_deltaJumps++;
            SpawnAnimatedFx(b.CenterX(), b.CenterY(), "2x_bubble_pop_", 3, 18.0f, 0.55f, 0.20f);
            SpawnBurst(b.CenterX(), b.CenterY(), 6, false);
            m_audio.PlaySoundEffect("bubble_pop");
        } else {
            float bvx = b.param2 + m_hero.inputVx * 0.1f;
            float bvy = -b.param1 * 0.5f;
            if (std::fabs(b.param1) < 0.1f && std::fabs(b.param2) < 0.1f) {
                bvy = -70.0f;
            }
            m_hero.vx = bvx;
            m_hero.vy = bvy;
            m_hero.wallJumpVx = 0.0f;
            m_hero.jumpHoldTimer = -1.0f;
            m_hero.forcedJumpTimer = 0.0f;
            m_hero.onGround = false;
            m_hero.jumpsRemaining = GetMaxAirJumps();
            return;
        }
    }

    auto playJumpSound = [&](bool isDouble) {
        if (m_hero.inWater) {
            m_audio.PlaySoundVariant(kWaterSfx, 3);
        } else if (m_hero.inSand) {
            m_audio.PlaySoundVariant(kSandSfx, 3);
        } else if (isDouble) {
            m_audio.PlaySoundVariant(kDblJumpSfx, 4);
            if (m_selectedCharacter == 0 && (std::rand() % 100) < 45) {
                m_audio.PlaySoundVariant(kDblJumpVoiceSfx, 7, 0.72f);
            }
        } else {
            m_audio.PlaySoundVariant(kJumpSfx, 5);
            if (m_selectedCharacter == 0 && (std::rand() % 100) < 35) {
                m_audio.PlaySoundVariant(kJumpVoiceSfx, 7, 0.72f);
            }
        }
    };

    // Exact gameRect::Jump (0x000573e8..0x000576d0)
    if (m_hero.jumpBufferTimer > 0.0f) {
        const bool canWallJump = (!m_isMiniGame && m_hero.onWallJumpSubsteps > 0 &&
                                  m_hero.lastWallNormal != 0 && !m_hero.onGround && !m_hero.onCeiling);
        const bool canSurfaceJump = (m_hero.onGroundSubsteps > 0 || (!m_isMiniGame && m_hero.onCeilingSubsteps > 0) ||
                                     (m_hero.coyoteSubsteps > 0 && !m_hero.surfaceJumpUsed));

        if (m_hero.inUfoRectIdx >= 0) {
            // Exact gameRect::Jump (0x575ec..0x5760e): pressing Jump dismounts the UFO!
            if (m_hero.inUfoRectIdx < (int)m_rects.size()) {
                m_rects[(size_t)m_hero.inUfoRectIdx].ufoState = 2;
                m_rects[(size_t)m_hero.inUfoRectIdx].ufoAnimFrame = 0.0f;
            }
            m_hero.inUfoRectIdx = -1;
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.vy = heroJumpVel;
            m_hero.coyoteSubsteps = 0;
            m_hero.surfaceJumpUsed = true;
            m_hero.didDoubleJump = false;
            m_hero.saltoRemaining = 0.0f;
            m_hero.jumpsRemaining = GetMaxAirJumps();
            m_hero.jumpBufferTimer = 0.0f;
            m_hero.heroAnimId = 28;
            m_hero.heroAnimFrame = 0.0f;
            m_deltaJumps++;
            SpawnAnimatedFx(m_hero.CenterX(), m_hero.y2, "smoke_down_", 9, 32.0f, 0.42f, 0.28f);
            playJumpSound(false);
        } else if (!m_isMiniGame && m_selectedCharacter == 6 && (canSurfaceJump || canWallJump || m_hero.jumpsRemaining > 0)) {
            // Exact Zombie Boy (char 6, NDK 0x575d8): Jump flips gravity (+1 <-> -1)!
            bool fromAir = !canSurfaceJump && !canWallJump;
            m_hero.gravityDir = -m_hero.gravityDir;
            m_hero.vy = 200.0f * m_hero.gravityDir;
            m_hero.jumpHoldTimer = -1.0f;
            m_hero.onGround = false;
            m_hero.onGroundSubsteps = 0;
            m_hero.onCeiling = false;
            m_hero.onCeilingSubsteps = 0;
            m_hero.onWallJumpSubsteps = 0;
            m_hero.onWallSlideSubsteps = 0;
            m_hero.coyoteSubsteps = 0;
            m_hero.surfaceJumpUsed = true;
            m_hero.surfaceYDir = (m_hero.gravityDir > 0.0f) ? 1 : -1;
            m_standingRectIdx = -1;
            m_ceilingRectIdx = -1;
            if (fromAir) {
                m_hero.jumpsRemaining = (m_tuning.airJumps >= 99) ? 99 : std::max(0, m_hero.jumpsRemaining - 1);
            } else {
                m_hero.jumpsRemaining = GetMaxAirJumps();
            }
            m_hero.jumpBufferTimer = 0.0f;
            m_hero.heroAnimId = 27;
            m_hero.heroAnimFrame = 0.0f;
            m_deltaJumps++;
            SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 5, false);
            playJumpSound(fromAir);
        } else if (canWallJump) {
            // Exact gameRect::Jump (0x00057564..0x000575d6):
            // wallJumpVx = ((|inputVx| / 300) * 0.66 + 0.33) * 800 * wallNormal (* 0.75 if mini; 0 for Slicker 0x575b8!)
            if (m_selectedCharacter == 3) {
                m_hero.wallJumpVx = 0.0f;
            } else {
                float refVx = std::fabs(m_hero.inputVx);
                float speedFactor = (refVx / 300.0f) * 0.66f + 0.33f;
                m_hero.wallJumpVx = (float)m_hero.lastWallNormal * kWallJumpBase * speedFactor;
                if (m_hero.sizeState < 0)      m_hero.wallJumpVx *= 0.75f;
                else if (m_hero.sizeState > 0) m_hero.wallJumpVx *= 1.12f;
            }
            m_hero.facingRight = (m_hero.lastWallNormal > 0);
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.vy = heroJumpVel;
            if (m_selectedCharacter == 2) m_hero.jarioFloatTimer = 1.6f;
            m_hero.onWallJumpSubsteps = 0;
            m_hero.onWallSlideSubsteps = 0;
            m_hero.onWallLeft = false;
            m_hero.onWallRight = false;
            m_hero.onCeiling = false;
            m_hero.onCeilingSubsteps = 0;
            m_hero.coyoteSubsteps = 0;
            m_hero.surfaceJumpUsed = true;
            m_hero.surfaceYDir = 1;
            m_standingRectIdx = -1;
            m_ceilingRectIdx = -1;
            m_hero.didDoubleJump = false;
            m_hero.saltoRemaining = 0.0f;
            m_hero.jumpsRemaining = GetMaxAirJumps();
            m_hero.jumpBufferTimer = 0.0f;
            m_hero.heroAnimId = 28;
            m_hero.heroAnimFrame = 0.0f;
            m_deltaJumps++;
            applyHorizontalVelocity();
            TriggerSquash(0.82f, 1.22f);
            SpawnHeroAfterimage({0.55f, 0.90f, 1.0f, 0.42f}, true);
            SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 4, false);
            playJumpSound(false);
        } else if (canSurfaceJump) {
            // Exact gameRect::Jump (0x000574be -> 0x00057622 -> 0x0005754a):
            // Floor, ceiling, or 60-substep (167ms) coyote jump preserves jumpsRemaining=1 (including MiniGame!)
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.vy = heroJumpVel;
            if (m_selectedCharacter == 2) m_hero.jarioFloatTimer = 1.6f;
            m_hero.onGround = false;
            m_hero.onGroundSubsteps = 0;
            m_hero.onCeiling = false;
            m_hero.onCeilingSubsteps = 0;
            m_hero.coyoteSubsteps = 0;
            m_hero.surfaceJumpUsed = true;
            m_hero.surfaceYDir = 1;
            m_standingRectIdx = -1;
            m_ceilingRectIdx = -1;
            m_hero.didDoubleJump = false;
            m_hero.saltoRemaining = 0.0f;
            m_hero.jumpsRemaining = GetMaxAirJumps();
            m_hero.jumpBufferTimer = 0.0f;
            m_hero.heroAnimId = 28;
            m_hero.heroAnimFrame = 0.0f;
            m_deltaJumps++;
            TriggerSquash(0.82f, 1.22f);
            if (!m_isMiniGame) {
                SpawnAnimatedFx(m_hero.CenterX(), m_hero.y2, "smoke_down_", 9, 32.0f, 0.42f, 0.28f);
            }
            playJumpSound(false);
        } else if (m_hero.inSand) {
            // Exact Process (0x5c538) + Jump (0x5764a): quicksand restores jumps=2 every substep
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.vy = heroJumpVel;
            m_hero.onGround = false;
            m_hero.onCeiling = false;
            m_hero.onCeilingSubsteps = 0;
            m_hero.surfaceYDir = 1;
            m_ceilingRectIdx = -1;
            m_hero.didDoubleJump = false;
            m_hero.saltoRemaining = 0.0f;
            m_hero.jumpsRemaining = GetMaxAirJumps();
            m_hero.jumpBufferTimer = 0.0f;
            m_hero.heroAnimId = 28;
            m_hero.heroAnimFrame = 0.0f;
            m_deltaJumps++;
            m_audio.PlaySoundVariant(kSandSfx, 3);
        } else if (m_hero.jumpsRemaining > 0) {
            // Exact gameRect::Jump (0x000574c8..0x00057544 -> 0x000576ba):
            // Air double jump uses full 0.20s hold duration; clears 80px walls in MiniGame (skips salto spin for cube).
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.vy = heroJumpVel;
            if (m_selectedCharacter == 2) m_hero.jarioFloatTimer = 1.6f;
            m_hero.onCeiling = false;
            m_hero.onCeilingSubsteps = 0;
            m_hero.surfaceYDir = 1;
            m_ceilingRectIdx = -1;
            m_hero.didDoubleJump = true;
            m_hero.jumpsRemaining = (m_tuning.airJumps >= 99) ? 99 : std::max(0, m_hero.jumpsRemaining - 1);
            m_hero.jumpBufferTimer = 0.0f;
            m_hero.saltoRemaining = m_isMiniGame ? 0.0f : (2.0f * kPi);
            m_hero.saltoSpinDir = (m_hero.vx < 0.0f) ? -1.0f : 1.0f;
            m_hero.heroAnimId = 27;
            m_hero.heroAnimFrame = 0.0f;
            m_hero.heroFlyVariant = std::rand() % 5;
            m_deltaJumps++;
            TriggerSquash(0.76f, 1.28f);
            SpawnHeroAfterimage({0.62f, 0.94f, 1.0f, 0.50f}, true);
            if (!m_isMiniGame) {
                SpawnAnimatedFx(m_hero.CenterX(), m_hero.y2, "smoke_small_", 10, 34.0f, 0.45f, 0.30f);
            }
            playJumpSound(true);
        }
    }

    // Releasing Jump cancels ONLY jumpHoldTimer (and Jario hover), NEVER forcedJumpTimer (exact 0x5c4f8..0x5c516)!
    if (!jumpHeld && m_hero.inUfoRectIdx < 0 && !m_isMiniGame) {
        if (m_hero.onCeiling && m_selectedCharacter != 6 && m_hero.vy < 0.0f) {
            m_hero.vy = 0.0f;
        }
        m_hero.jumpHoldTimer = -1.0f;
        m_hero.jarioFloatTimer = 0.0f;
    } else if (m_hero.inUfoRectIdx < 0) {
        if (!m_isMiniGame && m_hero.onCeilingSubsteps > 0 && m_selectedCharacter != 6) {
            if (m_hero.jumpHoldTimer <= 0.0f) {
                m_hero.jumpHoldTimer = 0.01f;
            }
        } else if (m_hero.jumpHoldTimer > 0.0f) {
            m_hero.jumpHoldTimer -= dt;
        }
    }

    // Exact gameRect::Process (0x0005c4f8..0x0005c516 -> 0x0005c7a2 -> 0x0005c97c):
    // When jumpHoldTimer > 0 OR forcedJumpTimer > 0, sets vy <= heroJumpVel (-300/-350/-200), then integrates gravity * dt!
    if (m_hero.jumpHoldTimer > 0.0f || m_hero.forcedJumpTimer > 0.0f) {
        m_hero.vy = std::min(m_hero.vy, heroJumpVel);
    }
    {
        const CharacterSpec& cspec = GetCharSpec(m_selectedCharacter);
        float g = (m_isMiniGame ? kMiniGameGravity : cspec.gravity) * m_tuning.gravityMul;
        if (m_hero.sizeState < 0)      g *= 2.0f;
        else if (m_hero.sizeState > 0) g *= 0.85f;
        if (m_hero.inWater) g *= kWaterGravityMul;
        if (m_hero.inSand)  g *= kSandGravityMul;
        m_hero.vy += g * m_hero.gravityDir * dt;
    }

    // Mr. Jario passive hover (NDK 0x5c9e0..0x5cbbc): while holding Jump & descending, clamp vy <= 100!
    if (!m_isMiniGame && m_selectedCharacter == 2 && jumpHeld &&
        m_hero.jarioFloatTimer > 0.0f && !m_hero.onGround && !m_hero.onCeiling && m_hero.vy > 100.0f) {
        m_hero.vy = 100.0f;
        m_hero.jarioFloatTimer = std::max(0.0f, m_hero.jarioFloatTimer - dt);
    }

    // Exact gameRect::ProcessCharacter (0x0005bcbe..0x0005bcde):
    // Side-wall cling activates while actively pushing into the wall (within 3 substeps = 8.3ms of wall contact)!
    bool pressingIntoWall = (m_hero.onWallRight && moveRight) || (m_hero.onWallLeft && moveLeft);
    if (!m_isMiniGame && m_hero.onWallSlideSubsteps > 0 && pressingIntoWall &&
        !m_hero.onGround && !m_hero.onCeiling &&
        m_hero.jumpHoldTimer <= 0.0f && m_hero.forcedJumpTimer <= 0.0f &&
        !m_hero.inWater && !m_hero.inSand) {
        // Exact ProcessCharacter (0x5bcda -> 0x5c370): Slicker (char 3) clings stationary with vy = 0!
        m_hero.vy = (m_selectedCharacter == 3) ? 0.0f : (kWallSlideVy * m_hero.gravityDir);
    }

    // Exact gameRect::Process (0x0005c570..0x0005c5ac & 0x0005c9d8):
    // +/-600 normal, +150 in water, +/-300 for Superstar (char 4)
    float maxFall = m_hero.inWater ? kWaterMaxVy : kMaxVy;
    float maxUp = kMaxVy;
    if (!m_isMiniGame && m_selectedCharacter == 4 && m_hero.dashVy <= 0.0f) {
        maxFall = std::min(maxFall, 300.0f);
        maxUp = 300.0f;
    }
    if (m_hero.vy > maxFall) m_hero.vy = maxFall;
    if (m_hero.vy < -maxUp)  m_hero.vy = -maxUp;
}

void World::ResolveCollisions(float dt, bool moveLeft, bool moveRight, bool jumpHeld) {
    if (m_hero.inCannonRectIdx >= 0 || m_hero.teleporting) return;

    float hw = m_hero.Width();
    float hh = m_hero.Height();

    // Exact Collide (0x56c4c): solidity is strictly r.isSolid (raw.isPassable == 0)!
    auto isSolidRect = [](const GameRect& r) {
        return r.active && r.isSolid;
    };
    auto smashBreakBrickIfGiant = [&](GameRect& r) -> bool {
        if (m_hero.sizeState > 0 && r.mech == MechType::BreakBrick && r.active) {
            r.active = false;
            r.visible = false;
            r.isSolid = false;
            r.brickBreaking = false;
            SpawnBrickDebris(r);
            m_audio.PlaySoundEffect((std::rand() & 1) ? "brick_cleave_v2" : "brick_cleave_v1");
            if (m_juiceEnabled) TriggerShake(2.6f, 0.10f);
            return true;
        }
        return false;
    };

    bool wasGrounded = m_hero.onGround;
    bool wasOnCeiling = m_hero.onCeiling;
    bool wasOnWall = (m_hero.onWallSlideSubsteps > 0 && !wasGrounded && !wasOnCeiling);

    // 1. Horizontal move & collision FIRST (exact gameRect::Process 0x0005c8d4..0x0005c938 + Ice Collide 0x56db8..0x56fe4)
    float totalVx = m_hero.vx + m_hero.dashVx;
    if (m_hero.iceSubsteps > 0 && wasGrounded) {
        float slideSpd = (std::fabs(m_hero.vx) > 149.0f) ? std::fabs(m_hero.vx) : 150.0f;
        totalVx += slideSpd * 0.8f * (m_hero.facingRight ? 1.0f : -1.0f);
    }
    const float impactVx = totalVx;
    m_hero.x1 += totalVx * dt;
    m_hero.x2 = m_hero.x1 + hw;
    m_hero.onWallLeft = false;
    m_hero.onWallRight = false;
    m_wallRectIdx = -1;

    for (size_t i : m_solidIndices) {
        auto& r = m_rects[i];
        if (!isSolidRect(r)) continue;
        if (Overlaps(m_hero.x1, m_hero.y1 + 0.5f, m_hero.x2, m_hero.y2 - 0.5f, r.x1, r.y1, r.x2, r.y2)) {
            float dLeft  = m_hero.x2 - r.x1;
            float dRight = r.x2 - m_hero.x1;
            float dUp    = m_hero.y2 - r.y1;
            float dDown  = r.y2 - m_hero.y1;
            float minX   = std::min(dLeft, dRight);
            float minY   = std::min(dUp, dDown);
            if (minX <= minY + 1.0f || minX < 4.5f) {
                if (smashBreakBrickIfGiant(r)) continue;
                if (r.mech == MechType::BreakBrick) r.brickBreaking = true;
                if (r.kind == RectKind::CrumbleBlock) r.fallenTouchFrames = 2;
                if (totalVx > 0.0f && dLeft <= dRight + 2.0f) {
                    m_hero.x2 = r.x1;
                    m_hero.x1 = m_hero.x2 - hw;
                    m_hero.vx = 0.0f;
                    m_hero.wallJumpVx = 0.0f;
                    m_hero.dashVx = 0.0f;
                    m_hero.onWallRight = true;
                    m_hero.onWallJumpSubsteps = 13;
                    m_hero.onWallSlideSubsteps = 3;
                    m_hero.coyoteSubsteps = 60;
                    m_hero.surfaceJumpUsed = false;
                    m_hero.lastWallNormal = -1;
                    m_wallRectIdx = (int)i;
                    if (!m_isMiniGame) m_hero.jumpsRemaining = std::max(m_hero.jumpsRemaining, GetMaxAirJumps());
                    m_hero.saltoRemaining = 0.0f;
                    if (!wasOnWall && !wasGrounded && !wasOnCeiling) {
                        m_hero.heroAnimId = (std::fabs(impactVx) > 70.0f) ? 8 : 7;
                        m_hero.heroAnimFrame = 0.0f;
                        m_audio.PlaySoundVariant(kWallStickSfx, 3);
                    }
                } else if (totalVx < 0.0f && dRight <= dLeft + 2.0f) {
                    m_hero.x1 = r.x2;
                    m_hero.x2 = m_hero.x1 + hw;
                    m_hero.vx = 0.0f;
                    m_hero.wallJumpVx = 0.0f;
                    m_hero.dashVx = 0.0f;
                    m_hero.onWallLeft = true;
                    m_hero.onWallJumpSubsteps = 13;
                    m_hero.onWallSlideSubsteps = 3;
                    m_hero.coyoteSubsteps = 60;
                    m_hero.surfaceJumpUsed = false;
                    m_hero.lastWallNormal = 1;
                    m_wallRectIdx = (int)i;
                    if (!m_isMiniGame) m_hero.jumpsRemaining = std::max(m_hero.jumpsRemaining, GetMaxAirJumps());
                    m_hero.saltoRemaining = 0.0f;
                    if (!wasOnWall && !wasGrounded && !wasOnCeiling) {
                        m_hero.heroAnimId = (std::fabs(impactVx) > 70.0f) ? 8 : 7;
                        m_hero.heroAnimFrame = 0.0f;
                        m_audio.PlaySoundVariant(kWallStickSfx, 3);
                    }
                } else if (minX <= minY) {
                    if (dLeft <= dRight) {
                        m_hero.x2 = r.x1;
                        m_hero.x1 = m_hero.x2 - hw;
                    } else {
                        m_hero.x1 = r.x2;
                        m_hero.x2 = m_hero.x1 + hw;
                    }
                    m_wallRectIdx = (int)i;
                }
            }
        }
    }

    // Only maintain side-wall cling while the player is actively pressing into the wall (exact Collide 0x56eb8!)
    if (!m_hero.onWallLeft && !m_hero.onWallRight && !wasGrounded && !wasOnCeiling) {
        bool checkRight = moveRight;
        bool checkLeft  = moveLeft;
        if (checkRight || checkLeft) {
            for (size_t i : m_solidIndices) {
                auto& r = m_rects[i];
                if (!isSolidRect(r)) continue;
                if (checkRight && Overlaps(m_hero.x2, m_hero.y1 + 2.0f, m_hero.x2 + 1.5f, m_hero.y2 - 2.0f,
                                           r.x1, r.y1, r.x2, r.y2)) {
                    if (smashBreakBrickIfGiant(r)) continue;
                    if (r.mech == MechType::BreakBrick) r.brickBreaking = true;
                    if (r.kind == RectKind::CrumbleBlock) r.fallenTouchFrames = 2;
                    m_hero.onWallRight = true;
                    m_hero.onWallJumpSubsteps = 13;
                    m_hero.onWallSlideSubsteps = 3;
                    m_hero.coyoteSubsteps = 60;
                    m_hero.surfaceJumpUsed = false;
                    m_hero.lastWallNormal = -1;
                    m_wallRectIdx = (int)i;
                    if (!m_isMiniGame) m_hero.jumpsRemaining = std::max(m_hero.jumpsRemaining, GetMaxAirJumps());
                    m_hero.saltoRemaining = 0.0f;
                    if (!wasOnWall) {
                        m_hero.heroAnimId = (std::fabs(impactVx) > 70.0f) ? 8 : 7;
                        m_hero.heroAnimFrame = 0.0f;
                        m_audio.PlaySoundVariant(kWallStickSfx, 3);
                    }
                    break;
                }
                if (checkLeft && Overlaps(m_hero.x1 - 1.5f, m_hero.y1 + 2.0f, m_hero.x1, m_hero.y2 - 2.0f,
                                          r.x1, r.y1, r.x2, r.y2)) {
                    if (smashBreakBrickIfGiant(r)) continue;
                    if (r.mech == MechType::BreakBrick) r.brickBreaking = true;
                    if (r.kind == RectKind::CrumbleBlock) r.fallenTouchFrames = 2;
                    m_hero.onWallLeft = true;
                    m_hero.onWallJumpSubsteps = 13;
                    m_hero.onWallSlideSubsteps = 3;
                    m_hero.coyoteSubsteps = 60;
                    m_hero.surfaceJumpUsed = false;
                    m_hero.lastWallNormal = 1;
                    m_wallRectIdx = (int)i;
                    if (!m_isMiniGame) m_hero.jumpsRemaining = std::max(m_hero.jumpsRemaining, GetMaxAirJumps());
                    m_hero.saltoRemaining = 0.0f;
                    if (!wasOnWall) {
                        m_hero.heroAnimId = (std::fabs(impactVx) > 70.0f) ? 8 : 7;
                        m_hero.heroAnimFrame = 0.0f;
                        m_audio.PlaySoundVariant(kWallStickSfx, 3);
                    }
                    break;
                }
            }
        }
    }

    // 2. Vertical move & collision SECOND (exact 0x0005c546: +130 px/s sink ALWAYS active in quicksand, even while jumping!)
    float moveVy = m_hero.vy + m_hero.dashVy;
    if (m_hero.inSand) {
        moveVy += kSandSinkVy;
    }
    if (!m_isMiniGame && wasOnCeiling && jumpHeld && !m_hero.inWater && m_selectedCharacter != 6) {
        const float ceilJumpVel = GetCharSpec(m_selectedCharacter).jumpVel * m_tuning.jumpPowerMul;
        moveVy = std::min(moveVy, ceilJumpVel);
    }
    m_hero.y1 += moveVy * dt;
    m_hero.y2 = m_hero.y1 + hh;
    m_hero.onGround = false;
    m_hero.onCeiling = false;
    m_standingRectIdx = -1;
    m_ceilingRectIdx = -1;

    for (size_t i : m_solidIndices) {
        auto& r = m_rects[i];
        if (!isSolidRect(r)) continue;
        if (Overlaps(m_hero.x1 + 0.5f, m_hero.y1, m_hero.x2 - 0.5f, m_hero.y2, r.x1, r.y1, r.x2, r.y2)) {
            float dLeft  = m_hero.x2 - r.x1;
            float dRight = r.x2 - m_hero.x1;
            float dUp    = m_hero.y2 - r.y1;
            float dDown  = r.y2 - m_hero.y1;
            float minX   = std::min(dLeft, dRight);
            float minY   = std::min(dUp, dDown);
            if (minX + 1.5f < minY && minY > 4.5f) {
                if (dLeft <= dRight) {
                    m_hero.x2 = r.x1;
                    m_hero.x1 = m_hero.x2 - hw;
                } else {
                    m_hero.x1 = r.x2;
                    m_hero.x2 = m_hero.x1 + hw;
                }
                continue;
            }
            bool resolveTop = (moveVy >= 0.0f) ? (dUp <= dDown + 2.0f) : (dUp + 2.0f < dDown);
            if (smashBreakBrickIfGiant(r)) continue;
            if (r.mech == MechType::BreakBrick) {
                r.brickBreaking = true;
            }
            if (r.kind == RectKind::CrumbleBlock) {
                r.fallenTouchFrames = 2;
            }
            if (resolveTop) {
                m_hero.y2 = r.y1;
                m_hero.y1 = m_hero.y2 - hh;
                m_hero.vy = 0.0f;
                if (m_hero.dashVy > 0.0f) m_hero.dashVy = 0.0f;
                m_hero.onGround = true;
                m_hero.onGroundSubsteps = 6;
                m_hero.coyoteSubsteps = 60;
                m_hero.surfaceJumpUsed = false;
                m_hero.onCeiling = false;
                m_hero.onCeilingSubsteps = 0;
                m_hero.surfaceYDir = 1;
                m_hero.didDoubleJump = false;
                m_hero.saltoRemaining = 0.0f;
                m_hero.jarioFloatTimer = 0.0f;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_standingRectIdx = (int)i;

                if (!wasGrounded) {
                    m_hero.heroAnimId = 5; // shlepok landing squash
                    m_hero.heroAnimFrame = 0.0f;
                    TriggerSquash(1.26f, 0.76f);
                    if (!m_isMiniGame) {
                        SpawnAnimatedFx(m_hero.CenterX(), m_hero.y2, "smoke_land_", 10, 32.0f,
                                        (m_hero.sizeState > 0) ? 0.62f : 0.45f, 0.30f);
                        if (m_hero.sizeState > 0 && m_juiceEnabled) TriggerShake(2.0f, 0.08f);
                    }
                    m_audio.PlaySoundVariant(kLandSfx, 3);
                }
                if (r.mech == MechType::IceBlock) {
                    m_hero.iceSubsteps = 10; // Exact ProcessCustom (0x5945a): hero[0xd8]=1, +9>=0 -> 10 substeps
                }
                if (r.mech == MechType::SwitchButton && !r.buttonPressed) {
                    r.buttonPressed = true;
                    m_switchActivated = true;
                    m_audio.PlaySoundEffect("trap");
                    SpawnBurst(r.CenterX(), r.CenterY(), 6, false);
                }
            } else {
                if (m_hero.inBubbleRectIdx >= 0 && m_hero.inBubbleRectIdx < (int)m_rects.size()) {
                    auto& b = m_rects[(size_t)m_hero.inBubbleRectIdx];
                    b.active = false;
                    b.visible = false;
                    b.respawnTimer = 3.0f;
                    m_hero.inBubbleRectIdx = -1;
                    SpawnAnimatedFx(b.CenterX(), b.CenterY(), "2x_bubble_pop_", 3, 18.0f, 0.55f, 0.20f);
                    SpawnBurst(b.CenterX(), b.CenterY(), 6, false);
                    m_audio.PlaySoundEffect("bubble_pop");
                }
                m_hero.y1 = r.y2;
                m_hero.y2 = m_hero.y1 + hh;
                if (m_hero.dashVy < 0.0f) m_hero.dashVy = 0.0f;
                m_hero.onCeiling = true;
                m_hero.onCeilingSubsteps = 6;
                m_hero.coyoteSubsteps = 60; // Exact Collide (0x56f36 -> 0x56da6): ceiling touch sets coyote=60!
                m_hero.surfaceJumpUsed = false;
                m_hero.surfaceYDir = -1;
                m_hero.didDoubleJump = false;
                m_hero.saltoRemaining = 0.0f;
                m_hero.jarioFloatTimer = 0.0f;
                if (!m_isMiniGame) m_hero.jumpsRemaining = std::max(m_hero.jumpsRemaining, GetMaxAirJumps());
                m_ceilingRectIdx = (int)i;
                if (!jumpHeld || m_selectedCharacter == 6 || m_isMiniGame) {
                    m_hero.vy = 0.0f;
                    if (m_isMiniGame) m_hero.jumpHoldTimer = -1.0f;
                }
                if (!wasOnCeiling) {
                    m_hero.heroAnimId = 5;
                    m_hero.heroAnimFrame = 0.0f;
                    if (!m_isMiniGame) {
                        SpawnAnimatedFx(m_hero.CenterX(), m_hero.y1, "smoke_land_", 10, 32.0f, 0.45f, 0.30f);
                    }
                    m_audio.PlaySoundVariant(kLandSfx, 3);
                }
            }
        }
    }

    // Crush check: if two opposing solid blocks squeeze the hero deeply after MTV resolution, kill hero cleanly instead of teleporting!
    for (size_t idx : m_solidIndices) {
        const auto& r = m_rects[idx];
        if (!isSolidRect(r)) continue;
        if (Overlaps(m_hero.x1 + 3.0f, m_hero.y1 + 3.0f, m_hero.x2 - 3.0f, m_hero.y2 - 3.0f,
                     r.x1, r.y1, r.x2, r.y2)) {
            KillHero("death1", 1);
            if (m_hero.dead) return;
        }
    }

    // Keep captured Bubble centered around hero
    if (m_hero.inBubbleRectIdx >= 0 && m_hero.inBubbleRectIdx < (int)m_rects.size()) {
        auto& b = m_rects[(size_t)m_hero.inBubbleRectIdx];
        if (b.active) {
            b.SetPosition(m_hero.CenterX() - b.Width() * 0.5f, m_hero.CenterY() - b.Height() * 0.5f);
        }
    }

    // 3. Triggers: hazards, circular saws/rollers/deathballs, portals, shrink/grow, balloons, bubbles, traps, collectibles, secrets, exit
    if (m_sizePortalCooldown > 0.0f) m_sizePortalCooldown = std::max(0.0f, m_sizePortalCooldown - dt);
    int touchedSizePortalIdx = -1;
    for (size_t i : m_triggerIndices) {
        auto& r = m_rects[i];
        if (!r.active || r.collected) continue;

        // Exact circular hazard hitbox (saws, spikeballs, deathball tid=488, roller tid=197, flamer 260, bolter 262/264, monstr 173, ladybird 606)
        if (r.isCircularHazard) {
            if (CircleHitsBox(r.centerX, r.centerY, r.hazardRadius,
                              m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                const char* sfx = "death1";
                int dk = 1;
                if (r.mech == MechType::Bolter) { sfx = "death_electric"; dk = 2; }
                else if (r.mech == MechType::Flamer || r.typeId == 173) { sfx = "death_fire"; dk = 3; }
                KillHero(sfx, dk);
                if (m_hero.dead) return;
            }
            continue;
        }
        // Exact World 3 Chainsaw capsule/multi-circle hitbox (tid=736, r=20, 0x5a07c..0x5a17c)
        if (r.mech == MechType::Chainsaw) {
            if (CapsuleHitsBox(r.rawX1, r.rawY1, r.rawX2, r.rawY2, 20.0f,
                               m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("death1", 1);
                if (m_hero.dead) return;
            }
            continue;
        }

        if (!Overlaps(m_hero.x1 + 2.5f, m_hero.y1 + 2.5f, m_hero.x2 - 2.5f, m_hero.y2 - 2.5f,
                      r.x1, r.y1, r.x2, r.y2)) {
            continue;
        }
        if (r.mech == MechType::ShrinkPortal) {
            if (m_tuning.sizeOverride == 0 && (int)i != m_overlapSizePortalIdx) {
                if (m_sizePortalCooldown <= 0.0f) {
                    int nextSz = std::max(-1, m_hero.sizeState - 1);
                    if (nextSz != m_hero.sizeState) {
                        SetHeroSize(nextSz);
                        hw = m_hero.Width();
                        hh = m_hero.Height();
                        m_sizePortalCooldown = 0.35f;
                    }
                    touchedSizePortalIdx = (int)i;
                } else {
                    touchedSizePortalIdx = m_overlapSizePortalIdx;
                }
            } else {
                touchedSizePortalIdx = (int)i;
            }
            continue;
        }
        if (r.mech == MechType::GrowPortal) {
            if (m_tuning.sizeOverride == 0 && (int)i != m_overlapSizePortalIdx) {
                if (m_sizePortalCooldown <= 0.0f) {
                    int nextSz = std::min(1, m_hero.sizeState + 1);
                    if (nextSz != m_hero.sizeState) {
                        SetHeroSize(nextSz);
                        hw = m_hero.Width();
                        hh = m_hero.Height();
                        m_sizePortalCooldown = 0.35f;
                    }
                    touchedSizePortalIdx = (int)i;
                } else {
                    touchedSizePortalIdx = m_overlapSizePortalIdx;
                }
            } else {
                touchedSizePortalIdx = (int)i;
            }
            continue;
        }
        if (r.mech == MechType::Balloon) {
            // Exact ProcessCustom (0x59ab8..0x59ad0): Balloon sets jumpsRemaining=1, Jump(), AND forcedJumpTimer=0.20s!
            r.active = false;
            r.visible = false;
            r.respawnTimer = 2.8f;
            m_hero.vy = (m_isMiniGame ? kJumpVel : GetCharSpec(m_selectedCharacter).jumpVel) * m_tuning.jumpPowerMul;
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.forcedJumpTimer = kJumpHoldDuration;
            m_hero.onGround = false;
            m_hero.onGroundSubsteps = 0;
            m_hero.onCeiling = false;
            m_hero.onCeilingSubsteps = 0;
            m_hero.coyoteSubsteps = 0;
            m_hero.surfaceJumpUsed = true;
            m_hero.didDoubleJump = false;
            m_hero.saltoRemaining = 0.0f;
            m_hero.jumpsRemaining = GetMaxAirJumps();
            m_hero.heroAnimId = 28;
            m_hero.heroAnimFrame = 0.0f;
            m_deltaBalloons++;
            TriggerSquash(0.75f, 1.30f);
            SpawnHeroAfterimage({1.0f, 0.75f, 0.35f, 0.50f}, true);
            SpawnAnimatedFx(r.CenterX(), r.CenterY(), "2x_w2_baloon_30x50_blow_", 6, 22.0f, 0.55f, 0.28f);
            SpawnBurst(r.CenterX(), r.CenterY(), 6, false);
            m_audio.PlaySoundEffect("baloon_pop");
            continue;
        }
        if (r.mech == MechType::Bubble) {
            // Exact ProcessCustom (0x5b720): Bubble captures & floats hero upward until Jump pops it
            if (m_hero.inBubbleRectIdx < 0 && m_hero.inUfoRectIdx < 0 && m_hero.inCannonRectIdx < 0) {
                m_hero.inBubbleRectIdx = (int)i;
                m_hero.cannonFlightRectIdx = -1;
                m_hero.vy = -70.0f;
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.forcedJumpTimer = 0.0f;
                m_hero.onGround = false;
                m_hero.didDoubleJump = false;
                m_hero.saltoRemaining = 0.0f;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_hero.heroAnimId = 26;
                m_hero.heroAnimFrame = 0.0f;
            }
            continue;
        }
        if (r.mech == MechType::Trap) {
            // Handled in UpdateMechanics() with exact 0.10s dwell + frame-3 snap kill (0x58cc0..0x58df4)
            continue;
        }
        if (r.mech == MechType::ChasingEnemy) {
            // Exact ProcessCustom (0x5b870..0x5b96c): lethal only within 30px of center!
            if (std::fabs(m_hero.CenterX() - r.centerX) < 30.0f &&
                std::fabs(m_hero.CenterY() - r.centerY) < 30.0f) {
                r.chasingBiting = true;
                KillHero("bonus_ufo", 1);
                if (m_hero.dead) return;
            }
            continue;
        }
        if (r.mech == MechType::Monster) {
            KillHero("teeth_monster", 1);
            if (m_hero.dead) return;
            continue;
        }
        if (r.kind == RectKind::Hazard) {
            if (r.mech == MechType::PendulumAxe && m_levelTime < 0.75f) continue;
            if (!HazardAabbHitsHero(r, m_hero.x1, m_hero.y1, m_hero.x2, m_hero.y2)) continue;
            const char* sfx = "death1";
            int dk = 1;
            if (r.mech == MechType::Flamer || r.mech == MechType::LavaPillar ||
                r.typeId == 491 || r.typeId == 492) { sfx = "death_fire"; dk = 3; }
            else if (r.mech == MechType::Bolter) { sfx = "death_electric"; dk = 2; }
            KillHero(sfx, dk);
            if (m_hero.dead) return;
            continue;
        } else if (r.kind == RectKind::BouncePad) {
            m_hero.vy = -520.0f * m_tuning.jumpPowerMul;
            m_hero.jumpHoldTimer = 0.12f;
            m_hero.forcedJumpTimer = 0.12f;
            m_hero.onGround = false;
            m_hero.onGroundSubsteps = 0;
            m_hero.didDoubleJump = false;
            m_hero.saltoRemaining = 0.0f;
            m_hero.jumpsRemaining = GetMaxAirJumps();
            m_hero.heroAnimId = 28;
            m_hero.heroAnimFrame = 0.0f;
            m_audio.PlaySoundEffect("jump3");
        } else if (r.kind == RectKind::Portal && r.portalCooldown <= 0.0f && m_portalCooldown <= 0.0f) {
            // Exact ProcessCustom (0x58220..0x58260): circular proximity dx^2 + dy^2 <= 440 (~21px) & 0.70s cooldown!
            float pdx = m_hero.CenterX() - r.centerX;
            float pdy = m_hero.CenterY() - r.centerY;
            if (pdx * pdx + pdy * pdy > 440.0f) continue;
            int targetIdx = r.portalPartnerIdx;
            if (targetIdx < 0 || targetIdx >= (int)m_rects.size()) {
                for (size_t j = 0; j < m_rects.size(); ++j) {
                    if (j != i && m_rects[j].kind == RectKind::Portal && m_rects[j].typeId == r.typeId) {
                        targetIdx = (int)j;
                        break;
                    }
                }
            }
            if (targetIdx >= 0 && targetIdx < (int)m_rects.size()) {
                auto& dst = m_rects[(size_t)targetIdx];
                // Guard against Shroom Magnet dragging a collectible paired as a 1-way portal exit!
                float dstCX = (dst.kind == RectKind::Collectible) ? (dst.spawnX1 + dst.Width() * 0.5f) : dst.CenterX();
                float dstCY = (dst.kind == RectKind::Collectible) ? (dst.spawnY1 + dst.Height() * 0.5f) : dst.CenterY();
                m_hero.cannonFlightRectIdx = -1;
                m_hero.x1 = dstCX - hw * 0.5f;
                m_hero.y1 = dstCY - hh * 0.5f;
                m_hero.x2 = m_hero.x1 + hw;
                m_hero.y2 = m_hero.y1 + hh;
                m_heroPrevX1 = m_hero.x1;
                m_heroPrevY1 = m_hero.y1;
                r.portalCooldown = 0.70f;
                dst.portalCooldown = 0.70f;
                m_portalCooldown = 0.15f;
                m_deltaPortals++;
                SpawnBurst(r.CenterX(), r.CenterY(), 6, false);
                SpawnBurst(dstCX, dstCY, 6, false);
                m_audio.PlaySoundEffect("teleport_in");
                m_audio.PlaySoundEffect("teleport_out");
            }
        } else if (r.kind == RectKind::Collectible) {
            r.collected = true;
            m_collected++;
            m_hero.mushroomHappyTimer = 0.75f;
            if (m_particles.size() < 320) {
                Particle sp;
                sp.x = r.CenterX(); sp.y = r.CenterY();
                sp.vx = 0.0f; sp.vy = -30.0f;
                sp.scale = 0.65f; sp.angularVel = 180.0f;
                sp.maxLife = 0.35f; sp.life = 0.35f;
                sp.sprite = "2x_mushroom_fx";
                sp.additive = true;
                m_particles.push_back(sp);
            }
            m_audio.PlaySoundEffect("take_mushroom");
        } else if (r.kind == RectKind::SecretItem) {
            r.collected = true;
            m_pendingSecretIdx = r.secretIndex;
            m_secretToastTimer = 2.8f;
            m_secretToastSprite = r.spriteName;
            SpawnBurst(r.CenterX(), r.CenterY(), 10, false);
            m_audio.PlaySoundEffect("take_secret");
        } else if (r.kind == RectKind::ExitDoor) {
            // Exact ProcessCustom (0x5a98c..0x5aa64): circular proximity distSq < 1024*0.6 + heroW^2 (~28px)!
            float dx = m_hero.CenterX() - r.centerX;
            float dy = m_hero.CenterY() - r.centerY;
            float rSq = 1024.0f * 0.6f + hw * hw;
            if (dx * dx + dy * dy < rSq) {
                r.doorTriggered = true;
                r.doorAnimFrame = 0.0f;
                m_levelComplete = true;
                m_completeTimer = 0.0f;
                RecordGhostSample();
                m_audio.PlaySoundEffect("level_finished");
                return;
            }
        }
    }
    m_overlapSizePortalIdx = touchedSizePortalIdx;

    if (m_hero.y1 > m_worldBottom + 200.0f || m_hero.y2 < m_worldTop - 800.0f) {
        KillHero("character_fall1", 4);
    }
}

void World::UpdateWeather(float dt) {
    if (m_isMiniGame) return;
    const int effWeather = GetEffectiveWeatherMode();
    m_lastEffectiveWeather = effWeather;
    const float camZoom = GetEffectiveZoom();
    const float viewW = WinPlatform::GetBaseVirtualWidth() / camZoom;
    const float viewH = WinPlatform::GetBaseVirtualHeight() / camZoom;

    // Update storm lightning & thunder timers (visual/audio only)
    if (effWeather == 4) {
        if (m_thunderDelayTimer > 0.0f) {
            m_thunderDelayTimer -= dt;
            if (m_thunderDelayTimer <= 0.0f) {
                m_thunderDelayTimer = 0.0f;
                m_audio.PlaySoundEffect("__thunder_rumble", 0.85f);
            }
        }
        if (m_lightningFlashTimer > 0.0f) {
            m_lightningFlashTimer -= dt;
            if (m_lightningFlashTimer <= 0.0f) {
                m_lightningFlashTimer = 0.0f;
                m_lightningFlash = 0.0f;
                m_lightningBolt.clear();
            } else {
                float t = 1.0f - (m_lightningFlashTimer / 0.26f);
                if (t < 0.28f)      m_lightningFlash = 1.0f - t * 1.1f;
                else if (t < 0.42f) m_lightningFlash = 0.28f;
                else if (t < 0.65f) m_lightningFlash = 0.92f - (t - 0.42f) * 1.2f;
                else                m_lightningFlash = std::max(0.0f, (1.0f - t) / 0.35f * 0.64f);
            }
        } else {
            m_lightningFlash = 0.0f;
        }
        m_lightningCooldown -= dt;
        if (m_lightningCooldown <= 0.0f) {
            TriggerLightning();
        }
    } else if (m_lightningFlashTimer > 0.0f || m_lightningFlash > 0.0f || m_thunderDelayTimer > 0.0f) {
        m_lightningFlash = 0.0f;
        m_lightningFlashTimer = 0.0f;
        m_thunderDelayTimer = 0.0f;
        m_lightningBolt.clear();
    }

    // Advance & cull weather particles (visual-only)
    const size_t curCount = m_weather.size();
    std::vector<WeatherParticle> newSplashes;
    for (size_t i = 0; i < m_weather.size();) {
        WeatherParticle& wp = m_weather[i];
        wp.life -= dt;
        float oldY = wp.y;
        wp.x += wp.vx * dt;
        wp.y += wp.vy * dt;
        wp.angleDeg += wp.angularVel * dt;
        if (wp.kind == 1) {
            // Slanted thunderstorm raindrop: check solid surface impact for splashes
            bool hit = false;
            if (wp.y > m_camY - 20.0f && wp.y < m_camY + viewH + 40.0f) {
                for (size_t si : m_solidIndices) {
                    const auto& r = m_rects[si];
                    if (!r.active || !r.isSolid) continue;
                    if (oldY <= r.y1 + 6.0f && wp.y >= r.y1 && wp.x >= r.x1 && wp.x <= r.x2) {
                        hit = true;
                        wp.y = r.y1;
                        break;
                    }
                }
            }
            if (hit) {
                if (curCount + newSplashes.size() < 96) {
                    int spCount = 2 + (std::rand() & 1);
                    for (int k = 0; k < spCount; ++k) {
                        WeatherParticle sp;
                        sp.kind = 2;
                        sp.x = wp.x;
                        sp.y = wp.y - 1.0f;
                        sp.vx = RandRange(-55.0f, 55.0f);
                        sp.vy = RandRange(-85.0f, -40.0f);
                        sp.life = RandRange(0.16f, 0.28f);
                        sp.scale = 1.0f;
                        sp.color = { 0.82f, 0.94f, 1.0f, 0.88f };
                        newSplashes.push_back(std::move(sp));
                    }
                }
                m_weather[i] = m_weather.back();
                m_weather.pop_back();
                continue;
            }
        } else if (wp.kind == 2) {
            wp.vy += 380.0f * dt;
        } else if (wp.kind == 3) {
            wp.x += std::sin(m_globalTime * 4.2f + wp.angularVel) * 18.0f * dt;
        } else if (wp.isBird) {
            wp.animFrame += 12.0f * dt;
            wp.sprite = FormatSpriteFrame("bird_1_fly_", 7, (int)wp.animFrame, false);
        }
        if (wp.life <= 0.0f) {
            m_weather[i] = m_weather.back();
            m_weather.pop_back();
            continue;
        }
        ++i;
    }
    for (auto& sp : newSplashes) {
        if (m_weather.size() < 100) m_weather.push_back(std::move(sp));
    }

    if (effWeather == 3) return;

    if (effWeather == 4) {
        // Thunderstorm Night Rain streaks
        m_weatherSpawnTimer -= dt;
        if (m_weatherSpawnTimer <= 0.0f) {
            m_weatherSpawnTimer = 0.016f;
            int burst = 2 + (std::rand() & 1);
            for (int k = 0; k < burst && m_weather.size() < 85; ++k) {
                WeatherParticle r;
                r.kind = 1;
                r.x = m_camX + RandRange(-40.0f, viewW + 140.0f);
                r.y = m_camY - RandRange(10.0f, 55.0f);
                r.vx = RandRange(-190.0f, -145.0f);
                r.vy = RandRange(430.0f, 560.0f);
                r.len = RandRange(14.0f, 24.0f);
                r.life = 1.45f;
                r.color = { 0.76f, 0.88f, 1.0f, 0.62f };
                m_weather.push_back(std::move(r));
            }
        }
        return;
    }

    if (effWeather == 5) {
        // Volcanic / Lava Heat rising glowing embers
        m_weatherSpawnTimer -= dt;
        if (m_weatherSpawnTimer <= 0.0f && m_weather.size() < 48) {
            m_weatherSpawnTimer = 0.055f;
            WeatherParticle em;
            em.kind = 3;
            em.x = m_camX + RandRange(-20.0f, viewW + 20.0f);
            em.y = m_camY + RandRange(viewH * 0.45f, viewH + 10.0f);
            em.vx = RandRange(-18.0f, 18.0f);
            em.vy = RandRange(-95.0f, -45.0f);
            em.angularVel = RandRange(0.0f, 6.283f); // phase offset for sway
            em.len = RandRange(2.4f, 4.4f);
            em.life = RandRange(2.4f, 4.4f);
            float warm = RandRange(0.0f, 1.0f);
            em.color = { 1.0f, 0.36f + 0.52f * warm, 0.08f + 0.14f * warm, 0.92f };
            m_weather.push_back(std::move(em));
        }
        return;
    }

    // Spawn gentle world-themed weather particles (exact NDK AddWeatherFX 0x861a4)
    m_weatherSpawnTimer -= dt;
    if (m_weatherSpawnTimer <= 0.0f && m_weather.size() < 26) {
        m_weatherSpawnTimer = (effWeather == 2) ? 0.35f : 0.48f;
        WeatherParticle wp;
        wp.x = m_camX + RandRange(-40.0f, viewW + 40.0f);
        wp.y = m_camY - 25.0f;
        wp.life = RandRange(5.0f, 8.5f);
        if (effWeather == 0) {
            wp.vx = RandRange(-22.0f, 18.0f);
            wp.vy = RandRange(28.0f, 52.0f);
            wp.angularVel = RandRange(-70.0f, 70.0f);
            wp.scale = RandRange(0.30f, 0.45f);
            wp.sprite = "2x_w3_weather_particle_leafs_0" + std::to_string((std::rand() % 3) + 1);
            m_weather.push_back(wp);
        } else if (effWeather == 1) {
            wp.vx = RandRange(-14.0f, 14.0f);
            wp.vy = RandRange(16.0f, 34.0f);
            wp.angularVel = RandRange(-30.0f, 30.0f);
            wp.scale = RandRange(0.24f, 0.38f);
            wp.sprite = "2x_fx_dust";
            m_weather.push_back(wp);
        } else if (effWeather == 2) {
            wp.vx = RandRange(-18.0f, 18.0f);
            wp.vy = RandRange(35.0f, 65.0f);
            wp.angularVel = RandRange(-90.0f, 90.0f);
            wp.scale = RandRange(0.28f, 0.44f);
            wp.sprite = (std::rand() & 1) ? "2x_w3_weather_particle_drop" : "2x_w3_weather_particle_star";
            m_weather.push_back(wp);
        }
    }

    // Occasional crossing ambient bird in World 1 / Tutorial / Leaves mode
    if (effWeather == 0) {
        m_birdSpawnTimer -= dt;
        if (m_birdSpawnTimer <= 0.0f && m_weather.size() < 28) {
            m_birdSpawnTimer = RandRange(7.0f, 14.0f);
            bool fromLeft = (std::rand() & 1) == 0;
            WeatherParticle b;
            b.isBird = true;
            b.x = fromLeft ? (m_camX - 30.0f) : (m_camX + viewW + 30.0f);
            b.y = m_camY + RandRange(35.0f, viewH * 0.45f);
            b.vx = fromLeft ? RandRange(85.0f, 125.0f) : -RandRange(85.0f, 125.0f);
            b.vy = RandRange(-8.0f, 8.0f);
            b.scale = 0.42f;
            b.flipX = !fromLeft;
            b.life = 9.0f;
            b.sprite = "bird_1_fly_01";
            m_weather.push_back(b);
        }
    }
}

void World::UpdateHeroAnimation(float dt) {
    if (m_isMiniGame) return;
    const CharacterSpec& cspec = GetCharSpec(m_selectedCharacter);

    // Exact NDK LoadCharacter(0..6) / SetupSprites(199) / ProcessCharacter / OnEndAnimation state machine
    auto getAnimSpec = [&](int id, int& frames, float& fps, bool& loop) {
        loop = true;
        if (m_selectedCharacter == 0) {
            switch (id) {
                case 0:  frames = 8;  fps = 30.0f; break;                // hero_breath
                case 1:  frames = 12; fps = 20.0f; break;                // hero_go_veryslow
                case 2:  frames = 7;  fps = 50.0f; break;                // hero_go_normal
                case 3:  frames = 4;  fps = 30.0f; break;                // hero_go_fast
                case 4:  frames = 5;  fps = 30.0f; break;                // hero_wall_rest
                case 5:  frames = 10; fps = 41.0f; loop = false; break;  // hero_shlepok
                case 7:  frames = 5;  fps = 50.0f; break;                // hero_wall_left
                case 8:  frames = 4;  fps = 30.0f; loop = false; break;  // hero_wall_left_shlepok
                case 10: frames = 12; fps = 27.0f; loop = false; break;  // hero_salto (idle fidget!)
                case 11: frames = 13; fps = 27.0f; loop = false; break;  // hero_stay_bigeyes
                case 12: frames = 14; fps = 27.0f; loop = false; break;  // hero_stay_std
                case 20: frames = 17; fps = 30.0f; loop = false; break;  // hero_door_exit
                case 26: frames = 11; fps = 30.0f; break;                // 2x_bubble_fly_hero
                case 27: frames = 4;  fps = 50.0f; break;                // hero_fly / fly2..5
                case 28: frames = 3;  fps = 50.0f; loop = false; break;  // hero_gofly
                default: frames = 8;  fps = 30.0f; break;
            }
        } else {
            switch (id) {
                case 0:  frames = cspec.breathFrames; fps = 24.0f; break;
                case 1:
                case 2:
                case 3:  frames = cspec.goFrames; fps = 32.0f; break;
                case 4:  frames = cspec.wallRestFrames; fps = 26.0f; break;
                case 5:  frames = cspec.shlepokFrames; fps = 36.0f; loop = false; break;
                case 7:  frames = cspec.wallFrames; fps = 30.0f; break;
                case 8:  frames = cspec.wallShlepokFrames; fps = 32.0f; loop = false; break;
                case 10:
                case 11:
                case 12: frames = cspec.funFrames; fps = 24.0f; loop = false; break;
                case 20: frames = cspec.doorExitFrames; fps = 30.0f; loop = false; break;
                case 26: frames = cspec.bubbleFrames; fps = 26.0f; break;
                case 27: frames = (m_selectedCharacter == 2 && m_hero.jarioFloatTimer > 0.0f) ? 6 : cspec.flyFrames; fps = 34.0f; break;
                case 28: frames = (cspec.goflyFrames > 0) ? cspec.goflyFrames : cspec.flyFrames; fps = 40.0f; loop = (cspec.goflyFrames == 0); break;
                default: frames = cspec.breathFrames; fps = 24.0f; break;
            }
        }
    };

    const bool onSurface = (m_hero.onGround || m_hero.onCeiling ||
                            m_hero.onGroundSubsteps > 0 || m_hero.onCeilingSubsteps > 0);
    const bool onWall = (!onSurface && m_hero.onWallSlideSubsteps > 0);

    // 1. State selection (exact ProcessCharacter 0x0005bf86..0x0005c352)
    if (m_hero.inBubbleRectIdx >= 0) {
        if (m_hero.heroAnimId != 26) {
            m_hero.heroAnimId = 26;
            m_hero.heroAnimFrame = 0.0f;
        }
    } else if (onWall) {
        if (m_hero.heroAnimId != 7 && m_hero.heroAnimId != 8) {
            m_hero.heroAnimId = 7;
            m_hero.heroAnimFrame = 0.0f;
        }
    } else if (!onSurface) {
        // Airborne: enter anim 28 (hero_gofly) -> OnEndAnimation switches to anim 27 (hero_fly/fly2..5)
        if (m_hero.heroAnimId != 27 && m_hero.heroAnimId != 28) {
            m_hero.heroAnimId = 28;
            m_hero.heroAnimFrame = 0.0f;
        }
        float spd = std::hypot(m_hero.vx, m_hero.vy);
        if (spd > 15.0f) {
            m_hero.lastAirAngleDeg = (std::atan2(m_hero.vy, m_hero.vx) + kPi * 0.5f) * kRadToDeg;
        }
    } else {
        // On floor or ceiling: leave airborne/wall/bubble states cleanly
        if (m_hero.heroAnimId == 27 || m_hero.heroAnimId == 28 ||
            m_hero.heroAnimId == 7  || m_hero.heroAnimId == 8  || m_hero.heroAnimId == 26) {
            m_hero.heroAnimId = 0;
            m_hero.heroAnimFrame = 0.0f;
        }

        float absVx = std::fabs(m_hero.vx);
        int desiredAnim = -1;
        if (m_hero.inputActive && std::fabs(m_hero.inputVx) > 0.0f && absVx < 1.0f) {
            desiredAnim = 4; // hero_wall_rest (pushing against wall on floor/ceiling)
        } else if (absVx >= 200.0f) {
            desiredAnim = 3; // hero_go_fast
        } else if (absVx >= 65.0f) {
            desiredAnim = 2; // hero_go_normal
        } else if (absVx > 10.0f) {
            desiredAnim = 1; // hero_go_veryslow
        } else {
            // Idle (< 10 px/s): keep fidget 10/11/12 playing until end; otherwise anim 0 with rare 1/220 fidget roll
            if (m_hero.heroAnimId == 10 || m_hero.heroAnimId == 11 || m_hero.heroAnimId == 12) {
                desiredAnim = m_hero.heroAnimId;
            } else if (m_hero.heroAnimId == 0 && (std::rand() % 220) == 0) {
                desiredAnim = 10 + (std::rand() % 3); // 10=salto, 11=stay_bigeyes, 12=stay_std
            } else {
                desiredAnim = 0; // hero_breath
            }
        }

        // Exact ProcessCharacter (0x5c05a..0x5c062, 0x5c308..0x5c31a):
        // Interruptible ground states: 0, 1, 2, 3, 4, 10, 11, 12 (anim 5 shlepok plays to end!)
        bool interruptible = (m_hero.heroAnimId >= 0 && m_hero.heroAnimId <= 4) ||
                             (m_hero.heroAnimId >= 10 && m_hero.heroAnimId <= 12);
        if (desiredAnim >= 0 && desiredAnim != m_hero.heroAnimId && interruptible) {
            m_hero.heroAnimId = desiredAnim;
            m_hero.heroAnimFrame = 0.0f;
        }
    }

    // 2. Advance frame & dispatch OnEndAnimation (exact 0x0005ba00)
    int frames = 8;
    float fps = 30.0f;
    bool loop = true;
    getAnimSpec(m_hero.heroAnimId, frames, fps, loop);
    m_hero.heroAnimFrame += fps * dt;
    if (m_hero.heroAnimFrame >= (float)frames) {
        if (loop) {
            m_hero.heroAnimFrame = std::fmod(m_hero.heroAnimFrame, (float)frames);
        } else {
            // Exact gameRect::OnEndAnimation (0x0005ba00):
            if (m_hero.heroAnimId == 28) {
                m_hero.heroAnimId = 27;
                m_hero.heroAnimFrame = 0.0f;
                m_hero.heroFlyVariant = std::rand() % 5;
            } else if (m_hero.heroAnimId == 8) {
                m_hero.heroAnimId = 7;
                m_hero.heroAnimFrame = 0.0f;
            } else if (m_hero.heroAnimId == 5 || m_hero.heroAnimId == 10 ||
                       m_hero.heroAnimId == 11 || m_hero.heroAnimId == 12) {
                m_hero.heroAnimId = 0;
                m_hero.heroAnimFrame = 0.0f;
            } else {
                m_hero.heroAnimFrame = (float)(frames - 1);
            }
        }
    }
}

void World::Draw(bool debugOverlay) {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();

    // Compute camera & post-processing state before opening HDR scene pass
    float drawCamX = m_camX;
    float drawCamY = m_camY;
    if (m_shakeTimer > 0.0f && m_shakeMag > 0.05f) {
        drawCamX += RandRange(-m_shakeMag, m_shakeMag);
        drawCamY += RandRange(-m_shakeMag, m_shakeMag);
    }
    const float camZoom = GetEffectiveZoom();
    const float worldViewW = baseW / camZoom;
    const float worldViewH = baseH / camZoom;

    PostFxParams fx{};
    fx.masterEnabled = m_vfxEnabled;
    fx.bloomStrength = m_vfxBloom;
    fx.retroFilter = m_vfxRetro;
    fx.darkLightMode = m_vfxDarkLight;
    fx.distortionStrength = m_vfxDistortion;
    fx.vignetteStrength = 0.0f;
    fx.activeThemeIdx = GetEffectiveThemeIdx();
    fx.timeSec = m_globalTime;
    fx.slowMoAmount = m_slowMoBlend;
    if (m_shockTimer > 0.0f && m_shockMax > 0.01f && m_shockStrength > 0.001f) {
        fx.shockwaveProgress = std::max(0.0f, std::min(1.0f, 1.0f - (m_shockTimer / m_shockMax)));
        fx.shockwaveStrength = m_shockStrength;
        fx.shockwaveU = std::max(0.0f, std::min(1.0f, (m_shockWorldX - drawCamX) / worldViewW));
        fx.shockwaveV = std::max(0.0f, std::min(1.0f, (m_shockWorldY - drawCamY) / worldViewH));
        fx.shockwaveTintR = m_shockTint.r;
        fx.shockwaveTintG = m_shockTint.g;
        fx.shockwaveTintB = m_shockTint.b;
    }

    const int effWeatherDraw = m_isMiniGame ? 3 : GetEffectiveWeatherMode();
    fx.lightningFlash = m_lightningFlash;
    fx.stormOvercast = (effWeatherDraw == 4) ? 1.0f : 0.0f;
    fx.globalHeatHaze = (effWeatherDraw == 5) ? 1.0f : 0.0f;
    fx.heatZoneCount = 0;
    if (!m_isMiniGame && m_vfxEnabled && m_vfxDistortion > 0.001f) {
        for (size_t idx : m_mechIndices) {
            if (fx.heatZoneCount >= 8) break;
            const auto& r = m_rects[idx];
            if (!r.active || !r.visible) continue;
            bool isFire = (r.mech == MechType::LavaPillar && r.mechOn) ||
                          (r.mech == MechType::Flamer && r.mechOn) ||
                          r.typeId == 413 || r.typeId == 260;
            if (!isFire) continue;
            float u0 = (r.x1 - 18.0f - drawCamX) / worldViewW;
            float u1 = (r.x2 + 18.0f - drawCamX) / worldViewW;
            float v0 = (r.y1 - 115.0f - drawCamY) / worldViewH;
            float v1 = (r.y2 + 6.0f - drawCamY) / worldViewH;
            if (u1 < 0.0f || u0 > 1.0f || v1 < 0.0f || v0 > 1.0f) continue;
            ShaderHeatZone& hz = fx.heatZones[fx.heatZoneCount++];
            hz.u0 = std::max(0.0f, std::min(1.0f, u0));
            hz.v0 = std::max(0.0f, std::min(1.0f, v0));
            hz.u1 = std::max(0.0f, std::min(1.0f, u1));
            hz.v1 = std::max(0.0f, std::min(1.0f, v1));
        }
    }

    // Sample live 16-band spectrum for audio-reactive post-FX & dynamic light breathing
    if (m_audioDebugOverride) {
        m_audioBassSmooth = m_audioDbgBass;
        m_audioMidSmooth = m_audioDbgMid;
        m_audioHighSmooth = m_audioDbgHigh;
    } else {
        float bands[16]{};
        m_audio.GetSpectrumBands(bands);
        float bass = (bands[0] + bands[1] + bands[2] + bands[3]) * 0.25f;
        float mid  = (bands[4] + bands[5] + bands[6] + bands[7] + bands[8] + bands[9]) / 6.0f;
        float high = (bands[10] + bands[11] + bands[12] + bands[13] + bands[14] + bands[15]) / 6.0f;
        auto smoothBand = [](float cur, float target) -> float {
            float k = (target > cur) ? 0.55f : 0.14f;
            return cur + (target - cur) * k;
        };
        m_audioBassSmooth = std::max(0.0f, std::min(1.0f, smoothBand(m_audioBassSmooth, bass * 1.45f)));
        m_audioMidSmooth  = std::max(0.0f, std::min(1.0f, smoothBand(m_audioMidSmooth, mid * 1.65f)));
        m_audioHighSmooth = std::max(0.0f, std::min(1.0f, smoothBand(m_audioHighSmooth, high * 1.95f)));
    }
    fx.audioBass = m_audioBassSmooth;
    fx.audioMid = m_audioMidSmooth;
    fx.audioHigh = m_audioHighSmooth;
    fx.audioReactiveStr = m_vfxAudioReactive;

    const bool lightsActive = m_vfxEnabled && (m_vfxDarkLight == 2 || m_vfxDarkLight == 3 || (m_vfxDarkLight == 0 && fx.activeThemeIdx == 8));
    if (lightsActive) {
        const float react = m_vfxAudioReactive;
        const float radBeat = 1.0f + m_audioBassSmooth * 0.24f * react;
        const float intBeat = 1.0f + (m_audioBassSmooth * 0.22f + m_audioMidSmooth * 0.12f) * react;
        auto pushLight = [&](float wx, float wy, float radWorld, float intensity, float r, float g, float b) {
            if (fx.lightCount >= 16) return;
            float effRad = radWorld * radBeat;
            float effInt = intensity * intBeat;
            float u = (wx - drawCamX) / worldViewW;
            float v = (wy - drawCamY) / worldViewH;
            float radNorm = effRad / worldViewH;
            if (u < -radNorm || u > 1.0f + radNorm || v < -radNorm || v > 1.0f + radNorm) return;
            ShaderLight2D& l = fx.lights[fx.lightCount++];
            l.u = u;
            l.v = v;
            l.radius = radNorm;
            l.intensity = effInt;
            l.r = r; l.g = g; l.b = b;
            l.pad = 0.0f;
        };
        auto tintLight = [](const GameRect& r, float dr, float dg, float db, float& or_, float& og_, float& ob_) {
            bool customTint = (r.rectColor.r < 0.96f || r.rectColor.g < 0.96f || r.rectColor.b < 0.96f);
            if (customTint) {
                or_ = 0.35f + r.rectColor.r * 1.15f;
                og_ = 0.35f + r.rectColor.g * 1.15f;
                ob_ = 0.35f + r.rectColor.b * 1.15f;
            } else {
                or_ = dr; og_ = dg; ob_ = db;
            }
        };
        // 1. Hero lantern (brighter cyan-white when Shield is active)
        if (!m_hero.dead) {
            if (m_hero.hasShield) {
                pushLight(m_hero.CenterX(), m_hero.CenterY(), 320.0f, 1.30f, 0.55f, 0.95f, 1.25f);
            } else {
                pushLight(m_hero.CenterX(), m_hero.CenterY(), 285.0f, 1.18f, 1.18f, 1.06f, 0.86f);
            }
            // 2. Shield Pixie orb
            if (m_hero.hasShield) {
                pushLight(m_shieldPixX, m_shieldPixY, 145.0f, 1.12f, 0.36f, 0.98f, 1.32f);
            }
            // 3. Time-Slow Pixie orb
            if (m_timeSlowTimer > 0.0f) {
                pushLight(m_timePixX, m_timePixY, 135.0f, 1.05f, 0.68f, 0.72f, 1.35f);
            }
        }
        // 4. Checkpoint beacon
        if (m_cpActive && !m_isMiniGame) {
            pushLight(m_cpX + 7.0f, m_cpY + 12.0f, 125.0f, 0.95f, 0.35f, 0.98f, 1.15f);
        }
        // 5. Editor decorative lamps & stage spotlights (tid=70, tid=74, tid=258)
        for (size_t idx : m_lightPropIndices) {
            if (fx.lightCount >= 16) break;
            const auto& r = m_rects[idx];
            if (!r.active || !r.visible || r.rectColor.a < 0.02f) continue;
            float flick = 0.94f + 0.06f * std::sin(m_globalTime * 4.8f + (float)r.uid * 1.7f);
            float lr = 1.0f, lg = 1.0f, lb = 1.0f;
            if (r.typeId == 70) {
                tintLight(r, 1.25f, 0.96f, 0.56f, lr, lg, lb);
                pushLight(r.centerX, r.centerY, 175.0f, 1.05f * flick, lr, lg, lb);
            } else if (r.typeId == 74) {
                tintLight(r, 1.28f, 1.04f, 0.66f, lr, lg, lb);
                pushLight(r.centerX, r.centerY, 240.0f, 1.20f * flick, lr, lg, lb);
            } else if (r.typeId == 258) {
                tintLight(r, 1.08f, 1.15f, 1.28f, lr, lg, lb);
                pushLight(r.centerX, r.y2 + 26.0f, 210.0f, 1.12f * flick, lr, lg, lb);
            }
        }
        // 6. Active lasers (midpoint + impact endpoint glow for long beams)
        for (const auto& lb : m_lasers) {
            if (!lb.active || fx.lightCount >= 16) continue;
            pushLight((lb.x1 + lb.x2) * 0.5f, (lb.y1 + lb.y2) * 0.5f, 130.0f, 0.95f, 1.28f, 0.30f, 0.22f);
            float dx = lb.x2 - lb.x1, dy = lb.y2 - lb.y1;
            if (fx.lightCount < 16 && (dx * dx + dy * dy) > (140.0f * 140.0f)) {
                pushLight(lb.x2, lb.y2, 85.0f, 1.00f, 1.35f, 0.42f, 0.26f);
            }
        }
        // 7. Projectiles, fireballs & rockets
        for (const auto& p : m_projectiles) {
            if (fx.lightCount >= 16) break;
            if (p.isRocket) {
                pushLight(p.x, p.y, 125.0f, 1.05f, 1.32f, 0.58f, 0.20f);
            } else {
                pushLight(p.x, p.y, 92.0f, 0.98f, 1.28f, 0.80f, 0.28f);
            }
        }
        // 8. Flamer, LavaPillar & FireflySwarm
        for (size_t idx : m_mechIndices) {
            if (fx.lightCount >= 16) break;
            const auto& r = m_rects[idx];
            if (!r.active || !r.visible) continue;
            if (r.mech == MechType::LavaPillar && r.mechOn) {
                pushLight(r.centerX, r.centerY, 135.0f, 1.06f, 1.32f, 0.48f, 0.16f);
            } else if (r.mech == MechType::Flamer && r.mechOn) {
                pushLight(r.centerX, r.centerY, 150.0f, 1.12f, 1.34f, 0.58f, 0.18f);
            } else if (r.mech == MechType::FireflySwarm) {
                float flick = 0.90f + 0.10f * std::sin(m_globalTime * 3.6f + (float)r.uid);
                pushLight(r.centerX, r.centerY, 138.0f, 0.92f * flick, 1.18f, 0.98f, 0.42f);
            }
        }
        // 9. ExitDoor & Color-Coded Portals (652 shrink magenta, 653 grow emerald, 654 warp cyan)
        for (size_t idx : m_triggerIndices) {
            if (fx.lightCount >= 16) break;
            const auto& r = m_rects[idx];
            if (!r.active || !r.visible || r.collected) continue;
            if (r.kind == RectKind::ExitDoor) {
                pushLight(r.centerX, r.centerY, 200.0f, 1.08f, 0.48f, 1.18f, 0.68f);
            } else if (r.mech == MechType::ShrinkPortal || r.typeId == 652) {
                pushLight(r.centerX, r.centerY, 135.0f, 1.04f, 1.18f, 0.36f, 1.32f);
            } else if (r.mech == MechType::GrowPortal || r.typeId == 653) {
                pushLight(r.centerX, r.centerY, 135.0f, 1.04f, 0.32f, 1.28f, 0.52f);
            } else if (r.kind == RectKind::Portal) {
                pushLight(r.centerX, r.centerY, 140.0f, 1.02f, 0.38f, 0.96f, 1.32f);
            }
        }
        // 10. Mushrooms & SecretItems using remaining slots
        for (size_t idx : m_triggerIndices) {
            if (fx.lightCount >= 16) break;
            const auto& r = m_rects[idx];
            if (!r.active || !r.visible || r.collected) continue;
            if (r.kind == RectKind::Collectible || r.kind == RectKind::SecretItem) {
                pushLight(r.centerX, r.centerY, 135.0f, 0.94f, 1.20f, 0.96f, 0.38f);
            }
        }
    }
    m_lastLightCount = fx.lightCount;

    WinPlatform::SetPostFxParams(fx);
    WinPlatform::BeginScenePass(0.08f, 0.09f, 0.12f);

    // 1. Background fills baseW x 320 screen with exact footer RGB atmospheric tint & 0.15x wrapping parallax
    WinPlatform::SetOrthoProjection(baseW, baseH);
    if (m_bgTex.id) {
        if (m_isMiniGame) {
            WinPlatform::DrawTexturedQuad(
                m_bgTex.id, 0.0f, 0.0f, baseW, baseH,
                0.0f, 0.0f, 1.0f, 1.0f, m_bgTint);
        } else {
            const float tileW = 480.0f;
            float rawScroll = m_camX * 0.15f;
            if (m_bgId >= 40) {
                float baseIdx = std::floor(rawScroll / tileW);
                float scroll = rawScroll - baseIdx * tileW;
                int idx = (int)baseIdx;
                for (float x = -scroll; x < baseW; x += tileW, ++idx) {
                    bool flip = ((idx & 1) != 0);
                    WinPlatform::DrawTexturedQuad(
                        m_bgTex.id, x, 0.0f, tileW, baseH,
                        flip ? 1.0f : 0.0f, 0.0f, flip ? 0.0f : 1.0f, 1.0f, m_bgTint);
                }
            } else {
                float scroll = std::fmod(rawScroll, tileW);
                if (scroll < 0.0f) scroll += tileW;
                for (float x = -scroll; x < baseW; x += tileW) {
                    WinPlatform::DrawTexturedQuad(
                        m_bgTex.id, x, 0.0f, tileW, baseH,
                        0.0f, 0.0f, 1.0f, 1.0f, m_bgTint);
                }
            }
        }
    }

    // 2. World objects drawn at exact DrawQuestMode GlScale(0.7, 0.7) with high-refresh interpolation
    WinPlatform::SetOrthoProjection(worldViewW, worldViewH);

    // Ambient background weather & birds
    for (const auto& wp : m_weather) {
        if (wp.kind != 0) continue;
        float alpha = std::min(0.85f, wp.life * 0.8f);
        float sx = wp.flipX ? -wp.scale : wp.scale;
        m_atlases.DrawSpriteCentered(wp.sprite, wp.x - drawCamX, wp.y - drawCamY, sx, wp.scale, wp.angleDeg, {1, 1, 1, alpha});
    }

    // Pass 1 (Exact NDK SortAllObjects + Hero layer==10): draw all layer <= 10 terrain, hazards, collectibles & doors
    size_t fgStart = m_rects.size();
    for (size_t i = 0; i < m_rects.size(); ++i) {
        if (m_rects[i].layer > 10) {
            fgStart = i;
            break;
        }
        m_rects[i].Draw(m_atlases, drawCamX, drawCamY, m_globalTime, debugOverlay, m_renderAlpha);
    }

    // Draw Laser beams with true additive glow
    if (!m_lasers.empty()) {
        WinPlatform::SetAdditiveBlending(true);
        for (const auto& lb : m_lasers) {
            float dx = lb.x2 - lb.x1;
            float dy = lb.y2 - lb.y1;
            float len = std::hypot(dx, dy);
            if (len < 1.0f) continue;
            float cx = (lb.x1 + lb.x2) * 0.5f - drawCamX;
            float cy = (lb.y1 + lb.y2) * 0.5f - drawCamY;
            float ang = std::atan2(dy, dx) * kRadToDeg;
            if (lb.warning) {
                WinPlatform::DrawRotatedQuad(cx, cy, len, 2.2f, ang, {1.0f, 0.35f, 0.25f, 0.55f});
            } else if (lb.active) {
                WinPlatform::DrawRotatedQuad(cx, cy, len, 13.0f, ang, {1.0f, 0.18f, 0.12f, 0.45f});
                WinPlatform::DrawRotatedQuad(cx, cy, len, 4.5f, ang, {1.0f, 0.96f, 0.88f, 0.95f});
            }
        }
        WinPlatform::SetAdditiveBlending(false);
    }

    // Draw Projectiles (interpolated for smooth high-refresh motion; rocket sprites point LEFT natively!)
    for (const auto& p : m_projectiles) {
        float px = p.prevX + (p.x - p.prevX) * m_renderAlpha;
        float py = p.prevY + (p.y - p.prevY) * m_renderAlpha;
        float rad = std::atan2(p.vy, p.vx);
        float ang = p.isRocket ? (rad * kRadToDeg + 180.0f) : (rad * kRadToDeg);
        float sy  = (p.isRocket && p.vx > 0.0f) ? -0.5f : 0.5f;
        if (!m_atlases.DrawSpriteCentered(p.sprite, px - drawCamX, py - drawCamY, 0.5f, sy, ang)) {
            WinPlatform::DrawQuad(px - p.radius - drawCamX, py - p.radius - drawCamY,
                                  p.radius * 2.0f, p.radius * 2.0f, {1.0f, 0.55f, 0.15f, 1.0f});
        }
    }

    // Particles (animated FX sequences, rotating debris chunks, smoke, blood & additive fire/sparks)
    for (const auto& p : m_particles) {
        WinPlatform::SetAdditiveBlending(p.additive);
        float alpha = p.fadeOut ? std::max(0.0f, std::min(1.0f, p.life / p.maxLife)) : 1.0f;
        Color4 c = p.tint;
        c.a *= alpha;
        m_atlases.DrawSpriteCentered(p.sprite, p.x - drawCamX, p.y - drawCamY,
                                     p.scale, p.scale, p.angleDeg, c);
    }
    WinPlatform::SetAdditiveBlending(false);

    // Definitive Edition: Session Death Markers ("Meat Boy Memory" progress breadcrumbs)
    if (m_juiceEnabled && !m_deathMarkers.empty()) {
        for (size_t idx = 0; idx < m_deathMarkers.size(); ++idx) {
            const auto& dm = m_deathMarkers[idx];
            float mx = dm.x - drawCamX;
            float my = dm.y - drawCamY;
            float ageAlpha = 0.22f + 0.28f * ((float)(idx + 1) / (float)m_deathMarkers.size());
            Color4 mc{ 1.0f, 0.28f, 0.22f, ageAlpha };
            if (dm.deathKind == 2) mc = { 0.38f, 0.88f, 1.0f, ageAlpha };
            else if (dm.deathKind == 3) mc = { 1.0f, 0.55f, 0.16f, ageAlpha };
            WinPlatform::DrawRotatedQuad(mx, my, 9.0f, 2.0f, 45.0f, mc);
            WinPlatform::DrawRotatedQuad(mx, my, 9.0f, 2.0f, -45.0f, mc);
        }
    }

    // Definitive Edition: Practice Mode Checkpoint Flag Beacon
    if (m_cpActive && !m_isMiniGame) {
        float cpx = m_cpX + m_hero.Width() * 0.5f - drawCamX;
        float cpy = m_cpY + m_hero.Height() * 0.5f - drawCamY;
        float pulse = 0.38f + 0.08f * std::sin(m_globalTime * 6.0f);
        WinPlatform::SetAdditiveBlending(true);
        m_atlases.DrawSpriteCentered("2x_mushroom_fx", cpx, cpy, pulse, pulse, m_globalTime * 50.0f,
                                     {0.25f, 0.95f, 1.0f, 0.55f});
        WinPlatform::SetAdditiveBlending(false);
        WinPlatform::DrawQuad(cpx - 1.2f, cpy - 14.0f, 2.4f, 24.0f, {0.85f, 0.98f, 1.0f, 0.95f});
        WinPlatform::DrawQuad(cpx + 1.2f, cpy - 14.0f, 11.0f, 7.0f, {0.20f, 0.92f, 1.0f, 0.92f});
        m_font.Render(cpx - 8.0f, cpy - 26.0f, "CP", 0.22f, {0.42f, 0.98f, 1.0f, 0.92f});
    }

    // Definitive Edition: Speedrun PB Ghost Hologram
    DrawGhost(drawCamX, drawCamY);

    // Definitive Edition: Kinetic Afterimage Trails
    if (m_juiceEnabled && !m_afterimages.empty()) {
        for (const auto& ai : m_afterimages) {
            float a = std::max(0.0f, std::min(1.0f, ai.life / ai.maxLife));
            Color4 c = ai.tint;
            c.a *= a;
            WinPlatform::SetAdditiveBlending(ai.additive);
            m_atlases.DrawSpriteCentered(ai.sprite, ai.x - drawCamX, ai.y - drawCamY,
                                         ai.sx, ai.sy, ai.angleDeg, c);
        }
        WinPlatform::SetAdditiveBlending(false);
    }

    const CharacterSpec& cspec = GetCharSpec(m_selectedCharacter);

    // Draw Electric / Fire Death Animation (exact gameRect::Die 0x53a38..0x53fae)
    if (m_hero.dead && !m_isMiniGame && (m_hero.deathKind == 2 || m_hero.deathKind == 3)) {
        const char* pref = (m_hero.deathKind == 2) ? cspec.deathBoltPrefix : cspec.deathFirePrefix;
        int cnt = (m_hero.deathKind == 2) ? cspec.deathBoltFrames : cspec.deathFireFrames;
        std::string spr = FormatSpriteFrame(pref, cnt, (int)m_hero.deathAnimFrame, true);
        float s = cspec.baseScale;
        m_atlases.DrawSpriteCentered(spr, m_hero.CenterX() - drawCamX, m_hero.CenterY() - drawCamY - 3.0f,
                                     m_hero.facingRight ? s : -s, s, 0.0f);
    }

    // Draw Hero (interpolated between 60Hz physics steps; hidden inside HeroCannon or closed-hatch UFO)
    if (!m_hero.dead && m_hero.inCannonRectIdx < 0) {
        const bool hiddenInUfo = IsHeroHiddenInUfo();
        float ufoBoardT = -1.0f;
        float ufoBoardTiltDeg = 0.0f;
        if (m_hero.inUfoRectIdx >= 0 && m_hero.inUfoRectIdx < (int)m_rects.size() && !hiddenInUfo) {
            const auto& u = m_rects[(size_t)m_hero.inUfoRectIdx];
            ufoBoardT = std::max(0.0f, std::min(1.0f, u.ufoAnimFrame / 3.0f));
            ufoBoardTiltDeg = u.curAimAngle * kRadToDeg;
        }
        float hx1 = m_hero.x1;
        float hy1 = m_hero.y1;
        if (std::fabs(m_hero.x1 - m_heroPrevX1) < 80.0f && std::fabs(m_hero.y1 - m_heroPrevY1) < 80.0f) {
            hx1 = m_heroPrevX1 + (m_hero.x1 - m_heroPrevX1) * m_renderAlpha;
            hy1 = m_heroPrevY1 + (m_hero.y1 - m_heroPrevY1) * m_renderAlpha;
        }
        float hcx = hx1 + m_hero.Width() * 0.5f - drawCamX;
        float hcy = hy1 + m_hero.Height() * 0.5f - drawCamY;
        const float sizeMul = GetHeroScaleMul(m_hero.sizeState);
        const float heroScale = cspec.baseScale * sizeMul;

        Color4 heroTint{1.0f, 1.0f, 1.0f, 1.0f};
        if (m_hero.invulnTimer > 0.0f) {
            heroTint.a = (((int)(m_globalTime * 22.0f) & 1) == 0) ? 0.45f : 1.0f;
        } else if (m_hero.teleporting) {
            heroTint = {0.65f, 0.90f, 1.0f, 0.65f};
        }

        if (!hiddenInUfo && (m_isMiniGame || m_selectedCharacter == 7)) {
            float pgScale = m_isMiniGame ? 0.34f : (0.40f * sizeMul);
            float pgAng = m_miniGameAngle;
            if (ufoBoardT >= 0.0f) {
                pgScale *= (1.0f - 0.72f * ufoBoardT);
                heroTint.a *= (1.0f - 0.85f * ufoBoardT);
                hcy += (-14.0f + 9.0f * ufoBoardT);
                pgAng = ufoBoardTiltDeg;
            }
            float pgSx = pgScale * m_squashX;
            float pgSy = ((!m_isMiniGame && ufoBoardT < 0.0f && (m_hero.onCeiling || (m_hero.onCeilingSubsteps > 0 && m_hero.surfaceYDir < 0))) ? -pgScale : pgScale) * m_squashY;
            float eyeDx = m_isMiniGame ? 0.0f : (m_hero.facingRight ? 1.5f : -1.5f) * sizeMul * (ufoBoardT >= 0.0f ? (1.0f - 0.72f * ufoBoardT) : 1.0f);
            m_atlases.DrawSpriteCentered("2x_hidgame_hero_b_boo", hcx, hcy, pgSx, pgSy, pgAng, heroTint);
            m_atlases.DrawSpriteCentered("2x_hidgame_hero_b_boo_eye", hcx + eyeDx, hcy, pgSx, pgSy, pgAng, heroTint);
        } else if (!hiddenInUfo) {
            std::string heroSprite = FormatSpriteFrame(cspec.breathPrefix, cspec.breathFrames, 0, false);
            float sx = m_hero.facingRight ? heroScale : -heroScale;
            float sy = heroScale;
            float angleDeg = 0.0f;

            const bool onSurface = (m_hero.onGround || m_hero.onCeiling ||
                                    m_hero.onGroundSubsteps > 0 || m_hero.onCeilingSubsteps > 0);
            const bool onCeilVis = (m_hero.onCeiling || (m_hero.onCeilingSubsteps > 0 && m_hero.surfaceYDir < 0) ||
                                    (m_selectedCharacter == 6 && m_hero.gravityDir < 0.0f));
            const bool onWallVis = (!onSurface && m_hero.onWallSlideSubsteps > 0);
            const bool mushJoy = (m_hero.mushroomHappyTimer > 0.0f);

            if (ufoBoardT >= 0.0f) {
                float boardScale = 1.0f - 0.72f * ufoBoardT;
                heroSprite = FormatSpriteFrame(cspec.breathPrefix, cspec.breathFrames, 0, false);
                sx = (m_hero.facingRight ? heroScale : -heroScale) * boardScale;
                sy = heroScale * boardScale;
                angleDeg = ufoBoardTiltDeg;
                hcy += (-14.0f + 9.0f * ufoBoardT);
                heroTint.a *= (1.0f - 0.85f * ufoBoardT);
            } else if (m_levelComplete) {
                int f = (int)(m_completeTimer * 30.0f);
                heroSprite = FormatSpriteFrame(cspec.doorExitPrefix, cspec.doorExitFrames, f, true);
                hcx += (m_hero.facingRight ? -1.0f : 1.0f);
                hcy -= 3.0f;
            } else if (m_hero.inBubbleRectIdx >= 0) {
                heroSprite = FormatSpriteFrame(cspec.bubblePrefix, cspec.bubbleFrames, (int)m_hero.heroAnimFrame, false);
                sx = heroScale;
                sy = heroScale;
            } else if (onWallVis) {
                if (mushJoy && cspec.mushWallPrefix) {
                    heroSprite = FormatSpriteFrame(cspec.mushWallPrefix, cspec.mushWallFrames, (int)m_hero.heroAnimFrame, false);
                } else if (m_hero.heroAnimId == 8) {
                    heroSprite = FormatSpriteFrame(cspec.wallShlepokPrefix, cspec.wallShlepokFrames, (int)m_hero.heroAnimFrame, true);
                } else {
                    heroSprite = FormatSpriteFrame(cspec.wallPrefix, cspec.wallFrames, (int)m_hero.heroAnimFrame, false);
                }
                bool wallFlip = (m_hero.lastWallNormal < 0);
                sx = wallFlip ? -heroScale : heroScale;
                sy = heroScale;
            } else if (!onSurface) {
                // Exact airborne flight Draw (0x00055f22..0x00056378):
                // Velocity-aligned tilt (atan2(vy, vx) + PI/2), speed squash/stretch, & double-jump 360-deg salto!
                if (m_selectedCharacter == 2 && m_hero.jarioFloatTimer > 0.0f && m_hero.vy >= 50.0f) {
                    heroSprite = FormatSpriteFrame("b_jario_fly_control_", 6, (int)m_hero.heroAnimFrame, false);
                } else if (mushJoy && cspec.mushFlyPrefix) {
                    heroSprite = FormatSpriteFrame(cspec.mushFlyPrefix, cspec.mushFlyFrames, (int)m_hero.heroAnimFrame, false);
                } else if (m_hero.heroAnimId == 28 && cspec.goflyPrefix && cspec.goflyFrames > 0) {
                    heroSprite = FormatSpriteFrame(cspec.goflyPrefix, cspec.goflyFrames, (int)m_hero.heroAnimFrame, true);
                } else if (m_selectedCharacter == 0) {
                    int f = (std::max(0, (int)m_hero.heroAnimFrame) % 4) + 1;
                    static const char* kFlyPrefixes[5] = {
                        "hero_fly_", "hero_fly2_", "hero_fly3_", "hero_fly4_", "hero_fly5_"
                    };
                    int vi = std::max(0, std::min(4, m_hero.heroFlyVariant));
                    char buf[32]; std::snprintf(buf, sizeof(buf), "%s%02d", kFlyPrefixes[vi], f);
                    heroSprite = m_atlases.FindSprite(buf) ? std::string(buf) : FormatSpriteFrame("hero_fly_", 4, f - 1, false);
                } else {
                    heroSprite = FormatSpriteFrame(cspec.flyPrefix, cspec.flyFrames, (int)m_hero.heroAnimFrame, false);
                }
                float speed = std::hypot(m_hero.vx + m_hero.dashVx, m_hero.vy + m_hero.dashVy);
                float stretch = std::max(-0.06f, std::min(-0.01f, speed * 0.0006f - 0.2f));
                if (m_hero.inWater || m_hero.inSand) stretch = -0.03f;
                sx = m_hero.facingRight ? heroScale : -heroScale;
                sy = (cspec.baseScale + stretch) * sizeMul;
                if (m_selectedCharacter == 6 && m_hero.gravityDir < 0.0f) {
                    sy = -sy;
                }
                float airAng = m_hero.lastAirAngleDeg;
                if (speed > 15.0f) {
                    airAng = (std::atan2(m_hero.vy + m_hero.dashVy, m_hero.vx + m_hero.dashVx) + kPi * 0.5f) * kRadToDeg;
                }
                if (m_selectedCharacter == 2 && m_hero.jarioFloatTimer > 0.0f && m_hero.vy >= 50.0f) {
                    angleDeg = 0.0f;
                } else if (m_selectedCharacter == 6) {
                    angleDeg = 0.0f;
                } else {
                    angleDeg = airAng - m_hero.saltoSpinDir * m_hero.saltoRemaining * kRadToDeg;
                }
                hcx += 1.0f;
                hcy -= 3.0f;
            } else {
                // Ground / ceiling animations (exact Draw 0x00055db2..0x00055e76)
                int id = m_hero.heroAnimId;
                int fi = std::max(0, (int)m_hero.heroAnimFrame);
                if (m_selectedCharacter == 0) {
                    if (mushJoy && (id >= 1 && id <= 3)) {
                        heroSprite = FormatSpriteFrame("hero_mushroom_", 4, fi, false);
                    } else if (mushJoy && id == 5) {
                        heroSprite = FormatSpriteFrame("hero_shlepok_mushroom_", 8, fi, true);
                    } else {
                        char buf[40];
                        switch (id) {
                            case 1:  std::snprintf(buf, sizeof(buf), "hero_go_veryslow_%02d", (fi % 12) + 1); break;
                            case 2:  std::snprintf(buf, sizeof(buf), "hero_go_normal_%02d", (fi % 7) + 1); break;
                            case 3:  std::snprintf(buf, sizeof(buf), "hero_go_fast_%02d", (fi % 4) + 1); break;
                            case 4:  std::snprintf(buf, sizeof(buf), "hero_wall_rest_%02d", (fi % 5) + 1); break;
                            case 5:  std::snprintf(buf, sizeof(buf), "hero_shlepok_%02d", std::min(10, fi + 1)); break;
                            case 10: std::snprintf(buf, sizeof(buf), "hero_salto_%02d", std::min(12, fi + 1)); break;
                            case 11: std::snprintf(buf, sizeof(buf), "hero_stay_bigeyes_%02d", std::min(13, fi + 1)); break;
                            case 12: std::snprintf(buf, sizeof(buf), "hero_stay_std_%02d", std::min(14, fi + 1)); break;
                            default: std::snprintf(buf, sizeof(buf), "hero_breath_%02d", (fi % 8) + 1); break;
                        }
                        heroSprite = buf;
                    }
                } else {
                    if (mushJoy && (id >= 1 && id <= 3) && cspec.mushGoPrefix) {
                        heroSprite = FormatSpriteFrame(cspec.mushGoPrefix, cspec.mushGoFrames, fi, false);
                    } else if (id >= 1 && id <= 3) {
                        heroSprite = FormatSpriteFrame(cspec.goPrefix, cspec.goFrames, fi, false);
                    } else if (id == 4) {
                        heroSprite = FormatSpriteFrame(cspec.wallRestPrefix, cspec.wallRestFrames, fi, false);
                    } else if (id == 5) {
                        heroSprite = FormatSpriteFrame(cspec.shlepokPrefix, cspec.shlepokFrames, fi, true);
                    } else if (id >= 10 && id <= 12) {
                        heroSprite = FormatSpriteFrame(cspec.funPrefix, cspec.funFrames, fi, true);
                    } else {
                        heroSprite = FormatSpriteFrame(cspec.breathPrefix, cspec.breathFrames, fi, false);
                    }
                }
                sx = m_hero.facingRight ? heroScale : -heroScale;
                sy = onCeilVis ? -heroScale : heroScale;
                hcx += (m_hero.facingRight ? -1.0f : 1.0f);
                hcy += (onCeilVis ? 3.0f : -3.0f) * sizeMul;
            }

            m_atlases.DrawSpriteCentered(heroSprite, hcx, hcy, sx * m_squashX, sy * m_squashY, angleDeg, heroTint);
        }

        // Exact ProcessCharacter (0x5bd36..0x5be68): spring-lag Shield Pixie & Time-Slow Pixie companions
        if (!m_isMiniGame) {
            const float pixMul = std::min(1.25f, sizeMul);
            if (m_hero.hasShield) {
                std::string shSpr = FormatSpriteFrame("2x_pix_shield_", 10, (int)(m_globalTime * 20.0f), false);
                float shScale = 0.42f * pixMul;
                float px = m_shieldPixX - drawCamX;
                float py = m_shieldPixY - drawCamY + std::sin(m_globalTime * 5.2f) * 3.0f;
                m_atlases.DrawSpriteCentered(shSpr, px, py, m_shieldPixFacingRight ? shScale : -shScale, shScale, 0.0f, {1.0f, 1.0f, 1.0f, 0.96f});
            }
            if (m_timeSlowTimer > 0.0f) {
                std::string tmSpr = FormatSpriteFrame("2x_pix_time_", 10, (int)(m_globalTime * 20.0f), false);
                float tmScale = 0.42f * pixMul;
                float px = m_timePixX - drawCamX;
                float py = m_timePixY - drawCamY + std::sin(m_globalTime * 4.4f + 1.5f) * 3.0f;
                m_atlases.DrawSpriteCentered(tmSpr, px, py, m_timePixFacingRight ? tmScale : -tmScale, tmScale, 0.0f, {1.0f, 1.0f, 1.0f, 0.96f});
            }
        }

        if (debugOverlay) {
            WinPlatform::DrawQuad(m_hero.x1 - drawCamX, m_hero.y1 - drawCamY,
                                  m_hero.Width(), m_hero.Height(), {0.2f, 1.0f, 1.0f, 0.35f});
        }
    }

    // Pass 2 (Exact NDK SortAllObjects foreground layers > 10): perched birds, grass blades, vines, light cones & runaway rocket!
    for (size_t i = fgStart; i < m_rects.size(); ++i) {
        m_rects[i].Draw(m_atlases, drawCamX, drawCamY, m_globalTime, debugOverlay, m_renderAlpha);
    }

    // Foreground extreme weather particles (storm rain streaks, splashes, heat embers & lightning bolt)
    if (!m_weather.empty() || m_lightningFlash > 0.05f) {
        bool needEmberAdd = false;
        for (const auto& wp : m_weather) {
            if (wp.kind == 1) {
                float a = std::min(1.0f, wp.life * 1.4f);
                float ang = std::atan2(wp.vy, wp.vx) * kRadToDeg;
                Color4 c = wp.color; c.a *= a;
                WinPlatform::DrawRotatedQuad(wp.x - drawCamX, wp.y - drawCamY, wp.len, 1.35f, ang, c);
            } else if (wp.kind == 2) {
                float a = std::max(0.0f, std::min(1.0f, wp.life / 0.25f));
                Color4 c = wp.color; c.a *= a;
                WinPlatform::DrawQuad(wp.x - drawCamX - 1.1f, wp.y - drawCamY - 1.1f, 2.2f, 2.2f, c);
            } else if (wp.kind == 3) {
                needEmberAdd = true;
            }
        }
        if (needEmberAdd || (m_lightningFlash > 0.05f && !m_lightningBolt.empty())) {
            WinPlatform::SetAdditiveBlending(true);
            if (needEmberAdd) {
                for (const auto& wp : m_weather) {
                    if (wp.kind != 3) continue;
                    float a = std::min(1.0f, wp.life * 0.9f);
                    Color4 outer = wp.color; outer.a *= a * 0.55f;
                    Color4 inner{ 1.0f, 0.96f, 0.72f, a * 0.95f };
                    float cx = wp.x - drawCamX;
                    float cy = wp.y - drawCamY;
                    WinPlatform::DrawQuad(cx - wp.len * 0.75f, cy - wp.len * 0.75f, wp.len * 1.5f, wp.len * 1.5f, outer);
                    WinPlatform::DrawQuad(cx - wp.len * 0.32f, cy - wp.len * 0.32f, wp.len * 0.64f, wp.len * 0.64f, inner);
                }
            }
            if (m_lightningFlash > 0.05f && !m_lightningBolt.empty()) {
                for (const auto& seg : m_lightningBolt) {
                    float dx = seg.x2 - seg.x1;
                    float dy = seg.y2 - seg.y1;
                    float len = std::hypot(dx, dy);
                    if (len < 1.0f) continue;
                    float cx = (seg.x1 + seg.x2) * 0.5f - drawCamX;
                    float cy = (seg.y1 + seg.y2) * 0.5f - drawCamY;
                    float ang = std::atan2(dy, dx) * kRadToDeg;
                    WinPlatform::DrawRotatedQuad(cx, cy, len + 2.0f, 6.5f, ang, {0.58f, 0.74f, 1.0f, 0.38f * m_lightningFlash});
                    WinPlatform::DrawRotatedQuad(cx, cy, len + 1.0f, 2.2f, ang, {0.98f, 0.99f, 1.0f, 0.95f * m_lightningFlash});
                }
            }
            WinPlatform::SetAdditiveBlending(false);
        }
    }

    if (m_isMiniGame) {
        float groundY = 5040.0f - drawCamY;
        WinPlatform::DrawQuad(0.0f, groundY + 1.0f, worldViewW, 400.0f, {0.03f, 0.05f, 0.11f, 0.96f});
        float startX = std::floor((drawCamX - 240.0f) / 480.0f) * 480.0f;
        for (float gx = startX; gx < drawCamX + worldViewW + 480.0f; gx += 480.0f) {
            m_atlases.DrawSpriteCentered("2x_hidgame_line", gx - drawCamX + 240.0f, groundY, 0.5f, 0.5f);
        }
    }

    // 3. Composite HDR Scene Pass (Bloom / Retro / Dark Lighting / Distortion) then restore sharp HUD/UI
    WinPlatform::EndScenePass();
    WinPlatform::SetOrthoProjection(baseW, baseH);

    // Subtle cool cyan tint while Slow Motion powerup is active (skip when Shader slow-mo warp is active)
    if (m_timeSlowTimer > 0.0f && (!m_vfxEnabled || m_vfxDistortion <= 0.01f)) {
        float pulse = 0.10f + 0.04f * std::sin(m_globalTime * 10.0f);
        WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.10f, 0.55f, 0.95f, pulse});
    }
    if (!m_vfxEnabled && m_lightningFlash > 0.01f) {
        WinPlatform::SetAdditiveBlending(true);
        WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.70f, 0.82f, 1.0f, m_lightningFlash * 0.42f});
        WinPlatform::SetAdditiveBlending(false);
    }

    // Brief tactile screen flash on death or shield-break impact
    if (m_hitFlashTimer > 0.0f) {
        float f = std::max(0.0f, std::min(1.0f, m_hitFlashTimer / m_hitFlashMax));
        Color4 fc = m_hitFlashColor;
        fc.a *= f;
        WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, fc);
    }

    const float uiOffX = (baseW - 480.0f) * 0.5f;
    if (m_isMiniGame) {
        const char* mgTitle = Loc::L("THE POSSIBLE GAME", "不可能的游戏");
        float mtW = m_font.GetStringWidth(mgTitle, 0.30f);
        m_font.Render(uiOffX + (480.0f - mtW) * 0.5f, 8.0f, mgTitle, 0.30f, {1.0f, 0.96f, 0.55f, 1.0f});
        if (m_miniGameBannerY > -49.0f) {
            char dBuf[32];
            std::snprintf(dBuf, sizeof(dBuf), Loc::L("DEATHS: %d", "死亡: %d"), m_deaths);
            m_font.Render(14.0f, 28.0f + m_miniGameBannerY, dBuf, 0.28f, {1.0f, 0.85f, 0.40f, 1.0f});
        }
        if (m_miniGameVictory) {
            float alpha = std::min(1.0f, m_miniGameVictoryBlend / 255.0f);
            WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.0f, 0.0f, 0.0f, alpha});
            const char* vic = Loc::L("VICTORY!", "通关胜利!");
            float vw = m_font.GetStringWidth(vic, 0.55f);
            m_font.Render(uiOffX + (480.0f - vw) * 0.5f, 148.0f, vic, 0.55f, {1.0f, 0.95f, 0.30f, 1.0f});
        }
    }

    // Golden "SECRET ITEM FOUND!" floating toast banner
    if (m_secretToastTimer > 0.0f) {
        float alpha = std::min(1.0f, m_secretToastTimer * 1.5f);
        WinPlatform::DrawQuad(uiOffX + 118.0f, 32.0f, 244.0f, 32.0f, {0.10f, 0.08f, 0.02f, 0.85f * alpha});
        WinPlatform::DrawQuad(uiOffX + 118.0f, 32.0f, 244.0f, 2.0f, {1.0f, 0.86f, 0.22f, alpha});
        WinPlatform::DrawQuad(uiOffX + 118.0f, 62.0f, 244.0f, 2.0f, {1.0f, 0.86f, 0.22f, alpha});
        if (!m_secretToastSprite.empty() && m_atlases.FindSprite(m_secretToastSprite)) {
            m_atlases.DrawSpriteCentered(m_secretToastSprite, uiOffX + 138.0f, 48.0f, 0.42f, 0.42f, 0.0f, {1, 1, 1, alpha});
        }
        m_font.Render(uiOffX + 160.0f, 41.0f, Loc::L("SECRET ITEM FOUND!", "发现隐藏彩蛋!"), 0.34f, {1.0f, 0.92f, 0.30f, alpha});
    }
}
