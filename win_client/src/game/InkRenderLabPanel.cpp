#include "game/InkRenderLabPanel.h"
#include "engine/Loc.h"
#include "engine/UiTheme.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>

namespace {
    struct RectF {
        float x = 0.0f;
        float y = 0.0f;
        float w = 0.0f;
        float h = 0.0f;
    };

    struct PanelLayout {
        RectF panel;
        RectF header;
        RectF titleRect;
        RectF ultraBtn;
        RectF ecoBtn;
        float div1Y = 0.0f;

        RectF artRow;
        RectF artLbl;
        RectF artPrevBtn;
        RectF artPillBtn;
        RectF artNextBtn;
        float divArtY = 0.0f;

        RectF toggleRows[InkRenderLabPanel::kToggleCount];
        float div2Y = 0.0f;

        RectF ftHeader;
        RectF sparkWell;
        RectF metricsBar;
        float div3Y = 0.0f;

        RectF bgmHeader;
        RectF bgmBar;
        RectF foleyRow;
    };

    inline float ClampF(float v, float lo, float hi) {
        return std::max(lo, std::min(hi, v));
    }

    inline int ClampArtStyle(int mode) {
        return std::max(0, std::min(RenderLabSettings::kArtStyleCount - 1, mode));
    }

    inline bool PointInRect(float px, float py, const RectF& r) {
        return px >= r.x && px <= (r.x + r.w) && py >= r.y && py <= (r.y + r.h);
    }

    inline Color4 WithAlpha(const Color4& c, float a) {
        return { c.r, c.g, c.b, a };
    }

    inline char ToUpperAscii(char ch) {
        if (ch >= 'a' && ch <= 'z') return (char)(ch - ('a' - 'A'));
        return ch;
    }

    bool AsciiEqualsIgnoreCase(const char* a, const char* b) {
        if (!a || !b) return false;
        while (*a && *b) {
            if (ToUpperAscii(*a) != ToUpperAscii(*b)) return false;
            ++a;
            ++b;
        }
        return *a == '\0' && *b == '\0';
    }

    // Matches GameApp's 2-step font fit helper so glyph bucket churn stays minimal
    float FitFontScale(const HgeFont& font, std::string_view text, float baseScale,
                       float maxW, float maxH, float* outWidth = nullptr) {
        if (text.empty()) {
            if (outWidth) *outWidth = 0.0f;
            return baseScale;
        }
        float sc = baseScale;
        if (maxH > 1.0f) {
            const float lh1 = font.GetLineHeight(1.0f);
            if (lh1 > 0.01f && sc * lh1 > maxH) {
                sc = std::max(0.11f, maxH / lh1);
            }
        }
        if (maxW <= 1.0f) {
            if (outWidth) *outWidth = font.GetStringWidth(text, sc);
            return sc;
        }
        const float w0 = font.GetStringWidth(text, sc);
        if (w0 <= maxW) {
            if (outWidth) *outWidth = w0;
            return sc;
        }
        const float w1 = font.GetStringWidth(text, sc * 0.86f);
        if (w1 <= maxW) {
            if (outWidth) *outWidth = w1;
            return sc * 0.86f;
        }
        const float w2 = font.GetStringWidth(text, sc * 0.74f);
        if (w2 <= maxW) {
            if (outWidth) *outWidth = w2;
            return sc * 0.74f;
        }
        const float fitSc = std::max(0.11f, sc * (maxW / std::max(1.0f, w0)) * 0.98f);
        if (outWidth) *outWidth = font.GetStringWidth(text, fitSc);
        return fitSc;
    }

    void DrawTextLeft(const HgeFont& font, const RectF& r, std::string_view text,
                      float baseScale, const Color4& col, float padL = 2.0f, float padR = 2.0f) {
        const float availW = std::max(4.0f, r.w - padL - padR);
        const float availH = std::max(4.0f, r.h - 1.5f);
        const float sc = FitFontScale(font, text, baseScale, availW, availH);
        const float th = font.GetLineHeight(sc);
        font.Render(r.x + padL, r.y + (r.h - th) * 0.5f, text, sc, col);
    }

    void DrawTextCentered(const HgeFont& font, const RectF& r, std::string_view text,
                          float baseScale, const Color4& col, float padX = 3.0f) {
        float tw = 0.0f;
        const float availW = std::max(4.0f, r.w - padX);
        const float availH = std::max(4.0f, r.h - 1.5f);
        const float sc = FitFontScale(font, text, baseScale, availW, availH, &tw);
        const float th = font.GetLineHeight(sc);
        font.Render(r.x + (r.w - tw) * 0.5f, r.y + (r.h - th) * 0.5f, text, sc, col);
    }

    void DrawTextRight(const HgeFont& font, const RectF& r, std::string_view text,
                       float baseScale, const Color4& col, float padL = 2.0f, float padR = 2.0f) {
        float tw = 0.0f;
        const float availW = std::max(4.0f, r.w - padL - padR);
        const float availH = std::max(4.0f, r.h - 1.5f);
        const float sc = FitFontScale(font, text, baseScale, availW, availH, &tw);
        const float th = font.GetLineHeight(sc);
        font.Render(r.x + r.w - padR - tw, r.y + (r.h - th) * 0.5f, text, sc, col);
    }

    void DrawRectBorder(const RectF& r, float thickness, const Color4& col) {
        WinPlatform::DrawQuad(r.x, r.y, r.w, thickness, col);
        WinPlatform::DrawQuad(r.x, r.y + r.h - thickness, r.w, thickness, col);
        WinPlatform::DrawQuad(r.x, r.y + thickness, thickness, std::max(0.0f, r.h - thickness * 2.0f), col);
        WinPlatform::DrawQuad(r.x + r.w - thickness, r.y + thickness, thickness, std::max(0.0f, r.h - thickness * 2.0f), col);
    }

