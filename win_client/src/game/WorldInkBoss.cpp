#include "game/WorldInternal.h"
using namespace WorldDetail;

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
    if (m_ink.boss.delayedHp < (float)m_ink.boss.hp) {
        m_ink.boss.delayedHp = (float)m_ink.boss.hp;
    }
    m_ink.boss.invulnTimer = 0.0f;
    m_ink.boss.twinInvulnTimer = 0.0f;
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
        b.contactGrace = 0.22f;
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
            m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.72f);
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
    if (b.bossType == 12) {
        // Boss #13: Mirror-Blade Saint / 镜剑 (11 HP, Sky Palace Sanctum with 2 interactive Resonance Bells!)
        if (clearHazards) {
            for (int i = 0; i < 6; ++i) b.lines[i].active = false;
            for (int i = 0; i < 6; ++i) b.pillars[i].active = false;
            for (int i = 0; i < 10; ++i) b.blades[i].active = false;
            for (int i = 0; i < 4; ++i) b.waves[i].active = false;
        }
        const bool p2 = (b.hp <= 5);
        b.comboStep = 0; b.subWaveCount = 0; b.subTimer = 0.0f;
        b.vx = 0.0f; b.vy = 0.0f; b.mainLethal = false; b.twinLethal = false;
        const int numMoves = p2 ? 4 : 3;
        const int s = ((attackIdx % numMoves) + numMoves) % numMoves;
        if (s == 0) {
            b.state = InkBossState::MirrorCloneDash;
            b.stateTimer = p2 ? 0.56f : 0.66f;
        } else if (s == 1) {
            b.state = InkBossState::PrismOrbVolley;
            b.stateTimer = 0.42f;
        } else if (s == 2) {
            b.state = InkBossState::ResonantBarrier;
            b.stateTimer = 0.44f;
        } else {
            b.state = InkBossState::KaleidoPlunge;
            b.stateTimer = 0.44f;
        }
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
        if (r.typeId == InkTid::kBoss13) {
            m_ink.boss.active = true;
            m_ink.boss.bossType = 12;
            m_ink.boss.maxHp = 11;
            m_ink.boss.spawnX = r.CenterX();
            m_ink.boss.spawnY = r.CenterY();
            m_ink.boss.floorY = (r.orbitPhase > 100.0f) ? r.orbitPhase : 5080.0f;
            m_ink.boss.hoverBaseY = m_ink.boss.floorY - 118.0f;
            m_ink.boss.arenaLeft = (r.param1 > 100.0f) ? r.param1 : 4860.0f;
            m_ink.boss.arenaRight = (r.param2 > 100.0f) ? r.param2 : 5600.0f;
            m_ink.boss.ResetToSpawn();
            break;
        }
    }
    if (m_ink.boss.active) {
        m_ink.boss.delayedHp = (float)m_ink.boss.hp;
        m_ink.boss.delayedHpHold = 0.0f;
        m_ink.boss.introMaxTimer = 1.05f;
        // Skip replaying Boss intro scroll on quick death retries for zero friction
        m_ink.boss.introTimer = (m_deaths > 0) ? 0.0f : m_ink.boss.introMaxTimer;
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
    b.delayedHpHold = 0.28f;
    m_ink.combatHeat = 1.0f;
    m_ink.dashCharges = 1;
    m_ink.dashCooldown = 0.0f;

    const float kdx = hitX - m_hero.CenterX();
    const float kdy = hitY - m_hero.CenterY();
    const float klen = std::hypot(kdx, kdy);
    const float knockDirX = (klen > 4.0f) ? (kdx / klen) : std::cos(m_ink.slashAngle);
    const float knockDirY = (klen > 4.0f) ? (kdy / klen) : std::sin(m_ink.slashAngle);
    if (hitBodyB) {
        b.twinHitRecoilX = knockDirX * 11.0f;
        b.twinHitRecoilY = knockDirY * 5.0f;
    } else {
        b.hitRecoilX = knockDirX * 11.0f;
        b.hitRecoilY = knockDirY * 5.0f;
    }
    const bool isMeleeHit = (!fromParry) || (m_ink.slashTimer > 0.0f && klen < 78.0f);
    if (isMeleeHit && std::fabs(knockDirX) > 0.25f) {
        m_ink.recoilVx = -knockDirX * 155.0f;
    }

    const int phase2Threshold = b.maxHp / 2;
    const bool crossedPhase2 = (b.hp > 0) && !m_ink.bossPhase2CrackPlayed &&
                               (b.hp <= phase2Threshold || (b.bossType == 10 && (b.mainHp == 0 || b.twinHp == 0)));
    const float cleaveAng = (m_ink.slashTimer > 0.0f) ? m_ink.slashAngle : std::atan2(knockDirY, knockDirX);
    SpawnInkCleave(hitX, hitY, cleaveAng, fromParry || crossedPhase2 || b.hp <= 0);
    SpawnDirectionalInkSparks(hitX, hitY, knockDirX, knockDirY, (b.hp <= 0) ? 18 : ((fromParry || crossedPhase2) ? 14 : 11), true);
    SpawnInkDeathBloom(hitX, hitY);
    SpawnInkBurstFx(hitX, hitY, fromParry ? 68.0f : 50.0f,
                    fromParry ? Color4{ 0.14f, 0.98f, 1.0f, 1.0f } : Color4{ 1.0f, 0.34f, 0.24f, 1.0f });
    if (m_vfxEnabled || m_ink.active) {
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
        m_ink.impactFrameTimer = 0.11f;
        TriggerDirectionalPunch(knockDirX, knockDirY, 3.8f);
        TriggerShake(2.8f, 0.16f);
        WinPlatform::SetGamepadRumble(0.95f, 0.95f, 0.30f);
        float bx1 = 0.0f, by1 = 0.0f, bx2 = 0.0f, by2 = 0.0f, dieCY = b.y;
        GetInkBossHitbox(b, bx1, by1, bx2, by2, dieCY);
        SpawnInkDeathBloom(b.x, dieCY);
        SpawnInkBurstFx(b.x, dieCY, 96.0f, { 1.0f, 0.86f, 0.42f, 1.0f });
        m_ink.parryFlash = 0.55f;
        m_audio.PlaySoundEffectSpatial("ink_hit_crit", hitX, hitY, 1.0f);
        m_audio.PlaySoundEffectSpatial("ink_parry_perfect", hitX, hitY, 1.0f);
        m_audio.PlaySoundEffectSpatial("ink_boss_wave", hitX, hitY, 0.95f);
    } else {
        if (crossedPhase2) {
            if (fromParry) m_ink.parryFlash = 0.45f;
            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.062f);
            m_ink.impactFrameTimer = std::max(m_ink.impactFrameTimer, 0.055f);
            TriggerDirectionalPunch(knockDirX, knockDirY, 2.8f);
            TriggerShake(1.8f, 0.09f);
            WinPlatform::SetGamepadRumble(0.70f, 0.85f, 0.15f);
            m_audio.PlaySoundEffectSpatial("ink_hit_crit", hitX, hitY, 0.92f);
            m_audio.PlaySoundEffectSpatial("ink_hit_boss", hitX, hitY, 0.95f);
        } else if (fromParry) {
            m_ink.parryFlash = 0.38f;
            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.052f);
            TriggerDirectionalPunch(knockDirX, knockDirY, 2.2f);
            TriggerShake(1.4f, 0.08f);
            WinPlatform::SetGamepadRumble(0.56f, 0.76f, 0.12f);
            m_audio.PlaySoundEffectSpatial("ink_hit_crit", hitX, hitY, 0.92f);
            m_audio.PlaySoundEffectSpatial("ink_hit_boss", hitX, hitY, 0.95f);
        } else {
            if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.048f);
            TriggerDirectionalPunch(knockDirX, knockDirY, 2.2f);
            TriggerShake(1.4f, 0.08f);
            WinPlatform::SetGamepadRumble(0.52f, 0.72f, 0.11f);
            m_audio.PlaySoundEffectSpatial("ink_hit_boss", hitX, hitY, 0.95f);
        }
        if (crossedPhase2) {
            m_ink.bossPhase2CrackPlayed = true;
            m_audio.PlaySoundEffectSpatial("ink_boss_crack", hitX, hitY, 0.98f);
            if (m_vfxEnabled || m_ink.active) {
                const bool lightPaperMood = (m_ink.mood == 0 || m_ink.mood == 4 || m_ink.mood == 5 ||
                                             m_ink.mood == 7 || m_ink.mood == 8 || m_ink.mood == 10);
                if (!lightPaperMood) {
                    TriggerShockwave(hitX, hitY, 0.34f, 0.30f, { 1.0f, 0.42f, 0.16f, 1.0f });
                }
            }
        }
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
                m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.90f);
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
                m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.85f);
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
                m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.94f);
                b.state = InkBossState::TwinAbsorb;
                b.stateTimer = 0.96f;
                b.comboStep = 0;
            }
        } else if (b.bossType == 11) {
            if (fromParry) {
                for (int i = 0; i < 6; ++i) b.lines[i].active = false;
                b.state = InkBossState::Stagger;
                b.stateTimer = std::max(b.stateTimer, 0.55f);
                b.comboStep = 0;
                b.mainLethal = false;
                b.vx = (m_hero.CenterX() < b.x) ? 68.0f : -68.0f;
                b.vy = 0.0f;
            }
        } else if (b.bossType == 12) {
            if (fromParry) {
                for (int i = 0; i < 6; ++i) b.lines[i].active = false;
                b.twinActive = false;
                b.mainLethal = false;
                b.twinLethal = false;
                b.state = InkBossState::Stagger;
                b.stateTimer = std::max(b.stateTimer, 0.55f);
                b.vx = (m_hero.CenterX() < b.x) ? 64.0f : -64.0f;
                b.vy = 0.0f;
            }
        } else if (fromParry || b.state == InkBossState::IaiDash || b.state == InkBossState::IaiTelegraph) {
            b.state = InkBossState::Stagger;
            b.stateTimer = 0.48f;
            b.vx = (m_hero.CenterX() < b.x) ? 90.0f : -90.0f;
            b.vy = 0.0f;
            b.y = b.floorY;
        }
        m_audio.PlaySoundEffectSpatial(fromParry ? "ink_parry_perfect" : "ink_break", hitX, hitY, 0.98f);
        if (fromParry) m_audio.PlaySoundEffectSpatial("ink_break", hitX, hitY, 0.78f);
    }
    return true;
}

