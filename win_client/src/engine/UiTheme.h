#pragma once
#include "platform/win_platform.h"
#include <algorithm>
#include <cmath>

namespace UiTheme {
    constexpr int kSkinCount = 6;

    enum SkinId : int {
        Arcade  = 0,
        Paper   = 1,
        Factory = 2,
        Cyber   = 3,
        MiniBoy = 4,
        InkWash = 5
    };

    inline int& SkinState() {
        static int s_skin = 0;
        return s_skin;
    }

    inline int GetSkin() { return SkinState(); }

    inline void SetSkin(int idx) {
        if (idx < 0) idx = 0;
        if (idx >= kSkinCount) idx = kSkinCount - 1;
        SkinState() = idx;
    }

    inline bool IsLightSkin() { return SkinState() == Paper || SkinState() == InkWash; }

    inline const char* GetSkinName(int idx, bool zh) {
        static constexpr const char* kEn[kSkinCount] = {
            "ARCADE BLUE", "KRAFT PAPER", "HAZARD STEEL", "CYBER NEON", "MINIBOY LCD", "INK WASH"
        };
        static constexpr const char* kZh[kSkinCount] = {
            "街机蓝金", "手绘牛皮纸", "工业警示", "赛博紫霓虹", "掌机绿像素", "宣纸水墨"
        };
        int i = std::max(0, std::min(kSkinCount - 1, idx));
        return zh ? kZh[i] : kEn[i];
    }

    inline float Clamp01(float v) { return std::max(0.0f, std::min(1.0f, v)); }
    inline float Luma(const Color4& c) { return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b; }
    inline Color4 Lerp(const Color4& a, const Color4& b, float t) {
        float k = Clamp01(t);
        return { a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k, a.a + (b.a - a.a) * k };
    }

    inline float GetGlossScale() {
        const int s = SkinState();
        if (s == InkWash) return 0.14f;
        if (s == Paper || s == MiniBoy) return 0.20f;
        if (s == Factory) return 0.55f;
        return 1.0f;
    }

    inline Color4 MapFrameOutline(float alpha) {
        switch (SkinState()) {
            case InkWash: return { 0.14f, 0.14f, 0.13f, std::max(alpha, 0.92f) };
            case Paper:   return { 0.28f, 0.20f, 0.13f, std::max(alpha, 0.90f) };
            case Factory: return { 0.05f, 0.05f, 0.05f, alpha };
            case Cyber:   return { 0.08f, 0.02f, 0.16f, alpha };
            case MiniBoy: return { 0.03f, 0.09f, 0.03f, alpha };
            default:      return { 0.02f, 0.04f, 0.08f, alpha };
        }
    }

