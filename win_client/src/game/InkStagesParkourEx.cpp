#include "game/InkStagesParkourEx.h"
#include "game/InkMechanismCatalog.h"
#include <cstring>

namespace {
    void WriteFooterInt32(uint8_t footer[540], size_t offset, int32_t val) {
        std::memcpy(footer + offset, &val, sizeof(int32_t));
    }

    void WriteFooterFloat(uint8_t footer[540], size_t offset, float val) {
        std::memcpy(footer + offset, &val, sizeof(float));
    }

    struct ParkourExWriter {
        LevelFileData& out;
        int32_t nextUid = 100;

        ParkourExWriter(LevelFileData& target, int stageId, int32_t spawnX, int32_t spawnY,
                        float goldTime, float star3Time, float star2Time)
            : out(target) {
            out = LevelFileData{};
            out.valid = true;
            out.levelIndex = 1000 + stageId;
            out.footerSize = sizeof(out.footer);
            WriteFooterInt32(out.footer, 36, 10);
            WriteFooterInt32(out.footer, 56, spawnX);
            WriteFooterInt32(out.footer, 60, spawnY);
            WriteFooterFloat(out.footer, 160, goldTime);
            WriteFooterFloat(out.footer, 164, star3Time);
            WriteFooterFloat(out.footer, 168, star2Time);
            WriteFooterFloat(out.footer, 172, star2Time * 1.4f);
        }

        RawGameRectData& Add(int32_t tid, float x1, float y1, float x2, float y2,
                             int32_t passable, int32_t layer,
                             float param1 = 0.0f, float param2 = 0.0f,
                             float orbitPhase = 0.0f) {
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
            r.orbitPhase = orbitPhase;
            r.param1 = param1;
            r.param2 = param2;
            r.colorR = r.colorG = r.colorB = r.colorA = 255;
            out.rects.push_back(r);
            return out.rects.back();
        }

        RawGameRectData& AddCatalog(int tid, float x1, float y1, float w = -1.0f, float h = -1.0f,
                                    float param1 = 0.0f, float param2 = 0.0f, float orbitPhase = 0.0f,
                                    bool useDefaultParams = true) {
            RawGameRectData r = InkMechCatalog::MakeRawRect(tid, nextUid++, x1, y1, w, h,
                                                            param1, param2, orbitPhase, useDefaultParams);
            out.rects.push_back(r);
            return out.rects.back();
        }

