#include "platform/win_platform.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>
#include <gl/GL.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cstring>
#include <cstdio>
#include <vector>
#include <cmath>

namespace {
    HWND g_hwnd = nullptr;
    HDC g_hdc = nullptr;
    HGLRC g_hglrc = nullptr;
    ULONG_PTR g_gdiplusToken = 0;
    bool g_running = true;

    int g_winW = 960;
    int g_winH = 640;
    int g_vpX = 0;
    int g_vpY = 0;
    int g_vpW = 960;
    int g_vpH = 640;
    float g_virtW = 480.0f;
    float g_virtH = 320.0f;
    bool g_fullscreen = false;
    WINDOWPLACEMENT g_savedPlacement{ sizeof(WINDOWPLACEMENT) };

    void UpdateViewportRect() {
        if (g_winW < 1) g_winW = 1;
        if (g_winH < 1) g_winH = 1;
        const float targetAspect = 1.5f; // 480x320 = 3:2
        float curAspect = (float)g_winW / (float)g_winH;
        if (curAspect > targetAspect + 0.001f) {
            g_vpH = g_winH;
            g_vpW = (int)(g_winH * targetAspect + 0.5f);
            g_vpX = (g_winW - g_vpW) / 2;
            g_vpY = 0;
        } else if (curAspect < targetAspect - 0.001f) {
            g_vpW = g_winW;
            g_vpH = (int)(g_winW / targetAspect + 0.5f);
            g_vpX = 0;
            g_vpY = (g_winH - g_vpH) / 2;
        } else {
            g_vpX = 0; g_vpY = 0; g_vpW = g_winW; g_vpH = g_winH;
        }
        if (g_vpW < 1) g_vpW = 1;
        if (g_vpH < 1) g_vpH = 1;
    }

    LARGE_INTEGER g_freq{};
    LARGE_INTEGER g_startTime{};
    LARGE_INTEGER g_lastTime{};
    LARGE_INTEGER g_frameStart{};
    float g_dt = 1.0f / 60.0f;
    float g_fps = 60.0f;
    float g_frameTimeMs = 16.67f;
    uint32_t g_boundTexId = 0;
    bool g_tex2dEnabled = false;
    int g_fpsFrameCount = 0;
    double g_fpsAccumSec = 0.0;
    int g_displayHz = 60;
    bool g_vsyncEnabled = true;
    bool g_hasWglSwapInterval = false;
    bool g_timerPeriodSet = false;

    typedef BOOL(WINAPI* PFNWGLSWAPINTERVALEXTPROC)(int interval);
    PFNWGLSWAPINTERVALEXTPROC g_wglSwapIntervalEXT = nullptr;

