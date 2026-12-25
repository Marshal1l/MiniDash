#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct FontBakedGlyph {
    uint32_t cp = 0;
    int x = 0, y = 0, w = 0, h = 0;
    int pre = 0, post = 0;
};

struct Texture {
    uint32_t id = 0;
    int width = 0;
    int height = 0;
};

struct Color4 {
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
};

struct GamepadState {
    bool connected = false;
    bool left = false;
    bool right = false;
    bool up = false;
    bool down = false;
    bool leftPressed = false;
    bool rightPressed = false;
    bool upPressed = false;
    bool downPressed = false;
    bool jumpDown = false;
    bool jumpPressed = false;
    bool specialDown = false;
    bool specialPressed = false;
    bool pausePressed = false;
    bool restartPressed = false;
    bool backPressed = false;
    bool shieldPressed = false;
    bool slowMoPressed = false;
    float rightStickX = 0.0f; // -1..+1 deadzoned (+right)
    float rightStickY = 0.0f; // -1..+1 deadzoned (+down / -up, matching screen Y)
    bool anyInput = false;    // true whenever any button, trigger, dpad, or stick exceeds deadzone
};

struct ShaderLight2D {
    float u = 0.5f;
    float v = 0.5f;
    float radius = 0.25f;
    float intensity = 1.0f;
    float r = 1.0f, g = 0.95f, b = 0.85f;
    float pad = 0.0f;
};

struct ShaderHeatZone {
    float u0 = 0.0f, v0 = 0.0f, u1 = 0.0f, v1 = 0.0f;
};

struct ShaderReflectPlane {
    float u0 = 0.0f, vTop = 0.0f, u1 = 0.0f, vBot = 0.0f;
    float strength = 0.0f;   // 0..1 reflection intensity
    float roughness = 0.25f; // 0..1 wave/surface roughness
    float waveScale = 1.0f;  // ripple distortion scale
    float kind = 0.0f;       // 0=wet stone brick, 1=water pool (caustics+ripple), 2=polished ice/marble
};

struct RenderFrameStats {
    uint32_t drawCalls = 0;
    uint32_t quadsSubmitted = 0;
    uint32_t vbDiscards = 0;
    uint32_t texSwitches = 0;
    uint32_t blendSwitches = 0;
    uint32_t postPasses = 0;
};

struct PrebakedQuad {
    float x0, y0, x1, y1, x2, y2, x3, y3;
    Color4 c0, c1, c2, c3;
};

struct PostFxParams {
    bool  masterEnabled = true;
    float bloomStrength = 0.55f;      // 0.00 .. 1.50
    int   retroFilter = 0;            // 0=OFF (HD), 1=AUTO, 2=CRT, 3=GAMEBOY, 4=NOIR, 5=LCD, 6=SYNTHWAVE, 7=SKETCH
    int   darkLightMode = 0;          // 0=AUTO (Bonus 6), 1=OFF, 2=DIM, 3=DEEP
    float distortionStrength = 1.0f;  // 0.00 .. 1.50
    float vignetteStrength = 0.0f;    // 0.00 .. 1.00

