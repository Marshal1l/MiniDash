#include "game/InkRendererInternal.h"
#include "engine/HgeFont.h"
#include "engine/Loc.h"
using namespace InkRendererDetail;


static void DrawBossHazardLineAnim(const InkBossHazardLine& ln, float camX, float camY, float globalTime,
                                   const Color4& warnCol, const Color4& outerCol, const Color4& coreCol) {
    if (!ln.active) return;
    const float x1 = ln.x1 - camX, y1 = ln.y1 - camY, x2 = ln.x2 - camX, y2 = ln.y2 - camY;
    const float len = std::hypot(x2 - x1, y2 - y1);
    const float ang = std::atan2(y2 - y1, x2 - x1) * kInkRadToDeg;
    const float mx = (x1 + x2) * 0.5f, my = (y1 + y2) * 0.5f;
    if (!ln.lethal) {
        const float u = std::max(0.0f, std::min(1.0f, 1.0f - ln.timer / std::max(0.01f, ln.maxTimer)));
        const float pulse = 0.62f + 0.38f * std::sin(globalTime * 30.0f);
        WinPlatform::DrawRotatedQuad(mx, my, len, 9.0f - 6.5f * u, ang,
                                     { warnCol.r, warnCol.g, warnCol.b, 0.18f + 0.20f * u });
        WinPlatform::DrawRotatedQuad(mx, my, len, 1.6f + 1.4f * u, ang,
                                     { warnCol.r, warnCol.g, warnCol.b, 0.55f + 0.40f * u * pulse });
        const float ds = 4.5f + 4.5f * u;
        WinPlatform::DrawRotatedQuad(x1, y1, ds, ds, 45.0f, { warnCol.r, warnCol.g, warnCol.b, 0.88f });
        WinPlatform::DrawRotatedQuad(x2, y2, ds, ds, 45.0f, { warnCol.r, warnCol.g, warnCol.b, 0.88f });
    } else {
        const float el = std::max(0.0f, ln.maxTimer - ln.timer);
        const float inSc = std::min(1.0f, el / 0.045f);
        const float outSc = std::min(1.0f, ln.timer / 0.11f);
        const float sc = inSc * outSc;
        WinPlatform::DrawRotatedQuad(mx, my, len, 13.5f * sc, ang, { 0.04f, 0.03f, 0.06f, 0.45f * outSc });
        WinPlatform::DrawRotatedQuad(mx, my, len, 11.0f * sc, ang, { outerCol.r, outerCol.g, outerCol.b, 0.78f * outSc });
        WinPlatform::DrawRotatedQuad(mx, my, len, 4.2f * sc, ang, { coreCol.r, coreCol.g, coreCol.b, 0.98f * outSc });
    }
}

static void DrawBossPillarAnim(const InkBossPillar& pl, float camX, float camY, float globalTime, bool isSteam) {
    if (!pl.active) return;
    const float px = pl.x - camX, py = pl.floorY - camY;
    const Color4 outer = isSteam ? Color4{ 1.0f, 0.46f, 0.12f, 1.0f } : Color4{ 0.94f, 0.18f, 0.62f, 1.0f };
    const Color4 core  = isSteam ? Color4{ 0.74f, 0.98f, 1.0f, 1.0f } : Color4{ 1.0f, 0.92f, 1.0f, 1.0f };
    if (!pl.lethal) {
        const float u = std::max(0.0f, std::min(1.0f, 1.0f - pl.timer / std::max(0.01f, pl.maxTimer)));
        const float pulse = 0.65f + 0.35f * std::sin(globalTime * 34.0f);
        const float grateW = pl.halfW * 2.0f * (0.45f + 0.55f * u);
        // Floor grate & glowing seal
        DrawInkSoftHalo(px, py - 4.0f, pl.halfW * (1.2f + 0.6f * u),
                        { outer.r, outer.g, outer.b, (0.28f + 0.28f * u) * pulse },
                        { outer.r, outer.g, outer.b, 0.0f }, 10);
        WinPlatform::DrawQuad(px - pl.halfW - 2.0f, py - 9.0f, pl.halfW * 2.0f + 4.0f, 9.0f, { 0.06f, 0.05f, 0.08f, 0.86f });
        WinPlatform::DrawQuad(px - grateW * 0.5f, py - 7.5f, grateW, 6.0f,
                              { outer.r, outer.g, outer.b, (0.58f + 0.38f * u) * pulse });
        // Rising segmented pre-jet guide column (balanced 0.26..0.44 alpha on dark backdrops)
        const float preH = pl.height * (0.18f + 0.32f * u);
        WinPlatform::DrawQuad(px - pl.halfW * 0.45f, py - preH, pl.halfW * 0.9f, preH,
                              { outer.r, outer.g, outer.b, (0.18f + 0.16f * u) * pulse });
        const float segStep = 24.0f;
        for (float sy = 16.0f; sy < preH; sy += segStep) {
            WinPlatform::DrawQuad(px - pl.halfW * 0.36f, py - sy - 9.0f, pl.halfW * 0.72f, 9.0f,
                                  { core.r, core.g, core.b, (0.26f + 0.18f * u) * pulse });
        }
        // Two rising spark diamonds signaling impending eruption
        for (int sp = 0; sp < 2; ++sp) {
            const float f = std::fmod(globalTime * 2.2f + (float)sp * 0.5f, 1.0f);
            const float sx = px + ((sp == 0) ? -pl.halfW * 0.35f : pl.halfW * 0.35f);
            WinPlatform::DrawRotatedQuad(sx, py - f * preH, 5.0f, 5.0f, 45.0f,
                                         { core.r, core.g, core.b, (1.0f - f) * 0.85f });
        }
    } else {
        const float el = std::max(0.0f, pl.maxTimer - pl.timer);
        const float rLin = std::min(1.0f, el / 0.11f);
        const float curH = pl.height * (1.0f - (1.0f - rLin) * (1.0f - rLin));
        const float fade = std::min(1.0f, pl.timer / 0.16f);
        const float wMul = 0.25f + 0.75f * fade;
        const float hw = pl.halfW * wMul;
        DrawInkSoftHalo(px, py - 10.0f, pl.halfW * 1.9f * wMul,
                        { outer.r, outer.g, outer.b, 0.42f * fade },
                        { outer.r, outer.g, outer.b, 0.0f }, 12);
        WinPlatform::DrawQuad(px - hw * 1.05f, py - curH, hw * 2.10f, curH, { 0.04f, 0.03f, 0.06f, 0.62f * fade });
        WinPlatform::DrawQuad(px - hw * 0.925f, py - curH, hw * 1.85f, curH, { outer.r, outer.g, outer.b, 0.84f * fade });
        WinPlatform::DrawQuad(px - hw * 0.45f, py - curH, hw * 0.90f, curH, { core.r, core.g, core.b, 0.96f * fade });
        // 2 animated rising pressure rings + rounded plume crest
        for (int ri = 0; ri < 2; ++ri) {
            const float rf = std::fmod(globalTime * 3.8f + (float)ri * 0.5f, 1.0f);
            WinPlatform::DrawQuad(px - hw * 1.18f, py - rf * curH - 3.0f, hw * 2.36f, 5.0f,
                                  { core.r, core.g, core.b, 0.62f * fade * (1.0f - rf * 0.5f) });
        }
        DrawInkCircleApprox(px, py - curH, hw * 2.0f, { outer.r, outer.g, outer.b, 0.88f * fade });
        DrawInkCircleApprox(px, py - curH, hw * 1.05f, { core.r, core.g, core.b, 0.95f * fade });
    }
}

