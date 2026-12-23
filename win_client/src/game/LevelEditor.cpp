#include "game/LevelEditor.h"
#include "engine/Loc.h"
#include "engine/UiTheme.h"
#include "engine/TypeMap.h"
#include "engine/ThemeCatalog.h"
#include "platform/win_platform.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <unordered_set>

namespace {
    constexpr float kDefaultEditorZoom = 0.70f;
    constexpr float kMinEditorZoom = 0.28f;
    constexpr float kMaxEditorZoom = 1.75f;
    constexpr float kRadToDeg = 57.2957795f;
    constexpr float kDegToRad = 0.0174532925f;
    constexpr size_t kMaxUndo = 64;

    constexpr int kThemeCount = ThemeCatalog::kThemeCount;
    constexpr int kFooterSkinModeOff = 524;
    constexpr int kFooterThemeMagicOff = 528;
    constexpr int kFooterWorldLevelOff = 532;
    constexpr int kFooterThemeIdxOff = 536;
    constexpr int kFooterThemeMagic = 0x4D445448; // 'MDTH'

    constexpr float kTopBtnW[11] = { 36.0f, 42.0f, 42.0f, 62.0f, 38.0f, 36.0f, 36.0f, 32.0f, 48.0f, 36.0f, 40.0f };
    float TopBtnGapAfter(int idx) { return (idx == 0 || idx == 6 || idx == 9) ? 4.0f : 2.0f; }
    constexpr float kInspW = 164.0f;
    constexpr float kInspH = 236.0f;
    constexpr float kBatchInspH = 166.0f;

    using ThemeCatalog::GetThemeDisplayLabel;
    using ThemeCatalog::GetBgTabIndices;
    using ThemeCatalog::kBgCatalog;
    using ThemeCatalog::kBgTabEn;
    using ThemeCatalog::kBgTabZh;
    using ThemeCatalog::kBgTabNameEn;
    using ThemeCatalog::kBgTabNameZh;
    using ThemeCatalog::kThemes;

    int ThemeIndexForLevelId(int levelId) {
        return ThemeCatalog::GetThemeIndexForLevelId(levelId);
    }

    struct TemplatePackDef {
        const char* shortEn;
        const char* shortZh;
        const char* fullEn;
        const char* fullZh;
        bool hasHardcore;
        int casualCount;
        int casualIds[18];
        int hardcoreCount;
        int hardcoreIds[18];
    };

    constexpr TemplatePackDef kTemplatePacks[11] = {
        { "TUTORIAL", "教学营",     "TUTORIAL - BOOT CAMP",      "教学营 · 基础训练",   false,
          7,  {41,42,43,44,45,46,47}, 0, {} },
        { "WORLD 1",  "世界1·涂鸦",  "WORLD 1 - DOODLE LAND",     "世界 1 · 涂鸦大陆",   true,
          18, {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18},
          18, {21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38} },
        { "WORLD 2",  "世界2·工业",  "WORLD 2 - INDUSTRIAL ZONE", "世界 2 · 工业区",     true,
          18, {51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68},
          18, {71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86,87,88} },
        { "WORLD 3",  "世界3·粘土",  "WORLD 3 - CLAY TOWN",       "世界 3 · 粘土小镇",   true,
          18, {101,102,103,104,105,106,107,108,109,110,111,112,113,114,115,116,117,118},
          18, {121,122,123,124,125,126,127,128,129,130,131,132,133,134,135,136,137,138} },
        { "EXTRA",    "隐藏关卡",    "EXTRA - SECRET LEVELS",     "隐藏包 · 特殊关卡",   false,
          11, {0,19,20,39,40,89,96,97,98,99,149}, 0, {} },
        { "BONUS 1",  "奖励1·复古",  "BONUS 1 - RETRO CITY",      "奖励世界 1 · 复古城", false,
          9,  {151,152,153,154,155,156,157,158,159}, 0, {} },
        { "BONUS 2",  "奖励2·掌机",  "BONUS 2 - MINI BOY",        "奖励世界 2 · 掌机",   false,
          9,  {161,162,163,164,165,166,167,168,169}, 0, {} },
        { "BONUS 3",  "奖励3·像素",  "BONUS 3 - 8 BIT",           "奖励世界 3 · 像素",   false,
          9,  {171,172,173,174,175,176,177,178,179}, 0, {} },
        { "BONUS 4",  "奖励4·黑白",  "BONUS 4 - BLACK & WHITE",   "奖励世界 4 · 黑白",   false,
          9,  {181,182,183,184,185,186,187,188,189}, 0, {} },
        { "BONUS 5",  "奖励5·怀旧",  "BONUS 5 - POCKET ZX",       "奖励世界 5 · 怀旧",   false,
          9,  {191,192,193,194,195,196,197,198,199}, 0, {} },
        { "BONUS 6",  "奖励6·暗夜",  "BONUS 6 - ONLY ONE",        "奖励世界 6 · 暗夜",   false,
          9,  {201,202,203,204,205,206,207,208,209}, 0, {} }
    };

    const char* GetTemplatePackShort(int idx) {
        int i = std::max(0, std::min(10, idx));
        return Loc::IsZh() ? kTemplatePacks[i].shortZh : kTemplatePacks[i].shortEn;
    }

    const char* GetTemplatePackFull(int idx) {
        int i = std::max(0, std::min(10, idx));
        return Loc::IsZh() ? kTemplatePacks[i].fullZh : kTemplatePacks[i].fullEn;
    }

    int GetPackLevelCount(int packIdx, bool hardcore) {
        const auto& p = kTemplatePacks[std::max(0, std::min(10, packIdx))];
        return (hardcore && p.hasHardcore) ? p.hardcoreCount : p.casualCount;
    }

    int GetPackLevelId(int packIdx, bool hardcore, int slotIdx) {
        const auto& p = kTemplatePacks[std::max(0, std::min(10, packIdx))];
        bool hc = (hardcore && p.hasHardcore);
        int cnt = hc ? p.hardcoreCount : p.casualCount;
        int si = std::max(0, std::min(cnt - 1, slotIdx));
        return hc ? p.hardcoreIds[si] : p.casualIds[si];
    }

    int InferLegacyThemeIndex(int bgId, const std::vector<RawGameRectData>& rects) {
        bool hasW3 = false, hasBonus = false;
        for (const auto& r : rects) {
            if (r.typeId >= 600 && r.typeId != 652 && r.typeId != 653 && r.typeId != 654) hasW3 = true;
            else if (r.typeId >= 400 && r.typeId <= 499 && r.typeId != 420 && r.typeId != 485) hasBonus = true;
        }
        if (hasW3) return 2;
        if (hasBonus) {
            if (bgId == 7) return 4;
            if (bgId == 17) return 5;
            if (bgId >= 18 && bgId <= 21) return 6;
            if (bgId >= 24 && bgId <= 26) return 7;
            if (bgId == 13) return 8;
            return 3;
        }
        if (bgId == 31) return 9;
        if (bgId == 6) return 3;
        if (bgId == 7) return 4;
        if (bgId == 17) return 5;
        if (bgId >= 18 && bgId <= 21) return 6;
        if (bgId >= 24 && bgId <= 26) return 7;
        if (bgId == 0 || bgId == 1 || bgId == 2 || bgId == 3 || bgId == 4 || bgId == 32 || bgId == 33) return 1;
        for (int i = 0; i < kThemeCount; ++i) {
            if (kThemes[i].bgId == bgId) return i;
        }
        return 0;
    }

    constexpr int kTabCount = 5;
    constexpr int kPalettePerPage = 11;
    constexpr const char* kTabNames[kTabCount] = { "TERRAIN", "HAZARDS", "GIZMOS", "GOALS", "DECOR" };
    constexpr const char* kTabNamesZh[kTabCount] = { "地形", "陷阱", "机关", "目标", "装饰" };

    const char* GetTabLabel(int t) {
        int i = std::max(0, std::min(kTabCount - 1, t));
        return Loc::IsZh() ? kTabNamesZh[i] : kTabNames[i];
    }

    std::string LocalizeStatusMsg(const std::string& msg) {
        if (!Loc::IsZh() || msg.empty()) return msg;
        auto starts = [&](const char* pfx) { return msg.rfind(pfx, 0) == 0; };
        auto midCount = [&](size_t startOff, const char* tail) -> std::string {
            size_t pos = msg.find(tail, startOff);
            if (pos == std::string::npos || pos <= startOff) return "";
            return msg.substr(startOff, pos - startOff);
        };
        if (msg == "SAVE FAILED") return "保存失败";
        if (starts("SAVED: ")) return "已保存: " + msg.substr(7);
        if (msg == "LOAD FAILED") return "加载失败";
        if (starts("LOADED: ")) return "已加载: " + msg.substr(8);
        if (msg == "IMPORT FAILED - INVALID LEVEL") return "导入失败 - 无效关卡";
        if (msg == "IMPORT COPY FAILED") return "导入复制失败";
        if (starts("OPENED: ")) return "已打开: " + msg.substr(8);
        if (starts("IMPORTED TO LIBRARY: ")) return "已导入关卡库: " + msg.substr(21);
        if (msg == "NAME UNCHANGED") return "名称未修改";
        if (msg == "NAME ALREADY EXISTS") return "名称已存在";
        if (msg == "RENAME FAILED") return "重命名失败";
        if (starts("RENAMED: ")) return "已重命名: " + msg.substr(9);
        if (msg == "CLONE FAILED") return "克隆失败";
        if (starts("CLONED: ")) return "已克隆: " + msg.substr(8);
        if (msg == "DELETE FAILED") return "删除失败";
        if (starts("DELETED: ")) return "已删除: " + msg.substr(9);
        if (msg == "NEW LEVEL READY - PRESS [F5] TO PLAYTEST") return "新关卡已就绪 - 按 [F5] 试玩";
        if (msg == "UNDO") return "已撤销";
        if (msg == "REDO") return "已重做";
        if (starts("SELECTED ALL (")) return "已全选 " + msg.substr(13);
        if (starts("SELECTED ")) {
            std::string n = midCount(9, " OBJECTS");
            if (!n.empty()) return "已选中 " + n + " 个物体";
        }
        if (msg == "SPAWN MOVED") return "已移动出生点";
        if (msg == "PLACED PAIRED PORTALS") return "已放置配对传送门";
        if (msg == "DELETED OBJECT") return "已删除物体";
        if (starts("DELETED ")) {
            std::string n = midCount(8, " OBJECTS");
            if (!n.empty()) return "已删除 " + n + " 个物体";
        }
        if (msg == "CLONED OBJECT") return "已复制物体";
        if (starts("CLONED ")) {
            std::string n = midCount(7, " OBJECTS");
            if (!n.empty()) return "已复制 " + n + " 个物体";
        }
        if (msg == "FLIPPED OBJECT") return "已翻转物体";
        if (starts("FLIPPED ")) {
            std::string n = midCount(8, " OBJECTS");
            if (!n.empty()) return "已翻转 " + n + " 个物体";
        }
        if (msg == "CANVAS CLEARED (CTRL+Z UNDO)") return "画布已清空 (CTRL+Z 可撤销)";
        if (msg == "IMPORTED LEVEL SUCCESSFULLY") return "关卡导入成功";
        if (msg == "EXPORT FAILED") return "导出失败";
        if (starts("EXPORTED: ")) return "已导出: " + msg.substr(10);
        if (starts("REMIX TEMPLATE: LVL ")) return "已载入模板关卡: ID " + msg.substr(20);
        if (starts("REMIX LVL ID: ")) return "当前模板ID: " + msg.substr(14);
        if (starts("TEMPLATE: LVL ")) return "已载入模板关卡: ID " + msg.substr(14);
        if (starts("BACKGROUND: #")) return "已切换背景: #" + msg.substr(13);
        if (starts("TILESET: ")) return "已切换图块风格: " + msg.substr(9);
        if (msg == "CANVAS SKIN: ON") return "画布换肤: 已开启";
        if (msg == "CANVAS SKIN: OFF") return "画布换肤: 已关闭 (保留原样)";
        if (msg == "PRESS DELETE AGAIN TO REMOVE") return "再按一次删除以确认";
        if (msg == "CLICK DELETE AGAIN TO REMOVE") return "再点一次删除以确认";
        if (msg == "CLICK CLR? AGAIN TO CLEAR ALL") return "再点一次清空全部";
        if (starts("ERASED ")) {
            std::string n = midCount(7, " OBJECTS");
            if (!n.empty()) return "已擦除 " + n + " 个物体";
        }
        if (starts("PAINTED ")) {
            std::string n = midCount(8, " TILES");
            if (!n.empty()) return "已绘制 " + n + " 个图块";
        }
        if (msg == "LINKED TO PARENT") return "已绑定父物体";
        if (msg == "UNLINKED PARENT") return "已解除父子绑定";
        if (msg == "CYCLE DETECTED") return "无法绑定: 会形成循环依赖";
        if (msg == "CANNOT LINK SELF") return "无法绑定物体自身";
        if (msg == "PICK PARENT MODE") return "点选目标父物体 (右键/ESC取消)";
        if (msg == "DECOR IS ALWAYS PASSABLE") return "纯装饰物体固定可穿透";
        if (starts("ZOOM ")) return "画布缩放 " + msg.substr(5);
        if (msg == "SELECTED 1 OBJECT") return "已选中 1 个物体";
        if (msg == "SELECTION CLEARED") return "已取消选择";
        if (msg == "SELECTED BINDING GROUP") return "已选中整组绑定物体";
        return msg;
    }

    const char* GetPaletteLabel(int typeId, const char* fallback) {
        if (!Loc::IsZh()) {
            switch (typeId) {
            case 7:   return "BLOCK";
            case 107: case 717: case 410: case 404: case 421: case 451: case 471: case 436: case 551: return "BLOCK";
            case 1:   return "WIDE";
            case 17:  case 721: case 455: case 470: case 484: return "WIDE";
            case 2:   return "SLAB";
            case 19:  case 749: case 457: case 550: return "SLAB";
            case 3:   return "BRIDGE";
            case 8:   return "BIG BLK";
            case 10:  case 718: case 406: case 428: case 454: case 483: return "BIG BLK";
            case 15:  case 440: case 481: return "BRICK";
            case 20:  case 68: return "CRUMBLE";
            case 116: return "BELT";
            case 679: case 681: return "ICE";
            case 22:  return "WATER";
            case 118: return "SAND";
            case 422: case 423: return "CLOUD";
            case 48:  case 50: case 743: case 744: return "PIPE";
            case 347: return "TRUSS";
            case 705: return "BALL";
            case 691: return "ROUNDER";
            case 572: return "WALL";
            case 115: return "SPIKE 40";
            case 174: return "SPIKE 20";
            case 603: case 416: case 408: case 424: case 469: case 403: case 496: case 570:
            case 245: case 407: case 463: case 402: return "SPIKE";
            case 23:  return "BIG SPIKE";
            case 740: return "THORN";
            case 26:  return "SAW 40";
            case 27:  return "SAW 70";
            case 21:  return "SAW 100";
            case 634: case 459: return "SAW";
            case 464: case 500: return "SPIKEBALL";
            case 488: return "DEATHBALL";
            case 196: return "TRAP";
            case 173: return "CHOMP";
            case 606: return "LADYBUG";
            case 195: return "CHASER";
            case 467: return "ZX MONS";
            case 183: case 441: return "TURRET";
            case 206: case 494: return "ROCKET";
            case 651: return "LASER";
            case 736: return "CHAINSAW";
            case 197: case 501: return "ROLLER";
            case 182: return "PENDULUM";
            case 260: return "FLAMER";
            case 262: return "BOLTER";
            case 413: return "LAVA PLR";
            case 491: return "LAVA";
            case 177: return "BALLOON";
            case 205: return "BUBBLE";
            case 179: return "UFO";
            case 739: return "CANNON";
            case 654: return "PORTAL";
            case 652: return "SHRINK";
            case 653: return "GROW";
            case 420: return "TOGGLE";
            case 485: return "SWITCH";
            case 412: return "MOVE H";
            case 489: return "LIFT V";
            case 505: return "SPIN 40";
            case 728: return "WHEEL";
            case 16:  return "FAN BLK";
            case 0:   return "SPAWN";
            case 58:  return "EXIT";
            case 57:  return "SHROOM";
            case 99:  return "SECRET";
            case 204: return "BIRD";
            case 220: return "FIREFLY";
            case 9:   case 636: return "GRASS";
            case 13:  case 43: case 756: return "TREE";
            case 493: return "PALM";
            case 70:  case 74: return "LAMP";
            case 258: return "SPOTLT";
            case 522: return "ARROW";
            case 56:  return "FENCE";
            case 47:  return "GEAR";
            case 602: return "FAN DEC";
            case 682: return "CHAIN";
            case 215: return "BONES";
            case 251: return "WINDOW";
            case 29:  return "PISTON";
            case 587: return "GRAFFITI";
            case 261: return "FLM POD";
            case 738: return "CAN POD";
            default:  return fallback;
            }
        }
        switch (typeId) {
        case 7:   return "方块";
        case 107: case 717: case 410: case 404: case 421: case 451: case 471: case 436: case 551: return "方块";
        case 1:   case 17:  case 721: case 455: case 470: case 484: return "宽平台";
        case 2:   case 19:  case 749: case 457: case 550: return "长薄板";
        case 3:   return "长桥";
        case 8:   case 10:  case 718: case 406: case 428: case 454: case 483: return "大方块";
        case 15:  case 440: case 481: return "可碎砖";
        case 20:  case 68: return "塌陷块";
        case 116: return "传送带";
        case 679: case 681: return "冰砖";
        case 22:  return "水流";
        case 118: return "流沙";
        case 422: case 423: return "云块";
        case 48:  case 50: case 743: case 744: return "管道";
        case 347: return "钢架柱";
        case 705: return "粘土球";
        case 691: return "圆石块";
        case 572: return "铁挡墙";
        case 115: return "长尖刺";
        case 174: return "小尖刺";
        case 603: case 416: case 408: case 424: case 469: case 403: case 496: case 570:
        case 245: case 407: case 463: case 402: return "尖刺";
        case 23:  return "大尖刺";
        case 740: return "高棘刺";
        case 26:  return "小电锯";
        case 27:  return "中电锯";
        case 21:  return "巨电锯";
        case 634: case 459: return "电锯";
        case 464: case 500: return "刺球";
        case 488: return "暗夜球";
        case 196: return "捕兽夹";
        case 173: return "咬人怪";
        case 606: return "瓢虫怪";
        case 195: return "追击怪";
        case 467: return "怀旧怪";
        case 183: case 441: return "子弹炮";
        case 206: case 494: return "导弹塔";
        case 651: return "激光塔";
        case 736: return "电锯条";
        case 197: case 501: return "刺滚轮";
        case 182: return "摆荡斧";
        case 260: return "喷火器";
        case 262: return "电弧球";
        case 413: return "岩浆柱";
        case 491: return "岩浆池";
        case 177: return "气球";
        case 205: return "气泡";
        case 179: return "飞碟";
        case 739: return "大炮";
        case 654: return "传送门";
        case 652: return "缩小门";
        case 653: return "放大门";
        case 420: return "开关砖";
        case 485: return "开关钮";
        case 412: return "横移台";
        case 489: return "升降梯";
        case 505: return "旋转轮";
        case 728: return "大风车";
        case 16:  return "风扇块";
        case 0:   return "出生点";
        case 58:  return "终点门";
        case 57:  return "蘑菇";
        case 99:  return "隐藏彩蛋";
        case 204: return "小鸟";
        case 220: return "萤火虫";
        case 9:   case 636: return "草丛";
        case 13:  case 43: case 756: return "树木";
        case 493: return "棕榈树";
        case 70:  case 74: return "灯饰";
        case 258: return "聚光灯";
        case 522: return "指示牌";
        case 56:  return "铁护栏";
        case 47:  return "装饰齿";
        case 602: return "旋转扇";
        case 682: return "铁锁链";
        case 215: return "骸骨";
        case 251: return "厂房窗";
        case 29:  return "活塞";
        case 587: return "涂鸦画";
        case 261: return "喷火座";
        case 738: return "炮台座";
        default:  return fallback;
        }
    }

    std::string GetObjectDisplayName(int typeId) {
        const char* named = GetPaletteLabel(typeId, nullptr);
        if (named) return named;
        char buf[32];
        std::snprintf(buf, sizeof(buf), Loc::L("OBJ #%d", "物体 #%d"), typeId);
        return buf;
    }

