#pragma once
#include "engine/TypeMap.h"
#include "engine/Loc.h"
#include "engine/SpriteAtlas.h"
#include "engine/UiTheme.h"
#include "platform/win_platform.h"
#include <algorithm>
#include <cstring>

namespace ThemeCatalog {

    constexpr int kThemeCount = 10;
    constexpr int kBgCount = 69;
    constexpr int kBgmCount = 9;

    struct ThemeSpec {
        const char* code;      // Short tag: "W1".."B6","TUT"
        const char* labelEn;   // Display EN: "DOODLE", ...
        const char* labelZh;   // Display ZH: "涂鸦", ...
        int worldThemeLevel;
        int bgId;
        int bgR, bgG, bgB;
        const char* bgmTrack;
        int weatherMode;       // 0=leaves+birds, 1=dust, 2=drops+stars, 3=off
        bool grassStep;
    };

    struct ThemeTilesetSpec {
        int tidBlock40;
        int tidWide100;
        int tidSlab140;
        int tidBig60;
        int tidBrick;
        int tidSpike40;
        int tidSpike20;
        int tidSpikeBig;
        int tidSaw40;
        int tidSaw70;
        const char* sprSquare;
        const char* sprBigSquare;
        const char* sprWide;
        const char* sprSlab;
        const char* sprSpikeWide;
        const char* sprSpikeSmall;
        const char* sprSaw;     // nullable -> fallback "2x_circular_40x40_01"
        const char* sprBrick;   // nullable -> keep original brick sprite
        bool tileSquare;
        bool tileSpike;
    };

    struct BgCatalogEntry {
        int bgId;
        int tab;          // 0=W1, 1=W2, 2=W3, 3=BONUS, 4=VAULT, 5=WEB
        const char* nameEn;
        const char* nameZh;
        const char* tag;  // "UNUSED", "APK", "CC0", "OGA-BY", or ""
    };

    struct BgmCatalogEntry {
        const char* trackId;
        const char* nameEn;
        const char* nameZh;
    };

    constexpr ThemeSpec kThemes[kThemeCount] = {
        { "W1",  "DOODLE",  "涂鸦", 1,   10, 255, 255, 240, "music_gameplay_01",   0, true  },
        { "W2",  "FACTORY", "工业", 51,   0, 255, 255, 255, "music_gameplay_02",   1, false },
        { "W3",  "CLAY",    "粘土", 101, 29, 255, 255, 255, "music_gameplay_3",    2, false },
        { "B1",  "RETRO",   "复古", 151,  6, 255, 255, 255, "music_bonusworld_01", 3, false },
        { "B2",  "MINIBOY", "掌机", 161,  7, 255, 255, 255, "music_bonusworld_02", 3, false },
        { "B3",  "8-BIT",   "像素", 171, 17, 255, 255, 255, "music_bonusworld_03", 3, false },
        { "B4",  "NOIR",    "黑白", 181, 18, 255, 255, 255, "music_bonusworld_04", 3, false },
        { "B5",  "ZX",      "怀旧", 191, 24, 255, 255, 255, "music_bonusworld_05", 3, false },
        { "B6",  "DARK",    "暗夜", 201, 13, 255, 255, 255, "music_bonusworld_05", 3, false },
        { "TUT", "BOOT",    "教学", 41,  31, 255, 255, 255, "music_gameplay_01",   0, true  }
    };

