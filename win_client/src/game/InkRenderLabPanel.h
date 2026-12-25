#pragma once
#include "platform/win_platform.h"
#include "engine/HgeFont.h"
#include <cstdint>

struct RenderLabSettings {
    static constexpr int kArtStyleCount = 5;

    bool shadows2D     = true; // 2D Raymarched Soft Shadows
    bool planarSSR     = true; // GPU Planar Reflections
    bool caustics      = true; // Voronoi Water & Wet-Stone Caustics
    bool contactAO     = true; // 2D Screen-Space Contact Crevice AO
    bool godRays       = true; // 12-Step Occluded Volumetric God-Rays
    bool livingEcology = true; // Biome Wildlife / Egrets / Jellyfish / Astrolabes
    bool springWater   = true; // Interactive 1D Spring-Wave Water
    int  artStyleMode  = 0;    // 0=Cyber-Ink, 1=Ukiyo-e, 2=Cel-Talisman, 3=Anamorphic, 4=Sumi-e Noir

    static const char* ArtStyleName(int mode, bool zh);

    void ApplyPresetUltra();
    void ApplyPresetEco();
    bool IsUltra() const;
    bool IsEco() const;
    int  CountDisabled() const;
    void ApplyToPostFx(PostFxParams& fx) const;
};

struct AudioTelemetry {
    float       overlayGain   = 0.0f;    // 0.0 (ZEN) .. 1.0 (COMBAT) adaptive BGM layer gain
    float       beatPulse     = 0.0f;    // 0.0 .. 1.0 optional live audio beat/bass pulse
    const char* surfaceLabel  = "STONE"; // "WOOD" / "WET" / "METAL" / "ICE" / "WATER" / "UNDERWATER" / "STONE"
    const char* bgmTrackName  = nullptr; // Optional active BGM track id/label (e.g. "ink_bgm_drum_boss")
    float       lowPassAmount = 0.0f;    // 0..1 active LPF muffler (underwater/slow-mo/pause)
    float       reverbAmount  = 0.0f;    // 0..1 active cavern reverb
    bool        customBgm     = false;   // true when loaded from userdata/music/

    static const char* SurfaceLabelFromKind(int surfaceKind) {
        switch (surfaceKind) {
            case 0:  return "WOOD";
            case 1:  return "WET";
            case 2:  return "METAL";
            case 3:  return "ICE";
            case 4:  return "WATER";
            default: return "STONE";
        }
    }
};

struct RenderLabTelemetry {
    float    avgMs       = 0.0f;
    float    p99Ms       = 0.0f;
    float    fps         = 0.0f;
    uint32_t drawCalls   = 0;
    uint32_t quads       = 0;
    uint32_t postPasses  = 0;
    int      sampleCount = 0;
};

class InkRenderLabPanel {
public:
    static constexpr int   kHistorySize       = 60;
    static constexpr int   kToggleCount       = 7;
    static constexpr float kRecommendedWidth  = 205.0f;
    static constexpr float kRecommendedHeight = 206.0f;

    RenderLabSettings&       GetSettings()       { return m_settings; }
    const RenderLabSettings& GetSettings() const { return m_settings; }
    void SetSettings(const RenderLabSettings& settings) { m_settings = settings; }

    void SetArtStyleMode(int mode);
    int  GetArtStyleMode() const { return m_settings.artStyleMode; }

    void ApplyPresetUltra() { m_settings.ApplyPresetUltra(); }
    void ApplyPresetEco()   { m_settings.ApplyPresetEco(); }
    void ApplyToPostFx(PostFxParams& fx) const { m_settings.ApplyToPostFx(fx); }

    void RecordFrameSample(float frameMs, const RenderFrameStats& stats);
    void ResetTelemetry();
    const RenderLabTelemetry& GetTelemetry() const { return m_telemetry; }
    float GetHistorySample(int indexFromOldest) const;

    // Interactive click handler; returns true when any art style, toggle, or preset changed.
    bool Update(float panelX, float panelY, float panelW, float mx, float my, bool clicked);

    // Draws the Cyber-Ink Render Lab column at (panelX, panelY, panelW, kRecommendedHeight).
    // uiSkin = -1 uses the currently active UiTheme::GetSkin() (Cyber-Ink's Celeste / custom skin).
    void Draw(const HgeFont& font, float panelX, float panelY, float panelW,
              float mx, float my, const AudioTelemetry& audioInfo, int uiSkin = -1) const;

private:
    void RecomputeTelemetry(const RenderFrameStats& stats);

    RenderLabSettings  m_settings{};
    float              m_frameHistory[kHistorySize]{};
    int                m_historyHead  = 0;
    int                m_historyCount = 0;
    RenderLabTelemetry m_telemetry{};
};
