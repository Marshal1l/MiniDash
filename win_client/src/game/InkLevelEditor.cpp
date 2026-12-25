#include "game/InkLevelEditor.h"
#include "game/InkMechanismCatalog.h"
#include "game/InkStageBuilder.h"
#include "game/InkEdition.h"
#include "game/World.h"
#include "engine/Loc.h"
#include "engine/UiTheme.h"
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
    constexpr float kDefaultInkZoom = 0.62f;
    constexpr float kMinInkZoom = 0.26f;
    constexpr float kMaxInkZoom = 1.60f;
    constexpr size_t kMaxUndo = 64;
    constexpr int kTabCount = 5;
    constexpr int kPalettePerPage = 10;
    constexpr float kInspW = 164.0f;
    constexpr float kInspH = 237.0f;
    constexpr float kToolbarH = 22.0f;
    constexpr float kPaletteTopY = 263.0f;
    constexpr float kTopBtnW[11] = { 38.0f, 44.0f, 40.0f, 62.0f, 36.0f, 36.0f, 38.0f, 34.0f, 42.0f, 38.0f, 42.0f };
    float TopBtnGapAfter(int idx) { return (idx == 0 || idx == 6 || idx == 9) ? 4.0f : 2.0f; }

    // User-preferred bold deep-crimson / dark-red selection highlight
    constexpr Color4 kSelCrimson      { 0.78f, 0.08f, 0.12f, 0.98f };
    constexpr Color4 kSelCrimsonFill  { 0.78f, 0.08f, 0.12f, 0.18f };
    constexpr Color4 kSelCrimsonInner { 1.00f, 0.36f, 0.38f, 0.92f };

    // Dynamic palette mapped to Cyber-Ink's independent UI skin (UiTheme::GetPalette())
    #define kUiBorder    (UiTheme::GetPalette().border)
    #define kUiBgTop     (UiTheme::GetPalette().panelTop)
    #define kUiBgBot     (UiTheme::GetPalette().panelBot)
    #define kUiBtnTop    (UiTheme::GetPalette().btnTop)
    #define kUiBtnBot    (UiTheme::GetPalette().btnBot)
    #define kUiBtnActTop (UiTheme::GetPalette().primary)
    #define kUiBtnActBot (UiTheme::GetPalette().primaryBot)
    #define kInkDark     (UiTheme::GetPalette().text)
    #define kInkSub      (UiTheme::GetPalette().sub)
    #define kJade        (UiTheme::GetPalette().accent)
    #define kCinnabar    (UiTheme::GetPalette().primary)
    #define kBronze      (UiTheme::GetPalette().gold)

    struct InkMoodInfo {
        const char* shortEn;
        const char* shortZh;
        const char* nameEn;
        const char* nameZh;
        int defaultBg;
        Color4 accent;
    };

    constexpr InkMoodInfo kMoods[InkLevelEditor::kMoodCount] = {
        { "DAWN",    "晨雾", "Dawn",    "晨雾", 0,  { 0.24f, 0.96f, 0.84f, 1.0f } },
        { "DUSK",    "残阳", "Dusk",    "残阳", 1,  { 1.00f, 0.36f, 0.62f, 1.0f } },
        { "STORM",   "夜雨", "Storm",   "夜雨", 2,  { 0.14f, 0.94f, 1.00f, 1.0f } },
        { "BLOOD",   "血月", "Blood",   "血月", 3,  { 1.00f, 0.20f, 0.36f, 1.0f } },
        { "PALACE",  "云宫", "Palace",  "云宫", 7,  { 1.00f, 0.84f, 0.34f, 1.0f } },
        { "SAKURA",  "樱风", "Sakura",  "樱风", 8,  { 1.00f, 0.56f, 0.72f, 1.0f } },
        { "JADE",    "翡翠", "Jade",    "翡翠", 9,  { 0.24f, 1.00f, 0.74f, 1.0f } },
        { "AURORA",  "极光", "Aurora",  "极光", 10, { 0.48f, 0.96f, 1.00f, 1.0f } },
        { "GOLDEN",  "金殿", "Citadel", "金殿", 11, { 1.00f, 0.82f, 0.28f, 1.0f } },
        { "CRYSTAL", "紫晶", "Crystal", "紫晶", 12, { 0.90f, 0.48f, 1.00f, 1.0f } },
        { "BAMBOO",  "竹海", "Bamboo",  "竹海", 13, { 0.34f, 0.96f, 0.62f, 1.0f } },
        { "SHRINE",  "沉祠", "Shrine",  "沉祠", 14, { 0.16f, 0.92f, 0.96f, 1.0f } },
        { "FORGE",   "熔渊", "Forge",   "熔渊", 15, { 1.00f, 0.44f, 0.18f, 1.0f } },
        { "ASTRAL",  "星仪", "Astral",  "星仪", 16, { 0.72f, 0.62f, 1.00f, 1.0f } }
    };

    struct InkBgInfo {
        const char* nameEn;
        const char* nameZh;
        int recMood;
    };

    constexpr InkBgInfo kBgs[InkLevelEditor::kBgCount] = {
        { "Peaks",    "孤峰", 0 },
        { "Bamboo",   "竹林", 1 },
        { "Pagoda",   "雨塔", 2 },
        { "Blood",    "血月", 3 },
        { "Hub",      "枢纽", 2 },
        { "Facility", "设施", 2 },
        { "Rooftop",  "屋顶", 1 },
        { "Palace",   "云宫", 4 },
        { "Sakura",   "樱社", 5 },
        { "Jade",     "翡翠", 6 },
        { "Aurora",   "雪巅", 7 },
        { "Citadel",  "金殿", 8 },
        { "Crystal",  "紫晶", 9 },
        { "MistSea",  "竹海", 10 },
        { "Shrine",        "沉祠",       11 },
        { "Forge",         "熔渊",       12 },
        { "Astral",        "星仪",       13 },
        { "UKIYO-E COAST", "浮世绘海岸",  0 },
        { "SUMI-E PAGODA", "水墨云峰",   10 },
        { "CEL SANCTUARY", "九日圣殿",    8 }
    };

    const char* kTabEn[kTabCount] = { "TERRAIN", "PARKOUR", "HAZARDS", "GIZMOS", "FOES" };
    const char* kTabZh[kTabCount] = { "地形",    "跑酷",    "陷阱",    "机关",   "妖魔装饰" };

    const InkEditorPaletteItem kTab0[] = {
        { "SPAWN",     "出生点",   0,   20.0f,  28.0f, 1, 10, false, false, false, 0, true },
        { "CLIFF 40",  "墨岩40",   7,   40.0f,  40.0f, 0, 5 },
        { "CLIFF 100", "墨岩100",  7,   100.0f, 40.0f, 0, 5 },
        { "CLIFF 200", "墨岩200",  7,   200.0f, 40.0f, 0, 5 },
        { "WALL",      "岩壁",     7,   40.0f,  120.0f,0, 5 },
        { "PILLAR",    "瘦峰柱",   7,   20.0f,  160.0f,0, 5 },
        { "SCREEN",    "枯木屏风", 15,  24.0f,  88.0f, 0, 6 },
        { "SINK SLAB", "下沉石板", 68,  64.0f,  18.0f, 0, 6 },
        { "FROST",     "寒霜冰板", 679, 100.0f, 22.0f, 0, 6 },
        { "RAFT",      "悬空竹排", 412, 72.0f,  16.0f, 0, 6, false, false, false, 0, false, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 65.0f, 2.0f, 0.0f, 0.0f, 0.25f },
        { "CONV R",    "右传送带", 116, 120.0f, 22.0f, 0, 6, false, false, false, 0, false, 140.0f },
        { "CONV L",    "左传送带", 116, 120.0f, 22.0f, 0, 6, false, false, false, 0, false, -140.0f },
        { "WATER",     "墨池水潭", 22,  160.0f, 80.0f, 1, 4 }
    };

    const InkEditorPaletteItem kTab1[] = {
        { "POGO SAW",  "金属锯",   914, 36.0f,  36.0f, 1, 8, false, false, false, 0, false, 220.0f },
        { "ORBIT SAW", "公转锯",   914, 36.0f,  36.0f, 1, 8, false, false, false, 0, false, 220.0f, 0.0f, 0.0f, 60.0f, 34.0f },
        { "DRONE",     "重甲体",   915, 52.0f,  22.0f, 1, 8, false, false, false, 0, false, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 75.0f, 1.8f, 0.0f, 0.0f, 0.25f },
        { "NODE",      "脆裂点",   916, 26.0f,  26.0f, 1, 8, false, false, false, 0, false, 2.5f, 0.94f },
        { "CRYSTAL",   "回气晶",   923, 24.0f,  24.0f, 1, 8, false, false, false, 0, false, 2.2f },
        { "RHYTHM A",  "节拍青",   924, 56.0f,  22.0f, 0, 6, false, false, false, 0, false, 2.6f, 0.0f },
        { "RHYTHM B",  "节拍红",   924, 56.0f,  22.0f, 0, 6, false, false, false, 0, false, 2.6f, 1.0f },
        { "FLIP SLAB", "晶刺翻板", 927, 72.0f,  18.0f, 0, 6, false, false, false, 0, false, 0.0f, 0.58f },
        { "BUMPER",    "弹射核",   925, 34.0f,  34.0f, 1, 8, false, false, false, 0, false, 420.0f, 90.0f },
        { "CRUMBLE W", "剥落壁",   917, 22.0f,  110.0f,0, 6, false, false, false, 0, false, 0.55f, 3.0f },
        { "DOMINO",    "连锁板",   920, 40.0f,  16.0f, 0, 6, false, false, false, 0, false, 0.15f, 0.26f, 3.2f },
        { "UPDRAFT",   "上升风",   918, 64.0f,  190.0f,1, 4, false, false, false, 0, false, 1.0f, 0.0f },
        { "SPRING",    "弹风台",   903, 36.0f,  14.0f, 1, 7 },
        { "LANTERN",   "朱砂灯",   177, 30.0f,  44.0f, 1, 8 },
        { "BOOST RING","加速环",   948, 38.0f,  38.0f, 1, 8, false, false, false, 0, false, 0.0f, 460.0f }
    };

    const InkEditorPaletteItem kTab2[] = {
        { "SPIKE UP",  "地面刺",   115, 40.0f,  20.0f, 1, 7 },
        { "SPIKE DN",  "顶部刺",   115, 40.0f,  20.0f, 1, 7, false, true, false },
        { "SPIKE L",   "左壁刺",   115, 20.0f,  40.0f, 1, 7, false, false, true },
        { "SPIKE R",   "右壁刺",   115, 20.0f,  40.0f, 1, 7, true, false, true },
        { "RETRACT",   "伸缩刺",   922, 48.0f,  16.0f, 1, 7, false, false, false, 0, false, 2.2f },
        { "LOTUS SAW", "莲花锯",   26,  40.0f,  40.0f, 1, 8, false, false, false, 0, false, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 65.0f, 1.6f, 0.20f },
        { "LASER",     "脉冲激光", 907, 28.0f,  28.0f, 1, 8, false, false, false, 0, false, 90.0f, 2.6f },
        { "FLAME",     "喷火口",   913, 30.0f,  58.0f, 1, 7, false, false, false, 0, false, 2.4f },
        { "PENDULUM",  "墨刃摆",   182, 20.0f,  110.0f,1, 8, false, false, false, 1 },
        { "TURRET",    "导弹炮",   912, 32.0f,  32.0f, 1, 8, false, false, false, 0, false, 2.4f, 0.7f },
        { "PURGE W",   "光墙",     909, 36.0f,  320.0f,1, 9, false, false, false, 0, false, 76.0f, 6400.0f },
        { "TIDE UP",   "升墨潮",   947, 420.0f, 96.0f, 1, 9, false, false, false, 0, false, 0.0f, 52.0f, 4100.0f },
        { "TIDE R",    "横墨浪",   947, 160.0f, 360.0f,1, 9, false, false, false, 0, false, 1.0f, 152.0f, 7000.0f }
    };

    const InkEditorPaletteItem kTab3[] = {
        { "CHECKPT",   "检查点",   921, 26.0f,  44.0f, 1, 7 },
        { "EXIT GATE", "终点门",   58,  46.0f,  58.0f, 1, 7 },
        { "PEARL",     "朱砂珠",   57,  28.0f,  28.0f, 1, 8 },
        { "LEVER",     "挥斩拉杆", 919, 28.0f,  28.0f, 1, 7, false, false, false, 0, false, 0.0f },
        { "SWITCH",    "压力开关", 905, 30.0f,  12.0f, 0, 6 },
        { "GATE ON",   "闭闸门",   906, 20.0f,  100.0f,0, 6, false, false, false, 0, false, 1.0f },
        { "GATE OFF",  "开闸门",   906, 20.0f,  100.0f,1, 6, false, false, false, 0, false, -1.0f },
        { "PARRY TGT", "弹反靶",   926, 32.0f,  32.0f, 1, 8, false, false, false, 0, false, 0.0f },
        { "PORTAL 0",  "传送门0",  911, 44.0f,  44.0f, 1, 7, false, false, false, 0, false, 0.0f },
        { "PORTAL 1",  "传送门1",  911, 44.0f,  44.0f, 1, 7, false, false, false, 0, false, 1.0f },
        { "ELEVATOR",  "升降梯",   908, 120.0f, 18.0f, 0, 6, false, false, false, 0, false, 46.0f, 4600.0f },
        { "ST. LASER", "常亮激光", 907, 28.0f,  28.0f, 1, 8, false, false, false, 0, false, 0.0f, -1.0f },
        { "MIRROR",    "折射晶镜", 937, 32.0f,  32.0f, 1, 8, false, false, false, 0, false, 1.0f },
        { "RECEIVER",  "受光靶",   938, 30.0f,  30.0f, 1, 8, false, false, false, 0, false, 1.0f, 0.0f },
        { "SEAL BLK",  "玄铁印块", 939, 30.0f,  30.0f, 0, 7 },
        { "WT PLATE",  "持续压板", 940, 38.0f,  10.0f, 0, 6, false, false, false, 0, false, 1.0f },
        { "YY STELE",  "阴阳碑",   941, 26.0f,  44.0f, 1, 7 },
        { "MELT CHN",  "传火锁链", 942, 14.0f,  42.0f, 1, 7, false, false, false, 0, false, 0.0f },
        { "YY BLUE",   "阳蓝虚砖", 943, 48.0f,  22.0f, 0, 6, false, false, false, 0, false, 0.0f },
        { "YY RED",    "阴红虚砖", 943, 48.0f,  22.0f, 1, 6, false, false, false, 0, false, 1.0f },
        { "CLD BRDG",  "显影云阶", 944, 72.0f,  16.0f, 1, 6, false, false, false, 0, false, 1.0f, 0.0f },
        { "GRAV FLD",  "逆穹力场", 945, 120.0f, 150.0f,1, 4, false, false, false, 0, false, 0.0f },
        { "SPLIT PRSM","分光棱镜", 949, 34.0f,  34.0f, 1, 8, false, false, false, 0, false, 0.0f },
        { "RESO BELL", "共鸣铜钟", 950, 34.0f,  38.0f, 1, 8, false, false, false, 0, false, 0.0f, 185.0f }
    };

    const InkEditorPaletteItem kTab4[] = {
        { "INK ONI",   "巡山墨鬼", 901, 22.0f,  28.0f, 1, 8, false, false, false, 0, false, 72.0f, 70.0f },
        { "SPIRIT",    "朱砂符妖", 902, 28.0f,  28.0f, 1, 8, false, false, false, 0, false, 2.35f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 24.0f, 1.4f, 0.15f },
        { "WISP",      "墨煞幽火", 173, 30.0f,  30.0f, 1, 8 },
        { "INK CROW",  "墨鸦",     195, 34.0f,  34.0f, 1, 8, false, false, false, 0, false, 92.0f },
        { "BLADE",     "剑魔",     904, 38.0f,  46.0f, 1, 8, false, false, false, 0, false, 4800.0f, 5400.0f },
        { "ARCHON",    "墨傀",     910, 64.0f,  64.0f, 1, 8, false, false, false, 0, false, 4800.0f, 5400.0f, 5080.0f },
        { "FAN",       "扇客",     928, 40.0f,  46.0f, 1, 8, false, false, false, 0, false, 4910.0f, 5530.0f },
        { "WEAVER",    "蛛姬",     929, 40.0f,  48.0f, 1, 8, false, false, false, 0, false, 4900.0f, 5560.0f, 5080.0f },
        { "SHOGUN",    "天尊",     930, 44.0f,  52.0f, 1, 8, false, false, false, 0, false, 4880.0f, 5580.0f },
        { "DICE",      "骰魔",     931, 48.0f,  54.0f, 1, 8, false, false, false, 0, false, 4880.0f, 5580.0f, 5080.0f },
        { "DRAKE",     "龙辇",     932, 84.0f,  56.0f, 1, 8, false, false, false, 0, false, 4860.0f, 5600.0f },
        { "OPERA",     "傀师",     933, 46.0f,  54.0f, 1, 8, false, false, false, 0, false, 4860.0f, 5600.0f, 5080.0f },
        { "LOTUS",     "毒莲",     934, 76.0f, 118.0f, 1, 8, false, false, false, 0, false, 4860.0f, 5600.0f },
        { "GALLEON",   "妖舰",     935, 96.0f, 112.0f, 1, 8, false, false, false, 0, false, 4860.0f, 5600.0f },
        { "TWINS",     "双煞",     936, 44.0f,  48.0f, 1, 8, false, false, false, 0, false, 4860.0f, 5600.0f },
        { "DRUM",      "鼓魔",     946, 54.0f,  58.0f, 1, 8, false, false, false, 0, false, 4860.0f, 5600.0f, 5080.0f },
        { "MIRROR",    "镜剑",     951, 48.0f,  56.0f, 1, 8, false, false, false, 0, false, 4860.0f, 5600.0f, 5080.0f },
        { "LAMP",      "石灯笼",   185, 24.0f,  48.0f, 1, 4 },
        { "BAMBOO L",  "高竹",     316, 22.0f,  130.0f,1, 4 },
        { "BAMBOO M",  "中竹",     317, 20.0f,  92.0f, 1, 4 },
        { "BAMBOO S",  "翠竹",     318, 18.0f,  64.0f, 1, 4 },
        { "SWALLOW",   "飞燕",     204, 24.0f,  24.0f, 1, 12 }
    };

    const InkEditorPaletteItem* GetTabItems(int tab, int& outCount) {
        switch (tab) {
            case 0: outCount = (int)(sizeof(kTab0) / sizeof(kTab0[0])); return kTab0;
            case 1: outCount = (int)(sizeof(kTab1) / sizeof(kTab1[0])); return kTab1;
            case 2: outCount = (int)(sizeof(kTab2) / sizeof(kTab2[0])); return kTab2;
            case 3: outCount = (int)(sizeof(kTab3) / sizeof(kTab3[0])); return kTab3;
            case 4: outCount = (int)(sizeof(kTab4) / sizeof(kTab4[0])); return kTab4;
            default: outCount = 0; return nullptr;
        }
    }

    bool PointInRect(float px, float py, float x, float y, float w, float h) {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }

    float FitScale(const HgeFont& font, std::string_view text, float baseScale, float maxW, float maxH = 0.0f) {
        if (text.empty()) return baseScale;
        float sc = baseScale;
        if (maxH > 1.0f) {
            float lh1 = font.GetLineHeight(1.0f);
            if (lh1 > 0.01f && sc * lh1 > maxH) sc = std::max(0.10f, maxH / lh1);
        }
        if (maxW <= 1.0f) return sc;
        float w = font.GetStringWidth(text, sc);
        if (w <= maxW) return sc;
        return std::max(0.10f, sc * (maxW / std::max(1.0f, w)) * 0.96f);
    }

    void DrawTextFitCentered(const HgeFont& font, float x, float y, float w, float h,
                             std::string_view text, float baseScale, const Color4& col, float padX = 2.0f) {
        float sc = FitScale(font, text, baseScale, std::max(4.0f, w - padX * 2.0f), std::max(4.0f, h - 2.0f));
        float tw = font.GetStringWidth(text, sc);
        float th = font.GetLineHeight(sc);
        font.Render(x + (w - tw) * 0.5f, y + (h - th) * 0.5f, text, sc, col);
    }

    void DrawTextFitLeft(const HgeFont& font, float x, float y, float w, float h,
                         std::string_view text, float baseScale, const Color4& col, float padX = 2.0f) {
        float sc = FitScale(font, text, baseScale, std::max(4.0f, w - padX * 2.0f), std::max(4.0f, h - 2.0f));
        float th = font.GetLineHeight(sc);
        font.Render(x + padX, y + (h - th) * 0.5f, text, sc, col);
    }

    void DrawBoxBorder(float x, float y, float w, float h, float t, const Color4& col) {
        WinPlatform::DrawQuad(x, y, w, t, col);
        WinPlatform::DrawQuad(x, y + h - t, w, t, col);
        WinPlatform::DrawQuad(x, y + t, t, std::max(0.0f, h - t * 2.0f), col);
        WinPlatform::DrawQuad(x + w - t, y + t, t, std::max(0.0f, h - t * 2.0f), col);
    }

    void DrawDashedLine(float x1, float y1, float x2, float y2, float dashLen, float gapLen, float thickness, const Color4& col) {
        float dx = x2 - x1;
        float dy = y2 - y1;
        float len = std::hypot(dx, dy);
        if (len < 1.0f) return;
        float ux = dx / len, uy = dy / len;
        float ang = std::atan2(dy, dx) * 57.2957795f;
        float step = std::max(2.0f, dashLen + gapLen);
        for (float d = 0.0f; d < len; d += step) {
            float seg = std::min(dashLen, len - d);
            float cx = x1 + ux * (d + seg * 0.5f);
            float cy = y1 + uy * (d + seg * 0.5f);
            WinPlatform::DrawRotatedQuad(cx, cy, seg, thickness, ang, col);
        }
    }

    void DrawCyberBtn(float x, float y, float w, float h, bool active, bool hovered,
                      const Color4& borderAccent = kUiBorder) {
        const auto& pal = UiTheme::GetPalette();
        const float d = pal.isLight ? -0.05f : 0.05f;
        Color4 hTop{ UiTheme::Clamp01(pal.btnTop.r + d), UiTheme::Clamp01(pal.btnTop.g + d), UiTheme::Clamp01(pal.btnTop.b + d), pal.btnTop.a };
        Color4 hBot{ UiTheme::Clamp01(pal.btnBot.r + d), UiTheme::Clamp01(pal.btnBot.g + d), UiTheme::Clamp01(pal.btnBot.b + d), pal.btnBot.a };
        Color4 br = active ? pal.primary : (hovered ? Color4{pal.accent.r, pal.accent.g, pal.accent.b, 0.80f} : borderAccent);
        Color4 bt = active ? pal.primary : (hovered ? hTop : pal.btnTop);
        Color4 bb = active ? pal.primaryBot : (hovered ? hBot : pal.btnBot);
        WinPlatform::DrawQuad(x, y, w, h, br);
        const float iw = std::max(0.0f, w - 2.0f);
        const float ih = std::max(0.0f, h - 2.0f);
        WinPlatform::DrawGradientQuad(x + 1.0f, y + 1.0f, iw, ih, bt, bb);
        if (active) WinPlatform::DrawQuad(x + 1.0f, y + 1.0f, iw, 1.0f, {1.0f, 1.0f, 1.0f, pal.isLight ? 0.25f : 0.42f});
    }

    void DrawCyberColorBtn(float x, float y, float w, float h,
                           const Color4& topBg, const Color4& botBg,
                           const Color4& borderCol, bool hovered, bool glow = false) {
        Color4 t = topBg;
        Color4 b = botBg;
        Color4 br = borderCol;
        if (hovered) {
            t.r = std::min(1.0f, t.r + 0.07f);
            t.g = std::min(1.0f, t.g + 0.07f);
            t.b = std::min(1.0f, t.b + 0.07f);
            b.r = std::min(1.0f, b.r + 0.07f);
            b.g = std::min(1.0f, b.g + 0.07f);
            b.b = std::min(1.0f, b.b + 0.07f);
            br.a = std::min(1.0f, br.a + 0.06f);
        }
        if (glow) {
            WinPlatform::DrawQuad(x - 1.5f, y - 1.5f, w + 3.0f, h + 3.0f,
                                  {br.r, br.g, br.b, 0.24f});
        }
        WinPlatform::DrawQuad(x, y, w, h, br);
        const float iw = std::max(0.0f, w - 2.0f);
        const float ih = std::max(0.0f, h - 2.0f);
        WinPlatform::DrawGradientQuad(x + 1.0f, y + 1.0f, iw, ih, t, b);
        WinPlatform::DrawQuad(x + 1.0f, y + 1.0f, iw, 1.0f, {1.0f, 1.0f, 1.0f, 0.14f});
    }

    bool IsBossTid(int tid) {
        return tid == InkTid::kBoss1 || tid == InkTid::kBoss2 || tid == InkTid::kBoss3 ||
               tid == InkTid::kBoss4 || tid == InkTid::kBoss5 || tid == InkTid::kBoss6 ||
               tid == InkTid::kBoss7 || tid == InkTid::kBoss8 || tid == InkTid::kBoss9 ||
               tid == InkTid::kBoss10 || tid == InkTid::kBoss11 || tid == InkTid::kBoss12 ||
               tid == InkTid::kBoss13;
    }

    InkBossState MakePreviewBoss(const GameRect& r) {
        InkBossState b;
        b.active = true;
        if (r.typeId == InkTid::kBoss2)       { b.bossType = 1; b.maxHp = 6; }
        else if (r.typeId == InkTid::kBoss3)  { b.bossType = 2; b.maxHp = 7; }
        else if (r.typeId == InkTid::kBoss4)  { b.bossType = 3; b.maxHp = 9; }
        else if (r.typeId == InkTid::kBoss5)  { b.bossType = 4; b.maxHp = 8; }
        else if (r.typeId == InkTid::kBoss6)  { b.bossType = 5; b.maxHp = 9; }
        else if (r.typeId == InkTid::kBoss7)  { b.bossType = 6; b.maxHp = 11; }
        else if (r.typeId == InkTid::kBoss8)  { b.bossType = 7; b.maxHp = 12; }
        else if (r.typeId == InkTid::kBoss9)  { b.bossType = 8; b.maxHp = 10; }
        else if (r.typeId == InkTid::kBoss10) { b.bossType = 9; b.maxHp = 13; }
        else if (r.typeId == InkTid::kBoss11) { b.bossType = 10; b.maxHp = 12; b.mainMaxHp = 6; b.twinMaxHp = 6; b.mainHp = 6; b.twinHp = 6; }
        else if (r.typeId == InkTid::kBoss12) { b.bossType = 11; b.maxHp = 10; }
        else if (r.typeId == InkTid::kBoss13) { b.bossType = 12; b.maxHp = 11; }
        else                                  { b.bossType = 0; b.maxHp = 5; }
        b.hp = b.maxHp;
        const bool isHover = (b.bossType == 1 || b.bossType == 3 || b.bossType == 5 ||
                              b.bossType == 7 || b.bossType == 11 || b.bossType == 12);
        b.spawnX = r.CenterX();
        b.spawnY = isHover ? r.CenterY() : r.y2;
        b.hoverBaseY = r.CenterY();
        b.floorY = isHover ? ((r.orbitPhase > 100.0f) ? r.orbitPhase : (r.y2 + 100.0f)) : r.y2;
        b.x = b.spawnX;
        b.y = b.spawnY;
        b.facingRight = !r.flipX;
        if (b.bossType == 10) {
            b.twinActive = true;
            b.twinX = b.x - 42.0f;
            b.twinY = b.y - 42.0f;
            b.twinFacingRight = true;
        }
        b.state = InkBossState::Idle;
        return b;
    }

    std::string GetItemShortName(int tid) {
        if (const InkMechSpec* spec = InkMechCatalog::FindSpec(tid)) {
            return Loc::L(spec->nameEn, spec->nameZh);
        }
        switch (tid) {
            case 7:   return Loc::L("Cliff", "墨岩");
            case 15:  return Loc::L("Break Screen", "枯木屏风");
            case 22:  return Loc::L("Water Pool", "墨池水潭");
            case 26:  return Loc::L("Lotus Saw", "莲花锯");
            case 57:  return Loc::L("Pearl", "朱砂珠");
            case 58:  return Loc::L("Exit Gate", "终点门");
            case 68:  return Loc::L("Sink Slab", "下沉石板");
            case 115: return Loc::L("Spikes", "尖刺");
            case 116: return Loc::L("Conveyor", "传送带");
            case 173: return Loc::L("Shadow Wisp", "墨煞幽火");
            case 177: return Loc::L("Lantern", "朱砂灯");
            case 182: return Loc::L("Pendulum", "墨刃摆");
            case 185: return Loc::L("Stone Lamp", "石灯笼");
            case 195: return Loc::L("Ink Crow", "墨鸦");
            case 204: return Loc::L("Swallow", "飞燕");
            case 316: case 317: case 318: return Loc::L("Bamboo", "翠竹");
            case 412: return Loc::L("Raft", "悬空竹排");
            case 679: return Loc::L("Frost Slab", "寒霜冰板");
            default: {
                char buf[24];
                std::snprintf(buf, sizeof(buf), "TID %d", tid);
                return buf;
            }
        }
    }

    void GetParamMeta(int tid, int which, const char*& outLabel, float& outStep, float& outMin, float& outMax) {
        outLabel = "";
        outStep = 0.2f;
        outMin = -99999.0f;
        outMax = 99999.0f;
        if (const InkMechSpec* spec = InkMechCatalog::FindSpec(tid)) {
            if (which == 0) {
                outLabel = Loc::L(spec->param1LabelEn, spec->param1LabelZh);
                if (tid == InkTid::kPulseLaser) { outStep = 15.0f; outMin = 0.0f; outMax = 345.0f; }
                else if (tid == InkTid::kWarpPortal) { outStep = 1.0f; outMin = 0.0f; outMax = 3.0f; }
                else if (tid == InkTid::kSwitchGate) { outStep = 2.0f; outMin = -1.0f; outMax = 1.0f; }
                else if (tid == InkTid::kSlashLever || tid == InkTid::kParryTarget) { outStep = 1.0f; outMin = 0.0f; outMax = 1.0f; }
                else if (tid == InkTid::kOni || tid == InkTid::kElevator || tid == InkTid::kPurgeWall ||
                         tid == InkTid::kPogoSaw || tid == InkTid::kBumperOrb) { outStep = 20.0f; outMin = 10.0f; outMax = 1200.0f; }
                else if (IsBossTid(tid)) { outStep = 40.0f; }
                else if (tid == InkTid::kDominoTile) { outStep = 0.05f; outMin = 0.02f; outMax = 2.0f; }
                else if (tid == InkTid::kCrumbleWall) { outStep = 0.1f; outMin = 0.15f; outMax = 5.0f; }
                else if (tid == InkTid::kFlipPlatform) { outStep = 0.2f; outMin = 0.0f; outMax = 10.0f; }
                else if (tid == InkTid::kUpdraftVent) { outStep = 0.1f; outMin = 0.2f; outMax = 3.0f; }
                else if (tid == InkTid::kPrismMirror || tid == InkTid::kSplitPrism) { outStep = 1.0f; outMin = 0.0f; outMax = 3.0f; }
                else if (tid == InkTid::kBoostRing) { outStep = 45.0f; outMin = -180.0f; outMax = 180.0f; }
                else if (tid == InkTid::kLaserReceiver || tid == InkTid::kWeightPlate || tid == InkTid::kHiddenBridge) { outStep = 1.0f; outMin = 1.0f; outMax = 8.0f; }
                else if (tid == InkTid::kMeltChain || tid == InkTid::kGravityField || tid == InkTid::kResonanceBell) { outStep = 1.0f; outMin = 0.0f; outMax = 8.0f; }
                else if (tid == InkTid::kYinYangBlock || tid == InkTid::kInkTide) { outStep = 1.0f; outMin = 0.0f; outMax = 1.0f; }
                else { outStep = 0.2f; outMin = 0.2f; outMax = 20.0f; }
            } else if (which == 1) {
                outLabel = Loc::L(spec->param2LabelEn, spec->param2LabelZh);
                if (tid == InkTid::kRhythmBlock || tid == InkTid::kLaserReceiver || tid == InkTid::kHiddenBridge) { outStep = 1.0f; outMin = 0.0f; outMax = 1.0f; }
                else if (tid == InkTid::kInkTide) { outStep = 10.0f; outMin = 20.0f; outMax = 360.0f; }
                else if (tid == InkTid::kBoostRing) { outStep = 20.0f; outMin = 240.0f; outMax = 760.0f; }
                else if (tid == InkTid::kResonanceBell) { outStep = 15.0f; outMin = 90.0f; outMax = 340.0f; }
                else if (tid == InkTid::kUpdraftVent) { outStep = 1.0f; outMin = -1.0f; outMax = 8.0f; }
                else if (tid == InkTid::kSwitchGate) { outLabel = Loc::L("Channel (0..8)", "通道(0..8)"); outStep = 1.0f; outMin = 0.0f; outMax = 8.0f; }
                else if (tid == InkTid::kPulseLaser) { outStep = 0.5f; outMin = -1.0f; outMax = 10.0f; }
                else if (tid == InkTid::kFlipPlatform) { outStep = 0.05f; outMin = 0.2f; outMax = 3.0f; }
                else if (tid == InkTid::kOni) { outStep = 20.0f; outMin = 10.0f; outMax = 800.0f; }
                else if (tid == InkTid::kBumperOrb || tid == InkTid::kElevator || tid == InkTid::kPurgeWall ||
                         IsBossTid(tid)) { outStep = 20.0f; }
                else if (tid == InkTid::kTalismanSpirit) { outLabel = Loc::L("Respawn (s)", "重生时间"); outStep = 0.5f; outMin = 0.0f; outMax = 15.0f; }
                else if (tid == InkTid::kPogoNode || tid == InkTid::kDominoTile) { outStep = 0.05f; outMin = 0.1f; outMax = 3.0f; }
                else { outStep = 0.2f; outMin = 0.0f; outMax = 20.0f; }
            } else {
                outLabel = Loc::L(spec->orbitPhaseLabelEn, spec->orbitPhaseLabelZh);
                if (tid == InkTid::kBoss2 || tid == InkTid::kBoss4 || tid == InkTid::kBoss6 || tid == InkTid::kBoss8 ||
                    tid == InkTid::kBoss12 || tid == InkTid::kBoss13 || tid == InkTid::kInkTide) { outStep = 20.0f; }
                else if (tid == InkTid::kDominoTile) { outStep = 0.2f; outMin = 0.5f; outMax = 15.0f; }
                else { outStep = 0.1f; outMin = 0.0f; outMax = 1.0f; }
            }
            return;
        }
        if (tid == 116 && which == 0) {
            outLabel = Loc::L("Belt Speed", "传送速度");
            outStep = 20.0f; outMin = -400.0f; outMax = 400.0f;
        } else if (tid == 195 && which == 0) {
            outLabel = Loc::L("Chase Speed", "追踪速度");
            outStep = 10.0f; outMin = 20.0f; outMax = 260.0f;
        } else if (tid == 195 && which == 1) {
            outLabel = Loc::L("Dormant (910)", "待机模式");
            outStep = 910.0f; outMin = 0.0f; outMax = 910.0f;
        }
    }

    float GetEffectiveTopY(float baseH) { (void)baseH; return kToolbarH; }
    float GetCanvasRight(float baseW) { return baseW - kInspW - 2.0f; }
    float GetCanvasBottom() { return kPaletteTopY; }

    struct TintPreset {
        const char* labelEn;
        const char* labelZh;
        uint8_t r, g, b;
    };
    constexpr TintPreset kTintPresets[6] = {
        { "DEF", "默认", 255, 255, 255 },
        { "CYN", "青",    64, 240, 255 },
        { "RED", "红",   255,  64,  88 },
        { "GLD", "金",   255, 210,  76 },
        { "GRN", "绿",    64, 238, 128 },
        { "PNK", "粉",   255,  96, 196 }
    };
}

