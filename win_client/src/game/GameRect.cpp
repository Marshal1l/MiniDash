#include "game/GameRect.h"
#include "game/InkMechanismCatalog.h"
#include "engine/TypeMap.h"
#include "engine/ThemeCatalog.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>

namespace {
    constexpr float kRadToDeg = 57.2957795f;
    constexpr float kPiHalf = 1.5707963f;

    // Exact 32 Secret Item sprites matching lib_mini_dash_ndk.so (0x10eb5c..0x10ee28) & secret_items.cfg
    constexpr const char* kSecretItemSprites[32] = {
        "secret_item_alien_egg",
        "secret_item_angrybird",
        "secret_item_bejuweled",
        "secret_item_bfg",
        "secret_item_burger",
        "secret_item_calculator",
        "secret_item_candy",
        "secret_item_death_worm",
        "secret_item_finger",
        "secret_item_fruit_ninja",
        "secret_item_hl_crowbar",
        "secret_item_impossible",
        "secret_item_joker",
        "secret_item_kenny",
        "secret_item_mario_cap",
        "secret_item_minecraft",
        "secret_item_nemo",
        "secret_item_nunchaku",
        "secret_item_pacman",
        "secret_item_ring",
        "secret_item_predator_helmet",
        "secret_item_scissors",
        "secret_item_scrabble",
        "secret_item_shrek_cookie",
        "secret_item_simpsons_doughnut",
        "secret_item_splinter_cell",
        "secret_item_terminator",
        "secret_item_tetris",
        "secret_item_toiletsink",
        "secret_item_worms_sheep",
        "secret_item_zombie",
        "secret_item_knight"
    };

    bool ContainsCI(const std::string& s, const char* sub) {
        return s.find(sub) != std::string::npos;
    }

    float SafeFloat(float v, float maxAbs) {
        if (!std::isfinite(v) || std::fabs(v) > maxAbs) return 0.0f;
        return v;
    }

    Color4 MulColor(const Color4& a, const Color4& b) {
        return { a.r * b.r, a.g * b.g, a.b * b.b, a.a * b.a };
    }

    int PosMod(int v, int m) {
        if (m <= 0) return 0;
        int r = v % m;
        return (r < 0) ? (r + m) : r;
    }

    float InterpWrappedAngle(float cur, float prev, float alpha) {
        if (alpha >= 0.999f) return cur;
        float d = cur - prev;
        while (d > 3.14159265f) d -= 6.2831853f;
        while (d < -3.14159265f) d += 6.2831853f;
        return (std::fabs(d) < 1.5f) ? (prev + d * alpha) : cur;
    }

    bool IsSpikeTypeId(int tid) {
        switch (tid) {
        case 23: case 115: case 174: case 175: case 176: case 245:
        case 402: case 403: case 407: case 408: case 416: case 424:
        case 463: case 469: case 496: case 570: case 603:
            return true;
        default:
            return false;
        }
    }

    bool IsSpikeRect(const GameRect& r) {
        if (r.typeId == 740) return false;
        if (r.kind != RectKind::Hazard || r.mech != MechType::None || r.isCircularHazard) return false;
        return IsSpikeTypeId(r.typeId) || ContainsCI(r.spriteName, "spike");
    }

    bool IsSawTypeId(int tid) {
        switch (tid) {
        case 21: case 26: case 27: case 111: case 459: case 633: case 634:
            return true;
        default:
            return false;
        }
    }

    bool IsSawRect(const GameRect& r) {
        if (r.kind != RectKind::Hazard || r.mech != MechType::None || !r.isCircularHazard) return false;
        return IsSawTypeId(r.typeId) ||
               (ContainsCI(r.spriteName, "circular_") && !ContainsCI(r.spriteName, "circular_block"));
    }

    bool IsSpecialNonGenericSolid(int tid, float w) {
        if (tid == 423 && w <= 68.0f) return true;
        switch (tid) {
        case 16:  case 48:  case 49:  case 50:  case 51:  case 56:
        case 200: case 201: case 202: case 203: case 208: case 261:
        case 263: case 347: case 412: case 422: case 489: case 505:
        case 691: case 692: case 693: case 694: case 705: case 722:
        case 723: case 728: case 729: case 737: case 738: case 743:
        case 744: case 748:
            return true;
        default:
            return false;
        }
    }
}

void GameRect::ClearThemeSkin() {
    skinSpriteOverride.clear();
    skinFitToBox = false;
    skinIsSpike = false;
    skinIsSaw = false;
    skinTileCols = 1;
    skinTileRows = 1;
}

void GameRect::ApplyThemeSkin(int themeIdx, SpriteAtlasManager& atlases) {
    ClearThemeSkin();
    if (themeIdx < 0 || themeIdx >= ThemeCatalog::kThemeCount) return;
    if (isFreeSize) return;
    if (kind == RectKind::Decor || kind == RectKind::ExitDoor ||
        kind == RectKind::Collectible || kind == RectKind::SecretItem ||
        kind == RectKind::Portal || kind == RectKind::PlayerSpawn ||
        kind == RectKind::CrumbleBlock) {
        return;
    }
    if (mech != MechType::None && mech != MechType::BreakBrick) return;

    const auto& ts = ThemeCatalog::GetThemeTileset(themeIdx);
    const float w = Width();
    const float h = Height();
    if (w < 1.0f || h < 1.0f) return;

    if (mech == MechType::BreakBrick) {
        if (ts.sprBrick && ts.sprBrick[0]) {
            skinSpriteOverride = ts.sprBrick;
            skinFitToBox = true;
            skinTileCols = 1;
            skinTileRows = 1;
        }
        return;
    }

    if (IsSawRect(*this)) {
        skinSpriteOverride = ts.sprSaw ? ts.sprSaw : "2x_circular_40x40_01";
        skinFitToBox = true;
        skinIsSaw = true;
        return;
    }

    if (IsSpikeRect(*this)) {
        const float baseLen = rotated90 ? h : w;
        if (ts.tileSpike && ts.sprSpikeSmall) {
            skinSpriteOverride = ts.sprSpikeSmall;
            skinTileCols = std::max(1, std::min(16, (int)std::round(baseLen / 20.0f)));
        } else if (baseLen >= 34.0f && ts.sprSpikeWide) {
            skinSpriteOverride = ts.sprSpikeWide;
            skinTileCols = 1;
        } else if (ts.sprSpikeSmall) {
            skinSpriteOverride = ts.sprSpikeSmall;
            skinTileCols = 1;
        }
        if (!skinSpriteOverride.empty()) {
            skinFitToBox = true;
            skinIsSpike = true;
        }
        return;
    }

    if (kind == RectKind::Solid && mech == MechType::None) {
        if (IsSpecialNonGenericSolid(typeId, w)) return;
        const float aspect = w / std::max(1.0f, h);
        const char* spr = ts.sprSquare;
        if (h <= 26.0f && aspect >= 2.2f) spr = ts.sprSlab;
        else if (aspect >= 1.55f) spr = ts.sprWide;
        else if (w >= 56.0f && h >= 56.0f) spr = ts.sprBigSquare;
        if (!spr || !spr[0]) return;

        int spW = 0, spH = 0;
        atlases.GetSpriteSize(spr, spW, spH);
        const float natW = std::max(16.0f, (float)spW * 0.5f);
        const float natH = std::max(16.0f, (float)spH * 0.5f);
        int cols = 1, rows = 1;
        if (ts.tileSquare || (natW <= 55.0f && (w > natW * 1.45f || h > natH * 1.45f)) ||
            w > natW * 1.75f || h > natH * 1.75f) {
            cols = std::max(1, std::min(16, (int)std::round(w / natW)));
            rows = std::max(1, std::min(16, (int)std::round(h / natH)));
        }
        skinSpriteOverride = spr;
        skinFitToBox = true;
        skinTileCols = cols;
        skinTileRows = rows;
    }
}

void GameRect::ApplyCustomBoxFitIfNeeded(SpriteAtlasManager& atlases) {
    ClearThemeSkin();
    if (isFreeSize || spriteName.empty()) return;
    if (mech != MechType::None) return;
    const bool isSpike = IsSpikeRect(*this);
    if (kind != RectKind::Solid && !isSpike) return;

    const float w = Width();
    const float h = Height();
    if (w < 1.0f || h < 1.0f) return;

    int spW = 0, spH = 0;
    if (!atlases.GetSpriteSize(spriteName, spW, spH) || spW <= 0 || spH <= 0) return;
    const float natW = std::max(8.0f, (float)spW * 0.5f);
    const float natH = std::max(8.0f, (float)spH * 0.5f);
    if (std::fabs(w - natW) <= std::max(natW, w) * 0.25f &&
        std::fabs(h - natH) <= std::max(natH, h) * 0.25f) {
        return;
    }

    if (isSpike) {
        const float baseLen = rotated90 ? h : w;
        skinSpriteOverride = spriteName;
        skinFitToBox = true;
        skinIsSpike = true;
        skinTileCols = std::max(1, std::min(16, (int)std::round(baseLen / std::max(12.0f, natW))));
    } else {
        skinSpriteOverride = spriteName;
        skinFitToBox = true;
        skinTileCols = std::max(1, std::min(16, (int)std::round(w / natW)));
        skinTileRows = std::max(1, std::min(16, (int)std::round(h / natH)));
    }
}

