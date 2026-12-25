#include "game/WorldInternal.h"
using namespace WorldDetail;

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
    drawCamX += m_camPunchX;
    drawCamY += m_camPunchY;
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
                    const float slOx = std::cos(m_ink.slashAngle) * 20.0f;
                    const float slOy = std::sin(m_ink.slashAngle) * 20.0f;
                    const float slFade = std::min(1.0f, m_ink.slashTimer / std::max(0.01f, m_ink.slashDuration));
                    pushLight(m_hero.CenterX() + slOx, m_hero.CenterY() + slOy, 82.0f, 0.42f * slFade, 0.55f, 0.92f, 1.00f);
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
            } else if (m_ink.boss.bossType == 11) {
                // Boss #12 Drum Demon: rhythmic crimson-gold war drum glow synced to 120 BPM pulse
                const float beatPulse = 0.88f + 0.30f * std::pow(0.5f + 0.5f * std::sin(m_globalTime * 12.566f), 4.0f);
                pushLight(m_ink.boss.x, m_ink.boss.y - 18.0f, 235.0f * beatPulse, 1.24f * beatPulse, 1.38f, 0.42f, 0.22f);
            } else if (m_ink.boss.bossType == 12) {
                // Boss #13 Mirror Saint: luminous cyan-gold crystalline radiance
                pushLight(m_ink.boss.x, m_ink.boss.y - 22.0f, 225.0f, 1.12f, 0.42f, 1.12f, 1.32f);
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
            } else if (r.typeId == 948) {
                pushLight(r.centerX, r.centerY, 145.0f, 1.12f, 0.18f, 1.24f, 1.32f);
            } else if (r.typeId == 949) {
                pushLight(r.centerX, r.centerY, 130.0f, 1.05f, 0.42f, 1.18f, 1.38f);
            } else if (r.typeId == 950) {
                pushLight(r.centerX, r.centerY, 140.0f, 1.08f, 1.32f, 0.92f, 0.30f);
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
            ictx.heroSkidT = std::max(0.0f, std::min(1.0f, m_ink.skidTimer / 0.14f));
            ictx.heroSheatheT = std::max(0.0f, std::min(1.0f, m_ink.sheatheTimer / 0.24f));
            ictx.heroFastFallT = std::max(0.0f, std::min(1.0f, m_ink.fastFallT));
            ictx.heroWallChargeT = std::max(0.0f, std::min(1.0f, m_ink.wallChargeT));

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
        fx.inkParryFlash = m_ink.parryFlash;
        fx.inkImpactFrame = std::max(0.0f, std::min(1.0f, m_ink.impactFrameTimer / 0.065f));
        const int bgIdx = std::max(0, std::min(19, m_ink.bgIdx));
        fx.inkBgTexId = m_inkCyberBgs[bgIdx].id;
        fx.inkCyberAmount = 1.0f;
    } else {
        fx.inkMood = 0;
        fx.inkDashFlash = 0.0f;
        fx.inkParryFlash = 0.0f;
        fx.inkImpactFrame = 0.0f;
        fx.inkArtStyle = 0;
        fx.inkBgTexId = 0;
        fx.inkCyberAmount = 0.0f;
    }
    fx.scrollX = drawCamX;
    fx.scrollY = drawCamY;
    fx.viewW = worldViewW;
    fx.viewH = worldViewH;
    fx.hasOccluderMask = false;
    fx.enableRaymarchShadows = true;
    fx.enableGodRays = inkStage;
    fx.enableSSR = true;
    fx.enableCaustics = true;
    fx.enableContactAO = true;
    if (inkStage) {
        m_inkRenderLabSettings.ApplyToPostFx(fx);
    }
    fx.reflectPlaneCount = 0;

    // Collect GPU Screen-Space Planar Reflection surfaces (Cyber-Ink wet/polished ledges + Classic Water/Ice!)
    if (fx.masterEnabled && WinPlatform::IsShaderPipelineReady()) {
        if (inkStage) {
            fx.reflectPlaneCount = m_inkRenderer.CollectReflectPlanes(
                m_rects, drawCamX, drawCamY, worldViewW, worldViewH, fx.reflectPlanes, 24);
        } else if (!m_isMiniGame && !inkWash) {
            // Merge adjacent Classic Water pools (kind=1, caustics+ripple+SSR) & Ice slabs (kind=2, glossy SSR)
            struct RawSurf { float x1, y1, x2, y2; int kind; };
            RawSurf surfs[48]{};
            int nSurf = 0;
            for (const auto& r : m_rects) {
                if (!r.active || !r.visible || r.rectColor.a <= 0.05f) continue;
                int sk = 0;
                if (r.typeId == 22 || r.mech == MechType::Water) sk = 1;
                else if (r.mech == MechType::IceBlock) sk = 2;
                else continue;
                if (r.x2 < drawCamX || r.x1 > drawCamX + worldViewW || r.y2 < drawCamY || r.y1 > drawCamY + worldViewH) continue;
                if (nSurf < 48) surfs[nSurf++] = { r.x1, r.y1, r.x2, r.y2, sk };
            }
            if (nSurf > 0) {
                std::sort(surfs, surfs + nSurf, [](const RawSurf& a, const RawSurf& b) {
                    if (a.kind != b.kind) return a.kind < b.kind;
                    if (std::fabs(a.y1 - b.y1) > 2.5f) return a.y1 < b.y1;
                    return a.x1 < b.x1;
                });
                // Pass 1: merge horizontally contiguous tiles on the same row
                RawSurf hMerged[48]{};
                int nH = 0;
                for (int i = 0; i < nSurf && nH < 48; ) {
                    RawSurf cur = surfs[i++];
                    while (i < nSurf && surfs[i].kind == cur.kind &&
                           std::fabs(surfs[i].y1 - cur.y1) <= 2.5f &&
                           surfs[i].x1 <= cur.x2 + 2.5f) {
                        cur.x2 = std::max(cur.x2, surfs[i].x2);
                        cur.y2 = std::max(cur.y2, surfs[i].y2);
                        ++i;
                    }
                    hMerged[nH++] = cur;
                }
                // Pass 2: merge vertically stacked multi-row Water pools (e.g. 5x3 WaterGrid) into ONE seamless pool!
                bool used[48]{};
                int outN = 0;
                for (int i = 0; i < nH && outN < 24; ++i) {
                    if (used[i]) continue;
                    RawSurf cur = hMerged[i];
                    used[i] = true;
                    if (cur.kind == 1) {
                        bool grew = true;
                        while (grew) {
                            grew = false;
                            for (int j = i + 1; j < nH; ++j) {
                                if (used[j] || hMerged[j].kind != 1) continue;
                                if (std::fabs(hMerged[j].x1 - cur.x1) <= 4.0f &&
                                    std::fabs(hMerged[j].x2 - cur.x2) <= 4.0f &&
                                    hMerged[j].y1 <= cur.y2 + 2.5f && hMerged[j].y1 >= cur.y1 - 2.5f) {
                                    cur.y2 = std::max(cur.y2, hMerged[j].y2);
                                    used[j] = true;
                                    grew = true;
                                }
                            }
                        }
                    }
                    const float visA = std::max(cur.x1 + 1.0f, drawCamX);
                    const float visB = std::min(cur.x2 - 1.0f, drawCamX + worldViewW);
                    if (visB <= visA + 6.0f) continue;
                    const float u0 = std::max(0.0f, std::min(1.0f, (visA - drawCamX) / worldViewW));
                    const float u1 = std::max(0.0f, std::min(1.0f, (visB - drawCamX) / worldViewW));
                    const float vTop = std::max(0.0f, std::min(1.0f, (cur.y1 + 1.0f - drawCamY) / worldViewH));
                    const float vBot = std::max(0.0f, std::min(1.0f, (cur.y2 - 1.0f - drawCamY) / worldViewH));
                    if (u1 <= u0 + 0.005f || vBot <= vTop + 0.006f) continue;
                    ShaderReflectPlane& rp = fx.reflectPlanes[outN++];
                    rp.u0 = u0; rp.vTop = vTop; rp.u1 = u1; rp.vBot = vBot;
                    if (cur.kind == 1) {
                        rp.strength = 0.56f; rp.roughness = 0.26f; rp.waveScale = 1.40f; rp.kind = 1.0f;
                    } else {
                        rp.strength = 0.34f; rp.roughness = 0.12f; rp.waveScale = 0.42f; rp.kind = 2.0f;
                    }
                }
                fx.reflectPlaneCount = outN;
            }
        }
    }

    // Pass 0: Half-res R8G8 Occluder & Material Mask (1 batched draw call)
    // Powers 2D raymarched soft shadows, procedural brick-bevel normals & occluded volumetric god-rays!
    const bool needOccluder = fx.masterEnabled && WinPlatform::IsShaderPipelineReady() && (inkStage || lightsActive);
    if (needOccluder) {
        WinPlatform::SetPostFxParams(fx);
        WinPlatform::BeginOccluderPass();
        WinPlatform::SetOrthoProjection(worldViewW, worldViewH);
        if (inkStage) {
            m_inkRenderer.DrawOccluderGeometry(m_rects, drawCamX, drawCamY, worldViewW, worldViewH);
        } else {
            // Classic dark levels (Bonus 6 Only One / Dim / Deep): R=1.0 shadow blocker, G=0.0 (no stone brick normals)
            constexpr float kOccPad = 140.0f;
            const Color4 clsOcc{ 1.0f, 0.0f, 0.0f, 1.0f };
            for (const auto& r : m_rects) {
                if (!r.active || !r.visible || !r.isSolid || r.rectColor.a <= 0.25f) continue;
                if (r.kind != RectKind::Solid) continue;
                const float sx = r.x1 - drawCamX;
                const float sy = r.y1 - drawCamY;
                const float w = r.Width(), h = r.Height();
                if (w < 6.0f || h < 6.0f) continue;
                if (sx + w < -kOccPad || sx > worldViewW + kOccPad || sy + h < -kOccPad || sy > worldViewH + kOccPad) continue;
                const float topInset = std::min(2.5f, h * 0.20f);
                WinPlatform::DrawQuad(sx, sy + topInset, w, h - topInset, clsOcc);
            }
        }
        WinPlatform::EndOccluderPass();
        fx.hasOccluderMask = true;
    }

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
        // Wave R4: Tight HDR additive inner filament on Cyber-Ink active lasers & optical prism beams -> silky 3-tier Bloom!
        if (inkStage) {
            bool anyActiveLaser = false;
            for (const auto& lb : m_lasers) {
                if (lb.active && !lb.warning) { anyActiveLaser = true; break; }
            }
            if (anyActiveLaser) {
                WinPlatform::SetAdditiveBlending(true);
                for (const auto& lb : m_lasers) {
                    if (!lb.active || lb.warning) continue;
                    const float dx = lb.x2 - lb.x1, dy = lb.y2 - lb.y1;
                    const float len = std::hypot(dx, dy);
                    if (len < 1.0f) continue;
                    const float cx = (lb.x1 + lb.x2) * 0.5f - drawCamX;
                    const float cy = (lb.y1 + lb.y2) * 0.5f - drawCamY;
                    const float ang = std::atan2(dy, dx) * kRadToDeg;
                    if (lb.puzzleOptical) {
                        WinPlatform::DrawRotatedQuad(cx, cy, len, 4.2f, ang, {0.14f, 0.86f, 1.00f, 0.44f});
                        WinPlatform::DrawRotatedQuad(cx, cy, len, 2.0f, ang, {0.82f, 0.98f, 1.00f, 0.52f});
                    } else {
                        WinPlatform::DrawRotatedQuad(cx, cy, len, 5.2f, ang, {1.00f, 0.24f, 0.22f, 0.46f});
                        WinPlatform::DrawRotatedQuad(cx, cy, len, 2.2f, ang, {1.00f, 0.92f, 0.62f, 0.56f});
                    }
                }
                WinPlatform::SetAdditiveBlending(false);
            }
        }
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

    // Helper to draw poetic weather (sakura petals, mist wisps & drizzle)
    auto drawPostPoeticWeather = [&]() {
        bool hasPostPoetic = false;
        for (const auto& wp : m_weather) {
            if (wp.kind >= 4 && wp.kind <= 6) { hasPostPoetic = true; break; }
        }
        if (!hasPostPoetic) return;
        WinPlatform::SetOrthoProjection(worldViewW, worldViewH);
        for (const auto& wp : m_weather) {
            if (wp.kind == 6) {
                float a = std::min(1.0f, wp.life * 1.2f);
                float ang = std::atan2(wp.vy, wp.vx) * kRadToDeg;
                Color4 c = wp.color; c.a *= a;
                WinPlatform::DrawRotatedQuad(wp.x - drawCamX, wp.y - drawCamY, wp.len, 1.0f, ang, c);
            } else if (wp.kind == 4) {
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
    };

    // 3. 2-Stage HDR Composite: Cyber-Ink resolves into HDR compose target so terrain masonry, neon glows,
    // slashes, Boss FX & particles all participate in unified lighting, shadows, SSR & 3-tier Bloom!
    if (inkStage) {
        WinPlatform::ResolveInkSceneToHdr();
        WinPlatform::SetOrthoProjection(worldViewW, worldViewH);
        m_inkRenderer.DrawLivingEcology(drawCamX, drawCamY, worldViewW, worldViewH, m_globalTime,
                                        m_inkRenderLabSettings.livingEcology);
        m_inkRenderer.DrawPostAtmosphere(m_rects, drawCamX, drawCamY, worldViewW, worldViewH, m_globalTime, m_renderAlpha);
        m_inkRenderer.DrawDynamicRimHighlights(drawCamX, drawCamY, m_globalTime);
        if (m_inkRenderLabSettings.springWater && m_waterSim.HasPools()) {
            m_waterSim.Draw(drawCamX, drawCamY, worldViewW, worldViewH, m_globalTime, true, m_ink.mood);
        }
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
        for (const auto& cl : m_ink.cleaves) {
            const float prog = std::max(0.0f, std::min(1.0f, 1.0f - (cl.life / std::max(0.01f, cl.maxLife))));
            m_inkRenderer.DrawInkImpactCleave(cl.x, cl.y, cl.angleRad, prog, cl.heavy, drawCamX, drawCamY);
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
        for (const auto& fxItem : m_ink.bursts) {
            const float ratio = std::max(0.0f, std::min(1.0f, fxItem.life / std::max(0.01f, fxItem.maxLife)));
            const float expand = 0.55f + (1.0f - ratio) * 0.85f;
            m_inkRenderer.DrawInkBurst(fxItem.x, fxItem.y, fxItem.size * expand,
                                       fxItem.angleDeg + (1.0f - ratio) * 32.0f,
                                       ratio, fxItem.tint, drawCamX, drawCamY);
        }
        drawPostPoeticWeather();
        WinPlatform::EndHdrLightingAndCompositePass();

        // Unified subtle Xuan-paper micro-grain binds final lit scene cleanly before sharp HUD
        WinPlatform::SetOrthoProjection(worldViewW, worldViewH);
        m_inkRenderer.DrawUnifiedPaperFinish(worldViewW, worldViewH, m_globalTime);
    } else {
        if (!m_isMiniGame && m_waterSim.HasPools()) {
            WinPlatform::SetOrthoProjection(worldViewW, worldViewH);
            m_waterSim.Draw(drawCamX, drawCamY, worldViewW, worldViewH, m_globalTime, false, 0);
        }
        WinPlatform::EndScenePass();
        drawPostPoeticWeather();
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

    // Wave 5 Cyber-Ink minimalist Boss title pill & subtle hero-centered ink-ripple respawn transition
    if (inkStage && m_ink.boss.active && m_ink.boss.introTimer > 0.0f) {
        m_inkRenderer.DrawInkBossIntroCard(m_ink.boss, baseW, baseH, m_font);
    }
    if (inkStage && m_inkWipeTimer > 0.0f) {
        const float focusWX = m_hero.dead ? m_inkDeathFocusX : m_hero.CenterX();
        const float focusWY = m_hero.dead ? m_inkDeathFocusY : m_hero.CenterY();
        const float focusSX = std::max(0.0f, std::min(baseW, (focusWX - drawCamX) * camZoom));
        const float focusSY = std::max(0.0f, std::min(baseH, (focusWY - drawCamY) * camZoom));
        m_inkRenderer.DrawInkWipeTransition(GetInkWipeProgress(), baseW, baseH, focusSX, focusSY);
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