int InkLevelEditor::ReadFooterInt(const uint8_t* footer, size_t offset) {
    int32_t v = 0;
    if (offset + 4 <= 540) std::memcpy(&v, footer + offset, 4);
    return (int)v;
}

void InkLevelEditor::WriteFooterInt(uint8_t* footer, size_t offset, int val) {
    int32_t v = (int32_t)val;
    if (offset + 4 <= 540) std::memcpy(footer + offset, &v, 4);
}

float InkLevelEditor::ReadFooterFloat(const uint8_t* footer, size_t offset) {
    float v = 0.0f;
    if (offset + 4 <= 540) std::memcpy(&v, footer + offset, 4);
    return v;
}

void InkLevelEditor::WriteFooterFloat(uint8_t* footer, size_t offset, float val) {
    if (offset + 4 <= 540) std::memcpy(footer + offset, &val, 4);
}

int InkLevelEditor::GetPaletteTabCount() { return kTabCount; }
int InkLevelEditor::GetPalettePageSize() { return kPalettePerPage; }
int InkLevelEditor::GetPaletteItemCount(int tab) {
    int c = 0;
    GetTabItems(tab, c);
    return c;
}

void InkLevelEditor::Init(World& world) {
    if (m_managedDir.empty()) {
        m_managedDir = WinPlatform::GetInkCustomLevelsDir();
        WinPlatform::EnsureDirectoryTree(m_managedDir);
    }
    world.EnsureInkCyberTexturesLoaded();
    if (!m_initialized) {
        m_initialized = true;
        InitStarterLevel(world);
    } else {
        RebuildPreview(world);
    }
    RefreshLibrary();
}

void InkLevelEditor::EnsureFooterDefaults() {
    m_data.footerSize = sizeof(m_data.footer);
    WriteFooterInt(m_data.footer, 36, 10);
    if (ReadFooterInt(m_data.footer, 56) == 0) WriteFooterInt(m_data.footer, 56, 5020);
    if (ReadFooterInt(m_data.footer, 60) == 0) WriteFooterInt(m_data.footer, 60, 4980);
    if (ReadFooterFloat(m_data.footer, 160) <= 0.5f) WriteFooterFloat(m_data.footer, 160, 14.0f);
    if (ReadFooterFloat(m_data.footer, 164) <= 1.0f) WriteFooterFloat(m_data.footer, 164, 22.0f);
    if (ReadFooterFloat(m_data.footer, 168) <= 1.0f) WriteFooterFloat(m_data.footer, 168, 34.0f);
    if (ReadFooterFloat(m_data.footer, 172) <= 1.0f) WriteFooterFloat(m_data.footer, 172, 48.0f);
    WriteInkMetaToFooter();
}

void InkLevelEditor::WriteInkMetaToFooter() {
    WriteFooterInt(m_data.footer, kInkFooterMagicOff, kInkFooterMagic);
    WriteFooterInt(m_data.footer, kInkFooterMoodOff, std::max(0, std::min(kMoodCount - 1, m_mood)));
    WriteFooterInt(m_data.footer, kInkFooterBgOff, std::max(0, std::min(kBgCount - 1, m_bgIdx)));
    WriteFooterInt(m_data.footer, kInkFooterSourceOff, m_sourceStageId);
}

void InkLevelEditor::ReadInkMetaFromFooter() {
    if (ReadFooterInt(m_data.footer, kInkFooterMagicOff) == kInkFooterMagic) {
        m_mood = std::max(0, std::min(kMoodCount - 1, ReadFooterInt(m_data.footer, kInkFooterMoodOff)));
        m_bgIdx = std::max(0, std::min(kBgCount - 1, ReadFooterInt(m_data.footer, kInkFooterBgOff)));
        m_sourceStageId = ReadFooterInt(m_data.footer, kInkFooterSourceOff);
    } else {
        m_mood = 0;
        m_bgIdx = 0;
        m_sourceStageId = -1;
    }
}

void InkLevelEditor::InitStarterLevel(World& world) {
    m_data = LevelFileData{};
    m_data.valid = true;
    m_data.levelIndex = 9001;
    m_mood = 0;
    m_bgIdx = 0;
    m_sourceStageId = -1;
    m_currentManagedFile.clear();
    m_currentFilePath.clear();
    m_dirty = false;
    m_undoStack.clear();
    m_redoStack.clear();
    ClearSelection();
    m_pickingParent = false;
    m_hasPlaytestSpawnOverride = false;

    WriteFooterInt(m_data.footer, 36, 10);
    WriteFooterInt(m_data.footer, 56, 5020);
    WriteFooterInt(m_data.footer, 60, 4980);
    WriteFooterFloat(m_data.footer, 160, 14.0f);
    WriteFooterFloat(m_data.footer, 164, 22.0f);
    WriteFooterFloat(m_data.footer, 168, 34.0f);
    WriteFooterFloat(m_data.footer, 172, 48.0f);
    WriteInkMetaToFooter();

    int uid = 100;
    auto push = [&](int tid, float x1, float y1, float w, float h, int pass, int layer, float p1 = 0.0f, float p2 = 0.0f) {
        RawGameRectData r{};
        r.magic = 2096;
        r.typeId = tid;
        r.uid = uid++;
        r.layer = layer;
        r.x1 = x1; r.y1 = y1; r.x2 = x1 + w; r.y2 = y1 + h;
        r.isPassable = pass;
        r.scale = 1.0f;
        r.moveDirX = 1; r.moveDirY = 1;
        r.param1 = p1; r.param2 = p2;
        r.colorR = r.colorG = r.colorB = r.colorA = 255;
        m_data.rects.push_back(r);
    };
    push(7, 4920.0f, 5020.0f, 240.0f, 120.0f, 0, 5);
    push(7, 5260.0f, 4980.0f, 160.0f, 160.0f, 0, 5);
    push(7, 5500.0f, 4960.0f, 200.0f, 180.0f, 0, 5);
    push(InkTid::kDashCrystal, 5198.0f, 4938.0f, 24.0f, 24.0f, 1, 8, 2.2f);
    push(InkTid::kPogoSaw, 5442.0f, 4942.0f, 36.0f, 36.0f, 1, 8, 220.0f);
    push(57, 5326.0f, 4916.0f, 28.0f, 28.0f, 1, 8);
    push(185, 4950.0f, 4972.0f, 24.0f, 48.0f, 1, 4);
    push(316, 5520.0f, 4830.0f, 22.0f, 130.0f, 1, 4);
    push(58, 5610.0f, 4902.0f, 46.0f, 58.0f, 1, 7);

    m_camX = 4890.0f;
    m_camY = 4780.0f;
    m_zoom = kDefaultInkZoom;
    RebuildPreview(world);
    SetStatus(Loc::L("NEW CYBER-INK LEVEL READY", "已创建赛博水墨空白关卡"));
}

void InkLevelEditor::RebuildPreview(World& world) {
    world.EnsureInkCyberTexturesLoaded();
    m_previewRects.clear();
    m_previewToRawIdx.clear();
    m_previewRects.reserve(m_data.rects.size());
    m_previewToRawIdx.reserve(m_data.rects.size());

    std::vector<int> order(m_data.rects.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = (int)i;
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return m_data.rects[(size_t)a].layer < m_data.rects[(size_t)b].layer;
    });

    for (int rawIdx : order) {
        GameRect gr;
        gr.InitFromRaw(m_data.rects[(size_t)rawIdx], 1, world.GetAtlases());
        if (gr.typeId == 195) {
            gr.chasingAwake = true;
            gr.curAimAngle = gr.flipX ? 3.1415926f : 0.0f;
        } else if (gr.typeId == InkTid::kFlameVent) {
            gr.mechOn = true;
        }
        m_previewRects.push_back(std::move(gr));
        m_previewToRawIdx.push_back(rawIdx);
    }

    m_previewRenderer.SetCustomSprites(world.GetInkSprite(0).id, world.GetInkSprite(1).id,
                                       world.GetInkSprite(2).id, world.GetInkSprite(3).id);
    m_previewRenderer.SetEnhancedSprites(world.GetInkEnhancedSprite(0).id, world.GetInkEnhancedSprite(1).id,
                                         world.GetInkEnhancedSprite(2).id, world.GetInkEnhancedSprite(3).id,
                                         world.GetInkEnhancedSprite(4).id, world.GetInkEnhancedSprite(5).id);
    m_previewRenderer.SetBossAndMechSprites(world.GetInkBossMechSprite(0).id, world.GetInkBossMechSprite(1).id,
                                            world.GetInkBossMechSprite(2).id, world.GetInkBossMechSprite(3).id,
                                            world.GetInkBossMechSprite(4).id, world.GetInkBossMechSprite(5).id,
                                            world.GetInkBossMechSprite(6).id, world.GetInkBossMechSprite(7).id,
                                            world.GetInkBossMechSprite(8).id);
    m_previewRenderer.SetWave4Sprites(world.GetInkWave4Sprite(0).id, world.GetInkWave4Sprite(1).id,
                                      world.GetInkWave4Sprite(2).id, world.GetInkWave4Sprite(3).id,
                                      world.GetInkWave4Sprite(4).id, world.GetInkWave4Sprite(5).id,
                                      world.GetInkWave4Sprite(6).id, world.GetInkWave4Sprite(7).id,
                                      world.GetInkWave4Sprite(8).id, world.GetInkWave4Sprite(9).id,
                                      world.GetInkWave4Sprite(10).id);
    m_previewRenderer.SetWave5Sprites(world.GetInkWave5Sprite(0).id, world.GetInkWave5Sprite(1).id,
                                      world.GetInkWave5Sprite(2).id, world.GetInkWave5Sprite(3).id,
                                      world.GetInkWave5Sprite(4).id, world.GetInkWave5Sprite(5).id);
    m_previewRenderer.SetMood(m_mood);
    m_previewRenderer.RebuildGeometry(m_previewRects);
}

void InkLevelEditor::SetScene(int mood, int bgIdx, World& world) {
    m_mood = std::max(0, std::min(kMoodCount - 1, mood));
    m_bgIdx = std::max(0, std::min(kBgCount - 1, bgIdx));
    WriteInkMetaToFooter();
    m_dirty = true;
    RebuildPreview(world);
}

bool InkLevelEditor::ConsumePlaytestSpawnOverride(float& outX, float& outY) {
    if (!m_hasPlaytestSpawnOverride) return false;
    outX = m_playtestSpawnX;
    outY = m_playtestSpawnY;
    m_hasPlaytestSpawnOverride = false;
    return true;
}

void InkLevelEditor::SetPlaytestSpawnOverrideForTest(float wx, float wy) {
    m_hasPlaytestSpawnOverride = true;
    m_playtestSpawnX = wx;
    m_playtestSpawnY = wy;
}

void InkLevelEditor::PushUndo() {
    m_undoStack.push_back({ m_data, m_mood, m_bgIdx, m_sourceStageId });
    if (m_undoStack.size() > kMaxUndo) m_undoStack.pop_front();
    m_redoStack.clear();
}

void InkLevelEditor::Undo(World& world) {
    if (m_undoStack.empty()) {
        SetStatus(Loc::L("NOTHING TO UNDO", "没有可撤销的操作"));
        return;
    }
    m_redoStack.push_back({ m_data, m_mood, m_bgIdx, m_sourceStageId });
    if (m_redoStack.size() > kMaxUndo) m_redoStack.pop_front();
    Snapshot s = std::move(m_undoStack.back());
    m_undoStack.pop_back();
    m_data = std::move(s.data);
    m_mood = s.mood;
    m_bgIdx = s.bgIdx;
    m_sourceStageId = s.sourceStageId;
    m_dirty = true;
    m_selectedIndices.erase(std::remove_if(m_selectedIndices.begin(), m_selectedIndices.end(),
        [&](int idx) { return idx < 0 || idx >= (int)m_data.rects.size(); }), m_selectedIndices.end());
    SyncSelectedIdx();
    RebuildPreview(world);
    SetStatus(Loc::L("UNDO", "已撤销"));
}

void InkLevelEditor::Redo(World& world) {
    if (m_redoStack.empty()) {
        SetStatus(Loc::L("NOTHING TO REDO", "没有可重做的操作"));
        return;
    }
    m_undoStack.push_back({ m_data, m_mood, m_bgIdx, m_sourceStageId });
    if (m_undoStack.size() > kMaxUndo) m_undoStack.pop_front();
    Snapshot s = std::move(m_redoStack.back());
    m_redoStack.pop_back();
    m_data = std::move(s.data);
    m_mood = s.mood;
    m_bgIdx = s.bgIdx;
    m_sourceStageId = s.sourceStageId;
    m_dirty = true;
    m_selectedIndices.erase(std::remove_if(m_selectedIndices.begin(), m_selectedIndices.end(),
        [&](int idx) { return idx < 0 || idx >= (int)m_data.rects.size(); }), m_selectedIndices.end());
    SyncSelectedIdx();
    RebuildPreview(world);
    SetStatus(Loc::L("REDO", "已重做"));
}

void InkLevelEditor::StartNewStarterWithUndo(World& world) {
    PushUndo();
    InitStarterLevel(world);
}

void InkLevelEditor::SetStatus(const std::string& msg) {
    m_statusMsg = msg;
    m_statusTimer = 2.6f;
}

float InkLevelEditor::SnapCoord(float v) const {
    if (m_gridSize <= 0) return std::round(v);
    return std::round(v / (float)m_gridSize) * (float)m_gridSize;
}

int InkLevelEditor::NextUid() const {
    int mx = 100;
    for (const auto& r : m_data.rects) {
        if (r.uid >= mx) mx = r.uid + 1;
    }
    return mx;
}

void InkLevelEditor::AlignLinearMoveDirs(RawGameRectData& r) {
    if (r.resetOnLoopX == 0 && r.moveDurationX > 0.01f && std::fabs(r.moveVelX) > 0.01f) r.moveDirX = -1;
    else if (r.moveDurationX <= 0.01f) r.moveDirX = 1;
    if (r.resetOnLoopY == 0 && r.moveDurationY > 0.01f && std::fabs(r.moveVelY) > 0.01f) r.moveDirY = -1;
    else if (r.moveDurationY <= 0.01f) r.moveDirY = 1;
}

int InkLevelEditor::PickRectAtWorld(float wx, float wy) const {
    for (int i = (int)m_previewRects.size() - 1; i >= 0; --i) {
        int rawIdx = m_previewToRawIdx[(size_t)i];
        if (rawIdx < 0 || rawIdx >= (int)m_data.rects.size()) continue;
        const auto& r = m_data.rects[(size_t)rawIdx];
        float x1 = std::min(r.x1, r.x2);
        float x2 = std::max(r.x1, r.x2);
        float y1 = std::min(r.y1, r.y2);
        float y2 = std::max(r.y1, r.y2);
        if (r.typeId == 182) {
            x1 -= 16.0f; x2 += 16.0f;
        } else if (x2 - x1 < 12.0f) {
            x1 -= 6.0f; x2 += 6.0f;
        }
        if (y2 - y1 < 12.0f) {
            y1 -= 6.0f; y2 += 6.0f;
        }
        if (wx >= x1 && wx <= x2 && wy >= y1 && wy <= y2) return rawIdx;
    }
    return -1;
}

bool InkLevelEditor::IsSelected(int rawIdx) const {
    for (int s : m_selectedIndices) if (s == rawIdx) return true;
    return false;
}

void InkLevelEditor::SyncSelectedIdx() {
    m_selectedIdx = m_selectedIndices.empty() ? -1 : m_selectedIndices.back();
}

void InkLevelEditor::ClearSelection() {
    m_selectedIndices.clear();
    m_selectedIdx = -1;
    m_pickingParent = false;
}

void InkLevelEditor::SelectSingle(int rawIdx) {
    m_selectedIndices.clear();
    if (rawIdx >= 0 && rawIdx < (int)m_data.rects.size()) {
        m_selectedIndices.push_back(rawIdx);
    }
    SyncSelectedIdx();
}

void InkLevelEditor::ToggleSelection(int rawIdx) {
    if (rawIdx < 0 || rawIdx >= (int)m_data.rects.size()) return;
    auto it = std::find(m_selectedIndices.begin(), m_selectedIndices.end(), rawIdx);
    if (it != m_selectedIndices.end()) m_selectedIndices.erase(it);
    else m_selectedIndices.push_back(rawIdx);
    SyncSelectedIdx();
}

void InkLevelEditor::SelectIndexForTest(int rawIdx) {
    SelectSingle(rawIdx);
}

void InkLevelEditor::SelectAll() {
    m_selectedIndices.clear();
    m_selectedIndices.reserve(m_data.rects.size());
    for (int i = 0; i < (int)m_data.rects.size(); ++i) m_selectedIndices.push_back(i);
    SyncSelectedIdx();
}

void InkLevelEditor::SelectBoxWorld(float x1, float y1, float x2, float y2, bool additive) {
    float bx1 = std::min(x1, x2), bx2 = std::max(x1, x2);
    float by1 = std::min(y1, y2), by2 = std::max(y1, y2);
    if (!additive) m_selectedIndices.clear();
    for (int i = 0; i < (int)m_data.rects.size(); ++i) {
        const auto& r = m_data.rects[(size_t)i];
        float rx1 = std::min(r.x1, r.x2), rx2 = std::max(r.x1, r.x2);
        float ry1 = std::min(r.y1, r.y2), ry2 = std::max(r.y1, r.y2);
        if (rx2 >= bx1 && rx1 <= bx2 && ry2 >= by1 && ry1 <= by2) {
            if (!IsSelected(i)) m_selectedIndices.push_back(i);
        }
    }
    SyncSelectedIdx();
}

void InkLevelEditor::PlacePaletteItemPublic(int tab, int item, float wx, float wy, World& world) {
    m_activeTab = std::max(0, std::min(kTabCount - 1, tab));
    int cnt = 0;
    GetTabItems(m_activeTab, cnt);
    m_activeItem = std::max(0, std::min(cnt - 1, item));
    m_palettePage = m_activeItem / kPalettePerPage;
    PlaceItemAt(wx, wy, world);
}

void InkLevelEditor::PlaceItemAt(float wx, float wy, World& world) {
    int cnt = 0;
    const InkEditorPaletteItem* items = GetTabItems(m_activeTab, cnt);
    if (!items || m_activeItem < 0 || m_activeItem >= cnt) return;
    const InkEditorPaletteItem& it = items[m_activeItem];

    if (it.isSpawn) {
        PushUndo();
        WriteFooterInt(m_data.footer, 56, (int)std::round(SnapCoord(wx)));
        WriteFooterInt(m_data.footer, 60, (int)std::round(SnapCoord(wy)));
        m_dirty = true;
        SetStatus(Loc::L("SPAWN MOVED", "已移动出生点"));
        return;
    }

    if (!m_painting || !m_paintUndoPushed) {
        PushUndo();
        if (m_painting) m_paintUndoPushed = true;
    }

    RawGameRectData r{};
    r.magic = 2096;
    r.typeId = it.typeId;
    r.uid = NextUid();
    r.layer = it.layer;
    const float sx = SnapCoord(wx - it.w * 0.5f);
    const float sy = SnapCoord(wy - it.h * 0.5f);
    r.x1 = sx;
    r.y1 = sy;
    r.x2 = sx + it.w;
    r.y2 = sy + it.h;
    r.isPassable = it.passable;
    r.flipX = it.flipX ? 1 : 0;
    r.flipY = it.flipY ? 1 : 0;
    r.rotated90 = it.rotated90 ? 1 : 0;
    r.isFreeSize = it.isFreeSize;
    r.scale = 1.0f;
    r.param1 = it.param1;
    r.param2 = it.param2;
    r.orbitPhase = it.orbitPhase;
    r.orbitRadius = it.orbitRadius;
    r.orbitSpeed = it.orbitSpeed;
    r.moveVelX = it.defVelX;
    r.moveDurationX = it.defDurX;
    r.movePauseX = it.defDurX > 0.01f ? it.defPause : 0.0f;
    r.moveVelY = it.defVelY;
    r.moveDurationY = it.defDurY;
    r.movePauseY = it.defDurY > 0.01f ? it.defPause : 0.0f;
    r.colorR = r.colorG = r.colorB = r.colorA = 255;
    AlignLinearMoveDirs(r);

    m_data.rects.push_back(r);
    SelectSingle((int)m_data.rects.size() - 1);
    m_dirty = true;
    RebuildPreview(world);
    SetStatus(std::string("+ ") + Loc::L(it.labelEn, it.labelZh));
}

void InkLevelEditor::DeleteSelected(World& world) {
    if (m_selectedIndices.empty()) return;
    PushUndo();
    std::unordered_set<int> delUids;
    std::sort(m_selectedIndices.begin(), m_selectedIndices.end(), std::greater<int>());
    m_selectedIndices.erase(std::unique(m_selectedIndices.begin(), m_selectedIndices.end()), m_selectedIndices.end());
    for (int idx : m_selectedIndices) {
        if (idx >= 0 && idx < (int)m_data.rects.size()) {
            delUids.insert(m_data.rects[(size_t)idx].uid);
            m_data.rects.erase(m_data.rects.begin() + idx);
        }
    }
    for (auto& r : m_data.rects) {
        if (r.parentUid != 0 && delUids.count(r.parentUid) > 0) r.parentUid = 0;
    }
    ClearSelection();
    m_dirty = true;
    RebuildPreview(world);
    SetStatus(Loc::L("DELETED", "已删除选中对象"));
}

void InkLevelEditor::CloneSelected(World& world) {
    if (m_selectedIndices.empty()) return;
    PushUndo();
    std::vector<int> nextSel;
    float shift = (m_gridSize > 0) ? (float)m_gridSize : 20.0f;
    int nextUid = NextUid();
    std::unordered_map<int, int> uidMap;
    for (int idx : m_selectedIndices) {
        if (idx < 0 || idx >= (int)m_data.rects.size()) continue;
        uidMap[m_data.rects[(size_t)idx].uid] = nextUid++;
    }
    for (int idx : m_selectedIndices) {
        if (idx < 0 || idx >= (int)m_data.rects.size()) continue;
        RawGameRectData copy = m_data.rects[(size_t)idx];
        copy.uid = uidMap[copy.uid];
        if (copy.parentUid != 0 && uidMap.count(copy.parentUid) > 0) {
            copy.parentUid = uidMap[copy.parentUid];
        }
        copy.x1 += shift; copy.x2 += shift;
        copy.y1 += shift; copy.y2 += shift;
        m_data.rects.push_back(copy);
        nextSel.push_back((int)m_data.rects.size() - 1);
    }
    m_selectedIndices = std::move(nextSel);
    SyncSelectedIdx();
    m_dirty = true;
    RebuildPreview(world);
    SetStatus(Loc::L("CLONED", "已复制选中对象"));
}

void InkLevelEditor::FlipSelected(World& world) {
    if (m_selectedIndices.empty()) return;
    PushUndo();
    for (int idx : m_selectedIndices) {
        if (idx < 0 || idx >= (int)m_data.rects.size()) continue;
        m_data.rects[(size_t)idx].flipX = m_data.rects[(size_t)idx].flipX ? 0 : 1;
    }
    m_dirty = true;
    RebuildPreview(world);
}

void InkLevelEditor::RotateSelected(World& world) {
    if (m_selectedIndices.empty()) return;
    PushUndo();
    for (int idx : m_selectedIndices) {
        if (idx < 0 || idx >= (int)m_data.rects.size()) continue;
        auto& r = m_data.rects[(size_t)idx];
        float cx = (r.x1 + r.x2) * 0.5f;
        float cy = (r.y1 + r.y2) * 0.5f;
        float w = std::fabs(r.x2 - r.x1);
        float h = std::fabs(r.y2 - r.y1);
        r.rotated90 = r.rotated90 ? 0 : 1;
        r.x1 = cx - h * 0.5f;
        r.x2 = cx + h * 0.5f;
        r.y1 = cy - w * 0.5f;
        r.y2 = cy + w * 0.5f;
    }
    m_dirty = true;
    RebuildPreview(world);
}

bool InkLevelEditor::ResizeSelected(float dw, float dh, World& world) {
    if (m_selectedIdx < 0 || m_selectedIdx >= (int)m_data.rects.size()) return false;
    PushUndo();
    auto& r = m_data.rects[(size_t)m_selectedIdx];
    float nw = std::max(10.0f, std::fabs(r.x2 - r.x1) + dw);
    float nh = std::max(10.0f, std::fabs(r.y2 - r.y1) + dh);
    r.x2 = r.x1 + nw;
    r.y2 = r.y1 + nh;
    m_dirty = true;
    RebuildPreview(world);
    return true;
}