void GameRect::InitFromRaw(const RawGameRectData& raw, int worldId, SpriteAtlasManager& atlases) {
    uid = raw.uid;
    typeId = raw.typeId;
    layer = raw.layer;
    rawX1 = raw.x1;
    rawY1 = raw.y1;
    rawX2 = raw.x2;
    rawY2 = raw.y2;
    spawnRawX1 = rawX1;
    spawnRawY1 = rawY1;
    spawnRawX2 = rawX2;
    spawnRawY2 = rawY2;

    isSolid = (raw.isPassable == 0);
    origSolid = isSolid;
    flipX = (raw.flipX != 0);
    origFlipX = flipX;
    flipY = (raw.flipY != 0);
    rotated90 = (raw.rotated90 != 0);
    isFreeSize = (raw.isFreeSize != 0);
    drawAtEndPoint = (raw.drawAtEndPoint != 0);

    scale = raw.scale;
    if (!std::isfinite(scale) || scale < 0.1f) scale = 1.0f;
    if (scale > 5.0f) scale = 5.0f;
    aimAngle = SafeFloat(raw.aimAngle, 20.0f);
    rawAnimSpeed = SafeFloat(raw.animSpeed, 100.0f);
    animSpeed = (rawAnimSpeed > 0.05f && rawAnimSpeed < 60.0f) ? rawAnimSpeed : 10.0f;
    hitPadX = raw.hitPadX;
    hitPadY = raw.hitPadY;

    // Exact ProcessAnimation fields from GameRectDataGet (0x00062b49)
    moveDirX = (raw.moveDirX == 0) ? 1 : raw.moveDirX;
    moveDirY = (raw.moveDirY == 0) ? 1 : raw.moveDirY;
    resetOnLoopX = (raw.resetOnLoopX != 0);
    resetOnLoopY = (raw.resetOnLoopY != 0);
    moveDurationX = SafeFloat(raw.moveDurationX, 1000.0f);
    movePauseX    = SafeFloat(raw.movePauseX, 1000.0f);
    moveVelX      = SafeFloat(raw.moveVelX, 5000.0f);
    moveDurationY = SafeFloat(raw.moveDurationY, 1000.0f);
    movePauseY    = SafeFloat(raw.movePauseY, 1000.0f);
    moveVelY      = SafeFloat(raw.moveVelY, 5000.0f);

    triggerOnApproach = (raw.triggerOnApproach != 0);
    trigDistX = raw.trigDistX;
    trigDistY = raw.trigDistY;

    orbitPhase        = SafeFloat(raw.orbitPhase, 100.0f);
    orbitSpeed        = SafeFloat(raw.orbitSpeed, 1000.0f);
    orbitRadius       = SafeFloat(raw.orbitRadius, 5000.0f);
    orbitPendulumMode = (raw.orbitPendulumMode != 0);
    orbitAmp          = SafeFloat(raw.orbitAmp, 100.0f);

    parentUid = raw.parentUid;
    parentIdx = -1;
    parentOffsetX = 0.0f;
    parentOffsetY = 0.0f;

    param1 = SafeFloat(raw.param1, 100000.0f);
    param2 = SafeFloat(raw.param2, 100000.0f);
    param3 = SafeFloat(raw.param3, 100000.0f);
    secretIndex = -1;

    // Exact GameRectDataGet (0x62d28..0x62d4e) & gameRect::Draw (0x55eec..0x55f0c): per-rect RGBA color!
    auto clampChannel = [](int32_t v) -> float {
        return (float)std::max(0, std::min(255, (int)v)) / 255.0f;
    };
    rectColor = {
        clampChannel(raw.colorR),
        clampChannel(raw.colorG),
        clampChannel(raw.colorB),
        clampChannel(raw.colorA)
    };
    // Exact SetupSprites (0x51b2c) & CustomDrawPre (0x54b46): tid=258 light cones render with GL_SRC_ALPHA, GL_ONE!
    additiveBlend = (typeId == 258);

    vx = 0.0f;
    vy = 0.0f;
    collected = false;
    active = true;
    visible = (typeId != 199 && typeId != 904 && typeId != 910 &&
               typeId != 928 && typeId != 929 && typeId != 930 &&
               typeId != 931 && typeId != 932 && typeId != 933 &&
               typeId != 934 && typeId != 935 && typeId != 936 &&
               typeId != InkTid::kBoss12 && typeId != InkTid::kBoss13);
    crumbleTimer = -1.0f;

    SetupSpriteAndKind(worldId, atlases);
    UpdateCoordinates();

    spawnX1 = x1;
    spawnY1 = y1;
    spawnX2 = x2;
    spawnY2 = y2;
    baseX1 = spawnRawX1;
    baseY1 = spawnRawY1;
    prevX1 = x1;
    prevY1 = y1;
    renderPrevX1 = x1;
    renderPrevY1 = y1;
    renderPrevRawX1 = rawX1;
    renderPrevRawY1 = rawY1;
    renderPrevRawX2 = rawX2;
    renderPrevRawY2 = rawY2;
    renderPrevAimAngle = curAimAngle;
    renderPrevMechTimer = mechTimer;

    if (mech == MechType::PendulumAxe) {
        if (isFreeSize) {
            pendulumPivotX = rawX1;
            pendulumPivotY = rawY1;
            pendulumBaseAngle = std::atan2(rawY2 - rawY1, rawX2 - rawX1);
            pendulumLength = std::hypot(rawX2 - rawX1, rawY2 - rawY1);
            if (pendulumLength < 20.0f) pendulumLength = 80.0f;
        } else {
            pendulumPivotX = (x1 + x2) * 0.5f;
            pendulumPivotY = y1;
            pendulumBaseAngle = kPiHalf;
            pendulumLength = std::max(40.0f, Height());
        }
    }

    // Exact circular hazard radii from SetupSprites (this[0x234] = r^2)
    isCircularHazard = false;
    hazardRadius = 0.0f;
    if (kind == RectKind::Hazard) {
        switch (typeId) {
        case 21:  isCircularHazard = true; hazardRadius = 52.0f; break; // r^2=2704 circular_100x100
        case 26:  isCircularHazard = true; hazardRadius = 22.0f; break; // r^2=484  circular_40x40
        case 27:  isCircularHazard = true; hazardRadius = 37.0f; break; // r^2=1369 circular_70x70
        case 111: isCircularHazard = true; hazardRadius = 20.0f; break; // r^2=400  w2_circular_40x40
        case 173: isCircularHazard = true; hazardRadius = 15.0f; break; // r^2=225  w2_monstr_30x20
        case 197: isCircularHazard = true; hazardRadius = 25.0f; break; // val_60x60 crusher roller
        case 501: isCircularHazard = true; hazardRadius = 25.0f; break; // r^2=625 w2_val_60x50 crusher roller (0x4fbe8)
        case 260: isCircularHazard = true; hazardRadius = 15.0f; break; // r^2=225  flamer_flame
        case 262: isCircularHazard = true; hazardRadius = 10.0f; break; // r^2=100  bolter_pod
        case 264: isCircularHazard = true; hazardRadius = 10.0f; break; // r^2=100  bolter_pod_lighting
        case 459: isCircularHazard = true; hazardRadius = 30.0f; break; // r^2=900  bonus5_circular
        case 464: isCircularHazard = true; hazardRadius = 5.0f;  break; // r^2=25   bonus5_spikeball_16x16
        case 488: isCircularHazard = true; hazardRadius = 45.0f; break; // r^2=2025 bonus7_deathball
        case 500: isCircularHazard = true; hazardRadius = 19.0f; break; // r^2=361  w2_spikeball_50x50
        case 606: isCircularHazard = true; hazardRadius = 22.0f; break; // r^2=484  w3_ladybird
        case 633: isCircularHazard = true; hazardRadius = 20.0f; break; // r^2=400  w3_circular_40x40
        case 634: isCircularHazard = true; hazardRadius = 32.0f; break; // r^2=1024 w3_circular_70x70
        case 902: isCircularHazard = true; hazardRadius = 13.0f; break; // Ink Talisman Spirit
        case InkTid::kPogoSaw:
            isCircularHazard = true;
            hazardRadius = std::max(10.0f, std::min(Width(), Height()) * 0.43f);
            break;
        default:
            if (ContainsCI(spriteName, "circular_") && !ContainsCI(spriteName, "circular_block")) {
                isCircularHazard = true;
                hazardRadius = std::min(Width(), Height()) * 0.44f;
            } else if (ContainsCI(spriteName, "spikeball")) {
                isCircularHazard = true;
                hazardRadius = std::min(Width(), Height()) * 0.42f;
            }
            break;
        }
    }

    ResetMechanicState();
}

void GameRect::SetPosition(float nx1, float ny1) {
    float dx = nx1 - x1;
    float dy = ny1 - y1;
    x1 = nx1;
    y1 = ny1;
    x2 += dx;
    y2 += dy;
    rawX1 += dx;
    rawY1 += dy;
    rawX2 += dx;
    rawY2 += dy;
    centerX = (x1 + x2) * 0.5f;
    centerY = (y1 + y2) * 0.5f;
}

void GameRect::SetRawPos1(float nx1, float ny1) {
    if (!isFreeSize) {
        float dx = nx1 - rawX1;
        float dy = ny1 - rawY1;
        rawX1 = nx1;
        rawY1 = ny1;
        rawX2 += dx;
        rawY2 += dy;
    } else {
        // Exact ProcessAnimation (0x54596/0x545c4): for isFreeSize rects, only (rawX1, rawY1)
        // moves while (rawX2, rawY2) remains anchored at the pivot so beams/pendulums rotate!
        rawX1 = nx1;
        rawY1 = ny1;
    }
    UpdateCoordinates();
}