    PanelLayout ComputeLayout(float panelX, float panelY, float panelW) {
        PanelLayout L{};
        const float w = std::max(140.0f, panelW);
        const float h = InkRenderLabPanel::kRecommendedHeight;
        const float padX = 5.0f;
        const float innerX = panelX + padX;
        const float innerW = w - padX * 2.0f;

        L.panel  = { panelX, panelY, w, h };
        L.header = { panelX + 1.0f, panelY + 1.5f, w - 2.0f, 18.5f };

        const float pillW = ClampF(w * 0.20f, 34.0f, 48.0f);
        const float pillH = 13.0f;
        const float pillY = panelY + 4.0f;
        const float pillGap = 3.0f;

        L.ecoBtn    = { panelX + w - padX - pillW, pillY, pillW, pillH };
        L.ultraBtn  = { L.ecoBtn.x - pillGap - pillW, pillY, pillW, pillH };
        L.titleRect = { panelX + 9.5f, panelY + 2.0f, std::max(28.0f, L.ultraBtn.x - (panelX + 12.0f)), 17.5f };
        L.div1Y     = panelY + 20.5f;

        // Prominent Art-Style Shader Mode selector bar
        L.artRow = { innerX, panelY + 22.0f, innerW, 14.5f };
        const float ctrlW  = ClampF(innerW * 0.66f, 88.0f, 158.0f);
        const float arrowW = 14.5f;
        const float gapA   = 1.5f;
        const float ctrlX  = innerX + innerW - ctrlW - 1.0f;
        const float btnY   = L.artRow.y + 1.15f;
        const float btnH   = L.artRow.h - 2.3f;
        L.artLbl     = { innerX + 6.5f, L.artRow.y, std::max(28.0f, ctrlX - (innerX + 8.0f)), L.artRow.h };
        L.artPrevBtn = { ctrlX, btnY, arrowW, btnH };
        L.artPillBtn = { ctrlX + arrowW + gapA, btnY, std::max(44.0f, ctrlW - arrowW * 2.0f - gapA * 2.0f), btnH };
        L.artNextBtn = { L.artPillBtn.x + L.artPillBtn.w + gapA, btnY, arrowW, btnH };
        L.divArtY    = panelY + 37.8f;

        constexpr float kRowStartY = 39.2f;
        constexpr float kRowPitch  = 11.5f;
        constexpr float kRowH      = 10.5f;
        for (int i = 0; i < InkRenderLabPanel::kToggleCount; ++i) {
            L.toggleRows[i] = { innerX, panelY + kRowStartY + (float)i * kRowPitch, innerW, kRowH };
        }
        L.div2Y = panelY + 120.2f;

        L.ftHeader   = { innerX, panelY + 121.8f, innerW, 9.0f };
        L.sparkWell  = { innerX, panelY + 131.5f, innerW, 24.0f };
        L.metricsBar = { innerX, panelY + 157.0f, innerW, 11.0f };
        L.div3Y      = panelY + 169.8f;

        L.bgmHeader = { innerX, panelY + 171.5f, innerW, 8.3f };
        L.bgmBar    = { innerX, panelY + 180.8f, innerW, 6.0f };
        L.foleyRow  = { innerX, panelY + 189.2f, innerW, 13.0f };
        return L;
    }

    struct ArtStyleVisual {
        Color4 accent;
        Color4 accentSecondary;
        Color4 fillLeft;
        Color4 fillRight;
        Color4 text;
    };

    ArtStyleVisual ResolveArtStyleVisual(int mode, bool isLight) {
        switch (ClampArtStyle(mode)) {
            case 1: // Ukiyo-e Woodblock: Edo Vermilion-Ochre
                return isLight
                    ? ArtStyleVisual{ { 0.74f, 0.26f, 0.12f, 1.0f }, { 0.78f, 0.50f, 0.14f, 1.0f },
                                      { 0.92f, 0.78f, 0.68f, 0.88f }, { 0.94f, 0.86f, 0.70f, 0.88f },
                                      { 0.42f, 0.12f, 0.06f, 1.0f } }
                    : ArtStyleVisual{ { 0.98f, 0.46f, 0.24f, 1.0f }, { 0.96f, 0.74f, 0.30f, 1.0f },
                                      { 0.34f, 0.13f, 0.08f, 0.88f }, { 0.30f, 0.20f, 0.09f, 0.88f },
                                      { 1.00f, 0.88f, 0.72f, 1.0f } };
            case 2: // Cel-Sols: Imperial Gold
                return isLight
                    ? ArtStyleVisual{ { 0.68f, 0.46f, 0.06f, 1.0f }, { 0.14f, 0.50f, 0.54f, 1.0f },
                                      { 0.96f, 0.90f, 0.72f, 0.90f }, { 0.92f, 0.84f, 0.62f, 0.90f },
                                      { 0.38f, 0.24f, 0.04f, 1.0f } }
                    : ArtStyleVisual{ { 1.00f, 0.82f, 0.28f, 1.0f }, { 0.34f, 0.92f, 0.96f, 1.0f },
                                      { 0.30f, 0.23f, 0.07f, 0.90f }, { 0.20f, 0.20f, 0.12f, 0.90f },
                                      { 1.00f, 0.94f, 0.72f, 1.0f } };
            case 3: // Anamorphic Cinema: Teal-Amber Optical Streak
                return isLight
                    ? ArtStyleVisual{ { 0.10f, 0.46f, 0.64f, 1.0f }, { 0.76f, 0.42f, 0.12f, 1.0f },
                                      { 0.78f, 0.90f, 0.95f, 0.90f }, { 0.96f, 0.86f, 0.74f, 0.90f },
                                      { 0.08f, 0.22f, 0.34f, 1.0f } }
                    : ArtStyleVisual{ { 0.28f, 0.86f, 1.00f, 1.0f }, { 1.00f, 0.66f, 0.26f, 1.0f },
                                      { 0.08f, 0.24f, 0.34f, 0.92f }, { 0.34f, 0.19f, 0.08f, 0.92f },
                                      { 0.94f, 0.98f, 1.00f, 1.0f } };
            case 4: // Sumi-e Noir: Stark Ivory-Crimson
                return isLight
                    ? ArtStyleVisual{ { 0.76f, 0.14f, 0.18f, 1.0f }, { 0.12f, 0.12f, 0.12f, 1.0f },
                                      { 0.96f, 0.95f, 0.93f, 0.96f }, { 0.90f, 0.88f, 0.86f, 0.96f },
                                      { 0.10f, 0.10f, 0.10f, 1.0f } }
                    : ArtStyleVisual{ { 0.96f, 0.26f, 0.34f, 1.0f }, { 0.96f, 0.96f, 0.96f, 1.0f },
                                      { 0.08f, 0.08f, 0.09f, 0.96f }, { 0.18f, 0.07f, 0.09f, 0.94f },
                                      { 0.98f, 0.97f, 0.96f, 1.0f } };
            default: // 0: Cyber-Ink Standard (Cyan-Jade)
                return isLight
                    ? ArtStyleVisual{ { 0.12f, 0.48f, 0.46f, 1.0f }, { 0.22f, 0.62f, 0.60f, 1.0f },
                                      { 0.80f, 0.92f, 0.91f, 0.88f }, { 0.86f, 0.94f, 0.93f, 0.88f },
                                      { 0.08f, 0.32f, 0.30f, 1.0f } }
                    : ArtStyleVisual{ { 0.26f, 0.92f, 0.90f, 1.0f }, { 0.36f, 0.84f, 1.00f, 1.0f },
                                      { 0.08f, 0.24f, 0.28f, 0.88f }, { 0.10f, 0.18f, 0.28f, 0.88f },
                                      { 0.84f, 1.00f, 0.99f, 1.0f } };
        }
    }