    int QueryDisplayHz() {
        DEVMODEA dm{};
        dm.dmSize = sizeof(dm);
        if (EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &dm) &&
            dm.dmDisplayFrequency >= 30 && dm.dmDisplayFrequency <= 500) {
            return (int)dm.dmDisplayFrequency;
        }
        return 60;
    }

    bool g_keysDown[256]{};
    bool g_keysPrev[256]{};
    bool g_mouseDown[3]{};
    bool g_mousePrev[3]{};
    float g_mouseX = 0.0f;
    float g_mouseY = 0.0f;

    LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        switch (msg) {
        case WM_CLOSE:
        case WM_DESTROY:
            g_running = false;
            PostQuitMessage(0);
            return 0;
        case WM_SIZE:
            g_winW = LOWORD(lParam);
            g_winH = HIWORD(lParam);
            if (g_winW < 1) g_winW = 1;
            if (g_winH < 1) g_winH = 1;
            UpdateViewportRect();
            return 0;
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (wParam < 256) g_keysDown[wParam] = true;
            return 0;
        case WM_KEYUP:
        case WM_SYSKEYUP:
            if (wParam < 256) g_keysDown[wParam] = false;
            return 0;
        case WM_MOUSEMOVE: {
            int mx = (short)LOWORD(lParam);
            int my = (short)HIWORD(lParam);
            if (g_vpW > 0 && g_vpH > 0) {
                g_mouseX = (float)(mx - g_vpX) * 480.0f / (float)g_vpW;
                g_mouseY = (float)(my - g_vpY) * 320.0f / (float)g_vpH;
            }
            return 0;
        }
        case WM_LBUTTONDOWN: g_mouseDown[0] = true; return 0;
        case WM_LBUTTONUP:   g_mouseDown[0] = false; return 0;
        case WM_RBUTTONDOWN: g_mouseDown[1] = true; return 0;
        case WM_RBUTTONUP:   g_mouseDown[1] = false; return 0;
        case WM_MBUTTONDOWN: g_mouseDown[2] = true; return 0;
        case WM_MBUTTONUP:   g_mouseDown[2] = false; return 0;
        case WM_DISPLAYCHANGE:
            g_displayHz = QueryDisplayHz();
            return 0;
        case WM_ENTERSIZEMOVE:
        case WM_EXITSIZEMOVE:
            std::memset(g_keysDown, 0, sizeof(g_keysDown));
            std::memset(g_keysPrev, 0, sizeof(g_keysPrev));
            QueryPerformanceCounter(&g_lastTime);
            return 0;
        case WM_KILLFOCUS:
            std::memset(g_keysDown, 0, sizeof(g_keysDown));
            std::memset(g_keysPrev, 0, sizeof(g_keysPrev));
            std::memset(g_mouseDown, 0, sizeof(g_mouseDown));
            std::memset(g_mousePrev, 0, sizeof(g_mousePrev));
            return 0;
        case WM_ACTIVATEAPP:
            if (wParam == FALSE) {
                std::memset(g_keysDown, 0, sizeof(g_keysDown));
                std::memset(g_keysPrev, 0, sizeof(g_keysPrev));
                std::memset(g_mouseDown, 0, sizeof(g_mouseDown));
                std::memset(g_mousePrev, 0, sizeof(g_mousePrev));
            }
            return 0;
        }
        return DefWindowProcA(hwnd, msg, wParam, lParam);
    }

    std::wstring ToWide(const std::string& s) {
        if (s.empty()) return L"";
        int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
        std::wstring ws(n, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &ws[0], n);
        return ws;
    }
}

namespace WinPlatform {

bool Init(const char* title, int width, int height) {
    g_winW = width;
    g_winH = height;

    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    Gdiplus::GdiplusStartup(&g_gdiplusToken, &gdiplusStartupInput, nullptr);

    HINSTANCE hInst = GetModuleHandleA(nullptr);
    WNDCLASSA wc{};
    wc.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = "MiniDashWinClass";
    RegisterClassA(&wc);

    RECT rc = { 0, 0, width, height };
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);

    g_hwnd = CreateWindowExA(
        0, wc.lpszClassName, title,
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        nullptr, nullptr, hInst, nullptr);
    if (!g_hwnd) return false;

    g_hdc = GetDC(g_hwnd);
    if (!g_hdc) { Shutdown(); return false; }
    PIXELFORMATDESCRIPTOR pfd{};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cAlphaBits = 8;
    pfd.cDepthBits = 16;
    pfd.iLayerType = PFD_MAIN_PLANE;

    int pf = ChoosePixelFormat(g_hdc, &pfd);
    if (!pf || !SetPixelFormat(g_hdc, pf, &pfd)) { Shutdown(); return false; }
    g_hglrc = wglCreateContext(g_hdc);
    if (!g_hglrc || !wglMakeCurrent(g_hdc, g_hglrc)) { Shutdown(); return false; }

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_DEPTH_TEST);

    if (timeBeginPeriod(1) == TIMERR_NOERROR) {
        g_timerPeriodSet = true;
    }
    g_displayHz = QueryDisplayHz();
    g_wglSwapIntervalEXT = (PFNWGLSWAPINTERVALEXTPROC)wglGetProcAddress("wglSwapIntervalEXT");
    g_hasWglSwapInterval = (g_wglSwapIntervalEXT != nullptr);
    SetVSync(true);

    QueryPerformanceFrequency(&g_freq);
    QueryPerformanceCounter(&g_startTime);
    g_lastTime = g_startTime;
    g_frameStart = g_startTime;
    return true;
}

