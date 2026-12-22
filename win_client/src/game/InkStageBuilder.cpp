#include "game/InkStageBuilder.h"
#include <algorithm>
#include <cstring>

namespace {
    constexpr InkStageMeta kInkStages[] = {
        { 0, 0, "STAGE 1", "关卡 1", "MIST PEAKS",  "青绿孤峰", 14.5f, 21.0f, 32.0f },
        { 1, 1, "STAGE 2", "关卡 2", "DUSK BAMBOO", "残阳竹林", 17.5f, 25.0f, 38.0f },
        { 2, 2, "STAGE 3", "关卡 3", "STORM TOWER", "夜雨孤塔", 20.5f, 29.0f, 44.0f },
        { 3, 3, "STAGE 4", "关卡 4", "BLOOD MOON",  "血月禅院", 35.0f, 55.0f, 80.0f }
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
        // Overhead Cinnabar Sky-Lanterns for aerial evasion over Leap-Slam ink shockwaves
        w.Lantern(5125.0f, 4965.0f);
        w.Lantern(5315.0f, 4965.0f);
        // Warm dynamic Stone Lamps & flanking bamboo silhouettes
        w.StoneLamp(4935.0f, 5080.0f);
        w.StoneLamp(5220.0f, 5080.0f);
        w.StoneLamp(5485.0f, 5080.0f);
        w.Bamboo(316, 4905.0f, 5080.0f, 46.0f, 105.0f);
        w.Bamboo(318, 5495.0f, 5080.0f, 46.0f, 105.0f);
        // Blood-Moon Armored Blade Boss (5 HP cinnabar-gold seals)
        w.Boss(5390.0f, 5080.0f, 4930.0f, 5510.0f);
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
        default: return false;
    }
}
