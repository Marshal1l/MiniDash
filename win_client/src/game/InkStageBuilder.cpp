#include "game/InkStageBuilder.h"
#include <algorithm>
#include <cstring>

namespace {
    constexpr InkStageMeta kInkStages[] = {
        { 0, 0, 0, "STAGE 1",  "关卡 1",  "NEON PEAKS",     "霓虹孤峰",   14.5f, 21.0f, 32.0f },
        { 1, 1, 1, "STAGE 2",  "关卡 2",  "CYBER BAMBOO",   "赤霓竹林",   17.5f, 25.0f, 38.0f },
        { 2, 2, 2, "STAGE 3",  "关卡 3",  "STORM PAGODA",   "雨夜霓塔",   20.5f, 29.0f, 44.0f },
        { 3, 3, 3, "STAGE 4",  "关卡 4",  "BLOOD SANCTUM",  "血月霓殿",   35.0f, 55.0f, 80.0f },
        { 4, 2, 5, "STAGE 5",  "关卡 5",  "LASER SWITCH",   "激光开关",   21.0f, 30.0f, 45.0f },
        { 5, 1, 5, "STAGE 6",  "关卡 6",  "CONVEYOR BLITZ", "传送带突进", 22.0f, 32.0f, 48.0f },
        { 6, 2, 5, "STAGE 7",  "关卡 7",  "ELEVATOR SHAFT", "升降竖井",   24.0f, 35.0f, 52.0f },
        { 7, 2, 6, "STAGE 8",  "关卡 8",  "PORTAL FOLD",    "传送门折叠", 23.0f, 33.0f, 50.0f },
        { 8, 3, 6, "STAGE 9",  "关卡 9",  "PURGE ESCAPE",   "光墙追逐",   20.0f, 29.0f, 42.0f },
        { 9, 3, 6, "STAGE 10", "关卡 10", "MECHA BOSS",     "浮空首领",   42.0f, 65.0f, 95.0f }
    };

    void WriteFooterInt32(uint8_t footer[540], size_t offset, int32_t val) {
        std::memcpy(footer + offset, &val, sizeof(int32_t));
    }

    void WriteFooterFloat(uint8_t footer[540], size_t offset, float val) {
        std::memcpy(footer + offset, &val, sizeof(float));
    }

    struct StageWriter {
        LevelFileData& out;
        int32_t nextUid = 100;

        StageWriter(LevelFileData& target, const InkStageMeta& meta, int32_t spawnX, int32_t spawnY)
            : out(target) {
            out = LevelFileData{};
            out.valid = true;
            out.levelIndex = 1000 + meta.id;
            out.footerSize = sizeof(out.footer);
            WriteFooterInt32(out.footer, 36, 10);
            WriteFooterInt32(out.footer, 56, spawnX);
            WriteFooterInt32(out.footer, 60, spawnY);
            WriteFooterFloat(out.footer, 160, meta.goldTime);
            WriteFooterFloat(out.footer, 164, meta.star3Time);
            WriteFooterFloat(out.footer, 168, meta.star2Time);
            WriteFooterFloat(out.footer, 172, meta.star2Time * 1.4f);
        }

        RawGameRectData& Add(int32_t tid, float x1, float y1, float x2, float y2,
                             int32_t passable, int32_t layer,
                             int32_t moveDirX = 1, float moveVelX = 0.0f, float moveDurX = 0.0f, float movePauseX = 0.0f,
                             int32_t moveDirY = 1, float moveVelY = 0.0f, float moveDurY = 0.0f, float movePauseY = 0.0f,
                             float param1 = 0.0f, float param2 = 0.0f,
                             int32_t isFreeSize = 0,
                             float orbitPhase = 0.0f, float orbitSpeed = 0.0f, float orbitRadius = 0.0f,
                             int32_t orbitPendulumMode = 0, float orbitAmp = 0.0f) {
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
            r.isFreeSize = isFreeSize;
            r.scale = 1.0f;
            r.moveDirX = moveDirX;
            r.moveVelX = moveVelX;
            r.moveDurationX = moveDurX;
            r.movePauseX = movePauseX;
            r.moveDirY = moveDirY;
            r.moveVelY = moveVelY;
            r.moveDurationY = moveDurY;
            r.movePauseY = movePauseY;
            r.orbitPhase = orbitPhase;
            r.orbitSpeed = orbitSpeed;
            r.orbitRadius = orbitRadius;
            r.orbitPendulumMode = orbitPendulumMode;
            r.orbitAmp = orbitAmp;
            r.param1 = param1;
            r.param2 = param2;
            r.colorR = r.colorG = r.colorB = r.colorA = 255;
            out.rects.push_back(r);
            return out.rects.back();
        }