void InkLevelEditor::ApplyAlignSelected(bool alignX, World& world) {
    if (m_selectedIndices.size() < 2) return;
    PushUndo();
    const auto& ref = m_data.rects[(size_t)m_selectedIndices.front()];
    for (size_t k = 1; k < m_selectedIndices.size(); ++k) {
        auto& r = m_data.rects[(size_t)m_selectedIndices[k]];
        if (alignX) {
            float dx = ref.x1 - r.x1;
            r.x1 += dx; r.x2 += dx;
        } else {
            float dy = ref.y1 - r.y1;
            r.y1 += dy; r.y2 += dy;
        }
    }
    m_dirty = true;
    RebuildPreview(world);
    SetStatus(alignX ? Loc::L("ALIGNED X", "已左对齐") : Loc::L("ALIGNED Y", "已顶对齐"));
}

void InkLevelEditor::ClearCanvas(World& world) {
    if (m_data.rects.empty()) return;
    PushUndo();
    m_data.rects.clear();
    ClearSelection();
    m_dirty = true;
    RebuildPreview(world);
    SetStatus(Loc::L("CANVAS CLEARED", "已清空画布"));
}

int InkLevelEditor::FindRawIndexByUid(int uid) const {
    if (uid == 0) return -1;
    for (int i = 0; i < (int)m_data.rects.size(); ++i) {
        if (m_data.rects[(size_t)i].uid == uid) return i;
    }
    return -1;
}

bool InkLevelEditor::WouldCreateParentCycle(int childUid, int candidateParentUid) const {
    if (childUid == 0 || candidateParentUid == 0) return false;
    if (childUid == candidateParentUid) return true;
    int cur = candidateParentUid;
    for (int guard = 0; guard < 128; ++guard) {
        int idx = FindRawIndexByUid(cur);
        if (idx < 0) return false;
        int p = m_data.rects[(size_t)idx].parentUid;
        if (p == 0) return false;
        if (p == childUid) return true;
        cur = p;
    }
    return true;
}

bool InkLevelEditor::LinkParent(int childRawIdx, int parentRawIdx, World& world) {
    if (childRawIdx < 0 || childRawIdx >= (int)m_data.rects.size()) return false;
    if (parentRawIdx < 0 || parentRawIdx >= (int)m_data.rects.size()) return false;
    int childUid = m_data.rects[(size_t)childRawIdx].uid;
    int parentUid = m_data.rects[(size_t)parentRawIdx].uid;
    if (WouldCreateParentCycle(childUid, parentUid)) {
        SetStatus(Loc::L("CANNOT LINK: CYCLE", "绑定失败: 循环父子关系"));
        return false;
    }
    PushUndo();
    m_data.rects[(size_t)childRawIdx].parentUid = parentUid;
    m_dirty = true;
    RebuildPreview(world);
    SetStatus(Loc::L("PARENT LINKED", "已建立父子绑定"));
    return true;
}

bool InkLevelEditor::UnlinkParent(int childRawIdx, World& world) {
    if (childRawIdx < 0 || childRawIdx >= (int)m_data.rects.size()) return false;
    if (m_data.rects[(size_t)childRawIdx].parentUid == 0) return false;
    PushUndo();
    m_data.rects[(size_t)childRawIdx].parentUid = 0;
    m_dirty = true;
    RebuildPreview(world);
    SetStatus(Loc::L("PARENT UNLINKED", "已解除父子绑定"));
    return true;
}

int InkLevelEditor::CountDirectChildren(int rawIdx) const {
    if (rawIdx < 0 || rawIdx >= (int)m_data.rects.size()) return 0;
    int uid = m_data.rects[(size_t)rawIdx].uid;
    if (uid == 0) return 0;
    int cnt = 0;
    for (const auto& r : m_data.rects) if (r.parentUid == uid) cnt++;
    return cnt;
}

void InkLevelEditor::CollectRelatedBindings(std::vector<int>& outAncestors, std::vector<int>& outDescendants) const {
    outAncestors.clear();
    outDescendants.clear();
    if (m_selectedIndices.empty()) return;
    std::unordered_set<int> selSet(m_selectedIndices.begin(), m_selectedIndices.end());
    std::unordered_set<int> ancSet, descSet;

    for (int s : m_selectedIndices) {
        if (s < 0 || s >= (int)m_data.rects.size()) continue;
        int cur = m_data.rects[(size_t)s].parentUid;
        for (int g = 0; g < 64 && cur != 0; ++g) {
            int pIdx = FindRawIndexByUid(cur);
            if (pIdx < 0 || !ancSet.insert(pIdx).second) break;
            cur = m_data.rects[(size_t)pIdx].parentUid;
        }
    }

    std::vector<int> q(m_selectedIndices.begin(), m_selectedIndices.end());
    size_t head = 0;
    while (head < q.size() && descSet.size() < 256) {
        int curIdx = q[head++];
        if (curIdx < 0 || curIdx >= (int)m_data.rects.size()) continue;
        int curUid = m_data.rects[(size_t)curIdx].uid;
        if (curUid == 0) continue;
        for (int i = 0; i < (int)m_data.rects.size(); ++i) {
            if (m_data.rects[(size_t)i].parentUid == curUid && descSet.insert(i).second) {
                q.push_back(i);
            }
        }
    }

    for (int a : ancSet) if (!selSet.count(a)) outAncestors.push_back(a);
    for (int d : descSet) if (!selSet.count(d)) outDescendants.push_back(d);
}

void InkLevelEditor::SelectFamily(int rawIdx) {
    if (rawIdx < 0 || rawIdx >= (int)m_data.rects.size()) return;
    SelectSingle(rawIdx);
    std::vector<int> anc, desc;
    CollectRelatedBindings(anc, desc);
    for (int a : anc) if (!IsSelected(a)) m_selectedIndices.push_back(a);
    for (int d : desc) if (!IsSelected(d)) m_selectedIndices.push_back(d);
    SyncSelectedIdx();
}

void InkLevelEditor::GetRelatedBindingCountsForTest(int& outAncestors, int& outDescendants) const {
    std::vector<int> anc, desc;
    CollectRelatedBindings(anc, desc);
    outAncestors = (int)anc.size();
    outDescendants = (int)desc.size();
}

bool InkLevelEditor::SetSelectedParamsForTest(float p1, float p2, float orbitPhase, World& world) {
    if (m_selectedIdx < 0 || m_selectedIdx >= (int)m_data.rects.size()) return false;
    PushUndo();
    auto& r = m_data.rects[(size_t)m_selectedIdx];
    r.param1 = p1; r.param2 = p2; r.orbitPhase = orbitPhase;
    m_dirty = true;
    RebuildPreview(world);
    return true;
}

bool InkLevelEditor::SetSelectedTrackForTest(float velX, float durX, float pauseX,
                                             float velY, float durY, float pauseY, World& world) {
    if (m_selectedIdx < 0 || m_selectedIdx >= (int)m_data.rects.size()) return false;
    PushUndo();
    auto& r = m_data.rects[(size_t)m_selectedIdx];
    r.moveVelX = velX; r.moveDurationX = std::max(0.0f, durX); r.movePauseX = std::max(0.0f, pauseX);
    r.moveVelY = velY; r.moveDurationY = std::max(0.0f, durY); r.movePauseY = std::max(0.0f, pauseY);
    AlignLinearMoveDirs(r);
    m_dirty = true;
    RebuildPreview(world);
    return true;
}

bool InkLevelEditor::SetSelectedOrbitForTest(float radius, float speed, float phase, World& world) {
    if (m_selectedIdx < 0 || m_selectedIdx >= (int)m_data.rects.size()) return false;
    PushUndo();
    auto& r = m_data.rects[(size_t)m_selectedIdx];
    r.orbitRadius = std::max(0.0f, radius);
    r.orbitSpeed = speed;
    r.orbitPhase = phase;
    m_dirty = true;
    RebuildPreview(world);
    return true;
}

bool InkLevelEditor::SetSelectedVisualForTest(int layer, bool passable, int rCol, int gCol, int bCol, int aCol, World& world) {
    if (m_selectedIdx < 0 || m_selectedIdx >= (int)m_data.rects.size()) return false;
    PushUndo();
    auto& r = m_data.rects[(size_t)m_selectedIdx];
    r.layer = std::max(0, std::min(12, layer));
    r.isPassable = passable ? 1 : 0;
    r.colorR = std::max(0, std::min(255, rCol));
    r.colorG = std::max(0, std::min(255, gCol));
    r.colorB = std::max(0, std::min(255, bCol));
    r.colorA = std::max(0, std::min(255, aCol));
    m_dirty = true;
    RebuildPreview(world);
    return true;
}

void InkLevelEditor::SetZoom(float z) {
    m_zoom = std::max(kMinInkZoom, std::min(kMaxInkZoom, z));
}

void InkLevelEditor::ZoomAtScreenPos(float factor, float screenX, float screenY) {
    float oldZ = m_zoom;
    float newZ = std::max(kMinInkZoom, std::min(kMaxInkZoom, oldZ * factor));
    if (std::fabs(newZ - oldZ) < 0.0005f) return;
    float wx = m_camX + screenX / oldZ;
    float wy = m_camY + screenY / oldZ;
    m_zoom = newZ;
    m_camX = wx - screenX / newZ;
    m_camY = wy - screenY / newZ;
}

void InkLevelEditor::CancelActiveGesture() {
    m_panning = false;
    m_draggingObj = false;
    m_dragUndoPushed = false;
    m_boxSelecting = false;
    m_painting = false;
    m_paintUndoPushed = false;
    m_pickingParent = false;
}

void InkLevelEditor::SetManagedDir(const std::string& dir) {
    m_managedDir = dir;
    WinPlatform::EnsureDirectoryTree(m_managedDir);
    RefreshLibrary();
}

std::string InkLevelEditor::SanitizeFileStem(const std::string& raw) const {
    std::string out;
    for (unsigned char c : raw) {
        if (c < 32 || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' ||
            c == '"' || c == '<' || c == '>' || c == '|') {
            continue;
        }
        out.push_back((char)c);
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    if (out.empty()) out = "ink_level";
    if (out.size() > 40) out.resize(40);
    return out;
}

std::string InkLevelEditor::MakeUniqueManagedPath(const std::string& baseStem) const {
    std::string stem = SanitizeFileStem(baseStem);
    std::string candidate = m_managedDir + "/" + stem + ".mdink";
    if (GetFileAttributesA(candidate.c_str()) == INVALID_FILE_ATTRIBUTES) return candidate;
    for (int i = 2; i < 999; ++i) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "_%d.mdink", i);
        candidate = m_managedDir + "/" + stem + buf;
        if (GetFileAttributesA(candidate.c_str()) == INVALID_FILE_ATTRIBUTES) return candidate;
    }
    return candidate;
}

bool InkLevelEditor::IsPathInsideManagedDir(const std::string& path) const {
    if (m_managedDir.empty() || path.empty()) return false;
    auto norm = [](std::string s) {
        for (char& ch : s) {
            if (ch == '/') ch = '\\';
            ch = (char)std::tolower((unsigned char)ch);
        }
        while (!s.empty() && s.back() == '\\') s.pop_back();
        return s;
    };
    std::string dir = norm(m_managedDir) + "\\";
    std::string p = norm(path);
    return p.rfind(dir, 0) == 0;
}

std::string InkLevelEditor::GetCurrentLevelDisplayName() const {
    if (!m_currentManagedFile.empty()) {
        size_t sl = m_currentManagedFile.find_last_of("/\\");
        std::string fn = (sl == std::string::npos) ? m_currentManagedFile : m_currentManagedFile.substr(sl + 1);
        size_t dot = fn.find_last_of('.');
        return (dot == std::string::npos) ? fn : fn.substr(0, dot);
    }
    if (m_sourceStageId >= 0 && m_sourceStageId < InkStageBuilder::GetStageCount()) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "S%d_RMX", m_sourceStageId + 1);
        return buf;
    }
    return Loc::L("UNTITLED", "未命名");
}

