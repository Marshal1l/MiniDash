#include "game/InkStageBuilder.h"
#include "game/InkStagesParkourEx.h"
#include "game/InkStagesPuzzleEx.h"
#include "game/InkMechanismCatalog.h"
#include <algorithm>
#include <cstring>

namespace {
    constexpr InkStageMeta kInkStages[] = {
        { 0,  0, 0,  "STAGE 1",  "关卡 1",  "PEAKS",   "孤峰",  14.5f, 21.0f, 32.0f },
        { 1,  1, 1,  "STAGE 2",  "关卡 2",  "BAMBOO",  "竹林",  17.5f, 25.0f, 38.0f },
        { 2,  2, 2,  "STAGE 3",  "关卡 3",  "PAGODA",  "雨塔",  20.5f, 29.0f, 44.0f },
        { 3,  3, 3,  "STAGE 4",  "关卡 4",  "BLOOD",   "血月",  35.0f, 55.0f, 80.0f },
        { 4,  2, 5,  "STAGE 5",  "关卡 5",  "LASER",   "激光",  21.0f, 30.0f, 45.0f },
        { 5,  1, 5,  "STAGE 6",  "关卡 6",  "BELT",    "滑带",  22.0f, 32.0f, 48.0f },
        { 6,  2, 5,  "STAGE 7",  "关卡 7",  "SHAFT",   "竖井",  24.0f, 35.0f, 52.0f },
        { 7,  2, 6,  "STAGE 8",  "关卡 8",  "PORTAL",  "门扉",  23.0f, 33.0f, 50.0f },
        { 8,  3, 6,  "STAGE 9",  "关卡 9",  "ESCAPE",  "逃亡",  20.0f, 29.0f, 42.0f },
        { 9,  3, 6,  "STAGE 10", "关卡 10", "ARCHON",  "墨傀",  42.0f, 65.0f, 95.0f },
        { 10, 2, 5,  "STAGE 11", "关卡 11", "POGO",    "刃跳",  21.0f, 30.0f, 45.0f },
        { 11, 1, 6,  "STAGE 12", "关卡 12", "UPDRAFT", "逆风",  22.0f, 32.0f, 48.0f },
        { 12, 3, 6,  "STAGE 13", "关卡 13", "BRIDGE",  "崩桥",  20.0f, 29.0f, 42.0f },
        { 13, 4, 7,  "STAGE 14", "关卡 14", "PALACE",  "云宫",  42.0f, 62.0f, 90.0f },
        { 14, 5, 8,  "STAGE 15", "关卡 15", "SAKURA",  "樱风",  44.0f, 65.0f, 95.0f },
        { 15, 6, 9,  "STAGE 16", "关卡 16", "JADE",    "翡翠",  48.0f, 72.0f, 105.0f },
        { 16, 7, 10, "STAGE 17", "关卡 17", "AURORA",  "雪巅",  78.0f, 110.0f, 155.0f },
        { 17, 8, 11, "STAGE 18", "关卡 18", "TRIALS",  "苦痛", 105.0f, 150.0f, 215.0f },
        { 18, 9, 12, "STAGE 19", "关卡 19", "SPIRE",   "紫晶",  68.0f, 102.0f, 150.0f },
        { 19, 5, 8,  "STAGE 20", "关卡 20", "FAN",     "扇客",  40.0f, 62.0f, 92.0f },
        { 20, 9, 12, "STAGE 21", "关卡 21", "WEAVER",  "蛛姬",  44.0f, 68.0f, 100.0f },
        { 21, 8, 11, "STAGE 22", "关卡 22", "SHOGUN",  "天尊",  48.0f, 74.0f, 110.0f },
        { 22, 3, 6,  "STAGE 23", "关卡 23", "DICE",    "骰魔",  45.0f, 68.0f, 100.0f },
        { 23, 2, 5,  "STAGE 24", "关卡 24", "DRAKE",   "龙辇",  50.0f, 76.0f, 112.0f },
        { 24, 4, 7,  "STAGE 25", "关卡 25", "OPERA",   "傀师",  50.0f, 76.0f, 112.0f },
        { 25, 6, 9,  "STAGE 26", "关卡 26", "LOTUS",   "毒莲",  48.0f, 72.0f, 108.0f },
        { 26, 2, 2,  "STAGE 27", "关卡 27", "GALLEON", "妖舰",  52.0f, 78.0f, 115.0f },
        { 27, 1, 1,  "STAGE 28", "关卡 28", "TWINS",   "双煞",  50.0f, 76.0f, 112.0f },
        { 28, 4, 7,  "STAGE 29", "关卡 29", "PRISM",   "折光",  32.0f, 50.0f, 80.0f },
        { 29, 6, 9,  "STAGE 30", "关卡 30", "BLOCK",   "移石",  36.0f, 56.0f, 90.0f },
        { 30, 9, 12, "STAGE 31", "关卡 31", "YINYANG", "阴阳",  36.0f, 56.0f, 90.0f },
        { 31, 8, 11, "STAGE 32", "关卡 32", "VAULT",   "玄机",  48.0f, 75.0f, 120.0f },
        { 32, 7, 10, "STAGE 33", "关卡 33", "DUAL",    "双相",  46.0f, 70.0f, 105.0f },
        { 33, 2, 2,  "STAGE 34", "关卡 34", "REFRACT", "刃折",  50.0f, 75.0f, 112.0f },
        { 34, 3, 3,  "STAGE 35", "关卡 35", "PARADOX", "逆相",  52.0f, 78.0f, 118.0f },
        { 35, 9, 12, "STAGE 36", "关卡 36", "ENIGMA",  "天机",  62.0f, 92.0f, 138.0f },
        { 36, 4, 7,  "STAGE 37", "关卡 37", "INVERT",  "逆穹",  52.0f, 78.0f, 118.0f },
        { 37, 3, 3,  "STAGE 38", "关卡 38", "DRUM",    "鼓魔",  48.0f, 72.0f, 108.0f },
        { 38, 2, 2,  "STAGE 39", "关卡 39", "TIDE",    "墨潮",  32.0f, 48.0f, 72.0f },
        { 39, 8, 11, "STAGE 40", "关卡 40", "SURGE",   "狂澜",  26.0f, 40.0f, 60.0f },
        { 40, 2, 6,  "STAGE 41", "关卡 41", "SQUALL",  "急雨",  15.0f, 23.0f, 34.0f },
        { 41, 7, 10, "STAGE 42", "关卡 42", "GALE",    "御风",  34.0f, 52.0f, 78.0f },
        { 42, 8, 11, "STAGE 43", "关卡 43", "SPLIT",   "双镜",  46.0f, 72.0f, 108.0f },
        { 43, 4, 7,  "STAGE 44", "关卡 44", "MIRROR",  "镜剑",  48.0f, 74.0f, 112.0f },
        { 44, 10, 13,"STAGE 45", "关卡 45", "MISTSEA", "竹海",  34.0f, 52.0f, 78.0f },
        { 45, 12, 15,"STAGE 46", "关卡 46", "FORGE",   "熔渊",  36.0f, 56.0f, 84.0f },
        { 46, 11, 14,"STAGE 47", "关卡 47", "SHRINE",  "沉祠",  54.0f, 82.0f, 124.0f },
        { 47, 13, 16,"STAGE 48", "关卡 48", "ASTRAL",  "星仪",  58.0f, 88.0f, 132.0f }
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
        void TalismanSpirit(float cx, float cy, float fireInterval = 2.35f, float velY = 26.0f, float durY = 1.4f, float respawnSec = 0.0f) {
            Add(902, cx - 14.0f, cy - 14.0f, cx + 14.0f, cy + 14.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, velY, durY, 0.15f, fireInterval, respawnSec);
        }
        void Raft(float x1, float y1, float w, float velX, float durX, float pauseX = 0.2f) {
            // ProcessAnimation flips curMoveDirX from 0 -> -moveDirX on frame 1 when resetOnLoopX == 0,
            // so pass moveDirX = -1 to shuttle rightward from x1 to x1 + velX * durX.
            Add(412, x1, y1, x1 + w, y1 + 16.0f, 0, 6, -1, velX, durX, pauseX, 1, 0.0f, 0.0f, 0.0f);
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
        void SwitchGate(float x1, float y1, float x2, float y2, bool startSolid, int channel = 0) {
            Add(906, x1, y1, x2, y2, startSolid ? 0 : 1, 6,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, startSolid ? 1.0f : -1.0f, (float)channel);
        }
        void PulseLaser(float cx, float cy, float angleDeg, float period = 2.6f, float phase01 = 0.0f) {
            Add(907, cx - 14.0f, cy - 14.0f, cx + 14.0f, cy + 14.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, angleDeg, period, 0, phase01);
        }
        void SteadyLaser(float cx, float cy, float angleDeg) {
            PulseLaser(cx, cy, angleDeg, -1.0f, 0.0f);
        }
        void PrismMirror(float cx, float cy, int angleIdx) {
            Add(InkTid::kPrismMirror, cx - 16.0f, cy - 16.0f, cx + 16.0f, cy + 16.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, (float)(angleIdx & 3), 0.0f);
        }
        void LaserReceiver(float cx, float cy, int channel, bool latch = false) {
            Add(InkTid::kLaserReceiver, cx - 15.0f, cy - 15.0f, cx + 15.0f, cy + 15.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, (float)channel, latch ? 1.0f : 0.0f);
        }
        void PushBlock(float x1, float y1) {
            Add(InkTid::kPushBlock, x1, y1, x1 + 30.0f, y1 + 30.0f, 0, 7);
        }
        void WeightPlate(float cx, float footY, int channel, float w = 38.0f, bool ceiling = false) {
            RawGameRectData& r = Add(InkTid::kWeightPlate, cx - w * 0.5f, ceiling ? footY : (footY - 10.0f),
                                     cx + w * 0.5f, ceiling ? (footY + 10.0f) : footY, 0, 6,
                                     1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, (float)channel, 0.0f);
            r.flipY = ceiling ? 1 : 0;
        }
        void GravityField(float x1, float y1, float x2, float y2, int channel = 0) {
            Add(InkTid::kGravityField, x1, y1, x2, y2, 1, 4,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, (float)channel, 0.0f);
        }
        void Boss12(float cx, float cy, float arenaLeft, float arenaRight, float floorY) {
            Add(InkTid::kBoss12, cx - 27.0f, cy - 29.0f, cx + 27.0f, cy + 29.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, arenaLeft, arenaRight, 0, floorY);
        }
        void InkTide(float x1, float y1, float x2, float y2, bool horizontal, float speed, float stopCoord) {
            Add(InkTid::kInkTide, x1, y1, x2, y2, 1, 9,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, horizontal ? 1.0f : 0.0f, speed, 0, stopCoord);
        }
        void BoostRing(float cx, float cy, float angleDeg, float speed = 460.0f) {
            Add(InkTid::kBoostRing, cx - 19.0f, cy - 19.0f, cx + 19.0f, cy + 19.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, angleDeg, speed);
        }
        void SplitPrism(float cx, float cy, int mode) {
            Add(InkTid::kSplitPrism, cx - 17.0f, cy - 17.0f, cx + 17.0f, cy + 17.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, (float)(mode & 3), 0.0f);
        }
        void ResonanceBell(float cx, float topY, int channel = 0, float radius = 185.0f) {
            Add(InkTid::kResonanceBell, cx - 17.0f, topY, cx + 17.0f, topY + 38.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, (float)channel, radius);
        }
        void Boss13(float cx, float cy, float arenaLeft, float arenaRight, float floorY) {
            Add(InkTid::kBoss13, cx - 24.0f, cy - 28.0f, cx + 24.0f, cy + 28.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, arenaLeft, arenaRight, 0, floorY);
        }
        void YinYangStele(float cx, float footY) {
            Add(InkTid::kYinYangStele, cx - 13.0f, footY - 44.0f, cx + 13.0f, footY, 1, 7);
        }
        void MeltChain(float cx, float y1, float y2, int channel = 0) {
            Add(InkTid::kMeltChain, cx - 7.0f, y1, cx + 7.0f, y2, 1, 7,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, (float)channel, 0.0f);
        }
        void YinYangBlock(float x1, float y1, float x2, float y2, int phase) {
            Add(InkTid::kYinYangBlock, x1, y1, x2, y2, (phase == 0) ? 0 : 1, 6,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, (float)(phase ? 1 : 0), 0.0f);
        }
        void HiddenBridge(float x1, float y1, float x2, float y2, int channel, bool invert = false) {
            Add(InkTid::kHiddenBridge, x1, y1, x2, y2, invert ? 0 : 1, 6,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, (float)channel, invert ? 1.0f : 0.0f);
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
        void Boss3(float cx, float footY, float arenaLeft, float arenaRight) {
            Add(InkTid::kBoss3, cx - 20.0f, footY - 46.0f, cx + 20.0f, footY, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, arenaLeft, arenaRight);
        }
        void Boss4(float cx, float cy, float arenaLeft, float arenaRight, float floorY) {
            Add(InkTid::kBoss4, cx - 20.0f, cy - 24.0f, cx + 20.0f, cy + 24.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, arenaLeft, arenaRight, 0, floorY);
        }
        void Boss5(float cx, float footY, float arenaLeft, float arenaRight) {
            Add(InkTid::kBoss5, cx - 22.0f, footY - 52.0f, cx + 22.0f, footY, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, arenaLeft, arenaRight);
        }
        void Boss6(float cx, float cy, float arenaLeft, float arenaRight, float floorY) {
            Add(InkTid::kBoss6, cx - 24.0f, cy - 27.0f, cx + 24.0f, cy + 27.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, arenaLeft, arenaRight, 0, floorY);
        }
        void Boss7(float cx, float footY, float arenaLeft, float arenaRight) {
            Add(InkTid::kBoss7, cx - 42.0f, footY - 56.0f, cx + 42.0f, footY, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, arenaLeft, arenaRight);
        }
        void Boss8(float cx, float cy, float arenaLeft, float arenaRight, float floorY) {
            Add(InkTid::kBoss8, cx - 23.0f, cy - 27.0f, cx + 23.0f, cy + 27.0f, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, arenaLeft, arenaRight, 0, floorY);
        }
        void Boss9(float cx, float footY, float arenaLeft, float arenaRight) {
            Add(InkTid::kBoss9, cx - 38.0f, footY - 118.0f, cx + 38.0f, footY, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, arenaLeft, arenaRight);
        }
        void Boss10(float cx, float footY, float arenaLeft, float arenaRight) {
            Add(InkTid::kBoss10, cx - 48.0f, footY - 112.0f, cx + 48.0f, footY, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, arenaLeft, arenaRight);
        }
        void Boss11(float cx, float footY, float arenaLeft, float arenaRight) {
            Add(InkTid::kBoss11, cx - 22.0f, footY - 48.0f, cx + 22.0f, footY, 1, 8,
                1, 0.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, 0.0f, arenaLeft, arenaRight);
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
        RawGameRectData& AddCatalog(int tid, float x1, float y1, float w = -1.0f, float h = -1.0f,
                                    float param1 = 0.0f, float param2 = 0.0f, float orbitPhase = 0.0f,
                                    bool useDefaultParams = true) {
            RawGameRectData r = InkMechCatalog::MakeRawRect(tid, nextUid++, x1, y1, w, h,
                                                            param1, param2, orbitPhase, useDefaultParams);
            out.rects.push_back(r);
            return out.rects.back();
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
        void ArmoredPogoDrone(float cx, float cy, float velX = 0.0f, float durX = 0.0f, float pauseX = 0.25f,
                              float velY = 0.0f, float durY = 0.0f, float pauseY = 0.25f, float bounceMul = 1.0f) {
            RawGameRectData& r = AddCatalog(InkTid::kArmoredPogoDrone, cx - 26.0f, cy - 11.0f,
                                            52.0f, 22.0f, bounceMul, 0.0f, 0.0f, false);
            if (durX > 0.01f) r.moveDirX = -1;
            if (durY > 0.01f) r.moveDirY = -1;
            r.moveVelX = velX; r.moveDurationX = durX; r.movePauseX = pauseX;
            r.moveVelY = velY; r.moveDurationY = durY; r.movePauseY = pauseY;
        }
        void PogoNode(float cx, float cy, float respawnSec = 2.5f, float bounceMul = 0.94f) {
            AddCatalog(InkTid::kPogoNode, cx - 13.0f, cy - 13.0f, 26.0f, 26.0f, respawnSec, bounceMul, 0.0f, false);
        }
        void CrumbleWall(float x1, float y1, float x2, float y2, float crumbleSec = 0.55f, float respawnSec = 3.0f) {
            AddCatalog(InkTid::kCrumbleWall, x1, y1, x2 - x1, y2 - y1, crumbleSec, respawnSec, 0.0f, false);
        }
        void UpdraftVent(float x1, float y1, float x2, float y2, float strength = 1.0f, float switchMode = 0.0f) {
            AddCatalog(InkTid::kUpdraftVent, x1, y1, x2 - x1, y2 - y1, strength, switchMode, 0.0f, false);
        }
        void SlashLever(float cx, float cy, float toggleMode = 0.0f) {
            AddCatalog(InkTid::kSlashLever, cx - 14.0f, cy - 14.0f, 28.0f, 28.0f, toggleMode, 0.0f, 0.0f, false);
        }
        void DominoTile(float x1, float y1, float w = 40.0f, float h = 16.0f,
                        float chainDelay = 0.14f, float collapseSec = 0.28f, float respawnSec = 3.2f) {
            AddCatalog(InkTid::kDominoTile, x1, y1, w, h, chainDelay, collapseSec, respawnSec, false);
        }
        void DominoBridge(float startX, float startY, int count, float tileW = 40.0f, float gap = 4.0f,
                          float stepY = 0.0f, float chainDelay = 0.14f, float collapseSec = 0.28f, float respawnSec = 3.2f) {
            for (int i = 0; i < count; ++i) {
                DominoTile(startX + (float)i * (tileW + gap), startY + (float)i * stepY,
                           tileW, 16.0f, chainDelay, collapseSec, respawnSec);
            }
        }
        void CeilSpikes(float x1, float y1, float x2, float y2) {
            RawGameRectData& r = Add(115, x1, y1, x2, y2, 1, 7);
            r.flipY = 1;
        }
        void WallSpikes(float x1, float y1, float x2, float y2, bool faceRight) {
            RawGameRectData& r = Add(115, x1, y1, x2, y2, 1, 7);
            r.rotated90 = 1;
            r.flipX = faceRight ? 1 : 0;
        }
        void StageCheckpoint(float cx, float footY) {
            AddCatalog(InkTid::kCheckpoint, cx - 13.0f, footY - 44.0f);
        }
        void OrbitPogoSaw(float cx, float cy, float radius, float orbitSpeed = 34.0f, float phaseRad = 0.0f) {
            RawGameRectData& r = AddCatalog(InkTid::kPogoSaw, cx - 18.0f, cy - 18.0f);
            r.orbitRadius = radius;
            r.orbitSpeed = orbitSpeed;
            r.orbitPhase = phaseRad;
        }
        void RetractSpikes(float x1, float y1, float x2, float y2, float period = 2.2f, float phase01 = 0.0f,
                           bool flipY = false, bool vertical = false, bool faceRight = false) {
            RawGameRectData& r = AddCatalog(InkTid::kRetractSpikes, x1, y1, x2 - x1, y2 - y1,
                                            period, 0.0f, phase01, false);
            r.flipY = flipY ? 1 : 0;
            r.rotated90 = vertical ? 1 : 0;
            r.flipX = faceRight ? 1 : 0;
        }
        void DashCrystal(float cx, float cy, float respawnSec = 2.2f) {
            AddCatalog(InkTid::kDashCrystal, cx - 12.0f, cy - 12.0f, 24.0f, 24.0f, respawnSec, 0.0f, 0.0f, false);
        }
        void FlipPlatform(float x1, float y1, float w = 72.0f, float h = 18.0f,
                          float period = 0.0f, float holdSec = 0.58f, float phase01 = 0.0f) {
            AddCatalog(InkTid::kFlipPlatform, x1, y1, w, h, period, holdSec, phase01, false);
        }
        void RhythmBlock(float x1, float y1, float x2, float y2, float period = 2.6f, int group = 0, float phase01 = 0.0f) {
            RawGameRectData& r = AddCatalog(InkTid::kRhythmBlock, x1, y1, x2 - x1, y2 - y1,
                                            period, (float)group, phase01, false);
            r.isPassable = (group != 0) ? 1 : 0;
        }
        void BumperOrb(float cx, float cy, float launchSpd = 420.0f, float upBoost = 90.0f,
                       float velX = 0.0f, float durX = 0.0f, float pauseX = 0.20f,
                       float velY = 0.0f, float durY = 0.0f, float pauseY = 0.20f) {
            RawGameRectData& r = AddCatalog(InkTid::kBumperOrb, cx - 17.0f, cy - 17.0f,
                                            34.0f, 34.0f, launchSpd, upBoost, 0.0f, false);
            if (durX > 0.01f) r.moveDirX = -1;
            if (durY > 0.01f) r.moveDirY = -1;
            r.moveVelX = velX; r.moveDurationX = durX; r.movePauseX = pauseX;
            r.moveVelY = velY; r.moveDurationY = durY; r.movePauseY = pauseY;
        }
        void OrbitBumperOrb(float cx, float cy, float radius, float orbitSpeed = 34.0f, float phaseRad = 0.0f,
                            float launchSpd = 420.0f, float upBoost = 90.0f) {
            RawGameRectData& r = AddCatalog(InkTid::kBumperOrb, cx - 17.0f, cy - 17.0f,
                                            34.0f, 34.0f, launchSpd, upBoost, phaseRad, false);
            r.orbitRadius = radius;
            r.orbitSpeed = orbitSpeed;
        }
        void ParryTarget(float cx, float cy, float toggleMode = 0.0f) {
            AddCatalog(InkTid::kParryTarget, cx - 16.0f, cy - 16.0f, 32.0f, 32.0f, toggleMode, 0.0f, 0.0f, false);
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

        // Floating eave roof + Pearl 1 + patrolling Oni
        w.Cliff(5210.0f, 4960.0f, 5360.0f, 4986.0f);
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

        // Eave 3 + Oni
        w.Cliff(5555.0f, 4735.0f, 5660.0f, 4757.0f);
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

        // Right-boost conveyor with overhead saw
        w.Conveyor(5160.0f, 5020.0f, 260.0f, 135.0f);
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

        // Fast right-boost conveyor sprint with staggered flame vents
        w.Conveyor(5900.0f, 4980.0f, 280.0f, 145.0f);
        w.FlameVent(5980.0f, 4980.0f, 56.0f, 2.2f, 0.1f);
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

        // Boost conveyor sprint past Oni
        w.Conveyor(5280.0f, 5020.0f, 200.0f, 140.0f);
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

        // Final conveyor sprint + Pearl 3 + flame vent
        w.Conveyor(6620.0f, 5000.0f, 200.0f, 150.0f);
        w.Pearl(6720.0f, 4940.0f);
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

    void BuildPogoGauntletStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[10], 5000, 4990);
        // Spawn platform
        w.Cliff(4930.0f, 5020.0f, 5130.0f, 5260.0f);
        w.Cliff(4890.0f, 4900.0f, 4930.0f, 5260.0f);
        w.StoneLamp(5065.0f, 5020.0f);

        // Section 1: Stationary Pogo Saw chasm chain + Pearl 1
        w.PogoSaw(5205.0f, 5008.0f);
        w.PogoSaw(5300.0f, 4992.0f);
        w.Pearl(5300.0f, 4910.0f);
        w.PogoSaw(5395.0f, 5008.0f);

        // Mid Rest Cliff
        w.Cliff(5470.0f, 5000.0f, 5600.0f, 5260.0f);
        w.StoneLamp(5530.0f, 5000.0f);

        // Section 2: Moving Rail Pogo Saw + Break-on-Pogo Nodes + Pearl 2
        w.PogoSaw(5655.0f, 4992.0f, 58.0f, 2.75f, 0.25f);
        w.PogoNode(5880.0f, 4966.0f, 2.5f, 0.94f);
        w.PogoNode(5990.0f, 4938.0f, 2.5f, 0.94f);
        w.Pearl(5990.0f, 4872.0f);

        // Rest Cliff
        w.Cliff(6060.0f, 4970.0f, 6170.0f, 5260.0f);
        w.StoneLamp(6115.0f, 4970.0f);

        // Section 3: Armored Pogo Drones (horizontal & vertical) + final Pogo Node + Pearl 3
        w.ArmoredPogoDrone(6255.0f, 4960.0f, 44.0f, 1.6f, 0.20f);
        w.ArmoredPogoDrone(6405.0f, 4950.0f, 0.0f, 0.0f, 0.0f, 42.0f, 1.6f, 0.20f);
        w.Pearl(6405.0f, 4858.0f);
        w.PogoNode(6490.0f, 4910.0f, 2.5f, 0.94f);

        // Exit Cliff
        w.Cliff(6550.0f, 4950.0f, 6820.0f, 5260.0f);
        w.Cliff(6820.0f, 4840.0f, 6860.0f, 5260.0f);
        w.StoneLamp(6610.0f, 4950.0f);
        w.Gate(6720.0f, 4950.0f);
    }

    void BuildUpdraftClimbStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[11], 5000, 4990);
        // Spawn platform
        w.Cliff(4930.0f, 5020.0f, 5140.0f, 5260.0f);
        w.Cliff(4890.0f, 4700.0f, 4930.0f, 5260.0f);
        w.StoneLamp(5070.0f, 5020.0f);

        // Section 1: Crumble Wall vertical chimney + Pearl 1
        w.CrumbleWall(5168.0f, 4875.0f, 5190.0f, 5000.0f, 0.55f, 3.0f);
        w.CrumbleWall(5262.0f, 4815.0f, 5284.0f, 4940.0f, 0.55f, 3.0f);
        w.Pearl(5226.0f, 4815.0f);
        w.CrumbleWall(5168.0f, 4745.0f, 5190.0f, 4855.0f, 0.55f, 3.0f);
        w.Cliff(5270.0f, 4770.0f, 5400.0f, 4796.0f);

        // Section 2: Dual Updraft Vents weaving past horizontal Pulse Lasers + Pearl 2
        w.Cliff(5430.0f, 5010.0f, 5535.0f, 5260.0f);
        w.UpdraftVent(5435.0f, 4760.0f, 5525.0f, 5010.0f, 1.05f, 0.0f);
        w.PulseLaser(5538.0f, 4850.0f, 180.0f, 2.5f, 0.0f);

        w.Cliff(5615.0f, 4960.0f, 5720.0f, 5260.0f);
        w.UpdraftVent(5620.0f, 4695.0f, 5710.0f, 4960.0f, 1.10f, 0.0f);
        w.Pearl(5665.0f, 4735.0f);
        w.PulseLaser(5768.0f, 4790.0f, 180.0f, 2.5f, 0.5f);

        // Mid landing
        w.Cliff(5770.0f, 4810.0f, 5940.0f, 5260.0f);
        w.StoneLamp(5845.0f, 4810.0f);

        // Section 3: Crumble Wall + mid-air Slash Lever unlocking switch-gated Updraft over tall wall + Pearl 3
        w.CrumbleWall(5980.0f, 4700.0f, 6002.0f, 4810.0f, 0.55f, 3.0f);
        w.SlashLever(6055.0f, 4745.0f, 0.0f);
        w.Cliff(6090.0f, 4810.0f, 6248.0f, 5260.0f);
        w.UpdraftVent(6150.0f, 4565.0f, 6234.0f, 4810.0f, 1.25f, 1.0f);
        w.Cliff(6248.0f, 4620.0f, 6280.0f, 5260.0f);
        w.PogoNode(6330.0f, 4630.0f, 2.5f, 0.94f);
        w.Pearl(6330.0f, 4565.0f);

        // Exit Cliff
        w.Cliff(6385.0f, 4660.0f, 6660.0f, 5260.0f);
        w.Cliff(6660.0f, 4550.0f, 6700.0f, 5260.0f);
        w.StoneLamp(6455.0f, 4660.0f);
        w.Gate(6560.0f, 4660.0f);
    }

    void BuildDominoSprintStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[12], 5000, 4990);
        // Spawn platform
        w.Cliff(4930.0f, 5020.0f, 5130.0f, 5260.0f);
        w.Cliff(4890.0f, 4880.0f, 4930.0f, 5260.0f);
        w.StoneLamp(5060.0f, 5020.0f);

        // Section 1: 10-tile Domino Collapse Bridge with mid Pogo Saw + Pearl 1
        w.DominoBridge(5136.0f, 5020.0f, 10, 40.0f, 4.0f, 0.0f, 0.14f, 0.28f, 3.2f);
        w.PogoSaw(5356.0f, 4968.0f);
        w.Pearl(5356.0f, 4908.0f);

        // Mid Rest Cliff
        w.Cliff(5596.0f, 5020.0f, 5710.0f, 5260.0f);
        w.StoneLamp(5650.0f, 5020.0f);

        // Section 2: Crumble Wall -> Armored Pogo Drone -> Pogo Node -> Pogo Saw + Pearl 2
        w.CrumbleWall(5735.0f, 4895.0f, 5757.0f, 5010.0f, 0.55f, 3.0f);
        w.ArmoredPogoDrone(5835.0f, 4950.0f, 42.0f, 1.5f, 0.20f);
        w.PogoNode(5945.0f, 4920.0f, 2.5f, 0.94f);
        w.Pearl(5945.0f, 4855.0f);
        w.PogoSaw(6045.0f, 4940.0f);

        // Rest Cliff
        w.Cliff(6120.0f, 4960.0f, 6235.0f, 5260.0f);
        w.StoneLamp(6178.0f, 4960.0f);

        // Section 3: 7-tile ascending Domino Stair-Bridge + Updraft Vent + Laser + Pogo Node + Pearl 3
        w.DominoBridge(6245.0f, 4960.0f, 7, 40.0f, 4.0f, -14.0f, 0.13f, 0.26f, 3.2f);
        w.Cliff(6560.0f, 4910.0f, 6650.0f, 5260.0f);
        w.UpdraftVent(6565.0f, 4700.0f, 6645.0f, 4910.0f, 1.15f, 0.0f);
        w.PulseLaser(6660.0f, 4815.0f, 180.0f, 2.4f, 0.25f);
        w.PogoNode(6710.0f, 4755.0f, 2.5f, 0.94f);
        w.Pearl(6710.0f, 4690.0f);

        // Exit Cliff
        w.Cliff(6760.0f, 4780.0f, 7040.0f, 5260.0f);
        w.Cliff(7040.0f, 4660.0f, 7080.0f, 5260.0f);
        w.StoneLamp(6830.0f, 4780.0f);
        w.Gate(6930.0f, 4780.0f);
    }

