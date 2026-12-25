#pragma once
#include "engine/LevelData.h"
#include <cmath>
#include <cstdint>

namespace InkTid {
    // Existing Cyber-Ink entities (901..913)
    constexpr int kOni             = 901;
    constexpr int kTalismanSpirit  = 902;
    constexpr int kSpringPad       = 903;
    constexpr int kBoss1           = 904;
    constexpr int kSwitchPad       = 905;
    constexpr int kSwitchGate      = 906;
    constexpr int kPulseLaser      = 907;
    constexpr int kElevator        = 908;
    constexpr int kPurgeWall       = 909;
    constexpr int kBoss2           = 910;
    constexpr int kWarpPortal      = 911;
    constexpr int kMissileTurret   = 912;
    constexpr int kFlameVent       = 913;

    // Precision Parkour Suite (914..920) — strictly isolated from Classic tid < 900
    constexpr int kPogoSaw         = 914;
    constexpr int kArmoredPogoDrone= 915;
    constexpr int kPogoNode        = 916;
    constexpr int kCrumbleWall     = 917;
    constexpr int kUpdraftVent     = 918;
    constexpr int kSlashLever      = 919;
    constexpr int kDominoTile      = 920;
    constexpr int kCheckpoint      = 921;
    constexpr int kRetractSpikes   = 922;
    constexpr int kDashCrystal     = 923;
    constexpr int kRhythmBlock     = 924;
    constexpr int kBumperOrb       = 925;
    constexpr int kParryTarget     = 926;
    constexpr int kFlipPlatform    = 927;
    constexpr int kBoss3           = 928;
    constexpr int kBoss4           = 929;
    constexpr int kBoss5           = 930;
    constexpr int kBoss6           = 931;
    constexpr int kBoss7           = 932;
    constexpr int kBoss8           = 933;
    constexpr int kBoss9           = 934;
    constexpr int kBoss10          = 935;
    constexpr int kBoss11          = 936;

    // Modular Puzzle Suite (937..944) — strictly isolated from Classic tid < 900
    constexpr int kPrismMirror     = 937;
    constexpr int kLaserReceiver   = 938;
    constexpr int kPushBlock       = 939;
    constexpr int kWeightPlate     = 940;
    constexpr int kYinYangStele    = 941;
    constexpr int kMeltChain       = 942;
    constexpr int kYinYangBlock    = 943;
    constexpr int kHiddenBridge    = 944;

    // Gravity, Rhythm Boss & Escape Flood Suite (945..947)
    constexpr int kGravityField    = 945;
    constexpr int kBoss12          = 946;
    constexpr int kInkTide         = 947;

    // Momentum, Optical-Split, Resonance & Mirror Saint Suite (948..951)
    constexpr int kBoostRing       = 948;
    constexpr int kSplitPrism      = 949;
    constexpr int kResonanceBell   = 950;
    constexpr int kBoss13          = 951;
}

enum class InkMechCategory {
    Parkour = 0,
    Hazard,
    Gadget,
    Puzzle,
    Enemy,
    Boss
};

struct InkMechSpec {
    int tid;
    InkMechCategory category;
    const char* nameEn;
    const char* nameZh;
    float defaultW;
    float defaultH;
    bool resizable;
    int defaultPassable;
    int defaultLayer;
    bool supportsTrack;
    const char* param1LabelEn;
    const char* param1LabelZh;
    float defaultParam1;
    const char* param2LabelEn;
    const char* param2LabelZh;
    float defaultParam2;
    const char* orbitPhaseLabelEn;
    const char* orbitPhaseLabelZh;
    float defaultOrbitPhase;
};