    inline Color4 MapSurface(const Color4& c) {
        const int s = SkinState();
        if (s == Arcade) return c;

        const float lum = Clamp01(Luma(c));
        const float maxCh = std::max(c.r, std::max(c.g, c.b));
        const float minCh = std::min(c.r, std::min(c.g, c.b));
        const float sat = (maxCh > 1e-4f) ? (maxCh - minCh) / maxCh : 0.0f;
        const bool isAmber      = (sat > 0.28f && c.r > c.b * 1.55f && c.g > c.b * 1.40f && c.r >= c.g * 0.95f && c.r <= c.g * 2.15f);
        const bool isRed        = (!isAmber && sat > 0.28f && c.r > c.g * 1.35f && c.r > c.b * 1.35f);
        const bool isGreen      = (sat > 0.25f && c.g > c.r * 1.25f && c.g > c.b * 1.15f);
        const bool isBrightBlue = (sat > 0.28f && c.b > c.r * 1.35f && lum > 0.26f);

        Color4 out = c;
        if (s == InkWash) {
            float t = Clamp01(lum / 0.34f);
            if (isRed) {
                out = Lerp({0.93f, 0.82f, 0.79f, 1.0f}, {0.97f, 0.89f, 0.86f, 1.0f}, t); // faint cinnabar blush
            } else if (isGreen) {
                out = Lerp({0.82f, 0.88f, 0.85f, 1.0f}, {0.89f, 0.93f, 0.90f, 1.0f}, t); // celadon-jade mist
            } else if (isAmber || isBrightBlue) {
                out = Lerp({0.94f, 0.89f, 0.77f, 1.0f}, {0.98f, 0.94f, 0.85f, 1.0f}, t); // warm ivory-gold
            } else {
                out = Lerp({0.91f, 0.89f, 0.84f, 1.0f}, {0.97f, 0.96f, 0.92f, 1.0f}, t); // luminous ivory Xuan paper
            }
            out.a = (c.a > 0.45f) ? std::max(c.a, 0.93f) : c.a;
            return out;
        }
        if (s == Paper) {
            // Cohesive vintage sketchbook / cotton-kraft parchment & subtle earthy watercolor washes
            float t = Clamp01(lum / 0.34f);
            if (isRed) {
                out = Lerp({0.86f, 0.72f, 0.66f, 1.0f}, {0.92f, 0.81f, 0.75f, 1.0f}, t); // dusty terracotta clay
            } else if (isGreen) {
                out = Lerp({0.78f, 0.82f, 0.70f, 1.0f}, {0.86f, 0.89f, 0.78f, 1.0f}, t); // botanical sage linen
            } else if (isAmber) {
                out = Lerp({0.89f, 0.79f, 0.58f, 1.0f}, {0.95f, 0.87f, 0.69f, 1.0f}, t); // warm ochre parchment
            } else if (isBrightBlue) {
                out = Lerp({0.88f, 0.77f, 0.56f, 1.0f}, {0.95f, 0.87f, 0.69f, 1.0f}, t); // honey parchment
            } else {
                out = Lerp({0.84f, 0.76f, 0.62f, 1.0f}, {0.96f, 0.92f, 0.84f, 1.0f}, t); // toasted kraft -> cream parchment
            }
            out.a = (c.a > 0.45f) ? std::max(c.a, 0.92f) : c.a;
            return out;
        }
        if (s == Factory) {
            float t = Clamp01(lum / 0.34f);
            if (isRed)        out = Lerp({0.34f, 0.11f, 0.08f, 1.0f}, {0.58f, 0.19f, 0.13f, 1.0f}, t);
            else if (isGreen) out = Lerp({0.13f, 0.24f, 0.14f, 1.0f}, {0.23f, 0.42f, 0.22f, 1.0f}, t);
            else if (isAmber) out = Lerp({0.36f, 0.25f, 0.05f, 1.0f}, {0.62f, 0.44f, 0.09f, 1.0f}, t);
            else if (isBrightBlue) out = Lerp({0.26f, 0.24f, 0.14f, 1.0f}, {0.42f, 0.36f, 0.16f, 1.0f}, t);
            else              out = Lerp({0.07f, 0.075f, 0.085f, 1.0f}, {0.19f, 0.20f, 0.22f, 1.0f}, t);
            out.a = c.a;
            return out;
        }
        if (s == Cyber) {
            float t = Clamp01(lum / 0.34f);
            if (isRed)        out = Lerp({0.30f, 0.06f, 0.22f, 1.0f}, {0.56f, 0.12f, 0.40f, 1.0f}, t);
            else if (isGreen) out = Lerp({0.06f, 0.24f, 0.28f, 1.0f}, {0.12f, 0.44f, 0.50f, 1.0f}, t);
            else if (isAmber) out = Lerp({0.34f, 0.14f, 0.36f, 1.0f}, {0.58f, 0.22f, 0.56f, 1.0f}, t);
            else if (isBrightBlue) out = Lerp({0.22f, 0.10f, 0.42f, 1.0f}, {0.34f, 0.16f, 0.62f, 1.0f}, t);
            else              out = Lerp({0.06f, 0.03f, 0.13f, 1.0f}, {0.17f, 0.08f, 0.30f, 1.0f}, t);
            out.a = c.a;
            return out;
        }
        // MiniBoy LCD: authentic dark olive interiors so bright chartreuse text pops cleanly
        float t = Clamp01(lum / 0.38f);
        if (isBrightBlue) out = Lerp({0.14f, 0.26f, 0.10f, 1.0f}, {0.22f, 0.38f, 0.12f, 1.0f}, t);
        else if (isAmber) out = Lerp({0.16f, 0.28f, 0.08f, 1.0f}, {0.25f, 0.42f, 0.11f, 1.0f}, t);
        else if (isRed)   out = Lerp({0.15f, 0.22f, 0.08f, 1.0f}, {0.24f, 0.33f, 0.10f, 1.0f}, t);
        else              out = Lerp({0.05f, 0.13f, 0.05f, 1.0f}, {0.15f, 0.28f, 0.10f, 1.0f}, t);
        out.a = c.a;
        return out;
    }