        void Cliff(float x1, float y1, float x2, float y2)      { Add(7, x1, y1, x2, y2, 0, 5); }
        void BreakScreen(float x1, float y1, float x2, float y2){ Add(15, x1, y1, x2, y2, 0, 6); }
        void Lantern(float cx, float cy)                        { Add(177, cx - 15.0f, cy - 22.0f, cx + 15.0f, cy + 22.0f, 1, 8); }
        void Spikes(float x1, float y1, float x2, float y2)     { Add(115, x1, y1, x2, y2, 1, 7); }
        void Saw(float cx, float cy, float velY, float durY, float pauseY = 0.2f) {
            Add(26, cx - 20.0f, cy - 20.0f, cx + 20.0f, cy + 20.0f, 1, 8, 1, 0.0f, 0.0f, 0.0f, 1, velY, durY, pauseY);
        }
        void Wisp(float cx, float cy, float velX = 0.0f, float durX = 0.0f, float pauseX = 0.25f) {
            Add(173, cx - 15.0f, cy - 15.0f, cx + 15.0f, cy + 15.0f, 1, 8,
                1, velX, durX, pauseX, 1, 0.0f, 0.0f, 0.0f);
        }
        void OrbitWisp(float cx, float cy, float radius, float speed, float phase = 0.0f) {
            Add(173, cx - 15.0f, cy - 15.0f, cx + 15.0f, cy + 15.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f,
                0.0f, 0.0f, 0, phase, speed, radius, 0, 0.0f);
        }
        void Oni(float cx, float footY, float speed = 72.0f, float range = 70.0f) {
            Add(901, cx - 11.0f, footY - 28.0f, cx + 11.0f, footY, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, speed, range);
        }
        void Crow(float cx, float cy, float speed = 92.0f) {
            Add(195, cx - 17.0f, cy - 17.0f, cx + 17.0f, cy + 17.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, speed, 0.0f);
        }
        void TalismanSpirit(float cx, float cy, float fireInterval = 2.35f, float velY = 26.0f, float durY = 1.4f) {
            Add(902, cx - 14.0f, cy - 14.0f, cx + 14.0f, cy + 14.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, velY, durY, 0.15f, fireInterval, 0.0f);
        }
        void Raft(float x1, float y1, float w, float velX, float durX, float pauseX = 0.2f) {
            Add(412, x1, y1, x1 + w, y1 + 16.0f, 0, 6, 1, velX, durX, pauseX, 1, 0.0f, 0.0f, 0.0f);
        }
        void SinkSlab(float x1, float y1, float w = 64.0f, float h = 18.0f) {
            Add(68, x1, y1, x1 + w, y1 + h, 0, 6);
        }
        void FrostSlab(float x1, float y1, float w, float h = 22.0f) {
            Add(679, x1, y1, x1 + w, y1 + h, 0, 6);
        }
        void SpringPad(float cx, float footY, float w = 36.0f) {
            Add(903, cx - w * 0.5f, footY - 14.0f, cx + w * 0.5f, footY, 1, 7);
        }
        void Pool(float x1, float y1, float x2, float y2) {
            Add(22, x1, y1, x2, y2, 1, 4);
        }
        void Pendulum(float pivotX, float pivotY, float len) {
            Add(182, pivotX, pivotY, pivotX, pivotY + len, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1);
        }
        void Pearl(float cx, float cy)                          { Add(57, cx - 14.0f, cy - 14.0f, cx + 14.0f, cy + 14.0f, 1, 8); }
        void Gate(float x1, float y2)                           { Add(58, x1, y2 - 58.0f, x1 + 46.0f, y2, 1, 7); }
        void StoneLamp(float x1, float y2)                      { Add(185, x1, y2 - 48.0f, x1 + 24.0f, y2, 1, 4); }
        void Bamboo(int32_t tid, float x1, float y2, float w, float h) { Add(tid, x1, y2 - h, x1 + w, y2, 1, 4); }
        void Swallow(float x1, float y2)                        { Add(204, x1, y2 - 24.0f, x1 + 24.0f, y2, 1, 12); }
        void Boss(float cx, float footY, float arenaLeft, float arenaRight) {
            Add(904, cx - 19.0f, footY - 46.0f, cx + 19.0f, footY, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, arenaLeft, arenaRight);
        }
        void Conveyor(float x1, float y1, float w, float speed) {
            Add(116, x1, y1, x1 + w, y1 + 22.0f, 0, 6,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, speed, 0.0f);
        }
        void SwitchPad(float x1, float footY, float w = 30.0f) {
            Add(905, x1, footY - 12.0f, x1 + w, footY, 0, 6);
        }
        void SwitchGate(float x1, float y1, float x2, float y2, bool startSolid) {
            Add(906, x1, y1, x2, y2, startSolid ? 0 : 1, 6,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, startSolid ? 1.0f : -1.0f, 0.0f);
        }
        void PulseLaser(float cx, float cy, float angleDeg, float period = 2.6f, float phase01 = 0.0f) {
            Add(907, cx - 14.0f, cy - 14.0f, cx + 14.0f, cy + 14.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, angleDeg, period, 0, phase01);
        }
        void Elevator(float x1, float y1, float w, float upSpeed, float stopY) {
            Add(908, x1, y1, x1 + w, y1 + 18.0f, 0, 6,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, upSpeed, stopY);
        }
        void PurgeWall(float x1, float y1, float x2, float y2, float rightSpeed, float stopX) {
            Add(909, x1, y1, x2, y2, 1, 9,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, rightSpeed, stopX);
        }
        void Boss2(float cx, float cy, float arenaLeft, float arenaRight, float floorY) {
            Add(910, cx - 32.0f, cy - 32.0f, cx + 32.0f, cy + 32.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, arenaLeft, arenaRight, 0, floorY);
        }
        void DormantCrow(float cx, float cy, float speed = 88.0f) {
            Add(195, cx - 17.0f, cy - 17.0f, cx + 17.0f, cy + 17.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, speed, 910.0f);
        }
        void WarpPortal(float cx, float cy, int pairId) {
            Add(911, cx - 22.0f, cy - 22.0f, cx + 22.0f, cy + 22.0f, 1, 7,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, (float)pairId, 0.0f);
        }
        void MissileTurret(float cx, float cy, float interval = 2.4f, float initDelay = 0.7f) {
            Add(912, cx - 16.0f, cy - 16.0f, cx + 16.0f, cy + 16.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, interval, initDelay);
        }
        void FlameVent(float cx, float footY, float h = 58.0f, float period = 2.4f, float phase01 = 0.0f) {
            Add(913, cx - 15.0f, footY - h, cx + 15.0f, footY, 1, 7,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, period, 0.0f, 0, phase01);
        }
    };