void GameRect::ResetMechanicState() {
    isSolid = origSolid;
    flipX = origFlipX;
    collected = false;
    active = true;
    visible = (typeId != 199 && typeId != 904 && typeId != 910 &&
               typeId != 928 && typeId != 929 && typeId != 930 &&
               typeId != 931 && typeId != 932 && typeId != 933 &&
               typeId != 934 && typeId != 935 && typeId != 936 &&
               typeId != InkTid::kBoss12 && typeId != InkTid::kBoss13);
    crumbleTimer = -1.0f;
    rawX1 = spawnRawX1; rawY1 = spawnRawY1;
    rawX2 = spawnRawX2; rawY2 = spawnRawY2;
    x1 = spawnX1; y1 = spawnY1;
    x2 = spawnX2; y2 = spawnY2;
    baseX1 = spawnRawX1;
    baseY1 = spawnRawY1;
    centerX = (x1 + x2) * 0.5f;
    centerY = (y1 + y2) * 0.5f;
    prevX1 = x1;
    prevY1 = y1;
    renderPrevX1 = x1;
    renderPrevY1 = y1;
    renderPrevRawX1 = rawX1;
    renderPrevRawY1 = rawY1;
    renderPrevRawX2 = rawX2;
    renderPrevRawY2 = rawY2;
    renderPrevAimAngle = curAimAngle;
    renderPrevMechTimer = mechTimer;

    // Exact GameRectDataGet + ProcessAnimation (0x542f2..0x54814):
    // Timers and curMoveDir start at 0 so ping-pong (resetOnLoop==0) flips direction on frame 1!
    curMoveDirX = 0;
    curMoveDirY = 0;
    moveTimerX = 0.0f;
    pauseTimerX = 0.0f;
    moveTimerY = 0.0f;
    pauseTimerY = 0.0f;
    orbitTime = 0.0f;
    triggered = !triggerOnApproach;

    mechPhase = (float)(PosMod(uid, 7) * 0.45f);
    mechTimer = mechPhase;
    mechOn = (typeId == InkTid::kUpdraftVent)
        ? ((std::fabs(param2) < 0.5f) || (param2 < -0.5f))
        : (typeId == InkTid::kRhythmBlock)
        ? (param2 < 0.5f)
        : (typeId == InkTid::kYinYangBlock)
        ? (param1 < 0.5f)
        : (typeId == InkTid::kHiddenBridge)
        ? (param2 >= 0.5f)
        : (typeId == InkTid::kGravityField)
        ? (param1 < 0.5f)
        : (typeId != 907 && typeId != 908 && typeId != 909 && typeId != 913 &&
           typeId != InkTid::kRetractSpikes && typeId != InkTid::kFlipPlatform &&
           typeId != InkTid::kLaserReceiver && typeId != InkTid::kWeightPlate &&
           typeId != InkTid::kMeltChain && typeId != InkTid::kInkTide);
    if (typeId == InkTid::kRhythmBlock || typeId == InkTid::kYinYangBlock || typeId == InkTid::kHiddenBridge) {
        isSolid = mechOn;
    }
    if (typeId == InkTid::kPrismMirror || typeId == InkTid::kSplitPrism) {
        param1 = aimAngle;
        mechTimer = 0.0f;
    }
    if (typeId == InkTid::kFlipPlatform) {
        isSolid = true;
        origSolid = true;
        mechOn = false;
        crumbleTimer = -1.0f;
        respawnTimer = 0.0f;
    }
    respawnTimer = 0.0f;
    patrolDir = flipX ? -1.0f : 1.0f;
    buttonPressed = false;
    trapTriggered = false;
    trapKillChecked = false;
    trapTriggerTimer = 0.0f;
    trapAnimFrame = 0.0f;
    ufoState = 0;
    ufoAnimFrame = 0.0f;
    doorTriggered = false;
    doorAnimFrame = 0.0f;
    chasingAwake = false;
    chasingBiting = false;
    cannonCooldown = 0.0f;
    cannonHoldTimer = -2.0f;
    laserCharge = 0.0f;
    brickBreaking = false;
    brickBreakTimer = 0.0f;
    portalCooldown = 0.0f;
    fallenTouchFrames = 0;
    birdState = 0;
    birdAnimFrame = 0.0f;
    vx = 0.0f;
    vy = 0.0f;

    if (mech == MechType::Gun || mech == MechType::RocketLauncher ||
        mech == MechType::Laser || mech == MechType::HeroCannon ||
        mech == MechType::ChasingEnemy) {
        // Authored aimAngle == 0.0 is valid (+X for guns/rockets/lasers/chasers, -Y for HeroCannon);
        // do NOT let editor rotated90/flipX overwrite authored aimAngle.
        curAimAngle = aimAngle;
    } else if (std::fabs(aimAngle) > 0.01f) {
        curAimAngle = aimAngle;
    } else if (rotated90) {
        curAimAngle = flipY ? 1.5707963f : -1.5707963f;
    } else {
        curAimAngle = flipX ? 3.1415926f : 0.0f;
    }

    if (mech == MechType::Gun || mech == MechType::RocketLauncher) {
        // Exact UpdateParametersAfterLoad (0x00056662): initial fireTimer = 5.0f - param2 / 10.0f
        mechTimer = 5.0f - param2 / 10.0f;
    } else if (typeId == 912) {
        mechTimer = (param2 > 0.01f) ? param2 : 0.7f;
    } else if (typeId == 907 || typeId == 913 ||
               typeId == InkTid::kArmoredPogoDrone ||
               typeId == InkTid::kSlashLever ||
               typeId == InkTid::kDominoTile ||
               typeId == InkTid::kCheckpoint ||
               typeId == InkTid::kRetractSpikes ||
               typeId == InkTid::kDashCrystal ||
               typeId == InkTid::kRhythmBlock ||
               typeId == InkTid::kBumperOrb ||
               typeId == InkTid::kParryTarget ||
               typeId == InkTid::kFlipPlatform ||
               typeId == InkTid::kPrismMirror ||
               typeId == InkTid::kLaserReceiver ||
               typeId == InkTid::kPushBlock ||
               typeId == InkTid::kWeightPlate ||
               typeId == InkTid::kYinYangStele ||
               typeId == InkTid::kMeltChain ||
               typeId == InkTid::kYinYangBlock ||
               typeId == InkTid::kHiddenBridge ||
               typeId == InkTid::kGravityField ||
               typeId == InkTid::kInkTide ||
               typeId == InkTid::kBoostRing ||
               typeId == InkTid::kSplitPrism ||
               typeId == InkTid::kResonanceBell) {
        mechTimer = 0.0f;
    } else if (mech == MechType::ToggleBlock) {
        // Exact UpdateParametersAfterLoad (0x000566e2) & ProcessCustom (0x000591da..0x00059210):
        // initFrame = param1 / 1000.0f + param2 / 100.0f; frame 0 = empty (passable), frame 1 = solid!
        if (rawAnimSpeed > 0.001f) {
            float initFrame = std::fmod(param1 / 1000.0f + param2 / 100.0f, 2.0f);
            if (initFrame < 0.0f) initFrame += 2.0f;
            mechTimer = initFrame;
            mechOn = (((int)mechTimer % 2) == 1);
            isSolid = mechOn;
        } else {
            mechTimer = 0.0f;
            mechOn = false;
            isSolid = false;
        }
    } else if (mech == MechType::LavaPillar) {
        mechOn = (typeId == 413);
    } else if (mech == MechType::Flamer || mech == MechType::Bolter) {
        mechOn = true;
    } else if (typeId == 902) {
        mechTimer = 1.15f;
    } else if (mech == MechType::PendulumAxe) {
        if (isFreeSize) {
            pendulumPivotX = rawX1;
            pendulumPivotY = rawY1;
            pendulumBaseAngle = std::atan2(rawY2 - rawY1, rawX2 - rawX1);
            pendulumLength = std::hypot(rawX2 - rawX1, rawY2 - rawY1);
            if (pendulumLength < 20.0f) pendulumLength = 80.0f;
        } else {
            pendulumPivotX = (x1 + x2) * 0.5f;
            pendulumPivotY = y1;
            pendulumBaseAngle = kPiHalf;
            pendulumLength = std::max(40.0f, Height());
            mechTimer = 0.0f;
        }
    }
    renderPrevAimAngle = curAimAngle;
    renderPrevMechTimer = mechTimer;
}

