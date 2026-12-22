#include "game/LevelEditor.h"
#include "engine/Loc.h"
#include "engine/TypeMap.h"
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

namespace {
    constexpr float kEditorZoom = 0.7f;
    constexpr float kRadToDeg = 57.2957795f;
    constexpr float kDegToRad = 0.0174532925f;
    constexpr size_t kMaxUndo = 64;

    constexpr int kThemeCount = 10;
    constexpr int kFooterThemeMagicOff = 528;
    constexpr int kFooterWorldLevelOff = 532;
    constexpr int kFooterThemeIdxOff = 536;
    constexpr int kFooterThemeMagic = 0x4D445448; // 'MDTH'

    constexpr float kTopBtnW[11] = { 36.0f, 38.0f, 36.0f, 49.0f, 57.0f, 32.0f, 49.0f, 36.0f, 52.0f, 34.0f, 34.0f };
    constexpr float kTopBtnGap = 2.0f;
    constexpr float kInspW = 164.0f;
    constexpr float kInspH = 236.0f;
    constexpr float kBatchInspH = 140.0f;

    constexpr EditorThemeSpec kThemes[kThemeCount] = {
        { "W1",  "涂鸦", 1,   10, 255, 255, 240 },
        { "W2",  "工业", 51,   0, 255, 255, 255 },
        { "W3",  "粘土", 101, 29, 255, 255, 255 },
        { "B1",  "复古", 151,  6, 255, 255, 255 },
        { "B2",  "掌机", 161,  7, 255, 255, 255 },
        { "B3",  "像素", 171, 17, 255, 255, 255 },
        { "B4",  "黑白", 181, 18, 255, 255, 255 },
        { "B5",  "怀旧", 191, 24, 255, 255, 255 },
        { "B6",  "暗夜", 201, 13, 255, 255, 255 },
        { "TUT", "教学", 41,  31, 255, 255, 255 }
    };

    const char* GetThemeDisplayLabel(int idx) {
        int i = std::max(0, std::min(kThemeCount - 1, idx));
        return Loc::IsZh() ? kThemes[i].labelZh : kThemes[i].label;
    }

    struct BgCatalogEntry {
        int bgId;
        int tab;          // 0=W1, 1=W2, 2=W3, 3=BONUS, 4=VAULT, 5=WEB
        const char* nameEn;
        const char* nameZh;
        const char* tag;  // e.g. "CC0", "OGA-BY", or ""
    };

    constexpr BgCatalogEntry kBgCatalog[69] = {
        // Tab 0: W1 / 涂鸦 (9)
        { 10, 0, "DOODLE CLIFF",     "涂鸦岩壁",     "" },
        {  5, 0, "DOODLE DUSK",      "涂鸦黄昏",     "" },
        {  9, 0, "DOODLE VALLEY",    "涂鸦峡谷",     "" },
        { 11, 0, "DOODLE MEADOW",    "涂鸦草坡",     "" },
        { 12, 0, "DOODLE RUINS",     "涂鸦遗迹",     "" },
        { 13, 0, "DOODLE NIGHT",     "涂鸦暗夜",     "" },
        { 14, 0, "DOODLE HILLS",     "涂鸦远山",     "" },
        { 15, 0, "DOODLE LAB",       "涂鸦工坊",     "" },
        {  8, 0, "DOODLE MIST",      "涂鸦薄雾",     "" },
        // Tab 1: W2 / 工业 (7)
        {  0, 1, "FACTORY DAWN",     "工业晨雾",     "" },
        {  1, 1, "FACTORY PIPES",    "钢铁管道",     "" },
        {  2, 1, "FACTORY SMOG",     "重工烟云",     "" },
        {  3, 1, "FACTORY SUNSET",   "熔炉落日",     "" },
        {  4, 1, "FACTORY SKY",      "工业高空",     "" },
        { 32, 1, "DOODLE ALT A",     "手绘郊野 A",   "" },
        { 33, 1, "DOODLE ALT B",     "手绘郊野 B",   "" },
        // Tab 2: W3 / 粘土 (13)
        { 16, 2, "CLAY SKY 1",       "粘土晴空 1",   "" },
        { 22, 2, "CLAY GROVE 2",     "粘土林野 2",   "" },
        { 23, 2, "CLAY RIDGE 3",     "粘土山脊 3",   "" },
        { 27, 2, "CLAY CANYON 4",    "粘土峡谷 4",   "" },
        { 28, 2, "CLAY TOWN 5",      "粘土小镇 5",   "" },
        { 29, 2, "CLAY MEADOW 6",    "粘土原野 6",   "" },
        { 30, 2, "CLAY DUSK 7",      "粘土黄昏 7",   "" },
        { 34, 2, "CLAY MIST 8",      "粘土迷雾 8",   "" },
        { 35, 2, "CLAY HIDDEN 9",    "粘土秘境 9",   "UNUSED" },
        { 36, 2, "CLAY FROST 10",    "粘土霜野 10",  "" },
        { 37, 2, "CLAY CAVE 11",     "粘土洞窟 11",  "" },
        { 38, 2, "CLAY STORM 12",    "粘土阴云 12",  "" },
        { 39, 2, "CLAY NIGHT 13",    "粘土夜幕 13",  "" },
        // Tab 3: BONUS / 奖励 (11)
        { 31, 3, "TUTORIAL SKY",     "教学营晴空",   "" },
        {  6, 3, "RETRO CITY",       "复古霓虹城",   "" },
        {  7, 3, "MINI BOY",         "掌机青绿屏",   "" },
        { 17, 3, "8-BIT WORLD",      "8位像素天空",  "" },
        { 18, 3, "NOIR SKETCH 1",    "黑白手绘 1",   "" },
        { 19, 3, "NOIR SKETCH 2",    "黑白手绘 2",   "" },
        { 20, 3, "NOIR SKETCH 3",    "黑白手绘 3",   "" },
        { 21, 3, "NOIR SKETCH 4",    "黑白手绘 4",   "" },
        { 24, 3, "POCKET ZX 1",      "怀旧网格 1",   "" },
        { 25, 3, "POCKET ZX 2",      "怀旧网格 2",   "" },
        { 26, 3, "POCKET ZX 3",      "怀旧网格 3",   "" },
        // Tab 4: VAULT / 典藏 (17 newly excavated 960x640 APK backgrounds)
        { 40, 4, "DOODLE MAP SKY",   "涂鸦晴空",     "APK" },
        { 41, 4, "TWILIGHT DUSK",    "紫青暮色",     "APK" },
        { 42, 4, "MISTY FACTORY",    "迷雾工业",     "APK" },
        { 43, 4, "CRIMSON FACTORY",  "猩红工厂",     "APK" },
        { 44, 4, "CLAY FIELDS",      "粘土田野",     "APK" },
        { 45, 4, "FIERY SUNSET",     "烈焰夕阳",     "APK" },
        { 46, 4, "RETRO PANORAMA",   "复古全景",     "APK" },
        { 47, 4, "MINIBOY PANORAMA", "掌机全景",     "APK" },
        { 48, 4, "8-BIT PANORAMA",   "像素全景",     "APK" },
        { 49, 4, "NOIR PANORAMA",    "黑白全景",     "APK" },
        { 51, 4, "ZX PANORAMA",      "怀旧全景",     "APK" },
        { 52, 4, "DARK PURPLE CITY", "暗夜紫城",     "APK" },
        { 53, 4, "GEOMETRIC MAZE",   "几何迷宫",     "APK" },
        { 54, 4, "ABYSS GRADIENT",   "深海渐变",     "APK" },
        { 55, 4, "OCEAN DIAMOND",    "海蓝菱格",     "APK" },
        { 56, 4, "FOREST DIAMOND",   "森绿菱格",     "APK" },
        { 57, 4, "GOLD DIAMOND",     "鎏金菱格",     "APK" },
        // Tab 5: WEB / 精选网图 (12 curated CC0 / OGA-BY 3.0 backgrounds)
        { 100, 5, "SUNNY MEADOW",    "晴空草丘",     "CC0" },
        { 101, 5, "GOLDEN DESERT",   "金沙荒漠",     "CC0" },
        { 102, 5, "SHROOM GROVE",    "蘑菇奇境",     "CC0" },
        { 103, 5, "CLOUD VALLEY",    "浮云山谷",     "CC0" },
        { 104, 5, "MORNING SUNRISE", "破晓晨曦",     "CC0" },
        { 105, 5, "MILKY WAY",       "浩瀚银河",     "CC0" },
        { 106, 5, "COSMIC NEBULA",   "紫罗星云",     "CC0" },
        { 107, 5, "DEEP SPACE",      "深空星海",     "CC0" },
        { 108, 5, "CANDY LAND",      "糖果王国",     "OGA-BY" },
        { 109, 5, "FANTASY FOREST",  "奇幻幽林",     "OGA-BY" },
        { 110, 5, "MYSTIC REALM",    "魔法仙境",     "OGA-BY" },
        { 111, 5, "TROPICAL BEACH",  "碧海沙滩",     "OGA-BY" }
    };

    constexpr const char* kBgTabEn[6] = { "W1(9)", "W2(7)", "W3(13)", "BONUS(11)", "VAULT(17)", "WEB(12)" };
    constexpr const char* kBgTabZh[6] = { "涂鸦(9)", "工业(7)", "粘土(13)", "奖励(11)", "典藏(17)", "精选网图(12)" };
    constexpr const char* kBgTabNameEn[6] = { "DOODLE WORLD", "INDUSTRIAL", "CLAY TOWN", "BONUS & TUT", "ORIGINAL VAULT", "CURATED WEB" };
    constexpr const char* kBgTabNameZh[6] = { "涂鸦世界", "工业区", "粘土小镇", "奖励与教学", "原版典藏", "精选网图" };

    int GetBgTabIndices(int tab, int outIndices[32]) {
        int n = 0;
        for (int i = 0; i < 69 && n < 32; ++i) {
            if (kBgCatalog[i].tab == tab) outIndices[n++] = i;
        }
        return n;
    }