    void BuildMistPeaks(LevelFileData& out) {
        StageWriter w(out, kInkStages[0], 5000, 4990);
        // Peak 1 (spawn terrace — coordinates preserved for audit16)
        w.Cliff(4940.0f, 5020.0f, 5150.0f, 5260.0f);
        w.Cliff(4900.0f, 5060.0f, 4940.0f, 5260.0f);
        w.StoneLamp(5050.0f, 5020.0f);
        w.Bamboo(316, 4952.0f, 5020.0f, 50.0f, 100.0f);
        w.Swallow(5118.0f, 5020.0f);

        // Moving bamboo raft + Pearl 1
        w.Raft(5190.0f, 5020.0f, 80.0f, 45.0f, 1.4f, 0.25f);
        w.Pearl(5260.0f, 4959.0f);

        // Peak 2 with cantilevered overhead eave, breakable bamboo screen, and patrolling Ink Oni
        w.Cliff(5360.0f, 4980.0f, 5580.0f, 5260.0f);
        w.Cliff(5440.0f, 4878.0f, 5510.0f, 4900.0f);
        w.BreakScreen(5455.0f, 4900.0f, 5479.0f, 4980.0f);
        w.Bamboo(317, 5372.0f, 4980.0f, 46.0f, 95.0f);
        w.StoneLamp(5535.0f, 4980.0f);
        w.Oni(5542.0f, 4980.0f, 60.0f, 24.0f);

        // Lower mist-lotus chasm pool & bounce spire + upper skyway orbiting moth
        w.Cliff(5580.0f, 5220.0f, 5960.0f, 5290.0f);
        w.Pool(5590.0f, 5150.0f, 5950.0f, 5220.0f);
        w.Cliff(5740.0f, 5080.0f, 5790.0f, 5220.0f);
        w.SpringPad(5765.0f, 5080.0f);
        w.Lantern(5700.0f, 4972.0f);
        w.Pearl(5765.0f, 4869.0f);
        w.OrbitWisp(5835.0f, 4878.0f, 26.0f, 32.0f);
        w.Lantern(5860.0f, 4927.0f);

        // Peak 3 with thorn hop & stationary starter Ink Shadow Wisp (coordinates preserved for audit16)
        w.Cliff(5960.0f, 4910.0f, 6120.0f, 5260.0f);
        w.Spikes(6020.0f, 4894.0f, 6060.0f, 4910.0f);
        w.Wisp(6098.0f, 4886.0f);
        w.Pearl(6135.0f, 4809.0f);

        // Sinking stone step & expanded Summit Terrace guarded by Oni + Awakening Ink Crow
        w.SinkSlab(6135.0f, 4876.0f, 56.0f, 16.0f);
        w.Cliff(6210.0f, 4840.0f, 6540.0f, 5260.0f);
        w.Cliff(6540.0f, 4890.0f, 6590.0f, 5260.0f);
        w.StoneLamp(6235.0f, 4840.0f);
        w.Oni(6290.0f, 4840.0f, 68.0f, 52.0f);
        w.Crow(6375.0f, 4755.0f, 86.0f);
        w.Bamboo(318, 6490.0f, 4840.0f, 48.0f, 100.0f);
        w.Gate(6440.0f, 4840.0f);
    }