void InkEngineRenderer::DrawInkBoss(const InkBossState& boss, float globalTime, float camX, float camY) const {
    if (!boss.active) return;

    // Physical Hit-Recoil + high-frequency impact tremor (offset strictly on Boss bodies, never independent projectiles!)
    const float mainTremorX = (boss.hitFlashTimer > 0.04f)
        ? (std::sin(globalTime * 195.0f) * 1.8f * std::min(1.0f, boss.hitFlashTimer / 0.16f)) : 0.0f;
    const float mainTremorY = (boss.hitFlashTimer > 0.04f)
        ? (std::cos(globalTime * 165.0f) * 1.1f * std::min(1.0f, boss.hitFlashTimer / 0.16f)) : 0.0f;
    const float recoilX = boss.hitRecoilX + mainTremorX;
    const float recoilY = boss.hitRecoilY + mainTremorY;
    const float twinTremorX = (boss.twinHitFlashTimer > 0.04f)
        ? (std::sin(globalTime * 205.0f + 1.3f) * 1.8f * std::min(1.0f, boss.twinHitFlashTimer / 0.16f)) : 0.0f;
    const float twinTremorY = (boss.twinHitFlashTimer > 0.04f)
        ? (std::cos(globalTime * 175.0f + 0.7f) * 1.1f * std::min(1.0f, boss.twinHitFlashTimer / 0.16f)) : 0.0f;
    const float twinRecX = boss.twinHitRecoilX + twinTremorX;
    const float twinRecY = boss.twinHitRecoilY + twinTremorY;

    // 0. Ground Contact Shadows beneath Boss bodies (including aerial Bosses & Stage 28 Twins)
    if (boss.state != InkBossState::Dying) {
        auto drawBossContactShadow = [&](float bwx, float bFootY, float maxDist, float halfW, float maxAlpha) {
            float floorY = 0.0f, edgeA = 0.0f, edgeB = 0.0f;
            if (!FindFloorBelow(bwx, bFootY, maxDist, floorY, &edgeA, &edgeB)) return;
            const float dist = std::max(0.0f, floorY - bFootY);
            const float t = std::max(0.0f, 1.0f - dist / maxDist);
            const float sy = floorY - camY + 0.5f;
            const float oHW = halfW * (0.58f + 0.42f * t);
            const float iHW = oHW * 0.60f;
            const float oH = 3.2f + 2.8f * t;
            const float sx1 = std::max(edgeA + 2.0f, bwx - oHW) - camX;
            const float sx2 = std::min(edgeB - 2.0f, bwx + oHW) - camX;
            if (sx2 > sx1 + 1.5f) {
                WinPlatform::DrawQuad(sx1, sy - oH * 0.5f, sx2 - sx1, oH,
                                      { 0.01f, 0.015f, 0.03f, maxAlpha * 0.55f * t * t });
            }
            const float ix1 = std::max(edgeA + 2.5f, bwx - iHW) - camX;
            const float ix2 = std::min(edgeB - 2.5f, bwx + iHW) - camX;
            if (ix2 > ix1 + 1.5f) {
                WinPlatform::DrawQuad(ix1, sy - oH * 0.34f, ix2 - ix1, oH * 0.68f,
                                      { 0.01f, 0.01f, 0.02f, maxAlpha * t * t });
            }
        };
        const bool aerialA = (boss.bossType == 1 || boss.bossType == 3 || boss.bossType == 5 ||
                              boss.bossType == 7 || boss.bossType == 11 || boss.bossType == 12 ||
                              (boss.bossType == 6 && boss.hp <= 5) ||
                              (boss.bossType == 9 && boss.hp <= 4));
        if (boss.bossType != 10 || boss.mainHp > 0) {
            const float hwA = (boss.bossType == 8 || boss.bossType == 9) ? 44.0f
                            : (boss.bossType == 6) ? 38.0f : 26.0f;
            drawBossContactShadow(boss.x, aerialA ? (boss.y + 24.0f) : boss.y,
                                  aerialA ? 260.0f : 180.0f, hwA, 0.62f);
        }
        if (boss.bossType == 10 && boss.twinActive && boss.twinHp > 0) {
            drawBossContactShadow(boss.twinX, boss.twinY + 18.0f, 260.0f, 22.0f, 0.54f);
        }
    }

    auto bladeScaleIn = [](float age, float dur) -> float {
        const float u = std::max(0.0f, std::min(1.0f, age / std::max(0.01f, dur)));
        return 0.22f + 0.78f * (1.0f - (1.0f - u) * (1.0f - u));
    };
    auto bladeFadeOut = [](float timer, float dur) -> float {
        return std::max(0.0f, std::min(1.0f, timer / std::max(0.01f, dur)));
    };
    auto drawParryTrail = [&](float bx, float by, float vx, float vy, float len, const Color4& col) {
        const float spd = std::hypot(vx, vy);
        if (spd < 1.0f) return;
        const float fx = vx / spd, fy = vy / spd;
        const float rx = -fy, ry = fx;
        WinPlatform::DrawTriangle(bx + rx * 9.0f, by + ry * 9.0f, { col.r, col.g, col.b, 0.90f },
                                  bx - rx * 9.0f, by - ry * 9.0f, { col.r, col.g, col.b, 0.90f },
                                  bx - fx * len, by - fy * len, { 1.0f, 0.92f, 0.36f, 0.0f });
        WinPlatform::DrawTriangle(bx + rx * 4.0f, by + ry * 4.0f, { 1.0f, 1.0f, 0.96f, 0.95f },
                                  bx - rx * 4.0f, by - ry * 4.0f, { 1.0f, 1.0f, 0.96f, 0.95f },
                                  bx - fx * (len * 0.65f), by - fy * (len * 0.65f), { col.r, col.g, col.b, 0.0f });
    };

    auto drawFanMaster = [&](float wx, float wy, bool facingR, int bState, int comboStep) {
        const float dir = facingR ? 1.0f : -1.0f;
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const float bob = (bState == InkBossState::Idle || bState == InkBossState::Recover)
                        ? (std::sin(globalTime * 4.8f) * 2.2f) : 0.0f;
        const float crouch = (bState == InkBossState::FanVaultArc && comboStep == 0) ? 6.0f : 0.0f;
        const float by = wy + bob + crouch;
        const Color4 robeInk = hitFlash ? Color4{ 1.0f, 0.95f, 0.84f, 1.0f } : Color4{ 0.06f, 0.055f, 0.085f, 1.0f };
        const Color4 sakura  = hitFlash ? Color4{ 1.0f, 0.88f, 0.56f, 1.0f } : Color4{ 0.98f, 0.30f, 0.54f, 0.98f };
        const Color4 cyanTr{ 0.14f, 0.96f, 1.0f, 0.96f };
        const Color4 goldRiv{ 0.98f, 0.80f, 0.28f, 0.98f };
        const float sway = std::sin(globalTime * 7.2f) * 5.0f;

        // Soft sakura-cyan aura
        DrawInkSoftHalo(wx, by - 24.0f, 34.0f, { sakura.r, sakura.g, sakura.b, 0.22f }, { 0.14f, 0.96f, 1.0f, 0.0f }, 14);

        // Flowing crimson hat streamers & layered haori sleeves
        WinPlatform::DrawTriangle(wx - dir * 4.0f, by - 36.0f,
                                  wx - dir * (26.0f + sway), by - 26.0f + sway * 0.45f,
                                  wx - dir * 18.0f, by - 16.0f, sakura);
        WinPlatform::DrawTriangle(wx - dir * 3.0f, by - 32.0f,
                                  wx - dir * (22.0f - sway * 0.5f), by - 10.0f,
                                  wx - dir * 14.0f, by - 14.0f, { 0.14f, 0.96f, 1.0f, 0.72f });

        // Flowing sakura-obsidian layered haori robe skirt
        WinPlatform::DrawPolyQuad(wx - 9.5f, by - 28.0f, robeInk, wx + 9.5f, by - 28.0f, robeInk,
                                  wx + 15.0f + sway * 0.35f, by, { 0.18f, 0.07f, 0.14f, 0.98f },
                                  wx - 15.0f + sway * 0.35f, by, { 0.18f, 0.07f, 0.14f, 0.98f });
        WinPlatform::DrawTriangle(wx - 14.5f + sway * 0.3f, by, wx - 4.0f, by, wx - 11.0f + sway * 0.2f, by - 14.0f, sakura);
        WinPlatform::DrawTriangle(wx + 4.0f, by, wx + 14.5f + sway * 0.3f, by, wx + 11.0f + sway * 0.2f, by - 14.0f, sakura);
        // Electric-cyan obi belt sash
        WinPlatform::DrawQuad(wx - 10.0f, by - 17.0f, 20.0f, 3.0f, cyanTr);
        WinPlatform::DrawQuad(wx - 3.0f, by - 18.2f, 6.0f, 5.4f, goldRiv);
        WinPlatform::DrawQuad(wx - 8.5f, by - 24.0f, 17.0f, 1.8f, sakura);

        // Head & wide dark sedge hat (斗笠) with cyan rim glint & twin visor slits (hidden when painted m_fanMaskTex mounts in HDR pass)
        if (m_fanMaskTex == 0) {
            const float hx = wx + dir * 1.0f;
            const float hy = by - 34.0f;
            DrawInkCircleApprox(hx, hy, 11.5f, robeInk);
            WinPlatform::DrawQuad(hx + dir * 2.0f - 4.0f, hy - 1.2f, 3.8f, 1.8f, cyanTr);
            WinPlatform::DrawQuad(hx + dir * 2.0f + 1.0f, hy - 1.2f, 3.4f, 1.8f, { 1.0f, 0.96f, 0.98f, 1.0f });
            WinPlatform::DrawTriangle(hx - 21.0f, hy - 2.5f, hx + 21.0f, hy - 2.5f, hx, hy - 15.0f, robeInk);
            WinPlatform::DrawQuad(hx - 21.0f, hy - 3.2f, 42.0f, 1.8f, cyanTr);
            WinPlatform::DrawQuad(hx - 14.0f, hy - 6.0f, 28.0f, 1.2f, sakura);
            DrawInkCircleApprox(hx, hy - 14.5f, 4.0f, goldRiv);
        }

        // Helper for an ornate Cyber-Ink iron folding fan (折扇)
        auto drawFoldingFan = [&](float fx, float fy, float baseAngDeg, float scale) {
            const float rad = baseAngDeg * kInkDegToRad;
            const float fanR = 23.0f * scale;
            const float spread = 0.62f; // ~71 deg open fan
            const Color4 ribCol{ 0.08f, 0.06f, 0.11f, 0.98f };
            for (int r = -2; r <= 2; ++r) {
                const float a0 = rad + ((float)r - 0.5f) * (spread * 0.4f);
                const float a1 = rad + ((float)r + 0.5f) * (spread * 0.4f);
                const float px0 = fx + std::cos(a0) * fanR;
                const float py0 = fy + std::sin(a0) * fanR;
                const float px1 = fx + std::cos(a1) * fanR;
                const float py1 = fy + std::sin(a1) * fanR;
                const Color4 bladeC = ((r & 1) == 0) ? sakura : Color4{ 0.14f, 0.96f, 1.0f, 0.92f };
                WinPlatform::DrawTriangle(fx, fy, px0, py0, px1, py1, bladeC);
                // Razor outer rim + dark rib edge
                const float rx0 = fx + std::cos(a0) * (fanR + 2.4f);
                const float ry0 = fy + std::sin(a0) * (fanR + 2.4f);
                const float rx1 = fx + std::cos(a1) * (fanR + 2.4f);
                const float ry1 = fy + std::sin(a1) * (fanR + 2.4f);
                WinPlatform::DrawTriangle(px0, py0, rx0, ry0, rx1, ry1, cyanTr);
                WinPlatform::DrawTriangle(fx, fy, px0, py0, fx + std::cos(a0) * (fanR * 0.95f) + std::sin(a0) * 1.1f,
                                          fy + std::sin(a0) * (fanR * 0.95f) - std::cos(a0) * 1.1f, ribCol);
            }
            DrawInkCircleApprox(fx, fy, 4.6f * scale, goldRiv);
        };

        if (bState == InkBossState::FanGustCast) {
            const float fAng = facingR ? 0.0f : 180.0f;
            drawFoldingFan(wx + dir * 14.0f, by - 25.0f, fAng - 14.0f, 1.15f);
            drawFoldingFan(wx + dir * 11.0f, by - 16.0f, fAng + 18.0f, 1.05f);
        } else if (bState == InkBossState::FanRicochetCast) {
            drawFoldingFan(wx - 15.0f, by - 34.0f, -135.0f, 1.02f);
            drawFoldingFan(wx + 15.0f, by - 34.0f, -45.0f, 1.02f);
        } else if ((bState == InkBossState::FanVaultArc && comboStep == 1) ||
                   bState == InkBossState::FanCycloneCast) {
            const float spin = globalTime * 540.0f;
            drawFoldingFan(wx, by - 22.0f, spin, 1.08f);
            drawFoldingFan(wx, by - 22.0f, spin + 180.0f, 1.08f);
        } else {
            drawFoldingFan(wx + dir * 11.0f, by - 21.0f, facingR ? -26.0f : 206.0f, 0.94f);
            drawFoldingFan(wx - dir * 11.0f, by - 19.0f, facingR ? 156.0f : 24.0f, 0.84f);
        }
    };

    // Draw shared ground shockwaves (Boss 0, 1 & 2 cyclones)
    for (int i = 0; i < 4; ++i) {
        const InkShockwave& sw = boss.waves[i];
        if (!sw.active) continue;
        const float wx = sw.x - camX;
        const float wy = sw.y - camY;
        const float wd = (sw.vx >= 0.0f) ? 1.0f : -1.0f;
        const float fade = std::min(1.0f, sw.life / 0.28f);
        const float age = std::max(0.0f, 2.6f - sw.life);
        const float hScale = std::min(1.0f, 0.20f + 0.80f * (age / 0.08f));
        if (boss.bossType == 2) {
            // Swirling sakura-cyan cyclone wave pillar
            const float hWave = (46.0f + std::sin(globalTime * 24.0f + (float)i) * 5.0f) * hScale;
            DrawInkSoftHalo(wx, wy - hWave * 0.45f, 28.0f, { 0.98f, 0.30f, 0.54f, 0.38f * fade }, { 0.14f, 0.96f, 1.0f, 0.0f }, 12);
            WinPlatform::DrawTriangle(wx - 20.0f, wy - hWave, { 0.14f, 0.96f, 1.0f, 0.82f * fade },
                                      wx + 20.0f, wy - hWave, { 0.98f, 0.30f, 0.54f, 0.86f * fade },
                                      wx, wy, { 0.08f, 0.06f, 0.12f, 0.96f * fade });
            WinPlatform::DrawTriangle(wx - 11.0f, wy - hWave * 0.72f, { 1.0f, 0.94f, 0.96f, 0.88f * fade },
                                      wx + 11.0f, wy - hWave * 0.72f, { 0.14f, 0.96f, 1.0f, 0.92f * fade },
                                      wx + wd * 3.0f, wy, { 1.0f, 0.30f, 0.54f, 0.90f * fade });
            WinPlatform::DrawRotatedQuad(wx, wy - hWave * 0.52f + std::sin(globalTime * 18.0f) * 8.0f,
                                         28.0f, 3.0f, -wd * 16.0f, { 0.14f, 0.96f, 1.0f, 0.88f * fade });
            continue;
        }
        const Color4 cWave = (boss.bossType == 1) ? Color4{ 0.14f, 0.96f, 1.0f, 0.96f * fade }
                           : (boss.bossType == 7) ? Color4{ 0.98f, 0.78f, 0.22f, 0.96f * fade }
                                                  : Color4{ 0.92f, 0.18f, 0.12f, 0.96f * fade };
        DrawInkSoftHalo(wx, wy - 14.0f * hScale, 24.0f, { 1.0f, 0.22f, 0.34f, 0.40f * fade }, { 0.14f, 0.96f, 1.0f, 0.0f }, 10);
        WinPlatform::DrawTriangle(wx - wd * 22.0f, wy, { 0.05f, 0.04f, 0.07f, 0.94f * fade },
                                  wx + wd * 10.0f, wy, cWave,
                                  wx + wd * 2.0f, wy - 32.0f * hScale, { 0.08f, 0.06f, 0.10f, 0.96f * fade });
        WinPlatform::DrawTriangle(wx - wd * 8.0f, wy, cWave,
                                  wx + wd * 12.0f, wy, { 1.0f, 0.90f, 0.48f, 0.94f * fade },
                                  wx + wd * 6.0f, wy - 20.0f * hScale, { 1.0f, 0.96f, 0.90f, 0.96f * fade });
    }

    if (boss.bossType == 1) {
        // Boss #2 REDESIGNED: Shrine Archon / 悬殿墨傀 — unified procedural Cyber-Ink silhouette (NO raster PNG!)
        const float sx = boss.x + recoilX - camX;
        const float sy = boss.y + recoilY - camY;
        const bool phase2 = (boss.hp <= 3);
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const bool stunFlick = (boss.state == InkBossState::DiveStun && (((int)(globalTime * 22.0f)) & 1) == 0);
        const float bob = (boss.state == InkBossState::DiveStun) ? 0.0f : std::sin(globalTime * 3.4f) * 3.2f;
        const float by = sy + bob;
        const Color4 armorCol = hitFlash ? Color4{ 1.0f, 0.96f, 0.80f, 1.0f }
                              : (stunFlick ? Color4{ 0.18f, 0.22f, 0.30f, 0.85f } : Color4{ 0.06f, 0.06f, 0.09f, 1.0f });
        const Color4 trimCol  = (phase2 || boss.state == InkBossState::LaserTelegraph || boss.state == InkBossState::LaserSweep)
                              ? Color4{ 1.0f, 0.18f, 0.42f, 0.98f } : Color4{ 0.14f, 0.96f, 1.0f, 0.96f };
        const Color4 redTrim  = hitFlash ? Color4{ 1.0f, 0.90f, 0.42f, 1.0f } : Color4{ 0.92f, 0.18f, 0.24f, 0.98f };

        DrawInkSoftHalo(sx, by, 40.0f, { trimCol.r, trimCol.g, trimCol.b, 0.16f }, { trimCol.r, trimCol.g, trimCol.b, 0.0f }, 16);
        WinPlatform::DrawRotatedQuad(sx, by, 54.0f, 54.0f, globalTime * 36.0f, { trimCol.r, trimCol.g, trimCol.b, 0.16f });
        WinPlatform::DrawRotatedQuad(sx, by, 54.0f, 54.0f, globalTime * 36.0f + 45.0f, { redTrim.r, redTrim.g, redTrim.b, 0.14f });

        const float sway = std::sin(globalTime * 5.2f) * 5.0f;
        for (int b = -1; b <= 1; ++b) {
            const float bx = sx + (float)b * 14.0f;
            const float len = (b == 0) ? 38.0f : 30.0f;
            WinPlatform::DrawPolyQuad(bx - 4.0f, by + 12.0f, armorCol, bx + 4.0f, by + 12.0f, armorCol,
                                      bx + 3.2f + sway * (b == 0 ? 1.0f : 0.7f), by + 12.0f + len, redTrim,
                                      bx - 3.2f + sway * (b == 0 ? 1.0f : 0.7f), by + 12.0f + len, redTrim);
            WinPlatform::DrawQuad(bx - 1.0f + sway * 0.35f, by + 18.0f, 2.0f, len * 0.6f, { trimCol.r, trimCol.g, trimCol.b, 0.72f });
        }

        const bool isLaser = (boss.state == InkBossState::LaserTelegraph || boss.state == InkBossState::LaserSweep);
        const bool isDive  = (boss.state == InkBossState::DiveTelegraph || boss.state == InkBossState::DiveSlam);
        const float wingSpread = isLaser ? 44.0f : (isDive ? 22.0f : (34.0f + std::sin(globalTime * 4.0f) * 3.0f));
        const float wingAng = isDive ? 64.0f : (isLaser ? -18.0f : 12.0f);
        for (int side = -1; side <= 1; side += 2) {
            const float wx = sx + (float)side * wingSpread;
            const float wy = by - 4.0f + (isDive ? 10.0f : std::sin(globalTime * 3.6f + (float)side) * 2.5f);
            const float ang = (float)side * wingAng;
            WinPlatform::DrawRotatedQuad(wx, wy, 15.5f, 36.5f, ang, kProjInkRim);
            WinPlatform::DrawRotatedQuad(wx, wy, 13.0f, 34.0f, ang, armorCol);
            WinPlatform::DrawRotatedQuad(wx + (float)side * 4.0f, wy, 3.0f, 32.0f, ang, trimCol);
            WinPlatform::DrawTriangle(wx - 4.0f, wy + 15.0f, wx + 4.0f, wy + 15.0f, wx + (float)side * 2.0f, wy + 28.0f, redTrim);
        }

        WinPlatform::DrawPolyQuad(sx - 20.0f, by - 16.0f, kProjInkRim, sx + 20.0f, by - 16.0f, kProjInkRim,
                                  sx + 15.0f, by + 20.0f, kProjInkRim, sx - 15.0f, by + 20.0f, kProjInkRim);
        WinPlatform::DrawPolyQuad(sx - 18.0f, by - 14.0f, armorCol, sx + 18.0f, by - 14.0f, armorCol,
                                  sx + 13.0f, by + 18.0f, armorCol, sx - 13.0f, by + 18.0f, armorCol);
        WinPlatform::DrawQuad(sx - 14.0f, by + 2.0f, 28.0f, 2.2f, redTrim);
        WinPlatform::DrawQuad(sx - 11.0f, by + 9.0f, 22.0f, 1.5f, trimCol);
        WinPlatform::DrawQuad(sx - 1.5f, by - 12.0f, 3.0f, 28.0f, trimCol);
        WinPlatform::DrawRotatedQuad(sx, by + 2.0f, 11.5f, 11.5f, 45.0f, kProjInkRim);
        WinPlatform::DrawRotatedQuad(sx, by + 2.0f, 9.0f, 9.0f, 45.0f, trimCol);
        WinPlatform::DrawRotatedQuad(sx, by + 2.0f, 4.4f, 4.4f, 45.0f, { 1.0f, 0.96f, 0.92f, 0.98f });
        WinPlatform::DrawPolyQuad(sx - 28.0f, by - 19.0f, armorCol, sx + 28.0f, by - 19.0f, armorCol,
                                  sx + 20.0f, by - 10.0f, armorCol, sx - 20.0f, by - 10.0f, armorCol);
        WinPlatform::DrawTriangle(sx - 34.0f, by - 25.0f, sx - 20.0f, by - 19.0f, sx - 24.0f, by - 14.0f, armorCol);
        WinPlatform::DrawTriangle(sx + 34.0f, by - 25.0f, sx + 20.0f, by - 19.0f, sx + 24.0f, by - 14.0f, armorCol);
        WinPlatform::DrawQuad(sx - 28.0f, by - 19.0f, 56.0f, 2.2f, redTrim);

        if (m_archonMaskTex == 0) {
            DrawInkCircleApprox(sx, by - 22.0f, 13.5f, armorCol);
            WinPlatform::DrawTriangle(sx - 10.0f, by - 26.0f, sx - 4.0f, by - 27.0f, sx - 13.0f, by - 40.0f, armorCol);
            WinPlatform::DrawTriangle(sx + 4.0f,  by - 27.0f, sx + 10.0f, by - 26.0f, sx + 13.0f, by - 40.0f, armorCol);
            WinPlatform::DrawTriangle(sx - 5.0f, by - 28.0f, sx - 1.5f, by - 29.0f, sx - 3.5f, by - 36.0f, { 0.98f, 0.78f, 0.30f, 0.98f });
            WinPlatform::DrawTriangle(sx + 1.5f, by - 29.0f, sx + 5.0f, by - 28.0f, sx + 3.5f, by - 36.0f, { 0.98f, 0.78f, 0.30f, 0.98f });
            WinPlatform::DrawQuad(sx - 7.5f, by - 23.0f, 15.0f, 2.6f, { 1.0f, 0.16f, 0.42f, 1.0f });
            WinPlatform::DrawQuad(sx - 4.5f, by - 22.2f, 9.0f, 1.0f, { 1.0f, 0.96f, 0.92f, 1.0f });
        }

        if (boss.state == InkBossState::DiveTelegraph || boss.state == InkBossState::DiveSlam) {
            const float fy = boss.floorY - camY;
            const float pulse = 0.55f + 0.45f * std::sin(globalTime * 34.0f);
            WinPlatform::DrawQuad(sx - 18.0f, by + 18.0f, 36.0f, std::max(0.0f, fy - (by + 18.0f)), { 1.0f, 0.18f, 0.36f, 0.22f * pulse });
            WinPlatform::DrawQuad(sx - 1.5f, by + 18.0f, 3.0f, std::max(0.0f, fy - (by + 18.0f)), { 0.14f, 0.96f, 1.0f, 0.65f * pulse });
        }
        return;
    }

    if (boss.bossType == 2) {
        // Boss #3: Gale Fan-Master / 绯扇墨客
        const float sx = boss.x + recoilX - camX, sy = boss.y + recoilY - camY;
        // Flowing horizontal sakura-cyan wind ribbons during active gust push
        if (std::fabs(boss.windPushVx) > 1.0f) {
            const float wDir = (boss.windPushVx > 0.0f) ? 1.0f : -1.0f;
            const float aLeft = boss.arenaLeft - camX;
            const float aSpan = std::max(120.0f, boss.arenaRight - boss.arenaLeft);
            const float fy = boss.floorY - camY;
            for (int r = 0; r < 9; ++r) {
                const float laneY = fy - 18.0f - (float)r * 24.0f;
                const float speed = 280.0f + (float)(r % 3) * 65.0f;
                float u = std::fmod(globalTime * speed * wDir + (float)r * 97.0f, aSpan);
                if (u < 0.0f) u += aSpan;
                const float rx = aLeft + u;
                const float rLen = 46.0f + (float)(r % 3) * 18.0f;
                const Color4 rc = (r & 1) ? Color4{ 0.14f, 0.96f, 1.0f, 0.42f }
                                          : Color4{ 1.0f, 0.40f, 0.64f, 0.36f };
                WinPlatform::DrawQuad(rx - rLen * 0.5f, laneY, rLen, 1.8f, rc);
            }
        }
        // Subtle telegraph cue during FanVaultArc crouch showing landing zone
        if (boss.state == InkBossState::FanVaultArc && boss.comboStep == 0) {
            const float tx = boss.targetX - camX;
            const float fy = boss.floorY - camY;
            const float pulse = 0.55f + 0.45f * std::sin(globalTime * 34.0f);
            WinPlatform::DrawQuad(tx - 16.0f, fy - 4.0f, 32.0f, 3.0f, { 1.0f, 0.30f, 0.54f, 0.72f * pulse });
            WinPlatform::DrawQuad(tx - 1.5f, fy - 44.0f, 3.0f, 40.0f, { 0.14f, 0.96f, 1.0f, 0.38f * pulse });
        }
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active) continue;
            const float bx = bl.x - camX, by = bl.y - camY;
            if (bl.kind == 1) {
                // Spinning 3-blade ricochet iron-fan disc (unified: Blue=parryable, Red=lethal, Gold=reflected)
                const float age = std::max(0.0f, bl.maxTimer - bl.timer);
                const float sc = bladeScaleIn(age, 0.16f);
                const float fade = bladeFadeOut(bl.timer, 0.28f);
                const float deg = bl.angleRad * kInkRadToDeg;
                const Color4 cMain = SemProjCol(bl.parryable, bl.reflected, fade);
                const Color4 cRim  = bl.reflected ? Color4{ 1.0f, 0.98f, 0.86f, fade }
                                   : (bl.parryable ? Color4{ kParryBlueHi.r, kParryBlueHi.g, kParryBlueHi.b, 0.96f * fade }
                                                   : Color4{ kLethalRedHi.r, kLethalRedHi.g, kLethalRedHi.b, 0.96f * fade });
                if (bl.reflected) drawParryTrail(bx, by, bl.vx, bl.vy, 52.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                DrawInkSoftHalo(bx, by, 21.0f * sc, { cMain.r, cMain.g, cMain.b, 0.24f * fade }, { cMain.r, cMain.g, cMain.b, 0.0f }, 12);
                const Color4 inkO{ kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, fade };
                for (int b = 0; b < 3; ++b) {
                    const float aRad = (deg + (float)b * 120.0f) * kInkDegToRad;
                    const float fx = std::cos(aRad), fy = std::sin(aRad);
                    const float rx = -fy, ry = fx;
                    WinPlatform::DrawTriangle(bx, by,
                                              bx + (fx * 19.5f - rx * 9.5f) * sc, by + (fy * 19.5f - ry * 9.5f) * sc,
                                              bx + (fx * 19.5f + rx * 9.5f) * sc, by + (fy * 19.5f + ry * 9.5f) * sc, inkO);
                    WinPlatform::DrawTriangle(bx, by,
                                              bx + (fx * 17.5f - rx * 7.5f) * sc, by + (fy * 17.5f - ry * 7.5f) * sc,
                                              bx + (fx * 17.5f + rx * 7.5f) * sc, by + (fy * 17.5f + ry * 7.5f) * sc, cMain);
                    WinPlatform::DrawTriangle(bx + (fx * 14.0f - rx * 7.2f) * sc, by + (fy * 14.0f - ry * 7.2f) * sc,
                                              bx + fx * 19.0f * sc, by + fy * 19.0f * sc,
                                              bx + (fx * 14.0f + rx * 7.2f) * sc, by + (fy * 14.0f + ry * 7.2f) * sc, cRim);
                }
                DrawInkCircleApprox(bx, by, 7.6f * sc, inkO);
                DrawInkCircleApprox(bx, by, 4.2f * sc, cRim);
            } else if (bl.kind == 5) {
                // Arched Wind Crescent (unified: Blue=parryable, Red=lethal, Gold=reflected + crisp dark ink outline)
                const float age = std::max(0.0f, bl.maxTimer - bl.timer);
                const float sc = bladeScaleIn(age, 0.14f);
                const float fade = bladeFadeOut(bl.timer, 0.24f);
                const float wd = (bl.vx >= 0.0f) ? 1.0f : -1.0f;
                const Color4 cMain = SemProjCol(bl.parryable, bl.reflected, 0.98f * fade);
                const Color4 cCore = bl.reflected ? Color4{ 1.0f, 0.98f, 0.84f, fade } : Color4{ 0.96f, 0.99f, 1.0f, fade };
                if (bl.reflected) drawParryTrail(bx, by, bl.vx, bl.vy, 52.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                DrawInkSoftHalo(bx, by, 20.0f * sc, { cMain.r, cMain.g, cMain.b, 0.24f * fade }, { cMain.r, cMain.g, cMain.b, 0.0f }, 10);
                WinPlatform::DrawTriangle(bx - wd * 12.2f * sc, by - 18.2f * sc, bx + wd * 16.5f * sc, by, bx - wd * 12.2f * sc, by + 18.2f * sc, { kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, fade });
                WinPlatform::DrawTriangle(bx - wd * 10.0f * sc, by - 16.0f * sc, bx + wd * 14.0f * sc, by, bx - wd * 10.0f * sc, by + 16.0f * sc, cMain);
                WinPlatform::DrawTriangle(bx - wd * 3.0f * sc, by - 12.5f * sc, bx + wd * 14.5f * sc, by, bx - wd * 3.0f * sc, by + 12.5f * sc, cCore);
                WinPlatform::DrawTriangle(bx - wd * 14.0f * sc, by - 10.0f * sc, bx + wd * 4.0f * sc, by, bx - wd * 14.0f * sc, by + 10.0f * sc, { 0.06f, 0.07f, 0.10f, 0.90f * fade });
            }
        }
        drawFanMaster(sx, sy, boss.facingRight, boss.state, boss.comboStep);
        return;
    }

    if (boss.bossType == 3) {
        // Boss #4: Ink Weaver / 织墨蛛姬
        const float sx = boss.x + recoilX - camX, sy = boss.y + recoilY - camY;
        const float bob = std::sin(globalTime * 3.6f) * 3.0f;
        const float by = sy + bob;
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const Color4 armorCol = hitFlash ? Color4{ 1.0f, 0.94f, 0.82f, 1.0f } : Color4{ 0.06f, 0.05f, 0.10f, 1.0f };
        const Color4 ameth{ 0.86f, 0.36f, 1.0f, 0.98f };
        const Color4 cyanTr{ 0.18f, 0.96f, 1.0f, 0.92f };

        for (int i = 0; i < 6; ++i) {
            DrawBossHazardLineAnim(boss.lines[i], camX, camY, globalTime,
                                   { 0.92f, 0.72f, 1.0f, 1.0f },
                                   { 1.0f, 0.16f, 0.58f, 1.0f },
                                   { 1.0f, 0.96f, 1.0f, 1.0f });
        }
        for (int i = 0; i < 6; ++i) {
            DrawBossPillarAnim(boss.pillars[i], camX, camY, globalTime, false);
        }
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active || bl.kind != 2) continue;
            const float nx = bl.x - camX, ny = bl.y - camY;
            const float len = std::hypot(nx - sx, ny - (by - 4.0f));
            const float ang = std::atan2(ny - (by - 4.0f), nx - sx) * kInkRadToDeg;
            const Color4 nc = SemProjCol(bl.parryable, bl.reflected, 1.0f);
            WinPlatform::DrawRotatedQuad((sx + nx) * 0.5f, ((by - 4.0f) + ny) * 0.5f, len, 1.8f, ang, nc);
            const float nd = (bl.vx >= 0.0f) ? 1.0f : -1.0f;
            WinPlatform::DrawTriangle(nx - nd * 16.0f, ny - 5.0f, nx - nd * 16.0f, ny + 5.0f, nx + nd * 18.0f, ny, nc);
            WinPlatform::DrawTriangle(nx - nd * 10.0f, ny - 2.5f, nx - nd * 10.0f, ny + 2.5f, nx + nd * 14.0f, ny, { 1.0f, 0.98f, 1.0f, 1.0f });
        }
        if (boss.state == InkBossState::CocoonBurst) {
            const float pulse = 0.85f + 0.15f * std::sin(globalTime * 42.0f);
            DrawInkSoftHalo(sx, by, 44.0f * pulse, { 0.98f, 0.24f, 0.82f, 0.45f }, { 0.98f, 0.24f, 0.82f, 0.0f }, 16);
            WinPlatform::DrawRotatedQuad(sx, by, 44.0f * pulse, 44.0f * pulse, globalTime * 150.0f, { 0.98f, 0.78f, 0.30f, 0.38f });
        }
        if (boss.state == InkBossState::NeedleTelegraph) {
            const float dir = boss.facingRight ? 1.0f : -1.0f;
            WinPlatform::DrawQuad(dir > 0 ? sx : (sx - 360.0f), by - 5.0f, 360.0f, 2.0f, { 0.18f, 0.96f, 1.0f, 0.76f });
        }
        DrawInkSoftHalo(sx, by, 34.0f, { ameth.r, ameth.g, ameth.b, 0.24f }, { ameth.r, ameth.g, ameth.b, 0.0f }, 14);
        for (int side = -1; side <= 1; side += 2) {
            for (int leg = 0; leg < 2; ++leg) {
                const float swayL = std::sin(globalTime * 4.5f + (float)(side + leg * 2)) * 5.0f;
                const float jx = sx + (float)side * (16.0f + (float)leg * 12.0f);
                const float jy = by - 14.0f + (float)leg * 8.0f + swayL * 0.4f;
                const float tx = sx + (float)side * (30.0f + (float)leg * 14.0f);
                const float ty = by + 4.0f + (float)leg * 12.0f + swayL;
                WinPlatform::DrawTriangle(sx + (float)side * 6.0f, by - 4.0f, jx, jy - 2.0f, jx, jy + 2.0f, armorCol);
                WinPlatform::DrawTriangle(jx, jy - 1.8f, jx, jy + 1.8f, tx, ty, ameth);
            }
        }
        const float sway = std::sin(globalTime * 6.0f) * 4.5f;
        WinPlatform::DrawPolyQuad(sx - 9.0f, by - 12.0f, armorCol, sx + 9.0f, by - 12.0f, armorCol,
                                  sx + 15.0f + sway, by + 24.0f, { 0.24f, 0.08f, 0.34f, 0.96f },
                                  sx - 15.0f + sway, by + 24.0f, { 0.24f, 0.08f, 0.34f, 0.96f });
        WinPlatform::DrawQuad(sx - 8.0f, by - 6.0f, 16.0f, 2.0f, ameth);
        WinPlatform::DrawQuad(sx - 11.0f + sway * 0.6f, by + 18.0f, 22.0f, 1.8f, cyanTr);
        if (m_spiderMaskTex == 0) {
            DrawInkCircleApprox(sx, by - 18.0f, 11.0f, armorCol);
            WinPlatform::DrawTriangle(sx - 9.0f, by - 22.0f, sx + 9.0f, by - 22.0f, sx, by - 36.0f, armorCol);
            WinPlatform::DrawTriangle(sx - 14.0f, by - 25.0f, sx - 2.0f, by - 24.0f, sx - 8.0f, by - 31.0f, { 0.98f, 0.80f, 0.32f, 0.96f });
            WinPlatform::DrawTriangle(sx + 2.0f, by - 24.0f, sx + 14.0f, by - 25.0f, sx + 8.0f, by - 31.0f, { 0.98f, 0.80f, 0.32f, 0.96f });
            WinPlatform::DrawQuad(sx - 5.0f, by - 19.0f, 3.6f, 1.8f, ameth);
            WinPlatform::DrawQuad(sx + 1.4f, by - 19.0f, 3.6f, 1.8f, ameth);
        }
        WinPlatform::DrawRotatedQuad(sx + (boss.facingRight ? 14.0f : -14.0f), by - 2.0f, 30.0f, 2.0f, boss.facingRight ? -10.0f : 190.0f, cyanTr);
        return;
    }

    if (boss.bossType == 4) {
        // Boss #5: Astral Shogun / 苍穹天尊
        const float sx = boss.x + recoilX - camX, sy = boss.y + recoilY - camY;
        const float dir = boss.facingRight ? 1.0f : -1.0f;
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const Color4 armorCol = hitFlash ? Color4{ 1.0f, 0.96f, 0.82f, 1.0f } : Color4{ 0.06f, 0.055f, 0.08f, 1.0f };
        const Color4 goldCol{ 0.98f, 0.78f, 0.24f, 0.98f };
        const Color4 cyanTr{ 0.14f, 0.96f, 1.0f, 0.92f };
        const Color4 crimCol{ 0.92f, 0.18f, 0.16f, 0.98f };

        for (int i = 0; i < 3; ++i) {
            if (boss.afterAlpha[i] <= 0.02f) continue;
            const float ax = boss.afterX[i] - camX, ay = boss.afterY[i] - camY;
            const float aa = boss.afterAlpha[i] * 0.55f;
            WinPlatform::DrawPolyQuad(ax - 12.0f, ay - 36.0f, { 0.12f, 0.94f, 1.0f, aa }, ax + 12.0f, ay - 36.0f, { 0.12f, 0.94f, 1.0f, aa },
                                      ax + 16.0f, ay, { 0.08f, 0.24f, 0.42f, aa * 0.4f }, ax - 16.0f, ay, { 0.08f, 0.24f, 0.42f, aa * 0.4f });
            DrawInkCircleApprox(ax, ay - 41.0f, 11.0f, { 0.12f, 0.94f, 1.0f, aa });
        }
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active) continue;
            const float bx = bl.x - camX, by = bl.y - camY;
            if (bl.kind == 0) {
                const float age = std::max(0.0f, bl.maxTimer - bl.timer);
                const float sc = bl.falling ? 1.0f : bladeScaleIn(age, 0.18f);
                const Color4 swCol = SemProjCol(bl.parryable, bl.reflected, 1.0f);
                if (!bl.falling) {
                    const float fy = boss.floorY - camY;
                    WinPlatform::DrawQuad(bx - 1.2f, by + 16.0f * sc, 2.4f, std::max(0.0f, fy - (by + 16.0f * sc)), { swCol.r, swCol.g, swCol.b, 0.48f * sc });
                }
                WinPlatform::DrawQuad(bx - 3.6f * sc, by - 22.0f * sc, 7.2f * sc, 36.0f * sc, armorCol);
                WinPlatform::DrawQuad(bx - 1.8f * sc, by - 20.0f * sc, 3.6f * sc, 34.0f * sc, swCol);
                WinPlatform::DrawQuad(bx - 9.0f * sc, by - 14.0f * sc, 18.0f * sc, 3.0f * sc, goldCol);
                WinPlatform::DrawTriangle(bx - 3.6f * sc, by + 14.0f * sc, bx + 3.6f * sc, by + 14.0f * sc, bx, by + 26.0f * sc, swCol);
            } else if (bl.kind == 3) {
                const float age = std::max(0.0f, bl.maxTimer - bl.timer);
                const float sc = bladeScaleIn(age, 0.14f);
                const float fade = bladeFadeOut(bl.timer, 0.24f);
                const float wd = (bl.vx >= 0.0f) ? 1.0f : -1.0f;
                const Color4 wc = SemProjCol(bl.parryable, bl.reflected, fade);
                if (bl.reflected) drawParryTrail(bx, by - 24.0f, bl.vx, bl.vy, 56.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                DrawInkSoftHalo(bx, by - 24.0f, 25.0f * sc, { wc.r, wc.g, wc.b, 0.24f * fade }, { wc.r, wc.g, wc.b, 0.0f }, 12);
                WinPlatform::DrawTriangle(bx - wd * 20.5f * sc, by + 2.0f, bx + wd * 14.5f * sc, by + 2.0f, bx + wd * 4.5f * sc, by - 53.0f * sc, { kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, fade });
                WinPlatform::DrawTriangle(bx - wd * 18.0f * sc, by, bx + wd * 12.0f * sc, by, bx + wd * 4.0f * sc, by - 50.0f * sc, wc);
                WinPlatform::DrawTriangle(bx - wd * 6.0f * sc, by, bx + wd * 14.0f * sc, by, bx + wd * 8.0f * sc, by - 42.0f * sc, { 0.96f, 0.99f, 1.0f, 0.98f * fade });
            } else if (bl.kind == 4) {
                const float age = std::max(0.0f, bl.maxTimer - bl.timer);
                const float sc = bladeScaleIn(age, 0.14f);
                const float fade = bl.falling ? bladeFadeOut(bl.timer, 0.22f) : 1.0f;
                const float deg = bl.angleRad * kInkRadToDeg;
                const Color4 bc = SemProjCol(bl.parryable, bl.reflected, fade);
                WinPlatform::DrawRotatedQuad(bx, by, 30.0f * sc, 5.4f * sc, deg, bc);
                WinPlatform::DrawRotatedQuad(bx, by, 26.0f * sc, 2.2f * sc, deg, { 1.0f, 0.96f, 0.88f, fade });
            }
        }
        if (boss.state == InkBossState::WarpTelegraph) {
            // Unmistakable pre-teleport dissolve + arrival beacon + contracting diamond rings + phantom silhouette!
            const float prog = std::max(0.0f, std::min(1.0f, 1.0f - boss.stateTimer / std::max(0.05f, boss.warpMaxTimer)));
            const float tx = boss.targetX - camX;
            const float ty = boss.targetY - camY;
            const float fy = boss.floorY - camY;
            const float dissolveA = (1.0f - prog) * 0.78f;

            // Fading cyan dissolve ring & sparks at departure point (sx, sy)
            DrawInkSoftHalo(sx, sy - 24.0f, 34.0f * (1.0f - prog * 0.5f), { 0.14f, 0.96f, 1.0f, dissolveA * 0.55f }, { 0.14f, 0.96f, 1.0f, 0.0f }, 12);
            WinPlatform::DrawRotatedQuad(sx, sy - 24.0f, 36.0f * (1.0f - prog * 0.6f), 3.0f, 45.0f, { 0.14f, 0.96f, 1.0f, dissolveA });
            WinPlatform::DrawRotatedQuad(sx, sy - 24.0f, 3.0f, 36.0f * (1.0f - prog * 0.6f), 45.0f, { 0.98f, 0.80f, 0.28f, dissolveA });

            // Tall golden-cyan arrival light column spanning sky-to-floor at (tx, ty)
            const float colW = 40.0f - 26.0f * prog;
            const float colA = 0.22f + 0.42f * prog;
            WinPlatform::DrawQuad(tx - colW * 0.5f, ty - 180.0f, colW, std::max(220.0f, fy - (ty - 180.0f)),
                                  { 0.14f, 0.96f, 1.0f, colA * 0.55f });
            WinPlatform::DrawQuad(tx - colW * 0.24f, ty - 180.0f, colW * 0.48f, std::max(220.0f, fy - (ty - 180.0f)),
                                  { 0.98f, 0.86f, 0.36f, colA });

            // Two counter-rotating contracting diamond summoning rings centering on arrival torso
            const float ringSz = 64.0f * (1.0f - prog * 0.68f);
            WinPlatform::DrawRotatedQuad(tx, ty - 24.0f, ringSz, 3.0f, 45.0f + prog * 90.0f, { 0.14f, 0.96f, 1.0f, 0.88f });
            WinPlatform::DrawRotatedQuad(tx, ty - 24.0f, 3.0f, ringSz, 45.0f + prog * 90.0f, { 0.14f, 0.96f, 1.0f, 0.88f });
            WinPlatform::DrawRotatedQuad(tx, ty - 24.0f, ringSz * 0.80f, 2.5f, -prog * 120.0f, { 0.98f, 0.82f, 0.28f, 0.92f });
            WinPlatform::DrawRotatedQuad(tx, ty - 24.0f, 2.5f, ringSz * 0.80f, -prog * 120.0f, { 0.98f, 0.82f, 0.28f, 0.92f });

            // Ground / air arrival target brackets (tx ± 22)
            WinPlatform::DrawQuad(tx - 24.0f, ty - 2.0f, 12.0f, 3.0f, goldCol);
            WinPlatform::DrawQuad(tx + 12.0f, ty - 2.0f, 12.0f, 3.0f, goldCol);
            WinPlatform::DrawQuad(tx - 24.0f, ty - 12.0f, 3.0f, 12.0f, cyanTr);
            WinPlatform::DrawQuad(tx + 21.0f, ty - 12.0f, 3.0f, 12.0f, cyanTr);

            // Translucent cyan-gold Shogun phantom silhouette materializing at destination
            const float phA = 0.22f + 0.48f * prog;
            const Color4 phBody{ 0.14f, 0.94f, 1.0f, phA };
            const Color4 phGold{ 0.98f, 0.82f, 0.28f, phA };
            WinPlatform::DrawPolyQuad(tx - 13.0f, ty - 36.0f, phBody, tx + 13.0f, ty - 36.0f, phBody,
                                      tx + 17.0f, ty, { 0.10f, 0.36f, 0.56f, phA * 0.65f },
                                      tx - 17.0f, ty, { 0.10f, 0.36f, 0.56f, phA * 0.65f });
            WinPlatform::DrawQuad(tx - 15.0f, ty - 31.0f, 30.0f, 3.0f, phGold);
            DrawInkCircleApprox(tx, ty - 43.0f, 13.0f, phBody);
            WinPlatform::DrawTriangle(tx - 14.0f, ty - 47.0f, tx - 5.0f, ty - 47.0f, tx - 12.0f, ty - 65.0f, phGold);
            WinPlatform::DrawTriangle(tx + 5.0f, ty - 47.0f, tx + 14.0f, ty - 47.0f, tx + 12.0f, ty - 65.0f, phGold);
            return;
        }
        const float haloY = sy - 34.0f;
        DrawInkSoftHalo(sx, haloY, 44.0f, { 1.0f, 0.82f, 0.26f, 0.26f }, { 1.0f, 0.62f, 0.14f, 0.0f }, 16);
        WinPlatform::DrawRotatedQuad(sx, haloY, 52.0f, 52.0f, globalTime * 28.0f, { 0.98f, 0.78f, 0.24f, 0.24f });
        WinPlatform::DrawRotatedQuad(sx, haloY, 52.0f, 52.0f, globalTime * 28.0f + 45.0f, { 0.14f, 0.96f, 1.0f, 0.18f });
        const float sway = std::sin(globalTime * 5.8f) * 6.0f;
        WinPlatform::DrawTriangle(sx - dir * 8.0f, sy - 36.0f, sx - dir * (28.0f + sway), sy - 2.0f, sx + dir * 6.0f, sy - 1.0f, { 0.10f, 0.05f, 0.06f, 0.94f });
        WinPlatform::DrawPolyQuad(sx - 13.0f, sy - 36.0f, armorCol, sx + 13.0f, sy - 36.0f, armorCol,
                                  sx + 17.0f, sy, armorCol, sx - 17.0f, sy, armorCol);
        WinPlatform::DrawQuad(sx - 15.0f, sy - 31.0f, 30.0f, 3.0f, goldCol);
        WinPlatform::DrawQuad(sx - 14.0f, sy - 21.0f, 28.0f, 2.4f, crimCol);
        WinPlatform::DrawQuad(sx - 1.6f, sy - 35.0f, 3.2f, 26.0f, goldCol);
        WinPlatform::DrawRotatedQuad(sx - 16.0f, sy - 32.0f, 13.0f, 8.0f, -22.0f, armorCol);
        WinPlatform::DrawRotatedQuad(sx + 16.0f, sy - 32.0f, 13.0f, 8.0f,  22.0f, armorCol);
        WinPlatform::DrawRotatedQuad(sx - 17.0f, sy - 35.0f, 13.0f, 1.8f, -22.0f, goldCol);
        WinPlatform::DrawRotatedQuad(sx + 17.0f, sy - 35.0f, 13.0f, 1.8f,  22.0f, goldCol);
        const float hx = sx, hy = sy - 43.0f;
        if (m_shogunMaskTex == 0) {
            DrawInkCircleApprox(hx, hy, 13.5f, armorCol);
            WinPlatform::DrawTriangle(hx - 14.0f, hy - 4.0f, hx - 5.0f, hy - 4.0f, hx - 12.0f, hy - 22.0f, goldCol);
            WinPlatform::DrawTriangle(hx + 5.0f, hy - 4.0f, hx + 14.0f, hy - 4.0f, hx + 12.0f, hy - 22.0f, goldCol);
            WinPlatform::DrawRotatedQuad(hx, hy - 14.0f, 8.5f, 8.5f, 45.0f, { 1.0f, 0.96f, 0.80f, 0.96f });
            WinPlatform::DrawQuad(hx + dir * 1.5f - 4.5f, hy - 1.5f, 3.8f, 2.0f, { 1.0f, 0.98f, 0.84f, 1.0f });
            WinPlatform::DrawQuad(hx + dir * 1.5f + 1.5f, hy - 1.5f, 3.8f, 2.0f, { 1.0f, 0.98f, 0.84f, 1.0f });
        }
        const float bAng = (boss.state == InkBossState::ComboSlash) ? (dir > 0.0f ? 0.0f : 180.0f) : (dir > 0.0f ? -30.0f : 210.0f);
        WinPlatform::DrawRotatedQuad(hx + dir * 15.0f, sy - 24.0f, 52.0f, 6.2f, bAng, goldCol);
        WinPlatform::DrawRotatedQuad(hx + dir * 15.0f, sy - 24.0f, 48.0f, 3.4f, bAng, armorCol);
        WinPlatform::DrawRotatedQuad(hx + dir * 15.0f, sy - 24.0f, 44.0f, 1.4f, bAng, { 1.0f, 0.96f, 0.86f, 1.0f });
        return;
    }

    if (boss.bossType == 5) {
        // Boss #6: Roulette Dice-Fiend / 骰机墨魔 (Cuphead King Dice inspired)
        const float sx = boss.x + recoilX - camX, sy = boss.y + recoilY - camY;
        const bool p2 = (boss.hp <= 5);
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const float bob = std::sin(globalTime * 4.2f) * 2.8f;
        const float by = sy + bob;
        const Color4 suitInk = hitFlash ? Color4{ 1.0f, 0.95f, 0.84f, 1.0f } : Color4{ 0.06f, 0.045f, 0.09f, 1.0f };
        const Color4 magCol{ 1.0f, 0.24f, 0.72f, 0.98f };
        const Color4 goldCol{ 0.98f, 0.84f, 0.28f, 0.98f };
        const Color4 cyanTr{ 0.14f, 0.96f, 1.0f, 0.96f };

        // Diagonal crimson slot lasers (lines[])
        for (int i = 0; i < 6; ++i) {
            DrawBossHazardLineAnim(boss.lines[i], camX, camY, globalTime,
                                   { 1.0f, 0.58f, 0.86f, 1.0f },
                                   { 1.0f, 0.18f, 0.62f, 1.0f },
                                   { 1.0f, 0.96f, 0.84f, 1.0f });
        }
        // Marching Playing Cards (kind=6), Bouncing Coin Discs (kind=1), Magician Gloves (kind=9)
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active) continue;
            const float bx = bl.x - camX, bxY = bl.y - camY;
            if (bl.kind == 6) {
                const float age = std::max(0.0f, bl.maxTimer - bl.timer);
                const float e = std::min(1.0f, age / 0.16f);
                const float sc = 1.0f - (1.0f - e) * (1.0f - e);
                const float cw = 24.0f * sc, ch = 52.0f * sc;
                const Color4 br = SemProjCol(bl.parryable, bl.reflected, 1.0f);
                const Color4 bg = bl.parryable ? Color4{ 0.07f, 0.20f, 0.30f, 0.96f } : Color4{ 0.24f, 0.07f, 0.10f, 0.96f };
                const Color4 suit = bl.parryable ? kParryBlueHi : kLethalRed;
                DrawInkSoftHalo(bx, bxY - ch * 0.5f, 28.0f * sc,
                                { br.r, br.g, br.b, bl.parryable ? 0.40f : 0.28f },
                                { br.r, br.g, br.b, 0.0f }, 12);
                WinPlatform::DrawQuad(bx - cw * 0.5f - 2.5f, bxY - ch - 2.5f, cw + 5.0f, ch + 5.0f, suitInk);
                WinPlatform::DrawQuad(bx - cw * 0.5f - 1.5f, bxY - ch - 1.5f, cw + 3.0f, ch + 3.0f, br);
                WinPlatform::DrawQuad(bx - cw * 0.5f, bxY - ch, cw, ch, bg);
                WinPlatform::DrawRotatedQuad(bx, bxY - ch * 0.52f, 12.0f * sc, 12.0f * sc, 45.0f, suit);
                WinPlatform::DrawRotatedQuad(bx, bxY - ch * 0.52f, 5.5f * sc, 5.5f * sc, 45.0f, bl.parryable ? kParryBlue : Color4{ 1.0f, 0.94f, 0.88f, 1.0f });
                if (bl.parryable) {
                    WinPlatform::DrawRotatedQuad(bx - 3.5f * sc, bxY - ch - 6.0f, 7.0f * sc, 1.8f, -35.0f, kParryBlue);
                    WinPlatform::DrawRotatedQuad(bx + 3.5f * sc, bxY - ch - 6.0f, 7.0f * sc, 1.8f,  35.0f, kParryBlue);
                }
            } else if (bl.kind == 1) {
                const float age = std::max(0.0f, bl.maxTimer - bl.timer);
                const float sc = bladeScaleIn(age, 0.16f);
                const float fade = bladeFadeOut(bl.timer, 0.24f);
                const float deg = bl.angleRad * kInkRadToDeg;
                const Color4 c = SemProjCol(bl.parryable, bl.reflected, fade);
                if (bl.reflected) drawParryTrail(bx, bxY, bl.vx, bl.vy, 52.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                DrawInkSoftHalo(bx, bxY, 18.0f * sc, { c.r, c.g, c.b, 0.24f * fade }, { c.r, c.g, c.b, 0.0f }, 10);
                DrawInkCircleApprox(bx, bxY, 25.5f * sc, { kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, fade });
                DrawInkCircleApprox(bx, bxY, 22.0f * sc, c);
                DrawInkCircleApprox(bx, bxY, 14.5f * sc, { suitInk.r, suitInk.g, suitInk.b, fade });
                WinPlatform::DrawRotatedQuad(bx, bxY, 16.0f * sc, 3.0f * sc, deg, c);
                WinPlatform::DrawRotatedQuad(bx, bxY, 3.0f * sc, 16.0f * sc, deg, c);
            } else if (bl.kind == 9) {
                const float dirG = (bl.vx > 0.0f) ? 1.0f : ((bl.vx < 0.0f) ? -1.0f : ((bl.x < bl.originX) ? 1.0f : -1.0f));
                if (!bl.falling) {
                    const float u = std::max(0.0f, std::min(1.0f, 1.0f - bl.timer / std::max(0.01f, bl.maxTimer)));
                    const float mat = std::min(1.0f, u / 0.25f);
                    const float tx = bl.originX - camX;
                    const float pulse = 0.55f + 0.45f * std::sin(globalTime * 42.0f);
                    const float drawX = bx - dirG * (12.0f * u * u);
                    WinPlatform::DrawQuad(std::min(drawX, tx), bxY - 1.5f, std::fabs(tx - drawX), 3.0f,
                                          { kLethalRed.r, kLethalRed.g, kLethalRed.b, (0.45f + 0.40f * u) * pulse });
                    if (bl.x < bl.originX) {
                        const float rSz = (12.0f + 16.0f * u) * pulse;
                        WinPlatform::DrawRotatedQuad(tx, bxY, rSz, rSz, 45.0f, { 1.0f, 0.84f, 0.28f, (0.35f + 0.50f * u) });
                        WinPlatform::DrawRotatedQuad(tx, bxY, rSz * 0.52f, rSz * 0.52f, 45.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, (0.45f + 0.45f * u) });
                    }
                    const float gw = 32.0f * (0.6f + 0.4f * mat), gh = 26.0f * (0.6f + 0.4f * mat);
                    WinPlatform::DrawQuad(drawX - gw * 0.5f - 2.0f, bxY - gh * 0.5f - 2.0f, gw + 4.0f, gh + 4.0f, { suitInk.r, suitInk.g, suitInk.b, mat });
                    WinPlatform::DrawQuad(drawX - gw * 0.5f, bxY - gh * 0.5f, gw, gh, { 0.98f, 0.94f, 0.90f, 0.96f * mat });
                    WinPlatform::DrawQuad(drawX - dirG * gw * 0.5f - (dirG > 0 ? 4.0f : 0.0f), bxY - gh * 0.5f - 1.0f, 8.0f, gh + 2.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, mat });
                    WinPlatform::DrawQuad(drawX + dirG * 10.0f - 4.0f, bxY - 10.0f, 8.0f, 4.5f, { suitInk.r, suitInk.g, suitInk.b, mat });
                    WinPlatform::DrawQuad(drawX + dirG * 10.0f - 4.0f, bxY - 2.0f, 8.0f, 4.5f, { suitInk.r, suitInk.g, suitInk.b, mat });
                    WinPlatform::DrawQuad(drawX + dirG * 10.0f - 4.0f, bxY + 6.0f, 8.0f, 4.5f, { suitInk.r, suitInk.g, suitInk.b, mat });
                } else if (bl.rallyCount < 2) {
                    // Launch motion streak + crisp ivory glove with Crimson-Red lethal cuff
                    WinPlatform::DrawQuad(bx - dirG * 28.0f, bxY - 8.0f, 28.0f, 16.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.30f });
                    WinPlatform::DrawQuad(bx - 18.0f, bxY - 15.0f, 36.0f, 30.0f, suitInk);
                    WinPlatform::DrawQuad(bx - 16.0f, bxY - 13.0f, 32.0f, 26.0f, { 0.98f, 0.94f, 0.90f, 0.98f });
                    WinPlatform::DrawQuad(bx - dirG * 16.0f - (dirG > 0 ? 4.0f : 0.0f), bxY - 14.0f, 8.0f, 28.0f, kLethalRed);
                    WinPlatform::DrawQuad(bx + dirG * 12.0f - 4.0f, bxY - 11.0f, 8.0f, 5.0f, suitInk);
                    WinPlatform::DrawQuad(bx + dirG * 12.0f - 4.0f, bxY - 2.0f, 8.0f, 5.0f, suitInk);
                    WinPlatform::DrawQuad(bx + dirG * 12.0f - 4.0f, bxY + 7.0f, 8.0f, 5.0f, suitInk);
                } else {
                    // Phase 3: palm-to-palm recoil + expanding starburst ring
                    const float fade = std::max(0.0f, std::min(1.0f, bl.timer / std::max(0.01f, bl.maxTimer)));
                    const float u = 1.0f - fade;
                    WinPlatform::DrawQuad(bx - 16.0f, bxY - 13.0f, 32.0f, 26.0f, { 1.0f, 0.94f, 0.88f, fade });
                    WinPlatform::DrawQuad(bx - dirG * 16.0f - (dirG > 0 ? 4.0f : 0.0f), bxY - 14.0f, 8.0f, 28.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, fade });
                    if (bl.x < bl.originX) {
                        const float tx = bl.originX - camX;
                        const float r = 20.0f + 56.0f * u;
                        DrawInkSoftHalo(tx, bxY, r * 0.85f, { 1.0f, 0.84f, 0.28f, 0.56f * fade }, { 1.0f, 0.24f, 0.72f, 0.0f }, 14);
                        WinPlatform::DrawRotatedQuad(tx, bxY, r, r, 45.0f, { 1.0f, 0.24f, 0.72f, 0.55f * fade });
                        WinPlatform::DrawRotatedQuad(tx, bxY, r * 0.72f, r * 0.72f, 45.0f, { 1.0f, 0.94f, 0.58f, 0.85f * fade });
                    }
                }
            }
        }
        // Spinning holographic roulette ring(s)
        DrawInkSoftHalo(sx, by, p2 ? 56.0f : 44.0f, { magCol.r, magCol.g, magCol.b, 0.28f }, { goldCol.r, goldCol.g, goldCol.b, 0.0f }, 16);
        WinPlatform::DrawRotatedQuad(sx, by, 54.0f, 54.0f, globalTime * 48.0f, { goldCol.r, goldCol.g, goldCol.b, 0.24f });
        if (p2) {
            WinPlatform::DrawRotatedQuad(sx, by, 66.0f, 66.0f, -globalTime * 72.0f, { magCol.r, magCol.g, magCol.b, 0.26f });
        }
        // Flared obsidian-gold magician coattails & bowtie
        WinPlatform::DrawPolyQuad(sx - 14.0f, by + 6.0f, suitInk, sx + 14.0f, by + 6.0f, suitInk,
                                  sx + 24.0f, by + 28.0f, { 0.24f, 0.06f, 0.20f, 0.96f },
                                  sx - 24.0f, by + 28.0f, { 0.24f, 0.06f, 0.20f, 0.96f });
        WinPlatform::DrawTriangle(sx - 9.0f, by + 7.0f, sx, by + 11.0f, sx - 9.0f, by + 15.0f, magCol);
        WinPlatform::DrawTriangle(sx + 9.0f, by + 7.0f, sx, by + 11.0f, sx + 9.0f, by + 15.0f, magCol);
        WinPlatform::DrawQuad(sx - 2.5f, by + 8.5f, 5.0f, 5.0f, goldCol);
        // Die-Head & top hat (procedural fallback when m_diceMaskTex == 0; painted mask mounts cleanly in HDR pass)
        if (m_diceMaskTex == 0) {
            const float dieY = by - 12.0f;
            if (!p2) {
                WinPlatform::DrawQuad(sx - 20.0f, dieY - 20.0f, 40.0f, 40.0f, kProjInkRim);
                WinPlatform::DrawQuad(sx - 16.5f, dieY - 16.5f, 33.0f, 33.0f, hitFlash ? goldCol : Color4{ 0.93f, 0.89f, 0.81f, 1.0f });
                WinPlatform::DrawQuad(sx - 16.5f, dieY - 16.5f, 33.0f, 2.2f, magCol);
                const int face = std::max(1, std::min(6, boss.rouletteFace));
                auto pip = [&](float px, float py) { DrawInkCircleApprox(sx + px, dieY + py, 6.2f, (face & 1) ? magCol : suitInk); };
                if (face == 1 || face == 3 || face == 5) pip(0.0f, 0.0f);
                if (face >= 2) { pip(-9.0f, -9.0f); pip(9.0f, 9.0f); }
                if (face >= 4) { pip(9.0f, -9.0f); pip(-9.0f, 9.0f); }
                if (face == 6) { pip(-9.0f, 0.0f); pip(9.0f, 0.0f); }
            } else {
                // Split crimson-gold Slot-Core Jackpot Mask
                WinPlatform::DrawQuad(sx - 20.0f, dieY - 21.0f, 40.0f, 14.0f, suitInk);
                WinPlatform::DrawQuad(sx - 18.0f, dieY - 19.0f, 36.0f, 10.0f, { 0.98f, 0.92f, 0.82f, 1.0f });
                WinPlatform::DrawQuad(sx - 20.0f, dieY + 3.0f, 40.0f, 14.0f, suitInk);
                WinPlatform::DrawQuad(sx - 18.0f, dieY + 5.0f, 36.0f, 10.0f, { 0.98f, 0.92f, 0.82f, 1.0f });
                const float flicker = 0.72f + 0.28f * std::sin(globalTime * 36.0f);
                WinPlatform::DrawQuad(sx - 17.0f, dieY - 7.0f, 34.0f, 10.0f, { 1.0f, 0.16f, 0.56f, flicker });
                WinPlatform::DrawQuad(sx - 11.0f, dieY - 4.0f, 6.0f, 4.0f, goldCol);
                WinPlatform::DrawQuad(sx - 3.0f,  dieY - 4.0f, 6.0f, 4.0f, cyanTr);
                WinPlatform::DrawQuad(sx + 5.0f,  dieY - 4.0f, 6.0f, 4.0f, goldCol);
            }
            // Crooked gentleman top hat with cyan band
            WinPlatform::DrawRotatedQuad(sx + 4.0f, dieY - 21.0f, 30.0f, 4.0f, 10.0f, suitInk);
            WinPlatform::DrawRotatedQuad(sx + 6.0f, dieY - 30.0f, 18.0f, 15.0f, 10.0f, suitInk);
            WinPlatform::DrawRotatedQuad(sx + 5.0f, dieY - 24.0f, 18.5f, 3.0f, 10.0f, cyanTr);
        }
        return;
    }

    if (boss.bossType == 6) {
        // Boss #7: Iron-Drake Express / 墨铁龙辇 (Cuphead Grim/Express 3-phase transformation!)
        const float sx = boss.x + recoilX - camX, sy = boss.y + recoilY - camY;
        const float dir = boss.facingRight ? 1.0f : -1.0f;
        const bool p2 = (boss.hp <= 8);
        const bool p3 = (boss.hp <= 5);
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const Color4 ironCol = hitFlash ? Color4{ 1.0f, 0.94f, 0.78f, 1.0f } : Color4{ 0.09f, 0.08f, 0.11f, 1.0f };
        const Color4 fireCol{ 1.0f, 0.44f, 0.12f, 0.98f };
        const Color4 goldCol{ 0.98f, 0.80f, 0.24f, 0.98f };
        const Color4 cyanTr{ 0.14f, 0.96f, 1.0f, 0.96f };

        // Floor steam pillars & mortar impact flames (pillars[])
        for (int i = 0; i < 6; ++i) {
            DrawBossPillarAnim(boss.pillars[i], camX, camY, globalTime, true);
        }
        // Arcing mortar bombs (kind=7) + kinematic floor landing ember reticle!
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active || bl.kind != 7) continue;
            const float bx = bl.x - camX, by = bl.y - camY;
            const float dyRem = std::max(0.0f, (boss.floorY - 6.0f) - bl.y);
            const float tLand = (-bl.vy + std::sqrt(std::max(0.0f, bl.vy * bl.vy + 2.0f * 420.0f * dyRem))) / 420.0f;
            const float predX = std::max(boss.arenaLeft + 20.0f, std::min(boss.arenaRight - 20.0f, bl.x + bl.vx * tLand)) - camX;
            const float pyF = boss.floorY - camY;
            const float mp = 0.55f + 0.45f * std::sin(globalTime * 28.0f);
            WinPlatform::DrawQuad(predX - 14.0f, pyF - 5.0f, 28.0f, 5.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.68f * mp });
            WinPlatform::DrawRotatedQuad(predX, pyF - 4.0f, 8.0f * mp, 8.0f * mp, 45.0f, { 1.0f, 0.88f, 0.44f, 0.85f * mp });
            DrawInkSoftHalo(bx, by, 20.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.46f }, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.0f }, 10);
            WinPlatform::DrawRotatedQuad(bx, by, 18.0f, 18.0f, bl.angleRad * kInkRadToDeg, ironCol);
            DrawInkCircleApprox(bx, by, 13.0f, kLethalRed);
            DrawInkCircleApprox(bx, by, 6.0f, { 1.0f, 0.94f, 0.72f, 1.0f });
        }

        if (!p3) {
            // P1/P2: Grounded Horned Dragon-Locomotive (84x56)
            DrawInkSoftHalo(sx, sy - 26.0f, 54.0f, { fireCol.r, fireCol.g, fireCol.b, 0.24f }, { cyanTr.r, cyanTr.g, cyanTr.b, 0.0f }, 14);
            // Twin smokestacks puffing steam rings on charge telegraph
            for (int k = 0; k < 2; ++k) {
                const float stX = sx + dir * (k == 0 ? 18.0f : -12.0f);
                WinPlatform::DrawQuad(stX - 6.0f, sy - 64.0f, 12.0f, 20.0f, ironCol);
                WinPlatform::DrawQuad(stX - 8.5f, sy - 67.0f, 17.0f, 4.0f, goldCol);
                if (boss.state == InkBossState::SteamCharge && boss.comboStep == 0) {
                    const float pRad = 14.0f + std::fmod(globalTime * 40.0f + k * 9.0f, 18.0f);
                    DrawInkCircleApprox(stX, sy - 74.0f - pRad * 0.4f, pRad, { 0.86f, 0.96f, 1.0f, 0.46f });
                }
            }
            // Clear rail charge track + directional chevrons / furnace direction arrow / mortar aim streaks
            if (boss.state == InkBossState::SteamCharge && boss.comboStep == 0) {
                const float pulse = 0.55f + 0.45f * std::sin(globalTime * 32.0f);
                const float x0 = sx + dir * 40.0f;
                const float x1 = boss.targetX - camX;
                const float lo = std::min(x0, x1), hi = std::max(x0, x1);
                WinPlatform::DrawQuad(lo, sy - 19.5f, std::max(0.0f, hi - lo), 3.0f, { 1.0f, 0.34f, 0.16f, 0.65f * pulse });
                WinPlatform::DrawQuad(lo, sy - 11.0f, std::max(0.0f, hi - lo), 2.0f, { 0.98f, 0.82f, 0.24f, 0.78f * pulse });
                for (int ci = 0; ci < 3; ++ci) {
                    const float frac = std::fmod((float)ci * 0.33f + globalTime * 1.6f, 1.0f);
                    const float cx = x0 + (x1 - x0) * frac;
                    WinPlatform::DrawRotatedQuad(cx - dir * 5.0f, sy - 23.0f, 12.0f, 2.4f, dir > 0 ? 35.0f : -35.0f, { 1.0f, 0.92f, 0.42f, 0.92f });
                    WinPlatform::DrawRotatedQuad(cx - dir * 5.0f, sy - 15.0f, 12.0f, 2.4f, dir > 0 ? -35.0f : 35.0f, { 1.0f, 0.92f, 0.42f, 0.92f });
                }
            } else if (boss.state == InkBossState::FurnaceVent && boss.comboStep == 0) {
                const float pulse = 0.55f + 0.45f * std::sin(globalTime * 28.0f);
                const float fDir = (boss.targetX >= boss.x) ? 1.0f : -1.0f;
                const float ax = sx + fDir * 64.0f;
                WinPlatform::DrawQuad(std::min(sx, ax), sy - 26.0f, std::fabs(ax - sx), 2.8f, { 1.0f, 0.52f, 0.16f, 0.80f * pulse });
                WinPlatform::DrawRotatedQuad(ax - fDir * 4.0f, sy - 30.0f, 11.0f, 2.2f, fDir > 0 ? 35.0f : -35.0f, { 1.0f, 0.88f, 0.34f, 0.95f * pulse });
                WinPlatform::DrawRotatedQuad(ax - fDir * 4.0f, sy - 22.0f, 11.0f, 2.2f, fDir > 0 ? -35.0f : 35.0f, { 1.0f, 0.88f, 0.34f, 0.95f * pulse });
            } else if (boss.state == InkBossState::BoilerMortar) {
                const float pulse = 0.50f + 0.50f * std::sin(globalTime * 34.0f);
                WinPlatform::DrawRotatedQuad(sx - 18.0f, sy - 78.0f, 26.0f, 2.0f, -68.0f, { 1.0f, 0.82f, 0.28f, 0.82f * pulse });
                WinPlatform::DrawRotatedQuad(sx + 18.0f, sy - 78.0f, 26.0f, 2.0f, -112.0f, { 1.0f, 0.82f, 0.28f, 0.82f * pulse });
            }
            // P2 raised armor plates revealing molten-gold boiler core + dorsal mortar barrel
            if (p2) {
                const float coreP = 0.75f + 0.25f * std::sin(globalTime * 28.0f);
                WinPlatform::DrawQuad(sx - 28.0f, sy - 50.0f, 56.0f, 26.0f, { 1.0f, 0.48f, 0.12f, 0.95f * coreP });
                WinPlatform::DrawQuad(sx - 18.0f, sy - 46.0f, 36.0f, 16.0f, { 1.0f, 0.94f, 0.62f, 0.98f * coreP });
                WinPlatform::DrawRotatedQuad(sx, sy - 58.0f, 12.0f, 20.0f, 0.0f, goldCol);
            }
            // Main armored chassis (with crisp dark-ink outline for silhouette readability)
            WinPlatform::DrawQuad(sx - 42.0f, sy - 46.0f, 84.0f, 36.0f, kProjInkRim);
            WinPlatform::DrawQuad(sx - 40.0f, sy - 44.0f, 80.0f, 32.0f, ironCol);
            WinPlatform::DrawQuad(sx - 38.0f, sy - 42.0f, 76.0f, 3.0f, p2 ? fireCol : cyanTr);
            WinPlatform::DrawQuad(sx - 38.0f, sy - 24.0f, 76.0f, 2.6f, goldCol);
            // Dragon horn crest + furnace grille jaws + gold cowcatcher plow (prow head hidden when m_drakeMaskTex mounts in Pass 2 HDR)
            const float frontX = sx + dir * 40.0f;
            WinPlatform::DrawTriangle(frontX - dir * 1.5f, sy - 8.5f, frontX - dir * 1.5f, sy - 36.0f, frontX + dir * 20.5f, sy - 7.0f, kProjInkRim);
            WinPlatform::DrawTriangle(frontX, sy - 10.0f, frontX, sy - 34.0f, frontX + dir * 18.0f, sy - 8.0f, goldCol);
            if (m_drakeMaskTex == 0) {
                WinPlatform::DrawTriangle(frontX - dir * 15.5f, sy - 43.0f, frontX - dir * 2.5f, sy - 43.0f, frontX - dir * 10.0f, sy - 66.5f, kProjInkRim);
                WinPlatform::DrawTriangle(frontX - dir * 14.0f, sy - 44.0f, frontX - dir * 4.0f, sy - 44.0f, frontX - dir * 10.0f, sy - 64.0f, fireCol);
                WinPlatform::DrawQuad(frontX - dir * 12.0f - (dir > 0 ? 0.0f : 12.0f), sy - 36.0f, 12.0f, 10.0f, fireCol);
                WinPlatform::DrawQuad(frontX - dir * 9.0f - (dir > 0 ? 0.0f : 6.0f), sy - 34.0f, 6.0f, 4.0f, { 1.0f, 0.96f, 0.72f, 1.0f });
            }
            // 3 rotating cyan-rimmed spiked iron wheels
            const float wSpin = globalTime * (std::fabs(boss.vx) > 10.0f ? 620.0f : 120.0f) * dir;
            for (int w = -1; w <= 1; ++w) {
                const float wx = sx + (float)w * 26.0f;
                const float wy = sy - 11.0f;
                DrawInkCircleApprox(wx, wy, 21.0f, ironCol);
                DrawInkCircleApprox(wx, wy, 14.0f, cyanTr);
                WinPlatform::DrawRotatedQuad(wx, wy, 18.0f, 3.0f, wSpin, goldCol);
                WinPlatform::DrawRotatedQuad(wx, wy, 3.0f, 18.0f, wSpin, goldCol);
            }
        } else {
            // P3: Unchained Floating Mechanical Cyber-Drake Skull + 5-segment flaming spine tail!
            for (int s = 5; s >= 1; --s) {
                const float tx = sx - dir * ((float)s * 18.0f);
                const float ty = sy + std::sin(globalTime * 7.0f - (float)s * 0.7f) * 14.0f;
                const float sc = 22.0f - (float)s * 2.4f;
                DrawInkSoftHalo(tx, ty, sc * 1.1f, { fireCol.r, fireCol.g, fireCol.b, 0.34f }, { 1.0f, 0.16f, 0.08f, 0.0f }, 8);
                WinPlatform::DrawRotatedQuad(tx, ty, sc, sc, 45.0f, (s & 1) ? ironCol : fireCol);
                WinPlatform::DrawRotatedQuad(tx, ty, sc * 0.48f, sc * 0.48f, 45.0f, goldCol);
            }
            DrawInkSoftHalo(sx, sy, 48.0f, { fireCol.r, fireCol.g, fireCol.b, 0.36f }, { cyanTr.r, cyanTr.g, cyanTr.b, 0.0f }, 16);
            if (m_drakeMaskTex == 0) {
                WinPlatform::DrawPolyQuad(sx - 24.0f, sy - 20.0f, ironCol, sx + 24.0f, sy - 20.0f, ironCol,
                                          sx + 28.0f, sy + 6.0f, ironCol, sx - 28.0f, sy + 6.0f, ironCol);
                WinPlatform::DrawTriangle(sx - 18.0f, sy - 20.0f, sx - 6.0f, sy - 20.0f, sx - 26.0f, sy - 42.0f, goldCol);
                WinPlatform::DrawTriangle(sx + 6.0f, sy - 20.0f, sx + 18.0f, sy - 20.0f, sx + 26.0f, sy - 42.0f, goldCol);
                WinPlatform::DrawQuad(sx + dir * 2.0f - 10.0f, sy - 11.0f, 8.0f, 5.0f, cyanTr);
                WinPlatform::DrawQuad(sx + dir * 2.0f + 4.0f, sy - 11.0f, 8.0f, 5.0f, cyanTr);
                // Articulated flaming jaw
                const float jawOff = 6.0f + std::sin(globalTime * 12.0f) * 3.5f;
                WinPlatform::DrawPolyQuad(sx - 22.0f, sy + 6.0f, fireCol, sx + 22.0f, sy + 6.0f, fireCol,
                                          sx + 18.0f, sy + 16.0f + jawOff, ironCol, sx - 18.0f, sy + 16.0f + jawOff, ironCol);
            }
            // P3 DrakeInferno parabolic dive telegraph arc & floor target reticle
            if (boss.state == InkBossState::DrakeInferno && boss.comboStep == 2) {
                const float pulse = 0.55f + 0.45f * std::sin(globalTime * 36.0f);
                for (int si = 0; si <= 12; ++si) {
                    const float u = (float)si / 12.0f;
                    const float ax = (boss.iaiStartX + (boss.targetX - boss.iaiStartX) * u) - camX;
                    const float baseY = boss.targetY + (boss.hoverBaseY - boss.targetY) * u;
                    const float ay = (baseY + (boss.floorY - 38.0f - baseY) * 4.0f * u * (1.0f - u)) - camY;
                    WinPlatform::DrawRotatedQuad(ax, ay, 5.5f, 5.5f, 45.0f, { 1.0f, 0.68f, 0.18f, 0.86f * pulse });
                }
                const float rx = boss.targetX - camX;
                const float ry = (boss.floorY - 38.0f) - camY;
                WinPlatform::DrawRotatedQuad(rx, ry, 20.0f * pulse, 20.0f * pulse, 45.0f, { 1.0f, 0.34f, 0.12f, 0.55f * pulse });
                WinPlatform::DrawRotatedQuad(rx, ry, 10.0f, 10.0f, 45.0f, { 1.0f, 0.94f, 0.54f, 0.95f });
            }
        }
        return;
    }

    if (boss.bossType == 7) {
        // Boss #8: Puppetmaster Opera / 梨园傀师 (Cuphead Sally Stageplay / Djimmi 3-Act theatre!)
        const float sx = boss.x + recoilX - camX, sy = boss.y + recoilY - camY;
        const bool act2 = (boss.hp <= 8 && boss.hp > 4);
        const bool act3 = (boss.hp <= 4);
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const float bob = std::sin(globalTime * 3.8f) * 3.0f;
        const float by = sy + bob;
        const Color4 robeInk = hitFlash ? Color4{ 1.0f, 0.96f, 0.84f, 1.0f } : Color4{ 0.07f, 0.05f, 0.08f, 1.0f };
        const Color4 goldCol{ 0.98f, 0.80f, 0.24f, 0.98f };
        const Color4 emCol{ 0.20f, 0.94f, 0.66f, 0.98f };
        const Color4 crimCol{ 0.94f, 0.18f, 0.24f, 0.98f };
        const Color4 cyanTr{ 0.14f, 0.96f, 1.0f, 0.96f };
        const Color4 maskCol = act3 ? goldCol : (act2 ? emCol : crimCol);

        // Crisscrossing silk-plume laser ribbons (lines[])
        for (int i = 0; i < 6; ++i) {
            DrawBossHazardLineAnim(boss.lines[i], camX, camY, globalTime,
                                   { 0.98f, 0.80f, 0.24f, 1.0f },
                                   { 0.94f, 0.18f, 0.24f, 1.0f },
                                   { 1.0f, 0.96f, 0.82f, 1.0f });
        }
        // Gilded Bronze Opera Bells (kind=0) & Orbiting Opera Masks (kind=8)
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active) continue;
            const float bx = bl.x - camX, bxY = bl.y - camY;
            if (bl.kind == 0) {
                const bool isJade = (bl.radius > 10.0f || bl.parryable);
                const bool isLanded = (bl.rallyCount == 1);
                float alpha = 1.0f;
                if (isLanded && bl.timer < 0.55f) {
                    alpha = std::max(0.25f, bl.timer / 0.55f) * (0.65f + 0.35f * std::sin(globalTime * 34.0f));
                }
                const Color4 bellCol = SemProjCol(isJade, bl.reflected, alpha);
                const Color4 bodyRim{ robeInk.r, robeInk.g, robeInk.b, alpha };
                if (!bl.falling && !isLanded) {
                    const float fy = boss.floorY - camY;
                    WinPlatform::DrawQuad(bx - 1.0f, bxY + 12.0f, 2.0f, std::max(0.0f, fy - (bxY + 12.0f)),
                                          { bellCol.r, bellCol.g, bellCol.b, 0.58f });
                }
                if (!isLanded) {
                    WinPlatform::DrawQuad(bx - 1.0f, bxY - 120.0f, 2.0f, 106.0f,
                                          { bellCol.r, bellCol.g, bellCol.b, 0.45f });
                } else {
                    const float pulse = 0.26f + 0.14f * std::sin(globalTime * 12.0f + bx);
                    DrawInkSoftHalo(bx, bxY, isJade ? 30.0f : 26.0f,
                                    { bellCol.r, bellCol.g, bellCol.b, pulse * alpha },
                                    { bellCol.r, bellCol.g, bellCol.b, 0.0f }, 12);
                }
                if (isJade && !isLanded) {
                    DrawInkSoftHalo(bx, bxY, 24.0f, { kParryBlue.r, kParryBlue.g, kParryBlue.b, 0.34f }, { kParryBlue.r, kParryBlue.g, kParryBlue.b, 0.0f }, 12);
                }
                WinPlatform::DrawTriangle(bx - 14.0f, bxY + 14.0f, bx + 14.0f, bxY + 14.0f, bx, bxY - 17.0f, bodyRim);
                WinPlatform::DrawTriangle(bx - 12.0f, bxY + 13.0f, bx + 12.0f, bxY + 13.0f, bx, bxY - 14.0f, bellCol);
                WinPlatform::DrawQuad(bx - 15.0f, bxY + 11.0f, 30.0f, 4.5f, bodyRim);
                if (isLanded) {
                    WinPlatform::DrawQuad(bx - 7.0f, bxY - 17.0f, 14.0f, 2.4f,
                                          isJade ? Color4{ kParryBlueHi.r, kParryBlueHi.g, kParryBlueHi.b, alpha }
                                                 : Color4{ kLethalRedHi.r, kLethalRedHi.g, kLethalRedHi.b, alpha });
                }
                DrawInkCircleApprox(bx, bxY + 15.0f, 5.5f,
                                    isJade ? Color4{ kParryBlueHi.r, kParryBlueHi.g, kParryBlueHi.b, alpha }
                                           : Color4{ kLethalRedHi.r, kLethalRedHi.g, kLethalRedHi.b, alpha });
            } else if (bl.kind == 8) {
                float alpha = 1.0f;
                if (bl.timer < 0.65f) {
                    alpha = std::max(0.25f, bl.timer / 0.65f) * (0.65f + 0.35f * std::sin(globalTime * 34.0f));
                }
                const float dx = bx - sx, dy = bxY - by;
                const float len = std::hypot(dx, dy);
                const Color4 mc = SemProjCol(bl.parryable, bl.reflected, alpha);
                WinPlatform::DrawRotatedQuad((sx + bx) * 0.5f, (by + bxY) * 0.5f, len, 1.2f,
                                             std::atan2(dy, dx) * kInkRadToDeg,
                                             { mc.r, mc.g, mc.b, 0.38f * alpha });
                DrawInkSoftHalo(bx, bxY, 22.0f, { mc.r, mc.g, mc.b, 0.38f * alpha }, { mc.r, mc.g, mc.b, 0.0f }, 12);
                DrawInkCircleApprox(bx, bxY, 22.0f, { robeInk.r, robeInk.g, robeInk.b, alpha });
                DrawInkCircleApprox(bx, bxY, 17.0f, bl.parryable ? Color4{ kParryBlue.r, kParryBlue.g, kParryBlue.b, 0.98f * alpha }
                                                                 : Color4{ 0.96f, 0.88f, 0.86f, 0.98f * alpha });
                WinPlatform::DrawQuad(bx - 6.0f, bxY - 3.0f, 4.0f, 2.5f, bl.parryable ? Color4{ 0.06f, 0.14f, 0.22f, alpha } : mc);
                WinPlatform::DrawQuad(bx + 2.0f, bxY - 3.0f, 4.0f, 2.5f, bl.parryable ? Color4{ 0.06f, 0.14f, 0.22f, alpha } : mc);
                WinPlatform::DrawQuad(bx - 4.0f, bxY + 3.0f, 8.0f, 2.0f, { robeInk.r, robeInk.g, robeInk.b, alpha });
            }
        }
        // Act III giant golden marionette control cross + taut strings up to theater rafters!
        if (act3) {
            WinPlatform::DrawQuad(sx - 56.0f, by - 64.0f, 112.0f, 5.0f, goldCol);
            WinPlatform::DrawQuad(sx - 2.5f, by - 88.0f, 5.0f, 44.0f, goldCol);
            for (int st = -2; st <= 2; ++st) {
                const float ax = sx + (float)st * 24.0f;
                WinPlatform::DrawQuad(ax - 0.7f, by - 160.0f, 1.4f, 98.0f, { 0.98f, 0.86f, 0.36f, 0.52f });
                WinPlatform::DrawQuad(ax - 0.7f, by - 60.0f, 1.4f, 66.0f, { 0.98f, 0.86f, 0.36f, 0.45f });
            }
        }
        DrawInkSoftHalo(sx, by, 42.0f, { maskCol.r, maskCol.g, maskCol.b, 0.24f }, { goldCol.r, goldCol.g, goldCol.b, 0.0f }, 14);
        if (act2) {
            WinPlatform::DrawRotatedQuad(sx, by, 54.0f, 54.0f, globalTime * 68.0f, { emCol.r, emCol.g, emCol.b, 0.26f });
        }
        // Flowing crimson-gold opera sleeves & layered robe (dark-ink rimmed)
        const float sway = std::sin(globalTime * 5.0f) * 5.0f;
        WinPlatform::DrawTriangle(sx - 12.0f, by - 8.0f, sx - 39.0f, by + 10.0f + sway, sx - 20.0f, by + 24.5f, kProjInkRim);
        WinPlatform::DrawTriangle(sx + 12.0f, by - 8.0f, sx + 39.0f, by + 10.0f - sway, sx + 20.0f, by + 24.5f, kProjInkRim);
        WinPlatform::DrawPolyQuad(sx - 14.0f, by - 11.5f, kProjInkRim, sx + 14.0f, by - 11.5f, kProjInkRim,
                                  sx + 22.0f + sway, by + 28.0f, kProjInkRim, sx - 22.0f + sway, by + 28.0f, kProjInkRim);
        WinPlatform::DrawPolyQuad(sx - 12.0f, by - 10.0f, robeInk, sx + 12.0f, by - 10.0f, robeInk,
                                  sx + 20.0f + sway, by + 26.0f, crimCol, sx - 20.0f + sway, by + 26.0f, crimCol);
        WinPlatform::DrawTriangle(sx - 12.0f, by - 6.0f, sx - 36.0f, by + 10.0f + sway, sx - 20.0f, by + 22.0f, goldCol);
        WinPlatform::DrawTriangle(sx + 12.0f, by - 6.0f, sx + 36.0f, by + 10.0f - sway, sx + 20.0f, by + 22.0f, goldCol);
        WinPlatform::DrawQuad(sx - 13.0f, by - 6.0f, 26.0f, 3.0f, goldCol);
        // Opera mask head + ornate gold crown (hidden when painted m_operaMaskTex mounts in Pass 2 HDR) + sweeping twin pheasant plumes
        if (m_operaMaskTex == 0) {
            DrawInkCircleApprox(sx, by - 18.0f, 22.5f, kProjInkRim);
            DrawInkCircleApprox(sx, by - 18.0f, 16.5f, maskCol);
            WinPlatform::DrawQuad(sx - 6.0f, by - 20.0f, 4.5f, 2.2f, { 1.0f, 0.98f, 0.88f, 1.0f });
            WinPlatform::DrawQuad(sx + 1.5f, by - 20.0f, 4.5f, 2.2f, { 1.0f, 0.98f, 0.88f, 1.0f });
            WinPlatform::DrawQuad(sx - 9.0f, by - 29.0f, 18.0f, 5.0f, goldCol);
            WinPlatform::DrawRotatedQuad(sx, by - 31.0f, 7.0f, 7.0f, 45.0f, cyanTr);
        }
        const float pWave = std::sin(globalTime * 6.5f) * 8.0f;
        WinPlatform::DrawTriangle(sx - 6.0f, by - 28.0f, sx - 2.0f, by - 28.0f, sx - 38.0f, by - 58.0f + pWave, maskCol);
        WinPlatform::DrawTriangle(sx + 2.0f, by - 28.0f, sx + 6.0f, by - 28.0f, sx + 38.0f, by - 58.0f - pWave, maskCol);
        WinPlatform::DrawTriangle(sx - 6.0f, by - 28.0f, sx - 4.0f, by - 28.0f, sx - 34.0f, by - 55.0f + pWave, goldCol);
        WinPlatform::DrawTriangle(sx + 4.0f, by - 28.0f, sx + 6.0f, by - 28.0f, sx + 34.0f, by - 55.0f - pWave, goldCol);
        // Pendulum swoop telegraph arc & target reticle (MarionetteFinale comboStep == 2)
        if (boss.state == InkBossState::MarionetteFinale && boss.comboStep == 2) {
            const float pulse = 0.55f + 0.45f * std::sin(globalTime * 36.0f);
            for (int si = 0; si <= 12; ++si) {
                const float u = (float)si / 12.0f;
                const float ax = (boss.iaiStartX + (boss.targetX - boss.iaiStartX) * u) - camX;
                const float baseY = boss.targetY + (boss.hoverBaseY - boss.targetY) * u;
                const float ay = (baseY + (boss.floorY - 40.0f - baseY) * 4.0f * u * (1.0f - u)) - camY;
                WinPlatform::DrawRotatedQuad(ax, ay, 5.5f, 5.5f, 45.0f, { 0.98f, 0.78f, 0.22f, 0.88f * pulse });
            }
            const float rx = boss.targetX - camX;
            const float ry = (boss.floorY - 40.0f) - camY;
            WinPlatform::DrawRotatedQuad(rx, ry, 20.0f * pulse, 20.0f * pulse, 45.0f, { 0.94f, 0.18f, 0.24f, 0.56f * pulse });
            WinPlatform::DrawRotatedQuad(rx, ry, 10.0f, 10.0f, 45.0f, { 1.0f, 0.96f, 0.72f, 0.96f });
        }
        return;
    }

    if (boss.bossType == 8) {
        // Boss #9: Bloom Lotus / 狂绽毒莲 (Cagney Carnation cyber-ink lotus!)
        const float sx = boss.x + recoilX - camX, sy = boss.y + recoilY - camY;
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const float bob = std::sin(globalTime * 3.0f) * 3.0f;
        const Color4 inkCol = hitFlash ? Color4{ 1.0f, 0.96f, 0.84f, 1.0f } : Color4{ 0.06f, 0.08f, 0.07f, 1.0f };
        const Color4 emCol{ 0.13f, 0.94f, 0.53f, 0.98f };
        const Color4 magCol{ 1.0f, 0.16f, 0.41f, 0.98f };
        const Color4 goldCol{ 1.0f, 0.86f, 0.24f, 0.98f };
        const Color4 cyanTr{ 0.14f, 0.96f, 1.0f, 0.98f };
        const float aL = boss.arenaLeft - camX, aR = boss.arenaRight - camX, fy = boss.floorY - camY;

        // P2 ThornAwaken warning bar OR permanent lethal thorn carpet across floor
        if (boss.state == InkBossState::ThornAwaken) {
            const float pulse = 0.55f + 0.45f * std::sin(globalTime * 32.0f);
            WinPlatform::DrawQuad(aL, fy - 18.0f, std::max(0.0f, aR - aL), 18.0f, { magCol.r, magCol.g, magCol.b, 0.28f * pulse });
            WinPlatform::DrawQuad(aL, fy - 4.0f, std::max(0.0f, aR - aL), 4.0f, { 1.0f, 0.86f, 0.24f, 0.82f * pulse });
            for (float tx = aL + 10.0f; tx < aR - 8.0f; tx += 22.0f) {
                WinPlatform::DrawTriangle(tx - 6.0f, fy, tx + 6.0f, fy, tx, fy - (12.0f + 10.0f * pulse), { emCol.r, emCol.g, emCol.b, 0.72f * pulse });
            }
        } else if (boss.bossPhase >= 1) {
            WinPlatform::DrawQuad(aL, fy - 10.0f, std::max(0.0f, aR - aL), 10.0f, { 0.16f, 0.04f, 0.08f, 0.92f });
            WinPlatform::DrawQuad(aL, fy - 3.0f, std::max(0.0f, aR - aL), 3.0f, { magCol.r, magCol.g, magCol.b, 0.78f });
            for (float tx = aL + 8.0f; tx < aR - 6.0f; tx += 18.0f) {
                const float th = 16.0f + std::sin(globalTime * 5.0f + tx * 0.11f) * 3.0f;
                WinPlatform::DrawTriangle(tx - 7.0f, fy, tx + 7.0f, fy, tx, fy - th, inkCol);
                WinPlatform::DrawTriangle(tx - 3.5f, fy, tx + 3.5f, fy, tx, fy - th + 3.0f, ((int)tx & 1) ? magCol : emCol);
            }
        }

        // Rising emerald-crimson vine pillars (b.pillars[])
        for (int i = 0; i < 6; ++i) {
            const InkBossPillar& pl = boss.pillars[i];
            if (!pl.active) continue;
            const float px = pl.x - camX, py = pl.floorY - camY;
            if (!pl.lethal) {
                const float u = std::max(0.0f, std::min(1.0f, 1.0f - pl.timer / std::max(0.01f, pl.maxTimer)));
                const float pulse = 0.65f + 0.35f * std::sin(globalTime * 34.0f);
                DrawInkSoftHalo(px, py - 4.0f, pl.halfW * (1.1f + 0.6f * u), { emCol.r, emCol.g, emCol.b, (0.28f + 0.25f * u) * pulse }, { emCol.r, emCol.g, emCol.b, 0.0f }, 10);
                WinPlatform::DrawQuad(px - pl.halfW * 0.5f, py - pl.height * (0.2f + 0.3f * u), pl.halfW, pl.height * (0.2f + 0.3f * u),
                                      { magCol.r, magCol.g, magCol.b, (0.20f + 0.16f * u) * pulse });
                WinPlatform::DrawQuad(px - pl.halfW, py - 7.0f, pl.halfW * 2.0f, 7.0f, { emCol.r, emCol.g, emCol.b, (0.60f + 0.35f * u) * pulse });
            } else {
                const float el = std::max(0.0f, pl.maxTimer - pl.timer);
                const float rLin = std::min(1.0f, el / 0.11f);
                const float curH = pl.height * (1.0f - (1.0f - rLin) * (1.0f - rLin));
                const float fade = std::min(1.0f, pl.timer / 0.16f);
                const float hw = pl.halfW * (0.28f + 0.72f * fade);
                WinPlatform::DrawQuad(px - hw, py - curH, hw * 2.0f, curH, { inkCol.r, inkCol.g, inkCol.b, 0.90f * fade });
                WinPlatform::DrawQuad(px - hw * 0.68f, py - curH, hw * 1.36f, curH, { emCol.r, emCol.g, emCol.b, 0.86f * fade });
                WinPlatform::DrawTriangle(px - hw * 1.15f, py - curH + 8.0f, px + hw * 1.15f, py - curH + 8.0f, px, py - curH - 12.0f, { magCol.r, magCol.g, magCol.b, 0.96f * fade });
            }
        }

        // Giant sculpted biomechanical lotus stalk & veined dark-ink calyx leaves anchored on right
        auto drawSculptedPetal = [&](float ox, float oy, float angDeg, float len, float halfW,
                                     const Color4& baseCol, const Color4& tipCol, const Color4& veinCol) {
            const float rad = angDeg * kInkDegToRad;
            const float fx = std::cos(rad), fy = std::sin(rad);
            const float rx = -fy, ry = fx;
            const float midD = len * 0.44f;
            // Crisp charred-ink silhouette shell
            const float oW = halfW + 2.4f;
            const float oL = len + 3.4f;
            WinPlatform::DrawPolyQuad(
                ox - fx * 2.0f, oy - fy * 2.0f, inkCol,
                ox + fx * midD - rx * oW, oy + fy * midD - ry * oW, inkCol,
                ox + fx * oL, oy + fy * oL, inkCol,
                ox + fx * midD + rx * oW, oy + fy * midD + ry * oW, inkCol);
            // Gradient inner petal body (deep shaded base -> glowing pointed tip)
            WinPlatform::DrawPolyQuad(
                ox + fx * 1.5f, oy + fy * 1.5f, baseCol,
                ox + fx * midD - rx * halfW, oy + fy * midD - ry * halfW, baseCol,
                ox + fx * len, oy + fy * len, tipCol,
                ox + fx * midD + rx * halfW, oy + fy * midD + ry * halfW, baseCol);
            // Luminous central cyber-vein rib running toward tip
            WinPlatform::DrawPolyQuad(
                ox + fx * 4.0f - rx * 1.3f, oy + fy * 4.0f - ry * 1.3f, veinCol,
                ox + fx * (len * 0.78f), oy + fy * (len * 0.78f), tipCol,
                ox + fx * 4.0f + rx * 1.3f, oy + fy * 4.0f + ry * 1.3f, veinCol,
                ox + fx * 3.0f, oy + fy * 3.0f, veinCol);
        };

        // Sinuous 5-segment armored vine stalk with swaying curve & crimson thorns
        const float hx = sx - 4.0f + std::sin(globalTime * 2.4f) * 4.0f;
        const float hy = sy - 74.0f + bob;
        const Color4 stalkDark{ 0.05f, 0.14f, 0.11f, 0.99f };
        const Color4 stalkMid{ 0.10f, 0.44f, 0.30f, 0.98f };
        const Color4 stalkNeon{ 0.18f, 0.86f, 0.56f, 0.96f };
        float prevSx = sx, prevSy = sy;
        for (int seg = 1; seg <= 5; ++seg) {
            const float u0 = (float)(seg - 1) / 5.0f;
            const float u1 = (float)seg / 5.0f;
            const float sway1 = std::sin(globalTime * 2.6f + u1 * 2.2f) * (5.5f * std::sin(u1 * kInkPi));
            const float curSx = sx + (hx - sx) * u1 + sway1;
            const float curSy = sy + (hy - sy) * u1;
            const float w0 = 13.5f - u0 * 4.5f;
            const float w1 = 13.5f - u1 * 4.5f;
            WinPlatform::DrawPolyQuad(prevSx - w0, prevSy, inkCol, prevSx + w0, prevSy, inkCol,
                                      curSx + w1, curSy, inkCol, curSx - w1, curSy, inkCol);
            WinPlatform::DrawPolyQuad(prevSx - w0 * 0.70f, prevSy, stalkDark, prevSx + w0 * 0.70f, prevSy, stalkMid,
                                      curSx + w1 * 0.70f, curSy, stalkMid, curSx - w1 * 0.70f, curSy, stalkDark);
            // Central cyber-sap vein + armored rib collar
            WinPlatform::DrawPolyQuad(prevSx - 2.0f, prevSy, stalkNeon, prevSx + 2.0f, prevSy, stalkNeon,
                                      curSx + 1.8f, curSy, stalkNeon, curSx - 1.8f, curSy, stalkNeon);
            WinPlatform::DrawQuad(curSx - w1 * 0.85f, curSy - 1.5f, w1 * 1.7f, 3.0f, { 0.04f, 0.07f, 0.06f, 0.92f });
            // Alternating sharp crimson thorns along stalk
            if (seg <= 4) {
                const float side = (seg & 1) ? -1.0f : 1.0f;
                const float mx = (prevSx + curSx) * 0.5f + side * (w1 * 0.85f);
                const float my = (prevSy + curSy) * 0.5f;
                WinPlatform::DrawTriangle(mx, my - 5.5f, mx, my + 5.5f, mx + side * 14.0f, my - 3.5f, inkCol);
                WinPlatform::DrawTriangle(mx, my - 3.2f, mx, my + 3.2f, mx + side * 11.0f, my - 2.8f, magCol);
            }
            prevSx = curSx;
            prevSy = curSy;
        }
        // Sculpted curled lotus calyx leaves framing the root base
        drawSculptedPetal(sx - 6.0f, sy - 3.0f, 198.0f + std::sin(globalTime * 2.2f) * 3.0f, 44.0f, 10.5f, stalkDark, stalkNeon, goldCol);
        drawSculptedPetal(sx + 6.0f, sy - 3.0f, -18.0f - std::sin(globalTime * 2.2f) * 3.0f, 44.0f, 10.5f, stalkDark, stalkNeon, goldCol);
        drawSculptedPetal(sx - 4.0f, sy - 9.0f, 162.0f, 30.0f, 7.5f, stalkMid, emCol, goldCol);
        drawSculptedPetal(sx + 4.0f, sy - 9.0f, 18.0f,  30.0f, 7.5f, stalkMid, emCol, goldCol);

        // LotusLunge lane telegraph OR stretched thorny vine neck & snarling pointed-petal head
        if (boss.state == InkBossState::LotusLunge) {
            const float ly = boss.targetY - camY;
            const float xStart = boss.arenaLeft + 46.0f - camX;
            const float xEnd = sx - 16.0f;
            if (boss.comboStep == 0) {
                const float pulse = 0.55f + 0.45f * std::sin(globalTime * 34.0f);
                WinPlatform::DrawQuad(xStart, ly - 16.0f, std::max(0.0f, xEnd - xStart), 32.0f, { magCol.r, magCol.g, magCol.b, 0.24f * pulse });
                WinPlatform::DrawQuad(xStart, ly - 2.0f, std::max(0.0f, xEnd - xStart), 4.0f, { goldCol.r, goldCol.g, goldCol.b, 0.85f * pulse });
            } else {
                const float headX = boss.iaiTargetX - camX;
                const float span = std::max(0.0f, (sx - 16.0f) - headX);
                const float hOriginY = sy - 70.0f + bob;
                WinPlatform::DrawQuad(headX, ly - 10.0f, span, 20.0f, inkCol);
                WinPlatform::DrawQuad(headX, ly - 6.0f, span, 12.0f, stalkMid);
                WinPlatform::DrawQuad(headX, ly - 2.0f, span, 4.0f, stalkNeon);
                for (float vx = headX + 18.0f; vx < sx - 18.0f; vx += 26.0f) {
                    WinPlatform::DrawTriangle(vx - 6.0f, ly - 9.0f, vx + 6.0f, ly - 9.0f, vx - 3.0f, ly - 21.0f, inkCol);
                    WinPlatform::DrawTriangle(vx - 3.5f, ly - 9.0f, vx + 3.5f, ly - 9.0f, vx - 2.0f, ly - 18.0f, magCol);
                    WinPlatform::DrawTriangle(vx - 6.0f, ly + 9.0f, vx + 6.0f, ly + 9.0f, vx - 3.0f, ly + 21.0f, inkCol);
                    WinPlatform::DrawTriangle(vx - 3.5f, ly + 9.0f, vx + 3.5f, ly + 9.0f, vx - 2.0f, ly + 18.0f, magCol);
                }
                WinPlatform::DrawRotatedQuad((sx - 16.0f + headX + span) * 0.5f, (ly + hOriginY) * 0.5f, 18.0f, std::fabs(ly - hOriginY) + 18.0f, 0.0f, inkCol);
                // Snarling sculpted lunge blossom jaws
                DrawInkSoftHalo(headX, ly, 36.0f, { magCol.r, magCol.g, magCol.b, 0.36f }, { magCol.r, magCol.g, magCol.b, 0.0f }, 14);
                drawSculptedPetal(headX + 4.0f, ly - 4.0f, -150.0f, 34.0f, 10.0f, { 0.52f, 0.06f, 0.16f, 1.0f }, magCol, goldCol);
                drawSculptedPetal(headX + 4.0f, ly + 4.0f,  150.0f, 34.0f, 10.0f, { 0.52f, 0.06f, 0.16f, 1.0f }, magCol, goldCol);
                drawSculptedPetal(headX + 6.0f, ly - 10.0f, -118.0f, 24.0f, 7.0f, stalkDark, emCol, goldCol);
                drawSculptedPetal(headX + 6.0f, ly + 10.0f,  118.0f, 24.0f, 7.0f, stalkDark, emCol, goldCol);
                DrawInkCircleApprox(headX + 4.0f, ly, 20.0f, inkCol);
                DrawInkCircleApprox(headX + 2.0f, ly, 11.0f, goldCol);
            }
        }

        // 3-Tier Sculpted Biomechanical Cyber-Lotus Crown (Pointed Tapered Petals + Ornate Noh Mask!)
        const float breathe = 1.0f + 0.055f * std::sin(globalTime * 3.4f) + (boss.state == InkBossState::ThornAwaken ? 0.12f : 0.0f);
        const Color4 deepCr{ 0.42f, 0.06f, 0.14f, 0.99f };
        const Color4 tipCr { 0.94f, 0.22f, 0.38f, 0.99f };
        const Color4 deepEm{ 0.05f, 0.28f, 0.24f, 0.99f };
        const Color4 tipEm { 0.16f, 0.84f, 0.62f, 0.99f };
        const Color4 deepGd{ 0.58f, 0.34f, 0.08f, 0.99f };
        const Color4 tipGd { 0.98f, 0.84f, 0.32f, 0.99f };
        const Color4 veinHi{ 0.98f, 0.92f, 0.68f, 0.72f };

        DrawInkSoftHalo(hx, hy, 56.0f * breathe, { tipEm.r, tipEm.g, tipEm.b, 0.16f }, { tipCr.r, tipCr.g, tipCr.b, 0.0f }, 16);

        // Tier 1 (Rear): 8 sculpted pointed outer sepals/petals alternating deep emerald-jade & crimson-rose
        for (int p = 0; p < 8; ++p) {
            const float ang = globalTime * 11.0f + (float)p * 45.0f;
            const float radA = ang * kInkDegToRad;
            const float bx = hx + std::cos(radA) * 14.0f;
            const float by = hy + std::sin(radA) * 14.0f;
            const bool jade = ((p & 1) != 0);
            drawSculptedPetal(bx, by, ang, 39.0f * breathe, 11.2f * breathe,
                              jade ? deepEm : deepCr, jade ? tipEm : tipCr,
                              jade ? Color4{ 0.56f, 1.0f, 0.84f, 0.78f } : Color4{ 1.0f, 0.66f, 0.52f, 0.78f });
        }

        // Tier 2 (Middle): 8 counter-rotating luminous gilded/crimson pointed inner petals
        DrawInkCircleApprox(hx, hy, 38.0f, inkCol);
        for (int p = 0; p < 8; ++p) {
            const float ang = -globalTime * 16.0f + (float)p * 45.0f + 22.5f;
            const float radA = ang * kInkDegToRad;
            const float bx = hx + std::cos(radA) * 9.0f;
            const float by = hy + std::sin(radA) * 9.0f;
            const bool goldP = ((p & 1) != 0);
            drawSculptedPetal(bx, by, ang, 27.5f * breathe, 7.8f * breathe,
                              goldP ? deepGd : deepCr, goldP ? tipGd : Color4{ 0.98f, 0.36f, 0.44f, 0.99f }, veinHi);
        }

        // Orbiting glowing golden pollen stamens around the lotus heart
        for (int st = 0; st < 6; ++st) {
            const float a = globalTime * 1.8f + (float)st * (kInkPi / 3.0f);
            const float sx0 = hx + std::cos(a) * 14.0f;
            const float sy0 = hy + std::sin(a) * 14.0f;
            const float sx1 = hx + std::cos(a) * 23.5f;
            const float sy1 = hy + std::sin(a) * 23.5f;
            WinPlatform::DrawRotatedQuad((sx0 + sx1) * 0.5f, (sy0 + sy1) * 0.5f, 10.0f, 1.8f, a * kInkRadToDeg, inkCol);
            DrawInkCircleApprox(sx1, sy1, 5.4f, inkCol);
            DrawInkCircleApprox(sx1, sy1, 3.2f, tipGd);
        }

        // Tier 3 (Core): Ornate Octagonal Cyber-Noh Porcelain Lotus Mask (hidden when painted m_lotusMaskTex mounts in Pass 2 HDR)
        if (m_lotusMaskTex == 0) {
            const Color4 maskBase = hitFlash ? Color4{ 1.0f, 0.98f, 0.88f, 1.0f } : Color4{ 0.94f, 0.88f, 0.72f, 1.0f };
            const Color4 maskShade{ 0.74f, 0.62f, 0.46f, 1.0f };
            WinPlatform::DrawPolyQuad(hx - 15.0f, hy - 12.0f, inkCol, hx + 15.0f, hy - 12.0f, inkCol,
                                      hx + 12.0f, hy + 12.0f, inkCol, hx - 12.0f, hy + 12.0f, inkCol);
            WinPlatform::DrawTriangle(hx - 12.0f, hy + 10.0f, hx + 12.0f, hy + 10.0f, hx, hy + 19.0f, inkCol);
            WinPlatform::DrawTriangle(hx - 14.5f, hy - 10.0f, hx + 14.5f, hy - 10.0f, hx, hy - 18.0f, inkCol);
            WinPlatform::DrawPolyQuad(hx - 12.5f, hy - 9.5f, maskBase, hx + 12.5f, hy - 9.5f, maskBase,
                                      hx + 10.0f, hy + 9.5f, maskShade, hx - 10.0f, hy + 9.5f, maskShade);
            WinPlatform::DrawTriangle(hx - 10.0f, hy + 8.0f, hx + 10.0f, hy + 8.0f, hx, hy + 15.5f, maskShade);
            WinPlatform::DrawTriangle(hx - 12.0f, hy - 8.5f, hx + 12.0f, hy - 8.5f, hx, hy - 14.5f, maskBase);
            WinPlatform::DrawRotatedQuad(hx, hy - 9.5f, 5.0f, 5.0f, 45.0f, tipCr);
            WinPlatform::DrawRotatedQuad(hx - 9.5f, hy + 2.5f, 4.5f, 1.6f, 26.0f, { tipCr.r, tipCr.g, tipCr.b, 0.75f });
            WinPlatform::DrawRotatedQuad(hx + 9.5f, hy + 2.5f, 4.5f, 1.6f, -26.0f, { tipCr.r, tipCr.g, tipCr.b, 0.75f });
            WinPlatform::DrawTriangle(hx - 11.0f, hy - 5.2f, hx - 2.4f, hy - 1.4f, hx - 4.5f, hy + 1.4f, inkCol);
            WinPlatform::DrawTriangle(hx + 11.0f, hy - 5.2f, hx + 2.4f, hy - 1.4f, hx + 4.5f, hy + 1.4f, inkCol);
            WinPlatform::DrawTriangle(hx - 8.6f, hy - 3.6f, hx - 3.6f, hy - 1.5f, hx - 5.2f, hy + 0.1f, boss.bossPhase >= 1 ? magCol : cyanTr);
            WinPlatform::DrawTriangle(hx + 8.6f, hy - 3.6f, hx + 3.6f, hy - 1.5f, hx + 5.2f, hy + 0.1f, boss.bossPhase >= 1 ? magCol : cyanTr);
            const float roar = (boss.state == InkBossState::ThornAwaken || boss.state == InkBossState::LotusLunge) ? 3.2f : 0.0f;
            WinPlatform::DrawTriangle(hx - 8.2f, hy + 5.2f, hx + 8.2f, hy + 5.2f, hx, hy + 10.6f + roar, inkCol);
            WinPlatform::DrawTriangle(hx - 5.8f, hy + 5.8f, hx + 5.8f, hy + 5.8f, hx, hy + 9.2f + roar * 0.8f, tipCr);
            WinPlatform::DrawTriangle(hx - 4.2f, hy + 5.2f, hx - 1.8f, hy + 5.2f, hx - 3.0f, hy + 7.6f, maskBase);
            WinPlatform::DrawTriangle(hx + 1.8f, hy + 5.2f, hx + 4.2f, hy + 5.2f, hx + 3.0f, hy + 7.6f, maskBase);
        }

        // Boss #9 projectiles (kind 10=Seed, 11=PetalBoomerang, 12=PollenOrb — all with crisp dark ink outlines!)
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active) continue;
            const float bx = bl.x - camX, bxY = bl.y - camY;
            const float age = std::max(0.0f, bl.maxTimer - bl.timer);
            if (bl.kind == 10) {
                const bool isBlue = (bl.rallyCount == 1);
                const Color4 sc = SemProjCol(isBlue, bl.reflected, 1.0f);
                if (bl.reflected) {
                    drawParryTrail(bx, bxY, bl.vx, bl.vy, 60.0f, kReflectedGold);
                    DrawInkSoftHalo(bx, bxY, 24.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, 0.36f }, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, 0.0f }, 12);
                    DrawInkCircleApprox(bx, bxY, 19.0f, kProjInkRim);
                    DrawInkCircleApprox(bx, bxY, 13.5f, kReflectedGold);
                    DrawInkCircleApprox(bx, bxY, 6.5f, { 1.0f, 0.99f, 0.94f, 1.0f });
                } else if (!bl.falling) {
                    const float pSc = bladeScaleIn(age, 0.14f);
                    DrawInkSoftHalo(bx, bxY, 20.0f * pSc, { sc.r, sc.g, sc.b, 0.26f }, { sc.r, sc.g, sc.b, 0.0f }, 10);
                    WinPlatform::DrawRotatedQuad(bx, bxY, 18.5f * pSc, 18.5f * pSc, age * 480.0f, kProjInkRim);
                    WinPlatform::DrawRotatedQuad(bx, bxY, 14.5f * pSc, 14.5f * pSc, age * 480.0f, sc);
                    DrawInkCircleApprox(bx, bxY, 9.0f * pSc, isBlue ? kParryBlueHi : kLethalRedHi);
                } else {
                    const float open = bladeScaleIn(age, 0.18f);
                    const float fade = bladeFadeOut(bl.timer, 0.30f);
                    const float flap = std::sin(globalTime * 11.0f + bx) * 4.0f;
                    const Color4 rimO{ kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, fade };
                    DrawInkSoftHalo(bx, bxY, 22.0f * open, { sc.r, sc.g, sc.b, 0.24f * fade }, { sc.r, sc.g, sc.b, 0.0f }, 12);
                    // Crisp dark ink outline behind parachute wings so blue seeds pop cleanly against bright skies!
                    WinPlatform::DrawTriangle(bx - 22.0f * open, bxY - 12.0f * open + flap, bx, bxY - 2.0f * open, bx - 5.5f * open, bxY - 21.5f * open, rimO);
                    WinPlatform::DrawTriangle(bx + 22.0f * open, bxY - 12.0f * open - flap, bx, bxY - 2.0f * open, bx + 5.5f * open, bxY - 21.5f * open, rimO);
                    WinPlatform::DrawTriangle(bx - 19.5f * open, bxY - 12.0f * open + flap, bx, bxY - 4.2f * open, bx - 6.2f * open, bxY - 18.8f * open, { sc.r, sc.g, sc.b, fade });
                    WinPlatform::DrawTriangle(bx + 19.5f * open, bxY - 12.0f * open - flap, bx, bxY - 4.2f * open, bx + 6.2f * open, bxY - 18.8f * open, { sc.r, sc.g, sc.b, fade });
                    DrawInkCircleApprox(bx, bxY, 19.5f * open, rimO);
                    DrawInkCircleApprox(bx, bxY, 13.8f * open, { sc.r, sc.g, sc.b, fade });
                    if (isBlue) WinPlatform::DrawQuad(bx - 4.0f, bxY - 4.0f, 8.0f, 8.0f, { 0.94f, 0.99f, 1.0f, fade });
                }
            } else if (bl.kind == 11) {
                const float sc = bladeScaleIn(age, 0.18f);
                const float fade = bladeFadeOut(bl.timer, 0.22f);
                const float deg = bl.angleRad * kInkRadToDeg;
                const Color4 bc = SemProjCol(bl.parryable, bl.reflected, fade);
                const Color4 rimO{ kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, fade };
                if (bl.reflected) drawParryTrail(bx, bxY, bl.vx, bl.vy, 56.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                DrawInkSoftHalo(bx, bxY, 24.0f * sc, { bc.r, bc.g, bc.b, 0.26f * fade }, { bc.r, bc.g, bc.b, 0.0f }, 12);
                for (int kp = 0; kp < 4; ++kp) {
                    const float pa = deg + (float)kp * 90.0f;
                    const float pr = pa * kInkDegToRad;
                    WinPlatform::DrawRotatedQuad(bx + std::cos(pr) * 12.0f * sc, bxY + std::sin(pr) * 12.0f * sc, 21.5f * sc, 11.2f * sc, pa, rimO);
                    WinPlatform::DrawRotatedQuad(bx + std::cos(pr) * 12.0f * sc, bxY + std::sin(pr) * 12.0f * sc, 17.5f * sc, 7.6f * sc, pa, bc);
                }
                DrawInkCircleApprox(bx, bxY, 10.5f * sc, rimO);
                DrawInkCircleApprox(bx, bxY, 7.5f * sc, { 0.94f, 0.99f, 1.0f, fade });
            } else if (bl.kind == 12) {
                const float sc = bladeScaleIn(age, 0.20f);
                const float fade = bladeFadeOut(bl.timer, 0.28f);
                const bool isBlue = (bl.rallyCount == 1 || bl.parryable);
                const Color4 pc = SemProjCol(isBlue, bl.reflected, fade);
                if (bl.reflected) drawParryTrail(bx, bxY, bl.vx, bl.vy, 54.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                DrawInkSoftHalo(bx, bxY, 22.0f * sc, { pc.r, pc.g, pc.b, 0.26f * fade }, { pc.r, pc.g, pc.b, 0.0f }, 10);
                DrawInkCircleApprox(bx, bxY, 21.0f * sc, { kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, fade });
                DrawInkCircleApprox(bx, bxY, 14.5f * sc, pc);
                WinPlatform::DrawQuad(bx - 3.0f * sc, bxY - 3.0f * sc, 6.0f * sc, 6.0f * sc, { 0.96f, 0.99f, 1.0f, fade });
            }
        }
        return;
    }

    if (boss.bossType == 9) {
        // Boss #10: Abyssal Galleon / 沧溟妖舰 (Captain Brineybeard ship + P3 Cala Maria Cyber-Medusa!)
        const float sx = boss.x + recoilX - camX, sy = boss.y + recoilY - camY;
        const bool p2 = (boss.hp <= 8 && boss.hp > 4);
        const bool p3 = (boss.hp <= 4);
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const Color4 hullInk = hitFlash ? Color4{ 1.0f, 0.96f, 0.84f, 1.0f } : Color4{ 0.07f, 0.07f, 0.11f, 1.0f };
        const Color4 seaCyan{ 0.09f, 0.92f, 1.0f, 0.98f };
        const Color4 violet{ 0.72f, 0.30f, 1.0f, 0.98f };
        const Color4 goldCol{ 1.0f, 0.84f, 0.24f, 0.98f };
        const Color4 crimCol{ 0.96f, 0.18f, 0.34f, 0.98f };
        const float fy = boss.floorY - camY;

        // Animated glowing dark-ink sea wave strip along right harbor side
        const float wStart = (boss.arenaRight - 270.0f) - camX;
        const float wEnd = (boss.arenaRight + 10.0f) - camX;
        WinPlatform::DrawQuad(wStart, fy - 8.0f, std::max(0.0f, wEnd - wStart), 20.0f, { 0.04f, 0.12f, 0.20f, 0.90f });
        for (float wx = wStart + 6.0f; wx < wEnd - 12.0f; wx += 26.0f) {
            const float wy = fy - 8.0f + std::sin(globalTime * 4.5f + wx * 0.07f) * 3.5f;
            WinPlatform::DrawQuad(wx, wy, 18.0f, 3.0f, { seaCyan.r, seaCyan.g, seaCyan.b, 0.72f });
        }

        // Wide JawLaser beam (lines[0])
        if (boss.lines[0].active) {
            const InkBossHazardLine& ln = boss.lines[0];
            const float lx1 = ln.x1 - camX, ly1 = ln.y1 - camY, lx2 = ln.x2 - camX;
            const float lw = std::max(0.0f, lx1 - lx2);
            if (!ln.lethal) {
                const float u = std::max(0.0f, std::min(1.0f, 1.0f - ln.timer / std::max(0.01f, ln.maxTimer)));
                const float pulse = 0.55f + 0.45f * std::sin(globalTime * 34.0f);
                WinPlatform::DrawQuad(lx2, ly1 - 15.0f, lw, 30.0f, { seaCyan.r, seaCyan.g, seaCyan.b, (0.18f + 0.18f * u) * pulse });
                WinPlatform::DrawQuad(lx2, ly1 - 2.5f, lw, 5.0f, { goldCol.r, goldCol.g, goldCol.b, (0.55f + 0.40f * u) * pulse });
            } else {
                const float el = std::max(0.0f, ln.maxTimer - ln.timer);
                const float sc = std::min(1.0f, el / 0.05f) * std::min(1.0f, ln.timer / 0.12f);
                WinPlatform::DrawQuad(lx2, ly1 - 16.0f * sc, lw, 32.0f * sc, { crimCol.r, crimCol.g, crimCol.b, 0.65f });
                WinPlatform::DrawQuad(lx2, ly1 - 11.0f * sc, lw, 22.0f * sc, { seaCyan.r, seaCyan.g, seaCyan.b, 0.92f });
                WinPlatform::DrawQuad(lx2, ly1 - 4.5f * sc, lw, 9.0f * sc, { 0.95f, 1.0f, 1.0f, 1.0f });
            }
        }

        if (!p3) {
            // P1/P2 Living Cyber-Ink Dragon-Prow Ghost Junk Warship (sculpted eastern junk + battened sail!)
            const float bob = std::sin(globalTime * 2.8f) * 3.5f;
            const float by = sy + bob;
            const Color4 deckDark{ 0.08f, 0.09f, 0.14f, 0.99f };
            const Color4 plankMid{ 0.16f, 0.14f, 0.22f, 0.99f };
            const Color4 sailDeep{ 0.28f, 0.10f, 0.48f, 0.96f };
            const Color4 sailEdge{ 0.68f, 0.26f, 0.96f, 0.98f };
            DrawInkSoftHalo(sx, by - 56.0f, 76.0f, { seaCyan.r, seaCyan.g, seaCyan.b, 0.20f }, { violet.r, violet.g, violet.b, 0.0f }, 16);

            // Storm-whipped top mast pennant ribbon
            const float flagWave = std::sin(globalTime * 8.5f) * 5.0f;
            WinPlatform::DrawPolyQuad(sx - 2.0f, by - 126.0f, crimCol, sx + 28.0f, by - 122.0f + flagWave, crimCol,
                                      sx + 24.0f, by - 116.0f + flagWave, { 0.56f, 0.08f, 0.18f, 0.92f }, sx - 2.0f, by - 118.0f, crimCol);

            // Tall tapered lacquered mast + curved ribbed Eastern junk sail with bamboo battens
            WinPlatform::DrawPolyQuad(sx - 4.0f, by - 126.0f, kProjInkRim, sx + 3.0f, by - 126.0f, kProjInkRim,
                                      sx + 4.5f, by - 46.0f, kProjInkRim, sx - 5.0f, by - 46.0f, kProjInkRim);
            WinPlatform::DrawQuad(sx - 1.5f, by - 124.0f, 3.0f, 78.0f, goldCol);
            const float sailBillow = 5.0f + std::sin(globalTime * 4.2f) * 3.5f;
            // Outer ink silhouette of curved fan-shaped junk sail
            WinPlatform::DrawPolyQuad(sx - 2.0f, by - 118.0f, kProjInkRim, sx + 38.0f + sailBillow * 0.4f, by - 104.0f, kProjInkRim,
                                      sx + 46.0f + sailBillow, by - 64.0f, kProjInkRim, sx - 2.0f, by - 56.0f, kProjInkRim);
            // Shaded violet-indigo sail cloth
            WinPlatform::DrawPolyQuad(sx + 1.0f, by - 115.0f, sailEdge, sx + 35.0f + sailBillow * 0.4f, by - 102.0f, sailDeep,
                                      sx + 43.0f + sailBillow, by - 66.0f, sailDeep, sx + 1.0f, by - 59.0f, sailEdge);
            // 4 horizontal bamboo battens + glowing cyan sail rune stripe
            for (int bi = 0; bi < 4; ++bi) {
                const float u = (float)(bi + 1) / 5.0f;
                const float by0 = (by - 115.0f) + u * 56.0f;
                const float bx1 = sx + (33.0f + u * 11.0f + sailBillow * u);
                WinPlatform::DrawRotatedQuad((sx + 1.0f + bx1) * 0.5f, by0 + 2.0f, bx1 - sx, 2.8f, 9.0f - u * 4.0f, kProjInkRim);
                WinPlatform::DrawRotatedQuad((sx + 1.0f + bx1) * 0.5f, by0 + 2.0f, bx1 - sx - 2.0f, 1.2f, 9.0f - u * 4.0f, goldCol);
            }
            WinPlatform::DrawRotatedQuad(sx + 19.0f + sailBillow * 0.5f, by - 84.0f, 11.0f, 11.0f, 45.0f, { seaCyan.r, seaCyan.g, seaCyan.b, 0.72f });

            // Stern pagoda poop-deck cabin + curved eaves + hanging glowing brass lantern
            WinPlatform::DrawQuad(sx + 16.0f, by - 72.0f, 34.0f, 22.0f, kProjInkRim);
            WinPlatform::DrawQuad(sx + 18.0f, by - 70.0f, 30.0f, 18.0f, deckDark);
            WinPlatform::DrawQuad(sx + 23.0f, by - 65.0f, 8.0f, 8.0f, { goldCol.r, goldCol.g, goldCol.b, 0.85f });
            WinPlatform::DrawQuad(sx + 35.0f, by - 65.0f, 8.0f, 8.0f, { seaCyan.r, seaCyan.g, seaCyan.b, 0.78f });
            // Upturned pagoda eave roof above stern cabin
            WinPlatform::DrawPolyQuad(sx + 10.0f, by - 70.0f, kProjInkRim, sx + 56.0f, by - 72.0f, kProjInkRim,
                                      sx + 48.0f, by - 82.0f, kProjInkRim, sx + 18.0f, by - 82.0f, kProjInkRim);
            WinPlatform::DrawPolyQuad(sx + 12.0f, by - 71.0f, crimCol, sx + 54.0f, by - 73.0f, crimCol,
                                      sx + 47.0f, by - 79.0f, { 0.44f, 0.08f, 0.14f, 1.0f }, sx + 19.0f, by - 79.0f, { 0.44f, 0.08f, 0.14f, 1.0f });
            // Hanging swaying lantern off stern eave
            const float lanSway = std::sin(globalTime * 5.2f) * 2.5f;
            WinPlatform::DrawQuad(sx + 53.0f, by - 72.0f, 1.5f, 12.0f, goldCol);
            DrawInkSoftHalo(sx + 53.5f + lanSway, by - 58.0f, 12.0f, { goldCol.r, goldCol.g, goldCol.b, 0.36f }, { goldCol.r, goldCol.g, goldCol.b, 0.0f }, 8);
            DrawInkCircleApprox(sx + 53.5f + lanSway, by - 58.0f, 8.0f, kProjInkRim);
            DrawInkCircleApprox(sx + 53.5f + lanSway, by - 58.0f, 5.2f, goldCol);

            // Curved armored warship hull with layered dark timber strakes & upturned bow prow
            WinPlatform::DrawPolyQuad(sx - 64.0f, by - 54.0f, kProjInkRim, sx + 52.0f, by - 52.0f, kProjInkRim,
                                      sx + 42.0f, by - 3.0f, kProjInkRim, sx - 48.0f, by - 3.0f, kProjInkRim);
            WinPlatform::DrawPolyQuad(sx - 60.0f, by - 51.0f, plankMid, sx + 49.0f, by - 49.0f, deckDark,
                                      sx + 39.0f, by - 6.0f, hullInk, sx - 46.0f, by - 6.0f, hullInk);
            // Horizontal hull strake lines + neon cyan trim rail + brass portholes
            WinPlatform::DrawPolyQuad(sx - 62.0f, by - 52.0f, seaCyan, sx + 50.0f, by - 50.0f, seaCyan,
                                      sx + 49.0f, by - 46.5f, { 0.04f, 0.46f, 0.60f, 0.96f }, sx - 60.0f, by - 48.0f, { 0.04f, 0.46f, 0.60f, 0.96f });
            WinPlatform::DrawQuad(sx - 51.0f, by - 33.0f, 95.0f, 2.0f, { 0.04f, 0.05f, 0.08f, 0.86f });
            WinPlatform::DrawQuad(sx - 48.0f, by - 19.0f, 89.0f, 2.0f, { 0.04f, 0.05f, 0.08f, 0.86f });
            for (int pi = 0; pi < 3; ++pi) {
                const float px = sx - 26.0f + (float)pi * 24.0f;
                DrawInkCircleApprox(px, by - 26.0f, 11.0f, kProjInkRim);
                DrawInkCircleApprox(px, by - 26.0f, 8.2f, goldCol);
                DrawInkCircleApprox(px, by - 26.0f, 4.8f, p2 ? crimCol : seaCyan);
            }

            // Sculpted upturned Dragon-Head Figurehead Prow on left bow (hidden when m_galleonMaskTex mounts in Pass 2 HDR)
            const float jawOpen = (p2 && boss.state == InkBossState::JawLaser) ? 13.0f : (p2 ? 5.5f : 1.5f);
            if (m_galleonMaskTex == 0) {
                WinPlatform::DrawPolyQuad(sx - 56.0f, by - 54.0f, kProjInkRim, sx - 80.0f, by - 62.0f - jawOpen * 0.5f, kProjInkRim,
                                          sx - 76.0f, by - 44.0f - jawOpen * 0.5f, kProjInkRim, sx - 52.0f, by - 36.0f, kProjInkRim);
                WinPlatform::DrawPolyQuad(sx - 55.0f, by - 51.0f, crimCol, sx - 76.0f, by - 58.0f - jawOpen * 0.5f, crimCol,
                                          sx - 73.0f, by - 47.0f - jawOpen * 0.5f, { 0.54f, 0.08f, 0.16f, 1.0f }, sx - 53.0f, by - 40.0f, { 0.54f, 0.08f, 0.16f, 1.0f });
                WinPlatform::DrawTriangle(sx - 64.0f, by - 55.0f, sx - 56.0f, by - 54.0f, sx - 50.0f, by - 71.0f, goldCol);
                WinPlatform::DrawTriangle(sx - 68.0f, by - 53.0f - jawOpen * 0.3f, sx - 60.0f, by - 50.0f - jawOpen * 0.3f, sx - 63.0f, by - 47.0f - jawOpen * 0.3f, seaCyan);
                WinPlatform::DrawPolyQuad(sx - 52.0f, by - 34.0f, kProjInkRim, sx - 74.0f, by - 38.0f + jawOpen, kProjInkRim,
                                          sx - 70.0f, by - 26.0f + jawOpen, kProjInkRim, sx - 48.0f, by - 22.0f, kProjInkRim);
                WinPlatform::DrawPolyQuad(sx - 51.0f, by - 32.0f, { 0.48f, 0.08f, 0.14f, 1.0f }, sx - 71.0f, by - 35.0f + jawOpen, crimCol,
                                          sx - 68.0f, by - 28.0f + jawOpen, { 0.34f, 0.05f, 0.10f, 1.0f }, sx - 49.0f, by - 24.0f, { 0.34f, 0.05f, 0.10f, 1.0f });
            }
            if (p2) {
                DrawInkSoftHalo(sx - 60.0f, by - 40.0f, 16.0f + jawOpen * 0.7f, { seaCyan.r, seaCyan.g, seaCyan.b, 0.55f }, { seaCyan.r, seaCyan.g, seaCyan.b, 0.0f }, 10);
                DrawInkCircleApprox(sx - 60.0f, by - 40.0f, 9.0f, { 0.92f, 1.0f, 1.0f, 1.0f });
            }

            // Sculpted Bronze Forecastle Deck Cannon mounted on timber carriage (anchored solidly to deck!)
            WinPlatform::DrawPolyQuad(sx - 44.0f, by - 56.0f, kProjInkRim, sx - 16.0f, by - 56.0f, kProjInkRim,
                                      sx - 12.0f, by - 48.0f, kProjInkRim, sx - 46.0f, by - 48.0f, kProjInkRim);
            WinPlatform::DrawPolyQuad(sx - 58.0f, by - 67.0f, kProjInkRim, sx - 20.0f, by - 69.0f, kProjInkRim,
                                      sx - 20.0f, by - 53.0f, kProjInkRim, sx - 58.0f, by - 55.0f, kProjInkRim);
            WinPlatform::DrawPolyQuad(sx - 55.0f, by - 64.5f, plankMid, sx - 23.0f, by - 66.0f, hullInk,
                                      sx - 23.0f, by - 56.0f, hullInk, sx - 55.0f, by - 57.5f, plankMid);
            WinPlatform::DrawQuad(sx - 60.0f, by - 69.0f, 6.5f, 16.0f, kProjInkRim);
            WinPlatform::DrawQuad(sx - 58.5f, by - 67.5f, 3.8f, 13.0f, goldCol);
            WinPlatform::DrawQuad(sx - 38.0f, by - 66.5f, 3.0f, 11.5f, goldCol);
        } else {
            // P3 Floating Cyber-Medusa Siren Head
            const float bob = std::sin(globalTime * 3.4f) * 4.0f;
            const float by = sy + bob;
            DrawInkSoftHalo(sx, by, 56.0f, { violet.r, violet.g, violet.b, 0.34f }, { seaCyan.r, seaCyan.g, seaCyan.b, 0.0f }, 16);
            // 6 animated sinusoidal cyan-violet cable-serpents (skip procedural dots when painted Medusa m_galleonMaskTex is loaded!)
            if (m_galleonMaskTex == 0) {
                for (int si = 0; si < 6; ++si) {
                    const float baseAng = (-135.0f + (float)si * 54.0f) * kInkDegToRad;
                    for (int seg = 1; seg <= 4; ++seg) {
                        const float dist = (float)seg * 12.0f;
                        const float wave = std::sin(globalTime * 7.0f + (float)si * 1.1f + (float)seg) * 5.0f;
                        const float px = sx + std::cos(baseAng) * dist - std::sin(baseAng) * wave;
                        const float py = by + std::sin(baseAng) * dist + std::cos(baseAng) * wave;
                        DrawInkCircleApprox(px, py, 7.8f - (float)seg * 0.8f, kProjInkRim);
                        DrawInkCircleApprox(px, py, 6.0f - (float)seg * 0.8f, (si & 1) ? seaCyan : violet);
                    }
                }
            }
            if (boss.state == InkBossState::MedusaGaze) {
                const float pulse = 0.55f + 0.45f * std::sin(globalTime * 38.0f);
                DrawInkSoftHalo(sx, by, 44.0f + 16.0f * pulse, { 1.0f, 0.96f, 0.82f, 0.45f * pulse }, { violet.r, violet.g, violet.b, 0.0f }, 14);
            }
            // Sculpted cyber-Medusa siren visage (hidden when m_galleonMaskTex mounts in Pass 2 HDR)
            if (m_galleonMaskTex == 0) {
                WinPlatform::DrawPolyQuad(sx - 15.0f, by - 14.0f, hullInk, sx + 15.0f, by - 14.0f, hullInk,
                                          sx + 11.0f, by + 13.0f, hullInk, sx - 11.0f, by + 13.0f, hullInk);
                WinPlatform::DrawTriangle(sx - 11.0f, by + 11.0f, sx + 11.0f, by + 11.0f, sx, by + 20.0f, hullInk);
                WinPlatform::DrawTriangle(sx - 16.0f, by - 12.0f, sx - 5.0f, by - 14.0f, sx - 14.0f, by - 26.0f, goldCol);
                WinPlatform::DrawTriangle(sx + 5.0f,  by - 14.0f, sx + 16.0f, by - 12.0f, sx + 14.0f, by - 26.0f, goldCol);
                WinPlatform::DrawPolyQuad(sx - 12.0f, by - 11.0f, { 0.16f, 0.28f, 0.34f, 1.0f }, sx + 12.0f, by - 11.0f, { 0.16f, 0.28f, 0.34f, 1.0f },
                                          sx + 9.0f, by + 10.0f, { 0.10f, 0.16f, 0.22f, 1.0f }, sx - 9.0f, by + 10.0f, { 0.10f, 0.16f, 0.22f, 1.0f });
                WinPlatform::DrawTriangle(sx - 9.0f, by + 8.5f, sx + 9.0f, by + 8.5f, sx, by + 16.5f, { 0.10f, 0.16f, 0.22f, 1.0f });
                WinPlatform::DrawRotatedQuad(sx, by - 9.0f, 4.5f, 4.5f, 45.0f, violet);
                WinPlatform::DrawTriangle(sx - 11.0f, by - 5.5f, sx - 2.0f, by - 1.5f, sx - 5.0f, by + 1.0f, seaCyan);
                WinPlatform::DrawTriangle(sx + 11.0f, by - 5.5f, sx + 2.0f, by - 1.5f, sx + 5.0f, by + 1.0f, seaCyan);
                WinPlatform::DrawTriangle(sx - 6.5f, by + 6.5f, sx + 6.5f, by + 6.5f, sx, by + 11.5f, violet);
            }
        }

        // Boss #10 projectiles (13=Cannonball, 14=Fish/Shark, 15=Medusa Ring, 16=Electric Eel)
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active) continue;
            const float bx = bl.x - camX, bxY = bl.y - camY;
            const float age = std::max(0.0f, bl.maxTimer - bl.timer);
            if (bl.kind == 13) {
                const float sc = bladeScaleIn(age, 0.12f);
                const float fade = bladeFadeOut(bl.timer, 0.24f);
                const Color4 rim = SemProjCol(bl.parryable, bl.reflected, fade);
                if (bl.reflected) drawParryTrail(bx, bxY, bl.vx, bl.vy, 54.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                DrawInkSoftHalo(bx, bxY, 26.0f * sc, { rim.r, rim.g, rim.b, 0.42f * fade }, { rim.r, rim.g, rim.b, 0.0f }, 12);
                DrawInkCircleApprox(bx, bxY, 22.0f * sc, { hullInk.r, hullInk.g, hullInk.b, fade });
                DrawInkCircleApprox(bx, bxY, 16.0f * sc, rim);
                if (!bl.parryable && !bl.reflected) DrawInkCircleApprox(bx, bxY, 9.0f * sc, { 0.18f, 0.06f, 0.08f, fade });
                else DrawInkCircleApprox(bx, bxY, 7.0f * sc, { 0.96f, 0.99f, 1.0f, fade });
            } else if (bl.kind == 14) {
                const bool isShark = (bl.rallyCount == 1);
                const float fade = bl.falling ? bladeFadeOut(bl.timer, 0.28f) : 1.0f;
                const Color4 finCol = SemProjCol(bl.parryable, bl.reflected, fade);
                if (!bl.falling) {
                    const float pulse = 0.55f + 0.45f * std::sin(globalTime * 34.0f);
                    WinPlatform::DrawQuad(bx - 24.0f, fy - 7.0f, 48.0f, 6.0f, { finCol.r, finCol.g, finCol.b, 0.72f * pulse });
                    if (isShark) {
                        WinPlatform::DrawTriangle(bx - 13.0f, fy - 4.0f, bx + 13.0f, fy - 4.0f, bx, fy - 18.0f, { finCol.r, finCol.g, finCol.b, 0.65f * pulse });
                    } else {
                        const float lSc = bladeScaleIn(age, 0.20f);
                        WinPlatform::DrawTriangle(bx - 16.0f * lSc, bxY, bx + 14.0f * lSc, bxY - 8.0f * lSc, bx + 14.0f * lSc, bxY + 8.0f * lSc, hullInk);
                        WinPlatform::DrawTriangle(bx - 4.0f * lSc, bxY - 5.0f * lSc, bx + 8.0f * lSc, bxY - 5.0f * lSc, bx + 4.0f * lSc, bxY - 15.0f * lSc, finCol);
                    }
                } else if (!isShark) {
                    DrawInkSoftHalo(bx, bxY, 22.0f, { finCol.r, finCol.g, finCol.b, 0.34f * fade }, { finCol.r, finCol.g, finCol.b, 0.0f }, 10);
                    WinPlatform::DrawTriangle(bx - 18.0f, bxY, bx + 16.0f, bxY - 9.0f, bx + 16.0f, bxY + 9.0f, { hullInk.r, hullInk.g, hullInk.b, fade });
                    WinPlatform::DrawTriangle(bx - 15.0f, bxY, bx + 11.0f, bxY - 6.0f, bx + 11.0f, bxY + 6.0f,
                                              bl.parryable ? Color4{ 0.14f, 0.34f, 0.44f, fade } : Color4{ 0.32f, 0.10f, 0.14f, fade });
                    WinPlatform::DrawTriangle(bx - 5.0f, bxY - 5.0f, bx + 9.0f, bxY - 5.0f, bx + 4.0f, bxY - 17.0f, finCol);
                    if (bl.parryable) WinPlatform::DrawQuad(bx - 6.0f, bxY - 17.0f, 12.0f, 2.5f, { 0.88f, 1.0f, 1.0f, fade });
                } else {
                    DrawInkSoftHalo(bx, bxY, 26.0f, { finCol.r, finCol.g, finCol.b, 0.36f * fade }, { finCol.r, finCol.g, finCol.b, 0.0f }, 12);
                    WinPlatform::DrawTriangle(bx - 20.0f, bxY + 14.0f, bx + 20.0f, bxY + 14.0f, bx + 6.0f, bxY - 20.0f, { hullInk.r, hullInk.g, hullInk.b, fade });
                    WinPlatform::DrawTriangle(bx - 14.0f, bxY + 12.0f, bx + 14.0f, bxY + 12.0f, bx + 5.0f, bxY - 14.0f, { 0.16f, 0.26f, 0.36f, fade });
                    WinPlatform::DrawQuad(bx - 9.0f, bxY - 20.0f, 18.0f, 3.2f, finCol);
                }
            } else if (bl.kind == 15) {
                // Expanding Medusa Petrification Wave Ring (unparryable dash-through wave -> unified Crimson-Red!)
                const float ox = bl.originX - camX, oy = bl.originY - camY;
                const float r = bl.radius;
                const float inA = std::max(0.0f, std::min(1.0f, (r - 24.0f) / 34.0f));
                const float outA = std::max(0.0f, std::min(1.0f, (620.0f - r) / 160.0f));
                const float fade = inA * outA * bladeFadeOut(bl.timer, 0.45f);
                const Color4 rc = (bl.rallyCount == 1) ? Color4{ kLethalRedHi.r, kLethalRedHi.g, kLethalRedHi.b, 0.46f * fade }
                                                       : Color4{ kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.96f * fade };
                constexpr int kSegs = 28;
                const float segLen = (6.2831853f * r) / (float)kSegs + 2.5f;
                for (int si = 0; si < kSegs; ++si) {
                    const float a = ((float)si / (float)kSegs) * 6.2831853f;
                    const float px = ox + std::cos(a) * r;
                    const float py = oy + std::sin(a) * r;
                    const float deg = a * kInkRadToDeg + 90.0f;
                    WinPlatform::DrawRotatedQuad(px, py, segLen, 9.0f, deg, { rc.r, rc.g, rc.b, 0.35f * fade });
                    WinPlatform::DrawRotatedQuad(px, py, segLen, 4.0f, deg, rc);
                }
            } else if (bl.kind == 16) {
                // Sinuous Electric Eel (unified: Blue=parryable, Red=unparryable lethal, Gold=reflected)
                const float sc = bladeScaleIn(age, 0.22f);
                const float fade = bladeFadeOut(bl.timer, 0.30f);
                const Color4 ec = SemProjCol(bl.parryable, bl.reflected, fade);
                if (bl.reflected) drawParryTrail(bx, bxY, bl.vx, bl.vy, 54.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                for (int seg = 0; seg < 4; ++seg) {
                    const float ex = bx + (float)seg * 10.0f * sc;
                    const float ey = bxY + std::sin(globalTime * 11.0f + (float)seg * 0.9f) * 3.8f;
                    DrawInkCircleApprox(ex, ey, ((seg == 0) ? 14.0f : (10.0f - (float)seg * 1.2f)) * sc, { hullInk.r, hullInk.g, hullInk.b, fade });
                    DrawInkCircleApprox(ex, ey, ((seg == 0) ? 10.0f : (7.0f - (float)seg * 0.9f)) * sc, ec);
                }
            }
        }
        return;
    }

    if (boss.bossType == 10) {
        // Boss #11: Concert Twins / 双煞 (赤刃 Ground Striker + 青鸢 Aerial Diver)
        const Color4 crimCol{ 1.00f, 0.22f, 0.36f, 0.98f };
        const Color4 crimDim{ 0.72f, 0.12f, 0.22f, 0.92f };
        const Color4 cyanCol{ 0.18f, 0.96f, 1.00f, 0.98f };
        const Color4 cyanDim{ 0.10f, 0.56f, 0.72f, 0.92f };
        const Color4 goldCol{ 1.00f, 0.86f, 0.34f, 0.98f };
        const Color4 inkCol { 0.06f, 0.05f, 0.09f, 1.00f };
        const bool aAlive = (boss.mainHp > 0);
        const bool bAlive = (boss.twinActive && boss.twinHp > 0);

        // 1. Unified Conductor Telegraph Sightlines (lines[0]=crimson floor lane, lines[1]=cyan aerial dive lane)
        for (int li = 0; li < 2; ++li) {
            const InkBossHazardLine& ln = boss.lines[li];
            if (!ln.active) continue;
            const float x1 = ln.x1 - camX, y1 = ln.y1 - camY;
            const float x2 = ln.x2 - camX, y2 = ln.y2 - camY;
            const float dx = x2 - x1, dy = y2 - y1;
            const float len = std::max(1.0f, std::hypot(dx, dy));
            const float ang = std::atan2(dy, dx) * kInkRadToDeg;
            const float mx = (x1 + x2) * 0.5f, my = (y1 + y2) * 0.5f;
            const float prog = std::max(0.0f, std::min(1.0f, 1.0f - ln.timer / std::max(0.01f, ln.maxTimer)));
            const float pulse = 0.60f + 0.40f * std::sin(globalTime * 36.0f + (float)li * 1.4f);
            const Color4 baseC = (li == 0) ? crimCol : cyanCol;
            WinPlatform::DrawRotatedQuad(mx, my, len, 10.0f + 5.0f * prog, ang, { baseC.r, baseC.g, baseC.b, (0.16f + 0.14f * prog) * pulse });
            WinPlatform::DrawRotatedQuad(mx, my, len, 2.6f, ang, { baseC.r, baseC.g, baseC.b, (0.68f + 0.30f * prog) * pulse });
            WinPlatform::DrawRotatedQuad(mx, my, len, 1.1f, ang, { 1.0f, 0.98f, 0.94f, (0.60f + 0.36f * prog) * pulse });
            // Clear endpoint lock-on diamond
            WinPlatform::DrawRotatedQuad(x2, y2, 11.0f * pulse, 11.0f * pulse, 45.0f, { baseC.r, baseC.g, baseC.b, 0.85f });
            WinPlatform::DrawRotatedQuad(x2, y2, 5.5f * pulse, 5.5f * pulse, 45.0f, { 1.0f, 0.98f, 0.92f, 0.95f });
        }
        if (boss.state == InkBossState::TwinPincer && boss.comboStep == 1) {
            const float cx = (boss.arenaLeft + boss.arenaRight) * 0.5f - camX;
            const float cy = boss.floorY - 48.0f - camY;
            const float pulse = 0.72f + 0.28f * std::sin(globalTime * 32.0f);
            WinPlatform::DrawRotatedQuad(cx, cy, 22.0f * pulse, 2.6f, 45.0f, goldCol);
            WinPlatform::DrawRotatedQuad(cx, cy, 22.0f * pulse, 2.6f, -45.0f, goldCol);
        }

        // 2. Solo 赤刃 Phantom Cyan Sky-Drop Pillar (pillars[0])
        for (int pi = 0; pi < 6; ++pi) {
            const InkBossPillar& pl = boss.pillars[pi];
            if (!pl.active) continue;
            const float px = pl.x - camX, fy = pl.floorY - camY;
            if (!pl.lethal) {
                const float u = std::max(0.0f, std::min(1.0f, 1.0f - pl.timer / std::max(0.01f, pl.maxTimer)));
                const float pulse = 0.55f + 0.45f * std::sin(globalTime * 34.0f);
                WinPlatform::DrawQuad(px - pl.halfW, fy - pl.height, pl.halfW * 2.0f, pl.height, { cyanCol.r, cyanCol.g, cyanCol.b, (0.12f + 0.14f * u) * pulse });
                WinPlatform::DrawQuad(px - 2.0f, fy - pl.height, 4.0f, pl.height, { goldCol.r, goldCol.g, goldCol.b, (0.55f + 0.40f * u) * pulse });
            } else {
                const float el = std::max(0.0f, pl.maxTimer - pl.timer);
                const float sc = std::min(1.0f, el / 0.05f) * std::min(1.0f, pl.timer / 0.12f);
                WinPlatform::DrawQuad(px - pl.halfW * sc, fy - pl.height, pl.halfW * 2.0f * sc, pl.height, { cyanCol.r, cyanCol.g, cyanCol.b, 0.78f });
                WinPlatform::DrawQuad(px - 7.0f * sc, fy - pl.height, 14.0f * sc, pl.height, { 0.94f, 1.0f, 1.0f, 0.96f });
            }
        }

        // 3. Phase-2 Absorption Spirit Stream (TwinAbsorb)
        if (boss.state == InkBossState::TwinAbsorb) {
            const float prog = std::max(0.0f, std::min(1.0f, 1.0f - boss.stateTimer / 0.96f));
            const float fx = (aAlive ? boss.twinX : boss.x) - camX;
            const float fy = (aAlive ? boss.twinY : (boss.y - 22.0f)) - camY;
            const float tx = (aAlive ? boss.x : boss.twinX) - camX;
            const float ty = (aAlive ? (boss.y - 24.0f) : boss.twinY) - camY;
            const Color4 streamC = aAlive ? cyanCol : crimCol;
            DrawInkSoftHalo(fx, fy, 42.0f * (1.0f - prog), { streamC.r, streamC.g, streamC.b, 0.65f * (1.0f - prog) }, { streamC.r, streamC.g, streamC.b, 0.0f }, 14);
            DrawInkSoftHalo(tx, ty, 30.0f + 38.0f * prog, { goldCol.r, goldCol.g, goldCol.b, 0.55f * prog }, { streamC.r, streamC.g, streamC.b, 0.0f }, 16);
            for (int si = 0; si < 6; ++si) {
                const float u = std::fmod(prog * 1.4f + (float)si * 0.16f, 1.0f);
                const float arc = std::sin(u * 3.14159f) * (si & 1 ? 34.0f : -34.0f);
                const float ox = fx + (tx - fx) * u;
                const float oy = fy + (ty - fy) * u + arc;
                DrawInkCircleApprox(ox, oy, 5.5f * (1.0f - 0.35f * u), streamC);
                DrawInkCircleApprox(ox, oy, 2.8f, { 1.0f, 0.98f, 0.92f, 0.95f });
            }
        }

        // 4. Body A: 赤刃 (Ground Striker — Crimson-Hat Cyber Ronin) + Afterimages
        auto drawBodyA = [&](float px, float py, float alpha, bool ghost) {
            const float dir = boss.facingRight ? 1.0f : -1.0f;
            const bool flash = (!ghost && boss.hitFlashTimer > 0.0f);
            const Color4 bodyC = ghost ? Color4{ crimCol.r, crimCol.g, crimCol.b, alpha * 0.45f }
                               : (flash ? Color4{ 1.0f, 0.95f, 0.84f, alpha } : Color4{ inkCol.r, inkCol.g, inkCol.b, alpha });
            const Color4 trimC = ghost ? Color4{ crimCol.r, crimCol.g, crimCol.b, alpha * 0.65f }
                                       : Color4{ crimCol.r, crimCol.g, crimCol.b, alpha };
            const float crouch = (!ghost && (boss.mainLethal || (boss.state == InkBossState::TwinScissor && boss.comboStep == 1))) ? 5.0f : 0.0f;
            const float bob = (!ghost && !boss.mainLethal && crouch < 1.0f) ? (std::sin(globalTime * 4.8f) * 1.6f) : 0.0f;
            const float yBase = py + bob;

            if (!ghost) {
                DrawInkSoftHalo(px, yBase - 22.0f, 34.0f, { crimCol.r, crimCol.g, crimCol.b, 0.24f }, { crimCol.r, crimCol.g, crimCol.b, 0.0f }, 12);
                if (boss.bossPhase == 1) {
                    // Enraged solo dual-aura ring behind shoulders (echoing fallen 青鸢)
                    WinPlatform::DrawRotatedQuad(px, yBase - 26.0f, 44.0f, 44.0f, globalTime * 68.0f, { cyanCol.r, cyanCol.g, cyanCol.b, 0.28f });
                    WinPlatform::DrawRotatedQuad(px, yBase - 26.0f, 36.0f, 36.0f, -globalTime * 88.0f, { goldCol.r, goldCol.g, goldCol.b, 0.24f });
                }
            }
            // Flowing crimson scarf
            const float sway = std::sin(globalTime * 7.2f) * 5.0f;
            WinPlatform::DrawTriangle(px - dir * 6.0f, yBase - 30.0f + crouch,
                                      px - dir * (28.0f + sway), yBase - 20.0f + crouch,
                                      px - dir * 16.0f, yBase - 12.0f + crouch,
                                      { trimC.r, trimC.g, trimC.b, alpha * 0.85f });
            // Compact ronin armored torso & pleated hakama
            WinPlatform::DrawPolyQuad(px - 10.0f, yBase - 30.0f + crouch, bodyC, px + 10.0f, yBase - 30.0f + crouch, bodyC,
                                      px + 14.0f, yBase, bodyC, px - 14.0f, yBase, bodyC);
            WinPlatform::DrawQuad(px - 11.0f, yBase - 22.0f + crouch, 22.0f, 2.6f, trimC);
            WinPlatform::DrawQuad(px - 1.5f, yBase - 30.0f + crouch, 3.0f, 22.0f - crouch * 0.5f, { goldCol.r, goldCol.g, goldCol.b, alpha * 0.90f });
            // Head & wide cyber bamboo kasa hat (procedural fallback when m_twinsMaskTex == 0 or ghost afterimage)
            if (ghost || m_twinsMaskTex == 0) {
                DrawInkCircleApprox(px, yBase - 35.0f + crouch, 7.5f, bodyC);
                WinPlatform::DrawTriangle(px - 22.0f, yBase - 37.0f + crouch, px + 22.0f, yBase - 37.0f + crouch, px, yBase - 48.0f + crouch, bodyC);
                WinPlatform::DrawQuad(px - 21.0f, yBase - 38.5f + crouch, 42.0f, 2.2f, trimC);
                if (!ghost) {
                    WinPlatform::DrawQuad(px + dir * 2.5f - 2.0f, yBase - 36.0f + crouch, 4.5f, 2.0f, goldCol);
                }
            }
            // Odachi katana blade (horizontal slash streak when dashing, drawn low-back in ready stance)
            if (boss.mainLethal && !ghost) {
                WinPlatform::DrawQuad(px - dir * 12.0f, yBase - 22.0f, dir * 56.0f, 4.5f, crimCol);
                WinPlatform::DrawQuad(px - dir * 10.0f, yBase - 21.0f, dir * 52.0f, 2.0f, { 1.0f, 0.97f, 0.88f, 1.0f });
            } else {
                const float bAng = (dir > 0.0f) ? -22.0f : 202.0f;
                WinPlatform::DrawRotatedQuad(px + dir * 12.0f, yBase - 18.0f + crouch, 42.0f, 3.8f, bAng, trimC);
                WinPlatform::DrawRotatedQuad(px + dir * 12.0f, yBase - 18.0f + crouch, 38.0f, 1.5f, bAng, { 1.0f, 0.96f, 0.88f, alpha });
            }
        };

        if (aAlive) {
            for (int k = 2; k >= 0; --k) {
                if (boss.afterAlpha[k] > 0.04f) drawBodyA(boss.afterX[k] - camX, boss.afterY[k] - camY, boss.afterAlpha[k], true);
            }
            drawBodyA(boss.x + recoilX - camX, boss.y + recoilY - camY, 1.0f, false);
        }

        // 5. Body B: 青鸢 (Aerial Diver — Winged Glacier-Cyan Hawk Assassin) + Afterimages
        auto drawBodyB = [&](float px, float py, float alpha, bool ghost) {
            const float dir = boss.twinFacingRight ? 1.0f : -1.0f;
            const bool flash = (!ghost && boss.twinHitFlashTimer > 0.0f);
            const Color4 bodyC = ghost ? Color4{ cyanCol.r, cyanCol.g, cyanCol.b, alpha * 0.45f }
                               : (flash ? Color4{ 1.0f, 0.98f, 0.90f, alpha } : Color4{ 0.05f, 0.08f, 0.14f, alpha });
            const Color4 wingC = ghost ? Color4{ cyanCol.r, cyanCol.g, cyanCol.b, alpha * 0.65f }
                                       : Color4{ cyanCol.r, cyanCol.g, cyanCol.b, alpha };
            const float flap = boss.twinLethal ? -12.0f : (std::sin(globalTime * 8.5f) * 7.5f);

            if (!ghost) {
                DrawInkSoftHalo(px, py, 34.0f, { cyanCol.r, cyanCol.g, cyanCol.b, 0.26f }, { cyanCol.r, cyanCol.g, cyanCol.b, 0.0f }, 12);
                if (boss.bossPhase == 2) {
                    // Enraged solo dual-aura crown behind wings (echoing fallen 赤刃)
                    WinPlatform::DrawRotatedQuad(px, py, 44.0f, 44.0f, -globalTime * 72.0f, { crimCol.r, crimCol.g, crimCol.b, 0.30f });
                    WinPlatform::DrawRotatedQuad(px, py, 36.0f, 36.0f, globalTime * 92.0f, { goldCol.r, goldCol.g, goldCol.b, 0.24f });
                }
            }
            // Twin swept angular cyber wings (fold tight into spearhead when diving!)
            const float wingSpan = boss.twinLethal ? 20.0f : 32.0f;
            WinPlatform::DrawTriangle(px - 4.0f, py - 4.0f, px - wingSpan, py - 14.0f + flap, px - 14.0f, py + 8.0f, bodyC);
            WinPlatform::DrawTriangle(px + 4.0f, py - 4.0f, px + wingSpan, py - 14.0f + flap, px + 14.0f, py + 8.0f, bodyC);
            WinPlatform::DrawTriangle(px - 6.0f, py - 4.0f, px - wingSpan - 2.0f, py - 15.0f + flap, px - wingSpan + 10.0f, py - 6.0f + flap * 0.6f, wingC);
            WinPlatform::DrawTriangle(px + 6.0f, py - 4.0f, px + wingSpan + 2.0f, py - 15.0f + flap, px + wingSpan - 10.0f, py - 6.0f + flap * 0.6f, wingC);
            // Sleek floating hawk core & glowing diamond halo crest (head skips procedural when m_twinsMaskTex mounts in HDR)
            WinPlatform::DrawRotatedQuad(px, py + 2.0f, 16.0f, 22.0f, 0.0f, bodyC);
            WinPlatform::DrawTriangle(px - 9.0f, py + 10.0f, px + 9.0f, py + 10.0f, px, py + 22.0f, wingC);
            if (ghost || m_twinsMaskTex == 0) {
                DrawInkCircleApprox(px, py - 10.0f, 7.5f, bodyC);
                WinPlatform::DrawRotatedQuad(px, py - 22.0f, 9.0f, 9.0f, 45.0f, wingC);
                WinPlatform::DrawRotatedQuad(px, py - 22.0f, 4.5f, 4.5f, 45.0f, { 1.0f, 0.99f, 0.94f, alpha });
                if (!ghost) {
                    WinPlatform::DrawQuad(px + dir * 2.5f - 2.0f, py - 11.0f, 4.5f, 2.0f, cyanCol);
                }
            }
            // Dive spear aura cone when diving!
            if (boss.twinLethal && !ghost) {
                const float dAng = std::atan2(boss.twinVy, boss.twinVx) * kInkRadToDeg;
                WinPlatform::DrawRotatedQuad(px, py, 44.0f, 6.0f, dAng, cyanCol);
                WinPlatform::DrawRotatedQuad(px, py, 40.0f, 2.4f, dAng, { 0.96f, 1.0f, 1.0f, 1.0f });
            }
        };

        if (bAlive) {
            for (int k = 2; k >= 0; --k) {
                if (boss.twinAfterAlpha[k] > 0.04f) drawBodyB(boss.twinAfterX[k] - camX, boss.twinAfterY[k] - camY, boss.twinAfterAlpha[k], true);
            }
            drawBodyB(boss.twinX + twinRecX - camX, boss.twinY + twinRecY - camY, 1.0f, false);
        }

        // 6. Active Blades: kind==3 Parryable Crescent Wave & kind==17 Hover-Aim Feather-Knives!
        for (int bi = 0; bi < 10; ++bi) {
            const InkBossBlade& bl = boss.blades[bi];
            if (!bl.active) continue;
            const float bx = bl.x - camX, by = bl.y - camY;
            if (bl.kind == 3) {
                const float dirW = (bl.vx >= 0.0f) ? 1.0f : -1.0f;
                const Color4 wc = SemProjCol(bl.parryable, bl.reflected, 0.98f);
                if (bl.reflected) drawParryTrail(bx, by - 22.0f, bl.vx, bl.vy, 54.0f, kReflectedGold);
                DrawInkSoftHalo(bx, by - 22.0f, 24.0f, { wc.r, wc.g, wc.b, 0.26f }, { wc.r, wc.g, wc.b, 0.0f }, 12);
                WinPlatform::DrawTriangle(bx - dirW * 10.5f, by - 46.5f, bx + dirW * 18.5f, by - 22.0f, bx - dirW * 10.5f, by + 2.5f, kProjInkRim);
                WinPlatform::DrawTriangle(bx - dirW * 8.0f, by - 44.0f, bx + dirW * 16.0f, by - 22.0f, bx - dirW * 8.0f, by, wc);
                WinPlatform::DrawTriangle(bx - dirW * 3.0f, by - 36.0f, bx + dirW * 11.0f, by - 22.0f, bx - dirW * 3.0f, by - 8.0f, { 0.96f, 0.99f, 1.0f, 1.0f });
            } else if (bl.kind == 17) {
                const float deg = bl.angleRad * kInkRadToDeg;
                const Color4 kc = SemProjCol(bl.parryable, bl.reflected, 1.0f);
                if (!bl.falling) {
                    const float u = std::max(0.0f, std::min(1.0f, 1.0f - bl.timer / std::max(0.01f, bl.maxTimer)));
                    const float aimLen = 42.0f + 56.0f * u;
                    WinPlatform::DrawRotatedQuad(bx + std::cos(bl.angleRad) * aimLen * 0.5f,
                                                 by + std::sin(bl.angleRad) * aimLen * 0.5f,
                                                 aimLen, 1.8f, deg, { kc.r, kc.g, kc.b, 0.50f * u });
                    DrawInkSoftHalo(bx, by, 14.0f + 8.0f * u, { kc.r, kc.g, kc.b, 0.28f }, { kc.r, kc.g, kc.b, 0.0f }, 10);
                } else {
                    if (bl.reflected) drawParryTrail(bx, by, bl.vx, bl.vy, 52.0f, kReflectedGold);
                    DrawInkSoftHalo(bx, by, 15.0f, { kc.r, kc.g, kc.b, 0.24f }, { kc.r, kc.g, kc.b, 0.0f }, 10);
                }
                WinPlatform::DrawRotatedQuad(bx, by, 26.5f, 9.2f, deg, kProjInkRim);
                WinPlatform::DrawRotatedQuad(bx, by, 21.5f, 4.8f, deg, kc);
                WinPlatform::DrawRotatedQuad(bx + std::cos(bl.angleRad) * 4.0f, by + std::sin(bl.angleRad) * 4.0f,
                                             11.0f, 2.0f, deg, { 0.96f, 0.99f, 1.0f, 1.0f });
            }
        }
        return;
    }

    if (boss.bossType == 11) {
        // Boss #12: Rhythm Drum-Fiend / 鼓魔 (120 BPM Cyber-Taiko Oni with beat-locked drum ring & drumsticks!)
        const float sx = boss.x + recoilX - camX, sy = boss.y + recoilY - camY;
        const bool p2 = (boss.hp <= 5);
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const float beatP = boss.beatPulse;
        const int beatInBar = std::max(0, boss.lastBeatIdx) & 3;
        const float bob = std::sin(boss.beatClock * 6.2831853f) * 3.5f;
        const float by = sy + bob;
        const Color4 armorCol = hitFlash ? Color4{ 1.0f, 0.96f, 0.84f, 1.0f } : Color4{ 0.07f, 0.05f, 0.09f, 1.0f };
        const Color4 goldCol{ 0.98f, 0.80f, 0.24f, 0.98f };
        const Color4 crimCol{ 0.94f, 0.18f, 0.28f, 0.98f };
        const Color4 cyanCol{ 0.14f, 0.86f, 1.0f, 0.98f };

        // 1. BeatDash horizontal laser rail telegraph (lines[0])
        for (int i = 0; i < 6; ++i) {
            DrawBossHazardLineAnim(boss.lines[i], camX, camY, globalTime, goldCol, crimCol, { 1.0f, 0.96f, 0.84f, 1.0f });
        }
        // 2. BeatThunder 1-beat telegraphed lightning pillars (pillars[0..5])
        for (int i = 0; i < 6; ++i) {
            DrawBossPillarAnim(boss.pillars[i], camX, camY, globalTime, false);
        }
        // 3. BeatDash afterimages
        for (int k = 2; k >= 0; --k) {
            if (boss.afterAlpha[k] > 0.04f) {
                const float ax = boss.afterX[k] - camX, ay = boss.afterY[k] - camY;
                DrawInkCircleApprox(ax, ay, 24.0f, { crimCol.r, crimCol.g, crimCol.b, boss.afterAlpha[k] * 0.42f });
            }
        }
        // 4. Grand Spinning Taiko War Drum Halo (fixed true diameter 68px!) with 8 rim studs & 4 cardinal beat lamps
        const float drumR = 34.0f + beatP * 4.5f;
        if (beatP > 0.05f) {
            DrawInkSoftHalo(sx, by, 48.0f + (1.0f - beatP) * 28.0f,
                            { goldCol.r, goldCol.g, goldCol.b, 0.34f * beatP }, { goldCol.r, goldCol.g, goldCol.b, 0.0f }, 16);
        }
        DrawInkCircleApprox(sx, by, drumR * 2.0f + 5.0f, kProjInkRim);
        DrawInkCircleApprox(sx, by, drumR * 2.0f, p2 ? crimCol : Color4{ 0.62f, 0.14f, 0.18f, 0.98f });
        DrawInkCircleApprox(sx, by, (drumR - 5.5f) * 2.0f, kProjInkRim);
        DrawInkCircleApprox(sx, by, (drumR - 7.5f) * 2.0f, { 0.88f, 0.78f, 0.56f, 0.95f });
        DrawInkCircleApprox(sx, by, (drumR - 11.0f) * 2.0f, { 0.18f, 0.13f, 0.20f, 0.96f });
        // Spinning golden Mitsudomoe-style triad crescents on the Taiko drumhead
        for (int ti = 0; ti < 3; ++ti) {
            const float ta = globalTime * 48.0f + (float)ti * 120.0f;
            const float tr = ta * kInkDegToRad;
            WinPlatform::DrawRotatedQuad(sx + std::cos(tr) * 16.0f, by + std::sin(tr) * 16.0f, 12.0f, 4.5f, ta + 45.0f,
                                         { goldCol.r, goldCol.g, goldCol.b, 0.62f });
        }
        // 4 cardinal beat lamps around the outer drum rim lighting sequentially on Beats 1, 2, 3, 4
        for (int bi = 0; bi < 4; ++bi) {
            const float aRad = (-90.0f + (float)bi * 90.0f) * kInkDegToRad;
            const float lx = sx + std::cos(aRad) * (drumR - 2.0f);
            const float ly = by + std::sin(aRad) * (drumR - 2.0f);
            const bool lit = (bi == beatInBar);
            WinPlatform::DrawRotatedQuad(lx, ly, lit ? 12.5f : 8.5f, lit ? 12.5f : 8.5f, 45.0f, kProjInkRim);
            WinPlatform::DrawRotatedQuad(lx, ly, lit ? 8.8f : 5.4f, lit ? 8.8f : 5.4f, 45.0f, lit ? goldCol : Color4{ 0.36f, 0.28f, 0.24f, 0.92f });
        }
        // 5. Twin floating cyber drumsticks striking the drum rim on every beat!
        const float strikeAng = 24.0f - beatP * 32.0f;
        for (int side = -1; side <= 1; side += 2) {
            const float stX = sx + (float)side * (31.0f - beatP * 5.0f);
            const float stY = by + 6.0f - beatP * 4.0f;
            const float ang = (float)side * (strikeAng + 24.0f);
            WinPlatform::DrawRotatedQuad(stX, stY, 7.2f, 36.0f, ang, kProjInkRim);
            WinPlatform::DrawRotatedQuad(stX, stY, 4.0f, 32.0f, ang, goldCol);
            DrawInkCircleApprox(stX - (float)side * 6.5f, stY - 13.0f, 6.2f, cyanCol);
        }
        // 6. Sculpted Oni-Drummer Armored Silhouette, Flared Pauldrons, Curved Horns & Fierce Slanted Eyes
        WinPlatform::DrawPolyQuad(sx - 22.0f, by - 11.0f, kProjInkRim, sx + 22.0f, by - 11.0f, kProjInkRim,
                                  sx + 15.0f, by + 20.0f, kProjInkRim, sx - 15.0f, by + 20.0f, kProjInkRim);
        WinPlatform::DrawPolyQuad(sx - 18.5f, by - 9.0f, armorCol, sx + 18.5f, by - 9.0f, armorCol,
                                  sx + 13.0f, by + 18.0f, armorCol, sx - 13.0f, by + 18.0f, armorCol);
        // Sculpted crimson shoulder pauldrons & gilded waist sash
        WinPlatform::DrawTriangle(sx - 26.0f, by - 6.0f, sx - 13.0f, by - 14.0f, sx - 15.0f, by + 1.0f, kProjInkRim);
        WinPlatform::DrawTriangle(sx - 23.0f, by - 6.5f, sx - 14.0f, by - 12.0f, sx - 15.5f, by - 1.0f, crimCol);
        WinPlatform::DrawTriangle(sx + 26.0f, by - 6.0f, sx + 13.0f, by - 14.0f, sx + 15.0f, by + 1.0f, kProjInkRim);
        WinPlatform::DrawTriangle(sx + 23.0f, by - 6.5f, sx + 14.0f, by - 12.0f, sx + 15.5f, by - 1.0f, crimCol);
        WinPlatform::DrawQuad(sx - 13.5f, by + 5.0f, 27.0f, 3.2f, goldCol);
        WinPlatform::DrawQuad(sx - 11.5f, by + 10.5f, 23.0f, 2.2f, crimCol);
        // Curved Raijin Oni horns & brow crest & eyes (hidden when painted m_drumMaskTex mounts in Pass 2 HDR)
        if (m_drumMaskTex == 0) {
            WinPlatform::DrawTriangle(sx - 13.0f, by - 12.0f, sx - 4.0f, by - 12.0f, sx - 17.0f, by - 31.0f, kProjInkRim);
            WinPlatform::DrawTriangle(sx + 4.0f,  by - 12.0f, sx + 13.0f, by - 12.0f, sx + 17.0f, by - 31.0f, kProjInkRim);
            WinPlatform::DrawTriangle(sx - 10.5f, by - 13.0f, sx - 5.5f, by - 13.0f, sx - 14.5f, by - 27.5f, goldCol);
            WinPlatform::DrawTriangle(sx + 5.5f,  by - 13.0f, sx + 10.5f, by - 13.0f, sx + 14.5f, by - 27.5f, goldCol);
            WinPlatform::DrawRotatedQuad(sx, by - 12.5f, 6.5f, 6.5f, 45.0f, goldCol);
            const Color4 eyeCol = p2 ? crimCol : cyanCol;
            WinPlatform::DrawTriangle(sx - 11.5f, by - 7.5f, sx - 2.0f, by - 3.5f, sx - 4.5f, by - 0.5f, eyeCol);
            WinPlatform::DrawTriangle(sx + 11.5f, by - 7.5f, sx + 2.0f, by - 3.5f, sx + 4.5f, by - 0.5f, eyeCol);
            WinPlatform::DrawTriangle(sx - 9.0f, by - 6.0f, sx - 3.5f, by - 3.8f, sx - 5.0f, by - 2.2f, { 0.98f, 0.99f, 1.0f, 1.0f });
            WinPlatform::DrawTriangle(sx + 9.0f, by - 6.0f, sx + 3.5f, by - 3.8f, sx + 5.0f, by - 2.2f, { 0.98f, 0.99f, 1.0f, 1.0f });
        }

        // 7. BeatVolley Drum-Orbs (kind == 12, universal Blue Parry / Red Lethal / Gold Reflected with crisp dark ink rim!)
        for (int bi = 0; bi < 10; ++bi) {
            const InkBossBlade& bl = boss.blades[bi];
            if (!bl.active || bl.kind != 12) continue;
            const float bx = bl.x - camX, bY = bl.y - camY;
            const Color4 c = SemProjCol(bl.parryable, bl.reflected, 1.0f);
            if (bl.reflected) drawParryTrail(bx, bY, bl.vx, bl.vy, 54.0f, kReflectedGold);
            DrawInkSoftHalo(bx, bY, 18.0f, { c.r, c.g, c.b, 0.24f }, { c.r, c.g, c.b, 0.0f }, 10);
            DrawInkCircleApprox(bx, bY, 14.5f, kProjInkRim);
            DrawInkCircleApprox(bx, bY, 11.2f, c);
            WinPlatform::DrawRotatedQuad(bx, bY, 8.0f, 8.0f, 45.0f + globalTime * 160.0f,
                                         bl.parryable ? Color4{ 0.94f, 0.99f, 1.0f, 0.98f } : Color4{ 0.22f, 0.05f, 0.08f, 0.96f });
        }
        return;
    }

    if (boss.bossType == 12) {
        // Boss #13: Mirror-Blade Saint / 镜剑 (Ivory-Obsidian Cyber-Porcelain Sword Saint + 6-Shard Rotating Mirror Halo!)
        const float sx = boss.x + recoilX - camX, sy = boss.y + recoilY - camY;
        const bool p2 = (boss.hp <= 5);
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const float dir = boss.facingRight ? 1.0f : -1.0f;
        const float bob = std::sin(globalTime * 3.4f) * 3.2f;
        const float by = sy + bob;
        const Color4 robeDark = hitFlash ? Color4{ 1.0f, 0.97f, 0.88f, 1.0f } : Color4{ 0.08f, 0.10f, 0.15f, 1.0f };
        const Color4 ivoryCol = hitFlash ? Color4{ 1.0f, 0.98f, 0.92f, 1.0f } : Color4{ 0.92f, 0.95f, 0.98f, 1.0f };
        const Color4 mirCyan{ 0.18f, 0.88f, 1.0f, 0.98f };
        const Color4 mirGold{ 0.98f, 0.82f, 0.30f, 0.98f };
        const Color4 mirCrim{ 0.96f, 0.20f, 0.38f, 0.98f };

        // 1. Rotating laser barrier / dual dash rail telegraphs (lines[0..3]) & vertical plunge pillars (pillars[0..2])
        for (int i = 0; i < 6; ++i) {
            DrawBossHazardLineAnim(boss.lines[i], camX, camY, globalTime, mirGold, p2 ? mirCrim : mirCyan, { 0.98f, 0.99f, 1.0f, 1.0f });
        }
        for (int i = 0; i < 6; ++i) {
            DrawBossPillarAnim(boss.pillars[i], camX, camY, globalTime, false);
        }
        // 2. Dash afterimages (real Saint + Cyan Mirror Clone)
        for (int k = 2; k >= 0; --k) {
            if (boss.afterAlpha[k] > 0.04f) {
                const float ax = boss.afterX[k] - camX, ay = boss.afterY[k] - camY;
                WinPlatform::DrawRotatedQuad(ax, ay, 24.0f, 34.0f, 0.0f, { mirGold.r, mirGold.g, mirGold.b, boss.afterAlpha[k] * 0.36f });
            }
            if (boss.twinAfterAlpha[k] > 0.04f) {
                const float tx = boss.twinAfterX[k] - camX, ty = boss.twinAfterY[k] - camY;
                WinPlatform::DrawRotatedQuad(tx, ty, 22.0f, 32.0f, 0.0f, { mirCyan.r, mirCyan.g, mirCyan.b, boss.twinAfterAlpha[k] * 0.36f });
            }
        }
        // 3. Translucent Cyan Mirror Clone during MirrorCloneDash
        if (boss.twinActive) {
            const float mx = boss.twinX - camX, my = boss.twinY - camY;
            const float mDir = boss.twinFacingRight ? 1.0f : -1.0f;
            DrawInkSoftHalo(mx, my, 34.0f, { mirCyan.r, mirCyan.g, mirCyan.b, 0.36f }, { mirCyan.r, mirCyan.g, mirCyan.b, 0.0f }, 12);
            WinPlatform::DrawPolyQuad(mx - 13.0f, my - 16.0f, kProjInkRim, mx + 13.0f, my - 16.0f, kProjInkRim,
                                      mx + 16.0f, my + 20.0f, kProjInkRim, mx - 16.0f, my + 20.0f, kProjInkRim);
            WinPlatform::DrawPolyQuad(mx - 10.5f, my - 14.0f, { 0.14f, 0.72f, 0.96f, 0.84f }, mx + 10.5f, my - 14.0f, { 0.14f, 0.72f, 0.96f, 0.84f },
                                      mx + 13.0f, my + 18.0f, { 0.06f, 0.32f, 0.56f, 0.78f }, mx - 13.0f, my + 18.0f, { 0.06f, 0.32f, 0.56f, 0.78f });
            WinPlatform::DrawRotatedQuad(mx + mDir * 16.0f, my, 42.0f, 4.4f, mDir > 0.0f ? 0.0f : 180.0f, { 0.92f, 0.99f, 1.0f, 0.96f });
            WinPlatform::DrawRotatedQuad(mx + mDir * 16.0f, my, 46.0f, 7.0f, mDir > 0.0f ? 0.0f : 180.0f, { mirCyan.r, mirCyan.g, mirCyan.b, 0.52f });
        }
        // 4. Majestic Rotating Halo of 6 Floating Hexagonal Mirror Shards behind Saint!
        const float haloR = (boss.state == InkBossState::ResonantBarrier) ? 46.0f : 38.0f;
        const float haloSpd = (boss.state == InkBossState::ResonantBarrier) ? 95.0f : 32.0f;
        DrawInkSoftHalo(sx, by, 48.0f, { mirCyan.r, mirCyan.g, mirCyan.b, 0.22f }, { mirGold.r, mirGold.g, mirGold.b, 0.0f }, 16);
        for (int mi = 0; mi < 6; ++mi) {
            const float aDeg = globalTime * haloSpd + (float)mi * 60.0f;
            const float aRad = aDeg * kInkDegToRad;
            const float px = sx + std::cos(aRad) * haloR;
            const float py = by + std::sin(aRad) * (haloR * 0.84f);
            WinPlatform::DrawRotatedQuad(px, py, 13.5f, 8.5f, aDeg + 90.0f, kProjInkRim);
            WinPlatform::DrawRotatedQuad(px, py, 10.2f, 5.4f, aDeg + 90.0f, (mi & 1) ? mirGold : mirCyan);
            WinPlatform::DrawRotatedQuad(px, py, 5.8f, 2.4f, aDeg + 90.0f, { 0.98f, 0.99f, 1.0f, 0.98f });
        }
        // 5. Regal Sculpted Ivory-Obsidian Robe, Flowing Split Mantle & Porcelain Crown
        const float sway = std::sin(globalTime * 5.2f) * 4.5f;
        // Flowing split ceremonial ink-silk mantle
        WinPlatform::DrawTriangle(sx - 12.0f, by - 14.0f, sx - 28.0f - sway, by + 24.0f, sx - 2.0f, by + 18.0f, kProjInkRim);
        WinPlatform::DrawTriangle(sx + 12.0f, by - 14.0f, sx + 28.0f + sway, by + 24.0f, sx + 2.0f, by + 18.0f, kProjInkRim);
        WinPlatform::DrawTriangle(sx - 10.0f, by - 12.0f, sx - 24.0f - sway, by + 21.0f, sx - 3.0f, by + 16.0f, robeDark);
        WinPlatform::DrawTriangle(sx + 10.0f, by - 12.0f, sx + 24.0f + sway, by + 21.0f, sx + 3.0f, by + 16.0f, robeDark);
        // Sculpted layered torso
        WinPlatform::DrawPolyQuad(sx - 15.0f, by - 15.0f, kProjInkRim, sx + 15.0f, by - 15.0f, kProjInkRim,
                                  sx + 12.0f, by + 20.0f, kProjInkRim, sx - 12.0f, by + 20.0f, kProjInkRim);
        WinPlatform::DrawPolyQuad(sx - 12.5f, by - 13.0f, ivoryCol, sx + 12.5f, by - 13.0f, ivoryCol,
                                  sx + 10.0f, by + 18.0f, { 0.68f, 0.76f, 0.84f, 1.0f }, sx - 10.0f, by + 18.0f, { 0.68f, 0.76f, 0.84f, 1.0f });
        // Crimson-gold sash & chest mirror prism emblem
        WinPlatform::DrawQuad(sx - 11.0f, by + 4.0f, 22.0f, 3.0f, mirGold);
        WinPlatform::DrawRotatedQuad(sx, by - 3.0f, 10.0f, 10.0f, 45.0f, kProjInkRim);
        WinPlatform::DrawRotatedQuad(sx, by - 3.0f, 6.8f, 6.8f, 45.0f, p2 ? mirCrim : mirCyan);
        // Sculpted Celestial Crown & Porcelain Visor Mask (hidden when painted m_mirrorMaskTex mounts in HDR pass)
        if (m_mirrorMaskTex == 0) {
            const float hy = by - 22.0f;
            WinPlatform::DrawTriangle(sx - 15.0f, hy + 2.0f, sx + 15.0f, hy + 2.0f, sx, hy - 18.0f, kProjInkRim);
            WinPlatform::DrawTriangle(sx - 12.0f, hy + 1.0f, sx + 12.0f, hy + 1.0f, sx, hy - 14.5f, mirGold);
            WinPlatform::DrawPolyQuad(sx - 11.0f, hy - 5.0f, kProjInkRim, sx + 11.0f, hy - 5.0f, kProjInkRim,
                                      sx + 9.0f, hy + 9.0f, kProjInkRim, sx - 9.0f, hy + 9.0f, kProjInkRim);
            WinPlatform::DrawPolyQuad(sx - 9.0f, hy - 3.5f, ivoryCol, sx + 9.0f, hy - 3.5f, ivoryCol,
                                      sx + 7.2f, hy + 7.2f, { 0.76f, 0.82f, 0.90f, 1.0f }, sx - 7.2f, hy + 7.2f, { 0.76f, 0.82f, 0.90f, 1.0f });
            const Color4 eCol = (boss.state == InkBossState::Stagger) ? Color4{ 0.45f, 0.48f, 0.55f, 1.0f } : (p2 ? mirCrim : mirCyan);
            WinPlatform::DrawTriangle(sx - 7.5f, hy - 1.5f, sx - 1.5f, hy + 1.0f, sx - 3.5f, hy + 2.6f, eCol);
            WinPlatform::DrawTriangle(sx + 7.5f, hy - 1.5f, sx + 1.5f, hy + 1.0f, sx + 3.5f, hy + 2.6f, eCol);
        }
        // Twin floating luminous Mirror-Blades flanking the Saint!
        const float bladeAng = (boss.state == InkBossState::MirrorCloneDash && boss.comboStep == 1)
            ? (dir > 0.0f ? 0.0f : 180.0f)
            : (boss.state == InkBossState::KaleidoPlunge ? 90.0f : (dir > 0.0f ? -26.0f : 206.0f));
        WinPlatform::DrawRotatedQuad(sx + dir * 18.0f, by - 2.0f, 44.0f, 6.2f, bladeAng, kProjInkRim);
        WinPlatform::DrawRotatedQuad(sx + dir * 18.0f, by - 2.0f, 40.0f, 3.4f, bladeAng, p2 ? mirCrim : mirCyan);
        WinPlatform::DrawRotatedQuad(sx + dir * 18.0f, by - 2.0f, 36.0f, 1.6f, bladeAng, { 0.98f, 0.99f, 1.0f, 1.0f });
        // 6. Parryable Mirror Orbs (kind == 12, universal Cobalt-Blue Parry / Crimson Lethal / Gold Reflected!)
        for (int bi = 0; bi < 10; ++bi) {
            const InkBossBlade& bl = boss.blades[bi];
            if (!bl.active || bl.kind != 12) continue;
            const float bx = bl.x - camX, bY = bl.y - camY;
            const Color4 c = SemProjCol(bl.parryable, bl.reflected, 1.0f);
            if (bl.reflected) drawParryTrail(bx, bY, bl.vx, bl.vy, 56.0f, kReflectedGold);
            DrawInkSoftHalo(bx, bY, 20.0f, { c.r, c.g, c.b, 0.28f }, { c.r, c.g, c.b, 0.0f }, 10);
            DrawInkCircleApprox(bx, bY, 15.5f, kProjInkRim);
            DrawInkCircleApprox(bx, bY, 11.8f, c);
            WinPlatform::DrawRotatedQuad(bx, bY, 8.2f, 8.2f, 45.0f + globalTime * 180.0f,
                                         bl.parryable ? Color4{ 0.94f, 0.99f, 1.0f, 0.98f } : Color4{ 0.22f, 0.05f, 0.08f, 0.96f });
        }
        return;
    }

    const float sx = boss.x + recoilX - camX;
    const float sy = boss.y + recoilY - camY;
    const float dir = boss.facingRight ? 1.0f : -1.0f;
    const float bob = (boss.state == InkBossState::Idle || boss.state == InkBossState::Recover)
                    ? (std::sin(globalTime * 4.4f) * 2.2f) : 0.0f;
    const bool hitFlash = (boss.hitFlashTimer > 0.0f);
    const Color4 armorCol = hitFlash ? Color4{ 1.0f, 0.94f, 0.78f, 1.0f } : Color4{ 0.06f, 0.05f, 0.07f, 1.0f };
    const Color4 trimCol  = hitFlash ? Color4{ 1.0f, 0.88f, 0.36f, 1.0f } : Color4{ 0.88f, 0.18f, 0.12f, 0.98f };
    const Color4 cloakCol = hitFlash ? Color4{ 0.98f, 0.82f, 0.48f, 0.88f } : Color4{ 0.09f, 0.06f, 0.08f, 0.90f };

    // Attack telegraphs behind Boss
    if (boss.state == InkBossState::IaiTelegraph) {
        const float tx = boss.iaiTargetX - camX;
        const float xMin = std::min(sx, tx), xMax = std::max(sx, tx);
        const float pulse = 0.55f + 0.45f * std::sin(globalTime * 34.0f);
        WinPlatform::DrawQuad(xMin, sy - 26.0f, xMax - xMin, 1.3f, { 0.10f, 0.96f, 1.0f, 0.86f * pulse });
        WinPlatform::DrawQuad(xMin, sy - 24.0f, xMax - xMin, 2.2f, { 1.0f, 0.16f, 0.44f, 0.84f * pulse });
        WinPlatform::DrawQuad(xMin, sy - 23.4f, xMax - xMin, 0.9f, { 1.0f, 0.96f, 0.88f, 0.94f * pulse });
    } else if (boss.state == InkBossState::OrbTelegraph || boss.state == InkBossState::OrbFire) {
        DrawInkSoftHalo(sx, sy - 28.0f, 34.0f, { 0.96f, 0.24f, 0.14f, 0.40f }, { 0.96f, 0.12f, 0.10f, 0.0f }, 16);
        WinPlatform::DrawRotatedQuad(sx, sy - 28.0f, 38.0f, 38.0f, globalTime * 110.0f, { 0.92f, 0.18f, 0.12f, 0.34f });
        WinPlatform::DrawRotatedQuad(sx, sy - 28.0f, 32.0f, 32.0f, -globalTime * 140.0f, { 1.0f, 0.76f, 0.28f, 0.26f });
    } else if (boss.state == InkBossState::LeapTelegraph || boss.state == InkBossState::LeapSlam) {
        const float fy = boss.floorY - camY;
        const float pulse = 0.55f + 0.45f * std::sin(globalTime * 32.0f);
        WinPlatform::DrawQuad(sx - 18.0f, sy, 36.0f, std::max(0.0f, fy - sy), { 0.92f, 0.18f, 0.12f, 0.22f * pulse });
        WinPlatform::DrawQuad(sx - 2.0f, sy, 4.0f, std::max(0.0f, fy - sy), { 1.0f, 0.86f, 0.40f, 0.55f * pulse });
    }

    // Soft crimson ambient aura around armored Boss
    DrawInkSoftHalo(sx, sy - 22.0f + bob, 32.0f, { 0.88f, 0.16f, 0.12f, 0.24f }, { 0.60f, 0.06f, 0.08f, 0.0f }, 14);

    // Billowing tattered ink cloak
    const float sway = std::sin(globalTime * 6.5f) * 6.0f;
    const float crouch = (boss.state == InkBossState::IaiTelegraph) ? 7.0f : 0.0f;
    const float lean = (boss.state == InkBossState::IaiDash) ? (dir * 10.0f)
                     : ((boss.state == InkBossState::Stagger) ? (-dir * 8.0f) : 0.0f);
    const float bodyY = sy + bob + crouch;
    WinPlatform::DrawTriangle(sx - dir * 6.0f, bodyY - 30.0f,
                              sx - dir * (22.0f + sway), bodyY - 2.0f,
                              sx + dir * 4.0f, bodyY - 1.0f, cloakCol);
    WinPlatform::DrawTriangle(sx - dir * 4.0f, bodyY - 24.0f,
                              sx - dir * (26.0f - sway * 0.6f), bodyY - 8.0f,
                              sx - dir * 10.0f, bodyY - 12.0f, cloakCol);

    // Layered lamellar armor torso & pauldrons
    WinPlatform::DrawPolyQuad(
        sx - 11.0f + lean * 0.6f, bodyY - 31.0f, armorCol,
        sx + 11.0f + lean * 0.6f, bodyY - 31.0f, armorCol,
        sx + 15.0f, sy, armorCol,
        sx - 15.0f, sy, armorCol);
    WinPlatform::DrawQuad(sx - 13.0f + lean * 0.5f, bodyY - 18.0f, 26.0f, 2.5f, trimCol);
    WinPlatform::DrawQuad(sx - 14.0f + lean * 0.6f, bodyY - 28.0f, 28.0f, 3.0f, trimCol);
    // Electric-cyan cyber armor circuit veins
    WinPlatform::DrawQuad(sx - 12.0f + lean * 0.55f, bodyY - 22.5f, 24.0f, 1.1f, { 0.10f, 0.96f, 1.0f, 0.82f });
    WinPlatform::DrawQuad(sx - 1.0f + lean * 0.6f, bodyY - 30.0f, 2.0f, 22.0f, { 0.10f, 0.96f, 1.0f, 0.68f });
    // Broad shoulder pauldrons with cyan edge trim
    WinPlatform::DrawRotatedQuad(sx - 13.0f + lean * 0.7f, bodyY - 28.0f, 11.0f, 7.0f, -20.0f, armorCol);
    WinPlatform::DrawRotatedQuad(sx + 13.0f + lean * 0.7f, bodyY - 28.0f, 11.0f, 7.0f,  20.0f, armorCol);
    WinPlatform::DrawRotatedQuad(sx - 14.0f + lean * 0.7f, bodyY - 30.2f, 11.0f, 1.3f, -20.0f, { 0.10f, 0.96f, 1.0f, 0.86f });
    WinPlatform::DrawRotatedQuad(sx + 14.0f + lean * 0.7f, bodyY - 30.2f, 11.0f, 1.3f,  20.0f, { 0.10f, 0.96f, 1.0f, 0.86f });

    // Horned kabuto samurai helm & glowing crimson eyes (hidden when painted m_swordMaskTex mounts in HDR pass)
    const float hx = sx + lean;
    const float hy = bodyY - 36.0f;
    if (m_swordMaskTex == 0) {
        DrawInkCircleApprox(hx, hy, 14.0f, armorCol);
        WinPlatform::DrawQuad(hx - 10.0f, hy - 1.5f, 20.0f, 2.5f, trimCol);
        // Crescent demon horns
        WinPlatform::DrawTriangle(hx - 12.0f, hy - 4.0f, hx - 5.0f, hy - 3.0f, hx - 10.0f, hy - 18.0f, armorCol);
        WinPlatform::DrawTriangle(hx + 12.0f, hy - 4.0f, hx + 5.0f, hy - 3.0f, hx + 10.0f, hy - 18.0f, armorCol);
        WinPlatform::DrawTriangle(hx - 6.0f, hy - 5.0f, hx - 1.5f, hy - 6.0f, hx - 3.5f, hy - 13.0f, { 0.96f, 0.76f, 0.28f, 0.95f });
        WinPlatform::DrawTriangle(hx + 6.0f, hy - 5.0f, hx + 1.5f, hy - 6.0f, hx + 3.5f, hy - 13.0f, { 0.96f, 0.76f, 0.28f, 0.95f });
        // Glowing eyes
        WinPlatform::DrawQuad(hx + dir * 1.0f - 4.5f, hy - 1.0f, 3.6f, 2.0f, { 1.0f, 0.30f, 0.16f, 1.0f });
        WinPlatform::DrawQuad(hx + dir * 1.0f + 1.5f, hy - 1.0f, 3.6f, 2.0f, { 1.0f, 0.30f, 0.16f, 1.0f });
    }

    // Towering odachi greatblade posed clearly per attack state
    float bAng = dir > 0.0f ? -36.0f : 216.0f;
    float bx = hx + dir * 12.0f;
    float by = bodyY - 22.0f;
    if (boss.state == InkBossState::IaiTelegraph) {
        bx = hx - dir * 10.0f; by = bodyY - 12.0f; bAng = dir > 0.0f ? 175.0f : 5.0f;
    } else if (boss.state == InkBossState::IaiDash) {
        bx = hx + dir * 18.0f; by = bodyY - 20.0f; bAng = dir > 0.0f ? 0.0f : 180.0f;
    } else if (boss.state == InkBossState::OrbTelegraph || boss.state == InkBossState::OrbFire) {
        bx = hx + dir * 8.0f; by = bodyY - 38.0f; bAng = -90.0f;
    } else if (boss.state == InkBossState::LeapRise || boss.state == InkBossState::LeapTelegraph || boss.state == InkBossState::LeapSlam) {
        bx = hx; by = bodyY - 10.0f; bAng = 90.0f;
    }
    WinPlatform::DrawRotatedQuad(bx, by, 44.0f, 5.2f, bAng, { 1.0f, 0.12f, 0.48f, 0.94f });
    WinPlatform::DrawRotatedQuad(bx, by, 41.0f, 2.8f, bAng, { 0.94f, 0.18f, 0.12f, 0.96f });
    WinPlatform::DrawRotatedQuad(bx, by, 38.0f, 1.8f, bAng, { 1.0f, 0.96f, 0.92f, 0.99f });
    // Guard cross-hilt
    WinPlatform::DrawRotatedQuad(bx - std::cos(bAng * kInkDegToRad) * 14.0f,
                                 by - std::sin(bAng * kInkDegToRad) * 14.0f,
                                 3.2f, 10.0f, bAng, { 0.96f, 0.76f, 0.28f, 0.98f });
}