    Color4 PickFrametimeColor(float ms, bool isLight) {
        if (ms < 8.0f) {
            return isLight ? Color4{ 0.12f, 0.56f, 0.34f, 0.96f }
                           : Color4{ 0.20f, 0.92f, 0.58f, 0.96f };
        }
        if (ms < 16.7f) {
            return isLight ? Color4{ 0.72f, 0.48f, 0.06f, 0.96f }
                           : Color4{ 1.00f, 0.80f, 0.24f, 0.96f };
        }
        return isLight ? Color4{ 0.76f, 0.16f, 0.22f, 0.98f }
                       : Color4{ 1.00f, 0.30f, 0.42f, 0.98f };
    }

    struct SurfaceStyle {
        const char* labelEn;
        const char* labelZh;
        Color4      colorDark;
        Color4      colorLight;
    };

    SurfaceStyle ResolveSurfaceStyle(const char* rawLabel) {
        if (AsciiEqualsIgnoreCase(rawLabel, "WOOD") || AsciiEqualsIgnoreCase(rawLabel, "BAMBOO")) {
            return { "WOOD", "竹木 · WOOD", { 0.88f, 0.70f, 0.34f, 1.0f }, { 0.58f, 0.40f, 0.12f, 1.0f } };
        }
        if (AsciiEqualsIgnoreCase(rawLabel, "WET") || AsciiEqualsIgnoreCase(rawLabel, "RAIN")) {
            return { "WET", "湿石 · WET", { 0.28f, 0.84f, 0.96f, 1.0f }, { 0.12f, 0.48f, 0.60f, 1.0f } };
        }
        if (AsciiEqualsIgnoreCase(rawLabel, "METAL") || AsciiEqualsIgnoreCase(rawLabel, "FORGE")) {
            return { "METAL", "熔铁 · METAL", { 1.00f, 0.56f, 0.24f, 1.0f }, { 0.72f, 0.30f, 0.08f, 1.0f } };
        }
        if (AsciiEqualsIgnoreCase(rawLabel, "ICE") || AsciiEqualsIgnoreCase(rawLabel, "MARBLE")) {
            return { "ICE", "寒冰 · ICE", { 0.62f, 0.95f, 1.00f, 1.0f }, { 0.16f, 0.52f, 0.64f, 1.0f } };
        }
        if (AsciiEqualsIgnoreCase(rawLabel, "WATER") || AsciiEqualsIgnoreCase(rawLabel, "UNDERWATER")) {
            return { "WATER", "水域 · WATER", { 0.20f, 0.92f, 0.80f, 1.0f }, { 0.10f, 0.52f, 0.46f, 1.0f } };
        }
        if (rawLabel && rawLabel[0] != '\0' && !AsciiEqualsIgnoreCase(rawLabel, "STONE")) {
            return { rawLabel, rawLabel, { 0.76f, 0.80f, 0.88f, 1.0f }, { 0.34f, 0.38f, 0.44f, 1.0f } };
        }
        return { "STONE", "青石 · STONE", { 0.76f, 0.80f, 0.88f, 1.0f }, { 0.34f, 0.38f, 0.44f, 1.0f } };
    }

    bool* ToggleFieldByIndex(RenderLabSettings& s, int idx) {
        switch (idx) {
            case 0: return &s.shadows2D;
            case 1: return &s.planarSSR;
            case 2: return &s.caustics;
            case 3: return &s.contactAO;
            case 4: return &s.godRays;
            case 5: return &s.livingEcology;
            case 6: return &s.springWater;
            default: return nullptr;
        }
    }

    bool ToggleValueByIndex(const RenderLabSettings& s, int idx) {
        switch (idx) {
            case 0: return s.shadows2D;
            case 1: return s.planarSSR;
            case 2: return s.caustics;
            case 3: return s.contactAO;
            case 4: return s.godRays;
            case 5: return s.livingEcology;
            case 6: return s.springWater;
            default: return false;
        }
    }
}

const char* RenderLabSettings::ArtStyleName(int mode, bool zh) {
    static constexpr const char* kEn[kArtStyleCount] = {
        "CYBER-INK", "UKIYO-E", "CEL-SOLS", "ANAMORPHIC", "SUMI-NOIR"
    };
    static constexpr const char* kZh[kArtStyleCount] = {
        "赛博水墨", "浮世绘版画", "九日赛璐璐", "电影眩光", "高反差水墨"
    };
    const int idx = ClampArtStyle(mode);
    return zh ? kZh[idx] : kEn[idx];
}

void RenderLabSettings::ApplyPresetUltra() {
    shadows2D     = true;
    planarSSR     = true;
    caustics      = true;
    contactAO     = true;
    godRays       = true;
    livingEcology = true;
    springWater   = true;
}

void RenderLabSettings::ApplyPresetEco() {
    shadows2D     = false;
    planarSSR     = false;
    caustics      = false;
    contactAO     = false;
    godRays       = false;
    livingEcology = true;
    springWater   = true;
}

bool RenderLabSettings::IsUltra() const {
    return shadows2D && planarSSR && caustics && contactAO && godRays && livingEcology && springWater;
}

bool RenderLabSettings::IsEco() const {
    return !shadows2D && !planarSSR && !caustics && !contactAO && !godRays && livingEcology && springWater;
}

int RenderLabSettings::CountDisabled() const {
    int c = 0;
    if (!shadows2D)     ++c;
    if (!planarSSR)     ++c;
    if (!caustics)      ++c;
    if (!contactAO)     ++c;
    if (!godRays)       ++c;
    if (!livingEcology) ++c;
    if (!springWater)   ++c;
    return c;
}

void RenderLabSettings::ApplyToPostFx(PostFxParams& fx) const {
    fx.enableRaymarchShadows = shadows2D;
    fx.enableSSR             = planarSSR;
    fx.enableCaustics        = caustics;
    fx.enableContactAO       = contactAO;
    fx.enableGodRays         = godRays;
    fx.inkArtStyle           = ClampArtStyle(artStyleMode);
}

void InkRenderLabPanel::SetArtStyleMode(int mode) {
    m_settings.artStyleMode = ClampArtStyle(mode);
}

void InkRenderLabPanel::RecordFrameSample(float frameMs, const RenderFrameStats& stats) {
    if (std::isfinite(frameMs) && frameMs > 0.0f) {
        const float clamped = ClampF(frameMs, 0.05f, 250.0f);
        m_frameHistory[m_historyHead] = clamped;
        m_historyHead = (m_historyHead + 1) % kHistorySize;
        if (m_historyCount < kHistorySize) {
            ++m_historyCount;
        }
    }
    RecomputeTelemetry(stats);
}

void InkRenderLabPanel::ResetTelemetry() {
    for (int i = 0; i < kHistorySize; ++i) {
        m_frameHistory[i] = 0.0f;
    }
    m_historyHead  = 0;
    m_historyCount = 0;
    m_telemetry    = RenderLabTelemetry{};
}

