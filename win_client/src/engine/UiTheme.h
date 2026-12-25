#pragma once
#include "platform/win_platform.h"
#include <algorithm>
#include <cmath>

namespace UiTheme {
    constexpr int kSkinCount = 8;

    enum SkinId : int {
        Arcade  = 0,
        Paper   = 1,
        Factory = 2,
        Cyber   = 3,
        MiniBoy = 4,
        InkWash = 5,
        Celeste = 6,
        Yuebai  = 7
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

    inline bool IsLightSkin(int idx = -1) {
        const int s = (idx < 0) ? SkinState() : std::max(0, std::min(kSkinCount - 1, idx));
        return s == Paper || s == InkWash || s == Yuebai;
    }

    inline const char* GetSkinName(int idx, bool zh) {
        static constexpr const char* kEn[kSkinCount] = {
            "ARCADE BLUE", "KRAFT PAPER", "HAZARD STEEL", "CYBER NEON",
            "MINIBOY LCD", "INK WASH",    "CELESTE",      "MIST CELADON"
        };
        static constexpr const char* kZh[kSkinCount] = {
            "街机蓝金", "手绘牛皮纸", "工业警示", "赛博紫霓虹",
            "掌机绿像素", "宣纸水墨", "蔚蓝暮光", "月白黛青"
        };
        int i = std::max(0, std::min(kSkinCount - 1, idx));
        return zh ? kZh[i] : kEn[i];
    }

    struct SkinPalette {
        bool isLight;
        Color4 barTop;
        Color4 barBot;
        Color4 panelTop;
        Color4 panelBot;
        Color4 cardTop;
        Color4 cardBot;
        Color4 btnTop;
        Color4 btnBot;
        Color4 well;
        Color4 rowSelA;
        Color4 rowSelB;
        Color4 text;
        Color4 sub;
        Color4 mute;
        Color4 line;
        Color4 border;
        Color4 primary;
        Color4 primaryBot;
        Color4 primaryBevel;
        Color4 primaryText;
        Color4 accent;
        Color4 accentBevel;
        Color4 accentText;
        Color4 gold;
        Color4 scrim;
        Color4 shadow;
        Color4 heroText;
    };