    // Per-frame dynamic state
    int   activeThemeIdx = 0;         // ThemeCatalog 0..9
    float timeSec = 0.0f;
    float slowMoAmount = 0.0f;        // 0..1
    float shockwaveProgress = 0.0f;   // 0..1 (0 = inactive)
    float shockwaveStrength = 0.0f;   // 0..1
    float shockwaveU = 0.5f;
    float shockwaveV = 0.5f;
    float shockwaveTintR = 0.35f, shockwaveTintG = 0.90f, shockwaveTintB = 1.0f;
    float lightningFlash = 0.0f;      // 0..1
    float stormOvercast = 0.0f;       // 0..1
    float globalHeatHaze = 0.0f;      // 0..1
    float audioBass = 0.0f;           // 0..1 low-frequency energy
    float audioMid = 0.0f;            // 0..1 mid-frequency energy
    float audioHigh = 0.0f;           // 0..1 high-frequency energy
    float audioReactiveStr = 0.0f;    // 0..1.5 user reactive strength
    float scrollX = 0.0f;             // world camera X for parallax shader backgrounds (e.g. Ink-Wash Shan-Shui)
    float scrollY = 0.0f;             // world camera Y for camera-locked shader brushwork
    int   inkMood = 0;                // 0..9 existing + 10=BambooMist, 11=SunkenShrine, 12=VolcanicForge, 13=AstralObservatory
    int   inkArtStyle = 0;            // 0=Cyber-Ink, 1=Ukiyo-e Woodblock, 2=Cel-Talisman, 3=Anamorphic Cinema, 4=Sumi-e Noir
    float inkDashFlash = 0.0f;        // 0..1 brief horizontal dash contrast pulse
    float inkParryFlash = 0.0f;       // 0..1 brief radial chromatic + luminous focus pulse on perfect parry
    float inkImpactFrame = 0.0f;      // 0..1 brief white-hot/high-contrast hit impact frame pulse
    uint32_t inkBgTexId = 0;          // 0 = procedural fallback (Classic InkWash)
    float inkCyberAmount = 0.0f;      // 0 = pure Song InkWash, 1 = Katana ZERO Cyber-Ink fusion

    int   lightCount = 0;             // 0..16
    ShaderLight2D lights[16]{};
    int   heatZoneCount = 0;          // 0..8
    ShaderHeatZone heatZones[8]{};

    // Wave R1-R3: Deferred-Lite 2D shadows, world-space procedural normals, volumetric god-rays & GPU SSR
    float viewW = 480.0f;
    float viewH = 320.0f;
    bool  hasOccluderMask = false;
    bool  enableRaymarchShadows = true;
    bool  enableGodRays = true;
    bool  enableSSR = true;
    bool  enableCaustics = true;
    bool  enableContactAO = true;
    int   reflectPlaneCount = 0;      // 0..24
    ShaderReflectPlane reflectPlanes[24]{};
};

namespace WinPlatform {
    bool Init(const char* title, int width, int height);
    void Shutdown();
    bool PollEvents();
    void BeginFrame(float r = 0.08f, float g = 0.09f, float b = 0.12f);
    void EndFrame();

    void SetVirtualResolution(float vw, float vh);
    float GetVirtualWidth();
    float GetVirtualHeight();
    float GetBaseVirtualWidth();
    float GetBaseVirtualHeight();
    float GetViewportScaleX();
    float GetViewportScaleY();
    void SetWidescreen(bool enabled, bool resizeWindow = false);
    bool IsWidescreen();
    void SetFullscreen(bool fullscreen);
    void ToggleFullscreen();
    bool IsFullscreen();
    void SetAdditiveBlending(bool additive);
    void SetCursorVisible(bool visible);
    bool PopFocusLostFlag();
    bool IsMinimized();
    bool IsInSizeMove();
    uint64_t GetFrameIndex();
    void SetFrameCapEnabled(bool enabled);
    void SetFontBakeBudgetEnabled(bool enabled);
    bool IsFontBakeBudgetEnabled();

    float GetDeltaTime();
    double GetTimeSeconds();
    float GetFps();
    float GetFrameTimeMs();
    void GetFrameTimeHistory(float outMs[60], int& outHead); // 60-sample circular buffer (outHead = next write / oldest idx)
    int GetDisplayRefreshRate();
    void SetVSync(bool enabled);

    bool IsKeyDown(int vk);
    bool WasKeyPressed(int vk);
    bool WasAnyKeyOrMouseInput();
    int GetLastPressedVk();
    std::string PopTypedText();
    void GetMousePos(float& vx, float& vy);
    bool IsMouseDown(int button);
    bool WasMousePressed(int button);
    float GetMouseWheelDelta();
    const GamepadState& GetGamepad();
    void SetGamepadRumble(float leftLowFreq, float rightHighFreq, float durationSec);