    constexpr EditorPaletteItem kTab0Items[] = {
        // Page 1: All 11 themed basic sizes (tiny 10x10 -> huge 100x100 & 200x40 bridge)
        { "MINI 10",  "微块10",   7,   10,  10, false,  0.0f,   0.0f, 0.0f, false, false, "2x_40x40a", PTR_Square },
        { "BLK 20",   "小块20",   7,   20,  20, false,  0.0f,   0.0f, 0.0f, false, false, "2x_40x40a", PTR_Square },
        { "BLK 30",   "中块30",   7,   30,  30, false,  0.0f,   0.0f, 0.0f, false, false, "2x_40x40a", PTR_Square },
        { "BLK 40",   "方砖40",   7,   40,  40, false,  0.0f,   0.0f, 0.0f, false, false, "2x_40x40a", PTR_Square },
        { "BIG 60",   "大砖60",   8,   60,  60, false,  0.0f,   0.0f, 0.0f, false, false, "2x_60x60a", PTR_BigSquare },
        { "HUGE 100", "巨砖100",  8,  100, 100, false,  0.0f,   0.0f, 0.0f, false, false, "2x_60x60a", PTR_BigSquare },
        { "HALF 40",  "半砖40",   1,   40,  20, false,  0.0f,   0.0f, 0.0f, false, false, "2x_100x40a", PTR_Wide },
        { "SLAB 60",  "短板60",   2,   60,  20, false,  0.0f,   0.0f, 0.0f, false, false, "2x_140x20a", PTR_Slab },
        { "WIDE 100", "宽台100",  1,  100,  40, false,  0.0f,   0.0f, 0.0f, false, false, "2x_100x40a", PTR_Wide },
        { "SLAB 140", "长板140",  2,  140,  20, false,  0.0f,   0.0f, 0.0f, false, false, "2x_140x20a", PTR_Slab },
        { "BRG 200",  "长桥200",  3,  200,  40, false,  0.0f,   0.0f, 0.0f, false, false, "2x_200x40", PTR_Wide },
        // Page 2: Vertical walls + interactive terrain
        { "PIL 20",   "小柱20",   7,   20,  40, false,  0.0f,   0.0f, 0.0f, false, false, "2x_40x40a", PTR_Square },
        { "WALL 20",  "细墙20",   7,   20, 100, false,  0.0f,   0.0f, 0.0f, false, false, "2x_40x40a", PTR_Square },
        { "WALL 40",  "高墙40",   7,   40, 100, false,  0.0f,   0.0f, 0.0f, false, false, "2x_40x40a", PTR_Square },
        { "BRICK 40", "可碎砖",  15,   40,  20, false,  0.0f,   0.0f, 0.0f, false, false, "2x_brick_40x20", PTR_Brick },
        { "BRICK 26", "小碎砖", 440,   26,  26, false,  0.0f,   0.0f, 0.0f, false, false, "2x_bonus2_brick_26x26" },
        { "FALL 40",  "塌陷块",  20,   40,  40, false,  0.0f,   0.0f, 0.0f, false, false, "2x_fallenblock_40x40a" },
        { "FALL 80",  "宽塌陷",  68,   80,  40, false,  0.0f,   0.0f, 0.0f, false, false, "2x_fallenblock_80x40a" },
        { "BELT",     "传送带", 116,  140,  20, false, 10.0f, 100.0f, 0.0f, false, false, "2x_w2_elevator_140x20a_01" },
        { "ICE 40",   "冰砖",   679,   40,  40, false,  0.0f,   0.0f, 0.0f, false, false, "2x_w3_block_ice_40x40a" },
        { "ICE 152",  "长冰桥", 681,  152,  40, false,  0.0f,   0.0f, 0.0f, false, false, "2x_w3_block_ice_152x40" },
        { "WATER",    "水流",    22,   40,  40, true,  10.0f,  80.0f, 0.0f, false, false, "2x_water_40x40_0001" },
        // Page 3: Material & architectural solids
        { "SAND",     "流沙",   118,   40,  40, true,   8.0f,  80.0f, 0.0f, false, false, "2x_sand_40x40_01" },
        { "CLOUD 20", "小云块", 422,   20,  20, false,  0.0f,   0.0f, 0.0f, false, false, "2x_bonus4_cloud_20x20a" },
        { "CLOUD 60", "云平台", 423,   60,  20, false,  0.0f,   0.0f, 0.0f, false, false, "2x_bonus4_cloud_60x20a" },
        { "TUBE 20",  "小管块", 743,   20,  20, false,  0.0f,   0.0f, 0.0f, false, false, "2x_w3_tube_20x20" },
        { "TUBE 42",  "中管块", 744,   42,  42, false,  0.0f,   0.0f, 0.0f, false, false, "2x_w3_tube_42x42" },
        { "TUBE 80",  "弯管道",  48,   80,  80, false,  0.0f,   0.0f, 0.0f, false, false, "2x_tube_80x80a" },
        { "PIPE 100", "横管道",  50,  100,  40, false,  0.0f,   0.0f, 0.0f, false, false, "2x_tube_100x40a" },
        { "TRUSS",    "钢架柱", 347,   20, 100, false,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_bridge_30x100a" },
        { "BALL 36",  "粘土球", 705,   36,  36, false,  0.0f,   0.0f, 0.0f, false, false, "2x_w3_ball_36x36" },
        { "ROUND 70", "圆石块", 691,   70,  70, false,  0.0f,   0.0f, 0.0f, false, false, "2x_w3_rounder_70x70a" },
        { "WALL 50",  "铁挡墙", 572,   50,  80, false,  0.0f,   0.0f, 0.0f, false, false, "2x_wt_wall_50x80" }
    };

    constexpr EditorPaletteItem kTab1Items[] = {
        // Page 1: Spikes, saws & spikeballs
        { "SPK 12",  "微尖刺", 245,  12,  20, true,  0.0f,   0.0f, 0.0f, false, false, "2x_spikes_12x20a", PTR_SpikeSmall },
        { "SPK 20",  "小尖刺", 174,  20,  20, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_spikes_20x20a", PTR_SpikeSmall },
        { "SPK 40",  "长尖刺", 115,  40,  20, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_spikes_40x20a", PTR_SpikeWide },
        { "SPK BIG", "大尖刺",  23,  40,  40, true,  0.0f,   0.0f, 0.0f, false, false, "2x_spikes_40x40a", PTR_SpikeBig },
        { "THORN",   "高棘刺", 740,  26,  58, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w3_spike_26x58" },
        { "SAW 40",  "小电锯",  26,  40,  40, true,  0.0f,   0.0f, 0.0f, false, false, "2x_circular_40x40_01", PTR_Saw },
        { "SAW 70",  "中电锯",  27,  70,  70, true,  0.0f,   0.0f, 0.0f, false, false, "2x_circular_70x70_01", PTR_Saw },
        { "SAW 100", "巨电锯",  21, 100, 100, true, 15.0f,  50.0f, 0.0f, false, false, "2x_circular_100x100_01", PTR_Saw },
        { "ORB 16",  "小刺球", 464,  20,  20, true, 10.0f,   0.0f, 0.0f, false, false, "2x_bonus5_spikeball_16x16_01" },
        { "ORB 50",  "大刺球", 500,  50,  50, true, 10.0f,   0.0f, 0.0f, false, false, "2x_w2_spikeball_50x50_01" },
        { "DEATHBL", "暗夜球", 488,  90,  90, true, 10.0f,   0.0f, 0.0f, false, false, "2x_bonus7_deathball_90x80" },
        // Page 2: Monsters, turrets & chainsaw
        { "TRAP",    "捕兽夹", 196,  50,  30, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_kapkan_50x30_close_00" },
        { "CHOMP",   "咬人怪", 173,  20,  30, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_monstr_30x20_01" },
        { "LADYBUG", "瓢虫怪", 606,  30,  40, true, 10.0f,   0.0f, 0.0f, false, false, "2x_w3_ladybird_30x40_01" },
        { "CHASER",  "追击怪", 195,  36,  36, true,  0.0f, 130.0f, 0.0f, false, false, "2x_w2_monstr_40x50_sleep_01" },
        { "ZX MONS", "怀旧怪", 467,  40,  40, true, 10.0f,  60.0f, 0.0f, false, false, "2x_bonus5_monster_50x40_01" },
        { "TURRET",  "追踪炮", 183,  60,  60, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_gun_60x60a" },
        { "FIX GUN", "定向炮", 441,  70,  24, true,  2.5f, 110.0f, 0.0f, false, false, "2x_bonus2_gun_pas" },
        { "ROCKET",  "导弹塔", 206,  70,  70, true,  0.0f,   0.0f, 0.0f, false, false, "2x_rocket_gun" },
        { "SW RCKT", "开关炮", 494,  50,  30, true, 10.0f, 110.0f, 0.0f, false, false, "2x_bonus7_rocket_pod" },
        { "LASER",   "激光塔", 651,  60,  60, true,  0.0f, 220.0f, 0.0f, false, false, "2x_w3_laser_gun" },
        { "CHAIN",   "电锯条", 736, 130,  50, true, 20.0f,   0.0f, 0.0f, false, false, "2x_w3_chainsaw_01" },
        // Page 3: Rollers, pendulum & elemental
        { "ROLLER",  "刺滚轮", 197,  60,  60, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_val_60x60_01" },
        { "ROLLER2", "工业轮", 501,  60,  50, true, 10.0f,   0.0f, 0.0f, false, false, "2x_w2_val_60x50_01" },
        { "AXE",     "摆荡斧", 182,  36,  90, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_sekira_90x40_blade1" },
        { "FLAMER",  "喷火器", 260,  20,  30, true, 10.0f,   0.0f, 0.0f, false, false, "flamer_flame_20x30_01" },
        { "BOLTER",  "电弧球", 262,  20,  20, true, 10.0f,   0.0f, 0.0f, false, false, "bolter_pod_20x20_01" },
        { "LAVA PL", "岩浆柱", 413,  20,  20, true, 10.0f,   0.0f, 0.0f, false, false, "2x_bonus3_lavastolb_act_10x20_01" },
        { "LAVA",    "岩浆池", 491,  40,  40, true, 10.0f,   0.0f, 0.0f, false, false, "2x_bonus7_lava_40x40_01" }
    };

    constexpr EditorPaletteItem kTab2Items[] = {
        // Page 1
        { "BALLOON", "气球",   177,  30,  50, true,   0.0f,  0.0f,  0.0f, false, false, "2x_w2_baloon_30x50_stay_01" },
        { "BUBBLE",  "气泡",   205,  40,  40, true,   0.0f, 80.0f,  0.0f, false, false, "2x_bubble_stay_01" },
        { "UFO",     "飞碟",   179,  70,  60, true,   0.0f,  0.0f,  0.0f, false, false, "2x_w2_ufo_70x60_open" },
        { "CANNON",  "大炮",   739,  70,  70, true,  22.0f,  0.0f, 60.0f, false, false, "2x_w3_goodturret" },
        { "PORTAL",  "传送门", 654,  40,  40, true,   0.0f,  1.0f,  0.0f, false, true,  "2x_w3_teleport_01" },
        { "SHRINK",  "缩小门", 652,  40,  40, true,   0.0f,  0.0f,  0.0f, false, false, "2x_w3_portal_red_01" },
        { "GROW",    "放大门", 653,  40,  40, true,   0.0f,  0.0f,  0.0f, false, false, "2x_w3_portal_green_01" },
        { "TOGGLE",  "开关砖", 420,  30,  30, false,  0.5f,  0.0f,  0.0f, false, false, "2x_bonus4_block_30x30a" },
        { "SWITCH",  "开关钮", 485,  30,  20, false,  0.0f,  0.0f,  0.0f, false, false, "2x_bonus7_button" },
        { "MOVE H",  "横移台", 412,  80,  20, false, 10.0f,  0.0f,  0.0f, false, false, "2x_bonus3_elevator_80x20", PTR_None, -1, 80.0f, 1.5f, 0.0f, 0.0f, 0.2f },
        { "LIFT V",  "升降梯", 489,  80,  20, false, 10.0f,  0.0f,  0.0f, false, false, "2x_bonus7_elevator_80x20", PTR_None, -1, 0.0f, 0.0f, 70.0f, 1.5f, 0.2f },
        // Page 2
        { "SPIN 40", "旋转轮", 505,  40,  40, false,  6.0f,  0.0f,  0.0f, false, false, "2x_w2_val_40x40a" },
        { "WHEEL",   "大风车", 728,  76,  76, false,  2.0f,  0.0f,  0.0f, false, false, "2x_w3_wheel_80x80_a" },
        { "FAN BLK", "风扇块",  16, 100, 100, false, 10.0f,  0.0f,  0.0f, false, false, "2x_fan_01" }
    };

    constexpr EditorPaletteItem kTab3Items[] = {
        { "SPAWN",   "出生点",   0, 20, 28, true,  0.0f,  0.0f, 0.0f, true,  false, "hero_breath_01" },
        { "EXIT",    "终点门",  58, 40, 50, true,  0.0f,  0.0f, 0.0f, false, false, "door_01" },
        { "SHROOM",  "蘑菇",    57, 30, 30, true,  0.0f,  0.0f, 0.0f, false, false, "2x_mushroom" },
        { "SECRET",  "隐藏彩蛋",99, 30, 30, true,  0.0f, 90.0f, 0.0f, false, false, "secret_item_minecraft" },
        { "BIRD",    "小鸟",   204, 24, 24, true,  0.0f,  0.0f, 0.0f, false, false, "bird_1_stay_01" },
        { "FIREFLY", "萤火虫", 220, 40, 40, true,  0.0f, 80.0f, 0.0f, false, false, "2x_mushroom_fx" }
    };

    constexpr EditorPaletteItem kTab4Items[] = {
        // Page 1 (all passable decor; layer 0 except spotlight 258 = layer 2)
        { "GRASS",   "涂鸦草",   9,  50,  10, true,  0.0f, 0.0f, 0.0f, false, false, "grass_01", PTR_None, 0 },
        { "C GRASS", "粘土草", 636,  40,  20, true,  0.0f, 0.0f, 0.0f, false, false, "2x_w3_grass_40x20", PTR_None, 0 },
        { "TREE S",  "小树",    13,  48,  48, true,  0.0f, 0.0f, 0.0f, false, false, "tree_01", PTR_None, 0 },
        { "TREE M",  "灌木树",  43,  50,  60, true,  0.0f, 0.0f, 0.0f, false, false, "2x_tree_02_50x60", PTR_None, 0 },
        { "CLAY TR", "粘土树", 756,  90, 140, true,  0.0f, 0.0f, 0.0f, false, false, "2x_w3_tree_90x140", PTR_None, 0 },
        { "PALM",    "棕榈树", 493,  50,  60, true,  0.0f, 0.0f, 0.0f, false, false, "2x_bonus7_palm", PTR_None, 0 },
        { "LAMP S",  "小彩灯",  70,  20,  20, true,  8.0f, 0.0f, 0.0f, false, false, "2x_lamp_20x20a_01", PTR_None, 0 },
        { "LAMP L",  "大吊灯",  74,  40,  40, true,  8.0f, 0.0f, 0.0f, false, false, "2x_lamp_40x40a_01", PTR_None, 0 },
        { "SPOTLT",  "聚光灯", 258,  36,  56, true,  0.0f, 0.0f, 0.0f, false, false, "2x_baner_light_40x60", PTR_None, 2 },
        { "ARROW",   "指示牌", 522,  26,  26, true,  0.0f, 0.0f, 0.0f, false, false, "2x_w2_27x27_arrow", PTR_None, 0 },
        { "FENCE",   "铁护栏",  56, 100,  20, true,  0.0f, 0.0f, 0.0f, false, false, "2x_fence_100x20a", PTR_None, 0 },
        // Page 2
        { "GEAR",    "装饰齿",  47,  32,  32, true, 10.0f, 0.0f, 0.0f, false, false, "2x_shesterenka_40x40_01", PTR_None, 0 },
        { "FAN DEC", "旋转扇", 602,  50,  50, true,  5.0f, 0.0f, 0.0f, false, false, "2x_w3_fanblock_01", PTR_None, 0 },
        { "CHAIN",   "铁锁链", 682,  18,  86, true,  0.0f, 0.0f, 0.0f, false, false, "2x_w3_chain_18x86", PTR_None, 0 },
        { "BONES",   "骸骨",   215,  34,  38, true,  0.0f, 0.0f, 0.0f, false, false, "2x_bones_40x40_1", PTR_None, 0 },
        { "WINDOW",  "厂房窗", 251, 100, 100, true,  0.0f, 0.0f, 0.0f, false, false, "2x_window_100x100a", PTR_None, 0 },
        { "PISTON",  "活塞",    29,  30,  40, true, 10.0f, 0.0f, 0.0f, false, false, "2x_porshen_40x40_a_01", PTR_None, 0 },
        { "GRAFF",   "涂鸦画", 587,  80,  52, true,  0.0f, 0.0f, 0.0f, false, false, "2x_w2_graffiti_15", PTR_None, 0 },
        { "FLM POD", "喷火座", 261,  20,  68, true,  0.0f, 0.0f, 0.0f, false, false, "flamer_pod_20x70", PTR_None, 0 },
        { "CAN POD", "炮台座", 738,  60,  46, true,  0.0f, 0.0f, 0.0f, false, false, "2x_w3_goodturret_pod", PTR_None, 0 }
    };

    const EditorPaletteItem* GetTabItems(int tab, int& outCount) {
        switch (tab) {
        case 0: outCount = (int)(sizeof(kTab0Items) / sizeof(kTab0Items[0])); return kTab0Items;
        case 1: outCount = (int)(sizeof(kTab1Items) / sizeof(kTab1Items[0])); return kTab1Items;
        case 2: outCount = (int)(sizeof(kTab2Items) / sizeof(kTab2Items[0])); return kTab2Items;
        case 3: outCount = (int)(sizeof(kTab3Items) / sizeof(kTab3Items[0])); return kTab3Items;
        default: outCount = (int)(sizeof(kTab4Items) / sizeof(kTab4Items[0])); return kTab4Items;
        }
    }

    EditorPaletteItem ResolveThemedPaletteItem(int tab, int idx, int themeIdx) {
        int count = 0;
        const EditorPaletteItem* items = GetTabItems(tab, count);
        if (count <= 0) return EditorPaletteItem{};
        EditorPaletteItem it = items[std::max(0, std::min(count - 1, idx))];
        const auto& ts = ThemeCatalog::GetThemeTileset(themeIdx);
        switch (it.themeRole) {
        case PTR_Square:
            it.typeId = ts.tidBlock40;
            it.previewSprite = ts.sprSquare;
            break;
        case PTR_BigSquare:
            it.typeId = ts.tidBig60;
            it.previewSprite = ts.sprBigSquare;
            break;
        case PTR_Wide:
            it.typeId = ts.tidWide100;
            it.previewSprite = ts.sprWide;
            break;
        case PTR_Slab:
            it.typeId = ts.tidSlab140;
            it.previewSprite = ts.sprSlab;
            break;
        case PTR_Brick:
            it.typeId = ts.tidBrick;
            if (ts.sprBrick) it.previewSprite = ts.sprBrick;
            break;
        case PTR_SpikeSmall:
            it.typeId = ts.tidSpike20;
            it.previewSprite = ts.sprSpikeSmall;
            break;
        case PTR_SpikeWide:
            it.typeId = ts.tidSpike40;
            it.previewSprite = ts.sprSpikeWide;
            break;
        case PTR_SpikeBig:
            it.typeId = ts.tidSpikeBig;
            it.previewSprite = ts.sprSpikeWide;
            break;
        case PTR_Saw:
            if (it.w >= 95.0f) {
                it.typeId = (ts.tidSaw70 == 27) ? 21 : ts.tidSaw70;
            } else if (it.w >= 65.0f) {
                it.typeId = ts.tidSaw70;
            } else {
                it.typeId = ts.tidSaw40;
            }
            if (ts.sprSaw) it.previewSprite = ts.sprSaw;
            break;
        default:
            break;
        }
        return it;
    }

    bool HitRect(float px, float py, float x, float y, float w, float h) {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }

    float FitEdFontScale(const HgeFont& font, std::string_view text, float baseScale, float maxW, float maxH = 0.0f, float* outWidth = nullptr) {
        if (text.empty()) {
            if (outWidth) *outWidth = 0.0f;
            return baseScale;
        }
        float sc = baseScale;
        if (maxH > 1.0f) {
            float lh1 = font.GetLineHeight(1.0f);
            if (lh1 > 0.01f && sc * lh1 > maxH) {
                sc = std::max(0.11f, maxH / lh1);
            }
        }
        if (maxW <= 1.0f) {
            if (outWidth) *outWidth = font.GetStringWidth(text, sc);
            return sc;
        }
        float w = font.GetStringWidth(text, sc);
        if (w <= maxW) {
            if (outWidth) *outWidth = w;
            return sc;
        }
        float w1 = font.GetStringWidth(text, sc * 0.86f);
        if (w1 <= maxW) {
            if (outWidth) *outWidth = w1;
            return sc * 0.86f;
        }
        float w2 = font.GetStringWidth(text, sc * 0.74f);
        if (w2 <= maxW) {
            if (outWidth) *outWidth = w2;
            return sc * 0.74f;
        }
        float fitSc = std::max(0.11f, sc * (maxW / std::max(1.0f, w)) * 0.98f);
        if (outWidth) *outWidth = font.GetStringWidth(text, fitSc);
        return fitSc;
    }

    void DrawEdPanel(float x, float y, float w, float h,
                     const Color4& topBg, const Color4& botBg,
                     const Color4& borderCol, float shadowOff = 3.0f, bool strongGlow = false) {
        const Color4 tBg = UiTheme::MapSurface(topBg);
        const Color4 bBg = UiTheme::MapSurface(botBg);
        const Color4 brd = UiTheme::MapBorder(borderCol, strongGlow);
        const float gs = UiTheme::GetGlossScale();
        if (shadowOff > 0.01f) {
            WinPlatform::DrawQuad(x + shadowOff, y + shadowOff, w, h, {0.0f, 0.0f, 0.0f, UiTheme::IsLightSkin() ? 0.24f : 0.42f});
        }
        if (strongGlow) {
            WinPlatform::DrawQuad(x - 3.5f, y - 3.5f, w + 7.0f, h + 7.0f,
                                  {brd.r, brd.g, brd.b, 0.22f});
        }
        WinPlatform::DrawQuad(x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, UiTheme::MapFrameOutline(0.90f));
        WinPlatform::DrawQuad(x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, brd);
        WinPlatform::DrawGradientQuad(x, y, w, h, tBg, bBg);
        float glossH = std::max(2.0f, h * 0.34f);
        WinPlatform::DrawGradientQuad(x, y, w, glossH, {1.0f, 1.0f, 1.0f, 0.11f * gs}, {1.0f, 1.0f, 1.0f, 0.0f});
        WinPlatform::DrawQuad(x, y, w, 1.0f, {1.0f, 1.0f, 1.0f, 0.24f * gs});
        WinPlatform::DrawQuad(x, y + h - 1.0f, w, 1.0f, {0.0f, 0.0f, 0.0f, UiTheme::IsLightSkin() ? 0.18f : 0.28f});
    }

    void DrawEdButton(float x, float y, float w, float h,
                      const Color4& topBg, const Color4& botBg,
                      const Color4& borderCol, bool glow = false, float shadowOff = 1.5f,
                      bool bypassTheme = false) {
        const Color4 tBg = bypassTheme ? topBg : UiTheme::MapSurface(topBg);
        const Color4 bBg = bypassTheme ? botBg : UiTheme::MapSurface(botBg);
        const Color4 brd = bypassTheme ? borderCol : UiTheme::MapBorder(borderCol, glow);
        const float gs = UiTheme::GetGlossScale();
        if (glow) {
            WinPlatform::DrawQuad(x - 1.5f, y - 1.5f, w + 3.0f, h + 3.0f,
                                  {brd.r, brd.g, brd.b, 0.26f});
        }
        if (shadowOff > 0.01f) {
            WinPlatform::DrawQuad(x + shadowOff, y + shadowOff, w, h, {0.0f, 0.0f, 0.0f, UiTheme::IsLightSkin() ? 0.20f : 0.34f});
        }
        WinPlatform::DrawQuad(x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, UiTheme::MapFrameOutline(0.92f));
        WinPlatform::DrawQuad(x, y, w, h, brd);
        float iw = std::max(1.0f, w - 2.0f);
        float ih = std::max(1.0f, h - 2.0f);
        WinPlatform::DrawGradientQuad(x + 1.0f, y + 1.0f, iw, ih, tBg, bBg);
        WinPlatform::DrawGradientQuad(x + 1.0f, y + 1.0f, iw, std::max(2.0f, ih * 0.42f),
                                      {1.0f, 1.0f, 1.0f, 0.16f * gs}, {1.0f, 1.0f, 1.0f, 0.0f});
        WinPlatform::DrawQuad(x + 1.0f, y + 1.0f, iw, 1.0f, {1.0f, 1.0f, 1.0f, 0.28f * gs});
        WinPlatform::DrawQuad(x + 1.0f, y + h - 2.0f, iw, 1.0f, {0.0f, 0.0f, 0.0f, UiTheme::IsLightSkin() ? 0.18f : 0.34f});
    }

    void DrawEdRecessedBox(float x, float y, float w, float h,
                           const Color4& bg, const Color4& borderCol) {
        WinPlatform::DrawQuad(x, y, w, h, UiTheme::MapBorder(borderCol, false));
        float iw = std::max(1.0f, w - 2.0f);
        float ih = std::max(1.0f, h - 2.0f);
        WinPlatform::DrawQuad(x + 1.0f, y + 1.0f, iw, ih, UiTheme::MapSurface(bg));
        WinPlatform::DrawQuad(x + 1.0f, y + 1.0f, iw, 1.0f, {0.0f, 0.0f, 0.0f, UiTheme::IsLightSkin() ? 0.20f : 0.30f});
        WinPlatform::DrawQuad(x + 1.0f, y + h - 2.0f, iw, 1.0f, {1.0f, 1.0f, 1.0f, 0.08f * UiTheme::GetGlossScale()});
    }

    void DrawEdSplitHairline(float x, float y, float w, float h,
                             const Color4& edgeCol, const Color4& midCol) {
        const Color4 e = UiTheme::MapBorder(edgeCol, false);
        const Color4 m = UiTheme::MapBorder(midCol, true);
        float hw = w * 0.5f;
        WinPlatform::DrawGradientQuadH(x, y, hw, h, e, m);
        WinPlatform::DrawGradientQuadH(x + hw, y, hw, h, m, e);
    }

    void DrawEdCenteredInBox(const HgeFont& font, float x, float y, float w, float h,
                             std::string_view lbl, float baseScale, const Color4& fg,
                             float padX = 4.0f, float padY = 2.0f, bool bypassTheme = false) {
        float tw = 0.0f;
        float sc = FitEdFontScale(font, lbl, baseScale, std::max(4.0f, w - padX), std::max(4.0f, h - padY), &tw);
        float th = font.GetLineHeight(sc);
        font.Render(x + (w - tw) * 0.5f, y + (h - th) * 0.5f, lbl, sc, bypassTheme ? fg : UiTheme::MapText(fg));
    }

    void DrawEdLeftInBox(const HgeFont& font, float x, float y, float w, float h,
                         std::string_view lbl, float baseScale, const Color4& fg,
                         float padL = 5.0f, float padR = 4.0f, float padY = 2.0f) {
        float sc = FitEdFontScale(font, lbl, baseScale, std::max(4.0f, w - padL - padR), std::max(4.0f, h - padY));
        float th = font.GetLineHeight(sc);
        font.Render(x + padL, y + (h - th) * 0.5f, lbl, sc, UiTheme::MapText(fg));
    }

    RawGameRectData MakeRawRect(int uid, int tid, float x, float y, float w, float h,
                                bool passable, int layer = 0, float animSpeed = 0.0f,
                                float param1 = 0.0f, float param2 = 0.0f) {
        RawGameRectData r{};
        r.magic = 2096;
        r.typeId = tid;
        r.uid = uid;
        r.layer = layer;
        r.x1 = x;
        r.y1 = y;
        r.x2 = x + w;
        r.y2 = y + h;
        r.isPassable = passable ? 1 : 0;
        r.animSpeed = animSpeed;
        r.scale = 1.0f;
        r.moveDirX = 1;
        r.moveDirY = 1;
        r.colorR = 255;
        r.colorG = 255;
        r.colorB = 255;
        r.colorA = 255;
        r.param1 = param1;
        r.param2 = param2;
        return r;
    }

    RawGameRectData MakePaletteRawRect(int uid, const EditorPaletteItem& it, float px, float py) {
        int layer = (it.defaultLayer >= 0)
            ? it.defaultLayer
            : ((it.typeId == 57 || it.typeId == 58 || it.typeId == 99 || it.typeId == 204) ? 2 : (it.passable ? 1 : 0));
        RawGameRectData r = MakeRawRect(uid, it.typeId, px, py, it.w, it.h, it.passable, layer, it.animSpeed, it.param1, it.param2);
        if (it.defMoveDurX > 0.01f) {
            r.moveVelX = it.defMoveVelX;
            r.moveDurationX = it.defMoveDurX;
            r.movePauseX = it.defMovePause;
            r.moveDirX = -1;
        }
        if (it.defMoveDurY > 0.01f) {
            r.moveVelY = it.defMoveVelY;
            r.moveDurationY = it.defMoveDurY;
            r.movePauseY = it.defMovePause;
            r.moveDirY = -1;
        }
        return r;
    }

    void DrawLineSeg(float x1, float y1, float x2, float y2, float thickness, const Color4& col) {
        float dx = x2 - x1;
        float dy = y2 - y1;
        float len = std::hypot(dx, dy);
        if (len < 1.0f) return;
        float ang = std::atan2(dy, dx) * kRadToDeg;
        WinPlatform::DrawRotatedQuad((x1 + x2) * 0.5f, (y1 + y2) * 0.5f, len, thickness, ang, col);
    }

    void DrawRectOutline(float x, float y, float w, float h, float t, const Color4& col) {
        WinPlatform::DrawQuad(x, y, w, t, col);
        WinPlatform::DrawQuad(x, y + h - t, w, t, col);
        WinPlatform::DrawQuad(x, y, t, h, col);
        WinPlatform::DrawQuad(x + w - t, y, t, h, col);
    }

    std::string ToLowerAscii(std::string s) {
        for (char& ch : s) ch = (char)std::tolower((unsigned char)ch);
        return s;
    }

    std::string ToUpperAscii(std::string s) {
        for (char& ch : s) ch = (char)std::toupper((unsigned char)ch);
        return s;
    }

    std::string ExtractFileName(const std::string& path) {
        size_t pos = path.find_last_of("\\/");
        return (pos == std::string::npos) ? path : path.substr(pos + 1);
    }

    std::string ExtractFileStem(const std::string& path) {
        std::string name = ExtractFileName(path);
        size_t dot = name.find_last_of('.');
        return (dot == std::string::npos) ? name : name.substr(0, dot);
    }

    std::string CanonicalPathLower(const std::string& path) {
        char full[MAX_PATH * 2]{};
        DWORD len = GetFullPathNameA(path.c_str(), MAX_PATH * 2, full, nullptr);
        if (len == 0 || len >= MAX_PATH * 2) return ToLowerAscii(path);
        return ToLowerAscii(std::string(full));
    }

    bool FileExistsPath(const std::string& path) {
        DWORD attr = GetFileAttributesA(path.c_str());
        return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
    }

    int ThemeIndexForBgId(int bgId) {
        for (int i = 0; i < kThemeCount; ++i) {
            if (kThemes[i].bgId == bgId) return i;
        }
        return 0;
    }

    const char* ThemeLabelForBgId(int bgId) {
        return kThemes[ThemeIndexForBgId(bgId)].code;
    }

    bool HasLevelExtension(const std::string& fileName) {
        std::string low = ToLowerAscii(fileName);
        if (low.size() >= 6 && low.compare(low.size() - 6, 6, ".mdlvl") == 0) return true;
        if (low.size() >= 4 && low.compare(low.size() - 4, 4, ".txt") == 0) return true;
        return false;
    }

    float WrapAimAngle(float a) {
        while (a > 3.1415926f) a -= 6.2831853f;
        while (a < -3.1415926f) a += 6.2831853f;
        return a;
    }
}

int LevelEditor::ReadFooterInt(const uint8_t* footer, size_t offset) {
    int32_t v = 0;
    std::memcpy(&v, footer + offset, sizeof(int32_t));
    return (int)v;
}

void LevelEditor::WriteFooterInt(uint8_t* footer, size_t offset, int val) {
    int32_t v = (int32_t)val;
    std::memcpy(footer + offset, &v, sizeof(int32_t));
}

float LevelEditor::ReadFooterFloat(const uint8_t* footer, size_t offset) {
    float v = 0.0f;
    std::memcpy(&v, footer + offset, sizeof(float));
    return v;
}

void LevelEditor::WriteFooterFloat(uint8_t* footer, size_t offset, float val) {
    std::memcpy(footer + offset, &val, sizeof(float));
}

void LevelEditor::Init(SpriteAtlasManager& atlases, const std::string& assetsRoot) {
    m_assetsRoot = assetsRoot;
    if (m_managedDir.empty()) {
        m_managedDir = WinPlatform::GetCustomLevelsDir();
    }
    RefreshLibrary();
    if (!m_initialized) {
        m_initialized = true;
        InitStarterLevel(atlases);
    } else {
        RebuildPreview(atlases);
    }
}

void LevelEditor::SetManagedDir(const std::string& dir) {
    m_managedDir = dir.empty() ? WinPlatform::GetCustomLevelsDir() : dir;
    while (m_managedDir.size() > 1 && (m_managedDir.back() == '/' || m_managedDir.back() == '\\')) {
        m_managedDir.pop_back();
    }
    m_currentManagedFile.clear();
    m_libCursor = 0;
    m_libScroll = 0;
    m_renaming = false;
    m_confirmDeleteIdx = -1;
    RefreshLibrary();
}

std::string LevelEditor::SanitizeFileStem(const std::string& raw) const {
    std::string out;
    for (char ch : raw) {
        unsigned char u = (unsigned char)ch;
        if (std::isalnum(u) || ch == '_' || ch == '-') {
            out.push_back(ch);
        } else if (ch == ' ') {
            if (!out.empty() && out.back() != '_') out.push_back('_');
        }
        if (out.size() >= 28) break;
    }
    while (!out.empty() && (out.front() == '_' || out.front() == '-')) out.erase(out.begin());
    while (!out.empty() && (out.back() == '_' || out.back() == '-')) out.pop_back();
    if (out.empty()) out = "custom";
    return out;
}

std::string LevelEditor::MakeUniqueManagedPath(const std::string& baseStem, const std::string& ext) const {
    std::string stem = SanitizeFileStem(baseStem);
    std::string cand = m_managedDir + "/" + stem + ext;
    if (!FileExistsPath(cand)) return cand;
    for (int i = 2; i <= 999; ++i) {
        std::string numbered = m_managedDir + "/" + stem + "_" + std::to_string(i) + ext;
        if (!FileExistsPath(numbered)) return numbered;
    }
    return m_managedDir + "/" + stem + "_" + std::to_string((unsigned)GetTickCount()) + ext;
}

bool LevelEditor::IsPathInsideManagedDir(const std::string& path) const {
    std::string dirCanon = CanonicalPathLower(m_managedDir);
    if (!dirCanon.empty() && dirCanon.back() != '\\' && dirCanon.back() != '/') {
        dirCanon.push_back('\\');
    }
    std::string fileCanon = CanonicalPathLower(path);
    return !dirCanon.empty() && fileCanon.size() > dirCanon.size() &&
           fileCanon.compare(0, dirCanon.size(), dirCanon) == 0;
}

std::string LevelEditor::GetCurrentLevelDisplayName() const {
    if (!m_currentManagedFile.empty()) {
        return ToUpperAscii(ExtractFileStem(m_currentManagedFile));
    }
    if (m_remixSourceLevel > 0) {
        return "REMIX_" + std::to_string(m_remixSourceLevel);
    }
    return "UNSAVED";
}

void LevelEditor::CancelActiveGesture() {
    m_draggingRect = false;
    m_dragUndoPushed = false;
    m_dragBasePos.clear();
    m_boxSelecting = false;
    m_boxSelectAdditive = false;
    m_painting = false;
    m_erasing = false;
    m_eraseUndoPushed = false;
    m_panning = false;
    m_pickingParent = false;
    m_confirmClear = false;
    m_confirmClearTimer = 0.0f;
}

void LevelEditor::EnsureLibCursorVisible() {
    const int visibleRows = 6;
    if (m_library.empty()) {
        m_libCursor = 0;
        m_libScroll = 0;
        return;
    }
    m_libCursor = std::max(0, std::min(m_libCursor, (int)m_library.size() - 1));
    if (m_libCursor < m_libScroll) m_libScroll = m_libCursor;
    if (m_libCursor >= m_libScroll + visibleRows) m_libScroll = m_libCursor - visibleRows + 1;
    int maxScroll = std::max(0, (int)m_library.size() - visibleRows);
    m_libScroll = std::max(0, std::min(m_libScroll, maxScroll));
}

int LevelEditor::StepValidOfficialLevel(int curId, int dir) const {
    if (dir == 0) return curId;
    int id = curId;
    for (int i = 0; i < 210; ++i) {
        id += dir;
        if (id < 1) id = 209;
        if (id > 209) id = 1;
        std::string p = m_assetsRoot + "/levels/level" + std::to_string(id) + ".txt";
        if (FileExistsPath(p)) return id;
    }
    return curId;
}

int LevelEditor::GetTemplatePackCount() {
    return (int)(sizeof(kTemplatePacks) / sizeof(kTemplatePacks[0]));
}

int LevelEditor::GetTotalTemplateLevelCount() {
    int total = 0;
    for (const auto& p : kTemplatePacks) {
        total += p.casualCount + (p.hasHardcore ? p.hardcoreCount : 0);
    }
    return total;
}

void LevelEditor::SetLibraryOpen(bool open) {
    m_libraryOpen = open;
    if (open) {
        m_templateOpen = false;
        m_bgPickerOpen = false;
    }
    m_renaming = false;
    m_renameIdx = -1;
    m_renameBuf.clear();
    m_confirmDeleteIdx = -1;
    m_confirmDeleteTimer = 0.0f;
    m_lastLibClickIdx = -1;
    m_lastLibClickTime = -10.0;
    CancelActiveGesture();
    WinPlatform::PopTypedText();
    if (open) {
        RefreshLibrary();
        if (!m_currentManagedFile.empty()) {
            std::string curCanon = CanonicalPathLower(m_currentManagedFile);
            for (int i = 0; i < (int)m_library.size(); ++i) {
                if (CanonicalPathLower(m_library[(size_t)i].fullPath) == curCanon) {
                    m_libCursor = i;
                    break;
                }
            }
        }
        EnsureLibCursorVisible();
    }
}

void LevelEditor::SetTemplateOpen(bool open) {
    m_templateOpen = open;
    if (open) {
        m_libraryOpen = false;
        m_bgPickerOpen = false;
        m_renaming = false;
        m_renameIdx = -1;
        m_renameBuf.clear();
        m_confirmDeleteIdx = -1;
        m_confirmDeleteTimer = 0.0f;
        m_lastTmplClickSlot = -1;
        m_lastTmplClickTime = -10.0;
        for (int p = 0; p < 11; ++p) {
            for (int s = 0; s < kTemplatePacks[p].casualCount; ++s) {
                if (kTemplatePacks[p].casualIds[s] == m_templateLevelId) {
                    m_tmplPackIdx = p;
                    m_tmplHardcore = false;
                    m_tmplSlotIdx = s;
                    p = 11;
                    break;
                }
            }
            if (p < 11 && kTemplatePacks[p].hasHardcore) {
                for (int s = 0; s < kTemplatePacks[p].hardcoreCount; ++s) {
                    if (kTemplatePacks[p].hardcoreIds[s] == m_templateLevelId) {
                        m_tmplPackIdx = p;
                        m_tmplHardcore = true;
                        m_tmplSlotIdx = s;
                        p = 11;
                        break;
                    }
                }
            }
        }
    }
    CancelActiveGesture();
    WinPlatform::PopTypedText();
}

int LevelEditor::GetTotalBackgroundCount() {
    return (int)(sizeof(kBgCatalog) / sizeof(kBgCatalog[0]));
}

int LevelEditor::GetCuratedWebBackgroundCount() {
    int cnt = 0;
    for (const auto& e : kBgCatalog) {
        if (e.tab == 5) cnt++;
    }
    return cnt;
}

int LevelEditor::GetBackgroundIdAtCatalogIndex(int idx) {
    if (idx < 0 || idx >= GetTotalBackgroundCount()) return -1;
    return kBgCatalog[idx].bgId;
}

void LevelEditor::SetBgPickerOpen(bool open) {
    m_bgPickerOpen = open;
    if (open) {
        m_libraryOpen = false;
        m_templateOpen = false;
        m_renaming = false;
        m_renameIdx = -1;
        m_renameBuf.clear();
        m_confirmDeleteIdx = -1;
        m_confirmDeleteTimer = 0.0f;
        m_lastBgClickIdx = -1;
        m_lastBgClickTime = -10.0;
        int curBgId = ReadFooterInt(m_data.footer, 36);
        if (curBgId == 50) curBgId = 10;
        for (int t = 0; t < 6; ++t) {
            int ids[32];
            int cnt = GetBgTabIndices(t, ids);
            for (int k = 0; k < cnt; ++k) {
                if (kBgCatalog[ids[k]].bgId == curBgId) {
                    m_bgTab = t;
                    m_bgCursor = k;
                    m_bgPage = k / 6;
                    t = 6;
                    break;
                }
            }
        }
    }
    CancelActiveGesture();
    WinPlatform::PopTypedText();
}

void LevelEditor::SelectBgPickerForPreview(int tabIdx, int itemIdx) {
    m_bgTab = std::max(0, std::min(5, tabIdx));
    int ids[32];
    int cnt = GetBgTabIndices(m_bgTab, ids);
    m_bgCursor = std::max(0, std::min(std::max(0, cnt - 1), itemIdx));
    m_bgPage = m_bgCursor / 6;
}

void LevelEditor::ApplyBackgroundById(int bgId, SpriteAtlasManager& atlases) {
    PushUndo();
    WriteFooterInt(m_data.footer, 36, bgId);
    if (bgId == 10) {
        WriteFooterInt(m_data.footer, 40, 255);
        WriteFooterInt(m_data.footer, 44, 255);
        WriteFooterInt(m_data.footer, 48, 240);
    } else {
        WriteFooterInt(m_data.footer, 40, 255);
        WriteFooterInt(m_data.footer, 44, 255);
        WriteFooterInt(m_data.footer, 48, 255);
    }
    WriteFooterInt(m_data.footer, 52, 255);
    WriteThemeTagToFooter();
    SyncThemeFromData(atlases);
    m_statusMsg = "BACKGROUND: #" + std::to_string(bgId);
    m_statusTimer = 2.0f;
}

void LevelEditor::SetWorldTilesetOnly(int themeIdx, SpriteAtlasManager& atlases) {
    PushUndo();
    m_themeIndex = (themeIdx % kThemeCount + kThemeCount) % kThemeCount;
    m_worldThemeLevel = kThemes[m_themeIndex].worldThemeLevel;
    m_data.levelIndex = m_worldThemeLevel;
    m_canvasSkinEnabled = true;
    WriteThemeTagToFooter();
    RebuildPreview(atlases);
    m_statusMsg = std::string("TILESET: ") + GetThemeDisplayLabel(m_themeIndex);
    m_statusTimer = 1.8f;
}

void LevelEditor::SetCanvasSkinEnabled(bool enabled, SpriteAtlasManager& atlases) {
    if (m_canvasSkinEnabled == enabled) return;
    PushUndo();
    m_canvasSkinEnabled = enabled;
    WriteThemeTagToFooter();
    RebuildPreview(atlases);
    m_statusMsg = enabled ? "CANVAS SKIN: ON" : "CANVAS SKIN: OFF";
    m_statusTimer = 1.8f;
}

int LevelEditor::GetCurrentBgId() const {
    int bgId = ReadFooterInt(m_data.footer, 36);
    return (bgId == 50) ? 10 : bgId;
}

std::string LevelEditor::GetFirstPreviewSolidSprite() const {
    for (const auto& r : m_previewRects) {
        if (r.kind == RectKind::Solid && r.mech == MechType::None && !r.isFreeSize) {
            return (!r.skinSpriteOverride.empty()) ? r.skinSpriteOverride : r.spriteName;
        }
    }
    return "";
}

void LevelEditor::SelectTemplatePackForPreview(int packIdx, bool hardcore, int slotIdx) {
    m_tmplPackIdx = std::max(0, std::min(10, packIdx));
    m_tmplHardcore = (hardcore && kTemplatePacks[m_tmplPackIdx].hasHardcore);
    int cnt = GetPackLevelCount(m_tmplPackIdx, m_tmplHardcore);
    m_tmplSlotIdx = std::max(0, std::min(std::max(0, cnt - 1), slotIdx));
}

const LevelEditor::TemplateLevelInfo& LevelEditor::GetOrReadTemplateInfo(int levelId) {
    auto it = m_tmplMetaCache.find(levelId);
    if (it != m_tmplMetaCache.end() && it->second.loaded) {
        return it->second;
    }
    TemplateLevelInfo info;
    info.loaded = true;
    info.hasExitDoor = (levelId == 20);
    std::string p = m_assetsRoot + "/levels/level" + std::to_string(levelId) + ".txt";
    std::FILE* f = std::fopen(p.c_str(), "rb");
    if (f) {
        int32_t rectCount = 0;
        if (std::fread(&rectCount, sizeof(int32_t), 1, f) == 1 &&
            rectCount >= 0 && rectCount < 100000) {
            info.objectCount = (int)rectCount;
            for (int i = 0; i < rectCount; ++i) {
                int32_t hdr[2]{};
                if (std::fread(hdr, sizeof(int32_t), 2, f) != 2) break;
                if (hdr[1] == 57) info.mushrooms++;
                else if (hdr[1] == 58) info.hasExitDoor = true;
                if (std::fseek(f, (long)(sizeof(RawGameRectData) - 8), SEEK_CUR) != 0) break;
            }
        }
        std::fclose(f);
    }
    auto res = m_tmplMetaCache.emplace(levelId, info);
    return res.first->second;
}

void LevelEditor::RefreshLibrary() {
    m_library.clear();
    std::string pattern = m_managedDir + "\\*";
    WIN32_FIND_DATAA fd{};
    HANDLE hFind = FindFirstFileA(pattern.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        m_libCursor = 0;
        m_libScroll = 0;
        return;
    }
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::string fname = fd.cFileName;
        if (!HasLevelExtension(fname)) continue;

        ManagedLevelEntry entry;
        entry.fileName = fname;
        entry.name = ExtractFileStem(fname);
        entry.fullPath = m_managedDir + "/" + fname;
        entry.themeLabel = "W1";
        entry.themeIndex = 0;
        entry.writeTime = ((uint64_t)fd.ftLastWriteTime.dwHighDateTime << 32) |
                          (uint64_t)fd.ftLastWriteTime.dwLowDateTime;

        std::FILE* f = std::fopen(entry.fullPath.c_str(), "rb");
        if (f) {
            int32_t rectCount = 0;
            if (std::fread(&rectCount, sizeof(int32_t), 1, f) == 1 &&
                rectCount >= 0 && rectCount < 100000) {
                entry.objectCount = (int)rectCount;
                RawGameRectData raw{};
                for (int i = 0; i < rectCount; ++i) {
                    if (std::fread(&raw, sizeof(RawGameRectData), 1, f) != 1) break;
                    if (raw.typeId == 57) entry.mushrooms++;
                    else if (raw.typeId == 58) entry.hasExitDoor = true;
                }
                uint8_t foot[540]{};
                size_t gotFoot = std::fread(foot, 1, sizeof(foot), f);
                if (gotFoot >= 540 && ReadFooterInt(foot, kFooterThemeMagicOff) == kFooterThemeMagic) {
                    int ti = ReadFooterInt(foot, kFooterThemeIdxOff);
                    if (ti < 0 || ti >= kThemeCount) {
                        ti = ThemeIndexForLevelId(ReadFooterInt(foot, kFooterWorldLevelOff));
                    }
                    entry.themeIndex = ti;
                    entry.themeLabel = kThemes[ti].code;
                } else if (gotFoot >= 40) {
                    int bgId = ReadFooterInt(foot, 36);
                    entry.themeIndex = ThemeIndexForBgId(bgId);
                    entry.themeLabel = ThemeLabelForBgId(bgId);
                }
            }
            std::fclose(f);
        }
        m_library.push_back(std::move(entry));
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);

    std::sort(m_library.begin(), m_library.end(), [](const ManagedLevelEntry& a, const ManagedLevelEntry& b) {
        if (a.writeTime != b.writeTime) return a.writeTime > b.writeTime;
        return ToLowerAscii(a.name) < ToLowerAscii(b.name);
    });
    EnsureLibCursorVisible();
}

bool LevelEditor::SaveCurrentToLibrary() {
    if (m_managedDir.empty()) m_managedDir = WinPlatform::GetCustomLevelsDir();
    WinPlatform::EnsureDirectoryTree(m_managedDir);
    std::string targetPath = m_currentManagedFile;
    if (targetPath.empty()) {
        if (m_remixSourceLevel > 0) {
            targetPath = MakeUniqueManagedPath("remix_lvl" + std::to_string(m_remixSourceLevel), ".mdlvl");
        } else {
            for (int i = 1; i <= 999; ++i) {
                char stem[32];
                std::snprintf(stem, sizeof(stem), "custom_%02d", i);
                std::string cand = m_managedDir + "/" + stem + ".mdlvl";
                if (!FileExistsPath(cand)) {
                    targetPath = cand;
                    break;
                }
            }
            if (targetPath.empty()) {
                targetPath = MakeUniqueManagedPath("custom", ".mdlvl");
            }
        }
    }
    if (!LevelLoader::SaveLevelToPath(targetPath, m_data)) {
        m_statusMsg = "SAVE FAILED";
        m_statusTimer = 2.4f;
        return false;
    }
    m_currentManagedFile = targetPath;
    m_currentFilePath = targetPath;
    m_dirty = false;
    RefreshLibrary();
    std::string targetCanon = CanonicalPathLower(targetPath);
    for (int i = 0; i < (int)m_library.size(); ++i) {
        if (CanonicalPathLower(m_library[(size_t)i].fullPath) == targetCanon) {
            m_libCursor = i;
            break;
        }
    }
    EnsureLibCursorVisible();
    m_statusMsg = "SAVED: " + ToUpperAscii(ExtractFileStem(targetPath));
    m_statusTimer = 2.4f;
    return true;
}

bool LevelEditor::LoadManagedLevel(int index, SpriteAtlasManager& atlases) {
    if (index < 0 || index >= (int)m_library.size()) return false;
    const std::string path = m_library[(size_t)index].fullPath;
    LevelFileData loaded;
    if (!LevelLoader::LoadLevelFromPath(path, GetThemeWorldLevel(), loaded)) {
        m_statusMsg = "LOAD FAILED";
        m_statusTimer = 2.4f;
        return false;
    }
    ApplyLoadedLevelData(std::move(loaded), path, path, 0, -1, atlases);
    m_libCursor = index;
    EnsureLibCursorVisible();
    m_statusMsg = "LOADED: " + ToUpperAscii(ExtractFileStem(path));
    m_statusTimer = 2.2f;
    return true;
}

bool LevelEditor::ImportExternalFile(const std::string& srcPath, SpriteAtlasManager& atlases, std::string* outManagedPath) {
    LevelFileData loaded;
    if (!LevelLoader::LoadLevelFromPath(srcPath, GetThemeWorldLevel(), loaded)) {
        m_statusMsg = "IMPORT FAILED - INVALID LEVEL";
        m_statusTimer = 2.6f;
        return false;
    }
    bool alreadyManaged = IsPathInsideManagedDir(srcPath);
    std::string targetPath = srcPath;
    if (!alreadyManaged) {
        if (m_managedDir.empty()) m_managedDir = WinPlatform::GetCustomLevelsDir();
        WinPlatform::EnsureDirectoryTree(m_managedDir);
        std::string stem = SanitizeFileStem(ExtractFileStem(srcPath));
        targetPath = MakeUniqueManagedPath(stem, ".mdlvl");
        if (!LevelLoader::SaveLevelToPath(targetPath, loaded)) {
            m_statusMsg = "IMPORT COPY FAILED";
            m_statusTimer = 2.6f;
            return false;
        }
    }
    ApplyLoadedLevelData(std::move(loaded), targetPath, targetPath, 0, -1, atlases);
    RefreshLibrary();
    std::string targetCanon = CanonicalPathLower(targetPath);
    for (int i = 0; i < (int)m_library.size(); ++i) {
        if (CanonicalPathLower(m_library[(size_t)i].fullPath) == targetCanon) {
            m_libCursor = i;
            break;
        }
    }
    EnsureLibCursorVisible();
    if (outManagedPath) *outManagedPath = targetPath;
    m_statusMsg = (alreadyManaged ? "OPENED: " : "IMPORTED TO LIBRARY: ") + ToUpperAscii(ExtractFileStem(targetPath));
    m_statusTimer = 2.6f;
    return true;
}

bool LevelEditor::RenameLibraryEntry(int index, const std::string& newName) {
    if (index < 0 || index >= (int)m_library.size()) return false;
    std::string stem = SanitizeFileStem(newName);
    if (stem.empty()) return false;
    const std::string oldPath = m_library[(size_t)index].fullPath;
    const std::string newPath = m_managedDir + "/" + stem + ".mdlvl";
    std::string oldCanon = CanonicalPathLower(oldPath);
    std::string newCanon = CanonicalPathLower(newPath);
    if (ExtractFileName(oldPath) == ExtractFileName(newPath)) {
        m_statusMsg = "NAME UNCHANGED";
        m_statusTimer = 1.4f;
        return true;
    }
    if (oldCanon != newCanon && FileExistsPath(newPath)) {
        m_statusMsg = "NAME ALREADY EXISTS";
        m_statusTimer = 2.4f;
        return false;
    }
    if (!MoveFileExA(oldPath.c_str(), newPath.c_str(), 0)) {
        m_statusMsg = "RENAME FAILED";
        m_statusTimer = 2.4f;
        return false;
    }
    if (!m_currentManagedFile.empty() && CanonicalPathLower(m_currentManagedFile) == oldCanon) {
        m_currentManagedFile = newPath;
        m_currentFilePath = newPath;
    }
    RefreshLibrary();
    for (int i = 0; i < (int)m_library.size(); ++i) {
        if (CanonicalPathLower(m_library[(size_t)i].fullPath) == newCanon) {
            m_libCursor = i;
            break;
        }
    }
    EnsureLibCursorVisible();
    m_statusMsg = "RENAMED: " + ToUpperAscii(stem);
    m_statusTimer = 2.2f;
    return true;
}

bool LevelEditor::CloneLibraryEntry(int index) {
    if (index < 0 || index >= (int)m_library.size()) return false;
    const auto entry = m_library[(size_t)index];
    LevelFileData loaded;
    if (!LevelLoader::LoadLevelFromPath(entry.fullPath, GetThemeWorldLevel(), loaded)) {
        m_statusMsg = "CLONE FAILED";
        m_statusTimer = 2.2f;
        return false;
    }
    if (m_managedDir.empty()) m_managedDir = WinPlatform::GetCustomLevelsDir();
    WinPlatform::EnsureDirectoryTree(m_managedDir);
    std::string copyPath = MakeUniqueManagedPath(entry.name + "_copy", ".mdlvl");
    if (!LevelLoader::SaveLevelToPath(copyPath, loaded)) {
        m_statusMsg = "CLONE FAILED";
        m_statusTimer = 2.2f;
        return false;
    }
    RefreshLibrary();
    std::string copyCanon = CanonicalPathLower(copyPath);
    for (int i = 0; i < (int)m_library.size(); ++i) {
        if (CanonicalPathLower(m_library[(size_t)i].fullPath) == copyCanon) {
            m_libCursor = i;
            break;
        }
    }
    EnsureLibCursorVisible();
    m_statusMsg = "CLONED: " + ToUpperAscii(ExtractFileStem(copyPath));
    m_statusTimer = 2.2f;
    return true;
}

bool LevelEditor::DeleteLibraryEntry(int index) {
    if (index < 0 || index >= (int)m_library.size()) return false;
    const auto entry = m_library[(size_t)index];
    std::string delCanon = CanonicalPathLower(entry.fullPath);
    if (!DeleteFileA(entry.fullPath.c_str())) {
        m_statusMsg = "DELETE FAILED";
        m_statusTimer = 2.2f;
        return false;
    }
    if (!m_currentManagedFile.empty() && CanonicalPathLower(m_currentManagedFile) == delCanon) {
        m_currentManagedFile.clear();
        m_currentFilePath.clear();
        m_dirty = true;
    }
    m_confirmDeleteIdx = -1;
    m_confirmDeleteTimer = 0.0f;
    m_lastLibClickIdx = -1;
    m_lastLibClickTime = -10.0;
    RefreshLibrary();
    m_statusMsg = "DELETED: " + ToUpperAscii(entry.name);
    m_statusTimer = 2.2f;
    return true;
}

int LevelEditor::GetThemeWorldLevel() const {
    return m_worldThemeLevel;
}

int LevelEditor::NextUid() {
    return m_nextUid++;
}

void LevelEditor::EnsureFooterDefaults() {
    int spX = ReadFooterInt(m_data.footer, 56);
    int spY = ReadFooterInt(m_data.footer, 60);
    if (spX == 0) WriteFooterInt(m_data.footer, 56, 4960);
    if (spY == 0) WriteFooterInt(m_data.footer, 60, 5000);
    if (ReadFooterFloat(m_data.footer, 164) < 1.0f) {
        WriteFooterFloat(m_data.footer, 160, 6.0f);
        WriteFooterFloat(m_data.footer, 164, 10.0f);
        WriteFooterFloat(m_data.footer, 168, 15.0f);
        WriteFooterFloat(m_data.footer, 172, 25.0f);
    }
}

void LevelEditor::SyncThemeFromData(SpriteAtlasManager& atlases) {
    int bgId = ReadFooterInt(m_data.footer, 36);
    int bgR = ReadFooterInt(m_data.footer, 40);
    int bgG = ReadFooterInt(m_data.footer, 44);
    int bgB = ReadFooterInt(m_data.footer, 48);
    if (bgId != m_loadedBgId) {
        m_loadedBgId = bgId;
        if (const Texture* t = atlases.LoadStandalone(GetBackgroundFilename(bgId))) {
            m_bgTex = *t;
        } else {
            m_bgTex = Texture{};
        }
    }
    if (bgR != 0) {
        auto cl = [](int v) { return (float)std::max(0, std::min(255, v)) / 255.0f; };
        m_bgTint = { cl(bgR), cl(bgG), cl(bgB), 1.0f };
    } else {
        m_bgTint = { 1.0f, 1.0f, 1.0f, 1.0f };
    }
}

void LevelEditor::WriteThemeTagToFooter() {
    WriteFooterInt(m_data.footer, kFooterSkinModeOff, m_canvasSkinEnabled ? 1 : 0);
    WriteFooterInt(m_data.footer, kFooterThemeMagicOff, kFooterThemeMagic);
    WriteFooterInt(m_data.footer, kFooterWorldLevelOff, m_worldThemeLevel);
    WriteFooterInt(m_data.footer, kFooterThemeIdxOff, m_themeIndex);
}

void LevelEditor::ResolveThemeFromData(SpriteAtlasManager& atlases, int explicitLevelId) {
    if (explicitLevelId >= 0) {
        m_worldThemeLevel = explicitLevelId;
        m_themeIndex = ThemeIndexForLevelId(explicitLevelId);
        m_data.levelIndex = explicitLevelId;
        m_canvasSkinEnabled = false;
        WriteThemeTagToFooter();
    } else if (ReadFooterInt(m_data.footer, kFooterThemeMagicOff) == kFooterThemeMagic) {
        int wl = ReadFooterInt(m_data.footer, kFooterWorldLevelOff);
        int ti = ReadFooterInt(m_data.footer, kFooterThemeIdxOff);
        if (ti < 0 || ti >= kThemeCount) {
            ti = ThemeIndexForLevelId(wl);
        }
        m_themeIndex = ti;
        m_worldThemeLevel = (wl >= 0 && wl <= 250) ? wl : kThemes[ti].worldThemeLevel;
        m_data.levelIndex = m_worldThemeLevel;
        m_canvasSkinEnabled = (ReadFooterInt(m_data.footer, kFooterSkinModeOff) != 0);
    } else {
        int bgId = ReadFooterInt(m_data.footer, 36);
        m_themeIndex = InferLegacyThemeIndex(bgId, m_data.rects);
        m_worldThemeLevel = kThemes[m_themeIndex].worldThemeLevel;
        m_data.levelIndex = m_worldThemeLevel;
        m_canvasSkinEnabled = false;
    }
    SyncThemeFromData(atlases);
}

void LevelEditor::SelectTheme(int themeIdx, SpriteAtlasManager& atlases) {
    m_themeIndex = (themeIdx % kThemeCount + kThemeCount) % kThemeCount;
    const auto& th = kThemes[m_themeIndex];
    m_worldThemeLevel = th.worldThemeLevel;
    m_canvasSkinEnabled = true;
    WriteFooterInt(m_data.footer, 36, th.bgId);
    WriteFooterInt(m_data.footer, 40, th.bgR);
    WriteFooterInt(m_data.footer, 44, th.bgG);
    WriteFooterInt(m_data.footer, 48, th.bgB);
    WriteFooterInt(m_data.footer, 52, 255);
    m_data.levelIndex = m_worldThemeLevel;
    WriteThemeTagToFooter();
    SyncThemeFromData(atlases);
    RebuildPreview(atlases);
}

void LevelEditor::InitStarterLevel(SpriteAtlasManager& atlases) {
    m_data = LevelFileData{};
    m_data.valid = true;
    m_data.footerSize = sizeof(m_data.footer);
    m_undoStack.clear();
    m_redoStack.clear();
    CancelActiveGesture();
    ClearSelection();
    m_currentFilePath.clear();
    m_currentManagedFile.clear();
    m_remixSourceLevel = 0;
    m_dirty = false;
    m_nextUid = 1000;

    SelectTheme(0, atlases);
    WriteFooterInt(m_data.footer, 56, 4960);
    WriteFooterInt(m_data.footer, 60, 4980);
    WriteFooterFloat(m_data.footer, 160, 6.0f);
    WriteFooterFloat(m_data.footer, 164, 10.0f);
    WriteFooterFloat(m_data.footer, 168, 15.0f);
    WriteFooterFloat(m_data.footer, 172, 25.0f);

    // Immediately playable starter showcase: floor, spike, balloon, moving platform, mushroom, exit door
    for (int x = 4920; x < 5160; x += 40) {
        m_data.rects.push_back(MakeRawRect(NextUid(), 7, (float)x, 5020.0f, 40.0f, 40.0f, false, 0));
    }
    m_data.rects.push_back(MakeRawRect(NextUid(), 115, 5040.0f, 5000.0f, 40.0f, 20.0f, true, 1));
    m_data.rects.push_back(MakeRawRect(NextUid(), 177, 5120.0f, 4950.0f, 30.0f, 50.0f, true, 1));

    RawGameRectData mover = MakeRawRect(NextUid(), 2, 5180.0f, 4960.0f, 140.0f, 20.0f, false, 0);
    mover.moveVelX = 70.0f;
    mover.moveDurationX = 1.4f;
    mover.movePauseX = 0.25f;
    mover.moveDirX = -1;
    m_data.rects.push_back(mover);

    m_data.rects.push_back(MakeRawRect(NextUid(), 1, 5380.0f, 4960.0f, 100.0f, 40.0f, false, 0));
    m_data.rects.push_back(MakeRawRect(NextUid(), 57, 5240.0f, 4910.0f, 30.0f, 30.0f, true, 2));
    m_data.rects.push_back(MakeRawRect(NextUid(), 58, 5420.0f, 4910.0f, 40.0f, 50.0f, true, 2));

    m_camX = 5200.0f;
    m_camY = 4970.0f;
    RebuildPreview(atlases);
    m_statusMsg = "NEW LEVEL READY - PRESS [F5] TO PLAYTEST";
    m_statusTimer = 2.4f;
}

void LevelEditor::RebuildPreview(SpriteAtlasManager& atlases) {
    m_previewRects.clear();
    m_previewToRawIdx.clear();
    int worldId = (int)GetWorldIdForLevel(GetThemeWorldLevel());
    m_previewRects.reserve(m_data.rects.size());
    m_previewToRawIdx.reserve(m_data.rects.size());
    for (size_t i = 0; i < m_data.rects.size(); ++i) {
        GameRect gr;
        gr.InitFromRaw(m_data.rects[i], worldId, atlases);
        if (m_canvasSkinEnabled) {
            gr.ApplyThemeSkin(m_themeIndex, atlases);
        } else {
            gr.ApplyCustomBoxFitIfNeeded(atlases);
        }
        m_previewRects.push_back(gr);
        m_previewToRawIdx.push_back((int)i);
    }
    // Stable sort preview indices by layer so draw order matches gameplay
    std::vector<size_t> order(m_previewRects.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        return m_previewRects[a].layer < m_previewRects[b].layer;
    });
    std::vector<GameRect> sortedR;
    std::vector<int> sortedMap;
    sortedR.reserve(order.size());
    sortedMap.reserve(order.size());
    for (size_t idx : order) {
        sortedR.push_back(std::move(m_previewRects[idx]));
        sortedMap.push_back(m_previewToRawIdx[idx]);
    }
    m_previewRects = std::move(sortedR);
    m_previewToRawIdx = std::move(sortedMap);
}

void LevelEditor::PushUndo() {
    if (m_undoStack.size() >= kMaxUndo) {
        m_undoStack.pop_front();
    }
    m_undoStack.push_back(m_data);
    m_redoStack.clear();
    m_dirty = true;
}

void LevelEditor::StartNewStarterWithUndo(SpriteAtlasManager& atlases) {
    LevelFileData prev = m_data;
    bool hadContent = !prev.rects.empty();
    InitStarterLevel(atlases);
    if (hadContent) {
        if (m_undoStack.size() >= kMaxUndo) m_undoStack.pop_front();
        m_undoStack.push_back(std::move(prev));
    }
}

void LevelEditor::ApplyLoadedLevelData(LevelFileData&& loaded, const std::string& managedPath,
                                         const std::string& filePath, int remixSourceLevel,
                                         int explicitThemeLevel, SpriteAtlasManager& atlases) {
    PushUndo();
    m_data = std::move(loaded);
    EnsureFooterDefaults();
    m_currentManagedFile = managedPath;
    m_currentFilePath = filePath;
    m_remixSourceLevel = remixSourceLevel;
    m_dirty = false;
    CancelActiveGesture();
    ClearSelection();
    m_nextUid = 1000;
    for (const auto& r : m_data.rects) {
        if (r.uid >= m_nextUid) m_nextUid = r.uid + 1;
    }
    ResolveThemeFromData(atlases, explicitThemeLevel);
    RebuildPreview(atlases);
    m_camX = (float)ReadFooterInt(m_data.footer, 56);
    m_camY = (float)ReadFooterInt(m_data.footer, 60);
}

void LevelEditor::Undo(SpriteAtlasManager& atlases) {
    if (m_undoStack.empty()) return;
    if (m_redoStack.size() >= kMaxUndo) m_redoStack.pop_front();
    m_redoStack.push_back(m_data);
    m_data = std::move(m_undoStack.back());
    m_undoStack.pop_back();
    m_nextUid = 1000;
    for (const auto& r : m_data.rects) {
        if (r.uid >= m_nextUid) m_nextUid = r.uid + 1;
    }
    CancelActiveGesture();
    ClearSelection();
    ResolveThemeFromData(atlases);
    RebuildPreview(atlases);
    m_statusMsg = "UNDO";
    m_statusTimer = 1.2f;
}

void LevelEditor::Redo(SpriteAtlasManager& atlases) {
    if (m_redoStack.empty()) return;
    if (m_undoStack.size() >= kMaxUndo) m_undoStack.pop_front();
    m_undoStack.push_back(m_data);
    m_data = std::move(m_redoStack.back());
    m_redoStack.pop_back();
    m_nextUid = 1000;
    for (const auto& r : m_data.rects) {
        if (r.uid >= m_nextUid) m_nextUid = r.uid + 1;
    }
    CancelActiveGesture();
    ClearSelection();
    ResolveThemeFromData(atlases);
    RebuildPreview(atlases);
    m_statusMsg = "REDO";
    m_statusTimer = 1.2f;
}

void LevelEditor::SyncSelectedIdx() {
    m_selectedIndices.erase(
        std::remove_if(m_selectedIndices.begin(), m_selectedIndices.end(),
                       [&](int idx) { return idx < 0 || idx >= (int)m_data.rects.size(); }),
        m_selectedIndices.end());
    m_selectedIdx = m_selectedIndices.empty() ? -1 : m_selectedIndices.back();
}

bool LevelEditor::IsSelected(int rawIdx) const {
    return std::find(m_selectedIndices.begin(), m_selectedIndices.end(), rawIdx) != m_selectedIndices.end();
}

void LevelEditor::ClearSelection() {
    m_selectedIndices.clear();
    m_selectedIdx = -1;
}

void LevelEditor::SelectSingle(int rawIdx) {
    m_selectedIndices.clear();
    if (rawIdx >= 0 && rawIdx < (int)m_data.rects.size()) {
        m_selectedIndices.push_back(rawIdx);
        m_selectedIdx = rawIdx;
    } else {
        m_selectedIdx = -1;
    }
}

void LevelEditor::ToggleSelection(int rawIdx) {
    if (rawIdx < 0 || rawIdx >= (int)m_data.rects.size()) return;
    auto it = std::find(m_selectedIndices.begin(), m_selectedIndices.end(), rawIdx);
    if (it != m_selectedIndices.end()) {
        m_selectedIndices.erase(it);
    } else {
        m_selectedIndices.push_back(rawIdx);
    }
    SyncSelectedIdx();
}

void LevelEditor::SelectBoxWorld(float x1, float y1, float x2, float y2, bool additive) {
    float minX = std::min(x1, x2), maxX = std::max(x1, x2);
    float minY = std::min(y1, y2), maxY = std::max(y1, y2);
    if (!additive) m_selectedIndices.clear();
    for (int i = 0; i < (int)m_data.rects.size(); ++i) {
        const auto& r = m_data.rects[(size_t)i];
        float rx1 = std::min(r.x1, r.x2), rx2 = std::max(r.x1, r.x2);
        float ry1 = std::min(r.y1, r.y2), ry2 = std::max(r.y1, r.y2);
        bool overlaps = (rx2 >= minX && rx1 <= maxX && ry2 >= minY && ry1 <= maxY);
        if (overlaps && !IsSelected(i)) {
            m_selectedIndices.push_back(i);
        }
    }
    SyncSelectedIdx();
    if (!m_selectedIndices.empty()) {
        m_statusMsg = "SELECTED " + std::to_string(m_selectedIndices.size()) + " OBJECTS";
        m_statusTimer = 1.6f;
    }
}

void LevelEditor::SelectAll() {
    m_selectedIndices.clear();
    for (int i = 0; i < (int)m_data.rects.size(); ++i) {
        m_selectedIndices.push_back(i);
    }
    SyncSelectedIdx();
    if (!m_selectedIndices.empty()) {
        m_statusMsg = "SELECTED ALL (" + std::to_string(m_selectedIndices.size()) + ")";
        m_statusTimer = 1.6f;
    }
}

float LevelEditor::SnapCoord(float v) const {
    if (m_gridSize <= 1) return std::round(v);
    return std::round(v / (float)m_gridSize) * (float)m_gridSize;
}

int LevelEditor::PickRectAtWorld(float wx, float wy) const {
    // Search front-to-back in draw layer order
    for (int i = (int)m_previewRects.size() - 1; i >= 0; --i) {
        const auto& r = m_previewRects[(size_t)i];
        if (wx >= r.x1 - 3.0f && wx <= r.x2 + 3.0f && wy >= r.y1 - 3.0f && wy <= r.y2 + 3.0f) {
            return m_previewToRawIdx[(size_t)i];
        }
    }
    return -1;
}

void LevelEditor::PlaceItemAt(float wx, float wy, SpriteAtlasManager& atlases) {
    int count = 0;
    GetTabItems(m_activeTab, count);
    if (m_activeItem < 0 || m_activeItem >= count) return;
    const EditorPaletteItem it = ResolveThemedPaletteItem(m_activeTab, m_activeItem, m_themeIndex);

    PushUndo();
    if (it.isSpawn) {
        int sx = (int)SnapCoord(wx);
        int sy = (int)SnapCoord(wy);
        WriteFooterInt(m_data.footer, 56, sx);
        WriteFooterInt(m_data.footer, 60, sy);
        m_statusMsg = "SPAWN MOVED";
        m_statusTimer = 1.4f;
        return;
    }

    float px = SnapCoord(wx - it.w * 0.5f);
    float py = SnapCoord(wy - it.h * 0.5f);
    if (it.isPortalPair) {
        RawGameRectData p1 = MakeRawRect(NextUid(), it.typeId, px, py, it.w, it.h, true, 1, it.animSpeed, 1.0f, it.param2);
        RawGameRectData p2 = MakeRawRect(NextUid(), it.typeId, px + 120.0f, py, it.w, it.h, true, 1, it.animSpeed, -1.0f, it.param2);
        m_data.rects.push_back(p1);
        m_data.rects.push_back(p2);
        SelectSingle((int)m_data.rects.size() - 1);
        m_statusMsg = "PLACED PAIRED PORTALS";
        m_statusTimer = 1.8f;
    } else {
        m_data.rects.push_back(MakePaletteRawRect(NextUid(), it, px, py));
        SelectSingle((int)m_data.rects.size() - 1);
    }
    RebuildPreview(atlases);
}

int LevelEditor::GetPaletteTabCount() { return kTabCount; }

int LevelEditor::GetPaletteItemCount(int tab) {
    int cnt = 0;
    GetTabItems(tab, cnt);
    return cnt;
}

int LevelEditor::GetPalettePageSize() { return kPalettePerPage; }

bool LevelEditor::ValidateAllPaletteItems(SpriteAtlasManager& atlases) const {
    for (int t = 0; t < kTabCount; ++t) {
        int cnt = 0;
        GetTabItems(t, cnt);
        if (cnt <= 0) return false;
        for (int ti = 0; ti < kThemeCount; ++ti) {
            for (int i = 0; i < cnt; ++i) {
                EditorPaletteItem it = ResolveThemedPaletteItem(t, i, ti);
                if (it.w < 10.0f || it.h < 10.0f) return false;
                if (it.typeId == 220) continue; // procedural firefly swarm
                if (!it.previewSprite || !it.previewSprite[0]) return false;
                int sw = 0, sh = 0;
                if (!atlases.GetSpriteSize(it.previewSprite, sw, sh) || sw <= 0 || sh <= 0) {
                    return false;
                }
            }
        }
    }
    return true;
}

void LevelEditor::SelectPaletteForPreview(int tab, int page, int localItem) {
    m_activeTab = std::max(0, std::min(kTabCount - 1, tab));
    int cnt = 0;
    GetTabItems(m_activeTab, cnt);
    int totalPages = std::max(1, (cnt + kPalettePerPage - 1) / kPalettePerPage);
    m_palettePage = std::max(0, std::min(totalPages - 1, page));
    int start = m_palettePage * kPalettePerPage;
    int end = std::min(cnt, start + kPalettePerPage);
    int idx = start + std::max(0, localItem);
    m_activeItem = (idx < end) ? idx : start;
    m_toolMode = 0;
    CancelActiveGesture();
}

void LevelEditor::PlacePaletteItemPublic(int tab, int item, float wx, float wy, SpriteAtlasManager& atlases) {
    m_activeTab = std::max(0, std::min(kTabCount - 1, tab));
    int cnt = 0;
    GetTabItems(m_activeTab, cnt);
    m_activeItem = std::max(0, std::min(std::max(0, cnt - 1), item));
    m_palettePage = m_activeItem / kPalettePerPage;
    PlaceItemAt(wx, wy, atlases);
}

bool LevelEditor::ResizeSelected(float dw, float dh, SpriteAtlasManager& atlases) {
    SyncSelectedIdx();
    if (m_selectedIndices.size() != 1) return false;
    auto& r = m_data.rects[(size_t)m_selectedIndices[0]];
    float curW = std::fabs(r.x2 - r.x1);
    float curH = std::fabs(r.y2 - r.y1);
    float newW = std::max(10.0f, std::min(400.0f, curW + dw));
    float newH = std::max(10.0f, std::min(400.0f, curH + dh));
    if (std::fabs(newW - curW) < 0.01f && std::fabs(newH - curH) < 0.01f) return false;
    PushUndo();
    float minX = std::min(r.x1, r.x2);
    float minY = std::min(r.y1, r.y2);
    r.x1 = minX; r.x2 = minX + newW;
    r.y1 = minY; r.y2 = minY + newH;
    RebuildPreview(atlases);
    return true;
}

void LevelEditor::DeleteSelected(SpriteAtlasManager& atlases) {
    SyncSelectedIdx();
    if (m_selectedIndices.empty()) return;
    PushUndo();
    std::vector<int> sorted = m_selectedIndices;
    std::sort(sorted.begin(), sorted.end(), std::greater<int>());
    std::unordered_set<int> deletedUids;
    for (int idx : sorted) {
        if (idx >= 0 && idx < (int)m_data.rects.size()) {
            if (m_data.rects[(size_t)idx].uid != 0) deletedUids.insert(m_data.rects[(size_t)idx].uid);
            m_data.rects.erase(m_data.rects.begin() + idx);
        }
    }
    if (!deletedUids.empty()) {
        for (auto& surv : m_data.rects) {
            if (surv.parentUid != 0 && deletedUids.count(surv.parentUid)) {
                surv.parentUid = 0;
            }
        }
    }
    int n = (int)sorted.size();
    m_pickingParent = false;
    ClearSelection();
    RebuildPreview(atlases);
    m_statusMsg = (n == 1) ? "DELETED OBJECT" : ("DELETED " + std::to_string(n) + " OBJECTS");
    m_statusTimer = 1.6f;
}

void LevelEditor::CloneSelected(SpriteAtlasManager& atlases) {
    SyncSelectedIdx();
    if (m_selectedIndices.empty()) return;
    PushUndo();
    std::vector<int> sorted = m_selectedIndices;
    std::sort(sorted.begin(), sorted.end()); // preserve paired portal adjacency
    float dx = (float)std::max(20, m_gridSize);
    std::vector<int> newSel;
    newSel.reserve(sorted.size());
    std::unordered_map<int, int> uidMap;
    for (int idx : sorted) {
        if (idx < 0 || idx >= (int)m_data.rects.size()) continue;
        RawGameRectData copy = m_data.rects[(size_t)idx];
        int oldUid = copy.uid;
        copy.uid = NextUid();
        if (oldUid != 0) uidMap[oldUid] = copy.uid;
        copy.x1 += dx; copy.x2 += dx;
        m_data.rects.push_back(copy);
        newSel.push_back((int)m_data.rects.size() - 1);
    }
    for (int ni : newSel) {
        auto& cr = m_data.rects[(size_t)ni];
        if (cr.parentUid != 0) {
            auto it = uidMap.find(cr.parentUid);
            if (it != uidMap.end()) cr.parentUid = it->second;
        }
    }
    m_selectedIndices = std::move(newSel);
    SyncSelectedIdx();
    RebuildPreview(atlases);
    int n = (int)m_selectedIndices.size();
    m_statusMsg = (n == 1) ? "CLONED OBJECT" : ("CLONED " + std::to_string(n) + " OBJECTS");
    m_statusTimer = 1.6f;
}

void LevelEditor::SetZoom(float z) {
    m_zoom = std::max(kMinEditorZoom, std::min(kMaxEditorZoom, z));
}

void LevelEditor::ZoomAtScreenPos(float factor, float screenX, float screenY) {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    float oldZoom = m_zoom;
    float newZoom = std::max(kMinEditorZoom, std::min(kMaxEditorZoom, oldZoom * factor));
    if (std::fabs(newZoom - oldZoom) < 1e-4f) return;
    float oldViewW = baseW / oldZoom;
    float oldViewH = baseH / oldZoom;
    float wx = (m_camX - oldViewW * 0.5f) + screenX / oldZoom;
    float wy = (m_camY - oldViewH * 0.5f) + screenY / oldZoom;
    m_zoom = newZoom;
    float newViewW = baseW / newZoom;
    float newViewH = baseH / newZoom;
    m_camX = wx - screenX / newZoom + newViewW * 0.5f;
    m_camY = wy - screenY / newZoom + newViewH * 0.5f;
    int pct = (int)std::round(m_zoom / kDefaultEditorZoom * 100.0f);
    m_statusMsg = "ZOOM " + std::to_string(pct) + "%";
    m_statusTimer = 1.0f;
}

bool LevelEditor::ConsumePlaytestSpawnOverride(float& outX, float& outY) {
    if (!m_hasPlaytestSpawnOverride) return false;
    outX = m_playtestSpawnX;
    outY = m_playtestSpawnY;
    m_hasPlaytestSpawnOverride = false;
    return true;
}

void LevelEditor::SetPlaytestSpawnOverrideForTest(float wx, float wy) {
    m_hasPlaytestSpawnOverride = true;
    m_playtestSpawnX = wx;
    m_playtestSpawnY = wy;
}

int LevelEditor::FindRawIndexByUid(int uid) const {
    if (uid == 0) return -1;
    for (size_t i = 0; i < m_data.rects.size(); ++i) {
        if (m_data.rects[i].uid == uid) return (int)i;
    }
    return -1;
}

bool LevelEditor::WouldCreateParentCycle(int childUid, int candidateParentUid) const {
    if (childUid == 0 || candidateParentUid == 0) return false;
    if (childUid == candidateParentUid) return true;
    int cur = candidateParentUid;
    for (int hop = 0; hop < 64 && cur != 0; ++hop) {
        int idx = FindRawIndexByUid(cur);
        if (idx < 0) return false;
        int p = m_data.rects[(size_t)idx].parentUid;
        if (p == childUid) return true;
        cur = p;
    }
    return false;
}

bool LevelEditor::LinkParent(int childRawIdx, int parentRawIdx, SpriteAtlasManager& atlases) {
    if (childRawIdx < 0 || childRawIdx >= (int)m_data.rects.size()) return false;
    if (parentRawIdx < 0 || parentRawIdx >= (int)m_data.rects.size()) return false;
    if (childRawIdx == parentRawIdx) {
        m_statusMsg = "CANNOT LINK SELF";
        m_statusTimer = 1.8f;
        return false;
    }
    if (m_data.rects[(size_t)childRawIdx].uid == 0) m_data.rects[(size_t)childRawIdx].uid = NextUid();
    if (m_data.rects[(size_t)parentRawIdx].uid == 0) m_data.rects[(size_t)parentRawIdx].uid = NextUid();
    int childUid = m_data.rects[(size_t)childRawIdx].uid;
    int parentUid = m_data.rects[(size_t)parentRawIdx].uid;
    if (WouldCreateParentCycle(childUid, parentUid)) {
        m_statusMsg = "CYCLE DETECTED";
        m_statusTimer = 1.8f;
        return false;
    }
    PushUndo();
    m_data.rects[(size_t)childRawIdx].parentUid = parentUid;
    RebuildPreview(atlases);
    m_statusMsg = "LINKED TO PARENT";
    m_statusTimer = 1.8f;
    return true;
}

bool LevelEditor::UnlinkParent(int childRawIdx, SpriteAtlasManager& atlases) {
    if (childRawIdx < 0 || childRawIdx >= (int)m_data.rects.size()) return false;
    if (m_data.rects[(size_t)childRawIdx].parentUid == 0) return false;
    PushUndo();
    m_data.rects[(size_t)childRawIdx].parentUid = 0;
    RebuildPreview(atlases);
    m_statusMsg = "UNLINKED PARENT";
    m_statusTimer = 1.5f;
    return true;
}

void LevelEditor::SelectIndexForTest(int rawIdx) {
    if (rawIdx >= 0 && rawIdx < (int)m_data.rects.size()) {
        SelectSingle(rawIdx);
    } else {
        ClearSelection();
    }
}

int LevelEditor::CountDirectChildren(int rawIdx) const {
    if (rawIdx < 0 || rawIdx >= (int)m_data.rects.size()) return 0;
    int uid = m_data.rects[(size_t)rawIdx].uid;
    if (uid == 0) return 0;
    int cnt = 0;
    for (const auto& r : m_data.rects) {
        if (r.parentUid == uid) cnt++;
    }
    return cnt;
}

void LevelEditor::CollectRelatedBindings(std::vector<int>& outAncestors, std::vector<int>& outDescendants) const {
    outAncestors.clear();
    outDescendants.clear();
    if (m_selectedIndices.empty()) return;

    std::unordered_set<int> selSet(m_selectedIndices.begin(), m_selectedIndices.end());
    std::unordered_set<int> ancSeen;
    std::unordered_set<int> descSeen;

    // Walk upward parent chain up to 64 hops from each selected rect
    for (int si : m_selectedIndices) {
        if (si < 0 || si >= (int)m_data.rects.size()) continue;
        int curParUid = m_data.rects[(size_t)si].parentUid;
        for (int hop = 0; hop < 64 && curParUid != 0; ++hop) {
            int pIdx = FindRawIndexByUid(curParUid);
            if (pIdx < 0) break;
            if (!selSet.count(pIdx) && ancSeen.insert(pIdx).second) {
                outAncestors.push_back(pIdx);
            }
            curParUid = m_data.rects[(size_t)pIdx].parentUid;
        }
    }

    // Walk downward children iteratively up to 8 hops from each selected rect
    std::vector<int> frontier;
    for (int si : m_selectedIndices) {
        if (si >= 0 && si < (int)m_data.rects.size()) frontier.push_back(si);
    }
    for (int depth = 0; depth < 8 && !frontier.empty(); ++depth) {
        std::vector<int> next;
        for (int fi : frontier) {
            int fUid = m_data.rects[(size_t)fi].uid;
            if (fUid == 0) continue;
            for (int i = 0; i < (int)m_data.rects.size(); ++i) {
                if (m_data.rects[(size_t)i].parentUid == fUid) {
                    if (!selSet.count(i) && descSeen.insert(i).second) {
                        outDescendants.push_back(i);
                        next.push_back(i);
                    } else if (selSet.count(i) && descSeen.insert(i).second) {
                        next.push_back(i);
                    }
                }
            }
        }
        frontier = std::move(next);
    }
}

void LevelEditor::SelectFamily(int rawIdx) {
    if (rawIdx < 0 || rawIdx >= (int)m_data.rects.size()) return;
    SelectSingle(rawIdx);
    std::vector<int> anc, desc;
    CollectRelatedBindings(anc, desc);
    for (int ai : anc) {
        if (!IsSelected(ai)) m_selectedIndices.push_back(ai);
    }
    for (int di : desc) {
        if (!IsSelected(di)) m_selectedIndices.push_back(di);
    }
    SyncSelectedIdx();
    m_statusMsg = "SELECTED BINDING GROUP";
    m_statusTimer = 1.6f;
}

void LevelEditor::GetRelatedBindingCountsForTest(int& outAncestors, int& outDescendants) const {
    std::vector<int> anc, desc;
    CollectRelatedBindings(anc, desc);
    outAncestors = (int)anc.size();
    outDescendants = (int)desc.size();
}

bool LevelEditor::SetSelectedVisualPropsForTest(int layer, bool passable, int r, int g, int b, int a, SpriteAtlasManager& atlases) {
    SyncSelectedIdx();
    if (m_selectedIndices.size() != 1) return false;
    PushUndo();
    auto& rect = m_data.rects[(size_t)m_selectedIndices[0]];
    rect.layer = std::max(-5, std::min(20, layer));
    rect.isPassable = passable ? 1 : 0;
    rect.colorR = std::max(0, std::min(255, r));
    rect.colorG = std::max(0, std::min(255, g));
    rect.colorB = std::max(0, std::min(255, b));
    rect.colorA = std::max(0, std::min(255, a));
    RebuildPreview(atlases);
    return true;
}

void LevelEditor::FlipSelected(SpriteAtlasManager& atlases) {
    SyncSelectedIdx();
    if (m_selectedIndices.empty()) return;
    PushUndo();
    if (m_selectedIndices.size() == 1) {
        auto& r = m_data.rects[(size_t)m_selectedIndices[0]];
        r.flipX = r.flipX ? 0 : 1;
        if (std::fabs(r.moveVelX) > 0.001f) r.moveVelX = -r.moveVelX;
        if (r.typeId == 183 || r.typeId == 206 || r.typeId == 441 || r.typeId == 494 || r.typeId == 651 || r.typeId == 739) {
            r.aimAngle = WrapAimAngle(3.1415926f - r.aimAngle);
        }
        m_statusMsg = "FLIPPED OBJECT";
    } else {
        float minX = 1e9f, maxX = -1e9f;
        for (int idx : m_selectedIndices) {
            const auto& r = m_data.rects[(size_t)idx];
            float rx1 = std::min(r.x1, r.x2), rx2 = std::max(r.x1, r.x2);
            if (rx1 < minX) minX = rx1;
            if (rx2 > maxX) maxX = rx2;
        }
        float midX = (minX + maxX) * 0.5f;
        for (int idx : m_selectedIndices) {
            auto& r = m_data.rects[(size_t)idx];
            float rx1 = std::min(r.x1, r.x2), rx2 = std::max(r.x1, r.x2);
            float rw = rx2 - rx1;
            float nx1 = 2.0f * midX - rx2;
            r.x1 = nx1;
            r.x2 = nx1 + rw;
            r.flipX = r.flipX ? 0 : 1;
            if (std::fabs(r.moveVelX) > 0.001f) r.moveVelX = -r.moveVelX;
            if (r.typeId == 183 || r.typeId == 206 || r.typeId == 441 || r.typeId == 494 || r.typeId == 651 || r.typeId == 739) {
                r.aimAngle = WrapAimAngle(3.1415926f - r.aimAngle);
            }
        }
        m_statusMsg = "FLIPPED " + std::to_string(m_selectedIndices.size()) + " OBJECTS";
    }
    m_statusTimer = 1.6f;
    RebuildPreview(atlases);
}

void LevelEditor::ClearCanvas(SpriteAtlasManager& atlases) {
    CancelActiveGesture();
    if (m_data.rects.empty()) return;
    PushUndo();
    m_data.rects.clear();
    ClearSelection();
    RebuildPreview(atlases);
    m_statusMsg = "CANVAS CLEARED (CTRL+Z UNDO)";
    m_statusTimer = 2.4f;
}

bool LevelEditor::LoadFromFile(const std::string& path, SpriteAtlasManager& atlases) {
    LevelFileData loaded;
    if (!LevelLoader::LoadLevelFromPath(path, GetThemeWorldLevel(), loaded)) {
        m_statusMsg = "LOAD FAILED";
        m_statusTimer = 2.4f;
        return false;
    }
    ApplyLoadedLevelData(std::move(loaded), m_currentManagedFile, path, m_remixSourceLevel, -1, atlases);
    m_statusMsg = "IMPORTED LEVEL SUCCESSFULLY";
    m_statusTimer = 2.2f;
    return true;
}

bool LevelEditor::SaveToFile(const std::string& path) {
    if (!LevelLoader::SaveLevelToPath(path, m_data)) {
        m_statusMsg = "EXPORT FAILED";
        m_statusTimer = 2.4f;
        return false;
    }
    m_currentFilePath = path;
    m_statusMsg = "EXPORTED: " + ExtractFileName(path);
    m_statusTimer = 2.6f;
    return true;
}

bool LevelEditor::LoadOfficialTemplate(int levelId, SpriteAtlasManager& atlases) {
    std::string p = m_assetsRoot + "/levels/level" + std::to_string(levelId) + ".txt";
    LevelFileData loaded;
    if (!LevelLoader::LoadLevelFromPath(p, GetThemeWorldLevel(), loaded)) {
        m_statusMsg = "LOAD FAILED";
        m_statusTimer = 2.4f;
        return false;
    }
    m_templateLevelId = levelId;
    ApplyLoadedLevelData(std::move(loaded), "", "", levelId, levelId, atlases);
    m_statusMsg = "TEMPLATE: LVL " + std::to_string(levelId);
    m_statusTimer = 2.2f;
    return true;
}

void LevelEditor::UpdateLibraryModal(float dt, SpriteAtlasManager& atlases, bool& outPlaytest) {
    if (m_confirmDeleteTimer > 0.0f) {
        m_confirmDeleteTimer -= dt;
        if (m_confirmDeleteTimer <= 0.0f) {
            m_confirmDeleteTimer = 0.0f;
            m_confirmDeleteIdx = -1;
        }
    }

    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float mw = 436.0f;
    const float mh = 268.0f;
    const float px = (baseW - mw) * 0.5f;
    const float py = (baseH - mh) * 0.5f;

    std::string typed = WinPlatform::PopTypedText();

    if (m_renaming) {
        for (char ch : typed) {
            if (ch == '\b') {
                if (!m_renameBuf.empty()) m_renameBuf.pop_back();
            } else if (m_renameBuf.size() < 24 &&
                       (std::isalnum((unsigned char)ch) || ch == '_' || ch == '-' || ch == ' ')) {
                m_renameBuf.push_back(ch);
            }
        }
        if (WinPlatform::WasKeyPressed(VK_ESCAPE)) {
            m_renaming = false;
            m_renameIdx = -1;
            m_renameBuf.clear();
            return;
        }
        if (WinPlatform::WasKeyPressed(VK_RETURN)) {
            int idx = m_renameIdx;
            std::string name = m_renameBuf;
            m_renaming = false;
            m_renameIdx = -1;
            m_renameBuf.clear();
            RenameLibraryEntry(idx, name);
            return;
        }
        if (WinPlatform::WasMousePressed(0)) {
            float mx = 0.0f, my = 0.0f;
            WinPlatform::GetMousePos(mx, my);
            if (!HitRect(mx, my, px, py, mw, mh) || HitRect(mx, my, px + mw - 26.0f, py + 6.0f, 20.0f, 20.0f)) {
                m_renaming = false;
                m_renameIdx = -1;
                m_renameBuf.clear();
            }
        }
        return;
    }

    const auto& gp = WinPlatform::GetGamepad();
    if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed('L') ||
        WinPlatform::WasKeyPressed(VK_TAB) || gp.backPressed) {
        SetLibraryOpen(false);
        return;
    }

    const int visibleRows = 6;
    const int n = (int)m_library.size();
    float wheel = WinPlatform::GetMouseWheelDelta();
    if (std::fabs(wheel) > 0.1f && n > 0) {
        int dir = (wheel < 0.0f) ? 1 : -1;
        m_libCursor = std::max(0, std::min(n - 1, m_libCursor + dir));
        EnsureLibCursorVisible();
        m_confirmDeleteIdx = -1;
    }
    if ((WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed) && n > 0) {
        m_libCursor = std::max(0, m_libCursor - 1);
        EnsureLibCursorVisible();
        m_confirmDeleteIdx = -1;
    }
    if ((WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed) && n > 0) {
        m_libCursor = std::min(n - 1, m_libCursor + 1);
        EnsureLibCursorVisible();
        m_confirmDeleteIdx = -1;
    }
    if ((WinPlatform::WasKeyPressed(VK_RETURN) || gp.jumpPressed) && n > 0) {
        if (LoadManagedLevel(m_libCursor, atlases)) SetLibraryOpen(false);
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_DELETE) && n > 0) {
        if (m_confirmDeleteIdx == m_libCursor) {
            DeleteLibraryEntry(m_libCursor);
        } else {
            m_confirmDeleteIdx = m_libCursor;
            m_confirmDeleteTimer = 3.0f;
            m_statusMsg = "PRESS DELETE AGAIN TO REMOVE";
            m_statusTimer = 2.2f;
        }
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_F2) && n > 0) {
        m_renaming = true;
        m_renameIdx = m_libCursor;
        m_renameBuf = m_library[(size_t)m_libCursor].name;
        m_confirmDeleteIdx = -1;
        WinPlatform::PopTypedText();
        return;
    }

    if (!WinPlatform::WasMousePressed(0)) return;
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);

    // Click outside modal closes it
    if (!HitRect(mx, my, px, py, mw, mh)) {
        SetLibraryOpen(false);
        return;
    }

    // Header buttons: TMPL, + NEW, IMPORT, X
    if (HitRect(mx, my, px + mw - 178.0f, py + 6.0f, 44.0f, 20.0f)) {
        SetTemplateOpen(true);
        return;
    }
    if (HitRect(mx, my, px + mw - 130.0f, py + 6.0f, 46.0f, 20.0f)) {
        StartNewStarterWithUndo(atlases);
        SetLibraryOpen(false);
        return;
    }
    if (HitRect(mx, my, px + mw - 80.0f, py + 6.0f, 50.0f, 20.0f)) {
        std::string inPath;
        if (WinPlatform::OpenFileDialog("Import Level to Library",
                                        "Mini Dash Level (*.mdlvl;*.txt)\0*.mdlvl;*.txt\0All Files (*.*)\0*.*\0",
                                        inPath)) {
            ImportExternalFile(inPath, atlases);
        }
        return;
    }
    if (HitRect(mx, my, px + mw - 26.0f, py + 6.0f, 20.0f, 20.0f)) {
        SetLibraryOpen(false);
        return;
    }

    // List rows
    for (int r = 0; r < visibleRows; ++r) {
        int idx = m_libScroll + r;
        if (idx >= n) break;
        float ry = py + 34.0f + r * 28.0f;
        if (HitRect(mx, my, px + 8.0f, ry, mw - 24.0f, 25.0f)) {
            double now = WinPlatform::GetTimeSeconds();
            if (idx == m_lastLibClickIdx && (now - m_lastLibClickTime) < 0.35) {
                if (LoadManagedLevel(idx, atlases)) SetLibraryOpen(false);
                m_lastLibClickIdx = -1;
                return;
            }
            m_libCursor = idx;
            m_lastLibClickIdx = idx;
            m_lastLibClickTime = now;
            if (m_confirmDeleteIdx != idx) m_confirmDeleteIdx = -1;
            return;
        }
    }

    // Bottom 6 action buttons (total 420px across 436px panel)
    const float by = py + 210.0f;
    float bx = px + 8.0f;
    auto actBtn = [&](float w) -> bool {
        bool hit = HitRect(mx, my, bx, by, w, 24.0f);
        bx += w + 4.0f;
        return hit;
    };
    if (actBtn(64.0f) && n > 0) {
        if (LoadManagedLevel(m_libCursor, atlases)) SetLibraryOpen(false);
    } else if (actBtn(64.0f) && n > 0) {
        if (LoadManagedLevel(m_libCursor, atlases)) {
            SetLibraryOpen(false);
            outPlaytest = true;
        }
    } else if (actBtn(68.0f) && n > 0) {
        m_renaming = true;
        m_renameIdx = m_libCursor;
        m_renameBuf = m_library[(size_t)m_libCursor].name;
        m_confirmDeleteIdx = -1;
        WinPlatform::PopTypedText();
    } else if (actBtn(62.0f) && n > 0) {
        CloneLibraryEntry(m_libCursor);
    } else if (actBtn(68.0f) && n > 0) {
        const auto entry = m_library[(size_t)m_libCursor];
        std::string outPath;
        if (WinPlatform::SaveFileDialog("Export Mini Dash Level",
                                        "Mini Dash Level (*.mdlvl)\0*.mdlvl\0Level Binary (*.txt)\0*.txt\0",
                                        "mdlvl", (entry.name + ".mdlvl").c_str(), outPath)) {
            LevelFileData tmp;
            if (LevelLoader::LoadLevelFromPath(entry.fullPath, GetThemeWorldLevel(), tmp) &&
                LevelLoader::SaveLevelToPath(outPath, tmp)) {
                m_statusMsg = "EXPORTED: " + ToUpperAscii(ExtractFileName(outPath));
                m_statusTimer = 2.4f;
            } else {
                m_statusMsg = "EXPORT FAILED";
                m_statusTimer = 2.4f;
            }
        }
    } else if (actBtn(74.0f) && n > 0) {
        if (m_confirmDeleteIdx == m_libCursor) {
            DeleteLibraryEntry(m_libCursor);
        } else {
            m_confirmDeleteIdx = m_libCursor;
            m_confirmDeleteTimer = 3.0f;
            m_statusMsg = "CLICK DELETE AGAIN TO REMOVE";
            m_statusTimer = 2.2f;
        }
    }
}

void LevelEditor::DrawLibraryModal(const HgeFont& font) {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float mw = 436.0f;
    const float mh = 268.0f;
    const float px = (baseW - mw) * 0.5f;
    const float py = (baseH - mh) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_animTime * 5.2f);

    WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, baseH,
                                  {0.01f, 0.02f, 0.06f, 0.72f}, {0.0f, 0.0f, 0.02f, 0.80f});
    DrawEdPanel(px, py, mw, mh,
                {0.07f, 0.12f, 0.22f, 0.98f}, {0.04f, 0.07f, 0.14f, 0.98f},
                {0.38f, 0.84f, 1.0f, 0.96f}, 4.5f, true);
    WinPlatform::DrawGradientQuad(px, py, mw, 31.0f,
                                  UiTheme::MapSurface({0.12f, 0.22f, 0.38f, 0.98f}), UiTheme::MapSurface({0.07f, 0.13f, 0.24f, 0.98f}));
    WinPlatform::DrawQuad(px, py, mw, 1.0f, {1.0f, 1.0f, 1.0f, 0.24f * UiTheme::GetGlossScale()});
    DrawEdSplitHairline(px, py + 30.0f, mw, 1.5f,
                        {0.24f, 0.76f, 0.98f, 0.32f}, {1.0f, 0.88f, 0.34f, 0.90f});

    char hdr[64];
    std::snprintf(hdr, sizeof(hdr), Loc::L("CUSTOM LEVELS (%d)", "自制关卡库 (%d)"), (int)m_library.size());
    DrawEdLeftInBox(font, px, py, 158.0f, 31.0f, hdr, 0.29f, {1.0f, 0.92f, 0.36f, 1.0f}, 10.0f, 2.0f, 3.0f);
    std::string dirTag = m_managedDir;
    for (char& ch : dirTag) {
        if (ch == '\\') ch = '/';
    }
    size_t lastSlash = dirTag.find_last_of('/');
    if (lastSlash != std::string::npos) {
        size_t prevSlash = (lastSlash > 0) ? dirTag.find_last_of('/', lastSlash - 1) : std::string::npos;
        dirTag = (prevSlash != std::string::npos) ? dirTag.substr(prevSlash + 1) : dirTag.substr(lastSlash + 1);
    }
    dirTag += "/";
    if (dirTag.size() > 18) dirTag = dirTag.substr(dirTag.size() - 18);
    DrawEdRecessedBox(px + 160.0f, py + 7.0f, 94.0f, 18.0f,
                      {0.04f, 0.07f, 0.14f, 0.92f}, {0.28f, 0.48f, 0.72f, 0.65f});
    DrawEdCenteredInBox(font, px + 160.0f, py + 7.0f, 94.0f, 18.0f, dirTag, 0.205f,
                        {0.68f, 0.84f, 0.96f, 1.0f}, 6.0f, 2.0f);

    DrawEdButton(px + mw - 178.0f, py + 6.0f, 44.0f, 20.0f,
                 {0.46f, 0.44f, 0.16f, 0.98f}, {0.28f, 0.26f, 0.08f, 0.98f},
                 {0.86f, 0.84f, 0.36f, 0.96f}, false, 1.5f);
    DrawEdCenteredInBox(font, px + mw - 178.0f, py + 6.0f, 44.0f, 20.0f, Loc::L("TMPL", "模板"), 0.24f, {1.0f, 0.98f, 0.72f, 1.0f}, 4.0f, 2.0f);

    DrawEdButton(px + mw - 130.0f, py + 6.0f, 46.0f, 20.0f,
                 {0.20f, 0.68f, 0.38f, 0.98f}, {0.10f, 0.40f, 0.20f, 0.98f},
                 {0.48f, 0.96f, 0.58f, 0.96f}, false, 1.5f);
    DrawEdCenteredInBox(font, px + mw - 130.0f, py + 6.0f, 46.0f, 20.0f, Loc::L("+ NEW", "+ 新建"), 0.24f, {1, 1, 1, 1}, 4.0f, 2.0f);

    DrawEdButton(px + mw - 80.0f, py + 6.0f, 50.0f, 20.0f,
                 {0.22f, 0.54f, 0.80f, 0.98f}, {0.12f, 0.30f, 0.52f, 0.98f},
                 {0.46f, 0.82f, 1.0f, 0.96f}, false, 1.5f);
    DrawEdCenteredInBox(font, px + mw - 80.0f, py + 6.0f, 50.0f, 20.0f, Loc::L("IMPORT", "导入"), 0.24f, {1, 1, 1, 1}, 4.0f, 2.0f);

    DrawEdButton(px + mw - 26.0f, py + 6.0f, 20.0f, 20.0f,
                 {0.72f, 0.22f, 0.26f, 0.98f}, {0.42f, 0.10f, 0.14f, 0.98f},
                 {0.96f, 0.44f, 0.48f, 0.96f}, false, 1.5f);
    DrawEdCenteredInBox(font, px + mw - 26.0f, py + 6.0f, 20.0f, 20.0f, "X", 0.265f, {1, 1, 1, 1}, 2.0f, 2.0f);

    const int visibleRows = 6;
    const int n = (int)m_library.size();
    const std::string curCanon = m_currentManagedFile.empty() ? std::string() : CanonicalPathLower(m_currentManagedFile);

    if (n == 0) {
        DrawEdRecessedBox(px + 14.0f, py + 46.0f, mw - 28.0f, 148.0f,
                          {0.04f, 0.07f, 0.14f, 0.88f}, {0.26f, 0.42f, 0.64f, 0.68f});
        DrawEdCenteredInBox(font, px + 14.0f, py + 94.0f, mw - 28.0f, 24.0f,
                            Loc::L("NO SAVED CUSTOM LEVELS YET", "暂无保存的自制关卡"), 0.30f, {0.82f, 0.90f, 0.98f, 1.0f}, 16.0f, 2.0f);
        DrawEdCenteredInBox(font, px + 14.0f, py + 124.0f, mw - 28.0f, 20.0f,
                            Loc::L("CLICK [SAVE] OR [IMPORT] TO BUILD YOUR LIBRARY", "点击 [保存] 或 [导入] 开始建立你的关卡库"), 0.235f,
                            {0.58f, 0.76f, 0.92f, 1.0f}, 16.0f, 2.0f);
    } else {
        for (int r = 0; r < visibleRows; ++r) {
            int idx = m_libScroll + r;
            if (idx >= n) break;
            const auto& entry = m_library[(size_t)idx];
            float ry = py + 34.0f + r * 28.0f;
            bool sel = (idx == m_libCursor);
            bool active = (!curCanon.empty() && CanonicalPathLower(entry.fullPath) == curCanon);
            if (sel) {
                DrawEdButton(px + 8.0f, ry, mw - 24.0f, 25.0f,
                             {0.24f, 0.44f, 0.72f, 0.97f}, {0.13f, 0.26f, 0.48f, 0.97f},
                             {1.0f, 0.84f + 0.12f * pulse, 0.24f, 1.0f}, true, 1.5f);
                WinPlatform::DrawQuad(px + 10.0f, ry + 3.0f, 2.5f, 19.0f, UiTheme::MapBorder({1.0f, 0.90f, 0.28f, 0.96f}, true));
            } else if (active) {
                DrawEdButton(px + 8.0f, ry, mw - 24.0f, 25.0f,
                             {0.15f, 0.31f, 0.29f, 0.95f}, {0.09f, 0.19f, 0.19f, 0.95f},
                             {0.36f, 0.84f, 0.58f, 0.85f}, false, 1.0f);
            } else {
                DrawEdButton(px + 8.0f, ry, mw - 24.0f, 25.0f,
                             {0.12f, 0.17f, 0.28f, 0.93f}, {0.08f, 0.11f, 0.19f, 0.93f},
                             {0.26f, 0.38f, 0.58f, 0.72f}, false, 1.0f);
            }

            if (m_renaming && idx == m_renameIdx) {
                std::string cursor = (std::fmod(m_animTime, 0.8f) < 0.4f) ? "_" : "";
                std::string disp = m_renameBuf + cursor;
                DrawEdRecessedBox(px + 12.0f, ry + 3.0f, 198.0f, 19.0f,
                                  {0.03f, 0.06f, 0.13f, 0.98f}, {0.38f, 0.94f, 1.0f, 1.0f});
                DrawEdLeftInBox(font, px + 12.0f, ry + 3.0f, 198.0f, 19.0f, disp, 0.245f, {1.0f, 0.98f, 0.55f, 1.0f}, 5.0f, 4.0f, 2.0f);
            } else {
                std::string nameDisp = ToUpperAscii(entry.name);
                const float maxNameW = active ? 148.0f : 192.0f;
                const float nameSc = FitEdFontScale(font, nameDisp, 0.265f, maxNameW, 21.0f);
                if (font.GetStringWidth(nameDisp, nameSc) > maxNameW) {
                    while (nameDisp.size() > 1 && font.GetStringWidth(nameDisp + ".", nameSc) > maxNameW) {
                        nameDisp.pop_back();
                    }
                    nameDisp.push_back('.');
                }
                DrawEdLeftInBox(font, px + 12.0f, ry, active ? 156.0f : 200.0f, 25.0f, nameDisp, 0.265f,
                                sel ? Color4{1.0f, 0.96f, 0.52f, 1.0f} : Color4{0.94f, 0.96f, 1.0f, 1.0f}, 4.0f, 2.0f, 2.0f);
                if (active) {
                    DrawEdButton(px + 170.0f, ry + 4.5f, 36.0f, 16.0f,
                                 {0.18f, 0.62f, 0.36f, 0.96f}, {0.09f, 0.38f, 0.20f, 0.96f},
                                 {0.46f, 0.98f, 0.62f, 0.95f}, false, 0.0f);
                    DrawEdCenteredInBox(font, px + 170.0f, ry + 4.5f, 36.0f, 16.0f, Loc::L("ACT", "当前"), 0.21f,
                                        {0.92f, 1.0f, 0.94f, 1.0f}, 3.0f, 1.5f);
                }
            }

            char meta[64];
            std::snprintf(meta, sizeof(meta), Loc::L("[%s] %d OBJ  M:%d", "[%s] %d 物体  蘑菇:%d"),
                          GetThemeDisplayLabel(entry.themeIndex), entry.objectCount, entry.mushrooms);
            DrawEdLeftInBox(font, px + 210.0f, ry, 136.0f, 25.0f, meta, 0.22f, {0.78f, 0.88f, 0.98f, 1.0f}, 3.0f, 2.0f, 2.0f);

            if (entry.hasExitDoor) {
                DrawEdButton(px + 350.0f, ry + 4.5f, 64.0f, 16.0f,
                             {0.18f, 0.60f, 0.34f, 0.96f}, {0.09f, 0.36f, 0.18f, 0.96f},
                             {0.44f, 1.0f, 0.56f, 0.95f}, false, 0.0f);
                DrawEdCenteredInBox(font, px + 350.0f, ry + 4.5f, 64.0f, 16.0f, Loc::L("HAS EXIT", "含终点门"), 0.215f,
                                    {0.92f, 1.0f, 0.94f, 1.0f}, 4.0f, 1.5f);
            } else {
                DrawEdButton(px + 350.0f, ry + 4.5f, 64.0f, 16.0f,
                             {0.58f, 0.34f, 0.10f, 0.96f}, {0.36f, 0.19f, 0.05f, 0.96f},
                             {1.0f, 0.74f, 0.30f, 0.95f}, false, 0.0f);
                DrawEdCenteredInBox(font, px + 350.0f, ry + 4.5f, 64.0f, 16.0f, Loc::L("NO EXIT", "无终点门"), 0.215f,
                                    {1.0f, 0.94f, 0.70f, 1.0f}, 4.0f, 1.5f);
            }
        }

        if (n > visibleRows) {
            float sbX = px + mw - 12.0f;
            float sbY = py + 34.0f;
            float sbH = (float)visibleRows * 28.0f - 3.0f;
            DrawEdRecessedBox(sbX, sbY, 6.0f, sbH,
                              {0.03f, 0.06f, 0.12f, 0.94f}, {0.22f, 0.36f, 0.54f, 0.72f});
            float thumbH = std::max(18.0f, sbH * ((float)visibleRows / (float)n));
            float maxScroll = (float)(n - visibleRows);
            float thumbY = sbY + (sbH - thumbH) * ((float)m_libScroll / std::max(1.0f, maxScroll));
            WinPlatform::DrawGradientQuad(sbX + 1.0f, thumbY + 1.0f, 4.0f, std::max(2.0f, thumbH - 2.0f),
                                          UiTheme::MapAccentFill({0.54f, 0.88f, 1.0f, 0.96f}), UiTheme::MapAccentFill({0.24f, 0.58f, 0.86f, 0.96f}));
            WinPlatform::DrawQuad(sbX + 1.0f, thumbY + 1.0f, 4.0f, 1.0f, {1.0f, 1.0f, 1.0f, 0.45f * UiTheme::GetGlossScale()});
        }
    }

    // Bottom 6 action buttons
    const float by = py + 210.0f;
    float bx = px + 8.0f;
    bool hasSel = (n > 0);
    auto drawAct = [&](float w, const char* lbl,
                       const Color4& topBg, const Color4& botBg,
                       const Color4& borderCol, bool glow = false) {
        if (hasSel) {
            DrawEdButton(bx, by, w, 24.0f, topBg, botBg, borderCol, glow, 1.5f);
            DrawEdCenteredInBox(font, bx, by, w, 24.0f, lbl, 0.265f, {1, 1, 1, 1}, 6.0f, 2.5f);
        } else {
            DrawEdButton(bx, by, w, 24.0f,
                         {0.18f, 0.22f, 0.30f, 0.80f}, {0.11f, 0.14f, 0.20f, 0.80f},
                         {0.28f, 0.34f, 0.44f, 0.72f}, false, 1.0f);
            DrawEdCenteredInBox(font, bx, by, w, 24.0f, lbl, 0.265f,
                                {0.50f, 0.56f, 0.64f, 0.82f}, 6.0f, 2.5f);
        }
        bx += w + 4.0f;
    };
    drawAct(64.0f, Loc::L("EDIT", "编辑"),
            {0.20f, 0.62f, 0.36f, 0.98f}, {0.10f, 0.36f, 0.18f, 0.98f},
            {0.46f, 0.92f, 0.56f, 0.95f});
    drawAct(64.0f, Loc::L("PLAY", "试玩"),
            {0.16f, 0.74f, 0.54f, 0.98f}, {0.08f, 0.44f, 0.30f, 0.98f},
            {0.46f, 1.0f, 0.76f, 0.98f}, hasSel);
    drawAct(68.0f, Loc::L("RENAME", "重命名"),
            {0.24f, 0.54f, 0.84f, 0.98f}, {0.12f, 0.30f, 0.56f, 0.98f},
            {0.48f, 0.82f, 1.0f, 0.95f});
    drawAct(62.0f, Loc::L("CLONE", "克隆"),
            {0.18f, 0.56f, 0.68f, 0.98f}, {0.10f, 0.32f, 0.42f, 0.98f},
            {0.44f, 0.88f, 0.96f, 0.95f});
    drawAct(68.0f, Loc::L("EXPORT", "导出"),
            {0.72f, 0.44f, 0.16f, 0.98f}, {0.44f, 0.24f, 0.07f, 0.98f},
            {1.0f, 0.76f, 0.36f, 0.95f});
    bool confirmDel = (hasSel && m_confirmDeleteIdx == m_libCursor);
    drawAct(74.0f, confirmDel ? Loc::L("SURE?", "确认?") : Loc::L("DELETE", "删除"),
            confirmDel ? Color4{0.96f, 0.24f, 0.22f, 0.99f} : Color4{0.72f, 0.22f, 0.24f, 0.98f},
            confirmDel ? Color4{0.62f, 0.10f, 0.10f, 0.99f} : Color4{0.42f, 0.10f, 0.12f, 0.98f},
            confirmDel ? Color4{1.0f, 0.68f + 0.24f * pulse, 0.28f, 1.0f} : Color4{0.96f, 0.44f, 0.46f, 0.95f},
            confirmDel);

    // Footer status / hint strip
    DrawEdRecessedBox(px + 8.0f, py + 239.0f, mw - 16.0f, 21.0f,
                      {0.03f, 0.06f, 0.12f, 0.92f}, {0.24f, 0.38f, 0.58f, 0.65f});
    std::string dispStatus = LocalizeStatusMsg(m_statusMsg);
    const char* hint = m_renaming
        ? Loc::L("TYPE NEW NAME (A-Z 0-9 _ -)  -  ENTER: CONFIRM  -  ESC: CANCEL",
                 "输入新名称 (A-Z 0-9 _ -)  -  回车: 确认  -  ESC: 取消")
        : (m_statusTimer > 0.0f && !m_statusMsg.empty()
            ? dispStatus.c_str()
            : Loc::L("UP/DN: SELECT  -  ENTER/DBL-CLICK: EDIT  -  F2: RENAME  -  ESC: CLOSE",
                     "上下键: 选择  -  回车/双击: 编辑  -  F2: 重命名  -  ESC: 关闭"));
    Color4 hCol = (!m_renaming && m_statusTimer > 0.0f && !m_statusMsg.empty())
        ? Color4{0.48f, 1.0f, 0.62f, 1.0f} : Color4{0.68f, 0.80f, 0.94f, 1.0f};
    DrawEdCenteredInBox(font, px + 8.0f, py + 239.0f, mw - 16.0f, 21.0f, hint, 0.225f, hCol, 10.0f, 2.0f);
}

void LevelEditor::UpdateTemplateModal(float /*dt*/, SpriteAtlasManager& atlases, bool& outPlaytest) {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float mw = 440.0f;
    const float mh = 274.0f;
    const float px = (baseW - mw) * 0.5f;
    const float py = (baseH - mh) * 0.5f;
    WinPlatform::PopTypedText();

    const auto& gp = WinPlatform::GetGamepad();
    if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed('T') || gp.backPressed) {
        SetTemplateOpen(false);
        return;
    }