    void BuildDuskBamboo(LevelFileData& out) {
        StageWriter w(out, kInkStages[1], 5000, 4890);
        // West dusk terrace + lower bamboo bounce ledge
        w.Cliff(4940.0f, 4920.0f, 5140.0f, 5260.0f);
        w.Cliff(4895.0f, 4965.0f, 4940.0f, 5260.0f);
        w.Bamboo(316, 4952.0f, 4920.0f, 52.0f, 105.0f);
        w.StoneLamp(5060.0f, 4920.0f);
        w.Swallow(5112.0f, 4920.0f);
        w.Cliff(5142.0f, 4990.0f, 5192.0f, 5018.0f);
        w.SpringPad(5167.0f, 4990.0f);

        // Floating eave roof + breakable screen + Pearl 1 + patrolling Oni
        w.Cliff(5210.0f, 4960.0f, 5360.0f, 4986.0f);
        w.BreakScreen(5270.0f, 4884.0f, 5294.0f, 4960.0f);
        w.Pearl(5315.0f, 4929.0f);
        w.Oni(5330.0f, 4960.0f, 58.0f, 20.0f);

        // Thorn canyon with sinking slabs, swinging crescent halberd pendulum, rest eave & orbiting moth
        w.Cliff(5380.0f, 5120.0f, 5920.0f, 5280.0f);
        for (float tx = 5390.0f; tx < 5910.0f; tx += 40.0f) {
            w.Spikes(tx, 5102.0f, tx + 40.0f, 5120.0f);
        }
        w.SinkSlab(5468.0f, 5006.0f, 62.0f, 16.0f);
        w.Pendulum(5550.0f, 4870.0f, 96.0f);
        w.Cliff(5605.0f, 5010.0f, 5675.0f, 5032.0f);
        w.SinkSlab(5718.0f, 4988.0f, 62.0f, 16.0f);
        w.Lantern(5465.0f, 4930.0f);
        w.Lantern(5635.0f, 4885.0f);
        w.Pearl(5640.0f, 4829.0f);
        w.OrbitWisp(5735.0f, 4865.0f, 28.0f, 34.0f);
        w.Lantern(5805.0f, 4920.0f);

        // Bamboo pavilion cliff guarded by Awakening Ink Crow + Oni
        w.Cliff(5940.0f, 4940.0f, 6110.0f, 5260.0f);
        w.Cliff(5995.0f, 4840.0f, 6070.0f, 4864.0f);
        w.BreakScreen(6015.0f, 4864.0f, 6039.0f, 4940.0f);
        w.StoneLamp(5965.0f, 4940.0f);
        w.Bamboo(317, 6065.0f, 4940.0f, 44.0f, 98.0f);
        w.Oni(6075.0f, 4940.0f, 65.0f, 26.0f);
        w.Crow(6060.0f, 4835.0f, 92.0f);

        // Moving raft crossing guarded by Lotus Saw & hovering Talisman Spirit (fires sliceable cinnabar ink-orbs)
        w.Raft(6140.0f, 4975.0f, 80.0f, 65.0f, 1.7f, 0.20f);
        w.Saw(6195.0f, 4905.0f, 70.0f, 1.5f, 0.15f);
        w.TalismanSpirit(6268.0f, 4852.0f, 2.30f, 26.0f, 1.4f);
        w.Lantern(6320.0f, 4912.0f);
        w.Pearl(6350.0f, 4852.0f);

        // Sunset summit guarded by patrolling Oni
        w.Cliff(6380.0f, 4860.0f, 6610.0f, 5260.0f);
        w.Cliff(6610.0f, 4905.0f, 6655.0f, 5260.0f);
        w.StoneLamp(6405.0f, 4860.0f);
        w.Oni(6440.0f, 4860.0f, 72.0f, 45.0f);
        w.StoneLamp(6580.0f, 4860.0f);
        w.Bamboo(318, 6562.0f, 4860.0f, 50.0f, 100.0f);
        w.Gate(6525.0f, 4860.0f);
    }