void Shutdown() {
    if (g_timerPeriodSet) {
        timeEndPeriod(1);
        g_timerPeriodSet = false;
    }
    if (g_hglrc) {
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(g_hglrc);
        g_hglrc = nullptr;
    }
    if (g_hdc && g_hwnd) {
        ReleaseDC(g_hwnd, g_hdc);
        g_hdc = nullptr;
    }
    if (g_hwnd) {
        DestroyWindow(g_hwnd);
        g_hwnd = nullptr;
    }
    if (g_gdiplusToken) {
        Gdiplus::GdiplusShutdown(g_gdiplusToken);
        g_gdiplusToken = 0;
    }
}

bool PollEvents() {
    std::memcpy(g_keysPrev, g_keysDown, sizeof(g_keysDown));
    std::memcpy(g_mousePrev, g_mouseDown, sizeof(g_mouseDown));

    MSG msg;
    while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) g_running = false;
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    // Avoid 100% CPU spin while minimized
    if (g_running && g_hwnd && IsIconic(g_hwnd)) {
        Sleep(16);
    }

    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    double rawDt = double(now.QuadPart - g_lastTime.QuadPart) / double(g_freq.QuadPart);
    g_lastTime = now;
    g_frameStart = now;

    if (rawDt > 0.0) {
        g_fpsFrameCount++;
        g_fpsAccumSec += rawDt;
        if (g_fpsAccumSec >= 0.25) {
            g_fps = (float)((double)g_fpsFrameCount / g_fpsAccumSec);
            g_frameTimeMs = (float)((g_fpsAccumSec / (double)g_fpsFrameCount) * 1000.0);
            g_fpsFrameCount = 0;
            g_fpsAccumSec = 0.0;
        }
    }

    if (rawDt > 0.05) rawDt = 0.05;
    if (rawDt < 0.0001) rawDt = 0.0001;
    g_dt = (float)rawDt;

    return g_running;
}