    auto clampSlot = [&]() {
        if (!kTemplatePacks[m_tmplPackIdx].hasHardcore) m_tmplHardcore = false;
        int cnt = GetPackLevelCount(m_tmplPackIdx, m_tmplHardcore);
        m_tmplSlotIdx = std::max(0, std::min(std::max(0, cnt - 1), m_tmplSlotIdx));
    };
    clampSlot();

    auto applyChosen = [&](bool playAfter) {
        int lvlId = GetPackLevelId(m_tmplPackIdx, m_tmplHardcore, m_tmplSlotIdx);
        if (LoadOfficialTemplate(lvlId, atlases)) {
            SetTemplateOpen(false);
            if (playAfter) outPlaytest = true;
        }
    };

    if (WinPlatform::WasKeyPressed('Q') || WinPlatform::WasKeyPressed(VK_PRIOR)) {
        m_tmplPackIdx = (m_tmplPackIdx + 10) % 11;
        m_tmplHardcore = false;
        m_tmplSlotIdx = 0;
        clampSlot();
        return;
    }
    if (WinPlatform::WasKeyPressed('E') || WinPlatform::WasKeyPressed(VK_NEXT)) {
        m_tmplPackIdx = (m_tmplPackIdx + 1) % 11;
        m_tmplHardcore = false;
        m_tmplSlotIdx = 0;
        clampSlot();
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_TAB) && kTemplatePacks[m_tmplPackIdx].hasHardcore) {
        m_tmplHardcore = !m_tmplHardcore;
        clampSlot();
        return;
    }

    const int curCnt = GetPackLevelCount(m_tmplPackIdx, m_tmplHardcore);
    if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed) {
        if (m_tmplSlotIdx > 0) m_tmplSlotIdx--;
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed) {
        if (m_tmplSlotIdx + 1 < curCnt) m_tmplSlotIdx++;
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed) {
        if (m_tmplSlotIdx >= 6) m_tmplSlotIdx -= 6;
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed) {
        if (m_tmplSlotIdx + 6 < curCnt) m_tmplSlotIdx += 6;
        else m_tmplSlotIdx = curCnt - 1;
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_RETURN) || gp.jumpPressed) {
        applyChosen(false);
        return;
    }

    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    float wheel = WinPlatform::GetMouseWheelDelta();
    if (std::fabs(wheel) > 0.1f) {
        int dir = (wheel < 0.0f) ? 1 : -1;
        if (HitRect(mx, my, px + 8.0f, py + 35.0f, 138.0f, 176.0f)) {
            m_tmplPackIdx = (m_tmplPackIdx + dir + 11) % 11;
            m_tmplHardcore = false;
            m_tmplSlotIdx = 0;
        } else {
            m_tmplSlotIdx = std::max(0, std::min(curCnt - 1, m_tmplSlotIdx + dir));
        }
        clampSlot();
    }

    if (!WinPlatform::WasMousePressed(0)) return;
    if (!HitRect(mx, my, px, py, mw, mh)) {
        SetTemplateOpen(false);
        return;
    }
    // Close X
    if (HitRect(mx, my, px + mw - 26.0f, py + 5.0f, 20.0f, 20.0f)) {
        SetTemplateOpen(false);
        return;
    }
    // Difficulty pills
    if (kTemplatePacks[m_tmplPackIdx].hasHardcore) {
        if (HitRect(mx, my, px + mw - 148.0f, py + 6.0f, 58.0f, 18.0f)) {
            m_tmplHardcore = false;
            clampSlot();
            return;
        }
        if (HitRect(mx, my, px + mw - 88.0f, py + 6.0f, 58.0f, 18.0f)) {
            m_tmplHardcore = true;
            clampSlot();
            return;
        }
    }
    // Left pack list (11 rows)
    for (int i = 0; i < 11; ++i) {
        float ry = py + 35.0f + i * 16.0f;
        if (HitRect(mx, my, px + 8.0f, ry, 138.0f, 14.5f)) {
            if (m_tmplPackIdx != i) {
                m_tmplPackIdx = i;
                m_tmplHardcore = false;
                m_tmplSlotIdx = 0;
                m_lastTmplClickSlot = -1;
                clampSlot();
            }
            return;
        }
    }
    // Right 6x3 level grid
    const float gx0 = px + 153.0f;
    const float gy0 = py + 59.0f;
    for (int s = 0; s < curCnt; ++s) {
        int col = s % 6;
        int row = s / 6;
        float tx = gx0 + col * 47.0f;
        float ty = gy0 + row * 51.0f;
        if (HitRect(mx, my, tx, ty, 43.0f, 46.0f)) {
            double now = WinPlatform::GetTimeSeconds();
            if (s == m_lastTmplClickSlot && (now - m_lastTmplClickTime) < 0.35) {
                m_tmplSlotIdx = s;
                m_lastTmplClickSlot = -1;
                applyChosen(false);
                return;
            }
            m_tmplSlotIdx = s;
            m_lastTmplClickSlot = s;
            m_lastTmplClickTime = now;
            return;
        }
    }
    // Bottom 3 action buttons (y = py + 216, h = 24)
    const float by = py + 216.0f;
    if (HitRect(mx, my, px + 8.0f, by, 126.0f, 24.0f)) {
        StartNewStarterWithUndo(atlases);
        SetTemplateOpen(false);
        return;
    }
    if (HitRect(mx, my, px + 138.0f, by, 152.0f, 24.0f)) {
        applyChosen(false);
        return;
    }
    if (HitRect(mx, my, px + 294.0f, by, 138.0f, 24.0f)) {
        applyChosen(true);
        return;
    }
}