void InkEngineRenderer::DrawInkBossPost(const InkBossState& boss, float globalTime, float camX, float camY) const {
    if (!boss.active || boss.state == InkBossState::Dying) return;
    // Match exact physical recoil + high-frequency tremor from DrawInkBoss so Pass 2 masks, cracks & flashes stay locked!
    const float mainTremorX = (boss.hitFlashTimer > 0.04f)
        ? (std::sin(globalTime * 195.0f) * 1.8f * std::min(1.0f, boss.hitFlashTimer / 0.16f)) : 0.0f;
    const float mainTremorY = (boss.hitFlashTimer > 0.04f)
        ? (std::cos(globalTime * 165.0f) * 1.1f * std::min(1.0f, boss.hitFlashTimer / 0.16f)) : 0.0f;
    const float recoilX = boss.hitRecoilX + mainTremorX;
    const float recoilY = boss.hitRecoilY + mainTremorY;
    const float twinTremorX = (boss.twinHitFlashTimer > 0.04f)
        ? (std::sin(globalTime * 205.0f + 1.3f) * 1.8f * std::min(1.0f, boss.twinHitFlashTimer / 0.16f)) : 0.0f;
    const float twinTremorY = (boss.twinHitFlashTimer > 0.04f)
        ? (std::cos(globalTime * 175.0f + 0.7f) * 1.1f * std::min(1.0f, boss.twinHitFlashTimer / 0.16f)) : 0.0f;
    const float twinRecX = boss.twinHitRecoilX + twinTremorX;
    const float twinRecY = boss.twinHitRecoilY + twinTremorY;
    const float sx = boss.x + recoilX - camX;
    const float sy = boss.y + recoilY - camY;

    // A. Hand-Painted 4x-SSAA Boss Masks & Cores (mounted in Pass 2 HDR so full painted shading survives PS_InkResolve!)
    {
        const float dir = boss.facingRight ? 1.0f : -1.0f;
        const float u0 = boss.facingRight ? 0.0f : 1.0f;
        const float u1 = boss.facingRight ? 1.0f : 0.0f;
        const bool hf = (boss.hitFlashTimer > 0.0f);
        const Color4 baseTint = hf ? Color4{ 1.00f, 0.94f, 0.74f, 1.0f } : Color4{ 1.00f, 0.99f, 0.97f, 1.0f };
        if (boss.bossType == 0 && m_swordMaskTex != 0) {
            const float bob = (boss.state == InkBossState::Idle || boss.state == InkBossState::Recover)
                            ? (std::sin(globalTime * 4.4f) * 2.2f) : 0.0f;
            const float crouch = (boss.state == InkBossState::IaiTelegraph) ? 7.0f : 0.0f;
            const float lean = (boss.state == InkBossState::IaiDash) ? (dir * 10.0f)
                             : ((boss.state == InkBossState::Stagger) ? (-dir * 8.0f) : 0.0f);
            // ink_boss_mask_sword.png: face center (128,152) -> my = bodyY - 40 at sz=38 aligns face to hy=bodyY-36!
            const float mx = sx + lean;
            const float my = sy + bob + crouch - 40.0f;
            const float sz = 38.0f;
            WinPlatform::DrawTexturedQuad(m_swordMaskTex, mx - sz * 0.5f, my - sz * 0.5f, sz, sz,
                                          u0, 0.0f, u1, 1.0f, baseTint);
        } else if (boss.bossType == 1 && m_archonMaskTex != 0) {
            const float bob = (boss.state == InkBossState::DiveStun) ? 0.0f : std::sin(globalTime * 3.4f) * 3.2f;
            const bool stunFlick = (boss.state == InkBossState::DiveStun && (((int)(globalTime * 22.0f)) & 1) == 0);
            const Color4 archTint = hf ? Color4{ 1.00f, 0.94f, 0.76f, 1.0f }
                                  : (stunFlick ? Color4{ 0.72f, 0.78f, 0.88f, 0.92f } : Color4{ 1.00f, 0.99f, 0.97f, 1.0f });
            const float mx = sx;
            const float my = sy + bob - 23.5f;
            const float sz = 42.0f;
            WinPlatform::DrawTexturedQuad(m_archonMaskTex, mx - sz * 0.5f, my - sz * 0.5f, sz, sz,
                                          0.0f, 0.0f, 1.0f, 1.0f, archTint);
        } else if (boss.bossType == 2 && m_fanMaskTex != 0) {
            const float bob = (boss.state == InkBossState::Idle || boss.state == InkBossState::Recover)
                            ? (std::sin(globalTime * 4.8f) * 2.2f) : 0.0f;
            const float crouch = (boss.state == InkBossState::FanVaultArc && boss.comboStep == 0) ? 6.0f : 0.0f;
            // ink_boss_mask_fan.png: mask center (128,156) -> my = by - 39 at sz=40 aligns mask to hy=by-34!
            const float mx = sx + dir * 1.0f;
            const float my = sy + bob + crouch - 39.0f;
            const float sz = 40.0f;
            WinPlatform::DrawTexturedQuad(m_fanMaskTex, mx - sz * 0.5f, my - sz * 0.5f, sz, sz,
                                          u0, 0.0f, u1, 1.0f, baseTint);
        } else if (boss.bossType == 3 && m_spiderMaskTex != 0) {
            const float bob = std::sin(globalTime * 3.6f) * 3.0f;
            const float mx = sx;
            const float my = sy + bob - 21.0f;
            const float sz = 38.0f;
            WinPlatform::DrawTexturedQuad(m_spiderMaskTex, mx - sz * 0.5f, my - sz * 0.5f, sz, sz,
                                          u0, 0.0f, u1, 1.0f, baseTint);
        } else if (boss.bossType == 4 && m_shogunMaskTex != 0 && boss.state != InkBossState::WarpTelegraph) {
            const float mx = sx;
            const float my = sy - 46.5f;
            const float sz = 42.0f;
            WinPlatform::DrawTexturedQuad(m_shogunMaskTex, mx - sz * 0.5f, my - sz * 0.5f, sz, sz,
                                          u0, 0.0f, u1, 1.0f, baseTint);
        } else if (boss.bossType == 5 && m_diceMaskTex != 0) {
            const float bob = std::sin(globalTime * 4.2f) * 2.8f;
            const bool p2 = (boss.hp <= 5);
            const float jShake = p2 ? (std::sin(globalTime * 34.0f) * 1.6f) : 0.0f;
            // ink_boss_mask_dice.png: chassis center (128,136) -> my = by - 13.5 keeps bowtie visible & matches dieY=by-12!
            const float mx = sx + jShake;
            const float my = sy + bob - 13.5f;
            const float sz = p2 ? 47.0f : 44.0f;
            const float tilt = std::sin(globalTime * 3.8f) * (p2 ? 7.0f : 4.0f);
            const Color4 diceTint = hf ? Color4{ 1.00f, 0.94f, 0.72f, 1.0f }
                                  : (p2 ? Color4{ 1.00f, 0.88f, 0.94f, 1.0f } : Color4{ 1.00f, 0.99f, 0.97f, 1.0f });
            WinPlatform::DrawTexturedQuad(m_diceMaskTex, mx - sz * 0.5f, my - sz * 0.5f, sz, sz,
                                          0.0f, 0.0f, 1.0f, 1.0f, diceTint, tilt);
        } else if (boss.bossType == 6 && m_drakeMaskTex != 0) {
            const bool p3 = (boss.hp <= 5);
            if (!p3) {
                // P1/P2 Grounded Steam-Drake Locomotive dragon prow head
                const float mx = sx + dir * 34.0f;
                const float my = sy - 38.0f;
                const float sz = 48.0f;
                WinPlatform::DrawTexturedQuad(m_drakeMaskTex, mx - sz * 0.5f, my - sz * 0.5f, sz, sz,
                                              u0, 0.0f, u1, 1.0f, baseTint);
            } else {
                // P3 Detached Floating Cyber-Drake Skull Head
                const float mx = sx;
                const float my = sy - 2.0f;
                const float sz = 56.0f;
                const Color4 p3Tint = hf ? Color4{ 1.00f, 0.96f, 0.78f, 1.0f } : Color4{ 1.00f, 0.94f, 0.88f, 1.0f };
                WinPlatform::DrawTexturedQuad(m_drakeMaskTex, mx - sz * 0.5f, my - sz * 0.5f, sz, sz,
                                              u0, 0.0f, u1, 1.0f, p3Tint);
            }
        } else if (boss.bossType == 7 && m_operaMaskTex != 0) {
            const float bob = std::sin(globalTime * 3.8f) * 3.0f;
            const bool act2 = (boss.hp <= 8 && boss.hp > 4);
            const bool act3 = (boss.hp <= 4);
            const Color4 opTint = hf ? Color4{ 1.00f, 0.95f, 0.78f, 1.0f }
                                : (act3 ? Color4{ 1.00f, 0.96f, 0.84f, 1.0f }
                                : (act2 ? Color4{ 0.90f, 1.00f, 0.94f, 1.0f }
                                        : Color4{ 1.00f, 0.98f, 0.96f, 1.0f }));
            const float mx = sx;
            const float my = sy + bob - 22.0f;
            const float sz = 40.0f;
            WinPlatform::DrawTexturedQuad(m_operaMaskTex, mx - sz * 0.5f, my - sz * 0.5f, sz, sz,
                                          u0, 0.0f, u1, 1.0f, opTint);
        } else if (boss.bossType == 8 && m_lotusMaskTex != 0) {
            const float bob = std::sin(globalTime * 3.0f) * 3.0f;
            const float hx = sx - 4.0f + std::sin(globalTime * 2.4f) * 4.0f;
            const float hy = sy - 74.0f + bob;
            const float breathe = 1.0f + 0.04f * std::sin(globalTime * 3.4f);
            const float sz = 44.0f * breathe;
            WinPlatform::DrawTexturedQuad(m_lotusMaskTex, hx - sz * 0.5f, hy - sz * 0.5f, sz, sz,
                                          0.0f, 0.0f, 1.0f, 1.0f, baseTint);
        } else if (boss.bossType == 9 && m_galleonMaskTex != 0) {
            const bool p3 = (boss.hp <= 4);
            if (!p3) {
                // P1/P2 Ghost Warship Dragon-Figurehead Bow Prow
                const float bob = std::sin(globalTime * 2.8f) * 3.5f;
                const float mx = sx - 62.0f;
                const float my = sy + bob - 44.0f;
                const float sz = 50.0f;
                WinPlatform::DrawTexturedQuad(m_galleonMaskTex, mx - sz * 0.5f, my - sz * 0.5f, sz, sz,
                                              0.0f, 0.0f, 1.0f, 1.0f, baseTint);
            } else {
                // P3 Floating Cyber-Medusa Spirit Head (serpent crown already painted into ink_boss_mask_galleon.png!)
                const float bob = std::sin(globalTime * 3.4f) * 4.0f;
                const float mx = sx;
                const float my = sy + bob - 4.0f;
                const float sz = 58.0f;
                const Color4 medTint = hf ? Color4{ 1.00f, 0.96f, 0.82f, 1.0f } : Color4{ 0.92f, 0.97f, 1.00f, 1.0f };
                WinPlatform::DrawTexturedQuad(m_galleonMaskTex, mx - sz * 0.5f, my - sz * 0.5f, sz, sz,
                                              0.0f, 0.0f, 1.0f, 1.0f, medTint);
            }
        } else if (boss.bossType == 10 && m_twinsMaskTex != 0) {
            // ink_boss_mask_twins.png: helm center (128,148) -> crimson-tinted on Body A, cyan-tinted on Twin B!
            if (boss.mainHp > 0) {
                const float crouchA = (boss.mainLethal || (boss.state == InkBossState::TwinScissor && boss.comboStep == 1)) ? 5.0f : 0.0f;
                const float bobA = (!boss.mainLethal && crouchA < 1.0f) ? (std::sin(globalTime * 4.8f) * 1.6f) : 0.0f;
                const float mx = sx;
                const float my = sy + bobA - 38.0f + crouchA;
                const float sz = 34.0f;
                const Color4 crimTint = hf ? Color4{ 1.00f, 0.95f, 0.80f, 1.0f } : Color4{ 1.00f, 0.78f, 0.80f, 1.0f };
                WinPlatform::DrawTexturedQuad(m_twinsMaskTex, mx - sz * 0.5f, my - sz * 0.5f, sz, sz,
                                              u0, 0.0f, u1, 1.0f, crimTint);
            }
            if (boss.twinActive && boss.twinHp > 0) {
                const float tx = boss.twinX + twinRecX - camX;
                const float ty = boss.twinY + twinRecY - camY - 13.0f;
                const float sz = 30.0f;
                const float tu0 = boss.twinFacingRight ? 0.0f : 1.0f;
                const float tu1 = boss.twinFacingRight ? 1.0f : 0.0f;
                const bool thf = (boss.twinHitFlashTimer > 0.0f);
                const Color4 cyanTint = thf ? Color4{ 1.00f, 0.98f, 0.86f, 1.0f } : Color4{ 0.74f, 0.97f, 1.00f, 1.0f };
                WinPlatform::DrawTexturedQuad(m_twinsMaskTex, tx - sz * 0.5f, ty - sz * 0.5f, sz, sz,
                                              tu0, 0.0f, tu1, 1.0f, cyanTint);
            }
        } else if (boss.bossType == 11 && m_drumMaskTex != 0) {
            const float bob = std::sin(boss.beatClock * 6.2831853f) * 3.5f;
            const float mx = sx;
            const float my = sy + bob - 8.5f;
            const float sz = 40.0f + boss.beatPulse * 4.0f;
            WinPlatform::DrawTexturedQuad(m_drumMaskTex, mx - sz * 0.5f, my - sz * 0.5f, sz, sz,
                                          u0, 0.0f, u1, 1.0f, baseTint);
        } else if (boss.bossType == 12 && m_mirrorMaskTex != 0) {
            const float bob = std::sin(globalTime * 3.4f) * 3.2f;
            // ink_boss_mask_mirror.png: mask center (128,158), prism core (128,105) -> my = by - 26.5 at sz=40 aligns to hy=by-22!
            const float mx = sx;
            const float my = sy + bob - 26.5f;
            const float sz = 40.0f;
            WinPlatform::DrawTexturedQuad(m_mirrorMaskTex, mx - sz * 0.5f, my - sz * 0.5f, sz, sz,
                                          u0, 0.0f, u1, 1.0f, baseTint);
            if (m_lightHaloTex != 0) {
                const float pPulse = 0.80f + 0.20f * std::sin(globalTime * 6.0f);
                const float coreY = my - sz * (23.0f / 256.0f);
                const float hSz = 22.0f * pPulse;
                WinPlatform::SetAdditiveBlending(true);
                WinPlatform::DrawTexturedQuad(m_lightHaloTex, mx - hSz * 0.5f, coreY - hSz * 0.5f, hSz, hSz,
                                              0.0f, 0.0f, 1.0f, 1.0f, { 0.28f, 0.96f, 1.00f, 0.58f * pPulse });
                WinPlatform::SetAdditiveBlending(false);
            }
        }
    }

    // B. Boss Phase 2 Battle-Damage Evolution (Armor Fracture Cracks + Pulsing Neon Core Leaks + Dark-Ink Smoke/Embers)
    // C. Visceral Ink-Splash Hit-Impact (Radial Sumi-e Ink Splatter + Directional Cleave Arc on hitFlashTimer > 0)
    {
        auto drawPhase2Damage = [&](float bcx, float bcy, float brx, float bry, const Color4& coreCol, int seed) {
            const float pulse = 0.68f + 0.32f * std::sin(globalTime * 11.5f + (float)seed);
            // 1. 3 jagged multi-segment glowing armor fracture cracks etched across Boss silhouette
            struct CrackDef { float sx0, sy0, mx, my, ex0, ey0; };
            const CrackDef cracks[3] = {
                { -0.44f, -0.34f, -0.10f, -0.06f,  0.22f,  0.20f },
                {  0.42f, -0.26f,  0.14f,  0.04f, -0.18f,  0.34f },
                { -0.28f,  0.24f,  0.04f,  0.14f,  0.38f,  0.32f }
            };
            auto drawCrackSeg = [&](float x0, float y0, float x1, float y1, float thick) {
                const float len = std::hypot(x1 - x0, y1 - y0);
                if (len < 0.5f) return;
                const float ang = std::atan2(y1 - y0, x1 - x0) * kInkRadToDeg;
                const float mx = (x0 + x1) * 0.5f, my = (y0 + y1) * 0.5f;
                WinPlatform::DrawRotatedQuad(mx, my, len + 1.5f, thick + 2.4f, ang, { 0.03f, 0.03f, 0.05f, 0.92f });
                WinPlatform::DrawRotatedQuad(mx, my, len + 0.8f, thick + 0.7f, ang, { coreCol.r, coreCol.g, coreCol.b, 0.90f * pulse });
                WinPlatform::DrawRotatedQuad(mx, my, len, thick * 0.45f, ang, { 1.00f, 0.97f, 0.90f, 0.94f * pulse });
            };
            for (int ci = 0; ci < 3; ++ci) {
                const float x0 = bcx + cracks[ci].sx0 * brx;
                const float y0 = bcy + cracks[ci].sy0 * bry;
                const float xm = bcx + cracks[ci].mx  * brx;
                const float ym = bcy + cracks[ci].my  * bry;
                const float x1 = bcx + cracks[ci].ex0 * brx;
                const float y1 = bcy + cracks[ci].ey0 * bry;
                drawCrackSeg(x0, y0, xm, ym, 2.2f);
                drawCrackSeg(xm, ym, x1, y1, 1.7f);
            }
            // 2. Pulsing exposed neon energy core leaks (HDR additive bloom!)
            WinPlatform::SetAdditiveBlending(true);
            for (int li = 0; li < 2; ++li) {
                const float lx = bcx + cracks[li].mx * brx;
                const float ly = bcy + cracks[li].my * bry;
                const float lPulse = 0.76f + 0.24f * std::sin(globalTime * (13.0f + (float)li * 4.0f) + (float)seed);
                if (m_lightHaloTex != 0) {
                    const float hSz = (24.0f + 8.0f * lPulse);
                    WinPlatform::DrawTexturedQuad(m_lightHaloTex, lx - hSz * 0.5f, ly - hSz * 0.5f, hSz, hSz,
                                                  0.0f, 0.0f, 1.0f, 1.0f,
                                                  { coreCol.r, coreCol.g, coreCol.b, 0.64f * lPulse }, globalTime * (li == 0 ? 45.0f : -55.0f));
                } else {
                    DrawInkSoftHalo(lx, ly, 14.0f * lPulse, { coreCol.r, coreCol.g, coreCol.b, 0.56f * lPulse },
                                    { coreCol.r, coreCol.g, coreCol.b, 0.0f }, 10);
                }
            }
            WinPlatform::SetAdditiveBlending(false);
            // 3. Drifting dark-ink damage smoke wisps & glowing core embers rising off hull
            for (int ei = 0; ei < 5; ++ei) {
                const float u = std::fmod(globalTime * (0.78f + (float)(ei % 3) * 0.18f) + (float)ei * 0.21f + (float)seed * 0.13f, 1.0f);
                const float fade = std::sin(u * kInkPi);
                const float ox = std::sin(globalTime * 3.4f + (float)ei * 1.9f + u * 4.0f) * (brx * 0.48f);
                const float ex = bcx + ox;
                const float ey = bcy + bry * 0.10f - u * (bry * 1.45f + 22.0f);
                DrawInkCircleApprox(ex, ey, (5.5f + u * 5.0f), { 0.05f, 0.04f, 0.07f, 0.44f * fade });
                if ((ei & 1) == 0) {
                    WinPlatform::DrawRotatedQuad(ex + 2.5f, ey - 1.5f, 3.2f, 3.2f, 45.0f + u * 120.0f,
                                                 { coreCol.r, coreCol.g, coreCol.b, 0.88f * fade });
                }
            }
        };

        auto drawInkHitImpact = [&](float bcx, float bcy, float brx, float bry, float hitTimer, const Color4& accentCol, int seed) {
            if (hitTimer <= 0.001f) return;
            const float u = 1.0f - std::max(0.0f, std::min(1.0f, hitTimer / 0.22f));
            const float fade = std::max(0.0f, std::min(1.0f, hitTimer / 0.18f));
            const float baseR = std::max(brx, bry) * 0.65f;

            // 1. Crisp radial sumi-e ink splatter droplets exploding outward from Boss silhouette
            for (int di = 0; di < 8; ++di) {
                const float ang = ((float)di * 0.785398f) + 0.28f + (float)(seed % 5) * 0.14f;
                const float spd = 1.0f + (float)(di % 3) * 0.28f;
                const float dist = baseR * 0.42f + u * (38.0f * spd);
                const float dx = std::cos(ang), dy = std::sin(ang);
                const float px = bcx + dx * dist;
                const float py = bcy + dy * dist;
                const float rx = -dy, ry = dx;
                const float dLen = (8.5f + (float)(di % 3) * 3.2f) * (1.0f - 0.40f * u);
                const float dW   = (3.4f + (float)(di % 2) * 1.4f) * (1.0f - 0.35f * u);
                const Color4 inkSpl{ 0.04f, 0.04f, 0.06f, 0.94f * fade };
                WinPlatform::DrawTriangle(px + dx * dLen * 0.75f, py + dy * dLen * 0.75f,
                                          px - dx * dLen * 0.45f + rx * dW, py - dy * dLen * 0.45f + ry * dW,
                                          px - dx * dLen * 0.45f - rx * dW, py - dy * dLen * 0.45f - ry * dW, inkSpl);
                DrawInkCircleApprox(px + dx * (dLen * 0.85f), py + dy * (dLen * 0.85f), dW * 1.05f, inkSpl);
                if ((di & 1) == 0) {
                    WinPlatform::DrawRotatedQuad(px - dx * 5.0f, py - dy * 5.0f, 4.4f * fade, 1.8f,
                                                 ang * kInkRadToDeg, { accentCol.r, accentCol.g, accentCol.b, 0.90f * fade });
                }
            }

            // 2. Directional calligraphic impact cleave arc + restrained anti-glare core hit-flash (alpha <= 0.52)
            {
                const float flashPeak = std::pow(std::max(0.0f, std::min(1.0f, hitTimer / 0.22f)), 0.76f);
                WinPlatform::SetAdditiveBlending(true);
                if (m_lightHaloTex != 0) {
                    const float coreSz = std::max(brx, bry) * (1.72f + 0.34f * (1.0f - flashPeak));
                    WinPlatform::DrawTexturedQuad(m_lightHaloTex, bcx - coreSz * 0.5f, bcy - coreSz * 0.5f, coreSz, coreSz,
                                                  0.0f, 0.0f, 1.0f, 1.0f,
                                                  { 1.00f, 0.95f, 0.78f, 0.48f * flashPeak });
                } else {
                    DrawInkSoftHalo(bcx, bcy, std::max(brx, bry) * 0.96f,
                                    { 1.00f, 0.95f, 0.80f, 0.46f * flashPeak },
                                    { accentCol.r, accentCol.g, accentCol.b, 0.0f }, 12);
                }
                if (u < 0.34f) {
                    const float hotA = (1.0f - u / 0.34f);
                    DrawInkCircleApprox(bcx, bcy, std::min(brx, bry) * (0.88f + 0.20f * u),
                                        { 1.00f, 0.98f, 0.90f, 0.36f * hotA });
                }
                if (u < 0.76f) {
                    const float cleaveFade = std::max(0.0f, 1.0f - u / 0.76f);
                    const float cleaveDeg = ((seed & 1) == 0) ? -32.0f : 32.0f;
                    const float cleaveLen = (46.0f + u * 30.0f);
                    WinPlatform::DrawRotatedQuad(bcx, bcy, cleaveLen, 7.2f * cleaveFade, cleaveDeg,
                                                 { accentCol.r, accentCol.g, accentCol.b, 0.52f * cleaveFade });
                    WinPlatform::DrawRotatedQuad(bcx, bcy, cleaveLen * 0.90f, 2.6f * cleaveFade, cleaveDeg,
                                                 { 1.00f, 0.97f, 0.90f, 0.72f * cleaveFade });
                    if (m_lightHaloTex != 0) {
                        const float hSz = (32.0f + u * 28.0f);
                        WinPlatform::DrawTexturedQuad(m_lightHaloTex, bcx - hSz * 0.5f, bcy - hSz * 0.5f, hSz, hSz,
                                                      0.0f, 0.0f, 1.0f, 1.0f,
                                                      { accentCol.r, accentCol.g, accentCol.b, 0.44f * cleaveFade }, cleaveDeg);
                    }
                }
                WinPlatform::SetAdditiveBlending(false);
            }
        };

        const Color4 bossCoreCol = (boss.bossType == 1)  ? Color4{ 1.00f, 0.22f, 0.44f, 1.0f }
                                 : (boss.bossType == 2)  ? Color4{ 1.00f, 0.30f, 0.58f, 1.0f }
                                 : (boss.bossType == 3)  ? Color4{ 0.88f, 0.38f, 1.00f, 1.0f }
                                 : (boss.bossType == 4)  ? Color4{ 1.00f, 0.82f, 0.28f, 1.0f }
                                 : (boss.bossType == 5)  ? Color4{ 1.00f, 0.24f, 0.72f, 1.0f }
                                 : (boss.bossType == 6)  ? Color4{ 1.00f, 0.48f, 0.16f, 1.0f }
                                 : (boss.bossType == 7)  ? Color4{ 0.20f, 0.96f, 0.68f, 1.0f }
                                 : (boss.bossType == 8)  ? Color4{ 1.00f, 0.20f, 0.44f, 1.0f }
                                 : (boss.bossType == 9)  ? Color4{ 0.16f, 0.94f, 1.00f, 1.0f }
                                 : (boss.bossType == 11) ? Color4{ 1.00f, 0.76f, 0.22f, 1.0f }
                                 : (boss.bossType == 12) ? Color4{ 0.18f, 0.92f, 1.00f, 1.0f }
                                                         : Color4{ 1.00f, 0.24f, 0.20f, 1.0f };
        if (boss.bossType == 10) {
            const bool twinsP2 = (boss.bossPhase != 0 || boss.mainHp <= 0 || boss.twinHp <= 0);
            if (boss.mainHp > 0) {
                const float cyA = sy - 22.0f;
                if (twinsP2 || boss.mainHp <= std::max(1, boss.mainMaxHp / 2)) {
                    drawPhase2Damage(sx, cyA, 20.0f, 24.0f, { 1.00f, 0.24f, 0.38f, 1.0f }, 101);
                }
                drawInkHitImpact(sx, cyA, 22.0f, 24.0f, boss.hitFlashTimer, { 1.00f, 0.24f, 0.38f, 1.0f }, boss.mainHp);
            }
            if (boss.twinActive && boss.twinHp > 0) {
                const float tx = boss.twinX + twinRecX - camX;
                const float ty = boss.twinY + twinRecY - camY;
                if (twinsP2 || boss.twinHp <= std::max(1, boss.twinMaxHp / 2)) {
                    drawPhase2Damage(tx, ty, 18.0f, 18.0f, { 0.18f, 0.96f, 1.00f, 1.0f }, 102);
                }
                drawInkHitImpact(tx, ty, 20.0f, 20.0f, boss.twinHitFlashTimer, { 0.18f, 0.96f, 1.00f, 1.0f }, boss.twinHp + 3);
            }
        } else {
            const bool aerial = (boss.bossType == 1 || boss.bossType == 3 || boss.bossType == 5 ||
                                 boss.bossType == 7 || boss.bossType == 11 || boss.bossType == 12 ||
                                 (boss.bossType == 6 && boss.hp <= 5) ||
                                 (boss.bossType == 9 && boss.hp <= 4));
            const float cyB = (boss.bossType == 8) ? (sy - 68.0f)
                            : (boss.bossType == 9 && boss.hp > 4) ? (sy - 52.0f)
                            : (aerial ? sy : (sy - 24.0f));
            const float rxB = (boss.bossType == 8 || boss.bossType == 9) ? 34.0f
                            : (boss.bossType == 6) ? 28.0f : 22.0f;
            const float ryB = (boss.bossType == 8 || boss.bossType == 9) ? 38.0f
                            : (boss.bossType == 6) ? 30.0f : 24.0f;
            if (boss.hp <= std::max(1, boss.maxHp / 2) &&
                !(boss.bossType == 4 && boss.state == InkBossState::WarpTelegraph)) {
                drawPhase2Damage(sx, cyB, rxB, ryB, bossCoreCol, boss.bossType * 17 + 7);
            }
            drawInkHitImpact(sx, cyB, rxB, ryB, boss.hitFlashTimer, bossCoreCol, boss.hp + boss.bossType);
        }
    }

    auto drawSealArc = [&](float cx, float baseY, float spacing, const Color4& outerCol, const Color4& innerCol) {
        const int maxHp = std::max(1, boss.maxHp);
        for (int i = 0; i < maxHp; ++i) {
            const float u = (float)i - (float)(maxHp - 1) * 0.5f;
            const float fx = cx + u * spacing;
            const float fy = baseY - (3.5f - std::fabs(u) * 1.1f) * 1.4f + std::sin(globalTime * 4.3f + (float)i * 0.85f) * 2.1f;
            if (i < boss.hp) {
                DrawInkSoftHalo(fx, fy, 10.0f, { innerCol.r, innerCol.g, innerCol.b, 0.34f }, { innerCol.r, innerCol.g, innerCol.b, 0.0f }, 8);
                WinPlatform::DrawRotatedQuad(fx, fy, 9.2f, 9.2f, 45.0f, outerCol);
                WinPlatform::DrawRotatedQuad(fx, fy, 6.2f, 6.2f, 45.0f, innerCol);
                WinPlatform::DrawQuad(fx - 1.1f, fy - 1.1f, 2.2f, 2.2f, { 1.0f, 0.98f, 0.90f, 0.96f });
            } else {
                WinPlatform::DrawRotatedQuad(fx, fy, 6.8f, 6.8f, 45.0f, { 0.22f, 0.14f, 0.18f, 0.42f });
            }
        }
    };

    // HDR Additive Charge Telegraph Shock-Ring + Soft Volumetric Flare (feeds cleanly into 3-tier Bloom & GPU SSR)
    auto drawTelegraphRing = [&](float rcx, float rcy, float rad, const Color4& ringCol, float spinSpd) {
        if (m_shockRingTex == 0 && m_lightHaloTex == 0) return;
        WinPlatform::SetAdditiveBlending(true);
        if (m_lightHaloTex != 0) {
            const float haloSz = rad * 2.25f;
            WinPlatform::DrawTexturedQuad(m_lightHaloTex, rcx - haloSz * 0.5f, rcy - haloSz * 0.5f, haloSz, haloSz,
                                          0.0f, 0.0f, 1.0f, 1.0f,
                                          { ringCol.r, ringCol.g, ringCol.b, ringCol.a * 0.52f }, globalTime * (spinSpd * 0.35f));
        }
        if (m_shockRingTex != 0) {
            const float outerSz = rad * 2.75f;
            const float innerSz = rad * 1.80f;
            WinPlatform::DrawTexturedQuad(m_shockRingTex, rcx - outerSz * 0.5f, rcy - outerSz * 0.5f, outerSz, outerSz,
                                          0.0f, 0.0f, 1.0f, 1.0f,
                                          { ringCol.r, ringCol.g, ringCol.b, ringCol.a * 0.86f }, globalTime * spinSpd);
            WinPlatform::DrawTexturedQuad(m_shockRingTex, rcx - innerSz * 0.5f, rcy - innerSz * 0.5f, innerSz, innerSz,
                                          0.0f, 0.0f, 1.0f, 1.0f,
                                          { 1.0f, 0.97f, 0.86f, ringCol.a * 0.48f }, -globalTime * (spinSpd * 1.35f));
        }
        WinPlatform::SetAdditiveBlending(false);
    };

    if (boss.bossType == 1) {
        const bool phase2 = (boss.hp <= 3);
        drawSealArc(sx, sy - 54.0f, 14.0f,
                    phase2 ? Color4{ 1.0f, 0.24f, 0.44f, 0.98f } : Color4{ 0.14f, 0.96f, 1.0f, 0.98f },
                    { 0.98f, 0.78f, 0.28f, 1.0f });
        if (boss.state == InkBossState::LaserTelegraph) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 46.0f);
            if (m_shockRingTex != 0 || m_lightHaloTex != 0) {
                drawTelegraphRing(sx, sy + 18.0f, 24.0f * pulse, { 1.0f, 0.18f, 0.38f, 0.92f }, 125.0f);
            } else {
                DrawInkSoftHalo(sx, sy + 18.0f, 22.0f * pulse, { 1.0f, 0.16f, 0.34f, 0.85f }, { 1.0f, 0.10f, 0.24f, 0.0f }, 12);
            }
            DrawInkCircleApprox(sx, sy + 18.0f, 7.5f * pulse, { 1.0f, 0.94f, 0.86f, 0.98f });
        } else if (boss.state == InkBossState::DiveTelegraph) {
            const float pulse = 0.78f + 0.28f * std::sin(globalTime * 40.0f);
            drawTelegraphRing(sx, sy, 26.0f * pulse, { 0.14f, 0.96f, 1.0f, 0.78f }, -110.0f);
        }
        return;
    }
    if (boss.bossType == 2) {
        drawSealArc(sx, sy - 64.0f, 12.5f, { 0.14f, 0.96f, 1.0f, 0.98f }, { 1.0f, 0.30f, 0.56f, 1.0f });
        if ((boss.state == InkBossState::FanGustCast || boss.state == InkBossState::FanVaultArc ||
             boss.state == InkBossState::FanCycloneCast) && boss.comboStep == 0) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 42.0f);
            drawTelegraphRing(sx, sy - 26.0f, 24.0f * pulse, { 1.0f, 0.30f, 0.58f, 0.84f }, 115.0f);
            WinPlatform::DrawRotatedQuad(sx, sy - 26.0f, 22.0f * pulse, 2.2f, 0.0f, { 1.0f, 0.96f, 0.90f, 0.98f });
            WinPlatform::DrawRotatedQuad(sx, sy - 26.0f, 2.2f, 22.0f * pulse, 0.0f, { 1.0f, 0.30f, 0.56f, 0.98f });
        }
        return;
    }
    if (boss.bossType == 3) {
        drawSealArc(sx, sy - 46.0f, 11.0f, { 0.90f, 0.44f, 1.0f, 0.98f }, { 0.98f, 0.80f, 0.30f, 1.0f });
        if (boss.state == InkBossState::CocoonBurst || boss.state == InkBossState::NeedleTelegraph) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 40.0f);
            drawTelegraphRing(sx, sy - 10.0f, 26.0f * pulse, { 0.90f, 0.38f, 1.0f, 0.86f }, -120.0f);
            WinPlatform::DrawRotatedQuad(sx, sy - 10.0f, 24.0f * pulse, 2.2f, 0.0f, { 1.0f, 0.96f, 1.0f, 0.98f });
            WinPlatform::DrawRotatedQuad(sx, sy - 10.0f, 2.2f, 24.0f * pulse, 0.0f, { 0.90f, 0.38f, 1.0f, 0.98f });
        }
        return;
    }
    if (boss.bossType == 4) {
        if (boss.state == InkBossState::WarpTelegraph) {
            const float tx = boss.targetX - camX;
            const float ty = boss.targetY - camY;
            drawSealArc(tx, ty - 74.0f, 12.0f, { 0.98f, 0.78f, 0.24f, 0.98f }, { 0.14f, 0.96f, 1.0f, 1.0f });
            const float pulse = 0.80f + 0.36f * std::sin(globalTime * 48.0f);
            drawTelegraphRing(tx, ty - 26.0f, 32.0f * pulse, { 0.14f, 0.96f, 1.0f, 0.90f }, 140.0f);
            WinPlatform::DrawRotatedQuad(tx, ty - 26.0f, 32.0f * pulse, 2.8f, 0.0f, { 1.0f, 0.98f, 0.86f, 1.0f });
            WinPlatform::DrawRotatedQuad(tx, ty - 26.0f, 2.8f, 32.0f * pulse, 0.0f, { 0.98f, 0.82f, 0.28f, 1.0f });
            WinPlatform::DrawRotatedQuad(tx, ty - 26.0f, 18.0f * pulse, 18.0f * pulse, 45.0f, { 0.14f, 0.96f, 1.0f, 0.55f });
            return;
        }
        drawSealArc(sx, sy - 74.0f, 12.0f, { 0.98f, 0.78f, 0.24f, 0.98f }, { 0.94f, 0.18f, 0.16f, 1.0f });
        if (boss.state == InkBossState::ComboTelegraph || boss.state == InkBossState::WaveCast) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 46.0f);
            drawTelegraphRing(sx, sy - 43.0f, 28.0f * pulse, { 0.98f, 0.78f, 0.24f, 0.86f }, 120.0f);
            WinPlatform::DrawRotatedQuad(sx, sy - 43.0f, 28.0f * pulse, 2.5f, 0.0f, { 1.0f, 0.98f, 0.84f, 1.0f });
            WinPlatform::DrawRotatedQuad(sx, sy - 43.0f, 2.5f, 28.0f * pulse, 0.0f, { 0.98f, 0.78f, 0.24f, 1.0f });
        }
        return;
    }
    if (boss.bossType == 5) {
        drawSealArc(sx, sy - 58.0f, 10.5f, { 1.0f, 0.24f, 0.72f, 0.98f }, { 0.98f, 0.84f, 0.28f, 1.0f });
        if (boss.state == InkBossState::SlotRoulette || boss.state == InkBossState::MagicianClap) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 42.0f);
            drawTelegraphRing(sx, sy - 14.0f, 26.0f * pulse, { 1.0f, 0.24f, 0.72f, 0.86f }, -115.0f);
            WinPlatform::DrawRotatedQuad(sx, sy - 14.0f, 24.0f * pulse, 2.2f, 0.0f, { 1.0f, 0.96f, 0.84f, 1.0f });
            WinPlatform::DrawRotatedQuad(sx, sy - 14.0f, 2.2f, 24.0f * pulse, 0.0f, { 1.0f, 0.24f, 0.72f, 1.0f });
        }
        return;
    }
    if (boss.bossType == 6) {
        const float sealY = (boss.hp <= 5) ? (sy - 56.0f) : (sy - 80.0f);
        drawSealArc(sx, sealY, 9.2f, { 1.0f, 0.50f, 0.16f, 0.98f }, { 0.14f, 0.96f, 1.0f, 1.0f });
        if (boss.state == InkBossState::SteamCharge || boss.state == InkBossState::BoilerMortar) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 44.0f);
            drawTelegraphRing(sx, sy - 42.0f, 28.0f * pulse, { 1.0f, 0.44f, 0.14f, 0.86f }, 110.0f);
            WinPlatform::DrawRotatedQuad(sx, sy - 42.0f, 26.0f * pulse, 2.4f, 0.0f, { 1.0f, 0.96f, 0.78f, 1.0f });
            WinPlatform::DrawRotatedQuad(sx, sy - 42.0f, 2.4f, 26.0f * pulse, 0.0f, { 1.0f, 0.44f, 0.12f, 1.0f });
        }
        return;
    }
    if (boss.bossType == 7) {
        drawSealArc(sx, sy - 66.0f, 8.6f, { 0.98f, 0.80f, 0.24f, 0.98f }, { 0.20f, 0.94f, 0.66f, 1.0f });
        if (boss.state == InkBossState::PlumeWhip || boss.state == InkBossState::MaskCarousel ||
            boss.state == InkBossState::CurtainDrop || boss.state == InkBossState::MarionetteFinale) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 42.0f);
            drawTelegraphRing(sx, sy - 18.0f, 28.0f * pulse, { 0.20f, 0.94f, 0.66f, 0.84f }, 105.0f);
            WinPlatform::DrawRotatedQuad(sx, sy - 18.0f, 26.0f * pulse, 2.2f, 0.0f, { 1.0f, 0.98f, 0.84f, 1.0f });
            WinPlatform::DrawRotatedQuad(sx, sy - 18.0f, 2.2f, 26.0f * pulse, 0.0f, { 0.20f, 0.94f, 0.66f, 1.0f });
        }
        return;
    }
    if (boss.bossType == 8) {
        drawSealArc(sx - 4.0f, sy - 134.0f, 9.6f, { 0.13f, 0.94f, 0.53f, 0.98f }, { 1.0f, 0.16f, 0.41f, 1.0f });
        if (boss.state == InkBossState::LotusLunge || boss.state == InkBossState::SeedBarrage ||
            boss.state == InkBossState::PetalBoomerang || boss.state == InkBossState::VineRumble) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 40.0f);
            drawTelegraphRing(sx - 4.0f, sy - 74.0f, 30.0f * pulse, { 1.0f, 0.16f, 0.41f, 0.84f }, -100.0f);
            WinPlatform::DrawRotatedQuad(sx - 4.0f, sy - 74.0f, 26.0f * pulse, 2.2f, 0.0f, { 1.0f, 0.96f, 0.80f, 1.0f });
            WinPlatform::DrawRotatedQuad(sx - 4.0f, sy - 74.0f, 2.2f, 26.0f * pulse, 0.0f, { 1.0f, 0.16f, 0.41f, 1.0f });
        }
        return;
    }
    if (boss.bossType == 9) {
        const float sealY = (boss.hp <= 4) ? (sy - 54.0f) : (sy - 126.0f);
        drawSealArc(sx, sealY, 9.0f, { 0.09f, 0.92f, 1.0f, 0.98f }, { 0.72f, 0.30f, 1.0f, 1.0f });
        if (boss.state == InkBossState::CannonSalvo || boss.state == InkBossState::JawLaser ||
            boss.state == InkBossState::MedusaGaze) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 42.0f);
            const float gy = (boss.hp <= 4) ? sy : (sy - 62.0f);
            drawTelegraphRing(sx - 18.0f, gy, 28.0f * pulse, { 0.09f, 0.92f, 1.0f, 0.86f }, 118.0f);
            WinPlatform::DrawRotatedQuad(sx - 18.0f, gy, 26.0f * pulse, 2.4f, 0.0f, { 0.94f, 1.0f, 1.0f, 1.0f });
            WinPlatform::DrawRotatedQuad(sx - 18.0f, gy, 2.4f, 26.0f * pulse, 0.0f, { 0.09f, 0.92f, 1.0f, 1.0f });
        }
        return;
    }
    if (boss.bossType == 10) {
        // Dual overhead mini-seals: Crimson diamonds above 赤刃, Cyan diamonds above 青鸢
        auto drawMiniSeals = [&](float cx, float cy, int curHp, int maxH, const Color4& rim, const Color4& fill) {
            const float sp = 8.4f;
            const float x0 = cx - (float)(maxH - 1) * sp * 0.5f;
            for (int i = 0; i < maxH; ++i) {
                const float x = x0 + (float)i * sp;
                const float y = cy + std::sin(globalTime * 4.2f + (float)i * 0.7f) * 1.4f;
                if (i < curHp) {
                    WinPlatform::DrawRotatedQuad(x, y, 6.4f, 6.4f, 45.0f, rim);
                    WinPlatform::DrawRotatedQuad(x, y, 4.0f, 4.0f, 45.0f, fill);
                } else {
                    WinPlatform::DrawRotatedQuad(x, y, 5.2f, 5.2f, 45.0f, { 0.30f, 0.30f, 0.36f, 0.36f });
                }
            }
        };
        if (boss.mainHp > 0) {
            drawMiniSeals(boss.x + recoilX - camX, boss.y + recoilY - camY - 56.0f, boss.mainHp, boss.mainMaxHp,
                          { 1.0f, 0.84f, 0.32f, 0.98f }, { 1.0f, 0.22f, 0.36f, 1.0f });
        }
        if (boss.twinActive && boss.twinHp > 0) {
            drawMiniSeals(boss.twinX + twinRecX - camX, boss.twinY + twinRecY - camY - 34.0f, boss.twinHp, boss.twinMaxHp,
                          { 1.0f, 0.84f, 0.32f, 0.98f }, { 0.18f, 0.96f, 1.0f, 1.0f });
        }
        if (boss.state == InkBossState::TwinAbsorb) {
            const float ax = (boss.mainHp > 0 ? boss.x : boss.twinX) - camX;
            const float ay = (boss.mainHp > 0 ? (boss.y - 24.0f) : boss.twinY) - camY;
            drawTelegraphRing(ax, ay, 34.0f, { 1.0f, 0.84f, 0.32f, 0.85f }, 130.0f);
        }
        return;
    }
    if (boss.bossType == 11) {
        // Boss #12 Rhythm Drum-Fiend: crimson-gold HP seals + rhythmic expanding beat shockwave ring!
        drawSealArc(sx, sy - 58.0f, 9.6f, { 0.98f, 0.80f, 0.24f, 0.98f }, { 0.94f, 0.18f, 0.28f, 1.0f });
        if (boss.beatPulse > 0.08f) {
            const float expR = 34.0f + (1.0f - boss.beatPulse) * 32.0f;
            drawTelegraphRing(sx, sy, expR, { 0.98f, 0.78f, 0.24f, boss.beatPulse * 0.82f }, 95.0f);
        }
        return;
    }
    if (boss.bossType == 12) {
        drawSealArc(sx, sy - 58.0f, 9.2f, { 0.98f, 0.84f, 0.34f, 0.98f }, { 0.18f, 0.88f, 1.0f, 1.0f });
        if (boss.state == InkBossState::ResonantBarrier && boss.comboStep == 1) {
            const float pulse = 0.72f + 0.36f * std::sin(globalTime * 42.0f);
            drawTelegraphRing(sx, sy, 32.0f * pulse, { 0.18f, 0.92f, 1.0f, 0.88f }, 125.0f);
            WinPlatform::DrawRotatedQuad(sx, sy, 28.0f * pulse, 2.4f, 45.0f, { 1.0f, 0.96f, 0.80f, 0.98f });
            WinPlatform::DrawRotatedQuad(sx, sy, 2.4f, 28.0f * pulse, 45.0f, { 0.18f, 0.92f, 1.0f, 0.98f });
        }
        return;
    }

    // 5 floating cinnabar-gold seals / ink wards arcing gracefully above the Boss's helm
    drawSealArc(sx, sy - 66.0f, 14.5f, { 0.98f, 0.78f, 0.28f, 0.98f }, { 0.90f, 0.16f, 0.12f, 1.0f });

    // Crisp Iai blade glint star warning (unmistakable parry/jump cue)
    if (boss.state == InkBossState::IaiTelegraph || boss.state == InkBossState::OrbTelegraph) {
        const float dir = boss.facingRight ? 1.0f : -1.0f;
        const float gx = sx + (boss.state == InkBossState::IaiTelegraph ? (-dir * 18.0f) : 0.0f);
        const float gy = sy - (boss.state == InkBossState::IaiTelegraph ? 14.0f : 52.0f);
        const float pulse = 0.75f + 0.35f * std::sin(globalTime * 42.0f);
        if (m_shockRingTex != 0 || m_lightHaloTex != 0) {
            drawTelegraphRing(gx, gy, 22.0f * pulse, { 1.0f, 0.82f, 0.32f, 0.88f }, 135.0f);
        } else {
            DrawInkSoftHalo(gx, gy, 18.0f * pulse, { 1.0f, 0.90f, 0.42f, 0.70f }, { 0.98f, 0.22f, 0.12f, 0.0f }, 12);
        }
        WinPlatform::DrawRotatedQuad(gx, gy, 24.0f * pulse, 2.4f, 0.0f, { 1.0f, 0.98f, 0.86f, 0.98f });
        WinPlatform::DrawRotatedQuad(gx, gy, 2.4f, 24.0f * pulse, 0.0f, { 1.0f, 0.98f, 0.86f, 0.98f });
    }
}

