#include "game/InkStagesPuzzleEx.h"
#include "game/InkMechanismCatalog.h"
#include <cstdint>
#include <cstring>

namespace {
    void WriteFooterInt32(uint8_t footer[540], size_t offset, int32_t val) {
        std::memcpy(footer + offset, &val, sizeof(int32_t));
    }

    void WriteFooterFloat(uint8_t footer[540], size_t offset, float val) {
        std::memcpy(footer + offset, &val, sizeof(float));
    }

    struct PuzzleStageWriter {
        LevelFileData& out;
        int32_t nextUid = 100;

        PuzzleStageWriter(LevelFileData& target, int32_t stageId,
                          int32_t spawnX, int32_t spawnY,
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
                             int32_t moveDirX = 1, float moveVelX = 0.0f, float moveDurX = 0.0f, float movePauseX = 0.0f,
                             int32_t moveDirY = 1, float moveVelY = 0.0f, float moveDurY = 0.0f, float movePauseY = 0.0f,
                             float param1 = 0.0f, float param2 = 0.0f,
                             int32_t isFreeSize = 0,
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
            r.param1 = param1;
            r.param2 = param2;
            r.colorR = r.colorG = r.colorB = r.colorA = 255;
            out.rects.push_back(r);
            return out.rects.back();
        }

        void Cliff(float x1, float y1, float x2, float y2) {
            Add(7, x1, y1, x2, y2, 0, 5);
        }

        void BreakScreen(float x1, float y1, float x2, float y2) {
            Add(15, x1, y1, x2, y2, 0, 6);
        }

        void Pool(float x1, float y1, float x2, float y2) {
            Add(22, x1, y1, x2, y2, 1, 4);
        }

        void Pearl(float cx, float cy) {
            Add(57, cx - 14.0f, cy - 14.0f, cx + 14.0f, cy + 14.0f, 1, 8);
        }

        void Gate(float x1, float y2) {
            Add(58, x1, y2 - 58.0f, x1 + 46.0f, y2, 1, 7);
        }

        void StoneLamp(float x1, float y2) {
            Add(185, x1, y2 - 48.0f, x1 + 24.0f, y2, 1, 4);
        }

        void TalismanSpirit(float cx, float cy, float fireInterval,
                            float velY, float durY, float respawnSec) {
            Add(InkTid::kTalismanSpirit, cx - 14.0f, cy - 14.0f, cx + 14.0f, cy + 14.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, velY, durY, 0.15f, fireInterval, respawnSec);
        }

        void SpringPad(float cx, float footY, float w = 36.0f) {
            Add(InkTid::kSpringPad, cx - w * 0.5f, footY - 14.0f, cx + w * 0.5f, footY, 1, 7);
        }

        void SwitchGate(float x1, float y1, float x2, float y2, bool startSolid, int channel) {
            Add(InkTid::kSwitchGate, x1, y1, x2, y2, startSolid ? 0 : 1, 6,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f,
                startSolid ? 1.0f : -1.0f, static_cast<float>(channel));
        }

        void SteadyLaser(float cx, float cy, float angleDeg) {
            Add(InkTid::kPulseLaser, cx - 14.0f, cy - 14.0f, cx + 14.0f, cy + 14.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, angleDeg, -1.0f, 0, 0.0f);
        }

        void WarpPortal(float cx, float cy, int pairId) {
            Add(InkTid::kWarpPortal, cx - 22.0f, cy - 22.0f, cx + 22.0f, cy + 22.0f, 1, 7,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, static_cast<float>(pairId), 0.0f);
        }

        void StageCheckpoint(float cx, float footY) {
            RawGameRectData r = InkMechCatalog::MakeRawRect(
                InkTid::kCheckpoint, nextUid++, cx - 13.0f, footY - 44.0f);
            out.rects.push_back(r);
        }

        void PrismMirror(float cx, float cy, int angleIdx) {
            Add(InkTid::kPrismMirror, cx - 16.0f, cy - 16.0f, cx + 16.0f, cy + 16.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, static_cast<float>(angleIdx & 3), 0.0f);
        }