namespace InkMechCatalog {
    constexpr InkMechSpec kSpecs[51] = {
        { InkTid::kOni, InkMechCategory::Enemy,
          "Ink Oni", "巡山墨鬼", 22.0f, 28.0f, false, 1, 8, false,
          "Patrol Speed", "巡逻速度", 72.0f, "Patrol Range", "巡逻范围", 70.0f, "", "", 0.0f },
        { InkTid::kTalismanSpirit, InkMechCategory::Enemy,
          "Talisman Spirit", "朱砂符妖", 28.0f, 28.0f, false, 1, 8, true,
          "Fire Interval", "发射间隔", 2.35f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kSpringPad, InkMechCategory::Parkour,
          "Wind-Spring Pad", "弹风竹台", 36.0f, 14.0f, true, 1, 7, false,
          "", "", 0.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kBoss1, InkMechCategory::Boss,
          "Blade", "剑魔", 38.0f, 46.0f, false, 1, 8, false,
          "Arena Left X", "场地左界", 4930.0f, "Arena Right X", "场地右界", 5510.0f, "", "", 0.0f },
        { InkTid::kSwitchPad, InkMechCategory::Gadget,
          "Pressure Switch", "压力开关", 30.0f, 12.0f, true, 0, 6, false,
          "", "", 0.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kSwitchGate, InkMechCategory::Gadget,
          "Switch Gate", "开关闸门", 20.0f, 100.0f, true, 0, 6, false,
          "Start Mode (1/-1)", "初始开关", 1.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kPulseLaser, InkMechCategory::Hazard,
          "Pulse Laser", "脉冲激光", 28.0f, 28.0f, false, 1, 8, false,
          "Angle Deg", "角度(度)", 90.0f, "Period (s)", "周期(秒)", 2.6f, "Phase (0..1)", "相位", 0.0f },
        { InkTid::kElevator, InkMechCategory::Parkour,
          "Rising Elevator", "触发电梯", 120.0f, 18.0f, true, 0, 6, false,
          "Rise Speed", "上升速度", 46.0f, "Stop Y", "停止高度Y", 4340.0f, "", "", 0.0f },
        { InkTid::kPurgeWall, InkMechCategory::Hazard,
          "Purge Laser Wall", "净化光墙", 36.0f, 680.0f, true, 1, 9, false,
          "Advance Speed", "推进速度", 76.0f, "Stop X", "停止X", 6940.0f, "", "", 0.0f },
        { InkTid::kBoss2, InkMechCategory::Boss,
          "Archon", "墨傀", 64.0f, 64.0f, false, 1, 8, false,
          "Arena Left X", "场地左界", 4930.0f, "Arena Right X", "场地右界", 5530.0f, "Floor Y", "地面Y", 5080.0f },
        { InkTid::kWarpPortal, InkMechCategory::Gadget,
          "Warp Portal", "配对传送门", 44.0f, 44.0f, false, 1, 7, false,
          "Pair ID (0..3)", "配对编号", 0.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kMissileTurret, InkMechCategory::Hazard,
          "Missile Turret", "导弹炮台", 32.0f, 32.0f, false, 1, 8, false,
          "Fire Interval", "发射间隔", 2.4f, "Init Delay", "初始延迟", 0.7f, "", "", 0.0f },
        { InkTid::kFlameVent, InkMechCategory::Hazard,
          "Flame Vent", "周期喷火口", 30.0f, 58.0f, true, 1, 7, false,
          "Period (s)", "周期(秒)", 2.4f, "", "", 0.0f, "Phase (0..1)", "相位", 0.0f },

        // New Precision Parkour Suite (914..920)
        { InkTid::kPogoSaw, InkMechCategory::Parkour,
          "Pogo Saw", "可下劈金属锯", 36.0f, 36.0f, false, 1, 8, true,
          "Spin Deg/s", "转速(度/秒)", 220.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kArmoredPogoDrone, InkMechCategory::Parkour,
          "Armored Pogo Drone", "重甲垫脚体", 52.0f, 22.0f, false, 1, 8, true,
          "Bounce Mul", "弹跳倍率", 1.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kPogoNode, InkMechCategory::Parkour,
          "Pogo Node", "脆裂下劈节点", 26.0f, 26.0f, false, 1, 8, false,
          "Respawn (s)", "重生时间", 2.5f, "Bounce Mul", "弹跳倍率", 0.94f, "", "", 0.0f },
        { InkTid::kCrumbleWall, InkMechCategory::Parkour,
          "Crumble Wall", "剥落脆墙", 22.0f, 110.0f, true, 0, 6, false,
          "Crumble (s)", "崩解时间", 0.55f, "Respawn (s)", "重生时间", 3.0f, "", "", 0.0f },
        { InkTid::kUpdraftVent, InkMechCategory::Parkour,
          "Updraft Vent", "上升气流", 64.0f, 190.0f, true, 1, 4, false,
          "Strength", "风力倍率", 1.0f, "Switch Mode", "开关联动", 0.0f, "", "", 0.0f },
        { InkTid::kSlashLever, InkMechCategory::Gadget,
          "Slash Lever", "挥斩拉杆", 28.0f, 28.0f, false, 1, 7, false,
          "Toggle (0/1)", "切换模式", 0.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kDominoTile, InkMechCategory::Parkour,
          "Domino Tile", "连锁塌陷板", 40.0f, 16.0f, true, 0, 6, false,
          "Chain Delay", "传染延迟", 0.15f, "Collapse (s)", "塌陷时间", 0.26f, "Respawn (s)", "重生时间", 3.2f },
        { InkTid::kCheckpoint, InkMechCategory::Gadget,
          "Stage Checkpoint", "关卡检查点", 26.0f, 44.0f, false, 1, 7, false,
          "", "", 0.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kRetractSpikes, InkMechCategory::Hazard,
          "Retracting Spikes", "周期伸缩刺", 48.0f, 16.0f, true, 1, 7, false,
          "Period (s)", "周期(秒)", 2.2f, "", "", 0.0f, "Phase (0..1)", "相位", 0.0f },
        { InkTid::kDashCrystal, InkMechCategory::Parkour,
          "Dash Crystal", "凌空回气晶", 24.0f, 24.0f, false, 1, 8, false,
          "Respawn (s)", "重生时间", 2.2f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kRhythmBlock, InkMechCategory::Parkour,
          "Rhythm Block", "节拍虚实块", 56.0f, 22.0f, true, 0, 6, false,
          "Period (s)", "周期(秒)", 2.6f, "Group (0/1)", "分组(0/1)", 0.0f, "Phase (0..1)", "相位", 0.0f },
        { InkTid::kBumperOrb, InkMechCategory::Parkour,
          "Kinetic Bumper", "强力弹射核", 34.0f, 34.0f, false, 1, 8, true,
          "Launch Spd", "弹射速度", 420.0f, "Up Boost", "向上补正", 90.0f, "", "", 0.0f },
        { InkTid::kParryTarget, InkMechCategory::Gadget,
          "Parry Seal Target", "弹反符印靶", 32.0f, 32.0f, false, 1, 8, false,
          "Toggle (0/1)", "切换模式", 0.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kFlipPlatform, InkMechCategory::Parkour,
          "Crystal Flip-Slab", "晶刺翻板", 72.0f, 18.0f, true, 0, 6, false,
          "Period (0=Step)", "周期(0=踩翻)", 0.0f, "Hold (s)", "停留时间", 0.58f, "Phase (0..1)", "相位", 0.0f },
        { InkTid::kBoss3, InkMechCategory::Boss,
          "Fan", "扇客", 40.0f, 46.0f, false, 1, 8, false,
          "Arena Left X", "场地左界", 4910.0f, "Arena Right X", "场地右界", 5530.0f, "", "", 0.0f },
        { InkTid::kBoss4, InkMechCategory::Boss,
          "Weaver", "蛛姬", 40.0f, 48.0f, false, 1, 8, false,
          "Arena Left X", "场地左界", 4900.0f, "Arena Right X", "场地右界", 5560.0f, "Floor Y", "地面Y", 5080.0f },
        { InkTid::kBoss5, InkMechCategory::Boss,
          "Shogun", "天尊", 44.0f, 52.0f, false, 1, 8, false,
          "Arena Left X", "场地左界", 4880.0f, "Arena Right X", "场地右界", 5580.0f, "", "", 0.0f },
        { InkTid::kBoss6, InkMechCategory::Boss,
          "Dice", "骰魔", 48.0f, 54.0f, false, 1, 8, false,
          "Arena Left X", "场地左界", 4880.0f, "Arena Right X", "场地右界", 5580.0f, "Floor Y", "地面Y", 5080.0f },
        { InkTid::kBoss7, InkMechCategory::Boss,
          "Drake", "龙辇", 84.0f, 56.0f, false, 1, 8, false,
          "Arena Left X", "场地左界", 4860.0f, "Arena Right X", "场地右界", 5600.0f, "", "", 0.0f },
        { InkTid::kBoss8, InkMechCategory::Boss,
          "Opera", "傀师", 46.0f, 54.0f, false, 1, 8, false,
          "Arena Left X", "场地左界", 4860.0f, "Arena Right X", "场地右界", 5600.0f, "Floor Y", "地面Y", 5080.0f },
        { InkTid::kBoss9, InkMechCategory::Boss,
          "Lotus", "毒莲", 76.0f, 118.0f, false, 1, 8, false,
          "Arena Left X", "场地左界", 4860.0f, "Arena Right X", "场地右界", 5600.0f, "", "", 0.0f },
        { InkTid::kBoss10, InkMechCategory::Boss,
          "Galleon", "妖舰", 96.0f, 112.0f, false, 1, 8, false,
          "Arena Left X", "场地左界", 4860.0f, "Arena Right X", "场地右界", 5600.0f, "", "", 0.0f },
        { InkTid::kBoss11, InkMechCategory::Boss,
          "Twins", "双煞", 44.0f, 48.0f, false, 1, 8, false,
          "Arena Left X", "场地左界", 4860.0f, "Arena Right X", "场地右界", 5600.0f, "", "", 0.0f },

        // Modular Puzzle Suite (937..944)
        { InkTid::kPrismMirror, InkMechCategory::Puzzle,
          "Prism Mirror", "折射晶镜", 32.0f, 32.0f, false, 1, 8, false,
          "Angle Idx (0..3)", "镜角(0..3)", 1.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kLaserReceiver, InkMechCategory::Puzzle,
          "Laser Receiver", "受光感应靶", 30.0f, 30.0f, false, 1, 8, false,
          "Channel (1..8)", "通道(1..8)", 1.0f, "Latch (0/1)", "锁存(0/1)", 0.0f, "", "", 0.0f },
        { InkTid::kPushBlock, InkMechCategory::Puzzle,
          "Iron Seal Block", "玄铁印块", 30.0f, 30.0f, false, 0, 7, false,
          "", "", 0.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kWeightPlate, InkMechCategory::Puzzle,
          "Weight Plate", "持续压板", 38.0f, 10.0f, true, 0, 6, false,
          "Channel (1..8)", "通道(1..8)", 1.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kYinYangStele, InkMechCategory::Puzzle,
          "Yin-Yang Stele", "阴阳碑", 26.0f, 44.0f, false, 1, 7, false,
          "", "", 0.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kMeltChain, InkMechCategory::Puzzle,
          "Melt Chain", "传火锁链", 14.0f, 42.0f, true, 1, 7, false,
          "Channel (0..8)", "通道(0..8)", 0.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kYinYangBlock, InkMechCategory::Puzzle,
          "Yin-Yang Block", "阴阳虚实砖", 48.0f, 22.0f, true, 0, 6, false,
          "Phase (0B/1R)", "相位(0蓝/1红)", 0.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kHiddenBridge, InkMechCategory::Puzzle,
          "Cloud Bridge", "显影云阶", 72.0f, 16.0f, true, 1, 6, false,
          "Channel (1..8)", "通道(1..8)", 1.0f, "Invert (0/1)", "反向(0/1)", 0.0f, "", "", 0.0f },

        // Gravity, Rhythm Boss & Escape Flood Suite (945..947)
        { InkTid::kGravityField, InkMechCategory::Puzzle,
          "Anti-Grav Field", "逆穹力场", 120.0f, 150.0f, true, 1, 4, false,
          "Channel (0=On)", "通道(0常开)", 0.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kBoss12, InkMechCategory::Boss,
          "Drum", "鼓魔", 54.0f, 58.0f, false, 1, 8, false,
          "Arena Left X", "场地左界", 4860.0f, "Arena Right X", "场地右界", 5600.0f, "Floor Y", "地面Y", 5080.0f },
        { InkTid::kInkTide, InkMechCategory::Hazard,
          "Ink Tide Flood", "沸腾墨潮", 420.0f, 96.0f, true, 1, 9, false,
          "Dir (0Up/1Right)", "方向(0升/1右)", 0.0f, "Speed (px/s)", "推进速度", 72.0f, "Stop Coord", "停止坐标", 4200.0f },

        // Momentum, Optical-Split, Resonance & Mirror Saint Suite (948..951)
        { InkTid::kBoostRing, InkMechCategory::Parkour,
          "Gale Boost Ring", "御风加速环", 38.0f, 38.0f, false, 1, 8, true,
          "Angle Deg", "角度(度)", 0.0f, "Speed (px/s)", "弹射速度", 460.0f, "", "", 0.0f },
        { InkTid::kSplitPrism, InkMechCategory::Puzzle,
          "Split Prism", "分光折棱镜", 34.0f, 34.0f, false, 1, 8, false,
          "Pair (0UD/1LR/2RU/3RD)", "分光模式(0..3)", 0.0f, "", "", 0.0f, "", "", 0.0f },
        { InkTid::kResonanceBell, InkMechCategory::Puzzle,
          "Resonance Bell", "共鸣青铜钟", 34.0f, 38.0f, false, 1, 8, false,
          "Channel (0..8)", "联动通道", 0.0f, "Radius (px)", "波纹半径", 185.0f, "", "", 0.0f },
        { InkTid::kBoss13, InkMechCategory::Boss,
          "Mirror", "镜剑", 48.0f, 56.0f, false, 1, 8, false,
          "Arena Left X", "场地左界", 4860.0f, "Arena Right X", "场地右界", 5600.0f, "Floor Y", "地面Y", 5080.0f }
    };