    inline Color4 MapRecessWell(const Color4& c) {
        if (SkinState() == InkWash) {
            return { 0.85f, 0.84f, 0.79f, std::max(c.a, 0.88f) };
        }
        if (SkinState() == Paper) {
            return { 0.77f, 0.69f, 0.56f, std::max(c.a, 0.84f) };
        }
        return MapSurface(c);
    }

    inline Color4 MapAccentFill(const Color4& c) {
        const int s = SkinState();
        if (s == Arcade) return c;

        const float lum = Clamp01(Luma(c));
        const bool isTop = (lum > 0.56f);
        const float maxCh = std::max(c.r, std::max(c.g, c.b));
        const float minCh = std::min(c.r, std::min(c.g, c.b));
        const float sat = (maxCh > 1e-4f) ? (maxCh - minCh) / maxCh : 0.0f;
        const bool isAmber = (sat > 0.28f && c.r > c.b * 1.45f && c.g > c.b * 1.18f && c.r >= c.g * 0.95f);
        const bool isRed   = (!isAmber && sat > 0.28f && c.r > c.g * 1.30f && c.r > c.b * 1.30f);
        const bool isGreen = (sat > 0.25f && c.g > c.r * 1.20f && c.g > c.b * 1.05f);

        if (s == InkWash) {
            if (isGreen) return isTop ? Color4{0.30f, 0.50f, 0.44f, c.a} : Color4{0.20f, 0.37f, 0.32f, c.a};
            if (isAmber || isRed) return isTop ? Color4{0.80f, 0.22f, 0.16f, c.a} : Color4{0.62f, 0.15f, 0.11f, c.a};
            return              isTop ? Color4{0.28f, 0.38f, 0.42f, c.a} : Color4{0.18f, 0.27f, 0.31f, c.a};
        }
        if (s == Paper) {
            if (isGreen) return isTop ? Color4{0.44f, 0.59f, 0.36f, c.a} : Color4{0.31f, 0.45f, 0.25f, c.a};
            if (isAmber) return isTop ? Color4{0.78f, 0.53f, 0.24f, c.a} : Color4{0.61f, 0.36f, 0.15f, c.a};
            if (isRed)   return isTop ? Color4{0.74f, 0.33f, 0.24f, c.a} : Color4{0.56f, 0.22f, 0.16f, c.a};
            return              isTop ? Color4{0.36f, 0.54f, 0.60f, c.a} : Color4{0.23f, 0.39f, 0.46f, c.a};
        }
        if (s == Factory) {
            if (isGreen) return isTop ? Color4{0.50f, 0.84f, 0.32f, c.a} : Color4{0.30f, 0.58f, 0.18f, c.a};
            if (isRed)   return isTop ? Color4{0.92f, 0.36f, 0.18f, c.a} : Color4{0.64f, 0.20f, 0.10f, c.a};
            return              isTop ? Color4{1.00f, 0.82f, 0.16f, c.a} : Color4{0.76f, 0.54f, 0.08f, c.a};
        }
        if (s == Cyber) {
            if (isRed)   return isTop ? Color4{1.00f, 0.34f, 0.82f, c.a} : Color4{0.68f, 0.16f, 0.54f, c.a};
            if (isGreen) return isTop ? Color4{0.30f, 1.00f, 0.80f, c.a} : Color4{0.12f, 0.68f, 0.56f, c.a};
            return              isTop ? Color4{0.30f, 0.96f, 1.00f, c.a} : Color4{0.18f, 0.56f, 0.86f, c.a};
        }
        // MiniBoy LCD
        return isTop ? Color4{0.74f, 0.90f, 0.18f, c.a} : Color4{0.44f, 0.64f, 0.14f, c.a};
    }