bool InkEngineRenderer::FindFloorBelow(float wx, float footY, float maxDist, float& outFloorY,
                                       float* outEdgeA, float* outEdgeB) const {
    bool found = false;
    float bestY = footY + maxDist + 1.0f;
    float bestA = 0.0f, bestB = 0.0f;
    for (const auto& e : m_topEdges) {
        if (wx < e.a - 5.0f || wx > e.b + 5.0f) continue;
        if (e.fixedCoord < footY - 8.0f || e.fixedCoord > footY + maxDist) continue;
        if (e.fixedCoord < bestY) {
            bestY = e.fixedCoord;
            bestA = e.a;
            bestB = e.b;
            found = true;
        }
    }
    if (found) {
        outFloorY = bestY;
        if (outEdgeA) *outEdgeA = bestA;
        if (outEdgeB) *outEdgeB = bestB;
    }
    return found;
}

bool InkEngineRenderer::ComputeRimLight(float wx, float wy, bool skipHeroSelf,
                                        float& outDirX, float& outDirY,
                                        Color4& outCol, float& outStrength) const {
    float sumDx = 0.0f, sumDy = 0.0f;
    float sumR = 0.0f, sumG = 0.0f, sumB = 0.0f, sumW = 0.0f;
    float maxW = 0.0f;
    for (int i = 0; i < m_ctx.lightCount; ++i) {
        const InkPointLightInfo& l = m_ctx.lights[i];
        if (skipHeroSelf && l.isHeroSelf) continue;
        const float dx = l.wx - wx;
        const float dy = l.wy - wy;
        const float d = std::hypot(dx, dy);
        if (d < 14.0f || d >= l.radius || l.radius <= 1.0f) continue;
        const float f = 1.0f - d / l.radius;
        const float w = (f * f) * l.intensity;
        if (w <= 0.002f) continue;
        sumDx += (dx / d) * w;
        sumDy += (dy / d) * w;
        sumR += l.r * w;
        sumG += l.g * w;
        sumB += l.b * w;
        sumW += w;
        if (w > maxW) maxW = w;
    }
    if (sumW <= 0.02f) {
        outStrength = 0.0f;
        return false;
    }
    const float dirLen = std::hypot(sumDx, sumDy);
    if (dirLen < 0.001f) {
        outDirX = 0.0f;
        outDirY = -1.0f;
    } else {
        outDirX = sumDx / dirLen;
        outDirY = sumDy / dirLen;
    }
    outCol = { std::min(1.0f, sumR / sumW), std::min(1.0f, sumG / sumW), std::min(1.0f, sumB / sumW), 1.0f };
    outStrength = std::max(0.0f, std::min(1.0f, maxW * 1.15f + sumW * 0.22f));
    return (outStrength > 0.05f);
}