        void LaserReceiver(float cx, float cy, int channel, bool latch) {
            Add(InkTid::kLaserReceiver, cx - 15.0f, cy - 15.0f, cx + 15.0f, cy + 15.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f,
                static_cast<float>(channel), latch ? 1.0f : 0.0f);
        }

        void PushBlock(float x1, float y1) {
            Add(InkTid::kPushBlock, x1, y1, x1 + 30.0f, y1 + 30.0f, 0, 7);
        }

        void WeightPlate(float cx, float footY, int channel, float w = 38.0f, bool ceiling = false) {
            RawGameRectData& r = Add(InkTid::kWeightPlate,
                                     cx - w * 0.5f, ceiling ? footY : (footY - 10.0f),
                                     cx + w * 0.5f, ceiling ? (footY + 10.0f) : footY,
                                     0, 6,
                                     1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f,
                                     static_cast<float>(channel), 0.0f);
            r.flipY = ceiling ? 1 : 0;
        }

        void YinYangStele(float cx, float footY) {
            Add(InkTid::kYinYangStele, cx - 13.0f, footY - 44.0f, cx + 13.0f, footY, 1, 7);
        }

        void MeltChain(float cx, float y1, float y2, int channel) {
            Add(InkTid::kMeltChain, cx - 7.0f, y1, cx + 7.0f, y2, 1, 7,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, static_cast<float>(channel), 0.0f);
        }

        void YinYangBlock(float x1, float y1, float x2, float y2, int phase) {
            Add(InkTid::kYinYangBlock, x1, y1, x2, y2, (phase == 0) ? 0 : 1, 6,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f,
                (phase != 0) ? 1.0f : 0.0f, 0.0f);
        }

        void HiddenBridge(float x1, float y1, float x2, float y2, int channel, bool invert = false) {
            Add(InkTid::kHiddenBridge, x1, y1, x2, y2, invert ? 0 : 1, 6,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f,
                static_cast<float>(channel), invert ? 1.0f : 0.0f);
        }

        void GravityField(float x1, float y1, float x2, float y2, int channel = 0) {
            Add(InkTid::kGravityField, x1, y1, x2, y2, 1, 4,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, static_cast<float>(channel), 0.0f);
        }

        void SplitPrism(float cx, float cy, int mode) {
            Add(InkTid::kSplitPrism, cx - 17.0f, cy - 17.0f, cx + 17.0f, cy + 17.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, static_cast<float>(mode & 3), 0.0f);
        }

        void ResonanceBell(float cx, float topY, int channel = 0, float radius = 185.0f) {
            Add(InkTid::kResonanceBell, cx - 17.0f, topY, cx + 17.0f, topY + 38.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f,
                static_cast<float>(channel), radius);
        }
    };
}