    inline constexpr const InkMechSpec* AllSpecs() { return kSpecs; }
    inline constexpr int SpecCount() { return (int)(sizeof(kSpecs) / sizeof(kSpecs[0])); }

    inline const InkMechSpec* FindSpec(int tid) {
        for (int i = 0; i < SpecCount(); ++i) {
            if (kSpecs[i].tid == tid) return &kSpecs[i];
        }
        return nullptr;
    }

    inline constexpr bool IsInkMechTid(int tid) {
        return tid >= InkTid::kOni && tid <= InkTid::kBoss13;
    }

    inline constexpr bool IsInkEngineMechTid(int tid) {
        return tid >= InkTid::kSwitchPad && tid <= InkTid::kBoss13;
    }

    inline constexpr bool IsDynamicSolidTid(int tid) {
        return tid == InkTid::kSwitchPad ||
               tid == InkTid::kSwitchGate ||
               tid == InkTid::kElevator ||
               tid == InkTid::kCrumbleWall ||
               tid == InkTid::kDominoTile ||
               tid == InkTid::kRhythmBlock ||
               tid == InkTid::kFlipPlatform ||
               tid == InkTid::kPushBlock ||
               tid == InkTid::kWeightPlate ||
               tid == InkTid::kYinYangBlock ||
               tid == InkTid::kHiddenBridge;
    }