void InkLevelEditor::RefreshLibrary() {
    m_library.clear();
    if (m_managedDir.empty()) return;
    WinPlatform::EnsureDirectoryTree(m_managedDir);
    std::string search = m_managedDir + "\\*.mdink";
    WIN32_FIND_DATAA fd{};
    HANDLE h = FindFirstFileA(search.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            std::string fn = fd.cFileName;
            std::string full = m_managedDir + "/" + fn;
            LevelFileData tmp;
            if (!LevelLoader::LoadLevelFromPath(full, 9001, tmp) || !tmp.valid) continue;
            InkManagedLevelEntry e;
            e.fileName = fn;
            e.fullPath = full;
            size_t dot = fn.find_last_of('.');
            e.name = (dot == std::string::npos) ? fn : fn.substr(0, dot);
            if (ReadFooterInt(tmp.footer, kInkFooterMagicOff) == kInkFooterMagic) {
                e.mood = std::max(0, std::min(kMoodCount - 1, ReadFooterInt(tmp.footer, kInkFooterMoodOff)));
                e.bgIdx = std::max(0, std::min(kBgCount - 1, ReadFooterInt(tmp.footer, kInkFooterBgOff)));
            }
            e.objectCount = (int)tmp.rects.size();
            for (const auto& r : tmp.rects) {
                if (r.typeId == 57) e.pearls++;
                else if (r.typeId == 58) e.hasExitGate = true;
                else if (r.typeId == InkTid::kCheckpoint) e.checkpoints++;
            }
            ULARGE_INTEGER uli{};
            uli.LowPart = fd.ftLastWriteTime.dwLowDateTime;
            uli.HighPart = fd.ftLastWriteTime.dwHighDateTime;
            e.writeTime = (uint64_t)uli.QuadPart;
            m_library.push_back(std::move(e));
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    std::sort(m_library.begin(), m_library.end(), [](const InkManagedLevelEntry& a, const InkManagedLevelEntry& b) {
        if (a.writeTime != b.writeTime) return a.writeTime > b.writeTime;
        return a.name < b.name;
    });
    if (m_libCursor >= (int)m_library.size()) m_libCursor = std::max(0, (int)m_library.size() - 1);
    EnsureLibCursorVisible();
}

void InkLevelEditor::EnsureLibCursorVisible() {
    constexpr int kRows = 7;
    if (m_libCursor < m_libScroll) m_libScroll = m_libCursor;
    if (m_libCursor >= m_libScroll + kRows) m_libScroll = m_libCursor - kRows + 1;
    int maxScroll = std::max(0, (int)m_library.size() - kRows);
    m_libScroll = std::max(0, std::min(maxScroll, m_libScroll));
}

bool InkLevelEditor::SaveToFile(const std::string& path) {
    if (path.empty()) return false;
    EnsureFooterDefaults();
    if (!LevelLoader::SaveLevelToPath(path, m_data)) {
        SetStatus(Loc::L("SAVE FAILED", "保存失败"));
        return false;
    }
    m_currentFilePath = path;
    if (IsPathInsideManagedDir(path)) m_currentManagedFile = path;
    m_dirty = false;
    SetStatus(std::string(Loc::L("SAVED: ", "已保存: ")) + GetCurrentLevelDisplayName());
    return true;
}

bool InkLevelEditor::SaveCurrentToLibrary() {
    if (m_managedDir.empty()) return false;
    WinPlatform::EnsureDirectoryTree(m_managedDir);
    std::string target = m_currentManagedFile;
    if (target.empty() || !IsPathInsideManagedDir(target)) {
        std::string stem = (m_sourceStageId >= 0) ? ("ink_stage" + std::to_string(m_sourceStageId + 1) + "_rmx") : "ink_level";
        target = MakeUniqueManagedPath(stem);
    }
    bool ok = SaveToFile(target);
    if (ok) {
        RefreshLibrary();
        for (int i = 0; i < (int)m_library.size(); ++i) {
            if (m_library[(size_t)i].fullPath == target) { m_libCursor = i; EnsureLibCursorVisible(); break; }
        }
    }
    return ok;
}

bool InkLevelEditor::LoadFromFile(const std::string& path, World& world) {
    LevelFileData loaded;
    if (!LevelLoader::LoadLevelFromPath(path, 9001, loaded) || !loaded.valid) {
        SetStatus(Loc::L("LOAD FAILED", "加载失败"));
        return false;
    }
    PushUndo();
    m_data = std::move(loaded);
    ReadInkMetaFromFooter();
    m_currentFilePath = path;
    m_currentManagedFile = IsPathInsideManagedDir(path) ? path : std::string();
    m_dirty = false;
    ClearSelection();
    m_camX = (float)ReadFooterInt(m_data.footer, 56) - 180.0f;
    m_camY = (float)ReadFooterInt(m_data.footer, 60) - 200.0f;
    RebuildPreview(world);
    SetStatus(std::string(Loc::L("LOADED: ", "已加载: ")) + GetCurrentLevelDisplayName());
    return true;
}

bool InkLevelEditor::LoadManagedLevel(int index, World& world) {
    if (index < 0 || index >= (int)m_library.size()) return false;
    std::string p = m_library[(size_t)index].fullPath;
    bool ok = LoadFromFile(p, world);
    if (ok) { m_libCursor = index; EnsureLibCursorVisible(); }
    return ok;
}

bool InkLevelEditor::ImportExternalFile(const std::string& srcPath, World& world, std::string* outManagedPath) {
    LevelFileData loaded;
    if (!LevelLoader::LoadLevelFromPath(srcPath, 9001, loaded) || !loaded.valid) {
        SetStatus(Loc::L("INVALID .MDINK FILE", "无效的 .mdink 关卡文件"));
        return false;
    }
    size_t sl = srcPath.find_last_of("/\\");
    std::string fn = (sl == std::string::npos) ? srcPath : srcPath.substr(sl + 1);
    size_t dot = fn.find_last_of('.');
    std::string stem = (dot == std::string::npos) ? fn : fn.substr(0, dot);
    std::string dst = MakeUniqueManagedPath(stem);
    if (!LevelLoader::SaveLevelToPath(dst, loaded)) {
        SetStatus(Loc::L("IMPORT FAILED", "导入失败"));
        return false;
    }
    if (outManagedPath) *outManagedPath = dst;
    RefreshLibrary();
    return LoadFromFile(dst, world);
}

bool InkLevelEditor::ExportExternalFile(const std::string& dstPath) {
    if (dstPath.empty()) return false;
    EnsureFooterDefaults();
    bool ok = LevelLoader::SaveLevelToPath(dstPath, m_data);
    SetStatus(ok ? Loc::L("EXPORTED", "已导出关卡文件") : Loc::L("EXPORT FAILED", "导出失败"));
    return ok;
}

bool InkLevelEditor::RenameLibraryEntry(int index, const std::string& newName) {
    if (index < 0 || index >= (int)m_library.size()) return false;
    std::string stem = SanitizeFileStem(newName);
    std::string oldPath = m_library[(size_t)index].fullPath;
    std::string newPath = m_managedDir + "/" + stem + ".mdink";
    if (_stricmp(oldPath.c_str(), newPath.c_str()) != 0 &&
        GetFileAttributesA(newPath.c_str()) != INVALID_FILE_ATTRIBUTES) {
        newPath = MakeUniqueManagedPath(stem);
    }
    if (!MoveFileExA(oldPath.c_str(), newPath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        SetStatus(Loc::L("RENAME FAILED", "重命名失败"));
        return false;
    }
    if (m_currentManagedFile == oldPath) {
        m_currentManagedFile = newPath;
        m_currentFilePath = newPath;
    }
    RefreshLibrary();
    SetStatus(Loc::L("RENAMED", "已重命名"));
    return true;
}

bool InkLevelEditor::CloneLibraryEntry(int index) {
    if (index < 0 || index >= (int)m_library.size()) return false;
    const auto& src = m_library[(size_t)index];
    std::string dst = MakeUniqueManagedPath(src.name + "_copy");
    if (!CopyFileA(src.fullPath.c_str(), dst.c_str(), TRUE)) {
        SetStatus(Loc::L("CLONE FAILED", "克隆失败"));
        return false;
    }
    RefreshLibrary();
    SetStatus(Loc::L("CLONED IN LIBRARY", "已在关卡库中克隆"));
    return true;
}

bool InkLevelEditor::DeleteLibraryEntry(int index) {
    if (index < 0 || index >= (int)m_library.size()) return false;
    std::string p = m_library[(size_t)index].fullPath;
    if (!DeleteFileA(p.c_str())) {
        SetStatus(Loc::L("DELETE FAILED", "删除失败"));
        return false;
    }
    if (m_currentManagedFile == p) m_currentManagedFile.clear();
    RefreshLibrary();
    SetStatus(Loc::L("DELETED FROM LIBRARY", "已从关卡库删除"));
    return true;
}

bool InkLevelEditor::LoadOfficialInkStage(int stageId, World& world) {
    if (stageId < 0 || stageId >= InkStageBuilder::GetStageCount()) return false;
    LevelFileData data;
    if (!InkStageBuilder::BuildStage(stageId, data)) return false;
    const InkStageMeta& meta = InkStageBuilder::GetStageMeta(stageId);
    PushUndo();
    m_data = std::move(data);
    m_mood = std::max(0, std::min(kMoodCount - 1, meta.mood));
    m_bgIdx = std::max(0, std::min(kBgCount - 1, meta.bgIdx));
    m_sourceStageId = stageId;
    m_currentManagedFile.clear();
    m_currentFilePath.clear();
    m_dirty = true;
    WriteInkMetaToFooter();
    ClearSelection();
    m_camX = (float)ReadFooterInt(m_data.footer, 56) - 180.0f;
    m_camY = (float)ReadFooterInt(m_data.footer, 60) - 210.0f;
    m_zoom = kDefaultInkZoom;
    RebuildPreview(world);
    SetStatus(std::string(Loc::L("TEMPLATE: ", "已载入模板: ")) + Loc::L(meta.nameEn, meta.nameZh));
    return true;
}

const InkLevelEditor::StageTemplateInfo& InkLevelEditor::GetOrReadStageTemplateInfo(int stageId) {
    auto it = m_tmplCache.find(stageId);
    if (it != m_tmplCache.end()) return it->second;
    StageTemplateInfo info;
    LevelFileData data;
    if (InkStageBuilder::BuildStage(stageId, data)) {
        info.objectCount = (int)data.rects.size();
        for (const auto& r : data.rects) {
            if (r.typeId == 57) info.pearls++;
            else if (r.typeId == InkTid::kCheckpoint) info.checkpoints++;
            else if (r.typeId == 58) info.hasExit = true;
        }
        info.loaded = true;
    }
    auto res = m_tmplCache.emplace(stageId, info);
    return res.first->second;
}

void InkLevelEditor::SetLibraryOpen(bool open) {
    m_libraryOpen = open;
    if (open) {
        m_templateOpen = false;
        m_scenePickerOpen = false;
        m_renaming = false;
        m_confirmDeleteIdx = -1;
        RefreshLibrary();
        CancelActiveGesture();
    }
}

void InkLevelEditor::SetTemplateOpen(bool open) {
    m_templateOpen = open;
    if (open) {
        m_libraryOpen = false;
        m_scenePickerOpen = false;
        CancelActiveGesture();
    }
}

void InkLevelEditor::SetScenePickerOpen(bool open) {
    m_scenePickerOpen = open;
    if (open) {
        m_libraryOpen = false;
        m_templateOpen = false;
        CancelActiveGesture();
    }
}

void InkLevelEditor::SelectTemplateForPreview(int stageSlot) {
    const int total = 1 + InkStageBuilder::GetStageCount();
    m_tmplCursor = std::max(0, std::min(total - 1, stageSlot));
    m_tmplPage = m_tmplCursor / 9;
}

void InkLevelEditor::StepSelectedParam(int which, float dir, World& world) {
    if (m_selectedIdx < 0 || m_selectedIdx >= (int)m_data.rects.size()) return;
    auto& r = m_data.rects[(size_t)m_selectedIdx];
    const char* lbl = "";
    float step = 0.0f, vmin = 0.0f, vmax = 0.0f;
    GetParamMeta(r.typeId, which, lbl, step, vmin, vmax);
    if (!lbl || lbl[0] == '\0') return;
    PushUndo();
    float& field = (which == 0) ? r.param1 : ((which == 1) ? r.param2 : r.orbitPhase);
    float mul = WinPlatform::IsKeyDown(VK_SHIFT) ? 5.0f : 1.0f;
    field = std::max(vmin, std::min(vmax, field + dir * step * mul));
    m_dirty = true;
    RebuildPreview(world);
}

void InkLevelEditor::StepSelectedTrackField(int fieldIdx, float dir, World& world) {
    if (m_selectedIdx < 0 || m_selectedIdx >= (int)m_data.rects.size()) return;
    auto& r = m_data.rects[(size_t)m_selectedIdx];
    PushUndo();
    float mul = WinPlatform::IsKeyDown(VK_SHIFT) ? 4.0f : 1.0f;
    switch (fieldIdx) {
        case 0: r.moveVelX = std::max(-400.0f, std::min(400.0f, r.moveVelX + dir * 15.0f * mul)); break;
        case 1: r.moveDurationX = std::max(0.0f, std::min(15.0f, r.moveDurationX + dir * 0.25f * mul)); break;
        case 2: r.movePauseX = std::max(0.0f, std::min(5.0f, r.movePauseX + dir * 0.10f * mul)); break;
        case 3: r.moveVelY = std::max(-400.0f, std::min(400.0f, r.moveVelY + dir * 15.0f * mul)); break;
        case 4: r.moveDurationY = std::max(0.0f, std::min(15.0f, r.moveDurationY + dir * 0.25f * mul)); break;
        case 5: r.movePauseY = std::max(0.0f, std::min(5.0f, r.movePauseY + dir * 0.10f * mul)); break;
        case 6:
            r.orbitRadius = std::max(0.0f, std::min(320.0f, r.orbitRadius + dir * 10.0f * mul));
            if (dir > 0.0f && r.orbitRadius > 0.5f && std::fabs(r.orbitSpeed) < 0.1f) {
                r.orbitSpeed = 30.0f;
            }
            break;
        case 7: r.orbitSpeed = std::max(-200.0f, std::min(200.0f, r.orbitSpeed + dir * 5.0f * mul)); break;
        case 8: r.orbitPhase = std::fmod(r.orbitPhase + dir * 0.314159f + 6.283185f, 6.283185f); break;
        default: break;
    }
    AlignLinearMoveDirs(r);
    m_dirty = true;
    RebuildPreview(world);
}

void InkLevelEditor::UpdateTopToolbar(float mx, float my, bool clicked, World& world, bool& outPlaytest, bool& outBackToHub) {
    if (!clicked) return;
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float ox = (baseW - 480.0f) * 0.5f;
    float bx = ox + 2.0f;
    for (int i = 0; i < 11; ++i) {
        if (PointInRect(mx, my, bx, 1.0f, kTopBtnW[i], kToolbarH - 2.0f)) {
            switch (i) {
                case 0: outBackToHub = true; return;
                case 1: m_toolMode = (m_toolMode == 0) ? 1 : 0; m_pickingParent = false; return;
                case 2:
                    if (m_gridSize == 20) m_gridSize = 10;
                    else if (m_gridSize == 10) m_gridSize = 5;
                    else if (m_gridSize == 5) m_gridSize = 40;
                    else if (m_gridSize == 40) m_gridSize = 0;
                    else m_gridSize = 20;
                    return;
                case 3: SetScenePickerOpen(true); return;
                case 4: Undo(world); return;
                case 5: Redo(world); return;
                case 6:
                    if (m_confirmClearTimer > 0.0f) { m_confirmClearTimer = 0.0f; ClearCanvas(world); }
                    else { m_confirmClearTimer = 2.6f; SetStatus(Loc::L("CLICK CLEAR AGAIN", "再次点击确认清空")); }
                    return;
                case 7: SetTemplateOpen(true); return;
                case 8: SetLibraryOpen(true); return;
                case 9: SaveCurrentToLibrary(); return;
                case 10:
                    m_hasPlaytestSpawnOverride = false;
                    outPlaytest = true;
                    return;
                default: break;
            }
        }
        bx += kTopBtnW[i] + TopBtnGapAfter(i);
    }
}

void InkLevelEditor::UpdatePaletteBar(float mx, float my, bool clicked) {
    if (!clicked) return;
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float ox = (baseW - 480.0f) * 0.5f;
    for (int t = 0; t < kTabCount; ++t) {
        if (PointInRect(mx, my, ox + 4.0f + (float)t * 62.0f, kPaletteTopY + 1.0f, 59.0f, 15.0f)) {
            m_activeTab = t;
            m_palettePage = 0;
            m_activeItem = 0;
            m_toolMode = 0;
            return;
        }
    }
    int total = GetPaletteItemCount(m_activeTab);
    int maxPage = std::max(0, (total - 1) / kPalettePerPage);
    if (PointInRect(mx, my, ox + 3.0f, kPaletteTopY + 19.0f, 18.0f, 34.0f)) {
        m_palettePage = (m_palettePage > 0) ? (m_palettePage - 1) : maxPage;
        return;
    }
    if (PointInRect(mx, my, ox + 459.0f, kPaletteTopY + 19.0f, 18.0f, 34.0f)) {
        m_palettePage = (m_palettePage < maxPage) ? (m_palettePage + 1) : 0;
        return;
    }
    int startIdx = m_palettePage * kPalettePerPage;
    for (int slot = 0; slot < kPalettePerPage && (startIdx + slot) < total; ++slot) {
        float sx = ox + 24.0f + (float)slot * 43.2f;
        if (PointInRect(mx, my, sx, kPaletteTopY + 19.0f, 41.2f, 34.0f)) {
            m_activeItem = startIdx + slot;
            m_toolMode = 0;
            m_pickingParent = false;
            return;
        }
    }
}

void InkLevelEditor::UpdateInspector(float mx, float my, bool clicked, World& world) {
    if (!clicked) return;
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float ix = baseW - kInspW - 2.0f;
    const float iy = kToolbarH + 1.0f;

    if (m_selectedIndices.empty()) {
        // Level Target Times steppers
        auto hitTimeRow = [&](float ry, int off) {
            if (PointInRect(mx, my, ix + 98.0f, ry, 28.0f, 14.0f)) {
                PushUndo();
                float v = std::max(1.0f, ReadFooterFloat(m_data.footer, (size_t)off) - 1.0f);
                WriteFooterFloat(m_data.footer, (size_t)off, v);
                m_dirty = true;
            } else if (PointInRect(mx, my, ix + 128.0f, ry, 28.0f, 14.0f)) {
                PushUndo();
                float v = std::min(600.0f, ReadFooterFloat(m_data.footer, (size_t)off) + 1.0f);
                WriteFooterFloat(m_data.footer, (size_t)off, v);
                m_dirty = true;
            }
        };
        hitTimeRow(iy + 64.0f, 160);
        hitTimeRow(iy + 82.0f, 164);
        hitTimeRow(iy + 100.0f, 168);
        if (PointInRect(mx, my, ix + 8.0f, iy + 132.0f, kInspW - 16.0f, 18.0f)) {
            SetScenePickerOpen(true);
        } else if (PointInRect(mx, my, ix + 8.0f, iy + 154.0f, kInspW - 16.0f, 18.0f)) {
            SetTemplateOpen(true);
        }
        return;
    }

    if (m_selectedIndices.size() > 1) {
        if (PointInRect(mx, my, ix + 8.0f, iy + 40.0f, 70.0f, 20.0f)) CloneSelected(world);
        else if (PointInRect(mx, my, ix + 84.0f, iy + 40.0f, 72.0f, 20.0f)) FlipSelected(world);
        else if (PointInRect(mx, my, ix + 8.0f, iy + 64.0f, 70.0f, 20.0f)) ApplyAlignSelected(true, world);
        else if (PointInRect(mx, my, ix + 84.0f, iy + 64.0f, 72.0f, 20.0f)) ApplyAlignSelected(false, world);
        else if (PointInRect(mx, my, ix + 8.0f, iy + 88.0f, 70.0f, 20.0f)) RotateSelected(world);
        else if (PointInRect(mx, my, ix + 84.0f, iy + 88.0f, 72.0f, 20.0f)) DeleteSelected(world);
        else if (PointInRect(mx, my, ix + 8.0f, iy + 114.0f, 148.0f, 18.0f)) ClearSelection();
        return;
    }

    // Single selection inspector tabs
    for (int t = 0; t < 3; ++t) {
        if (PointInRect(mx, my, ix + 6.0f + (float)t * 51.0f, iy + 20.0f, 49.0f, 16.0f)) {
            m_inspTab = t;
            m_pickingParent = false;
            return;
        }
    }

    // Quick action bottom bar
    const float qy = iy + kInspH - 23.0f;
    if (PointInRect(mx, my, ix + 6.0f, qy, 36.0f, 18.0f)) { FlipSelected(world); return; }
    if (PointInRect(mx, my, ix + 44.0f, qy, 36.0f, 18.0f)) { RotateSelected(world); return; }
    if (PointInRect(mx, my, ix + 82.0f, qy, 38.0f, 18.0f)) { CloneSelected(world); return; }
    if (PointInRect(mx, my, ix + 122.0f, qy, 36.0f, 18.0f)) { DeleteSelected(world); return; }

    auto& r = m_data.rects[(size_t)m_selectedIdx];
    const float bodyY = iy + 40.0f;
    if (m_inspTab == 0) {
        // W / H steppers
        float step = WinPlatform::IsKeyDown(VK_SHIFT) ? 20.0f : 10.0f;
        if (PointInRect(mx, my, ix + 104.0f, bodyY, 24.0f, 14.0f)) ResizeSelected(-step, 0.0f, world);
        else if (PointInRect(mx, my, ix + 132.0f, bodyY, 24.0f, 14.0f)) ResizeSelected(step, 0.0f, world);
        else if (PointInRect(mx, my, ix + 104.0f, bodyY + 18.0f, 24.0f, 14.0f)) ResizeSelected(0.0f, -step, world);
        else if (PointInRect(mx, my, ix + 132.0f, bodyY + 18.0f, 24.0f, 14.0f)) ResizeSelected(0.0f, step, world);
        else if (PointInRect(mx, my, ix + 6.0f, bodyY + 38.0f, 48.0f, 15.0f)) FlipSelected(world);
        else if (PointInRect(mx, my, ix + 58.0f, bodyY + 38.0f, 48.0f, 15.0f)) { PushUndo(); r.flipY = r.flipY ? 0 : 1; m_dirty = true; RebuildPreview(world); }
        else if (PointInRect(mx, my, ix + 110.0f, bodyY + 38.0f, 46.0f, 15.0f)) RotateSelected(world);
        else {
            for (int p = 0; p < 3; ++p) {
                float py = bodyY + 66.0f + (float)p * 32.0f;
                if (PointInRect(mx, my, ix + 104.0f, py + 12.0f, 24.0f, 14.0f)) { StepSelectedParam(p, -1.0f, world); return; }
                if (PointInRect(mx, my, ix + 132.0f, py + 12.0f, 24.0f, 14.0f)) { StepSelectedParam(p, 1.0f, world); return; }
            }
        }
    } else if (m_inspTab == 1) {
        // Linear Track (0..5) + Orbit (6..8) + Parent buttons
        for (int f = 0; f < 9; ++f) {
            float ry = bodyY + (float)f * 15.5f;
            if (PointInRect(mx, my, ix + 114.0f, ry, 20.0f, 13.0f)) { StepSelectedTrackField(f, -1.0f, world); return; }
            if (PointInRect(mx, my, ix + 137.0f, ry, 20.0f, 13.0f)) { StepSelectedTrackField(f, 1.0f, world); return; }
        }
        float py = bodyY + 146.0f;
        if (PointInRect(mx, my, ix + 6.0f, py, 50.0f, 16.0f)) {
            m_pickingParent = !m_pickingParent;
            SetStatus(m_pickingParent ? Loc::L("CLICK PARENT ON CANVAS", "请在画布上点击父对象") : Loc::L("CANCELLED", "已取消"));
        } else if (PointInRect(mx, my, ix + 59.0f, py, 48.0f, 16.0f)) {
            UnlinkParent(m_selectedIdx, world);
        } else if (PointInRect(mx, my, ix + 110.0f, py, 46.0f, 16.0f)) {
            SelectFamily(m_selectedIdx);
        }
    } else {
        // Visual tab: Layer, Solid/Passable, Tint presets, Alpha
        if (PointInRect(mx, my, ix + 104.0f, bodyY, 24.0f, 14.0f)) {
            PushUndo(); r.layer = std::max(0, r.layer - 1); m_dirty = true; RebuildPreview(world);
        } else if (PointInRect(mx, my, ix + 132.0f, bodyY, 24.0f, 14.0f)) {
            PushUndo(); r.layer = std::min(12, r.layer + 1); m_dirty = true; RebuildPreview(world);
        } else if (PointInRect(mx, my, ix + 6.0f, bodyY + 22.0f, 150.0f, 18.0f)) {
            PushUndo(); r.isPassable = r.isPassable ? 0 : 1; m_dirty = true; RebuildPreview(world);
        } else if (PointInRect(mx, my, ix + 104.0f, bodyY + 48.0f, 24.0f, 14.0f)) {
            PushUndo(); r.colorA = std::max(25, r.colorA - 25); m_dirty = true; RebuildPreview(world);
        } else if (PointInRect(mx, my, ix + 132.0f, bodyY + 48.0f, 24.0f, 14.0f)) {
            PushUndo(); r.colorA = std::min(255, r.colorA + 25); m_dirty = true; RebuildPreview(world);
        } else {
            for (int i = 0; i < 6; ++i) {
                float cx = ix + 6.0f + (float)(i % 3) * 51.0f;
                float cy = bodyY + 80.0f + (float)(i / 3) * 20.0f;
                if (PointInRect(mx, my, cx, cy, 48.0f, 17.0f)) {
                    PushUndo();
                    r.colorR = kTintPresets[i].r;
                    r.colorG = kTintPresets[i].g;
                    r.colorB = kTintPresets[i].b;
                    m_dirty = true;
                    RebuildPreview(world);
                    return;
                }
            }
        }
    }
}

void InkLevelEditor::UpdateLibraryModal(float dt, World& world, bool& outPlaytest) {
    if (m_confirmDeleteTimer > 0.0f) m_confirmDeleteTimer = std::max(0.0f, m_confirmDeleteTimer - dt);
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float mx0 = (baseW - 404.0f) * 0.5f;
    const float my0 = (baseH - 250.0f) * 0.5f;

    if (m_renaming) {
        std::string typed = WinPlatform::PopTypedText();
        for (unsigned char c : typed) {
            if (c >= 32 && c < 127 && m_renameBuf.size() < 36) m_renameBuf.push_back((char)c);
        }
        if (WinPlatform::WasKeyPressed(VK_BACK) && !m_renameBuf.empty()) m_renameBuf.pop_back();
        if (WinPlatform::WasKeyPressed(VK_RETURN)) {
            RenameLibraryEntry(m_renameIdx, m_renameBuf);
            m_renaming = false;
        } else if (WinPlatform::WasKeyPressed(VK_ESCAPE)) {
            m_renaming = false;
        }
        return;
    }

    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    bool clicked = WinPlatform::WasMousePressed(0);
    float wheel = WinPlatform::GetMouseWheelDelta();

    if (WinPlatform::WasKeyPressed(VK_ESCAPE)) { SetLibraryOpen(false); return; }
    if (!m_library.empty()) {
        if (WinPlatform::WasKeyPressed(VK_DOWN) || wheel < -0.1f) { m_libCursor = std::min((int)m_library.size() - 1, m_libCursor + 1); EnsureLibCursorVisible(); }
        if (WinPlatform::WasKeyPressed(VK_UP) || wheel > 0.1f) { m_libCursor = std::max(0, m_libCursor - 1); EnsureLibCursorVisible(); }
        if (WinPlatform::WasKeyPressed(VK_RETURN)) {
            if (LoadManagedLevel(m_libCursor, world)) SetLibraryOpen(false);
            return;
        }
    }
    if (!clicked) return;
    if (PointInRect(mx, my, mx0 + 378.0f, my0 + 4.0f, 20.0f, 16.0f)) { SetLibraryOpen(false); return; }

    constexpr int kRows = 7;
    for (int vis = 0; vis < kRows && m_libScroll + vis < (int)m_library.size(); ++vis) {
        int idx = m_libScroll + vis;
        float ry = my0 + 28.0f + (float)vis * 24.0f;
        if (PointInRect(mx, my, mx0 + 10.0f, ry, 384.0f, 22.0f)) {
            double now = WinPlatform::GetTimeSeconds();
            if (m_lastLibClickIdx == idx && (now - m_lastLibClickTime) < 0.35) {
                if (LoadManagedLevel(idx, world)) SetLibraryOpen(false);
                return;
            }
            m_libCursor = idx;
            m_lastLibClickIdx = idx;
            m_lastLibClickTime = now;
            return;
        }
    }

    const float by = my0 + 204.0f;
    const float by2 = my0 + 226.0f;
    if (PointInRect(mx, my, mx0 + 10.0f, by, 72.0f, 18.0f)) { if (LoadManagedLevel(m_libCursor, world)) SetLibraryOpen(false); }
    else if (PointInRect(mx, my, mx0 + 86.0f, by, 72.0f, 18.0f)) {
        if (LoadManagedLevel(m_libCursor, world)) { SetLibraryOpen(false); m_hasPlaytestSpawnOverride = false; outPlaytest = true; }
    } else if (PointInRect(mx, my, mx0 + 162.0f, by, 72.0f, 18.0f)) { SaveCurrentToLibrary(); }
    else if (PointInRect(mx, my, mx0 + 238.0f, by, 72.0f, 18.0f)) { StartNewStarterWithUndo(world); SetLibraryOpen(false); }
    else if (PointInRect(mx, my, mx0 + 314.0f, by, 80.0f, 18.0f)) {
        if (!m_library.empty()) {
            m_renaming = true; m_renameIdx = m_libCursor;
            m_renameBuf = m_library[(size_t)m_libCursor].name;
            WinPlatform::PopTypedText();
        }
    } else if (PointInRect(mx, my, mx0 + 10.0f, by2, 72.0f, 18.0f)) { CloneLibraryEntry(m_libCursor); }
    else if (PointInRect(mx, my, mx0 + 86.0f, by2, 72.0f, 18.0f)) {
        if (m_confirmDeleteIdx == m_libCursor && m_confirmDeleteTimer > 0.0f) {
            DeleteLibraryEntry(m_libCursor); m_confirmDeleteIdx = -1;
        } else { m_confirmDeleteIdx = m_libCursor; m_confirmDeleteTimer = 2.6f; }
    } else if (PointInRect(mx, my, mx0 + 162.0f, by2, 72.0f, 18.0f)) {
        std::string src;
        if (WinPlatform::OpenFileDialog("Import Cyber-Ink Level", "Cyber-Ink Level (*.mdink)\0*.mdink\0All Files (*.*)\0*.*\0", src)) {
            if (ImportExternalFile(src, world)) SetLibraryOpen(false);
        }
    } else if (PointInRect(mx, my, mx0 + 238.0f, by2, 72.0f, 18.0f)) {
        std::string dst;
        if (WinPlatform::SaveFileDialog("Export Cyber-Ink Level", "Cyber-Ink Level (*.mdink)\0*.mdink\0All Files (*.*)\0*.*\0", "mdink", GetCurrentLevelDisplayName().c_str(), dst)) {
            ExportExternalFile(dst);
        }
    } else if (PointInRect(mx, my, mx0 + 314.0f, by2, 80.0f, 18.0f)) {
        SetLibraryOpen(false);
    }
}

void InkLevelEditor::UpdateTemplateModal(float dt, World& world, bool& outPlaytest) {
    (void)dt;
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float mx0 = (baseW - 432.0f) * 0.5f;
    const float my0 = (baseH - 254.0f) * 0.5f;
    const int total = 1 + InkStageBuilder::GetStageCount();
    const int maxPage = std::max(0, (total - 1) / 9);
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    bool clicked = WinPlatform::WasMousePressed(0);
    float wheel = WinPlatform::GetMouseWheelDelta();

    if (WinPlatform::WasKeyPressed(VK_ESCAPE)) { SetTemplateOpen(false); return; }
    if (WinPlatform::WasKeyPressed(VK_RIGHT)) { m_tmplCursor = (m_tmplCursor + 1) % total; m_tmplPage = m_tmplCursor / 9; }
    if (WinPlatform::WasKeyPressed(VK_LEFT)) { m_tmplCursor = (m_tmplCursor + total - 1) % total; m_tmplPage = m_tmplCursor / 9; }
    if (wheel < -0.1f && m_tmplPage < maxPage) m_tmplPage++;
    if (wheel > 0.1f && m_tmplPage > 0) m_tmplPage--;

    auto applyChoice = [&](bool autoPlay) {
        if (m_tmplCursor == 0) StartNewStarterWithUndo(world);
        else LoadOfficialInkStage(m_tmplCursor - 1, world);
        SetTemplateOpen(false);
        if (autoPlay) { m_hasPlaytestSpawnOverride = false; outPlaytest = true; }
    };

    if (WinPlatform::WasKeyPressed(VK_RETURN)) { applyChoice(false); return; }
    if (!clicked) return;
    if (PointInRect(mx, my, mx0 + 406.0f, my0 + 4.0f, 20.0f, 16.0f)) { SetTemplateOpen(false); return; }

    int start = m_tmplPage * 9;
    for (int slot = 0; slot < 9 && (start + slot) < total; ++slot) {
        int col = slot % 3, row = slot / 3;
        float cx = mx0 + 12.0f + (float)col * 138.0f;
        float cy = my0 + 28.0f + (float)row * 63.0f;
        if (PointInRect(mx, my, cx, cy, 132.0f, 58.0f)) {
            int idx = start + slot;
            double now = WinPlatform::GetTimeSeconds();
            if (m_lastTmplClickIdx == idx && (now - m_lastTmplClickTime) < 0.35) {
                m_tmplCursor = idx;
                applyChoice(false);
                return;
            }
            m_tmplCursor = idx;
            m_lastTmplClickIdx = idx;
            m_lastTmplClickTime = now;
            return;
        }
    }

    const float by = my0 + 224.0f;
    if (PointInRect(mx, my, mx0 + 12.0f, by, 38.0f, 20.0f)) { m_tmplPage = (m_tmplPage > 0) ? (m_tmplPage - 1) : maxPage; }
    else if (PointInRect(mx, my, mx0 + 54.0f, by, 38.0f, 20.0f)) { m_tmplPage = (m_tmplPage < maxPage) ? (m_tmplPage + 1) : 0; }
    else if (PointInRect(mx, my, mx0 + 150.0f, by, 96.0f, 20.0f)) { applyChoice(false); }
    else if (PointInRect(mx, my, mx0 + 252.0f, by, 96.0f, 20.0f)) { applyChoice(true); }
    else if (PointInRect(mx, my, mx0 + 354.0f, by, 66.0f, 20.0f)) { SetTemplateOpen(false); }
}

void InkLevelEditor::UpdateSceneModal(float dt, World& world) {
    (void)dt;
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float mx0 = (baseW - 436.0f) * 0.5f;
    const float my0 = (baseH - 264.0f) * 0.5f;
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    bool clicked = WinPlatform::WasMousePressed(0);
    if (WinPlatform::WasKeyPressed(VK_ESCAPE)) { SetScenePickerOpen(false); return; }
    if (!clicked) return;

    if (PointInRect(mx, my, mx0 + 410.0f, my0 + 4.0f, 20.0f, 16.0f)) { SetScenePickerOpen(false); return; }
    if (PointInRect(mx, my, mx0 + 298.0f, my0 + 4.0f, 106.0f, 16.0f)) { m_syncMoodWithBg = !m_syncMoodWithBg; return; }

    for (int i = 0; i < kMoodCount; ++i) {
        int col = i % 7, row = i / 7;
        float x = mx0 + 10.0f + (float)col * 59.5f;
        float y = my0 + 24.0f + (float)row * 18.0f;
        if (PointInRect(mx, my, x, y, 57.0f, 16.0f)) {
            int nextBg = m_syncMoodWithBg ? kMoods[i].defaultBg : m_bgIdx;
            SetScene(i, nextBg, world);
            return;
        }
    }
    for (int i = 0; i < kBgCount; ++i) {
        int col = i % 5, row = i / 5;
        float x = mx0 + 10.0f + (float)col * 84.0f;
        float y = my0 + 64.0f + (float)row * 41.0f;
        if (PointInRect(mx, my, x, y, 80.0f, 38.0f)) {
            int nextMood = m_syncMoodWithBg ? kBgs[i].recMood : m_mood;
            SetScene(nextMood, i, world);
            return;
        }
    }
    if (PointInRect(mx, my, mx0 + 344.0f, my0 + 236.0f, 80.0f, 18.0f)) {
        SetScenePickerOpen(false);
    }
}

void InkLevelEditor::Update(float dt, World& world, bool& outPlaytest, bool& outBackToHub) {
    outPlaytest = false;
    outBackToHub = false;
    m_animTime += dt;
    if (m_statusTimer > 0.0f) m_statusTimer = std::max(0.0f, m_statusTimer - dt);
    if (m_confirmClearTimer > 0.0f) m_confirmClearTimer = std::max(0.0f, m_confirmClearTimer - dt);

    if (m_libraryOpen) { UpdateLibraryModal(dt, world, outPlaytest); return; }
    if (m_templateOpen) { UpdateTemplateModal(dt, world, outPlaytest); return; }
    if (m_scenePickerOpen) { UpdateSceneModal(dt, world); return; }

    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    bool lmbDown = WinPlatform::IsMouseDown(0);
    bool lmbPress = WinPlatform::WasMousePressed(0);
    bool rmbPress = WinPlatform::WasMousePressed(1);
    bool mmbDown = WinPlatform::IsMouseDown(2);
    bool mmbPress = WinPlatform::WasMousePressed(2);
    bool ctrl = WinPlatform::IsKeyDown(VK_CONTROL);
    bool shift = WinPlatform::IsKeyDown(VK_SHIFT);
    bool alt = WinPlatform::IsKeyDown(VK_MENU);
    bool space = WinPlatform::IsKeyDown(VK_SPACE);

    if (WinPlatform::WasKeyPressed(VK_F5)) {
        if (shift && my >= GetEffectiveTopY(baseH) && my < GetCanvasBottom() && mx < GetCanvasRight(baseW)) {
            m_hasPlaytestSpawnOverride = true;
            m_playtestSpawnX = m_camX + mx / m_zoom;
            m_playtestSpawnY = m_camY + my / m_zoom;
        } else {
            m_hasPlaytestSpawnOverride = false;
        }
        outPlaytest = true;
        return;
    }

    if (ctrl && WinPlatform::WasKeyPressed('Z')) { if (shift) Redo(world); else Undo(world); return; }
    if (ctrl && WinPlatform::WasKeyPressed('Y')) { Redo(world); return; }
    if (ctrl && WinPlatform::WasKeyPressed('S')) { SaveCurrentToLibrary(); return; }
    if (ctrl && WinPlatform::WasKeyPressed('A')) { SelectAll(); m_toolMode = 1; return; }
    if (ctrl && WinPlatform::WasKeyPressed('D')) { CloneSelected(world); return; }
    if (WinPlatform::WasKeyPressed(VK_TAB)) { m_toolMode = (m_toolMode == 0) ? 1 : 0; m_pickingParent = false; return; }
    if (WinPlatform::WasKeyPressed('F')) { FlipSelected(world); return; }
    if (WinPlatform::WasKeyPressed('R')) { RotateSelected(world); return; }
    if (WinPlatform::WasKeyPressed('C')) { CloneSelected(world); return; }
    if (WinPlatform::WasKeyPressed('G')) {
        m_gridSize = (m_gridSize == 20) ? 10 : (m_gridSize == 10 ? 5 : (m_gridSize == 5 ? 40 : (m_gridSize == 40 ? 0 : 20)));
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_DELETE) || WinPlatform::WasKeyPressed(VK_BACK)) { DeleteSelected(world); return; }
    if (WinPlatform::WasKeyPressed(VK_ESCAPE)) {
        if (m_pickingParent) { m_pickingParent = false; return; }
        if (!m_selectedIndices.empty()) { ClearSelection(); return; }
        outBackToHub = true;
        return;
    }

    // Smooth camera pan via WASD / Arrow keys
    float panSpd = (shift ? 620.0f : 340.0f) / std::max(0.30f, m_zoom);
    if (WinPlatform::IsKeyDown('A') || WinPlatform::IsKeyDown(VK_LEFT)) m_camX -= panSpd * dt;
    if (WinPlatform::IsKeyDown('D') || WinPlatform::IsKeyDown(VK_RIGHT)) m_camX += panSpd * dt;
    if (WinPlatform::IsKeyDown('W') || WinPlatform::IsKeyDown(VK_UP)) m_camY -= panSpd * dt;
    if (WinPlatform::IsKeyDown('S') || WinPlatform::IsKeyDown(VK_DOWN)) m_camY += panSpd * dt;

    // Toolbar, Palette, Inspector & Zoom pill routing
    if (my < kToolbarH) {
        UpdateTopToolbar(mx, my, lmbPress, world, outPlaytest, outBackToHub);
        return;
    }
    if (my >= kPaletteTopY) {
        UpdatePaletteBar(mx, my, lmbPress);
        return;
    }
    if (mx >= GetCanvasRight(baseW)) {
        UpdateInspector(mx, my, lmbPress, world);
        return;
    }
    // Zoom pill hit-zone bottom-left above palette
    if (PointInRect(mx, my, 4.0f, 244.0f, 68.0f, 16.0f) && lmbPress) {
        if (mx < 22.0f) ZoomAtScreenPos(1.0f / 1.15f, (GetCanvasRight(baseW)) * 0.5f, (kToolbarH + kPaletteTopY) * 0.5f);
        else if (mx > 54.0f) ZoomAtScreenPos(1.15f, (GetCanvasRight(baseW)) * 0.5f, (kToolbarH + kPaletteTopY) * 0.5f);
        else SetZoom(kDefaultInkZoom);
        return;
    }

    // Canvas wheel zoom
    float wheel = WinPlatform::GetMouseWheelDelta();
    if (std::fabs(wheel) > 0.05f) {
        ZoomAtScreenPos(wheel > 0.0f ? 1.14f : (1.0f / 1.14f), mx, my);
    }

    // Middle-button / Space+LMB panning
    if (mmbPress || (space && lmbPress)) {
        m_panning = true;
        m_panStartMx = mx; m_panStartMy = my;
        m_panStartCamX = m_camX; m_panStartCamY = m_camY;
        return;
    }
    if (m_panning) {
        if (mmbDown || (space && lmbDown)) {
            m_camX = m_panStartCamX - (mx - m_panStartMx) / m_zoom;
            m_camY = m_panStartCamY - (my - m_panStartMy) / m_zoom;
            return;
        }
        m_panning = false;
    }

    float wx = m_camX + mx / m_zoom;
    float wy = m_camY + my / m_zoom;

    // Right-click erase or cancel parent-pick
    if (rmbPress) {
        if (m_pickingParent) { m_pickingParent = false; return; }
        int hit = PickRectAtWorld(wx, wy);
        if (hit >= 0) {
            SelectSingle(hit);
            DeleteSelected(world);
        }
        return;
    }

    // Parent-picking mode
    if (m_pickingParent && lmbPress) {
        int hit = PickRectAtWorld(wx, wy);
        m_pickingParent = false;
        if (hit >= 0 && m_selectedIdx >= 0) LinkParent(m_selectedIdx, hit, world);
        return;
    }

    // Alt+LMB additive multi-select in ANY tool mode
    if (alt && lmbPress) {
        int hit = PickRectAtWorld(wx, wy);
        if (hit >= 0) {
            ToggleSelection(hit);
            m_toolMode = 1;
        }
        return;
    }

    if (m_toolMode == 0) {
        if (lmbPress) {
            m_painting = true;
            m_paintUndoPushed = false;
            m_lastPaintWx = SnapCoord(wx);
            m_lastPaintWy = SnapCoord(wy);
            PlaceItemAt(wx, wy, world);
        } else if (m_painting && lmbDown) {
            float sx = SnapCoord(wx), sy = SnapCoord(wy);
            if (std::fabs(sx - m_lastPaintWx) >= (float)std::max(10, m_gridSize) ||
                std::fabs(sy - m_lastPaintWy) >= (float)std::max(10, m_gridSize)) {
                m_lastPaintWx = sx; m_lastPaintWy = sy;
                PlaceItemAt(wx, wy, world);
            }
        } else {
            m_painting = false;
            m_paintUndoPushed = false;
        }
    } else {
        if (lmbPress) {
            int hit = PickRectAtWorld(wx, wy);
            if (hit >= 0) {
                if (!IsSelected(hit)) SelectSingle(hit);
                m_draggingObj = true;
                m_dragUndoPushed = false;
                m_dragLastWx = wx; m_dragLastWy = wy;
                m_dragIndices = m_selectedIndices;
                m_dragOrigX1.clear(); m_dragOrigY1.clear(); m_dragOrigX2.clear(); m_dragOrigY2.clear();
                for (int idx : m_dragIndices) {
                    const auto& rr = m_data.rects[(size_t)idx];
                    m_dragOrigX1.push_back(rr.x1); m_dragOrigY1.push_back(rr.y1);
                    m_dragOrigX2.push_back(rr.x2); m_dragOrigY2.push_back(rr.y2);
                }
            } else {
                m_boxSelecting = true;
                m_boxAdditive = shift;
                m_boxStartWx = m_boxCurWx = wx;
                m_boxStartWy = m_boxCurWy = wy;
            }
        } else if (m_draggingObj && lmbDown) {
            float rawDx = wx - m_dragLastWx;
            float rawDy = wy - m_dragLastWy;
            float dx = (m_gridSize > 0) ? std::round(rawDx / (float)m_gridSize) * (float)m_gridSize : rawDx;
            float dy = (m_gridSize > 0) ? std::round(rawDy / (float)m_gridSize) * (float)m_gridSize : rawDy;
            if (std::fabs(dx) > 0.01f || std::fabs(dy) > 0.01f) {
                if (!m_dragUndoPushed) { PushUndo(); m_dragUndoPushed = true; }
                for (size_t k = 0; k < m_dragIndices.size(); ++k) {
                    int idx = m_dragIndices[k];
                    if (idx < 0 || idx >= (int)m_data.rects.size()) continue;
                    auto& rr = m_data.rects[(size_t)idx];
                    rr.x1 = m_dragOrigX1[k] + dx; rr.x2 = m_dragOrigX2[k] + dx;
                    rr.y1 = m_dragOrigY1[k] + dy; rr.y2 = m_dragOrigY2[k] + dy;
                }
                m_dirty = true;
                RebuildPreview(world);
            }
        } else if (m_boxSelecting && lmbDown) {
            m_boxCurWx = wx; m_boxCurWy = wy;
        } else {
            if (m_boxSelecting) {
                m_boxSelecting = false;
                if (std::hypot(m_boxCurWx - m_boxStartWx, m_boxCurWy - m_boxStartWy) > 4.0f) {
                    SelectBoxWorld(m_boxStartWx, m_boxStartWy, m_boxCurWx, m_boxCurWy, m_boxAdditive);
                } else if (!m_boxAdditive) {
                    ClearSelection();
                }
            }
            m_draggingObj = false;
            m_dragUndoPushed = false;
        }
    }
}

void InkLevelEditor::DrawPaletteItemIcon(const World& world, const InkEditorPaletteItem& it, float x, float y, float w, float h) const {
    float cx = x + w * 0.5f;
    float cy = y + h * 0.5f;
    if (it.isSpawn) {
        InkEditionSession::DrawMiniWandererBadge(cx - 6.5f, cy - 7.0f);
        return;
    }
    switch (it.typeId) {
        case 7:   WinPlatform::DrawQuad(cx - 8.0f, cy - 5.0f, 16.0f, 10.0f, {0.22f, 0.30f, 0.34f, 0.98f}); DrawBoxBorder(cx - 8.0f, cy - 5.0f, 16.0f, 10.0f, 1.0f, {0.14f, 0.92f, 1.0f, 0.85f}); break;
        case 15:  WinPlatform::DrawQuad(cx - 4.0f, cy - 7.0f, 8.0f, 14.0f, {0.42f, 0.24f, 0.16f, 0.98f}); WinPlatform::DrawRotatedQuad(cx, cy, 5.0f, 5.0f, 45.0f, {0.96f, 0.28f, 0.18f, 0.95f}); break;
        case 68:  WinPlatform::DrawQuad(cx - 8.0f, cy - 3.0f, 16.0f, 6.0f, {0.66f, 0.54f, 0.36f, 0.98f}); break;
        case 679: WinPlatform::DrawQuad(cx - 8.0f, cy - 3.5f, 16.0f, 7.0f, {0.58f, 0.88f, 1.0f, 0.95f}); break;
        case 412: WinPlatform::DrawQuad(cx - 8.0f, cy - 2.5f, 16.0f, 5.0f, {0.48f, 0.68f, 0.52f, 0.98f}); WinPlatform::DrawQuad(cx - 10.0f, cy - 0.5f, 20.0f, 1.0f, {0.14f, 0.96f, 1.0f, 0.72f}); break;
        case 116: WinPlatform::DrawQuad(cx - 9.0f, cy - 3.0f, 18.0f, 6.0f, {0.20f, 0.26f, 0.32f, 0.98f}); WinPlatform::DrawQuad(cx - 9.0f, cy - 3.0f, 18.0f, 1.5f, {0.14f, 0.96f, 1.0f, 0.95f}); break;
        case 22:  WinPlatform::DrawQuad(cx - 8.0f, cy - 4.0f, 16.0f, 8.0f, {0.16f, 0.56f, 0.68f, 0.86f}); break;
        case 115:
            WinPlatform::DrawTriangle(cx - 7.0f, cy + 5.0f, cx, cy + 5.0f, cx - 3.5f, cy - 5.0f, {0.92f, 0.20f, 0.16f, 0.98f});
            WinPlatform::DrawTriangle(cx, cy + 5.0f, cx + 7.0f, cy + 5.0f, cx + 3.5f, cy - 5.0f, {0.92f, 0.20f, 0.16f, 0.98f});
            break;
        case InkTid::kRetractSpikes:
            WinPlatform::DrawQuad(cx - 8.0f, cy + 2.0f, 16.0f, 3.0f, {0.28f, 0.34f, 0.42f, 0.98f});
            WinPlatform::DrawTriangle(cx - 6.0f, cy + 2.0f, cx, cy + 2.0f, cx - 3.0f, cy - 5.0f, {1.0f, 0.52f, 0.20f, 0.96f});
            WinPlatform::DrawTriangle(cx, cy + 2.0f, cx + 6.0f, cy + 2.0f, cx + 3.0f, cy - 5.0f, {1.0f, 0.52f, 0.20f, 0.96f});
            break;
        case InkTid::kPogoSaw:
            WinPlatform::DrawRotatedQuad(cx, cy, 10.0f, 10.0f, 0.0f, {0.22f, 0.94f, 1.0f, 0.95f});
            WinPlatform::DrawRotatedQuad(cx, cy, 10.0f, 10.0f, 45.0f, {0.22f, 0.94f, 1.0f, 0.95f});
            WinPlatform::DrawRotatedQuad(cx, cy, 4.6f, 4.6f, 45.0f, {0.96f, 0.18f, 0.20f, 0.98f});
            break;
        case InkTid::kArmoredPogoDrone:
            WinPlatform::DrawQuad(cx - 8.0f, cy - 2.0f, 16.0f, 7.0f, {0.20f, 0.26f, 0.32f, 0.98f});
            WinPlatform::DrawTriangle(cx - 7.0f, cy - 2.0f, cx - 2.0f, cy - 2.0f, cx - 4.5f, cy - 6.5f, {0.30f, 0.96f, 1.0f, 0.98f});
            WinPlatform::DrawTriangle(cx + 2.0f, cy - 2.0f, cx + 7.0f, cy - 2.0f, cx + 4.5f, cy - 6.5f, {0.30f, 0.96f, 1.0f, 0.98f});
            WinPlatform::DrawQuad(cx - 2.0f, cy, 4.0f, 2.5f, {1.0f, 0.18f, 0.24f, 0.98f});
            break;
        case InkTid::kPogoNode:
            WinPlatform::DrawRotatedQuad(cx, cy, 9.0f, 9.0f, 45.0f, {0.14f, 0.92f, 0.34f, 0.96f});
            WinPlatform::DrawRotatedQuad(cx, cy, 5.0f, 5.0f, 45.0f, {1.0f, 0.86f, 0.32f, 0.96f});
            break;
        case InkTid::kDashCrystal:
            WinPlatform::DrawRotatedQuad(cx, cy, 6.5f, 11.0f, 0.0f, {0.14f, 0.94f, 0.36f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy, 6.0f, 6.0f, 45.0f, {0.62f, 1.0f, 0.56f, 0.98f});
            break;
        case InkTid::kFlipPlatform:
            WinPlatform::DrawQuad(cx - 8.0f, cy - 3.0f, 16.0f, 5.5f, {0.26f, 0.18f, 0.42f, 0.98f});
            WinPlatform::DrawQuad(cx - 8.0f, cy - 3.0f, 16.0f, 1.8f, {0.90f, 0.50f, 1.0f, 0.98f});
            WinPlatform::DrawTriangle(cx - 6.0f, cy + 2.5f, cx, cy + 2.5f, cx - 3.0f, cy + 6.5f, {0.90f, 0.48f, 1.0f, 0.92f});
            WinPlatform::DrawTriangle(cx, cy + 2.5f, cx + 6.0f, cy + 2.5f, cx + 3.0f, cy + 6.5f, {0.90f, 0.48f, 1.0f, 0.92f});
            break;
        case InkTid::kRhythmBlock: {
            Color4 c = (it.param2 > 0.5f) ? Color4{1.0f, 0.24f, 0.62f, 0.98f} : Color4{0.14f, 0.94f, 1.0f, 0.98f};
            WinPlatform::DrawQuad(cx - 8.0f, cy - 4.0f, 16.0f, 8.0f, {c.r * 0.28f, c.g * 0.28f, c.b * 0.28f, 0.98f});
            DrawBoxBorder(cx - 8.0f, cy - 4.0f, 16.0f, 8.0f, 1.2f, c);
            break;
        }
        case InkTid::kPrismMirror:
            WinPlatform::DrawRotatedQuad(cx, cy, 13.0f, 3.6f, 45.0f, {0.18f, 0.84f, 1.0f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy, 4.5f, 4.5f, 45.0f, {0.96f, 0.82f, 0.30f, 0.98f});
            break;
        case InkTid::kLaserReceiver:
            WinPlatform::DrawQuad(cx - 6.0f, cy - 6.0f, 12.0f, 12.0f, {0.18f, 0.20f, 0.26f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy, 7.5f, 7.5f, 45.0f, {0.90f, 0.58f, 0.16f, 0.98f});
            break;
        case InkTid::kPushBlock:
            WinPlatform::DrawQuad(cx - 6.5f, cy - 6.5f, 13.0f, 13.0f, {0.20f, 0.24f, 0.30f, 0.98f});
            DrawBoxBorder(cx - 6.5f, cy - 6.5f, 13.0f, 13.0f, 1.2f, {0.90f, 0.74f, 0.30f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy, 5.2f, 5.2f, 45.0f, {0.20f, 0.86f, 1.0f, 0.98f});
            break;
        case InkTid::kWeightPlate:
            WinPlatform::DrawQuad(cx - 8.0f, cy + 2.0f, 16.0f, 3.5f, {0.20f, 0.24f, 0.30f, 0.98f});
            WinPlatform::DrawQuad(cx - 6.5f, cy - 0.5f, 13.0f, 3.0f, {0.90f, 0.60f, 0.18f, 0.98f});
            break;
        case InkTid::kYinYangStele:
            WinPlatform::DrawQuad(cx - 4.0f, cy - 2.0f, 8.0f, 10.0f, {0.18f, 0.20f, 0.25f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy - 5.0f, 6.5f, 6.5f, 45.0f, {0.16f, 0.76f, 1.0f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx + 1.5f, cy - 5.0f, 3.5f, 3.5f, 45.0f, {0.94f, 0.24f, 0.32f, 0.98f});
            break;
        case InkTid::kMeltChain:
            WinPlatform::DrawQuad(cx - 1.5f, cy - 7.5f, 3.0f, 15.0f, {0.48f, 0.52f, 0.58f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy, 5.5f, 5.5f, 45.0f, {1.0f, 0.62f, 0.16f, 0.98f});
            break;
        case InkTid::kYinYangBlock: {
            Color4 c = (it.param1 > 0.5f) ? Color4{0.94f, 0.24f, 0.32f, 0.98f} : Color4{0.16f, 0.74f, 1.0f, 0.98f};
            WinPlatform::DrawQuad(cx - 8.0f, cy - 4.0f, 16.0f, 8.0f, {c.r * 0.26f, c.g * 0.26f, c.b * 0.26f, 0.98f});
            DrawBoxBorder(cx - 8.0f, cy - 4.0f, 16.0f, 8.0f, 1.2f, c);
            break;
        }
        case InkTid::kHiddenBridge:
            WinPlatform::DrawQuad(cx - 8.0f, cy - 2.5f, 16.0f, 5.0f, {0.16f, 0.36f, 0.34f, 0.98f});
            WinPlatform::DrawQuad(cx - 8.0f, cy - 2.5f, 16.0f, 1.5f, {0.96f, 0.82f, 0.34f, 0.98f});
            break;
        case InkTid::kGravityField:
            WinPlatform::DrawQuad(cx - 6.0f, cy - 7.0f, 12.0f, 14.0f, {0.62f, 0.32f, 1.0f, 0.36f});
            WinPlatform::DrawQuad(cx - 6.0f, cy - 7.0f, 12.0f, 1.8f, {0.88f, 0.64f, 1.0f, 0.96f});
            WinPlatform::DrawTriangle(cx - 4.0f, cy + 2.0f, cx + 4.0f, cy + 2.0f, cx, cy - 4.5f, {0.90f, 0.72f, 1.0f, 0.96f});
            break;
        case InkTid::kInkTide:
            WinPlatform::DrawQuad(cx - 8.0f, cy - 4.0f, 16.0f, 10.0f, {0.10f, 0.06f, 0.22f, 0.98f});
            WinPlatform::DrawQuad(cx - 8.0f, cy - 5.5f, 16.0f, 2.5f, (it.param1 > 0.5f) ? Color4{1.0f, 0.22f, 0.42f, 0.98f} : Color4{0.22f, 0.90f, 1.0f, 0.98f});
            break;
        case InkTid::kBoss12:
            WinPlatform::DrawRotatedQuad(cx, cy, 13.0f, 13.0f, 0.0f, {0.58f, 0.12f, 0.18f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy, 9.0f, 9.0f, 45.0f, {0.98f, 0.80f, 0.24f, 0.98f});
            WinPlatform::DrawQuad(cx - 4.0f, cy - 1.5f, 8.0f, 3.0f, {0.14f, 0.88f, 1.0f, 0.98f});
            break;
        case InkTid::kBoostRing:
            WinPlatform::DrawRotatedQuad(cx, cy, 13.0f, 13.0f, 45.0f, {0.14f, 0.90f, 0.42f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy, 8.0f, 8.0f, 45.0f, {0.06f, 0.14f, 0.12f, 0.98f});
            WinPlatform::DrawTriangle(cx + 5.0f, cy, cx - 2.5f, cy - 4.0f, cx - 2.5f, cy + 4.0f, {1.0f, 0.88f, 0.34f, 0.98f});
            break;
        case InkTid::kSplitPrism:
            WinPlatform::DrawRotatedQuad(cx, cy, 11.0f, 11.0f, 45.0f, {0.20f, 0.88f, 1.0f, 0.98f});
            WinPlatform::DrawQuad(cx - 1.0f, cy - 7.5f, 2.0f, 15.0f, {1.0f, 0.86f, 0.32f, 0.98f});
            break;
        case InkTid::kResonanceBell:
            WinPlatform::DrawPolyQuad(cx - 4.0f, cy - 5.5f, {0.34f, 0.56f, 0.44f, 0.98f}, cx + 4.0f, cy - 5.5f, {0.34f, 0.56f, 0.44f, 0.98f},
                                      cx + 6.5f, cy + 5.5f, {0.98f, 0.82f, 0.28f, 0.98f}, cx - 6.5f, cy + 5.5f, {0.98f, 0.82f, 0.28f, 0.98f});
            break;
        case InkTid::kBoss13:
            WinPlatform::DrawRotatedQuad(cx, cy, 13.0f, 13.0f, 45.0f, {0.92f, 0.95f, 0.98f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy, 8.5f, 8.5f, 0.0f, {0.98f, 0.84f, 0.34f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy, 4.5f, 4.5f, 45.0f, {0.18f, 0.88f, 1.0f, 0.98f});
            break;
        case InkTid::kBumperOrb:
            WinPlatform::DrawRotatedQuad(cx, cy, 10.0f, 10.0f, 45.0f, {1.0f, 0.52f, 0.14f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy, 5.5f, 5.5f, 0.0f, {1.0f, 0.90f, 0.34f, 0.98f});
            break;
        case InkTid::kCrumbleWall:
            WinPlatform::DrawQuad(cx - 3.5f, cy - 7.0f, 7.0f, 14.0f, {0.82f, 0.60f, 0.28f, 0.96f});
            WinPlatform::DrawQuad(cx - 3.5f, cy, 7.0f, 1.0f, {0.16f, 0.10f, 0.06f, 0.96f});
            break;
        case InkTid::kDominoTile:
            WinPlatform::DrawQuad(cx - 8.0f, cy - 2.5f, 16.0f, 5.0f, {0.92f, 0.62f, 0.24f, 0.98f});
            break;
        case InkTid::kUpdraftVent:
            WinPlatform::DrawQuad(cx - 6.0f, cy - 7.0f, 12.0f, 14.0f, {0.26f, 0.92f, 1.0f, 0.26f});
            WinPlatform::DrawTriangle(cx - 4.0f, cy + 2.0f, cx + 4.0f, cy + 2.0f, cx, cy - 5.0f, {0.42f, 1.0f, 1.0f, 0.92f});
            break;
        case 903: // Spring Pad
            WinPlatform::DrawQuad(cx - 8.0f, cy + 4.0f, 16.0f, 3.0f, {0.18f, 0.22f, 0.22f, 0.98f});
            WinPlatform::DrawPolyQuad(cx - 9.0f, cy + 3.5f, {0.20f, 0.66f, 0.54f, 0.98f},
                                      cx, cy - 1.0f, {0.40f, 0.94f, 0.78f, 0.98f},
                                      cx + 9.0f, cy + 3.5f, {0.20f, 0.66f, 0.54f, 0.98f},
                                      cx, cy + 1.5f, {0.12f, 0.34f, 0.28f, 0.98f});
            WinPlatform::DrawQuad(cx - 9.5f, cy + 2.0f, 3.0f, 2.5f, {0.92f, 0.18f, 0.12f, 0.98f});
            WinPlatform::DrawQuad(cx + 6.5f, cy + 2.0f, 3.0f, 2.5f, {0.92f, 0.18f, 0.12f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx - 2.0f, cy - 4.5f, 4.2f, 1.2f, -34.0f, {0.42f, 0.98f, 0.84f, 0.95f});
            WinPlatform::DrawRotatedQuad(cx + 2.0f, cy - 4.5f, 4.2f, 1.2f,  34.0f, {0.42f, 0.98f, 0.84f, 0.95f});
            break;
        case 177: // Sky Lantern
            WinPlatform::DrawRotatedQuad(cx, cy - 0.5f, 15.0f, 1.2f, 18.0f, {0.12f, 0.96f, 1.0f, 0.72f});
            WinPlatform::DrawGradientQuad(cx - 5.5f, cy - 5.5f, 11.0f, 9.5f, {1.0f, 0.34f, 0.14f, 0.98f}, {0.84f, 0.14f, 0.10f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy - 0.8f, 4.8f, 4.8f, 45.0f, {1.0f, 0.88f, 0.42f, 0.95f});
            WinPlatform::DrawQuad(cx - 4.0f, cy - 7.0f, 8.0f, 2.0f, {0.12f, 0.10f, 0.10f, 0.98f});
            WinPlatform::DrawQuad(cx - 3.8f, cy + 3.6f, 7.6f, 2.0f, {0.12f, 0.10f, 0.10f, 0.98f});
            WinPlatform::DrawQuad(cx - 1.0f, cy + 5.5f, 2.0f, 3.0f, {0.14f, 0.96f, 1.0f, 0.92f});
            break;
        case 26: // Lotus Saw
            WinPlatform::DrawRotatedQuad(cx, cy, 11.0f, 11.0f, 0.0f, {0.09f, 0.09f, 0.11f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy, 11.0f, 11.0f, 30.0f, {0.94f, 0.18f, 0.12f, 0.96f});
            WinPlatform::DrawRotatedQuad(cx, cy, 11.0f, 11.0f, 60.0f, {0.09f, 0.09f, 0.11f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy, 5.2f, 5.2f, 45.0f, {0.98f, 0.22f, 0.14f, 0.98f});
            WinPlatform::DrawQuad(cx - 1.4f, cy - 1.4f, 2.8f, 2.8f, {1.0f, 0.84f, 0.42f, 0.95f});
            break;
        case 907: // Pulse Laser
            WinPlatform::DrawQuad(cx + 3.0f, cy - 1.4f, 7.5f, 2.8f, {1.0f, 0.20f, 0.36f, 0.92f});
            WinPlatform::DrawQuad(cx + 3.0f, cy - 0.5f, 7.5f, 1.0f, {1.0f, 0.92f, 0.92f, 0.96f});
            if (world.GetInkSprite(1).id != 0) {
                WinPlatform::DrawTexturedQuad(world.GetInkSprite(1).id, cx - 9.5f, cy - 7.5f, 15.0f, 15.0f,
                                              0.0f, 0.0f, 1.0f, 1.0f, {1.0f, 0.86f, 0.88f, 1.0f});
            } else {
                WinPlatform::DrawRotatedQuad(cx - 2.0f, cy, 11.0f, 11.0f, 45.0f, {0.14f, 0.18f, 0.24f, 0.98f});
                WinPlatform::DrawRotatedQuad(cx - 2.0f, cy, 4.4f, 4.4f, 0.0f, {1.0f, 0.24f, 0.36f, 0.98f});
            }
            break;
        case 913: // Flame Vent
            WinPlatform::DrawTriangle(cx - 5.5f, cy + 4.5f, cx + 5.5f, cy + 4.5f, cx, cy - 8.0f, {1.0f, 0.28f, 0.10f, 0.96f});
            WinPlatform::DrawTriangle(cx - 3.2f, cy + 4.5f, cx + 3.2f, cy + 4.5f, cx, cy - 4.0f, {1.0f, 0.88f, 0.32f, 0.98f});
            WinPlatform::DrawQuad(cx - 7.0f, cy + 4.0f, 14.0f, 3.8f, {0.16f, 0.18f, 0.22f, 0.98f});
            WinPlatform::DrawQuad(cx - 4.5f, cy + 4.5f, 9.0f, 1.4f, {1.0f, 0.72f, 0.22f, 0.95f});
            break;
        case 182: // Pendulum
            WinPlatform::DrawRotatedQuad(cx, cy - 6.0f, 4.5f, 4.5f, 45.0f, {0.92f, 0.18f, 0.12f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx + 2.0f, cy - 1.5f, 10.5f, 1.6f, 68.0f, {0.34f, 0.38f, 0.42f, 0.96f});
            WinPlatform::DrawTriangle(cx - 2.0f, cy + 1.5f, cx + 9.0f, cy + 1.0f, cx + 3.5f, cy + 7.5f, {0.94f, 0.18f, 0.12f, 0.98f});
            WinPlatform::DrawTriangle(cx + 1.0f, cy + 2.0f, cx + 6.5f, cy + 2.0f, cx + 3.5f, cy + 5.8f, {0.10f, 0.10f, 0.12f, 0.98f});
            break;
        case 912: // Missile Turret
            if (world.GetInkSprite(1).id != 0) {
                WinPlatform::DrawTexturedQuad(world.GetInkSprite(1).id, cx - 8.0f, cy - 8.0f, 16.0f, 16.0f,
                                              0.0f, 0.0f, 1.0f, 1.0f, {1.0f, 1.0f, 1.0f, 1.0f});
                WinPlatform::DrawQuad(cx - 1.5f, cy - 1.5f, 3.0f, 3.0f, {0.14f, 0.98f, 1.0f, 0.96f});
            } else {
                WinPlatform::DrawRotatedQuad(cx, cy, 11.0f, 11.0f, 45.0f, {0.14f, 0.18f, 0.24f, 0.98f});
                WinPlatform::DrawRotatedQuad(cx, cy, 5.0f, 5.0f, 0.0f, {0.14f, 0.96f, 1.0f, 0.98f});
            }
            break;
        case 909: // Purge Wall
            WinPlatform::DrawQuad(cx - 5.0f, cy - 7.0f, 10.0f, 14.0f, {1.0f, 0.10f, 0.28f, 0.34f});
            WinPlatform::DrawQuad(cx - 2.6f, cy - 7.0f, 5.2f, 14.0f, {0.96f, 0.12f, 0.26f, 0.94f});
            WinPlatform::DrawQuad(cx - 1.0f, cy - 7.0f, 2.0f, 14.0f, {1.0f, 0.94f, 0.88f, 0.98f});
            WinPlatform::DrawQuad(cx - 4.5f, cy - 8.2f, 9.0f, 2.5f, {0.14f, 0.10f, 0.14f, 0.98f});
            WinPlatform::DrawQuad(cx - 4.5f, cy + 5.7f, 9.0f, 2.5f, {0.14f, 0.10f, 0.14f, 0.98f});
            break;
        case 57:
            WinPlatform::DrawRotatedQuad(cx, cy, 8.0f, 8.0f, 45.0f, {0.96f, 0.78f, 0.28f, 0.96f});
            WinPlatform::DrawRotatedQuad(cx, cy, 5.4f, 5.4f, 45.0f, {0.94f, 0.18f, 0.14f, 0.98f});
            break;
        case 58:
            WinPlatform::DrawQuad(cx - 6.0f, cy - 7.0f, 12.0f, 14.0f, {0.92f, 0.22f, 0.16f, 0.96f});
            WinPlatform::DrawQuad(cx - 3.5f, cy - 3.5f, 7.0f, 10.5f, {0.10f, 0.06f, 0.06f, 0.92f});
            break;
        case InkTid::kCheckpoint:
            WinPlatform::DrawQuad(cx - 1.0f, cy - 7.0f, 2.0f, 14.0f, {0.82f, 0.94f, 0.98f, 0.98f});
            WinPlatform::DrawTriangle(cx + 1.0f, cy - 7.0f, cx + 1.0f, cy - 1.0f, cx + 8.0f, cy - 4.0f, {0.14f, 0.96f, 1.0f, 0.98f});
            break;
        case 919: // Slash Lever
            WinPlatform::DrawQuad(cx - 5.5f, cy + 3.5f, 11.0f, 3.8f, {0.20f, 0.24f, 0.30f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx + 2.0f, cy - 1.5f, 11.0f, 2.2f, -52.0f, {0.18f, 0.96f, 1.0f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy + 3.5f, 4.0f, 4.0f, 45.0f, {1.0f, 0.84f, 0.28f, 0.98f});
            break;
        case 905: // Pressure Switch
            WinPlatform::DrawQuad(cx - 8.5f, cy + 3.0f, 17.0f, 3.5f, {0.14f, 0.18f, 0.22f, 0.98f});
            WinPlatform::DrawQuad(cx - 6.0f, cy - 2.0f, 12.0f, 5.2f, {1.0f, 0.24f, 0.34f, 0.98f});
            WinPlatform::DrawQuad(cx - 4.0f, cy - 0.8f, 8.0f, 1.4f, {1.0f, 0.94f, 0.90f, 0.92f});
            break;
        case 906: // Switch Gate ON/OFF
            if (it.param1 >= 0.0f) {
                WinPlatform::DrawQuad(cx - 4.0f, cy - 7.0f, 8.0f, 14.0f, {0.32f, 0.08f, 0.20f, 0.92f});
                WinPlatform::DrawQuad(cx - 3.5f, cy - 3.5f, 7.0f, 1.8f, {1.0f, 0.20f, 0.56f, 0.98f});
                WinPlatform::DrawQuad(cx - 3.5f, cy + 1.5f, 7.0f, 1.8f, {1.0f, 0.20f, 0.56f, 0.98f});
            } else {
                DrawBoxBorder(cx - 4.0f, cy - 7.0f, 8.0f, 14.0f, 1.3f, {0.14f, 0.96f, 1.0f, 0.86f});
            }
            WinPlatform::DrawQuad(cx - 5.5f, cy - 8.0f, 11.0f, 2.4f, {0.18f, 0.22f, 0.28f, 0.98f});
            WinPlatform::DrawQuad(cx - 5.5f, cy + 5.6f, 11.0f, 2.4f, {0.18f, 0.22f, 0.28f, 0.98f});
            break;
        case 908: // Rising Elevator
            WinPlatform::DrawQuad(cx - 9.0f, cy - 2.5f, 18.0f, 5.5f, {0.18f, 0.26f, 0.34f, 0.98f});
            WinPlatform::DrawQuad(cx - 9.0f, cy - 2.5f, 18.0f, 1.8f, {0.14f, 0.96f, 1.0f, 0.98f});
            WinPlatform::DrawTriangle(cx - 5.5f, cy + 3.0f, cx - 2.5f, cy + 3.0f, cx - 4.0f, cy + 7.2f, {0.14f, 0.96f, 1.0f, 0.90f});
            WinPlatform::DrawTriangle(cx + 2.5f, cy + 3.0f, cx + 5.5f, cy + 3.0f, cx + 4.0f, cy + 7.2f, {0.14f, 0.96f, 1.0f, 0.90f});
            WinPlatform::DrawRotatedQuad(cx - 1.8f, cy - 5.0f, 3.8f, 1.2f, -34.0f, {0.36f, 0.98f, 1.0f, 0.92f});
            WinPlatform::DrawRotatedQuad(cx + 1.8f, cy - 5.0f, 3.8f, 1.2f,  34.0f, {0.36f, 0.98f, 1.0f, 0.92f});
            break;
        case InkTid::kWarpPortal: {
            static const Color4 kPCols[4] = {
                {0.08f, 0.78f, 0.96f, 0.98f},
                {0.94f, 0.18f, 0.60f, 0.98f},
                {0.92f, 0.66f, 0.12f, 0.98f},
                {0.10f, 0.82f, 0.46f, 0.98f}
            };
            const int pid = std::max(0, std::min(3, (int)std::round(it.param1)));
            const Color4 pc = kPCols[pid];
            WinPlatform::DrawRotatedQuad(cx, cy, 13.5f, 13.5f, 0.0f,  {0.04f, 0.05f, 0.08f, 0.94f});
            WinPlatform::DrawRotatedQuad(cx, cy, 13.0f, 13.0f, 45.0f, {0.04f, 0.05f, 0.08f, 0.94f});
            if (world.GetInkSprite(2).id != 0) {
                WinPlatform::DrawTexturedQuad(world.GetInkSprite(2).id, cx - 8.5f, cy - 8.5f, 17.0f, 17.0f,
                                              0.0f, 0.0f, 1.0f, 1.0f, pc);
            } else {
                DrawBoxBorder(cx - 6.0f, cy - 6.0f, 12.0f, 12.0f, 1.6f, pc);
            }
            WinPlatform::DrawRotatedQuad(cx, cy, 3.6f, 3.6f, 45.0f, {pc.r * 0.4f + 0.6f, pc.g * 0.4f + 0.6f, pc.b * 0.4f + 0.6f, 0.98f});
            break;
        }
        case InkTid::kParryTarget:
            WinPlatform::DrawRotatedQuad(cx, cy, 10.0f, 10.0f, 45.0f, {1.0f, 0.26f, 0.44f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy, 4.5f, 4.5f, 45.0f, {1.0f, 0.94f, 0.42f, 0.98f});
            break;
        case 901: // Ink Oni (巡山墨鬼)
            WinPlatform::DrawRotatedQuad(cx, cy - 1.0f, 11.0f, 13.0f, 0.0f, {0.88f, 0.14f, 0.12f, 0.18f});
            WinPlatform::DrawQuad(cx - 4.0f, cy - 1.0f, 8.0f, 7.2f, {0.06f, 0.07f, 0.09f, 0.98f});
            WinPlatform::DrawTriangle(cx - 2.0f, cy + 2.0f, cx - 8.0f, cy + 5.0f, cx - 6.0f, cy + 1.0f, {0.94f, 0.18f, 0.12f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy - 3.6f, 6.2f, 5.6f, 0.0f, {0.06f, 0.07f, 0.09f, 0.98f});
            WinPlatform::DrawTriangle(cx - 3.0f, cy - 5.0f, cx - 0.8f, cy - 5.5f, cx - 4.6f, cy - 8.5f, {0.86f, 0.86f, 0.90f, 0.92f});
            WinPlatform::DrawTriangle(cx + 0.8f, cy - 5.5f, cx + 3.0f, cy - 5.0f, cx + 4.6f, cy - 8.5f, {0.86f, 0.86f, 0.90f, 0.92f});
            WinPlatform::DrawQuad(cx + 0.2f, cy - 4.2f, 3.2f, 1.4f, {1.0f, 0.16f, 0.56f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx + 5.5f, cy + 0.5f, 10.5f, 1.4f, -35.0f, {0.14f, 0.14f, 0.18f, 0.98f});
            WinPlatform::DrawTriangle(cx + 6.5f, cy - 3.8f, cx + 10.5f, cy - 6.8f, cx + 8.8f, cy - 1.8f, {1.0f, 0.16f, 0.56f, 1.0f});
            break;
        case 902: // Talisman Spirit (朱砂符妖)
            WinPlatform::DrawRotatedQuad(cx, cy, 12.0f, 12.0f, 45.0f, {0.94f, 0.22f, 0.12f, 0.26f});
            WinPlatform::DrawRotatedQuad(cx, cy, 7.6f, 7.6f, 0.0f, {0.08f, 0.08f, 0.10f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy, 3.8f, 3.8f, 45.0f, {0.98f, 0.22f, 0.12f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx - 7.0f, cy + 1.0f, 4.4f, 7.4f, -12.0f, {0.10f, 0.94f, 1.0f, 0.92f});
            WinPlatform::DrawRotatedQuad(cx - 7.0f, cy + 1.0f, 3.0f, 5.8f, -12.0f, {1.0f, 0.84f, 0.22f, 1.0f});
            WinPlatform::DrawQuad(cx - 7.8f, cy + 0.2f, 1.6f, 2.0f, {0.96f, 0.16f, 0.10f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx + 7.0f, cy - 0.5f, 4.4f, 7.4f, 12.0f, {0.10f, 0.94f, 1.0f, 0.92f});
            WinPlatform::DrawRotatedQuad(cx + 7.0f, cy - 0.5f, 3.0f, 5.8f, 12.0f, {1.0f, 0.84f, 0.22f, 1.0f});
            WinPlatform::DrawQuad(cx + 6.2f, cy - 1.3f, 1.6f, 2.0f, {0.96f, 0.16f, 0.10f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx, cy - 5.8f, 5.8f, 3.6f, 0.0f, {1.0f, 0.84f, 0.22f, 1.0f});
            WinPlatform::DrawQuad(cx - 0.9f, cy - 6.7f, 1.8f, 1.8f, {0.96f, 0.16f, 0.10f, 1.0f});
            break;
        case 173: // Shadow Wisp (墨煞幽火)
            WinPlatform::DrawRotatedQuad(cx, cy, 13.0f, 13.0f, 45.0f, {0.90f, 0.16f, 0.12f, 0.28f});
            WinPlatform::DrawTriangle(cx - 4.8f, cy + 1.0f, cx - 1.5f, cy + 1.0f, cx - 4.0f, cy + 7.8f, {0.08f, 0.07f, 0.10f, 0.92f});
            WinPlatform::DrawTriangle(cx - 1.8f, cy + 1.5f, cx + 1.8f, cy + 1.5f, cx, cy + 8.5f, {0.08f, 0.07f, 0.10f, 0.92f});
            WinPlatform::DrawTriangle(cx + 1.5f, cy + 1.0f, cx + 4.8f, cy + 1.0f, cx + 4.0f, cy + 7.4f, {0.08f, 0.07f, 0.10f, 0.92f});
            WinPlatform::DrawTriangle(cx - 5.2f, cy - 2.0f, cx - 1.6f, cy - 3.6f, cx - 6.8f, cy - 8.2f, {0.06f, 0.06f, 0.08f, 0.98f});
            WinPlatform::DrawTriangle(cx + 1.6f, cy - 3.6f, cx + 5.2f, cy - 2.0f, cx + 6.8f, cy - 8.2f, {0.06f, 0.06f, 0.08f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy - 1.0f, 9.5f, 8.5f, 0.0f, {0.05f, 0.06f, 0.08f, 1.0f});
            WinPlatform::DrawQuad(cx - 2.6f, cy - 4.5f, 5.2f, 1.2f, {0.88f, 0.86f, 0.80f, 0.65f});
            WinPlatform::DrawRotatedQuad(cx - 2.5f, cy - 0.8f, 3.2f, 1.6f, 16.0f, {0.98f, 0.20f, 0.12f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx + 2.5f, cy - 0.8f, 3.2f, 1.6f, -16.0f, {0.98f, 0.20f, 0.12f, 1.0f});
            WinPlatform::DrawQuad(cx - 3.0f, cy - 1.2f, 1.3f, 0.9f, {1.0f, 0.94f, 0.54f, 1.0f});
            WinPlatform::DrawQuad(cx + 1.7f, cy - 1.2f, 1.3f, 0.9f, {1.0f, 0.94f, 0.54f, 1.0f});
            break;
        case 195: // Ink Crow (墨鸦)
            WinPlatform::DrawTriangle(cx - 1.0f, cy + 1.0f, cx - 10.5f, cy - 6.0f, cx - 7.5f, cy + 2.8f, {0.07f, 0.08f, 0.10f, 0.98f});
            WinPlatform::DrawTriangle(cx + 1.0f, cy + 1.0f, cx + 10.5f, cy - 6.0f, cx + 7.5f, cy + 2.8f, {0.07f, 0.08f, 0.10f, 0.98f});
            WinPlatform::DrawTriangle(cx - 10.8f, cy - 6.2f, cx - 7.5f, cy - 4.0f, cx - 8.2f, cy - 0.5f, {0.10f, 0.96f, 1.0f, 0.96f});
            WinPlatform::DrawTriangle(cx + 10.8f, cy - 6.2f, cx + 7.5f, cy - 4.0f, cx + 8.2f, cy - 0.5f, {0.10f, 0.96f, 1.0f, 0.96f});
            WinPlatform::DrawRotatedQuad(cx, cy + 0.8f, 6.2f, 7.6f, 0.0f, {0.05f, 0.06f, 0.08f, 1.0f});
            WinPlatform::DrawTriangle(cx - 2.0f, cy + 4.0f, cx + 2.0f, cy + 4.0f, cx, cy + 8.0f, {0.14f, 0.16f, 0.20f, 0.96f});
            WinPlatform::DrawTriangle(cx - 1.5f, cy - 1.0f, cx + 1.5f, cy - 1.0f, cx + 4.2f, cy + 1.2f, {0.92f, 0.22f, 0.14f, 1.0f});
            WinPlatform::DrawQuad(cx - 2.0f, cy - 1.8f, 1.6f, 1.2f, {1.0f, 0.22f, 0.14f, 1.0f});
            WinPlatform::DrawQuad(cx + 0.6f, cy - 1.8f, 1.6f, 1.2f, {1.0f, 0.22f, 0.14f, 1.0f});
            break;
        case 904: // Boss 1: Blood-Moon Blade (血月剑魔)
            WinPlatform::DrawRotatedQuad(cx, cy + 0.5f, 14.0f, 14.0f, 45.0f, {0.92f, 0.16f, 0.16f, 0.30f});
            WinPlatform::DrawRotatedQuad(cx - 4.5f, cy - 7.5f, 2.2f, 2.2f, 45.0f, {1.0f, 0.82f, 0.30f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx,        cy - 8.2f, 2.4f, 2.4f, 45.0f, {1.0f, 0.82f, 0.30f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx + 4.5f, cy - 7.5f, 2.2f, 2.2f, 45.0f, {1.0f, 0.82f, 0.30f, 1.0f});
            WinPlatform::DrawQuad(cx - 6.0f, cy + 0.5f, 12.0f, 7.2f, {0.06f, 0.05f, 0.08f, 1.0f});
            WinPlatform::DrawQuad(cx - 6.2f, cy + 1.2f, 12.4f, 1.1f, {0.10f, 0.96f, 1.0f, 0.90f});
            WinPlatform::DrawQuad(cx - 4.0f, cy - 4.5f, 8.0f, 5.5f, {0.06f, 0.05f, 0.08f, 1.0f});
            WinPlatform::DrawTriangle(cx - 3.6f, cy - 3.0f, cx - 1.2f, cy - 3.0f, cx - 5.2f, cy - 6.8f, {0.98f, 0.78f, 0.30f, 0.96f});
            WinPlatform::DrawTriangle(cx + 1.2f, cy - 3.0f, cx + 3.6f, cy - 3.0f, cx + 5.2f, cy - 6.8f, {0.98f, 0.78f, 0.30f, 0.96f});
            WinPlatform::DrawQuad(cx - 2.6f, cy - 2.2f, 2.0f, 1.3f, {1.0f, 0.28f, 0.18f, 1.0f});
            WinPlatform::DrawQuad(cx + 0.8f, cy - 2.2f, 2.0f, 1.3f, {1.0f, 0.28f, 0.18f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx + 6.5f, cy - 0.5f, 15.0f, 2.2f, -38.0f, {1.0f, 0.14f, 0.48f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx + 6.5f, cy - 0.5f, 13.5f, 0.9f, -38.0f, {1.0f, 0.96f, 0.92f, 1.0f});
            break;
        case 910: // Boss 2 REDESIGNED: Shrine Archon (悬殿墨傀 — procedural Cyber-Ink!)
            WinPlatform::DrawRotatedQuad(cx, cy + 0.5f, 13.0f, 13.0f, 45.0f, {0.14f, 0.96f, 1.0f, 0.24f});
            WinPlatform::DrawQuad(cx - 10.5f, cy - 3.5f, 2.8f, 9.0f, {0.07f, 0.08f, 0.12f, 0.98f});
            WinPlatform::DrawQuad(cx + 7.7f,  cy - 3.5f, 2.8f, 9.0f, {0.07f, 0.08f, 0.12f, 0.98f});
            WinPlatform::DrawQuad(cx - 10.5f, cy - 3.5f, 1.0f, 8.5f, {0.14f, 0.96f, 1.0f, 0.96f});
            WinPlatform::DrawQuad(cx + 9.5f,  cy - 3.5f, 1.0f, 8.5f, {0.14f, 0.96f, 1.0f, 0.96f});
            WinPlatform::DrawQuad(cx - 5.5f, cy - 2.0f, 11.0f, 8.5f, {0.06f, 0.06f, 0.09f, 1.0f});
            WinPlatform::DrawQuad(cx - 7.5f, cy - 3.0f, 15.0f, 2.0f, {0.94f, 0.18f, 0.24f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy + 2.2f, 3.6f, 3.6f, 45.0f, {0.14f, 0.96f, 1.0f, 1.0f});
            WinPlatform::DrawTriangle(cx - 3.8f, cy - 3.5f, cx - 1.2f, cy - 3.5f, cx - 5.2f, cy - 7.2f, {0.98f, 0.78f, 0.30f, 0.96f});
            WinPlatform::DrawTriangle(cx + 1.2f, cy - 3.5f, cx + 3.8f, cy - 3.5f, cx + 5.2f, cy - 7.2f, {0.98f, 0.78f, 0.30f, 0.96f});
            WinPlatform::DrawQuad(cx - 3.4f, cy - 4.6f, 6.8f, 1.4f, {1.0f, 0.16f, 0.42f, 1.0f});
            WinPlatform::DrawQuad(cx - 4.2f, cy - 9.0f, 1.8f, 1.8f, {0.14f, 0.96f, 1.0f, 1.0f});
            WinPlatform::DrawQuad(cx - 0.9f, cy - 9.6f, 1.8f, 1.8f, {0.98f, 0.80f, 0.28f, 1.0f});
            WinPlatform::DrawQuad(cx + 2.4f, cy - 9.0f, 1.8f, 1.8f, {0.14f, 0.96f, 1.0f, 1.0f});
            break;
        case 928: // Boss 3: Gale Fan-Master (绯扇墨客)
            // Wide dark sedge hat with electric-cyan rim glint
            WinPlatform::DrawTriangle(cx - 8.5f, cy - 2.6f, cx + 8.5f, cy - 2.6f, cx, cy - 9.0f, {0.06f, 0.055f, 0.085f, 1.0f});
            WinPlatform::DrawQuad(cx - 8.5f, cy - 2.8f, 17.0f, 1.4f, {0.14f, 0.96f, 1.0f, 1.0f});
            WinPlatform::DrawQuad(cx - 1.5f, cy - 9.5f, 3.0f, 2.0f, {0.98f, 0.80f, 0.28f, 1.0f});
            // Two crossed sakura-vermilion & cyan iron folding fans
            WinPlatform::DrawTriangle(cx - 1.0f, cy + 5.5f, cx - 9.0f, cy + 0.5f, cx - 4.5f, cy - 1.2f, {0.98f, 0.30f, 0.54f, 1.0f});
            WinPlatform::DrawTriangle(cx - 1.0f, cy + 5.5f, cx - 4.5f, cy - 1.2f, cx - 0.5f, cy + 0.5f, {0.14f, 0.96f, 1.0f, 0.98f});
            WinPlatform::DrawTriangle(cx + 1.0f, cy + 5.5f, cx + 4.5f, cy - 1.2f, cx + 9.0f, cy + 0.5f, {0.98f, 0.30f, 0.54f, 1.0f});
            WinPlatform::DrawTriangle(cx + 1.0f, cy + 5.5f, cx + 0.5f, cy + 0.5f, cx + 4.5f, cy - 1.2f, {0.14f, 0.96f, 1.0f, 0.98f});
            WinPlatform::DrawQuad(cx - 1.5f, cy + 4.5f, 3.0f, 3.0f, {0.98f, 0.80f, 0.28f, 1.0f});
            break;
        case 929: // Boss 4: Ink Weaver (织墨蛛姬)
            WinPlatform::DrawRotatedQuad(cx, cy, 18.0f, 1.0f,  34.0f, {0.88f, 0.42f, 1.0f, 0.56f});
            WinPlatform::DrawRotatedQuad(cx, cy, 18.0f, 1.0f, -34.0f, {0.88f, 0.42f, 1.0f, 0.56f});
            WinPlatform::DrawTriangle(cx - 5.5f, cy + 7.5f, cx + 5.5f, cy + 7.5f, cx, cy - 3.0f, {0.14f, 0.06f, 0.22f, 0.98f});
            WinPlatform::DrawTriangle(cx - 4.5f, cy - 2.0f, cx + 4.5f, cy - 2.0f, cx, cy - 8.5f, {0.06f, 0.05f, 0.10f, 1.0f});
            WinPlatform::DrawQuad(cx - 6.0f, cy - 5.5f, 12.0f, 1.5f, {0.98f, 0.80f, 0.30f, 0.98f});
            WinPlatform::DrawQuad(cx - 2.8f, cy - 2.8f, 1.9f, 1.2f, {0.90f, 0.38f, 1.0f, 1.0f});
            WinPlatform::DrawQuad(cx + 0.9f, cy - 2.8f, 1.9f, 1.2f, {0.90f, 0.38f, 1.0f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx + 6.5f, cy + 2.0f, 11.0f, 1.4f, -12.0f, {0.14f, 0.96f, 1.0f, 0.98f});
            break;
        case 930: // Boss 5: Astral Shogun (苍穹天尊)
            WinPlatform::DrawRotatedQuad(cx, cy - 1.5f, 13.0f, 13.0f, 0.0f, {0.98f, 0.78f, 0.24f, 0.30f});
            WinPlatform::DrawRotatedQuad(cx, cy - 1.5f, 13.0f, 13.0f, 45.0f, {0.14f, 0.96f, 1.0f, 0.24f});
            WinPlatform::DrawQuad(cx - 6.0f, cy + 0.5f, 12.0f, 7.2f, {0.06f, 0.05f, 0.08f, 1.0f});
            WinPlatform::DrawQuad(cx - 6.5f, cy + 0.5f, 13.0f, 1.6f, {0.98f, 0.78f, 0.24f, 1.0f});
            WinPlatform::DrawQuad(cx - 4.0f, cy - 4.2f, 8.0f, 5.0f, {0.06f, 0.05f, 0.08f, 1.0f});
            WinPlatform::DrawTriangle(cx - 5.2f, cy - 3.5f, cx - 2.0f, cy - 3.5f, cx - 6.2f, cy - 8.5f, {0.98f, 0.78f, 0.24f, 1.0f});
            WinPlatform::DrawTriangle(cx + 2.0f, cy - 3.5f, cx + 5.2f, cy - 3.5f, cx + 6.2f, cy - 8.5f, {0.98f, 0.78f, 0.24f, 1.0f});
            WinPlatform::DrawQuad(cx - 2.5f, cy - 2.2f, 5.0f, 1.2f, {1.0f, 0.96f, 0.76f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx + 7.2f, cy - 0.5f, 15.0f, 2.2f, -34.0f, {0.98f, 0.78f, 0.24f, 1.0f});
            break;
        case 931: // Boss 6: Roulette Dice-Fiend (骰机墨魔)
            WinPlatform::DrawRotatedQuad(cx, cy + 1.5f, 13.0f, 12.0f, 0.0f, {0.95f, 0.91f, 0.80f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx, cy + 1.5f, 11.0f, 10.0f, 0.0f, {0.10f, 0.08f, 0.14f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx, cy + 1.5f, 9.5f, 8.5f, 0.0f, {0.95f, 0.91f, 0.80f, 1.0f});
            WinPlatform::DrawQuad(cx - 3.6f, cy - 1.4f, 2.0f, 2.0f, {0.92f, 0.16f, 0.28f, 1.0f});
            WinPlatform::DrawQuad(cx + 1.6f, cy - 1.4f, 2.0f, 2.0f, {0.10f, 0.88f, 0.96f, 1.0f});
            WinPlatform::DrawQuad(cx - 1.0f, cy + 1.8f, 2.0f, 2.0f, {0.10f, 0.08f, 0.14f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx + 1.2f, cy - 6.0f, 12.0f, 2.0f, -10.0f, {0.06f, 0.06f, 0.10f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx + 1.8f, cy - 8.8f, 7.6f, 4.8f, -10.0f, {0.08f, 0.08f, 0.12f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx + 1.5f, cy - 6.8f, 7.8f, 1.3f, -10.0f, {0.98f, 0.20f, 0.34f, 1.0f});
            WinPlatform::DrawTriangle(cx - 3.5f, cy + 7.2f, cx, cy + 6.2f, cx, cy + 8.5f, {0.96f, 0.18f, 0.32f, 1.0f});
            WinPlatform::DrawTriangle(cx + 3.5f, cy + 7.2f, cx, cy + 6.2f, cx, cy + 8.5f, {0.96f, 0.18f, 0.32f, 1.0f});
            break;
        case 932: // Boss 7: Iron-Drake Express (墨铁龙辇)
            WinPlatform::DrawQuad(cx - 7.5f, cy - 3.2f, 14.5f, 8.2f, {0.12f, 0.11f, 0.14f, 1.0f});
            WinPlatform::DrawQuad(cx - 6.5f, cy - 2.2f, 5.5f, 6.2f, {0.18f, 0.16f, 0.20f, 1.0f});
            WinPlatform::DrawQuad(cx - 4.0f, cy - 7.0f, 2.8f, 4.2f, {0.94f, 0.68f, 0.22f, 1.0f});
            WinPlatform::DrawQuad(cx + 1.0f, cy - 1.5f, 6.8f, 5.4f, {0.18f, 0.14f, 0.18f, 1.0f});
            WinPlatform::DrawTriangle(cx + 7.2f, cy + 5.0f, cx + 10.0f, cy + 5.0f, cx + 7.2f, cy + 0.5f, {0.92f, 0.28f, 0.18f, 1.0f});
            WinPlatform::DrawQuad(cx + 4.4f, cy - 0.6f, 2.2f, 1.8f, {1.0f, 0.56f, 0.14f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx - 4.2f, cy + 5.6f, 4.4f, 4.4f, 45.0f, {0.14f, 0.94f, 1.0f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx + 2.8f, cy + 5.6f, 4.4f, 4.4f, 45.0f, {0.14f, 0.94f, 1.0f, 1.0f});
            break;
        case 933: // Boss 8: Puppetmaster Opera (梨园傀师)
            WinPlatform::DrawRotatedQuad(cx - 5.2f, cy - 6.5f, 11.0f, 1.4f, -148.0f, {0.96f, 0.18f, 0.30f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx + 5.2f, cy - 6.5f, 11.0f, 1.4f, -32.0f, {0.96f, 0.18f, 0.30f, 1.0f});
            WinPlatform::DrawTriangle(cx - 5.8f, cy + 7.5f, cx + 5.8f, cy + 7.5f, cx, cy - 1.0f, {0.74f, 0.14f, 0.22f, 1.0f});
            WinPlatform::DrawQuad(cx - 3.6f, cy - 4.6f, 7.2f, 6.2f, {0.98f, 0.95f, 0.88f, 1.0f});
            WinPlatform::DrawQuad(cx - 2.4f, cy - 2.8f, 1.8f, 1.2f, {0.08f, 0.08f, 0.10f, 1.0f});
            WinPlatform::DrawQuad(cx + 0.6f, cy - 2.8f, 1.8f, 1.2f, {0.08f, 0.08f, 0.10f, 1.0f});
            WinPlatform::DrawQuad(cx - 1.6f, cy - 0.5f, 3.2f, 1.2f, {0.92f, 0.16f, 0.26f, 1.0f});
            WinPlatform::DrawQuad(cx - 4.4f, cy - 6.0f, 8.8f, 1.8f, {0.98f, 0.80f, 0.24f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx, cy - 6.4f, 2.4f, 2.4f, 45.0f, {0.14f, 0.96f, 1.0f, 1.0f});
            break;
        case 934: // Boss 9: Bloom Lotus (狂绽毒莲)
            WinPlatform::DrawQuad(cx - 1.6f, cy - 0.5f, 3.2f, 8.2f, {0.10f, 0.34f, 0.22f, 1.0f});
            WinPlatform::DrawTriangle(cx - 6.8f, cy + 7.2f, cx, cy + 4.8f, cx - 1.2f, cy + 7.8f, {0.13f, 0.94f, 0.53f, 1.0f});
            WinPlatform::DrawTriangle(cx + 6.8f, cy + 7.2f, cx, cy + 4.8f, cx + 1.2f, cy + 7.8f, {0.13f, 0.94f, 0.53f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx, cy - 2.6f, 9.6f, 9.6f, 45.0f, {0.13f, 0.94f, 0.53f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx, cy - 2.6f, 7.6f, 7.6f, 0.0f, {1.0f, 0.16f, 0.41f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx, cy - 2.6f, 5.2f, 5.2f, 45.0f, {1.0f, 0.86f, 0.24f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx, cy - 2.6f, 4.4f, 4.4f, 0.0f, {1.0f, 0.86f, 0.24f, 1.0f});
            WinPlatform::DrawQuad(cx - 1.2f, cy - 3.3f, 2.4f, 1.4f, {0.08f, 0.06f, 0.10f, 1.0f});
            break;
        case 935: // Boss 10: Abyssal Galleon (沧溟妖舰)
            WinPlatform::DrawQuad(cx - 1.2f, cy - 8.0f, 2.4f, 9.5f, {0.14f, 0.12f, 0.18f, 1.0f});
            WinPlatform::DrawTriangle(cx - 0.5f, cy - 7.5f, cx + 5.8f, cy - 3.0f, cx - 0.5f, cy - 0.8f, {0.72f, 0.30f, 1.0f, 0.95f});
            WinPlatform::DrawPolyQuad(cx - 7.5f, cy + 0.5f, {0.12f, 0.10f, 0.16f, 1.0f},
                                      cx + 7.5f, cy + 0.5f, {0.12f, 0.10f, 0.16f, 1.0f},
                                      cx + 5.8f, cy + 6.4f, {0.08f, 0.26f, 0.34f, 1.0f},
                                      cx - 5.8f, cy + 6.4f, {0.08f, 0.26f, 0.34f, 1.0f});
            WinPlatform::DrawQuad(cx - 7.8f, cy + 0.5f, 15.6f, 1.6f, {0.09f, 0.92f, 1.0f, 1.0f});
            WinPlatform::DrawQuad(cx - 6.0f, cy + 2.8f, 4.0f, 2.0f, {1.0f, 0.82f, 0.24f, 1.0f});
            break;
        case 936: // Boss 11: Concert Twins (双煞 — Crimson Ground Ronin + Cyan Winged Hawk)
            // Left: Crimson Ronin
            WinPlatform::DrawQuad(cx - 8.0f, cy - 0.5f, 5.2f, 7.2f, {0.10f, 0.08f, 0.14f, 1.0f});
            WinPlatform::DrawTriangle(cx - 10.6f, cy - 1.5f, cx - 0.2f, cy - 1.5f, cx - 5.4f, cy - 6.5f, {1.0f, 0.22f, 0.36f, 0.98f});
            WinPlatform::DrawQuad(cx - 9.0f, cy + 2.5f, 7.0f, 1.4f, {1.0f, 0.84f, 0.30f, 0.95f});
            // Right-upper: Cyan Winged Hawk
            WinPlatform::DrawTriangle(cx + 0.5f, cy - 5.5f, cx + 10.5f, cy - 8.2f, cx + 5.2f, cy - 1.5f, {0.18f, 0.96f, 1.0f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx + 4.8f, cy - 3.0f, 5.0f, 5.0f, 45.0f, {0.10f, 0.14f, 0.24f, 1.0f});
            WinPlatform::DrawRotatedQuad(cx + 4.8f, cy - 3.0f, 2.6f, 2.6f, 45.0f, {0.18f, 0.96f, 1.0f, 1.0f});
            break;
        case 185: // Stone Lamp (石灯笼)
            WinPlatform::DrawQuad(cx - 1.8f, cy + 1.0f, 3.6f, 6.2f, {0.42f, 0.46f, 0.44f, 0.98f});
            WinPlatform::DrawQuad(cx - 4.5f, cy + 6.2f, 9.0f, 2.0f, {0.18f, 0.20f, 0.20f, 0.98f});
            WinPlatform::DrawQuad(cx - 3.6f, cy - 3.8f, 7.2f, 4.8f, {0.16f, 0.18f, 0.18f, 0.98f});
            WinPlatform::DrawQuad(cx - 2.2f, cy - 2.6f, 4.4f, 2.8f, {1.0f, 0.62f, 0.22f, 0.98f});
            WinPlatform::DrawQuad(cx - 6.8f, cy - 5.8f, 13.6f, 2.2f, {0.18f, 0.20f, 0.20f, 0.98f});
            WinPlatform::DrawQuad(cx - 3.8f, cy - 7.8f, 7.6f, 2.2f, {0.34f, 0.38f, 0.36f, 0.98f});
            break;
        case 316: // Bamboo L
        case 317: // Bamboo M
        case 318: { // Bamboo S
            const float bh = (it.typeId == 316) ? 16.0f : ((it.typeId == 317) ? 12.5f : 9.5f);
            const float bot = cy + 7.5f;
            const float top = bot - bh;
            WinPlatform::DrawQuad(cx - 3.6f, top + 2.0f, 2.0f, bh - 2.0f, {0.16f, 0.46f, 0.36f, 0.98f});
            WinPlatform::DrawQuad(cx + 1.4f, top, 2.2f, bh, {0.20f, 0.56f, 0.44f, 0.98f});
            WinPlatform::DrawQuad(cx - 4.0f, bot - bh * 0.45f, 2.8f, 1.0f, {0.74f, 0.92f, 0.80f, 0.86f});
            WinPlatform::DrawQuad(cx + 1.0f, bot - bh * 0.62f, 3.0f, 1.0f, {0.74f, 0.92f, 0.80f, 0.86f});
            WinPlatform::DrawTriangle(cx - 3.0f, top + 3.0f, cx - 8.5f, top + 1.0f, cx - 6.0f, top + 5.0f, {0.22f, 0.66f, 0.50f, 0.95f});
            WinPlatform::DrawTriangle(cx + 3.0f, top + 2.0f, cx + 8.8f, top, cx + 6.5f, top + 4.2f, {0.28f, 0.78f, 0.58f, 0.95f});
            break;
        }
        case 204: // Swallow (飞燕)
            WinPlatform::DrawTriangle(cx, cy + 0.5f, cx - 9.0f, cy - 4.5f, cx - 4.5f, cy + 1.8f, {0.06f, 0.08f, 0.12f, 0.98f});
            WinPlatform::DrawTriangle(cx, cy + 0.5f, cx + 9.0f, cy - 4.5f, cx + 4.5f, cy + 1.8f, {0.06f, 0.08f, 0.12f, 0.98f});
            WinPlatform::DrawRotatedQuad(cx, cy + 1.0f, 4.0f, 4.5f, 0.0f, {0.08f, 0.10f, 0.14f, 0.98f});
            WinPlatform::DrawTriangle(cx - 1.5f, cy + 3.0f, cx - 4.5f, cy + 7.2f, cx - 0.5f, cy + 4.0f, {0.08f, 0.10f, 0.14f, 0.98f});
            WinPlatform::DrawTriangle(cx + 1.5f, cy + 3.0f, cx + 4.5f, cy + 7.2f, cx + 0.5f, cy + 4.0f, {0.08f, 0.10f, 0.14f, 0.98f});
            WinPlatform::DrawQuad(cx - 1.0f, cy - 1.6f, 2.0f, 1.4f, {0.90f, 0.94f, 0.98f, 0.75f});
            break;
        default:
            WinPlatform::DrawRotatedQuad(cx, cy, 9.0f, 9.0f, 0.0f,
                                         (it.layer <= 4) ? Color4{0.34f, 0.84f, 0.66f, 0.95f}
                                                         : (it.passable ? Color4{1.0f, 0.34f, 0.42f, 0.95f}
                                                                        : Color4{0.46f, 0.84f, 1.0f, 0.95f}));
            break;
    }
}

void InkLevelEditor::DrawWorldOverlays(float viewCamX, float viewCamY, float worldViewW, float worldViewH,
                                       float mx, float my, bool overCanvas, const HgeFont& font) {
    // 1. Subtle world grid
    if (m_gridSize > 0) {
        float g = (float)m_gridSize;
        float startX = std::floor(viewCamX / g) * g;
        float startY = std::floor(viewCamY / g) * g;
        Color4 gCol = (m_mood == 2 || m_mood == 3 || m_mood == 6) ? Color4{0.62f, 0.88f, 1.0f, 0.09f}
                                                                  : Color4{0.08f, 0.14f, 0.18f, 0.11f};
        for (float wx = startX; wx <= viewCamX + worldViewW; wx += g) {
            WinPlatform::DrawQuad(wx - viewCamX, 0.0f, 0.8f / m_zoom, worldViewH, gCol);
        }
        for (float wy = startY; wy <= viewCamY + worldViewH; wy += g) {
            WinPlatform::DrawQuad(0.0f, wy - viewCamY, worldViewW, 0.8f / m_zoom, gCol);
        }
    }

    // 2. Linear track paths & circular orbit dashed rings
    for (size_t i = 0; i < m_data.rects.size(); ++i) {
        const auto& r = m_data.rects[i];
        float cx = (r.x1 + r.x2) * 0.5f - viewCamX;
        float cy = (r.y1 + r.y2) * 0.5f - viewCamY;
        if (r.orbitRadius > 1.0f && std::fabs(r.orbitSpeed) > 0.01f) {
            constexpr int kSegs = 24;
            constexpr float kTwoPi = 6.2831853f;
            Color4 ringCol = (r.typeId == InkTid::kPogoSaw || r.typeId == InkTid::kBumperOrb)
                           ? Color4{0.18f, 0.94f, 1.0f, 0.68f}
                           : Color4{1.0f, 0.42f, 0.28f, 0.62f};
            for (int s = 0; s < kSegs; ++s) {
                if ((s & 1) != 0) continue;
                float a0 = (float)s * (kTwoPi / (float)kSegs);
                float a1 = (float)(s + 1) * (kTwoPi / (float)kSegs);
                float x0 = cx + std::cos(a0) * r.orbitRadius;
                float y0 = cy + std::sin(a0) * r.orbitRadius;
                float x1 = cx + std::cos(a1) * r.orbitRadius;
                float y1 = cy + std::sin(a1) * r.orbitRadius;
                DrawDashedLine(x0, y0, x1, y1, 8.0f, 0.0f, 1.6f / m_zoom, ringCol);
            }
            WinPlatform::DrawRotatedQuad(cx, cy, 5.5f / m_zoom, 5.5f / m_zoom, 45.0f, ringCol);
            // Live orbiting dot matching World.cpp:5991-5993 (sin for X, cos for Y, *0.05f angular scale)
            const float liveAng = m_animTime * r.orbitSpeed * 0.05f + r.orbitPhase;
            const float dotX = cx + std::sin(liveAng) * r.orbitRadius;
            const float dotY = cy + std::cos(liveAng) * r.orbitRadius;
            DrawDashedLine(cx, cy, dotX, dotY, 4.0f, 4.0f, 1.1f / m_zoom,
                           {ringCol.r, ringCol.g, ringCol.b, 0.42f});
            WinPlatform::DrawRotatedQuad(dotX, dotY, 7.0f / m_zoom, 7.0f / m_zoom, 45.0f,
                                         {1.0f, 0.90f, 0.34f, 0.96f});
        } else if ((r.moveDurationX > 0.01f && std::fabs(r.moveVelX) > 0.01f) ||
                   (r.moveDurationY > 0.01f && std::fabs(r.moveVelY) > 0.01f)) {
            float dx = (r.moveDurationX > 0.01f) ? (r.moveVelX * r.moveDurationX) : 0.0f;
            float dy = (r.moveDurationY > 0.01f) ? (r.moveVelY * r.moveDurationY) : 0.0f;
            Color4 trCol{0.16f, 0.94f, 1.0f, 0.72f};
            DrawDashedLine(cx, cy, cx + dx, cy + dy, 8.0f, 5.0f, 1.6f / m_zoom, trCol);
            WinPlatform::DrawRotatedQuad(cx + dx, cy + dy, 6.0f / m_zoom, 6.0f / m_zoom, 45.0f, trCol);
        }
    }

    // 3. Parent-child links (faint for all; bright cyan ancestors & warm gold descendants of selected)
    std::vector<int> relAnc, relDesc;
    CollectRelatedBindings(relAnc, relDesc);
    std::unordered_set<int> ancSet(relAnc.begin(), relAnc.end());
    std::unordered_set<int> descSet(relDesc.begin(), relDesc.end());
    for (int i = 0; i < (int)m_data.rects.size(); ++i) {
        const auto& c = m_data.rects[(size_t)i];
        if (c.parentUid == 0) continue;
        int pIdx = FindRawIndexByUid(c.parentUid);
        if (pIdx < 0) continue;
        const auto& p = m_data.rects[(size_t)pIdx];
        bool highlight = IsSelected(i) || IsSelected(pIdx) || ancSet.count(i) || descSet.count(i);
        Color4 lc = highlight ? Color4{1.0f, 0.84f, 0.28f, 0.94f} : Color4{0.94f, 0.82f, 0.34f, 0.28f};
        DrawDashedLine((c.x1 + c.x2) * 0.5f - viewCamX, (c.y1 + c.y2) * 0.5f - viewCamY,
                       (p.x1 + p.x2) * 0.5f - viewCamX, (p.y1 + p.y2) * 0.5f - viewCamY,
                       6.0f, 4.0f, (highlight ? 2.0f : 1.0f) / m_zoom, lc);
    }

    // 4. Spawn marker
    float spX = (float)ReadFooterInt(m_data.footer, 56) - viewCamX;
    float spY = (float)ReadFooterInt(m_data.footer, 60) - viewCamY;
    DrawBoxBorder(spX - 10.0f, spY - 14.0f, 20.0f, 28.0f, 1.8f / m_zoom, {0.14f, 1.0f, 0.68f, 0.95f});
    InkEditionSession::DrawMiniWandererBadge(spX - 6.5f, spY - 7.0f);
    font.Render(spX - 16.0f, spY - 26.0f, Loc::L("SPAWN", "出生点"), 0.24f, {0.14f, 1.0f, 0.68f, 0.98f});

    // 5. Related parent/child frames
    for (int a : relAnc) {
        const auto& r = m_data.rects[(size_t)a];
        DrawBoxBorder(r.x1 - viewCamX - 2.0f, r.y1 - viewCamY - 2.0f,
                      (r.x2 - r.x1) + 4.0f, (r.y2 - r.y1) + 4.0f, 1.8f / m_zoom, {0.14f, 0.96f, 1.0f, 0.90f});
    }
    for (int d : relDesc) {
        const auto& r = m_data.rects[(size_t)d];
        DrawBoxBorder(r.x1 - viewCamX - 2.0f, r.y1 - viewCamY - 2.0f,
                      (r.x2 - r.x1) + 4.0f, (r.y2 - r.y1) + 4.0f, 1.8f / m_zoom, {1.0f, 0.80f, 0.24f, 0.90f});
    }

    // 6. Selected objects: BOLD DEEP-CRIMSON highlight boxes (user preference)
    const float thick = std::max(1.8f, 2.4f / m_zoom);
    const float handleSz = std::max(3.6f, 4.4f / m_zoom);
    for (int idx : m_selectedIndices) {
        if (idx < 0 || idx >= (int)m_data.rects.size()) continue;
        const auto& r = m_data.rects[(size_t)idx];
        float sx = std::min(r.x1, r.x2) - viewCamX;
        float sy = std::min(r.y1, r.y2) - viewCamY;
        float sw = std::fabs(r.x2 - r.x1);
        float sh = std::fabs(r.y2 - r.y1);
        WinPlatform::DrawQuad(sx, sy, sw, sh, kSelCrimsonFill);
        DrawBoxBorder(sx - thick * 0.5f, sy - thick * 0.5f, sw + thick, sh + thick, thick, kSelCrimson);
        DrawBoxBorder(sx + 0.5f, sy + 0.5f, std::max(0.0f, sw - 1.0f), std::max(0.0f, sh - 1.0f),
                      std::max(0.8f, 1.0f / m_zoom), kSelCrimsonInner);
        WinPlatform::DrawQuad(sx - handleSz * 0.5f, sy - handleSz * 0.5f, handleSz, handleSz, kSelCrimson);
        WinPlatform::DrawQuad(sx + sw - handleSz * 0.5f, sy - handleSz * 0.5f, handleSz, handleSz, kSelCrimson);
        WinPlatform::DrawQuad(sx - handleSz * 0.5f, sy + sh - handleSz * 0.5f, handleSz, handleSz, kSelCrimson);
        WinPlatform::DrawQuad(sx + sw - handleSz * 0.5f, sy + sh - handleSz * 0.5f, handleSz, handleSz, kSelCrimson);
    }

    // 7. Placement ghost / Hover highlight / Box-select marquee
    if (overCanvas && !m_libraryOpen && !m_templateOpen && !m_scenePickerOpen) {
        float wx = m_camX + mx / m_zoom;
        float wy = m_camY + my / m_zoom;
        if (m_boxSelecting) {
            float bx1 = std::min(m_boxStartWx, m_boxCurWx) - viewCamX;
            float by1 = std::min(m_boxStartWy, m_boxCurWy) - viewCamY;
            float bw = std::fabs(m_boxCurWx - m_boxStartWx);
            float bh = std::fabs(m_boxCurWy - m_boxStartWy);
            WinPlatform::DrawQuad(bx1, by1, bw, bh, {0.78f, 0.08f, 0.12f, 0.16f});
            DrawBoxBorder(bx1, by1, bw, bh, 1.5f / m_zoom, kSelCrimson);
        } else if (m_toolMode == 0 && !m_pickingParent) {
            int cnt = 0;
            const InkEditorPaletteItem* items = GetTabItems(m_activeTab, cnt);
            if (items && m_activeItem >= 0 && m_activeItem < cnt) {
                const auto& it = items[m_activeItem];
                float gx = SnapCoord(wx - it.w * 0.5f) - viewCamX;
                float gy = SnapCoord(wy - it.h * 0.5f) - viewCamY;
                WinPlatform::DrawQuad(gx, gy, it.w, it.h, {0.14f, 0.96f, 1.0f, 0.18f});
                DrawBoxBorder(gx, gy, it.w, it.h, 1.2f / m_zoom, {0.14f, 0.96f, 1.0f, 0.88f});
            }
        }
    }
}

void InkLevelEditor::DrawTopToolbar(const HgeFont& font, float baseW, float mx, float my) {
    const float ox = (baseW - 480.0f) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_animTime * 5.2f);
    const auto& pal = UiTheme::GetPalette();
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, kToolbarH, pal.barTop);
    WinPlatform::DrawQuad(0.0f, kToolbarH - 1.0f, baseW, 1.0f, pal.border);

    char gridBuf[24];
    if (m_gridSize > 0) std::snprintf(gridBuf, sizeof(gridBuf), Loc::L("G:%d", "网格:%d"), m_gridSize);
    else std::snprintf(gridBuf, sizeof(gridBuf), "%s", Loc::L("G:OFF", "网格:关"));

    char sceneBuf[32];
    std::snprintf(sceneBuf, sizeof(sceneBuf), Loc::L("BG:%s", "场景:%s"),
                  Loc::L(kMoods[m_mood].shortEn, kMoods[m_mood].shortZh));

    const char* labels[11] = {
        Loc::L("< HUB", "<返回"),
        (m_toolMode == 0) ? Loc::L("PLACE", "放置") : Loc::L("SELECT", "选择"),
        gridBuf,
        sceneBuf,
        Loc::L("UNDO", "撤销"),
        Loc::L("REDO", "重做"),
        (m_confirmClearTimer > 0.0f) ? Loc::L("SURE?", "确认?") : Loc::L("CLEAR", "清空"),
        Loc::L("NEW", "新建"),
        Loc::L("LIB", "关卡库"),
        m_dirty ? Loc::L("*SAVE", "*保存") : Loc::L("SAVE", "保存"),
        Loc::L("PLAY", "试玩")
    };

    float bx = ox + 2.0f;
    const float bh = kToolbarH - 2.0f;
    for (int i = 0; i < 11; ++i) {
        const float w = kTopBtnW[i];
        const bool hov = PointInRect(mx, my, bx, 1.0f, w, bh);
        Color4 fg = kInkDark;
        if (i == 1) {
            if (m_toolMode == 0) {
                DrawCyberColorBtn(bx, 1.0f, w, bh, pal.accent, pal.accentBevel, pal.accent, hov, false);
                fg = pal.accentText;
            } else {
                DrawCyberColorBtn(bx, 1.0f, w, bh,
                                  {0.88f, 0.65f, 0.22f, 0.98f}, {0.66f, 0.44f, 0.12f, 0.98f},
                                  pal.gold, hov, false);
                fg = {0.14f, 0.10f, 0.06f, 1.00f};
            }
        } else if (i == 6) {
            const bool confirming = (m_confirmClearTimer > 0.0f);
            Color4 cTop = confirming ? Color4{UiTheme::Clamp01(pal.primary.r + 0.06f * pulse), pal.primary.g, pal.primary.b, 0.99f}
                                     : Color4{pal.primary.r * 0.52f + pal.btnTop.r * 0.48f, pal.primary.g * 0.52f + pal.btnTop.g * 0.48f, pal.primary.b * 0.52f + pal.btnTop.b * 0.48f, 0.96f};
            Color4 cBot = confirming ? pal.primaryBot
                                     : Color4{pal.primaryBot.r * 0.48f + pal.btnBot.r * 0.52f, pal.primaryBot.g * 0.48f + pal.btnBot.g * 0.52f, pal.primaryBot.b * 0.48f + pal.btnBot.b * 0.52f, 0.96f};
            DrawCyberColorBtn(bx, 1.0f, w, bh, cTop, cBot, pal.primary, hov, confirming);
            fg = confirming ? pal.primaryText : pal.text;
        } else if (i == 9) {
            DrawCyberColorBtn(bx, 1.0f, w, bh,
                              m_dirty ? Color4{0.88f, 0.66f, 0.22f, 0.98f} : Color4{0.18f, 0.52f, 0.48f, 0.96f},
                              m_dirty ? Color4{0.66f, 0.46f, 0.12f, 0.98f} : Color4{0.12f, 0.36f, 0.34f, 0.96f},
                              m_dirty ? pal.gold : Color4{0.42f, 0.88f, 0.82f, 0.90f}, hov, m_dirty);
            fg = m_dirty ? Color4{0.14f, 0.10f, 0.06f, 1.00f} : Color4{0.98f, 0.97f, 0.95f, 1.00f};
        } else if (i == 10) {
            DrawCyberColorBtn(bx, 1.0f, w, bh, pal.primary, pal.primaryBot, pal.primary, hov, true);
            fg = pal.primaryText;
        } else {
            DrawCyberBtn(bx, 1.0f, w, bh, false, hov, pal.border);
            if (i == 3) {
                WinPlatform::DrawQuad(bx + 2.0f, 3.0f, 2.0f, bh - 4.0f, kMoods[m_mood].accent);
            }
        }
        DrawTextFitCentered(font, bx, 1.0f, w, bh, labels[i], 0.19f, fg, 2.0f);
        const float gap = TopBtnGapAfter(i);
        if (i == 0 || i == 6 || i == 9) {
            WinPlatform::DrawQuad(bx + w + 1.5f, 5.0f, 1.0f, 12.0f, pal.line);
        }
        bx += w + gap;
    }
}

void InkLevelEditor::DrawPaletteBar(const World& world, const HgeFont& font, float baseW, float mx, float my) {
    const float ox = (baseW - 480.0f) * 0.5f;
    const auto& pal = UiTheme::GetPalette();
    WinPlatform::DrawQuad(0.0f, kPaletteTopY, baseW, 320.0f - kPaletteTopY, pal.barBot);
    WinPlatform::DrawQuad(0.0f, kPaletteTopY, baseW, 1.0f, pal.border);

    for (int t = 0; t < kTabCount; ++t) {
        float tx = ox + 4.0f + (float)t * 62.0f;
        bool act = (t == m_activeTab);
        bool hov = PointInRect(mx, my, tx, kPaletteTopY + 1.0f, 59.0f, 15.0f);
        DrawCyberBtn(tx, kPaletteTopY + 1.0f, 59.0f, 15.0f, act, hov);
        DrawTextFitCentered(font, tx, kPaletteTopY + 1.0f, 59.0f, 15.0f,
                            Loc::L(kTabEn[t], kTabZh[t]), 0.18f,
                            act ? UiTheme::GetPalette().primaryText : kInkDark, 2.0f);
    }

    int total = GetPaletteItemCount(m_activeTab);
    int maxPage = std::max(0, (total - 1) / kPalettePerPage);
    char pgBuf[32];
    std::snprintf(pgBuf, sizeof(pgBuf), "%s %d/%d", GetCurrentLevelDisplayName().c_str(), m_palettePage + 1, maxPage + 1);
    DrawTextFitLeft(font, ox + 318.0f, kPaletteTopY + 1.0f, 158.0f, 15.0f, pgBuf, 0.17f, kInkSub, 2.0f);

    DrawCyberBtn(ox + 3.0f, kPaletteTopY + 19.0f, 18.0f, 34.0f, false,
                 PointInRect(mx, my, ox + 3.0f, kPaletteTopY + 19.0f, 18.0f, 34.0f));
    DrawTextFitCentered(font, ox + 3.0f, kPaletteTopY + 19.0f, 18.0f, 34.0f, "<", 0.22f, kInkDark);

    DrawCyberBtn(ox + 459.0f, kPaletteTopY + 19.0f, 18.0f, 34.0f, false,
                 PointInRect(mx, my, ox + 459.0f, kPaletteTopY + 19.0f, 18.0f, 34.0f));
    DrawTextFitCentered(font, ox + 459.0f, kPaletteTopY + 19.0f, 18.0f, 34.0f, ">", 0.22f, kInkDark);

    const InkEditorPaletteItem* items = GetTabItems(m_activeTab, total);
    int startIdx = m_palettePage * kPalettePerPage;
    for (int slot = 0; slot < kPalettePerPage && (startIdx + slot) < total; ++slot) {
        const auto& it = items[startIdx + slot];
        float sx = ox + 24.0f + (float)slot * 43.2f;
        bool act = (m_toolMode == 0 && (startIdx + slot) == m_activeItem);
        bool hov = PointInRect(mx, my, sx, kPaletteTopY + 19.0f, 41.2f, 34.0f);
        DrawCyberBtn(sx, kPaletteTopY + 19.0f, 41.2f, 34.0f, act, hov,
                     act ? kCinnabar : kUiBorder);
        // Theme-adaptive icon well
        WinPlatform::DrawQuad(sx + 3.0f, kPaletteTopY + 21.0f, 35.2f, 18.5f,
                              act ? Color4{0.08f, 0.06f, 0.10f, 0.30f} : UiTheme::GetPalette().well);
        DrawPaletteItemIcon(world, it, sx + 2.0f, kPaletteTopY + 20.0f, 37.2f, 20.0f);
        DrawTextFitCentered(font, sx + 1.0f, kPaletteTopY + 39.5f, 39.2f, 13.0f,
                            Loc::L(it.labelEn, it.labelZh), 0.145f,
                            act ? UiTheme::GetPalette().primaryText : kInkDark, 1.0f);
    }
}

void InkLevelEditor::DrawInspector(const HgeFont& font, float baseW, float mx, float my) {
    const float ix = baseW - kInspW - 2.0f;
    const float iy = kToolbarH + 1.0f;
    WinPlatform::DrawQuad(ix, iy, kInspW, kInspH, kUiBorder);
    WinPlatform::DrawGradientQuad(ix + 1.0f, iy + 1.0f, kInspW - 2.0f, kInspH - 2.0f, kUiBgTop, kUiBgBot);

    if (m_selectedIndices.empty()) {
        DrawTextFitLeft(font, ix + 4.0f, iy + 3.0f, kInspW - 8.0f, 15.0f,
                        Loc::L("LEVEL INFO", "关卡属性"), 0.21f, kJade);
        int pearls = 0, cps = 0; bool hasGate = false;
        for (const auto& r : m_data.rects) {
            if (r.typeId == 57) pearls++;
            else if (r.typeId == InkTid::kCheckpoint) cps++;
            else if (r.typeId == 58) hasGate = true;
        }
        char buf[64];
        std::snprintf(buf, sizeof(buf), Loc::L("OBJ:%d  PRL:%d  CP:%d", "物件:%d 珠:%d 点:%d"),
                      (int)m_data.rects.size(), pearls, cps);
        DrawTextFitLeft(font, ix + 4.0f, iy + 22.0f, kInspW - 8.0f, 14.0f, buf, 0.175f, kInkDark);
        std::snprintf(buf, sizeof(buf), Loc::L("EXIT GATE: %s", "终点门: %s"),
                      hasGate ? Loc::L("OK", "已放置") : Loc::L("MISSING", "缺失"));
        DrawTextFitLeft(font, ix + 4.0f, iy + 38.0f, kInspW - 8.0f, 14.0f, buf, 0.175f,
                        hasGate ? kJade : kCinnabar);

        auto drawTimeRow = [&](float ry, const char* lbl, int off, const Color4& c) {
            char tv[24];
            std::snprintf(tv, sizeof(tv), "%s %.0fs", lbl, ReadFooterFloat(m_data.footer, (size_t)off));
            DrawTextFitLeft(font, ix + 4.0f, ry, 92.0f, 14.0f, tv, 0.175f, c);
            DrawCyberBtn(ix + 98.0f, ry, 28.0f, 14.0f, false, PointInRect(mx, my, ix + 98.0f, ry, 28.0f, 14.0f));
            DrawTextFitCentered(font, ix + 98.0f, ry, 28.0f, 14.0f, "-1", 0.17f, kInkDark);
            DrawCyberBtn(ix + 128.0f, ry, 28.0f, 14.0f, false, PointInRect(mx, my, ix + 128.0f, ry, 28.0f, 14.0f));
            DrawTextFitCentered(font, ix + 128.0f, ry, 28.0f, 14.0f, "+1", 0.17f, kInkDark);
        };
        drawTimeRow(iy + 64.0f, Loc::L("GOLD", "金牌"), 160, kBronze);
        drawTimeRow(iy + 82.0f, Loc::L("3*",   "3星"),  164, kJade);
        drawTimeRow(iy + 100.0f,Loc::L("2*",   "2星"),  168, kInkSub);

        DrawCyberBtn(ix + 8.0f, iy + 132.0f, kInspW - 16.0f, 18.0f, false, PointInRect(mx, my, ix + 8.0f, iy + 132.0f, kInspW - 16.0f, 18.0f));
        DrawTextFitCentered(font, ix + 8.0f, iy + 132.0f, kInspW - 16.0f, 18.0f, Loc::L("SCENE & BACKDROP", "切换氛围与背景"), 0.18f, kJade);
        char tmplLbl[48];
        std::snprintf(tmplLbl, sizeof(tmplLbl), Loc::L("%d STAGE TEMPLATES", "载入官方%d关模板"),
                      InkStageBuilder::GetStageCount());
        DrawCyberBtn(ix + 8.0f, iy + 154.0f, kInspW - 16.0f, 18.0f, false, PointInRect(mx, my, ix + 8.0f, iy + 154.0f, kInspW - 16.0f, 18.0f));
        DrawTextFitCentered(font, ix + 8.0f, iy + 154.0f, kInspW - 16.0f, 18.0f, tmplLbl, 0.18f, kInkDark);

        DrawTextFitLeft(font, ix + 4.0f, iy + 186.0f, kInspW - 8.0f, 13.0f, Loc::L("F5: PLAY FROM SPAWN", "F5: 从出生点试玩"), 0.16f, kInkSub);
        DrawTextFitLeft(font, ix + 4.0f, iy + 200.0f, kInspW - 8.0f, 13.0f, Loc::L("SHIFT+F5: PLAY CURSOR", "Shift+F5: 光标处试玩"), 0.16f, kJade);
        DrawTextFitLeft(font, ix + 4.0f, iy + 214.0f, kInspW - 8.0f, 13.0f, Loc::L("ALT+LMB: MULTI-SELECT", "Alt+左键: 多选对象"), 0.16f, kCinnabar);
        return;
    }

    if (m_selectedIndices.size() > 1) {
        char hdr[48];
        std::snprintf(hdr, sizeof(hdr), Loc::L("BATCH (%zu)", "批量选择 (%zu)"), m_selectedIndices.size());
        DrawTextFitLeft(font, ix + 4.0f, iy + 6.0f, kInspW - 8.0f, 18.0f, hdr, 0.22f, kCinnabar);
        auto bBtn = [&](float x, float y, float w, float h, const char* txt, bool danger = false) {
            if (danger) {
                DrawCyberColorBtn(x, y, w, h, UiTheme::GetPalette().primary, UiTheme::GetPalette().primaryBot, kCinnabar, PointInRect(mx, my, x, y, w, h));
                DrawTextFitCentered(font, x, y, w, h, txt, 0.185f, UiTheme::GetPalette().primaryText);
            } else {
                DrawCyberBtn(x, y, w, h, false, PointInRect(mx, my, x, y, w, h));
                DrawTextFitCentered(font, x, y, w, h, txt, 0.185f, kInkDark);
            }
        };
        bBtn(ix + 8.0f, iy + 40.0f, 70.0f, 20.0f, Loc::L("CLONE", "复制"));
        bBtn(ix + 84.0f, iy + 40.0f, 72.0f, 20.0f, Loc::L("FLIP X", "水平翻转"));
        bBtn(ix + 8.0f, iy + 64.0f, 70.0f, 20.0f, Loc::L("ALIGN X", "左对齐"));
        bBtn(ix + 84.0f, iy + 64.0f, 72.0f, 20.0f, Loc::L("ALIGN Y", "顶对齐"));
        bBtn(ix + 8.0f, iy + 88.0f, 70.0f, 20.0f, Loc::L("ROTATE", "旋转90"));
        bBtn(ix + 84.0f, iy + 88.0f, 72.0f, 20.0f, Loc::L("DEL ALL", "全部删除"), true);
        bBtn(ix + 8.0f, iy + 114.0f, 148.0f, 18.0f, Loc::L("DESELECT", "取消选择"));
        return;
    }

    const auto& r = m_data.rects[(size_t)m_selectedIdx];
    std::string nm = GetItemShortName(r.typeId);
    DrawTextFitLeft(font, ix + 4.0f, iy + 2.0f, kInspW - 8.0f, 16.0f, nm, 0.20f, kJade);
    const char* iTabs[3] = { Loc::L("PARAMS", "参数"), Loc::L("TRACK", "轨道"), Loc::L("VISUAL", "属性") };
    for (int t = 0; t < 3; ++t) {
        bool act = (m_inspTab == t);
        float tx = ix + 6.0f + (float)t * 51.0f;
        DrawCyberBtn(tx, iy + 20.0f, 49.0f, 16.0f, act, PointInRect(mx, my, tx, iy + 20.0f, 49.0f, 16.0f));
        DrawTextFitCentered(font, tx, iy + 20.0f, 49.0f, 16.0f, iTabs[t], 0.17f,
                            act ? UiTheme::GetPalette().primaryText : kInkDark);
    }

    const float bodyY = iy + 40.0f;
    auto drawStepRow = [&](float ry, const char* txt, const Color4& c) {
        DrawTextFitLeft(font, ix + 4.0f, ry, 98.0f, 14.0f, txt, 0.165f, c);
        DrawCyberBtn(ix + 104.0f, ry, 24.0f, 14.0f, false, PointInRect(mx, my, ix + 104.0f, ry, 24.0f, 14.0f));
        DrawTextFitCentered(font, ix + 104.0f, ry, 24.0f, 14.0f, "-", 0.19f, kInkDark);
        DrawCyberBtn(ix + 132.0f, ry, 24.0f, 14.0f, false, PointInRect(mx, my, ix + 132.0f, ry, 24.0f, 14.0f));
        DrawTextFitCentered(font, ix + 132.0f, ry, 24.0f, 14.0f, "+", 0.19f, kInkDark);
    };

    if (m_inspTab == 0) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "W: %.0f", std::fabs(r.x2 - r.x1));
        drawStepRow(bodyY, buf, kInkDark);
        std::snprintf(buf, sizeof(buf), "H: %.0f", std::fabs(r.y2 - r.y1));
        drawStepRow(bodyY + 18.0f, buf, kInkDark);

        DrawCyberBtn(ix + 6.0f, bodyY + 38.0f, 48.0f, 15.0f, r.flipX != 0, PointInRect(mx, my, ix + 6.0f, bodyY + 38.0f, 48.0f, 15.0f));
        DrawTextFitCentered(font, ix + 6.0f, bodyY + 38.0f, 48.0f, 15.0f, Loc::L("FLIP X", "翻转X"), 0.16f, r.flipX != 0 ? UiTheme::GetPalette().primaryText : kInkDark);
        DrawCyberBtn(ix + 58.0f, bodyY + 38.0f, 48.0f, 15.0f, r.flipY != 0, PointInRect(mx, my, ix + 58.0f, bodyY + 38.0f, 48.0f, 15.0f));
        DrawTextFitCentered(font, ix + 58.0f, bodyY + 38.0f, 48.0f, 15.0f, Loc::L("FLIP Y", "翻转Y"), 0.16f, r.flipY != 0 ? UiTheme::GetPalette().primaryText : kInkDark);
        DrawCyberBtn(ix + 110.0f, bodyY + 38.0f, 46.0f, 15.0f, r.rotated90 != 0, PointInRect(mx, my, ix + 110.0f, bodyY + 38.0f, 46.0f, 15.0f));
        DrawTextFitCentered(font, ix + 110.0f, bodyY + 38.0f, 46.0f, 15.0f, Loc::L("ROT90", "旋90"), 0.16f, r.rotated90 != 0 ? UiTheme::GetPalette().primaryText : kInkDark);

        for (int p = 0; p < 3; ++p) {
            const char* lbl = ""; float step = 0.0f, mn = 0.0f, mxv = 0.0f;
            GetParamMeta(r.typeId, p, lbl, step, mn, mxv);
            if (!lbl || lbl[0] == '\0') continue;
            float val = (p == 0) ? r.param1 : ((p == 1) ? r.param2 : r.orbitPhase);
            float py = bodyY + 66.0f + (float)p * 32.0f;
            DrawTextFitLeft(font, ix + 4.0f, py, kInspW - 8.0f, 12.0f, lbl, 0.155f, kInkSub);
            std::snprintf(buf, sizeof(buf), "%.2f", val);
            drawStepRow(py + 12.0f, buf, kBronze);
        }
    } else if (m_inspTab == 1) {
        const char* fNamesEn[9] = { "VelX", "DurX", "PauX", "VelY", "DurY", "PauY", "OrbR", "OrbS", "OrbP" };
        const char* fNamesZh[9] = { "横速", "横时", "横停", "纵速", "纵时", "纵停", "公转径", "公转速", "公转相" };
        const float fVals[9] = { r.moveVelX, r.moveDurationX, r.movePauseX, r.moveVelY, r.moveDurationY, r.movePauseY,
                                 r.orbitRadius, r.orbitSpeed, r.orbitPhase };
        for (int f = 0; f < 9; ++f) {
            float ry = bodyY + (float)f * 15.5f;
            char line[48];
            const char* fmt = (f == 0 || f == 3 || f == 6) ? "%s: %.0f" : ((f == 7) ? "%s: %.1f" : "%s: %.2f");
            std::snprintf(line, sizeof(line), fmt, Loc::L(fNamesEn[f], fNamesZh[f]), fVals[f]);
            DrawTextFitLeft(font, ix + 4.0f, ry, 108.0f, 13.0f, line, 0.155f, (f >= 6) ? kJade : kInkDark);
            DrawCyberBtn(ix + 114.0f, ry, 20.0f, 13.0f, false, PointInRect(mx, my, ix + 114.0f, ry, 20.0f, 13.0f));
            DrawTextFitCentered(font, ix + 114.0f, ry, 20.0f, 13.0f, "-", 0.17f, kInkDark);
            DrawCyberBtn(ix + 137.0f, ry, 20.0f, 13.0f, false, PointInRect(mx, my, ix + 137.0f, ry, 20.0f, 13.0f));
            DrawTextFitCentered(font, ix + 137.0f, ry, 20.0f, 13.0f, "+", 0.17f, kInkDark);
        }
        float py = bodyY + 146.0f;
        DrawCyberBtn(ix + 6.0f, py, 50.0f, 16.0f, m_pickingParent, PointInRect(mx, my, ix + 6.0f, py, 50.0f, 16.0f));
        DrawTextFitCentered(font, ix + 6.0f, py, 50.0f, 16.0f, m_pickingParent ? Loc::L("PICK..", "点选..") : Loc::L("PARENT", "绑父"), 0.155f, m_pickingParent ? UiTheme::GetPalette().primaryText : kInkDark);
        DrawCyberBtn(ix + 59.0f, py, 48.0f, 16.0f, false, PointInRect(mx, my, ix + 59.0f, py, 48.0f, 16.0f));
        DrawTextFitCentered(font, ix + 59.0f, py, 48.0f, 16.0f, Loc::L("UNLINK", "解绑"), 0.155f, kInkDark);
        DrawCyberBtn(ix + 110.0f, py, 46.0f, 16.0f, false, PointInRect(mx, my, ix + 110.0f, py, 46.0f, 16.0f));
        DrawTextFitCentered(font, ix + 110.0f, py, 46.0f, 16.0f, Loc::L("FAMILY", "整组"), 0.155f, kInkDark);
        char pInfo[48];
        std::snprintf(pInfo, sizeof(pInfo), Loc::L("P:%d  CH:%d", "父ID:%d 子:%d"), r.parentUid, CountDirectChildren(m_selectedIdx));
        DrawTextFitLeft(font, ix + 4.0f, py + 17.0f, kInspW - 8.0f, 12.0f, pInfo, 0.145f, kBronze);
    } else {
        char buf[48];
        std::snprintf(buf, sizeof(buf), Loc::L("LAYER: %d", "层级: %d"), r.layer);
        drawStepRow(bodyY, buf, kInkDark);
        DrawCyberBtn(ix + 6.0f, bodyY + 22.0f, 150.0f, 18.0f, r.isPassable == 0,
                     PointInRect(mx, my, ix + 6.0f, bodyY + 22.0f, 150.0f, 18.0f));
        DrawTextFitCentered(font, ix + 6.0f, bodyY + 22.0f, 150.0f, 18.0f,
                            r.isPassable == 0 ? Loc::L("COLLISION: SOLID", "碰撞: 实体") : Loc::L("COLLISION: PASS", "碰撞: 穿透"),
                            0.175f, r.isPassable == 0 ? UiTheme::GetPalette().primaryText : kInkDark);
        std::snprintf(buf, sizeof(buf), Loc::L("ALPHA: %d", "不透明度: %d"), r.colorA);
        drawStepRow(bodyY + 48.0f, buf, kInkDark);
        DrawTextFitLeft(font, ix + 4.0f, bodyY + 67.0f, kInspW - 8.0f, 12.0f, Loc::L("TINT PRESETS", "染色预设"), 0.155f, kInkSub);
        for (int i = 0; i < 6; ++i) {
            float cx = ix + 6.0f + (float)(i % 3) * 51.0f;
            float cy = bodyY + 80.0f + (float)(i / 3) * 20.0f;
            Color4 sw{ (float)kTintPresets[i].r / 255.0f, (float)kTintPresets[i].g / 255.0f, (float)kTintPresets[i].b / 255.0f, 1.0f };
            DrawCyberBtn(cx, cy, 48.0f, 17.0f, false, PointInRect(mx, my, cx, cy, 48.0f, 17.0f), sw);
            DrawTextFitCentered(font, cx, cy, 48.0f, 17.0f, Loc::L(kTintPresets[i].labelEn, kTintPresets[i].labelZh), 0.16f, kInkDark);
        }
    }

    // Bottom quick actions
    const float qy = iy + kInspH - 23.0f;
    DrawCyberBtn(ix + 6.0f, qy, 36.0f, 18.0f, false, PointInRect(mx, my, ix + 6.0f, qy, 36.0f, 18.0f));
    DrawTextFitCentered(font, ix + 6.0f, qy, 36.0f, 18.0f, Loc::L("FLIP", "翻"), 0.165f, kInkDark);
    DrawCyberBtn(ix + 44.0f, qy, 36.0f, 18.0f, false, PointInRect(mx, my, ix + 44.0f, qy, 36.0f, 18.0f));
    DrawTextFitCentered(font, ix + 44.0f, qy, 36.0f, 18.0f, Loc::L("ROT", "转"), 0.165f, kInkDark);
    DrawCyberBtn(ix + 82.0f, qy, 38.0f, 18.0f, false, PointInRect(mx, my, ix + 82.0f, qy, 38.0f, 18.0f));
    DrawTextFitCentered(font, ix + 82.0f, qy, 38.0f, 18.0f, Loc::L("COPY", "复"), 0.165f, kInkDark);
    DrawCyberColorBtn(ix + 122.0f, qy, 36.0f, 18.0f,
                      UiTheme::GetPalette().primary, UiTheme::GetPalette().primaryBot,
                      kCinnabar, PointInRect(mx, my, ix + 122.0f, qy, 36.0f, 18.0f), false);
    DrawTextFitCentered(font, ix + 122.0f, qy, 36.0f, 18.0f, Loc::L("DEL", "删"), 0.165f, UiTheme::GetPalette().primaryText);
}

void InkLevelEditor::DrawLibraryModal(const HgeFont& font, float baseW, float baseH, float mx, float my) {
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, UiTheme::GetPalette().scrim);
    const float mx0 = (baseW - 404.0f) * 0.5f;
    const float my0 = (baseH - 250.0f) * 0.5f;
    WinPlatform::DrawQuad(mx0, my0, 404.0f, 250.0f, kUiBorder);
    WinPlatform::DrawGradientQuad(mx0 + 1.2f, my0 + 1.2f, 401.6f, 247.6f, kUiBgTop, kUiBgBot);
    DrawTextFitLeft(font, mx0 + 8.0f, my0 + 4.0f, 340.0f, 18.0f,
                    Loc::L("CYBER-INK LEVEL LIBRARY  (.mdink)", "赛博水墨自制关卡库  (.mdink)"), 0.23f, kJade);
    DrawCyberBtn(mx0 + 378.0f, my0 + 4.0f, 20.0f, 16.0f, false, PointInRect(mx, my, mx0 + 378.0f, my0 + 4.0f, 20.0f, 16.0f));
    DrawTextFitCentered(font, mx0 + 378.0f, my0 + 4.0f, 20.0f, 16.0f, "X", 0.20f, kCinnabar);

    if (m_library.empty()) {
        DrawTextFitCentered(font, mx0 + 10.0f, my0 + 80.0f, 384.0f, 30.0f,
                            Loc::L("No .mdink levels saved yet. Click SAVE to create one.", "暂无已保存的 .mdink 关卡，点击保存创建"),
                            0.20f, kInkSub);
    } else {
        constexpr int kRows = 7;
        for (int vis = 0; vis < kRows && m_libScroll + vis < (int)m_library.size(); ++vis) {
            int idx = m_libScroll + vis;
            const auto& e = m_library[(size_t)idx];
            float ry = my0 + 28.0f + (float)vis * 24.0f;
            bool sel = (idx == m_libCursor);
            WinPlatform::DrawQuad(mx0 + 10.0f, ry, 384.0f, 22.0f, sel ? kCinnabar : kUiBorder);
            WinPlatform::DrawQuad(mx0 + 11.0f, ry + 1.0f, 382.0f, 20.0f, sel ? UiTheme::GetPalette().rowSelA : UiTheme::GetPalette().well);
            DrawTextFitLeft(font, mx0 + 14.0f, ry, 180.0f, 22.0f, e.name, 0.20f, kInkDark);
            DrawTextFitCentered(font, mx0 + 198.0f, ry, 58.0f, 22.0f, Loc::L(kMoods[e.mood].shortEn, kMoods[e.mood].shortZh), 0.17f, kJade);
            char meta[48];
            std::snprintf(meta, sizeof(meta), "O:%d P:%d %s", e.objectCount, e.pearls, e.hasExitGate ? "OK" : "--");
            DrawTextFitLeft(font, mx0 + 260.0f, ry, 128.0f, 22.0f, meta, 0.17f, kInkSub);
        }
    }

    if (m_renaming) {
        WinPlatform::DrawQuad(mx0 + 40.0f, my0 + 168.0f, 324.0f, 26.0f, kJade);
        WinPlatform::DrawQuad(mx0 + 41.0f, my0 + 169.0f, 322.0f, 24.0f, UiTheme::GetPalette().well);
        std::string rTxt = Loc::L("RENAME: ", "重命名: ") + m_renameBuf + "_";
        DrawTextFitLeft(font, mx0 + 44.0f, my0 + 169.0f, 316.0f, 24.0f, rTxt, 0.21f, kInkDark);
    }

    const float by = my0 + 204.0f, by2 = my0 + 226.0f;
    auto bBtn = [&](float x, float y, float w, float h, const char* txt, bool danger = false) {
        if (danger) {
            DrawCyberColorBtn(x, y, w, h, UiTheme::GetPalette().primary, UiTheme::GetPalette().primaryBot, kCinnabar, PointInRect(mx, my, x, y, w, h));
            DrawTextFitCentered(font, x, y, w, h, txt, 0.18f, UiTheme::GetPalette().primaryText);
        } else {
            DrawCyberBtn(x, y, w, h, false, PointInRect(mx, my, x, y, w, h));
            DrawTextFitCentered(font, x, y, w, h, txt, 0.18f, kInkDark);
        }
    };
    bBtn(mx0 + 10.0f, by, 72.0f, 18.0f, Loc::L("LOAD", "加载"));
    bBtn(mx0 + 86.0f, by, 72.0f, 18.0f, Loc::L("PLAY", "试玩"));
    bBtn(mx0 + 162.0f, by, 72.0f, 18.0f, Loc::L("SAVE", "保存"));
    bBtn(mx0 + 238.0f, by, 72.0f, 18.0f, Loc::L("NEW", "新建"));
    bBtn(mx0 + 314.0f, by, 80.0f, 18.0f, Loc::L("RENAME", "重命名"));
    bBtn(mx0 + 10.0f, by2, 72.0f, 18.0f, Loc::L("CLONE", "克隆"));
    bBtn(mx0 + 86.0f, by2, 72.0f, 18.0f, (m_confirmDeleteIdx == m_libCursor && m_confirmDeleteTimer > 0.0f) ? Loc::L("CONFIRM?", "确认?") : Loc::L("DELETE", "删除"), true);
    bBtn(mx0 + 162.0f, by2, 72.0f, 18.0f, Loc::L("IMPORT", "导入"));
    bBtn(mx0 + 238.0f, by2, 72.0f, 18.0f, Loc::L("EXPORT", "导出"));
    bBtn(mx0 + 314.0f, by2, 80.0f, 18.0f, Loc::L("CLOSE", "关闭"));
}

void InkLevelEditor::DrawTemplateModal(World& world, const HgeFont& font, float baseW, float baseH, float mx, float my) {
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, UiTheme::GetPalette().scrim);
    const float mx0 = (baseW - 432.0f) * 0.5f;
    const float my0 = (baseH - 254.0f) * 0.5f;
    WinPlatform::DrawQuad(mx0, my0, 432.0f, 254.0f, kUiBorder);
    WinPlatform::DrawGradientQuad(mx0 + 1.2f, my0 + 1.2f, 429.6f, 251.6f, kUiBgTop, kUiBgBot);
    char tmplTitle[96];
    std::snprintf(tmplTitle, sizeof(tmplTitle),
                  Loc::L("NEW LEVEL / %d OFFICIAL STAGE TEMPLATES", "新建关卡 / 载入官方 %d 关模板"),
                  InkStageBuilder::GetStageCount());
    DrawTextFitLeft(font, mx0 + 10.0f, my0 + 4.0f, 380.0f, 18.0f, tmplTitle, 0.22f, kJade);
    DrawCyberBtn(mx0 + 406.0f, my0 + 4.0f, 20.0f, 16.0f, false, PointInRect(mx, my, mx0 + 406.0f, my0 + 4.0f, 20.0f, 16.0f));
    DrawTextFitCentered(font, mx0 + 406.0f, my0 + 4.0f, 20.0f, 16.0f, "X", 0.20f, kCinnabar);

    const int total = 1 + InkStageBuilder::GetStageCount();
    const int start = m_tmplPage * 9;
    for (int slot = 0; slot < 9 && (start + slot) < total; ++slot) {
        int idx = start + slot;
        int col = slot % 3, row = slot / 3;
        float cx = mx0 + 12.0f + (float)col * 138.0f;
        float cy = my0 + 28.0f + (float)row * 63.0f;
        bool sel = (idx == m_tmplCursor);
        WinPlatform::DrawQuad(cx, cy, 132.0f, 58.0f, sel ? kSelCrimson : kUiBorder);
        int bgIdx = 0;
        if (idx > 0) bgIdx = InkStageBuilder::GetStageMeta(idx - 1).bgIdx;
        const Texture& tex = world.GetInkCyberBg(bgIdx);
        if (tex.id != 0) {
            WinPlatform::DrawTexturedQuad(tex.id, cx + 1.5f, cy + 1.5f, 129.0f, 55.0f, 0.0f, 0.0f, 1.0f, 1.0f, {1.0f, 1.0f, 1.0f, 0.90f});
        }
        WinPlatform::DrawGradientQuad(cx + 1.5f, cy + 1.5f, 129.0f, 55.0f, {0.02f, 0.04f, 0.08f, 0.30f}, {0.02f, 0.04f, 0.08f, 0.82f});
        if (idx == 0) {
            DrawTextFitCentered(font, cx + 4.0f, cy + 12.0f, 124.0f, 20.0f, Loc::L("BLANK STARTER", "空白起步模板"), 0.21f, {0.42f, 1.0f, 0.88f, 1.0f});
            DrawTextFitCentered(font, cx + 4.0f, cy + 34.0f, 124.0f, 16.0f, Loc::L("Clean cliffs + exit", "基础悬崖与终点门"), 0.16f, {0.86f, 0.92f, 0.98f, 0.92f});
        } else {
            const InkStageMeta& sm = InkStageBuilder::GetStageMeta(idx - 1);
            const auto& info = GetOrReadStageTemplateInfo(idx - 1);
            char title[64], sub[64];
            std::snprintf(title, sizeof(title), "%02d · %s", idx, Loc::L(sm.tagEn, sm.tagZh));
            std::snprintf(sub, sizeof(sub), "O:%d  P:%d  CP:%d", info.objectCount, info.pearls, info.checkpoints);
            DrawTextFitLeft(font, cx + 4.0f, cy + 28.0f, 124.0f, 14.0f, title, 0.175f, {1.0f, 0.96f, 0.92f, 1.0f});
            DrawTextFitLeft(font, cx + 4.0f, cy + 41.0f, 124.0f, 13.0f, sub, 0.155f, kMoods[sm.mood].accent);
        }
    }

    const float by = my0 + 224.0f;
    char pTxt[16]; std::snprintf(pTxt, sizeof(pTxt), "%d/%d", m_tmplPage + 1, std::max(1, (total + 8) / 9));
    DrawCyberBtn(mx0 + 12.0f, by, 38.0f, 20.0f, false, PointInRect(mx, my, mx0 + 12.0f, by, 38.0f, 20.0f));
    DrawTextFitCentered(font, mx0 + 12.0f, by, 38.0f, 20.0f, "<", 0.22f, kInkDark);
    DrawCyberBtn(mx0 + 54.0f, by, 38.0f, 20.0f, false, PointInRect(mx, my, mx0 + 54.0f, by, 38.0f, 20.0f));
    DrawTextFitCentered(font, mx0 + 54.0f, by, 38.0f, 20.0f, ">", 0.22f, kInkDark);
    DrawTextFitCentered(font, mx0 + 96.0f, by, 48.0f, 20.0f, pTxt, 0.19f, kInkSub);
    DrawCyberBtn(mx0 + 150.0f, by, 96.0f, 20.0f, true, PointInRect(mx, my, mx0 + 150.0f, by, 96.0f, 20.0f));
    DrawTextFitCentered(font, mx0 + 150.0f, by, 96.0f, 20.0f, Loc::L("USE TEMPLATE", "使用此模板"), 0.185f, UiTheme::GetPalette().primaryText);
    DrawCyberBtn(mx0 + 252.0f, by, 96.0f, 20.0f, false, PointInRect(mx, my, mx0 + 252.0f, by, 96.0f, 20.0f));
    DrawTextFitCentered(font, mx0 + 252.0f, by, 96.0f, 20.0f, Loc::L("LOAD & PLAY", "载入并试玩"), 0.185f, kJade);
    DrawCyberBtn(mx0 + 354.0f, by, 66.0f, 20.0f, false, PointInRect(mx, my, mx0 + 354.0f, by, 66.0f, 20.0f));
    DrawTextFitCentered(font, mx0 + 354.0f, by, 66.0f, 20.0f, Loc::L("CLOSE", "关闭"), 0.185f, kInkDark);
}

void InkLevelEditor::DrawSceneModal(World& world, const HgeFont& font, float baseW, float baseH, float mx, float my) {
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, UiTheme::GetPalette().scrim);
    const float mx0 = (baseW - 436.0f) * 0.5f;
    const float my0 = (baseH - 264.0f) * 0.5f;
    WinPlatform::DrawQuad(mx0, my0, 436.0f, 264.0f, kUiBorder);
    WinPlatform::DrawGradientQuad(mx0 + 1.2f, my0 + 1.2f, 433.6f, 261.6f, kUiBgTop, kUiBgBot);
    DrawTextFitLeft(font, mx0 + 10.0f, my0 + 4.0f, 280.0f, 18.0f,
                    Loc::L("SCENE: 14 MOODS & 20 BACKDROPS", "场景: 14种光影氛围 & 20张背景"), 0.21f, kJade);
    DrawCyberBtn(mx0 + 298.0f, my0 + 4.0f, 106.0f, 16.0f, m_syncMoodWithBg, PointInRect(mx, my, mx0 + 298.0f, my0 + 4.0f, 106.0f, 16.0f));
    DrawTextFitCentered(font, mx0 + 298.0f, my0 + 4.0f, 106.0f, 16.0f,
                        m_syncMoodWithBg ? Loc::L("SYNC MOOD: ON", "联动氛围: 开") : Loc::L("SYNC MOOD: OFF", "联动氛围: 关"),
                        0.16f, m_syncMoodWithBg ? UiTheme::GetPalette().primaryText : kInkDark);
    DrawCyberBtn(mx0 + 410.0f, my0 + 4.0f, 20.0f, 16.0f, false, PointInRect(mx, my, mx0 + 410.0f, my0 + 4.0f, 20.0f, 16.0f));
    DrawTextFitCentered(font, mx0 + 410.0f, my0 + 4.0f, 20.0f, 16.0f, "X", 0.20f, kCinnabar);

    for (int i = 0; i < kMoodCount; ++i) {
        int col = i % 7, row = i / 7;
        float x = mx0 + 10.0f + (float)col * 59.5f;
        float y = my0 + 24.0f + (float)row * 18.0f;
        bool act = (i == m_mood);
        DrawCyberBtn(x, y, 57.0f, 16.0f, act, PointInRect(mx, my, x, y, 57.0f, 16.0f), act ? kJade : kUiBorder);
        DrawTextFitCentered(font, x, y, 57.0f, 16.0f, Loc::L(kMoods[i].nameEn, kMoods[i].nameZh), 0.15f,
                            act ? UiTheme::GetPalette().primaryText : kInkDark);
    }

    for (int i = 0; i < kBgCount; ++i) {
        int col = i % 5, row = i / 5;
        float x = mx0 + 10.0f + (float)col * 84.0f;
        float y = my0 + 64.0f + (float)row * 41.0f;
        bool act = (i == m_bgIdx);
        WinPlatform::DrawQuad(x, y, 80.0f, 38.0f, act ? kSelCrimson : kUiBorder);
        const Texture& tex = world.GetInkCyberBg(i);
        if (tex.id != 0) {
            WinPlatform::DrawTexturedQuad(tex.id, x + 1.5f, y + 1.5f, 77.0f, 35.0f, 0.0f, 0.0f, 1.0f, 1.0f, {1.0f, 1.0f, 1.0f, 0.96f});
        }
        WinPlatform::DrawGradientQuad(x + 1.5f, y + 22.0f, 77.0f, 14.5f, {0.02f, 0.04f, 0.08f, 0.12f}, {0.02f, 0.04f, 0.08f, 0.86f});
        DrawTextFitCentered(font, x + 2.0f, y + 23.0f, 76.0f, 13.5f, Loc::L(kBgs[i].nameEn, kBgs[i].nameZh), 0.145f,
                            act ? Color4{1.0f, 0.92f, 0.42f, 1.0f} : Color4{0.96f, 0.98f, 1.0f, 1.0f});
    }

    char summary[96];
    std::snprintf(summary, sizeof(summary), "%s: %s  /  %s: %s",
                  Loc::L("MOOD", "氛围"), Loc::L(kMoods[m_mood].nameEn, kMoods[m_mood].nameZh),
                  Loc::L("BG", "背景"), Loc::L(kBgs[m_bgIdx].nameEn, kBgs[m_bgIdx].nameZh));
    DrawTextFitLeft(font, mx0 + 12.0f, my0 + 236.0f, 324.0f, 18.0f, summary, 0.175f, kJade);
    DrawCyberBtn(mx0 + 344.0f, my0 + 236.0f, 80.0f, 18.0f, true, PointInRect(mx, my, mx0 + 344.0f, my0 + 236.0f, 80.0f, 18.0f));
    DrawTextFitCentered(font, mx0 + 344.0f, my0 + 236.0f, 80.0f, 18.0f, Loc::L("DONE", "完成"), 0.185f, UiTheme::GetPalette().primaryText);
}

void InkLevelEditor::Draw(World& world, const HgeFont& font) {
    world.EnsureInkCyberTexturesLoaded();
    m_previewRenderer.SetCustomSprites(world.GetInkSprite(0).id, world.GetInkSprite(1).id,
                                       world.GetInkSprite(2).id, world.GetInkSprite(3).id);
    m_previewRenderer.SetEnhancedSprites(world.GetInkEnhancedSprite(0).id, world.GetInkEnhancedSprite(1).id,
                                         world.GetInkEnhancedSprite(2).id, world.GetInkEnhancedSprite(3).id,
                                         world.GetInkEnhancedSprite(4).id, world.GetInkEnhancedSprite(5).id);
    m_previewRenderer.SetBossAndMechSprites(world.GetInkBossMechSprite(0).id, world.GetInkBossMechSprite(1).id,
                                            world.GetInkBossMechSprite(2).id, world.GetInkBossMechSprite(3).id,
                                            world.GetInkBossMechSprite(4).id, world.GetInkBossMechSprite(5).id,
                                            world.GetInkBossMechSprite(6).id, world.GetInkBossMechSprite(7).id,
                                            world.GetInkBossMechSprite(8).id);
    m_previewRenderer.SetWave4Sprites(world.GetInkWave4Sprite(0).id, world.GetInkWave4Sprite(1).id,
                                      world.GetInkWave4Sprite(2).id, world.GetInkWave4Sprite(3).id,
                                      world.GetInkWave4Sprite(4).id, world.GetInkWave4Sprite(5).id,
                                      world.GetInkWave4Sprite(6).id, world.GetInkWave4Sprite(7).id,
                                      world.GetInkWave4Sprite(8).id, world.GetInkWave4Sprite(9).id,
                                      world.GetInkWave4Sprite(10).id);
    m_previewRenderer.SetWave5Sprites(world.GetInkWave5Sprite(0).id, world.GetInkWave5Sprite(1).id,
                                      world.GetInkWave5Sprite(2).id, world.GetInkWave5Sprite(3).id,
                                      world.GetInkWave5Sprite(4).id, world.GetInkWave5Sprite(5).id);
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float worldViewW = baseW / m_zoom;
    const float worldViewH = baseH / m_zoom;
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);

    // 1. Live WYSIWYG Cyber-Ink scene pass with Render Lab, Art Style & Bloom live preview
    const PostFxParams prevFx = WinPlatform::GetPostFxParams();
    PostFxParams fx{};
    fx.masterEnabled = true;
    fx.bloomStrength = std::max(0.0f, std::min(1.5f, prevFx.bloomStrength));
    fx.retroFilter = 8;
    fx.darkLightMode = 1;
    fx.inkMood = m_mood;
    fx.inkBgTexId = world.GetInkCyberBg(m_bgIdx).id;
    fx.inkCyberAmount = 1.0f;
    fx.scrollX = m_camX;
    fx.scrollY = m_camY;
    fx.viewW = worldViewW;
    fx.viewH = worldViewH;
    fx.timeSec = m_animTime;
    fx.hasOccluderMask = false;
    fx.lightCount = 0;
    world.GetInkRenderLab().ApplyToPostFx(fx);
    fx.reflectPlaneCount = 0;
    if (fx.enableSSR && WinPlatform::IsShaderPipelineReady()) {
        fx.reflectPlaneCount = m_previewRenderer.CollectReflectPlanes(
            m_previewRects, m_camX, m_camY, worldViewW, worldViewH, fx.reflectPlanes, 24);
    }

    if (m_mood == 2 || m_mood == 3 || m_mood == 11 || m_mood == 12 || m_mood == 13) {
        ShaderLight2D& key = fx.lights[fx.lightCount++];
        key.u = 0.5f; key.v = 0.5f; key.radius = 1.65f; key.intensity = 0.64f;
        key.r = 1.0f; key.g = 1.0f; key.b = 1.0f;
        auto pushLight = [&](float wx, float wy, float radW, float intensity, float r, float g, float b) {
            if (fx.lightCount >= 16) return;
            float u = (wx - m_camX) / worldViewW;
            float v = (wy - m_camY) / worldViewH;
            float radNorm = radW / worldViewH;
            if (u < -radNorm || u > 1.0f + radNorm || v < -radNorm || v > 1.0f + radNorm) return;
            ShaderLight2D& l = fx.lights[fx.lightCount++];
            l.u = u; l.v = v; l.radius = radNorm; l.intensity = intensity;
            l.r = r; l.g = g; l.b = b;
        };
        pushLight((float)ReadFooterInt(m_data.footer, 56), (float)ReadFooterInt(m_data.footer, 60), 190.0f, 0.95f, 0.55f, 1.0f, 1.05f);
        for (const auto& r : m_data.rects) {
            if (fx.lightCount >= 16) break;
            float cx = (r.x1 + r.x2) * 0.5f, cy = (r.y1 + r.y2) * 0.5f;
            if (r.typeId == 58) pushLight(cx, cy, 220.0f, 1.15f, 1.35f, 0.44f, 0.24f);
            else if (r.typeId == 185) pushLight(cx, r.y1 + 12.0f, 170.0f, 1.05f, 1.32f, 0.72f, 0.30f);
            else if (r.typeId == 177) pushLight(cx, cy, 150.0f, 1.02f, 1.35f, 0.52f, 0.22f);
            else if (r.typeId == InkTid::kWarpPortal) pushLight(cx, cy, 150.0f, 1.05f, 0.24f, 1.24f, 1.40f);
            else if (IsBossTid(r.typeId)) pushLight(cx, cy, 220.0f, 1.20f, 1.40f, 0.26f, 0.36f);
        }
    }

    if (WinPlatform::IsShaderPipelineReady()) {
        WinPlatform::SetPostFxParams(fx);
        WinPlatform::BeginOccluderPass();
        WinPlatform::SetOrthoProjection(worldViewW, worldViewH);
        m_previewRenderer.DrawOccluderGeometry(m_previewRects, m_camX, m_camY, worldViewW, worldViewH);
        WinPlatform::EndOccluderPass();
        fx.hasOccluderMask = true;
    }

    WinPlatform::SetPostFxParams(fx);
    WinPlatform::BeginScenePass(0.955f, 0.945f, 0.905f, 0.0f);
    WinPlatform::SetOrthoProjection(worldViewW, worldViewH);
    if (fx.inkBgTexId == 0) {
        m_previewRenderer.DrawMidgroundScenery(m_camX, m_camY, worldViewW, worldViewH, m_animTime, 0.0f);
    }
    m_previewRenderer.DrawMergedCliffs(m_previewRects, m_camX, m_camY, worldViewW, worldViewH, m_animTime);
    for (const auto& r : m_previewRects) {
        m_previewRenderer.DrawEntity(r, m_camX, m_camY, worldViewW, worldViewH, m_animTime, 1.0f, false);
    }
    for (const auto& r : m_previewRects) {
        if (IsBossTid(r.typeId)) {
            m_previewRenderer.DrawInkBoss(MakePreviewBoss(r), m_animTime, m_camX, m_camY);
        }
    }
    WinPlatform::EndScenePass();

    // 2. Sharp Post-Sobel world overlays (tufts, grid, tracks, orbits, parent links, spawn, deep-red selection)
    WinPlatform::SetOrthoProjection(worldViewW, worldViewH);
    m_previewRenderer.DrawPostAtmosphere(m_previewRects, m_camX, m_camY, worldViewW, worldViewH, m_animTime, 1.0f);
    for (const auto& r : m_previewRects) {
        if (IsBossTid(r.typeId)) {
            m_previewRenderer.DrawInkBossPost(MakePreviewBoss(r), m_animTime, m_camX, m_camY);
        }
    }
    const bool overCanvas = (my >= kToolbarH && my < kPaletteTopY && mx < GetCanvasRight(baseW));
    DrawWorldOverlays(m_camX, m_camY, worldViewW, worldViewH, mx, my, overCanvas, font);

    // 3. Screen-space crisp Cyber-Ink editor UI
    WinPlatform::SetOrthoProjection(baseW, baseH);
    DrawTopToolbar(font, baseW, mx, my);
    DrawPaletteBar(world, font, baseW, mx, my);
    DrawInspector(font, baseW, mx, my);

    // Zoom pill bottom-left above palette
    DrawCyberBtn(4.0f, 244.0f, 68.0f, 16.0f, false, PointInRect(mx, my, 4.0f, 244.0f, 68.0f, 16.0f));
    char zBuf[20];
    std::snprintf(zBuf, sizeof(zBuf), "- %.0f%% +", (m_zoom / kDefaultInkZoom) * 100.0f);
    DrawTextFitCentered(font, 4.0f, 244.0f, 68.0f, 16.0f, zBuf, 0.165f, kInkDark, 2.0f);

    if (m_statusTimer > 0.0f && !m_statusMsg.empty()) {
        const auto& pal = UiTheme::GetPalette();
        float sw = std::min(baseW - kInspW - 88.0f, font.GetStringWidth(m_statusMsg, 0.175f) + 12.0f);
        WinPlatform::DrawQuad(76.0f, 244.0f, sw, 16.0f, {pal.cardTop.r, pal.cardTop.g, pal.cardTop.b, 0.94f});
        DrawBoxBorder(76.0f, 244.0f, sw, 16.0f, 1.0f, {kJade.r, kJade.g, kJade.b, 0.72f});
        DrawTextFitLeft(font, 78.0f, 244.0f, sw - 4.0f, 16.0f, m_statusMsg, 0.175f, kJade, 3.0f);
    }

    if (m_libraryOpen) DrawLibraryModal(font, baseW, baseH, mx, my);
    else if (m_templateOpen) DrawTemplateModal(world, font, baseW, baseH, mx, my);
    else if (m_scenePickerOpen) DrawSceneModal(world, font, baseW, baseH, mx, my);
}