void LevelEditor::DrawTemplateModal(const HgeFont& font) {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float mw = 440.0f;
    const float mh = 274.0f;
    const float px = (baseW - mw) * 0.5f;
    const float py = (baseH - mh) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_animTime * 5.2f);
    const auto& pack = kTemplatePacks[m_tmplPackIdx];
    const bool isHc = (m_tmplHardcore && pack.hasHardcore);
    const int curCnt = GetPackLevelCount(m_tmplPackIdx, isHc);
    const int selSlot = std::max(0, std::min(curCnt - 1, m_tmplSlotIdx));

    WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, baseH,
                                  {0.01f, 0.02f, 0.06f, 0.72f}, {0.0f, 0.0f, 0.02f, 0.80f});
    DrawEdPanel(px, py, mw, mh,
                {0.07f, 0.12f, 0.22f, 0.98f}, {0.04f, 0.07f, 0.14f, 0.98f},
                {0.96f, 0.84f, 0.30f, 0.96f}, 4.5f, true);
    WinPlatform::DrawGradientQuad(px, py, mw, 30.0f,
                                  UiTheme::MapSurface({0.14f, 0.21f, 0.36f, 0.98f}), UiTheme::MapSurface({0.07f, 0.12f, 0.22f, 0.98f}));
    WinPlatform::DrawQuad(px, py, mw, 1.0f, {1.0f, 1.0f, 1.0f, 0.24f * UiTheme::GetGlossScale()});
    DrawEdSplitHairline(px, py + 29.0f, mw, 1.5f,
                        {0.24f, 0.76f, 0.98f, 0.32f}, {1.0f, 0.88f, 0.34f, 0.92f});

    char hdr[64];
    std::snprintf(hdr, sizeof(hdr), Loc::L("OFFICIAL TEMPLATES (%d)", "官方关卡模板 (%d关)"), GetTotalTemplateLevelCount());
    DrawEdLeftInBox(font, px, py, 286.0f, 30.0f, hdr, 0.295f, {1.0f, 0.93f, 0.38f, 1.0f}, 10.0f, 4.0f, 3.0f);

    if (pack.hasHardcore) {
        bool cAct = !isHc;
        DrawEdButton(px + mw - 148.0f, py + 6.0f, 58.0f, 18.0f,
                     cAct ? Color4{0.18f, 0.62f, 0.34f, 0.98f} : Color4{0.14f, 0.20f, 0.32f, 0.94f},
                     cAct ? Color4{0.09f, 0.36f, 0.18f, 0.98f} : Color4{0.08f, 0.12f, 0.20f, 0.94f},
                     cAct ? Color4{0.48f, 0.98f, 0.60f, 0.98f} : Color4{0.34f, 0.46f, 0.64f, 0.80f},
                     cAct, 1.0f);
        DrawEdCenteredInBox(font, px + mw - 148.0f, py + 6.0f, 58.0f, 18.0f, Loc::L("CASUAL", "休闲"), 0.23f,
                            cAct ? Color4{1.0f, 0.98f, 0.72f, 1.0f} : Color4{0.80f, 0.88f, 0.96f, 1.0f}, 4.0f, 1.5f);
        bool hAct = isHc;
        DrawEdButton(px + mw - 88.0f, py + 6.0f, 58.0f, 18.0f,
                     hAct ? Color4{0.76f, 0.24f, 0.20f, 0.98f} : Color4{0.14f, 0.20f, 0.32f, 0.94f},
                     hAct ? Color4{0.44f, 0.11f, 0.10f, 0.98f} : Color4{0.08f, 0.12f, 0.20f, 0.94f},
                     hAct ? Color4{1.0f, 0.56f, 0.38f, 0.98f} : Color4{0.34f, 0.46f, 0.64f, 0.80f},
                     hAct, 1.0f);
        DrawEdCenteredInBox(font, px + mw - 88.0f, py + 6.0f, 58.0f, 18.0f, Loc::L("HARDCORE", "困难"), 0.23f,
                            hAct ? Color4{1.0f, 0.94f, 0.70f, 1.0f} : Color4{0.80f, 0.88f, 0.96f, 1.0f}, 4.0f, 1.5f);
    }

    DrawEdButton(px + mw - 26.0f, py + 5.0f, 20.0f, 20.0f,
                 {0.72f, 0.22f, 0.26f, 0.98f}, {0.42f, 0.10f, 0.14f, 0.98f},
                 {0.96f, 0.44f, 0.48f, 0.96f}, false, 1.5f);
    DrawEdCenteredInBox(font, px + mw - 26.0f, py + 5.0f, 20.0f, 20.0f, "X", 0.265f, {1, 1, 1, 1}, 2.0f, 2.0f);

    // Left Pack List (11 packs)
    for (int i = 0; i < 11; ++i) {
        float ry = py + 35.0f + i * 16.0f;
        bool act = (i == m_tmplPackIdx);
        int cntAll = kTemplatePacks[i].casualCount + (kTemplatePacks[i].hasHardcore ? kTemplatePacks[i].hardcoreCount : 0);
        if (act) {
            DrawEdButton(px + 8.0f, ry, 138.0f, 14.5f,
                         {0.24f, 0.44f, 0.72f, 0.98f}, {0.13f, 0.26f, 0.48f, 0.98f},
                         {1.0f, 0.84f + 0.12f * pulse, 0.26f, 1.0f}, false, 0.8f);
            WinPlatform::DrawQuad(px + 9.5f, ry + 2.0f, 2.5f, 10.5f, UiTheme::MapBorder({1.0f, 0.90f, 0.28f, 0.98f}, true));
        } else {
            DrawEdButton(px + 8.0f, ry, 138.0f, 14.5f,
                         {0.11f, 0.16f, 0.27f, 0.92f}, {0.07f, 0.10f, 0.18f, 0.92f},
                         {0.24f, 0.36f, 0.54f, 0.70f}, false, 0.0f);
        }
        char rowLbl[48];
        std::snprintf(rowLbl, sizeof(rowLbl), "%s", GetTemplatePackShort(i));
        DrawEdLeftInBox(font, px + 11.0f, ry, 104.0f, 14.5f, rowLbl, 0.215f,
                        act ? Color4{1.0f, 0.96f, 0.54f, 1.0f} : Color4{0.86f, 0.92f, 1.0f, 1.0f}, 4.0f, 2.0f, 1.0f);
        char cntBuf[16];
        std::snprintf(cntBuf, sizeof(cntBuf), "%d", cntAll);
        DrawEdCenteredInBox(font, px + 116.0f, ry, 28.0f, 14.5f, cntBuf, 0.195f,
                            act ? Color4{0.78f, 0.96f, 1.0f, 1.0f} : Color4{0.58f, 0.72f, 0.88f, 1.0f}, 2.0f, 1.0f);
    }

    // Right Subtitle Strip
    DrawEdRecessedBox(px + 152.0f, py + 35.0f, 280.0f, 20.0f,
                      {0.04f, 0.07f, 0.14f, 0.94f}, {0.28f, 0.48f, 0.72f, 0.72f});
    char sub[96];
    if (pack.hasHardcore) {
        std::snprintf(sub, sizeof(sub), Loc::L("%s  [%s %d]", "%s  [%s %d关]"),
                      GetTemplatePackFull(m_tmplPackIdx),
                      isHc ? Loc::L("HARDCORE", "困难") : Loc::L("CASUAL", "休闲"), curCnt);
    } else {
        std::snprintf(sub, sizeof(sub), Loc::L("%s  [%d]", "%s  [%d关]"),
                      GetTemplatePackFull(m_tmplPackIdx), curCnt);
    }
    DrawEdLeftInBox(font, px + 152.0f, py + 35.0f, 280.0f, 20.0f, sub, 0.23f, {0.82f, 0.94f, 1.0f, 1.0f}, 7.0f, 6.0f, 2.0f);

    // Right 6x3 Level Grid
    const float gx0 = px + 153.0f;
    const float gy0 = py + 59.0f;
    for (int s = 0; s < curCnt; ++s) {
        int col = s % 6;
        int row = s / 6;
        float tx = gx0 + col * 47.0f;
        float ty = gy0 + row * 51.0f;
        int lvlId = GetPackLevelId(m_tmplPackIdx, isHc, s);
        const auto& info = GetOrReadTemplateInfo(lvlId);
        bool sel = (s == selSlot);
        bool isCurRef = (lvlId == m_remixSourceLevel && m_remixSourceLevel > 0);
        Color4 tBg = sel ? Color4{0.24f, 0.48f, 0.78f, 0.98f}
                         : (isHc ? Color4{0.24f, 0.13f, 0.16f, 0.94f}
                                 : (isCurRef ? Color4{0.15f, 0.34f, 0.26f, 0.96f}
                                             : Color4{0.12f, 0.18f, 0.30f, 0.94f}));
        Color4 bBg = sel ? Color4{0.12f, 0.28f, 0.52f, 0.98f}
                         : (isHc ? Color4{0.14f, 0.07f, 0.10f, 0.94f}
                                 : (isCurRef ? Color4{0.09f, 0.21f, 0.16f, 0.96f}
                                             : Color4{0.07f, 0.11f, 0.20f, 0.94f}));
        Color4 brd = sel ? Color4{1.0f, 0.86f + 0.10f * pulse, 0.24f, 1.0f}
                         : (!info.hasExitDoor ? Color4{0.86f, 0.60f, 0.22f, 0.82f}
                                              : (isCurRef ? Color4{0.44f, 0.94f, 0.62f, 0.88f}
                                                          : Color4{0.28f, 0.42f, 0.62f, 0.78f}));
        DrawEdButton(tx, ty, 43.0f, 46.0f, tBg, bBg, brd, sel, sel ? 1.5f : 0.8f);

        char slotTxt[16];
        if (m_tmplPackIdx == 4) {
            std::snprintf(slotTxt, sizeof(slotTxt), "#%d", lvlId);
        } else {
            std::snprintf(slotTxt, sizeof(slotTxt), "%d", s + 1);
        }
        DrawEdCenteredInBox(font, tx, ty + 3.0f, 43.0f, 24.0f, slotTxt, 0.33f,
                            sel ? Color4{1.0f, 0.97f, 0.56f, 1.0f} : Color4{0.96f, 0.98f, 1.0f, 1.0f}, 3.0f, 1.0f);

        DrawEdRecessedBox(tx + 3.0f, ty + 29.0f, 37.0f, 13.0f,
                          !info.hasExitDoor ? Color4{0.46f, 0.26f, 0.06f, 0.86f}
                                            : Color4{0.04f, 0.08f, 0.16f, 0.72f},
                          !info.hasExitDoor ? Color4{0.86f, 0.60f, 0.22f, 0.82f}
                                            : Color4{0.26f, 0.38f, 0.56f, 0.66f});
        char tagTxt[20];
        if (!info.hasExitDoor) {
            std::snprintf(tagTxt, sizeof(tagTxt), "%s", Loc::L("NO EXIT", "无门"));
        } else {
            std::snprintf(tagTxt, sizeof(tagTxt), "ID:%d", lvlId);
        }
        DrawEdCenteredInBox(font, tx + 2.0f, ty + 29.0f, 39.0f, 13.0f, tagTxt, 0.185f,
                            !info.hasExitDoor ? Color4{1.0f, 0.88f, 0.44f, 1.0f}
                                              : (sel ? Color4{0.78f, 0.96f, 1.0f, 1.0f} : Color4{0.66f, 0.78f, 0.92f, 1.0f}),
                            2.0f, 1.0f);
    }

    // Bottom 3 Action Buttons
    const float by = py + 216.0f;
    DrawEdButton(px + 8.0f, by, 126.0f, 24.0f,
                 {0.24f, 0.34f, 0.52f, 0.98f}, {0.13f, 0.19f, 0.32f, 0.98f},
                 {0.46f, 0.68f, 0.92f, 0.94f}, false, 1.5f);
    DrawEdCenteredInBox(font, px + 8.0f, by, 126.0f, 24.0f, Loc::L("STARTER LEVEL", "新建入门关卡"), 0.25f, {1, 1, 1, 1}, 6.0f, 2.0f);

    DrawEdButton(px + 138.0f, by, 152.0f, 24.0f,
                 {0.20f, 0.68f, 0.36f, 0.98f}, {0.10f, 0.40f, 0.20f, 0.98f},
                 {0.48f, 0.98f, 0.60f, 0.98f}, true, 1.5f);
    DrawEdCenteredInBox(font, px + 138.0f, by, 152.0f, 24.0f, Loc::L("USE TEMPLATE", "以此模板新建"), 0.255f, {1.0f, 0.98f, 0.68f, 1.0f}, 6.0f, 2.0f);

    DrawEdButton(px + 294.0f, by, 138.0f, 24.0f,
                 {0.16f, 0.60f, 0.68f, 0.98f}, {0.08f, 0.34f, 0.42f, 0.98f},
                 {0.44f, 0.94f, 1.0f, 0.96f}, false, 1.5f);
    DrawEdCenteredInBox(font, px + 294.0f, by, 138.0f, 24.0f, Loc::L("LOAD & PLAY", "载入并试玩"), 0.25f, {1, 1, 1, 1}, 6.0f, 2.0f);

    // Footer info strip
    const int selLvlId = GetPackLevelId(m_tmplPackIdx, isHc, selSlot);
    const auto& selInfo = GetOrReadTemplateInfo(selLvlId);
    DrawEdRecessedBox(px + 8.0f, py + 245.0f, mw - 16.0f, 21.0f,
                      {0.03f, 0.06f, 0.12f, 0.94f}, {0.24f, 0.38f, 0.58f, 0.68f});
    char foot[160];
    if (m_tmplPackIdx == 4) {
        std::snprintf(foot, sizeof(foot),
                      Loc::L("%s  ID:%d  -  %d OBJ  -  %d MUSH  -  %s",
                             "%s  ID:%d  ·  %d 物体  ·  %d 蘑菇  ·  %s"),
                      GetTemplatePackShort(m_tmplPackIdx), selLvlId,
                      selInfo.objectCount, selInfo.mushrooms,
                      selInfo.hasExitDoor ? Loc::L("HAS EXIT", "含终点门") : Loc::L("SANDBOX (NO EXIT)", "沙盒无终点门"));
    } else {
        std::snprintf(foot, sizeof(foot),
                      Loc::L("%s %s #%d (ID:%d)  -  %d OBJ  -  %d MUSH  -  %s",
                             "%s %s第 %d 关 (ID:%d)  ·  %d 物体  ·  %d 蘑菇  ·  %s"),
                      GetTemplatePackShort(m_tmplPackIdx),
                      pack.hasHardcore ? (isHc ? Loc::L("HC", "困难") : Loc::L("CS", "休闲")) : "",
                      selSlot + 1, selLvlId,
                      selInfo.objectCount, selInfo.mushrooms,
                      selInfo.hasExitDoor ? Loc::L("HAS EXIT", "含终点门") : Loc::L("NO EXIT", "无终点门"));
    }
    DrawEdCenteredInBox(font, px + 8.0f, py + 245.0f, mw - 16.0f, 21.0f, foot, 0.22f,
                        selInfo.hasExitDoor ? Color4{0.78f, 0.92f, 1.0f, 1.0f} : Color4{1.0f, 0.86f, 0.44f, 1.0f},
                        8.0f, 2.0f);
}