    inline const SkinPalette& GetPalette(int skinIdx = -1) {
        static const SkinPalette kPalettes[kSkinCount] = {
            // 0: Arcade Blue (街机蓝金)
            { false,
              {0.035f, 0.068f, 0.145f, 0.94f}, {0.025f, 0.048f, 0.105f, 0.96f},
              {0.068f, 0.125f, 0.235f, 0.94f}, {0.040f, 0.078f, 0.155f, 0.96f},
              {0.090f, 0.175f, 0.315f, 0.98f}, {0.048f, 0.098f, 0.190f, 0.98f},
              {0.125f, 0.235f, 0.405f, 0.96f}, {0.075f, 0.145f, 0.265f, 0.97f},
              {0.024f, 0.050f, 0.102f, 0.92f},
              {0.160f, 0.340f, 0.580f, 0.94f}, {0.085f, 0.190f, 0.350f, 0.84f},
              {0.955f, 0.978f, 1.000f, 1.00f}, {0.740f, 0.860f, 0.965f, 0.92f}, {0.490f, 0.620f, 0.760f, 0.86f},
              {0.580f, 0.840f, 1.000f, 0.16f}, {0.340f, 0.720f, 0.950f, 0.52f},
              {0.180f, 0.600f, 0.940f, 0.99f}, {0.100f, 0.420f, 0.740f, 0.99f}, {0.050f, 0.240f, 0.480f, 0.98f}, {1.000f, 0.985f, 0.940f, 1.00f},
              {0.280f, 0.900f, 1.000f, 1.00f}, {0.100f, 0.460f, 0.620f, 0.94f}, {0.040f, 0.100f, 0.160f, 1.00f},
              {1.000f, 0.860f, 0.260f, 1.00f},
              {0.020f, 0.045f, 0.105f, 0.76f}, {0.010f, 0.020f, 0.055f, 0.52f}, {1.000f, 0.985f, 0.940f, 1.00f} },

            // 1: Kraft Paper (手绘牛皮纸, light)
            { true,
              {0.915f, 0.848f, 0.730f, 0.96f}, {0.855f, 0.775f, 0.640f, 0.96f},
              {0.950f, 0.905f, 0.820f, 0.94f}, {0.895f, 0.825f, 0.705f, 0.96f},
              {0.962f, 0.922f, 0.845f, 0.98f}, {0.902f, 0.835f, 0.720f, 0.98f},
              {0.892f, 0.818f, 0.690f, 0.96f}, {0.825f, 0.742f, 0.605f, 0.97f},
              {0.790f, 0.710f, 0.578f, 0.88f},
              {0.855f, 0.745f, 0.600f, 0.96f}, {0.905f, 0.825f, 0.700f, 0.86f},
              {0.190f, 0.140f, 0.100f, 1.00f}, {0.380f, 0.300f, 0.220f, 0.94f}, {0.500f, 0.420f, 0.330f, 0.86f},
              {0.340f, 0.240f, 0.160f, 0.18f}, {0.480f, 0.365f, 0.255f, 0.62f},
              {0.680f, 0.265f, 0.175f, 0.98f}, {0.520f, 0.190f, 0.125f, 0.98f}, {0.340f, 0.115f, 0.075f, 0.96f}, {0.985f, 0.955f, 0.905f, 1.00f},
              {0.215f, 0.405f, 0.475f, 1.00f}, {0.130f, 0.260f, 0.310f, 0.94f}, {0.980f, 0.960f, 0.920f, 1.00f},
              {0.660f, 0.410f, 0.125f, 1.00f},
              {0.880f, 0.815f, 0.695f, 0.74f}, {0.260f, 0.180f, 0.110f, 0.24f}, {0.985f, 0.955f, 0.900f, 1.00f} },

            // 2: Hazard Steel (工业警示)
            { false,
              {0.078f, 0.082f, 0.092f, 0.96f}, {0.055f, 0.058f, 0.068f, 0.97f},
              {0.122f, 0.128f, 0.142f, 0.95f}, {0.078f, 0.082f, 0.092f, 0.97f},
              {0.145f, 0.152f, 0.168f, 0.98f}, {0.088f, 0.092f, 0.104f, 0.98f},
              {0.195f, 0.205f, 0.222f, 0.96f}, {0.130f, 0.136f, 0.148f, 0.97f},
              {0.048f, 0.050f, 0.058f, 0.92f},
              {0.315f, 0.255f, 0.078f, 0.94f}, {0.180f, 0.150f, 0.065f, 0.84f},
              {0.960f, 0.955f, 0.920f, 1.00f}, {0.775f, 0.775f, 0.735f, 0.92f}, {0.545f, 0.545f, 0.515f, 0.86f},
              {0.980f, 0.800f, 0.140f, 0.18f}, {0.560f, 0.580f, 0.540f, 0.58f},
              {0.980f, 0.790f, 0.130f, 0.99f}, {0.820f, 0.600f, 0.080f, 0.99f}, {0.480f, 0.340f, 0.030f, 0.98f}, {0.100f, 0.085f, 0.040f, 1.00f},
              {0.940f, 0.380f, 0.175f, 1.00f}, {0.560f, 0.190f, 0.080f, 0.94f}, {1.000f, 0.970f, 0.940f, 1.00f},
              {1.000f, 0.845f, 0.220f, 1.00f},
              {0.040f, 0.042f, 0.048f, 0.78f}, {0.010f, 0.010f, 0.015f, 0.56f}, {0.990f, 0.975f, 0.920f, 1.00f} },

            // 3: Cyber Neon (赛博紫霓虹)
            { false,
              {0.068f, 0.028f, 0.145f, 0.95f}, {0.045f, 0.018f, 0.105f, 0.96f},
              {0.108f, 0.048f, 0.215f, 0.94f}, {0.062f, 0.026f, 0.138f, 0.96f},
              {0.132f, 0.058f, 0.258f, 0.98f}, {0.072f, 0.030f, 0.160f, 0.98f},
              {0.185f, 0.085f, 0.335f, 0.96f}, {0.115f, 0.050f, 0.225f, 0.97f},
              {0.038f, 0.016f, 0.088f, 0.92f},
              {0.340f, 0.105f, 0.390f, 0.94f}, {0.165f, 0.055f, 0.250f, 0.84f},
              {0.975f, 0.950f, 1.000f, 1.00f}, {0.790f, 0.710f, 0.900f, 0.92f}, {0.555f, 0.470f, 0.680f, 0.86f},
              {0.720f, 0.420f, 1.000f, 0.18f}, {0.620f, 0.320f, 0.940f, 0.56f},
              {1.000f, 0.260f, 0.740f, 0.99f}, {0.760f, 0.140f, 0.540f, 0.99f}, {0.460f, 0.070f, 0.330f, 0.98f}, {1.000f, 0.965f, 0.990f, 1.00f},
              {0.220f, 0.960f, 1.000f, 1.00f}, {0.080f, 0.460f, 0.620f, 0.94f}, {0.030f, 0.090f, 0.130f, 1.00f},
              {1.000f, 0.880f, 0.380f, 1.00f},
              {0.035f, 0.014f, 0.085f, 0.78f}, {0.015f, 0.005f, 0.045f, 0.56f}, {1.000f, 0.970f, 1.000f, 1.00f} },

            // 4: MiniBoy LCD (掌机绿像素)
            { false,
              {0.055f, 0.145f, 0.055f, 0.96f}, {0.038f, 0.108f, 0.038f, 0.97f},
              {0.085f, 0.195f, 0.075f, 0.95f}, {0.052f, 0.138f, 0.048f, 0.97f},
              {0.102f, 0.225f, 0.086f, 0.98f}, {0.062f, 0.155f, 0.055f, 0.98f},
              {0.140f, 0.285f, 0.105f, 0.96f}, {0.090f, 0.200f, 0.075f, 0.97f},
              {0.030f, 0.092f, 0.032f, 0.92f},
              {0.220f, 0.400f, 0.125f, 0.94f}, {0.115f, 0.245f, 0.085f, 0.84f},
              {0.845f, 0.955f, 0.340f, 1.00f}, {0.665f, 0.815f, 0.245f, 0.92f}, {0.440f, 0.605f, 0.175f, 0.86f},
              {0.720f, 0.900f, 0.180f, 0.18f}, {0.420f, 0.620f, 0.170f, 0.58f},
              {0.720f, 0.900f, 0.185f, 0.99f}, {0.520f, 0.720f, 0.130f, 0.99f}, {0.280f, 0.430f, 0.070f, 0.98f}, {0.050f, 0.125f, 0.040f, 1.00f},
              {0.580f, 0.860f, 0.320f, 1.00f}, {0.240f, 0.460f, 0.140f, 0.94f}, {0.040f, 0.110f, 0.035f, 1.00f},
              {0.920f, 0.960f, 0.420f, 1.00f},
              {0.025f, 0.080f, 0.028f, 0.78f}, {0.010f, 0.035f, 0.012f, 0.52f}, {0.880f, 0.970f, 0.420f, 1.00f} },

            // 5: Ink Wash (宣纸水墨, light)
            { true,
              {0.950f, 0.935f, 0.892f, 0.96f}, {0.905f, 0.888f, 0.835f, 0.96f},
              {0.968f, 0.958f, 0.922f, 0.94f}, {0.918f, 0.902f, 0.855f, 0.96f},
              {0.975f, 0.965f, 0.935f, 0.98f}, {0.928f, 0.912f, 0.868f, 0.98f},
              {0.922f, 0.905f, 0.858f, 0.96f}, {0.868f, 0.848f, 0.798f, 0.97f},
              {0.845f, 0.828f, 0.780f, 0.88f},
              {0.870f, 0.852f, 0.802f, 0.96f}, {0.925f, 0.908f, 0.862f, 0.86f},
              {0.115f, 0.115f, 0.108f, 1.00f}, {0.340f, 0.340f, 0.325f, 0.94f}, {0.480f, 0.478f, 0.458f, 0.86f},
              {0.160f, 0.160f, 0.145f, 0.14f}, {0.380f, 0.380f, 0.360f, 0.48f},
              {0.760f, 0.175f, 0.130f, 0.99f}, {0.590f, 0.125f, 0.095f, 0.99f}, {0.380f, 0.075f, 0.055f, 0.96f}, {0.985f, 0.970f, 0.945f, 1.00f},
              {0.195f, 0.395f, 0.340f, 1.00f}, {0.115f, 0.255f, 0.215f, 0.94f}, {0.980f, 0.970f, 0.945f, 1.00f},
              {0.680f, 0.460f, 0.145f, 1.00f},
              {0.935f, 0.920f, 0.875f, 0.76f}, {0.140f, 0.140f, 0.120f, 0.20f}, {0.985f, 0.975f, 0.945f, 1.00f} },

            // 6: Celeste Twilight (蔚蓝暮光)
            { false,
              {0.071f, 0.055f, 0.102f, 0.94f}, {0.063f, 0.047f, 0.094f, 0.95f},
              {0.118f, 0.094f, 0.165f, 0.92f}, {0.075f, 0.058f, 0.106f, 0.95f},
              {0.125f, 0.102f, 0.173f, 0.98f}, {0.082f, 0.063f, 0.118f, 0.98f},
              {0.165f, 0.133f, 0.228f, 0.96f}, {0.110f, 0.088f, 0.156f, 0.97f},
              {0.055f, 0.043f, 0.082f, 0.88f},
              {0.200f, 0.170f, 0.280f, 0.94f}, {0.130f, 0.110f, 0.200f, 0.82f},
              {1.000f, 0.973f, 0.941f, 1.00f}, {0.773f, 0.733f, 0.831f, 0.92f}, {0.545f, 0.502f, 0.620f, 0.86f},
              {1.000f, 0.973f, 0.941f, 0.11f}, {1.000f, 0.973f, 0.941f, 0.18f},
              {1.000f, 0.310f, 0.416f, 0.99f}, {0.860f, 0.200f, 0.320f, 0.99f}, {0.580f, 0.110f, 0.210f, 0.98f}, {1.000f, 0.973f, 0.941f, 1.00f},
              {0.361f, 0.882f, 0.902f, 1.00f}, {0.140f, 0.400f, 0.460f, 0.92f}, {0.060f, 0.100f, 0.140f, 1.00f},
              {1.000f, 0.820f, 0.400f, 1.00f},
              {0.068f, 0.050f, 0.098f, 0.80f}, {0.020f, 0.010f, 0.045f, 0.54f}, {1.000f, 0.973f, 0.941f, 1.00f} },

            // 7: Mist Celadon (月白黛青, light)
            { true,
              {0.953f, 0.945f, 0.925f, 0.96f}, {0.914f, 0.904f, 0.880f, 0.96f},
              {0.965f, 0.958f, 0.940f, 0.94f}, {0.925f, 0.915f, 0.892f, 0.96f},
              {0.972f, 0.966f, 0.950f, 0.98f}, {0.930f, 0.922f, 0.902f, 0.98f},
              {0.928f, 0.920f, 0.898f, 0.96f}, {0.875f, 0.866f, 0.842f, 0.97f},
              {0.858f, 0.848f, 0.824f, 0.90f},
              {0.838f, 0.895f, 0.886f, 0.96f}, {0.902f, 0.935f, 0.928f, 0.86f},
              {0.110f, 0.118f, 0.129f, 1.00f}, {0.365f, 0.376f, 0.396f, 0.94f}, {0.420f, 0.431f, 0.451f, 0.86f},
              {0.118f, 0.125f, 0.133f, 0.13f}, {0.173f, 0.431f, 0.416f, 0.36f},
              {0.761f, 0.231f, 0.169f, 0.99f}, {0.630f, 0.175f, 0.125f, 0.99f}, {0.440f, 0.105f, 0.075f, 0.96f}, {0.990f, 0.975f, 0.960f, 1.00f},
              {0.173f, 0.431f, 0.416f, 1.00f}, {0.095f, 0.275f, 0.265f, 0.94f}, {0.980f, 0.975f, 0.960f, 1.00f},
              {0.650f, 0.486f, 0.196f, 1.00f},
              {0.945f, 0.937f, 0.916f, 0.78f}, {0.118f, 0.125f, 0.133f, 0.16f}, {0.990f, 0.982f, 0.968f, 1.00f} }
        };
        const int s = (skinIdx < 0) ? SkinState() : skinIdx;
        return kPalettes[std::max(0, std::min(kSkinCount - 1, s))];
    }