    inline Color4 MapBorder(const Color4& c, bool selected = false) {
        const int s = SkinState();
        if (s == Arcade) return c;

        const float maxCh = std::max(c.r, std::max(c.g, c.b));
        const float minCh = std::min(c.r, std::min(c.g, c.b));
        const float sat = (maxCh > 1e-4f) ? (maxCh - minCh) / maxCh : 0.0f;
        const bool isRed   = (sat > 0.28f && c.r > c.g * 1.35f && c.r > c.b * 1.35f);
        const bool isGreen = (sat > 0.25f && c.g > c.r * 1.25f && c.g > c.b * 1.15f);
        const bool isGold  = (sat > 0.28f && c.r > 0.72f && c.g > 0.56f && c.b < 0.45f);

        Color4 out = c;
        if (s == InkWash) {
            if (selected || isGold) out = { 0.76f, 0.17f, 0.13f, c.a };      // cinnabar seal vermilion
            else if (isRed)         out = { 0.70f, 0.20f, 0.16f, c.a };
            else if (isGreen)       out = { 0.24f, 0.44f, 0.38f, c.a };      // celadon-ink
            else                    out = { 0.42f, 0.42f, 0.40f, std::max(c.a, 0.86f) }; // stone-ink
            return out;
        }
        if (s == Paper) {
            if (selected || isGold) out = { 0.68f, 0.27f, 0.17f, c.a };      // antique wax-seal terracotta
            else if (isRed)         out = { 0.62f, 0.26f, 0.20f, c.a };
            else if (isGreen)       out = { 0.36f, 0.48f, 0.28f, c.a };      // muted olive
            else                    out = { 0.50f, 0.39f, 0.28f, std::max(c.a, 0.85f) }; // warm sepia walnut
            return out;
        }
        if (s == Factory) {
            if (selected || isGold) out = { 1.00f, 0.82f, 0.12f, c.a };      // hazard yellow
            else if (isRed)         out = { 0.92f, 0.32f, 0.16f, c.a };
            else if (isGreen)       out = { 0.46f, 0.86f, 0.36f, c.a };
            else                    out = { 0.54f, 0.56f, 0.52f, c.a };      // brushed steel
            return out;
        }
        if (s == Cyber) {
            if (selected || isGold) out = { 0.22f, 0.96f, 1.00f, c.a };      // electric cyan
            else if (isRed)         out = { 1.00f, 0.28f, 0.78f, c.a };      // neon magenta
            else if (isGreen)       out = { 0.28f, 1.00f, 0.76f, c.a };
            else                    out = { 0.58f, 0.30f, 0.92f, c.a };      // ultraviolet
            return out;
        }
        // MiniBoy LCD
        if (selected || isGold) out = { 0.74f, 0.90f, 0.16f, c.a };          // bright DMG lime
        else if (isRed)         out = { 0.58f, 0.72f, 0.14f, c.a };
        else if (isGreen)       out = { 0.62f, 0.80f, 0.15f, c.a };
        else                    out = { 0.34f, 0.52f, 0.15f, c.a };          // olive bezel
        return out;
    }