    int ThemeIndexForLevelId(int levelId) {
        if (levelId == 19 || (levelId >= 41 && levelId <= 47)) return 9;
        if (levelId == 0 || (levelId >= 1 && levelId <= 40)) return 0;
        if (levelId >= 51 && levelId <= 99) return 1;
        if (levelId >= 101 && levelId <= 149) return 2;
        if (levelId >= 151 && levelId <= 159) return 3;
        if (levelId >= 161 && levelId <= 169) return 4;
        if (levelId >= 171 && levelId <= 179) return 5;
        if (levelId >= 181 && levelId <= 189) return 6;
        if (levelId >= 191 && levelId <= 199) return 7;
        if (levelId >= 201 && levelId <= 209) return 8;
        return 0;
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

    constexpr const char* kTabNames[4] = { "TERRAIN", "HAZARDS", "GIZMOS", "GOALS" };
    constexpr const char* kTabNamesZh[4] = { "地形", "陷阱", "机关", "目标" };

    const char* GetTabLabel(int t) {
        return Loc::IsZh() ? kTabNamesZh[std::max(0, std::min(3, t))]
                           : kTabNames[std::max(0, std::min(3, t))];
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
        return msg;
    }

    const char* GetPaletteLabel(int typeId, const char* fallback) {
        if (!Loc::IsZh()) {
            switch (typeId) {
            case 7:   return "BLOCK 40";
            case 1:   return "WIDE 100";
            case 2:   return "SLAB 140";
            case 8:   return "BIG 60";
            case 15:  return "BRICK";
            case 20:  return "CRUMBLE";
            case 116: return "BELT";
            case 679: return "ICE";
            case 22:  return "WATER";
            case 118: return "SAND";
            case 115: return "SPIKE 40";
            case 174: return "SPIKE 20";
            case 23:  return "BIG SPIKE";
            case 26:  return "SAW 40";
            case 27:  return "SAW 70";
            case 196: return "TRAP";
            case 173: return "FLAMER";
            case 195: return "CHASER";
            case 183: return "TURRET";
            case 206: return "ROCKET";
            case 651: return "LASER";
            case 197: return "ROLLER";
            case 177: return "BALLOON";
            case 205: return "BUBBLE";
            case 179: return "UFO";
            case 739: return "CANNON";
            case 654: return "PORTAL";
            case 652: return "SHRINK";
            case 653: return "GROW";
            case 420: return "TOGGLE";
            case 485: return "SWITCH";
            case 0:   return "SPAWN";
            case 58:  return "EXIT";
            case 57:  return "SHROOM";
            case 99:  return "SECRET";
            case 204: return "BIRD";
            case 220: return "FIREFLY";
            default:  return fallback;
            }
        }
        switch (typeId) {
        case 7:   return "草地砖";
        case 1:   return "宽平台";
        case 2:   return "长薄板";
        case 8:   return "大方块";
        case 15:  return "可碎砖";
        case 20:  return "塌陷块";
        case 116: return "传送带";
        case 679: return "冰砖";
        case 22:  return "水流";
        case 118: return "流沙";
        case 115: return "长尖刺";
        case 174: return "小尖刺";
        case 23:  return "大尖刺";
        case 26:  return "小电锯";
        case 27:  return "大电锯";
        case 196: return "捕兽夹";
        case 173: return "喷火怪";
        case 195: return "追击怪";
        case 183: return "子弹炮";
        case 206: return "导弹塔";
        case 651: return "激光塔";
        case 197: return "刺滚轮";
        case 177: return "气球";
        case 205: return "气泡";
        case 179: return "飞碟";
        case 739: return "大炮";
        case 654: return "传送门";
        case 652: return "缩小门";
        case 653: return "放大门";
        case 420: return "开关砖";
        case 485: return "开关钮";
        case 0:   return "出生点";
        case 58:  return "终点门";
        case 57:  return "蘑菇";
        case 99:  return "隐藏彩蛋";
        case 204: return "小鸟";
        case 220: return "萤火虫";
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
        { "BLK40",  7,   40, 40, false, 0.0f,   0.0f, 0.0f, false, false, "2x_40x40a" },
        { "W100",   1,  100, 40, false, 0.0f,   0.0f, 0.0f, false, false, "2x_100x40a" },
        { "SLAB",   2,  140, 20, false, 0.0f,   0.0f, 0.0f, false, false, "2x_140x20a" },
        { "BIG60",  8,   60, 60, false, 0.0f,   0.0f, 0.0f, false, false, "2x_60x60a" },
        { "BRICK", 15,   40, 20, false, 0.0f,   0.0f, 0.0f, false, false, "2x_brick_40x20" },
        { "FALL",  20,   40, 40, false, 0.0f,   0.0f, 0.0f, false, false, "2x_fallenblock_40x40a" },
        { "BELT", 116,  140, 20, false, 10.0f, 100.0f, 0.0f, false, false, "2x_w2_elevator_140x20a_01" },
        { "ICE",  679,   40, 40, false, 0.0f,   0.0f, 0.0f, false, false, "2x_w3_block_ice_40x40a" },
        { "WATER", 22,   40, 40, true,  10.0f,  80.0f, 0.0f, false, false, "2x_water_40x40_0001" },
        { "SAND", 118,   40, 40, true,  8.0f,   80.0f, 0.0f, false, false, "2x_sand_40x40_01" }
    };

    constexpr EditorPaletteItem kTab1Items[] = {
        { "SPK40", 115, 40, 20, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_spikes_40x20a" },
        { "SPK20", 174, 20, 20, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_spikes_20x20a" },
        { "SPKBG",  23, 40, 40, true,  0.0f,   0.0f, 0.0f, false, false, "2x_spikes_40x40a" },
        { "SAW40",  26, 40, 40, true,  0.0f,   0.0f, 0.0f, false, false, "2x_circular_40x40_01" },
        { "SAW70",  27, 70, 70, true,  0.0f,   0.0f, 0.0f, false, false, "2x_circular_70x70_01" },
        { "TRAP",  196, 50, 30, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_kapkan_50x30_close_00" },
        { "FIRE",  173, 20, 30, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_monstr_30x20_01" },
        { "CHASE", 195, 36, 36, true,  0.0f, 130.0f, 0.0f, false, false, "2x_w2_monstr_40x50_sleep_01" },
        { "GUN",   183, 60, 60, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_gun_60x60a" },
        { "RCKT",  206, 70, 70, true,  0.0f,   0.0f, 0.0f, false, false, "2x_rocket_gun" },
        { "LASER", 651, 60, 60, true,  0.0f, 220.0f, 0.0f, false, false, "2x_w3_laser_gun" },
        { "ROLL",  197, 60, 60, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_val_60x60_01" }
    };

    constexpr EditorPaletteItem kTab2Items[] = {
        { "BLN",   177, 30, 50, true,   0.0f,  0.0f,  0.0f, false, false, "2x_w2_baloon_30x50_stay_01" },
        { "BUBL",  205, 40, 40, true,   0.0f, 80.0f,  0.0f, false, false, "2x_bubble_stay_01" },
        { "UFO",   179, 70, 60, true,   0.0f,  0.0f,  0.0f, false, false, "2x_w2_ufo_70x60_open" },
        { "CANN",  739, 70, 70, true,  22.0f,  0.0f, 60.0f, false, false, "2x_w3_goodturret" },
        { "PRTL",  654, 40, 40, true,   0.0f,  1.0f,  0.0f, false, true,  "2x_w3_teleport_01" },
        { "MINI",  652, 40, 40, true,   0.0f,  0.0f,  0.0f, false, false, "2x_w3_portal_red_01" },
        { "GROW",  653, 40, 40, true,   0.0f,  0.0f,  0.0f, false, false, "2x_w3_portal_green_01" },
        { "TOGL",  420, 30, 30, false,  0.5f,  0.0f,  0.0f, false, false, "2x_bonus4_block_30x30a" },
        { "SWTCH", 485, 30, 20, false,  0.0f,  0.0f,  0.0f, false, false, "2x_bonus7_button" }
    };

    constexpr EditorPaletteItem kTab3Items[] = {
        { "SPAWN",   0, 20, 28, true,  0.0f,  0.0f, 0.0f, true,  false, "hero_breath_01" },
        { "DOOR",   58, 40, 50, true,  0.0f,  0.0f, 0.0f, false, false, "door_01" },
        { "MUSH",   57, 30, 30, true,  0.0f,  0.0f, 0.0f, false, false, "2x_mushroom" },
        { "SECR",   99, 30, 30, true,  0.0f, 90.0f, 0.0f, false, false, "secret_item_minecraft" },
        { "BIRD",  204, 24, 24, true,  0.0f,  0.0f, 0.0f, false, false, "bird_1_stay_01" },
        { "FLIES", 220, 40, 40, true,  0.0f, 80.0f, 0.0f, false, false, "2x_mushroom_fx" }
    };

    const EditorPaletteItem* GetTabItems(int tab, int& outCount) {
        switch (tab) {
        case 0: outCount = (int)(sizeof(kTab0Items) / sizeof(kTab0Items[0])); return kTab0Items;
        case 1: outCount = (int)(sizeof(kTab1Items) / sizeof(kTab1Items[0])); return kTab1Items;
        case 2: outCount = (int)(sizeof(kTab2Items) / sizeof(kTab2Items[0])); return kTab2Items;
        default: outCount = (int)(sizeof(kTab3Items) / sizeof(kTab3Items[0])); return kTab3Items;
        }
    }

    bool HitRect(float px, float py, float x, float y, float w, float h) {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }

    float FitEdFontScale(const HgeFont& font, const std::string& text, float baseScale, float maxW, float maxH = 0.0f) {
        if (text.empty()) return baseScale;
        float sc = baseScale;
        if (maxH > 1.0f) {
            float lh1 = font.GetLineHeight(1.0f);
            if (lh1 > 0.01f && sc * lh1 > maxH) {
                sc = std::max(0.11f, maxH / lh1);
            }
        }
        if (maxW <= 1.0f) return sc;
        float w = font.GetStringWidth(text, sc);
        if (w <= maxW) return sc;
        if (font.GetStringWidth(text, sc * 0.86f) <= maxW) return sc * 0.86f;
        if (font.GetStringWidth(text, sc * 0.74f) <= maxW) return sc * 0.74f;
        return std::max(0.11f, sc * (maxW / std::max(1.0f, w)) * 0.98f);
    }

    void DrawEdPanel(float x, float y, float w, float h,
                     const Color4& topBg, const Color4& botBg,
                     const Color4& borderCol, float shadowOff = 3.0f, bool strongGlow = false) {
        if (shadowOff > 0.01f) {
            WinPlatform::DrawQuad(x + shadowOff, y + shadowOff, w, h, {0.0f, 0.0f, 0.0f, 0.42f});
        }
        if (strongGlow) {
            WinPlatform::DrawQuad(x - 3.5f, y - 3.5f, w + 7.0f, h + 7.0f,
                                  {borderCol.r, borderCol.g, borderCol.b, 0.22f});
        }
        WinPlatform::DrawQuad(x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, {0.02f, 0.04f, 0.08f, 0.90f});
        WinPlatform::DrawQuad(x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, borderCol);
        WinPlatform::DrawGradientQuad(x, y, w, h, topBg, botBg);
        float glossH = std::max(2.0f, h * 0.34f);
        WinPlatform::DrawGradientQuad(x, y, w, glossH, {1.0f, 1.0f, 1.0f, 0.11f}, {1.0f, 1.0f, 1.0f, 0.0f});
        WinPlatform::DrawQuad(x, y, w, 1.0f, {1.0f, 1.0f, 1.0f, 0.24f});
        WinPlatform::DrawQuad(x, y + h - 1.0f, w, 1.0f, {0.0f, 0.0f, 0.0f, 0.28f});
    }

    void DrawEdButton(float x, float y, float w, float h,
                      const Color4& topBg, const Color4& botBg,
                      const Color4& borderCol, bool glow = false, float shadowOff = 1.5f) {
        if (glow) {
            WinPlatform::DrawQuad(x - 1.5f, y - 1.5f, w + 3.0f, h + 3.0f,
                                  {borderCol.r, borderCol.g, borderCol.b, 0.26f});
        }
        if (shadowOff > 0.01f) {
            WinPlatform::DrawQuad(x + shadowOff, y + shadowOff, w, h, {0.0f, 0.0f, 0.0f, 0.34f});
        }
        WinPlatform::DrawQuad(x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, {0.02f, 0.04f, 0.08f, 0.92f});
        WinPlatform::DrawQuad(x, y, w, h, borderCol);
        float iw = std::max(1.0f, w - 2.0f);
        float ih = std::max(1.0f, h - 2.0f);
        WinPlatform::DrawGradientQuad(x + 1.0f, y + 1.0f, iw, ih, topBg, botBg);
        WinPlatform::DrawGradientQuad(x + 1.0f, y + 1.0f, iw, std::max(2.0f, ih * 0.42f),
                                      {1.0f, 1.0f, 1.0f, 0.16f}, {1.0f, 1.0f, 1.0f, 0.0f});
        WinPlatform::DrawQuad(x + 1.0f, y + 1.0f, iw, 1.0f, {1.0f, 1.0f, 1.0f, 0.28f});
        WinPlatform::DrawQuad(x + 1.0f, y + h - 2.0f, iw, 1.0f, {0.0f, 0.0f, 0.0f, 0.34f});
    }

    void DrawEdRecessedBox(float x, float y, float w, float h,
                           const Color4& bg, const Color4& borderCol) {
        WinPlatform::DrawQuad(x, y, w, h, borderCol);
        float iw = std::max(1.0f, w - 2.0f);
        float ih = std::max(1.0f, h - 2.0f);
        WinPlatform::DrawQuad(x + 1.0f, y + 1.0f, iw, ih, bg);
        WinPlatform::DrawQuad(x + 1.0f, y + 1.0f, iw, 1.0f, {0.0f, 0.0f, 0.0f, 0.30f});
        WinPlatform::DrawQuad(x + 1.0f, y + h - 2.0f, iw, 1.0f, {1.0f, 1.0f, 1.0f, 0.08f});
    }

    void DrawEdSplitHairline(float x, float y, float w, float h,
                             const Color4& edgeCol, const Color4& midCol) {
        float hw = w * 0.5f;
        WinPlatform::DrawGradientQuadH(x, y, hw, h, edgeCol, midCol);
        WinPlatform::DrawGradientQuadH(x + hw, y, hw, h, midCol, edgeCol);
    }

    void DrawEdCenteredLabel(const HgeFont& font, float x, float w, float textY,
                             const char* lbl, float baseScale, const Color4& fg, float padX = 4.0f) {
        float sc = FitEdFontScale(font, lbl, baseScale, std::max(4.0f, w - padX));
        float tw = font.GetStringWidth(lbl, sc);
        font.Render(x + std::max(2.0f, (w - tw) * 0.5f), textY, lbl, sc, fg);
    }

    void DrawEdCenteredInBox(const HgeFont& font, float x, float y, float w, float h,
                             const std::string& lbl, float baseScale, const Color4& fg,
                             float padX = 4.0f, float padY = 2.0f) {
        float sc = FitEdFontScale(font, lbl, baseScale, std::max(4.0f, w - padX), std::max(4.0f, h - padY));
        float tw = font.GetStringWidth(lbl, sc);
        float th = font.GetLineHeight(sc);
        font.Render(x + (w - tw) * 0.5f, y + (h - th) * 0.5f, lbl, sc, fg);
    }

    void DrawEdLeftInBox(const HgeFont& font, float x, float y, float w, float h,
                         const std::string& lbl, float baseScale, const Color4& fg,
                         float padL = 5.0f, float padR = 4.0f, float padY = 2.0f) {
        float sc = FitEdFontScale(font, lbl, baseScale, std::max(4.0f, w - padL - padR), std::max(4.0f, h - padY));
        float th = font.GetLineHeight(sc);
        font.Render(x + padL, y + (h - th) * 0.5f, lbl, sc, fg);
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
        return kThemes[ThemeIndexForBgId(bgId)].label;
    }

    bool HasLevelExtension(const std::string& fileName) {
        std::string low = ToLowerAscii(fileName);
        if (low.size() >= 6 && low.compare(low.size() - 6, 6, ".mdlvl") == 0) return true;
        if (low.size() >= 4 && low.compare(low.size() - 4, 4, ".txt") == 0) return true;
        return false;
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
    WriteThemeTagToFooter();
    RebuildPreview(atlases);
    m_statusMsg = std::string("TILESET: ") + GetThemeDisplayLabel(m_themeIndex);
    m_statusTimer = 1.8f;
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
                    entry.themeLabel = kThemes[ti].label;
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
    PushUndo();
    m_data = std::move(loaded);
    EnsureFooterDefaults();
    m_currentManagedFile = path;
    m_currentFilePath = path;
    m_remixSourceLevel = 0;
    m_dirty = false;
    CancelActiveGesture();
    ClearSelection();
    m_nextUid = 1000;
    for (const auto& r : m_data.rects) {
        if (r.uid >= m_nextUid) m_nextUid = r.uid + 1;
    }
    ResolveThemeFromData(atlases);
    RebuildPreview(atlases);
    m_camX = (float)ReadFooterInt(m_data.footer, 56);
    m_camY = (float)ReadFooterInt(m_data.footer, 60);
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
    PushUndo();
    m_data = std::move(loaded);
    EnsureFooterDefaults();
    m_currentManagedFile = targetPath;
    m_currentFilePath = targetPath;
    m_remixSourceLevel = 0;
    m_dirty = false;
    CancelActiveGesture();
    ClearSelection();
    m_nextUid = 1000;
    for (const auto& r : m_data.rects) {
        if (r.uid >= m_nextUid) m_nextUid = r.uid + 1;
    }
    ResolveThemeFromData(atlases);
    RebuildPreview(atlases);
    m_camX = (float)ReadFooterInt(m_data.footer, 56);
    m_camY = (float)ReadFooterInt(m_data.footer, 60);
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
    RefreshLibrary();
    m_statusMsg = "DELETED: " + ToUpperAscii(entry.name);
    m_statusTimer = 2.2f;
    return true;
}

int LevelEditor::GetThemeWorldLevel() const {
    return m_worldThemeLevel;
}

std::string LevelEditor::PopStatusMessage() {
    std::string out = std::move(m_statusMsg);
    m_statusMsg.clear();
    return out;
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
    WriteFooterInt(m_data.footer, kFooterThemeMagicOff, kFooterThemeMagic);
    WriteFooterInt(m_data.footer, kFooterWorldLevelOff, m_worldThemeLevel);
    WriteFooterInt(m_data.footer, kFooterThemeIdxOff, m_themeIndex);
}

void LevelEditor::ResolveThemeFromData(SpriteAtlasManager& atlases, int explicitLevelId) {
    if (explicitLevelId >= 0) {
        m_worldThemeLevel = explicitLevelId;
        m_themeIndex = ThemeIndexForLevelId(explicitLevelId);
        m_data.levelIndex = explicitLevelId;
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
    } else {
        int bgId = ReadFooterInt(m_data.footer, 36);
        m_themeIndex = InferLegacyThemeIndex(bgId, m_data.rects);
        m_worldThemeLevel = kThemes[m_themeIndex].worldThemeLevel;
        m_data.levelIndex = m_worldThemeLevel;
    }
    SyncThemeFromData(atlases);
}

void LevelEditor::SelectTheme(int themeIdx, SpriteAtlasManager& atlases) {
    m_themeIndex = (themeIdx % kThemeCount + kThemeCount) % kThemeCount;
    const auto& th = kThemes[m_themeIndex];
    m_worldThemeLevel = th.worldThemeLevel;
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
        m_undoStack.erase(m_undoStack.begin());
    }
    m_undoStack.push_back(m_data);
    m_redoStack.clear();
    m_dirty = true;
}

void LevelEditor::Undo(SpriteAtlasManager& atlases) {
    if (m_undoStack.empty()) return;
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
        bool overlaps = (r.x2 >= minX && r.x1 <= maxX && r.y2 >= minY && r.y1 <= maxY);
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
    const EditorPaletteItem* items = GetTabItems(m_activeTab, count);
    if (m_activeItem < 0 || m_activeItem >= count) return;
    const EditorPaletteItem& it = items[m_activeItem];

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
        int layer = (it.typeId == 57 || it.typeId == 58 || it.typeId == 99 || it.typeId == 204) ? 2 : (it.passable ? 1 : 0);
        RawGameRectData r = MakeRawRect(NextUid(), it.typeId, px, py, it.w, it.h, it.passable, layer, it.animSpeed, it.param1, it.param2);
        m_data.rects.push_back(r);
        SelectSingle((int)m_data.rects.size() - 1);
    }
    RebuildPreview(atlases);
}

void LevelEditor::DeleteSelected(SpriteAtlasManager& atlases) {
    SyncSelectedIdx();
    if (m_selectedIndices.empty()) return;
    PushUndo();
    std::vector<int> sorted = m_selectedIndices;
    std::sort(sorted.begin(), sorted.end(), std::greater<int>());
    for (int idx : sorted) {
        if (idx >= 0 && idx < (int)m_data.rects.size()) {
            m_data.rects.erase(m_data.rects.begin() + idx);
        }
    }
    int n = (int)sorted.size();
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
    for (int idx : sorted) {
        if (idx < 0 || idx >= (int)m_data.rects.size()) continue;
        RawGameRectData copy = m_data.rects[(size_t)idx];
        copy.uid = NextUid();
        copy.x1 += dx; copy.x2 += dx;
        m_data.rects.push_back(copy);
        newSel.push_back((int)m_data.rects.size() - 1);
    }
    m_selectedIndices = std::move(newSel);
    SyncSelectedIdx();
    RebuildPreview(atlases);
    int n = (int)m_selectedIndices.size();
    m_statusMsg = (n == 1) ? "CLONED OBJECT" : ("CLONED " + std::to_string(n) + " OBJECTS");
    m_statusTimer = 1.6f;
}

void LevelEditor::FlipSelected(SpriteAtlasManager& atlases) {
    SyncSelectedIdx();
    if (m_selectedIndices.empty()) return;
    PushUndo();
    if (m_selectedIndices.size() == 1) {
        auto& r = m_data.rects[(size_t)m_selectedIndices[0]];
        r.flipX = r.flipX ? 0 : 1;
        if (std::fabs(r.moveVelX) > 0.001f) r.moveVelX = -r.moveVelX;
        if (r.typeId == 183 || r.typeId == 206 || r.typeId == 651 || r.typeId == 739) {
            float a = 3.1415926f - r.aimAngle;
            while (a > 3.1415926f) a -= 6.2831853f;
            while (a < -3.1415926f) a += 6.2831853f;
            r.aimAngle = a;
        }
        m_statusMsg = "FLIPPED OBJECT";
    } else {
        float minX = 1e9f, maxX = -1e9f;
        for (int idx : m_selectedIndices) {
            const auto& r = m_data.rects[(size_t)idx];
            if (r.x1 < minX) minX = r.x1;
            if (r.x2 > maxX) maxX = r.x2;
        }
        float midX = (minX + maxX) * 0.5f;
        for (int idx : m_selectedIndices) {
            auto& r = m_data.rects[(size_t)idx];
            float nw = r.x2 - r.x1;
            float nx1 = 2.0f * midX - r.x2;
            r.x1 = nx1;
            r.x2 = nx1 + nw;
            r.flipX = r.flipX ? 0 : 1;
            r.moveVelX = -r.moveVelX;
            if (r.typeId == 183 || r.typeId == 206 || r.typeId == 651 || r.typeId == 739) {
                r.aimAngle = 3.1415926f - r.aimAngle;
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
    PushUndo();
    m_data = std::move(loaded);
    EnsureFooterDefaults();
    m_currentFilePath = path;
    CancelActiveGesture();
    ClearSelection();
    m_nextUid = 1000;
    for (const auto& r : m_data.rects) {
        if (r.uid >= m_nextUid) m_nextUid = r.uid + 1;
    }
    ResolveThemeFromData(atlases);
    RebuildPreview(atlases);
    m_camX = (float)ReadFooterInt(m_data.footer, 56);
    m_camY = (float)ReadFooterInt(m_data.footer, 60);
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
    if (!LoadFromFile(p, atlases)) return false;
    m_templateLevelId = levelId;
    m_currentFilePath.clear(); // Don't accidentally overwrite official campaign files
    m_currentManagedFile.clear();
    m_remixSourceLevel = levelId;
    m_dirty = false;
    ResolveThemeFromData(atlases, levelId);
    RebuildPreview(atlases);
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
        LevelFileData prev = m_data;
        bool hadContent = !prev.rects.empty();
        InitStarterLevel(atlases);
        if (hadContent) m_undoStack.push_back(std::move(prev));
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
                                  {0.12f, 0.22f, 0.38f, 0.98f}, {0.07f, 0.13f, 0.24f, 0.98f});
    WinPlatform::DrawQuad(px, py, mw, 1.0f, {1.0f, 1.0f, 1.0f, 0.24f});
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
                WinPlatform::DrawQuad(px + 10.0f, ry + 3.0f, 2.5f, 19.0f, {1.0f, 0.90f, 0.28f, 0.96f});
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
                                          {0.54f, 0.88f, 1.0f, 0.96f}, {0.24f, 0.58f, 0.86f, 0.96f});
            WinPlatform::DrawQuad(sbX + 1.0f, thumbY + 1.0f, 4.0f, 1.0f, {1.0f, 1.0f, 1.0f, 0.45f});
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
        LevelFileData prev = m_data;
        bool hadContent = !prev.rects.empty();
        InitStarterLevel(atlases);
        if (hadContent) m_undoStack.push_back(std::move(prev));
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
                                  {0.14f, 0.21f, 0.36f, 0.98f}, {0.07f, 0.12f, 0.22f, 0.98f});
    WinPlatform::DrawQuad(px, py, mw, 1.0f, {1.0f, 1.0f, 1.0f, 0.24f});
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
            WinPlatform::DrawQuad(px + 9.5f, ry + 2.0f, 2.5f, 10.5f, {1.0f, 0.90f, 0.28f, 0.98f});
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

        WinPlatform::DrawQuad(tx + 3.0f, ty + 29.0f, 37.0f, 13.0f,
                              !info.hasExitDoor ? Color4{0.46f, 0.26f, 0.06f, 0.86f}
                                                : Color4{0.04f, 0.08f, 0.16f, 0.72f});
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
    const float mh = 266.0f;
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
        if (HitRect(mx, my, px + 7.5f + t * 72.0f, py + 33.0f, 69.0f, 19.0f)) {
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
        float cy = py + 57.0f + row * 75.0f;
        if (HitRect(mx, my, cx, cy, 136.0f, 69.0f)) {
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
    // Bottom controls row (y = py + 208)
    const float by = py + 208.0f;
    if (HitRect(mx, my, px + 86.0f, by + 3.0f, 22.0f, 18.0f)) {
        SetWorldTilesetOnly(m_themeIndex + kThemeCount - 1, atlases);
        return;
    }
    if (HitRect(mx, my, px + 202.0f, by + 3.0f, 22.0f, 18.0f)) {
        SetWorldTilesetOnly(m_themeIndex + 1, atlases);
        return;
    }
    if (HitRect(mx, my, px + 236.0f, by, 118.0f, 24.0f)) {
        applyCurrent();
        return;
    }
    if (HitRect(mx, my, px + 360.0f, by, 72.0f, 24.0f)) {
        SetBgPickerOpen(false);
        return;
    }
}

void LevelEditor::DrawBgPickerModal(SpriteAtlasManager& atlases, const HgeFont& font) {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float mw = 444.0f;
    const float mh = 266.0f;
    const float px = (baseW - mw) * 0.5f;
    const float py = (baseH - mh) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_animTime * 5.2f);

    WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, baseH,
                                  {0.01f, 0.02f, 0.06f, 0.74f}, {0.0f, 0.0f, 0.02f, 0.82f});
    DrawEdPanel(px, py, mw, mh,
                {0.07f, 0.12f, 0.22f, 0.98f}, {0.04f, 0.07f, 0.14f, 0.98f},
                {0.68f, 0.54f, 0.98f, 0.96f}, 4.5f, true);
    WinPlatform::DrawGradientQuad(px, py, mw, 29.0f,
                                  {0.15f, 0.16f, 0.34f, 0.98f}, {0.08f, 0.10f, 0.22f, 0.98f});
    WinPlatform::DrawQuad(px, py, mw, 1.0f, {1.0f, 1.0f, 1.0f, 0.24f});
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
        DrawEdButton(tx, py + 33.0f, 69.0f, 19.0f,
                     act ? (t == 5 ? Color4{0.22f, 0.56f, 0.44f, 0.98f} : Color4{0.34f, 0.32f, 0.72f, 0.98f})
                         : Color4{0.12f, 0.17f, 0.29f, 0.94f},
                     act ? (t == 5 ? Color4{0.10f, 0.32f, 0.26f, 0.98f} : Color4{0.18f, 0.16f, 0.44f, 0.98f})
                         : Color4{0.07f, 0.10f, 0.18f, 0.94f},
                     act ? Color4{1.0f, 0.86f + 0.10f * pulse, 0.28f, 1.0f} : Color4{0.30f, 0.42f, 0.62f, 0.76f},
                     act, 0.8f);
        DrawEdCenteredInBox(font, tx, py + 33.0f, 69.0f, 19.0f,
                            Loc::IsZh() ? kBgTabZh[t] : kBgTabEn[t], 0.21f,
                            act ? Color4{1.0f, 0.97f, 0.58f, 1.0f} : Color4{0.84f, 0.90f, 1.0f, 1.0f}, 3.0f, 1.5f);
    }

    // 3x2 Live Visual Thumbnail Grid (lazy loads ONLY the 6 visible textures)
    int activeBgId = ReadFooterInt(m_data.footer, 36);
    if (activeBgId == 50) activeBgId = 10;
    const int startIdx = curPage * 6;
    for (int i = 0; i < 6; ++i) {
        int localIdx = startIdx + i;
        if (localIdx >= cnt) break;
        const auto& item = kBgCatalog[ids[localIdx]];
        int col = i % 3;
        int row = i / 3;
        float cx = px + 12.0f + col * 142.0f;
        float cy = py + 57.0f + row * 75.0f;
        bool sel = (localIdx == curSlot);
        bool isCur = (item.bgId == activeBgId);

        DrawEdButton(cx, cy, 136.0f, 69.0f,
                     sel ? Color4{0.26f, 0.42f, 0.72f, 0.98f} : Color4{0.11f, 0.16f, 0.28f, 0.94f},
                     sel ? Color4{0.13f, 0.23f, 0.44f, 0.98f} : Color4{0.06f, 0.09f, 0.17f, 0.94f},
                     sel ? Color4{1.0f, 0.86f + 0.10f * pulse, 0.24f, 1.0f}
                         : (isCur ? Color4{0.44f, 0.96f, 0.60f, 0.92f} : Color4{0.28f, 0.40f, 0.60f, 0.78f}),
                     sel, sel ? 1.5f : 0.8f);

        DrawEdRecessedBox(cx + 4.0f, cy + 4.0f, 128.0f, 46.0f,
                          {0.03f, 0.05f, 0.10f, 0.96f},
                          sel ? Color4{0.98f, 0.88f, 0.40f, 0.85f} : Color4{0.24f, 0.34f, 0.50f, 0.72f});
        if (const Texture* tex = atlases.LoadStandalone(GetBackgroundFilename(item.bgId))) {
            if (tex->id) {
                WinPlatform::DrawTexturedQuad(tex->id, cx + 5.0f, cy + 5.0f, 126.0f, 44.0f,
                                              0.0f, 0.0f, 1.0f, 1.0f, {1, 1, 1, 1});
            }
        }
        if (item.tag && item.tag[0]) {
            WinPlatform::DrawQuad(cx + 6.0f, cy + 6.0f, 34.0f, 11.5f, {0.02f, 0.05f, 0.12f, 0.78f});
            DrawEdCenteredInBox(font, cx + 6.0f, cy + 6.0f, 34.0f, 11.5f, item.tag, 0.165f,
                                {0.66f, 0.94f, 1.0f, 1.0f}, 2.0f, 0.5f);
        }
        if (isCur) {
            WinPlatform::DrawQuad(cx + 100.0f, cy + 6.0f, 30.0f, 12.0f, {0.10f, 0.52f, 0.28f, 0.92f});
            DrawEdCenteredInBox(font, cx + 100.0f, cy + 6.0f, 30.0f, 12.0f, Loc::L("NOW", "当前"), 0.175f,
                                {0.94f, 1.0f, 0.94f, 1.0f}, 2.0f, 0.5f);
        }
        DrawEdCenteredInBox(font, cx + 4.0f, cy + 51.5f, 128.0f, 14.5f,
                            Loc::L(item.nameEn, item.nameZh), 0.215f,
                            sel ? Color4{1.0f, 0.96f, 0.56f, 1.0f} : Color4{0.92f, 0.95f, 1.0f, 1.0f}, 4.0f, 1.0f);
    }

    // Bottom Controls Row (y = py + 208)
    const float by = py + 208.0f;
    DrawEdRecessedBox(px + 12.0f, by, 218.0f, 24.0f,
                      {0.04f, 0.07f, 0.14f, 0.94f}, {0.30f, 0.46f, 0.68f, 0.80f});
    DrawEdLeftInBox(font, px + 12.0f, by, 72.0f, 24.0f, Loc::L("TILESET:", "图块风格:"), 0.22f,
                    {0.78f, 0.90f, 1.0f, 1.0f}, 8.0f, 2.0f, 2.0f);
    DrawEdButton(px + 86.0f, by + 3.0f, 22.0f, 18.0f,
                 {0.22f, 0.34f, 0.56f, 0.96f}, {0.12f, 0.19f, 0.34f, 0.96f},
                 {0.46f, 0.70f, 0.96f, 0.90f}, false, 0.8f);
    DrawEdCenteredInBox(font, px + 86.0f, by + 3.0f, 22.0f, 18.0f, "<", 0.25f, {1, 1, 1, 1}, 2.0f, 1.0f);
    DrawEdRecessedBox(px + 110.0f, by + 3.0f, 90.0f, 18.0f,
                      {0.02f, 0.04f, 0.09f, 0.96f}, {0.58f, 0.46f, 0.88f, 0.78f});
    DrawEdCenteredInBox(font, px + 110.0f, by + 3.0f, 90.0f, 18.0f, GetThemeDisplayLabel(m_themeIndex), 0.225f,
                        {0.92f, 0.86f, 1.0f, 1.0f}, 4.0f, 1.5f);
    DrawEdButton(px + 202.0f, by + 3.0f, 22.0f, 18.0f,
                 {0.22f, 0.34f, 0.56f, 0.96f}, {0.12f, 0.19f, 0.34f, 0.96f},
                 {0.46f, 0.70f, 0.96f, 0.90f}, false, 0.8f);
    DrawEdCenteredInBox(font, px + 202.0f, by + 3.0f, 22.0f, 18.0f, ">", 0.25f, {1, 1, 1, 1}, 2.0f, 1.0f);

    DrawEdButton(px + 236.0f, by, 118.0f, 24.0f,
                 {0.20f, 0.68f, 0.36f, 0.98f}, {0.10f, 0.40f, 0.20f, 0.98f},
                 {0.48f, 0.98f, 0.60f, 0.98f}, true, 1.5f);
    DrawEdCenteredInBox(font, px + 236.0f, by, 118.0f, 24.0f, Loc::L("APPLY BG", "应用此背景"), 0.25f,
                        {1.0f, 0.98f, 0.68f, 1.0f}, 6.0f, 2.0f);

    DrawEdButton(px + 360.0f, by, 72.0f, 24.0f,
                 {0.24f, 0.30f, 0.44f, 0.96f}, {0.13f, 0.17f, 0.27f, 0.96f},
                 {0.46f, 0.58f, 0.78f, 0.88f}, false, 1.2f);
    DrawEdCenteredInBox(font, px + 360.0f, by, 72.0f, 24.0f, Loc::L("CLOSE", "关闭"), 0.245f, {1, 1, 1, 1}, 4.0f, 2.0f);

    // Footer info strip
    const auto& selItem = kBgCatalog[ids[curSlot]];
    DrawEdRecessedBox(px + 12.0f, py + 238.0f, 420.0f, 20.0f,
                      {0.03f, 0.06f, 0.12f, 0.94f}, {0.26f, 0.40f, 0.60f, 0.70f});
    char foot[160];
    std::snprintf(foot, sizeof(foot),
                  Loc::L("#%d  %s  -  %s%s%s  -  DBL-CLICK/ENTER APPLY  -  Q/E TAB",
                         "#%d  %s  ·  %s%s%s  ·  双击/回车应用  ·  Q/E 切分类"),
                  selItem.bgId,
                  Loc::L(selItem.nameEn, selItem.nameZh),
                  Loc::IsZh() ? kBgTabNameZh[selItem.tab] : kBgTabNameEn[selItem.tab],
                  (selItem.tag && selItem.tag[0]) ? " [" : "",
                  (selItem.tag && selItem.tag[0]) ? (std::string(selItem.tag) + "]").c_str() : "");
    DrawEdCenteredInBox(font, px + 12.0f, py + 238.0f, 420.0f, 20.0f, foot, 0.205f,
                        {0.80f, 0.92f, 1.0f, 1.0f}, 8.0f, 2.0f);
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
    const float viewW = baseW / kEditorZoom;
    const float viewH = WinPlatform::GetBaseVirtualHeight() / kEditorZoom;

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

    // Keyboard shortcuts
    if (WinPlatform::WasKeyPressed(VK_ESCAPE)) {
        if (!m_selectedIndices.empty()) {
            ClearSelection();
            return;
        }
        outBackToMenu = true;
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_F5)) { outPlaytest = true; return; }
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

    if (!ctrl && WinPlatform::WasKeyPressed('V')) m_toolMode = 1 - m_toolMode;
    if (!ctrl && WinPlatform::WasKeyPressed('G')) {
        if (m_gridSize == 20) m_gridSize = 40;
        else if (m_gridSize == 40) m_gridSize = 10;
        else if (m_gridSize == 10) m_gridSize = 1;
        else m_gridSize = 20;
    }
    if (!ctrl && WinPlatform::WasKeyPressed('1')) { m_activeTab = 0; m_activeItem = 0; m_painting = false; }
    if (!ctrl && WinPlatform::WasKeyPressed('2')) { m_activeTab = 1; m_activeItem = 0; m_painting = false; }
    if (!ctrl && WinPlatform::WasKeyPressed('3')) { m_activeTab = 2; m_activeItem = 0; m_painting = false; }
    if (!ctrl && WinPlatform::WasKeyPressed('4')) { m_activeTab = 3; m_activeItem = 0; m_painting = false; }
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
            if (r.typeId == 183 || r.typeId == 206 || r.typeId == 651 || r.typeId == 739) {
                r.aimAngle += 45.0f * kDegToRad;
                while (r.aimAngle > 3.1415926f) r.aimAngle -= 6.2831853f;
                while (r.aimAngle < -3.1415926f) r.aimAngle += 6.2831853f;
            } else {
                r.rotated90 = r.rotated90 ? 0 : 1;
                float w = r.x2 - r.x1, h = r.y2 - r.y1;
                float cx = (r.x1 + r.x2) * 0.5f, cy = (r.y1 + r.y2) * 0.5f;
                r.x1 = cx - h * 0.5f; r.x2 = cx + h * 0.5f;
                r.y1 = cy - w * 0.5f; r.y2 = cy + w * 0.5f;
            }
            RebuildPreview(atlases);
        }
    }

    // Camera panning (WASD / Arrows / Middle mouse drag)
    const float panSpd = (WinPlatform::IsKeyDown(VK_SHIFT) ? 620.0f : 340.0f) * dt;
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
            m_camX -= (mx - m_panLastScreenX) / kEditorZoom;
            m_camY -= (my - m_panLastScreenY) / kEditorZoom;
            m_panLastScreenX = mx;
            m_panLastScreenY = my;
        }
    } else {
        m_panning = false;
    }

    // 1. Top Toolbar Hit-Tests (y = 0..24) - shared kTopBtnW[11] & kTopBtnGap (right edge 477 <= 480)
    if ((lClick || rClick) && my <= 24.0f) {
        float bx = 4.0f;
        int hitIdx = -1;
        for (int i = 0; i < 11; ++i) {
            if (HitRect(mx, my, bx, 2.0f, kTopBtnW[i], 20.0f)) {
                hitIdx = i;
                break;
            }
            bx += kTopBtnW[i] + kTopBtnGap;
        }
        if (rClick) {
            if (hitIdx == 3) {
                m_confirmClear = false; m_confirmClearTimer = 0.0f;
                if (m_gridSize == 20) m_gridSize = 1;
                else if (m_gridSize == 1) m_gridSize = 10;
                else if (m_gridSize == 10) m_gridSize = 40;
                else m_gridSize = 20;
                return;
            }
            if (hitIdx == 4) {
                m_confirmClear = false; m_confirmClearTimer = 0.0f;
                PushUndo();
                SelectTheme(m_themeIndex + 1, atlases);
                return;
            }
            if (hitIdx == 6) {
                SetTemplateOpen(true);
                return;
            }
            return;
        }
        if (hitIdx == 0) { m_confirmClear = false; m_confirmClearTimer = 0.0f; outBackToMenu = true; return; }
        if (hitIdx == 1) { m_confirmClear = false; m_confirmClearTimer = 0.0f; outPlaytest = true; return; }
        if (hitIdx == 2) { m_confirmClear = false; m_confirmClearTimer = 0.0f; m_toolMode = 1 - m_toolMode; return; }
        if (hitIdx == 3) {
            m_confirmClear = false; m_confirmClearTimer = 0.0f;
            if (m_gridSize == 20) m_gridSize = 40;
            else if (m_gridSize == 40) m_gridSize = 10;
            else if (m_gridSize == 10) m_gridSize = 1;
            else m_gridSize = 20;
            return;
        }
        if (hitIdx == 4) { m_confirmClear = false; m_confirmClearTimer = 0.0f; SetBgPickerOpen(true); return; }
        if (hitIdx == 5) {
            LevelFileData prev = m_data;
            bool hadContent = !prev.rects.empty();
            InitStarterLevel(atlases);
            if (hadContent) m_undoStack.push_back(std::move(prev));
            return;
        }
        if (hitIdx == 6) {
            m_confirmClear = false; m_confirmClearTimer = 0.0f;
            SetTemplateOpen(true);
            return;
        }
        if (hitIdx == 7) {
            m_confirmClear = false; m_confirmClearTimer = 0.0f;
            SaveCurrentToLibrary();
            return;
        }
        if (hitIdx == 8) {
            m_confirmClear = false; m_confirmClearTimer = 0.0f;
            SetLibraryOpen(true);
            return;
        }
        if (hitIdx == 9) {
            m_confirmClear = false; m_confirmClearTimer = 0.0f;
            std::string inPath;
            if (WinPlatform::OpenFileDialog("Import Level to Library",
                                            "Mini Dash Level (*.mdlvl;*.txt)\0*.mdlvl;*.txt\0All Files (*.*)\0*.*\0",
                                            inPath)) {
                ImportExternalFile(inPath, atlases);
            }
            return;
        }
        if (hitIdx == 10) {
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
        m_confirmClear = false;
        m_confirmClearTimer = 0.0f;
        return;
    }

    // 2. Bottom Palette Hit-Tests (y >= 266)
    int itemCount = 0;
    GetTabItems(m_activeTab, itemCount);
    if (std::fabs(wheel) > 0.1f && my >= 266.0f) {
        m_activeItem = (m_activeItem + (wheel < 0 ? 1 : -1) + itemCount) % itemCount;
        m_painting = false;
    } else if (std::fabs(wheel) > 0.1f && my > 24.0f && my < 266.0f) {
        m_activeItem = (m_activeItem + (wheel < 0 ? 1 : -1) + itemCount) % itemCount;
        m_painting = false;
    }
    if (lClick && my >= 266.0f) {
        if (my <= 284.0f) {
            for (int t = 0; t < 4; ++t) {
                if (HitRect(mx, my, 4.0f + t * 62.0f, 267.0f, 59.0f, 16.0f)) {
                    m_activeTab = t;
                    m_activeItem = 0;
                    m_painting = false;
                    return;
                }
            }
        } else {
            float cellW = std::min(40.0f, (baseW - 8.0f) / (float)std::max(1, itemCount));
            for (int i = 0; i < itemCount; ++i) {
                if (HitRect(mx, my, 4.0f + i * cellW, 285.0f, cellW - 2.0f, 32.0f)) {
                    m_activeItem = i;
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
        else if (HitRect(mx, my, inspX + 8.0f, 124.0f, inspW - 16.0f, 20.0f)) ClearSelection();
        return;
    }
    if (lClick && singleSel && inInspector) {
        auto& r = m_data.rects[(size_t)m_selectedIndices[0]];
        auto rowHit = [&](int row, float xOff, float w) {
            return HitRect(mx, my, inspX + xOff, 46.0f + row * 20.0f, w, 17.0f);
        };
        auto applyEdit = [&](auto fn) {
            PushUndo();
            fn();
            RebuildPreview(atlases);
        };
        if (rowHit(0, 6.0f, 74.0f))  applyEdit([&]() { r.flipX = r.flipX ? 0 : 1; });
        else if (rowHit(0, 84.0f, 74.0f)) applyEdit([&]() {
            r.rotated90 = r.rotated90 ? 0 : 1;
            float w = r.x2 - r.x1, h = r.y2 - r.y1;
            float cx = (r.x1 + r.x2) * 0.5f, cy = (r.y1 + r.y2) * 0.5f;
            r.x1 = cx - h * 0.5f; r.x2 = cx + h * 0.5f;
            r.y1 = cy - w * 0.5f; r.y2 = cy + w * 0.5f;
        });
        else if (rowHit(1, 111.0f, 22.0f)) applyEdit([&]() {
            r.aimAngle -= 45.0f * kDegToRad;
            while (r.aimAngle > 3.1415926f) r.aimAngle -= 6.2831853f;
            while (r.aimAngle < -3.1415926f) r.aimAngle += 6.2831853f;
        });
        else if (rowHit(1, 137.0f, 22.0f)) applyEdit([&]() {
            r.aimAngle += 45.0f * kDegToRad;
            while (r.aimAngle > 3.1415926f) r.aimAngle -= 6.2831853f;
            while (r.aimAngle < -3.1415926f) r.aimAngle += 6.2831853f;
        });
        else if (rowHit(2, 111.0f, 22.0f)) applyEdit([&]() { r.moveVelX -= 40.0f; });
        else if (rowHit(2, 137.0f, 22.0f)) applyEdit([&]() { r.moveVelX += 40.0f; });
        else if (rowHit(3, 111.0f, 22.0f)) applyEdit([&]() { r.moveDurationX = std::max(0.0f, r.moveDurationX - 0.5f); });
        else if (rowHit(3, 137.0f, 22.0f)) applyEdit([&]() { r.moveDurationX += 0.5f; });
        else if (rowHit(4, 111.0f, 22.0f)) applyEdit([&]() { r.moveVelY -= 40.0f; });
        else if (rowHit(4, 137.0f, 22.0f)) applyEdit([&]() { r.moveVelY += 40.0f; });
        else if (rowHit(5, 111.0f, 22.0f)) applyEdit([&]() { r.moveDurationY = std::max(0.0f, r.moveDurationY - 0.5f); });
        else if (rowHit(5, 137.0f, 22.0f)) applyEdit([&]() { r.moveDurationY += 0.5f; });
        else if (rowHit(6, 111.0f, 22.0f)) applyEdit([&]() { r.movePauseX = r.movePauseY = std::max(0.0f, r.movePauseX - 0.25f); });
        else if (rowHit(6, 137.0f, 22.0f)) applyEdit([&]() { r.movePauseX = r.movePauseY = r.movePauseX + 0.25f; });
        else if (rowHit(7, 111.0f, 22.0f)) applyEdit([&]() { r.orbitRadius = std::max(0.0f, r.orbitRadius - 20.0f); });
        else if (rowHit(7, 137.0f, 22.0f)) applyEdit([&]() { r.orbitRadius += 20.0f; if (r.orbitSpeed < 0.1f) r.orbitSpeed = 1.0f; });
        else if (rowHit(8, 111.0f, 22.0f)) applyEdit([&]() { r.orbitSpeed = std::max(0.0f, r.orbitSpeed - 0.5f); });
        else if (rowHit(8, 137.0f, 22.0f)) applyEdit([&]() { r.orbitSpeed += 0.5f; });
        else if (rowHit(9, 5.0f, 50.0f))  applyEdit([&]() { r.orbitPendulumMode = r.orbitPendulumMode ? 0 : 1; if (r.orbitAmp < 0.1f) r.orbitAmp = 1.0f; });
        else if (rowHit(9, 111.0f, 22.0f)) applyEdit([&]() { r.param1 -= 20.0f; });
        else if (rowHit(9, 137.0f, 22.0f)) applyEdit([&]() { r.param1 += 20.0f; });
        else if (rowHit(10, 6.0f, 74.0f)) CloneSelected(atlases);
        else if (rowHit(10, 84.0f, 74.0f)) DeleteSelected(atlases);
        return;
    }

    // 4. Canvas Interaction (World space)
    float camLeft = m_camX - viewW * 0.5f;
    float camTop  = m_camY - viewH * 0.5f;
    float wx = camLeft + mx / kEditorZoom;
    float wy = camTop  + my / kEditorZoom;
    const bool onCanvas = (my > 24.0f && my < 266.0f && !inInspector);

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
            m_data.rects.erase(m_data.rects.begin() + hit);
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
        const bool useSelectTool = (m_toolMode == 1) || shift;
        if (useSelectTool) {
            int hit = PickRectAtWorld(wx, wy);
            if (hit >= 0) {
                if (shift) {
                    ToggleSelection(hit);
                } else if (!IsSelected(hit)) {
                    SelectSingle(hit);
                }
                if (IsSelected(hit) && !m_selectedIndices.empty()) {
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
                m_boxSelectAdditive = shift;
                m_boxStartWX = m_boxEndWX = wx;
                m_boxStartWY = m_boxEndWY = wy;
            }
        } else {
            int count = 0;
            const EditorPaletteItem* items = GetTabItems(m_activeTab, count);
            if (m_activeItem >= 0 && m_activeItem < count) {
                const auto& it = items[m_activeItem];
                if (it.isSpawn || it.isPortalPair) {
                    PlaceItemAt(wx, wy, atlases);
                } else {
                    float px = SnapCoord(wx - it.w * 0.5f);
                    float py = SnapCoord(wy - it.h * 0.5f);
                    PushUndo();
                    int layer = (it.typeId == 57 || it.typeId == 58 || it.typeId == 99 || it.typeId == 204) ? 2 : (it.passable ? 1 : 0);
                    RawGameRectData r = MakeRawRect(NextUid(), it.typeId, px, py, it.w, it.h, it.passable, layer, it.animSpeed, it.param1, it.param2);
                    m_data.rects.push_back(r);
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
        const EditorPaletteItem* items = GetTabItems(m_activeTab, count);
        if (m_activeItem >= 0 && m_activeItem < count) {
            const auto& it = items[m_activeItem];
            float stepX = std::max(10.0f, it.w);
            float stepY = std::max(10.0f, it.h);
            float gx = m_paintOriginX + std::round((wx - it.w * 0.5f - m_paintOriginX) / stepX) * stepX;
            float gy = m_paintOriginY + std::round((wy - it.h * 0.5f - m_paintOriginY) / stepY) * stepY;
            bool exists = false;
            for (const auto& er : m_data.rects) {
                if (er.typeId == it.typeId && std::fabs(er.x1 - gx) < 2.0f && std::fabs(er.y1 - gy) < 2.0f) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                int layer = (it.typeId == 57 || it.typeId == 58 || it.typeId == 99 || it.typeId == 204) ? 2 : (it.passable ? 1 : 0);
                RawGameRectData r = MakeRawRect(NextUid(), it.typeId, gx, gy, it.w, it.h, it.passable, layer, it.animSpeed, it.param1, it.param2);
                m_data.rects.push_back(r);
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
    const float viewW = baseW / kEditorZoom;
    const float viewH = baseH / kEditorZoom;
    const float camLeft = m_camX - viewW * 0.5f;
    const float camTop  = m_camY - viewH * 0.5f;

    // 1. Background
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

    // 2. World space canvas (exact 0.7x gameplay zoom)
    WinPlatform::SetOrthoProjection(viewW, viewH);

    // Subtle snap grid overlay
    if (m_gridSize >= 10) {
        float gStep = (float)m_gridSize;
        float gx0 = std::floor(camLeft / gStep) * gStep;
        float gy0 = std::floor(camTop / gStep) * gStep;
        Color4 gCol{ 1.0f, 1.0f, 1.0f, 0.10f };
        for (float gx = gx0; gx < camLeft + viewW + gStep; gx += gStep) {
            WinPlatform::DrawQuad(gx - camLeft, 0.0f, 0.8f, viewH, gCol);
        }
        for (float gy = gy0; gy < camTop + viewH + gStep; gy += gStep) {
            WinPlatform::DrawQuad(0.0f, gy - camTop, viewW, 0.8f, gCol);
        }
    }

    // Draw all rects using real GameRect sprites
    for (size_t i = 0; i < m_previewRects.size(); ++i) {
        m_previewRects[i].Draw(atlases, camLeft, camTop, m_animTime, false, 1.0f);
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
            DrawLineSeg(cx, cy, ex, ey, 2.0f, {0.30f, 0.96f, 1.0f, 0.82f});
            WinPlatform::DrawQuad(ex - 4.0f, ey - 4.0f, 8.0f, 8.0f, {1.0f, 0.92f, 0.28f, 0.92f});
        }
        if (raw.orbitSpeed > 0.001f && raw.orbitRadius > 0.5f) {
            int segs = 20;
            for (int s = 0; s < segs; ++s) {
                float a0 = (float)s / (float)segs * 6.2831853f;
                float a1 = (float)(s + 1) / (float)segs * 6.2831853f;
                DrawLineSeg(cx + std::sin(a0) * raw.orbitRadius, cy + std::cos(a0) * raw.orbitRadius,
                            cx + std::sin(a1) * raw.orbitRadius, cy + std::cos(a1) * raw.orbitRadius,
                            1.5f, {1.0f, 0.65f, 0.20f, 0.65f});
            }
        }
        if (IsSelected(rawIdx)) {
            DrawRectOutline(m_previewRects[i].x1 - camLeft - 2.0f, m_previewRects[i].y1 - camTop - 2.0f,
                            m_previewRects[i].Width() + 4.0f, m_previewRects[i].Height() + 4.0f,
                            2.2f, {1.0f, 0.90f, 0.22f, 1.0f});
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
    if (!m_libraryOpen && !m_templateOpen && !m_bgPickerOpen && !inInspectorDraw && m_erasing && my > 24.0f && my < 266.0f) {
        float ex = mx / kEditorZoom - 10.0f;
        float ey = my / kEditorZoom - 10.0f;
        WinPlatform::DrawQuad(ex, ey, 20.0f, 20.0f, {0.95f, 0.22f, 0.22f, 0.28f});
        DrawRectOutline(ex, ey, 20.0f, 20.0f, 1.8f, {1.0f, 0.35f, 0.35f, 0.95f});
    } else if (!m_libraryOpen && !m_templateOpen && !m_bgPickerOpen && !inInspectorDraw && m_toolMode == 0 && !m_boxSelecting && my > 24.0f && my < 266.0f) {
        int itemCount = 0;
        const EditorPaletteItem* items = GetTabItems(m_activeTab, itemCount);
        if (m_activeItem >= 0 && m_activeItem < itemCount) {
            const auto& it = items[m_activeItem];
            if (it.isSpawn) {
                float wx = SnapCoord(camLeft + mx / kEditorZoom) - camLeft;
                float wy = SnapCoord(camTop + my / kEditorZoom) - camTop;
                atlases.DrawSpriteCentered("hero_breath_01", wx + 7.0f, wy + 12.0f, 0.48f, 0.48f, 0.0f, {0.55f, 1.0f, 0.72f, 0.56f});
                DrawRectOutline(wx - 1.0f, wy - 1.0f, 15.0f, 25.0f, 1.2f, {0.35f, 1.0f, 0.56f, 0.85f});
            } else {
                float wx = SnapCoord(camLeft + mx / kEditorZoom - it.w * 0.5f) - camLeft;
                float wy = SnapCoord(camTop + my / kEditorZoom - it.h * 0.5f) - camTop;
                if (it.previewSprite) {
                    atlases.DrawSpriteCentered(it.previewSprite, wx + it.w * 0.5f, wy + it.h * 0.5f, 0.48f, 0.48f, 0.0f, {1, 1, 1, 0.52f});
                }
                DrawRectOutline(wx, wy, it.w, it.h, 1.2f, {0.42f, 0.96f, 1.0f, 0.78f});
            }
        }
    }

    // 3. UI Overlay (baseW x baseH)
    WinPlatform::SetOrthoProjection(baseW, baseH);
    const float pulse = 0.5f + 0.5f * std::sin(m_animTime * 5.2f);

    // Top Toolbar (11 buttons sharing exact kTopBtnW[11] & kTopBtnGap = 477px <= 480px)
    WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 24.0f,
                                  {0.03f, 0.06f, 0.13f, 0.96f}, {0.06f, 0.10f, 0.20f, 0.92f});
    DrawEdSplitHairline(0.0f, 23.0f, baseW, 1.5f,
                        {0.20f, 0.68f, 0.92f, 0.24f}, {1.0f, 0.88f, 0.34f, 0.86f});
    WinPlatform::DrawGradientQuad(0.0f, 24.5f, baseW, 4.0f,
                                  {0.0f, 0.0f, 0.0f, 0.28f}, {0.0f, 0.0f, 0.0f, 0.0f});
    float bx = 4.0f;
    int btnIdx = 0;
    auto drawBtn = [&](const char* lbl,
                       const Color4& topBg, const Color4& botBg,
                       const Color4& borderCol, const Color4& fg = {1, 1, 1, 1},
                       bool glow = false) {
        float w = kTopBtnW[btnIdx++];
        DrawEdButton(bx, 2.0f, w, 19.5f, topBg, botBg, borderCol, glow, 1.2f);
        DrawEdCenteredInBox(font, bx, 2.0f, w, 19.5f, lbl, 0.225f, fg, 3.0f, 2.0f);
        bx += w + kTopBtnGap;
    };
    char gridBuf[32], themeBuf[32], lvlsBuf[32];
    std::snprintf(gridBuf, sizeof(gridBuf), m_gridSize > 1 ? Loc::L("GRID:%d", "网格:%d") : Loc::L("GRID:OFF", "网格:关"), m_gridSize);
    std::snprintf(themeBuf, sizeof(themeBuf), Loc::L("BG:%s", "背景:%s"), GetThemeDisplayLabel(m_themeIndex));
    std::snprintf(lvlsBuf, sizeof(lvlsBuf), Loc::L("LIB(%d)", "关卡库(%d)"), (int)m_library.size());

    drawBtn(Loc::L("<MENU", "<返回"),
            {0.24f, 0.34f, 0.54f, 0.96f}, {0.13f, 0.19f, 0.34f, 0.96f},
            {0.44f, 0.64f, 0.88f, 0.92f});
    drawBtn(Loc::L("PLAY", "试玩"),
            {0.18f, 0.72f, 0.36f, 0.98f}, {0.09f, 0.44f, 0.20f, 0.98f},
            {0.46f, 0.98f, 0.58f, 0.98f}, {1.0f, 0.98f, 0.58f, 1.0f}, true);
    drawBtn(m_toolMode == 0 ? Loc::L("PLACE", "放置") : Loc::L("MOVE", "移动"),
            m_toolMode == 0 ? Color4{0.22f, 0.54f, 0.82f, 0.98f} : Color4{0.82f, 0.50f, 0.16f, 0.98f},
            m_toolMode == 0 ? Color4{0.11f, 0.30f, 0.54f, 0.98f} : Color4{0.50f, 0.26f, 0.06f, 0.98f},
            m_toolMode == 0 ? Color4{0.46f, 0.84f, 1.0f, 0.96f}  : Color4{1.0f, 0.78f, 0.30f, 0.98f},
            {1, 1, 1, 1}, m_toolMode != 0);
    drawBtn(gridBuf,
            {0.20f, 0.28f, 0.44f, 0.96f}, {0.11f, 0.16f, 0.28f, 0.96f},
            m_gridSize > 1 ? Color4{0.38f, 0.76f, 0.96f, 0.90f} : Color4{0.34f, 0.44f, 0.58f, 0.82f});
    drawBtn(themeBuf,
            {0.44f, 0.30f, 0.68f, 0.96f}, {0.26f, 0.16f, 0.44f, 0.96f},
            {0.70f, 0.52f, 0.98f, 0.92f});
    drawBtn(Loc::L("NEW", "新建"),
            {0.24f, 0.30f, 0.44f, 0.96f}, {0.13f, 0.17f, 0.27f, 0.96f},
            {0.42f, 0.54f, 0.74f, 0.86f});
    drawBtn(Loc::L("TEMPLATE", "关卡模板"),
            {0.48f, 0.46f, 0.18f, 0.96f}, {0.28f, 0.26f, 0.08f, 0.96f},
            {0.88f, 0.86f, 0.36f, 0.94f}, {1.0f, 0.98f, 0.70f, 1.0f});
    drawBtn(m_dirty ? Loc::L("*SAVE", "*保存") : Loc::L("SAVE", "保存"),
            m_dirty ? Color4{0.84f, 0.56f, 0.12f, 0.98f} : Color4{0.16f, 0.58f, 0.52f, 0.96f},
            m_dirty ? Color4{0.52f, 0.30f, 0.04f, 0.98f} : Color4{0.08f, 0.34f, 0.30f, 0.96f},
            m_dirty ? Color4{1.0f, 0.86f + 0.10f * pulse, 0.28f, 1.0f} : Color4{0.38f, 0.88f, 0.80f, 0.92f},
            m_dirty ? Color4{1.0f, 0.98f, 0.54f, 1.0f} : Color4{1.0f, 1.0f, 1.0f, 1.0f},
            m_dirty);
    drawBtn(lvlsBuf,
            {0.24f, 0.44f, 0.78f, 0.98f}, {0.13f, 0.24f, 0.52f, 0.98f},
            {0.46f, 0.82f, 1.0f, 0.96f}, {0.78f, 0.96f, 1.0f, 1.0f});
    drawBtn(Loc::L("IMPORT", "导入"),
            {0.20f, 0.48f, 0.64f, 0.96f}, {0.10f, 0.28f, 0.42f, 0.96f},
            {0.42f, 0.78f, 0.92f, 0.90f});
    drawBtn(m_confirmClear ? Loc::L("SURE?", "确认?") : Loc::L("CLEAR", "清空"),
            m_confirmClear ? Color4{0.96f, 0.24f, 0.22f, 0.99f} : Color4{0.68f, 0.20f, 0.22f, 0.96f},
            m_confirmClear ? Color4{0.62f, 0.10f, 0.10f, 0.99f} : Color4{0.40f, 0.10f, 0.12f, 0.96f},
            m_confirmClear ? Color4{1.0f, 0.68f + 0.24f * pulse, 0.28f, 1.0f} : Color4{0.94f, 0.42f, 0.46f, 0.92f},
            {1, 1, 1, 1}, m_confirmClear);

    // Right-side Inspector (single object) or BATCH (N) panel (multi-select)
    if (m_selectedIndices.size() > 1) {
        const float inspW = kInspW;
        const float inspX = baseW - inspW - 4.0f;
        DrawEdPanel(inspX, 28.0f, inspW, kBatchInspH,
                    {0.07f, 0.12f, 0.22f, 0.95f}, {0.04f, 0.06f, 0.12f, 0.96f},
                    {0.36f, 0.88f, 1.0f, 0.95f}, 3.0f, false);
        WinPlatform::DrawGradientQuad(inspX, 28.0f, inspW, 19.0f,
                                      {0.11f, 0.24f, 0.40f, 0.96f}, {0.07f, 0.14f, 0.26f, 0.96f});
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
        DrawEdRecessedBox(inspX + 6.0f, 148.0f, inspW - 12.0f, 15.0f,
                          {0.03f, 0.06f, 0.12f, 0.92f}, {0.26f, 0.44f, 0.66f, 0.70f});
        DrawEdCenteredInBox(font, inspX + 6.0f, 148.0f, inspW - 12.0f, 15.0f,
                            Loc::L("DRAG ANY TO MOVE ALL", "拖动任意选中物体整体移动"), 0.195f, {0.72f, 0.88f, 1.0f, 1.0f}, 4.0f, 1.5f);
    } else if (m_selectedIndices.size() == 1) {
        const auto& r = m_data.rects[(size_t)m_selectedIndices[0]];
        const float inspW = kInspW;
        const float inspX = baseW - inspW - 4.0f;
        DrawEdPanel(inspX, 28.0f, inspW, kInspH,
                    {0.07f, 0.11f, 0.21f, 0.95f}, {0.04f, 0.06f, 0.12f, 0.96f},
                    {1.0f, 0.86f, 0.26f, 0.95f}, 3.0f, false);
        WinPlatform::DrawGradientQuad(inspX, 28.0f, inspW, 16.0f,
                                      {0.20f, 0.16f, 0.08f, 0.94f}, {0.10f, 0.12f, 0.22f, 0.94f});
        WinPlatform::DrawQuad(inspX, 43.5f, inspW, 1.0f, {1.0f, 0.86f, 0.26f, 0.86f});
        char hdr[64];
        std::string objName = GetObjectDisplayName(r.typeId);
        std::snprintf(hdr, sizeof(hdr), Loc::L("PROP: %s (#%d)", "属性: %s (#%d)"), objName.c_str(), r.typeId);
        DrawEdLeftInBox(font, inspX, 28.0f, inspW, 16.0f, hdr, 0.23f, {1.0f, 0.93f, 0.38f, 1.0f}, 7.0f, 4.0f, 1.5f);

        auto drawPM = [&](int row, const char* lbl, bool active) {
            float ry = 46.0f + row * 20.0f;
            Color4 slotBg = (row % 2 == 0) ? Color4{0.04f, 0.07f, 0.14f, 0.94f}
                                           : Color4{0.06f, 0.10f, 0.18f, 0.94f};
            Color4 slotBorder = active ? Color4{0.92f, 0.78f, 0.30f, 0.72f}
                                       : Color4{0.22f, 0.34f, 0.52f, 0.68f};
            DrawEdRecessedBox(inspX + 5.0f, ry, 102.0f, 17.0f, slotBg, slotBorder);
            DrawEdLeftInBox(font, inspX + 5.0f, ry, 102.0f, 17.0f, lbl, 0.22f,
                            active ? Color4{1.0f, 0.95f, 0.62f, 1.0f} : Color4{0.84f, 0.92f, 1.0f, 1.0f}, 5.0f, 3.0f, 1.5f);
            DrawEdButton(inspX + 111.0f, ry, 22.0f, 17.0f,
                         {0.24f, 0.34f, 0.54f, 0.98f}, {0.13f, 0.20f, 0.34f, 0.98f},
                         {0.44f, 0.66f, 0.92f, 0.90f}, false, 1.0f);
            DrawEdButton(inspX + 137.0f, ry, 22.0f, 17.0f,
                         {0.24f, 0.34f, 0.54f, 0.98f}, {0.13f, 0.20f, 0.34f, 0.98f},
                         {0.44f, 0.66f, 0.92f, 0.90f}, false, 1.0f);
            DrawEdCenteredInBox(font, inspX + 111.0f, ry, 22.0f, 17.0f, "-", 0.28f, {1, 1, 1, 1}, 2.0f, 1.0f);
            DrawEdCenteredInBox(font, inspX + 137.0f, ry, 22.0f, 17.0f, "+", 0.28f, {1, 1, 1, 1}, 2.0f, 1.0f);
        };
        DrawEdButton(inspX + 6.0f, 46.0f, 74.0f, 17.0f,
                     r.flipX ? Color4{0.18f, 0.60f, 0.52f, 0.98f} : Color4{0.22f, 0.32f, 0.48f, 0.96f},
                     r.flipX ? Color4{0.09f, 0.36f, 0.32f, 0.98f} : Color4{0.12f, 0.19f, 0.31f, 0.96f},
                     r.flipX ? Color4{0.44f, 0.96f, 0.84f, 0.96f} : Color4{0.42f, 0.58f, 0.78f, 0.86f},
                     r.flipX != 0, 1.0f);
        DrawEdCenteredInBox(font, inspX + 6.0f, 46.0f, 74.0f, 17.0f, r.flipX ? Loc::L("FLIP X:ON", "水平翻转:开") : Loc::L("FLIP X:OFF", "水平翻转:关"), 0.21f, {1, 1, 1, 1}, 3.0f, 1.5f);

        DrawEdButton(inspX + 84.0f, 46.0f, 74.0f, 17.0f,
                     r.rotated90 ? Color4{0.28f, 0.52f, 0.84f, 0.98f} : Color4{0.22f, 0.32f, 0.48f, 0.96f},
                     r.rotated90 ? Color4{0.14f, 0.28f, 0.54f, 0.98f} : Color4{0.12f, 0.19f, 0.31f, 0.96f},
                     r.rotated90 ? Color4{1.0f, 0.84f, 0.30f, 0.96f}  : Color4{0.42f, 0.58f, 0.78f, 0.86f},
                     r.rotated90 != 0, 1.0f);
        DrawEdCenteredInBox(font, inspX + 84.0f, 46.0f, 74.0f, 17.0f, r.rotated90 ? Loc::L("ROT 90:ON", "旋转90°:开") : Loc::L("ROT 90:OFF", "旋转90°:关"), 0.21f, {1, 1, 1, 1}, 3.0f, 1.5f);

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
        drawPM(1, b1, std::fabs(r.aimAngle) > 0.001f);
        drawPM(2, b2, std::fabs(r.moveVelX) > 0.001f);
        drawPM(3, b3, std::fabs(r.moveDurationX) > 0.001f);
        drawPM(4, b4, std::fabs(r.moveVelY) > 0.001f);
        drawPM(5, b5, std::fabs(r.moveDurationY) > 0.001f);
        drawPM(6, b6, std::fabs(r.movePauseX) > 0.001f);
        drawPM(7, b7, std::fabs(r.orbitRadius) > 0.001f);
        drawPM(8, b8, std::fabs(r.orbitSpeed) > 0.001f);

        float r9y = 46.0f + 9 * 20.0f;
        bool pendOn = (r.orbitPendulumMode != 0);
        DrawEdButton(inspX + 5.0f, r9y, 50.0f, 17.0f,
                     pendOn ? Color4{0.80f, 0.48f, 0.14f, 0.98f} : Color4{0.20f, 0.28f, 0.42f, 0.96f},
                     pendOn ? Color4{0.48f, 0.24f, 0.05f, 0.98f} : Color4{0.11f, 0.16f, 0.26f, 0.96f},
                     pendOn ? Color4{1.0f, 0.80f, 0.30f, 0.96f}  : Color4{0.38f, 0.52f, 0.70f, 0.85f},
                     pendOn, 1.0f);
        DrawEdCenteredInBox(font, inspX + 5.0f, r9y, 50.0f, 17.0f, pendOn ? Loc::L("SWING:ON", "摆动:开") : Loc::L("SWING:OFF", "摆动:关"), 0.205f, {1, 1, 1, 1}, 2.0f, 1.5f);
        bool p1Nz = (std::fabs(r.param1) > 0.001f);
        DrawEdRecessedBox(inspX + 58.0f, r9y, 49.0f, 17.0f,
                          {0.04f, 0.07f, 0.14f, 0.94f},
                          p1Nz ? Color4{0.92f, 0.78f, 0.30f, 0.72f} : Color4{0.22f, 0.34f, 0.52f, 0.68f});
        DrawEdCenteredInBox(font, inspX + 58.0f, r9y, 49.0f, 17.0f, b9, 0.205f,
                            p1Nz ? Color4{1.0f, 0.95f, 0.62f, 1.0f} : Color4{0.84f, 0.92f, 1.0f, 1.0f}, 2.0f, 1.5f);
        DrawEdButton(inspX + 111.0f, r9y, 22.0f, 17.0f,
                     {0.24f, 0.34f, 0.54f, 0.98f}, {0.13f, 0.20f, 0.34f, 0.98f},
                     {0.44f, 0.66f, 0.92f, 0.90f}, false, 1.0f);
        DrawEdButton(inspX + 137.0f, r9y, 22.0f, 17.0f,
                     {0.24f, 0.34f, 0.54f, 0.98f}, {0.13f, 0.20f, 0.34f, 0.98f},
                     {0.44f, 0.66f, 0.92f, 0.90f}, false, 1.0f);
        DrawEdCenteredInBox(font, inspX + 111.0f, r9y, 22.0f, 17.0f, "-", 0.28f, {1, 1, 1, 1}, 2.0f, 1.0f);
        DrawEdCenteredInBox(font, inspX + 137.0f, r9y, 22.0f, 17.0f, "+", 0.28f, {1, 1, 1, 1}, 2.0f, 1.0f);

        float r10y = 46.0f + 10 * 20.0f;
        DrawEdButton(inspX + 6.0f, r10y, 74.0f, 17.0f,
                     {0.20f, 0.62f, 0.36f, 0.98f}, {0.10f, 0.36f, 0.18f, 0.98f},
                     {0.46f, 0.94f, 0.58f, 0.94f}, false, 1.0f);
        DrawEdCenteredInBox(font, inspX + 6.0f, r10y, 74.0f, 17.0f, Loc::L("CLONE", "复制物体"), 0.225f, {1, 1, 1, 1}, 3.0f, 1.5f);
        DrawEdButton(inspX + 84.0f, r10y, 74.0f, 17.0f,
                     {0.76f, 0.22f, 0.22f, 0.98f}, {0.46f, 0.10f, 0.10f, 0.98f},
                     {0.98f, 0.44f, 0.44f, 0.94f}, false, 1.0f);
        DrawEdCenteredInBox(font, inspX + 84.0f, r10y, 74.0f, 17.0f, Loc::L("DELETE", "删除物体"), 0.225f, {1, 1, 1, 1}, 3.0f, 1.5f);
    }

    // Bottom Palette Bar
    WinPlatform::DrawGradientQuad(0.0f, 262.0f, baseW, 4.0f,
                                  {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.24f});
    WinPlatform::DrawGradientQuad(0.0f, 266.0f, baseW, 54.0f,
                                  {0.05f, 0.08f, 0.16f, 0.96f}, {0.02f, 0.04f, 0.10f, 0.98f});
    DrawEdSplitHairline(0.0f, 265.5f, baseW, 1.5f,
                        {0.20f, 0.68f, 0.92f, 0.24f}, {1.0f, 0.88f, 0.34f, 0.84f});

    for (int t = 0; t < 4; ++t) {
        bool act = (t == m_activeTab);
        float tx = 4.0f + t * 62.0f;
        DrawEdButton(tx, 267.0f, 59.0f, 16.0f,
                     act ? Color4{0.24f, 0.56f, 0.88f, 0.98f} : Color4{0.16f, 0.22f, 0.34f, 0.94f},
                     act ? Color4{0.12f, 0.32f, 0.58f, 0.98f} : Color4{0.09f, 0.13f, 0.22f, 0.94f},
                     act ? Color4{1.0f, 0.86f, 0.28f, 0.98f}  : Color4{0.34f, 0.46f, 0.64f, 0.80f},
                     act, 1.0f);
        DrawEdCenteredInBox(font, tx, 267.0f, 59.0f, 16.0f, GetTabLabel(t), 0.23f,
                            act ? Color4{1.0f, 0.96f, 0.46f, 1.0f} : Color4{0.84f, 0.90f, 1.0f, 1.0f}, 4.0f, 1.5f);
    }

    // Status or managed file info pill on right side of palette header
    const float pillX = 254.0f;
    const float pillW = std::max(40.0f, baseW - 258.0f);
    if (m_statusTimer > 0.0f && !m_statusMsg.empty()) {
        std::string dispSt = LocalizeStatusMsg(m_statusMsg);
        DrawEdRecessedBox(pillX, 267.0f, pillW, 16.0f,
                          {0.04f, 0.11f, 0.10f, 0.94f}, {0.36f, 0.88f, 0.54f, 0.82f});
        DrawEdLeftInBox(font, pillX, 267.0f, pillW, 16.0f, dispSt, 0.215f, {0.48f, 1.0f, 0.62f, 1.0f}, 6.0f, 4.0f, 1.5f);
    } else {
        DrawEdRecessedBox(pillX, 267.0f, pillW, 16.0f,
                          {0.03f, 0.06f, 0.13f, 0.94f},
                          m_dirty ? Color4{0.88f, 0.68f, 0.24f, 0.80f} : Color4{0.26f, 0.42f, 0.62f, 0.72f});
        char stBuf[80];
        std::string curName = GetCurrentLevelDisplayName();
        if (curName.size() > 11) curName = curName.substr(0, 10) + ".";
        std::snprintf(stBuf, sizeof(stBuf), Loc::L("[%s%s] %d OBJ  [T]TMPL  [L]LIB", "[%s%s] %d 物体  [T]模板  [L]关卡库"),
                      curName.c_str(), m_dirty ? "*" : "", (int)m_data.rects.size());
        DrawEdLeftInBox(font, pillX, 267.0f, pillW, 16.0f, stBuf, 0.215f,
                        m_dirty ? Color4{1.0f, 0.90f, 0.45f, 1.0f} : Color4{0.76f, 0.86f, 0.98f, 1.0f}, 6.0f, 4.0f, 1.5f);
    }

    int itemCount = 0;
    const EditorPaletteItem* items = GetTabItems(m_activeTab, itemCount);
    float cellW = std::min(40.0f, (baseW - 8.0f) / (float)std::max(1, itemCount));
    for (int i = 0; i < itemCount; ++i) {
        const auto& it = items[i];
        float ix = 4.0f + i * cellW;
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
                                  {1.0f, 0.86f + 0.10f * pulse, 0.24f, 0.82f});
        }
        DrawEdRecessedBox(ix + 3.0f, iy + 2.0f, std::max(4.0f, cardW - 6.0f), 17.0f,
                          sel ? Color4{0.08f, 0.15f, 0.29f, 0.82f} : Color4{0.05f, 0.08f, 0.14f, 0.84f},
                          sel ? Color4{0.44f, 0.74f, 1.0f, 0.52f}  : Color4{0.20f, 0.30f, 0.46f, 0.46f});
        if (it.previewSprite && atlases.FindSprite(it.previewSprite)) {
            const SpriteEntry* sp = atlases.FindSprite(it.previewSprite);
            float fit = std::min(22.0f / std::max(1, sp->w), 15.0f / std::max(1, sp->h));
            atlases.DrawSpriteCentered(it.previewSprite, ix + cardW * 0.5f, iy + 10.5f, fit, fit);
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
        DrawEdCenteredInBox(font, ix, iy + 19.5f, cardW, 11.0f, GetPaletteLabel(it.typeId, it.label), 0.195f,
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