void GameRect::SetupSpriteAndKind(int worldId, SpriteAtlasManager& atlases) {
    spriteName.clear();
    animFrames.clear();
    spinVisual = false;
    mech = MechType::None;
    kind = isSolid ? RectKind::Solid : RectKind::Decor;

    bool isAnimated = false;
    if (typeId == 99) {
        // Exact Secret Item mapping from ProcessCustom (0x00059f42): idx = clamp(|param1| / 6, 0, 31)
        kind = RectKind::SecretItem;
        isSolid = false;
        origSolid = false;
        int idx = (int)(std::fabs(param1) / 6.0f);
        if (idx < 0) idx = 0;
        if (idx > 31) idx = 31;
        secretIndex = idx;
        spriteName = kSecretItemSprites[idx];
        return;
    }

    if (typeId == 220) {
        // Exact SetupSprites (0x50a2e) & ProcessCustom (0x583bc): ambient firefly/mote swarm (empty spriteName)!
        mech = MechType::FireflySwarm;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        return;
    }
    if (typeId == 901) {
        // Standalone Ink Edition: Patrolling Ink Oni Warrior (巡山墨鬼)
        mech = MechType::Monster;
        kind = RectKind::Hazard;
        isSolid = false;
        origSolid = false;
        return;
    }
    if (typeId == 902) {
        // Standalone Ink Edition: Hovering Cinnabar Talisman Spirit (朱砂符妖)
        mech = MechType::Monster;
        kind = RectKind::Hazard;
        isSolid = false;
        origSolid = false;
        return;
    }
    if (typeId == 903) {
        // Standalone Ink Edition: Bamboo Wind-Spring Pad (弹风竹台)
        mech = MechType::None;
        kind = RectKind::BouncePad;
        isSolid = false;
        origSolid = false;
        return;
    }
    if (typeId == 904) {
        // Standalone Ink Edition: Blood-Moon Temple Boss Spawn Anchor (hidden; drives World::m_ink.boss)
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        visible = false;
        return;
    }
    if (typeId == 905) {
        // Cyber-Ink Stage Mechanism: Floor Pressure Switch (triggers m_switchActivated)
        mech = MechType::SwitchButton;
        kind = RectKind::Solid;
        isSolid = true;
        origSolid = true;
        return;
    }
    if (typeId == 906) {
        // Cyber-Ink Stage Mechanism: Switch Gate / Toggle Barrier (param1>=0: closed->open, param1<0: open->closed)
        mech = MechType::None;
        kind = RectKind::Solid;
        origSolid = (param1 >= 0.0f);
        isSolid = origSolid;
        return;
    }
    if (typeId == 907) {
        // Cyber-Ink Stage Mechanism: Periodic Pulse Laser Emitter (param1=deg, param2=period, orbitPhase=offset0..1)
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        mechOn = false;
        return;
    }
    if (typeId == 908) {
        // Cyber-Ink Stage Mechanism: Triggered Rising Elevator (param1=upSpeed, param2=topStopY)
        mech = MechType::None;
        kind = RectKind::MovingPlatform;
        isSolid = true;
        origSolid = true;
        mechOn = false;
        return;
    }
    if (typeId == 909) {
        // Cyber-Ink Stage Mechanism: Advancing Laser Purge Wall (param1=rightSpeed, param2=maxStopX)
        mech = MechType::None;
        kind = RectKind::Hazard;
        isSolid = false;
        origSolid = false;
        mechOn = false;
        return;
    }
    if (typeId == 910 || typeId == 928 || typeId == 929 || typeId == 930 ||
        typeId == 931 || typeId == 932 || typeId == 933) {
        // Cyber-Ink Stage Mechanism: Boss Spawn Anchor (hidden; drives World::m_ink.boss)
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        visible = false;
        return;
    }
    if (typeId == 911) {
        // Cyber-Ink Stage Mechanism: Color-Coded Paired Warp Portal (param1=pairId 0..3)
        mech = MechType::None;
        kind = RectKind::Portal;
        isSolid = false;
        origSolid = false;
        return;
    }
    if (typeId == 912) {
        // Cyber-Ink Stage Mechanism: Homing Missile Turret (param1=fireInterval, param2=initDelay)
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        mechTimer = (param2 > 0.01f) ? param2 : 0.7f;
        return;
    }
    if (typeId == 913) {
        // Cyber-Ink Stage Mechanism: Periodic Flame Vent (param1=period, orbitPhase=offset0..1)
        mech = MechType::None;
        kind = RectKind::Hazard;
        isSolid = false;
        origSolid = false;
        mechOn = false;
        return;
    }
    if (typeId == InkTid::kPogoSaw) {
        mech = MechType::None;
        kind = RectKind::Hazard;
        isSolid = false;
        origSolid = false;
        return;
    }
    if (typeId == InkTid::kArmoredPogoDrone) {
        mech = MechType::None;
        kind = RectKind::Hazard;
        isSolid = false;
        origSolid = false;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kPogoNode) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        return;
    }
    if (typeId == InkTid::kCrumbleWall) {
        mech = MechType::None;
        kind = RectKind::Solid;
        isSolid = true;
        origSolid = true;
        return;
    }
    if (typeId == InkTid::kUpdraftVent) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        mechOn = (std::fabs(param2) < 0.5f) || (param2 < -0.5f);
        return;
    }
    if (typeId == InkTid::kSlashLever) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kDominoTile) {
        mech = MechType::None;
        kind = RectKind::Solid;
        isSolid = true;
        origSolid = true;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kCheckpoint) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kRetractSpikes) {
        mech = MechType::None;
        kind = RectKind::Hazard;
        isSolid = false;
        origSolid = false;
        mechOn = false;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kDashCrystal) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        return;
    }
    if (typeId == InkTid::kRhythmBlock) {
        mech = MechType::None;
        kind = RectKind::Solid;
        isSolid = (param2 < 0.5f);
        origSolid = isSolid;
        mechOn = isSolid;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kBumperOrb) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kParryTarget) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kFlipPlatform) {
        mech = MechType::None;
        kind = RectKind::Solid;
        isSolid = true;
        origSolid = true;
        mechOn = false;
        crumbleTimer = -1.0f;
        respawnTimer = 0.0f;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kPrismMirror) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        // Preserve initial angle index in aimAngle/curAimAngle so ResetMechanicState restores it!
        aimAngle = param1;
        curAimAngle = param1;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kLaserReceiver) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        mechOn = false;
        buttonPressed = false;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kPushBlock) {
        mech = MechType::None;
        kind = RectKind::Solid;
        isSolid = true;
        origSolid = true;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kWeightPlate) {
        mech = MechType::None;
        kind = RectKind::Solid;
        isSolid = true;
        origSolid = true;
        mechOn = false;
        buttonPressed = false;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kYinYangStele) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kMeltChain) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        mechOn = false;
        buttonPressed = false;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kYinYangBlock) {
        mech = MechType::None;
        kind = RectKind::Solid;
        mechOn = (param1 < 0.5f);
        isSolid = mechOn;
        origSolid = mechOn;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kHiddenBridge) {
        mech = MechType::None;
        kind = RectKind::Solid;
        mechOn = (param2 >= 0.5f);
        isSolid = mechOn;
        origSolid = mechOn;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kGravityField) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        mechOn = (param1 < 0.5f);
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kBoss12) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        visible = false;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kInkTide) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        mechOn = false;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kBoostRing) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        mechOn = true;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kSplitPrism) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        aimAngle = param1;
        curAimAngle = param1;
        mechOn = false;
        mechTimer = 0.0f;
        return;
    }
    if (typeId == InkTid::kResonanceBell) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        mechOn = false;
        mechTimer = 0.0f;
        portalCooldown = 0.0f;
        return;
    }
    if (typeId == InkTid::kBoss13) {
        mech = MechType::None;
        kind = RectKind::Decor;
        isSolid = false;
        origSolid = false;
        visible = false;
        mechTimer = 0.0f;
        return;
    }

    if (const TypeInfo* info = LookupTypeInfo((WorldId)worldId, typeId)) {
        spriteName = info->sprite;
        isAnimated = info->animated;
        if (info->kind == RectKind::Decor) {
            isSolid = false;
            origSolid = false;
            kind = RectKind::Decor;
        } else if (info->kind == RectKind::Hazard ||
            info->kind == RectKind::ExitDoor ||
            info->kind == RectKind::Collectible ||
            info->kind == RectKind::SecretItem ||
            info->kind == RectKind::BouncePad ||
            info->kind == RectKind::Portal ||
            info->kind == RectKind::MovingPlatform ||
            info->kind == RectKind::CrumbleBlock) {
            kind = info->kind;
        } else {
            kind = isSolid ? RectKind::Solid : RectKind::Decor;
        }
    } else if (typeId == 58) {
        kind = RectKind::ExitDoor;
        spriteName = "door_01";
        isAnimated = true;
    } else if (typeId == 57) {
        kind = RectKind::Collectible;
        spriteName = "2x_mushroom";
    }

    // Identify all P0 interactive mechanics cleanly by sprite/typeId
    if (!spriteName.empty()) {
        if (ContainsCI(spriteName, "laser_gun")) {
            mech = MechType::Laser;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
        } else if (typeId == 739) {
            // Exact SetupSprites (0x50ba0, 0x230=1) & ProcessCustom (0x582ec / 0x59460): friendly hero launcher cannon!
            mech = MechType::HeroCannon;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
        } else if (ContainsCI(spriteName, "rocket_gun") || ContainsCI(spriteName, "rocket_pod")) {
            mech = MechType::RocketLauncher;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
        } else if (ContainsCI(spriteName, "w2_gun_") || ContainsCI(spriteName, "bonus2_gun_pas")) {
            mech = MechType::Gun;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
        } else if (ContainsCI(spriteName, "flamer_flame")) {
            mech = MechType::Flamer;
            kind = RectKind::Hazard;
            isSolid = false;
            origSolid = false;
        } else if (ContainsCI(spriteName, "bolter_pod_20x20") || ContainsCI(spriteName, "bolter_pod_lighting")) {
            // Exact SetupSprites (0x4eb10 & 0x50ac6): both tid=262 & tid=264 are continuous electric hazards (0x240=1)!
            mech = MechType::Bolter;
            kind = RectKind::Hazard;
            isSolid = false;
            origSolid = false;
        } else if (typeId == 413) {
            // Exact SetupSprites: tid=413 (act) is continuous lethal lava (0x24c=1, 0x241=1); tid=414 (pas) is passive decor!
            mech = MechType::LavaPillar;
            kind = RectKind::Hazard;
            isSolid = false;
            origSolid = false;
        } else if (typeId == 414) {
            mech = MechType::None;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
        } else if (typeId == 602) {
            // Exact SetupSprites (0x522e8): tid=602 (w3_fanblock_01) is passable spinning decor (0xc8=1, 0x13c=1), NOT wind!
            mech = MechType::None;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
            spinVisual = true;
        } else if (typeId == 505) {
            // Exact SetupSprites: tid=505 (w2_val_40x40a) sets visual spin 0xc8=1
            spinVisual = true;
        } else if (typeId == 476 || typeId == 477 || typeId == 486) {
            // Exact SetupSprites (0x4fd6c, 0x4f88c, 0x51b5e): lethal hazard flag 0x24c = 1!
            mech = MechType::None;
            kind = RectKind::Hazard;
            isSolid = false;
            origSolid = false;
        } else if (typeId == 22 || ContainsCI(spriteName, "water_40x40")) {
            mech = MechType::Water;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
        } else if (ContainsCI(spriteName, "sand_40x40")) {
            mech = MechType::Sand;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
        } else if ((typeId == 679 || typeId == 680 || typeId == 681) && origSolid) {
            // Exact SetupSprites (0x521f6, 0xd4=1) & Collide (0x56db8): World 3 slippery ice blocks (guard origSolid for pass=1 decor in lvl 126)!
            mech = MechType::IceBlock;
            kind = RectKind::Solid;
            isSolid = true;
            origSolid = true;
        } else if (typeId == 116 && origSolid) {
            // Exact SetupSprites (0x529d0, 0x238=1) & ProcessCustom (0x59b38): bidirectional conveyor belt!
            // Guard origSolid so passable 4x28 decor tid=116 in Bonus 4 lvl 173 stays non-solid decor.
            mech = MechType::Conveyor;
            kind = RectKind::MovingPlatform;
            isSolid = true;
            origSolid = true;
        } else if (typeId == 736) {
            // Exact SetupSprites (0x5239a, 0x1fe=1, r^2=400) & ProcessCustom (0x5a07c): capsule blade chainsaw!
            mech = MechType::Chainsaw;
            kind = RectKind::Hazard;
            isSolid = false;
            origSolid = false;
        } else if ((typeId == 15 || typeId == 440 || typeId == 481) && origSolid) {
            // Exact SetupSprites (0x1f0=1): shatterable bricks (tid=15, 440, 481) break 0.15s after any hero touch!
            mech = MechType::BreakBrick;
            kind = RectKind::Solid;
            isSolid = true;
            origSolid = true;
        } else if (ContainsCI(spriteName, "baloon_30x50_stay")) {
            mech = MechType::Balloon;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
        } else if (ContainsCI(spriteName, "bubble_stay")) {
            mech = MechType::Bubble;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
        } else if (ContainsCI(spriteName, "kapkan")) {
            mech = MechType::Trap;
            kind = RectKind::Hazard;
            isSolid = false;
            origSolid = false;
        } else if (typeId == 179) {
            // Only tid=179 (ufo_70x60) is interactive UFO; tid=180 (ufo_alien) is passive decor (0x51438)
            mech = MechType::Ufo;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
        } else if (typeId == 652) {
            // Exact SetupSprites (0x5195a) & ProcessCustom (0x5912e): Red Shrink Portal (min.ogg)
            mech = MechType::ShrinkPortal;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
        } else if (typeId == 653) {
            // Exact SetupSprites (0x503e0) & ProcessCustom (0x590f0): Green Grow Portal (max.ogg)
            mech = MechType::GrowPortal;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
        } else if (typeId == 420 && ContainsCI(spriteName, "bonus4_block_30x30")) {
            mech = MechType::ToggleBlock;
            kind = RectKind::Solid;
        } else if (typeId == 485 && ContainsCI(spriteName, "bonus7_button")) {
            mech = MechType::SwitchButton;
            kind = RectKind::Solid;
        } else if (typeId == 195 || typeId == 467) {
            // Exact SetupSprites (0x0004f1d8 & 0x0004ed2a, 0x158=1) & ProcessCustom (0x00059624): sleeping chaser!
            mech = MechType::ChasingEnemy;
            kind = RectKind::Hazard;
            isSolid = false;
            origSolid = false;
        } else if (typeId == 197 || typeId == 501) {
            // Exact SetupSprites (0x0004ead8 & 0x0004fbe8): 3-frame cylindrical crusher rollers (isPassable=1, r=25)
            // Must NOT spin around Z axis; their 3 frames animate spikes rolling along the cylinder!
            mech = MechType::CrusherRoller;
            kind = RectKind::Hazard;
            isSolid = false;
            origSolid = false;
        } else if (typeId == 204) {
            // Exact SetupSprites & ProcessCustom (0x59560..0x595da, 0x5b4c0): reactive perched bird!
            mech = MechType::Bird;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
        } else if (typeId == 173) {
            // Exact SetupSprites (0x52ea8): stationary circular chomp hazard (0x231=1, r=15, 0x241=1), NOT patrolling!
            mech = MechType::None;
            kind = RectKind::Hazard;
            isSolid = false;
            origSolid = false;
        } else if (ContainsCI(spriteName, "monstr_") || ContainsCI(spriteName, "monster_")) {
            mech = MechType::Monster;
            kind = RectKind::Hazard;
            isSolid = false;
            origSolid = false;
        } else if (typeId == 182) {
            // Only tid=182 (blade) is PendulumAxe; tid=181 (sekira_10x100_1) is passive wooden pole decor (0x4ea50)!
            mech = MechType::PendulumAxe;
            kind = RectKind::Hazard;
            isSolid = false;
            origSolid = false;
        } else if (ContainsCI(spriteName, "spikeball")) {
            mech = MechType::Spikeball;
            kind = RectKind::Hazard;
            isSolid = false;
            origSolid = false;
            spinVisual = true;
        }

        if (isAnimated) {
            animFrames = atlases.ResolveAnimSequence(spriteName);
        }
        if (ContainsCI(spriteName, "shesterenka") || ContainsCI(spriteName, "circular_") || typeId == 505) {
            spinVisual = !ContainsCI(spriteName, "circular_block");
        }
    }
}

