#include "game/GameApp.h"
#include "game/ClassicHybridBuilder.h"
#include "engine/Loc.h"
#include "engine/UiTheme.h"
#include "engine/ThemeCatalog.h"
#include "platform/win_platform.h"

extern void SetInkEditionInputConfig(const InputConfig* cfg);
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>

namespace {
    bool PointInRect(float px, float py, float x, float y, float w, float h) {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }

    std::vector<int> MakeRange(int a, int b) {
        std::vector<int> v;
        for (int i = a; i <= b; ++i) v.push_back(i);
        return v;
    }

    struct ShopCharInfo {
        const char* openSprite;
        const char* closeSprite;
        int cost;
    };

    constexpr ShopCharInfo kShopChars[8] = {
        { "2x_char_minidash_open",    "2x_char_minidash_open",    0 },
        { "2x_char_demon_open",       "2x_char_demon_close",     10 },
        { "2x_char_jario_open",       "2x_char_jario_close",     15 },
        { "2x_char_slicker_open",     "2x_char_slicker_close",   20 },
        { "2x_char_star_open",        "2x_char_star_close",      25 },
        { "2x_char_stickmen_open",    "2x_char_stickmen_close",  30 },
        { "2x_char_zombie_open",      "2x_char_zombie_close",    35 },
        { "2x_char_possibleguy_open", "2x_char_possibleguy_close", 50 }
    };

    constexpr const char* kShopShortNames[8] = {
        "MINI DASH", "DEMON", "MR. JARIO", "SLICKER",
        "SUPERSTAR", "STICKMAN", "ZOMBIE", "POSSIBLE"
    };

    const char* GetShopShortName(int idx) {
        if (Loc::IsZh()) {
            static constexpr const char* kZh[8] = {
                "迷你冲刺", "恶魔小子", "马里奥", "粘液小子",
                "超级巨星", "火柴人", "僵尸男孩", "可能小子"
            };
            return kZh[std::max(0, std::min(7, idx))];
        }
        return kShopShortNames[std::max(0, std::min(7, idx))];
    }

    const char* GetPackTitle(const WorldPack& p) {
        if (!Loc::IsZh()) return p.title.c_str();
        if (p.id == "tutorial") return "教学关";
        if (p.id == "world1")   return "世界 1";
        if (p.id == "world2")   return "世界 2";
        if (p.id == "world3")   return "世界 3";
        if (p.id == "extra")    return "隐藏包";
        if (p.id == "hybrid")   return "混合世界";
        if (p.id == "bonus1")   return "奖励 1";
        if (p.id == "bonus2")   return "奖励 2";
        if (p.id == "bonus3")   return "奖励 3";
        if (p.id == "bonus4")   return "奖励 4";
        if (p.id == "bonus5")   return "奖励 5";
        if (p.id == "bonus6")   return "奖励 6";
        return p.title.c_str();
    }

    const char* GetPackSubtitle(const WorldPack& p) {
        if (!Loc::IsZh()) return p.subtitle.c_str();
        if (p.id == "tutorial") return "新兵训练 (7)";
        if (p.id == "world1")   return "涂鸦大陆 (18+18)";
        if (p.id == "world2")   return "工业禁区 (18+18)";
        if (p.id == "world3")   return "粘土小镇 (18+18)";
        if (p.id == "extra")    return "11 个隐藏关卡";
        if (p.id == "hybrid")   return "9 个全机制混合关";
        if (p.id == "bonus1")   return "复古都市";
        if (p.id == "bonus2")   return "迷你男孩";
        if (p.id == "bonus3")   return "8位像素";
        if (p.id == "bonus4")   return "黑白世界";
        if (p.id == "bonus5")   return "掌机风";
        if (p.id == "bonus6")   return "唯一之光";
        return p.subtitle.c_str();
    }

    constexpr const char* kHeroBannerSprites[8] = {
        "2x_name_ico_minidash",
        "2x_name_ico_demon",
        "2x_name_ico_jario",
        "2x_name_ico_slicker",
        "2x_name_ico_superstar",
        "2x_name_ico_stickman",
        "2x_name_ico_zombie",
        "2x_name_ico_possibleguy"
    };

    // Shared Indie-Arcade Beveled UI Kit (single-batch gradients, 2-step font fit to prevent bucket churn)
    float FitFontScale(const HgeFont& font, std::string_view text, float baseScale, float maxW, float maxH = 0.0f, float* outWidth = nullptr) {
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

    void DrawTextCenteredInBox(const HgeFont& font, float x, float y, float w, float h,
                               std::string_view text, float baseScale, const Color4& col,
                               float padX = 8.0f, float padY = 2.5f) {
        float tw = 0.0f;
        float sc = FitFontScale(font, text, baseScale, std::max(4.0f, w - padX), std::max(4.0f, h - padY), &tw);
        float th = font.GetLineHeight(sc);
        font.Render(x + (w - tw) * 0.5f, y + (h - th) * 0.5f, text, sc, UiTheme::MapText(col));
    }

    void DrawTextLeftInBox(const HgeFont& font, float x, float y, float w, float h,
                           std::string_view text, float baseScale, const Color4& col,
                           float padL = 8.0f, float padR = 6.0f, float padY = 2.5f) {
        float sc = FitFontScale(font, text, baseScale, std::max(4.0f, w - padL - padR), std::max(4.0f, h - padY));
        float th = font.GetLineHeight(sc);
        font.Render(x + padL, y + (h - th) * 0.5f, text, sc, UiTheme::MapText(col));
    }

    void DrawArcadePanel(float x, float y, float w, float h,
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
                                  {brd.r, brd.g, brd.b, 0.24f});
        }
        WinPlatform::DrawQuad(x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, UiTheme::MapFrameOutline(0.90f));
        WinPlatform::DrawQuad(x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, brd);
        WinPlatform::DrawGradientQuad(x, y, w, h, tBg, bBg);
        float glossH = std::max(2.0f, h * 0.34f);
        WinPlatform::DrawGradientQuad(x, y, w, glossH, {1.0f, 1.0f, 1.0f, 0.11f * gs}, {1.0f, 1.0f, 1.0f, 0.0f});
        WinPlatform::DrawQuad(x, y, w, 1.0f, {1.0f, 1.0f, 1.0f, 0.24f * gs});
        WinPlatform::DrawQuad(x, y + h - 1.0f, w, 1.0f, {0.0f, 0.0f, 0.0f, UiTheme::IsLightSkin() ? 0.18f : 0.28f});
    }

    void DrawHudShadowText(const HgeFont& font, float x, float y,
                           std::string_view text, float scale, const Color4& col,
                           bool lightInkPaper = false) {
        if (lightInkPaper) {
            const float maxCh = std::max(col.r, std::max(col.g, col.b));
            const float minCh = std::min(col.r, std::min(col.g, col.b));
            const float sat = (maxCh > 1e-4f) ? (maxCh - minCh) / maxCh : 0.0f;
            const bool isRed    = (sat > 0.25f && col.r > col.g * 1.30f && col.r > col.b * 1.30f);
            const bool isGreen  = (sat > 0.22f && col.g > col.r * 1.22f && col.g > col.b * 1.15f);
            const bool isYellow = (sat > 0.25f && col.r > 0.68f && col.g > 0.58f && col.b < 0.62f);
            Color4 inkCol{ 0.10f, 0.11f, 0.10f, col.a };
            if (isYellow || isRed) inkCol = { 0.74f, 0.14f, 0.10f, col.a };
            else if (isGreen)      inkCol = { 0.12f, 0.36f, 0.28f, col.a };
            font.Render(x, y, text, scale, inkCol);
            return;
        }
        if (font.GetEffectMode() != 0) {
            font.Render(x, y, text, scale, col);
            return;
        }
        font.Render(x + 0.5f, y + 0.5f, text, scale, { 0.01f, 0.02f, 0.05f, 0.72f * col.a });
        font.Render(x, y, text, scale, col);
    }

    float DrawHudTextLeft(const HgeFont& font, float x, float y, float h,
                          std::string_view text, float baseScale, const Color4& col,
                          float maxW = 240.0f, bool lightInkPaper = false) {
        float tw = 0.0f;
        float sc = FitFontScale(font, text, baseScale, std::max(8.0f, maxW), std::max(4.0f, h), &tw);
        float th = font.GetLineHeight(sc);
        DrawHudShadowText(font, x, y + (h - th) * 0.5f, text, sc, col, lightInkPaper);
        return tw;
    }

    void DrawHudTextCentered(const HgeFont& font, float x, float y, float w, float h,
                             std::string_view text, float baseScale, const Color4& col,
                             float padX = 4.0f, bool lightInkPaper = false) {
        float tw = 0.0f;
        float sc = FitFontScale(font, text, baseScale, std::max(4.0f, w - padX), std::max(4.0f, h), &tw);
        float th = font.GetLineHeight(sc);
        DrawHudShadowText(font, x + (w - tw) * 0.5f, y + (h - th) * 0.5f, text, sc, col, lightInkPaper);
    }

    float DrawHudTextRight(const HgeFont& font, float rightX, float y, float h,
                           std::string_view text, float baseScale, const Color4& col,
                           float maxW = 240.0f, bool lightInkPaper = false) {
        float tw = 0.0f;
        float sc = FitFontScale(font, text, baseScale, std::max(8.0f, maxW), std::max(4.0f, h), &tw);
        float th = font.GetLineHeight(sc);
        DrawHudShadowText(font, rightX - tw, y + (h - th) * 0.5f, text, sc, col, lightInkPaper);
        return tw;
    }

    void DrawHudGhostBtn(float x, float y, float w, float h,
                         bool hovered, bool active, const Color4& accentCol) {
        if (!hovered && !active) return;
        Color4 tint = active ? Color4{accentCol.r, accentCol.g, accentCol.b, 0.22f}
                             : Color4{1.0f, 1.0f, 1.0f, 0.14f};
        WinPlatform::DrawQuad(x, y, w, h, tint);
        WinPlatform::DrawQuad(x + 2.0f, y + h - 1.2f, std::max(2.0f, w - 4.0f), 1.2f,
                              {accentCol.r, accentCol.g, accentCol.b, active ? 0.92f : 0.72f});
    }

    void DrawFrostedDock(float x, float y, float w, float h,
                         const Color4& accentCol, float alpha = 0.78f) {
        WinPlatform::DrawGradientQuad(x, y, w, h,
                                      {0.03f, 0.05f, 0.10f, alpha},
                                      {0.02f, 0.03f, 0.07f, std::min(0.92f, alpha + 0.08f)});
        WinPlatform::DrawQuad(x, y, w, 0.8f, {1.0f, 1.0f, 1.0f, 0.18f});
        WinPlatform::DrawQuad(x, y + h - 0.8f, w, 0.8f, {1.0f, 1.0f, 1.0f, 0.12f});
        WinPlatform::DrawQuad(x, y, 0.8f, h, {1.0f, 1.0f, 1.0f, 0.12f});
        WinPlatform::DrawQuad(x + w - 0.8f, y, 0.8f, h, {1.0f, 1.0f, 1.0f, 0.12f});
        WinPlatform::DrawGradientQuadH(x + 6.0f, y + h - 1.4f, std::max(4.0f, w - 12.0f), 1.4f,
                                       {accentCol.r, accentCol.g, accentCol.b, 0.85f},
                                       {accentCol.r, accentCol.g, accentCol.b, 0.18f});
    }

    void DrawArcadeButton(float x, float y, float w, float h,
                          const Color4& topBg, const Color4& botBg,
                          const Color4& borderCol, bool selected, float pulse = 0.0f) {
        float lift = selected ? 1.5f : 0.0f;
        float by = y - lift;
        Color4 bCol = borderCol;
        if (selected) {
            float g = 0.85f + 0.15f * pulse;
            bCol = UiTheme::MapBorder({
                std::min(1.0f, 0.92f + 0.08f * g),
                std::min(1.0f, 0.80f + 0.18f * g),
                0.24f,
                1.0f
            }, true);
        }
        DrawArcadePanel(x, by, w, h, topBg, botBg, bCol, selected ? 3.5f : 2.0f, selected);
        if (selected) {
            WinPlatform::DrawQuad(x + 2.0f, by + h - 2.5f, w - 4.0f, 1.5f, {bCol.r, bCol.g, bCol.b, 0.72f});
        }
    }

    void DrawTopBar(float baseW, float h) {
        Color4 tbTop, tbBot, tbEdge, tbMid;
        UiTheme::GetTopBarStyle(tbTop, tbBot, tbEdge, tbMid);
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, h, tbTop, tbBot);
        WinPlatform::DrawGradientQuadH(0.0f, h - 1.5f, baseW * 0.5f, 1.5f, tbEdge, tbMid);
        WinPlatform::DrawGradientQuadH(baseW * 0.5f, h - 1.5f, baseW * 0.5f, 1.5f, tbMid, tbEdge);
        UiTheme::DrawHazardStripeBar(0.0f, h - 2.0f, baseW, 2.0f, 0.90f);
        WinPlatform::DrawGradientQuad(0.0f, h, baseW, 5.0f, {0.0f, 0.0f, 0.0f, 0.32f}, {0.0f, 0.0f, 0.0f, 0.0f});
    }

    void DrawBottomBar(float baseW, float y, float h) {
        Color4 bbTop, bbBot, bbEdge, bbMid;
        UiTheme::GetBottomBarStyle(bbTop, bbBot, bbEdge, bbMid);
        WinPlatform::DrawGradientQuad(0.0f, y, baseW, h, bbTop, bbBot);
        WinPlatform::DrawGradientQuadH(0.0f, y, baseW * 0.5f, 1.0f, bbEdge, bbMid);
        WinPlatform::DrawGradientQuadH(baseW * 0.5f, y, baseW * 0.5f, 1.0f, bbMid, bbEdge);
        UiTheme::DrawHazardStripeBar(0.0f, y, baseW, 2.0f, 0.86f);
    }

    void DrawProgressBar(float x, float y, float w, float h, float pct,
                         const Color4& fillTop, const Color4& fillBot) {
        float p = std::max(0.0f, std::min(1.0f, pct));
        WinPlatform::DrawQuad(x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, UiTheme::MapFrameOutline(0.86f));
        WinPlatform::DrawQuad(x, y, w, h, UiTheme::MapRecessWell({0.10f, 0.15f, 0.24f, 0.95f}));
        if (p > 0.005f) {
            float fw = std::max(2.0f, w * p);
            WinPlatform::DrawGradientQuad(x, y, fw, h, UiTheme::MapAccentFill(fillTop), UiTheme::MapAccentFill(fillBot));
            WinPlatform::DrawQuad(x, y, fw, std::max(1.0f, h * 0.32f), {1.0f, 1.0f, 1.0f, 0.28f * UiTheme::GetGlossScale()});
        }
    }

    void DrawSectionBanner(const HgeFont& font, float x, float y, float maxTextW, float h,
                           float rightEdgeX, std::string_view text, float baseScale,
                           const Color4& txtCol, const Color4& ruleCol, bool warmAccent) {
        float tw = 0.0f;
        float sc = FitFontScale(font, text, baseScale, std::max(8.0f, maxTextW - 4.0f), std::max(4.0f, h - 1.0f), &tw);
        float th = font.GetLineHeight(sc);
        float ruleStartX = x + tw + 8.0f;
        if (UiTheme::IsLightSkin()) {
            float pillW = std::min(maxTextW + 8.0f, tw + 12.0f);
            DrawArcadePanel(x - 3.0f, y, pillW, h,
                            {0.10f, 0.15f, 0.24f, 0.95f}, {0.06f, 0.10f, 0.18f, 0.95f},
                            warmAccent ? Color4{0.92f, 0.74f, 0.24f, 0.92f} : Color4{0.42f, 0.56f, 0.74f, 0.88f},
                            1.0f, false);
            font.Render(x + (pillW - tw) * 0.5f - 3.0f, y + (h - th) * 0.5f, text, sc, UiTheme::MapText(txtCol));
            ruleStartX = x - 3.0f + pillW + 4.0f;
        } else {
            font.Render(x, y + (h - th) * 0.5f, text, sc, UiTheme::MapText(txtCol));
        }
        float ruleW = rightEdgeX - ruleStartX;
        if (ruleW > 8.0f) {
            Color4 rc = UiTheme::MapBorder(ruleCol, warmAccent);
            WinPlatform::DrawGradientQuadH(ruleStartX, y + h * 0.5f, ruleW, 1.2f,
                                           {rc.r, rc.g, rc.b, 0.65f}, {rc.r, rc.g, rc.b, 0.0f});
        }
    }

    void DrawInkSunDisc(float cx, float cy, float radius, const Color4& coreCol, const Color4& edgeCol) {
        constexpr int kSegs = 24;
        constexpr float kStep = 2.0f * 3.14159265f / (float)kSegs;
        for (int i = 0; i < kSegs; ++i) {
            float a0 = (float)i * kStep;
            float a1 = (float)(i + 1) * kStep;
            WinPlatform::DrawTriangle(cx, cy, coreCol,
                                      cx + std::cos(a0) * radius, cy + std::sin(a0) * radius, edgeCol,
                                      cx + std::cos(a1) * radius, cy + std::sin(a1) * radius, edgeCol);
        }
    }

    void GetMainMenuCardRect(int idx, float ox, float& x, float& y, float& w, float& h) {
        if (idx == 0) {
            x = ox + 94.0f; y = 104.0f; w = 294.0f; h = 50.0f;
        } else if (idx >= 1 && idx <= 3) {
            int c = idx - 1;
            x = ox + 12.0f + (float)c * 155.0f; y = 162.0f; w = 146.0f; h = 50.0f;
        } else {
            int c = idx - 4;
            x = ox + 12.0f + (float)c * 155.0f; y = 220.0f; w = 146.0f; h = 48.0f;
        }
    }

    struct SecretCatalogItem {
        const char* sprite;
        const char* title;
    };

    // Exact 32 Secret Items matching GameRect.cpp kSecretItemSprites[0..31]
    constexpr SecretCatalogItem kSecretCatalog[32] = {
        { "secret_item_alien_egg",         "ALIEN EGG" },
        { "secret_item_angrybird",         "ANGRY BIRD" },
        { "secret_item_bejuweled",         "BEJEWELED GEM" },
        { "secret_item_bfg",               "BFG-9000" },
        { "secret_item_burger",            "SUPER BURGER" },
        { "secret_item_calculator",        "RETRO CALCULATOR" },
        { "secret_item_candy",             "SWEET CANDY" },
        { "secret_item_death_worm",        "DEATH WORM" },
        { "secret_item_finger",            "FOAM FINGER" },
        { "secret_item_fruit_ninja",       "FRUIT NINJA" },
        { "secret_item_hl_crowbar",        "CROWBAR" },
        { "secret_item_impossible",        "IMPOSSIBLE CUBE" },
        { "secret_item_joker",             "JOKER CARD" },
        { "secret_item_kenny",             "ORANGE PARKA" },
        { "secret_item_mario_cap",         "PLUMBER CAP" },
        { "secret_item_minecraft",         "CRAFT BLOCK" },
        { "secret_item_nemo",              "CLOWNFISH" },
        { "secret_item_nunchaku",          "NUNCHAKU" },
        { "secret_item_pacman",            "ARCADE CHOMPER" },
        { "secret_item_ring",              "ONE RING" },
        { "secret_item_predator_helmet",   "HUNTER HELMET" },
        { "secret_item_scissors",          "GOLDEN SCISSORS" },
        { "secret_item_scrabble",          "WORD TILE" },
        { "secret_item_shrek_cookie",      "GINGERBREAD" },
        { "secret_item_simpsons_doughnut", "PINK DONUT" },
        { "secret_item_splinter_cell",     "STEALTH GOGGLES" },
        { "secret_item_terminator",        "CYBORG SKULL" },
        { "secret_item_tetris",            "TETROMINO" },
        { "secret_item_toiletsink",        "PLUNGER" },
        { "secret_item_worms_sheep",       "SUPER SHEEP" },
        { "secret_item_zombie",            "ZOMBIE HEAD" },
        { "secret_item_knight",            "KNIGHT HELM" }
    };

    struct MissionDef {
        const char* title;
        const char* desc;
        const char* icon;
        int target;
    };

    constexpr int kMissionCount = 18;
    constexpr MissionDef kMissions[kMissionCount] = {
        { "WARMING UP",          "CLEAR 1 LEVEL",                    "2x_ach_ico_warmingup",          1 },
        { "I CAN DO THIS",       "CLEAR 18 LEVELS",                  "2x_ach_ico_icandothis",        18 },
        { "PRO GAMER",           "EARN 50 STARS",                    "2x_ach_ico_progamer",          50 },
        { "EPIC GAMER",          "EARN 150 STARS",                   "2x_ach_ico_epicgamer",        150 },
        { "I AM LEGEND",         "EARN 300 STARS",                   "2x_ach_ico_iamlegend",        300 },
        { "EASY PEASY",          "EARN 3 STARS ON 10 LEVELS",        "2x_ach_ico_easypeasy",         10 },
        { "FLASH",               "CLEAR 5 LEVELS IN UNDER 5S",       "2x_ach_ico_flash",              5 },
        { "SHROOM HUNTER",       "COLLECT 25 MUSHROOMS",             "2x_ach_ico_shroomhunter",      25 },
        { "SHROOM DESTROYER",    "COLLECT 100 MUSHROOMS",            "2x_ach_ico_shroomdestroyer",  100 },
        { "MAGIC FINDER",        "FIND 5 SECRET ITEMS",              "2x_ach_ico_magicfinder",        5 },
        { "KNOW ALL SECRETS",    "FIND ALL 32 SECRET ITEMS",         "2x_ach_ico_knowallsecrets",    32 },
        { "JUMPER",              "JUMP 250 TIMES",                   "2x_ach_ico_jumper",           250 },
        { "BALLOON MASTER",      "POP 25 BALLOONS",                  "2x_ach_ico_balloonmaster",     25 },
        { "TELEPORTATION",       "USE PORTALS 25 TIMES",             "2x_ach_ico_teleportation",     25 },
        { "SHIELDED",            "SURVIVE A HIT WITH SHIELD",        "2x_ach_ico_shielded",           1 },
        { "UNDYING",             "DIE 50 TIMES ACROSS LEVELS",       "2x_ach_ico_undying",           50 },
        { "HUMAN TORCH",         "DIE TO FIRE OR SHOCK 10 TIMES",    "2x_ach_ico_torch",             10 },
        { "POSSIBLE IMPOSSIBLE", "CLEAR THE POSSIBLE GAME",          "2x_ach_ico_possibleimpossible", 1 }
    };

    const char* GetSecretTitle(int idx) {
        int i = std::max(0, std::min(31, idx));
        if (!Loc::IsZh()) return kSecretCatalog[i].title;
        static constexpr const char* kZh[32] = {
            "外星蛋", "愤怒小鸟", "宝石迷阵", "BFG-9000", "超级汉堡", "复古计算器", "甜蜜糖果", "死亡蠕虫",
            "应援手指", "水果忍者", "物理撬棍", "不可能方块", "小丑王牌", "橙色兜帽", "水管工帽", "像素草块",
            "小丑鱼", "双节棍", "吃豆人", "至尊魔戒", "铁血头盔", "黄金剪刀", "拼字方块", "姜饼人",
            "粉红甜甜圈", "夜视护目镜", "终结者骷髅", "俄罗斯方块", "皮搋子", "超级绵羊", "僵尸头", "骑士头盔"
        };
        return kZh[i];
    }

    const char* GetMissionTitle(int idx) {
        int i = std::max(0, std::min(17, idx));
        if (!Loc::IsZh()) return kMissions[i].title;
        static constexpr const char* kZh[18] = {
            "初露锋芒", "我能做到", "职业玩家", "史诗玩家", "传奇大师", "小菜一碟",
            "闪电侠", "蘑菇猎手", "蘑菇狂魔", "秘宝寻踪", "全彩蛋大师", "跳跃达人",
            "气球克星", "传送专家", "护盾护体", "百折不挠", "火电试炼", "化不可能为可能"
        };
        return kZh[i];
    }

    const char* GetMissionDesc(int idx) {
        int i = std::max(0, std::min(17, idx));
        if (!Loc::IsZh()) return kMissions[i].desc;
        static constexpr const char* kZh[18] = {
            "通关 1 个关卡", "累计通关 18 个关卡", "累计获得 50 颗星", "累计获得 150 颗星", "累计获得 300 颗星", "10 关获得 3 星",
            "5 关在 5 秒内通关", "累计收集 25 个蘑菇", "累计收集 100 个蘑菇", "发现 5 个隐藏彩蛋", "发现全部 32 个彩蛋", "累计跳跃 250 次",
            "累计踩破 25 个气球", "累计传送 25 次", "使用护盾抵挡 1 次伤害", "累计阵亡 50 次", "火/电阵亡 10 次", "通关《不可能的游戏》"
        };
        return kZh[i];
    }

    int GetMissionProgress(const SaveSystem& save, int idx) {
        switch (idx) {
            case 0:  return save.GetCompletedCount();
            case 1:  return save.GetCompletedCount();
            case 2:  return save.GetTotalStars();
            case 3:  return save.GetTotalStars();
            case 4:  return save.GetTotalStars();
            case 5:  return save.GetThreeStarCount();
            case 6:  return save.fastClearCount;
            case 7:  return save.lifetimeMushrooms;
            case 8:  return save.lifetimeMushrooms;
            case 9:  return save.GetSecretsCount();
            case 10: return save.GetSecretsCount();
            case 11: return save.totalJumps;
            case 12: return save.totalBalloons;
            case 13: return save.totalPortals;
            case 14: return save.totalShieldUses;
            case 15: return save.totalDeaths;
            case 16: return save.totalFireDeaths + save.totalElectricDeaths;
            case 17: return save.miniGameCleared ? 1 : 0;
            default: return 0;
        }
    }
}

void GameApp::BuildWorldPacks() {
    m_packs.clear();

    WorldPack tut;
    tut.id = "tutorial";
    tut.title = "TUTORIAL";
    tut.subtitle = "BOOT CAMP (7)";
    tut.iconSprite = "2x_global_map_world_0";
    tut.bgCasual = "images/2x_background_wt.jpg";
    tut.bgmTrack = "music_gameplay_01";
    tut.casualLevels = MakeRange(41, 47);
    m_packs.push_back(tut);

    WorldPack w1;
    w1.id = "world1";
    w1.title = "WORLD 1";
    w1.subtitle = "DOODLE LAND (18+18)";
    w1.iconSprite = "2x_global_map_world_1";
    w1.bgCasual = "images/2x_map_back_world1_casual.jpg";
    w1.bgHardcore = "images/2x_map_back_world1_hardcore.jpg";
    w1.bgmTrack = "music_gameplay_01";
    w1.hasHardcore = true;
    w1.casualLevels = MakeRange(1, 18);
    w1.hardcoreLevels = MakeRange(21, 38);
    m_packs.push_back(w1);

    WorldPack w2;
    w2.id = "world2";
    w2.title = "WORLD 2";
    w2.subtitle = "INDUSTRIAL ZONE (18+18)";
    w2.iconSprite = "2x_global_map_world_2";
    w2.bgCasual = "images/2x_map_back_world2_casual.jpg";
    w2.bgHardcore = "images/2x_map_back_world2_hardcore.jpg";
    w2.bgmTrack = "music_gameplay_02";
    w2.hasHardcore = true;
    w2.casualLevels = MakeRange(51, 68);
    w2.hardcoreLevels = MakeRange(71, 88);
    m_packs.push_back(w2);

    WorldPack w3;
    w3.id = "world3";
    w3.title = "WORLD 3";
    w3.subtitle = "CLAY TOWN (18+18)";
    w3.iconSprite = "2x_global_map_world_3";
    w3.bgCasual = "images/2x_map_back_world3_casual.jpg";
    w3.bgHardcore = "images/2x_map_back_world3_hardcore.jpg";
    w3.bgmTrack = "music_gameplay_3";
    w3.hasHardcore = true;
    w3.casualLevels = MakeRange(101, 118);
    w3.hardcoreLevels = MakeRange(121, 138);
    m_packs.push_back(w3);

    WorldPack extra;
    extra.id = "extra";
    extra.title = "EXTRA";
    extra.subtitle = "11 SECRET LEVELS";
    extra.iconSprite = "2x_global_map_gift";
    extra.bgCasual = "images/2x_global_map_background.jpg";
    extra.bgmTrack = "music_gameplay_01";
    extra.casualLevels = {0, 19, 20, 39, 40, 89, 96, 97, 98, 99, 149};
    m_packs.push_back(extra);

    WorldPack hybrid;
    hybrid.id = "hybrid";
    hybrid.title = "HYBRID WORLD";
    hybrid.subtitle = "9 MIXED GAUNTLETS";
    hybrid.iconSprite = "2x_global_map_world_2";
    hybrid.bgCasual = "images/2x_global_map_background.jpg";
    hybrid.bgmTrack = "music_gameplay_02";
    hybrid.casualLevels = { 251, 252, 253, 254, 255, 256, 257, 258, 259 };
    m_packs.push_back(hybrid);

    const char* bonusSub[6] = {
        "RETRO CITY", "MINI BOY", "8 BIT",
        "BLACK & WHITE", "POCKET ZX", "ONLY ONE"
    };
    const char* bonusBg[6] = {
        "images/2x_map_back_world_bonus1.jpg",
        "images/2x_map_back_world_bonus2.jpg",
        "images/2x_map_back_world_bonus3.jpg",
        "images/2x_map_back_world_bonus4.jpg",
        "images/2x_map_back_world_bonus5.jpg",
        "images/2x_map_back_world_bonus6.png"
    };
    const char* bonusBgm[6] = {
        "music_bonusworld_01",
        "music_bonusworld_02",
        "music_bonusworld_03",
        "music_bonusworld_04",
        "music_bonusworld_05",
        "music_bonusworld_05"
    };
    for (int b = 0; b < 6; ++b) {
        WorldPack bp;
        bp.id = "bonus" + std::to_string(b + 1);
        bp.title = "BONUS " + std::to_string(b + 1);
        bp.subtitle = bonusSub[b];
        bp.iconSprite = "2x_global_map_bonus_world_" + std::to_string(b + 1);
        bp.bgCasual = bonusBg[b];
        bp.bgmTrack = bonusBgm[b];
        bp.isBonus = true;
        int startLvl = 151 + b * 10;
        bp.casualLevels = MakeRange(startLvl, startLvl + 8);
        m_packs.push_back(bp);
    }
}

bool GameApp::Init(bool enableAudioOutput) {
    m_audioPlaybackAllowed = enableAudioOutput;
    WinPlatform::SetVirtualResolution(480.0f, 320.0f);
    std::string assetsRoot = WinPlatform::FindAssetsRoot();
    if (!m_world.Init(assetsRoot)) return false;

    if (enableAudioOutput) {
        WinPlatform::InitUserDataStorage();
    }
    m_save.Load(WinPlatform::GetDefaultSavePath());
    m_inputConfig.Load();
    SetInkEditionInputConfig(&m_inputConfig);
    UiTheme::SetSkin(m_save.uiSkin);
    Loc::SetLangCode(m_save.language);
    m_world.GetAudio().SetSfxVolume(m_save.sfxVolume);
    m_world.GetAudio().SetMusicVolume(m_save.musicVolume);
    m_world.GetAudio().SetSfxEnabled(enableAudioOutput && m_save.sfxEnabled);
    m_world.GetAudio().SetMusicEnabled(enableAudioOutput && m_save.musicEnabled);
    if (enableAudioOutput && m_save.widescreen) {
        WinPlatform::SetWidescreen(true, !m_save.fullscreen);
    }
    if (enableAudioOutput && m_save.fullscreen) {
        WinPlatform::SetFullscreen(true);
    }

    if (!m_save.IsCharUnlocked(m_save.selectedCharacter)) {
        m_save.selectedCharacter = 0;
    }
    m_world.SetCharacter(m_save.selectedCharacter);
    m_world.SetMagnetEnabled(m_save.magnetUnlocked && m_save.magnetEnabled);
    m_world.SetGhostEnabled(m_save.ghostEnabled);
    m_world.SetJuiceEnabled(m_save.fxJuiceEnabled);
    m_world.SetCameraZoom(m_save.cameraZoom, true);
    m_world.RefreshFontPresets();
    const int effInitFx = UiTheme::IsLightSkin() ? 0 : m_save.fontEffect;
    m_world.ApplyFontConfig(m_save.fontPreset, m_save.fontScale, effInitFx);
    SyncShaderVfxFromSave();
    m_world.SetHitstopEnabled(enableAudioOutput);

    BuildWorldPacks();
    BuildLevelMetaAndUpgradeLegacyGold();
    RefreshGhostCache();
    if (const Texture* t = m_world.GetAtlases().LoadStandalone("images/2x_global_map_background.jpg")) {
        m_mapBgTex = *t;
    }
    if (const Texture* t = m_world.GetAtlases().LoadStandalone("images/2x_shop_background.jpg")) {
        m_shopBgTex = *t;
    }
    if (const Texture* t = m_world.GetAtlases().LoadStandalone("images/2x_achsecrets_background.png")) {
        m_achBgTex = *t;
    }
    if (const Texture* t = m_world.GetAtlases().LoadStandalone("images/2x_menu_yellow_pod.png")) {
        m_menuPodTex = *t;
    }
    if (const Texture* t = m_world.GetAtlases().LoadStandalone("images/menu_bird1-1.png")) {
        m_menuBirdTex = *t;
    }

    m_inkSession.Init(WinPlatform::GetSavesDir() + "/ink_save.cfg");
    SyncActiveUiSkin();

    if (!m_world.LoadLevel(1)) {
        m_world.LoadLevel(0);
    }
    m_prevLevelDeaths = 0;
    SyncCurrentWorldFromLevel(m_world.GetCurrentLevel());
    SetScreen(AppScreen::Launcher);
    return true;
}

void GameApp::BuildLevelMetaAndUpgradeLegacyGold() {
    m_levelMetaCache.clear();
    m_maxEarnableStars = 0;
    std::string assetsRoot = WinPlatform::FindAssetsRoot();
    auto scanList = [&](const std::vector<int>& lvls) {
        for (int lv : lvls) {
            if (m_levelMetaCache.count(lv)) continue;
            LevelLoader::LevelMeta meta;
            if (LevelLoader::ReadLevelMeta(assetsRoot, lv, meta)) {
                m_levelMetaCache[lv] = meta;
                if (meta.hasExitDoor) m_maxEarnableStars += 3;
            }
        }
    };
    for (const auto& p : m_packs) {
        scanList(p.casualLevels);
        scanList(p.hardcoreLevels);
    }
    RunLegacyGoldUpgradeCheck();
}

void GameApp::RunLegacyGoldUpgradeCheck() {
    bool anyUpgraded = false;
    for (const auto& kv : m_levelMetaCache) {
        const LevelRecord* rec = m_save.GetRecord(kv.first);
        if (rec && rec->completed && rec->stars == 3 && rec->bestTime > 0.01f &&
            kv.second.goldTime > 0.5f && rec->bestTime <= kv.second.goldTime) {
            if (m_save.UpgradeRecordToGold(kv.first)) {
                anyUpgraded = true;
            }
        }
    }
    if (anyUpgraded && m_audioPlaybackAllowed) {
        m_save.Save();
    }
}

void GameApp::RefreshGhostCache() {
    m_cachedGhostLevels.clear();
    for (const auto& p : m_packs) {
        for (int lv : p.casualLevels) {
            if (World::HasSavedGhostFile(lv)) m_cachedGhostLevels.insert(lv);
        }
        for (int lv : p.hardcoreLevels) {
            if (World::HasSavedGhostFile(lv)) m_cachedGhostLevels.insert(lv);
        }
    }
}

void GameApp::SetScreen(AppScreen s) {
    AppScreen prev = m_screen;
    m_screen = s;
    m_menuMouseX = -1.0f;
    m_menuMouseY = -1.0f;
    if (prev == AppScreen::LevelEditor && s != AppScreen::LevelEditor) {
        m_editor.OnFocusLost();
    }
    if (prev == AppScreen::InkLevelEditor && s != AppScreen::InkLevelEditor) {
        m_inkEditor.OnFocusLost();
    }
    if (s != AppScreen::Playing) {
        m_miniJukeboxOpen = false;
        FlushPendingZoomSave();
        m_mouseIdleTimer = 0.0f;
        WinPlatform::SetCursorVisible(true);
        m_lastHorizDir = 0;
        m_prevRawLeft = false;
        m_prevRawRight = false;
        m_peekHoldTimer = 0.0f;
        m_world.GetAudio().SetMusicPitchScale(1.0f);
    }
    if (s == AppScreen::Paused) {
        m_world.GetAudio().SetEnvironmentFilter(0.65f, 0.0f);
    } else if (prev == AppScreen::Paused) {
        m_world.GetAudio().SetEnvironmentFilter(0.0f, 0.0f);
    }
    if (s != AppScreen::Playing && s != AppScreen::Paused && s != AppScreen::LevelComplete &&
        !(s == AppScreen::CharacterShop && m_shopReturnScreen == AppScreen::Paused) &&
        !(s == AppScreen::Jukebox && m_jukeboxReturnScreen == AppScreen::Playing)) {
        AbortWorldRush();
        m_editorPlaytest = false;
        m_inkEditorPlaytest = false;
        m_inkSession.Exit(m_world);
    }
    SyncTuningProfile(IsInkTuningContext());
    SyncActiveUiSkin();
    if (s == AppScreen::LevelSelect) {
        RefreshGhostCache();
    }
    if (s == AppScreen::LevelEditor) {
        m_editorPlaytest = false;
        m_inkEditorPlaytest = false;
        m_editor.Init(m_world.GetAtlases(), WinPlatform::FindAssetsRoot());
    }
    if (s == AppScreen::InkLevelEditor) {
        m_editorPlaytest = false;
        m_inkEditorPlaytest = false;
        m_world.EnsureInkCyberTexturesLoaded();
        m_inkEditor.Init(m_world);
    }
    if (s == AppScreen::Jukebox) {
        const auto& bgmList = AudioSystem::GetJukeboxBgmCatalog();
        const std::string& cur = m_world.GetAudio().GetCurrentMusic();
        for (size_t i = 0; i < bgmList.size(); ++i) {
            if (cur == bgmList[i].id) { m_jukeboxBgmIdx = (int)i; break; }
        }
        std::memset(m_jukeboxPeakHold, 0, sizeof(m_jukeboxPeakHold));
    } else if (prev == AppScreen::Jukebox) {
        m_world.GetAudio().SetMusicPaused(false);
        m_world.GetAudio().StopAllSfx();
    }
    if (m_audioPlaybackAllowed && prev != s && s != AppScreen::Paused && prev != AppScreen::Paused) {
        m_fadeAlpha = 0.55f;
    }
    if (s == AppScreen::Paused) {
        m_pauseCursor = 0;
        if (prev != AppScreen::Paused) m_world.GetAudio().PlaySoundEffect("panel_move");
    }
    if (s == AppScreen::LevelComplete) {
        m_endCursor = 0;
        m_endAnimTimer = 0.0f;
        m_sealImpactPlayed = false;
        if (prev != AppScreen::LevelComplete) {
            m_world.GetAudio().PlaySoundEffect("teeth_panel1");
            if (!m_rushFinished && !m_lastWasPracticeRun && m_lastEarnedStars >= 4) {
                m_world.GetAudio().PlaySoundEffect("achievment_unlock");
            }
        }
    }
    const bool lightFontSurface = UiTheme::IsLightSkin() || m_inkSession.IsLightHudSurface(m_world);
    const int wantFontFx = lightFontSurface ? 0 : m_save.fontEffect;
    if (m_world.GetFont().GetEffectMode() != wantFontFx) {
        m_world.ApplyFontConfig(m_save.fontPreset, m_save.fontScale, wantFontFx);
    }
    SyncMusicForCurrentState();
}

void GameApp::ResolveSocd(bool rawLeft, bool rawRight, bool prevLeft, bool prevRight,
                          int& lastDir, bool& outLeft, bool& outRight) {
    if (rawLeft && !prevLeft) lastDir = -1;
    if (rawRight && !prevRight) lastDir = 1;
    if (rawLeft && rawRight) {
        if (lastDir < 0) { outLeft = true; outRight = false; }
        else if (lastDir > 0) { outLeft = false; outRight = true; }
        else { outLeft = false; outRight = false; }
    } else {
        outLeft = rawLeft;
        outRight = rawRight;
        if (!rawLeft && !rawRight) lastDir = 0;
        else if (rawLeft) lastDir = -1;
        else if (rawRight) lastDir = 1;
    }
}

void GameApp::SyncMusicForCurrentState() {
    if (!m_audioPlaybackAllowed) return;
    const WorldTuning& tun = m_world.GetTuning();
    // Exact NDK SwitchSoundtrack: all menu/map/shop/secrets/missions screens play minidash_theme seamlessly!
    // (world_select.ogg is a 0.4s one-shot SFX triggered when selecting a world, NOT looping BGM!)
    if (m_screen == AppScreen::Jukebox) {
        return; // Jukebox owns BGM/SFX playback directly
    }
    if (m_screen == AppScreen::Launcher || m_screen == AppScreen::MainMenu || m_screen == AppScreen::InkHub ||
        m_screen == AppScreen::WorldSelect ||
        m_screen == AppScreen::LevelSelect || m_screen == AppScreen::CharacterShop ||
        m_screen == AppScreen::SecretsGallery || m_screen == AppScreen::MissionsList ||
        m_screen == AppScreen::LevelEditor || m_screen == AppScreen::InkLevelEditor) {
        if (tun.bgmOverride >= 0) {
            m_world.GetAudio().PlayMusic(ThemeCatalog::GetBgmTrack(tun.bgmOverride));
            m_world.GetAudio().StopMusicOverlay();
        } else if (m_screen == AppScreen::InkHub || m_screen == AppScreen::InkLevelEditor) {
            m_world.GetAudio().PlayMusic("ink_bgm_guqin");
            m_world.GetAudio().StopMusicOverlay();
        } else {
            m_world.GetAudio().PlayMusic("minidash_theme");
            m_world.GetAudio().StopMusicOverlay();
        }
    } else if (m_screen == AppScreen::Playing || m_screen == AppScreen::Paused || m_screen == AppScreen::LevelComplete) {
        const auto& jbBgms = AudioSystem::GetJukeboxBgmCatalog();
        if (m_inGameBgmTrackIdx >= 0 && m_inGameBgmTrackIdx < (int)jbBgms.size()) {
            m_world.GetAudio().PlayMusic(jbBgms[(size_t)m_inGameBgmTrackIdx].id);
            m_world.GetAudio().StopMusicOverlay();
        } else if (tun.bgmOverride >= 0) {
            m_world.GetAudio().PlayMusic(ThemeCatalog::GetBgmTrack(tun.bgmOverride));
            m_world.GetAudio().StopMusicOverlay();
        } else if (tun.themeOverride >= 0) {
            m_world.GetAudio().PlayMusic(ThemeCatalog::GetThemeBgmTrack(tun.themeOverride));
            m_world.GetAudio().StopMusicOverlay();
        } else if (m_inkSession.IsActive()) {
            const bool isDrumBoss = (m_world.IsInkBossActive() && m_world.GetInkBossType() == 11) ||
                                    (!m_inkSession.IsCustomPlaytest() && m_inkSession.GetStageIndex() == 37);
            if (isDrumBoss) {
                m_world.GetAudio().PlayMusic("ink_bgm_drum_boss");
                m_world.GetAudio().StopMusicOverlay();
            } else {
                m_world.GetAudio().PlayMusic("ink_bgm_zen");
                if (m_screen == AppScreen::Playing) {
                    m_world.GetAudio().PlayMusicOverlay("ink_bgm_cyber_layer", m_world.GetInkCombatIntensity());
                } else {
                    m_world.GetAudio().SetMusicOverlayGain(0.0f);
                }
            }
        } else if (m_editorPlaytest) {
            m_world.GetAudio().PlayMusic(ThemeCatalog::GetThemeBgmTrack(m_editor.GetThemeIndex()));
            m_world.GetAudio().StopMusicOverlay();
        } else if (m_selectedPack >= 0 && m_selectedPack < (int)m_packs.size()) {
            m_world.GetAudio().PlayMusic(m_packs[m_selectedPack].bgmTrack);
            m_world.GetAudio().StopMusicOverlay();
        }
    }
}

void GameApp::EvaluateMissions() {
    for (int i = 0; i < kMissionCount; ++i) {
        if (m_save.HasMission(i)) continue;
        if (GetMissionProgress(m_save, i) >= kMissions[i].target) {
            if (m_save.UnlockMission(i)) {
                m_missionToastTimer = 3.2f;
                m_missionToastTitle = GetMissionTitle(i);
                m_missionToastIcon = kMissions[i].icon;
                m_world.GetAudio().PlaySoundEffect("achievment_unlock");
            }
        }
    }
}

bool GameApp::LoadLevel(int lvl) {
    m_world.SetCharacter(m_save.selectedCharacter);
    m_world.SetMagnetEnabled(m_save.magnetUnlocked && m_save.magnetEnabled);
    m_world.SetGhostEnabled(m_save.ghostEnabled);
    m_world.SetJuiceEnabled(m_save.fxJuiceEnabled);
    m_world.SetHitstopEnabled(m_audioPlaybackAllowed);
    if (!m_world.LoadLevel(lvl)) return false;
    m_prevLevelDeaths = 0;
    if (!m_rushActive) {
        SyncCurrentWorldFromLevel(lvl);
    }
    return true;
}

void GameApp::StartLevel(int lvl) {
    m_editorPlaytest = false;
    m_inkEditorPlaytest = false;
    m_inkSession.Exit(m_world);
    SyncTuningProfile(false);
    m_rushActive = false;
    m_rushFinished = false;
    if (LoadLevel(lvl)) {
        SetScreen(AppScreen::Playing);
    }
}

void GameApp::StartInkEngineStage(int stageIdx) {
    m_editorPlaytest = false;
    m_inkEditorPlaytest = false;
    m_rushActive = false;
    m_rushFinished = false;
    m_inkSession.AbortBossRush();
    SyncTuningProfile(true);
    if (m_inkSession.EnterStage(stageIdx, m_world, m_audioPlaybackAllowed,
                                m_save.fxJuiceEnabled, m_audioPlaybackAllowed)) {
        m_world.SetInkBossRushActive(false);
        m_prevLevelDeaths = 0;
        SetScreen(AppScreen::Playing);
    }
}

void GameApp::StartInkBossRush() {
    m_editorPlaytest = false;
    m_inkEditorPlaytest = false;
    m_rushActive = false;
    m_rushFinished = false;
    SyncTuningProfile(true);
    if (m_inkSession.StartBossRush(m_world, m_audioPlaybackAllowed,
                                   m_save.fxJuiceEnabled, m_audioPlaybackAllowed)) {
        m_world.SetInkBossRushActive(true);
        m_prevLevelDeaths = 0;
        SetScreen(AppScreen::Playing);
        char buf[64];
        std::snprintf(buf, sizeof(buf), Loc::L("PANTHEON 1/%d  -  %s", "首领试炼 1/%d  -  %s"),
                      m_inkSession.GetBossRushCount(), m_inkSession.GetCurrentBossRushName(Loc::IsZh()));
        ShowActionToast(buf, {1.0f, 0.86f, 0.30f, 1.0f});
    }
}

void GameApp::StartInkEditorPlaytest() {
    LevelFileData playData = m_inkEditor.GetLevelData();
    float ovX = 0.0f, ovY = 0.0f;
    const bool fromCursor = m_inkEditor.ConsumePlaytestSpawnOverride(ovX, ovY);
    if (fromCursor) {
        InkLevelEditor::WriteFooterInt(playData.footer, 56, (int)std::round(ovX));
        InkLevelEditor::WriteFooterInt(playData.footer, 60, (int)std::round(ovY));
    }
    m_editorPlaytest = false;
    m_rushActive = false;
    m_rushFinished = false;
    SyncTuningProfile(true);
    if (m_inkSession.EnterCustomStage(playData, m_inkEditor.GetMood(), m_inkEditor.GetBgIdx(),
                                      m_inkEditor.GetCurrentLevelDisplayName(), m_world,
                                      m_audioPlaybackAllowed, m_save.fxJuiceEnabled, m_audioPlaybackAllowed)) {
        m_inkEditorPlaytest = true;
        m_prevLevelDeaths = 0;
        SetScreen(AppScreen::Playing);
        ShowActionToast(fromCursor
            ? Loc::L("PLAYTEST FROM CURSOR  -  [F5] EDIT", "光标处试玩  -  按 [F5] 返回编辑")
            : Loc::L("CYBER-INK PLAYTEST  -  [F5] EDIT", "赛博水墨试玩  -  按 [F5] 返回编辑"),
            fromCursor ? Color4{0.42f, 0.96f, 1.0f, 1.0f} : Color4{0.42f, 1.0f, 0.64f, 1.0f});
    } else {
        m_inkEditorPlaytest = false;
        ShowActionToast(Loc::L("LEVEL EMPTY - ADD BLOCKS FIRST", "关卡为空，请先放置图块"), {1.0f, 0.45f, 0.35f, 1.0f});
    }
}

int GameApp::GetSecretIndexForLevel(int lvl) {
    // Exact 32 secret item locations verified across all 180 campaign levels (tid=99)
    switch (lvl) {
        case 1:   return 15; case 4:   return 8;  case 7:   return 4;  case 10:  return 19;
        case 16:  return 28; case 17:  return 12; case 27:  return 11; case 30:  return 27;
        case 31:  return 16; case 41:  return 18; case 53:  return 22; case 54:  return 2;
        case 59:  return 31; case 62:  return 10; case 64:  return 5;  case 68:  return 25;
        case 71:  return 3;  case 78:  return 14; case 87:  return 30; case 105: return 1;
        case 110: return 23; case 112: return 9;  case 114: return 29; case 118: return 24;
        case 126: return 20; case 131: return 7;  case 138: return 6;  case 158: return 0;
        case 168: return 21; case 174: return 13; case 182: return 26; case 195: return 17;
        default:  return -1;
    }
}

std::string GameApp::ActiveRushKey() const {
    if (m_selectedPack < 0 || m_selectedPack >= (int)m_packs.size()) return "world1_c";
    const WorldPack& p = m_packs[(size_t)m_selectedPack];
    return p.id + ((p.hasHardcore && m_hardcoreMode) ? "_h" : "_c");
}

void GameApp::ToggleLanguage() {
    Loc::ToggleLang();
    m_save.language = Loc::GetLangCode();
    if (m_audioPlaybackAllowed) m_save.Save();
    m_world.GetAudio().PlaySoundEffect("mouseup");
    ShowActionToast(Loc::L("LANGUAGE: ENGLISH  [F9]", "语言已切换: 简体中文  [F9]"),
                    Loc::IsZh() ? Color4{0.46f, 1.0f, 0.62f, 1.0f} : Color4{0.42f, 0.94f, 1.0f, 1.0f});
}

int GameApp::GetActiveUiSkin() const {
    if (m_screen == AppScreen::Launcher) return m_save.launcherUiSkin;
    if (IsInkTuningContext()) return m_inkSession.GetUiSkin();
    return m_save.uiSkin;
}

void GameApp::SyncActiveUiSkin() {
    const int target = GetActiveUiSkin();
    UiTheme::SetSkin(target);
    const int effFontFx = (UiTheme::IsLightSkin() || m_inkSession.IsLightHudSurface(m_world)) ? 0 : m_save.fontEffect;
    m_world.ApplyFontConfig(m_save.fontPreset, m_save.fontScale, effFontFx);
}

void GameApp::SetUiSkin(int skinIdx) {
    m_save.uiSkin = std::max(0, std::min(UiTheme::kSkinCount - 1, skinIdx));
    if (m_screen != AppScreen::Launcher && !IsInkTuningContext()) {
        SyncActiveUiSkin();
    } else if (!m_audioPlaybackAllowed) {
        UiTheme::SetSkin(m_save.uiSkin);
        const int effFontFx = (UiTheme::IsLightSkin() || m_inkSession.IsLightHudSurface(m_world)) ? 0 : m_save.fontEffect;
        m_world.ApplyFontConfig(m_save.fontPreset, m_save.fontScale, effFontFx);
    }
    if (m_audioPlaybackAllowed) m_save.Save();
}

void GameApp::SetLauncherUiSkin(int skinIdx) {
    m_save.launcherUiSkin = std::max(0, std::min(UiTheme::kSkinCount - 1, skinIdx));
    if (m_screen == AppScreen::Launcher) {
        SyncActiveUiSkin();
    }
    if (m_audioPlaybackAllowed) m_save.Save();
}

void GameApp::SetInkUiSkin(int skinIdx) {
    m_inkSession.SetUiSkin(skinIdx, m_audioPlaybackAllowed);
    if (IsInkTuningContext()) {
        SyncActiveUiSkin();
    }
}

void GameApp::SetMiniJukeboxOpen(bool open) {
    m_miniJukeboxOpen = open;
    if (open) {
        std::memset(m_miniJukeboxPeakHold, 0, sizeof(m_miniJukeboxPeakHold));
        m_mouseIdleTimer = 0.0f;
        WinPlatform::SetCursorVisible(true);
    }
}

void GameApp::SetInGameBgmTrack(int trackIdx) {
    const auto& bgms = AudioSystem::GetJukeboxBgmCatalog();
    if (trackIdx < 0 || trackIdx >= (int)bgms.size()) {
        m_inGameBgmTrackIdx = -1;
        m_world.GetAudio().SetMusicPaused(false);
        SyncMusicForCurrentState();
        return;
    }
    m_inGameBgmTrackIdx = trackIdx;
    WorldTuning t = m_world.GetTuning();
    if (t.bgmOverride != -1) {
        t.bgmOverride = -1;
        m_world.SetTuning(t);
    }
    if (!m_save.musicEnabled) {
        m_save.musicEnabled = true;
        if (m_save.musicVolume < 0.05f) m_save.musicVolume = 0.50f;
        m_world.GetAudio().SetMusicVolume(m_save.musicVolume);
        m_world.GetAudio().SetMusicEnabled(m_audioPlaybackAllowed);
        if (m_audioPlaybackAllowed) m_save.Save();
    }
    m_world.GetAudio().SetMusicPaused(false);
    if (m_audioPlaybackAllowed) {
        m_world.GetAudio().PlayMusicForceRestart(bgms[(size_t)trackIdx].id);
    }
}

void GameApp::ShowActionToast(const std::string& msg, const Color4& col) {
    m_actionToastText = msg;
    m_actionToastColor = col;
    m_actionToastTimer = 2.2f;
}

void GameApp::StartWorldRush() {
    if (m_selectedPack < 0 || m_selectedPack >= (int)m_packs.size()) return;
    if (m_packs[(size_t)m_selectedPack].id == "extra") return; // Extra contains dev/sandbox levels without exit doors
    const auto& lvls = ActiveLevelList();
    if (lvls.empty()) return;
    m_editorPlaytest = false;
    m_inkSession.Exit(m_world);
    m_rushActive = true;
    m_rushFinished = false;
    m_rushWasNewBest = false;
    m_rushLevelIdx = 0;
    m_rushTotalTime = 0.0f;
    m_rushTotalDeaths = 0;
    if (LoadLevel(lvls[0])) {
        m_selectedSlot = 0;
        SetScreen(AppScreen::Playing);
        char buf[64];
        std::snprintf(buf, sizeof(buf), Loc::L("WORLD RUSH STARTED  (1/%d)!", "连战模式开始  (1/%d)!"), (int)lvls.size());
        ShowActionToast(buf, {1.0f, 0.86f, 0.25f, 1.0f});
    } else {
        m_rushActive = false;
    }
}

void GameApp::AbortWorldRush() {
    m_rushActive = false;
    m_rushFinished = false;
}

bool GameApp::QuickSwitchHero() {
    if (m_inkSession.IsActive()) return false;
    if (m_rushActive) {
        ShowActionToast(Loc::L("HERO LOCKED DURING WORLD RUSH", "连战模式中无法切换角色"), {1.0f, 0.58f, 0.34f, 1.0f});
        return false;
    }
    if (!m_world.CanQuickSwitchHero()) return false;
    int cur = m_save.selectedCharacter;
    for (int step = 1; step < 8; ++step) {
        int cand = (cur + step) % 8;
        if (m_save.IsCharUnlocked(cand)) {
            m_save.selectedCharacter = cand;
            m_world.SetCharacter(cand);
            m_world.GetAudio().PlaySoundEffect("character_appearance", 0.78f);
            if (m_audioPlaybackAllowed) m_save.Save();
            char buf[96];
            std::snprintf(buf, sizeof(buf), Loc::L("HERO: %s - %s", "角色: %s - %s"),
                          World::GetCharacterName(cand), World::GetCharacterAbilityDesc(cand));
            ShowActionToast(buf, {0.55f, 0.96f, 1.0f, 1.0f});
            return true;
        }
    }
    ShowActionToast(Loc::L("UNLOCK MORE HEROES IN SHOP [C]", "请在角色商店 [C] 解锁更多角色"), {1.0f, 0.85f, 0.35f, 1.0f});
    return false;
}

void GameApp::ForceLevelCompleteForPreview(int earnedStars, float clearTime) {
    m_editorPlaytest = false;
    m_lastEarnedStars = earnedStars;
    m_lastClearTime = clearTime;
    m_lastMushrooms = 1;
    m_lastWasNewBest = true;
    m_lastWasWorldComplete = false;
    m_lastWasPracticeRun = false;
    m_lastPrevBestTime = 0.0f;
    m_rushFinished = false;
    m_screen = AppScreen::LevelComplete;
    m_endCursor = 0;
}

void GameApp::SelectWorld(int packIdx, bool hardcore) {
    if (packIdx < 0 || packIdx >= (int)m_packs.size()) return;
    m_selectedPack = packIdx;
    m_hardcoreMode = m_packs[packIdx].hasHardcore ? hardcore : false;
    m_selectedSlot = 0;
    const std::string& bgPath = (m_hardcoreMode && !m_packs[packIdx].bgHardcore.empty())
                                    ? m_packs[packIdx].bgHardcore
                                    : m_packs[packIdx].bgCasual;
    if (bgPath != m_loadedLevelBgPath) {
        m_loadedLevelBgPath = bgPath;
        if (const Texture* t = m_world.GetAtlases().LoadStandalone(bgPath)) {
            m_levelBgTex = *t;
        } else {
            m_levelBgTex = m_mapBgTex;
        }
    }
}

void GameApp::SyncCurrentWorldFromLevel(int lvl) {
    for (int i = 0; i < (int)m_packs.size(); ++i) {
        const auto& c = m_packs[i].casualLevels;
        for (int j = 0; j < (int)c.size(); ++j) {
            if (c[j] == lvl) {
                SelectWorld(i, false);
                m_selectedSlot = j;
                return;
            }
        }
        const auto& h = m_packs[i].hardcoreLevels;
        for (int j = 0; j < (int)h.size(); ++j) {
            if (h[j] == lvl) {
                SelectWorld(i, true);
                m_selectedSlot = j;
                return;
            }
        }
    }
}

const std::vector<int>& GameApp::ActiveLevelList() const {
    const WorldPack& p = m_packs[m_selectedPack];
    if (m_hardcoreMode && p.hasHardcore && !p.hardcoreLevels.empty()) {
        return p.hardcoreLevels;
    }
    return p.casualLevels;
}

std::string GameApp::FormatCurrentLevelLabel() const {
    int cur = m_world.GetCurrentLevel();
    for (const auto& p : m_packs) {
        for (size_t j = 0; j < p.casualLevels.size(); ++j) {
            if (p.casualLevels[j] == cur) {
                char buf[64];
                if (p.hasHardcore) {
                    std::snprintf(buf, sizeof(buf), Loc::L("%s C-%d", "%s 休闲-%d"), GetPackTitle(p), (int)j + 1);
                } else {
                    std::snprintf(buf, sizeof(buf), "%s-%d", GetPackTitle(p), (int)j + 1);
                }
                return buf;
            }
        }
        for (size_t j = 0; j < p.hardcoreLevels.size(); ++j) {
            if (p.hardcoreLevels[j] == cur) {
                char buf[64];
                std::snprintf(buf, sizeof(buf), Loc::L("%s H-%d", "%s 困难-%d"), GetPackTitle(p), (int)j + 1);
                return buf;
            }
        }
    }
    char buf[32];
    std::snprintf(buf, sizeof(buf), "LVL %d", cur);
    return buf;
}

bool GameApp::PollMenuMouse(float& outMx, float& outMy, bool& outClicked) {
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    outMx = mx - (WinPlatform::GetBaseVirtualWidth() - 480.0f) * 0.5f;
    outMy = my;
    outClicked = WinPlatform::WasMousePressed(0);
    bool moved = (m_menuMouseX >= 0.0f) &&
                 (std::fabs(mx - m_menuMouseX) > 0.5f || std::fabs(my - m_menuMouseY) > 0.5f);
    m_menuMouseX = mx;
    m_menuMouseY = my;
    return moved || outClicked;
}

void GameApp::CycleCuratedLevel(int dir) {
    std::vector<int> allLevels;
    allLevels.reserve(180);
    for (const auto& p : m_packs) {
        for (int lv : p.casualLevels) allLevels.push_back(lv);
        if (p.hasHardcore) {
            for (int lv : p.hardcoreLevels) allLevels.push_back(lv);
        }
    }
    if (allLevels.empty()) return;
    int cur = m_world.GetCurrentLevel();
    int idx = -1;
    for (int i = 0; i < (int)allLevels.size(); ++i) {
        if (allLevels[i] == cur) { idx = i; break; }
    }
    int n = (int)allLevels.size();
    int nextIdx = (idx < 0) ? 0 : ((idx + dir % n + n) % n);
    StartLevel(allLevels[(size_t)nextIdx]);
}

void GameApp::DrawSharedGlobalUtilityPills(float ox) {
    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();
    // Controls / Keybinds Pill (ox+248, 4, 48, 18)
    {
        DrawArcadeButton(ox + 248.0f, 4.0f, 48.0f, 18.0f,
                         {0.20f, 0.44f, 0.56f, 0.96f}, {0.10f, 0.25f, 0.36f, 0.96f},
                         {0.48f, 0.94f, 1.0f, 0.92f}, false);
        DrawTextCenteredInBox(font, ox + 248.0f, 4.0f, 48.0f, 18.0f, Loc::L("KEYS F7", "按键 F7"), 0.205f,
                              {0.92f, 0.98f, 1.0f, 1.0f}, 2.0f, 1.5f);
    }

    // Jukebox Pill (ox+299, 4, 59, 18) with live mini 3-bar equalizer icon
    {
        DrawArcadeButton(ox + 299.0f, 4.0f, 59.0f, 18.0f,
                         {0.34f, 0.22f, 0.64f, 0.96f}, {0.18f, 0.11f, 0.40f, 0.96f},
                         {0.58f, 0.88f, 1.0f, 0.94f}, false);
        float eq0 = 4.0f + 5.0f * (0.5f + 0.5f * std::sin(m_uiAnimTimer * 7.5f));
        float eq1 = 4.0f + 7.0f * (0.5f + 0.5f * std::sin(m_uiAnimTimer * 9.3f + 1.1f));
        float eq2 = 4.0f + 5.0f * (0.5f + 0.5f * std::sin(m_uiAnimTimer * 6.4f + 2.3f));
        const Color4 eqCol0 = UiTheme::IsLightSkin() ? Color4{0.68f, 0.28f, 0.18f, 0.96f} : Color4{0.42f, 0.98f, 1.0f, 0.96f};
        const Color4 eqCol1 = UiTheme::IsLightSkin() ? Color4{0.74f, 0.50f, 0.16f, 0.96f} : Color4{1.0f, 0.86f, 0.36f, 0.96f};
        const Color4 eqCol2 = UiTheme::IsLightSkin() ? Color4{0.24f, 0.48f, 0.44f, 0.96f} : Color4{0.98f, 0.46f, 0.96f, 0.96f};
        WinPlatform::DrawQuad(ox + 303.0f, 17.5f - eq0, 2.0f, eq0, eqCol0);
        WinPlatform::DrawQuad(ox + 306.0f, 17.5f - eq1, 2.0f, eq1, eqCol1);
        WinPlatform::DrawQuad(ox + 309.0f, 17.5f - eq2, 2.0f, eq2, eqCol2);
        DrawTextLeftInBox(font, ox + 313.0f, 4.0f, 43.0f, 18.0f, Loc::L("MUSIC J", "音乐 J"), 0.205f, {0.94f, 0.98f, 1.0f, 1.0f}, 1.0f, 1.0f, 1.5f);
    }

    // Language Switch Pill (ox+361, 4, 44, 18)
    {
        bool zh = Loc::IsZh();
        DrawArcadeButton(ox + 361.0f, 4.0f, 44.0f, 18.0f,
                         zh ? Color4{0.18f, 0.56f, 0.34f, 0.96f} : Color4{0.20f, 0.42f, 0.68f, 0.96f},
                         zh ? Color4{0.10f, 0.34f, 0.20f, 0.96f} : Color4{0.11f, 0.25f, 0.46f, 0.96f},
                         zh ? Color4{1.0f, 0.86f, 0.30f, 0.94f}  : Color4{0.46f, 0.84f, 1.0f, 0.92f}, false);
        const char* langLbl = zh ? "中/EN" : "EN/中";
        DrawTextCenteredInBox(font, ox + 361.0f, 4.0f, 44.0f, 18.0f, langLbl, 0.22f,
                              zh ? Color4{1.0f, 0.96f, 0.54f, 1.0f} : Color4{0.88f, 0.97f, 1.0f, 1.0f}, 2.0f, 1.5f);
    }

    // Right Font/Skin Customizer Pill (ox+408, 4, 64, 18)
    DrawArcadeButton(ox + 408.0f, 4.0f, 64.0f, 18.0f,
                     {0.20f, 0.38f, 0.62f, 0.96f}, {0.12f, 0.24f, 0.44f, 0.96f},
                     {0.48f, 0.84f, 1.0f, 0.90f}, false);
    atl.DrawSprite("2x_menu_button_1_options", ox + 411.0f, 6.5f, 12.0f, 12.0f);
    DrawTextLeftInBox(font, ox + 424.0f, 4.0f, 46.0f, 18.0f, Loc::L("UI F8", "外观 F8"), 0.205f, {1.0f, 0.96f, 0.56f, 1.0f}, 1.0f, 1.0f, 1.5f);
}

bool GameApp::HandleSharedGlobalUtilityPills(float mx, float my, bool clicked) {
    if (!clicked) return false;
    if (PointInRect(mx, my, 248.0f, 4.0f, 48.0f, 18.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetControlsModalOpen(true);
        return true;
    }
    if (PointInRect(mx, my, 299.0f, 4.0f, 59.0f, 18.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_jukeboxReturnScreen = m_screen;
        SetScreen(AppScreen::Jukebox);
        return true;
    }
    if (PointInRect(mx, my, 361.0f, 4.0f, 44.0f, 18.0f)) {
        ToggleLanguage();
        return true;
    }
    if (PointInRect(mx, my, 408.0f, 4.0f, 64.0f, 18.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        OpenFontModal();
        return true;
    }
    return false;
}

void GameApp::UpdateLauncher() {
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    if (HandleSharedGlobalUtilityPills(mx, my, clicked)) return;
    if (clicked && PointInRect(mx, my, 108.0f, 4.0f, 68.0f, 18.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_quit = true;
        return;
    }
    if (PointInRect(mx, my, 16.0f, 92.0f, 216.0f, 192.0f)) {
        if (allowHover) m_launcherCursor = 0;
        if (clicked) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            SetScreen(AppScreen::MainMenu);
            return;
        }
    }
    if (PointInRect(mx, my, 248.0f, 92.0f, 216.0f, 192.0f)) {
        if (allowHover) m_launcherCursor = 1;
        if (clicked) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            SetScreen(AppScreen::InkHub);
            return;
        }
    }

    if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') ||
        WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') ||
        WinPlatform::WasKeyPressed(VK_TAB) || gp.leftPressed || gp.rightPressed ||
        std::fabs(wheel) > 0.1f) {
        m_launcherCursor = 1 - m_launcherCursor;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(m_launcherCursor == 0 ? AppScreen::MainMenu : AppScreen::InkHub);
    } else if (WinPlatform::WasKeyPressed('1')) {
        m_launcherCursor = 0;
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(AppScreen::MainMenu);
    } else if (WinPlatform::WasKeyPressed('2') || WinPlatform::WasKeyPressed('I')) {
        m_launcherCursor = 1;
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(AppScreen::InkHub);
    } else if (WinPlatform::WasKeyPressed('J')) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_jukeboxReturnScreen = AppScreen::Launcher;
        SetScreen(AppScreen::Jukebox);
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || gp.backPressed) {
        m_quit = true;
    }
}

void GameApp::UpdateInkHub() {
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    if (HandleSharedGlobalUtilityPills(mx, my, clicked)) return;
    int stageToStart = 0;
    const InkHubAction act = m_inkSession.UpdateHub(mx, my, clicked, allowHover, wheel, gp, m_world.GetAudio(), stageToStart);
    if (act == InkHubAction::StartStage) {
        StartInkEngineStage(stageToStart);
    } else if (act == InkHubAction::StartBossRush) {
        StartInkBossRush();
    } else if (act == InkHubAction::OpenEditor) {
        SetScreen(AppScreen::InkLevelEditor);
    } else if (act == InkHubAction::GoLauncher) {
        SetScreen(AppScreen::Launcher);
    } else if (act == InkHubAction::OpenTuning) {
        OpenTuningModal();
    } else if (act == InkHubAction::OpenJukebox) {
        m_jukeboxReturnScreen = AppScreen::InkHub;
        SetScreen(AppScreen::Jukebox);
    }
}

void GameApp::UpdateMainMenu() {
    constexpr int kNumItems = 7;
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    auto triggerMenu = [&](int idx) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        if (idx == 0) {
            SetScreen(AppScreen::WorldSelect);
        } else if (idx == 1) {
            m_shopReturnScreen = AppScreen::MainMenu;
            SetScreen(AppScreen::CharacterShop);
        } else if (idx == 2) {
            SetScreen(AppScreen::SecretsGallery);
        } else if (idx == 3) {
            SetScreen(AppScreen::MissionsList);
        } else if (idx == 4) {
            SetScreen(AppScreen::LevelEditor);
        } else if (idx == 5) {
            StartLevel(20);
        } else if (idx == 6) {
            SetScreen(AppScreen::Launcher);
        }
    };

    for (int i = 0; i < kNumItems; ++i) {
        float bx = 0.0f, by = 0.0f, bw = 0.0f, bh = 0.0f;
        GetMainMenuCardRect(i, 0.0f, bx, by, bw, bh);
        if (PointInRect(mx, my, bx, by, bw, bh)) {
            if (allowHover) m_menuCursor = i;
            if (clicked) {
                triggerMenu(i);
                return;
            }
        }
    }
    if (clicked && (PointInRect(mx, my, 8.0f, 4.0f, 96.0f, 18.0f) ||
                    PointInRect(mx, my, 12.0f, 104.0f, 76.0f, 50.0f))) {
        triggerMenu(1);
        return;
    }
    if (HandleSharedGlobalUtilityPills(mx, my, clicked)) return;

    if (wheel < -0.1f) {
        m_menuCursor = (m_menuCursor + 1) % kNumItems;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (wheel > 0.1f) {
        m_menuCursor = (m_menuCursor + kNumItems - 1) % kNumItems;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed) {
        if (m_menuCursor == 0) m_menuCursor = 2;
        else if (m_menuCursor <= 3) m_menuCursor += 3;
        else m_menuCursor = 0;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed) {
        if (m_menuCursor == 0) m_menuCursor = 5;
        else if (m_menuCursor <= 3) m_menuCursor = 0;
        else m_menuCursor -= 3;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed) {
        if (m_menuCursor == 0) m_menuCursor = 1;
        else if (m_menuCursor == 1) m_menuCursor = 2;
        else if (m_menuCursor == 2) m_menuCursor = 3;
        else if (m_menuCursor == 3) m_menuCursor = 1;
        else if (m_menuCursor == 4) m_menuCursor = 5;
        else if (m_menuCursor == 5) m_menuCursor = 6;
        else m_menuCursor = 4;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed) {
        if (m_menuCursor == 0) m_menuCursor = 3;
        else if (m_menuCursor == 1) m_menuCursor = 3;
        else if (m_menuCursor == 2) m_menuCursor = 1;
        else if (m_menuCursor == 3) m_menuCursor = 2;
        else if (m_menuCursor == 4) m_menuCursor = 6;
        else if (m_menuCursor == 5) m_menuCursor = 4;
        else m_menuCursor = 5;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        triggerMenu(m_menuCursor);
    } else if (WinPlatform::WasKeyPressed('E')) {
        triggerMenu(4);
    } else if (WinPlatform::WasKeyPressed('H')) {
        triggerMenu(5);
    } else if (WinPlatform::WasKeyPressed('C')) {
        triggerMenu(1);
    } else if (WinPlatform::WasKeyPressed('J')) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_jukeboxReturnScreen = AppScreen::MainMenu;
        SetScreen(AppScreen::Jukebox);
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || gp.backPressed) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(AppScreen::Launcher);
    }
}

void GameApp::UpdateWorldSelect() {
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    if (clicked && PointInRect(mx, my, 8.0f, 5.0f, 56.0f, 20.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(AppScreen::MainMenu);
        return;
    }
    if (clicked && PointInRect(mx, my, 206.0f, 5.0f, 70.0f, 20.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_shopReturnScreen = AppScreen::WorldSelect;
        SetScreen(AppScreen::CharacterShop);
        return;
    }

    auto getCardRect = [](int idx, float& x, float& y, float& w, float& h) {
        if (idx < 6) {
            w = 72.0f; h = 92.0f;
            float gap = 6.0f;
            float totalW = 6 * w + 5 * gap;
            float startX = (480.0f - totalW) * 0.5f;
            x = startX + idx * (w + gap);
            y = 54.0f;
        } else {
            int b = idx - 6;
            w = 72.0f; h = 96.0f;
            float gap = 6.0f;
            float totalW = 6 * w + 5 * gap;
            float startX = (480.0f - totalW) * 0.5f;
            x = startX + b * (w + gap);
            y = 178.0f;
        }
    };

    for (int i = 0; i < (int)m_packs.size(); ++i) {
        float x, y, w, h;
        getCardRect(i, x, y, w, h);
        if (PointInRect(mx, my, x, y, w, h)) {
            if (allowHover) m_selectedPack = i;
            if (clicked) {
                m_world.GetAudio().PlaySoundEffect("world_select");
                SelectWorld(i, false);
                SetScreen(AppScreen::LevelSelect);
                return;
            }
        }
    }

    if (WinPlatform::WasKeyPressed('C')) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_shopReturnScreen = AppScreen::WorldSelect;
        SetScreen(AppScreen::CharacterShop);
        return;
    }

    if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed || wheel < -0.1f) {
        m_selectedPack = (m_selectedPack + 1) % (int)m_packs.size();
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed || wheel > 0.1f) {
        m_selectedPack = (m_selectedPack + (int)m_packs.size() - 1) % (int)m_packs.size();
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed) {
        int prev = m_selectedPack;
        if (m_selectedPack < 6) m_selectedPack = std::min((int)m_packs.size() - 1, m_selectedPack + 6);
        if (m_selectedPack != prev) m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed) {
        int prev = m_selectedPack;
        if (m_selectedPack >= 6) m_selectedPack = std::max(0, m_selectedPack - 6);
        if (m_selectedPack != prev) m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        m_world.GetAudio().PlaySoundEffect("world_select");
        SelectWorld(m_selectedPack, false);
        SetScreen(AppScreen::LevelSelect);
        return;
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed(VK_BACK) || gp.backPressed) {
        SetScreen(AppScreen::MainMenu);
        return;
    }
}

void GameApp::UpdateLevelSelect() {
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    const WorldPack& pack = m_packs[m_selectedPack];
    const auto& lvls = ActiveLevelList();
    int count = (int)lvls.size();
    if (count <= 0) return;
    int cols = (count <= 9) ? 3 : 6;
    int rows = (count + cols - 1) / cols;

    if (clicked && PointInRect(mx, my, 10.0f, 8.0f, 60.0f, 24.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(AppScreen::WorldSelect);
        return;
    }
    const bool allowRush = (pack.id != "extra");
    const float rushBtnX = pack.hasHardcore ? 214.0f : 386.0f;
    const float rushBtnW = pack.hasHardcore ? 80.0f : 86.0f;
    if (allowRush && ((clicked && PointInRect(mx, my, rushBtnX, 8.0f, rushBtnW, 24.0f)) || WinPlatform::WasKeyPressed('G'))) {
        m_world.GetAudio().PlaySoundEffect("world_select");
        StartWorldRush();
        return;
    }
    if (pack.hasHardcore) {
        if (clicked && PointInRect(mx, my, 300.0f, 8.0f, 80.0f, 24.0f)) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            SelectWorld(m_selectedPack, false);
            return;
        }
        if (clicked && PointInRect(mx, my, 386.0f, 8.0f, 86.0f, 24.0f)) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            SelectWorld(m_selectedPack, true);
            return;
        }
        if (WinPlatform::WasKeyPressed(VK_TAB) || WinPlatform::WasKeyPressed('C') || WinPlatform::WasKeyPressed('H') || gp.shieldPressed || gp.slowMoPressed) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            SelectWorld(m_selectedPack, !m_hardcoreMode);
            return;
        }
    }

    const bool isHybridGrid = (pack.id == "hybrid");
    float btnW = isHybridGrid ? 78.0f : ((cols == 3) ? 74.0f : 62.0f);
    float btnH = isHybridGrid ? 52.0f : 56.0f;
    float gapX = isHybridGrid ? 40.0f : ((cols == 3) ? 26.0f : 12.0f);
    float gapY = isHybridGrid ? 25.0f : 16.0f;
    float totalW = cols * btnW + (cols - 1) * gapX;
    float totalH = rows * btnH + (rows - 1) * gapY + (isHybridGrid ? 16.0f : 0.0f);
    float startX = (480.0f - totalW) * 0.5f;
    float startY = isHybridGrid
        ? (44.0f + std::max(0.0f, (244.0f - totalH) * 0.5f))
        : (58.0f + std::max(0.0f, (226.0f - totalH) * 0.5f));

    for (int i = 0; i < count; ++i) {
        int r = i / cols;
        int c = i % cols;
        float bx = startX + c * (btnW + gapX);
        float by = startY + r * (btnH + gapY);
        if (PointInRect(mx, my, bx, by, btnW, btnH)) {
            if (allowHover) m_selectedSlot = i;
            if (clicked) {
                m_world.GetAudio().PlaySoundEffect("mouseup");
                StartLevel(lvls[i]);
                return;
            }
        }
    }

    if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed || wheel < -0.1f) {
        m_selectedSlot = (m_selectedSlot + 1) % count;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed || wheel > 0.1f) {
        m_selectedSlot = (m_selectedSlot + count - 1) % count;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed) {
        int prev = m_selectedSlot;
        if (m_selectedSlot + cols < count) m_selectedSlot += cols;
        if (m_selectedSlot != prev) m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed) {
        int prev = m_selectedSlot;
        if (m_selectedSlot - cols >= 0) m_selectedSlot -= cols;
        if (m_selectedSlot != prev) m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        if (m_selectedSlot >= 0 && m_selectedSlot < count) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            StartLevel(lvls[m_selectedSlot]);
            return;
        }
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed(VK_BACK) || gp.backPressed) {
        SetScreen(AppScreen::WorldSelect);
        return;
    }
}

void GameApp::UpdateCharacterShop() {
    // Slots 0..7 = 8 Characters (incl. Possible Guy); Slots 8..10 = Shield (5), SlowMo (5), Shroom Magnet (15)
    constexpr int kTotalSlots = 11;
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    if (clicked && PointInRect(mx, my, 10.0f, 6.0f, 66.0f, 20.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(m_shopReturnScreen);
        return;
    }

    auto activateSlot = [&](int slot) {
        if (slot < 8) {
            if (m_save.IsCharUnlocked(slot)) {
                m_save.selectedCharacter = slot;
                m_world.SetCharacter(slot);
                m_save.Save();
                m_world.GetAudio().PlaySoundEffect("mouseup");
            } else if (m_save.totalMushrooms >= kShopChars[slot].cost) {
                m_save.totalMushrooms -= kShopChars[slot].cost;
                m_save.UnlockChar(slot);
                m_save.selectedCharacter = slot;
                m_world.SetCharacter(slot);
                m_save.Save();
                m_world.GetAudio().PlaySoundEffect("buy");
            } else {
                m_world.GetAudio().PlaySoundEffect("mouseover");
            }
        } else if (slot == 8) { // Buy Shield +1 (5 mushrooms)
            if (m_save.totalMushrooms >= 5) {
                m_save.totalMushrooms -= 5;
                m_save.shieldCount++;
                m_save.Save();
                m_world.GetAudio().PlaySoundEffect("buy");
            } else {
                m_world.GetAudio().PlaySoundEffect("mouseover");
            }
        } else if (slot == 9) { // Buy Slow-Mo +1 (5 mushrooms)
            if (m_save.totalMushrooms >= 5) {
                m_save.totalMushrooms -= 5;
                m_save.slowMoCount++;
                m_save.Save();
                m_world.GetAudio().PlaySoundEffect("buy");
            } else {
                m_world.GetAudio().PlaySoundEffect("mouseover");
            }
        } else if (slot == 10) { // Buy or Toggle Magnet (15 mushrooms)
            if (!m_save.magnetUnlocked) {
                if (m_save.totalMushrooms >= 15) {
                    m_save.totalMushrooms -= 15;
                    m_save.magnetUnlocked = true;
                    m_save.magnetEnabled = true;
                    m_world.SetMagnetEnabled(true);
                    m_save.Save();
                    m_world.GetAudio().PlaySoundEffect("buy");
                } else {
                    m_world.GetAudio().PlaySoundEffect("mouseover");
                }
            } else {
                m_save.magnetEnabled = !m_save.magnetEnabled;
                m_world.SetMagnetEnabled(m_save.magnetEnabled);
                m_save.Save();
                m_world.GetAudio().PlaySoundEffect("mouseup");
            }
        }
    };

    // Hit-test 8 character cards (row 1: y=50, w=54, gap=4 -> 10 + 8*54 + 7*4 = 470px)
    for (int i = 0; i < 8; ++i) {
        float x = 10.0f + i * 58.0f;
        float y = 50.0f;
        if (PointInRect(mx, my, x, y, 54.0f, 94.0f)) {
            if (allowHover) m_shopCursor = i;
            if (clicked) {
                activateSlot(i);
                return;
            }
        }
    }
    // Hit-test 3 powerup cards (row 2: y=174, w=144, h=84)
    for (int p = 0; p < 3; ++p) {
        float x = 14.0f + p * 154.0f;
        float y = 174.0f;
        if (PointInRect(mx, my, x, y, 144.0f, 84.0f)) {
            if (allowHover) m_shopCursor = 8 + p;
            if (clicked) {
                activateSlot(8 + p);
                return;
            }
        }
    }

    // Convenient [U] sandbox unlock-all-characters shortcut for instant testing / free play!
    if (WinPlatform::WasKeyPressed('U')) {
        m_save.UnlockAllChars();
        m_save.magnetUnlocked = true;
        m_save.magnetEnabled = true;
        m_world.SetMagnetEnabled(true);
        m_save.Save();
        m_world.GetAudio().PlaySoundEffect("achievment_unlock");
    }

    if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed || wheel < -0.1f) {
        m_shopCursor = (m_shopCursor + 1) % kTotalSlots;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed || wheel > 0.1f) {
        m_shopCursor = (m_shopCursor + kTotalSlots - 1) % kTotalSlots;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed) {
        int prev = m_shopCursor;
        if (m_shopCursor < 8) m_shopCursor = 8 + std::min(2, m_shopCursor / 3);
        if (m_shopCursor != prev) m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed) {
        int prev = m_shopCursor;
        if (m_shopCursor >= 8) m_shopCursor = (m_shopCursor - 8) * 3;
        if (m_shopCursor != prev) m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        activateSlot(m_shopCursor);
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed(VK_BACK) || gp.backPressed) {
        SetScreen(m_shopReturnScreen);
    }
}

void GameApp::UpdateSecretsGallery() {
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    if (clicked && PointInRect(mx, my, 10.0f, 6.0f, 66.0f, 20.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(AppScreen::MainMenu);
        return;
    }

    for (int i = 0; i < 32; ++i) {
        int r = i / 8;
        int c = i % 8;
        float x = 16.0f + c * 57.0f;
        float y = 44.0f + r * 58.0f;
        if (PointInRect(mx, my, x, y, 50.0f, 50.0f)) {
            if (allowHover) m_secretCursor = i;
        }
    }

    if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed) {
        m_secretCursor = (m_secretCursor + 1) % 32;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed) {
        m_secretCursor = (m_secretCursor + 31) % 32;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed || wheel < -0.1f) {
        m_secretCursor = (m_secretCursor + 8) % 32;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed || wheel > 0.1f) {
        m_secretCursor = (m_secretCursor + 24) % 32;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed(VK_BACK) || gp.backPressed) {
        SetScreen(AppScreen::MainMenu);
    }
}

void GameApp::UpdateMissionsList() {
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    if (clicked && PointInRect(mx, my, 10.0f, 6.0f, 66.0f, 20.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(AppScreen::MainMenu);
        return;
    }
    if (clicked && PointInRect(mx, my, 354.0f, 6.0f, 54.0f, 20.0f)) {
        m_missionPage = 0;
        if (m_missionCursor >= 10) m_missionCursor = 0;
        m_world.GetAudio().PlaySoundEffect("mouseup");
        return;
    }
    if (clicked && PointInRect(mx, my, 414.0f, 6.0f, 56.0f, 20.0f)) {
        m_missionPage = 1;
        if (m_missionCursor < 10) m_missionCursor = 10;
        m_world.GetAudio().PlaySoundEffect("mouseup");
        return;
    }

    int pageStart = (m_missionPage == 0) ? 0 : 10;
    int pageEnd   = (m_missionPage == 0) ? 10 : kMissionCount;
    for (int i = pageStart; i < pageEnd; ++i) {
        int local = i - pageStart;
        int c = local % 2;
        int r = local / 2;
        float x = 12.0f + c * 230.0f;
        float y = 40.0f + r * 47.0f;
        if (PointInRect(mx, my, x, y, 224.0f, 41.0f)) {
            if (allowHover) m_missionCursor = i;
        }
    }

    if (wheel < -0.1f && m_missionPage == 0) {
        m_missionPage = 1;
        m_missionCursor = 10;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (wheel > 0.1f && m_missionPage == 1) {
        m_missionPage = 0;
        m_missionCursor = 0;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_TAB) || WinPlatform::WasKeyPressed(VK_NEXT) || WinPlatform::WasKeyPressed(VK_PRIOR)) {
        m_missionPage = 1 - m_missionPage;
        m_missionCursor = (m_missionPage == 0) ? 0 : 10;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed) {
        m_missionCursor = (m_missionCursor + 1) % kMissionCount;
        m_missionPage = (m_missionCursor < 10) ? 0 : 1;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed) {
        m_missionCursor = (m_missionCursor + kMissionCount - 1) % kMissionCount;
        m_missionPage = (m_missionCursor < 10) ? 0 : 1;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed) {
        m_missionCursor = (m_missionCursor + 2) % kMissionCount;
        m_missionPage = (m_missionCursor < 10) ? 0 : 1;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed) {
        m_missionCursor = (m_missionCursor + kMissionCount - 2) % kMissionCount;
        m_missionPage = (m_missionCursor < 10) ? 0 : 1;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed(VK_BACK) || gp.backPressed) {
        SetScreen(AppScreen::MainMenu);
    }
}

void GameApp::ApplyCameraZoom(float newZoom, bool saveImmediately, bool instantWorld) {
    constexpr float kZoomMin = 0.42f;
    constexpr float kZoomMax = 1.26f;
    float clamped = std::max(kZoomMin, std::min(kZoomMax, newZoom));
    m_save.cameraZoom = clamped;
    m_world.SetCameraZoom(clamped, instantWorld);
    if (saveImmediately) {
        m_zoomSaveTimer = 0.0f;
        m_save.Save();
    } else {
        m_zoomSaveTimer = 0.60f;
    }
}

void GameApp::FlushPendingZoomSave() {
    if (m_zoomSaveTimer > 0.0f) {
        m_zoomSaveTimer = 0.0f;
        if (m_audioPlaybackAllowed) m_save.Save();
    }
}

void GameApp::UpdatePaused() {
    constexpr int kNumOpts = 16;
    constexpr float kDefaultZoom = 0.70f;
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    auto stepZoomPct = [&](int deltaPct) {
        int curPct = (int)std::round(m_save.cameraZoom / kDefaultZoom * 100.0f);
        int nextPct = std::max(60, std::min(180, curPct + deltaPct));
        ApplyCameraZoom(kDefaultZoom * ((float)nextPct / 100.0f), true, false);
        m_world.GetAudio().PlaySoundEffect("mouseover");
    };

    auto triggerOpt = [&](int idx) {
        if (idx == 0) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            SetScreen(AppScreen::Playing);
        } else if (idx == 1) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            if (m_inkSession.IsBossRushActive()) {
                StartInkBossRush();
            } else if (m_rushActive) {
                StartWorldRush();
            } else {
                m_world.RestartLevel();
                m_prevLevelDeaths = m_world.GetDeaths();
                SetScreen(AppScreen::Playing);
            }
        } else if (idx == 2) {
            // Exact NDK helpDialog (0x39fbe): Skip Level for 3 Mushrooms! (Disabled during World Rush, Playtest, or last level)
            bool canSkip = !m_rushActive && !m_editorPlaytest && !m_inkEditorPlaytest && !m_inkSession.IsActive() && m_world.HasExitDoor() && !m_world.IsMiniGame() &&
                           (m_selectedSlot + 1 < (int)ActiveLevelList().size());
            if (canSkip && m_save.totalMushrooms >= 3) {
                m_save.totalMushrooms -= 3;
                m_save.Save();
                m_world.GetAudio().PlaySoundEffect("buy");
                const auto& lvls = ActiveLevelList();
                StartLevel(lvls[m_selectedSlot + 1]);
            } else {
                m_world.GetAudio().PlaySoundEffect("mouseover");
            }
        } else if (idx == 3) {
            if (m_inkSession.IsActive()) {
                m_world.GetAudio().PlaySoundEffect("mouseover");
            } else if (m_rushActive) {
                m_world.GetAudio().PlaySoundEffect("mouseover");
                ShowActionToast(Loc::L("HERO LOCKED DURING WORLD RUSH", "连战模式中无法切换角色"), {1.0f, 0.58f, 0.34f, 1.0f});
            } else {
                m_world.GetAudio().PlaySoundEffect("mouseup");
                m_shopReturnScreen = AppScreen::Paused;
                SetScreen(AppScreen::CharacterShop);
            }
        } else if (idx == 4) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            if (m_inkEditorPlaytest) {
                SetScreen(AppScreen::InkLevelEditor);
            } else if (m_editorPlaytest) {
                SetScreen(AppScreen::LevelEditor);
            } else if (m_inkSession.IsActive()) {
                m_inkSession.AbortBossRush();
                SetScreen(AppScreen::InkHub);
            } else {
                AbortWorldRush();
                int prevSlot = m_selectedSlot;
                SelectWorld(m_selectedPack, m_hardcoreMode);
                m_selectedSlot = prevSlot;
                SetScreen(AppScreen::LevelSelect);
            }
        } else if (idx == 5) {
            m_save.sfxEnabled = !m_save.sfxEnabled;
            if (m_save.sfxEnabled && m_save.sfxVolume <= 0.01f) {
                m_save.sfxVolume = 0.50f;
                m_world.GetAudio().SetSfxVolume(m_save.sfxVolume);
            }
            m_world.GetAudio().SetSfxEnabled(m_audioPlaybackAllowed && m_save.sfxEnabled);
            m_world.GetAudio().PlaySoundEffect("mouseup");
            m_save.Save();
        } else if (idx == 6) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            m_save.musicEnabled = !m_save.musicEnabled;
            if (m_save.musicEnabled && m_save.musicVolume <= 0.01f) {
                m_save.musicVolume = 0.50f;
                m_world.GetAudio().SetMusicVolume(m_save.musicVolume);
            }
            m_world.GetAudio().SetMusicEnabled(m_audioPlaybackAllowed && m_save.musicEnabled);
            m_save.Save();
            if (m_save.musicEnabled) SyncMusicForCurrentState();
        } else if (idx == 7) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            ApplyCameraZoom(kDefaultZoom, true, false);
        } else if (idx == 8) {
            if (m_inkSession.IsActive()) {
                m_world.GetAudio().PlaySoundEffect("mouseover");
            } else {
                m_world.GetAudio().PlaySoundEffect("mouseup");
                m_save.ghostEnabled = !m_save.ghostEnabled;
                m_world.SetGhostEnabled(m_save.ghostEnabled);
                m_save.Save();
            }
        } else if (idx == 9) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            m_save.fxJuiceEnabled = !m_save.fxJuiceEnabled;
            m_world.SetJuiceEnabled(m_save.fxJuiceEnabled);
            m_save.Save();
        } else if (idx == 10) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            OpenFontModal();
        } else if (idx == 11) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            SetControlsModalOpen(true);
        } else if (idx == 12) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            WinPlatform::ToggleFullscreen();
            m_save.fullscreen = WinPlatform::IsFullscreen();
            m_save.Save();
        } else if (idx == 13) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            m_save.widescreen = !m_save.widescreen;
            WinPlatform::SetWidescreen(m_save.widescreen, !WinPlatform::IsFullscreen());
            m_save.Save();
        } else if (idx == 14) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            m_save.showFps = !m_save.showFps;
            m_save.Save();
        } else if (idx == 15) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            bool toLauncher = m_inkSession.IsActive();
            m_inkSession.AbortBossRush();
            AbortWorldRush();
            SetScreen(toLauncher ? AppScreen::Launcher : AppScreen::MainMenu);
        }
    };

    auto adjustVol = [&](int row, float delta) {
        if (row == 5) {
            m_save.sfxVolume = std::max(0.0f, std::min(1.0f, m_save.sfxVolume + delta));
            m_save.sfxEnabled = (m_save.sfxVolume > 0.01f);
            m_world.GetAudio().SetSfxVolume(m_save.sfxVolume);
            m_world.GetAudio().SetSfxEnabled(m_audioPlaybackAllowed && m_save.sfxEnabled);
            m_world.GetAudio().PlaySoundEffect("mouseover");
        } else {
            m_save.musicVolume = std::max(0.0f, std::min(1.0f, m_save.musicVolume + delta));
            m_save.musicEnabled = (m_save.musicVolume > 0.01f);
            m_world.GetAudio().SetMusicVolume(m_save.musicVolume);
            m_world.GetAudio().SetMusicEnabled(m_audioPlaybackAllowed && m_save.musicEnabled);
            if (m_save.musicEnabled) SyncMusicForCurrentState();
        }
        m_save.Save();
    };

    float panelX = 122.0f, panelY = 4.0f, pw = 236.0f, btnH = 15.8f;
    for (int i = 0; i < kNumOpts; ++i) {
        float by = panelY + 22.0f + i * 17.8f;
        if (PointInRect(mx, my, panelX + 10.0f, by, pw - 20.0f, btnH)) {
            if (allowHover) m_pauseCursor = i;
            if (clicked) {
                if (i == 5 || i == 6 || i == 7) {
                    if (PointInRect(mx, my, panelX + pw - 58.0f, by + 1.0f, 20.0f, btnH - 2.0f)) {
                        if (i == 7) stepZoomPct(-10);
                        else adjustVol(i, -0.10f);
                        return;
                    }
                    if (PointInRect(mx, my, panelX + pw - 34.0f, by + 1.0f, 20.0f, btnH - 2.0f)) {
                        if (i == 7) stepZoomPct(10);
                        else adjustVol(i, 0.10f);
                        return;
                    }
                }
                triggerOpt(i);
                return;
            }
        }
    }

    // Left/Right sliders for SFX (5), BGM (6) & CAMERA ZOOM (7)
    bool decVol = WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed;
    bool incVol = WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed;
    if ((decVol || incVol) && (m_pauseCursor == 5 || m_pauseCursor == 6)) {
        adjustVol(m_pauseCursor, incVol ? 0.10f : -0.10f);
        return;
    }
    if ((decVol || incVol) && m_pauseCursor == 7) {
        stepZoomPct(incVol ? 10 : -10);
        return;
    }
    if ((decVol || incVol) && (m_pauseCursor == 8 || m_pauseCursor == 9 ||
                               m_pauseCursor == 12 || m_pauseCursor == 13 || m_pauseCursor == 14)) {
        triggerOpt(m_pauseCursor);
        return;
    }
    if (incVol && m_pauseCursor == 10) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        OpenFontModal();
        return;
    }
    if (incVol && m_pauseCursor == 11) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetControlsModalOpen(true);
        return;
    }

    if (m_inkEditorPlaytest && WinPlatform::WasKeyPressed(VK_F5)) {
        SetScreen(AppScreen::InkLevelEditor);
        return;
    }
    if (m_editorPlaytest && WinPlatform::WasKeyPressed(VK_F5)) {
        SetScreen(AppScreen::LevelEditor);
        return;
    }
    if (m_inputConfig.WasActionPressed(InputAction::Pause) || WinPlatform::WasKeyPressed(VK_ESCAPE) || gp.pausePressed || gp.backPressed) {
        SetScreen(AppScreen::Playing);
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed || wheel < -0.1f) {
        m_pauseCursor = (m_pauseCursor + 1) % kNumOpts;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed || wheel > 0.1f) {
        m_pauseCursor = (m_pauseCursor + kNumOpts - 1) % kNumOpts;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        triggerOpt(m_pauseCursor);
    }
}

void GameApp::UpdateLevelComplete() {
    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);

    auto triggerEnd = [&](int idx) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        if (m_rushFinished) {
            m_rushActive = false;
            m_rushFinished = false;
            m_world.ClearLevelComplete();
            if (idx == 0 || idx == 1) {
                StartWorldRush();
            } else {
                SelectWorld(m_selectedPack, m_hardcoreMode);
                SetScreen(AppScreen::LevelSelect);
            }
            return;
        }
        if (m_inkSession.IsBossRushFinished()) {
            m_inkSession.AbortBossRush();
            m_world.ClearLevelComplete();
            if (idx == 0 || idx == 1) {
                StartInkBossRush();
            } else {
                m_inkSession.Exit(m_world);
                SetScreen(AppScreen::InkHub);
            }
            return;
        }
        if (idx == 0) {
            if (m_inkEditorPlaytest) {
                m_world.ClearLevelComplete();
                SetScreen(AppScreen::InkLevelEditor);
                return;
            }
            if (m_editorPlaytest) {
                m_world.ClearLevelComplete();
                SetScreen(AppScreen::LevelEditor);
                return;
            }
            if (m_inkSession.IsActive()) {
                if (m_inkSession.HasNextStage()) {
                    StartInkEngineStage(m_inkSession.GetStageIndex() + 1);
                } else {
                    m_world.RestartLevel();
                    m_prevLevelDeaths = m_world.GetDeaths();
                    SetScreen(AppScreen::Playing);
                }
                return;
            }
            if (m_world.IsMiniGame()) {
                m_world.ClearLevelComplete();
                SetScreen(AppScreen::MainMenu);
                return;
            }
            const auto& lvls = ActiveLevelList();
            if (m_selectedSlot + 1 < (int)lvls.size()) {
                StartLevel(lvls[m_selectedSlot + 1]);
            } else {
                int prevSlot = m_selectedSlot;
                m_world.ClearLevelComplete();
                SelectWorld(m_selectedPack, m_hardcoreMode);
                m_selectedSlot = prevSlot;
                SetScreen(AppScreen::LevelSelect);
            }
        } else if (idx == 1) {
            m_world.RestartLevel();
            m_prevLevelDeaths = m_world.GetDeaths();
            SetScreen(AppScreen::Playing);
        } else if (idx == 2) {
            m_world.ClearLevelComplete();
            if (m_inkSession.IsActive()) {
                SetScreen(AppScreen::InkHub);
            } else if (m_world.IsMiniGame() || m_editorPlaytest) {
                SetScreen(AppScreen::MainMenu);
            } else {
                int prevSlot = m_selectedSlot;
                SelectWorld(m_selectedPack, m_hardcoreMode);
                m_selectedSlot = prevSlot;
                SetScreen(AppScreen::LevelSelect);
            }
        }
    };

    float btnY = 210.0f, btnW = 92.0f, btnH = 26.0f;
    float xs[3] = { 92.0f, 194.0f, 296.0f };
    for (int i = 0; i < 3; ++i) {
        if (PointInRect(mx, my, xs[i], btnY, btnW, btnH)) {
            if (allowHover) m_endCursor = i;
            if (clicked) {
                triggerEnd(i);
                return;
            }
        }
    }

    if (m_inkEditorPlaytest && WinPlatform::WasKeyPressed(VK_F5)) {
        m_world.ClearLevelComplete();
        SetScreen(AppScreen::InkLevelEditor);
        return;
    }
    if (m_editorPlaytest && WinPlatform::WasKeyPressed(VK_F5)) {
        m_world.ClearLevelComplete();
        SetScreen(AppScreen::LevelEditor);
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed) {
        m_endCursor = (m_endCursor + 1) % 3;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed) {
        m_endCursor = (m_endCursor + 2) % 3;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        triggerEnd(m_endCursor);
    } else if (WinPlatform::WasKeyPressed('R') || gp.restartPressed) {
        triggerEnd(1);
    } else if (WinPlatform::WasKeyPressed('M')) {
        triggerEnd(2);
    } else if (WinPlatform::WasKeyPressed(VK_ESCAPE) || gp.backPressed) {
        triggerEnd((m_editorPlaytest || m_inkEditorPlaytest) ? 0 : 2);
    }
}

void GameApp::Update(float dt) {
    m_uiAnimTimer += dt;
    m_inputConfig.UpdateActiveDevice(WinPlatform::GetGamepad());
    m_inkRenderLab.RecordFrameSample(WinPlatform::GetFrameTimeMs(), WinPlatform::GetLastFrameStats());
    if (m_missionToastTimer > 0.0f) {
        m_missionToastTimer = std::max(0.0f, m_missionToastTimer - dt);
    }
    if (m_actionToastTimer > 0.0f) {
        m_actionToastTimer = std::max(0.0f, m_actionToastTimer - dt);
    }
    if (m_zoomSaveTimer > 0.0f) {
        m_zoomSaveTimer -= dt;
        if (m_zoomSaveTimer <= 0.0f) {
            FlushPendingZoomSave();
        }
    }
    if (m_fadeAlpha > 0.0f) {
        m_fadeAlpha = std::max(0.0f, m_fadeAlpha - 4.5f * dt);
    }

    // Auto-pause cleanly when Alt-Tab / focus loss occurs during interactive gameplay
    if (WinPlatform::PopFocusLostFlag()) {
        m_lastHorizDir = 0;
        m_prevRawLeft = false;
        m_prevRawRight = false;
        if (m_screen == AppScreen::LevelEditor) {
            m_editor.OnFocusLost();
        }
        if (m_screen == AppScreen::InkLevelEditor) {
            m_inkEditor.OnFocusLost();
        }
        if (m_screen == AppScreen::Playing && m_audioPlaybackAllowed && !m_tuningModalOpen && !m_fontModalOpen && !m_controlsModal.IsOpen()) {
            SetScreen(AppScreen::Paused);
            return;
        }
    }

    // Global Controls & Keybinds modal: F7 (never hijacks keys while actively capturing a binding!)
    if (!m_controlsModal.IsCapturingKey() && WinPlatform::WasKeyPressed(VK_F7)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetControlsModalOpen(!m_controlsModal.IsOpen());
        return;
    }
    if (m_controlsModal.IsOpen()) {
        float cmx = 0.0f, cmy = 0.0f;
        WinPlatform::GetMousePos(cmx, cmy);
        m_controlsModal.Update(m_inputConfig, cmx, cmy,
                               WinPlatform::WasMousePressed(0), WinPlatform::WasMousePressed(1),
                               WinPlatform::GetGamepad(), m_world.GetAudio());
        return;
    }

    if (WinPlatform::WasKeyPressed(VK_F1)) {
        m_debugOverlay = !m_debugOverlay;
    }
    // Global Debug & Gameplay Tuning Control Panel: F5 (outside Editor/Playtest) or F6 (everywhere)
    const bool allowF5Tune = (m_screen != AppScreen::LevelEditor && m_screen != AppScreen::InkLevelEditor &&
                              !m_editorPlaytest && !m_inkEditorPlaytest);
    if (WinPlatform::WasKeyPressed(VK_F6) || (allowF5Tune && WinPlatform::WasKeyPressed(VK_F5))) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        if (m_tuningModalOpen) {
            m_tuningModalOpen = false;
        } else {
            m_fontModalOpen = false;
            m_controlsModal.Close();
            OpenTuningModal();
        }
        return;
    }
    if (m_tuningModalOpen) {
        UpdateTuningModal();
        return;
    }
    // Global Language toggle: F9
    if (WinPlatform::WasKeyPressed(VK_F9)) {
        ToggleLanguage();
        return;
    }
    // Global Font Customizer toggle: F8
    if (WinPlatform::WasKeyPressed(VK_F8)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        if (m_fontModalOpen) {
            m_fontModalOpen = false;
        } else {
            m_tuningModalOpen = false;
            m_controlsModal.Close();
            OpenFontModal();
        }
        return;
    }
    if (m_fontModalOpen) {
        UpdateFontModal();
        return;
    }

    // Global 16:9 Widescreen toggle: F10
    if (WinPlatform::WasKeyPressed(VK_F10)) {
        m_save.widescreen = !m_save.widescreen;
        WinPlatform::SetWidescreen(m_save.widescreen, !WinPlatform::IsFullscreen());
        m_save.Save();
        return;
    }
    // Global Fullscreen toggle: F11 or Alt+Enter
    if (WinPlatform::WasKeyPressed(VK_F11) ||
        (WinPlatform::IsKeyDown(VK_MENU) && WinPlatform::WasKeyPressed(VK_RETURN))) {
        WinPlatform::ToggleFullscreen();
        m_save.fullscreen = WinPlatform::IsFullscreen();
        m_save.Save();
        return;
    }

    if (m_screen == AppScreen::Launcher) {
        UpdateLauncher();
        return;
    }
    if (m_screen == AppScreen::MainMenu) {
        UpdateMainMenu();
        return;
    }
    if (m_screen == AppScreen::InkHub) {
        UpdateInkHub();
        return;
    }
    if (m_screen == AppScreen::WorldSelect) {
        UpdateWorldSelect();
        return;
    }
    if (m_screen == AppScreen::LevelSelect) {
        UpdateLevelSelect();
        return;
    }
    if (m_screen == AppScreen::CharacterShop) {
        UpdateCharacterShop();
        return;
    }
    if (m_screen == AppScreen::SecretsGallery) {
        UpdateSecretsGallery();
        return;
    }
    if (m_screen == AppScreen::MissionsList) {
        UpdateMissionsList();
        return;
    }
    if (m_screen == AppScreen::Jukebox) {
        UpdateJukebox(dt);
        return;
    }
    if (m_screen == AppScreen::InkLevelEditor) {
        bool wantPlaytest = false, wantHub = false;
        m_inkEditor.Update(dt, m_world, wantPlaytest, wantHub);
        if (wantHub) {
            SetScreen(AppScreen::InkHub);
        } else if (wantPlaytest) {
            StartInkEditorPlaytest();
        }
        return;
    }
    if (m_screen == AppScreen::LevelEditor) {
        bool wantPlaytest = false, wantMenu = false;
        m_editor.Update(dt, m_world.GetAtlases(), wantPlaytest, wantMenu);
        if (wantMenu) {
            SetScreen(AppScreen::MainMenu);
        } else if (wantPlaytest) {
            m_editorPlaytest = true;
            m_rushActive = false;
            m_rushFinished = false;
            m_world.SetCharacter(m_save.selectedCharacter);
            m_world.SetMagnetEnabled(m_save.magnetUnlocked && m_save.magnetEnabled);
            m_world.SetGhostEnabled(false);
            m_world.SetJuiceEnabled(m_save.fxJuiceEnabled);
            m_world.SetHitstopEnabled(m_audioPlaybackAllowed);
            LevelFileData playData = m_editor.GetLevelData();
            float ovX = 0.0f, ovY = 0.0f;
            bool fromCursor = m_editor.ConsumePlaytestSpawnOverride(ovX, ovY);
            if (fromCursor) {
                LevelEditor::WriteFooterInt(playData.footer, 56, (int)std::round(ovX));
                LevelEditor::WriteFooterInt(playData.footer, 60, (int)std::round(ovY));
            }
            if (m_world.LoadLevelFromData(playData, m_editor.GetThemeWorldLevel(), true)) {
                m_prevLevelDeaths = 0;
                SetScreen(AppScreen::Playing);
                ShowActionToast(fromCursor
                    ? Loc::L("PLAYTEST FROM CURSOR  -  [F5] EDIT", "光标处试玩  -  按 [F5] 返回编辑")
                    : Loc::L("PLAYTEST MODE  -  PRESS [F5] TO EDIT", "试玩模式  -  按 [F5] 返回编辑"),
                    fromCursor ? Color4{0.42f, 0.96f, 1.0f, 1.0f} : Color4{0.42f, 1.0f, 0.56f, 1.0f});
            } else {
                m_editorPlaytest = false;
                ShowActionToast(Loc::L("LEVEL EMPTY - ADD BLOCKS FIRST", "关卡为空，请先放置图块"), {1.0f, 0.45f, 0.35f, 1.0f});
            }
        }
        return;
    }
    if (m_screen == AppScreen::Paused) {
        UpdatePaused();
        return;
    }
    if (m_screen == AppScreen::LevelComplete) {
        m_endAnimTimer += dt;
        if (m_world.IsInkWashMode() && !m_sealImpactPlayed && m_endAnimTimer >= 0.24f) {
            m_sealImpactPlayed = true;
            m_world.GetAudio().PlaySoundEffect("ink_seal", 0.92f);
        }
        UpdateLevelComplete();
        return;
    }

    // Playing state
    const auto& gp = WinPlatform::GetGamepad();
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);

    // Auto-hide idle mouse cursor during active gameplay, restore immediately on movement or click
    if (m_audioPlaybackAllowed) {
        bool mouseMoved = (std::fabs(mx - m_lastMouseX) > 0.5f || std::fabs(my - m_lastMouseY) > 0.5f);
        if (m_inkSession.IsActive() || mouseMoved || WinPlatform::IsMouseDown(0) || WinPlatform::IsMouseDown(1)) {
            m_lastMouseX = mx;
            m_lastMouseY = my;
            m_mouseIdleTimer = 0.0f;
            WinPlatform::SetCursorVisible(true);
        } else {
            m_mouseIdleTimer += dt;
            if (m_mouseIdleTimer >= 2.5f) {
                WinPlatform::SetCursorVisible(false);
            }
        }
    }

    const float musicBtnX = baseW - 88.0f;
    const float pauseBtnX = baseW - 58.0f;
    const float mapBtnX   = baseW - 34.0f;
    const float mjbW = 264.0f, mjbH = 58.0f;
    const float mjbX = (baseW - mjbW) * 0.5f;
    const float mjbY = 236.0f;
    const bool pointerInMjb = m_miniJukeboxOpen && PointInRect(mx, my, mjbX, mjbY, mjbW, mjbH);

    // Keep cursor visible whenever the floating mini-jukebox deck is open
    if (m_miniJukeboxOpen && m_audioPlaybackAllowed) {
        m_mouseIdleTimer = 0.0f;
        WinPlatform::SetCursorVisible(true);
    }

    // Live mouse-wheel camera zoom during gameplay (MMB resets to 100%; wheel over Mini Jukebox skips tracks)
    {
        constexpr float kDefaultZoom = 0.70f;
        float wheel = WinPlatform::GetMouseWheelDelta();
        if (pointerInMjb && std::fabs(wheel) > 0.05f) {
            const auto& bgms = AudioSystem::GetJukeboxBgmCatalog();
            int cur = m_inGameBgmTrackIdx;
            if (cur < 0) {
                const std::string& playingId = m_world.GetAudio().GetCurrentMusic();
                cur = 0;
                for (size_t i = 0; i < bgms.size(); ++i) {
                    if (playingId == bgms[i].id) { cur = (int)i; break; }
                }
            }
            int dir = (wheel < 0.0f) ? 1 : -1;
            SetInGameBgmTrack((cur + dir + (int)bgms.size()) % (int)bgms.size());
        } else if (std::fabs(wheel) > 0.05f) {
            int notches = (int)std::round(wheel);
            if (notches == 0) notches = (wheel > 0.0f ? 1 : -1);
            int curPct = (int)std::round((m_save.cameraZoom / kDefaultZoom) * 100.0f / 5.0f) * 5;
            int nextPct = std::max(60, std::min(180, curPct + notches * 5));
            float nz = kDefaultZoom * ((float)nextPct / 100.0f);
            if (std::fabs(nz - m_save.cameraZoom) > 0.001f) {
                ApplyCameraZoom(nz, false, false);
                char zMsg[80];
                std::snprintf(zMsg, sizeof(zMsg),
                              Loc::L("ZOOM: %d%%  (WHEEL / MMB: 100%%)", "视角缩放: %d%%  (滚轮缩放 · 中键重置)"),
                              nextPct);
                ShowActionToast(zMsg, {0.46f, 0.94f, 1.0f, 1.0f});
                m_actionToastTimer = 1.2f;
            }
        }
        if (WinPlatform::WasMousePressed(2) && !pointerInMjb) {
            ApplyCameraZoom(kDefaultZoom, false, false);
            ShowActionToast(Loc::L("ZOOM: 100% (DEFAULT)", "视角缩放: 100% (默认)"), {0.46f, 0.94f, 1.0f, 1.0f});
            m_actionToastTimer = 1.2f;
        }
    }
    if (!m_inkSession.IsActive() && WinPlatform::WasKeyPressed('J')) {
        SetMiniJukeboxOpen(!m_miniJukeboxOpen);
        m_world.GetAudio().PlaySoundEffect("mouseup");
    }
    if (m_miniJukeboxOpen) {
        UpdateMiniJukebox(dt);
    }
    if (WinPlatform::WasMousePressed(0)) {
        if (PointInRect(mx, my, musicBtnX, 0.0f, 26.0f, 20.0f)) {
            SetMiniJukeboxOpen(!m_miniJukeboxOpen);
            m_world.GetAudio().PlaySoundEffect("mouseup");
            return;
        }
        if (PointInRect(mx, my, mapBtnX, 0.0f, 30.0f, 20.0f)) {
            if (m_inkEditorPlaytest) {
                SetScreen(AppScreen::InkLevelEditor);
            } else if (m_editorPlaytest) {
                SetScreen(AppScreen::LevelEditor);
            } else if (m_inkSession.IsActive()) {
                SetScreen(AppScreen::InkHub);
            } else {
                int prevSlot = m_selectedSlot;
                SelectWorld(m_selectedPack, m_hardcoreMode);
                m_selectedSlot = prevSlot;
                SetScreen(AppScreen::LevelSelect);
            }
            return;
        }
        if (PointInRect(mx, my, pauseBtnX, 0.0f, 22.0f, 20.0f)) {
            SetScreen(AppScreen::Paused);
            return;
        }
        if (pointerInMjb) {
            const auto& bgms = AudioSystem::GetJukeboxBgmCatalog();
            const int bgmCount = (int)bgms.size();
            auto resolveCurIdx = [&]() -> int {
                if (m_inGameBgmTrackIdx >= 0) return m_inGameBgmTrackIdx;
                const std::string& curId = m_world.GetAudio().GetCurrentMusic();
                for (int i = 0; i < bgmCount; ++i) {
                    if (curId == bgms[(size_t)i].id) return i;
                }
                return 0;
            };
            const float rowY = mjbY + 39.0f;
            if (PointInRect(mx, my, mjbX + mjbW - 18.0f, mjbY + 2.5f, 14.0f, 12.0f)) {
                SetMiniJukeboxOpen(false);
                m_world.GetAudio().PlaySoundEffect("mouseup");
                return;
            } else if (PointInRect(mx, my, mjbX + 6.0f, rowY, 38.0f, 15.0f)) {
                SetInGameBgmTrack(-1);
                ShowActionToast(Loc::L("BGM: LEVEL DEFAULT", "音乐: 跟随关卡原声"), {0.46f, 0.96f, 0.64f, 1.0f});
                m_world.GetAudio().PlaySoundEffect("mouseup");
                return;
            } else if (PointInRect(mx, my, mjbX + 47.0f, rowY, 20.0f, 15.0f)) {
                SetInGameBgmTrack((resolveCurIdx() + bgmCount - 1) % bgmCount);
                m_world.GetAudio().PlaySoundEffect("mouseover");
                return;
            } else if (PointInRect(mx, my, mjbX + 70.0f, rowY, 42.0f, 15.0f)) {
                m_world.GetAudio().SetMusicPaused(!m_world.GetAudio().IsMusicPaused());
                m_world.GetAudio().PlaySoundEffect("mouseup");
                return;
            } else if (PointInRect(mx, my, mjbX + 115.0f, rowY, 20.0f, 15.0f)) {
                SetInGameBgmTrack((resolveCurIdx() + 1) % bgmCount);
                m_world.GetAudio().PlaySoundEffect("mouseover");
                return;
            } else if (PointInRect(mx, my, mjbX + 138.0f, rowY, 68.0f, 15.0f)) {
                static constexpr float kReactVals[] = { 0.00f, 0.40f, 0.80f, 1.20f, 1.50f };
                int best = 2;
                float bestDiff = 99.0f;
                for (int i = 0; i < 5; ++i) {
                    float d = std::fabs(m_save.vfxAudioReactive - kReactVals[i]);
                    if (d < bestDiff) { bestDiff = d; best = i; }
                }
                m_save.vfxAudioReactive = kReactVals[(best + 1) % 5];
                SyncShaderVfxFromSave();
                if (m_audioPlaybackAllowed) m_save.Save();
                m_world.GetAudio().PlaySoundEffect("mouseover");
                return;
            } else if (PointInRect(mx, my, mjbX + 209.0f, rowY, 49.0f, 15.0f)) {
                SetMiniJukeboxOpen(false);
                m_jukeboxReturnScreen = AppScreen::Playing;
                SetScreen(AppScreen::Jukebox);
                return;
            }
            return;
        }
    }

    if (m_inkEditorPlaytest && WinPlatform::WasKeyPressed(VK_F5)) {
        SetScreen(AppScreen::InkLevelEditor);
        return;
    }
    if (m_editorPlaytest && WinPlatform::WasKeyPressed(VK_F5)) {
        SetScreen(AppScreen::LevelEditor);
        return;
    }

    if (WinPlatform::WasKeyPressed(VK_ESCAPE)) {
        if (m_miniJukeboxOpen) {
            SetMiniJukeboxOpen(false);
            m_world.GetAudio().PlaySoundEffect("mouseup");
            return;
        }
        SetScreen(AppScreen::Paused);
        return;
    }
    if (m_inputConfig.WasActionPressed(InputAction::Pause) || gp.pausePressed) {
        SetScreen(AppScreen::Paused);
        return;
    }
    if (WinPlatform::WasKeyPressed('M') || WinPlatform::WasKeyPressed(VK_TAB)) {
        if (m_inkEditorPlaytest) {
            SetScreen(AppScreen::InkLevelEditor);
            return;
        }
        if (m_editorPlaytest) {
            SetScreen(AppScreen::LevelEditor);
            return;
        }
        if (m_inkSession.IsActive()) {
            SetScreen(AppScreen::InkHub);
            return;
        }
        int prevSlot = m_selectedSlot;
        SelectWorld(m_selectedPack, m_hardcoreMode);
        m_selectedSlot = prevSlot;
        SetScreen(AppScreen::LevelSelect);
        return;
    }
    if (m_inputConfig.WasActionPressed(InputAction::Restart) || gp.restartPressed) {
        m_world.RestartLevel();
        m_prevLevelDeaths = m_world.GetDeaths();
    }
    // Definitive Edition: [Q] Quick-Switch Unlocked Hero (Classic only), [Checkpoint] Practice Checkpoint, [L] Clear
    if (!m_inkSession.IsActive() && WinPlatform::WasKeyPressed('Q')) {
        QuickSwitchHero();
    }
    if (m_inputConfig.WasActionPressed(InputAction::Checkpoint)) {
        if (m_rushActive || m_inkSession.IsBossRushActive()) {
            ShowActionToast(Loc::L("CHECKPOINTS DISABLED IN RUSH", "连战模式禁用练习检查点"), {1.0f, 0.55f, 0.35f, 1.0f});
        } else if (m_world.PlaceCheckpoint()) {
            ShowActionToast(Loc::L("PRACTICE CHECKPOINT SET  [L: CLEAR]", "已设置练习检查点  [L: 清除]"), {0.35f, 0.96f, 1.0f, 1.0f});
        }
    }
    if (WinPlatform::WasKeyPressed('L') && m_world.HasCheckpoint()) {
        m_world.ClearCheckpoint();
        ShowActionToast(Loc::L("CHECKPOINT CLEARED  [R: RANKED RUN]", "检查点已清除  [R: 正式挑战]"), {0.88f, 0.94f, 1.0f, 1.0f});
    }
    // Classic shop powerups: [E] / Gamepad LB = Shield, [F] / Gamepad RB = Slow Motion (disabled in Ink Edition)
    if (!m_inkSession.IsActive()) {
        const bool infPu = m_world.GetTuning().infPowerups;
        if ((WinPlatform::WasKeyPressed('E') || gp.shieldPressed) && (infPu || m_save.shieldCount > 0) && !m_world.HasActiveShield()) {
            if (m_world.ActivateShield() && !infPu) {
                m_save.shieldCount--;
                m_save.Save();
            }
        }
        if ((WinPlatform::WasKeyPressed('F') || gp.slowMoPressed) && (infPu || m_save.slowMoCount > 0) && !m_world.IsTimeSlowActive()) {
            if (m_rushActive) {
                ShowActionToast(Loc::L("SLOW-MO DISABLED IN WORLD RUSH", "连战模式禁用时间慢放"), {1.0f, 0.58f, 0.34f, 1.0f});
            } else if (m_world.ActivateTimeSlow() && !infPu) {
                m_save.slowMoCount--;
                m_save.Save();
            }
        }
    }

    if (!m_editorPlaytest && !m_inkEditorPlaytest && !m_rushActive && !m_inkSession.IsActive()) {
        if (WinPlatform::WasKeyPressed(VK_OEM_6) || WinPlatform::WasKeyPressed(VK_NEXT)) {
            CycleCuratedLevel(1);
            return;
        }
        if (WinPlatform::WasKeyPressed(VK_OEM_4) || WinPlatform::WasKeyPressed(VK_PRIOR)) {
            CycleCuratedLevel(-1);
            return;
        }
        if (WinPlatform::WasKeyPressed('1')) StartLevel(1);
        if (WinPlatform::WasKeyPressed('2')) StartLevel(51);
        if (WinPlatform::WasKeyPressed('3')) StartLevel(101);
        if (WinPlatform::WasKeyPressed('4')) StartLevel(41);
        if (WinPlatform::WasKeyPressed('5')) StartLevel(151);
        if (WinPlatform::WasKeyPressed('6')) StartLevel(161);
        if (WinPlatform::WasKeyPressed('7')) StartLevel(171);
        if (WinPlatform::WasKeyPressed('8')) StartLevel(181);
        if (WinPlatform::WasKeyPressed('9')) StartLevel(191);
        if (WinPlatform::WasKeyPressed('0')) StartLevel(201);
    }

    const bool peekModHeld = m_inkSession.IsActive() && m_inputConfig.IsActionDown(InputAction::PeekCamera);
    bool rawLeft = (!peekModHeld && m_inputConfig.IsActionDown(InputAction::MoveLeft)) || gp.left;
    bool rawRight = (!peekModHeld && m_inputConfig.IsActionDown(InputAction::MoveRight)) || gp.right;
    if (m_world.GetTuning().mirrorControls) {
        std::swap(rawLeft, rawRight);
    }
    bool left = false, right = false;
    ResolveSocd(rawLeft, rawRight, m_prevRawLeft, m_prevRawRight, m_lastHorizDir, left, right);
    m_prevRawLeft = rawLeft;
    m_prevRawRight = rawRight;

    bool mouseInHudBtn = PointInRect(mx, my, musicBtnX, 0.0f, 86.0f, 20.0f) || pointerInMjb;
    bool miniClickPress = m_world.IsMiniGame() && WinPlatform::WasMousePressed(0) && !mouseInHudBtn;
    bool miniClickHold = m_world.IsMiniGame() && WinPlatform::IsMouseDown(0) && !mouseInHudBtn;
    // Classic MiniDash retains W/UP jump convenience; Cyber-Ink keeps LookUp dedicated to aiming & Peek Camera!
    const bool classicUpJumpPress = !m_inkSession.IsActive() && m_inputConfig.WasActionPressed(InputAction::LookUp);
    const bool classicUpJumpHold  = !m_inkSession.IsActive() && m_inputConfig.IsActionDown(InputAction::LookUp);
    bool jumpPressed = m_inputConfig.WasActionPressed(InputAction::Jump) ||
                       classicUpJumpPress ||
                       gp.jumpPressed ||
                       miniClickPress;
    bool jumpHeld = m_inputConfig.IsActionDown(InputAction::Jump) ||
                    classicUpJumpHold ||
                    gp.jumpDown ||
                    miniClickHold;
    bool specialPressed = false;
    bool attackPressed = false;
    float attackAngleRad = 0.0f;
    bool attackHasAngle = false;
    float peekX = 0.0f;
    float peekY = 0.0f;
    if (m_inkSession.IsActive()) {
        m_inkSession.PollPlayingInput(m_world, mx, my, mouseInHudBtn, left, right, gp,
                                      specialPressed, attackPressed, attackAngleRad, attackHasAngle);
        if (std::fabs(gp.rightStickX) > 0.08f || std::fabs(gp.rightStickY) > 0.08f) {
            peekX = gp.rightStickX;
            peekY = gp.rightStickY;
            m_peekHoldTimer = 0.0f;
        } else if (peekModHeld) {
            peekX = (m_inputConfig.IsActionDown(InputAction::MoveRight) ? 1.0f : 0.0f) -
                    (m_inputConfig.IsActionDown(InputAction::MoveLeft) ? 1.0f : 0.0f);
            peekY = (m_inputConfig.IsActionDown(InputAction::LookDown) ? 1.0f : 0.0f) -
                    (m_inputConfig.IsActionDown(InputAction::LookUp) ? 1.0f : 0.0f);
            m_peekHoldTimer = 0.0f;
        } else if (!left && !right && std::fabs(m_world.GetHeroVx()) < 20.0f &&
                   (m_world.IsHeroOnGround() || m_world.IsHeroOnCeiling())) {
            const bool lookU = m_inputConfig.IsActionDown(InputAction::LookUp) || gp.up;
            const bool lookD = m_inputConfig.IsActionDown(InputAction::LookDown) || gp.down;
            if (lookU != lookD) {
                m_peekHoldTimer += dt;
                if (m_peekHoldTimer >= 0.25f) {
                    peekY = lookD ? 1.0f : -1.0f;
                }
            } else {
                m_peekHoldTimer = 0.0f;
            }
        } else {
            m_peekHoldTimer = 0.0f;
        }
    } else {
        m_peekHoldTimer = 0.0f;
        specialPressed = m_inputConfig.WasActionPressed(InputAction::DashSpecial) ||
                         WinPlatform::WasKeyPressed('X') ||
                         WinPlatform::WasKeyPressed('C') ||
                         gp.specialPressed;
    }

    m_world.Update(dt, left, right, jumpPressed, jumpHeld, specialPressed, attackPressed,
                   attackAngleRad, attackHasAngle, peekX, peekY);
    if (m_rushActive && !m_rushFinished && !m_world.IsLevelComplete()) {
        m_rushTotalTime += dt;
    }

    // Track lifetime mission counters (always drain deltas so playtest stats never leak into campaign!)
    bool statsChanged = false;
    int curDeaths = m_world.GetDeaths();
    int deltaD = (curDeaths > m_prevLevelDeaths) ? (curDeaths - m_prevLevelDeaths) : 0;
    if (curDeaths > m_prevLevelDeaths) m_prevLevelDeaths = curDeaths;
    if (m_inkSession.IsBossRushActive() && !m_inkSession.IsBossRushFinished() && !m_world.IsLevelComplete()) {
        m_inkSession.TickBossRush(dt, deltaD);
    }
    int dJumps = m_world.PopJumpsDelta();
    int dBal   = m_world.PopBalloonsDelta();
    int dPort  = m_world.PopPortalsDelta();
    int dFire  = m_world.PopFireDeathsDelta();
    int dElec  = m_world.PopElectricDeathsDelta();
    bool shieldUsed = m_world.PopShieldConsumedFlag();
    int foundSecret = m_world.PopNewlyFoundSecret();
    if (!m_editorPlaytest && !m_inkEditorPlaytest && !m_inkSession.IsActive() && !m_world.UsedTuningModifiers()) {
        if (deltaD > 0) {
            m_save.totalDeaths += deltaD;
            if (m_rushActive) m_rushTotalDeaths += deltaD;
            statsChanged = true;
        }
        if (dJumps > 0) { m_save.totalJumps += dJumps; statsChanged = true; }
        if (dBal   > 0) { m_save.totalBalloons += dBal; statsChanged = true; }
        if (dPort  > 0) { m_save.totalPortals += dPort; statsChanged = true; }
        if (dFire  > 0) { m_save.totalFireDeaths += dFire; statsChanged = true; }
        if (dElec  > 0) { m_save.totalElectricDeaths += dElec; statsChanged = true; }
        if (shieldUsed) {
            m_save.totalShieldUses++;
            m_save.Save();
            statsChanged = true;
        }
        if (statsChanged) {
            EvaluateMissions();
        }
        if (foundSecret >= 0) {
            m_save.RecordSecret(foundSecret);
            EvaluateMissions();
        }
    }

    const float completeDelay = (m_rushActive || m_inkSession.IsBossRushActive()) ? 0.50f : 0.75f;
    if (m_world.IsLevelComplete() && m_world.GetCompleteTimer() >= completeDelay) {
        int curLvl = m_world.GetCurrentLevel();
        const LevelRecord* prevRec = m_save.GetRecord(curLvl);
        m_lastPrevBestTime = (prevRec && prevRec->completed && prevRec->bestTime > 0.01f) ? prevRec->bestTime : 0.0f;
        m_lastWasPracticeRun = m_world.UsedPracticeCheckpoint();
        m_lastWasModdedRun = m_world.UsedTuningModifiers();
        const bool isUnranked = m_lastWasPracticeRun || m_lastWasModdedRun;
        m_lastEarnedStars = m_world.ComputeEarnedStars();
        m_lastClearTime = m_world.GetLevelTime();
        m_lastMushrooms = m_world.GetCollected();
        m_lastWasNewBest = !isUnranked &&
                           (!prevRec || !prevRec->completed || prevRec->bestTime <= 0.01f || m_lastClearTime < prevRec->bestTime);

        if (!isUnranked && !m_editorPlaytest && !m_inkEditorPlaytest && !m_inkSession.IsActive()) {
            bool wasWorldAlreadyComplete = !m_world.IsMiniGame();
            if (wasWorldAlreadyComplete) {
                for (int lv : ActiveLevelList()) {
                    const LevelRecord* r = m_save.GetRecord(lv);
                    if (!r || !r->completed) { wasWorldAlreadyComplete = false; break; }
                }
            }
            if (m_audioPlaybackAllowed && (m_lastWasNewBest || m_cachedGhostLevels.count(curLvl) == 0)) {
                if (m_world.SaveCurrentRunAsGhost(m_lastClearTime)) {
                    m_cachedGhostLevels.insert(curLvl);
                    m_world.LoadPbGhost(curLvl);
                }
            }
            m_save.RecordCompletion(curLvl, m_lastEarnedStars, m_lastClearTime, m_lastMushrooms);
            m_save.totalMushrooms += m_lastMushrooms;
            m_save.lifetimeMushrooms += m_lastMushrooms;
            if (!m_world.IsMiniGame() && m_world.HasExitDoor() && m_lastClearTime <= 5.0f) {
                m_save.fastClearCount++;
            }
            if (m_world.IsMiniGame()) {
                m_save.miniGameCleared = true;
                m_save.UnlockChar(7); // Exact NDK helpDialog (0x3a00e): beating The Possible Game unlocks Possible Guy!
            }
            m_save.Save();
            EvaluateMissions();

            bool isNowWorldComplete = !m_world.IsMiniGame();
            if (isNowWorldComplete) {
                for (int lv : ActiveLevelList()) {
                    const LevelRecord* r = m_save.GetRecord(lv);
                    if (!r || !r->completed) { isNowWorldComplete = false; break; }
                }
            }
            m_lastWasWorldComplete = (!wasWorldAlreadyComplete && isNowWorldComplete);
        } else if (m_inkSession.IsActive()) {
            m_inkSession.RecordClear(m_lastClearTime, m_lastEarnedStars, m_world.GetDeaths(),
                                     m_lastMushrooms, m_world.GetTotalCollectibles(),
                                     isUnranked, m_audioPlaybackAllowed,
                                     m_lastPrevBestTime, m_lastWasNewBest);
            m_lastWasWorldComplete = false;
            if (m_inkSession.IsBossRushActive()) {
                if (m_inkSession.AdvanceBossRush(m_world, m_audioPlaybackAllowed,
                                                 m_save.fxJuiceEnabled, m_audioPlaybackAllowed,
                                                 !isUnranked && m_audioPlaybackAllowed)) {
                    m_prevLevelDeaths = 0;
                    SyncMusicForCurrentState();
                    char pbuf[64];
                    std::snprintf(pbuf, sizeof(pbuf), Loc::L("PANTHEON %d/%d  -  %s", "首领试炼 %d/%d  -  %s"),
                                  m_inkSession.GetBossRushIndex() + 1, m_inkSession.GetBossRushCount(),
                                  m_inkSession.GetCurrentBossRushName(Loc::IsZh()));
                    ShowActionToast(pbuf, {1.0f, 0.86f, 0.30f, 1.0f});
                    return;
                }
                m_world.GetAudio().PlaySoundEffect("world_complete_with_applause");
                SetScreen(AppScreen::LevelComplete);
                return;
            }
        } else {
            m_lastWasWorldComplete = false;
        }

        // World Rush continuous gauntlet: auto-advance seamlessly or show Rush Finish screen!
        if (m_rushActive) {
            const auto& lvls = ActiveLevelList();
            if (m_rushLevelIdx + 1 < (int)lvls.size()) {
                m_rushLevelIdx++;
                if (LoadLevel(lvls[(size_t)m_rushLevelIdx])) {
                    m_selectedSlot = m_rushLevelIdx;
                    SyncMusicForCurrentState();
                    char rbuf[64];
                    std::snprintf(rbuf, sizeof(rbuf), Loc::L("RUSH %d/%d  -  %.2fs", "连战 %d/%d  -  %.2fs"),
                                  m_rushLevelIdx + 1, (int)lvls.size(), m_rushTotalTime);
                    ShowActionToast(rbuf, {1.0f, 0.88f, 0.25f, 1.0f});
                    return;
                }
            }
            // Completed the final level of the World Rush!
            m_rushFinished = true;
            m_rushWasNewBest = m_save.RecordRushCompletion(ActiveRushKey(), m_rushTotalTime);
            m_world.GetAudio().PlaySoundEffect("world_complete_with_applause");
            SetScreen(AppScreen::LevelComplete);
            return;
        }

        if (m_lastWasWorldComplete) {
            m_world.GetAudio().PlaySoundEffect("world_complete_with_applause");
        }
        SetScreen(AppScreen::LevelComplete);
    }
}

void GameApp::DrawLauncher() {
    m_world.Draw(false);
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_uiAnimTimer * 5.0f);
    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();

    WinPlatform::SetOrthoProjection(baseW, baseH);

    // Theme-aware atmospheric backdrop driven by Launcher's independent UI skin
    const UiTheme::SkinPalette& lpal = UiTheme::GetPalette(m_save.launcherUiSkin);
    const float halfW = baseW * 0.5f;
    WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, baseH,
                                  {lpal.barTop.r, lpal.barTop.g, lpal.barTop.b, lpal.isLight ? 0.78f : 0.80f},
                                  {lpal.barBot.r, lpal.barBot.g, lpal.barBot.b, lpal.isLight ? 0.86f : 0.88f});
    WinPlatform::DrawGradientQuadH(0.0f, 0.0f, baseW, baseH,
                                   {lpal.accent.r, lpal.accent.g, lpal.accent.b, lpal.isLight ? 0.05f : 0.08f},
                                   {lpal.primary.r, lpal.primary.g, lpal.primary.b, lpal.isLight ? 0.05f : 0.09f});
    WinPlatform::DrawQuad(halfW - 0.6f, 26.0f, 1.2f, baseH - 50.0f, {lpal.gold.r, lpal.gold.g, lpal.gold.b, 0.36f});

    // Shared global top bar (y=0..26)
    DrawTopBar(baseW, 26.0f);
    DrawArcadePanel(ox + 8.0f, 4.0f, 96.0f, 18.0f,
                    {0.10f, 0.24f, 0.38f, 0.94f}, {0.06f, 0.14f, 0.26f, 0.96f},
                    {0.34f, 0.78f, 0.96f, 0.86f}, 1.5f);
    DrawTextCenteredInBox(font, ox + 8.0f, 4.0f, 96.0f, 18.0f,
                          Loc::L("MINIDASH", "迷你冲刺"), 0.235f, {0.92f, 0.97f, 1.0f, 1.0f}, 3.0f, 1.5f);

    DrawArcadeButton(ox + 108.0f, 4.0f, 68.0f, 18.0f,
                     {0.42f, 0.14f, 0.17f, 0.94f}, {0.24f, 0.08f, 0.10f, 0.96f},
                     {0.84f, 0.38f, 0.42f, 0.88f}, false);
    DrawTextCenteredInBox(font, ox + 108.0f, 4.0f, 68.0f, 18.0f,
                          Loc::L("QUIT ESC", "退出 ESC"), 0.215f, {1.0f, 0.90f, 0.90f, 1.0f}, 2.0f, 1.5f);
    DrawSharedGlobalUtilityPills(ox);

    // Centered breathing logo above the two parallel portals
    float logoBob = 1.4f * std::sin(m_uiAnimTimer * 2.1f);
    float logoScale = 0.35f * (1.0f + 0.012f * std::sin(m_uiAnimTimer * 2.1f));
    WinPlatform::SetAdditiveBlending(true);
    atl.DrawSpriteCentered("2x_fxend_beams", ox + 240.0f, 56.0f, 0.30f, 0.30f,
                           m_uiAnimTimer * 8.0f, {1.0f, 0.88f, 0.35f, 0.22f});
    WinPlatform::SetAdditiveBlending(false);
    atl.DrawSpriteCentered("2x_logo_minidash", ox + 240.0f, 56.0f + logoBob, logoScale, logoScale);

    const int curChar = std::max(0, std::min(7, m_save.selectedCharacter));
    const int totalStars = m_save.GetTotalStars();
    const int totalGold = m_save.GetGoldCount();
    const int inkCleared = m_inkSession.GetClearedCount();
    const int inkTotal = std::max(1, m_inkSession.GetStageCount());

    // LEFT CARD: CLASSIC MINIDASH (ox+16, 92, 216, 192)
    {
        const float cx = ox + 16.0f, cy = 92.0f, cw = 216.0f, ch = 192.0f;
        const bool sel = (m_launcherCursor == 0);
        const float lift = sel ? 1.5f : 0.0f;
        DrawArcadeButton(cx, cy, cw, ch,
                         sel ? Color4{0.12f, 0.34f, 0.56f, 0.98f} : Color4{0.08f, 0.19f, 0.32f, 0.95f},
                         sel ? Color4{0.06f, 0.18f, 0.32f, 0.98f} : Color4{0.04f, 0.11f, 0.20f, 0.96f},
                         sel ? Color4{1.0f, 0.86f, 0.24f, 1.0f}   : Color4{0.34f, 0.72f, 0.94f, 0.86f},
                         sel, pulse);
        // Classic preview pane
        const float px = cx + 8.0f, py = cy - lift + 8.0f, pw = 200.0f, ph = 82.0f;
        WinPlatform::DrawQuad(px - 1.0f, py - 1.0f, pw + 2.0f, ph + 2.0f, {0.16f, 0.42f, 0.66f, 0.90f});
        WinPlatform::DrawGradientQuad(px, py, pw, ph - 18.0f, {0.26f, 0.62f, 0.90f, 1.0f}, {0.62f, 0.86f, 0.98f, 1.0f});
        WinPlatform::DrawGradientQuad(px, py + ph - 18.0f, pw, 18.0f, {0.30f, 0.72f, 0.32f, 1.0f}, {0.16f, 0.46f, 0.20f, 1.0f});
        WinPlatform::DrawQuad(px, py + ph - 20.0f, pw, 3.0f, {0.50f, 0.90f, 0.42f, 1.0f});
        WinPlatform::DrawTriangle(px, py + ph - 18.0f, px + 56.0f, py + ph - 46.0f, px + 114.0f, py + ph - 18.0f, {0.22f, 0.56f, 0.38f, 0.58f});
        WinPlatform::DrawTriangle(px + 92.0f, py + ph - 18.0f, px + 152.0f, py + ph - 52.0f, px + pw, py + ph - 18.0f, {0.18f, 0.48f, 0.34f, 0.62f});
        float hBob = 1.6f * std::sin(m_uiAnimTimer * 3.1f);
        float bBob = 1.8f * std::sin(m_uiAnimTimer * 2.7f + 1.2f);
        WinPlatform::DrawQuad(px + 22.0f, py + 24.0f + hBob, 36.0f, 38.0f, {0.10f, 0.24f, 0.40f, 0.94f});
        WinPlatform::DrawQuad(px + 23.0f, py + 25.0f + hBob, 34.0f, 36.0f, {0.98f, 0.99f, 1.0f, 0.96f});
        atl.DrawSprite(kShopChars[curChar].openSprite, px + 24.0f, py + 26.0f + hBob, 32.0f, 34.0f);
        atl.DrawSpriteCentered("2x_menu_button_play_pas", px + 102.0f, py + 40.0f, 0.40f, 0.40f);
        if (m_menuBirdTex.id) {
            WinPlatform::DrawTexturedQuad(m_menuBirdTex.id, px + 144.0f, py + 20.0f + bBob, 34.0f, 35.0f,
                                          0.0f, 0.0f, 1.0f, 1.0f, {1.0f, 1.0f, 1.0f, 1.0f});
        }
        atl.DrawSprite("2x_fxend_goldpad", px + 174.0f, py + 7.0f, 18.0f, 13.0f);

        DrawTextCenteredInBox(font, cx + 10.0f, cy - lift + 96.0f, 196.0f, 22.0f,
                              Loc::L("CLASSIC", "经典原版"), 0.36f,
                              sel ? Color4{1.0f, 0.96f, 0.52f, 1.0f} : Color4{0.94f, 0.98f, 1.0f, 1.0f}, 2.0f, 1.5f);
        int classicLvlTotal = 0;
        for (const auto& pk : m_packs) {
            classicLvlTotal += (int)pk.casualLevels.size() + (int)pk.hardcoreLevels.size();
        }
        char cFeat[64];
        std::snprintf(cFeat, sizeof(cFeat),
                      Loc::L("%d LVL · SHOP · EDITOR", "%d 关 · 商店 · 编辑器"),
                      classicLvlTotal);
        DrawTextCenteredInBox(font, cx + 10.0f, cy - lift + 118.0f, 196.0f, 14.0f,
                              cFeat, 0.21f,
                              {0.78f, 0.92f, 1.0f, 0.96f}, 2.0f, 1.0f);
        char cSub[64];
        std::snprintf(cSub, sizeof(cSub), Loc::L("%d/%d*  ·  %d GOLD", "%d/%d*  ·  %d 金牌"),
                      totalStars, m_maxEarnableStars, totalGold);
        DrawTextCenteredInBox(font, cx + 10.0f, cy - lift + 134.0f, 196.0f, 13.0f, cSub, 0.205f,
                              {1.0f, 0.92f, 0.44f, 1.0f}, 2.0f, 1.0f);
        float starPct = (m_maxEarnableStars > 0) ? ((float)totalStars / (float)m_maxEarnableStars) : 0.0f;
        DrawProgressBar(cx + 22.0f, cy - lift + 149.0f, 172.0f, 6.5f, starPct,
                        {0.46f, 1.0f, 0.54f, 1.0f}, {0.16f, 0.72f, 0.34f, 1.0f});
        DrawArcadePanel(cx + 18.0f, cy - lift + 161.0f, 180.0f, 22.0f,
                        sel ? Color4{0.20f, 0.62f, 0.30f, 0.98f} : Color4{0.12f, 0.36f, 0.24f, 0.94f},
                        sel ? Color4{0.10f, 0.38f, 0.18f, 0.98f} : Color4{0.06f, 0.22f, 0.14f, 0.96f},
                        sel ? Color4{1.0f, 0.88f, 0.26f, 0.98f}  : Color4{0.40f, 0.86f, 0.54f, 0.88f}, 1.0f);
        DrawTextCenteredInBox(font, cx + 18.0f, cy - lift + 161.0f, 180.0f, 22.0f,
                              Loc::L("ENTER CLASSIC  [1]", "进入原版  [1 / 回车]"), 0.23f,
                              {0.96f, 1.0f, 0.94f, 1.0f}, 2.0f, 1.5f);
    }

    // RIGHT CARD: CYBER-INK EDITION (ox+248, 92, 216, 192) — follows Launcher's independent UI skin
    {
        const float cx = ox + 248.0f, cy = 92.0f, cw = 216.0f, ch = 192.0f;
        const bool sel = (m_launcherCursor == 1);
        const float lift = sel ? 1.5f : 0.0f;
        const Color4 cPri = lpal.primary;
        const Color4 cAcc = lpal.accent;
        const Color4 cGold = lpal.gold;
        const Color4 cTxt = lpal.text;
        const Color4 cSub = lpal.sub;
        WinPlatform::DrawQuad(cx + 2.5f, cy + 3.5f, cw, ch, lpal.shadow);
        if (sel) {
            WinPlatform::DrawQuad(cx - 2.0f, cy - lift - 2.0f, cw + 4.0f, ch + 4.0f,
                                  {cPri.r, cPri.g, cPri.b, 0.24f + 0.14f * pulse});
        }
        WinPlatform::DrawQuad(cx, cy - lift, cw, ch, sel ? cPri : lpal.border);
        WinPlatform::DrawGradientQuad(cx + 1.5f, cy - lift + 1.5f, cw - 3.0f, ch - 3.0f,
                                      lpal.cardTop, lpal.cardBot);

        // Nano Banana mountain artwork blending into card surface
        const float px = cx + 8.0f, py = cy - lift + 8.0f, pw = 200.0f, ph = 84.0f;
        const Texture& hubTex = m_world.GetInkCyberBg(4);
        if (hubTex.id != 0) {
            WinPlatform::DrawTexturedQuad(hubTex.id, px, py, pw, ph, 0.0f, 0.0f, 1.0f, 1.0f, {1.0f, 1.0f, 1.0f, 1.0f});
            WinPlatform::DrawGradientQuad(px, py + ph * 0.48f, pw, ph * 0.52f,
                                          {lpal.cardTop.r, lpal.cardTop.g, lpal.cardTop.b, 0.0f},
                                          {lpal.cardTop.r, lpal.cardTop.g, lpal.cardTop.b, 0.96f});
        } else {
            WinPlatform::DrawGradientQuad(px, py, pw, ph, lpal.panelTop, lpal.panelBot);
            DrawInkSunDisc(px + 158.0f, py + 24.0f, 15.0f, {cPri.r, cPri.g, cPri.b, 0.72f}, {cGold.r, cGold.g, cGold.b, 0.0f});
        }
        // Seal badge with solid bevel
        WinPlatform::DrawQuad(px + 7.0f, py + 8.5f, 16.0f, 16.0f, lpal.primaryBevel);
        WinPlatform::DrawQuad(px + 7.0f, py + 7.0f, 16.0f, 16.0f, cPri);
        const char* sg = Loc::L("I", "墨");
        float sgSc = FitFontScale(font, sg, Loc::IsZh() ? 0.21f : 0.17f, 11.0f, 11.0f);
        font.Render(px + 15.0f - font.GetStringWidth(sg, sgSc) * 0.5f,
                    py + 15.0f - font.GetLineHeight(sgSc) * 0.5f, sg, sgSc, lpal.primaryText);

        WinPlatform::DrawQuad(cx + 16.0f, cy - lift + 93.0f, cw - 32.0f, 1.0f, lpal.line);

        const char* iTitle = Loc::L("CYBER-INK", "赛博水墨");
        float itSc = FitFontScale(font, iTitle, 0.34f, 190.0f, 22.0f);
        if (!lpal.isLight) {
            font.Render(cx + (cw - font.GetStringWidth(iTitle, itSc)) * 0.5f + 1.0f, cy - lift + 99.5f, iTitle, itSc, {0.03f, 0.02f, 0.06f, 0.78f});
        }
        font.Render(cx + (cw - font.GetStringWidth(iTitle, itSc)) * 0.5f, cy - lift + 98.0f, iTitle, itSc, cTxt);

        char iSubBuf[64];
        std::snprintf(iSubBuf, sizeof(iSubBuf),
                      Loc::L("%d CHAPTERS · PARKOUR & BOSS", "%d 关 · 跑酷解谜首领"),
                      inkTotal);
        const char* iSub = iSubBuf;
        float isSc = FitFontScale(font, iSub, 0.195f, 196.0f, 13.0f);
        font.Render(cx + (cw - font.GetStringWidth(iSub, isSc)) * 0.5f, cy - lift + 120.5f, iSub, isSc, cSub);

        char iProg[64];
        std::snprintf(iProg, sizeof(iProg), Loc::L("STAGES: %d/%d CLEAR", "进度: %d/%d 通关"), inkCleared, inkTotal);
        float ipSc = FitFontScale(font, iProg, 0.20f, 196.0f, 13.0f);
        font.Render(cx + (cw - font.GetStringWidth(iProg, ipSc)) * 0.5f, cy - lift + 135.5f, iProg, ipSc, cGold);

        WinPlatform::DrawQuad(cx + 22.0f, cy - lift + 149.5f, 172.0f, 5.5f, lpal.line);
        float iPct = (float)inkCleared / (float)inkTotal;
        if (iPct > 0.001f) {
            WinPlatform::DrawGradientQuadH(cx + 22.0f, cy - lift + 149.5f, 172.0f * iPct, 5.5f, cAcc, cGold);
        }
        if (sel) {
            WinPlatform::DrawQuad(cx + 18.0f, cy - lift + 162.0f, 180.0f, 22.5f, lpal.primaryBevel);
            WinPlatform::DrawGradientQuad(cx + 18.0f, cy - lift + 160.0f, 180.0f, 22.0f, cPri, lpal.primaryBot);
            WinPlatform::DrawQuad(cx + 18.0f, cy - lift + 160.0f, 180.0f, 1.2f, {1.0f, 1.0f, 1.0f, lpal.isLight ? 0.25f : 0.45f});
        } else {
            WinPlatform::DrawQuad(cx + 17.5f, cy - lift + 159.5f, 181.0f, 24.0f, {cAcc.r, cAcc.g, cAcc.b, 0.60f});
            WinPlatform::DrawQuad(cx + 18.5f, cy - lift + 160.5f, 179.0f, 22.0f, lpal.btnTop);
        }
        const char* cta = Loc::L("ENTER CYBER-INK [2]", "进入赛博水墨 [2 / 回车]");
        float ctaSc = FitFontScale(font, cta, 0.22f, 170.0f, 18.0f);
        font.Render(cx + 18.0f + (180.0f - font.GetStringWidth(cta, ctaSc)) * 0.5f,
                    cy - lift + 160.0f + (22.0f - font.GetLineHeight(ctaSc)) * 0.5f,
                    cta, ctaSc, sel ? lpal.primaryText : cAcc);
    }

    // Shared global bottom hint bar
    DrawBottomBar(baseW, 296.0f, 24.0f);
    {
        const char* hint = Loc::L("LEFT/RIGHT: SELECT  -  ENTER: OPEN  -  J: MUSIC  -  F5: TUNE  -  F8: UI/FONT  -  F9: ZH/EN  -  ESC: QUIT",
                                  "左右键: 选择  -  回车: 进入  -  J: 音乐室  -  F5: 调试  -  F8: 皮肤/字体  -  F9: 中/英  -  ESC: 退出");
        DrawTextCenteredInBox(font, ox, 296.0f, 480.0f, 24.0f, hint, 0.22f, {0.84f, 0.92f, 1.0f, 1.0f}, 10.0f, 2.0f);
    }
}

void GameApp::DrawInkHub() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    const HgeFont& font = m_world.GetFont();

    WinPlatform::SetOrthoProjection(baseW, baseH);

    // 1. Cyber-Ink full-bleed backdrop, vertical filtered stage list, and floating hero showcase
    m_inkSession.DrawHubContent(m_world, font, m_uiAnimTimer, baseW, baseH);

    // Raw text helper (bypass UiTheme::MapText so Cyber-Ink uses exact palette hierarchy)
    const UiTheme::SkinPalette& pal = UiTheme::GetPalette(m_inkSession.GetUiSkin());
    auto rawCenter = [&](float x, float y, float w, float h, std::string_view text,
                         float baseScale, const Color4& col, float padX = 4.0f) {
        float tw = 0.0f;
        float sc = FitFontScale(font, text, baseScale, std::max(4.0f, w - padX), std::max(4.0f, h - 2.0f), &tw);
        float th = font.GetLineHeight(sc);
        font.Render(x + (w - tw) * 0.5f, y + (h - th) * 0.5f, text, sc, col);
    };
    auto drawInkPill = [&](float x, float y, float w, float h, const Color4& brd) {
        WinPlatform::DrawQuad(x, y, w, h, brd);
        WinPlatform::DrawGradientQuad(x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f, pal.btnTop, pal.btnBot);
    };

    // 2. Theme-Matched Cyber-Ink Header
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, 26.0f, pal.barTop);
    WinPlatform::DrawQuad(0.0f, 25.0f, baseW, 1.0f, pal.line);

    drawInkPill(ox + 8.0f, 4.0f, 80.0f, 18.0f, pal.border);
    rawCenter(ox + 8.0f, 4.0f, 80.0f, 18.0f, Loc::L("< LAUNCHER", "< 返回入口"), 0.21f, pal.text);

    WinPlatform::DrawQuad(ox + 96.0f, 7.0f, 2.5f, 12.0f, pal.primary);
    rawCenter(ox + 101.0f, 4.0f, 80.0f, 18.0f, Loc::L("CYBER-INK", "赛博水墨"), 0.22f, pal.text);

    // Utility pills (exact hit-test rects matching HandleSharedGlobalUtilityPills!)
    {
        drawInkPill(ox + 248.0f, 4.0f, 48.0f, 18.0f, {pal.accent.r, pal.accent.g, pal.accent.b, 0.50f});
        rawCenter(ox + 248.0f, 4.0f, 48.0f, 18.0f, Loc::L("KEYS F7", "按键 F7"), 0.20f, pal.text, 2.0f);
    }
    {
        drawInkPill(ox + 299.0f, 4.0f, 59.0f, 18.0f, {pal.accent.r, pal.accent.g, pal.accent.b, 0.52f});
        float eq0 = 4.0f + 4.5f * (0.5f + 0.5f * std::sin(m_uiAnimTimer * 7.2f));
        float eq1 = 4.0f + 6.5f * (0.5f + 0.5f * std::sin(m_uiAnimTimer * 8.9f + 1.1f));
        float eq2 = 4.0f + 4.5f * (0.5f + 0.5f * std::sin(m_uiAnimTimer * 6.1f + 2.3f));
        WinPlatform::DrawQuad(ox + 303.0f, 17.0f - eq0, 2.0f, eq0, pal.accent);
        WinPlatform::DrawQuad(ox + 306.0f, 17.0f - eq1, 2.0f, eq1, pal.primary);
        WinPlatform::DrawQuad(ox + 309.0f, 17.0f - eq2, 2.0f, eq2, pal.gold);
        rawCenter(ox + 313.0f, 4.0f, 43.0f, 18.0f, Loc::L("MUSIC J", "音乐 J"), 0.20f, pal.text, 2.0f);
    }
    {
        bool zh = Loc::IsZh();
        drawInkPill(ox + 361.0f, 4.0f, 44.0f, 18.0f, pal.border);
        rawCenter(ox + 361.0f, 4.0f, 44.0f, 18.0f, zh ? "中/EN" : "EN/中", 0.21f, pal.gold, 2.0f);
    }
    {
        drawInkPill(ox + 408.0f, 4.0f, 64.0f, 18.0f, pal.border);
        rawCenter(ox + 408.0f, 4.0f, 64.0f, 18.0f, Loc::L("UI  F8", "外观 F8"), 0.205f, pal.sub, 2.0f);
    }

    // 3. Theme-Matched Cyber-Ink Footer Bar
    WinPlatform::DrawQuad(0.0f, 296.0f, baseW, 24.0f, pal.barBot);
    WinPlatform::DrawQuad(0.0f, 296.0f, baseW, 1.0f, pal.line);
    const char* hint = Loc::L("UP/DN: STAGE  ·  Q/TAB: FILTER  ·  ENTER: PLAY  ·  F5: TUNE  ·  F7: KEYS  ·  F8: THEME  ·  ESC: BACK",
                              "上下: 选关  ·  Q/TAB: 筛选  ·  回车: 开始  ·  F5: 调试  ·  F7: 按键  ·  F8: 主题  ·  ESC: 返回");
    rawCenter(ox, 296.0f, 480.0f, 24.0f, hint, 0.205f, pal.sub, 10.0f);
}

void GameApp::DrawMainMenu() {
    m_world.Draw(false);
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_uiAnimTimer * 5.2f);
    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();

    WinPlatform::SetOrthoProjection(baseW, baseH);

    // 1. 3-band atmospheric cinematic vignette (airy Xuan mist in Ink-Wash mode)
    const bool inkMenu = (UiTheme::GetSkin() == UiTheme::InkWash);
    if (inkMenu) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 110.0f,
                                      {0.96f, 0.94f, 0.88f, 0.44f}, {0.96f, 0.94f, 0.88f, 0.08f});
        WinPlatform::DrawGradientQuad(0.0f, 110.0f, baseW, 130.0f,
                                      {0.96f, 0.94f, 0.88f, 0.08f}, {0.94f, 0.92f, 0.86f, 0.16f});
        WinPlatform::DrawGradientQuad(0.0f, 240.0f, baseW, baseH - 240.0f,
                                      {0.94f, 0.92f, 0.86f, 0.16f}, {0.92f, 0.90f, 0.84f, 0.56f});
    } else {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 110.0f,
                                      {0.03f, 0.06f, 0.15f, 0.62f}, {0.03f, 0.06f, 0.14f, 0.24f});
        WinPlatform::DrawGradientQuad(0.0f, 110.0f, baseW, 130.0f,
                                      {0.03f, 0.06f, 0.14f, 0.24f}, {0.04f, 0.07f, 0.16f, 0.34f});
        WinPlatform::DrawGradientQuad(0.0f, 240.0f, baseW, baseH - 240.0f,
                                      {0.04f, 0.07f, 0.16f, 0.34f}, {0.02f, 0.04f, 0.10f, 0.76f});

        // Subtle floating golden/sky ambient motes
        WinPlatform::SetAdditiveBlending(true);
        for (int i = 0; i < 10; ++i) {
            float phase = (float)i * 1.37f;
            float mxPos = std::fmod((float)i * 57.3f + m_uiAnimTimer * (6.0f + (float)(i % 3) * 3.0f) + 12.0f * std::sin(m_uiAnimTimer * 0.9f + phase), baseW);
            float myPos = baseH - std::fmod((float)i * 39.7f + m_uiAnimTimer * (9.0f + (float)(i % 4) * 2.5f), baseH - 20.0f) - 10.0f;
            float mAlpha = 0.22f + 0.16f * std::sin(m_uiAnimTimer * 2.6f + phase);
            Color4 mCol = (i % 2 == 0) ? Color4{1.0f, 0.90f, 0.38f, mAlpha} : Color4{0.48f, 0.90f, 1.0f, mAlpha * 0.85f};
            atl.DrawSpriteCentered("2x_fxend_fxstar", mxPos, myPos, 0.075f + (i % 3) * 0.02f, 0.075f + (i % 3) * 0.02f,
                                   m_uiAnimTimer * (22.0f + i * 3.0f), mCol);
        }
        WinPlatform::SetAdditiveBlending(false);
    }

    // Original curved golden arcade hill anchored across bottom behind footer
    if (m_menuPodTex.id) {
        WinPlatform::DrawTexturedQuad(m_menuPodTex.id, 0.0f, 266.0f, baseW, 54.0f,
                                      0.0f, 0.0f, 1.0f, 1.0f,
                                      inkMenu ? Color4{0.76f, 0.83f, 0.79f, 0.38f} : Color4{1.0f, 0.96f, 0.85f, 0.90f});
    }

    // 2. Slim floating top pill bar (y = 0..26)
    DrawTopBar(baseW, 26.0f);
    const int curChar = std::max(0, std::min(7, m_save.selectedCharacter));
    const int totalStars = m_save.GetTotalStars();
    const int totalGold = m_save.GetGoldCount();
    const int totalSecrets = m_save.GetSecretsCount();
    const int totalMissions = m_save.GetCompletedMissionsCount();
    const int starPctInt = (m_maxEarnableStars > 0) ? (int)std::round((float)totalStars * 100.0f / (float)m_maxEarnableStars) : 0;

    // Left Hero Pill (ox+8, 4, 96, 18)
    DrawArcadePanel(ox + 8.0f, 4.0f, 96.0f, 18.0f,
                    {0.10f, 0.24f, 0.38f, 0.94f}, {0.06f, 0.14f, 0.26f, 0.96f},
                    {0.34f, 0.78f, 0.96f, 0.86f}, 1.5f);
    atl.DrawSprite(kShopChars[curChar].openSprite, ox + 12.0f, 5.5f, 14.0f, 15.0f);
    {
        const char* hName = World::GetCharacterName(curChar);
        DrawTextLeftInBox(font, ox + 26.0f, 4.0f, 76.0f, 18.0f, hName, 0.23f, {0.72f, 0.96f, 1.0f, 1.0f}, 2.0f, 3.0f, 1.5f);
    }

    // Center Progress Pill (ox+107, 4, 138, 18 — crisp clearance before KEYS F7 pill at ox+248!)
    DrawArcadePanel(ox + 107.0f, 4.0f, 138.0f, 18.0f,
                    {0.05f, 0.09f, 0.16f, 0.92f}, {0.03f, 0.06f, 0.12f, 0.95f},
                    {0.34f, 0.48f, 0.68f, 0.75f}, 1.5f);
    {
        char sBuf[32], mBuf[24], secBuf[24];
        std::snprintf(sBuf, sizeof(sBuf), "%d/%d", totalStars, m_maxEarnableStars);
        std::snprintf(mBuf, sizeof(mBuf), "%d", m_save.totalMushrooms);
        std::snprintf(secBuf, sizeof(secBuf), "%d/32", totalSecrets);

        atl.DrawSpriteCentered("2x_fxend_star", ox + 116.0f, 13.0f, 0.095f, 0.095f);
        DrawTextLeftInBox(font, ox + 123.0f, 4.0f, 42.0f, 18.0f, sBuf, 0.205f, {1.0f, 0.92f, 0.36f, 1.0f}, 1.0f, 1.0f, 1.5f);

        atl.DrawSpriteCentered("2x_gui_mushroom", ox + 171.0f, 13.0f, 0.19f, 0.19f);
        DrawTextLeftInBox(font, ox + 178.0f, 4.0f, 26.0f, 18.0f, mBuf, 0.205f, {1.0f, 0.88f, 0.46f, 1.0f}, 1.0f, 1.0f, 1.5f);

        WinPlatform::DrawRotatedQuad(ox + 210.0f, 13.0f, 7.2f, 7.2f, 45.0f,
                                     UiTheme::IsLightSkin() ? Color4{0.22f, 0.46f, 0.56f, 0.96f} : Color4{0.22f, 0.80f, 0.96f, 0.96f});
        DrawTextLeftInBox(font, ox + 217.0f, 4.0f, 26.0f, 18.0f, secBuf, 0.205f, {0.68f, 0.96f, 1.0f, 1.0f}, 1.0f, 1.0f, 1.5f);
    }

    DrawSharedGlobalUtilityPills(ox);

    // 3. Breathing Hero Logo + Rotating Golden Sunbeams (y = 26..104)
    float logoBob = 1.6f * std::sin(m_uiAnimTimer * 2.2f);
    float logoScale = 0.44f * (1.0f + 0.014f * std::sin(m_uiAnimTimer * 2.2f));
    WinPlatform::SetAdditiveBlending(true);
    atl.DrawSpriteCentered("2x_fxend_beams", ox + 240.0f, 64.0f, 0.38f, 0.38f,
                           m_uiAnimTimer * 10.0f, {1.0f, 0.88f, 0.35f, 0.28f});
    WinPlatform::SetAdditiveBlending(false);
    atl.DrawSpriteCentered("2x_logo_minidash", ox + 240.0f, 64.0f + logoBob, logoScale, logoScale);

    // 4. Top Feature Row (y = 104..154): Hero Pedestal + Full-Width PLAY Card + Gold Pedestal
    float heroBob = 1.2f * std::sin(m_uiAnimTimer * 3.0f);
    DrawArcadePanel(ox + 12.0f, 104.0f, 76.0f, 50.0f,
                    {0.10f, 0.22f, 0.34f, 0.92f}, {0.06f, 0.12f, 0.22f, 0.95f},
                    {0.34f, 0.78f, 0.94f, 0.84f}, 2.5f);
    atl.DrawSprite(kShopChars[curChar].openSprite, ox + 16.0f, 113.0f + heroBob, 30.0f, 32.0f);
    DrawTextCenteredInBox(font, ox + 48.0f, 108.0f, 36.0f, 17.0f, Loc::L("HERO", "角色"), 0.23f, {0.72f, 0.94f, 1.0f, 1.0f}, 2.0f, 1.5f);
    DrawArcadePanel(ox + 50.0f, 129.0f, 32.0f, 15.0f,
                    {0.18f, 0.44f, 0.62f, 0.96f}, {0.10f, 0.28f, 0.44f, 0.96f},
                    {0.46f, 0.90f, 1.0f, 0.90f}, 1.0f);
    DrawTextCenteredInBox(font, ox + 50.0f, 129.0f, 32.0f, 15.0f, "[C]", 0.23f, {1.0f, 0.98f, 0.68f, 1.0f}, 2.0f, 1.5f);

    // Center Primary CTA (idx 0): PLAY WORLDS
    {
        float bx = 0.0f, by = 0.0f, bw = 0.0f, bh = 0.0f;
        GetMainMenuCardRect(0, ox, bx, by, bw, bh);
        bool sel = (m_menuCursor == 0);
        float lift = sel ? 1.5f : 0.0f;
        Color4 tBg = sel ? Color4{0.18f, 0.62f, 0.28f, 0.98f} : Color4{0.10f, 0.38f, 0.24f, 0.94f};
        Color4 bBg = sel ? Color4{0.09f, 0.38f, 0.17f, 0.98f} : Color4{0.05f, 0.22f, 0.14f, 0.96f};
        Color4 brd = sel ? Color4{1.0f, 0.88f, 0.22f, 1.0f} : Color4{0.34f, 0.84f, 0.48f, 0.88f};
        DrawArcadeButton(bx, by, bw, bh, tBg, bBg, brd, sel, pulse);

        float playPulse = sel ? (1.0f + 0.04f * std::sin(m_uiAnimTimer * 5.2f)) : 1.0f;
        float pw = 52.0f * playPulse, ph = 30.0f * playPulse;
        atl.DrawSprite(sel ? "2x_menu_button_play_pas" : "2x_menu_button_play_act",
                       bx + 32.0f - pw * 0.5f, by - lift + 25.0f - ph * 0.5f, pw, ph);

        float tx = bx + 66.0f;
        const char* playTitle = Loc::L("PLAY WORLDS", "开始冒险");
        DrawTextLeftInBox(font, tx, by - lift + 4.0f, 220.0f, 19.0f, playTitle, 0.34f,
                          sel ? Color4{1.0f, 0.97f, 0.52f, 1.0f} : Color4{0.94f, 1.0f, 0.95f, 1.0f}, 0.0f, 2.0f, 1.5f);
        char sub0[64];
        std::snprintf(sub0, sizeof(sub0), Loc::L("180 LVL - %d/%d*", "180 关 - %d/%d*"), totalStars, m_maxEarnableStars);
        DrawTextLeftInBox(font, tx, by - lift + 22.5f, 220.0f, 12.5f, sub0, 0.23f, {0.82f, 0.96f, 0.86f, 1.0f}, 0.0f, 2.0f, 1.0f);
        float starPct = (m_maxEarnableStars > 0) ? ((float)totalStars / (float)m_maxEarnableStars) : 0.0f;
        DrawProgressBar(tx, by - lift + 37.0f, 212.0f, 7.0f, starPct,
                        {0.46f, 1.0f, 0.54f, 1.0f}, {0.16f, 0.72f, 0.34f, 1.0f});
    }

    // Right Mascot & Gold Pedestal (ox+394, 104, 74, 50)
    float birdBob = 1.4f * std::sin(m_uiAnimTimer * 2.8f + 1.1f);
    DrawArcadePanel(ox + 394.0f, 104.0f, 74.0f, 50.0f,
                    {0.24f, 0.19f, 0.09f, 0.92f}, {0.12f, 0.10f, 0.06f, 0.95f},
                    {0.92f, 0.74f, 0.24f, 0.86f}, 2.5f);
    if (m_menuBirdTex.id) {
        WinPlatform::DrawTexturedQuad(m_menuBirdTex.id, ox + 396.0f, 113.0f + birdBob, 30.0f, 31.0f,
                                      0.0f, 0.0f, 1.0f, 1.0f, {1.0f, 1.0f, 1.0f, 1.0f});
    }
    atl.DrawSprite("2x_fxend_goldpad", ox + 428.0f, 113.0f, 16.0f, 12.0f);
    {
        char gBuf[16], pctBuf[16];
        std::snprintf(gBuf, sizeof(gBuf), "%d", totalGold);
        std::snprintf(pctBuf, sizeof(pctBuf), "%d%%", starPctInt);
        DrawTextLeftInBox(font, ox + 445.0f, 108.0f, 20.0f, 20.0f, gBuf, 0.235f, {1.0f, 0.92f, 0.32f, 1.0f}, 1.0f, 1.0f, 1.5f);
        DrawTextCenteredInBox(font, ox + 426.0f, 128.0f, 40.0f, 19.0f, pctBuf, 0.235f, {1.0f, 0.97f, 0.78f, 1.0f}, 2.0f, 1.5f);
    }

    // 5. Middle & Bottom 2x3 Original-Icon Arcade Cards (idx = 1..6)
    char sub1[40], sub2[40], sub3[40];
    std::snprintf(sub1, sizeof(sub1), Loc::L("%d MUSH  [C]", "%d 蘑菇  [C]"), m_save.totalMushrooms);
    std::snprintf(sub2, sizeof(sub2), Loc::L("%d / 32 FOUND", "已收集 %d / 32"), totalSecrets);
    std::snprintf(sub3, sizeof(sub3), Loc::L("%d / 18 DONE", "已完成 %d / 18"), totalMissions);

    struct MenuCardSpec {
        const char* icon;
        const char* title;
        const char* sub;
        float iconW, iconH;
        Color4 topIdle, botIdle, brdIdle;
        Color4 topSel, botSel;
        float barPct;
        Color4 barTop, barBot;
    };
    MenuCardSpec specs[6] = {
        { "2x_menu_button_shop",         Loc::L("HERO SHOP", "角色商店"),       sub1,               38.0f, 34.0f,
          {0.11f, 0.24f, 0.20f, 0.92f}, {0.06f, 0.13f, 0.12f, 0.95f}, {0.34f, 0.78f, 0.56f, 0.80f},
          {0.18f, 0.46f, 0.34f, 0.98f}, {0.09f, 0.26f, 0.20f, 0.98f},
          -1.0f, {0,0,0,0}, {0,0,0,0} },
        { "2x_menu_button_items",        Loc::L("SECRETS", "彩蛋陈列"),         sub2,               38.0f, 34.0f,
          {0.20f, 0.15f, 0.30f, 0.92f}, {0.10f, 0.08f, 0.18f, 0.95f}, {0.68f, 0.54f, 0.90f, 0.80f},
          {0.34f, 0.24f, 0.54f, 0.98f}, {0.18f, 0.13f, 0.32f, 0.98f},
          (float)totalSecrets / 32.0f, {1.0f, 0.88f, 0.30f, 1.0f}, {0.82f, 0.56f, 0.10f, 1.0f} },
        { "2x_menu_button_achievements", Loc::L("MISSIONS", "任务成就"),        sub3,               38.0f, 34.0f,
          {0.10f, 0.19f, 0.32f, 0.92f}, {0.06f, 0.11f, 0.20f, 0.95f}, {0.38f, 0.68f, 0.94f, 0.80f},
          {0.18f, 0.38f, 0.62f, 0.98f}, {0.10f, 0.22f, 0.40f, 0.98f},
          (float)totalMissions / 18.0f, {0.42f, 1.0f, 0.54f, 1.0f}, {0.16f, 0.72f, 0.34f, 1.0f} },
        { "2x_menu_button_1_box",        Loc::L("LEVEL EDITOR", "关卡编辑器"),  Loc::L("[E] BUILD & PLAY", "[E] 创作与试玩"), 38.0f, 35.0f,
          {0.28f, 0.18f, 0.08f, 0.92f}, {0.16f, 0.10f, 0.05f, 0.95f}, {0.90f, 0.60f, 0.24f, 0.82f},
          {0.54f, 0.34f, 0.12f, 0.98f}, {0.32f, 0.19f, 0.07f, 0.98f},
          -1.0f, {0,0,0,0}, {0,0,0,0} },
        { "2x_menu_button_secretgame",   Loc::L("POSSIBLE", "不可能游戏"),      Loc::L("[H] MINI-GAME", "[H] 隐藏挑战"),    38.0f, 34.0f,
          {0.08f, 0.22f, 0.28f, 0.92f}, {0.05f, 0.13f, 0.18f, 0.95f}, {0.28f, 0.82f, 0.88f, 0.80f},
          {0.14f, 0.42f, 0.52f, 0.98f}, {0.07f, 0.24f, 0.32f, 0.98f},
          -1.0f, {0,0,0,0}, {0,0,0,0} },
        { "2x_options_button_x",         Loc::L("SWITCH MODE", "返回入口"),     Loc::L("[ESC] LAUNCHER", "[ESC] 切换版本"),   32.0f, 32.0f,
          {0.26f, 0.10f, 0.12f, 0.92f}, {0.14f, 0.05f, 0.07f, 0.95f}, {0.78f, 0.34f, 0.38f, 0.80f},
          {0.52f, 0.16f, 0.19f, 0.98f}, {0.30f, 0.09f, 0.11f, 0.98f},
          -1.0f, {0,0,0,0}, {0,0,0,0} }
    };

    for (int i = 1; i <= 6; ++i) {
        const auto& sp = specs[i - 1];
        float bx = 0.0f, by = 0.0f, bw = 0.0f, bh = 0.0f;
        GetMainMenuCardRect(i, ox, bx, by, bw, bh);
        bool sel = (m_menuCursor == i);
        float lift = sel ? 1.5f : 0.0f;
        DrawArcadeButton(bx, by, bw, bh,
                         sel ? sp.topSel : sp.topIdle,
                         sel ? sp.botSel : sp.botIdle,
                         sp.brdIdle, sel, pulse);

        atl.DrawSprite(sp.icon, bx + 25.0f - sp.iconW * 0.5f,
                       by - lift + bh * 0.5f - sp.iconH * 0.5f, sp.iconW, sp.iconH);

        float tx = bx + 48.0f;
        float tY = (sp.barPct >= 0.0f) ? (by - lift + 4.5f) : (by - lift + 7.5f);
        float sY = (sp.barPct >= 0.0f) ? (by - lift + 20.0f) : (by - lift + 26.0f);
        DrawTextLeftInBox(font, tx, tY, 96.0f, 16.0f, sp.title, 0.285f,
                          sel ? Color4{1.0f, 0.96f, 0.46f, 1.0f} : Color4{0.94f, 0.97f, 1.0f, 1.0f}, 0.0f, 2.0f, 1.0f);
        DrawTextLeftInBox(font, tx, sY, 96.0f, 14.0f, sp.sub, 0.225f,
                          {0.80f, 0.90f, 0.98f, 0.95f}, 0.0f, 2.0f, 1.0f);
        if (sp.barPct >= 0.0f) {
            DrawProgressBar(tx, by - lift + 36.5f, 88.0f, 6.0f, sp.barPct, sp.barTop, sp.barBot);
        }
    }

    // 6. Sleek bottom hint bar
    DrawBottomBar(baseW, 296.0f, 24.0f);
    {
        const char* hint = Loc::L("ARROWS/PAD: NAV  -  ESC: LAUNCHER  -  J: MUSIC  -  E: EDITOR  -  F5: TUNE  -  F8: UI/FONT  -  F9: ZH/EN",
                                  "方向键/手柄: 导航  -  ESC: 切换版本  -  J: 音乐室  -  E: 编辑器  -  F5: 调试  -  F8: 皮肤/字体  -  F9: 中/英");
        DrawTextCenteredInBox(font, ox, 296.0f, 480.0f, 24.0f, hint, 0.225f, {0.84f, 0.92f, 1.0f, 1.0f}, 12.0f, 2.0f);
    }
}

void GameApp::DrawWorldSelect() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_uiAnimTimer * 5.2f);
    WinPlatform::SetOrthoProjection(baseW, baseH);
    if (m_mapBgTex.id) {
        WinPlatform::DrawTexturedQuad(m_mapBgTex.id, 0.0f, 0.0f, baseW, baseH,
                                      0.0f, 0.0f, 1.0f, 1.0f, {0.92f, 0.94f, 0.98f, 1.0f});
    }
    WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 140.0f,
                                  {0.04f, 0.07f, 0.14f, 0.36f}, {0.04f, 0.07f, 0.14f, 0.26f});
    WinPlatform::DrawGradientQuad(0.0f, 140.0f, baseW, baseH - 140.0f,
                                  {0.04f, 0.07f, 0.14f, 0.26f}, {0.02f, 0.05f, 0.11f, 0.50f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();

    DrawTopBar(baseW, 30.0f);
    DrawArcadeButton(ox + 8.0f, 5.0f, 56.0f, 20.0f,
                     {0.24f, 0.34f, 0.52f, 0.96f}, {0.14f, 0.20f, 0.34f, 0.96f},
                     {0.46f, 0.64f, 0.88f, 0.86f}, false);
    DrawTextCenteredInBox(font, ox + 8.0f, 5.0f, 56.0f, 20.0f, Loc::L("< MENU", "< 菜单"), 0.27f, {1, 1, 1, 1}, 6.0f, 2.0f);
    DrawTextLeftInBox(font, ox + 68.0f, 0.0f, 134.0f, 30.0f, Loc::L("SELECT WORLD", "选择世界"), 0.31f, {1.0f, 0.92f, 0.35f, 1.0f}, 4.0f, 4.0f, 3.0f);

    DrawArcadeButton(ox + 206.0f, 5.0f, 70.0f, 20.0f,
                     {0.20f, 0.52f, 0.32f, 0.96f}, {0.10f, 0.32f, 0.20f, 0.96f},
                     {0.42f, 0.90f, 0.56f, 0.90f}, false);
    DrawTextCenteredInBox(font, ox + 206.0f, 5.0f, 70.0f, 20.0f, Loc::L("SHOP [C]", "商店 [C]"), 0.27f, {1.0f, 0.96f, 0.52f, 1.0f}, 6.0f, 2.0f);

    DrawArcadePanel(ox + 282.0f, 5.0f, 190.0f, 20.0f,
                    {0.05f, 0.09f, 0.16f, 0.92f}, {0.03f, 0.06f, 0.11f, 0.95f},
                    {0.34f, 0.50f, 0.72f, 0.75f}, 1.5f);
    atl.DrawSpriteCentered("2x_fxend_star", ox + 295.0f, 15.0f, 0.11f, 0.11f);
    char starHud[64];
    std::snprintf(starHud, sizeof(starHud), Loc::L("%d/%d   SEC %d/32", "%d/%d   彩蛋 %d/32"),
                  m_save.GetTotalStars(), m_maxEarnableStars, m_save.GetSecretsCount());
    DrawTextLeftInBox(font, ox + 303.0f, 5.0f, 166.0f, 20.0f, starHud, 0.255f, {1.0f, 0.90f, 0.30f, 1.0f}, 2.0f, 4.0f, 2.0f);

    // Section headers with subtle fading horizontal accent rules
    DrawSectionBanner(font, ox + 14.0f, 34.0f, 246.0f, 16.0f, ox + 466.0f,
                      Loc::L("MAIN WORLDS, EXTRA & HYBRID", "主线世界、隐藏包与混合世界"), 0.27f,
                      {0.86f, 0.94f, 1.0f, 1.0f}, {0.45f, 0.80f, 1.0f, 0.65f}, false);
    DrawSectionBanner(font, ox + 14.0f, 157.0f, 326.0f, 16.0f, ox + 466.0f,
                      Loc::L("BONUS WORLDS 1 - 6  (54 LEVELS: 151 - 209)", "奖励世界 1 - 6  (共 54 关: 151 - 209)"), 0.27f,
                      {1.0f, 0.88f, 0.42f, 1.0f}, {1.0f, 0.84f, 0.32f, 0.65f}, true);

    for (int i = 0; i < (int)m_packs.size(); ++i) {
        const WorldPack& p = m_packs[i];
        float x, y, w, h;
        if (i < 6) {
            w = 72.0f; h = 92.0f;
            float gap = 6.0f;
            float totalW = 6 * w + 5 * gap;
            x = ox + (480.0f - totalW) * 0.5f + i * (w + gap);
            y = 54.0f;
        } else {
            int b = i - 6;
            w = 72.0f; h = 96.0f;
            float gap = 6.0f;
            float totalW = 6 * w + 5 * gap;
            x = ox + (480.0f - totalW) * 0.5f + b * (w + gap);
            y = 178.0f;
        }

        int pStars = m_save.GetStarsForLevels(p.casualLevels) + m_save.GetStarsForLevels(p.hardcoreLevels);
        int pGold  = m_save.GetGoldForLevels(p.casualLevels) + m_save.GetGoldForLevels(p.hardcoreLevels);
        int pMax = 0;
        for (int lv : p.casualLevels) {
            auto it = m_levelMetaCache.find(lv);
            if (it != m_levelMetaCache.end() && it->second.hasExitDoor) pMax += 3;
        }
        for (int lv : p.hardcoreLevels) {
            auto it = m_levelMetaCache.find(lv);
            if (it != m_levelMetaCache.end() && it->second.hasExitDoor) pMax += 3;
        }

        bool sel = (i == m_selectedPack);
        float lift = sel ? 2.5f : 0.0f;
        Color4 border = sel ? Color4{1.0f, 0.88f + 0.10f * pulse, 0.22f, 1.0f} : Color4{0.38f, 0.50f, 0.66f, 0.88f};
        Color4 bgT = sel ? Color4{0.20f, 0.34f, 0.54f, 0.96f} : Color4{0.10f, 0.15f, 0.24f, 0.90f};
        Color4 bgB = sel ? Color4{0.10f, 0.18f, 0.32f, 0.96f} : Color4{0.05f, 0.08f, 0.14f, 0.92f};
        DrawArcadePanel(x, y - lift, w, h, bgT, bgB, border, sel ? 4.0f : 2.5f, sel);

        if (p.id == "extra") {
            atl.DrawSprite(p.iconSprite, x + 8.0f, y - lift + 6.0f, w - 16.0f, h - 36.0f);
            DrawTextCenteredInBox(font, x, y - lift + h - 29.0f, w, 14.0f, Loc::L("EXTRA", "隐藏包"), 0.26f, sel ? Color4{1, 0.95f, 0.4f, 1} : Color4{1, 1, 1, 1}, 4.0f, 1.0f);
            DrawTextCenteredInBox(font, x, y - lift + h - 14.5f, w, 12.0f, Loc::L("11 SECRET", "11 个隐藏"), 0.21f, {0.82f, 0.90f, 1.0f, 1.0f}, 4.0f, 1.0f);
        } else if (p.id == "hybrid") {
            const float cx = x + w * 0.5f;
            const float artCy = y - lift + 34.0f;
            WinPlatform::DrawGradientQuad(x + 4.0f, y - lift + 4.0f, w - 8.0f, h - 34.0f,
                                          {0.08f, 0.22f, 0.38f, 0.92f}, {0.20f, 0.10f, 0.34f, 0.92f});
            // Glowing portal centerpiece flanked by W1 mushroom, W2 balloon, and bright UFO vehicle
            atl.DrawSpriteCentered("2x_w3_teleport_01", cx, artCy - 1.0f, 0.62f, 0.62f, 0.0f, {0.58f, 0.96f, 1.0f, 0.92f});
            atl.DrawSpriteCentered("2x_mushroom", cx - 17.0f, artCy + 11.0f, 0.36f, 0.36f);
            atl.DrawSpriteCentered("2x_w2_baloon_30x50_stay_01", cx + 18.0f, artCy - 6.0f, 0.34f, 0.34f);
            atl.DrawSpriteCentered("2x_w2_ufo_70x60_open", cx + 1.0f, artCy + 6.0f, 0.36f, 0.36f);
            DrawTextCenteredInBox(font, x, y - lift + h - 29.0f, w, 14.0f, Loc::L("HYBRID", "混合世界"), 0.26f, sel ? Color4{1, 0.95f, 0.4f, 1} : Color4{0.62f, 0.96f, 1.0f, 1.0f}, 4.0f, 1.0f);
            DrawTextCenteredInBox(font, x, y - lift + h - 14.5f, w, 12.0f, Loc::L("9 LEVELS", "9 混合关"), 0.21f, {0.82f, 0.90f, 1.0f, 1.0f}, 4.0f, 1.0f);
        } else {
            atl.DrawSprite(p.iconSprite, x + 2.0f, y - lift + 2.0f, w - 4.0f, h - 4.0f);
        }

        // Per-world completion badge pill at top-right corner
        char badge[24];
        std::snprintf(badge, sizeof(badge), "%d/%d*", pStars, pMax);
        bool allGold = (pMax > 0 && pGold * 3 >= pMax);
        bool all3Star = (pMax > 0 && pStars >= pMax);
        float bs = 0.20f;
        float bw = std::min(w - 6.0f, font.GetStringWidth(badge, bs) + 8.0f);
        float bx = x + w - bw - 3.0f;
        float by = y - lift + 3.0f;
        Color4 pbBg = allGold ? Color4{0.82f, 0.58f, 0.06f, 0.94f}
                    : (all3Star ? Color4{0.12f, 0.58f, 0.24f, 0.94f} : Color4{0.05f, 0.09f, 0.16f, 0.86f});
        Color4 pbBrd = allGold ? Color4{1.0f, 0.94f, 0.36f, 0.98f}
                     : (all3Star ? Color4{0.42f, 1.0f, 0.56f, 0.96f} : Color4{0.42f, 0.56f, 0.74f, 0.82f});
        WinPlatform::DrawQuad(bx - 1.5f, by - 1.5f, bw + 3.0f, 16.0f, UiTheme::MapFrameOutline(0.84f));
        WinPlatform::DrawQuad(bx - 1.0f, by - 1.0f, bw + 2.0f, 15.0f, UiTheme::MapBorder(pbBrd, allGold));
        WinPlatform::DrawQuad(bx, by, bw, 13.0f, UiTheme::MapSurface(pbBg));
        DrawTextCenteredInBox(font, bx, by, bw, 13.0f, badge, bs,
                              allGold ? Color4{1.0f, 0.92f, 0.36f, 1.0f} : Color4{0.96f, 0.98f, 1.0f, 1.0f}, 4.0f, 1.0f);
    }

    DrawBottomBar(baseW, 288.0f, 32.0f);
    const WorldPack& sp = m_packs[m_selectedPack];
    int pStars = m_save.GetStarsForLevels(sp.casualLevels) + m_save.GetStarsForLevels(sp.hardcoreLevels);
    int pGold  = m_save.GetGoldForLevels(sp.casualLevels) + m_save.GetGoldForLevels(sp.hardcoreLevels);
    int pMax = 0;
    for (int lv : sp.casualLevels) {
        auto it = m_levelMetaCache.find(lv);
        if (it != m_levelMetaCache.end() && it->second.hasExitDoor) pMax += 3;
    }
    for (int lv : sp.hardcoreLevels) {
        auto it = m_levelMetaCache.find(lv);
        if (it != m_levelMetaCache.end() && it->second.hasExitDoor) pMax += 3;
    }
    char selBuf[160];
    if (pGold > 0) {
        std::snprintf(selBuf, sizeof(selBuf), Loc::L("%s - %s  (%d/%d*  %d GOLD)  -  HERO: %s",
                                                     "%s - %s  (%d/%d*  %d 金牌)  -  角色: %s"),
                      GetPackTitle(sp), GetPackSubtitle(sp), pStars, pMax, pGold, World::GetCharacterName(m_save.selectedCharacter));
    } else {
        std::snprintf(selBuf, sizeof(selBuf), Loc::L("%s - %s  (%d/%d STARS)  -  HERO: %s",
                                                     "%s - %s  (%d/%d 星)  -  角色: %s"),
                      GetPackTitle(sp), GetPackSubtitle(sp), pStars, pMax, World::GetCharacterName(m_save.selectedCharacter));
    }
    DrawTextLeftInBox(font, ox, 288.0f, 480.0f, 32.0f, selBuf, 0.27f, {1.0f, 0.95f, 0.46f, 1.0f}, 12.0f, 12.0f, 3.0f);
}

void GameApp::DrawLevelSelect() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_uiAnimTimer * 5.2f);
    WinPlatform::SetOrthoProjection(baseW, baseH);
    if (m_levelBgTex.id) {
        WinPlatform::DrawTexturedQuad(m_levelBgTex.id, 0.0f, 0.0f, baseW, baseH,
                                      0.0f, 0.0f, 1.0f, 1.0f, {0.94f, 0.95f, 0.98f, 1.0f});
    }
    WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 180.0f,
                                  {0.03f, 0.06f, 0.14f, 0.28f}, {0.03f, 0.06f, 0.14f, 0.22f});
    WinPlatform::DrawGradientQuad(0.0f, 180.0f, baseW, baseH - 180.0f,
                                  {0.03f, 0.06f, 0.14f, 0.22f}, {0.02f, 0.04f, 0.10f, 0.46f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();
    const WorldPack& pack = m_packs[m_selectedPack];
    const auto& lvls = ActiveLevelList();
    int count = (int)lvls.size();
    int cols = (count <= 9) ? 3 : 6;
    int rows = (count + cols - 1) / cols;

    DrawTopBar(baseW, 38.0f);
    DrawArcadeButton(ox + 10.0f, 8.0f, 60.0f, 22.0f,
                     {0.24f, 0.34f, 0.52f, 0.96f}, {0.14f, 0.20f, 0.34f, 0.96f},
                     {0.46f, 0.64f, 0.88f, 0.86f}, false);
    DrawTextCenteredInBox(font, ox + 10.0f, 8.0f, 60.0f, 22.0f, Loc::L("< BACK", "< 返回"), 0.28f, {1.0f, 1.0f, 1.0f, 1.0f}, 6.0f, 2.0f);

    std::string hdr = pack.hasHardcore
        ? (std::string(GetPackTitle(pack)) + (m_hardcoreMode ? Loc::L(" [H]", " [困难]") : Loc::L(" [C]", " [休闲]")))
        : (std::string(GetPackTitle(pack)) + " - " + GetPackSubtitle(pack));
    DrawTextLeftInBox(font, ox + 74.0f, 0.0f, pack.hasHardcore ? 136.0f : 306.0f, 38.0f, hdr, 0.30f,
                      {1.0f, 0.92f, 0.35f, 1.0f}, 4.0f, 4.0f, 4.0f);

    const bool allowRush = (pack.id != "extra");
    if (allowRush) {
        const float rushBtnX = ox + (pack.hasHardcore ? 214.0f : 386.0f);
        const float rushBtnW = pack.hasHardcore ? 80.0f : 86.0f;
        DrawArcadeButton(rushBtnX, 8.0f, rushBtnW, 22.0f,
                         {0.84f, 0.44f, 0.10f, 0.98f}, {0.56f, 0.24f, 0.06f, 0.98f},
                         {1.0f, 0.82f, 0.26f, 0.96f}, false);
        const char* rushLbl = Loc::L("RUSH [G]", "连战 [G]");
        DrawTextCenteredInBox(font, rushBtnX, 8.0f, rushBtnW, 22.0f, rushLbl, 0.28f, {1.0f, 0.97f, 0.56f, 1.0f}, 6.0f, 2.0f);
    }

    if (pack.hasHardcore) {
        DrawArcadeButton(ox + 300.0f, 8.0f, 80.0f, 22.0f,
                         !m_hardcoreMode ? Color4{0.20f, 0.68f, 0.32f, 0.98f} : Color4{0.18f, 0.23f, 0.32f, 0.92f},
                         !m_hardcoreMode ? Color4{0.10f, 0.42f, 0.18f, 0.98f} : Color4{0.10f, 0.13f, 0.20f, 0.92f},
                         !m_hardcoreMode ? Color4{0.48f, 1.0f, 0.56f, 0.96f} : Color4{0.34f, 0.44f, 0.58f, 0.80f},
                         false);
        DrawTextCenteredInBox(font, ox + 300.0f, 8.0f, 80.0f, 22.0f, Loc::L("CASUAL", "休闲"), 0.28f, {1, 1, 1, 1}, 6.0f, 2.0f);
        DrawArcadeButton(ox + 386.0f, 8.0f, 86.0f, 22.0f,
                         m_hardcoreMode ? Color4{0.84f, 0.24f, 0.22f, 0.98f} : Color4{0.18f, 0.23f, 0.32f, 0.92f},
                         m_hardcoreMode ? Color4{0.52f, 0.11f, 0.11f, 0.98f} : Color4{0.10f, 0.13f, 0.20f, 0.92f},
                         m_hardcoreMode ? Color4{1.0f, 0.48f, 0.42f, 0.96f} : Color4{0.34f, 0.44f, 0.58f, 0.80f},
                         false);
        DrawTextCenteredInBox(font, ox + 386.0f, 8.0f, 86.0f, 22.0f, Loc::L("HARDCORE", "困难"), 0.275f, {1, 1, 1, 1}, 6.0f, 2.0f);
    }

    const bool isHybridGrid = (pack.id == "hybrid");
    float btnW = isHybridGrid ? 78.0f : ((cols == 3) ? 74.0f : 62.0f);
    float btnH = isHybridGrid ? 52.0f : 56.0f;
    float gapX = isHybridGrid ? 40.0f : ((cols == 3) ? 26.0f : 12.0f);
    float gapY = isHybridGrid ? 25.0f : 16.0f;
    float totalW = cols * btnW + (cols - 1) * gapX;
    float totalH = rows * btnH + (rows - 1) * gapY + (isHybridGrid ? 16.0f : 0.0f);
    float startX = ox + (480.0f - totalW) * 0.5f;
    float startY = isHybridGrid
        ? (44.0f + std::max(0.0f, (244.0f - totalH) * 0.5f))
        : (58.0f + std::max(0.0f, (226.0f - totalH) * 0.5f));

    for (int i = 0; i < count; ++i) {
        int r = i / cols;
        int c = i % cols;
        float bx = startX + c * (btnW + gapX);
        float by = startY + r * (btnH + gapY);
        bool sel = (i == m_selectedSlot);
        float lift = sel ? 1.5f : 0.0f;
        const LevelRecord* rec = m_save.GetRecord(lvls[i]);
        bool done = (rec && rec->completed);
        int stars = done ? rec->stars : 0;
        bool isGold = (stars >= 4);

        const char* tileSpr = isGold ? "2x_map_button_level_gold"
                                     : (done ? "2x_map_button_level_std" : "2x_map_button_level_open");
        float tScale = isHybridGrid ? (sel ? 0.395f : 0.375f) : (sel ? 0.425f : 0.405f);
        float tcx = bx + btnW * 0.5f;
        float tcy = by - lift + btnH * 0.49f;

        // Clean silhouette-matched drop shadow behind rounded hand-drawn tile
        atl.DrawSpriteCentered(tileSpr, tcx + 2.0f, tcy + 2.8f, tScale, tScale, 0.0f, {0.0f, 0.0f, 0.0f, 0.36f});
        if (sel) {
            Color4 glow = UiTheme::MapBorder({1.0f, 0.88f + 0.10f * pulse, 0.24f, 0.96f}, true);
            WinPlatform::DrawQuad(bx + 2.0f, by - lift + 1.0f, btnW - 4.0f, btnH - 2.0f, {glow.r, glow.g, glow.b, 0.14f + 0.08f * pulse});
            // Crisp corner selection brackets
            const float bl = 10.0f, bt = 2.2f;
            float fx0 = bx - 1.0f, fy0 = by - lift - 1.0f, fx1 = bx + btnW + 1.0f, fy1 = by - lift + btnH + 1.0f;
            WinPlatform::DrawQuad(fx0, fy0, bl, bt, glow); WinPlatform::DrawQuad(fx0, fy0, bt, bl, glow);
            WinPlatform::DrawQuad(fx1 - bl, fy0, bl, bt, glow); WinPlatform::DrawQuad(fx1 - bt, fy0, bt, bl, glow);
            WinPlatform::DrawQuad(fx0, fy1 - bt, bl, bt, glow); WinPlatform::DrawQuad(fx0, fy1 - bl, bt, bl, glow);
            WinPlatform::DrawQuad(fx1 - bl, fy1 - bt, bl, bt, glow); WinPlatform::DrawQuad(fx1 - bt, fy1 - bl, bt, bl, glow);
        }
        atl.DrawSpriteCentered(tileSpr, tcx, tcy, tScale, tScale);

        char numBuf[16];
        std::snprintf(numBuf, sizeof(numBuf), "%d", i + 1);
        float numW = font.GetStringWidth(numBuf, 0.42f);
        float numX = tcx - numW * 0.5f;
        float numY = by - lift + (isHybridGrid ? 5.0f : 6.0f);
        font.Render(numX + 1.2f, numY + 1.2f, numBuf, 0.42f, {0.10f, 0.06f, 0.02f, 0.88f});
        font.Render(numX, numY, numBuf, 0.42f,
                    isGold ? Color4{1.0f, 0.99f, 0.88f, 1.0f} : Color4{1.0f, 1.0f, 1.0f, 1.0f});

        if (!isGold) {
            for (int s = 0; s < 3; ++s) {
                float sx = tcx + (s - 1) * 12.2f;
                float sy = by - lift + btnH - (isHybridGrid ? 13.5f : 14.5f);
                if (s < stars) {
                    atl.DrawSpriteCentered("2x_fxend_star", sx, sy, 0.125f, 0.125f, 0.0f, {1.0f, 1.0f, 1.0f, 1.0f});
                } else if (!done) {
                    atl.DrawSpriteCentered("2x_fxend_star", sx, sy, 0.115f, 0.115f, 0.0f, {0.25f, 0.28f, 0.36f, 0.55f});
                }
            }
        }

        auto metaIt = m_levelMetaCache.find(lvls[i]);
        if (metaIt != m_levelMetaCache.end() && metaIt->second.totalMushrooms > 0) {
            bool gotAllMush = (rec && rec->completed && rec->bestMushrooms >= metaIt->second.totalMushrooms);
            Color4 mTint = gotAllMush ? Color4{1.0f, 1.0f, 1.0f, 1.0f} : Color4{0.20f, 0.24f, 0.32f, 0.48f};
            atl.DrawSpriteCentered("2x_map_button_mushroom", bx + 9.0f, by - lift + 10.0f, 0.25f, 0.25f, 0.0f, mTint);
        }
        int secIdx = GetSecretIndexForLevel(lvls[i]);
        if (secIdx >= 0) {
            bool found = m_save.HasSecret(secIdx);
            Color4 secBg = found ? Color4{0.96f, 0.78f, 0.16f, 0.98f} : Color4{0.16f, 0.58f, 0.76f, 0.94f};
            const char* pip = found ? "S" : "?";
            WinPlatform::DrawRotatedQuad(bx + btnW - 8.0f, by - lift + 8.0f, 10.8f, 10.8f, 45.0f, {0.02f, 0.04f, 0.08f, 0.85f});
            WinPlatform::DrawRotatedQuad(bx + btnW - 8.0f, by - lift + 8.0f, 9.2f, 9.2f, 45.0f, secBg);
            float pipSc = FitFontScale(font, pip, 0.205f, 9.0f, 9.0f);
            float pipW = font.GetStringWidth(pip, pipSc);
            float pipH = font.GetLineHeight(pipSc);
            font.Render(bx + btnW - 8.0f - pipW * 0.5f, by - lift + 8.0f - pipH * 0.5f, pip, pipSc,
                        found ? Color4{0.12f, 0.08f, 0.02f, 1.0f} : Color4{1.0f, 0.98f, 0.65f, 1.0f});
        }
        if (m_cachedGhostLevels.count(lvls[i]) > 0) {
            WinPlatform::DrawQuad(bx + 2.0f, by - lift + 18.0f, 11.5f, 11.5f, UiTheme::MapFrameOutline(0.85f));
            WinPlatform::DrawQuad(bx + 3.0f, by - lift + 19.0f, 9.5f, 9.5f, UiTheme::MapSurface({0.12f, 0.48f, 0.64f, 0.94f}));
            DrawTextCenteredInBox(font, bx + 3.0f, by - lift + 19.0f, 9.5f, 9.5f, "G", 0.205f, {0.52f, 0.98f, 1.0f, 1.0f}, 1.0f, 1.0f);
        }
        if (isHybridGrid) {
            const char* hTitle = Loc::IsZh() ? ClassicHybridBuilder::GetLevelTitleZh(lvls[i])
                                             : ClassicHybridBuilder::GetLevelTitleEn(lvls[i]);
            DrawTextCenteredInBox(font, bx - 16.0f, by - lift + btnH + 2.0f, btnW + 32.0f, 14.0f,
                                  hTitle, 0.225f,
                                  sel ? Color4{1.0f, 0.94f, 0.44f, 1.0f} : Color4{0.84f, 0.94f, 1.0f, 0.96f},
                                  2.0f, 1.0f);
        }
    }

    DrawBottomBar(baseW, 294.0f, 26.0f);
    if (m_selectedSlot >= 0 && m_selectedSlot < count) {
        int lid = lvls[m_selectedSlot];
        const LevelRecord* rec = m_save.GetRecord(lid);
        int secIdx = GetSecretIndexForLevel(lid);
        const char* secTag = (secIdx < 0) ? "" : (m_save.HasSecret(secIdx) ? Loc::L("  [SEC:OK]", "  [彩蛋:已得]") : Loc::L("  [SEC:?]", "  [彩蛋:?]"));
        char mushTag[28]{};
        auto metaIt = m_levelMetaCache.find(lid);
        if (metaIt != m_levelMetaCache.end() && metaIt->second.totalMushrooms > 0) {
            int gotM = (rec && rec->completed) ? std::min(rec->bestMushrooms, metaIt->second.totalMushrooms) : 0;
            std::snprintf(mushTag, sizeof(mushTag), Loc::L("  [MUSH:%d/%d]", "  [菇:%d/%d]"), gotM, metaIt->second.totalMushrooms);
        }
        float rushPb = allowRush ? m_save.GetRushBestTime(ActiveRushKey()) : 0.0f;
        char rushTag[32]{};
        if (rushPb > 0.01f) std::snprintf(rushTag, sizeof(rushTag), Loc::L("  RUSH PB:%.1fs", "  连战:%.1fs"), rushPb);
        const char* rushHint = allowRush ? Loc::L("  -  [G] RUSH", "  -  [G] 连战") : Loc::L("  -  ENTER:PLAY", "  -  回车:开始");
        char nameBuf[64]{};
        if (ClassicHybridBuilder::IsHybridLevel(lid)) {
            std::snprintf(nameBuf, sizeof(nameBuf), " [%s]",
                          Loc::IsZh() ? ClassicHybridBuilder::GetLevelTitleZh(lid)
                                      : ClassicHybridBuilder::GetLevelTitleEn(lid));
        }
        char bar[220];
        Color4 barCol{ 0.92f, 0.95f, 1.0f, 1.0f };
        if (rec && rec->completed) {
            if (rec->stars >= 4) {
                std::snprintf(bar, sizeof(bar), Loc::L("LVL %d%s  BEST:%.2fs  [GOLD]%s%s%s%s",
                                                       "关 %d%s  最佳:%.2fs  [金牌]%s%s%s%s"),
                              lid, nameBuf, rec->bestTime, mushTag, secTag, rushTag, rushHint);
                barCol = { 1.0f, 0.92f, 0.42f, 1.0f };
            } else {
                std::snprintf(bar, sizeof(bar), Loc::L("LVL %d%s  BEST:%.2fs  %d/3*%s%s%s%s",
                                                       "关 %d%s  最佳:%.2fs  %d/3*%s%s%s%s"),
                              lid, nameBuf, rec->bestTime, rec->stars, mushTag, secTag, rushTag, rushHint);
            }
        } else {
            std::snprintf(bar, sizeof(bar), Loc::L("LVL %d%s  UNBEATEN%s%s%s%s",
                                                   "关 %d%s  未通关%s%s%s%s"),
                          lid, nameBuf, mushTag, secTag, rushTag, allowRush ? Loc::L("  -  ENTER:PLAY  [G] RUSH", "  -  回车:开始  [G] 连战")
                                                                             : Loc::L("  -  ENTER:PLAY", "  -  回车:开始"));
        }
        DrawTextLeftInBox(font, ox, 294.0f, 480.0f, 26.0f, bar, 0.26f, barCol, 12.0f, 12.0f, 2.5f);
    }
}

void GameApp::DrawCharacterShop() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_uiAnimTimer * 5.2f);
    WinPlatform::SetOrthoProjection(baseW, baseH);
    const Texture& bgTex = m_shopBgTex.id ? m_shopBgTex : m_mapBgTex;
    if (bgTex.id) {
        WinPlatform::DrawTexturedQuad(bgTex.id, 0.0f, 0.0f, baseW, baseH,
                                      0.0f, 0.0f, 1.0f, 1.0f, {0.92f, 0.96f, 0.92f, 1.0f});
    }
    WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 140.0f,
                                  {0.03f, 0.08f, 0.05f, 0.42f}, {0.03f, 0.08f, 0.05f, 0.34f});
    WinPlatform::DrawGradientQuad(0.0f, 140.0f, baseW, baseH - 140.0f,
                                  {0.03f, 0.08f, 0.05f, 0.34f}, {0.02f, 0.05f, 0.08f, 0.56f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();

    DrawTopBar(baseW, 32.0f);
    DrawArcadeButton(ox + 10.0f, 6.0f, 66.0f, 20.0f,
                     {0.24f, 0.34f, 0.52f, 0.96f}, {0.14f, 0.20f, 0.34f, 0.96f},
                     {0.46f, 0.64f, 0.88f, 0.86f}, false);
    DrawTextCenteredInBox(font, ox + 10.0f, 6.0f, 66.0f, 20.0f, Loc::L("< BACK", "< 返回"), 0.28f, {1, 1, 1, 1}, 6.0f, 2.0f);
    DrawTextLeftInBox(font, ox + 82.0f, 0.0f, 294.0f, 32.0f, Loc::L("CHARACTERS & POWER-UP SHOP", "角色与道具商店"), 0.31f, {1.0f, 0.92f, 0.35f, 1.0f}, 4.0f, 4.0f, 3.0f);

    // Golden recessed Mushroom Bank pill
    DrawArcadePanel(ox + 382.0f, 5.0f, 86.0f, 22.0f,
                    {0.24f, 0.17f, 0.04f, 0.95f}, {0.13f, 0.09f, 0.02f, 0.96f},
                    {0.96f, 0.78f, 0.22f, 0.92f}, 1.5f);
    atl.DrawSpriteCentered("2x_gui_mushroom", ox + 397.0f, 16.0f, 0.33f, 0.33f);
    char mushBuf[32];
    std::snprintf(mushBuf, sizeof(mushBuf), "%d", m_save.totalMushrooms);
    DrawTextLeftInBox(font, ox + 409.0f, 5.0f, 56.0f, 22.0f, mushBuf, 0.32f, {1.0f, 0.94f, 0.42f, 1.0f}, 2.0f, 4.0f, 2.0f);

    DrawSectionBanner(font, ox + 12.0f, 33.0f, 268.0f, 15.0f, ox + 466.0f,
                      Loc::L("HEROES (8 PLAYABLE CHARACTERS)", "可选角色 (共 8 名)"), 0.265f,
                      {0.82f, 0.96f, 1.0f, 1.0f}, {0.42f, 0.94f, 0.64f, 0.65f}, false);

    for (int i = 0; i < 8; ++i) {
        float x = ox + 10.0f + i * 58.0f;
        float y = 50.0f;
        bool sel = (m_shopCursor == i);
        bool owned = m_save.IsCharUnlocked(i);
        bool equipped = (m_save.selectedCharacter == i);
        float lift = sel ? 1.5f : 0.0f;
        Color4 brd = equipped ? Color4{0.34f, 0.96f, 0.50f, 0.96f} : Color4{0.38f, 0.48f, 0.62f, 0.85f};
        Color4 bgT = sel ? Color4{0.20f, 0.38f, 0.56f, 0.96f} : (equipped ? Color4{0.10f, 0.26f, 0.18f, 0.94f} : Color4{0.10f, 0.15f, 0.24f, 0.90f});
        Color4 bgB = sel ? Color4{0.10f, 0.20f, 0.34f, 0.98f} : (equipped ? Color4{0.05f, 0.15f, 0.10f, 0.95f} : Color4{0.05f, 0.08f, 0.14f, 0.92f});
        DrawArcadeButton(x, y, 54.0f, 94.0f, bgT, bgB, brd, sel, pulse);

        // Subtle inner portrait recess
        WinPlatform::DrawQuad(x + 4.0f, y - lift + 4.0f, 46.0f, 50.0f,
                              UiTheme::IsLightSkin() ? Color4{0.76f, 0.68f, 0.55f, 0.52f} : Color4{0.03f, 0.06f, 0.11f, 0.55f});
        const char* spr = owned ? kShopChars[i].openSprite : kShopChars[i].closeSprite;
        atl.DrawSprite(spr, x + 5.0f, y - lift + 5.0f, 44.0f, 48.0f);

        const char* sName = GetShopShortName(i);
        DrawTextCenteredInBox(font, x, y - lift + 55.5f, 54.0f, 16.0f, sName, 0.215f, {1.0f, 1.0f, 1.0f, 1.0f}, 4.0f, 1.5f);

        // Color-coded status pill
        Color4 pTop, pBot, pBrd, pFg;
        char stTxt[24];
        if (equipped) {
            pTop = {0.16f, 0.58f, 0.28f, 0.96f}; pBot = {0.08f, 0.36f, 0.16f, 0.96f};
            pBrd = {0.42f, 1.0f, 0.54f, 0.95f}; pFg = {0.92f, 1.0f, 0.92f, 1.0f};
            std::snprintf(stTxt, sizeof(stTxt), "%s", Loc::L("ACTIVE", "已装备"));
        } else if (owned) {
            pTop = {0.14f, 0.36f, 0.54f, 0.94f}; pBot = {0.08f, 0.22f, 0.34f, 0.94f};
            pBrd = {0.46f, 0.86f, 1.0f, 0.86f}; pFg = {0.82f, 0.96f, 1.0f, 1.0f};
            std::snprintf(stTxt, sizeof(stTxt), "%s", Loc::L("EQUIP", "装备"));
        } else {
            pTop = {0.42f, 0.28f, 0.06f, 0.94f}; pBot = {0.24f, 0.16f, 0.03f, 0.94f};
            pBrd = {0.96f, 0.76f, 0.24f, 0.88f}; pFg = {1.0f, 0.92f, 0.44f, 1.0f};
            std::snprintf(stTxt, sizeof(stTxt), Loc::L("%d M", "%d 菇"), kShopChars[i].cost);
        }
        WinPlatform::DrawQuad(x + 4.0f, y - lift + 73.0f, 46.0f, 15.0f, UiTheme::MapBorder(pBrd, equipped));
        WinPlatform::DrawGradientQuad(x + 5.0f, y - lift + 74.0f, 44.0f, 13.0f, UiTheme::MapSurface(pTop), UiTheme::MapSurface(pBot));
        DrawTextCenteredInBox(font, x + 4.0f, y - lift + 73.0f, 46.0f, 15.0f, stTxt, 0.215f, pFg, 4.0f, 1.5f);
    }

    DrawSectionBanner(font, ox + 12.0f, 153.0f, 372.0f, 15.0f, ox + 468.0f,
                      Loc::L("POWER-UPS  (USE IN-GAME: [E] SHIELD  [F] SLOW-MO)", "道具商店  (局内按键: [E] 护盾  [F] 慢放)"), 0.265f,
                      {1.0f, 0.88f, 0.42f, 1.0f}, {1.0f, 0.84f, 0.30f, 0.65f}, true);

    struct PowerCard { const char* title; const char* icon; std::string sub; std::string price; };
    char shSub[32], slSub[32];
    std::snprintf(shSub, sizeof(shSub), Loc::L("OWNED: %d  ([E])", "持有: %d  ([E])"), m_save.shieldCount);
    std::snprintf(slSub, sizeof(slSub), Loc::L("OWNED: %d  ([F])", "持有: %d  ([F])"), m_save.slowMoCount);
    PowerCard cards[3] = {
        { Loc::L("SHIELD", "护盾"),              "2x_shop_ico_shield", shSub, Loc::L("BUY +1 : 5 MUSH", "购买 +1 : 5 菇") },
        { Loc::L("SLOW MOTION", "时间慢放"),     "2x_shop_ico_time",   slSub, Loc::L("BUY +1 : 5 MUSH", "购买 +1 : 5 菇") },
        { Loc::L("SHROOM MAGNET", "蘑菇磁铁"),   "2x_shop_ico_magnet",
          m_save.magnetUnlocked ? (m_save.magnetEnabled ? Loc::L("STATUS: ON", "状态: 开") : Loc::L("STATUS: OFF", "状态: 关"))
                                : Loc::L("PULLS MUSHROOMS", "自动吸附附近蘑菇"),
          m_save.magnetUnlocked ? Loc::L("CLICK TO TOGGLE", "点击开关") : Loc::L("UNLOCK : 15 MUSH", "解锁 : 15 菇") }
    };

    for (int p = 0; p < 3; ++p) {
        float x = ox + 14.0f + p * 154.0f;
        float y = 174.0f;
        bool sel = (m_shopCursor == 8 + p);
        float lift = sel ? 1.5f : 0.0f;
        Color4 bgT = sel ? Color4{0.20f, 0.36f, 0.56f, 0.98f} : Color4{0.10f, 0.16f, 0.26f, 0.92f};
        Color4 bgB = sel ? Color4{0.10f, 0.20f, 0.34f, 0.98f} : Color4{0.05f, 0.09f, 0.16f, 0.94f};
        DrawArcadeButton(x, y, 144.0f, 84.0f, bgT, bgB, {0.38f, 0.50f, 0.66f, 0.86f}, sel, pulse);

        atl.DrawSprite(cards[p].icon, x + 6.0f, y - lift + 18.5f, 50.0f, 47.0f);
        if (p == 0 || p == 1) {
            int cnt = (p == 0) ? m_save.shieldCount : m_save.slowMoCount;
            char badge[16];
            std::snprintf(badge, sizeof(badge), "%d", cnt);
            float bx = (cnt >= 10) ? (x + 38.0f) : (x + 41.5f);
            font.Render(bx, y - lift + 21.0f, badge, 0.235f, {0.10f, 0.16f, 0.28f, 1.0f});
        }
        DrawTextLeftInBox(font, x + 58.0f, y - lift + 8.0f, 82.0f, 22.0f, cards[p].title, 0.295f, {1.0f, 0.95f, 0.45f, 1.0f}, 2.0f, 2.0f, 1.5f);
        DrawTextLeftInBox(font, x + 58.0f, y - lift + 31.0f, 82.0f, 22.0f, cards[p].sub, 0.24f, {0.82f, 0.94f, 1.0f, 1.0f}, 2.0f, 2.0f, 1.5f);
        DrawTextLeftInBox(font, x + 58.0f, y - lift + 55.0f, 82.0f, 22.0f, cards[p].price, 0.245f, {0.42f, 1.0f, 0.56f, 1.0f}, 2.0f, 2.0f, 1.5f);
    }

    // Bottom detail bar with authentic hand-drawn hero ability banner preview!
    DrawBottomBar(baseW, 272.0f, 48.0f);
    std::string detail;
    float maxDetailW = 456.0f;
    if (m_shopCursor < 8) {
        detail = std::string(World::GetCharacterName(m_shopCursor)) + " : " + World::GetCharacterAbilityDesc(m_shopCursor);
        maxDetailW = 396.0f;
        atl.DrawSprite(kHeroBannerSprites[m_shopCursor], ox + 414.0f, 282.0f, 54.0f, 27.0f);
    } else if (m_shopCursor == 8) {
        detail = Loc::L("SHIELD : SURVIVE 1 HAZARD HIT + 2.0S INVULNERABILITY  (PRESS [E] IN-GAME)",
                        "护盾 : 抵挡 1 次伤害并获得 2.0 秒无敌  (局内按 [E])");
    } else if (m_shopCursor == 9) {
        detail = Loc::L("SLOW MOTION : 0.5X TIME SCALE FOR 8 SECONDS  (PRESS [F] IN-GAME)",
                        "时间慢放 : 0.5 倍时间流速持续 8 秒  (局内按 [F])");
    } else {
        detail = Loc::L("SHROOM MAGNET : AUTOMATICALLY PULLS NEARBY MUSHROOMS TOWARD HERO",
                        "蘑菇磁铁 : 自动将附近蘑菇吸向角色");
    }
    DrawTextLeftInBox(font, ox + 12.0f, 276.0f, maxDetailW, 22.0f, detail, 0.26f, {1.0f, 0.96f, 0.46f, 1.0f}, 0.0f, 2.0f, 1.5f);
    const char* shopHint = Loc::L("ENTER/CLICK: EQUIP OR BUY  -  [U]: UNLOCK ALL  -  ESC: BACK",
                                  "回车/点击: 装备或购买  -  [U]: 解锁全部  -  ESC: 返回");
    DrawTextLeftInBox(font, ox + 12.0f, 298.0f, maxDetailW, 18.0f, shopHint, 0.23f,
                      {0.82f, 0.90f, 0.98f, 1.0f}, 0.0f, 2.0f, 1.5f);
}

void GameApp::DrawSecretsGallery() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_uiAnimTimer * 5.2f);
    WinPlatform::SetOrthoProjection(baseW, baseH);
    const Texture& bgTex = m_achBgTex.id ? m_achBgTex : m_mapBgTex;
    if (bgTex.id) {
        WinPlatform::DrawTexturedQuad(bgTex.id, 0.0f, 0.0f, baseW, baseH,
                                      0.0f, 0.0f, 1.0f, 1.0f, {0.94f, 0.94f, 0.96f, 1.0f});
    }
    WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 160.0f,
                                  {0.10f, 0.08f, 0.04f, 0.40f}, {0.06f, 0.06f, 0.10f, 0.32f});
    WinPlatform::DrawGradientQuad(0.0f, 160.0f, baseW, baseH - 160.0f,
                                  {0.06f, 0.06f, 0.10f, 0.32f}, {0.03f, 0.05f, 0.11f, 0.58f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();
    const int secFound = m_save.GetSecretsCount();

    DrawTopBar(baseW, 32.0f);
    DrawArcadeButton(ox + 10.0f, 6.0f, 66.0f, 20.0f,
                     {0.24f, 0.34f, 0.52f, 0.96f}, {0.14f, 0.20f, 0.34f, 0.96f},
                     {0.46f, 0.64f, 0.88f, 0.86f}, false);
    DrawTextCenteredInBox(font, ox + 10.0f, 6.0f, 66.0f, 20.0f, Loc::L("< BACK", "< 返回"), 0.28f, {1, 1, 1, 1}, 6.0f, 2.0f);

    char hdr[64];
    std::snprintf(hdr, sizeof(hdr), "%s", Loc::L("SECRET ITEMS GALLERY", "隐藏彩蛋陈列馆"));
    DrawTextLeftInBox(font, ox + 84.0f, 0.0f, 266.0f, 32.0f, hdr, 0.30f, {1.0f, 0.92f, 0.34f, 1.0f}, 4.0f, 4.0f, 3.0f);

    DrawArcadePanel(ox + 356.0f, 5.0f, 112.0f, 22.0f,
                    {0.24f, 0.17f, 0.04f, 0.95f}, {0.13f, 0.09f, 0.02f, 0.96f},
                    {0.96f, 0.78f, 0.22f, 0.90f}, 1.5f);
    {
        char cntBuf[32];
        std::snprintf(cntBuf, sizeof(cntBuf), Loc::L("%d / 32 FOUND", "已发现 %d / 32"), secFound);
        DrawTextCenteredInBox(font, ox + 356.0f, 5.0f, 112.0f, 22.0f, cntBuf, 0.265f, {1.0f, 0.94f, 0.44f, 1.0f}, 8.0f, 2.0f);
    }

    for (int i = 0; i < 32; ++i) {
        int r = i / 8;
        int c = i % 8;
        float x = ox + 16.0f + c * 57.0f;
        float y = 44.0f + r * 58.0f;
        bool sel = (i == m_secretCursor);
        bool found = m_save.HasSecret(i);
        float lift = sel ? 1.5f : 0.0f;

        const char* panSpr = found ? "2x_secret_pan_open" : "2x_secret_pan_close";
        atl.DrawSprite(panSpr, x + 2.0f, y - lift + 2.5f, 50.0f, 50.0f, false, 0.0f, {0.0f, 0.0f, 0.0f, 0.36f});
        if (sel) {
            Color4 glow = UiTheme::MapBorder({1.0f, 0.88f + 0.10f * pulse, 0.24f, 0.96f}, true);
            WinPlatform::DrawQuad(x - 3.0f, y - lift - 3.0f, 56.0f, 56.0f, {glow.r, glow.g, glow.b, 0.26f + 0.14f * pulse});
            WinPlatform::DrawQuad(x - 1.5f, y - lift - 1.5f, 53.0f, 53.0f, glow);
        }
        atl.DrawSprite(panSpr, x, y - lift, 50.0f, 50.0f);

        if (found) {
            atl.DrawSpriteCentered(kSecretCatalog[i].sprite, x + 25.0f, y - lift + 25.0f, 0.46f, 0.46f);
            WinPlatform::SetAdditiveBlending(true);
            atl.DrawSpriteCentered("2x_fxend_fxstar", x + 43.0f, y - lift + 7.0f, 0.12f, 0.12f,
                                   m_uiAnimTimer * 35.0f + i * 17.0f, {1.0f, 0.94f, 0.44f, 0.82f});
            WinPlatform::SetAdditiveBlending(false);
        } else {
            atl.DrawSpriteCentered(kSecretCatalog[i].sprite, x + 25.0f, y - lift + 25.0f, 0.42f, 0.42f, 0.0f,
                                   {0.08f, 0.10f, 0.14f, 0.65f});
            font.Render(x + 20.0f, y - lift + 16.0f, "?", 0.36f, {0.56f, 0.66f, 0.82f, 0.88f});
        }
    }

    DrawBottomBar(baseW, 282.0f, 38.0f);
    bool curFound = m_save.HasSecret(m_secretCursor);
    WinPlatform::DrawQuad(ox + 11.0f, 285.0f, 32.0f, 32.0f, UiTheme::MapBorder({0.34f, 0.46f, 0.62f, 0.75f}, false));
    WinPlatform::DrawQuad(ox + 12.0f, 286.0f, 30.0f, 30.0f, UiTheme::MapRecessWell({0.06f, 0.10f, 0.18f, 0.86f}));
    atl.DrawSpriteCentered(kSecretCatalog[m_secretCursor].sprite, ox + 27.0f, 301.0f, 0.34f, 0.34f, 0.0f,
                           curFound ? Color4{1, 1, 1, 1} : Color4{0.10f, 0.12f, 0.18f, 0.72f});
    char foot[128];
    std::snprintf(foot, sizeof(foot), "#%02d  %s  -  %s",
                  m_secretCursor + 1,
                  curFound ? GetSecretTitle(m_secretCursor) : Loc::L("LOCKED SECRET", "未解锁彩蛋"),
                  curFound ? Loc::L("COLLECTED!", "已收集!") : Loc::L("HIDDEN IN LEVELS ACROSS WORLDS 1-3", "隐藏在世界 1-3 关卡中"));
    DrawTextLeftInBox(font, ox + 50.0f, 285.0f, 326.0f, 17.0f, foot, 0.26f,
                      curFound ? Color4{1.0f, 0.94f, 0.40f, 1.0f} : Color4{0.84f, 0.90f, 0.98f, 1.0f}, 0.0f, 4.0f, 1.5f);
    DrawTextLeftInBox(font, ox + 50.0f, 303.0f, 326.0f, 13.0f, Loc::L("ARROWS/MOUSE: BROWSE  -  ESC: BACK", "方向键/鼠标: 浏览  -  ESC: 返回"), 0.215f, {0.68f, 0.80f, 0.94f, 0.92f}, 0.0f, 4.0f, 1.0f);
    DrawProgressBar(ox + 382.0f, 300.0f, 86.0f, 7.0f, (float)secFound / 32.0f,
                    {1.0f, 0.90f, 0.30f, 1.0f}, {0.82f, 0.56f, 0.10f, 1.0f});
    char pTxt[24];
    std::snprintf(pTxt, sizeof(pTxt), "%d / 32", secFound);
    DrawTextCenteredInBox(font, ox + 382.0f, 284.5f, 86.0f, 14.0f, pTxt, 0.22f, {1.0f, 0.94f, 0.50f, 1.0f}, 2.0f, 1.0f);
}

void GameApp::DrawMissionsList() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_uiAnimTimer * 5.2f);
    WinPlatform::SetOrthoProjection(baseW, baseH);
    const Texture& bgTex = m_achBgTex.id ? m_achBgTex : m_mapBgTex;
    if (bgTex.id) {
        WinPlatform::DrawTexturedQuad(bgTex.id, 0.0f, 0.0f, baseW, baseH,
                                      0.0f, 0.0f, 1.0f, 1.0f, {0.94f, 0.94f, 0.96f, 1.0f});
    }
    WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 160.0f,
                                  {0.10f, 0.08f, 0.04f, 0.40f}, {0.06f, 0.06f, 0.10f, 0.32f});
    WinPlatform::DrawGradientQuad(0.0f, 160.0f, baseW, baseH - 160.0f,
                                  {0.06f, 0.06f, 0.10f, 0.32f}, {0.03f, 0.05f, 0.11f, 0.58f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();

    DrawTopBar(baseW, 32.0f);
    DrawArcadeButton(ox + 10.0f, 6.0f, 66.0f, 20.0f,
                     {0.24f, 0.34f, 0.52f, 0.96f}, {0.14f, 0.20f, 0.34f, 0.96f},
                     {0.46f, 0.64f, 0.88f, 0.86f}, false);
    DrawTextCenteredInBox(font, ox + 10.0f, 6.0f, 66.0f, 20.0f, Loc::L("< BACK", "< 返回"), 0.28f, {1, 1, 1, 1}, 6.0f, 2.0f);

    char hdr[64];
    std::snprintf(hdr, sizeof(hdr), Loc::L("MISSIONS (%d/18)  PG %d/2", "任务成就 (%d/18)  第 %d/2 页"), m_save.GetCompletedMissionsCount(), m_missionPage + 1);
    DrawTextLeftInBox(font, ox + 84.0f, 0.0f, 264.0f, 32.0f, hdr, 0.30f, {1.0f, 0.92f, 0.34f, 1.0f}, 4.0f, 4.0f, 3.0f);

    DrawArcadeButton(ox + 354.0f, 6.0f, 54.0f, 20.0f,
                     (m_missionPage == 0) ? Color4{0.20f, 0.62f, 0.30f, 0.98f} : Color4{0.18f, 0.24f, 0.36f, 0.92f},
                     (m_missionPage == 0) ? Color4{0.10f, 0.38f, 0.18f, 0.98f} : Color4{0.10f, 0.14f, 0.22f, 0.92f},
                     (m_missionPage == 0) ? Color4{0.46f, 1.0f, 0.56f, 0.95f} : Color4{0.34f, 0.44f, 0.60f, 0.80f},
                     false);
    DrawTextCenteredInBox(font, ox + 354.0f, 6.0f, 54.0f, 20.0f, Loc::L("PG 1", "第 1 页"), 0.275f, {1, 1, 1, 1}, 4.0f, 2.0f);
    DrawArcadeButton(ox + 414.0f, 6.0f, 56.0f, 20.0f,
                     (m_missionPage == 1) ? Color4{0.20f, 0.62f, 0.30f, 0.98f} : Color4{0.18f, 0.24f, 0.36f, 0.92f},
                     (m_missionPage == 1) ? Color4{0.10f, 0.38f, 0.18f, 0.98f} : Color4{0.10f, 0.14f, 0.22f, 0.92f},
                     (m_missionPage == 1) ? Color4{0.46f, 1.0f, 0.56f, 0.95f} : Color4{0.34f, 0.44f, 0.60f, 0.80f},
                     false);
    DrawTextCenteredInBox(font, ox + 414.0f, 6.0f, 56.0f, 20.0f, Loc::L("PG 2", "第 2 页"), 0.275f, {1, 1, 1, 1}, 4.0f, 2.0f);

    int pageStart = (m_missionPage == 0) ? 0 : 10;
    int pageEnd   = (m_missionPage == 0) ? 10 : kMissionCount;
    for (int i = pageStart; i < pageEnd; ++i) {
        int local = i - pageStart;
        int c = local % 2;
        int r = local / 2;
        float x = ox + 12.0f + c * 230.0f;
        float y = 40.0f + r * 47.0f;
        bool sel = (i == m_missionCursor);
        bool done = m_save.HasMission(i);
        int prog = std::min(kMissions[i].target, GetMissionProgress(m_save, i));
        float pct = (kMissions[i].target > 0) ? ((float)prog / (float)kMissions[i].target) : 0.0f;

        Color4 border = sel ? Color4{1.0f, 0.88f + 0.10f * pulse, 0.22f, 1.0f}
                            : (done ? Color4{0.36f, 0.94f, 0.48f, 0.95f} : Color4{0.34f, 0.44f, 0.60f, 0.82f});
        Color4 bgT = done ? Color4{0.12f, 0.28f, 0.16f, 0.94f} : Color4{0.11f, 0.16f, 0.26f, 0.92f};
        Color4 bgB = done ? Color4{0.06f, 0.16f, 0.10f, 0.95f} : Color4{0.06f, 0.09f, 0.16f, 0.94f};
        DrawArcadePanel(x, y, 224.0f, 41.0f, bgT, bgB, border, sel ? 3.0f : 2.0f, sel);

        WinPlatform::DrawQuad(x + 4.0f, y + 4.0f, 33.0f, 33.0f,
                              UiTheme::IsLightSkin() ? Color4{0.76f, 0.68f, 0.55f, 0.54f} : Color4{0.03f, 0.06f, 0.11f, 0.56f});
        Color4 icoCol = done ? Color4{1, 1, 1, 1} : Color4{0.52f, 0.56f, 0.62f, 0.80f};
        atl.DrawSpriteCentered(kMissions[i].icon, x + 20.5f, y + 20.5f, 0.38f, 0.38f, 0.0f, icoCol);

        const char* mTitle = GetMissionTitle(i);
        const char* mDesc = GetMissionDesc(i);
        DrawTextLeftInBox(font, x + 42.0f, y + 3.0f, 176.0f, 14.0f, mTitle, 0.265f,
                          done ? Color4{0.44f, 1.0f, 0.54f, 1.0f} : Color4{1.0f, 0.96f, 0.65f, 1.0f}, 0.0f, 2.0f, 1.0f);
        DrawTextLeftInBox(font, x + 42.0f, y + 16.0f, 176.0f, 13.0f, mDesc, 0.215f,
                          {0.82f, 0.89f, 0.97f, 1.0f}, 0.0f, 2.0f, 1.0f);

        DrawProgressBar(x + 42.0f, y + 31.5f, 122.0f, 5.5f, pct,
                        done ? Color4{0.44f, 1.0f, 0.54f, 1.0f} : Color4{1.0f, 0.88f, 0.30f, 1.0f},
                        done ? Color4{0.16f, 0.72f, 0.34f, 1.0f} : Color4{0.82f, 0.56f, 0.10f, 1.0f});

        if (done) {
            atl.DrawSprite("2x_shop_ico_v", x + 167.0f, y + 26.0f, 13.0f, 12.0f);
            DrawTextLeftInBox(font, x + 182.0f, y + 26.0f, 38.0f, 13.0f, Loc::L("DONE", "达成"), 0.22f, {0.44f, 1.0f, 0.54f, 1.0f}, 0.0f, 2.0f, 1.0f);
        } else {
            char pbuf[24];
            std::snprintf(pbuf, sizeof(pbuf), "%d/%d", prog, kMissions[i].target);
            DrawTextCenteredInBox(font, x + 168.0f, y + 26.0f, 50.0f, 13.0f, pbuf, 0.22f, {0.92f, 0.95f, 1.0f, 1.0f}, 2.0f, 1.0f);
        }
    }

    DrawBottomBar(baseW, 294.0f, 26.0f);
    const char* mHint = Loc::L("TAB / WHEEL / PG 1-2: SWITCH PAGE  -  UNLOCK MILESTONE BADGES  -  ESC: BACK",
                               "TAB / 滚轮 / 页码: 翻页  -  达成目标解锁徽章  -  ESC: 返回");
    DrawTextLeftInBox(font, ox, 294.0f, 480.0f, 26.0f, mHint, 0.24f,
                      {0.84f, 0.92f, 1.0f, 1.0f}, 12.0f, 12.0f, 2.5f);
}

void GameApp::DrawPausedOverlay() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_uiAnimTimer * 5.2f);
    WinPlatform::SetOrthoProjection(baseW, baseH);
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.02f, 0.04f, 0.09f, 0.66f});

    float px = ox + 122.0f, py = 4.0f, pw = 236.0f, ph = 312.0f;
    Color4 panelBrd = m_rushActive ? Color4{1.0f, 0.68f, 0.18f, 0.96f} : Color4{0.96f, 0.84f, 0.28f, 0.96f};
    DrawArcadePanel(px, py, pw, ph,
                    {0.08f, 0.13f, 0.23f, 0.97f}, {0.04f, 0.07f, 0.13f, 0.98f},
                    panelBrd, 4.0f, true);

    // Glossy header band with hero mini-portrait & mushroom bank
    WinPlatform::DrawGradientQuad(px, py, pw, 21.0f,
                                  UiTheme::MapSurface({0.14f, 0.22f, 0.38f, 0.98f}), UiTheme::MapSurface({0.08f, 0.13f, 0.24f, 0.96f}));
    const Color4 pBrdCol = UiTheme::MapBorder(panelBrd, true);
    WinPlatform::DrawQuad(px, py + 20.5f, pw, 1.0f, {pBrdCol.r, pBrdCol.g, pBrdCol.b, 0.65f});

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();
    const bool inkPaused = m_inkSession.IsActive();
    if (inkPaused) {
        InkEditionSession::DrawMiniWandererBadge(px + 8.0f, py + 3.5f);
    } else {
        const int curChar = std::max(0, std::min(7, m_save.selectedCharacter));
        atl.DrawSprite(kShopChars[curChar].openSprite, px + 8.0f, py + 3.0f, 14.0f, 15.0f);
    }

    const bool inkBossRush = m_inkSession.IsBossRushActive();
    const char* pTitle = inkBossRush ? Loc::L("PANTHEON PAUSED", "试炼暂停")
                       : (m_rushActive ? Loc::L("RUSH PAUSED", "连战暂停") : Loc::L("PAUSED", "已暂停"));
    DrawTextCenteredInBox(font, px, py, pw, 21.0f, pTitle, 0.29f, {1.0f, 0.92f, 0.36f, 1.0f}, 48.0f, 2.0f);

    if (!inkPaused) {
        atl.DrawSpriteCentered("2x_gui_mushroom", px + pw - 36.0f, py + 10.5f, 0.24f, 0.24f);
        char pmBuf[16];
        std::snprintf(pmBuf, sizeof(pmBuf), "%d", m_save.totalMushrooms);
        DrawTextLeftInBox(font, px + pw - 27.0f, py, 24.0f, 21.0f, pmBuf, 0.235f, {1.0f, 0.92f, 0.44f, 1.0f}, 1.0f, 2.0f, 2.0f);
    }

    char skipLbl[48], sfxLbl[48], bgmLbl[48], zoomLbl[48];
    bool canSkip = !m_rushActive && !m_editorPlaytest && !m_inkEditorPlaytest && !inkPaused && m_world.HasExitDoor() && !m_world.IsMiniGame() &&
                   (m_selectedSlot + 1 < (int)ActiveLevelList().size());
    if (!canSkip) {
        std::snprintf(skipLbl, sizeof(skipLbl), "%s", Loc::L("SKIP LEVEL  (N/A)", "跳过本关  (不可用)"));
    } else {
        std::snprintf(skipLbl, sizeof(skipLbl), Loc::L("SKIP LEVEL  (3 MUSH - %d)", "跳过本关  (3 蘑菇 - %d)"), m_save.totalMushrooms);
    }
    if (m_save.sfxEnabled) std::snprintf(sfxLbl, sizeof(sfxLbl), Loc::L("SFX: %d%%", "音效: %d%%"), (int)std::round(m_save.sfxVolume * 100.0f));
    else std::snprintf(sfxLbl, sizeof(sfxLbl), "%s", Loc::L("SFX: MUTE", "音效: 静音"));
    if (m_save.musicEnabled) std::snprintf(bgmLbl, sizeof(bgmLbl), Loc::L("BGM: %d%%", "音乐: %d%%"), (int)std::round(m_save.musicVolume * 100.0f));
    else std::snprintf(bgmLbl, sizeof(bgmLbl), "%s", Loc::L("BGM: MUTE", "音乐: 静音"));
    std::snprintf(zoomLbl, sizeof(zoomLbl), Loc::L("ZOOM: %d%%", "视角缩放: %d%%"), (int)std::round(m_save.cameraZoom / 0.70f * 100.0f));

    std::string labels[16] = {
        Loc::L("RESUME  [ESC]", "继续游戏  [ESC]"),
        inkBossRush ? Loc::L("RESTART PANTHEON", "重开首领试炼")
                    : (m_rushActive ? Loc::L("RESTART FULL RUSH", "重开本轮连战") : Loc::L("RESTART LEVEL  [R]", "重新开始  [R]")),
        skipLbl,
        inkPaused ? Loc::L("INK WANDERER  (FIXED)", "水墨剑客  (固定角色)")
                  : (m_rushActive ? Loc::L("HERO LOCKED IN RUSH", "连战中锁定角色") : Loc::L("CHARACTERS & SHOP  [Q:SWAP]", "角色与商店  [Q:切换]")),
        inkBossRush ? Loc::L("ABORT PANTHEON -> HUB [M]", "放弃试炼 -> 选关 [M]")
                    : (m_rushActive ? Loc::L("ABORT RUSH -> MAP  [M]", "放弃连战 -> 选关  [M]") : ((m_editorPlaytest || m_inkEditorPlaytest) ? Loc::L("BACK TO EDITOR  [F5]", "返回编辑器  [F5]") : (inkPaused ? Loc::L("INK STAGES  [M]", "水墨选关  [M]") : Loc::L("LEVEL / WORLD MAP  [M]", "关卡 / 世界地图  [M]")))),
        sfxLbl,
        bgmLbl,
        zoomLbl,
        inkPaused ? Loc::L("PB GHOST (CLASSIC ONLY)", "幽灵回放 (经典专属)") : Loc::L("PB GHOST REPLAY", "最佳幽灵回放"),
        Loc::L("VISUAL FX & JUICE", "视觉特效与打击感"),
        Loc::L("UI SKIN & FONT  [F8]  >", "皮肤与字体  [F8]  >"),
        Loc::L("CONTROLS & KEYS  [F7]  >", "按键与手柄设置  [F7]  >"),
        Loc::L("FULLSCREEN  [F11]", "全屏显示  [F11]"),
        Loc::L("WIDESCREEN 16:9  [F10]", "16:9 宽屏  [F10]"),
        Loc::L("SHOW FPS", "显示帧率"),
        inkPaused ? Loc::L("LAUNCHER", "返回版本入口") : Loc::L("MAIN MENU", "返回主菜单")
    };

    auto drawTogglePill = [&](float ry, const char* txt, bool active) {
        float pwPill = active ? 38.0f : 44.0f;
        float pxPill = px + pw - 14.0f - pwPill;
        Color4 pt = active ? Color4{0.16f, 0.56f, 0.28f, 0.96f} : Color4{0.16f, 0.21f, 0.30f, 0.94f};
        Color4 pb = active ? Color4{0.08f, 0.34f, 0.16f, 0.96f} : Color4{0.10f, 0.13f, 0.20f, 0.94f};
        Color4 pbr = active ? Color4{0.44f, 1.0f, 0.56f, 0.92f} : Color4{0.34f, 0.42f, 0.54f, 0.80f};
        WinPlatform::DrawQuad(pxPill - 1.0f, ry + 1.0f, pwPill + 2.0f, 13.6f, UiTheme::MapBorder(pbr, active));
        WinPlatform::DrawGradientQuad(pxPill, ry + 2.0f, pwPill, 11.6f, UiTheme::MapSurface(pt), UiTheme::MapSurface(pb));
        DrawTextCenteredInBox(font, pxPill, ry + 1.0f, pwPill, 13.6f, txt, 0.21f,
                              active ? Color4{0.92f, 1.0f, 0.92f, 1.0f} : Color4{0.78f, 0.84f, 0.92f, 0.92f}, 4.0f, 1.5f);
    };

    for (int i = 0; i < 16; ++i) {
        float by = py + 22.0f + i * 17.8f;
        bool sel = (i == m_pauseCursor);
        Color4 bgT = sel ? (i == 0 ? Color4{0.20f, 0.62f, 0.32f, 0.98f} : Color4{0.22f, 0.48f, 0.78f, 0.98f})
                         : (i == 0 ? Color4{0.11f, 0.30f, 0.20f, 0.94f} : Color4{0.13f, 0.18f, 0.28f, 0.92f});
        Color4 bgB = sel ? (i == 0 ? Color4{0.10f, 0.38f, 0.18f, 0.98f} : Color4{0.12f, 0.28f, 0.52f, 0.98f})
                         : (i == 0 ? Color4{0.06f, 0.18f, 0.11f, 0.94f} : Color4{0.08f, 0.11f, 0.19f, 0.92f});
        Color4 brd = sel ? Color4{1.0f, 0.88f + 0.10f * pulse, 0.24f, 0.98f}
                         : (i == 0 ? Color4{0.34f, 0.82f, 0.48f, 0.75f} : Color4{0.26f, 0.35f, 0.50f, 0.65f});
        WinPlatform::DrawQuad(px + 9.0f, by - 0.5f, pw - 18.0f, 16.6f, UiTheme::MapBorder(brd, sel));
        WinPlatform::DrawGradientQuad(px + 10.0f, by + 0.5f, pw - 20.0f, 14.6f, UiTheme::MapSurface(bgT), UiTheme::MapSurface(bgB));
        WinPlatform::DrawQuad(px + 10.0f, by + 0.5f, pw - 20.0f, 1.0f, {1.0f, 1.0f, 1.0f, (sel ? 0.28f : 0.12f) * UiTheme::GetGlossScale()});

        float maxLblW = (i == 5 || i == 6 || i == 7) ? 98.0f : ((i == 8 || i == 9 || i == 12 || i == 13 || i == 14) ? 154.0f : 208.0f);
        DrawTextLeftInBox(font, px + 10.0f, by, maxLblW + 6.0f, 15.8f, labels[i], 0.225f,
                          sel ? Color4{1.0f, 0.96f, 0.44f, 1.0f} : Color4{0.92f, 0.95f, 1.0f, 1.0f}, 6.0f, 2.0f, 1.5f);

        if (i == 5 || i == 6 || i == 7) {
            float fill = (i == 5) ? (m_save.sfxEnabled ? m_save.sfxVolume : 0.0f)
                       : (i == 6) ? (m_save.musicEnabled ? m_save.musicVolume : 0.0f)
                                  : std::max(0.0f, std::min(1.0f, (m_save.cameraZoom - 0.42f) / (1.26f - 0.42f)));
            DrawProgressBar(px + pw - 106.0f, by + 5.5f, 42.0f, 4.6f, fill,
                            (i == 7) ? Color4{0.54f, 0.94f, 1.0f, 1.0f} : Color4{0.44f, 0.96f, 1.0f, 1.0f},
                            (i == 7) ? Color4{0.20f, 0.56f, 0.92f, 1.0f} : Color4{0.16f, 0.62f, 0.88f, 1.0f});
            Color4 bTop = sel ? Color4{0.16f, 0.34f, 0.58f, 0.98f} : Color4{0.22f, 0.30f, 0.44f, 0.98f};
            Color4 bBot = sel ? Color4{0.09f, 0.20f, 0.38f, 0.98f} : Color4{0.13f, 0.18f, 0.28f, 0.98f};
            WinPlatform::DrawGradientQuad(px + pw - 58.0f, by + 1.0f, 20.0f, 13.8f, UiTheme::MapSurface(bTop), UiTheme::MapSurface(bBot));
            WinPlatform::DrawGradientQuad(px + pw - 34.0f, by + 1.0f, 20.0f, 13.8f, UiTheme::MapSurface(bTop), UiTheme::MapSurface(bBot));
            DrawTextCenteredInBox(font, px + pw - 58.0f, by + 1.0f, 20.0f, 13.8f, "-", 0.255f, {1, 1, 1, 1}, 2.0f, 1.0f);
            DrawTextCenteredInBox(font, px + pw - 34.0f, by + 1.0f, 20.0f, 13.8f, "+", 0.255f, {1, 1, 1, 1}, 2.0f, 1.0f);
        } else if (i == 8) {
            if (inkPaused) drawTogglePill(by, Loc::L("N/A", "不适用"), false);
            else drawTogglePill(by, m_save.ghostEnabled ? Loc::L("ON", "开") : Loc::L("OFF", "关"), m_save.ghostEnabled);
        } else if (i == 9) {
            drawTogglePill(by, m_save.fxJuiceEnabled ? Loc::L("HIGH", "强") : Loc::L("ORIG", "原版"), m_save.fxJuiceEnabled);
        } else if (i == 12) {
            drawTogglePill(by, WinPlatform::IsFullscreen() ? Loc::L("ON", "开") : Loc::L("OFF", "关"), WinPlatform::IsFullscreen());
        } else if (i == 13) {
            drawTogglePill(by, WinPlatform::IsWidescreen() ? Loc::L("ON", "开") : Loc::L("OFF", "关"), WinPlatform::IsWidescreen());
        } else if (i == 14) {
            drawTogglePill(by, m_save.showFps ? Loc::L("ON", "开") : Loc::L("OFF", "关"), m_save.showFps);
        }
    }
}

void GameApp::DrawLevelCompleteOverlay() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_uiAnimTimer * 5.2f);
    WinPlatform::SetOrthoProjection(baseW, baseH);
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.02f, 0.04f, 0.08f, 0.72f});

    const bool isGoldClear = (!m_rushFinished && !m_lastWasPracticeRun && !m_lastWasModdedRun && m_lastEarnedStars >= 4);

    if (m_world.IsInkWashMode()) {
        // Xuan Calligraphy Scroll + Slamming Cinnabar / Gold Seal Stamp celebration
        WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.10f, 0.11f, 0.10f, 0.52f});
        float shakeX = 0.0f, shakeY = 0.0f;
        if (m_endAnimTimer >= 0.24f && m_endAnimTimer < 0.44f) {
            float decay = 1.0f - (m_endAnimTimer - 0.24f) / 0.20f;
            float mag = 4.2f * decay * decay;
            shakeX = std::sin(m_endAnimTimer * 180.0f) * mag;
            shakeY = std::cos(m_endAnimTimer * 220.0f) * mag * 0.8f;
        }
        const float px = ox + 76.0f + shakeX;
        const float py = 36.0f + shakeY;
        const float pw = 328.0f, ph = 224.0f;
        const HgeFont& font = m_world.GetFont();

        // Scroll drop shadow + antique Xuan paper sheet
        WinPlatform::DrawQuad(px + 4.0f, py + 5.0f, pw, ph, {0.06f, 0.06f, 0.05f, 0.36f});
        WinPlatform::DrawGradientQuad(px, py, pw, ph, {0.96f, 0.94f, 0.88f, 0.99f}, {0.92f, 0.89f, 0.81f, 0.99f});
        // Delicate pine-soot ink double border
        WinPlatform::DrawQuad(px + 5.0f, py + 5.0f, pw - 10.0f, 1.0f, {0.20f, 0.20f, 0.18f, 0.65f});
        WinPlatform::DrawQuad(px + 5.0f, py + ph - 6.0f, pw - 10.0f, 1.0f, {0.20f, 0.20f, 0.18f, 0.65f});
        WinPlatform::DrawQuad(px + 5.0f, py + 5.0f, 1.0f, ph - 10.0f, {0.20f, 0.20f, 0.18f, 0.65f});
        WinPlatform::DrawQuad(px + pw - 6.0f, py + 5.0f, 1.0f, ph - 10.0f, {0.20f, 0.20f, 0.18f, 0.65f});
        WinPlatform::DrawQuad(px + 8.0f, py + 8.0f, pw - 16.0f, 0.7f, {0.76f, 0.17f, 0.13f, 0.38f});
        WinPlatform::DrawQuad(px + 8.0f, py + ph - 8.7f, pw - 16.0f, 0.7f, {0.76f, 0.17f, 0.13f, 0.38f});
        // Top & bottom walnut wooden scroll roller rods + celadon-jade end finials
        for (int ri = 0; ri < 2; ++ri) {
            float ry = (ri == 0) ? (py - 6.0f) : (py + ph - 2.0f);
            WinPlatform::DrawQuad(px - 10.0f, ry + 1.0f, pw + 20.0f, 8.0f, {0.06f, 0.05f, 0.04f, 0.26f});
            WinPlatform::DrawGradientQuad(px - 10.0f, ry, pw + 20.0f, 8.0f,
                                          {0.44f, 0.30f, 0.20f, 1.0f}, {0.24f, 0.15f, 0.09f, 1.0f});
            WinPlatform::DrawGradientQuad(px - 16.0f, ry - 0.5f, 7.0f, 9.0f,
                                          {0.58f, 0.72f, 0.68f, 1.0f}, {0.32f, 0.46f, 0.42f, 1.0f});
            WinPlatform::DrawGradientQuad(px + pw + 9.0f, ry - 0.5f, 7.0f, 9.0f,
                                          {0.58f, 0.72f, 0.68f, 1.0f}, {0.32f, 0.46f, 0.42f, 1.0f});
        }

        const bool inkRushDone = m_inkSession.IsBossRushFinished();
        const bool isGoldSeal = (isGoldClear || m_rushFinished || inkRushDone || m_world.IsMiniGame());
        const bool anyEdPlaytest = (m_editorPlaytest || m_inkEditorPlaytest);
        const bool isUnranked = (anyEdPlaytest || m_lastWasPracticeRun || m_lastWasModdedRun);
        const bool isInkBossClear = m_inkSession.IsActive() && (m_world.GetTotalCollectibles() == 0);
        const char* title = inkRushDone ? Loc::L("PANTHEON CONQUERED!", "试炼堂登顶通关!")
                                        : (m_rushFinished ? Loc::L("WORLD RUSH COMPLETE!", "世界连战通关!")
                                           : (anyEdPlaytest ? Loc::L("CUSTOM LEVEL CLEARED!", "自制关卡通关!")
                                           : (m_world.IsMiniGame() ? Loc::L("MINI-GAME VICTORY!", "小游戏胜利!")
                                           : (m_lastWasPracticeRun ? Loc::L("PRACTICE CLEAR!", "练习模式通关!")
                                           : (m_lastWasModdedRun ? Loc::L("SANDBOX CLEAR!", "沙盒模式通关!")
                                           : (isInkBossClear ? Loc::L("BOSS SLAIN!", "首领斩杀!")
                                           : (isGoldClear ? Loc::L("PERFECT CLEAR!", "完美通关!")
                                                          : Loc::L("LEVEL COMPLETE!", "关卡通关!"))))))));
        Color4 inkTitle = isGoldSeal ? Color4{0.72f, 0.15f, 0.11f, 1.0f} : Color4{0.12f, 0.12f, 0.11f, 1.0f};
        float tSc = FitFontScale(font, title, 0.38f, 200.0f);
        font.Render(px + 22.0f, py + 22.0f, title, tSc, inkTitle);
        WinPlatform::DrawQuad(px + 22.0f, py + 50.0f, 178.0f, 1.2f, {0.76f, 0.17f, 0.13f, 0.62f});

        // Subtle left-aligned stats block
        char s1[96], s2[96], s3[96];
        if (inkRushDone) {
            const float rt = m_inkSession.GetBossRushTime();
            int mins = (int)(rt / 60.0f);
            float secs = rt - (float)mins * 60.0f;
            std::snprintf(s1, sizeof(s1), Loc::L("TIME   %02d:%05.2f", "用时   %02d:%05.2f"), mins, secs);
            std::snprintf(s2, sizeof(s2), Loc::L("BOSSES %d   DEATHS %d", "首领   %d   死亡 %d"),
                          m_inkSession.GetBossRushCount(), m_inkSession.GetBossRushDeaths());
            std::snprintf(s3, sizeof(s3), "%s",
                          (m_inkSession.GetBossRushDeaths() == 0) ? Loc::L("NO-HIT PANTHEON SEAL!", "无伤登顶 · 绝世剑圣!")
                          : (m_inkSession.WasBossRushNewBest() ? Loc::L("NEW PANTHEON RECORD!", "刷新试炼堂纪录!")
                                                               : Loc::L("ALL 13 BOSSES SLAIN!", "十三首领全制霸!")));
        } else if (m_rushFinished) {
            int mins = (int)(m_rushTotalTime / 60.0f);
            float secs = m_rushTotalTime - (float)mins * 60.0f;
            std::snprintf(s1, sizeof(s1), Loc::L("TIME   %02d:%05.2f", "用时   %02d:%05.2f"), mins, secs);
            std::snprintf(s2, sizeof(s2), Loc::L("LEVELS %d   DEATHS %d", "关卡   %d   死亡 %d"), (int)ActiveLevelList().size(), m_rushTotalDeaths);
            std::snprintf(s3, sizeof(s3), "%s", m_rushWasNewBest ? Loc::L("NEW RUSH RECORD!", "新连战纪录!") : Loc::L("WORLD RUSH CLEARED!", "世界连战通关!"));
        } else if (m_world.IsMiniGame()) {
            std::snprintf(s1, sizeof(s1), Loc::L("TIME   %.2fs", "用时   %.2fs"), m_lastClearTime);
            std::snprintf(s2, sizeof(s2), Loc::L("DEATHS %d", "死亡   %d"), m_world.GetDeaths());
            std::snprintf(s3, sizeof(s3), "%s", Loc::L("POSSIBLE GUY UNLOCKED", "已解锁: 可能小子"));
        } else if (m_inkSession.IsActive()) {
            const int deaths = m_world.GetDeaths();
            const InkStageRecord* irec = m_inkSession.GetRecord(m_inkSession.GetStageIndex());
            std::snprintf(s1, sizeof(s1), Loc::L("TIME   %.2fs", "用时   %.2fs"), m_lastClearTime);
            if (isInkBossClear) {
                std::snprintf(s2, sizeof(s2), "%s  %d%s",
                              Loc::L("DEATHS", "死亡"), deaths,
                              (deaths == 0) ? Loc::L("  ·  NO-HIT!", "  ·  无伤斩魔!") : "");
            } else {
                std::snprintf(s2, sizeof(s2), Loc::L("PEARLS %d/%d   D %d", "朱砂珠 %d/%d   死亡 %d"),
                              m_lastMushrooms, m_world.GetTotalCollectibles(), deaths);
            }
            if (isUnranked) {
                std::snprintf(s3, sizeof(s3), "%s",
                              m_inkEditorPlaytest ? Loc::L("[F5] RETURN EDITOR", "[F5] 返回编辑器")
                                                  : Loc::L("UNRANKED", "不计成绩"));
            } else {
                std::snprintf(s3, sizeof(s3), Loc::L("BEST   %.2fs  (GOLD<=%.1f)", "最佳   %.2fs  (金<=%.1f)"),
                              (irec && irec->cleared) ? irec->bestTime : m_lastClearTime, m_world.GetStarTimeGold());
            }
        } else {
            std::snprintf(s1, sizeof(s1), Loc::L("TIME   %.2fs", "用时   %.2fs"), m_lastClearTime);
            std::snprintf(s2, sizeof(s2), Loc::L("MUSH   %d/%d   D %d", "蘑菇   %d/%d   死亡 %d"),
                          m_lastMushrooms, m_world.GetTotalCollectibles(), m_world.GetDeaths());
            if (isUnranked) {
                std::snprintf(s3, sizeof(s3), "%s",
                              m_editorPlaytest ? Loc::L("[F5] RETURN EDITOR", "[F5] 返回编辑器")
                                               : Loc::L("UNRANKED", "不计成绩"));
            } else {
                const LevelRecord* rec = m_save.GetRecord(m_world.GetCurrentLevel());
                std::snprintf(s3, sizeof(s3), Loc::L("BEST   %.2fs  (GOLD<=%.1f)", "最佳   %.2fs  (金<=%.1f)"),
                              (rec && rec->completed) ? rec->bestTime : m_lastClearTime, m_world.GetStarTimeGold());
            }
        }
        font.Render(px + 22.0f, py + 62.0f, s1, 0.27f, {0.12f, 0.12f, 0.11f, 1.0f});
        font.Render(px + 22.0f, py + 86.0f, s2, 0.245f, {0.26f, 0.26f, 0.24f, 1.0f});
        font.Render(px + 22.0f, py + 110.0f, s3, 0.23f, {0.18f, 0.36f, 0.31f, 1.0f});

        if ((inkRushDone && m_inkSession.WasBossRushNewBest()) ||
            (m_rushFinished && m_rushWasNewBest) ||
            (!inkRushDone && !m_rushFinished && m_lastWasNewBest)) {
            WinPlatform::DrawRotatedQuad(px + 66.0f, py + 144.0f, 68.0f, 18.0f, 0.0f, {0.80f, 0.15f, 0.11f, 0.94f});
            WinPlatform::DrawRotatedQuad(px + 66.0f, py + 144.0f, 64.0f, 14.0f, 0.0f, {0.96f, 0.93f, 0.87f, 0.92f});
            WinPlatform::DrawRotatedQuad(px + 66.0f, py + 144.0f, 61.0f, 11.0f, 0.0f, {0.80f, 0.15f, 0.11f, 0.94f});
            const char* nr = Loc::L("NEW RECORD!", "新纪录!");
            float nrSc = FitFontScale(font, nr, 0.20f, 56.0f, 11.0f);
            float nrW = font.GetStringWidth(nr, nrSc);
            float nrH = font.GetLineHeight(nrSc);
            font.Render(px + 66.0f - nrW * 0.5f, py + 144.0f - nrH * 0.5f, nr, nrSc, {0.98f, 0.96f, 0.90f, 1.0f});
        }

        // Animated Slamming Square Cinnabar / Gold Seal (篆刻朱红金印)
        const float sealCx = px + 260.0f;
        const float sealCy = py + 86.0f;
        if (m_endAnimTimer >= 0.06f) {
            float st = std::min(1.0f, (m_endAnimTimer - 0.06f) / 0.18f);
            float ease = st * st * st; // crisp accelerating stamp slam
            float sealScale = 2.5f - 1.5f * ease;
            float sealAlpha = std::min(1.0f, st * 2.2f);
            const float tilt = 0.0f;

            // 18 radial vermilion ink-paste splatter flecks once landed
            if (m_endAnimTimer >= 0.24f) {
                float splatT = std::min(1.0f, (m_endAnimTimer - 0.24f) / 0.18f);
                for (int k = 0; k < 18; ++k) {
                    float a = (float)k * (6.2831853f / 18.0f) + std::sin((float)k * 3.1f) * 0.18f;
                    float dist = (31.0f + (float)((k * 7) % 15)) * (0.6f + 0.4f * splatT);
                    float fx = sealCx + std::cos(a) * dist;
                    float fy = sealCy + std::sin(a) * dist;
                    float sz = 1.6f + (float)((k * 5) % 4) * 0.7f;
                    WinPlatform::DrawRotatedQuad(fx, fy, sz, sz * 0.8f, a * 57.3f,
                                                 {0.82f, 0.15f, 0.10f, 0.78f * std::min(1.0f, 0.5f + 0.5f * splatT)});
                }
            }

            // Carved seal body layers
            const float sSz = 60.0f * sealScale;
            WinPlatform::DrawRotatedQuad(sealCx, sealCy, sSz, sSz, tilt, {0.80f, 0.14f, 0.10f, 0.96f * sealAlpha});
            if (isGoldSeal) {
                WinPlatform::DrawRotatedQuad(sealCx, sealCy, sSz - 4.5f * sealScale, sSz - 4.5f * sealScale, tilt, {0.98f, 0.84f, 0.36f, 0.95f * sealAlpha});
            } else {
                WinPlatform::DrawRotatedQuad(sealCx, sealCy, sSz - 4.5f * sealScale, sSz - 4.5f * sealScale, tilt, {0.95f, 0.92f, 0.85f, 0.94f * sealAlpha});
            }
            WinPlatform::DrawRotatedQuad(sealCx, sealCy, sSz - 8.5f * sealScale, sSz - 8.5f * sealScale, tilt, {0.78f, 0.13f, 0.09f, 0.97f * sealAlpha});
            // Subtle organic hand-chiseled notches along frame edge
            WinPlatform::DrawRotatedQuad(sealCx - sSz * 0.44f, sealCy - sSz * 0.18f, 3.0f * sealScale, 2.0f * sealScale, tilt, {0.95f, 0.92f, 0.86f, 0.55f * sealAlpha});
            WinPlatform::DrawRotatedQuad(sealCx + sSz * 0.42f, sealCy + sSz * 0.24f, 2.6f * sealScale, 2.4f * sealScale, tilt, {0.95f, 0.92f, 0.86f, 0.55f * sealAlpha});

            // Square stamp label (plain rank only)
            const char* ln1 = isGoldSeal ? Loc::L("GOLD", "金牌")
                            : (anyEdPlaytest ? Loc::L("CUSTOM", "试玩")
                            : (m_lastWasPracticeRun ? Loc::L("PRACTICE", "练习")
                            : (m_lastWasModdedRun ? Loc::L("SANDBOX", "沙盒")
                            : (m_lastEarnedStars == 3 ? Loc::L("3 STARS", "3 星")
                            : (m_lastEarnedStars == 2 ? Loc::L("2 STARS", "2 星")
                                                     : Loc::L("1 STAR", "1 星"))))));
            const char* ln2 = Loc::L("CLEAR", "通关");
            Color4 glyphCol = isGoldSeal ? Color4{1.0f, 0.90f, 0.46f, sealAlpha}
                                         : Color4{0.97f, 0.95f, 0.89f, sealAlpha};
            const float maxSealW = sSz - 12.0f * sealScale;
            float gSc1 = FitFontScale(font, ln1, 0.28f * sealScale, maxSealW);
            float gSc2 = FitFontScale(font, ln2, 0.28f * sealScale, maxSealW);
            float w1 = font.GetStringWidth(ln1, gSc1);
            float w2 = font.GetStringWidth(ln2, gSc2);
            float lh1 = font.GetLineHeight(gSc1);
            float lh2 = font.GetLineHeight(gSc2);
            float totalH = lh1 + lh2 * 0.96f;
            font.Render(sealCx - w1 * 0.5f, sealCy - totalH * 0.5f, ln1, gSc1, glyphCol);
            font.Render(sealCx - w2 * 0.5f, sealCy - totalH * 0.5f + lh1, ln2, gSc2, glyphCol);
        }

        // Action buttons at EXACT hit-rects matching UpdateLevelComplete()
        const char* btnLabels[3] = {
            (m_rushFinished || inkRushDone) ? Loc::L("RUSH AGAIN", "再次连战") : (anyEdPlaytest ? Loc::L("EDITOR [F5]", "编辑器 [F5]") : (m_inkSession.IsActive() ? (m_inkSession.HasNextStage() ? Loc::L("NEXT [ENTER]", "下一关 [回车]") : Loc::L("REPLAY [ENTER]", "重玩 [回车]")) : (m_world.IsMiniGame() ? Loc::L("MENU [ENTER]", "主菜单 [回车]") : Loc::L("NEXT [ENTER]", "下一关 [回车]")))),
            (m_rushFinished || inkRushDone) ? Loc::L("RETRY [R]", "重玩 [R]") : Loc::L("REPLAY [R]", "重玩 [R]"),
            m_inkEditorPlaytest ? Loc::L("INK HUB [M]", "水墨选关 [M]") : (m_inkSession.IsActive() ? Loc::L("STAGES [M]", "选关 [M]") : ((m_world.IsMiniGame() || m_editorPlaytest) ? Loc::L("MENU [M]", "主菜单 [M]") : Loc::L("MAP [M]", "选关 [M]")))
        };
        float xs[3] = { ox + 92.0f + shakeX, ox + 194.0f + shakeX, ox + 296.0f + shakeX };
        float byBtn = 210.0f + shakeY;
        for (int i = 0; i < 3; ++i) {
            bool sel = (i == m_endCursor);
            Color4 bBg = sel ? Color4{0.80f, 0.16f, 0.12f, 0.96f} : Color4{0.94f, 0.91f, 0.85f, 0.96f};
            Color4 bBrd = sel ? Color4{0.58f, 0.10f, 0.07f, 0.98f} : Color4{0.34f, 0.34f, 0.32f, 0.90f};
            Color4 bFg = sel ? Color4{0.99f, 0.96f, 0.88f, 1.0f} : Color4{0.14f, 0.14f, 0.13f, 1.0f};
            WinPlatform::DrawQuad(xs[i] - 1.0f, byBtn - 1.0f, 94.0f, 28.0f, bBrd);
            WinPlatform::DrawQuad(xs[i], byBtn, 92.0f, 26.0f, bBg);
            float lSc = FitFontScale(font, btnLabels[i], 0.255f, 84.0f, 22.0f);
            float lw = font.GetStringWidth(btnLabels[i], lSc);
            float lht = font.GetLineHeight(lSc);
            font.Render(xs[i] + (92.0f - lw) * 0.5f, byBtn + (26.0f - lht) * 0.5f, btnLabels[i], lSc, bFg);
        }
        return;
    }
    const Color4 frameCol = (m_rushFinished || isGoldClear)
        ? Color4{1.0f, 0.84f, 0.18f, 0.98f}
        : (m_lastWasPracticeRun ? Color4{0.35f, 0.92f, 1.0f, 0.96f}
                                : (m_lastWasModdedRun ? Color4{1.0f, 0.68f, 0.22f, 0.96f}
                                                      : (m_lastEarnedStars == 3 ? Color4{0.32f, 0.94f, 0.44f, 0.96f}
                                                                                : Color4{0.42f, 0.74f, 0.96f, 0.94f})));

    float px = ox + 76.0f, py = 42.0f, pw = 328.0f, ph = 212.0f;
    DrawArcadePanel(px, py, pw, ph,
                    {0.10f, 0.16f, 0.27f, 0.97f}, {0.04f, 0.07f, 0.14f, 0.98f},
                    frameCol, 4.5f, true);

    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();

    const float beamMul = UiTheme::IsLightSkin() ? 0.55f : 1.0f;
    Color4 beamCol1 = (m_rushFinished || isGoldClear) ? Color4{1.0f, 0.88f, 0.32f, 0.52f * beamMul}
                    : (m_lastEarnedStars == 3 ? Color4{0.38f, 1.0f, 0.50f, 0.32f * beamMul}
                                              : Color4{0.45f, 0.80f, 1.0f, 0.22f * beamMul});
    Color4 beamCol2 = (m_rushFinished || isGoldClear) ? Color4{1.0f, 0.96f, 0.62f, 0.32f * beamMul}
                    : Color4{0.62f, 0.92f, 1.0f, 0.16f * beamMul};
    WinPlatform::SetAdditiveBlending(true);
    atl.DrawSpriteCentered("2x_fxend_beams", ox + 240.0f, py + 78.0f, 0.34f, 0.34f, m_endAnimTimer * 28.0f, beamCol1);
    atl.DrawSpriteCentered("2x_fxend_beams", ox + 240.0f, py + 78.0f, 0.28f, 0.28f, -m_endAnimTimer * 18.0f + 22.5f, beamCol2);
    WinPlatform::SetAdditiveBlending(false);

    if (m_rushFinished || m_lastWasPracticeRun || m_lastWasModdedRun || m_lastWasWorldComplete || m_editorPlaytest || m_world.IsMiniGame()) {
        const char* title = m_rushFinished ? Loc::L("WORLD RUSH COMPLETE!", "世界连战通关!")
                                           : (m_editorPlaytest ? Loc::L("CUSTOM LEVEL CLEARED!", "自制关卡通关!")
                                           : (m_world.IsMiniGame() ? Loc::L("MINI-GAME VICTORY!", "小游戏胜利!")
                                           : (m_lastWasPracticeRun ? Loc::L("PRACTICE CLEAR!", "练习模式通关!")
                                           : (m_lastWasModdedRun ? Loc::L("SANDBOX CLEAR!", "沙盒模式通关!")
                                                                 : Loc::L("WORLD COMPLETE!", "世界全通!")))));
        float titleScale = FitFontScale(font, title, (m_rushFinished || m_editorPlaytest) ? 0.36f : 0.42f, pw - 24.0f);
        float titleW = font.GetStringWidth(title, titleScale);
        Color4 titleCol = (m_rushFinished || m_lastWasWorldComplete || m_world.IsMiniGame()) ? Color4{1.0f, 0.92f, 0.28f, 1.0f}
                                                                                             : (m_editorPlaytest ? Color4{0.42f, 1.0f, 0.56f, 1.0f}
                                                                                             : (m_lastWasModdedRun && !m_lastWasPracticeRun ? Color4{1.0f, 0.80f, 0.32f, 1.0f}
                                                                                                                                            : Color4{0.42f, 0.96f, 1.0f, 1.0f}));
        font.Render(px + (pw - titleW) * 0.5f, py + 12.0f, title, titleScale, UiTheme::MapText(titleCol));
    } else {
        const char* rankBanner = (m_lastEarnedStars >= 4) ? "2x_fxend_text_star4"
                               : (m_lastEarnedStars == 3) ? "2x_fxend_text_star3"
                               : (m_lastEarnedStars == 2) ? "2x_fxend_text_star2"
                                                          : "2x_fxend_text_star1";
        atl.DrawSpriteCentered(rankBanner, ox + 240.0f, py + 24.0f, 0.56f, 0.56f);
    }

    if ((m_rushFinished && m_rushWasNewBest) || (!m_rushFinished && m_lastWasNewBest)) {
        atl.DrawSpriteCentered("2x_fxend_red_newrecord", px + pw - 34.0f, py + 44.0f, 0.42f, 0.42f, -10.0f);
    }

    if (m_rushFinished || isGoldClear || m_world.IsMiniGame()) {
        float awardPulse = 1.0f + 0.045f * std::sin(m_endAnimTimer * 5.0f);
        atl.DrawSpriteCentered("2x_cross_joystick_panel_gold", ox + 240.0f, py + 74.0f, 0.36f, 0.32f, 0.0f, {1.0f, 0.96f, 0.80f, 0.38f});
        atl.DrawSpriteCentered("2x_fxend_goldpad", ox + 240.0f, py + 72.0f, 0.74f * awardPulse, 0.74f * awardPulse, -4.0f);
        WinPlatform::SetAdditiveBlending(true);
        atl.DrawSpriteCentered("2x_fxend_fxstar", ox + 178.0f, py + 60.0f, 0.30f, 0.30f, m_endAnimTimer * 45.0f, {1.0f, 0.94f, 0.42f, 0.85f});
        atl.DrawSpriteCentered("2x_fxend_fxstar", ox + 302.0f, py + 82.0f, 0.26f, 0.26f, -m_endAnimTimer * 55.0f, {1.0f, 0.94f, 0.42f, 0.85f});
        WinPlatform::SetAdditiveBlending(false);
        const char* subTag = m_rushFinished ? Loc::L("GOLDEN RUSH TROPHY!", "黄金连战奖杯!")
                           : (m_world.IsMiniGame() ? Loc::L("POSSIBLE GAME TROPHY!", "不可能游戏奖杯!")
                                                   : Loc::L("GOLD GAMEPAD MEDAL!", "金牌手柄徽章!"));
        DrawTextCenteredInBox(font, px, py + 99.0f, pw, 16.0f, subTag, 0.265f, {1.0f, 0.92f, 0.30f, 1.0f}, 12.0f, 1.5f);
    } else {
        int showStars = std::max(1, std::min(3, m_lastEarnedStars));
        for (int s = 0; s < 3; ++s) {
            float sx = ox + 240.0f + (s - 1) * 58.0f;
            float sy = py + 74.0f;
            Color4 stCol = (s < showStars) ? Color4{1.0f, 1.0f, 1.0f, 1.0f} : Color4{0.20f, 0.24f, 0.32f, 0.55f};
            atl.DrawSpriteCentered("2x_fxend_star", sx, sy, 0.38f, 0.38f, 0.0f, stCol);
        }
        char tierTag[48];
        if (m_editorPlaytest) {
            std::snprintf(tierTag, sizeof(tierTag), "%s", Loc::L("CUSTOM LEVEL PLAYTEST", "自制关卡试玩"));
        } else if (m_lastWasPracticeRun) {
            std::snprintf(tierTag, sizeof(tierTag), "%s", Loc::L("PRACTICE RUN  (UNRANKED)", "练习模式 (不计入成绩)"));
        } else if (m_lastWasModdedRun) {
            std::snprintf(tierTag, sizeof(tierTag), "%s", Loc::L("TUNING MODIFIERS ACTIVE (UNRANKED)", "已启用调试修改器 (不计成绩)"));
        } else {
            std::snprintf(tierTag, sizeof(tierTag), Loc::L("%d / 3 STARS  (BEAT %.1fs FOR GOLD!)",
                                                           "%d / 3 星  (低于 %.1fs 可获金牌!)"),
                          showStars, m_world.GetStarTimeGold());
        }
        DrawTextCenteredInBox(font, px, py + 99.0f, pw, 16.0f, tierTag, 0.245f,
                              (m_lastWasPracticeRun || m_editorPlaytest) ? Color4{0.42f, 0.96f, 1.0f, 1.0f}
                                                                         : (m_lastWasModdedRun ? Color4{1.0f, 0.80f, 0.32f, 1.0f}
                                                                                               : (showStars == 3 ? Color4{0.48f, 1.0f, 0.56f, 1.0f} : Color4{0.84f, 0.92f, 1.0f, 1.0f})),
                              12.0f, 1.5f);
    }

    // Recessed dark stats card so text reads crisply over the rotating sunbeams
    DrawArcadePanel(px + 10.0f, py + 118.0f, pw - 20.0f, 42.0f,
                    {0.04f, 0.07f, 0.13f, 0.92f}, {0.02f, 0.05f, 0.09f, 0.94f},
                    {frameCol.r, frameCol.g, frameCol.b, 0.45f}, 1.5f);

    if (m_rushFinished) {
        int mins = (int)(m_rushTotalTime / 60.0f);
        float secs = m_rushTotalTime - (float)mins * 60.0f;
        char r1[128], r2[128];
        std::snprintf(r1, sizeof(r1), Loc::L("RUSH TIME: %02d:%05.2f   LEVELS: %d   DEATHS: %d", "连战用时: %02d:%05.2f   关卡: %d   死亡: %d"),
                      mins, secs, (int)ActiveLevelList().size(), m_rushTotalDeaths);
        DrawTextLeftInBox(font, px + 10.0f, py + 120.0f, pw - 20.0f, 19.0f, r1, 0.245f, {1.0f, 0.95f, 0.85f, 1.0f}, 8.0f, 8.0f, 2.0f);
        float bestR = m_save.GetRushBestTime(ActiveRushKey());
        std::snprintf(r2, sizeof(r2), Loc::L("%s   BEST RUSH: %.2fs", "%s   最佳连战: %.2fs"),
                      m_rushWasNewBest ? Loc::L("NEW WORLD RUSH RECORD!", "新世界连战纪录!") : Loc::L("WORLD RUSH CLEARED!", "世界连战通关!"),
                      bestR > 0.01f ? bestR : m_rushTotalTime);
        DrawTextLeftInBox(font, px + 10.0f, py + 139.0f, pw - 20.0f, 19.0f, r2, 0.245f, {0.48f, 1.0f, 0.56f, 1.0f}, 8.0f, 8.0f, 2.0f);
    } else if (m_editorPlaytest) {
        char e1[128];
        std::snprintf(e1, sizeof(e1), Loc::L("CLEAR TIME: %.2fs   DEATHS: %d   MUSHROOMS: %d/%d", "通关用时: %.2fs   死亡: %d   蘑菇: %d/%d"),
                      m_lastClearTime, m_world.GetDeaths(), m_lastMushrooms, m_world.GetTotalCollectibles());
        DrawTextLeftInBox(font, px + 10.0f, py + 120.0f, pw - 20.0f, 19.0f, e1, 0.245f, {1.0f, 0.95f, 0.85f, 1.0f}, 8.0f, 8.0f, 2.0f);
        const char* retTxt = Loc::L("PRESS [F5] OR [ENTER] TO RETURN TO LEVEL EDITOR", "按 [F5] 或 [回车] 返回关卡编辑器");
        DrawTextLeftInBox(font, px + 10.0f, py + 139.0f, pw - 20.0f, 19.0f, retTxt, 0.245f, {0.48f, 1.0f, 0.56f, 1.0f}, 8.0f, 8.0f, 2.0f);
    } else if (m_world.IsMiniGame()) {
        char mg1[128];
        std::snprintf(mg1, sizeof(mg1), Loc::L("THE POSSIBLE GAME CLEARED!   TIME: %.2fs   DEATHS: %d", "不可能的游戏通关!   用时: %.2fs   死亡: %d"),
                      m_lastClearTime, m_world.GetDeaths());
        DrawTextLeftInBox(font, px + 10.0f, py + 120.0f, pw - 20.0f, 19.0f, mg1, 0.245f, {1.0f, 0.95f, 0.85f, 1.0f}, 8.0f, 8.0f, 2.0f);
        const char* rewTxt = Loc::L("REWARD UNLOCKED: POSSIBLE GUY  (AVAILABLE IN SHOP [C])", "已解锁奖励: 可能小子  (可前往商店 [C] 装备)");
        DrawTextLeftInBox(font, px + 10.0f, py + 139.0f, pw - 20.0f, 19.0f, rewTxt, 0.245f, {0.48f, 1.0f, 0.56f, 1.0f}, 8.0f, 8.0f, 2.0f);
    } else {
        char stat1[128];
        std::snprintf(stat1, sizeof(stat1), Loc::L("TIME: %.2fs  (GOLD<=%.1fs  3*<=%.1fs  2*<=%.1fs)", "用时: %.2fs  (金<=%.1fs  3星<=%.1fs  2星<=%.1fs)"),
                      m_lastClearTime, m_world.GetStarTimeGold(), m_world.GetStarTime3(), m_world.GetStarTime2());
        DrawTextLeftInBox(font, px + 10.0f, py + 120.0f, pw - 20.0f, 19.0f, stat1, 0.245f, {1.0f, 0.95f, 0.85f, 1.0f}, 8.0f, 8.0f, 2.0f);

        if (m_lastWasPracticeRun) {
            const char* prTxt = Loc::L("PRACTICE CHECKPOINT USED - PB/STARS NOT SAVED", "已使用练习检查点 - 本次不记录成绩与星级");
            DrawTextLeftInBox(font, px + 10.0f, py + 139.0f, pw - 20.0f, 19.0f, prTxt, 0.245f, {0.42f, 0.96f, 1.0f, 1.0f}, 8.0f, 8.0f, 2.0f);
        } else if (m_lastWasModdedRun) {
            const char* mdTxt = Loc::L("TUNING ACTIVE - PB/STARS NOT SAVED  ([F5] RESET)", "已开启沙盒调试 - 不记录成绩与星级  ([F5] 重置)");
            DrawTextLeftInBox(font, px + 10.0f, py + 139.0f, pw - 20.0f, 19.0f, mdTxt, 0.245f, {1.0f, 0.80f, 0.32f, 1.0f}, 8.0f, 8.0f, 2.0f);
        } else {
            const LevelRecord* rec = m_save.GetRecord(m_world.GetCurrentLevel());
            char splitTag[40]{};
            if (m_lastPrevBestTime > 0.01f) {
                float diff = m_lastClearTime - m_lastPrevBestTime;
                std::snprintf(splitTag, sizeof(splitTag), " (%+.2fs)", diff);
            }
            char stat2[128];
            std::snprintf(stat2, sizeof(stat2), Loc::L("MUSHROOMS: %d/%d  -  BEST: %.2fs%s", "蘑菇: %d/%d  -  最佳: %.2fs%s"),
                          m_lastMushrooms, m_world.GetTotalCollectibles(),
                          (rec && rec->completed) ? rec->bestTime : m_lastClearTime, splitTag);
            DrawTextLeftInBox(font, px + 10.0f, py + 139.0f, pw - 20.0f, 19.0f, stat2, 0.245f, {0.75f, 0.92f, 1.0f, 1.0f}, 8.0f, 8.0f, 2.0f);
        }
    }

    const char* btnLabels[3] = {
        m_rushFinished ? Loc::L("RUSH AGAIN", "再次连战") : (m_editorPlaytest ? Loc::L("EDITOR [F5]", "编辑器 [F5]") : (m_world.IsMiniGame() ? Loc::L("MENU [ENTER]", "主菜单 [回车]") : Loc::L("NEXT [ENTER]", "下一关 [回车]"))),
        m_rushFinished ? Loc::L("RETRY [R]", "重玩 [R]") : Loc::L("REPLAY [R]", "重玩 [R]"),
        (m_world.IsMiniGame() || m_editorPlaytest) ? Loc::L("MENU [M]", "主菜单 [M]") : Loc::L("MAP [M]", "选关 [M]")
    };
    float xs[3] = { ox + 92.0f, ox + 194.0f, ox + 296.0f };
    for (int i = 0; i < 3; ++i) {
        bool sel = (i == m_endCursor);
        float lift = sel ? 1.5f : 0.0f;
        Color4 bt = sel ? Color4{0.20f, 0.64f, 0.34f, 0.98f} : Color4{0.18f, 0.26f, 0.42f, 0.94f};
        Color4 bb = sel ? Color4{0.10f, 0.40f, 0.20f, 0.98f} : Color4{0.10f, 0.15f, 0.26f, 0.96f};
        Color4 bbr = sel ? Color4{1.0f, 0.90f, 0.28f, 1.0f} : Color4{0.38f, 0.52f, 0.72f, 0.86f};
        DrawArcadeButton(xs[i], 210.0f, 92.0f, 26.0f, bt, bb, bbr, sel, pulse);
        DrawTextCenteredInBox(font, xs[i], 210.0f - lift, 92.0f, 26.0f, btnLabels[i], 0.285f,
                              sel ? Color4{1.0f, 0.97f, 0.46f, 1.0f} : Color4{1.0f, 1.0f, 1.0f, 1.0f}, 8.0f, 3.0f);
    }
}

void GameApp::DrawMissionToast() {
    if (m_missionToastTimer <= 0.0f) return;
    const float ox = (WinPlatform::GetBaseVirtualWidth() - 480.0f) * 0.5f;
    float alpha = std::min(1.0f, m_missionToastTimer * 1.5f);
    DrawFrostedDock(ox + 132.0f, 22.0f, 216.0f, 22.0f, {0.36f, 1.0f, 0.52f, alpha}, 0.78f * alpha);
    WinPlatform::DrawQuad(ox + 132.0f, 23.0f, 2.5f, 20.0f, {0.36f, 1.0f, 0.52f, alpha});
    if (!m_missionToastIcon.empty()) {
        m_world.GetAtlases().DrawSpriteCentered(m_missionToastIcon, ox + 146.0f, 33.0f, 0.26f, 0.26f, 0.0f, {1, 1, 1, alpha});
    }
    std::string msg = std::string(Loc::L("MISSION UNLOCKED: ", "任务达成: ")) + m_missionToastTitle;
    const HgeFont& font = m_world.GetFont();
    DrawHudTextLeft(font, ox + 160.0f, 22.0f, 22.0f, msg, 0.205f, {0.62f, 1.0f, 0.68f, alpha}, 182.0f);
}

void GameApp::DrawActionToast() {
    if (m_actionToastTimer <= 0.0f || m_actionToastText.empty()) return;
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    float alpha = std::min(1.0f, m_actionToastTimer * 2.2f);
    const HgeFont& font = m_world.GetFont();
    float sc = FitFontScale(font, m_actionToastText, 0.205f, baseW - 36.0f, 13.0f);
    float textW = font.GetStringWidth(m_actionToastText, sc);
    float boxW = std::min(baseW - 24.0f, textW + 18.0f);
    float bx = (baseW - boxW) * 0.5f;
    float by = 280.0f;
    Color4 col = m_actionToastColor;
    col.a *= alpha;
    DrawFrostedDock(bx, by, boxW, 16.0f, col, 0.72f * alpha);
    DrawHudTextCentered(font, bx, by, boxW, 16.0f, m_actionToastText, 0.205f, col, 8.0f);
}

void GameApp::OpenFontModal() {
    m_world.RefreshFontPresets();
    m_fontModalOpen = true;
    m_controlsModal.Close();
    m_fontCursor = 0;
    m_lastHorizDir = 0;
    m_prevRawLeft = false;
    m_prevRawRight = false;
    if (m_screen == AppScreen::LevelEditor) {
        m_editor.OnFocusLost();
    }
    if (m_screen == AppScreen::InkLevelEditor) {
        m_inkEditor.OnFocusLost();
    }
    m_mouseIdleTimer = 0.0f;
    WinPlatform::SetCursorVisible(true);
}

void GameApp::UpdateFontModal() {
    const bool onLauncher = (m_screen == AppScreen::Launcher);
    const bool inInk = IsInkTuningContext();
    const int kOptRows = onLauncher ? 7 : 5;
    const int kRows = kOptRows + 3;
    const float mw = 420.0f;
    const float mh = onLauncher ? 294.0f : 278.0f;
    const float px = (480.0f - mw) * 0.5f;
    const float py = (320.0f - mh) * 0.5f;
    const float rowsTop = onLauncher ? (py + 79.0f) : (py + 88.0f);
    const float rowPitch = onLauncher ? 20.5f : 22.5f;
    const float rowH = onLauncher ? 18.5f : 20.0f;
    if (m_fontCursor >= kRows) m_fontCursor = kRows - 1;

    const auto& presets = m_world.GetFontPresets();
    if (presets.empty()) return;
    const auto& gp = WinPlatform::GetGamepad();
    float wheel = WinPlatform::GetMouseWheelDelta();

    int curPresetIdx = 0;
    for (int i = 0; i < (int)presets.size(); ++i) {
        if (presets[(size_t)i].id == m_save.fontPreset) { curPresetIdx = i; break; }
    }

    auto applyAndSave = [&]() {
        const int effFontFx = (UiTheme::IsLightSkin() || m_inkSession.IsLightHudSurface(m_world)) ? 0 : m_save.fontEffect;
        m_world.ApplyFontConfig(m_save.fontPreset, m_save.fontScale, effFontFx);
        if (m_audioPlaybackAllowed) m_save.Save();
    };
    auto stepOption = [&](int row, int dir) {
        if (row == 0) {
            ToggleLanguage();
            return;
        }
        if (onLauncher) {
            if (row == 1) {
                SetLauncherUiSkin((m_save.launcherUiSkin + dir + UiTheme::kSkinCount) % UiTheme::kSkinCount);
                m_world.GetAudio().PlaySoundEffect("mouseover");
                return;
            } else if (row == 2) {
                SetUiSkin((m_save.uiSkin + dir + UiTheme::kSkinCount) % UiTheme::kSkinCount);
                m_world.GetAudio().PlaySoundEffect("mouseover");
                return;
            } else if (row == 3) {
                SetInkUiSkin((m_inkSession.GetUiSkin() + dir + UiTheme::kSkinCount) % UiTheme::kSkinCount);
                m_world.GetAudio().PlaySoundEffect("mouseover");
                return;
            }
        } else if (row == 1) {
            if (inInk) SetInkUiSkin((m_inkSession.GetUiSkin() + dir + UiTheme::kSkinCount) % UiTheme::kSkinCount);
            else SetUiSkin((m_save.uiSkin + dir + UiTheme::kSkinCount) % UiTheme::kSkinCount);
            m_world.GetAudio().PlaySoundEffect("mouseover");
            return;
        }
        const int fontBase = onLauncher ? 4 : 2;
        if (row == fontBase) {
            int n = (int)presets.size();
            int ni = (curPresetIdx + dir + n) % n;
            m_save.fontPreset = presets[(size_t)ni].id;
            m_world.GetAudio().PlaySoundEffect("mouseover");
            applyAndSave();
        } else if (row == fontBase + 1) {
            float ns = m_save.fontScale + (float)dir * 0.05f;
            float clamped = std::max(0.85f, std::min(1.25f, std::round(ns * 20.0f) / 20.0f));
            if (std::fabs(clamped - m_save.fontScale) > 0.001f) {
                m_save.fontScale = clamped;
                m_world.GetAudio().PlaySoundEffect("mouseover");
                applyAndSave();
            }
        } else if (row == fontBase + 2) {
            m_save.fontEffect = (m_save.fontEffect + dir + 4) % 4;
            m_world.GetAudio().PlaySoundEffect("mouseover");
            applyAndSave();
        }
    };
    auto triggerRow = [&](int row) {
        if (row < kOptRows) {
            stepOption(row, 1);
        } else if (row == kOptRows) {
            std::string inPath;
            if (WinPlatform::OpenFileDialog("Import Custom Font (.ttf / .otf)",
                                            "TrueType/OpenType Font (*.ttf;*.otf)\0*.ttf;*.otf\0All Files (*.*)\0*.*\0",
                                            inPath)) {
                std::string newId;
                if (m_world.ImportCustomFontFile(inPath, newId)) {
                    m_save.fontPreset = newId;
                    applyAndSave();
                    ShowActionToast(Loc::L("CUSTOM FONT IMPORTED", "已导入自定义字体"), {0.42f, 1.0f, 0.58f, 1.0f});
                } else {
                    ShowActionToast(Loc::L("INVALID FONT FILE", "无效的字体文件"), {1.0f, 0.42f, 0.35f, 1.0f});
                }
            }
        } else if (row == kOptRows + 1) {
            if (onLauncher) {
                m_save.launcherUiSkin = UiTheme::Arcade;
                m_save.uiSkin = UiTheme::Arcade;
                m_inkSession.SetUiSkin(UiTheme::Celeste, m_audioPlaybackAllowed);
            } else if (inInk) {
                m_inkSession.SetUiSkin(UiTheme::Celeste, m_audioPlaybackAllowed);
            } else {
                m_save.uiSkin = UiTheme::Arcade;
            }
            m_save.fontPreset = "nunito";
            m_save.fontScale = 1.0f;
            m_save.fontEffect = 1;
            SyncActiveUiSkin();
            if (m_audioPlaybackAllowed) m_save.Save();
            m_world.GetAudio().PlaySoundEffect("mouseup");
            ShowActionToast(onLauncher ? Loc::L("RESET: ALL THEMES + NUNITO 100%", "已恢复三端默认主题与字体")
                          : (inInk     ? Loc::L("RESET: CELESTE + NUNITO 100%", "已恢复水墨默认主题与字体")
                                       : Loc::L("RESET: ARCADE + NUNITO 100%", "已恢复原版默认主题与字体")),
                            {0.42f, 0.96f, 1.0f, 1.0f});
        } else if (row == kOptRows + 2) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            m_fontModalOpen = false;
        }
    };

    if (WinPlatform::WasKeyPressed(VK_ESCAPE) || gp.backPressed) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_fontModalOpen = false;
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed || wheel > 0.1f) {
        m_fontCursor = (m_fontCursor + kRows - 1) % kRows;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed || wheel < -0.1f) {
        m_fontCursor = (m_fontCursor + 1) % kRows;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed) {
        stepOption(m_fontCursor, -1);
    } else if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed) {
        stepOption(m_fontCursor, 1);
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        triggerRow(m_fontCursor);
        return;
    }

    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    if (clicked && !PointInRect(mx, my, px, py, mw, mh)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_fontModalOpen = false;
        return;
    }
    if (clicked && PointInRect(mx, my, px + mw - 26.0f, py + 6.0f, 20.0f, 18.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_fontModalOpen = false;
        return;
    }

    for (int i = 0; i < kRows; ++i) {
        float ry = rowsTop + (float)i * rowPitch;
        if (PointInRect(mx, my, px + 10.0f, ry, mw - 20.0f, rowH)) {
            if (allowHover) m_fontCursor = i;
            if (clicked) {
                if (i < kOptRows && PointInRect(mx, my, px + 196.0f, ry + 1.0f, 24.0f, rowH - 2.0f)) stepOption(i, -1);
                else if (i < kOptRows && PointInRect(mx, my, px + mw - 38.0f, ry + 1.0f, 24.0f, rowH - 2.0f)) stepOption(i, 1);
                else triggerRow(i);
                return;
            }
        }
    }
}

void GameApp::DrawFontModal() {
    const bool onLauncher = (m_screen == AppScreen::Launcher);
    const bool inInk = IsInkTuningContext();
    const int kOptRows = onLauncher ? 7 : 5;
    const int kRows = kOptRows + 3;
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float mw = 420.0f;
    const float mh = onLauncher ? 294.0f : 278.0f;
    const float px = (baseW - mw) * 0.5f;
    const float py = (baseH - mh) * 0.5f;
    const float rowsTop = onLauncher ? (py + 79.0f) : (py + 88.0f);
    const float rowPitch = onLauncher ? 20.5f : 22.5f;
    const float rowH = onLauncher ? 18.5f : 20.0f;
    const float pulse = 0.5f + 0.5f * std::sin(m_uiAnimTimer * 5.2f);
    const HgeFont& font = m_world.GetFont();
    const UiTheme::SkinPalette& pal = UiTheme::GetPalette(GetActiveUiSkin());

    auto drawRawCenter = [&](float x, float y, float w, float h, std::string_view text,
                             float baseScale, const Color4& col, float padX = 4.0f) {
        float tw = 0.0f;
        float sc = FitFontScale(font, text, baseScale, std::max(4.0f, w - padX), std::max(4.0f, h - 2.0f), &tw);
        float th = font.GetLineHeight(sc);
        font.Render(x + (w - tw) * 0.5f, y + (h - th) * 0.5f, text, sc, col);
    };
    auto drawRawLeft = [&](float x, float y, float w, float h, std::string_view text,
                           float baseScale, const Color4& col, float padL = 8.0f, float padR = 4.0f) {
        float sc = FitFontScale(font, text, baseScale, std::max(4.0f, w - padL - padR), std::max(4.0f, h - 2.0f));
        float th = font.GetLineHeight(sc);
        font.Render(x + padL, y + (h - th) * 0.5f, text, sc, col);
    };

    WinPlatform::SetOrthoProjection(baseW, baseH);
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, pal.scrim);
    WinPlatform::DrawQuad(px + 2.5f, py + 3.5f, mw, mh, pal.shadow);
    WinPlatform::DrawQuad(px, py, mw, mh, pal.border);
    WinPlatform::DrawGradientQuad(px + 1.2f, py + 1.2f, mw - 2.4f, mh - 2.4f, pal.panelTop, pal.panelBot);
    WinPlatform::DrawGradientQuad(px + 1.2f, py + 1.2f, mw - 2.4f, 26.8f, pal.barTop, pal.barBot);
    WinPlatform::DrawQuad(px + 1.2f, py + 27.5f, mw - 2.4f, 1.0f, pal.line);

    const char* modalTitle = onLauncher ? Loc::L("THEMES, LANGUAGE & FONT  (ALL 3)", "主标题与双端独立主题 / 字体")
                           : (inInk     ? Loc::L("CYBER-INK THEME & FONT", "赛博水墨 · 主题与字体")
                                        : Loc::L("CLASSIC THEME & FONT", "经典原版 · 主题与字体"));
    drawRawLeft(px, py, mw - 34.0f, 28.0f, modalTitle, 0.275f, pal.text, 12.0f, 4.0f);
    WinPlatform::DrawQuad(px + mw - 26.0f, py + 5.0f, 20.0f, 18.0f, pal.primary);
    drawRawCenter(px + mw - 26.0f, py + 5.0f, 20.0f, 18.0f, "X", 0.24f, pal.primaryText, 2.0f);

    // Compact live preview well
    const float pvH = onLauncher ? 42.0f : 50.0f;
    WinPlatform::DrawQuad(px + 10.0f, py + 32.0f, mw - 20.0f, pvH, pal.well);
    WinPlatform::DrawQuad(px + 10.0f, py + 32.0f, 2.5f, pvH, pal.accent);
    if (onLauncher) {
        drawRawLeft(px + 14.0f, py + 33.5f, mw - 28.0f, 14.5f, Loc::L("MINIDASH  ·  DUAL EDITION LAUNCHER", "迷你冲刺  ·  双版本独立主题入口"), 0.26f, pal.gold, 8.0f, 6.0f);
        drawRawLeft(px + 14.0f, py + 47.0f, mw - 28.0f, 13.0f, Loc::L("CLASSIC / CYBER-INK KEEP SEPARATE UI THEMES", "原版与赛博水墨各自保存独立 UI 主题，互不影响"), 0.21f, pal.text, 8.0f, 6.0f);
        drawRawLeft(px + 14.0f, py + 59.5f, mw - 28.0f, 13.0f, Loc::L("8 REUSABLE THEMES  ·  [F9] ZH/EN  ·  [F8] CLOSE", "8 套可复用主题  ·  [F9] 中/英  ·  [F8] 关闭"), 0.195f, pal.accent, 8.0f, 6.0f);
    } else {
        drawRawLeft(px + 14.0f, py + 33.5f, mw - 28.0f, 17.5f,
                    inInk ? Loc::L("CYBER-INK  ·  STAGE CLEAR!!", "赛博水墨  ·  完美通关!!")
                          : Loc::L("MINIDASH  -  PERFECT TIME!!", "迷你冲刺  -  完美通关!!"),
                    0.30f, pal.gold, 8.0f, 6.0f);
        drawRawLeft(px + 14.0f, py + 50.5f, mw - 28.0f, 15.0f,
                    inInk ? Loc::L("INK 1   T 14.2/14.5G   D 0   3/3", "水墨 1   用时 14.2/14.5G   死 0   3/3")
                          : Loc::L("WORLD 1 C-1   T 08.45/8.7G   D 0", "世界 1 休闲-1   用时 08.45/8.7G   死 0"),
                    0.235f, pal.text, 8.0f, 6.0f);
        drawRawLeft(px + 14.0f, py + 65.5f, mw - 28.0f, 14.5f,
                    Loc::L("[F9] ZH/EN  ·  8 REUSABLE UI THEMES", "[F9] 中/英  ·  8 套可复用界面主题"),
                    0.205f, pal.accent, 8.0f, 6.0f);
    }

    const auto& presets = m_world.GetFontPresets();
    std::string presetLabel = "NUNITO";
    for (const auto& p : presets) {
        if (p.id == m_save.fontPreset) { presetLabel = p.label; break; }
    }
    const char* effNamesEn[4] = { "OFF", "SHADOW", "THIN", "BOLD" };
    const char* effNamesZh[4] = { "无", "阴影", "细描边", "粗描边" };
    char v1[24];
    std::snprintf(v1, sizeof(v1), "%d%%", (int)std::round(m_save.fontScale * 100.0f));
    int effIdx = std::max(0, std::min(3, m_save.fontEffect));
    char effValBuf[48];
    if (UiTheme::IsLightSkin() && effIdx > 0) {
        std::snprintf(effValBuf, sizeof(effValBuf), "%s", Loc::L("INK", "纯墨"));
    } else {
        std::snprintf(effValBuf, sizeof(effValBuf), "%s", Loc::IsZh() ? effNamesZh[effIdx] : effNamesEn[effIdx]);
    }

    const char* optLabels[7]{};
    const char* optVals[7]{};
    int r = 0;
    optLabels[r] = Loc::L("LANGUAGE / 语言", "语言 / LANGUAGE");
    optVals[r++] = Loc::IsZh() ? "简体中文" : "ENGLISH";
    if (onLauncher) {
        optLabels[r] = Loc::L("LAUNCHER THEME", "主标题主题");
        optVals[r++] = UiTheme::GetSkinName(m_save.launcherUiSkin, Loc::IsZh());
        optLabels[r] = Loc::L("CLASSIC THEME", "经典原版主题");
        optVals[r++] = UiTheme::GetSkinName(m_save.uiSkin, Loc::IsZh());
        optLabels[r] = Loc::L("CYBER-INK THEME", "赛博水墨主题");
        optVals[r++] = UiTheme::GetSkinName(m_inkSession.GetUiSkin(), Loc::IsZh());
    } else {
        optLabels[r] = inInk ? Loc::L("CYBER-INK THEME", "赛博水墨主题") : Loc::L("CLASSIC THEME", "经典原版主题");
        optVals[r++] = UiTheme::GetSkinName(inInk ? m_inkSession.GetUiSkin() : m_save.uiSkin, Loc::IsZh());
    }
    optLabels[r] = Loc::L("FONT STYLE", "字体样式");
    optVals[r++] = presetLabel.c_str();
    optLabels[r] = Loc::L("FONT SIZE", "字体大小");
    optVals[r++] = v1;
    optLabels[r] = Loc::L("OUTLINE FX", "描边效果");
    optVals[r++] = effValBuf;

    const char* actionRows[3] = {
        Loc::L("IMPORT CUSTOM FONT  (.TTF / .OTF)", "导入自定义字体  (.TTF / .OTF)"),
        onLauncher ? Loc::L("RESET DEFAULTS  (ALL 3 THEMES + NUNITO)", "恢复默认  (三端主题 + NUNITO)")
      : (inInk     ? Loc::L("RESET DEFAULTS  (CELESTE + NUNITO)", "恢复默认  (蔚蓝暮光 + NUNITO)")
                   : Loc::L("RESET DEFAULTS  (ARCADE + NUNITO)", "恢复默认  (街机蓝金 + NUNITO)")),
        Loc::L("CLOSE  [ESC / F8]", "关闭  [ESC / F8]")
    };

    for (int i = 0; i < kRows; ++i) {
        float ry = rowsTop + (float)i * rowPitch;
        bool sel = (i == m_fontCursor);
        if (sel) {
            WinPlatform::DrawGradientQuadH(px + 10.0f, ry, mw - 20.0f, rowH, pal.rowSelA, pal.rowSelB);
            WinPlatform::DrawQuad(px + 10.0f, ry + 1.0f, 2.8f, rowH - 2.0f,
                                  {pal.primary.r, pal.primary.g, pal.primary.b, 0.85f + 0.15f * pulse});
        } else {
            WinPlatform::DrawQuad(px + 14.0f, ry + rowH + 0.6f, mw - 28.0f, 0.7f, pal.line);
        }
        Color4 fg = sel ? pal.text : pal.sub;
        if (i < kOptRows) {
            const bool isThemeRow = (i >= 1 && i < (onLauncher ? 4 : 2));
            drawRawLeft(px + 14.0f, ry, 180.0f, rowH, optLabels[i], onLauncher ? 0.225f : 0.24f, fg, 4.0f, 2.0f);
            WinPlatform::DrawQuad(px + 196.0f, ry + 1.0f, 24.0f, rowH - 2.0f, pal.btnTop);
            WinPlatform::DrawQuad(px + mw - 38.0f, ry + 1.0f, 24.0f, rowH - 2.0f, pal.btnTop);
            drawRawCenter(px + 196.0f, ry + 1.0f, 24.0f, rowH - 2.0f, "<", 0.24f, sel ? pal.accent : pal.sub, 2.0f);
            drawRawCenter(px + mw - 38.0f, ry + 1.0f, 24.0f, rowH - 2.0f, ">", 0.24f, sel ? pal.accent : pal.sub, 2.0f);

            const float valAreaX = px + 222.0f;
            const float valAreaW = (px + mw - 40.0f) - valAreaX;
            WinPlatform::DrawQuad(valAreaX, ry + 1.0f, valAreaW, rowH - 2.0f, pal.well);
            drawRawCenter(valAreaX, ry + 1.0f, valAreaW, rowH - 2.0f, optVals[i], onLauncher ? 0.225f : 0.24f,
                          (i == 0 || isThemeRow) ? pal.accent : pal.gold, 4.0f);
        } else {
            const bool isReset = (i == kOptRows + 1);
            drawRawLeft(px + 14.0f, ry, mw - 28.0f, rowH, actionRows[i - kOptRows], onLauncher ? 0.225f : 0.24f,
                        isReset && sel ? pal.primary : fg, 4.0f, 4.0f);
        }
    }
}

void GameApp::SyncShaderVfxFromSave() {
    const float activeBloom = IsInkTuningContext() ? m_inkBloom : m_save.vfxBloom;
    m_world.SetShaderVfxConfig(m_save.vfxEnabled, activeBloom, m_save.vfxRetroFilter,
                               m_save.vfxDarkLight, m_save.vfxDistortion, m_save.vfxAudioReactive);
    PostFxParams fx = WinPlatform::GetPostFxParams();
    fx.masterEnabled = m_save.vfxEnabled;
    fx.bloomStrength = activeBloom;
    fx.retroFilter = m_save.vfxRetroFilter;
    fx.darkLightMode = m_save.vfxDarkLight;
    fx.distortionStrength = m_save.vfxDistortion;
    fx.audioReactiveStr = m_save.vfxAudioReactive;
    WinPlatform::SetPostFxParams(fx);
}

bool GameApp::IsInkTuningContext() const {
    return (m_screen == AppScreen::InkHub) || (m_screen == AppScreen::InkLevelEditor) || m_inkSession.IsActive();
}

int GameApp::GetActiveTuningTabCount() const {
    return IsInkTuningContext() ? 3 : 5;
}

void GameApp::SyncTuningProfile(bool forInk) {
    if (forInk == m_tuningInInkProfile) return;
    if (forInk) {
        m_classicTuning = m_world.GetTuning();
        m_inkTuning.sizeOverride = 0;
        m_inkTuning.infPowerups = false;
        m_inkTuning.bgOverride = -1;
        m_inkTuning.themeOverride = -1;
        m_inkTuning.bgmOverride = -1;
        m_inkTuning.weatherOverride = -1;
        m_world.SetTuning(m_inkTuning);
    } else {
        m_inkTuning = m_world.GetTuning();
        m_world.SetTuning(m_classicTuning);
    }
    m_tuningInInkProfile = forInk;
    SyncShaderVfxFromSave();
}

void GameApp::SetControlsModalOpen(bool open) {
    if (open) {
        m_fontModalOpen = false;
        m_tuningModalOpen = false;
        m_lastHorizDir = 0;
        m_prevRawLeft = false;
        m_prevRawRight = false;
        if (m_screen == AppScreen::LevelEditor) {
            m_editor.OnFocusLost();
        }
        if (m_screen == AppScreen::InkLevelEditor) {
            m_inkEditor.OnFocusLost();
        }
        m_mouseIdleTimer = 0.0f;
        WinPlatform::SetCursorVisible(true);
        m_controlsModal.Open();
    } else {
        m_controlsModal.Close();
    }
}

void GameApp::SetTuningModalOpen(bool open, int tab) {
    m_tuningModalOpen = open;
    const bool inkCtx = IsInkTuningContext();
    if (inkCtx) {
        if (tab >= 0 && tab < 3) m_inkTuningTab = tab;
    } else {
        if (tab >= 0 && tab < 5) m_tuningTab = tab;
    }
    if (open) {
        m_fontModalOpen = false;
        m_controlsModal.Close();
        if (inkCtx) m_inkTuningCursor = 0;
        else        m_tuningCursor = 0;
        m_lastHorizDir = 0;
        m_prevRawLeft = false;
        m_prevRawRight = false;
        if (m_screen == AppScreen::LevelEditor) {
            m_editor.OnFocusLost();
        }
        if (m_screen == AppScreen::InkLevelEditor) {
            m_inkEditor.OnFocusLost();
        }
        m_mouseIdleTimer = 0.0f;
        WinPlatform::SetCursorVisible(true);
    }
}

void GameApp::OpenTuningModal() {
    SetTuningModalOpen(true, -1);
}

void GameApp::UpdateInkTuningModal() {
    static constexpr float kGameSpeeds[] = { 0.25f, 0.40f, 0.50f, 0.65f, 0.75f, 0.85f, 1.00f, 1.15f, 1.25f, 1.50f, 2.00f };
    static constexpr int   kAirJumps[]   = { 0, 1, 2, 3, 5, 99 };
    static constexpr float kGravMuls[]   = { 0.25f, 0.40f, 0.50f, 0.65f, 0.75f, 0.85f, 1.00f, 1.20f, 1.40f, 1.75f, 2.00f };
    static constexpr int   kZoomPcts[]   = { 60, 70, 80, 90, 100, 115, 130, 150, 180 };
    static constexpr float kBloomVals[]  = { 0.00f, 0.25f, 0.55f, 0.85f, 1.20f, 1.50f };
    const int kRows = (m_inkTuningTab == 1) ? 3 : ((m_inkTuningTab == 2) ? 6 : 5);
    const float rowPitch = (m_inkTuningTab == 2) ? 23.0f : 27.0f;
    const float rowH = (m_inkTuningTab == 2) ? 20.0f : 23.0f;

    auto stepFloatArr = [](float cur, const float* arr, int n, int dir) -> float {
        int best = 0;
        float bestDiff = 999.0f;
        for (int i = 0; i < n; ++i) {
            float d = std::fabs(cur - arr[i]);
            if (d < bestDiff) { bestDiff = d; best = i; }
        }
        return arr[std::max(0, std::min(n - 1, best + dir))];
    };
    auto stepIntArr = [](int cur, const int* arr, int n, int dir) -> int {
        int best = 0;
        int bestDiff = 9999;
        for (int i = 0; i < n; ++i) {
            int d = std::abs(cur - arr[i]);
            if (d < bestDiff) { bestDiff = d; best = i; }
        }
        return arr[std::max(0, std::min(n - 1, best + dir))];
    };
    auto applyInkTuning = [&](WorldTuning t) {
        t.sizeOverride = 0;
        t.infPowerups = false;
        t.bgOverride = -1;
        t.themeOverride = -1;
        t.bgmOverride = -1;
        t.weatherOverride = -1;
        m_inkTuning = t;
        m_world.SetTuning(t);
    };

    auto stepRow = [&](int row, int dir) {
        WorldTuning t = m_world.GetTuning();
        if (m_inkTuningTab == 0) {
            if (row == 0)      t.gameSpeed = stepFloatArr(t.gameSpeed, kGameSpeeds, (int)(sizeof(kGameSpeeds) / sizeof(kGameSpeeds[0])), dir);
            else if (row == 1) t.airJumps = stepIntArr(t.airJumps, kAirJumps, (int)(sizeof(kAirJumps) / sizeof(kAirJumps[0])), dir);
            else if (row == 2) t.runSpeedMul = std::max(0.50f, std::min(2.00f, std::round((t.runSpeedMul + 0.10f * dir) * 10.0f) / 10.0f));
            else if (row == 3) t.jumpPowerMul = std::max(0.60f, std::min(1.80f, std::round((t.jumpPowerMul + 0.10f * dir) * 10.0f) / 10.0f));
            else if (row == 4) t.gravityMul = stepFloatArr(t.gravityMul, kGravMuls, (int)(sizeof(kGravMuls) / sizeof(kGravMuls[0])), dir);
            applyInkTuning(t);
        } else if (m_inkTuningTab == 1) {
            if (row == 0)      t.invincible = !t.invincible;
            else if (row == 1) t.noCooldown = !t.noCooldown;
            else if (row == 2) t.mirrorControls = !t.mirrorControls;
            applyInkTuning(t);
        } else {
            if (row == 0) {
                int curPct = (int)std::round(m_save.cameraZoom / 0.70f * 100.0f);
                int nextPct = stepIntArr(curPct, kZoomPcts, (int)(sizeof(kZoomPcts) / sizeof(kZoomPcts[0])), dir);
                ApplyCameraZoom(0.70f * ((float)nextPct / 100.0f), true, false);
            } else if (row == 1) {
                m_debugOverlay = !m_debugOverlay;
            } else if (row == 2) {
                m_save.showFps = !m_save.showFps;
                m_save.Save();
            } else if (row == 3) {
                t.showTelemetry = !t.showTelemetry;
                applyInkTuning(t);
            } else if (row == 4) {
                m_inkBloom = stepFloatArr(m_inkBloom, kBloomVals, (int)(sizeof(kBloomVals) / sizeof(kBloomVals[0])), dir);
                SyncShaderVfxFromSave();
            } else if (row == 5) {
                SetInkUiSkin((m_inkSession.GetUiSkin() + dir + UiTheme::kSkinCount) % UiTheme::kSkinCount);
            }
        }
        m_world.GetAudio().PlaySoundEffect("mouseover");
    };

    auto resetRow = [&](int row) {
        WorldTuning t = m_world.GetTuning();
        if (m_inkTuningTab == 0) {
            if (row == 0)      t.gameSpeed = 1.0f;
            else if (row == 1) t.airJumps = 1;
            else if (row == 2) t.runSpeedMul = 1.0f;
            else if (row == 3) t.jumpPowerMul = 1.0f;
            else if (row == 4) t.gravityMul = 1.0f;
            applyInkTuning(t);
        } else if (m_inkTuningTab == 1) {
            if (row == 0)      t.invincible = false;
            else if (row == 1) t.noCooldown = false;
            else if (row == 2) t.mirrorControls = false;
            applyInkTuning(t);
        } else {
            if (row == 0)      ApplyCameraZoom(0.70f, true, false);
            else if (row == 1) m_debugOverlay = false;
            else if (row == 2) { m_save.showFps = false; m_save.Save(); }
            else if (row == 3) { t.showTelemetry = false; applyInkTuning(t); }
            else if (row == 4) { m_inkBloom = 0.55f; SyncShaderVfxFromSave(); }
            else if (row == 5) { SetInkUiSkin(UiTheme::Celeste); }
        }
        m_world.GetAudio().PlaySoundEffect("mouseup");
    };

    auto resetInkAll = [&]() {
        WorldTuning def;
        applyInkTuning(def);
        ApplyCameraZoom(0.70f, true, false);
        m_debugOverlay = false;
        m_inkBloom = 0.55f;
        SyncShaderVfxFromSave();
        m_inkRenderLab.ApplyPresetUltra();
        m_inkRenderLab.SetArtStyleMode(0);
        m_world.SetInkRenderLab(m_inkRenderLab.GetSettings());
        m_world.GetAudio().PlaySoundEffect("mouseup");
        ShowActionToast(Loc::L("CYBER-INK PARAMETERS RESET", "已重置赛博水墨参数"), {0.20f, 0.96f, 1.0f, 1.0f});
    };

    auto applyPreset = [&](int p) {
        WorldTuning t;
        t.showTelemetry = m_world.GetTuning().showTelemetry;
        if (p == 0) {
            t.gameSpeed = 0.75f;
            t.airJumps = 3;
            ShowActionToast(Loc::L("PRESET: ASSIST  (0.75x / 3 JUMPS)", "预设: 辅助模式 (0.75x / 3段跳)"), {0.20f, 0.96f, 1.0f, 1.0f});
        } else if (p == 1) {
            t.gravityMul = 0.40f;
            t.airJumps = 3;
            t.jumpPowerMul = 1.20f;
            ShowActionToast(Loc::L("PRESET: MOON  (0.4x GRAV / 3 JUMPS / 1.2x JMP)", "预设: 月球引力 (0.4x重力 / 3段跳 / 1.2x跳力)"), {0.82f, 0.76f, 1.0f, 1.0f});
        } else {
            t.gameSpeed = 1.25f;
            t.runSpeedMul = 1.30f;
            t.noCooldown = true;
            ShowActionToast(Loc::L("PRESET: TURBO  (1.25x SPD / 1.3x RUN / NO CD)", "预设: 极速模式 (1.25x流速 / 1.3x移速 / 无冷却)"), {1.0f, 0.42f, 0.62f, 1.0f});
        }
        applyInkTuning(t);
        m_world.GetAudio().PlaySoundEffect("mouseup");
    };

    const auto& gp = WinPlatform::GetGamepad();
    float wheel = WinPlatform::GetMouseWheelDelta();

    if (WinPlatform::WasKeyPressed(VK_ESCAPE) || gp.backPressed) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_tuningModalOpen = false;
        return;
    }
    if (WinPlatform::WasKeyPressed('1')) { m_inkTuningTab = 0; m_inkTuningCursor = 0; m_world.GetAudio().PlaySoundEffect("mouseover"); return; }
    if (WinPlatform::WasKeyPressed('2')) { m_inkTuningTab = 1; m_inkTuningCursor = 0; m_world.GetAudio().PlaySoundEffect("mouseover"); return; }
    if (WinPlatform::WasKeyPressed('3')) { m_inkTuningTab = 2; m_inkTuningCursor = 0; m_world.GetAudio().PlaySoundEffect("mouseover"); return; }
    if (WinPlatform::WasKeyPressed(VK_TAB) || WinPlatform::WasKeyPressed('E') || gp.slowMoPressed) {
        m_inkTuningTab = (m_inkTuningTab + 1) % 3;
        m_inkTuningCursor = 0;
        m_world.GetAudio().PlaySoundEffect("mouseover");
        return;
    }
    if (WinPlatform::WasKeyPressed('Q') || gp.shieldPressed) {
        m_inkTuningTab = (m_inkTuningTab + 2) % 3;
        m_inkTuningCursor = 0;
        m_world.GetAudio().PlaySoundEffect("mouseover");
        return;
    }
    if (WinPlatform::WasKeyPressed('R') || WinPlatform::WasKeyPressed(VK_BACK)) {
        resetInkAll();
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_DELETE)) {
        if (m_inkTuningCursor < kRows) resetRow(m_inkTuningCursor);
        return;
    }
    if (m_inkTuningCursor >= kRows) m_inkTuningCursor = kRows - 1;
    if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed || wheel > 0.1f) {
        m_inkTuningCursor = (m_inkTuningCursor + kRows - 1) % kRows;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed || wheel < -0.1f) {
        m_inkTuningCursor = (m_inkTuningCursor + 1) % kRows;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed) {
        stepRow(m_inkTuningCursor, -1);
    } else if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed ||
               WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        stepRow(m_inkTuningCursor, 1);
    }

    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    bool rClicked = WinPlatform::WasMousePressed(1);
    const float mw = 462.0f, mh = 276.0f;
    const float px = (480.0f - mw) * 0.5f;
    const float py = (320.0f - mh) * 0.5f;
    const float lx = px + 8.0f;
    const float lw = 236.0f;
    const float labW = InkRenderLabPanel::kRecommendedWidth;
    const float labX = px + mw - labW - 8.0f;
    const float labY = py + 34.0f;

    if (clicked && (!PointInRect(mx, my, px, py, mw, mh) || PointInRect(mx, my, px + mw - 26.0f, py + 6.0f, 20.0f, 18.0f))) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_tuningModalOpen = false;
        return;
    }
    const int prevArtStyle = m_inkRenderLab.GetArtStyleMode();
    if (m_inkRenderLab.Update(labX, labY, labW, mx, my, clicked)) {
        m_world.SetInkRenderLab(m_inkRenderLab.GetSettings());
        m_world.GetAudio().PlaySoundEffect("mouseover");
        const int curArtStyle = m_inkRenderLab.GetArtStyleMode();
        if (curArtStyle != prevArtStyle) {
            const char* stName = RenderLabSettings::ArtStyleName(curArtStyle, Loc::IsZh());
            ShowActionToast(std::string(Loc::L("ART STYLE: ", "画风模式: ")) + stName, {0.20f, 0.96f, 1.0f, 1.0f});
        }
        return;
    }
    for (int t = 0; t < 3; ++t) {
        if (clicked && PointInRect(mx, my, lx + (float)t * 80.0f, py + 34.0f, 76.0f, 19.0f)) {
            m_inkTuningTab = t;
            m_inkTuningCursor = 0;
            m_world.GetAudio().PlaySoundEffect("mouseover");
            return;
        }
    }
    for (int i = 0; i < kRows; ++i) {
        float ry = py + 60.0f + (float)i * rowPitch;
        if (PointInRect(mx, my, lx, ry, lw, rowH)) {
            if (allowHover) m_inkTuningCursor = i;
            if (rClicked) {
                resetRow(i);
                return;
            }
            if (clicked) {
                if (PointInRect(mx, my, lx + 110.0f, ry + 1.5f, 17.0f, rowH - 3.0f)) stepRow(i, -1);
                else if (PointInRect(mx, my, lx + 191.0f, ry + 1.5f, 17.0f, rowH - 3.0f)) stepRow(i, 1);
                else if (PointInRect(mx, my, lx + 210.0f, ry + 1.5f, 26.0f, rowH - 3.0f)) resetRow(i);
                else stepRow(i, 1);
                return;
            }
        }
    }
    const float by = py + 216.0f;
    if (clicked) {
        if (PointInRect(mx, my, lx, by, 52.0f, 22.0f))                applyPreset(0);
        else if (PointInRect(mx, my, lx + 55.0f, by, 48.0f, 22.0f))   applyPreset(1);
        else if (PointInRect(mx, my, lx + 106.0f, by, 50.0f, 22.0f))  applyPreset(2);
        else if (PointInRect(mx, my, lx + 159.0f, by, 77.0f, 22.0f))  resetInkAll();
    }
}

void GameApp::DrawInkTuningModal() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float mw = 462.0f, mh = 276.0f;
    const float px = (baseW - mw) * 0.5f;
    const float py = (baseH - mh) * 0.5f;
    const float lx = px + 8.0f;
    const float lw = 236.0f;
    const float labW = InkRenderLabPanel::kRecommendedWidth;
    const float labX = px + mw - labW - 8.0f;
    const float labY = py + 34.0f;
    float drawMx = -1.0f, drawMy = -1.0f;
    WinPlatform::GetMousePos(drawMx, drawMy);
    const float pulse = 0.5f + 0.5f * std::sin(m_uiAnimTimer * 5.2f);
    const HgeFont& font = m_world.GetFont();
    const WorldTuning& t = m_world.GetTuning();

    // Bypass UiTheme::MapText so light Classic skins (e.g. Kraft Paper) never darken text on obsidian Cyber-Ink glass
    auto drawRawCenter = [&](float x, float y, float w, float h, std::string_view text,
                             float baseScale, const Color4& col, float padX = 8.0f, float padY = 2.5f) {
        float tw = 0.0f;
        float sc = FitFontScale(font, text, baseScale, std::max(4.0f, w - padX), std::max(4.0f, h - padY), &tw);
        float th = font.GetLineHeight(sc);
        font.Render(x + (w - tw) * 0.5f, y + (h - th) * 0.5f, text, sc, col);
    };
    auto drawRawLeft = [&](float x, float y, float w, float h, std::string_view text,
                           float baseScale, const Color4& col, float padL = 8.0f, float padR = 6.0f, float padY = 2.5f) {
        float sc = FitFontScale(font, text, baseScale, std::max(4.0f, w - padL - padR), std::max(4.0f, h - padY));
        float th = font.GetLineHeight(sc);
        font.Render(x + padL, y + (h - th) * 0.5f, text, sc, col);
    };

    const int inkModCount =
        (std::fabs(t.gameSpeed - 1.0f) > 0.001f ? 1 : 0) +
        (t.airJumps != 1 ? 1 : 0) +
        (std::fabs(t.runSpeedMul - 1.0f) > 0.001f ? 1 : 0) +
        (std::fabs(t.jumpPowerMul - 1.0f) > 0.001f ? 1 : 0) +
        (std::fabs(t.gravityMul - 1.0f) > 0.001f ? 1 : 0) +
        (t.invincible ? 1 : 0) +
        (t.noCooldown ? 1 : 0) +
        (t.mirrorControls ? 1 : 0) +
        (t.showTelemetry ? 1 : 0) +
        (m_debugOverlay ? 1 : 0) +
        (m_save.showFps ? 1 : 0) +
        (std::fabs(m_save.cameraZoom - 0.70f) > 0.002f ? 1 : 0) +
        (std::fabs(m_inkBloom - 0.55f) > 0.01f ? 1 : 0) +
        (m_inkRenderLab.GetSettings().CountDisabled() > 0 ? 1 : 0) +
        (m_inkRenderLab.GetArtStyleMode() != 0 ? 1 : 0);
    const bool hasGameplayMod =
        std::fabs(t.gameSpeed - 1.0f) > 0.001f ||
        t.airJumps != 1 ||
        std::fabs(t.runSpeedMul - 1.0f) > 0.001f ||
        std::fabs(t.jumpPowerMul - 1.0f) > 0.001f ||
        std::fabs(t.gravityMul - 1.0f) > 0.001f ||
        t.invincible || t.noCooldown || t.mirrorControls;

    const UiTheme::SkinPalette& pal = UiTheme::GetPalette(m_inkSession.GetUiSkin());
    const Color4 borderCol = hasGameplayMod ? Color4{pal.primary.r, pal.primary.g, pal.primary.b, 0.72f}
                                            : pal.border;

    WinPlatform::SetOrthoProjection(baseW, baseH);
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, pal.scrim);

    // Theme-matched Cyber-Ink Tuning modal
    WinPlatform::DrawQuad(px + 3.0f, py + 4.5f, mw, mh, pal.shadow);
    WinPlatform::DrawQuad(px, py, mw, mh, borderCol);
    WinPlatform::DrawGradientQuad(px + 1.0f, py + 1.0f, mw - 2.0f, mh - 2.0f, pal.panelTop, pal.panelBot);
    WinPlatform::DrawQuad(px + 1.0f, py + 1.0f, mw - 2.0f, 1.5f, {pal.text.r, pal.text.g, pal.text.b, pal.isLight ? 0.08f : 0.16f});
    WinPlatform::DrawQuad(px + 10.0f, py + 29.5f, mw - 20.0f, 1.0f, pal.line);

    drawRawLeft(px, py, mw - 188.0f, 30.0f,
                Loc::L("CYBER-INK CONTROL PANEL", "赛博水墨控制面板"),
                0.29f, pal.text, 12.0f, 4.0f, 3.0f);

    char statusTxt[48];
    Color4 stBg, stDot, stFg;
    if (hasGameplayMod) {
        std::snprintf(statusTxt, sizeof(statusTxt), Loc::L("MODIFIED (%d) [SANDBOX]", "已修改 (%d) [沙盒]"), inkModCount);
        stBg = {pal.primary.r, pal.primary.g, pal.primary.b, pal.isLight ? 0.14f : 0.24f}; stDot = pal.primary; stFg = pal.primary;
    } else if (inkModCount > 0) {
        std::snprintf(statusTxt, sizeof(statusTxt), Loc::L("DEBUG (%d) [RANKED]", "调试 (%d) [计分]"), inkModCount);
        stBg = {pal.accent.r, pal.accent.g, pal.accent.b, pal.isLight ? 0.14f : 0.22f}; stDot = pal.accent; stFg = pal.accent;
    } else {
        std::snprintf(statusTxt, sizeof(statusTxt), "%s", Loc::L("DEFAULT [RANKED]", "默认参数 [计分]"));
        stBg = {pal.gold.r, pal.gold.g, pal.gold.b, pal.isLight ? 0.16f : 0.20f}; stDot = pal.gold; stFg = pal.gold;
    }
    const float stX = px + mw - 182.0f;
    WinPlatform::DrawQuad(stX, py + 6.5f, 150.0f, 17.0f, stBg);
    WinPlatform::DrawQuad(stX, py + 6.5f, 2.5f, 17.0f, stDot);
    drawRawCenter(stX + 2.0f, py + 6.5f, 148.0f, 17.0f, statusTxt, 0.22f, stFg, 6.0f, 2.0f);

    WinPlatform::DrawQuad(px + mw - 26.0f, py + 6.5f, 20.0f, 17.0f, pal.primary);
    drawRawCenter(px + mw - 26.0f, py + 6.5f, 20.0f, 17.0f, "X", 0.24f, pal.primaryText, 2.0f, 1.5f);

    // 3 Clean Segmented Tabs in left column (236px) with accent underline
    const char* tabNames[3] = {
        Loc::L("1.PHYS",    "1.物理"),
        Loc::L("2.ASSIST",  "2.辅助"),
        Loc::L("3.DISPLAY", "3.显示")
    };
    for (int i = 0; i < 3; ++i) {
        float tx = lx + (float)i * 80.0f;
        bool act = (i == m_inkTuningTab);
        if (act) {
            WinPlatform::DrawQuad(tx, py + 34.0f, 76.0f, 19.0f, pal.rowSelA);
            WinPlatform::DrawQuad(tx, py + 51.0f, 76.0f, 2.0f, pal.accent);
        }
        drawRawCenter(tx, py + 34.0f, 76.0f, 19.0f, tabNames[i], 0.21f,
                      act ? pal.text : pal.sub, 4.0f, 2.0f);
    }
    WinPlatform::DrawQuad(lx, py + 54.5f, lw, 1.0f, pal.line);

    const int rowCount = (m_inkTuningTab == 1) ? 3 : ((m_inkTuningTab == 2) ? 6 : 5);
    const float rowPitch = (m_inkTuningTab == 2) ? 23.0f : 27.0f;
    const float rowH = (m_inkTuningTab == 2) ? 20.0f : 23.0f;
    const char* labels[6]{};
    char vals[6][48]{};
    bool modified[6]{};

    if (m_inkTuningTab == 0) {
        labels[0] = Loc::L("GAME SPEED", "全局速度");
        std::snprintf(vals[0], sizeof(vals[0]), "%.2fx", t.gameSpeed);
        modified[0] = (std::fabs(t.gameSpeed - 1.0f) > 0.001f);

        labels[1] = Loc::L("AIR JUMPS", "空中跳跃次数");
        if (t.airJumps >= 99)      std::snprintf(vals[1], sizeof(vals[1]), "%s", Loc::L("INF", "无限"));
        else if (t.airJumps == 0)  std::snprintf(vals[1], sizeof(vals[1]), "%s", Loc::L("0 (NONE)", "0 (无二段)"));
        else if (t.airJumps == 1)  std::snprintf(vals[1], sizeof(vals[1]), "%s", Loc::L("1 (DEF)", "1 (默认)"));
        else                       std::snprintf(vals[1], sizeof(vals[1]), "%d", t.airJumps);
        modified[1] = (t.airJumps != 1);

        labels[2] = Loc::L("RUN SPEED", "移动速度");
        std::snprintf(vals[2], sizeof(vals[2]), "%.2fx", t.runSpeedMul);
        modified[2] = (std::fabs(t.runSpeedMul - 1.0f) > 0.001f);

        labels[3] = Loc::L("JUMP POWER", "跳跃力度");
        std::snprintf(vals[3], sizeof(vals[3]), "%.2fx", t.jumpPowerMul);
        modified[3] = (std::fabs(t.jumpPowerMul - 1.0f) > 0.001f);

        labels[4] = Loc::L("GRAVITY", "重力倍率");
        std::snprintf(vals[4], sizeof(vals[4]), "%.2fx", t.gravityMul);
        modified[4] = (std::fabs(t.gravityMul - 1.0f) > 0.001f);
    } else if (m_inkTuningTab == 1) {
        labels[0] = Loc::L("INVINCIBLE (GOD)", "无敌模式 (防坠)");
        std::snprintf(vals[0], sizeof(vals[0]), "%s", t.invincible ? Loc::L("ON", "开") : Loc::L("OFF", "关"));
        modified[0] = t.invincible;

        labels[1] = Loc::L("NO DASH/SLASH CD", "瞬闪挥斩无冷却");
        std::snprintf(vals[1], sizeof(vals[1]), "%s", t.noCooldown ? Loc::L("ON", "开") : Loc::L("OFF", "关"));
        modified[1] = t.noCooldown;

        labels[2] = Loc::L("MIRROR CONTROLS", "镜像反转操作");
        std::snprintf(vals[2], sizeof(vals[2]), "%s", t.mirrorControls ? Loc::L("ON", "开") : Loc::L("OFF", "关"));
        modified[2] = t.mirrorControls;
    } else {
        labels[0] = Loc::L("CAMERA ZOOM", "视角缩放");
        std::snprintf(vals[0], sizeof(vals[0]), "%d%% (%.2fx)", (int)std::round(m_save.cameraZoom / 0.70f * 100.0f), m_save.cameraZoom);
        modified[0] = (std::fabs(m_save.cameraZoom - 0.70f) > 0.002f);

        labels[1] = Loc::L("HITBOXES [F1]", "碰撞盒 [F1]");
        std::snprintf(vals[1], sizeof(vals[1]), "%s", m_debugOverlay ? Loc::L("ON", "开") : Loc::L("OFF", "关"));
        modified[1] = m_debugOverlay;

        labels[2] = Loc::L("FPS / HZ HUD", "帧率显示");
        std::snprintf(vals[2], sizeof(vals[2]), "%s", m_save.showFps ? Loc::L("ON", "开") : Loc::L("OFF", "关"));
        modified[2] = m_save.showFps;

        labels[3] = Loc::L("TELEMETRY HUD", "遥测信息栏");
        std::snprintf(vals[3], sizeof(vals[3]), "%s", t.showTelemetry ? Loc::L("ON", "开") : Loc::L("OFF", "关"));
        modified[3] = t.showTelemetry;

        labels[4] = Loc::L("HDR BLOOM", "泛光强度");
        if (std::fabs(m_inkBloom - 0.55f) < 0.01f) std::snprintf(vals[4], sizeof(vals[4]), "%s", Loc::L("55% (DEF)", "55% (默认)"));
        else std::snprintf(vals[4], sizeof(vals[4]), "%.0f%%", m_inkBloom * 100.0f);
        modified[4] = (std::fabs(m_inkBloom - 0.55f) > 0.01f);

        labels[5] = Loc::L("UI THEME", "赛博水墨主题");
        std::snprintf(vals[5], sizeof(vals[5]), "%s", UiTheme::GetSkinName(m_inkSession.GetUiSkin(), Loc::IsZh()));
        modified[5] = (m_inkSession.GetUiSkin() != UiTheme::Celeste);
    }

    for (int i = 0; i < rowCount; ++i) {
        float ry = py + 60.0f + (float)i * rowPitch;
        float bh = rowH - 3.0f;
        bool sel = (i == m_inkTuningCursor);
        bool mod = modified[i];
        if (sel) {
            WinPlatform::DrawGradientQuadH(lx, ry, lw, rowH, pal.rowSelA, pal.rowSelB);
            WinPlatform::DrawQuad(lx, ry + 1.5f, 2.4f, rowH - 3.0f,
                                  {pal.primary.r, pal.primary.g, pal.primary.b, 0.85f + 0.15f * pulse});
        }
        WinPlatform::DrawQuad(lx + 2.0f, ry + rowH + 0.8f, lw - 4.0f, 0.8f, pal.line);
        if (mod) {
            WinPlatform::DrawQuad(lx + 4.5f, ry + rowH * 0.5f - 1.8f, 3.6f, 3.6f, pal.accent);
        }
        drawRawLeft(lx + 4.0f, ry, 104.0f, rowH, labels[i], (m_inkTuningTab == 2) ? 0.205f : 0.22f,
                    sel ? pal.text : pal.sub,
                    mod ? 7.0f : 3.0f, 2.0f, 1.5f);

        const Color4 arrBg = sel ? pal.btnTop : pal.btnBot;
        WinPlatform::DrawQuad(lx + 110.0f, ry + 1.5f, 17.0f, bh, arrBg);
        WinPlatform::DrawQuad(lx + 191.0f, ry + 1.5f, 17.0f, bh, arrBg);
        drawRawCenter(lx + 110.0f, ry + 1.5f, 17.0f, bh, "<", 0.21f, sel ? pal.accent : pal.sub, 1.0f, 1.0f);
        drawRawCenter(lx + 191.0f, ry + 1.5f, 17.0f, bh, ">", 0.21f, sel ? pal.accent : pal.sub, 1.0f, 1.0f);

        WinPlatform::DrawQuad(lx + 129.0f, ry + 1.5f, 60.0f, bh, pal.well);
        if (mod) {
            WinPlatform::DrawQuad(lx + 129.0f, ry + 1.5f + bh - 1.5f, 60.0f, 1.5f, pal.accent);
        }
        drawRawCenter(lx + 129.0f, ry + 1.5f, 60.0f, bh, vals[i], (m_inkTuningTab == 2) ? 0.20f : 0.215f,
                      mod ? pal.accent : pal.text, 4.0f, 1.5f);

        WinPlatform::DrawQuad(lx + 210.0f, ry + 1.5f, 26.0f, bh,
                              mod ? Color4{pal.primary.r, pal.primary.g, pal.primary.b, pal.isLight ? 0.14f : 0.18f} : pal.line);
        drawRawCenter(lx + 210.0f, ry + 1.5f, 26.0f, bh, Loc::L("RST", "重置"), 0.185f,
                      mod ? pal.text : pal.sub, 2.0f, 1.5f);
    }

    if (m_inkTuningTab == 1) {
        const float ny = py + 60.0f + 3.0f * rowPitch + 12.0f;
        drawRawCenter(lx, ny, lw, 16.0f,
                      Loc::L("CYBER-INK ISOLATED PROFILE",
                             "赛博水墨独立参数配置"),
                      0.19f, pal.sub, 4.0f, 1.5f);
    }

    const float by = py + 216.0f;
    auto drawBottomBtn = [&](float x, float w, const char* lbl, const Color4& brdC, const Color4& fillC, const Color4& txtC) {
        WinPlatform::DrawQuad(x, by + 1.5f, w, 22.0f, pal.shadow);
        WinPlatform::DrawQuad(x, by, w, 22.0f, brdC);
        WinPlatform::DrawQuad(x + 1.0f, by + 1.0f, w - 2.0f, 20.0f, fillC);
        drawRawCenter(x, by, w, 22.0f, lbl, 0.21f, txtC, 4.0f, 2.0f);
    };
    drawBottomBtn(lx, 52.0f, Loc::L("ASSIST", "辅助"),
                  {pal.accent.r, pal.accent.g, pal.accent.b, 0.72f}, pal.btnTop, pal.accent);
    drawBottomBtn(lx + 55.0f, 48.0f, Loc::L("MOON", "月球"),
                  pal.border, pal.btnTop, pal.text);
    drawBottomBtn(lx + 106.0f, 50.0f, Loc::L("TURBO", "极速"),
                  {pal.gold.r, pal.gold.g, pal.gold.b, 0.72f}, pal.btnTop, pal.gold);
    drawBottomBtn(lx + 159.0f, 77.0f, Loc::L("RESET [R]", "重置 [R]"),
                  inkModCount > 0 ? pal.primary : pal.border,
                  inkModCount > 0 ? pal.primary : pal.btnBot,
                  inkModCount > 0 ? pal.primaryText : pal.sub);

    // Right column: Cyber-Ink F5 Render Lab & Live Telemetry Widget (205 x 206)
    AudioTelemetry audioInfo{};
    audioInfo.overlayGain   = m_world.GetAudio().GetMusicOverlayGain();
    audioInfo.beatPulse     = m_world.GetAudioBassLevel();
    audioInfo.surfaceLabel  = AudioTelemetry::SurfaceLabelFromKind(m_world.GetInkSurfaceKind());
    audioInfo.bgmTrackName  = m_world.GetAudio().GetCurrentMusic().c_str();
    audioInfo.lowPassAmount = m_world.GetAudio().GetLowPassAmount();
    audioInfo.reverbAmount  = m_world.GetAudio().GetReverbAmount();
    audioInfo.customBgm     = m_world.GetAudio().IsPlayingCustomMusic();
    m_inkRenderLab.Draw(font, labX, labY, labW, drawMx, drawMy, audioInfo, m_inkSession.GetUiSkin());

    WinPlatform::DrawQuad(px + 8.0f, py + 243.5f, mw - 16.0f, 1.0f, pal.line);
    const char* h1 = Loc::L("UP/DN: ROW  ·  LEFT/RT: TUNE  ·  TAB/1-3: TAB  ·  CLICK RENDER LAB TOGGLES",
                            "上下: 选行  ·  左右: 调整  ·  TAB/1-3: 切页  ·  点击右侧渲染实验室开关");
    const char* h2 = Loc::L("R: RESET INK DEFAULTS  ·  ESC / F5 / F6: CLOSE",
                            "R: 重置赛博水墨参数与渲染预设  ·  ESC / F5 / F6: 关闭面板");
    drawRawCenter(px + 8.0f, py + 246.0f, mw - 16.0f, 12.0f, h1, 0.19f, pal.sub, 8.0f, 1.0f);
    drawRawCenter(px + 8.0f, py + 258.5f, mw - 16.0f, 12.0f, h2, 0.19f, pal.gold, 8.0f, 1.0f);
}

void GameApp::UpdateTuningModal() {
    if (IsInkTuningContext()) { UpdateInkTuningModal(); return; }
    static constexpr float kGameSpeeds[] = { 0.25f, 0.40f, 0.50f, 0.65f, 0.75f, 0.85f, 1.00f, 1.15f, 1.25f, 1.50f, 2.00f };
    static constexpr int   kAirJumps[]   = { 0, 1, 2, 3, 5, 99 };
    static constexpr float kGravMuls[]   = { 0.25f, 0.40f, 0.50f, 0.65f, 0.75f, 0.85f, 1.00f, 1.20f, 1.40f, 1.75f, 2.00f };
    static constexpr int   kZoomPcts[]   = { 60, 70, 80, 90, 100, 115, 130, 150, 180 };
    static constexpr float kBloomVals[]  = { 0.00f, 0.25f, 0.55f, 0.85f, 1.20f, 1.50f };
    static constexpr float kDistVals[]   = { 0.00f, 0.50f, 1.00f, 1.50f };
    static constexpr float kReactVals[]  = { 0.00f, 0.40f, 0.80f, 1.20f, 1.50f };
    const bool inEditor = (m_screen == AppScreen::LevelEditor);
    const int kRows = (m_tuningTab == 3) ? 4 : ((m_tuningTab == 4) ? 6 : 5);
    const float rowPitch = (m_tuningTab == 4) ? 23.5f : 28.0f;
    const float rowH     = (m_tuningTab == 4) ? 20.5f : 24.0f;

    auto stepFloatArr = [](float cur, const float* arr, int n, int dir) -> float {
        int best = 0;
        float bestDiff = 999.0f;
        for (int i = 0; i < n; ++i) {
            float d = std::fabs(cur - arr[i]);
            if (d < bestDiff) { bestDiff = d; best = i; }
        }
        int ni = std::max(0, std::min(n - 1, best + dir));
        return arr[ni];
    };
    auto stepIntArr = [](int cur, const int* arr, int n, int dir) -> int {
        int best = 0;
        int bestDiff = 9999;
        for (int i = 0; i < n; ++i) {
            int d = std::abs(cur - arr[i]);
            if (d < bestDiff) { bestDiff = d; best = i; }
        }
        int ni = std::max(0, std::min(n - 1, best + dir));
        return arr[ni];
    };
    auto stepOpt = [](int cur, int count, int dir) -> int {
        int span = count + 1; // -1 .. count-1
        int z = cur + 1;
        z = (z + dir % span + span) % span;
        return z - 1;
    };

    auto applyTuning = [&](const WorldTuning& t) {
        m_classicTuning = t;
        m_world.SetTuning(t);
        if (m_rushActive && m_world.GetTuning().HasGameplayModifiers()) {
            AbortWorldRush();
            ShowActionToast(Loc::L("WORLD RUSH ENDED (SANDBOX MODIFIER ACTIVE)", "连战已终止 (已开启沙盒参数)"), {1.0f, 0.62f, 0.30f, 1.0f});
        }
    };

    auto stepRow = [&](int row, int dir) {
        WorldTuning t = m_world.GetTuning();
        if (m_tuningTab == 0) {
            if (row == 0)      t.gameSpeed = stepFloatArr(t.gameSpeed, kGameSpeeds, (int)(sizeof(kGameSpeeds) / sizeof(kGameSpeeds[0])), dir);
            else if (row == 1) t.airJumps = stepIntArr(t.airJumps, kAirJumps, (int)(sizeof(kAirJumps) / sizeof(kAirJumps[0])), dir);
            else if (row == 2) t.runSpeedMul = std::max(0.50f, std::min(2.00f, std::round((t.runSpeedMul + 0.10f * dir) * 10.0f) / 10.0f));
            else if (row == 3) t.jumpPowerMul = std::max(0.60f, std::min(1.80f, std::round((t.jumpPowerMul + 0.10f * dir) * 10.0f) / 10.0f));
            else if (row == 4) t.gravityMul = stepFloatArr(t.gravityMul, kGravMuls, (int)(sizeof(kGravMuls) / sizeof(kGravMuls[0])), dir);
            applyTuning(t);
        } else if (m_tuningTab == 1) {
            if (row == 0)      t.invincible = !t.invincible;
            else if (row == 1) t.noCooldown = !t.noCooldown;
            else if (row == 2) t.sizeOverride = (t.sizeOverride + dir + 4) % 4;
            else if (row == 3) t.mirrorControls = !t.mirrorControls;
            else if (row == 4) t.infPowerups = !t.infPowerups;
            applyTuning(t);
        } else if (m_tuningTab == 2) {
            if (row == 0) {
                int curPct = (int)std::round(m_save.cameraZoom / 0.70f * 100.0f);
                int nextPct = stepIntArr(curPct, kZoomPcts, (int)(sizeof(kZoomPcts) / sizeof(kZoomPcts[0])), dir);
                ApplyCameraZoom(0.70f * ((float)nextPct / 100.0f), true, false);
            } else if (row == 1) {
                m_debugOverlay = !m_debugOverlay;
            } else if (row == 2) {
                m_save.showFps = !m_save.showFps;
                m_save.Save();
            } else if (row == 3) {
                t.showTelemetry = !t.showTelemetry;
                applyTuning(t);
            } else if (row == 4) {
                int nh = (m_world.GetCharacter() + dir + 8) % 8;
                m_world.SetCharacter(nh);
            }
        } else if (m_tuningTab == 3) {
            if (row == 0) {
                if (inEditor) {
                    int curIdx = ThemeCatalog::FindBgCatalogIndexById(m_editor.GetCurrentBgId());
                    int nextIdx = (curIdx + dir + ThemeCatalog::kBgCount) % ThemeCatalog::kBgCount;
                    m_editor.ApplyBackgroundById(ThemeCatalog::GetBgCatalogEntry(nextIdx).bgId, m_world.GetAtlases());
                } else {
                    t.bgOverride = stepOpt(t.bgOverride, ThemeCatalog::kBgCount, dir);
                    applyTuning(t);
                }
            } else if (row == 1) {
                if (inEditor) {
                    m_editor.SetWorldTilesetOnly(m_editor.GetThemeIndex() + dir, m_world.GetAtlases());
                } else {
                    t.themeOverride = stepOpt(t.themeOverride, ThemeCatalog::kThemeCount, dir);
                    applyTuning(t);
                    SyncMusicForCurrentState();
                }
            } else if (row == 2) {
                m_inGameBgmTrackIdx = -1;
                t.bgmOverride = stepOpt(t.bgmOverride, ThemeCatalog::kBgmCount, dir);
                applyTuning(t);
                SyncMusicForCurrentState();
            } else if (row == 3) {
                t.weatherOverride = stepOpt(t.weatherOverride, 7, dir);
                applyTuning(t);
            }
        } else {
            if (row == 0)      m_save.vfxEnabled = !m_save.vfxEnabled;
            else if (row == 1) m_save.vfxBloom = stepFloatArr(m_save.vfxBloom, kBloomVals, (int)(sizeof(kBloomVals) / sizeof(kBloomVals[0])), dir);
            else if (row == 2) m_save.vfxRetroFilter = (m_save.vfxRetroFilter + dir + 9) % 9;
            else if (row == 3) m_save.vfxDarkLight = (m_save.vfxDarkLight + dir + 4) % 4;
            else if (row == 4) m_save.vfxDistortion = stepFloatArr(m_save.vfxDistortion, kDistVals, (int)(sizeof(kDistVals) / sizeof(kDistVals[0])), dir);
            else if (row == 5) m_save.vfxAudioReactive = stepFloatArr(m_save.vfxAudioReactive, kReactVals, (int)(sizeof(kReactVals) / sizeof(kReactVals[0])), dir);
            SyncShaderVfxFromSave();
            m_save.Save();
        }
        m_world.GetAudio().PlaySoundEffect("mouseover");
    };

    auto resetRow = [&](int row) {
        WorldTuning t = m_world.GetTuning();
        if (m_tuningTab == 0) {
            if (row == 0)      t.gameSpeed = 1.0f;
            else if (row == 1) t.airJumps = 1;
            else if (row == 2) t.runSpeedMul = 1.0f;
            else if (row == 3) t.jumpPowerMul = 1.0f;
            else if (row == 4) t.gravityMul = 1.0f;
            applyTuning(t);
        } else if (m_tuningTab == 1) {
            if (row == 0)      t.invincible = false;
            else if (row == 1) t.noCooldown = false;
            else if (row == 2) t.sizeOverride = 0;
            else if (row == 3) t.mirrorControls = false;
            else if (row == 4) t.infPowerups = false;
            applyTuning(t);
        } else if (m_tuningTab == 2) {
            if (row == 0) {
                ApplyCameraZoom(0.70f, true, false);
            } else if (row == 1) {
                m_debugOverlay = false;
            } else if (row == 2) {
                m_save.showFps = false;
                m_save.Save();
            } else if (row == 3) {
                t.showTelemetry = false;
                applyTuning(t);
            } else if (row == 4) {
                m_world.SetCharacter(m_save.selectedCharacter);
            }
        } else if (m_tuningTab == 3) {
            if (row == 0) {
                if (inEditor) m_editor.ApplyBackgroundById(10, m_world.GetAtlases());
                else { t.bgOverride = -1; applyTuning(t); }
            } else if (row == 1) {
                if (inEditor) m_editor.SetCanvasSkinEnabled(false, m_world.GetAtlases());
                else { t.themeOverride = -1; applyTuning(t); SyncMusicForCurrentState(); }
            } else if (row == 2) {
                m_inGameBgmTrackIdx = -1;
                t.bgmOverride = -1;
                applyTuning(t);
                SyncMusicForCurrentState();
            } else if (row == 3) {
                t.weatherOverride = -1;
                applyTuning(t);
            }
        } else {
            if (row == 0)      m_save.vfxEnabled = true;
            else if (row == 1) m_save.vfxBloom = 0.55f;
            else if (row == 2) m_save.vfxRetroFilter = 0;
            else if (row == 3) m_save.vfxDarkLight = 0;
            else if (row == 4) m_save.vfxDistortion = 1.0f;
            else if (row == 5) m_save.vfxAudioReactive = 0.80f;
            SyncShaderVfxFromSave();
            m_save.Save();
        }
        m_world.GetAudio().PlaySoundEffect("mouseup");
    };

    auto resetAll = [&]() {
        m_inGameBgmTrackIdx = -1;
        m_classicTuning.ResetDefaults();
        m_world.ResetTuning();
        ApplyCameraZoom(0.70f, true, false);
        m_debugOverlay = false;
        m_save.vfxEnabled = true;
        m_save.vfxBloom = 0.55f;
        m_save.vfxRetroFilter = 0;
        m_save.vfxDarkLight = 0;
        m_save.vfxDistortion = 1.0f;
        m_save.vfxAudioReactive = 0.80f;
        SyncShaderVfxFromSave();
        m_save.Save();
        m_world.SetCharacter(m_save.selectedCharacter);
        SyncMusicForCurrentState();
        m_world.GetAudio().PlaySoundEffect("mouseup");
        ShowActionToast(Loc::L("ALL PARAMETERS RESET TO DEFAULT", "已重置所有参数为默认值"), {0.42f, 1.0f, 0.58f, 1.0f});
    };

    auto applyPreset = [&](int p) {
        WorldTuning prev = m_world.GetTuning();
        WorldTuning t;
        t.showTelemetry = prev.showTelemetry;
        t.bgOverride = prev.bgOverride;
        t.themeOverride = prev.themeOverride;
        t.bgmOverride = prev.bgmOverride;
        t.weatherOverride = prev.weatherOverride;
        if (p == 0) {
            t.gameSpeed = 0.75f;
            t.airJumps = 3;
            t.infPowerups = true;
            ShowActionToast(Loc::L("PRESET: ASSIST  (0.75x / 3 JUMPS / INF PU)", "预设: 辅助模式 (0.75x / 3段跳 / 无限道具)"), {0.42f, 0.96f, 1.0f, 1.0f});
        } else if (p == 1) {
            t.gravityMul = 0.40f;
            t.airJumps = 3;
            t.jumpPowerMul = 1.20f;
            ShowActionToast(Loc::L("PRESET: MOON  (0.4x GRAV / 3 JUMPS / 1.2x JMP)", "预设: 月球引力 (0.4x重力 / 3段跳 / 1.2x跳力)"), {0.82f, 0.76f, 1.0f, 1.0f});
        } else {
            t.gameSpeed = 1.25f;
            t.runSpeedMul = 1.30f;
            t.noCooldown = true;
            ShowActionToast(Loc::L("PRESET: TURBO  (1.25x SPD / 1.3x RUN / NO CD)", "预设: 极速模式 (1.25x流速 / 1.3x移速 / 无冷却)"), {1.0f, 0.80f, 0.30f, 1.0f});
        }
        applyTuning(t);
        m_world.GetAudio().PlaySoundEffect("mouseup");
    };

    const auto& gp = WinPlatform::GetGamepad();
    float wheel = WinPlatform::GetMouseWheelDelta();

    if (WinPlatform::WasKeyPressed(VK_ESCAPE) || gp.backPressed) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_tuningModalOpen = false;
        return;
    }
    if (WinPlatform::WasKeyPressed('1')) { m_tuningTab = 0; m_tuningCursor = 0; m_world.GetAudio().PlaySoundEffect("mouseover"); return; }
    if (WinPlatform::WasKeyPressed('2')) { m_tuningTab = 1; m_tuningCursor = 0; m_world.GetAudio().PlaySoundEffect("mouseover"); return; }
    if (WinPlatform::WasKeyPressed('3')) { m_tuningTab = 2; m_tuningCursor = 0; m_world.GetAudio().PlaySoundEffect("mouseover"); return; }
    if (WinPlatform::WasKeyPressed('4')) { m_tuningTab = 3; m_tuningCursor = 0; m_world.GetAudio().PlaySoundEffect("mouseover"); return; }
    if (WinPlatform::WasKeyPressed('5')) { m_tuningTab = 4; m_tuningCursor = 0; m_world.GetAudio().PlaySoundEffect("mouseover"); return; }
    if (WinPlatform::WasKeyPressed(VK_TAB) || WinPlatform::WasKeyPressed('E') || gp.slowMoPressed) {
        m_tuningTab = (m_tuningTab + 1) % 5;
        m_tuningCursor = 0;
        m_world.GetAudio().PlaySoundEffect("mouseover");
        return;
    }
    if (WinPlatform::WasKeyPressed('Q') || gp.shieldPressed) {
        m_tuningTab = (m_tuningTab + 4) % 5;
        m_tuningCursor = 0;
        m_world.GetAudio().PlaySoundEffect("mouseover");
        return;
    }
    if (WinPlatform::WasKeyPressed('R') || WinPlatform::WasKeyPressed(VK_BACK)) {
        resetAll();
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_DELETE)) {
        if (m_tuningCursor < kRows) resetRow(m_tuningCursor);
        return;
    }
    if (m_tuningCursor >= kRows) m_tuningCursor = kRows - 1;
    if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed || wheel > 0.1f) {
        m_tuningCursor = (m_tuningCursor + kRows - 1) % kRows;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed || wheel < -0.1f) {
        m_tuningCursor = (m_tuningCursor + 1) % kRows;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') || gp.leftPressed) {
        stepRow(m_tuningCursor, -1);
    } else if (WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.rightPressed) {
        stepRow(m_tuningCursor, 1);
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        stepRow(m_tuningCursor, 1);
    }

    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    bool rClicked = WinPlatform::WasMousePressed(1);
    const float mw = 436.0f, mh = 274.0f;
    const float px = (480.0f - mw) * 0.5f;
    const float py = (320.0f - mh) * 0.5f;

    if (clicked && !PointInRect(mx, my, px, py, mw, mh)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_tuningModalOpen = false;
        return;
    }
    if (clicked && PointInRect(mx, my, px + mw - 26.0f, py + 6.0f, 20.0f, 18.0f)) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        m_tuningModalOpen = false;
        return;
    }
    for (int t = 0; t < 5; ++t) {
        if (clicked && PointInRect(mx, my, px + 10.0f + t * 84.0f, py + 35.0f, 80.0f, 20.0f)) {
            m_tuningTab = t;
            m_tuningCursor = 0;
            m_world.GetAudio().PlaySoundEffect("mouseover");
            return;
        }
    }
    for (int i = 0; i < kRows; ++i) {
        float ry = py + 62.0f + i * rowPitch;
        if (PointInRect(mx, my, px + 10.0f, ry, 416.0f, rowH)) {
            if (allowHover) m_tuningCursor = i;
            if (rClicked) {
                resetRow(i);
                return;
            }
            if (clicked) {
                if (PointInRect(mx, my, px + 224.0f, ry + 1.5f, 24.0f, rowH - 3.0f)) stepRow(i, -1);
                else if (PointInRect(mx, my, px + 356.0f, ry + 1.5f, 24.0f, rowH - 3.0f)) stepRow(i, 1);
                else if (PointInRect(mx, my, px + 384.0f, ry + 1.5f, 38.0f, rowH - 3.0f)) resetRow(i);
                else stepRow(i, 1);
                return;
            }
        }
    }
    // Live Preview Strip click shortcuts on Tab 4 (Row 4)
    if (m_tuningTab == 3 && clicked) {
        float ry = py + 62.0f + 4 * 28.0f;
        if (PointInRect(mx, my, px + 78.0f, ry + 2.0f, 54.0f, 20.0f)) {
            stepRow(0, 1);
            return;
        }
        if (PointInRect(mx, my, px + 138.0f, ry + 2.0f, 224.0f, 20.0f)) {
            stepRow(1, 1);
            return;
        }
    }
    const float by = py + 207.0f;
    if (clicked) {
        if (PointInRect(mx, my, px + 10.0f, by, 86.0f, 24.0f))       applyPreset(0);
        else if (PointInRect(mx, my, px + 100.0f, by, 84.0f, 24.0f)) applyPreset(1);
        else if (PointInRect(mx, my, px + 188.0f, by, 84.0f, 24.0f)) applyPreset(2);
        else if (PointInRect(mx, my, px + 280.0f, by, 146.0f, 24.0f)) resetAll();
    }
}

void GameApp::DrawTuningModal() {
    if (IsInkTuningContext()) { DrawInkTuningModal(); return; }
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float mw = 436.0f, mh = 274.0f;
    const float px = (baseW - mw) * 0.5f;
    const float py = (baseH - mh) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_uiAnimTimer * 5.2f);
    const HgeFont& font = m_world.GetFont();
    const WorldTuning& t = m_world.GetTuning();

    const int vfxModCount = (!m_save.vfxEnabled ? 1 : 0) +
                            (std::fabs(m_save.vfxBloom - 0.55f) > 0.01f ? 1 : 0) +
                            (m_save.vfxRetroFilter != 0 ? 1 : 0) +
                            (m_save.vfxDarkLight != 0 ? 1 : 0) +
                            (std::fabs(m_save.vfxDistortion - 1.0f) > 0.01f ? 1 : 0) +
                            (std::fabs(m_save.vfxAudioReactive - 0.80f) > 0.01f ? 1 : 0);
    const int modTotal = t.CountModified() + (m_debugOverlay ? 1 : 0) + (m_save.showFps ? 1 : 0) +
                         (std::fabs(m_save.cameraZoom - 0.70f) > 0.002f ? 1 : 0) +
                         (m_world.GetCharacter() != m_save.selectedCharacter ? 1 : 0) + vfxModCount;
    const bool hasGameplayMod = t.HasGameplayModifiers();
    const Color4 borderCol = hasGameplayMod ? Color4{1.0f, 0.72f, 0.24f, 0.96f}
                                            : Color4{0.38f, 0.84f, 1.0f, 0.95f};

    WinPlatform::SetOrthoProjection(baseW, baseH);
    WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, baseH,
                                  {0.01f, 0.02f, 0.06f, 0.72f}, {0.0f, 0.0f, 0.02f, 0.80f});
    DrawArcadePanel(px, py, mw, mh,
                    {0.07f, 0.12f, 0.22f, 0.98f}, {0.04f, 0.07f, 0.14f, 0.99f},
                    borderCol, 4.5f, true);
    WinPlatform::DrawGradientQuad(px, py, mw, 30.0f,
                                  UiTheme::MapSurface({0.12f, 0.22f, 0.38f, 0.98f}), UiTheme::MapSurface({0.07f, 0.13f, 0.24f, 0.96f}));
    const Color4 tLineEdge = UiTheme::MapBorder({0.22f, 0.72f, 0.98f, 0.30f}, false);
    const Color4 tLineMid  = UiTheme::MapBorder({1.0f, 0.86f, 0.30f, 0.90f}, true);
    WinPlatform::DrawGradientQuadH(px, py + 29.0f, mw * 0.5f, 1.5f, tLineEdge, tLineMid);
    WinPlatform::DrawGradientQuadH(px + mw * 0.5f, py + 29.0f, mw * 0.5f, 1.5f, tLineMid, tLineEdge);

    DrawTextLeftInBox(font, px, py, mw - 188.0f, 30.0f, Loc::L("CONTROL & DEBUG PANEL", "调试与参数控制面板"), 0.30f, {1.0f, 0.92f, 0.36f, 1.0f}, 12.0f, 4.0f, 3.0f);

    char statusTxt[48];
    Color4 stTop, stBot, stBrd, stFg;
    if (hasGameplayMod) {
        std::snprintf(statusTxt, sizeof(statusTxt), Loc::L("MODIFIED (%d) [SANDBOX]", "已修改 (%d) [沙盒]"), modTotal);
        stTop = {0.42f, 0.26f, 0.08f, 0.96f}; stBot = {0.24f, 0.14f, 0.04f, 0.96f};
        stBrd = {1.0f, 0.74f, 0.26f, 0.94f};  stFg  = {1.0f, 0.92f, 0.52f, 1.0f};
    } else if (modTotal > 0) {
        std::snprintf(statusTxt, sizeof(statusTxt), Loc::L("DEBUG (%d) [RANKED]", "调试 (%d) [计分]"), modTotal);
        stTop = {0.10f, 0.32f, 0.44f, 0.96f}; stBot = {0.06f, 0.19f, 0.28f, 0.96f};
        stBrd = {0.42f, 0.88f, 1.0f, 0.92f};  stFg  = {0.72f, 0.96f, 1.0f, 1.0f};
    } else {
        std::snprintf(statusTxt, sizeof(statusTxt), "%s", Loc::L("DEFAULT [RANKED]", "默认参数 [计分]"));
        stTop = {0.10f, 0.32f, 0.20f, 0.96f}; stBot = {0.06f, 0.19f, 0.12f, 0.96f};
        stBrd = {0.38f, 0.94f, 0.54f, 0.92f}; stFg  = {0.74f, 1.0f, 0.80f, 1.0f};
    }
    const float stX = px + mw - 182.0f;
    const float stW = 150.0f;
    DrawArcadePanel(stX, py + 6.0f, stW, 18.0f, stTop, stBot, stBrd, 0.0f);
    DrawTextCenteredInBox(font, stX, py + 6.0f, stW, 18.0f, statusTxt, 0.235f, stFg, 8.0f, 2.0f);

    DrawArcadeButton(px + mw - 26.0f, py + 6.0f, 20.0f, 18.0f,
                     {0.68f, 0.22f, 0.26f, 0.98f}, {0.42f, 0.11f, 0.14f, 0.98f},
                     {1.0f, 0.52f, 0.54f, 0.92f}, false);
    DrawTextCenteredInBox(font, px + mw - 26.0f, py + 6.0f, 20.0f, 18.0f, "X", 0.26f, {1, 1, 1, 1}, 2.0f, 1.5f);

    // 5 Tabs (80px each, gap 4px -> 10 + 80*5 + 4*4 = 426px)
    const bool inEditor = (m_screen == AppScreen::LevelEditor);
    const char* tabNames[5] = {
        Loc::L("1. PHYS",   "1. 物理"),
        Loc::L("2. ASSIST", "2. 辅助"),
        Loc::L("3. DEBUG",  "3. 调试"),
        Loc::L("4. THEME",  "4. 主题"),
        Loc::L("5. SHADER", "5. 光影")
    };
    for (int i = 0; i < 5; ++i) {
        float tx = px + 10.0f + i * 84.0f;
        bool act = (i == m_tuningTab);
        DrawArcadeButton(tx, py + 35.0f, 80.0f, 20.0f,
                         act ? Color4{0.24f, 0.56f, 0.88f, 0.98f} : Color4{0.14f, 0.20f, 0.32f, 0.94f},
                         act ? Color4{0.12f, 0.32f, 0.58f, 0.98f} : Color4{0.08f, 0.12f, 0.20f, 0.94f},
                         act ? Color4{1.0f, 0.86f, 0.28f, 0.98f}  : Color4{0.34f, 0.46f, 0.64f, 0.80f},
                         act, pulse);
        DrawTextCenteredInBox(font, tx, py + 35.0f - (act ? 1.5f : 0.0f), 80.0f, 20.0f, tabNames[i], 0.235f,
                              act ? Color4{1.0f, 0.96f, 0.48f, 1.0f} : Color4{0.84f, 0.90f, 1.0f, 1.0f}, 4.0f, 2.0f);
    }

    // Rows for active tab (Tab 4 uses rows 0..3 + live preview strip; Tab 5 uses 6 compact rows)
    const int rowCount = (m_tuningTab == 3) ? 4 : ((m_tuningTab == 4) ? 6 : 5);
    const float rowPitch = (m_tuningTab == 4) ? 23.5f : 28.0f;
    const float rowH     = (m_tuningTab == 4) ? 20.5f : 24.0f;
    const char* labels[6]{};
    char vals[6][48]{};
    bool modified[6]{};

    if (m_tuningTab == 0) {
        labels[0] = Loc::L("GAME SPEED", "全局速度");
        std::snprintf(vals[0], sizeof(vals[0]), "%.2fx", t.gameSpeed);
        modified[0] = (std::fabs(t.gameSpeed - 1.0f) > 0.001f);

        labels[1] = Loc::L("AIR JUMPS", "空中跳跃次数");
        if (t.airJumps >= 99)      std::snprintf(vals[1], sizeof(vals[1]), "%s", Loc::L("INF", "无限"));
        else if (t.airJumps == 0)  std::snprintf(vals[1], sizeof(vals[1]), "%s", Loc::L("0 (NONE)", "0 (无二段)"));
        else if (t.airJumps == 1)  std::snprintf(vals[1], sizeof(vals[1]), "%s", Loc::L("1 (DEF)", "1 (默认)"));
        else                       std::snprintf(vals[1], sizeof(vals[1]), "%d", t.airJumps);
        modified[1] = (t.airJumps != 1);

        labels[2] = Loc::L("RUN SPEED", "移动速度");
        std::snprintf(vals[2], sizeof(vals[2]), "%.2fx", t.runSpeedMul);
        modified[2] = (std::fabs(t.runSpeedMul - 1.0f) > 0.001f);

        labels[3] = Loc::L("JUMP POWER", "跳跃力度");
        std::snprintf(vals[3], sizeof(vals[3]), "%.2fx", t.jumpPowerMul);
        modified[3] = (std::fabs(t.jumpPowerMul - 1.0f) > 0.001f);

        labels[4] = Loc::L("GRAVITY", "重力倍率");
        std::snprintf(vals[4], sizeof(vals[4]), "%.2fx", t.gravityMul);
        modified[4] = (std::fabs(t.gravityMul - 1.0f) > 0.001f);
    } else if (m_tuningTab == 1) {
        labels[0] = Loc::L("INVINCIBLE (GOD)", "无敌模式 (防坠)");
        std::snprintf(vals[0], sizeof(vals[0]), "%s", t.invincible ? Loc::L("ON", "开") : Loc::L("OFF", "关"));
        modified[0] = t.invincible;

        labels[1] = Loc::L("NO SPECIAL CD", "技能无冷却");
        std::snprintf(vals[1], sizeof(vals[1]), "%s", t.noCooldown ? Loc::L("ON", "开") : Loc::L("OFF", "关"));
        modified[1] = t.noCooldown;

        labels[2] = Loc::L("HERO SIZE", "角色体型");
        const char* szNamesEn[4] = { "AUTO", "MINI", "NORMAL", "GIANT" };
        const char* szNamesZh[4] = { "自动", "迷你", "正常", "巨大" };
        int szIdx = std::max(0, std::min(3, t.sizeOverride));
        std::snprintf(vals[2], sizeof(vals[2]), "%s", Loc::IsZh() ? szNamesZh[szIdx] : szNamesEn[szIdx]);
        modified[2] = (t.sizeOverride != 0);

        labels[3] = Loc::L("MIRROR CONTROLS", "镜像反转操作");
        std::snprintf(vals[3], sizeof(vals[3]), "%s", t.mirrorControls ? Loc::L("ON", "开") : Loc::L("OFF", "关"));
        modified[3] = t.mirrorControls;

        labels[4] = Loc::L("INF POWERUPS", "无限道具");
        std::snprintf(vals[4], sizeof(vals[4]), "%s", t.infPowerups ? Loc::L("ON", "开") : Loc::L("OFF", "关"));
        modified[4] = t.infPowerups;
    } else if (m_tuningTab == 2) {
        labels[0] = Loc::L("CAMERA ZOOM", "视角缩放");
        std::snprintf(vals[0], sizeof(vals[0]), "%d%% (%.2fx)", (int)std::round(m_save.cameraZoom / 0.70f * 100.0f), m_save.cameraZoom);
        modified[0] = (std::fabs(m_save.cameraZoom - 0.70f) > 0.002f);

        labels[1] = Loc::L("HITBOXES [F1]", "碰撞盒 [F1]");
        std::snprintf(vals[1], sizeof(vals[1]), "%s", m_debugOverlay ? Loc::L("ON", "开") : Loc::L("OFF", "关"));
        modified[1] = m_debugOverlay;

        labels[2] = Loc::L("FPS / HZ HUD", "帧率显示");
        std::snprintf(vals[2], sizeof(vals[2]), "%s", m_save.showFps ? Loc::L("ON", "开") : Loc::L("OFF", "关"));
        modified[2] = m_save.showFps;

        labels[3] = Loc::L("TELEMETRY HUD", "遥测信息栏");
        std::snprintf(vals[3], sizeof(vals[3]), "%s", t.showTelemetry ? Loc::L("ON", "开") : Loc::L("OFF", "关"));
        modified[3] = t.showTelemetry;

        labels[4] = Loc::L("ACTIVE HERO", "当前角色");
        std::snprintf(vals[4], sizeof(vals[4]), "%s", World::GetCharacterName(m_world.GetCharacter()));
        modified[4] = (m_world.GetCharacter() != m_save.selectedCharacter);
    } else if (m_tuningTab == 3) {
        labels[0] = Loc::L("BACKGROUND", "背景画面");
        if (inEditor) {
            std::snprintf(vals[0], sizeof(vals[0]), "%s", ThemeCatalog::GetBgDisplayName(m_editor.GetCurrentBgId()));
            modified[0] = (m_editor.GetCurrentBgId() != 10);
        } else if (t.bgOverride >= 0) {
            const auto& be = ThemeCatalog::GetBgCatalogEntry(t.bgOverride);
            std::snprintf(vals[0], sizeof(vals[0]), "%s", Loc::IsZh() ? be.nameZh : be.nameEn);
            modified[0] = true;
        } else {
            std::snprintf(vals[0], sizeof(vals[0]), "%s", Loc::L("AUTO", "跟随关卡"));
            modified[0] = false;
        }

        labels[1] = Loc::L("TILESET STYLE", "图块风格");
        if (inEditor) {
            std::snprintf(vals[1], sizeof(vals[1]), "%s%s",
                          ThemeCatalog::GetThemeDisplayLabel(m_editor.GetThemeIndex()),
                          m_editor.IsCanvasSkinEnabled() ? "" : Loc::L(" (RAW)", " (原样)"));
            modified[1] = m_editor.IsCanvasSkinEnabled();
        } else if (t.themeOverride >= 0) {
            std::snprintf(vals[1], sizeof(vals[1]), "%s", ThemeCatalog::GetThemeDisplayLabel(t.themeOverride));
            modified[1] = true;
        } else {
            std::snprintf(vals[1], sizeof(vals[1]), "%s", Loc::L("AUTO", "跟随关卡"));
            modified[1] = false;
        }

        labels[2] = Loc::L("BGM TRACK", "背景音乐");
        if (t.bgmOverride >= 0) {
            std::snprintf(vals[2], sizeof(vals[2]), "%s", ThemeCatalog::GetBgmDisplayName(t.bgmOverride));
            modified[2] = true;
        } else {
            std::snprintf(vals[2], sizeof(vals[2]), "%s", Loc::L("FOLLOW", "跟随风格"));
            modified[2] = false;
        }

        labels[3] = Loc::L("WEATHER FX", "环境天气");
        const char* wEn[7] = { "LEAVES", "DUST", "STARS", "OFF", "STORM", "LAVA HEAT", "SAKURA & RAIN" };
        const char* wZh[7] = { "落叶飞鸟", "工业浮尘", "粘土星雨", "关闭", "雷暴夜雨", "熔岩热浪", "落樱竹雨" };
        if (t.weatherOverride >= 0) {
            int wi = std::max(0, std::min(6, t.weatherOverride));
            std::snprintf(vals[3], sizeof(vals[3]), "%s", Loc::IsZh() ? wZh[wi] : wEn[wi]);
            modified[3] = true;
        } else {
            std::snprintf(vals[3], sizeof(vals[3]), "%s", Loc::L("FOLLOW", "跟随风格"));
            modified[3] = false;
        }
    } else {
        labels[0] = Loc::L("D3D11 POST-FX", "光影特效总开关");
        std::snprintf(vals[0], sizeof(vals[0]), "%s", m_save.vfxEnabled ? Loc::L("ON", "开") : Loc::L("OFF", "关"));
        modified[0] = !m_save.vfxEnabled;

        labels[1] = Loc::L("HDR BLOOM", "泛光强度");
        if (std::fabs(m_save.vfxBloom - 0.55f) < 0.01f) std::snprintf(vals[1], sizeof(vals[1]), "%s", Loc::L("55% (DEF)", "55% (默认)"));
        else std::snprintf(vals[1], sizeof(vals[1]), "%.0f%%", m_save.vfxBloom * 100.0f);
        modified[1] = (std::fabs(m_save.vfxBloom - 0.55f) > 0.01f);

        labels[2] = Loc::L("RETRO FILTER", "屏幕风格滤镜");
        const char* rEn[9] = { "OFF (HD)", "AUTO", "CRT", "MINIBOY", "NOIR", "LCD", "SYNTHWAVE", "SKETCH", "INK WASH" };
        const char* rZh[9] = { "关闭 (高清)", "跟随世界", "街机扫描线", "掌机绿屏", "黑白胶片", "像素点阵", "赛博霓虹", "手绘漫画", "宣纸水墨" };
        int ri = std::max(0, std::min(8, m_save.vfxRetroFilter));
        std::snprintf(vals[2], sizeof(vals[2]), "%s", Loc::IsZh() ? rZh[ri] : rEn[ri]);
        modified[2] = (m_save.vfxRetroFilter != 0);

        labels[3] = Loc::L("DARK LIGHTING", "暗夜动态光照");
        const char* dEn[4] = { "AUTO", "OFF", "DIM", "DEEP" };
        const char* dZh[4] = { "暗夜关自动", "关闭", "微暗聚光", "深暗提灯" };
        int di = std::max(0, std::min(3, m_save.vfxDarkLight));
        std::snprintf(vals[3], sizeof(vals[3]), "%s", Loc::IsZh() ? dZh[di] : dEn[di]);
        modified[3] = (m_save.vfxDarkLight != 0);

        labels[4] = Loc::L("WARP / SHOCKWAVE", "慢动作与冲击波");
        if (std::fabs(m_save.vfxDistortion - 1.0f) < 0.01f) std::snprintf(vals[4], sizeof(vals[4]), "%s", Loc::L("100% (DEF)", "100% (默认)"));
        else std::snprintf(vals[4], sizeof(vals[4]), "%.0f%%", m_save.vfxDistortion * 100.0f);
        modified[4] = (std::fabs(m_save.vfxDistortion - 1.0f) > 0.01f);

        labels[5] = Loc::L("AUDIO REACTIVE", "音乐律动光影");
        if (m_save.vfxAudioReactive <= 0.01f) std::snprintf(vals[5], sizeof(vals[5]), "%s", Loc::L("OFF", "关闭"));
        else if (std::fabs(m_save.vfxAudioReactive - 0.80f) < 0.01f) std::snprintf(vals[5], sizeof(vals[5]), "%s", Loc::L("80% (DEF)", "80% (默认)"));
        else std::snprintf(vals[5], sizeof(vals[5]), "%.0f%%", m_save.vfxAudioReactive * 100.0f);
        modified[5] = (std::fabs(m_save.vfxAudioReactive - 0.80f) > 0.01f);
    }

    for (int i = 0; i < rowCount; ++i) {
        float ry = py + 62.0f + i * rowPitch;
        float bh = rowH - 3.0f;
        bool sel = (i == m_tuningCursor);
        bool mod = modified[i];
        Color4 rTop = sel ? Color4{0.22f, 0.44f, 0.72f, 0.96f}
                          : (mod ? Color4{0.16f, 0.20f, 0.28f, 0.95f} : Color4{0.11f, 0.16f, 0.26f, 0.93f});
        Color4 rBot = sel ? Color4{0.12f, 0.26f, 0.48f, 0.96f}
                          : (mod ? Color4{0.10f, 0.12f, 0.18f, 0.95f} : Color4{0.07f, 0.10f, 0.18f, 0.93f});
        Color4 rBrd = sel ? Color4{1.0f, 0.86f + 0.10f * pulse, 0.24f, 0.98f}
                          : (mod ? Color4{0.96f, 0.74f, 0.26f, 0.82f} : Color4{0.26f, 0.38f, 0.56f, 0.72f});
        DrawArcadePanel(px + 10.0f, ry, 416.0f, rowH, rTop, rBot, rBrd, sel ? 2.0f : 1.0f, sel);
        if (mod) {
            WinPlatform::DrawQuad(px + 12.0f, ry + 3.0f, 2.5f, rowH - 6.0f, UiTheme::MapBorder({1.0f, 0.82f, 0.26f, 0.95f}, true));
        }
        DrawTextLeftInBox(font, px + 14.0f, ry, 206.0f, rowH, labels[i], (m_tuningTab == 4) ? 0.245f : 0.27f,
                          sel ? Color4{1.0f, 0.96f, 0.54f, 1.0f} : Color4{0.92f, 0.95f, 1.0f, 1.0f}, 6.0f, 4.0f, 2.0f);

        // < Stepper
        Color4 abTop = sel ? Color4{0.22f, 0.42f, 0.70f, 0.98f} : Color4{0.20f, 0.28f, 0.42f, 0.96f};
        Color4 abBot = sel ? Color4{0.12f, 0.24f, 0.46f, 0.98f} : Color4{0.11f, 0.16f, 0.26f, 0.96f};
        Color4 abBrd = sel ? Color4{0.56f, 0.86f, 1.0f, 0.92f}  : Color4{0.38f, 0.52f, 0.70f, 0.82f};
        DrawArcadePanel(px + 224.0f, ry + 1.5f, 24.0f, bh, abTop, abBot, abBrd, 0.0f);
        DrawArcadePanel(px + 356.0f, ry + 1.5f, 24.0f, bh, abTop, abBot, abBrd, 0.0f);
        DrawTextCenteredInBox(font, px + 224.0f, ry + 1.5f, 24.0f, bh, "<", 0.27f, {1, 1, 1, 1}, 2.0f, 1.0f);
        DrawTextCenteredInBox(font, px + 356.0f, ry + 1.5f, 24.0f, bh, ">", 0.27f, {1, 1, 1, 1}, 2.0f, 1.0f);

        // Value readout recessed box
        DrawArcadePanel(px + 252.0f, ry + 1.5f, 100.0f, bh,
                        {0.03f, 0.06f, 0.12f, 0.96f}, {0.02f, 0.04f, 0.09f, 0.96f},
                        mod ? Color4{0.96f, 0.76f, 0.28f, 0.88f} : Color4{0.26f, 0.40f, 0.58f, 0.74f}, 0.0f);
        DrawTextCenteredInBox(font, px + 252.0f, ry + 1.5f, 100.0f, bh, vals[i], (m_tuningTab == 4) ? 0.245f : 0.275f,
                              mod ? Color4{1.0f, 0.92f, 0.42f, 1.0f} : Color4{0.82f, 0.92f, 1.0f, 1.0f}, 6.0f, 1.5f);

        // Per-row RST mini-button
        DrawArcadePanel(px + 384.0f, ry + 1.5f, 38.0f, bh,
                        mod ? Color4{0.72f, 0.44f, 0.14f, 0.98f} : Color4{0.18f, 0.22f, 0.30f, 0.86f},
                        mod ? Color4{0.44f, 0.24f, 0.06f, 0.98f} : Color4{0.11f, 0.14f, 0.20f, 0.86f},
                        mod ? Color4{1.0f, 0.80f, 0.34f, 0.96f}  : Color4{0.32f, 0.40f, 0.52f, 0.72f}, 0.0f);
        DrawTextCenteredInBox(font, px + 384.0f, ry + 1.5f, 38.0f, bh, Loc::L("RST", "重置"), 0.235f,
                              mod ? Color4{1.0f, 0.96f, 0.72f, 1.0f} : Color4{0.58f, 0.66f, 0.76f, 0.88f}, 4.0f, 1.5f);
    }

    // Row 4 on Tab 4: Live Visual Preview Strip (BG Thumbnail + 5-Tile Sample Strip + Active Style Badge)
    if (m_tuningTab == 3) {
        const float ry = py + 62.0f + 4 * 28.0f;
        const int prevBgId = inEditor ? m_editor.GetCurrentBgId() : m_world.GetEffectiveBgId();
        const int prevThemeIdx = inEditor ? m_editor.GetThemeIndex() : m_world.GetEffectiveThemeIdx();
        const bool isAutoRaw = inEditor ? !m_editor.IsCanvasSkinEnabled() : (m_world.GetActiveSkinThemeIdx() < 0);

        DrawArcadePanel(px + 10.0f, ry, 416.0f, 24.0f,
                        {0.06f, 0.10f, 0.20f, 0.96f}, {0.03f, 0.06f, 0.13f, 0.96f},
                        {0.46f, 0.68f, 0.96f, 0.86f}, 1.0f, false);
        DrawTextLeftInBox(font, px + 14.0f, ry, 62.0f, 24.0f, Loc::L("PREVIEW", "风格预览"), 0.235f,
                          {0.80f, 0.92f, 1.0f, 1.0f}, 4.0f, 2.0f, 2.0f);

        // Live BG thumbnail (54x20)
        DrawArcadePanel(px + 78.0f, ry + 2.0f, 54.0f, 20.0f,
                        {0.02f, 0.04f, 0.09f, 0.96f}, {0.02f, 0.04f, 0.09f, 0.96f},
                        {0.58f, 0.78f, 0.98f, 0.84f}, 0.0f);
        if (const Texture* tex = m_world.GetAtlases().LoadStandalone(GetBackgroundFilename(prevBgId))) {
            if (tex->id) {
                WinPlatform::DrawTexturedQuad(tex->id, px + 79.0f, ry + 3.0f, 52.0f, 18.0f,
                                              0.0f, 0.0f, 1.0f, 1.0f, {1, 1, 1, 1});
            }
        }

        // Live 5-tile sample strip (224x20)
        ThemeCatalog::DrawThemeSampleStrip(m_world.GetAtlases(), px + 138.0f, ry + 2.0f, 224.0f, 20.0f, prevThemeIdx);

        // Active style badge (56x20)
        DrawArcadePanel(px + 366.0f, ry + 2.0f, 56.0f, 20.0f,
                        isAutoRaw ? Color4{0.16f, 0.22f, 0.34f, 0.94f} : Color4{0.28f, 0.22f, 0.56f, 0.96f},
                        isAutoRaw ? Color4{0.09f, 0.13f, 0.22f, 0.94f} : Color4{0.16f, 0.12f, 0.36f, 0.96f},
                        isAutoRaw ? Color4{0.38f, 0.52f, 0.72f, 0.80f} : Color4{0.78f, 0.62f, 1.0f, 0.92f}, 0.0f);
        DrawTextCenteredInBox(font, px + 366.0f, ry + 2.0f, 56.0f, 20.0f,
                              isAutoRaw ? Loc::L("ORIG", "原版") : ThemeCatalog::GetThemeDisplayLabel(prevThemeIdx),
                              0.215f, {1.0f, 0.96f, 0.72f, 1.0f}, 3.0f, 1.5f);
    }

    // Bottom 4 Preset & Reset All buttons (y = py + 207, h = 24)
    const float by = py + 207.0f;
    auto drawBottomBtn = [&](float x, float w, const char* lbl,
                             const Color4& topC, const Color4& botC, const Color4& brdC, bool glow) {
        DrawArcadeButton(x, by, w, 24.0f, topC, botC, brdC, glow, pulse);
        DrawTextCenteredInBox(font, x, by - (glow ? 1.5f : 0.0f), w, 24.0f, lbl, 0.27f, {1, 1, 1, 1}, 8.0f, 2.5f);
    };
    drawBottomBtn(px + 10.0f, 86.0f, Loc::L("ASSIST", "辅助预设"),
                  {0.18f, 0.56f, 0.72f, 0.98f}, {0.10f, 0.32f, 0.44f, 0.98f}, {0.46f, 0.90f, 1.0f, 0.94f}, false);
    drawBottomBtn(px + 100.0f, 84.0f, Loc::L("MOON", "月球预设"),
                  {0.44f, 0.30f, 0.72f, 0.98f}, {0.26f, 0.16f, 0.46f, 0.98f}, {0.72f, 0.56f, 1.0f, 0.94f}, false);
    drawBottomBtn(px + 188.0f, 84.0f, Loc::L("TURBO", "极速预设"),
                  {0.76f, 0.46f, 0.14f, 0.98f}, {0.46f, 0.24f, 0.06f, 0.98f}, {1.0f, 0.76f, 0.32f, 0.94f}, false);
    drawBottomBtn(px + 280.0f, 146.0f, Loc::L("RESET ALL [R]", "全部重置 [R]"),
                  modTotal > 0 ? Color4{0.82f, 0.24f, 0.22f, 0.98f} : Color4{0.24f, 0.30f, 0.42f, 0.94f},
                  modTotal > 0 ? Color4{0.50f, 0.10f, 0.10f, 0.98f} : Color4{0.14f, 0.18f, 0.28f, 0.94f},
                  modTotal > 0 ? Color4{1.0f, 0.62f, 0.34f, 0.98f}  : Color4{0.40f, 0.50f, 0.66f, 0.84f},
                  modTotal > 0);

    // Recessed 2-line footer hint strip
    DrawArcadePanel(px + 10.0f, py + 237.0f, 416.0f, 26.0f,
                    {0.03f, 0.06f, 0.12f, 0.94f}, {0.02f, 0.04f, 0.09f, 0.94f},
                    {0.24f, 0.38f, 0.58f, 0.72f}, 0.0f);
    const char* h1 = Loc::L("UP/DN: ROW  LEFT/RT: TUNE  TAB/1-5: TAB  DEL: RESET ROW",
                            "上下: 选行  左右: 调整  TAB/1-5: 切页  DEL: 重置单项");
    const char* h2 = Loc::L("R: RESET ALL DEFAULTS   -   ESC / F5 / F6: CLOSE",
                            "R: 全部恢复默认   -   ESC / F5 / F6: 关闭面板");
    DrawTextCenteredInBox(font, px + 10.0f, py + 237.0f, 416.0f, 13.0f, h1, 0.21f, {0.72f, 0.86f, 0.98f, 1.0f}, 10.0f, 1.0f);
    DrawTextCenteredInBox(font, px + 10.0f, py + 250.0f, 416.0f, 13.0f, h2, 0.21f, {0.96f, 0.86f, 0.48f, 1.0f}, 10.0f, 1.0f);
}

void GameApp::DrawTelemetryHud() {
    const HgeFont& font = m_world.GetFont();
    const char* state = m_world.IsHeroDead() ? Loc::L("DEAD", "阵亡")
                      : (m_world.IsHeroInCannonFlight() ? Loc::L("CANNON", "炮弹")
                      : (m_world.IsHeroInWater() ? Loc::L("WATER", "水中")
                      : (m_world.IsHeroInSand() ? Loc::L("SAND", "流沙")
                      : (m_world.IsHeroOnGround() ? Loc::L("GND", "地面")
                      : (m_world.IsHeroOnCeiling() ? Loc::L("CEIL", "吸顶")
                      : (m_world.IsHeroOnWall() ? Loc::L("WALL", "贴墙") : Loc::L("AIR", "空中")))))));
    const char* sizeTag = (m_world.GetHeroSizeState() < 0) ? Loc::L(" MINI", " 迷你")
                        : ((m_world.GetHeroSizeState() > 0) ? Loc::L(" GIANT", " 巨大") : "");
    char buf[128];
    if (m_world.GetTuning().airJumps >= 99) {
        std::snprintf(buf, sizeof(buf), Loc::L("POS %.0f,%.0f  VEL %.0f,%.0f  JMP:INF  %s%s", "坐标 %.0f,%.0f  速度 %.0f,%.0f  跳:无限  %s%s"),
                      m_world.GetHeroX(), m_world.GetHeroY(),
                      m_world.GetHeroVx(), m_world.GetHeroVy(), state, sizeTag);
    } else {
        std::snprintf(buf, sizeof(buf), Loc::L("POS %.0f,%.0f  VEL %.0f,%.0f  JMP:%d  %s%s", "坐标 %.0f,%.0f  速度 %.0f,%.0f  跳:%d  %s%s"),
                      m_world.GetHeroX(), m_world.GetHeroY(),
                      m_world.GetHeroVx(), m_world.GetHeroVy(),
                      m_world.GetHeroJumpsRemaining(), state, sizeTag);
    }
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const bool avoidBossPill = m_world.IsInkBossActive() && (m_world.GetInkBossHp() > 0);
    const float ty = avoidBossPill ? 284.0f : 19.5f;
    const UiTheme::SkinPalette& telPal = UiTheme::GetPalette(GetActiveUiSkin());
    float tw = 0.0f;
    const float sc = FitFontScale(font, buf, 0.17f, std::min(baseW - 16.0f, 244.0f), 11.0f, &tw);
    const float th = font.GetLineHeight(sc);
    const float pillW = tw + 10.0f;
    WinPlatform::DrawQuad(4.0f, ty - 0.5f, pillW, th + 3.0f, {telPal.barTop.r, telPal.barTop.g, telPal.barTop.b, 0.86f});
    WinPlatform::DrawQuad(4.0f, ty + th + 1.5f, pillW, 1.0f, {telPal.accent.r, telPal.accent.g, telPal.accent.b, 0.68f});
    font.Render(9.0f, ty + 0.8f, buf, sc, telPal.isLight ? telPal.text : telPal.accent);
}

void GameApp::UpdateJukebox(float dt) {
    const auto& bgms = AudioSystem::GetJukeboxBgmCatalog();
    const auto& allSfx = AudioSystem::GetJukeboxSfxCatalog();
    std::vector<int> filteredSfx;
    filteredSfx.reserve(allSfx.size());
    for (size_t i = 0; i < allSfx.size(); ++i) {
        if (m_jukeboxSfxCat == 0 || allSfx[i].category == (m_jukeboxSfxCat - 1)) {
            filteredSfx.push_back((int)i);
        }
    }
    const int bgmCount = (int)bgms.size();
    const int sfxCount = (int)filteredSfx.size();
    constexpr int kVisSfxRows = 9;
    m_jukeboxBgmIdx = std::max(0, std::min(std::max(0, bgmCount - 1), m_jukeboxBgmIdx));
    m_jukeboxSfxIdx = std::max(0, std::min(std::max(0, sfxCount - 1), m_jukeboxSfxIdx));
    auto clampSfxScroll = [&]() {
        int maxSc = std::max(0, sfxCount - kVisSfxRows);
        m_jukeboxSfxScroll = std::max(0, std::min(maxSc, m_jukeboxSfxScroll));
    };
    auto ensureSfxVisible = [&]() {
        if (m_jukeboxSfxIdx < m_jukeboxSfxScroll) m_jukeboxSfxScroll = m_jukeboxSfxIdx;
        if (m_jukeboxSfxIdx >= m_jukeboxSfxScroll + kVisSfxRows) m_jukeboxSfxScroll = m_jukeboxSfxIdx - kVisSfxRows + 1;
        clampSfxScroll();
    };
    clampSfxScroll();

    // Update falling peak-hold caps from live Goertzel spectrum
    float bands[16]{};
    m_world.GetAudio().GetSpectrumBands(bands);
    for (int i = 0; i < 16; ++i) {
        if (bands[i] > m_jukeboxPeakHold[i]) m_jukeboxPeakHold[i] = bands[i];
        else m_jukeboxPeakHold[i] = std::max(0.0f, m_jukeboxPeakHold[i] - 0.55f * dt);
    }

    auto playSelectedBgm = [&](int idx) {
        if (idx < 0 || idx >= bgmCount) return;
        m_jukeboxBgmIdx = idx;
        if (!m_save.musicEnabled) {
            m_save.musicEnabled = true;
            if (m_save.musicVolume < 0.05f) m_save.musicVolume = 0.50f;
            m_world.GetAudio().SetMusicVolume(m_save.musicVolume);
            m_world.GetAudio().SetMusicEnabled(m_audioPlaybackAllowed);
            m_save.Save();
        }
        if (m_audioPlaybackAllowed) {
            m_world.GetAudio().PlayMusicForceRestart(bgms[(size_t)idx].id);
        }
    };
    auto playSelectedSfx = [&](int localIdx) {
        if (localIdx < 0 || localIdx >= sfxCount) return;
        m_jukeboxSfxIdx = localIdx;
        ensureSfxVisible();
        const auto& e = allSfx[(size_t)filteredSfx[(size_t)localIdx]];
        m_jukeboxLastSfx = Loc::IsZh() ? e.nameZh : e.nameEn;
        if (!m_save.sfxEnabled) {
            m_save.sfxEnabled = true;
            if (m_save.sfxVolume < 0.05f) m_save.sfxVolume = 0.70f;
            m_world.GetAudio().SetSfxVolume(m_save.sfxVolume);
            m_world.GetAudio().SetSfxEnabled(m_audioPlaybackAllowed);
            m_save.Save();
        }
        if (m_audioPlaybackAllowed) {
            m_world.GetAudio().PlaySoundEffect(e.id, 1.0f);
        }
    };

    const auto& gp = WinPlatform::GetGamepad();
    float mx = 0.0f, my = 0.0f;
    bool clicked = false;
    bool allowHover = PollMenuMouse(mx, my, clicked);
    float wheel = WinPlatform::GetMouseWheelDelta();

    if (clicked) {
        if (PointInRect(mx, my, 8.0f, 4.0f, 58.0f, 18.0f)) {
            m_world.GetAudio().PlaySoundEffect("mouseup");
            SetScreen(m_jukeboxReturnScreen);
            return;
        }
        // Top-bar BGM / SFX volume steppers
        if (PointInRect(mx, my, 226.0f, 4.0f, 16.0f, 18.0f)) {
            m_save.musicVolume = std::max(0.0f, m_save.musicVolume - 0.10f);
            m_save.musicEnabled = (m_save.musicVolume > 0.01f);
            m_world.GetAudio().SetMusicVolume(m_save.musicVolume);
            m_world.GetAudio().SetMusicEnabled(m_audioPlaybackAllowed && m_save.musicEnabled);
            m_save.Save();
            return;
        }
        if (PointInRect(mx, my, 328.0f, 4.0f, 16.0f, 18.0f)) {
            m_save.musicVolume = std::min(1.0f, m_save.musicVolume + 0.10f);
            m_save.musicEnabled = true;
            m_world.GetAudio().SetMusicVolume(m_save.musicVolume);
            m_world.GetAudio().SetMusicEnabled(m_audioPlaybackAllowed);
            m_save.Save();
            return;
        }
        if (PointInRect(mx, my, 350.0f, 4.0f, 16.0f, 18.0f)) {
            m_save.sfxVolume = std::max(0.0f, m_save.sfxVolume - 0.10f);
            m_save.sfxEnabled = (m_save.sfxVolume > 0.01f);
            m_world.GetAudio().SetSfxVolume(m_save.sfxVolume);
            m_world.GetAudio().SetSfxEnabled(m_audioPlaybackAllowed && m_save.sfxEnabled);
            m_save.Save();
            return;
        }
        if (PointInRect(mx, my, 456.0f, 4.0f, 16.0f, 18.0f)) {
            m_save.sfxVolume = std::min(1.0f, m_save.sfxVolume + 0.10f);
            m_save.sfxEnabled = true;
            m_world.GetAudio().SetSfxVolume(m_save.sfxVolume);
            m_world.GetAudio().SetSfxEnabled(m_audioPlaybackAllowed);
            m_save.Save();
            return;
        }
        // Transport controls
        if (PointInRect(mx, my, 18.0f, 95.0f, 70.0f, 14.5f)) {
            playSelectedBgm((m_jukeboxBgmIdx + bgmCount - 1) % bgmCount);
            return;
        }
        if (PointInRect(mx, my, 94.0f, 95.0f, 92.0f, 14.5f)) {
            if (!m_world.GetAudio().IsMusicPlaying() && !m_world.GetAudio().IsMusicPaused()) {
                playSelectedBgm(m_jukeboxBgmIdx);
            } else {
                m_world.GetAudio().SetMusicPaused(!m_world.GetAudio().IsMusicPaused());
            }
            return;
        }
        if (PointInRect(mx, my, 192.0f, 95.0f, 70.0f, 14.5f)) {
            playSelectedBgm((m_jukeboxBgmIdx + 1) % bgmCount);
            return;
        }
        if (PointInRect(mx, my, 268.0f, 95.0f, 78.0f, 14.5f)) {
            m_world.GetAudio().StopAllSfx();
            return;
        }
        // SFX category tabs
        for (int c = 0; c < 6; ++c) {
            if (PointInRect(mx, my, 226.0f + c * 40.0f, 119.0f, 38.5f, 14.0f)) {
                m_jukeboxSfxCat = c;
                m_jukeboxSfxIdx = 0;
                m_jukeboxSfxScroll = 0;
                m_jukeboxPanel = 1;
                return;
            }
        }
    }

    // Left deck: BGM tracks (dynamically fits all tracks inside 158px)
    const float bgmRowPitch = (bgmCount > 10) ? (158.0f / (float)bgmCount) : 15.8f;
    const float bgmRowH = bgmRowPitch - 1.1f;
    for (int i = 0; i < bgmCount; ++i) {
        if (PointInRect(mx, my, 16.0f, 133.0f + i * bgmRowPitch, 196.0f, bgmRowH)) {
            if (allowHover) { m_jukeboxPanel = 0; m_jukeboxBgmIdx = i; }
            if (clicked) { playSelectedBgm(i); return; }
        }
    }
    // Right deck: SFX soundboard (9 visible rows)
    for (int r = 0; r < kVisSfxRows; ++r) {
        int li = m_jukeboxSfxScroll + r;
        if (li >= sfxCount) break;
        if (PointInRect(mx, my, 226.0f, 136.0f + r * 17.0f, 230.0f, 15.5f)) {
            if (allowHover) { m_jukeboxPanel = 1; m_jukeboxSfxIdx = li; }
            if (clicked) { playSelectedSfx(li); return; }
        }
    }

    if (std::fabs(wheel) > 0.1f && PointInRect(mx, my, 222.0f, 117.0f, 246.0f, 178.0f)) {
        m_jukeboxSfxScroll += (wheel < 0.0f) ? 2 : -2;
        clampSfxScroll();
    }

    if (WinPlatform::WasKeyPressed(VK_ESCAPE) || gp.backPressed) {
        m_world.GetAudio().PlaySoundEffect("mouseup");
        SetScreen(m_jukeboxReturnScreen);
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_TAB) || WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed('A') ||
        WinPlatform::WasKeyPressed(VK_RIGHT) || WinPlatform::WasKeyPressed('D') || gp.leftPressed || gp.rightPressed) {
        m_jukeboxPanel = 1 - m_jukeboxPanel;
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed('P')) {
        m_world.GetAudio().SetMusicPaused(!m_world.GetAudio().IsMusicPaused());
    } else if (WinPlatform::WasKeyPressed(VK_UP) || WinPlatform::WasKeyPressed('W') || gp.upPressed) {
        if (m_jukeboxPanel == 0 && bgmCount > 0) m_jukeboxBgmIdx = (m_jukeboxBgmIdx + bgmCount - 1) % bgmCount;
        else if (sfxCount > 0) { m_jukeboxSfxIdx = (m_jukeboxSfxIdx + sfxCount - 1) % sfxCount; ensureSfxVisible(); }
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_DOWN) || WinPlatform::WasKeyPressed('S') || gp.downPressed) {
        if (m_jukeboxPanel == 0 && bgmCount > 0) m_jukeboxBgmIdx = (m_jukeboxBgmIdx + 1) % bgmCount;
        else if (sfxCount > 0) { m_jukeboxSfxIdx = (m_jukeboxSfxIdx + 1) % sfxCount; ensureSfxVisible(); }
        m_world.GetAudio().PlaySoundEffect("mouseover");
    } else if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        if (m_jukeboxPanel == 0) playSelectedBgm(m_jukeboxBgmIdx);
        else playSelectedSfx(m_jukeboxSfxIdx);
    }
}

void GameApp::DrawJukebox() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float ox = (baseW - 480.0f) * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(m_uiAnimTimer * 5.2f);
    const HgeFont& font = m_world.GetFont();
    const auto& bgms = AudioSystem::GetJukeboxBgmCatalog();
    const auto& allSfx = AudioSystem::GetJukeboxSfxCatalog();

    std::vector<int> filteredSfx;
    filteredSfx.reserve(allSfx.size());
    for (size_t i = 0; i < allSfx.size(); ++i) {
        if (m_jukeboxSfxCat == 0 || allSfx[i].category == (m_jukeboxSfxCat - 1)) {
            filteredSfx.push_back((int)i);
        }
    }

    WinPlatform::SetOrthoProjection(baseW, baseH);
    WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, baseH,
                                  UiTheme::MapSurface({0.04f, 0.06f, 0.14f, 1.0f}), UiTheme::MapSurface({0.02f, 0.03f, 0.08f, 1.0f}));
    // Ambient glowing concert backdrop waves
    float peakGlow = m_world.GetAudio().GetOutputPeak();
    if (UiTheme::IsLightSkin()) {
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 130.0f,
                                      {0.68f, 0.52f, 0.30f, 0.10f + 0.08f * peakGlow},
                                      {0.68f, 0.52f, 0.30f, 0.0f});
    } else {
        WinPlatform::SetAdditiveBlending(true);
        WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 130.0f,
                                      {0.16f, 0.06f, 0.30f, 0.28f + 0.22f * peakGlow},
                                      {0.02f, 0.04f, 0.12f, 0.0f});
        WinPlatform::SetAdditiveBlending(false);
    }

    // Top Bar (y=0..26)
    DrawTopBar(baseW, 26.0f);
    DrawArcadeButton(ox + 8.0f, 4.0f, 58.0f, 18.0f,
                     {0.24f, 0.34f, 0.52f, 0.96f}, {0.14f, 0.20f, 0.34f, 0.96f},
                     {0.46f, 0.64f, 0.88f, 0.88f}, false);
    const char* jbBackLbl = (m_jukeboxReturnScreen == AppScreen::Playing)  ? Loc::L("< GAME", "< 游戏")
                          : (m_jukeboxReturnScreen == AppScreen::Launcher) ? Loc::L("< HOME", "< 入口")
                          : (m_jukeboxReturnScreen == AppScreen::InkHub)   ? Loc::L("< INK",  "< 水墨")
                                                                           : Loc::L("< MENU", "< 菜单");
    DrawTextCenteredInBox(font, ox + 8.0f, 4.0f, 58.0f, 18.0f,
                          jbBackLbl,
                          0.23f, {1, 1, 1, 1}, 4.0f, 1.5f);
    DrawTextLeftInBox(font, ox + 72.0f, 0.0f, 150.0f, 26.0f,
                      Loc::L("JUKEBOX / SOUND TEST", "原声点唱机 / 音效室"), 0.27f, {1.0f, 0.92f, 0.38f, 1.0f}, 2.0f, 2.0f, 2.0f);

    auto drawVolCtrl = [&](float x, float w, const char* lbl, float vol, bool on, Color4 barTop, Color4 barBot) {
        DrawArcadeButton(ox + x, 4.0f, 16.0f, 18.0f,
                         {0.20f, 0.28f, 0.44f, 0.96f}, {0.11f, 0.16f, 0.28f, 0.96f},
                         {0.42f, 0.64f, 0.88f, 0.86f}, false);
        DrawTextCenteredInBox(font, ox + x, 4.0f, 16.0f, 18.0f, "-", 0.25f, {1, 1, 1, 1}, 1.0f, 1.0f);
        DrawArcadePanel(ox + x + 18.0f, 4.0f, w - 36.0f, 18.0f,
                        {0.03f, 0.06f, 0.12f, 0.96f}, {0.02f, 0.04f, 0.09f, 0.96f},
                        {0.30f, 0.46f, 0.68f, 0.78f}, 0.0f);
        char vb[32];
        std::snprintf(vb, sizeof(vb), "%s %d%%", lbl, on ? (int)std::round(vol * 100.0f) : 0);
        DrawTextCenteredInBox(font, ox + x + 18.0f, 4.0f, w - 36.0f, 13.0f, vb, 0.185f,
                              on ? Color4{0.90f, 0.96f, 1.0f, 1.0f} : Color4{0.62f, 0.68f, 0.78f, 0.9f}, 2.0f, 1.0f);
        DrawProgressBar(ox + x + 22.0f, 16.5f, w - 44.0f, 3.5f, on ? vol : 0.0f, barTop, barBot);
        DrawArcadeButton(ox + x + w - 16.0f, 4.0f, 16.0f, 18.0f,
                         {0.20f, 0.28f, 0.44f, 0.96f}, {0.11f, 0.16f, 0.28f, 0.96f},
                         {0.42f, 0.64f, 0.88f, 0.86f}, false);
        DrawTextCenteredInBox(font, ox + x + w - 16.0f, 4.0f, 16.0f, 18.0f, "+", 0.25f, {1, 1, 1, 1}, 1.0f, 1.0f);
    };
    drawVolCtrl(226.0f, 118.0f, "BGM", m_save.musicVolume, m_save.musicEnabled, {0.42f, 0.96f, 1.0f, 1.0f}, {0.16f, 0.56f, 0.88f, 1.0f});
    drawVolCtrl(350.0f, 122.0f, "SFX", m_save.sfxVolume, m_save.sfxEnabled, {1.0f, 0.86f, 0.34f, 1.0f}, {0.88f, 0.48f, 0.14f, 1.0f});

    // Live Spectrum Stage (ox+12, 30, 456, 82)
    DrawArcadePanel(ox + 12.0f, 30.0f, 456.0f, 82.0f,
                    {0.06f, 0.09f, 0.20f, 0.96f}, {0.03f, 0.05f, 0.12f, 0.98f},
                    {0.42f, 0.74f, 1.0f, 0.90f}, 2.0f, false);
    const std::string& curMusicId = m_world.GetAudio().GetCurrentMusic();
    int nowIdx = m_jukeboxBgmIdx;
    for (size_t i = 0; i < bgms.size(); ++i) {
        if (curMusicId == bgms[i].id) { nowIdx = (int)i; break; }
    }
    const auto& nowEntry = bgms[(size_t)std::max(0, std::min((int)bgms.size() - 1, nowIdx))];
    char nowBuf[96];
    std::snprintf(nowBuf, sizeof(nowBuf), Loc::L("TRACK %02d/%02d   %s", "曲目 %02d/%02d   %s"),
                  nowIdx + 1, (int)bgms.size(), Loc::IsZh() ? nowEntry.nameZh : nowEntry.nameEn);
    DrawTextLeftInBox(font, ox + 18.0f, 33.0f, 272.0f, 17.0f, nowBuf, 0.24f, {1.0f, 0.94f, 0.48f, 1.0f}, 2.0f, 2.0f, 1.5f);

    float curSec = 0.0f, totSec = 0.0f;
    m_world.GetAudio().GetMusicPlaybackTime(curSec, totSec);
    auto fmtTime = [](float s, char* out, size_t sz) {
        int sec = std::max(0, (int)s);
        std::snprintf(out, sz, "%02d:%02d", sec / 60, sec % 60);
    };
    char t0[16], t1[16], tBuf[40];
    fmtTime(curSec, t0, sizeof(t0));
    fmtTime(totSec, t1, sizeof(t1));
    std::snprintf(tBuf, sizeof(tBuf), "%s / %s", t0, t1);
    DrawTextCenteredInBox(font, ox + 294.0f, 33.0f, 98.0f, 17.0f, tBuf, 0.22f, {0.78f, 0.94f, 1.0f, 1.0f}, 2.0f, 1.5f);

    const bool paused = m_world.GetAudio().IsMusicPaused();
    const bool playing = m_world.GetAudio().IsMusicPlaying();
    const char* stLbl = !m_save.musicEnabled ? Loc::L("MUTED", "已静音")
                        : (paused ? Loc::L("PAUSED", "已暂停")
                        : (playing ? Loc::L("PLAYING", "播放中") : Loc::L("READY", "就绪")));
    DrawArcadePanel(ox + 398.0f, 34.0f, 62.0f, 15.0f,
                    playing ? Color4{0.12f, 0.44f, 0.28f, 0.96f} : Color4{0.26f, 0.22f, 0.36f, 0.94f},
                    playing ? Color4{0.07f, 0.26f, 0.16f, 0.96f} : Color4{0.14f, 0.12f, 0.22f, 0.94f},
                    playing ? Color4{0.42f, 0.96f, 0.62f, 0.92f} : Color4{0.58f, 0.62f, 0.78f, 0.80f}, 0.0f);
    DrawTextCenteredInBox(font, ox + 398.0f, 34.0f, 62.0f, 15.0f, stLbl, 0.19f,
                          playing ? Color4{0.80f, 1.0f, 0.86f, 1.0f} : Color4{0.88f, 0.88f, 0.96f, 1.0f}, 2.0f, 1.0f);

    // 16-Band Goertzel Spectrum Bars + Peak Caps
    float bands[16]{};
    m_world.GetAudio().GetSpectrumBands(bands);
    WinPlatform::DrawQuad(ox + 17.0f, 51.0f, 446.0f, 36.0f, UiTheme::MapBorder({0.34f, 0.48f, 0.70f, 0.72f}, false));
    WinPlatform::DrawQuad(ox + 18.0f, 52.0f, 444.0f, 34.0f, UiTheme::MapRecessWell({0.02f, 0.04f, 0.09f, 0.88f}));
    for (int i = 0; i < 16; ++i) {
        float bx = ox + 20.0f + i * 27.6f;
        float bw = 24.0f;
        float h = std::max(2.0f, bands[i] * 30.0f);
        float by = 85.0f - h;
        float t = (float)i / 15.0f;
        Color4 botCol, topCol, capCol;
        if (UiTheme::IsLightSkin()) {
            Color4 c0{0.62f, 0.26f, 0.18f, 0.96f}; // terracotta
            Color4 c1{0.70f, 0.50f, 0.22f, 0.96f}; // ochre
            Color4 c2{0.34f, 0.48f, 0.28f, 0.96f}; // sage-moss
            Color4 c3{0.24f, 0.40f, 0.48f, 0.96f}; // iron-gall slate-teal
            Color4 mid = (t < 0.333f) ? UiTheme::Lerp(c0, c1, t / 0.333f)
                       : ((t < 0.666f) ? UiTheme::Lerp(c1, c2, (t - 0.333f) / 0.333f)
                                       : UiTheme::Lerp(c2, c3, (t - 0.666f) / 0.334f));
            botCol = { mid.r * 0.78f, mid.g * 0.78f, mid.b * 0.78f, 0.95f };
            topCol = { std::min(1.0f, mid.r * 1.12f), std::min(1.0f, mid.g * 1.12f), std::min(1.0f, mid.b * 1.12f), 0.96f };
            capCol = { 0.48f, 0.19f, 0.11f, 0.92f };
        } else {
            botCol = { 0.14f + 0.24f * t, 0.78f - 0.18f * t, 0.96f - 0.22f * t, 0.95f };
            topCol = { 0.42f + 0.56f * t, 0.96f - 0.44f * t, 0.52f + 0.44f * t, 0.98f };
            capCol = { 1.0f, 0.96f, 0.62f, 0.95f };
        }
        WinPlatform::DrawGradientQuad(bx, by, bw, h, topCol, botCol);
        WinPlatform::DrawQuad(bx, by, bw, 1.2f, {1.0f, 1.0f, 1.0f, 0.60f * UiTheme::GetGlossScale()});
        // Floating peak-hold LED cap
        float ph = std::max(0.0f, m_jukeboxPeakHold[i] * 30.0f);
        if (ph > 2.5f) {
            WinPlatform::DrawQuad(bx, 84.0f - ph, bw, 1.8f, capCol);
        }
    }
    // Subtle horizontal progress bar
    float prog = (totSec > 0.1f) ? (curSec / totSec) : 0.0f;
    DrawProgressBar(ox + 18.0f, 88.5f, 444.0f, 4.0f, prog, {0.48f, 0.96f, 1.0f, 1.0f}, {0.42f, 0.46f, 0.98f, 1.0f});

    // Transport Row (y=95..110)
    DrawArcadeButton(ox + 18.0f, 95.0f, 70.0f, 14.5f, {0.18f, 0.30f, 0.50f, 0.96f}, {0.10f, 0.17f, 0.32f, 0.96f}, {0.44f, 0.72f, 0.96f, 0.88f}, false);
    DrawTextCenteredInBox(font, ox + 18.0f, 95.0f, 70.0f, 14.5f, Loc::L("|< PREV", "|< 上一首"), 0.195f, {1, 1, 1, 1}, 2.0f, 1.0f);
    DrawArcadeButton(ox + 94.0f, 95.0f, 92.0f, 14.5f,
                     paused ? Color4{0.20f, 0.62f, 0.34f, 0.98f} : Color4{0.68f, 0.42f, 0.14f, 0.98f},
                     paused ? Color4{0.10f, 0.36f, 0.18f, 0.98f} : Color4{0.42f, 0.24f, 0.06f, 0.98f},
                     paused ? Color4{0.48f, 0.98f, 0.62f, 0.96f} : Color4{1.0f, 0.80f, 0.34f, 0.96f}, false);
    DrawTextCenteredInBox(font, ox + 94.0f, 95.0f, 92.0f, 14.5f,
                          paused ? Loc::L("PLAY  [P]", "继续  [P]") : Loc::L("PAUSE [P]", "暂停  [P]"), 0.20f, {1, 1, 1, 1}, 2.0f, 1.0f);
    DrawArcadeButton(ox + 192.0f, 95.0f, 70.0f, 14.5f, {0.18f, 0.30f, 0.50f, 0.96f}, {0.10f, 0.17f, 0.32f, 0.96f}, {0.44f, 0.72f, 0.96f, 0.88f}, false);
    DrawTextCenteredInBox(font, ox + 192.0f, 95.0f, 70.0f, 14.5f, Loc::L("NEXT >|", "下一首 >|"), 0.195f, {1, 1, 1, 1}, 2.0f, 1.0f);
    DrawArcadeButton(ox + 268.0f, 95.0f, 78.0f, 14.5f, {0.58f, 0.20f, 0.24f, 0.96f}, {0.34f, 0.10f, 0.13f, 0.96f}, {0.96f, 0.48f, 0.52f, 0.88f}, false);
    DrawTextCenteredInBox(font, ox + 268.0f, 95.0f, 78.0f, 14.5f, Loc::L("STOP SFX", "停止音效"), 0.195f, {1, 1, 1, 1}, 2.0f, 1.0f);
    DrawArcadePanel(ox + 352.0f, 95.0f, 110.0f, 14.5f, {0.03f, 0.05f, 0.11f, 0.95f}, {0.02f, 0.03f, 0.08f, 0.95f}, {0.30f, 0.48f, 0.70f, 0.75f}, 0.0f);
    std::string lastSfxTxt = m_jukeboxLastSfx.empty() ? Loc::L("SFX: READY", "音效: 就绪") : (Loc::L("SFX: ", "音效: ") + m_jukeboxLastSfx);
    DrawTextLeftInBox(font, ox + 356.0f, 95.0f, 102.0f, 14.5f, lastSfxTxt, 0.185f, {0.72f, 0.94f, 1.0f, 1.0f}, 2.0f, 2.0f, 1.0f);

    // Left Deck: Official + Cyber-Ink BGM Tracks (ox+12, 117, 204, 178)
    DrawArcadePanel(ox + 12.0f, 117.0f, 204.0f, 178.0f,
                    {0.05f, 0.08f, 0.17f, 0.95f}, {0.03f, 0.05f, 0.11f, 0.97f},
                    m_jukeboxPanel == 0 ? Color4{1.0f, 0.86f, 0.28f, 0.95f} : Color4{0.34f, 0.48f, 0.70f, 0.80f}, 2.0f, false);
    char bgmHdr[40];
    std::snprintf(bgmHdr, sizeof(bgmHdr), Loc::L("BGM TRACKS (%d)", "背景音乐 (%d)"), (int)bgms.size());
    DrawTextLeftInBox(font, ox + 18.0f, 118.0f, 192.0f, 14.0f,
                      bgmHdr, 0.21f, {0.78f, 0.92f, 1.0f, 1.0f}, 2.0f, 2.0f, 1.0f);
    const int bgmCount = (int)bgms.size();
    const float bgmRowPitch = (bgmCount > 10) ? (158.0f / (float)bgmCount) : 15.8f;
    const float bgmRowH = bgmRowPitch - 1.1f;
    for (int i = 0; i < bgmCount; ++i) {
        float ry = 133.0f + i * bgmRowPitch;
        bool sel = (m_jukeboxPanel == 0 && i == m_jukeboxBgmIdx);
        bool isCur = (curMusicId == bgms[(size_t)i].id);
        DrawArcadePanel(ox + 16.0f, ry, 196.0f, bgmRowH,
                        sel ? Color4{0.22f, 0.42f, 0.74f, 0.96f} : (isCur ? Color4{0.18f, 0.24f, 0.12f, 0.94f} : Color4{0.09f, 0.13f, 0.22f, 0.90f}),
                        sel ? Color4{0.12f, 0.24f, 0.48f, 0.96f} : (isCur ? Color4{0.10f, 0.15f, 0.07f, 0.94f} : Color4{0.05f, 0.08f, 0.15f, 0.90f}),
                        sel ? Color4{1.0f, 0.86f + 0.10f * pulse, 0.28f, 0.98f} : (isCur ? Color4{0.58f, 0.96f, 0.44f, 0.85f} : Color4{0.22f, 0.34f, 0.50f, 0.65f}),
                        0.0f);
        char tb[64];
        std::snprintf(tb, sizeof(tb), "%s%02d  %s", isCur ? "> " : "  ", i + 1, Loc::IsZh() ? bgms[(size_t)i].nameZh : bgms[(size_t)i].nameEn);
        DrawTextLeftInBox(font, ox + 19.0f, ry, 190.0f, bgmRowH, tb, (bgmCount > 10) ? 0.175f : 0.20f,
                          isCur ? Color4{1.0f, 0.96f, 0.50f, 1.0f} : (sel ? Color4{1, 1, 1, 1} : Color4{0.84f, 0.92f, 1.0f, 1.0f}), 2.0f, 2.0f, 0.5f);
    }

    // Right Deck: SFX Soundboard (ox+222, 117, 246, 178)
    DrawArcadePanel(ox + 222.0f, 117.0f, 246.0f, 178.0f,
                    {0.05f, 0.08f, 0.17f, 0.95f}, {0.03f, 0.05f, 0.11f, 0.97f},
                    m_jukeboxPanel == 1 ? Color4{1.0f, 0.86f, 0.28f, 0.95f} : Color4{0.34f, 0.48f, 0.70f, 0.80f}, 2.0f, false);
    const char* catEn[6] = { "ALL", "HERO", "MECH", "ITEM", "ENV", "UI" };
    const char* catZh[6] = { "全部", "动作", "机关", "道具", "环境", "界面" };
    for (int c = 0; c < 6; ++c) {
        bool act = (c == m_jukeboxSfxCat);
        DrawArcadeButton(ox + 226.0f + c * 40.0f, 119.0f, 38.5f, 14.0f,
                         act ? Color4{0.46f, 0.26f, 0.72f, 0.98f} : Color4{0.14f, 0.20f, 0.32f, 0.92f},
                         act ? Color4{0.26f, 0.14f, 0.44f, 0.98f} : Color4{0.08f, 0.12f, 0.20f, 0.92f},
                         act ? Color4{1.0f, 0.72f, 0.98f, 0.96f}  : Color4{0.32f, 0.44f, 0.62f, 0.76f}, act);
        DrawTextCenteredInBox(font, ox + 226.0f + c * 40.0f, 119.0f, 38.5f, 14.0f,
                              Loc::IsZh() ? catZh[c] : catEn[c], 0.19f,
                              act ? Color4{1.0f, 0.96f, 0.62f, 1.0f} : Color4{0.84f, 0.90f, 1.0f, 1.0f}, 1.0f, 1.0f);
    }

    constexpr int kVisSfxRows = 9;
    const int sfxCount = (int)filteredSfx.size();
    const int maxSc = std::max(0, sfxCount - kVisSfxRows);
    const int sc = std::max(0, std::min(maxSc, m_jukeboxSfxScroll));
    for (int r = 0; r < kVisSfxRows; ++r) {
        int li = sc + r;
        if (li >= sfxCount) break;
        const auto& e = allSfx[(size_t)filteredSfx[(size_t)li]];
        float ry = 136.0f + r * 17.0f;
        bool sel = (m_jukeboxPanel == 1 && li == m_jukeboxSfxIdx);
        DrawArcadePanel(ox + 226.0f, ry, 230.0f, 15.5f,
                        sel ? Color4{0.22f, 0.44f, 0.74f, 0.96f} : Color4{0.09f, 0.13f, 0.22f, 0.90f},
                        sel ? Color4{0.12f, 0.26f, 0.48f, 0.96f} : Color4{0.05f, 0.08f, 0.15f, 0.90f},
                        sel ? Color4{1.0f, 0.86f + 0.10f * pulse, 0.28f, 0.98f} : Color4{0.24f, 0.36f, 0.54f, 0.66f},
                        0.0f);
        char sb[64];
        std::snprintf(sb, sizeof(sb), "%02d  %s", li + 1, Loc::IsZh() ? e.nameZh : e.nameEn);
        DrawTextLeftInBox(font, ox + 230.0f, ry, 180.0f, 15.5f, sb, 0.20f,
                          sel ? Color4{1.0f, 0.96f, 0.52f, 1.0f} : Color4{0.88f, 0.94f, 1.0f, 1.0f}, 2.0f, 2.0f, 1.0f);
        DrawTextCenteredInBox(font, ox + 412.0f, ry, 40.0f, 15.5f, Loc::IsZh() ? "试听" : "PLAY", 0.18f,
                              sel ? Color4{0.52f, 1.0f, 0.72f, 1.0f} : Color4{0.54f, 0.82f, 0.98f, 0.90f}, 1.0f, 1.0f);
    }
    // Minimalist scrollbar
    WinPlatform::DrawQuad(ox + 459.0f, 136.0f, 4.0f, 152.0f, UiTheme::MapRecessWell({0.06f, 0.10f, 0.18f, 0.92f}));
    if (sfxCount > 0) {
        float thumbH = std::max(14.0f, 152.0f * (float)std::min(kVisSfxRows, sfxCount) / (float)sfxCount);
        float thumbY = 136.0f + ((maxSc > 0) ? ((152.0f - thumbH) * (float)sc / (float)maxSc) : 0.0f);
        WinPlatform::DrawQuad(ox + 459.0f, thumbY, 4.0f, thumbH, UiTheme::MapAccentFill({0.46f, 0.78f, 1.0f, 0.88f}));
    }

    // Bottom Hint Bar
    DrawBottomBar(baseW, 296.0f, 24.0f);
    DrawTextCenteredInBox(font, ox, 296.0f, 480.0f, 24.0f,
                          Loc::L("TAB/L-R: DECK  -  UP/DN: SELECT  -  ENTER/SPACE: PLAY  -  P: PAUSE  -  ESC: MENU",
                                 "TAB/左右: 切区  -  上下: 选曲  -  回车/空格: 播放  -  P: 暂停  -  ESC: 返回"),
                          0.225f, {0.84f, 0.92f, 1.0f, 1.0f}, 10.0f, 2.0f);
}

void GameApp::UpdateMiniJukebox(float dt) {
    float bands[16]{};
    m_world.GetAudio().GetSpectrumBands(bands);
    for (int i = 0; i < 16; ++i) {
        if (bands[i] > m_miniJukeboxPeakHold[i]) m_miniJukeboxPeakHold[i] = bands[i];
        else m_miniJukeboxPeakHold[i] = std::max(0.0f, m_miniJukeboxPeakHold[i] - 0.60f * dt);
    }
}

void GameApp::DrawMiniJukeboxOverlay() {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float pw = 264.0f, ph = 58.0f;
    const float px = (baseW - pw) * 0.5f;
    const float py = 236.0f;
    const HgeFont& font = m_world.GetFont();
    const auto& bgms = AudioSystem::GetJukeboxBgmCatalog();
    const bool isAuto = (m_inGameBgmTrackIdx < 0);
    const bool paused = m_world.GetAudio().IsMusicPaused();
    const std::string& curId = m_world.GetAudio().GetCurrentMusic();
    int dispIdx = 0;
    for (size_t i = 0; i < bgms.size(); ++i) {
        if (curId == bgms[i].id) { dispIdx = (int)i; break; }
    }
    if (!isAuto && m_inGameBgmTrackIdx < (int)bgms.size()) dispIdx = m_inGameBgmTrackIdx;
    const auto& entry = bgms[(size_t)std::max(0, std::min((int)bgms.size() - 1, dispIdx))];
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);

    const Color4 accent = isAuto ? Color4{0.42f, 0.88f, 1.0f, 1.0f} : Color4{1.0f, 0.84f, 0.28f, 1.0f};
    DrawFrostedDock(px, py, pw, ph, accent, 0.78f);

    char hdr[96];
    std::snprintf(hdr, sizeof(hdr), "%s  %02d/%02d  %s",
                  isAuto ? Loc::L("AUTO", "跟随关卡") : Loc::L("TRACK", "点歌"),
                  dispIdx + 1, (int)bgms.size(),
                  Loc::IsZh() ? entry.nameZh : entry.nameEn);
    DrawHudTextLeft(font, px + 7.0f, py + 2.0f, 13.0f, hdr, 0.185f,
                    isAuto ? Color4{0.72f, 0.96f, 1.0f, 0.95f} : Color4{1.0f, 0.92f, 0.48f, 0.96f}, pw - 30.0f);

    bool hovX = PointInRect(mx, my, px + pw - 18.0f, py + 2.5f, 14.0f, 12.0f);
    DrawHudGhostBtn(px + pw - 18.0f, py + 2.5f, 14.0f, 12.0f, hovX, false, {1.0f, 0.46f, 0.48f, 1.0f});
    DrawHudTextCentered(font, px + pw - 18.0f, py + 2.5f, 14.0f, 12.0f, "X", 0.175f, {0.95f, 0.95f, 1.0f, 0.90f}, 1.0f);

    // Compact live 16-band spectrum analyzer (py + 17..36)
    float bands[16]{};
    m_world.GetAudio().GetSpectrumBands(bands);
    if (m_world.GetAudioBassLevel() > 0.01f && bands[0] < 0.02f) {
        float b = m_world.GetAudioBassLevel();
        for (int i = 0; i < 16; ++i) {
            float env = 1.0f - (float)i / 18.0f;
            float wave = 0.65f + 0.35f * std::sin(m_uiAnimTimer * (6.0f + i * 0.7f) + (float)i);
            bands[i] = std::max(bands[i], std::min(1.0f, b * env * wave));
        }
    }
    WinPlatform::DrawQuad(px + 6.0f, py + 17.0f, pw - 12.0f, 19.0f, {0.01f, 0.02f, 0.05f, 0.44f});
    for (int i = 0; i < 16; ++i) {
        float bx = px + 8.5f + i * 15.5f;
        float bw = 13.0f;
        float h = std::max(1.5f, bands[i] * 16.0f);
        float t = (float)i / 15.0f;
        Color4 botC{ 0.14f + 0.26f * t, 0.80f - 0.16f * t, 0.98f - 0.22f * t, 0.88f };
        Color4 topC{ 0.44f + 0.56f * t, 0.96f - 0.44f * t, 0.52f + 0.44f * t, 0.96f };
        WinPlatform::DrawGradientQuad(bx, py + 35.0f - h, bw, h, topC, botC);
        float peakH = std::max(0.0f, m_miniJukeboxPeakHold[i] * 16.0f);
        if (peakH > 2.0f) {
            WinPlatform::DrawQuad(bx, py + 34.2f - peakH, bw, 1.0f, {1.0f, 0.96f, 0.62f, 0.90f});
        }
    }

    // Bottom ghost control row (y = py + 39, h = 15)
    const float ry = py + 39.0f;
    auto drawMjbBtn = [&](float x, float w, const char* lbl, bool active, const Color4& aCol, const Color4& txtCol) {
        bool hov = PointInRect(mx, my, x, ry, w, 15.0f);
        DrawHudGhostBtn(x, ry, w, 15.0f, hov, active, aCol);
        DrawHudTextCentered(font, x, ry, w, 15.0f, lbl, 0.175f, txtCol, 2.0f);
    };
    drawMjbBtn(px + 6.0f,   38.0f, Loc::L("AUTO", "默认"), isAuto, {0.38f, 1.0f, 0.62f, 1.0f},
               isAuto ? Color4{0.62f, 1.0f, 0.76f, 1.0f} : Color4{0.88f, 0.92f, 0.98f, 0.88f});
    drawMjbBtn(px + 47.0f,  20.0f, "|<", false, {0.48f, 0.88f, 1.0f, 1.0f}, {0.92f, 0.96f, 1.0f, 0.92f});
    drawMjbBtn(px + 70.0f,  42.0f, paused ? Loc::L("PLAY", "播放") : Loc::L("PAUSE", "暂停"),
               true, paused ? Color4{0.38f, 1.0f, 0.62f, 1.0f} : Color4{1.0f, 0.80f, 0.34f, 1.0f}, {1.0f, 0.98f, 0.90f, 0.98f});
    drawMjbBtn(px + 115.0f, 20.0f, ">|", false, {0.48f, 0.88f, 1.0f, 1.0f}, {0.92f, 0.96f, 1.0f, 0.92f});

    char beatLbl[32];
    if (m_save.vfxAudioReactive <= 0.01f) std::snprintf(beatLbl, sizeof(beatLbl), "%s", Loc::L("BEAT:OFF", "律动:关"));
    else std::snprintf(beatLbl, sizeof(beatLbl), Loc::L("BEAT:%.0f%%", "律动:%.0f%%"), m_save.vfxAudioReactive * 100.0f);
    bool beatOn = (m_save.vfxAudioReactive > 0.01f);
    drawMjbBtn(px + 138.0f, 68.0f, beatLbl, beatOn, {0.82f, 0.56f, 1.0f, 1.0f},
               beatOn ? Color4{1.0f, 0.94f, 0.68f, 0.98f} : Color4{0.78f, 0.84f, 0.92f, 0.82f});
    drawMjbBtn(px + 209.0f, 49.0f, Loc::L("STUDIO", "完整室"), false, {0.48f, 0.88f, 1.0f, 1.0f}, {0.76f, 0.95f, 1.0f, 0.92f});
}

void GameApp::Draw() {
    auto drawFade = [&]() {
        if (m_fontModalOpen) DrawFontModal();
        if (m_tuningModalOpen) DrawTuningModal();
        if (m_controlsModal.IsOpen()) {
            float cmx = 0.0f, cmy = 0.0f;
            WinPlatform::GetMousePos(cmx, cmy);
            m_controlsModal.Draw(m_inputConfig, m_world.GetFont(),
                                 WinPlatform::GetBaseVirtualWidth(), WinPlatform::GetBaseVirtualHeight(),
                                 cmx, cmy, GetActiveUiSkin());
        }
        DrawActionToast();
        if (m_fadeAlpha > 0.005f) {
            WinPlatform::SetOrthoProjection(WinPlatform::GetBaseVirtualWidth(), WinPlatform::GetBaseVirtualHeight());
            WinPlatform::DrawQuad(0.0f, 0.0f, WinPlatform::GetBaseVirtualWidth(), WinPlatform::GetBaseVirtualHeight(),
                                  {0.02f, 0.03f, 0.06f, m_fadeAlpha});
        }
    };

    if (m_screen == AppScreen::Launcher) {
        DrawLauncher();
        DrawMissionToast();
        drawFade();
        return;
    }
    if (m_screen == AppScreen::MainMenu) {
        DrawMainMenu();
        DrawMissionToast();
        drawFade();
        return;
    }
    if (m_screen == AppScreen::InkHub) {
        DrawInkHub();
        DrawMissionToast();
        drawFade();
        return;
    }
    if (m_screen == AppScreen::WorldSelect) {
        DrawWorldSelect();
        DrawMissionToast();
        drawFade();
        return;
    }
    if (m_screen == AppScreen::LevelSelect) {
        DrawLevelSelect();
        DrawMissionToast();
        drawFade();
        return;
    }
    if (m_screen == AppScreen::CharacterShop) {
        DrawCharacterShop();
        DrawMissionToast();
        drawFade();
        return;
    }
    if (m_screen == AppScreen::SecretsGallery) {
        DrawSecretsGallery();
        DrawMissionToast();
        drawFade();
        return;
    }
    if (m_screen == AppScreen::MissionsList) {
        DrawMissionsList();
        DrawMissionToast();
        drawFade();
        return;
    }
    if (m_screen == AppScreen::Jukebox) {
        DrawJukebox();
        DrawMissionToast();
        drawFade();
        return;
    }
    if (m_screen == AppScreen::InkLevelEditor) {
        m_inkEditor.Draw(m_world, m_world.GetFont());
        drawFade();
        return;
    }
    if (m_screen == AppScreen::LevelEditor) {
        m_editor.Draw(m_world.GetAtlases(), m_world.GetFont());
        drawFade();
        return;
    }

    m_world.Draw(m_debugOverlay);

    const bool inkStageActive = m_inkSession.IsActive();
    const bool inkHud = inkStageActive ? m_inkSession.IsLightHudSurface(m_world) : m_world.IsInkWashMode();

    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const HgeFont& font = m_world.GetFont();
    auto& atl = m_world.GetAtlases();
    float hMx = 0.0f, hMy = 0.0f;
    WinPlatform::GetMousePos(hMx, hMy);
    const bool allowHudHover = (m_screen == AppScreen::Playing);

    if (inkStageActive) {
        m_inkSession.DrawPlayingHud(m_world, font, baseW);
    } else if (!m_world.IsMiniGame()) {
        if (inkHud) {
            WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 34.0f,
                                          {0.96f, 0.94f, 0.88f, 0.92f}, {0.96f, 0.94f, 0.88f, 0.0f});
            WinPlatform::DrawGradientQuad(0.0f, 286.0f, baseW, 34.0f,
                                          {0.96f, 0.94f, 0.88f, 0.0f}, {0.96f, 0.94f, 0.88f, 0.90f});
        } else {
            WinPlatform::DrawGradientQuad(0.0f, 0.0f, baseW, 24.0f,
                                          {0.02f, 0.04f, 0.08f, 0.36f}, {0.02f, 0.04f, 0.08f, 0.0f});
            WinPlatform::DrawGradientQuad(0.0f, 297.0f, baseW, 23.0f,
                                          {0.02f, 0.04f, 0.08f, 0.0f}, {0.02f, 0.04f, 0.08f, 0.38f});
        }

        std::string lbl;
        if (m_editorPlaytest) {
            std::string dn = m_editor.GetCurrentLevelDisplayName();
            if (dn.size() > 9) dn = dn.substr(0, 8) + ".";
            lbl = std::string(Loc::L("CUST:", "自制:")) + dn;
        } else {
            lbl = FormatCurrentLevelLabel();
        }
        auto drawHudSep = [inkHud](float x) {
            WinPlatform::DrawQuad(x, 6.8f, 0.8f, 7.2f,
                                  inkHud ? Color4{0.20f, 0.20f, 0.18f, 0.36f} : Color4{1.0f, 1.0f, 1.0f, 0.28f});
        };
        float cx = 7.0f;
        if (m_rushActive) {
            char rHdr[48];
            std::snprintf(rHdr, sizeof(rHdr), Loc::L("RUSH %d/%d", "连战 %d/%d"), m_rushLevelIdx + 1, (int)ActiveLevelList().size());
            cx += DrawHudTextLeft(font, cx, 3.0f, 14.0f, rHdr, 0.195f, {1.0f, 0.88f, 0.32f, 0.96f}, 86.0f, inkHud) + 6.0f;
            drawHudSep(cx); cx += 6.0f;
            int mins = (int)(m_rushTotalTime / 60.0f);
            float secs = m_rushTotalTime - (float)mins * 60.0f;
            char rtBuf[32];
            std::snprintf(rtBuf, sizeof(rtBuf), "%02d:%05.2f", mins, secs);
            cx += DrawHudTextLeft(font, cx, 3.0f, 14.0f, rtBuf, 0.195f, {0.48f, 1.0f, 0.64f, 0.95f}, 68.0f, inkHud) + 6.0f;
            drawHudSep(cx); cx += 6.0f;
            char rdBuf[24];
            std::snprintf(rdBuf, sizeof(rdBuf), "D %d", m_rushTotalDeaths);
            cx += DrawHudTextLeft(font, cx, 3.0f, 14.0f, rdBuf, 0.19f, {1.0f, 0.86f, 0.86f, 0.90f}, 36.0f, inkHud) + 6.0f;
            drawHudSep(cx); cx += 6.0f;
            DrawHudTextLeft(font, cx, 3.0f, 14.0f, lbl, 0.185f, {0.86f, 0.94f, 1.0f, 0.88f}, 80.0f, inkHud);
        } else {
            cx += DrawHudTextLeft(font, cx, 3.0f, 14.0f, lbl, 0.195f, {0.95f, 0.97f, 1.0f, 0.92f}, 96.0f, inkHud) + 6.0f;
            drawHudSep(cx); cx += 6.0f;

            // Live pace medal/star icon + time
            float t = m_world.GetLevelTime();
            char tBuf[32];
            Color4 tCol{ 1.0f, 0.78f, 0.70f, 0.92f };
            if (t <= m_world.GetStarTimeGold()) {
                atl.DrawSprite("2x_fxend_goldpad", cx, 6.2f, 11.0f, 8.0f);
                cx += 13.0f;
                tCol = { 1.0f, 0.90f, 0.30f, 0.98f };
                std::snprintf(tBuf, sizeof(tBuf), "%.1f/%.1f", t, m_world.GetStarTimeGold());
            } else if (t <= m_world.GetStarTime3()) {
                atl.DrawSpriteCentered("2x_fxend_star", cx + 4.5f, 10.0f, 0.095f, 0.095f);
                cx += 11.0f;
                tCol = { 0.48f, 1.0f, 0.60f, 0.96f };
                std::snprintf(tBuf, sizeof(tBuf), "%.1f/%.0f", t, m_world.GetStarTime3());
            } else if (t <= m_world.GetStarTime2()) {
                atl.DrawSpriteCentered("2x_fxend_star", cx + 4.5f, 10.0f, 0.09f, 0.09f, 0.0f, {1.0f, 0.88f, 0.38f, 0.95f});
                cx += 11.0f;
                tCol = { 1.0f, 0.86f, 0.36f, 0.95f };
                std::snprintf(tBuf, sizeof(tBuf), "%.1f/%.0f", t, m_world.GetStarTime2());
            } else {
                std::snprintf(tBuf, sizeof(tBuf), "%.1fs", t);
            }
            cx += DrawHudTextLeft(font, cx, 3.0f, 14.0f, tBuf, 0.195f, tCol, 72.0f, inkHud) + 7.0f;
            drawHudSep(cx); cx += 6.0f;

            char dBuf[24];
            std::snprintf(dBuf, sizeof(dBuf), "D %d", m_world.GetDeaths());
            cx += DrawHudTextLeft(font, cx, 3.0f, 14.0f, dBuf, 0.19f, {1.0f, 0.86f, 0.86f, 0.88f}, 36.0f, inkHud) + 7.0f;

            if (m_world.HasExitDoor()) {
                drawHudSep(cx); cx += 6.0f;
                atl.DrawSpriteCentered("2x_gui_mushroom", cx + 5.0f, 10.0f, 0.24f, 0.24f);
                cx += 12.0f;
                char mBuf[24];
                std::snprintf(mBuf, sizeof(mBuf), "%d/%d", m_world.GetCollected(), m_world.GetTotalCollectibles());
                DrawHudTextLeft(font, cx, 3.0f, 14.0f, mBuf, 0.195f, {1.0f, 0.94f, 0.46f, 0.96f}, 42.0f, inkHud);
            } else {
                drawHudSep(cx); cx += 6.0f;
                DrawHudTextLeft(font, cx, 3.0f, 14.0f, Loc::L("SANDBOX", "沙盒"), 0.185f, {0.68f, 0.92f, 1.0f, 0.90f}, 54.0f, inkHud);
            }
        }

        // Bottom-left diegetic floating hero portrait + ability cooldown + icon powerups (ZERO boxes!)
        const int curChar = std::max(0, std::min(7, m_world.GetCharacter()));
        float bx = 7.0f;
        atl.DrawSprite(kShopChars[curChar].openSprite, bx, 302.5f, 13.0f, 14.0f);
        bx += 17.0f;

        if (m_world.GetSpecialMaxCooldown() > 0.05f) {
            float cd = m_world.GetSpecialCooldown();
            float pct = 1.0f - std::min(1.0f, cd / m_world.GetSpecialMaxCooldown());
            WinPlatform::DrawQuad(bx - 0.6f, 307.9f, 33.2f, 4.7f, {0.02f, 0.04f, 0.08f, 0.56f});
            WinPlatform::DrawQuad(bx, 308.5f, 32.0f * pct, 3.5f,
                                  (cd <= 0.01f) ? Color4{0.38f, 1.0f, 0.56f, 0.96f} : Color4{1.0f, 0.68f, 0.24f, 0.96f});
            bx += 38.0f;
        }

        // Shield icon + count
        const bool shOn = m_world.HasActiveShield();
        const float shAlpha = (shOn || m_save.shieldCount > 0) ? 0.96f : 0.46f;
        atl.DrawSprite("2x_shop_ico_shield", bx, 303.5f, 12.0f, 12.0f, false, 0.0f,
                       shOn ? Color4{0.48f, 1.0f, 1.0f, 1.0f} : Color4{1.0f, 1.0f, 1.0f, shAlpha});
        bx += 13.5f;
        char shNum[16];
        std::snprintf(shNum, sizeof(shNum), "%d", m_save.shieldCount);
        bx += DrawHudTextLeft(font, bx, 302.5f, 14.0f, shNum, 0.19f,
                              shOn ? Color4{0.42f, 1.0f, 1.0f, 1.0f} : Color4{0.96f, 0.97f, 1.0f, shAlpha}, 24.0f, inkHud) + 2.0f;
        bx += DrawHudTextLeft(font, bx, 304.2f, 12.0f, "E", 0.145f, {0.80f, 0.88f, 0.96f, shAlpha * 0.62f}, 12.0f, inkHud) + 8.0f;

        // Slow-Mo stopwatch icon + count / remaining time
        const bool slOn = m_world.IsTimeSlowActive();
        const float slAlpha = (!m_rushActive && (slOn || m_save.slowMoCount > 0)) ? 0.96f : 0.44f;
        atl.DrawSprite("2x_shop_ico_time", bx, 303.5f, 12.0f, 12.0f, false, 0.0f,
                       slOn ? Color4{0.52f, 0.92f, 1.0f, 1.0f} : Color4{1.0f, 1.0f, 1.0f, slAlpha});
        bx += 13.5f;
        char slNum[20];
        if (m_rushActive) std::snprintf(slNum, sizeof(slNum), "%s", "-");
        else if (slOn)    std::snprintf(slNum, sizeof(slNum), "%.1fs", m_world.GetTimeSlowRemaining());
        else              std::snprintf(slNum, sizeof(slNum), "%d", m_save.slowMoCount);
        bx += DrawHudTextLeft(font, bx, 302.5f, 14.0f, slNum, 0.19f,
                              slOn ? Color4{0.50f, 0.92f, 1.0f, 1.0f} : Color4{0.96f, 0.97f, 1.0f, slAlpha}, 34.0f, inkHud) + 2.0f;
        if (!m_rushActive) {
            bx += DrawHudTextLeft(font, bx, 304.2f, 12.0f, "F", 0.145f, {0.80f, 0.88f, 0.96f, slAlpha * 0.62f}, 12.0f, inkHud) + 8.0f;
        }

        // Magnet icon (only when active)
        if (m_world.IsMagnetEnabled()) {
            atl.DrawSprite("2x_shop_ico_magnet", bx, 303.5f, 12.0f, 12.0f, false, 0.0f, {1.0f, 0.92f, 0.44f, 0.98f});
        }

        // Bottom-right quiet borderless context whisper (underline only for active modes)
        char rPill[48];
        Color4 rPillCol = inkHud ? Color4{ 0.92f, 0.95f, 1.0f, 0.88f } : Color4{ 0.92f, 0.95f, 1.0f, 0.56f };
        float rSc = 0.17f;
        bool rHighlight = false;
        if (m_world.GetTuning().HasGameplayModifiers()) {
            std::snprintf(rPill, sizeof(rPill), Loc::L("SANDBOX %d · %s", "沙盒 %d · %s"),
                          m_world.GetTuning().CountModified(), m_editorPlaytest ? "F6" : "F5");
            rPillCol = { 1.0f, 0.82f, 0.30f, 0.94f };
            rSc = 0.185f;
            rHighlight = true;
        } else if (m_world.HasCheckpoint()) {
            std::snprintf(rPill, sizeof(rPill), "%s", Loc::L("PRACTICE · L:CLR", "练习中 · L:清除"));
            rPillCol = { 0.42f, 0.96f, 1.0f, 0.94f };
            rSc = 0.185f;
            rHighlight = true;
        } else if (m_rushActive) {
            std::snprintf(rPill, sizeof(rPill), "%s", Loc::L("PURE RUSH · R:RETRY", "纯净连战 · R:重开"));
            rPillCol = { 1.0f, 0.88f, 0.38f, 0.94f };
            rSc = 0.185f;
            rHighlight = true;
        } else if (m_editorPlaytest) {
            std::snprintf(rPill, sizeof(rPill), "%s", Loc::L("PLAYTEST · F5:EDIT", "试玩中 · F5:编辑"));
            rPillCol = { 0.50f, 1.0f, 0.62f, 0.94f };
            rSc = 0.185f;
            rHighlight = true;
        } else if (m_world.IsGhostEnabled() && m_world.HasPbGhost()) {
            std::snprintf(rPill, sizeof(rPill), Loc::L("PB %.2fs", "最佳 %.2fs"), m_world.GetPbGhostTime());
            rPillCol = { 0.54f, 0.96f, 1.0f, 0.90f };
            rSc = 0.185f;
            rHighlight = true;
        } else {
            std::snprintf(rPill, sizeof(rPill), "%s", Loc::L("Q · K · F5", "Q 换人 · K 存档 · F5 调试"));
        }
        float rw = DrawHudTextRight(font, baseW - 7.0f, 303.0f, 13.0f, rPill, rSc, rPillCol, 160.0f, inkHud);
        if (rHighlight) {
            WinPlatform::DrawQuad(baseW - 7.0f - rw, 315.4f, rw, 1.2f,
                                  {rPillCol.r, rPillCol.g, rPillCol.b, 0.72f});
        }
    }

    // Quiet borderless ghost controls anchored top-right (visible box ONLY on hover/active!)
    const float musicBtnX = baseW - 88.0f;
    const float pauseBtnX = baseW - 58.0f;
    const float mapBtnX   = baseW - 34.0f;
    const char* mapLbl    = (m_editorPlaytest || m_inkEditorPlaytest) ? Loc::L("EDIT", "编辑") : (inkStageActive ? Loc::L("STAGES", "选关") : Loc::L("MAP", "地图"));
    const bool mActive    = (m_miniJukeboxOpen || m_inGameBgmTrackIdx >= 0);
    const bool hovMusic   = allowHudHover && PointInRect(hMx, hMy, musicBtnX, 0.0f, 26.0f, 20.0f);
    const bool hovPause   = allowHudHover && PointInRect(hMx, hMy, pauseBtnX, 0.0f, 22.0f, 20.0f);
    const bool hovMap     = allowHudHover && PointInRect(hMx, hMy, mapBtnX, 0.0f, 30.0f, 20.0f);

    DrawHudGhostBtn(musicBtnX, 3.0f, 26.0f, 15.0f, hovMusic, mActive, {1.0f, 0.86f, 0.30f, 1.0f});
    {
        bool musPlaying = m_world.GetAudio().IsMusicPlaying() && !m_world.GetAudio().IsMusicPaused();
        float eq0 = musPlaying ? (3.0f + 4.0f * (0.5f + 0.5f * std::sin(m_uiAnimTimer * 7.2f))) : 3.2f;
        float eq1 = musPlaying ? (3.5f + 5.0f * (0.5f + 0.5f * std::sin(m_uiAnimTimer * 9.0f + 1.1f))) : 5.5f;
        float eq2 = musPlaying ? (3.0f + 3.8f * (0.5f + 0.5f * std::sin(m_uiAnimTimer * 6.3f + 2.3f))) : 4.0f;
        Color4 eqCol = inkHud ? (mActive ? Color4{0.76f, 0.16f, 0.12f, 0.96f} : Color4{0.14f, 0.14f, 0.13f, 0.88f})
                              : (mActive ? Color4{1.0f, 0.90f, 0.36f, 0.96f} : Color4{0.92f, 0.96f, 1.0f, 0.84f});
        Color4 eqSh  = inkHud ? Color4{0.96f, 0.94f, 0.88f, 0.52f} : Color4{0.01f, 0.02f, 0.05f, 0.55f};
        const float eqOx = inkStageActive ? 4.5f : 0.0f;
        WinPlatform::DrawQuad(musicBtnX + 4.7f + eqOx, 14.5f - eq0, 1.8f, eq0, eqSh);
        WinPlatform::DrawQuad(musicBtnX + 4.0f + eqOx, 13.8f - eq0, 1.8f, eq0, eqCol);
        WinPlatform::DrawQuad(musicBtnX + 7.9f + eqOx, 14.5f - eq1, 1.8f, eq1, eqSh);
        WinPlatform::DrawQuad(musicBtnX + 7.2f + eqOx, 13.8f - eq1, 1.8f, eq1, eqCol);
        WinPlatform::DrawQuad(musicBtnX + 11.1f + eqOx, 14.5f - eq2, 1.8f, eq2, eqSh);
        WinPlatform::DrawQuad(musicBtnX + 10.4f + eqOx, 13.8f - eq2, 1.8f, eq2, eqCol);
        if (!inkStageActive) {
            DrawHudTextLeft(font, musicBtnX + 14.5f, 3.0f, 15.0f, "J", 0.175f, eqCol, 10.0f, inkHud);
        }
    }

    DrawHudGhostBtn(pauseBtnX, 3.0f, 22.0f, 15.0f, hovPause, false, {0.72f, 0.90f, 1.0f, 1.0f});
    {
        Color4 pCol = inkHud ? Color4{0.14f, 0.14f, 0.13f, hovPause ? 1.0f : 0.88f}
                             : Color4{0.94f, 0.97f, 1.0f, hovPause ? 1.0f : 0.86f};
        Color4 pSh  = inkHud ? Color4{0.96f, 0.94f, 0.88f, 0.56f}
                             : Color4{0.01f, 0.02f, 0.05f, 0.62f};
        WinPlatform::DrawQuad(pauseBtnX + 8.3f, 7.0f, 2.2f, 8.5f, pSh);
        WinPlatform::DrawQuad(pauseBtnX + 12.9f, 7.0f, 2.2f, 8.5f, pSh);
        WinPlatform::DrawQuad(pauseBtnX + 7.6f, 6.2f, 2.2f, 8.5f, pCol);
        WinPlatform::DrawQuad(pauseBtnX + 12.2f, 6.2f, 2.2f, 8.5f, pCol);
    }

    DrawHudGhostBtn(mapBtnX, 3.0f, 30.0f, 15.0f, hovMap, false, {1.0f, 0.90f, 0.36f, 1.0f});
    DrawHudTextCentered(font, mapBtnX, 3.0f, 30.0f, 15.0f, mapLbl, 0.185f,
                        hovMap ? Color4{1.0f, 0.94f, 0.44f, 1.0f} : Color4{0.95f, 0.96f, 1.0f, 0.88f}, 2.0f, inkHud);

    // Optional real-time Telemetry & FPS / frame-time readout (crisp single-pass with soft backing!)
    if (m_world.GetTuning().showTelemetry && !m_world.IsMiniGame()) {
        DrawTelemetryHud();
    }
    if (m_save.showFps || m_debugOverlay) {
        char fpsBuf[64];
        std::snprintf(fpsBuf, sizeof(fpsBuf), "%.0f FPS  %.1fMS  %dHZ",
                      WinPlatform::GetFps(), WinPlatform::GetFrameTimeMs(),
                      WinPlatform::GetDisplayRefreshRate());
        const float fpsScale = 0.20f;
        const float fpsTw = font.GetStringWidth(fpsBuf, fpsScale);
        const float fpsTh = font.GetLineHeight(fpsScale);
        const float padX = 4.0f, padY = 1.5f;
        const float bx = baseW - 7.0f - fpsTw - padX * 2.0f;
        const float by = 19.5f;
        const float bw = fpsTw + padX * 2.0f;
        const float bh = fpsTh + padY * 2.0f;
        const UiTheme::SkinPalette& fpsPal = UiTheme::GetPalette(
            m_inkSession.IsActive() ? m_inkSession.GetUiSkin() : m_save.uiSkin);
        WinPlatform::DrawQuad(bx, by, bw, bh, {fpsPal.barTop.r, fpsPal.barTop.g, fpsPal.barTop.b, 0.84f});
        WinPlatform::DrawQuad(bx, by + bh - 1.0f, bw, 1.0f, {fpsPal.accent.r, fpsPal.accent.g, fpsPal.accent.b, 0.72f});
        font.Render(bx + padX, by + padY, fpsBuf, fpsScale, fpsPal.isLight ? fpsPal.text : fpsPal.accent);
    }

    if (m_screen == AppScreen::Paused) {
        DrawPausedOverlay();
    } else if (m_screen == AppScreen::LevelComplete) {
        DrawLevelCompleteOverlay();
    } else if (m_screen == AppScreen::Playing && m_miniJukeboxOpen) {
        DrawMiniJukeboxOverlay();
    }

    DrawMissionToast();
    drawFade();
}

void GameApp::Shutdown() {
    FlushPendingZoomSave();
    if (m_audioPlaybackAllowed) {
        m_save.Save();
    }
    m_world.Shutdown();
}