namespace InkStagesPuzzleEx {

void BuildStage47Shrine(LevelFileData& out) {
    // Stage 47 · 沉祠 (SHRINE, Mood 11 SunkenShrine, bgIdx 14, Category: Puzzle)
    // 3 Interconnected Sunken Shrine Chambers:
    //   1) Anti-Gravity IronBox -> Inverted Ceiling WeightPlate (ch=1) -> Gate #1
    //   2) SplitPrism + PrismMirror Dual Simultaneous Receivers (ch=2 & ch=3) -> Gate #2, Cloud Bridge & Gate #3
    //   3) Mid-Air ResonanceBell Yin-Yang Phase Abyss + Sonic Screen Shatter -> Torii Exit Gate
    PuzzleStageWriter w(out, 46, 4896, 5048, 54.0f, 82.0f, 124.0f);

    // Outer left shrine wall & continuous ceiling across Chambers 1 and 2 (underside y = 4848)
    w.Cliff(4780.0f, 4720.0f, 4820.0f, 5340.0f);
    w.Cliff(4820.0f, 4808.0f, 6180.0f, 4848.0f);

    // -------------------------------------------------------------------------
    // CHAMBER 1 (4820..5440): Wet-Floor Anti-Gravity IronBox Shrine
    // -------------------------------------------------------------------------
    w.Cliff(4820.0f, 5080.0f, 5440.0f, 5340.0f);
    w.StoneLamp(4844.0f, 5080.0f);
    w.StoneLamp(5028.0f, 5080.0f);

    // Slash IronBox right x2 into GravityField -> floats upward to ceiling (y=4848);
    // walk inverted on ceiling & slash right onto Ceiling WeightPlate (ch=1, 60px wide).
    // Field ends at x=5336 (52px before header wall 5388) so overshooting drops cleanly to floor.
    w.PushBlock(4968.0f, 5050.0f);
    w.GravityField(5076.0f, 4848.0f, 5336.0f, 5080.0f, 0);
    w.WeightPlate(5246.0f, 4848.0f, 1, 60.0f, true);
    w.Pearl(5162.0f, 4964.0f); // Cinnabar Seal #1

    // Ch=1 opens SwitchGate #1 into Chamber 2
    w.Cliff(5388.0f, 4848.0f, 5424.0f, 4966.0f);
    w.SwitchGate(5396.0f, 4966.0f, 5416.0f, 5080.0f, true, 1);

    // -------------------------------------------------------------------------
    // CHAMBER 2 (5440..6180): SplitPrism Dual-Receiver Optical Sanctum
    // -------------------------------------------------------------------------
    w.Cliff(5440.0f, 5080.0f, 5940.0f, 5340.0f);
    w.StageCheckpoint(5476.0f, 5080.0f);
    w.StoneLamp(5518.0f, 5080.0f);

    // Steady optical emitter fires right along y=4956 into SplitPrism (starts mode=2 Right+Up).
    // Stepping stone (5622..5684, y=4998..5014) stays clear of y=4956 and x=5724 rays.
    // Solution:
    //   - Slash SplitPrism twice (2 -> 3 -> 0 Up+Down): Down lights Lower Receiver (ch=3, non-latch -> Gate #2)
    //   - Slash Upper PrismMirror once (2 '|' -> 3 '/'): bends Up beam right into Upper Receiver (ch=2, non-latch -> Bridge & Gate #3)
    w.SteadyLaser(5556.0f, 4956.0f, 0.0f);
    w.Cliff(5622.0f, 4998.0f, 5684.0f, 5014.0f);
    w.SplitPrism(5724.0f, 4956.0f, 2);
    w.PrismMirror(5724.0f, 4882.0f, 2);
    w.LaserReceiver(5868.0f, 4882.0f, 2, false); // Upper receiver (ch=2, simultaneous)
    w.LaserReceiver(5724.0f, 5060.0f, 3, false); // Lower receiver (ch=3, simultaneous)
    w.Pearl(5796.0f, 4916.0f);                   // Cinnabar Seal #2

    // Ch=3 opens Chamber 2 Exit Gate #2 (header starts at x=5900 > receiver x2=5883)
    w.Cliff(5900.0f, 4848.0f, 5936.0f, 4966.0f);
    w.SwitchGate(5908.0f, 4966.0f, 5928.0f, 5080.0f, true, 3);

    // Sunken bioluminescent lotus pool beneath Cloud Bridge (ch=2); SpringPad prevents any trap
    w.HiddenBridge(5946.0f, 5080.0f, 6084.0f, 5096.0f, 2);
    w.Cliff(5930.0f, 5160.0f, 6100.0f, 5340.0f);
    w.Pool(5940.0f, 5112.0f, 6090.0f, 5160.0f);
    w.SpringPad(5966.0f, 5160.0f, 36.0f);

    // Ch=2 also unlocks Chamber 3 Archway Gate #3 (prevents skipping dual-receiver solve)
    w.Cliff(6090.0f, 5080.0f, 6260.0f, 5340.0f);
    w.Cliff(6118.0f, 4848.0f, 6154.0f, 4966.0f);
    w.SwitchGate(6126.0f, 4966.0f, 6146.0f, 5080.0f, true, 2);

    // -------------------------------------------------------------------------
    // CHAMBER 3 (6154..7100): ResonanceBell Aerial Yin-Yang Abyss -> Torii Exit
    // -------------------------------------------------------------------------
    w.StageCheckpoint(6196.0f, 5080.0f);
    w.StoneLamp(6234.0f, 5080.0f);

    // Step 1 (Cyan Phase 0, solid on entry & respawn)
    w.YinYangBlock(6304.0f, 5056.0f, 6386.0f, 5078.0f, 0);

    // Mid-air ResonanceBell #1: strike -> flips Phase 0->1 (Crimson solid) + full pogo & dash refresh
    w.ResonanceBell(6426.0f, 4968.0f, 0, 190.0f);

    // Step 2 (Crimson Phase 1) + Cinnabar Seal #3
    w.YinYangBlock(6468.0f, 5024.0f, 6554.0f, 5046.0f, 1);
    w.Pearl(6511.0f, 4972.0f); // Cinnabar Seal #3

    // Mid-air ResonanceBell #2: strike -> flips Phase 1->0 (dissolves Crimson barrier, solidifies Cyan Step 3)
    w.ResonanceBell(6598.0f, 4932.0f, 0, 190.0f);
    w.YinYangBlock(6634.0f, 4908.0f, 6654.0f, 5024.0f, 1); // Crimson aerial barrier
    w.YinYangBlock(6668.0f, 5032.0f, 6754.0f, 5054.0f, 0); // Cyan Step 3

    // Final Torii Sanctum: strike Bell #3 -> flips 0->1 (dissolves Cyan Sanctum Gate) & shatters Bamboo Screen!
    w.Cliff(6800.0f, 5080.0f, 7060.0f, 5340.0f);
    w.ResonanceBell(6826.0f, 4966.0f, 0, 195.0f);
    w.Cliff(6860.0f, 4760.0f, 6896.0f, 4966.0f);
    w.Cliff(6860.0f, 4720.0f, 7100.0f, 4760.0f);
    w.YinYangBlock(6868.0f, 4966.0f, 6888.0f, 5080.0f, 0); // Cyan Sanctum Gate
    w.BreakScreen(6924.0f, 4980.0f, 6944.0f, 5080.0f);     // Shattered by Bell #3 sonic wave (dist=117px <= 195px)
    w.StoneLamp(6958.0f, 5080.0f);
    w.Gate(6996.0f, 5080.0f);
    w.Cliff(7060.0f, 4720.0f, 7100.0f, 5340.0f);
}

void BuildStage48Astral(LevelFileData& out) {
    // Stage 48 · 星仪 (ASTRAL, Mood 13 AstralObservatory, bgIdx 16, Category: Puzzle)
    // Grand Celestial Astrolabe Finale:
    //   1) Dual SplitPrism Optical Relay bending beam around Central Stone Monolith -> High (ch=1) & Low (ch=2) Receivers
    //   2) Blue TalismanSpirit Orb Parry into SplitPrism -> Upper Skylight MeltChain (ch=3) & Right Receiver (ch=4)
    //   3) Mid-Air YinYangStele + Paired Portal #0 + ResonanceBell + Paired Portal #1 -> Summit Observatory Torii Gate
    PuzzleStageWriter w(out, 47, 4876, 5048, 58.0f, 88.0f, 132.0f);

    // Outer left observatory wall & grand ceiling over Chambers 1 and 2 (underside y = 4828)
    w.Cliff(4780.0f, 4700.0f, 4820.0f, 5340.0f);
    w.Cliff(4820.0f, 4788.0f, 6390.0f, 4828.0f);

    // -------------------------------------------------------------------------
    // CHAMBER 1 (4820..5590): Dual-SplitPrism Monolith Optical Relay
    // -------------------------------------------------------------------------
    w.Cliff(4820.0f, 5080.0f, 5470.0f, 5340.0f);
    w.StoneLamp(4840.0f, 5080.0f);

    // Central Stone Monolith blocking direct horizontal beam (walkable beneath y=5024..5080 & above y=4828..4916)
    w.Cliff(5100.0f, 4916.0f, 5212.0f, 5024.0f);
    // Flanking stepping stones (strictly clear of all horizontal & vertical optical rays!)
    w.Cliff(4938.0f, 5016.0f, 4998.0f, 5032.0f);
    w.Cliff(5334.0f, 4980.0f, 5402.0f, 4996.0f);

    // Optical Relay Circuit:
    //   Emitter (4880,4970) -> SplitPrism #1 (5036,4970, starts mode=1 Left+Right -> slash 1x to mode=2 Right+Up!)
    //   -> Upper Corner Mirror (5036,4872, pre-angled '/'=3, bends Up beam Right over monolith along y=4872!)
    //   -> SplitPrism #2 (5284,4872, starts mode=2 Right+Up -> slash 1x to mode=3 Right+Down!)
    //   -> High Receiver (5396,4872, ch=1 non-latch) AND Low Receiver (5284,5052, ch=2 non-latch) simultaneously!
    w.SteadyLaser(4880.0f, 4970.0f, 0.0f);
    w.SplitPrism(5036.0f, 4970.0f, 1);
    w.PrismMirror(5036.0f, 4872.0f, 3);
    w.SplitPrism(5284.0f, 4872.0f, 2);
    w.LaserReceiver(5396.0f, 4872.0f, 1, false); // High receiver -> ch=1 (Gate #1)
    w.LaserReceiver(5284.0f, 5052.0f, 2, false); // Low receiver  -> ch=2 (Bridge #1 & Gate #2)
    w.Pearl(5156.0f, 4880.0f);                   // Cinnabar Seal #1 (above monolith in beam path)

    // Ch=1 opens Gate #1; ch=2 materializes Bridge #1 across rift 5470..5590 & opens Chamber 2 Gate #2
    w.Cliff(5426.0f, 4828.0f, 5462.0f, 4966.0f);
    w.SwitchGate(5434.0f, 4966.0f, 5454.0f, 5080.0f, true, 1);
    w.HiddenBridge(5476.0f, 5080.0f, 5584.0f, 5096.0f, 2);

    // -------------------------------------------------------------------------
    // CHAMBER 2 (5590..6390): Parry Blue TalismanSpirit Orb into SplitPrism
    // -------------------------------------------------------------------------
    w.Cliff(5590.0f, 5080.0f, 6160.0f, 5340.0f);
    w.Cliff(5618.0f, 4828.0f, 5654.0f, 4966.0f);
    w.SwitchGate(5626.0f, 4966.0f, 5646.0f, 5080.0f, true, 2);
    w.StageCheckpoint(5692.0f, 5080.0f);
    w.StoneLamp(5734.0f, 5080.0f);

    // Skylight baffle arch seals upper MeltChain behind a 56px vertical chimney (x=5900..5956)
    // directly above SplitPrism #3 so direct diagonal parries cannot bypass prism splitting!
    w.Cliff(5654.0f, 4924.0f, 5900.0f, 4946.0f);
    w.Cliff(5956.0f, 4828.0f, 5980.0f, 4946.0f);

    // Reusable respawning blue-orb TalismanSpirit (param2=2.0s: zero soft-lock, reflected orbs pass through!)
    // Solution:
    //   1) Slash SplitPrism #3 once (1 Left+Right -> 2 Right+Up)
    //   2) Parry a blue orb rightward into SplitPrism #3 (5928, 5008) ->
    //      UP golden orb shoots up chimney & melts MeltChain (ch=3 -> Gate #3),
    //      RIGHT golden orb hits LaserReceiver (ch=4, latched -> Starlight Bridge #2 & Gate #4)!
    w.TalismanSpirit(5804.0f, 4992.0f, 1.65f, 10.0f, 1.1f, 2.0f);
    w.SplitPrism(5928.0f, 5008.0f, 1);
    w.MeltChain(5928.0f, 4828.0f, 4912.0f, 3);  // Upper skylight target -> ch=3
    w.LaserReceiver(6064.0f, 5008.0f, 4, true); // Right-hand target    -> ch=4 (latched)

    // Ch=3 opens Chamber 2 Exit Gate #3; ch=4 materializes Starlight Bridge #2 & opens Chamber 3 Gate #4
    w.Cliff(6112.0f, 4828.0f, 6148.0f, 4966.0f);
    w.SwitchGate(6120.0f, 4966.0f, 6140.0f, 5080.0f, true, 3);
    w.HiddenBridge(6168.0f, 5080.0f, 6316.0f, 5096.0f, 4);
    w.Pearl(6242.0f, 5028.0f); // Cinnabar Seal #2

    // -------------------------------------------------------------------------
    // CHAMBER 3 (6324..7320): YinYangStele + ResonanceBell + Paired Portals -> Summit Torii
    // -------------------------------------------------------------------------
    w.Cliff(6324.0f, 5080.0f, 6500.0f, 5340.0f);
    w.Cliff(6350.0f, 4828.0f, 6386.0f, 4966.0f);
    w.SwitchGate(6358.0f, 4966.0f, 6378.0f, 5080.0f, true, 4);
    w.StageCheckpoint(6430.0f, 5080.0f);
    w.StoneLamp(6472.0f, 5080.0f);

    // Step 1 (Cyan Phase 0, solid on entry & respawn) -> Mid-Air YinYangStele (0->1) -> Step 2 (Crimson Phase 1)
    w.YinYangBlock(6536.0f, 5032.0f, 6618.0f, 5054.0f, 0);
    w.YinYangStele(6646.0f, 5000.0f);
    w.YinYangBlock(6680.0f, 4988.0f, 6764.0f, 5010.0f, 1);

    // Paired Portal #0 bypasses sealed Observatory Tower wall (6836..6868, y=4520..5080)
    // Jump upward into Portal 0A -> burst out of Portal 0B with upward momentum + fresh air-jump & dash!
    w.WarpPortal(6798.0f, 4924.0f, 0);
    w.Cliff(6836.0f, 4520.0f, 6868.0f, 5080.0f);
    w.Cliff(6868.0f, 4520.0f, 6920.0f, 4764.0f); // Seamless left tower flank sealing Summit Deck
    w.WarpPortal(6916.0f, 4900.0f, 0);
    w.YinYangBlock(6890.0f, 4956.0f, 6962.0f, 4978.0f, 1); // Crimson safety perch beneath Portal 0B

    // Mid-Air ResonanceBell: strike -> flips Phase 1->0 (dissolves Crimson Barrier, solidifies Cyan Step 3)
    // + full aerial pogo bounce to nab Cinnabar Seal #3 directly overhead!
    w.ResonanceBell(7002.0f, 4858.0f, 0, 195.0f);
    w.Pearl(7002.0f, 4816.0f);                             // Cinnabar Seal #3
    w.YinYangBlock(7028.0f, 4764.0f, 7046.0f, 4888.0f, 1); // Crimson barrier (dissolves on Bell strike!)
    w.YinYangBlock(7044.0f, 4888.0f, 7126.0f, 4910.0f, 0); // Cyan Step 3 (solidifies on Bell strike!)

    // Paired Portal #1 lifts hero onto the open-sky Summit Observatory Deck -> Observatory Torii Gate!
    w.WarpPortal(7154.0f, 4836.0f, 1);
    w.Cliff(6920.0f, 4740.0f, 7280.0f, 4764.0f); // Summit Observatory Deck
    w.Cliff(7280.0f, 4580.0f, 7320.0f, 5340.0f); // Outer right observatory wall
    w.WarpPortal(6966.0f, 4698.0f, 1);
    w.StoneLamp(7044.0f, 4740.0f);
    w.StoneLamp(7226.0f, 4740.0f);
    w.Gate(7148.0f, 4740.0f);
}

} // namespace InkStagesPuzzleEx
