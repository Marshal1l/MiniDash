#include "game/World.h"
#include "game/InkMechanismCatalog.h"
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
        if (r.typeId == InkTid::kArmoredPogoDrone) {
            return Overlaps(hx1, hy1, hx2, hy2, r.x1 + 4.0f, r.y1 + 6.0f, r.x2 - 4.0f, r.y2 - 2.0f);
        }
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
    EnsureInkCyberTexturesLoaded();
    return true;
}

void World::EnsureInkCyberTexturesLoaded() {
    if (m_inkCyberBgsLoaded) return;
    static const char* kPaths[13] = {
        "backgrounds/ink_cyber_dawn.jpg",
        "backgrounds/ink_cyber_dusk.jpg",
        "backgrounds/ink_cyber_storm.jpg",
        "backgrounds/ink_cyber_bloodmoon.jpg",
        "backgrounds/ink_cyber_hub.jpg",
        "backgrounds/ink_cyber_facility.jpg",
        "backgrounds/ink_cyber_rooftop.jpg",
        "backgrounds/ink_bg_sky_palace.jpg",
        "backgrounds/ink_bg_sakura_day.jpg",
        "backgrounds/ink_bg_jade_crystal.jpg",
        "backgrounds/ink_bg_aurora_peak.jpg",
        "backgrounds/ink_bg_golden_citadel.jpg",
        "backgrounds/ink_bg_crystal_cavern.jpg"
    };
    static const char* kSpritePaths[4] = {
        "backgrounds/ink_sprite_boss2.png",
        "backgrounds/ink_sprite_turret.png",
        "backgrounds/ink_vfx_portal.png",
        "backgrounds/ink_vfx_burst.png"
    };
    bool allOk = true;
    for (int i = 0; i < 13; ++i) {
        if (const Texture* t = m_atlases.LoadStandalone(kPaths[i])) {
            m_inkCyberBgs[i] = *t;
        } else {
            allOk = false;
        }
    }
    for (int i = 0; i < 4; ++i) {
        if (const Texture* t = m_atlases.LoadStandalone(kSpritePaths[i])) {
            m_inkSprites[i] = *t;
        } else {
            allOk = false;
        }
    }
    m_inkRenderer.SetCustomSprites(m_inkSprites[0].id, m_inkSprites[1].id,
                                   m_inkSprites[2].id, m_inkSprites[3].id);
    m_inkCyberBgsLoaded = allOk;
}

const Texture& World::GetInkCyberBg(int idx) const {
    static const Texture kEmpty{};
    if (idx < 0 || idx >= 13) return kEmpty;
    return m_inkCyberBgs[idx];
}

const Texture& World::GetInkSprite(int idx) const {
    static const Texture kEmpty{};
    if (idx < 0 || idx >= 4) return kEmpty;
    return m_inkSprites[idx];
}

void World::SpawnInkBurstFx(float x, float y, float size, const Color4& tint) {
    if (!m_ink.active) return;
    if (m_ink.bursts.size() >= 24) m_ink.bursts.erase(m_ink.bursts.begin());
    InkBurstFx fx;
    fx.x = x;
    fx.y = y;
    fx.size = size;
    fx.angleDeg = RandRange(0.0f, 360.0f);
    fx.maxLife = 0.24f;
    fx.life = fx.maxLife;
    fx.tint = tint;
    m_ink.bursts.push_back(fx);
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
    m_tuning.weatherOverride = std::max(-1, std::min(6, m_tuning.weatherOverride));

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
    if (m_tuning.weatherOverride >= 0) return m_tuning.weatherOverride;
    if (m_ink.active) return (m_ink.mood == 2) ? 4 : 6;
    if (IsInkWashMode()) return 6;
    const int effTheme = GetEffectiveThemeIdx();
    return ThemeCatalog::GetThemeSpec(effTheme).weatherMode;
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
    m_vfxRetro = std::max(0, std::min(8, retroFilter));
    m_vfxDarkLight = std::max(0, std::min(3, darkLight));
    m_vfxDistortion = std::max(0.0f, std::min(1.5f, distortion));
    m_vfxAudioReactive = std::max(0.0f, std::min(1.5f, audioReactive));
    if (!IsInkWashMode()) {
        m_inkMarks.clear();
        m_scarfInit = false;
    }
}

void World::SpawnInkJumpSplash(float x, float y, float dirX) {
    if (!IsInkWashMode()) return;
    constexpr size_t kMaxInkMarks = 160;
    auto pushMark = [&](const InkMark& im) {
        if (m_inkMarks.size() >= kMaxInkMarks) {
            m_inkMarks.erase(m_inkMarks.begin());
        }
        m_inkMarks.push_back(im);
    };
    // Expanding horizontal calligraphy flick at takeoff
    InkMark flick;
    flick.kind = 2;
    flick.x = x; flick.y = y - 1.0f;
    flick.w = 22.0f; flick.h = 3.2f;
    flick.angleDeg = dirX * -8.0f;
    flick.life = flick.maxLife = 0.42f;
    flick.growT = 0.10f;
    flick.color = { 0.09f, 0.09f, 0.08f, 0.82f };
    pushMark(flick);
    for (int i = 0; i < 7; ++i) {
        InkMark d;
        d.kind = 0;
        d.x = x + RandRange(-8.0f, 8.0f);
        d.y = y - RandRange(0.0f, 3.0f);
        d.vx = RandRange(-95.0f, 95.0f) + dirX * 35.0f;
        d.vy = RandRange(-135.0f, -40.0f);
        d.w = d.h = RandRange(2.4f, 5.2f);
        d.angleDeg = RandRange(0.0f, 180.0f);
        d.life = d.maxLife = RandRange(0.32f, 0.58f);
        d.growT = 0.06f;
        d.color = { 0.08f, 0.08f, 0.07f, 0.86f };
        pushMark(d);
    }
}

void World::SpawnInkLandBlot(float x, float y, bool isGiant) {
    if (!IsInkWashMode()) return;
    constexpr size_t kMaxInkMarks = 160;
    auto pushMark = [&](const InkMark& im) {
        if (m_inkMarks.size() >= kMaxInkMarks) {
            m_inkMarks.erase(m_inkMarks.begin());
        }
        m_inkMarks.push_back(im);
    };
    const float sc = isGiant ? 1.45f : 1.0f;
    // Central spreading sumi-ink blot (浓墨点)
    InkMark blot;
    blot.kind = 0;
    blot.x = x; blot.y = y - 0.5f;
    blot.w = 18.0f * sc; blot.h = 5.4f * sc;
    blot.life = blot.maxLife = 3.2f;
    blot.growT = 0.15f;
    blot.color = { 0.08f, 0.08f, 0.07f, 0.84f };
    pushMark(blot);
    for (int i = 0; i < 7; ++i) {
        float side = (i & 1) ? 1.0f : -1.0f;
        InkMark fleck;
        fleck.kind = 0;
        fleck.x = x + side * RandRange(3.0f, 12.0f * sc);
        fleck.y = y - RandRange(1.0f, 4.0f);
        fleck.vx = side * RandRange(45.0f, 145.0f * sc);
        fleck.vy = RandRange(-115.0f, -35.0f);
        fleck.w = fleck.h = RandRange(2.2f, 4.6f) * sc;
        fleck.angleDeg = RandRange(0.0f, 180.0f);
        fleck.life = fleck.maxLife = RandRange(0.45f, 1.05f);
        fleck.growT = 0.06f;
        fleck.color = { 0.09f, 0.09f, 0.08f, 0.88f };
        pushMark(fleck);
    }
}

void World::SpawnInkWallStreak(float x, float y, int wallNormal) {
    if (!IsInkWashMode()) return;
    constexpr size_t kMaxInkMarks = 160;
    auto pushMark = [&](const InkMark& im) {
        if (m_inkMarks.size() >= kMaxInkMarks) {
            m_inkMarks.erase(m_inkMarks.begin());
        }
        m_inkMarks.push_back(im);
    };
    // Ragged vertical dry-brush scrape (干墨擦痕) along wall face
    float faceX = x + (wallNormal > 0 ? 1.0f : -1.0f);
    InkMark s1;
    s1.kind = 1;
    s1.x = faceX; s1.y = y + RandRange(-2.0f, 2.0f);
    s1.w = 2.6f; s1.h = RandRange(12.0f, 20.0f);
    s1.angleDeg = RandRange(-3.0f, 3.0f);
    s1.life = s1.maxLife = 2.6f;
    s1.growT = 0.05f;
    s1.color = { 0.10f, 0.10f, 0.09f, 0.72f };
    pushMark(s1);
    InkMark s2 = s1;
    s2.x = faceX + (wallNormal > 0 ? -1.8f : 1.8f);
    s2.y = y + RandRange(2.0f, 7.0f);
    s2.w = 1.4f; s2.h = RandRange(6.0f, 11.0f);
    s2.color.a = 0.48f;
    pushMark(s2);
}

void World::SpawnInkDashBrush(float x, float y, float vx, float vy) {
    if (!IsInkWashMode()) return;
    constexpr size_t kMaxInkMarks = 160;
    auto pushMark = [&](const InkMark& im) {
        if (m_inkMarks.size() >= kMaxInkMarks) {
            m_inkMarks.erase(m_inkMarks.begin());
        }
        m_inkMarks.push_back(im);
    };
    float angDeg = std::atan2(vy, vx) * kRadToDeg;
    float nx = -std::sin(angDeg / kRadToDeg);
    float ny =  std::cos(angDeg / kRadToDeg);
    InkMark mainStroke;
    mainStroke.kind = 2;
    mainStroke.x = x; mainStroke.y = y;
    mainStroke.w = RandRange(24.0f, 34.0f);
    mainStroke.h = RandRange(4.8f, 6.8f);
    mainStroke.angleDeg = angDeg;
    mainStroke.life = mainStroke.maxLife = 0.60f;
    mainStroke.growT = 0.06f;
    mainStroke.color = { 0.07f, 0.07f, 0.07f, 0.82f };
    pushMark(mainStroke);
    for (int k = 0; k < 2; ++k) {
        float off = (k == 0 ? 1.0f : -1.0f) * RandRange(4.0f, 7.5f);
        InkMark bristle;
        bristle.kind = 2;
        bristle.x = x + nx * off; bristle.y = y + ny * off;
        bristle.w = RandRange(16.0f, 26.0f);
        bristle.h = RandRange(1.4f, 2.3f);
        bristle.angleDeg = angDeg + RandRange(-2.5f, 2.5f);
        bristle.life = bristle.maxLife = 0.48f;
        bristle.growT = 0.04f;
        bristle.color = { 0.12f, 0.12f, 0.11f, 0.56f };
        pushMark(bristle);
    }
}

void World::SpawnInkDeathBloom(float x, float y) {
    if (!IsInkWashMode()) return;
    constexpr size_t kMaxInkMarks = 160;
    auto pushMark = [&](const InkMark& im) {
        if (m_inkMarks.size() >= kMaxInkMarks) {
            m_inkMarks.erase(m_inkMarks.begin());
        }
        m_inkMarks.push_back(im);
    };
    // 8 overlapping blooming sumi-ink petals diffusing into Xuan paper (水墨晕开消散)
    for (int i = 0; i < 8; ++i) {
        float a = (float)i * (kPi * 2.0f / 8.0f) + RandRange(-0.25f, 0.25f);
        float dist = RandRange(2.0f, 14.0f);
        InkMark b;
        b.kind = 3;
        b.x = x + std::cos(a) * dist;
        b.y = y + std::sin(a) * dist;
        b.vx = std::cos(a) * RandRange(12.0f, 34.0f);
        b.vy = std::sin(a) * RandRange(12.0f, 34.0f);
        b.w = RandRange(14.0f, 24.0f);
        b.h = RandRange(12.0f, 22.0f);
        b.angleDeg = RandRange(0.0f, 180.0f);
        b.life = b.maxLife = 1.10f;
        b.growT = 1.10f;
        b.color = (i < 3) ? Color4{ 0.06f, 0.06f, 0.06f, 0.85f }
                          : Color4{ 0.16f, 0.18f, 0.17f, 0.62f };
        pushMark(b);
    }
    // 9 vivid Cinnabar vermilion droplets (朱砂血滴)
    for (int i = 0; i < 9; ++i) {
        float a = RandRange(0.0f, kPi * 2.0f);
        float spd = RandRange(85.0f, 220.0f);
        InkMark cd;
        cd.kind = 4;
        cd.x = x + RandRange(-5.0f, 5.0f);
        cd.y = y + RandRange(-5.0f, 5.0f);
        cd.vx = std::cos(a) * spd;
        cd.vy = std::sin(a) * spd - 65.0f;
        cd.w = cd.h = RandRange(3.2f, 6.2f);
        cd.angleDeg = RandRange(0.0f, 180.0f);
        cd.life = cd.maxLife = RandRange(0.45f, 0.88f);
        cd.growT = 0.08f;
        cd.color = { 0.88f, 0.16f, 0.11f, 0.94f };
        pushMark(cd);
    }
}

void World::UpdateHeroScarf(float dt) {
    if (!IsInkWashMode() || m_hero.dead || m_hero.inCannonRectIdx >= 0 || IsHeroHiddenInUfo()) {
        m_scarfInit = false;
        return;
    }
    float anchorX = m_hero.CenterX() + (m_hero.facingRight ? -4.0f : 4.0f);
    float anchorY = m_hero.CenterY() - 2.0f;
    if (!m_scarfInit || std::hypot(anchorX - m_scarfX[0], anchorY - m_scarfY[0]) > 120.0f) {
        for (int i = 0; i < 7; ++i) {
            m_scarfX[i] = anchorX + (float)i * (m_hero.facingRight ? -4.2f : 4.2f);
            m_scarfY[i] = anchorY + (float)i * 0.4f;
        }
        m_scarfInit = true;
        return;
    }
    m_scarfX[0] = anchorX;
    m_scarfY[0] = anchorY;
    float windX = (m_hero.facingRight ? -52.0f : 52.0f) - m_hero.vx * 0.16f;
    const float segLen = 4.5f;
    for (int i = 1; i < 7; ++i) {
        float waveY = std::sin(m_globalTime * 7.8f + (float)i * 0.95f) * 38.0f + 16.0f;
        m_scarfX[i] += windX * dt;
        m_scarfY[i] += waveY * dt;
        float dx = m_scarfX[i] - m_scarfX[i - 1];
        float dy = m_scarfY[i] - m_scarfY[i - 1];
        float d = std::hypot(dx, dy);
        if (d > 0.001f) {
            m_scarfX[i] = m_scarfX[i - 1] + (dx / d) * segLen;
            m_scarfY[i] = m_scarfY[i - 1] + (dy / d) * segLen;
        }
    }
}

void World::DrawHeroScarf(float drawCamX, float drawCamY) {
    if (!IsInkWashMode() || !m_scarfInit || m_hero.dead || m_hero.inCannonRectIdx >= 0 || IsHeroHiddenInUfo()) return;
    for (int i = 0; i < 6; ++i) {
        float x0 = m_scarfX[i] - drawCamX;
        float y0 = m_scarfY[i] - drawCamY;
        float x1 = m_scarfX[i + 1] - drawCamX;
        float y1 = m_scarfY[i + 1] - drawCamY;
        float dx = x1 - x0;
        float dy = y1 - y0;
        float len = std::hypot(dx, dy) + 1.2f;
        float ang = std::atan2(dy, dx) * kRadToDeg;
        float t = (float)i / 5.0f;
        float th = 5.0f * (1.0f - t) + 1.4f * t;
        Color4 c{ 0.96f - 0.08f * t, 0.14f + 0.03f * t, 0.10f, 0.98f - 0.10f * t };
        WinPlatform::DrawRotatedQuad((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, len, th, ang, c);
    }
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
        const float prevZ = m_prevEffectiveZoom;
        m_displayZoom = m_cameraZoom;
        const float newZ = GetEffectiveZoom();
        const float baseW = WinPlatform::GetBaseVirtualWidth();
        const float baseH = WinPlatform::GetBaseVirtualHeight();
        if (prevZ > 0.01f && std::fabs(newZ - prevZ) > 1e-4f) {
            m_camX += (baseW / prevZ - baseW / newZ) * 0.5f;
            m_camY += (baseH / prevZ - baseH / newZ) * 0.5f;
        }
        m_prevEffectiveZoom = newZ;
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
    m_dynamicSolidIndices.clear();
    m_staticSolidGrid.Clear();
    m_mechIndices.clear();
    m_triggerIndices.clear();
    m_waterSandIndices.clear();
    m_parentedIndices.clear();
    m_lightPropIndices.clear();

    std::vector<size_t> staticSolids;
    staticSolids.reserve(m_rects.size() / 2);
    float sMinX = 1e9f, sMinY = 1e9f, sMaxX = -1e9f, sMaxY = -1e9f;

    for (size_t i = 0; i < m_rects.size(); ++i) {
        const GameRect& r = m_rects[i];
        bool hasTrack = (r.moveDurationX > 0.01f || r.moveDurationY > 0.01f ||
                         (std::fabs(r.orbitSpeed) > 0.001f && std::fabs(r.orbitRadius) > 0.5f));
        if (r.typeId == 70 || r.typeId == 74 || r.typeId == 258 || r.typeId == 185) {
            m_lightPropIndices.push_back(i);
        }
        if (r.isSolid || r.origSolid || r.mech == MechType::ToggleBlock || InkMechCatalog::IsDynamicSolidTid(r.typeId)) {
            m_solidIndices.push_back(i);
            const bool isMovingOrDynamic = hasTrack || r.parentIdx >= 0 ||
                                           r.kind == RectKind::MovingPlatform ||
                                           r.kind == RectKind::CrumbleBlock ||
                                           r.typeId == InkTid::kPushBlock;
            if (isMovingOrDynamic) {
                m_dynamicSolidIndices.push_back(i);
            } else {
                staticSolids.push_back(i);
                sMinX = std::min(sMinX, r.x1); sMinY = std::min(sMinY, r.y1);
                sMaxX = std::max(sMaxX, r.x2); sMaxY = std::max(sMaxY, r.y2);
            }
        }
        if (r.parentIdx >= 0) {
            m_parentedIndices.push_back(i);
        }
        if (hasTrack || r.mech != MechType::None || r.kind == RectKind::CrumbleBlock ||
            r.kind == RectKind::Portal || r.typeId == 488 ||
            InkMechCatalog::IsInkEngineMechTid(r.typeId)) {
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
            r.kind == RectKind::SecretItem || r.kind == RectKind::ExitDoor ||
            r.typeId == InkTid::kFlipPlatform) {
            m_triggerIndices.push_back(i);
        }
    }

    if (!staticSolids.empty() && sMaxX >= sMinX && sMaxY >= sMinY) {
        constexpr float kCell = SolidSpatialGrid::kCellSize;
        const int minCx = (int)std::floor(sMinX / kCell);
        const int minCy = (int)std::floor(sMinY / kCell);
        const int maxCx = (int)std::floor(sMaxX / kCell);
        const int maxCy = (int)std::floor(sMaxY / kCell);
        const int cols = maxCx - minCx + 1;
        const int rows = maxCy - minCy + 1;
        if (cols > 0 && rows > 0 && (size_t)cols * (size_t)rows <= 65536) {
            m_staticSolidGrid.minCx = minCx;
            m_staticSolidGrid.minCy = minCy;
            m_staticSolidGrid.cols = cols;
            m_staticSolidGrid.rows = rows;
            m_staticSolidGrid.cells.resize((size_t)cols * (size_t)rows);
            for (size_t idx : staticSolids) {
                const GameRect& r = m_rects[idx];
                int cx0 = std::max(0, (int)std::floor(r.x1 / kCell) - minCx);
                int cx1 = std::min(cols - 1, (int)std::floor(r.x2 / kCell) - minCx);
                int cy0 = std::max(0, (int)std::floor(r.y1 / kCell) - minCy);
                int cy1 = std::min(rows - 1, (int)std::floor(r.y2 / kCell) - minCy);
                for (int cy = cy0; cy <= cy1; ++cy) {
                    for (int cx = cx0; cx <= cx1; ++cx) {
                        m_staticSolidGrid.cells[(size_t)cy * (size_t)cols + (size_t)cx].push_back(idx);
                    }
                }
            }
        } else {
            // Extreme coordinates fallback: keep all solids in dynamic list
            m_dynamicSolidIndices.insert(m_dynamicSolidIndices.end(), staticSolids.begin(), staticSolids.end());
        }
    }
    m_solidQueryStamp.assign(m_rects.size(), 0);
    m_solidQueryTick = 0;
}

void World::QuerySolidsInBox(float x1, float y1, float x2, float y2, std::vector<size_t>& out) const {
    out.clear();
    if (m_staticSolidGrid.cells.empty()) {
        out = m_solidIndices;
        return;
    }
    if (++m_solidQueryTick == 0) {
        std::fill(m_solidQueryStamp.begin(), m_solidQueryStamp.end(), 0);
        m_solidQueryTick = 1;
    }
    const uint32_t tick = m_solidQueryTick;
    constexpr float kCell = SolidSpatialGrid::kCellSize;
    int cx0 = (int)std::floor(x1 / kCell) - m_staticSolidGrid.minCx;
    int cx1 = (int)std::floor(x2 / kCell) - m_staticSolidGrid.minCx;
    int cy0 = (int)std::floor(y1 / kCell) - m_staticSolidGrid.minCy;
    int cy1 = (int)std::floor(y2 / kCell) - m_staticSolidGrid.minCy;
    if (cx1 >= 0 && cx0 < m_staticSolidGrid.cols && cy1 >= 0 && cy0 < m_staticSolidGrid.rows) {
        cx0 = std::max(0, cx0); cx1 = std::min(m_staticSolidGrid.cols - 1, cx1);
        cy0 = std::max(0, cy0); cy1 = std::min(m_staticSolidGrid.rows - 1, cy1);
        for (int cy = cy0; cy <= cy1; ++cy) {
            const size_t rowBase = (size_t)cy * (size_t)m_staticSolidGrid.cols;
            for (int cx = cx0; cx <= cx1; ++cx) {
                for (size_t idx : m_staticSolidGrid.cells[rowBase + (size_t)cx]) {
                    if (m_solidQueryStamp[idx] != tick) {
                        m_solidQueryStamp[idx] = tick;
                        out.push_back(idx);
                    }
                }
            }
        }
    }
    for (size_t idx : m_dynamicSolidIndices) {
        if (m_solidQueryStamp[idx] != tick) {
            m_solidQueryStamp[idx] = tick;
            out.push_back(idx);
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

int World::CountActiveInkEnemies() const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.active && (r.typeId == 173 || r.mech == MechType::Monster || r.mech == MechType::ChasingEnemy)) {
            cnt++;
        }
    }
    return cnt;
}

int World::CountInkEnemiesByType(int tid) const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.active && r.typeId == tid) cnt++;
    }
    return cnt;
}

int World::CountActiveByType(int typeId) const {
    return CountInkEnemiesByType(typeId);
}

size_t World::CountReflectedProjectiles() const {
    size_t cnt = 0;
    for (const auto& p : m_projectiles) {
        if (p.reflected) cnt++;
    }
    return cnt;
}

static float InkPointToSegDistSq(float px, float py, float x1, float y1, float x2, float y2) {
    const float dx = x2 - x1;
    const float dy = y2 - y1;
    const float lenSq = dx * dx + dy * dy;
    if (lenSq < 0.001f) {
        const float ex = px - x1, ey = py - y1;
        return ex * ex + ey * ey;
    }
    const float t = std::max(0.0f, std::min(1.0f, ((px - x1) * dx + (py - y1) * dy) / lenSq));
    const float cx = x1 + dx * t;
    const float cy = y1 + dy * t;
    const float ex = px - cx, ey = py - cy;
    return ex * ex + ey * ey;
}

static void GetInkBossHitbox(const InkBossState& b, float& bx1, float& by1, float& bx2, float& by2, float& hitCY) {
    switch (b.bossType) {
        case 1:  bx1 = b.x - 32.0f; by1 = b.y - 34.0f; bx2 = b.x + 32.0f; by2 = b.y + 30.0f; hitCY = b.y; break;
        case 2:  bx1 = b.x - 20.0f; by1 = b.y - 46.0f; bx2 = b.x + 20.0f; by2 = b.y;         hitCY = b.y - 23.0f; break;
        case 3:  bx1 = b.x - 20.0f; by1 = b.y - 26.0f; bx2 = b.x + 20.0f; by2 = b.y + 26.0f; hitCY = b.y; break;
        case 4:  bx1 = b.x - 24.0f; by1 = b.y - 52.0f; bx2 = b.x + 24.0f; by2 = b.y;         hitCY = b.y - 26.0f; break;
        case 5:  bx1 = b.x - 24.0f; by1 = b.y - 28.0f; bx2 = b.x + 24.0f; by2 = b.y + 26.0f; hitCY = b.y;         break;
        case 6:
            if (b.hp <= 5) { bx1 = b.x - 28.0f; by1 = b.y - 26.0f; bx2 = b.x + 28.0f; by2 = b.y + 24.0f; hitCY = b.y; }
            else           { bx1 = b.x - 42.0f; by1 = b.y - 52.0f; bx2 = b.x + 42.0f; by2 = b.y;         hitCY = b.y - 26.0f; }
            break;
        case 7:  bx1 = b.x - 22.0f; by1 = b.y - 28.0f; bx2 = b.x + 22.0f; by2 = b.y + 26.0f; hitCY = b.y;         break;
        case 8:  bx1 = b.x - 42.0f; by1 = b.y - 122.0f; bx2 = b.x + 36.0f; by2 = b.y - 16.0f; hitCY = b.y - 70.0f; break;
        case 9:
            if (b.hp <= 4) { bx1 = b.x - 30.0f; by1 = b.y - 34.0f; bx2 = b.x + 30.0f; by2 = b.y + 32.0f; hitCY = b.y; }
            else           { bx1 = b.x - 52.0f; by1 = b.y - 112.0f; bx2 = b.x + 42.0f; by2 = b.y - 10.0f; hitCY = b.y - 62.0f; }
            break;
        case 10:
            if (b.mainHp <= 0 && b.twinActive && b.twinHp > 0) {
                bx1 = b.twinX - 18.0f; by1 = b.twinY - 18.0f; bx2 = b.twinX + 18.0f; by2 = b.twinY + 18.0f; hitCY = b.twinY;
            } else {
                bx1 = b.x - 18.0f; by1 = b.y - 44.0f; bx2 = b.x + 18.0f; by2 = b.y; hitCY = b.y - 22.0f;
            }
            break;
        case 11: bx1 = b.x - 27.0f; by1 = b.y - 29.0f; bx2 = b.x + 27.0f; by2 = b.y + 29.0f; hitCY = b.y; break;
        default: bx1 = b.x - 20.0f; by1 = b.y - 46.0f; bx2 = b.x + 20.0f; by2 = b.y;         hitCY = b.y - 24.0f; break;
    }
}

static void GetInkTwinHitbox(const InkBossState& b, float& tx1, float& ty1, float& tx2, float& ty2, float& hitCY) {
    tx1 = b.twinX - 18.0f;
    ty1 = b.twinY - 18.0f;
    tx2 = b.twinX + 18.0f;
    ty2 = b.twinY + 18.0f;
    hitCY = b.twinY;
}

int World::CountActiveInkShockwaves() const {
    int cnt = 0;
    if (m_ink.boss.active) {
        for (int i = 0; i < 4; ++i) {
            if (m_ink.boss.waves[i].active) cnt++;
        }
    }
    return cnt;
}

int World::CountActiveInkBossHazards() const {
    int cnt = 0;
    if (!m_ink.boss.active) return 0;
    const InkBossState& b = m_ink.boss;
    for (int i = 0; i < 4; ++i) if (b.waves[i].active) cnt++;
    for (int i = 0; i < 6; ++i) if (b.lines[i].active) cnt++;
    for (int i = 0; i < 6; ++i) if (b.pillars[i].active) cnt++;
    for (int i = 0; i < 10; ++i) if (b.blades[i].active) cnt++;
    if (b.twinActive) cnt++;
    return cnt;
}

void World::DebugSetInkBossHp(int hp) {
    if (!m_ink.boss.active) return;
    m_ink.boss.hp = std::max(0, std::min(m_ink.boss.maxHp, hp));
    if (m_ink.boss.bossType == 10) {
        m_ink.boss.mainHp = std::min(m_ink.boss.mainMaxHp, (m_ink.boss.hp + 1) / 2);
        m_ink.boss.twinHp = std::max(0, m_ink.boss.hp - m_ink.boss.mainHp);
        m_ink.boss.twinActive = (m_ink.boss.twinHp > 0);
    }
    m_ink.boss.invulnTimer = 0.0f;
    m_ink.boss.twinInvulnTimer = 0.0f;
}

static int AllocBossBlade(InkBossState& b, int fallbackKind) {
    for (int idx = 0; idx < 10; ++idx) {
        if (!b.blades[idx].active) return idx;
    }
    int pick = -1;
    float minT = 1e9f;
    for (int idx = 0; idx < 10; ++idx) {
        if (!b.blades[idx].reflected && b.blades[idx].kind == fallbackKind && b.blades[idx].timer < minT) {
            minT = b.blades[idx].timer;
            pick = idx;
        }
    }
    if (pick >= 0) return pick;
    minT = 1e9f;
    for (int idx = 0; idx < 10; ++idx) {
        if (!b.blades[idx].reflected && b.blades[idx].timer < minT) {
            minT = b.blades[idx].timer;
            pick = idx;
        }
    }
    return (pick >= 0) ? pick : 0;
}

void World::DebugForceInkBossAttack(int attackIdx) {
    StartInkBossMove(attackIdx, true);
}

void World::StartInkBossMove(int attackIdx, bool clearHazards) {
    if (!m_ink.boss.active || m_ink.boss.state == InkBossState::Dying) return;
    InkBossState& b = m_ink.boss;
    b.invulnTimer = 0.0f;
    b.facingRight = (m_hero.CenterX() >= b.x);
    b.vx = 0.0f;
    b.vy = 0.0f;
    b.twinVx = 0.0f;
    b.twinVy = 0.0f;
    if (b.bossType != 10) {
        b.twinActive = false;
    } else {
        b.twinActive = (b.twinHp > 0);
    }
    b.windPushVx = 0.0f;
    b.contactGrace = 0.0f;
    const int phase = b.maxHp - b.hp;
    const float spdMul = 1.0f + (float)std::max(0, phase) * 0.12f;
    if (b.bossType == 2) {
        const bool p2 = (b.hp <= 4);
        const int sel = ((attackIdx % 4) + 4) % 4;
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
        if (clearHazards) {
            for (int i = 0; i < 4; ++i) b.waves[i].active = false;
            for (int i = 0; i < 10; ++i) b.blades[i].active = false;
        }
        b.comboStep = 0;
        b.subWaveCount = 0;
        b.subTimer = 0.0f;
        if (sel == 0) {
            // FanGustCast: glide smoothly to nearer arena edge, windup, then push + 3 wind crescents
            const bool toLeft = (b.x < midX);
            b.targetX = toLeft ? (b.arenaLeft + 62.0f) : (b.arenaRight - 62.0f);
            b.targetY = b.floorY;
            b.facingRight = toLeft;
            b.state = InkBossState::FanGustCast;
            b.stateTimer = 0.50f;
        } else if (sel == 1) {
            // FanRicochetCast: smooth parabolic hop up, launch 1 (P1) or 2 (P2) bouncing iron-fan discs
            b.iaiStartX = b.x;
            b.targetX = std::max(b.arenaLeft + 110.0f, std::min(b.arenaRight - 110.0f, b.x));
            b.targetY = b.floorY - 110.0f;
            b.state = InkBossState::FanRicochetCast;
            b.stateTimer = 0.38f;
        } else if (sel == 2) {
            // FanVaultArc: crouch telegraph, smooth parabolic fan-spinning leap across player (P2 chains return arc!)
            const float dir = (m_hero.CenterX() >= b.x) ? 1.0f : -1.0f;
            b.facingRight = (dir > 0.0f);
            b.iaiStartX = b.x;
            b.targetX = std::max(b.arenaLeft + 54.0f, std::min(b.arenaRight - 54.0f, m_hero.CenterX() + dir * 70.0f));
            b.targetY = b.floorY;
            b.subWaveCount = p2 ? 1 : 0;
            b.state = InkBossState::FanVaultArc;
            b.stateTimer = 0.44f;
        } else {
            // FanCycloneCast (P2): smooth glide to arena center-low, unleash 2 ground cyclone waves + 4 radial wind orbs
            b.targetX = midX;
            b.targetY = b.floorY - 56.0f;
            b.state = InkBossState::FanCycloneCast;
            b.stateTimer = 0.48f;
        }
        return;
    }
    if (b.bossType == 3) {
        const bool p2 = (b.hp <= 5);
        const bool p3 = (b.hp <= 2);
        const int sel = ((attackIdx % 4) + 4) % 4;
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
        if (clearHazards) {
            for (int i = 0; i < 6; ++i) b.lines[i].active = false;
            for (int i = 0; i < 6; ++i) b.pillars[i].active = false;
            for (int i = 0; i < 10; ++i) b.blades[i].active = false;
        }
        b.subWaveCount = 0;
        b.subTimer = 0.0f;
        if (sel == 0) {
            b.x = midX; b.y = b.hoverBaseY - 22.0f;
            const int cnt = p2 ? 6 : 5;
            const float span = b.arenaRight - b.arenaLeft;
            const float maxT = p3 ? 0.54f : (p2 ? 0.60f : 0.68f);
            for (int k = 0; k < cnt; ++k) {
                InkBossHazardLine& ln = b.lines[k];
                ln.active = true; ln.lethal = false;
                const float frac = (cnt > 1) ? ((float)k / (float)(cnt - 1)) : 0.5f;
                const float baseX = b.arenaLeft + 40.0f + (span - 80.0f) * frac;
                const float tilt = ((k & 1) == 0) ? 165.0f : -165.0f;
                ln.x1 = std::max(b.arenaLeft, std::min(b.arenaRight, baseX));
                ln.y1 = b.floorY - 265.0f;
                ln.x2 = std::max(b.arenaLeft, std::min(b.arenaRight, ln.x1 + tilt));
                ln.y2 = b.floorY;
                ln.maxTimer = maxT;
                ln.timer = maxT;
            }
            b.subWaveCount = p2 ? 1 : 0; // P2/P3 fires a second crisscrossed wave!
            b.subTimer = maxT + 0.24f;
            b.state = InkBossState::WebWeave;
            b.stateTimer = p2 ? (maxT * 2.0f + 0.54f) : (maxT + 0.30f);
        } else if (sel == 1) {
            const bool fromLeft = (m_hero.CenterX() >= midX);
            b.x = fromLeft ? (b.arenaLeft + 52.0f) : (b.arenaRight - 52.0f);
            b.y = b.floorY - 40.0f;
            b.facingRight = fromLeft;
            b.state = InkBossState::NeedleTelegraph;
            b.stateTimer = p3 ? 0.30f : (p2 ? 0.35f : 0.42f);
        } else if (sel == 2) {
            b.y = b.hoverBaseY - 10.0f;
            b.subWaveCount = p2 ? 6 : 5;
            b.subTimer = 0.0f;
            b.state = InkBossState::PillarCast;
            b.stateTimer = p2 ? 1.85f : 1.75f;
        } else {
            b.x = midX; b.y = b.hoverBaseY + 18.0f;
            b.subWaveCount = p2 ? 1 : 0; // P2/P3 fires second offset 8-bolt ring
            b.subTimer = 0.0f;
            b.comboStep = 0;
            b.state = InkBossState::CocoonBurst;
            b.stateTimer = p3 ? 0.36f : (p2 ? 0.42f : 0.48f);
        }
        return;
    }
    if (b.bossType == 4) {
        const bool p2 = (b.hp <= 4);
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
        if (clearHazards) {
            for (int i = 0; i < 10; ++i) b.blades[i].active = false;
        }
        if (attackIdx == 4) {
            // Explicit pre-teleport beacon preview / test state
            b.targetX = midX;
            b.targetY = b.floorY - 148.0f;
            b.pendingMove = 3;
            b.warpMaxTimer = 0.56f;
            b.state = InkBossState::WarpTelegraph;
            b.stateTimer = b.warpMaxTimer;
            b.afterX[0] = b.x; b.afterY[0] = b.y; b.afterAlpha[0] = 0.80f;
            SpawnInkBurstFx(b.x, b.y - 24.0f, 52.0f, { 0.14f, 0.96f, 1.0f, 0.90f });
            m_audio.PlaySoundEffect("ink_lantern", 0.72f);
            return;
        }
        const int sel = ((attackIdx % 4) + 4) % 4;
        if (sel == 0) {
            b.x = midX; b.y = b.floorY;
            b.subWaveCount = p2 ? 2 : 1;
            b.subTimer = 0.0f;
            b.state = InkBossState::SwordRainCast;
            b.stateTimer = p2 ? 1.85f : 1.35f;
        } else if (sel == 1) {
            b.y = b.floorY;
            b.comboStep = 3;
            b.facingRight = (m_hero.CenterX() >= b.x);
            b.state = InkBossState::ComboTelegraph;
            b.stateTimer = p2 ? 0.36f : 0.46f;
        } else if (sel == 2) {
            const bool heroLeft = (m_hero.CenterX() < midX);
            b.x = heroLeft ? (b.arenaRight - 64.0f) : (b.arenaLeft + 64.0f);
            b.y = b.floorY;
            b.facingRight = !heroLeft;
            b.state = InkBossState::WaveCast;
            b.stateTimer = p2 ? 0.38f : 0.48f;
        } else {
            b.x = midX; b.y = b.floorY - 148.0f;
            b.state = InkBossState::StarBurstTelegraph;
            b.stateTimer = p2 ? 0.42f : 0.52f;
        }
        return;
    }
    const int sel = ((attackIdx % 3) + 3) % 3;
    if (b.bossType == 1) {
        if (sel == 0) {
            b.state = InkBossState::OrbTelegraph;
            b.stateTimer = 0.42f / spdMul;
            b.orbsRemaining = (b.hp <= 3) ? 2 : 1;
            b.orbShotTimer = 0.0f;
        } else if (sel == 1) {
            const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
            b.x = midX;
            b.y = b.hoverBaseY - 18.0f;
            const bool heroLeft = (m_hero.CenterX() < midX);
            b.laserSweepStart = heroLeft ? 2.40f : 0.74f;
            b.laserSweepEnd   = heroLeft ? 0.74f : 2.40f;
            b.laserAngle = b.laserSweepStart;
            b.state = InkBossState::LaserTelegraph;
            b.stateTimer = (b.hp <= 3) ? 0.52f : 0.65f;
        } else {
            b.leapTargetX = std::max(b.arenaLeft + 56.0f, std::min(b.arenaRight - 56.0f, m_hero.CenterX()));
            b.state = InkBossState::DiveTelegraph;
            b.stateTimer = (b.hp <= 3) ? 0.46f : 0.55f;
        }
        return;
    }
    if (b.bossType == 5) {
        // Boss #6: Roulette Dice-Fiend (9 HP, DiceParade / SlotRoulette / MagicianClap / P2 JackpotFrenzy)
        const bool p2 = (b.hp <= 5);
        const int s = ((attackIdx % 4) + 4) % 4;
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
        if (clearHazards) {
            for (int i = 0; i < 6; ++i) b.lines[i].active = false;
            for (int i = 0; i < 10; ++i) b.blades[i].active = false;
        }
        b.comboStep = 0; b.subWaveCount = 0; b.subTimer = 0.0f; b.vx = 0.0f; b.vy = 0.0f;
        if (s == 0) {
            const bool toLeft = (b.x < midX);
            b.targetX = toLeft ? (b.arenaLeft + 70.0f) : (b.arenaRight - 70.0f);
            b.targetY = b.floorY - 82.0f;
            b.facingRight = toLeft;
            b.state = InkBossState::DiceParade;
            b.stateTimer = 0.52f;
        } else if (s == 1) {
            b.targetX = midX;
            b.targetY = b.floorY - 122.0f;
            b.state = InkBossState::SlotRoulette;
            b.stateTimer = 0.72f;
        } else if (s == 2) {
            b.targetX = midX;
            b.targetY = b.floorY - 145.0f;
            b.state = InkBossState::MagicianClap;
            b.stateTimer = 0.46f;
        } else {
            b.targetX = midX;
            b.targetY = b.floorY - 115.0f;
            b.subWaveCount = p2 ? 12 : 8;
            b.subTimer = 0.12f;
            b.state = InkBossState::JackpotFrenzy;
            b.stateTimer = 0.42f;
        }
        return;
    }
    if (b.bossType == 6) {
        // Boss #7: Iron-Drake Express (11 HP, P2<=8, P3<=5 unchained skull!)
        const bool p2 = (b.hp <= 8);
        const bool p3 = (b.hp <= 5);
        const int s = p3 ? 3 : (((attackIdx % 4) + 4) % 4);
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
        if (clearHazards) {
            for (int i = 0; i < 6; ++i) b.pillars[i].active = false;
            for (int i = 0; i < 10; ++i) b.blades[i].active = false;
        }
        b.comboStep = 0; b.subWaveCount = 0; b.subTimer = 0.0f; b.vx = 0.0f; b.vy = 0.0f;
        if (s == 0) {
            const bool goRight = (b.x < midX);
            b.targetX = goRight ? (b.arenaRight - 64.0f) : (b.arenaLeft + 64.0f);
            b.facingRight = goRight;
            b.state = InkBossState::SteamCharge;
            b.stateTimer = p2 ? 0.56f : 0.66f;
        } else if (s == 1) {
            b.targetX = p3 ? midX : b.x;
            b.targetY = p3 ? b.hoverBaseY : b.floorY;
            b.state = InkBossState::BoilerMortar;
            b.stateTimer = 0.56f;
        } else if (s == 2) {
            const bool goRight = (b.x < midX);
            b.targetX = goRight ? (b.arenaRight - 68.0f) : (b.arenaLeft + 68.0f);
            b.facingRight = goRight;
            b.state = InkBossState::FurnaceVent;
            b.stateTimer = 0.58f;
        } else {
            b.targetX = midX;
            b.targetY = b.hoverBaseY;
            b.state = InkBossState::DrakeInferno;
            b.stateTimer = 0.65f;
            b.subWaveCount = 6;
            b.subTimer = 0.36f;
        }
        return;
    }
    if (b.bossType == 7) {
        // Boss #8: Puppetmaster Opera (12 HP, PlumeWhip / MaskCarousel / CurtainDrop / Act3 MarionetteFinale)
        const bool act3 = (b.hp <= 4);
        const int s = ((attackIdx % 4) + 4) % 4;
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
        if (clearHazards) {
            for (int i = 0; i < 6; ++i) b.lines[i].active = false;
            for (int i = 0; i < 10; ++i) b.blades[i].active = false;
        }
        b.comboStep = 0; b.subWaveCount = 0; b.subTimer = 0.0f;
        if (s == 0) {
            const bool toLeft = (b.x >= midX);
            b.targetX = toLeft ? (b.arenaLeft + 74.0f) : (b.arenaRight - 74.0f);
            b.targetY = b.floorY - 110.0f;
            b.state = InkBossState::PlumeWhip;
            b.stateTimer = 0.52f;
        } else if (s == 1) {
            b.targetX = midX;
            b.targetY = b.floorY - 120.0f;
            b.state = InkBossState::MaskCarousel;
            b.stateTimer = 0.44f;
        } else if (s == 2) {
            b.targetX = midX;
            b.targetY = b.floorY - 175.0f;
            b.state = InkBossState::CurtainDrop;
            b.stateTimer = 0.52f;
        } else {
            b.targetX = midX;
            b.targetY = b.floorY - 140.0f;
            b.subWaveCount = act3 ? 2 : 1;
            b.subTimer = 0.28f;
            b.state = InkBossState::MarionetteFinale;
            b.stateTimer = 0.46f;
        }
        return;
    }
    if (b.bossType == 8) {
        // Boss #9: Bloom Lotus / 狂绽毒莲 (10 HP, LotusLunge / SeedBarrage / PetalBoomerang / P2 VineRumble)
        const int s = ((attackIdx % 4) + 4) % 4;
        if (clearHazards) {
            for (int i = 0; i < 6; ++i) b.lines[i].active = false;
            for (int i = 0; i < 6; ++i) b.pillars[i].active = false;
            for (int i = 0; i < 10; ++i) b.blades[i].active = false;
        }
        b.comboStep = 0; b.subWaveCount = 0; b.subTimer = 0.0f; b.vx = 0.0f; b.vy = 0.0f;
        b.facingRight = false;
        if (s == 0) {
            b.targetY = (b.bossPhase >= 1) ? (b.floorY - 126.0f)
                                           : (((b.attackIndex & 1) != 0) ? (b.floorY - 46.0f) : (b.floorY - 126.0f));
            b.iaiStartX = b.x - 16.0f;
            b.iaiTargetX = b.x - 16.0f;
            b.state = InkBossState::LotusLunge;
            b.stateTimer = 0.76f;
        } else if (s == 1) {
            b.state = InkBossState::SeedBarrage;
            b.stateTimer = 0.56f;
        } else if (s == 2) {
            b.state = InkBossState::PetalBoomerang;
            b.stateTimer = 0.64f;
        } else {
            b.state = InkBossState::VineRumble;
            b.stateTimer = 0.45f;
        }
        return;
    }
    if (b.bossType == 9) {
        // Boss #10: Abyssal Galleon / 沧溟妖舰 (13 HP, CannonSalvo / SharkSkim / JawLaser / MedusaGaze / EelSwarm)
        const int s = ((attackIdx % 5) + 5) % 5;
        if (clearHazards) {
            for (int i = 0; i < 6; ++i) b.lines[i].active = false;
            for (int i = 0; i < 6; ++i) b.pillars[i].active = false;
            for (int i = 0; i < 10; ++i) b.blades[i].active = false;
        }
        b.comboStep = 0; b.subWaveCount = 0; b.subTimer = 0.0f; b.vx = 0.0f; b.vy = 0.0f;
        b.facingRight = false;
        if (s == 0) {
            b.state = InkBossState::CannonSalvo;
            b.stateTimer = 0.52f;
        } else if (s == 1) {
            b.state = InkBossState::SharkSkim;
            b.stateTimer = 0.48f;
        } else if (s == 2) {
            b.targetY = ((b.attackIndex & 1) != 0) ? (b.floorY - 108.0f) : (b.floorY - 38.0f);
            b.state = InkBossState::JawLaser;
            b.stateTimer = 0.36f;
        } else if (s == 3) {
            b.targetX = b.arenaRight - 165.0f;
            b.targetY = b.hoverBaseY;
            b.state = InkBossState::MedusaGaze;
            b.stateTimer = 0.84f;
        } else {
            b.targetX = b.arenaRight - 155.0f;
            b.targetY = b.hoverBaseY;
            b.state = InkBossState::EelSwarm;
            b.stateTimer = 0.50f;
        }
        return;
    }
    if (b.bossType == 10) {
        // Boss #11: Concert Twins / 双煞 (12 HP = 6 Red Ground + 6 Cyan Aerial; Unified Beat Conductor!)
        if (clearHazards) {
            for (int i = 0; i < 6; ++i) b.lines[i].active = false;
            for (int i = 0; i < 6; ++i) b.pillars[i].active = false;
            for (int i = 0; i < 10; ++i) b.blades[i].active = false;
            for (int i = 0; i < 4; ++i) b.waves[i].active = false;
        }
        b.comboStep = 0; b.subWaveCount = 0; b.subTimer = 0.0f;
        b.twinBeatPhase = 0; b.mainLethal = false; b.twinLethal = false;
        b.vx = 0.0f; b.vy = 0.0f; b.twinVx = 0.0f; b.twinVy = 0.0f;
        const bool bothAlive = (b.mainHp > 0 && b.twinActive && b.twinHp > 0);
        if (bothAlive) {
            const int s = ((attackIdx % 4) + 4) % 4;
            if (s == 0)      { b.state = InkBossState::TwinScissor;    b.stateTimer = 0.42f; }
            else if (s == 1) { b.state = InkBossState::TwinPincer;     b.stateTimer = 0.46f; }
            else if (s == 2) { b.state = InkBossState::TwinPlungeWave; b.stateTimer = 0.42f; }
            else             { b.state = InkBossState::TwinCrossArc;   b.stateTimer = 0.40f; }
        } else if (b.mainHp > 0) {
            b.pendingMove = ((attackIdx % 2) + 2) % 2;
            b.state = InkBossState::TwinSoloGround;
            b.stateTimer = 0.36f;
        } else {
            b.pendingMove = ((attackIdx % 2) + 2) % 2;
            b.state = InkBossState::TwinSoloAerial;
            b.stateTimer = 0.36f;
        }
        return;
    }
    if (b.bossType == 11) {
        // Boss #12: Rhythm Drum-Fiend / 鼓魔 (10 HP, strict 120 BPM = 0.50s beat grid!)
        if (clearHazards) {
            for (int i = 0; i < 6; ++i) b.lines[i].active = false;
            for (int i = 0; i < 6; ++i) b.pillars[i].active = false;
            for (int i = 0; i < 10; ++i) b.blades[i].active = false;
            for (int i = 0; i < 4; ++i) b.waves[i].active = false;
        }
        b.comboStep = 0; b.subWaveCount = 0; b.subTimer = 0.0f;
        b.vx = 0.0f; b.vy = 0.0f; b.mainLethal = false;
        const int s = ((attackIdx % 3) + 3) % 3;
        if (s == 0)      { b.state = InkBossState::BeatThunder; b.stateTimer = 0.50f; }
        else if (s == 1) { b.state = InkBossState::BeatDash;    b.stateTimer = 0.50f; }
        else             { b.state = InkBossState::BeatVolley;  b.stateTimer = 0.50f; }
        return;
    }
    if (sel == 0) {
        b.y = b.floorY;
        b.iaiStartX = b.x;
        const float dir = b.facingRight ? 1.0f : -1.0f;
        b.iaiTargetX = std::max(b.arenaLeft + 26.0f, std::min(b.arenaRight - 26.0f, b.x + dir * 240.0f));
        b.state = InkBossState::IaiTelegraph;
        b.stateTimer = 0.56f / spdMul;
    } else if (sel == 1) {
        b.y = b.floorY;
        b.state = InkBossState::OrbTelegraph;
        b.stateTimer = 0.42f / spdMul;
        b.orbsRemaining = (phase >= 3) ? 3 : ((phase >= 1) ? 2 : 1);
        b.orbShotTimer = 0.0f;
    } else {
        b.state = InkBossState::LeapRise;
        b.stateTimer = 0.36f / spdMul;
        b.leapTargetX = std::max(b.arenaLeft + 52.0f, std::min(b.arenaRight - 52.0f, m_hero.CenterX()));
    }
}

void World::InitInkBossFromRects() {
    m_ink.boss.Clear();
    if (!m_ink.active) return;
    for (auto& r : m_rects) {
        if (r.typeId == 195 && std::fabs(r.param2 - 910.0f) < 0.5f) {
            r.active = false;
            r.visible = false;
        }
    }
    for (const auto& r : m_rects) {
        if (r.typeId == 904) {
            m_ink.boss.active = true;
            m_ink.boss.bossType = 0;
            m_ink.boss.maxHp = 5;
            m_ink.boss.spawnX = r.CenterX();
            m_ink.boss.spawnY = r.y2;
            m_ink.boss.floorY = r.y2;
            m_ink.boss.arenaLeft = (r.param1 > 100.0f) ? r.param1 : 4930.0f;
            m_ink.boss.arenaRight = (r.param2 > 100.0f) ? r.param2 : 5510.0f;
            m_ink.boss.ResetToSpawn();
            m_ink.boss.facingRight = (m_hero.CenterX() >= m_ink.boss.x);
            break;
        }
        if (r.typeId == 910) {
            m_ink.boss.active = true;
            m_ink.boss.bossType = 1;
            m_ink.boss.maxHp = 6;
            m_ink.boss.spawnX = r.CenterX();
            m_ink.boss.spawnY = r.CenterY();
            m_ink.boss.hoverBaseY = r.CenterY();
            m_ink.boss.floorY = (r.orbitPhase > 100.0f) ? r.orbitPhase : 5080.0f;
            m_ink.boss.arenaLeft = (r.param1 > 100.0f) ? r.param1 : 4930.0f;
            m_ink.boss.arenaRight = (r.param2 > 100.0f) ? r.param2 : 5530.0f;
            m_ink.boss.ResetToSpawn();
            m_ink.boss.facingRight = (m_hero.CenterX() >= m_ink.boss.x);
            break;
        }
        if (r.typeId == InkTid::kBoss3) {
            m_ink.boss.active = true;
            m_ink.boss.bossType = 2;
            m_ink.boss.maxHp = 7;
            m_ink.boss.spawnX = r.CenterX();
            m_ink.boss.spawnY = r.y2;
            m_ink.boss.floorY = r.y2;
            m_ink.boss.hoverBaseY = r.y2 - 110.0f;
            m_ink.boss.arenaLeft = (r.param1 > 100.0f) ? r.param1 : 4910.0f;
            m_ink.boss.arenaRight = (r.param2 > 100.0f) ? r.param2 : 5530.0f;
            m_ink.boss.ResetToSpawn();
            m_ink.boss.facingRight = (m_hero.CenterX() >= m_ink.boss.x);
            break;
        }
        if (r.typeId == InkTid::kBoss4) {
            m_ink.boss.active = true;
            m_ink.boss.bossType = 3;
            m_ink.boss.maxHp = 9;
            m_ink.boss.spawnX = r.CenterX();
            m_ink.boss.spawnY = r.CenterY();
            m_ink.boss.hoverBaseY = r.CenterY();
            m_ink.boss.floorY = (r.orbitPhase > 100.0f) ? r.orbitPhase : 5080.0f;
            m_ink.boss.arenaLeft = (r.param1 > 100.0f) ? r.param1 : 4900.0f;
            m_ink.boss.arenaRight = (r.param2 > 100.0f) ? r.param2 : 5560.0f;
            m_ink.boss.ResetToSpawn();
            m_ink.boss.facingRight = (m_hero.CenterX() >= m_ink.boss.x);
            break;
        }
        if (r.typeId == InkTid::kBoss5) {
            m_ink.boss.active = true;
            m_ink.boss.bossType = 4;
            m_ink.boss.maxHp = 8;
            m_ink.boss.spawnX = r.CenterX();
            m_ink.boss.spawnY = r.y2;
            m_ink.boss.floorY = r.y2;
            m_ink.boss.hoverBaseY = r.y2 - 135.0f;
            m_ink.boss.arenaLeft = (r.param1 > 100.0f) ? r.param1 : 4880.0f;
            m_ink.boss.arenaRight = (r.param2 > 100.0f) ? r.param2 : 5580.0f;
            m_ink.boss.ResetToSpawn();
            m_ink.boss.facingRight = (m_hero.CenterX() >= m_ink.boss.x);
            break;
        }
        if (r.typeId == InkTid::kBoss6) {
            m_ink.boss.active = true;
            m_ink.boss.bossType = 5;
            m_ink.boss.maxHp = 9;
            m_ink.boss.spawnX = r.CenterX();
            m_ink.boss.spawnY = r.CenterY();
            m_ink.boss.hoverBaseY = r.CenterY();
            m_ink.boss.floorY = (r.orbitPhase > 100.0f) ? r.orbitPhase : 5080.0f;
            m_ink.boss.arenaLeft = (r.param1 > 100.0f) ? r.param1 : 4880.0f;
            m_ink.boss.arenaRight = (r.param2 > 100.0f) ? r.param2 : 5580.0f;
            m_ink.boss.ResetToSpawn();
            m_ink.boss.facingRight = (m_hero.CenterX() >= m_ink.boss.x);
            break;
        }
        if (r.typeId == InkTid::kBoss7) {
            m_ink.boss.active = true;
            m_ink.boss.bossType = 6;
            m_ink.boss.maxHp = 11;
            m_ink.boss.spawnX = r.CenterX();
            m_ink.boss.spawnY = r.y2;
            m_ink.boss.floorY = r.y2;
            m_ink.boss.hoverBaseY = r.y2 - 125.0f;
            m_ink.boss.arenaLeft = (r.param1 > 100.0f) ? r.param1 : 4860.0f;
            m_ink.boss.arenaRight = (r.param2 > 100.0f) ? r.param2 : 5600.0f;
            m_ink.boss.ResetToSpawn();
            m_ink.boss.facingRight = (m_hero.CenterX() >= m_ink.boss.x);
            break;
        }
        if (r.typeId == InkTid::kBoss8) {
            m_ink.boss.active = true;
            m_ink.boss.bossType = 7;
            m_ink.boss.maxHp = 12;
            m_ink.boss.spawnX = r.CenterX();
            m_ink.boss.spawnY = r.CenterY();
            m_ink.boss.hoverBaseY = r.CenterY();
            m_ink.boss.floorY = (r.orbitPhase > 100.0f) ? r.orbitPhase : 5080.0f;
            m_ink.boss.arenaLeft = (r.param1 > 100.0f) ? r.param1 : 4860.0f;
            m_ink.boss.arenaRight = (r.param2 > 100.0f) ? r.param2 : 5600.0f;
            m_ink.boss.ResetToSpawn();
            m_ink.boss.facingRight = (m_hero.CenterX() >= m_ink.boss.x);
            break;
        }
        if (r.typeId == InkTid::kBoss9) {
            m_ink.boss.active = true;
            m_ink.boss.bossType = 8;
            m_ink.boss.maxHp = 10;
            m_ink.boss.spawnX = r.CenterX();
            m_ink.boss.spawnY = r.y2;
            m_ink.boss.floorY = r.y2;
            m_ink.boss.hoverBaseY = r.y2 - 110.0f;
            m_ink.boss.arenaLeft = (r.param1 > 100.0f) ? r.param1 : 4860.0f;
            m_ink.boss.arenaRight = (r.param2 > 100.0f) ? r.param2 : 5600.0f;
            m_ink.boss.ResetToSpawn();
            m_ink.boss.facingRight = false;
            break;
        }
        if (r.typeId == InkTid::kBoss10) {
            m_ink.boss.active = true;
            m_ink.boss.bossType = 9;
            m_ink.boss.maxHp = 13;
            m_ink.boss.spawnX = r.CenterX();
            m_ink.boss.spawnY = r.y2;
            m_ink.boss.floorY = r.y2;
            m_ink.boss.hoverBaseY = r.y2 - 112.0f;
            m_ink.boss.arenaLeft = (r.param1 > 100.0f) ? r.param1 : 4860.0f;
            m_ink.boss.arenaRight = (r.param2 > 100.0f) ? r.param2 : 5600.0f;
            m_ink.boss.ResetToSpawn();
            m_ink.boss.facingRight = false;
            break;
        }
        if (r.typeId == InkTid::kBoss11) {
            m_ink.boss.active = true;
            m_ink.boss.bossType = 10;
            m_ink.boss.mainMaxHp = 6;
            m_ink.boss.twinMaxHp = 6;
            m_ink.boss.maxHp = 12;
            m_ink.boss.spawnX = r.CenterX();
            m_ink.boss.spawnY = r.y2;
            m_ink.boss.floorY = r.y2;
            m_ink.boss.hoverBaseY = r.y2 - 140.0f;
            m_ink.boss.arenaLeft = (r.param1 > 100.0f) ? r.param1 : 4860.0f;
            m_ink.boss.arenaRight = (r.param2 > 100.0f) ? r.param2 : 5600.0f;
            m_ink.boss.ResetToSpawn();
            break;
        }
        if (r.typeId == InkTid::kBoss12) {
            m_ink.boss.active = true;
            m_ink.boss.bossType = 11;
            m_ink.boss.maxHp = 10;
            m_ink.boss.spawnX = r.CenterX();
            m_ink.boss.spawnY = r.CenterY();
            m_ink.boss.floorY = (r.orbitPhase > 100.0f) ? r.orbitPhase : 5080.0f;
            m_ink.boss.hoverBaseY = m_ink.boss.floorY - 122.0f;
            m_ink.boss.arenaLeft = (r.param1 > 100.0f) ? r.param1 : 4860.0f;
            m_ink.boss.arenaRight = (r.param2 > 100.0f) ? r.param2 : 5600.0f;
            m_ink.boss.ResetToSpawn();
            break;
        }
    }
}

bool World::DamageInkBoss(float hitX, float hitY, bool fromParry, int targetTwin) {
    InkBossState& b = m_ink.boss;
    if (!b.active || b.hp <= 0 || b.state == InkBossState::Dying ||
        b.state == InkBossState::WarpTelegraph || b.state == InkBossState::TwinAbsorb) return false;

    bool hitBodyB = false;
    if (b.bossType == 10) {
        if (targetTwin == 1) {
            if (!b.twinActive || b.twinHp <= 0) return false;
            hitBodyB = true;
        } else if (targetTwin == -1) {
            if (b.mainHp <= 0) return false;
            hitBodyB = false;
        } else {
            if (b.mainHp <= 0) hitBodyB = true;
            else if (!b.twinActive || b.twinHp <= 0) hitBodyB = false;
            else {
                const float dA = std::hypot(hitX - b.x, hitY - (b.y - 22.0f));
                const float dB = std::hypot(hitX - b.twinX, hitY - b.twinY);
                hitBodyB = (dB < dA);
            }
        }
        if (hitBodyB) {
            if (!fromParry && b.twinInvulnTimer > 0.0f) return false;
            b.twinHp = std::max(0, b.twinHp - 1);
            b.twinHitFlashTimer = 0.22f;
            b.twinInvulnTimer = fromParry ? 0.16f : 0.36f;
        } else {
            if (!fromParry && b.invulnTimer > 0.0f) return false;
            b.mainHp = std::max(0, b.mainHp - 1);
            b.hitFlashTimer = 0.22f;
            b.invulnTimer = fromParry ? 0.16f : 0.36f;
        }
        b.hp = b.mainHp + b.twinHp;
        if (b.hp <= 0 && hitBodyB) {
            // Center kill flash on the last surviving twin (Body B)
            b.x = b.twinX;
            b.y = b.twinY + 22.0f;
        }
    } else {
        if (!fromParry && b.invulnTimer > 0.0f) return false;
        b.hp = std::max(0, b.hp - 1);
        b.hitFlashTimer = 0.22f;
        b.invulnTimer = fromParry ? 0.16f : ((b.bossType == 7) ? 0.45f : 0.42f);
    }
    m_ink.combatHeat = 1.0f;
    m_ink.dashCharges = 1;
    m_ink.dashCooldown = 0.0f;

    // Radiant vermilion-gold seal shatter burst
    for (int k = 0; k < 10; ++k) {
        if (m_inkMarks.size() >= 160) m_inkMarks.erase(m_inkMarks.begin());
        InkMark sp;
        sp.kind = 4;
        sp.x = hitX + RandRange(-8.0f, 8.0f);
        sp.y = hitY + RandRange(-8.0f, 8.0f);
        sp.vx = RandRange(-165.0f, 165.0f);
        sp.vy = RandRange(-155.0f, 55.0f);
        sp.w = RandRange(4.5f, 8.5f);
        sp.h = RandRange(2.8f, 4.4f);
        sp.angleDeg = RandRange(0.0f, 360.0f);
        sp.maxLife = RandRange(0.24f, 0.42f);
        sp.life = sp.maxLife;
        sp.growT = 0.03f;
        sp.color = (k & 1) ? Color4{ 1.0f, 0.88f, 0.36f, 0.98f } : Color4{ 0.94f, 0.20f, 0.12f, 0.96f };
        m_inkMarks.push_back(sp);
    }
    SpawnInkDeathBloom(hitX, hitY);
    SpawnInkBurstFx(hitX, hitY, fromParry ? 68.0f : 50.0f,
                    fromParry ? Color4{ 0.14f, 0.98f, 1.0f, 1.0f } : Color4{ 1.0f, 0.34f, 0.24f, 1.0f });
    if (m_vfxEnabled) {
        const bool lightPaperMood = (m_ink.mood == 0 || m_ink.mood == 4 || m_ink.mood == 5 || m_ink.mood == 7 || m_ink.mood == 8);
        if (!lightPaperMood) {
            TriggerShockwave(hitX, hitY, 0.12f, 0.16f, { 1.0f, 0.82f, 0.30f, 1.0f });
        }
    }

    if (b.hp <= 0) {
        // Boss Kill Climax: freeze negative-space Xuan-white/black cleave flash -> ultimate Gold Seal clear!
        b.state = InkBossState::Dying;
        b.killFlashTimer = 0.44f;
        b.killHeroX = m_hero.CenterX();
        b.killHeroY = m_hero.CenterY();
        b.vx = 0.0f;
        b.vy = 0.0f;
        b.windPushVx = 0.0f;
        b.contactGrace = 0.0f;
        for (int i = 0; i < 4; ++i) b.waves[i].active = false;
        for (int i = 0; i < 6; ++i) b.lines[i].active = false;
        for (int i = 0; i < 6; ++i) b.pillars[i].active = false;
        for (int i = 0; i < 10; ++i) b.blades[i].active = false;
        for (int i = 0; i < 3; ++i) b.afterAlpha[i] = 0.0f;
        b.twinActive = false;
        m_projectiles.clear();
        m_lasers.clear();
        for (auto& r : m_rects) {
            if (r.typeId == 195 && std::fabs(r.param2 - 910.0f) < 0.5f) {
                r.active = false;
                r.visible = false;
            }
        }
        m_hitstopTimer = 0.0f;
        float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, dieCY = b.y;
        GetInkBossHitbox(b, bx1, by1, bx2, by2, dieCY);
        SpawnInkDeathBloom(b.x, dieCY);
        SpawnInkBurstFx(b.x, dieCY, 96.0f, { 1.0f, 0.86f, 0.42f, 1.0f });
        m_audio.PlaySoundEffect("ink_parry", 1.0f);
        m_audio.PlaySoundEffect("ink_boss_wave", 0.95f);
    } else {
        if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, fromParry ? 0.044f : 0.026f);
        if (b.bossType == 1) {
            if (fromParry && b.state != InkBossState::DiveStun) {
                b.state = InkBossState::Stagger;
                b.stateTimer = 0.42f;
                b.vx = (m_hero.CenterX() < b.x) ? 68.0f : -68.0f;
                b.vy = 0.0f;
            }
        } else if (b.bossType == 2) {
            if (fromParry) {
                b.state = InkBossState::Stagger;
                b.stateTimer = 0.46f;
                b.vx = (m_hero.CenterX() < b.x) ? 84.0f : -84.0f;
                b.vy = 0.0f;
                b.windPushVx = 0.0f;
                b.twinActive = false;
            }
        } else if (b.bossType == 4) {
            if (fromParry) {
                b.state = InkBossState::Stagger;
                b.stateTimer = 0.52f;
                b.vx = (m_hero.CenterX() < b.x) ? 84.0f : -84.0f;
                b.vy = 0.0f;
                b.y = b.floorY;
                b.twinActive = false;
            }
        } else if (b.bossType == 3) {
            if (fromParry) {
                b.state = InkBossState::Stagger;
                b.stateTimer = 0.46f;
                b.vx = (m_hero.CenterX() < b.x) ? 62.0f : -62.0f;
                b.vy = 0.0f;
            } else if (b.state == InkBossState::Recover || b.state == InkBossState::Idle) {
                // Smooth post-hit evade glide away from hero
                b.vx = (m_hero.CenterX() < b.x) ? 145.0f : -145.0f;
            }
        } else if (b.bossType == 5 || b.bossType == 6 || b.bossType == 7) {
            // Celebratory phase-transition bursts for Cuphead-inspired trio
            const bool phaseBurst = (b.bossType == 5 && b.hp == 5) ||
                                    (b.bossType == 6 && (b.hp == 8 || b.hp == 5)) ||
                                    (b.bossType == 7 && (b.hp == 8 || b.hp == 4));
            if (phaseBurst) {
                b.bossPhase++;
                SpawnInkBurstFx(b.x, b.y - ((b.bossType == 6 && b.hp > 5) ? 26.0f : 0.0f), 92.0f,
                                (b.bossType == 5) ? Color4{1.0f, 0.24f, 0.72f, 1.0f}
                              : (b.bossType == 6) ? Color4{1.0f, 0.54f, 0.16f, 1.0f}
                                                  : Color4{0.98f, 0.80f, 0.24f, 1.0f});
                m_audio.PlaySoundEffect("ink_boss_wave", 0.90f);
                if (b.bossType == 6 && b.hp == 5) {
                    // Unchain floating Cyber-Drake head with smooth lift-off phase (5 full HP in P3!)
                    for (int i = 0; i < 6; ++i) b.pillars[i].active = false;
                    for (int i = 0; i < 10; ++i) b.blades[i].active = false;
                    b.targetX = (b.arenaLeft + b.arenaRight) * 0.5f;
                    b.targetY = b.hoverBaseY;
                    b.vx = 0.0f; b.vy = 0.0f;
                    b.comboStep = 0; b.subWaveCount = 6; b.subTimer = 0.36f;
                    b.state = InkBossState::DrakeInferno;
                    b.stateTimer = 0.65f;
                }
            }
            if (fromParry && !(b.bossType == 6 && b.hp == 5)) {
                b.state = InkBossState::Stagger;
                b.stateTimer = (b.bossType == 7) ? 0.30f : 0.42f;
                b.vx = (m_hero.CenterX() < b.x) ? 60.0f : -60.0f;
                b.vy = 0.0f;
            } else if (b.bossType == 7 && (b.state == InkBossState::Recover || b.state == InkBossState::Idle)) {
                b.vx = (m_hero.CenterX() < b.x) ? 165.0f : -165.0f;
            }
        } else if (b.bossType == 8 || b.bossType == 9) {
            // Phase transitions for Bloom Lotus (P2 ThornAwaken at hp<=5) and Abyssal Galleon (P3 Medusa at hp<=4) run in UpdateInkBoss
            if (b.bossType == 9 && b.hp == 8) {
                SpawnInkBurstFx(b.x, b.y - 62.0f, 88.0f, { 0.14f, 0.96f, 1.0f, 1.0f });
                m_audio.PlaySoundEffect("ink_boss_wave", 0.85f);
            }
        } else if (b.bossType == 10) {
            // First twin falls -> enter dramatic TwinAbsorb phase transition (zero unfair mid-attack hits!)
            if (b.bossPhase == 0 && (b.mainHp == 0 || b.twinHp == 0)) {
                b.mainLethal = false;
                b.twinLethal = false;
                b.vx = 0.0f; b.vy = 0.0f; b.twinVx = 0.0f; b.twinVy = 0.0f;
                for (int i = 0; i < 6; ++i) b.lines[i].active = false;
                for (int i = 0; i < 6; ++i) b.pillars[i].active = false;
                for (int i = 0; i < 4; ++i) b.waves[i].active = false;
                for (int i = 0; i < 10; ++i) {
                    if (b.blades[i].active) {
                        SpawnInkBurstFx(b.blades[i].x, b.blades[i].y, 32.0f, { 0.14f, 0.96f, 1.0f, 0.90f });
                        b.blades[i].active = false;
                    }
                }
                const float fx = (b.mainHp == 0) ? b.x : b.twinX;
                const float fy = (b.mainHp == 0) ? (b.y - 22.0f) : b.twinY;
                SpawnInkBurstFx(fx, fy, 92.0f, (b.mainHp == 0) ? Color4{ 1.0f, 0.24f, 0.34f, 1.0f } : Color4{ 0.18f, 0.96f, 1.0f, 1.0f });
                m_audio.PlaySoundEffect("ink_boss_wave", 0.94f);
                b.state = InkBossState::TwinAbsorb;
                b.stateTimer = 0.96f;
                b.comboStep = 0;
            }
        } else if (fromParry || b.state == InkBossState::IaiDash || b.state == InkBossState::IaiTelegraph) {
            b.state = InkBossState::Stagger;
            b.stateTimer = 0.48f;
            b.vx = (m_hero.CenterX() < b.x) ? 90.0f : -90.0f;
            b.vy = 0.0f;
            b.y = b.floorY;
        }
        m_audio.PlaySoundEffect(fromParry ? "ink_parry" : "ink_break", 0.96f);
        if (fromParry) m_audio.PlaySoundEffect("ink_break", 0.82f);
    }
    return true;
}

void World::UpdateInkBoss(float dt) {
    InkBossState& b = m_ink.boss;
    if (!b.active) return;

    if (b.invulnTimer > 0.0f) b.invulnTimer = std::max(0.0f, b.invulnTimer - dt);
    if (b.hitFlashTimer > 0.0f) b.hitFlashTimer = std::max(0.0f, b.hitFlashTimer - dt);
    if (b.twinInvulnTimer > 0.0f) b.twinInvulnTimer = std::max(0.0f, b.twinInvulnTimer - dt);
    if (b.twinHitFlashTimer > 0.0f) b.twinHitFlashTimer = std::max(0.0f, b.twinHitFlashTimer - dt);
    if (b.contactGrace > 0.0f) b.contactGrace = std::max(0.0f, b.contactGrace - dt);

    // Advance ground ink shockwaves (Ink Dash provides clean i-frames to slice through!)
    for (int i = 0; i < 4; ++i) {
        InkShockwave& sw = b.waves[i];
        if (!sw.active) continue;
        sw.life -= dt;
        sw.x += sw.vx * dt;
        if (sw.life <= 0.0f || sw.x < b.arenaLeft - 14.0f || sw.x > b.arenaRight + 14.0f) {
            sw.active = false;
            continue;
        }
        const float age = 2.6f - sw.life;
        if (age >= 0.06f && sw.life > 0.16f && !m_hero.dead && !m_levelComplete && b.state != InkBossState::Dying &&
            m_hero.invulnTimer <= 0.0f && !IsInkDashInvuln()) {
            if (Overlaps(sw.x - 10.0f, sw.y - 30.0f, sw.x + 10.0f, sw.y,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 1.0f)) {
                KillHero("ink_death", 1);
            }
        }
    }

    if (b.state == InkBossState::Dying || m_levelComplete) return;

    // Decay phantom afterimages (both bodies for Concert Twins!)
    for (int i = 0; i < 3; ++i) {
        if (b.afterAlpha[i] > 0.0f) b.afterAlpha[i] = std::max(0.0f, b.afterAlpha[i] - dt * 3.4f);
        if (b.twinAfterAlpha[i] > 0.0f) b.twinAfterAlpha[i] = std::max(0.0f, b.twinAfterAlpha[i] - dt * 3.4f);
    }

    const float hcx = m_hero.CenterX();
    const float hcy = m_hero.CenterY();
    const bool heroVuln = (!m_hero.dead && !m_levelComplete && m_hero.invulnTimer <= 0.0f && !IsInkDashInvuln());

    // Advance hazard wire/whip lines (for Boss #11 Twins, lines are pure sightline telegraphs and never turn lethal!)
    for (int i = 0; i < 6; ++i) {
        InkBossHazardLine& ln = b.lines[i];
        if (!ln.active) continue;
        ln.timer -= dt;
        if (b.bossType == 10) {
            if (ln.timer <= 0.0f) ln.active = false;
            continue;
        }
        if (!ln.lethal) {
            if (ln.timer <= 0.0f) {
                ln.lethal = true;
                const float lethalDur = (b.bossType == 9) ? 0.78f
                                      : ((b.bossType == 7) ? 0.38f : ((b.bossType == 5) ? 0.34f : 0.30f));
                ln.maxTimer = lethalDur;
                ln.timer = lethalDur;
                m_audio.PlaySoundEffect(b.bossType == 9 ? "ink_boss_wave" : "ink_slash", 0.78f);
            }
        } else {
            const float el = ln.maxTimer - ln.timer;
            const float hitDistSq = (b.bossType == 9) ? 256.0f : 36.0f;
            if (el >= 0.03f && ln.timer > 0.10f && heroVuln &&
                InkPointToSegDistSq(hcx, hcy, ln.x1, ln.y1, ln.x2, ln.y2) <= hitDistSq) {
                KillHero("ink_death", 1);
            }
            if (ln.timer <= 0.0f) ln.active = false;
        }
    }

    // Advance floor pillars (Ink Spires / FurnaceVent Steam Plumes / BoilerMortar Impact Flames / Lotus Vines)
    for (int i = 0; i < 6; ++i) {
        InkBossPillar& pl = b.pillars[i];
        if (!pl.active) continue;
        pl.timer -= dt;
        if (!pl.lethal) {
            if (pl.timer <= 0.0f) {
                pl.lethal = true;
                const float activeDur = (b.bossType == 8) ? 0.56f
                                      : ((b.bossType == 6) ? ((pl.height > 120.0f) ? 0.58f : 0.42f) : 0.46f);
                pl.maxTimer = activeDur;
                pl.timer = activeDur;
                const Color4 burstCol = (b.bossType == 8)
                    ? Color4{ 0.18f, 0.96f, 0.52f, 1.0f }
                    : ((b.bossType == 6) ? Color4{ 1.0f, 0.56f, 0.18f, 1.0f }
                                         : Color4{ 0.90f, 0.34f, 1.0f, 1.0f });
                SpawnInkBurstFx(pl.x, pl.floorY - 12.0f, 52.0f, burstCol);
                m_audio.PlaySoundEffect("ink_boss_wave", 0.68f);
            }
        } else {
            const float el = pl.maxTimer - pl.timer;
            const float rise = std::min(1.0f, el / 0.11f);
            const float curH = pl.height * (1.0f - (1.0f - rise) * (1.0f - rise));
            if (el >= 0.05f && pl.timer > 0.14f && heroVuln &&
                Overlaps(pl.x - pl.halfW + 4.0f, pl.floorY - curH, pl.x + pl.halfW - 4.0f, pl.floorY,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 1.0f)) {
                KillHero("ink_death", 1);
            }
            if (pl.timer <= 0.0f) pl.active = false;
        }
    }

    // Advance Boss Blades (0=SkySword, 1=RicochetIronFan, 2=TetheredNeedle, 3=CrescentWave, 4=RadialBlade, 5=WindCrescent)
    for (int i = 0; i < 10; ++i) {
        InkBossBlade& bl = b.blades[i];
        if (!bl.active) continue;
        if (bl.kind == 0) {
            if (b.bossType == 7 && bl.rallyCount == 1) {
                // Landed Opera Bell ringing on floor — stays interactive for pogo/parry!
                bl.timer -= dt;
                if (heroVuln && Overlaps(bl.x - 10.0f, bl.y - 8.0f, bl.x + 10.0f, bl.y + 15.0f,
                                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                    KillHero("ink_death", 1);
                }
                if (bl.timer <= 0.0f) {
                    const Color4 fadeCol = (bl.radius > 10.0f)
                        ? Color4{ 0.14f, 0.96f, 1.0f, 0.85f }
                        : Color4{ 0.98f, 0.80f, 0.24f, 0.85f };
                    SpawnInkBurstFx(bl.x, bl.y, 26.0f, fadeCol);
                    bl.active = false;
                }
            } else if (!bl.falling) {
                bl.timer -= dt;
                if (bl.timer <= 0.0f) {
                    bl.falling = true;
                    bl.vy = (b.bossType == 7) ? 380.0f : 560.0f;
                    m_audio.PlaySoundEffect("ink_dash", 0.45f);
                }
            } else {
                bl.y += bl.vy * dt;
                if (heroVuln && Overlaps(bl.x - 8.0f, bl.y - 26.0f, bl.x + 8.0f, bl.y + 18.0f,
                                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 1.0f)) {
                    KillHero("ink_death", 1);
                }
                if (b.bossType == 7 && bl.y >= b.floorY - 16.0f) {
                    bl.y = b.floorY - 16.0f;
                    bl.vy = 0.0f;
                    bl.rallyCount = 1;
                    bl.parryable = true;
                    bl.maxTimer = 2.6f;
                    bl.timer = 2.6f;
                    const bool isJade = (bl.radius > 10.0f);
                    const Color4 landCol = isJade
                        ? Color4{ 0.14f, 0.96f, 1.0f, 1.0f }
                        : Color4{ 0.98f, 0.80f, 0.24f, 1.0f };
                    SpawnInkBurstFx(bl.x, b.floorY - 8.0f, 52.0f, landCol);
                    m_audio.PlaySoundEffect("ink_clash", 0.65f);
                    if (isJade) {
                        int activeWaves = 0;
                        for (int wi = 0; wi < 4; ++wi) if (b.waves[wi].active) activeWaves++;
                        if (activeWaves == 0) {
                            for (int wd = -1; wd <= 1; wd += 2) {
                                for (int wi = 0; wi < 4; ++wi) {
                                    if (b.waves[wi].active) continue;
                                    b.waves[wi] = InkShockwave{ true, bl.x, b.floorY, (float)wd * 230.0f, 2.6f };
                                    break;
                                }
                            }
                        } else if (activeWaves < 2) {
                            const float wd = (m_hero.CenterX() >= bl.x) ? 1.0f : -1.0f;
                            for (int wi = 0; wi < 4; ++wi) {
                                if (b.waves[wi].active) continue;
                                b.waves[wi] = InkShockwave{ true, bl.x, b.floorY, wd * 230.0f, 2.6f };
                                break;
                            }
                        }
                    }
                } else if (b.bossType != 7 && bl.y >= b.floorY + 12.0f) {
                    SpawnInkBurstFx(bl.x, b.floorY - 6.0f, 34.0f, { 1.0f, 0.80f, 0.30f, 1.0f });
                    bl.active = false;
                }
            }
        } else if (bl.kind == 1) {
            bl.angleRad += dt * (bl.reflected ? 28.0f : 20.0f);
            bl.timer -= dt;
            if (!bl.reflected) {
                bl.x += bl.vx * dt;
                bl.y += bl.vy * dt;
                bool bounced = false;
                if (bl.x <= b.arenaLeft + 16.0f) { bl.x = b.arenaLeft + 16.0f; bl.vx = std::fabs(bl.vx); bounced = true; }
                else if (bl.x >= b.arenaRight - 16.0f) { bl.x = b.arenaRight - 16.0f; bl.vx = -std::fabs(bl.vx); bounced = true; }
                if (bl.y >= b.floorY - 12.0f) { bl.y = b.floorY - 12.0f; bl.vy = -std::fabs(bl.vy); bounced = true; }
                else if (bl.y <= b.floorY - 245.0f) { bl.y = b.floorY - 245.0f; bl.vy = std::fabs(bl.vy); bounced = true; }
                if (bounced) {
                    bl.rallyCount--;
                    SpawnInkBurstFx(bl.x, bl.y, 26.0f, { 1.0f, 0.44f, 0.68f, 0.90f });
                    m_audio.PlaySoundEffect("ink_clash", 0.36f);
                }
                if (bl.rallyCount < 0 || bl.timer <= 0.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 30.0f, { 1.0f, 0.44f, 0.68f, 0.88f });
                    bl.active = false;
                    continue;
                }
                if (heroVuln && Overlaps(bl.x - 12.0f, bl.y - 12.0f, bl.x + 12.0f, bl.y + 12.0f,
                                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                    KillHero("ink_death", 1);
                }
            } else {
                bl.x += bl.vx * dt;
                bl.y += bl.vy * dt;
                if (b.state != InkBossState::WarpTelegraph) {
                    float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
                    GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
                    if (Overlaps(bl.x - 14.0f, bl.y - 14.0f, bl.x + 14.0f, bl.y + 14.0f, bx1, by1, bx2, by2)) {
                        SpawnInkBurstFx(bl.x, bl.y, 54.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                        bl.active = false;
                        DamageInkBoss(bl.x, bl.y, true);
                        if (b.state == InkBossState::Dying) return;
                        continue;
                    }
                }
                if (bl.timer <= 0.0f || bl.x < b.arenaLeft - 80.0f || bl.x > b.arenaRight + 80.0f ||
                    bl.y < b.floorY - 320.0f || bl.y > b.floorY + 60.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 30.0f, { 0.14f, 0.96f, 1.0f, 0.85f });
                    bl.active = false;
                }
            }
        } else if (bl.kind == 2) {
            bl.timer -= dt;
            if (bl.timer > bl.maxTimer * 0.52f) {
                bl.x += bl.vx * dt;
                if (bl.x <= b.arenaLeft + 26.0f) { bl.x = b.arenaLeft + 26.0f; bl.vx = 0.0f; }
                else if (bl.x >= b.arenaRight - 26.0f) { bl.x = b.arenaRight - 26.0f; bl.vx = 0.0f; }
            } else if (b.bossType == 3 && b.hp <= 5) {
                // Phase 2/3 signature Needle-Tether Pull-Dash Zip toward anchored needle!
                const float dx = bl.x - b.x;
                const float dy = (bl.y + 6.0f) - b.y;
                const float dist = std::hypot(dx, dy);
                if (dist < 28.0f || bl.timer <= 0.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 34.0f, { 0.72f, 0.44f, 1.0f, 0.92f });
                    bl.active = false;
                    b.vx = 0.0f;
                    b.vy = 0.0f;
                    continue;
                }
                const float spd = 620.0f;
                b.x = std::max(b.arenaLeft + 28.0f, std::min(b.arenaRight - 28.0f, b.x + (dx / dist) * spd * dt));
                b.y = std::min(b.floorY - 26.0f, b.y + (dy / dist) * spd * dt);
            } else {
                const float dx = b.x - bl.x;
                const float dy = (b.y - 6.0f) - bl.y;
                const float dist = std::hypot(dx, dy);
                if (dist < 28.0f || bl.timer <= 0.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 34.0f, { 0.14f, 0.96f, 1.0f, 0.90f });
                    bl.active = false;
                    continue;
                }
                const float spd = 540.0f;
                bl.x += (dx / dist) * spd * dt;
                bl.y += (dy / dist) * spd * dt;
            }
            if (heroVuln && Overlaps(bl.x - 16.0f, bl.y - 6.0f, bl.x + 16.0f, bl.y + 6.0f,
                                     m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("ink_death", 1);
            }
        } else if (bl.kind == 3) {
            bl.timer -= dt;
            bl.x += bl.vx * dt;
            if (!bl.reflected) {
                if (heroVuln && Overlaps(bl.x - 14.0f, bl.y - 44.0f, bl.x + 14.0f, bl.y,
                                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 1.0f)) {
                    KillHero("ink_death", 1);
                }
            } else if (b.state != InkBossState::WarpTelegraph && b.state != InkBossState::TwinAbsorb) {
                float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
                GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
                bool hitMain = Overlaps(bl.x - 18.0f, bl.y - 46.0f, bl.x + 18.0f, bl.y, bx1, by1, bx2, by2);
                bool hitTwin = false;
                float tx1 = 0.0f, ty1 = 0.0f, tx2 = 0.0f, ty2 = 0.0f, tCY = 0.0f;
                if (!hitMain && b.bossType == 10 && b.twinActive && b.twinHp > 0) {
                    GetInkTwinHitbox(b, tx1, ty1, tx2, ty2, tCY);
                    hitTwin = Overlaps(bl.x - 18.0f, bl.y - 46.0f, bl.x + 18.0f, bl.y, tx1, ty1, tx2, ty2);
                }
                if (hitMain || hitTwin) {
                    if (b.bossType == 4 && b.hp <= 4 && bl.rallyCount == 0) {
                        // Phase 2 signature Shogun counter-parry rally!
                        bl.reflected = false;
                        bl.rallyCount = 1;
                        bl.vx = -bl.vx * 1.18f;
                        bl.timer = 2.6f;
                        SpawnInkBurstFx(bl.x, bl.y - 24.0f, 76.0f, { 1.0f, 0.84f, 0.28f, 1.0f });
                        if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.045f);
                        m_audio.PlaySoundEffect("ink_parry", 1.0f);
                    } else {
                        SpawnInkBurstFx(bl.x, hitTwin ? tCY : (bl.y - 22.0f), 58.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                        bl.active = false;
                        DamageInkBoss(bl.x, hitTwin ? tCY : hitCY, true, hitTwin ? 1 : (b.bossType == 10 && b.mainHp > 0 ? -1 : 0));
                        if (b.state == InkBossState::Dying) return;
                        continue;
                    }
                }
            }
            if (bl.timer <= 0.0f || bl.x < b.arenaLeft - 50.0f || bl.x > b.arenaRight + 50.0f) {
                SpawnInkBurstFx(bl.x, bl.y - 20.0f, 32.0f, bl.reflected ? Color4{ 0.14f, 0.96f, 1.0f, 0.86f } : Color4{ 0.94f, 0.22f, 0.28f, 0.85f });
                bl.active = false;
            }
        } else if (bl.kind == 4) {
            if (!bl.falling) {
                bl.timer -= dt;
                if (bl.timer <= 0.0f) {
                    bl.falling = true;
                    bl.timer = 2.0f;
                }
            } else {
                bl.timer -= dt;
                bl.x += bl.vx * dt;
                bl.y += bl.vy * dt;
                if (heroVuln && Overlaps(bl.x - 10.0f, bl.y - 10.0f, bl.x + 10.0f, bl.y + 10.0f,
                                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                    KillHero("ink_death", 1);
                }
                if (bl.timer <= 0.0f || bl.y > b.floorY + 24.0f || bl.x < b.arenaLeft - 50.0f || bl.x > b.arenaRight + 50.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 28.0f, { 0.98f, 0.82f, 0.28f, 0.86f });
                    bl.active = false;
                }
            }
        } else if (bl.kind == 5) {
            // Gale Fan-Master Wind Crescent
            bl.timer -= dt;
            bl.x += bl.vx * dt;
            if (!bl.reflected) {
                if (heroVuln && Overlaps(bl.x - 14.0f, bl.y - 16.0f, bl.x + 14.0f, bl.y + 16.0f,
                                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                    KillHero("ink_death", 1);
                }
            } else if (b.state != InkBossState::WarpTelegraph) {
                float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
                GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
                if (Overlaps(bl.x - 16.0f, bl.y - 18.0f, bl.x + 16.0f, bl.y + 18.0f, bx1, by1, bx2, by2)) {
                    SpawnInkBurstFx(bl.x, bl.y, 58.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                    bl.active = false;
                    DamageInkBoss(bl.x, hitCY, true);
                    if (b.state == InkBossState::Dying) return;
                    continue;
                }
            }
            if (bl.timer <= 0.0f || bl.x < b.arenaLeft - 50.0f || bl.x > b.arenaRight + 50.0f) {
                SpawnInkBurstFx(bl.x, bl.y, 32.0f, bl.reflected ? Color4{ 0.14f, 0.96f, 1.0f, 0.86f } : Color4{ 1.0f, 0.34f, 0.62f, 0.86f });
                bl.active = false;
            }
        } else if (bl.kind == 6) {
            // Marching Playing Card (Boss #6 DiceParade — 0.14s pop-out grace before lethal!)
            bl.timer -= dt;
            bl.x += bl.vx * dt;
            const float age = bl.maxTimer - bl.timer;
            if (age >= 0.14f && !bl.reflected && heroVuln &&
                Overlaps(bl.x - 13.0f, bl.y - 54.0f, bl.x + 13.0f, bl.y,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 1.0f)) {
                KillHero("ink_death", 1);
            }
            if (bl.timer <= 0.0f || bl.x < b.arenaLeft - 50.0f || bl.x > b.arenaRight + 50.0f) {
                SpawnInkBurstFx(bl.x, bl.y - 24.0f, 30.0f, bl.parryable ? Color4{ 0.14f, 0.96f, 1.0f, 0.86f } : Color4{ 1.0f, 0.24f, 0.72f, 0.85f });
                bl.active = false;
            }
        } else if (bl.kind == 7) {
            // Gravity-Arcing Mortar Bomb (Boss #7 BoilerMortar -> telegraphed flame build-up on impact!)
            bl.timer -= dt;
            bl.vy += 420.0f * dt;
            bl.x += bl.vx * dt;
            bl.y += bl.vy * dt;
            bl.angleRad += dt * 10.0f;
            if (heroVuln && Overlaps(bl.x - 11.0f, bl.y - 11.0f, bl.x + 11.0f, bl.y + 11.0f,
                                     m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("ink_death", 1);
            }
            if (bl.y >= b.floorY - 6.0f || bl.timer <= 0.0f) {
                SpawnInkBurstFx(bl.x, b.floorY - 10.0f, 52.0f, { 1.0f, 0.45f, 0.16f, 1.0f });
                m_audio.PlaySoundEffect("ink_break", 0.72f);
                for (int pi = 0; pi < 6; ++pi) {
                    if (b.pillars[pi].active) continue;
                    InkBossPillar& pl = b.pillars[pi];
                    pl.active = true; pl.lethal = false;
                    pl.x = std::max(b.arenaLeft + 20.0f, std::min(b.arenaRight - 20.0f, bl.x));
                    pl.halfW = 18.0f; pl.floorY = b.floorY; pl.height = 82.0f;
                    pl.maxTimer = 0.16f; pl.timer = 0.16f;
                    break;
                }
                bl.active = false;
            }
        } else if (bl.kind == 8) {
            // Orbiting Opera Mask (Boss #8 MaskCarousel — smooth radial bloom out before lethal!)
            bl.timer -= dt;
            bl.angleRad += bl.vx * dt;
            bl.originX = b.x;
            bl.originY = b.y;
            const float age = bl.maxTimer - bl.timer;
            const float bloom = std::min(1.0f, age / 0.35f);
            const float curRad = bl.radius * (1.0f - (1.0f - bloom) * (1.0f - bloom));
            bl.x = bl.originX + std::cos(bl.angleRad) * curRad;
            bl.y = bl.originY + std::sin(bl.angleRad) * curRad;
            if (age >= 0.32f && bl.timer > 0.18f && heroVuln &&
                Overlaps(bl.x - 12.0f, bl.y - 12.0f, bl.x + 12.0f, bl.y + 12.0f,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("ink_death", 1);
            }
            if (bl.timer <= 0.0f) {
                SpawnInkBurstFx(bl.x, bl.y, 30.0f, bl.parryable ? Color4{ 0.14f, 0.96f, 1.0f, 0.85f } : Color4{ 0.98f, 0.80f, 0.24f, 0.85f });
                bl.active = false;
            }
        } else if (bl.kind == 9) {
            // Giant Floating Magician Glove (Boss #6 MagicianClap — 3-phase telegraph, true pair collision, recoil!)
            if (!bl.falling) {
                bl.timer -= dt;
                if (bl.timer <= 0.0f) {
                    bl.falling = true;
                    bl.maxTimer = 0.46f;
                    bl.timer = 0.46f;
                    if (bl.rallyCount == 1) m_audio.PlaySoundEffect("ink_dash", 0.78f);
                }
            } else if (bl.rallyCount < 2) {
                bl.timer -= dt;
                bl.x += bl.vx * dt;
                if (bl.timer < bl.maxTimer - 0.04f && heroVuln &&
                    Overlaps(bl.x - 18.0f, bl.y - 15.0f, bl.x + 18.0f, bl.y + 15.0f,
                             m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                    KillHero("ink_death", 1);
                }
                const bool crossed = (bl.vx > 0.0f && bl.x >= bl.originX) || (bl.vx < 0.0f && bl.x <= bl.originX);
                if (crossed || bl.timer <= 0.0f) {
                    const float sideSign = (bl.vx > 0.0f) ? -1.0f : 1.0f;
                    bl.x = bl.originX + sideSign * 13.0f;
                    if (bl.rallyCount == 1) {
                        SpawnInkBurstFx(bl.originX, bl.y, 92.0f, { 1.0f, 0.84f, 0.28f, 1.0f });
                        m_audio.PlaySoundEffect("ink_clash", 0.92f);
                        m_audio.PlaySoundEffect("ink_boss_wave", 0.90f);
                        const float angs[4] = {
                            -38.0f * 0.0174532925f, -142.0f * 0.0174532925f,
                            -16.0f * 0.0174532925f, -164.0f * 0.0174532925f
                        };
                        for (int k = 0; k < 4 && m_projectiles.size() < 128; ++k) {
                            Projectile proj;
                            proj.speed = 175.0f; proj.turnRate = 0.0f; proj.life = 3.8f; proj.radius = 7.0f;
                            proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                            proj.reflected = false; proj.sprite = "ink_orb";
                            proj.x = bl.originX; proj.y = bl.y;
                            proj.prevX = proj.x; proj.prevY = proj.y;
                            proj.vx = std::cos(angs[k]) * proj.speed; proj.vy = std::sin(angs[k]) * proj.speed;
                            m_projectiles.push_back(proj);
                        }
                    }
                    bl.rallyCount = 2;
                    bl.maxTimer = 0.22f;
                    bl.timer = 0.22f;
                    bl.vx = 0.0f;
                }
            } else {
                bl.timer -= dt;
                if (bl.timer <= 0.0f) bl.active = false;
            }
        } else if (bl.kind == 10) {
            // Lotus Seed (Boss #9 SeedBarrage): Stage 0 arc up from Lotus -> Stage 1 gentle parachute -> Stage 2 reflected bolt!
            bl.timer -= dt;
            if (bl.reflected) {
                bl.x += bl.vx * dt;
                bl.y += bl.vy * dt;
                float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
                GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
                if (Overlaps(bl.x - 14.0f, bl.y - 14.0f, bl.x + 14.0f, bl.y + 14.0f, bx1, by1, bx2, by2)) {
                    SpawnInkBurstFx(bl.x, hitCY, 64.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                    bl.active = false;
                    DamageInkBoss(bl.x, hitCY, true);
                    if (b.state == InkBossState::Dying) return;
                    continue;
                }
                if (bl.timer <= 0.0f || bl.x > b.arenaRight + 80.0f || bl.x < b.arenaLeft - 80.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 32.0f, { 0.14f, 0.96f, 1.0f, 0.88f });
                    bl.active = false;
                }
            } else if (!bl.falling) {
                const float u = std::max(0.0f, std::min(1.0f, 1.0f - bl.timer / std::max(0.01f, bl.maxTimer)));
                bl.x = bl.vx + (bl.originX - bl.vx) * u;
                bl.y = bl.vy + (bl.originY - bl.vy) * u - 55.0f * 4.0f * u * (1.0f - u);
                if (bl.timer <= 0.0f) {
                    bl.falling = true;
                    bl.x = bl.originX;
                    bl.y = bl.originY;
                    bl.vx = 0.0f;
                    bl.vy = 72.0f;
                    bl.maxTimer = 5.5f;
                    bl.timer = 5.5f;
                    SpawnInkBurstFx(bl.x, bl.y, 28.0f,
                                    (bl.rallyCount == 1) ? Color4{ 0.14f, 0.96f, 1.0f, 0.92f } : Color4{ 0.18f, 0.96f, 0.52f, 0.90f });
                }
            } else {
                const float age = bl.maxTimer - bl.timer;
                bl.y += bl.vy * dt;
                bl.x = bl.originX + std::sin(age * 3.8f) * 18.0f;
                if (age >= 0.16f && heroVuln &&
                    Overlaps(bl.x - 11.0f, bl.y - 11.0f, bl.x + 11.0f, bl.y + 11.0f,
                             m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                    KillHero("ink_death", 1);
                }
                if (bl.y >= b.floorY - 10.0f || bl.timer <= 0.0f) {
                    if (bl.rallyCount == 0 && b.bossType == 8) {
                        for (int vi = 0; vi < 6; ++vi) {
                            if (b.pillars[vi].active) continue;
                            InkBossPillar& pl = b.pillars[vi];
                            pl.active = true; pl.lethal = false;
                            pl.x = std::max(b.arenaLeft + 24.0f, std::min(b.arenaRight - 140.0f, bl.x));
                            pl.halfW = 20.0f; pl.floorY = b.floorY; pl.height = 115.0f;
                            pl.maxTimer = 0.65f; pl.timer = 0.65f;
                            break;
                        }
                    }
                    SpawnInkBurstFx(bl.x, std::min(bl.y, b.floorY - 10.0f), 40.0f,
                                    (bl.rallyCount == 1) ? Color4{ 0.14f, 0.96f, 1.0f, 1.0f } : Color4{ 0.18f, 0.96f, 0.52f, 1.0f });
                    bl.active = false;
                }
            }
        } else if (bl.kind == 11) {
            // Petal Boomerang (Boss #9): flies upper lane left -> brief turn -> returns lower lane right; parryable back at Boss!
            bl.angleRad += dt * (bl.reflected ? 26.0f : 18.0f);
            bl.timer -= dt;
            if (!bl.reflected) {
                if (bl.rallyCount == 0) {
                    bl.x += bl.vx * dt;
                    if (bl.x <= b.arenaLeft + 46.0f) {
                        bl.x = b.arenaLeft + 46.0f;
                        bl.rallyCount = 1;
                        bl.vx = 0.0f;
                        bl.vy = 0.22f;
                    }
                } else if (bl.rallyCount == 1) {
                    bl.vy -= dt;
                    const float targetLaneY = b.floorY - 44.0f;
                    bl.y += (targetLaneY - bl.y) * std::min(1.0f, dt * 10.0f);
                    if (bl.vy <= 0.0f) {
                        bl.rallyCount = 2;
                        bl.y = targetLaneY;
                        bl.vx = 250.0f;
                    }
                } else {
                    bl.x += bl.vx * dt;
                    if (bl.x >= b.x - 16.0f) {
                        SpawnInkBurstFx(bl.x, bl.y, 40.0f, { 1.0f, 0.28f, 0.56f, 0.92f });
                        bl.active = false;
                        continue;
                    }
                }
                if (heroVuln && Overlaps(bl.x - 15.0f, bl.y - 15.0f, bl.x + 15.0f, bl.y + 15.0f,
                                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                    KillHero("ink_death", 1);
                }
                if (bl.timer <= 0.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 34.0f, { 1.0f, 0.24f, 0.52f, 0.88f });
                    bl.active = false;
                }
            } else {
                bl.x += bl.vx * dt;
                bl.y += bl.vy * dt;
                float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
                GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
                if (Overlaps(bl.x - 16.0f, bl.y - 16.0f, bl.x + 16.0f, bl.y + 16.0f, bx1, by1, bx2, by2)) {
                    SpawnInkBurstFx(bl.x, hitCY, 60.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                    bl.active = false;
                    DamageInkBoss(bl.x, hitCY, true);
                    if (b.state == InkBossState::Dying) return;
                    continue;
                }
                if (bl.timer <= 0.0f || bl.x > b.arenaRight + 80.0f || bl.x < b.arenaLeft - 80.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 32.0f, { 0.14f, 0.96f, 1.0f, 0.86f });
                    bl.active = false;
                }
            }
        } else if (bl.kind == 12) {
            // Pollen Orb (Boss #9 P2): drifts left undulating; cyan orbs (parryable) reflect back into Boss
            bl.timer -= dt;
            const float age = bl.maxTimer - bl.timer;
            if (!bl.reflected) {
                bl.x += bl.vx * dt;
                bl.y = bl.originY + std::sin(age * 4.5f) * 18.0f;
                if (age >= 0.14f && heroVuln &&
                    Overlaps(bl.x - 10.0f, bl.y - 10.0f, bl.x + 10.0f, bl.y + 10.0f,
                             m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                    KillHero("ink_death", 1);
                }
                if (bl.timer <= 0.0f || bl.x < b.arenaLeft - 40.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 30.0f, (bl.rallyCount == 1) ? Color4{ 0.14f, 0.96f, 1.0f, 0.88f } : Color4{ 1.0f, 0.24f, 0.56f, 0.86f });
                    bl.active = false;
                }
            } else {
                bl.x += bl.vx * dt;
                bl.y += bl.vy * dt;
                float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
                GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
                if (Overlaps(bl.x - 12.0f, bl.y - 12.0f, bl.x + 12.0f, bl.y + 12.0f, bx1, by1, bx2, by2)) {
                    SpawnInkBurstFx(bl.x, hitCY, 56.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                    bl.active = false;
                    DamageInkBoss(bl.x, hitCY, true);
                    if (b.state == InkBossState::Dying) return;
                    continue;
                }
                if (bl.timer <= 0.0f || bl.x > b.arenaRight + 80.0f || bl.x < b.arenaLeft - 80.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 30.0f, { 0.14f, 0.96f, 1.0f, 0.86f });
                    bl.active = false;
                }
            }
        } else if (bl.kind == 13) {
            // Sea Cannonball (Boss #10 CannonSalvo): parabolic arc; bounces once in P2; rare cyan shell parryable back!
            bl.timer -= dt;
            if (!bl.reflected) {
                bl.vy += 380.0f * dt;
                bl.x += bl.vx * dt;
                bl.y += bl.vy * dt;
                bl.angleRad += dt * 9.0f;
                const float age = bl.maxTimer - bl.timer;
                if (age >= 0.14f && heroVuln &&
                    Overlaps(bl.x - 11.0f, bl.y - 11.0f, bl.x + 11.0f, bl.y + 11.0f,
                             m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                    KillHero("ink_death", 1);
                }
                if (bl.y >= b.floorY - 8.0f) {
                    if (b.bossType == 9 && b.hp <= 8 && bl.rallyCount > 0) {
                        bl.y = b.floorY - 8.0f;
                        bl.vy = -215.0f;
                        bl.rallyCount--;
                        SpawnInkBurstFx(bl.x, b.floorY - 6.0f, 34.0f, { 0.14f, 0.96f, 1.0f, 0.92f });
                        m_audio.PlaySoundEffect("ink_clash", 0.50f);
                    } else {
                        SpawnInkBurstFx(bl.x, b.floorY - 8.0f, 44.0f, { 1.0f, 0.42f, 0.18f, 0.96f });
                        m_audio.PlaySoundEffect("ink_break", 0.62f);
                        bl.active = false;
                    }
                } else if (bl.timer <= 0.0f || bl.x < b.arenaLeft - 60.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 34.0f, { 0.18f, 0.88f, 1.0f, 0.88f });
                    bl.active = false;
                }
            } else {
                bl.x += bl.vx * dt;
                bl.y += bl.vy * dt;
                float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
                GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
                if (Overlaps(bl.x - 14.0f, bl.y - 14.0f, bl.x + 14.0f, bl.y + 14.0f, bx1, by1, bx2, by2)) {
                    SpawnInkBurstFx(bl.x, hitCY, 60.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                    bl.active = false;
                    DamageInkBoss(bl.x, hitCY, true);
                    if (b.state == InkBossState::Dying) return;
                    continue;
                }
                if (bl.timer <= 0.0f || bl.x > b.arenaRight + 80.0f || bl.x < b.arenaLeft - 80.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 32.0f, { 0.14f, 0.96f, 1.0f, 0.86f });
                    bl.active = false;
                }
            }
        } else if (bl.kind == 14) {
            // Mecha Flying Fish (rallyCount==0, leaps from sea over 0.26s) / Cyber-Shark Fin (rallyCount==1, 0.62s wake)
            bl.timer -= dt;
            if (!bl.falling) {
                const float age = bl.maxTimer - bl.timer;
                if (bl.rallyCount == 0) {
                    const float u = std::max(0.0f, std::min(1.0f, age / 0.26f));
                    bl.y = (b.floorY - 6.0f) + (bl.originY - (b.floorY - 6.0f)) * (1.0f - (1.0f - u) * (1.0f - u));
                    if (age >= 0.26f) {
                        bl.falling = true;
                        bl.y = bl.originY;
                        bl.maxTimer = 4.4f;
                        bl.timer = 4.4f;
                        SpawnInkBurstFx(bl.x, b.floorY - 6.0f, 34.0f, bl.parryable ? Color4{ 0.14f, 0.96f, 1.0f, 0.92f } : Color4{ 1.0f, 0.24f, 0.36f, 0.88f });
                        m_audio.PlaySoundEffect("ink_dash", 0.48f);
                    }
                } else {
                    bl.y = b.floorY - 16.0f;
                    if (age >= 0.62f) {
                        bl.falling = true;
                        bl.maxTimer = 4.4f;
                        bl.timer = 4.4f;
                        m_audio.PlaySoundEffect("ink_dash", 0.56f);
                    }
                }
            } else {
                const float age = bl.maxTimer - bl.timer;
                bl.x += bl.vx * dt;
                if (bl.rallyCount == 0) {
                    bl.y = bl.originY + std::sin(age * 6.0f) * 12.0f;
                    if (heroVuln && Overlaps(bl.x - 15.0f, bl.y - 10.0f, bl.x + 15.0f, bl.y + 10.0f,
                                             m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                        KillHero("ink_death", 1);
                    }
                } else {
                    bl.y = b.floorY - 16.0f;
                    if (heroVuln && Overlaps(bl.x - 18.0f, bl.y - 14.0f, bl.x + 18.0f, bl.y + 16.0f,
                                             m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 1.0f)) {
                        KillHero("ink_death", 1);
                    }
                }
                if (bl.timer <= 0.0f || bl.x < b.arenaLeft - 50.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 32.0f, bl.parryable ? Color4{ 0.14f, 0.96f, 1.0f, 0.86f } : Color4{ 1.0f, 0.24f, 0.36f, 0.86f });
                    bl.active = false;
                }
            }
        } else if (bl.kind == 15) {
            // Medusa Petrification Wave Ring (Boss #10 P3): expanding circle — dash i-frames phase cleanly through!
            bl.timer -= dt;
            bl.radius += bl.vx * dt;
            if (bl.radius >= 38.0f && bl.radius <= 540.0f && !m_hero.dead && !m_levelComplete && m_hero.invulnTimer <= 0.0f) {
                const float dist = std::hypot(hcx - bl.originX, hcy - bl.originY);
                if (std::fabs(dist - bl.radius) <= 12.0f) {
                    if (IsInkDashInvuln()) {
                        if (bl.rallyCount == 0) {
                            bl.rallyCount = 1;
                            SpawnInkBurstFx(hcx, hcy, 44.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                            m_audio.PlaySoundEffect("ink_dash", 0.78f);
                        }
                    } else if (heroVuln) {
                        KillHero("ink_death", 1);
                    }
                }
            }
            if (bl.radius > 620.0f || bl.timer <= 0.0f) bl.active = false;
        } else if (bl.kind == 16) {
            // Electric Eel (Boss #10 P3): sinuous wave; rare Cyan eel parryable back at Boss!
            bl.timer -= dt;
            const float age = bl.maxTimer - bl.timer;
            if (!bl.reflected) {
                bl.x += bl.vx * dt;
                bl.y = bl.originY + std::sin(age * 5.2f + bl.angleRad) * 26.0f;
                if (age >= 0.16f && heroVuln &&
                    Overlaps(bl.x - 16.0f, bl.y - 8.0f, bl.x + 16.0f, bl.y + 8.0f,
                             m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                    KillHero("ink_death", 1);
                }
                if (bl.timer <= 0.0f || bl.x < b.arenaLeft - 50.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 32.0f, bl.parryable ? Color4{ 0.14f, 0.96f, 1.0f, 0.88f } : Color4{ 0.78f, 0.28f, 1.0f, 0.86f });
                    bl.active = false;
                }
            } else {
                bl.x += bl.vx * dt;
                bl.y += bl.vy * dt;
                float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
                GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
                if (Overlaps(bl.x - 14.0f, bl.y - 10.0f, bl.x + 14.0f, bl.y + 10.0f, bx1, by1, bx2, by2)) {
                    SpawnInkBurstFx(bl.x, hitCY, 58.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                    bl.active = false;
                    DamageInkBoss(bl.x, hitCY, true);
                    if (b.state == InkBossState::Dying) return;
                    continue;
                }
                if (bl.timer <= 0.0f || bl.x > b.arenaRight + 80.0f || bl.x < b.arenaLeft - 80.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 30.0f, { 0.14f, 0.96f, 1.0f, 0.86f });
                    bl.active = false;
                }
            }
        } else if (bl.kind == 17) {
            // Concert Twins Feather-Knife (Boss #11): 0.44s glowing hover-aim anticipation -> aimed flight; cyan (parryable) reflects!
            bl.timer -= dt;
            if (!bl.falling) {
                bl.angleRad = std::atan2(hcy - bl.y, hcx - bl.x);
                if (bl.timer <= 0.0f) {
                    bl.falling = true;
                    const float spd = bl.parryable ? 265.0f : 285.0f;
                    bl.vx = std::cos(bl.angleRad) * spd;
                    bl.vy = std::sin(bl.angleRad) * spd;
                    bl.maxTimer = 2.6f;
                    bl.timer = 2.6f;
                    m_audio.PlaySoundEffect("ink_slash", 0.56f);
                }
            } else if (!bl.reflected) {
                bl.x += bl.vx * dt;
                bl.y += bl.vy * dt;
                const float age = bl.maxTimer - bl.timer;
                if (age >= 0.06f && heroVuln &&
                    Overlaps(bl.x - 10.0f, bl.y - 10.0f, bl.x + 10.0f, bl.y + 10.0f,
                             m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                    KillHero("ink_death", 1);
                }
                if (bl.timer <= 0.0f || bl.y >= b.floorY - 4.0f || bl.x < b.arenaLeft - 40.0f || bl.x > b.arenaRight + 40.0f) {
                    SpawnInkBurstFx(bl.x, std::min(bl.y, b.floorY - 6.0f), 32.0f,
                                    bl.parryable ? Color4{ 0.18f, 0.96f, 1.0f, 0.90f } : Color4{ 1.0f, 0.24f, 0.36f, 0.88f });
                    bl.active = false;
                }
            } else {
                bl.x += bl.vx * dt;
                bl.y += bl.vy * dt;
                bl.angleRad = std::atan2(bl.vy, bl.vx);
                bool hitA = false, hitB = false;
                float hitCY = bl.y;
                if (b.mainHp > 0) {
                    float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, cy = 0.0f;
                    GetInkBossHitbox(b, bx1, by1, bx2, by2, cy);
                    if (Overlaps(bl.x - 14.0f, bl.y - 14.0f, bl.x + 14.0f, bl.y + 14.0f, bx1, by1, bx2, by2)) {
                        hitA = true; hitCY = cy;
                    }
                }
                if (!hitA && b.twinActive && b.twinHp > 0) {
                    float tx1 = 0.0f, ty1 = 0.0f, tx2 = 0.0f, ty2 = 0.0f, cy = 0.0f;
                    GetInkTwinHitbox(b, tx1, ty1, tx2, ty2, cy);
                    if (Overlaps(bl.x - 14.0f, bl.y - 14.0f, bl.x + 14.0f, bl.y + 14.0f, tx1, ty1, tx2, ty2)) {
                        hitB = true; hitCY = cy;
                    }
                }
                if (hitA || hitB) {
                    SpawnInkBurstFx(bl.x, hitCY, 58.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                    bl.active = false;
                    DamageInkBoss(bl.x, hitCY, true, hitB ? 1 : -1);
                    if (b.state == InkBossState::Dying) return;
                    continue;
                }
                if (bl.timer <= 0.0f || bl.x < b.arenaLeft - 80.0f || bl.x > b.arenaRight + 80.0f ||
                    bl.y < b.floorY - 340.0f || bl.y > b.floorY + 60.0f) {
                    SpawnInkBurstFx(bl.x, bl.y, 30.0f, { 0.14f, 0.96f, 1.0f, 0.86f });
                    bl.active = false;
                }
            }
        }
    }

    if (b.bossType == 2) {
        // Stage 20: Gale Fan-Master / 绯扇墨客 (7 HP, smooth physics, wind push, ricochet iron-fan discs, parabolic vault, P2 cyclone)
        const bool p2 = (b.hp <= 4);
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
        b.twinActive = false;
        auto nextFanMove = [&]() {
            b.windPushVx = 0.0f;
            const int mod = p2 ? 4 : 3;
            const int sel = b.attackIndex % mod;
            b.attackIndex++;
            StartInkBossMove(sel, false);
        };
        switch (b.state) {
            case InkBossState::Idle:
                b.windPushVx = 0.0f;
                b.y += (b.floorY - b.y) * std::min(1.0f, dt * 8.0f);
                b.facingRight = (hcx >= b.x);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextFanMove();
                break;
            case InkBossState::FanGustCast:
                if (b.comboStep == 0) {
                    const float k = 1.0f - std::exp(-9.0f * dt);
                    b.x += (b.targetX - b.x) * k;
                    b.y += (b.floorY - b.y) * k;
                    b.facingRight = (b.targetX < midX);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 1;
                        b.stateTimer = 1.35f;
                        b.subWaveCount = 3;
                        b.subTimer = 0.05f;
                        const float dir = b.facingRight ? 1.0f : -1.0f;
                        b.windPushVx = dir * (p2 ? 96.0f : 78.0f);
                        m_audio.PlaySoundEffect("ink_boss_wave", 0.72f);
                    }
                } else {
                    const float dir = b.facingRight ? 1.0f : -1.0f;
                    b.windPushVx = dir * (p2 ? 96.0f : 78.0f);
                    b.subTimer -= dt;
                    if (b.subTimer <= 0.0f && b.subWaveCount > 0) {
                        b.subTimer = 0.42f;
                        const int shotIdx = 3 - b.subWaveCount;
                        const float heights[3] = { b.floorY - 18.0f, b.floorY - 58.0f, b.floorY - 22.0f };
                        for (int s = 0; s < 10; ++s) {
                            if (b.blades[s].active) continue;
                            InkBossBlade& bl = b.blades[s];
                            bl = InkBossBlade{};
                            bl.active = true; bl.falling = true; bl.parryable = true; bl.kind = 5;
                            bl.x = b.x + dir * 24.0f;
                            bl.y = heights[std::max(0, std::min(2, shotIdx))];
                            bl.vx = dir * (p2 ? 320.0f : 275.0f);
                            bl.vy = 0.0f;
                            bl.radius = 15.0f;
                            bl.maxTimer = 2.4f; bl.timer = 2.4f;
                            break;
                        }
                        b.subWaveCount--;
                        m_audio.PlaySoundEffect("ink_slash", 0.84f);
                    }
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.windPushVx = 0.0f;
                        b.state = InkBossState::Recover;
                        b.stateTimer = p2 ? 0.62f : 0.78f;
                    }
                }
                break;
            case InkBossState::FanRicochetCast:
                b.windPushVx = 0.0f;
                if (b.comboStep == 0) {
                    const float u = std::max(0.0f, std::min(1.0f, 1.0f - b.stateTimer / 0.38f));
                    const float ease = 1.0f - (1.0f - u) * (1.0f - u);
                    b.x = b.iaiStartX + (b.targetX - b.iaiStartX) * ease;
                    b.y = b.floorY + (b.targetY - b.floorY) * ease;
                    b.facingRight = (hcx >= b.x);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        const float dir = (hcx >= b.x) ? 1.0f : -1.0f;
                        auto spawnDisc = [&](float dvx, float dvy) {
                            const int slot = AllocBossBlade(b, 1);
                            InkBossBlade& bl = b.blades[slot];
                            bl = InkBossBlade{};
                            bl.active = true; bl.falling = true; bl.parryable = true; bl.kind = 1;
                            bl.x = b.x + dir * 20.0f; bl.y = b.y - 20.0f;
                            bl.vx = dvx; bl.vy = dvy;
                            bl.radius = 14.0f;
                            bl.rallyCount = 3;
                            bl.maxTimer = 3.8f; bl.timer = 3.8f;
                        };
                        spawnDisc(dir * 285.0f, 210.0f);
                        if (p2) spawnDisc(dir * 250.0f, -185.0f);
                        SpawnInkBurstFx(b.x, b.y - 20.0f, 44.0f, { 1.0f, 0.34f, 0.58f, 1.0f });
                        m_audio.PlaySoundEffect("ink_slash", 0.92f);
                        b.comboStep = 1;
                        b.stateTimer = 0.42f;
                    }
                } else {
                    const float k = 1.0f - std::exp(-7.5f * dt);
                    b.y += (b.floorY - b.y) * k;
                    b.facingRight = (hcx >= b.x);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.y = b.floorY;
                        b.state = InkBossState::Recover;
                        b.stateTimer = p2 ? 0.85f : 1.02f;
                    }
                }
                break;
            case InkBossState::FanVaultArc:
                b.windPushVx = 0.0f;
                if (b.comboStep == 0) {
                    b.facingRight = (hcx >= b.x);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 1;
                        b.stateTimer = 0.58f;
                        m_audio.PlaySoundEffect("ink_jump", 0.88f);
                    }
                } else {
                    b.stateTimer -= dt;
                    const float u = std::max(0.0f, std::min(1.0f, 1.0f - b.stateTimer / 0.58f));
                    b.x = b.iaiStartX + (b.targetX - b.iaiStartX) * u;
                    b.y = b.floorY - 118.0f * 4.0f * u * (1.0f - u);
                    if (b.stateTimer <= 0.0f) {
                        b.y = b.floorY;
                        SpawnInkLandBlot(b.x, b.floorY, true);
                        m_audio.PlaySoundEffect("ink_boss_wave", 0.68f);
                        if (p2 && b.subWaveCount > 0) {
                            b.subWaveCount--;
                            const float dir = (hcx >= b.x) ? 1.0f : -1.0f;
                            b.facingRight = (dir > 0.0f);
                            b.iaiStartX = b.x;
                            b.targetX = std::max(b.arenaLeft + 54.0f, std::min(b.arenaRight - 54.0f, hcx + dir * 70.0f));
                            b.comboStep = 0;
                            b.stateTimer = 0.26f;
                        } else {
                            b.state = InkBossState::Recover;
                            b.stateTimer = p2 ? 0.62f : 0.78f;
                        }
                    }
                }
                break;
            case InkBossState::FanCycloneCast:
                b.windPushVx = 0.0f;
                if (b.comboStep == 0) {
                    const float k = 1.0f - std::exp(-8.0f * dt);
                    b.x += (b.targetX - b.x) * k;
                    b.y += (b.targetY - b.y) * k;
                    b.facingRight = (hcx >= b.x);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        for (int w = 0; w < 2; ++w) {
                            InkShockwave& sw = b.waves[w];
                            sw = InkShockwave{};
                            sw.active = true;
                            sw.x = b.x + (w == 0 ? -18.0f : 18.0f);
                            sw.y = b.floorY;
                            sw.vx = (w == 0 ? -215.0f : 215.0f);
                            sw.maxLife = 2.0f; sw.life = 2.0f;
                        }
                        const float angDegs[4] = { -25.0f, -60.0f, -120.0f, -155.0f };
                        for (int kOrb = 0; kOrb < 4 && m_projectiles.size() < 128; ++kOrb) {
                            const float rad = angDegs[kOrb] * 0.0174532925f;
                            Projectile proj;
                            proj.speed = 185.0f;
                            proj.turnRate = 0.0f; proj.life = 3.2f; proj.radius = 7.0f;
                            proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                            proj.reflected = false; proj.sprite = "ink_orb";
                            proj.x = b.x + std::cos(rad) * 20.0f;
                            proj.y = (b.y - 22.0f) + std::sin(rad) * 20.0f;
                            proj.prevX = proj.x; proj.prevY = proj.y;
                            proj.vx = std::cos(rad) * proj.speed;
                            proj.vy = std::sin(rad) * proj.speed;
                            m_projectiles.push_back(proj);
                        }
                        SpawnInkBurstFx(b.x, b.y - 22.0f, 72.0f, { 1.0f, 0.34f, 0.58f, 1.0f });
                        m_audio.PlaySoundEffect("ink_boss_wave", 0.90f);
                        b.comboStep = 1;
                        b.stateTimer = 0.38f;
                    }
                } else {
                    const float k = 1.0f - std::exp(-7.5f * dt);
                    b.y += (b.floorY - b.y) * k;
                    b.facingRight = (hcx >= b.x);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.y = b.floorY;
                        b.state = InkBossState::Recover;
                        b.stateTimer = 0.88f;
                    }
                }
                break;
            case InkBossState::Recover:
                b.windPushVx = 0.0f;
                b.y += (b.floorY - b.y) * std::min(1.0f, dt * 8.0f);
                b.facingRight = (hcx >= b.x);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextFanMove();
                break;
            case InkBossState::Stagger:
                b.windPushVx = 0.0f;
                b.x = std::max(b.arenaLeft + 26.0f, std::min(b.arenaRight - 26.0f, b.x + b.vx * dt));
                b.y += (b.floorY - b.y) * std::min(1.0f, dt * 10.0f);
                b.vx *= std::exp(-7.0f * dt);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) { b.vx = 0.0f; b.y = b.floorY; nextFanMove(); }
                break;
            default:
                b.windPushVx = 0.0f;
                b.y += (b.floorY - b.y) * std::min(1.0f, dt * 8.0f);
                b.state = InkBossState::Idle; b.stateTimer = 0.6f;
                break;
        }
        if (heroVuln && b.state != InkBossState::Stagger && b.invulnTimer <= 0.0f) {
            if (Overlaps(b.x - 16.0f, b.y - 42.0f, b.x + 16.0f, b.y - 2.0f,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("ink_death", 1);
            }
        }
        return;
    }

    if (b.bossType == 3) {
        // Stage 21: Ink Weaver / 织墨蛛姬 (9 HP, P2<=5, P3<=2, evade glide, double-wave silk grid, pull-dash needle, 6 spires + orb, dual cocoon rings)
        const bool p2 = (b.hp <= 5);
        const bool p3 = (b.hp <= 2);
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
        const float recDur = p3 ? 0.28f : (p2 ? 0.38f : 0.56f);
        auto nextWeaverMove = [&]() {
            const int sel = b.attackIndex % 4;
            b.attackIndex++;
            StartInkBossMove(sel, false);
        };
        switch (b.state) {
            case InkBossState::Idle:
                b.x = std::max(b.arenaLeft + 44.0f, std::min(b.arenaRight - 44.0f, b.x + b.vx * dt));
                b.vx *= std::exp(-5.0f * dt);
                b.y += ((b.hoverBaseY + std::sin(m_physTime * 2.5f) * 8.0f) - b.y) * std::min(1.0f, dt * 3.0f);
                b.facingRight = (hcx >= b.x);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextWeaverMove();
                break;
            case InkBossState::WebWeave:
                if (b.subWaveCount > 0) {
                    b.subTimer -= dt;
                    if (b.subTimer <= 0.0f) {
                        b.subWaveCount--;
                        const float span = b.arenaRight - b.arenaLeft;
                        const float maxT = p3 ? 0.52f : 0.58f;
                        for (int k = 0; k < 6; ++k) {
                            InkBossHazardLine& ln = b.lines[k];
                            ln.active = true; ln.lethal = false;
                            const float frac = (float)k / 5.0f;
                            const float baseX = b.arenaLeft + 36.0f + (span - 72.0f) * frac;
                            const float tilt = ((k & 1) == 0) ? -170.0f : 170.0f;
                            ln.x1 = std::max(b.arenaLeft, std::min(b.arenaRight, baseX));
                            ln.y1 = b.floorY - 265.0f;
                            ln.x2 = std::max(b.arenaLeft, std::min(b.arenaRight, ln.x1 + tilt));
                            ln.y2 = b.floorY;
                            ln.maxTimer = maxT;
                            ln.timer = maxT;
                        }
                        m_audio.PlaySoundEffect("ink_lantern", 0.72f);
                    }
                }
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    b.state = InkBossState::Recover;
                    b.stateTimer = recDur;
                }
                break;
            case InkBossState::NeedleTelegraph:
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    const int slot = AllocBossBlade(b, 2);
                    InkBossBlade& bl = b.blades[slot];
                    bl = InkBossBlade{};
                    bl.active = true; bl.falling = true; bl.parryable = true; bl.kind = 2;
                    const float dir = b.facingRight ? 1.0f : -1.0f;
                    bl.originX = b.x; bl.originY = b.y - 6.0f;
                    bl.x = b.x + dir * 20.0f; bl.y = b.y - 6.0f;
                    bl.vx = dir * (p3 ? 600.0f : (p2 ? 540.0f : 500.0f));
                    bl.vy = 0.0f;
                    bl.radius = 14.0f;
                    bl.maxTimer = p2 ? 1.32f : 1.38f;
                    bl.timer = bl.maxTimer;
                    b.state = InkBossState::NeedleThrow;
                    b.stateTimer = 1.45f;
                    m_audio.PlaySoundEffect("ink_dash", 0.90f);
                }
                break;
            case InkBossState::NeedleThrow: {
                b.stateTimer -= dt;
                bool hasNeedle = false;
                for (int ni = 0; ni < 10; ++ni) {
                    if (b.blades[ni].active && b.blades[ni].kind == 2) { hasNeedle = true; break; }
                }
                if (!hasNeedle || b.stateTimer <= 0.0f) {
                    b.state = InkBossState::Recover;
                    b.stateTimer = recDur;
                }
                break;
            }
            case InkBossState::PillarCast:
                b.x += (midX - b.x) * std::min(1.0f, dt * 2.4f);
                b.subTimer -= dt;
                if (b.subTimer <= 0.0f && b.subWaveCount > 0) {
                    b.subTimer = p3 ? 0.22f : (p2 ? 0.25f : 0.32f);
                    for (int i = 0; i < 6; ++i) {
                        if (b.pillars[i].active) continue;
                        InkBossPillar& pl = b.pillars[i];
                        pl.active = true; pl.lethal = false;
                        pl.x = std::max(b.arenaLeft + 26.0f, std::min(b.arenaRight - 26.0f, hcx));
                        pl.halfW = 20.0f; pl.floorY = b.floorY; pl.height = 310.0f;
                        pl.maxTimer = p3 ? 0.32f : (p2 ? 0.36f : 0.42f);
                        pl.timer = pl.maxTimer;
                        break;
                    }
                    if (b.subWaveCount == 3 && m_projectiles.size() < 128) {
                        const float dx = hcx - b.x;
                        const float dy = hcy - b.y;
                        const float d = std::max(1.0f, std::hypot(dx, dy));
                        Projectile proj;
                        proj.speed = p3 ? 215.0f : 190.0f;
                        proj.turnRate = 0.0f; proj.life = 3.2f; proj.radius = 7.0f;
                        proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                        proj.reflected = false; proj.sprite = "ink_orb";
                        proj.x = b.x; proj.y = b.y;
                        proj.prevX = proj.x; proj.prevY = proj.y;
                        proj.vx = (dx / d) * proj.speed; proj.vy = (dy / d) * proj.speed;
                        m_projectiles.push_back(proj);
                    }
                    b.subWaveCount--;
                    m_audio.PlaySoundEffect("ink_lantern", 0.58f);
                }
                b.stateTimer -= dt;
                if (b.subWaveCount <= 0 && b.stateTimer <= 0.0f) {
                    b.state = InkBossState::Recover;
                    b.stateTimer = recDur;
                }
                break;
            case InkBossState::CocoonBurst:
                if (b.comboStep == 0) {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        const int cnt = 8;
                        const float spd = p2 ? 225.0f : 205.0f;
                        for (int k = 0; k < cnt && m_projectiles.size() < 128; ++k) {
                            const float ang = ((float)k / (float)cnt) * 6.2831853f;
                            Projectile proj;
                            proj.speed = spd;
                            proj.turnRate = 0.0f; proj.life = 3.2f; proj.radius = 7.0f;
                            proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                            proj.reflected = false; proj.sprite = "ink_orb";
                            proj.x = b.x + std::cos(ang) * 24.0f; proj.y = b.y + std::sin(ang) * 24.0f;
                            proj.prevX = proj.x; proj.prevY = proj.y;
                            proj.vx = std::cos(ang) * proj.speed; proj.vy = std::sin(ang) * proj.speed;
                            m_projectiles.push_back(proj);
                        }
                        SpawnInkBurstFx(b.x, b.y, 76.0f, { 0.90f, 0.38f, 1.0f, 1.0f });
                        m_audio.PlaySoundEffect("ink_slash", 0.92f);
                        if (b.subWaveCount > 0) {
                            b.subWaveCount--;
                            b.comboStep = 1;
                            b.subTimer = 0.30f;
                        } else {
                            b.state = InkBossState::Recover;
                            b.stateTimer = recDur + 0.14f;
                        }
                    }
                } else {
                    b.subTimer -= dt;
                    if (b.subTimer <= 0.0f) {
                        const int cnt = 8;
                        const float spd = 235.0f;
                        const float offAng = 22.5f * 0.0174532925f;
                        for (int k = 0; k < cnt && m_projectiles.size() < 128; ++k) {
                            const float ang = offAng + ((float)k / (float)cnt) * 6.2831853f;
                            Projectile proj;
                            proj.speed = spd;
                            proj.turnRate = 0.0f; proj.life = 3.2f; proj.radius = 7.0f;
                            proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                            proj.reflected = false; proj.sprite = "ink_orb";
                            proj.x = b.x + std::cos(ang) * 24.0f; proj.y = b.y + std::sin(ang) * 24.0f;
                            proj.prevX = proj.x; proj.prevY = proj.y;
                            proj.vx = std::cos(ang) * proj.speed; proj.vy = std::sin(ang) * proj.speed;
                            m_projectiles.push_back(proj);
                        }
                        SpawnInkBurstFx(b.x, b.y, 76.0f, { 0.18f, 0.96f, 1.0f, 1.0f });
                        m_audio.PlaySoundEffect("ink_slash", 0.95f);
                        b.state = InkBossState::Recover;
                        b.stateTimer = recDur + 0.16f;
                    }
                }
                break;
            case InkBossState::Recover:
                b.x = std::max(b.arenaLeft + 44.0f, std::min(b.arenaRight - 44.0f, b.x + b.vx * dt));
                b.vx *= std::exp(-5.0f * dt);
                b.y += ((b.hoverBaseY + std::sin(m_physTime * 2.5f) * 8.0f) - b.y) * std::min(1.0f, dt * 3.2f);
                b.facingRight = (hcx >= b.x);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextWeaverMove();
                break;
            case InkBossState::Stagger:
                b.x = std::max(b.arenaLeft + 40.0f, std::min(b.arenaRight - 40.0f, b.x + b.vx * dt));
                b.vx *= std::exp(-6.5f * dt);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) { b.vx = 0.0f; nextWeaverMove(); }
                break;
            default:
                b.state = InkBossState::Idle; b.stateTimer = 0.55f;
                break;
        }
        if (heroVuln && b.state != InkBossState::Stagger && b.invulnTimer <= 0.0f) {
            if (Overlaps(b.x - 16.0f, b.y - 22.0f, b.x + 16.0f, b.y + 22.0f,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("ink_death", 1);
            }
        }
        return;
    }

    if (b.bossType == 4) {
        // Stage 22: Astral Shogun (8 HP, pre-teleport beacon, sky-sword rain curtain, 3-step phantom slash, parryable crescent wave rally, P2 radial starburst)
        const bool p2 = (b.hp <= 4);
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
        auto beginShogunMove = [&](int sel, bool allowWarp) {
            float destX = b.x;
            float destY = b.floorY;
            if (sel == 0)      { destX = midX; destY = b.floorY; }
            else if (sel == 1) { destX = b.x;  destY = b.floorY; }
            else if (sel == 2) { destX = (hcx < midX) ? (b.arenaRight - 64.0f) : (b.arenaLeft + 64.0f); destY = b.floorY; }
            else               { destX = midX; destY = b.floorY - 148.0f; }

            if (allowWarp && sel != 1 && std::hypot(destX - b.x, destY - b.y) > 48.0f) {
                b.targetX = destX;
                b.targetY = destY;
                b.pendingMove = sel;
                b.warpMaxTimer = p2 ? 0.48f : 0.56f;
                b.stateTimer = b.warpMaxTimer;
                b.vx = 0.0f;
                b.vy = 0.0f;
                b.state = InkBossState::WarpTelegraph;
                b.afterX[2] = b.afterX[1]; b.afterY[2] = b.afterY[1]; b.afterAlpha[2] = b.afterAlpha[1] * 0.7f;
                b.afterX[1] = b.afterX[0]; b.afterY[1] = b.afterY[0]; b.afterAlpha[1] = b.afterAlpha[0] * 0.7f;
                b.afterX[0] = b.x; b.afterY[0] = b.y; b.afterAlpha[0] = 0.80f;
                SpawnInkBurstFx(b.x, b.y - 24.0f, 52.0f, { 0.14f, 0.96f, 1.0f, 0.90f });
                m_audio.PlaySoundEffect("ink_lantern", 0.72f);
                return;
            }
            StartInkBossMove(sel, false);
        };
        auto nextShogunMove = [&]() {
            const int mod = p2 ? 4 : 3;
            const int sel = b.attackIndex % mod;
            b.attackIndex++;
            beginShogunMove(sel, true);
        };
        switch (b.state) {
            case InkBossState::Idle:
                b.facingRight = (hcx >= b.x);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextShogunMove();
                break;
            case InkBossState::WarpTelegraph:
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    b.x = b.targetX;
                    b.y = b.targetY;
                    b.facingRight = (hcx >= b.x);
                    b.contactGrace = 0.16f;
                    SpawnInkBurstFx(b.x, b.y - 24.0f, 64.0f, { 0.98f, 0.80f, 0.28f, 1.0f });
                    m_audio.PlaySoundEffect("ink_clash", 0.78f);
                    beginShogunMove(b.pendingMove, false);
                }
                break;
            case InkBossState::SwordRainCast:
                b.subTimer -= dt;
                if (b.subTimer <= 0.0f && b.subWaveCount > 0) {
                    b.subTimer = 0.72f;
                    const int gapA = ((b.attackIndex + b.subWaveCount) % 5) + 1;
                    const int gapB = (gapA + 3) % 7;
                    const int totalCols = 8;
                    for (int c = 0; c < totalCols; ++c) {
                        if (c == gapA || c == gapB) continue;
                        const int slot = AllocBossBlade(b, 0);
                        InkBossBlade& bl = b.blades[slot];
                        bl = InkBossBlade{};
                        bl.active = true; bl.falling = false; bl.kind = 0;
                        bl.x = b.arenaLeft + 44.0f + (b.arenaRight - b.arenaLeft - 88.0f) * ((float)c / (float)(totalCols - 1));
                        bl.y = b.floorY - 252.0f;
                        bl.originX = bl.x; bl.originY = bl.y;
                        bl.maxTimer = p2 ? 0.58f : 0.68f; bl.timer = bl.maxTimer;
                    }
                    b.subWaveCount--;
                    m_audio.PlaySoundEffect("ink_clash", 0.72f);
                }
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    b.state = InkBossState::Recover;
                    b.stateTimer = p2 ? 0.64f : 0.85f;
                }
                break;
            case InkBossState::ComboTelegraph:
                b.facingRight = (hcx >= b.x);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    // Store afterimage
                    b.afterX[2] = b.afterX[1]; b.afterY[2] = b.afterY[1]; b.afterAlpha[2] = b.afterAlpha[1] * 0.7f;
                    b.afterX[1] = b.afterX[0]; b.afterY[1] = b.afterY[0]; b.afterAlpha[1] = b.afterAlpha[0] * 0.7f;
                    b.afterX[0] = b.x; b.afterY[0] = b.y; b.afterAlpha[0] = 0.82f;
                    b.state = InkBossState::ComboSlash;
                    const float dir = b.facingRight ? 1.0f : -1.0f;
                    b.vx = dir * (p2 ? 640.0f : 560.0f);
                    b.stateTimer = 0.22f;
                    m_audio.PlaySoundEffect("ink_dash", 0.94f);
                }
                break;
            case InkBossState::ComboSlash:
                b.x = std::max(b.arenaLeft + 28.0f, std::min(b.arenaRight - 28.0f, b.x + b.vx * dt));
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    b.vx = 0.0f;
                    b.comboStep--;
                    if (b.comboStep > 0) {
                        b.state = InkBossState::ComboTelegraph;
                        b.stateTimer = p2 ? 0.24f : 0.30f;
                    } else {
                        b.state = InkBossState::Recover;
                        b.stateTimer = p2 ? 0.72f : 0.92f;
                    }
                }
                break;
            case InkBossState::WaveCast:
                b.facingRight = (hcx >= b.x);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    const int slot = AllocBossBlade(b, 3);
                    InkBossBlade& bl = b.blades[slot];
                    bl = InkBossBlade{};
                    bl.active = true; bl.falling = true; bl.parryable = true; bl.kind = 3;
                    const float dir = b.facingRight ? 1.0f : -1.0f;
                    bl.x = b.x + dir * 24.0f; bl.y = b.floorY;
                    bl.vx = dir * (p2 ? 320.0f : 275.0f);
                    bl.vy = 0.0f; bl.radius = 22.0f;
                    bl.maxTimer = 2.6f; bl.timer = 2.6f;
                    bl.rallyCount = 0;
                    m_audio.PlaySoundEffect("ink_boss_wave", 0.90f);
                    b.state = InkBossState::Recover;
                    b.stateTimer = p2 ? 1.08f : 1.25f;
                }
                break;
            case InkBossState::StarBurstTelegraph:
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    for (int k = 0; k < 8; ++k) {
                        const float ang = ((float)k / 8.0f) * 6.2831853f;
                        InkBossBlade& bl = b.blades[k];
                        bl = InkBossBlade{};
                        bl.active = true; bl.falling = false; bl.kind = 4;
                        bl.x = b.x + std::cos(ang) * 24.0f;
                        bl.y = b.y + std::sin(ang) * 24.0f;
                        bl.angleRad = ang;
                        bl.vx = std::cos(ang) * 320.0f;
                        bl.vy = std::sin(ang) * 320.0f;
                        bl.maxTimer = 0.34f; bl.timer = 0.34f;
                    }
                    b.state = InkBossState::StarBurstSlam;
                    b.vy = 540.0f;
                    m_audio.PlaySoundEffect("ink_clash", 0.95f);
                }
                break;
            case InkBossState::StarBurstSlam:
                b.y = std::min(b.floorY, b.y + b.vy * dt);
                if (b.y >= b.floorY) {
                    SpawnInkLandBlot(b.x, b.floorY, true);
                    m_audio.PlaySoundEffect("ink_boss_wave", 0.92f);
                    b.state = InkBossState::Recover;
                    b.stateTimer = 0.95f;
                }
                break;
            case InkBossState::Recover:
                b.facingRight = (hcx >= b.x);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextShogunMove();
                break;
            case InkBossState::Stagger:
                b.x = std::max(b.arenaLeft + 28.0f, std::min(b.arenaRight - 28.0f, b.x + b.vx * dt));
                b.vx *= std::exp(-6.5f * dt);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) { b.vx = 0.0f; nextShogunMove(); }
                break;
            default:
                b.x = midX; b.y = b.floorY;
                b.state = InkBossState::Idle; b.stateTimer = 0.6f;
                break;
        }
        if (heroVuln && b.state != InkBossState::Stagger && b.state != InkBossState::WarpTelegraph &&
            b.contactGrace <= 0.0f && b.invulnTimer <= 0.0f) {
            if (Overlaps(b.x - 18.0f, b.y - 46.0f, b.x + 18.0f, b.y - 2.0f,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("ink_death", 1);
            }
        }
        return;
    }

    auto moveBossToward = [](float& x, float& y, float tx, float ty, float maxSpeed, float stepDt) -> float {
        const float dx = tx - x, dy = ty - y;
        const float dist = std::hypot(dx, dy);
        const float step = maxSpeed * stepDt;
        if (dist <= step || dist < 0.001f) { x = tx; y = ty; return 0.0f; }
        x += (dx / dist) * step;
        y += (dy / dist) * step;
        return dist - step;
    };

    if (b.bossType == 5) {
        // Stage 23: Roulette Dice-Fiend (9 HP, Cuphead King Dice inspired — capped smooth glide, zero snaps!)
        const bool p2 = (b.hp <= 5);
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
        const float glideSpd = p2 ? 285.0f : 240.0f;
        auto startDiceMove = [&](int s) {
            b.vx = 0.0f; b.vy = 0.0f;
            b.comboStep = 0; b.subWaveCount = 0; b.subTimer = 0.0f;
            if (s == 0) {
                const bool toLeft = (b.x < midX);
                b.targetX = toLeft ? (b.arenaLeft + 70.0f) : (b.arenaRight - 70.0f);
                b.targetY = b.floorY - 82.0f;
                b.facingRight = toLeft;
                b.state = InkBossState::DiceParade;
                b.stateTimer = 0.52f;
            } else if (s == 1) {
                b.targetX = midX;
                b.targetY = b.floorY - 122.0f;
                b.state = InkBossState::SlotRoulette;
                b.stateTimer = 0.72f;
            } else if (s == 2) {
                b.targetX = midX;
                b.targetY = b.floorY - 145.0f;
                b.state = InkBossState::MagicianClap;
                b.stateTimer = 0.46f;
            } else {
                b.targetX = midX;
                b.targetY = b.floorY - 115.0f;
                b.subWaveCount = p2 ? 10 : 8;
                b.subTimer = 0.12f;
                b.state = InkBossState::JackpotFrenzy;
                b.stateTimer = 0.42f;
            }
        };
        auto nextDiceMove = [&]() {
            const int mod = p2 ? 4 : 3;
            const int sel = b.attackIndex % mod;
            b.attackIndex++;
            startDiceMove(sel);
        };
        switch (b.state) {
            case InkBossState::Idle:
                moveBossToward(b.x, b.y, b.x, b.hoverBaseY + std::sin(m_physTime * 2.6f) * 8.0f, 120.0f, dt);
                b.facingRight = (hcx >= b.x);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextDiceMove();
                break;
            case InkBossState::DiceParade:
                if (b.comboStep == 0) {
                    const float remDist = moveBossToward(b.x, b.y, b.targetX, b.targetY, glideSpd, dt);
                    b.facingRight = (b.targetX < midX);
                    b.stateTimer -= dt;
                    if ((b.stateTimer <= 0.0f && remDist <= 10.0f) || b.stateTimer <= -2.4f) {
                        b.comboStep = 1;
                        b.subWaveCount = p2 ? 10 : 8;
                        b.subTimer = 0.05f;
                        b.stateTimer = p2 ? 3.15f : 2.95f;
                        m_audio.PlaySoundEffect("ink_lantern", 0.72f);
                    }
                } else {
                    const float dir = b.facingRight ? 1.0f : -1.0f;
                    b.subTimer -= dt;
                    if (b.subTimer <= 0.0f && b.subWaveCount > 0) {
                        b.subTimer = p2 ? 0.26f : 0.30f;
                        const int totalCards = p2 ? 10 : 8;
                        const int cardIdx = totalCards - b.subWaveCount;
                        const int s = AllocBossBlade(b, 6);
                        InkBossBlade& bl = b.blades[s];
                        bl = InkBossBlade{};
                        bl.active = true; bl.falling = true; bl.kind = 6;
                        bl.parryable = p2 ? (cardIdx == 1 || cardIdx == 3 || cardIdx == 6 || cardIdx == 8)
                                          : (cardIdx == 1 || cardIdx == 4 || cardIdx == 6);
                        bl.x = b.x + dir * 22.0f; bl.y = b.floorY;
                        bl.vx = dir * (p2 ? 245.0f : 210.0f);
                        bl.radius = 15.0f;
                        bl.maxTimer = 3.6f; bl.timer = 3.6f;
                        b.subWaveCount--;
                        m_audio.PlaySoundEffect("ink_slash", 0.72f);
                    }
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.state = InkBossState::Recover;
                        b.stateTimer = p2 ? 0.56f : 0.74f;
                    }
                }
                break;
            case InkBossState::SlotRoulette: {
                moveBossToward(b.x, b.y, b.targetX, b.targetY, glideSpd, dt);
                b.stateTimer -= dt;
                b.rouletteFace = 1 + ((int)(m_physTime * 16.0f) % 6);
                if (b.stateTimer <= 0.0f) {
                    const int outcome = b.attackIndex % 3;
                    b.rouletteFace = outcome * 2 + 1 + (p2 ? 1 : 0);
                    if (outcome == 0) {
                        const int coinCnt = p2 ? 3 : 2;
                        for (int c = 0; c < coinCnt; ++c) {
                            const int slot = AllocBossBlade(b, 1);
                            InkBossBlade& bl = b.blades[slot];
                            bl = InkBossBlade{};
                            bl.active = true; bl.falling = true; bl.parryable = true; bl.kind = 1;
                            bl.x = b.x + ((c == 0) ? -24.0f : ((c == 1) ? 24.0f : 0.0f)); bl.y = b.y;
                            bl.vx = (c == 0) ? -240.0f : ((c == 1) ? 240.0f : 0.0f);
                            bl.vy = (c == 2) ? -240.0f : 190.0f;
                            bl.radius = 14.0f; bl.rallyCount = 2; bl.maxTimer = 3.2f; bl.timer = 3.2f;
                        }
                    } else if (outcome == 1) {
                        const int lCnt = p2 ? 5 : 4;
                        const float lx[5] = { b.arenaLeft + 90.0f, midX - 110.0f, midX, midX + 110.0f, b.arenaRight - 90.0f };
                        for (int c = 0; c < lCnt; ++c) {
                            InkBossHazardLine& ln = b.lines[c];
                            ln.active = true; ln.lethal = false;
                            ln.x1 = lx[c]; ln.y1 = b.floorY - 260.0f;
                            ln.x2 = lx[c] + ((c & 1) ? -140.0f : 140.0f); ln.y2 = b.floorY;
                            ln.maxTimer = 0.66f; ln.timer = 0.66f;
                        }
                    } else {
                        const float dir = (hcx >= b.x) ? 1.0f : -1.0f;
                        const int oCnt = p2 ? 4 : 3;
                        const float ys[4] = { b.floorY - 22.0f, b.floorY - 62.0f, b.floorY - 104.0f, b.floorY - 146.0f };
                        for (int c = 0; c < oCnt && m_projectiles.size() < 128; ++c) {
                            Projectile proj;
                            proj.speed = (c == 1) ? 175.0f : ((c == 3) ? 195.0f : 230.0f);
                            proj.turnRate = 0.0f; proj.life = 3.8f; proj.radius = 7.5f;
                            proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                            proj.reflected = false; proj.sprite = "ink_orb";
                            proj.x = b.x + dir * 20.0f; proj.y = ys[c];
                            proj.prevX = proj.x; proj.prevY = proj.y;
                            proj.vx = dir * proj.speed; proj.vy = 0.0f;
                            m_projectiles.push_back(proj);
                        }
                    }
                    SpawnInkBurstFx(b.x, b.y, 68.0f, { 1.0f, 0.24f, 0.72f, 1.0f });
                    m_audio.PlaySoundEffect("ink_clash", 0.90f);
                    b.state = InkBossState::Recover;
                    b.stateTimer = p2 ? 0.80f : 1.02f;
                }
                break;
            }
            case InkBossState::MagicianClap: {
                moveBossToward(b.x, b.y, b.targetX, b.targetY, glideSpd, dt);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    const float clapX = std::max(b.arenaLeft + 150.0f, std::min(b.arenaRight - 150.0f, hcx));
                    const float clapY = std::max(b.floorY - 110.0f, std::min(b.floorY - 34.0f, hcy));
                    for (int g = 0; g < 2; ++g) {
                        const int slot = AllocBossBlade(b, 9);
                        InkBossBlade& bl = b.blades[slot];
                        bl = InkBossBlade{};
                        bl.active = true; bl.falling = false; bl.kind = 9;
                        bl.originX = clapX; bl.originY = clapY;
                        const float startX = (g == 0)
                            ? std::max(b.arenaLeft + 46.0f, clapX - 220.0f)
                            : std::min(b.arenaRight - 46.0f, clapX + 220.0f);
                        bl.x = startX;
                        bl.y = clapY;
                        bl.vx = (clapX - startX) / 0.46f;
                        bl.rallyCount = (g == 0) ? 1 : 0;
                        bl.maxTimer = 0.62f; bl.timer = 0.62f;
                    }
                    m_audio.PlaySoundEffect("ink_lantern", 0.82f);
                    b.state = InkBossState::Recover;
                    b.stateTimer = p2 ? 1.35f : 1.55f;
                }
                break;
            }
            case InkBossState::JackpotFrenzy: {
                moveBossToward(b.x, b.y, b.targetX, b.targetY, glideSpd, dt);
                b.subTimer -= dt;
                if (b.subTimer <= 0.0f && b.subWaveCount > 0 && m_projectiles.size() < 128) {
                    b.subTimer = 0.12f;
                    const float ang = (float)(10 - b.subWaveCount) * (36.0f * 0.0174532925f) + m_physTime * 1.4f;
                    Projectile proj;
                    proj.speed = 185.0f; proj.turnRate = 0.0f; proj.life = 3.2f; proj.radius = 7.0f;
                    proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                    proj.reflected = false; proj.sprite = "ink_orb";
                    proj.x = b.x + std::cos(ang) * 20.0f; proj.y = b.y + std::sin(ang) * 20.0f;
                    proj.prevX = proj.x; proj.prevY = proj.y;
                    proj.vx = std::cos(ang) * proj.speed; proj.vy = std::sin(ang) * proj.speed;
                    m_projectiles.push_back(proj);
                    b.subWaveCount--;
                    m_audio.PlaySoundEffect("ink_slash", 0.52f);
                }
                if (b.subWaveCount <= 0) {
                    b.state = InkBossState::Recover;
                    b.stateTimer = 0.85f;
                }
                break;
            }
            case InkBossState::Recover:
                moveBossToward(b.x, b.y, b.x, b.hoverBaseY + std::sin(m_physTime * 2.6f) * 8.0f, 120.0f, dt);
                b.facingRight = (hcx >= b.x);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextDiceMove();
                break;
            case InkBossState::Stagger:
                b.x = std::max(b.arenaLeft + 44.0f, std::min(b.arenaRight - 44.0f, b.x + b.vx * dt));
                b.vx *= std::exp(-6.5f * dt);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) { b.vx = 0.0f; nextDiceMove(); }
                break;
            default:
                b.state = InkBossState::Idle; b.stateTimer = 0.6f;
                break;
        }
        if (heroVuln && b.state != InkBossState::Stagger && b.invulnTimer <= 0.0f) {
            if (Overlaps(b.x - 20.0f, b.y - 24.0f, b.x + 20.0f, b.y + 22.0f,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("ink_death", 1);
            }
        }
        return;
    }

    if (b.bossType == 6) {
        // Stage 24: Iron-Drake Express (11 HP, P2<=8, P3<=5 unchained skull — zero teleports + clear telegraphs!)
        const bool p2 = (b.hp <= 8);
        const bool p3 = (b.hp <= 5);
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
        auto startDrakeMove = [&](int s) {
            b.vx = 0.0f; b.vy = 0.0f;
            b.comboStep = 0; b.subWaveCount = 0; b.subTimer = 0.0f;
            if (s == 0) {
                const bool goRight = (b.x < midX);
                b.targetX = goRight ? (b.arenaRight - 64.0f) : (b.arenaLeft + 64.0f);
                b.facingRight = goRight;
                b.state = InkBossState::SteamCharge;
                b.stateTimer = p2 ? 0.56f : 0.66f;
            } else if (s == 1) {
                b.targetX = p3 ? midX : b.x;
                b.targetY = p3 ? b.hoverBaseY : b.floorY;
                b.state = InkBossState::BoilerMortar;
                b.stateTimer = 0.56f;
            } else if (s == 2) {
                const bool goRight = (b.x < midX);
                b.targetX = goRight ? (b.arenaRight - 68.0f) : (b.arenaLeft + 68.0f);
                b.facingRight = goRight;
                b.state = InkBossState::FurnaceVent;
                b.stateTimer = 0.58f;
            } else {
                b.targetX = midX;
                b.targetY = b.hoverBaseY;
                b.state = InkBossState::DrakeInferno;
                b.stateTimer = 0.65f;
                b.subWaveCount = 6;
                b.subTimer = 0.36f;
            }
        };
        auto nextDrakeMove = [&]() {
            if (p3) {
                startDrakeMove((b.attackIndex++ & 1) == 0 ? 3 : 1);
                return;
            }
            const int mod = p2 ? 3 : 2;
            const int sel = b.attackIndex % mod;
            b.attackIndex++;
            startDrakeMove(sel);
        };
        switch (b.state) {
            case InkBossState::Idle:
                b.vx = 0.0f;
                moveBossToward(b.x, b.y, b.x, p3 ? b.hoverBaseY : b.floorY, 200.0f, dt);
                b.facingRight = (hcx >= b.x);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextDrakeMove();
                break;
            case InkBossState::SteamCharge:
                if (b.comboStep == 0) {
                    b.vx = 0.0f;
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 1;
                        b.subTimer = 0.25f;
                        b.subWaveCount = 2;
                        const float dir = (b.targetX >= b.x) ? 1.0f : -1.0f;
                        b.vx = dir * (p2 ? 430.0f : 370.0f);
                        b.facingRight = (dir > 0.0f);
                        b.stateTimer = 2.6f;
                        m_audio.PlaySoundEffect("ink_boss_wave", 0.88f);
                    }
                } else {
                    b.x += b.vx * dt;
                    b.subTimer -= dt;
                    if (b.subTimer <= 0.0f && b.subWaveCount > 0 && m_projectiles.size() < 128) {
                        b.subTimer = 0.30f;
                        const float dir = (b.vx >= 0.0f) ? 1.0f : -1.0f;
                        Projectile proj;
                        proj.speed = 228.0f; proj.turnRate = 0.0f; proj.life = 2.6f; proj.radius = 7.5f;
                        proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                        proj.reflected = false; proj.sprite = "ink_orb";
                        proj.x = b.x; proj.y = b.y - 54.0f;
                        proj.prevX = proj.x; proj.prevY = proj.y;
                        proj.vx = -dir * 90.0f; proj.vy = -210.0f;
                        m_projectiles.push_back(proj);
                        b.subWaveCount--;
                    }
                    b.stateTimer -= dt;
                    const bool done = (b.vx > 0.0f && b.x >= b.targetX) || (b.vx < 0.0f && b.x <= b.targetX) || b.stateTimer <= 0.0f;
                    if (done) {
                        b.x = std::max(b.arenaLeft + 56.0f, std::min(b.arenaRight - 56.0f, b.x));
                        b.vx = 0.0f;
                        SpawnInkLandBlot(b.x, b.floorY, true);
                        b.state = InkBossState::Recover;
                        b.stateTimer = p2 ? 0.60f : 0.78f;
                    }
                }
                break;
            case InkBossState::BoilerMortar: {
                if (!p3) {
                    b.vx = 0.0f;
                    moveBossToward(b.x, b.y, b.x, b.floorY, 200.0f, dt);
                } else {
                    moveBossToward(b.x, b.y, b.targetX, b.hoverBaseY, 220.0f, dt);
                }
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    const float vxs[4] = { -220.0f, -85.0f, 85.0f, 220.0f };
                    for (int m = 0; m < 4; ++m) {
                        const int slot = AllocBossBlade(b, 7);
                        InkBossBlade& bl = b.blades[slot];
                        bl = InkBossBlade{};
                        bl.active = true; bl.falling = true; bl.kind = 7;
                        bl.x = b.x; bl.y = p3 ? b.y : (b.y - 52.0f);
                        bl.vx = vxs[m]; bl.vy = -275.0f;
                        bl.radius = 11.0f; bl.maxTimer = 3.0f; bl.timer = 3.0f;
                    }
                    if (m_projectiles.size() < 128) {
                        const float dx = hcx - b.x;
                        const float dy = hcy - (p3 ? b.y : (b.y - 40.0f));
                        const float d = std::max(1.0f, std::hypot(dx, dy));
                        Projectile proj;
                        proj.speed = 135.0f; proj.turnRate = 0.0f; proj.life = 4.0f; proj.radius = 8.0f;
                        proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                        proj.reflected = false; proj.sprite = "ink_orb";
                        proj.x = b.x; proj.y = p3 ? b.y : (b.y - 40.0f);
                        proj.prevX = proj.x; proj.prevY = proj.y;
                        proj.vx = (dx / d) * proj.speed; proj.vy = (dy / d) * proj.speed;
                        m_projectiles.push_back(proj);
                    }
                    SpawnInkBurstFx(b.x, p3 ? b.y : (b.y - 52.0f), 62.0f, { 1.0f, 0.54f, 0.16f, 1.0f });
                    m_audio.PlaySoundEffect("ink_boss_wave", 0.85f);
                    b.state = InkBossState::Recover;
                    b.stateTimer = p2 ? 0.92f : 1.15f;
                }
                break;
            }
            case InkBossState::FurnaceVent:
                if (b.comboStep == 0) {
                    b.vx = 0.0f;
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 1;
                        b.stateTimer = 1.45f;
                        const float span = b.arenaRight - b.arenaLeft;
                        for (int pi = 0; pi < 4; ++pi) {
                            InkBossPillar& pl = b.pillars[pi];
                            pl.active = true; pl.lethal = false;
                            pl.x = b.arenaLeft + 90.0f + (span - 180.0f) * ((float)pi / 3.0f);
                            pl.halfW = 20.0f; pl.floorY = b.floorY; pl.height = 240.0f;
                            pl.maxTimer = 0.68f + (float)pi * 0.14f; pl.timer = pl.maxTimer;
                        }
                        const float dir = (hcx >= b.x) ? 1.0f : -1.0f;
                        for (int k = 0; k < 3 && m_projectiles.size() < 128; ++k) {
                            Projectile proj;
                            proj.speed = 210.0f; proj.turnRate = 0.0f; proj.life = 3.0f; proj.radius = 7.0f;
                            proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                            proj.reflected = false; proj.sprite = "ink_orb";
                            proj.x = b.x + dir * 32.0f; proj.y = b.floorY - 22.0f - (float)k * 36.0f;
                            proj.prevX = proj.x; proj.prevY = proj.y;
                            proj.vx = dir * proj.speed; proj.vy = 0.0f;
                            m_projectiles.push_back(proj);
                        }
                        m_audio.PlaySoundEffect("ink_boss_wave", 0.86f);
                    }
                } else {
                    const float dx = b.targetX - b.x;
                    const float step = std::min(std::fabs(dx), 210.0f * dt);
                    const float sgn = (dx >= 0.0f) ? 1.0f : -1.0f;
                    b.x += sgn * step;
                    b.vx = (step > 0.01f) ? (sgn * 210.0f) : 0.0f;
                    b.facingRight = (dx >= 0.0f);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.vx = 0.0f;
                        b.state = InkBossState::Recover;
                        b.stateTimer = 0.72f;
                    }
                }
                break;
            case InkBossState::DrakeInferno:
                if (b.comboStep == 0) {
                    // Smooth lift-off anchor before figure-8 flight (prevents teleport on P3 transition!)
                    const float remDist = moveBossToward(b.x, b.y, midX, b.hoverBaseY, 240.0f, dt);
                    b.stateTimer -= dt;
                    if ((b.stateTimer <= 0.0f && remDist <= 16.0f) || b.stateTimer <= -1.6f) {
                        b.comboStep = 1;
                        b.stateTimer = 2.4f;
                        b.subWaveCount = 6;
                        b.subTimer = 0.36f;
                    }
                } else if (b.comboStep == 1) {
                    const float t = std::max(0.0f, 2.4f - b.stateTimer);
                    const float destX = midX + std::sin(t * 2.1f) * 200.0f;
                    const float destY = b.hoverBaseY + std::sin(t * 4.2f) * 42.0f;
                    b.facingRight = (destX >= b.x);
                    moveBossToward(b.x, b.y, destX, destY, 290.0f, dt);
                    b.subTimer -= dt;
                    if (b.subTimer <= 0.0f && b.subWaveCount > 0 && m_projectiles.size() < 128) {
                        b.subTimer = 0.36f;
                        const float dx = hcx - b.x, dy = hcy - b.y;
                        const float d = std::max(1.0f, std::hypot(dx, dy));
                        Projectile proj;
                        proj.speed = 185.0f; proj.turnRate = 0.0f; proj.life = 3.2f; proj.radius = 7.5f;
                        proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                        proj.reflected = false; proj.sprite = "ink_orb";
                        proj.x = b.x; proj.y = b.y;
                        proj.prevX = proj.x; proj.prevY = proj.y;
                        proj.vx = (dx / d) * proj.speed; proj.vy = (dy / d) * proj.speed;
                        m_projectiles.push_back(proj);
                        b.subWaveCount--;
                        m_audio.PlaySoundEffect("ink_slash", 0.65f);
                    }
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 2;
                        b.stateTimer = 0.62f;
                        b.iaiStartX = b.x;
                        b.targetY = b.y;
                        b.targetX = std::max(b.arenaLeft + 60.0f, std::min(b.arenaRight - 60.0f, hcx));
                        b.facingRight = (b.targetX >= b.x);
                    }
                } else if (b.comboStep == 2) {
                    // Explicit dive telegraph hover (arc & reticle drawn in InkEngineRenderer.cpp)
                    b.facingRight = (b.targetX >= b.x);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 3;
                        b.stateTimer = 0.85f;
                        m_audio.PlaySoundEffect("ink_dash", 0.90f);
                    }
                } else {
                    b.stateTimer -= dt;
                    const float u = std::max(0.0f, std::min(1.0f, 1.0f - b.stateTimer / 0.85f));
                    b.x = b.iaiStartX + (b.targetX - b.iaiStartX) * u;
                    const float baseY = b.targetY + (b.hoverBaseY - b.targetY) * u;
                    b.y = baseY + (b.floorY - 38.0f - baseY) * 4.0f * u * (1.0f - u);
                    if (b.stateTimer <= 0.0f) {
                        b.state = InkBossState::Recover;
                        b.stateTimer = 0.52f;
                    }
                }
                break;
            case InkBossState::Recover:
                b.vx = 0.0f;
                moveBossToward(b.x, b.y, b.x, p3 ? b.hoverBaseY : b.floorY, 200.0f, dt);
                b.facingRight = (hcx >= b.x);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextDrakeMove();
                break;
            case InkBossState::Stagger:
                b.x = std::max(b.arenaLeft + 52.0f, std::min(b.arenaRight - 52.0f, b.x + b.vx * dt));
                b.vx *= std::exp(-6.5f * dt);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) { b.vx = 0.0f; nextDrakeMove(); }
                break;
            default:
                b.state = InkBossState::Idle; b.stateTimer = 0.6f;
                break;
        }
        if (heroVuln && b.state != InkBossState::Stagger && b.invulnTimer <= 0.0f) {
            float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
            GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
            if (Overlaps(bx1 + 6.0f, by1 + 6.0f, bx2 - 6.0f, by2 - 4.0f,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("ink_death", 1);
            }
        }
        return;
    }

    if (b.bossType == 7) {
        // Stage 25: Puppetmaster Opera (12 HP, balanced 3-Act theatre — fair pogo/parry without overloaded late-phase stacking)
        const bool act2 = (b.hp <= 8);
        const bool act3 = (b.hp <= 4);
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
        const float glideSpd = act2 ? 300.0f : 265.0f;
        auto startOperaMove = [&](int s) {
            b.vx = 0.0f;
            b.vy = 0.0f;
            b.comboStep = 0;
            b.subWaveCount = 0;
            b.subTimer = 0.0f;
            if (s == 0) {
                const bool toLeft = (b.x >= midX);
                b.targetX = toLeft ? (b.arenaLeft + 74.0f) : (b.arenaRight - 74.0f);
                b.targetY = b.floorY - 110.0f;
                b.state = InkBossState::PlumeWhip;
                b.stateTimer = 0.52f;
            } else if (s == 1) {
                b.targetX = midX;
                b.targetY = b.floorY - 120.0f;
                b.state = InkBossState::MaskCarousel;
                b.stateTimer = 0.44f;
            } else if (s == 2) {
                b.targetX = midX;
                b.targetY = b.floorY - 175.0f;
                b.state = InkBossState::CurtainDrop;
                b.stateTimer = 0.52f;
            } else {
                b.targetX = midX;
                b.targetY = b.floorY - 140.0f;
                b.subWaveCount = act3 ? 2 : 1;
                b.subTimer = 0.28f;
                b.state = InkBossState::MarionetteFinale;
                b.stateTimer = 0.46f;
            }
        };
        auto nextOperaMove = [&]() {
            const int sel = b.attackIndex % 4;
            b.attackIndex++;
            startOperaMove(sel);
        };
        switch (b.state) {
            case InkBossState::Idle:
                moveBossToward(b.x, b.y, b.x, b.hoverBaseY + std::sin(m_physTime * 2.4f) * 8.0f, 120.0f, dt);
                b.facingRight = (hcx >= b.x);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextOperaMove();
                break;
            case InkBossState::PlumeWhip: {
                if (b.comboStep == 0) {
                    moveBossToward(b.x, b.y, b.targetX, b.targetY, glideSpd, dt);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        const float span = b.arenaRight - b.arenaLeft;
                        for (int c = 0; c < 4; ++c) {
                            InkBossHazardLine& ln = b.lines[c];
                            ln.active = true; ln.lethal = false;
                            ln.x1 = b.arenaLeft + 70.0f + (span - 140.0f) * ((float)c / 3.0f);
                            ln.y1 = b.floorY - 260.0f;
                            ln.x2 = b.arenaLeft + 70.0f + (span - 140.0f) * ((float)(3 - c) / 3.0f);
                            ln.y2 = b.floorY;
                            ln.maxTimer = 0.64f; ln.timer = 0.64f;
                        }
                        // 2 fanned aimed orbs (downward slope clamped)
                        for (int o = 0; o < 2 && m_projectiles.size() < 128; ++o) {
                            const float dx = hcx - b.x + (o == 0 ? -42.0f : 42.0f);
                            const float dy = std::min(hcy - b.y, 40.0f);
                            const float d = std::max(1.0f, std::hypot(dx, dy));
                            Projectile proj;
                            proj.speed = 160.0f; proj.turnRate = 0.0f; proj.life = 4.2f; proj.radius = 7.0f;
                            proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                            proj.reflected = false; proj.sprite = "ink_orb";
                            proj.x = b.x; proj.y = b.y;
                            proj.prevX = proj.x; proj.prevY = proj.y;
                            proj.vx = (dx / d) * proj.speed; proj.vy = (dy / d) * proj.speed;
                            m_projectiles.push_back(proj);
                        }
                        m_audio.PlaySoundEffect("ink_slash", 0.85f);
                        if (act3) {
                            b.comboStep = 1;
                            b.stateTimer = 0.82f;
                        } else {
                            b.state = InkBossState::Recover;
                            b.stateTimer = act2 ? 1.25f : 1.35f;
                        }
                    }
                } else {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        // Act III Wave 2: twin ground shockwaves only (after Wave 1 whips clear)
                        for (int wd = -1; wd <= 1; wd += 2) {
                            for (int wi = 0; wi < 4; ++wi) {
                                if (b.waves[wi].active) continue;
                                b.waves[wi] = InkShockwave{ true, b.x, b.floorY, (float)wd * 200.0f, 2.6f };
                                break;
                            }
                        }
                        m_audio.PlaySoundEffect("ink_boss_wave", 0.84f);
                        b.state = InkBossState::Recover;
                        b.stateTimer = 1.15f;
                    }
                }
                break;
            }
            case InkBossState::MaskCarousel: {
                if (b.comboStep == 0) {
                    moveBossToward(b.x, b.y, b.targetX, b.targetY, glideSpd, dt);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        for (int m = 0; m < 4; ++m) {
                            const int slot = AllocBossBlade(b, 8);
                            InkBossBlade& bl = b.blades[slot];
                            bl = InkBossBlade{};
                            bl.active = true; bl.falling = true; bl.kind = 8;
                            bl.parryable = (m == 1 || m == 3);
                            bl.originX = b.x; bl.originY = b.y;
                            bl.angleRad = (float)m * 1.5707963f;
                            bl.radius = 96.0f;
                            bl.vx = act3 ? 1.80f : (act2 ? 1.68f : 1.55f);
                            bl.x = b.x + std::cos(bl.angleRad) * bl.radius;
                            bl.y = b.y + std::sin(bl.angleRad) * bl.radius;
                            bl.maxTimer = 5.0f; bl.timer = 5.0f;
                        }
                        SpawnInkBurstFx(b.x, b.y, 70.0f, { 0.24f, 0.96f, 0.68f, 1.0f });
                        m_audio.PlaySoundEffect("ink_lantern", 0.86f);
                        b.comboStep = 1;
                        b.stateTimer = 2.35f;
                        b.subTimer = 0.85f;
                        b.targetX = (hcx >= midX) ? (b.arenaRight - 125.0f) : (b.arenaLeft + 125.0f);
                    }
                } else {
                    // Active stage sweep + measured orb pressure while masks stay alive
                    const float rem = moveBossToward(b.x, b.y, b.targetX, b.floorY - 120.0f, 135.0f, dt);
                    if (rem <= 6.0f) {
                        b.targetX = (b.targetX < midX) ? (b.arenaRight - 125.0f) : (b.arenaLeft + 125.0f);
                    }
                    b.facingRight = (hcx >= b.x);
                    b.subTimer -= dt;
                    if (b.subTimer <= 0.0f) {
                        b.subTimer = 1.15f;
                        const float dx = hcx - b.x;
                        const float dy = std::min(hcy - b.y, 38.0f);
                        const float baseAng = std::atan2(dy, dx);
                        if (act3) {
                            const float offs[2] = { -0.24f, 0.24f };
                            for (int k = 0; k < 2 && m_projectiles.size() < 128; ++k) {
                                const float ang = baseAng + offs[k];
                                Projectile proj;
                                proj.speed = 155.0f; proj.turnRate = 0.0f; proj.life = 4.0f; proj.radius = 7.0f;
                                proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                                proj.reflected = false; proj.sprite = "ink_orb";
                                proj.x = b.x; proj.y = b.y;
                                proj.prevX = proj.x; proj.prevY = proj.y;
                                proj.vx = std::cos(ang) * proj.speed; proj.vy = std::sin(ang) * proj.speed;
                                m_projectiles.push_back(proj);
                            }
                        } else if (m_projectiles.size() < 128) {
                            Projectile proj;
                            proj.speed = 155.0f; proj.turnRate = 0.0f; proj.life = 4.0f; proj.radius = 7.0f;
                            proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                            proj.reflected = false; proj.sprite = "ink_orb";
                            proj.x = b.x; proj.y = b.y;
                            proj.prevX = proj.x; proj.prevY = proj.y;
                            proj.vx = std::cos(baseAng) * proj.speed; proj.vy = std::sin(baseAng) * proj.speed;
                            m_projectiles.push_back(proj);
                        }
                        m_audio.PlaySoundEffect("ink_slash", 0.65f);
                    }
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.state = InkBossState::Recover;
                        b.stateTimer = act3 ? 1.30f : 1.45f;
                    }
                }
                break;
            }
            case InkBossState::CurtainDrop: {
                moveBossToward(b.x, b.y, b.targetX, b.targetY, glideSpd, dt);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    const int gapA = (b.attackIndex % 5) + 1;
                    const int gapB = (gapA + 3) % 7;
                    const int totalCols = 7;
                    int spawnedIdx = 0;
                    for (int c = 0; c < totalCols && spawnedIdx < 5; ++c) {
                        if (c == gapA || c == gapB) continue;
                        const int slot = AllocBossBlade(b, 0);
                        InkBossBlade& bl = b.blades[slot];
                        bl = InkBossBlade{};
                        bl.active = true; bl.falling = false; bl.kind = 0;
                        const bool isJade = (spawnedIdx == 1 || spawnedIdx == 3);
                        bl.parryable = isJade;
                        bl.radius = isJade ? 16.0f : 0.0f;
                        bl.rallyCount = 0;
                        bl.x = b.arenaLeft + 52.0f + (b.arenaRight - b.arenaLeft - 104.0f) * ((float)c / (float)(totalCols - 1));
                        bl.y = b.floorY - 248.0f;
                        bl.originX = bl.x; bl.originY = bl.y;
                        bl.maxTimer = act3 ? 0.72f : 0.80f; bl.timer = bl.maxTimer;
                        spawnedIdx++;
                    }
                    if (act3) {
                        // Act III only: 1 high horizontal whip to deter ceiling stalling without crowding bell pogos
                        InkBossHazardLine& ln = b.lines[0];
                        ln.active = true; ln.lethal = false;
                        ln.x1 = b.arenaLeft; ln.y1 = b.floorY - 165.0f;
                        ln.x2 = b.arenaRight; ln.y2 = b.floorY - 165.0f;
                        ln.maxTimer = 1.65f; ln.timer = 1.65f;
                    }
                    m_audio.PlaySoundEffect("ink_clash", 0.82f);
                    b.state = InkBossState::Recover;
                    b.stateTimer = act3 ? 1.50f : 1.70f;
                }
                break;
            }
            case InkBossState::MarionetteFinale: {
                if (b.comboStep <= 1) {
                    moveBossToward(b.x, b.y, b.targetX, b.targetY, glideSpd, dt);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        if (b.comboStep == 0) {
                            const float dir = (hcx >= b.x) ? 1.0f : -1.0f;
                            const float ys[3] = { b.floorY - 26.0f, b.floorY - 76.0f, b.floorY - 126.0f };
                            const float spds[3] = { 145.0f, 175.0f, 200.0f };
                            for (int c = 0; c < 3 && m_projectiles.size() < 128; ++c) {
                                Projectile proj;
                                proj.speed = spds[c];
                                proj.turnRate = 0.0f; proj.life = 4.2f; proj.radius = 7.5f;
                                proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                                proj.reflected = false; proj.sprite = "ink_orb";
                                proj.x = b.x + dir * 24.0f; proj.y = ys[c];
                                proj.prevX = proj.x; proj.prevY = proj.y;
                                proj.vx = dir * proj.speed; proj.vy = 0.0f;
                                m_projectiles.push_back(proj);
                            }
                            m_audio.PlaySoundEffect("ink_slash", 0.82f);
                            b.comboStep = 1;
                            b.stateTimer = 0.62f;
                        } else {
                            const int ringCount = act3 ? 8 : 6;
                            for (int kOrb = 0; kOrb < ringCount && m_projectiles.size() < 128; ++kOrb) {
                                const float ang = ((float)kOrb / (float)ringCount) * 6.2831853f + m_physTime;
                                Projectile proj;
                                proj.speed = 155.0f; proj.turnRate = 0.0f; proj.life = 4.2f; proj.radius = 7.5f;
                                proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                                proj.reflected = false; proj.sprite = "ink_orb";
                                proj.x = b.x + std::cos(ang) * 24.0f; proj.y = b.y + std::sin(ang) * 24.0f;
                                proj.prevX = proj.x; proj.prevY = proj.y;
                                proj.vx = std::cos(ang) * proj.speed; proj.vy = std::sin(ang) * proj.speed;
                                m_projectiles.push_back(proj);
                            }
                            SpawnInkBurstFx(b.x, b.y, 76.0f, { 0.98f, 0.80f, 0.24f, 1.0f });
                            m_audio.PlaySoundEffect("ink_boss_wave", 0.88f);
                            if (act3) {
                                b.comboStep = 2;
                                b.stateTimer = 0.64f;
                                b.iaiStartX = b.x;
                                b.targetY = b.y;
                                b.targetX = std::max(b.arenaLeft + 70.0f, std::min(b.arenaRight - 70.0f, hcx));
                                b.facingRight = (b.targetX >= b.x);
                            } else {
                                b.state = InkBossState::Recover;
                                b.stateTimer = act2 ? 1.20f : 1.25f;
                            }
                        }
                    }
                } else if (b.comboStep == 2) {
                    // Pendulum swoop telegraph hover (arc & reticle drawn in InkEngineRenderer.cpp)
                    b.facingRight = (b.targetX >= b.x);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 3;
                        b.stateTimer = 0.84f;
                        b.subWaveCount = 1;
                        m_audio.PlaySoundEffect("ink_dash", 0.88f);
                    }
                } else {
                    b.stateTimer -= dt;
                    const float u = std::max(0.0f, std::min(1.0f, 1.0f - b.stateTimer / 0.84f));
                    b.x = b.iaiStartX + (b.targetX - b.iaiStartX) * u;
                    const float baseY = b.targetY + (b.hoverBaseY - b.targetY) * u;
                    b.y = baseY + (b.floorY - 40.0f - baseY) * 4.0f * u * (1.0f - u);
                    if (u >= 0.5f && b.subWaveCount > 0) {
                        b.subWaveCount = 0;
                        const float angs[2] = { -55.0f * 0.0174532925f, -125.0f * 0.0174532925f };
                        for (int k = 0; k < 2 && m_projectiles.size() < 128; ++k) {
                            Projectile proj;
                            proj.speed = 160.0f; proj.turnRate = 0.0f; proj.life = 3.8f; proj.radius = 7.5f;
                            proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                            proj.reflected = false; proj.sprite = "ink_orb";
                            proj.x = b.x; proj.y = b.y;
                            proj.prevX = proj.x; proj.prevY = proj.y;
                            proj.vx = std::cos(angs[k]) * proj.speed; proj.vy = std::sin(angs[k]) * proj.speed;
                            m_projectiles.push_back(proj);
                        }
                        m_audio.PlaySoundEffect("ink_lantern", 0.80f);
                    }
                    if (b.stateTimer <= 0.0f) {
                        b.state = InkBossState::Recover;
                        b.stateTimer = 1.25f;
                    }
                }
                break;
            }
            case InkBossState::Recover:
                b.x = std::max(b.arenaLeft + 52.0f, std::min(b.arenaRight - 52.0f, b.x + (b.vx + std::sin(m_physTime * 1.6f) * 44.0f) * dt));
                b.vx *= std::exp(-5.0f * dt);
                moveBossToward(b.x, b.y, b.x, b.hoverBaseY + std::sin(m_physTime * 2.4f) * 8.0f, 140.0f, dt);
                b.facingRight = (hcx >= b.x);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextOperaMove();
                break;
            case InkBossState::Stagger:
                b.x = std::max(b.arenaLeft + 44.0f, std::min(b.arenaRight - 44.0f, b.x + b.vx * dt));
                b.vx *= std::exp(-6.5f * dt);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) { b.vx = 0.0f; nextOperaMove(); }
                break;
            default:
                b.state = InkBossState::Idle; b.stateTimer = 0.6f;
                break;
        }
        if (heroVuln && b.state != InkBossState::Stagger && b.invulnTimer <= 0.0f) {
            if (Overlaps(b.x - 18.0f, b.y - 24.0f, b.x + 18.0f, b.y + 22.0f,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("ink_death", 1);
            }
        }
        return;
    }

    if (b.bossType == 8) {
        // Stage 26: Bloom Lotus / 狂绽毒莲 (10 HP, right-anchored flower; P2 Thorn Floor + 3 floating lotus platforms!)
        b.x = b.spawnX;
        b.y = b.floorY;
        b.facingRight = false;

        // Smoothly trigger P2 ThornAwaken once at hp <= 5 (gives 0.90s telegraph to hop onto lotus platforms!)
        if (b.hp <= 5 && b.bossPhase == 0 && b.state != InkBossState::ThornAwaken && b.state != InkBossState::Dying) {
            for (int i = 0; i < 6; ++i) b.lines[i].active = false;
            for (int i = 0; i < 6; ++i) b.pillars[i].active = false;
            for (int i = 0; i < 10; ++i) {
                if (b.blades[i].active) {
                    SpawnInkBurstFx(b.blades[i].x, b.blades[i].y, 32.0f, { 0.96f, 0.24f, 0.56f, 0.90f });
                    b.blades[i].active = false;
                }
            }
            m_projectiles.clear();
            b.state = InkBossState::ThornAwaken;
            b.stateTimer = 0.90f;
            b.comboStep = 0;
            m_audio.PlaySoundEffect("ink_clash", 0.90f);
        }
        // P2 permanent floor thorn hazard (safe on all 3 elevated floating lotus platforms!)
        if (b.bossPhase >= 1 && heroVuln && m_hero.y2 >= b.floorY - 14.0f) {
            KillHero("ink_death", 1);
        }
        auto nextLotusMove = [&]() {
            static const int kP1Cycle[4] = { 0, 1, 2, 0 };
            static const int kP2Cycle[4] = { 3, 2, 0, 3 };
            const int sel = (b.bossPhase >= 1) ? kP2Cycle[b.attackIndex % 4] : kP1Cycle[b.attackIndex % 4];
            b.attackIndex++;
            StartInkBossMove(sel, false);
        };
        switch (b.state) {
            case InkBossState::Idle:
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextLotusMove();
                break;
            case InkBossState::ThornAwaken:
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    b.bossPhase = 1;
                    SpawnInkBurstFx((b.arenaLeft + b.arenaRight) * 0.5f, b.floorY - 12.0f, 110.0f, { 0.96f, 0.16f, 0.36f, 1.0f });
                    m_audio.PlaySoundEffect("ink_boss_wave", 0.92f);
                    b.state = InkBossState::Recover;
                    b.stateTimer = 0.75f;
                }
                break;
            case InkBossState::LotusLunge: {
                const float restX = b.x - 16.0f;
                const float reachX = b.arenaLeft + 56.0f;
                if (b.comboStep == 0) {
                    b.iaiStartX = restX;
                    b.iaiTargetX = restX;
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 1;
                        b.stateTimer = 0.36f;
                        m_audio.PlaySoundEffect("ink_dash", 0.90f);
                    }
                } else if (b.comboStep == 1) {
                    b.stateTimer -= dt;
                    const float u = std::max(0.0f, std::min(1.0f, 1.0f - b.stateTimer / 0.36f));
                    b.iaiTargetX = restX + (reachX - restX) * (1.0f - (1.0f - u) * (1.0f - u));
                    if (heroVuln && Overlaps(b.iaiTargetX - 24.0f, b.targetY - 20.0f, b.x - 16.0f, b.targetY + 20.0f,
                                             m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                        KillHero("ink_death", 1);
                    }
                    if (b.stateTimer <= 0.0f) { b.comboStep = 2; b.stateTimer = 0.30f; }
                } else if (b.comboStep == 2) {
                    b.iaiTargetX = reachX;
                    b.stateTimer -= dt;
                    if (heroVuln && Overlaps(b.iaiTargetX - 24.0f, b.targetY - 20.0f, b.x - 16.0f, b.targetY + 20.0f,
                                             m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                        KillHero("ink_death", 1);
                    }
                    if (b.stateTimer <= 0.0f) { b.comboStep = 3; b.stateTimer = 0.34f; }
                } else {
                    b.stateTimer -= dt;
                    const float u = std::max(0.0f, std::min(1.0f, 1.0f - b.stateTimer / 0.34f));
                    b.iaiTargetX = reachX + (restX - reachX) * u;
                    if (b.stateTimer <= 0.0f) {
                        b.iaiTargetX = restX;
                        b.state = InkBossState::Recover;
                        b.stateTimer = 1.15f;
                    }
                }
                break;
            }
            case InkBossState::SeedBarrage:
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    const float xs[3] = { b.arenaLeft + 100.0f, b.arenaLeft + 260.0f, b.arenaLeft + 420.0f };
                    const int cyanIdx = b.attackIndex % 3;
                    for (int seedIdx = 0; seedIdx < 3; ++seedIdx) {
                        const int slot = AllocBossBlade(b, 10);
                        InkBossBlade& bl = b.blades[slot];
                        bl = InkBossBlade{};
                        bl.active = true; bl.falling = false; bl.kind = 10;
                        bl.parryable = true;
                        bl.rallyCount = (seedIdx == cyanIdx) ? 1 : 0;
                        // Launch arc from Lotus crown (vx, vy) to overhead target (originX, originY)
                        bl.vx = b.x - 10.0f;
                        bl.vy = b.floorY - 115.0f;
                        bl.originX = xs[seedIdx];
                        bl.originY = b.floorY - 235.0f;
                        bl.x = bl.vx;
                        bl.y = bl.vy;
                        bl.maxTimer = 0.50f; bl.timer = 0.50f;
                    }
                    SpawnInkBurstFx(b.x - 10.0f, b.floorY - 115.0f, 64.0f, { 0.18f, 0.96f, 0.52f, 1.0f });
                    m_audio.PlaySoundEffect("ink_lantern", 0.88f);
                    b.state = InkBossState::Recover;
                    b.stateTimer = 1.45f;
                }
                break;
            case InkBossState::PetalBoomerang:
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    const int slot = AllocBossBlade(b, 11);
                    InkBossBlade& bl = b.blades[slot];
                    bl = InkBossBlade{};
                    bl.active = true; bl.falling = true; bl.kind = 11;
                    bl.parryable = true;
                    bl.rallyCount = 0;
                    bl.x = b.x - 36.0f;
                    bl.y = b.floorY - 128.0f;
                    bl.originX = bl.x;
                    bl.originY = bl.y;
                    bl.vx = -250.0f;
                    bl.maxTimer = 6.5f; bl.timer = 6.5f;
                    SpawnInkBurstFx(bl.x, bl.y, 44.0f, { 1.0f, 0.24f, 0.56f, 0.96f });
                    m_audio.PlaySoundEffect("ink_slash", 0.88f);
                    b.state = InkBossState::Recover;
                    b.stateTimer = 1.35f;
                }
                break;
            case InkBossState::VineRumble:
                if (b.comboStep == 0) {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        const float platX[3] = { b.arenaLeft + 100.0f, b.arenaLeft + 260.0f, b.arenaLeft + 420.0f };
                        const int safeIdx = b.attackIndex % 3;
                        for (int pi = 0; pi < 3; ++pi) {
                            if (pi == safeIdx) continue;
                            for (int vi = 0; vi < 6; ++vi) {
                                if (b.pillars[vi].active) continue;
                                InkBossPillar& pl = b.pillars[vi];
                                pl.active = true; pl.lethal = false;
                                pl.x = platX[pi]; pl.halfW = 36.0f;
                                pl.floorY = b.floorY; pl.height = 175.0f;
                                pl.maxTimer = 0.88f; pl.timer = 0.88f;
                                break;
                            }
                        }
                        m_audio.PlaySoundEffect("ink_boss_wave", 0.78f);
                        b.comboStep = 1;
                        b.stateTimer = 0.75f;
                    }
                } else {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        const float ys[2] = { b.floorY - 126.0f, b.floorY - 168.0f };
                        for (int oi = 0; oi < 2; ++oi) {
                            const int slot = AllocBossBlade(b, 12);
                            InkBossBlade& bl = b.blades[slot];
                            bl = InkBossBlade{};
                            bl.active = true; bl.falling = true; bl.kind = 12;
                            bl.parryable = (oi == 1);
                            bl.rallyCount = oi;
                            bl.x = b.x - 40.0f;
                            bl.y = ys[oi];
                            bl.originX = bl.x;
                            bl.originY = bl.y;
                            bl.vx = -150.0f - (float)oi * 22.0f;
                            bl.maxTimer = 5.6f; bl.timer = 5.6f;
                        }
                        SpawnInkBurstFx(b.x - 36.0f, b.floorY - 140.0f, 48.0f, { 0.14f, 0.96f, 1.0f, 0.90f });
                        m_audio.PlaySoundEffect("ink_lantern", 0.80f);
                        b.state = InkBossState::Recover;
                        b.stateTimer = 1.35f;
                    }
                }
                break;
            case InkBossState::Recover:
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextLotusMove();
                break;
            case InkBossState::Stagger:
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextLotusMove();
                break;
            default:
                b.state = InkBossState::Idle; b.stateTimer = 0.6f;
                break;
        }
        if (heroVuln && b.state != InkBossState::Stagger && b.invulnTimer <= 0.0f) {
            float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
            GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
            if (Overlaps(bx1 + 6.0f, by1 + 6.0f, bx2 - 6.0f, by2 - 4.0f,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("ink_death", 1);
            }
        }
        return;
    }

    if (b.bossType == 9) {
        // Stage 27: Abyssal Galleon / 沧溟妖舰 (13 HP, P1 Ship, P2 JawLaser+Bouncing Shells, P3 Cyber-Medusa Siren!)
        const bool p2 = (b.hp <= 8 && b.hp > 4);
        const bool p3 = (b.hp <= 4);
        if (p3 && b.bossPhase == 0) {
            b.bossPhase = 1;
            for (int i = 0; i < 6; ++i) b.lines[i].active = false;
            for (int i = 0; i < 10; ++i) {
                if (b.blades[i].active) {
                    SpawnInkBurstFx(b.blades[i].x, b.blades[i].y, 34.0f, { 0.72f, 0.30f, 1.0f, 0.90f });
                    b.blades[i].active = false;
                }
            }
            SpawnInkBurstFx(b.x, b.y - 60.0f, 118.0f, { 0.72f, 0.30f, 1.0f, 1.0f });
            m_audio.PlaySoundEffect("ink_boss_wave", 0.94f);
            b.targetX = b.arenaRight - 165.0f;
            b.targetY = b.hoverBaseY;
            b.state = InkBossState::MedusaGaze;
            b.stateTimer = 0.84f;
            b.comboStep = 0;
        }
        b.facingRight = false;
        auto nextGalleonMove = [&]() {
            static const int kP1Cycle[2] = { 0, 1 };
            static const int kP2Cycle[3] = { 2, 0, 1 };
            static const int kP3Cycle[2] = { 3, 4 };
            const int sel = p3 ? kP3Cycle[b.attackIndex % 2]
                          : (p2 ? kP2Cycle[b.attackIndex % 3] : kP1Cycle[b.attackIndex % 2]);
            b.attackIndex++;
            StartInkBossMove(sel, false);
        };
        switch (b.state) {
            case InkBossState::Idle:
                moveBossToward(b.x, b.y, p3 ? (b.arenaRight - 165.0f) : b.spawnX,
                               p3 ? (b.hoverBaseY + std::sin(m_physTime * 2.4f) * 8.0f) : b.floorY, 180.0f, dt);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextGalleonMove();
                break;
            case InkBossState::CannonSalvo:
                moveBossToward(b.x, b.y, b.spawnX, b.floorY, 140.0f, dt);
                if (b.comboStep == 0) {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 1;
                        b.subWaveCount = p2 ? 4 : 3;
                        b.subTimer = 0.0f;
                    }
                } else {
                    b.subTimer -= dt;
                    if (b.subTimer <= 0.0f && b.subWaveCount > 0) {
                        const int totalCnt = p2 ? 4 : 3;
                        const int shotIdx = totalCnt - b.subWaveCount;
                        const int slot = AllocBossBlade(b, 13);
                        InkBossBlade& bl = b.blades[slot];
                        bl = InkBossBlade{};
                        bl.active = true; bl.falling = true; bl.kind = 13;
                        bl.parryable = (p2 && ((b.attackIndex % 2) == 0) && (b.subWaveCount == 1));
                        bl.rallyCount = p2 ? 1 : 0;
                        bl.x = b.x - 62.0f;
                        bl.y = b.floorY - 68.0f;
                        bl.originX = bl.x; bl.originY = bl.y;
                        bl.vx = -215.0f - (float)shotIdx * 46.0f;
                        bl.vy = -240.0f - (float)shotIdx * 18.0f;
                        bl.maxTimer = 4.6f; bl.timer = 4.6f;
                        SpawnInkBurstFx(bl.x, bl.y, 40.0f, bl.parryable ? Color4{ 0.14f, 0.96f, 1.0f, 1.0f } : Color4{ 1.0f, 0.48f, 0.16f, 1.0f });
                        m_audio.PlaySoundEffect("ink_boss_wave", 0.80f);
                        b.subWaveCount--;
                        b.subTimer = 0.22f;
                    }
                    if (b.subWaveCount <= 0) {
                        b.state = InkBossState::Recover;
                        b.stateTimer = p2 ? 0.95f : 1.05f;
                    }
                }
                break;
            case InkBossState::SharkSkim:
                moveBossToward(b.x, b.y, b.spawnX, b.floorY, 140.0f, dt);
                if (b.comboStep == 0) {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 1;
                        b.subWaveCount = 3;
                        b.subTimer = 0.0f;
                    }
                } else if (b.comboStep == 1) {
                    b.subTimer -= dt;
                    if (b.subTimer <= 0.0f && b.subWaveCount > 0) {
                        const int fishIdx = 3 - b.subWaveCount;
                        static const float kFishOff[3] = { 34.0f, 76.0f, 42.0f };
                        const int slot = AllocBossBlade(b, 14);
                        InkBossBlade& bl = b.blades[slot];
                        bl = InkBossBlade{};
                        bl.active = true; bl.falling = false; bl.kind = 14;
                        bl.parryable = (fishIdx == 1); // ONLY mid-high cyan-crested fish is pogoable!
                        bl.rallyCount = 0;
                        bl.originX = b.x - 66.0f;
                        bl.originY = b.floorY - kFishOff[fishIdx];
                        bl.x = bl.originX;
                        bl.y = b.floorY - 6.0f;
                        bl.vx = -225.0f;
                        bl.maxTimer = 4.6f; bl.timer = 4.6f;
                        SpawnInkBurstFx(bl.x, b.floorY - 6.0f, 34.0f, bl.parryable ? Color4{ 0.14f, 0.96f, 1.0f, 0.94f } : Color4{ 1.0f, 0.24f, 0.36f, 0.90f });
                        m_audio.PlaySoundEffect("ink_lantern", 0.72f);
                        b.subWaveCount--;
                        b.subTimer = 0.34f;
                    }
                    if (b.subWaveCount <= 0) {
                        b.comboStep = 2;
                        b.stateTimer = 0.55f;
                    }
                } else {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        const int slot = AllocBossBlade(b, 14);
                        InkBossBlade& bl = b.blades[slot];
                        bl = InkBossBlade{};
                        bl.active = true; bl.falling = false; bl.kind = 14;
                        bl.parryable = true;
                        bl.rallyCount = 1;
                        bl.originX = b.x - 64.0f;
                        bl.originY = b.floorY - 16.0f;
                        bl.x = bl.originX;
                        bl.y = bl.originY;
                        bl.vx = -335.0f;
                        bl.maxTimer = 4.8f; bl.timer = 4.8f;
                        m_audio.PlaySoundEffect("ink_clash", 0.76f);
                        b.state = InkBossState::Recover;
                        b.stateTimer = p2 ? 0.95f : 1.05f;
                    }
                }
                break;
            case InkBossState::JawLaser:
                moveBossToward(b.x, b.y, b.spawnX, b.floorY, 140.0f, dt);
                if (b.comboStep == 0) {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        InkBossHazardLine& ln = b.lines[0];
                        ln.active = true; ln.lethal = false;
                        ln.x1 = b.x - 42.0f; ln.y1 = b.targetY;
                        ln.x2 = b.arenaLeft; ln.y2 = b.targetY;
                        ln.maxTimer = 0.82f; ln.timer = 0.82f;
                        m_audio.PlaySoundEffect("ink_slash", 0.72f);
                        b.comboStep = 1;
                        b.stateTimer = 1.62f;
                        b.subTimer = 0.72f;
                        b.subWaveCount = 1;
                    }
                } else {
                    b.subTimer -= dt;
                    if (b.subWaveCount > 0 && b.subTimer <= 0.0f) {
                        b.subWaveCount = 0;
                        const int slot = AllocBossBlade(b, 13);
                        InkBossBlade& bl = b.blades[slot];
                        bl = InkBossBlade{};
                        bl.active = true; bl.falling = true; bl.kind = 13;
                        bl.parryable = false;
                        bl.rallyCount = 1;
                        bl.x = b.x - 62.0f;
                        bl.y = b.floorY - 68.0f;
                        bl.originX = bl.x; bl.originY = bl.y;
                        bl.vx = -295.0f;
                        bl.vy = -255.0f;
                        bl.maxTimer = 4.6f; bl.timer = 4.6f;
                        SpawnInkBurstFx(bl.x, bl.y, 40.0f, { 1.0f, 0.34f, 0.16f, 1.0f });
                        m_audio.PlaySoundEffect("ink_boss_wave", 0.78f);
                    }
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.state = InkBossState::Recover;
                        b.stateTimer = 0.95f;
                    }
                }
                break;
            case InkBossState::MedusaGaze:
                moveBossToward(b.x, b.y, b.targetX, b.targetY, 210.0f, dt);
                if (b.comboStep == 0) {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        const int slot = AllocBossBlade(b, 15);
                        InkBossBlade& bl = b.blades[slot];
                        bl = InkBossBlade{};
                        bl.active = true; bl.falling = true; bl.kind = 15;
                        bl.parryable = false;
                        bl.rallyCount = 0;
                        bl.originX = b.x; bl.originY = b.y;
                        bl.x = b.x; bl.y = b.y;
                        bl.radius = 24.0f;
                        bl.vx = 245.0f;
                        bl.maxTimer = 3.6f; bl.timer = 3.6f;
                        SpawnInkBurstFx(b.x, b.y, 76.0f, { 0.72f, 0.30f, 1.0f, 1.0f });
                        m_audio.PlaySoundEffect("ink_boss_wave", 0.92f);
                        b.comboStep = 1;
                        b.stateTimer = 1.05f;
                    }
                } else {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        const int slot = AllocBossBlade(b, 15);
                        InkBossBlade& bl = b.blades[slot];
                        bl = InkBossBlade{};
                        bl.active = true; bl.falling = true; bl.kind = 15;
                        bl.parryable = false;
                        bl.rallyCount = 0;
                        bl.originX = b.x; bl.originY = b.y;
                        bl.x = b.x; bl.y = b.y;
                        bl.radius = 24.0f;
                        bl.vx = 260.0f;
                        bl.maxTimer = 3.6f; bl.timer = 3.6f;
                        SpawnInkBurstFx(b.x, b.y, 72.0f, { 0.14f, 0.96f, 1.0f, 1.0f });
                        m_audio.PlaySoundEffect("ink_boss_wave", 0.88f);
                        b.state = InkBossState::Recover;
                        b.stateTimer = 0.90f;
                    }
                }
                break;
            case InkBossState::EelSwarm:
                moveBossToward(b.x, b.y, b.targetX, b.targetY + std::sin(m_physTime * 2.4f) * 8.0f, 190.0f, dt);
                if (b.comboStep == 0) {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 1;
                        b.subWaveCount = 4;
                        b.subTimer = 0.0f;
                    }
                } else {
                    b.subTimer -= dt;
                    if (b.subTimer <= 0.0f && b.subWaveCount > 0) {
                        const int ei = 4 - b.subWaveCount;
                        static const float kEelOff[4] = { 42.0f, 102.0f, 162.0f, 72.0f };
                        const int slot = AllocBossBlade(b, 16);
                        InkBossBlade& bl = b.blades[slot];
                        bl = InkBossBlade{};
                        bl.active = true; bl.falling = true; bl.kind = 16;
                        bl.parryable = (ei == 2 && (b.attackIndex % 2) == 0);
                        bl.x = b.x - 30.0f;
                        bl.y = b.floorY - kEelOff[ei];
                        bl.originX = bl.x; bl.originY = bl.y;
                        bl.angleRad = (float)ei * 1.4f;
                        bl.vx = -220.0f - (float)ei * 12.0f;
                        bl.maxTimer = 4.8f; bl.timer = 4.8f;
                        SpawnInkBurstFx(bl.x, bl.y, 32.0f, bl.parryable ? Color4{ 0.14f, 0.96f, 1.0f, 0.92f } : Color4{ 0.72f, 0.30f, 1.0f, 0.90f });
                        m_audio.PlaySoundEffect("ink_slash", 0.78f);
                        b.subWaveCount--;
                        b.subTimer = 0.18f;
                    }
                    if (b.subWaveCount <= 0) {
                        b.state = InkBossState::Recover;
                        b.stateTimer = 0.90f;
                    }
                }
                break;
            case InkBossState::Recover:
                moveBossToward(b.x, b.y, p3 ? (b.arenaRight - 165.0f) : b.spawnX,
                               p3 ? (b.hoverBaseY + std::sin(m_physTime * 2.4f) * 8.0f) : b.floorY, 175.0f, dt);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextGalleonMove();
                break;
            case InkBossState::Stagger:
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextGalleonMove();
                break;
            default:
                b.state = InkBossState::Idle; b.stateTimer = 0.6f;
                break;
        }
        if (heroVuln && b.state != InkBossState::Stagger && b.invulnTimer <= 0.0f) {
            float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
            GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
            if (Overlaps(bx1 + 6.0f, by1 + 6.0f, bx2 - 6.0f, by2 - 4.0f,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("ink_death", 1);
            }
        }
        return;
    }

    if (b.bossType == 10) {
        // Stage 28: Concert Twins / 双煞 (12 HP = 6 Red Ground Striker 赤刃 + 6 Cyan Aerial Diver 青鸢)
        // Unified Beat Conductor: ZERO random overlaps, animation always precedes hitbox, zero jitter!
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
        const float leftFloorX = b.arenaLeft + 92.0f;
        const float rightFloorX = b.arenaRight - 92.0f;
        const float hoverY = b.floorY - 154.0f;
        const float recoverHoverY = b.floorY - 78.0f;
        const bool aAlive = (b.mainHp > 0);
        const bool bAlive = (b.twinActive && b.twinHp > 0);

        auto pushAfterA = [&]() {
            for (int k = 2; k > 0; --k) { b.afterX[k] = b.afterX[k - 1]; b.afterY[k] = b.afterY[k - 1]; b.afterAlpha[k] = b.afterAlpha[k - 1]; }
            b.afterX[0] = b.x; b.afterY[0] = b.y; b.afterAlpha[0] = 0.72f;
        };
        auto pushAfterB = [&]() {
            for (int k = 2; k > 0; --k) { b.twinAfterX[k] = b.twinAfterX[k - 1]; b.twinAfterY[k] = b.twinAfterY[k - 1]; b.twinAfterAlpha[k] = b.twinAfterAlpha[k - 1]; }
            b.twinAfterX[0] = b.twinX; b.twinAfterY[0] = b.twinY; b.twinAfterAlpha[0] = 0.72f;
        };
        auto setLine = [&](int slot, float x1, float y1, float x2, float y2, float dur) {
            InkBossHazardLine& ln = b.lines[slot];
            ln.active = true; ln.lethal = false;
            ln.x1 = x1; ln.y1 = y1; ln.x2 = x2; ln.y2 = y2;
            ln.maxTimer = dur; ln.timer = dur;
        };
        auto spawnFeather = [&](float sx, float sy, bool parryable) {
            const int bi = AllocBossBlade(b, 17);
            InkBossBlade& bl = b.blades[bi];
            bl = InkBossBlade{};
            bl.active = true; bl.falling = false; bl.parryable = parryable; bl.reflected = false;
            bl.kind = 17; bl.rallyCount = parryable ? 1 : 0;
            bl.x = sx; bl.y = sy; bl.originX = sx; bl.originY = sy;
            bl.angleRad = std::atan2(hcy - sy, hcx - sx);
            bl.radius = 12.0f; bl.maxTimer = 0.46f; bl.timer = 0.46f;
            SpawnInkBurstFx(sx, sy, 32.0f, parryable ? Color4{ 0.18f, 0.96f, 1.0f, 0.95f } : Color4{ 1.0f, 0.24f, 0.36f, 0.90f });
            m_audio.PlaySoundEffect("ink_lantern", 0.72f);
        };
        auto spawnParryCrescent = [&](float sx, float dirSign, float spd) {
            const int bi = AllocBossBlade(b, 3);
            InkBossBlade& bl = b.blades[bi];
            bl = InkBossBlade{};
            bl.active = true; bl.falling = true; bl.parryable = true; bl.reflected = false;
            bl.kind = 3; bl.rallyCount = 0;
            bl.x = sx + dirSign * 20.0f; bl.y = b.floorY - 6.0f;
            bl.vx = dirSign * spd; bl.vy = 0.0f;
            bl.radius = 16.0f; bl.maxTimer = 2.8f; bl.timer = 2.8f;
            SpawnInkBurstFx(bl.x, bl.y - 20.0f, 44.0f, { 0.18f, 0.96f, 1.0f, 0.95f });
            m_audio.PlaySoundEffect("ink_slash", 0.84f);
        };
        auto nextTwinMove = [&]() {
            const int idx = b.attackIndex++;
            StartInkBossMove(idx, false);
        };

        switch (b.state) {
            case InkBossState::Idle:
                b.mainLethal = false; b.twinLethal = false;
                if (aAlive) { b.facingRight = (hcx >= b.x); b.y = b.floorY; }
                if (bAlive) {
                    b.twinFacingRight = (hcx >= b.twinX);
                    b.twinY = hoverY + std::sin(m_physTime * 3.0f) * 7.0f;
                }
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextTwinMove();
                break;

            case InkBossState::TwinScissor: {
                // DUET 1: Ground Horizontal Sweep (赤刃) + 0.26s Staggered Diagonal Dive (青鸢)
                if (b.comboStep == 0) {
                    const bool aOnRight = (hcx < midX);
                    b.iaiStartX = aOnRight ? rightFloorX : leftFloorX;
                    b.iaiTargetX = aOnRight ? leftFloorX : rightFloorX;
                    b.twinStartX = aOnRight ? (b.arenaLeft + 108.0f) : (b.arenaRight - 108.0f);
                    b.twinStartY = hoverY;
                    moveBossToward(b.x, b.y, b.iaiStartX, b.floorY, 540.0f, dt);
                    moveBossToward(b.twinX, b.twinY, b.twinStartX, b.twinStartY, 520.0f, dt);
                    b.facingRight = (b.iaiTargetX > b.x);
                    b.twinFacingRight = (hcx >= b.twinX);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f || (std::fabs(b.x - b.iaiStartX) < 6.0f && std::hypot(b.twinX - b.twinStartX, b.twinY - b.twinStartY) < 8.0f)) {
                        b.x = b.iaiStartX; b.y = b.floorY;
                        b.twinX = b.twinStartX; b.twinY = b.twinStartY;
                        b.facingRight = (b.iaiTargetX > b.x);
                        b.comboStep = 1;
                        b.stateTimer = 0.60f;
                        b.subTimer = 0.0f;
                        setLine(0, b.x, b.floorY - 18.0f, b.iaiTargetX, b.floorY - 18.0f, 0.62f);
                        m_audio.PlaySoundEffect("ink_lantern", 0.72f);
                    }
                } else if (b.comboStep == 1) {
                    b.subTimer += dt;
                    // Staggered cyan sightline locks 0.18s into telegraph so player reads both lanes cleanly!
                    if (b.subTimer >= 0.18f && !b.lines[1].active) {
                        b.twinTargetX = std::max(b.arenaLeft + 62.0f, std::min(b.arenaRight - 62.0f, hcx));
                        b.twinTargetY = b.floorY - 18.0f;
                        b.twinFacingRight = (b.twinTargetX >= b.twinX);
                        setLine(1, b.twinX, b.twinY, b.twinTargetX, b.twinTargetY, 0.66f);
                        m_audio.PlaySoundEffect("ink_clash", 0.56f);
                    }
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 2;
                        b.subTimer = 0.0f;
                        b.twinBeatPhase = 0; // bit 1 = A done, bit 2 = B launched, bit 4 = B done
                        b.mainLethal = true;
                        b.twinLethal = false;
                        b.lines[0].active = false;
                        m_audio.PlaySoundEffect("ink_dash", 0.92f);
                    }
                } else {
                    b.subTimer += dt;
                    // Body A horizontal floor sweep (pogoable!)
                    if ((b.twinBeatPhase & 1) == 0) {
                        const float dirA = (b.iaiTargetX >= b.x) ? 1.0f : -1.0f;
                        b.x += dirA * 560.0f * dt;
                        if (((int)(b.subTimer * 35.0f)) != ((int)((b.subTimer - dt) * 35.0f))) pushAfterA();
                        if ((dirA > 0.0f && b.x >= b.iaiTargetX) || (dirA < 0.0f && b.x <= b.iaiTargetX)) {
                            b.x = b.iaiTargetX;
                            b.mainLethal = false;
                            b.twinBeatPhase |= 1;
                            SpawnInkBurstFx(b.x, b.y - 20.0f, 38.0f, { 1.0f, 0.24f, 0.34f, 0.90f });
                        }
                    }
                    // Body B staggered diagonal dive (fires 0.26s after A!)
                    if (b.subTimer >= 0.26f && (b.twinBeatPhase & 2) == 0) {
                        b.twinBeatPhase |= 2;
                        b.twinLethal = true;
                        b.lines[1].active = false;
                        const float dx = b.twinTargetX - b.twinX, dy = b.twinTargetY - b.twinY;
                        const float d = std::max(1.0f, std::hypot(dx, dy));
                        b.twinVx = (dx / d) * 600.0f;
                        b.twinVy = (dy / d) * 600.0f;
                        m_audio.PlaySoundEffect("ink_slash", 0.88f);
                    }
                    if ((b.twinBeatPhase & 2) != 0 && (b.twinBeatPhase & 4) == 0) {
                        b.twinX += b.twinVx * dt;
                        b.twinY += b.twinVy * dt;
                        if (((int)(b.subTimer * 35.0f)) != ((int)((b.subTimer - dt) * 35.0f))) pushAfterB();
                        if (b.twinY >= b.twinTargetY || std::hypot(b.twinTargetX - b.twinX, b.twinTargetY - b.twinY) < 18.0f) {
                            b.twinX = std::max(b.arenaLeft + 52.0f, std::min(b.arenaRight - 52.0f, b.twinX));
                            b.twinY = b.floorY - 22.0f;
                            b.twinVx = 0.0f; b.twinVy = 0.0f;
                            b.twinLethal = false;
                            b.twinBeatPhase |= 4;
                            SpawnInkBurstFx(b.twinX, b.twinY, 44.0f, { 0.18f, 0.96f, 1.0f, 0.95f });
                            m_audio.PlaySoundEffect("ink_clash", 0.65f);
                        }
                    }
                    if ((b.twinBeatPhase & 5) == 5 || b.subTimer > 1.7f) {
                        b.mainLethal = false; b.twinLethal = false;
                        b.lines[0].active = false; b.lines[1].active = false;
                        b.state = InkBossState::Recover;
                        b.stateTimer = 0.80f;
                    }
                }
                break;
            }

            case InkBossState::TwinPincer: {
                // DUET 2: Converging Dual-Lane Pincer (赤刃 low floor + 青鸢 mid-air -> gold center clash recoil!)
                const float midAirY = b.floorY - 78.0f;
                if (b.comboStep == 0) {
                    const bool aLeft = ((b.attackIndex & 1) == 0);
                    b.iaiStartX = aLeft ? leftFloorX : rightFloorX;
                    b.twinStartX = aLeft ? rightFloorX : leftFloorX;
                    moveBossToward(b.x, b.y, b.iaiStartX, b.floorY, 540.0f, dt);
                    moveBossToward(b.twinX, b.twinY, b.twinStartX, midAirY, 540.0f, dt);
                    b.facingRight = (midX >= b.x);
                    b.twinFacingRight = (midX >= b.twinX);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f || (std::fabs(b.x - b.iaiStartX) < 6.0f && std::hypot(b.twinX - b.twinStartX, b.twinY - midAirY) < 8.0f)) {
                        b.x = b.iaiStartX; b.y = b.floorY;
                        b.twinX = b.twinStartX; b.twinY = midAirY;
                        b.facingRight = (midX >= b.x);
                        b.twinFacingRight = (midX >= b.twinX);
                        b.comboStep = 1;
                        b.stateTimer = 0.62f;
                        setLine(0, b.x, b.floorY - 18.0f, midX, b.floorY - 18.0f, 0.64f);
                        setLine(1, b.twinX, midAirY, midX, midAirY, 0.64f);
                        m_audio.PlaySoundEffect("ink_lantern", 0.78f);
                    }
                } else if (b.comboStep == 1) {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 2;
                        b.subTimer = 0.0f;
                        b.mainLethal = true;
                        b.twinLethal = true;
                        b.lines[0].active = false; b.lines[1].active = false;
                        m_audio.PlaySoundEffect("ink_dash", 0.94f);
                    }
                } else if (b.comboStep == 2) {
                    b.subTimer += dt;
                    const float dirA = (midX >= b.iaiStartX) ? 1.0f : -1.0f;
                    const float dirB = -dirA;
                    b.x += dirA * 510.0f * dt;
                    b.twinX += dirB * 510.0f * dt;
                    if (((int)(b.subTimer * 35.0f)) != ((int)((b.subTimer - dt) * 35.0f))) { pushAfterA(); pushAfterB(); }
                    const bool reachedA = (dirA > 0.0f ? (b.x >= midX - 10.0f) : (b.x <= midX + 10.0f));
                    const bool reachedB = (dirB > 0.0f ? (b.twinX >= midX - 10.0f) : (b.twinX <= midX + 10.0f));
                    if ((reachedA && reachedB) || b.subTimer > 0.95f) {
                        b.mainLethal = false; b.twinLethal = false;
                        SpawnInkBurstFx(midX, b.floorY - 48.0f, 76.0f, { 1.0f, 0.86f, 0.36f, 1.0f });
                        m_audio.PlaySoundEffect("ink_clash", 0.92f);
                        b.iaiTargetX = midX - dirA * 115.0f;
                        b.twinTargetX = midX - dirB * 115.0f;
                        b.comboStep = 3;
                        b.stateTimer = 0.28f;
                    }
                } else {
                    moveBossToward(b.x, b.y, b.iaiTargetX, b.floorY, 420.0f, dt);
                    moveBossToward(b.twinX, b.twinY, b.twinTargetX, b.floorY - 96.0f, 420.0f, dt);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.state = InkBossState::Recover;
                        b.stateTimer = 0.82f;
                    }
                }
                break;
            }

            case InkBossState::TwinPlungeWave: {
                // DUET 3: 青鸢 Vertical Plunge Slam (low shockwaves) + 0.30s later 赤刃 Parryable Crescent Blade!
                if (b.comboStep == 0) {
                    const float targetAX = (hcx < midX) ? rightFloorX : leftFloorX;
                    const float targetBX = std::max(b.arenaLeft + 88.0f, std::min(b.arenaRight - 88.0f, hcx));
                    moveBossToward(b.x, b.y, targetAX, b.floorY, 520.0f, dt);
                    moveBossToward(b.twinX, b.twinY, targetBX, b.floorY - 162.0f, 540.0f, dt);
                    b.facingRight = (hcx >= b.x);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.y = b.floorY;
                        b.twinTargetX = std::max(b.arenaLeft + 74.0f, std::min(b.arenaRight - 74.0f, b.twinX));
                        b.twinTargetY = b.floorY - 18.0f;
                        b.facingRight = (hcx >= b.x);
                        b.comboStep = 1;
                        b.stateTimer = 0.60f;
                        setLine(1, b.twinX, b.twinY, b.twinX, b.floorY, 0.62f);
                        m_audio.PlaySoundEffect("ink_lantern", 0.74f);
                    }
                } else if (b.comboStep == 1) {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 2;
                        b.subTimer = 0.0f;
                        b.twinBeatPhase = 0;
                        b.twinLethal = true;
                        b.lines[1].active = false;
                        m_audio.PlaySoundEffect("ink_dash", 0.86f);
                    }
                } else {
                    b.subTimer += dt;
                    if ((b.twinBeatPhase & 1) == 0) {
                        b.twinY += 640.0f * dt;
                        if (((int)(b.subTimer * 35.0f)) != ((int)((b.subTimer - dt) * 35.0f))) pushAfterB();
                        if (b.twinY >= b.floorY - 18.0f) {
                            b.twinY = b.floorY - 18.0f;
                            b.twinLethal = false;
                            b.twinBeatPhase |= 1;
                            SpawnInkBurstFx(b.twinX, b.floorY - 10.0f, 56.0f, { 0.18f, 0.96f, 1.0f, 1.0f });
                            m_audio.PlaySoundEffect("ink_boss_wave", 0.78f);
                            // Spawn 2 clean low floor ripples
                            for (int side = 0; side < 2; ++side) {
                                InkShockwave& sw = b.waves[side];
                                sw.active = true; sw.x = b.twinX + (side == 0 ? -16.0f : 16.0f); sw.y = b.floorY;
                                sw.vx = (side == 0 ? -225.0f : 225.0f); sw.maxLife = 1.45f; sw.life = 1.45f;
                            }
                        }
                    } else {
                        moveBossToward(b.twinX, b.twinY, b.twinX, b.floorY - 102.0f, 260.0f, dt);
                    }
                    // Beat 2: 0.30s after plunge launch, 赤刃 fires 1 bright parryable crescent wave!
                    if (b.subTimer >= 0.32f && (b.twinBeatPhase & 2) == 0) {
                        b.twinBeatPhase |= 2;
                        b.facingRight = (hcx >= b.x);
                        spawnParryCrescent(b.x, b.facingRight ? 1.0f : -1.0f, 305.0f);
                    }
                    if ((b.twinBeatPhase & 3) == 3 && b.subTimer >= 0.82f) {
                        b.state = InkBossState::Recover;
                        b.stateTimer = 0.78f;
                    }
                }
                break;
            }

            case InkBossState::TwinCrossArc: {
                // DUET 4: 青鸢 Sky Sweep dropping 2 rhythm knives (1 red + 1 cyan parryable) -> 赤刃 Half-Arena Dash!
                if (b.comboStep == 0) {
                    const bool startLeft = (b.twinX < midX);
                    b.twinStartX = startLeft ? (b.arenaLeft + 96.0f) : (b.arenaRight - 96.0f);
                    b.twinTargetX = startLeft ? (b.arenaRight - 96.0f) : (b.arenaLeft + 96.0f);
                    moveBossToward(b.twinX, b.twinY, b.twinStartX, hoverY, 520.0f, dt);
                    b.facingRight = (hcx >= b.x);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.twinX = b.twinStartX; b.twinY = hoverY;
                        b.comboStep = 1;
                        b.subTimer = 0.0f;
                        b.subWaveCount = 0;
                    }
                } else if (b.comboStep == 1) {
                    b.subTimer += dt;
                    const float u = std::min(1.0f, b.subTimer / 0.86f);
                    b.twinX = b.twinStartX + (b.twinTargetX - b.twinStartX) * u;
                    b.twinY = hoverY - std::sin(u * 3.14159f) * 26.0f;
                    b.twinFacingRight = (b.twinTargetX >= b.twinStartX);
                    if (b.subWaveCount == 0 && b.subTimer >= 0.24f) {
                        b.subWaveCount = 1;
                        spawnFeather(b.twinX, b.twinY + 10.0f, false); // Dodgeable crimson feather
                    } else if (b.subWaveCount == 1 && b.subTimer >= 0.62f) {
                        b.subWaveCount = 2;
                        spawnFeather(b.twinX, b.twinY + 10.0f, true);  // Parryable glacier-cyan feather!
                    }
                    if (u >= 1.0f) {
                        b.comboStep = 2;
                        b.facingRight = (hcx >= b.x);
                        const float dirA = b.facingRight ? 1.0f : -1.0f;
                        b.iaiTargetX = std::max(b.arenaLeft + 62.0f, std::min(b.arenaRight - 62.0f, b.x + dirA * 290.0f));
                        b.stateTimer = 0.52f;
                        setLine(0, b.x, b.floorY - 18.0f, b.iaiTargetX, b.floorY - 18.0f, 0.54f);
                        m_audio.PlaySoundEffect("ink_lantern", 0.72f);
                    }
                } else if (b.comboStep == 2) {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 3;
                        b.subTimer = 0.0f;
                        b.mainLethal = true;
                        b.lines[0].active = false;
                        m_audio.PlaySoundEffect("ink_dash", 0.90f);
                    }
                } else {
                    b.subTimer += dt;
                    const float dirA = (b.iaiTargetX >= b.x) ? 1.0f : -1.0f;
                    b.x += dirA * 540.0f * dt;
                    if (((int)(b.subTimer * 35.0f)) != ((int)((b.subTimer - dt) * 35.0f))) pushAfterA();
                    if ((dirA > 0.0f && b.x >= b.iaiTargetX) || (dirA < 0.0f && b.x <= b.iaiTargetX) || b.subTimer > 0.72f) {
                        b.x = std::max(b.arenaLeft + 52.0f, std::min(b.arenaRight - 52.0f, b.x));
                        b.mainLethal = false;
                        b.state = InkBossState::Recover;
                        b.stateTimer = 0.78f;
                    }
                }
                break;
            }

            case InkBossState::TwinAbsorb: {
                // Dramatic Phase-2 Absorption: fallen twin streams energy into survivor (hero completely safe!)
                b.mainLethal = false; b.twinLethal = false;
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    b.bossPhase = (b.mainHp > 0) ? 1 : 2;
                    b.twinActive = (b.twinHp > 0);
                    const float sx = (b.mainHp > 0) ? b.x : b.twinX;
                    const float sy = (b.mainHp > 0) ? (b.y - 24.0f) : b.twinY;
                    SpawnInkBurstFx(sx, sy, 108.0f, { 1.0f, 0.86f, 0.36f, 1.0f });
                    m_audio.PlaySoundEffect("ink_parry", 1.0f);
                    b.attackIndex = 0;
                    nextTwinMove();
                }
                break;
            }

            case InkBossState::TwinSoloGround: {
                // ENRAGED SOLO 赤刃 (1.22x speed): Pattern 0 Double Rebound Iai / Pattern 1 Phantom Cyan Sky Drop + Parry Crescent
                b.y = b.floorY;
                if (b.pendingMove == 0) {
                    if (b.comboStep == 0) {
                        b.facingRight = (hcx >= b.x);
                        const float dir = b.facingRight ? 1.0f : -1.0f;
                        b.iaiTargetX = (dir > 0.0f) ? rightFloorX : leftFloorX;
                        b.comboStep = 1;
                        b.stateTimer = 0.48f;
                        setLine(0, b.x, b.floorY - 18.0f, b.iaiTargetX, b.floorY - 18.0f, 0.50f);
                        m_audio.PlaySoundEffect("ink_lantern", 0.78f);
                    } else if (b.comboStep == 1 || b.comboStep == 3) {
                        b.stateTimer -= dt;
                        if (b.stateTimer <= 0.0f) {
                            b.comboStep++;
                            b.subTimer = 0.0f;
                            b.mainLethal = true;
                            b.lines[0].active = false;
                            m_audio.PlaySoundEffect("ink_dash", 0.96f);
                        }
                    } else {
                        b.subTimer += dt;
                        const float dir = (b.iaiTargetX >= b.x) ? 1.0f : -1.0f;
                        b.x += dir * 640.0f * dt;
                        if (((int)(b.subTimer * 38.0f)) != ((int)((b.subTimer - dt) * 38.0f))) pushAfterA();
                        if ((dir > 0.0f && b.x >= b.iaiTargetX) || (dir < 0.0f && b.x <= b.iaiTargetX) || b.subTimer > 0.95f) {
                            b.x = std::max(leftFloorX, std::min(rightFloorX, b.x));
                            b.mainLethal = false;
                            if (b.comboStep == 2) {
                                // Instant clear turnaround telegraph for Return Iai!
                                b.facingRight = (hcx >= b.x);
                                b.iaiTargetX = b.facingRight ? rightFloorX : leftFloorX;
                                b.comboStep = 3;
                                b.stateTimer = 0.40f;
                                setLine(0, b.x, b.floorY - 18.0f, b.iaiTargetX, b.floorY - 18.0f, 0.42f);
                                m_audio.PlaySoundEffect("ink_clash", 0.72f);
                            } else {
                                b.state = InkBossState::Recover;
                                b.stateTimer = 0.68f;
                            }
                        }
                    }
                } else {
                    if (b.comboStep == 0) {
                        b.facingRight = (hcx >= b.x);
                        // Echo fallen 青鸢: vertical phantom cyan pillar above hero + parryable crescent!
                        InkBossPillar& pl = b.pillars[0];
                        pl.active = true; pl.lethal = false;
                        pl.x = std::max(b.arenaLeft + 44.0f, std::min(b.arenaRight - 44.0f, hcx));
                        pl.halfW = 20.0f; pl.floorY = b.floorY; pl.height = 240.0f;
                        pl.maxTimer = 0.62f; pl.timer = 0.62f;
                        b.comboStep = 1;
                        b.stateTimer = 0.48f;
                        m_audio.PlaySoundEffect("ink_lantern", 0.80f);
                    } else if (b.comboStep == 1) {
                        b.stateTimer -= dt;
                        if (b.stateTimer <= 0.0f) {
                            b.facingRight = (hcx >= b.x);
                            spawnParryCrescent(b.x, b.facingRight ? 1.0f : -1.0f, 345.0f);
                            b.state = InkBossState::Recover;
                            b.stateTimer = 0.72f;
                        }
                    }
                }
                break;
            }

            case InkBossState::TwinSoloAerial: {
                // ENRAGED SOLO 青鸢 (1.22x speed): Pattern 0 Twin-Angle Cross Dive / Pattern 1 Feather Volley + Phantom Red Floor Wave
                if (b.pendingMove == 0) {
                    if (b.comboStep == 0 || b.comboStep == 2) {
                        const float destX = (b.comboStep == 0)
                            ? ((hcx < midX) ? (b.arenaRight - 100.0f) : (b.arenaLeft + 100.0f))
                            : ((b.twinX < midX) ? (b.arenaRight - 100.0f) : (b.arenaLeft + 100.0f));
                        moveBossToward(b.twinX, b.twinY, destX, hoverY, 580.0f, dt);
                        b.stateTimer -= dt;
                        if (b.stateTimer <= 0.0f || std::hypot(b.twinX - destX, b.twinY - hoverY) < 12.0f) {
                            b.twinTargetX = std::max(b.arenaLeft + 62.0f, std::min(b.arenaRight - 62.0f, hcx));
                            b.twinTargetY = b.floorY - 18.0f;
                            b.twinFacingRight = (b.twinTargetX >= b.twinX);
                            setLine(1, b.twinX, b.twinY, b.twinTargetX, b.twinTargetY, 0.46f);
                            b.comboStep++;
                            b.stateTimer = 0.44f;
                            m_audio.PlaySoundEffect("ink_clash", 0.66f);
                        }
                    } else if (b.comboStep == 1 || b.comboStep == 3) {
                        b.stateTimer -= dt;
                        if (b.stateTimer <= 0.0f) {
                            const float dx = b.twinTargetX - b.twinX, dy = b.twinTargetY - b.twinY;
                            const float d = std::max(1.0f, std::hypot(dx, dy));
                            b.twinVx = (dx / d) * 650.0f;
                            b.twinVy = (dy / d) * 650.0f;
                            b.twinLethal = true;
                            b.lines[1].active = false;
                            b.subTimer = 0.0f;
                            b.comboStep = (b.comboStep == 1) ? 4 : 5;
                            m_audio.PlaySoundEffect("ink_slash", 0.92f);
                        }
                    } else {
                        b.subTimer += dt;
                        b.twinX += b.twinVx * dt;
                        b.twinY += b.twinVy * dt;
                        if (((int)(b.subTimer * 38.0f)) != ((int)((b.subTimer - dt) * 38.0f))) pushAfterB();
                        if (b.twinY >= b.twinTargetY || std::hypot(b.twinTargetX - b.twinX, b.twinTargetY - b.twinY) < 18.0f || b.subTimer > 0.85f) {
                            b.twinX = std::max(b.arenaLeft + 52.0f, std::min(b.arenaRight - 52.0f, b.twinX));
                            b.twinY = b.floorY - 22.0f;
                            b.twinVx = 0.0f; b.twinVy = 0.0f;
                            b.twinLethal = false;
                            SpawnInkBurstFx(b.twinX, b.twinY, 46.0f, { 0.18f, 0.96f, 1.0f, 0.95f });
                            m_audio.PlaySoundEffect("ink_clash", 0.70f);
                            if (b.comboStep == 4) {
                                b.comboStep = 2;
                                b.stateTimer = 0.34f;
                            } else {
                                b.state = InkBossState::Recover;
                                b.stateTimer = 0.72f;
                            }
                        }
                    }
                } else {
                    if (b.comboStep == 0) {
                        const float destX = (hcx < midX) ? (b.arenaRight - 140.0f) : (b.arenaLeft + 140.0f);
                        moveBossToward(b.twinX, b.twinY, destX, b.floorY - 126.0f, 520.0f, dt);
                        b.stateTimer -= dt;
                        if (b.stateTimer <= 0.0f) {
                            spawnFeather(b.twinX - 18.0f, b.twinY, false);
                            spawnFeather(b.twinX + 18.0f, b.twinY - 10.0f, true);
                            // Echo fallen 赤刃: low floor shockwave sweeping across!
                            InkShockwave& sw = b.waves[0];
                            sw.active = true; sw.x = b.twinX; sw.y = b.floorY;
                            sw.vx = (hcx >= b.twinX ? 280.0f : -280.0f);
                            sw.maxLife = 2.0f; sw.life = 2.0f;
                            b.state = InkBossState::Recover;
                            b.stateTimer = 0.74f;
                        }
                    }
                }
                break;
            }

            case InkBossState::Recover: {
                b.mainLethal = false; b.twinLethal = false;
                if (aAlive) {
                    b.y = b.floorY;
                    b.facingRight = (hcx >= b.x);
                }
                if (bAlive) {
                    // Solo 青鸢 hovers low (floorY - 78) during recovery so jump-slash always reaches cleanly!
                    const float recY = aAlive ? (b.floorY - 122.0f) : recoverHoverY;
                    moveBossToward(b.twinX, b.twinY, b.twinX, recY + std::sin(m_physTime * 3.4f) * 5.0f, 240.0f, dt);
                    b.twinFacingRight = (hcx >= b.twinX);
                }
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextTwinMove();
                break;
            }

            case InkBossState::Stagger:
                b.mainLethal = false; b.twinLethal = false;
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) nextTwinMove();
                break;

            default:
                b.state = InkBossState::Idle; b.stateTimer = 0.55f;
                break;
        }

        // Contact / active attack hurtboxes (STRICTLY gated: never hurt during TwinAbsorb, Stagger, or reposition!)
        if (heroVuln && b.state != InkBossState::TwinAbsorb && b.state != InkBossState::Stagger) {
            if (aAlive && b.invulnTimer <= 0.0f && (b.mainLethal || b.state == InkBossState::Recover || b.state == InkBossState::Idle)) {
                const float padX = b.mainLethal ? 2.0f : 7.0f;
                if (Overlaps(b.x - 18.0f + padX, b.y - 44.0f + 5.0f, b.x + 18.0f - padX, b.y - 2.0f,
                             m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                    KillHero("ink_death", 1);
                }
            }
            if (bAlive && b.twinInvulnTimer <= 0.0f && (b.twinLethal || b.state == InkBossState::Recover || b.state == InkBossState::Idle)) {
                const float pad = b.twinLethal ? 2.0f : 6.0f;
                if (Overlaps(b.twinX - 18.0f + pad, b.twinY - 18.0f + pad, b.twinX + 18.0f - pad, b.twinY + 18.0f - pad,
                             m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                    KillHero("ink_death", 1);
                }
            }
        }
        return;
    }

    if (b.bossType == 11) {
        // Stage 38: Rhythm Drum-Fiend / 鼓魔 (10 HP, strict 120 BPM = 0.50s/beat rhythm showdown!)
        constexpr float kBeatSec = 0.50f;
        const bool p2 = (b.hp <= 5);
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
        b.beatClock += dt;
        b.beatPulse = std::max(0.0f, b.beatPulse - dt * 3.8f);
        const int curBeat = (int)std::floor(b.beatClock / kBeatSec);
        const bool beatTick = (curBeat != b.lastBeatIdx);
        if (beatTick) {
            b.lastBeatIdx = curBeat;
            b.beatPulse = 1.0f;
            const int beatInBar = curBeat & 3;
            // Crisp synthesized 120 BPM Taiko groove: heavy bass on 1 & 3, cyber snare/woodblock on 2 & 4
            if ((beatInBar & 1) == 0) m_audio.PlaySoundEffect("ink_land", 0.58f);
            else                      m_audio.PlaySoundEffect("ink_clash", 0.36f);
        }

        auto spawnDrumOrb = [&](float sx, float sy, bool parryable, float spd) {
            const int bi = AllocBossBlade(b, 12);
            InkBossBlade& bl = b.blades[bi];
            bl = InkBossBlade{};
            bl.active = true; bl.falling = true; bl.parryable = parryable; bl.reflected = false;
            bl.kind = 12; bl.rallyCount = parryable ? 1 : 0;
            bl.x = sx; bl.y = sy;
            const float dx = hcx - sx, dy = hcy - sy;
            const float d = std::max(1.0f, std::hypot(dx, dy));
            bl.vx = (dx / d) * spd;
            bl.vy = (dy / d) * spd;
            bl.radius = 12.0f; bl.maxTimer = 3.2f; bl.timer = 3.2f;
            SpawnInkBurstFx(sx, sy, 36.0f, parryable ? Color4{ 0.16f, 0.80f, 1.0f, 0.96f } : Color4{ 0.96f, 0.18f, 0.28f, 0.96f });
            m_audio.PlaySoundEffect("ink_lantern", 0.72f);
        };

        for (int k = 0; k < 3; ++k) b.afterAlpha[k] = std::max(0.0f, b.afterAlpha[k] - dt * 3.2f);
        auto pushAfter = [&]() {
            for (int k = 2; k > 0; --k) { b.afterX[k] = b.afterX[k - 1]; b.afterY[k] = b.afterY[k - 1]; b.afterAlpha[k] = b.afterAlpha[k - 1]; }
            b.afterX[0] = b.x; b.afterY[0] = b.y; b.afterAlpha[0] = 0.72f;
        };

        switch (b.state) {
            case InkBossState::Idle:
                b.mainLethal = false;
                b.facingRight = (hcx >= b.x);
                moveBossToward(b.x, b.y, b.arenaRight - 140.0f, b.hoverBaseY + std::sin(b.beatClock * kPi * 2.0f) * 6.0f, 220.0f, dt);
                if (beatTick && (curBeat >= 2)) {
                    StartInkBossMove(b.attackIndex++, false);
                }
                break;

            case InkBossState::BeatThunder: {
                // 4-Beat Thunder Drum March: Beat 0..3 each drop 1 beat-telegraphed lightning pillar + Beat 3 parryable Blue Orb!
                b.mainLethal = false;
                b.facingRight = (hcx >= b.x);
                const float anchorX = (b.attackIndex & 1) ? (b.arenaRight - 130.0f) : (b.arenaLeft + 130.0f);
                moveBossToward(b.x, b.y, anchorX, b.hoverBaseY - 12.0f + std::sin(b.beatClock * kPi * 4.0f) * 5.0f, 340.0f, dt);
                if (beatTick) {
                    if (b.comboStep < 4) {
                        const int slot = b.comboStep;
                        InkBossPillar& pl = b.pillars[slot];
                        pl.active = true; pl.lethal = false;
                        // March across arena with beat-accurate tracking on hero X
                        const float spread = ((float)slot - 1.5f) * 110.0f;
                        const float px = (slot == 3)
                            ? std::max(b.arenaLeft + 52.0f, std::min(b.arenaRight - 52.0f, hcx))
                            : std::max(b.arenaLeft + 52.0f, std::min(b.arenaRight - 52.0f, midX + spread));
                        pl.x = px; pl.halfW = 20.0f; pl.floorY = b.floorY; pl.height = 250.0f;
                        pl.maxTimer = 0.50f; pl.timer = 0.50f; // Exact 1-beat telegraph!
                        if (slot == 3 || (p2 && slot == 1)) {
                            spawnDrumOrb(b.x, b.y, true, p2 ? 255.0f : 220.0f);
                        }
                        b.comboStep++;
                    } else {
                        b.state = InkBossState::Recover;
                        b.comboStep = 0;
                    }
                }
                break;
            }

            case InkBossState::BeatDash: {
                // Strict 4-Beat Dash Showdown: 0=Telegraph1 -> 1=Launch1 -> 2=Dash1 -> 3=Telegraph2 -> 4=Launch2 -> 5=Dash2!
                if (b.comboStep == 0 || b.comboStep == 3) {
                    b.mainLethal = false;
                    const float sideX = (b.comboStep == 0)
                        ? ((hcx < midX) ? (b.arenaRight - 96.0f) : (b.arenaLeft + 96.0f))
                        : ((b.x < midX) ? (b.arenaLeft + 96.0f) : (b.arenaRight - 96.0f));
                    const float lockY = std::max(b.floorY - 148.0f, std::min(b.floorY - 46.0f, hcy));
                    moveBossToward(b.x, b.y, sideX, lockY, 520.0f, dt);
                    if (beatTick) {
                        const float dstX = (b.x < midX) ? (b.arenaRight - 96.0f) : (b.arenaLeft + 96.0f);
                        b.targetX = dstX; b.targetY = b.y;
                        b.facingRight = (dstX >= b.x);
                        InkBossHazardLine& ln = b.lines[0];
                        ln.active = true; ln.lethal = false;
                        ln.x1 = b.x; ln.y1 = b.y; ln.x2 = dstX; ln.y2 = b.y;
                        ln.maxTimer = 0.50f; ln.timer = 0.50f;
                        b.comboStep++;
                        m_audio.PlaySoundEffect("ink_slash", 0.65f);
                    }
                } else if (b.comboStep == 1 || b.comboStep == 4) {
                    if (beatTick) {
                        b.mainLethal = true;
                        b.subTimer = 0.34f;
                        b.lines[0].active = false;
                        const float dir = (b.targetX >= b.x) ? 1.0f : -1.0f;
                        b.vx = dir * (p2 ? 1240.0f : 1080.0f);
                        b.vy = 0.0f;
                        SpawnInkBurstFx(b.x, b.y, 48.0f, { 1.0f, 0.78f, 0.24f, 0.96f });
                        m_audio.PlaySoundEffect("ink_dash", 0.90f);
                        b.comboStep++;
                    }
                } else {
                    b.x += b.vx * dt;
                    b.x = std::max(b.arenaLeft + 74.0f, std::min(b.arenaRight - 74.0f, b.x));
                    b.subTimer -= dt;
                    if (((int)(b.subTimer * 60.0f) % 2) == 0) pushAfter();
                    if (b.subTimer <= 0.0f || std::fabs(b.x - b.targetX) < 16.0f) {
                        b.vx = 0.0f;
                        b.mainLethal = false;
                        if (b.comboStep == 2) {
                            if (p2) spawnDrumOrb(b.x, b.y, true, 240.0f);
                            b.comboStep = 3;
                        } else {
                            b.state = InkBossState::Recover;
                            b.comboStep = 0;
                        }
                    }
                }
                break;
            }

            case InkBossState::BeatVolley: {
                // 4-Beat Rhythmic Blue/Red Drum-Orb Volley — pure parrying groove!
                b.mainLethal = false;
                b.facingRight = (hcx >= b.x);
                const float hoverX = (hcx < midX) ? (b.arenaRight - 136.0f) : (b.arenaLeft + 136.0f);
                const float hoverY = b.floorY - 96.0f + std::sin(b.beatClock * kPi * 2.0f) * 14.0f;
                moveBossToward(b.x, b.y, hoverX, hoverY, 260.0f, dt);
                if (beatTick) {
                    if (b.comboStep < 4) {
                        const bool isParryable = p2 ? (b.comboStep != 1) : true; // P2: Blue-Red-Blue-Blue syncopation!
                        spawnDrumOrb(b.x, b.y, isParryable, p2 ? 255.0f : 225.0f);
                        b.comboStep++;
                    } else {
                        b.state = InkBossState::Recover;
                        b.comboStep = 0;
                    }
                }
                break;
            }

            case InkBossState::Recover:
            case InkBossState::Stagger:
                b.mainLethal = false;
                b.facingRight = (hcx >= b.x);
                // Dip lower during 2-beat recovery so melee jump-slash feels great!
                moveBossToward(b.x, b.y, b.x, b.floorY - 82.0f + std::sin(b.beatClock * kPi * 2.0f) * 5.0f, 240.0f, dt);
                if (beatTick) {
                    b.comboStep++;
                    if (b.comboStep >= (p2 ? 1 : 2)) {
                        StartInkBossMove(b.attackIndex++, false);
                    }
                }
                break;

            default:
                b.state = InkBossState::Idle;
                break;
        }

        if (heroVuln && b.state != InkBossState::Stagger && b.invulnTimer <= 0.0f) {
            const float pad = b.mainLethal ? 3.0f : 8.0f;
            if (Overlaps(b.x - 26.0f + pad, b.y - 26.0f + pad, b.x + 26.0f - pad, b.y + 26.0f - pad,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("ink_death", 1);
            }
        }
        return;
    }

    if (b.bossType == 1) {
        // Stage 10 Floating Mecha-Shrine Boss #2 (6 HP, 3 attacks + Phase-2 lone Crow summon)
        const bool phase2 = (b.hp <= 3);
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;
        const float heroCX = m_hero.CenterX();
        const float heroCY = m_hero.CenterY();
        b.facingRight = (heroCX >= b.x);

        auto trySummonDormantCrow = [&]() {
            if (!phase2) return;
            b.summonCycle++;
            if ((b.summonCycle % 2) != 1) return;
            if (CountActiveInkEnemies() > 0) return;
            for (auto& r : m_rects) {
                if (r.typeId == 195 && std::fabs(r.param2 - 910.0f) < 0.5f && !r.active) {
                    r.ResetMechanicState();
                    r.active = true;
                    r.visible = true;
                    r.chasingAwake = true;
                    SpawnInkBurstFx(r.CenterX(), r.CenterY(), 48.0f, { 1.0f, 0.22f, 0.58f, 1.0f });
                    break;
                }
            }
        };

        auto startBoss2Attack = [&]() {
            const int moveSel = b.attackIndex % 3;
            b.attackIndex++;
            if (moveSel == 0) {
                b.state = InkBossState::OrbTelegraph;
                b.stateTimer = phase2 ? 0.34f : 0.44f;
                b.orbsRemaining = phase2 ? 2 : 1;
                b.orbShotTimer = 0.0f;
                m_audio.PlaySoundEffect("ink_lantern", 0.62f);
            } else if (moveSel == 1) {
                const bool heroLeft = (heroCX < midX);
                b.laserSweepStart = heroLeft ? 2.40f : 0.74f;
                b.laserSweepEnd   = heroLeft ? 0.74f : 2.40f;
                b.laserAngle = b.laserSweepStart;
                b.state = InkBossState::LaserTelegraph;
                b.stateTimer = phase2 ? 0.52f : 0.65f;
                m_audio.PlaySoundEffect("ink_clash", 0.68f);
            } else {
                b.leapTargetX = std::max(b.arenaLeft + 56.0f, std::min(b.arenaRight - 56.0f, heroCX));
                b.state = InkBossState::DiveTelegraph;
                b.stateTimer = phase2 ? 0.46f : 0.55f;
                m_audio.PlaySoundEffect("ink_clash", 0.58f);
            }
        };

        switch (b.state) {
            case InkBossState::Idle: {
                const float desiredX = (heroCX < midX) ? std::min(b.arenaRight - 96.0f, midX + 120.0f)
                                                       : std::max(b.arenaLeft + 96.0f, midX - 120.0f);
                const float desiredY = b.hoverBaseY + std::sin(m_physTime * 2.4f) * 10.0f;
                b.x += (desiredX - b.x) * std::min(1.0f, dt * 2.8f);
                b.y += (desiredY - b.y) * std::min(1.0f, dt * 3.5f);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) startBoss2Attack();
                break;
            }
            case InkBossState::OrbTelegraph:
                b.y += (b.hoverBaseY - b.y) * std::min(1.0f, dt * 4.0f);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    b.state = InkBossState::OrbFire;
                    b.orbShotTimer = 0.0f;
                }
                break;
            case InkBossState::OrbFire: {
                b.orbShotTimer -= dt;
                if (b.orbShotTimer <= 0.0f && b.orbsRemaining > 0) {
                    b.orbsRemaining--;
                    b.orbShotTimer = phase2 ? 0.48f : 0.56f;
                    const float baseAng = std::atan2(heroCY - b.y, heroCX - b.x);
                    const float fanOffsets[3] = { -0.24f, 0.0f, 0.24f };
                    for (int k = 0; k < 3; ++k) {
                        if (m_projectiles.size() >= 128) break;
                        const float ang = baseAng + fanOffsets[k];
                        Projectile proj;
                        proj.speed = phase2 ? 192.0f : 168.0f;
                        proj.turnRate = 0.0f;
                        proj.life = 3.4f;
                        proj.radius = 7.0f;
                        proj.splashRadius = 0.0f;
                        proj.isRocket = false;
                        proj.isBonusRocket = false;
                        proj.reflected = false;
                        proj.sprite = "ink_orb";
                        proj.x = b.x + std::cos(ang) * 28.0f;
                        proj.y = b.y + std::sin(ang) * 28.0f;
                        proj.prevX = proj.x;
                        proj.prevY = proj.y;
                        proj.vx = std::cos(ang) * proj.speed;
                        proj.vy = std::sin(ang) * proj.speed;
                        m_projectiles.push_back(proj);
                    }
                    // Phase 2 adds a parryable homing missile
                    if (phase2 && b.orbsRemaining == 0 && m_projectiles.size() < 128) {
                        Projectile msl;
                        msl.speed = 162.0f;
                        msl.turnRate = 1.85f;
                        msl.life = 4.2f;
                        msl.radius = 6.5f;
                        msl.splashRadius = 0.0f;
                        msl.isRocket = true;
                        msl.isBonusRocket = false;
                        msl.reflected = false;
                        msl.sprite = "2x_rocket_rocket";
                        msl.x = b.x;
                        msl.y = b.y + 18.0f;
                        msl.prevX = msl.x;
                        msl.prevY = msl.y;
                        msl.vx = std::cos(baseAng) * msl.speed;
                        msl.vy = std::sin(baseAng) * msl.speed;
                        m_projectiles.push_back(msl);
                    }
                    m_audio.PlaySoundEffect("ink_slash", 0.72f);
                    if (b.orbsRemaining <= 0) {
                        trySummonDormantCrow();
                        b.state = InkBossState::Recover;
                        b.stateTimer = phase2 ? 0.68f : 0.90f;
                    }
                }
                break;
            }
            case InkBossState::LaserTelegraph: {
                b.x += (midX - b.x) * std::min(1.0f, dt * 6.0f);
                b.y += ((b.hoverBaseY - 18.0f) - b.y) * std::min(1.0f, dt * 6.0f);
                float ex = 0.0f, ey = 0.0f;
                const float ox = b.x;
                const float oy = b.y + 18.0f;
                CastLaserRay(ox, oy, std::cos(b.laserSweepStart), std::sin(b.laserSweepStart), 720.0f, ex, ey);
                m_lasers.push_back({ ox, oy, ex, ey, false, true });
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    b.state = InkBossState::LaserSweep;
                    b.stateTimer = phase2 ? 0.95f : 1.15f;
                    b.laserAngle = b.laserSweepStart;
                    m_audio.PlaySoundEffect("ink_boss_wave", 0.78f);
                }
                break;
            }
            case InkBossState::LaserSweep: {
                const float dur = phase2 ? 0.95f : 1.15f;
                b.stateTimer -= dt;
                const float t = std::max(0.0f, std::min(1.0f, 1.0f - b.stateTimer / dur));
                b.laserAngle = b.laserSweepStart + (b.laserSweepEnd - b.laserSweepStart) * t;
                float ex = 0.0f, ey = 0.0f;
                const float ox = b.x;
                const float oy = b.y + 18.0f;
                CastLaserRay(ox, oy, std::cos(b.laserAngle), std::sin(b.laserAngle), 720.0f, ex, ey);
                m_lasers.push_back({ ox, oy, ex, ey, true, false });
                if (b.stateTimer <= 0.0f) {
                    b.state = InkBossState::Recover;
                    b.stateTimer = phase2 ? 0.62f : 0.85f;
                }
                break;
            }
            case InkBossState::DiveTelegraph:
                b.x += (b.leapTargetX - b.x) * std::min(1.0f, dt * 6.5f);
                b.y += ((b.hoverBaseY - 12.0f) - b.y) * std::min(1.0f, dt * 5.0f);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    b.state = InkBossState::DiveSlam;
                    b.vy = phase2 ? 560.0f : 480.0f;
                }
                break;
            case InkBossState::DiveSlam:
                b.y += b.vy * dt;
                if (b.y >= b.floorY - 30.0f) {
                    b.y = b.floorY - 30.0f;
                    b.vy = 0.0f;
                    int spawned = 0;
                    for (int i = 0; i < 4 && spawned < 2; ++i) {
                        if (b.waves[i].active) continue;
                        const float dir = (spawned == 0) ? -1.0f : 1.0f;
                        b.waves[i].active = true;
                        b.waves[i].x = b.x + dir * 20.0f;
                        b.waves[i].y = b.floorY;
                        b.waves[i].vx = dir * (phase2 ? 275.0f : 225.0f);
                        b.waves[i].maxLife = 1.6f;
                        b.waves[i].life = 1.6f;
                        spawned++;
                    }
                    SpawnInkBurstFx(b.x, b.floorY - 14.0f, 74.0f, { 1.0f, 0.28f, 0.44f, 1.0f });
                    m_audio.PlaySoundEffect("ink_boss_wave", 0.92f);
                    b.state = InkBossState::DiveStun;
                    b.stateTimer = phase2 ? 1.05f : 1.35f;
                }
                break;
            case InkBossState::DiveStun:
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    b.state = InkBossState::Recover;
                    b.stateTimer = phase2 ? 0.50f : 0.72f;
                }
                break;
            case InkBossState::Recover:
                b.y += (b.hoverBaseY - b.y) * std::min(1.0f, dt * 3.8f);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) startBoss2Attack();
                break;
            case InkBossState::Stagger:
                b.x = std::max(b.arenaLeft + 44.0f, std::min(b.arenaRight - 44.0f, b.x + b.vx * dt));
                b.vx *= std::exp(-6.5f * dt);
                b.y += (b.hoverBaseY - b.y) * std::min(1.0f, dt * 2.5f);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    b.vx = 0.0f;
                    startBoss2Attack();
                }
                break;
            default:
                b.state = InkBossState::Idle;
                b.stateTimer = 0.6f;
                break;
        }

        if (!m_hero.dead && !m_levelComplete &&
            b.state != InkBossState::Stagger && b.state != InkBossState::DiveStun &&
            b.invulnTimer <= 0.0f && m_hero.invulnTimer <= 0.0f && !IsInkDashInvuln()) {
            if (Overlaps(b.x - 24.0f, b.y - 26.0f, b.x + 24.0f, b.y + 24.0f,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("ink_death", 1);
            }
        }
        return;
    }

    const int phase = std::max(0, b.maxHp - b.hp);
    const float spdMul = 1.0f + (float)phase * 0.12f;
    const float heroCX = m_hero.CenterX();

    auto startNextAttack = [&]() {
        b.facingRight = (heroCX >= b.x);
        const int moveSel = b.attackIndex % 3;
        b.attackIndex++;
        if (moveSel == 0) {
            // Move 1: 蓄力居合横斩 (Iai Dash-Slash)
            b.y = b.floorY;
            b.iaiStartX = b.x;
            const float dir = b.facingRight ? 1.0f : -1.0f;
            b.iaiTargetX = std::max(b.arenaLeft + 28.0f, std::min(b.arenaRight - 28.0f, b.x + dir * 245.0f));
            b.state = InkBossState::IaiTelegraph;
            b.stateTimer = 0.62f / spdMul;
            m_audio.PlaySoundEffect("ink_clash", 0.58f);
        } else if (moveSel == 1) {
            // Move 2: 召朱砂墨弹 (Cinnabar Orb Barrage — parry back to break seal!)
            b.y = b.floorY;
            b.state = InkBossState::OrbTelegraph;
            b.stateTimer = 0.44f / spdMul;
            b.orbsRemaining = (phase >= 3) ? 3 : ((phase >= 1) ? 2 : 1);
            b.orbShotTimer = 0.0f;
            m_audio.PlaySoundEffect("ink_lantern", 0.62f);
        } else {
            // Move 3: 跃空震地墨浪 (Leap Slam & Dual Ink Shockwaves)
            b.state = InkBossState::LeapRise;
            b.stateTimer = 0.36f / spdMul;
            b.leapTargetX = std::max(b.arenaLeft + 52.0f, std::min(b.arenaRight - 52.0f, heroCX));
            m_audio.PlaySoundEffect("ink_jump", 0.85f);
        }
    };

    switch (b.state) {
        case InkBossState::Idle:
            b.facingRight = (heroCX >= b.x);
            b.stateTimer -= dt;
            if (b.stateTimer <= 0.0f) startNextAttack();
            break;
        case InkBossState::IaiTelegraph:
            b.facingRight = (b.iaiTargetX >= b.x);
            b.stateTimer -= dt;
            if (b.stateTimer <= 0.0f) {
                b.state = InkBossState::IaiDash;
                b.stateTimer = 0.34f / spdMul;
                b.vx = (b.iaiTargetX >= b.x ? 1.0f : -1.0f) * 560.0f * spdMul;
                m_audio.PlaySoundEffect("ink_dash", 0.96f);
                SpawnInkDashBrush(b.x, b.y - 22.0f, b.vx, 0.0f);
            }
            break;
        case InkBossState::IaiDash:
            b.x += b.vx * dt;
            if ((b.vx > 0.0f && b.x >= b.iaiTargetX) || (b.vx < 0.0f && b.x <= b.iaiTargetX)) {
                b.x = std::max(b.arenaLeft + 26.0f, std::min(b.arenaRight - 26.0f, b.iaiTargetX));
                b.vx = 0.0f;
                b.state = InkBossState::Recover;
                b.stateTimer = 0.68f / spdMul;
            }
            b.stateTimer -= dt;
            if (b.state == InkBossState::IaiDash && b.stateTimer <= 0.0f) {
                b.x = std::max(b.arenaLeft + 26.0f, std::min(b.arenaRight - 26.0f, b.x));
                b.vx = 0.0f;
                b.state = InkBossState::Recover;
                b.stateTimer = 0.68f / spdMul;
            }
            break;
        case InkBossState::OrbTelegraph:
            b.facingRight = (heroCX >= b.x);
            b.stateTimer -= dt;
            if (b.stateTimer <= 0.0f) {
                b.state = InkBossState::OrbFire;
                b.orbShotTimer = 0.0f;
            }
            break;
        case InkBossState::OrbFire:
            b.facingRight = (heroCX >= b.x);
            b.orbShotTimer -= dt;
            if (b.orbShotTimer <= 0.0f && b.orbsRemaining > 0) {
                b.orbsRemaining--;
                b.orbShotTimer = 0.42f / spdMul;
                if (m_projectiles.size() < 128) {
                    const float oy = b.y - 30.0f;
                    const float ox = b.x + (b.facingRight ? 18.0f : -18.0f);
                    const float ang = std::atan2(m_hero.CenterY() - oy, heroCX - ox);
                    Projectile proj;
                    proj.speed = 195.0f + (float)phase * 14.0f;
                    proj.turnRate = 0.0f;
                    proj.life = 3.2f;
                    proj.radius = 7.5f;
                    proj.splashRadius = 0.0f;
                    proj.isRocket = false;
                    proj.isBonusRocket = false;
                    proj.reflected = false;
                    proj.sprite = "ink_orb";
                    proj.x = ox;
                    proj.y = oy;
                    proj.prevX = ox;
                    proj.prevY = oy;
                    proj.vx = std::cos(ang) * proj.speed;
                    proj.vy = std::sin(ang) * proj.speed;
                    m_projectiles.push_back(proj);
                }
                m_audio.PlaySoundEffect("ink_slash", 0.72f);
                if (b.orbsRemaining <= 0) {
                    b.state = InkBossState::Recover;
                    b.stateTimer = 0.92f / spdMul;
                }
            }
            break;
        case InkBossState::LeapRise: {
            b.stateTimer -= dt;
            const float dur = 0.36f / spdMul;
            const float t = std::max(0.0f, std::min(1.0f, 1.0f - b.stateTimer / std::max(0.05f, dur)));
            b.x += (b.leapTargetX - b.x) * std::min(1.0f, dt * 8.5f);
            b.y = b.floorY - 128.0f * (1.0f - (1.0f - t) * (1.0f - t));
            if (b.stateTimer <= 0.0f) {
                b.state = InkBossState::LeapTelegraph;
                b.stateTimer = 0.44f / spdMul;
                m_audio.PlaySoundEffect("ink_clash", 0.62f);
            }
            break;
        }
        case InkBossState::LeapTelegraph:
            b.stateTimer -= dt;
            if (b.stateTimer <= 0.0f) {
                b.state = InkBossState::LeapSlam;
                b.vy = 680.0f * spdMul;
            }
            break;
        case InkBossState::LeapSlam:
            b.y += b.vy * dt;
            if (b.y >= b.floorY) {
                b.y = b.floorY;
                b.vy = 0.0f;
                // Spawn dual sweeping ground shockwaves racing left & right
                int spawned = 0;
                for (int i = 0; i < 4 && spawned < 2; ++i) {
                    if (b.waves[i].active) continue;
                    const float dir = (spawned == 0) ? -1.0f : 1.0f;
                    b.waves[i].active = true;
                    b.waves[i].x = b.x + dir * 16.0f;
                    b.waves[i].y = b.floorY;
                    b.waves[i].vx = dir * (250.0f * spdMul);
                    b.waves[i].maxLife = 1.8f;
                    b.waves[i].life = 1.8f;
                    spawned++;
                }
                SpawnInkLandBlot(b.x, b.floorY, true);
                if (m_vfxEnabled) {
                    TriggerShockwave(b.x, b.floorY - 10.0f, 0.30f, 0.25f, { 0.94f, 0.24f, 0.14f, 1.0f });
                }
                m_audio.PlaySoundEffect("ink_boss_wave", 0.96f);
                b.state = InkBossState::Recover;
                b.stateTimer = 0.92f / spdMul;
            }
            break;
        case InkBossState::Recover:
            b.facingRight = (heroCX >= b.x);
            b.stateTimer -= dt;
            if (b.stateTimer <= 0.0f) startNextAttack();
            break;
        case InkBossState::Stagger:
            b.x = std::max(b.arenaLeft + 26.0f, std::min(b.arenaRight - 26.0f, b.x + b.vx * dt));
            b.vx *= std::exp(-7.0f * dt);
            b.stateTimer -= dt;
            if (b.stateTimer <= 0.0f) {
                b.vx = 0.0f;
                startNextAttack();
            }
            break;
        case InkBossState::Dying:
            break;
        default:
            b.state = InkBossState::Idle;
            b.stateTimer = 0.6f;
            break;
    }

    // Contact hazard check (skip when hero has i-frames, is dashing through, or Boss is staggered/invuln from slash-parry!)
    if (!m_hero.dead && !m_levelComplete &&
        b.state != InkBossState::Stagger && b.invulnTimer <= 0.0f &&
        m_hero.invulnTimer <= 0.0f && !IsInkDashInvuln()) {
        if (Overlaps(b.x - 14.0f, b.y - 40.0f, b.x + 14.0f, b.y - 2.0f,
                     m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
            KillHero("ink_death", 1);
        }
    }
}

void World::UpdateInkCombatIntensity(float dt) {
    if (!m_ink.active) {
        m_ink.combatHeat = 0.0f;
        m_ink.combatIntensity = 0.0f;
        return;
    }
    m_ink.combatHeat = std::max(0.0f, m_ink.combatHeat - 0.38f * dt);
    float target = 0.0f;
    if (!m_hero.dead && !m_levelComplete) {
        if (m_ink.boss.active && m_ink.boss.state != InkBossState::Dying) {
            const float phaseFrac = (float)(m_ink.boss.maxHp - m_ink.boss.hp) / (float)std::max(1, m_ink.boss.maxHp);
            target = std::max(target, 0.70f + 0.30f * phaseFrac);
        }
        const float hcx = m_hero.CenterX();
        const float hcy = m_hero.CenterY();
        for (size_t idx : m_triggerIndices) {
            const GameRect& r = m_rects[idx];
            if (!r.active) continue;
            if (r.typeId == 195 && r.chasingAwake) {
                target = std::max(target, 0.72f);
            } else if (r.typeId == 902) {
                float d = std::hypot(r.centerX - hcx, r.centerY - hcy);
                if (d < 340.0f) target = std::max(target, 0.62f);
            } else if (r.typeId == 901) {
                float d = std::hypot(r.centerX - hcx, r.centerY - hcy);
                if (d < 180.0f) target = std::max(target, 0.40f);
            }
        }
        target = std::max(target, m_ink.combatHeat * 0.90f);
    }
    const float rate = (target > m_ink.combatIntensity) ? 3.8f : 0.85f;
    m_ink.combatIntensity += (target - m_ink.combatIntensity) * std::min(1.0f, rate * dt);
    m_ink.combatIntensity = std::max(0.0f, std::min(1.0f, m_ink.combatIntensity));
}

int World::CountByKind(RectKind k) const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.active && r.kind == k) cnt++;
    }
    return cnt;
}

bool World::GetFirstRectCenterByType(int typeId, float& outX, float& outY) const {
    for (const auto& r : m_rects) {
        if (r.active && r.typeId == typeId) {
            outX = r.CenterX();
            outY = r.CenterY();
            return true;
        }
    }
    return false;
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
        if (std::fabs(r.orbitSpeed) > 0.001f && std::fabs(r.orbitRadius) > 0.5f) {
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
    m_ink.zoomTarget = 0.0f;
    m_ink.zoomPulse = 0.0f;
    const float camZoom = GetEffectiveZoom();
    m_prevEffectiveZoom = camZoom;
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
    m_ink.ClearStageCheckpoint();
    m_ink.ResetCombatState();
    m_prevEffectiveZoom = GetEffectiveZoom();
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
    m_inkMarks.clear();
    m_inkWallTimer = 0.0f;
    m_inkRunTimer = 0.0f;
    m_scarfInit = false;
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
    if (m_ink.active) {
        m_inkRenderer.RebuildGeometry(m_rects);
    }
    InitInkBossFromRects();
    RecordGhostSample();
    if (!m_isMiniGame && !m_ink.active) {
        SpawnAnimatedFx(m_hero.CenterX(), m_hero.CenterY(), "hero_APPEAR_dust_", 8, 28.0f, 0.50f, 0.30f);
        m_audio.PlaySoundEffect("character_appearance", 0.65f);
    }
    return true;
}

void World::SetInkStageMood(int mood) {
    m_ink.mood = std::max(0, std::min(9, mood));
    m_inkRenderer.SetMood(m_ink.mood);
}

void World::SetInkStageBgIdx(int idx) {
    m_ink.bgIdx = std::max(0, std::min(12, idx));
}

void World::SetInkEngineStage(bool enabled) {
    if (enabled) {
        EnsureInkCyberTexturesLoaded();
        m_ink.active = true;
        m_ink.ResetCombatState();
        m_inkRenderer.SetMood(m_ink.mood);
        m_inkRenderer.RebuildGeometry(m_rects);
        m_weather.clear();
        m_weatherSpawnTimer = 0.0f;
        m_inkRunTimer = 0.0f;
        m_prevEffectiveZoom = GetEffectiveZoom();
    } else {
        m_ink.ResetAll();
        m_inkRenderer.Clear();
        m_prevEffectiveZoom = GetEffectiveZoom();
        ApplyVisualOverrides();
    }
}

bool World::GetFirstRectCenterByKind(RectKind k, float& outX, float& outY) const {
    for (const auto& r : m_rects) {
        if (r.active && r.kind == k) {
            outX = r.CenterX();
            outY = r.CenterY();
            return true;
        }
    }
    return false;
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

void World::RestartLevel(bool clearStageCheckpoint) {
    if (clearStageCheckpoint) {
        m_ink.ClearStageCheckpoint();
    }
    const bool useStageCp = (!m_cpActive && m_ink.active && m_ink.stageCpActive);
    const float savedLevelTime = m_levelTime;
    for (auto& r : m_rects) {
        r.ResetMechanicState();
    }
    ApplyInitialTrackPositions();
    if (m_cpActive && m_cpRectStates.size() == m_rects.size()) {
        for (size_t i = 0; i < m_rects.size(); ++i) {
            GameRect& r = m_rects[i];
            const RectCpState& st = m_cpRectStates[i];
            bool hasTrack = (r.moveDurationX > 0.01f || r.moveDurationY > 0.01f ||
                             (std::fabs(r.orbitSpeed) > 0.001f && std::fabs(r.orbitRadius) > 0.5f));
            if (r.mech == MechType::BreakBrick || r.mech == MechType::ToggleBlock ||
                r.mech == MechType::SwitchButton || r.kind == RectKind::CrumbleBlock ||
                r.mech == MechType::Monster || r.mech == MechType::ChasingEnemy ||
                r.typeId == 488 || r.typeId == 173 ||
                (InkMechCatalog::IsInkEngineMechTid(r.typeId) && !InkMechCatalog::IsRespawningInkTid(r.typeId)) ||
                hasTrack) {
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
    m_hero.x1 = m_cpActive ? m_cpX : (useStageCp ? m_ink.stageCpX : m_rawSpawnX);
    m_hero.y1 = m_cpActive ? m_cpY : (useStageCp ? m_ink.stageCpY : m_rawSpawnY);
    m_hero.x2 = m_hero.x1 + heroW;
    m_hero.y2 = m_hero.y1 + heroH;
    DepenetrateHeroFromSolids(!m_cpActive && !useStageCp);
    if (!m_cpActive && !useStageCp) {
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
    m_ink.queuedAttackPress = false;
    m_ink.queuedAttackAngle = 0.0f;
    m_ink.queuedAttackHasAngle = false;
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
    m_inkMarks.clear();
    m_inkWallTimer = 0.0f;
    m_inkRunTimer = 0.0f;
    m_scarfInit = false;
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
    m_ink.ResetCombatState();
    if (m_ink.active) {
        InitInkBossFromRects();
    }
    m_prevEffectiveZoom = GetEffectiveZoom();
    m_shockTimer = 0.0f;
    m_slowMoBlend = 0.0f;
    m_standingRectIdx = -1;
    m_ceilingRectIdx = -1;
    m_wallRectIdx = -1;
    m_switchActivated = m_cpActive ? m_cpSwitchActivated : (useStageCp ? m_ink.stageCpSwitch : false);
    m_prevInUfoBeam = false;
    m_collected = 0;
    if (useStageCp) {
        for (auto& r : m_rects) {
            if (r.kind == RectKind::Collectible &&
                std::find(m_ink.stageCpCollectedUids.begin(), m_ink.stageCpCollectedUids.end(), r.uid) != m_ink.stageCpCollectedUids.end()) {
                r.collected = true;
                m_collected++;
            }
            if (r.typeId == InkTid::kCheckpoint &&
                std::find(m_ink.stageCpActivatedUids.begin(), m_ink.stageCpActivatedUids.end(), r.uid) != m_ink.stageCpActivatedUids.end()) {
                r.buttonPressed = true;
            }
        }
    }
    m_levelTime = useStageCp ? savedLevelTime : 0.0f;
    m_levelComplete = false;
    m_completeTimer = 0.0f;
    RecordGhostSample();

    if (!m_isMiniGame && m_deaths > 0) {
        SpawnAnimatedFx(m_hero.CenterX(), m_hero.CenterY(), "hero_APPEAR_dust_", 8, 28.0f, 0.50f, 0.30f);
        m_audio.PlaySoundEffect("character_appearance", 0.75f);
    }

    // If hero died far from spawn (e.g., high vertical climb or huge level), snap camera closer so hero is immediately visible
    m_displayZoom = m_cameraZoom;
    m_ink.zoomTarget = 0.0f;
    m_ink.zoomPulse = 0.0f;
    const float camZoom = GetEffectiveZoom();
    m_prevEffectiveZoom = camZoom;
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

    // Exact gameRect::Die (0x53f32): Shield & post-shield invuln / Stickman blink / Ink Dash i-frames protect against non-pitfall hits!
    if (deathKind != 4) {
        if (m_hero.invulnTimer > 0.0f || m_hero.teleporting || IsInkDashInvuln()) {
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
        if (IsInkWashMode()) {
            SpawnInkDeathBloom(m_hero.CenterX(), m_hero.CenterY());
            TriggerShake(4.5f, 0.22f);
            TriggerHitFlash({0.78f, 0.16f, 0.12f, 0.22f}, 0.14f);
            TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 0.72f, 0.44f, {0.84f, 0.18f, 0.12f, 1.0f});
        } else {
            SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 14, true);
            TriggerShake(4.5f, 0.20f);
            TriggerHitFlash({1.0f, 0.14f, 0.10f, 0.26f}, 0.12f);
            TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 0.78f, 0.40f, {1.0f, 0.36f, 0.18f, 1.0f});
        }
    } else if (deathKind == 2 || deathKind == 3) {
        if (IsInkWashMode()) {
            SpawnInkDeathBloom(m_hero.CenterX(), m_hero.CenterY());
        } else {
            SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 6, false);
        }
        TriggerShake(5.5f, 0.25f);
        if (deathKind == 2) {
            TriggerHitFlash(IsInkWashMode() ? Color4{0.24f, 0.42f, 0.48f, 0.22f} : Color4{0.42f, 0.85f, 1.0f, 0.30f}, 0.14f);
            TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 0.82f, 0.42f, {0.40f, 0.88f, 1.0f, 1.0f});
        } else {
            TriggerHitFlash(IsInkWashMode() ? Color4{0.84f, 0.20f, 0.12f, 0.22f} : Color4{1.0f, 0.42f, 0.12f, 0.28f}, 0.14f);
            TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 0.82f, 0.42f, {1.0f, 0.46f, 0.16f, 1.0f});
        }
    } else {
        if (IsInkWashMode()) SpawnInkDeathBloom(m_hero.CenterX(), m_hero.CenterY());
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
    m_ink.ResetCombatState();
    m_deaths++;
    if (deathKind == 2) m_deltaElectricDeaths++;
    else if (deathKind == 3) m_deltaFireDeaths++;

    if (m_ink.active) {
        m_audio.PlaySoundEffect("ink_death", 0.85f);
    } else if (sfxName && std::strcmp(sfxName, "death1") == 0) {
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

void World::DebugSnapCameraToHero() {
    const float camZoom = GetEffectiveZoom();
    m_prevEffectiveZoom = camZoom;
    const float viewW = WinPlatform::GetBaseVirtualWidth() / camZoom;
    const float viewH = WinPlatform::GetBaseVirtualHeight() / camZoom;
    m_camX = m_hero.CenterX() - viewW * 0.5f;
    m_camY = m_hero.CenterY() - viewH * 0.5f;
}

void World::CastLaserRay(float ox, float oy, float dx, float dy, float maxDist, float& outX, float& outY) const {
    float bestT = maxDist;
    const float ex = ox + dx * maxDist;
    const float ey = oy + dy * maxDist;
    QuerySolidsInBox(std::min(ox, ex) - 4.0f, std::min(oy, ey) - 4.0f,
                     std::max(ox, ex) + 4.0f, std::max(oy, ey) + 4.0f, m_solidQueryBuf);
    for (size_t idx : m_solidQueryBuf) {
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

void World::TracePuzzleLaser(float ox, float oy, float dx, float dy, float maxDist, bool firing, bool warning, bool puzzleOptical) {
    float cx = ox;
    float cy = oy;
    float cdx = dx;
    float cdy = dy;
    int skipUid = -1;
    const float kDeg45 = kPi * 0.25f;

    auto rayBoxHit = [](float rox, float roy, float rdx, float rdy, float maxT,
                        float bx1, float by1, float bx2, float by2, float& outT) -> bool {
        float tmin = 0.0f, tmax = maxT;
        if (std::fabs(rdx) < 1e-5f) {
            if (rox < bx1 || rox > bx2) return false;
        } else {
            float tx1 = (bx1 - rox) / rdx;
            float tx2 = (bx2 - rox) / rdx;
            if (tx1 > tx2) std::swap(tx1, tx2);
            tmin = std::max(tmin, tx1);
            tmax = std::min(tmax, tx2);
            if (tmin > tmax) return false;
        }
        if (std::fabs(rdy) < 1e-5f) {
            if (roy < by1 || roy > by2) return false;
        } else {
            float ty1 = (by1 - roy) / rdy;
            float ty2 = (by2 - roy) / rdy;
            if (ty1 > ty2) std::swap(ty1, ty2);
            tmin = std::max(tmin, ty1);
            tmax = std::min(tmax, ty2);
            if (tmin > tmax) return false;
        }
        if (tmin >= 0.0f && tmin < maxT) {
            outT = tmin;
            return true;
        }
        return false;
    };

    for (int bounce = 0; bounce < 8; ++bounce) {
        float bestT = maxDist;
        int hitKind = 0; // 0=solid/max, 1=mirror, 2=portal, 3=receiver
        size_t hitIdx = (size_t)-1;

        for (size_t idx : m_solidIndices) {
            const auto& r = m_rects[idx];
            if (!r.active || !r.isSolid) continue;
            if (r.mech == MechType::Laser || r.mech == MechType::Gun || r.mech == MechType::RocketLauncher) continue;
            if (r.uid == skipUid) continue;
            if (bounce == 0 && cx >= r.x1 && cx <= r.x2 && cy >= r.y1 && cy <= r.y2) continue;
            float t = 0.0f;
            if (rayBoxHit(cx, cy, cdx, cdy, bestT, r.x1, r.y1, r.x2, r.y2, t)) {
                bestT = t;
                hitKind = 0;
                hitIdx = idx;
            }
        }

        for (size_t idx : m_mechIndices) {
            const auto& r = m_rects[idx];
            if (!r.active || r.uid == skipUid) continue;
            if (r.typeId == InkTid::kPrismMirror) {
                const int aIdx = ((int)std::round(r.param1)) & 3;
                const float ang = (float)aIdx * kDeg45;
                // Surface tangent = (cos(ang), sin(ang)); normal = (-sin(ang), cos(ang))
                const float nx = -std::sin(ang);
                const float ny = std::cos(ang);
                if (std::fabs(cdx * nx + cdy * ny) < 0.18f) continue; // Parallel graze passes through
                float t = 0.0f;
                if (rayBoxHit(cx, cy, cdx, cdy, bestT, r.x1 + 3.0f, r.y1 + 3.0f, r.x2 - 3.0f, r.y2 - 3.0f, t)) {
                    bestT = t;
                    hitKind = 1;
                    hitIdx = idx;
                }
            } else if (r.typeId == InkTid::kWarpPortal) {
                float t = 0.0f;
                if (rayBoxHit(cx, cy, cdx, cdy, bestT, r.x1 + 6.0f, r.y1 + 6.0f, r.x2 - 6.0f, r.y2 - 6.0f, t)) {
                    bestT = t;
                    hitKind = 2;
                    hitIdx = idx;
                }
            } else if (r.typeId == InkTid::kLaserReceiver) {
                float t = 0.0f;
                if (rayBoxHit(cx, cy, cdx, cdy, bestT, r.x1 + 2.0f, r.y1 + 2.0f, r.x2 - 2.0f, r.y2 - 2.0f, t)) {
                    bestT = t;
                    hitKind = 3;
                    hitIdx = idx;
                }
            }
        }

        float ex = cx + cdx * bestT;
        float ey = cy + cdy * bestT;
        if (hitKind != 0 && hitIdx < m_rects.size()) {
            ex = m_rects[hitIdx].CenterX();
            ey = m_rects[hitIdx].CenterY();
        }
        m_lasers.push_back({ cx, cy, ex, ey, firing, warning, puzzleOptical });

        // Melt any unmelted fire-chain intersected along this live beam segment
        if (firing) {
            for (size_t ci : m_mechIndices) {
                auto& ch = m_rects[ci];
                if (!ch.active || ch.typeId != InkTid::kMeltChain || ch.buttonPressed) continue;
                if (SegmentHitsBox(cx, cy, ex, ey, ch.x1 - 3.0f, ch.y1 - 3.0f, ch.x2 + 3.0f, ch.y2 + 3.0f)) {
                    ch.buttonPressed = true;
                    ch.mechTimer = 0.45f;
                    SpawnInkBurstFx(ch.CenterX(), ch.CenterY(), 48.0f, { 1.0f, 0.56f, 0.16f, 1.0f });
                    m_audio.PlaySoundEffect("ink_break", 0.78f);
                }
            }
        }

        if (hitKind == 1 && hitIdx < m_rects.size()) {
            const auto& m = m_rects[hitIdx];
            const int aIdx = ((int)std::round(m.param1)) & 3;
            const float ang = (float)aIdx * kDeg45;
            const float nx = -std::sin(ang);
            const float ny = std::cos(ang);
            const float dot = cdx * nx + cdy * ny;
            float rx = cdx - 2.0f * dot * nx;
            float ry = cdy - 2.0f * dot * ny;
            const float rlen = std::hypot(rx, ry);
            if (rlen < 1e-4f) break;
            rx /= rlen;
            ry /= rlen;
            // Snap cleanly to nearest 45-deg multiple if within 3 deg so puzzle optics stay razor-sharp
            const float rAng = std::atan2(ry, rx);
            const float snapped = std::round(rAng / kDeg45) * kDeg45;
            if (std::fabs(WrapAngle(rAng - snapped)) < 0.06f) {
                rx = std::cos(snapped);
                ry = std::sin(snapped);
            }
            cx = m.CenterX();
            cy = m.CenterY();
            cdx = rx;
            cdy = ry;
            skipUid = m.uid;
            continue;
        }
        if (hitKind == 2 && hitIdx < m_rects.size()) {
            const auto& src = m_rects[hitIdx];
            const int pairId = (int)std::round(src.param1);
            int dstIdx = -1;
            for (size_t pj : m_mechIndices) {
                if (pj == hitIdx) continue;
                const auto& cand = m_rects[pj];
                if (!cand.active || cand.typeId != InkTid::kWarpPortal) continue;
                if ((int)std::round(cand.param1) == pairId) {
                    dstIdx = (int)pj;
                    break;
                }
            }
            if (dstIdx < 0) break;
            const auto& dst = m_rects[(size_t)dstIdx];
            cx = dst.CenterX();
            cy = dst.CenterY();
            skipUid = dst.uid;
            continue;
        }
        if (hitKind == 3 && hitIdx < m_rects.size()) {
            if (firing) {
                auto& rec = m_rects[hitIdx];
                const bool wasOn = rec.mechOn || rec.buttonPressed;
                rec.mechOn = true;
                rec.mechTimer = 0.24f;
                if (rec.param2 >= 0.5f) rec.buttonPressed = true;
                if (!wasOn) {
                    SpawnInkBurstFx(rec.CenterX(), rec.CenterY(), 46.0f, { 0.16f, 0.88f, 1.0f, 1.0f });
                    m_audio.PlaySoundEffect("ink_parry", 0.72f);
                }
            }
            break;
        }
        break;
    }
}

void World::ResolveInkPuzzleChannels() {
    for (int c = 0; c < 16; ++c) m_ink.puzzleChannels[c] = false;

    for (size_t idx : m_mechIndices) {
        const auto& r = m_rects[idx];
        if (!r.active) continue;
        if (r.typeId == InkTid::kLaserReceiver) {
            if (r.mechOn || r.buttonPressed) {
                const int ch = std::max(1, std::min(15, (int)std::round(r.param1)));
                m_ink.puzzleChannels[ch] = true;
            }
        } else if (r.typeId == InkTid::kWeightPlate) {
            if (r.buttonPressed) {
                const int ch = std::max(1, std::min(15, (int)std::round(r.param1)));
                m_ink.puzzleChannels[ch] = true;
            }
        } else if (r.typeId == InkTid::kMeltChain) {
            if (r.buttonPressed && r.param1 >= 0.5f) {
                const int ch = std::max(1, std::min(15, (int)std::round(r.param1)));
                m_ink.puzzleChannels[ch] = true;
            }
        } else if (r.typeId == InkTid::kSwitchPad) {
            if (r.buttonPressed && r.param2 >= 0.5f) {
                const int ch = std::max(1, std::min(15, (int)std::round(r.param2)));
                m_ink.puzzleChannels[ch] = true;
            }
        }
    }

    for (size_t idx : m_mechIndices) {
        auto& r = m_rects[idx];
        if (!r.active) continue;
        if (r.typeId == InkTid::kSwitchGate && r.param2 >= 0.5f) {
            const int ch = std::max(1, std::min(15, (int)std::round(r.param2)));
            const bool chOn = m_ink.puzzleChannels[ch];
            const bool wantSolid = (r.param1 >= 0.0f) ? !chOn : chOn;
            if (r.isSolid != wantSolid) {
                if (!wantSolid || !Overlaps(m_hero.x1 + 1.0f, m_hero.y1 + 1.0f, m_hero.x2 - 1.0f, m_hero.y2 - 1.0f,
                                            r.x1, r.y1, r.x2, r.y2)) {
                    r.isSolid = wantSolid;
                    if (!wantSolid) {
                        if (m_standingRectIdx == (int)idx) m_standingRectIdx = -1;
                        if (m_wallRectIdx == (int)idx) m_wallRectIdx = -1;
                    }
                    SpawnInkBurstFx(r.CenterX(), r.CenterY(), 44.0f,
                                    wantSolid ? Color4{ 1.0f, 0.30f, 0.36f, 0.92f } : Color4{ 0.16f, 0.88f, 1.0f, 0.96f });
                    m_audio.PlaySoundEffect("ink_break", 0.52f);
                }
            }
        } else if (r.typeId == InkTid::kHiddenBridge) {
            const int ch = (r.param1 >= 0.5f) ? std::max(1, std::min(15, (int)std::round(r.param1))) : 0;
            const bool chOn = (ch >= 1) ? m_ink.puzzleChannels[ch] : m_switchActivated;
            const bool wantSolid = (r.param2 >= 0.5f) ? !chOn : chOn;
            if (wantSolid && !r.isSolid) {
                if (!Overlaps(m_hero.x1 + 1.0f, m_hero.y1 + 1.0f, m_hero.x2 - 1.0f, m_hero.y2 - 1.0f,
                              r.x1, r.y1, r.x2, r.y2)) {
                    r.isSolid = true;
                    r.mechOn = true;
                    SpawnInkBurstFx(r.CenterX(), r.CenterY(), 36.0f, { 0.32f, 0.96f, 0.78f, 0.92f });
                    m_audio.PlaySoundEffect("ink_lantern", 0.50f);
                }
            } else if (!wantSolid && r.isSolid) {
                r.isSolid = false;
                r.mechOn = false;
                if (m_standingRectIdx == (int)idx) m_standingRectIdx = -1;
                if (m_wallRectIdx == (int)idx) m_wallRectIdx = -1;
            }
        } else if (r.typeId == InkTid::kUpdraftVent && r.param2 >= 1.5f) {
            const int ch = std::max(1, std::min(15, (int)std::round(r.param2)));
            r.mechOn = m_ink.puzzleChannels[ch];
        } else if (r.typeId == InkTid::kGravityField) {
            if (r.param1 >= 0.5f) {
                const int ch = std::max(1, std::min(15, (int)std::round(r.param1)));
                r.mechOn = m_ink.puzzleChannels[ch];
            } else {
                r.mechOn = true;
            }
        } else if (r.typeId == InkTid::kYinYangStele) {
            r.mechOn = (m_ink.yinYangPhase == 1);
        } else if (r.typeId == InkTid::kYinYangBlock) {
            const int blkPhase = (r.param1 >= 0.5f) ? 1 : 0;
            const bool wantSolid = (blkPhase == m_ink.yinYangPhase);
            if (wantSolid && !r.isSolid) {
                if (!Overlaps(m_hero.x1 + 1.0f, m_hero.y1 + 1.0f, m_hero.x2 - 1.0f, m_hero.y2 - 1.0f,
                              r.x1, r.y1, r.x2, r.y2)) {
                    r.isSolid = true;
                    r.mechOn = true;
                }
            } else if (!wantSolid && r.isSolid) {
                r.isSolid = false;
                r.mechOn = false;
                if (m_standingRectIdx == (int)idx) m_standingRectIdx = -1;
                if (m_wallRectIdx == (int)idx) m_wallRectIdx = -1;
            }
        }
    }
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

void World::Update(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld,
                   bool specialPressed, bool attackPressed, float attackAngleRad, bool attackHasAngle) {
    // Latch jumpPressed, specialPressed & attackPressed BEFORE hitstop and fixed-step accumulator so inputs are never dropped!
    if (!m_hero.dead && !m_levelComplete) {
        if (jumpPressed) {
            m_queuedJumpPress = true;
        }
        if (specialPressed) {
            m_queuedSpecialPress = true;
        }
        if (attackPressed) {
            m_ink.queuedAttackPress = true;
            m_ink.queuedAttackAngle = attackAngleRad;
            m_ink.queuedAttackHasAngle = attackHasAngle;
        }
    }

    // Boss Kill Climax real-time countdown -> triggers Ultimate Gold Seal clear screen
    if (m_ink.active && m_ink.boss.active && m_ink.boss.state == InkBossState::Dying) {
        m_ink.boss.killFlashTimer = std::max(0.0f, m_ink.boss.killFlashTimer - dt);
        UpdateInkCombatIntensity(dt);
        if (m_ink.boss.killFlashTimer <= 0.0f && !m_levelComplete) {
            m_ink.boss.active = false;
            m_levelComplete = true;
            m_completeTimer = 0.0f;
            RecordGhostSample();
            m_audio.PlaySoundEffect("ink_seal", 0.98f);
        }
        return;
    }
    UpdateInkCombatIntensity(dt);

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
        const float curZoom = GetEffectiveZoom();
        if (m_prevEffectiveZoom > 0.01f && std::fabs(curZoom - m_prevEffectiveZoom) > 0.0001f) {
            const float bW = WinPlatform::GetBaseVirtualWidth();
            const float bH = WinPlatform::GetBaseVirtualHeight();
            m_camX += (bW / m_prevEffectiveZoom - bW / curZoom) * 0.5f;
            m_camY += (bH / m_prevEffectiveZoom - bH / curZoom) * 0.5f;
        }
        m_prevEffectiveZoom = curZoom;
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
    if (m_ink.dashFlash > 0.0f) {
        m_ink.dashFlash = std::max(0.0f, m_ink.dashFlash - dt * 5.2f);
    }
    if (m_ink.zoomTarget > 0.0f) {
        m_ink.zoomTarget *= std::exp(-10.0f * dt);
        if (m_ink.zoomTarget < 0.0004f) m_ink.zoomTarget = 0.0f;
    }
    if (std::fabs(m_ink.zoomTarget - m_ink.zoomPulse) > 0.0002f) {
        m_ink.zoomPulse += (m_ink.zoomTarget - m_ink.zoomPulse) * (1.0f - std::exp(-20.0f * dt));
    } else {
        m_ink.zoomPulse = m_ink.zoomTarget;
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

    // Update calligraphy ink splatters, brush marks, blooming ink deaths & hero cinnabar scarf
    if (m_inkWallTimer > 0.0f) m_inkWallTimer = std::max(0.0f, m_inkWallTimer - simDt);
    if (m_inkRunTimer > 0.0f) m_inkRunTimer = std::max(0.0f, m_inkRunTimer - simDt);
    if (m_ink.active && !m_hero.dead && (m_hero.onGround || m_hero.onCeiling) &&
        std::fabs(m_hero.vx) > 170.0f && m_inkRunTimer <= 0.0f) {
        m_inkRunTimer = 0.065f;
        if (m_inkMarks.size() >= 160) m_inkMarks.erase(m_inkMarks.begin());
        InkMark sp;
        sp.kind = 0;
        sp.x = m_hero.CenterX() + (m_hero.vx > 0.0f ? -4.0f : 4.0f);
        sp.y = (m_hero.onCeiling ? m_hero.y1 : m_hero.y2) - (m_hero.onCeiling ? -1.0f : 1.0f);
        sp.vx = -m_hero.vx * RandRange(0.08f, 0.18f);
        sp.vy = (m_hero.onCeiling ? 1.0f : -1.0f) * RandRange(18.0f, 46.0f);
        sp.w = RandRange(2.0f, 4.2f);
        sp.h = RandRange(1.4f, 2.8f);
        sp.angleDeg = RandRange(0.0f, 180.0f);
        sp.life = sp.maxLife = RandRange(0.28f, 0.52f);
        sp.growT = 0.05f;
        sp.color = { 0.08f, 0.09f, 0.08f, 0.72f };
        m_inkMarks.push_back(sp);
    }
    for (size_t i = 0; i < m_inkMarks.size();) {
        InkMark& im = m_inkMarks[i];
        im.life -= simDt;
        if (im.life <= 0.0f) {
            m_inkMarks[i] = m_inkMarks.back();
            m_inkMarks.pop_back();
            continue;
        }
        if (im.kind == 4) {
            im.vy += 420.0f * simDt;
        } else if (im.kind == 0 && (std::fabs(im.vx) > 0.1f || std::fabs(im.vy) > 0.1f)) {
            im.vy += 380.0f * simDt;
        } else if (im.kind == 3) {
            im.vx *= (1.0f - std::min(0.9f, 2.2f * simDt));
            im.vy *= (1.0f - std::min(0.9f, 2.2f * simDt));
        }
        im.x += im.vx * simDt;
        im.y += im.vy * simDt;
        ++i;
    }
    UpdateHeroScarf(simDt);
    for (size_t i = 0; i < m_ink.bursts.size();) {
        m_ink.bursts[i].life -= simDt;
        if (m_ink.bursts[i].life <= 0.0f) {
            m_ink.bursts[i] = m_ink.bursts.back();
            m_ink.bursts.pop_back();
            continue;
        }
        ++i;
    }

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
            RestartLevel(false);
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
        bool aPress = m_ink.queuedAttackPress;
        float aAngle = m_ink.queuedAttackAngle;
        bool aHasAngle = m_ink.queuedAttackHasAngle;
        m_queuedJumpPress = false;
        m_queuedSpecialPress = false;
        m_ink.queuedAttackPress = false;
        m_ink.queuedAttackAngle = 0.0f;
        m_ink.queuedAttackHasAngle = false;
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
            StepFixed(subDt, moveLeft, moveRight, jPress, jumpHeld, sPress, aPress, aAngle, aHasAngle);
            jPress = false;
            sPress = false;
            aPress = false;
            if (m_hero.dead || m_levelComplete ||
                (m_ink.active && m_ink.boss.active && m_ink.boss.state == InkBossState::Dying)) break;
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
                    if (IsInkWashMode()) {
                        SpawnInkDashBrush(m_hero.CenterX(), m_hero.CenterY(), m_hero.vx + m_hero.dashVx, m_hero.vy + m_hero.dashVy);
                    } else {
                        SpawnHeroAfterimage(tint, true);
                    }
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
        float zLerp = 1.0f - std::exp(-14.0f * dt);
        m_displayZoom += (m_cameraZoom - m_displayZoom) * zLerp;
        if (std::fabs(m_cameraZoom - m_displayZoom) <= 0.0005f) m_displayZoom = m_cameraZoom;
    }
    const float camZoom = GetEffectiveZoom();
    if (m_prevEffectiveZoom > 0.01f && std::fabs(camZoom - m_prevEffectiveZoom) > 0.0001f) {
        const float bW = WinPlatform::GetBaseVirtualWidth();
        const float bH = WinPlatform::GetBaseVirtualHeight();
        m_camX += (bW / m_prevEffectiveZoom - bW / camZoom) * 0.5f;
        m_camY += (bH / m_prevEffectiveZoom - bH / camZoom) * 0.5f;
    }
    m_prevEffectiveZoom = camZoom;
    float viewW = WinPlatform::GetBaseVirtualWidth() / camZoom;
    float viewH = WinPlatform::GetBaseVirtualHeight() / camZoom;
    // Exact DrawQuestMode (0x86fb2..0x87046): smooth velocity-based camera lead (0.16 * vx, 0.10 * vy)
    float lookX = std::max(-60.0f, std::min(60.0f, m_hero.vx * 0.16f + (m_hero.facingRight ? 18.0f : -18.0f)));
    float lookY = std::max(-48.0f, std::min(48.0f, m_hero.vy * 0.10f));
    float targetCamX = interpCX + lookX - viewW * 0.5f;
    float targetCamY = interpCY + lookY - viewH * 0.5f;
    if (m_ink.active && m_ink.boss.active && m_ink.boss.state != InkBossState::Dying) {
        lookX = std::max(-24.0f, std::min(24.0f, m_hero.vx * 0.08f + (m_hero.facingRight ? 6.0f : -6.0f)));
        const float arenaMidX = (m_ink.boss.arenaLeft + m_ink.boss.arenaRight) * 0.5f;
        targetCamX = (interpCX * 0.65f + arenaMidX * 0.35f) + lookX - viewW * 0.5f;
    }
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

        // Respawn inactive Balloon, Bubble, and Cyber-Ink respawning parkour nodes/walls/tiles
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
            } else if (InkMechCatalog::IsRespawningInkTid(r.typeId)) {
                r.respawnTimer -= dt;
                if (r.respawnTimer <= 0.0f) {
                    if (r.typeId == InkTid::kPogoNode || r.typeId == InkTid::kDashCrystal) {
                        r.active = true;
                        r.visible = true;
                        r.respawnTimer = 0.0f;
                        const Color4 burstCol = (r.typeId == InkTid::kDashCrystal || r.typeId == InkTid::kPogoNode)
                                              ? Color4{ 0.18f, 0.98f, 0.36f, 0.82f }
                                              : Color4{ 0.14f, 0.98f, 1.0f, 0.72f };
                        SpawnInkBurstFx(r.CenterX(), r.CenterY(), 26.0f, burstCol);
                    } else if (!Overlaps(m_hero.x1, m_hero.y1, m_hero.x2, m_hero.y2, r.x1, r.y1, r.x2, r.y2)) {
                        r.active = true;
                        r.isSolid = true;
                        r.visible = true;
                        r.crumbleTimer = -1.0f;
                        r.buttonPressed = false;
                        r.respawnTimer = 0.0f;
                    }
                }
            } else if (r.typeId == InkTid::kTalismanSpirit && r.param2 > 0.5f) {
                r.respawnTimer -= dt;
                if (r.respawnTimer <= 0.0f) {
                    r.active = true;
                    r.visible = true;
                    r.respawnTimer = 0.0f;
                    r.mechTimer = 0.9f;
                    SpawnInkBurstFx(r.CenterX(), r.CenterY(), 34.0f, { 0.98f, 0.28f, 0.16f, 0.88f });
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

                if (std::fabs(r.orbitSpeed) > 0.001f && std::fabs(r.orbitRadius) > 0.5f) {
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
                m_audio.PlaySoundEffect(m_ink.active ? "ink_break" : ((std::rand() & 1) ? "brick_cleave_v2" : "brick_cleave_v1"),
                                        m_ink.active ? 0.82f : 1.0f);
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

        if (r.mech != MechType::Gun && r.mech != MechType::RocketLauncher &&
            r.typeId != 902 && r.typeId != 907 && r.typeId != 912 && r.typeId != 913 &&
            !(r.typeId >= InkTid::kPogoSaw && r.typeId <= InkTid::kInkTide)) {
            r.mechTimer += dt;
        }

        // Cyber-Ink Stage Checkpoint Beacon (tid=921)
        if (r.typeId == InkTid::kCheckpoint) {
            if (!r.buttonPressed && !m_hero.dead &&
                Overlaps(m_hero.x1, m_hero.y1, m_hero.x2, m_hero.y2,
                         r.x1 - 6.0f, r.y1 - 8.0f, r.x2 + 6.0f, r.y2 + 4.0f)) {
                r.buttonPressed = true;
                m_ink.stageCpActive = true;
                m_ink.stageCpUid = r.uid;
                m_ink.stageCpX = r.CenterX() - m_hero.Width() * 0.5f;
                m_ink.stageCpY = r.y2 - m_hero.Height();
                m_ink.stageCpSwitch = m_switchActivated;
                m_ink.stageCpCollectedUids.clear();
                m_ink.stageCpActivatedUids.clear();
                for (const auto& cr : m_rects) {
                    if (cr.kind == RectKind::Collectible && cr.collected) {
                        m_ink.stageCpCollectedUids.push_back(cr.uid);
                    }
                    if (cr.typeId == InkTid::kCheckpoint && cr.buttonPressed) {
                        m_ink.stageCpActivatedUids.push_back(cr.uid);
                    }
                }
                SpawnInkBurstFx(r.CenterX(), r.y1 + 12.0f, 52.0f, { 1.0f, 0.86f, 0.32f, 1.0f });
                if (m_vfxEnabled) {
                    TriggerShockwave(r.CenterX(), r.y1 + 12.0f, 0.30f, 0.24f, { 1.0f, 0.86f, 0.32f, 1.0f });
                }
                m_audio.PlaySoundEffect("ink_parry", 0.88f);
            }
            continue;
        }
        if (r.typeId == InkTid::kRetractSpikes) {
            const float period = (r.param1 > 0.4f) ? r.param1 : 2.2f;
            float phase = std::fmod(m_physTime / period + r.orbitPhase, 1.0f);
            if (phase < 0.0f) phase += 1.0f;
            // 0.00..0.41 safe retracted (~0.90s), 0.41..0.61 glowing telegraph (~0.44s), 0.61..1.00 extended lethal (~0.86s)
            r.mechOn = (phase >= 0.61f);
            r.mechTimer = phase;
            continue;
        }
        if (r.typeId == InkTid::kDashCrystal) {
            if (!m_hero.dead &&
                Overlaps(m_hero.x1, m_hero.y1, m_hero.x2, m_hero.y2,
                         r.x1 - 4.0f, r.y1 - 4.0f, r.x2 + 4.0f, r.y2 + 4.0f) &&
                (!m_hero.onGround || m_ink.dashCharges < 1 || m_hero.jumpsRemaining < GetMaxAirJumps())) {
                m_ink.dashCharges = 1;
                m_ink.dashCooldown = 0.0f;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_hero.didDoubleJump = false;
                r.active = false;
                r.visible = true;
                r.respawnTimer = (r.param1 > 0.2f) ? r.param1 : 2.2f;
                SpawnInkBurstFx(r.CenterX(), r.CenterY(), 40.0f, { 0.18f, 0.98f, 0.36f, 1.0f });
                if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.022f);
                m_audio.PlaySoundEffect("ink_lantern", 0.78f);
                m_audio.PlaySoundEffect("ink_parry", 0.48f);
            }
            continue;
        }
        if (r.typeId == InkTid::kRhythmBlock) {
            const float period = (r.param1 > 0.4f) ? r.param1 : 2.6f;
            float phase = std::fmod(m_physTime / period + r.orbitPhase, 1.0f);
            if (phase < 0.0f) phase += 1.0f;
            const bool isGroupB = (r.param2 >= 0.5f);
            const bool wantSolid = isGroupB ? (phase >= 0.5f) : (phase < 0.5f);
            if (wantSolid && !r.isSolid) {
                // Celeste-style anti-crush: defer solidification until hero exits interior
                if (!Overlaps(m_hero.x1 + 1.0f, m_hero.y1 + 1.0f, m_hero.x2 - 1.0f, m_hero.y2 - 1.0f,
                              r.x1, r.y1, r.x2, r.y2)) {
                    r.isSolid = true;
                    r.mechOn = true;
                    SpawnInkBurstFx(r.CenterX(), r.CenterY(), 28.0f,
                                    isGroupB ? Color4{ 1.0f, 0.28f, 0.66f, 0.55f } : Color4{ 0.14f, 0.94f, 1.0f, 0.55f });
                }
            } else if (!wantSolid && r.isSolid) {
                r.isSolid = false;
                r.mechOn = false;
                if (m_standingRectIdx == (int)i) m_standingRectIdx = -1;
                if (m_wallRectIdx == (int)i) m_wallRectIdx = -1;
            }
            r.mechTimer = isGroupB ? std::fmod(phase + 0.5f, 1.0f) : phase;
            continue;
        }
        if (r.typeId == InkTid::kFlipPlatform) {
            if (r.param1 > 0.1f) {
                const float period = std::max(1.2f, r.param1);
                float phase = std::fmod(m_physTime / period + r.orbitPhase, 1.0f);
                if (phase < 0.0f) phase += 1.0f;
                const bool wantFlipped = (phase >= 0.58f);
                r.mechTimer = phase;
                if (wantFlipped) {
                    if (!r.mechOn) {
                        r.mechOn = true;
                        r.isSolid = false;
                        if (m_standingRectIdx == (int)i) m_standingRectIdx = -1;
                        if (m_wallRectIdx == (int)i) m_wallRectIdx = -1;
                        m_audio.PlaySoundEffect("ink_clash", 0.42f);
                    }
                } else {
                    r.mechOn = false;
                    if (!r.isSolid && !Overlaps(m_hero.x1 + 1.0f, m_hero.y1 + 1.0f, m_hero.x2 - 1.0f, m_hero.y2 - 1.0f,
                                                r.x1, r.y1, r.x2, r.y2)) {
                        r.isSolid = true;
                    }
                }
            } else {
                const float holdDur = (r.param2 > 0.15f) ? r.param2 : 0.58f;
                if (!r.mechOn && r.crumbleTimer > 0.0f) {
                    r.crumbleTimer -= dt;
                    r.mechTimer = std::max(0.0f, std::min(1.0f, 1.0f - (r.crumbleTimer / holdDur)));
                    if (r.crumbleTimer <= 0.0f) {
                        r.mechOn = true;
                        r.isSolid = false;
                        r.crumbleTimer = -1.0f;
                        r.respawnTimer = 1.85f;
                        r.mechTimer = 1.0f;
                        if (m_standingRectIdx == (int)i) m_standingRectIdx = -1;
                        if (m_wallRectIdx == (int)i) m_wallRectIdx = -1;
                        m_audio.PlaySoundEffect("ink_clash", 0.55f);
                        SpawnInkBurstFx(r.CenterX(), r.CenterY(), 28.0f, { 0.88f, 0.36f, 1.0f, 0.90f });
                    }
                } else if (r.mechOn) {
                    r.respawnTimer -= dt;
                    if (r.respawnTimer <= 0.0f) {
                        r.mechOn = false;
                        r.respawnTimer = 0.0f;
                        r.mechTimer = 0.0f;
                        if (!Overlaps(m_hero.x1 + 1.0f, m_hero.y1 + 1.0f, m_hero.x2 - 1.0f, m_hero.y2 - 1.0f,
                                      r.x1, r.y1, r.x2, r.y2)) {
                            r.isSolid = true;
                        }
                    }
                } else if (!r.isSolid) {
                    if (!Overlaps(m_hero.x1 + 1.0f, m_hero.y1 + 1.0f, m_hero.x2 - 1.0f, m_hero.y2 - 1.0f,
                                  r.x1, r.y1, r.x2, r.y2)) {
                        r.isSolid = true;
                    }
                }
            }
            continue;
        }
        if (r.typeId == InkTid::kBumperOrb) {
            if (r.mechTimer > 0.0f) r.mechTimer = std::max(0.0f, r.mechTimer - dt);
            if (!m_hero.dead && r.portalCooldown <= 0.0f) {
                const float dx = m_hero.CenterX() - r.centerX;
                const float dy = m_hero.CenterY() - r.centerY;
                const float trigR = std::min(r.Width(), r.Height()) * 0.5f + 11.0f;
                if (dx * dx + dy * dy <= trigR * trigR) {
                    const float dist = std::hypot(dx, dy);
                    const float nx = (dist > 0.1f) ? (dx / dist) : 0.0f;
                    const float ny = (dist > 0.1f) ? (dy / dist) : -1.0f;
                    const float spd = (r.param1 > 100.0f) ? r.param1 : 420.0f;
                    const float upBias = r.param2;
                    m_hero.vx = nx * spd;
                    m_hero.vy = std::min(ny * spd - upBias, -180.0f);
                    m_hero.jumpHoldTimer = -1.0f;
                    m_hero.forcedJumpTimer = 0.0f;
                    m_hero.onGround = false;
                    m_hero.onGroundSubsteps = 0;
                    m_hero.didDoubleJump = false;
                    m_hero.saltoRemaining = 0.0f;
                    m_hero.jumpsRemaining = GetMaxAirJumps();
                    m_ink.dashCharges = 1;
                    m_ink.dashCooldown = 0.0f;
                    m_ink.dashTimer = 0.0f;
                    m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.10f);
                    r.portalCooldown = 0.24f;
                    r.mechTimer = 0.22f;
                    TriggerSquash(1.26f, 0.78f);
                    SpawnInkBurstFx(r.CenterX(), r.CenterY(), 50.0f, { 1.0f, 0.72f, 0.20f, 1.0f });
                    if (m_vfxEnabled) {
                        TriggerShockwave(r.CenterX(), r.CenterY(), 0.28f, 0.22f, { 1.0f, 0.72f, 0.20f, 1.0f });
                    }
                    if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.022f);
                    m_audio.PlaySoundEffect("ink_parry", 0.85f);
                    m_audio.PlaySoundEffect("ink_jump", 0.90f);
                }
            }
            continue;
        }
        if (r.typeId == InkTid::kParryTarget) {
            if (r.mechTimer > 0.0f) r.mechTimer = std::max(0.0f, r.mechTimer - dt);
            continue;
        }

        // Cyber-Ink Precision Parkour Mechanisms (tid 914..920)
        if (r.typeId == InkTid::kPogoSaw || r.typeId == InkTid::kPogoNode || r.typeId == InkTid::kSlashLever) {
            continue;
        }
        if (r.typeId == InkTid::kArmoredPogoDrone) {
            if (r.mechTimer > 0.0f) r.mechTimer = std::max(0.0f, r.mechTimer - dt);
            continue;
        }
        if (r.typeId == InkTid::kCrumbleWall) {
            if (r.crumbleTimer > 0.0f) {
                r.crumbleTimer -= dt;
                if (r.crumbleTimer <= 0.0f) {
                    r.active = false;
                    r.isSolid = false;
                    r.visible = true;
                    r.crumbleTimer = -1.0f;
                    r.respawnTimer = (r.param2 > 0.2f) ? r.param2 : 3.0f;
                    if (m_wallRectIdx == (int)i) {
                        m_wallRectIdx = -1;
                        m_hero.onWallLeft = false;
                        m_hero.onWallRight = false;
                        m_hero.onWallSlideSubsteps = 0;
                    }
                    SpawnBrickDebris(r);
                    SpawnInkBurstFx(r.CenterX(), r.CenterY(), 42.0f, { 0.24f, 0.96f, 1.0f, 0.92f });
                    m_audio.PlaySoundEffect("ink_break", 0.74f);
                }
            }
            continue;
        }
        if (r.typeId == InkTid::kUpdraftVent) {
            if (r.param2 < 1.5f) {
                r.mechOn = (std::fabs(r.param2) < 0.5f) ? true
                         : ((r.param2 > 0.0f) ? m_switchActivated : !m_switchActivated);
            }
            continue;
        }
        // Modular Puzzle Suite (tid 937..944)
        if (r.typeId == InkTid::kPrismMirror || r.typeId == InkTid::kYinYangStele) {
            if (r.mechTimer > 0.0f) r.mechTimer = std::max(0.0f, r.mechTimer - dt);
            continue;
        }
        if (r.typeId == InkTid::kLaserReceiver) {
            if (r.mechTimer > 0.0f) {
                r.mechTimer = std::max(0.0f, r.mechTimer - dt);
                if (r.mechTimer <= 0.0f && !r.buttonPressed) r.mechOn = false;
            } else if (!r.buttonPressed) {
                r.mechOn = false;
            }
            continue;
        }
        if (r.typeId == InkTid::kMeltChain) {
            if (r.mechTimer > 0.0f) r.mechTimer = std::max(0.0f, r.mechTimer - dt);
            continue;
        }
        if (r.typeId == InkTid::kYinYangBlock || r.typeId == InkTid::kHiddenBridge ||
            r.typeId == InkTid::kGravityField || r.typeId == InkTid::kBoss12) {
            continue; // Updated atomically in ResolveInkPuzzleChannels() / UpdateInkBoss()
        }
        if (r.typeId == InkTid::kInkTide) {
            // Boiling Cyber-Ink Flood (0=Rising Vertical Escape, 1=Advancing Horizontal Escape)
            if (!r.mechOn && !m_hero.dead && !m_levelComplete &&
                std::hypot(m_hero.CenterX() - m_hero.spawnX1, m_hero.CenterY() - m_hero.spawnY1) > 26.0f) {
                r.mechOn = true;
            }
            if (r.mechOn && !m_levelComplete) {
                const bool horiz = (r.param1 >= 0.5f);
                const float spd = (r.param2 > 1.0f) ? r.param2 : (horiz ? 155.0f : 72.0f);
                if (!horiz) {
                    const float stopY = (std::fabs(r.orbitPhase) > 1.0f) ? r.orbitPhase : (r.spawnY1 - 1400.0f);
                    r.y1 = std::max(stopY, r.y1 - spd * dt);
                    r.rawY1 = r.y1;
                    r.centerY = (r.y1 + r.y2) * 0.5f;
                    if (!m_hero.dead &&
                        m_hero.x2 > r.x1 && m_hero.x1 < r.x2 &&
                        m_hero.y2 - 5.0f > r.y1 && m_hero.y1 < r.y2) {
                        KillHero("ink_death", 1);
                    }
                } else {
                    const float stopX = (r.orbitPhase > r.spawnX2) ? r.orbitPhase : (r.spawnX2 + 2600.0f);
                    r.x2 = std::min(stopX, r.x2 + spd * dt);
                    r.rawX2 = r.x2;
                    r.centerX = (r.x1 + r.x2) * 0.5f;
                    if (!m_hero.dead &&
                        m_hero.y2 > r.y1 && m_hero.y1 < r.y2 &&
                        m_hero.x1 + 5.0f < r.x2 && m_hero.x2 > r.x1) {
                        KillHero("ink_death", 1);
                    }
                }
            }
            continue;
        }
        if (r.typeId == InkTid::kPushBlock) {
            bool suspended = false;
            for (size_t ci : m_mechIndices) {
                const auto& ch = m_rects[ci];
                if (!ch.active || ch.typeId != InkTid::kMeltChain || ch.buttonPressed) continue;
                if (std::fabs(ch.CenterX() - r.CenterX()) <= (r.Width() * 0.5f + 10.0f) &&
                    ch.y2 >= r.y1 - 18.0f && ch.y1 <= r.y1 + 8.0f) {
                    suspended = true;
                    break;
                }
            }
            if (suspended) {
                r.vx = 0.0f;
                r.vy = 0.0f;
            } else {
                // Check if Iron Seal Block is inside an active Anti-Gravity Field (falls UPWARD onto ceilings!)
                bool inGravField = false;
                for (size_t gi : m_mechIndices) {
                    const auto& gf = m_rects[gi];
                    if (!gf.active || gf.typeId != InkTid::kGravityField || !gf.mechOn) continue;
                    if (Overlaps(r.x1 + 3.0f, r.y1 + 3.0f, r.x2 - 3.0f, r.y2 - 3.0f, gf.x1, gf.y1, gf.x2, gf.y2)) {
                        inGravField = true;
                        break;
                    }
                }
                const float blkGDir = inGravField ? -1.0f : 1.0f;
                r.vy = std::max(-540.0f, std::min(540.0f, r.vy + 920.0f * blkGDir * dt));
                const float fric = 500.0f * dt;
                if (r.vx > 0.0f) r.vx = std::max(0.0f, r.vx - fric);
                else if (r.vx < 0.0f) r.vx = std::min(0.0f, r.vx + fric);

                const float bw = r.Width();
                const float bh = r.Height();
                float nx1 = r.x1 + r.vx * dt;
                float ny1 = r.y1;
                if (std::fabs(r.vx) > 0.01f) {
                    for (size_t sj : m_solidIndices) {
                        if (sj == i || !m_rects[sj].active || !m_rects[sj].isSolid) continue;
                        const auto& s = m_rects[sj];
                        if (!Overlaps(nx1, ny1 + 1.0f, nx1 + bw, ny1 + bh - 1.0f, s.x1, s.y1, s.x2, s.y2)) continue;
                        // Allow smooth step onto flush floor OR inverted ceiling weight plates (<= 11px high)
                        if (s.typeId == InkTid::kWeightPlate && !s.flipY && (ny1 + bh - s.y1) <= 11.5f) {
                            ny1 = s.y1 - bh;
                            continue;
                        }
                        if (s.typeId == InkTid::kWeightPlate && s.flipY && (s.y2 - ny1) <= 11.5f) {
                            ny1 = s.y2;
                            continue;
                        }
                        if (r.vx > 0.0f) nx1 = s.x1 - bw;
                        else nx1 = s.x2;
                        r.vx = 0.0f;
                    }
                }
                float nextY1 = ny1 + r.vy * dt;
                for (size_t sj : m_solidIndices) {
                    if (sj == i || !m_rects[sj].active || !m_rects[sj].isSolid) continue;
                    const auto& s = m_rects[sj];
                    if (!Overlaps(nx1 + 1.0f, nextY1, nx1 + bw - 1.0f, nextY1 + bh, s.x1, s.y1, s.x2, s.y2)) continue;
                    if (r.vy >= 0.0f) {
                        nextY1 = s.y1 - bh;
                        if (r.vy > 180.0f) {
                            SpawnInkBurstFx(nx1 + bw * 0.5f, nextY1 + bh, 32.0f, { 0.85f, 0.78f, 0.56f, 0.82f });
                            m_audio.PlaySoundEffect("ink_land", 0.65f);
                        }
                        r.vy = 0.0f;
                    } else {
                        nextY1 = s.y2;
                        if (r.vy < -180.0f) {
                            SpawnInkBurstFx(nx1 + bw * 0.5f, nextY1, 32.0f, { 0.72f, 0.52f, 1.0f, 0.86f });
                            m_audio.PlaySoundEffect("ink_land", 0.65f);
                        }
                        r.vy = 0.0f;
                    }
                }
                r.SetPosition(nx1, nextY1);

                // Anti-crush gentle hero push-out if a falling/sliding block overlaps hero
                if (!m_hero.dead &&
                    Overlaps(m_hero.x1 + 1.0f, m_hero.y1 + 1.0f, m_hero.x2 - 1.0f, m_hero.y2 - 1.0f,
                             r.x1, r.y1, r.x2, r.y2)) {
                    const float hw = m_hero.Width();
                    const float hh = m_hero.Height();
                    if (m_hero.CenterY() <= r.CenterY()) {
                        m_hero.y1 = r.y1 - hh;
                        m_hero.y2 = r.y1;
                    } else if (m_hero.CenterX() < r.CenterX()) {
                        m_hero.x1 = r.x1 - hw;
                        m_hero.x2 = r.x1;
                    } else {
                        m_hero.x1 = r.x2;
                        m_hero.x2 = r.x2 + hw;
                    }
                }

                // Teleport push block through paired 911 Warp Portals!
                if (r.portalCooldown <= 0.0f) {
                    for (size_t pi : m_mechIndices) {
                        const auto& src = m_rects[pi];
                        if (!src.active || src.typeId != InkTid::kWarpPortal) continue;
                        if (!Overlaps(r.x1 + 4.0f, r.y1 + 4.0f, r.x2 - 4.0f, r.y2 - 4.0f,
                                      src.x1 + 4.0f, src.y1 + 4.0f, src.x2 - 4.0f, src.y2 - 4.0f)) continue;
                        const int pairId = (int)std::round(src.param1);
                        for (size_t pj : m_mechIndices) {
                            if (pj == pi) continue;
                            const auto& dst = m_rects[pj];
                            if (!dst.active || dst.typeId != InkTid::kWarpPortal) continue;
                            if ((int)std::round(dst.param1) != pairId) continue;
                            r.SetPosition(dst.CenterX() - bw * 0.5f, dst.CenterY() - bh * 0.5f);
                            // If warped upward into an aerial drop portal, damp horizontal drift so block drops cleanly onto target plate below
                            if (dst.CenterY() < src.CenterY() - 24.0f) {
                                r.vx *= 0.12f;
                                r.vy = std::max(0.0f, r.vy);
                            }
                            r.portalCooldown = 0.60f;
                            SpawnInkBurstFx(src.CenterX(), src.CenterY(), 46.0f, { 0.14f, 0.94f, 1.0f, 0.96f });
                            SpawnInkBurstFx(dst.CenterX(), dst.CenterY(), 50.0f, { 0.14f, 0.94f, 1.0f, 0.96f });
                            m_audio.PlaySoundEffect("ink_parry", 0.72f);
                            break;
                        }
                        break;
                    }
                }
            }
            continue;
        }
        if (r.typeId == InkTid::kWeightPlate) {
            bool pressed = false;
            const float ty1 = r.flipY ? r.y1 : (r.y1 - 8.0f);
            const float ty2 = r.flipY ? (r.y2 + 8.0f) : (r.y2 + 2.0f);
            if (!m_hero.dead &&
                Overlaps(m_hero.x1 + 1.0f, m_hero.y1 - 3.0f, m_hero.x2 - 1.0f, m_hero.y2 + 3.0f,
                         r.x1 - 2.0f, ty1, r.x2 + 2.0f, ty2)) {
                pressed = true;
            }
            if (!pressed) {
                for (size_t bi : m_mechIndices) {
                    const auto& b = m_rects[bi];
                    if (!b.active || b.typeId != InkTid::kPushBlock) continue;
                    if (Overlaps(b.x1 + 1.0f, b.y1 - 3.0f, b.x2 - 1.0f, b.y2 + 3.0f,
                                 r.x1 - 3.0f, ty1, r.x2 + 3.0f, ty2)) {
                        pressed = true;
                        break;
                    }
                }
            }
            if (pressed && !r.buttonPressed) {
                SpawnInkBurstFx(r.CenterX(), r.flipY ? r.y2 : r.y1, 34.0f, { 0.18f, 0.88f, 1.0f, 0.94f });
                m_audio.PlaySoundEffect("ink_clash", 0.65f);
            }
            r.buttonPressed = pressed;
            r.mechOn = pressed;
            continue;
        }
        if (r.typeId == InkTid::kDominoTile) {
            if (r.crumbleTimer > 0.0f) {
                r.crumbleTimer -= dt;
                if (!r.buttonPressed) {
                    r.mechTimer -= dt;
                    if (r.mechTimer <= 0.0f) {
                        r.buttonPressed = true;
                        for (size_t nbIdx : m_mechIndices) {
                            if (nbIdx == i) continue;
                            auto& nb = m_rects[nbIdx];
                            if (nb.typeId != InkTid::kDominoTile || !nb.active || nb.crumbleTimer >= 0.0f) continue;
                            if (Overlaps(r.x1 - 16.0f, r.y1 - 26.0f, r.x2 + 16.0f, r.y2 + 26.0f,
                                         nb.x1, nb.y1, nb.x2, nb.y2)) {
                                nb.crumbleTimer = (nb.param2 > 0.05f) ? nb.param2 : 0.26f;
                                nb.mechTimer = (nb.param1 > 0.02f) ? nb.param1 : 0.15f;
                                nb.buttonPressed = false;
                            }
                        }
                    }
                }
                if (r.crumbleTimer <= 0.0f) {
                    r.active = false;
                    r.isSolid = false;
                    r.visible = true;
                    r.crumbleTimer = -1.0f;
                    r.respawnTimer = (r.orbitPhase > 0.2f) ? r.orbitPhase : 3.2f;
                    if (m_standingRectIdx == (int)i) m_standingRectIdx = -1;
                    SpawnBrickDebris(r);
                    m_audio.PlaySoundEffect("ink_break", 0.45f);
                }
            }
            continue;
        }

        // Cyber-Ink Stage Mechanisms (tid 906..913, isolated from Classic tid < 900)
        if (r.typeId == 906) {
            if (r.param2 < 0.5f) {
                const bool wantSolid = (r.param1 >= 0.0f) ? !m_switchActivated : m_switchActivated;
                if (r.isSolid != wantSolid) {
                    r.isSolid = wantSolid;
                    SpawnInkBurstFx(r.CenterX(), r.CenterY(), 46.0f,
                                    wantSolid ? Color4{ 1.0f, 0.24f, 0.64f, 1.0f } : Color4{ 0.14f, 0.98f, 1.0f, 1.0f });
                    m_audio.PlaySoundEffect("ink_break", 0.58f);
                }
            }
            continue;
        }
        if (r.typeId == 907) {
            bool warning = false;
            bool firing = false;
            const bool isOptical = (r.param2 < -0.5f);
            if (isOptical) {
                // Continuous steady puzzle optical beam (Portal-2 style, non-lethal cyan-gold!)
                firing = true;
                r.mechOn = true;
                r.mechTimer = 0.78f;
            } else {
                const float period = (r.param2 > 0.4f) ? r.param2 : 2.6f;
                float phase = std::fmod(m_physTime / period + r.orbitPhase, 1.0f);
                if (phase < 0.0f) phase += 1.0f;
                warning = (phase >= 0.44f && phase < 0.64f);
                firing  = (phase >= 0.64f && phase < 0.92f);
                r.mechOn = firing;
                r.mechTimer = phase;
            }
            if (warning || firing) {
                const float rad = r.param1 * (kPi / 180.0f);
                const float dx = std::cos(rad);
                const float dy = std::sin(rad);
                TracePuzzleLaser(r.centerX + dx * 12.0f, r.centerY + dy * 12.0f, dx, dy, 960.0f, firing, warning, isOptical);
            }
            continue;
        }
        if (r.typeId == 908) {
            if (!r.mechOn && m_hero.onGround && m_standingRectIdx == (int)i) {
                r.mechOn = true;
                SpawnInkBurstFx(r.CenterX(), r.y1, 38.0f, { 0.12f, 0.96f, 1.0f, 1.0f });
                m_audio.PlaySoundEffect("ink_break", 0.50f);
            }
            if (r.mechOn) {
                const float speed = (r.param1 > 1.0f) ? r.param1 : 58.0f;
                const float stopY = (r.param2 != 0.0f) ? r.param2 : (r.spawnY1 - 480.0f);
                float dy = -speed * dt;
                if (r.y1 + dy <= stopY) {
                    dy = stopY - r.y1;
                    r.vy = 0.0f;
                } else {
                    r.vy = -speed;
                }
                if (std::fabs(dy) > 1e-4f) {
                    r.SetPosition(r.x1, r.y1 + dy);
                }
            }
            continue;
        }
        if (r.typeId == 909) {
            if (!r.mechOn && !m_hero.dead && (m_hero.CenterX() > m_hero.spawnX1 + 36.0f)) {
                r.mechOn = true;
            }
            if (r.mechOn) {
                const float spd = (r.param1 > 1.0f) ? r.param1 : 78.0f;
                const float stopX = (r.param2 > r.spawnX1) ? r.param2 : (r.spawnX1 + 2000.0f);
                float dx = spd * dt;
                if (r.x1 + dx > stopX) dx = stopX - r.x1;
                if (dx > 0.0f) {
                    r.SetPosition(r.x1 + dx, r.y1);
                }
            }
            continue;
        }
        if (r.typeId == 912) {
            r.mechTimer -= dt;
            if (!m_hero.dead) {
                const float dxH = m_hero.CenterX() - r.centerX;
                const float dyH = m_hero.CenterY() - r.centerY;
                const float d2 = dxH * dxH + dyH * dyH;
                if (d2 <= 520.0f * 520.0f) {
                    r.curAimAngle = std::atan2(dyH, dxH);
                    if (r.mechTimer <= 0.0f) {
                        r.mechTimer = (r.param1 > 0.5f) ? r.param1 : 2.4f;
                        if (m_projectiles.size() < 128) {
                            const float dirX = std::cos(r.curAimAngle);
                            const float dirY = std::sin(r.curAimAngle);
                            Projectile proj;
                            proj.x = r.centerX + dirX * 16.0f;
                            proj.y = r.centerY + dirY * 16.0f;
                            proj.prevX = proj.x;
                            proj.prevY = proj.y;
                            proj.speed = 155.0f;
                            proj.turnRate = 2.15f;
                            proj.vx = dirX * proj.speed;
                            proj.vy = dirY * proj.speed;
                            proj.radius = 6.5f;
                            proj.isRocket = true;
                            proj.isBonusRocket = false;
                            proj.splashRadius = 0.0f;
                            proj.life = 4.5f;
                            proj.reflected = false;
                            proj.sprite = "2x_rocket_rocket";
                            m_projectiles.push_back(proj);
                        }
                        m_audio.PlaySoundEffect("ink_slash", 0.45f);
                    }
                } else if (r.mechTimer < 0.35f) {
                    r.mechTimer = 0.35f;
                }
            }
            continue;
        }
        if (r.typeId == 913) {
            const float period = (r.param1 > 0.4f) ? r.param1 : 2.4f;
            float phase = std::fmod(m_physTime / period + r.orbitPhase, 1.0f);
            if (phase < 0.0f) phase += 1.0f;
            r.mechOn = (phase >= 0.55f && phase < 0.95f);
            r.mechTimer = phase;
            continue;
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
                    m_audio.PlaySoundEffect(m_ink.active ? "ink_clash" : "bonus_ufo", m_ink.active ? 0.45f : 1.0f);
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
        else if (r.mech == MechType::Monster && r.typeId != 901 && r.typeId != 902 &&
                 r.moveDurationX <= 0.01f && r.moveDurationY <= 0.01f && std::fabs(r.orbitSpeed) <= 0.001f) {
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
        // 7b. Ink Edition Ground-Patrolling Oni Warrior (tid=901) with wall & cliff-edge detection
        else if (r.typeId == 901) {
            const float spd = (r.param1 > 1.0f) ? r.param1 : 72.0f;
            const float maxRange = (r.param2 > 1.0f) ? r.param2 : 80.0f;
            const float nx1 = r.x1 + r.patrolDir * spd * dt;
            const float nx2 = nx1 + r.Width();
            bool blocked = (std::fabs(nx1 - r.spawnX1) > maxRange);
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
            if (!blocked) {
                const float probeX = (r.patrolDir > 0.0f) ? (nx2 - 2.0f) : (nx1 + 2.0f);
                const float probeY = r.y2 + 6.0f;
                bool hasSupport = false;
                for (size_t j : m_solidIndices) {
                    if (j == i || !m_rects[j].active || !m_rects[j].isSolid) continue;
                    const GameRect& s = m_rects[j];
                    if (probeX >= s.x1 && probeX <= s.x2 && probeY >= s.y1 && probeY <= s.y2) {
                        hasSupport = true;
                        break;
                    }
                }
                if (!hasSupport) blocked = true;
            }
            if (blocked) {
                r.patrolDir = -r.patrolDir;
                r.flipX = (r.patrolDir < 0.0f);
            } else {
                r.SetPosition(nx1, r.y1);
                r.flipX = (r.patrolDir < 0.0f);
            }
        }
        // 7c. Ink Edition Hovering Cinnabar Talisman Spirit (tid=902): fires sliceable cinnabar ink-orbs
        else if (r.typeId == 902) {
            const float dxH = m_hero.CenterX() - r.centerX;
            const float dyH = m_hero.CenterY() - r.centerY;
            if (!m_hero.dead && (dxH * dxH + dyH * dyH) <= (340.0f * 340.0f)) {
                r.curAimAngle = std::atan2(dyH, dxH);
                r.mechTimer -= dt;
                if (r.mechTimer <= 0.0f) {
                    r.mechTimer = (r.param1 > 0.4f) ? r.param1 : 2.35f;
                    if (m_projectiles.size() < 128) {
                        const float ca = std::cos(r.curAimAngle);
                        const float sa = std::sin(r.curAimAngle);
                        Projectile proj;
                        proj.speed = 185.0f;
                        proj.turnRate = 0.0f;
                        proj.life = 3.2f;
                        proj.radius = 6.5f;
                        proj.splashRadius = 0.0f;
                        proj.isRocket = false;
                        proj.isBonusRocket = false;
                        proj.sprite = "ink_orb";
                        proj.x = r.centerX + ca * 16.0f;
                        proj.y = r.centerY + sa * 16.0f;
                        proj.prevX = proj.x;
                        proj.prevY = proj.y;
                        proj.vx = ca * proj.speed;
                        proj.vy = sa * proj.speed;
                        m_projectiles.push_back(proj);
                    }
                    m_audio.PlaySoundEffect("ink_slash", 0.45f);
                }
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
    if (m_ink.active) {
        ResolveInkPuzzleChannels();
    }
}

void World::UpdateProjectiles(float dt) {
    for (size_t i = 0; i < m_projectiles.size();) {
        Projectile& p = m_projectiles[i];
        p.life -= dt;
        if (p.portalCooldown > 0.0f) p.portalCooldown = std::max(0.0f, p.portalCooldown - dt);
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
        if (p.reflected) {
            // Deflected golden-cinnabar blade orb hits Boss, Ink Enemies & BreakBricks (NEVER hurts hero!)
            if (!remove && m_ink.boss.active && m_ink.boss.hp > 0 &&
                m_ink.boss.state != InkBossState::Dying && m_ink.boss.state != InkBossState::WarpTelegraph) {
                const InkBossState& b = m_ink.boss;
                const float pr = p.radius + 4.0f;
                const float hitX = p.x;
                const float hitY = p.y;
                float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
                GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
                bool hitB = Overlaps(hitX - pr, hitY - pr, hitX + pr, hitY + pr, bx1, by1, bx2, by2);
                if (hitB) {
                    DamageInkBoss(hitX, hitY, true);
                    if (i >= m_projectiles.size()) break; // Kill climax clears m_projectiles and invalidates p!
                    remove = true;
                }
            }
            if (!remove) {
                // Allow reflected projectiles to teleport through paired 911 Warp Portals!
                if (p.portalCooldown <= 0.0f) {
                    const float pr = p.radius + 4.0f;
                    for (size_t pi : m_mechIndices) {
                        const auto& src = m_rects[pi];
                        if (!src.active || src.typeId != InkTid::kWarpPortal) continue;
                        if (!Overlaps(p.x - pr, p.y - pr, p.x + pr, p.y + pr,
                                      src.x1 + 5.0f, src.y1 + 5.0f, src.x2 - 5.0f, src.y2 - 5.0f)) continue;
                        const int pairId = (int)std::round(src.param1);
                        for (size_t pj : m_mechIndices) {
                            if (pj == pi) continue;
                            const auto& dst = m_rects[pj];
                            if (!dst.active || dst.typeId != InkTid::kWarpPortal) continue;
                            if ((int)std::round(dst.param1) != pairId) continue;
                            p.x = dst.CenterX();
                            p.y = dst.CenterY();
                            p.prevX = p.x;
                            p.prevY = p.y;
                            p.portalCooldown = 0.25f;
                            p.life = std::max(p.life, 1.8f);
                            SpawnInkBurstFx(src.CenterX(), src.CenterY(), 36.0f, { 0.18f, 0.88f, 1.0f, 0.96f });
                            SpawnInkBurstFx(dst.CenterX(), dst.CenterY(), 40.0f, { 1.0f, 0.88f, 0.36f, 0.96f });
                            m_audio.PlaySoundEffect("ink_parry", 0.65f);
                            break;
                        }
                        break;
                    }
                }
            }
            if (!remove) {
                const float pr = p.radius + 5.0f;
                for (size_t idx : m_mechIndices) {
                    auto& r = m_rects[idx];
                    if (!r.active) continue;
                    if (r.typeId == InkTid::kLaserReceiver) {
                        if (Overlaps(p.x - pr, p.y - pr, p.x + pr, p.y + pr,
                                     r.x1 - 3.0f, r.y1 - 3.0f, r.x2 + 3.0f, r.y2 + 3.0f)) {
                            r.buttonPressed = true;
                            r.mechOn = true;
                            r.mechTimer = 0.35f;
                            SpawnInkBurstFx(r.CenterX(), r.CenterY(), 64.0f, { 1.0f, 0.86f, 0.30f, 1.0f });
                            if (m_vfxEnabled) TriggerShockwave(r.CenterX(), r.CenterY(), 0.36f, 0.26f, { 0.20f, 0.86f, 1.0f, 1.0f });
                            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.028f);
                            m_audio.PlaySoundEffect("ink_parry", 0.95f);
                            remove = true;
                            break;
                        }
                    } else if (r.typeId == InkTid::kYinYangStele && r.mechTimer <= 0.0f) {
                        if (Overlaps(p.x - pr, p.y - pr, p.x + pr, p.y + pr,
                                     r.x1 - 4.0f, r.y1 - 4.0f, r.x2 + 4.0f, r.y2 + 4.0f)) {
                            m_ink.yinYangPhase ^= 1;
                            r.mechTimer = 0.26f;
                            const Color4 phCol = (m_ink.yinYangPhase == 0)
                                ? Color4{ 0.16f, 0.72f, 1.0f, 1.0f } : Color4{ 0.96f, 0.24f, 0.32f, 1.0f };
                            SpawnInkBurstFx(r.CenterX(), r.CenterY(), 70.0f, phCol);
                            if (m_vfxEnabled) TriggerShockwave(r.CenterX(), r.CenterY(), 0.42f, 0.30f, phCol);
                            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.028f);
                            m_audio.PlaySoundEffect("ink_parry", 0.92f);
                            remove = true;
                            break;
                        }
                    } else if (r.typeId == InkTid::kMeltChain && !r.buttonPressed) {
                        if (Overlaps(p.x - pr, p.y - pr, p.x + pr, p.y + pr,
                                     r.x1 - 4.0f, r.y1 - 4.0f, r.x2 + 4.0f, r.y2 + 4.0f)) {
                            r.buttonPressed = true;
                            r.mechTimer = 0.45f;
                            SpawnInkBurstFx(r.CenterX(), r.CenterY(), 52.0f, { 1.0f, 0.62f, 0.18f, 1.0f });
                            m_audio.PlaySoundEffect("ink_break", 0.85f);
                            remove = true;
                            break;
                        }
                    }
                }
            }
            if (!remove) {
                const float pr = p.radius + 5.0f;
                for (size_t idx : m_mechIndices) {
                    auto& r = m_rects[idx];
                    if (!r.active || r.typeId != InkTid::kParryTarget) continue;
                    if (r.param1 < 0.5f && r.buttonPressed) continue;
                    if (Overlaps(p.x - pr, p.y - pr, p.x + pr, p.y + pr,
                                 r.x1 - 3.0f, r.y1 - 3.0f, r.x2 + 3.0f, r.y2 + 3.0f)) {
                        if (r.param1 >= 0.5f) {
                            r.buttonPressed = !r.buttonPressed;
                            m_switchActivated = !m_switchActivated;
                        } else {
                            r.buttonPressed = true;
                            m_switchActivated = true;
                        }
                        r.mechTimer = 0.35f;
                        SpawnInkBurstFx(r.CenterX(), r.CenterY(), 68.0f, { 1.0f, 0.84f, 0.28f, 1.0f });
                        if (m_vfxEnabled) {
                            TriggerShockwave(r.CenterX(), r.CenterY(), 0.38f, 0.28f, { 1.0f, 0.84f, 0.28f, 1.0f });
                        }
                        if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.032f);
                        m_audio.PlaySoundEffect("ink_parry", 0.96f);
                        m_audio.PlaySoundEffect("ink_break", 0.86f);
                        remove = true;
                        break;
                    }
                }
            }
            if (!remove) {
                const float pr = p.radius + 3.0f;
                for (size_t idx : m_mechIndices) {
                    auto& r = m_rects[idx];
                    if (!r.active || r.typeId != 912) continue;
                    if (Overlaps(p.x - pr, p.y - pr, p.x + pr, p.y + pr, r.x1, r.y1, r.x2, r.y2)) {
                        r.active = false;
                        r.visible = false;
                        m_ink.combatHeat = 1.0f;
                        SpawnInkBurstFx(r.CenterX(), r.CenterY(), 58.0f, { 1.0f, 0.42f, 0.16f, 1.0f });
                        SpawnInkDeathBloom(r.CenterX(), r.CenterY());
                        if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.024f);
                        m_audio.PlaySoundEffect("ink_parry", 0.90f);
                        m_audio.PlaySoundEffect("ink_break", 0.85f);
                        remove = true;
                        break;
                    }
                }
            }
            if (!remove) {
                const float pr = p.radius + 3.0f;
                for (size_t idx : m_triggerIndices) {
                    auto& r = m_rects[idx];
                    if (!r.active || r.collected) continue;
                    if (r.typeId != 173 && r.mech != MechType::Monster && r.mech != MechType::ChasingEnemy) continue;
                    const float tx1 = r.isCircularHazard ? (r.centerX - r.hazardRadius) : r.x1;
                    const float ty1 = r.isCircularHazard ? (r.centerY - r.hazardRadius) : r.y1;
                    const float tx2 = r.isCircularHazard ? (r.centerX + r.hazardRadius) : r.x2;
                    const float ty2 = r.isCircularHazard ? (r.centerY + r.hazardRadius) : r.y2;
                    if (Overlaps(p.x - pr, p.y - pr, p.x + pr, p.y + pr, tx1, ty1, tx2, ty2)) {
                        // In puzzle rooms, respawning Talisman Spirits (param2 > 0.5f) are reusable orb launchers:
                        // let parried orbs pass straight through them instead of getting eaten before reaching the Receiver/Portal/Chain!
                        if (r.typeId == InkTid::kTalismanSpirit && r.param2 > 0.5f) {
                            continue;
                        }
                        r.active = false;
                        r.visible = false;
                        if (r.typeId == InkTid::kTalismanSpirit && r.param2 > 0.5f) {
                            r.respawnTimer = r.param2;
                        }
                        m_ink.combatHeat = 1.0f;
                        SpawnInkDeathBloom(r.CenterX(), r.CenterY());
                        for (int k = 0; k < 6; ++k) {
                            if (m_inkMarks.size() >= 160) m_inkMarks.erase(m_inkMarks.begin());
                            InkMark sp;
                            sp.kind = 4;
                            sp.x = r.CenterX() + RandRange(-5.0f, 5.0f);
                            sp.y = r.CenterY() + RandRange(-5.0f, 5.0f);
                            sp.vx = RandRange(-135.0f, 135.0f);
                            sp.vy = RandRange(-125.0f, 45.0f);
                            sp.w = RandRange(4.0f, 7.5f);
                            sp.h = RandRange(2.4f, 3.8f);
                            sp.angleDeg = RandRange(0.0f, 360.0f);
                            sp.maxLife = RandRange(0.20f, 0.34f);
                            sp.life = sp.maxLife;
                            sp.growT = 0.03f;
                            sp.color = (k & 1) ? Color4{ 1.0f, 0.90f, 0.42f, 0.98f } : Color4{ 0.96f, 0.24f, 0.12f, 0.96f };
                            m_inkMarks.push_back(sp);
                        }
                        if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.024f);
                        m_audio.PlaySoundEffect("ink_parry", 0.90f);
                        m_audio.PlaySoundEffect("ink_break", 0.85f);
                        remove = true;
                        break;
                    }
                }
            }
        } else if (!remove && m_hero.inCannonRectIdx < 0 && !IsInkDashInvuln()) {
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
                if (p.reflected && m_ink.boss.active && r.mech != MechType::BreakBrick &&
                    r.Width() < 160.0f && r.Height() < 40.0f) {
                    continue; // Never let reflected boss counter-bolts explode on thin floating arena ledges!
                }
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
                        if (d < 520.0f) {
                            m_audio.PlaySoundEffect(m_ink.active ? "ink_break" : "brick_cleave_v2",
                                                    m_ink.active ? 0.82f : 1.0f);
                        }
                    } else if (m_ink.active) {
                        if (m_inkMarks.size() >= 160) m_inkMarks.erase(m_inkMarks.begin());
                        InkMark blot;
                        blot.kind = 0;
                        blot.x = p.x;
                        blot.y = p.y;
                        blot.w = RandRange(7.0f, 11.0f);
                        blot.h = RandRange(6.0f, 9.0f);
                        blot.angleDeg = RandRange(0.0f, 360.0f);
                        blot.maxLife = 0.28f;
                        blot.life = 0.28f;
                        blot.growT = 0.04f;
                        blot.color = { 0.10f, 0.09f, 0.09f, 0.80f };
                        m_inkMarks.push_back(blot);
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
        if (exploded && !m_hero.dead && m_hero.inCannonRectIdx < 0 && !IsInkDashInvuln() && p.splashRadius > 1.0f) {
            float sdx = p.x - m_hero.CenterX();
            float sdy = p.y - m_hero.CenterY();
            if (sdx * sdx + sdy * sdy < p.splashRadius * p.splashRadius) {
                KillHero(p.isRocket ? "death_fire" : "death1", p.isRocket ? 3 : 1);
            }
        }
        if (i >= m_projectiles.size()) break;
        if (remove) {
            if (!exploded && m_ink.active) {
                SpawnInkBurstFx(p.x, p.y, 20.0f, p.reflected ? Color4{ 0.14f, 0.96f, 1.0f, 0.80f } : Color4{ 0.96f, 0.28f, 0.18f, 0.72f });
            }
            m_projectiles[i] = m_projectiles.back();
            m_projectiles.pop_back();
        } else {
            ++i;
        }
    }

    if (m_hero.inCannonRectIdx < 0 && !IsInkDashInvuln()) {
        for (const auto& lb : m_lasers) {
            if (!lb.active || lb.puzzleOptical) continue;
            if (SegmentHitsBox(lb.x1, lb.y1, lb.x2, lb.y2,
                               m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("death_electric", 2);
                if (m_hero.dead) return;
            }
        }
    }
}

void World::StepFixed(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld,
                      bool specialPressed, bool attackPressed, float attackAngleRad, bool attackHasAngle) {
    m_physTime += dt;
    if (m_portalCooldown > 0.0f) m_portalCooldown -= dt;

    UpdateMechanics(dt);
    UpdateProjectiles(dt);
    if (m_hero.dead) return;
    if (m_ink.active && m_ink.boss.active && m_ink.boss.state == InkBossState::Dying) return;

    UpdateHeroPhysics(dt, moveLeft, moveRight, jumpPressed, jumpHeld, specialPressed, attackPressed, attackAngleRad, attackHasAngle);
    if (m_ink.active) {
        UpdateInkSlash(dt, attackPressed, attackAngleRad, attackHasAngle);
        if (m_ink.boss.active) {
            UpdateInkBoss(dt);
            if (m_hero.dead) return;
        }
    }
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

void World::UpdateHeroPhysics(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld,
                              bool specialPressed, bool attackPressed, float attackAngleRad, bool attackHasAngle) {
    (void)attackAngleRad;
    (void)attackHasAngle;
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

    if (m_ink.active) {
        m_ink.dashCooldown = m_tuning.noCooldown ? 0.0f : std::max(0.0f, m_ink.dashCooldown - dt);
        m_ink.dashInvulnTimer = std::max(0.0f, m_ink.dashInvulnTimer - dt);
        if (specialPressed && !m_hero.dead && !m_levelComplete &&
            m_ink.dashTimer <= 0.0f && m_ink.dashCooldown <= 0.0f &&
            (m_ink.dashCharges > 0 || m_tuning.noCooldown)) {
            m_ink.dashDir = (moveRight && !moveLeft) ? 1.0f
                         : ((moveLeft && !moveRight) ? -1.0f : (m_hero.facingRight ? 1.0f : -1.0f));
            m_hero.facingRight = (m_ink.dashDir > 0.0f);
            m_ink.dashTimer = 0.135f;
            m_ink.dashInvulnTimer = 0.165f;
            m_ink.dashCooldown = m_tuning.noCooldown ? 0.0f : 0.22f;
            if (!m_tuning.noCooldown) m_ink.dashCharges = std::max(0, m_ink.dashCharges - 1);
            m_ink.dashFlash = 0.65f;
            m_ink.dashTrailTimer = 0.0f;
            m_hero.jumpHoldTimer = -1.0f;
            m_hero.forcedJumpTimer = 0.0f;
            m_hero.wallJumpVx = 0.0f;
            m_hero.vy = 0.0f;
            m_hero.saltoRemaining = 0.0f;
            TriggerSquash(1.36f, 0.70f);
            SpawnInkDashBrush(m_hero.CenterX(), m_hero.CenterY(), m_ink.dashDir * 540.0f, 0.0f);
            SpawnHeroAfterimage({0.90f, 0.20f, 0.14f, 0.85f}, false);
            m_audio.PlaySoundEffect("ink_dash", 0.92f);
        }
        if (m_ink.dashTimer > 0.0f) {
            const bool canWallJ = (m_hero.onWallJumpSubsteps > 0 && m_hero.lastWallNormal != 0 && !m_hero.onGround && !m_hero.onCeiling);
            const bool canSurfJ = (m_hero.onGroundSubsteps > 0 || m_hero.onCeilingSubsteps > 0 || (m_hero.coyoteSubsteps > 0 && !m_hero.surfaceJumpUsed));
            if (m_hero.jumpBufferTimer > 0.0f && (canSurfJ || canWallJ || m_hero.jumpsRemaining > 0)) {
                m_ink.dashTimer = 0.0f;
                m_ink.dashInvulnTimer = std::min(m_ink.dashInvulnTimer, 0.04f);
            } else if (attackPressed && m_ink.slashCooldown <= 0.0f) {
                m_ink.dashTimer = 0.0f;
                m_ink.dashInvulnTimer = std::min(m_ink.dashInvulnTimer, 0.04f);
                m_hero.vx = m_ink.dashDir * 210.0f * m_tuning.runSpeedMul;
            } else {
                m_ink.dashTimer -= dt;
                m_hero.vx = m_ink.dashDir * 540.0f * m_tuning.runSpeedMul;
                m_hero.vy = 0.0f;
                m_ink.dashTrailTimer -= dt;
                if (m_ink.dashTrailTimer <= 0.0f) {
                    m_ink.dashTrailTimer = 0.014f;
                    SpawnHeroAfterimage({0.90f, 0.20f, 0.14f, 0.72f}, false);
                    SpawnInkDashBrush(m_hero.CenterX(), m_hero.CenterY(), m_ink.dashDir * 540.0f, 0.0f);
                }
                if (m_ink.dashTimer <= 0.0f) {
                    m_ink.dashTimer = 0.0f;
                    m_hero.vx = m_ink.dashDir * 240.0f * m_tuning.runSpeedMul;
                }
                return;
            }
        }
    } else if (specialPressed) {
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
            if (m_ink.active) {
                m_audio.PlaySoundEffect("ink_step", 0.38f);
            } else {
                const bool grass = ThemeCatalog::GetThemeSpec(GetEffectiveThemeIdx()).grassStep;
                const char* stepSfx = grass ? "run_grass" : "run_solid";
                m_audio.PlaySoundEffect(stepSfx, 0.42f);
            }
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

    // Local Anti-Gravity Field (kGravityField = 945, Cyber-Ink only — 100% isolated from Classic!)
    if (m_ink.active && !m_hero.dead && m_hero.inCannonRectIdx < 0 && m_hero.inBubbleRectIdx < 0) {
        bool inGravField = false;
        for (size_t gi : m_mechIndices) {
            const GameRect& gf = m_rects[gi];
            if (!gf.active || gf.typeId != InkTid::kGravityField || !gf.mechOn) continue;
            if (Overlaps(m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f,
                         gf.x1, gf.y1, gf.x2, gf.y2)) {
                inGravField = true;
                break;
            }
        }
        if (inGravField != m_ink.gravityInverted) {
            m_ink.gravityInverted = inGravField;
            m_hero.gravityDir = inGravField ? -1.0f : 1.0f;
            m_hero.jumpHoldTimer = -1.0f;
            m_hero.onGround = false; m_hero.onGroundSubsteps = 0;
            m_hero.onCeiling = false; m_hero.onCeilingSubsteps = 0;
            m_hero.jumpsRemaining = std::max(m_hero.jumpsRemaining, GetMaxAirJumps());
            m_ink.dashCharges = 1;
            SpawnInkBurstFx(m_hero.CenterX(), m_hero.CenterY(), 44.0f,
                            inGravField ? Color4{ 0.72f, 0.44f, 1.0f, 0.95f } : Color4{ 0.20f, 0.92f, 1.0f, 0.95f });
            m_audio.PlaySoundEffect("ink_lantern", 0.68f);
        }
    }
    const float effJumpVel = (m_ink.active && m_ink.gravityInverted) ? -heroJumpVel : heroJumpVel;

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
        if (m_ink.active) {
            m_audio.PlaySoundEffect("ink_jump", isDouble ? 0.85f : 0.72f);
        } else if (m_hero.inWater) {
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
            m_hero.vy = effJumpVel;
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
            if (IsInkWashMode()) {
                SpawnInkJumpSplash(m_hero.CenterX(), m_hero.y2, (float)m_hero.lastWallNormal);
                SpawnInkDashBrush(m_hero.CenterX(), m_hero.CenterY(), m_hero.vx, m_hero.vy);
            } else {
                SpawnHeroAfterimage({0.55f, 0.90f, 1.0f, 0.42f}, true);
                SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 4, false);
            }
            playJumpSound(false);
        } else if (canSurfaceJump) {
            // Exact gameRect::Jump (0x000574be -> 0x00057622 -> 0x0005754a):
            // Floor, ceiling, or 60-substep (167ms) coyote jump preserves jumpsRemaining=1 (including MiniGame!)
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.vy = effJumpVel;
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
            if (IsInkWashMode()) {
                SpawnInkJumpSplash(m_hero.CenterX(), m_hero.y2, m_hero.facingRight ? 1.0f : -1.0f);
            } else if (!m_isMiniGame) {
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
            m_hero.vy = effJumpVel;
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
            if (IsInkWashMode()) {
                SpawnInkJumpSplash(m_hero.CenterX(), m_hero.y2, m_hero.facingRight ? 1.0f : -1.0f);
                SpawnInkDashBrush(m_hero.CenterX(), m_hero.CenterY(), m_hero.vx, m_hero.vy);
            } else {
                SpawnHeroAfterimage({0.62f, 0.94f, 1.0f, 0.50f}, true);
                if (!m_isMiniGame) {
                    SpawnAnimatedFx(m_hero.CenterX(), m_hero.y2, "smoke_small_", 10, 34.0f, 0.45f, 0.30f);
                }
            }
            playJumpSound(true);
        }
    }

    // Releasing Jump cancels ONLY jumpHoldTimer (and Jario hover), NEVER forcedJumpTimer (exact 0x5c4f8..0x5c516)!
    if (!jumpHeld && m_hero.inUfoRectIdx < 0 && !m_isMiniGame) {
        if (m_hero.onCeiling && m_selectedCharacter != 6 && !(m_ink.active && m_ink.gravityInverted) && m_hero.vy < 0.0f) {
            m_hero.vy = 0.0f;
        }
        m_hero.jumpHoldTimer = -1.0f;
        m_hero.jarioFloatTimer = 0.0f;
    } else if (m_hero.inUfoRectIdx < 0) {
        if (!m_isMiniGame && m_hero.onCeilingSubsteps > 0 && m_selectedCharacter != 6 && !(m_ink.active && m_ink.gravityInverted)) {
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
        if (m_ink.active && m_ink.gravityInverted) {
            m_hero.vy = std::max(m_hero.vy, effJumpVel);
        } else {
            m_hero.vy = std::min(m_hero.vy, heroJumpVel);
        }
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

    // Updraft Vent (tid=918): lift / slow fall smoothly inside active vertical wind column
    if (!m_hero.dead && m_ink.dashTimer <= 0.0f &&
        m_hero.inCannonRectIdx < 0 && m_hero.inBubbleRectIdx < 0 && m_hero.inUfoRectIdx < 0) {
        bool inUpdraft = false;
        float updraftStr = 1.0f;
        for (size_t idx : m_mechIndices) {
            const GameRect& r = m_rects[idx];
            if (r.typeId != InkTid::kUpdraftVent || !r.active || !r.mechOn) continue;
            if (Overlaps(m_hero.x1, m_hero.y1, m_hero.x2, m_hero.y2, r.x1, r.y1, r.x2, r.y2)) {
                inUpdraft = true;
                updraftStr = std::max(updraftStr, (r.param1 > 0.1f) ? r.param1 : 1.0f);
            }
        }
        if (inUpdraft) {
            const float targetVy = (jumpHeld || m_hero.jumpHoldTimer > 0.0f)
                ? (-255.0f * updraftStr)
                : (-82.0f * updraftStr);
            const float accel = (m_hero.vy > 0.0f) ? (3400.0f * updraftStr) : (2150.0f * updraftStr);
            if (m_hero.vy > targetVy) {
                m_hero.vy = std::max(targetVy, m_hero.vy - accel * dt);
            }
        }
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
        if (IsInkWashMode() && m_inkWallTimer <= 0.0f) {
            m_inkWallTimer = 0.032f;
            float wallX = m_hero.onWallRight ? m_hero.x2 : m_hero.x1;
            SpawnInkWallStreak(wallX, m_hero.CenterY(), m_hero.onWallRight ? -1 : 1);
        }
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

void World::UpdateInkSlash(float dt, bool attackPressed, float attackAngleRad, bool attackHasAngle) {
    m_ink.slashCooldown = m_tuning.noCooldown ? 0.0f : std::max(0.0f, m_ink.slashCooldown - dt);
    if (attackPressed && !m_hero.dead && !m_levelComplete && m_ink.slashCooldown <= 0.0f &&
        m_hero.inCannonRectIdx < 0 && !m_hero.teleporting) {
        m_ink.slashAngle = attackHasAngle ? attackAngleRad : (m_hero.facingRight ? 0.0f : kPi);
        if (std::fabs(std::cos(m_ink.slashAngle)) > 0.15f) {
            m_hero.facingRight = (std::cos(m_ink.slashAngle) > 0.0f);
        }
        m_ink.slashSwingFlip = !m_ink.slashSwingFlip;
        m_ink.slashDuration = 0.14f;
        m_ink.slashTimer = m_ink.slashDuration;
        m_ink.slashCooldown = m_tuning.noCooldown ? 0.06f : 0.22f;
        m_ink.slashHitUids.clear();
        const bool vert = (std::fabs(std::sin(m_ink.slashAngle)) > std::fabs(std::cos(m_ink.slashAngle)));
        TriggerSquash(vert ? 0.86f : 1.16f, vert ? 1.16f : 0.86f);
        m_audio.PlaySoundEffect("ink_slash", 0.88f);
    }

    if (m_ink.slashTimer <= 0.0f) return;
    m_ink.slashTimer = std::max(0.0f, m_ink.slashTimer - dt);
    // Keep final 25ms purely visual follow-through
    if (m_ink.slashTimer <= 0.025f) return;

    const float hcx = m_hero.CenterX();
    const float hcy = m_hero.CenterY();
    const float dirX = std::cos(m_ink.slashAngle);
    const float dirY = std::sin(m_ink.slashAngle);
    const float scx = hcx + dirX * 24.0f;
    const float scy = hcy + dirY * 24.0f;
    constexpr float sRad = 26.0f;

    auto circleHitsBox = [&](float bx1, float by1, float bx2, float by2) -> bool {
        const float cx = std::max(bx1, std::min(scx, bx2));
        const float cy = std::max(by1, std::min(scy, by2));
        const float dx = scx - cx;
        const float dy = scy - cy;
        return (dx * dx + dy * dy) <= (sRad * sRad);
    };

    const float heroJumpVel = (m_isMiniGame ? kJumpVel : GetCharSpec(m_selectedCharacter).jumpVel) * m_tuning.jumpPowerMul;

    auto alreadyHit = [&](int uid) -> bool {
        return std::find(m_ink.slashHitUids.begin(), m_ink.slashHitUids.end(), uid) != m_ink.slashHitUids.end();
    };
    auto markHit = [&](int uid) {
        m_ink.slashHitUids.push_back(uid);
    };
    auto spawnSlashSparks = [&](float wx, float wy, int count, bool golden) {
        for (int k = 0; k < count; ++k) {
            if (m_inkMarks.size() >= 160) m_inkMarks.erase(m_inkMarks.begin());
            InkMark sp;
            sp.kind = golden ? 4 : 2;
            sp.x = wx + RandRange(-5.0f, 5.0f);
            sp.y = wy + RandRange(-5.0f, 5.0f);
            sp.vx = RandRange(-130.0f, 130.0f);
            sp.vy = RandRange(-120.0f, 50.0f);
            sp.w = golden ? RandRange(4.0f, 7.5f) : RandRange(8.0f, 14.0f);
            sp.h = golden ? RandRange(2.2f, 3.6f) : RandRange(1.8f, 3.2f);
            sp.angleDeg = RandRange(0.0f, 360.0f);
            sp.maxLife = RandRange(0.18f, 0.30f);
            sp.life = sp.maxLife;
            sp.growT = 0.03f;
            sp.color = golden
                ? ((k & 1) ? Color4{ 1.0f, 0.90f, 0.42f, 0.98f } : Color4{ 0.96f, 0.24f, 0.12f, 0.96f })
                : Color4{ 0.08f, 0.09f, 0.09f, 0.90f };
            m_inkMarks.push_back(sp);
        }
    };

    // Hit Loop 1: Breakable bamboo screens (BreakBrick)
    for (size_t idx : m_solidIndices) {
        auto& r = m_rects[idx];
        if (!r.active || r.mech != MechType::BreakBrick || alreadyHit(r.uid)) continue;
        if (!circleHitsBox(r.x1, r.y1, r.x2, r.y2)) continue;
        markHit(r.uid);
        r.active = false;
        r.visible = false;
        r.isSolid = false;
        r.brickBreaking = false;
        SpawnBrickDebris(r);
        SpawnInkDashBrush(r.CenterX(), r.CenterY(), dirX * 240.0f - dirY * 65.0f, dirY * 240.0f + dirX * 65.0f);
        SpawnInkDashBrush(r.CenterX(), r.CenterY(), dirX * 200.0f + dirY * 75.0f, dirY * 200.0f - dirX * 75.0f);
        if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.018f);
        m_audio.PlaySoundEffect("ink_break", 0.92f);
    }

    // Hit Loop 2: Ink Shadow Wisps/Monsters, Aerial Lanterns, Seal Pearls
    for (size_t idx : m_triggerIndices) {
        auto& r = m_rects[idx];
        if (!r.active || r.collected || alreadyHit(r.uid)) continue;
        const float tx1 = r.isCircularHazard ? (r.centerX - r.hazardRadius) : r.x1;
        const float ty1 = r.isCircularHazard ? (r.centerY - r.hazardRadius) : r.y1;
        const float tx2 = r.isCircularHazard ? (r.centerX + r.hazardRadius) : r.x2;
        const float ty2 = r.isCircularHazard ? (r.centerY + r.hazardRadius) : r.y2;
        if (!circleHitsBox(tx1, ty1, tx2, ty2)) continue;

        if (r.typeId == 173 || r.mech == MechType::Monster || r.mech == MechType::ChasingEnemy) {
            markHit(r.uid);
            r.active = false;
            r.visible = false;
            if (r.typeId == InkTid::kTalismanSpirit && r.param2 > 0.5f) {
                r.respawnTimer = r.param2;
            }
            m_ink.dashCharges = 1;
            m_ink.dashCooldown = 0.0f;
            m_ink.combatHeat = 1.0f;
            if (!m_hero.onGround && dirY > 0.45f) {
                m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.80f);
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.forcedJumpTimer = 0.0f;
                m_hero.didDoubleJump = false;
                m_hero.saltoRemaining = 0.0f;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_ink.dashTimer = 0.0f;
                TriggerSquash(0.80f, 1.22f);
            }
            spawnSlashSparks(r.CenterX(), r.CenterY(), 5, true);
            SpawnInkDeathBloom(r.CenterX(), r.CenterY());
            SpawnInkDashBrush(r.CenterX(), r.CenterY(), dirX * 260.0f - dirY * 65.0f, dirY * 260.0f + dirX * 65.0f);
            SpawnInkDashBrush(r.CenterX(), r.CenterY(), dirX * 220.0f + dirY * 75.0f, dirY * 220.0f - dirX * 75.0f);
            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.020f);
            m_audio.PlaySoundEffect("ink_break", 0.85f);
            m_audio.PlaySoundEffect("ink_clash", 0.55f);
        } else if (r.mech == MechType::Balloon) {
            markHit(r.uid);
            r.active = false;
            r.visible = false;
            r.respawnTimer = 2.0f;
            m_deltaBalloons++;
            m_ink.dashTimer = 0.0f;
            m_hero.vy = heroJumpVel * 0.90f;
            m_hero.jumpHoldTimer = -1.0f;
            m_hero.forcedJumpTimer = 0.0f;
            m_hero.onGround = false;
            m_hero.onGroundSubsteps = 0;
            m_hero.didDoubleJump = false;
            m_hero.saltoRemaining = 0.0f;
            m_hero.jumpsRemaining = GetMaxAirJumps();
            m_ink.dashCharges = 1;
            m_ink.dashCooldown = 0.0f;
            TriggerSquash(0.78f, 1.24f);
            SpawnInkJumpSplash(r.CenterX(), r.CenterY(), (dirX >= 0.0f) ? 1.0f : -1.0f);
            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.018f);
            m_audio.PlaySoundEffect("ink_lantern", 0.90f);
        } else if (r.kind == RectKind::Collectible) {
            markHit(r.uid);
            r.collected = true;
            m_collected++;
            m_hero.mushroomHappyTimer = 0.75f;
            spawnSlashSparks(r.CenterX(), r.CenterY(), 4, true);
            m_audio.PlaySoundEffect("ink_lantern", 0.78f);
        }
    }

    // Hit Loop 2b: Destroy Homing Missile Turrets (tid=912) via direct slash
    for (size_t idx : m_mechIndices) {
        auto& r = m_rects[idx];
        if (!r.active || r.typeId != 912 || alreadyHit(r.uid)) continue;
        if (!circleHitsBox(r.x1, r.y1, r.x2, r.y2)) continue;
        markHit(r.uid);
        r.active = false;
        r.visible = false;
        m_ink.dashCharges = 1;
        m_ink.dashCooldown = 0.0f;
        m_ink.combatHeat = 1.0f;
        SpawnInkBurstFx(r.CenterX(), r.CenterY(), 54.0f, { 1.0f, 0.36f, 0.22f, 1.0f });
        SpawnInkDeathBloom(r.CenterX(), r.CenterY());
        if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.020f);
        m_audio.PlaySoundEffect("ink_break", 0.90f);
    }

    // Hit Loop 2c: Cyber-Ink Precision Parkour interactables (PogoSaw, ArmoredPogoDrone, PogoNode, SlashLever)
    auto applyPogoBounce = [&](float velMul, float invulnSec, bool forceExactVy) {
        if (forceExactVy) m_hero.vy = heroJumpVel * velMul;
        else              m_hero.vy = std::min(m_hero.vy, heroJumpVel * velMul);
        m_hero.jumpHoldTimer = -1.0f;
        m_hero.forcedJumpTimer = 0.0f;
        m_hero.onGround = false;
        m_hero.onGroundSubsteps = 0;
        m_hero.didDoubleJump = false;
        m_hero.saltoRemaining = 0.0f;
        m_hero.jumpsRemaining = GetMaxAirJumps();
        m_ink.dashCharges = 1;
        m_ink.dashCooldown = 0.0f;
        m_ink.dashTimer = 0.0f;
        if (invulnSec > 0.0f) m_hero.invulnTimer = std::max(m_hero.invulnTimer, invulnSec);
        TriggerSquash(0.79f, 1.24f);
    };
    for (size_t idx : m_mechIndices) {
        auto& r = m_rects[idx];
        if (!r.active || alreadyHit(r.uid)) continue;
        if (r.typeId == InkTid::kPogoSaw) {
            const float rad = r.hazardRadius + 4.0f;
            if (!circleHitsBox(r.centerX - rad, r.centerY - rad, r.centerX + rad, r.centerY + rad)) continue;
            markHit(r.uid);
            if (dirY > 0.20f || (!m_hero.onGround && hcy <= r.centerY + 4.0f)) {
                applyPogoBounce(0.92f, 0.14f, false);
                spawnSlashSparks(r.centerX, r.centerY - r.hazardRadius * 0.65f, 7, true);
                SpawnInkBurstFx(r.centerX, r.centerY, 38.0f, { 0.14f, 0.98f, 1.0f, 0.95f });
                if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.022f);
                m_audio.PlaySoundEffect("ink_parry", 0.78f);
                m_audio.PlaySoundEffect("ink_clash", 0.52f);
            } else {
                spawnSlashSparks(r.centerX, r.centerY, 4, true);
                m_audio.PlaySoundEffect("ink_clash", 0.58f);
            }
        } else if (r.typeId == InkTid::kArmoredPogoDrone) {
            if (!circleHitsBox(r.x1 - 3.0f, r.y1 - 4.0f, r.x2 + 3.0f, r.y2 + 2.0f)) continue;
            markHit(r.uid);
            if (dirY > 0.20f && hcy <= r.centerY + 8.0f) {
                const float bMul = (r.param1 > 0.2f) ? r.param1 : 1.0f;
                applyPogoBounce(0.98f * bMul, 0.16f, false);
                r.mechTimer = 0.18f;
                spawnSlashSparks(r.centerX, r.y1, 7, true);
                SpawnInkBurstFx(r.centerX, r.y1 + 2.0f, 40.0f, { 0.12f, 0.98f, 1.0f, 1.0f });
                if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.022f);
                m_audio.PlaySoundEffect("ink_parry", 0.82f);
                m_audio.PlaySoundEffect("ink_clash", 0.55f);
            } else {
                spawnSlashSparks(r.centerX, r.centerY, 4, false);
                m_audio.PlaySoundEffect("ink_clash", 0.60f);
            }
        } else if (r.typeId == InkTid::kPogoNode) {
            if (!circleHitsBox(r.x1 - 3.0f, r.y1 - 3.0f, r.x2 + 3.0f, r.y2 + 3.0f)) continue;
            markHit(r.uid);
            r.active = false;
            r.visible = true;
            r.respawnTimer = (r.param1 > 0.2f) ? r.param1 : 2.5f;
            const float bMul = (r.param2 > 0.2f) ? r.param2 : 0.94f;
            applyPogoBounce(bMul, 0.0f, true);
            spawnSlashSparks(r.centerX, r.centerY, 6, true);
            SpawnInkBurstFx(r.centerX, r.centerY, 42.0f, { 0.18f, 0.98f, 0.36f, 1.0f });
            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.020f);
            m_audio.PlaySoundEffect("ink_lantern", 0.82f);
            m_audio.PlaySoundEffect("ink_parry", 0.55f);
        } else if (r.typeId == InkTid::kFlipPlatform && r.mechOn) {
            if (!circleHitsBox(r.x1 - 4.0f, r.y1 - 8.0f, r.x2 + 4.0f, r.y2 + 2.0f)) continue;
            markHit(r.uid);
            if (dirY > 0.18f || (!m_hero.onGround && hcy <= r.centerY + 8.0f)) {
                applyPogoBounce(0.95f, 0.0f, true);
                spawnSlashSparks(r.centerX, r.y1, 7, true);
                SpawnInkBurstFx(r.centerX, r.y1, 38.0f, { 0.86f, 0.36f, 1.0f, 0.96f });
                if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.020f);
                m_audio.PlaySoundEffect("ink_parry", 0.78f);
                m_audio.PlaySoundEffect("ink_clash", 0.50f);
            }
        } else if (r.typeId == InkTid::kDashCrystal) {
            if (!circleHitsBox(r.x1 - 4.0f, r.y1 - 4.0f, r.x2 + 4.0f, r.y2 + 4.0f)) continue;
            markHit(r.uid);
            r.active = false;
            r.visible = true;
            r.respawnTimer = (r.param1 > 0.2f) ? r.param1 : 2.2f;
            m_ink.dashCharges = 1;
            m_ink.dashCooldown = 0.0f;
            m_hero.jumpsRemaining = GetMaxAirJumps();
            m_hero.didDoubleJump = false;
            spawnSlashSparks(r.centerX, r.centerY, 5, true);
            SpawnInkBurstFx(r.centerX, r.centerY, 40.0f, { 0.18f, 0.98f, 0.36f, 1.0f });
            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.022f);
            m_audio.PlaySoundEffect("ink_lantern", 0.78f);
            m_audio.PlaySoundEffect("ink_parry", 0.48f);
        } else if (r.typeId == InkTid::kParryTarget) {
            if (!circleHitsBox(r.x1 - 3.0f, r.y1 - 3.0f, r.x2 + 3.0f, r.y2 + 3.0f)) continue;
            markHit(r.uid);
            spawnSlashSparks(r.centerX, r.centerY, 4, false);
            m_audio.PlaySoundEffect("ink_clash", 0.62f);
        } else if (r.typeId == InkTid::kSlashLever && r.portalCooldown <= 0.0f) {
            if (!circleHitsBox(r.x1 - 4.0f, r.y1 - 4.0f, r.x2 + 4.0f, r.y2 + 4.0f)) continue;
            markHit(r.uid);
            if (r.param1 > 0.5f) {
                r.buttonPressed = !r.buttonPressed;
                m_switchActivated = !m_switchActivated;
                r.portalCooldown = 0.35f;
            } else if (!r.buttonPressed) {
                r.buttonPressed = true;
                m_switchActivated = true;
                r.portalCooldown = 0.35f;
            }
            m_ink.dashCharges = 1;
            m_ink.dashCooldown = 0.0f;
            spawnSlashSparks(r.centerX, r.centerY, 6, true);
            SpawnInkBurstFx(r.centerX, r.centerY, 44.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.022f);
            m_audio.PlaySoundEffect("ink_parry", 0.84f);
            m_audio.PlaySoundEffect("ink_clash", 0.55f);
        } else if (r.typeId == InkTid::kPrismMirror && r.mechTimer <= 0.0f) {
            if (!circleHitsBox(r.x1 - 5.0f, r.y1 - 5.0f, r.x2 + 5.0f, r.y2 + 5.0f)) continue;
            markHit(r.uid);
            const int nextIdx = (((int)std::round(r.param1)) + 1) & 3;
            r.param1 = (float)nextIdx;
            r.mechTimer = 0.22f;
            spawnSlashSparks(r.centerX, r.centerY, 7, true);
            SpawnInkBurstFx(r.centerX, r.centerY, 44.0f, { 0.20f, 0.86f, 1.0f, 1.0f });
            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.018f);
            m_audio.PlaySoundEffect("ink_parry", 0.86f);
        } else if (r.typeId == InkTid::kPushBlock) {
            if (!circleHitsBox(r.x1 - 5.0f, r.y1 - 5.0f, r.x2 + 5.0f, r.y2 + 5.0f)) continue;
            markHit(r.uid);
            if (dirY < -0.55f) {
                r.vy = -165.0f;
            } else if (dirY > 0.55f && !m_hero.onGround && hcy <= r.centerY + 6.0f) {
                applyPogoBounce(0.86f, 0.0f, true);
            } else {
                const float pushSign = (std::fabs(dirX) >= 0.15f) ? ((dirX >= 0.0f) ? 1.0f : -1.0f)
                                                                  : ((r.centerX >= hcx) ? 1.0f : -1.0f);
                r.vx = pushSign * 265.0f;
            }
            spawnSlashSparks(r.centerX, r.centerY, 6, true);
            SpawnInkBurstFx(r.centerX, r.centerY, 38.0f, { 0.94f, 0.82f, 0.42f, 0.92f });
            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.020f);
            m_audio.PlaySoundEffect("ink_clash", 0.88f);
        } else if (r.typeId == InkTid::kYinYangStele && r.mechTimer <= 0.0f) {
            if (!circleHitsBox(r.x1 - 5.0f, r.y1 - 5.0f, r.x2 + 5.0f, r.y2 + 5.0f)) continue;
            markHit(r.uid);
            m_ink.yinYangPhase ^= 1;
            r.mechTimer = 0.24f;
            const Color4 phCol = (m_ink.yinYangPhase == 0)
                ? Color4{ 0.16f, 0.72f, 1.0f, 1.0f } : Color4{ 0.96f, 0.24f, 0.32f, 1.0f };
            spawnSlashSparks(r.centerX, r.centerY, 8, true);
            SpawnInkBurstFx(r.centerX, r.centerY, 58.0f, phCol);
            if (m_vfxEnabled) TriggerShockwave(r.centerX, r.centerY, 0.38f, 0.28f, phCol);
            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.024f);
            m_audio.PlaySoundEffect("ink_parry", 0.92f);
        }
    }

    // Hit Loop 3: Flush perched swallows into flight
    for (size_t idx : m_mechIndices) {
        auto& r = m_rects[idx];
        if (!r.active || r.mech != MechType::Bird || r.birdState != 0) continue;
        if (circleHitsBox(r.x1, r.y1, r.x2, r.y2)) {
            r.birdState = 1;
            r.birdAnimFrame = 0.0f;
        }
    }

    // Hit Loop 4: Parry / deflect enemy projectiles along slash vector (with gentle ±22° lock-assist)
    for (size_t i = 0; i < m_projectiles.size(); ++i) {
        Projectile& p = m_projectiles[i];
        if (p.reflected) continue;
        if (circleHitsBox(p.x - p.radius, p.y - p.radius, p.x + p.radius, p.y + p.radius)) {
            float aimX = dirX;
            float aimY = dirY;
            bool lockedPuzzle = false;
            float bestPuzzleScore = 0.829f; // cos(34 deg) generous lock-assist for puzzle targets
            auto tryPuzzleAssist = [&](float tx, float ty) {
                float dx = tx - p.x;
                float dy = ty - p.y;
                float d = std::hypot(dx, dy);
                if (d < 8.0f || d > 480.0f) return;
                float nx = dx / d;
                float ny = dy / d;
                float dot = nx * dirX + ny * dirY;
                if (dot >= bestPuzzleScore) {
                    bestPuzzleScore = dot;
                    aimX = nx;
                    aimY = ny;
                    lockedPuzzle = true;
                }
            };
            float bestScore = 0.927f; // cos(22 deg)
            auto tryAssist = [&](float tx, float ty) {
                if (lockedPuzzle) return;
                float dx = tx - p.x;
                float dy = ty - p.y;
                float d = std::hypot(dx, dy);
                if (d < 8.0f || d > 440.0f) return;
                float nx = dx / d;
                float ny = dy / d;
                float dot = nx * dirX + ny * dirY;
                if (dot >= bestScore) {
                    bestScore = dot;
                    aimX = nx;
                    aimY = ny;
                }
            };
            if (m_ink.boss.active && m_ink.boss.hp > 0 &&
                m_ink.boss.state != InkBossState::Dying && m_ink.boss.state != InkBossState::WarpTelegraph) {
                float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
                GetInkBossHitbox(m_ink.boss, bx1, by1, bx2, by2, hitCY);
                tryAssist(m_ink.boss.x, hitCY);
            }
            // Priority 1: Puzzle mechanisms (Receiver, ParryTarget, MeltChain, WarpPortal, YinYangStele)
            for (size_t idx : m_mechIndices) {
                const GameRect& r = m_rects[idx];
                if (!r.active) continue;
                if (r.typeId != InkTid::kParryTarget &&
                    r.typeId != InkTid::kLaserReceiver && r.typeId != InkTid::kYinYangStele &&
                    r.typeId != InkTid::kMeltChain && r.typeId != InkTid::kWarpPortal) continue;
                if (r.typeId == InkTid::kMeltChain && r.buttonPressed) continue;
                if (r.typeId == InkTid::kLaserReceiver && r.buttonPressed) continue;
                if (r.typeId == InkTid::kParryTarget && r.param1 < 0.5f && r.buttonPressed) continue;
                tryPuzzleAssist(r.CenterX(), r.CenterY());
            }
            // Priority 2: Turrets & combat enemies (skip respawning puzzle Spirits so orbs don't snap back into their launcher)
            if (!lockedPuzzle) {
                for (size_t idx : m_mechIndices) {
                    const GameRect& r = m_rects[idx];
                    if (!r.active || r.typeId != 912) continue;
                    tryAssist(r.CenterX(), r.CenterY());
                }
                for (size_t idx : m_triggerIndices) {
                    const GameRect& r = m_rects[idx];
                    if (!r.active || r.collected) continue;
                    if (r.typeId == InkTid::kTalismanSpirit && r.param2 > 0.5f) continue;
                    if (r.typeId != 173 && r.mech != MechType::Monster && r.mech != MechType::ChasingEnemy) continue;
                    tryAssist(r.CenterX(), r.CenterY());
                }
            }
            p.reflected = true;
            p.turnRate = 0.0f;
            p.speed = 320.0f;
            p.vx = aimX * p.speed;
            p.vy = aimY * p.speed;
            p.life = 2.4f;
            p.prevX = p.x;
            p.prevY = p.y;
            m_ink.dashCharges = 1;
            m_ink.dashCooldown = 0.0f;
            m_ink.combatHeat = 1.0f;
            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.036f);
            spawnSlashSparks(p.x, p.y, 9, true);
            SpawnInkDashBrush(p.x, p.y, aimX * 260.0f, aimY * 260.0f);
            if (m_vfxEnabled) {
                TriggerShockwave(p.x, p.y, 0.28f, 0.22f, { 1.0f, 0.88f, 0.36f, 1.0f });
            }
            SpawnInkBurstFx(p.x, p.y, 46.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
            m_audio.PlaySoundEffect("ink_parry", 0.96f);
        }
    }

    // Hit Loop 4b: Parry / pogo Boss blades (Ricochet iron-fan disc, Tethered needle, Shogun crescent wave, Wind crescent)
    if (m_ink.boss.active && m_ink.boss.hp > 0 && m_ink.boss.state != InkBossState::Dying) {
        InkBossState& b = m_ink.boss;
        for (int bi = 0; bi < 10; ++bi) {
            InkBossBlade& bl = b.blades[bi];
            if (!bl.active || !bl.parryable || bl.reflected) continue;
            float bw = bl.radius;
            float yTop = bl.y - bl.radius;
            float yBot = bl.y + bl.radius;
            if (bl.kind == 0) {
                bw = 20.0f; yTop = bl.y - 22.0f; yBot = bl.y + 18.0f;
            } else if (bl.kind == 3) {
                bw = 18.0f; yTop = bl.y - 46.0f; yBot = bl.y;
            } else if (bl.kind == 5) {
                bw = bl.radius; yTop = bl.y - 16.0f; yBot = bl.y + 16.0f;
            } else if (bl.kind == 6) {
                bw = 18.0f; yTop = bl.y - 56.0f; yBot = bl.y + 4.0f;
            } else if (bl.kind == 8) {
                // Orbiting Opera Mask stores orbit radius (96px) in bl.radius — use mask hitbox size!
                bw = 22.0f; yTop = bl.y - 22.0f; yBot = bl.y + 22.0f;
            } else if (bl.kind == 10 || bl.kind == 12 || bl.kind == 13) {
                bw = 16.0f; yTop = bl.y - 16.0f; yBot = bl.y + 16.0f;
            } else if (bl.kind == 11) {
                bw = 22.0f; yTop = bl.y - 22.0f; yBot = bl.y + 22.0f;
            } else if (bl.kind == 14) {
                bw = (bl.rallyCount == 1) ? 24.0f : 20.0f;
                yTop = bl.y - 18.0f; yBot = bl.y + 18.0f;
            } else if (bl.kind == 16) {
                bw = 20.0f; yTop = bl.y - 12.0f; yBot = bl.y + 12.0f;
            }
            if (!circleHitsBox(bl.x - bw, yTop, bl.x + bw, yBot)) continue;
            if (bl.kind == 1) {
                float tx = (b.state == InkBossState::WarpTelegraph) ? b.targetX : b.x;
                float ty = ((b.state == InkBossState::WarpTelegraph) ? b.targetY : b.y) - 23.0f;
                const float dx = tx - bl.x, dy = ty - bl.y;
                const float d = std::max(1.0f, std::hypot(dx, dy));
                bl.reflected = true;
                bl.vx = (dx / d) * 460.0f;
                bl.vy = (dy / d) * 460.0f;
                bl.timer = 2.0f;
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                if (!m_hero.onGround && dirY > 0.35f) {
                    m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.88f);
                    m_hero.jumpHoldTimer = -1.0f;
                    m_hero.didDoubleJump = false;
                    m_hero.jumpsRemaining = GetMaxAirJumps();
                }
                if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.036f);
                SpawnInkBurstFx(bl.x, bl.y, 48.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                m_audio.PlaySoundEffect("ink_parry", 0.98f);
            } else if (bl.kind == 2) {
                m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.88f);
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.didDoubleJump = false;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.24f);
                SpawnInkBurstFx(bl.x, bl.y, 40.0f, { 0.88f, 0.48f, 1.0f, 1.0f });
                m_audio.PlaySoundEffect("ink_parry", 0.90f);
            } else if (bl.kind == 3) {
                bl.reflected = true;
                bl.vx = (b.x >= bl.x ? 1.0f : -1.0f) * std::max(360.0f, std::fabs(bl.vx) * 1.15f);
                bl.timer = 2.6f;
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.22f);
                if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.040f);
                SpawnInkBurstFx(bl.x, bl.y - 22.0f, 64.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                m_audio.PlaySoundEffect("ink_parry", 1.0f);
            } else if (bl.kind == 5) {
                bl.reflected = true;
                bl.vx = (b.x >= bl.x ? 1.0f : -1.0f) * 420.0f;
                bl.timer = 2.4f;
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.20f);
                if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.036f);
                SpawnInkBurstFx(bl.x, bl.y, 50.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                m_audio.PlaySoundEffect("ink_parry", 0.98f);
            } else if (bl.kind == 0 && b.bossType == 7) {
                // Boss #8 Opera Bells: Jade Chime Bell shatters + fires homing counter bolt; landed Bronze Bell acts as reusable pogo stone!
                if (alreadyHit(-800 - bi)) continue;
                markHit(-800 - bi);
                if (bl.radius > 10.0f) {
                    const float px = bl.x, py = bl.y;
                    bl.active = false;
                    m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.94f);
                    m_hero.jumpHoldTimer = -1.0f;
                    m_hero.didDoubleJump = false;
                    m_hero.jumpsRemaining = GetMaxAirJumps();
                    m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                    m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.24f);
                    if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.042f);
                    if (m_projectiles.size() < 128) {
                        const float dx = b.x - px;
                        const float dy = b.y - py;
                        const float d = std::max(1.0f, std::hypot(dx, dy));
                        Projectile proj;
                        proj.speed = 380.0f; proj.turnRate = 0.0f; proj.life = 2.6f; proj.radius = 8.0f;
                        proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                        proj.reflected = true; proj.sprite = "ink_orb";
                        proj.x = px; proj.y = py; proj.prevX = px; proj.prevY = py;
                        proj.vx = (dx / d) * proj.speed; proj.vy = (dy / d) * proj.speed;
                        m_projectiles.push_back(proj);
                    }
                    SpawnInkBurstFx(px, py, 60.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                    m_audio.PlaySoundEffect("ink_parry", 1.0f);
                    m_audio.PlaySoundEffect("ink_clash", 0.72f);
                } else if (bl.rallyCount == 1) {
                    m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.94f);
                    m_hero.jumpHoldTimer = -1.0f;
                    m_hero.didDoubleJump = false;
                    m_hero.jumpsRemaining = GetMaxAirJumps();
                    m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                    m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.20f);
                    if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.024f);
                    SpawnInkBurstFx(bl.x, bl.y - 8.0f, 44.0f, { 0.98f, 0.80f, 0.24f, 1.0f });
                    m_audio.PlaySoundEffect("ink_parry", 0.92f);
                    m_audio.PlaySoundEffect("ink_clash", 0.80f);
                }
            } else if (bl.kind == 6 || bl.kind == 8) {
                // Cuphead-style Parry! Shatter parryable Playing Card / Opera Mask -> pogo + homing golden-cyan bolt at Boss!
                const float px = bl.x;
                const float py = (bl.kind == 6) ? (bl.y - 26.0f) : bl.y;
                bl.active = false;
                m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.94f);
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.didDoubleJump = false;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.26f);
                if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.042f);
                if (m_projectiles.size() < 128) {
                    const float dx = b.x - px;
                    const float dy = b.y - py;
                    const float d = std::max(1.0f, std::hypot(dx, dy));
                    Projectile proj;
                    proj.speed = (bl.kind == 8) ? 380.0f : 360.0f;
                    proj.turnRate = 0.0f; proj.life = 2.6f; proj.radius = 8.0f;
                    proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                    proj.reflected = true; proj.sprite = "ink_orb";
                    proj.x = px; proj.y = py; proj.prevX = px; proj.prevY = py;
                    proj.vx = (dx / d) * proj.speed; proj.vy = (dy / d) * proj.speed;
                    m_projectiles.push_back(proj);
                }
                SpawnInkBurstFx(px, py, 60.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                m_audio.PlaySoundEffect("ink_parry", 1.0f);
            } else if (bl.kind == 10) {
                // Lotus Seed: allow parry once descending (or late launch arc); reflect the seed itself directly at Boss!
                if (!bl.falling && bl.timer >= bl.maxTimer * 0.4f) continue;
                const float px = bl.x, py = bl.y;
                const bool isCyan = (bl.rallyCount == 1);
                m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.90f);
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.didDoubleJump = false;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.24f);
                if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, isCyan ? 0.040f : 0.022f);
                if (isCyan) {
                    float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
                    GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
                    const float dx = b.x - px, dy = hitCY - py;
                    const float d = std::max(1.0f, std::hypot(dx, dy));
                    bl.falling = true;
                    bl.reflected = true;
                    bl.vx = (dx / d) * 440.0f;
                    bl.vy = (dy / d) * 440.0f;
                    bl.maxTimer = 2.6f;
                    bl.timer = 2.6f;
                    SpawnInkBurstFx(px, py, 56.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                    m_audio.PlaySoundEffect("ink_parry", 1.0f);
                } else {
                    bl.active = false;
                    spawnSlashSparks(px, py, 6, true);
                    SpawnInkBurstFx(px, py, 46.0f, { 1.0f, 0.18f, 0.48f, 1.0f });
                    m_audio.PlaySoundEffect("ink_break", 0.88f);
                }
            } else if (bl.kind == 11 || bl.kind == 12 || bl.kind == 13 || bl.kind == 16 || bl.kind == 17) {
                // Reflect Petal Boomerang / Cyan Pollen Orb / Cyan Sea Cannonball / Cyan Electric Eel / Twin Cyan Feather straight back at Boss!
                if (bl.kind == 17 && !bl.falling) continue;
                float tx = b.x, ty = b.y;
                if (b.bossType == 10 && b.twinActive && b.twinHp > 0 &&
                    (b.mainHp <= 0 || std::hypot(b.twinX - bl.x, b.twinY - bl.y) < std::hypot(b.x - bl.x, (b.y - 22.0f) - bl.y))) {
                    tx = b.twinX; ty = b.twinY;
                } else {
                    float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
                    GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
                    tx = (bx1 + bx2) * 0.5f; ty = hitCY;
                }
                const float dx = tx - bl.x, dy = ty - bl.y;
                const float d = std::max(1.0f, std::hypot(dx, dy));
                bl.reflected = true;
                bl.vx = (dx / d) * 440.0f;
                bl.vy = (dy / d) * 440.0f;
                bl.timer = 2.6f;
                m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.92f);
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.didDoubleJump = false;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.24f);
                if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.038f);
                SpawnInkBurstFx(bl.x, bl.y, 58.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                m_audio.PlaySoundEffect("ink_parry", 1.0f);
            } else if (bl.kind == 14) {
                // Mecha Flying Fish (pop + high pogo) / Cyber-Shark Fin (reusable metallic pogo!)
                if (alreadyHit(-820 - bi)) continue;
                markHit(-820 - bi);
                const bool isShark = (bl.rallyCount == 1);
                if (!isShark) {
                    SpawnInkBurstFx(bl.x, bl.y, 48.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                    bl.active = false;
                } else {
                    SpawnInkBurstFx(bl.x, bl.y - 10.0f, 42.0f, { 1.0f, 0.92f, 0.42f, 1.0f });
                }
                m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.96f);
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.didDoubleJump = false;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.22f);
                if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, isShark ? 0.024f : 0.030f);
                m_audio.PlaySoundEffect("ink_parry", 0.94f);
                if (isShark) m_audio.PlaySoundEffect("ink_clash", 0.80f);
            }
        }
    }

    // Hit Loop 5: Direct slash / aerial pogo-parry against active Ink Bosses (#1..#11)
    if (m_ink.boss.active && m_ink.boss.hp > 0 &&
        m_ink.boss.state != InkBossState::Dying && m_ink.boss.state != InkBossState::WarpTelegraph &&
        m_ink.boss.state != InkBossState::TwinAbsorb) {
        const InkBossState& b = m_ink.boss;
        if (b.bossType == 10) {
            // Dual-body independent hit & aerial pogo bounce for 赤刃 (Body A) and 青鸢 (Body B)
            if (b.mainHp > 0 && !alreadyHit(-904)) {
                const float ax1 = b.x - 18.0f, ay1 = b.y - 44.0f, ax2 = b.x + 18.0f, ay2 = b.y;
                if (circleHitsBox(ax1, ay1, ax2, ay2)) {
                    markHit(-904);
                    const bool isPogoParry = (!m_hero.onGround && dirY > 0.35f) || b.mainLethal;
                    if (DamageInkBoss(b.x, b.y - 22.0f, isPogoParry, -1)) {
                        m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                        if (isPogoParry) {
                            m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.92f);
                            m_hero.jumpHoldTimer = -1.0f; m_hero.forcedJumpTimer = 0.0f;
                            m_hero.didDoubleJump = false; m_hero.saltoRemaining = 0.0f;
                            m_hero.jumpsRemaining = GetMaxAirJumps();
                            m_ink.dashTimer = 0.0f;
                            m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.28f);
                            TriggerSquash(0.78f, 1.24f);
                        }
                    }
                }
            }
            if (b.twinActive && b.twinHp > 0 && b.state != InkBossState::Dying &&
                b.state != InkBossState::TwinAbsorb && !alreadyHit(-905)) {
                float tx1 = 0.0f, ty1 = 0.0f, tx2 = 0.0f, ty2 = 0.0f, tCY = 0.0f;
                GetInkTwinHitbox(b, tx1, ty1, tx2, ty2, tCY);
                if (circleHitsBox(tx1, ty1, tx2, ty2)) {
                    markHit(-905);
                    const bool isPogoParry = (!m_hero.onGround && dirY > 0.35f) || b.twinLethal;
                    if (DamageInkBoss(b.twinX, tCY, isPogoParry, 1)) {
                        m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                        if (isPogoParry) {
                            m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.92f);
                            m_hero.jumpHoldTimer = -1.0f; m_hero.forcedJumpTimer = 0.0f;
                            m_hero.didDoubleJump = false; m_hero.saltoRemaining = 0.0f;
                            m_hero.jumpsRemaining = GetMaxAirJumps();
                            m_ink.dashTimer = 0.0f;
                            m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.28f);
                            TriggerSquash(0.78f, 1.24f);
                        }
                    }
                }
            }
        } else if (!alreadyHit(-904)) {
            float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
            GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
            bool hitBoss = circleHitsBox(bx1, by1, bx2, by2);
            float hitX = b.x;
            if (!hitBoss && b.bossType == 8 && b.state == InkBossState::LotusLunge &&
                (b.comboStep == 1 || b.comboStep == 2)) {
                if (circleHitsBox(b.iaiTargetX - 26.0f, b.targetY - 26.0f, b.iaiTargetX + 26.0f, b.targetY + 26.0f)) {
                    hitBoss = true;
                    hitX = b.iaiTargetX;
                    hitCY = b.targetY;
                }
            }
            if (hitBoss) {
                markHit(-904);
                const bool isIaiParry = ((b.bossType == 0) &&
                                         (b.state == InkBossState::IaiDash || b.state == InkBossState::IaiTelegraph)) ||
                                        ((b.bossType == 2) &&
                                         (b.state == InkBossState::FanVaultArc && b.comboStep == 1)) ||
                                        ((b.bossType == 4) && (b.state == InkBossState::ComboSlash));
                if (DamageInkBoss(hitX, hitCY, isIaiParry)) {
                    m_ink.dashCharges = 1;
                    m_ink.dashCooldown = 0.0f;
                    if ((!m_hero.onGround && dirY > 0.35f) || isIaiParry) {
                        m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.88f);
                        m_hero.jumpHoldTimer = -1.0f;
                        m_hero.forcedJumpTimer = 0.0f;
                        m_hero.didDoubleJump = false;
                        m_hero.saltoRemaining = 0.0f;
                        m_hero.jumpsRemaining = GetMaxAirJumps();
                        m_ink.dashTimer = 0.0f;
                        m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.28f);
                        TriggerSquash(0.78f, 1.24f);
                    }
                }
            }
        }
    }
}

void World::ResolveCollisions(float dt, bool moveLeft, bool moveRight, bool jumpHeld) {
    if (m_hero.inCannonRectIdx >= 0 || m_hero.teleporting) return;

    float hw = m_hero.Width();
    float hh = m_hero.Height();

    // Exact Collide (0x56c4c): solidity is strictly r.isSolid (raw.isPassable == 0)!
    auto isSolidRect = [](const GameRect& r) {
        return r.active && r.isSolid;
    };
    auto triggerCrumbleWall = [&](GameRect& r) {
        if (r.typeId == InkTid::kCrumbleWall && r.crumbleTimer < 0.0f) {
            r.crumbleTimer = (r.param1 > 0.1f) ? r.param1 : 0.55f;
            m_audio.PlaySoundEffect("ink_wall", 0.72f);
        }
    };
    auto smashBreakBrickIfGiant = [&](GameRect& r) -> bool {
        if ((m_hero.sizeState > 0 || (m_ink.active && m_ink.dashTimer > 0.0f)) &&
            r.mech == MechType::BreakBrick && r.active) {
            r.active = false;
            r.visible = false;
            r.isSolid = false;
            r.brickBreaking = false;
            SpawnBrickDebris(r);
            if (m_ink.active) {
                SpawnInkDashBrush(r.CenterX(), r.CenterY(), m_ink.dashDir * 240.0f, -60.0f);
                SpawnInkDashBrush(r.CenterX(), r.CenterY(), m_ink.dashDir * 200.0f, 80.0f);
                if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.016f);
                m_audio.PlaySoundEffect("ink_break", 0.90f);
            } else {
                m_audio.PlaySoundEffect((std::rand() & 1) ? "brick_cleave_v2" : "brick_cleave_v1");
                if (m_juiceEnabled) TriggerShake(2.6f, 0.10f);
            }
            return true;
        }
        return false;
    };

    bool wasGrounded = m_hero.onGround;
    bool wasOnCeiling = m_hero.onCeiling;
    bool wasOnWall = (m_hero.onWallSlideSubsteps > 0 && !wasGrounded && !wasOnCeiling);

    // 1. Horizontal move & collision FIRST (exact gameRect::Process 0x0005c8d4..0x0005c938 + Ice Collide 0x56db8..0x56fe4)
    float totalVx = m_hero.vx + m_hero.dashVx;
    if (m_ink.active && m_ink.boss.active && m_ink.boss.state != InkBossState::Dying &&
        std::fabs(m_ink.boss.windPushVx) > 1.0f && m_ink.dashTimer <= 0.0f) {
        totalVx += m_ink.boss.windPushVx;
    }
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

    QuerySolidsInBox(m_hero.x1 - 4.0f, m_hero.y1 - 4.0f, m_hero.x2 + 4.0f, m_hero.y2 + 4.0f, m_solidQueryBuf);
    for (size_t i : m_solidQueryBuf) {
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
                triggerCrumbleWall(r);
                if (totalVx > 0.0f && dLeft <= dRight + 2.0f) {
                    m_hero.x2 = r.x1;
                    m_hero.x1 = m_hero.x2 - hw;
                    m_hero.vx = 0.0f;
                    m_hero.wallJumpVx = 0.0f;
                    m_hero.dashVx = 0.0f;
                    if (m_ink.active && m_ink.dashTimer > 0.0f) m_ink.dashTimer = 0.0f;
                    m_hero.onWallRight = true;
                    m_hero.onWallJumpSubsteps = 13;
                    m_hero.onWallSlideSubsteps = 3;
                    m_hero.coyoteSubsteps = 60;
                    m_hero.surfaceJumpUsed = false;
                    m_hero.lastWallNormal = -1;
                    m_wallRectIdx = (int)i;
                    if (!m_isMiniGame) m_hero.jumpsRemaining = std::max(m_hero.jumpsRemaining, GetMaxAirJumps());
                    if (m_ink.active) m_ink.dashCharges = 1;
                    m_hero.saltoRemaining = 0.0f;
                    if (!wasOnWall && !wasGrounded && !wasOnCeiling) {
                        m_hero.heroAnimId = (std::fabs(impactVx) > 70.0f) ? 8 : 7;
                        m_hero.heroAnimFrame = 0.0f;
                        if (m_ink.active) m_audio.PlaySoundEffect("ink_wall", 0.55f);
                        else m_audio.PlaySoundVariant(kWallStickSfx, 3);
                    }
                } else if (totalVx < 0.0f && dRight <= dLeft + 2.0f) {
                    m_hero.x1 = r.x2;
                    m_hero.x2 = m_hero.x1 + hw;
                    m_hero.vx = 0.0f;
                    m_hero.wallJumpVx = 0.0f;
                    m_hero.dashVx = 0.0f;
                    if (m_ink.active && m_ink.dashTimer > 0.0f) m_ink.dashTimer = 0.0f;
                    m_hero.onWallLeft = true;
                    m_hero.onWallJumpSubsteps = 13;
                    m_hero.onWallSlideSubsteps = 3;
                    m_hero.coyoteSubsteps = 60;
                    m_hero.surfaceJumpUsed = false;
                    m_hero.lastWallNormal = 1;
                    m_wallRectIdx = (int)i;
                    if (!m_isMiniGame) m_hero.jumpsRemaining = std::max(m_hero.jumpsRemaining, GetMaxAirJumps());
                    if (m_ink.active) m_ink.dashCharges = 1;
                    m_hero.saltoRemaining = 0.0f;
                    if (!wasOnWall && !wasGrounded && !wasOnCeiling) {
                        m_hero.heroAnimId = (std::fabs(impactVx) > 70.0f) ? 8 : 7;
                        m_hero.heroAnimFrame = 0.0f;
                        if (m_ink.active) m_audio.PlaySoundEffect("ink_wall", 0.55f);
                        else m_audio.PlaySoundVariant(kWallStickSfx, 3);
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
            QuerySolidsInBox(m_hero.x1 - 4.0f, m_hero.y1 - 4.0f, m_hero.x2 + 4.0f, m_hero.y2 + 4.0f, m_solidQueryBuf);
            for (size_t i : m_solidQueryBuf) {
                auto& r = m_rects[i];
                if (!isSolidRect(r)) continue;
                if (checkRight && Overlaps(m_hero.x2, m_hero.y1 + 2.0f, m_hero.x2 + 1.5f, m_hero.y2 - 2.0f,
                                           r.x1, r.y1, r.x2, r.y2)) {
                    if (smashBreakBrickIfGiant(r)) continue;
                    if (r.mech == MechType::BreakBrick) r.brickBreaking = true;
                    if (r.kind == RectKind::CrumbleBlock) r.fallenTouchFrames = 2;
                    triggerCrumbleWall(r);
                    m_hero.onWallRight = true;
                    m_hero.onWallJumpSubsteps = 13;
                    m_hero.onWallSlideSubsteps = 3;
                    m_hero.coyoteSubsteps = 60;
                    m_hero.surfaceJumpUsed = false;
                    m_hero.lastWallNormal = -1;
                    m_wallRectIdx = (int)i;
                    if (!m_isMiniGame) m_hero.jumpsRemaining = std::max(m_hero.jumpsRemaining, GetMaxAirJumps());
                    if (m_ink.active) m_ink.dashCharges = 1;
                    m_hero.saltoRemaining = 0.0f;
                    if (!wasOnWall) {
                        m_hero.heroAnimId = (std::fabs(impactVx) > 70.0f) ? 8 : 7;
                        m_hero.heroAnimFrame = 0.0f;
                        if (m_ink.active) m_audio.PlaySoundEffect("ink_wall", 0.55f);
                        else m_audio.PlaySoundVariant(kWallStickSfx, 3);
                    }
                    break;
                }
                if (checkLeft && Overlaps(m_hero.x1 - 1.5f, m_hero.y1 + 2.0f, m_hero.x1, m_hero.y2 - 2.0f,
                                          r.x1, r.y1, r.x2, r.y2)) {
                    if (smashBreakBrickIfGiant(r)) continue;
                    if (r.mech == MechType::BreakBrick) r.brickBreaking = true;
                    if (r.kind == RectKind::CrumbleBlock) r.fallenTouchFrames = 2;
                    triggerCrumbleWall(r);
                    m_hero.onWallLeft = true;
                    m_hero.onWallJumpSubsteps = 13;
                    m_hero.onWallSlideSubsteps = 3;
                    m_hero.coyoteSubsteps = 60;
                    m_hero.surfaceJumpUsed = false;
                    m_hero.lastWallNormal = 1;
                    m_wallRectIdx = (int)i;
                    if (!m_isMiniGame) m_hero.jumpsRemaining = std::max(m_hero.jumpsRemaining, GetMaxAirJumps());
                    if (m_ink.active) m_ink.dashCharges = 1;
                    m_hero.saltoRemaining = 0.0f;
                    if (!wasOnWall) {
                        m_hero.heroAnimId = (std::fabs(impactVx) > 70.0f) ? 8 : 7;
                        m_hero.heroAnimFrame = 0.0f;
                        if (m_ink.active) m_audio.PlaySoundEffect("ink_wall", 0.55f);
                        else m_audio.PlaySoundVariant(kWallStickSfx, 3);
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
    if (!m_isMiniGame && wasOnCeiling && jumpHeld && !m_hero.inWater && m_selectedCharacter != 6 &&
        !(m_ink.active && m_ink.gravityInverted)) {
        const float ceilJumpVel = GetCharSpec(m_selectedCharacter).jumpVel * m_tuning.jumpPowerMul;
        moveVy = std::min(moveVy, ceilJumpVel);
    }
    m_hero.y1 += moveVy * dt;
    m_hero.y2 = m_hero.y1 + hh;
    m_hero.onGround = false;
    m_hero.onCeiling = false;
    m_standingRectIdx = -1;
    m_ceilingRectIdx = -1;

    QuerySolidsInBox(m_hero.x1 - 4.0f, m_hero.y1 - 4.0f, m_hero.x2 + 4.0f, m_hero.y2 + 4.0f, m_solidQueryBuf);
    for (size_t i : m_solidQueryBuf) {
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
                if (m_ink.active) m_ink.dashCharges = 1;
                m_standingRectIdx = (int)i;

                if (!wasGrounded) {
                    m_hero.heroAnimId = 5; // shlepok landing squash
                    m_hero.heroAnimFrame = 0.0f;
                    TriggerSquash(1.26f, 0.76f);
                    if (IsInkWashMode()) {
                        SpawnInkLandBlot(m_hero.CenterX(), m_hero.y2, m_hero.sizeState > 0);
                        if (m_hero.sizeState > 0 && m_juiceEnabled) TriggerShake(2.0f, 0.08f);
                    } else if (!m_isMiniGame) {
                        SpawnAnimatedFx(m_hero.CenterX(), m_hero.y2, "smoke_land_", 10, 32.0f,
                                        (m_hero.sizeState > 0) ? 0.62f : 0.45f, 0.30f);
                        if (m_hero.sizeState > 0 && m_juiceEnabled) TriggerShake(2.0f, 0.08f);
                    }
                    if (m_ink.active) m_audio.PlaySoundEffect("ink_land", 0.72f);
                    else m_audio.PlaySoundVariant(kLandSfx, 3);
                }
                if (r.mech == MechType::IceBlock) {
                    m_hero.iceSubsteps = 10; // Exact ProcessCustom (0x5945a): hero[0xd8]=1, +9>=0 -> 10 substeps
                }
                triggerCrumbleWall(r);
                if (r.typeId == InkTid::kDominoTile && r.crumbleTimer < 0.0f) {
                    r.crumbleTimer = (r.param2 > 0.05f) ? r.param2 : 0.26f;
                    r.mechTimer = (r.param1 > 0.02f) ? r.param1 : 0.15f;
                    r.buttonPressed = false;
                    m_audio.PlaySoundEffect("ink_wall", 0.55f);
                }
                if (r.typeId == InkTid::kFlipPlatform && r.param1 <= 0.1f && !r.mechOn && r.crumbleTimer < 0.0f) {
                    r.crumbleTimer = (r.param2 > 0.15f) ? r.param2 : 0.58f;
                    m_audio.PlaySoundEffect("ink_wall", 0.60f);
                }
                if (r.mech == MechType::SwitchButton && !r.buttonPressed) {
                    r.buttonPressed = true;
                    m_switchActivated = true;
                    if (m_ink.active) {
                        SpawnInkBurstFx(r.CenterX(), r.CenterY(), 46.0f, { 0.12f, 0.96f, 1.0f, 1.0f });
                        m_audio.PlaySoundEffect("ink_parry", 0.65f);
                    } else {
                        m_audio.PlaySoundEffect("trap");
                    }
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
                if (m_ink.active) m_ink.dashCharges = 1;
                m_ceilingRectIdx = (int)i;
                if (!jumpHeld || m_selectedCharacter == 6 || m_isMiniGame || (m_ink.active && m_ink.gravityInverted)) {
                    m_hero.vy = 0.0f;
                    if (m_isMiniGame) m_hero.jumpHoldTimer = -1.0f;
                }
                if (!wasOnCeiling) {
                    m_hero.heroAnimId = 5;
                    m_hero.heroAnimFrame = 0.0f;
                    if (!m_isMiniGame) {
                        SpawnAnimatedFx(m_hero.CenterX(), m_hero.y1, "smoke_land_", 10, 32.0f, 0.45f, 0.30f);
                    }
                    if (m_ink.active) m_audio.PlaySoundEffect("ink_land", 0.72f);
                    else m_audio.PlaySoundVariant(kLandSfx, 3);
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
            r.respawnTimer = m_ink.active ? 2.0f : 2.8f;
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
            if (m_ink.active) {
                m_ink.dashCharges = 1;
                m_ink.dashCooldown = 0.0f;
                m_ink.dashTimer = 0.0f;
                if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.018f);
                TriggerShockwave(r.CenterX(), r.CenterY(), 0.32f, 0.28f, {0.96f, 0.32f, 0.14f, 1.0f});
                SpawnInkJumpSplash(r.CenterX(), r.CenterY(), m_hero.facingRight ? 1.0f : -1.0f);
                SpawnHeroAfterimage({0.96f, 0.42f, 0.18f, 0.65f}, false);
                m_audio.PlaySoundEffect("ink_lantern", 0.85f);
            } else {
                SpawnHeroAfterimage({1.0f, 0.75f, 0.35f, 0.50f}, true);
                SpawnAnimatedFx(r.CenterX(), r.CenterY(), "2x_w2_baloon_30x50_blow_", 6, 22.0f, 0.55f, 0.28f);
                SpawnBurst(r.CenterX(), r.CenterY(), 6, false);
                m_audio.PlaySoundEffect("baloon_pop");
            }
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
        if (r.typeId == InkTid::kFlipPlatform) {
            if (r.mechOn && Overlaps(m_hero.x1, m_hero.y1, m_hero.x2, m_hero.y2,
                                     r.x1 + 3.0f, r.y1 - 4.0f, r.x2 - 3.0f, r.y2 - 2.0f)) {
                KillHero("death1", 1);
                if (m_hero.dead) return;
            }
            continue;
        }
        if (r.kind == RectKind::Hazard) {
            if ((r.typeId == 913 || r.typeId == InkTid::kRetractSpikes) && !r.mechOn) continue;
            if (r.mech == MechType::PendulumAxe && m_levelTime < 0.75f) continue;
            if (r.typeId != 909 && !HazardAabbHitsHero(r, m_hero.x1, m_hero.y1, m_hero.x2, m_hero.y2)) continue;
            const char* sfx = "death1";
            int dk = 1;
            if (r.mech == MechType::Flamer || r.mech == MechType::LavaPillar ||
                r.typeId == 491 || r.typeId == 492 || r.typeId == 913) { sfx = "death_fire"; dk = 3; }
            else if (r.mech == MechType::Bolter || r.typeId == 909) { sfx = "death_electric"; dk = 2; }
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
            if (m_ink.active) {
                m_ink.dashCharges = 1;
                m_ink.dashCooldown = 0.0f;
                m_ink.dashTimer = 0.0f;
                TriggerSquash(0.76f, 1.26f);
                SpawnInkJumpSplash(r.CenterX(), r.y1, m_hero.facingRight ? 1.0f : -1.0f);
                m_audio.PlaySoundEffect("ink_jump", 0.95f);
            } else {
                m_audio.PlaySoundEffect("jump3");
            }
        } else if (r.kind == RectKind::Portal && r.portalCooldown <= 0.0f && m_portalCooldown <= 0.0f) {
            // Exact ProcessCustom (0x58220..0x58260): circular proximity dx^2 + dy^2 <= 440 (~21px) & 0.70s cooldown!
            float pdx = m_hero.CenterX() - r.centerX;
            float pdy = m_hero.CenterY() - r.centerY;
            if (pdx * pdx + pdy * pdy > 440.0f) continue;
            int targetIdx = r.portalPartnerIdx;
            if (targetIdx < 0 || targetIdx >= (int)m_rects.size()) {
                for (size_t j = 0; j < m_rects.size(); ++j) {
                    if (j != i && m_rects[j].kind == RectKind::Portal && m_rects[j].typeId == r.typeId) {
                        if (r.typeId == 911 && std::round(m_rects[j].param1) != std::round(r.param1)) continue;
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
                r.portalCooldown = (r.typeId == 911) ? 0.55f : 0.70f;
                dst.portalCooldown = (r.typeId == 911) ? 0.55f : 0.70f;
                m_portalCooldown = (r.typeId == 911) ? 0.28f : 0.15f;
                m_deltaPortals++;
                if (r.typeId == 911) {
                    // Cyber-Ink Warp Portal exit feel: clamp incoming fall/rise speed, cancel dash & surface states,
                    // refresh aerial jump/dash resources, add brief grace/hitstop, and snap camera partway toward exit.
                    m_hero.vy = std::max(-240.0f, std::min(m_hero.vy, -95.0f));
                    m_hero.vx *= 0.45f;
                    m_ink.dashTimer = 0.0f;
                    m_hero.jumpHoldTimer = -1.0f;
                    m_hero.forcedJumpTimer = 0.0f;
                    m_hero.onGround = false;
                    m_hero.onGroundSubsteps = 0;
                    m_hero.onCeiling = false;
                    m_hero.onCeilingSubsteps = 0;
                    m_hero.onWallSlideSubsteps = 0;
                    m_hero.onWallLeft = false;
                    m_hero.onWallRight = false;
                    m_standingRectIdx = -1;
                    m_ceilingRectIdx = -1;
                    m_wallRectIdx = -1;
                    m_hero.jumpsRemaining = GetMaxAirJumps();
                    m_hero.didDoubleJump = false;
                    m_hero.saltoRemaining = 0.0f;
                    m_ink.dashCharges = 1;
                    m_ink.dashCooldown = 0.0f;
                    m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.12f);
                    if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.040f);
                    const float effZ = GetEffectiveZoom();
                    const float viewW = WinPlatform::GetBaseVirtualWidth() / effZ;
                    const float viewH = WinPlatform::GetBaseVirtualHeight() / effZ;
                    const float tgtX = dstCX - viewW * 0.5f;
                    const float tgtY = dstCY - viewH * 0.5f;
                    if (std::hypot(tgtX - m_camX, tgtY - m_camY) > 140.0f) {
                        m_camX += (tgtX - m_camX) * 0.55f;
                        m_camY += (tgtY - m_camY) * 0.55f;
                    }
                    static const Color4 kPairCols[4] = {
                        { 0.18f, 0.98f, 1.0f, 1.0f },
                        { 1.0f, 0.24f, 0.72f, 1.0f },
                        { 1.0f, 0.84f, 0.22f, 1.0f },
                        { 0.22f, 1.0f, 0.56f, 1.0f }
                    };
                    const int pid = std::max(0, std::min(3, (int)std::round(r.param1)));
                    SpawnInkBurstFx(r.CenterX(), r.CenterY(), 54.0f, kPairCols[pid]);
                    SpawnInkBurstFx(dstCX, dstCY, 60.0f, kPairCols[pid]);
                    m_audio.PlaySoundEffect("teleport_in", 0.75f);
                    m_audio.PlaySoundEffect("teleport_out", 0.85f);
                } else {
                    SpawnBurst(r.CenterX(), r.CenterY(), 6, false);
                    SpawnBurst(dstCX, dstCY, 6, false);
                    m_audio.PlaySoundEffect("teleport_in");
                    m_audio.PlaySoundEffect("teleport_out");
                }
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
            m_audio.PlaySoundEffect(m_ink.active ? "ink_lantern" : "take_mushroom", m_ink.active ? 0.75f : 1.0f);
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
                m_audio.PlaySoundEffect(m_ink.active ? "ink_lantern" : "level_finished", m_ink.active ? 0.95f : 1.0f);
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
        if (wp.kind == 1 || wp.kind == 6) {
            // Slanted raindrop (thunderstorm or ink drizzle): check solid surface impact for splashes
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
                    int spCount = (wp.kind == 6) ? 1 : (2 + (std::rand() & 1));
                    for (int k = 0; k < spCount; ++k) {
                        WeatherParticle sp;
                        sp.kind = 2;
                        sp.x = wp.x;
                        sp.y = wp.y - 1.0f;
                        sp.vx = RandRange(-55.0f, 55.0f);
                        sp.vy = (wp.kind == 6) ? RandRange(-52.0f, -26.0f) : RandRange(-85.0f, -40.0f);
                        sp.life = RandRange(0.16f, 0.28f);
                        sp.scale = 1.0f;
                        sp.color = (wp.kind == 6) ? Color4{ 0.24f, 0.28f, 0.30f, 0.56f }
                                                  : Color4{ 0.82f, 0.94f, 1.0f, 0.88f };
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
        } else if (wp.kind == 4 || wp.kind == 5) {
            wp.x += std::sin(m_globalTime * (wp.kind == 4 ? 2.4f : 1.9f) + wp.len) * (wp.kind == 4 ? 26.0f : 18.0f) * dt;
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

    if (effWeather == 6) {
        // Calm, non-hostile atmospheric mist/ash specks + soft drizzle (never bright red/sharp!)
        bool hasPoetic = false;
        for (const auto& existing : m_weather) {
            if (existing.kind >= 4) { hasPoetic = true; break; }
        }
        auto makePoetic = [&](int kind, float px, float py) {
            WeatherParticle wp;
            wp.kind = (uint8_t)kind;
            wp.x = px;
            wp.y = py;
            const int mood = m_ink.active ? m_ink.mood : 0;
            if (kind == 4) {
                wp.vx = RandRange(-22.0f, -8.0f);
                wp.vy = RandRange(14.0f, 32.0f);
                wp.angleDeg = RandRange(0.0f, 360.0f);
                wp.angularVel = RandRange(-45.0f, 45.0f);
                wp.len = RandRange(0.0f, 6.283f); // phase
                wp.scale = RandRange(2.2f, 3.6f);
                wp.life = RandRange(6.5f, 10.0f);
                if (mood == 9) {
                    // Crystal Spire: rising luminous amethyst & rose crystal dust motes
                    wp.vx = RandRange(-14.0f, 16.0f);
                    wp.vy = RandRange(-22.0f, -6.0f);
                    wp.scale = RandRange(1.8f, 3.3f);
                    wp.color = (std::rand() & 1) ? Color4{0.92f, 0.44f, 1.0f, 0.52f}
                                                 : Color4{0.72f, 0.64f, 1.0f, 0.44f};
                } else if (mood == 8) {
                    // Golden Celestial Citadel: warm sunlit rising golden motes
                    wp.vx = RandRange(-14.0f, 14.0f);
                    wp.vy = RandRange(-20.0f, -6.0f);
                    wp.scale = RandRange(1.8f, 3.2f);
                    wp.color = (std::rand() & 1) ? Color4{1.0f, 0.90f, 0.54f, 0.52f}
                                                 : Color4{1.0f, 0.98f, 0.86f, 0.44f};
                } else if (mood == 7) {
                    // Aurora Snow Peak: crisp sunlit snow crystals & ice-aurora motes
                    wp.vx = RandRange(-38.0f, -14.0f);
                    wp.vy = RandRange(16.0f, 36.0f);
                    wp.scale = RandRange(1.8f, 3.2f);
                    wp.color = (std::rand() & 1) ? Color4{0.94f, 0.99f, 1.0f, 0.64f}
                                                 : Color4{0.76f, 0.96f, 1.0f, 0.52f};
                } else if (mood == 6) {
                    // Jade Gorge: gently rising bioluminescent emerald-aqua crystal spores
                    wp.vx = RandRange(-12.0f, 12.0f);
                    wp.vy = RandRange(-34.0f, -14.0f);
                    wp.scale = RandRange(2.0f, 3.4f);
                    wp.color = (std::rand() & 1) ? Color4{0.32f, 1.0f, 0.82f, 0.46f}
                                                 : Color4{0.76f, 1.0f, 0.96f, 0.40f};
                } else if (mood == 5) {
                    // Sakura Day: pastel pink cherry blossom petals
                    wp.vx = RandRange(-30.0f, -10.0f);
                    wp.vy = RandRange(16.0f, 32.0f);
                    wp.scale = RandRange(2.4f, 3.8f);
                    wp.color = (std::rand() & 1) ? Color4{0.99f, 0.72f, 0.82f, 0.56f}
                                                 : Color4{1.0f, 0.90f, 0.94f, 0.48f};
                } else if (mood == 4) {
                    // Sky Palace: luminous golden-ivory feather motes
                    wp.vx = RandRange(-16.0f, 10.0f);
                    wp.vy = RandRange(-10.0f, 18.0f);
                    wp.scale = RandRange(2.0f, 3.4f);
                    wp.color = (std::rand() & 1) ? Color4{1.0f, 0.94f, 0.72f, 0.44f}
                                                 : Color4{0.98f, 0.99f, 1.0f, 0.42f};
                } else if (mood == 3) {
                    wp.color = (std::rand() & 1) ? Color4{0.78f, 0.80f, 0.86f, 0.36f}
                                                 : Color4{0.64f, 0.68f, 0.76f, 0.28f};
                } else if (mood == 2) {
                    wp.color = (std::rand() & 1) ? Color4{0.70f, 0.84f, 0.90f, 0.34f}
                                                 : Color4{0.62f, 0.72f, 0.80f, 0.28f};
                } else if (mood == 1) {
                    wp.color = (std::rand() & 1) ? Color4{0.84f, 0.80f, 0.76f, 0.34f}
                                                 : Color4{0.76f, 0.72f, 0.78f, 0.28f};
                } else {
                    wp.color = (std::rand() & 1) ? Color4{0.90f, 0.93f, 0.91f, 0.34f}
                                                 : Color4{0.92f, 0.86f, 0.88f, 0.30f};
                }
            } else if (kind == 5) {
                wp.vx = RandRange(-28.0f, -12.0f);
                wp.vy = RandRange(16.0f, 34.0f);
                wp.angleDeg = RandRange(0.0f, 360.0f);
                wp.angularVel = RandRange(-55.0f, 55.0f);
                wp.len = RandRange(0.0f, 6.283f);
                wp.scale = RandRange(0.75f, 1.05f);
                wp.life = RandRange(6.0f, 9.2f);
                if (mood == 3)      wp.color = {0.54f, 0.58f, 0.66f, 0.26f};
                else if (mood == 2) wp.color = {0.46f, 0.62f, 0.68f, 0.28f};
                else if (mood == 1) wp.color = {0.48f, 0.44f, 0.52f, 0.28f};
                else                wp.color = {0.36f, 0.50f, 0.45f, 0.32f};
            } else {
                wp.vx = RandRange(-105.0f, -75.0f);
                wp.vy = RandRange(300.0f, 390.0f);
                wp.len = RandRange(14.0f, 22.0f);
                wp.life = RandRange(0.75f, 1.50f);
                wp.color = {0.56f, 0.66f, 0.72f, 0.30f};
            }
            m_weather.push_back(std::move(wp));
        };
        if (!hasPoetic) {
            for (int k = 0; k < 16 && m_weather.size() < 44; ++k) {
                int kind = (k < 8) ? 4 : ((k < 13) ? 5 : 6);
                makePoetic(kind,
                           m_camX + RandRange(-20.0f, viewW + 40.0f),
                           m_camY + RandRange(6.0f, viewH - 6.0f));
            }
            m_weatherSpawnTimer = 0.095f;
        }
        m_weatherSpawnTimer -= dt;
        if (m_weatherSpawnTimer <= 0.0f && m_weather.size() < 44) {
            m_weatherSpawnTimer = 0.095f;
            int roll = std::rand() % 10;
            const int mood = m_ink.active ? m_ink.mood : 0;
            int kind = (m_ink.active && (mood == 3 || mood == 4 || mood == 5 || mood == 6 || mood == 7 || mood == 8 || mood == 9))
                ? ((mood == 4 || mood == 5 || mood == 6 || mood == 7 || mood == 8 || mood == 9) ? 4 : ((roll < 7) ? 4 : 5))
                : ((roll < 5) ? 4 : ((roll < 8) ? 5 : 6));
            const float spawnY = (m_ink.active && (mood == 6 || mood == 8 || mood == 9))
                ? (m_camY + viewH + RandRange(8.0f, 22.0f))
                : (m_camY - RandRange(10.0f, 38.0f));
            makePoetic(kind,
                       m_camX + RandRange(-40.0f, viewW + 100.0f),
                       spawnY);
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

    const bool inkNightLights = m_ink.active;
    const bool lightsActive = inkNightLights || (m_vfxEnabled && (m_vfxDarkLight == 2 || m_vfxDarkLight == 3 || (m_vfxDarkLight == 0 && fx.activeThemeIdx == 8)));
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
        // 1. Hero lantern (brighter crimson-gold when Ink Dashing; cyan-white when Shield is active)
        if (!m_hero.dead) {
            if (inkNightLights) {
                const float df = std::max(0.0f, std::min(1.0f, m_ink.dashFlash / 0.65f));
                pushLight(m_hero.CenterX(), m_hero.CenterY(),
                          195.0f + 26.0f * df,
                          1.22f + 0.14f * df,
                          0.85f - 0.37f * df,
                          1.05f + 0.17f * df,
                          1.28f + 0.12f * df);
                if (m_ink.slashTimer > 0.0f) {
                    const float slOx = std::cos(m_ink.slashAngle) * 24.0f;
                    const float slOy = std::sin(m_ink.slashAngle) * 24.0f;
                    pushLight(m_hero.CenterX() + slOx, m_hero.CenterY() + slOy, 175.0f, 1.38f, 0.35f, 1.32f, 1.48f);
                }
            } else if (m_hero.hasShield) {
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
        // 5. Editor decorative lamps, stone lanterns & stage spotlights (tid=70, tid=74, tid=185, tid=258)
        for (size_t idx : m_lightPropIndices) {
            if (fx.lightCount >= 16) break;
            const auto& r = m_rects[idx];
            if (!r.active || !r.visible || r.rectColor.a < 0.02f) continue;
            float flick = 0.94f + 0.06f * std::sin(m_globalTime * 4.8f + (float)r.uid * 1.7f);
            float lr = 1.0f, lg = 1.0f, lb = 1.0f;
            if (r.typeId == 185) {
                pushLight(r.centerX, r.y1 + 12.0f, inkNightLights ? 175.0f : 150.0f, 1.24f * flick, 1.36f, 0.68f, 0.28f);
            } else if (r.typeId == 70) {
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
            if (lb.puzzleOptical) {
                pushLight((lb.x1 + lb.x2) * 0.5f, (lb.y1 + lb.y2) * 0.5f, 105.0f, 0.52f, 0.24f, 0.88f, 1.12f);
            } else {
                pushLight((lb.x1 + lb.x2) * 0.5f, (lb.y1 + lb.y2) * 0.5f, 130.0f, 0.95f, 1.28f, 0.30f, 0.22f);
                float dx = lb.x2 - lb.x1, dy = lb.y2 - lb.y1;
                if (fx.lightCount < 16 && (dx * dx + dy * dy) > (140.0f * 140.0f)) {
                    pushLight(lb.x2, lb.y2, 85.0f, 1.00f, 1.35f, 0.42f, 0.26f);
                }
            }
        }
        // 7. Projectiles, fireballs, rockets & Boss aura / shockwaves
        if (inkNightLights && m_ink.boss.active && m_ink.boss.state != InkBossState::Dying) {
            if (m_ink.boss.bossType == 1) {
                const bool p2 = (m_ink.boss.hp <= 3);
                pushLight(m_ink.boss.x, m_ink.boss.y, 240.0f, 1.42f,
                          p2 ? 1.48f : 0.28f, p2 ? 0.26f : 1.24f, p2 ? 0.42f : 1.45f);
            } else if (m_ink.boss.bossType == 2) {
                pushLight(m_ink.boss.x, m_ink.boss.y - 23.0f, 195.0f, 1.28f, 1.44f, 0.40f, 0.68f);
            } else if (m_ink.boss.bossType == 3) {
                pushLight(m_ink.boss.x, m_ink.boss.y, 235.0f, 1.38f, 1.15f, 0.42f, 1.48f);
                for (int pi = 0; pi < 6 && fx.lightCount < 16; ++pi) {
                    if (m_ink.boss.pillars[pi].active && m_ink.boss.pillars[pi].lethal) {
                        pushLight(m_ink.boss.pillars[pi].x, m_ink.boss.pillars[pi].floorY - 90.0f, 140.0f, 1.28f, 1.45f, 0.24f, 0.96f);
                    }
                }
            } else if (m_ink.boss.bossType == 4) {
                if (m_ink.boss.state == InkBossState::WarpTelegraph) {
                    pushLight(m_ink.boss.targetX, m_ink.boss.targetY - 26.0f, 240.0f, 1.44f, 0.36f, 1.26f, 1.48f);
                } else {
                    pushLight(m_ink.boss.x, m_ink.boss.y - 26.0f, 245.0f, 1.40f, 1.48f, 1.18f, 0.36f);
                }
            } else if (m_ink.boss.bossType == 5) {
                pushLight(m_ink.boss.x, m_ink.boss.y, 240.0f, 1.42f, 1.48f, 0.34f, 0.96f);
            } else if (m_ink.boss.bossType == 6) {
                pushLight(m_ink.boss.x, m_ink.boss.y - 28.0f, 260.0f, 1.44f, 1.48f, 0.56f, 0.20f);
            } else if (m_ink.boss.bossType == 7) {
                pushLight(m_ink.boss.x, m_ink.boss.y, 245.0f, 1.40f, 0.36f, 1.38f, 0.88f);
            } else if (m_ink.boss.bossType == 8) {
                pushLight(m_ink.boss.x - 10.0f, m_ink.boss.y - 72.0f, 180.0f, 0.88f, 0.28f, 1.05f, 0.62f);
                for (int pi = 0; pi < 6 && fx.lightCount < 16; ++pi) {
                    if (m_ink.boss.pillars[pi].active && m_ink.boss.pillars[pi].lethal) {
                        pushLight(m_ink.boss.pillars[pi].x, m_ink.boss.pillars[pi].floorY - 90.0f, 110.0f, 0.86f, 0.26f, 1.05f, 0.56f);
                    }
                }
            } else if (m_ink.boss.bossType == 9) {
                const bool p3Light = (m_ink.boss.hp <= 4);
                pushLight(m_ink.boss.x, m_ink.boss.y - (p3Light ? 0.0f : 60.0f), 195.0f, 0.92f,
                          p3Light ? 0.92f : 0.22f, p3Light ? 0.42f : 0.98f, 1.12f);
            } else if (m_ink.boss.bossType == 10) {
                if (m_ink.boss.mainHp > 0) {
                    pushLight(m_ink.boss.x, m_ink.boss.y - 24.0f, 185.0f, 0.96f, 1.12f, 0.28f, 0.34f);
                }
                if (m_ink.boss.twinActive && m_ink.boss.twinHp > 0 && fx.lightCount < 16) {
                    pushLight(m_ink.boss.twinX, m_ink.boss.twinY, 185.0f, 0.96f, 0.20f, 0.96f, 1.12f);
                }
            } else {
                pushLight(m_ink.boss.x, m_ink.boss.y - 24.0f, 180.0f, 0.96f, 1.12f, 0.30f, 0.20f);
            }
            for (int wi = 0; wi < 4 && fx.lightCount < 16; ++wi) {
                if (m_ink.boss.waves[wi].active) {
                    pushLight(m_ink.boss.waves[wi].x, m_ink.boss.waves[wi].y - 12.0f, 88.0f, 0.82f, 1.10f, 0.32f, 0.20f);
                }
            }
            for (int bi = 0; bi < 10 && fx.lightCount < 16; ++bi) {
                const auto& bl = m_ink.boss.blades[bi];
                const bool isOperaBell = (m_ink.boss.bossType == 7 && bl.kind == 0 && (bl.radius > 10.0f || bl.rallyCount == 1));
                if (bl.active && (isOperaBell || bl.kind == 1 || bl.kind == 2 || bl.kind == 3 || bl.kind == 5 ||
                                  bl.kind == 6 || bl.kind == 7 || bl.kind == 8 || bl.kind == 9 ||
                                  (bl.kind >= 10 && bl.kind <= 17))) {
                    const bool isBlue = (bl.parryable || (m_ink.boss.bossType == 8 && bl.kind == 10 && bl.rallyCount == 1));
                    pushLight(bl.x, bl.y, 82.0f, 0.68f,
                              bl.reflected ? 1.05f : (isBlue ? 0.16f : 1.05f),
                              bl.reflected ? 0.90f : (isBlue ? 0.68f : 0.24f),
                              bl.reflected ? 0.32f : (isBlue ? 1.10f : 0.28f));
                }
            }
        }
        for (const auto& p : m_projectiles) {
            if (fx.lightCount >= 16) break;
            if (p.reflected) {
                pushLight(p.x, p.y, 130.0f, 1.34f, 0.22f, 1.32f, 1.48f);
            } else if (p.isRocket) {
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
                if (inkNightLights) pushLight(r.centerX, r.centerY, 240.0f, 1.38f, 1.38f, 0.42f, 0.24f);
                else pushLight(r.centerX, r.centerY, 200.0f, 1.08f, 0.48f, 1.18f, 0.68f);
            } else if (inkNightLights && r.mech == MechType::Balloon) {
                pushLight(r.centerX, r.centerY, 165.0f, 1.20f, 0.34f, 1.32f, 0.64f);
            } else if (inkNightLights && (r.typeId == 173 || r.mech == MechType::Monster || r.mech == MechType::ChasingEnemy)) {
                pushLight(r.centerX, r.centerY, 108.0f, 0.94f, 1.28f, 0.24f, 0.18f);
            } else if (inkNightLights && r.kind == RectKind::BouncePad) {
                pushLight(r.centerX, r.centerY, 115.0f, 0.88f, 0.45f, 1.12f, 0.86f);
            } else if (r.mech == MechType::ShrinkPortal || r.typeId == 652) {
                pushLight(r.centerX, r.centerY, 135.0f, 1.04f, 1.18f, 0.36f, 1.32f);
            } else if (r.mech == MechType::GrowPortal || r.typeId == 653) {
                pushLight(r.centerX, r.centerY, 135.0f, 1.04f, 0.32f, 1.28f, 0.52f);
            } else if (r.kind == RectKind::Portal) {
                if (r.typeId == 911) {
                    static const float kPR[4] = { 0.24f, 1.42f, 1.42f, 0.28f };
                    static const float kPG[4] = { 1.32f, 0.34f, 1.14f, 1.38f };
                    static const float kPB[4] = { 1.48f, 0.96f, 0.28f, 0.72f };
                    const int pid = std::max(0, std::min(3, (int)std::round(r.param1)));
                    pushLight(r.centerX, r.centerY, 155.0f, 1.18f, kPR[pid], kPG[pid], kPB[pid]);
                } else {
                    pushLight(r.centerX, r.centerY, 140.0f, 1.02f, 0.38f, 0.96f, 1.32f);
                }
            } else if (r.typeId == 909) {
                pushLight(r.centerX, m_hero.CenterY(), 220.0f, 1.40f, 1.50f, 0.20f, 0.30f);
            } else if (r.typeId == 913 && r.mechOn) {
                pushLight(r.centerX, r.centerY, 140.0f, 1.16f, 1.40f, 0.52f, 0.18f);
            }
        }
        // 10. Mushrooms & SecretItems using remaining slots
        for (size_t idx : m_triggerIndices) {
            if (fx.lightCount >= 16) break;
            const auto& r = m_rects[idx];
            if (!r.active || !r.visible || r.collected) continue;
            if (r.kind == RectKind::Collectible || r.kind == RectKind::SecretItem) {
                // Push aerial sky-lantern lights even when pushed in trigger loop above (guard if Storm Night)
                pushLight(r.centerX, r.centerY, 135.0f, 0.94f, 1.20f, 0.96f, 0.38f);
            }
        }
    }
    m_lastLightCount = fx.lightCount;

    const bool inkStage = m_ink.active;
    const bool inkWash = IsInkWashMode();
    if (inkStage) {
        InkFrameContext ictx{};
        if (!m_hero.dead && m_hero.inCannonRectIdx < 0) {
            float hx1 = m_hero.x1, hy1 = m_hero.y1;
            if (std::fabs(m_hero.x1 - m_heroPrevX1) < 80.0f && std::fabs(m_hero.y1 - m_heroPrevY1) < 80.0f) {
                hx1 = m_heroPrevX1 + (m_hero.x1 - m_heroPrevX1) * m_renderAlpha;
                hy1 = m_heroPrevY1 + (m_hero.y1 - m_heroPrevY1) * m_renderAlpha;
            }
            ictx.heroAlive = true;
            ictx.heroW = m_hero.Width();
            ictx.heroH = m_hero.Height();
            ictx.heroX = hx1 + ictx.heroW * 0.5f;
            ictx.heroY = hy1 + ictx.heroH * 0.5f;
            ictx.heroVx = m_hero.vx + m_hero.dashVx;
            ictx.heroVy = m_hero.vy + m_hero.dashVy;
            ictx.heroFacingRight = m_hero.facingRight;
            ictx.heroDashing = (m_ink.dashTimer > 0.0f);
            ictx.heroSlashing = (m_ink.slashTimer > 0.0f);
            ictx.heroSlashAngle = m_ink.slashAngle;

            // Hero movement / dash / slash wind wake impulse for interactive foliage & vines
            const float spdX = ictx.heroVx;
            const float pushDir = (std::fabs(spdX) > 25.0f) ? (spdX > 0.0f ? 1.0f : -1.0f)
                                                            : (ictx.heroFacingRight ? 1.0f : -1.0f);
            const float baseWake = std::min(1.0f, std::fabs(spdX) / 170.0f) * 0.85f;
            const float dashWake = ictx.heroDashing ? 2.10f : 0.0f;
            const float slashWake = ictx.heroSlashing ? 1.55f : 0.0f;
            if (baseWake + dashWake + slashWake > 0.12f) {
                InkWindImpulse& w0 = ictx.winds[ictx.windCount++];
                w0.wx = ictx.heroX;
                w0.wy = ictx.heroY + 4.0f;
                w0.dirX = ictx.heroSlashing ? std::cos(ictx.heroSlashAngle) : pushDir;
                w0.radius = ictx.heroDashing ? 128.0f : (ictx.heroSlashing ? 112.0f : 72.0f);
                w0.strength = std::min(2.6f, baseWake + dashWake + slashWake);
            }
        }
        if (m_ink.boss.active) {
            ictx.boss = &m_ink.boss;
            // Boss dashes & ground shockwaves also bend nearby grass/bamboo!
            if (ictx.windCount < 8 && (std::fabs(m_ink.boss.vx) > 120.0f || m_ink.boss.mainLethal)) {
                InkWindImpulse& wb = ictx.winds[ictx.windCount++];
                wb.wx = m_ink.boss.x; wb.wy = m_ink.boss.y - 16.0f;
                wb.dirX = (m_ink.boss.vx >= 0.0f ? 1.0f : -1.0f);
                wb.radius = 125.0f; wb.strength = 2.0f;
            }
            for (int wi = 0; wi < 4 && ictx.windCount < 8; ++wi) {
                if (m_ink.boss.waves[wi].active) {
                    InkWindImpulse& ww = ictx.winds[ictx.windCount++];
                    ww.wx = m_ink.boss.waves[wi].x; ww.wy = m_ink.boss.waves[wi].y - 8.0f;
                    ww.dirX = (m_ink.boss.waves[wi].vx >= 0.0f ? 1.0f : -1.0f);
                    ww.radius = 96.0f; ww.strength = 2.2f;
                }
            }
        }
        // Populate 16 world-space point lights for rim lighting across ALL Cyber-Ink moods (0..9)!
        auto pushInkRimLight = [&](float wx, float wy, float rad, float inten, float r, float g, float b, bool heroSelf = false) {
            if (ictx.lightCount >= 16) return;
            if (wx < drawCamX - rad || wx > drawCamX + worldViewW + rad ||
                wy < drawCamY - rad || wy > drawCamY + worldViewH + rad) return;
            InkPointLightInfo& pl = ictx.lights[ictx.lightCount++];
            pl.wx = wx; pl.wy = wy; pl.radius = rad; pl.intensity = inten;
            pl.r = r; pl.g = g; pl.b = b; pl.isHeroSelf = heroSelf;
        };
        if (fx.lightCount > 0) {
            for (int li = 0; li < fx.lightCount && ictx.lightCount < 16; ++li) {
                const ShaderLight2D& sl = fx.lights[li];
                const float wx = drawCamX + sl.u * worldViewW;
                const float wy = drawCamY + sl.v * worldViewH;
                const bool isSelf = ictx.heroAlive && (li == 0) &&
                                    (std::hypot(wx - ictx.heroX, wy - ictx.heroY) < 12.0f);
                pushInkRimLight(wx, wy, sl.radius * worldViewH, sl.intensity, sl.r, sl.g, sl.b, isSelf);
            }
        } else {
            // Mood 0 (Dawn) & Mood 1 (Dusk) don't run night darkening, so collect key scene lights directly for crisp rim lighting!
            if (ictx.heroAlive) {
                pushInkRimLight(ictx.heroX, ictx.heroY, 180.0f, 1.15f, 0.92f, 0.98f, 1.0f, true);
            }
            if (m_ink.boss.active) {
                if (m_ink.boss.bossType == 10) {
                    if (m_ink.boss.mainHp > 0) pushInkRimLight(m_ink.boss.x, m_ink.boss.y - 24.0f, 225.0f, 1.38f, 1.0f, 0.28f, 0.36f);
                    if (m_ink.boss.twinActive && m_ink.boss.twinHp > 0) pushInkRimLight(m_ink.boss.twinX, m_ink.boss.twinY, 225.0f, 1.38f, 0.22f, 0.96f, 1.0f);
                } else {
                    pushInkRimLight(m_ink.boss.x, m_ink.boss.y - 26.0f, 225.0f, 1.32f, 1.0f, 0.36f, 0.26f);
                }
            }
            for (const auto& r : m_rects) {
                if (ictx.lightCount >= 16) break;
                if (!r.active || !r.visible) continue;
                if (r.typeId == 185) {
                    pushInkRimLight(r.CenterX(), r.y1 + r.Height() * 0.35f, 165.0f, 1.25f, 1.0f, 0.68f, 0.28f);
                } else if (r.typeId == 58) {
                    pushInkRimLight(r.CenterX(), r.CenterY(), 190.0f, 1.22f, 1.0f, 0.28f, 0.22f);
                } else if (r.typeId == 911 || r.typeId == 923) {
                    pushInkRimLight(r.CenterX(), r.CenterY(), 155.0f, 1.15f, 0.20f, 0.94f, 1.0f);
                }
            }
        }
        m_inkRenderer.SetFrameContext(ictx);
    } else {
        m_inkRenderer.ClearFrameContext();
    }

    if (inkStage) {
        fx.masterEnabled = true;
        fx.retroFilter = 8;
        fx.darkLightMode = 1; // Night lighting runs inside retroMode == 7 post-composite!
        fx.inkMood = m_ink.mood;
        fx.inkDashFlash = m_ink.dashFlash;
        const int bgIdx = std::max(0, std::min(12, m_ink.bgIdx));
        fx.inkBgTexId = m_inkCyberBgs[bgIdx].id;
        fx.inkCyberAmount = 1.0f;
    } else {
        fx.inkMood = 0;
        fx.inkDashFlash = 0.0f;
        fx.inkBgTexId = 0;
        fx.inkCyberAmount = 0.0f;
    }
    fx.scrollX = drawCamX;
    fx.scrollY = drawCamY;
    WinPlatform::SetPostFxParams(fx);
    WinPlatform::BeginScenePass(inkWash ? 0.955f : 0.08f, inkWash ? 0.945f : 0.09f,
                                inkWash ? 0.905f : 0.12f, inkWash ? 0.0f : 1.0f);

    // 1. Background fills baseW x 320 screen (Ink-Wash Shan-Shui scroll renders pixel-perfectly in HLSL)
    // Boss Kill Climax full-screen negative-space Xuan-white & charred-ink slash flash
    if (inkStage && m_ink.boss.active && m_ink.boss.state == InkBossState::Dying && m_ink.boss.killFlashTimer > 0.0f) {
        WinPlatform::SetOrthoProjection(worldViewW, worldViewH);
        m_inkRenderer.DrawInkBossKillFlash(m_ink.boss, drawCamX, drawCamY, worldViewW, worldViewH);
    }
    WinPlatform::SetOrthoProjection(baseW, baseH);
    if (!inkWash && m_bgTex.id) {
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
    if (inkStage) {
        if (fx.inkBgTexId == 0) {
            m_inkRenderer.DrawMidgroundScenery(drawCamX, drawCamY, worldViewW, worldViewH, m_globalTime, m_lightningFlash);
        }
        m_inkRenderer.DrawMidgroundArchitecture(drawCamX, drawCamY, worldViewW, worldViewH, m_globalTime);
        m_inkRenderer.DrawMergedCliffs(m_rects, drawCamX, drawCamY, worldViewW, worldViewH, m_globalTime);
    }
    size_t fgStart = m_rects.size();
    for (size_t i = 0; i < m_rects.size(); ++i) {
        if (m_rects[i].layer > 10) {
            fgStart = i;
            break;
        }
        if (inkStage) {
            m_inkRenderer.DrawEntity(m_rects[i], drawCamX, drawCamY, worldViewW, worldViewH, m_globalTime, m_renderAlpha, debugOverlay);
        } else {
            m_rects[i].Draw(m_atlases, drawCamX, drawCamY, m_globalTime, debugOverlay, m_renderAlpha, inkWash);
        }
    }

    // Draw Laser beams (cinnabar silk telegraph + vermilion-gold core in Ink-Wash mode)
    if (!m_lasers.empty()) {
        if (!inkWash) WinPlatform::SetAdditiveBlending(true);
        for (const auto& lb : m_lasers) {
            float dx = lb.x2 - lb.x1;
            float dy = lb.y2 - lb.y1;
            float len = std::hypot(dx, dy);
            if (len < 1.0f) continue;
            float cx = (lb.x1 + lb.x2) * 0.5f - drawCamX;
            float cy = (lb.y1 + lb.y2) * 0.5f - drawCamY;
            float ang = std::atan2(dy, dx) * kRadToDeg;
            if (lb.warning) {
                WinPlatform::DrawRotatedQuad(cx, cy, len, inkWash ? 1.8f : 2.2f, ang,
                                             inkWash ? Color4{0.82f, 0.16f, 0.11f, 0.58f} : Color4{1.0f, 0.35f, 0.25f, 0.55f});
            } else if (lb.active && lb.puzzleOptical) {
                // Steady interactive puzzle optical light beam (dark-rimmed cyan-gold, clearly non-lethal!)
                WinPlatform::DrawRotatedQuad(cx, cy, len, 9.2f, ang, {0.04f, 0.08f, 0.14f, 0.68f});
                WinPlatform::DrawRotatedQuad(cx, cy, len, 6.2f, ang, {0.14f, 0.80f, 1.00f, 0.88f});
                WinPlatform::DrawRotatedQuad(cx, cy, len, 2.6f, ang, {0.92f, 0.99f, 1.00f, 0.98f});
            } else if (lb.active) {
                WinPlatform::DrawRotatedQuad(cx, cy, len, inkWash ? 10.0f : 13.0f, ang,
                                             inkWash ? Color4{0.88f, 0.16f, 0.11f, 0.58f} : Color4{1.0f, 0.18f, 0.12f, 0.45f});
                WinPlatform::DrawRotatedQuad(cx, cy, len, inkWash ? 3.8f : 4.5f, ang,
                                             inkWash ? Color4{0.98f, 0.86f, 0.44f, 0.96f} : Color4{1.0f, 0.96f, 0.88f, 0.95f});
            }
        }
        if (!inkWash) WinPlatform::SetAdditiveBlending(false);
    }

    // Draw Projectiles (interpolated for smooth high-refresh motion; Ink Stage draws cinnabar ink-orbs)
    const Color4 projTint = inkWash ? Color4{1.0f, 0.20f, 0.12f, 1.0f} : Color4{1.0f, 1.0f, 1.0f, 1.0f};
    for (const auto& p : m_projectiles) {
        float px = p.prevX + (p.x - p.prevX) * m_renderAlpha;
        float py = p.prevY + (p.y - p.prevY) * m_renderAlpha;
        if (inkStage) {
            m_inkRenderer.DrawInkProjectile(px, py, p.vx, p.vy, p.radius, m_globalTime, drawCamX, drawCamY, p.reflected);
            continue;
        }
        float rad = std::atan2(p.vy, p.vx);
        float ang = p.isRocket ? (rad * kRadToDeg + 180.0f) : (rad * kRadToDeg);
        float sy  = (p.isRocket && p.vx > 0.0f) ? -0.5f : 0.5f;
        if (!m_atlases.DrawSpriteCentered(p.sprite, px - drawCamX, py - drawCamY, 0.5f, sy, ang, projTint)) {
            WinPlatform::DrawQuad(px - p.radius - drawCamX, py - p.radius - drawCamY,
                                  p.radius * 2.0f, p.radius * 2.0f, {1.0f, 0.22f, 0.12f, 1.0f});
        }
    }

    // Particles (animated FX sequences, rotating debris chunks, smoke, blood & additive fire/sparks)
    if (!inkStage) {
        for (const auto& p : m_particles) {
            WinPlatform::SetAdditiveBlending(p.additive);
            float alpha = p.fadeOut ? std::max(0.0f, std::min(1.0f, p.life / p.maxLife)) : 1.0f;
            Color4 c = p.tint;
            c.a *= alpha;
            m_atlases.DrawSpriteCentered(p.sprite, p.x - drawCamX, p.y - drawCamY,
                                         p.scale, p.scale, p.angleDeg, c);
        }
        WinPlatform::SetAdditiveBlending(false);
    }

    // Action-driven calligraphy ink marks (land blots, dry wall streaks, dash feibai, blooming death ink & cinnabar drops)
    if (inkWash && !m_inkMarks.empty()) {
        for (const auto& im : m_inkMarks) {
            if (inkStage && im.kind == 2) continue; // Dash/jump calligraphy slashes draw post-Sobel as tapered spindles
            float age = im.maxLife - im.life;
            float grow = (im.growT > 0.001f) ? std::min(1.0f, age / im.growT) : 1.0f;
            float fade = std::min(1.0f, (im.life / std::max(0.05f, im.maxLife)) * (im.kind == 3 ? 1.4f : 2.2f));
            float sc = (im.kind == 3) ? (0.25f + 2.45f * (1.0f - (1.0f - grow) * (1.0f - grow)))
                                      : (0.45f + 0.55f * grow);
            Color4 c = im.color;
            c.a *= fade;
            WinPlatform::DrawRotatedQuad(im.x - drawCamX, im.y - drawCamY, im.w * sc, im.h * sc, im.angleDeg, c);
        }
    }

    // Definitive Edition: Session Death Markers ("Meat Boy Memory" / tiny Cinnabar seal dots in Ink-Wash mode)
    if (m_juiceEnabled && !m_deathMarkers.empty()) {
        for (size_t idx = 0; idx < m_deathMarkers.size(); ++idx) {
            const auto& dm = m_deathMarkers[idx];
            float mx = dm.x - drawCamX;
            float my = dm.y - drawCamY;
            float ageAlpha = 0.22f + 0.28f * ((float)(idx + 1) / (float)m_deathMarkers.size());
            if (inkWash) {
                WinPlatform::DrawQuad(mx - 3.5f, my - 3.5f, 7.0f, 7.0f, {0.84f, 0.16f, 0.11f, std::min(0.86f, ageAlpha + 0.24f)});
                WinPlatform::DrawQuad(mx - 1.5f, my - 1.5f, 3.0f, 3.0f, {0.96f, 0.93f, 0.87f, std::min(0.75f, ageAlpha + 0.15f)});
            } else {
                Color4 mc{ 1.0f, 0.28f, 0.22f, ageAlpha };
                if (dm.deathKind == 2) mc = { 0.38f, 0.88f, 1.0f, ageAlpha };
                else if (dm.deathKind == 3) mc = { 1.0f, 0.55f, 0.16f, ageAlpha };
                WinPlatform::DrawRotatedQuad(mx, my, 9.0f, 2.0f, 45.0f, mc);
                WinPlatform::DrawRotatedQuad(mx, my, 9.0f, 2.0f, -45.0f, mc);
            }
        }
    }

    // Definitive Edition: Practice Mode Checkpoint Flag Beacon (ink bamboo pole + cinnabar pennant in Ink-Wash mode)
    if (m_cpActive && !m_isMiniGame) {
        float cpx = m_cpX + m_hero.Width() * 0.5f - drawCamX;
        float cpy = m_cpY + m_hero.Height() * 0.5f - drawCamY;
        if (inkWash) {
            WinPlatform::DrawQuad(cpx - 1.2f, cpy - 16.0f, 2.4f, 26.0f, {0.10f, 0.14f, 0.12f, 0.95f});
            WinPlatform::DrawQuad(cpx + 1.2f, cpy - 15.0f, 12.0f, 7.5f, {0.84f, 0.16f, 0.11f, 0.94f});
            m_font.Render(cpx - 7.5f, cpy - 27.0f, "CP", 0.21f, {0.76f, 0.15f, 0.11f, 0.95f});
        } else {
            float pulse = 0.38f + 0.08f * std::sin(m_globalTime * 6.0f);
            WinPlatform::SetAdditiveBlending(true);
            m_atlases.DrawSpriteCentered("2x_mushroom_fx", cpx, cpy, pulse, pulse, m_globalTime * 50.0f,
                                         {0.25f, 0.95f, 1.0f, 0.55f});
            WinPlatform::SetAdditiveBlending(false);
            WinPlatform::DrawQuad(cpx - 1.2f, cpy - 14.0f, 2.4f, 24.0f, {0.85f, 0.98f, 1.0f, 0.95f});
            WinPlatform::DrawQuad(cpx + 1.2f, cpy - 14.0f, 11.0f, 7.0f, {0.20f, 0.92f, 1.0f, 0.92f});
            m_font.Render(cpx - 8.0f, cpy - 26.0f, "CP", 0.22f, {0.42f, 0.98f, 1.0f, 0.92f});
        }
    }

    // Flowing 7-node Cinnabar hero scarf (standalone InkEngineStage draws dual-tail scarf inside DrawInkHero)
    if (inkWash && !inkStage) {
        DrawHeroScarf(drawCamX, drawCamY);
    }

    // Definitive Edition: Speedrun PB Ghost Hologram
    DrawGhost(drawCamX, drawCamY);

    // Definitive Edition: Kinetic Afterimage Trails (calligraphy ribbon in standalone Ink Engine mode)
    if (m_juiceEnabled && !m_afterimages.empty()) {
        if (inkStage) {
            InkEngineRenderer::TrailSample samples[33];
            int count = 0;
            const int take = std::min(31, (int)m_afterimages.size());
            for (int i = 0; i < take; ++i) {
                const auto& ai = m_afterimages[(size_t)i];
                samples[count++] = { ai.x, ai.y, std::max(0.0f, std::min(1.0f, ai.life / std::max(0.01f, ai.maxLife))) };
            }
            std::sort(samples, samples + count, [](const InkEngineRenderer::TrailSample& lhs,
                                                   const InkEngineRenderer::TrailSample& rhs) {
                return lhs.lifeRatio < rhs.lifeRatio;
            });
            if (!m_hero.dead && m_hero.inCannonRectIdx < 0) {
                float thX1 = m_hero.x1, thY1 = m_hero.y1;
                if (std::fabs(m_hero.x1 - m_heroPrevX1) < 80.0f && std::fabs(m_hero.y1 - m_heroPrevY1) < 80.0f) {
                    thX1 = m_heroPrevX1 + (m_hero.x1 - m_heroPrevX1) * m_renderAlpha;
                    thY1 = m_heroPrevY1 + (m_hero.y1 - m_heroPrevY1) * m_renderAlpha;
                }
                samples[count++] = { thX1 + m_hero.Width() * 0.5f, thY1 + m_hero.Height() * 0.5f, 1.0f };
            }
            m_inkRenderer.DrawInkTrail(samples, count, drawCamX, drawCamY);
        } else {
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

    // Blood-Moon Temple Boss & sweeping ground shockwaves (inside scene pass for ink contours + night lighting)
    if (inkStage && m_ink.boss.active) {
        m_inkRenderer.DrawInkBoss(m_ink.boss, m_globalTime, drawCamX, drawCamY);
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

        Color4 heroTint = inkWash ? Color4{1.0f, 0.98f, 0.94f, 1.0f} : Color4{1.0f, 1.0f, 1.0f, 1.0f};
        if (m_hero.invulnTimer > 0.0f) {
            heroTint.a = (((int)(m_globalTime * 22.0f) & 1) == 0) ? 0.45f : 1.0f;
        } else if (m_hero.teleporting) {
            heroTint = {0.65f, 0.90f, 1.0f, 0.65f};
        }

        if (inkStage && !hiddenInUfo) {
            const bool onSurface = (m_hero.onGround || m_hero.onCeiling ||
                                    m_hero.onGroundSubsteps > 0 || m_hero.onCeilingSubsteps > 0);
            const bool onCeilVis = (m_hero.onCeiling || (m_hero.onCeilingSubsteps > 0 && m_hero.surfaceYDir < 0) ||
                                    (m_hero.gravityDir < 0.0f));
            const bool onWallVis = (!onSurface && m_hero.onWallSlideSubsteps > 0);
            m_inkRenderer.DrawInkHero(hcx, hcy, m_hero.Width(), m_hero.Height(), sizeMul,
                                      m_squashX, m_squashY, m_hero.facingRight, onSurface,
                                      onCeilVis, onWallVis, m_hero.lastWallNormal,
                                      m_hero.vx + m_hero.dashVx, m_hero.vy + m_hero.dashVy,
                                      m_hero.lastAirAngleDeg, m_hero.saltoRemaining, m_hero.saltoSpinDir,
                                      m_hero.invulnTimer, m_hero.teleporting, m_levelComplete, m_completeTimer,
                                      m_scarfX, m_scarfY, m_scarfInit, drawCamX, drawCamY, m_globalTime,
                                      m_ink.dashCharges > 0, m_ink.dashTimer > 0.0f,
                                      m_ink.slashTimer > 0.0f, m_ink.slashAngle);
        } else if (!hiddenInUfo && (m_isMiniGame || m_selectedCharacter == 7)) {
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
                                    (m_hero.gravityDir < 0.0f));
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
        if (!m_isMiniGame && !inkStage) {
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
        if (inkStage) {
            m_inkRenderer.DrawEntity(m_rects[i], drawCamX, drawCamY, worldViewW, worldViewH, m_globalTime, m_renderAlpha, debugOverlay);
        } else {
            m_rects[i].Draw(m_atlases, drawCamX, drawCamY, m_globalTime, debugOverlay, m_renderAlpha, inkWash);
        }
    }

    // Foreground extreme weather particles (storm rain, splashes, embers & lightning; poetic weather renders after EndScenePass)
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

    // Post-Sobel Ink Engine atmosphere (cliff tufts, bamboo groves & ink swallows remain crisp and painterly)
    if (inkStage) {
        WinPlatform::SetOrthoProjection(worldViewW, worldViewH);
        m_inkRenderer.DrawPostAtmosphere(m_rects, drawCamX, drawCamY, worldViewW, worldViewH, m_globalTime, m_renderAlpha);
        m_inkRenderer.DrawDynamicRimHighlights(drawCamX, drawCamY, m_globalTime);
        if (m_ink.boss.active) {
            m_inkRenderer.DrawInkBossPost(m_ink.boss, m_globalTime, drawCamX, drawCamY);
        }
        if (m_ink.slashTimer > 0.0f && !m_hero.dead) {
            float shX1 = m_hero.x1;
            float shY1 = m_hero.y1;
            if (std::fabs(m_hero.x1 - m_heroPrevX1) < 80.0f && std::fabs(m_hero.y1 - m_heroPrevY1) < 80.0f) {
                shX1 = m_heroPrevX1 + (m_hero.x1 - m_heroPrevX1) * m_renderAlpha;
                shY1 = m_heroPrevY1 + (m_hero.y1 - m_heroPrevY1) * m_renderAlpha;
            }
            const float shCX = shX1 + m_hero.Width() * 0.5f;
            const float shCY = shY1 + m_hero.Height() * 0.5f;
            const float prog = 1.0f - (m_ink.slashTimer / std::max(0.01f, m_ink.slashDuration));
            m_inkRenderer.DrawInkSlash(shCX, shCY, m_ink.slashAngle, m_ink.slashSwingFlip, prog, drawCamX, drawCamY);
        }
        for (const auto& im : m_inkMarks) {
            if (im.kind != 2) continue;
            float age = im.maxLife - im.life;
            float grow = (im.growT > 0.001f) ? std::min(1.0f, age / im.growT) : 1.0f;
            float fade = std::min(1.0f, (im.life / std::max(0.05f, im.maxLife)) * 2.2f);
            float sc = 0.45f + 0.55f * grow;
            Color4 c = im.color;
            c.a *= fade;
            float px = im.x - drawCamX;
            float py = im.y - drawCamY;
            float rad = im.angleDeg * (kPi / 180.0f);
            float dfx = std::cos(rad), dfy = std::sin(rad);
            float drx = -dfy, dry = dfx;
            float hl = im.w * sc * 0.52f;
            float ht = im.h * sc * 0.48f;
            WinPlatform::DrawPolyQuad(
                px + dfx * hl, py + dfy * hl, { c.r, c.g, c.b, c.a * 0.18f },
                px + dfx * hl * 0.22f - drx * ht, py + dfy * hl * 0.22f - dry * ht, c,
                px - dfx * hl, py - dfy * hl, { c.r, c.g, c.b, 0.0f },
                px + dfx * hl * 0.22f + drx * ht, py + dfy * hl * 0.22f + dry * ht, c);
        }
        // Post-Sobel Nano Banana impact starburst VFX
        for (const auto& fxItem : m_ink.bursts) {
            const float ratio = std::max(0.0f, std::min(1.0f, fxItem.life / std::max(0.01f, fxItem.maxLife)));
            const float expand = 0.55f + (1.0f - ratio) * 0.85f;
            m_inkRenderer.DrawInkBurst(fxItem.x, fxItem.y, fxItem.size * expand,
                                       fxItem.angleDeg + (1.0f - ratio) * 32.0f,
                                       ratio, fxItem.tint, drawCamX, drawCamY);
        }
        // Unified subtle Xuan-paper micro-grain & soft cinematic corner vignette (binds bg + stone + sprites cleanly)
        m_inkRenderer.DrawUnifiedPaperFinish(worldViewW, worldViewH, m_globalTime);
    }

    // Post-composite poetic weather (sakura petals, ink bamboo leaves & crisp drizzle stay luminous without Sobel darkening)
    bool hasPostPoetic = false;
    for (const auto& wp : m_weather) {
        if (wp.kind >= 4 && wp.kind <= 6) { hasPostPoetic = true; break; }
    }
    if (hasPostPoetic) {
        WinPlatform::SetOrthoProjection(worldViewW, worldViewH);
        for (const auto& wp : m_weather) {
            if (wp.kind == 6) {
                float a = std::min(1.0f, wp.life * 1.2f);
                float ang = std::atan2(wp.vy, wp.vx) * kRadToDeg;
                Color4 c = wp.color; c.a *= a;
                WinPlatform::DrawRotatedQuad(wp.x - drawCamX, wp.y - drawCamY, wp.len, 1.0f, ang, c);
            } else if (wp.kind == 4) {
                // Soft rounded atmospheric mist / ash speck (6-segment feathered fan, zero sharp points)
                const float fade = std::min(1.0f, wp.life * 0.9f);
                const float px = wp.x - drawCamX, py = wp.y - drawCamY;
                const float r = std::max(1.8f, std::min(4.2f, wp.scale));
                const Color4 coreCol{ wp.color.r, wp.color.g, wp.color.b, wp.color.a * fade };
                const Color4 edgeCol{ wp.color.r, wp.color.g, wp.color.b, 0.0f };
                constexpr int kSegs = 6;
                constexpr float kStep = 6.2831853f / (float)kSegs;
                for (int s = 0; s < kSegs; ++s) {
                    const float a0 = (float)s * kStep;
                    const float a1 = (float)(s + 1) * kStep;
                    WinPlatform::DrawTriangle(px, py, coreCol,
                                              px + std::cos(a0) * r, py + std::sin(a0) * r, edgeCol,
                                              px + std::cos(a1) * r, py + std::sin(a1) * r, edgeCol);
                }
            } else if (wp.kind == 5) {
                // Tiny soft rounded drifting mist-wisp oval (zero sharp spear points)
                const float fade = std::min(1.0f, wp.life * 0.9f);
                const float px = wp.x - drawCamX, py = wp.y - drawCamY;
                const float rad = wp.angleDeg * (kPi / 180.0f);
                const float ca = std::cos(rad), sa = std::sin(rad);
                const float rx = 3.2f * wp.scale;
                const float ry = 1.35f * wp.scale;
                const Color4 coreCol{ wp.color.r, wp.color.g, wp.color.b, std::min(0.36f, wp.color.a) * fade };
                const Color4 edgeCol{ wp.color.r, wp.color.g, wp.color.b, 0.0f };
                constexpr int kSegs = 6;
                constexpr float kStep = 6.2831853f / (float)kSegs;
                for (int s = 0; s < kSegs; ++s) {
                    const float a0 = (float)s * kStep;
                    const float a1 = (float)(s + 1) * kStep;
                    const float lx0 = std::cos(a0) * rx, ly0 = std::sin(a0) * ry;
                    const float lx1 = std::cos(a1) * rx, ly1 = std::sin(a1) * ry;
                    WinPlatform::DrawTriangle(px, py, coreCol,
                                              px + lx0 * ca - ly0 * sa, py + lx0 * sa + ly0 * ca, edgeCol,
                                              px + lx1 * ca - ly1 * sa, py + lx1 * sa + ly1 * ca, edgeCol);
                }
            }
        }
    }
    // Boss Kill Climax full-screen negative-space Xuan-white & charred-ink slash flash
    if (inkStage && m_ink.boss.active && m_ink.boss.state == InkBossState::Dying && m_ink.boss.killFlashTimer > 0.0f) {
        WinPlatform::SetOrthoProjection(worldViewW, worldViewH);
        m_inkRenderer.DrawInkBossKillFlash(m_ink.boss, drawCamX, drawCamY, worldViewW, worldViewH);
    }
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