void LevelEditor::UpdateBgPickerModal(float /*dt*/, SpriteAtlasManager& atlases) {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float mw = 444.0f;
    const float mh = 286.0f;
    const float px = (baseW - mw) * 0.5f;
    const float py = (baseH - mh) * 0.5f;
    WinPlatform::PopTypedText();

    const auto& gp = WinPlatform::GetGamepad();
    if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed('B') || gp.backPressed) {
        SetBgPickerOpen(false);
        return;
    }

    int ids[32];
    int cnt = GetBgTabIndices(m_bgTab, ids);
    if (cnt <= 0) return;
    int pages = std::max(1, (cnt + 5) / 6);
    m_bgCursor = std::max(0, std::min(cnt - 1, m_bgCursor));
    m_bgPage = std::max(0, std::min(pages - 1, m_bgPage));

    auto switchTab = [&](int nt) {
        m_bgTab = (nt % 6 + 6) % 6;
        m_bgCursor = 0;
        m_bgPage = 0;
        m_lastBgClickIdx = -1;
    };
    auto applyCurrent = [&]() {
        int catIdx = ids[m_bgCursor];
        ApplyBackgroundById(kBgCatalog[catIdx].bgId, atlases);
        SetBgPickerOpen(false);
    };

    if (WinPlatform::WasKeyPressed('Q')) { switchTab(m_bgTab - 1); return; }
    if (WinPlatform::WasKeyPressed('E')) { switchTab(m_bgTab + 1); return; }
    if (WinPlatform::WasKeyPressed(VK_OEM_4)) { SetWorldTilesetOnly(m_themeIndex + kThemeCount - 1, atlases); return; }
    if (WinPlatform::WasKeyPressed(VK_OEM_6)) { SetWorldTilesetOnly(m_themeIndex + 1, atlases); return; }
    if (WinPlatform::WasKeyPressed(VK_PRIOR)) {
        m_bgPage = (m_bgPage + pages - 1) % pages;
        m_bgCursor = m_bgPage * 6;
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_NEXT)) {
        m_bgPage = (m_bgPage + 1) % pages;
        m_bgCursor = m_bgPage * 6;
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed) {
        if (m_bgCursor > 0) { m_bgCursor--; m_bgPage = m_bgCursor / 6; }
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed) {
        if (m_bgCursor + 1 < cnt) { m_bgCursor++; m_bgPage = m_bgCursor / 6; }
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed) {
        if (m_bgCursor >= 3) { m_bgCursor -= 3; m_bgPage = m_bgCursor / 6; }
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed) {
        if (m_bgCursor + 3 < cnt) { m_bgCursor += 3; m_bgPage = m_bgCursor / 6; }
        else { m_bgCursor = cnt - 1; m_bgPage = m_bgCursor / 6; }
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_RETURN) || gp.jumpPressed) {
        applyCurrent();
        return;
    }

    float wheel = WinPlatform::GetMouseWheelDelta();
    if (std::fabs(wheel) > 0.1f && pages > 1) {
        int dir = (wheel < 0.0f) ? 1 : -1;
        m_bgPage = (m_bgPage + dir + pages) % pages;
        m_bgCursor = std::min(cnt - 1, m_bgPage * 6);
        return;
    }

    if (!WinPlatform::WasMousePressed(0)) return;
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    if (!HitRect(mx, my, px, py, mw, mh)) {
        SetBgPickerOpen(false);
        return;
    }
    // Close X
    if (HitRect(mx, my, px + mw - 25.0f, py + 5.0f, 20.0f, 20.0f)) {
        SetBgPickerOpen(false);
        return;
    }
    // Header page < / >
    if (HitRect(mx, my, px + mw - 126.0f, py + 6.0f, 20.0f, 18.0f)) {
        m_bgPage = (m_bgPage + pages - 1) % pages;
        m_bgCursor = std::min(cnt - 1, m_bgPage * 6);
        return;
    }
    if (HitRect(mx, my, px + mw - 48.0f, py + 6.0f, 20.0f, 18.0f)) {
        m_bgPage = (m_bgPage + 1) % pages;
        m_bgCursor = std::min(cnt - 1, m_bgPage * 6);
        return;
    }
    // 6 category tabs
    for (int t = 0; t < 6; ++t) {
        if (HitRect(mx, my, px + 7.5f + t * 72.0f, py + 32.0f, 69.0f, 19.0f)) {
            switchTab(t);
            return;
        }
    }
    // 3x2 Thumbnail grid
    const int startIdx = m_bgPage * 6;
    for (int i = 0; i < 6; ++i) {
        int localIdx = startIdx + i;
        if (localIdx >= cnt) break;
        int col = i % 3;
        int row = i / 3;
        float cx = px + 12.0f + col * 142.0f;
        float cy = py + 55.0f + row * 73.0f;
        if (HitRect(mx, my, cx, cy, 136.0f, 68.0f)) {
            double now = WinPlatform::GetTimeSeconds();
            if (localIdx == m_lastBgClickIdx && (now - m_lastBgClickTime) < 0.35) {
                m_bgCursor = localIdx;
                m_lastBgClickIdx = -1;
                applyCurrent();
                return;
            }
            m_bgCursor = localIdx;
            m_lastBgClickIdx = localIdx;
            m_lastBgClickTime = now;
            return;
        }
    }
    // Tileset row (y = py + 202, h = 26): < / style / > / 5-tile preview strip / skin toggle
    const float ty = py + 202.0f;
    if (HitRect(mx, my, px + 67.0f, ty + 3.0f, 18.0f, 20.0f)) {
        SetWorldTilesetOnly(m_themeIndex + kThemeCount - 1, atlases);
        return;
    }
    if (HitRect(mx, my, px + 141.0f, ty + 3.0f, 18.0f, 20.0f)) {
        SetWorldTilesetOnly(m_themeIndex + 1, atlases);
        return;
    }
    if (HitRect(mx, my, px + 163.0f, ty + 2.0f, 174.0f, 22.0f)) {
        SetWorldTilesetOnly(m_themeIndex + 1, atlases);
        return;
    }
    if (HitRect(mx, my, px + 341.0f, ty + 3.0f, 88.0f, 20.0f)) {
        SetCanvasSkinEnabled(!m_canvasSkinEnabled, atlases);
        return;
    }
    // Action row (y = py + 232, h = 24)
    const float ay = py + 232.0f;
    if (HitRect(mx, my, px + 244.0f, ay, 112.0f, 24.0f)) {
        applyCurrent();
        return;
    }
    if (HitRect(mx, my, px + 362.0f, ay, 70.0f, 24.0f)) {
        SetBgPickerOpen(false);
        return;
    }
}

void LevelEditor::DrawBgPickerModal(SpriteAtlasManager& atlases, const HgeFont& font) {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float mw = 444.0f;
    const float mh = 286.0f;
    const float px = (baseW - mw) * 0.5f;
    const float py = (baseH - mh) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_animTime * 5.2f);

    WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, baseH,
                                  {0.01f, 0.02f, 0.06f, 0.74f}, {0.0f, 0.0f, 0.02f, 0.82f});
    DrawEdPanel(px, py, mw, mh,
                {0.07f, 0.12f, 0.22f, 0.98f}, {0.04f, 0.07f, 0.14f, 0.98f},
                {0.68f, 0.54f, 0.98f, 0.96f}, 4.5f, true);
    WinPlatform::DrawGradientQuad(px, py, mw, 29.0f,
                                  UiTheme::MapSurface({0.15f, 0.16f, 0.34f, 0.98f}), UiTheme::MapSurface({0.08f, 0.10f, 0.22f, 0.98f}));
    WinPlatform::DrawQuad(px, py, mw, 1.0f, {1.0f, 1.0f, 1.0f, 0.24f * UiTheme::GetGlossScale()});
    DrawEdSplitHairline(px, py + 28.0f, mw, 1.5f,
                        {0.56f, 0.42f, 0.96f, 0.34f}, {1.0f, 0.88f, 0.34f, 0.90f});

    char hdr[64];
    std::snprintf(hdr, sizeof(hdr), Loc::L("BACKGROUNDS & THEMES (%d)", "背景与主题画廊 (%d张)"), GetTotalBackgroundCount());
    DrawEdLeftInBox(font, px, py, 308.0f, 29.0f, hdr, 0.285f, {1.0f, 0.93f, 0.42f, 1.0f}, 10.0f, 4.0f, 2.5f);

    int ids[32];
    int cnt = GetBgTabIndices(m_bgTab, ids);
    int pages = std::max(1, (cnt + 5) / 6);
    int curPage = std::max(0, std::min(pages - 1, m_bgPage));
    int curSlot = std::max(0, std::min(std::max(0, cnt - 1), m_bgCursor));

    // Page controls
    DrawEdButton(px + mw - 126.0f, py + 6.0f, 20.0f, 18.0f,
                 {0.22f, 0.32f, 0.52f, 0.96f}, {0.12f, 0.18f, 0.32f, 0.96f},
                 {0.46f, 0.68f, 0.94f, 0.88f}, false, 1.0f);
    DrawEdCenteredInBox(font, px + mw - 126.0f, py + 6.0f, 20.0f, 18.0f, "<", 0.26f, {1, 1, 1, 1}, 2.0f, 1.0f);
    DrawEdRecessedBox(px + mw - 104.0f, py + 6.0f, 54.0f, 18.0f,
                      {0.03f, 0.06f, 0.12f, 0.94f}, {0.34f, 0.48f, 0.72f, 0.76f});
    char pgBuf[32];
    std::snprintf(pgBuf, sizeof(pgBuf), Loc::L("%d / %d", "第 %d/%d 页"), curPage + 1, pages);
    DrawEdCenteredInBox(font, px + mw - 104.0f, py + 6.0f, 54.0f, 18.0f, pgBuf, 0.205f, {0.84f, 0.94f, 1.0f, 1.0f}, 3.0f, 1.5f);
    DrawEdButton(px + mw - 48.0f, py + 6.0f, 20.0f, 18.0f,
                 {0.22f, 0.32f, 0.52f, 0.96f}, {0.12f, 0.18f, 0.32f, 0.96f},
                 {0.46f, 0.68f, 0.94f, 0.88f}, false, 1.0f);
    DrawEdCenteredInBox(font, px + mw - 48.0f, py + 6.0f, 20.0f, 18.0f, ">", 0.26f, {1, 1, 1, 1}, 2.0f, 1.0f);
    DrawEdButton(px + mw - 25.0f, py + 5.0f, 20.0f, 20.0f,
                 {0.72f, 0.22f, 0.26f, 0.98f}, {0.42f, 0.10f, 0.14f, 0.98f},
                 {0.96f, 0.44f, 0.48f, 0.96f}, false, 1.2f);
    DrawEdCenteredInBox(font, px + mw - 25.0f, py + 5.0f, 20.0f, 20.0f, "X", 0.265f, {1, 1, 1, 1}, 2.0f, 2.0f);

    // 6 Category Tabs
    for (int t = 0; t < 6; ++t) {
        bool act = (t == m_bgTab);
        float tx = px + 7.5f + t * 72.0f;
        DrawEdButton(tx, py + 32.0f, 69.0f, 19.0f,
                     act ? (t == 5 ? Color4{0.22f, 0.56f, 0.44f, 0.98f} : Color4{0.34f, 0.32f, 0.72f, 0.98f})
                         : Color4{0.12f, 0.17f, 0.29f, 0.94f},
                     act ? (t == 5 ? Color4{0.10f, 0.32f, 0.26f, 0.98f} : Color4{0.18f, 0.16f, 0.44f, 0.98f})
                         : Color4{0.07f, 0.10f, 0.18f, 0.94f},
                     act ? Color4{1.0f, 0.86f + 0.10f * pulse, 0.28f, 1.0f} : Color4{0.30f, 0.42f, 0.62f, 0.76f},
                     act, 0.8f);
        DrawEdCenteredInBox(font, tx, py + 32.0f, 69.0f, 19.0f,
                            Loc::IsZh() ? kBgTabZh[t] : kBgTabEn[t], 0.21f,
                            act ? Color4{1.0f, 0.97f, 0.58f, 1.0f} : Color4{0.84f, 0.90f, 1.0f, 1.0f}, 3.0f, 1.5f);
    }

    // 3x2 Live Visual Thumbnail Grid (lazy loads ONLY the 6 visible textures)
    int activeBgId = GetCurrentBgId();
    const int startIdx = curPage * 6;
    for (int i = 0; i < 6; ++i) {
        int localIdx = startIdx + i;
        if (localIdx >= cnt) break;
        const auto& item = kBgCatalog[ids[localIdx]];
        int col = i % 3;
        int row = i / 3;
        float cx = px + 12.0f + col * 142.0f;
        float cy = py + 55.0f + row * 73.0f;
        bool sel = (localIdx == curSlot);
        bool isCur = (item.bgId == activeBgId);

        DrawEdButton(cx, cy, 136.0f, 68.0f,
                     sel ? Color4{0.26f, 0.42f, 0.72f, 0.98f} : Color4{0.11f, 0.16f, 0.28f, 0.94f},
                     sel ? Color4{0.13f, 0.23f, 0.44f, 0.98f} : Color4{0.06f, 0.09f, 0.17f, 0.94f},
                     sel ? Color4{1.0f, 0.86f + 0.10f * pulse, 0.24f, 1.0f}
                         : (isCur ? Color4{0.44f, 0.96f, 0.60f, 0.92f} : Color4{0.28f, 0.40f, 0.60f, 0.78f}),
                     sel, sel ? 1.5f : 0.8f);

        DrawEdRecessedBox(cx + 4.0f, cy + 4.0f, 128.0f, 45.0f,
                          {0.03f, 0.05f, 0.10f, 0.96f},
                          sel ? Color4{0.98f, 0.88f, 0.40f, 0.85f} : Color4{0.24f, 0.34f, 0.50f, 0.72f});
        if (const Texture* tex = atlases.LoadStandalone(GetBackgroundFilename(item.bgId))) {
            if (tex->id) {
                WinPlatform::DrawTexturedQuad(tex->id, cx + 5.0f, cy + 5.0f, 126.0f, 43.0f,
                                              0.0f, 0.0f, 1.0f, 1.0f, {1, 1, 1, 1});
            }
        }
        if (item.tag && item.tag[0]) {
            DrawEdRecessedBox(cx + 6.0f, cy + 6.0f, 34.0f, 11.5f,
                              {0.02f, 0.05f, 0.12f, 0.82f}, {0.36f, 0.54f, 0.74f, 0.80f});
            DrawEdCenteredInBox(font, cx + 6.0f, cy + 6.0f, 34.0f, 11.5f, item.tag, 0.165f,
                                {0.66f, 0.94f, 1.0f, 1.0f}, 2.0f, 0.5f);
        }
        if (isCur) {
            DrawEdRecessedBox(cx + 100.0f, cy + 6.0f, 30.0f, 12.0f,
                              {0.10f, 0.52f, 0.28f, 0.92f}, {0.42f, 0.94f, 0.56f, 0.90f});
            DrawEdCenteredInBox(font, cx + 100.0f, cy + 6.0f, 30.0f, 12.0f, Loc::L("NOW", "当前"), 0.175f,
                                {0.94f, 1.0f, 0.94f, 1.0f}, 2.0f, 0.5f);
        }
        DrawEdCenteredInBox(font, cx + 4.0f, cy + 50.5f, 128.0f, 14.5f,
                            Loc::L(item.nameEn, item.nameZh), 0.215f,
                            sel ? Color4{1.0f, 0.96f, 0.56f, 1.0f} : Color4{0.92f, 0.95f, 1.0f, 1.0f}, 4.0f, 1.0f);
    }

    // Tileset Row (y = py + 202, h = 26) with LIVE 5-Tile Sample Strip & Canvas Skin Toggle
    const float ty = py + 202.0f;
    DrawEdRecessedBox(px + 12.0f, ty, 420.0f, 26.0f,
                      {0.04f, 0.07f, 0.14f, 0.95f}, {0.36f, 0.50f, 0.76f, 0.84f});
    DrawEdLeftInBox(font, px + 14.0f, ty, 52.0f, 26.0f, Loc::L("TILESET:", "图块风格:"), 0.21f,
                    {0.80f, 0.92f, 1.0f, 1.0f}, 4.0f, 1.0f, 1.5f);
    DrawEdButton(px + 67.0f, ty + 3.0f, 18.0f, 20.0f,
                 {0.22f, 0.34f, 0.56f, 0.96f}, {0.12f, 0.19f, 0.34f, 0.96f},
                 {0.46f, 0.70f, 0.96f, 0.90f}, false, 0.8f);
    DrawEdCenteredInBox(font, px + 67.0f, ty + 3.0f, 18.0f, 20.0f, "<", 0.245f, {1, 1, 1, 1}, 1.0f, 1.0f);
    DrawEdRecessedBox(px + 87.0f, ty + 3.0f, 52.0f, 20.0f,
                      {0.02f, 0.04f, 0.09f, 0.96f}, {0.64f, 0.50f, 0.94f, 0.86f});
    DrawEdCenteredInBox(font, px + 87.0f, ty + 3.0f, 52.0f, 20.0f, GetThemeDisplayLabel(m_themeIndex), 0.22f,
                        {0.96f, 0.90f, 1.0f, 1.0f}, 3.0f, 1.5f);
    DrawEdButton(px + 141.0f, ty + 3.0f, 18.0f, 20.0f,
                 {0.22f, 0.34f, 0.56f, 0.96f}, {0.12f, 0.19f, 0.34f, 0.96f},
                 {0.46f, 0.70f, 0.96f, 0.90f}, false, 0.8f);
    DrawEdCenteredInBox(font, px + 141.0f, ty + 3.0f, 18.0f, 20.0f, ">", 0.245f, {1, 1, 1, 1}, 1.0f, 1.0f);

    // Live 5-Tile Sample Preview Strip (Square / Wide / Slab / Spike / Saw)
    ThemeCatalog::DrawThemeSampleStrip(atlases, px + 163.0f, ty + 2.0f, 174.0f, 22.0f, m_themeIndex);

    // Canvas Skin Toggle Button
    DrawEdButton(px + 341.0f, ty + 3.0f, 88.0f, 20.0f,
                 m_canvasSkinEnabled ? Color4{0.18f, 0.60f, 0.34f, 0.98f} : Color4{0.22f, 0.28f, 0.40f, 0.96f},
                 m_canvasSkinEnabled ? Color4{0.09f, 0.36f, 0.18f, 0.98f} : Color4{0.12f, 0.16f, 0.25f, 0.96f},
                 m_canvasSkinEnabled ? Color4{0.46f, 0.98f, 0.58f, 0.96f} : Color4{0.46f, 0.56f, 0.74f, 0.84f},
                 m_canvasSkinEnabled, 0.8f);
    DrawEdCenteredInBox(font, px + 341.0f, ty + 3.0f, 88.0f, 20.0f,
                        m_canvasSkinEnabled ? Loc::L("SKIN: ON", "画布换肤:开") : Loc::L("SKIN: OFF", "画布换肤:关"),
                        0.21f, m_canvasSkinEnabled ? Color4{1.0f, 0.98f, 0.70f, 1.0f} : Color4{0.84f, 0.90f, 0.98f, 1.0f},
                        3.0f, 1.5f);

    // Action Row (y = py + 232, h = 24)
    const float ay = py + 232.0f;
    const auto& selItem = kBgCatalog[ids[curSlot]];
    DrawEdRecessedBox(px + 12.0f, ay, 226.0f, 24.0f,
                      {0.03f, 0.06f, 0.12f, 0.94f}, {0.26f, 0.40f, 0.60f, 0.74f});
    char infoBuf[96];
    std::snprintf(infoBuf, sizeof(infoBuf), "#%d  %s  ·  %s%s",
                  selItem.bgId,
                  Loc::L(selItem.nameEn, selItem.nameZh),
                  Loc::IsZh() ? kBgTabNameZh[selItem.tab] : kBgTabNameEn[selItem.tab],
                  (selItem.tag && selItem.tag[0]) ? (std::string(" [") + selItem.tag + "]").c_str() : "");
    DrawEdLeftInBox(font, px + 12.0f, ay, 226.0f, 24.0f, infoBuf, 0.215f,
                    {0.84f, 0.94f, 1.0f, 1.0f}, 8.0f, 6.0f, 2.0f);

    DrawEdButton(px + 244.0f, ay, 112.0f, 24.0f,
                 {0.20f, 0.68f, 0.36f, 0.98f}, {0.10f, 0.40f, 0.20f, 0.98f},
                 {0.48f, 0.98f, 0.60f, 0.98f}, true, 1.5f);
    DrawEdCenteredInBox(font, px + 244.0f, ay, 112.0f, 24.0f, Loc::L("APPLY BG", "应用此背景"), 0.245f,
                        {1.0f, 0.98f, 0.68f, 1.0f}, 6.0f, 2.0f);

    DrawEdButton(px + 362.0f, ay, 70.0f, 24.0f,
                 {0.24f, 0.30f, 0.44f, 0.96f}, {0.13f, 0.17f, 0.27f, 0.96f},
                 {0.46f, 0.58f, 0.78f, 0.88f}, false, 1.2f);
    DrawEdCenteredInBox(font, px + 362.0f, ay, 70.0f, 24.0f, Loc::L("CLOSE", "关闭"), 0.24f, {1, 1, 1, 1}, 4.0f, 2.0f);

    // Footer hint strip (y = py + 260, h = 19)
    DrawEdRecessedBox(px + 12.0f, py + 260.0f, 420.0f, 19.0f,
                      {0.03f, 0.06f, 0.12f, 0.94f}, {0.26f, 0.40f, 0.60f, 0.70f});
    DrawEdCenteredInBox(font, px + 12.0f, py + 260.0f, 420.0f, 19.0f,
                        Loc::L("DBL-CLICK/ENTER: APPLY BG  -  Q/E: TAB  -  [/]: TILESET & SKIN",
                               "双击/回车应用背景  ·  Q/E 切分类  ·  [/] 切图块风格 (联动工具栏/画布/试玩音乐)"),
                        0.195f, {0.78f, 0.90f, 1.0f, 1.0f}, 6.0f, 1.5f);
}