        void Cliff(float x1, float y1, float x2, float y2) { Add(7, x1, y1, x2, y2, 0, 5); }
        void Pool(float x1, float y1, float x2, float y2)  { Add(22, x1, y1, x2, y2, 1, 4); }
        void Pearl(float cx, float cy)                     { Add(57, cx - 14.0f, cy - 14.0f, cx + 14.0f, cy + 14.0f, 1, 8); }
        void Gate(float x1, float y2)                      { Add(58, x1, y2 - 58.0f, x1 + 46.0f, y2, 1, 7); }
        void Spikes(float x1, float y1, float x2, float y2){ Add(115, x1, y1, x2, y2, 1, 7); }
        void StoneLamp(float x1, float y2)                 { Add(185, x1, y2 - 48.0f, x1 + 24.0f, y2, 1, 4); }
        void Swallow(float x1, float y2)                   { Add(204, x1, y2 - 24.0f, x1 + 24.0f, y2, 1, 12); }
        void Bamboo(int32_t tid, float x1, float y2, float w, float h) {
            Add(tid, x1, y2 - h, x1 + w, y2, 1, 4);
        }
        void SpringPad(float cx, float footY, float w = 36.0f) {
            Add(InkTid::kSpringPad, cx - w * 0.5f, footY - 14.0f, cx + w * 0.5f, footY, 1, 7);
        }
        void FlameVent(float cx, float footY, float h = 68.0f, float period = 2.4f, float phase01 = 0.0f) {
            Add(InkTid::kFlameVent, cx - 15.0f, footY - h, cx + 15.0f, footY, 1, 7, period, 0.0f, phase01);
        }
        void PogoSaw(float cx, float cy, float velX = 0.0f, float durX = 0.0f, float pauseX = 0.25f,
                     float velY = 0.0f, float durY = 0.0f, float pauseY = 0.25f) {
            RawGameRectData& r = AddCatalog(InkTid::kPogoSaw, cx - 18.0f, cy - 18.0f);
            // ProcessAnimation flips curMoveDir from 0 -> -moveDir on frame 1 when resetOnLoop == 0
            if (durX > 0.01f) r.moveDirX = -1;
            if (durY > 0.01f) r.moveDirY = -1;
            r.moveVelX = velX; r.moveDurationX = durX; r.movePauseX = pauseX;
            r.moveVelY = velY; r.moveDurationY = durY; r.movePauseY = pauseY;
        }
        void OrbitPogoSaw(float cx, float cy, float radius, float orbitSpeed = 30.0f, float phaseRad = 0.0f) {
            RawGameRectData& r = AddCatalog(InkTid::kPogoSaw, cx - 18.0f, cy - 18.0f);
            r.orbitRadius = radius;
            r.orbitSpeed = orbitSpeed;
            r.orbitPhase = phaseRad;
        }
        void ArmoredPogoDrone(float cx, float cy, float velX = 0.0f, float durX = 0.0f, float pauseX = 0.25f,
                              float velY = 0.0f, float durY = 0.0f, float pauseY = 0.25f, float bounceMul = 1.0f) {
            RawGameRectData& r = AddCatalog(InkTid::kArmoredPogoDrone, cx - 26.0f, cy - 11.0f,
                                            52.0f, 22.0f, bounceMul, 0.0f, 0.0f, false);
            if (durX > 0.01f) r.moveDirX = -1;
            if (durY > 0.01f) r.moveDirY = -1;
            r.moveVelX = velX; r.moveDurationX = durX; r.movePauseX = pauseX;
            r.moveVelY = velY; r.moveDurationY = durY; r.movePauseY = pauseY;
        }
        void PogoNode(float cx, float cy, float respawnSec = 2.2f, float bounceMul = 0.96f) {
            AddCatalog(InkTid::kPogoNode, cx - 13.0f, cy - 13.0f, 26.0f, 26.0f, respawnSec, bounceMul, 0.0f, false);
        }
        void CrumbleWall(float x1, float y1, float x2, float y2, float crumbleSec = 0.65f, float respawnSec = 2.6f) {
            AddCatalog(InkTid::kCrumbleWall, x1, y1, x2 - x1, y2 - y1, crumbleSec, respawnSec, 0.0f, false);
        }
        void DominoTile(float x1, float y1, float w = 40.0f, float h = 16.0f,
                        float chainDelay = 0.15f, float collapseSec = 0.34f, float respawnSec = 3.0f) {
            AddCatalog(InkTid::kDominoTile, x1, y1, w, h, chainDelay, collapseSec, respawnSec, false);
        }
        void DominoBridge(float startX, float startY, int count, float tileW = 40.0f, float gap = 4.0f,
                          float stepY = 0.0f, float chainDelay = 0.15f, float collapseSec = 0.34f, float respawnSec = 3.0f) {
            for (int i = 0; i < count; ++i) {
                DominoTile(startX + (float)i * (tileW + gap), startY + (float)i * stepY,
                           tileW, 16.0f, chainDelay, collapseSec, respawnSec);
            }
        }
        void StageCheckpoint(float cx, float footY) {
            AddCatalog(InkTid::kCheckpoint, cx - 13.0f, footY - 44.0f);
        }
        void RetractSpikes(float x1, float y1, float x2, float y2, float period = 2.4f, float phase01 = 0.0f) {
            AddCatalog(InkTid::kRetractSpikes, x1, y1, x2 - x1, y2 - y1, period, 0.0f, phase01, false);
        }
        void DashCrystal(float cx, float cy, float respawnSec = 2.0f) {
            AddCatalog(InkTid::kDashCrystal, cx - 12.0f, cy - 12.0f, 24.0f, 24.0f, respawnSec, 0.0f, 0.0f, false);
        }
        void BoostRing(float cx, float cy, float angleDeg, float speed = 500.0f) {
            Add(InkTid::kBoostRing, cx - 19.0f, cy - 19.0f, cx + 19.0f, cy + 19.0f, 1, 8, angleDeg, speed);
        }
        void ResonanceBell(float cx, float topY, int channel = 0, float radius = 190.0f) {
            Add(InkTid::kResonanceBell, cx - 17.0f, topY, cx + 17.0f, topY + 38.0f, 1, 8, (float)channel, radius);
        }
    };
}

