#include "game/WorldInternal.h"
using namespace WorldDetail;

namespace {
    enum class InkSurfaceKind : int {
        Wood = 0,
        Wet = 1,
        Metal = 2,
        Ice = 3,
        Underwater = 4,
        Stone = 5
    };

    InkSurfaceKind PickInkSurfaceKind(const GameRect* surfaceRect, bool inWater, int inkMood) {
        if (inWater) return InkSurfaceKind::Underwater;
        if (surfaceRect) {
            if (surfaceRect->mech == MechType::IceBlock) return InkSurfaceKind::Ice;
            if (surfaceRect->mech == MechType::Water) return InkSurfaceKind::Underwater;
            if (surfaceRect->typeId == InkTid::kDominoTile) {
                return (inkMood == 12) ? InkSurfaceKind::Metal : InkSurfaceKind::Wood;
            }
            if (surfaceRect->typeId == InkTid::kFlipPlatform) return InkSurfaceKind::Ice;
            if (surfaceRect->mech == MechType::BreakBrick) return InkSurfaceKind::Wood;
            if (surfaceRect->typeId == InkTid::kPushBlock ||
                surfaceRect->typeId == InkTid::kElevator ||
                surfaceRect->typeId == InkTid::kSwitchGate ||
                surfaceRect->typeId == InkTid::kWeightPlate) {
                return InkSurfaceKind::Metal;
            }
        }
        switch (inkMood) {
            case 10: return InkSurfaceKind::Wood;
            case 2:
            case 3:
            case 6:  return InkSurfaceKind::Wet;
            case 12: return InkSurfaceKind::Metal;
            case 4:
            case 7:
            case 13: return InkSurfaceKind::Ice;
            case 11: return InkSurfaceKind::Underwater;
            default: return InkSurfaceKind::Stone;
        }
    }

    const char* InkStepSfxForSurface(InkSurfaceKind kind, int parity) {
        const bool alt = ((parity & 1) != 0);
        switch (kind) {
            case InkSurfaceKind::Wood:       return alt ? "ink_step_wood_1" : "ink_step_wood_0";
            case InkSurfaceKind::Wet:        return alt ? "ink_step_wet_1" : "ink_step_wet_0";
            case InkSurfaceKind::Metal:      return alt ? "ink_step_metal_1" : "ink_step_metal_0";
            case InkSurfaceKind::Ice:        return alt ? "ink_step_ice_1" : "ink_step_ice_0";
            case InkSurfaceKind::Underwater: return alt ? "ink_step_underwater_1" : "ink_step_underwater_0";
            case InkSurfaceKind::Stone:
            default:                         return alt ? "ink_step_stone_1" : "ink_step_stone_0";
        }
    }

    const char* InkLandSfxForSurface(InkSurfaceKind kind) {
        switch (kind) {
            case InkSurfaceKind::Wood:       return "ink_land_wood";
            case InkSurfaceKind::Wet:        return "ink_land_wet";
            case InkSurfaceKind::Metal:      return "ink_land_metal";
            case InkSurfaceKind::Ice:        return "ink_land_ice";
            case InkSurfaceKind::Underwater: return "ink_land_underwater";
            case InkSurfaceKind::Stone:
            default:                         return "ink_land_stone";
        }
    }

    int s_inkStepParity = 0;
    float s_inkWallSlideAudioTimer = 0.07f;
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