void InkEngineRenderer::DrawDynamicRimHighlights(float camX, float camY, float globalTime) const {
    // 0. Hand-Painted Ronin Hero / Wave 5 Action Keyframe Sprites + Post-Slash Katana Hilt-Glint Sparkle (Pass 2 HDR!)
    if (m_lastHeroPose.valid) {
        const HeroRoninPose& p = m_lastHeroPose;
        const float rad = p.bodyAngDeg * kInkDegToRad;
        const float cosA = std::cos(rad);
        const float sinA = std::sin(rad);
        if (p.activeTex != 0) {
            float drawW = 34.5f * p.sxMag;
            float drawH = 33.0f * p.syMag;
            float ly = -4.6f * p.syMag * p.ySign;
            float renderAng = p.bodyAngDeg;
            float faceDir = p.fDir;
            if (p.poseKind == 1) {
                // Dash keyframe (full-body right-facing landscape padded in 256x256): crisp 1.12x horizontal dash stretch
                drawW = 46.0f * 1.12f * p.sxMag;
                drawH = 46.0f * 0.96f * p.syMag;
                ly = -1.6f * p.syMag * p.ySign;
                if (std::fabs(p.vx) > 20.0f) faceDir = (p.vx >= 0.0f) ? 1.0f : -1.0f;
            } else if (p.poseKind == 2) {
                // Wall-cling keyframe (braced against RIGHT wall in native sprite -> flip when wall is on LEFT!)
                drawW = 40.0f * p.sxMag;
                drawH = 40.0f * p.syMag;
                ly = -1.5f * p.syMag * p.ySign;
                faceDir = -p.fDir;
            } else if (p.poseKind == 3) {
                // Air leap keyframe (full-body right-facing ~58% bbox in 256x256): subtle velocity + fast-fall pitch
                const float velTilt = std::max(-11.0f, std::min(11.0f, p.vy * 0.020f)) * p.fDir;
                drawW = 48.0f * p.sxMag * (1.0f + 0.04f * p.fastFallT);
                drawH = 48.0f * p.syMag * (1.0f + 0.06f * p.fastFallT);
                ly = (-1.2f - 0.9f * p.fastFallT) * p.syMag * p.ySign;
                renderAng = p.bodyAngDeg + velTilt - p.fDir * 6.5f * p.fastFallT;
            } else {
                // Grounded Ronin keyframe (ink_hero_ronin.png): exact apex & open hem lock + fast-fall fallback
                drawW = 34.5f * p.sxMag * (1.0f + 0.04f * p.fastFallT);
                drawH = 33.0f * p.syMag * (1.0f + 0.06f * p.fastFallT);
                ly = (-4.6f - 0.9f * p.fastFallT) * p.syMag * p.ySign;
                renderAng = p.bodyAngDeg - p.fDir * 6.5f * p.fastFallT;
            }
            const float lx = 0.0f;
            const float rx = p.hcx + (lx * cosA - ly * sinA);
            const float ry = p.hcy + (lx * sinA + ly * cosA);
            const float u0 = (faceDir >= 0.0f) ? 0.0f : 1.0f;
            const float u1 = (faceDir >= 0.0f) ? 1.0f : 0.0f;
            const float v0 = (p.ySign >= 0.0f) ? 0.0f : 1.0f;
            const float v1 = (p.ySign >= 0.0f) ? 1.0f : 0.0f;
            const Color4 heroTint = p.spentAir
                ? Color4{ 0.78f, 0.86f, 0.96f, p.alpha }
                : (p.isDashing ? Color4{ 0.96f, 1.00f, 1.00f, p.alpha }
                               : Color4{ 1.00f, 0.99f, 0.97f, p.alpha });
            WinPlatform::DrawTexturedQuad(p.activeTex, rx - drawW * 0.5f, ry - drawH * 0.5f, drawW, drawH,
                                          u0, v0, u1, v1, heroTint, renderAng);
        }
        // Wave 4 Acting Micro-Pose: Crisp 12px cyan-ivory diamond hilt-glint sparkle on post-slash katana sheathe!
        if (!p.isSlashing && p.sheatheT > 0.05f) {
            const float glint = std::sin(std::min(1.0f, p.sheatheT) * kInkPi);
            if (glint > 0.05f) {
                const float hlx = p.fDir * (5.2f + p.sheatheT * 3.0f) * p.sxMag;
                const float hly = (-0.2f - 1.1f * p.sheatheT) * p.syMag * p.ySign;
                const float gx = p.hcx + (hlx * cosA - hly * sinA);
                const float gy = p.hcy + (hlx * sinA + hly * cosA);
                const float armW = 12.0f * (0.55f + 0.45f * glint);
                const float armH = 9.0f * (0.55f + 0.45f * glint);
                const float ga = glint * p.alpha;
                // Crisp dark ink cross backing so sparkle pops clearly on bright BambooMist & SkyPalace skies
                WinPlatform::DrawRotatedQuad(gx, gy, armW + 2.2f, 3.0f, 0.0f, { 0.04f, 0.06f, 0.09f, 0.72f * ga });
                WinPlatform::DrawRotatedQuad(gx, gy, 3.0f, armH + 2.2f, 0.0f, { 0.04f, 0.06f, 0.09f, 0.72f * ga });
                WinPlatform::SetAdditiveBlending(true);
                WinPlatform::DrawPolyQuad(gx - armW * 0.5f, gy, { 0.14f, 0.96f, 1.00f, 0.0f },
                                          gx, gy - 1.7f, { 0.36f, 0.98f, 1.00f, 0.76f * ga },
                                          gx + armW * 0.5f, gy, { 0.14f, 0.96f, 1.00f, 0.0f },
                                          gx, gy + 1.7f, { 0.36f, 0.98f, 1.00f, 0.76f * ga });
                WinPlatform::DrawPolyQuad(gx, gy - armH * 0.5f, { 0.14f, 0.96f, 1.00f, 0.0f },
                                          gx + 1.5f, gy, { 0.98f, 0.99f, 0.94f, 0.78f * ga },
                                          gx, gy + armH * 0.5f, { 0.14f, 0.96f, 1.00f, 0.0f },
                                          gx - 1.5f, gy, { 0.98f, 0.99f, 0.94f, 0.78f * ga });
                WinPlatform::DrawRotatedQuad(gx, gy, 3.4f * glint, 3.4f * glint, 45.0f, { 1.00f, 0.99f, 0.94f, 0.80f * ga });
                WinPlatform::SetAdditiveBlending(false);
            }
        }
    }

    if (m_ctx.lightCount <= 0) return;
    WinPlatform::SetAdditiveBlending(true);

    // 1. Directional 16-light Rim Lighting on Hero (kasa bamboo hat edge + lit cloak silhouette)
    if (m_ctx.heroAlive) {
        float dx = 0.0f, dy = 0.0f, str = 0.0f;
        Color4 rCol{};
        if (ComputeRimLight(m_ctx.heroX, m_ctx.heroY, true, dx, dy, rCol, str)) {
            const float sx = m_ctx.heroX - camX;
            const float sy = m_ctx.heroY - camY;
            const float side = (dx >= 0.0f) ? 1.0f : -1.0f;
            const float pulse = 0.90f + 0.10f * std::sin(globalTime * 7.5f);
            const float a = std::min(0.88f, str * 0.82f * pulse);
            const Color4 bright{ std::min(1.0f, rCol.r * 0.65f + 0.35f),
                                 std::min(1.0f, rCol.g * 0.65f + 0.35f),
                                 std::min(1.0f, rCol.b * 0.65f + 0.35f), a };
            const Color4 fadeZero{ rCol.r, rCol.g, rCol.b, 0.0f };

            // Lit kasa hat upper rim edge
            const float hatPeakX = sx;
            const float hatPeakY = sy - m_ctx.heroH * 0.56f;
            const float hatBrimX = sx + side * 12.0f;
            const float hatBrimY = sy - m_ctx.heroH * 0.24f;
            WinPlatform::DrawPolyQuad(
                hatPeakX, hatPeakY - 0.8f, bright,
                hatBrimX + side * 0.8f, hatBrimY - 0.4f, bright,
                hatBrimX - side * 1.4f, hatBrimY + 1.6f, fadeZero,
                hatPeakX, hatPeakY + 1.6f, fadeZero);

            // Lit cloak vertical edge highlight
            const float shX = sx + side * (m_ctx.heroW * 0.42f);
            const float shY0 = sy - m_ctx.heroH * 0.16f;
            const float shY1 = sy + m_ctx.heroH * 0.44f;
            WinPlatform::DrawPolyQuad(
                shX + side * 1.2f, shY0, bright,
                shX + side * 1.6f, shY1, { bright.r, bright.g, bright.b, a * 0.52f },
                shX - side * 1.6f, shY1, fadeZero,
                shX - side * 1.4f, shY0, fadeZero);

            // Subtle specular glint on lit brim tip
            DrawInkSoftHalo(hatBrimX, hatBrimY, 4.8f, { bright.r, bright.g, bright.b, a * 0.55f }, fadeZero, 8);
        }
    }

    // 2. Directional 16-light Rim Lighting on active Ink Bosses (Body A + Stage 28 Twin Body B)
    if (m_ctx.boss && m_ctx.boss->active && m_ctx.boss->state != InkBossState::Dying) {
        const InkBossState& bs = *m_ctx.boss;
        auto drawBossRimArc = [&](float bwx, float bwy, float rx, float ry) {
            float dx = 0.0f, dy = 0.0f, str = 0.0f;
            Color4 rCol{};
            if (!ComputeRimLight(bwx, bwy, false, dx, dy, rCol, str)) return;
            const float sx = bwx - camX;
            const float sy = bwy - camY;
            const float baseAng = std::atan2(dy, dx);
            const float a = std::min(0.84f, str * 0.78f);
            const Color4 bright{ std::min(1.0f, rCol.r * 0.65f + 0.35f),
                                 std::min(1.0f, rCol.g * 0.65f + 0.35f),
                                 std::min(1.0f, rCol.b * 0.65f + 0.35f), a };
            const Color4 fadeZero{ rCol.r, rCol.g, rCol.b, 0.0f };
            constexpr int kSegs = 6;
            const float span = 1.15f; // +/- ~66 deg lit hemisphere contour
            for (int i = 0; i < kSegs; ++i) {
                const float u0 = -1.0f + 2.0f * ((float)i / (float)kSegs);
                const float u1 = -1.0f + 2.0f * ((float)(i + 1) / (float)kSegs);
                const float a0 = baseAng + u0 * span;
                const float a1 = baseAng + u1 * span;
                const float w0 = std::max(0.0f, std::cos(u0 * 1.45f));
                const float w1 = std::max(0.0f, std::cos(u1 * 1.45f));
                const float ox0 = sx + std::cos(a0) * rx;
                const float oy0 = sy + std::sin(a0) * ry;
                const float ox1 = sx + std::cos(a1) * rx;
                const float oy1 = sy + std::sin(a1) * ry;
                const float ix0 = sx + std::cos(a0) * (rx - 3.6f);
                const float iy0 = sy + std::sin(a0) * (ry - 3.6f);
                const float ix1 = sx + std::cos(a1) * (rx - 3.6f);
                const float iy1 = sy + std::sin(a1) * (ry - 3.6f);
                WinPlatform::DrawPolyQuad(
                    ox0, oy0, { bright.r, bright.g, bright.b, a * w0 },
                    ox1, oy1, { bright.r, bright.g, bright.b, a * w1 },
                    ix1, iy1, fadeZero,
                    ix0, iy0, fadeZero);
            }
        };
        const bool aerialA = (bs.bossType == 1 || bs.bossType == 3 || bs.bossType == 5 ||
                              bs.bossType == 7 || bs.bossType == 11 || bs.bossType == 12 ||
                              (bs.bossType == 6 && bs.hp <= 5) ||
                              (bs.bossType == 9 && bs.hp <= 4));
        if (bs.bossType != 10 || bs.mainHp > 0) {
            const float cyA = (bs.bossType == 8) ? (bs.y - 68.0f)
                            : (bs.bossType == 9 && bs.hp > 4) ? (bs.y - 58.0f)
                            : (aerialA ? bs.y : (bs.y - 26.0f));
            const float rxA = (bs.bossType == 8 || bs.bossType == 9) ? 38.0f : 22.0f;
            const float ryA = (bs.bossType == 8 || bs.bossType == 9) ? 44.0f : 28.0f;
            drawBossRimArc(bs.x + bs.hitRecoilX, cyA + bs.hitRecoilY, rxA, ryA);
        }
        if (bs.bossType == 10 && bs.twinActive && bs.twinHp > 0) {
            drawBossRimArc(bs.twinX + bs.twinHitRecoilX, bs.twinY + bs.twinHitRecoilY, 21.0f, 19.0f);
        }
    }

    WinPlatform::SetAdditiveBlending(false);
}

