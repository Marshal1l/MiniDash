#include "game/InkRendererInternal.h"
using namespace InkRendererDetail;

void InkEngineRenderer::DrawEntity(const GameRect& r,
                                   float camX, float camY, float viewW, float viewH,
                                   float globalTime, float alpha, bool debugOverlay) const {
    if (!r.visible || r.collected) return;
    if (IsStaticCliffRect(r)) {
        if (debugOverlay) {
            DrawWireBox(r.x1 - camX, r.y1 - camY, r.Width(), r.Height(), { 0.2f, 1.0f, 0.4f, 0.45f });
        }
        return;
    }

    const float a = r.rectColor.a;
    if (a <= 0.002f) {
        if (debugOverlay) {
            Color4 box = (r.kind == RectKind::Hazard) ? Color4{ 1.0f, 0.2f, 0.2f, 0.6f }
                                                      : Color4{ 0.4f, 0.6f, 1.0f, 0.25f };
            DrawWireBox(r.x1 - camX, r.y1 - camY, r.Width(), r.Height(), box);
        }
        return;
    }

    // Smooth interpolation for moving/orbiting entities on high-refresh monitors
    const float rawCamX = camX;
    const float rawCamY = camY;
    if (alpha < 0.999f && (!r.isFreeSize || r.mech == MechType::Ufo) && r.mech != MechType::PendulumAxe) {
        float dx = r.x1 - r.renderPrevX1;
        float dy = r.y1 - r.renderPrevY1;
        if (std::fabs(dx) < 80.0f && std::fabs(dy) < 80.0f) {
            camX -= (alpha - 1.0f) * dx;
            camY -= (alpha - 1.0f) * dy;
        }
    }

    const float sx = r.x1 - camX;
    const float sy = r.y1 - camY;
    const float w = r.Width();
    const float h = r.Height();
    const float cx = sx + w * 0.5f;
    const float cy = sy + h * 0.5f;
    const float extraH = ((r.mech == MechType::Water || r.mech == MechType::Sand) && r.param1 > 0.0f) ? r.param1 : 0.0f;
    if (sx + w < -160.0f || sx > viewW + 160.0f || sy + h + extraH < -160.0f || sy > viewH + 160.0f) {
        return;
    }

    // 1. Exit Door -> Refined Vermilion Moon-Gate / Torii Sanctuary Portal (gold trim + swaying calligraphy streamers + warm aura)
    if (r.kind == RectKind::ExitDoor) {
        if (m_toriiExitTex != 0) {
            // Hand-painted Cinnabar Torii Shrine Gate renders cleanly inside HDR pass (DrawPostAtmosphere)
            if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.2f, 1.0f, 0.4f, 0.55f });
            return;
        }
        const float trigBoost = r.doorTriggered ? (1.0f + std::min(1.0f, r.doorAnimFrame / 18.0f) * 0.5f) : 1.0f;
        const float spinSpeed = r.doorTriggered ? 180.0f : 42.0f;
        const float pulse = 0.90f + 0.10f * std::sin(globalTime * 3.8f);
        const Color4 vermilion{ 0.90f, 0.16f, 0.12f, a };
        const Color4 vermDark{ 0.54f, 0.08f, 0.07f, a };
        const Color4 darkBeam{ 0.10f, 0.09f, 0.10f, 0.96f * a };
        const Color4 gold{ 0.98f, 0.82f, 0.34f, 0.94f * a };

        // Radiant sanctuary aura behind gate
        DrawInkSoftHalo(cx, cy, std::max(w, h) * 0.85f * trigBoost,
                        { 0.98f, 0.42f, 0.18f, 0.26f * pulse * a }, { 0.96f, 0.20f, 0.14f, 0.0f }, 16);

        // Glowing vermilion-gold inner portal vortex
        WinPlatform::DrawGradientQuad(sx + 4.0f, sy + 6.0f, std::max(8.0f, w - 8.0f), std::max(10.0f, h - 8.0f),
                                      { 1.00f, 0.92f, 0.72f, 0.84f * a }, { 0.96f, 0.48f, 0.24f, 0.72f * a });
        WinPlatform::DrawRotatedQuad(cx, cy + 2.0f, w * 0.74f * trigBoost, w * 0.74f * trigBoost,
                                     globalTime * spinSpeed, { 0.92f, 0.22f, 0.14f, 0.42f * a });
        WinPlatform::DrawRotatedQuad(cx, cy + 2.0f, w * 0.50f * trigBoost, w * 0.50f * trigBoost,
                                     -globalTime * spinSpeed * 1.4f + 45.0f, gold);
        WinPlatform::DrawRotatedQuad(cx, cy + 2.0f, w * 0.26f, w * 0.26f,
                                     globalTime * spinSpeed * 2.0f, { 1.00f, 0.98f, 0.92f, 0.96f * a });

        // Twin beveled lacquer-vermilion pillars with antique gold-leaf collar rings
        const float pilW = std::max(5.5f, w * 0.16f);
        WinPlatform::DrawGradientQuadH(sx + 1.0f, sy + 3.0f, pilW, h - 3.0f, vermilion, vermDark);
        WinPlatform::DrawGradientQuadH(sx + w - pilW - 1.0f, sy + 3.0f, pilW, h - 3.0f, vermilion, vermDark);
        WinPlatform::DrawQuad(sx + 0.6f, sy + 14.0f, pilW + 0.8f, 2.2f, gold);
        WinPlatform::DrawQuad(sx + w - pilW - 1.4f, sy + 14.0f, pilW + 0.8f, 2.2f, gold);
        WinPlatform::DrawQuad(sx - 1.5f, sy + h - 5.5f, pilW + 5.0f, 5.5f, darkBeam);
        WinPlatform::DrawQuad(sx + w - pilW - 3.5f, sy + h - 5.5f, pilW + 5.0f, 5.5f, darkBeam);
        WinPlatform::DrawQuad(sx - 5.0f, sy + h - 2.0f, w + 10.0f, 2.8f, darkBeam);

        // Stepped double Torii crossbeams with upturned carved corner eaves
        WinPlatform::DrawQuad(sx - w * 0.12f, sy + 1.0f, w * 1.24f, 5.5f, vermilion);
        WinPlatform::DrawQuad(sx - w * 0.18f, sy - 2.5f, w * 1.36f, 4.0f, darkBeam);
        WinPlatform::DrawTriangle(sx - w * 0.18f, sy - 2.5f, sx - w * 0.28f, sy - 6.0f, sx - w * 0.14f, sy + 1.5f, darkBeam);
        WinPlatform::DrawTriangle(sx + w * 1.18f, sy - 2.5f, sx + w * 1.28f, sy - 6.0f, sx + w * 1.14f, sy + 1.5f, darkBeam);
        WinPlatform::DrawQuad(sx - w * 0.08f, sy + 10.5f, w * 1.16f, 3.6f, vermilion);
        WinPlatform::DrawQuad(cx - 4.5f, sy + 0.8f, 9.0f, 12.0f, darkBeam);
        WinPlatform::DrawQuad(cx - 2.6f, sy + 2.6f, 5.2f, 8.2f, gold);

        // Swaying twin calligraphy talisman banners hung beneath outer eaves
        const float banSway = std::sin(globalTime * 2.8f + (float)r.uid) * 2.6f;
        for (int side = -1; side <= 1; side += 2) {
            const float bx = (side < 0) ? (sx - w * 0.12f) : (sx + w * 1.12f);
            const float by = sy + 6.5f;
            WinPlatform::DrawPolyQuad(bx - 1.8f, by, gold, bx + 1.8f, by, gold,
                                      bx + 1.8f + banSway, by + 13.5f, vermilion,
                                      bx - 1.8f + banSway, by + 13.5f, vermilion);
        }
        // Rising golden sanctuary ember sparks
        for (int k = 0; k < 3; ++k) {
            const float u = std::fmod(globalTime * 0.65f + (float)k * 0.33f, 1.0f);
            const float ex = cx + std::sin(globalTime * 3.0f + (float)k * 2.1f) * (w * 0.28f);
            const float ey = sy + h - 6.0f - u * (h * 0.85f);
            WinPlatform::DrawQuad(ex - 1.0f, ey - 1.0f, 2.0f, 2.0f, { 1.0f, 0.92f, 0.48f, (1.0f - u) * 0.88f * a });
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.2f, 1.0f, 0.4f, 0.55f });
        return;
    }

    // 2. Collectible -> Crisp Dark-Outlined Gold-Rimmed Cinnabar Seal Pearl (rendered full-color in HDR Pass 2 when m_pearlTex != 0)
    if (r.kind == RectKind::Collectible) {
        if (m_pearlTex != 0) {
            if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.95f, 0.80f, 0.20f, 0.65f });
            return;
        }
        float bob = std::sin(globalTime * 4.0f + (float)r.uid) * 2.5f;
        float py = cy + bob;
        float pulse = 1.0f + 0.08f * std::sin(globalTime * 5.2f + (float)r.uid);
        DrawInkSoftHalo(cx, py, 16.5f * pulse, { 1.00f, 0.72f, 0.24f, 0.34f * a }, { 0.96f, 0.38f, 0.12f, 0.0f }, 14);
        DrawInkCircleApprox(cx, py, 13.0f * pulse, { 0.08f, 0.07f, 0.09f, 0.96f * a });
        WinPlatform::DrawRotatedQuad(cx, py, 11.4f * pulse, 11.4f * pulse, 45.0f, { 0.98f, 0.82f, 0.30f, 0.96f * a });
        DrawInkCircleApprox(cx, py, 8.6f, { 0.92f, 0.18f, 0.14f, 0.98f * a });
        DrawInkCircleApprox(cx - 1.5f, py - 1.5f, 3.0f, { 1.00f, 0.94f, 0.62f, 0.98f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.95f, 0.80f, 0.20f, 0.65f });
        return;
    }

    // 3. Secret Item -> Jade-Gold Talisman Orb
    if (r.kind == RectKind::SecretItem) {
        float bob = std::sin(globalTime * 3.6f + (float)r.uid) * 3.0f;
        float py = cy + bob;
        WinPlatform::DrawRotatedQuad(cx, py, 22.0f, 22.0f, globalTime * 55.0f, { 0.34f, 0.70f, 0.62f, 0.42f * a });
        WinPlatform::DrawRotatedQuad(cx, py, 16.0f, 16.0f, 45.0f - globalTime * 42.0f, { 0.95f, 0.78f, 0.30f, 0.56f * a });
        DrawInkCircleApprox(cx, py, 10.0f, { 0.98f, 0.92f, 0.42f, 0.96f * a });
        WinPlatform::DrawQuad(cx - 2.4f, py - 2.4f, 4.8f, 4.8f, { 0.88f, 0.18f, 0.12f, 0.96f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.95f, 0.80f, 0.20f, 0.65f });
        return;
    }

    // 4a. Patrolling Ink Oni Warrior (巡山墨鬼, tid=901 — clean armored silhouette + unified Crimson-Red lethal blade/visor)
    if (r.typeId == 901) {
        const float dir = r.flipX ? -1.0f : 1.0f;
        const float stride = std::sin(globalTime * 11.0f + (float)r.uid) * 4.2f;
        const float bob = std::fabs(std::sin(globalTime * 11.0f + (float)r.uid)) * 1.4f;
        const float footY = sy + h;
        const float by = footY - 12.0f - bob;
        const Color4 armorInk{ 0.06f, 0.065f, 0.08f, 0.98f * a };
        const Color4 steelHi{ 0.32f, 0.36f, 0.42f, 0.92f * a };
        const Color4 lethalR{ kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.98f * a };

        DrawInkSoftHalo(cx, by - 2.0f, 18.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.18f * a }, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.0f }, 12);
        // Articulated dark boots
        WinPlatform::DrawRotatedQuad(cx - 3.0f - stride, footY - 4.2f, 3.6f, 8.4f, -stride * 5.0f, armorInk);
        WinPlatform::DrawRotatedQuad(cx + 3.0f + stride, footY - 4.2f, 3.6f, 8.4f, stride * 5.0f, armorInk);
        // Fluttering crimson waist sash
        const float sashSway = std::sin(globalTime * 8.0f + (float)r.uid) * 2.4f;
        WinPlatform::DrawTriangle(cx - dir * 3.0f, by + 2.0f,
                                  cx - dir * 13.5f, by + 7.5f + sashSway,
                                  cx - dir * 9.0f, by + 0.8f + sashSway * 0.6f, lethalR);
        // Sculpted dark iron cuirass + waist belt + layered shoulder pauldrons
        WinPlatform::DrawPolyQuad(cx - 6.8f, by - 5.2f, armorInk, cx + 6.8f, by - 5.2f, armorInk,
                                  cx + 8.4f, by + 5.2f, armorInk, cx - 8.4f, by + 5.2f, armorInk);
        WinPlatform::DrawQuad(cx - 6.6f, by + 1.2f, 13.2f, 2.0f, lethalR);
        WinPlatform::DrawRotatedQuad(cx - dir * 7.6f, by - 4.0f, 7.2f, 3.4f, -dir * 26.0f, steelHi);
        WinPlatform::DrawRotatedQuad(cx + dir * 7.0f, by - 4.0f, 6.8f, 3.2f, dir * 24.0f, steelHi);
        // Horned kabuto helmet + sharp unified Crimson-Red eye-visor
        DrawInkCircleApprox(cx, by - 9.8f, 11.2f, armorInk);
        WinPlatform::DrawTriangle(cx - 4.4f, by - 12.2f, cx - 1.4f, by - 14.0f, cx - 8.2f, by - 21.0f, steelHi);
        WinPlatform::DrawTriangle(cx + 1.4f, by - 14.0f, cx + 4.4f, by - 12.2f, cx + 8.2f, by - 21.0f, steelHi);
        WinPlatform::DrawRotatedQuad(cx + dir * 2.6f, by - 9.6f, 5.2f, 2.0f, dir * -12.0f, lethalR);
        WinPlatform::DrawRotatedQuad(cx + dir * 2.8f, by - 9.6f, 2.6f, 0.9f, dir * -12.0f, { 1.0f, 0.92f, 0.84f, 0.98f * a });
        // Naginata polearm with dark steel shaft & unified Crimson-Red razor tip
        const float nTilt = dir * 16.0f + std::sin(globalTime * 5.5f + (float)r.uid) * 2.5f;
        const float shaftX = cx + dir * 9.0f;
        const float shaftY = by - 2.0f;
        WinPlatform::DrawRotatedQuad(shaftX, shaftY, 22.0f, 2.2f, -dir * 8.0f + nTilt * 0.2f, armorInk);
        WinPlatform::DrawTriangle(shaftX + dir * 8.5f, shaftY - 3.0f,
                                  shaftX + dir * 8.5f, shaftY + 2.4f,
                                  shaftX + dir * 20.0f, shaftY - 1.8f, lethalR);
        WinPlatform::DrawTriangle(shaftX + dir * 11.0f, shaftY - 1.5f,
                                  shaftX + dir * 11.0f, shaftY + 0.5f,
                                  shaftX + dir * 18.8f, shaftY - 1.6f, { 1.0f, 0.94f, 0.86f, 0.95f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.2f, 0.2f, 0.6f });
        return;
    }

    // 4b. Hovering Talisman Spirit (符妖, tid=902 — fires PARRYABLE Electric-Blue ink orbs!)
    if (r.typeId == 902) {
        const float bob = std::sin(globalTime * 3.8f + (float)r.uid) * 3.2f;
        const float wy = cy + bob;
        const bool telegraph = (r.mechTimer < 0.55f);
        const float pulse = telegraph ? (1.16f + 0.20f * std::sin(globalTime * 28.0f)) : (1.0f + 0.08f * std::sin(globalTime * 4.5f));
        const Color4 pBlue{ kParryBlue.r, kParryBlue.g, kParryBlue.b, a };
        DrawInkSoftHalo(cx, wy, 20.0f * pulse,
                        telegraph ? Color4{ pBlue.r, pBlue.g, pBlue.b, 0.48f * a } : Color4{ pBlue.r, pBlue.g, pBlue.b, 0.24f * a },
                        { pBlue.r, pBlue.g, pBlue.b, 0.0f }, 14);
        // Clean obsidian shrine mask core + Electric-Blue summoning eye (telegraphs parryable blue shot)
        DrawInkCircleApprox(cx, wy, 15.2f, { 0.06f, 0.07f, 0.10f, 0.98f * a });
        WinPlatform::DrawRotatedQuad(cx, wy, 10.6f, 10.6f, 45.0f, { 0.18f, 0.22f, 0.28f, 0.94f * a });
        DrawInkCircleApprox(cx, wy, telegraph ? 7.6f : 5.2f, telegraph ? Color4{ 0.92f, 0.99f, 1.0f, 0.99f * a } : pBlue);
        // 3 orbiting paper talisman slips framed in crisp ink with blue parry telegraph rim
        for (int k = 0; k < 3; ++k) {
            const float ang = globalTime * (telegraph ? 4.4f : 2.1f) + (float)k * (2.0f * kInkPi / 3.0f);
            const float tx = cx + std::cos(ang) * 18.0f;
            const float ty = wy + std::sin(ang) * 11.5f;
            const float tilt = std::sin(ang) * 14.0f;
            WinPlatform::DrawRotatedQuad(tx, ty, 8.0f, 14.2f, tilt, telegraph ? pBlue : Color4{ 0.08f, 0.09f, 0.12f, 0.94f * a });
            WinPlatform::DrawRotatedQuad(tx, ty, 5.4f, 11.4f, tilt, { 0.96f, 0.92f, 0.80f, 0.98f * a });
            WinPlatform::DrawRotatedQuad(tx, ty, 2.6f, 6.0f, tilt, pBlue);
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.2f, 0.2f, 0.6f });
        return;
    }

    // 4c. Awakening Ink Crow (追影墨鸦, MechType::ChasingEnemy / tid=195 — unified Crimson-Red lethal predator)
    if (r.mech == MechType::ChasingEnemy) {
        const Color4 crowInk{ 0.05f, 0.06f, 0.08f, 0.98f * a };
        const Color4 wingEdge{ 0.20f, 0.22f, 0.26f, 0.90f * a };
        const Color4 eyeRed{ kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.99f * a };
        if (!r.chasingAwake) {
            const float bob = std::sin(globalTime * 2.2f + (float)r.uid) * 1.1f;
            DrawInkSoftHalo(cx, cy + bob, 14.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.14f * a }, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.0f }, 12);
            WinPlatform::DrawPolyQuad(cx - 8.5f, cy - 3.0f + bob, crowInk, cx + 8.5f, cy - 3.0f + bob, crowInk,
                                      cx + 10.5f, cy + 12.0f + bob, crowInk, cx - 10.5f, cy + 12.0f + bob, crowInk);
            DrawInkCircleApprox(cx, cy - 6.5f + bob, 10.2f, crowInk);
            WinPlatform::DrawTriangle(cx - 3.0f, cy + 10.0f + bob, cx + 3.0f, cy + 10.0f + bob, cx, cy + 17.0f + bob, wingEdge);
            WinPlatform::DrawQuad(cx - 3.8f, cy - 7.5f + bob, 2.8f, 1.5f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.78f * a });
            WinPlatform::DrawQuad(cx + 1.0f, cy - 7.5f + bob, 2.8f, 1.5f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.78f * a });
        } else {
            const float deg = r.curAimAngle * kInkRadToDeg;
            const float fx = std::cos(r.curAimAngle);
            const float fy = std::sin(r.curAimAngle);
            const float rx = -fy;
            const float ry = fx;
            const float flap = std::sin(globalTime * 22.0f + (float)r.uid) * 9.5f;
            DrawInkSoftHalo(cx, cy, 22.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.28f * a }, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.0f }, 14);
            WinPlatform::DrawTriangle(cx - fx * 3.0f, cy - fy * 3.0f,
                                      cx - fx * 11.0f - rx * (21.0f + flap * 0.4f), cy - fy * 11.0f - ry * (21.0f + flap * 0.4f),
                                      cx - fx * 16.0f - rx * (8.0f + flap * 0.25f),  cy - fy * 16.0f - ry * (8.0f + flap * 0.25f), crowInk);
            WinPlatform::DrawTriangle(cx - fx * 3.0f, cy - fy * 3.0f,
                                      cx - fx * 11.0f + rx * (21.0f + flap * 0.4f), cy - fy * 11.0f + ry * (21.0f + flap * 0.4f),
                                      cx - fx * 16.0f + rx * (8.0f + flap * 0.25f),  cy - fy * 16.0f + ry * (8.0f + flap * 0.25f), crowInk);
            // Unified Crimson-Red lethal wingtips (no misleading cyan!)
            WinPlatform::DrawTriangle(cx - fx * 10.0f - rx * (21.5f + flap * 0.4f), cy - fy * 10.0f - ry * (21.5f + flap * 0.4f),
                                      cx - fx * 15.0f - rx * (14.5f + flap * 0.30f), cy - fy * 15.0f - ry * (14.5f + flap * 0.30f),
                                      cx - fx * 8.0f  - rx * (13.0f + flap * 0.28f), cy - fy * 8.0f  - ry * (13.0f + flap * 0.28f),
                                      eyeRed);
            WinPlatform::DrawTriangle(cx - fx * 10.0f + rx * (21.5f + flap * 0.4f), cy - fy * 10.0f + ry * (21.5f + flap * 0.4f),
                                      cx - fx * 15.0f + rx * (14.5f + flap * 0.30f), cy - fy * 15.0f + ry * (14.5f + flap * 0.30f),
                                      cx - fx * 8.0f  + rx * (13.0f + flap * 0.28f), cy - fy * 8.0f  + ry * (13.0f + flap * 0.28f),
                                      eyeRed);
            WinPlatform::DrawTriangle(cx - fx * 7.0f - rx * 4.5f, cy - fy * 7.0f - ry * 4.5f,
                                      cx - fx * 7.0f + rx * 4.5f, cy - fy * 7.0f + ry * 4.5f,
                                      cx - fx * 20.0f, cy - fy * 20.0f, wingEdge);
            WinPlatform::DrawRotatedQuad(cx, cy, 17.0f, 9.5f, deg, crowInk);
            WinPlatform::DrawTriangle(cx + fx * 6.0f - rx * 4.0f, cy + fy * 6.0f - ry * 4.0f,
                                      cx + fx * 6.0f + rx * 4.0f, cy + fy * 6.0f + ry * 4.0f,
                                      cx + fx * 17.5f, cy + fy * 17.5f, eyeRed);
            WinPlatform::DrawRotatedQuad(cx + fx * 4.5f - rx * 2.5f, cy + fy * 4.5f - ry * 2.5f, 4.4f, 2.2f, deg + 18.0f, eyeRed);
            WinPlatform::DrawRotatedQuad(cx + fx * 4.5f + rx * 2.5f, cy + fy * 4.5f + ry * 2.5f, 4.4f, 2.2f, deg - 18.0f, eyeRed);
            WinPlatform::DrawRotatedQuad(cx + fx * 5.0f - rx * 2.5f, cy + fy * 5.0f - ry * 2.5f, 2.0f, 1.0f, deg + 18.0f, { 1.0f, 0.94f, 0.68f, 0.98f * a });
            WinPlatform::DrawRotatedQuad(cx + fx * 5.0f + rx * 2.5f, cy + fy * 5.0f + ry * 2.5f, 2.0f, 1.0f, deg - 18.0f, { 1.0f, 0.94f, 0.68f, 0.98f * a });
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.2f, 0.2f, 0.6f });
        return;
    }

    // 4d. Killable Ink Shadow Wisps (tid=173) & Flying Moth variant when moving/orbiting
    if (r.typeId == 173 || r.mech == MechType::Monster) {
        const float rad = r.isCircularHazard ? r.hazardRadius : std::max(10.0f, std::min(w, h) * 0.45f);
        const float bob = std::sin(globalTime * 4.2f + (float)r.uid) * 3.0f;
        const float wy = cy + bob;
        const float sway = std::sin(globalTime * 6.5f + (float)r.uid * 1.3f) * 3.2f;
        const bool isMoving = (r.moveDurationX > 0.01f || r.moveDurationY > 0.01f || std::fabs(r.orbitSpeed) > 0.001f);
        DrawInkSoftHalo(cx, wy, rad * 1.55f, { 0.86f, 0.14f, 0.11f, 0.28f * a }, { 0.86f, 0.14f, 0.11f, 0.0f }, 16);
        if (isMoving) {
            const float flap = std::sin(globalTime * 18.0f + (float)r.uid) * 6.0f;
            const Color4 wingInk{ 0.07f, 0.06f, 0.08f, 0.88f * a };
            const Color4 wingTip{ 0.26f, 0.12f, 0.14f, 0.54f * a };
            WinPlatform::DrawTriangle(cx - 4.0f, wy - 2.0f, wingInk,
                                      cx - rad * 1.65f, wy - rad * 0.95f + flap, wingTip,
                                      cx - rad * 1.25f, wy + rad * 0.55f + flap * 0.5f, wingInk);
            WinPlatform::DrawTriangle(cx + 4.0f, wy - 2.0f, wingInk,
                                      cx + rad * 1.65f, wy - rad * 0.95f + flap, wingTip,
                                      cx + rad * 1.25f, wy + rad * 0.55f + flap * 0.5f, wingInk);
        }
        const Color4 tailBase{ 0.06f, 0.06f, 0.08f, 0.94f * a };
        const Color4 tailTip{ 0.18f, 0.12f, 0.14f, 0.35f * a };
        WinPlatform::DrawTriangle(cx - rad * 0.68f, wy + rad * 0.10f, tailBase,
                                  cx - rad * 0.12f, wy + rad * 0.26f, tailBase,
                                  cx - rad * 0.56f + sway * 0.85f, wy + rad * 1.24f, tailTip);
        WinPlatform::DrawTriangle(cx - rad * 0.28f, wy + rad * 0.22f, tailBase,
                                  cx + rad * 0.28f, wy + rad * 0.22f, tailBase,
                                  cx + sway, wy + rad * 1.48f, tailTip);
        WinPlatform::DrawTriangle(cx + rad * 0.12f, wy + rad * 0.26f, tailBase,
                                  cx + rad * 0.68f, wy + rad * 0.10f, tailBase,
                                  cx + rad * 0.56f + sway * 0.75f, wy + rad * 1.18f, tailTip);
        const Color4 maskInk{ 0.055f, 0.06f, 0.075f, 0.98f * a };
        WinPlatform::DrawTriangle(cx - rad * 0.72f, wy - rad * 0.32f, maskInk,
                                  cx - rad * 0.22f, wy - rad * 0.52f, maskInk,
                                  cx - rad * 0.92f, wy - rad * 1.18f, maskInk);
        WinPlatform::DrawTriangle(cx + rad * 0.22f, wy - rad * 0.52f, maskInk,
                                  cx + rad * 0.72f, wy - rad * 0.32f, maskInk,
                                  cx + rad * 0.92f, wy - rad * 1.18f, maskInk);
        DrawInkCircleApprox(cx, wy - 1.5f, rad * 1.15f, maskInk);
        WinPlatform::DrawRotatedQuad(cx, wy - rad * 0.42f, rad * 0.72f, 2.0f, 0.0f, { 0.88f, 0.86f, 0.80f, 0.42f * a });
        WinPlatform::DrawTriangle(cx - 2.6f, wy - rad * 0.42f, cx + 2.6f, wy - rad * 0.42f, cx, wy - rad * 0.12f,
                                  { 0.88f, 0.86f, 0.80f, 0.42f * a });
        const Color4 eyeGlow{ 0.98f, 0.20f, 0.11f, 0.99f * a };
        const Color4 eyeCore{ 1.0f, 0.92f, 0.56f, 0.98f * a };
        WinPlatform::DrawRotatedQuad(cx - 4.0f, wy - 2.0f, 5.4f, 2.6f, 16.0f, eyeGlow);
        WinPlatform::DrawRotatedQuad(cx + 4.0f, wy - 2.0f, 5.4f, 2.6f, -16.0f, eyeGlow);
        WinPlatform::DrawRotatedQuad(cx - 4.0f, wy - 2.0f, 2.8f, 1.1f, 16.0f, eyeCore);
        WinPlatform::DrawRotatedQuad(cx + 4.0f, wy - 2.0f, 2.8f, 1.1f, -16.0f, eyeCore);
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.2f, 0.2f, 0.6f });
        return;
    }

    // 4e. Temple Crescent Halberd Pendulum (古刹月刃摆锤, tid=182)
    if (r.mech == MechType::PendulumAxe) {
        const float px = r.pendulumPivotX - camX;
        const float py = r.pendulumPivotY - camY;
        const float dx = cx - px;
        const float dy = cy - py;
        const float len = std::hypot(dx, dy);
        const float angDeg = std::atan2(dy, dx) * kInkRadToDeg;
        const Color4 chainInk{ 0.08f, 0.09f, 0.09f, 0.94f * a };
        WinPlatform::DrawRotatedQuad((px + cx) * 0.5f, (py + cy) * 0.5f, len, 2.6f, angDeg, chainInk);
        const int links = std::max(3, (int)(len / 14.0f));
        for (int k = 1; k < links; ++k) {
            float u = (float)k / (float)links;
            DrawInkCircleApprox(px + dx * u, py + dy * u, 4.4f, { 0.22f, 0.24f, 0.24f, 0.90f * a });
        }
        DrawInkCircleApprox(px, py, 9.0f, chainInk);
        DrawInkCircleApprox(px, py, 4.2f, { 0.88f, 0.18f, 0.12f, 0.92f * a });
        const float rad = std::atan2(dy, dx);
        const float fx = std::cos(rad), fy = std::sin(rad);
        const float rx = -fy, ry = fx;
        DrawInkSoftHalo(cx, cy, 26.0f, { 0.90f, 0.16f, 0.11f, 0.24f * a }, { 0.90f, 0.16f, 0.11f, 0.0f }, 16);
        WinPlatform::DrawTriangle(cx - fx * 6.0f, cy - fy * 6.0f,
                                  cx + fx * 10.0f - rx * 26.0f, cy + fy * 10.0f - ry * 26.0f,
                                  cx + fx * 15.0f + rx * 26.0f, cy + fy * 15.0f + ry * 26.0f, chainInk);
        WinPlatform::DrawTriangle(cx + fx * 1.0f - rx * 24.0f, cy + fy * 1.0f - ry * 24.0f,
                                  cx + fx * 14.0f - rx * 18.0f, cy + fy * 14.0f - ry * 18.0f,
                                  cx + fx * 10.0f - rx * 29.0f, cy + fy * 10.0f - ry * 29.0f, { 0.95f, 0.18f, 0.11f, 0.98f * a });
        WinPlatform::DrawTriangle(cx + fx * 1.0f + rx * 24.0f, cy + fy * 1.0f + ry * 24.0f,
                                  cx + fx * 14.0f + rx * 18.0f, cy + fy * 14.0f + ry * 18.0f,
                                  cx + fx * 10.0f + rx * 29.0f, cy + fy * 10.0f + ry * 29.0f, { 0.95f, 0.18f, 0.11f, 0.98f * a });
        DrawInkCircleApprox(cx, cy, 8.5f, { 0.92f, 0.18f, 0.12f, 0.95f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.2f, 0.2f, 0.6f });
        return;
    }

    // 4e-2. Cyber-Ink Precision Parkour, Puzzle, Gravity, Escape Tide & Momentum Suite (914..951)
    if ((r.typeId >= InkTid::kPogoSaw && r.typeId <= InkTid::kFlipPlatform) ||
        (r.typeId >= InkTid::kPrismMirror && r.typeId <= InkTid::kBoss13)) {
        DrawInkParkourEntity(r, sx, sy, w, h, cx, cy, rawCamX, rawCamY, globalTime, a, debugOverlay);
        return;
    }

    // 4f. Circular Hazards / Saws / Traps -> Rotating Cinnabar-Ink Lotus Saw (soft radial halo)
    if (r.isCircularHazard || r.mech == MechType::Trap) {
        float rad = r.isCircularHazard ? r.hazardRadius : (std::max(10.0f, std::min(w, h) * 0.46f));
        float spin = globalTime * ((r.mech == MechType::Trap) ? 40.0f : 200.0f);
        DrawInkSoftHalo(cx, cy, rad * 1.45f, { 0.90f, 0.18f, 0.12f, 0.26f * a }, { 0.90f, 0.18f, 0.12f, 0.0f }, 16);
        const Color4 bladeInk{ 0.075f, 0.08f, 0.08f, 0.94f * a };
        const Color4 bladeTip{ 0.94f, 0.17f, 0.11f, 0.98f * a };
        for (int b = 0; b < 6; ++b) {
            float angDeg = spin + (float)b * 60.0f;
            float angRad = angDeg * kInkDegToRad;
            float fx = std::cos(angRad), fy = std::sin(angRad);
            float tx = -fy, ty = fx;
            float rBase = rad * 0.44f;
            float rMid  = rad * 0.80f;
            float rTip  = rad * 1.18f;
            float b0x = cx + fx * rBase - tx * rad * 0.24f, b0y = cy + fy * rBase - ty * rad * 0.24f;
            float b1x = cx + fx * rBase + tx * rad * 0.14f, b1y = cy + fy * rBase + ty * rad * 0.14f;
            float apx = cx + fx * rTip  + tx * rad * 0.34f, apy = cy + fy * rTip  + ty * rad * 0.34f;
            WinPlatform::DrawTriangle(b0x, b0y, b1x, b1y, apx, apy, bladeInk);
            float m0x = cx + fx * rMid - tx * rad * 0.05f, m0y = cy + fy * rMid - ty * rad * 0.05f;
            float m1x = cx + fx * rMid + tx * rad * 0.18f, m1y = cy + fy * rMid + ty * rad * 0.18f;
            WinPlatform::DrawTriangle(m0x, m0y, m1x, m1y, apx, apy, bladeTip);
        }
        DrawInkCircleApprox(cx, cy, rad * 1.12f, { 0.09f, 0.09f, 0.085f, 0.96f * a });
        DrawInkCircleApprox(cx, cy, rad * 0.56f, { 0.92f, 0.18f, 0.12f, 0.96f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.2f, 0.2f, 0.6f });
        return;
    }

    // 4g. Cyber-Ink Stage Mechanisms (905..913 & Conveyor 116) — placed BEFORE generic Hazard/Portal branches!
    if (r.typeId == 907 || r.typeId == 910 || r.typeId == 911 || r.typeId == 912 ||
        r.typeId == 928 || r.typeId == 929 || r.typeId == 930 ||
        r.typeId == 931 || r.typeId == 932 || r.typeId == 933) {
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.1f, 0.96f, 1.0f, 0.55f });
        return;
    }
    if (r.typeId == 905) {
        // Cyber-Ink Floor Pressure Switch (unified Amber-Gold idle -> Electric Cyan active)
        const Color4 glow = r.buttonPressed ? Color4{ kParryBlue.r, kParryBlue.g, kParryBlue.b, 0.98f * a }
                                            : Color4{ kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.98f * a };
        const float press = r.buttonPressed ? 4.0f : 0.0f;
        WinPlatform::DrawQuad(sx - 2.0f, sy + h - 5.0f, w + 4.0f, 5.0f, { 0.08f, 0.11f, 0.15f, 0.98f * a });
        WinPlatform::DrawQuad(sx + 2.0f, sy + press, std::max(4.0f, w - 4.0f), std::max(3.0f, h - press - 4.0f), glow);
        WinPlatform::DrawQuad(sx + 5.0f, sy + press + 1.2f, std::max(2.0f, w - 10.0f), 1.8f, { 1.0f, 0.98f, 0.94f, 0.85f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, glow);
        return;
    }
    if (r.typeId == 906) {
        // Cyber-Ink Switch Gate (unified Crimson-Red solid barrier -> Electric Cyan open frame)
        const Color4 barCol = r.isSolid ? Color4{ kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.92f * a }
                                        : Color4{ kParryBlue.r, kParryBlue.g, kParryBlue.b, 0.42f * a };
        if (r.isSolid) {
            WinPlatform::DrawQuad(sx, sy, w, h, { 0.18f, 0.06f, 0.09f, 0.78f * a });
            const int bars = std::max(2, (int)(h / 14.0f));
            for (int k = 0; k < bars; ++k) {
                float by = sy + 6.0f + (h - 12.0f) * ((bars > 1) ? ((float)k / (float)(bars - 1)) : 0.5f);
                float flick = 0.82f + 0.18f * std::sin(globalTime * 16.0f + (float)k);
                WinPlatform::DrawQuad(sx + 1.5f, by - 1.5f, std::max(2.0f, w - 3.0f), 3.0f, { barCol.r, barCol.g, barCol.b, flick * a });
            }
            WinPlatform::DrawQuad(sx - 2.0f, sy, w + 4.0f, 4.5f, { 0.10f, 0.14f, 0.18f, 0.98f * a });
            WinPlatform::DrawQuad(sx - 2.0f, sy + h - 4.5f, w + 4.0f, 4.5f, { 0.10f, 0.14f, 0.18f, 0.98f * a });
        } else {
            DrawWireBox(sx + 1.0f, sy + 1.0f, w - 2.0f, h - 2.0f, { barCol.r, barCol.g, barCol.b, 0.34f * a });
            WinPlatform::DrawQuad(sx - 1.5f, sy, w + 3.0f, 3.0f, { 0.10f, 0.14f, 0.18f, 0.78f * a });
            WinPlatform::DrawQuad(sx - 1.5f, sy + h - 3.0f, w + 3.0f, 3.0f, { 0.10f, 0.14f, 0.18f, 0.78f * a });
        }
        return;
    }
    if (r.typeId == 908) {
        // Triggered Rising Elevator
        WinPlatform::DrawGradientQuad(sx, sy, w, h, { 0.18f, 0.26f, 0.34f, 0.98f * a }, { 0.08f, 0.12f, 0.16f, 0.98f * a });
        WinPlatform::DrawQuad(sx, sy, w, 2.6f, { 0.14f, 0.96f, 1.0f, 0.96f * a });
        WinPlatform::DrawQuad(sx + 6.0f, sy + h * 0.48f, std::max(4.0f, w - 12.0f), 1.6f, { 0.14f, 0.96f, 1.0f, 0.55f * a });
        for (int k = -1; k <= 1; ++k) {
            float ax = cx + (float)k * (w * 0.26f);
            float ay = cy + 0.5f;
            WinPlatform::DrawRotatedQuad(ax - 3.0f, ay, 7.0f, 1.4f, -35.0f, { 0.14f, 0.98f, 1.0f, r.mechOn ? 0.96f : 0.55f });
            WinPlatform::DrawRotatedQuad(ax + 3.0f, ay, 7.0f, 1.4f,  35.0f, { 0.14f, 0.98f, 1.0f, r.mechOn ? 0.96f : 0.55f });
        }
        if (r.mechOn) {
            const float fl = 9.0f + 5.0f * std::sin(globalTime * 42.0f);
            WinPlatform::DrawTriangle(sx + 10.0f, sy + h, sx + 28.0f, sy + h, sx + 19.0f, sy + h + fl, { 0.14f, 0.96f, 1.0f, 0.85f * a });
            WinPlatform::DrawTriangle(sx + w - 28.0f, sy + h, sx + w - 10.0f, sy + h, sx + w - 19.0f, sy + h + fl, { 0.14f, 0.96f, 1.0f, 0.85f * a });
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.1f, 0.96f, 1.0f, 0.6f });
        return;
    }
    if (r.typeId == 909) {
        // Advancing Laser Purge Wall
        const float pulse = 0.78f + 0.22f * std::sin(globalTime * 28.0f);
        WinPlatform::DrawGradientQuadH(sx - 20.0f, sy, w + 38.0f, h,
                                       { 1.0f, 0.08f, 0.24f, 0.0f }, { 1.0f, 0.10f, 0.28f, 0.45f * pulse * a });
        WinPlatform::DrawQuad(sx, sy, w, h, { 0.94f, 0.08f, 0.22f, 0.86f * pulse * a });
        WinPlatform::DrawQuad(sx + w * 0.28f, sy, w * 0.44f, h, { 1.0f, 0.92f, 0.86f, 0.98f * a });
        for (float ry = sy + std::fmod(globalTime * 80.0f, 36.0f); ry < sy + h; ry += 36.0f) {
            WinPlatform::DrawQuad(sx - 4.0f, ry, w + 10.0f, 4.0f, { 1.0f, 0.56f, 0.64f, 0.76f * a });
        }
        WinPlatform::DrawQuad(sx - 4.0f, sy, w + 8.0f, 12.0f, { 0.12f, 0.08f, 0.12f, 0.98f * a });
        WinPlatform::DrawQuad(sx - 4.0f, sy + h - 12.0f, w + 8.0f, 12.0f, { 0.12f, 0.08f, 0.12f, 0.98f * a });
        return;
    }
    if (r.typeId == 913) {
        // Periodic Flame Vent
        const bool telegraph = (r.mechTimer >= 0.42f && r.mechTimer < 0.55f);
        WinPlatform::DrawQuad(sx - 2.0f, sy + h - 8.0f, w + 4.0f, 8.0f, { 0.14f, 0.16f, 0.18f, 0.98f * a });
        WinPlatform::DrawQuad(sx + 2.0f, sy + h - 6.0f, std::max(4.0f, w - 4.0f), 2.5f,
                              r.mechOn ? Color4{ 1.0f, 0.72f, 0.22f, 1.0f * a }
                                       : (telegraph ? Color4{ 1.0f, 0.34f, 0.12f, 0.95f * a }
                                                    : Color4{ 0.36f, 0.20f, 0.20f, 0.85f * a }));
        if (r.mechOn) {
            const float fWave = 0.90f + 0.16f * std::sin(globalTime * 36.0f + (float)r.uid);
            const float fh = h * fWave;
            DrawInkSoftHalo(cx, sy + h - fh * 0.45f, w * 1.1f, { 1.0f, 0.30f, 0.10f, 0.34f * a }, { 1.0f, 0.12f, 0.08f, 0.0f }, 12);
            WinPlatform::DrawTriangle(sx, sy + h - 6.0f, sx + w, sy + h - 6.0f, cx, sy + h - fh,
                                      { 1.0f, 0.26f, 0.10f, 0.94f * a });
            WinPlatform::DrawTriangle(sx + w * 0.20f, sy + h - 6.0f, sx + w * 0.80f, sy + h - 6.0f, cx, sy + h - fh * 0.72f,
                                      { 1.0f, 0.86f, 0.32f, 0.98f * a });
        } else if (telegraph) {
            const float blink = 0.5f + 0.5f * std::sin(globalTime * 38.0f);
            WinPlatform::DrawTriangle(sx + 4.0f, sy + h - 6.0f, sx + w - 4.0f, sy + h - 6.0f, cx, sy + h - 18.0f,
                                      { 1.0f, 0.42f, 0.14f, 0.72f * blink * a });
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.35f, 0.12f, 0.6f });
        return;
    }
    if (r.mech == MechType::Conveyor) {
        // Cyber-Ink Moving Conveyor Track (tid=116)
        const float dir = (r.flipX ? -1.0f : (r.param1 < -0.1f ? -1.0f : 1.0f));
        const Color4 stripeCol = (dir > 0.0f) ? Color4{ 0.14f, 0.96f, 1.0f, 0.90f * a }
                                              : Color4{ 1.0f, 0.38f, 0.64f, 0.90f * a };
        WinPlatform::DrawGradientQuad(sx, sy, w, h, { 0.18f, 0.22f, 0.26f, 0.98f * a }, { 0.09f, 0.11f, 0.14f, 0.98f * a });
        WinPlatform::DrawQuad(sx, sy, w, 2.0f, stripeCol);
        WinPlatform::DrawQuad(sx, sy + h - 2.0f, w, 2.0f, { 0.06f, 0.08f, 0.10f, 0.98f * a });
        const float scroll = std::fmod(globalTime * 68.0f * dir, 18.0f);
        for (float px = sx + 8.0f + scroll; px < sx + w - 8.0f; px += 18.0f) {
            if (px < sx + 4.0f) continue;
            WinPlatform::DrawRotatedQuad(px, cy - 2.5f, 6.5f, 1.5f, dir * 32.0f, stripeCol);
            WinPlatform::DrawRotatedQuad(px, cy + 2.5f, 6.5f, 1.5f, dir * -32.0f, stripeCol);
        }
        DrawInkCircleApprox(sx + 6.0f, cy, 4.2f, stripeCol);
        DrawInkCircleApprox(sx + w - 6.0f, cy, 4.2f, stripeCol);
        return;
    }

    // 5. Rectangular Spikes & Hazards -> Razor Calligraphy Cinnabar-Tipped Ink Thorns (triangles)
    if (r.kind == RectKind::Hazard) {
        const Color4 rootCol{ 0.075f, 0.082f, 0.080f, 0.96f * a };
        const Color4 tipCol{ 0.95f, 0.16f, 0.11f, 0.99f * a };
        const Color4 glowCol{ 0.90f, 0.18f, 0.12f, 0.24f * a };
        const bool horiz = (w >= h);
        if (horiz) {
            const bool down = r.flipY;
            const int cnt = std::max(1, (int)std::round(w / 11.0f));
            const float step = w / (float)cnt;
            const float baseLen = std::max(8.0f, h * 0.94f);
            const float baseY = down ? sy : (sy + h);
            const float dirY = down ? 1.0f : -1.0f;
            WinPlatform::DrawQuad(sx, down ? (sy + h - 3.0f) : sy, w, 3.0f, glowCol);
            WinPlatform::DrawQuad(sx, down ? sy : (sy + h - 2.6f), w, 2.6f, rootCol);
            for (int k = 0; k < cnt; ++k) {
                float lx = sx + (float)k * step;
                float rx = lx + step;
                float midX = lx + step * 0.5f;
                float lean = ((k & 1) ? 1.6f : -1.6f);
                float apexX = midX + lean;
                float apexY = baseY + dirY * baseLen;
                float b0x = lx + step * 0.08f;
                float b1x = rx - step * 0.08f;
                WinPlatform::DrawTriangle(b0x, baseY, b1x, baseY, apexX, apexY, rootCol);
                float t0x = b0x + (apexX - b0x) * 0.52f;
                float t1x = b1x + (apexX - b1x) * 0.52f;
                float tY  = baseY + dirY * baseLen * 0.52f;
                WinPlatform::DrawTriangle(t0x, tY, t1x, tY, apexX, apexY, tipCol);
            }
        } else {
            const bool right = r.flipX;
            const int cnt = std::max(1, (int)std::round(h / 11.0f));
            const float step = h / (float)cnt;
            const float baseLen = std::max(8.0f, w * 0.94f);
            const float baseX = right ? sx : (sx + w);
            const float dirX = right ? 1.0f : -1.0f;
            WinPlatform::DrawQuad(right ? (sx + w - 3.0f) : sx, sy, 3.0f, h, glowCol);
            WinPlatform::DrawQuad(right ? sx : (sx + w - 2.6f), sy, 2.6f, h, rootCol);
            for (int k = 0; k < cnt; ++k) {
                float ty = sy + (float)k * step;
                float by = ty + step;
                float midY = ty + step * 0.5f;
                float lean = ((k & 1) ? 1.6f : -1.6f);
                float apexX = baseX + dirX * baseLen;
                float apexY = midY + lean;
                float b0y = ty + step * 0.08f;
                float b1y = by - step * 0.08f;
                WinPlatform::DrawTriangle(baseX, b0y, baseX, b1y, apexX, apexY, rootCol);
                float t0y = b0y + (apexY - b0y) * 0.52f;
                float t1y = b1y + (apexY - b1y) * 0.52f;
                float tX  = baseX + dirX * baseLen * 0.52f;
                WinPlatform::DrawTriangle(tX, t0y, tX, t1y, apexX, apexY, tipCol);
            }
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.2f, 0.2f, 0.6f });
        return;
    }

    // 6. Interactive Decor-kind Mechanics (Sky-Lanterns, Bubbles, Portals, Cannons, UFO) BEFORE Decor cull!
    if (r.kind == RectKind::Portal || r.mech == MechType::ShrinkPortal || r.mech == MechType::GrowPortal) {
        Color4 ringCol = (r.mech == MechType::ShrinkPortal || r.typeId == 652) ? Color4{ 0.86f, 0.20f, 0.22f, 0.90f * a }
                       : (r.mech == MechType::GrowPortal || r.typeId == 653)   ? Color4{ 0.26f, 0.66f, 0.52f, 0.90f * a }
                                                                               : Color4{ 0.24f, 0.54f, 0.62f, 0.90f * a };
        WinPlatform::DrawRotatedQuad(cx, cy, std::min(w, h) * 0.92f, std::min(w, h) * 0.92f, globalTime * 68.0f, ringCol);
        DrawInkCircleApprox(cx, cy, std::min(w, h) * 0.68f, { 0.96f, 0.94f, 0.88f, 0.84f * a });
        WinPlatform::DrawRotatedQuad(cx, cy, std::min(w, h) * 0.42f, std::min(w, h) * 0.42f, -globalTime * 95.0f, ringCol);
        return;
    }
    if (r.mech == MechType::Balloon) {
        // Unified Safe Aerial Jade-Gold Sky-Lantern (安全翠玉灯笼 — matches Safe Dash-Reset/Bounce green-gold grammar!)
        float bob = std::sin(globalTime * 3.1f + (float)r.uid) * 2.8f;
        float sway = std::sin(globalTime * 4.2f + (float)r.uid) * 2.2f;
        float ly = cy + bob;
        float lw = std::max(20.0f, w * 0.76f);
        float lh = std::max(22.0f, h * 0.56f);
        const Color4 capDark{ 0.06f, 0.12f, 0.10f, 0.98f * a };
        DrawInkSoftHalo(cx, ly, lw * 1.12f, { kSafeJade.r, kSafeJade.g, kSafeJade.b, 0.34f * a }, { kSafeJade.r, kSafeJade.g, kSafeJade.b, 0.0f }, 14);
        // Hanging jade-gold silk tassel
        WinPlatform::DrawPolyQuad(cx - 1.6f, ly + lh * 0.50f, { kSafeJade.r, kSafeJade.g, kSafeJade.b, 0.96f * a },
                                  cx + 1.6f, ly + lh * 0.50f, { kSafeJade.r, kSafeJade.g, kSafeJade.b, 0.96f * a },
                                  cx + 2.4f + sway, ly + lh * 0.50f + 12.0f, { kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.90f * a },
                                  cx - 2.4f + sway, ly + lh * 0.50f + 12.0f, { kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.90f * a });
        // Crisp dark outline + luminous jade paper body + warm golden inner flame + lacquer caps
        WinPlatform::DrawQuad(cx - lw * 0.5f - 1.4f, ly - lh * 0.5f - 1.4f, lw + 2.8f, lh + 2.8f, capDark);
        WinPlatform::DrawGradientQuad(cx - lw * 0.5f, ly - lh * 0.5f, lw, lh,
                                      { 0.22f, 0.96f, 0.48f, 0.98f * a }, { 0.08f, 0.64f, 0.36f, 0.98f * a });
        DrawInkCircleApprox(cx, ly, lw * 0.58f, { kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.92f * a });
        DrawInkCircleApprox(cx, ly, lw * 0.26f, { 1.00f, 0.98f, 0.86f, 0.96f * a });
        WinPlatform::DrawQuad(cx - lw * 0.22f, ly - lh * 0.5f, 1.2f, lh, { 0.06f, 0.22f, 0.14f, 0.55f * a });
        WinPlatform::DrawQuad(cx + lw * 0.22f - 1.2f, ly - lh * 0.5f, 1.2f, lh, { 0.06f, 0.22f, 0.14f, 0.55f * a });
        WinPlatform::DrawQuad(cx - lw * 0.40f, ly - lh * 0.5f - 3.4f, lw * 0.80f, 3.8f, capDark);
        WinPlatform::DrawQuad(cx - lw * 0.32f, ly - lh * 0.5f - 2.4f, lw * 0.64f, 1.3f, { kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.92f * a });
        WinPlatform::DrawQuad(cx - lw * 0.36f, ly + lh * 0.5f - 0.4f, lw * 0.72f, 3.4f, capDark);
        return;
    }
    if (r.mech == MechType::Bubble) {
        DrawInkCircleApprox(cx, cy, std::min(w, h) * 0.92f, { 0.46f, 0.72f, 0.70f, 0.66f * a });
        DrawInkCircleApprox(cx - 2.0f, cy - 3.0f, std::min(w, h) * 0.34f, { 0.98f, 0.96f, 0.90f, 0.62f * a });
        return;
    }
    if (r.mech == MechType::Water || r.mech == MechType::Sand) {
        if (r.mech == MechType::Water) {
            const float ph = h + extraH;
            WinPlatform::DrawGradientQuad(sx, sy, w, ph,
                                          { 0.22f, 0.52f, 0.50f, 0.56f * a },
                                          { 0.09f, 0.24f, 0.27f, 0.80f * a });
            const int waves = std::max(4, (int)(w / 24.0f));
            const float wStep = w / (float)waves;
            for (int k = 0; k < waves; ++k) {
                float wx0 = sx + (float)k * wStep;
                float crest = std::sin(globalTime * 2.8f + (float)k * 1.1f) * 2.0f;
                WinPlatform::DrawQuad(wx0 + 1.0f, sy - 0.5f + crest, wStep - 2.0f, 2.2f,
                                      { 0.94f, 0.96f, 0.90f, 0.62f * a });
                float shimmerX = wx0 + std::fmod(globalTime * 14.0f + (float)k * 19.0f, wStep);
                WinPlatform::DrawQuad(shimmerX - 4.0f, sy + 12.0f + (float)(k % 3) * 14.0f,
                                      10.0f, 1.4f, { 0.82f, 0.92f, 0.88f, 0.28f * a });
            }
            const int leafCnt = std::max(2, (int)(w / 62.0f));
            for (int k = 0; k < leafCnt; ++k) {
                float lx = sx + 22.0f + (w - 44.0f) * (leafCnt > 1 ? ((float)k / (float)(leafCnt - 1)) : 0.5f);
                float bob = std::sin(globalTime * 2.1f + (float)k * 1.9f) * 1.4f;
                WinPlatform::DrawQuad(lx - 11.0f, sy + bob - 1.5f, 22.0f, 4.0f, { 0.14f, 0.36f, 0.28f, 0.92f * a });
                WinPlatform::DrawQuad(lx - 8.0f, sy + bob - 2.5f, 16.0f, 2.0f, { 0.24f, 0.52f, 0.38f, 0.86f * a });
                if ((k % 2) == 0) {
                    WinPlatform::DrawTriangle(lx - 3.5f, sy + bob - 2.0f, lx + 3.5f, sy + bob - 2.0f, lx, sy + bob - 8.5f,
                                              { 0.98f, 0.68f, 0.74f, 0.92f * a });
                    WinPlatform::DrawTriangle(lx - 5.0f, sy + bob - 2.0f, lx - 1.0f, sy + bob - 2.0f, lx - 4.0f, sy + bob - 6.5f,
                                              { 0.96f, 0.46f, 0.56f, 0.88f * a });
                    WinPlatform::DrawTriangle(lx + 1.0f, sy + bob - 2.0f, lx + 5.0f, sy + bob - 2.0f, lx + 4.0f, sy + bob - 6.5f,
                                              { 0.96f, 0.46f, 0.56f, 0.88f * a });
                }
            }
        } else {
            WinPlatform::DrawQuad(sx, sy, w, h + extraH, { 0.78f, 0.68f, 0.50f, 0.62f * a });
            WinPlatform::DrawQuad(sx, sy, w, 2.0f, { 0.95f, 0.94f, 0.88f, 0.68f * a });
        }
        return;
    }
    if (r.mech == MechType::HeroCannon || r.mech == MechType::Ufo) {
        DrawInkCircleApprox(cx, cy, std::min(w, h) * 0.95f, { 0.22f, 0.36f, 0.34f, 0.94f * a });
        DrawInkCircleApprox(cx, cy, std::min(w, h) * 0.50f, { 0.94f, 0.76f, 0.34f, 0.90f * a });
        return;
    }

    // 7. Decor elements (stone lanterns & soft courtyard wash; swallows & bamboo draw post-Sobel; raw grass skipped)
    if (r.kind == RectKind::Decor) {
        if (r.mech == MechType::Bird ||
            r.typeId == 316 || r.typeId == 317 || r.typeId == 318 || r.typeId == 319 ||
            r.typeId == 312 || r.typeId == 313 || r.typeId == 315) {
            return;
        }
        if (r.typeId == 185 || r.typeId == 70 || r.typeId == 74) {
            if (r.typeId == 185 && m_lanternTex != 0) {
                // Hand-painted sculpted Stone Lantern + additive fire halo render cleanly inside HDR pass (DrawPostAtmosphere)
                return;
            }
            // Refined Traditional Ink Stone-Lantern (石灯笼: upturned eaves, shoji mullion, flickering teardrop flame & warm halo)
            const float postW = std::max(3.8f, std::min(7.2f, w * 0.22f));
            const float topY = sy + std::min(22.0f, h * 0.26f);
            const float flick = 0.84f + 0.12f * std::sin(globalTime * 6.4f + (float)r.uid)
                              + 0.06f * std::sin(globalTime * 15.2f + (float)r.uid * 2.1f);
            const float flameSway = std::sin(globalTime * 7.5f + (float)r.uid) * 0.7f;
            const Color4 stoneDark{ 0.12f, 0.14f, 0.16f, 0.94f * a };
            const Color4 stoneMid{ 0.30f, 0.34f, 0.36f, 0.90f * a };
            const Color4 stoneRim{ 0.54f, 0.58f, 0.60f, 0.52f * a };

            // Warm soft lantern atmospheric glow halo
            DrawInkSoftHalo(cx, topY + 0.6f, 24.0f * flick,
                            { 1.00f, 0.64f, 0.24f, 0.30f * flick * a }, { 1.00f, 0.40f, 0.12f, 0.0f }, 14);
            // Stepped plinth & shaded stone column
            WinPlatform::DrawGradientQuadH(cx - postW * 0.5f, topY + 8.0f, postW, std::max(6.0f, h - (topY - sy) - 10.0f), stoneMid, stoneDark);
            WinPlatform::DrawQuad(cx - postW * 1.55f, sy + h - 4.2f, postW * 3.1f, 4.2f, stoneDark);
            WinPlatform::DrawQuad(cx - postW * 1.25f, sy + h - 6.0f, postW * 2.5f, 2.0f, stoneMid);
            // Firebox pedestal & carved casing
            WinPlatform::DrawQuad(cx - 9.0f, topY + 6.0f, 18.0f, 3.2f, stoneDark);
            WinPlatform::DrawQuad(cx - 8.2f, topY + 6.0f, 16.4f, 1.0f, stoneRim);
            WinPlatform::DrawQuad(cx - 6.0f, topY - 4.5f, 12.0f, 10.5f, stoneDark);
            // Warm parchment window + flickering animated teardrop candle flame + wooden mullion bars
            WinPlatform::DrawGradientQuad(cx - 4.0f, topY - 2.8f, 8.0f, 7.2f,
                                          { 1.00f, 0.66f, 0.24f, 0.92f * flick * a }, { 0.94f, 0.34f, 0.12f, 0.92f * flick * a });
            WinPlatform::DrawTriangle(cx - 2.1f, topY + 3.2f, cx + 2.1f, topY + 3.2f,
                                      cx + flameSway, topY - 2.2f - 0.8f * flick, { 1.00f, 0.96f, 0.72f, 0.98f * a });
            WinPlatform::DrawQuad(cx - 0.45f, topY - 2.8f, 0.9f, 7.2f, { 0.14f, 0.12f, 0.10f, 0.52f * a });
            WinPlatform::DrawQuad(cx - 4.0f, topY + 0.5f, 8.0f, 0.85f, { 0.14f, 0.12f, 0.10f, 0.48f * a });
            // Pagoda cap with upturned eaves & lotus finial
            WinPlatform::DrawQuad(cx - 11.5f, topY - 7.5f, 23.0f, 3.4f, stoneDark);
            WinPlatform::DrawTriangle(cx - 11.5f, topY - 7.5f, cx - 15.2f, topY - 9.6f, cx - 10.2f, topY - 4.2f, stoneDark);
            WinPlatform::DrawTriangle(cx + 11.5f, topY - 7.5f, cx + 15.2f, topY - 9.6f, cx + 10.2f, topY - 4.2f, stoneDark);
            WinPlatform::DrawQuad(cx - 7.5f, topY - 10.5f, 15.0f, 3.2f, stoneMid);
            WinPlatform::DrawQuad(cx - 6.8f, topY - 10.5f, 13.6f, 1.0f, stoneRim);
            DrawInkCircleApprox(cx, topY - 12.2f, 3.6f, stoneDark);
            // Tiny rising warm ember motes
            const float eu = std::fmod(globalTime * 0.95f + (float)(r.uid % 7) * 0.17f, 1.0f);
            WinPlatform::DrawQuad(cx + std::sin(globalTime * 5.0f + (float)r.uid) * 2.5f,
                                  topY - 11.0f - eu * 12.0f, 1.3f, 1.3f,
                                  { 1.00f, 0.84f, 0.42f, (1.0f - eu) * 0.72f * a });
            return;
        }
        // Omit cartoon signs, barrels, wires, background courtyard squares & industrial decals so scroll stays clean
        return;
    }

    if (r.kind == RectKind::BouncePad) {
        const float lift = 1.5f * std::sin(globalTime * 4.2f + (float)r.uid);
        DrawInkSoftHalo(cx, sy + h * 0.4f, w * 0.65f, { 0.24f, 0.76f, 0.62f, 0.22f * a }, { 0.24f, 0.76f, 0.62f, 0.0f }, 14);
        WinPlatform::DrawQuad(sx + 3.0f, sy + h - 4.0f, std::max(6.0f, w - 6.0f), 4.0f, { 0.14f, 0.16f, 0.15f, 0.94f * a });
        WinPlatform::DrawRotatedQuad(cx, sy + h - 5.5f, w * 0.42f, 2.0f, 18.0f, { 0.18f, 0.50f, 0.42f, 0.80f * a });
        WinPlatform::DrawRotatedQuad(cx, sy + h - 7.0f, w * 0.38f, 2.0f, -18.0f, { 0.18f, 0.50f, 0.42f, 0.80f * a });
        WinPlatform::DrawPolyQuad(sx, sy + h - 5.0f, { 0.20f, 0.58f, 0.48f, 0.96f * a },
                                  cx, sy + 1.5f - lift * 0.4f, { 0.36f, 0.84f, 0.68f, 0.98f * a },
                                  sx + w, sy + h - 5.0f, { 0.20f, 0.58f, 0.48f, 0.96f * a },
                                  cx, sy + 5.5f - lift * 0.4f, { 0.10f, 0.28f, 0.24f, 0.96f * a });
        WinPlatform::DrawQuad(sx - 1.0f, sy + h - 7.0f, 4.5f, 3.6f, { 0.90f, 0.18f, 0.12f, 0.96f * a });
        WinPlatform::DrawQuad(sx + w - 3.5f, sy + h - 7.0f, 4.5f, 3.6f, { 0.90f, 0.18f, 0.12f, 0.96f * a });
        for (int k = 0; k < 2; ++k) {
            float rise = std::fmod(globalTime * 22.0f + (float)k * 9.0f, 16.0f);
            float cyV = sy - 2.0f - rise;
            float ca = (1.0f - rise / 16.0f) * 0.62f * a;
            WinPlatform::DrawRotatedQuad(cx - 3.5f, cyV, 6.0f, 1.3f, -32.0f, { 0.42f, 0.94f, 0.78f, ca });
            WinPlatform::DrawRotatedQuad(cx + 3.5f, cyV, 6.0f, 1.3f, 32.0f, { 0.42f, 0.94f, 0.78f, ca });
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.3f, 1.0f, 0.6f, 0.6f });
        return;
    }
    if (r.mech == MechType::SwitchButton) {
        Color4 padCol = r.buttonPressed ? Color4{ 0.32f, 0.68f, 0.56f, 0.94f * a } : Color4{ 0.88f, 0.18f, 0.12f, 0.94f * a };
        WinPlatform::DrawQuad(sx, sy + (r.buttonPressed ? 4.0f : 0.0f), w, h - (r.buttonPressed ? 4.0f : 0.0f), padCol);
        WinPlatform::DrawQuad(sx, sy + (r.buttonPressed ? 4.0f : 0.0f), w, 2.0f, { 0.08f, 0.09f, 0.08f, 0.90f * a });
        return;
    }

    // Moving platforms, crumble blocks, ice, conveyors, breakable bricks, toggle blocks
    if (r.isSolid || r.kind == RectKind::MovingPlatform || r.kind == RectKind::CrumbleBlock ||
        r.mech == MechType::BreakBrick || r.mech == MechType::ToggleBlock) {
        float effA = (r.mech == MechType::ToggleBlock && !r.mechOn) ? (a * 0.30f) : a;
        Color4 topCol{ 0.56f, 0.74f, 0.68f, effA };
        Color4 botCol{ 0.32f, 0.50f, 0.46f, effA };
        if (r.mech == MechType::IceBlock) {
            topCol = { 0.82f, 0.92f, 0.92f, effA }; botCol = { 0.58f, 0.78f, 0.80f, effA };
        } else if (r.mech == MechType::Conveyor) {
            topCol = { 0.46f, 0.54f, 0.53f, effA }; botCol = { 0.28f, 0.34f, 0.34f, effA };
        } else if (r.kind == RectKind::CrumbleBlock || r.mech == MechType::BreakBrick) {
            topCol = { 0.82f, 0.74f, 0.62f, effA }; botCol = { 0.56f, 0.48f, 0.38f, effA };
        }
        if (r.mech == MechType::BreakBrick) {
            // Withered-Wood / Bamboo Lattice Screen (可击碎枯木屏风) with vermilion dash-through seal dot
            WinPlatform::DrawGradientQuad(sx, sy, w, h, { 0.84f, 0.68f, 0.46f, effA }, { 0.58f, 0.42f, 0.26f, effA });
            const int slats = std::max(2, (int)std::round(w / 6.5f));
            for (int k = 1; k < slats; ++k) {
                float lx = sx + w * ((float)k / (float)slats);
                WinPlatform::DrawQuad(lx - 0.7f, sy + 2.0f, 1.4f, std::max(2.0f, h - 4.0f), { 0.22f, 0.15f, 0.10f, 0.72f * effA });
            }
            for (float ry = sy + 18.0f; ry < sy + h - 8.0f; ry += 18.0f) {
                WinPlatform::DrawQuad(sx + 2.0f, ry, std::max(2.0f, w - 4.0f), 1.6f, { 0.26f, 0.17f, 0.11f, 0.68f * effA });
            }
            float clen = std::min(w, h) * 0.85f;
            WinPlatform::DrawRotatedQuad(cx - 2.0f, cy - 4.0f, clen, 1.5f, 36.0f, { 0.12f, 0.08f, 0.06f, 0.82f * effA });
            WinPlatform::DrawRotatedQuad(cx + 2.0f, cy + 5.0f, clen * 0.78f, 1.3f, -32.0f, { 0.12f, 0.08f, 0.06f, 0.76f * effA });
            WinPlatform::DrawRotatedQuad(cx, cy, 8.2f, 8.2f, 45.0f, { 0.90f, 0.18f, 0.12f, 0.92f * effA });
            WinPlatform::DrawRotatedQuad(cx, cy, 3.4f, 3.4f, 45.0f, { 0.99f, 0.94f, 0.82f, 0.86f * effA });
            DrawWireBox(sx, sy, w, h, { 0.12f, 0.08f, 0.06f, 0.92f * effA });
        } else if (r.kind == RectKind::MovingPlatform && r.mech != MechType::Conveyor) {
            // Lashed Bamboo Raft / Timber Bridge
            WinPlatform::DrawGradientQuad(sx, sy, w, h, { 0.78f, 0.66f, 0.44f, effA }, { 0.46f, 0.36f, 0.24f, effA });
            WinPlatform::DrawQuad(sx, sy + 1.5f, w, 2.2f, { 0.94f, 0.84f, 0.58f, 0.56f * effA });
            const int knots = std::max(2, (int)std::round(w / 18.0f));
            for (int k = 0; k < knots; ++k) {
                float kx = sx + 8.0f + (w - 16.0f) * (knots > 1 ? ((float)k / (float)(knots - 1)) : 0.5f);
                WinPlatform::DrawQuad(kx - 1.6f, sy + 1.0f, 3.2f, std::max(4.0f, h - 2.0f), { 0.14f, 0.11f, 0.09f, 0.86f * effA });
            }
            DrawWireBox(sx, sy, w, h, { 0.08f, 0.09f, 0.085f, 0.90f * effA });
        } else if (r.kind == RectKind::CrumbleBlock) {
            const bool sinking = (r.y1 > r.spawnY1 + 1.0f);
            const float jx = sinking ? (std::sin(globalTime * 48.0f + (float)r.uid) * 1.1f) : 0.0f;
            if (sinking) {
                const float anchorY = r.spawnY1 - camY;
                for (float gy = anchorY + 2.0f; gy < sy - 2.0f; gy += 8.0f) {
                    WinPlatform::DrawQuad(cx - 0.8f, gy, 1.6f, 4.0f, { 0.16f, 0.16f, 0.15f, 0.35f * effA });
                }
            }
            const float bx = sx + jx;
            WinPlatform::DrawGradientQuad(bx, sy, w, h, { 0.74f, 0.69f, 0.60f, effA }, { 0.44f, 0.38f, 0.32f, effA });
            WinPlatform::DrawQuad(bx, sy + 1.0f, w, 3.0f, { 0.24f, 0.50f, 0.40f, 0.72f * effA });
            float clen = std::min(w, h) * 0.85f;
            WinPlatform::DrawRotatedQuad(bx + w * 0.32f, sy + h * 0.46f, clen, 1.3f, 38.0f, { 0.14f, 0.11f, 0.09f, 0.80f * effA });
            WinPlatform::DrawRotatedQuad(bx + w * 0.68f, sy + h * 0.56f, clen * 0.78f, 1.1f, -34.0f, { 0.14f, 0.11f, 0.09f, 0.74f * effA });
            for (int k = 0; k < 3; ++k) {
                float rx = bx + 10.0f + (w - 20.0f) * ((float)k * 0.5f);
                float rLen = 7.0f + (float)((r.uid + k * 5) % 9);
                WinPlatform::DrawTriangle(rx - 1.0f, sy + h, rx + 1.0f, sy + h, rx + std::sin(globalTime * 2.5f + k) * 1.5f, sy + h + rLen,
                                          { 0.14f, 0.20f, 0.16f, 0.72f * effA });
            }
            DrawWireBox(bx, sy, w, h, { 0.09f, 0.09f, 0.085f, 0.90f * effA });
        } else if (r.mech == MechType::IceBlock) {
            WinPlatform::DrawGradientQuad(sx, sy, w, h, { 0.84f, 0.96f, 0.96f, effA }, { 0.48f, 0.74f, 0.78f, effA });
            WinPlatform::DrawQuad(sx + 1.0f, sy + 1.0f, std::max(2.0f, w - 2.0f), 2.5f, { 0.98f, 1.0f, 1.0f, 0.76f * effA });
            for (float gx = sx + 8.0f; gx < sx + w - 8.0f; gx += 22.0f) {
                WinPlatform::DrawPolyQuad(gx, sy + 2.0f, { 0.96f, 1.0f, 1.0f, 0.36f * effA },
                                          gx + 7.0f, sy + 2.0f, { 0.96f, 1.0f, 1.0f, 0.36f * effA },
                                          gx + 1.0f, sy + h - 2.0f, { 0.88f, 0.98f, 1.0f, 0.08f * effA },
                                          gx - 6.0f, sy + h - 2.0f, { 0.88f, 0.98f, 1.0f, 0.08f * effA });
            }
            const int icCnt = std::max(2, (int)(w / 14.0f));
            const float icStep = w / (float)icCnt;
            for (int k = 0; k < icCnt; ++k) {
                float ix = sx + ((float)k + 0.5f) * icStep;
                float icH = 6.0f + (float)((r.uid + k * 7) % 8);
                WinPlatform::DrawTriangle(ix - 2.8f, sy + h, { 0.72f, 0.90f, 0.94f, 0.88f * effA },
                                          ix + 2.8f, sy + h, { 0.56f, 0.80f, 0.86f, 0.88f * effA },
                                          ix, sy + h + icH, { 0.96f, 1.0f, 1.0f, 0.92f * effA });
            }
            DrawWireBox(sx, sy, w, h, { 0.14f, 0.28f, 0.32f, 0.88f * effA });
        } else {
            WinPlatform::DrawGradientQuad(sx, sy, w, h, topCol, botCol);
            if (r.mech == MechType::Conveyor) {
                const float dir = (r.flipX || r.param1 < -0.1f) ? -1.0f : 1.0f;
                float offset = std::fmod(dir * 38.0f * globalTime, 18.0f);
                if (offset < 0.0f) offset += 18.0f;
                float stroke = std::min(6.0f, std::max(3.0f, h * 0.34f));
                for (float dx = offset; dx < w - 3.0f; dx += 18.0f) {
                    if (dx < 3.0f) continue;
                    WinPlatform::DrawRotatedQuad(sx + dx, cy - stroke * 0.28f, stroke, 1.3f, dir * 45.0f, { 0.08f, 0.10f, 0.10f, 0.82f * effA });
                    WinPlatform::DrawRotatedQuad(sx + dx, cy + stroke * 0.28f, stroke, 1.3f, -dir * 45.0f, { 0.08f, 0.10f, 0.10f, 0.82f * effA });
                }
            }
            DrawWireBox(sx, sy, w, h, { 0.08f, 0.09f, 0.085f, 0.88f * effA });
        }
    }

    if (debugOverlay) {
        Color4 box = r.isSolid ? Color4{ 0.2f, 1.0f, 0.4f, 0.45f } : Color4{ 0.4f, 0.6f, 1.0f, 0.25f };
        DrawWireBox(sx, sy, w, h, box);
    }
}


