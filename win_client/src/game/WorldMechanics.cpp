#include "game/WorldInternal.h"
using namespace WorldDetail;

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

    struct BeamTask { float x, y, dx, dy; int skipUid; int depth; };
    BeamTask queue[16];
    int qHead = 0, qTail = 0;
    queue[qTail++] = { ox, oy, dx, dy, -1, 0 };

    while (qHead < qTail) {
        const BeamTask cur = queue[qHead++];
        float cx = cur.x, cy = cur.y, cdx = cur.dx, cdy = cur.dy;
        int skipUid = cur.skipUid;
        int depth = cur.depth;

        for (int bounce = depth; bounce < 8; ++bounce) {
            float bestT = maxDist;
            int hitKind = 0; // 0=solid/max, 1=mirror, 2=portal, 3=receiver, 4=splitPrism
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
                    const float nx = -std::sin(ang);
                    const float ny = std::cos(ang);
                    if (std::fabs(cdx * nx + cdy * ny) < 0.18f) continue;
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
                } else if (r.typeId == InkTid::kSplitPrism) {
                    float t = 0.0f;
                    if (rayBoxHit(cx, cy, cdx, cdy, bestT, r.x1 + 3.0f, r.y1 + 3.0f, r.x2 - 3.0f, r.y2 - 3.0f, t)) {
                        bestT = t;
                        hitKind = 4;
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
            if (hitKind == 4 && hitIdx < m_rects.size()) {
                auto& sp = m_rects[hitIdx];
                if (firing) sp.mechOn = true;
                const int mode = ((int)std::round(sp.param1)) & 3;
                float d1x = 0.0f, d1y = -1.0f, d2x = 0.0f, d2y = 1.0f;
                if (mode == 1)      { d1x = -1.0f; d1y = 0.0f;  d2x = 1.0f; d2y = 0.0f; }
                else if (mode == 2) { d1x =  1.0f; d1y = 0.0f;  d2x = 0.0f; d2y = -1.0f; }
                else if (mode == 3) { d1x =  1.0f; d1y = 0.0f;  d2x = 0.0f; d2y = 1.0f; }
                if (bounce + 1 < 8) {
                    if (qTail < 16) queue[qTail++] = { sp.CenterX(), sp.CenterY(), d1x, d1y, sp.uid, bounce + 1 };
                    if (qTail < 16) queue[qTail++] = { sp.CenterX(), sp.CenterY(), d2x, d2y, sp.uid, bounce + 1 };
                }
                break;
            }
            break;
        }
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
        } else if (r.typeId == InkTid::kResonanceBell) {
            if (r.portalCooldown > 0.0f && r.param1 >= 0.5f) {
                const int ch = std::max(1, std::min(15, (int)std::round(r.param1)));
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

void World::TriggerResonanceBellRing(GameRect& r) {
    r.mechTimer = 0.65f;
    r.portalCooldown = 2.4f;
    m_ink.yinYangPhase ^= 1;
    const float bellRad = (r.param2 > 40.0f) ? r.param2 : 185.0f;
    // Shatter any fragile wood screens inside the sonic resonance radius!
    for (size_t si : m_solidIndices) {
        auto& sr = m_rects[si];
        if (!sr.active || sr.typeId != 15) continue;
        if (std::hypot(sr.CenterX() - r.centerX, sr.CenterY() - r.centerY) <= bellRad) {
            sr.active = false;
            sr.visible = false;
            sr.isSolid = false;
            SpawnBrickDebris(sr);
        }
    }
    // Signature Boss #13 counter: ringing an Arena Bell shatters Mirror-Blade Saint's ResonantBarrier!
    if (m_ink.boss.active && m_ink.boss.bossType == 12 &&
        m_ink.boss.state == InkBossState::ResonantBarrier) {
        for (int li = 0; li < 6; ++li) m_ink.boss.lines[li].active = false;
        m_ink.boss.state = InkBossState::Stagger;
        m_ink.boss.stateTimer = 1.45f;
        SpawnInkBurstFx(m_ink.boss.x, m_ink.boss.y, 92.0f, { 1.0f, 0.88f, 0.34f, 1.0f });
        DamageInkBoss(m_ink.boss.x, m_ink.boss.y, true);
    }
    SpawnInkBurstFx(r.CenterX(), r.CenterY(), 72.0f, { 1.0f, 0.86f, 0.28f, 1.0f });
    if (m_vfxEnabled || m_ink.active) {
        TriggerShockwave(r.CenterX(), r.CenterY(), 0.44f, 0.34f, { 1.0f, 0.86f, 0.28f, 1.0f });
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

void World::TriggerDirectionalPunch(float dirX, float dirY, float strength) {
    const float len = std::hypot(dirX, dirY);
    const float nx = (len > 1e-4f) ? (dirX / len) : (m_hero.facingRight ? 1.0f : -1.0f);
    const float ny = (len > 1e-4f) ? (dirY / len) : 0.0f;
    constexpr float kMaxOffset = 12.0f;
    m_camPunchX = std::max(-kMaxOffset, std::min(kMaxOffset, m_camPunchX + nx * strength));
    m_camPunchY = std::max(-kMaxOffset, std::min(kMaxOffset, m_camPunchY + ny * strength));
    m_camPunchVx = std::max(-260.0f, std::min(260.0f, m_camPunchVx + nx * strength * 12.0f));
    m_camPunchVy = std::max(-260.0f, std::min(260.0f, m_camPunchVy + ny * strength * 12.0f));
}

void World::UpdateCamPunchSpring(float dt) {
    if (std::fabs(m_camPunchX) < 1e-4f && std::fabs(m_camPunchY) < 1e-4f &&
        std::fabs(m_camPunchVx) < 1e-3f && std::fabs(m_camPunchVy) < 1e-3f) {
        m_camPunchX = 0.0f;
        m_camPunchY = 0.0f;
        m_camPunchVx = 0.0f;
        m_camPunchVy = 0.0f;
        return;
    }
    constexpr float kStiff = 24.0f * 24.0f;
    constexpr float kDamp = 2.0f * 0.82f * 24.0f;
    float rem = std::min(dt, 0.05f);
    while (rem > 1e-5f) {
        const float h = std::min(rem, 0.008f);
        rem -= h;
        const float ax = -kStiff * m_camPunchX - kDamp * m_camPunchVx;
        const float ay = -kStiff * m_camPunchY - kDamp * m_camPunchVy;
        m_camPunchVx += ax * h;
        m_camPunchVy += ay * h;
        m_camPunchX += m_camPunchVx * h;
        m_camPunchY += m_camPunchVy * h;
    }
    if (std::fabs(m_camPunchX) < 0.02f && std::fabs(m_camPunchVx) < 0.4f) {
        m_camPunchX = 0.0f;
        m_camPunchVx = 0.0f;
    }
    if (std::fabs(m_camPunchY) < 0.02f && std::fabs(m_camPunchVy) < 0.4f) {
        m_camPunchY = 0.0f;
        m_camPunchVy = 0.0f;
    }
}

void World::SpawnInkCleave(float wx, float wy, float angleRad, bool heavy) {
    if (!m_ink.active) return;
    if (m_ink.cleaves.size() >= 16) {
        m_ink.cleaves.erase(m_ink.cleaves.begin());
    }
    InkGameplayState::InkCleaveFx cl;
    cl.x = wx;
    cl.y = wy;
    cl.angleRad = angleRad;
    cl.maxLife = heavy ? 0.19f : 0.14f;
    cl.life = cl.maxLife;
    cl.heavy = heavy;
    m_ink.cleaves.push_back(cl);
}

void World::SpawnDirectionalInkSparks(float wx, float wy, float dirX, float dirY, int count, bool golden) {
    const float len = std::hypot(dirX, dirY);
    const float fx = (len > 1e-4f) ? (dirX / len) : (m_hero.facingRight ? 1.0f : -1.0f);
    const float fy = (len > 1e-4f) ? (dirY / len) : 0.0f;
    const float baseAngle = std::atan2(fy, fx);
    for (int k = 0; k < count; ++k) {
        if (m_inkMarks.size() >= 160) m_inkMarks.erase(m_inkMarks.begin());
        InkMark sp;
        const bool isStreak = (k < (count * 2) / 3);
        sp.kind = isStreak ? 2 : 4;
        const bool forwardCone = ((k % 4) != 3);
        const float spread = forwardCone ? RandRange(-0.58f, 0.58f) : RandRange(-1.25f, 1.25f);
        const float ang = baseAngle + spread;
        const float spd = isStreak ? RandRange(240.0f, 440.0f) : RandRange(175.0f, 340.0f);
        sp.x = wx + std::cos(ang) * RandRange(2.0f, 7.0f);
        sp.y = wy + std::sin(ang) * RandRange(2.0f, 7.0f);
        sp.vx = std::cos(ang) * spd;
        sp.vy = std::sin(ang) * spd - (isStreak ? 0.0f : RandRange(20.0f, 75.0f));
        sp.w = isStreak ? RandRange(12.0f, 22.0f) : RandRange(4.2f, 8.2f);
        sp.h = isStreak ? RandRange(2.0f, 3.6f) : RandRange(2.2f, 3.8f);
        sp.angleDeg = ang * kRadToDeg;
        sp.maxLife = isStreak ? RandRange(0.11f, 0.20f) : RandRange(0.22f, 0.38f);
        sp.life = sp.maxLife;
        sp.growT = 0.02f;
        if (golden) {
            const int mod = k % 3;
            sp.color = (mod == 0) ? Color4{ 1.0f, 0.94f, 0.52f, 0.98f }
                     : ((mod == 1) ? Color4{ 0.98f, 0.24f, 0.14f, 0.96f }
                                   : Color4{ 0.22f, 0.96f, 1.0f, 0.96f });
        } else {
            sp.color = (k & 1) ? Color4{ 0.98f, 0.92f, 0.72f, 0.94f }
                               : Color4{ 0.08f, 0.09f, 0.09f, 0.92f };
        }
        m_inkMarks.push_back(sp);
    }
}

void World::UpdateSpatialAudioState() {
    const float camZoomA = GetEffectiveZoom();
    const float aViewW = WinPlatform::GetBaseVirtualWidth() / camZoomA;
    const float aViewH = WinPlatform::GetBaseVirtualHeight() / camZoomA;
    m_audio.SetListenerPosition(m_camX + aViewW * 0.5f, m_camY + aViewH * 0.5f, 460.0f);
    float lp = 0.0f;
    if (m_hero.inWater || (m_ink.active && m_ink.mood == 11)) {
        lp = 0.70f;
    } else if (m_timeSlowTimer > 0.0f) {
        lp = 0.52f;
    }
    float rev = 0.0f;
    if (m_ink.active && (m_ink.mood == 9 || m_ink.mood == 11 || m_ink.mood == 13)) {
        rev = 0.36f;
    }
    m_audio.SetEnvironmentFilter(lp, rev);
}

void World::Update(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld,
                   bool specialPressed, bool attackPressed, float attackAngleRad, bool attackHasAngle,
                   float peekX, float peekY) {
    // Latch jumpPressed, specialPressed & attackPressed BEFORE hitstop and fixed-step accumulator so inputs are never dropped!
    if (!m_hero.dead && !m_levelComplete) {
        if (jumpPressed) {
            m_queuedJumpPress = true;
        }
        if (specialPressed) {
            m_queuedSpecialPress = true;
            if (m_ink.active) {
                m_ink.dashBufferTimer = 0.115f;
            }
        }
        if (attackPressed) {
            m_ink.queuedAttackPress = true;
            m_ink.queuedAttackAngle = attackAngleRad;
            m_ink.queuedAttackHasAngle = attackHasAngle;
            if (m_ink.active) {
                m_ink.slashBufferTimer = 0.115f;
                m_ink.bufferedSlashAngle = attackAngleRad;
                m_ink.bufferedSlashHasAngle = attackHasAngle;
            }
        }
    }

    // Boss Kill Climax real-time countdown -> triggers Ultimate Gold Seal clear screen
    if (m_ink.active && m_ink.boss.active && m_ink.boss.state == InkBossState::Dying) {
        m_ink.boss.killFlashTimer = std::max(0.0f, m_ink.boss.killFlashTimer - dt);
        if (m_ink.boss.delayedHpHold > 0.0f) {
            m_ink.boss.delayedHpHold = std::max(0.0f, m_ink.boss.delayedHpHold - dt);
        } else if (m_ink.boss.delayedHp > 0.0f) {
            m_ink.boss.delayedHp = std::max(0.0f, m_ink.boss.delayedHp - std::max(4.0f, m_ink.boss.delayedHp * 6.0f) * dt);
        }
        UpdateCamPunchSpring(dt);
        if (m_shakeTimer > 0.0f) {
            m_shakeTimer = std::max(0.0f, m_shakeTimer - dt);
            if (m_shakeTimer <= 0.0f) m_shakeMag = 0.0f;
        }
        if (m_ink.impactFrameTimer > 0.0f) {
            m_ink.impactFrameTimer = std::max(0.0f, m_ink.impactFrameTimer - dt);
        }
        for (size_t i = 0; i < m_ink.cleaves.size();) {
            m_ink.cleaves[i].life -= dt;
            if (m_ink.cleaves[i].life <= 0.0f) {
                m_ink.cleaves[i] = m_ink.cleaves.back();
                m_ink.cleaves.pop_back();
                continue;
            }
            ++i;
        }
        m_inkRenderer.UpdateCutFoliageParticles(dt);
        UpdateInkCombatIntensity(dt);
        UpdateSpatialAudioState();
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
        UpdateCamPunchSpring(dt);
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
        if (m_ink.impactFrameTimer > 0.0f) {
            m_ink.impactFrameTimer = std::max(0.0f, m_ink.impactFrameTimer - dt);
        }
        for (size_t i = 0; i < m_ink.cleaves.size();) {
            m_ink.cleaves[i].life -= dt * 0.45f;
            if (m_ink.cleaves[i].life <= 0.0f) {
                m_ink.cleaves[i] = m_ink.cleaves.back();
                m_ink.cleaves.pop_back();
                continue;
            }
            ++i;
        }
        const float curZoom = GetEffectiveZoom();
        if (m_prevEffectiveZoom > 0.01f && std::fabs(curZoom - m_prevEffectiveZoom) > 0.0001f) {
            const float bW = WinPlatform::GetBaseVirtualWidth();
            const float bH = WinPlatform::GetBaseVirtualHeight();
            m_camX += (bW / m_prevEffectiveZoom - bW / curZoom) * 0.5f;
            m_camY += (bH / m_prevEffectiveZoom - bH / curZoom) * 0.5f;
        }
        m_prevEffectiveZoom = curZoom;
        UpdateSpatialAudioState();
        return;
    }

    if (m_inkWipeTimer > 0.0f) {
        m_inkWipeTimer = std::max(0.0f, m_inkWipeTimer - dt);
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
    UpdateCamPunchSpring(dt);
    if (m_shakeTimer > 0.0f) {
        m_shakeTimer = std::max(0.0f, m_shakeTimer - dt);
        if (m_shakeTimer <= 0.0f) m_shakeMag = 0.0f;
    }
    if (m_hitFlashTimer > 0.0f) {
        m_hitFlashTimer = std::max(0.0f, m_hitFlashTimer - dt);
    }
    if (m_ink.impactFrameTimer > 0.0f) {
        m_ink.impactFrameTimer = std::max(0.0f, m_ink.impactFrameTimer - dt);
    }
    if (m_ink.dashFlash > 0.0f) {
        m_ink.dashFlash = std::max(0.0f, m_ink.dashFlash - dt * 5.2f);
    }
    if (m_ink.parryFlash > 0.0f) {
        m_ink.parryFlash = std::max(0.0f, m_ink.parryFlash - dt * 4.8f);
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
    for (size_t i = 0; i < m_ink.cleaves.size();) {
        m_ink.cleaves[i].life -= simDt;
        if (m_ink.cleaves[i].life <= 0.0f) {
            m_ink.cleaves[i] = m_ink.cleaves.back();
            m_ink.cleaves.pop_back();
            continue;
        }
        ++i;
    }
    if (m_ink.active) {
        m_inkRenderer.UpdateCutFoliageParticles(simDt);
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
        UpdateSpatialAudioState();
        return;
    }

    if (m_hero.dead) {
        m_hero.deadTimer -= dt;
        m_hero.deathAnimFrame += 30.0f * dt;
        UpdateSpatialAudioState();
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
        // Steps inputVx by +/-90 px/s per frame in Classic (100% untouched); in Cyber-Ink uses snappy 185 px/s + instant turnaround.
        const float maxRun = kMaxRunSpeed * cspec.speedMul * m_tuning.runSpeedMul;
        const float dpadAccel = (m_ink.active ? 185.0f : kDpadAccelPerFrame) * std::max(1.0f, m_tuning.runSpeedMul);
        if (!m_isMiniGame && m_hero.inCannonRectIdx < 0) {
            auto emitSkidBrakePuff = [&](float brakeDir) {
                for (int k = 0; k < 2; ++k) {
                    if (m_inkMarks.size() >= 160) m_inkMarks.erase(m_inkMarks.begin());
                    InkMark sp;
                    sp.kind = 0;
                    sp.x = m_hero.CenterX() + brakeDir * RandRange(2.0f, 6.0f);
                    sp.y = (m_hero.onCeiling ? m_hero.y1 : m_hero.y2) - (m_hero.onCeiling ? -1.0f : 1.0f);
                    sp.vx = brakeDir * RandRange(45.0f, 105.0f);
                    sp.vy = (m_hero.onCeiling ? 1.0f : -1.0f) * RandRange(28.0f, 68.0f);
                    sp.w = RandRange(2.8f, 5.2f);
                    sp.h = RandRange(1.8f, 3.2f);
                    sp.angleDeg = RandRange(0.0f, 180.0f);
                    sp.life = sp.maxLife = RandRange(0.22f, 0.36f);
                    sp.growT = 0.04f;
                    sp.color = { 0.09f, 0.10f, 0.10f, 0.78f };
                    m_inkMarks.push_back(sp);
                }
            };
            const bool onSurfSkid = (m_hero.onGround || m_hero.onCeiling);
            if (moveLeft && !moveRight) {
                if (m_ink.active && onSurfSkid && m_hero.vx > 160.0f) {
                    m_ink.skidTimer = 0.14f;
                    emitSkidBrakePuff(1.0f);
                }
                m_hero.inputActive = true;
                m_hero.facingRight = false;
                if (m_ink.active && m_hero.inputVx > 0.0f) m_hero.inputVx = 0.0f;
                m_hero.inputVx = std::max(-maxRun, m_hero.inputVx - dpadAccel);
            } else if (moveRight && !moveLeft) {
                if (m_ink.active && onSurfSkid && m_hero.vx < -160.0f) {
                    m_ink.skidTimer = 0.14f;
                    emitSkidBrakePuff(-1.0f);
                }
                m_hero.inputActive = true;
                m_hero.facingRight = true;
                if (m_ink.active && m_hero.inputVx < 0.0f) m_hero.inputVx = 0.0f;
                m_hero.inputVx = std::min(maxRun, m_hero.inputVx + dpadAccel);
            } else {
                if (m_ink.active && onSurfSkid && std::fabs(m_hero.vx) > 160.0f && m_ink.skidTimer <= 0.02f) {
                    m_ink.skidTimer = 0.14f;
                    emitSkidBrakePuff(m_hero.vx > 0.0f ? 1.0f : -1.0f);
                }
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
    if (m_ink.active) {
        if (m_ink.slashBufferTimer > 0.0f) {
            m_ink.slashBufferTimer = std::max(0.0f, m_ink.slashBufferTimer - dt);
        }
        if (m_ink.dashBufferTimer > 0.0f) {
            m_ink.dashBufferTimer = std::max(0.0f, m_ink.dashBufferTimer - dt);
        }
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
    if (m_ink.active) {
        // Wave 4 Smart Action Camera (strictly Cyber-Ink only; Classic camera remains 100% untouched!)
        // 1. Directional Look-Ahead (zero micro-tap jitter: engages at |vx| > 110 or while dashing)
        const float effVx = m_hero.vx + m_hero.dashVx;
        float targetLookX = 0.0f;
        if (m_ink.dashTimer > 0.0f) {
            targetLookX = (m_ink.dashDir >= 0.0f ? 1.0f : -1.0f) * 54.0f;
        } else if (std::fabs(effVx) > 110.0f) {
            targetLookX = (effVx > 0.0f ? 1.0f : -1.0f) * 38.0f;
        }
        const float lookRate = (std::fabs(targetLookX) > 1.0f) ? 6.8f : 5.2f;
        m_camLookAheadX += (targetLookX - m_camLookAheadX) * (1.0f - std::exp(-lookRate * dt));
        if (std::fabs(m_camLookAheadX) < 0.05f && std::fabs(targetLookX) < 0.01f) m_camLookAheadX = 0.0f;

        // 2. Boss Arena Dual-Focus Framing (70% Hero + 30% Boss center, clamped to +/-105 X / +/-45 Y)
        float tgtBossOffX = 0.0f;
        float tgtBossOffY = 0.0f;
        const bool bossFramed = (m_ink.boss.active && m_ink.boss.hp > 0 && m_ink.boss.state != InkBossState::Dying);
        if (bossFramed) {
            float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, bCY = m_ink.boss.y;
            GetInkBossHitbox(m_ink.boss, bx1, by1, bx2, by2, bCY);
            float focusBossX = (bx1 + bx2) * 0.5f;
            float focusBossY = bCY;
            if (m_ink.boss.bossType == 10 && m_ink.boss.mainHp > 0 && m_ink.boss.twinActive && m_ink.boss.twinHp > 0) {
                focusBossX = (m_ink.boss.x + m_ink.boss.twinX) * 0.5f;
                focusBossY = ((m_ink.boss.y - 22.0f) + m_ink.boss.twinY) * 0.5f;
            }
            const float maxSafeX = std::min(105.0f, viewW * 0.21f);
            const float maxSafeY = std::min(45.0f, viewH * 0.21f);
            tgtBossOffX = std::max(-maxSafeX, std::min(maxSafeX, (focusBossX - interpCX) * 0.30f));
            tgtBossOffY = std::max(-maxSafeY, std::min(maxSafeY, (focusBossY - interpCY) * 0.30f));
        }
        const float bossRate = bossFramed ? 6.0f : 8.5f;
        m_camBossFocusX += (tgtBossOffX - m_camBossFocusX) * (1.0f - std::exp(-bossRate * dt));
        m_camBossFocusY += (tgtBossOffY - m_camBossFocusY) * (1.0f - std::exp(-bossRate * dt));
        if (!bossFramed && std::fabs(m_camBossFocusX) < 0.05f) m_camBossFocusX = 0.0f;
        if (!bossFramed && std::fabs(m_camBossFocusY) < 0.05f) m_camBossFocusY = 0.0f;

        // 3. Puzzle / Exploration Peek Camera (active when nearly stationary on ground/ceiling)
        const bool canPeek = ((m_hero.onGround || m_hero.onCeiling) && std::fabs(m_hero.vx) < 20.0f &&
                              (std::fabs(peekX) > 0.1f || std::fabs(peekY) > 0.1f));
        const float clPeekX = std::max(-1.0f, std::min(1.0f, peekX));
        const float clPeekY = std::max(-1.0f, std::min(1.0f, peekY));
        const float tgtPeekX = canPeek ? (clPeekX * 115.0f) : 0.0f;
        const float tgtPeekY = canPeek ? (clPeekY * 80.0f) : 0.0f;
        const float peekRate = canPeek ? 8.0f : 12.0f;
        m_camPeekX += (tgtPeekX - m_camPeekX) * (1.0f - std::exp(-peekRate * dt));
        m_camPeekY += (tgtPeekY - m_camPeekY) * (1.0f - std::exp(-peekRate * dt));
        if (!canPeek && std::fabs(m_camPeekX) < 0.05f) m_camPeekX = 0.0f;
        if (!canPeek && std::fabs(m_camPeekY) < 0.05f) m_camPeekY = 0.0f;

        const float activeLookX = bossFramed ? (m_camLookAheadX * 0.45f) : m_camLookAheadX;
        const float activeLookY = std::max(-38.0f, std::min(38.0f, m_hero.vy * 0.08f));
        targetCamX = interpCX + activeLookX + m_camBossFocusX + m_camPeekX - viewW * 0.5f;
        targetCamY = interpCY + activeLookY + m_camBossFocusY + m_camPeekY - viewH * 0.5f;
    }
    float lerp = 1.0f - std::exp(-7.5f * dt);
    m_camX += (targetCamX - m_camX) * lerp;
    m_camY += (targetCamY - m_camY) * lerp;
    UpdateSpatialAudioState();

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
            !(r.typeId >= InkTid::kPogoSaw && r.typeId <= InkTid::kBoss13)) {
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
                if (m_vfxEnabled || m_ink.active) {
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
                    if (m_vfxEnabled || m_ink.active) {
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
        // Modular Puzzle Suite (tid 937..951)
        if (r.typeId == InkTid::kPrismMirror || r.typeId == InkTid::kYinYangStele || r.typeId == InkTid::kBoostRing) {
            if (r.mechTimer > 0.0f) r.mechTimer = std::max(0.0f, r.mechTimer - dt);
            continue;
        }
        if (r.typeId == InkTid::kSplitPrism) {
            if (r.mechTimer > 0.0f) r.mechTimer = std::max(0.0f, r.mechTimer - dt);
            r.mechOn = false; // Re-energized during TracePuzzleLaser if lit
            continue;
        }
        if (r.typeId == InkTid::kResonanceBell) {
            if (r.mechTimer > 0.0f) r.mechTimer = std::max(0.0f, r.mechTimer - dt);
            // Note: r.portalCooldown is already decremented once per substep in Pass 1!
            r.mechOn = (r.mechTimer > 0.0f || r.portalCooldown > 0.0f);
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
            r.typeId == InkTid::kGravityField || r.typeId == InkTid::kBoss12 || r.typeId == InkTid::kBoss13) {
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

                // Anti-crush gentle hero push-out if a falling/sliding block overlaps hero (gravity- & solid-aware MTV!)
                if (!m_hero.dead &&
                    Overlaps(m_hero.x1 + 1.0f, m_hero.y1 + 1.0f, m_hero.x2 - 1.0f, m_hero.y2 - 1.0f,
                             r.x1, r.y1, r.x2, r.y2)) {
                    const float hw = m_hero.Width();
                    const float hh = m_hero.Height();
                    const bool invertedGrav = inGravField || m_ink.gravityInverted || (m_hero.gravityDir < 0.0f);
                    auto isPushTargetClear = [&](float tx1, float ty1) -> bool {
                        for (size_t sj : m_solidIndices) {
                            const auto& s = m_rects[sj];
                            if (!s.active || !s.isSolid) continue;
                            if (Overlaps(tx1 + 1.5f, ty1 + 1.5f, tx1 + hw - 1.5f, ty1 + hh - 1.5f,
                                         s.x1, s.y1, s.x2, s.y2)) {
                                return false;
                            }
                        }
                        return true;
                    };
                    struct PushCand { float nx1, ny1, pen; };
                    const float penUp    = m_hero.y2 - r.y1;
                    const float penDown  = r.y2 - m_hero.y1;
                    const float penLeft  = m_hero.x2 - r.x1;
                    const float penRight = r.x2 - m_hero.x1;
                    PushCand cands[4] = {
                        { m_hero.x1, r.y1 - hh, invertedGrav ? (penUp + 12.0f) : penUp },
                        { m_hero.x1, r.y2,      invertedGrav ? penDown : (penDown + 12.0f) },
                        { r.x1 - hw, m_hero.y1, penLeft },
                        { r.x2,      m_hero.y1, penRight }
                    };
                    std::sort(cands, cands + 4, [](const PushCand& a, const PushCand& b) { return a.pen < b.pen; });
                    for (int c = 0; c < 4; ++c) {
                        if (isPushTargetClear(cands[c].nx1, cands[c].ny1)) {
                            m_hero.x1 = cands[c].nx1;
                            m_hero.y1 = cands[c].ny1;
                            m_hero.x2 = m_hero.x1 + hw;
                            m_hero.y2 = m_hero.y1 + hh;
                            break;
                        }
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
                        m_audio.PlaySoundEffectSpatial("ink_slash", r.centerX, r.centerY, 0.45f);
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
                    m_audio.PlaySoundEffectSpatial(sfx, r.centerX, r.centerY, 1.0f);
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
                    m_audio.PlaySoundEffectSpatial(m_ink.active ? "ink_clash" : "bonus_ufo", r.centerX, r.centerY, m_ink.active ? 0.45f : 1.0f);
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
                    m_audio.PlaySoundEffectSpatial("ink_slash", r.centerX, r.centerY, 0.45f);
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
        bool didSplit = false;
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
                            if (m_vfxEnabled || m_ink.active) TriggerShockwave(r.CenterX(), r.CenterY(), 0.36f, 0.26f, { 0.20f, 0.86f, 1.0f, 1.0f });
                            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.028f);
                            m_audio.PlaySoundEffectSpatial("ink_parry", r.CenterX(), r.CenterY(), 0.95f);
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
                            if (m_vfxEnabled || m_ink.active) TriggerShockwave(r.CenterX(), r.CenterY(), 0.42f, 0.30f, phCol);
                            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.028f);
                            m_audio.PlaySoundEffectSpatial("ink_parry", r.CenterX(), r.CenterY(), 0.92f);
                            remove = true;
                            break;
                        }
                    } else if (r.typeId == InkTid::kMeltChain && !r.buttonPressed) {
                        if (Overlaps(p.x - pr, p.y - pr, p.x + pr, p.y + pr,
                                     r.x1 - 4.0f, r.y1 - 4.0f, r.x2 + 4.0f, r.y2 + 4.0f)) {
                            r.buttonPressed = true;
                            r.mechTimer = 0.45f;
                            SpawnInkBurstFx(r.CenterX(), r.CenterY(), 52.0f, { 1.0f, 0.62f, 0.18f, 1.0f });
                            m_audio.PlaySoundEffectSpatial("ink_break", r.CenterX(), r.CenterY(), 0.85f);
                            remove = true;
                            break;
                        }
                    } else if (r.typeId == InkTid::kSplitPrism && p.portalCooldown <= 0.0f) {
                        if (Overlaps(p.x - pr, p.y - pr, p.x + pr, p.y + pr,
                                     r.x1 - 3.0f, r.y1 - 3.0f, r.x2 + 3.0f, r.y2 + 3.0f)) {
                            const int mode = ((int)std::round(r.param1)) & 3;
                            float d1x = 0.0f, d1y = -1.0f, d2x = 0.0f, d2y = 1.0f;
                            if (mode == 1)      { d1x = -1.0f; d1y = 0.0f;  d2x = 1.0f; d2y = 0.0f; }
                            else if (mode == 2) { d1x =  1.0f; d1y = 0.0f;  d2x = 0.0f; d2y = -1.0f; }
                            else if (mode == 3) { d1x =  1.0f; d1y = 0.0f;  d2x = 0.0f; d2y = 1.0f; }
                            const float spd = std::max(340.0f, p.speed);
                            const float scx = r.CenterX(), scy = r.CenterY();
                            // Spawn second split golden orb (guarded by 128 cap; push_back may invalidate p!)
                            if (m_projectiles.size() < 128) {
                                Projectile p2 = p;
                                p2.x = scx + d2x * 16.0f; p2.y = scy + d2y * 16.0f;
                                p2.prevX = scx; p2.prevY = scy;
                                p2.vx = d2x * spd; p2.vy = d2y * spd;
                                p2.speed = spd; p2.life = 2.4f; p2.portalCooldown = 0.25f;
                                m_projectiles.push_back(p2);
                            }
                            // Redirect current orb along branch 1 (re-fetch reference after push_back!)
                            Projectile& p1 = m_projectiles[i];
                            p1.x = scx + d1x * 16.0f; p1.y = scy + d1y * 16.0f;
                            p1.prevX = scx; p1.prevY = scy;
                            p1.vx = d1x * spd; p1.vy = d1y * spd;
                            p1.speed = spd; p1.life = 2.4f; p1.portalCooldown = 0.25f;
                            r.mechTimer = 0.30f;
                            SpawnInkBurstFx(scx, scy, 58.0f, { 1.0f, 0.88f, 0.34f, 1.0f });
                            m_audio.PlaySoundEffectSpatial("ink_parry", scx, scy, 0.92f);
                            didSplit = true;
                            break;
                        }
                    } else if (r.typeId == InkTid::kResonanceBell && r.mechTimer <= 0.15f) {
                        if (Overlaps(p.x - pr, p.y - pr, p.x + pr, p.y + pr,
                                     r.x1 - 4.0f, r.y1 - 4.0f, r.x2 + 4.0f, r.y2 + 4.0f)) {
                            TriggerResonanceBellRing(r);
                            m_audio.PlaySoundEffectSpatial("ink_parry", r.CenterX(), r.CenterY(), 0.96f);
                            remove = true;
                            break;
                        }
                    }
                }
            }
            if (didSplit) {
                ++i;
                continue;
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
                        if (m_vfxEnabled || m_ink.active) {
                            TriggerShockwave(r.CenterX(), r.CenterY(), 0.38f, 0.28f, { 1.0f, 0.84f, 0.28f, 1.0f });
                        }
                        if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.032f);
                        m_audio.PlaySoundEffectSpatial("ink_parry", r.CenterX(), r.CenterY(), 0.96f);
                        m_audio.PlaySoundEffectSpatial("ink_break", r.CenterX(), r.CenterY(), 0.86f);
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
                        m_audio.PlaySoundEffectSpatial("ink_parry", r.CenterX(), r.CenterY(), 0.90f);
                        m_audio.PlaySoundEffectSpatial("ink_break", r.CenterX(), r.CenterY(), 0.85f);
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
                        m_audio.PlaySoundEffectSpatial("ink_parry", r.CenterX(), r.CenterY(), 0.90f);
                        m_audio.PlaySoundEffectSpatial("ink_break", r.CenterX(), r.CenterY(), 0.85f);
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
                    m_audio.PlaySoundEffectSpatial("explosion", p.x, p.y, 1.0f);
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
                            m_audio.PlaySoundEffectSpatial("explosion", p.x, p.y, 1.0f);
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
    if (m_waterSim.HasPools()) {
        m_waterSim.Step(dt, m_globalTime);
    }

    UpdateMechanics(dt);
    UpdateProjectiles(dt);
    if (m_hero.dead) return;
    if (m_ink.active && m_ink.boss.active && m_ink.boss.state == InkBossState::Dying) return;

    const bool prevWater = m_hero.inWater;
    const float preWaterVy = m_hero.vy;
    const bool prevSlashing = (m_ink.slashTimer > 0.0f);

    UpdateHeroPhysics(dt, moveLeft, moveRight, jumpPressed, jumpHeld, specialPressed, attackPressed, attackAngleRad, attackHasAngle);
    if (m_ink.active) {
        UpdateInkSlash(dt, attackPressed, attackAngleRad, attackHasAngle);
        if (m_ink.boss.active) {
            UpdateInkBoss(dt);
            if (m_hero.dead) return;
        }
    }
    ResolveCollisions(dt, moveLeft, moveRight, jumpHeld);

    if (m_waterSim.HasPools()) {
        if (m_hero.inWater != prevWater) {
            const float rawImp = m_hero.inWater
                ? std::max(145.0f, std::min(280.0f, std::fabs(preWaterVy) * 0.72f))
                : -std::max(115.0f, std::min(220.0f, std::fabs(m_hero.vy) * 0.65f));
            m_waterSim.SplashAt(m_hero.CenterX(), m_hero.y2, 28.0f, rawImp, true);
        } else if (m_hero.inWater && std::fabs(m_hero.vx) > 40.0f) {
            m_waterSim.SplashAt(m_hero.CenterX(), m_hero.CenterY(), 16.0f,
                                (m_hero.vx > 0.0f ? 14.0f : -14.0f), false);
        }
        if (m_ink.active) {
            if (m_ink.dashTimer > 0.0f) {
                m_waterSim.ApplyAirWake(m_hero.CenterX(), m_hero.y2, m_ink.dashDir, 1.05f);
            }
            if (!prevSlashing && m_ink.slashTimer > 0.0f) {
                const float sdX = std::cos(m_ink.slashAngle);
                const float sdY = std::sin(m_ink.slashAngle);
                m_waterSim.ApplyAirWake(m_hero.CenterX() + sdX * 20.0f,
                                        m_hero.CenterY() + sdY * 14.0f,
                                        (sdX >= 0.0f) ? 1.0f : -1.0f, 1.35f);
            }
        }
    }

    if (m_hero.inUfoRectIdx >= 0 && m_hero.inUfoRectIdx < (int)m_rects.size()) {
        GameRect& u = m_rects[(size_t)m_hero.inUfoRectIdx];
        if (u.ufoState == 1) {
            u.SetPosition(m_hero.CenterX() - u.Width() * 0.5f, m_hero.CenterY() - u.Height() * 0.5f);
        }
    }
}

