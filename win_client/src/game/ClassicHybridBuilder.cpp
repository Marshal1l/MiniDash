#include "game/ClassicHybridBuilder.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
    constexpr float kPi = 3.14159265f;
    constexpr float kPiHalf = 1.57079633f;

    class HybridWriter {
    public:
        LevelFileData& out;
        int32_t nextUid = 9001;

        HybridWriter(LevelFileData& dst, int levelId, int32_t bgId,
                     int32_t spawnX, int32_t spawnY,
                     float goldT, float star3, float star2, float star1)
            : out(dst) {
            out = LevelFileData{};
            out.levelIndex = levelId;
            out.footerSize = sizeof(out.footer);
            out.valid = true;

            WriteI32(36, bgId);
            WriteI32(40, 0); // Untinted full-color authored background
            WriteI32(44, 0);
            WriteI32(48, 0);
            WriteI32(56, spawnX);
            WriteI32(60, spawnY);
            WriteF32(160, goldT);
            WriteF32(164, star3);
            WriteF32(168, star2);
            WriteF32(172, star1);
        }

        void WriteI32(size_t off, int32_t v) {
            std::memcpy(out.footer + off, &v, sizeof(int32_t));
        }

        void WriteF32(size_t off, float v) {
            std::memcpy(out.footer + off, &v, sizeof(float));
        }

        void SetThemeOverride(int32_t themeIdx) {
            WriteI32(524, 0);          // Keep multi-world hybrid tiles unskinned
            WriteI32(528, 0x4D445448); // 'MDTH' magic read by World::LoadLevelFromData
            WriteI32(536, themeIdx);   // e.g. 8 = Bonus 6 Dark Theme (2D raymarched soft shadows)
        }

        RawGameRectData& Add(int32_t tid, float x1, float y1, float x2, float y2,
                             int32_t passable = 0, int32_t layer = 1) {
            RawGameRectData r{};
            r.magic = 2096;
            r.typeId = tid;
            r.uid = nextUid++;
            r.layer = layer;
            r.x1 = x1;
            r.y1 = y1;
            r.x2 = x2;
            r.y2 = y2;
            r.isPassable = passable;
            r.scale = 1.0f;
            r.moveDirX = 1;
            r.moveDirY = 1;
            r.colorR = 255;
            r.colorG = 255;
            r.colorB = 255;
            r.colorA = 255;
            out.rects.push_back(r);
            return out.rects.back();
        }

        int32_t Solid(int32_t tid, float x1, float y1, float w, float h, int32_t layer = 1) {
            return Add(tid, x1, y1, x1 + w, y1 + h, 0, layer).uid;
        }

        void Decor(int32_t tid, float x1, float y1, float w, float h, float animSpd = 0.0f) {
            auto& r = Add(tid, x1, y1, x1 + w, y1 + h, 1, 0);
            r.animSpeed = animSpd;
        }

        void SolidTiledH(int32_t tid, float x1, float y1, float totalW, float tileW, float tileH) {
            for (float x = x1; x < x1 + totalW - 0.5f; x += tileW) {
                float w = std::min(tileW, x1 + totalW - x);
                Solid(tid, x, y1, w, tileH);
            }
        }

        void SolidTiledV(int32_t tid, float x1, float y1, float tileW, float totalH, float tileH) {
            for (float y = y1; y < y1 + totalH - 0.5f; y += tileH) {
                float h = std::min(tileH, y1 + totalH - y);
                Solid(tid, x1, y, tileW, h);
            }
        }

        void Mushroom(float cx, float cy) {
            Add(57, cx - 15.0f, cy - 15.0f, cx + 15.0f, cy + 15.0f, 1, 2);
        }

        void ExitDoor(float cx, float footY) {
            Add(58, cx - 20.0f, footY - 50.0f, cx + 20.0f, footY, 1, 2);
        }

        void Spike(int32_t tid, float x1, float y1, float w, float h, bool flipY = false, int32_t parentUid = 0) {
            auto& r = Add(tid, x1, y1, x1 + w, y1 + h, 1, 1);
            r.flipY = flipY ? 1 : 0;
            r.parentUid = parentUid;
        }

        void Saw(int32_t tid, float cx, float cy, float size, float animSpd = 10.0f) {
            auto& r = Add(tid, cx - size * 0.5f, cy - size * 0.5f, cx + size * 0.5f, cy + size * 0.5f, 1, 1);
            r.animSpeed = animSpd;
        }

        void OrbitSaw(int32_t tid, float cx, float cy, float size, float radius, float speed, float phase = 0.0f) {
            auto& r = Add(tid, cx - size * 0.5f, cy - size * 0.5f, cx + size * 0.5f, cy + size * 0.5f, 1, 1);
            r.animSpeed = 10.0f;
            r.orbitRadius = radius;
            r.orbitSpeed = speed;
            r.orbitPhase = phase;
        }

        void Balloon(float cx, float cy) {
            Add(177, cx - 15.0f, cy - 25.0f, cx + 15.0f, cy + 25.0f, 1, 1);
        }

        void Bubble(float cx, float cy) {
            auto& r = Add(205, cx - 20.0f, cy - 20.0f, cx + 20.0f, cy + 20.0f, 1, 1);
            r.param1 = 80.0f;
        }

        void Ufo(float cx, float cy) {
            Add(179, cx - 35.0f, cy - 30.0f, cx + 35.0f, cy + 30.0f, 1, 1);
        }

        void Crumble(int32_t tid, float x1, float y1, float w, float h) {
            Add(tid, x1, y1, x1 + w, y1 + h, 0, 1);
        }

        void BreakBrick(int32_t tid, float x1, float y1, float w, float h) {
            Add(tid, x1, y1, x1 + w, y1 + h, 0, 1);
        }

        void Conveyor(float x1, float y1, float w, float speed = 115.0f, bool pushLeft = false) {
            auto& r = Add(116, x1, y1, x1 + w, y1 + 20.0f, 0, 1);
            r.animSpeed = 10.0f;
            r.flipX = pushLeft ? 1 : 0;
            r.param1 = std::fabs(speed);
        }

        void ToggleBlock(float x1, float y1, bool startSolid, float animSpd = 0.72f) {
            auto& r = Add(420, x1, y1, x1 + 30.0f, y1 + 30.0f, 0, 1);
            r.animSpeed = animSpd;
            r.param2 = startSolid ? 100.0f : 0.0f;
        }

        void SwitchButton(float cx, float floorY) {
            Add(485, cx - 15.0f, floorY - 20.0f, cx + 15.0f, floorY, 0, 1);
        }

        void Deathball(float cx, float cy) {
            auto& r = Add(488, cx - 45.0f, cy - 45.0f, cx + 45.0f, cy + 45.0f, 1, 2);
            r.animSpeed = 10.0f;
        }

        void SwitchRocket(float x1, float y1, float aimAngleRad) {
            auto& r = Add(494, x1, y1, x1 + 50.0f, y1 + 30.0f, 0, 1);
            r.animSpeed = 10.0f;
            r.aimAngle = aimAngleRad;
            r.param1 = 110.0f;
        }

        void ShrinkPortal(float cx, float cy) {
            Add(652, cx - 20.0f, cy - 20.0f, cx + 20.0f, cy + 20.0f, 1, 1);
        }

        void GrowPortal(float cx, float cy) {
            Add(653, cx - 20.0f, cy - 20.0f, cx + 20.0f, cy + 20.0f, 1, 1);
        }

        // World.cpp pairs rawRects[i+1] when param1 >= 0 and rawRects[i-1] when param1 < 0 before sorting.
        void PortalPair(float ax, float ay, float bx, float by) {
            auto& a = Add(654, ax - 20.0f, ay - 20.0f, ax + 20.0f, ay + 20.0f, 1, 1);
            a.param1 = 1.0f;
            auto& b = Add(654, bx - 20.0f, by - 20.0f, bx + 20.0f, by + 20.0f, 1, 1);
            b.param1 = -1.0f;
        }

        void HeroCannon(float cx, float cy, float aimAngleRad, float animSpd = 24.0f, float holdCentisec = 35.0f, bool withPod = true) {
            if (withPod) {
                Decor(738, cx - 30.0f, cy + 6.0f, 60.0f, 46.0f);
            }
            auto& r = Add(739, cx - 35.0f, cy - 35.0f, cx + 35.0f, cy + 35.0f, 1, 1);
            r.animSpeed = animSpd;
            r.aimAngle = aimAngleRad;
            r.param1 = 0.0f; // Fixed aim
            r.param2 = holdCentisec;
        }

        void Laser(float cx, float cy, float aimAngleRad, float range = 200.0f, float trackSpd = 3.5f) {
            auto& r = Add(651, cx - 30.0f, cy - 30.0f, cx + 30.0f, cy + 30.0f, 1, 1);
            r.aimAngle = aimAngleRad;
            r.param1 = range;
            r.animSpeed = trackSpd;
        }

        void RocketLauncher(float cx, float cy, float aimAngleRad, float delayParam2 = 25.0f) {
            auto& r = Add(206, cx - 35.0f, cy - 35.0f, cx + 35.0f, cy + 35.0f, 0, 1);
            r.aimAngle = aimAngleRad;
            r.param2 = delayParam2;
        }

        void CrusherRoller(float cx, float cy, float velY, float distY, float pauseY = 0.30f) {
            auto& r = Add(197, cx - 30.0f, cy - 30.0f, cx + 30.0f, cy + 30.0f, 1, 1);
            r.animSpeed = 10.0f;
            if (velY > 0.1f && distY > 1.0f) {
                r.moveDirY = -1; // flips to +1 (+Y down) on frame 1
                r.moveVelY = velY;
                r.moveDurationY = distY / velY;
                r.movePauseY = pauseY;
                r.resetOnLoopY = 0;
            }
        }

        void WaterGrid(float x1, float y1, int cols, int rows) {
            for (int row = 0; row < rows; ++row) {
                for (int col = 0; col < cols; ++col) {
                    auto& r = Add(22, x1 + col * 40.0f, y1 + row * 40.0f,
                                  x1 + (col + 1) * 40.0f, y1 + (row + 1) * 40.0f, 1, 0);
                    r.animSpeed = 10.0f;
                }
            }
        }

        void SandGrid(float x1, float y1, int cols, int rows) {
            for (int row = 0; row < rows; ++row) {
                for (int col = 0; col < cols; ++col) {
                    auto& r = Add(118, x1 + col * 40.0f, y1 + row * 40.0f,
                                  x1 + (col + 1) * 40.0f, y1 + (row + 1) * 40.0f, 1, 0);
                    r.animSpeed = 8.0f;
                }
            }
        }

        void ChasingEnemy(float cx, float cy, float speed = 95.0f) {
            auto& r = Add(195, cx - 18.0f, cy - 18.0f, cx + 18.0f, cy + 18.0f, 1, 1);
            r.param1 = speed;
        }

        void BearTrap(float cx, float floorY) {
            Add(196, cx - 25.0f, floorY - 30.0f, cx + 25.0f, floorY, 1, 1);
        }

        void Ladybug(float cx, float cy, float moveDistY, float speedY = 48.0f) {
            auto& r = Add(606, cx - 15.0f, cy - 20.0f, cx + 15.0f, cy + 20.0f, 1, 1);
            r.animSpeed = 10.0f;
            if (moveDistY > 1.0f && speedY > 0.1f) {
                r.moveDirY = 1; // flips to -1 (-Y up) on frame 1
                r.moveVelY = speedY;
                r.moveDurationY = moveDistY / speedY;
                r.movePauseY = 0.25f;
                r.resetOnLoopY = 0;
            }
        }

        void Bird(float cx, float footY) {
            Add(204, cx - 12.0f, footY - 24.0f, cx + 12.0f, footY, 1, 0);
        }

        void Fireflies(float cx, float cy) {
            auto& r = Add(220, cx - 20.0f, cy - 20.0f, cx + 20.0f, cy + 20.0f, 1, 0);
            r.param1 = 80.0f;
        }
    };

    // Level 251: GRAND MEDLEY (4 acts blending Doodle, Industrial, Clay, and Bonus mechanics)
    void BuildGrandMedley(LevelFileData& out) {
        HybridWriter w(out, 251, 10, 4990, 5012, 34.0f, 46.0f, 65.0f, 95.0f);

        // --- Act I: Doodle Meadow (x = 4860..6440) ---
        w.SolidTiledV(7, 4860.0f, 4760.0f, 40.0f, 320.0f, 40.0f);
        w.Solid(3, 4900.0f, 5040.0f, 200.0f, 40.0f);
        w.Solid(1, 5100.0f, 5040.0f, 100.0f, 40.0f);
        w.Decor(43, 4920.0f, 4980.0f, 50.0f, 60.0f);
        w.Decor(9, 4990.0f, 5030.0f, 50.0f, 10.0f);
        w.Decor(56, 5070.0f, 5020.0f, 100.0f, 20.0f);
        w.Decor(522, 5148.0f, 4994.0f, 26.0f, 26.0f);
        w.Bird(5040.0f, 5040.0f);
        w.Fireflies(5140.0f, 4950.0f);

        // Saw pit crossed via 2 Balloons + off-path Mushroom #1 on high perch
        w.SolidTiledH(3, 5200.0f, 5160.0f, 360.0f, 200.0f, 40.0f);
        w.Saw(26, 5290.0f, 5134.0f, 40.0f);
        w.Saw(26, 5450.0f, 5134.0f, 40.0f);
        w.Spike(115, 5340.0f, 5140.0f, 40.0f, 20.0f);
        w.Balloon(5310.0f, 5015.0f);
        w.Balloon(5465.0f, 4970.0f);
        w.Solid(1, 5410.0f, 4850.0f, 100.0f, 40.0f);
        w.Decor(9, 5435.0f, 4840.0f, 50.0f, 10.0f);
        w.Mushroom(5460.0f, 4824.0f);

        // Crumble blocks & Breakable Brick sprint deck (safe floor underneath prevents softlock)
        w.Solid(1, 5560.0f, 5020.0f, 100.0f, 40.0f);
        w.Decor(13, 5580.0f, 4972.0f, 48.0f, 48.0f);
        w.Crumble(68, 5700.0f, 5020.0f, 80.0f, 40.0f);
        w.Crumble(68, 5810.0f, 5020.0f, 80.0f, 40.0f);
        w.BreakBrick(15, 5915.0f, 5020.0f, 40.0f, 20.0f);
        w.BreakBrick(15, 5958.0f, 5020.0f, 40.0f, 20.0f);
        w.BreakBrick(15, 6001.0f, 5020.0f, 40.0f, 20.0f);
        w.Solid(3, 5910.0f, 5060.0f, 150.0f, 40.0f); // Safety sub-bridge beneath break bricks
        w.Solid(1, 6045.0f, 5020.0f, 100.0f, 40.0f);

        // Shrink -> 50px Micro-Duct with spike hop -> Grow
        w.ShrinkPortal(6090.0f, 4996.0f);
        w.Solid(3, 6120.0f, 5020.0f, 200.0f, 40.0f);
        w.Solid(2, 6135.0f, 4950.0f, 140.0f, 20.0f);
        w.Spike(174, 6200.0f, 5000.0f, 20.0f, 20.0f);
        w.Decor(70, 6160.0f, 4974.0f, 20.0f, 20.0f, 8.0f);
        w.Decor(70, 6245.0f, 4974.0f, 20.0f, 20.0f, 8.0f);
        w.GrowPortal(6330.0f, 4996.0f);
        w.Solid(1, 6320.0f, 5020.0f, 120.0f, 40.0f);

        // --- Act II: Industrial Zone (x = 6440..7480) ---
        w.Decor(251, 6480.0f, 4880.0f, 100.0f, 100.0f);
        w.Decor(47, 6610.0f, 4920.0f, 32.0f, 32.0f, 10.0f);
        w.Decor(587, 6945.0f, 4940.0f, 80.0f, 52.0f);
        w.Decor(74, 7015.0f, 4880.0f, 40.0f, 40.0f, 8.0f);

        w.Conveyor(6460.0f, 5020.0f, 140.0f, 115.0f, false);
        w.Conveyor(6620.0f, 5020.0f, 140.0f, 115.0f, false);
        w.CrusherRoller(6690.0f, 4905.0f, 46.0f, 40.0f, 0.40f);

        // Parented moving Industrial platform with underside spike + high Mushroom #2 catwalk
        auto& indPlat = w.Add(105, 6790.0f, 5000.0f, 6890.0f, 5040.0f, 0, 1);
        indPlat.moveDirY = 1; // flips to -1 (-Y up) on frame 1
        indPlat.moveVelY = 46.0f;
        indPlat.moveDurationY = 80.0f / 46.0f;
        indPlat.movePauseY = 0.35f;
        indPlat.resetOnLoopY = 0;
        w.Spike(115, 6820.0f, 5040.0f, 40.0f, 20.0f, true, indPlat.uid);
        w.Solid(105, 6790.0f, 4820.0f, 100.0f, 40.0f);
        w.Mushroom(6840.0f, 4794.0f);

        // Safe deck + sweeping overhead Laser + Warp Portal Pair A
        w.Solid(105, 6930.0f, 5000.0f, 100.0f, 40.0f);
        w.Solid(107, 7030.0f, 5000.0f, 40.0f, 40.0f);
        w.Solid(106, 7090.0f, 5000.0f, 200.0f, 40.0f);
        w.Laser(7210.0f, 4800.0f, 2.20f, 200.0f, 4.0f);
        w.Solid(105, 7310.0f, 5000.0f, 140.0f, 40.0f);
        w.SolidTiledV(107, 7450.0f, 4800.0f, 40.0f, 280.0f, 40.0f);
        w.Decor(522, 7325.0f, 4966.0f, 26.0f, 26.0f);
        w.PortalPair(7400.0f, 4976.0f, 7560.0f, 4836.0f);

        // --- Act III: Clay & Elements (x = 7490..8900) ---
        w.Solid(721, 7490.0f, 4860.0f, 130.0f, 40.0f);
        w.Decor(756, 7505.0f, 4720.0f, 90.0f, 140.0f);
        w.Decor(636, 7565.0f, 4840.0f, 40.0f, 20.0f);

        // Fast Ice bridges -> Quicksand trough -> Water pool with overhead Saw
        w.Solid(681, 7635.0f, 4860.0f, 152.0f, 40.0f);
        w.Solid(681, 7805.0f, 4860.0f, 152.0f, 40.0f);
        w.SandGrid(7970.0f, 4860.0f, 2, 2);
        w.SolidTiledH(717, 7960.0f, 4940.0f, 90.0f, 30.0f, 30.0f);
        w.SolidTiledV(717, 8050.0f, 4860.0f, 30.0f, 120.0f, 30.0f);
        w.WaterGrid(8080.0f, 4840.0f, 4, 3);
        w.SolidTiledH(721, 8080.0f, 4960.0f, 160.0f, 80.0f, 40.0f);
        w.SolidTiledV(717, 8240.0f, 4880.0f, 30.0f, 120.0f, 30.0f);
        w.Saw(633, 8160.0f, 4790.0f, 40.0f);

        // Bubble shaft + patrolling Ladybug -> HeroCannon deck
        w.SolidTiledV(717, 8430.0f, 4740.0f, 30.0f, 260.0f, 30.0f);
        w.Bubble(8305.0f, 4865.0f);
        w.Ladybug(8390.0f, 4790.0f, 80.0f, 46.0f);
        w.Solid(721, 8330.0f, 4680.0f, 130.0f, 40.0f);
        w.Decor(602, 8340.0f, 4610.0f, 50.0f, 50.0f, 5.0f);
        w.HeroCannon(8415.0f, 4635.0f, 0.95f, 24.0f, 35.0f, true);

        // --- Act IV: Bonus Finale (x = 8660..9860) ---
        // Cannon lands safely at ~(8759, 4389) above deck y=4470 right beside UFO at (8825, 4436)
        w.Solid(721, 8660.0f, 4470.0f, 130.0f, 40.0f);
        w.Solid(423, 8790.0f, 4470.0f, 60.0f, 20.0f);
        w.Solid(423, 8850.0f, 4470.0f, 60.0f, 20.0f);
        w.Ufo(8825.0f, 4436.0f);

        w.OrbitSaw(459, 8995.0f, 4450.0f, 60.0f, 58.0f, 1.4f, 0.0f);
        w.OrbitSaw(459, 9160.0f, 4440.0f, 60.0f, 58.0f, -1.5f, kPiHalf);
        w.Solid(423, 9220.0f, 4480.0f, 60.0f, 20.0f);

        // Alternating ToggleBlock bridge + upper Mushroom #3
        w.ToggleBlock(9290.0f, 4480.0f, true, 0.72f);
        w.ToggleBlock(9335.0f, 4480.0f, false, 0.72f);
        w.ToggleBlock(9380.0f, 4480.0f, true, 0.72f);
        w.ToggleBlock(9425.0f, 4480.0f, false, 0.72f);
        w.ToggleBlock(9335.0f, 4388.0f, false, 0.72f);
        w.Mushroom(9350.0f, 4345.0f);

        // Finale Citadel: SwitchButton clears Deathball & SwitchRocket guarding Exit Door
        w.Solid(106, 9470.0f, 4480.0f, 200.0f, 40.0f);
        w.Solid(105, 9670.0f, 4480.0f, 100.0f, 40.0f);
        w.Solid(107, 9770.0f, 4480.0f, 40.0f, 40.0f);
        w.SolidTiledV(107, 9810.0f, 4280.0f, 40.0f, 240.0f, 40.0f);
        w.Decor(74, 9590.0f, 4360.0f, 40.0f, 40.0f, 8.0f);
        w.Decor(682, 9720.0f, 4280.0f, 18.0f, 86.0f);
        w.SwitchButton(9535.0f, 4480.0f);
        w.Deathball(9665.0f, 4435.0f);
        w.SwitchRocket(9730.0f, 4365.0f, kPi);
        w.ExitDoor(9755.0f, 4480.0f);
    }

    // Level 252: CLOCKWORK SPIRE (compact 4-floor vertical zigzag tower blending Industrial & Bonus)
    void BuildClockworkSpire(LevelFileData& out) {
        HybridWriter w(out, 252, 12, 4760, 5052, 24.0f, 34.0f, 50.0f, 75.0f);

        // Outer tower frame (exact 1200px inner width = 6 x 200px tiles, no sliver tiles!)
        w.SolidTiledV(107, 4640.0f, 4140.0f, 40.0f, 980.0f, 40.0f);
        w.SolidTiledV(107, 5880.0f, 4140.0f, 40.0f, 980.0f, 40.0f);
        w.SolidTiledH(106, 4680.0f, 4140.0f, 1200.0f, 200.0f, 40.0f);
        w.SolidTiledH(106, 4680.0f, 5080.0f, 1200.0f, 200.0f, 40.0f);

        // Industrial background decor across floors
        w.Decor(251, 4720.0f, 4940.0f, 100.0f, 100.0f);
        w.Decor(47, 5010.0f, 4960.0f, 32.0f, 32.0f, 10.0f);
        w.Decor(47, 5580.0f, 4950.0f, 32.0f, 32.0f, -8.0f);
        w.Decor(74, 5780.0f, 4960.0f, 40.0f, 40.0f, 8.0f);
        w.Decor(587, 4940.0f, 4740.0f, 80.0f, 52.0f);
        w.Decor(251, 5520.0f, 4720.0f, 100.0f, 100.0f);
        w.Decor(47, 5280.0f, 4445.0f, 32.0f, 32.0f, 12.0f);
        w.Decor(47, 5395.0f, 4445.0f, 32.0f, 32.0f, -12.0f);
        w.Decor(70, 5230.0f, 4520.0f, 20.0f, 20.0f, 8.0f);
        w.Decor(70, 5460.0f, 4520.0f, 20.0f, 20.0f, 8.0f);
        w.Decor(682, 5420.0f, 4180.0f, 18.0f, 86.0f);
        w.Decor(74, 5130.0f, 4215.0f, 40.0f, 40.0f, 8.0f);
        w.Fireflies(5180.0f, 4770.0f);

        // Floor 1 (L -> R, y=5080): Conveyors, Bear Trap, BreakBricks & Balloon elevator
        w.Decor(522, 4870.0f, 5030.0f, 26.0f, 26.0f);
        w.Conveyor(4960.0f, 5060.0f, 140.0f, 115.0f, false);
        w.Conveyor(5120.0f, 5060.0f, 140.0f, 115.0f, false);
        w.BearTrap(5360.0f, 5080.0f);
        w.BreakBrick(440, 5440.0f, 5040.0f, 26.0f, 26.0f);
        w.BreakBrick(440, 5476.0f, 5040.0f, 26.0f, 26.0f);
        w.BreakBrick(440, 5512.0f, 5040.0f, 26.0f, 26.0f);
        w.BreakBrick(440, 5548.0f, 5040.0f, 26.0f, 26.0f);
        w.Spike(115, 5450.0f, 5060.0f, 40.0f, 20.0f);
        w.Spike(115, 5510.0f, 5060.0f, 40.0f, 20.0f);
        w.Balloon(5820.0f, 5015.0f);
        w.Balloon(5765.0f, 4905.0f);

        // Floor 2 (R -> L, y=4860): ToggleBlocks, parented spiked movers & sleeping Chaser
        w.Solid(106, 5660.0f, 4860.0f, 220.0f, 40.0f);
        w.ToggleBlock(5600.0f, 4860.0f, true, 0.72f);
        w.ToggleBlock(5545.0f, 4860.0f, false, 0.72f);
        w.ToggleBlock(5490.0f, 4860.0f, true, 0.72f);

        auto& mp1 = w.Add(412, 5365.0f, 4850.0f, 5445.0f, 4870.0f, 0, 1);
        mp1.moveDirY = 1;
        mp1.moveVelY = 48.0f;
        mp1.moveDurationY = 70.0f / 48.0f;
        mp1.movePauseY = 0.25f;
        w.Spike(174, 5395.0f, 4870.0f, 20.0f, 20.0f, true, mp1.uid);

        auto& mp2 = w.Add(412, 5245.0f, 4815.0f, 5325.0f, 4835.0f, 0, 1);
        mp2.moveDirY = -1;
        mp2.moveVelY = 48.0f;
        mp2.moveDurationY = 70.0f / 48.0f;
        mp2.movePauseY = 0.25f;
        w.Spike(174, 5275.0f, 4835.0f, 20.0f, 20.0f, true, mp2.uid);

        w.Solid(106, 5020.0f, 4860.0f, 200.0f, 40.0f);
        w.ChasingEnemy(5115.0f, 4790.0f, 95.0f);
        w.SolidTiledH(106, 4680.0f, 4860.0f, 300.0f, 150.0f, 40.0f);

        // Floor 3 (Western Bubble shaft -> Shrink duct -> Off-path Mushroom -> Portal Pair)
        w.Bubble(4770.0f, 4800.0f);
        w.OrbitSaw(464, 4820.0f, 4700.0f, 20.0f, 42.0f, 1.9f, 0.0f);
        w.OrbitSaw(464, 4760.0f, 4615.0f, 20.0f, 42.0f, -1.9f, kPiHalf);

        w.SolidTiledH(106, 4880.0f, 4560.0f, 280.0f, 140.0f, 40.0f);
        w.Laser(5120.0f, 4410.0f, kPi, 180.0f, 3.6f);

        w.ShrinkPortal(5180.0f, 4536.0f);
        w.SolidTiledH(106, 5160.0f, 4560.0f, 360.0f, 180.0f, 40.0f);
        w.SolidTiledH(105, 5215.0f, 4490.0f, 280.0f, 100.0f, 20.0f); // 50px tall gear micro-corridor
        w.Spike(174, 5340.0f, 4540.0f, 20.0f, 20.0f);
        w.GrowPortal(5520.0f, 4536.0f);

        w.SolidTiledH(106, 5520.0f, 4560.0f, 360.0f, 180.0f, 40.0f);
        w.Balloon(5705.0f, 4485.0f);
        w.Solid(105, 5770.0f, 4420.0f, 100.0f, 30.0f);
        w.Mushroom(5820.0f, 4394.0f);

        // Warp Portal Pair up to Floor 4 Summit
        w.PortalPair(5635.0f, 4536.0f, 4760.0f, 4296.0f);

        // Floor 4 (Summit, y=4320): Crumble -> SwitchButton -> Deathball -> Exit Door
        w.Solid(106, 4680.0f, 4320.0f, 220.0f, 40.0f);
        w.Crumble(20, 4950.0f, 4320.0f, 40.0f, 40.0f);
        w.Crumble(20, 5030.0f, 4320.0f, 40.0f, 40.0f);
        w.SolidTiledH(106, 5110.0f, 4320.0f, 540.0f, 180.0f, 40.0f);
        w.SwitchButton(5185.0f, 4320.0f);
        w.Deathball(5395.0f, 4275.0f);
        w.ExitDoor(5565.0f, 4320.0f);
    }

    // Level 253: SKYLINE RELAY (high-speed vehicle & momentum chain across open sky)
    void BuildSkylineRelay(LevelFileData& out) {
        HybridWriter w(out, 253, 29, 4980, 5012, 26.0f, 36.0f, 52.0f, 78.0f);

        // --- Leg 1: Ice Slides, Conveyor & Triple Balloon Chain (x=4860..6240) ---
        w.SolidTiledV(717, 4870.0f, 4810.0f, 30.0f, 270.0f, 30.0f);
        w.Solid(721, 4900.0f, 5040.0f, 130.0f, 40.0f);
        w.Solid(721, 5030.0f, 5040.0f, 130.0f, 40.0f);
        w.Decor(756, 4915.0f, 4900.0f, 90.0f, 140.0f);
        w.Decor(636, 5055.0f, 5020.0f, 40.0f, 20.0f);
        w.Decor(522, 5105.0f, 4994.0f, 26.0f, 26.0f);
        w.Bird(5040.0f, 5040.0f);

        w.Solid(681, 5160.0f, 5040.0f, 152.0f, 40.0f);
        w.Solid(681, 5335.0f, 5060.0f, 152.0f, 40.0f);
        w.Conveyor(5510.0f, 5060.0f, 150.0f, 130.0f, false);

        w.Balloon(5735.0f, 5015.0f);
        w.Balloon(5875.0f, 4970.0f);
        w.Balloon(6015.0f, 4950.0f);
        w.RocketLauncher(6020.0f, 4680.0f, 2.75f, 20.0f);

        // --- Leg 2: Triple HeroCannon Express (x=6100..7380) ---
        // Cannon 1 -> Cannon 2: aimAngle=0.7854, spd=480, t=0.78s -> (6440, 4680)
        // Cannon 2 -> Cannon 3: aimAngle=1.22,   spd=480, t=0.80s -> (6801, 4548)
        // Cannon 3 -> Water Pool: aimAngle=pi/2, spd=500, t=0.85s -> (7226, 4548)
        w.Solid(721, 6100.0f, 4990.0f, 140.0f, 40.0f);
        w.HeroCannon(6175.0f, 4945.0f, 0.7854f, 24.0f, 35.0f, true);
        w.OrbitSaw(633, 6310.0f, 4812.0f, 40.0f, 92.0f, 1.5f, 0.0f);
        w.HeroCannon(6440.0f, 4680.0f, 1.22f, 24.0f, 35.0f, true);
        w.OrbitSaw(633, 6620.0f, 4614.0f, 40.0f, 82.0f, -1.5f, kPiHalf);
        w.HeroCannon(6801.0f, 4548.0f, kPiHalf, 25.0f, 35.0f, true);

        // Decorative breakable frame above/below flight path + Water splashdown pool
        w.BreakBrick(15, 7090.0f, 4496.0f, 40.0f, 20.0f);
        w.BreakBrick(15, 7090.0f, 4580.0f, 40.0f, 20.0f);
        w.WaterGrid(7160.0f, 4560.0f, 5, 3);
        w.SolidTiledH(721, 7160.0f, 4680.0f, 200.0f, 100.0f, 40.0f);
        w.SolidTiledV(717, 7360.0f, 4580.0f, 30.0f, 150.0f, 30.0f);
        w.Decor(602, 7250.0f, 4440.0f, 50.0f, 50.0f, 5.0f);

        // --- Leg 3: Bubble Launch -> UFO Sky-Weave + Aerial Mushroom (x=7300..8420) ---
        w.Bubble(7320.0f, 4540.0f);
        w.Solid(721, 7360.0f, 4520.0f, 140.0f, 40.0f);
        w.Ufo(7445.0f, 4490.0f);

        w.Solid(423, 7610.0f, 4340.0f, 60.0f, 20.0f);
        w.Solid(423, 7610.0f, 4610.0f, 60.0f, 20.0f);
        w.OrbitSaw(634, 7740.0f, 4490.0f, 70.0f, 72.0f, 1.3f, 0.0f);
        w.Solid(423, 7910.0f, 4270.0f, 60.0f, 20.0f);
        w.Solid(423, 7910.0f, 4580.0f, 60.0f, 20.0f);
        w.Mushroom(7940.0f, 4340.0f);
        w.Fireflies(7940.0f, 4340.0f);
        w.Laser(8140.0f, 4310.0f, kPiHalf, 180.0f, 3.8f);
        w.OrbitSaw(634, 8140.0f, 4560.0f, 70.0f, 56.0f, -1.4f, kPiHalf);

        // --- Leg 4: Sky-Dock, Warp Portal, Toggle Bridge & Switch Finale (x=8280..9100) ---
        w.Crumble(68, 8280.0f, 4600.0f, 80.0f, 40.0f);
        w.Solid(721, 8380.0f, 4600.0f, 180.0f, 40.0f);
        w.Decor(636, 8400.0f, 4580.0f, 40.0f, 20.0f);
        w.PortalPair(8500.0f, 4576.0f, 8500.0f, 4846.0f);

        w.Solid(106, 8440.0f, 4870.0f, 120.0f, 40.0f);
        w.ToggleBlock(8590.0f, 4870.0f, true, 0.72f);
        w.ToggleBlock(8640.0f, 4870.0f, false, 0.72f);
        w.ToggleBlock(8690.0f, 4870.0f, true, 0.72f);

        w.SolidTiledH(106, 8730.0f, 4870.0f, 350.0f, 175.0f, 40.0f);
        w.SolidTiledV(107, 9060.0f, 4670.0f, 40.0f, 240.0f, 40.0f);
        w.Decor(74, 8820.0f, 4740.0f, 40.0f, 40.0f, 8.0f);
        w.Decor(682, 8955.0f, 4670.0f, 18.0f, 86.0f);
        w.SwitchButton(8780.0f, 4870.0f);
        w.Deathball(8890.0f, 4825.0f);
        w.ExitDoor(9010.0f, 4870.0f);
    }

    // Level 254: MICRO LABYRINTH (Shrink/Grow micro-ducts + Dual Warp Portal fold + ToggleBlock gallery)
    void BuildMicroLabyrinth(LevelFileData& out) {
        HybridWriter w(out, 254, 10, 4960, 5012, 22.0f, 32.0f, 46.0f, 68.0f);

        // Starting meadow deck -> ShrinkPortal into Micro-Duct A (x=4860..6160)
        w.SolidTiledV(7, 4860.0f, 4660.0f, 40.0f, 420.0f, 40.0f);
        w.Solid(3, 4900.0f, 5040.0f, 200.0f, 40.0f);
        w.Decor(43, 4915.0f, 4980.0f, 50.0f, 60.0f);
        w.Decor(522, 5010.0f, 4994.0f, 26.0f, 26.0f);
        w.Bird(4990.0f, 5040.0f);
        w.ShrinkPortal(5065.0f, 5014.0f);

        // 50px Micro-Corridor A: precision mini-hops over tiny spikes + Conveyor boost -> Portal Pair A!
        w.SolidTiledH(106, 5100.0f, 5040.0f, 540.0f, 180.0f, 40.0f);
        w.SolidTiledH(105, 5110.0f, 4970.0f, 480.0f, 120.0f, 20.0f);
        w.Spike(174, 5205.0f, 5020.0f, 20.0f, 20.0f);
        w.Spike(174, 5335.0f, 5020.0f, 20.0f, 20.0f);
        w.Conveyor(5410.0f, 5020.0f, 140.0f, 115.0f, false);
        w.Decor(70, 5160.0f, 4994.0f, 20.0f, 20.0f, 8.0f);
        w.Decor(70, 5480.0f, 4994.0f, 20.0f, 20.0f, 8.0f);
        w.SolidTiledV(107, 5640.0f, 4760.0f, 40.0f, 320.0f, 40.0f);
        w.PortalPair(5600.0f, 5014.0f, 5020.0f, 4834.0f);

        // Upper Micro-Gallery (x=4900..5640, y=4860): Alternating ToggleBlocks + Off-Path Mushroom #1 + GrowPortal!
        w.Solid(105, 4940.0f, 4860.0f, 140.0f, 30.0f);
        w.SolidTiledH(105, 4940.0f, 4760.0f, 540.0f, 180.0f, 20.0f);
        w.ToggleBlock(5110.0f, 4860.0f, true, 0.74f);
        w.ToggleBlock(5165.0f, 4860.0f, false, 0.74f);
        w.ToggleBlock(5220.0f, 4860.0f, true, 0.74f);
        w.ToggleBlock(5275.0f, 4860.0f, false, 0.74f);
        w.Mushroom(5235.0f, 4815.0f);
        w.Fireflies(5235.0f, 4815.0f);
        w.Solid(105, 5335.0f, 4860.0f, 260.0f, 30.0f);
        w.Spike(174, 5425.0f, 4840.0f, 20.0f, 20.0f);
        w.GrowPortal(5530.0f, 4834.0f);
        w.PortalPair(5595.0f, 4834.0f, 5785.0f, 4954.0f);

        // East Wing Finale (x=5720..6560): Balloons past OrbitSaw (off-path Mushroom #2) -> SwitchButton + Deathball -> Exit Door!
        w.Solid(3, 5720.0f, 4980.0f, 160.0f, 40.0f);
        w.Decor(9, 5760.0f, 4970.0f, 50.0f, 10.0f);
        w.Balloon(5960.0f, 4955.0f);
        w.OrbitSaw(26, 6035.0f, 4950.0f, 40.0f, 58.0f, 1.5f, 0.0f);
        w.Balloon(6115.0f, 4915.0f);
        w.Solid(1, 6065.0f, 4790.0f, 100.0f, 30.0f);
        w.Mushroom(6115.0f, 4762.0f);

        w.SolidTiledH(106, 6190.0f, 4960.0f, 360.0f, 180.0f, 40.0f);
        w.SolidTiledV(107, 6550.0f, 4760.0f, 40.0f, 240.0f, 40.0f);
        w.Decor(74, 6310.0f, 4840.0f, 40.0f, 40.0f, 8.0f);
        w.SwitchButton(6250.0f, 4960.0f);
        w.Deathball(6380.0f, 4915.0f);
        w.ExitDoor(6495.0f, 4960.0f);
    }

    // Level 255: LASER FOUNDRY (Compact 16s 3-Tier Vertical Zigzag Industrial Box-Garden!)
    void BuildLaserFoundry(LevelFileData& out) {
        HybridWriter w(out, 255, 12, 4760, 5052, 16.0f, 24.0f, 36.0f, 54.0f);

        // Tight 1000px-wide Industrial Foundry Box (x=4680..5680, y=4420..5120)
        w.SolidTiledV(107, 4640.0f, 4420.0f, 40.0f, 700.0f, 40.0f);
        w.SolidTiledV(107, 5680.0f, 4420.0f, 40.0f, 700.0f, 40.0f);
        w.SolidTiledH(106, 4680.0f, 4420.0f, 1000.0f, 200.0f, 40.0f);
        w.SolidTiledH(106, 4680.0f, 5080.0f, 1000.0f, 200.0f, 40.0f);

        w.Decor(251, 4720.0f, 4940.0f, 100.0f, 100.0f);
        w.Decor(47, 5140.0f, 4950.0f, 32.0f, 32.0f, 10.0f);
        w.Decor(587, 5260.0f, 4720.0f, 80.0f, 52.0f);
        w.Decor(74, 4880.0f, 4490.0f, 40.0f, 40.0f, 8.0f);
        w.Decor(682, 5490.0f, 4460.0f, 18.0f, 86.0f);

        // Floor 1 (L -> R, y=5080): Conveyor sprint beneath CrusherRoller + BreakBricks over spikes -> East Bubble Shaft!
        w.Conveyor(4880.0f, 5060.0f, 160.0f, 125.0f, false);
        w.CrusherRoller(4960.0f, 4950.0f, 48.0f, 44.0f, 0.35f);
        w.BreakBrick(440, 5100.0f, 5040.0f, 26.0f, 26.0f);
        w.BreakBrick(440, 5136.0f, 5040.0f, 26.0f, 26.0f);
        w.BreakBrick(440, 5172.0f, 5040.0f, 26.0f, 26.0f);
        w.Spike(115, 5110.0f, 5060.0f, 40.0f, 20.0f);
        w.Conveyor(5260.0f, 5060.0f, 160.0f, 125.0f, false);
        w.BearTrap(5470.0f, 5080.0f);
        w.Bubble(5600.0f, 5015.0f);

        // Floor 2 (R -> L, y=4850): Sweeping Foundry Laser + Parented Spiked Mover + high-risk Mushroom -> West Balloon Lift!
        w.Solid(106, 5350.0f, 4850.0f, 180.0f, 40.0f);
        w.Laser(5210.0f, 4695.0f, kPiHalf, 185.0f, 3.6f);
        auto& fMover = w.Add(412, 5170.0f, 4840.0f, 5250.0f, 4860.0f, 0, 1);
        fMover.moveDirY = 1;
        fMover.moveVelY = 46.0f;
        fMover.moveDurationY = 64.0f / 46.0f;
        fMover.movePauseY = 0.25f;
        w.Spike(174, 5200.0f, 4860.0f, 20.0f, 20.0f, true, fMover.uid);
        w.Mushroom(5210.0f, 4765.0f);
        w.Fireflies(5210.0f, 4765.0f);
        w.SolidTiledH(106, 4840.0f, 4850.0f, 280.0f, 140.0f, 40.0f);
        w.Conveyor(4860.0f, 4830.0f, 150.0f, 120.0f, true);
        w.Balloon(4755.0f, 4780.0f);
        w.Balloon(4785.0f, 4665.0f);

        // Floor 3 (L -> R, y=4620): Alternating ToggleBlocks + OrbitSaw -> Foundry Exit Door!
        w.Solid(106, 4840.0f, 4620.0f, 160.0f, 40.0f);
        w.ToggleBlock(5035.0f, 4620.0f, true, 0.72f);
        w.ToggleBlock(5095.0f, 4620.0f, false, 0.72f);
        w.ToggleBlock(5155.0f, 4620.0f, true, 0.72f);
        w.OrbitSaw(111, 5295.0f, 4595.0f, 40.0f, 50.0f, 1.6f, 0.0f);
        w.SolidTiledH(106, 5360.0f, 4620.0f, 320.0f, 160.0f, 40.0f);
        w.SwitchButton(5420.0f, 4620.0f);
        w.Deathball(5525.0f, 4575.0f);
        w.ExitDoor(5620.0f, 4620.0f);
    }

    // Level 256: ULTIMATE ENCORE (Grand 4-Act Vehicle, Element & Precision Finale — 3 Mushrooms!)
    void BuildUltimateEncore(LevelFileData& out) {
        HybridWriter w(out, 256, 29, 4960, 5012, 36.0f, 48.0f, 68.0f, 98.0f);

        // Act I: Clay Ice Ramp -> Quicksand -> Water Pool with Saw & Bubble Lift + Mushroom #1
        w.SolidTiledV(717, 4860.0f, 4760.0f, 30.0f, 320.0f, 30.0f);
        w.Solid(721, 4890.0f, 5040.0f, 160.0f, 40.0f);
        w.Decor(756, 4905.0f, 4900.0f, 90.0f, 140.0f);
        w.Decor(522, 5005.0f, 4994.0f, 26.0f, 26.0f);
        w.Solid(681, 5050.0f, 5040.0f, 152.0f, 40.0f);
        w.SandGrid(5215.0f, 5040.0f, 2, 2);
        w.SolidTiledH(717, 5205.0f, 5120.0f, 90.0f, 30.0f, 30.0f);
        w.SolidTiledV(717, 5295.0f, 5040.0f, 30.0f, 120.0f, 30.0f);
        w.WaterGrid(5325.0f, 5020.0f, 5, 3);
        w.SolidTiledH(721, 5325.0f, 5140.0f, 200.0f, 100.0f, 40.0f);
        w.SolidTiledV(717, 5525.0f, 5040.0f, 30.0f, 140.0f, 30.0f);
        w.Saw(633, 5425.0f, 4970.0f, 40.0f);
        w.Mushroom(5425.0f, 4905.0f);
        w.Bubble(5485.0f, 5030.0f);

        // Act II: Twin HeroCannon Sky-Slingshot -> Industrial Conveyor + Crusher Deck
        w.Solid(721, 5555.0f, 4940.0f, 140.0f, 40.0f);
        w.HeroCannon(5635.0f, 4895.0f, 0.85f, 24.0f, 35.0f, true);
        w.OrbitSaw(633, 5785.0f, 4765.0f, 40.0f, 84.0f, 1.5f, 0.0f);
        w.HeroCannon(5925.0f, 4660.0f, kPiHalf, 24.0f, 35.0f, true);
        w.Solid(106, 6220.0f, 4700.0f, 180.0f, 40.0f);
        w.Conveyor(6400.0f, 4700.0f, 160.0f, 120.0f, false);
        w.CrusherRoller(6480.0f, 4590.0f, 46.0f, 40.0f, 0.35f);
        w.Solid(106, 6560.0f, 4700.0f, 160.0f, 40.0f);

        // Act III: UFO Precision Slalom with Sweeping Laser, OrbitSaws & Aerial Mushroom #2 -> Warp Portal!
        w.Ufo(6645.0f, 4666.0f);
        w.Solid(423, 6820.0f, 4520.0f, 60.0f, 20.0f);
        w.Solid(423, 6820.0f, 4790.0f, 60.0f, 20.0f);
        w.OrbitSaw(459, 6960.0f, 4660.0f, 60.0f, 68.0f, 1.4f, 0.0f);
        w.Laser(7120.0f, 4500.0f, kPiHalf, 190.0f, 3.6f);
        w.Mushroom(7120.0f, 4575.0f);
        w.Fireflies(7120.0f, 4575.0f);
        w.OrbitSaw(459, 7280.0f, 4675.0f, 60.0f, 62.0f, -1.5f, kPiHalf);
        w.Solid(721, 7380.0f, 4720.0f, 180.0f, 40.0f);
        w.PortalPair(7500.0f, 4694.0f, 7640.0f, 4874.0f);

        // Act IV: ToggleBlock Stairs (off-path Mushroom #3) + Crumble -> SwitchButton clears Deathball & SwitchRocket -> Grand Exit!
        w.Solid(106, 7580.0f, 4900.0f, 140.0f, 40.0f);
        w.ToggleBlock(7755.0f, 4880.0f, true, 0.72f);
        w.ToggleBlock(7810.0f, 4850.0f, false, 0.72f);
        w.ToggleBlock(7865.0f, 4820.0f, true, 0.72f);
        w.Mushroom(7880.0f, 4745.0f);
        w.Crumble(68, 7935.0f, 4820.0f, 80.0f, 40.0f);

        w.SolidTiledH(106, 8040.0f, 4820.0f, 400.0f, 200.0f, 40.0f);
        w.SolidTiledV(107, 8440.0f, 4620.0f, 40.0f, 240.0f, 40.0f);
        w.Decor(74, 8165.0f, 4700.0f, 40.0f, 40.0f, 8.0f);
        w.Decor(682, 8320.0f, 4620.0f, 18.0f, 86.0f);
        w.SwitchButton(8105.0f, 4820.0f);
        w.Deathball(8245.0f, 4775.0f);
        w.SwitchRocket(8335.0f, 4705.0f, kPi);
        w.ExitDoor(8385.0f, 4820.0f);
    }

    // Level 257: AQUA CITADEL (GPU Water Caustics + SSR Showcase, Ice Momentum, Shrink Micro-Duct & Twin Warp Water-Plunge — 2 Mushrooms!)
    void BuildAquaCitadel(LevelFileData& out) {
        HybridWriter w(out, 257, 27, 4985, 5012, 26.0f, 36.0f, 52.0f, 78.0f);

        // --- Act I: Citadel Opening — Ice Launch Ramp + Wide 6x3 WaterGrid right in view of spawn! ---
        w.SolidTiledV(717, 4870.0f, 4750.0f, 30.0f, 330.0f, 30.0f);
        w.Solid(721, 4900.0f, 5040.0f, 130.0f, 40.0f);
        w.Solid(721, 4900.0f, 4860.0f, 130.0f, 40.0f); // Left citadel overhang framing spawn
        w.Decor(756, 4895.0f, 4900.0f, 90.0f, 140.0f);
        w.Decor(636, 4935.0f, 5020.0f, 40.0f, 20.0f);
        w.Decor(522, 5005.0f, 4994.0f, 26.0f, 26.0f);
        w.Bird(4935.0f, 5040.0f);

        // Glossy Ice Launch Ramp (tid=681) immediately ahead of spawn -> Gleaming 6x3 WaterGrid (tid=22)
        w.Solid(681, 5030.0f, 5040.0f, 152.0f, 40.0f);
        w.WaterGrid(5182.0f, 5060.0f, 6, 3);
        w.SolidTiledV(717, 5152.0f, 5080.0f, 30.0f, 120.0f, 30.0f);
        w.SolidTiledH(721, 5182.0f, 5180.0f, 240.0f, 120.0f, 40.0f);
        w.SolidTiledV(717, 5422.0f, 5080.0f, 30.0f, 120.0f, 30.0f);

        // Vivid overhead arch, hanging lanterns & spinning wheel positioned to reflect cleanly in the 6x3 SSR pool
        w.Solid(721, 5235.0f, 4860.0f, 130.0f, 40.0f);
        w.Decor(682, 5251.0f, 4885.0f, 18.0f, 86.0f);
        w.Decor(74, 5240.0f, 4955.0f, 40.0f, 40.0f, 8.0f);
        w.Decor(682, 5331.0f, 4885.0f, 18.0f, 86.0f);
        w.Decor(74, 5320.0f, 4955.0f, 40.0f, 40.0f, 8.0f);
        w.Decor(602, 5275.0f, 4940.0f, 50.0f, 50.0f, 5.0f);
        w.Fireflies(5300.0f, 5010.0f);

        // --- Act II: Ice-Ramp Momentum Jumps -> Pool #2 with Overhead OrbitSaw & Bubble Lift ---
        w.Solid(681, 5422.0f, 5040.0f, 152.0f, 40.0f);
        w.Solid(681, 5680.0f, 5000.0f, 152.0f, 40.0f);
        w.Decor(682, 5747.0f, 4860.0f, 18.0f, 86.0f);
        w.Decor(70, 5746.0f, 4946.0f, 20.0f, 20.0f, 8.0f);

        w.WaterGrid(5930.0f, 5020.0f, 5, 3);
        w.SolidTiledV(717, 5900.0f, 5040.0f, 30.0f, 120.0f, 30.0f);
        w.Solid(721, 5930.0f, 5140.0f, 130.0f, 40.0f);
        w.Solid(721, 6060.0f, 5140.0f, 130.0f, 40.0f);
        w.SolidTiledH(717, 6190.0f, 5140.0f, 60.0f, 30.0f, 30.0f);
        w.SolidTiledV(717, 6220.0f, 4840.0f, 30.0f, 300.0f, 30.0f);
        w.OrbitSaw(633, 6030.0f, 4935.0f, 40.0f, 56.0f, 1.5f, 0.0f);
        w.Bubble(6165.0f, 5035.0f);

        // --- Act III: Shrink/Grow Aqueduct Micro-Duct Detour for Mushroom #1 ---
        w.Solid(721, 6220.0f, 4800.0f, 130.0f, 40.0f);
        w.Solid(681, 6350.0f, 4800.0f, 152.0f, 40.0f);
        w.Solid(721, 6502.0f, 4800.0f, 130.0f, 40.0f);
        w.Solid(721, 6632.0f, 4800.0f, 130.0f, 40.0f);
        w.Solid(721, 6762.0f, 4800.0f, 130.0f, 40.0f);
        w.SolidTiledV(717, 6892.0f, 4630.0f, 30.0f, 210.0f, 30.0f);

        w.ShrinkPortal(6340.0f, 4774.0f);
        w.Solid(2, 6390.0f, 4734.0f, 140.0f, 20.0f);
        w.Solid(2, 6530.0f, 4734.0f, 140.0f, 20.0f);
        w.Decor(70, 6430.0f, 4758.0f, 20.0f, 20.0f, 8.0f);
        w.Decor(70, 6610.0f, 4758.0f, 20.0f, 20.0f, 8.0f);
        w.Spike(174, 6465.0f, 4780.0f, 20.0f, 20.0f);
        w.Mushroom(6535.0f, 4776.0f);
        w.Fireflies(6535.0f, 4776.0f);
        w.Spike(174, 6600.0f, 4780.0f, 20.0f, 20.0f);
        w.GrowPortal(6725.0f, 4774.0f);

        // --- Act IV: Twin WarpPortal Water-Plunge Cascades ---
        w.PortalPair(6840.0f, 4774.0f, 7090.0f, 4740.0f);
        w.Fireflies(7090.0f, 4850.0f);
        w.WaterGrid(6990.0f, 4920.0f, 5, 3);
        w.SolidTiledV(717, 6960.0f, 4800.0f, 30.0f, 270.0f, 30.0f);
        w.Solid(721, 6990.0f, 5040.0f, 130.0f, 40.0f);
        w.Solid(721, 7120.0f, 5040.0f, 100.0f, 40.0f);
        w.SolidTiledV(717, 7190.0f, 4680.0f, 30.0f, 360.0f, 30.0f);
        w.Decor(522, 7105.0f, 4970.0f, 26.0f, 26.0f);

        // Underwater Portal B1 plunges hero into Cascade Pool B!
        w.PortalPair(7155.0f, 5000.0f, 7380.0f, 4760.0f);
        w.Fireflies(7380.0f, 4860.0f);
        w.WaterGrid(7300.0f, 4920.0f, 4, 2);
        w.SolidTiledV(717, 7270.0f, 4820.0f, 30.0f, 210.0f, 30.0f);
        w.SolidTiledH(721, 7300.0f, 5000.0f, 160.0f, 80.0f, 40.0f);
        w.SolidTiledV(717, 7460.0f, 4960.0f, 30.0f, 90.0f, 30.0f);

        // --- Act V: Conveyor + Balloon Sprint Finale (with Mushroom #2 above!) ---
        w.Solid(721, 7460.0f, 4920.0f, 100.0f, 40.0f);
        w.Conveyor(7560.0f, 4920.0f, 150.0f, 125.0f, false);
        w.OrbitSaw(633, 7740.0f, 4875.0f, 40.0f, 50.0f, 1.4f, 0.0f);
        w.Conveyor(7770.0f, 4920.0f, 150.0f, 130.0f, false);

        w.Balloon(8005.0f, 4875.0f);
        w.Balloon(8145.0f, 4830.0f);
        w.Balloon(8295.0f, 4795.0f);

        // High Ice Balcony above the Balloon Finale for Mushroom #2 (clear sky above Balloon #3!)
        w.Solid(681, 8130.0f, 4660.0f, 152.0f, 40.0f);
        w.Decor(70, 8148.0f, 4630.0f, 20.0f, 20.0f, 8.0f);
        w.Decor(70, 8248.0f, 4630.0f, 20.0f, 20.0f, 8.0f);
        w.Mushroom(8206.0f, 4630.0f);
        w.Fireflies(8206.0f, 4630.0f);

        // Aqua Citadel Exit Sanctuary
        w.Solid(721, 8360.0f, 4860.0f, 130.0f, 40.0f);
        w.Solid(721, 8490.0f, 4860.0f, 100.0f, 40.0f);
        w.SolidTiledV(717, 8590.0f, 4620.0f, 30.0f, 270.0f, 30.0f);
        w.Decor(756, 8380.0f, 4720.0f, 90.0f, 140.0f);
        w.Decor(74, 8510.0f, 4755.0f, 40.0f, 40.0f, 8.0f);
        w.Decor(636, 8425.0f, 4840.0f, 40.0f, 20.0f);
        w.ExitDoor(8535.0f, 4860.0f);
    }

    // Level 258: SHADOW CLOCKWORK (Bonus 6 Dark-Lighting Theme 8 + 14-Step Raymarched Soft Shadows — 2 Mushrooms!)
    void BuildShadowClockwork(LevelFileData& out) {
        HybridWriter w(out, 258, 13, 4760, 5052, 28.0f, 38.0f, 55.0f, 82.0f);
        w.SetThemeOverride(8); // Bonus 6 Dark Theme: enables 2D raymarched soft shadows from frame 1!

        // Outer Industrial Clockwork Tower Shell (breaks out horizontally on Floor 3 East Archway)
        w.SolidTiledV(107, 4640.0f, 4240.0f, 40.0f, 880.0f, 40.0f);
        w.SolidTiledH(106, 4680.0f, 4240.0f, 1200.0f, 200.0f, 40.0f);
        w.SolidTiledH(106, 4680.0f, 5080.0f, 1200.0f, 200.0f, 40.0f);
        w.SolidTiledV(107, 5880.0f, 4240.0f, 40.0f, 120.0f, 40.0f);
        w.SolidTiledV(107, 5880.0f, 4560.0f, 40.0f, 560.0f, 40.0f);

        // --- Floor 1 (L -> R, y=5080): Dramatic Shadow Overhangs, Warm Lanterns & Frame-1 Crimson Laser Gate ---
        w.Decor(251, 4725.0f, 4940.0f, 100.0f, 100.0f);
        w.Decor(185, 4700.0f, 4950.0f, 40.0f, 130.0f); // Warm street-lamp illuminating spawn & casting ceiling shadows
        w.Decor(47, 4805.0f, 4970.0f, 32.0f, 32.0f, 10.0f);
        w.Decor(47, 4838.0f, 4990.0f, 32.0f, 32.0f, -8.0f);
        w.Decor(70, 4845.0f, 5015.0f, 20.0f, 20.0f, 8.0f);
        w.Decor(522, 4850.0f, 5040.0f, 26.0f, 26.0f);
        w.Decor(74, 4910.0f, 4805.0f, 40.0f, 40.0f, 8.0f); // High lantern shining through the 60px stone light-slit!
        w.Decor(682, 5015.0f, 4915.0f, 18.0f, 86.0f);
        w.Decor(258, 5070.0f, 4900.0f, 40.0f, 60.0f); // Cool additive spotlight hanging cleanly under Floor 2
        w.Fireflies(4985.0f, 4965.0f);

        // Shadow-casting stepping pillar + overhang sheltering fixed vertical crimson Laser (safe 323px from spawn, 70px headroom under Floor 2)
        w.Solid(107, 4960.0f, 5040.0f, 40.0f, 40.0f);
        w.Solid(105, 5040.0f, 4970.0f, 100.0f, 40.0f);
        w.Laser(5090.0f, 5018.0f, kPiHalf, 290.0f, 0.0f);

        w.Solid(105, 5230.0f, 4950.0f, 100.0f, 40.0f);
        w.Decor(74, 5260.0f, 5000.0f, 40.0f, 40.0f, 8.0f);

        // Alternating ToggleBlock Staircase #1 ascending to Floor 2 East Balcony
        w.Spike(115, 5435.0f, 5060.0f, 40.0f, 20.0f);
        w.Spike(115, 5515.0f, 5060.0f, 40.0f, 20.0f);
        w.Spike(115, 5595.0f, 5060.0f, 40.0f, 20.0f);
        w.ToggleBlock(5415.0f, 5025.0f, true, 0.72f);
        w.ToggleBlock(5490.0f, 4980.0f, false, 0.72f);
        w.ToggleBlock(5565.0f, 4935.0f, true, 0.72f);
        w.ToggleBlock(5640.0f, 4890.0f, false, 0.72f);

        // --- Floor 2 (R -> L, y=4860): Clockwork Corridor, Sweeping Laser, Shadow Overhang Mushroom #1 ---
        w.Solid(106, 5680.0f, 4860.0f, 200.0f, 40.0f);
        w.Decor(74, 5790.0f, 4760.0f, 40.0f, 40.0f, 8.0f);
        w.Decor(47, 5740.0f, 4780.0f, 32.0f, 32.0f, 10.0f);
        w.Conveyor(5520.0f, 4860.0f, 160.0f, 115.0f, true);

        w.Solid(105, 5490.0f, 4710.0f, 100.0f, 40.0f);
        w.Decor(74, 5520.0f, 4655.0f, 40.0f, 40.0f, 8.0f);
        w.Laser(5420.0f, 4705.0f, kPiHalf, 190.0f, 3.2f);
        w.Solid(106, 5260.0f, 4860.0f, 200.0f, 40.0f);
        w.Decor(70, 5350.0f, 4815.0f, 20.0f, 20.0f, 8.0f);

        // Elevated Shadow Overhang hosting Mushroom #1
        w.Solid(107, 5250.0f, 4780.0f, 40.0f, 20.0f);
        w.Solid(105, 5130.0f, 4710.0f, 100.0f, 40.0f);
        w.Decor(258, 5160.0f, 4750.0f, 40.0f, 60.0f);
        w.Mushroom(5180.0f, 4680.0f);
        w.Fireflies(5180.0f, 4680.0f);

        // Floor 2 West Deck (60px light-slit between 4920 and 4980 beams dramatic light down into spawn!)
        w.Solid(106, 4980.0f, 4860.0f, 200.0f, 40.0f);
        w.BearTrap(5065.0f, 4860.0f);
        w.Solid(106, 4680.0f, 4860.0f, 200.0f, 40.0f);
        w.Solid(107, 4880.0f, 4860.0f, 40.0f, 40.0f);

        // West Shaft Ascent to Floor 3 (y=4860 -> y=4560)
        w.Balloon(4755.0f, 4785.0f);
        w.Solid(107, 4680.0f, 4700.0f, 40.0f, 40.0f);
        w.Balloon(4835.0f, 4685.0f);
        w.ToggleBlock(4895.0f, 4615.0f, true, 0.72f);

        // --- Floor 3 (L -> R, y=4560): Hanging Shadow Baffles, ToggleBlock Stair-Bridge & Laser ---
        w.Solid(106, 4960.0f, 4560.0f, 200.0f, 40.0f);
        w.Decor(74, 5040.0f, 4445.0f, 40.0f, 40.0f, 8.0f);
        w.SolidTiledV(107, 5240.0f, 4280.0f, 40.0f, 80.0f, 40.0f);
        w.SolidTiledV(107, 5540.0f, 4280.0f, 40.0f, 80.0f, 40.0f);
        w.Decor(74, 5385.0f, 4320.0f, 40.0f, 40.0f, 8.0f);
        w.Decor(74, 5690.0f, 4340.0f, 40.0f, 40.0f, 8.0f);

        w.ToggleBlock(5195.0f, 4560.0f, true, 0.72f);
        w.ToggleBlock(5260.0f, 4535.0f, false, 0.72f);
        w.ToggleBlock(5325.0f, 4510.0f, true, 0.72f);
        w.ToggleBlock(5390.0f, 4535.0f, false, 0.72f);
        w.Laser(5325.0f, 4375.0f, kPiHalf, 190.0f, 3.4f);

        w.SolidTiledH(106, 5480.0f, 4560.0f, 400.0f, 200.0f, 40.0f);
        w.Decor(587, 5560.0f, 4460.0f, 80.0f, 52.0f);
        w.Decor(47, 5780.0f, 4450.0f, 32.0f, 32.0f, -10.0f);

        // --- Horizontal East Shadow Viaduct (x=5880..7040): RocketLauncher, Overhang Mushroom #2 & Switch/Deathball Finale ---
        w.Solid(106, 5880.0f, 4560.0f, 200.0f, 40.0f);
        w.Decor(185, 5940.0f, 4430.0f, 40.0f, 130.0f);
        w.Crumble(68, 6135.0f, 4560.0f, 80.0f, 40.0f);
        w.Balloon(6175.0f, 4475.0f);
        w.Solid(106, 6270.0f, 4560.0f, 200.0f, 40.0f);

        // Stone shadow overhang with Mushroom #2 perched on top
        w.Solid(106, 6220.0f, 4370.0f, 200.0f, 40.0f);
        w.Decor(70, 6250.0f, 4340.0f, 20.0f, 20.0f, 8.0f);
        w.Decor(258, 6300.0f, 4415.0f, 40.0f, 60.0f);
        w.Mushroom(6320.0f, 4340.0f);
        w.Fireflies(6320.0f, 4340.0f);

        // RocketLauncher far from spawn (dx=1750, dy=607 -> dormant at spawn)
        w.Solid(107, 6545.0f, 4425.0f, 40.0f, 40.0f);
        w.RocketLauncher(6510.0f, 4445.0f, kPi, 22.0f);

        // Finale Citadel: SwitchButton (485) disables Deathball (488) & SwitchRocket (494) guarding Exit Door
        w.Solid(106, 6540.0f, 4560.0f, 200.0f, 40.0f);
        w.Solid(106, 6740.0f, 4560.0f, 200.0f, 40.0f);
        w.Solid(105, 6940.0f, 4560.0f, 100.0f, 40.0f);
        w.SolidTiledV(107, 7040.0f, 4320.0f, 40.0f, 280.0f, 40.0f);
        w.Solid(106, 6680.0f, 4360.0f, 200.0f, 40.0f);
        w.Decor(682, 6840.0f, 4400.0f, 18.0f, 86.0f);
        w.Decor(74, 6775.0f, 4415.0f, 40.0f, 40.0f, 8.0f);
        w.Decor(185, 6950.0f, 4430.0f, 40.0f, 130.0f);
        w.SwitchButton(6615.0f, 4560.0f);
        w.Deathball(6800.0f, 4515.0f);
        w.SwitchRocket(6895.0f, 4445.0f, kPi);
        w.ExitDoor(6975.0f, 4560.0f);
    }

    // Level 259: PRISM GAUNTLET (Grand 9th-Level Hybrid Victory Lap — W1 Grass, W2 Industrial, W3 Ice/Water & Bonus — 3 Mushrooms!)
    void BuildPrismGauntlet(LevelFileData& out) {
        HybridWriter w(out, 259, 15, 4960, 5012, 38.0f, 50.0f, 72.0f, 105.0f);

        // --- Act I: World 1 Meadow -> World 3 Ice + Water Splash (Mushroom #1) ---
        w.SolidTiledV(7, 4820.0f, 4760.0f, 40.0f, 320.0f, 40.0f);
        w.Solid(3, 4860.0f, 5040.0f, 200.0f, 40.0f);
        w.Decor(43, 4880.0f, 4980.0f, 50.0f, 60.0f);
        w.Decor(9, 4940.0f, 5030.0f, 50.0f, 10.0f);
        w.Decor(56, 4990.0f, 5020.0f, 100.0f, 20.0f);
        w.Decor(522, 5015.0f, 4994.0f, 26.0f, 26.0f);
        w.Bird(4920.0f, 5040.0f);
        w.Fireflies(5025.0f, 4965.0f);

        w.Solid(681, 5060.0f, 5040.0f, 152.0f, 40.0f);
        w.WaterGrid(5212.0f, 5060.0f, 5, 3);
        w.SolidTiledV(717, 5182.0f, 5080.0f, 30.0f, 120.0f, 30.0f);
        w.SolidTiledH(721, 5212.0f, 5180.0f, 200.0f, 100.0f, 40.0f);
        w.SolidTiledV(717, 5412.0f, 5080.0f, 30.0f, 120.0f, 30.0f);
        w.Decor(74, 5245.0f, 4955.0f, 40.0f, 40.0f, 8.0f);
        w.Decor(602, 5340.0f, 4945.0f, 50.0f, 50.0f, 5.0f);
        w.Balloon(5312.0f, 5005.0f);
        w.Mushroom(5312.0f, 4925.0f);
        w.Fireflies(5312.0f, 4925.0f);

        w.Solid(681, 5412.0f, 5040.0f, 152.0f, 40.0f);
        w.Solid(721, 5564.0f, 5040.0f, 130.0f, 40.0f);
        w.Decor(756, 5575.0f, 4900.0f, 90.0f, 140.0f);

        // --- Act II: Triple HeroCannon Sky Chain (mathematically locked trajectories) ---
        // Cannon 1 -> Cannon 2: ang=0.7854, spd=480, t=0.78s -> (+265, -265) = (5930, 4729)
        // Cannon 2 -> Cannon 3: ang=1.22,   spd=480, t=0.78s -> (+352, -129) = (6282, 4600)
        // Cannon 3 -> Sky-Dock: ang=pi/2,   spd=480, t=0.90s -> (+432,    0) = (6714, 4600)
        w.HeroCannon(5665.0f, 4994.0f, 0.7854f, 24.0f, 35.0f, true);
        w.OrbitSaw(633, 5798.0f, 4862.0f, 40.0f, 88.0f, 1.4f, 0.0f);
        w.HeroCannon(5930.0f, 4729.0f, 1.22f, 24.0f, 35.0f, true);
        w.OrbitSaw(633, 6106.0f, 4665.0f, 40.0f, 86.0f, -1.4f, kPiHalf);
        w.HeroCannon(6282.0f, 4600.0f, kPiHalf, 24.0f, 35.0f, true);

        w.BreakBrick(15, 6530.0f, 4545.0f, 40.0f, 20.0f);
        w.BreakBrick(15, 6530.0f, 4635.0f, 40.0f, 20.0f);
        w.Solid(721, 6620.0f, 4660.0f, 130.0f, 40.0f);
        w.Solid(721, 6750.0f, 4660.0f, 130.0f, 40.0f);

        // --- Act III: UFO Slalom Corridor + Aerial Prism Mushroom #2 ---
        w.Ufo(6825.0f, 4626.0f);
        w.Solid(423, 7010.0f, 4440.0f, 60.0f, 20.0f);
        w.Solid(423, 7070.0f, 4440.0f, 60.0f, 20.0f);
        w.Solid(423, 7010.0f, 4740.0f, 60.0f, 20.0f);
        w.OrbitSaw(459, 7110.0f, 4590.0f, 60.0f, 62.0f, 1.35f, 0.0f);

        w.Solid(423, 7280.0f, 4390.0f, 60.0f, 20.0f);
        w.Solid(423, 7280.0f, 4570.0f, 60.0f, 20.0f);
        w.Solid(423, 7280.0f, 4760.0f, 60.0f, 20.0f);
        w.Mushroom(7310.0f, 4475.0f);
        w.Fireflies(7310.0f, 4475.0f);

        w.Laser(7510.0f, 4410.0f, kPiHalf, 195.0f, 3.4f);
        w.OrbitSaw(459, 7510.0f, 4695.0f, 60.0f, 54.0f, -1.4f, kPiHalf);

        // --- Act IV: World 2 Industrial Crusher + BreakBrick + Conveyor Sprint (Mushroom #3) ---
        w.Solid(106, 7660.0f, 4680.0f, 200.0f, 40.0f);
        w.Decor(251, 7705.0f, 4540.0f, 100.0f, 100.0f);
        w.Decor(522, 7800.0f, 4634.0f, 26.0f, 26.0f);

        w.Conveyor(7860.0f, 4680.0f, 160.0f, 125.0f, false);
        w.CrusherRoller(7940.0f, 4585.0f, 46.0f, 44.0f, 0.38f);
        w.Solid(105, 8020.0f, 4680.0f, 100.0f, 40.0f);
        w.Balloon(8085.0f, 4610.0f);

        w.BreakBrick(440, 8135.0f, 4680.0f, 26.0f, 26.0f);
        w.BreakBrick(440, 8172.0f, 4680.0f, 26.0f, 26.0f);
        w.BreakBrick(440, 8209.0f, 4680.0f, 26.0f, 26.0f);
        w.BreakBrick(440, 8246.0f, 4680.0f, 26.0f, 26.0f);
        w.BreakBrick(440, 8283.0f, 4680.0f, 26.0f, 26.0f);
        w.Solid(106, 8120.0f, 4750.0f, 200.0f, 40.0f); // Safety sub-bridge prevents softlock
        w.Spike(115, 8200.0f, 4730.0f, 40.0f, 20.0f);

        // Overhead Industrial Catwalk for Mushroom #3
        w.Solid(105, 8170.0f, 4535.0f, 100.0f, 40.0f);
        w.Decor(74, 8200.0f, 4445.0f, 40.0f, 40.0f, 8.0f);
        w.Mushroom(8220.0f, 4505.0f);
        w.Fireflies(8220.0f, 4505.0f);

        w.Solid(105, 8320.0f, 4680.0f, 100.0f, 40.0f);
        w.Conveyor(8420.0f, 4680.0f, 160.0f, 130.0f, false);
        w.CrusherRoller(8500.0f, 4585.0f, 50.0f, 44.0f, 0.34f);
        w.Solid(106, 8580.0f, 4680.0f, 200.0f, 40.0f);
        w.SolidTiledV(107, 8780.0f, 4480.0f, 40.0f, 240.0f, 40.0f);
        w.Decor(47, 8635.0f, 4585.0f, 32.0f, 32.0f, 12.0f);
        w.Decor(587, 8650.0f, 4600.0f, 80.0f, 52.0f);

        // --- Act V: WarpPortal Vault into Grand Prism Exit Door ---
        w.PortalPair(8730.0f, 4654.0f, 8940.0f, 4810.0f);
        w.Solid(105, 8885.0f, 4860.0f, 100.0f, 40.0f);
        w.Solid(107, 8985.0f, 4860.0f, 40.0f, 40.0f);

        // ToggleBlocks above shimmering Victory Reflection Basin
        w.WaterGrid(9025.0f, 4900.0f, 4, 2);
        w.SolidTiledH(721, 9025.0f, 4980.0f, 160.0f, 80.0f, 40.0f);
        w.ToggleBlock(9050.0f, 4860.0f, true, 0.72f);
        w.ToggleBlock(9120.0f, 4860.0f, false, 0.72f);

        // Grand Cross-World Exit Sanctuary
        w.Solid(3, 9185.0f, 4860.0f, 200.0f, 40.0f);
        w.Solid(105, 9385.0f, 4860.0f, 100.0f, 40.0f);
        w.SolidTiledV(7, 9485.0f, 4620.0f, 40.0f, 280.0f, 40.0f);
        w.Decor(43, 9200.0f, 4800.0f, 50.0f, 60.0f);
        w.Decor(74, 9310.0f, 4725.0f, 40.0f, 40.0f, 8.0f);
        w.Decor(682, 9395.0f, 4660.0f, 18.0f, 86.0f);
        w.Fireflies(9435.0f, 4810.0f);
        w.SwitchButton(9240.0f, 4860.0f);
        w.Deathball(9350.0f, 4815.0f);
        w.ExitDoor(9435.0f, 4860.0f);
    }
}

