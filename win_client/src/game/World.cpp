#include "game/World.h"
#include "engine/TypeMap.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace {
    constexpr float kFixedDt = 1.0f / 60.0f;
    constexpr float kGravity = 1600.0f;            // SetupSprites tid=199 (0x00050c12..0x00050c18): hero gravity = 1600.0!
    constexpr float kWallSlideVy = 40.0f;          // gameRect::ProcessCharacter (0x0005bcdc)
    constexpr float kWaterGravityMul = 0.4f;       // gameRect::Process (0x0005c526): water timer [0x154] -> g * 0.4
    constexpr float kWaterMaxVy = 150.0f;          // gameRect::Process (0x0005c59e): water max fall = 150
    constexpr float kSandGravityMul = 2.0f;        // gameRect::Process (0x0005c53e): sand timer [0x164] -> g * 2.0
    constexpr float kSandSinkVy = 130.0f;          // gameRect::Process (0x0005c546): quicksand sink = +130 px/s
    constexpr float kMaxVy = 600.0f;               // gameRect::Process (0x0005c570)
    constexpr float kJumpVel = -300.0f;            // gameRect::Process (0x0005c7a2)
    constexpr float kJumpHoldDuration = 0.20f;     // gameRect::Jump (0x0005755e)
    constexpr float kMaxRunSpeed = 350.0f;         // ProcessKeyboardControls (0x00086a72)
    constexpr float kRunAccel = 1000.0f;           // gameRect::Process (0x0005c5f0)
    constexpr float kWallJumpBase = 800.0f;        // gameRect::Jump (0x000575a6)
    constexpr float kCameraZoom = 0.7f;            // DrawQuestMode GlScale(0.7, 0.7)
    constexpr float kJumpBufferTime = 0.10f;
    constexpr float kRadToDeg = 57.2957795f;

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
        constexpr float kPi = 3.14159265f;
        while (a > kPi) a -= 2.0f * kPi;
        while (a < -kPi) a += 2.0f * kPi;
        return a;
    }

    float RandRange(float lo, float hi) {
        return lo + (hi - lo) * ((float)std::rand() / (float)RAND_MAX);
    }

    void ComputeAimDir(const GameRect& r, float& dx, float& dy) {
        if (std::fabs(r.aimAngle) > 0.01f) {
            dx = std::cos(r.aimAngle);
            dy = std::sin(r.aimAngle);
            return;
        }
        if (r.rotated90) {
            dx = 0.0f;
            dy = r.flipY ? 1.0f : -1.0f;
        } else {
            dx = r.flipX ? -1.0f : 1.0f;
            dy = 0.0f;
        }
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
    m_atlases.LoadAtlas("secret_items");

    m_font.Load(assetsRoot, "2x_font_map_help");
    m_audio.Init(assetsRoot);
    if (const Texture* t = m_atlases.LoadStandalone("images/background_w2_960x640_03.jpg")) m_bgTex = *t;
    return true;
}

void World::Shutdown() {
    m_audio.Shutdown();
    m_font.Unload();
    m_atlases.Clear();
}