    Texture LoadTexture(const std::string& path);
    Texture CreateTextureFromRGBA(const uint8_t* rgba, int w, int h, bool nearestFilter = false);
    void UpdateTextureSubRect(const Texture& tex, int x, int y, int w, int h, const uint8_t* rgba);
    bool RasterizeTrueTypeAtlas(const std::string& ttfPath, const std::string& systemFamily,
                                int targetPxH, int effectMode, bool pixelCrisp,
                                std::vector<uint8_t>& outRgba, int& outW, int& outH,
                                std::vector<FontBakedGlyph>& outGlyphs);
    bool RasterizeSingleGlyph(const std::string& ttfPath, const std::string& systemFamily,
                              uint32_t codepoint, int targetPxH, int effectMode, bool pixelCrisp,
                              std::vector<uint8_t>& outRgba, FontBakedGlyph& outGlyph);
    void FreeTexture(Texture& tex);

    void DrawQuad(float x, float y, float w, float h, const Color4& col);
    void DrawGradientQuad(float x, float y, float w, float h, const Color4& topCol, const Color4& botCol);
    void DrawGradientQuadH(float x, float y, float w, float h, const Color4& leftCol, const Color4& rightCol);
    void DrawRotatedQuad(float cx, float cy, float w, float h, float angleDeg, const Color4& col);
    void DrawTriangle(float x0, float y0, const Color4& c0,
                      float x1, float y1, const Color4& c1,
                      float x2, float y2, const Color4& c2);
    void DrawTriangle(float x0, float y0, float x1, float y1, float x2, float y2, const Color4& col);
    void DrawPolyQuad(float x0, float y0, const Color4& c0,
                      float x1, float y1, const Color4& c1,
                      float x2, float y2, const Color4& c2,
                      float x3, float y3, const Color4& c3);
    void DrawPrebakedQuadsOffset(const PrebakedQuad* quads, size_t count, float offX, float offY);
    void DrawTexturedQuad(uint32_t texId, float x, float y, float w, float h,
                          float u0, float v0, float u1, float v1,
                          const Color4& col = {1,1,1,1}, float angleDeg = 0.0f);
    void SetOrthoProjection(float vw, float vh);
    void SetPostFxParams(const PostFxParams& params);
    const PostFxParams& GetPostFxParams();
    void SetMaterialTextures(uint32_t stoneTexId, uint32_t causticTexId, uint32_t cloudNoiseTexId);
    void SetExtraMaterialTextures(uint32_t woodTexId, uint32_t metalTexId);
    void BeginOccluderPass();
    void EndOccluderPass();
    void BeginScenePass(float r = 0.08f, float g = 0.09f, float b = 0.12f, float a = 1.0f);
    void ResolveInkSceneToHdr();
    void EndHdrLightingAndCompositePass();
    void EndScenePass();
    const char* GetRendererBackendName();
    bool IsShaderPipelineReady();
    RenderFrameStats GetLastFrameStats();
    bool SaveFramebufferBMP(const std::string& path);
    bool OpenFileDialog(const char* title, const char* filter, std::string& outPath);
    bool SaveFileDialog(const char* title, const char* filter, const char* defaultExt,
                        const char* defaultName, std::string& outPath);

    std::string FindAssetsRoot();
    std::string GetExeDir();
    std::string GetUserDataDir();
    std::string GetSavesDir();
    std::string GetDefaultSavePath();
    std::string GetGhostsDir();
    std::string GetCustomLevelsDir();
    std::string GetInkCustomLevelsDir();
    std::string GetCustomFontsDir();
    bool EnsureDirectoryTree(const std::string& dirPath);
    void InitUserDataStorage();
    bool MigrateLegacyUserDataFrom(const std::string& legacyRoot, const std::string& targetUserDataDir);
}