float InkRenderLabPanel::GetHistorySample(int indexFromOldest) const {
    if (m_historyCount <= 0 || indexFromOldest < 0 || indexFromOldest >= m_historyCount) {
        return 0.0f;
    }
    const int oldestIdx = (m_historyCount < kHistorySize) ? 0 : m_historyHead;
    const int slot = (oldestIdx + indexFromOldest) % kHistorySize;
    return m_frameHistory[slot];
}

void InkRenderLabPanel::RecomputeTelemetry(const RenderFrameStats& stats) {
    m_telemetry.drawCalls   = stats.drawCalls;
    m_telemetry.quads       = stats.quadsSubmitted;
    m_telemetry.postPasses  = stats.postPasses;
    m_telemetry.sampleCount = m_historyCount;

    if (m_historyCount <= 0) {
        m_telemetry.avgMs = 0.0f;
        m_telemetry.p99Ms = 0.0f;
        m_telemetry.fps   = 0.0f;
        return;
    }

    float sorted[kHistorySize]{};
    float sum = 0.0f;
    const int oldestIdx = (m_historyCount < kHistorySize) ? 0 : m_historyHead;
    for (int i = 0; i < m_historyCount; ++i) {
        const float v = m_frameHistory[(oldestIdx + i) % kHistorySize];
        sorted[i] = v;
        sum += v;
    }
    std::sort(sorted, sorted + m_historyCount);

    const float avg = sum / (float)m_historyCount;
    const int p99Idx = std::min(m_historyCount - 1, std::max(0, (int)std::ceil(0.99f * (float)m_historyCount) - 1));
    m_telemetry.avgMs = avg;
    m_telemetry.p99Ms = sorted[p99Idx];
    m_telemetry.fps   = (avg > 0.001f) ? (1000.0f / avg) : 0.0f;
}

bool InkRenderLabPanel::Update(float panelX, float panelY, float panelW,
                               float mx, float my, bool clicked) {
    if (!clicked) return false;
    const PanelLayout L = ComputeLayout(panelX, panelY, panelW);
    if (!PointInRect(mx, my, L.panel)) return false;

    if (PointInRect(mx, my, L.ultraBtn)) {
        m_settings.ApplyPresetUltra();
        return true;
    }
    if (PointInRect(mx, my, L.ecoBtn)) {
        m_settings.ApplyPresetEco();
        return true;
    }
    if (PointInRect(mx, my, L.artPrevBtn)) {
        const int cur = ClampArtStyle(m_settings.artStyleMode);
        m_settings.artStyleMode = (cur + RenderLabSettings::kArtStyleCount - 1) % RenderLabSettings::kArtStyleCount;
        return true;
    }
    if (PointInRect(mx, my, L.artNextBtn) || PointInRect(mx, my, L.artPillBtn)) {
        const int cur = ClampArtStyle(m_settings.artStyleMode);
        m_settings.artStyleMode = (cur + 1) % RenderLabSettings::kArtStyleCount;
        return true;
    }
    for (int i = 0; i < kToggleCount; ++i) {
        if (PointInRect(mx, my, L.toggleRows[i])) {
            if (bool* field = ToggleFieldByIndex(m_settings, i)) {
                *field = !(*field);
                return true;
            }
        }
    }
    return false;
}