    auto checkInkGravityAndBoost = [&]() {
        if (!m_ink.active || m_hero.dead || m_hero.inCannonRectIdx >= 0 || m_hero.inBubbleRectIdx >= 0) return;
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

        // Gale Boost Ring (kBoostRing = 948): directional kinetic burst + full jump & dash refresh!
        for (size_t bi : m_mechIndices) {
            GameRect& br = m_rects[bi];
            if (!br.active || br.typeId != InkTid::kBoostRing || br.mechTimer > 0.0f) continue;
            if (Overlaps(m_hero.x1 - 2.0f, m_hero.y1 - 2.0f, m_hero.x2 + 2.0f, m_hero.y2 + 2.0f,
                         br.x1 - 2.0f, br.y1 - 2.0f, br.x2 + 2.0f, br.y2 + 2.0f)) {
                br.mechTimer = 0.28f;
                const float angRad = br.param1 * (kPi / 180.0f);
                const float spd = (br.param2 > 80.0f) ? br.param2 : 460.0f;
                const float dx = std::cos(angRad);
                const float dy = std::sin(angRad);
                m_hero.vx = dx * spd;
                // Add subtle buoyancy when launching horizontally so long abyss spans glide effortlessly
                m_hero.vy = dy * spd + ((std::fabs(dy) < 0.22f) ? -68.0f : 0.0f);
                m_hero.onGround = false; m_hero.onGroundSubsteps = 0;
                m_hero.onCeiling = false; m_hero.onCeilingSubsteps = 0;
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_ink.dashCharges = 1;
                m_ink.dashCooldown = 0.0f;
                m_ink.dashTimer = 0.0f;
                m_ink.dashFlash = 0.55f;
                if (std::fabs(dx) > 0.15f) m_hero.facingRight = (dx >= 0.0f);
                SpawnInkBurstFx(br.CenterX(), br.CenterY(), 64.0f, { 0.16f, 0.94f, 0.56f, 1.0f });
                if (m_vfxEnabled || m_ink.active) TriggerShockwave(br.CenterX(), br.CenterY(), 0.28f, 0.22f, { 0.20f, 0.94f, 0.62f, 1.0f });
                if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.016f);
                m_ink.combatHeat = std::min(1.0f, std::max(m_ink.combatHeat + 0.30f, 0.45f));
                m_audio.PlaySoundEffectSpatial("ink_boost_ring", br.CenterX(), br.CenterY(), 0.95f);
                break;
            }
        }
    };

    if (m_ink.active) {
        m_ink.dashCooldown = m_tuning.noCooldown ? 0.0f : std::max(0.0f, m_ink.dashCooldown - dt);
        m_ink.dashInvulnTimer = std::max(0.0f, m_ink.dashInvulnTimer - dt);
        if (m_ink.skidTimer > 0.0f) {
            if (!m_hero.onGround && !m_hero.onCeiling) {
                m_ink.skidTimer = 0.0f;
            } else {
                m_ink.skidTimer = std::max(0.0f, m_ink.skidTimer - dt);
            }
        }
        if (std::fabs(m_ink.recoilVx) > 0.0f) {
            m_ink.recoilVx *= std::exp(-24.0f * dt);
            if (std::fabs(m_ink.recoilVx) < 8.0f) m_ink.recoilVx = 0.0f;
        }
        if ((specialPressed || m_ink.dashBufferTimer > 0.0f) && !m_hero.dead && !m_levelComplete &&
            m_ink.dashTimer <= 0.0f && m_ink.dashCooldown <= 0.0f &&
            (m_ink.dashCharges > 0 || m_tuning.noCooldown)) {
            m_ink.dashBufferTimer = 0.0f;
            m_ink.recoilVx = 0.0f;
            m_ink.skidTimer = 0.0f;
            m_ink.fastFallT = 0.0f;
            m_ink.wallChargeT = 0.0f;
            m_ink.dashDir = (moveRight && !moveLeft) ? 1.0f
                         : ((moveLeft && !moveRight) ? -1.0f : (m_hero.facingRight ? 1.0f : -1.0f));
            m_hero.facingRight = (m_ink.dashDir > 0.0f);
            m_ink.dashTimer = 0.135f;
            m_ink.dashInvulnTimer = 0.165f;
            m_ink.dashCooldown = m_tuning.noCooldown ? 0.0f : 0.22f;
            if (!m_tuning.noCooldown) m_ink.dashCharges = std::max(0, m_ink.dashCharges - 1);
            m_ink.dashFlash = 0.65f;
            m_ink.dashTrailTimer = 0.0f;
            m_ink.combatHeat = std::min(1.0f, std::max(m_ink.combatHeat + 0.22f, 0.36f));
            m_hero.jumpHoldTimer = -1.0f;
            m_hero.forcedJumpTimer = 0.0f;
            m_hero.wallJumpVx = 0.0f;
            m_hero.vy = 0.0f;
            m_hero.saltoRemaining = 0.0f;
            TriggerSquash(1.36f, 0.70f);
            TriggerDirectionalPunch(m_ink.dashDir, 0.0f, 2.4f);
            WinPlatform::SetGamepadRumble(0.16f, 0.30f, 0.06f);
            SpawnInkDashBrush(m_hero.CenterX(), m_hero.CenterY(), m_ink.dashDir * 540.0f, 0.0f);
            SpawnHeroAfterimage({0.90f, 0.20f, 0.14f, 0.85f}, false);
            m_audio.PlaySoundEffect("ink_dash_snap", 0.94f);
            m_audio.PlaySoundEffect("ink_dash", 0.72f);
        }
        if (m_ink.dashTimer > 0.0f) {
            const bool canWallJ = (m_hero.onWallJumpSubsteps > 0 && m_hero.lastWallNormal != 0 && !m_hero.onGround && !m_hero.onCeiling);
            const bool canSurfJ = (m_hero.onGroundSubsteps > 0 || m_hero.onCeilingSubsteps > 0 || (m_hero.coyoteSubsteps > 0 && !m_hero.surfaceJumpUsed));
            if (m_hero.jumpBufferTimer > 0.0f && (canSurfJ || canWallJ || m_hero.jumpsRemaining > 0)) {
                m_ink.dashTimer = 0.0f;
                m_ink.dashInvulnTimer = std::min(m_ink.dashInvulnTimer, 0.04f);
            } else if ((attackPressed || m_ink.slashBufferTimer > 0.0f) && m_ink.slashCooldown <= 0.0f) {
                m_ink.dashTimer = 0.0f;
                m_ink.dashInvulnTimer = std::min(m_ink.dashInvulnTimer, 0.04f);
                m_hero.vx = m_ink.dashDir * 210.0f * m_tuning.runSpeedMul;
            } else {
                m_ink.dashTimer -= dt;
                m_hero.vx = m_ink.dashDir * 540.0f * m_tuning.runSpeedMul;
                m_hero.vy = 0.0f;
                const int dashCut = m_inkRenderer.CutFoliageInCircle(
                    m_hero.CenterX(), m_hero.CenterY() + 2.0f, 22.0f, m_ink.dashDir, -0.25f);
                if (dashCut > 0) {
                    m_audio.PlaySoundEffectSpatial("ink_cut_grass", m_hero.CenterX(), m_hero.CenterY(), 0.48f);
                }
                m_ink.dashTrailTimer -= dt;
                if (m_ink.dashTrailTimer <= 0.0f) {
                    m_ink.dashTrailTimer = 0.014f;
                    SpawnHeroAfterimage({0.90f, 0.20f, 0.14f, 0.72f}, false);
                    SpawnInkDashBrush(m_hero.CenterX(), m_hero.CenterY(), m_ink.dashDir * 540.0f, 0.0f);
                }
                if (m_ink.dashTimer <= 0.0f) {
                    m_ink.dashTimer = 0.0f;
                    const float carry = 295.0f * m_tuning.runSpeedMul;
                    if ((moveLeft && !moveRight && m_ink.dashDir > 0.0f) ||
                        (moveRight && !moveLeft && m_ink.dashDir < 0.0f)) {
                        const float revDir = moveRight ? 1.0f : -1.0f;
                        m_hero.facingRight = (revDir > 0.0f);
                        m_hero.vx = revDir * carry;
                        m_hero.inputVx = revDir * carry;
                    } else {
                        m_hero.vx = m_ink.dashDir * carry;
                        m_hero.inputVx = m_ink.dashDir * carry;
                    }
                }
                checkInkGravityAndBoost();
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
        if (m_ink.active) {
            const float spd = std::hypot(m_hero.vx, m_hero.vy);
            const float splashGain = 0.48f + 0.36f * std::max(0.0f, std::min(1.0f, spd / 420.0f));
            m_audio.PlaySoundEffect("ink_water_splash", splashGain);
        } else {
            m_audio.PlaySoundVariant(kWaterSfx, 3);
        }
        SpawnAnimatedFx(hcx, m_hero.y2, "2x_water_splash_", 8, 28.0f, 0.50f, 0.30f);
    } else if (!m_hero.inWater && prevWater && m_ink.active) {
        const float spd = std::hypot(m_hero.vx, m_hero.vy);
        const float splashGain = 0.36f + 0.28f * std::max(0.0f, std::min(1.0f, spd / 360.0f));
        m_audio.PlaySoundEffect("ink_water_splash", splashGain);
    }
    if (m_ink.active) {
        const GameRect* activeSurf = nullptr;
        if (m_hero.onGround && m_standingRectIdx >= 0 && m_standingRectIdx < (int)m_rects.size()) {
            activeSurf = &m_rects[(size_t)m_standingRectIdx];
        } else if (m_hero.onCeiling && m_ceilingRectIdx >= 0 && m_ceilingRectIdx < (int)m_rects.size()) {
            activeSurf = &m_rects[(size_t)m_ceilingRectIdx];
        }
        m_ink.surfaceKind = (int)PickInkSurfaceKind(activeSurf, m_hero.inWater, m_ink.mood);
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
                float baseDamp = 0.97f;
                if (m_ink.active) {
                    if (m_hero.onGround || m_hero.onCeiling) {
                        baseDamp = 0.80f;
                    } else if (std::fabs(m_hero.vx) > 365.0f * std::max(1.0f, m_tuning.runSpeedMul)) {
                        baseDamp = 0.978f; // Preserve BoostRing / super-run aerial glide carry
                    } else {
                        baseDamp = 0.935f;
                    }
                } else {
                    baseDamp = (std::fabs(m_hero.vx) > 50.0f) ? 0.97f : 0.86f;
                }
                if (m_hero.inWater || m_hero.inSand) baseDamp = 0.86f;
                m_hero.vx *= baseDamp;
                if (std::fabs(m_hero.vx) < 1.5f) m_hero.vx = 0.0f;
            }
        }
    };

    applyHorizontalVelocity();

    // Running footsteps (0.27s classic / material-differentiated cadence in Cyber-Ink) & dust puffs (0.12s, exact ProcessCharacter 0x5bee4)
    if (!m_isMiniGame && (m_hero.onGround || m_hero.onCeiling) && std::fabs(m_hero.vx) >= 65.0f) {
        m_hero.footstepTimer -= dt;
        if (m_hero.footstepTimer <= 0.0f) {
            if (m_ink.active) {
                const float speedNorm = std::max(0.0f, std::min(1.0f, (std::fabs(m_hero.vx) - 65.0f) / 260.0f));
                m_hero.footstepTimer = std::max(0.19f, 0.28f - 0.07f * speedNorm);
                const GameRect* surfRect = m_hero.onGround
                    ? ((m_standingRectIdx >= 0 && m_standingRectIdx < (int)m_rects.size()) ? &m_rects[(size_t)m_standingRectIdx] : nullptr)
                    : ((m_ceilingRectIdx >= 0 && m_ceilingRectIdx < (int)m_rects.size()) ? &m_rects[(size_t)m_ceilingRectIdx] : nullptr);
                const InkSurfaceKind surf = PickInkSurfaceKind(surfRect, m_hero.inWater, m_ink.mood);
                m_ink.surfaceKind = (int)surf;
                const float stepGain = 0.26f + 0.14f * speedNorm;
                m_audio.PlaySoundEffect(InkStepSfxForSurface(surf, s_inkStepParity++), stepGain);
            } else {
                m_hero.footstepTimer = 0.27f;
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

    // Local Anti-Gravity Field (kGravityField = 945) & Gale Boost Ring (kBoostRing = 948) (Cyber-Ink only!)
    checkInkGravityAndBoost();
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
        if (m_ink.active && !m_hero.inWater && !m_hero.inSand) {
            if (!m_hero.onGround && !m_hero.onCeiling &&
                std::fabs(m_hero.vy) < 55.0f && jumpHeld && m_hero.jumpHoldTimer <= 0.0f) {
                g *= 0.82f;
            } else if (m_hero.vy * m_hero.gravityDir > 45.0f) {
                g *= 1.24f;
            }
        }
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
    const bool isWallSliding = (!m_isMiniGame && m_hero.onWallSlideSubsteps > 0 && pressingIntoWall &&
        !m_hero.onGround && !m_hero.onCeiling &&
        m_hero.jumpHoldTimer <= 0.0f && m_hero.forcedJumpTimer <= 0.0f &&
        !m_hero.inWater && !m_hero.inSand);
    if (isWallSliding) {
        // Exact ProcessCharacter (0x5bcda -> 0x5c370): Slicker (char 3) clings stationary with vy = 0!
        m_hero.vy = (m_selectedCharacter == 3) ? 0.0f : (kWallSlideVy * m_hero.gravityDir);
        if (IsInkWashMode() && m_inkWallTimer <= 0.0f) {
            m_inkWallTimer = 0.032f;
            float wallX = m_hero.onWallRight ? m_hero.x2 : m_hero.x1;
            SpawnInkWallStreak(wallX, m_hero.CenterY(), m_hero.onWallRight ? -1 : 1);
        }
        if (m_ink.active) {
            s_inkWallSlideAudioTimer -= dt;
            if (s_inkWallSlideAudioTimer <= 0.0f) {
                s_inkWallSlideAudioTimer = 0.24f;
                m_audio.PlaySoundEffect("ink_wall_slide", 0.28f);
            }
        }
    } else if (m_ink.active) {
        s_inkWallSlideAudioTimer = 0.07f;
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

    // Wave 4 Cyber-Ink Hero Acting Micro-Poses: Fast-Fall Hat Lift & Wall-Cling Charge
    if (m_ink.active) {
        const bool isFastFalling = (!m_hero.onGround && !m_hero.onCeiling &&
                                    m_hero.onWallSlideSubsteps <= 0 &&
                                    !m_hero.inWater && !m_hero.inSand &&
                                    m_ink.dashTimer <= 0.0f &&
                                    (m_hero.vy * m_hero.gravityDir) > 210.0f);
        const float ffTarget = isFastFalling ? 1.0f : 0.0f;
        m_ink.fastFallT += (ffTarget - m_ink.fastFallT) * (1.0f - std::exp(-(isFastFalling ? 14.0f : 18.0f) * dt));
        if (m_ink.fastFallT < 0.005f) m_ink.fastFallT = 0.0f;

        const bool isWallClinging = (!m_hero.onGround && !m_hero.onCeiling &&
                                     m_hero.onWallSlideSubsteps > 0 && m_ink.dashTimer <= 0.0f);
        const float wcTarget = isWallClinging ? 1.0f : 0.0f;
        m_ink.wallChargeT += (wcTarget - m_ink.wallChargeT) * (1.0f - std::exp(-(isWallClinging ? 12.0f : 18.0f) * dt));
        if (m_ink.wallChargeT < 0.005f) m_ink.wallChargeT = 0.0f;
    }
}

void World::UpdateInkSlash(float dt, bool attackPressed, float attackAngleRad, bool attackHasAngle) {
    m_ink.slashCooldown = m_tuning.noCooldown ? 0.0f : std::max(0.0f, m_ink.slashCooldown - dt);
    if (m_ink.sheatheTimer > 0.0f) {
        m_ink.sheatheTimer = std::max(0.0f, m_ink.sheatheTimer - dt);
    }
    const bool fromBuffer = (!attackPressed && m_ink.slashBufferTimer > 0.0f);
    if ((attackPressed || fromBuffer) && !m_hero.dead && !m_levelComplete && m_ink.slashCooldown <= 0.0f &&
        m_hero.inCannonRectIdx < 0 && !m_hero.teleporting) {
        const bool useHasAngle = fromBuffer ? m_ink.bufferedSlashHasAngle : attackHasAngle;
        const float useAngle = fromBuffer ? m_ink.bufferedSlashAngle : attackAngleRad;
        m_ink.slashBufferTimer = 0.0f;
        m_ink.sheatheTimer = 0.0f;
        m_ink.slashAngle = useHasAngle ? useAngle : (m_hero.facingRight ? 0.0f : kPi);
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
    const float prevSlash = m_ink.slashTimer;
    m_ink.slashTimer = std::max(0.0f, m_ink.slashTimer - dt);
    if (prevSlash > 0.0f && m_ink.slashTimer <= 0.0f) {
        m_ink.sheatheTimer = 0.24f;
    }
    // Keep final 25ms purely visual follow-through
    if (m_ink.slashTimer <= 0.025f) return;

    const float hcx = m_hero.CenterX();
    const float hcy = m_hero.CenterY();
    const float dirX = std::cos(m_ink.slashAngle);
    const float dirY = std::sin(m_ink.slashAngle);
    const float scx = hcx + dirX * 24.0f;
    const float scy = hcy + dirY * 24.0f;
    const float sRad = (dirY > 0.35f) ? 29.0f : 26.0f;

    // Wave 4 Cuttable Interactive Foliage (割草): slice grass & bamboo stalks cleanly along slash arc!
    const int cutCount = m_inkRenderer.CutFoliageInCircle(scx, scy, sRad + 4.0f, dirX, dirY);
    if (cutCount > 0) {
        m_audio.PlaySoundEffectSpatial("ink_cut_grass", scx, scy, 0.58f);
    }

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
        SpawnDirectionalInkSparks(wx, wy, dirX, dirY, count, golden);
    };
    auto triggerHeavyHitFeel = [&](float hx, float hy) {
        if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.036f);
        TriggerDirectionalPunch(dirX, dirY, 3.8f);
        TriggerShake(2.2f, 0.08f);
        if (std::fabs(dirX) > 0.35f) {
            m_ink.recoilVx = -dirX * 140.0f;
        }
        SpawnInkCleave(hx, hy, m_ink.slashAngle, false);
        m_audio.PlaySoundEffect("ink_hit_heavy", 0.90f);
        WinPlatform::SetGamepadRumble(0.28f, 0.50f, 0.07f);
    };
    auto triggerPropPogoFeel = [&](float hx, float hy, bool downPogo) {
        if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.030f);
        TriggerDirectionalPunch(downPogo ? 0.0f : dirX, downPogo ? 1.0f : dirY, 3.0f);
        SpawnInkCleave(hx, hy, m_ink.slashAngle, false);
        WinPlatform::SetGamepadRumble(0.20f, 0.44f, 0.06f);
    };
    auto triggerPerfectParryFeel = [&](float px, float py, float ax, float ay) {
        m_ink.parryFlash = 1.0f;
        m_ink.impactFrameTimer = std::max(m_ink.impactFrameTimer, 0.055f);
        m_ink.zoomTarget = std::max(m_ink.zoomTarget, 0.035f);
        if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.066f);
        TriggerDirectionalPunch(ax, ay, 6.0f);
        TriggerShake(4.0f, 0.13f);
        SpawnInkCleave(px, py, m_ink.slashAngle, true);
        SpawnDirectionalInkSparks(px, py, ax, ay, 11, true);
        m_audio.PlaySoundEffectSpatial("ink_hit_crit", px, py, 0.65f);
        WinPlatform::SetGamepadRumble(0.65f, 0.85f, 0.14f);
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
        spawnSlashSparks(r.CenterX(), r.CenterY(), 7, false);
        SpawnInkDashBrush(r.CenterX(), r.CenterY(), dirX * 240.0f - dirY * 65.0f, dirY * 240.0f + dirX * 65.0f);
        SpawnInkDashBrush(r.CenterX(), r.CenterY(), dirX * 200.0f + dirY * 75.0f, dirY * 200.0f - dirX * 75.0f);
        triggerHeavyHitFeel(r.CenterX(), r.CenterY());
        m_audio.PlaySoundEffect("ink_break", 0.84f);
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
            if (!m_hero.onGround && dirY > 0.35f) {
                m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.96f);
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.forcedJumpTimer = 0.0f;
                m_hero.didDoubleJump = false;
                m_hero.saltoRemaining = 0.0f;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_ink.dashTimer = 0.0f;
                m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.18f);
                TriggerSquash(0.80f, 1.22f);
            }
            spawnSlashSparks(r.CenterX(), r.CenterY(), 8, true);
            SpawnInkDeathBloom(r.CenterX(), r.CenterY());
            SpawnInkDashBrush(r.CenterX(), r.CenterY(), dirX * 260.0f - dirY * 65.0f, dirY * 260.0f + dirX * 65.0f);
            SpawnInkDashBrush(r.CenterX(), r.CenterY(), dirX * 220.0f + dirY * 75.0f, dirY * 220.0f - dirX * 75.0f);
            triggerHeavyHitFeel(r.CenterX(), r.CenterY());
            m_audio.PlaySoundEffect("ink_break", 0.78f);
            m_audio.PlaySoundEffect("ink_clash", 0.55f);
        } else if (r.mech == MechType::Balloon) {
            markHit(r.uid);
            r.active = false;
            r.visible = false;
            r.respawnTimer = 2.0f;
            m_deltaBalloons++;
            m_ink.dashTimer = 0.0f;
            m_hero.vy = heroJumpVel * 0.96f;
            m_hero.jumpHoldTimer = -1.0f;
            m_hero.forcedJumpTimer = 0.0f;
            m_hero.onGround = false;
            m_hero.onGroundSubsteps = 0;
            m_hero.didDoubleJump = false;
            m_hero.saltoRemaining = 0.0f;
            m_hero.jumpsRemaining = GetMaxAirJumps();
            m_ink.dashCharges = 1;
            m_ink.dashCooldown = 0.0f;
            m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.18f);
            TriggerSquash(0.78f, 1.24f);
            SpawnInkJumpSplash(r.CenterX(), r.CenterY(), (dirX >= 0.0f) ? 1.0f : -1.0f);
            triggerPropPogoFeel(r.CenterX(), r.CenterY(), true);
            m_audio.PlaySoundEffect("ink_lantern", 0.90f);
        } else if (r.kind == RectKind::Collectible) {
            markHit(r.uid);
            r.collected = true;
            m_collected++;
            m_hero.mushroomHappyTimer = 0.75f;
            spawnSlashSparks(r.CenterX(), r.CenterY(), 5, true);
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
        spawnSlashSparks(r.CenterX(), r.CenterY(), 8, true);
        SpawnInkBurstFx(r.CenterX(), r.CenterY(), 54.0f, { 1.0f, 0.36f, 0.22f, 1.0f });
        SpawnInkDeathBloom(r.CenterX(), r.CenterY());
        triggerHeavyHitFeel(r.CenterX(), r.CenterY());
        m_audio.PlaySoundEffect("ink_break", 0.82f);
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
                applyPogoBounce(0.96f, 0.18f, false);
                m_ink.combatHeat = std::min(1.0f, std::max(m_ink.combatHeat + 0.26f, 0.40f));
                spawnSlashSparks(r.centerX, r.centerY - r.hazardRadius * 0.65f, 8, true);
                SpawnInkBurstFx(r.centerX, r.centerY, 38.0f, { 0.14f, 0.98f, 1.0f, 0.95f });
                triggerPropPogoFeel(r.centerX, r.centerY, true);
                m_audio.PlaySoundEffect("ink_pogo_metal", 0.90f);
            } else {
                spawnSlashSparks(r.centerX, r.centerY, 5, true);
                triggerPropPogoFeel(r.centerX, r.centerY, false);
                m_audio.PlaySoundEffect("ink_pogo_metal", 0.58f);
            }
        } else if (r.typeId == InkTid::kArmoredPogoDrone) {
            if (!circleHitsBox(r.x1 - 3.0f, r.y1 - 4.0f, r.x2 + 3.0f, r.y2 + 2.0f)) continue;
            markHit(r.uid);
            if (dirY > 0.20f && hcy <= r.centerY + 8.0f) {
                const float bMul = (r.param1 > 0.2f) ? r.param1 : 1.0f;
                applyPogoBounce(std::max(0.96f, 0.98f * bMul), 0.18f, false);
                m_ink.combatHeat = std::min(1.0f, std::max(m_ink.combatHeat + 0.26f, 0.40f));
                r.mechTimer = 0.18f;
                spawnSlashSparks(r.centerX, r.y1, 8, true);
                SpawnInkBurstFx(r.centerX, r.y1 + 2.0f, 40.0f, { 0.12f, 0.98f, 1.0f, 1.0f });
                triggerPropPogoFeel(r.centerX, r.y1 + 2.0f, true);
                m_audio.PlaySoundEffect("ink_pogo_metal", 0.92f);
            } else {
                spawnSlashSparks(r.centerX, r.centerY, 5, false);
                triggerPropPogoFeel(r.centerX, r.centerY, false);
                m_audio.PlaySoundEffect("ink_pogo_metal", 0.60f);
            }
        } else if (r.typeId == InkTid::kPogoNode) {
            if (!circleHitsBox(r.x1 - 3.0f, r.y1 - 3.0f, r.x2 + 3.0f, r.y2 + 3.0f)) continue;
            markHit(r.uid);
            r.active = false;
            r.visible = true;
            r.respawnTimer = (r.param1 > 0.2f) ? r.param1 : 2.5f;
            const float bMul = (r.param2 > 0.2f) ? r.param2 : 0.96f;
            applyPogoBounce(bMul, 0.18f, true);
            m_ink.combatHeat = std::min(1.0f, std::max(m_ink.combatHeat + 0.26f, 0.40f));
            spawnSlashSparks(r.centerX, r.centerY, 7, true);
            SpawnInkBurstFx(r.centerX, r.centerY, 42.0f, { 0.18f, 0.98f, 0.36f, 1.0f });
            triggerPropPogoFeel(r.centerX, r.centerY, true);
            m_audio.PlaySoundEffect("ink_pogo_metal", 0.88f);
            m_audio.PlaySoundEffect("ink_lantern", 0.45f);
        } else if (r.typeId == InkTid::kFlipPlatform && r.mechOn) {
            if (!circleHitsBox(r.x1 - 4.0f, r.y1 - 8.0f, r.x2 + 4.0f, r.y2 + 2.0f)) continue;
            markHit(r.uid);
            if (dirY > 0.18f || (!m_hero.onGround && hcy <= r.centerY + 8.0f)) {
                applyPogoBounce(0.96f, 0.18f, true);
                m_ink.combatHeat = std::min(1.0f, std::max(m_ink.combatHeat + 0.24f, 0.36f));
                spawnSlashSparks(r.centerX, r.y1, 8, true);
                SpawnInkBurstFx(r.centerX, r.y1, 38.0f, { 0.86f, 0.36f, 1.0f, 0.96f });
                triggerPropPogoFeel(r.centerX, r.y1, true);
                m_audio.PlaySoundEffect("ink_pogo_metal", 0.84f);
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
            spawnSlashSparks(r.centerX, r.centerY, 6, true);
            SpawnInkBurstFx(r.centerX, r.centerY, 40.0f, { 0.18f, 0.98f, 0.36f, 1.0f });
            triggerPropPogoFeel(r.centerX, r.centerY, dirY > 0.35f);
            m_audio.PlaySoundEffect("ink_lantern", 0.78f);
            m_audio.PlaySoundEffect("ink_parry", 0.48f);
        } else if (r.typeId == InkTid::kParryTarget) {
            if (!circleHitsBox(r.x1 - 3.0f, r.y1 - 3.0f, r.x2 + 3.0f, r.y2 + 3.0f)) continue;
            markHit(r.uid);
            spawnSlashSparks(r.centerX, r.centerY, 5, false);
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
            spawnSlashSparks(r.centerX, r.centerY, 7, true);
            SpawnInkBurstFx(r.centerX, r.centerY, 44.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
            triggerPropPogoFeel(r.centerX, r.centerY, dirY > 0.35f);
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
            triggerPropPogoFeel(r.centerX, r.centerY, dirY > 0.35f);
            m_audio.PlaySoundEffect("ink_prism_split", 0.80f);
        } else if (r.typeId == InkTid::kPushBlock) {
            if (!circleHitsBox(r.x1 - 5.0f, r.y1 - 5.0f, r.x2 + 5.0f, r.y2 + 5.0f)) continue;
            markHit(r.uid);
            bool didPogo = false;
            if (dirY < -0.55f) {
                r.vy = -165.0f;
            } else if (dirY > 0.35f && !m_hero.onGround && hcy <= r.centerY + 6.0f) {
                applyPogoBounce(0.96f, 0.18f, true);
                didPogo = true;
            } else {
                const float pushSign = (std::fabs(dirX) >= 0.15f) ? ((dirX >= 0.0f) ? 1.0f : -1.0f)
                                                                  : ((r.centerX >= hcx) ? 1.0f : -1.0f);
                r.vx = pushSign * 265.0f;
            }
            spawnSlashSparks(r.centerX, r.centerY, 7, true);
            SpawnInkBurstFx(r.centerX, r.centerY, 38.0f, { 0.94f, 0.82f, 0.42f, 0.92f });
            triggerPropPogoFeel(r.centerX, r.centerY, didPogo);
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
            if (m_vfxEnabled || m_ink.active) TriggerShockwave(r.centerX, r.centerY, 0.38f, 0.28f, phCol);
            triggerPropPogoFeel(r.centerX, r.centerY, dirY > 0.35f);
            m_audio.PlaySoundEffect("ink_parry", 0.92f);
        } else if (r.typeId == InkTid::kSplitPrism && r.mechTimer <= 0.0f) {
            if (!circleHitsBox(r.x1 - 5.0f, r.y1 - 5.0f, r.x2 + 5.0f, r.y2 + 5.0f)) continue;
            markHit(r.uid);
            const int nextMode = (((int)std::round(r.param1)) + 1) & 3;
            r.param1 = (float)nextMode;
            r.mechTimer = 0.22f;
            spawnSlashSparks(r.centerX, r.centerY, 8, true);
            SpawnInkBurstFx(r.centerX, r.centerY, 48.0f, { 1.0f, 0.86f, 0.32f, 1.0f });
            triggerPropPogoFeel(r.centerX, r.centerY, dirY > 0.35f);
            m_audio.PlaySoundEffect("ink_prism_split", 0.95f);
        } else if (r.typeId == InkTid::kResonanceBell && r.mechTimer <= 0.12f) {
            if (!circleHitsBox(r.x1 - 6.0f, r.y1 - 6.0f, r.x2 + 6.0f, r.y2 + 6.0f)) continue;
            markHit(r.uid);
            if (!m_hero.onGround) {
                applyPogoBounce(0.96f, 0.18f, true);
            } else {
                m_ink.dashCharges = 1;
                m_ink.dashCooldown = 0.0f;
            }
            TriggerResonanceBellRing(r);
            spawnSlashSparks(r.centerX, r.centerY, 10, true);
            triggerPropPogoFeel(r.centerX, r.centerY, !m_hero.onGround || dirY > 0.35f);
            m_audio.PlaySoundEffectSpatial("ink_bell_resonance", r.centerX, r.centerY, 0.98f);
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
                    r.typeId != InkTid::kMeltChain && r.typeId != InkTid::kWarpPortal &&
                    r.typeId != InkTid::kSplitPrism && r.typeId != InkTid::kResonanceBell) continue;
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
            triggerPerfectParryFeel(p.x, p.y, aimX, aimY);
            SpawnInkDashBrush(p.x, p.y, aimX * 260.0f, aimY * 260.0f);
            if (m_vfxEnabled || m_ink.active) {
                TriggerShockwave(p.x, p.y, 0.28f, 0.22f, { 1.0f, 0.88f, 0.36f, 1.0f });
            }
            SpawnInkBurstFx(p.x, p.y, 46.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
            m_audio.PlaySoundEffectSpatial("ink_parry_perfect", p.x, p.y, 0.98f);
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
                float tx = b.targetX;
                float ty = b.targetY - 23.0f;
                if (b.state != InkBossState::WarpTelegraph) {
                    float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, hitCY = 0.0f;
                    GetInkBossHitbox(b, bx1, by1, bx2, by2, hitCY);
                    tx = (bx1 + bx2) * 0.5f;
                    ty = hitCY;
                }
                const float dx = tx - bl.x, dy = ty - bl.y;
                const float d = std::max(1.0f, std::hypot(dx, dy));
                bl.reflected = true;
                bl.vx = (dx / d) * 460.0f;
                bl.vy = (dy / d) * 460.0f;
                bl.timer = 2.0f;
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                if (!m_hero.onGround && dirY > 0.35f) {
                    m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.96f);
                    m_hero.jumpHoldTimer = -1.0f;
                    m_hero.didDoubleJump = false;
                    m_hero.jumpsRemaining = GetMaxAirJumps();
                    m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.18f);
                }
                triggerPerfectParryFeel(bl.x, bl.y, dx / d, dy / d);
                SpawnInkBurstFx(bl.x, bl.y, 48.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                m_audio.PlaySoundEffectSpatial("ink_parry_perfect", bl.x, bl.y, 0.98f);
            } else if (bl.kind == 2) {
                m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.96f);
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.didDoubleJump = false;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.24f);
                spawnSlashSparks(bl.x, bl.y, 7, true);
                triggerPropPogoFeel(bl.x, bl.y, true);
                SpawnInkBurstFx(bl.x, bl.y, 40.0f, { 0.88f, 0.48f, 1.0f, 1.0f });
                m_audio.PlaySoundEffectSpatial("ink_pogo_metal", bl.x, bl.y, 0.90f);
            } else if (bl.kind == 3) {
                const float reflDir = (b.x >= bl.x) ? 1.0f : -1.0f;
                bl.reflected = true;
                bl.vx = reflDir * std::max(360.0f, std::fabs(bl.vx) * 1.15f);
                bl.timer = 2.6f;
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.22f);
                triggerPerfectParryFeel(bl.x, bl.y - 22.0f, reflDir, 0.0f);
                SpawnInkBurstFx(bl.x, bl.y - 22.0f, 64.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                m_audio.PlaySoundEffectSpatial("ink_parry_perfect", bl.x, bl.y - 22.0f, 1.0f);
            } else if (bl.kind == 5) {
                const float reflDir = (b.x >= bl.x) ? 1.0f : -1.0f;
                bl.reflected = true;
                bl.vx = reflDir * 420.0f;
                bl.timer = 2.4f;
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.20f);
                triggerPerfectParryFeel(bl.x, bl.y, reflDir, 0.0f);
                SpawnInkBurstFx(bl.x, bl.y, 50.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                m_audio.PlaySoundEffectSpatial("ink_parry_perfect", bl.x, bl.y, 0.98f);
            } else if (bl.kind == 0 && b.bossType == 7) {
                // Boss #8 Opera Bells: Jade Chime Bell shatters + fires homing counter bolt; landed Bronze Bell acts as reusable pogo stone!
                if (alreadyHit(-800 - bi)) continue;
                markHit(-800 - bi);
                if (bl.radius > 10.0f) {
                    const float px = bl.x, py = bl.y;
                    bl.active = false;
                    m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.96f);
                    m_hero.jumpHoldTimer = -1.0f;
                    m_hero.didDoubleJump = false;
                    m_hero.jumpsRemaining = GetMaxAirJumps();
                    m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                    m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.24f);
                    const float dx = b.x - px;
                    const float dy = b.y - py;
                    const float d = std::max(1.0f, std::hypot(dx, dy));
                    if (m_projectiles.size() < 128) {
                        Projectile proj;
                        proj.speed = 380.0f; proj.turnRate = 0.0f; proj.life = 2.6f; proj.radius = 8.0f;
                        proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                        proj.reflected = true; proj.sprite = "ink_orb";
                        proj.x = px; proj.y = py; proj.prevX = px; proj.prevY = py;
                        proj.vx = (dx / d) * proj.speed; proj.vy = (dy / d) * proj.speed;
                        m_projectiles.push_back(proj);
                    }
                    triggerPerfectParryFeel(px, py, dx / d, dy / d);
                    SpawnInkBurstFx(px, py, 60.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                    m_audio.PlaySoundEffectSpatial("ink_parry_perfect", px, py, 1.0f);
                    m_audio.PlaySoundEffectSpatial("ink_bell_resonance", px, py, 0.68f);
                } else if (bl.rallyCount == 1) {
                    m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.96f);
                    m_hero.jumpHoldTimer = -1.0f;
                    m_hero.didDoubleJump = false;
                    m_hero.jumpsRemaining = GetMaxAirJumps();
                    m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                    m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.20f);
                    spawnSlashSparks(bl.x, bl.y - 8.0f, 7, true);
                    triggerPropPogoFeel(bl.x, bl.y - 8.0f, true);
                    SpawnInkBurstFx(bl.x, bl.y - 8.0f, 44.0f, { 0.98f, 0.80f, 0.24f, 1.0f });
                    m_audio.PlaySoundEffectSpatial("ink_bell_resonance", bl.x, bl.y, 0.78f);
                    m_audio.PlaySoundEffectSpatial("ink_pogo_metal", bl.x, bl.y, 0.72f);
                }
            } else if (bl.kind == 6 || bl.kind == 8) {
                // Cuphead-style Parry! Shatter parryable Playing Card / Opera Mask -> pogo + homing golden-cyan bolt at Boss!
                const float px = bl.x;
                const float py = (bl.kind == 6) ? (bl.y - 26.0f) : bl.y;
                bl.active = false;
                m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.96f);
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.didDoubleJump = false;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.26f);
                const float dx = b.x - px;
                const float dy = b.y - py;
                const float d = std::max(1.0f, std::hypot(dx, dy));
                if (m_projectiles.size() < 128) {
                    Projectile proj;
                    proj.speed = (bl.kind == 8) ? 380.0f : 360.0f;
                    proj.turnRate = 0.0f; proj.life = 2.6f; proj.radius = 8.0f;
                    proj.splashRadius = 0.0f; proj.isRocket = false; proj.isBonusRocket = false;
                    proj.reflected = true; proj.sprite = "ink_orb";
                    proj.x = px; proj.y = py; proj.prevX = px; proj.prevY = py;
                    proj.vx = (dx / d) * proj.speed; proj.vy = (dy / d) * proj.speed;
                    m_projectiles.push_back(proj);
                }
                triggerPerfectParryFeel(px, py, dx / d, dy / d);
                SpawnInkBurstFx(px, py, 60.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                m_audio.PlaySoundEffectSpatial("ink_parry_perfect", px, py, 1.0f);
            } else if (bl.kind == 10) {
                // Lotus Seed: allow parry once descending (or late launch arc); reflect the seed itself directly at Boss!
                if (!bl.falling && bl.timer >= bl.maxTimer * 0.4f) continue;
                const float px = bl.x, py = bl.y;
                const bool isCyan = (bl.rallyCount == 1);
                m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.96f);
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.didDoubleJump = false;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.24f);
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
                    triggerPerfectParryFeel(px, py, dx / d, dy / d);
                    SpawnInkBurstFx(px, py, 56.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                    m_audio.PlaySoundEffectSpatial("ink_parry_perfect", px, py, 1.0f);
                } else {
                    bl.active = false;
                    spawnSlashSparks(px, py, 7, true);
                    triggerPropPogoFeel(px, py, true);
                    SpawnInkBurstFx(px, py, 46.0f, { 1.0f, 0.18f, 0.48f, 1.0f });
                    m_audio.PlaySoundEffectSpatial("ink_break", px, py, 0.88f);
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
                m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.96f);
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.didDoubleJump = false;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.24f);
                triggerPerfectParryFeel(bl.x, bl.y, dx / d, dy / d);
                SpawnInkBurstFx(bl.x, bl.y, 58.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                m_audio.PlaySoundEffectSpatial("ink_parry_perfect", bl.x, bl.y, 1.0f);
            } else if (bl.kind == 14) {
                // Mecha Flying Fish (pop + high pogo) / Cyber-Shark Fin (reusable metallic pogo!)
                if (alreadyHit(-820 - bi)) continue;
                markHit(-820 - bi);
                const bool isShark = (bl.rallyCount == 1);
                if (!isShark) {
                    SpawnInkBurstFx(bl.x, bl.y, 48.0f, { 0.14f, 0.98f, 1.0f, 1.0f });
                    bl.active = false;
                    triggerPerfectParryFeel(bl.x, bl.y, dirX, dirY);
                } else {
                    spawnSlashSparks(bl.x, bl.y - 10.0f, 7, true);
                    triggerPropPogoFeel(bl.x, bl.y - 10.0f, true);
                    SpawnInkBurstFx(bl.x, bl.y - 10.0f, 42.0f, { 1.0f, 0.92f, 0.42f, 1.0f });
                }
                m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.96f);
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.didDoubleJump = false;
                m_hero.jumpsRemaining = GetMaxAirJumps();
                m_ink.dashCharges = 1; m_ink.dashCooldown = 0.0f;
                m_hero.invulnTimer = std::max(m_hero.invulnTimer, 0.22f);
                if (isShark) {
                    m_audio.PlaySoundEffectSpatial("ink_pogo_metal", bl.x, bl.y, 0.92f);
                } else {
                    m_audio.PlaySoundEffectSpatial("ink_parry_perfect", bl.x, bl.y, 0.94f);
                }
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
                            m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.96f);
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
                            m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.96f);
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
                        m_hero.vy = std::min(m_hero.vy, heroJumpVel * 0.96f);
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
    auto isHazardOverlapAt = [&](float hx1, float hy1, float hx2, float hy2) -> bool {
        for (size_t hi : m_triggerIndices) {
            const auto& hr = m_rects[hi];
            if (!hr.active || hr.collected) continue;
            if (hr.isCircularHazard) {
                if (CircleHitsBox(hr.centerX, hr.centerY, hr.hazardRadius,
                                  hx1 + 1.5f, hy1 + 1.5f, hx2 - 1.5f, hy2 - 1.5f)) {
                    return true;
                }
                continue;
            }
            if (hr.kind == RectKind::Hazard) {
                if ((hr.typeId == 913 || hr.typeId == InkTid::kRetractSpikes) && !hr.mechOn) continue;
                if (hr.mech == MechType::PendulumAxe && m_levelTime < 0.75f) continue;
                if (hr.typeId == 909) {
                    if (Overlaps(hx1 + 1.5f, hy1 + 1.5f, hx2 - 1.5f, hy2 - 1.5f,
                                 hr.x1, hr.y1, hr.x2, hr.y2)) {
                        return true;
                    }
                } else if (HazardAabbHitsHero(hr, hx1, hy1, hx2, hy2)) {
                    return true;
                }
            }
        }
        return false;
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
                SpawnDirectionalInkSparks(r.CenterX(), r.CenterY(), m_ink.dashDir, 0.0f, 7, false);
                SpawnInkDashBrush(r.CenterX(), r.CenterY(), m_ink.dashDir * 240.0f, -60.0f);
                SpawnInkDashBrush(r.CenterX(), r.CenterY(), m_ink.dashDir * 200.0f, 80.0f);
                SpawnInkCleave(r.CenterX(), r.CenterY(), (m_ink.dashDir >= 0.0f) ? 0.0f : kPi, false);
                if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.036f);
                TriggerDirectionalPunch(m_ink.dashDir, 0.0f, 3.8f);
                TriggerShake(2.2f, 0.08f);
                WinPlatform::SetGamepadRumble(0.28f, 0.50f, 0.07f);
                m_audio.PlaySoundEffect("ink_hit_heavy", 0.90f);
                m_audio.PlaySoundEffect("ink_break", 0.82f);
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
    if (m_ink.active && m_ink.dashTimer <= 0.0f && std::fabs(m_ink.recoilVx) > 0.0f) {
        totalVx += m_ink.recoilVx;
    }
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

    const float hqPad = m_ink.active ? 8.0f : 4.0f;
    QuerySolidsInBox(m_hero.x1 - hqPad, m_hero.y1 - hqPad, m_hero.x2 + hqPad, m_hero.y2 + hqPad, m_solidQueryBuf);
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
                // Celeste-style Horizontal Dash Ledge-Lip Nudge (Cyber-Ink ONLY!)
                if (m_ink.active && m_ink.dashTimer > 0.0f && (dUp <= 5.0f || dDown <= 5.0f)) {
                    auto isShiftedYClear = [&](float ny1, float ny2) -> bool {
                        for (size_t j : m_solidQueryBuf) {
                            const auto& s = m_rects[j];
                            if (!isSolidRect(s)) continue;
                            if (Overlaps(m_hero.x1 + 0.25f, ny1 + 0.25f, m_hero.x2 - 0.25f, ny2 - 0.25f,
                                         s.x1, s.y1, s.x2, s.y2)) {
                                return false;
                            }
                        }
                        return !isHazardOverlapAt(m_hero.x1, ny1, m_hero.x2, ny2);
                    };
                    bool nudged = false;
                    if (dUp <= 5.0f && dUp <= dDown) {
                        const float shift = dUp + 0.5f;
                        if (isShiftedYClear(m_hero.y1 - shift, m_hero.y2 - shift)) {
                            m_hero.y1 -= shift;
                            m_hero.y2 -= shift;
                            nudged = true;
                        }
                    }
                    if (!nudged && dDown <= 5.0f) {
                        const float shift = dDown + 0.5f;
                        if (isShiftedYClear(m_hero.y1 + shift, m_hero.y2 + shift)) {
                            m_hero.y1 += shift;
                            m_hero.y2 += shift;
                            nudged = true;
                        }
                    }
                    if (!nudged && dUp <= 5.0f) {
                        const float shift = dUp + 0.5f;
                        if (isShiftedYClear(m_hero.y1 - shift, m_hero.y2 - shift)) {
                            m_hero.y1 -= shift;
                            m_hero.y2 -= shift;
                            nudged = true;
                        }
                    }
                    if (nudged) continue;
                }
                if (r.mech == MechType::BreakBrick) r.brickBreaking = true;
                if (r.kind == RectKind::CrumbleBlock) r.fallenTouchFrames = 2;
                triggerCrumbleWall(r);
                if (totalVx > 0.0f && dLeft <= dRight + 2.0f) {
                    m_hero.x2 = r.x1;
                    m_hero.x1 = m_hero.x2 - hw;
                    m_hero.vx = 0.0f;
                    m_hero.wallJumpVx = 0.0f;
                    m_hero.dashVx = 0.0f;
                    if (m_ink.active) {
                        m_ink.recoilVx = 0.0f;
                        if (m_ink.dashTimer > 0.0f) m_ink.dashTimer = 0.0f;
                    }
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
                    if (m_ink.active) {
                        m_ink.recoilVx = 0.0f;
                        if (m_ink.dashTimer > 0.0f) m_ink.dashTimer = 0.0f;
                    }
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

    bool inkLandPlayed = false;
    bool inkCeilLandPlayed = false;
    const float vqPad = m_ink.active ? 8.0f : 4.0f;
    QuerySolidsInBox(m_hero.x1 - vqPad, m_hero.y1 - vqPad, m_hero.x2 + vqPad, m_hero.y2 + vqPad, m_solidQueryBuf);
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
            // Celeste-style Upward Ceiling Corner Nudge (Cyber-Ink ONLY!)
            if (m_ink.active && !resolveTop && moveVy < -20.0f && (dLeft <= 5.5f || dRight <= 5.5f)) {
                auto isShiftedXClear = [&](float nx1, float nx2) -> bool {
                    for (size_t j : m_solidQueryBuf) {
                        const auto& s = m_rects[j];
                        if (!isSolidRect(s)) continue;
                        if (Overlaps(nx1 + 0.25f, m_hero.y1 + 0.25f, nx2 - 0.25f, m_hero.y2 - 0.25f,
                                     s.x1, s.y1, s.x2, s.y2)) {
                            return false;
                        }
                    }
                    return !isHazardOverlapAt(nx1, m_hero.y1, nx2, m_hero.y2);
                };
                bool nudged = false;
                if (dLeft <= 5.5f && dLeft <= dRight) {
                    const float shift = dLeft + 0.5f;
                    if (isShiftedXClear(m_hero.x1 - shift, m_hero.x2 - shift)) {
                        m_hero.x1 -= shift;
                        m_hero.x2 -= shift;
                        nudged = true;
                    }
                }
                if (!nudged && dRight <= 5.5f) {
                    const float shift = dRight + 0.5f;
                    if (isShiftedXClear(m_hero.x1 + shift, m_hero.x2 + shift)) {
                        m_hero.x1 += shift;
                        m_hero.x2 += shift;
                        nudged = true;
                    }
                }
                if (!nudged && dLeft <= 5.5f) {
                    const float shift = dLeft + 0.5f;
                    if (isShiftedXClear(m_hero.x1 - shift, m_hero.x2 - shift)) {
                        m_hero.x1 -= shift;
                        m_hero.x2 -= shift;
                        nudged = true;
                    }
                }
                if (nudged) continue;
            }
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
                    if (m_ink.active) {
                        const InkSurfaceKind surf = PickInkSurfaceKind(&r, m_hero.inWater, m_ink.mood);
                        m_ink.surfaceKind = (int)surf;
                        if (!inkLandPlayed) {
                            inkLandPlayed = true;
                            const float impactVy = std::max(0.0f, moveVy);
                            const float vyNorm = std::max(0.0f, std::min(1.0f, (impactVy - 35.0f) / 480.0f));
                            const float landGain = 0.32f + 0.56f * vyNorm;
                            m_audio.PlaySoundEffect(InkLandSfxForSurface(surf), landGain);
                        }
                    } else {
                        m_audio.PlaySoundVariant(kLandSfx, 3);
                    }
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
                    if (m_ink.active) {
                        const InkSurfaceKind surf = PickInkSurfaceKind(&r, m_hero.inWater, m_ink.mood);
                        m_ink.surfaceKind = (int)surf;
                        if (!inkCeilLandPlayed) {
                            inkCeilLandPlayed = true;
                            const float impactVy = std::fabs(moveVy);
                            const float vyNorm = std::max(0.0f, std::min(1.0f, (impactVy - 35.0f) / 480.0f));
                            const float landGain = 0.30f + 0.48f * vyNorm;
                            m_audio.PlaySoundEffect(InkLandSfxForSurface(surf), landGain);
                        }
                    } else {
                        m_audio.PlaySoundVariant(kLandSfx, 3);
                    }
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