void World::UpdateInkBoss(float dt) {
    InkBossState& b = m_ink.boss;
    if (!b.active) return;

    if (b.introTimer > 0.0f) {
        b.introTimer = std::max(0.0f, b.introTimer - dt);
    }
    if (b.delayedHpHold > 0.0f) {
        b.delayedHpHold = std::max(0.0f, b.delayedHpHold - dt);
    } else if (b.delayedHp > (float)b.hp) {
        const float drainSpeed = std::max(2.6f, (b.delayedHp - (float)b.hp) * 5.5f);
        b.delayedHp = std::max((float)b.hp, b.delayedHp - drainSpeed * dt);
    } else {
        b.delayedHp = (float)b.hp;
    }

    if (b.invulnTimer > 0.0f) b.invulnTimer = std::max(0.0f, b.invulnTimer - dt);
    if (b.hitFlashTimer > 0.0f) b.hitFlashTimer = std::max(0.0f, b.hitFlashTimer - dt);
    if (b.twinInvulnTimer > 0.0f) b.twinInvulnTimer = std::max(0.0f, b.twinInvulnTimer - dt);
    if (b.twinHitFlashTimer > 0.0f) b.twinHitFlashTimer = std::max(0.0f, b.twinHitFlashTimer - dt);
    if (b.contactGrace > 0.0f) b.contactGrace = std::max(0.0f, b.contactGrace - dt);
    const float recoilDecay = std::exp(-20.0f * dt);
    b.hitRecoilX *= recoilDecay;
    b.hitRecoilY *= recoilDecay;
    b.twinHitRecoilX *= recoilDecay;
    b.twinHitRecoilY *= recoilDecay;
    if (std::fabs(b.hitRecoilX) < 0.05f) b.hitRecoilX = 0.0f;
    if (std::fabs(b.hitRecoilY) < 0.05f) b.hitRecoilY = 0.0f;
    if (std::fabs(b.twinHitRecoilX) < 0.05f) b.twinHitRecoilX = 0.0f;
    if (std::fabs(b.twinHitRecoilY) < 0.05f) b.twinHitRecoilY = 0.0f;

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
        const float age = sw.maxLife - sw.life;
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

    // Advance hazard wire/whip lines (for Boss #11 Twins & Boss #12 Drum, lines are pure sightline telegraphs;
    // Boss #13 Mirror controls its own lines[0..3].lethal transitions explicitly!)
    for (int i = 0; i < 6; ++i) {
        InkBossHazardLine& ln = b.lines[i];
        if (!ln.active) continue;
        ln.timer -= dt;
        if (b.bossType == 10 || b.bossType == 11) {
            if (ln.timer <= 0.0f) ln.active = false;
            continue;
        }
        if (!ln.lethal) {
            if (b.bossType == 12) {
                continue;
            }
            if (ln.timer <= 0.0f) {
                ln.lethal = true;
                const float lethalDur = (b.bossType == 9) ? 0.78f
                                      : ((b.bossType == 7) ? 0.38f : ((b.bossType == 5) ? 0.34f : 0.30f));
                ln.maxTimer = lethalDur;
                ln.timer = lethalDur;
                m_audio.PlaySoundEffectSpatial(b.bossType == 9 ? "ink_boss_wave" : "ink_slash", b.x, b.y, 0.78f);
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
                m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.68f);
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
                    m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.45f);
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
                    m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.65f);
                    if (isJade) {
                        int activeWaves = 0;
                        for (int wi = 0; wi < 4; ++wi) if (b.waves[wi].active) activeWaves++;
                        if (activeWaves == 0) {
                            for (int wd = -1; wd <= 1; wd += 2) {
                                for (int wi = 0; wi < 4; ++wi) {
                                    if (b.waves[wi].active) continue;
                                    b.waves[wi] = InkShockwave{ true, bl.x, b.floorY, (float)wd * 230.0f, 2.6f, 2.6f };
                                    break;
                                }
                            }
                        } else if (activeWaves < 2) {
                            const float wd = (m_hero.CenterX() >= bl.x) ? 1.0f : -1.0f;
                            for (int wi = 0; wi < 4; ++wi) {
                                if (b.waves[wi].active) continue;
                                b.waves[wi] = InkShockwave{ true, bl.x, b.floorY, wd * 230.0f, 2.6f, 2.6f };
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
                    m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.36f);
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
                        SpawnInkBurstFx(bl.x, bl.y - 24.0f, 40.0f, { 1.0f, 0.84f, 0.28f, 0.82f });
                        m_ink.parryFlash = 0.45f;
                        if (m_hitstopEnabled) m_hitstopTimer = std::max(m_hitstopTimer, 0.048f);
                        m_audio.PlaySoundEffectSpatial("ink_parry_perfect", b.x, b.y, 1.0f);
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
                m_audio.PlaySoundEffectSpatial("ink_break", b.x, b.y, 0.72f);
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
                    if (bl.rallyCount == 1) m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.78f);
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
                        m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.92f);
                        m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.90f);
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
            // Pollen Orb (Boss #9 P2 undulating left) & Aimed Energy Orbs (Boss #12 Drum / Boss #13 Mirror)
            bl.timer -= dt;
            const float age = bl.maxTimer - bl.timer;
            if (!bl.reflected) {
                bl.x += bl.vx * dt;
                if (b.bossType == 11 || b.bossType == 12) {
                    bl.y += bl.vy * dt;
                } else {
                    bl.y = bl.originY + std::sin(age * 4.5f) * 18.0f;
                }
                if (age >= 0.14f && heroVuln &&
                    Overlaps(bl.x - 10.0f, bl.y - 10.0f, bl.x + 10.0f, bl.y + 10.0f,
                             m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                    KillHero("ink_death", 1);
                }
                const bool outOfBounds = (bl.x < b.arenaLeft - 40.0f) ||
                    ((b.bossType == 11 || b.bossType == 12) &&
                     (bl.x > b.arenaRight + 40.0f || bl.y > b.floorY + 20.0f || bl.y < b.floorY - 340.0f));
                if (bl.timer <= 0.0f || outOfBounds) {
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
                        m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.50f);
                    } else {
                        SpawnInkBurstFx(bl.x, b.floorY - 8.0f, 44.0f, { 1.0f, 0.42f, 0.18f, 0.96f });
                        m_audio.PlaySoundEffectSpatial("ink_break", b.x, b.y, 0.62f);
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
                        m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.48f);
                    }
                } else {
                    bl.y = b.floorY - 16.0f;
                    if (age >= 0.62f) {
                        bl.falling = true;
                        bl.maxTimer = 4.4f;
                        bl.timer = 4.4f;
                        m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.56f);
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
                            m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.78f);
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
                    m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.56f);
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
                        m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.72f);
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
                        m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.84f);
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
                        m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.92f);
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
                        m_audio.PlaySoundEffectSpatial("ink_jump", b.x, b.y, 0.88f);
                    }
                } else {
                    b.stateTimer -= dt;
                    const float u = std::max(0.0f, std::min(1.0f, 1.0f - b.stateTimer / 0.58f));
                    b.x = b.iaiStartX + (b.targetX - b.iaiStartX) * u;
                    b.y = b.floorY - 118.0f * 4.0f * u * (1.0f - u);
                    if (b.stateTimer <= 0.0f) {
                        b.y = b.floorY;
                        SpawnInkLandBlot(b.x, b.floorY, true);
                        m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.68f);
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
                        m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.90f);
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
                        m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.72f);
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
                    m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.90f);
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
                    m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.58f);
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
                        m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.92f);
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
                        m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.95f);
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
        if (heroVuln && b.state != InkBossState::Stagger && b.invulnTimer <= 0.0f && b.contactGrace <= 0.0f) {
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
                m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.72f);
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
                    m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.78f);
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
                    m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.72f);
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
                    m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.94f);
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
                    m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.90f);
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
                    m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.95f);
                }
                break;
            case InkBossState::StarBurstSlam:
                b.y = std::min(b.floorY, b.y + b.vy * dt);
                if (b.y >= b.floorY) {
                    SpawnInkLandBlot(b.x, b.floorY, true);
                    m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.92f);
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
                        m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.72f);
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
                        m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.72f);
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
                    m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.90f);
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
                    m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.82f);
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
                    m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.52f);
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
                        m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.88f);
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
                    m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.85f);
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
                        m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.86f);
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
                        m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.65f);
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
                        m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.90f);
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
                        m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.85f);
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
                                b.waves[wi] = InkShockwave{ true, b.x, b.floorY, (float)wd * 200.0f, 2.6f, 2.6f };
                                break;
                            }
                        }
                        m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.84f);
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
                        m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.86f);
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
                        m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.65f);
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
                    m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.82f);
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
                            m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.82f);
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
                            m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.88f);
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
                        m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.88f);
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
                        m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.80f);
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
            m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.90f);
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
                    m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.92f);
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
                        m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.90f);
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
                    m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.88f);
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
                    m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.88f);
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
                        m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.78f);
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
                        m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.80f);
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
            m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.94f);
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
                        m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.80f);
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
                        m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.72f);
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
                        m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.76f);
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
                        m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.72f);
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
                        m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.78f);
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
                        m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.92f);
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
                        m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.88f);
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
                        m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.78f);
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
            m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.72f);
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
            m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.84f);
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
                        m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.72f);
                    }
                } else if (b.comboStep == 1) {
                    b.subTimer += dt;
                    // Staggered cyan sightline locks 0.18s into telegraph so player reads both lanes cleanly!
                    if (b.subTimer >= 0.18f && !b.lines[1].active) {
                        b.twinTargetX = std::max(b.arenaLeft + 62.0f, std::min(b.arenaRight - 62.0f, hcx));
                        b.twinTargetY = b.floorY - 18.0f;
                        b.twinFacingRight = (b.twinTargetX >= b.twinX);
                        setLine(1, b.twinX, b.twinY, b.twinTargetX, b.twinTargetY, 0.66f);
                        m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.56f);
                    }
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 2;
                        b.subTimer = 0.0f;
                        b.twinBeatPhase = 0; // bit 1 = A done, bit 2 = B launched, bit 4 = B done
                        b.mainLethal = true;
                        b.twinLethal = false;
                        b.lines[0].active = false;
                        m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.92f);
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
                        m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.88f);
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
                            m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.65f);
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
                        m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.78f);
                    }
                } else if (b.comboStep == 1) {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 2;
                        b.subTimer = 0.0f;
                        b.mainLethal = true;
                        b.twinLethal = true;
                        b.lines[0].active = false; b.lines[1].active = false;
                        m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.94f);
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
                        m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.92f);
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
                        m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.74f);
                    }
                } else if (b.comboStep == 1) {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 2;
                        b.subTimer = 0.0f;
                        b.twinBeatPhase = 0;
                        b.twinLethal = true;
                        b.lines[1].active = false;
                        m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.86f);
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
                            m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.78f);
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
                        m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.72f);
                    }
                } else if (b.comboStep == 2) {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 3;
                        b.subTimer = 0.0f;
                        b.mainLethal = true;
                        b.lines[0].active = false;
                        m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.90f);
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
                    m_audio.PlaySoundEffectSpatial("ink_parry", b.x, b.y, 1.0f);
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
                        m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.78f);
                    } else if (b.comboStep == 1 || b.comboStep == 3) {
                        b.stateTimer -= dt;
                        if (b.stateTimer <= 0.0f) {
                            b.comboStep++;
                            b.subTimer = 0.0f;
                            b.mainLethal = true;
                            b.lines[0].active = false;
                            m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.96f);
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
                                m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.72f);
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
                        m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.80f);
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
                            m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.66f);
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
                            m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.92f);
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
                            m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.70f);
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
        // Stage 38: Rhythm Drum-Fiend / 鼓魔 (10 HP, strict 120 BPM = 0.50s/beat audio-clock locked rhythm showdown!)
        constexpr float kBeatSec = 0.50f;
        constexpr float kBossBpm = 120.0f;
        const bool p2 = (b.hp <= 5);
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;

        int audioBeatIdx = 0;
        float audioBeatPhase = 0.0f;
        float downbeatPulse = 0.0f;
        const bool audioSynced =
            (m_audio.GetCurrentMusic() == "ink_bgm_drum_boss") &&
            m_audio.GetMusicBeatInfo(kBossBpm, audioBeatIdx, audioBeatPhase, downbeatPulse);

        int curBeat = 0;
        bool beatTick = false;
        if (audioSynced) {
            b.beatClock = ((float)audioBeatIdx + audioBeatPhase) * kBeatSec;
            curBeat = audioBeatIdx;
            if (b.lastBeatIdx < 0) {
                b.lastBeatIdx = audioBeatIdx;
                beatTick = (audioBeatPhase <= 0.14f);
            } else {
                beatTick = (audioBeatIdx != b.lastBeatIdx);
                if (beatTick) b.lastBeatIdx = audioBeatIdx;
            }
        } else {
            // Seamless deterministic fallback when BGM is muted/paused or headless
            b.beatClock += dt;
            curBeat = (int)std::floor(b.beatClock / kBeatSec);
            const float fallbackPhase = std::fmod(b.beatClock, kBeatSec) / kBeatSec;
            downbeatPulse = std::exp(-fallbackPhase * 7.5f) * (((curBeat & 3) == 0) ? 1.0f : 0.78f);
            beatTick = (curBeat != b.lastBeatIdx);
            if (beatTick) b.lastBeatIdx = curBeat;
        }

        // Modulate rhythmic shock-pulse continuously with live m_audioBassSmooth + downbeatPulse
        b.beatPulse = std::max(0.0f, b.beatPulse - dt * 3.8f);
        const float bassBoost = std::max(0.0f, std::min(1.0f, m_audioBassSmooth));
        const float livePulse = std::min(1.0f, downbeatPulse * (0.74f + 0.34f * bassBoost) + bassBoost * 0.22f);
        b.beatPulse = std::max(b.beatPulse, livePulse);

        if (beatTick) {
            const int beatInBar = curBeat & 3;
            const bool heavyDownbeat = (beatInBar == 0) || (p2 && beatInBar == 2);
            b.beatPulse = std::min(1.0f, (heavyDownbeat ? 0.92f : 0.78f) + 0.20f * bassBoost + 0.12f * downbeatPulse);
            // Subtle arena shockwave breathing in exact unison with Taiko downbeats & live bass
            if (heavyDownbeat && (m_vfxEnabled || m_ink.active) && m_shockTimer <= 0.02f) {
                const float shockStr = (p2 ? 0.17f : 0.12f) + 0.12f * bassBoost + 0.06f * downbeatPulse;
                TriggerShockwave(b.x, b.y, shockStr, 0.24f,
                                 p2 ? Color4{ 1.0f, 0.34f, 0.24f, 1.0f } : Color4{ 0.98f, 0.78f, 0.24f, 1.0f });
            }
            // Synthesized percussion cues when Taiko BGM is muted/headless so rhythm remains readable
            if (!audioSynced) {
                if ((beatInBar & 1) == 0) m_audio.PlaySoundEffectSpatial("ink_land_stone", b.x, b.y, 0.56f);
                else                      m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.36f);
            }
        }

        auto spawnDrumOrb = [&](float sx, float sy, bool parryable, float spd) {
            const int bi = AllocBossBlade(b, 12);
            InkBossBlade& bl = b.blades[bi];
            bl = InkBossBlade{};
            bl.active = true; bl.falling = true; bl.parryable = parryable; bl.reflected = false;
            bl.kind = 12; bl.rallyCount = parryable ? 1 : 0;
            bl.x = sx; bl.y = sy; bl.originX = sx; bl.originY = sy;
            const float dx = hcx - sx, dy = hcy - sy;
            const float d = std::max(1.0f, std::hypot(dx, dy));
            bl.vx = (dx / d) * spd;
            bl.vy = (dy / d) * spd;
            bl.radius = 12.0f; bl.maxTimer = 3.2f; bl.timer = 3.2f;
            SpawnInkBurstFx(sx, sy, 36.0f, parryable ? Color4{ 0.16f, 0.80f, 1.0f, 0.96f } : Color4{ 0.96f, 0.18f, 0.28f, 0.96f });
            m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.72f);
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
                if (beatTick) {
                    b.comboStep++;
                    if (b.comboStep >= (audioSynced ? 2 : 3)) {
                        StartInkBossMove(b.attackIndex++, false);
                    }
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
                        m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.65f);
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
                        m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.90f);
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

    if (b.bossType == 12) {
        // Boss #13: Mirror-Blade Saint / 镜剑 (11 HP, Ivory Sky Palace Sanctum — 100% telegraphed, bell-counterable!)
        const bool p2 = (b.hp <= 5);
        const float midX = (b.arenaLeft + b.arenaRight) * 0.5f;

        // Decay afterimages
        for (int k = 0; k < 3; ++k) {
            b.afterAlpha[k] = std::max(0.0f, b.afterAlpha[k] - dt * 3.0f);
            b.twinAfterAlpha[k] = std::max(0.0f, b.twinAfterAlpha[k] - dt * 3.0f);
        }
        auto pushMainAfter = [&]() {
            for (int k = 2; k > 0; --k) { b.afterX[k] = b.afterX[k - 1]; b.afterY[k] = b.afterY[k - 1]; b.afterAlpha[k] = b.afterAlpha[k - 1]; }
            b.afterX[0] = b.x; b.afterY[0] = b.y; b.afterAlpha[0] = 0.85f;
        };
        auto pushMirrorAfter = [&]() {
            for (int k = 2; k > 0; --k) { b.twinAfterX[k] = b.twinAfterX[k - 1]; b.twinAfterY[k] = b.twinAfterY[k - 1]; b.twinAfterAlpha[k] = b.twinAfterAlpha[k - 1]; }
            b.twinAfterX[0] = b.twinX; b.twinAfterY[0] = b.twinY; b.twinAfterAlpha[0] = 0.78f;
        };
        auto spawnMirrorOrb = [&](float ox, float oy, bool parryable, float spd) {
            const int bi = AllocBossBlade(b, 12);
            auto& bl = b.blades[bi];
            bl = InkBossBlade{};
            bl.active = true; bl.falling = true; bl.kind = 12;
            bl.parryable = parryable; bl.rallyCount = parryable ? 1 : 0;
            bl.x = ox; bl.y = oy; bl.originX = ox; bl.originY = oy;
            const float ang = std::atan2((hcy - 8.0f) - oy, hcx - ox);
            bl.vx = std::cos(ang) * spd;
            bl.vy = std::sin(ang) * spd;
            bl.radius = 12.5f;
            bl.maxTimer = 3.8f; bl.timer = 3.8f;
            SpawnInkBurstFx(ox, oy, 42.0f, parryable ? Color4{ 0.12f, 0.72f, 1.0f, 1.0f } : Color4{ 0.96f, 0.22f, 0.28f, 1.0f });
            m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.78f);
        };

        switch (b.state) {
            case InkBossState::Idle:
                b.twinActive = false; b.mainLethal = false; b.twinLethal = false;
                b.facingRight = (hcx >= b.x);
                moveBossToward(b.x, b.y, b.spawnX, b.hoverBaseY + std::sin(m_physTime * 2.6f) * 8.0f, 220.0f, dt);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) StartInkBossMove(b.attackIndex++, false);
                break;

            case InkBossState::MirrorCloneDash: {
                // Step 0: Glide smoothly to left/right flank while manifesting translucent Cyan Mirror Clone on opposite side + dual dash telegraph lines!
                const bool startRight = ((b.attackIndex & 1) == 0);
                const float realStartX = startRight ? (b.arenaRight - 66.0f) : (b.arenaLeft + 66.0f);
                const float realEndX   = startRight ? (b.arenaLeft + 66.0f)  : (b.arenaRight - 66.0f);
                const float mirStartX  = realEndX;
                const float mirEndX    = realStartX;
                const float realY = b.floorY - 28.0f;
                const float mirY  = b.floorY - 88.0f;
                if (b.comboStep == 0) {
                    moveBossToward(b.x, b.y, realStartX, realY, 540.0f, dt);
                    b.twinActive = true;
                    b.twinX = mirStartX; b.twinY = mirY;
                    b.facingRight = !startRight;
                    b.twinFacingRight = startRight;
                    b.mainLethal = false; b.twinLethal = false;
                    // Draw clear dual warning rails via lines[0] & lines[1]
                    b.lines[0].active = true; b.lines[0].lethal = false;
                    b.lines[0].x1 = realStartX; b.lines[0].y1 = realY;
                    b.lines[0].x2 = realEndX;   b.lines[0].y2 = realY;
                    b.lines[0].maxTimer = 0.62f; b.lines[0].timer = std::max(0.05f, b.stateTimer);
                    b.lines[1].active = true; b.lines[1].lethal = false;
                    b.lines[1].x1 = mirStartX; b.lines[1].y1 = mirY;
                    b.lines[1].x2 = mirEndX;   b.lines[1].y2 = mirY;
                    b.lines[1].maxTimer = 0.62f; b.lines[1].timer = std::max(0.05f, b.stateTimer);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.lines[0].active = false; b.lines[1].active = false;
                        b.comboStep = 1;
                        b.stateTimer = p2 ? 0.56f : 0.66f;
                        b.subTimer = 0.0f;
                        b.mainLethal = true; b.twinLethal = true;
                        m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.96f);
                    }
                } else {
                    const float dur = p2 ? 0.56f : 0.66f;
                    b.stateTimer -= dt;
                    const float u = std::max(0.0f, std::min(1.0f, 1.0f - b.stateTimer / dur));
                    const float ease = u * u * (3.0f - 2.0f * u);
                    b.x = realStartX + (realEndX - realStartX) * ease;
                    b.y = realY;
                    b.twinX = mirStartX + (mirEndX - mirStartX) * ease;
                    b.twinY = mirY;
                    b.subTimer += dt;
                    if (b.subTimer >= 0.05f) { b.subTimer = 0.0f; pushMainAfter(); pushMirrorAfter(); }
                    if (b.stateTimer <= 0.0f) {
                        b.twinActive = false; b.mainLethal = false; b.twinLethal = false;
                        b.state = InkBossState::Recover;
                        b.stateTimer = p2 ? 0.80f : 1.05f;
                    }
                }
                break;
            }

            case InkBossState::PrismOrbVolley: {
                // Smoothly ascend to upper flank, unleash 3 (P2: 4) parryable Cobalt-Blue mirror orbs!
                b.twinActive = false; b.mainLethal = false; b.twinLethal = false;
                b.facingRight = (hcx >= b.x);
                const float hx = (hcx < midX) ? (b.arenaRight - 148.0f) : (b.arenaLeft + 148.0f);
                const float hy = b.floorY - 124.0f + std::sin(m_physTime * 4.0f) * 10.0f;
                moveBossToward(b.x, b.y, hx, hy, 320.0f, dt);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) {
                    const int maxShots = p2 ? 4 : 3;
                    if (b.comboStep < maxShots) {
                        const bool isParry = (!p2 || b.comboStep != 1);
                        spawnMirrorOrb(b.x, b.y, isParry, p2 ? 255.0f : 225.0f);
                        b.comboStep++;
                        b.stateTimer = p2 ? 0.48f : 0.58f;
                    } else {
                        b.state = InkBossState::Recover;
                        b.stateTimer = p2 ? 0.82f : 1.05f;
                    }
                }
                break;
            }

            case InkBossState::ResonantBarrier: {
                // Step 0: Glide to arena center-high; Step 1: 4 rotating radial laser blades (0.72s warning -> 1.45s live!)
                // Ringing either Arena Resonance Bell shatters this stance immediately for a big stagger punish!
                b.twinActive = false; b.mainLethal = false; b.twinLethal = false;
                const float cx = midX, cy = b.floorY - 124.0f;
                moveBossToward(b.x, b.y, cx, cy, 360.0f, dt);
                if (b.comboStep == 0) {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 1;
                        b.laserAngle = 0.0f;
                        b.stateTimer = 0.72f;
                        for (int k = 0; k < 4; ++k) {
                            const float a = (float)k * (kPi * 0.5f);
                            b.lines[k].active = true; b.lines[k].lethal = false;
                            b.lines[k].x1 = b.x; b.lines[k].y1 = b.y;
                            b.lines[k].x2 = b.x + std::cos(a) * 440.0f;
                            b.lines[k].y2 = b.y + std::sin(a) * 440.0f;
                            b.lines[k].maxTimer = 0.72f; b.lines[k].timer = 0.72f;
                        }
                        m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.82f);
                    }
                } else {
                    const float rotSpd = (b.comboStep == 1) ? 0.14f : (p2 ? 0.58f : 0.44f);
                    b.laserAngle += rotSpd * dt;
                    for (int k = 0; k < 4; ++k) {
                        const float a = b.laserAngle + (float)k * (kPi * 0.5f);
                        b.lines[k].x1 = b.x; b.lines[k].y1 = b.y;
                        b.lines[k].x2 = b.x + std::cos(a) * 440.0f;
                        b.lines[k].y2 = b.y + std::sin(a) * 440.0f;
                    }
                    b.stateTimer -= dt;
                    if (b.comboStep == 1 && b.stateTimer <= 0.0f) {
                        b.comboStep = 2;
                        b.stateTimer = p2 ? 1.55f : 1.35f;
                        for (int k = 0; k < 4; ++k) {
                            b.lines[k].lethal = true;
                            b.lines[k].maxTimer = b.stateTimer;
                            b.lines[k].timer = b.stateTimer;
                        }
                        m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.90f);
                    } else if (b.comboStep == 2 && b.stateTimer <= 0.0f) {
                        for (int k = 0; k < 4; ++k) b.lines[k].active = false;
                        b.state = InkBossState::Recover;
                        b.stateTimer = p2 ? 0.85f : 1.05f;
                    }
                }
                break;
            }

            case InkBossState::KaleidoPlunge: {
                // P2 Signature: marks 3 vertical mirror-shard columns (0.60s warning -> lethal) then slams down into twin shockwaves!
                b.twinActive = false; b.twinLethal = false;
                if (b.comboStep == 0) {
                    const float tx = std::max(b.arenaLeft + 96.0f, std::min(b.arenaRight - 96.0f, hcx));
                    moveBossToward(b.x, b.y, tx, b.floorY - 172.0f, 380.0f, dt);
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 1;
                        b.targetX = b.x;
                        b.stateTimer = 0.58f;
                        const float cols[3] = {
                            std::max(b.arenaLeft + 54.0f, b.targetX - 150.0f),
                            b.targetX,
                            std::min(b.arenaRight - 54.0f, b.targetX + 150.0f)
                        };
                        for (int ci = 0; ci < 3; ++ci) {
                            b.pillars[ci] = InkBossPillar{};
                            b.pillars[ci].active = true; b.pillars[ci].lethal = false;
                            b.pillars[ci].x = cols[ci]; b.pillars[ci].halfW = 20.0f;
                            b.pillars[ci].floorY = b.floorY; b.pillars[ci].height = 240.0f;
                            b.pillars[ci].maxTimer = 0.58f; b.pillars[ci].timer = 0.58f;
                        }
                        m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.80f);
                    }
                } else if (b.comboStep == 1) {
                    b.stateTimer -= dt;
                    if (b.stateTimer <= 0.0f) {
                        b.comboStep = 2;
                        b.vy = 680.0f;
                        b.mainLethal = true;
                        m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.94f);
                    }
                } else {
                    b.y += b.vy * dt;
                    b.subTimer += dt;
                    if (b.subTimer >= 0.04f) { b.subTimer = 0.0f; pushMainAfter(); }
                    if (b.y >= b.floorY - 26.0f) {
                        b.y = b.floorY - 26.0f; b.vy = 0.0f; b.mainLethal = false;
                        int spawned = 0;
                        for (int i = 0; i < 4 && spawned < 2; ++i) {
                            if (b.waves[i].active) continue;
                            const float d = (spawned == 0) ? -1.0f : 1.0f;
                            b.waves[i].active = true; b.waves[i].x = b.x + d * 18.0f; b.waves[i].y = b.floorY;
                            b.waves[i].vx = d * 260.0f; b.waves[i].maxLife = 1.7f; b.waves[i].life = 1.7f;
                            spawned++;
                        }
                        SpawnInkLandBlot(b.x, b.floorY, true);
                        if (m_vfxEnabled || m_ink.active) TriggerShockwave(b.x, b.floorY - 12.0f, 0.34f, 0.28f, { 0.24f, 0.92f, 1.0f, 1.0f });
                        m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.96f);
                        b.state = InkBossState::Recover;
                        b.stateTimer = 1.05f;
                    }
                }
                break;
            }

            case InkBossState::Recover:
                b.twinActive = false; b.mainLethal = false; b.twinLethal = false;
                b.facingRight = (hcx >= b.x);
                moveBossToward(b.x, b.y, b.x, b.floorY - 68.0f + std::sin(m_physTime * 3.5f) * 5.0f, 240.0f, dt);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) StartInkBossMove(b.attackIndex++, false);
                break;

            case InkBossState::Stagger:
                b.twinActive = false; b.mainLethal = false; b.twinLethal = false;
                // Drops right into comfortable grounded melee punish height when stunned by Resonance Bell!
                moveBossToward(b.x, b.y, b.x, b.floorY - 34.0f, 360.0f, dt);
                b.stateTimer -= dt;
                if (b.stateTimer <= 0.0f) StartInkBossMove(b.attackIndex++, false);
                break;

            default:
                b.state = InkBossState::Idle;
                b.stateTimer = 0.65f;
                break;
        }

        if (heroVuln && b.state != InkBossState::Stagger && b.invulnTimer <= 0.0f) {
            const float pad = b.mainLethal ? 3.0f : 8.0f;
            if (Overlaps(b.x - 24.0f + pad, b.y - 28.0f + pad, b.x + 24.0f - pad, b.y + 24.0f - pad,
                         m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                KillHero("ink_death", 1);
            } else if (b.twinActive && b.twinLethal &&
                       Overlaps(b.twinX - 20.0f, b.twinY - 22.0f, b.twinX + 20.0f, b.twinY + 20.0f,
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
                m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.62f);
            } else if (moveSel == 1) {
                const bool heroLeft = (heroCX < midX);
                b.laserSweepStart = heroLeft ? 2.40f : 0.74f;
                b.laserSweepEnd   = heroLeft ? 0.74f : 2.40f;
                b.laserAngle = b.laserSweepStart;
                b.state = InkBossState::LaserTelegraph;
                b.stateTimer = phase2 ? 0.52f : 0.65f;
                m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.68f);
            } else {
                b.leapTargetX = std::max(b.arenaLeft + 56.0f, std::min(b.arenaRight - 56.0f, heroCX));
                b.state = InkBossState::DiveTelegraph;
                b.stateTimer = phase2 ? 0.46f : 0.55f;
                m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.58f);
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
                    m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.72f);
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
                    m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.78f);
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
                if (!m_hero.dead && !m_levelComplete && m_hero.invulnTimer <= 0.0f && !IsInkDashInvuln() &&
                    SegmentHitsBox(ox, oy, ex, ey,
                                   m_hero.x1 + 2.0f, m_hero.y1 + 2.0f, m_hero.x2 - 2.0f, m_hero.y2 - 2.0f)) {
                    KillHero("death_electric", 2);
                }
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
                    m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.92f);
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
            m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.58f);
        } else if (moveSel == 1) {
            // Move 2: 召朱砂墨弹 (Cinnabar Orb Barrage — parry back to break seal!)
            b.y = b.floorY;
            b.state = InkBossState::OrbTelegraph;
            b.stateTimer = 0.44f / spdMul;
            b.orbsRemaining = (phase >= 3) ? 3 : ((phase >= 1) ? 2 : 1);
            b.orbShotTimer = 0.0f;
            m_audio.PlaySoundEffectSpatial("ink_lantern", b.x, b.y, 0.62f);
        } else {
            // Move 3: 跃空震地墨浪 (Leap Slam & Dual Ink Shockwaves)
            b.state = InkBossState::LeapRise;
            b.stateTimer = 0.36f / spdMul;
            b.leapTargetX = std::max(b.arenaLeft + 52.0f, std::min(b.arenaRight - 52.0f, heroCX));
            m_audio.PlaySoundEffectSpatial("ink_jump", b.x, b.y, 0.85f);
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
                m_audio.PlaySoundEffectSpatial("ink_dash", b.x, b.y, 0.96f);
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
                m_audio.PlaySoundEffectSpatial("ink_slash", b.x, b.y, 0.72f);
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
                m_audio.PlaySoundEffectSpatial("ink_clash", b.x, b.y, 0.62f);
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
                if (m_vfxEnabled || m_ink.active) {
                    TriggerShockwave(b.x, b.floorY - 10.0f, 0.30f, 0.25f, { 0.94f, 0.24f, 0.14f, 1.0f });
                }
                m_audio.PlaySoundEffectSpatial("ink_boss_wave", b.x, b.y, 0.96f);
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
    m_ink.combatHeat = std::max(0.0f, m_ink.combatHeat - 0.32f * dt);
    float target = 0.0f;
    bool bossActive = false;
    if (!m_hero.dead && !m_levelComplete) {
        if (m_ink.boss.active && m_ink.boss.state != InkBossState::Dying) {
            bossActive = true;
            const bool bossPhase2 = m_ink.bossRushActive ||
                                    (m_ink.boss.hp <= m_ink.boss.maxHp / 2) ||
                                    (m_ink.boss.bossType == 10 && (m_ink.boss.mainHp <= 0 || m_ink.boss.twinHp <= 0));
            target = bossPhase2 ? 0.95f : 0.52f;
        } else {
            // Calm parkour/puzzle stays at 0.0f; fast dash/boost-ring/pogo chains gently swell up to 0.28f
            target = std::min(0.28f, m_ink.combatHeat * 0.34f);
            const float hcx = m_hero.CenterX();
            const float hcy = m_hero.CenterY();
            for (size_t idx : m_triggerIndices) {
                const GameRect& r = m_rects[idx];
                if (!r.active) continue;
                if (r.typeId == 195 && r.chasingAwake) {
                    target = std::max(target, 0.28f);
                } else if (r.typeId == 902) {
                    const float d = std::hypot(r.centerX - hcx, r.centerY - hcy);
                    if (d < 320.0f) target = std::max(target, 0.24f);
                } else if (r.typeId == 901) {
                    const float d = std::hypot(r.centerX - hcx, r.centerY - hcy);
                    if (d < 170.0f) target = std::max(target, 0.18f);
                }
            }
        }
    }
    const float riseRate = bossActive ? 10.0f : 3.2f;
    const float rate = (target > m_ink.combatIntensity) ? riseRate : 0.95f;
    m_ink.combatIntensity += (target - m_ink.combatIntensity) * std::min(1.0f, rate * dt);
    m_ink.combatIntensity = std::max(0.0f, std::min(1.0f, m_ink.combatIntensity));

    // Smoothly drive phase-locked adaptive cyber-layer overlay gain (keep Stage 38 Drum-Boss solo track clean)
    if (m_tuning.bgmOverride < 0 && m_tuning.themeOverride < 0) {
        const bool isDrumBossTrack = (m_audio.GetCurrentMusic() == "ink_bgm_drum_boss");
        m_audio.SetMusicOverlayGain(isDrumBossTrack ? 0.0f : m_ink.combatIntensity);
    }
}