namespace InkStagesParkourEx {

void BuildStage45Bamboo(LevelFileData& out) {
    // Stage 45 · 竹海 (BAMBOO, Category: Parkour, Mood 10 BambooMist, bgIdx 13, 3 Cinnabar Seals, 2 Checkpoints)
    // Celeste x Hollow Knight White Palace high-flow emerald canopy parkour (zero cramped ceilings).
    ParkourExWriter w(out, 44, 4936, 5048, 34.0f, 52.0f, 78.0f);

    // Spawn Pagoda Courtyard (250px wide wet-slate terrace, high pavilion eave framing, zero nearby hazards)
    w.Cliff(4780.0f, 4760.0f, 4826.0f, 5360.0f);
    w.Cliff(4764.0f, 4888.0f, 4918.0f, 4916.0f); // High upturned pagoda eave (164px headroom)
    w.Cliff(4826.0f, 5080.0f, 5076.0f, 5360.0f);
    w.Bamboo(316, 4836.0f, 5080.0f, 46.0f, 102.0f);
    w.Bamboo(317, 4882.0f, 5080.0f, 44.0f, 94.0f);
    w.StoneLamp(4872.0f, 5080.0f);
    w.Swallow(4990.0f, 5080.0f);
    w.Bamboo(318, 5004.0f, 5080.0f, 44.0f, 96.0f);
    w.StoneLamp(5038.0f, 5080.0f);

    // Section 1: Emerald Mist Pool & Opening Wind-Canopy Launch -> Wet Reflective Temple Roof #1
    // Pool includes a center mossy lotus stone + Bamboo SpringPad so splashing down never softlocks!
    w.Cliff(5076.0f, 5246.0f, 5440.0f, 5360.0f);
    w.Pool(5080.0f, 5186.0f, 5436.0f, 5246.0f);
    w.Cliff(5226.0f, 5172.0f, 5290.0f, 5246.0f);
    w.SpringPad(5258.0f, 5172.0f);

    w.BoostRing(5146.0f, 5024.0f, -18.0f, 510.0f);
    w.BoostRing(5294.0f, 4968.0f, -8.0f, 500.0f);
    w.Pearl(5372.0f, 4914.0f); // Cinnabar Seal #1 on high glide arc

    // Wet Reflective Pagoda Roof #1 (36px thick for full-strength SSR reflection)
    w.Cliff(5440.0f, 4992.0f, 5610.0f, 5028.0f);
    w.StoneLamp(5468.0f, 4992.0f);
    w.Swallow(5528.0f, 4992.0f);
    w.Bamboo(317, 5556.0f, 4992.0f, 42.0f, 92.0f);

    // Warm-up PogoSaw + ResonanceBell mid-air chime reset -> Checkpoint #1 Sanctuary
    w.PogoSaw(5702.0f, 4992.0f);
    w.ResonanceBell(5804.0f, 4912.0f, 0, 185.0f);

    w.Cliff(5888.0f, 4968.0f, 6072.0f, 5360.0f);
    w.StoneLamp(5914.0f, 4968.0f);
    w.StageCheckpoint(5968.0f, 4968.0f);
    w.Bamboo(316, 6018.0f, 4968.0f, 46.0f, 98.0f);

    // Section 2: Moving Linear + Orbital PogoSaws, PogoNode (BreakNode) & ResonanceBell Canopy Chain
    w.PogoSaw(6148.0f, 4964.0f, 52.0f, 1.5f, 0.22f);              // Horizontal glide rail (6148..6226)
    w.PogoNode(6316.0f, 4936.0f, 2.2f, 0.96f);                    // Mid-air BreakNode bounce
    w.OrbitPogoSaw(6444.0f, 4944.0f, 44.0f, 30.0f, 4.7124f);      // Orbital arc saw (6400..6488)
    w.ResonanceBell(6554.0f, 4872.0f, 0, 190.0f);                 // Chime pogo + dash/jump reset!
    w.Pearl(6628.0f, 4816.0f);                                    // Cinnabar Seal #2 above bell arc

    // Wet Reflective Temple Roof #2 (CrumbleWall Climb Staging Terrace)
    w.Cliff(6650.0f, 4932.0f, 6792.0f, 4968.0f);
    w.StoneLamp(6680.0f, 4932.0f);
    w.Bamboo(318, 6734.0f, 4932.0f, 44.0f, 96.0f);

    // Section 3: Open-Sky CrumbleWall Canopy Bounce Climb (76px golden chimney width) -> Checkpoint #2 Summit
    w.CrumbleWall(6858.0f, 4808.0f, 6880.0f, 4932.0f, 0.65f, 2.6f);
    w.CrumbleWall(6760.0f, 4716.0f, 6782.0f, 4840.0f, 0.65f, 2.6f);
    w.PogoNode(6820.0f, 4724.0f, 2.0f, 0.96f);                    // Mid-climb bonus pogo booster
    w.CrumbleWall(6858.0f, 4624.0f, 6880.0f, 4748.0f, 0.65f, 2.6f);
    w.CrumbleWall(6760.0f, 4532.0f, 6782.0f, 4656.0f, 0.65f, 2.6f);
    w.DashCrystal(6846.0f, 4552.0f, 2.0f);                        // Clean crest refresh onto summit

    w.Cliff(6912.0f, 4576.0f, 7112.0f, 5360.0f);
    w.StoneLamp(6942.0f, 4576.0f);
    w.StageCheckpoint(6996.0f, 4576.0f);
    w.Bamboo(316, 7048.0f, 4576.0f, 46.0f, 102.0f);
    w.Swallow(7078.0f, 4576.0f);

    // Section 4: Grand Finale — Triple-BoostRing + PogoSaw + ResonanceBell Aerial Sprint -> Cinnabar Torii Gate!
    w.BoostRing(7182.0f, 4536.0f, 8.0f, 510.0f);                  // Finale Ring #1: exhilarating canopy glide
    w.PogoSaw(7324.0f, 4578.0f);                                  // Mid-sprint pogo rebound
    w.BoostRing(7446.0f, 4524.0f, -26.0f, 530.0f);                // Finale Ring #2: soaring upward launch
    w.ResonanceBell(7574.0f, 4444.0f, 0, 190.0f);                 // Sky-bell gong + aerial refresh
    w.Pearl(7646.0f, 4402.0f);                                    // Cinnabar Seal #3 at soaring apex
    w.PogoSaw(7678.0f, 4504.0f, 44.0f, 1.3f, 0.20f);              // Gliding saw (7678..7735)
    w.BoostRing(7846.0f, 4476.0f, -14.0f, 520.0f);                // Finale Ring #3: victory gale into Torii!

    // Bamboo Summit Shrine Exit Sanctuary
    w.Cliff(7956.0f, 4496.0f, 8220.0f, 5360.0f);
    w.Cliff(8220.0f, 4260.0f, 8268.0f, 5360.0f);
    w.Bamboo(316, 7966.0f, 4496.0f, 44.0f, 102.0f);
    w.StoneLamp(7994.0f, 4496.0f);
    w.Swallow(8042.0f, 4496.0f);
    w.Gate(8076.0f, 4496.0f);
    w.StoneLamp(8156.0f, 4496.0f);
    w.Bamboo(317, 8166.0f, 4496.0f, 46.0f, 106.0f);
}

void BuildStage46Forge(LevelFileData& out) {
    // Stage 46 · 熔渊 (FORGE, Category: Parkour, Mood 12 VolcanicForge, bgIdx 15, 3 Cinnabar Seals, 3 Checkpoints)
    // Ori Volcano Escape x Dead Cells Foundry Sprint across obsidian domino spans, armored drone pogos & chimney climb.
    ParkourExWriter w(out, 45, 4930, 5048, 36.0f, 56.0f, 84.0f);

    // Spawn Obsidian Bridgehead (254px wide reflective basalt terrace, dramatic high foundry beam, zero nearby hazards)
    w.Cliff(4780.0f, 4720.0f, 4830.0f, 5360.0f);
    w.Cliff(4830.0f, 4868.0f, 4950.0f, 4904.0f); // High basalt foundry beam (176px headroom)
    w.Cliff(4830.0f, 5080.0f, 5084.0f, 5360.0f);
    w.StoneLamp(4868.0f, 5080.0f);
    w.StoneLamp(5044.0f, 5080.0f);

    // Section 1: 9-Tile Obsidian DominoBridge Full-Speed Sprint & Alternating Periodic RetractSpikes Piers
    w.DominoBridge(5090.0f, 5080.0f, 9, 40.0f, 4.0f, 0.0f, 0.15f, 0.34f, 3.0f); // Spans 5090..5482
    w.PogoSaw(5286.0f, 5004.0f);                  // 58px headroom for pure sprint; jump-pogo to snag Seal #1!
    w.Pearl(5286.0f, 4934.0f);                    // Cinnabar Seal #1 above DominoBridge #1

    // Magma Abyss Floor under Bridge #1 (wall-to-wall spikes + deep atmospheric furnace geysers)
    w.Cliff(5084.0f, 5236.0f, 5516.0f, 5360.0f);
    w.Spikes(5084.0f, 5220.0f, 5516.0f, 5236.0f);
    w.FlameVent(5200.0f, 5236.0f, 68.0f, 2.6f, 0.0f);
    w.FlameVent(5380.0f, 5236.0f, 68.0f, 2.6f, 0.5f);

    // Pier #1 & Pier #2 with alternating Periodic RetractSpikes timing windows
    w.Cliff(5516.0f, 5080.0f, 5612.0f, 5360.0f);
    w.RetractSpikes(5536.0f, 5064.0f, 5592.0f, 5080.0f, 2.4f, 0.0f);

    w.Cliff(5716.0f, 5056.0f, 5812.0f, 5360.0f);
    w.RetractSpikes(5736.0f, 5040.0f, 5792.0f, 5056.0f, 2.4f, 0.50f);

    // Checkpoint #1: Forge Anvil Terrace
    w.Cliff(5912.0f, 5040.0f, 6104.0f, 5360.0f);
    w.StoneLamp(5942.0f, 5040.0f);
    w.StageCheckpoint(5992.0f, 5040.0f);
    w.StoneLamp(6064.0f, 5040.0f);

    // Section 2: ArmoredPogoDrone Chain Over Molten Abyss + Diagonal BoostRing Thermal Vents
    w.Cliff(6104.0f, 5240.0f, 6836.0f, 5360.0f);
    w.Spikes(6104.0f, 5224.0f, 6646.0f, 5240.0f);
    w.Spikes(6698.0f, 5224.0f, 6836.0f, 5240.0f);
    w.FlameVent(6246.0f, 5240.0f, 70.0f, 2.5f, 0.00f);
    w.FlameVent(6420.0f, 5240.0f, 70.0f, 2.5f, 0.33f);
    w.FlameVent(6560.0f, 5240.0f, 70.0f, 2.5f, 0.66f);
    w.FlameVent(6766.0f, 5240.0f, 70.0f, 2.5f, 0.20f);

    w.ArmoredPogoDrone(6198.0f, 5032.0f, 0.0f, 0.0f, 0.25f, 0.0f, 0.0f, 0.25f, 1.12f); // Stationary entry drone
    w.ArmoredPogoDrone(6302.0f, 5016.0f, 46.0f, 1.4f, 0.22f, 0.0f, 0.0f, 0.25f, 1.12f); // Horizontal patrol (6302..6366)
    w.ArmoredPogoDrone(6472.0f, 4986.0f, 0.0f, 0.0f, 0.25f, 34.0f, 1.2f, 0.22f, 1.15f); // Vertical hover (4986..5027)
    w.Pearl(6472.0f, 4892.0f);                                                          // Cinnabar Seal #2 above Drone #3

    // Diagonal BoostRing Forge Vents soaring over timed-spike furnace pillar
    w.BoostRing(6592.0f, 4976.0f, -42.0f, 560.0f);
    w.Cliff(6646.0f, 4992.0f, 6698.0f, 5360.0f);
    w.RetractSpikes(6650.0f, 4976.0f, 6694.0f, 4992.0f, 2.2f, 0.25f);
    w.BoostRing(6718.0f, 4902.0f, -10.0f, 500.0f);

    // Checkpoint #2: Smelter Overlook
    w.Cliff(6836.0f, 4916.0f, 7036.0f, 5360.0f);
    w.StoneLamp(6866.0f, 4916.0f);
    w.StageCheckpoint(6920.0f, 4916.0f);
    w.StoneLamp(6992.0f, 4916.0f);

    // Section 3: 6-Tile Ascending Obsidian Domino Stair-Bridge + Timed Spike Landing + Drone Cleft
    w.DominoBridge(7044.0f, 4912.0f, 6, 40.0f, 6.0f, -12.0f, 0.16f, 0.36f, 3.0f); // Spans 7044..7314, rises 4912..4852
    w.Cliff(7348.0f, 4844.0f, 7488.0f, 5360.0f);
    w.RetractSpikes(7382.0f, 4828.0f, 7446.0f, 4844.0f, 2.3f, 0.0f);
    w.StoneLamp(7460.0f, 4844.0f);
    w.ArmoredPogoDrone(7566.0f, 4832.0f, 0.0f, 0.0f, 0.25f, 0.0f, 0.0f, 0.25f, 1.12f);

    // Section 4: Checkpoint #3 & CrumbleWall Foundry Chimney Climb -> Upper Forge Sanctuary Exit!
    w.Cliff(7644.0f, 4836.0f, 7784.0f, 5360.0f);
    w.StoneLamp(7674.0f, 4836.0f);
    w.StageCheckpoint(7716.0f, 4836.0f);

    // Alternating CrumbleWall Chimney (78px interior shaft) + Center Thermal Up-Vent BoostRing
    w.CrumbleWall(7844.0f, 4708.0f, 7866.0f, 4836.0f, 0.65f, 2.5f);
    w.CrumbleWall(7744.0f, 4616.0f, 7766.0f, 4744.0f, 0.65f, 2.5f);
    w.BoostRing(7805.0f, 4608.0f, -82.0f, 550.0f); // Upward thermal forge vent centered cleanly in shaft
    w.CrumbleWall(7844.0f, 4496.0f, 7866.0f, 4624.0f, 0.65f, 2.5f);
    w.CrumbleWall(7744.0f, 4404.0f, 7766.0f, 4532.0f, 0.65f, 2.5f);
    w.DashCrystal(7832.0f, 4424.0f, 2.0f);         // Aerial crest refresh onto Sanctuary
    w.Pearl(7805.0f, 4376.0f);                     // Cinnabar Seal #3 at chimney apex!

    // Upper Forge Sanctuary Exit
    w.Cliff(7900.0f, 4440.0f, 8180.0f, 5360.0f);
    w.Cliff(8180.0f, 4200.0f, 8230.0f, 5360.0f);
    w.StoneLamp(7936.0f, 4440.0f);
    w.Gate(8034.0f, 4440.0f);
    w.StoneLamp(8124.0f, 4440.0f);
}

} // namespace InkStagesParkourEx