void LevelEditor::Update(float dt, SpriteAtlasManager& atlases, bool& outPlaytest, bool& outBackToMenu) {
    outPlaytest = false;
    outBackToMenu = false;
    m_animTime += dt;
    if (m_statusTimer > 0.0f) m_statusTimer = std::max(0.0f, m_statusTimer - dt);
    if (m_confirmClearTimer > 0.0f) {
        m_confirmClearTimer -= dt;
        if (m_confirmClearTimer <= 0.0f) {
            m_confirmClearTimer = 0.0f;
            m_confirmClear = false;
        }
    }

    if (m_bgPickerOpen) {
        UpdateBgPickerModal(dt, atlases);
        return;
    }
    if (m_templateOpen) {
        UpdateTemplateModal(dt, atlases, outPlaytest);
        return;
    }
    if (m_libraryOpen) {
        UpdateLibraryModal(dt, atlases, outPlaytest);
        return;
    }
    WinPlatform::PopTypedText();

    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float viewW = baseW / m_zoom;
    const float viewH = baseH / m_zoom;

    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    bool lDown = WinPlatform::IsMouseDown(0);
    bool lClick = WinPlatform::WasMousePressed(0);
    bool rDown = WinPlatform::IsMouseDown(1);
    bool rClick = WinPlatform::WasMousePressed(1);
    bool mDown = WinPlatform::IsMouseDown(2);
    float wheel = WinPlatform::GetMouseWheelDelta();

    const bool ctrl = WinPlatform::IsKeyDown(VK_CONTROL);
    const bool shift = WinPlatform::IsKeyDown(VK_SHIFT);
    const bool alt = WinPlatform::IsKeyDown(VK_MENU);

    // Keyboard shortcuts
    if (WinPlatform::WasKeyPressed(VK_ESCAPE)) {
        if (m_pickingParent) {
            m_pickingParent = false;
            return;
        }
        if (!m_selectedIndices.empty()) {
            ClearSelection();
            return;
        }
        outBackToMenu = true;
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_F5)) {
        if (shift || ctrl) {
            float camLeftNow = m_camX - viewW * 0.5f;
            float camTopNow  = m_camY - viewH * 0.5f;
            float swx = (my > 24.0f && my < 266.0f) ? (camLeftNow + mx / m_zoom) : m_camX;
            float swy = (my > 24.0f && my < 266.0f) ? (camTopNow  + my / m_zoom) : m_camY;
            m_hasPlaytestSpawnOverride = true;
            m_playtestSpawnX = swx - 6.5f;
            m_playtestSpawnY = swy - 11.5f;
        } else {
            m_hasPlaytestSpawnOverride = false;
        }
        outPlaytest = true;
        return;
    }
    if (ctrl && WinPlatform::WasKeyPressed('Z')) { Undo(atlases); return; }
    if (ctrl && WinPlatform::WasKeyPressed('Y')) { Redo(atlases); return; }
    if (ctrl && WinPlatform::WasKeyPressed('A')) { SelectAll(); return; }
    if (ctrl && WinPlatform::WasKeyPressed('D')) { CloneSelected(atlases); return; }
    if (ctrl && shift && WinPlatform::WasKeyPressed('S')) {
        std::string outPath;
        std::string defName = m_currentManagedFile.empty() ? "my_level.mdlvl" : ExtractFileName(m_currentManagedFile);
        if (WinPlatform::SaveFileDialog("Export Mini Dash Level",
                                        "Mini Dash Level (*.mdlvl)\0*.mdlvl\0Level Binary (*.txt)\0*.txt\0",
                                        "mdlvl", defName.c_str(), outPath)) {
            SaveToFile(outPath);
        }
        return;
    }
    if (ctrl && WinPlatform::WasKeyPressed('S')) {
        SaveCurrentToLibrary();
        return;
    }
    if (ctrl && WinPlatform::WasKeyPressed('O')) {
        std::string inPath;
        if (WinPlatform::OpenFileDialog("Import Level to Library",
                                        "Mini Dash Level (*.mdlvl;*.txt)\0*.mdlvl;*.txt\0All Files (*.*)\0*.*\0",
                                        inPath)) {
            ImportExternalFile(inPath, atlases);
        }
        return;
    }
    if (!ctrl && (WinPlatform::WasKeyPressed('L') || WinPlatform::WasKeyPressed(VK_TAB))) {
        SetLibraryOpen(true);
        return;
    }
    if (!ctrl && WinPlatform::WasKeyPressed('T')) {
        SetTemplateOpen(true);
        return;
    }
    if (!ctrl && WinPlatform::WasKeyPressed('B')) {
        SetBgPickerOpen(true);
        return;
    }

    if (!ctrl && WinPlatform::WasKeyPressed('V')) { m_toolMode = 1 - m_toolMode; CancelActiveGesture(); }
    if (!ctrl && WinPlatform::WasKeyPressed('G')) {
        if (m_gridSize == 20) m_gridSize = 40;
        else if (m_gridSize == 40) m_gridSize = 10;
        else if (m_gridSize == 10) m_gridSize = 5;
        else if (m_gridSize == 5) m_gridSize = 1;
        else m_gridSize = 20;
    }
    if (!ctrl && WinPlatform::WasKeyPressed('1')) { m_activeTab = 0; m_palettePage = 0; m_activeItem = 0; CancelActiveGesture(); }
    if (!ctrl && WinPlatform::WasKeyPressed('2')) { m_activeTab = 1; m_palettePage = 0; m_activeItem = 0; CancelActiveGesture(); }
    if (!ctrl && WinPlatform::WasKeyPressed('3')) { m_activeTab = 2; m_palettePage = 0; m_activeItem = 0; CancelActiveGesture(); }
    if (!ctrl && WinPlatform::WasKeyPressed('4')) { m_activeTab = 3; m_palettePage = 0; m_activeItem = 0; CancelActiveGesture(); }
    if (!ctrl && WinPlatform::WasKeyPressed('5')) { m_activeTab = 4; m_palettePage = 0; m_activeItem = 0; CancelActiveGesture(); }
    if (!ctrl && WinPlatform::WasKeyPressed(VK_PRIOR)) {
        int cnt = 0;
        GetTabItems(m_activeTab, cnt);
        int totalPages = std::max(1, (cnt + kPalettePerPage - 1) / kPalettePerPage);
        if (totalPages > 1) {
            m_palettePage = (m_palettePage + totalPages - 1) % totalPages;
            m_activeItem = m_palettePage * kPalettePerPage;
            m_painting = false;
        }
    }
    if (!ctrl && WinPlatform::WasKeyPressed(VK_NEXT)) {
        int cnt = 0;
        GetTabItems(m_activeTab, cnt);
        int totalPages = std::max(1, (cnt + kPalettePerPage - 1) / kPalettePerPage);
        if (totalPages > 1) {
            m_palettePage = (m_palettePage + 1) % totalPages;
            m_activeItem = m_palettePage * kPalettePerPage;
            m_painting = false;
        }
    }
    if (!ctrl && WinPlatform::WasKeyPressed(VK_HOME)) {
        m_camX = (float)ReadFooterInt(m_data.footer, 56);
        m_camY = (float)ReadFooterInt(m_data.footer, 60);
    }
    if (!ctrl && WinPlatform::WasKeyPressed(VK_OEM_4)) {
        m_templateLevelId = StepValidOfficialLevel(m_templateLevelId, -1);
        m_statusMsg = "REMIX LVL ID: " + std::to_string(m_templateLevelId);
        m_statusTimer = 1.2f;
    }
    if (!ctrl && WinPlatform::WasKeyPressed(VK_OEM_6)) {
        m_templateLevelId = StepValidOfficialLevel(m_templateLevelId, 1);
        m_statusMsg = "REMIX LVL ID: " + std::to_string(m_templateLevelId);
        m_statusTimer = 1.2f;
    }

    if (!m_selectedIndices.empty()) {
        if (WinPlatform::WasKeyPressed(VK_DELETE) || WinPlatform::WasKeyPressed(VK_BACK)) {
            DeleteSelected(atlases);
            return;
        }
        if (!ctrl && WinPlatform::WasKeyPressed('F')) {
            FlipSelected(atlases);
            return;
        }
        if (!ctrl && m_selectedIndices.size() == 1 && WinPlatform::WasKeyPressed('R')) {
            PushUndo();
            auto& r = m_data.rects[(size_t)m_selectedIndices[0]];
            if (r.typeId == 183 || r.typeId == 206 || r.typeId == 441 || r.typeId == 494 || r.typeId == 651 || r.typeId == 739) {
                r.aimAngle = WrapAimAngle(r.aimAngle + 45.0f * kDegToRad);
            } else {
                r.rotated90 = r.rotated90 ? 0 : 1;
                float w = std::fabs(r.x2 - r.x1), h = std::fabs(r.y2 - r.y1);
                float cx = (r.x1 + r.x2) * 0.5f, cy = (r.y1 + r.y2) * 0.5f;
                r.x1 = cx - h * 0.5f; r.x2 = cx + h * 0.5f;
                r.y1 = cy - w * 0.5f; r.y2 = cy + w * 0.5f;
            }
            RebuildPreview(atlases);
        }
    }

    if (!ctrl && (WinPlatform::WasKeyPressed(VK_OEM_PLUS) || WinPlatform::WasKeyPressed(VK_ADD))) {
        ZoomAtScreenPos(1.15f, baseW * 0.5f, baseH * 0.5f);
    }
    if (!ctrl && (WinPlatform::WasKeyPressed(VK_OEM_MINUS) || WinPlatform::WasKeyPressed(VK_SUBTRACT))) {
        ZoomAtScreenPos(1.0f / 1.15f, baseW * 0.5f, baseH * 0.5f);
    }
    if (!ctrl && (WinPlatform::WasKeyPressed('0') || WinPlatform::WasKeyPressed(VK_NUMPAD0))) {
        SetZoom(kDefaultEditorZoom);
        m_statusMsg = "ZOOM 100%";
        m_statusTimer = 1.0f;
    }
    if (!ctrl && !m_selectedIndices.empty() && WinPlatform::WasKeyPressed('P')) {
        m_pickingParent = !m_pickingParent;
        if (m_pickingParent) {
            m_statusMsg = "PICK PARENT MODE";
            m_statusTimer = 2.6f;
        }
    }
    if (!ctrl && m_selectedIndices.size() == 1 && WinPlatform::WasKeyPressed('I')) {
        m_inspTab = 1 - m_inspTab;
    }

    // Camera panning (WASD / Arrows / Middle mouse drag)
    const float panSpd = (WinPlatform::IsKeyDown(VK_SHIFT) ? 620.0f : 340.0f) * (kDefaultEditorZoom / m_zoom) * dt;
    if (!ctrl) {
        if (WinPlatform::IsKeyDown('A') || WinPlatform::IsKeyDown(VK_LEFT))  m_camX -= panSpd;
        if (WinPlatform::IsKeyDown('D') || WinPlatform::IsKeyDown(VK_RIGHT)) m_camX += panSpd;
        if (WinPlatform::IsKeyDown('W') || WinPlatform::IsKeyDown(VK_UP))    m_camY -= panSpd;
        if (WinPlatform::IsKeyDown('S') || WinPlatform::IsKeyDown(VK_DOWN))  m_camY += panSpd;
    }
    if (mDown) {
        if (!m_panning) {
            m_panning = true;
            m_panLastScreenX = mx;
            m_panLastScreenY = my;
        } else {
            m_camX -= (mx - m_panLastScreenX) / m_zoom;
            m_camY -= (my - m_panLastScreenY) / m_zoom;
            m_panLastScreenX = mx;
            m_panLastScreenY = my;
        }
    } else {
        m_panning = false;
    }

    // 1. Top Toolbar Hit-Tests (y = 0..24) - unified 4-zone order & centered 480px span
    if ((lClick || rClick) && my <= 24.0f) {
        const float ox = (baseW - 480.0f) * 0.5f;
        float bx = ox + 3.0f;
        int hitIdx = -1;
        for (int i = 0; i < 11; ++i) {
            if (HitRect(mx, my, bx, 2.0f, kTopBtnW[i], 20.0f)) {
                hitIdx = i;
                break;
            }
            bx += kTopBtnW[i] + TopBtnGapAfter(i);
        }
        if (rClick) {
            if (hitIdx == 10) {
                m_confirmClear = false; m_confirmClearTimer = 0.0f;
                m_hasPlaytestSpawnOverride = true;
                m_playtestSpawnX = m_camX - 6.5f;
                m_playtestSpawnY = m_camY - 11.5f;
                outPlaytest = true;
                return;
            }
            if (hitIdx == 2) {
                m_confirmClear = false; m_confirmClearTimer = 0.0f;
                if (m_gridSize == 20) m_gridSize = 1;
                else if (m_gridSize == 1) m_gridSize = 5;
                else if (m_gridSize == 5) m_gridSize = 10;
                else if (m_gridSize == 10) m_gridSize = 40;
                else m_gridSize = 20;
                return;
            }
            if (hitIdx == 3) {
                m_confirmClear = false; m_confirmClearTimer = 0.0f;
                PushUndo();
                SelectTheme(m_themeIndex + 1, atlases);
                return;
            }
            if (hitIdx == 4) {
                SetTemplateOpen(true);
                return;
            }
            return;
        }
        if (hitIdx == 0) { m_confirmClear = false; m_confirmClearTimer = 0.0f; outBackToMenu = true; return; }
        if (hitIdx == 1) { CancelActiveGesture(); m_toolMode = 1 - m_toolMode; return; }
        if (hitIdx == 2) {
            m_confirmClear = false; m_confirmClearTimer = 0.0f;
            if (m_gridSize == 20) m_gridSize = 40;
            else if (m_gridSize == 40) m_gridSize = 10;
            else if (m_gridSize == 10) m_gridSize = 5;
            else if (m_gridSize == 5) m_gridSize = 1;
            else m_gridSize = 20;
            return;
        }
        if (hitIdx == 3) { m_confirmClear = false; m_confirmClearTimer = 0.0f; SetBgPickerOpen(true); return; }
        if (hitIdx == 4) {
            m_confirmClear = false; m_confirmClearTimer = 0.0f;
            SetTemplateOpen(true);
            return;
        }
        if (hitIdx == 5) {
            m_confirmClear = false; m_confirmClearTimer = 0.0f;
            std::string inPath;
            if (WinPlatform::OpenFileDialog("Import Level to Library",
                                            "Mini Dash Level (*.mdlvl;*.txt)\0*.mdlvl;*.txt\0All Files (*.*)\0*.*\0",
                                            inPath)) {
                ImportExternalFile(inPath, atlases);
            }
            return;
        }
        if (hitIdx == 6) {
            if (m_confirmClear) {
                ClearCanvas(atlases);
            } else {
                m_confirmClear = true;
                m_confirmClearTimer = 3.0f;
                m_statusMsg = "CLICK CLR? AGAIN TO CLEAR ALL";
                m_statusTimer = 2.6f;
            }
            return;
        }
        if (hitIdx == 7) {
            StartNewStarterWithUndo(atlases);
            return;
        }
        if (hitIdx == 8) {
            m_confirmClear = false; m_confirmClearTimer = 0.0f;
            SetLibraryOpen(true);
            return;
        }
        if (hitIdx == 9) {
            m_confirmClear = false; m_confirmClearTimer = 0.0f;
            SaveCurrentToLibrary();
            return;
        }
        if (hitIdx == 10) { m_confirmClear = false; m_confirmClearTimer = 0.0f; m_hasPlaytestSpawnOverride = false; outPlaytest = true; return; }
        m_confirmClear = false;
        m_confirmClearTimer = 0.0f;
        return;
    }

    // 2. Bottom Palette Hit-Tests (y >= 266)
    int itemCount = 0;
    GetTabItems(m_activeTab, itemCount);
    const int totalPages = std::max(1, (itemCount + kPalettePerPage - 1) / kPalettePerPage);
    m_palettePage = std::max(0, std::min(totalPages - 1, m_palettePage));
    const float inspWCheck = kInspW;
    const float inspXCheck = baseW - inspWCheck - 4.0f;
    const bool overInspWheel = (m_selectedIndices.size() == 1 && HitRect(mx, my, inspXCheck, 28.0f, inspWCheck, kInspH)) ||
                               (m_selectedIndices.size() > 1 && HitRect(mx, my, inspXCheck, 28.0f, inspWCheck, kBatchInspH));
    if (std::fabs(wheel) > 0.1f) {
        if (my >= 266.0f) {
            m_activeItem = (m_activeItem + (wheel < 0 ? 1 : -1) + itemCount) % itemCount;
            m_palettePage = m_activeItem / kPalettePerPage;
            m_painting = false;
        } else if (my > 24.0f && my < 266.0f && !overInspWheel) {
            ZoomAtScreenPos(wheel > 0.0f ? 1.12f : (1.0f / 1.12f), mx, my);
        }
    }
    if (lClick && my >= 266.0f) {
        if (my <= 284.0f) {
            for (int t = 0; t < kTabCount; ++t) {
                if (HitRect(mx, my, 4.0f + t * 44.0f, 267.0f, 42.0f, 16.0f)) {
                    m_activeTab = t;
                    m_palettePage = 0;
                    m_activeItem = 0;
                    CancelActiveGesture();
                    return;
                }
            }
            if (totalPages > 1) {
                if (HitRect(mx, my, 228.0f, 267.0f, 16.0f, 16.0f)) {
                    m_palettePage = (m_palettePage + totalPages - 1) % totalPages;
                    m_activeItem = m_palettePage * kPalettePerPage;
                    m_painting = false;
                    return;
                }
                if (HitRect(mx, my, 272.0f, 267.0f, 16.0f, 16.0f)) {
                    m_palettePage = (m_palettePage + 1) % totalPages;
                    m_activeItem = m_palettePage * kPalettePerPage;
                    m_painting = false;
                    return;
                }
            }
        } else {
            int pageStart = m_palettePage * kPalettePerPage;
            int pageEnd = std::min(itemCount, pageStart + kPalettePerPage);
            int visCount = std::max(1, pageEnd - pageStart);
            float cellW = std::min(42.5f, (baseW - 8.0f) / (float)visCount);
            for (int k = 0; k < visCount; ++k) {
                if (HitRect(mx, my, 4.0f + k * cellW, 285.0f, cellW - 2.0f, 32.0f)) {
                    m_activeItem = pageStart + k;
                    m_toolMode = 0;
                    m_painting = false;
                    return;
                }
            }
        }
        return;
    }

    // 3. Right-side Inspector / Batch Actions Panel Hit-Tests
    const float inspW = kInspW;
    const float inspX = baseW - inspW - 4.0f;
    const bool singleSel = (m_selectedIndices.size() == 1);
    const bool multiSel = (m_selectedIndices.size() > 1);
    const bool inInspector = (singleSel && HitRect(mx, my, inspX, 28.0f, inspW, kInspH)) ||
                             (multiSel && HitRect(mx, my, inspX, 28.0f, inspW, kBatchInspH));
    if (lClick && multiSel && inInspector) {
        if (HitRect(mx, my, inspX + 8.0f, 52.0f, inspW - 16.0f, 20.0f)) FlipSelected(atlases);
        else if (HitRect(mx, my, inspX + 8.0f, 76.0f, inspW - 16.0f, 20.0f)) CloneSelected(atlases);
        else if (HitRect(mx, my, inspX + 8.0f, 100.0f, inspW - 16.0f, 20.0f)) DeleteSelected(atlases);
        else if (HitRect(mx, my, inspX + 8.0f, 124.0f, inspW - 16.0f, 20.0f)) { m_pickingParent = false; ClearSelection(); }
        else if (HitRect(mx, my, inspX + 8.0f, 148.0f, 96.0f, 20.0f)) {
            m_pickingParent = !m_pickingParent;
            if (m_pickingParent) { m_statusMsg = "PICK PARENT MODE"; m_statusTimer = 2.6f; }
        } else if (HitRect(mx, my, inspX + 108.0f, 148.0f, 48.0f, 20.0f)) {
            PushUndo();
            for (int si : m_selectedIndices) {
                if (si >= 0 && si < (int)m_data.rects.size()) m_data.rects[(size_t)si].parentUid = 0;
            }
            RebuildPreview(atlases);
            m_statusMsg = "UNLINKED PARENT";
            m_statusTimer = 1.5f;
        }
        return;
    }
    if (lClick && singleSel && inInspector) {
        auto& r = m_data.rects[(size_t)m_selectedIndices[0]];
        // Inspector tab bar (y=44..58)
        if (HitRect(mx, my, inspX + 5.0f, 44.0f, 75.0f, 14.0f)) { m_inspTab = 0; return; }
        if (HitRect(mx, my, inspX + 84.0f, 44.0f, 75.0f, 14.0f)) { m_inspTab = 1; return; }
        // Bottom fixed CLONE / DELETE row (y=244..260)
        if (HitRect(mx, my, inspX + 6.0f, 244.0f, 74.0f, 16.0f)) { CloneSelected(atlases); return; }
        if (HitRect(mx, my, inspX + 84.0f, 244.0f, 74.0f, 16.0f)) { DeleteSelected(atlases); return; }

        auto rowHit = [&](int row, float xOff, float w) {
            return HitRect(mx, my, inspX + xOff, 60.0f + row * 16.5f, w, 14.5f);
        };
        auto applyEdit = [&](auto fn) {
            PushUndo();
            fn();
            RebuildPreview(atlases);
        };
        if (m_inspTab == 0) {
            const float szStep = (m_gridSize == 5) ? 5.0f : 10.0f;
            if (rowHit(0, 6.0f, 74.0f))  applyEdit([&]() { r.flipX = r.flipX ? 0 : 1; });
            else if (rowHit(0, 84.0f, 74.0f)) applyEdit([&]() {
                r.rotated90 = r.rotated90 ? 0 : 1;
                float w = std::fabs(r.x2 - r.x1), h = std::fabs(r.y2 - r.y1);
                float cx = (r.x1 + r.x2) * 0.5f, cy = (r.y1 + r.y2) * 0.5f;
                r.x1 = cx - h * 0.5f; r.x2 = cx + h * 0.5f;
                r.y1 = cy - w * 0.5f; r.y2 = cy + w * 0.5f;
            });
            else if (rowHit(1, 46.0f, 15.0f))  ResizeSelected(-szStep, 0.0f, atlases);
            else if (rowHit(1, 62.0f, 15.0f))  ResizeSelected(szStep, 0.0f, atlases);
            else if (rowHit(1, 124.0f, 15.0f)) ResizeSelected(0.0f, -szStep, atlases);
            else if (rowHit(1, 140.0f, 15.0f)) ResizeSelected(0.0f, szStep, atlases);
            else if (rowHit(2, 111.0f, 22.0f)) applyEdit([&]() { r.aimAngle = WrapAimAngle(r.aimAngle - 45.0f * kDegToRad); });
            else if (rowHit(2, 137.0f, 22.0f)) applyEdit([&]() { r.aimAngle = WrapAimAngle(r.aimAngle + 45.0f * kDegToRad); });
            else if (rowHit(3, 111.0f, 22.0f)) applyEdit([&]() { r.moveVelX -= 40.0f; });
            else if (rowHit(3, 137.0f, 22.0f)) applyEdit([&]() { r.moveVelX += 40.0f; });
            else if (rowHit(4, 111.0f, 22.0f)) applyEdit([&]() { r.moveDurationX = std::max(0.0f, r.moveDurationX - 0.5f); });
            else if (rowHit(4, 137.0f, 22.0f)) applyEdit([&]() { r.moveDurationX += 0.5f; });
            else if (rowHit(5, 111.0f, 22.0f)) applyEdit([&]() { r.moveVelY -= 40.0f; });
            else if (rowHit(5, 137.0f, 22.0f)) applyEdit([&]() { r.moveVelY += 40.0f; });
            else if (rowHit(6, 111.0f, 22.0f)) applyEdit([&]() { r.moveDurationY = std::max(0.0f, r.moveDurationY - 0.5f); });
            else if (rowHit(6, 137.0f, 22.0f)) applyEdit([&]() { r.moveDurationY += 0.5f; });
            else if (rowHit(7, 111.0f, 22.0f)) applyEdit([&]() { r.movePauseX = r.movePauseY = std::max(0.0f, r.movePauseX - 0.25f); });
            else if (rowHit(7, 137.0f, 22.0f)) applyEdit([&]() { r.movePauseX = r.movePauseY = r.movePauseX + 0.25f; });
            else if (rowHit(8, 111.0f, 22.0f)) applyEdit([&]() { r.orbitRadius = std::max(0.0f, r.orbitRadius - 20.0f); });
            else if (rowHit(8, 137.0f, 22.0f)) applyEdit([&]() { r.orbitRadius += 20.0f; if (std::fabs(r.orbitSpeed) < 0.1f) r.orbitSpeed = 30.0f; });
            else if (rowHit(9, 111.0f, 22.0f)) applyEdit([&]() { float s = WinPlatform::IsKeyDown(VK_SHIFT) ? 20.0f : 5.0f; r.orbitSpeed = std::max(-200.0f, r.orbitSpeed - s); });
            else if (rowHit(9, 137.0f, 22.0f)) applyEdit([&]() { float s = WinPlatform::IsKeyDown(VK_SHIFT) ? 20.0f : 5.0f; r.orbitSpeed = std::min(200.0f, r.orbitSpeed + s); });
            else if (rowHit(10, 5.0f, 50.0f))  applyEdit([&]() { r.orbitPendulumMode = r.orbitPendulumMode ? 0 : 1; if (r.orbitAmp < 0.1f) r.orbitAmp = 1.0f; });
            else if (rowHit(10, 111.0f, 22.0f)) applyEdit([&]() { r.param1 -= 20.0f; });
            else if (rowHit(10, 137.0f, 22.0f)) applyEdit([&]() { r.param1 += 20.0f; });
        } else {
            // Tab 1: VISUAL / PARENT / COLLISION / LAYER / RGBA
            static constexpr int kPresetRgb[8][3] = {
                {255,255,255}, {60,245,255}, {255,70,210}, {255,215,60},
                {80,255,130},  {255,80,70},  {180,95,255}, {85,95,120}
            };
            if (rowHit(0, 5.0f, 96.0f)) {
                m_pickingParent = !m_pickingParent;
                if (m_pickingParent) { m_statusMsg = "PICK PARENT MODE"; m_statusTimer = 2.6f; }
            } else if (rowHit(0, 105.0f, 54.0f)) {
                UnlinkParent(m_selectedIndices[0], atlases);
            } else if (rowHit(1, 5.0f, 94.0f)) {
                int pIdx = FindRawIndexByUid(r.parentUid);
                if (pIdx >= 0) SelectSingle(pIdx);
            } else if (rowHit(1, 102.0f, 57.0f)) {
                int selIdx = m_selectedIndices[0];
                if (FindRawIndexByUid(r.parentUid) >= 0 || CountDirectChildren(selIdx) > 0) {
                    SelectFamily(selIdx);
                }
            } else if (rowHit(2, 5.0f, 154.0f)) {
                int wId = (int)GetWorldIdForLevel(GetThemeWorldLevel());
                const TypeInfo* ti = LookupTypeInfo((WorldId)wId, r.typeId);
                if (ti && ti->kind == RectKind::Decor) {
                    m_statusMsg = "DECOR IS ALWAYS PASSABLE";
                    m_statusTimer = 1.6f;
                } else {
                    applyEdit([&]() { r.isPassable = r.isPassable ? 0 : 1; });
                }
            } else if (rowHit(3, 111.0f, 22.0f)) {
                applyEdit([&]() { r.layer = std::max(-5, r.layer - 1); });
            } else if (rowHit(3, 137.0f, 22.0f)) {
                applyEdit([&]() { r.layer = std::min(20, r.layer + 1); });
            } else if (rowHit(4, 5.0f, 154.0f)) {
                for (int si = 0; si < 8; ++si) {
                    if (HitRect(mx, my, inspX + 6.0f + si * 19.0f, 60.0f + 4 * 16.5f, 17.5f, 14.5f)) {
                        applyEdit([&]() {
                            r.colorR = kPresetRgb[si][0];
                            r.colorG = kPresetRgb[si][1];
                            r.colorB = kPresetRgb[si][2];
                            if (r.colorA == 0) r.colorA = 255;
                        });
                        break;
                    }
                }
            } else if (rowHit(5, 111.0f, 22.0f)) applyEdit([&]() { r.colorR = std::max(0, r.colorR - 15); });
            else if (rowHit(5, 137.0f, 22.0f))   applyEdit([&]() { r.colorR = std::min(255, r.colorR + 15); });
            else if (rowHit(6, 111.0f, 22.0f))   applyEdit([&]() { r.colorG = std::max(0, r.colorG - 15); });
            else if (rowHit(6, 137.0f, 22.0f))   applyEdit([&]() { r.colorG = std::min(255, r.colorG + 15); });
            else if (rowHit(7, 111.0f, 22.0f))   applyEdit([&]() { r.colorB = std::max(0, r.colorB - 15); });
            else if (rowHit(7, 137.0f, 22.0f))   applyEdit([&]() { r.colorB = std::min(255, r.colorB + 15); });
            else if (rowHit(8, 111.0f, 22.0f))   applyEdit([&]() { r.colorA = std::max(0, r.colorA - 15); });
            else if (rowHit(8, 137.0f, 22.0f))   applyEdit([&]() { r.colorA = std::min(255, r.colorA + 15); });
            else if (rowHit(9, 5.0f, 36.0f))     applyEdit([&]() { r.colorA = 255; });
            else if (rowHit(9, 44.0f, 36.0f))    applyEdit([&]() { r.colorA = 128; });
            else if (rowHit(9, 83.0f, 39.0f))    applyEdit([&]() { r.colorA = 0; });
            else if (rowHit(9, 125.0f, 34.0f))   applyEdit([&]() { r.colorR = r.colorG = r.colorB = r.colorA = 255; });
        }
        return;
    }

    // 3.5 Compact Canvas Zoom Pill hit-test (top-left: x=6..82, y=28..44)
    if (lClick && !m_libraryOpen && !m_templateOpen && !m_bgPickerOpen && HitRect(mx, my, 6.0f, 28.0f, 76.0f, 16.0f)) {
        if (HitRect(mx, my, 6.0f, 28.0f, 16.0f, 16.0f)) {
            ZoomAtScreenPos(1.0f / 1.15f, baseW * 0.5f, baseH * 0.5f);
        } else if (HitRect(mx, my, 66.0f, 28.0f, 16.0f, 16.0f)) {
            ZoomAtScreenPos(1.15f, baseW * 0.5f, baseH * 0.5f);
        } else {
            SetZoom(kDefaultEditorZoom);
            m_statusMsg = "ZOOM 100%";
            m_statusTimer = 1.0f;
        }
        return;
    }

    // 4. Canvas Interaction (World space)
    float camLeft = m_camX - viewW * 0.5f;
    float camTop  = m_camY - viewH * 0.5f;
    float wx = camLeft + mx / m_zoom;
    float wy = camTop  + my / m_zoom;
    const bool onCanvas = (my > 24.0f && my < 266.0f && !inInspector);

    // Parent-picking mode overrides canvas click/right-click
    if (m_pickingParent) {
        if (rClick) {
            m_pickingParent = false;
            return;
        }
        if (lClick && onCanvas) {
            int target = PickRectAtWorld(wx, wy);
            if (target >= 0) {
                bool anyLinked = false;
                if (m_selectedIndices.size() == 1) {
                    anyLinked = LinkParent(m_selectedIndices[0], target, atlases);
                } else {
                    if (m_data.rects[(size_t)target].uid == 0) m_data.rects[(size_t)target].uid = NextUid();
                    int pUid = m_data.rects[(size_t)target].uid;
                    bool pushed = false;
                    for (int si : m_selectedIndices) {
                        if (si == target || si < 0 || si >= (int)m_data.rects.size()) continue;
                        if (m_data.rects[(size_t)si].uid == 0) m_data.rects[(size_t)si].uid = NextUid();
                        if (WouldCreateParentCycle(m_data.rects[(size_t)si].uid, pUid)) continue;
                        if (!pushed) { PushUndo(); pushed = true; }
                        m_data.rects[(size_t)si].parentUid = pUid;
                        anyLinked = true;
                    }
                    if (anyLinked) {
                        RebuildPreview(atlases);
                        m_statusMsg = "LINKED TO PARENT";
                        m_statusTimer = 1.8f;
                    } else {
                        m_statusMsg = "CYCLE DETECTED";
                        m_statusTimer = 1.8f;
                    }
                }
            }
            m_pickingParent = false;
            return;
        }
        return;
    }

    // Right-click hold continuous paint-erase (single undo step for entire stroke)
    if (rClick && onCanvas) {
        m_erasing = true;
        m_eraseUndoPushed = false;
        m_eraseCount = 0;
    }
    if (m_erasing && rDown && onCanvas) {
        int hit = PickRectAtWorld(wx, wy);
        if (hit >= 0 && hit < (int)m_data.rects.size()) {
            if (!m_eraseUndoPushed) {
                PushUndo();
                m_eraseUndoPushed = true;
            }
            int erasedUid = m_data.rects[(size_t)hit].uid;
            m_data.rects.erase(m_data.rects.begin() + hit);
            if (erasedUid != 0) {
                for (auto& surv : m_data.rects) {
                    if (surv.parentUid == erasedUid) surv.parentUid = 0;
                }
            }
            std::vector<int> updated;
            for (int si : m_selectedIndices) {
                if (si < hit) updated.push_back(si);
                else if (si > hit) updated.push_back(si - 1);
            }
            m_selectedIndices = std::move(updated);
            SyncSelectedIdx();
            RebuildPreview(atlases);
            m_eraseCount++;
        }
    } else if (m_erasing && !rDown) {
        if (m_eraseCount > 1) {
            m_statusMsg = "ERASED " + std::to_string(m_eraseCount) + " OBJECTS";
            m_statusTimer = 1.8f;
        } else if (m_eraseCount == 1) {
            m_statusMsg = "DELETED OBJECT";
            m_statusTimer = 1.2f;
        }
        m_erasing = false;
    }

    if (lClick && onCanvas) {
        const bool additiveSelect = shift || alt;
        const bool useSelectTool = (m_toolMode == 1) || additiveSelect;
        if (useSelectTool) {
            int hit = PickRectAtWorld(wx, wy);
            if (hit >= 0) {
                if (additiveSelect) {
                    ToggleSelection(hit);
                    size_t cnt = m_selectedIndices.size();
                    if (cnt == 0)      m_statusMsg = "SELECTION CLEARED";
                    else if (cnt == 1) m_statusMsg = "SELECTED 1 OBJECT";
                    else               m_statusMsg = "SELECTED " + std::to_string(cnt) + " OBJECTS";
                    m_statusTimer = 1.4f;
                } else if (!IsSelected(hit)) {
                    SelectSingle(hit);
                }
                // Pure precision pick while Alt is held: never accidentally nudge/drag on micro movement
                if (!alt && IsSelected(hit) && !m_selectedIndices.empty()) {
                    m_draggingRect = true;
                    m_dragUndoPushed = false;
                    m_dragAnchorWX = wx;
                    m_dragAnchorWY = wy;
                    m_dragBasePos.clear();
                    m_dragBasePos.reserve(m_selectedIndices.size());
                    for (int si : m_selectedIndices) {
                        const auto& r = m_data.rects[(size_t)si];
                        m_dragBasePos.push_back({ r.x1, r.y1 });
                    }
                }
            } else {
                m_boxSelecting = true;
                m_boxSelectAdditive = additiveSelect;
                m_boxStartWX = m_boxEndWX = wx;
                m_boxStartWY = m_boxEndWY = wy;
            }
        } else {
            int count = 0;
            GetTabItems(m_activeTab, count);
            if (m_activeItem >= 0 && m_activeItem < count) {
                const EditorPaletteItem it = ResolveThemedPaletteItem(m_activeTab, m_activeItem, m_themeIndex);
                if (it.isSpawn || it.isPortalPair) {
                    PlaceItemAt(wx, wy, atlases);
                } else {
                    float px = SnapCoord(wx - it.w * 0.5f);
                    float py = SnapCoord(wy - it.h * 0.5f);
                    PushUndo();
                    m_data.rects.push_back(MakePaletteRawRect(NextUid(), it, px, py));
                    SelectSingle((int)m_data.rects.size() - 1);
                    RebuildPreview(atlases);
                    m_painting = true;
                    m_paintOriginX = px;
                    m_paintOriginY = py;
                    m_paintCount = 1;
                }
            }
        }
    }

    // Left-click hold flush grid-paint (stepped by item size anchored at stroke origin)
    if (m_painting && lDown && onCanvas) {
        int count = 0;
        GetTabItems(m_activeTab, count);
        if (m_activeItem >= 0 && m_activeItem < count) {
            const EditorPaletteItem it = ResolveThemedPaletteItem(m_activeTab, m_activeItem, m_themeIndex);
            float stepX = std::max(10.0f, it.w);
            float stepY = std::max(10.0f, it.h);
            float gx = m_paintOriginX + std::round((wx - it.w * 0.5f - m_paintOriginX) / stepX) * stepX;
            float gy = m_paintOriginY + std::round((wy - it.h * 0.5f - m_paintOriginY) / stepY) * stepY;
            bool exists = false;
            for (const auto& er : m_data.rects) {
                if (er.typeId == it.typeId &&
                    std::fabs(er.x1 - gx) < 2.0f && std::fabs(er.y1 - gy) < 2.0f &&
                    std::fabs((er.x2 - er.x1) - it.w) < 2.0f && std::fabs((er.y2 - er.y1) - it.h) < 2.0f) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                m_data.rects.push_back(MakePaletteRawRect(NextUid(), it, gx, gy));
                SelectSingle((int)m_data.rects.size() - 1);
                RebuildPreview(atlases);
                m_paintCount++;
            }
        }
    } else if (m_painting && !lDown) {
        if (m_paintCount > 1) {
            m_statusMsg = "PAINTED " + std::to_string(m_paintCount) + " TILES";
            m_statusTimer = 1.8f;
        }
        m_painting = false;
    }

    // Marquee box selection
    if (m_boxSelecting) {
        if (lDown) {
            m_boxEndWX = wx;
            m_boxEndWY = wy;
        } else {
            m_boxSelecting = false;
            SelectBoxWorld(m_boxStartWX, m_boxStartWY, m_boxEndWX, m_boxEndWY, m_boxSelectAdditive);
        }
    }

    // Batch drag-move relative to initial anchor & base positions (zero drift, lazy PushUndo!)
    if (m_draggingRect && lDown && m_dragBasePos.size() == m_selectedIndices.size() && !m_selectedIndices.empty()) {
        float dx = SnapCoord(wx - m_dragAnchorWX);
        float dy = SnapCoord(wy - m_dragAnchorWY);
        bool willMove = false;
        for (size_t k = 0; k < m_selectedIndices.size(); ++k) {
            const auto& r = m_data.rects[(size_t)m_selectedIndices[k]];
            float nx = m_dragBasePos[k].first + dx;
            float ny = m_dragBasePos[k].second + dy;
            if (std::fabs(nx - r.x1) > 0.1f || std::fabs(ny - r.y1) > 0.1f) {
                willMove = true;
                break;
            }
        }
        if (willMove) {
            if (!m_dragUndoPushed) {
                PushUndo();
                m_dragUndoPushed = true;
            }
            for (size_t k = 0; k < m_selectedIndices.size(); ++k) {
                auto& r = m_data.rects[(size_t)m_selectedIndices[k]];
                float rw = r.x2 - r.x1;
                float rh = r.y2 - r.y1;
                float nx = m_dragBasePos[k].first + dx;
                float ny = m_dragBasePos[k].second + dy;
                r.x1 = nx; r.y1 = ny;
                r.x2 = nx + rw; r.y2 = ny + rh;
            }
            RebuildPreview(atlases);
        }
    } else if (!lDown) {
        m_draggingRect = false;
        m_dragUndoPushed = false;
        m_dragBasePos.clear();
    }
}