void InkRenderLabPanel::Draw(const HgeFont& font, float panelX, float panelY, float panelW,
                             float mx, float my, const AudioTelemetry& audioInfo, int uiSkin) const {
    const PanelLayout L = ComputeLayout(panelX, panelY, panelW);
    const UiTheme::SkinPalette& pal = UiTheme::GetPalette(uiSkin);
    const bool isLight = pal.isLight;

    const Color4 colOnShader = isLight ? Color4{ 0.12f, 0.48f, 0.46f, 1.0f }
                                       : Color4{ 0.26f, 0.92f, 0.90f, 1.0f };
    const Color4 colOnSim    = isLight ? Color4{ 0.14f, 0.49f, 0.34f, 1.0f }
                                       : Color4{ 0.30f, 0.94f, 0.68f, 1.0f };
    const Color4 colOffSlate = isLight ? Color4{ 0.50f, 0.52f, 0.54f, 0.85f }
                                       : Color4{ 0.46f, 0.50f, 0.60f, 0.88f };
    const Color4 colEco      = isLight ? Color4{ 0.16f, 0.52f, 0.32f, 1.0f }
                                       : Color4{ 0.32f, 0.92f, 0.58f, 1.0f };

    const int activeArt = ClampArtStyle(m_settings.artStyleMode);
    const ArtStyleVisual artVis = ResolveArtStyleVisual(activeArt, isLight);

    // 1. Outer recessed cyber-glass dock container
    const Color4 outerBorder = UiTheme::Lerp(pal.border, colOnShader, 0.28f);
    const Color4 bgTop = isLight ? pal.cardTop : UiTheme::Lerp(pal.cardTop, pal.well, 0.38f);
    const Color4 bgBot = isLight ? pal.cardBot : UiTheme::Lerp(pal.cardBot, pal.well, 0.56f);
    const Color4 wellBg = isLight ? pal.well : Color4{ pal.well.r * 0.72f, pal.well.g * 0.72f, pal.well.b * 0.76f, 0.96f };
    WinPlatform::DrawQuad(L.panel.x, L.panel.y, L.panel.w, L.panel.h, WithAlpha(outerBorder, isLight ? 0.58f : 0.62f));
    WinPlatform::DrawGradientQuad(L.panel.x + 1.0f, L.panel.y + 1.0f, L.panel.w - 2.0f, L.panel.h - 2.0f, bgTop, bgBot);
    WinPlatform::DrawQuad(L.panel.x + 1.0f, L.panel.y + 1.0f, L.panel.w - 2.0f, 1.5f, WithAlpha(artVis.accent, isLight ? 0.66f : 0.84f));

    // 2. Header band + ULTRA / ECO preset pills
    WinPlatform::DrawGradientQuad(L.header.x, L.header.y + 0.5f, L.header.w, L.header.h,
                                  WithAlpha(pal.barTop, isLight ? 0.65f : 0.72f),
                                  WithAlpha(pal.barBot, isLight ? 0.45f : 0.50f));
    WinPlatform::DrawQuad(L.panel.x + 5.0f, L.panel.y + 4.5f, 2.5f, 11.5f, colOnShader);
    DrawTextLeft(font, L.titleRect, Loc::L("RENDER LAB", "渲染实验室"), 0.205f, pal.text, 0.0f, 2.0f);

    auto drawPresetPill = [&](const RectF& r, const char* lbl, bool active, bool hovered, const Color4& accent) {
        const Color4 brd = active ? accent : (hovered ? WithAlpha(accent, 0.80f) : pal.line);
        const Color4 fill = active
            ? WithAlpha(UiTheme::Lerp(isLight ? pal.panelTop : wellBg, accent, isLight ? 0.16f : 0.20f), 0.96f)
            : (hovered ? pal.btnTop : pal.btnBot);
        WinPlatform::DrawQuad(r.x, r.y, r.w, r.h, fill);
        DrawRectBorder(r, 0.85f, brd);
        if (active) {
            WinPlatform::DrawQuad(r.x + 1.0f, r.y + r.h - 1.7f, r.w - 2.0f, 1.3f, accent);
        }
        const Color4 txtCol = active
            ? (isLight ? accent : UiTheme::Lerp(accent, pal.text, 0.42f))
            : (hovered ? pal.text : pal.sub);
        DrawTextCentered(font, r, lbl, 0.17f, txtCol, 3.0f);
    };
    drawPresetPill(L.ultraBtn, Loc::L("ULTRA", "极致"), m_settings.IsUltra(), PointInRect(mx, my, L.ultraBtn), colOnShader);
    drawPresetPill(L.ecoBtn,   Loc::L("ECO",   "省电"), m_settings.IsEco(),   PointInRect(mx, my, L.ecoBtn),   colEco);
    WinPlatform::DrawQuad(L.panel.x + 5.0f, L.div1Y, L.panel.w - 10.0f, 0.8f, pal.line);

    // 2B. Creative Art-Style Shader Mode Selector Bar (0..4)
    {
        const bool hovPrev = PointInRect(mx, my, L.artPrevBtn);
        const bool hovPill = PointInRect(mx, my, L.artPillBtn);
        const bool hovNext = PointInRect(mx, my, L.artNextBtn);
        const bool hovAny  = hovPrev || hovPill || hovNext;

        WinPlatform::DrawGradientQuadH(L.artRow.x, L.artRow.y, L.artRow.w, L.artRow.h,
                                       WithAlpha(artVis.accent, isLight ? 0.10f : 0.12f),
                                       WithAlpha(artVis.accentSecondary, isLight ? 0.06f : 0.08f));
        WinPlatform::DrawQuad(L.artRow.x + 2.5f, L.artRow.y + 2.2f, 2.4f, L.artRow.h - 4.4f, artVis.accent);
        DrawTextLeft(font, L.artLbl, Loc::L("ART STYLE", "画风"), 0.17f,
                     hovAny ? pal.text : pal.sub, 0.5f, 1.5f);

        auto drawArrowBtn = [&](const RectF& r, const char* sym, bool hov) {
            const Color4 brd  = hov ? artVis.accent : WithAlpha(artVis.accent, 0.45f);
            const Color4 fill = hov ? pal.btnTop : pal.btnBot;
            WinPlatform::DrawQuad(r.x, r.y, r.w, r.h, brd);
            WinPlatform::DrawQuad(r.x + 0.7f, r.y + 0.7f, r.w - 1.4f, r.h - 1.4f, fill);
            DrawTextCentered(font, r, sym, 0.17f, hov ? artVis.accent : pal.text, 1.0f);
        };
        drawArrowBtn(L.artPrevBtn, "<", hovPrev);
        drawArrowBtn(L.artNextBtn, ">", hovNext);

        // Signature color-coded Style Pill + 5-dot active-mode progress bar
        const Color4 pillBrd = hovPill ? artVis.accent : WithAlpha(artVis.accent, isLight ? 0.78f : 0.86f);
        WinPlatform::DrawQuad(L.artPillBtn.x, L.artPillBtn.y, L.artPillBtn.w, L.artPillBtn.h, pillBrd);
        WinPlatform::DrawGradientQuadH(L.artPillBtn.x + 0.8f, L.artPillBtn.y + 0.8f,
                                       L.artPillBtn.w - 1.6f, L.artPillBtn.h - 1.6f,
                                       artVis.fillLeft, artVis.fillRight);
        if (hovPill) {
            WinPlatform::DrawQuad(L.artPillBtn.x + 0.8f, L.artPillBtn.y + 0.8f,
                                  L.artPillBtn.w - 1.6f, L.artPillBtn.h - 1.6f,
                                  WithAlpha(artVis.accent, isLight ? 0.12f : 0.14f));
        }

        // 5 tiny mode segments along bottom edge of style pill
        const float segPad = 3.0f;
        const float segGap = 1.5f;
        const float segTotW = std::max(10.0f, L.artPillBtn.w - segPad * 2.0f);
        const float segW = (segTotW - segGap * (float)(RenderLabSettings::kArtStyleCount - 1)) / (float)RenderLabSettings::kArtStyleCount;
        const float segY = L.artPillBtn.y + L.artPillBtn.h - 2.0f;
        for (int s = 0; s < RenderLabSettings::kArtStyleCount; ++s) {
            const float sx = L.artPillBtn.x + segPad + (float)s * (segW + segGap);
            const Color4 sc = (s == activeArt) ? artVis.accent : WithAlpha(artVis.accent, isLight ? 0.24f : 0.28f);
            WinPlatform::DrawQuad(sx, segY, segW, 1.2f, sc);
        }

        const RectF pillTxtRect = { L.artPillBtn.x + 1.5f, L.artPillBtn.y, L.artPillBtn.w - 3.0f, L.artPillBtn.h - 1.8f };
        DrawTextCentered(font, pillTxtRect, RenderLabSettings::ArtStyleName(activeArt, Loc::IsZh()),
                         0.17f, artVis.text, 2.0f);
    }
    WinPlatform::DrawQuad(L.panel.x + 5.0f, L.divArtY, L.panel.w - 10.0f, 0.8f, pal.line);

    // 3. 7 clickable color-coded toggle rows
    const char* toggleNames[kToggleCount] = {
        Loc::L("2D SOFT SHADOWS", "2D 软阴影"),
        Loc::L("PLANAR SSR",      "镜面反射 SSR"),
        Loc::L("WATER CAUSTICS",  "焦散光纹"),
        Loc::L("CONTACT AO",      "接触环境遮蔽"),
        Loc::L("VOLUMETRIC RAYS", "体积光束"),
        Loc::L("LIVING ECOLOGY",  "生态群落"),
        Loc::L("SPRING WATER",    "弹簧波浪水面")
    };
    const char* onTxt  = Loc::L("[ON]",  "[开]");
    const char* offTxt = Loc::L("[OFF]", "[关]");

    for (int i = 0; i < kToggleCount; ++i) {
        const RectF& rr = L.toggleRows[i];
        const bool isOn = ToggleValueByIndex(m_settings, i);
        const bool hov  = PointInRect(mx, my, rr);
        const Color4 onCol = (i < 5) ? colOnShader : colOnSim;

        if (hov) {
            WinPlatform::DrawGradientQuadH(rr.x, rr.y, rr.w, rr.h, pal.rowSelA, pal.rowSelB);
            WinPlatform::DrawQuad(rr.x, rr.y + 0.6f, 2.0f, rr.h - 1.2f, isOn ? onCol : pal.sub);
        } else {
            const Color4 rowTint = isOn
                ? WithAlpha(onCol, isLight ? 0.05f : 0.06f)
                : WithAlpha(pal.well, isLight ? 0.42f : 0.50f);
            WinPlatform::DrawQuad(rr.x, rr.y, rr.w, rr.h, rowTint);
        }

        // Left status LED indicator
        WinPlatform::DrawQuad(rr.x + 3.0f, rr.y + 2.0f, 2.2f, rr.h - 4.0f,
                              isOn ? onCol : WithAlpha(colOffSlate, 0.55f));

        // Feature label
        const float badgeW = ClampF(rr.w * 0.17f, 28.0f, 34.0f);
        const RectF lblRect = { rr.x + 7.0f, rr.y, std::max(40.0f, rr.w - badgeW - 10.5f), rr.h };
        const Color4 lblCol = isOn ? pal.text : (hov ? pal.sub : pal.mute);
        DrawTextLeft(font, lblRect, toggleNames[i], 0.175f, lblCol, 0.5f, 2.0f);

        // Right [ON] / [OFF] high-contrast color-coded badge
        const RectF badgeRect = { rr.x + rr.w - badgeW - 1.5f, rr.y + 0.75f, badgeW, rr.h - 1.5f };
        const Color4 badgeBrd = isOn
            ? WithAlpha(onCol, hov ? 1.00f : 0.86f)
            : WithAlpha(colOffSlate, hov ? 0.75f : 0.48f);
        const Color4 badgeBg = isOn
            ? WithAlpha(UiTheme::Lerp(isLight ? pal.panelTop : wellBg, onCol, isLight ? 0.14f : 0.15f), 0.96f)
            : WithAlpha(wellBg, 0.92f);
        const Color4 badgeTxt = isOn
            ? (isLight ? onCol : UiTheme::Lerp(onCol, pal.text, 0.30f))
            : colOffSlate;
        WinPlatform::DrawQuad(badgeRect.x, badgeRect.y, badgeRect.w, badgeRect.h, badgeBg);
        DrawRectBorder(badgeRect, 0.8f, badgeBrd);
        DrawTextCentered(font, badgeRect, isOn ? onTxt : offTxt, 0.16f, badgeTxt, 2.0f);
    }
    WinPlatform::DrawQuad(L.panel.x + 5.0f, L.div2Y, L.panel.w - 10.0f, 0.8f, pal.line);

    // 4. Live 60-frame Frametime Sparkline Graph + AVG / P99 / DC / PASS readout
    // Resolve samples: prefer RecordFrameSample() buffer, fallback seamlessly to WinPlatform history if empty
    float plotSamples[kHistorySize]{};
    int plotCount = 0;
    RenderLabTelemetry dispTel = m_telemetry;

    if (m_historyCount > 0) {
        plotCount = m_historyCount;
        for (int i = 0; i < plotCount; ++i) {
            plotSamples[i] = GetHistorySample(i);
        }
    } else {
        float platHist[kHistorySize]{};
        int platHead = 0;
        WinPlatform::GetFrameTimeHistory(platHist, platHead);
        float sorted[kHistorySize]{};
        float sum = 0.0f;
        for (int i = 0; i < kHistorySize; ++i) {
            const float v = platHist[(platHead + i) % kHistorySize];
            if (std::isfinite(v) && v > 0.0f) {
                const float c = ClampF(v, 0.05f, 250.0f);
                plotSamples[plotCount] = c;
                sorted[plotCount] = c;
                sum += c;
                ++plotCount;
            }
        }
        const RenderFrameStats lastStats = WinPlatform::GetLastFrameStats();
        dispTel.drawCalls   = lastStats.drawCalls;
        dispTel.quads       = lastStats.quadsSubmitted;
        dispTel.postPasses  = lastStats.postPasses;
        dispTel.sampleCount = plotCount;
        if (plotCount > 0) {
            std::sort(sorted, sorted + plotCount);
            dispTel.avgMs = sum / (float)plotCount;
            const int p99Idx = std::min(plotCount - 1, std::max(0, (int)std::ceil(0.99f * (float)plotCount) - 1));
            dispTel.p99Ms = sorted[p99Idx];
            dispTel.fps   = (dispTel.avgMs > 0.001f) ? (1000.0f / dispTel.avgMs) : 0.0f;
        }
    }

    // Sparkline header line
    const RectF ftLeft  = { L.ftHeader.x, L.ftHeader.y, L.ftHeader.w * 0.54f, L.ftHeader.h };
    const RectF ftRight = { L.ftHeader.x + L.ftHeader.w * 0.54f, L.ftHeader.y, L.ftHeader.w * 0.46f, L.ftHeader.h };
    DrawTextLeft(font, ftLeft, Loc::L("FRAMETIME 60F", "帧耗时 (60帧)"), 0.16f, pal.sub, 1.0f, 2.0f);
    char fpsTxt[32]{};
    if (dispTel.sampleCount > 0) {
        std::snprintf(fpsTxt, sizeof(fpsTxt), "%.0f FPS  %.1fms", dispTel.fps, dispTel.avgMs);
    } else {
        std::snprintf(fpsTxt, sizeof(fpsTxt), "-- FPS");
    }
    const Color4 fpsCol = (dispTel.sampleCount > 0) ? PickFrametimeColor(dispTel.avgMs, isLight) : pal.mute;
    DrawTextRight(font, ftRight, fpsTxt, 0.16f, fpsCol, 2.0f, 1.0f);

    // Sparkline well background & reference threshold hairlines (8.0ms / 16.7ms on 0..33.3ms scale)
    WinPlatform::DrawQuad(L.sparkWell.x, L.sparkWell.y, L.sparkWell.w, L.sparkWell.h, wellBg);
    DrawRectBorder(L.sparkWell, 0.8f, WithAlpha(pal.border, isLight ? 0.50f : 0.42f));

    constexpr float kMaxScaleMs = 33.333f;
    const float chartX = L.sparkWell.x + 2.0f;
    const float chartW = std::max(10.0f, L.sparkWell.w - 4.0f);
    const float chartBotY = L.sparkWell.y + L.sparkWell.h - 1.5f;
    const float chartH = std::max(4.0f, L.sparkWell.h - 3.0f);

    const float line8Y  = chartBotY - (8.0f  / kMaxScaleMs) * chartH;
    const float line16Y = chartBotY - (16.7f / kMaxScaleMs) * chartH;
    WinPlatform::DrawQuad(chartX, line8Y,  chartW, 0.6f, isLight ? Color4{ 0.12f, 0.56f, 0.34f, 0.22f } : Color4{ 0.20f, 0.92f, 0.58f, 0.18f });
    WinPlatform::DrawQuad(chartX, line16Y, chartW, 0.6f, isLight ? Color4{ 0.72f, 0.48f, 0.06f, 0.28f } : Color4{ 1.00f, 0.80f, 0.24f, 0.26f });

    // 60 mini-bars right-aligned (newest sample always on rightmost column)
    const float stepW = chartW / (float)kHistorySize;
    const float barW  = std::max(1.2f, stepW - 0.65f);
    const int startCol = kHistorySize - plotCount;
    for (int col = 0; col < kHistorySize; ++col) {
        const float bx = chartX + (float)col * stepW;
        if (col < startCol) {
            WinPlatform::DrawQuad(bx, chartBotY - 1.0f, barW, 1.0f, WithAlpha(pal.line, 0.45f));
            continue;
        }
        const float ms = plotSamples[col - startCol];
        const float norm = ClampF(ms / kMaxScaleMs, 0.04f, 1.0f);
        const float bh = std::max(1.6f, norm * chartH);
        const float by = chartBotY - bh;
        const bool isNewest = (col == kHistorySize - 1);
        const Color4 cTop = PickFrametimeColor(ms, isLight);
        const Color4 cBot = WithAlpha(cTop, isLight ? 0.52f : 0.44f);
        WinPlatform::DrawGradientQuad(bx, by, barW, bh, WithAlpha(cTop, isNewest ? 1.0f : 0.88f), cBot);
        WinPlatform::DrawQuad(bx, by, barW, std::min(1.2f, bh), isNewest ? pal.text : cTop);
    }

    // 4-cell fixed-width AVG / P99 / DC / PASS compact readout strip
    WinPlatform::DrawQuad(L.metricsBar.x, L.metricsBar.y, L.metricsBar.w, L.metricsBar.h, WithAlpha(pal.well, isLight ? 0.72f : 0.80f));
    const float cellW = L.metricsBar.w * 0.25f;
    char mBuf[4][24]{};
    if (dispTel.sampleCount > 0) {
        std::snprintf(mBuf[0], sizeof(mBuf[0]), "AVG %.1f", dispTel.avgMs);
        std::snprintf(mBuf[1], sizeof(mBuf[1]), "P99 %.1f", dispTel.p99Ms);
    } else {
        std::snprintf(mBuf[0], sizeof(mBuf[0]), "AVG --");
        std::snprintf(mBuf[1], sizeof(mBuf[1]), "P99 --");
    }
    std::snprintf(mBuf[2], sizeof(mBuf[2]), "DC %u", dispTel.drawCalls);
    std::snprintf(mBuf[3], sizeof(mBuf[3]), "PASS %u", dispTel.postPasses);

    const Color4 mCols[4] = {
        (dispTel.sampleCount > 0) ? PickFrametimeColor(dispTel.avgMs, isLight) : pal.mute,
        (dispTel.sampleCount > 0) ? PickFrametimeColor(dispTel.p99Ms, isLight) : pal.mute,
        colOnShader,
        pal.gold
    };
    for (int i = 0; i < 4; ++i) {
        const RectF cell = { L.metricsBar.x + (float)i * cellW, L.metricsBar.y, cellW, L.metricsBar.h };
        if (i > 0) {
            WinPlatform::DrawQuad(cell.x, cell.y + 2.0f, 0.7f, cell.h - 4.0f, pal.line);
        }
        DrawTextCentered(font, cell, mBuf[i], 0.16f, mCols[i], 2.5f);
    }
    WinPlatform::DrawQuad(L.panel.x + 5.0f, L.div3Y, L.panel.w - 10.0f, 0.8f, pal.line);

    // 5. Compact Live Audio Telemetry Strip (Adaptive BGM ZEN -> COMBAT bar + Surface Foley material)
    const float gain  = ClampF(std::isfinite(audioInfo.overlayGain) ? audioInfo.overlayGain : 0.0f, 0.0f, 1.0f);
    const float pulse = ClampF(std::isfinite(audioInfo.beatPulse) ? audioInfo.beatPulse : 0.0f, 0.0f, 1.0f);
    const bool isDrumBossTrack = audioInfo.bgmTrackName && AsciiEqualsIgnoreCase(audioInfo.bgmTrackName, "ink_bgm_drum_boss");
    const float meterLevel = isDrumBossTrack ? std::max(gain, ClampF(0.28f + 0.72f * pulse, 0.0f, 1.0f)) : gain;
    const Color4 colZen    = colOnShader;
    const Color4 colMid    = pal.gold;
    const Color4 colCombat = pal.primary;

    const float sideW = std::min(46.0f, L.bgmHeader.w * 0.25f);
    const RectF zenRect = { L.bgmHeader.x, L.bgmHeader.y, sideW, L.bgmHeader.h };
    const RectF midRect = { L.bgmHeader.x + sideW, L.bgmHeader.y, std::max(24.0f, L.bgmHeader.w - sideW * 2.0f), L.bgmHeader.h };
    const RectF cmbRect = { L.bgmHeader.x + L.bgmHeader.w - sideW, L.bgmHeader.y, sideW, L.bgmHeader.h };

    DrawTextLeft(font, zenRect, Loc::L("ZEN", "禅意"), 0.155f, (!isDrumBossTrack && gain < 0.35f) ? colZen : pal.sub, 1.0f, 1.0f);
    char bgmPct[32]{};
    if (isDrumBossTrack) {
        std::snprintf(bgmPct, sizeof(bgmPct), "%s", Loc::L("DRUM 120BPM", "鼓魔 120BPM"));
    } else {
        std::snprintf(bgmPct, sizeof(bgmPct), "%s %d%%", Loc::L("BGM", "动态配乐"), (int)std::round(gain * 100.0f));
    }
    DrawTextCentered(font, midRect, bgmPct, 0.155f, (isDrumBossTrack || gain > 0.05f) ? pal.text : pal.sub, 2.0f);
    DrawTextRight(font, cmbRect, Loc::L("COMBAT", "激战"), 0.155f, (isDrumBossTrack || gain >= 0.50f) ? colCombat : pal.sub, 1.0f, 1.0f);

    // Gradient VU bar track
    WinPlatform::DrawQuad(L.bgmBar.x, L.bgmBar.y, L.bgmBar.w, L.bgmBar.h, wellBg);
    DrawRectBorder(L.bgmBar, 0.75f, WithAlpha(pal.border, 0.42f));
    const float trackX = L.bgmBar.x + 1.0f;
    const float trackY = L.bgmBar.y + 1.0f;
    const float trackW = std::max(2.0f, L.bgmBar.w - 2.0f);
    const float trackH = std::max(2.0f, L.bgmBar.h - 2.0f);
    const float fillW  = meterLevel * trackW;

    if (fillW > 0.5f) {
        const float halfW = trackW * 0.5f;
        const float w1 = std::min(fillW, halfW);
        const Color4 midStop = UiTheme::Lerp(colZen, colMid, ClampF(w1 / std::max(1.0f, halfW), 0.0f, 1.0f));
        WinPlatform::DrawGradientQuadH(trackX, trackY, w1, trackH, colZen, midStop);
        if (fillW > halfW) {
            const float w2 = fillW - halfW;
            const Color4 endStop = UiTheme::Lerp(colMid, colCombat, ClampF(w2 / std::max(1.0f, halfW), 0.0f, 1.0f));
            WinPlatform::DrawGradientQuadH(trackX + halfW, trackY, w2, trackH, colMid, endStop);
        }
        // Bright cursor head pulsing gently with audio beat
        const float headX = ClampF(trackX + fillW - 1.5f, trackX, trackX + trackW - 1.8f);
        WinPlatform::DrawQuad(headX, trackY - 0.3f, 1.8f, trackH + 0.6f,
                              WithAlpha(pal.text, 0.78f + 0.22f * pulse));
    } else {
        // Resting ZEN indicator pip on left edge
        WinPlatform::DrawQuad(trackX, trackY, 2.5f, trackH, WithAlpha(colZen, 0.75f + 0.25f * pulse));
    }

    // Quarter-step scale tick notches (25%, 50%, 75%)
    for (int q = 1; q <= 3; ++q) {
        const float tx = trackX + trackW * ((float)q * 0.25f);
        WinPlatform::DrawQuad(tx, trackY, 0.7f, trackH, WithAlpha(isLight ? pal.panelTop : wellBg, 0.65f));
    }

    // Surface Foley Material Strip + Compact Spatial DSP / Custom BGM Micro-Tags
    const SurfaceStyle surf = ResolveSurfaceStyle(audioInfo.surfaceLabel);
    const Color4 surfCol = isLight ? surf.colorLight : surf.colorDark;

    const float lpfAmt = ClampF(std::isfinite(audioInfo.lowPassAmount) ? audioInfo.lowPassAmount : 0.0f, 0.0f, 1.0f);
    const float revAmt = ClampF(std::isfinite(audioInfo.reverbAmount)  ? audioInfo.reverbAmount  : 0.0f, 0.0f, 1.0f);
    struct DspTag {
        const char* en;
        const char* zhLong;
        const char* zhShort;
        Color4      col;
    };
    DspTag activeTags[3]{};
    int tagCount = 0;
    if (lpfAmt > 0.05f) {
        activeTags[tagCount++] = {
            "LPF", "水下滤波", "滤波",
            isLight ? Color4{ 0.10f, 0.42f, 0.68f, 1.0f } : Color4{ 0.34f, 0.78f, 1.00f, 1.0f }
        };
    }
    if (revAmt > 0.05f) {
        activeTags[tagCount++] = {
            "REV", "混响", "混响",
            isLight ? Color4{ 0.42f, 0.24f, 0.66f, 1.0f } : Color4{ 0.76f, 0.56f, 1.00f, 1.0f }
        };
    }
    if (audioInfo.customBgm) {
        activeTags[tagCount++] = {
            "EXT", "外置曲", "外置",
            isLight ? Color4{ 0.66f, 0.44f, 0.06f, 1.0f } : Color4{ 1.00f, 0.80f, 0.30f, 1.0f }
        };
    }

    float surfPillW = ClampF(L.foleyRow.w * 0.54f, 76.0f, 114.0f);
    float tagW = 0.0f;
    constexpr float kTagGap = 2.0f;
    if (tagCount == 1) {
        surfPillW = ClampF(L.foleyRow.w * 0.40f, 66.0f, 92.0f);
        tagW = ClampF(L.foleyRow.w * 0.22f, 30.0f, 44.0f);
    } else if (tagCount == 2) {
        surfPillW = ClampF(L.foleyRow.w * 0.37f, 64.0f, 86.0f);
        tagW = ClampF(L.foleyRow.w * 0.18f, 28.0f, 38.0f);
    } else if (tagCount == 3) {
        surfPillW = ClampF(L.foleyRow.w * 0.34f, 62.0f, 82.0f);
        tagW = ClampF((L.foleyRow.w - surfPillW - 34.0f - kTagGap * 2.0f - 6.0f) / 3.0f, 24.0f, 34.0f);
    }

    const float tagsTotalW = (tagCount > 0)
        ? ((float)tagCount * tagW + (float)(tagCount - 1) * kTagGap + 3.0f)
        : 0.0f;
    const RectF foleyPill = { L.foleyRow.x + L.foleyRow.w - surfPillW, L.foleyRow.y + 0.5f, surfPillW, L.foleyRow.h - 1.0f };
    const RectF foleyLbl  = { L.foleyRow.x, L.foleyRow.y, std::max(28.0f, foleyPill.x - tagsTotalW - L.foleyRow.x - 2.5f), L.foleyRow.h };

    const char* foleyHeading = (tagCount >= 3) ? Loc::L("FOLEY", "材质") : Loc::L("FOLEY MAT", "材质音效");
    DrawTextLeft(font, foleyLbl, foleyHeading, 0.16f, pal.sub, 1.0f, 1.5f);

    if (tagCount > 0) {
        const float tagsStartX = foleyPill.x - tagsTotalW;
        for (int t = 0; t < tagCount; ++t) {
            const RectF tr = { tagsStartX + (float)t * (tagW + kTagGap), foleyPill.y, tagW, foleyPill.h };
            const Color4 tc = activeTags[t].col;
            const Color4 tBg = WithAlpha(UiTheme::Lerp(isLight ? pal.panelTop : wellBg, tc, isLight ? 0.14f : 0.16f), 0.96f);
            const Color4 tTxt = isLight ? tc : UiTheme::Lerp(tc, pal.text, 0.32f);
            WinPlatform::DrawQuad(tr.x, tr.y, tr.w, tr.h, tBg);
            DrawRectBorder(tr, 0.8f, WithAlpha(tc, isLight ? 0.74f : 0.84f));
            const char* zhLbl = (tagW >= 34.0f) ? activeTags[t].zhLong : activeTags[t].zhShort;
            DrawTextCentered(font, tr, Loc::L(activeTags[t].en, zhLbl), 0.15f, tTxt, 2.0f);
        }
    }

    const Color4 foleyBg = WithAlpha(UiTheme::Lerp(isLight ? pal.panelTop : wellBg, surfCol, isLight ? 0.14f : 0.16f), 0.96f);
    const Color4 foleyTxt = isLight ? pal.text : UiTheme::Lerp(surfCol, pal.text, 0.34f);
    WinPlatform::DrawQuad(foleyPill.x, foleyPill.y, foleyPill.w, foleyPill.h, foleyBg);
    DrawRectBorder(foleyPill, 0.85f, WithAlpha(surfCol, isLight ? 0.72f : 0.82f));
    WinPlatform::DrawQuad(foleyPill.x + 1.0f, foleyPill.y + 1.0f, 3.0f, foleyPill.h - 2.0f, surfCol);

    const RectF pillTxtRect = { foleyPill.x + 5.0f, foleyPill.y, foleyPill.w - 6.5f, foleyPill.h };
    DrawTextCentered(font, pillTxtRect, Loc::L(surf.labelEn, surf.labelZh), 0.16f, foleyTxt, 2.0f);
}