void InkEngineRenderer::DrawInkParkourEntity(const GameRect& r, float sx, float sy, float w, float h,
                                             float cx, float cy, float rawCamX, float rawCamY,
                                             float globalTime, float a, bool debugOverlay) const {
    auto drawTrackRail = [&](const Color4& railCol, const Color4& capCol) {
        if (std::fabs(r.orbitSpeed) > 0.001f && std::fabs(r.orbitRadius) > 0.5f) {
            const float ocx = r.baseX1 + w * 0.5f - rawCamX;
            const float ocy = r.baseY1 + h * 0.5f - rawCamY;
            const float rad = std::fabs(r.orbitRadius);
            const int segs = std::max(16, std::min(36, (int)std::round(rad * 0.42f)));
            constexpr float kTwoPi = 6.2831853f;
            const float step = kTwoPi / (float)segs;
            const float dashArc = step * 0.54f;
            for (int k = 0; k < segs; ++k) {
                const float a0 = (float)k * step;
                const float a1 = a0 + dashArc;
                const float px0 = ocx + std::sin(a0) * rad;
                const float py0 = ocy + std::cos(a0) * rad;
                const float px1 = ocx + std::sin(a1) * rad;
                const float py1 = ocy + std::cos(a1) * rad;
                const float sdx = px1 - px0;
                const float sdy = py1 - py0;
                const float slen = std::hypot(sdx, sdy);
                if (slen > 0.5f) {
                    WinPlatform::DrawRotatedQuad((px0 + px1) * 0.5f, (py0 + py1) * 0.5f,
                                                 slen, 2.0f, std::atan2(sdy, sdx) * kInkRadToDeg, railCol);
                }
            }
            const float rdx = cx - ocx;
            const float rdy = cy - ocy;
            const float rlen = std::hypot(rdx, rdy);
            if (rlen > 1.0f) {
                WinPlatform::DrawRotatedQuad((ocx + cx) * 0.5f, (ocy + cy) * 0.5f,
                                             rlen, 1.2f, std::atan2(rdy, rdx) * kInkRadToDeg,
                                             { railCol.r, railCol.g, railCol.b, railCol.a * 0.55f });
            }
            DrawInkCircleApprox(ocx, ocy, 8.5f, { 0.08f, 0.12f, 0.16f, 0.94f * a });
            DrawInkCircleApprox(ocx, ocy, 4.4f, capCol);
        }
        const int effDirX = r.resetOnLoopX ? (r.moveDirX == 0 ? 1 : r.moveDirX) : -(r.moveDirX == 0 ? 1 : r.moveDirX);
        const int effDirY = r.resetOnLoopY ? (r.moveDirY == 0 ? 1 : r.moveDirY) : -(r.moveDirY == 0 ? 1 : r.moveDirY);
        const bool hasX = (r.moveDurationX > 0.01f && std::fabs(r.moveVelX) > 0.1f);
        const bool hasY = (r.moveDurationY > 0.01f && std::fabs(r.moveVelY) > 0.1f);
        if (!hasX && !hasY) return;
        const float x0 = r.spawnX1 + w * 0.5f - rawCamX;
        const float y0 = r.spawnY1 + h * 0.5f - rawCamY;
        const float x1 = hasX ? (x0 + (float)effDirX * r.moveVelX * r.moveDurationX) : x0;
        const float y1 = hasY ? (y0 + (float)effDirY * r.moveVelY * r.moveDurationY) : y0;
        if (hasX && !hasY) {
            const float lx = std::min(x0, x1);
            WinPlatform::DrawQuad(lx, y0 - 1.2f, std::fabs(x1 - x0), 2.4f, railCol);
            WinPlatform::DrawQuad(x0 - 2.0f, y0 - 5.0f, 4.0f, 10.0f, capCol);
            WinPlatform::DrawQuad(x1 - 2.0f, y0 - 5.0f, 4.0f, 10.0f, capCol);
        } else if (hasY && !hasX) {
            const float ty = std::min(y0, y1);
            WinPlatform::DrawQuad(x0 - 1.2f, ty, 2.4f, std::fabs(y1 - y0), railCol);
            WinPlatform::DrawQuad(x0 - 5.0f, y0 - 2.0f, 10.0f, 4.0f, capCol);
            WinPlatform::DrawQuad(x0 - 5.0f, y1 - 2.0f, 10.0f, 4.0f, capCol);
        } else {
            const float dx = x1 - x0, dy = y1 - y0;
            const float len = std::hypot(dx, dy);
            if (len > 0.5f) {
                WinPlatform::DrawRotatedQuad((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, len, 2.4f,
                                             std::atan2(dy, dx) * kInkRadToDeg, railCol);
            }
            WinPlatform::DrawQuad(x0 - 3.0f, y0 - 3.0f, 6.0f, 6.0f, capCol);
            WinPlatform::DrawQuad(x1 - 3.0f, y1 - 3.0f, 6.0f, 6.0f, capCol);
        }
    };
    auto drawDashedBox = [&](float bx, float by, float bw, float bh, const Color4& col) {
        const float step = 8.0f;
        for (float x = bx; x < bx + bw; x += step) {
            float seg = std::min(4.0f, bx + bw - x);
            WinPlatform::DrawQuad(x, by, seg, 1.3f, col);
            WinPlatform::DrawQuad(x, by + bh - 1.3f, seg, 1.3f, col);
        }
        for (float y = by; y < by + bh; y += step) {
            float seg = std::min(4.0f, by + bh - y);
            WinPlatform::DrawQuad(bx, y, 1.3f, seg, col);
            WinPlatform::DrawQuad(bx + bw - 1.3f, y, 1.3f, seg, col);
        }
    };

    if (r.typeId == InkTid::kPogoSaw) {
        drawTrackRail({ 0.16f, 0.42f, 0.48f, 0.62f * a }, { 0.22f, 0.90f, 1.0f, 0.72f * a });
        if (m_pogoSawTex != 0) {
            // Hand-painted forged steel-cyan Pogo Sawblade renders cleanly in HDR pass (DrawPostAtmosphere)
            if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.1f, 0.98f, 1.0f, 0.7f });
            return;
        }
        const float rad = std::max(10.0f, r.hazardRadius);
        const float spinRate = (std::fabs(r.param1) > 1.0f) ? r.param1 : 220.0f;
        const float spin = globalTime * spinRate;
        DrawInkSoftHalo(cx, cy, rad * 1.48f, { 0.10f, 0.96f, 1.0f, 0.28f * a }, { 0.10f, 0.96f, 1.0f, 0.0f }, 16);
        const Color4 teethCol{ 0.82f, 0.96f, 1.0f, 0.98f * a };
        const Color4 rimCol{ 0.10f, 0.98f, 1.0f, 0.96f * a };
        for (int b = 0; b < 8; ++b) {
            const float angRad = (spin + (float)b * 45.0f) * kInkDegToRad;
            const float fx = std::cos(angRad), fy = std::sin(angRad);
            const float tx = -fy, ty = fx;
            const float b0x = cx + fx * (rad * 0.56f) - tx * (rad * 0.22f);
            const float b0y = cy + fy * (rad * 0.56f) - ty * (rad * 0.22f);
            const float b1x = cx + fx * (rad * 0.56f) + tx * (rad * 0.14f);
            const float b1y = cy + fy * (rad * 0.56f) + ty * (rad * 0.14f);
            const float apx = cx + fx * (rad * 1.18f) + tx * (rad * 0.22f);
            const float apy = cy + fy * (rad * 1.18f) + ty * (rad * 0.22f);
            WinPlatform::DrawTriangle(b0x, b0y, b1x, b1y, apx, apy, teethCol);
        }
        DrawInkCircleApprox(cx, cy, rad * 1.08f, rimCol);
        DrawInkCircleApprox(cx, cy, rad * 0.84f, { 0.11f, 0.15f, 0.20f, 0.98f * a });
        DrawInkCircleApprox(cx, cy, rad * 0.52f, { 0.96f, 0.16f, 0.12f, 0.99f * a });
        DrawInkCircleApprox(cx, cy, rad * 0.22f, { 1.0f, 0.68f, 0.28f, 0.98f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.1f, 0.98f, 1.0f, 0.7f });
        return;
    }

    if (r.typeId == InkTid::kArmoredPogoDrone) {
        drawTrackRail({ 0.16f, 0.36f, 0.42f, 0.46f * a }, { 0.20f, 0.86f, 0.96f, 0.58f * a });
        if (m_droneTex != 0) {
            if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.12f, 0.98f, 1.0f, 0.7f });
            return;
        }
        const float hitT = (r.mechTimer > 0.0f) ? std::min(1.0f, r.mechTimer / 0.18f) : 0.0f;
        const float dy = sy + hitT * 3.0f;
        const bool hitFlash = (hitT > 0.01f);
        const float flick = 0.78f + 0.22f * std::sin(globalTime * 34.0f + (float)r.uid);
        // Underside lethal crimson thruster plasma & 3 downward fang flames
        DrawInkSoftHalo(cx, dy + h + 2.0f, w * 0.46f, { 1.0f, 0.16f, 0.24f, 0.38f * flick * a },
                        { 1.0f, 0.08f, 0.14f, 0.0f }, 12);
        WinPlatform::DrawQuad(sx + 6.0f, dy + h - 4.5f, std::max(6.0f, w - 12.0f), 4.0f,
                              { 0.98f, 0.16f, 0.20f, 0.95f * flick * a });
        for (int k = -1; k <= 1; ++k) {
            const float fx = cx + (float)k * (w * 0.26f);
            WinPlatform::DrawTriangle(fx - 4.2f, dy + h - 2.5f, fx + 4.2f, dy + h - 2.5f,
                                      fx, dy + h + 4.5f + 1.2f * flick, { 0.98f, 0.18f, 0.14f, 0.94f * flick * a });
        }
        // Dark forged-steel hazard chassis & reinforced crimson side danger bars
        WinPlatform::DrawGradientQuad(sx + 2.0f, dy + 6.0f, std::max(6.0f, w - 4.0f), std::max(6.0f, h - 9.0f),
                                      { 0.16f, 0.20f, 0.26f, 0.98f * a }, { 0.07f, 0.09f, 0.13f, 0.98f * a });
        WinPlatform::DrawQuad(sx, dy + 5.0f, 4.5f, std::max(6.0f, h - 8.0f), { 0.28f, 0.34f, 0.40f, 0.98f * a });
        WinPlatform::DrawQuad(sx + w - 4.5f, dy + 5.0f, 4.5f, std::max(6.0f, h - 8.0f), { 0.28f, 0.34f, 0.40f, 0.98f * a });
        WinPlatform::DrawQuad(sx, dy + 6.0f, 2.4f, std::max(5.0f, h - 9.0f), { 0.96f, 0.16f, 0.16f, 0.98f * a });
        WinPlatform::DrawQuad(sx + w - 2.4f, dy + 6.0f, 2.4f, std::max(5.0f, h - 9.0f), { 0.96f, 0.16f, 0.16f, 0.98f * a });
        // Menacing glowing crimson hazard core / visor eye (matches PogoSaw center warning core)
        WinPlatform::DrawQuad(cx - 12.0f, dy + 8.5f, 24.0f, 6.2f, { 0.06f, 0.06f, 0.09f, 0.96f * a });
        WinPlatform::DrawQuad(cx - 10.5f, dy + 9.6f, 21.0f, 4.0f, { 0.96f, 0.16f, 0.12f, 0.98f * flick * a });
        WinPlatform::DrawQuad(cx - 6.0f, dy + 10.8f, 12.0f, 1.6f, { 1.0f, 0.72f, 0.28f, 0.98f * a });
        // Top mounting rail + row of 6 sharp silver-cyan metallic dorsal spikes (pogoable, NOT walkable!)
        const Color4 capCol = hitFlash ? Color4{ 1.0f, 0.96f, 0.58f, 1.0f * a }
                                       : Color4{ 0.10f, 0.98f, 1.0f, 0.99f * a };
        const Color4 bladeLight = hitFlash ? Color4{ 1.0f, 0.98f, 0.72f, 1.0f * a }
                                           : Color4{ 0.88f, 0.98f, 1.0f, 0.99f * a };
        const Color4 spikeOutline{ 0.07f, 0.11f, 0.15f, 0.98f * a };
        constexpr int kSpikes = 6;
        const float spStep = (w - 2.0f) / (float)kSpikes;
        for (int k = 0; k < kSpikes; ++k) {
            const float lx = sx + 1.0f + (float)k * spStep;
            const float rx = lx + spStep;
            const float mx = (lx + rx) * 0.5f;
            const float tipY = dy - 5.5f;
            const float baseY = dy + 3.5f;
            WinPlatform::DrawTriangle(lx - 0.6f, baseY, rx + 0.6f, baseY, mx, tipY - 1.0f, spikeOutline);
            WinPlatform::DrawTriangle(lx + 0.7f, baseY, mx, baseY, mx, tipY, bladeLight);
            WinPlatform::DrawTriangle(mx, baseY, rx - 0.7f, baseY, mx, tipY, capCol);
        }
        WinPlatform::DrawQuad(sx, dy + 2.5f, w, 3.6f, { 0.10f, 0.14f, 0.19f, 0.98f * a });
        WinPlatform::DrawQuad(sx + 1.0f, dy + 3.2f, std::max(2.0f, w - 2.0f), 1.6f, capCol);
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.12f, 0.98f, 1.0f, 0.7f });
        return;
    }

    if (r.typeId == InkTid::kPogoNode) {
        const float dim = std::min(w, h);
        if (!r.active) {
            const float total = (r.param1 > 0.2f) ? r.param1 : 2.5f;
            const float prog = std::max(0.0f, std::min(1.0f, 1.0f - r.respawnTimer / total));
            const Color4 ghost{ 0.14f, 0.94f, 0.30f, (0.20f + 0.45f * prog) * a };
            const float offset = dim * (0.62f - 0.24f * prog);
            for (int k = 0; k < 4; ++k) {
                const float deg = 45.0f + (float)k * 90.0f;
                const float rad = deg * kInkDegToRad;
                const float sxk = cx + std::cos(rad) * offset;
                const float syk = cy + std::sin(rad) * offset;
                WinPlatform::DrawRotatedQuad(sxk, syk, dim * 0.28f, dim * 0.15f, deg + 90.0f, ghost);
            }
            // Faint reforming center '^' bounce chevron
            WinPlatform::DrawRotatedQuad(cx - dim * 0.09f, cy, dim * 0.24f, 1.8f, -38.0f, ghost);
            WinPlatform::DrawRotatedQuad(cx + dim * 0.09f, cy, dim * 0.24f, 1.8f,  38.0f, ghost);
            return;
        }
        const float bob = std::sin(globalTime * 4.4f + (float)r.uid) * 2.2f;
        const float ny = cy + bob;
        const float gap = dim * 0.38f + 0.7f * std::sin(globalTime * 4.8f + (float)r.uid);
        // Fragile 1-use pogo bounce: 4-split floating emerald shell plates + cracked glass core + gold '^' chevron
        DrawInkSoftHalo(cx, ny, dim * 1.02f, { 0.14f, 0.96f, 0.30f, 0.30f * a }, { 0.14f, 0.96f, 0.30f, 0.0f }, 16);
        // Translucent cracked inner glass diamond
        WinPlatform::DrawRotatedQuad(cx, ny, dim * 0.58f, dim * 0.58f, 45.0f, { 0.06f, 0.20f, 0.11f, 0.88f * a });
        WinPlatform::DrawRotatedQuad(cx - 1.2f, ny + 1.0f, dim * 0.54f, 1.4f, 34.0f, { 0.04f, 0.12f, 0.06f, 0.95f * a });
        WinPlatform::DrawRotatedQuad(cx + 2.0f, ny - 2.2f, dim * 0.32f, 1.2f, -40.0f, { 0.04f, 0.12f, 0.06f, 0.90f * a });
        // 4 detached floating emerald shell plates around diagonal corners
        const Color4 shellBack{ 0.05f, 0.16f, 0.08f, 0.96f * a };
        const Color4 shellFace{ 0.14f, 0.96f, 0.28f, 0.98f * a };
        for (int k = 0; k < 4; ++k) {
            const float deg = 45.0f + (float)k * 90.0f;
            const float rad = deg * kInkDegToRad;
            const float sxk = cx + std::cos(rad) * gap;
            const float syk = ny + std::sin(rad) * gap;
            WinPlatform::DrawRotatedQuad(sxk, syk, dim * 0.38f, dim * 0.22f, deg + 90.0f, shellBack);
            WinPlatform::DrawRotatedQuad(sxk, syk, dim * 0.30f, dim * 0.15f, deg + 90.0f, shellFace);
        }
        // Bold glowing warm-gold upward bounce chevron ('^') dead-center
        const float chArm = dim * 0.34f;
        const float chOffX = chArm * 0.32f;
        const Color4 chCol{ 1.0f, 0.95f, 0.62f, 0.99f * a };
        WinPlatform::DrawRotatedQuad(cx - chOffX, ny - 0.5f, chArm + 2.0f, 4.4f, -38.0f, shellBack);
        WinPlatform::DrawRotatedQuad(cx + chOffX, ny - 0.5f, chArm + 2.0f, 4.4f,  38.0f, shellBack);
        WinPlatform::DrawRotatedQuad(cx - chOffX, ny - 0.5f, chArm, 2.6f, -38.0f, chCol);
        WinPlatform::DrawRotatedQuad(cx + chOffX, ny - 0.5f, chArm, 2.6f,  38.0f, chCol);
        return;
    }

    if (r.typeId == InkTid::kCrumbleWall) {
        if (!r.active) {
            const float total = (r.param2 > 0.2f) ? r.param2 : 3.0f;
            const float prog = std::max(0.0f, std::min(1.0f, 1.0f - r.respawnTimer / total));
            drawDashedBox(sx, sy, w, h, { 0.18f, 0.88f, 1.0f, (0.20f + 0.34f * prog) * a });
            return;
        }
        const bool crumbling = (r.crumbleTimer > 0.0f);
        const float jx = crumbling ? (std::sin(globalTime * 68.0f + (float)r.uid) * 1.8f) : 0.0f;
        const float wx = sx + jx;
        const Color4 gripCol = crumbling ? Color4{ 1.0f, 0.34f, 0.56f, 0.98f * a }
                                         : Color4{ 0.16f, 0.96f, 1.0f, 0.92f * a };
        WinPlatform::DrawGradientQuad(wx, sy, w, h,
                                      crumbling ? Color4{ 0.26f, 0.16f, 0.22f, 0.98f * a } : Color4{ 0.14f, 0.22f, 0.28f, 0.98f * a },
                                      crumbling ? Color4{ 0.16f, 0.08f, 0.12f, 0.98f * a } : Color4{ 0.07f, 0.11f, 0.16f, 0.98f * a });
        // Left & right glowing climb grip ridges
        for (float ry = sy + 6.0f; ry < sy + h - 8.0f; ry += 12.0f) {
            WinPlatform::DrawQuad(wx, ry, 3.0f, 6.0f, gripCol);
            WinPlatform::DrawQuad(wx + w - 3.0f, ry, 3.0f, 6.0f, gripCol);
        }
        // Crack fracture lines
        const Color4 crackCol = crumbling ? Color4{ 1.0f, 0.68f, 0.26f, 0.98f * a }
                                          : Color4{ 0.42f, 0.88f, 0.96f, 0.42f * a };
        WinPlatform::DrawRotatedQuad(wx + w * 0.5f, sy + h * 0.34f, w * 0.95f, crumbling ? 2.1f : 1.1f, 34.0f, crackCol);
        WinPlatform::DrawRotatedQuad(wx + w * 0.5f, sy + h * 0.66f, w * 0.95f, crumbling ? 2.1f : 1.1f, -32.0f, crackCol);
        DrawWireBox(wx, sy, w, h, gripCol);
        return;
    }

    if (r.typeId == InkTid::kUpdraftVent) {
        const Color4 baseCol = r.mechOn ? Color4{ 0.12f, 0.96f, 1.0f, 0.96f * a }
                                        : Color4{ 0.42f, 0.22f, 0.26f, 0.80f * a };
        if (r.mechOn) {
            WinPlatform::DrawGradientQuad(sx, sy, w, h,
                                          { 0.10f, 0.88f, 0.96f, 0.03f * a },
                                          { 0.12f, 0.96f, 0.86f, 0.16f * a });
            // Faint side boundary guide ticks
            WinPlatform::DrawQuad(sx, sy + 6.0f, 1.2f, std::max(4.0f, h - 16.0f), { 0.14f, 0.96f, 1.0f, 0.28f * a });
            WinPlatform::DrawQuad(sx + w - 1.2f, sy + 6.0f, 1.2f, std::max(4.0f, h - 16.0f), { 0.14f, 0.96f, 1.0f, 0.28f * a });
            // Rising calligraphic streaks & chevrons scrolling upward at 145 px/s
            const float usableH = std::max(24.0f, h - 12.0f);
            for (int k = 0; k < 4; ++k) {
                const float off = std::fmod(globalTime * 145.0f + (float)k * (usableH * 0.25f), usableH);
                const float wy = sy + usableH - off;
                const float fade = std::min(1.0f, off / 22.0f) * std::min(1.0f, (usableH - off) / 26.0f);
                const float chevX = sx + w * (0.28f + 0.44f * (float)(k & 1));
                WinPlatform::DrawRotatedQuad(chevX - 4.0f, wy, 9.0f, 1.5f, -34.0f, { 0.36f, 1.0f, 0.96f, 0.62f * fade * a });
                WinPlatform::DrawRotatedQuad(chevX + 4.0f, wy, 9.0f, 1.5f,  34.0f, { 0.36f, 1.0f, 0.96f, 0.62f * fade * a });
                const float stX = sx + 8.0f + std::fmod((float)k * 21.0f + 9.0f, std::max(10.0f, w - 16.0f));
                WinPlatform::DrawQuad(stX, wy - 6.0f, 1.4f, 20.0f, { 0.68f, 1.0f, 0.98f, 0.40f * fade * a });
            }
        }
        // Floor grille housing
        WinPlatform::DrawQuad(sx - 2.0f, sy + h - 10.0f, w + 4.0f, 10.0f, { 0.08f, 0.12f, 0.16f, 0.98f * a });
        const int slots = std::max(3, (int)(w / 14.0f));
        const float sStep = (w - 8.0f) / (float)slots;
        for (int k = 0; k < slots; ++k) {
            WinPlatform::DrawQuad(sx + 4.0f + (float)k * sStep, sy + h - 7.5f, std::max(3.0f, sStep - 4.0f), 3.6f, baseCol);
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, baseCol);
        return;
    }

    if (r.typeId == InkTid::kSlashLever) {
        const Color4 glow = r.buttonPressed ? Color4{ 0.12f, 0.98f, 1.0f, 0.98f * a }
                                            : Color4{ 1.0f, 0.32f, 0.24f, 0.98f * a };
        DrawInkSoftHalo(cx, cy, 20.0f, { glow.r, glow.g, glow.b, 0.28f * a }, { glow.r, glow.g, glow.b, 0.0f }, 12);
        const float deg = r.buttonPressed ? 35.0f : -35.0f;
        const float rad = deg * kInkDegToRad;
        // Lever shaft & glowing orb tip
        WinPlatform::DrawRotatedQuad(cx + std::sin(rad) * 6.0f, cy - std::cos(rad) * 6.0f, 3.6f, 18.0f, deg, glow);
        DrawInkCircleApprox(cx + std::sin(rad) * 14.0f, cy - std::cos(rad) * 14.0f, 5.2f, { 1.0f, 0.98f, 0.92f, 0.98f * a });
        // Base metallic shrine housing
        WinPlatform::DrawQuad(cx - 10.0f, cy + 4.0f, 20.0f, 8.0f, { 0.14f, 0.18f, 0.24f, 0.98f * a });
        WinPlatform::DrawQuad(cx - 8.0f, cy + 5.5f, 16.0f, 2.2f, glow);
        DrawInkCircleApprox(cx, cy + 4.0f, 4.5f, { 0.26f, 0.34f, 0.42f, 0.98f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, glow);
        return;
    }

    if (r.typeId == InkTid::kDominoTile) {
        if (!r.active) {
            const float total = (r.orbitPhase > 0.2f) ? r.orbitPhase : 3.2f;
            const float prog = std::max(0.0f, std::min(1.0f, 1.0f - r.respawnTimer / total));
            drawDashedBox(sx, sy, w, h, { 1.0f, 0.56f, 0.24f, (0.18f + 0.32f * prog) * a });
            return;
        }
        const bool falling = (r.crumbleTimer > 0.0f);
        const float totalCol = (r.param2 > 0.05f) ? r.param2 : 0.26f;
        const float frac = falling ? std::max(0.0f, std::min(1.0f, 1.0f - r.crumbleTimer / totalCol)) : 0.0f;
        const float jx = falling ? (std::sin(globalTime * 72.0f + (float)r.uid) * 1.4f) : 0.0f;
        const float ty = sy + frac * 4.0f;
        const Color4 seamCol = falling ? Color4{ 1.0f, 0.28f, 0.14f, 0.98f * a }
                                       : Color4{ 1.0f, 0.72f, 0.24f, 0.92f * a };
        WinPlatform::DrawGradientQuad(sx + jx, ty, w, h,
                                      falling ? Color4{ 0.36f, 0.14f, 0.12f, 0.98f * a } : Color4{ 0.18f, 0.24f, 0.30f, 0.98f * a },
                                      falling ? Color4{ 0.20f, 0.08f, 0.08f, 0.98f * a } : Color4{ 0.08f, 0.11f, 0.15f, 0.98f * a });
        WinPlatform::DrawQuad(sx + jx, ty, w, 2.8f, seamCol);
        WinPlatform::DrawRotatedQuad(cx + jx - 2.4f, ty + h * 0.56f, 6.0f, 1.2f,  32.0f, seamCol);
        WinPlatform::DrawRotatedQuad(cx + jx + 2.4f, ty + h * 0.56f, 6.0f, 1.2f, -32.0f, seamCol);
        DrawWireBox(sx + jx, ty, w, h, { 0.08f, 0.10f, 0.14f, 0.96f * a });
        return;
    }

    if (r.typeId == InkTid::kCheckpoint) {
        const bool lit = r.buttonPressed;
        const Color4 accent = lit ? Color4{ 1.0f, 0.88f, 0.30f, 0.98f * a }
                                  : Color4{ 0.82f, 0.24f, 0.32f, 0.88f * a };
        if (m_checkpointTex != 0) {
            if (debugOverlay) DrawWireBox(sx, sy, w, h, accent);
            return;
        }
        const float bob = std::sin(globalTime * 4.0f + (float)r.uid) * (lit ? 2.6f : 1.2f);
        // Rising golden-cyan beacon halo when active
        if (lit) {
            DrawInkSoftHalo(cx, sy + 12.0f + bob, 26.0f, { 1.0f, 0.86f, 0.34f, 0.36f * a },
                            { 0.12f, 0.96f, 1.0f, 0.0f }, 16);
            WinPlatform::DrawGradientQuad(cx - 5.0f, sy - 22.0f, 10.0f, 34.0f,
                                          { 0.14f, 0.98f, 1.0f, 0.0f }, { 1.0f, 0.90f, 0.42f, 0.28f * a });
        }
        // Shrine pedestal & pillar
        WinPlatform::DrawQuad(cx - 11.0f, sy + h - 6.0f, 22.0f, 6.0f, { 0.10f, 0.14f, 0.18f, 0.98f * a });
        WinPlatform::DrawQuad(cx - 3.6f, sy + 14.0f, 7.2f, std::max(8.0f, h - 20.0f), { 0.14f, 0.19f, 0.24f, 0.98f * a });
        WinPlatform::DrawQuad(cx - 1.4f, sy + 16.0f, 2.8f, std::max(6.0f, h - 24.0f), accent);
        WinPlatform::DrawQuad(cx - 8.5f, sy + 18.0f, 17.0f, 3.0f, { 0.12f, 0.16f, 0.22f, 0.98f * a });
        // Floating diamond crystal above pillar + orbiting micro-runes
        WinPlatform::DrawRotatedQuad(cx, sy + 10.0f + bob, 13.0f, 13.0f, 45.0f, { 0.08f, 0.12f, 0.16f, 0.98f * a });
        WinPlatform::DrawRotatedQuad(cx, sy + 10.0f + bob, 9.6f, 9.6f, 45.0f, accent);
        WinPlatform::DrawRotatedQuad(cx, sy + 10.0f + bob, 4.6f, 4.6f, 45.0f,
                                     lit ? Color4{ 0.16f, 0.98f, 1.0f, 1.0f * a }
                                         : Color4{ 0.98f, 0.72f, 0.72f, 0.92f * a });
        for (int ok = 0; ok < 2; ++ok) {
            const float oa = globalTime * (lit ? 2.8f : 1.4f) + (float)ok * kInkPi;
            const float ox = cx + std::cos(oa) * 11.5f;
            const float oy = sy + 10.0f + bob + std::sin(oa) * 4.5f;
            WinPlatform::DrawRotatedQuad(ox, oy, 2.8f, 2.8f, 45.0f, lit ? Color4{ 0.24f, 0.98f, 1.0f, 0.92f * a } : accent);
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, accent);
        return;
    }

    if (r.typeId == InkTid::kRetractSpikes) {
        const float phase = r.mechTimer;
        const bool telegraph = (phase >= 0.41f && phase < 0.61f);
        const bool extended = r.mechOn;
        const float blink = 0.55f + 0.45f * std::sin(globalTime * 48.0f);
        float ext = 0.14f;
        if (extended) {
            ext = std::min(1.0f, 0.36f + ((phase - 0.61f) / 0.045f) * 0.64f);
        } else if (telegraph) {
            ext = 0.36f + 0.06f * std::sin(globalTime * 48.0f);
        }
        const Color4 baseSteel{ 0.10f, 0.14f, 0.18f, 0.98f * a };
        const Color4 statusCol = extended ? Color4{ 1.0f, 0.18f, 0.18f, 0.98f * a }
                               : (telegraph ? Color4{ 1.0f, 0.42f, 0.14f, blink * a }
                                            : Color4{ 0.28f, 0.58f, 0.68f, 0.72f * a });
        const Color4 bladeRoot = extended ? Color4{ 0.08f, 0.09f, 0.10f, 0.98f * a }
                                          : Color4{ 0.20f, 0.26f, 0.32f, 0.92f * a };
        const Color4 bladeTip  = extended ? Color4{ 0.96f, 0.16f, 0.12f, 0.99f * a }
                               : (telegraph ? Color4{ 1.0f, 0.46f, 0.14f, (0.68f + 0.32f * blink) * a }
                                            : Color4{ 0.46f, 0.58f, 0.66f, 0.76f * a });
        const bool horiz = (w >= h);
        if (horiz) {
            const bool down = r.flipY;
            const int cnt = std::max(2, (int)std::round(w / 11.0f));
            const float step = w / (float)cnt;
            const float baseLen = std::max(8.0f, h * 0.95f) * ext;
            const float baseY = down ? sy : (sy + h);
            const float dirY = down ? 1.0f : -1.0f;
            if (extended) {
                WinPlatform::DrawQuad(sx, down ? (sy + h - 4.0f) : sy, w, 4.0f, { 0.96f, 0.18f, 0.14f, 0.22f * a });
            } else if (telegraph) {
                WinPlatform::DrawQuad(sx, baseY + (down ? 1.0f : -6.0f), w, 5.0f, { 1.0f, 0.36f, 0.12f, 0.34f * blink * a });
            }
            for (int k = 0; k < cnt; ++k) {
                const float lx = sx + (float)k * step;
                const float rx = lx + step;
                const float apexX = lx + step * 0.5f + ((k & 1) ? 1.1f : -1.1f) * ext;
                const float apexY = baseY + dirY * baseLen;
                const float b0x = lx + step * 0.10f;
                const float b1x = rx - step * 0.10f;
                WinPlatform::DrawTriangle(b0x, baseY, b1x, baseY, apexX, apexY, bladeRoot);
                const float t0x = b0x + (apexX - b0x) * 0.48f;
                const float t1x = b1x + (apexX - b1x) * 0.48f;
                const float tY  = baseY + dirY * baseLen * 0.48f;
                WinPlatform::DrawTriangle(t0x, tY, t1x, tY, apexX, apexY, bladeTip);
            }
            const float plateY = down ? sy : (sy + h - 3.6f);
            WinPlatform::DrawQuad(sx - 1.0f, plateY, w + 2.0f, 3.6f, baseSteel);
            WinPlatform::DrawQuad(sx + 2.0f, plateY + 1.0f, std::max(2.0f, w - 4.0f), 1.5f, statusCol);
        } else {
            const bool right = r.flipX;
            const int cnt = std::max(2, (int)std::round(h / 11.0f));
            const float step = h / (float)cnt;
            const float baseLen = std::max(8.0f, w * 0.95f) * ext;
            const float baseX = right ? sx : (sx + w);
            const float dirX = right ? 1.0f : -1.0f;
            if (extended) {
                WinPlatform::DrawQuad(right ? (sx + w - 4.0f) : sx, sy, 4.0f, h, { 0.96f, 0.18f, 0.14f, 0.22f * a });
            } else if (telegraph) {
                WinPlatform::DrawQuad(baseX + (right ? 1.0f : -6.0f), sy, 5.0f, h, { 1.0f, 0.36f, 0.12f, 0.34f * blink * a });
            }
            for (int k = 0; k < cnt; ++k) {
                const float ty = sy + (float)k * step;
                const float by = ty + step;
                const float apexX = baseX + dirX * baseLen;
                const float apexY = ty + step * 0.5f + ((k & 1) ? 1.1f : -1.1f) * ext;
                const float b0y = ty + step * 0.10f;
                const float b1y = by - step * 0.10f;
                WinPlatform::DrawTriangle(baseX, b0y, baseX, b1y, apexX, apexY, bladeRoot);
                const float t0y = b0y + (apexY - b0y) * 0.48f;
                const float t1y = b1y + (apexY - b1y) * 0.48f;
                const float tX  = baseX + dirX * baseLen * 0.48f;
                WinPlatform::DrawTriangle(tX, t0y, tX, t1y, apexX, apexY, bladeTip);
            }
            const float plateX = right ? sx : (sx + w - 3.6f);
            WinPlatform::DrawQuad(plateX, sy - 1.0f, 3.6f, h + 2.0f, baseSteel);
            WinPlatform::DrawQuad(plateX + 1.0f, sy + 2.0f, 1.5f, std::max(2.0f, h - 4.0f), statusCol);
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, statusCol);
        return;
    }

    if (r.typeId == InkTid::kDashCrystal) {
        const float dim = std::min(w, h);
        if (!r.active) {
            const float total = (r.param1 > 0.2f) ? r.param1 : 2.2f;
            const float prog = std::max(0.0f, std::min(1.0f, 1.0f - r.respawnTimer / total));
            const Color4 ghost{ 0.14f, 0.94f, 0.30f, (0.20f + 0.40f * prog) * a };
            drawDashedBox(sx + 3.0f, sy + 2.0f, w - 6.0f, h - 4.0f, ghost);
            const float sc = 0.45f + 0.55f * prog;
            // Reforming ghost wings + vertical kite-crystal
            WinPlatform::DrawTriangle(cx - dim * 0.30f * sc, cy, cx - dim * 0.74f * sc, cy - dim * 0.28f * sc, cx - dim * 0.56f * sc, cy + dim * 0.16f * sc, ghost);
            WinPlatform::DrawTriangle(cx + dim * 0.30f * sc, cy, cx + dim * 0.74f * sc, cy - dim * 0.28f * sc, cx + dim * 0.56f * sc, cy + dim * 0.16f * sc, ghost);
            WinPlatform::DrawTriangle(cx, cy - dim * 0.42f * sc, cx - dim * 0.28f * sc, cy, cx + dim * 0.28f * sc, cy, ghost);
            WinPlatform::DrawTriangle(cx, cy + dim * 0.42f * sc, cx - dim * 0.28f * sc, cy, cx + dim * 0.28f * sc, cy, ghost);
            return;
        }
        if (m_dashCrystalTex != 0) {
            if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.14f, 0.96f, 0.32f, 0.7f });
            return;
        }
        const float bob = std::sin(globalTime * 4.8f + (float)r.uid) * 2.5f;
        const float flap = std::sin(globalTime * 5.8f + (float)r.uid) * 2.2f;
        const float ny = cy + bob;
        const Color4 wingOutline{ 0.05f, 0.16f, 0.08f, 0.96f * a };
        const Color4 wingFill{ 0.14f, 0.96f, 0.28f, 0.96f * a };
        const Color4 wingGold{ 1.0f, 0.90f, 0.42f, 0.94f * a };
        DrawInkSoftHalo(cx, ny, dim * 1.15f, { 0.14f, 0.96f, 0.32f, 0.36f * a }, { 0.14f, 0.96f, 0.32f, 0.0f }, 16);
        // Sweeping twin outstretched feathered wings (left & right)
        WinPlatform::DrawTriangle(cx - dim * 0.22f, ny - dim * 0.06f,
                                  cx - dim * 0.88f, ny - dim * 0.42f + flap,
                                  cx - dim * 0.54f, ny + dim * 0.26f + flap * 0.5f, wingOutline);
        WinPlatform::DrawTriangle(cx - dim * 0.24f, ny - dim * 0.04f,
                                  cx - dim * 0.82f, ny - dim * 0.36f + flap,
                                  cx - dim * 0.52f, ny + dim * 0.20f + flap * 0.5f, wingFill);
        WinPlatform::DrawTriangle(cx - dim * 0.26f, ny - dim * 0.02f,
                                  cx - dim * 0.62f, ny - dim * 0.20f + flap * 0.7f,
                                  cx - dim * 0.44f, ny + dim * 0.08f + flap * 0.4f, wingGold);
        WinPlatform::DrawTriangle(cx + dim * 0.22f, ny - dim * 0.06f,
                                  cx + dim * 0.88f, ny - dim * 0.42f + flap,
                                  cx + dim * 0.54f, ny + dim * 0.26f + flap * 0.5f, wingOutline);
        WinPlatform::DrawTriangle(cx + dim * 0.24f, ny - dim * 0.04f,
                                  cx + dim * 0.82f, ny - dim * 0.36f + flap,
                                  cx + dim * 0.52f, ny + dim * 0.20f + flap * 0.5f, wingFill);
        WinPlatform::DrawTriangle(cx + dim * 0.26f, ny - dim * 0.02f,
                                  cx + dim * 0.62f, ny - dim * 0.20f + flap * 0.7f,
                                  cx + dim * 0.44f, ny + dim * 0.08f + flap * 0.4f, wingGold);
        // Dark crisp outer kite silhouette for razor clarity on golden sky
        WinPlatform::DrawTriangle(cx, ny - dim * 0.62f, cx - dim * 0.42f, ny, cx + dim * 0.42f, ny, wingOutline);
        WinPlatform::DrawTriangle(cx, ny + dim * 0.62f, cx - dim * 0.42f, ny, cx + dim * 0.42f, ny, wingOutline);
        // Lush emerald faceted crystal body
        WinPlatform::DrawTriangle(cx, ny - dim * 0.50f, cx - dim * 0.32f, ny, cx, ny, { 0.22f, 1.0f, 0.36f, 0.98f * a });
        WinPlatform::DrawTriangle(cx, ny - dim * 0.50f, cx, ny, cx + dim * 0.32f, ny, { 0.08f, 0.80f, 0.20f, 0.98f * a });
        WinPlatform::DrawTriangle(cx, ny + dim * 0.50f, cx - dim * 0.32f, ny, cx, ny, { 0.12f, 0.90f, 0.24f, 0.98f * a });
        WinPlatform::DrawTriangle(cx, ny + dim * 0.50f, cx, ny, cx + dim * 0.32f, ny, { 0.06f, 0.64f, 0.16f, 0.98f * a });
        // Warm white-gold core diamond
        WinPlatform::DrawRotatedQuad(cx, ny, dim * 0.26f, dim * 0.26f, 45.0f, { 1.0f, 0.96f, 0.68f, 0.98f * a });
        return;
    }

    if (r.typeId == InkTid::kFlipPlatform) {
        const bool warning = (!r.mechOn) && ((r.param1 > 0.1f) ? (r.mechTimer >= 0.44f && r.mechTimer < 0.58f)
                                                               : (r.crumbleTimer > 0.0f));
        const float shakeX = warning ? std::sin(globalTime * 72.0f) * 1.8f : 0.0f;
        const float fx = sx + shakeX;
        const int spikeCount = std::max(3, std::min(9, (int)std::round(w / 14.0f)));
        const float sw = w / (float)spikeCount;
        if (!r.mechOn) {
            // Safe face UP: dark amethyst carved slab + bright lavender/flashing top rail + downward crystal tips underneath
            const float pulse = 0.55f + 0.45f * std::sin(globalTime * 38.0f);
            const Color4 topCol = warning ? Color4{ 1.0f, 0.22f, 0.62f, (0.82f + 0.18f * pulse) * a }
                                          : Color4{ 0.92f, 0.30f, 1.0f, 0.98f * a };
            WinPlatform::DrawGradientQuad(fx, sy, w, h,
                                          { 0.20f, 0.14f, 0.34f, 0.98f * a },
                                          { 0.10f, 0.08f, 0.20f, 0.98f * a });
            WinPlatform::DrawQuad(fx, sy, w, 3.8f, topCol);
            WinPlatform::DrawQuad(fx, sy + h - 2.2f, w, 2.2f, { 0.86f, 0.24f, 0.94f, 0.92f * a });
            for (int k = 0; k < spikeCount; ++k) {
                float lx = fx + (float)k * sw;
                WinPlatform::DrawTriangle(lx + 2.0f, sy + h, lx + sw - 2.0f, sy + h,
                                          lx + sw * 0.5f, sy + h + 7.5f,
                                          { 0.94f, 0.34f, 1.0f, (warning ? 0.98f : 0.86f) * a });
            }
        } else {
            // Flipped 180°: inverted dark chassis + crimson danger core + sharp upward pogoable crystal spikes
            WinPlatform::DrawGradientQuad(fx, sy + 2.0f, w, h - 2.0f,
                                          { 0.16f, 0.12f, 0.24f, 0.98f * a },
                                          { 0.08f, 0.06f, 0.14f, 0.98f * a });
            WinPlatform::DrawQuad(fx + 2.0f, sy + h * 0.45f, std::max(0.0f, w - 4.0f), 3.0f,
                                  { 0.96f, 0.16f, 0.24f, 0.96f * a });
            for (int k = 0; k < spikeCount; ++k) {
                float lx = fx + (float)k * sw;
                float mx = lx + sw * 0.5f;
                WinPlatform::DrawTriangle(lx + 1.0f, sy + 3.0f, lx + sw - 1.0f, sy + 3.0f, mx, sy - 9.0f,
                                          { 0.78f, 0.96f, 1.0f, 0.98f * a });
                WinPlatform::DrawTriangle(lx + sw * 0.35f, sy + 3.0f, lx + sw - 1.0f, sy + 3.0f, mx, sy - 9.0f,
                                          { 0.90f, 0.46f, 1.0f, 0.92f * a });
            }
        }
        return;
    }

    if (r.typeId == InkTid::kRhythmBlock) {
        const bool isGroupB = (r.param2 >= 0.5f);
        const Color4 baseCol = isGroupB ? Color4{ 1.0f, 0.22f, 0.64f, 1.0f }
                                        : Color4{ 0.10f, 0.92f, 1.0f, 1.0f };
        const float loc = r.mechTimer; // 0..0.5 solid, 0.5..1.0 ghosted
        if (r.isSolid) {
            const bool warn = (loc >= 0.36f && loc < 0.50f);
            const float pulse = 0.55f + 0.45f * std::sin(globalTime * 40.0f);
            const Color4 borderCol = warn ? Color4{ 1.0f, 0.94f, 0.58f, (0.72f + 0.28f * pulse) * a }
                                          : Color4{ baseCol.r, baseCol.g, baseCol.b, 0.98f * a };
            WinPlatform::DrawGradientQuad(sx, sy, w, h,
                                          { 0.12f, 0.16f, 0.23f, 0.98f * a },
                                          { 0.06f, 0.09f, 0.14f, 0.98f * a });
            // Crisp 2px colored rhythm frame
            WinPlatform::DrawQuad(sx, sy, w, 2.0f, borderCol);
            WinPlatform::DrawQuad(sx, sy + h - 2.0f, w, 2.0f, borderCol);
            WinPlatform::DrawQuad(sx, sy, 2.0f, h, borderCol);
            WinPlatform::DrawQuad(sx + w - 2.0f, sy, 2.0f, h, borderCol);
            // Beat depletion progress strip inside block
            const float rem = std::max(0.0f, std::min(1.0f, 1.0f - loc * 2.0f));
            if (w >= h) {
                WinPlatform::DrawQuad(sx + 4.0f, sy + 4.0f, std::max(0.0f, (w - 8.0f) * rem), 3.0f,
                                      { baseCol.r, baseCol.g, baseCol.b, 0.84f * a });
            } else {
                const float ph = std::max(0.0f, (h - 8.0f) * rem);
                WinPlatform::DrawQuad(sx + 4.0f, sy + h - 4.0f - ph, 3.0f, ph,
                                      { baseCol.r, baseCol.g, baseCol.b, 0.84f * a });
            }
        } else {
            const bool preMat = (loc >= 0.86f);
            const float ghostA = preMat ? (0.64f + 0.30f * std::sin(globalTime * 42.0f)) : 0.38f;
            const Color4 gCol{ baseCol.r, baseCol.g, baseCol.b, ghostA * a };
            WinPlatform::DrawQuad(sx + 1.0f, sy + 1.0f, w - 2.0f, h - 2.0f, { baseCol.r, baseCol.g, baseCol.b, (preMat ? 0.16f : 0.05f) * a });
            drawDashedBox(sx, sy, w, h, gCol);
            // Crisp corner L-ticks for readability against pale sky
            const float tl = std::min(6.0f, std::min(w, h) * 0.35f);
            WinPlatform::DrawQuad(sx, sy, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx, sy, 1.8f, tl, gCol);
            WinPlatform::DrawQuad(sx + w - tl, sy, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx + w - 1.8f, sy, 1.8f, tl, gCol);
            WinPlatform::DrawQuad(sx, sy + h - 1.8f, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx, sy + h - tl, 1.8f, tl, gCol);
            WinPlatform::DrawQuad(sx + w - tl, sy + h - 1.8f, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx + w - 1.8f, sy + h - tl, 1.8f, tl, gCol);
        }
        return;
    }

    // =========================================================================
    // Modular Puzzle Suite (tid 937..944) — Crisp dark-ink outlines & readability
    // =========================================================================
    if (r.typeId == InkTid::kPrismMirror) {
        const int aIdx = ((int)std::round(r.param1)) & 3;
        const float deg = (float)aIdx * 45.0f;
        const float flash = std::min(1.0f, r.mechTimer * 4.5f);
        const Color4 inkRim{ 0.05f, 0.06f, 0.09f, 0.98f * a };
        const Color4 frameCol{ 0.18f, 0.24f, 0.30f, 0.96f * a };
        const Color4 glassCol = flash > 0.05f
            ? Color4{ 0.94f, 0.98f, 1.0f, 0.98f * a }
            : Color4{ 0.18f, 0.80f, 0.98f, 0.96f * a };
        DrawInkSoftHalo(cx, cy, 22.0f, { 0.14f, 0.72f, 0.96f, (0.14f + 0.18f * flash) * a }, { 0.14f, 0.72f, 0.96f, 0.0f }, 12);
        WinPlatform::DrawRotatedQuad(cx, cy, 18.0f, 18.0f, 0.0f, inkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, 18.0f, 18.0f, 45.0f, inkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, 14.0f, 14.0f, 45.0f, frameCol);
        WinPlatform::DrawRotatedQuad(cx, cy, 34.0f, 9.0f, deg, inkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, 30.0f, 5.2f, deg, glassCol);
        WinPlatform::DrawRotatedQuad(cx, cy, 26.0f, 2.0f, deg, { 0.92f, 0.99f, 1.0f, 0.96f * a });
        WinPlatform::DrawRotatedQuad(cx, cy, 6.2f, 6.2f, 45.0f, inkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, 3.8f, 3.8f, 45.0f, { 0.96f, 0.80f, 0.28f, 0.98f * a });
        return;
    }

    if (r.typeId == InkTid::kLaserReceiver) {
        const bool on = (r.mechOn || r.buttonPressed);
        const float pulse = 0.55f + 0.45f * std::sin(globalTime * (on ? 10.0f : 3.2f));
        const Color4 inkRim{ 0.05f, 0.06f, 0.09f, 0.98f * a };
        const Color4 coreCol = on ? Color4{ 0.16f, 0.82f, 1.0f, 0.98f * a }
                                  : Color4{ 0.86f, 0.54f, 0.16f, 0.92f * a };
        DrawInkSoftHalo(cx, cy, on ? 28.0f : 18.0f,
                        { coreCol.r, coreCol.g, coreCol.b, (on ? 0.34f : 0.14f) * pulse * a },
                        { coreCol.r, coreCol.g, coreCol.b, 0.0f }, 12);
        WinPlatform::DrawQuad(sx - 1.5f, sy - 1.5f, w + 3.0f, h + 3.0f, inkRim);
        WinPlatform::DrawGradientQuad(sx, sy, w, h,
                                      { 0.18f, 0.21f, 0.26f, 0.98f * a },
                                      { 0.09f, 0.11f, 0.15f, 0.98f * a });
        const Color4 brk = on ? Color4{ 0.30f, 0.90f, 1.0f, 0.96f * a } : Color4{ 0.88f, 0.64f, 0.24f, 0.84f * a };
        WinPlatform::DrawQuad(sx, sy, w, 2.0f, brk);
        WinPlatform::DrawQuad(sx, sy + h - 2.0f, w, 2.0f, brk);
        WinPlatform::DrawRotatedQuad(cx, cy, 17.5f, 17.5f, 45.0f, inkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, 14.0f, 14.0f, 45.0f, coreCol);
        WinPlatform::DrawRotatedQuad(cx, cy, 6.5f, 6.5f, 45.0f,
                                     on ? Color4{ 0.96f, 0.99f, 1.0f, 0.98f * a } : Color4{ 0.28f, 0.18f, 0.08f, 0.92f * a });
        return;
    }

    if (r.typeId == InkTid::kPushBlock) {
        const Color4 inkRim{ 0.04f, 0.05f, 0.08f, 0.98f * a };
        const Color4 goldEdge{ 0.88f, 0.72f, 0.30f, 0.96f * a };
        const Color4 cyanSigil{ 0.20f, 0.84f, 0.98f, 0.92f * a };
        WinPlatform::DrawQuad(sx - 1.5f, sy - 1.5f, w + 3.0f, h + 3.0f, inkRim);
        WinPlatform::DrawGradientQuad(sx, sy, w, h,
                                      { 0.23f, 0.26f, 0.32f, 0.98f * a },
                                      { 0.11f, 0.13f, 0.18f, 0.98f * a });
        WinPlatform::DrawQuad(sx + 1.0f, sy + 1.0f, w - 2.0f, 2.2f, goldEdge);
        WinPlatform::DrawQuad(sx + 1.0f, sy + h - 3.0f, w - 2.0f, 2.0f, { 0.48f, 0.38f, 0.18f, 0.92f * a });
        WinPlatform::DrawQuad(sx + 1.0f, sy + 1.0f, 2.0f, h - 2.0f, goldEdge);
        WinPlatform::DrawQuad(sx + w - 3.0f, sy + 1.0f, 2.0f, h - 2.0f, { 0.56f, 0.44f, 0.20f, 0.92f * a });
        WinPlatform::DrawRotatedQuad(cx, cy, 12.5f, 12.5f, 45.0f, inkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, 9.2f, 9.2f, 45.0f, cyanSigil);
        WinPlatform::DrawRotatedQuad(cx, cy, 4.2f, 4.2f, 45.0f, { 0.95f, 0.98f, 1.0f, 0.96f * a });
        return;
    }

    if (r.typeId == InkTid::kWeightPlate) {
        const bool on = r.buttonPressed;
        const Color4 inkRim{ 0.04f, 0.05f, 0.08f, 0.98f * a };
        const Color4 padCol = on ? Color4{ 0.16f, 0.84f, 1.0f, 0.98f * a }
                                 : Color4{ 0.90f, 0.58f, 0.18f, 0.96f * a };
        const float lift = on ? 2.5f : 0.0f;
        if (r.flipY) {
            // Ceiling-mounted inverted weight plate!
            WinPlatform::DrawQuad(sx - 1.5f, sy - 1.5f, w + 3.0f, 7.0f, inkRim);
            WinPlatform::DrawQuad(sx, sy, w, 4.0f, { 0.22f, 0.25f, 0.30f, 0.98f * a });
            WinPlatform::DrawQuad(sx + 2.0f, sy + h - 5.0f - lift, std::max(4.0f, w - 4.0f), 6.0f, inkRim);
            WinPlatform::DrawQuad(sx + 3.5f, sy + h - 3.8f - lift, std::max(2.0f, w - 7.0f), 3.4f, padCol);
            if (on) {
                DrawInkSoftHalo(cx, sy + h - 2.0f, 18.0f, { 0.16f, 0.84f, 1.0f, 0.28f * a }, { 0.16f, 0.84f, 1.0f, 0.0f }, 10);
            }
        } else {
            WinPlatform::DrawQuad(sx - 1.5f, sy + h - 5.5f, w + 3.0f, 7.0f, inkRim);
            WinPlatform::DrawQuad(sx, sy + h - 4.0f, w, 4.0f, { 0.22f, 0.25f, 0.30f, 0.98f * a });
            WinPlatform::DrawQuad(sx + 2.0f, sy + lift - 1.0f, std::max(4.0f, w - 4.0f), 6.0f, inkRim);
            WinPlatform::DrawQuad(sx + 3.5f, sy + lift + 0.4f, std::max(2.0f, w - 7.0f), 3.4f, padCol);
            if (on) {
                DrawInkSoftHalo(cx, sy + 2.0f, 18.0f, { 0.16f, 0.84f, 1.0f, 0.28f * a }, { 0.16f, 0.84f, 1.0f, 0.0f }, 10);
            }
        }
        return;
    }

    if (r.typeId == InkTid::kYinYangStele) {
        if (m_steleTex != 0) {
            if (debugOverlay) DrawWireBox(sx, sy, w, h, r.mechOn ? Color4{ 0.94f, 0.22f, 0.30f, 0.7f } : Color4{ 0.14f, 0.72f, 1.0f, 0.7f });
            return;
        }
        const bool isRed = r.mechOn;
        const float flash = std::min(1.0f, r.mechTimer * 4.0f);
        const Color4 inkRim{ 0.04f, 0.05f, 0.08f, 0.98f * a };
        const Color4 phCol = isRed ? Color4{ 0.94f, 0.22f, 0.30f, 0.98f * a }
                                   : Color4{ 0.14f, 0.72f, 1.0f, 0.98f * a };
        const Color4 oppCol = isRed ? Color4{ 0.14f, 0.72f, 1.0f, 0.45f * a }
                                    : Color4{ 0.94f, 0.22f, 0.30f, 0.45f * a };
        DrawInkSoftHalo(cx, sy + 12.0f, 24.0f + 8.0f * flash,
                        { phCol.r, phCol.g, phCol.b, (0.26f + 0.22f * flash) * a },
                        { phCol.r, phCol.g, phCol.b, 0.0f }, 12);
        WinPlatform::DrawQuad(sx - 2.0f, sy + h - 7.0f, w + 4.0f, 8.0f, inkRim);
        WinPlatform::DrawQuad(sx + 2.0f, sy + 12.0f, std::max(6.0f, w - 4.0f), h - 18.0f, inkRim);
        WinPlatform::DrawGradientQuad(sx + 4.0f, sy + 14.0f, std::max(4.0f, w - 8.0f), h - 22.0f,
                                      { 0.20f, 0.22f, 0.27f, 0.98f * a },
                                      { 0.10f, 0.11f, 0.15f, 0.98f * a });
        WinPlatform::DrawQuad(cx - 1.2f, sy + 18.0f, 2.4f, std::max(4.0f, h - 28.0f), phCol);
        const float orbY = sy + 10.0f;
        const float rot = (isRed ? 180.0f : 0.0f) + std::sin(globalTime * 2.4f) * 8.0f;
        DrawInkCircleApprox(cx, orbY, 13.0f, inkRim);
        DrawInkCircleApprox(cx, orbY, 10.5f, phCol);
        WinPlatform::DrawRotatedQuad(cx, orbY, 10.0f, 4.0f, rot, oppCol);
        DrawInkCircleApprox(cx, orbY, 3.8f, { 0.96f, 0.98f, 1.0f, 0.98f * a });
        return;
    }

    if (r.typeId == InkTid::kMeltChain) {
        const Color4 inkRim{ 0.05f, 0.06f, 0.09f, 0.98f * a };
        if (r.buttonPressed) {
            WinPlatform::DrawQuad(cx - 3.5f, sy, 7.0f, 6.0f, inkRim);
            if (r.mechTimer > 0.0f) {
                DrawInkSoftHalo(cx, cy, 18.0f, { 1.0f, 0.56f, 0.16f, r.mechTimer * 0.8f * a }, { 1.0f, 0.30f, 0.10f, 0.0f }, 8);
            }
            return;
        }
        const int links = std::max(3, (int)(h / 9.0f));
        for (int li = 0; li < links; ++li) {
            const float ly = sy + ((float)li + 0.5f) * (h / (float)links);
            const float lw = (li & 1) ? 7.5f : 5.0f;
            WinPlatform::DrawQuad(cx - lw * 0.5f - 1.2f, ly - 4.2f, lw + 2.4f, 8.4f, inkRim);
            WinPlatform::DrawQuad(cx - lw * 0.5f, ly - 3.0f, lw, 6.0f, { 0.42f, 0.46f, 0.52f, 0.96f * a });
        }
        const float pulse = 0.65f + 0.35f * std::sin(globalTime * 8.0f);
        DrawInkSoftHalo(cx, cy, 15.0f, { 1.0f, 0.60f, 0.16f, 0.32f * pulse * a }, { 1.0f, 0.40f, 0.10f, 0.0f }, 10);
        WinPlatform::DrawRotatedQuad(cx, cy, 11.5f, 11.5f, 45.0f, inkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, 8.2f, 8.2f, 45.0f, { 1.0f, 0.62f, 0.16f, 0.98f * a });
        WinPlatform::DrawRotatedQuad(cx, cy, 3.6f, 3.6f, 45.0f, { 1.0f, 0.96f, 0.78f, 0.98f * a });
        return;
    }

    if (r.typeId == InkTid::kYinYangBlock) {
        const bool isRed = (r.param1 >= 0.5f);
        const Color4 inkRim{ 0.04f, 0.05f, 0.08f, 0.98f * a };
        const Color4 baseCol = isRed ? Color4{ 0.94f, 0.22f, 0.30f, 1.0f }
                                     : Color4{ 0.14f, 0.72f, 1.0f, 1.0f };
        if (r.isSolid) {
            WinPlatform::DrawQuad(sx - 1.5f, sy - 1.5f, w + 3.0f, h + 3.0f, inkRim);
            WinPlatform::DrawGradientQuad(sx, sy, w, h,
                                          isRed ? Color4{ 0.24f, 0.10f, 0.13f, 0.98f * a } : Color4{ 0.09f, 0.18f, 0.26f, 0.98f * a },
                                          { 0.07f, 0.08f, 0.12f, 0.98f * a });
            WinPlatform::DrawQuad(sx, sy, w, 2.2f, { baseCol.r, baseCol.g, baseCol.b, 0.98f * a });
            WinPlatform::DrawQuad(sx, sy + h - 2.0f, w, 2.0f, { baseCol.r, baseCol.g, baseCol.b, 0.78f * a });
            WinPlatform::DrawQuad(sx, sy, 2.0f, h, { baseCol.r, baseCol.g, baseCol.b, 0.85f * a });
            WinPlatform::DrawQuad(sx + w - 2.0f, sy, 2.0f, h, { baseCol.r, baseCol.g, baseCol.b, 0.85f * a });
            WinPlatform::DrawRotatedQuad(cx, cy, 7.5f, 7.5f, 45.0f, { baseCol.r, baseCol.g, baseCol.b, 0.92f * a });
        } else {
            const Color4 gCol{ baseCol.r, baseCol.g, baseCol.b, 0.44f * a };
            WinPlatform::DrawQuad(sx + 1.0f, sy + 1.0f, w - 2.0f, h - 2.0f, { baseCol.r, baseCol.g, baseCol.b, 0.07f * a });
            drawDashedBox(sx, sy, w, h, gCol);
            const float tl = std::min(6.0f, std::min(w, h) * 0.35f);
            WinPlatform::DrawQuad(sx, sy, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx, sy, 1.8f, tl, gCol);
            WinPlatform::DrawQuad(sx + w - tl, sy, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx + w - 1.8f, sy, 1.8f, tl, gCol);
            WinPlatform::DrawQuad(sx, sy + h - 1.8f, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx, sy + h - tl, 1.8f, tl, gCol);
            WinPlatform::DrawQuad(sx + w - tl, sy + h - 1.8f, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx + w - 1.8f, sy + h - tl, 1.8f, tl, gCol);
        }
        return;
    }

    if (r.typeId == InkTid::kHiddenBridge) {
        const Color4 inkRim{ 0.04f, 0.05f, 0.08f, 0.98f * a };
        const Color4 jadeCol{ 0.24f, 0.88f, 0.72f, 1.0f };
        const Color4 goldCol{ 0.96f, 0.82f, 0.34f, 1.0f };
        if (r.isSolid) {
            WinPlatform::DrawQuad(sx - 1.5f, sy - 1.5f, w + 3.0f, h + 3.0f, inkRim);
            WinPlatform::DrawGradientQuad(sx, sy, w, h,
                                          { 0.14f, 0.32f, 0.30f, 0.98f * a },
                                          { 0.07f, 0.15f, 0.18f, 0.96f * a });
            WinPlatform::DrawQuad(sx, sy, w, 2.6f, { goldCol.r, goldCol.g, goldCol.b, 0.96f * a });
            WinPlatform::DrawQuad(sx + 2.0f, sy + h - 2.0f, std::max(0.0f, w - 4.0f), 2.0f, { jadeCol.r, jadeCol.g, jadeCol.b, 0.86f * a });
            for (float rx = sx + 10.0f; rx < sx + w - 10.0f; rx += 18.0f) {
                WinPlatform::DrawQuad(rx, cy - 1.0f, 8.0f, 2.0f, { jadeCol.r, jadeCol.g, jadeCol.b, 0.72f * a });
            }
        } else {
            const Color4 gCol{ goldCol.r, goldCol.g, goldCol.b, 0.42f * a };
            WinPlatform::DrawQuad(sx + 1.0f, sy + 1.0f, w - 2.0f, h - 2.0f, { jadeCol.r, jadeCol.g, jadeCol.b, 0.05f * a });
            drawDashedBox(sx, sy, w, h, gCol);
            const float tl = std::min(6.0f, std::min(w, h) * 0.4f);
            WinPlatform::DrawQuad(sx, sy, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx, sy, 1.8f, tl, gCol);
            WinPlatform::DrawQuad(sx + w - tl, sy, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx + w - 1.8f, sy, 1.8f, tl, gCol);
        }
        return;
    }

    if (r.typeId == InkTid::kGravityField) {
        // Local Anti-Gravity Inversion Field (VVVVVV / Mario Galaxy style amethyst-cyan shimmer + rising chevrons)
        const bool on = r.mechOn;
        const Color4 fCol = on ? Color4{ 0.62f, 0.32f, 1.0f, 1.0f } : Color4{ 0.45f, 0.42f, 0.56f, 0.55f };
        const Color4 cCol{ 0.24f, 0.88f, 1.0f, 1.0f };
        if (on) {
            WinPlatform::DrawGradientQuad(sx, sy, w, h,
                                          { fCol.r, fCol.g, fCol.b, 0.22f * a },
                                          { cCol.r, cCol.g, cCol.b, 0.08f * a });
            // Crisp vertical neon rails + top/bottom boundary energy bars
            WinPlatform::DrawQuad(sx, sy, 2.0f, h, { fCol.r, fCol.g, fCol.b, 0.64f * a });
            WinPlatform::DrawQuad(sx + w - 2.0f, sy, 2.0f, h, { fCol.r, fCol.g, fCol.b, 0.64f * a });
            WinPlatform::DrawQuad(sx, sy, w, 2.6f, { 0.86f, 0.64f, 1.0f, 0.92f * a });
            WinPlatform::DrawQuad(sx, sy + h - 2.2f, w, 2.2f, { cCol.r, cCol.g, cCol.b, 0.65f * a });
            // Animated upward gravity-flip chevrons floating smoothly to the ceiling
            const int cols = std::max(1, std::min(8, (int)(w / 44.0f)));
            const float colStep = w / (float)cols;
            const float chevStep = 34.0f;
            const float scroll = std::fmod(globalTime * 54.0f, chevStep);
            for (int c = 0; c < cols; ++c) {
                const float vx = sx + ((float)c + 0.5f) * colStep;
                for (float yOff = chevStep - scroll; yOff < h - 8.0f; yOff += chevStep) {
                    const float vy = sy + yOff;
                    const float edgeFade = std::min(1.0f, std::min(yOff / 18.0f, (h - yOff) / 18.0f));
                    const Color4 chRim{ 0.14f, 0.08f, 0.24f, 0.55f * edgeFade * a };
                    const Color4 chCol{ 0.72f, 0.42f, 1.0f, 0.86f * edgeFade * a };
                    WinPlatform::DrawRotatedQuad(vx - 3.8f, vy, 9.6f, 3.0f, -35.0f, chRim);
                    WinPlatform::DrawRotatedQuad(vx + 3.8f, vy, 9.6f, 3.0f,  35.0f, chRim);
                    WinPlatform::DrawRotatedQuad(vx - 3.8f, vy, 8.6f, 1.8f, -35.0f, chCol);
                    WinPlatform::DrawRotatedQuad(vx + 3.8f, vy, 8.6f, 1.8f,  35.0f, chCol);
                }
            }
        } else {
            drawDashedBox(sx, sy, w, h, { fCol.r, fCol.g, fCol.b, 0.35f * a });
        }
        return;
    }

    if (r.typeId == InkTid::kInkTide) {
        // Boiling Multi-Layer Cyber-Ink Flood (0=Rising Vertical Escape, 1=Advancing Horizontal Surge)
        const bool horiz = (r.param1 >= 0.5f);
        const Color4 deepInk{ 0.045f, 0.030f, 0.075f, 0.96f * a };
        const Color4 midInk = horiz ? Color4{ 0.24f, 0.05f, 0.14f, 0.94f * a } : Color4{ 0.10f, 0.06f, 0.24f, 0.94f * a };
        const Color4 crestGlow = horiz ? Color4{ 1.0f, 0.22f, 0.42f, 0.98f * a } : Color4{ 0.22f, 0.90f, 1.0f, 0.98f * a };
        const Color4 crestRim  = horiz ? Color4{ 1.0f, 0.80f, 0.32f, 0.98f * a } : Color4{ 0.86f, 0.46f, 1.0f, 0.98f * a };
        if (!horiz) {
            // Vertical rising ink sea
            WinPlatform::DrawGradientQuad(sx, sy + 8.0f, w, std::max(0.0f, h - 8.0f), midInk, deepInk);
            // Animated undulating ink wave crest along top surface y = sy
            const float segW = 24.0f;
            for (float wx = sx; wx < sx + w; wx += segW) {
                const float x1 = std::min(sx + w, wx + segW);
                const float w0 = std::sin(globalTime * 7.5f + wx * 0.055f) * 5.2f + std::cos(globalTime * 4.2f - wx * 0.03f) * 2.6f;
                const float w1 = std::sin(globalTime * 7.5f + x1 * 0.055f) * 5.2f + std::cos(globalTime * 4.2f - x1 * 0.03f) * 2.6f;
                WinPlatform::DrawPolyQuad(wx, sy + w0, midInk, x1, sy + w1, midInk,
                                          x1, sy + 16.0f, deepInk, wx, sy + 16.0f, deepInk);
                WinPlatform::DrawPolyQuad(wx, sy + w0 - 2.6f, crestGlow, x1, sy + w1 - 2.6f, crestGlow,
                                          x1, sy + w1 + 2.4f, crestRim, wx, sy + w0 + 2.4f, crestRim);
                // Leaping boiling ink droplets above crest
                const float dropU = std::fmod(globalTime * 2.4f + wx * 0.017f, 1.0f);
                const float dropY = sy + w0 - 4.0f - std::sin(dropU * kInkPi) * 16.0f;
                WinPlatform::DrawRotatedQuad((wx + x1) * 0.5f, dropY, 4.2f, 4.2f, 45.0f,
                                             { crestGlow.r, crestGlow.g, crestGlow.b, (1.0f - dropU) * 0.88f * a });
            }
            // Sub-surface glowing energy veins
            for (float vy = sy + 28.0f; vy < sy + std::min(h, 240.0f); vy += 34.0f) {
                const float pulse = 0.45f + 0.45f * std::sin(globalTime * 4.8f + vy * 0.06f);
                WinPlatform::DrawQuad(sx + 6.0f, vy, std::max(0.0f, w - 12.0f), 2.0f,
                                      { crestRim.r, crestRim.g, crestRim.b, 0.28f * pulse * a });
            }
        } else {
            // Horizontal advancing tidal surge wall (crest on right edge x = sx + w)
            const float frontX = sx + w;
            WinPlatform::DrawGradientQuadH(sx, sy, std::max(0.0f, w - 8.0f), h, deepInk, midInk);
            const float segH = 24.0f;
            for (float wy = sy; wy < sy + h; wy += segH) {
                const float y1 = std::min(sy + h, wy + segH);
                const float w0 = std::sin(globalTime * 9.0f + wy * 0.06f) * 6.5f + std::cos(globalTime * 5.0f - wy * 0.03f) * 3.0f;
                const float w1 = std::sin(globalTime * 9.0f + y1 * 0.06f) * 6.5f + std::cos(globalTime * 5.0f - y1 * 0.03f) * 3.0f;
                WinPlatform::DrawPolyQuad(frontX - 18.0f, wy, deepInk, frontX + w0, wy, midInk,
                                          frontX + w1, y1, midInk, frontX - 18.0f, y1, deepInk);
                WinPlatform::DrawPolyQuad(frontX + w0 - 2.6f, wy, crestRim, frontX + w0 + 3.2f, wy, crestGlow,
                                          frontX + w1 + 3.2f, y1, crestGlow, frontX + w1 - 2.6f, y1, crestRim);
                // Spraying forward ink sparks ahead of wave front
                const float dropU = std::fmod(globalTime * 2.8f + wy * 0.021f, 1.0f);
                const float dropX = frontX + w0 + 4.0f + dropU * 22.0f;
                WinPlatform::DrawRotatedQuad(dropX, (wy + y1) * 0.5f, 4.4f, 4.4f, 45.0f,
                                             { crestGlow.r, crestGlow.g, crestGlow.b, (1.0f - dropU) * 0.92f * a });
            }
            for (float vx = frontX - 30.0f; vx > std::max(sx, frontX - 240.0f); vx -= 34.0f) {
                const float pulse = 0.45f + 0.45f * std::sin(globalTime * 5.4f + vx * 0.06f);
                WinPlatform::DrawQuad(vx, sy + 6.0f, 2.0f, std::max(0.0f, h - 12.0f),
                                      { crestRim.r, crestRim.g, crestRim.b, 0.28f * pulse * a });
            }
        }
        return;
    }

    if (r.typeId == InkTid::kBumperOrb) {
        drawTrackRail({ 0.88f, 0.58f, 0.14f, 0.58f * a }, { 1.0f, 0.80f, 0.26f, 0.82f * a });
        const float pop = 1.0f + ((r.mechTimer > 0.0f) ? (std::min(1.0f, r.mechTimer / 0.22f) * 0.26f) : 0.0f);
        const float rad = std::min(w, h) * 0.5f * pop;
        DrawInkSoftHalo(cx, cy, rad * 1.48f, { 1.0f, 0.58f, 0.14f, 0.34f * a }, { 1.0f, 0.42f, 0.12f, 0.0f }, 16);
        // 4 radiating directional chevron tabs
        for (int k = 0; k < 4; ++k) {
            const float ang = (float)k * 90.0f + globalTime * 36.0f;
            const float radA = ang * kInkDegToRad;
            WinPlatform::DrawRotatedQuad(cx + std::cos(radA) * (rad * 1.06f),
                                         cy + std::sin(radA) * (rad * 1.06f),
                                         6.0f * pop, 3.2f * pop, ang, { 1.0f, 0.84f, 0.28f, 0.98f * a });
        }
        DrawInkCircleApprox(cx, cy, rad * 2.02f, { 0.14f, 0.10f, 0.08f, 0.98f * a });
        DrawInkCircleApprox(cx, cy, rad * 1.70f, { 1.0f, 0.66f, 0.14f, 0.98f * a });
        DrawInkCircleApprox(cx, cy, rad * 1.18f, { 0.98f, 0.36f, 0.14f, 0.96f * a });
        DrawInkCircleApprox(cx, cy, rad * 0.64f, { 1.0f, 0.97f, 0.82f, 1.0f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.72f, 0.20f, 0.7f });
        return;
    }

    if (r.typeId == InkTid::kParryTarget) {
        const float dim = std::min(w, h);
        const bool lit = r.buttonPressed;
        const float pop = 1.0f + ((r.mechTimer > 0.0f) ? (std::min(1.0f, r.mechTimer / 0.35f) * 0.22f) : 0.0f);
        if (lit) {
            DrawInkSoftHalo(cx, cy, dim * 1.05f, { 0.14f, 0.96f, 1.0f, 0.32f * a }, { 0.14f, 0.96f, 1.0f, 0.0f }, 14);
            WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.78f * pop, dim * 0.78f * pop, 45.0f, { 0.08f, 0.16f, 0.22f, 0.96f * a });
            WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.62f * pop, dim * 0.62f * pop, 45.0f, { 0.14f, 0.96f, 1.0f, 0.96f * a });
            WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.32f * pop, dim * 0.32f * pop, 45.0f, { 1.0f, 0.94f, 0.62f, 0.98f * a });
        } else {
            const float pulse = 0.75f + 0.25f * std::sin(globalTime * 8.0f);
            DrawInkSoftHalo(cx, cy, dim * 1.15f, { 0.98f, 0.20f, 0.22f, 0.34f * pulse * a }, { 0.98f, 0.14f, 0.16f, 0.0f }, 16);
            // 4 dark-steel corner shield brackets signaling slash-immunity / parry-only
            for (int k = 0; k < 4; ++k) {
                const float ang = 45.0f + (float)k * 90.0f;
                const float radA = ang * kInkDegToRad;
                WinPlatform::DrawRotatedQuad(cx + std::cos(radA) * (dim * 0.48f * pop),
                                             cy + std::sin(radA) * (dim * 0.48f * pop),
                                             10.0f, 4.0f, ang + 90.0f, { 0.12f, 0.14f, 0.18f, 0.98f * a });
            }
            const float rot = globalTime * 32.0f;
            WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.86f * pop, dim * 0.86f * pop, 45.0f + rot, { 0.14f, 0.08f, 0.10f, 0.98f * a });
            WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.72f * pop, dim * 0.72f * pop, 45.0f + rot, { 0.98f, 0.76f, 0.22f, 0.98f * a });
            WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.50f * pop, dim * 0.50f * pop, 45.0f + rot, { 0.94f, 0.16f, 0.16f, 0.98f * a });
            // Pulsing white-gold crosshair center
            WinPlatform::DrawQuad(cx - dim * 0.22f, cy - 1.2f, dim * 0.44f, 2.4f, { 1.0f, 0.96f, 0.80f, 0.98f * a });
            WinPlatform::DrawQuad(cx - 1.2f, cy - dim * 0.22f, 2.4f, dim * 0.44f, { 1.0f, 0.96f, 0.80f, 0.98f * a });
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.80f, 0.24f, 0.7f });
        return;
    }

    if (r.typeId == InkTid::kBoostRing) {
        // Gale Boost Ring (kBoostRing=948): Jade-Gold Safe Momentum Gate with clear directional launch chevron!
        drawTrackRail({ kSafeJade.r, kSafeJade.g, kSafeJade.b, 0.48f * a }, { kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.82f * a });
        if (m_boostRingTex != 0) {
            // Hand-painted Jade-Gold Wind-Talisman Boost Ring + directional chevrons render in HDR pass (DrawPostAtmosphere)
            if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.2f, 1.0f, 0.5f, 0.7f });
            return;
        }
        const float angDeg = r.param1;
        const float angRad = angDeg * kInkDegToRad;
        const float fx = std::cos(angRad), fy = std::sin(angRad);
        const float rx = -fy, ry = fx;
        const float cd = std::max(0.0f, std::min(1.0f, r.mechTimer / 0.28f));
        const float pop = 1.0f + cd * 0.24f;
        const float rad = std::min(w, h) * 0.48f * pop;
        if (m_lightHaloTex == 0) {
            DrawInkSoftHalo(cx, cy, rad * 1.65f, { kSafeJade.r, kSafeJade.g, kSafeJade.b, (0.28f + 0.22f * cd) * a },
                            { kSafeJade.r, kSafeJade.g, kSafeJade.b, 0.0f }, 16);
        }
        // Outer spinning obsidian-ink & jade wind ring (8 notched wind vanes)
        for (int k = 0; k < 8; ++k) {
            const float va = globalTime * 95.0f + (float)k * 45.0f;
            const float vr = va * kInkDegToRad;
            const float vx = cx + std::cos(vr) * rad;
            const float vy = cy + std::sin(vr) * rad;
            WinPlatform::DrawRotatedQuad(vx, vy, 9.5f * pop, 4.4f * pop, va + 90.0f, { kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, 0.96f * a });
            WinPlatform::DrawRotatedQuad(vx, vy, 7.2f * pop, 2.4f * pop, va + 90.0f, (k & 1) ? Color4{ kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.96f * a }
                                                                                            : Color4{ kSafeJade.r, kSafeJade.g, kSafeJade.b, 0.98f * a });
        }
        // Inner dark portal aperture + animated directional wind chevron pointing exact launch vector!
        DrawInkCircleApprox(cx, cy, rad * 1.44f, { 0.06f, 0.14f, 0.12f, 0.72f * a });
        const float pulseShift = std::fmod(globalTime * 2.6f, 1.0f) * 6.0f - 3.0f;
        for (int ci = 0; ci < 2; ++ci) {
            const float off = ((ci == 0) ? -4.5f : 3.5f) + pulseShift;
            const float ax = cx + fx * off, ay = cy + fy * off;
            const Color4 cCol = (ci == 1) ? Color4{ 0.96f, 1.0f, 0.92f, 0.98f * a } : Color4{ kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.92f * a };
            WinPlatform::DrawTriangle(ax + fx * 9.0f, ay + fy * 9.0f,
                                      ax - fx * 3.5f + rx * 8.0f, ay - fy * 3.5f + ry * 8.0f,
                                      ax - fx * 3.5f - rx * 8.0f, ay - fy * 3.5f - ry * 8.0f, kProjInkRim);
            WinPlatform::DrawTriangle(ax + fx * 6.8f, ay + fy * 6.8f,
                                      ax - fx * 2.2f + rx * 5.8f, ay - fy * 2.2f + ry * 5.8f,
                                      ax - fx * 2.2f - rx * 5.8f, ay - fy * 2.2f - ry * 5.8f, cCol);
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.2f, 1.0f, 0.5f, 0.7f });
        return;
    }

    if (r.typeId == InkTid::kSplitPrism) {
        // Split Parry & Optical Prism (kSplitPrism=949): Hexagonal Crystal Diamond + Twin Directional Output Nozzles!
        if (m_splitPrismTex != 0) {
            // Hand-painted Optical Split Prism + twin directional nozzles render cleanly in HDR pass (DrawPostAtmosphere)
            if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.86f, 0.30f, 0.7f });
            return;
        }
        const int mode = ((int)std::round(r.param1)) & 3;
        float d1x = 0.0f, d1y = -1.0f, d2x = 0.0f, d2y = 1.0f;
        if (mode == 1)      { d1x = -1.0f; d1y = 0.0f;  d2x = 1.0f; d2y = 0.0f; }
        else if (mode == 2) { d1x =  1.0f; d1y = 0.0f;  d2x = 0.0f; d2y = -1.0f; }
        else if (mode == 3) { d1x =  1.0f; d1y = 0.0f;  d2x = 0.0f; d2y = 1.0f; }
        const bool lit = r.mechOn || (r.mechTimer > 0.0f);
        const float pop = 1.0f + ((r.mechTimer > 0.0f) ? (std::min(1.0f, r.mechTimer / 0.26f) * 0.22f) : 0.0f);
        const float dim = std::min(w, h) * pop;
        const Color4 cMain = lit ? Color4{ 1.0f, 0.88f, 0.34f, 0.98f * a } : Color4{ 0.22f, 0.88f, 1.0f, 0.96f * a };
        if (m_lightHaloTex == 0) {
            DrawInkSoftHalo(cx, cy, dim * 0.95f, { cMain.r, cMain.g, cMain.b, (lit ? 0.38f : 0.20f) * a }, { cMain.r, cMain.g, cMain.b, 0.0f }, 14);
        }
        // Twin directional output chevron emitters showing exact 2 split directions!
        auto drawNozzle = [&](float dx, float dy) {
            const float ang = std::atan2(dy, dx) * kInkRadToDeg;
            const float nx = cx + dx * (dim * 0.50f), ny = cy + dy * (dim * 0.50f);
            const float px = -dy, py = dx;
            WinPlatform::DrawTriangle(nx + dx * 9.0f, ny + dy * 9.0f,
                                      nx - dx * 2.0f + px * 6.5f, ny - dy * 2.0f + py * 6.5f,
                                      nx - dx * 2.0f - px * 6.5f, ny - dy * 2.0f - py * 6.5f, kProjInkRim);
            WinPlatform::DrawTriangle(nx + dx * 6.8f, ny + dy * 6.8f,
                                      nx - dx * 1.0f + px * 4.4f, ny - dy * 1.0f + py * 4.4f,
                                      nx - dx * 1.0f - px * 4.4f, ny - dy * 1.0f - py * 4.4f, kSafeGold);
            WinPlatform::DrawRotatedQuad(cx + dx * (dim * 0.28f), cy + dy * (dim * 0.28f), 9.0f, 3.0f, ang, cMain);
        };
        drawNozzle(d1x, d1y);
        drawNozzle(d2x, d2y);
        // Faceted obsidian-crystal octagonal body with dark ink contour
        WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.72f, dim * 0.72f, 0.0f, kProjInkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.72f, dim * 0.72f, 45.0f, kProjInkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.56f, dim * 0.56f, 0.0f, { 0.14f, 0.22f, 0.30f, 0.98f * a });
        WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.50f, dim * 0.50f, 45.0f, cMain);
        WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.24f, dim * 0.24f, 45.0f, { 0.98f, 0.99f, 1.0f, 0.98f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.86f, 0.30f, 0.7f });
        return;
    }

    if (r.typeId == InkTid::kResonanceBell) {
        // Resonance Bronze Bell (kResonanceBell=950): Ornate Shrine Bell + Expanding Golden Sonic Shock-Ring!
        const float ringFrac = (r.mechTimer > 0.0f) ? (1.0f - std::max(0.0f, std::min(1.0f, r.mechTimer / 0.65f))) : 0.0f;
        const float swayAng = (r.mechTimer > 0.0f)
            ? (std::sin(ringFrac * 22.0f) * 18.0f * (1.0f - ringFrac))
            : (std::sin(globalTime * 2.2f + cx * 0.03f) * 2.2f);
        const float bellRad = (r.param2 > 40.0f) ? r.param2 : 185.0f;
        // Expanding golden-jade sonic resonance ring when struck (procedural fallback if m_shockRingTex == 0; HDR sprite draws in DrawPostAtmosphere)
        if (r.mechTimer > 0.0f && m_shockRingTex == 0) {
            const float curR = 16.0f + ringFrac * bellRad;
            const float fade = (1.0f - ringFrac) * a;
            constexpr int kSegs = 28;
            const float segLen = (6.2831853f * curR) / (float)kSegs + 2.5f;
            for (int si = 0; si < kSegs; ++si) {
                const float ang = ((float)si / (float)kSegs) * 6.2831853f;
                const float px = cx + std::cos(ang) * curR;
                const float py = cy + std::sin(ang) * curR;
                const float deg = ang * kInkRadToDeg + 90.0f;
                WinPlatform::DrawRotatedQuad(px, py, segLen, 7.5f, deg, { kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.26f * fade });
                WinPlatform::DrawRotatedQuad(px, py, segLen, 2.8f, deg, { 1.0f, 0.94f, 0.62f, 0.92f * fade });
            }
        }
        if (m_bellTex != 0) {
            // Hand-painted Bronze-Jade Resonance Bell renders cleanly in HDR pass (DrawPostAtmosphere)
            if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.86f, 0.28f, 0.7f });
            return;
        }
        const bool lit = (r.portalCooldown > 0.0f || r.mechTimer > 0.0f);
        if (m_lightHaloTex == 0) {
            DrawInkSoftHalo(cx, cy, 26.0f, { kSafeGold.r, kSafeGold.g, kSafeGold.b, (lit ? 0.36f : 0.18f) * a }, { kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.0f }, 12);
        }
        // Top lacquered beam hanger
        WinPlatform::DrawQuad(cx - 16.0f, sy - 2.0f, 32.0f, 5.0f, kProjInkRim);
        WinPlatform::DrawQuad(cx - 14.0f, sy - 0.5f, 28.0f, 2.2f, { 0.84f, 0.22f, 0.18f, 0.96f * a });
        WinPlatform::DrawQuad(cx - 2.0f, sy + 2.0f, 4.0f, 7.0f, kSafeGold);
        // Tilted antique bronze-jade bell body (flared trapezoid + clapper!)
        const float sa = swayAng * kInkDegToRad;
        const float cs = std::cos(sa), sn = std::sin(sa);
        auto rotBell = [&](float lx, float ly, float& ox, float& oy) {
            ox = cx + (lx * cs - ly * sn);
            oy = (sy + 6.0f) + (lx * sn + ly * cs);
        };
        float x0, y0, x1, y1, x2, y2, x3, y3;
        const Color4 bellDark{ 0.18f, 0.26f, 0.22f, 0.99f * a };
        const Color4 bellBody = lit ? Color4{ 0.96f, 0.80f, 0.30f, 0.99f * a } : Color4{ 0.34f, 0.56f, 0.44f, 0.99f * a };
        rotBell(-9.5f, 2.0f, x0, y0); rotBell(9.5f, 2.0f, x1, y1);
        rotBell(16.0f, 27.0f, x2, y2); rotBell(-16.0f, 27.0f, x3, y3);
        WinPlatform::DrawPolyQuad(x0, y0, kProjInkRim, x1, y1, kProjInkRim, x2, y2, kProjInkRim, x3, y3, kProjInkRim);
        rotBell(-7.2f, 4.0f, x0, y0); rotBell(7.2f, 4.0f, x1, y1);
        rotBell(13.2f, 24.5f, x2, y2); rotBell(-13.2f, 24.5f, x3, y3);
        WinPlatform::DrawPolyQuad(x0, y0, bellDark, x1, y1, bellBody, x2, y2, bellBody, x3, y3, bellDark);
        // Gilded resonance band & hanging golden clapper bead
        rotBell(-10.5f, 17.5f, x0, y0); rotBell(10.5f, 17.5f, x1, y1);
        rotBell(11.5f, 21.0f, x2, y2); rotBell(-11.5f, 21.0f, x3, y3);
        WinPlatform::DrawPolyQuad(x0, y0, kSafeGold, x1, y1, kSafeGold, x2, y2, kSafeGold, x3, y3, kSafeGold);
        float clX, clY; rotBell(0.0f, 28.5f, clX, clY);
        DrawInkCircleApprox(clX, clY, 7.2f, kProjInkRim);
        DrawInkCircleApprox(clX, clY, 4.6f, lit ? Color4{ 1.0f, 0.96f, 0.80f, 1.0f * a } : kSafeJade);
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.86f, 0.28f, 0.7f });
        return;
    }
}