void LevelEditor::Draw(SpriteAtlasManager& atlases, const HgeFont& font) {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float viewW = baseW / m_zoom;
    const float viewH = baseH / m_zoom;
    const float camLeft = m_camX - viewW * 0.5f;
    const float camTop  = m_camY - viewH * 0.5f;

    // 1. Background (inside HDR Scene Pass so F6 Shader controls preview live in Editor)
    PostFxParams edFx = WinPlatform::GetPostFxParams();
    edFx.activeThemeIdx = m_themeIndex;
    edFx.timeSec = m_animTime;
    edFx.slowMoAmount = 0.0f;
    edFx.shockwaveProgress = 0.0f;
    edFx.shockwaveStrength = 0.0f;
    edFx.lightCount = 0;
    if (edFx.masterEnabled && (edFx.darkLightMode == 2 || edFx.darkLightMode == 3 || (edFx.darkLightMode == 0 && m_themeIndex == 8))) {
        auto pushEdLight = [&](float wx, float wy, float radWorld, float intensity, float r, float g, float b) {
            if (edFx.lightCount >= 16) return;
            float u = (wx - camLeft) / viewW;
            float v = (wy - camTop) / viewH;
            float radNorm = radWorld / viewH;
            if (u < -radNorm || u > 1.0f + radNorm || v < -radNorm || v > 1.0f + radNorm) return;
            ShaderLight2D& l = edFx.lights[edFx.lightCount++];
            l.u = u;
            l.v = v;
            l.radius = radNorm;
            l.intensity = intensity;
            l.r = r; l.g = g; l.b = b;
            l.pad = 0.0f;
        };
        float spWX = (float)ReadFooterInt(m_data.footer, 56);
        float spWY = (float)ReadFooterInt(m_data.footer, 60);
        pushEdLight(spWX, spWY, 255.0f, 1.15f, 1.15f, 1.05f, 0.88f);
        for (const auto& pr : m_previewRects) {
            if (edFx.lightCount >= 16) break;
            if (pr.typeId == 70) {
                pushEdLight(pr.centerX, pr.centerY, 175.0f, 1.05f, 1.25f, 0.96f, 0.56f);
            } else if (pr.typeId == 74) {
                pushEdLight(pr.centerX, pr.centerY, 240.0f, 1.20f, 1.28f, 1.04f, 0.66f);
            } else if (pr.typeId == 258) {
                pushEdLight(pr.centerX, pr.y2 + 26.0f, 210.0f, 1.12f, 1.08f, 1.15f, 1.28f);
            } else if (pr.mech == MechType::LavaPillar || pr.mech == MechType::Flamer) {
                pushEdLight(pr.centerX, pr.centerY, 145.0f, 1.08f, 1.32f, 0.52f, 0.18f);
            } else if (pr.kind == RectKind::ExitDoor) {
                pushEdLight(pr.centerX, pr.centerY, 200.0f, 1.08f, 0.48f, 1.18f, 0.68f);
            } else if (pr.mech == MechType::ShrinkPortal || pr.typeId == 652) {
                pushEdLight(pr.centerX, pr.centerY, 135.0f, 1.04f, 1.18f, 0.36f, 1.32f);
            } else if (pr.mech == MechType::GrowPortal || pr.typeId == 653) {
                pushEdLight(pr.centerX, pr.centerY, 135.0f, 1.04f, 0.32f, 1.28f, 0.52f);
            } else if (pr.kind == RectKind::Portal) {
                pushEdLight(pr.centerX, pr.centerY, 140.0f, 1.02f, 0.38f, 0.96f, 1.32f);
            } else if (pr.kind == RectKind::Collectible || pr.kind == RectKind::SecretItem) {
                pushEdLight(pr.centerX, pr.centerY, 130.0f, 0.92f, 1.20f, 0.96f, 0.38f);
            }
        }
    }
    WinPlatform::SetPostFxParams(edFx);
    WinPlatform::BeginScenePass(0.10f, 0.13f, 0.20f);
    WinPlatform::SetOrthoProjection(baseW, baseH);
    if (m_bgTex.id) {
        const float tileW = 480.0f;
        const bool mirrorWrap = (m_loadedBgId >= 40);
        float rawScroll = camLeft * 0.15f;
        if (mirrorWrap) {
            float baseIdx = std::floor(rawScroll / tileW);
            float scroll = rawScroll - baseIdx * tileW;
            int idx = (int)baseIdx;
            for (float x = -scroll; x < baseW; x += tileW, ++idx) {
                bool flip = ((idx & 1) != 0);
                WinPlatform::DrawTexturedQuad(m_bgTex.id, x, 0.0f, tileW, baseH,
                                              flip ? 1.0f : 0.0f, 0.0f, flip ? 0.0f : 1.0f, 1.0f, m_bgTint);
            }
        } else {
            float scroll = std::fmod(rawScroll, tileW);
            if (scroll < 0.0f) scroll += tileW;
            for (float x = -scroll; x < baseW; x += tileW) {
                WinPlatform::DrawTexturedQuad(m_bgTex.id, x, 0.0f, tileW, baseH, 0.0f, 0.0f, 1.0f, 1.0f, m_bgTint);
            }
        }
    } else {
        WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.10f, 0.13f, 0.20f, 1.0f});
    }
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.03f, 0.05f, 0.10f, 0.16f});

    // 2. World space canvas (dynamic free zoom)
    WinPlatform::SetOrthoProjection(viewW, viewH);

    // Subtle adaptive snap grid overlay
    if (m_gridSize >= 5) {
        float gStep = (m_gridSize == 5) ? 10.0f : (float)m_gridSize;
        while (gStep * m_zoom < 6.0f) gStep *= 2.0f;
        float gx0 = std::floor(camLeft / gStep) * gStep;
        float gy0 = std::floor(camTop / gStep) * gStep;
        Color4 gCol{ 1.0f, 1.0f, 1.0f, (m_gridSize == 5) ? 0.08f : 0.10f };
        for (float gx = gx0; gx < camLeft + viewW + gStep; gx += gStep) {
            WinPlatform::DrawQuad(gx - camLeft, 0.0f, 0.8f / m_zoom * kDefaultEditorZoom, viewH, gCol);
        }
        for (float gy = gy0; gy < camTop + viewH + gStep; gy += gStep) {
            WinPlatform::DrawQuad(0.0f, gy - camTop, viewW, 0.8f / m_zoom * kDefaultEditorZoom, gCol);
        }
    }

    // Draw all rects using real GameRect sprites
    const bool hasSelection = !m_selectedIndices.empty();
    for (size_t i = 0; i < m_previewRects.size(); ++i) {
        const GameRect& pr = m_previewRects[i];
        pr.Draw(atlases, camLeft, camTop, m_animTime, false, 1.0f);
        int rawIdx = m_previewToRawIdx[i];
        const auto& raw = m_data.rects[(size_t)rawIdx];
        float cx = (raw.x1 + raw.x2) * 0.5f - camLeft;
        float cy = (raw.y1 + raw.y2) * 0.5f - camTop;

        // Track & Orbit preview arrows (matches exact NDK ping-pong flip on leg 1)
        if (raw.moveDurationX > 0.01f || raw.moveDurationY > 0.01f) {
            int dX = raw.moveDirX ? raw.moveDirX : 1;
            int dY = raw.moveDirY ? raw.moveDirY : 1;
            int effX = raw.resetOnLoopX ? dX : -dX;
            int effY = raw.resetOnLoopY ? dY : -dY;
            float ex = cx + (float)effX * raw.moveVelX * raw.moveDurationX;
            float ey = cy + (float)effY * raw.moveVelY * raw.moveDurationY;
            float minX = std::min(cx, ex), maxX = std::max(cx, ex);
            float minY = std::min(cy, ey), maxY = std::max(cy, ey);
            if (maxX >= -16.0f && minX <= viewW + 16.0f && maxY >= -16.0f && minY <= viewH + 16.0f) {
                DrawLineSeg(cx, cy, ex, ey, 2.0f, {0.30f, 0.96f, 1.0f, 0.82f});
                WinPlatform::DrawQuad(ex - 4.0f, ey - 4.0f, 8.0f, 8.0f, {1.0f, 0.92f, 0.28f, 0.92f});
            }
        }
        if (std::fabs(raw.orbitSpeed) > 0.001f && raw.orbitRadius > 0.5f) {
            float rad = raw.orbitRadius;
            if (cx + rad >= -16.0f && cx - rad <= viewW + 16.0f &&
                cy + rad >= -16.0f && cy - rad <= viewH + 16.0f) {
                constexpr int segs = 20;
                float prevX = cx;
                float prevY = cy + rad;
                for (int s = 1; s <= segs; ++s) {
                    float a = (float)s / (float)segs * 6.2831853f;
                    float nx = cx + std::sin(a) * rad;
                    float ny = cy + std::cos(a) * rad;
                    DrawLineSeg(prevX, prevY, nx, ny, 1.5f, {1.0f, 0.65f, 0.20f, 0.65f});
                    prevX = nx;
                    prevY = ny;
                }
                float liveAng = m_animTime * raw.orbitSpeed * 0.05f + raw.orbitPhase;
                float px = cx + std::sin(liveAng) * rad;
                float py = cy + std::cos(liveAng) * rad;
                DrawLineSeg(cx, cy, px, py, 1.2f, {1.0f, 0.85f, 0.35f, 0.70f});
                WinPlatform::DrawQuad(px - 3.0f, py - 3.0f, 6.0f, 6.0f, {1.0f, 0.92f, 0.30f, 0.96f});
            }
        }
        if (raw.colorA == 0) {
            float sx = pr.x1 - camLeft;
            float sy = pr.y1 - camTop;
            float sw = pr.Width();
            float sh = pr.Height();
            WinPlatform::DrawQuad(sx, sy, sw, sh, {0.35f, 0.88f, 1.0f, 0.22f});
            DrawRectOutline(sx, sy, sw, sh, 1.2f, {0.42f, 0.94f, 1.0f, 0.82f});
            font.Render(sx + 2.0f, sy + 2.0f, "HID", 0.18f, {0.72f, 0.98f, 1.0f, 0.95f});
        }
    }

    // High-contrast, always-on-top selection & bidirectional binding overlays
    const float selPulse = 0.5f + 0.5f * std::sin(m_animTime * 6.5f);
    const float zScale = std::max(0.65f, std::min(2.2f, kDefaultEditorZoom / m_zoom));
    auto drawWorldTag = [&](float x, float y, const char* txt, const Color4& fg, const Color4& border) {
        float sc = 0.175f * std::max(0.8f, std::min(1.35f, zScale));
        float tw = font.GetStringWidth(txt, sc) + 5.0f * zScale;
        float th = 10.5f * zScale;
        WinPlatform::DrawQuad(x - 1.0f, y - th - 1.0f, tw, th, {0.03f, 0.05f, 0.11f, 0.88f});
        DrawRectOutline(x - 1.0f, y - th - 1.0f, tw, th, 0.9f * zScale, border);
        font.Render(x + 1.5f, y - th + 0.4f, txt, sc, fg);
    };

    std::vector<int> relAnc, relDesc;
    std::unordered_set<int> familySet;
    if (hasSelection) {
        CollectRelatedBindings(relAnc, relDesc);
        familySet.insert(m_selectedIndices.begin(), m_selectedIndices.end());
        familySet.insert(relAnc.begin(), relAnc.end());
        familySet.insert(relDesc.begin(), relDesc.end());
    }
    for (int ai : relAnc) {
        const auto& ar = m_data.rects[(size_t)ai];
        float sx = ar.x1 - camLeft, sy = ar.y1 - camTop;
        float sw = std::fabs(ar.x2 - ar.x1), sh = std::fabs(ar.y2 - ar.y1);
        WinPlatform::DrawQuad(sx, sy, sw, sh, {1.0f, 0.82f, 0.22f, 0.13f});
        DrawRectOutline(sx - 2.6f * zScale, sy - 2.6f * zScale, sw + 5.2f * zScale, sh + 5.2f * zScale, 3.0f * zScale, {0.02f, 0.04f, 0.09f, 0.90f});
        DrawRectOutline(sx - 1.8f * zScale, sy - 1.8f * zScale, sw + 3.6f * zScale, sh + 3.6f * zScale, 2.0f * zScale, {1.0f, 0.84f, 0.24f, 0.98f});
        drawWorldTag(sx, sy - 2.8f * zScale, Loc::L("PARENT", "父体"), {1.0f, 0.92f, 0.42f, 1.0f}, {1.0f, 0.84f, 0.24f, 0.92f});
    }
    for (int di : relDesc) {
        const auto& dr = m_data.rects[(size_t)di];
        float sx = dr.x1 - camLeft, sy = dr.y1 - camTop;
        float sw = std::fabs(dr.x2 - dr.x1), sh = std::fabs(dr.y2 - dr.y1);
        WinPlatform::DrawQuad(sx, sy, sw, sh, {0.96f, 0.44f, 1.0f, 0.13f});
        DrawRectOutline(sx - 2.6f * zScale, sy - 2.6f * zScale, sw + 5.2f * zScale, sh + 5.2f * zScale, 3.0f * zScale, {0.02f, 0.04f, 0.09f, 0.90f});
        DrawRectOutline(sx - 1.8f * zScale, sy - 1.8f * zScale, sw + 3.6f * zScale, sh + 3.6f * zScale, 2.0f * zScale, {0.96f, 0.44f, 1.0f, 0.98f});
        drawWorldTag(sx, sy - 2.8f * zScale, Loc::L("CHILD", "子体"), {1.0f, 0.72f, 1.0f, 1.0f}, {0.96f, 0.44f, 1.0f, 0.92f});
    }
    for (size_t i = 0; i < m_data.rects.size(); ++i) {
        const auto& child = m_data.rects[i];
        if (child.parentUid == 0) continue;
        int pIdx = FindRawIndexByUid(child.parentUid);
        if (pIdx < 0) continue;
        const auto& par = m_data.rects[(size_t)pIdx];
        float px = (par.x1 + par.x2) * 0.5f - camLeft;
        float py = (par.y1 + par.y2) * 0.5f - camTop;
        float cx = (child.x1 + child.x2) * 0.5f - camLeft;
        float cy = (child.y1 + child.y2) * 0.5f - camTop;
        bool inFamily = hasSelection && familySet.count((int)i) && familySet.count(pIdx);
        float lineW = (inFamily ? 2.8f : (hasSelection ? 1.2f : 1.5f)) * zScale;
        Color4 lineCol = inFamily ? Color4{1.0f, 0.42f, 0.96f, 0.96f}
                                  : Color4{0.74f, 0.46f, 1.0f, hasSelection ? 0.28f : 0.44f};
        DrawLineSeg(px, py, cx, cy, lineW, lineCol);
        // Directional midpoint arrow (Parent -> Child) on active family links
        if (inFamily) {
            float dx = cx - px, dy = cy - py;
            float len = std::hypot(dx, dy);
            if (len > 14.0f) {
                float ux = dx / len, uy = dy / len;
                float ax = px + dx * 0.60f, ay = py + dy * 0.60f;
                float nx = -uy, ny = ux;
                DrawLineSeg(ax, ay, ax - ux * 6.5f * zScale + nx * 4.5f * zScale, ay - uy * 6.5f * zScale + ny * 4.5f * zScale, 2.0f * zScale, {1.0f, 0.92f, 0.36f, 0.98f});
                DrawLineSeg(ax, ay, ax - ux * 6.5f - nx * 4.5f * zScale, ay - uy * 6.5f - ny * 4.5f * zScale, 2.0f * zScale, {1.0f, 0.92f, 0.36f, 0.98f});
            }
        }
        WinPlatform::DrawRotatedQuad(px, py, (inFamily ? 8.5f : 6.0f) * zScale, (inFamily ? 8.5f : 6.0f) * zScale, 45.0f,
                                     {1.0f, 0.88f, 0.28f, inFamily ? 1.0f : (hasSelection ? 0.48f : 0.72f)});
        WinPlatform::DrawQuad(cx - 2.5f * zScale, cy - 2.5f * zScale, 5.0f * zScale, 5.0f * zScale,
                              {0.32f, 0.96f, 1.0f, inFamily ? 1.0f : (hasSelection ? 0.48f : 0.76f)});
    }

    // Selected-object triple-layer high-contrast deep-crimson frames drawn LAST (never occluded by neighboring tiles!)
    if (hasSelection) {
        const Color4 crimsonCol{ 0.84f + 0.14f * selPulse, 0.07f + 0.05f * selPulse, 0.12f + 0.06f * selPulse, 1.0f };
        for (int rawIdx : m_selectedIndices) {
            if (rawIdx < 0 || rawIdx >= (int)m_data.rects.size()) continue;
            const auto& raw = m_data.rects[(size_t)rawIdx];
            float sx = std::min(raw.x1, raw.x2) - camLeft;
            float sy = std::min(raw.y1, raw.y2) - camTop;
            float sw = std::fabs(raw.x2 - raw.x1);
            float sh = std::fabs(raw.y2 - raw.y1);
            if (sx + sw < -24.0f || sx > viewW + 24.0f || sy + sh < -24.0f || sy > viewH + 24.0f) continue;

            // Pulsing translucent deep-crimson wash
            WinPlatform::DrawQuad(sx, sy, sw, sh, {0.82f, 0.06f, 0.12f, 0.18f + 0.08f * selPulse});
            // Dark burgundy contrast rim -> Bold pulsing deep-crimson frame -> Crisp inner rose-white rim
            DrawRectOutline(sx - 3.4f * zScale, sy - 3.4f * zScale, sw + 6.8f * zScale, sh + 6.8f * zScale,
                            3.6f * zScale, {0.14f, 0.01f, 0.03f, 0.96f});
            DrawRectOutline(sx - 2.0f * zScale, sy - 2.0f * zScale, sw + 4.0f * zScale, sh + 4.0f * zScale,
                            2.8f * zScale, crimsonCol);
            DrawRectOutline(sx - 0.6f * zScale, sy - 0.6f * zScale, sw + 1.2f * zScale, sh + 1.2f * zScale,
                            1.0f * zScale, {1.0f, 0.82f, 0.84f, 0.86f});

            // 4 crisp corner handle squares (clamped proportionally for tiny 10x10 blocks)
            float pip = std::min(5.4f * zScale, std::min(sw, sh) * 0.34f);
            float pipO = pip + 2.0f * zScale;
            float cxArr[2] = { sx - 2.0f * zScale, sx + sw + 2.0f * zScale };
            float cyArr[2] = { sy - 2.0f * zScale, sy + sh + 2.0f * zScale };
            for (int ci = 0; ci < 2; ++ci) {
                for (int cj = 0; cj < 2; ++cj) {
                    WinPlatform::DrawQuad(cxArr[ci] - pipO * 0.5f, cyArr[cj] - pipO * 0.5f, pipO, pipO, {0.14f, 0.01f, 0.03f, 0.96f});
                    WinPlatform::DrawQuad(cxArr[ci] - pip * 0.5f, cyArr[cj] - pip * 0.5f, pip, pip, {0.98f, 0.24f, 0.28f, 1.0f});
                }
            }
            if (raw.isPassable != 0) {
                int wId = (int)GetWorldIdForLevel(GetThemeWorldLevel());
                const TypeInfo* ti = LookupTypeInfo((WorldId)wId, raw.typeId);
                if (!ti || ti->kind != RectKind::Decor) {
                    drawWorldTag(sx, sy - 3.6f * zScale, "PASS", {1.0f, 0.84f, 0.36f, 1.0f}, {1.0f, 0.78f, 0.30f, 0.92f});
                }
            }
        }
    }

    // Marquee box-selection overlay
    if (m_boxSelecting) {
        float bx1 = std::min(m_boxStartWX, m_boxEndWX) - camLeft;
        float by1 = std::min(m_boxStartWY, m_boxEndWY) - camTop;
        float bw = std::fabs(m_boxEndWX - m_boxStartWX);
        float bh = std::fabs(m_boxEndWY - m_boxStartWY);
        WinPlatform::DrawQuad(bx1, by1, bw, bh, {0.25f, 0.85f, 1.0f, 0.22f});
        DrawRectOutline(bx1, by1, bw, bh, 1.6f, {0.40f, 0.95f, 1.0f, 0.95f});
    }

    // Draw Hero Spawn marker
    float spX = (float)ReadFooterInt(m_data.footer, 56) - camLeft;
    float spY = (float)ReadFooterInt(m_data.footer, 60) - camTop;
    atlases.DrawSpriteCentered("hero_breath_01", spX + 7.0f, spY + 12.0f, 0.48f, 0.48f, 0.0f, {0.55f, 1.0f, 0.72f, 0.90f});
    DrawRectOutline(spX - 1.0f, spY - 1.0f, 15.0f, 25.0f, 1.4f, {0.32f, 1.0f, 0.56f, 0.90f});
    font.Render(spX - 8.0f, spY - 15.0f, Loc::L("SPAWN", "出生点"), 0.22f, {0.35f, 1.0f, 0.56f, 1.0f});

    // Ghost cursor placement / eraser preview (hidden over modals & right inspector)
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    const float inspWDraw = kInspW;
    const float inspXDraw = baseW - inspWDraw - 4.0f;
    const bool inInspectorDraw = (m_selectedIndices.size() == 1 && HitRect(mx, my, inspXDraw, 28.0f, inspWDraw, kInspH)) ||
                                 (m_selectedIndices.size() > 1 && HitRect(mx, my, inspXDraw, 28.0f, inspWDraw, kBatchInspH));
    if (!m_libraryOpen && !m_templateOpen && !m_bgPickerOpen && !inInspectorDraw && m_pickingParent && my > 24.0f && my < 266.0f && !m_selectedIndices.empty()) {
        float wxCur = camLeft + mx / m_zoom;
        float wyCur = camTop + my / m_zoom;
        int hov = PickRectAtWorld(wxCur, wyCur);
        float tx = mx / m_zoom;
        float ty = my / m_zoom;
        bool valid = true;
        if (hov >= 0) {
            const auto& hr = m_data.rects[(size_t)hov];
            tx = (hr.x1 + hr.x2) * 0.5f - camLeft;
            ty = (hr.y1 + hr.y2) * 0.5f - camTop;
            for (int si : m_selectedIndices) {
                if (si == hov || WouldCreateParentCycle(m_data.rects[(size_t)si].uid, hr.uid)) {
                    valid = false;
                    break;
                }
            }
            DrawRectOutline(hr.x1 - camLeft - 2.0f, hr.y1 - camTop - 2.0f,
                            (hr.x2 - hr.x1) + 4.0f, (hr.y2 - hr.y1) + 4.0f,
                            2.4f, valid ? Color4{0.35f, 1.0f, 0.55f, 0.98f} : Color4{1.0f, 0.28f, 0.28f, 0.98f});
        }
        Color4 rCol = valid ? Color4{1.0f, 0.42f, 0.96f, 0.92f} : Color4{1.0f, 0.30f, 0.30f, 0.92f};
        for (int si : m_selectedIndices) {
            const auto& sr = m_data.rects[(size_t)si];
            float scx = (sr.x1 + sr.x2) * 0.5f - camLeft;
            float scy = (sr.y1 + sr.y2) * 0.5f - camTop;
            DrawLineSeg(scx, scy, tx, ty, 2.2f, rCol);
        }
    } else if (!m_libraryOpen && !m_templateOpen && !m_bgPickerOpen && !inInspectorDraw && m_erasing && my > 24.0f && my < 266.0f) {
        float ex = mx / m_zoom - 10.0f;
        float ey = my / m_zoom - 10.0f;
        WinPlatform::DrawQuad(ex, ey, 20.0f, 20.0f, {0.95f, 0.22f, 0.22f, 0.28f});
        DrawRectOutline(ex, ey, 20.0f, 20.0f, 1.8f, {1.0f, 0.35f, 0.35f, 0.95f});
    } else if (!m_libraryOpen && !m_templateOpen && !m_bgPickerOpen && !inInspectorDraw && WinPlatform::IsKeyDown(VK_MENU) && !m_boxSelecting && my > 24.0f && my < 266.0f) {
        // Alt+Click precision multi-select hover preview (suppresses placement ghost even in PLACE mode)
        int hov = PickRectAtWorld(camLeft + mx / m_zoom, camTop + my / m_zoom);
        if (hov >= 0) {
            const auto& hr = m_data.rects[(size_t)hov];
            bool already = IsSelected(hov);
            float hx = hr.x1 - camLeft, hy = hr.y1 - camTop;
            float hw = std::fabs(hr.x2 - hr.x1), hh = std::fabs(hr.y2 - hr.y1);
            Color4 hCol = already ? Color4{1.0f, 0.36f, 0.36f, 0.98f} : Color4{0.30f, 1.0f, 0.56f, 0.98f};
            WinPlatform::DrawQuad(hx, hy, hw, hh, {hCol.r, hCol.g, hCol.b, 0.22f});
            DrawRectOutline(hx - 3.0f * zScale, hy - 3.0f * zScale, hw + 6.0f * zScale, hh + 6.0f * zScale, 3.2f * zScale, {0.02f, 0.04f, 0.09f, 0.92f});
            DrawRectOutline(hx - 2.0f * zScale, hy - 2.0f * zScale, hw + 4.0f * zScale, hh + 4.0f * zScale, 2.2f * zScale, hCol);
            drawWorldTag(hx, hy - 3.0f * zScale, already ? Loc::L("-OUT", "-消") : Loc::L("+SEL", "+选"), hCol, hCol);
        }
    } else if (!m_libraryOpen && !m_templateOpen && !m_bgPickerOpen && !inInspectorDraw && m_toolMode == 0 && !m_boxSelecting && my > 24.0f && my < 266.0f) {
        int itemCount = 0;
        GetTabItems(m_activeTab, itemCount);
        if (m_activeItem >= 0 && m_activeItem < itemCount) {
            const EditorPaletteItem it = ResolveThemedPaletteItem(m_activeTab, m_activeItem, m_themeIndex);
            if (it.isSpawn) {
                float wx = SnapCoord(camLeft + mx / m_zoom) - camLeft;
                float wy = SnapCoord(camTop + my / m_zoom) - camTop;
                atlases.DrawSpriteCentered("hero_breath_01", wx + 7.0f, wy + 12.0f, 0.48f, 0.48f, 0.0f, {0.55f, 1.0f, 0.72f, 0.56f});
                DrawRectOutline(wx - 1.0f, wy - 1.0f, 15.0f, 25.0f, 1.2f, {0.35f, 1.0f, 0.56f, 0.85f});
            } else {
                float wx = SnapCoord(camLeft + mx / m_zoom - it.w * 0.5f) - camLeft;
                float wy = SnapCoord(camTop + my / m_zoom - it.h * 0.5f) - camTop;
                if (it.previewSprite && it.previewSprite[0]) {
                    atlases.DrawSprite(it.previewSprite, wx, wy, it.w, it.h, false, 0.0f, {1, 1, 1, 0.55f}, false);
                }
                DrawRectOutline(wx, wy, it.w, it.h, 1.2f, {0.42f, 0.96f, 1.0f, 0.78f});
            }
        }
    }

    // 3. UI Overlay (baseW x baseH, sharp above Scene Post-FX)
    WinPlatform::EndScenePass();
    WinPlatform::SetOrthoProjection(baseW, baseH);
    const float pulse = 0.5f + 0.5f * std::sin(m_animTime * 5.2f);

    // Compact Canvas Zoom Pill (top-left of canvas, hidden when modal open)
    if (!m_libraryOpen && !m_templateOpen && !m_bgPickerOpen) {
        DrawEdButton(6.0f, 28.0f, 16.0f, 16.0f,
                     {0.16f, 0.24f, 0.40f, 0.92f}, {0.09f, 0.14f, 0.24f, 0.92f},
                     {0.42f, 0.70f, 0.96f, 0.82f}, false, 0.8f);
        DrawEdCenteredInBox(font, 6.0f, 28.0f, 16.0f, 16.0f, "-", 0.24f, {1, 1, 1, 1}, 1.0f, 1.0f);
        DrawEdRecessedBox(23.0f, 28.0f, 42.0f, 16.0f,
                          {0.03f, 0.06f, 0.13f, 0.90f}, {0.38f, 0.66f, 0.92f, 0.82f});
        char zBuf[16];
        std::snprintf(zBuf, sizeof(zBuf), "%d%%", (int)std::round(m_zoom / kDefaultEditorZoom * 100.0f));
        DrawEdCenteredInBox(font, 23.0f, 28.0f, 42.0f, 16.0f, zBuf, 0.205f, {0.82f, 0.96f, 1.0f, 1.0f}, 2.0f, 1.0f);
        DrawEdButton(66.0f, 28.0f, 16.0f, 16.0f,
                     {0.16f, 0.24f, 0.40f, 0.92f}, {0.09f, 0.14f, 0.24f, 0.92f},
                     {0.42f, 0.70f, 0.96f, 0.82f}, false, 0.8f);
        DrawEdCenteredInBox(font, 66.0f, 28.0f, 16.0f, 16.0f, "+", 0.24f, {1, 1, 1, 1}, 1.0f, 1.0f);
    }

    // Top Toolbar (11 buttons, unified 4-zone order, centered 480px span)
    {
        Color4 tbTop, tbBot, tbEdge, tbMid;
        UiTheme::GetTopBarStyle(tbTop, tbBot, tbEdge, tbMid);
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 24.0f, tbTop, tbBot);
        DrawEdSplitHairline(0.0f, 23.0f, baseW, 1.5f, tbEdge, tbMid);
        UiTheme::DrawHazardStripeBar(0.0f, 23.0f, baseW, 1.8f, 0.88f);
    }
    WinPlatform::DrawGradientQuad(0.0f, 24.5f, baseW, 4.0f,
                                  {0.0f, 0.0f, 0.0f, 0.28f}, {0.0f, 0.0f, 0.0f, 0.0f});
    const float topOx = (baseW - 480.0f) * 0.5f;
    float bx = topOx + 3.0f;
    int btnIdx = 0;
    const bool anyModal = (m_libraryOpen || m_templateOpen || m_bgPickerOpen);
    const bool isPaper = (UiTheme::GetSkin() == UiTheme::Paper);
    const bool isInkWash = (UiTheme::GetSkin() == UiTheme::InkWash);
    const bool isLightSemantic = (isPaper || isInkWash);
    const Color4 divCol = UiTheme::IsLightSkin() ? Color4{0.34f, 0.28f, 0.22f, 0.34f}
                                                 : Color4{0.62f, 0.78f, 0.96f, 0.26f};
    auto drawBtn = [&](const char* lbl,
                       const Color4& topBg, const Color4& botBg,
                       const Color4& borderCol, const Color4& fg = {1, 1, 1, 1},
                       bool glow = false, bool bypassTheme = false) {
        const int idx = btnIdx++;
        const float w = kTopBtnW[idx];
        const bool hov = (!anyModal && HitRect(mx, my, bx, 2.0f, w, 19.5f));
        Color4 tBg = topBg, bBg = botBg, brd = borderCol;
        if (hov) {
            tBg.r = std::min(1.0f, tBg.r + 0.06f);
            tBg.g = std::min(1.0f, tBg.g + 0.06f);
            tBg.b = std::min(1.0f, tBg.b + 0.06f);
            bBg.r = std::min(1.0f, bBg.r + 0.05f);
            bBg.g = std::min(1.0f, bBg.g + 0.05f);
            bBg.b = std::min(1.0f, bBg.b + 0.05f);
            brd.a = std::min(1.0f, brd.a + 0.08f);
        }
        DrawEdButton(bx, 2.0f, w, 19.5f, tBg, bBg, brd, glow, 1.2f, bypassTheme);
        DrawEdCenteredInBox(font, bx, 2.0f, w, 19.5f, lbl, 0.225f, fg, 3.0f, 2.0f, bypassTheme);
        const float gap = TopBtnGapAfter(idx);
        if (idx == 0 || idx == 6 || idx == 9) {
            WinPlatform::DrawQuad(bx + w + 1.5f, 6.0f, 1.0f, 12.0f, divCol);
        }
        bx += w + gap;
    };
    const Color4 neuTop{0.20f, 0.26f, 0.38f, 0.96f};
    const Color4 neuBot{0.11f, 0.15f, 0.24f, 0.96f};
    const Color4 neuBrd{0.38f, 0.52f, 0.72f, 0.86f};
    const Color4 neuFg {0.92f, 0.96f, 1.00f, 1.00f};

    char gridBuf[32], themeBuf[48], lvlsBuf[32];
    std::snprintf(gridBuf, sizeof(gridBuf), m_gridSize > 1 ? Loc::L("GRID:%d", "网格:%d") : Loc::L("GRID:OFF", "网格:关"), m_gridSize);
    std::snprintf(themeBuf, sizeof(themeBuf), Loc::L("BG:%s", "背景:%s"), ThemeCatalog::GetBgDisplayName(GetCurrentBgId()));
    std::snprintf(lvlsBuf, sizeof(lvlsBuf), Loc::L("LIB(%d)", "关卡库(%d)"), (int)m_library.size());

    // Group 1: Navigation
    drawBtn(Loc::L("<MENU", "<返回"), neuTop, neuBot, neuBrd, neuFg);

    // Group 2: Build & Canvas
    if (isLightSemantic) {
        if (m_toolMode == 0) {
            drawBtn(Loc::L("PLACE", "放置"),
                    isPaper ? Color4{0.70f, 0.81f, 0.88f, 0.98f} : Color4{0.76f, 0.85f, 0.93f, 0.98f},
                    isPaper ? Color4{0.57f, 0.70f, 0.79f, 0.98f} : Color4{0.64f, 0.76f, 0.87f, 0.98f},
                    isPaper ? Color4{0.25f, 0.44f, 0.58f, 0.96f} : Color4{0.24f, 0.40f, 0.56f, 0.96f},
                    isPaper ? Color4{0.10f, 0.20f, 0.30f, 1.00f} : Color4{0.09f, 0.16f, 0.24f, 1.00f},
                    false, true);
        } else {
            drawBtn(Loc::L("SELECT", "选择"),
                    isPaper ? Color4{0.93f, 0.80f, 0.50f, 0.98f} : Color4{0.94f, 0.86f, 0.64f, 0.98f},
                    isPaper ? Color4{0.84f, 0.67f, 0.34f, 0.98f} : Color4{0.86f, 0.75f, 0.48f, 0.98f},
                    isPaper ? Color4{0.66f, 0.36f, 0.14f, 0.98f} : Color4{0.68f, 0.38f, 0.14f, 0.98f},
                    isPaper ? Color4{0.28f, 0.13f, 0.05f, 1.00f} : Color4{0.26f, 0.13f, 0.06f, 1.00f},
                    true, true);
        }
    } else {
        drawBtn(m_toolMode == 0 ? Loc::L("PLACE", "放置") : Loc::L("SELECT", "选择"),
                m_toolMode == 0 ? Color4{0.18f, 0.48f, 0.82f, 0.98f} : Color4{0.80f, 0.48f, 0.14f, 0.98f},
                m_toolMode == 0 ? Color4{0.09f, 0.28f, 0.54f, 0.98f} : Color4{0.50f, 0.26f, 0.06f, 0.98f},
                m_toolMode == 0 ? Color4{0.42f, 0.82f, 1.00f, 0.96f} : Color4{1.00f, 0.78f, 0.28f, 0.98f},
                {1, 1, 1, 1}, m_toolMode != 0);
    }
    drawBtn(gridBuf, neuTop, neuBot, neuBrd, neuFg);
    drawBtn(themeBuf, neuTop, neuBot, neuBrd, neuFg);
    drawBtn(Loc::L("TMPL", "模板"), neuTop, neuBot, neuBrd, neuFg);
    drawBtn(Loc::L("IMPORT", "导入"), neuTop, neuBot, neuBrd, neuFg);
    if (isLightSemantic) {
        if (m_confirmClear) {
            drawBtn(Loc::L("SURE?", "确认?"),
                    {0.92f, 0.36f + 0.14f * pulse, 0.30f, 0.99f},
                    {0.76f, 0.22f, 0.18f, 0.99f},
                    {0.74f, 0.14f, 0.12f, 1.00f},
                    {1.00f, 0.96f, 0.92f, 1.00f},
                    true, true);
        } else {
            drawBtn(Loc::L("CLEAR", "清空"),
                    isPaper ? Color4{0.89f, 0.68f, 0.62f, 0.98f} : Color4{0.94f, 0.77f, 0.73f, 0.98f},
                    isPaper ? Color4{0.79f, 0.54f, 0.48f, 0.98f} : Color4{0.86f, 0.64f, 0.60f, 0.98f},
                    isPaper ? Color4{0.64f, 0.22f, 0.18f, 0.96f} : Color4{0.74f, 0.18f, 0.14f, 0.96f},
                    isPaper ? Color4{0.34f, 0.09f, 0.08f, 1.00f} : Color4{0.38f, 0.08f, 0.07f, 1.00f},
                    false, true);
        }
    } else {
        drawBtn(m_confirmClear ? Loc::L("SURE?", "确认?") : Loc::L("CLEAR", "清空"),
                m_confirmClear ? Color4{0.96f, 0.24f, 0.22f, 0.99f} : Color4{0.64f, 0.18f, 0.20f, 0.96f},
                m_confirmClear ? Color4{0.62f, 0.10f, 0.10f, 0.99f} : Color4{0.38f, 0.09f, 0.11f, 0.96f},
                m_confirmClear ? Color4{1.00f, 0.68f + 0.24f * pulse, 0.28f, 1.00f} : Color4{0.92f, 0.40f, 0.44f, 0.92f},
                {1, 1, 1, 1}, m_confirmClear);
    }

    // Group 3: File & Library
    drawBtn(Loc::L("NEW", "新建"), neuTop, neuBot, neuBrd, neuFg);
    drawBtn(lvlsBuf, neuTop, neuBot, neuBrd, neuFg);
    if (isLightSemantic) {
        if (m_dirty) {
            drawBtn(Loc::L("*SAVE", "*保存"),
                    isPaper ? Color4{0.94f, 0.82f, 0.48f, 0.99f} : Color4{0.95f, 0.86f, 0.56f, 0.99f},
                    isPaper ? Color4{0.85f, 0.68f, 0.30f, 0.99f} : Color4{0.87f, 0.74f, 0.40f, 0.99f},
                    Color4{0.70f, 0.42f + 0.10f * pulse, 0.12f, 1.00f},
                    Color4{0.28f, 0.14f, 0.04f, 1.00f},
                    true, true);
        } else {
            drawBtn(Loc::L("SAVE", "保存"),
                    isPaper ? Color4{0.70f, 0.83f, 0.80f, 0.98f} : Color4{0.76f, 0.89f, 0.87f, 0.98f},
                    isPaper ? Color4{0.57f, 0.72f, 0.69f, 0.98f} : Color4{0.64f, 0.80f, 0.78f, 0.98f},
                    isPaper ? Color4{0.24f, 0.50f, 0.48f, 0.96f} : Color4{0.22f, 0.48f, 0.46f, 0.96f},
                    isPaper ? Color4{0.09f, 0.24f, 0.23f, 1.00f} : Color4{0.08f, 0.22f, 0.21f, 1.00f},
                    false, true);
        }
    } else {
        drawBtn(m_dirty ? Loc::L("*SAVE", "*保存") : Loc::L("SAVE", "保存"),
                m_dirty ? Color4{0.84f, 0.56f, 0.12f, 0.98f} : Color4{0.14f, 0.50f, 0.54f, 0.96f},
                m_dirty ? Color4{0.52f, 0.30f, 0.04f, 0.98f} : Color4{0.07f, 0.30f, 0.34f, 0.96f},
                m_dirty ? Color4{1.00f, 0.86f + 0.10f * pulse, 0.28f, 1.00f} : Color4{0.34f, 0.82f, 0.84f, 0.92f},
                m_dirty ? Color4{1.00f, 0.98f, 0.54f, 1.00f} : Color4{1.00f, 1.00f, 1.00f, 1.00f},
                m_dirty);
    }

    // Group 4: Run
    if (isLightSemantic) {
        drawBtn(Loc::L("PLAY", "试玩"),
                isPaper ? Color4{0.68f, 0.82f, 0.58f, 0.98f} : Color4{0.72f, 0.87f, 0.79f, 0.98f},
                isPaper ? Color4{0.54f, 0.69f, 0.44f, 0.98f} : Color4{0.58f, 0.77f, 0.68f, 0.98f},
                isPaper ? Color4{0.28f, 0.48f, 0.22f, 0.98f} : Color4{0.22f, 0.48f, 0.36f, 0.98f},
                isPaper ? Color4{0.10f, 0.22f, 0.09f, 1.00f} : Color4{0.08f, 0.22f, 0.15f, 1.00f},
                true, true);
    } else {
        drawBtn(Loc::L("PLAY", "试玩"),
                {0.16f, 0.68f, 0.34f, 0.98f}, {0.08f, 0.42f, 0.19f, 0.98f},
                {0.44f, 0.98f, 0.56f, 0.98f}, {1.00f, 0.98f, 0.62f, 1.00f}, true);
    }

    // Right-side Inspector (single object) or BATCH (N) panel (multi-select)
    if (m_selectedIndices.size() > 1) {
        const float inspW = kInspW;
        const float inspX = baseW - inspW - 4.0f;
        DrawEdPanel(inspX, 28.0f, inspW, kBatchInspH,
                    {0.07f, 0.12f, 0.22f, 0.95f}, {0.04f, 0.06f, 0.12f, 0.96f},
                    {0.36f, 0.88f, 1.0f, 0.95f}, 3.0f, false);
        WinPlatform::DrawGradientQuad(inspX, 28.0f, inspW, 19.0f,
                                      UiTheme::MapSurface({0.11f, 0.24f, 0.40f, 0.96f}), UiTheme::MapSurface({0.07f, 0.14f, 0.26f, 0.96f}));
        DrawEdSplitHairline(inspX, 46.5f, inspW, 1.0f,
                            {0.26f, 0.82f, 1.0f, 0.30f}, {1.0f, 0.88f, 0.32f, 0.88f});
        char hdr[48];
        std::snprintf(hdr, sizeof(hdr), Loc::L("BATCH (%d)", "批量操作 (%d)"), (int)m_selectedIndices.size());
        DrawEdCenteredInBox(font, inspX, 28.0f, inspW, 19.0f, hdr, 0.255f, {1.0f, 0.92f, 0.36f, 1.0f}, 8.0f, 2.0f);

        auto bBtn = [&](float y, const char* lbl,
                        const Color4& topBg, const Color4& botBg, const Color4& borderCol) {
            DrawEdButton(inspX + 8.0f, y, inspW - 16.0f, 20.0f, topBg, botBg, borderCol, false, 1.2f);
            DrawEdCenteredInBox(font, inspX + 8.0f, y, inspW - 16.0f, 20.0f, lbl, 0.24f, {1, 1, 1, 1}, 6.0f, 2.0f);
        };
        bBtn(52.0f,  Loc::L("FLIP X  [F]", "水平翻转  [F]"),
             {0.22f, 0.46f, 0.72f, 0.98f}, {0.12f, 0.26f, 0.46f, 0.98f}, {0.46f, 0.78f, 1.0f, 0.92f});
        bBtn(76.0f,  Loc::L("CLONE  [CTRL+D]", "复制选中  [CTRL+D]"),
             {0.20f, 0.60f, 0.38f, 0.98f}, {0.10f, 0.34f, 0.20f, 0.98f}, {0.46f, 0.94f, 0.60f, 0.92f});
        bBtn(100.0f, Loc::L("DELETE  [DEL]", "删除选中  [DEL]"),
             {0.76f, 0.22f, 0.24f, 0.98f}, {0.46f, 0.10f, 0.12f, 0.98f}, {0.98f, 0.46f, 0.48f, 0.92f});
        bBtn(124.0f, Loc::L("DESELECT  [ESC]", "取消选择  [ESC]"),
             {0.26f, 0.32f, 0.44f, 0.98f}, {0.14f, 0.18f, 0.28f, 0.98f}, {0.48f, 0.58f, 0.74f, 0.88f});
        DrawEdButton(inspX + 8.0f, 148.0f, 96.0f, 20.0f,
                     m_pickingParent ? Color4{0.76f, 0.24f, 0.72f, 0.98f} : Color4{0.34f, 0.24f, 0.62f, 0.98f},
                     m_pickingParent ? Color4{0.46f, 0.12f, 0.46f, 0.98f} : Color4{0.19f, 0.13f, 0.38f, 0.98f},
                     m_pickingParent ? Color4{1.0f, 0.66f, 0.98f, 1.0f}   : Color4{0.72f, 0.56f, 1.0f, 0.92f},
                     m_pickingParent, 1.2f);
        DrawEdCenteredInBox(font, inspX + 8.0f, 148.0f, 96.0f, 20.0f,
                            m_pickingParent ? Loc::L("PICKING...", "点选中...") : Loc::L("LINK [P]", "绑定父体 [P]"),
                            0.22f, {1, 1, 1, 1}, 4.0f, 1.5f);
        DrawEdButton(inspX + 108.0f, 148.0f, 48.0f, 20.0f,
                     {0.46f, 0.24f, 0.28f, 0.96f}, {0.26f, 0.12f, 0.15f, 0.96f},
                     {0.92f, 0.52f, 0.56f, 0.88f}, false, 1.2f);
        DrawEdCenteredInBox(font, inspX + 108.0f, 148.0f, 48.0f, 20.0f, Loc::L("UNLINK", "解绑"), 0.21f, {1, 1, 1, 1}, 3.0f, 1.5f);
        DrawEdRecessedBox(inspX + 6.0f, 172.0f, inspW - 12.0f, 15.0f,
                          {0.03f, 0.06f, 0.12f, 0.92f}, {0.26f, 0.44f, 0.66f, 0.70f});
        DrawEdCenteredInBox(font, inspX + 6.0f, 172.0f, inspW - 12.0f, 15.0f,
                            Loc::L("ALT+CLICK: PICK  -  DRAG TO MOVE", "ALT+左键点选多物体  拖动移动"), 0.19f, {0.72f, 0.88f, 1.0f, 1.0f}, 3.0f, 1.5f);
    } else if (m_selectedIndices.size() == 1) {
        const int selRawIdx = m_selectedIndices[0];
        const auto& r = m_data.rects[(size_t)selRawIdx];
        const int hdrPIdx = FindRawIndexByUid(r.parentUid);
        const int hdrChildCnt = CountDirectChildren(selRawIdx);
        const float inspW = kInspW;
        const float inspX = baseW - inspW - 4.0f;
        DrawEdPanel(inspX, 28.0f, inspW, kInspH,
                    {0.07f, 0.11f, 0.21f, 0.95f}, {0.04f, 0.06f, 0.12f, 0.96f},
                    {1.0f, 0.86f, 0.26f, 0.95f}, 3.0f, false);
        WinPlatform::DrawGradientQuad(inspX, 28.0f, inspW, 15.0f,
                                      UiTheme::MapSurface({0.20f, 0.16f, 0.08f, 0.94f}), UiTheme::MapSurface({0.10f, 0.12f, 0.22f, 0.94f}));
        WinPlatform::DrawQuad(inspX, 43.0f, inspW, 1.0f, UiTheme::MapBorder({1.0f, 0.86f, 0.26f, 0.86f}, true));
        char hdr[64];
        std::string objName = GetObjectDisplayName(r.typeId);
        std::snprintf(hdr, sizeof(hdr), Loc::L("%s (#%d)", "%s (#%d)"), objName.c_str(), r.uid);
        bool showLinkBadge = (hdrPIdx >= 0 || hdrChildCnt > 0);
        DrawEdLeftInBox(font, inspX, 28.0f, showLinkBadge ? (inspW - 48.0f) : inspW, 15.0f, hdr, 0.215f, {1.0f, 0.93f, 0.38f, 1.0f}, 6.0f, 2.0f, 1.5f);
        if (showLinkBadge) {
            char bTxt[24];
            if (hdrPIdx >= 0 && hdrChildCnt > 0) std::snprintf(bTxt, sizeof(bTxt), Loc::L("P+C:%d", "父+子%d"), hdrChildCnt);
            else if (hdrPIdx >= 0)               std::snprintf(bTxt, sizeof(bTxt), "%s", Loc::L("P", "父"));
            else                                 std::snprintf(bTxt, sizeof(bTxt), Loc::L("C:%d", "子:%d"), hdrChildCnt);
            DrawEdRecessedBox(inspX + inspW - 46.0f, 29.5f, 43.0f, 12.0f,
                              {0.34f, 0.14f, 0.38f, 0.96f}, {1.0f, 0.62f, 0.96f, 0.92f});
            DrawEdCenteredInBox(font, inspX + inspW - 46.0f, 29.5f, 43.0f, 12.0f, bTxt, 0.175f,
                                {1.0f, 0.90f, 0.56f, 1.0f}, 2.0f, 1.0f);
        }

        // Inspector Tab Bar (y=44..58)
        bool t0 = (m_inspTab == 0);
        DrawEdButton(inspX + 5.0f, 44.0f, 75.0f, 14.0f,
                     t0 ? Color4{0.22f, 0.50f, 0.82f, 0.98f} : Color4{0.13f, 0.19f, 0.30f, 0.94f},
                     t0 ? Color4{0.11f, 0.28f, 0.52f, 0.98f} : Color4{0.07f, 0.11f, 0.19f, 0.94f},
                     t0 ? Color4{1.0f, 0.86f, 0.28f, 0.98f}  : Color4{0.34f, 0.46f, 0.64f, 0.80f}, t0, 0.9f);
        DrawEdCenteredInBox(font, inspX + 5.0f, 44.0f, 75.0f, 14.0f, Loc::L("MOTION", "运动"), 0.20f,
                            t0 ? Color4{1.0f, 0.96f, 0.50f, 1.0f} : Color4{0.80f, 0.88f, 0.98f, 1.0f}, 2.0f, 1.0f);
        DrawEdButton(inspX + 84.0f, 44.0f, 75.0f, 14.0f,
                     !t0 ? Color4{0.48f, 0.28f, 0.72f, 0.98f} : Color4{0.13f, 0.19f, 0.30f, 0.94f},
                     !t0 ? Color4{0.26f, 0.14f, 0.44f, 0.98f} : Color4{0.07f, 0.11f, 0.19f, 0.94f},
                     !t0 ? Color4{1.0f, 0.70f, 0.98f, 0.98f}  : Color4{0.34f, 0.46f, 0.64f, 0.80f}, !t0, 0.9f);
        DrawEdCenteredInBox(font, inspX + 84.0f, 44.0f, 75.0f, 14.0f, Loc::L("VISUAL", "视觉"), 0.20f,
                            !t0 ? Color4{1.0f, 0.86f, 1.0f, 1.0f} : Color4{0.80f, 0.88f, 0.98f, 1.0f}, 2.0f, 1.0f);

        auto drawPM = [&](int row, const char* lbl, bool active) {
            float ry = 60.0f + row * 16.5f;
            Color4 slotBg = (row % 2 == 0) ? Color4{0.04f, 0.07f, 0.14f, 0.94f}
                                           : Color4{0.06f, 0.10f, 0.18f, 0.94f};
            Color4 slotBorder = active ? Color4{0.92f, 0.78f, 0.30f, 0.72f}
                                       : Color4{0.22f, 0.34f, 0.52f, 0.68f};
            DrawEdRecessedBox(inspX + 5.0f, ry, 102.0f, 14.5f, slotBg, slotBorder);
            DrawEdLeftInBox(font, inspX + 5.0f, ry, 102.0f, 14.5f, lbl, 0.20f,
                            active ? Color4{1.0f, 0.95f, 0.62f, 1.0f} : Color4{0.84f, 0.92f, 1.0f, 1.0f}, 4.0f, 2.0f, 1.0f);
            DrawEdButton(inspX + 111.0f, ry, 22.0f, 14.5f,
                         {0.24f, 0.34f, 0.54f, 0.98f}, {0.13f, 0.20f, 0.34f, 0.98f},
                         {0.44f, 0.66f, 0.92f, 0.90f}, false, 0.8f);
            DrawEdButton(inspX + 137.0f, ry, 22.0f, 14.5f,
                         {0.24f, 0.34f, 0.54f, 0.98f}, {0.13f, 0.20f, 0.34f, 0.98f},
                         {0.44f, 0.66f, 0.92f, 0.90f}, false, 0.8f);
            DrawEdCenteredInBox(font, inspX + 111.0f, ry, 22.0f, 14.5f, "-", 0.245f, {1, 1, 1, 1}, 1.0f, 1.0f);
            DrawEdCenteredInBox(font, inspX + 137.0f, ry, 22.0f, 14.5f, "+", 0.245f, {1, 1, 1, 1}, 1.0f, 1.0f);
        };

        if (m_inspTab == 0) {
            float r0y = 60.0f;
            DrawEdButton(inspX + 6.0f, r0y, 74.0f, 14.5f,
                         r.flipX ? Color4{0.18f, 0.60f, 0.52f, 0.98f} : Color4{0.22f, 0.32f, 0.48f, 0.96f},
                         r.flipX ? Color4{0.09f, 0.36f, 0.32f, 0.98f} : Color4{0.12f, 0.19f, 0.31f, 0.96f},
                         r.flipX ? Color4{0.44f, 0.96f, 0.84f, 0.96f} : Color4{0.42f, 0.58f, 0.78f, 0.86f},
                         r.flipX != 0, 0.9f);
            DrawEdCenteredInBox(font, inspX + 6.0f, r0y, 74.0f, 14.5f, r.flipX ? Loc::L("FLIP X:ON", "水平翻转:开") : Loc::L("FLIP X:OFF", "水平翻转:关"), 0.195f, {1, 1, 1, 1}, 3.0f, 1.0f);

            DrawEdButton(inspX + 84.0f, r0y, 74.0f, 14.5f,
                         r.rotated90 ? Color4{0.28f, 0.52f, 0.84f, 0.98f} : Color4{0.22f, 0.32f, 0.48f, 0.96f},
                         r.rotated90 ? Color4{0.14f, 0.28f, 0.54f, 0.98f} : Color4{0.12f, 0.19f, 0.31f, 0.96f},
                         r.rotated90 ? Color4{1.0f, 0.84f, 0.30f, 0.96f}  : Color4{0.42f, 0.58f, 0.78f, 0.86f},
                         r.rotated90 != 0, 0.9f);
            DrawEdCenteredInBox(font, inspX + 84.0f, r0y, 74.0f, 14.5f, r.rotated90 ? Loc::L("ROT 90:ON", "旋转90°:开") : Loc::L("ROT 90:OFF", "旋转90°:关"), 0.195f, {1, 1, 1, 1}, 3.0f, 1.0f);

            float r1y = 60.0f + 16.5f;
            char wBuf[24], hBuf[24];
            std::snprintf(wBuf, sizeof(wBuf), Loc::L("W:%.0f", "宽:%.0f"), std::fabs(r.x2 - r.x1));
            std::snprintf(hBuf, sizeof(hBuf), Loc::L("H:%.0f", "高:%.0f"), std::fabs(r.y2 - r.y1));
            DrawEdRecessedBox(inspX + 5.0f, r1y, 40.0f, 14.5f, {0.06f, 0.10f, 0.18f, 0.94f}, {0.36f, 0.66f, 0.92f, 0.78f});
            DrawEdCenteredInBox(font, inspX + 5.0f, r1y, 40.0f, 14.5f, wBuf, 0.195f, {0.82f, 0.94f, 1.0f, 1.0f}, 2.0f, 1.0f);
            DrawEdButton(inspX + 46.0f, r1y, 15.0f, 14.5f, {0.24f, 0.34f, 0.54f, 0.98f}, {0.13f, 0.20f, 0.34f, 0.98f}, {0.44f, 0.66f, 0.92f, 0.90f}, false, 0.8f);
            DrawEdButton(inspX + 62.0f, r1y, 15.0f, 14.5f, {0.24f, 0.34f, 0.54f, 0.98f}, {0.13f, 0.20f, 0.34f, 0.98f}, {0.44f, 0.66f, 0.92f, 0.90f}, false, 0.8f);
            DrawEdCenteredInBox(font, inspX + 46.0f, r1y, 15.0f, 14.5f, "-", 0.235f, {1, 1, 1, 1}, 1.0f, 1.0f);
            DrawEdCenteredInBox(font, inspX + 62.0f, r1y, 15.0f, 14.5f, "+", 0.235f, {1, 1, 1, 1}, 1.0f, 1.0f);

            DrawEdRecessedBox(inspX + 83.0f, r1y, 40.0f, 14.5f, {0.06f, 0.10f, 0.18f, 0.94f}, {0.36f, 0.66f, 0.92f, 0.78f});
            DrawEdCenteredInBox(font, inspX + 83.0f, r1y, 40.0f, 14.5f, hBuf, 0.195f, {0.82f, 0.94f, 1.0f, 1.0f}, 2.0f, 1.0f);
            DrawEdButton(inspX + 124.0f, r1y, 15.0f, 14.5f, {0.24f, 0.34f, 0.54f, 0.98f}, {0.13f, 0.20f, 0.34f, 0.98f}, {0.44f, 0.66f, 0.92f, 0.90f}, false, 0.8f);
            DrawEdButton(inspX + 140.0f, r1y, 15.0f, 14.5f, {0.24f, 0.34f, 0.54f, 0.98f}, {0.13f, 0.20f, 0.34f, 0.98f}, {0.44f, 0.66f, 0.92f, 0.90f}, false, 0.8f);
            DrawEdCenteredInBox(font, inspX + 124.0f, r1y, 15.0f, 14.5f, "-", 0.235f, {1, 1, 1, 1}, 1.0f, 1.0f);
            DrawEdCenteredInBox(font, inspX + 140.0f, r1y, 15.0f, 14.5f, "+", 0.235f, {1, 1, 1, 1}, 1.0f, 1.0f);

            char b1[40], b2[40], b3[40], b4[40], b5[40], b6[40], b7[40], b8[40], b9[40];
            std::snprintf(b1, sizeof(b1), Loc::L("AIM %.0f DEG", "发射角度 %.0f°"), r.aimAngle * kRadToDeg);
            std::snprintf(b2, sizeof(b2), Loc::L("MOVE VX %.0f", "横向速度 %.0f"), r.moveVelX);
            std::snprintf(b3, sizeof(b3), Loc::L("TIME X %.1fs", "横向时长 %.1fs"), r.moveDurationX);
            std::snprintf(b4, sizeof(b4), Loc::L("MOVE VY %.0f", "纵向速度 %.0f"), r.moveVelY);
            std::snprintf(b5, sizeof(b5), Loc::L("TIME Y %.1fs", "纵向时长 %.1fs"), r.moveDurationY);
            std::snprintf(b6, sizeof(b6), Loc::L("PAUSE %.2fs", "往返停顿 %.2fs"), r.movePauseX);
            std::snprintf(b7, sizeof(b7), Loc::L("ORBIT R %.0f", "环绕半径 %.0f"), r.orbitRadius);
            std::snprintf(b8, sizeof(b8), Loc::L("ORBIT W %.1f", "环绕速度 %.1f"), r.orbitSpeed);
            std::snprintf(b9, sizeof(b9), Loc::L("P1 %.0f", "参数 %.0f"), r.param1);
            drawPM(2, b1, std::fabs(r.aimAngle) > 0.001f);
            drawPM(3, b2, std::fabs(r.moveVelX) > 0.001f);
            drawPM(4, b3, std::fabs(r.moveDurationX) > 0.001f);
            drawPM(5, b4, std::fabs(r.moveVelY) > 0.001f);
            drawPM(6, b5, std::fabs(r.moveDurationY) > 0.001f);
            drawPM(7, b6, std::fabs(r.movePauseX) > 0.001f);
            drawPM(8, b7, std::fabs(r.orbitRadius) > 0.001f);
            drawPM(9, b8, std::fabs(r.orbitSpeed) > 0.001f);

            float r10y = 60.0f + 10 * 16.5f;
            bool pendOn = (r.orbitPendulumMode != 0);
            DrawEdButton(inspX + 5.0f, r10y, 50.0f, 14.5f,
                         pendOn ? Color4{0.80f, 0.48f, 0.14f, 0.98f} : Color4{0.20f, 0.28f, 0.42f, 0.96f},
                         pendOn ? Color4{0.48f, 0.24f, 0.05f, 0.98f} : Color4{0.11f, 0.16f, 0.26f, 0.96f},
                         pendOn ? Color4{1.0f, 0.80f, 0.30f, 0.96f}  : Color4{0.38f, 0.52f, 0.70f, 0.85f},
                         pendOn, 0.8f);
            DrawEdCenteredInBox(font, inspX + 5.0f, r10y, 50.0f, 14.5f, pendOn ? Loc::L("SWING:ON", "摆动:开") : Loc::L("SWING:OFF", "摆动:关"), 0.19f, {1, 1, 1, 1}, 2.0f, 1.0f);
            bool p1Nz = (std::fabs(r.param1) > 0.001f);
            DrawEdRecessedBox(inspX + 58.0f, r10y, 49.0f, 14.5f,
                              {0.04f, 0.07f, 0.14f, 0.94f},
                              p1Nz ? Color4{0.92f, 0.78f, 0.30f, 0.72f} : Color4{0.22f, 0.34f, 0.52f, 0.68f});
            DrawEdCenteredInBox(font, inspX + 58.0f, r10y, 49.0f, 14.5f, b9, 0.19f,
                                p1Nz ? Color4{1.0f, 0.95f, 0.62f, 1.0f} : Color4{0.84f, 0.92f, 1.0f, 1.0f}, 2.0f, 1.0f);
            DrawEdButton(inspX + 111.0f, r10y, 22.0f, 14.5f, {0.24f, 0.34f, 0.54f, 0.98f}, {0.13f, 0.20f, 0.34f, 0.98f}, {0.44f, 0.66f, 0.92f, 0.90f}, false, 0.8f);
            DrawEdButton(inspX + 137.0f, r10y, 22.0f, 14.5f, {0.24f, 0.34f, 0.54f, 0.98f}, {0.13f, 0.20f, 0.34f, 0.98f}, {0.44f, 0.66f, 0.92f, 0.90f}, false, 0.8f);
            DrawEdCenteredInBox(font, inspX + 111.0f, r10y, 22.0f, 14.5f, "-", 0.245f, {1, 1, 1, 1}, 1.0f, 1.0f);
            DrawEdCenteredInBox(font, inspX + 137.0f, r10y, 22.0f, 14.5f, "+", 0.245f, {1, 1, 1, 1}, 1.0f, 1.0f);
        } else {
            // Tab 1: VISUAL (Parent link, Collision, Layer, RGBA Swatches & Sliders)
            float vr0 = 60.0f;
            DrawEdButton(inspX + 5.0f, vr0, 96.0f, 14.5f,
                         m_pickingParent ? Color4{0.76f, 0.24f, 0.72f, 0.98f} : Color4{0.34f, 0.24f, 0.62f, 0.98f},
                         m_pickingParent ? Color4{0.46f, 0.12f, 0.46f, 0.98f} : Color4{0.19f, 0.13f, 0.38f, 0.98f},
                         m_pickingParent ? Color4{1.0f, 0.66f, 0.98f, 1.0f}   : Color4{0.72f, 0.56f, 1.0f, 0.92f},
                         m_pickingParent, 0.8f);
            DrawEdCenteredInBox(font, inspX + 5.0f, vr0, 96.0f, 14.5f,
                                m_pickingParent ? Loc::L("PICKING...", "点选中...") : Loc::L("PICK PARENT [P]", "点选父体 [P]"),
                                0.19f, {1, 1, 1, 1}, 3.0f, 1.0f);
            bool hasPar = (r.parentUid != 0);
            DrawEdButton(inspX + 105.0f, vr0, 54.0f, 14.5f,
                         hasPar ? Color4{0.62f, 0.24f, 0.28f, 0.98f} : Color4{0.16f, 0.20f, 0.30f, 0.88f},
                         hasPar ? Color4{0.36f, 0.12f, 0.15f, 0.98f} : Color4{0.10f, 0.13f, 0.20f, 0.88f},
                         hasPar ? Color4{1.0f, 0.52f, 0.56f, 0.94f}  : Color4{0.30f, 0.38f, 0.50f, 0.72f}, false, 0.8f);
            DrawEdCenteredInBox(font, inspX + 105.0f, vr0, 54.0f, 14.5f, Loc::L("UNLINK", "解绑"), 0.19f,
                                hasPar ? Color4{1, 1, 1, 1} : Color4{0.58f, 0.64f, 0.74f, 0.85f}, 2.0f, 1.0f);

            float vr1 = 60.0f + 16.5f;
            char pBuf[48];
            int pIdx = FindRawIndexByUid(r.parentUid);
            if (pIdx >= 0) {
                std::string pName = GetObjectDisplayName(m_data.rects[(size_t)pIdx].typeId);
                std::snprintf(pBuf, sizeof(pBuf), Loc::L("P:#%d %s", "父:#%d %s"), r.parentUid, pName.c_str());
            } else {
                std::snprintf(pBuf, sizeof(pBuf), "%s", Loc::L("PARENT:NONE", "父: 无"));
            }
            DrawEdRecessedBox(inspX + 5.0f, vr1, 94.0f, 14.5f, {0.04f, 0.07f, 0.14f, 0.94f},
                              pIdx >= 0 ? Color4{1.0f, 0.82f, 0.28f, 0.86f} : Color4{0.24f, 0.36f, 0.54f, 0.70f});
            DrawEdLeftInBox(font, inspX + 5.0f, vr1, 94.0f, 14.5f, pBuf, 0.185f,
                            pIdx >= 0 ? Color4{1.0f, 0.92f, 0.48f, 1.0f} : Color4{0.68f, 0.76f, 0.88f, 1.0f}, 4.0f, 2.0f, 1.0f);
            bool anyRel = (pIdx >= 0 || hdrChildCnt > 0);
            char gBuf[24];
            if (hdrChildCnt > 0) std::snprintf(gBuf, sizeof(gBuf), Loc::L("CHILD:%d", "子体:%d"), hdrChildCnt);
            else                 std::snprintf(gBuf, sizeof(gBuf), "%s", anyRel ? Loc::L("GROUP", "选全组") : Loc::L("SOLO", "独立"));
            DrawEdButton(inspX + 102.0f, vr1, 57.0f, 14.5f,
                         anyRel ? Color4{0.44f, 0.20f, 0.56f, 0.98f} : Color4{0.15f, 0.19f, 0.28f, 0.86f},
                         anyRel ? Color4{0.24f, 0.10f, 0.34f, 0.98f} : Color4{0.09f, 0.12f, 0.19f, 0.86f},
                         anyRel ? Color4{0.98f, 0.58f, 1.0f, 0.96f}  : Color4{0.28f, 0.36f, 0.48f, 0.70f}, anyRel, 0.7f);
            DrawEdCenteredInBox(font, inspX + 102.0f, vr1, 57.0f, 14.5f, gBuf, 0.185f,
                                anyRel ? Color4{1.0f, 0.90f, 1.0f, 1.0f} : Color4{0.58f, 0.64f, 0.74f, 0.82f}, 2.0f, 1.0f);

            float vr2 = 60.0f + 2 * 16.5f;
            int wId = (int)GetWorldIdForLevel(GetThemeWorldLevel());
            const TypeInfo* ti = LookupTypeInfo((WorldId)wId, r.typeId);
            bool isDecorOnly = (ti && ti->kind == RectKind::Decor);
            const char* colLbl = isDecorOnly
                ? Loc::L("PASSABLE (DECOR)", "穿透 (纯装饰)")
                : (r.isPassable ? Loc::L("PASSABLE (FAKE WALL)", "穿透 (隐藏墙)") : Loc::L("SOLID (COLLIDE)", "实体碰撞"));
            DrawEdButton(inspX + 5.0f, vr2, 154.0f, 14.5f,
                         isDecorOnly ? Color4{0.20f, 0.24f, 0.34f, 0.92f} : (r.isPassable ? Color4{0.64f, 0.38f, 0.16f, 0.98f} : Color4{0.16f, 0.48f, 0.56f, 0.98f}),
                         isDecorOnly ? Color4{0.12f, 0.15f, 0.22f, 0.92f} : (r.isPassable ? Color4{0.38f, 0.20f, 0.08f, 0.98f} : Color4{0.09f, 0.28f, 0.36f, 0.98f}),
                         isDecorOnly ? Color4{0.38f, 0.46f, 0.60f, 0.78f} : (r.isPassable ? Color4{1.0f, 0.76f, 0.34f, 0.94f} : Color4{0.42f, 0.92f, 0.96f, 0.92f}),
                         !isDecorOnly && r.isPassable != 0, 0.8f);
            DrawEdCenteredInBox(font, inspX + 5.0f, vr2, 154.0f, 14.5f, colLbl, 0.19f, {1, 1, 1, 1}, 3.0f, 1.0f);

            const char* zTag = (r.layer < 0) ? Loc::L("BG", "后景") : ((r.layer > 10) ? Loc::L("FG", "前景") : Loc::L("MID", "中景"));
            char layBuf[36], rb[28], gb[28], bb[28], ab[28];
            std::snprintf(layBuf, sizeof(layBuf), Loc::L("LAYER %d [%s]", "层级 %d [%s]"), r.layer, zTag);
            drawPM(3, layBuf, r.layer != 0);

            // Row 4: 8 Color Swatch Presets
            static constexpr Color4 kSwatches[8] = {
                {1.0f, 1.0f, 1.0f, 1.0f},             {60/255.f, 245/255.f, 1.0f, 1.0f},
                {1.0f, 70/255.f, 210/255.f, 1.0f},    {1.0f, 215/255.f, 60/255.f, 1.0f},
                {80/255.f, 1.0f, 130/255.f, 1.0f},    {1.0f, 80/255.f, 70/255.f, 1.0f},
                {180/255.f, 95/255.f, 1.0f, 1.0f},    {85/255.f, 95/255.f, 120/255.f, 1.0f}
            };
            float vr4 = 60.0f + 4 * 16.5f;
            for (int si = 0; si < 8; ++si) {
                float sx = inspX + 6.0f + si * 19.0f;
                WinPlatform::DrawQuad(sx - 0.5f, vr4 - 0.5f, 18.0f, 15.0f,
                                      UiTheme::MapBorder({0.42f, 0.58f, 0.80f, 0.78f}, false));
                WinPlatform::DrawQuad(sx + 0.5f, vr4 + 0.5f, 16.0f, 13.0f, kSwatches[si]);
            }

            std::snprintf(rb, sizeof(rb), Loc::L("RED (R) %d", "红 (R) %d"), r.colorR);
            std::snprintf(gb, sizeof(gb), Loc::L("GREEN (G) %d", "绿 (G) %d"), r.colorG);
            std::snprintf(bb, sizeof(bb), Loc::L("BLUE (B) %d", "蓝 (B) %d"), r.colorB);
            if (r.colorA == 0) std::snprintf(ab, sizeof(ab), "%s", Loc::L("ALPHA 0% HID", "透明 0% 隐藏"));
            else std::snprintf(ab, sizeof(ab), Loc::L("ALPHA %d%%", "不透明 %d%%"), (int)std::round(r.colorA / 255.0f * 100.0f));
            drawPM(5, rb, r.colorR != 255);
            drawPM(6, gb, r.colorG != 255);
            drawPM(7, bb, r.colorB != 255);
            drawPM(8, ab, r.colorA != 255);

            // Row 9: Quick Alpha / Reset buttons
            float vr9 = 60.0f + 9 * 16.5f;
            auto qBtn = [&](float xOff, float w, const char* lbl, bool hi) {
                DrawEdButton(inspX + xOff, vr9, w, 14.5f,
                             hi ? Color4{0.26f, 0.48f, 0.76f, 0.98f} : Color4{0.18f, 0.25f, 0.38f, 0.96f},
                             hi ? Color4{0.14f, 0.28f, 0.50f, 0.98f} : Color4{0.10f, 0.14f, 0.24f, 0.96f},
                             hi ? Color4{0.58f, 0.90f, 1.0f, 0.96f}  : Color4{0.36f, 0.50f, 0.70f, 0.84f}, hi, 0.7f);
                DrawEdCenteredInBox(font, inspX + xOff, vr9, w, 14.5f, lbl, 0.18f, {1, 1, 1, 1}, 1.0f, 1.0f);
            };
            qBtn(5.0f, 36.0f, "100%", r.colorA == 255);
            qBtn(44.0f, 36.0f, "50%", r.colorA >= 120 && r.colorA <= 135);
            qBtn(83.0f, 39.0f, Loc::L("0% HID", "0% 隐"), r.colorA == 0);
            qBtn(125.0f, 34.0f, Loc::L("RST", "重置"), false);

            // Row 10: Live RGBA Swatch Preview Bar + UID
            float vr10 = 60.0f + 10 * 16.5f;
            DrawEdRecessedBox(inspX + 5.0f, vr10, 154.0f, 14.5f, {0.06f, 0.08f, 0.14f, 0.96f}, {0.36f, 0.52f, 0.74f, 0.80f});
            for (int ck = 0; ck < 10; ++ck) {
                Color4 cc = (ck & 1) ? Color4{0.34f, 0.36f, 0.42f, 1.0f} : Color4{0.18f, 0.20f, 0.26f, 1.0f};
                WinPlatform::DrawQuad(inspX + 7.0f + ck * 8.0f, vr10 + 2.0f, 8.0f, 10.5f, cc);
            }
            WinPlatform::DrawQuad(inspX + 7.0f, vr10 + 2.0f, 80.0f, 10.5f,
                                  {r.colorR / 255.0f, r.colorG / 255.0f, r.colorB / 255.0f, r.colorA / 255.0f});
            char uBuf[24];
            std::snprintf(uBuf, sizeof(uBuf), "UID:#%d", r.uid);
            DrawEdCenteredInBox(font, inspX + 90.0f, vr10, 66.0f, 14.5f, uBuf, 0.185f, {0.82f, 0.92f, 1.0f, 1.0f}, 2.0f, 1.0f);
        }

        // Fixed bottom CLONE / DELETE action row
        DrawEdButton(inspX + 6.0f, 244.0f, 74.0f, 16.0f,
                     {0.20f, 0.62f, 0.36f, 0.98f}, {0.10f, 0.36f, 0.18f, 0.98f},
                     {0.46f, 0.94f, 0.58f, 0.94f}, false, 1.0f);
        DrawEdCenteredInBox(font, inspX + 6.0f, 244.0f, 74.0f, 16.0f, Loc::L("CLONE", "复制物体"), 0.205f, {1, 1, 1, 1}, 3.0f, 1.0f);
        DrawEdButton(inspX + 84.0f, 244.0f, 74.0f, 16.0f,
                     {0.76f, 0.22f, 0.22f, 0.98f}, {0.46f, 0.10f, 0.10f, 0.98f},
                     {0.98f, 0.44f, 0.44f, 0.94f}, false, 1.0f);
        DrawEdCenteredInBox(font, inspX + 84.0f, 244.0f, 74.0f, 16.0f, Loc::L("DELETE", "删除物体"), 0.205f, {1, 1, 1, 1}, 3.0f, 1.0f);
    }

    // Bottom Palette Bar (5 tabs + < 1/3 > pagination + proportional thumbnails)
    WinPlatform::DrawGradientQuad(0.0f, 262.0f, baseW, 4.0f,
                                  {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.24f});
    {
        Color4 bbTop, bbBot, bbEdge, bbMid;
        UiTheme::GetBottomBarStyle(bbTop, bbBot, bbEdge, bbMid);
        WinPlatform::DrawGradientQuad(0.0f, 266.0f, baseW, 54.0f, bbTop, bbBot);
        DrawEdSplitHairline(0.0f, 265.5f, baseW, 1.5f, bbEdge, bbMid);
        UiTheme::DrawHazardStripeBar(0.0f, 265.0f, baseW, 1.8f, 0.86f);
    }

    for (int t = 0; t < kTabCount; ++t) {
        bool act = (t == m_activeTab);
        float tx = 4.0f + t * 44.0f;
        DrawEdButton(tx, 267.0f, 42.0f, 16.0f,
                     act ? Color4{0.24f, 0.56f, 0.88f, 0.98f} : Color4{0.16f, 0.22f, 0.34f, 0.94f},
                     act ? Color4{0.12f, 0.32f, 0.58f, 0.98f} : Color4{0.09f, 0.13f, 0.22f, 0.94f},
                     act ? Color4{1.0f, 0.86f, 0.28f, 0.98f}  : Color4{0.34f, 0.46f, 0.64f, 0.80f},
                     act, 1.0f);
        DrawEdCenteredInBox(font, tx, 267.0f, 42.0f, 16.0f, GetTabLabel(t), 0.22f,
                            act ? Color4{1.0f, 0.96f, 0.46f, 1.0f} : Color4{0.84f, 0.90f, 1.0f, 1.0f}, 3.0f, 1.5f);
    }

    int itemCount = 0;
    GetTabItems(m_activeTab, itemCount);
    const int totalPages = std::max(1, (itemCount + kPalettePerPage - 1) / kPalettePerPage);
    const int curPage = std::max(0, std::min(totalPages - 1, m_palettePage));
    if (totalPages > 1) {
        DrawEdButton(228.0f, 267.0f, 16.0f, 16.0f,
                     {0.22f, 0.34f, 0.56f, 0.96f}, {0.12f, 0.19f, 0.34f, 0.96f},
                     {0.46f, 0.70f, 0.96f, 0.90f}, false, 0.8f);
        DrawEdCenteredInBox(font, 228.0f, 267.0f, 16.0f, 16.0f, "<", 0.23f, {1, 1, 1, 1}, 1.0f, 1.0f);
        DrawEdRecessedBox(245.0f, 267.0f, 26.0f, 16.0f,
                          {0.03f, 0.06f, 0.13f, 0.95f}, {0.34f, 0.52f, 0.78f, 0.82f});
        char pgBuf[16];
        std::snprintf(pgBuf, sizeof(pgBuf), "%d/%d", curPage + 1, totalPages);
        DrawEdCenteredInBox(font, 245.0f, 267.0f, 26.0f, 16.0f, pgBuf, 0.195f, {0.88f, 0.96f, 1.0f, 1.0f}, 2.0f, 1.0f);
        DrawEdButton(272.0f, 267.0f, 16.0f, 16.0f,
                     {0.22f, 0.34f, 0.56f, 0.96f}, {0.12f, 0.19f, 0.34f, 0.96f},
                     {0.46f, 0.70f, 0.96f, 0.90f}, false, 0.8f);
        DrawEdCenteredInBox(font, 272.0f, 267.0f, 16.0f, 16.0f, ">", 0.23f, {1, 1, 1, 1}, 1.0f, 1.0f);
    }

    // Status or managed file info pill on right side of palette header
    const float pillX = (totalPages > 1) ? 292.0f : 228.0f;
    const float pillW = std::max(40.0f, baseW - pillX - 4.0f);
    if (m_statusTimer > 0.0f && !m_statusMsg.empty()) {
        std::string dispSt = LocalizeStatusMsg(m_statusMsg);
        DrawEdRecessedBox(pillX, 267.0f, pillW, 16.0f,
                          {0.04f, 0.11f, 0.10f, 0.94f}, {0.36f, 0.88f, 0.54f, 0.82f});
        DrawEdLeftInBox(font, pillX, 267.0f, pillW, 16.0f, dispSt, 0.21f, {0.48f, 1.0f, 0.62f, 1.0f}, 6.0f, 4.0f, 1.5f);
    } else {
        DrawEdRecessedBox(pillX, 267.0f, pillW, 16.0f,
                          {0.03f, 0.06f, 0.13f, 0.94f},
                          m_dirty ? Color4{0.88f, 0.68f, 0.24f, 0.80f} : Color4{0.26f, 0.42f, 0.62f, 0.72f});
        char stBuf[80];
        std::string curName = GetCurrentLevelDisplayName();
        if (curName.size() > 11) curName = curName.substr(0, 10) + ".";
        std::snprintf(stBuf, sizeof(stBuf), Loc::L("[%s%s] %d OBJ [T]TMPL [L]LIB", "[%s%s] %d物体 [T]模板 [L]库"),
                      curName.c_str(), m_dirty ? "*" : "", (int)m_data.rects.size());
        DrawEdLeftInBox(font, pillX, 267.0f, pillW, 16.0f, stBuf, 0.21f,
                        m_dirty ? Color4{1.0f, 0.90f, 0.45f, 1.0f} : Color4{0.76f, 0.86f, 0.98f, 1.0f}, 6.0f, 4.0f, 1.5f);
    }

    const int pageStart = curPage * kPalettePerPage;
    const int pageEnd = std::min(itemCount, pageStart + kPalettePerPage);
    const int visCount = std::max(1, pageEnd - pageStart);
    float cellW = std::min(42.5f, (baseW - 8.0f) / (float)visCount);
    for (int k = 0; k < (pageEnd - pageStart); ++k) {
        const int i = pageStart + k;
        const EditorPaletteItem it = ResolveThemedPaletteItem(m_activeTab, i, m_themeIndex);
        float ix = 4.0f + k * cellW;
        float iy = 285.0f;
        float cardW = cellW - 2.0f;
        bool sel = (i == m_activeItem);
        DrawEdButton(ix, iy, cardW, 32.0f,
                     sel ? Color4{0.24f, 0.46f, 0.76f, 0.98f} : Color4{0.13f, 0.18f, 0.29f, 0.94f},
                     sel ? Color4{0.13f, 0.26f, 0.50f, 0.98f} : Color4{0.08f, 0.11f, 0.19f, 0.94f},
                     sel ? Color4{1.0f, 0.84f + 0.12f * pulse, 0.24f, 1.0f} : Color4{0.28f, 0.40f, 0.58f, 0.76f},
                     sel, 1.0f);
        if (sel) {
            WinPlatform::DrawQuad(ix + 2.0f, iy + 29.5f, std::max(1.0f, cardW - 4.0f), 1.5f,
                                  UiTheme::MapBorder({1.0f, 0.86f + 0.10f * pulse, 0.24f, 0.82f}, true));
        }
        const bool isThemedSlot = (it.themeRole != PTR_None);
        const Color4 thumbBg = (isThemedSlot && m_themeIndex == 4)
            ? Color4{0.58f, 0.72f, 0.50f, 0.92f}
            : ((isThemedSlot && (m_themeIndex == 6 || m_themeIndex == 7))
                ? Color4{0.20f, 0.24f, 0.30f, 0.92f}
                : (sel ? Color4{0.08f, 0.15f, 0.29f, 0.82f} : Color4{0.05f, 0.08f, 0.14f, 0.84f}));
        DrawEdRecessedBox(ix + 3.0f, iy + 2.0f, std::max(4.0f, cardW - 6.0f), 17.0f,
                          thumbBg,
                          sel ? Color4{0.44f, 0.74f, 1.0f, 0.52f}  : Color4{0.20f, 0.30f, 0.46f, 0.46f});
        int spW = 0, spH = 0;
        if (it.previewSprite && atlases.GetSpriteSize(it.previewSprite, spW, spH) && spW > 0 && spH > 0) {
            float dw = 12.0f, dh = 12.0f;
            if (it.themeRole >= PTR_Square && it.themeRole <= PTR_Slab) {
                if (std::fabs(it.w - it.h) < 1.0f) {
                    float sz = 12.0f;
                    if (it.w <= 12.0f) sz = 6.5f;
                    else if (it.w <= 22.0f) sz = 8.5f;
                    else if (it.w <= 32.0f) sz = 10.5f;
                    else if (it.w <= 42.0f) sz = 12.0f;
                    else if (it.w <= 64.0f) sz = 13.5f;
                    else sz = 14.5f;
                    dw = sz;
                    dh = sz;
                } else {
                    float fit = std::min(26.0f / std::max(1.0f, it.w), 14.0f / std::max(1.0f, it.h));
                    dw = std::max(3.5f, it.w * fit);
                    dh = std::max(3.5f, it.h * fit);
                }
            } else {
                float fit = std::min(26.0f / (float)spW, 14.0f / (float)spH);
                dw = (float)spW * fit;
                dh = (float)spH * fit;
            }
            atlases.DrawSprite(it.previewSprite, ix + cardW * 0.5f - dw * 0.5f, iy + 10.5f - dh * 0.5f, dw, dh);
        } else if (it.typeId == 22) {
            float sx = ix + cardW * 0.5f - 10.0f;
            WinPlatform::DrawQuad(sx, iy + 4.0f, 20.0f, 13.0f, {0.18f, 0.56f, 0.88f, 0.88f});
            WinPlatform::DrawQuad(sx, iy + 4.0f, 20.0f, 3.0f, {0.58f, 0.88f, 1.0f, 0.95f});
            WinPlatform::DrawQuad(sx + 3.0f, iy + 9.5f, 6.0f, 1.5f, {0.72f, 0.94f, 1.0f, 0.70f});
            WinPlatform::DrawQuad(sx + 11.0f, iy + 12.5f, 5.0f, 1.5f, {0.72f, 0.94f, 1.0f, 0.60f});
        } else if (it.typeId == 118) {
            float sx = ix + cardW * 0.5f - 10.0f;
            WinPlatform::DrawQuad(sx, iy + 4.0f, 20.0f, 13.0f, {0.84f, 0.70f, 0.36f, 0.92f});
            WinPlatform::DrawQuad(sx, iy + 4.0f, 20.0f, 2.5f, {0.96f, 0.86f, 0.54f, 0.95f});
            WinPlatform::DrawQuad(sx + 4.0f, iy + 8.5f, 2.0f, 2.0f, {0.66f, 0.52f, 0.24f, 0.85f});
            WinPlatform::DrawQuad(sx + 13.0f, iy + 10.5f, 2.0f, 2.0f, {0.98f, 0.90f, 0.64f, 0.85f});
            WinPlatform::DrawQuad(sx + 8.0f, iy + 13.5f, 2.0f, 2.0f, {0.66f, 0.52f, 0.24f, 0.80f});
        }
        const char* cardLbl = Loc::IsZh() ? it.labelZh : it.label;
        DrawEdCenteredInBox(font, ix, iy + 19.5f, cardW, 11.0f, cardLbl, 0.19f,
                            sel ? Color4{1.0f, 0.96f, 0.50f, 1.0f} : Color4{0.86f, 0.92f, 1.0f, 1.0f}, 2.0f, 1.0f);
    }

    if (m_bgPickerOpen) {
        DrawBgPickerModal(atlases, font);
    } else if (m_templateOpen) {
        DrawTemplateModal(font);
    } else if (m_libraryOpen) {
        DrawLibraryModal(font);
    }
}