    inline Color4 MapText(const Color4& c) {
        const int s = SkinState();
        if (s == Arcade) return c;

        const float lum = Clamp01(Luma(c));
        const float maxCh = std::max(c.r, std::max(c.g, c.b));
        const float minCh = std::min(c.r, std::min(c.g, c.b));
        const float sat = (maxCh > 1e-4f) ? (maxCh - minCh) / maxCh : 0.0f;
        const bool isRed    = (sat > 0.25f && c.r > c.g * 1.30f && c.r > c.b * 1.30f);
        const bool isGreen  = (sat > 0.22f && c.g > c.r * 1.22f && c.g > c.b * 1.15f);
        const bool isYellow = (sat > 0.25f && c.r > 0.68f && c.g > 0.58f && c.b < 0.62f);
        const bool isCyan   = (sat > 0.28f && lum > 0.70f && c.b > c.r * 1.22f && c.g > c.r * 1.12f);

        if (s == InkWash) {
            if (isYellow)      return { 0.72f, 0.15f, 0.11f, c.a }; // cinnabar seal red
            if (isRed)         return { 0.68f, 0.14f, 0.11f, c.a }; // deep cinnabar
            if (isGreen)       return { 0.15f, 0.37f, 0.31f, c.a }; // celadon jade
            if (isCyan)        return { 0.18f, 0.29f, 0.36f, c.a }; // slate indigo-ink
            if (lum < 0.72f)   return { 0.42f, 0.42f, 0.40f, c.a }; // ash-ink
            return                    { 0.11f, 0.11f, 0.10f, c.a }; // deep pine-soot ink
        }
        if (s == Paper) {
            // Harmonious editorial fountain-pen ink hierarchy (low saturation, warm organic harmony)
            if (isYellow)      return { 0.48f, 0.19f, 0.11f, c.a }; // deep antique oxblood-chestnut
            if (isRed)         return { 0.54f, 0.17f, 0.14f, c.a }; // deep claret-rust ink
            if (isGreen)       return { 0.20f, 0.36f, 0.20f, c.a }; // muted moss-olive ink
            if (isCyan)        return { 0.18f, 0.30f, 0.40f, c.a }; // iron-gall slate-indigo ink
            if (lum < 0.72f)   return { 0.42f, 0.34f, 0.26f, c.a }; // soft walnut-graphite ink
            return                    { 0.19f, 0.14f, 0.10f, c.a }; // warm espresso-charcoal ink
        }
        if (s == Factory) {
            if (isYellow) return { 1.00f, 0.86f, 0.18f, c.a };
            if (isCyan)   return { 1.00f, 0.76f, 0.30f, c.a };
            if (isGreen)  return { 0.60f, 0.96f, 0.44f, c.a };
            if (isRed)    return { 1.00f, 0.48f, 0.30f, c.a };
            return { std::min(1.0f, c.r * 1.02f), std::min(1.0f, c.g * 0.99f), c.b * 0.90f, c.a };
        }
        if (s == Cyber) {
            if (isYellow) return { 1.00f, 0.90f, 0.42f, c.a };
            if (isRed)    return { 1.00f, 0.42f, 0.86f, c.a };
            if (isGreen)  return { 0.36f, 1.00f, 0.84f, c.a };
            if (isCyan)   return { 0.42f, 0.98f, 1.00f, c.a };
            return { std::min(1.0f, c.r * 0.98f), std::min(1.0f, c.g * 0.94f), std::min(1.0f, c.b * 1.06f), c.a };
        }
        // MiniBoy LCD: authentic bright chartreuse-lime phosphor ramp
        if (isYellow || lum > 0.88f) return { 0.86f, 0.96f, 0.36f, c.a };
        if (lum > 0.65f)             return { 0.70f, 0.84f, 0.24f, c.a };
        return                              { 0.50f, 0.66f, 0.18f, c.a };
    }

    inline void GetTopBarStyle(Color4& topBg, Color4& botBg, Color4& edgeLine, Color4& midLine) {
        switch (SkinState()) {
            case InkWash:
                topBg    = { 0.95f, 0.93f, 0.88f, 0.97f };
                botBg    = { 0.90f, 0.88f, 0.82f, 0.95f };
                edgeLine = { 0.38f, 0.38f, 0.36f, 0.34f };
                midLine  = { 0.76f, 0.17f, 0.13f, 0.82f };
                break;
            case Paper:
                topBg    = { 0.91f, 0.84f, 0.72f, 0.97f };
                botBg    = { 0.84f, 0.76f, 0.62f, 0.95f };
                edgeLine = { 0.46f, 0.35f, 0.24f, 0.36f };
                midLine  = { 0.68f, 0.28f, 0.18f, 0.78f };
                break;
            case Factory:
                topBg    = { 0.08f, 0.085f, 0.095f, 0.96f };
                botBg    = { 0.13f, 0.135f, 0.15f, 0.92f };
                edgeLine = { 0.96f, 0.76f, 0.12f, 0.35f };
                midLine  = { 1.00f, 0.82f, 0.12f, 0.95f };
                break;
            case Cyber:
                topBg    = { 0.07f, 0.03f, 0.16f, 0.95f };
                botBg    = { 0.13f, 0.05f, 0.24f, 0.90f };
                edgeLine = { 0.96f, 0.22f, 0.82f, 0.42f };
                midLine  = { 0.22f, 0.96f, 1.00f, 0.96f };
                break;
            case MiniBoy:
                topBg    = { 0.06f, 0.16f, 0.06f, 0.96f };
                botBg    = { 0.11f, 0.24f, 0.09f, 0.94f };
                edgeLine = { 0.34f, 0.54f, 0.14f, 0.50f };
                midLine  = { 0.72f, 0.88f, 0.16f, 0.92f };
                break;
            default:
                topBg    = { 0.03f, 0.06f, 0.13f, 0.92f };
                botBg    = { 0.05f, 0.09f, 0.18f, 0.80f };
                edgeLine = { 0.20f, 0.68f, 0.92f, 0.18f };
                midLine  = { 1.00f, 0.88f, 0.34f, 0.82f };
                break;
        }
    }