    void BuildSkyPalaceStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[13], 5000, 4990);
        // Ivory Sky Palace (~3600px, 2 Stage Checkpoints, zero double-jump cheese)
        w.Cliff(4930.0f, 5020.0f, 5130.0f, 5260.0f);
        w.Cliff(4890.0f, 4820.0f, 4930.0f, 5260.0f);
        w.StoneLamp(5065.0f, 5020.0f);

        // Zone 1: 800px low spiked-ceiling pogo tunnel (no floor)
        w.Cliff(5140.0f, 4880.0f, 5930.0f, 4912.0f);
        w.CeilSpikes(5150.0f, 4912.0f, 5920.0f, 4930.0f);
        w.PogoSaw(5215.0f, 5008.0f);
        w.PogoNode(5325.0f, 5002.0f, 2.5f, 0.90f);
        w.PogoSaw(5435.0f, 5008.0f, 48.0f, 1.8f, 0.20f);
        w.Pearl(5525.0f, 4966.0f);
        w.PogoNode(5625.0f, 4998.0f, 2.5f, 0.90f);
        w.ArmoredPogoDrone(5745.0f, 5012.0f, 42.0f, 1.3f, 0.20f);
        w.PogoSaw(5865.0f, 5006.0f);

        // Checkpoint 1 Sanctuary
        w.Cliff(5930.0f, 4980.0f, 6100.0f, 5260.0f);
        w.StageCheckpoint(5985.0f, 4980.0f);
        w.StoneLamp(6060.0f, 4980.0f);

        // Zone 2: Crumble-Wall laser chimney + spiked-ceiling drone ravine
        w.CrumbleWall(6145.0f, 4830.0f, 6167.0f, 4960.0f, 0.55f, 3.0f);
        w.CrumbleWall(6240.0f, 4755.0f, 6262.0f, 4885.0f, 0.55f, 3.0f);
        w.CrumbleWall(6145.0f, 4680.0f, 6167.0f, 4795.0f, 0.55f, 3.0f);
        w.PulseLaser(6290.0f, 4830.0f, 180.0f, 2.3f, 0.0f);
        w.Cliff(6280.0f, 4720.0f, 6420.0f, 4746.0f);
        w.Cliff(6420.0f, 4790.0f, 6510.0f, 5260.0f);
        w.UpdraftVent(6425.0f, 4620.0f, 6505.0f, 4790.0f, 1.15f, 0.0f);

        w.Cliff(6520.0f, 4640.0f, 7100.0f, 4670.0f);
        w.CeilSpikes(6530.0f, 4670.0f, 7090.0f, 4688.0f);
        w.ArmoredPogoDrone(6610.0f, 4760.0f, 48.0f, 1.5f, 0.20f);
        w.PogoSaw(6785.0f, 4762.0f);
        w.PogoNode(6895.0f, 4758.0f, 2.5f, 0.90f);
        w.Pearl(6895.0f, 4712.0f);
        w.ArmoredPogoDrone(7005.0f, 4762.0f, 0.0f, 0.0f, 0.0f, 32.0f, 1.3f, 0.20f);

        // Checkpoint 2 Sanctuary
        w.Cliff(7100.0f, 4740.0f, 7250.0f, 5260.0f);
        w.StageCheckpoint(7175.0f, 4740.0f);

        // Zone 3: 955px no-floor White Palace pogo/laser finale
        w.PogoSaw(7335.0f, 4760.0f);
        w.PogoNode(7445.0f, 4752.0f, 2.5f, 0.94f);
        w.PulseLaser(7530.0f, 4615.0f, 90.0f, 2.2f, 0.2f);
        w.PogoSaw(7560.0f, 4758.0f, 56.0f, 2.0f, 0.20f);
        w.PogoNode(7765.0f, 4745.0f, 2.5f, 0.94f);
        w.Pearl(7765.0f, 4688.0f);
        w.ArmoredPogoDrone(7885.0f, 4752.0f, 46.0f, 1.4f, 0.20f);
        w.PulseLaser(8015.0f, 4615.0f, 90.0f, 2.1f, 0.6f);
        w.PogoNode(8030.0f, 4742.0f, 2.5f, 0.94f);
        w.PogoSaw(8135.0f, 4748.0f);

        // Exit Sanctuary
        w.Cliff(8205.0f, 4730.0f, 8450.0f, 5260.0f);
        w.Cliff(8450.0f, 4600.0f, 8490.0f, 5260.0f);
        w.StoneLamp(8265.0f, 4730.0f);
        w.Gate(8360.0f, 4730.0f);
    }

    void BuildSakuraGaleStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[14], 5000, 4990);
        // Sakura Sunlit Shrine (~3490px, 2 Stage Checkpoints)
        w.Cliff(4930.0f, 5020.0f, 5130.0f, 5260.0f);
        w.Cliff(4890.0f, 4800.0f, 4930.0f, 5260.0f);
        w.StoneLamp(5060.0f, 5020.0f);

        // Zone 1: 3-column Updraft spiked-window laser slalom
        w.Cliff(5160.0f, 5020.0f, 5255.0f, 5260.0f);
        w.UpdraftVent(5165.0f, 4750.0f, 5250.0f, 5020.0f, 1.12f, 0.0f);
        w.Cliff(5295.0f, 4900.0f, 5330.0f, 5260.0f);
        w.WallSpikes(5277.0f, 4910.0f, 5295.0f, 5240.0f, false);
        w.WallSpikes(5330.0f, 4910.0f, 5348.0f, 5240.0f, true);
        w.Cliff(5295.0f, 4660.0f, 5330.0f, 4790.0f);

        w.Cliff(5410.0f, 4980.0f, 5505.0f, 5260.0f);
        w.UpdraftVent(5415.0f, 4700.0f, 5500.0f, 4980.0f, 1.15f, 0.0f);
        w.PulseLaser(5550.0f, 4800.0f, 180.0f, 2.2f, 0.0f);
        w.Cliff(5560.0f, 4860.0f, 5595.0f, 5260.0f);
        w.WallSpikes(5542.0f, 4870.0f, 5560.0f, 5240.0f, false);
        w.Cliff(5560.0f, 4620.0f, 5595.0f, 4745.0f);

        w.Cliff(5670.0f, 4940.0f, 5765.0f, 5260.0f);
        w.UpdraftVent(5675.0f, 4660.0f, 5760.0f, 4940.0f, 1.18f, 0.0f);
        w.Pearl(5718.0f, 4710.0f);
        w.PulseLaser(5880.0f, 4760.0f, 180.0f, 2.1f, 0.5f);
        w.PogoNode(5865.0f, 4790.0f, 2.5f, 0.94f);

        // Checkpoint 1 Sanctuary
        w.Cliff(5950.0f, 4820.0f, 6110.0f, 5260.0f);
        w.StageCheckpoint(6025.0f, 4820.0f);

        // Zone 2: Crumble-Wall canyon + mid-air Slash Lever unlocking tall wall Updraft
        w.CrumbleWall(6160.0f, 4695.0f, 6182.0f, 4815.0f, 0.55f, 3.0f);
        w.CrumbleWall(6260.0f, 4635.0f, 6282.0f, 4755.0f, 0.55f, 3.0f);
        w.PogoSaw(6370.0f, 4705.0f);
        w.CrumbleWall(6460.0f, 4645.0f, 6482.0f, 4765.0f, 0.55f, 3.0f);
        w.SlashLever(6545.0f, 4695.0f, 0.0f);
        w.Pearl(6545.0f, 4630.0f);
        w.Cliff(6590.0f, 4780.0f, 6725.0f, 5260.0f);
        w.UpdraftVent(6620.0f, 4470.0f, 6715.0f, 4780.0f, 1.32f, 1.0f);
        w.Cliff(6725.0f, 4500.0f, 6760.0f, 5260.0f);
        w.PogoNode(6815.0f, 4530.0f, 2.5f, 0.94f);
        w.PogoSaw(6905.0f, 4580.0f);

        // Checkpoint 2 Sanctuary
        w.Cliff(6960.0f, 4640.0f, 7110.0f, 5260.0f);
        w.StageCheckpoint(7035.0f, 4640.0f);

        // Zone 3: low-ceiling Domino Flame bridge + Updraft + Armored Drone finale
        w.Cliff(7120.0f, 4500.0f, 7660.0f, 4532.0f);
        w.CeilSpikes(7130.0f, 4532.0f, 7650.0f, 4550.0f);
        w.DominoBridge(7120.0f, 4640.0f, 12, 40.0f, 4.0f, 0.0f, 0.12f, 0.24f, 3.0f);
        w.FlameVent(7296.0f, 4640.0f, 56.0f, 2.0f, 0.0f);
        w.FlameVent(7472.0f, 4640.0f, 56.0f, 2.0f, 0.5f);

        w.Cliff(7680.0f, 4740.0f, 7775.0f, 5260.0f);
        w.UpdraftVent(7685.0f, 4500.0f, 7770.0f, 4740.0f, 1.15f, 0.0f);
        w.ArmoredPogoDrone(7865.0f, 4640.0f, 46.0f, 1.4f, 0.20f);
        w.Pearl(7960.0f, 4565.0f);
        w.PogoNode(8020.0f, 4620.0f, 2.5f, 0.94f);

        // Exit Sanctuary
        w.Cliff(8085.0f, 4640.0f, 8340.0f, 5260.0f);
        w.Cliff(8340.0f, 4520.0f, 8380.0f, 5260.0f);
        w.StoneLamp(8150.0f, 4640.0f);
        w.Gate(8245.0f, 4640.0f);
    }

    void BuildJadeGauntletStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[15], 5000, 4990);
        // Emerald Crystal Gorge (~3730px, 2 Stage Checkpoints)
        w.Cliff(4930.0f, 5020.0f, 5130.0f, 5260.0f);
        w.Cliff(4890.0f, 4800.0f, 4930.0f, 5260.0f);
        w.StoneLamp(5060.0f, 5020.0f);

        // Zone 1: 14-tile low-ceiling Domino Pogo Sprint
        w.Cliff(5140.0f, 4865.0f, 5770.0f, 4895.0f);
        w.CeilSpikes(5150.0f, 4895.0f, 5760.0f, 4913.0f);
        w.DominoBridge(5140.0f, 5020.0f, 14, 40.0f, 4.0f, 0.0f, 0.11f, 0.23f, 3.0f);
        w.PogoSaw(5360.0f, 4990.0f);
        w.Pearl(5470.0f, 4950.0f);
        w.PogoSaw(5580.0f, 4990.0f);
        w.PogoNode(5845.0f, 5000.0f, 2.5f, 0.94f);

        // Checkpoint 1 Sanctuary
        w.Cliff(5920.0f, 4980.0f, 6080.0f, 5260.0f);
        w.StageCheckpoint(6000.0f, 4980.0f);

        // Zone 2: Crumble-Wall + mid-air Warp Portal -> spiked-ceiling Armored Drone chasm
        w.CrumbleWall(6135.0f, 4845.0f, 6157.0f, 4970.0f, 0.55f, 3.0f);
        w.CrumbleWall(6235.0f, 4780.0f, 6257.0f, 4905.0f, 0.55f, 3.0f);
        w.WarpPortal(6330.0f, 4800.0f, 0);
        w.WarpPortal(6460.0f, 4820.0f, 0);

        w.Cliff(6420.0f, 4690.0f, 7090.0f, 4720.0f);
        w.CeilSpikes(6430.0f, 4720.0f, 7080.0f, 4738.0f);
        w.ArmoredPogoDrone(6560.0f, 4860.0f, 46.0f, 1.3f, 0.20f);
        w.PogoNode(6725.0f, 4845.0f, 2.5f, 0.90f);
        w.Pearl(6725.0f, 4786.0f);
        w.PogoSaw(6835.0f, 4850.0f, 44.0f, 1.6f, 0.20f);
        w.ArmoredPogoDrone(7005.0f, 4845.0f, 0.0f, 0.0f, 0.0f, 34.0f, 1.2f, 0.20f);

        // Checkpoint 2 Sanctuary
        w.Cliff(7100.0f, 4820.0f, 7250.0f, 5260.0f);
        w.StageCheckpoint(7175.0f, 4820.0f);

        // Zone 3: Ascending Domino Staircase + mid-air Slash Lever Updraft + Triple Pogo sky bridge finale
        w.DominoBridge(7260.0f, 4820.0f, 8, 40.0f, 4.0f, -14.0f, 0.12f, 0.24f, 3.0f);
        w.SlashLever(7665.0f, 4680.0f, 0.0f);
        w.Cliff(7715.0f, 4750.0f, 7820.0f, 5260.0f);
        w.UpdraftVent(7725.0f, 4480.0f, 7815.0f, 4750.0f, 1.32f, 1.0f);
        w.Cliff(7820.0f, 4520.0f, 7855.0f, 5260.0f);
        w.PogoSaw(7945.0f, 4560.0f);
        w.PogoNode(8055.0f, 4550.0f, 2.5f, 0.94f);
        w.Pearl(8055.0f, 4488.0f);
        w.PulseLaser(8120.0f, 4410.0f, 90.0f, 2.2f, 0.35f);
        w.ArmoredPogoDrone(8175.0f, 4560.0f, 48.0f, 1.4f, 0.20f);

        // Exit Sanctuary
        w.Cliff(8320.0f, 4580.0f, 8580.0f, 5260.0f);
        w.Cliff(8580.0f, 4460.0f, 8620.0f, 5260.0f);
        w.StoneLamp(8385.0f, 4580.0f);
        w.Gate(8475.0f, 4580.0f);
    }

    void BuildAuroraSummitStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[16], 5000, 4990);
        // Aurora Snow Peak (~8,300 px open-sky wide-span summit, ZERO CeilSpikes, 4 Checkpoints, 3 Pearls)
        w.Cliff(4930.0f, 5020.0f, 5130.0f, 5280.0f);
        w.Cliff(4890.0f, 4800.0f, 4930.0f, 5280.0f);
        w.StoneLamp(5070.0f, 5020.0f);

        // Section 1: Retracting-Spike Pillars & Wide Pogo Chain (Spawn -> CP 1)
        w.Cliff(5375.0f, 5020.0f, 5431.0f, 5280.0f);
        w.RetractSpikes(5377.0f, 5004.0f, 5429.0f, 5020.0f, 2.2f, 0.0f);
        w.PogoSaw(5665.0f, 4995.0f);
        w.PogoNode(5905.0f, 4970.0f, 2.5f, 0.94f);
        w.Cliff(6045.0f, 5010.0f, 6101.0f, 5280.0f);
        w.RetractSpikes(6047.0f, 4994.0f, 6099.0f, 5010.0f, 2.2f, 0.50f);

        // CP 1 Sanctuary
        w.Cliff(6340.0f, 5010.0f, 6490.0f, 5280.0f);
        w.StageCheckpoint(6410.0f, 5010.0f);
        w.StoneLamp(6455.0f, 5010.0f);

        // Section 2: Dual Orbital PogoSaws & Long-Track Gliding Saw (CP 1 -> CP 2)
        w.OrbitPogoSaw(6735.0f, 4985.0f, 70.0f, 34.0f, 1.5708f);
        w.OrbitPogoSaw(7065.0f, 4965.0f, 70.0f, 34.0f, 4.7124f);
        w.Pearl(7065.0f, 4845.0f);
        w.PogoSaw(7345.0f, 4970.0f, 55.0f, 3.8f, 0.22f);
        w.PogoNode(7680.0f, 4935.0f, 2.5f, 0.94f);

        // CP 2 Sanctuary
        w.Cliff(7885.0f, 4960.0f, 8035.0f, 5280.0f);
        w.StageCheckpoint(7955.0f, 4960.0f);
        w.StoneLamp(8000.0f, 4960.0f);

        // Section 3: Wide-Span Alpine Updraft Pillars & Mid-Air Lever (CP 2 -> CP 3)
        w.Cliff(8185.0f, 5020.0f, 8255.0f, 5280.0f);
        w.UpdraftVent(8190.0f, 4740.0f, 8250.0f, 5020.0f, 1.20f, 0.0f);
        w.PulseLaser(8382.0f, 4640.0f, 90.0f, 2.3f, 0.0f);
        w.Cliff(8515.0f, 5000.0f, 8585.0f, 5280.0f);
        w.UpdraftVent(8520.0f, 4720.0f, 8580.0f, 5000.0f, 1.22f, 0.0f);
        w.SlashLever(8720.0f, 4785.0f, 0.0f);
        w.Pearl(8720.0f, 4720.0f);
        w.PulseLaser(8790.0f, 4620.0f, 90.0f, 2.3f, 0.45f);
        w.Cliff(8855.0f, 5020.0f, 8935.0f, 5280.0f);
        w.UpdraftVent(8860.0f, 4630.0f, 8930.0f, 5020.0f, 1.32f, 1.0f);
        w.PogoNode(9100.0f, 4695.0f, 2.5f, 0.94f);

        // CP 3 Sanctuary
        w.Cliff(9285.0f, 4740.0f, 9435.0f, 5280.0f);
        w.StageCheckpoint(9355.0f, 4740.0f);
        w.StoneLamp(9400.0f, 4740.0f);

        // Section 4: Fractured Domino Relay & Crumble-Wall Vaults (CP 3 -> CP 4)
        w.DominoBridge(9445.0f, 4740.0f, 5, 40.0f, 4.0f, 0.0f, 0.12f, 0.24f, 3.0f);
        w.Cliff(9875.0f, 4740.0f, 9931.0f, 5280.0f);
        w.RetractSpikes(9877.0f, 4724.0f, 9929.0f, 4740.0f, 2.0f, 0.25f);
        w.DominoBridge(10105.0f, 4740.0f, 5, 40.0f, 4.0f, -10.0f, 0.12f, 0.24f, 3.0f);
        w.CrumbleWall(10435.0f, 4600.0f, 10457.0f, 4715.0f, 0.55f, 3.0f);
        w.PogoSaw(10550.0f, 4640.0f);
        w.CrumbleWall(10655.0f, 4565.0f, 10677.0f, 4685.0f, 0.55f, 3.0f);

        // CP 4 Sanctuary
        w.Cliff(10845.0f, 4620.0f, 10995.0f, 5280.0f);
        w.StageCheckpoint(10915.0f, 4620.0f);
        w.StoneLamp(10960.0f, 4620.0f);

        // Section 5: Endless Sky Finale — Zero Floor to Summit Sanctuary (CP 4 -> Exit Gate)
        w.CrumbleWall(11135.0f, 4505.0f, 11157.0f, 4630.0f, 0.55f, 3.0f);
        w.CrumbleWall(11280.0f, 4475.0f, 11302.0f, 4600.0f, 0.55f, 3.0f);
        w.Cliff(11470.0f, 4560.0f, 11522.0f, 5280.0f);
        w.RetractSpikes(11472.0f, 4544.0f, 11520.0f, 4560.0f, 2.0f, 0.15f);
        w.OrbitPogoSaw(11745.0f, 4530.0f, 76.0f, 36.0f, 1.5708f);
        w.ArmoredPogoDrone(11995.0f, 4535.0f, 60.0f, 2.1f, 0.15f);
        w.SlashLever(12190.0f, 4460.0f, 1.0f);
        w.Pearl(12190.0f, 4405.0f);
        w.Cliff(12245.0f, 4240.0f, 12283.0f, 4375.0f);
        w.SwitchGate(12253.0f, 4375.0f, 12275.0f, 4535.0f, false);
        w.Cliff(12285.0f, 4535.0f, 12365.0f, 5280.0f);
        w.UpdraftVent(12290.0f, 4260.0f, 12360.0f, 4535.0f, 1.25f, 0.0f);
        w.PogoSaw(12630.0f, 4345.0f, 52.0f, 2.8f, 0.20f);
        w.PogoNode(12965.0f, 4310.0f, 2.5f, 0.94f);

        // Summit Sanctuary
        w.Cliff(13170.0f, 4340.0f, 13460.0f, 5280.0f);
        w.Cliff(13460.0f, 4180.0f, 13500.0f, 5280.0f);
        w.StoneLamp(13230.0f, 4340.0f);
        w.StoneLamp(13410.0f, 4340.0f);
        w.Gate(13315.0f, 4340.0f);
    }

    void BuildPathOfTrialsStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[17], 5000, 4990);
        // Golden Celestial Citadel (~10,345 px, ZERO UpdraftVents, ZERO CeilSpikes, 5 Checkpoints, 3 Pearls)
        w.Cliff(4930.0f, 5020.0f, 5130.0f, 5280.0f);
        w.Cliff(4890.0f, 4780.0f, 4930.0f, 5280.0f);
        w.StoneLamp(5070.0f, 5020.0f);

        // Room 1: Dash-Crystal Open-Sky Chain -> CP 1
        w.DashCrystal(5320.0f, 4965.0f);
        w.Cliff(5585.0f, 5020.0f, 5637.0f, 5280.0f);
        w.RetractSpikes(5587.0f, 5004.0f, 5635.0f, 5020.0f, 2.0f, 0.0f);
        w.PogoSaw(5865.0f, 4995.0f, 58.0f, 2.6f, 0.20f);
        w.PulseLaser(6120.0f, 4680.0f, 90.0f, 2.2f, 0.0f);
        w.DashCrystal(6210.0f, 4930.0f);
        w.PogoNode(6445.0f, 4950.0f, 2.5f, 0.94f);

        // CP 1 Sanctuary
        w.Cliff(6655.0f, 4990.0f, 6805.0f, 5280.0f);
        w.StageCheckpoint(6725.0f, 4990.0f);
        w.StoneLamp(6770.0f, 4990.0f);

        // Room 2: Cassette Rhythm Blocks & Orbital Saws -> CP 2
        w.RhythmBlock(6985.0f, 4990.0f, 7041.0f, 5012.0f, 2.6f, 0, 0.0f);
        w.RhythmBlock(7215.0f, 4955.0f, 7271.0f, 4977.0f, 2.6f, 1, 0.0f);
        w.OrbitPogoSaw(7515.0f, 4940.0f, 72.0f, 36.0f, 1.5708f);
        w.Pearl(7515.0f, 4815.0f);
        w.RhythmBlock(7785.0f, 4815.0f, 7809.0f, 4945.0f, 2.6f, 0, 0.0f);
        w.RhythmBlock(7935.0f, 4760.0f, 7959.0f, 4890.0f, 2.6f, 1, 0.0f);
        w.DashCrystal(8115.0f, 4795.0f);
        w.PogoSaw(8285.0f, 4830.0f, 0.0f, 0.0f, 0.0f, 44.0f, 2.2f, 0.20f);

        // CP 2 Sanctuary
        w.Cliff(8465.0f, 4870.0f, 8615.0f, 5280.0f);
        w.StageCheckpoint(8535.0f, 4870.0f);
        w.StoneLamp(8580.0f, 4870.0f);

        // Room 3: Kinetic Bumpers & Crescent Halberds -> CP 3
        w.BumperOrb(8815.0f, 4865.0f);
        w.Pendulum(8975.0f, 4690.0f, 108.0f);
        w.BumperOrb(9125.0f, 4850.0f, 420.0f, 90.0f, 46.0f, 2.0f, 0.20f);
        w.ArmoredPogoDrone(9445.0f, 4845.0f, 56.0f, 2.2f, 0.18f);
        w.OrbitBumperOrb(9785.0f, 4835.0f, 56.0f, 34.0f, 0.0f);
        w.Pearl(9785.0f, 4710.0f);
        w.Pendulum(9985.0f, 4670.0f, 112.0f);
        w.DashCrystal(10060.0f, 4820.0f);

        // CP 3 Sanctuary
        w.Cliff(10275.0f, 4860.0f, 10425.0f, 5280.0f);
        w.StageCheckpoint(10345.0f, 4860.0f);
        w.StoneLamp(10390.0f, 4860.0f);

        // Room 4: Fractured Domino Sprint & Mid-Air Warp Fold -> CP 4
        w.DominoBridge(10435.0f, 4860.0f, 5, 40.0f, 4.0f, 0.0f, 0.11f, 0.22f, 2.8f);
        w.Cliff(10865.0f, 4860.0f, 10917.0f, 5280.0f);
        w.RetractSpikes(10867.0f, 4844.0f, 10915.0f, 4860.0f, 1.9f, 0.15f);
        w.DominoBridge(11095.0f, 4860.0f, 4, 40.0f, 4.0f, -12.0f, 0.11f, 0.22f, 2.8f);
        w.WarpPortal(11445.0f, 4790.0f, 0);
        w.WarpPortal(11625.0f, 4630.0f, 0);
        w.PogoSaw(11625.0f, 4735.0f);
        w.CrumbleWall(11775.0f, 4620.0f, 11797.0f, 4745.0f, 0.50f, 2.8f);
        w.DashCrystal(11935.0f, 4660.0f);

        // CP 4 Sanctuary
        w.Cliff(12130.0f, 4710.0f, 12280.0f, 5280.0f);
        w.StageCheckpoint(12200.0f, 4710.0f);
        w.StoneLamp(12245.0f, 4710.0f);

        // Room 5: Double-Orbit Saw Vortex & Rhythm Wall Ascent -> CP 5
        w.CrumbleWall(12430.0f, 4595.0f, 12452.0f, 4715.0f, 0.50f, 2.8f);
        w.RhythmBlock(12590.0f, 4555.0f, 12614.0f, 4685.0f, 2.6f, 1, 0.0f);
        w.OrbitPogoSaw(12855.0f, 4625.0f, 74.0f, 38.0f, 1.5708f);
        w.PulseLaser(13015.0f, 4420.0f, 90.0f, 2.2f, 0.35f);
        w.OrbitPogoSaw(13195.0f, 4605.0f, 74.0f, 38.0f, 4.7124f);
        w.BumperOrb(13450.0f, 4595.0f);
        w.RhythmBlock(13605.0f, 4585.0f, 13657.0f, 4607.0f, 2.6f, 0, 0.0f);

        // CP 5 Sanctuary
        w.Cliff(13815.0f, 4610.0f, 13965.0f, 5280.0f);
        w.StageCheckpoint(13885.0f, 4610.0f);
        w.StoneLamp(13930.0f, 4610.0f);

        // Room 6: Path-of-Pain Final Parry-Pogo Trial -> Golden Sanctum
        w.Cliff(14175.0f, 4610.0f, 14227.0f, 5280.0f);
        w.RetractSpikes(14177.0f, 4594.0f, 14225.0f, 4610.0f, 1.9f, 0.30f);
        w.PogoSaw(14415.0f, 4620.0f, 48.0f, 3.0f, 0.25f);
        w.DashCrystal(14365.0f, 4520.0f);
        w.DashCrystal(14635.0f, 4520.0f);
        w.ArmoredPogoDrone(14665.0f, 4615.0f, 0.0f, 0.0f, 0.0f, 36.0f, 1.8f, 0.20f);
        w.TalismanSpirit(14735.0f, 4495.0f, 1.95f, 20.0f, 1.4f, 3.0f);
        w.ParryTarget(14845.0f, 4520.0f, 0.0f);
        w.Pearl(14795.0f, 4435.0f);
        w.Cliff(14885.0f, 4280.0f, 14925.0f, 4445.0f);
        w.SwitchGate(14893.0f, 4445.0f, 14917.0f, 4645.0f, true);
        w.Cliff(14885.0f, 4645.0f, 14925.0f, 5280.0f);
        w.PogoNode(15035.0f, 4565.0f, 2.5f, 0.94f);

        // Golden Sanctum
        w.Cliff(15175.0f, 4590.0f, 15490.0f, 5280.0f);
        w.Cliff(15490.0f, 4420.0f, 15530.0f, 5280.0f);
        w.StoneLamp(15235.0f, 4590.0f);
        w.StoneLamp(15435.0f, 4590.0f);
        w.Gate(15345.0f, 4590.0f);
    }

    void BuildCrystalSpireStage(LevelFileData& out) {
        // Hollow Knight-inspired interconnected hub-and-loop Amethyst Crystal Cavern:
        // Central Atrium (visible locked Sanctum) -> East Flip-Gallery -> North 810px Vertical Chimney
        // -> West Sky-Bridge -> Breakable Shortcut Wall & Resonance Lever (unlocks Sanctum) -> SE Plunge!
        // ZERO UpdraftVents, ZERO CeilSpikes, 4 Checkpoints, 3 Pearls.
        StageWriter w(out, kInkStages[18], 5040, 4988);

        // --- Wing 0: Central Crystal Atrium & Locked Exit Sanctum ---
        w.Cliff(4880.0f, 4340.0f, 4920.0f, 5360.0f);
        w.Cliff(4920.0f, 5020.0f, 5360.0f, 5360.0f);
        w.StoneLamp(4985.0f, 5020.0f);
        w.StoneLamp(5315.0f, 5020.0f);
        // Locked Sanctum clearly framed straight ahead from Spawn
        w.Cliff(5480.0f, 4980.0f, 5710.0f, 5030.0f);
        w.Cliff(5480.0f, 4790.0f, 5522.0f, 4845.0f);
        w.SwitchGate(5490.0f, 4845.0f, 5514.0f, 4980.0f, true);
        w.Cliff(5670.0f, 4790.0f, 5710.0f, 4980.0f);
        w.Cliff(5480.0f, 4755.0f, 5710.0f, 4790.0f);
        w.StoneLamp(5545.0f, 4980.0f);
        w.Gate(5590.0f, 4980.0f);
        // Forgiving stepping ledge & open lower passage east underneath the Sanctum
        w.Cliff(5390.0f, 5090.0f, 5450.0f, 5112.0f);
        w.Cliff(5360.0f, 5160.0f, 5860.0f, 5360.0f);

        // --- Wing 1: Eastward Crystal Flip-Gallery -> CP 1 ---
        w.Cliff(5860.0f, 5130.0f, 6030.0f, 5360.0f);
        w.StoneLamp(5930.0f, 5130.0f);
        // Safe lesson: step-triggered Flip-Slab with generous recovery ledge
        w.FlipPlatform(6100.0f, 5110.0f, 88.0f, 18.0f, 0.0f, 0.65f, 0.0f);
        w.Cliff(6260.0f, 5110.0f, 6360.0f, 5360.0f);
        // Crystal mining belt + high overhead timing laser
        w.Conveyor(6420.0f, 5100.0f, 150.0f, 130.0f);
        w.PulseLaser(6495.0f, 4830.0f, 90.0f, 2.5f, 0.0f);
        // Alternating rhythmic Flip-Slabs + DashCrystal + tracked PogoSaw
        w.FlipPlatform(6655.0f, 5090.0f, 80.0f, 18.0f, 2.6f, 0.58f, 0.0f);
        w.DashCrystal(6825.0f, 5015.0f);
        w.FlipPlatform(6910.0f, 5070.0f, 80.0f, 18.0f, 2.6f, 0.58f, 0.5f);
        w.PogoSaw(7090.0f, 5055.0f, 0.0f, 0.0f, 0.0f, 44.0f, 2.0f, 0.20f);
        w.FlipPlatform(7195.0f, 5060.0f, 76.0f, 18.0f, 0.0f, 0.55f, 0.0f);

        // Bench Sanctuary CP 1
        w.Cliff(7320.0f, 5050.0f, 7580.0f, 5360.0f);
        w.StageCheckpoint(7430.0f, 5050.0f);
        w.StoneLamp(7520.0f, 5050.0f);

        // --- Wing 2: Grand Vertical Crystal Chimney (y=5050 -> 4240) -> CP 2 ---
        w.Cliff(7780.0f, 4050.0f, 7820.0f, 5360.0f);
        w.Cliff(7300.0f, 4240.0f, 7340.0f, 4910.0f);
        w.FlipPlatform(7580.0f, 4940.0f, 84.0f, 18.0f, 0.0f, 0.62f, 0.0f);
        w.CrumbleWall(7342.0f, 4760.0f, 7366.0f, 4885.0f, 0.55f, 2.8f);
        w.RhythmBlock(7595.0f, 4680.0f, 7621.0f, 4810.0f, 2.8f, 0, 0.0f);
        w.DashCrystal(7490.0f, 4660.0f);
        w.RhythmBlock(7370.0f, 4520.0f, 7396.0f, 4650.0f, 2.8f, 1, 0.0f);
        w.BumperOrb(7545.0f, 4530.0f, 430.0f, 110.0f);
        // Optional eastern side alcove: Pearl #1
        w.Cliff(7665.0f, 4445.0f, 7780.0f, 4475.0f);
        w.Pearl(7725.0f, 4395.0f);
        w.FlipPlatform(7475.0f, 4380.0f, 80.0f, 18.0f, 2.6f, 0.58f, 0.0f);
        w.PogoSaw(7405.0f, 4295.0f);

        // Bench Sanctuary CP 2
        w.Cliff(7340.0f, 4240.0f, 7560.0f, 4270.0f);
        w.StageCheckpoint(7445.0f, 4240.0f);
        w.StoneLamp(7515.0f, 4240.0f);

        // --- Wing 3: Crystal Crown Westward Sky-Bridge -> CP 3 ---
        w.FlipPlatform(7120.0f, 4260.0f, 78.0f, 18.0f, 2.6f, 0.58f, 0.0f);
        w.OrbitPogoSaw(6945.0f, 4240.0f, 62.0f, 34.0f, 1.5708f);
        w.Pearl(6945.0f, 4125.0f);
        w.DashCrystal(6740.0f, 4220.0f);
        w.PulseLaser(6605.0f, 4010.0f, 90.0f, 2.4f, 0.25f);
        w.FlipPlatform(6550.0f, 4280.0f, 80.0f, 18.0f, 2.6f, 0.58f, 0.5f);
        w.ArmoredPogoDrone(6360.0f, 4280.0f, 52.0f, 2.0f, 0.20f);
        w.Cliff(6185.0f, 4330.0f, 6235.0f, 4440.0f);
        w.RetractSpikes(6187.0f, 4314.0f, 6233.0f, 4330.0f, 2.0f, 0.15f);
        w.BumperOrb(6085.0f, 4290.0f, 400.0f, 95.0f);

        // Bench Sanctuary CP 3
        w.Cliff(5810.0f, 4340.0f, 6010.0f, 4380.0f);
        w.StageCheckpoint(5905.0f, 4340.0f);
        w.StoneLamp(5965.0f, 4340.0f);

        // --- Wing 4: Breakable Shortcut Wall & Western Resonance Altar -> CP 4 -> SE Plunge ---
        w.PogoNode(5680.0f, 4390.0f, 2.5f, 0.94f);
        w.Cliff(5460.0f, 4460.0f, 5600.0f, 4500.0f);
        w.Cliff(5340.0f, 4320.0f, 5368.0f, 4470.0f);
        w.BreakScreen(5340.0f, 4470.0f, 5368.0f, 4560.0f);
        w.Cliff(5340.0f, 4560.0f, 5460.0f, 4600.0f);
        w.FlipPlatform(5175.0f, 4580.0f, 80.0f, 18.0f, 0.0f, 0.60f, 0.0f);
        w.TalismanSpirit(5125.0f, 4470.0f, 2.2f, 22.0f, 1.4f, 3.0f);

        // Western Resonance Altar (permanent lever unlocks Sanctum Gate below!)
        w.Cliff(4920.0f, 4610.0f, 5110.0f, 4650.0f);
        w.StoneLamp(4945.0f, 4610.0f);
        w.SlashLever(4985.0f, 4580.0f, 0.0f);
        w.Pearl(4985.0f, 4505.0f);
        w.StageCheckpoint(5055.0f, 4610.0f);

        // SE Plunge back onto Central Atrium Bridge -> unlocked Exit Sanctum
        w.PulseLaser(5220.0f, 4740.0f, 0.0f, 2.4f, 0.0f);
        w.BumperOrb(5240.0f, 4860.0f, 360.0f, 80.0f);
    }

    void BuildFanMasterStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[19], 5020, 5052);
        // Clean Sakura shrine arena with tall climbable outer walls
        w.Cliff(4870.0f, 4720.0f, 4910.0f, 5300.0f);
        w.Cliff(5530.0f, 4720.0f, 5570.0f, 5300.0f);
        w.Cliff(4910.0f, 5080.0f, 5530.0f, 5300.0f);
        w.StoneLamp(4950.0f, 5080.0f);
        w.StoneLamp(5220.0f, 5080.0f);
        w.StoneLamp(5490.0f, 5080.0f);
        w.Bamboo(316, 4915.0f, 5080.0f, 26.0f, 120.0f);
        w.Bamboo(317, 5495.0f, 5080.0f, 26.0f, 110.0f);
        w.Boss3(5320.0f, 5080.0f, 4910.0f, 5530.0f);
    }

    void BuildInkWeaverStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[20], 5010, 5052);
        // Deep Crystal Cavern sanctum with two modest floating amethyst side ledges
        w.Cliff(4860.0f, 4700.0f, 4900.0f, 5300.0f);
        w.Cliff(5560.0f, 4700.0f, 5600.0f, 5300.0f);
        w.Cliff(4900.0f, 5080.0f, 5560.0f, 5300.0f);
        w.Cliff(4920.0f, 4970.0f, 4990.0f, 4990.0f);
        w.Cliff(5470.0f, 4970.0f, 5540.0f, 4990.0f);
        w.StoneLamp(4955.0f, 5080.0f);
        w.StoneLamp(5230.0f, 5080.0f);
        w.StoneLamp(5505.0f, 5080.0f);
        w.Boss4(5230.0f, 4950.0f, 4900.0f, 5560.0f, 5080.0f);
    }

    void BuildAstralShogunStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[21], 4990, 5052);
        // Grand Golden Citadel ceremonial summit — wide unobstructed duel terrace
        w.Cliff(4840.0f, 4680.0f, 4880.0f, 5300.0f);
        w.Cliff(5580.0f, 4680.0f, 5620.0f, 5300.0f);
        w.Cliff(4880.0f, 5080.0f, 5580.0f, 5300.0f);
        w.StoneLamp(4930.0f, 5080.0f);
        w.StoneLamp(5230.0f, 5080.0f);
        w.StoneLamp(5530.0f, 5080.0f);
        w.Boss5(5360.0f, 5080.0f, 4880.0f, 5580.0f);
    }

    void BuildDiceFiendStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[22], 4990, 5052);
        // Neon Blood-Moon casino sanctum with crisp stone lamps & open floor for card parrying
        w.Cliff(4840.0f, 4680.0f, 4880.0f, 5300.0f);
        w.Cliff(5580.0f, 4680.0f, 5620.0f, 5300.0f);
        w.Cliff(4880.0f, 5080.0f, 5580.0f, 5300.0f);
        w.StoneLamp(4940.0f, 5080.0f);
        w.StoneLamp(5230.0f, 5080.0f);
        w.StoneLamp(5520.0f, 5080.0f);
        w.Boss6(5260.0f, 4956.0f, 4880.0f, 5580.0f, 5080.0f);
    }

    void BuildIronDrakeStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[23], 4970, 5052);
        // Long stormy viaduct railway deck with two modest side platforms for jumping charges
        w.Cliff(4820.0f, 4660.0f, 4860.0f, 5300.0f);
        w.Cliff(5600.0f, 4660.0f, 5640.0f, 5300.0f);
        w.Cliff(4860.0f, 5080.0f, 5600.0f, 5300.0f);
        w.Cliff(4930.0f, 4965.0f, 5020.0f, 4985.0f);
        w.Cliff(5440.0f, 4965.0f, 5530.0f, 4985.0f);
        w.StoneLamp(4910.0f, 5080.0f);
        w.StoneLamp(5550.0f, 5080.0f);
        w.Boss7(5360.0f, 5080.0f, 4860.0f, 5600.0f);
    }

    void BuildOperaMasterStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[24], 4980, 5052);
        // Luminous Ivory Sky-Palace amphitheater stage with wide elevated rafters space
        w.Cliff(4820.0f, 4660.0f, 4860.0f, 5300.0f);
        w.Cliff(5600.0f, 4660.0f, 5640.0f, 5300.0f);
        w.Cliff(4860.0f, 5080.0f, 5600.0f, 5300.0f);
        w.StoneLamp(4920.0f, 5080.0f);
        w.StoneLamp(5230.0f, 5080.0f);
        w.StoneLamp(5540.0f, 5080.0f);
        w.Boss8(5260.0f, 4962.0f, 4860.0f, 5600.0f, 5080.0f);
    }

    void BuildBloomLotusStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[25], 4960, 5052);
        // Emerald Gorge conservatory arena with 3 floating lotus platforms for P2 Thorn Floor
        w.Cliff(4820.0f, 4660.0f, 4860.0f, 5300.0f);
        w.Cliff(5600.0f, 4660.0f, 5640.0f, 5300.0f);
        w.Cliff(4860.0f, 5080.0f, 5600.0f, 5300.0f);
        w.Cliff(4915.0f, 4985.0f, 5005.0f, 5003.0f);
        w.Cliff(5075.0f, 4985.0f, 5165.0f, 5003.0f);
        w.Cliff(5235.0f, 4985.0f, 5325.0f, 5003.0f);
        w.StoneLamp(4895.0f, 5080.0f);
        w.StoneLamp(5365.0f, 5080.0f);
        w.Boss9(5470.0f, 5080.0f, 4860.0f, 5600.0f);
    }

    void BuildAbyssalGalleonStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[26], 4960, 5052);
        // Stormy Pagoda harbor dock with one side perch for dodging ship cannonballs & jaw lasers
        w.Cliff(4820.0f, 4660.0f, 4860.0f, 5300.0f);
        w.Cliff(5600.0f, 4660.0f, 5640.0f, 5300.0f);
        w.Cliff(4860.0f, 5080.0f, 5600.0f, 5300.0f);
        w.Cliff(4930.0f, 4965.0f, 5025.0f, 4983.0f);
        w.StoneLamp(4900.0f, 5080.0f);
        w.StoneLamp(5250.0f, 5080.0f);
        w.Boss10(5475.0f, 5080.0f, 4860.0f, 5600.0f);
    }

    void BuildConcertTwinsStage(LevelFileData& out) {
        StageWriter w(out, kInkStages[27], 5230, 5052);
        // Dusk Bamboo wide open dueling courtyard (740px wide, 2 crisp optional high perches, zero clutter!)
        w.Cliff(4820.0f, 4660.0f, 4860.0f, 5300.0f);
        w.Cliff(5600.0f, 4660.0f, 5640.0f, 5300.0f);
        w.Cliff(4860.0f, 5080.0f, 5600.0f, 5300.0f);
        w.Cliff(4925.0f, 4972.0f, 5005.0f, 4990.0f);
        w.Cliff(5455.0f, 4972.0f, 5535.0f, 4990.0f);
        w.StoneLamp(4895.0f, 5080.0f);
        w.StoneLamp(5565.0f, 5080.0f);
        w.Boss11(5460.0f, 5080.0f, 4860.0f, 5600.0f);
    }

    // =========================================================================
    // PUZZLE CHAPTERS (Stages 29..32) — Portal 2 / Animal Well / Yin-Yang
    // Zero new hero abilities: strictly Jump, Wall-Climb, Dash, Directional Slash!
    // =========================================================================
    void BuildPrismPuzzleStage(LevelFileData& out) {
        // Stage 29 · 折光 (PRISM, Mood 4 Sky Palace): 1-Mirror Warmup + 2-Mirror Portal Optics
        StageWriter w(out, kInkStages[28], 4896, 5048);
        // Outer sanctum walls & Chamber 1 floor
        w.Cliff(4780.0f, 4740.0f, 4820.0f, 5320.0f);
        w.Cliff(4820.0f, 5080.0f, 5280.0f, 5320.0f);
        w.Cliff(4820.0f, 4830.0f, 5280.0f, 4870.0f);
        w.StoneLamp(4854.0f, 5080.0f);

        // Chamber 1: Steady Right Laser -> Mirror #1 (slash 0->1 '\') -> Down to Receiver #1 (ch=1)
        w.SteadyLaser(4840.0f, 4980.0f, 0.0f);
        w.Cliff(4990.0f, 5022.0f, 5074.0f, 5038.0f); // Stepping ledge to slash Mirror #1 (leaves shaft x=5120 open!)
        w.PrismMirror(5120.0f, 4980.0f, 0);
        w.LaserReceiver(5120.0f, 5062.0f, 1, false);
        w.Pearl(5032.0f, 4996.0f);

        // Ch=1 unlocks Gate #1 + Cloud Bridge over chasm 5280..5420
        w.Cliff(5244.0f, 4870.0f, 5280.0f, 4966.0f);
        w.SwitchGate(5252.0f, 4966.0f, 5272.0f, 5080.0f, true, 1);
        w.HiddenBridge(5290.0f, 5080.0f, 5410.0f, 5096.0f, 1);

        // Chamber 2: Ceiling Down Laser -> Mirror #2 (slash 0->1 '\') -> Portal A -> Portal B -> Mirror #3 (slash 0->1 '\') -> Receiver #2 (ch=2)
        w.Cliff(5420.0f, 5080.0f, 6190.0f, 5320.0f);
        w.Cliff(5420.0f, 4830.0f, 6190.0f, 4870.0f);
        w.Cliff(6190.0f, 4740.0f, 6230.0f, 5320.0f);
        w.StoneLamp(5456.0f, 5080.0f);

        w.SteadyLaser(5520.0f, 4888.0f, 90.0f);
        w.PrismMirror(5520.0f, 5000.0f, 0);
        w.WarpPortal(5670.0f, 5000.0f, 0);
        w.WarpPortal(5755.0f, 4918.0f, 0);
        w.Cliff(5795.0f, 4992.0f, 5882.0f, 5008.0f); // Stepping ledge to slash Mirror #3 (leaves x=5925 open!)
        w.PrismMirror(5925.0f, 4918.0f, 0);
        w.LaserReceiver(5925.0f, 5062.0f, 2, false);
        w.Pearl(5610.0f, 4930.0f);
        w.Pearl(5838.0f, 4964.0f);

        // Ch=2 unlocks Final Gate #2 -> Exit Gate
        w.Cliff(6004.0f, 4870.0f, 6040.0f, 4966.0f);
        w.SwitchGate(6012.0f, 4966.0f, 6032.0f, 5080.0f, true, 2);
        w.StoneLamp(6070.0f, 5080.0f);
        w.Gate(6115.0f, 5080.0f);
    }

    void BuildBlockPuzzleStage(LevelFileData& out) {
        // Stage 30 · 移石 (BLOCK, Mood 6 Jade Gorge): Iron Seal Block + Laser-Melted Chain + Portal Weight Plate
        StageWriter w(out, kInkStages[29], 4896, 5048);
        w.Cliff(4780.0f, 4740.0f, 4820.0f, 5320.0f);
        w.Cliff(4820.0f, 5080.0f, 5350.0f, 5320.0f);
        w.Cliff(4820.0f, 4820.0f, 5350.0f, 4860.0f);
        w.StoneLamp(4850.0f, 5080.0f);

        // Chamber 1: Slash Iron Seal Block onto Weight Plate #1 (ch=1) -> Opens Gate #1 + Cloud Bridge
        w.PushBlock(5015.0f, 5050.0f);
        w.WeightPlate(5205.0f, 5080.0f, 1);
        w.Pearl(5110.0f, 5000.0f);
        w.Cliff(5306.0f, 4860.0f, 5342.0f, 4966.0f);
        w.SwitchGate(5314.0f, 4966.0f, 5334.0f, 5080.0f, true, 1);
        w.HiddenBridge(5360.0f, 5080.0f, 5470.0f, 5096.0f, 1);

        // Chamber 2: Redirect Laser upward via Mirror #1 -> Mirror #2 -> Melt Chain -> Drop Block #2 -> Push through Portal onto Upper Weight Plate #2!
        w.Cliff(5480.0f, 5080.0f, 6220.0f, 5320.0f);
        w.Cliff(5480.0f, 4820.0f, 6220.0f, 4860.0f);
        w.Cliff(6220.0f, 4740.0f, 6260.0f, 5320.0f);
        w.StoneLamp(5510.0f, 5080.0f);

        w.SteadyLaser(5502.0f, 4982.0f, 0.0f);
        w.PrismMirror(5608.0f, 4982.0f, 2); // Start vertical '|'; slash once -> 3 '/' reflects UP!
        w.PrismMirror(5608.0f, 4892.0f, 3); // Pre-angled '/'; bounces UP beam RIGHT across Melt Chain!
        w.MeltChain(5720.0f, 4860.0f, 4916.0f, 0);
        w.PushBlock(5705.0f, 4914.0f);      // Suspended by Melt Chain until melted, then drops to floor!
        w.Pearl(5720.0f, 5016.0f);

        // Floor Portal A warps Block #2 into sealed upper alcove Portal B directly above Weight Plate #2 (ch=2)
        w.WarpPortal(5842.0f, 5054.0f, 0);
        w.Cliff(5898.0f, 4860.0f, 5914.0f, 4990.0f); // Alcove left glass-stone wall
        w.Cliff(5914.0f, 4974.0f, 6014.0f, 4990.0f); // Alcove floor shelf
        w.WarpPortal(5964.0f, 4908.0f, 0);
        w.WeightPlate(5964.0f, 4974.0f, 2);
        w.Pearl(5964.0f, 5032.0f);

        // Ch=2 unlocks Final Gate #2 -> Exit Gate
        w.Cliff(6028.0f, 4860.0f, 6064.0f, 4966.0f);
        w.SwitchGate(6036.0f, 4966.0f, 6056.0f, 5080.0f, true, 2);
        w.StoneLamp(6092.0f, 5080.0f);
        w.Gate(6136.0f, 5080.0f);
    }

    void BuildYinYangPuzzleStage(LevelFileData& out) {
        // Stage 31 · 阴阳 (YINYANG, Mood 9 Crystal Cavern): Active Yin-Yang Phase Steles + Remote Parried Orb Receiver
        StageWriter w(out, kInkStages[30], 4896, 5048);
        w.Cliff(4780.0f, 4740.0f, 4820.0f, 5320.0f);
        w.Cliff(4820.0f, 5080.0f, 5060.0f, 5320.0f);
        w.Cliff(4820.0f, 4820.0f, 6180.0f, 4860.0f);
        w.StoneLamp(4850.0f, 5080.0f);

        // Chamber 1: Yin-Yang Stele rhythm crossing (Phase 0 Blue solid <-> Phase 1 Red solid)
        w.YinYangStele(4990.0f, 5080.0f);
        w.YinYangBlock(5090.0f, 5058.0f, 5172.0f, 5080.0f, 0); // Blue (solid initially)
        w.YinYangStele(5194.0f, 5036.0f);                       // Slash to flip -> Red!
        w.YinYangBlock(5226.0f, 5036.0f, 5310.0f, 5058.0f, 1); // Red
        w.Pearl(5268.0f, 5004.0f);
        w.YinYangStele(5334.0f, 5016.0f);                       // Slash to flip -> Blue!
        w.YinYangBlock(5368.0f, 5054.0f, 5454.0f, 5076.0f, 0); // Blue

        // Chamber 2: Phase Barrier + Talisman Spirit Blue-Orb Parry into Remote Receiver (ch=1)
        w.Cliff(5480.0f, 5080.0f, 5830.0f, 5320.0f);
        w.StoneLamp(5502.0f, 5080.0f);
        w.YinYangStele(5546.0f, 5080.0f);
        w.Cliff(5588.0f, 4860.0f, 5616.0f, 4966.0f);
        w.YinYangBlock(5592.0f, 4966.0f, 5614.0f, 5080.0f, 0); // Dissolves when Phase 1 (Red)!

        // Respawning Talisman Spirit positioned above parry line with clear sightline to Receiver (ch=1, latch)
        w.TalismanSpirit(5776.0f, 4932.0f, 1.60f, 12.0f, 1.0f, 1.6f);
        w.LaserReceiver(5900.0f, 4968.0f, 1, true);
        w.Pearl(5720.0f, 4970.0f);

        // Ch=1 materializes Cloud Bridge over chasm 5830..5960 & opens Final Gate
        w.HiddenBridge(5840.0f, 5080.0f, 5952.0f, 5096.0f, 1);
        w.Cliff(5960.0f, 5080.0f, 6180.0f, 5320.0f);
        w.Cliff(6180.0f, 4740.0f, 6220.0f, 5320.0f);
        w.Cliff(5986.0f, 4860.0f, 6018.0f, 4966.0f);
        w.SwitchGate(5992.0f, 4966.0f, 6012.0f, 5080.0f, true, 1);
        w.Pearl(5896.0f, 5032.0f);
        w.StoneLamp(6042.0f, 5080.0f);
        w.Gate(6092.0f, 5080.0f);
    }

    void BuildGrandVaultPuzzleStage(LevelFileData& out) {
        // Stage 32 · 玄机 (VAULT, Mood 8 Golden Citadel): Grand 3-Circuit Finale (Prism+Portal -> MeltChain+Block -> Updraft+YinYang+Parry)
        StageWriter w(out, kInkStages[31], 4896, 5048);
        w.Cliff(4780.0f, 4720.0f, 4820.0f, 5320.0f);
        w.Cliff(4820.0f, 5080.0f, 6290.0f, 5320.0f);
        w.Cliff(4820.0f, 4800.0f, 6290.0f, 4840.0f);
        w.Cliff(6290.0f, 4720.0f, 6330.0f, 5320.0f);
        w.StoneLamp(4850.0f, 5080.0f);

        // Circuit 1: Terrace Laser -> Mirror #1 (slash 0->1 '\') -> Portal A -> Portal B (around optical divider wall!) -> Melts Chain (ch=1) & Drops Block!
        w.Cliff(4940.0f, 4994.0f, 5036.0f, 5010.0f);
        w.Cliff(5156.0f, 4840.0f, 5182.0f, 4988.0f); // Optical divider wall: blocks unreflected horizontal beam so Portal A->B is required!
        w.SteadyLaser(4840.0f, 4932.0f, 0.0f);
        w.PrismMirror(5082.0f, 4932.0f, 0);
        w.WarpPortal(5082.0f, 5034.0f, 0);
        w.WarpPortal(5258.0f, 4872.0f, 0);
        w.MeltChain(5258.0f, 4908.0f, 4956.0f, 1); // Melting drops Iron Block AND energizes ch=1 to open Gate #1!
        w.PushBlock(5243.0f, 4954.0f);             // Drops cleanly to floor when chain melts!
        w.Pearl(4988.0f, 4964.0f);

        // Ch=1 opens Vault Gate #1
        w.Cliff(5364.0f, 4840.0f, 5400.0f, 4966.0f);
        w.SwitchGate(5372.0f, 4966.0f, 5392.0f, 5080.0f, true, 1);

        // Circuit 2: Push fallen Iron Block through Gate #1 onto Weight Plate (ch=2) -> Opens Gate #2 & Powers Updraft!
        w.WeightPlate(5506.0f, 5080.0f, 2);
        w.Cliff(5604.0f, 4840.0f, 5640.0f, 4966.0f);
        w.SwitchGate(5612.0f, 4966.0f, 5632.0f, 5080.0f, true, 2);
        w.UpdraftVent(5662.0f, 4872.0f, 5734.0f, 5080.0f, 1.18f, 2.0f); // Driven by ch=2!
        w.Pearl(5698.0f, 4940.0f);

        // Circuit 3: Ride Updraft -> Upper Sanctum -> Yin-Yang Stele dissolves Blue Shield & solidifies Red Step -> Parry Blue Orb into Receiver #3 (ch=3) -> Cloud Bridge to Exit!
        w.Cliff(5756.0f, 4942.0f, 5884.0f, 4960.0f);
        w.YinYangStele(5816.0f, 4942.0f);
        w.YinYangBlock(5908.0f, 4932.0f, 5990.0f, 4952.0f, 1);  // Red platform (solid when Phase 1)
        w.YinYangBlock(6072.0f, 4856.0f, 6090.0f, 4936.0f, 0);  // Blue shield protecting Receiver #3 (dissolves when Phase 1!)
        w.TalismanSpirit(6020.0f, 4882.0f, 1.60f, 14.0f, 1.0f, 1.6f);
        w.LaserReceiver(6124.0f, 4906.0f, 3, true);
        w.HiddenBridge(6012.0f, 4944.0f, 6156.0f, 4960.0f, 3);
        w.Pearl(5948.0f, 4898.0f);

        // Golden Exit Sanctum
        w.Cliff(6164.0f, 4944.0f, 6290.0f, 5080.0f);
        w.StoneLamp(6178.0f, 4944.0f);
        w.Gate(6218.0f, 4944.0f);
    }

    void BuildDualPhasePuzzleStage(LevelFileData& out) {
        // Stage 33 · 双相 (DUAL, Mood 7 Aurora Snow Peak): Aerial Yin-Yang Rhythm + Portal-Warped Parried Orb Vault
        StageWriter w(out, kInkStages[32], 4896, 5048);
        w.Cliff(4780.0f, 4740.0f, 4820.0f, 5320.0f);
        w.Cliff(4820.0f, 5080.0f, 5050.0f, 5320.0f);
        w.Cliff(4820.0f, 4800.0f, 6320.0f, 4840.0f);
        w.StoneLamp(4850.0f, 5080.0f);

        // Section 1: Ascending Yin-Yang Stele + Dash Crystal + Phase-Barrier Dash Gauntlet (x=5050..5640)
        w.YinYangStele(4992.0f, 5080.0f);
        w.YinYangBlock(5086.0f, 5052.0f, 5156.0f, 5072.0f, 0); // Blue (solid at start)
        w.YinYangStele(5186.0f, 5022.0f);                       // Slash mid-air -> Red!
        w.DashCrystal(5186.0f, 4964.0f);
        w.YinYangBlock(5224.0f, 5016.0f, 5296.0f, 5036.0f, 1); // Red
        w.YinYangBlock(5322.0f, 4928.0f, 5342.0f, 5026.0f, 0); // Blue Barrier Wall (dissolved in Red Phase 1 -> dash straight through!)
        w.Pearl(5332.0f, 4968.0f);
        w.YinYangStele(5378.0f, 4992.0f);                       // Slash mid-air -> Blue!
        w.DashCrystal(5378.0f, 4940.0f);
        w.YinYangBlock(5416.0f, 5004.0f, 5488.0f, 5024.0f, 0); // Blue
        w.YinYangStele(5516.0f, 4980.0f);                       // Slash mid-air -> Red!
        w.YinYangBlock(5544.0f, 5040.0f, 5612.0f, 5060.0f, 1); // Red

        // Section 2: Sealed Optical Vault — Flip to Red (dissolve Blue Shield), hop onto stepping perch, then Parry Blue Orb rightward through Portal A -> Portal B -> Receiver #1!
        w.Cliff(5640.0f, 5080.0f, 6080.0f, 5320.0f);
        w.StageCheckpoint(5682.0f, 5080.0f);
        w.YinYangStele(5748.0f, 5080.0f);
        w.Cliff(5764.0f, 5008.0f, 5816.0f, 5024.0f);           // Stepping perch aligning natural +X parry straight through Portal A -> Portal B!
        w.TalismanSpirit(5854.0f, 4996.0f, 1.85f, 10.0f, 1.0f, 2.6f);
        w.WarpPortal(5898.0f, 4992.0f, 0);                     // Portal A: right of Spirit at parry height so +X parry exits Portal B straight into Receiver #1!
        w.Pearl(5790.0f, 4968.0f);

        // Sealed upper-right stone vault housing Portal B -> Blue Shield -> Receiver #1 (ch=1)
        w.Cliff(5926.0f, 4840.0f, 5948.0f, 4972.0f);
        w.Cliff(5926.0f, 4972.0f, 6086.0f, 4990.0f);
        w.Cliff(6080.0f, 4840.0f, 6098.0f, 4990.0f);           // Sealed vault right wall (prevents portal walk-off skip)
        w.WarpPortal(5982.0f, 4920.0f, 0);                     // Portal B exits horizontally right
        w.YinYangBlock(6016.0f, 4840.0f, 6034.0f, 4972.0f, 0); // Blue Shield (must flip Stele to Red!)
        w.LaserReceiver(6064.0f, 4920.0f, 1, true);            // Latches ch=1!

        // Ch=1 opens Vault Gate & materializes Cloud Bridge to Exit Sanctum
        w.SwitchGate(6044.0f, 4990.0f, 6064.0f, 5080.0f, true, 1);
        w.HiddenBridge(6090.0f, 5080.0f, 6186.0f, 5096.0f, 1);
        w.Pearl(6138.0f, 5032.0f);
        w.Cliff(6194.0f, 5080.0f, 6320.0f, 5320.0f);
        w.Cliff(6320.0f, 4740.0f, 6360.0f, 5320.0f);
        w.StoneLamp(6208.0f, 5080.0f);
        w.Gate(6248.0f, 5080.0f);
    }

    void BuildRefractPogoPuzzleStage(LevelFileData& out) {
        // Stage 34 · 刃折 (REFRACT, Mood 2 Storm Night Pagoda): Pogo-Saw Aerial Mirror Tuning + Yin-Yang Shutter + Pogo-Parry Melt Chain
        StageWriter w(out, kInkStages[33], 4896, 5048);
        w.Cliff(4780.0f, 4740.0f, 4820.0f, 5320.0f);
        w.Cliff(4820.0f, 5080.0f, 5040.0f, 5320.0f);
        w.Cliff(4820.0f, 4810.0f, 6300.0f, 4850.0f);
        w.StoneLamp(4850.0f, 5080.0f);

        // Section 1: Pogo off Saws to rotate 2 Aerial Mirrors (2->3 '/') + Flip Mid-Abyss Stele to dissolve Blue Shutter -> Receiver #1 (ch=1)
        w.SteadyLaser(4842.0f, 5016.0f, 0.0f);
        w.PogoSaw(5108.0f, 5060.0f);
        w.PrismMirror(5164.0f, 5016.0f, 2); // Start '|'; slash once -> 3 '/' shoots UP!
        w.DashCrystal(5108.0f, 4954.0f);
        w.PogoSaw(5222.0f, 4966.0f);
        w.PrismMirror(5164.0f, 4910.0f, 2); // Start '|'; slash once -> 3 '/' shoots RIGHT along y=4910!
        w.Pearl(5164.0f, 4960.0f);

        // Mid-abyss shrine island with Yin-Yang Stele (flips Blue Shutter at x=5346!)
        w.Cliff(5250.0f, 5048.0f, 5334.0f, 5074.0f);
        w.YinYangStele(5292.0f, 5048.0f);
        w.YinYangBlock(5346.0f, 4878.0f, 5366.0f, 4944.0f, 0); // Blue Shutter blocking laser until Red Phase 1!
        w.LaserReceiver(5446.0f, 4910.0f, 1, true);            // Latches ch=1!
        w.HiddenBridge(5344.0f, 5080.0f, 5490.0f, 5096.0f, 1);

        // Section 2: Pagoda Checkpoint -> Spike Moat Pogo-Parry through Arrow-Slit -> Melts Chain -> Iron Block drops onto Weight Plate #2 (ch=2)
        w.Cliff(5500.0f, 5080.0f, 6300.0f, 5320.0f);
        w.Cliff(6300.0f, 4740.0f, 6340.0f, 5320.0f);
        w.Cliff(5528.0f, 4850.0f, 5564.0f, 4968.0f);
        w.SwitchGate(5536.0f, 4968.0f, 5556.0f, 5080.0f, true, 1);
        w.StageCheckpoint(5598.0f, 5080.0f);
        w.StoneLamp(5656.0f, 5080.0f);

        // Spike moat (x=5704..6000) with 3 Pogo Saws + Overhead Talisman Spirit
        w.Spikes(5704.0f, 5064.0f, 6000.0f, 5080.0f);
        w.PogoSaw(5756.0f, 5024.0f);
        w.PogoSaw(5850.0f, 5012.0f);
        w.PogoSaw(5944.0f, 5024.0f);
        w.TalismanSpirit(5850.0f, 4910.0f, 1.85f, 16.0f, 1.1f, 2.6f);
        w.Pearl(5850.0f, 4968.0f);

        // Sealed Block-Drop Chamber (open arrow-slit y=4850..4926 for parried orb to melt chain!)
        w.Cliff(6004.0f, 4936.0f, 6022.0f, 5080.0f);
        w.MeltChain(6070.0f, 4850.0f, 4916.0f, 0);
        w.PushBlock(6055.0f, 4914.0f);          // Drops cleanly onto Weight Plate #2 when chain melts!
        w.WeightPlate(6070.0f, 5080.0f, 2);
        w.Pearl(6070.0f, 5018.0f);

        // Ch=2 opens Final Pagoda Gate -> Exit Gate
        w.Cliff(6136.0f, 4850.0f, 6172.0f, 4968.0f);
        w.SwitchGate(6144.0f, 4968.0f, 6164.0f, 5080.0f, true, 2);
        w.StoneLamp(6196.0f, 5080.0f);
        w.Gate(6234.0f, 5080.0f);
    }

    void BuildParadoxPhasePuzzleStage(LevelFileData& out) {
        // Stage 35 · 逆相 (PARADOX, Mood 3 Blood-Moon Temple): Phase-Trapdoor Block Drop + Optical Shutter Chasm + Phase-Wall Parry Finale
        StageWriter w(out, kInkStages[34], 4896, 5048);
        w.Cliff(4780.0f, 4740.0f, 4820.0f, 5320.0f);
        w.Cliff(4820.0f, 5080.0f, 5560.0f, 5320.0f);
        w.Cliff(4820.0f, 4800.0f, 6330.0f, 4840.0f);
        w.StoneLamp(4850.0f, 5080.0f);

        // Section 1: Phase-Trapdoor Iron Block Puzzle (Flip 0->1 drops Block from Blue Shelf onto Red Catcher -> Slash right into Portal A -> Portal B -> Weight Plate #1!)
        w.YinYangStele(4982.0f, 5080.0f);
        w.Cliff(5040.0f, 5020.0f, 5120.0f, 5036.0f);           // Stepping stone to climb up to Red Catcher
        w.YinYangBlock(5154.0f, 4946.0f, 5226.0f, 4966.0f, 0); // Blue Shelf holding Iron Block initially!
        w.PushBlock(5175.0f, 4916.0f);
        w.YinYangBlock(5154.0f, 5014.0f, 5286.0f, 5034.0f, 1); // Red Catcher catching block in Phase 1!
        w.WarpPortal(5264.0f, 4990.0f, 0);                     // Portal A on right end of Red Catcher
        // Zero-softlock safety loop: Portal C on floor directly below returns block to top Portal D if dropped!
        w.WarpPortal(5190.0f, 5056.0f, 1);
        w.WarpPortal(5190.0f, 4886.0f, 1);

        // Locked Weight Plate chamber on right (Portal B drops block cleanly onto Weight Plate #1, ch=1)
        w.Cliff(5316.0f, 4840.0f, 5334.0f, 5080.0f);
        w.WarpPortal(5368.0f, 4912.0f, 0);
        w.WeightPlate(5368.0f, 5080.0f, 1, 52.0f);
        w.Pearl(5220.0f, 4980.0f);

        // Ch=1 opens Gate #1 -> Checkpoint
        w.Cliff(5410.0f, 4840.0f, 5446.0f, 4968.0f);
        w.SwitchGate(5418.0f, 4968.0f, 5438.0f, 5080.0f, true, 1);
        w.StageCheckpoint(5494.0f, 5080.0f);

        // Section 2: Mid-Air Yin-Yang Chasm triggers Optical Shutter -> Auto-Bounce Mirror -> Receiver #2 (ch=2)
        w.SteadyLaser(5510.0f, 4896.0f, 0.0f);
        w.YinYangBlock(5630.0f, 4868.0f, 5650.0f, 4930.0f, 0); // Blue Shutter: dissolves when you slash Stele #2 to Red!
        w.PrismMirror(5900.0f, 4896.0f, 1);                    // Pre-angled '\': bounces beam straight DOWN into Receiver #2!
        w.LaserReceiver(5900.0f, 5042.0f, 2, true);            // Latches ch=2!

        w.YinYangBlock(5588.0f, 5054.0f, 5658.0f, 5074.0f, 0); // Blue step
        w.YinYangStele(5686.0f, 5020.0f);                       // Slash mid-air -> Red (dissolves Shutter + solidifies next step!)
        w.YinYangBlock(5720.0f, 5028.0f, 5796.0f, 5048.0f, 1); // Red step
        w.DashCrystal(5758.0f, 4972.0f);
        w.Pearl(5758.0f, 4932.0f);
        w.YinYangStele(5832.0f, 5008.0f);                       // Slash mid-air -> Blue!
        w.HiddenBridge(5844.0f, 5080.0f, 5954.0f, 5096.0f, 2);

        // Section 3: Final Blood-Moon Sanctum — Flip to Blue (dissolve Red Wall) -> Parry Orb into Receiver #3 (ch=3) -> Exit!
        w.Cliff(5960.0f, 5080.0f, 6330.0f, 5320.0f);
        w.Cliff(6330.0f, 4740.0f, 6370.0f, 5320.0f);
        w.YinYangStele(6004.0f, 5080.0f);
        w.TalismanSpirit(6076.0f, 4992.0f, 1.60f, 14.0f, 1.0f, 1.6f);
        w.YinYangBlock(6126.0f, 4862.0f, 6146.0f, 4968.0f, 1); // Red Wall blocking Receiver #3 (flip to Blue!)
        w.LaserReceiver(6166.0f, 4920.0f, 3, true);            // Flush in front of cliff wall, latches ch=3!
        w.Pearl(6076.0f, 4928.0f);

        w.Cliff(6182.0f, 4840.0f, 6218.0f, 4968.0f);
        w.SwitchGate(6190.0f, 4968.0f, 6210.0f, 5080.0f, true, 3);
        w.StoneLamp(6234.0f, 5080.0f);
        w.Gate(6268.0f, 5080.0f);
    }

    void BuildEnigmaGrandPuzzleStage(LevelFileData& out) {
        // Stage 36 · 天机 (ENIGMA, Mood 9 Crystal Cavern): Grandmaster 3-Chamber Action-Puzzle Finale
        StageWriter w(out, kInkStages[35], 4896, 5048);
        w.Cliff(4780.0f, 4720.0f, 4820.0f, 5320.0f);
        w.Cliff(4820.0f, 5080.0f, 5040.0f, 5320.0f);
        w.Cliff(4820.0f, 4790.0f, 6680.0f, 4830.0f);
        w.StoneLamp(4850.0f, 5080.0f);

        // Chamber 1: Aerial Yin-Yang + Pogo Saw + Mid-Air Ceiling Laser Mirror (x=5040..5620)
        w.YinYangBlock(5076.0f, 5052.0f, 5146.0f, 5072.0f, 0); // Blue
        w.PogoSaw(5186.0f, 5032.0f);
        w.YinYangStele(5216.0f, 4994.0f);                       // Flip -> Red!
        w.YinYangBlock(5256.0f, 5024.0f, 5328.0f, 5044.0f, 1); // Red
        w.DashCrystal(5368.0f, 4974.0f);
        w.PogoSaw(5416.0f, 5010.0f);
        w.SteadyLaser(5416.0f, 4850.0f, 90.0f);                 // Downward beam through Mirror #1
        w.PrismMirror(5416.0f, 4932.0f, 0);                     // Start '—'; pogo Saw #2 & slash once -> 1 '\' reflects RIGHT!
        w.LaserReceiver(5540.0f, 4932.0f, 1, true);             // Latches ch=1!
        w.Pearl(5292.0f, 4986.0f);
        w.HiddenBridge(5446.0f, 5080.0f, 5556.0f, 5096.0f, 1);

        // Chamber 2: Checkpoint -> Portal-Parry Melt Chain -> Iron Block onto Weight Plate #2 -> Updraft Vent (x=5560..6160)
        w.Cliff(5560.0f, 5080.0f, 6680.0f, 5320.0f);
        w.Cliff(6680.0f, 4720.0f, 6720.0f, 5320.0f);
        w.Cliff(5586.0f, 4830.0f, 5622.0f, 4968.0f);
        w.SwitchGate(5594.0f, 4968.0f, 5614.0f, 5080.0f, true, 1);
        w.StageCheckpoint(5652.0f, 5080.0f);

        w.Cliff(5674.0f, 5008.0f, 5722.0f, 5024.0f);           // Stepping perch aligning natural +X parry through Portal A -> Portal B -> MeltChain!
        w.TalismanSpirit(5762.0f, 4996.0f, 1.85f, 10.0f, 1.0f, 2.6f);
        w.WarpPortal(5804.0f, 4992.0f, 0);                     // Portal A: right of Spirit at parry height so +X parry exits Portal B straight into MeltChain!
        w.Cliff(5834.0f, 4830.0f, 5852.0f, 5080.0f);           // Divider wall sealing Chamber 2 drop bay
        w.WarpPortal(5888.0f, 4912.0f, 0);                     // Portal B aims straight right at Melt Chain!
        w.MeltChain(5958.0f, 4830.0f, 4936.0f, 0);
        w.PushBlock(5943.0f, 4934.0f);                         // Drops cleanly onto Weight Plate #2!
        w.WeightPlate(5958.0f, 5080.0f, 2);
        w.Pearl(5700.0f, 4958.0f);

        // Ch=2 opens Gate #2 & activates Updraft Vent!
        w.Cliff(5996.0f, 4830.0f, 6014.0f, 4968.0f);
        w.SwitchGate(6000.0f, 4968.0f, 6014.0f, 5080.0f, true, 2);
        w.UpdraftVent(6024.0f, 4858.0f, 6098.0f, 5080.0f, 1.22f, 2.0f);

        // Chamber 3: Upper Crystal Gallery — Flip to Red -> Step on Red Slab -> Slash Mirror #2 -> Bounce off Mirror #3 past dissolved Blue Shutter -> Receiver #3 (ch=3) -> Cloud Bridge to Grand Exit!
        w.Cliff(6106.0f, 4944.0f, 6226.0f, 4962.0f);
        w.YinYangStele(6166.0f, 4944.0f);
        w.SteadyLaser(6124.0f, 4880.0f, 0.0f);
        w.YinYangBlock(6236.0f, 4944.0f, 6290.0f, 4964.0f, 1); // Red step (solid when Phase 1; clears x=6306 downward beam!)
        w.PrismMirror(6306.0f, 4880.0f, 0);                     // Start '—'; slash once -> 1 '\' reflects DOWN!
        w.PrismMirror(6306.0f, 5024.0f, 1);                     // Pre-angled '\': bounces DOWN beam RIGHT along y=5024!
        w.YinYangBlock(6396.0f, 4994.0f, 6416.0f, 5054.0f, 0); // Blue Shutter (dissolved in Phase 1!)
        w.LaserReceiver(6476.0f, 5024.0f, 3, true);             // Latches ch=3!
        w.Pearl(6362.0f, 4906.0f);

        // Ch=3 materializes Final Cloud Bridge to Grand Exit Sanctum
        w.HiddenBridge(6350.0f, 4944.0f, 6514.0f, 4960.0f, 3);
        w.Cliff(6522.0f, 4944.0f, 6680.0f, 5080.0f);
        w.StoneLamp(6540.0f, 4944.0f);
        w.Gate(6590.0f, 4944.0f);
    }

    void BuildGravityInvertPuzzleStage(LevelFileData& out) {
        // Stage 37 · 逆穹 (INVERT, Mood 4 Sky Palace): Anti-Gravity Field + Upward-Falling Iron Block onto Ceiling Weight Plate + Dual-Gravity Optics
        StageWriter w(out, kInkStages[36], 4896, 5048);
        w.Cliff(4780.0f, 4740.0f, 4820.0f, 5320.0f);
        w.Cliff(4820.0f, 5080.0f, 5420.0f, 5320.0f);
        w.Cliff(4820.0f, 4810.0f, 6320.0f, 4850.0f); // Continuous Sky Palace ceiling (y2 = 4850)
        w.StoneLamp(4850.0f, 5080.0f);

        // Chamber 1: Slash Iron Block right into Anti-Gravity Field -> it falls UPWARD to ceiling -> walk upside-down on ceiling & push onto Inverted Weight Plate #1 (ch=1)!
        w.PushBlock(5006.0f, 5050.0f);
        w.GravityField(5082.0f, 4850.0f, 5326.0f, 5080.0f, 0);
        w.WeightPlate(5226.0f, 4850.0f, 1, 48.0f, true); // Ceiling-mounted inverted plate!
        w.Pearl(5140.0f, 4960.0f);

        // Ch=1 opens Gate #1 & Cloud Bridge over chasm 5420..5540
        w.Cliff(5356.0f, 4850.0f, 5392.0f, 4968.0f);
        w.SwitchGate(5364.0f, 4968.0f, 5384.0f, 5080.0f, true, 1);
        w.HiddenBridge(5428.0f, 5080.0f, 5534.0f, 5096.0f, 1);

        // Chamber 2: Checkpoint -> Gravity-Flip Spike Crossing + Ceiling Yin-Yang Stele + Inverted Aerial Mirror Optics!
        w.Cliff(5542.0f, 5080.0f, 6320.0f, 5320.0f);
        w.Cliff(6320.0f, 4740.0f, 6360.0f, 5320.0f);
        w.StageCheckpoint(5584.0f, 5080.0f);
        w.Spikes(5640.0f, 5064.0f, 5940.0f, 5080.0f);
        w.GravityField(5648.0f, 4850.0f, 5816.0f, 5080.0f, 0);
        w.YinYangStele(5742.0f, 4894.0f);                      // Ceiling-reachable Stele!
        w.YinYangBlock(5832.0f, 5026.0f, 5916.0f, 5046.0f, 1); // Red safe stepping slab above spikes!
        w.Pearl(5742.0f, 4960.0f);

        // Gravity Field #3 lifts hero to ceiling to slash Mirror #1 (0->1 '\') -> bounces beam DOWN into Receiver #2 (ch=2)
        w.GravityField(5944.0f, 4850.0f, 6080.0f, 5080.0f, 0);
        w.SteadyLaser(5832.0f, 4916.0f, 0.0f);
        w.PrismMirror(6012.0f, 4916.0f, 0);
        w.LaserReceiver(6012.0f, 5062.0f, 2, true);
        w.Pearl(6012.0f, 4990.0f);

        // Ch=2 opens Final Gate #2 -> Exit Gate
        w.Cliff(6118.0f, 4850.0f, 6154.0f, 4968.0f);
        w.SwitchGate(6126.0f, 4968.0f, 6146.0f, 5080.0f, true, 2);
        w.StoneLamp(6182.0f, 5080.0f);
        w.Gate(6226.0f, 5080.0f);
    }

    void BuildRhythmDrumBossStage(LevelFileData& out) {
        // Stage 38 · 鼓魔 (DRUM, Boss #12, 120 BPM Rhythm Arena, Mood 3 Blood-Moon Temple)
        StageWriter w(out, kInkStages[37], 4940, 5048);
        w.Cliff(4820.0f, 4660.0f, 4860.0f, 5300.0f);
        w.Cliff(5600.0f, 4660.0f, 5640.0f, 5300.0f);
        w.Cliff(4860.0f, 5080.0f, 5600.0f, 5300.0f);
        w.StoneLamp(4896.0f, 5080.0f);
        w.StoneLamp(5564.0f, 5080.0f);
        // 4 Beat-Synced Rhythm Platforms (period = 4.0s = exact 8 beats @ 120 BPM, flipping every 4 beats!)
        w.RhythmBlock(4952.0f, 4986.0f, 5044.0f, 5004.0f, 4.0f, 0, 0.0f);
        w.RhythmBlock(5124.0f, 4956.0f, 5216.0f, 4974.0f, 4.0f, 1, 0.0f);
        w.RhythmBlock(5244.0f, 4956.0f, 5336.0f, 4974.0f, 4.0f, 1, 0.0f);
        w.RhythmBlock(5416.0f, 4986.0f, 5508.0f, 5004.0f, 4.0f, 0, 0.0f);
        w.Boss12(5460.0f, 4958.0f, 4860.0f, 5600.0f, 5080.0f);
    }

    void BuildVerticalTideEscapeStage(LevelFileData& out) {
        // Stage 39 · 墨潮 (TIDE, Ori Ginso-Tree Vertical Escape, Mood 2 Storm Night Pagoda)
        StageWriter w(out, kInkStages[38], 4960, 5048);
        // Tall vertical pagoda shaft (x=4860..5320, y=3840..5320)
        w.Cliff(4810.0f, 3840.0f, 4860.0f, 5360.0f);
        w.Cliff(5320.0f, 3840.0f, 5370.0f, 5360.0f);
        w.Cliff(4810.0f, 3800.0f, 5370.0f, 3840.0f);
        w.Cliff(4860.0f, 5080.0f, 5140.0f, 5110.0f); // Start floor
        w.StoneLamp(4886.0f, 5080.0f);

        // Boiling Vertical Cyber-Ink Flood rising steadily from below!
        w.InkTide(4860.0f, 5116.0f, 5320.0f, 5480.0f, false, 52.0f, 4010.0f);

        // Tier 1 (5080 -> 4920): Right Updraft shaft (5150..5320 open!) launches onto Left balcony (4860..5120)
        w.UpdraftVent(5158.0f, 4840.0f, 5254.0f, 5100.0f, 1.28f, 0.0f);
        w.Cliff(4860.0f, 4920.0f, 5120.0f, 4942.0f);

        // Tier 2 (4920 -> 4730): Right Crumble Wall + Pogo Node + Dash Crystal -> Left balcony (4860..5108)
        w.CrumbleWall(5298.0f, 4746.0f, 5320.0f, 4896.0f, 0.55f, 2.5f);
        w.PogoNode(5212.0f, 4820.0f, 2.0f, 0.96f);
        w.DashCrystal(5144.0f, 4764.0f, 1.8f);
        w.Pearl(5212.0f, 4764.0f);
        w.Cliff(4860.0f, 4730.0f, 5108.0f, 4752.0f);

        // Tier 3 (4730 -> 4540): Yin-Yang Stele mid-climb phase switch!
        w.YinYangStele(5064.0f, 4730.0f);
        w.YinYangBlock(5136.0f, 4656.0f, 5232.0f, 4676.0f, 0); // Blue
        w.YinYangStele(5182.0f, 4602.0f);                       // Slash mid-climb -> Red!
        w.YinYangBlock(4976.0f, 4552.0f, 5082.0f, 4572.0f, 1); // Red

        // Tier 4 (4540 -> 4340): Twin Pogo Saws + Dash Crystal -> Right pagoda eaves (5076..5320)
        w.PogoSaw(4940.0f, 4490.0f);
        w.PogoSaw(5044.0f, 4432.0f);
        w.DashCrystal(5022.0f, 4364.0f, 1.8f);
        w.Pearl(4940.0f, 4424.0f);
        w.Cliff(5076.0f, 4340.0f, 5320.0f, 4362.0f);

        // Tier 5 (4340 -> 4140): Left Updraft shaft (4860..4986 open!) launches onto Right balcony (4992..5320)
        w.UpdraftVent(4876.0f, 4076.0f, 4968.0f, 4340.0f, 1.28f, 0.0f);
        w.PogoNode(5046.0f, 4224.0f, 2.0f, 0.96f);
        w.Cliff(4992.0f, 4140.0f, 5320.0f, 4162.0f);

        // Tier 6 Summit (4140 -> 3974): Left Crumble Wall + Pogo Node + Dash Crystal -> Summit Sanctuary & Exit Gate!
        w.CrumbleWall(4860.0f, 3988.0f, 4882.0f, 4132.0f, 0.55f, 2.5f);
        w.PogoNode(4948.0f, 4072.0f, 2.0f, 0.96f);
        w.DashCrystal(4962.0f, 4008.0f, 1.8f);
        w.Pearl(4948.0f, 4020.0f);
        w.Cliff(5004.0f, 3974.0f, 5320.0f, 3996.0f);
        w.StoneLamp(5040.0f, 3974.0f);
        w.Gate(5196.0f, 3974.0f);
    }

    void BuildHorizontalSurgeEscapeStage(LevelFileData& out) {
        // Stage 40 · 狂澜 (SURGE, High-Speed Horizontal Escape, Mood 8 Golden Citadel)
        StageWriter w(out, kInkStages[39], 4920, 5048);
        w.Cliff(4780.0f, 4700.0f, 4820.0f, 5320.0f);
        w.Cliff(4820.0f, 5080.0f, 5240.0f, 5320.0f);
        w.StoneLamp(4862.0f, 5080.0f);

        // Boiling Horizontal Crimson-Gold Ink Surge advancing from left!
        w.InkTide(4540.0f, 4720.0f, 4812.0f, 5240.0f, true, 152.0f, 7180.0f);

        // Segment 1 (5240..5580): Domino Collapse Bridge + Dash Crystal sprint!
        w.DominoBridge(5248.0f, 5080.0f, 6, 40.0f, 4.0f, 0.0f, 0.14f, 0.30f, 3.0f);
        w.DashCrystal(5536.0f, 5026.0f, 1.8f);
        w.Pearl(5388.0f, 5030.0f);

        // Segment 2 (5580..5960): Yin-Yang Stele on-the-run slash dissolves Blue Barrier -> Dash onto Red Slab!
        w.Cliff(5580.0f, 5080.0f, 5776.0f, 5320.0f);
        w.YinYangStele(5660.0f, 5080.0f);
        w.Cliff(5720.0f, 4830.0f, 5752.0f, 4966.0f);
        w.YinYangBlock(5726.0f, 4966.0f, 5746.0f, 5080.0f, 0); // Blue Barrier: slash Stele on the run!
        w.YinYangBlock(5812.0f, 5048.0f, 5928.0f, 5068.0f, 1); // Red stepping slab!

        // Segment 3 (5960..6360): Pogo Saws + Pogo Node + Dash Crystal aerial gauntlet!
        w.PogoSaw(6016.0f, 5042.0f);
        w.PogoNode(6106.0f, 4994.0f, 2.0f, 0.96f);
        w.PogoSaw(6192.0f, 5026.0f);
        w.DashCrystal(6278.0f, 4992.0f, 1.8f);
        w.Pearl(6106.0f, 4944.0f);

        // Segment 4 (6340..7160): Golden Aqueduct -> Warp Portal Surge-Skip -> Upper Domino Bridge!
        w.Cliff(6340.0f, 5080.0f, 6720.0f, 5320.0f);
        w.Spikes(6460.0f, 5064.0f, 6540.0f, 5080.0f);
        w.WarpPortal(6680.0f, 5044.0f, 0);
        w.Cliff(6756.0f, 4960.0f, 6960.0f, 4986.0f);
        w.WarpPortal(6796.0f, 4928.0f, 0);
        w.DominoBridge(6968.0f, 4960.0f, 4, 42.0f, 4.0f, 0.0f, 0.14f, 0.30f, 3.0f);
        w.Pearl(7052.0f, 4910.0f);

        // Finale Sanctuary (7160..7360)
        w.Cliff(7160.0f, 4960.0f, 7360.0f, 5320.0f);
        w.Cliff(7360.0f, 4700.0f, 7400.0f, 5320.0f);
        w.StoneLamp(7196.0f, 4960.0f);
        w.Gate(7266.0f, 4960.0f);
    }

    void BuildGauntletBoxStage(LevelFileData& out) {
        // Stage 41 · 急雨 (SQUALL, Compact Mini Dash-style 15s 3-Tier Vertical Zigzag Box-Garden, Mood 2 Storm Night)
        StageWriter w(out, kInkStages[40], 4912, 5048);
        w.Cliff(4820.0f, 4620.0f, 4860.0f, 5320.0f);
        w.Cliff(5480.0f, 4620.0f, 5520.0f, 5320.0f);
        w.Cliff(4820.0f, 4580.0f, 5520.0f, 4620.0f);
        w.Cliff(4860.0f, 5080.0f, 5480.0f, 5320.0f);
        w.StoneLamp(4886.0f, 5080.0f);

        // Tier 1 (y=5080, Left -> Right): BoostRing burst across storm spikes -> PogoSaw -> Right CrumbleWall climb!
        w.Spikes(5010.0f, 5064.0f, 5330.0f, 5080.0f);
        w.BoostRing(5034.0f, 5026.0f, -12.0f, 460.0f);
        w.PogoSaw(5258.0f, 5022.0f);
        w.DashCrystal(5370.0f, 4994.0f, 1.8f);
        w.CrumbleWall(5458.0f, 4918.0f, 5480.0f, 5032.0f, 0.55f, 2.4f);

        // Tier 2 (y=4936, Right -> Left): Split balcony + BoostRing(-168 deg) sprint -> PogoNode + off-path Pearl!
        w.Cliff(5250.0f, 4936.0f, 5390.0f, 4958.0f);
        w.Pearl(5368.0f, 4888.0f); // Risk-reward off-path Pearl on far right edge!
        w.BoostRing(5226.0f, 4892.0f, 180.0f, 460.0f);
        w.PogoNode(5082.0f, 4886.0f, 2.0f, 0.96f);
        w.DashCrystal(4968.0f, 4848.0f, 1.8f);
        w.CrumbleWall(4860.0f, 4764.0f, 4882.0f, 4896.0f, 0.55f, 2.4f);

        // Tier 3 (y=4792, Left -> Right): BoostRing(-10 deg) -> ResonanceBell pogo flips Yin-Yang Red Bridge -> Exit Gate!
        w.Cliff(4940.0f, 4792.0f, 5048.0f, 4814.0f);
        w.BoostRing(5072.0f, 4748.0f, -10.0f, 460.0f);
        w.PogoSaw(5194.0f, 4762.0f);
        w.ResonanceBell(5278.0f, 4684.0f, 0, 180.0f); // Pogo bell -> flips Yin-Yang to Red (solidifies bridge)!
        w.Pearl(5278.0f, 4656.0f);
        w.YinYangBlock(5312.0f, 4792.0f, 5392.0f, 4812.0f, 1);
        w.Cliff(5396.0f, 4792.0f, 5480.0f, 4814.0f);
        w.Gate(5436.0f, 4792.0f);
    }

    void BuildGaleRunwayStage(LevelFileData& out) {
        // Stage 42 · 御风 (GALE, Celeste-inspired Wide-Span High-Momentum BoostRing & ResonanceBell Gauntlet, Mood 7 Aurora Snow Peak)
        StageWriter w(out, kInkStages[41], 4910, 5048);
        w.Cliff(4780.0f, 4600.0f, 4820.0f, 5360.0f);
        w.Cliff(4820.0f, 5080.0f, 5060.0f, 5360.0f);
        w.StoneLamp(4862.0f, 5080.0f);

        // Leg 1 (5060..5560): Wide Aurora Chasm via chained horizontal/angled BoostRings + PogoSaw
        w.BoostRing(5120.0f, 5022.0f, -15.0f, 500.0f);
        w.BoostRing(5296.0f, 4976.0f, 0.0f, 500.0f);
        w.Pearl(5296.0f, 4924.0f);
        w.PogoSaw(5454.0f, 5024.0f);
        w.Cliff(5520.0f, 5080.0f, 5700.0f, 5360.0f);
        w.StageCheckpoint(5608.0f, 5080.0f);

        // Leg 2 (5700..6300): ResonanceBell aerial phase-switch + Moving PogoSaw rail + BoostRing!
        w.ResonanceBell(5780.0f, 4968.0f, 0, 200.0f); // Slash/pogo -> flips Blue -> Red (solidifies Red Bridge!)
        w.YinYangBlock(5854.0f, 5032.0f, 5952.0f, 5052.0f, 1);
        w.BoostRing(5996.0f, 4988.0f, -20.0f, 500.0f);
        w.PogoSaw(6110.0f, 5002.0f, 78.0f, 1.35f, 0.15f);
        w.Pearl(6144.0f, 4920.0f);
        w.DashCrystal(6234.0f, 4980.0f, 1.8f);
        w.Cliff(6286.0f, 5080.0f, 6460.0f, 5360.0f);
        w.StageCheckpoint(6368.0f, 5080.0f);

        // Leg 3 (6460..7040): Grand Aerial Finale — Ascending BoostRing -> Gale Dash Ring -> Bell Pogo -> Summit Gate!
        w.BoostRing(6528.0f, 5026.0f, -38.0f, 510.0f);
        w.BoostRing(6668.0f, 4932.0f, 0.0f, 520.0f);
        w.ResonanceBell(6826.0f, 4908.0f, 0, 200.0f);
        w.Pearl(6826.0f, 4872.0f);
        w.PogoNode(6932.0f, 4994.0f, 2.0f, 0.96f);
        w.Cliff(6996.0f, 5040.0f, 7220.0f, 5360.0f);
        w.Cliff(7220.0f, 4600.0f, 7260.0f, 5360.0f);
        w.StoneLamp(7044.0f, 5040.0f);
        w.Gate(7128.0f, 5040.0f);
    }

    void BuildSplitPrismPuzzleStage(LevelFileData& out) {
        // Stage 43 · 双镜 (SPLIT, Portal 2 / Animal Well Emergent SplitPrism + ResonanceBell + Parry-Split Puzzle, Mood 8 Golden Citadel)
        StageWriter w(out, kInkStages[42], 4896, 5048);
        w.Cliff(4780.0f, 4720.0f, 4820.0f, 5320.0f);
        w.Cliff(4820.0f, 5080.0f, 5236.0f, 5320.0f);
        w.Cliff(4820.0f, 4790.0f, 6560.0f, 4830.0f);
        w.StoneLamp(4850.0f, 5080.0f);

        // Chamber 1 (4820..5420): Rotate SplitPrism #1 (starts mode=3 Right+Down -> 1 slash -> mode=0 Up+Down!)
        // Splits ONE SteadyLaser simultaneously into Upper Receiver #1 (ch=1 -> Bridge) AND Lower Receiver #2 (ch=2 -> Gate)!
        w.SteadyLaser(4960.0f, 4956.0f, 0.0f);
        w.SplitPrism(5124.0f, 4956.0f, 3);              // Slash once -> mode=0 (Up+Down) lights BOTH receivers!
        w.LaserReceiver(5124.0f, 4852.0f, 1, true);     // Upper receiver -> ch=1 (Cloud Bridge)
        w.LaserReceiver(5124.0f, 5060.0f, 2, true);     // Lower receiver -> ch=2 (Chamber Gate)
        w.Pearl(5124.0f, 4904.0f);
        w.HiddenBridge(5244.0f, 5080.0f, 5348.0f, 5096.0f, 1);

        // Chamber 2 (5356..5960): Checkpoint -> Parry Spirit Blue Orb into SplitPrism #2 (mode=2 Right+Up)!
        // Upper golden orb melts MeltChain -> drops Iron Seal Block onto WeightPlate (ch=3 -> Gate #2)!
        // Right golden orb hits Receiver #3 (ch=4 -> Cloud Bridge #2)!
        w.Cliff(5356.0f, 5080.0f, 5940.0f, 5320.0f);
        w.Cliff(5368.0f, 4830.0f, 5402.0f, 4968.0f);
        w.SwitchGate(5375.0f, 4968.0f, 5395.0f, 5080.0f, true, 2);
        w.StageCheckpoint(5446.0f, 5080.0f);

        w.TalismanSpirit(5546.0f, 5000.0f, 1.80f, 14.0f, 1.2f, 2.4f);
        w.SplitPrism(5694.0f, 5000.0f, 2);              // Mode=2 (Right+Up): splits parried golden orb UP (clearing PushBlock) & RIGHT!
        w.MeltChain(5694.0f, 4830.0f, 4916.0f, 0);
        w.PushBlock(5657.0f, 4914.0f);                  // Drops onto WeightPlate (ch=3)
        w.WeightPlate(5672.0f, 5080.0f, 3, 44.0f);
        w.LaserReceiver(5824.0f, 5000.0f, 4, true);     // Hit by right-split golden orb -> ch=4!
        w.Pearl(5756.0f, 4960.0f);

        w.Cliff(5868.0f, 4830.0f, 5902.0f, 4968.0f);
        w.SwitchGate(5875.0f, 4968.0f, 5895.0f, 5080.0f, true, 3);
        w.HiddenBridge(5946.0f, 5080.0f, 6034.0f, 5096.0f, 4);

        // Chamber 3 (6040..6560): ResonanceBell flips Yin-Yang Blue Shutter -> Optical Beam hits SplitPrism #3 -> Dual Receivers (ch=5 & 6) -> Exit!
        w.Cliff(6040.0f, 5080.0f, 6560.0f, 5320.0f);
        w.Cliff(6560.0f, 4720.0f, 6600.0f, 5320.0f);
        w.ResonanceBell(6106.0f, 4986.0f, 0, 190.0f);   // Slash bell -> flips Yin-Yang Blue -> Red (dissolves Blue Shutter!)
        w.SteadyLaser(6058.0f, 4896.0f, 0.0f);
        w.YinYangBlock(6158.0f, 4866.0f, 6178.0f, 4928.0f, 0); // Blue Shutter: dissolves when Bell rings!
        w.SplitPrism(6268.0f, 4896.0f, 3);              // Mode=3 (Right+Down) -> energizes Receiver #4 & #5!
        w.LaserReceiver(6268.0f, 5060.0f, 5, true);     // ch=5 -> Final Gate
        w.LaserReceiver(6370.0f, 4896.0f, 6, true);     // ch=6 -> Bonus Pearl bridge
        w.HiddenBridge(6286.0f, 4984.0f, 6352.0f, 5000.0f, 6);
        w.Pearl(6318.0f, 4866.0f);

        w.Cliff(6392.0f, 4830.0f, 6426.0f, 4968.0f);
        w.SwitchGate(6399.0f, 4968.0f, 6419.0f, 5080.0f, true, 5);
        w.StoneLamp(6452.0f, 5080.0f);
        w.Gate(6496.0f, 5080.0f);
    }

    void BuildMirrorSaintBossStage(LevelFileData& out) {
        // Stage 44 · 镜剑 (MIRROR, Boss #13 · Mirror-Blade Saint, 11 HP, Sky Palace Sanctum with 2 Interactive Resonance Bells!)
        StageWriter w(out, kInkStages[43], 4940, 5048);
        w.Cliff(4820.0f, 4660.0f, 4860.0f, 5300.0f);
        w.Cliff(5600.0f, 4660.0f, 5640.0f, 5300.0f);
        w.Cliff(4860.0f, 5080.0f, 5600.0f, 5300.0f);
        w.StoneLamp(4896.0f, 5080.0f);
        w.StoneLamp(5564.0f, 5080.0f);
        // 2 Elevated Sky-Palace Perches beneath 2 Resonance Bells (ring either bell to shatter Boss's ResonantBarrier!)
        w.Cliff(4936.0f, 4988.0f, 5050.0f, 5006.0f);
        w.Cliff(5410.0f, 4988.0f, 5524.0f, 5006.0f);
        w.ResonanceBell(4993.0f, 4908.0f, 0, 210.0f);
        w.ResonanceBell(5467.0f, 4908.0f, 0, 210.0f);
        w.Boss13(5230.0f, 4946.0f, 4860.0f, 5600.0f, 5080.0f);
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
        case 10: BuildPogoGauntletStage(out); return true;
        case 11: BuildUpdraftClimbStage(out); return true;
        case 12: BuildDominoSprintStage(out); return true;
        case 13: BuildSkyPalaceStage(out); return true;
        case 14: BuildSakuraGaleStage(out); return true;
        case 15: BuildJadeGauntletStage(out); return true;
        case 16: BuildAuroraSummitStage(out); return true;
        case 17: BuildPathOfTrialsStage(out); return true;
        case 18: BuildCrystalSpireStage(out); return true;
        case 19: BuildFanMasterStage(out); return true;
        case 20: BuildInkWeaverStage(out); return true;
        case 21: BuildAstralShogunStage(out); return true;
        case 22: BuildDiceFiendStage(out); return true;
        case 23: BuildIronDrakeStage(out); return true;
        case 24: BuildOperaMasterStage(out); return true;
        case 25: BuildBloomLotusStage(out); return true;
        case 26: BuildAbyssalGalleonStage(out); return true;
        case 27: BuildConcertTwinsStage(out); return true;
        case 28: BuildPrismPuzzleStage(out); return true;
        case 29: BuildBlockPuzzleStage(out); return true;
        case 30: BuildYinYangPuzzleStage(out); return true;
        case 31: BuildGrandVaultPuzzleStage(out); return true;
        case 32: BuildDualPhasePuzzleStage(out); return true;
        case 33: BuildRefractPogoPuzzleStage(out); return true;
        case 34: BuildParadoxPhasePuzzleStage(out); return true;
        case 35: BuildEnigmaGrandPuzzleStage(out); return true;
        case 36: BuildGravityInvertPuzzleStage(out); return true;
        case 37: BuildRhythmDrumBossStage(out); return true;
        case 38: BuildVerticalTideEscapeStage(out); return true;
        case 39: BuildHorizontalSurgeEscapeStage(out); return true;
        case 40: BuildGauntletBoxStage(out); return true;
        case 41: BuildGaleRunwayStage(out); return true;
        case 42: BuildSplitPrismPuzzleStage(out); return true;
        case 43: BuildMirrorSaintBossStage(out); return true;
        case 44: InkStagesParkourEx::BuildStage45Bamboo(out); return true;
        case 45: InkStagesParkourEx::BuildStage46Forge(out); return true;
        case 46: InkStagesPuzzleEx::BuildStage47Shrine(out); return true;
        case 47: InkStagesPuzzleEx::BuildStage48Astral(out); return true;
        default: return false;
    }
}