    inline constexpr bool IsRespawningInkTid(int tid) {
        return tid == InkTid::kPogoNode ||
               tid == InkTid::kCrumbleWall ||
               tid == InkTid::kDominoTile ||
               tid == InkTid::kDashCrystal;
    }

    inline RawGameRectData MakeRawRect(int tid, int uid, float x1, float y1,
                                       float w = -1.0f, float h = -1.0f,
                                       float param1 = 0.0f, float param2 = 0.0f,
                                       float orbitPhase = 0.0f,
                                       bool useDefaultParams = true) {
        const InkMechSpec* spec = FindSpec(tid);
        RawGameRectData r{};
        r.magic = 2096;
        r.typeId = tid;
        r.uid = uid;
        r.layer = spec ? spec->defaultLayer : 6;
        const float rw = (w > 0.0f) ? w : (spec ? spec->defaultW : 32.0f);
        const float rh = (h > 0.0f) ? h : (spec ? spec->defaultH : 32.0f);
        r.x1 = x1;
        r.y1 = y1;
        r.x2 = x1 + rw;
        r.y2 = y1 + rh;
        r.isPassable = spec ? spec->defaultPassable : 1;
        r.scale = 1.0f;
        r.moveDirX = 1;
        r.moveDirY = 1;
        r.param1 = (useDefaultParams && spec) ? spec->defaultParam1 : param1;
        r.param2 = (useDefaultParams && spec) ? spec->defaultParam2 : param2;
        r.orbitPhase = (useDefaultParams && spec) ? spec->defaultOrbitPhase : orbitPhase;
        r.colorR = r.colorG = r.colorB = r.colorA = 255;
        return r;
    }
}