namespace ClassicHybridBuilder {

bool IsHybridLevel(int levelIndex) {
    return levelIndex >= kFirstLevelId && levelIndex <= kLastLevelId;
}

int GetLevelCount() {
    return kLevelCount;
}

int GetLevelIdBySlot(int slotIndex) {
    if (slotIndex < 0 || slotIndex >= kLevelCount) return -1;
    return kFirstLevelId + slotIndex;
}

const char* GetLevelTitleEn(int levelIndex) {
    switch (levelIndex) {
    case 251: return "GRAND MEDLEY";
    case 252: return "CLOCKWORK SPIRE";
    case 253: return "SKYLINE RELAY";
    case 254: return "MICRO LABYRINTH";
    case 255: return "LASER FOUNDRY";
    case 256: return "ULTIMATE ENCORE";
    case 257: return "AQUA CITADEL";
    case 258: return "SHADOW CLOCKWORK";
    case 259: return "PRISM GAUNTLET";
    default:  return "HYBRID";
    }
}

const char* GetLevelTitleZh(int levelIndex) {
    switch (levelIndex) {
    case 251: return "全机制巡礼";
    case 252: return "齿轮钟塔";
    case 253: return "云端接力";
    case 254: return "缩微迷宫";
    case 255: return "激光工厂";
    case 256: return "终极混响";
    case 257: return "水镜堡垒";
    case 258: return "暗影钟楼";
    case 259: return "棱镜终章";
    default:  return "混合关";
    }
}

bool BuildLevel(int levelIndex, LevelFileData& out) {
    switch (levelIndex) {
    case 251: BuildGrandMedley(out); return true;
    case 252: BuildClockworkSpire(out); return true;
    case 253: BuildSkylineRelay(out); return true;
    case 254: BuildMicroLabyrinth(out); return true;
    case 255: BuildLaserFoundry(out); return true;
    case 256: BuildUltimateEncore(out); return true;
    case 257: BuildAquaCitadel(out); return true;
    case 258: BuildShadowClockwork(out); return true;
    case 259: BuildPrismGauntlet(out); return true;
    default:  return false;
    }
}

bool BuildHybridLevel(int levelIndex, LevelFileData& out) {
    return BuildLevel(levelIndex, out);
}

bool ReadLevelMeta(int levelIndex, LevelLoader::LevelMeta& out) {
    out = LevelLoader::LevelMeta{};
    LevelFileData data;
    if (!BuildLevel(levelIndex, data)) return false;

    int mushrooms = 0;
    bool hasDoor = false;
    for (const auto& r : data.rects) {
        if (r.typeId == 57) mushrooms++;
        else if (r.typeId == 58) hasDoor = true;
    }

    float t0 = 0.0f, t1 = 0.0f;
    std::memcpy(&t0, data.footer + 160, sizeof(float));
    std::memcpy(&t1, data.footer + 164, sizeof(float));
    float star3 = (t1 > 1.0f && t1 < 600.0f) ? t1 : 15.0f;
    float goldT = (t0 > 0.5f && t0 < star3) ? t0 : (star3 * 0.72f);

    out.starTime3 = star3;
    out.goldTime = goldT;
    out.totalMushrooms = mushrooms;
    out.hasExitDoor = hasDoor;
    out.valid = true;
    return true;
}

}
