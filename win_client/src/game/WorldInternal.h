#pragma once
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

namespace WorldDetail {

inline constexpr float kFixedDt = 1.0f / 60.0f;
inline constexpr float kMiniGameGravity = 3500.0f;    // SetupSprites tid=199 mini-game mode (0x50fd0..0x51006): g=3500 -> ~72.9px hop!
inline constexpr float kWallSlideVy = 40.0f;          // gameRect::ProcessCharacter (0x0005bcdc)
inline constexpr float kWaterGravityMul = 0.4f;       // gameRect::Process (0x0005c526): water timer [0x154] -> g * 0.4
inline constexpr float kWaterMaxVy = 150.0f;          // gameRect::Process (0x0005c59e): water max fall = 150
inline constexpr float kSandGravityMul = 2.0f;        // gameRect::Process (0x0005c53e): sand timer [0x164] -> g * 2.0
inline constexpr float kSandSinkVy = 130.0f;          // gameRect::Process (0x0005c546): quicksand sink = +130 px/s
inline constexpr float kMaxVy = 600.0f;               // gameRect::Process (0x0005c570)
inline constexpr float kJumpVel = -300.0f;            // gameRect::Process (0x0005c7a2)
inline constexpr float kJumpHoldDuration = 0.20f;     // gameRect::Jump (0x0005755e)
inline constexpr float kMaxRunSpeed = 350.0f;         // ProcessKeyboardControls (0x00086a72)
inline constexpr float kDpadAccelPerFrame = 90.0f;    // ProcessKeyboardControls (0x00086a78): g_dpad_acceleration=90/frame -> 350 in 4 frames
inline constexpr float kWallJumpBase = 800.0f;        // gameRect::Jump (0x000575a6)
inline constexpr float kJumpBufferTime = 0.10f;
inline constexpr float kPi = 3.14159265f;
inline constexpr float kRadToDeg = 57.2957795f;
inline constexpr float kHeroMiniScaleMul = 0.70f;     // ProcessCustom (0x0005b18c): hero[0xb8] = 0.70f -> 0.336f
inline constexpr float kHeroGiantScaleMul = 1.45f;    // Symmetric reciprocal of 0.70f for Giant (GrowPortal / Tuning)
inline constexpr float kSaltoAngularVel = 23.0f;      // ProcessCharacter (0x0005bb08): 23.0 rad/s (~0.273s 360-deg flip)

inline float GetHeroScaleMul(int sizeState) {
    return (sizeState < 0) ? kHeroMiniScaleMul : ((sizeState > 0) ? kHeroGiantScaleMul : 1.0f);
}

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

inline constexpr CharacterSpec kCharSpecs[8] = {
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

inline const CharacterSpec& GetCharSpec(int id) {
    if (id < 0 || id >= 8) return kCharSpecs[0];
    return kCharSpecs[id];
}

inline std::string FormatSpriteFrame(const char* prefix, int frames, int frameIdx, bool clamp) {
    if (!prefix) return "hero_breath_01";
    if (frames <= 1) return prefix;
    int fi = std::max(0, frameIdx);
    int n = clamp ? std::min(frames, fi + 1) : ((fi % frames) + 1);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%s%02d", prefix, n);
    return buf;
}

inline constexpr const char* kJumpSfx[5] = { "jump1", "jump2", "jump3", "jump4", "jump5" };
inline constexpr const char* kJumpVoiceSfx[7] = { "jump_voice1", "jump_voice2", "jump_voice3", "jump_voice4", "jump_voice5", "jump_voice6", "jump_voice7" };
inline constexpr const char* kDblJumpSfx[4] = { "double_jump1", "double_jump2", "double_jump3", "double_jump4" };
inline constexpr const char* kDblJumpVoiceSfx[7] = { "double_jump_voice1", "double_jump_voice2", "double_jump_voice3", "double_jump_voice4", "double_jump_voice5", "double_jump_voice6", "double_jump_voice7" };
inline constexpr const char* kLandSfx[3] = { "land1", "land2", "land3" };
inline constexpr const char* kWallStickSfx[3] = { "stick_wall1", "stick_wall2", "stick_wall3" };
inline constexpr const char* kDeathSfx[3] = { "death1", "death2", "death3" };
inline constexpr const char* kDeathLightSfx[3] = { "death_light1", "death_light2", "death_light3" };
inline constexpr const char* kFallSfx[5] = { "character_fall1", "character_fall2", "character_fall3", "character_fall4", "character_fall5" };
inline constexpr const char* kWaterSfx[3] = { "water_splash", "water_splash1", "water_splash2" };
inline constexpr const char* kSandSfx[3] = { "sand_splash1", "sand_splash2", "sand_splash3" };
inline constexpr const char* kMonsterSfx[3] = { "teeth_monster", "teeth_monster1", "teeth_monster2" };
inline constexpr const char* kBirdSfx[9] = { "bird1", "bird2", "bird3", "bird5", "bird7", "bird9", "bird1x", "bird2x", "bird3x" };

inline bool Overlaps(float ax1, float ay1, float ax2, float ay2,
                     float bx1, float by1, float bx2, float by2) {
    return ax1 < bx2 && ax2 > bx1 && ay1 < by2 && ay2 > by1;
}

inline bool CircleHitsBox(float cx, float cy, float r,
                          float bx1, float by1, float bx2, float by2) {
    float closestX = std::max(bx1, std::min(cx, bx2));
    float closestY = std::max(by1, std::min(cy, by2));
    float dx = cx - closestX;
    float dy = cy - closestY;
    return (dx * dx + dy * dy) < (r * r);
}

inline bool CapsuleHitsBox(float ax, float ay, float bx, float by, float r,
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

inline bool HazardAabbHitsHero(const GameRect& r, float hx1, float hy1, float hx2, float hy2) {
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

inline float WrapAngle(float a) {
    while (a > kPi) a -= 2.0f * kPi;
    while (a < -kPi) a += 2.0f * kPi;
    return a;
}

inline float RandRange(float lo, float hi) {
    return lo + (hi - lo) * ((float)std::rand() / (float)RAND_MAX);
}

inline float InkPointToSegDistSq(float px, float py, float x1, float y1, float x2, float y2) {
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

inline void GetInkBossHitbox(const InkBossState& b, float& bx1, float& by1, float& bx2, float& by2, float& hitCY) {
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
        case 12: bx1 = b.x - 24.0f; by1 = b.y - 30.0f; bx2 = b.x + 24.0f; by2 = b.y + 26.0f; hitCY = b.y; break;
        default: bx1 = b.x - 20.0f; by1 = b.y - 46.0f; bx2 = b.x + 20.0f; by2 = b.y;         hitCY = b.y - 24.0f; break;
    }
}

inline void GetInkTwinHitbox(const InkBossState& b, float& tx1, float& ty1, float& tx2, float& ty2, float& hitCY) {
    tx1 = b.twinX - 18.0f;
    ty1 = b.twinY - 18.0f;
    tx2 = b.twinX + 18.0f;
    ty2 = b.twinY + 18.0f;
    hitCY = b.twinY;
}

inline int AllocBossBlade(InkBossState& b, int fallbackKind) {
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

} // namespace WorldDetail