    void BuildStormTower(LevelFileData& out) {
        StageWriter w(out, kInkStages[2], 5000, 5030);
        // Rain ravine entry
        w.Cliff(4940.0f, 5060.0f, 5150.0f, 5280.0f);
        w.Cliff(4890.0f, 5095.0f, 4940.0f, 5280.0f);
        w.StoneLamp(5045.0f, 5060.0f);
        w.Bamboo(316, 4956.0f, 5060.0f, 46.0f, 100.0f);

        // Storm Lantern #1 -> Tower Base with flush rain-slick Frost Slab & Oni + elevated Wisp
        w.Lantern(5235.0f, 5025.0f);
        w.Cliff(5320.0f, 5040.0f, 5365.0f, 5280.0f);
        w.FrostSlab(5365.0f, 5040.0f, 74.0f, 22.0f);
        w.Cliff(5439.0f, 5040.0f, 5515.0f, 5280.0f);
        w.StoneLamp(5334.0f, 5040.0f);
        w.BreakScreen(5445.0f, 4964.0f, 5469.0f, 5040.0f);
        w.Oni(5492.0f, 5040.0f, 58.0f, 18.0f);
        w.Wisp(5494.0f, 4972.0f);

        // Solitary Ink Tower Shaft
        w.Cliff(5310.0f, 4620.0f, 5350.0f, 4950.0f);
        w.Cliff(5660.0f, 4660.0f, 5700.0f, 5280.0f);
        w.Cliff(5290.0f, 4596.0f, 5400.0f, 4620.0f);

        // Eave 1 + Bamboo Wind-Spring Pad toward Eave 2
        w.Cliff(5550.0f, 4940.0f, 5660.0f, 4962.0f);
        w.SpringPad(5588.0f, 4940.0f);
        w.StoneLamp(5626.0f, 4940.0f);

        // Eave 2 with flush Frost Slab & Pearl 1
        w.Cliff(5350.0f, 4845.0f, 5375.0f, 4867.0f);
        w.FrostSlab(5375.0f, 4845.0f, 76.0f, 22.0f);
        w.Cliff(5451.0f, 4845.0f, 5465.0f, 4867.0f);
        w.Pearl(5402.0f, 4814.0f);
        w.StoneLamp(5352.0f, 4845.0f);

        // Mid-shaft aerial lantern & lurking Awakening Ink Crow
        w.Crow(5458.0f, 4735.0f, 94.0f);
        w.Lantern(5510.0f, 4760.0f);

        // Eave 3 + Breakable bamboo screen + Oni
        w.Cliff(5555.0f, 4735.0f, 5660.0f, 4757.0f);
        w.BreakScreen(5555.0f, 4660.0f, 5579.0f, 4735.0f);
        w.Oni(5622.0f, 4735.0f, 54.0f, 26.0f);
        w.StoneLamp(5630.0f, 4735.0f);

        // Upper Eave + Crest aerial lantern -> Tower Exit Perch
        w.Cliff(5350.0f, 4645.0f, 5485.0f, 4667.0f);
        w.Lantern(5565.0f, 4605.0f);
        w.Cliff(5660.0f, 4660.0f, 5710.0f, 4686.0f);
        w.StoneLamp(5674.0f, 4660.0f);

        // Storm Sky-Bridge: sinking slabs, sky-lanterns, Lotus Saw & hovering Talisman Spirit
        w.Lantern(5735.0f, 4595.0f);
        w.SinkSlab(5755.0f, 4635.0f, 58.0f, 16.0f);
        w.Saw(5830.0f, 4615.0f, 55.0f, 1.7f, 0.20f);
        w.TalismanSpirit(5865.0f, 4512.0f, 2.25f, 24.0f, 1.3f);
        w.Pearl(5815.0f, 4504.0f);
        w.SinkSlab(5895.0f, 4605.0f, 58.0f, 16.0f);
        w.Lantern(5930.0f, 4562.0f);
        w.Pearl(5965.0f, 4518.0f);

        // Summit Pagoda Cliff guarded by Awakening Ink Crow + patrolling Oni
        w.Cliff(6000.0f, 4560.0f, 6280.0f, 4980.0f);
        w.Cliff(6280.0f, 4605.0f, 6330.0f, 4980.0f);
        w.StoneLamp(6022.0f, 4560.0f);
        w.Oni(6065.0f, 4560.0f, 68.0f, 48.0f);
        w.Crow(6075.0f, 4470.0f, 96.0f);
        w.Wisp(6135.0f, 4488.0f);
        w.StoneLamp(6235.0f, 4560.0f);
        w.Bamboo(318, 6220.0f, 4560.0f, 48.0f, 100.0f);
        w.Gate(6150.0f, 4560.0f);
    }

    void BuildBloodMoonBoss(LevelFileData& out) {
        StageWriter w(out, kInkStages[3], 5005, 5050);
        // Stone temple courtyard floor
        w.Cliff(4900.0f, 5080.0f, 5540.0f, 5300.0f);
        // Flanking temple walls + upturned roof eaves
        w.Cliff(4860.0f, 4800.0f, 4900.0f, 5300.0f);
        w.Cliff(4845.0f, 4780.0f, 4950.0f, 4805.0f);
        w.Cliff(5540.0f, 4800.0f, 5580.0f, 5300.0f);
        w.Cliff(5490.0f, 4780.0f, 5595.0f, 4805.0f);
        // Side wall-jump / high-evade eaves
        w.Cliff(4900.0f, 4968.0f, 4958.0f, 4988.0f);
        w.Cliff(5482.0f, 4968.0f, 5540.0f, 4988.0f);
        // Warm dynamic Stone Lamps & flanking bamboo silhouettes
        w.StoneLamp(4935.0f, 5080.0f);
        w.StoneLamp(5220.0f, 5080.0f);
        w.StoneLamp(5485.0f, 5080.0f);
        w.Bamboo(316, 4905.0f, 5080.0f, 46.0f, 105.0f);
        w.Bamboo(318, 5495.0f, 5080.0f, 46.0f, 105.0f);
        // Blood-Moon Armored Blade Boss (5 HP cinnabar-gold seals)
        w.Boss(5390.0f, 5080.0f, 4930.0f, 5510.0f);
    }