    constexpr ThemeTilesetSpec kThemeTilesets[kThemeCount] = {
        // 0: W1 Doodle
        { 7, 1, 2, 8, 15, 115, 174, 23, 26, 27,
          "2x_40x40a", "2x_60x60a", "2x_100x40a", "2x_140x20a",
          "2x_w2_spikes_40x20a", "2x_w2_spikes_20x20a", "2x_circular_40x40_01", "2x_brick_40x20",
          false, false },
        // 1: W2 Industrial
        { 107, 17, 19, 10, 15, 23, 245, 23, 26, 27,
          "2x_w2_40x40a", "2x_bridge_60x60a", "2x_bridge_100x40a", "2x_bridge_140x20a",
          "2x_spikes_40x40a", "2x_spikes_12x20a", "2x_circular_40x40_01", "2x_brick_40x20",
          false, false },
        // 2: W3 Clay
        { 717, 721, 749, 718, 15, 603, 603, 603, 634, 634,
          "2x_w3_block_30x30b", "2x_w3_block_50x50a", "2x_w3_block_b3_130x40b", "2x_w3_tube_96x20",
          "2x_w3_spikes_40x20a", "2x_w3_spikes_40x20a", "2x_w3_circular_70x70", nullptr,
          false, false },
        // 3: B1 Retro
        { 410, 410, 410, 410, 15, 416, 416, 416, 26, 27,
          "2x_bonus3_20x20a", "2x_bonus3_20x20a", "2x_bonus3_20x20a", "2x_bonus3_20x20a",
          "2x_bonus3_spike_20x20", "2x_bonus3_spike_20x20", nullptr, nullptr,
          true, true },
        // 4: B2 MiniBoy
        { 404, 404, 440, 406, 440, 408, 407, 408, 459, 459,
          "2x_bonus2_40x40", "2x_bonus2_60x60", "2x_bonus2_40x40", "2x_bonus2_brick_26x26",
          "2x_bonus2_spikes_40x20", "2x_bonus2_spikes_12x20", "2x_bonus5_circular_01", "2x_bonus2_brick_26x26",
          true, false },
        // 5: B3 8-Bit
        { 421, 428, 423, 428, 15, 424, 424, 424, 26, 27,
          "2x_bonus4_block_30x30a", "2x_bonus4_tile_50x50_02", "2x_bonus4_tile_50x50_02", "2x_bonus4_cloud_60x20a",
          "2x_bonus4_spike_20x20", "2x_bonus4_spike_20x20", nullptr, nullptr,
          false, true },
        // 6: B4 Noir BW
        { 451, 455, 457, 454, 15, 469, 463, 469, 459, 459,
          "2x_bonus5_block_40x40", "2x_bonus5_block_60x60", "2x_bonus5_block_100x40", "2x_bonus5_block_120x20",
          "2x_bonus5_spike_40x20", "2x_bonus5_spike_20x20", "2x_bonus5_circular_01", nullptr,
          false, false },
        // 7: B5 Pocket ZX
        { 471, 470, 470, 471, 15, 403, 402, 403, 459, 459,
          "2x_bonus1_60x60_02", "2x_bonus1_60x60_02", "2x_bonus1_60x30_02", "2x_bonus1_60x30_02",
          "2x_bonus1_spikes_40x20", "2x_bonus1_spikes_12x20", "2x_bonus5_circular_01", nullptr,
          false, false },
        // 8: B6 Only One (Dark)
        { 436, 484, 484, 483, 481, 496, 496, 496, 488, 488,
          "2x_bonus7_20x20_1", "2x_bonus7_50x50_violet", "2x_bonus7_100x20", "2x_bonus7_100x20",
          "2x_bonus7_spike_20x20", "2x_bonus7_spike_20x20", "2x_bonus7_deathball_90x80", "2x_bonus7_brick_38x20",
          true, true },
        // 9: TUT BootCamp
        { 551, 551, 550, 572, 15, 570, 570, 570, 26, 27,
          "2x_wt_100x100_tileset_02", "2x_wt_wall_50x80", "2x_wt_100x100_tileset_02", "2x_wt_100x100_tileset_01",
          "2x_wt_spikes_20x20", "2x_wt_spikes_20x20", nullptr, nullptr,
          false, true }
    };

