#include "game/GameRect.h"
#include "engine/TypeMap.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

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
    flipY = (raw.flipY != 0);
    rotated90 = (raw.rotated90 != 0);
    isFreeSize = (raw.isFreeSize != 0);
    drawAtEndPoint = (raw.drawAtEndPoint != 0);

    scale = raw.scale;
    if (!std::isfinite(scale) || scale < 0.1f) scale = 1.0f;
    if (scale > 5.0f) scale = 5.0f;
    aimAngle = SafeFloat(raw.aimAngle, 20.0f);
    angleRad = SafeFloat(raw.angle, 100.0f);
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

    vx = 0.0f;
    vy = 0.0f;
    collected = false;
    active = true;
    visible = (typeId != 199 && typeId != 220);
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

    if (mech == MechType::PendulumAxe) {
        pendulumBaseAngle = std::atan2(rawY2 - rawY1, rawX2 - rawX1);
        pendulumLength = std::hypot(rawX2 - rawX1, rawY2 - rawY1);
        if (pendulumLength < 20.0f) pendulumLength = 80.0f;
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
    collected = false;
    active = true;
    visible = (typeId != 199 && typeId != 220);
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

    // Exact GameRectDataGet + ProcessAnimation (0x542f2..0x54814):
    // Timers and curMoveDir start at 0 so ping-pong (resetOnLoop==0) flips direction on frame 1!
    curMoveDirX = 0;
    curMoveDirY = 0;
    moveTimerX = 0.0f;
    pauseTimerX = 0.0f;
    moveTimerY = 0.0f;
    pauseTimerY = 0.0f;
    triggered = !triggerOnApproach;

    mechPhase = (float)((uid % 7) * 0.45f);
    mechTimer = mechPhase;
    mechOn = true;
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
    cannonHoldTimer = 0.0f;
    laserCharge = 0.0f;
    heroOnThis = false;

    if (std::fabs(aimAngle) > 0.01f) {
        curAimAngle = aimAngle;
    } else if (rotated90) {
        curAimAngle = flipY ? 1.5707963f : -1.5707963f;
    } else {
        curAimAngle = flipX ? 3.1415926f : 0.0f;
    }

    if (mech == MechType::ToggleBlock) {
        // Exact tid=420 Bonus 3 behavior (0x000591da..0x00059210):
        // frame 0 = empty (isPassable=1), frame 1 = solid (isPassable=0).
        // When rawAnimSpeed <= 0.001f, it stays permanently empty outline!
        if (rawAnimSpeed > 0.001f) {
            float initFrame = std::fmod(param1 / 300.0f, 2.0f);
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
    }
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

    if (const TypeInfo* info = LookupTypeInfo((WorldId)worldId, typeId)) {
        spriteName = info->sprite;
        isAnimated = info->animated;
        if (info->kind == RectKind::Decor) {
            isSolid = false;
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
        } else if (typeId == 739) {
            // Exact SetupSprites (0x50ba0, 0x230=1) & ProcessCustom (0x582ec / 0x59460): friendly hero launcher cannon!
            mech = MechType::HeroCannon;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
        } else if (ContainsCI(spriteName, "rocket_gun") || ContainsCI(spriteName, "rocket_pod")) {
            mech = MechType::RocketLauncher;
            kind = RectKind::Decor;
        } else if (ContainsCI(spriteName, "w2_gun_") || ContainsCI(spriteName, "bonus2_gun_pas")) {
            mech = MechType::Gun;
            kind = RectKind::Decor;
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
        } else if (ContainsCI(spriteName, "fan_01") || ContainsCI(spriteName, "fanblock")) {
            mech = MechType::Fan;
        } else if (typeId == 476 || typeId == 477 || typeId == 486) {
            // Exact SetupSprites (0x4fd6c, 0x4f88c, 0x51b5e): lethal hazard flag 0x24c = 1!
            mech = MechType::None;
            kind = RectKind::Hazard;
            isSolid = false;
            origSolid = false;
        } else if (typeId == 22 || ContainsCI(spriteName, "water_40x40")) {
            mech = MechType::Water;
            kind = RectKind::Decor;
        } else if (ContainsCI(spriteName, "sand_40x40")) {
            mech = MechType::Sand;
            kind = RectKind::Decor;
            isSolid = false;
            origSolid = false;
        } else if (typeId == 679 || typeId == 680 || typeId == 681) {
            // Exact SetupSprites (0x521f6, 0xd4=1) & Collide (0x56db8): World 3 slippery ice blocks!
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
        } else if (ContainsCI(spriteName, "brick_40x20") || ContainsCI(spriteName, "bonus2_brick_") || ContainsCI(spriteName, "bonus7_brick_")) {
            mech = MechType::BreakBrick;
            kind = RectKind::Solid;
            isSolid = true;
            origSolid = true;
        } else if (ContainsCI(spriteName, "baloon_30x50_stay")) {
            mech = MechType::Balloon;
            kind = RectKind::Decor;
        } else if (ContainsCI(spriteName, "bubble_stay")) {
            mech = MechType::Bubble;
            kind = RectKind::Decor;
        } else if (ContainsCI(spriteName, "kapkan")) {
            mech = MechType::Trap;
            kind = RectKind::Hazard;
        } else if (typeId == 179) {
            // Only tid=179 (ufo_70x60) is interactive UFO; tid=180 (ufo_alien) is passive decor (0x51438)
            mech = MechType::Ufo;
            kind = RectKind::Decor;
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
        } else if (typeId == 197) {
            // Exact SetupSprites (0x0004ead8): 3-frame cylindrical crusher roller (this[0x24c]=1, isPassable=1)
            // Must NOT spin around Z axis; its 3 frames animate spikes rolling along the cylinder!
            mech = MechType::CrusherRoller;
            kind = RectKind::Hazard;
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
        } else if (typeId == 182) {
            // Only tid=182 (blade) is PendulumAxe; tid=181 (sekira_10x100_1) is passive wooden pole decor (0x4ea50)!
            mech = MechType::PendulumAxe;
            kind = RectKind::Hazard;
        } else if (ContainsCI(spriteName, "spikeball")) {
            mech = MechType::Spikeball;
            kind = RectKind::Hazard;
            spinVisual = true;
        }

        if (isAnimated) {
            animFrames = atlases.ResolveAnimSequence(spriteName);
        }
        if (ContainsCI(spriteName, "shesterenka") || ContainsCI(spriteName, "circular_")) {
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

void GameRect::Draw(SpriteAtlasManager& atlases, float camX, float camY, float globalTime, bool debugOverlay, float alpha) const {
    if (!visible || collected) return;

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

    // Exact 0x00055c24 frame selection: (int)(uid * 4.5 + globalTime * animSpeed) % numFrames
    std::string overrideName;
    const std::string* drawName = &spriteName;
    if (mech == MechType::ToggleBlock) {
        overrideName = mechOn ? "2x_bonus4_block_30x30a" : "2x_bonus4_block_30x30_empty";
        drawName = &overrideName;
    } else if (mech == MechType::ChasingEnemy && typeId == 195) {
        // Exact tid=195 3-state animation (0x59076 / 0x5b816 / 0x5b84e): sleep -> fly -> eat!
        char buf[64];
        if (!chasingAwake) {
            int fi = ((int)(globalTime * 8.0f) % 3) + 1;
            std::snprintf(buf, sizeof(buf), "2x_w2_monstr_40x50_sleep_0%d", fi);
        } else if (chasingBiting) {
            int fi = ((int)(globalTime * 22.0f) % 8) + 1;
            std::snprintf(buf, sizeof(buf), "2x_w2_monstr_50x40_eat_0%d", fi);
        } else {
            int fi = ((int)(globalTime * 14.0f) % 4) + 1;
            std::snprintf(buf, sizeof(buf), "2x_w2_monstr_50x40_fly_0%d", fi);
        }
        overrideName = buf;
        drawName = &overrideName;
    } else if (mech == MechType::Ufo && typeId == 179) {
        if (ufoState == 0) {
            overrideName = "2x_w2_ufo_70x60_open";
        } else {
            int fi = ((int)ufoAnimFrame % 4) + 1;
            char buf[48];
            std::snprintf(buf, sizeof(buf), "2x_w2_ufo_70x60_0%d", fi);
            overrideName = buf;
        }
        drawName = &overrideName;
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
        overrideName = kKapkanFrames[fi];
        drawName = &overrideName;
    } else if (mech == MechType::LavaPillar) {
        int fi = ((int)(globalTime * 10.0f) % 3) + 1;
        char buf[64];
        std::snprintf(buf, sizeof(buf), mechOn ? "2x_bonus3_lavastolb_act_10x20_0%d" : "2x_bonus3_lavastolb_pas_10x20_0%d", fi);
        overrideName = buf;
        drawName = &overrideName;
    } else if (mech == MechType::Conveyor && animFrames.size() > 1) {
        int n = (int)animFrames.size();
        int idx = (int)((double)globalTime * (double)animSpeed) % n;
        if (idx < 0) idx += n;
        if (!flipX && param1 < -0.1f) idx = (n - 1) - idx;
        drawName = &animFrames[(size_t)idx];
    } else if (kind == RectKind::ExitDoor && !animFrames.empty()) {
        // Exact tid=58 SetupSprites (0x52894..0x528ae) & ProcessCustom (0x5a98c..0x5aa64):
        // Idle door stays on door_01 until hero enters <28px trigger radius; then plays door_01..29 exit sequence!
        int fi = doorTriggered ? std::max(0, std::min((int)animFrames.size() - 1, (int)doorAnimFrame)) : 0;
        drawName = &animFrames[(size_t)fi];
    } else if (animFrames.size() > 1) {
        int idx = (int)(uid * 4.5 + (double)globalTime * (double)animSpeed) % (int)animFrames.size();
        if (idx < 0) idx += (int)animFrames.size();
        drawName = &animFrames[(size_t)idx];
    }

    // Exact Water (tid=22) & Quicksand (tid=118) deep fill extending param1 px below surface (0x5aaf8..0x5abbc)
    if ((mech == MechType::Water || mech == MechType::Sand) && (extraH > 1.0f || param2 > 100.0f)) {
        std::string deepSprite;
        Color4 deepTint{1.0f, 1.0f, 1.0f, 1.0f};
        if (mech == MechType::Water) {
            deepSprite = "2x_water_40x40_deep";
            deepTint = {1.0f, 1.0f, 1.0f, 0.78f};
        } else {
            int fi = ((int)(uid * 4.5 + (double)globalTime * 6.0) % 4) + 1;
            char buf[48];
            std::snprintf(buf, sizeof(buf), "2x_sand_40x40_deep_0%d", fi);
            deepSprite = buf;
        }
        float startY = (param2 > 100.0f) ? sy : (sy + h);
        float fillH = (param2 > 100.0f) ? (h + extraH) : extraH;
        const float tileH = 40.0f;
        for (float dy = 0.0f; dy < fillH; dy += tileH) {
            float segH = std::min(tileH, fillH - dy);
            atlases.DrawSprite(deepSprite, sx, startY + dy, w, segH, false, 0.0f, deepTint, false);
        }
        if (param2 > 100.0f) {
            return; // Submerged deep zone: surface wave sprite is hidden (0x5b09c / 0x5b0b8)
        }
    }

    // Collectible mushroom glow aura
    if (kind == RectKind::Collectible && spriteName == "2x_mushroom") {
        float pulse = 0.5f + 0.06f * std::sin(globalTime * 5.0f + (float)uid);
        atlases.DrawSpriteCentered("2x_mushroom_fx", centerX - camX, centerY - camY,
                                   pulse, pulse, globalTime * 45.0f, {1, 1, 1, 0.75f});
    } else if (kind == RectKind::SecretItem) {
        float pulse = 0.55f + 0.10f * std::sin(globalTime * 6.0f + (float)uid);
        float bob = std::sin(globalTime * 4.0f + (float)uid) * 3.0f;
        atlases.DrawSpriteCentered("2x_mushroom_fx", centerX - camX, centerY - camY + bob,
                                   pulse, pulse, globalTime * 65.0f, {1.0f, 0.90f, 0.35f, 0.85f});
        if (!drawName->empty() && atlases.FindSprite(*drawName)) {
            atlases.DrawSpriteCentered(*drawName, centerX - camX, centerY - camY + bob, 0.5f, 0.5f, 0.0f);
            return;
        }
    }

    bool drewSprite = false;
    if (!drawName->empty() &&
        (atlases.FindSprite(*drawName) || atlases.LoadStandalone("images/" + *drawName + ".png"))) {

        float extraSpin = spinVisual ? (globalTime * 180.0f) : 0.0f;

        if (mech == MechType::PendulumAxe) {
            float curAng = pendulumBaseAngle + std::sin(mechTimer * 2.2f) * 0.90f;
            float tipX = rawX1 + std::cos(curAng) * pendulumLength;
            float tipY = rawY1 + std::sin(curAng) * pendulumLength;
            float midX = (rawX1 + tipX) * 0.5f;
            float midY = (rawY1 + tipY) * 0.5f;
            float angDeg = (curAng + (rotated90 ? kPiHalf : 0.0f)) * kRadToDeg;
            float s = 0.5f * scale;
            atlases.DrawSpriteCentered(*drawName, midX - camX, midY - camY, s, flipY ? -s : s, angDeg);
            drewSprite = true;
        } else if (mech == MechType::Ufo) {
            // Exact tid=179 UFO: upright (never rotated 180 deg by editor rawX2 < rawX1), tilts slightly in flight
            float s = 0.5f * scale;
            float angDeg = (ufoState == 1) ? (curAimAngle * kRadToDeg) : 0.0f;
            atlases.DrawSpriteCentered(*drawName, centerX - camX, centerY - camY, s, s, angDeg);
            drewSprite = true;
        } else if (isFreeSize) {
            float ang = std::atan2(rawY2 - rawY1, rawX2 - rawX1);
            if (rotated90) ang += kPiHalf;
            float angDeg = ang * kRadToDeg + extraSpin;
            float s = 0.5f * scale;
            float scX = flipX ? -s : s;
            float scY = flipY ? -s : s;
            float drawX = drawAtEndPoint ? (rawX2 - camX) : (centerX - camX);
            float drawY = drawAtEndPoint ? (rawY2 - camY) : (centerY - camY);
            atlases.DrawSpriteCentered(*drawName, drawX, drawY, scX, scY, angDeg);
            drewSprite = true;
        } else {
            float angDeg = (rotated90 ? -90.0f : 0.0f) + extraSpin;
            if (typeId == 181) angDeg += 90.0f; // 2x_w2_sekira_10x100_1 is packed 198x21 horizontal for 10x100 vertical rect!
            if (mech == MechType::Gun || mech == MechType::RocketLauncher ||
                mech == MechType::HeroCannon || mech == MechType::Laser) {
                angDeg = curAimAngle * kRadToDeg;
            }
            float s = 0.5f * scale * 1.005f;
            float scX = flipX ? -s : s;
            float scY = flipY ? -s : s;
            Color4 tint{1, 1, 1, 1};
            float drawY = centerY - camY;
            if (mech == MechType::SwitchButton && buttonPressed) {
                drawY += 5.0f;
                tint = {0.65f, 1.0f, 0.65f, 1.0f};
            } else if (mech == MechType::ToggleBlock && !mechOn) {
                tint = {1.0f, 1.0f, 1.0f, 0.55f};
            } else if (mech == MechType::Water) {
                tint = {1.0f, 1.0f, 1.0f, 0.78f};
            } else if (kind == RectKind::CrumbleBlock && crumbleTimer >= 0.0f) {
                float shake = std::sin(globalTime * 80.0f) * 2.0f;
                atlases.DrawSpriteCentered(*drawName, centerX - camX + shake, drawY,
                                           scX, scY, angDeg, {1.0f, 0.7f, 0.7f, 1.0f});
                drewSprite = true;
            }
            if (!drewSprite) {
                atlases.DrawSpriteCentered(*drawName, centerX - camX, drawY, scX, scY, angDeg, tint);
                drewSprite = true;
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