    void BuildLaserSwitchStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[4], 5000, 4990);
        // Safe aqueduct spawn terrace
        w.Cliff(4930.0f, 5020.0f, 5160.0f, 5260.0f);
        w.Cliff(4890.0f, 4920.0f, 4930.0f, 5260.0f);
        w.StoneLamp(5070.0f, 5020.0f);

        // Section 1: staggered vertical Pulse Lasers across aqueduct deck
        w.Cliff(5160.0f, 5020.0f, 5400.0f, 5260.0f);
        w.PulseLaser(5240.0f, 4885.0f, 90.0f, 2.5f, 0.0f);
        w.PulseLaser(5340.0f, 4885.0f, 90.0f, 2.5f, 0.5f);

        // Section 2: main gate locked from above; upper detour -> Pressure Switch + Pearl 1
        w.Cliff(5400.0f, 5020.0f, 5660.0f, 5260.0f);
        w.Cliff(5420.0f, 4946.0f, 5476.0f, 4964.0f);
        w.Cliff(5490.0f, 4892.0f, 5660.0f, 4914.0f);
        w.BreakScreen(5556.0f, 4812.0f, 5578.0f, 4892.0f);
        w.Pearl(5522.0f, 4858.0f);
        w.Oni(5602.0f, 4892.0f, 50.0f, 16.0f);
        w.SwitchPad(5622.0f, 4892.0f, 30.0f);
        w.SwitchGate(5616.0f, 4914.0f, 5636.0f, 5020.0f, true);

        // Shortcut bridge materialized by pressing the switch
        w.SwitchGate(5666.0f, 4988.0f, 5756.0f, 5008.0f, false);

        // Section 3: cross-fire pulse lasers + Talisman Spirit + Pearls 2 & 3
        w.Cliff(5760.0f, 5020.0f, 6260.0f, 5260.0f);
        w.PulseLaser(5850.0f, 4880.0f, 90.0f, 2.4f, 0.2f);
        w.Cliff(5918.0f, 4912.0f, 5990.0f, 4932.0f);
        w.Pearl(5954.0f, 4878.0f);
        w.TalismanSpirit(6045.0f, 4908.0f, 2.4f, 22.0f, 1.3f);
        w.PulseLaser(6185.0f, 4976.0f, 180.0f, 2.8f, 0.6f);
        w.StoneLamp(5795.0f, 5020.0f);

        // Summit exit platform
        w.Cliff(6310.0f, 4980.0f, 6620.0f, 5260.0f);
        w.Cliff(6620.0f, 4860.0f, 6660.0f, 5260.0f);
        w.Pearl(6375.0f, 4885.0f);
        w.StoneLamp(6450.0f, 4980.0f);
        w.Gate(6520.0f, 4980.0f);
    }

    void BuildConveyorBlitzStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[5], 5000, 4990);
        // Safe viaduct spawn
        w.Cliff(4930.0f, 5020.0f, 5140.0f, 5260.0f);
        w.Cliff(4890.0f, 4920.0f, 4930.0f, 5260.0f);
        w.StoneLamp(5065.0f, 5020.0f);

        // Right-boost conveyor with breakable screen and overhead saw
        w.Conveyor(5160.0f, 5020.0f, 260.0f, 135.0f);
        w.BreakScreen(5290.0f, 4940.0f, 5312.0f, 5020.0f);
        w.Saw(5365.0f, 4952.0f, 58.0f, 1.4f, 0.2f);

        // Safe mid-island with periodic flame vent + Pearl 1
        w.Cliff(5450.0f, 5000.0f, 5590.0f, 5260.0f);
        w.FlameVent(5520.0f, 5000.0f, 58.0f, 2.4f, 0.0f);
        w.Pearl(5520.0f, 4892.0f);

        // Left-resist conveyor facing a parryable homing missile turret + high Pearl 2
        w.Conveyor(5620.0f, 4990.0f, 240.0f, -125.0f);
        w.Cliff(5700.0f, 4906.0f, 5790.0f, 4926.0f);
        w.Pearl(5745.0f, 4872.0f);
        w.MissileTurret(5835.0f, 4885.0f, 2.2f, 0.6f);

        // Fast right-boost conveyor sprint with staggered flame vents & screen
        w.Conveyor(5900.0f, 4980.0f, 280.0f, 145.0f);
        w.FlameVent(5980.0f, 4980.0f, 56.0f, 2.2f, 0.1f);
        w.BreakScreen(6040.0f, 4900.0f, 6062.0f, 4980.0f);
        w.FlameVent(6115.0f, 4980.0f, 56.0f, 2.2f, 0.55f);

        // Final rooftop guarded by Missile Turret + Oni
        w.Cliff(6220.0f, 4960.0f, 6580.0f, 5260.0f);
        w.Cliff(6580.0f, 4860.0f, 6620.0f, 5260.0f);
        w.Pearl(6290.0f, 4874.0f);
        w.MissileTurret(6365.0f, 4868.0f, 2.3f, 0.9f);
        w.Oni(6415.0f, 4960.0f, 62.0f, 42.0f);
        w.StoneLamp(6250.0f, 4960.0f);
        w.Gate(6490.0f, 4960.0f);
    }

    void BuildElevatorShaftStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[6], 5010, 5130);
        // Bottom lobby + outer chimney walls
        w.Cliff(4940.0f, 5160.0f, 5520.0f, 5280.0f);
        w.Cliff(4900.0f, 4200.0f, 4940.0f, 5280.0f);
        w.Cliff(5520.0f, 4200.0f, 5560.0f, 5280.0f);
        w.StoneLamp(5080.0f, 5160.0f);

        // Wide triggered rising elevator centered in the shaft
        w.Elevator(5164.0f, 5142.0f, 132.0f, 46.0f, 4340.0f);

        // Side recovery ledges + Pearl alcoves along both walls
        w.Cliff(4940.0f, 5030.0f, 5060.0f, 5052.0f);
        w.Pearl(4995.0f, 4990.0f);
        w.Cliff(5400.0f, 4900.0f, 5520.0f, 4922.0f);
        w.Cliff(4940.0f, 4770.0f, 5060.0f, 4792.0f);
        w.Cliff(5400.0f, 4770.0f, 5520.0f, 4792.0f);
        w.Pearl(5465.0f, 4730.0f);
        w.Cliff(4940.0f, 4640.0f, 5060.0f, 4662.0f);
        w.Cliff(5400.0f, 4510.0f, 5520.0f, 4532.0f);
        w.Cliff(4940.0f, 4510.0f, 5060.0f, 4532.0f);
        w.Pearl(4995.0f, 4470.0f);

        // Staggered horizontal pulse lasers + aerial defenders
        w.PulseLaser(4962.0f, 4960.0f, 0.0f, 3.0f, 0.0f);
        w.Crow(5410.0f, 4860.0f, 86.0f);
        w.PulseLaser(5498.0f, 4820.0f, 180.0f, 3.0f, 0.45f);
        w.TalismanSpirit(5230.0f, 4735.0f, 2.4f, 0.0f, 0.0f);
        w.PulseLaser(4962.0f, 4690.0f, 0.0f, 3.0f, 0.25f);
        w.Crow(5060.0f, 4600.0f, 86.0f);
        w.PulseLaser(5498.0f, 4550.0f, 180.0f, 3.0f, 0.70f);
        w.MissileTurret(5480.0f, 4455.0f, 2.4f, 1.0f);

        // Top penthouse landing decks flanking elevator arrival gap
        w.Cliff(4940.0f, 4340.0f, 5152.0f, 4366.0f);
        w.Cliff(5308.0f, 4340.0f, 5520.0f, 4366.0f);
        w.StoneLamp(5340.0f, 4340.0f);
        w.Gate(5435.0f, 4340.0f);
    }

    void BuildPortalFoldStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[7], 5000, 4990);
        // Spawn rooftop
        w.Cliff(4930.0f, 5020.0f, 5160.0f, 5260.0f);
        w.Cliff(4890.0f, 4900.0f, 4930.0f, 5260.0f);
        w.StoneLamp(5040.0f, 5020.0f);

        // Spiked rooftop chasm skipped via Cyan Warp Portal Pair 0
        w.Cliff(5160.0f, 5140.0f, 5350.0f, 5280.0f);
        w.Spikes(5170.0f, 5122.0f, 5340.0f, 5140.0f);
        w.WarpPortal(5125.0f, 4985.0f, 0);
        w.Cliff(5350.0f, 4960.0f, 5610.0f, 4984.0f);
        w.WarpPortal(5385.0f, 4915.0f, 0);
        w.Pearl(5485.0f, 4920.0f);
        w.Oni(5545.0f, 4960.0f, 58.0f, 28.0f);

        // Combat roof + Magenta Warp Portal Pair 1 bypassing laser divider wall
        w.Cliff(5650.0f, 4960.0f, 5960.0f, 5260.0f);
        w.Cliff(5775.0f, 4895.0f, 5865.0f, 4916.0f);
        w.Pearl(5820.0f, 4845.0f);
        w.TalismanSpirit(5760.0f, 4835.0f, 2.35f, 18.0f, 1.2f);
        w.MissileTurret(5910.0f, 4845.0f, 2.3f, 0.8f);
        w.Cliff(5960.0f, 4740.0f, 5990.0f, 5260.0f);
        w.WarpPortal(5925.0f, 4925.0f, 1);

        w.Cliff(6030.0f, 5010.0f, 6300.0f, 5260.0f);
        w.WarpPortal(6075.0f, 4965.0f, 1);
        w.PulseLaser(6155.0f, 4870.0f, 90.0f, 2.5f, 0.25f);

        // Twin wall-jump pillars + Pearl 3 + Gold Warp Portal Pair 2 to exit roof
        w.Cliff(6260.0f, 4830.0f, 6300.0f, 5010.0f);
        w.Cliff(6370.0f, 4830.0f, 6410.0f, 5010.0f);
        w.Pearl(6335.0f, 4780.0f);
        w.WarpPortal(6230.0f, 4970.0f, 2);

        w.Cliff(6420.0f, 4930.0f, 6660.0f, 5260.0f);
        w.Cliff(6660.0f, 4820.0f, 6700.0f, 5260.0f);
        w.WarpPortal(6455.0f, 4885.0f, 2);
        w.StoneLamp(6510.0f, 4930.0f);
        w.Gate(6575.0f, 4930.0f);
    }

    void BuildPurgeEscapeStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[8], 5040, 4990);
        // Start rooftop & advancing crimson laser purge wall
        w.Cliff(4930.0f, 5020.0f, 5280.0f, 5260.0f);
        w.PurgeWall(4870.0f, 4600.0f, 4906.0f, 5280.0f, 76.0f, 6940.0f);
        w.StoneLamp(5120.0f, 5020.0f);

        // Boost conveyor sprint through breakable screen & Oni
        w.Conveyor(5280.0f, 5020.0f, 200.0f, 140.0f);
        w.BreakScreen(5380.0f, 4940.0f, 5402.0f, 5020.0f);
        w.Oni(5440.0f, 5020.0f, 56.0f, 18.0f);

        // Bounce pad jump over gap to high roof + Pearl 1 + Flame Vent
        w.Cliff(5480.0f, 5020.0f, 5560.0f, 5260.0f);
        w.SpringPad(5522.0f, 5020.0f);
        w.Pearl(5590.0f, 4855.0f);
        w.Cliff(5620.0f, 4930.0f, 5820.0f, 5260.0f);
        w.FlameVent(5720.0f, 4930.0f, 56.0f, 2.1f, 0.2f);

        // Sinking stone sprint + Crow + Pearl 2
        w.SinkSlab(5860.0f, 4950.0f, 64.0f, 18.0f);
        w.SinkSlab(5970.0f, 4960.0f, 64.0f, 18.0f);
        w.Crow(6020.0f, 4860.0f, 92.0f);
        w.Pearl(6000.0f, 4845.0f);
        w.SinkSlab(6080.0f, 4950.0f, 64.0f, 18.0f);

        // Warp portal shortcut across rooftop gap
        w.Cliff(6170.0f, 4960.0f, 6250.0f, 5260.0f);
        w.WarpPortal(6210.0f, 4920.0f, 0);
        w.Cliff(6350.0f, 5000.0f, 6620.0f, 5260.0f);
        w.WarpPortal(6390.0f, 4960.0f, 0);
        w.Oni(6530.0f, 5000.0f, 60.0f, 36.0f);

        // Final conveyor sprint + break screen + Pearl 3 + flame vent
        w.Conveyor(6620.0f, 5000.0f, 200.0f, 150.0f);
        w.BreakScreen(6700.0f, 4920.0f, 6722.0f, 5000.0f);
        w.Pearl(6720.0f, 4902.0f);
        w.FlameVent(6780.0f, 5000.0f, 56.0f, 2.0f, 0.55f);

        // Safe sanctuary roof past purge stopX=6940
        w.Cliff(6850.0f, 4980.0f, 7140.0f, 5260.0f);
        w.Cliff(7140.0f, 4860.0f, 7180.0f, 5260.0f);
        w.StoneLamp(6975.0f, 4980.0f);
        w.Gate(7045.0f, 4980.0f);
    }

    void BuildMechaBossStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[9], 5020, 5052);
        // Clean, wide, unobstructed stormy rooftop arena (ZERO bounce lanterns!)
        w.Cliff(4900.0f, 5080.0f, 5560.0f, 5300.0f);
        w.Cliff(4860.0f, 4760.0f, 4900.0f, 5300.0f);
        w.Cliff(5560.0f, 4760.0f, 5600.0f, 5300.0f);
        // Two modest low side eaves for optional laser-dodge vantage
        w.Cliff(4900.0f, 4972.0f, 4960.0f, 4992.0f);
        w.Cliff(5500.0f, 4972.0f, 5560.0f, 4992.0f);
        w.StoneLamp(4940.0f, 5080.0f);
        w.StoneLamp(5230.0f, 5080.0f);
        w.StoneLamp(5500.0f, 5080.0f);
        // Floating Mecha-Shrine Boss #2 (6 HP) + 2 dormant Phase-2 Crows
        w.Boss2(5340.0f, 4945.0f, 4930.0f, 5530.0f, 5080.0f);
        w.DormantCrow(4960.0f, 4830.0f, 88.0f);
        w.DormantCrow(5500.0f, 4830.0f, 88.0f);
    }
}

int InkStageBuilder::GetStageCount() {
    return (int)(sizeof(kInkStages) / sizeof(kInkStages[0]));
}

const InkStageMeta& InkStageBuilder::GetStageMeta(int idx) {
    int clamped = std::max(0, std::min(GetStageCount() - 1, idx));
    return kInkStages[clamped];
}

bool InkStageBuilder::BuildStage(int idx, LevelFileData& out) {
    int clamped = std::max(0, std::min(GetStageCount() - 1, idx));
    switch (clamped) {
        case 0: BuildMistPeaks(out); return true;
        case 1: BuildDuskBamboo(out); return true;
        case 2: BuildStormTower(out); return true;
        case 3: BuildBloodMoonBoss(out); return true;
        case 4: BuildLaserSwitchStage(out); return true;
        case 5: BuildConveyorBlitzStage(out); return true;
        case 6: BuildElevatorShaftStage(out); return true;
        case 7: BuildPortalFoldStage(out); return true;
        case 8: BuildPurgeEscapeStage(out); return true;
        case 9: BuildMechaBossStage(out); return true;
        default: return false;
    }
}