void BeginFrame(float r, float g, float b) {
    UpdateViewportRect();
    glViewport(0, 0, g_winW, g_winH);
    glClearColor(0.02f, 0.02f, 0.04f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glViewport(g_vpX, g_vpY, g_vpW, g_vpH);
    glEnable(GL_SCISSOR_TEST);
    glScissor(g_vpX, g_vpY, g_vpW, g_vpH);
    glClearColor(r, g, b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0.0, (double)g_virtW, (double)g_virtH, 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    g_boundTexId = 0;
    g_tex2dEnabled = false;
    glDisable(GL_TEXTURE_2D);
}

void EndFrame() {
    SwapBuffers(g_hdc);
    // When VSync is active and wglSwapIntervalEXT is available, SwapBuffers paces cleanly to the monitor refresh rate.
    // Fallback precision pacing to monitor Hz if the GL driver lacks wglSwapIntervalEXT.
    if (g_vsyncEnabled && !g_hasWglSwapInterval && g_displayHz > 0) {
        const double targetSec = 1.0 / (double)g_displayHz;
        LARGE_INTEGER now;
        for (;;) {
            QueryPerformanceCounter(&now);
            double elapsed = double(now.QuadPart - g_frameStart.QuadPart) / double(g_freq.QuadPart);
            double rem = targetSec - elapsed;
            if (rem <= 0.0) break;
            if (rem > 0.002) {
                Sleep(1);
            } else {
                YieldProcessor();
            }
        }
    }
}

int GetWindowWidth() { return g_winW; }
int GetWindowHeight() { return g_winH; }
void SetVirtualResolution(float vw, float vh) { g_virtW = vw; g_virtH = vh; }
float GetVirtualWidth() { return g_virtW; }
float GetVirtualHeight() { return g_virtH; }

void SetFullscreen(bool fullscreen) {
    if (!g_hwnd || g_fullscreen == fullscreen) return;
    DWORD style = (DWORD)GetWindowLongA(g_hwnd, GWL_STYLE);
    if (fullscreen) {
        MONITORINFO mi{ sizeof(MONITORINFO) };
        if (GetWindowPlacement(g_hwnd, &g_savedPlacement) &&
            GetMonitorInfoA(MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLongA(g_hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(g_hwnd, HWND_TOP,
                         mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left,
                         mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            g_fullscreen = true;
        }
    } else {
        SetWindowLongA(g_hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(g_hwnd, &g_savedPlacement);
        SetWindowPos(g_hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        g_fullscreen = false;
    }
}

void ToggleFullscreen() { SetFullscreen(!g_fullscreen); }
bool IsFullscreen() { return g_fullscreen; }
float GetDeltaTime() { return g_dt; }
float GetFps() { return g_fps; }
float GetFrameTimeMs() { return g_frameTimeMs; }
int GetDisplayRefreshRate() { return g_displayHz; }

void SetVSync(bool enabled) {
    g_vsyncEnabled = enabled;
    if (g_wglSwapIntervalEXT) {
        g_wglSwapIntervalEXT(enabled ? 1 : 0);
    }
}

bool IsVSyncEnabled() { return g_vsyncEnabled; }

double GetTimeSeconds() {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return double(now.QuadPart - g_startTime.QuadPart) / double(g_freq.QuadPart);
}

bool IsKeyDown(int vk) { return (vk >= 0 && vk < 256) ? g_keysDown[vk] : false; }
bool WasKeyPressed(int vk) { return (vk >= 0 && vk < 256) ? (g_keysDown[vk] && !g_keysPrev[vk]) : false; }
void GetMousePos(float& vx, float& vy) { vx = g_mouseX; vy = g_mouseY; }
bool IsMouseDown(int button) { return (button >= 0 && button < 3) ? g_mouseDown[button] : false; }
bool WasMousePressed(int button) { return (button >= 0 && button < 3) ? (g_mouseDown[button] && !g_mousePrev[button]) : false; }

Texture LoadTexture(const std::string& path) {
    Texture tex{};
    std::wstring wpath = ToWide(path);
    Gdiplus::Bitmap bmp(wpath.c_str());
    if (bmp.GetLastStatus() != Gdiplus::Ok) return tex;

    int w = (int)bmp.GetWidth();
    int h = (int)bmp.GetHeight();
    Gdiplus::Rect rect(0, 0, w, h);
    Gdiplus::BitmapData bd{};
    if (bmp.LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bd) != Gdiplus::Ok) {
        return tex;
    }

    std::vector<uint8_t> rgba((size_t)w * (size_t)h * 4);
    const uint8_t* src = (const uint8_t*)bd.Scan0;
    for (int y = 0; y < h; ++y) {
        const uint8_t* row = src + y * bd.Stride;
        uint8_t* dst = rgba.data() + (size_t)y * w * 4;
        for (int x = 0; x < w; ++x) {
            dst[x * 4 + 0] = row[x * 4 + 2]; // R
            dst[x * 4 + 1] = row[x * 4 + 1]; // G
            dst[x * 4 + 2] = row[x * 4 + 0]; // B
            dst[x * 4 + 3] = row[x * 4 + 3]; // A
        }
    }
    bmp.UnlockBits(&bd);

    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());

    tex.id = id;
    tex.width = w;
    tex.height = h;
    return tex;
}

void FreeTexture(Texture& tex) {
    if (tex.id) {
        if (g_boundTexId == tex.id) g_boundTexId = 0;
        GLuint id = tex.id;
        glDeleteTextures(1, &id);
        tex.id = 0;
    }
    tex.width = tex.height = 0;
}

void DrawQuad(float x, float y, float w, float h, const Color4& col) {
    if (g_tex2dEnabled) {
        glDisable(GL_TEXTURE_2D);
        g_tex2dEnabled = false;
    }
    glColor4f(col.r, col.g, col.b, col.a);
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void DrawRotatedQuad(float cx, float cy, float w, float h, float angleDeg, const Color4& col) {
    if (g_tex2dEnabled) {
        glDisable(GL_TEXTURE_2D);
        g_tex2dEnabled = false;
    }
    glColor4f(col.r, col.g, col.b, col.a);
    glPushMatrix();
    glTranslatef(cx, cy, 0.0f);
    glRotatef(angleDeg, 0.0f, 0.0f, 1.0f);
    glBegin(GL_QUADS);
    glVertex2f(-w * 0.5f, -h * 0.5f);
    glVertex2f( w * 0.5f, -h * 0.5f);
    glVertex2f( w * 0.5f,  h * 0.5f);
    glVertex2f(-w * 0.5f,  h * 0.5f);
    glEnd();
    glPopMatrix();
}

void DrawTexturedQuad(uint32_t texId, float x, float y, float w, float h,
                      float u0, float v0, float u1, float v1,
                      const Color4& col, float angleDeg) {
    if (!texId) return;
    if (!g_tex2dEnabled) {
        glEnable(GL_TEXTURE_2D);
        g_tex2dEnabled = true;
    }
    if (g_boundTexId != texId) {
        glBindTexture(GL_TEXTURE_2D, texId);
        g_boundTexId = texId;
    }
    glColor4f(col.r, col.g, col.b, col.a);

    if (std::fabs(angleDeg) > 0.001f) {
        glPushMatrix();
        float cx = x + w * 0.5f;
        float cy = y + h * 0.5f;
        glTranslatef(cx, cy, 0.0f);
        glRotatef(angleDeg, 0.0f, 0.0f, 1.0f);
        glBegin(GL_QUADS);
        glTexCoord2f(u0, v0); glVertex2f(-w * 0.5f, -h * 0.5f);
        glTexCoord2f(u1, v0); glVertex2f( w * 0.5f, -h * 0.5f);
        glTexCoord2f(u1, v1); glVertex2f( w * 0.5f,  h * 0.5f);
        glTexCoord2f(u0, v1); glVertex2f(-w * 0.5f,  h * 0.5f);
        glEnd();
        glPopMatrix();
    } else {
        glBegin(GL_QUADS);
        glTexCoord2f(u0, v0); glVertex2f(x, y);
        glTexCoord2f(u1, v0); glVertex2f(x + w, y);
        glTexCoord2f(u1, v1); glVertex2f(x + w, y + h);
        glTexCoord2f(u0, v1); glVertex2f(x, y + h);
        glEnd();
    }
}

void SetScissor(bool enable, int x, int y, int w, int h) {
    if (enable) {
        glEnable(GL_SCISSOR_TEST);
        glScissor(x, g_winH - (y + h), w, h);
    } else {
        glDisable(GL_SCISSOR_TEST);
    }
}

void SetOrthoProjection(float vw, float vh) {
    g_virtW = vw;
    g_virtH = vh;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0.0, (double)vw, (double)vh, 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    g_boundTexId = 0;
    g_tex2dEnabled = false;
    glDisable(GL_TEXTURE_2D);
}

bool SaveFramebufferBMP(const std::string& path) {
    int w = g_winW;
    int h = g_winH;
    int rowStride = ((w * 3 + 3) & ~3);
    std::vector<uint8_t> pixels((size_t)rowStride * (size_t)h);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, w, h, 0x80E0 /*GL_BGR_EXT*/, GL_UNSIGNED_BYTE, pixels.data());

    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;

    BITMAPFILEHEADER bfh{};
    BITMAPINFOHEADER bih{};
    bfh.bfType = 0x4D42;
    bfh.bfOffBits = sizeof(bfh) + sizeof(bih);
    bfh.bfSize = bfh.bfOffBits + (DWORD)pixels.size();
    bih.biSize = sizeof(bih);
    bih.biWidth = w;
    bih.biHeight = h;
    bih.biPlanes = 1;
    bih.biBitCount = 24;
    bih.biCompression = BI_RGB;
    bih.biSizeImage = (DWORD)pixels.size();

    std::fwrite(&bfh, sizeof(bfh), 1, f);
    std::fwrite(&bih, sizeof(bih), 1, f);
    std::fwrite(pixels.data(), 1, pixels.size(), f);
    std::fclose(f);
    return true;
}

std::string FindAssetsRoot() {
    char exePath[MAX_PATH]{};
    if (GetModuleFileNameA(nullptr, exePath, MAX_PATH) > 0) {
        std::string dir(exePath);
        size_t pos = dir.find_last_of("\\/");
        if (pos != std::string::npos) {
            dir.resize(pos);
            std::string portable = dir + "/assets/game";
            if (GetFileAttributesA((portable + "/images/allcommon.cfg").c_str()) != INVALID_FILE_ATTRIBUTES) {
                SetCurrentDirectoryA(dir.c_str());
                return portable;
            }
        }
    }
    const char* candidates[] = {
        "assets/game",
        "../extracted/assets/game",
        "../../extracted/assets/game",
        "extracted/assets/game"
    };
    for (const char* c : candidates) {
        std::string test = std::string(c) + "/images/allcommon.cfg";
        DWORD attr = GetFileAttributesA(test.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES) {
            return c;
        }
    }
    return "../extracted/assets/game";
}

} // namespace WinPlatform