void InkEngineRenderer::DrawInkBossKillFlash(const InkBossState& boss, float camX, float camY,
                                             float viewW, float viewH) const {
    const float t = 1.0f - std::max(0.0f, std::min(1.0f, boss.killFlashTimer / 0.44f));
    const float bx = boss.x - camX;
    const float by = ((boss.bossType == 8) ? (boss.y - 70.0f)
                    : (boss.bossType == 9) ? ((boss.hp <= 4) ? boss.y : (boss.y - 62.0f))
                    : ((boss.bossType == 1 || boss.bossType == 3 || boss.bossType == 5 ||
                        boss.bossType == 7 || boss.bossType == 11 || boss.bossType == 12 ||
                        (boss.bossType == 6 && boss.hp <= 5)) ? boss.y : (boss.y - 24.0f))) - camY;

    if (t < 0.16f) {
        // Opening negative-space Xuan-white blinding slash impact with cyan/crimson VHS cleave
        WinPlatform::DrawQuad(0.0f, 0.0f, viewW, viewH, { 0.98f, 0.97f, 0.94f, 0.96f });
        WinPlatform::DrawRotatedQuad(bx, by - 6.0f, viewW * 1.45f, 6.0f, -24.0f, { 0.08f, 0.96f, 1.0f, 0.98f });
        WinPlatform::DrawRotatedQuad(bx, by, viewW * 1.45f, 18.0f, -24.0f, { 0.04f, 0.04f, 0.05f, 1.0f });
        WinPlatform::DrawRotatedQuad(bx, by + 4.0f, viewW * 1.45f, 5.5f, -24.0f, { 1.0f, 0.14f, 0.54f, 1.0f });
    } else {
        // Deep charred-ink darkness split diagonally by chromatic cyan + crimson-magenta + Xuan-white cleave
        const float fade = (t < 0.72f) ? 1.0f : std::max(0.0f, 1.0f - (t - 0.72f) / 0.28f);
        WinPlatform::DrawQuad(0.0f, 0.0f, viewW, viewH, { 0.02f, 0.02f, 0.04f, 0.93f * fade });
        const float slashW = (1.0f - (t - 0.16f) * 0.75f);
        WinPlatform::DrawRotatedQuad(bx, by - 10.0f * slashW, viewW * 1.55f, std::max(4.0f, 18.0f * slashW), -24.0f, { 0.08f, 0.96f, 1.0f, 0.92f * fade });
        WinPlatform::DrawRotatedQuad(bx, by + 10.0f * slashW, viewW * 1.55f, std::max(4.0f, 18.0f * slashW), -24.0f, { 1.0f, 0.14f, 0.56f, 0.92f * fade });
        WinPlatform::DrawRotatedQuad(bx, by, viewW * 1.55f, std::max(6.0f, 30.0f * slashW), -24.0f, { 0.98f, 0.98f, 0.96f, 0.98f * fade });
        WinPlatform::DrawRotatedQuad(bx, by, viewW * 1.55f, std::max(2.6f, 10.0f * slashW), -24.0f, { 0.94f, 0.16f, 0.24f, 0.98f * fade });
        // Shattering cyan & cinnabar-gold seal shards radiating outward from the Boss
        for (int k = 0; k < 5; ++k) {
            const float ang = ((float)k * 1.2566f) + 0.35f;
            const float dist = (t - 0.16f) * 195.0f;
            const float fx = bx + std::cos(ang) * dist;
            const float fy = by + std::sin(ang) * dist;
            WinPlatform::DrawRotatedQuad(fx, fy, 11.0f * fade, 11.0f * fade, 45.0f + dist * 1.4f,
                                         (k & 1) ? Color4{ 0.10f, 0.96f, 1.0f, fade } : Color4{ 0.98f, 0.78f, 0.28f, fade });
            WinPlatform::DrawRotatedQuad(fx, fy, 7.0f * fade, 7.0f * fade, 45.0f + dist * 1.4f, { 1.0f, 0.16f, 0.44f, fade });
        }
    }
}

