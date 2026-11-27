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

namespace WinPlatform {
    bool Init(const char* title, int width, int height);
    void Shutdown();
    bool PollEvents();
    void BeginFrame(float r = 0.08f, float g = 0.09f, float b = 0.12f);
    void EndFrame();

    int GetWindowWidth();
    int GetWindowHeight();
    void SetVirtualResolution(float vw, float vh);
    float GetVirtualWidth();
    float GetVirtualHeight();
    void SetFullscreen(bool fullscreen);
    void ToggleFullscreen();
    bool IsFullscreen();

    float GetDeltaTime();
    double GetTimeSeconds();
    float GetFps();
    float GetFrameTimeMs();
    int GetDisplayRefreshRate();
    void SetVSync(bool enabled);
    bool IsVSyncEnabled();

    bool IsKeyDown(int vk);
    bool WasKeyPressed(int vk);
    void GetMousePos(float& vx, float& vy);
    bool IsMouseDown(int button);
    bool WasMousePressed(int button);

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

    std::string FindAssetsRoot();
}