    inline void GetBottomBarStyle(Color4& topBg, Color4& botBg, Color4& edgeLine, Color4& midLine) {
        switch (SkinState()) {
            case InkWash:
                topBg    = { 0.93f, 0.91f, 0.86f, 0.95f };
                botBg    = { 0.88f, 0.86f, 0.80f, 0.97f };
                edgeLine = { 0.38f, 0.38f, 0.36f, 0.34f };
                midLine  = { 0.76f, 0.17f, 0.13f, 0.82f };
                break;
            case Paper:
                topBg    = { 0.86f, 0.78f, 0.64f, 0.95f };
                botBg    = { 0.80f, 0.70f, 0.55f, 0.97f };
                edgeLine = { 0.46f, 0.35f, 0.24f, 0.34f };
                midLine  = { 0.68f, 0.28f, 0.18f, 0.76f };
                break;
            case Factory:
                topBg    = { 0.11f, 0.115f, 0.125f, 0.92f };
                botBg    = { 0.06f, 0.065f, 0.075f, 0.96f };
                edgeLine = { 0.96f, 0.76f, 0.12f, 0.32f };
                midLine  = { 1.00f, 0.82f, 0.12f, 0.90f };
                break;
            case Cyber:
                topBg    = { 0.11f, 0.04f, 0.21f, 0.90f };
                botBg    = { 0.05f, 0.02f, 0.12f, 0.96f };
                edgeLine = { 0.96f, 0.22f, 0.82f, 0.38f };
                midLine  = { 0.22f, 0.96f, 1.00f, 0.92f };
                break;
            case MiniBoy:
                topBg    = { 0.09f, 0.20f, 0.08f, 0.94f };
                botBg    = { 0.04f, 0.12f, 0.04f, 0.96f };
                edgeLine = { 0.34f, 0.54f, 0.14f, 0.48f };
                midLine  = { 0.72f, 0.88f, 0.16f, 0.88f };
                break;
            default:
                topBg    = { 0.04f, 0.07f, 0.15f, 0.84f };
                botBg    = { 0.02f, 0.04f, 0.09f, 0.94f };
                edgeLine = { 0.24f, 0.72f, 0.96f, 0.16f };
                midLine  = { 1.00f, 0.88f, 0.38f, 0.65f };
                break;
        }
    }

    inline void DrawHazardStripeBar(float x, float y, float w, float h, float alpha = 0.92f) {
        if (SkinState() != Factory) return;
        const float segW = 8.0f;
        const Color4 yCol{ 0.98f, 0.78f, 0.10f, alpha };
        const Color4 bCol{ 0.08f, 0.08f, 0.09f, alpha };
        WinPlatform::DrawQuad(x, y, w, h, bCol);
        int idx = 0;
        for (float px = x; px < x + w; px += segW, ++idx) {
            if ((idx & 1) == 0) {
                float dw = std::min(segW, x + w - px);
                WinPlatform::DrawQuad(px, y, dw, h, yCol);
            }
        }
    }
}
