#pragma once
#include <cstdint>
#include <string>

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
};

namespace WinPlatform {
    bool Init(const char* title, int width, int height);
    void Shutdown();
    bool PollEvents();
    void BeginFrame(float r = 0.08f, float g = 0.09f, float b = 0.12f);
    void EndFrame();
    void FlushBatch();

    int GetWindowWidth();
    int GetWindowHeight();
    void SetVirtualResolution(float vw, float vh);
    float GetVirtualWidth();
    float GetVirtualHeight();
    float GetBaseVirtualWidth();
    float GetBaseVirtualHeight();
    void SetWidescreen(bool enabled, bool resizeWindow = false);
    bool IsWidescreen();
    void SetFullscreen(bool fullscreen);
    void ToggleFullscreen();
    bool IsFullscreen();
    void SetAdditiveBlending(bool additive);
    void SetCursorVisible(bool visible);
    bool PopFocusLostFlag();

    float GetDeltaTime();
    double GetTimeSeconds();
    float GetFps();
    float GetFrameTimeMs();
    int GetDisplayRefreshRate();
    void SetVSync(bool enabled);
    bool IsVSyncEnabled();

    bool IsKeyDown(int vk);
    bool WasKeyPressed(int vk);
    std::string PopTypedText();
    void GetMousePos(float& vx, float& vy);
    bool IsMouseDown(int button);
    bool WasMousePressed(int button);
    float GetMouseWheelDelta();
    const GamepadState& GetGamepad();

    Texture LoadTexture(const std::string& path);
    void FreeTexture(Texture& tex);

    void DrawQuad(float x, float y, float w, float h, const Color4& col);
    void DrawRotatedQuad(float cx, float cy, float w, float h, float angleDeg, const Color4& col);
    void DrawTexturedQuad(uint32_t texId, float x, float y, float w, float h,
                          float u0, float v0, float u1, float v1,
                          const Color4& col = {1,1,1,1}, float angleDeg = 0.0f);
    void SetScissor(bool enable, int x = 0, int y = 0, int w = 0, int h = 0);
    void SetOrthoProjection(float vw, float vh);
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
    bool EnsureDirectoryTree(const std::string& dirPath);
    void InitUserDataStorage();
    bool MigrateLegacyUserDataFrom(const std::string& legacyRoot, const std::string& targetUserDataDir);
}