    inline float Clamp01(float v) { return std::max(0.0f, std::min(1.0f, v)); }
    inline float Luma(const Color4& c) { return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b; }
    inline Color4 Lerp(const Color4& a, const Color4& b, float t) {
        float k = Clamp01(t);
        return { a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k, a.a + (b.a - a.a) * k };
    }

    inline float GetGlossScale() {
        const int s = SkinState();
        if (s == InkWash || s == Yuebai) return 0.14f;
        if (s == Paper || s == MiniBoy) return 0.20f;
        if (s == Factory || s == Celeste) return 0.55f;
        return 1.0f;
    }

    inline Color4 MapFrameOutline(float alpha) {
        switch (SkinState()) {
            case Yuebai:  return { 0.16f, 0.17f, 0.19f, std::max(alpha, 0.88f) };
            case Celeste: return { 0.06f, 0.04f, 0.09f, alpha };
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
        if (s == Yuebai) {
            float t = Clamp01(lum / 0.34f);
            if (isRed)        out = Lerp({0.95f, 0.87f, 0.85f, 1.0f}, {0.98f, 0.92f, 0.90f, 1.0f}, t);
            else if (isGreen) out = Lerp({0.84f, 0.90f, 0.89f, 1.0f}, {0.91f, 0.95f, 0.94f, 1.0f}, t);
            else if (isAmber || isBrightBlue) out = Lerp({0.94f, 0.91f, 0.84f, 1.0f}, {0.98f, 0.96f, 0.91f, 1.0f}, t);
            else              out = Lerp({0.925f, 0.915f, 0.892f, 1.0f}, {0.972f, 0.966f, 0.950f, 1.0f}, t);
            out.a = (c.a > 0.45f) ? std::max(c.a, 0.94f) : c.a;
            return out;
        }
        if (s == Celeste) {
            float t = Clamp01(lum / 0.34f);
            if (isRed)        out = Lerp({0.32f, 0.11f, 0.18f, 1.0f}, {0.56f, 0.18f, 0.28f, 1.0f}, t);
            else if (isGreen) out = Lerp({0.09f, 0.25f, 0.27f, 1.0f}, {0.14f, 0.40f, 0.44f, 1.0f}, t);
            else if (isAmber) out = Lerp({0.34f, 0.22f, 0.12f, 1.0f}, {0.54f, 0.36f, 0.16f, 1.0f}, t);
            else if (isBrightBlue) out = Lerp({0.14f, 0.22f, 0.34f, 1.0f}, {0.22f, 0.36f, 0.50f, 1.0f}, t);
            else              out = Lerp({0.075f, 0.058f, 0.106f, 1.0f}, {0.165f, 0.133f, 0.228f, 1.0f}, t);
            out.a = c.a;
            return out;
        }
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
        if (SkinState() == Yuebai) {
            return { 0.87f, 0.86f, 0.83f, std::max(c.a, 0.90f) };
        }
        if (SkinState() == Celeste) {
            return { 0.055f, 0.043f, 0.082f, std::max(c.a, 0.90f) };
        }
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

        if (s == Yuebai) {
            if (isGreen) return isTop ? Color4{0.20f, 0.48f, 0.46f, c.a} : Color4{0.13f, 0.34f, 0.33f, c.a};
            if (isAmber || isRed) return isTop ? Color4{0.82f, 0.27f, 0.20f, c.a} : Color4{0.64f, 0.18f, 0.13f, c.a};
            return              isTop ? Color4{0.22f, 0.45f, 0.44f, c.a} : Color4{0.14f, 0.32f, 0.31f, c.a};
        }
        if (s == Celeste) {
            if (isGreen) return isTop ? Color4{0.36f, 0.88f, 0.90f, c.a} : Color4{0.18f, 0.60f, 0.66f, c.a};
            if (isAmber) return isTop ? Color4{1.00f, 0.82f, 0.40f, c.a} : Color4{0.78f, 0.56f, 0.18f, c.a};
            if (isRed)   return isTop ? Color4{1.00f, 0.34f, 0.44f, c.a} : Color4{0.82f, 0.18f, 0.30f, c.a};
            return              isTop ? Color4{0.36f, 0.88f, 0.90f, c.a} : Color4{0.18f, 0.56f, 0.68f, c.a};
        }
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
        if (s == Yuebai) {
            if (selected || isGold) out = { 0.761f, 0.231f, 0.169f, c.a };
            else if (isRed)         out = { 0.72f, 0.22f, 0.17f, c.a };
            else if (isGreen)       out = { 0.173f, 0.431f, 0.416f, c.a };
            else                    out = { 0.40f, 0.42f, 0.43f, std::max(c.a, 0.72f) };
            return out;
        }
        if (s == Celeste) {
            if (selected || isGold) out = { 1.000f, 0.820f, 0.400f, c.a };
            else if (isRed)         out = { 1.000f, 0.310f, 0.416f, c.a };
            else if (isGreen)       out = { 0.361f, 0.882f, 0.902f, c.a };
            else                    out = { 0.68f, 0.62f, 0.78f, std::min(c.a, 0.58f) };
            return out;
        }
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

        if (s == Yuebai) {
            if (isYellow)      return { 0.68f, 0.21f, 0.15f, c.a };
            if (isRed)         return { 0.72f, 0.19f, 0.14f, c.a };
            if (isGreen)       return { 0.15f, 0.39f, 0.37f, c.a };
            if (isCyan)        return { 0.17f, 0.41f, 0.40f, c.a };
            if (lum < 0.72f)   return { 0.42f, 0.43f, 0.45f, c.a };
            return                    { 0.11f, 0.12f, 0.13f, c.a };
        }
        if (s == Celeste) {
            if (isYellow) return { 1.000f, 0.820f, 0.400f, c.a };
            if (isRed)    return { 1.000f, 0.390f, 0.480f, c.a };
            if (isGreen)  return { 0.361f, 0.882f, 0.902f, c.a };
            if (isCyan)   return { 0.440f, 0.920f, 0.940f, c.a };
            if (lum < 0.72f) return { 0.773f, 0.733f, 0.831f, c.a };
            return                  { 1.000f, 0.973f, 0.941f, c.a };
        }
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
            case Yuebai:
                topBg    = { 0.953f, 0.945f, 0.925f, 0.96f };
                botBg    = { 0.914f, 0.904f, 0.880f, 0.96f };
                edgeLine = { 0.118f, 0.125f, 0.133f, 0.14f };
                midLine  = { 0.761f, 0.231f, 0.169f, 0.82f };
                break;
            case Celeste:
                topBg    = { 0.071f, 0.055f, 0.102f, 0.95f };
                botBg    = { 0.098f, 0.078f, 0.140f, 0.94f };
                edgeLine = { 1.000f, 0.973f, 0.941f, 0.12f };
                midLine  = { 1.000f, 0.310f, 0.416f, 0.92f };
                break;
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
            case Yuebai:
                topBg    = { 0.935f, 0.926f, 0.904f, 0.96f };
                botBg    = { 0.900f, 0.890f, 0.866f, 0.97f };
                edgeLine = { 0.118f, 0.125f, 0.133f, 0.14f };
                midLine  = { 0.173f, 0.431f, 0.416f, 0.78f };
                break;
            case Celeste:
                topBg    = { 0.090f, 0.071f, 0.125f, 0.94f };
                botBg    = { 0.063f, 0.047f, 0.094f, 0.96f };
                edgeLine = { 1.000f, 0.973f, 0.941f, 0.12f };
                midLine  = { 0.361f, 0.882f, 0.902f, 0.88f };
                break;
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