void InkEngineRenderer::DrawInkBossIntroCard(const InkBossState& boss, float baseW, float baseH, const HgeFont& font) const {
    if (!boss.active || boss.introTimer <= 0.0f || baseW <= 1.0f || baseH <= 1.0f) return;

    // Wave 5 Minimalist Compact Boss Title Pill (no poetic subtitle clutter — crisp seal + short Boss name only!)
    struct BossPillMeta {
        const char* titleZh;
        const char* titleEn;
        Color4 accent;
    };
    static const BossPillMeta kBossPills[13] = {
        { "\xe5\x89\x91\xe9\xad\x94", "BLADE",   { 0.96f, 0.28f, 0.22f, 1.0f } },
        { "\xe5\xa2\xa8\xe5\x82\x80", "ARCHON",  { 0.18f, 0.92f, 1.00f, 1.0f } },
        { "\xe6\x89\x87\xe5\xae\xa2", "FAN",     { 1.00f, 0.30f, 0.58f, 1.0f } },
        { "\xe8\x9b\x9b\xe5\xa7\xac", "WEAVER",  { 0.88f, 0.40f, 1.00f, 1.0f } },
        { "\xe5\xa4\xa9\xe5\xb0\x8a", "SHOGUN",  { 0.98f, 0.80f, 0.28f, 1.0f } },
        { "\xe9\xaa\xb0\xe9\xad\x94", "DICE",    { 1.00f, 0.26f, 0.72f, 1.0f } },
        { "\xe9\xbe\x99\xe8\xbe\x87", "DRAKE",   { 1.00f, 0.48f, 0.16f, 1.0f } },
        { "\xe5\x82\x80\xe5\xb8\x88", "OPERA",   { 0.24f, 0.94f, 0.68f, 1.0f } },
        { "\xe6\xaf\x92\xe8\x8e\xb2", "LOTUS",   { 1.00f, 0.22f, 0.44f, 1.0f } },
        { "\xe5\xa6\x96\xe8\x88\xb0", "GALLEON", { 0.14f, 0.92f, 1.00f, 1.0f } },
        { "\xe5\x8f\x8c\xe7\x85\x9e", "TWINS",   { 0.98f, 0.76f, 0.28f, 1.0f } },
        { "\xe9\xbc\x93\xe9\xad\x94", "DRUM",    { 0.98f, 0.78f, 0.24f, 1.0f } },
        { "\xe9\x95\x9c\xe5\x89\x91", "MIRROR",  { 0.28f, 0.92f, 1.00f, 1.0f } }
    };

    const int idx = std::max(0, std::min(12, boss.bossType));
    const BossPillMeta& meta = kBossPills[idx];
    const float maxT = (boss.introMaxTimer > 0.05f) ? boss.introMaxTimer : 1.05f;
    const float elapsed01 = std::max(0.0f, std::min(1.0f, 1.0f - boss.introTimer / maxT));

    const float uiScale = std::max(0.75f, std::min(1.8f, baseH / 320.0f));
    float alpha = 1.0f;
    float slideY = 0.0f;
    if (elapsed01 < 0.20f) {
        const float u = elapsed01 / 0.20f;
        const float easeOut = 1.0f - (1.0f - u) * (1.0f - u);
        alpha = easeOut;
        slideY = (1.0f - easeOut) * (-7.0f * uiScale);
    } else if (elapsed01 > 0.72f) {
        const float u = (elapsed01 - 0.72f) / 0.28f;
        alpha = (1.0f - u) * (1.0f - u);
        slideY = u * (-4.0f * uiScale);
    }
    if (alpha <= 0.01f) return;

    const bool isZh = Loc::IsZh();
    const char* titleStr = isZh ? meta.titleZh : meta.titleEn;
    const float baseLh = std::max(8.0f, font.GetLineHeight(1.0f));
    float titleSc = ((isZh ? 14.0f : 12.8f) * uiScale) / baseLh;
    float textW = font.GetStringWidth(titleStr, titleSc);
    const float maxTextW = 112.0f * uiScale;
    if (textW > maxTextW && textW > 0.5f) {
        titleSc *= (maxTextW / textW);
        textW = font.GetStringWidth(titleStr, titleSc);
    }
    const float textH = font.GetLineHeight(titleSc);

    const float sealSz = 12.0f * uiScale;
    const float gap = 8.0f * uiScale;
    const float contentW = sealSz + gap + textW;
    const float pillH = 26.0f * uiScale;
    const float pillW = std::max(108.0f * uiScale, std::min(164.0f * uiScale, contentW + 34.0f * uiScale));
    const float tailW = 14.0f * uiScale;
    const float cx = baseW * 0.5f;
    const float bx0 = cx - pillW * 0.5f;
    const float bx1 = cx + pillW * 0.5f;
    const float by0 = 36.0f * uiScale + slideY;
    const float by1 = by0 + pillH;

    // Soft translucent dark-ink wash backing (alpha <= 0.72, tapered ends)
    const Color4 inkBody{ 0.032f, 0.038f, 0.054f, 0.70f * alpha };
    const Color4 inkZero{ 0.032f, 0.038f, 0.054f, 0.0f };
    WinPlatform::DrawPolyQuad(bx0 - tailW, by0 + 2.0f * uiScale, inkZero,
                              bx0, by0, inkBody,
                              bx0, by1, inkBody,
                              bx0 - tailW * 0.72f, by1 - 1.5f * uiScale, inkZero);
    WinPlatform::DrawQuad(bx0, by0, pillW, pillH, inkBody);
    WinPlatform::DrawPolyQuad(bx1, by0, inkBody,
                              bx1 + tailW * 0.72f, by0 + 1.5f * uiScale, inkZero,
                              bx1 + tailW, by1 - 2.0f * uiScale, inkZero,
                              bx1, by1, inkBody);

    // Thin 1px muted gold/accent top hairline + subtle bottom rule
    const float lineH = std::max(1.0f, 1.0f * uiScale);
    const Color4 topLine{ meta.accent.r * 0.85f + 0.15f, meta.accent.g * 0.80f + 0.14f, meta.accent.b * 0.70f + 0.10f, 0.68f * alpha };
    const Color4 topFade{ topLine.r, topLine.g, topLine.b, 0.0f };
    WinPlatform::DrawPolyQuad(bx0 - tailW * 0.5f, by0, topFade, bx0 + 8.0f * uiScale, by0, topLine,
                              bx0 + 8.0f * uiScale, by0 + lineH, topLine, bx0 - tailW * 0.5f, by0 + lineH, topFade);
    WinPlatform::DrawQuad(bx0 + 8.0f * uiScale, by0, std::max(4.0f, pillW - 16.0f * uiScale), lineH, topLine);
    WinPlatform::DrawPolyQuad(bx1 - 8.0f * uiScale, by0, topLine, bx1 + tailW * 0.5f, by0, topFade,
                              bx1 + tailW * 0.5f, by0 + lineH, topFade, bx1 - 8.0f * uiScale, by0 + lineH, topLine);
    WinPlatform::DrawQuad(bx0 + 12.0f * uiScale, by1 - lineH, std::max(4.0f, pillW - 24.0f * uiScale), lineH,
                          { 0.94f, 0.88f, 0.72f, 0.24f * alpha });

    // Centered [12x12 vermilion seal square] + [short Boss name]
    const float contentX0 = cx - contentW * 0.5f;
    const float sealCX = contentX0 + sealSz * 0.5f;
    const float sealCY = by0 + pillH * 0.5f;
    WinPlatform::DrawRotatedQuad(sealCX, sealCY, sealSz + 1.6f * uiScale, sealSz + 1.6f * uiScale, -2.5f,
                                 { 0.02f, 0.02f, 0.03f, 0.74f * alpha });
    WinPlatform::DrawRotatedQuad(sealCX, sealCY, sealSz, sealSz, -2.5f, { 0.84f, 0.15f, 0.13f, 0.90f * alpha });
    WinPlatform::DrawRotatedQuad(sealCX, sealCY, sealSz - 2.4f * uiScale, sealSz - 2.4f * uiScale, -2.5f,
                                 { 0.98f, 0.92f, 0.82f, 0.78f * alpha });
    WinPlatform::DrawRotatedQuad(sealCX, sealCY, sealSz - 4.0f * uiScale, sealSz - 4.0f * uiScale, -2.5f,
                                 { 0.84f, 0.15f, 0.13f, 0.90f * alpha });
    WinPlatform::DrawRotatedQuad(sealCX, sealCY, 2.6f * uiScale, 2.6f * uiScale, 42.5f,
                                 { 0.99f, 0.92f, 0.74f, 0.88f * alpha });

    const float textX = contentX0 + sealSz + gap;
    const float textY = by0 + (pillH - textH) * 0.5f - 0.5f * uiScale;
    font.Render(textX + 0.8f, textY + 0.8f, titleStr, titleSc, { 0.02f, 0.02f, 0.03f, 0.78f * alpha });
    font.Render(textX, textY, titleStr, titleSc, { 0.99f, 0.96f, 0.89f, 0.96f * alpha });
}