    constexpr BgCatalogEntry kBgCatalog[kBgCount] = {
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

    constexpr BgmCatalogEntry kBgmCatalog[kBgmCount] = {
        { "music_gameplay_01",   "W1 DOODLE",   "涂鸦旋律" },
        { "music_gameplay_02",   "W2 FACTORY",  "工业节奏" },
        { "music_gameplay_3",    "W3 CLAY",     "粘土之歌" },
        { "music_bonusworld_01", "B1 RETRO",    "复古电音" },
        { "music_bonusworld_02", "B2 MINIBOY",  "掌机芯片" },
        { "music_bonusworld_03", "B3 8-BIT",    "8位像素" },
        { "music_bonusworld_04", "B4 NOIR",     "黑白爵士" },
        { "music_bonusworld_05", "B5/B6 NIGHT", "怀旧暗夜" },
        { "minidash_theme",      "MAIN THEME",  "主菜单曲" }
    };

    inline int ClampThemeIndex(int idx) {
        return std::max(0, std::min(kThemeCount - 1, idx));
    }

    inline const ThemeSpec& GetThemeSpec(int idx) {
        return kThemes[ClampThemeIndex(idx)];
    }

    inline const ThemeTilesetSpec& GetThemeTileset(int idx) {
        return kThemeTilesets[ClampThemeIndex(idx)];
    }

    inline const char* GetThemeDisplayLabel(int idx) {
        const auto& t = GetThemeSpec(idx);
        return Loc::IsZh() ? t.labelZh : t.labelEn;
    }

    inline const char* GetThemeBgmTrack(int idx) {
        return GetThemeSpec(idx).bgmTrack;
    }

    inline int GetThemeIndexForLevelId(int levelId) {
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
        if (levelId == 251) return 0;
        if (levelId == 252) return 1;
        if (levelId == 253) return 2;
        return 0;
    }

    inline int GetBgCatalogCount() {
        return kBgCount;
    }

    inline const BgCatalogEntry& GetBgCatalogEntry(int idx) {
        return kBgCatalog[std::max(0, std::min(kBgCount - 1, idx))];
    }

    inline int FindBgCatalogIndexById(int bgId) {
        int query = (bgId == 50) ? 10 : bgId;
        for (int i = 0; i < kBgCount; ++i) {
            if (kBgCatalog[i].bgId == query) return i;
        }
        return 0;
    }

    inline const char* GetBgDisplayName(int bgId) {
        int idx = FindBgCatalogIndexById(bgId);
        return Loc::IsZh() ? kBgCatalog[idx].nameZh : kBgCatalog[idx].nameEn;
    }

    inline int GetBgTabIndices(int tab, int outIndices[32]) {
        int n = 0;
        for (int i = 0; i < kBgCount && n < 32; ++i) {
            if (kBgCatalog[i].tab == tab) outIndices[n++] = i;
        }
        return n;
    }

    inline const char* GetBgmTrack(int idx) {
        return kBgmCatalog[std::max(0, std::min(kBgmCount - 1, idx))].trackId;
    }

    inline const char* GetBgmDisplayName(int idx) {
        const auto& b = kBgmCatalog[std::max(0, std::min(kBgmCount - 1, idx))];
        return Loc::IsZh() ? b.nameZh : b.nameEn;
    }

    inline Color4 GetSampleSlotBg(int themeIdx) {
        int ti = ClampThemeIndex(themeIdx);
        if (ti == 4) return { 0.58f, 0.72f, 0.50f, 0.94f }; // B2 MiniBoy black silhouettes
        if (ti == 6 || ti == 7) return { 0.20f, 0.24f, 0.30f, 0.94f }; // B4 Noir / B5 ZX crisp contrast
        return { 0.05f, 0.08f, 0.15f, 0.92f };
    }

    inline void DrawSpriteFittedInSlot(SpriteAtlasManager& atlases, const char* name,
                                       float cx, float cy, float maxW, float maxH) {
        if (!name || !name[0]) return;
        int spW = 0, spH = 0;
        if (!atlases.GetSpriteSize(name, spW, spH) || spW <= 0 || spH <= 0) return;
        float sc = std::min(maxW / (float)spW, maxH / (float)spH);
        float dw = (float)spW * sc;
        float dh = (float)spH * sc;
        atlases.DrawSprite(name, cx - dw * 0.5f, cy - dh * 0.5f, dw, dh);
    }

    // Live 5-Tile Sample Preview Strip: Square / Wide / Slab / Spike / Saw
    inline void DrawThemeSampleStrip(SpriteAtlasManager& atlases, float x, float y, float w, float h, int themeIdx) {
        int ti = ClampThemeIndex(themeIdx);
        const auto& ts = GetThemeTileset(ti);

        WinPlatform::DrawQuad(x, y, w, h, UiTheme::MapBorder({ 0.28f, 0.42f, 0.64f, 0.78f }, false));
        float iw = std::max(4.0f, w - 2.0f);
        float ih = std::max(4.0f, h - 2.0f);
        WinPlatform::DrawQuad(x + 1.0f, y + 1.0f, iw, ih, UiTheme::MapRecessWell({ 0.02f, 0.04f, 0.09f, 0.96f }));

        const float gap = 2.0f;
        const float cellW = (iw - gap * 6.0f) / 5.0f;
        const float cellH = std::max(4.0f, ih - 2.0f);
        const Color4 slotBg = GetSampleSlotBg(ti);
        const Color4 slotBrd = (ti == 4) ? Color4{ 0.36f, 0.48f, 0.32f, 0.85f }
                                         : Color4{ 0.20f, 0.30f, 0.48f, 0.72f };

        for (int s = 0; s < 5; ++s) {
            float sx = x + 1.0f + gap + (float)s * (cellW + gap);
            float sy = y + 2.0f;
            WinPlatform::DrawQuad(sx, sy, cellW, cellH, slotBg);
            WinPlatform::DrawQuad(sx, sy, cellW, 1.0f, slotBrd);
            WinPlatform::DrawQuad(sx, sy + cellH - 1.0f, cellW, 1.0f, slotBrd);

            float cx = sx + cellW * 0.5f;
            float cy = sy + cellH * 0.5f;
            float mw = std::max(4.0f, cellW - 4.0f);
            float mh = std::max(4.0f, cellH - 3.0f);

            if (s == 0) {
                if (ts.tileSquare && ts.sprSquare &&
                    (std::strcmp(ts.sprSquare, "2x_bonus3_20x20a") == 0 ||
                     std::strcmp(ts.sprSquare, "2x_bonus7_20x20_1") == 0)) {
                    float tsSz = std::min(mw * 0.5f, mh * 0.5f);
                    float ox = cx - tsSz;
                    float oy = cy - tsSz;
                    atlases.DrawSprite(ts.sprSquare, ox, oy, tsSz, tsSz);
                    atlases.DrawSprite(ts.sprSquare, ox + tsSz, oy, tsSz, tsSz);
                    atlases.DrawSprite(ts.sprSquare, ox, oy + tsSz, tsSz, tsSz);
                    atlases.DrawSprite(ts.sprSquare, ox + tsSz, oy + tsSz, tsSz, tsSz);
                } else {
                    DrawSpriteFittedInSlot(atlases, ts.sprSquare, cx, cy, mw, mh);
                }
            } else if (s == 1) {
                if (ts.tileSquare && ts.sprWide &&
                    std::strcmp(ts.sprWide, "2x_bonus3_20x20a") == 0) {
                    float tsSz = std::min(mw / 3.0f, mh * 0.85f);
                    float ox = cx - tsSz * 1.5f;
                    float oy = cy - tsSz * 0.5f;
                    for (int k = 0; k < 3; ++k) {
                        atlases.DrawSprite(ts.sprWide, ox + k * tsSz, oy, tsSz, tsSz);
                    }
                } else {
                    DrawSpriteFittedInSlot(atlases, ts.sprWide, cx, cy, mw, mh);
                }
            } else if (s == 2) {
                if (ts.tileSquare && ts.sprSlab &&
                    std::strcmp(ts.sprSlab, "2x_bonus3_20x20a") == 0) {
                    float tsSz = std::min(mw / 4.0f, mh * 0.55f);
                    float ox = cx - tsSz * 2.0f;
                    float oy = cy - tsSz * 0.5f;
                    for (int k = 0; k < 4; ++k) {
                        atlases.DrawSprite(ts.sprSlab, ox + k * tsSz, oy, tsSz, tsSz);
                    }
                } else {
                    DrawSpriteFittedInSlot(atlases, ts.sprSlab, cx, cy, mw, mh);
                }
            } else if (s == 3) {
                if (ts.tileSpike && ts.sprSpikeSmall) {
                    int spW = 0, spH = 0;
                    if (atlases.GetSpriteSize(ts.sprSpikeSmall, spW, spH) && spW > 0 && spH > 0) {
                        float sc = std::min((mw * 0.5f) / (float)spW, mh / (float)spH);
                        float dw = (float)spW * sc;
                        float dh = (float)spH * sc;
                        atlases.DrawSprite(ts.sprSpikeSmall, cx - dw, cy - dh * 0.5f, dw, dh);
                        atlases.DrawSprite(ts.sprSpikeSmall, cx, cy - dh * 0.5f, dw, dh);
                    }
                } else {
                    DrawSpriteFittedInSlot(atlases, ts.sprSpikeWide, cx, cy, mw, mh);
                }
            } else {
                const char* saw = ts.sprSaw ? ts.sprSaw : "2x_circular_40x40_01";
                DrawSpriteFittedInSlot(atlases, saw, cx, cy, mw, mh);
            }
        }
    }

} // namespace ThemeCatalog