void GameRect::UpdateCoordinates() {
    centerX = (rawX1 + rawX2) * 0.5f;
    centerY = (rawY1 + rawY2) * 0.5f;
    x1 = std::min(rawX1, rawX2);
    x2 = std::max(rawX1, rawX2);
    y1 = std::min(rawY1, rawY2);
    y2 = std::max(rawY1, rawY2);

    int px = rotated90 ? hitPadY : hitPadX;
    int py = rotated90 ? hitPadX : hitPadY;
    x1 -= (float)(px / 2);
    x2 += (float)(px / 2);
    y1 -= (float)(py / 2);
    y2 += (float)(py / 2);
}

void GameRect::Draw(SpriteAtlasManager& atlases, float camX, float camY, float globalTime, bool debugOverlay, float alpha, bool inkWashMode) const {
    if (!visible || collected) return;
    // Exact NDK Display::SetBlending: colorA == 0 rects (e.g., Bonus 6 off-cliff tid=488, lvl 122 tid=677) are invisible!
    const bool invisibleByAlpha = (rectColor.a <= 0.002f);
    if (invisibleByAlpha && !debugOverlay) return;

    Color4 effRectColor = rectColor;
    if (inkWashMode) {
        Color4 inkTint{ 0.68f, 0.74f, 0.70f, 1.0f };
        const bool isHazardMech = (mech == MechType::Monster || mech == MechType::ChasingEnemy ||
                                   mech == MechType::CrusherRoller || mech == MechType::Chainsaw ||
                                   mech == MechType::PendulumAxe || mech == MechType::Spikeball ||
                                   mech == MechType::Trap || mech == MechType::Flamer ||
                                   mech == MechType::Bolter || mech == MechType::LavaPillar ||
                                   mech == MechType::Gun || mech == MechType::RocketLauncher ||
                                   mech == MechType::Laser);
        const bool isFriendlyMech = (kind == RectKind::Portal || mech == MechType::ShrinkPortal ||
                                     mech == MechType::GrowPortal || kind == RectKind::BouncePad ||
                                     mech == MechType::Balloon || mech == MechType::Bubble ||
                                     mech == MechType::HeroCannon || mech == MechType::Ufo ||
                                     mech == MechType::SwitchButton);
        if (kind == RectKind::Hazard || isHazardMech) {
            inkTint = { 1.0f, 0.17f, 0.11f, 1.0f };
        } else if (kind == RectKind::ExitDoor) {
            inkTint = { 1.0f, 0.22f, 0.14f, 1.0f };
        } else if (kind == RectKind::Collectible || kind == RectKind::SecretItem) {
            inkTint = { 1.0f, 0.28f, 0.14f, 1.0f };
        } else if (mech == MechType::ShrinkPortal || typeId == 652) {
            inkTint = { 0.96f, 0.28f, 0.22f, 1.0f };
        } else if (isFriendlyMech) {
            inkTint = { 0.42f, 0.78f, 0.72f, 1.0f };
        } else if (kind == RectKind::MovingPlatform) {
            inkTint = { 0.56f, 0.76f, 0.72f, 1.0f };
        } else if (kind == RectKind::CrumbleBlock || mech == MechType::BreakBrick) {
            inkTint = { 0.84f, 0.76f, 0.66f, 1.0f };
        } else if (isSolid) {
            inkTint = { 0.74f, 0.80f, 0.76f, 1.0f };
        } else if (kind == RectKind::Decor) {
            inkTint = { 0.82f, 0.86f, 0.84f, 0.40f };
        }
        effRectColor = MulColor(rectColor, inkTint);
    }

    // Smooth sub-step visual interpolation for high-refresh displays (120/144/165/240Hz)
    if (alpha < 0.999f && (!isFreeSize || mech == MechType::Ufo) && mech != MechType::PendulumAxe) {
        float dx = x1 - renderPrevX1;
        float dy = y1 - renderPrevY1;
        if (std::fabs(dx) < 80.0f && std::fabs(dy) < 80.0f) {
            camX -= (alpha - 1.0f) * dx;
            camY -= (alpha - 1.0f) * dy;
        }
    }

    float vw = WinPlatform::GetVirtualWidth();
    float vh = WinPlatform::GetVirtualHeight();

    float sx = x1 - camX;
    float sy = y1 - camY;
    float w = Width();
    float h = Height();
    float extraH = ((mech == MechType::Water || mech == MechType::Sand) && param1 > 0.0f) ? param1 : 0.0f;

    if (sx + w < -160.0f || sx > vw + 160.0f || sy + h + extraH < -160.0f || sy > vh + 160.0f) {
        return;
    }

    if (invisibleByAlpha) {
        Color4 box{0.2f, 1.0f, 0.4f, 0.45f};
        if (kind == RectKind::Hazard) box = {1.0f, 0.2f, 0.2f, 0.6f};
        else if (!isSolid) box = {0.4f, 0.6f, 1.0f, 0.25f};
        WinPlatform::DrawQuad(sx, sy, w, 1.0f, box);
        WinPlatform::DrawQuad(sx, sy + h - 1.0f, w, 1.0f, box);
        WinPlatform::DrawQuad(sx, sy, 1.0f, h, box);
        WinPlatform::DrawQuad(sx + w - 1.0f, sy, 1.0f, h, box);
        return;
    }

    if (mech == MechType::FireflySwarm) {
        // Exact tid=220 ProcessCustom (0x583bc..0x58556): count = clamp((int)(param1 / 10), 1, 20) drifting additive motes!
        int cnt = std::max(1, std::min(20, (int)(std::fabs(param1) * 0.1f)));
        WinPlatform::SetAdditiveBlending(true);
        for (int k = 0; k < cnt; ++k) {
            float t = globalTime * (1.1f + (float)(k % 4) * 0.25f) + (float)uid * 0.7f + (float)k * 1.9f;
            float ox = std::sin(t) * (18.0f + (float)(k % 5) * 9.0f) + std::cos(t * 0.6f) * 10.0f;
            float oy = std::cos(t * 0.85f + (float)k) * (16.0f + (float)(k % 4) * 8.0f);
            float mx = centerX + ox - camX;
            float my = centerY + oy - camY;
            float glow = 0.45f + 0.45f * std::sin(t * 2.5f);
            WinPlatform::DrawQuad(mx - 2.2f, my - 2.2f, 4.4f, 4.4f, {1.0f, 0.88f, 0.35f, glow * 0.42f * rectColor.a});
            WinPlatform::DrawQuad(mx - 0.9f, my - 0.9f, 1.8f, 1.8f, {1.0f, 1.0f, 0.82f, glow * 0.90f * rectColor.a});
        }
        WinPlatform::SetAdditiveBlending(false);
        return;
    }

    // Exact 0x00055c24 frame selection: (int)(uid * 4.5 + globalTime * animSpeed) % numFrames
    char overrideBuf[64];
    std::string_view drawName = spriteName;
    if (mech == MechType::Bird) {
        int n = 0;
        if (birdState == 1) {
            int fi = PosMod((int)birdAnimFrame, 7) + 1;
            n = std::snprintf(overrideBuf, sizeof(overrideBuf), "bird_1_fly_%02d", fi);
        } else if (PosMod((int)(globalTime * 0.45f) + uid, 6) == 0) {
            // Exact LoadCommonWorldData: perched bird occasionally chirps (bird_1_chiv_01..04)
            int fi = PosMod((int)(globalTime * 10.0f), 4) + 1;
            n = std::snprintf(overrideBuf, sizeof(overrideBuf), "bird_1_chiv_%02d", fi);
        } else {
            int fi = PosMod((int)(uid * 4.5 + (double)globalTime * 7.0), 6) + 1;
            n = std::snprintf(overrideBuf, sizeof(overrideBuf), "bird_1_stay_%02d", fi);
        }
        if (n > 0 && (size_t)n < sizeof(overrideBuf)) drawName = std::string_view(overrideBuf, (size_t)n);
    } else if (mech == MechType::ToggleBlock) {
        drawName = mechOn ? "2x_bonus4_block_30x30a" : "2x_bonus4_block_30x30_empty";
    } else if (mech == MechType::ChasingEnemy && typeId == 195) {
        // Exact tid=195 3-state animation (0x59076 / 0x5b816 / 0x5b84e): sleep -> fly -> eat!
        int n = 0;
        if (!chasingAwake) {
            int fi = PosMod((int)(globalTime * 8.0f), 3) + 1;
            n = std::snprintf(overrideBuf, sizeof(overrideBuf), "2x_w2_monstr_40x50_sleep_0%d", fi);
        } else if (chasingBiting) {
            int fi = PosMod((int)(globalTime * 22.0f), 8) + 1;
            n = std::snprintf(overrideBuf, sizeof(overrideBuf), "2x_w2_monstr_50x40_eat_0%d", fi);
        } else {
            int fi = PosMod((int)(globalTime * 14.0f), 4) + 1;
            n = std::snprintf(overrideBuf, sizeof(overrideBuf), "2x_w2_monstr_50x40_fly_0%d", fi);
        }
        if (n > 0 && (size_t)n < sizeof(overrideBuf)) drawName = std::string_view(overrideBuf, (size_t)n);
    } else if (mech == MechType::Ufo && typeId == 179) {
        if (ufoState == 0 || ufoState == 2 || ufoAnimFrame < 3.0f) {
            drawName = "2x_w2_ufo_70x60_open";
        } else {
            int fi = PosMod((int)(ufoAnimFrame - 3.0f), 4) + 1;
            int n = std::snprintf(overrideBuf, sizeof(overrideBuf), "2x_w2_ufo_70x60_0%d", fi);
            if (n > 0 && (size_t)n < sizeof(overrideBuf)) drawName = std::string_view(overrideBuf, (size_t)n);
        }
    } else if (mech == MechType::Trap && typeId == 196) {
        static constexpr const char* kKapkanFrames[7] = {
            "2x_w2_kapkan_50x30_close_00",
            "2x_w2_kapkan_50x30_close_01",
            "2x_w2_kapkan_50x30_close_02",
            "2x_w2_kapkan_50x30_close_03",
            "2x_w2_kapkan_50x30_open_01",
            "2x_w2_kapkan_50x30_open_02",
            "2x_w2_kapkan_50x30_open_03"
        };
        int fi = trapTriggered ? std::max(0, std::min(6, (int)trapAnimFrame)) : 0;
        drawName = kKapkanFrames[fi];
    } else if (mech == MechType::LavaPillar) {
        int fi = PosMod((int)(globalTime * 10.0f), 3) + 1;
        int n = std::snprintf(overrideBuf, sizeof(overrideBuf), mechOn ? "2x_bonus3_lavastolb_act_10x20_0%d" : "2x_bonus3_lavastolb_pas_10x20_0%d", fi);
        if (n > 0 && (size_t)n < sizeof(overrideBuf)) drawName = std::string_view(overrideBuf, (size_t)n);
    } else if (mech == MechType::Conveyor && animFrames.size() > 1) {
        int n = (int)animFrames.size();
        int idx = PosMod((int)((double)globalTime * (double)animSpeed), n);
        if (!flipX && param1 < -0.1f) idx = (n - 1) - idx;
        drawName = animFrames[(size_t)idx];
    } else if (kind == RectKind::ExitDoor && !animFrames.empty()) {
        // Exact tid=58 SetupSprites (0x52894..0x528ae) & ProcessCustom (0x5a98c..0x5aa64):
        // Idle door stays on door_01 until hero enters <28px trigger radius; then plays door_01..29 exit sequence!
        int fi = doorTriggered ? std::max(0, std::min((int)animFrames.size() - 1, (int)doorAnimFrame)) : 0;
        drawName = animFrames[(size_t)fi];
    } else if (animFrames.size() > 1) {
        int idx = PosMod((int)(uid * 4.5 + (double)globalTime * (double)animSpeed), (int)animFrames.size());
        drawName = animFrames[(size_t)idx];
    }

    // Exact Water (tid=22) & Quicksand (tid=118) deep fill extending param1 px below surface (0x5aaf8..0x5abbc)
    if ((mech == MechType::Water || mech == MechType::Sand) && (extraH > 1.0f || param2 > 100.0f)) {
        char deepBuf[48];
        std::string_view deepSprite;
        Color4 deepTint{1.0f, 1.0f, 1.0f, 1.0f};
        if (mech == MechType::Water) {
            deepSprite = "2x_water_40x40_deep";
            deepTint = {1.0f, 1.0f, 1.0f, 0.78f};
        } else {
            int fi = PosMod((int)(uid * 4.5 + (double)globalTime * 6.0), 4) + 1;
            int n = std::snprintf(deepBuf, sizeof(deepBuf), "2x_sand_40x40_deep_0%d", fi);
            if (n > 0 && (size_t)n < sizeof(deepBuf)) deepSprite = std::string_view(deepBuf, (size_t)n);
        }
        float startY = (param2 > 100.0f) ? sy : (sy + h);
        float fillH = (param2 > 100.0f) ? (h + extraH) : extraH;
        Color4 finalDeepTint = MulColor(deepTint, effRectColor);
        const float tileH = 40.0f;
        for (float dy = 0.0f; dy < fillH; dy += tileH) {
            float segH = std::min(tileH, fillH - dy);
            atlases.DrawSprite(deepSprite, sx, startY + dy, w, segH, false, 0.0f, finalDeepTint, false);
        }
        if (param2 > 100.0f) {
            return; // Submerged deep zone: surface wave sprite is hidden (0x5b09c / 0x5b0b8)
        }
    }

    // Semantic Cinnabar/Gold aura behind ExitDoor, circular hazards, spikes, traps & collectibles in Ink-Wash mode
    if (inkWashMode && !invisibleByAlpha) {
        if (kind == RectKind::ExitDoor) {
            float pulse = 0.42f + 0.08f * std::sin(globalTime * 4.2f + (float)uid);
            WinPlatform::DrawRotatedQuad(centerX - camX, centerY - camY, w * 1.18f, h * 1.12f, 0.0f, {0.88f, 0.20f, 0.14f, 0.18f * effRectColor.a});
            WinPlatform::DrawRotatedQuad(centerX - camX, centerY - camY, 38.0f * (0.9f + pulse * 0.2f), 38.0f * (0.9f + pulse * 0.2f), 45.0f, {0.92f, 0.68f, 0.26f, 0.20f * effRectColor.a});
        } else if (isCircularHazard || kind == RectKind::Hazard || mech == MechType::Trap) {
            float ar = std::max(w, h) * 0.62f;
            WinPlatform::DrawRotatedQuad(centerX - camX, centerY - camY, ar * 1.25f, ar * 1.25f, 45.0f, {0.86f, 0.16f, 0.11f, 0.14f * effRectColor.a});
        }
    }

    // Exact CustomDrawPre (0x54dd4..0x550ac): dual counter-rotating additive mushroom/secret glow halos (0 deg & 45 deg)!
    if (kind == RectKind::Collectible && spriteName == "2x_mushroom") {
        float pulse = 0.48f + 0.06f * std::sin(globalTime * 5.0f + (float)uid);
        const Color4 halo1 = inkWashMode ? Color4{0.96f, 0.32f, 0.18f, 0.46f * effRectColor.a} : Color4{1.0f, 0.96f, 0.80f, 0.52f * rectColor.a};
        const Color4 halo2 = inkWashMode ? Color4{0.96f, 0.76f, 0.30f, 0.38f * effRectColor.a} : Color4{1.0f, 0.92f, 0.65f, 0.38f * rectColor.a};
        if (!inkWashMode) WinPlatform::SetAdditiveBlending(true);
        atlases.DrawSpriteCentered("2x_mushroom_fx", centerX - camX, centerY - camY,
                                   pulse, pulse, globalTime * 45.0f, halo1);
        atlases.DrawSpriteCentered("2x_mushroom_fx", centerX - camX, centerY - camY,
                                   pulse * 0.88f, pulse * 0.88f, 45.0f - globalTime * 35.0f, halo2);
        if (!inkWashMode) WinPlatform::SetAdditiveBlending(false);
    } else if (kind == RectKind::SecretItem) {
        float pulse = 0.54f + 0.10f * std::sin(globalTime * 6.0f + (float)uid);
        float bob = std::sin(globalTime * 4.0f + (float)uid) * 3.0f;
        const Color4 halo1 = inkWashMode ? Color4{0.96f, 0.28f, 0.16f, 0.52f * effRectColor.a} : Color4{1.0f, 0.90f, 0.35f, 0.62f * rectColor.a};
        const Color4 halo2 = inkWashMode ? Color4{0.96f, 0.76f, 0.30f, 0.42f * effRectColor.a} : Color4{1.0f, 0.96f, 0.55f, 0.45f * rectColor.a};
        if (!inkWashMode) WinPlatform::SetAdditiveBlending(true);
        atlases.DrawSpriteCentered("2x_mushroom_fx", centerX - camX, centerY - camY + bob,
                                   pulse, pulse, globalTime * 65.0f, halo1);
        atlases.DrawSpriteCentered("2x_mushroom_fx", centerX - camX, centerY - camY + bob,
                                   pulse * 0.86f, pulse * 0.86f, 45.0f - globalTime * 48.0f, halo2);
        if (!inkWashMode) WinPlatform::SetAdditiveBlending(false);
        if (!drawName.empty() &&
            atlases.DrawSpriteCentered(drawName, centerX - camX, centerY - camY + bob, 0.5f, 0.5f, 0.0f, effRectColor)) {
            return;
        }
    }

    const bool inkWashSolidStone = inkWashMode && isSolid && !isFreeSize &&
        kind != RectKind::Hazard &&
        (kind == RectKind::Solid || kind == RectKind::MovingPlatform || kind == RectKind::CrumbleBlock) &&
        (mech == MechType::None || mech == MechType::IceBlock || mech == MechType::Conveyor);

    bool drewSprite = false;
    if (inkWashSolidStone) {
        const float a = effRectColor.a;
        Color4 topCol{ 0.74f, 0.80f, 0.77f, a };
        Color4 botCol{ 0.44f, 0.50f, 0.48f, a };
        if (mech == MechType::IceBlock) {
            topCol = { 0.82f, 0.92f, 0.92f, a };
            botCol = { 0.58f, 0.78f, 0.80f, a };
        } else if (mech == MechType::Conveyor) {
            topCol = { 0.48f, 0.56f, 0.55f, a };
            botCol = { 0.30f, 0.37f, 0.37f, a };
        } else if (kind == RectKind::MovingPlatform) {
            topCol = { 0.54f, 0.74f, 0.69f, a };
            botCol = { 0.32f, 0.50f, 0.47f, a };
        } else if (kind == RectKind::CrumbleBlock) {
            topCol = { 0.80f, 0.73f, 0.62f, a };
            botCol = { 0.56f, 0.49f, 0.40f, a };
        }
        WinPlatform::DrawGradientQuad(sx, sy, w, h, topCol, botCol);

        // Layered mineral rock strata washes inside large cliffs
        if (w >= 24.0f && h >= 22.0f) {
            const float h1 = std::max(4.0f, h * 0.22f);
            const float h2 = std::max(5.0f, h * 0.26f);
            const float sy1 = sy + h * (0.20f + 0.08f * (float)(uid % 3));
            const float sy2 = sy + h * (0.56f + 0.06f * (float)((uid + 1) % 3));
            const float ox1 = (float)(uid % 7);
            const float ox2 = (float)((uid * 3) % 9);
            WinPlatform::DrawQuad(sx + ox1, sy1, std::max(4.0f, w - ox1 * 1.4f), std::min(h1, sy + h - sy1),
                                  { 0.86f, 0.89f, 0.85f, 0.14f * a });
            WinPlatform::DrawQuad(sx + ox2 * 0.6f, sy2, std::max(4.0f, w - ox2), std::min(h2, sy + h - sy2),
                                  { 0.20f, 0.24f, 0.23f, 0.14f * a });
        }

        // Animated scrolling ink chevrons along conveyor belts
        if (mech == MechType::Conveyor) {
            const float dir = (flipX || param1 < -0.1f) ? -1.0f : 1.0f;
            const float spacing = 18.0f;
            float offset = std::fmod(dir * 38.0f * globalTime, spacing);
            if (offset < 0.0f) offset += spacing;
            const float cy = sy + h * 0.5f;
            const float strokeLen = std::min(6.0f, std::max(3.0f, h * 0.34f));
            for (float dx = offset; dx < w - 3.0f; dx += spacing) {
                if (dx < 3.0f) continue;
                float cx = sx + dx;
                WinPlatform::DrawRotatedQuad(cx, cy - strokeLen * 0.30f, strokeLen, 1.3f, dir * 45.0f, { 0.10f, 0.12f, 0.12f, 0.78f * a });
                WinPlatform::DrawRotatedQuad(cx, cy + strokeLen * 0.30f, strokeLen, 1.3f, -dir * 45.0f, { 0.10f, 0.12f, 0.12f, 0.78f * a });
            }
        }

        // Subtle diagonal dark ink crack lines across crumbling sandstone blocks
        if (kind == RectKind::CrumbleBlock) {
            float clen = std::min(w, h) * 0.58f;
            WinPlatform::DrawRotatedQuad(sx + w * 0.34f, sy + h * 0.44f, clen, 1.2f, 38.0f, { 0.18f, 0.14f, 0.11f, 0.72f * a });
            WinPlatform::DrawRotatedQuad(sx + w * 0.66f, sy + h * 0.58f, clen * 0.85f, 1.1f, -34.0f, { 0.18f, 0.14f, 0.11f, 0.66f * a });
        }

        // Delicate celadon-moss crest band along top of normal solid stone blocks
        if (kind == RectKind::Solid && mech == MechType::None) {
            WinPlatform::DrawQuad(sx + 1.0f, sy + 1.4f, std::max(1.0f, w - 2.0f), std::min(3.0f, h * 0.16f),
                                  { 0.46f, 0.63f, 0.57f, 0.62f * a });
        }

        // Crisp pine-soot ink top rim with dry-brush feibai gaps + thin perimeter lines
        WinPlatform::DrawQuad(sx, sy, w, 1.6f, { 0.10f, 0.11f, 0.10f, 0.82f * a });
        if (w >= 36.0f) {
            float speckStart = 6.0f + (float)(uid % 9);
            for (float dx = speckStart; dx + 8.0f < w; dx += 26.0f) {
                float sl = 5.0f + (float)((uid + (int)dx) % 6);
                WinPlatform::DrawQuad(sx + dx, sy + 0.15f, std::min(sl, w - dx - 2.0f), 1.0f,
                                      { 0.95f, 0.93f, 0.87f, 0.48f * a });
            }
        }
        const Color4 perim{ 0.14f, 0.16f, 0.15f, 0.62f * a };
        WinPlatform::DrawQuad(sx, sy + h - 1.1f, w, 1.1f, perim);
        WinPlatform::DrawQuad(sx, sy, 1.1f, h, perim);
        WinPlatform::DrawQuad(sx + w - 1.1f, sy, 1.1f, h, perim);
        drewSprite = true;
    } else if (skinFitToBox && !skinSpriteOverride.empty()) {
        Color4 tint = effRectColor;
        float shakeX = 0.0f;
        if (mech == MechType::BreakBrick && brickBreaking) {
            shakeX = std::sin(globalTime * 90.0f) * 2.0f;
            tint = MulColor(effRectColor, {1.0f, 0.80f, 0.72f, 1.0f});
        }
        if (additiveBlend) WinPlatform::SetAdditiveBlending(true);
        if (skinIsSaw) {
            atlases.DrawSprite(skinSpriteOverride, sx, sy, w, h, flipX, globalTime * 180.0f, tint, flipY);
        } else if (skinIsSpike) {
            int cols = std::max(1, skinTileCols);
            if (!rotated90) {
                float tw = w / (float)cols;
                for (int c = 0; c < cols; ++c) {
                    atlases.DrawSprite(skinSpriteOverride, sx + (float)c * tw, sy, tw, h, flipX, 0.0f, tint, flipY);
                }
            } else {
                float segH = h / (float)cols;
                for (int c = 0; c < cols; ++c) {
                    float cx = sx + w * 0.5f;
                    float cy = sy + ((float)c + 0.5f) * segH;
                    atlases.DrawSprite(skinSpriteOverride, cx - segH * 0.5f, cy - w * 0.5f, segH, w, flipX, -90.0f, tint, flipY);
                }
            }
        } else {
            int cols = std::max(1, skinTileCols);
            int rows = std::max(1, skinTileRows);
            float tw = w / (float)cols;
            float th = h / (float)rows;
            for (int r = 0; r < rows; ++r) {
                for (int c = 0; c < cols; ++c) {
                    atlases.DrawSprite(skinSpriteOverride, sx + (float)c * tw + shakeX, sy + (float)r * th, tw, th, flipX, 0.0f, tint, flipY);
                }
            }
        }
        if (additiveBlend) WinPlatform::SetAdditiveBlending(false);
        drewSprite = true;
    } else if (!drawName.empty()) {

        float extraSpin = spinVisual ? (globalTime * 180.0f) : 0.0f;
        if (additiveBlend) WinPlatform::SetAdditiveBlending(true);

        if (mech == MechType::PendulumAxe) {
            float interpT = (alpha < 0.999f) ? (renderPrevMechTimer + (mechTimer - renderPrevMechTimer) * alpha) : mechTimer;
            float curAng = pendulumBaseAngle + std::sin(interpT * 2.2f) * 0.90f;
            float tipX = pendulumPivotX + std::cos(curAng) * pendulumLength;
            float tipY = pendulumPivotY + std::sin(curAng) * pendulumLength;
            float midX = (pendulumPivotX + tipX) * 0.5f;
            float midY = (pendulumPivotY + tipY) * 0.5f;
            float angDeg = isFreeSize ? ((curAng + (rotated90 ? kPiHalf : 0.0f)) * kRadToDeg)
                                      : ((curAng - kPiHalf) * kRadToDeg);
            float s = 0.5f * scale;
            drewSprite = atlases.DrawSpriteCentered(drawName, midX - camX, midY - camY, s, flipY ? -s : s, angDeg, effRectColor);
        } else if (mech == MechType::Ufo) {
            // Exact tid=179 UFO: upright (never rotated 180 deg by editor rawX2 < rawX1), tilts slightly in flight
            float s = 0.5f * scale;
            float ang = curAimAngle;
            if (alpha < 0.999f) {
                float d = curAimAngle - renderPrevAimAngle;
                if (std::fabs(d) < 1.5f) ang = renderPrevAimAngle + d * alpha;
            }
            float angDeg = (ufoState == 1) ? (ang * kRadToDeg) : 0.0f;
            Color4 ufoTint = effRectColor;
            if (ufoState == 2) {
                ufoTint.a *= std::max(0.0f, 1.0f - ufoAnimFrame / 20.0f);
            }
            drewSprite = atlases.DrawSpriteCentered(drawName, centerX - camX, centerY - camY, s, s, angDeg, ufoTint);
        } else if (isFreeSize) {
            float ix1 = rawX1, iy1 = rawY1, ix2 = rawX2, iy2 = rawY2;
            if (alpha < 0.999f &&
                std::fabs(rawX1 - renderPrevRawX1) < 80.0f && std::fabs(rawY1 - renderPrevRawY1) < 80.0f &&
                std::fabs(rawX2 - renderPrevRawX2) < 80.0f && std::fabs(rawY2 - renderPrevRawY2) < 80.0f) {
                ix1 = renderPrevRawX1 + (rawX1 - renderPrevRawX1) * alpha;
                iy1 = renderPrevRawY1 + (rawY1 - renderPrevRawY1) * alpha;
                ix2 = renderPrevRawX2 + (rawX2 - renderPrevRawX2) * alpha;
                iy2 = renderPrevRawY2 + (rawY2 - renderPrevRawY2) * alpha;
            }
            float ang = std::atan2(iy2 - iy1, ix2 - ix1);
            if (rotated90) ang += kPiHalf;
            float angDeg = ang * kRadToDeg + extraSpin;
            float s = 0.5f * scale;
            float scX = flipX ? -s : s;
            float scY = flipY ? -s : s;
            float drawX = drawAtEndPoint ? (ix2 - camX) : ((ix1 + ix2) * 0.5f - camX);
            float drawY = drawAtEndPoint ? (iy2 - camY) : ((iy1 + iy2) * 0.5f - camY);
            drewSprite = atlases.DrawSpriteCentered(drawName, drawX, drawY, scX, scY, angDeg, effRectColor);
        } else {
            float angDeg = (rotated90 ? -90.0f : 0.0f) + extraSpin;
            if (typeId == 181) angDeg += 90.0f; // 2x_w2_sekira_10x100_1 is packed 198x21 horizontal for 10x100 vertical rect!
            float s = 0.5f * scale * 1.005f;
            float scX = flipX ? -s : s;
            float scY = flipY ? -s : s;
            if (mech == MechType::Gun || mech == MechType::RocketLauncher || mech == MechType::Laser) {
                float ang = InterpWrappedAngle(curAimAngle, renderPrevAimAngle, alpha);
                // All turret/rocket/laser sprites natively point LEFT (-X) with upright top at -Y (NDK CustomDrawPre: ang + PI).
                angDeg = ang * kRadToDeg + 180.0f;
                scX = s;
                scY = (std::cos(ang) > 0.0f) ? -s : s;
            } else if (mech == MechType::HeroCannon) {
                float ang = InterpWrappedAngle(curAimAngle, renderPrevAimAngle, alpha);
                angDeg = ang * kRadToDeg;
                scX = s;
                scY = s;
            } else if (mech == MechType::ChasingEnemy) {
                float ang = InterpWrappedAngle(curAimAngle, renderPrevAimAngle, alpha);
                if (typeId == 195) {
                    if (chasingAwake) {
                        angDeg = ang * kRadToDeg + 180.0f;
                        scX = s;
                        scY = (std::cos(ang) > 0.0f) ? -s : s;
                    } else {
                        angDeg = 0.0f;
                        scX = (std::cos(curAimAngle) > 0.0f) ? -s : s;
                        scY = s;
                    }
                } else {
                    angDeg = 0.0f;
                    scX = (std::cos(curAimAngle) > 0.0f) ? -s : s;
                    scY = s;
                }
            }
            Color4 tint = effRectColor;
            float drawY = centerY - camY;
            bool triedBreakDraw = false;
            if (mech == MechType::SwitchButton && buttonPressed) {
                drawY += 5.0f;
                tint = MulColor(effRectColor, {0.65f, 1.0f, 0.65f, 1.0f});
            } else if (mech == MechType::ToggleBlock && !mechOn) {
                tint = MulColor(effRectColor, {1.0f, 1.0f, 1.0f, 0.55f});
            } else if (mech == MechType::Water) {
                tint = MulColor(effRectColor, {1.0f, 1.0f, 1.0f, 0.78f});
            } else if (mech == MechType::BreakBrick && brickBreaking) {
                float shake = std::sin(globalTime * 90.0f) * 2.0f;
                drewSprite = atlases.DrawSpriteCentered(drawName, centerX - camX + shake, drawY,
                                                        scX, scY, angDeg, MulColor(effRectColor, {1.0f, 0.80f, 0.72f, 1.0f}));
                triedBreakDraw = true;
            }
            if (!triedBreakDraw) {
                drewSprite = atlases.DrawSpriteCentered(drawName, centerX - camX, drawY, scX, scY, angDeg, tint);
                // Exact CustomDraw tid=177 (0x53178..0x531f2): draw balloon glossy highlight overlay!
                if (drewSprite && mech == MechType::Balloon && typeId == 177) {
                    int bi = PosMod((int)(uid * 4.5 + (double)globalTime * 8.0), 4) + 1;
                    char blik[48];
                    std::snprintf(blik, sizeof(blik), "2x_w2_baloon_30x50_stay_blik_%02d", bi);
                    atlases.DrawSpriteCentered(blik, centerX - camX, drawY, scX, scY, angDeg, {1.0f, 1.0f, 1.0f, 0.85f * effRectColor.a});
                }
            }
        }
        if (additiveBlend) WinPlatform::SetAdditiveBlending(false);
    }

    // Calligraphic dry-brush top ink crest & flying-white highlights on non-stone solid blocks in Ink-Wash mode
    if (inkWashMode && !inkWashSolidStone && drewSprite && isSolid && !isFreeSize && kind != RectKind::Hazard &&
        mech != MechType::BreakBrick && w >= 18.0f && h >= 10.0f && !invisibleByAlpha) {
        WinPlatform::DrawQuad(sx, sy - 0.5f, w, 1.3f, {0.08f, 0.08f, 0.07f, 0.55f * effRectColor.a});
        if (w >= 36.0f) {
            float speckStart = 6.0f + (float)(uid % 9);
            for (float dx = speckStart; dx + 8.0f < w; dx += 26.0f) {
                float sl = 5.0f + (float)((uid + (int)dx) % 6);
                WinPlatform::DrawQuad(sx + dx, sy + 0.1f, std::min(sl, w - dx - 2.0f), 1.0f, {0.95f, 0.93f, 0.87f, 0.42f * effRectColor.a});
            }
        }
    }

    if (!drewSprite && (isSolid || kind == RectKind::Hazard || kind == RectKind::ExitDoor ||
                        kind == RectKind::Collectible || kind == RectKind::SecretItem)) {
        Color4 col{0.35f, 0.42f, 0.55f, 0.85f};
        if (kind == RectKind::Hazard) col = {0.88f, 0.22f, 0.22f, 0.90f};
        else if (kind == RectKind::ExitDoor) col = {0.25f, 0.85f, 0.40f, 0.90f};
        else if (kind == RectKind::Collectible || kind == RectKind::SecretItem) col = {0.95f, 0.80f, 0.20f, 0.90f};
        WinPlatform::DrawQuad(sx, sy, w, h, col);
    }

    if (debugOverlay) {
        Color4 box{0.2f, 1.0f, 0.4f, 0.45f};
        if (kind == RectKind::Hazard) box = {1.0f, 0.2f, 0.2f, 0.6f};
        else if (!isSolid) box = {0.4f, 0.6f, 1.0f, 0.25f};
        WinPlatform::DrawQuad(sx, sy, w, 1.0f, box);
        WinPlatform::DrawQuad(sx, sy + h - 1.0f, w, 1.0f, box);
        WinPlatform::DrawQuad(sx, sy, 1.0f, h, box);
        WinPlatform::DrawQuad(sx + w - 1.0f, sy, 1.0f, h, box);
    }
}