int World::ComputeEarnedStars() const {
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

void World::ApplyInitialTrackPositions() {
    // 1. Place orbiting rects at exact t=0 orbit angle (0x00054518..0x000547b0)
    for (auto& r : m_rects) {
        if (r.parentIdx >= 0) continue;
        if (r.orbitSpeed > 0.001f && std::fabs(r.orbitRadius) > 0.5f) {
            float ang = r.orbitPhase;
            r.SetRawPos1(r.baseX1 + std::sin(ang) * r.orbitRadius,
                         r.baseY1 + std::cos(ang) * r.orbitRadius);
            r.prevX1 = r.x1;
            r.prevY1 = r.y1;
            r.renderPrevX1 = r.x1;
            r.renderPrevY1 = r.y1;
        }
    }
    // 2. Sync parent-attached children (4 passes for chains up to 3+ deep, e.g. World 3 lvl 107)
    for (int pass = 0; pass < 4; ++pass) {
        for (auto& r : m_rects) {
            if (r.parentIdx >= 0 && r.parentIdx < (int)m_rects.size()) {
                const GameRect& p = m_rects[(size_t)r.parentIdx];
                r.SetRawPos1(p.rawX1 + r.parentOffsetX, p.rawY1 + r.parentOffsetY);
                r.prevX1 = r.x1;
                r.prevY1 = r.y1;
                r.renderPrevX1 = r.x1;
                r.renderPrevY1 = r.y1;
            }
        }
    }
}

bool World::LoadLevel(int levelIndex) {
    LevelFileData data;
    if (!LevelLoader::LoadLevel(m_assetsRoot, levelIndex, data) || data.rects.empty()) {
        return false;
    }

    m_levelIndex = levelIndex;
    m_isMiniGame = (levelIndex == 20);
    m_miniGameMaxX = 0.0f;
    m_miniGameBannerY = -50.0f;
    m_miniGameVictoryBlend = 0.0f;
    m_miniGameVictory = false;
    m_miniGameAngle = 0.0f;
    WorldId worldId = GetWorldIdForLevel(levelIndex);

    int32_t bgId = 10;
    int32_t spawnX = 5000;
    int32_t spawnY = 5000;
    std::memcpy(&bgId, data.footer + 36, sizeof(int32_t));
    std::memcpy(&spawnX, data.footer + 56, sizeof(int32_t));
    std::memcpy(&spawnY, data.footer + 60, sizeof(int32_t));
    if (spawnX == 0) spawnX = 5000;
    if (spawnY == 0) spawnY = 5000;

    // Parse official star time thresholds from footer[160..172]
    float t0 = 0, t1 = 0, t2 = 0, t3 = 0;
    std::memcpy(&t0, data.footer + 160, sizeof(float));
    std::memcpy(&t1, data.footer + 164, sizeof(float));
    std::memcpy(&t2, data.footer + 168, sizeof(float));
    std::memcpy(&t3, data.footer + 172, sizeof(float));
    m_starTime3 = (t1 > 1.0f && t1 < 600.0f) ? t1 : ((t0 > 1.0f && t0 < 600.0f) ? t0 * 1.3f : 15.0f);
    m_starTime2 = (t2 > m_starTime3 && t2 < 600.0f) ? t2 : (m_starTime3 * 1.5f);
    m_starTime1 = (t3 > m_starTime2 && t3 < 600.0f) ? t3 : (m_starTime2 * 1.5f);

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
    m_worldBottom = 0.0f;
    m_totalCollectibles = 0;

    for (size_t i = 0; i < data.rects.size(); ++i) {
        GameRect r;
        r.InitFromRaw(data.rects[i], (int)worldId, m_atlases);
        if (r.y2 > m_worldBottom) m_worldBottom = r.y2;
        if (r.kind == RectKind::Collectible) m_totalCollectibles++;
        m_rects.push_back(r);
    }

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
    }

    if (m_isMiniGame) {
        ApplyMiniGameOverrides();
        GameRect floorRect;
        floorRect.x1 = 4800.0f;
        floorRect.y1 = 5040.0f;
        floorRect.x2 = std::max(17000.0f, m_miniGameMaxX + 600.0f);
        floorRect.y2 = 5080.0f;
        floorRect.spawnX1 = floorRect.x1;
        floorRect.spawnY1 = floorRect.y1;
        floorRect.spawnX2 = floorRect.x2;
        floorRect.spawnY2 = floorRect.y2;
        floorRect.centerX = (floorRect.x1 + floorRect.x2) * 0.5f;
        floorRect.centerY = (floorRect.y1 + floorRect.y2) * 0.5f;
        floorRect.kind = RectKind::Solid;
        floorRect.isSolid = true;
        floorRect.origSolid = true;
        floorRect.active = true;
        m_rects.push_back(floorRect);
    }

    // Exact RespawnCharacter (0x00057c08) + SetupSprites tid=199 (0x00050c1e):
    // top-left at (spawnX, spawnY), exact hero hitbox 13 x 23
    m_hero = GameRect{};
    m_hero.x1 = (float)spawnX;
    m_hero.y1 = (float)spawnY;
    m_hero.x2 = m_hero.x1 + 13.0f;
    m_hero.y2 = m_hero.y1 + 23.0f;
    m_hero.isMini = false;
    m_hero.inBubbleRectIdx = -1;
    m_hero.inCannonRectIdx = -1;
    m_hero.inUfoRectIdx = -1;
    m_hero.iceFrames = -10;

    auto hitsAnyHazard = [&](float hx1, float hy1, float hx2, float hy2) {
        for (const auto& hz : m_rects) {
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

    // Safely depenetrate along minimum safe overlap axis if spawn slightly overlaps a static block
    for (int iter = 0; iter < 4; ++iter) {
        bool moved = false;
        for (const auto& r : m_rects) {
            if (!r.active || !r.isSolid) continue;
            if (r.kind == RectKind::Hazard || r.kind == RectKind::Collectible ||
                r.kind == RectKind::SecretItem || r.kind == RectKind::ExitDoor || r.kind == RectKind::Portal) continue;
            if (Overlaps(m_hero.x1 + 0.5f, m_hero.y1 + 0.5f, m_hero.x2 - 0.5f, m_hero.y2 - 0.5f,
                         r.x1, r.y1, r.x2, r.y2)) {
                struct Cand { float nx1, ny1, dist; bool safe; };
                Cand cands[4] = {
                    { m_hero.x1, r.y2,        r.y2 - m_hero.y1, false },
                    { m_hero.x1, r.y1 - 23.0f, m_hero.y2 - r.y1, false },
                    { r.x2,      m_hero.y1,   r.x2 - m_hero.x1, false },
                    { r.x1 - 13.0f, m_hero.y1, m_hero.x2 - r.x1, false }
                };
                int bestIdx = -1;
                for (int k = 0; k < 4; ++k) {
                    cands[k].safe = !hitsAnyHazard(cands[k].nx1, cands[k].ny1, cands[k].nx1 + 13.0f, cands[k].ny1 + 23.0f);
                    if (bestIdx < 0) { bestIdx = k; continue; }
                    if (cands[k].safe != cands[bestIdx].safe) {
                        if (cands[k].safe) bestIdx = k;
                    } else if (cands[k].dist < cands[bestIdx].dist) {
                        bestIdx = k;
                    }
                }
                m_hero.x1 = cands[bestIdx].nx1;
                m_hero.y1 = cands[bestIdx].ny1;
                m_hero.x2 = m_hero.x1 + 13.0f;
                m_hero.y2 = m_hero.y1 + 23.0f;
                moved = true;
            }
        }
        if (!moved) break;
    }

    m_hero.spawnX1 = m_hero.x1;
    m_hero.spawnY1 = m_hero.y1;
    m_hero.spawnX2 = m_hero.x2;
    m_hero.spawnY2 = m_hero.y2;
    m_heroPrevX1 = m_hero.x1;
    m_heroPrevY1 = m_hero.y1;
    m_hero.kind = RectKind::PlayerSpawn;
    m_hero.jumpsRemaining = 1;

    float viewW = 480.0f / kCameraZoom;
    float viewH = 320.0f / kCameraZoom;
    m_camX = m_hero.CenterX() - viewW * 0.5f;
    m_camY = m_hero.CenterY() - viewH * 0.5f;
    m_levelTime = 0.0f;
    m_deaths = 0;
    m_collected = 0;
    m_levelComplete = false;
    m_completeTimer = 0.0f;
    m_portalCooldown = 0.0f;
    m_physAccum = 0.0f;
    m_renderAlpha = 1.0f;
    m_queuedJumpPress = false;
    m_standingRectIdx = -1;
    m_ceilingRectIdx = -1;
    m_wallRectIdx = -1;
    m_switchActivated = false;
    m_prevInUfoBeam = false;
    m_pendingSecretIdx = -1;
    m_secretToastTimer = 0.0f;
    m_secretToastSprite.clear();
    return true;
}

bool World::LoadNextValidLevel(int dir) {
    int cur = m_levelIndex + dir;
    for (int tries = 0; tries < 220; ++tries) {
        if (cur < 0) cur = 209;
        if (cur > 209) cur = 0;
        if (LoadLevel(cur)) return true;
        cur += dir;
    }
    return false;
}

void World::ApplyMiniGameOverrides() {
    for (auto& r : m_rects) {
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
    m_hero.x1 = m_hero.spawnX1;
    m_hero.y1 = m_hero.spawnY1;
    m_hero.x2 = m_hero.spawnX2;
    m_hero.y2 = m_hero.spawnY2;
    m_heroPrevX1 = m_hero.x1;
    m_heroPrevY1 = m_hero.y1;
    m_queuedJumpPress = false;
    m_renderAlpha = 1.0f;
    m_hero.vx = 0.0f;
    m_hero.vy = 0.0f;
    m_hero.inputVx = 0.0f;
    m_hero.wallJumpVx = 0.0f;
    m_hero.jumpHoldTimer = 0.0f;
    m_hero.didDoubleJump = false;
    m_hero.dead = false;
    m_hero.deadTimer = 0.0f;
    m_hero.landAnimTimer = 0.0f;
    m_hero.wallHitTimer = 0.0f;
    m_hero.onGround = false;
    m_hero.onGroundFrames = 0;
    m_hero.onCeiling = false;
    m_hero.onCeilingFrames = 0;
    m_hero.surfaceYDir = 1;
    m_hero.onWallFrames = 0;
    m_hero.jumpsRemaining = 1;
    m_hero.inWater = false;
    m_hero.inSand = false;
    m_hero.isMini = false;
    m_hero.inBubbleRectIdx = -1;
    m_hero.inCannonRectIdx = -1;
    m_hero.inUfoRectIdx = -1;
    m_hero.iceFrames = -10;

    for (auto& r : m_rects) {
        r.ResetMechanicState();
    }
    ApplyInitialTrackPositions();
    if (m_isMiniGame) {
        ApplyMiniGameOverrides();
        m_miniGameBannerY = -50.0f;
        m_miniGameVictoryBlend = 0.0f;
        m_miniGameVictory = false;
        m_miniGameAngle = 0.0f;
    }

    m_particles.clear();
    m_projectiles.clear();
    m_lasers.clear();
    m_portalCooldown = 0.0f;
    m_physAccum = 0.0f;
    m_standingRectIdx = -1;
    m_ceilingRectIdx = -1;
    m_wallRectIdx = -1;
    m_switchActivated = false;
    m_prevInUfoBeam = false;
    m_collected = 0;
    m_levelTime = 0.0f;
    m_levelComplete = false;
    m_completeTimer = 0.0f;
}

void World::SpawnBurst(float x, float y, int count, bool isBlood) {
    constexpr size_t kMaxParticles = 256;
    for (int i = 0; i < count; ++i) {
        if (m_particles.size() >= kMaxParticles) break;
        Particle p;
        p.x = x + RandRange(-6.0f, 6.0f);
        p.y = y + RandRange(-6.0f, 6.0f);
        if (isBlood) {
            p.vx = RandRange(-220.0f, 220.0f);
            p.vy = RandRange(-260.0f, -40.0f);
            p.maxLife = RandRange(0.35f, 0.65f);
            p.scale = RandRange(0.35f, 0.55f);
            int idx = (std::rand() % 9) + 1;
            p.sprite = "blood_0" + std::to_string(idx);
            p.gravity = true;
        } else {
            p.vx = RandRange(-55.0f, 55.0f);
            p.vy = RandRange(-75.0f, -15.0f);
            p.maxLife = RandRange(0.22f, 0.40f);
            p.scale = RandRange(0.30f, 0.48f);
            int idx = (std::rand() % 6) + 1;
            p.sprite = "smoke_run_0" + std::to_string(idx);
            p.gravity = false;
        }
        p.life = p.maxLife;
        m_particles.push_back(p);
    }
}

void World::KillHero(const char* sfxName) {
    if (m_hero.dead) return;
    if (m_hero.inBubbleRectIdx >= 0 && m_hero.inBubbleRectIdx < (int)m_rects.size()) {
        auto& b = m_rects[(size_t)m_hero.inBubbleRectIdx];
        b.active = false;
        b.visible = false;
        b.respawnTimer = 3.0f;
    }
    m_hero.inBubbleRectIdx = -1;
    m_hero.inCannonRectIdx = -1;
    m_hero.inUfoRectIdx = -1;
    m_hero.iceFrames = -10;
    m_hero.isMini = false;
    SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 14, true);
    m_hero.dead = true;
    m_hero.deadTimer = 0.42f;
    m_hero.vx = 0.0f;
    m_hero.vy = 0.0f;
    m_hero.inputVx = 0.0f;
    m_hero.wallJumpVx = 0.0f;
    m_hero.jumpHoldTimer = 0.0f;
    m_hero.onCeiling = false;
    m_hero.onCeilingFrames = 0;
    m_hero.surfaceYDir = 1;
    m_standingRectIdx = -1;
    m_ceilingRectIdx = -1;
    m_wallRectIdx = -1;
    m_deaths++;
    m_audio.PlaySoundEffect(sfxName ? sfxName : "death1");
}

void World::SetHeroMini(bool mini) {
    if (m_hero.isMini == mini) return;
    float cx = m_hero.CenterX();
    float bottomY = m_hero.y2;
    m_hero.isMini = mini;
    float newW = mini ? 7.8f : 13.0f;
    float newH = mini ? 13.8f : 23.0f;
    m_hero.x1 = cx - newW * 0.5f;
    m_hero.x2 = m_hero.x1 + newW;
    m_hero.y2 = bottomY;
    m_hero.y1 = m_hero.y2 - newH;

    // Safely depenetrate when growing back to full size near ceilings/floors/walls
    if (!mini) {
        for (int iter = 0; iter < 4; ++iter) {
            bool moved = false;
            for (const auto& r : m_rects) {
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
    SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 8, false);
    m_audio.PlaySoundEffect(mini ? "min" : "max");
}

void World::CastLaserRay(float ox, float oy, float dx, float dy, float maxDist, float& outX, float& outY) const {
    float bestT = maxDist;
    for (const auto& r : m_rects) {
        if (!r.active || !r.isSolid) continue;
        if (r.mech == MechType::Laser || r.mech == MechType::Gun || r.mech == MechType::RocketLauncher) continue;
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
        if (tmin > 14.0f && tmin < bestT) {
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

void World::Update(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld) {
    m_globalTime += dt;
    if (m_secretToastTimer > 0.0f) {
        m_secretToastTimer = std::max(0.0f, m_secretToastTimer - dt);
    }

    for (size_t i = 0; i < m_particles.size();) {
        Particle& p = m_particles[i];
        p.life -= dt;
        if (p.life <= 0.0f) {
            m_particles[i] = m_particles.back();
            m_particles.pop_back();
            continue;
        }
        if (p.gravity) p.vy += 700.0f * dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        ++i;
    }

    if (m_isMiniGame && m_miniGameVictory) {
        m_miniGameVictoryBlend = std::min(255.0f, m_miniGameVictoryBlend + 100.0f * dt);
        if (m_miniGameVictoryBlend >= 255.0f && !m_levelComplete) {
            m_levelComplete = true;
            m_completeTimer = 0.0f;
        }
        return;
    }

    if (m_levelComplete) {
        m_completeTimer += dt;
        for (auto& r : m_rects) {
            if (r.kind == RectKind::ExitDoor && r.doorTriggered) {
                r.doorAnimFrame = std::min(28.0f, r.doorAnimFrame + 38.0f * dt);
                float pull = std::min(1.0f, 16.0f * dt);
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
        if (m_hero.deadTimer <= 0.0f) {
            RestartLevel();
        }
        return;
    }

    m_levelTime += dt;
    m_heroAnimTimer += dt;

    // Latch jumpPressed OUTSIDE fixed-step accumulator so high-refresh frames (120/144/240Hz) NEVER drop a jump!
    if (jumpPressed) {
        m_queuedJumpPress = true;
    }

    m_physAccum += dt;
    int physSteps = 0;
    while (m_physAccum >= kFixedDt && physSteps < 4) {
        ++physSteps;
        // Snapshot pre-step positions for smooth high-refresh visual interpolation
        m_heroPrevX1 = m_hero.x1;
        m_heroPrevY1 = m_hero.y1;
        for (auto& r : m_rects) {
            r.renderPrevX1 = r.x1;
            r.renderPrevY1 = r.y1;
        }
        for (auto& p : m_projectiles) {
            p.prevX = p.x;
            p.prevY = p.y;
        }

        bool jPress = m_queuedJumpPress;
        m_queuedJumpPress = false;
        if (m_hero.onGroundFrames > 0) m_hero.onGroundFrames--;
        if (m_hero.onCeilingFrames > 0) m_hero.onCeilingFrames--;
        if (m_hero.onWallFrames > 0) m_hero.onWallFrames--;
        if (m_hero.iceFrames > -10) m_hero.iceFrames--;
        const float subDt = kFixedDt / 6.0f;
        for (int s = 0; s < 6; ++s) {
            StepFixed(subDt, moveLeft, moveRight, jPress, jumpHeld);
            jPress = false;
            if (m_hero.dead || m_levelComplete) break;
        }
        m_physAccum -= kFixedDt;
        if (m_hero.dead || m_levelComplete) {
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

    float viewW = 480.0f / kCameraZoom;
    float viewH = 320.0f / kCameraZoom;
    float lookX = m_hero.facingRight ? 35.0f : -35.0f;
    float targetCamX = interpCX + lookX - viewW * 0.5f;
    float targetCamY = interpCY - viewH * 0.5f;
    float lerp = 1.0f - std::exp(-10.0f * dt);
    m_camX += (targetCamX - m_camX) * lerp;
    m_camY += (targetCamY - m_camY) * lerp;
}

void World::UpdateMechanics(float dt) {
    m_lasers.clear();

    // Pass 1: Record prevX1/prevY1 and update independent rects' exact ProcessAnimation tracks
    for (size_t i = 0; i < m_rects.size(); ++i) {
        auto& r = m_rects[i];
        r.prevX1 = r.x1;
        r.prevY1 = r.y1;

        // Respawn inactive Balloon, Bubble, and CrumbleBlock timers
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
            } else if (r.kind == RectKind::CrumbleBlock && r.respawnTimer > 0.0f) {
                r.respawnTimer -= dt;
                if (r.respawnTimer <= 0.0f) {
                    if (!Overlaps(m_hero.x1, m_hero.y1, m_hero.x2, m_hero.y2, r.x1, r.y1, r.x2, r.y2)) {
                        r.active = true;
                        r.visible = true;
                        r.crumbleTimer = -1.0f;
                        r.respawnTimer = 0.0f;
                        SpawnBurst(r.CenterX(), r.CenterY(), 4, false);
                    } else {
                        r.respawnTimer = 0.1f;
                    }
                }
            }
            continue;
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
                        } else {
                            r.curMoveDirY = -r.curMoveDirY;
                        }
                        r.moveTimerY = r.moveDurationY;
                        r.pauseTimerY = r.movePauseY;
                    }
                }

                if (r.orbitSpeed > 0.001f && std::fabs(r.orbitRadius) > 0.5f) {
                    float ang = r.orbitPendulumMode
                        ? (std::sin(m_levelTime * r.orbitSpeed * 0.1f) * r.orbitAmp + r.orbitPhase)
                        : (m_levelTime * r.orbitSpeed * 0.05f + r.orbitPhase);
                    r.SetRawPos1(r.baseX1 + std::sin(ang) * r.orbitRadius,
                                 r.baseY1 + std::cos(ang) * r.orbitRadius);
                } else if (linearMoved) {
                    r.SetRawPos1(r.baseX1, r.baseY1);
                }
            }
        }
    }

    // Pass 2: Sync parent-attached children (4 passes for chains up to 3+ deep, e.g. World 3 lvl 107)
    for (int pass = 0; pass < 4; ++pass) {
        for (size_t i = 0; i < m_rects.size(); ++i) {
            auto& r = m_rects[i];
            if (!r.active || r.parentIdx < 0 || r.parentIdx >= (int)m_rects.size()) continue;
            const GameRect& par = m_rects[(size_t)r.parentIdx];
            r.SetRawPos1(par.rawX1 + r.parentOffsetX, par.rawY1 + r.parentOffsetY);
        }
    }

    // Pass 3: Interactive mechanic updates
    for (size_t i = 0; i < m_rects.size(); ++i) {
        auto& r = m_rects[i];
        if (!r.active) continue;

        // Exact FallenBlock (tid=20, 68, 69, 468, ProcessCustom 0x59198..0x591d4 & 0x5aeaa):
        // Sinks down at 200 px/s while hero stands on it; rises back up at 40 px/s to spawnY1 when hero steps off!
        if (r.kind == RectKind::CrumbleBlock) {
            bool heroStanding = (m_hero.onGround && m_standingRectIdx == (int)i);
            if (heroStanding) {
                r.SetPosition(r.x1, r.y1 + 200.0f * dt);
            } else if (r.y1 > r.spawnY1) {
                r.SetPosition(r.x1, std::max(r.spawnY1, r.y1 - 40.0f * dt));
            }
        }

        // Exact HeroCannon (tid=739 w3_goodturret, ProcessCustom 0x582ec / 0x5aee4 / 0x59460 / 0x5ad40):
        // Captures hero within 31px, rotates by param1*0.05, launches hero after param2*0.01s (or on Jump)!
        if (r.mech == MechType::HeroCannon) {
            if (r.cannonCooldown > 0.0f) r.cannonCooldown -= dt;
            if (m_hero.inCannonRectIdx == (int)i) {
                r.cannonHoldTimer -= dt;
                r.curAimAngle = WrapAngle(r.curAimAngle - r.param1 * dt * 0.05f);
                float hw = m_hero.Width();
                float hh = m_hero.Height();
                m_hero.x1 = r.centerX - hw * 0.5f;
                m_hero.y1 = r.centerY - hh * 0.5f;
                m_hero.x2 = m_hero.x1 + hw;
                m_hero.y2 = m_hero.y1 + hh;
                m_heroPrevX1 = m_hero.x1;
                m_heroPrevY1 = m_hero.y1;
                if (r.cannonHoldTimer <= 0.0f || m_hero.jumpBufferTimer > 0.0f) {
                    float launchSpd = (r.rawAnimSpeed > 1.0f ? r.rawAnimSpeed : 20.0f) * 20.0f;
                    m_hero.vx = std::sin(r.curAimAngle) * launchSpd;
                    m_hero.vy = -std::cos(r.curAimAngle) * launchSpd;
                    m_hero.inCannonRectIdx = -1;
                    m_hero.jumpHoldTimer = -1.0f;
                    m_hero.jumpBufferTimer = 0.0f;
                    m_hero.onGround = false;
                    m_hero.jumpsRemaining = 1;
                    r.cannonCooldown = 2.5f;
                    SpawnBurst(r.centerX, r.centerY, 8, false);
                    m_audio.PlaySoundEffect("canon_fire");
                }
            } else if (m_hero.inCannonRectIdx < 0 && r.cannonCooldown <= 0.0f) {
                float dx = r.centerX - m_hero.CenterX();
                float dy = r.centerY - m_hero.CenterY();
                if (dx * dx + dy * dy <= 960.0f) {
                    m_hero.inCannonRectIdx = (int)i;
                    r.cannonHoldTimer = (r.param2 > 1.0f) ? (r.param2 * 0.01f) : 0.8f;
                    m_hero.vx = 0.0f;
                    m_hero.vy = 0.0f;
                    m_hero.wallJumpVx = 0.0f;
                    m_hero.onGround = false;
                    m_hero.onCeiling = false;
                    m_hero.jumpHoldTimer = -1.0f;
                    m_hero.jumpBufferTimer = 0.0f;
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
                    for (size_t j = 0; j < m_rects.size(); ++j) {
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
                    for (size_t j = 0; j < m_rects.size(); ++j) {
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

        r.mechTimer += dt;

        // 2. Continuous LavaPillar (tid=413) / Flamer (tid=260) / Bolter (tid=262, 264):
        // Exact ProcessCustom (0x5a054..0x5a076): always-active lethal hazards (0x240 electric / 0x241 fire)
        if (r.mech == MechType::LavaPillar || r.mech == MechType::Flamer || r.mech == MechType::Bolter) {
            r.mechOn = true;
            r.kind = RectKind::Hazard;
        }
        // 4. Periodic Gun / RocketLauncher (authored param2 fire interval & hero-tracking curAimAngle, 0x58628..0x586a8)
        else if (r.mech == MechType::Gun || r.mech == MechType::RocketLauncher) {
            if (m_switchActivated && r.typeId == 494) continue;
            float distToHero = std::hypot(r.centerX - m_hero.CenterX(), r.centerY - m_hero.CenterY());
            if (r.param1 < 100.0f && r.typeId != 441 && distToHero < 620.0f) {
                float targetAng = std::atan2(m_hero.CenterY() - r.centerY, m_hero.CenterX() - r.centerX);
                float diff = WrapAngle(targetAng - r.curAimAngle);
                r.curAimAngle = WrapAngle(r.curAimAngle + diff * std::min(1.0f, dt * 3.5f));
            }
            float fireInterval = (r.mech == MechType::RocketLauncher) ? 2.4f : 2.0f;
            if (std::fabs(r.param2) > 0.1f) {
                fireInterval = std::max(0.55f, std::min(5.0f, 5.0f - r.param2 / 10.0f));
            }
            if (r.mechTimer >= fireInterval) {
                r.mechTimer -= fireInterval;
                if (distToHero < 750.0f) {
                    float dx = std::cos(r.curAimAngle);
                    float dy = std::sin(r.curAimAngle);
                    Projectile proj;
                    proj.x = r.centerX + dx * 22.0f;
                    proj.y = r.centerY + dy * 22.0f;
                    proj.prevX = proj.x;
                    proj.prevY = proj.y;
                    float spd = (r.mech == MechType::RocketLauncher) ? 240.0f : 280.0f;
                    proj.vx = dx * spd;
                    proj.vy = dy * spd;
                    proj.radius = (r.mech == MechType::RocketLauncher) ? 8.0f : 5.5f;
                    proj.isRocket = (r.mech == MechType::RocketLauncher);
                    proj.sprite = proj.isRocket ? "2x_bonus7_rocket" : "2x_bonus2_gun_bullet";
                    if (m_projectiles.size() < 128) {
                        m_projectiles.push_back(proj);
                    }
                    if (distToHero < 480.0f) {
                        const char* sfx = proj.isRocket ? "rocket_fire" : (r.typeId == 441 ? "canon_bonus" : "canon_fire");
                        m_audio.PlaySoundEffect(sfx);
                    }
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
                for (size_t j = 0; j < m_rects.size(); ++j) {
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
                for (size_t j = 0; j < m_rects.size(); ++j) {
                    if (j == i || !m_rects[j].active || !m_rects[j].isSolid) continue;
                    if (Overlaps(r.x1 + 4.0f, ny1 + 4.0f, r.x2 - 4.0f, ny1 + r.Height() - 4.0f,
                                 m_rects[j].x1, m_rects[j].y1, m_rects[j].x2, m_rects[j].y2)) {
                        hitY = true;
                        break;
                    }
                }
                if (!hitY) r.SetPosition(r.x1, ny1);
                r.flipX = (std::cos(r.curAimAngle) < 0.0f);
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
                for (size_t j = 0; j < m_rects.size(); ++j) {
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
                r.flipX = (r.patrolDir < 0.0f);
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
                        return;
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
                if (m_hero.inUfoRectIdx < 0) {
                    float dx = m_hero.CenterX() - r.centerX;
                    float dy = m_hero.CenterY() - r.centerY;
                    if (dx * dx + dy * dy < 32.0f * 32.0f) {
                        r.ufoState = 1;
                        r.ufoAnimFrame = 0.0f;
                        m_hero.inUfoRectIdx = (int)i;
                        m_hero.jumpsRemaining = 1;
                        m_hero.jumpHoldTimer = kJumpHoldDuration;
                        m_hero.vy = kJumpVel;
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
                        m_audio.PlaySoundEffect("jump_into_flying_saucer");
                    }
                }
            } else if (r.ufoState == 1) {
                r.ufoAnimFrame += 25.0f * dt;
                float follow = std::min(1.0f, dt * 18.0f);
                float nx1 = r.x1 + (m_hero.CenterX() - r.centerX) * follow;
                float ny1 = r.y1 + (m_hero.CenterY() - r.centerY) * follow;
                r.SetPosition(nx1, ny1);
                r.curAimAngle = std::max(-0.22f, std::min(0.22f, m_hero.vx * 0.0006f));
                m_hero.jumpHoldTimer = 0.1f;
            } else if (r.ufoState == 2) {
                r.ufoAnimFrame += 25.0f * dt;
                if (r.ufoAnimFrame >= 20.0f) {
                    r.active = false;
                    r.visible = false;
                }
            }
        }
        // 10. Pendulum Axe (harmonic arc around rawX1, rawY1)
        else if (r.mech == MechType::PendulumAxe) {
            float curAng = r.pendulumBaseAngle + std::sin(r.mechTimer * 2.2f) * 0.90f;
            float tipX = r.rawX1 + std::cos(curAng) * r.pendulumLength;
            float tipY = r.rawY1 + std::sin(curAng) * r.pendulumLength;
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
    }

    // Carry hero along with moving platform/pipe they are standing on, ceiling-clinging to, or wall-clinging to!
    int carryIdx = -1;
    if (m_hero.onGround && m_standingRectIdx >= 0 && m_standingRectIdx < (int)m_rects.size()) {
        carryIdx = m_standingRectIdx;
    } else if (m_hero.onCeiling && m_ceilingRectIdx >= 0 && m_ceilingRectIdx < (int)m_rects.size()) {
        carryIdx = m_ceilingRectIdx;
    } else if (m_hero.onWallFrames > 0 && m_wallRectIdx >= 0 && m_wallRectIdx < (int)m_rects.size()) {
        carryIdx = m_wallRectIdx;
    }
    if (carryIdx >= 0) {
        const GameRect& plat = m_rects[(size_t)carryIdx];
        if (plat.active) {
            float dx = plat.x1 - plat.prevX1;
            float dy = plat.y1 - plat.prevY1;
            if (std::fabs(dx) > 1e-4f || std::fabs(dy) > 1e-4f) {
                m_hero.x1 += dx;
                m_hero.x2 += dx;
                m_hero.y1 += dy;
                m_hero.y2 += dy;
            }
        }
    }
}

void World::UpdateProjectiles(float dt) {
    for (size_t i = 0; i < m_projectiles.size();) {
        Projectile& p = m_projectiles[i];
        p.life -= dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;

        bool remove = (p.life <= 0.0f);
        if (!remove) {
            if (Overlaps(p.x - p.radius, p.y - p.radius, p.x + p.radius, p.y + p.radius,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                if (p.isRocket) {
                    SpawnBurst(p.x, p.y, 8, false);
                    m_audio.PlaySoundEffect("explosion");
                }
                KillHero(p.isRocket ? "death_fire" : "death1");
                remove = true;
            }
        }
        if (!remove) {
            for (auto& r : m_rects) {
                if (!r.active || !r.isSolid) continue;
                if (r.mech == MechType::Gun || r.mech == MechType::RocketLauncher) continue;
                if (Overlaps(p.x - p.radius * 0.6f, p.y - p.radius * 0.6f,
                             p.x + p.radius * 0.6f, p.y + p.radius * 0.6f,
                             r.x1, r.y1, r.x2, r.y2)) {
                    if (r.mech == MechType::BreakBrick) {
                        r.active = false;
                        r.visible = false;
                        SpawnBurst(r.CenterX(), r.CenterY(), 8, false);
                        float d = std::hypot(p.x - m_hero.CenterX(), p.y - m_hero.CenterY());
                        if (d < 520.0f) m_audio.PlaySoundEffect("brick_cleave_v2");
                    } else if (p.isRocket) {
                        SpawnBurst(p.x, p.y, 6, false);
                        float d = std::hypot(p.x - m_hero.CenterX(), p.y - m_hero.CenterY());
                        if (d < 420.0f) m_audio.PlaySoundEffect("explosion");
                    }
                    remove = true;
                    break;
                }
            }
        }
        if (remove) {
            m_projectiles[i] = m_projectiles.back();
            m_projectiles.pop_back();
        } else {
            ++i;
        }
    }

    for (const auto& lb : m_lasers) {
        if (!lb.active) continue;
        if (SegmentHitsBox(lb.x1, lb.y1, lb.x2, lb.y2,
                           m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
            KillHero("death_electric");
            return;
        }
    }
}

void World::StepFixed(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld) {
    if (m_portalCooldown > 0.0f) m_portalCooldown -= dt;

    UpdateMechanics(dt);
    UpdateProjectiles(dt);
    if (m_hero.dead) return;

    UpdateHeroPhysics(dt, moveLeft, moveRight, jumpPressed, jumpHeld);
    ResolveCollisions(dt, moveLeft, moveRight, jumpHeld);
}

void World::UpdateHeroPhysics(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld) {
    if (jumpPressed) {
        m_hero.jumpBufferTimer = kJumpBufferTime;
    } else {
        m_hero.jumpBufferTimer -= dt;
    }

    if (m_hero.landAnimTimer > 0.0f) m_hero.landAnimTimer = std::max(0.0f, m_hero.landAnimTimer - dt);
    if (m_hero.wallHitTimer > 0.0f) m_hero.wallHitTimer = std::max(0.0f, m_hero.wallHitTimer - dt);

    // Locked inside friendly HeroCannon (tid=739): cannon handles aim & launch
    if (m_hero.inCannonRectIdx >= 0) {
        return;
    }

    bool prevWater = m_hero.inWater;
    bool prevSand = m_hero.inSand;
    m_hero.inWater = false;
    m_hero.inSand = false;
    float fanForceX = 0.0f;
    float fanForceY = 0.0f;

    float hcx = m_hero.CenterX();
    float hcy = m_hero.CenterY();

    for (const auto& r : m_rects) {
        if (!r.active) continue;
        if (r.mech == MechType::Water) {
            // Exact ProcessCustom (0x5aaf8..0x5ab82): surface inset +29px, extends down by param1!
            float wy1 = (r.param2 > 100.0f) ? r.y1 : (r.y1 + 29.0f);
            float wy2 = r.y2 + std::max(0.0f, r.param1);
            if (wy2 <= wy1) wy1 = r.y1;
            if (Overlaps(m_hero.x1, m_hero.y1, m_hero.x2, m_hero.y2, r.x1, wy1, r.x2, wy2)) {
                m_hero.inWater = true;
            }
        } else if (r.mech == MechType::Sand) {
            // Exact ProcessCustom (0x5ab82..0x5ac28): surface inset +29px, extends down by param1!
            float sy1 = (r.param2 > 100.0f) ? r.y1 : (r.y1 + 29.0f);
            float sy2 = r.y2 + std::max(0.0f, r.param1);
            if (sy2 <= sy1) sy1 = r.y1;
            if (Overlaps(m_hero.x1, m_hero.y1, m_hero.x2, m_hero.y2, r.x1, sy1, r.x2, sy2)) {
                m_hero.inSand = true;
            }
        } else if (r.mech == MechType::Fan) {
            float fx = 0.0f, fy = -1.0f;
            if (r.rotated90) {
                fx = r.flipX ? -1.0f : 1.0f;
                fy = 0.0f;
            } else {
                fx = 0.0f;
                fy = r.flipY ? 1.0f : -1.0f;
            }
            float relX = hcx - r.centerX;
            float relY = hcy - r.centerY;
            float along = relX * fx + relY * fy;
            float perp = std::fabs(relX * (-fy) + relY * fx);
            float halfW = std::max(r.Width(), r.Height()) * 0.60f;
            if (along > -10.0f && along < 240.0f && perp < halfW) {
                float strength = 1450.0f * (1.0f - (along / 280.0f) * 0.45f);
                fanForceX += fx * strength;
                fanForceY += fy * strength;
            }
        }
    }

    if (m_hero.inWater && !prevWater) {
        m_audio.PlaySoundEffect("water_splash");
        SpawnBurst(hcx, m_hero.y2, 5, false);
    }
    if (m_hero.inSand && !prevSand) {
        m_audio.PlaySoundEffect("sand_splash1");
    }

    // Exact gameRect::Process (0x0005c958, 0x0005c96c, 0x0005c9a0): water vx * 0.33, sand vx * 0.50, mini vx * 1.50
    float maxRun = kMaxRunSpeed;
    if (m_hero.isMini) maxRun *= 1.5f;
    if (m_hero.inWater) maxRun *= 0.33f;
    if (m_hero.inSand) {
        maxRun *= 0.50f;
        m_hero.jumpsRemaining = 2; // Exact 0x0005c538: sand restores jumps=2
    }

    // Validate Bubble capture state (tid=205, 0x5b720)
    if (m_hero.inBubbleRectIdx >= 0) {
        if (m_hero.inBubbleRectIdx >= (int)m_rects.size() || !m_rects[(size_t)m_hero.inBubbleRectIdx].active) {
            m_hero.inBubbleRectIdx = -1;
        }
    }
    if (m_hero.inBubbleRectIdx >= 0) {
        maxRun *= 0.70f;
    }

    if (m_isMiniGame) {
        if (!m_hero.dead && m_hero.x1 > m_miniGameMaxX + 200.0f) {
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
    }

    if (moveLeft && !moveRight) {
        m_hero.facingRight = false;
        float accel = (m_hero.vx > 0.0f) ? (kRunAccel * 3.8f) : (kRunAccel * 2.4f);
        if (m_hero.inSand) accel *= 0.5f;
        m_hero.vx = std::max(-maxRun, m_hero.vx - accel * dt);
        m_hero.inputVx = -maxRun;
    } else if (moveRight && !moveLeft) {
        m_hero.facingRight = true;
        float accel = (m_hero.vx < 0.0f) ? (kRunAccel * 3.8f) : (kRunAccel * 2.4f);
        if (m_hero.inSand) accel *= 0.5f;
        m_hero.vx = std::min(maxRun, m_hero.vx + accel * dt);
        m_hero.inputVx = maxRun;
    } else {
        // Exact gameRect::ProcessCharacter (0x0005bab8..0x0005bbd0) called inside Process (6 substeps/frame = 360Hz!):
        // |vx| > 50 -> *0.97 per substep (0.833/frame); |vx| <= 50 -> *0.86 per substep (0.405/frame) -> crisp stop!
        float baseDamp = (std::fabs(m_hero.vx) > 50.0f) ? 0.97f : 0.86f;
        if (m_hero.inWater || m_hero.inSand) baseDamp = 0.86f;
        m_hero.vx *= std::pow(baseDamp, dt * 360.0f);
        if (std::fabs(m_hero.vx) < 2.0f) m_hero.vx = 0.0f;
        m_hero.inputVx = 0.0f;
    }

    if (m_isMiniGame) {
        m_hero.facingRight = true;
        m_hero.vx = 290.0f;
        m_hero.inputVx = 290.0f;
    }

    m_hero.vx += fanForceX * dt;
    float vxClamp = std::max(kMaxRunSpeed, maxRun) * 1.4f;
    if (m_hero.vx > vxClamp) m_hero.vx = vxClamp;
    if (m_hero.vx < -vxClamp) m_hero.vx = -vxClamp;

    // Exact gameRect::Process (0x0005c5b2): wallJumpVx *= 0.97 per substep (360Hz!), zero below 100
    m_hero.wallJumpVx *= std::pow(0.97f, dt * 360.0f);
    if (std::fabs(m_hero.wallJumpVx) < 100.0f) {
        m_hero.wallJumpVx = 0.0f;
    }

    // Exact Bubble (tid=205, ProcessCustom 0x59854..0x598a8):
    // Carries hero at vx = param2 + inputVx * 0.1f, vy = -param1 * 0.5f until Jump pops it!
    if (m_hero.inBubbleRectIdx >= 0) {
        auto& b = m_rects[(size_t)m_hero.inBubbleRectIdx];
        if (m_hero.jumpBufferTimer > 0.0f) {
            b.active = false;
            b.visible = false;
            b.respawnTimer = 3.0f;
            m_hero.inBubbleRectIdx = -1;
            m_hero.vy = kJumpVel;
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.onGround = false;
            m_hero.didDoubleJump = false;
            m_hero.jumpsRemaining = 1;
            m_hero.jumpBufferTimer = 0.0f;
            SpawnBurst(b.CenterX(), b.CenterY(), 8, false);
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
            m_hero.onGround = false;
            m_hero.jumpsRemaining = 1;
            return;
        }
    }

    if (m_hero.jumpBufferTimer > 0.0f) {
        if (m_hero.inUfoRectIdx >= 0) {
            // Exact gameRect::Jump (0x575ec..0x5760e): pressing Jump dismounts the UFO!
            if (m_hero.inUfoRectIdx < (int)m_rects.size()) {
                m_rects[(size_t)m_hero.inUfoRectIdx].ufoState = 2;
                m_rects[(size_t)m_hero.inUfoRectIdx].ufoAnimFrame = 0.0f;
            }
            m_hero.inUfoRectIdx = -1;
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.vy = kJumpVel;
            m_hero.didDoubleJump = false;
            m_hero.jumpsRemaining = 1;
            m_hero.jumpBufferTimer = 0.0f;
            SpawnBurst(m_hero.CenterX(), m_hero.y2, 5, false);
            m_audio.PlaySoundEffect("jump1");
        } else if (m_hero.inWater) {
            // Exact gameRect::Jump (0x0005754a..0x0005755e): water jump uses full 0.20s / -300
            m_hero.vy = kJumpVel;
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.onGround = false;
            m_hero.jumpsRemaining = 1;
            m_hero.jumpBufferTimer = 0.0f;
            m_audio.PlaySoundEffect("water_splash1");
        } else if (m_hero.inSand) {
            // Exact gameRect::Jump (0x0005764a..0x0005755e): sand jump uses full 0.20s / -300
            m_hero.vy = kJumpVel;
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.onGround = false;
            m_hero.jumpsRemaining = 1;
            m_hero.jumpBufferTimer = 0.0f;
            m_audio.PlaySoundEffect("sand_splash2");
        } else if (m_hero.onGroundFrames > 0) {
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.vy = kJumpVel;
            m_hero.onGround = false;
            m_hero.onGroundFrames = 0;
            m_hero.onCeiling = false;
            m_hero.onCeilingFrames = 0;
            m_hero.surfaceYDir = 1;
            m_standingRectIdx = -1;
            m_ceilingRectIdx = -1;
            m_hero.didDoubleJump = false;
            m_hero.jumpsRemaining = 1;
            m_hero.jumpBufferTimer = 0.0f;
            SpawnBurst(m_hero.CenterX(), m_hero.y2, 4, false);
            m_audio.PlaySoundEffect("jump1");
        } else if (m_hero.onWallFrames > 0 && m_hero.lastWallNormal != 0) {
            // Exact gameRect::Jump (0x0005756e..0x000575cc): reads inputVx (this[0x84]), mini scales wallJumpVx by 0.75
            float refVx = std::max(std::fabs(m_hero.inputVx), std::fabs(m_hero.vx));
            float speedFactor = (refVx / 300.0f) * 0.66f + 0.33f;
            m_hero.wallJumpVx = (float)m_hero.lastWallNormal * kWallJumpBase * speedFactor;
            if (m_hero.isMini) m_hero.wallJumpVx *= 0.75f;
            if (m_hero.vx * m_hero.wallJumpVx < 0.0f) m_hero.vx = 0.0f;
            m_hero.facingRight = (m_hero.lastWallNormal > 0);
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.vy = kJumpVel;
            m_hero.onWallFrames = 0;
            m_hero.onWallLeft = false;
            m_hero.onWallRight = false;
            m_hero.onCeiling = false;
            m_hero.onCeilingFrames = 0;
            m_hero.surfaceYDir = 1;
            m_standingRectIdx = -1;
            m_ceilingRectIdx = -1;
            m_hero.didDoubleJump = false;
            m_hero.jumpsRemaining = 1;
            m_hero.jumpBufferTimer = 0.0f;
            SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 4, false);
            m_audio.PlaySoundEffect("jump2");
        } else if (m_hero.jumpsRemaining > 0) {
            // Exact gameRect::Jump (0x000576ba -> 0x0005755e): double jump uses full 0.20s hold duration
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.vy = kJumpVel;
            m_hero.onCeiling = false;
            m_hero.onCeilingFrames = 0;
            m_hero.surfaceYDir = 1;
            m_ceilingRectIdx = -1;
            m_hero.didDoubleJump = true;
            m_hero.jumpsRemaining--;
            m_hero.jumpBufferTimer = 0.0f;
            SpawnBurst(m_hero.CenterX(), m_hero.y2, 5, false);
            m_audio.PlaySoundEffect("double_jump2");
        }
    }

    if (!jumpHeld && m_hero.inUfoRectIdx < 0 && !m_isMiniGame) {
        if (m_hero.onCeiling && m_hero.vy < 0.0f) {
            m_hero.vy = 0.0f;
        }
        m_hero.jumpHoldTimer = -1.0f;
    } else if (m_hero.inUfoRectIdx < 0) {
        if (m_hero.onCeilingFrames > 0) {
            if (m_hero.jumpHoldTimer <= 0.0f) {
                m_hero.jumpHoldTimer = 0.01f;
            }
        } else if (m_hero.jumpHoldTimer > 0.0f) {
            m_hero.jumpHoldTimer -= dt;
        }
    }

    // Exact gameRect::Process (0x0005c4f8 -> 0x0005c7a2 -> 0x0005c518 -> 0x0005c97c):
    // When jumpHoldTimer > 0, sets vy = -300, then STILL integrates gravity * dt!
    if (m_hero.jumpHoldTimer > 0.0f) {
        m_hero.vy = kJumpVel;
    }
    {
        float g = kGravity;
        if (m_hero.isMini) g *= 2.0f;
        if (m_hero.inWater) g *= kWaterGravityMul;
        if (m_hero.inSand) g *= kSandGravityMul;
        m_hero.vy += (g + fanForceY) * dt;
    }

    // Exact gameRect::ProcessCharacter (0x0005bcbe..0x0005bcde):
    // Side-wall cling activates while actively pushing into the wall (within 6 substeps of wall contact)!
    // Releasing the direction key lets the hero drop cleanly off the wall instead of sticking forever.
    bool pressingIntoWall = (m_hero.onWallRight && moveRight) || (m_hero.onWallLeft && moveLeft);
    if (!m_isMiniGame && m_hero.onWallFrames > 7 && pressingIntoWall && !m_hero.onGround && !m_hero.onCeiling &&
        m_hero.jumpHoldTimer <= 0.0f && !m_hero.inWater && !m_hero.inSand) {
        m_hero.vy = kWallSlideVy;
    }

    // Exact gameRect::Process (0x0005c570..0x0005c5ac): +/-600 normal, +150 in water
    float maxFall = m_hero.inWater ? kWaterMaxVy : kMaxVy;
    if (m_hero.vy > maxFall) m_hero.vy = maxFall;
    if (m_hero.vy < -kMaxVy) m_hero.vy = -kMaxVy;
}

void World::ResolveCollisions(float dt, bool moveLeft, bool moveRight, bool jumpHeld) {
    if (m_hero.inCannonRectIdx >= 0) return;

    float hw = m_hero.Width();
    float hh = m_hero.Height();

    auto isSolidRect = [](const GameRect& r) {
        if (!r.active) return false;
        if (r.mech == MechType::ToggleBlock) return r.isSolid;
        return r.isSolid || r.kind == RectKind::MovingPlatform || r.kind == RectKind::CrumbleBlock;
    };

    bool wasGrounded = m_hero.onGround;
    bool wasOnCeiling = m_hero.onCeiling;
    bool wasOnWall = (m_hero.onWallFrames > 0 && !wasGrounded && !wasOnCeiling);

    // 1. Horizontal move & collision FIRST (exact gameRect::Process 0x0005c8d4..0x0005c938 + Ice Collide 0x56db8..0x56fe4)
    float totalVx = m_hero.vx + m_hero.wallJumpVx;
    if ((m_hero.vx > 0.0f && m_hero.wallJumpVx > 0.0f) || (m_hero.vx < 0.0f && m_hero.wallJumpVx < 0.0f)) {
        // Same direction: do not double-stack vx + wallJumpVx; take dominant speed
        totalVx = (std::fabs(m_hero.vx) >= std::fabs(m_hero.wallJumpVx)) ? m_hero.vx : m_hero.wallJumpVx;
    }
    if (m_hero.iceFrames + 9 >= 0 && wasGrounded) {
        float slideSpd = (std::fabs(m_hero.vx) > 149.0f) ? std::fabs(m_hero.vx) : 150.0f;
        totalVx += slideSpd * 0.8f * (m_hero.facingRight ? 1.0f : -1.0f);
    }
    m_hero.x1 += totalVx * dt;
    m_hero.x2 = m_hero.x1 + hw;
    m_hero.onWallLeft = false;
    m_hero.onWallRight = false;
    m_wallRectIdx = -1;

    for (size_t i = 0; i < m_rects.size(); ++i) {
        auto& r = m_rects[i];
        if (!isSolidRect(r)) continue;
        if (Overlaps(m_hero.x1, m_hero.y1 + 0.5f, m_hero.x2, m_hero.y2 - 0.5f, r.x1, r.y1, r.x2, r.y2)) {
            float dLeft  = m_hero.x2 - r.x1;
            float dRight = r.x2 - m_hero.x1;
            float dUp    = m_hero.y2 - r.y1;
            float dDown  = r.y2 - m_hero.y1;
            float minX   = std::min(dLeft, dRight);
            float minY   = std::min(dUp, dDown);
            // Only resolve horizontally if X is the shallower axis (or small penetration),
            // and never snap across the full width of a block when squeezed from the opposite side!
            if (minX <= minY + 1.0f || minX < 4.5f) {
                if (totalVx > 0.0f && dLeft <= dRight + 2.0f) {
                    m_hero.x2 = r.x1;
                    m_hero.x1 = m_hero.x2 - hw;
                    m_hero.vx = 0.0f;
                    m_hero.wallJumpVx = 0.0f;
                    m_hero.onWallRight = true;
                    m_hero.onWallFrames = 13;
                    m_hero.lastWallNormal = -1;
                    m_wallRectIdx = (int)i;
                    m_hero.jumpsRemaining = std::max(m_hero.jumpsRemaining, 1);
                    if (!wasOnWall && !wasGrounded && !wasOnCeiling) {
                        m_hero.wallHitTimer = 0.12f;
                        m_audio.PlaySoundEffect("stick_wall1");
                    }
                } else if (totalVx < 0.0f && dRight <= dLeft + 2.0f) {
                    m_hero.x1 = r.x2;
                    m_hero.x2 = m_hero.x1 + hw;
                    m_hero.vx = 0.0f;
                    m_hero.wallJumpVx = 0.0f;
                    m_hero.onWallLeft = true;
                    m_hero.onWallFrames = 13;
                    m_hero.lastWallNormal = 1;
                    m_wallRectIdx = (int)i;
                    m_hero.jumpsRemaining = std::max(m_hero.jumpsRemaining, 1);
                    if (!wasOnWall && !wasGrounded && !wasOnCeiling) {
                        m_hero.wallHitTimer = 0.12f;
                        m_audio.PlaySoundEffect("stick_wall1");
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
            for (size_t i = 0; i < m_rects.size(); ++i) {
                const auto& r = m_rects[i];
                if (!isSolidRect(r)) continue;
                if (checkRight && Overlaps(m_hero.x2, m_hero.y1 + 2.0f, m_hero.x2 + 1.5f, m_hero.y2 - 2.0f,
                                           r.x1, r.y1, r.x2, r.y2)) {
                    m_hero.onWallRight = true;
                    m_hero.onWallFrames = 13;
                    m_hero.lastWallNormal = -1;
                    m_wallRectIdx = (int)i;
                    m_hero.jumpsRemaining = std::max(m_hero.jumpsRemaining, 1);
                    if (!wasOnWall) {
                        m_hero.wallHitTimer = 0.12f;
                        m_audio.PlaySoundEffect("stick_wall1");
                    }
                    break;
                }
                if (checkLeft && Overlaps(m_hero.x1 - 1.5f, m_hero.y1 + 2.0f, m_hero.x1, m_hero.y2 - 2.0f,
                                          r.x1, r.y1, r.x2, r.y2)) {
                    m_hero.onWallLeft = true;
                    m_hero.onWallFrames = 13;
                    m_hero.lastWallNormal = 1;
                    m_wallRectIdx = (int)i;
                    m_hero.jumpsRemaining = std::max(m_hero.jumpsRemaining, 1);
                    if (!wasOnWall) {
                        m_hero.wallHitTimer = 0.12f;
                        m_audio.PlaySoundEffect("stick_wall1");
                    }
                    break;
                }
            }
        }
    }

    // 2. Vertical move & collision SECOND (exact 0x0005c546: +130 px/s sink ONLY in quicksand, NOT normal ground!)
    float moveVy = m_hero.vy;
    if (m_hero.inSand && m_hero.jumpHoldTimer <= 0.0f) {
        moveVy += kSandSinkVy;
    }
    if (wasOnCeiling && jumpHeld && !m_hero.inWater) {
        moveVy = std::min(moveVy, kJumpVel);
    }
    m_hero.y1 += moveVy * dt;
    m_hero.y2 = m_hero.y1 + hh;
    m_hero.onGround = false;
    m_hero.onCeiling = false;
    m_standingRectIdx = -1;
    m_ceilingRectIdx = -1;
    m_wallRectIdx = -1;

    for (size_t i = 0; i < m_rects.size(); ++i) {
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
                // Horizontal squeeze (e.g. moving wall/block): push out horizontally instead of teleporting to top/bottom!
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
            if (resolveTop) {
                if (r.mech == MechType::BreakBrick && m_hero.vy > 320.0f) {
                    r.active = false;
                    r.visible = false;
                    SpawnBurst(r.CenterX(), r.CenterY(), 7, false);
                    m_audio.PlaySoundEffect("brick_cleave_v1");
                    m_hero.vy = -160.0f;
                    continue;
                }
                m_hero.y2 = r.y1;
                m_hero.y1 = m_hero.y2 - hh;
                m_hero.vy = 0.0f;
                m_hero.onGround = true;
                m_hero.onGroundFrames = 14;
                m_hero.onCeiling = false;
                m_hero.onCeilingFrames = 0;
                m_hero.surfaceYDir = 1;
                m_hero.didDoubleJump = false;
                m_hero.jumpsRemaining = 1; // Exact gameRect::Collide (0x00056d96): 1 air jump left after ground/ledge!
                m_standingRectIdx = (int)i;

                if (!wasGrounded) {
                    m_hero.landAnimTimer = 0.11f;
                    SpawnBurst(m_hero.CenterX(), m_hero.y2, 3, false);
                    m_audio.PlaySoundEffect("land1");
                }
                if (r.mech == MechType::IceBlock) {
                    m_hero.iceFrames = 1; // Exact ProcessCustom (0x5945a): sets hero[0xd8]=1
                }
                if (r.mech == MechType::SwitchButton && !r.buttonPressed) {
                    r.buttonPressed = true;
                    m_switchActivated = true;
                    m_audio.PlaySoundEffect("trap");
                    SpawnBurst(r.CenterX(), r.CenterY(), 6, false);
                }
            } else {
                if (r.mech == MechType::BreakBrick && !wasOnCeiling) {
                    r.active = false;
                    r.visible = false;
                    SpawnBurst(r.CenterX(), r.CenterY(), 8, false);
                    m_audio.PlaySoundEffect("brick_cleave_v2");
                    m_hero.vy = 40.0f;
                    m_hero.jumpHoldTimer = -1.0f;
                    continue;
                }
                if (m_hero.inBubbleRectIdx >= 0 && m_hero.inBubbleRectIdx < (int)m_rects.size()) {
                    auto& b = m_rects[(size_t)m_hero.inBubbleRectIdx];
                    b.active = false;
                    b.visible = false;
                    b.respawnTimer = 3.0f;
                    m_hero.inBubbleRectIdx = -1;
                    SpawnBurst(b.CenterX(), b.CenterY(), 8, false);
                    m_audio.PlaySoundEffect("bubble_pop");
                }
                m_hero.y1 = r.y2;
                m_hero.y2 = m_hero.y1 + hh;
                m_hero.onCeiling = true;
                m_hero.onCeilingFrames = 10;
                m_hero.surfaceYDir = -1;
                m_hero.didDoubleJump = false;
                m_hero.jumpsRemaining = std::max(m_hero.jumpsRemaining, 1);
                m_ceilingRectIdx = (int)i;
                if (!jumpHeld) {
                    m_hero.vy = 0.0f;
                }
                if (!wasOnCeiling) {
                    m_hero.landAnimTimer = 0.11f;
                    SpawnBurst(m_hero.CenterX(), m_hero.y1, 4, false);
                    m_audio.PlaySoundEffect("land1");
                }
                if (r.kind == RectKind::CrumbleBlock && r.crumbleTimer < 0.0f) {
                    r.crumbleTimer = 0.45f;
                }
            }
        }
    }

    // Crush check: if two opposing solid blocks squeeze the hero deeply after MTV resolution, kill hero cleanly instead of teleporting!
    for (const auto& r : m_rects) {
        if (!isSolidRect(r)) continue;
        if (Overlaps(m_hero.x1 + 3.0f, m_hero.y1 + 3.0f, m_hero.x2 - 3.0f, m_hero.y2 - 3.0f,
                     r.x1, r.y1, r.x2, r.y2)) {
            KillHero("death1");
            return;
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
    for (size_t i = 0; i < m_rects.size(); ++i) {
        auto& r = m_rects[i];
        if (!r.active || r.collected) continue;

        // Exact circular hazard hitbox (saws, spikeballs, deathball tid=488, roller tid=197, flamer 260, bolter 262/264, monstr 173, ladybird 606)
        if (r.isCircularHazard) {
            if (CircleHitsBox(r.centerX, r.centerY, r.hazardRadius,
                              m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                const char* sfx = "death1";
                if (r.mech == MechType::Bolter) sfx = "death_electric";
                else if (r.mech == MechType::Flamer || r.typeId == 173) sfx = "death_fire";
                KillHero(sfx);
                return;
            }
            continue;
        }
        // Exact World 3 Chainsaw capsule/multi-circle hitbox (tid=736, r=20, 0x5a07c..0x5a17c)
        if (r.mech == MechType::Chainsaw) {
            if (CapsuleHitsBox(r.rawX1, r.rawY1, r.rawX2, r.rawY2, 20.0f,
                               m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("death1");
                return;
            }
            continue;
        }

        if (!Overlaps(m_hero.x1 + 2.5f, m_hero.y1 + 2.5f, m_hero.x2 - 2.5f, m_hero.y2 - 2.5f,
                      r.x1, r.y1, r.x2, r.y2)) {
            continue;
        }
        if (r.mech == MechType::ShrinkPortal) {
            SetHeroMini(true);
            hw = m_hero.Width();
            hh = m_hero.Height();
            continue;
        }
        if (r.mech == MechType::GrowPortal) {
            SetHeroMini(false);
            hw = m_hero.Width();
            hh = m_hero.Height();
            continue;
        }
        if (r.mech == MechType::Balloon) {
            // Exact ProcessCustom (0x59abe): Balloon pops and triggers standard Jump (-300, 0.20s, jumpsRemaining=1)
            r.active = false;
            r.visible = false;
            r.respawnTimer = 2.8f;
            m_hero.vy = kJumpVel;
            m_hero.jumpHoldTimer = kJumpHoldDuration;
            m_hero.onGround = false;
            m_hero.didDoubleJump = false;
            m_hero.jumpsRemaining = 1;
            SpawnBurst(r.CenterX(), r.CenterY(), 8, false);
            m_audio.PlaySoundEffect("baloon_pop");
            continue;
        }
        if (r.mech == MechType::Bubble) {
            // Exact ProcessCustom (0x5b720): Bubble captures & floats hero upward until Jump pops it
            if (m_hero.inBubbleRectIdx < 0) {
                m_hero.inBubbleRectIdx = (int)i;
                m_hero.vy = -70.0f;
                m_hero.jumpHoldTimer = -1.0f;
                m_hero.onGround = false;
                m_hero.didDoubleJump = false;
                m_hero.jumpsRemaining = 1;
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
                KillHero("bonus_ufo");
                return;
            }
            continue;
        }
        if (r.mech == MechType::Monster) {
            KillHero("teeth_monster");
            return;
        }
        if (r.kind == RectKind::Hazard) {
            if (r.mech == MechType::PendulumAxe && m_levelTime < 0.75f) continue;
            if (!HazardAabbHitsHero(r, m_hero.x1, m_hero.y1, m_hero.x2, m_hero.y2)) continue;
            const char* sfx = "death1";
            if (r.mech == MechType::Flamer || r.mech == MechType::LavaPillar) sfx = "death_fire";
            else if (r.mech == MechType::Bolter) sfx = "death_electric";
            KillHero(sfx);
            return;
        } else if (r.kind == RectKind::BouncePad) {
            m_hero.vy = -520.0f;
            m_hero.jumpHoldTimer = 0.12f;
            m_hero.onGround = false;
            m_hero.didDoubleJump = false;
            m_hero.jumpsRemaining = 1;
            m_audio.PlaySoundEffect("jump3");
        } else if (r.kind == RectKind::Portal && m_portalCooldown <= 0.0f) {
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
                const auto& dst = m_rects[(size_t)targetIdx];
                m_hero.x1 = dst.CenterX() - hw * 0.5f;
                m_hero.y1 = dst.CenterY() - hh * 0.5f;
                m_hero.x2 = m_hero.x1 + hw;
                m_hero.y2 = m_hero.y1 + hh;
                m_heroPrevX1 = m_hero.x1;
                m_heroPrevY1 = m_hero.y1;
                m_portalCooldown = 0.35f;
                SpawnBurst(r.CenterX(), r.CenterY(), 6, false);
                SpawnBurst(dst.CenterX(), dst.CenterY(), 6, false);
                m_audio.PlaySoundEffect("teleport_in");
                m_audio.PlaySoundEffect("teleport_out");
            }
        } else if (r.kind == RectKind::Collectible) {
            r.collected = true;
            m_collected++;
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
            float hw = m_hero.Width();
            float rSq = 1024.0f * 0.6f + hw * hw;
            if (dx * dx + dy * dy < rSq) {
                r.doorTriggered = true;
                r.doorAnimFrame = 0.0f;
                m_levelComplete = true;
                m_completeTimer = 0.0f;
                m_audio.PlaySoundEffect("level_finished");
                return;
            }
        }
    }

    if (m_hero.y1 > m_worldBottom + 200.0f) {
        KillHero("character_fall1");
    }
}

void World::Draw(bool debugOverlay) {
    // 1. Background fills 480x320 screen
    WinPlatform::SetOrthoProjection(480.0f, 320.0f);
    if (m_bgTex.id) {
        WinPlatform::DrawTexturedQuad(
            m_bgTex.id, 0.0f, 0.0f, 480.0f, 320.0f,
            0.0f, 0.0f, 1.0f, 1.0f, {1.0f, 1.0f, 1.0f, 1.0f});
    }

    // 2. World objects drawn at exact DrawQuestMode GlScale(0.7, 0.7) with high-refresh interpolation
    WinPlatform::SetOrthoProjection(480.0f / kCameraZoom, 320.0f / kCameraZoom);
    for (const auto& r : m_rects) {
        r.Draw(m_atlases, m_camX, m_camY, m_globalTime, debugOverlay, m_renderAlpha);
    }

    // Draw Laser beams
    for (const auto& lb : m_lasers) {
        float dx = lb.x2 - lb.x1;
        float dy = lb.y2 - lb.y1;
        float len = std::hypot(dx, dy);
        if (len < 1.0f) continue;
        float cx = (lb.x1 + lb.x2) * 0.5f - m_camX;
        float cy = (lb.y1 + lb.y2) * 0.5f - m_camY;
        float ang = std::atan2(dy, dx) * kRadToDeg;
        if (lb.warning) {
            WinPlatform::DrawRotatedQuad(cx, cy, len, 2.0f, ang, {1.0f, 0.35f, 0.25f, 0.55f});
        } else if (lb.active) {
            WinPlatform::DrawRotatedQuad(cx, cy, len, 10.0f, ang, {1.0f, 0.15f, 0.15f, 0.55f});
            WinPlatform::DrawRotatedQuad(cx, cy, len, 4.0f, ang, {1.0f, 0.95f, 0.85f, 0.95f});
        }
    }

    // Draw Projectiles (interpolated for smooth high-refresh motion)
    for (const auto& p : m_projectiles) {
        float px = p.prevX + (p.x - p.prevX) * m_renderAlpha;
        float py = p.prevY + (p.y - p.prevY) * m_renderAlpha;
        float ang = std::atan2(p.vy, p.vx) * kRadToDeg;
        if (m_atlases.FindSprite(p.sprite) || m_atlases.LoadStandalone("images/" + p.sprite + ".png")) {
            m_atlases.DrawSpriteCentered(p.sprite, px - m_camX, py - m_camY, 0.5f, 0.5f, ang);
        } else {
            WinPlatform::DrawQuad(px - p.radius - m_camX, py - p.radius - m_camY,
                                  p.radius * 2.0f, p.radius * 2.0f, {1.0f, 0.55f, 0.15f, 1.0f});
        }
    }

    // Particles
    for (const auto& p : m_particles) {
        float alpha = std::max(0.0f, std::min(1.0f, p.life / p.maxLife));
        m_atlases.DrawSpriteCentered(p.sprite, p.x - m_camX, p.y - m_camY,
                                     p.scale, p.scale, 0.0f, {1, 1, 1, alpha});
    }

    // Draw Hero (interpolated between 60Hz physics steps; hidden while loaded inside HeroCannon)
    if (!m_hero.dead && m_hero.inCannonRectIdx < 0) {
        float hx1 = m_hero.x1;
        float hy1 = m_hero.y1;
        if (std::fabs(m_hero.x1 - m_heroPrevX1) < 80.0f && std::fabs(m_hero.y1 - m_heroPrevY1) < 80.0f) {
            hx1 = m_heroPrevX1 + (m_hero.x1 - m_heroPrevX1) * m_renderAlpha;
            hy1 = m_heroPrevY1 + (m_hero.y1 - m_heroPrevY1) * m_renderAlpha;
        }
        float hcx = hx1 + m_hero.Width() * 0.5f - m_camX;
        float hcy = hy1 + m_hero.Height() * 0.5f - m_camY;
        std::string heroSprite = "hero_stay_std_01";
        bool flip = !m_hero.facingRight;
        float heroScale = m_hero.isMini ? 0.35f : 0.5f;
        bool onSurface = m_hero.onGround || m_hero.onCeiling;
        float sy = (m_hero.onCeiling || (m_hero.onCeilingFrames > 0 && m_hero.surfaceYDir < 0)) ? -heroScale : heroScale;
        if (sy < 0.0f) hcy += (m_hero.isMini ? 2.0f : 3.0f);
        else if (m_hero.onGround) hcy -= (m_hero.isMini ? 1.0f : 2.0f);

        if (m_levelComplete) {
            int f = std::min(17, (int)(m_completeTimer * 18.0f) + 1);
            char buf[32]; std::snprintf(buf, sizeof(buf), "hero_door_exit_%02d", f);
            heroSprite = buf;
            sy = heroScale;
        } else if (!onSurface) {
            sy = heroScale;
            if (m_hero.onWallFrames > 0) {
                if (m_hero.wallHitTimer > 0.0f) {
                    int f = std::min(4, (int)((0.12f - m_hero.wallHitTimer) * 34.0f) + 1);
                    char buf[32]; std::snprintf(buf, sizeof(buf), "hero_wall_left_shlepok_%02d", f);
                    heroSprite = buf;
                } else {
                    int f = (int)(m_heroAnimTimer * 12.0f) % 5 + 1;
                    char buf[32]; std::snprintf(buf, sizeof(buf), "hero_wall_left_%02d", f);
                    heroSprite = buf;
                }
                flip = (m_hero.lastWallNormal < 0);
            } else if (m_hero.didDoubleJump) {
                int f = (int)(m_heroAnimTimer * 24.0f) % 12 + 1;
                char buf[32]; std::snprintf(buf, sizeof(buf), "hero_salto_%02d", f);
                heroSprite = buf;
            } else {
                int f = (int)(m_heroAnimTimer * 14.0f) % 4 + 1;
                char buf[32]; std::snprintf(buf, sizeof(buf), "hero_fly_%02d", f);
                heroSprite = buf;
            }
        } else if (m_hero.landAnimTimer > 0.0f && std::fabs(m_hero.vx) < 80.0f) {
            int f = std::min(5, (int)((0.11f - m_hero.landAnimTimer) * 45.0f) + 1);
            char buf[32]; std::snprintf(buf, sizeof(buf), "hero_shlepok_%02d", f);
            heroSprite = buf;
        } else if (std::fabs(m_hero.vx) > 240.0f) {
            int f = (int)(m_heroAnimTimer * 18.0f) % 4 + 1;
            char buf[32]; std::snprintf(buf, sizeof(buf), "hero_go_fast_%02d", f);
            heroSprite = buf;
        } else if (std::fabs(m_hero.vx) > 20.0f) {
            int f = (int)(m_heroAnimTimer * 16.0f) % 7 + 1;
            char buf[32]; std::snprintf(buf, sizeof(buf), "hero_go_normal_%02d", f);
            heroSprite = buf;
        } else {
            int f = (int)(m_heroAnimTimer * 10.0f) % 14 + 1;
            char buf[32]; std::snprintf(buf, sizeof(buf), "hero_stay_std_%02d", f);
            heroSprite = buf;
        }

        if (m_isMiniGame) {
            m_atlases.DrawSpriteCentered("2x_hidgame_hero_b_boo", hcx, hcy, 0.34f, 0.34f, m_miniGameAngle);
            m_atlases.DrawSpriteCentered("2x_hidgame_hero_b_boo_eye", hcx, hcy, 0.34f, 0.34f, m_miniGameAngle);
        } else {
            float sx = flip ? -heroScale : heroScale;
            m_atlases.DrawSpriteCentered(heroSprite, hcx, hcy, sx, sy);
        }

        if (debugOverlay) {
            WinPlatform::DrawQuad(m_hero.x1 - m_camX, m_hero.y1 - m_camY,
                                  m_hero.Width(), m_hero.Height(), {0.2f, 1.0f, 1.0f, 0.35f});
        }
    }

    if (m_isMiniGame) {
        float groundY = 5040.0f - m_camY;
        WinPlatform::DrawQuad(0.0f, groundY, 480.0f / kCameraZoom, 400.0f, {0.06f, 0.08f, 0.14f, 0.92f});
        float startX = std::floor((m_camX - 240.0f) / 480.0f) * 480.0f;
        for (float gx = startX; gx < m_camX + 480.0f / kCameraZoom + 480.0f; gx += 480.0f) {
            m_atlases.DrawSpriteCentered("2x_hidgame_line", gx - m_camX + 240.0f, groundY, 0.5f, 0.5f);
        }
    }

    // 3. Restore 480x320 for HUD/UI
    WinPlatform::SetOrthoProjection(480.0f, 320.0f);

    if (m_isMiniGame) {
        m_font.Render(166.0f, 8.0f, "THE POSSIBLE GAME", 0.30f, {1.0f, 0.96f, 0.55f, 1.0f});
        if (m_miniGameBannerY > -49.0f) {
            char dBuf[32];
            std::snprintf(dBuf, sizeof(dBuf), "DEATHS: %d", m_deaths);
            m_font.Render(14.0f, 28.0f + m_miniGameBannerY, dBuf, 0.28f, {1.0f, 0.85f, 0.40f, 1.0f});
        }
        if (m_miniGameVictory) {
            float alpha = std::min(1.0f, m_miniGameVictoryBlend / 255.0f);
            WinPlatform::DrawQuad(0.0f, 0.0f, 480.0f, 320.0f, {0.0f, 0.0f, 0.0f, alpha});
            m_font.Render(198.0f, 148.0f, "VICTORY!", 0.55f, {1.0f, 0.95f, 0.30f, 1.0f});
        }
    }

    // Golden "SECRET ITEM FOUND!" floating toast banner
    if (m_secretToastTimer > 0.0f) {
        float alpha = std::min(1.0f, m_secretToastTimer * 1.5f);
        WinPlatform::DrawQuad(118.0f, 32.0f, 244.0f, 32.0f, {0.10f, 0.08f, 0.02f, 0.85f * alpha});
        WinPlatform::DrawQuad(118.0f, 32.0f, 244.0f, 2.0f, {1.0f, 0.86f, 0.22f, alpha});
        WinPlatform::DrawQuad(118.0f, 62.0f, 244.0f, 2.0f, {1.0f, 0.86f, 0.22f, alpha});
        if (!m_secretToastSprite.empty() && m_atlases.FindSprite(m_secretToastSprite)) {
            m_atlases.DrawSpriteCentered(m_secretToastSprite, 138.0f, 48.0f, 0.42f, 0.42f, 0.0f, {1, 1, 1, alpha});
        }
        m_font.Render(160.0f, 41.0f, "SECRET ITEM FOUND!", 0.34f, {1.0f, 0.92f, 0.30f, alpha});
    }
}
