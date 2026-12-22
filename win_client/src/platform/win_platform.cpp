#include "platform/win_platform.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commdlg.h>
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
    float g_baseVirtW = 480.0f;
    float g_baseVirtH = 320.0f;
    bool g_widescreen = false;
    bool g_fullscreen = false;
    bool g_additiveBlend = false;
    bool g_cursorVisible = true;
    bool g_focusLostFlag = false;
    WINDOWPLACEMENT g_savedPlacement{ sizeof(WINDOWPLACEMENT) };

    void EnableDpiAwareness() {
        HMODULE user32 = GetModuleHandleA("user32.dll");
        if (!user32) return;
        typedef BOOL(WINAPI* PFNSETPROCESSDPIAWARENESSCONTEXT)(HANDLE);
        auto setCtx = (PFNSETPROCESSDPIAWARENESSCONTEXT)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
        if (setCtx) {
            // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 = (HANDLE)-4, fallback SYSTEM_AWARE = (HANDLE)-2
            if (setCtx((HANDLE)(intptr_t)-4)) return;
            if (setCtx((HANDLE)(intptr_t)-2)) return;
        }
        typedef BOOL(WINAPI* PFNSETPROCESSDPIAWARE)(void);
        auto setAware = (PFNSETPROCESSDPIAWARE)GetProcAddress(user32, "SetProcessDPIAware");
        if (setAware) setAware();
    }

    void UpdateViewportRect() {
        if (g_winW < 1) g_winW = 1;
        if (g_winH < 1) g_winH = 1;
        const float targetAspect = g_baseVirtW / g_baseVirtH; // 480x320 (3:2) or 568x320 (~16:9)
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
        HMONITOR hMon = g_hwnd ? MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTONEAREST) : nullptr;
        MONITORINFOEXA mi{};
        mi.cbSize = sizeof(mi);
        const char* devName = (hMon && GetMonitorInfoA(hMon, &mi)) ? mi.szDevice : nullptr;
        DEVMODEA dm{};
        dm.dmSize = sizeof(dm);
        if (devName && EnumDisplaySettingsA(devName, ENUM_CURRENT_SETTINGS, &dm) &&
            dm.dmDisplayFrequency >= 30 && dm.dmDisplayFrequency <= 500) {
            return (int)dm.dmDisplayFrequency;
        }
        dm = DEVMODEA{};
        dm.dmSize = sizeof(dm);
        if (EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &dm) &&
            dm.dmDisplayFrequency >= 30 && dm.dmDisplayFrequency <= 500) {
            return (int)dm.dmDisplayFrequency;
        }
        return 60;
    }

    bool g_keysDown[256]{};
    bool g_keysPrev[256]{};
    bool g_keysPressed[256]{};
    std::string g_typedText;
    bool g_mouseDown[3]{};
    bool g_mousePrev[3]{};
    bool g_mousePressed[3]{};
    float g_mouseX = 0.0f;
    float g_mouseY = 0.0f;
    float g_mouseWheelDelta = 0.0f;

    void UpdateMousePosFromLParam(LPARAM lParam) {
        int mx = (short)LOWORD(lParam);
        int my = (short)HIWORD(lParam);
        if (g_vpW > 0 && g_vpH > 0) {
            g_mouseX = (float)(mx - g_vpX) * g_baseVirtW / (float)g_vpW;
            g_mouseY = (float)(my - g_vpY) * g_baseVirtH / (float)g_vpH;
        }
    }

    // Zero-DLL dynamic XInput loader (supports xinput1_4 / xinput1_3 / xinput9_1_0)
    struct MiniXInputGamepad {
        WORD wButtons;
        BYTE bLeftTrigger;
        BYTE bRightTrigger;
        SHORT sThumbLX;
        SHORT sThumbLY;
        SHORT sThumbRX;
        SHORT sThumbRY;
    };
    struct MiniXInputState {
        DWORD dwPacketNumber;
        MiniXInputGamepad Gamepad;
    };
    typedef DWORD(WINAPI* PFNXINPUTGETSTATE)(DWORD dwUserIndex, MiniXInputState* pState);
    HMODULE g_xinputDll = nullptr;
    PFNXINPUTGETSTATE g_xinputGetState = nullptr;
    GamepadState g_gamepad{};
    GamepadState g_gamepadPrev{};
    bool g_gpPrevPause = false;
    bool g_gpPrevRestart = false;
    bool g_gpPrevBack = false;
    bool g_gpPrevShield = false;
    bool g_gpPrevSlow = false;
    bool g_gpNeedResync = true;

    void InitXInput() {
        const char* dlls[] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" };
        for (const char* name : dlls) {
            g_xinputDll = LoadLibraryA(name);
            if (g_xinputDll) {
                g_xinputGetState = (PFNXINPUTGETSTATE)GetProcAddress(g_xinputDll, "XInputGetState");
                if (g_xinputGetState) return;
                FreeLibrary(g_xinputDll);
                g_xinputDll = nullptr;
            }
        }
    }

    void PollXInput() {
        g_gamepadPrev = g_gamepad;
        g_gamepad = GamepadState{};
        if (!g_xinputGetState) return;
        // Do not accept background controller input when the game window is unfocused
        if (g_hwnd && GetForegroundWindow() != g_hwnd) {
            g_gpPrevPause = g_gpPrevRestart = g_gpPrevBack = g_gpPrevShield = g_gpPrevSlow = false;
            g_gpNeedResync = true;
            return;
        }
        MiniXInputState st{};
        bool found = false;
        for (DWORD idx = 0; idx < 4; ++idx) {
            if (g_xinputGetState(idx, &st) == 0) {
                found = true;
                break;
            }
        }
        if (!found) {
            g_gpPrevPause = g_gpPrevRestart = g_gpPrevBack = g_gpPrevShield = g_gpPrevSlow = false;
            g_gpNeedResync = true;
            return;
        }

        g_gamepad.connected = true;
        const WORD b = st.Gamepad.wButtons;
        constexpr SHORT kDeadzone = 10000;
        g_gamepad.left  = ((b & 0x0004) != 0) || (st.Gamepad.sThumbLX < -kDeadzone);
        g_gamepad.right = ((b & 0x0008) != 0) || (st.Gamepad.sThumbLX >  kDeadzone);
        g_gamepad.up    = ((b & 0x0001) != 0) || (st.Gamepad.sThumbLY >  kDeadzone);
        g_gamepad.down  = ((b & 0x0002) != 0) || (st.Gamepad.sThumbLY < -kDeadzone);

        bool jumpNow    = ((b & 0x1000) != 0); // A
        bool specialNow = ((b & 0x4000) != 0) || ((b & 0x8000) != 0) || ((b & 0x2000) != 0) || (st.Gamepad.bRightTrigger > 80); // X / Y / B / RT
        bool pauseNow   = ((b & 0x0010) != 0); // Start
        bool restartNow = ((b & 0x0020) != 0); // Back
        bool backNow    = ((b & 0x2000) != 0); // B
        bool shieldNow  = ((b & 0x0100) != 0) || (st.Gamepad.bLeftTrigger > 80); // LB / LT
        bool slowNow    = ((b & 0x0200) != 0); // RB

        if (g_gpNeedResync) {
            // Suppress spurious rising-edge presses on the first frame after regaining focus or reconnecting
            g_gamepad.jumpDown = jumpNow;
            g_gamepad.specialDown = specialNow;
            g_gpPrevPause = pauseNow;
            g_gpPrevRestart = restartNow;
            g_gpPrevBack = backNow;
            g_gpPrevShield = shieldNow;
            g_gpPrevSlow = slowNow;
            g_gpNeedResync = false;
            return;
        }

        g_gamepad.leftPressed    = g_gamepad.left  && !g_gamepadPrev.left;
        g_gamepad.rightPressed   = g_gamepad.right && !g_gamepadPrev.right;
        g_gamepad.upPressed      = g_gamepad.up    && !g_gamepadPrev.up;
        g_gamepad.downPressed    = g_gamepad.down  && !g_gamepadPrev.down;
        g_gamepad.jumpDown       = jumpNow;
        g_gamepad.jumpPressed    = jumpNow && !g_gamepadPrev.jumpDown;
        g_gamepad.specialDown    = specialNow;
        g_gamepad.specialPressed = specialNow && !g_gamepadPrev.specialDown;
        g_gamepad.pausePressed   = pauseNow   && !g_gpPrevPause;
        g_gamepad.restartPressed = restartNow && !g_gpPrevRestart;
        g_gamepad.backPressed    = backNow    && !g_gpPrevBack;
        g_gamepad.shieldPressed  = shieldNow  && !g_gpPrevShield;
        g_gamepad.slowMoPressed  = slowNow    && !g_gpPrevSlow;

        g_gpPrevPause   = pauseNow;
        g_gpPrevRestart = restartNow;
        g_gpPrevBack    = backNow;
        g_gpPrevShield  = shieldNow;
        g_gpPrevSlow    = slowNow;
    }

    // OpenGL 2D SpriteBatch (batches consecutive textured/untextured quads via vertex arrays!)
    struct BatchVertex {
        float x, y;
        float u, v;
        float r, g, b, a;
    };
    constexpr int kMaxBatchQuads = 1024;
    BatchVertex g_batchVerts[kMaxBatchQuads * 4];
    uint16_t g_batchIndices[kMaxBatchQuads * 6];
    bool g_batchIndicesReady = false;
    int g_batchQuadCount = 0;
    uint32_t g_batchTexId = 0;
    bool g_batchTextured = false;

    void EnsureBatchIndices() {
        if (g_batchIndicesReady) return;
        for (int i = 0; i < kMaxBatchQuads; ++i) {
            uint16_t base = (uint16_t)(i * 4);
            g_batchIndices[i * 6 + 0] = base + 0;
            g_batchIndices[i * 6 + 1] = base + 1;
            g_batchIndices[i * 6 + 2] = base + 2;
            g_batchIndices[i * 6 + 3] = base + 0;
            g_batchIndices[i * 6 + 4] = base + 2;
            g_batchIndices[i * 6 + 5] = base + 3;
        }
        g_batchIndicesReady = true;
    }

    void FlushBatchInternal() {
        if (g_batchQuadCount <= 0) return;
        EnsureBatchIndices();
        if (g_batchTextured) {
            if (!g_tex2dEnabled) {
                glEnable(GL_TEXTURE_2D);
                g_tex2dEnabled = true;
            }
            if (g_boundTexId != g_batchTexId) {
                glBindTexture(GL_TEXTURE_2D, g_batchTexId);
                g_boundTexId = g_batchTexId;
            }
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            glTexCoordPointer(2, GL_FLOAT, sizeof(BatchVertex), &g_batchVerts[0].u);
        } else {
            if (g_tex2dEnabled) {
                glDisable(GL_TEXTURE_2D);
                g_tex2dEnabled = false;
            }
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        }
        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_COLOR_ARRAY);
        glVertexPointer(2, GL_FLOAT, sizeof(BatchVertex), &g_batchVerts[0].x);
        glColorPointer(4, GL_FLOAT, sizeof(BatchVertex), &g_batchVerts[0].r);
        glDrawElements(GL_TRIANGLES, g_batchQuadCount * 6, GL_UNSIGNED_SHORT, g_batchIndices);
        glDisableClientState(GL_COLOR_ARRAY);
        glDisableClientState(GL_VERTEX_ARRAY);
        if (g_batchTextured) {
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        }
        g_batchQuadCount = 0;
    }

    void PushQuadToBatch(bool textured, uint32_t texId,
                         float x0, float y0, float x1, float y1,
                         float x2, float y2, float x3, float y3,
                         float u0, float v0, float u1, float v1,
                         const Color4& col) {
        if (g_batchQuadCount > 0 &&
            (g_batchTextured != textured || (textured && g_batchTexId != texId) || g_batchQuadCount >= kMaxBatchQuads)) {
            FlushBatchInternal();
        }
        g_batchTextured = textured;
        g_batchTexId = textured ? texId : 0;
        BatchVertex* v = &g_batchVerts[g_batchQuadCount * 4];
        v[0] = { x0, y0, u0, v0, col.r, col.g, col.b, col.a };
        v[1] = { x1, y1, u1, v0, col.r, col.g, col.b, col.a };
        v[2] = { x2, y2, u1, v1, col.r, col.g, col.b, col.a };
        v[3] = { x3, y3, u0, v1, col.r, col.g, col.b, col.a };
        g_batchQuadCount++;
    }

    LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        switch (msg) {
        case WM_CLOSE:
        case WM_DESTROY:
            g_running = false;
            PostQuitMessage(0);
            return 0;
        case WM_GETMINMAXINFO: {
            if (!g_fullscreen) {
                MINMAXINFO* mmi = (MINMAXINFO*)lParam;
                RECT rc = { 0, 0, 480, 320 };
                AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
                mmi->ptMinTrackSize.x = rc.right - rc.left;
                mmi->ptMinTrackSize.y = rc.bottom - rc.top;
            }
            return 0;
        }
        case WM_SIZE:
            g_winW = LOWORD(lParam);
            g_winH = HIWORD(lParam);
            if (g_winW < 1) g_winW = 1;
            if (g_winH < 1) g_winH = 1;
            UpdateViewportRect();
            return 0;
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            // Preserve Alt+F4 close & Alt+Space system menu!
            if (msg == WM_SYSKEYDOWN && (wParam == VK_F4 || wParam == VK_SPACE)) {
                return DefWindowProcA(hwnd, msg, wParam, lParam);
            }
            if (wParam < 256) {
                if ((lParam & (1 << 30)) == 0) {
                    g_keysPressed[wParam] = true;
                }
                g_keysDown[wParam] = true;
            }
            return 0;
        case WM_KEYUP:
        case WM_SYSKEYUP:
            if (wParam < 256) g_keysDown[wParam] = false;
            return 0;
        case WM_CHAR:
            if (g_typedText.size() < 64 && ((wParam >= 32 && wParam <= 126) || wParam == '\b')) {
                g_typedText.push_back((char)wParam);
            }
            return 0;
        case WM_MOUSEMOVE:
            UpdateMousePosFromLParam(lParam);
            return 0;
        case WM_NCMOUSEMOVE:
            if (!g_cursorVisible) {
                g_cursorVisible = true;
                ShowCursor(TRUE);
            }
            return DefWindowProcA(hwnd, msg, wParam, lParam);
        case WM_MOUSEWHEEL: {
            short delta = (short)HIWORD(wParam);
            g_mouseWheelDelta += (float)delta / 120.0f;
            return 0;
        }
        case WM_LBUTTONDOWN:
            UpdateMousePosFromLParam(lParam);
            SetCapture(hwnd);
            g_mouseDown[0] = true;
            g_mousePressed[0] = true;
            return 0;
        case WM_LBUTTONUP:
            if (GetCapture() == hwnd) ReleaseCapture();
            g_mouseDown[0] = false;
            return 0;
        case WM_RBUTTONDOWN:
            UpdateMousePosFromLParam(lParam);
            g_mouseDown[1] = true;
            g_mousePressed[1] = true;
            return 0;
        case WM_RBUTTONUP:   g_mouseDown[1] = false; return 0;
        case WM_MBUTTONDOWN:
            UpdateMousePosFromLParam(lParam);
            g_mouseDown[2] = true;
            g_mousePressed[2] = true;
            return 0;
        case WM_MBUTTONUP:   g_mouseDown[2] = false; return 0;
        case WM_CAPTURECHANGED:
            g_mouseDown[0] = false;
            return 0;
        case WM_DISPLAYCHANGE:
            g_displayHz = QueryDisplayHz();
            return 0;
        case WM_ENTERSIZEMOVE:
        case WM_EXITSIZEMOVE:
            std::memset(g_keysDown, 0, sizeof(g_keysDown));
            std::memset(g_keysPrev, 0, sizeof(g_keysPrev));
            std::memset(g_keysPressed, 0, sizeof(g_keysPressed));
            g_displayHz = QueryDisplayHz();
            QueryPerformanceCounter(&g_lastTime);
            return 0;
        case WM_KILLFOCUS:
            std::memset(g_keysDown, 0, sizeof(g_keysDown));
            std::memset(g_keysPrev, 0, sizeof(g_keysPrev));
            std::memset(g_keysPressed, 0, sizeof(g_keysPressed));
            std::memset(g_mouseDown, 0, sizeof(g_mouseDown));
            std::memset(g_mousePrev, 0, sizeof(g_mousePrev));
            std::memset(g_mousePressed, 0, sizeof(g_mousePressed));
            g_focusLostFlag = true;
            if (!g_cursorVisible) {
                g_cursorVisible = true;
                ShowCursor(TRUE);
            }
            return 0;
        case WM_ACTIVATEAPP:
            if (wParam == FALSE) {
                std::memset(g_keysDown, 0, sizeof(g_keysDown));
                std::memset(g_keysPrev, 0, sizeof(g_keysPrev));
                std::memset(g_keysPressed, 0, sizeof(g_keysPressed));
                std::memset(g_mouseDown, 0, sizeof(g_mouseDown));
                std::memset(g_mousePrev, 0, sizeof(g_mousePrev));
                std::memset(g_mousePressed, 0, sizeof(g_mousePressed));
                g_focusLostFlag = true;
                if (!g_cursorVisible) {
                    g_cursorVisible = true;
                    ShowCursor(TRUE);
                }
            }
            return 0;
        }
        return DefWindowProcA(hwnd, msg, wParam, lParam);
    }

    std::wstring ToWide(const std::string& s) {
        if (s.empty()) return L"";
        int an = MultiByteToWideChar(CP_ACP, 0, s.c_str(), (int)s.size(), nullptr, 0);
        std::wstring acp;
        if (an > 0) {
            acp.resize((size_t)an);
            MultiByteToWideChar(CP_ACP, 0, s.c_str(), (int)s.size(), &acp[0], an);
            if (GetFileAttributesW(acp.c_str()) != INVALID_FILE_ATTRIBUTES) {
                return acp;
            }
        }
        int un = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(), (int)s.size(), nullptr, 0);
        if (un > 0) {
            std::wstring utf8((size_t)un, L'\0');
            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(), (int)s.size(), &utf8[0], un);
            if (GetFileAttributesW(utf8.c_str()) != INVALID_FILE_ATTRIBUTES) {
                return utf8;
            }
            return !acp.empty() ? acp : utf8;
        }
        return acp;
    }
}

namespace WinPlatform {

bool Init(const char* title, int width, int height) {
    EnableDpiAwareness();
    g_winW = width;
    g_winH = height;
    g_focusLostFlag = false;
    g_cursorVisible = true;
    g_additiveBlend = false;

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
    InitXInput();
    EnsureBatchIndices();
    return true;
}

void Shutdown() {
    FlushBatchInternal();
    if (!g_cursorVisible) {
        g_cursorVisible = true;
        ShowCursor(TRUE);
    }
    if (g_xinputDll) {
        FreeLibrary(g_xinputDll);
        g_xinputDll = nullptr;
        g_xinputGetState = nullptr;
    }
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
    std::memset(g_keysPressed, 0, sizeof(g_keysPressed));
    std::memset(g_mousePressed, 0, sizeof(g_mousePressed));
    g_typedText.clear();
    g_mouseWheelDelta = 0.0f;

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

    PollXInput();
    return g_running;
}

void BeginFrame(float r, float g, float b) {
    g_batchQuadCount = 0;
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
    g_additiveBlend = false;
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_TEXTURE_2D);
}

void FlushBatch() {
    FlushBatchInternal();
}

void EndFrame() {
    FlushBatchInternal();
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
float GetBaseVirtualWidth() { return g_baseVirtW; }
float GetBaseVirtualHeight() { return g_baseVirtH; }

void SetWidescreen(bool enabled, bool resizeWindow) {
    g_widescreen = enabled;
    g_baseVirtW = enabled ? 568.0f : 480.0f;
    g_baseVirtH = 320.0f;
    g_virtW = g_baseVirtW;
    g_virtH = g_baseVirtH;
    if (resizeWindow && g_hwnd && !g_fullscreen && !IsZoomed(g_hwnd) && !IsIconic(g_hwnd)) {
        int desiredClientW = (int)(g_winH * (g_baseVirtW / g_baseVirtH) + 0.5f);
        if (desiredClientW < 480) desiredClientW = 480;
        RECT rc = { 0, 0, desiredClientW, g_winH };
        AdjustWindowRect(&rc, (DWORD)GetWindowLongA(g_hwnd, GWL_STYLE), FALSE);
        SetWindowPos(g_hwnd, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top,
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER);
    }
    UpdateViewportRect();
}

bool IsWidescreen() { return g_widescreen; }

void SetAdditiveBlending(bool additive) {
    if (g_additiveBlend == additive) return;
    FlushBatchInternal();
    g_additiveBlend = additive;
    glBlendFunc(GL_SRC_ALPHA, additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
}

void SetCursorVisible(bool visible) {
    if (g_cursorVisible == visible) return;
    g_cursorVisible = visible;
    ShowCursor(visible ? TRUE : FALSE);
}

bool PopFocusLostFlag() {
    bool f = g_focusLostFlag;
    g_focusLostFlag = false;
    return f;
}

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
    g_displayHz = QueryDisplayHz();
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
bool WasKeyPressed(int vk) { return (vk >= 0 && vk < 256) ? (g_keysPressed[vk] || (g_keysDown[vk] && !g_keysPrev[vk])) : false; }
std::string PopTypedText() {
    std::string out = std::move(g_typedText);
    g_typedText.clear();
    return out;
}
void GetMousePos(float& vx, float& vy) { vx = g_mouseX; vy = g_mouseY; }
bool IsMouseDown(int button) { return (button >= 0 && button < 3) ? g_mouseDown[button] : false; }
bool WasMousePressed(int button) { return (button >= 0 && button < 3) ? (g_mousePressed[button] || (g_mouseDown[button] && !g_mousePrev[button])) : false; }
float GetMouseWheelDelta() { return g_mouseWheelDelta; }
const GamepadState& GetGamepad() { return g_gamepad; }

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
    bool hasTransparent = false;
    for (int y = 0; y < h; ++y) {
        const uint8_t* row = src + y * bd.Stride;
        uint8_t* dst = rgba.data() + (size_t)y * w * 4;
        for (int x = 0; x < w; ++x) {
            dst[x * 4 + 0] = row[x * 4 + 2]; // R
            dst[x * 4 + 1] = row[x * 4 + 1]; // G
            dst[x * 4 + 2] = row[x * 4 + 0]; // B
            uint8_t a = row[x * 4 + 3];
            dst[x * 4 + 3] = a; // A
            if (a == 0) hasTransparent = true;
        }
    }
    bmp.UnlockBits(&bd);

    // Alpha-edge RGB bleed: original PNGs store (255,255,255,0) in transparent borders.
    // Under straight-alpha GL_LINEAR filtering, sampling across opaque/transparent edges
    // interpolates toward white and creates bright seams (e.g., Bonus 6 tiles & lava).
    // Propagate adjacent opaque RGB into a==0 pixels while keeping alpha==0 unchanged!
    if (hasTransparent && w >= 2 && h >= 2) {
        std::vector<uint8_t> copy = rgba;
        for (int y = 0; y < h; ++y) {
            int y0 = (y > 0) ? (y - 1) : 0;
            int y1 = (y + 1 < h) ? (y + 1) : (h - 1);
            for (int x = 0; x < w; ++x) {
                size_t idx = ((size_t)y * w + x) * 4;
                if (copy[idx + 3] != 0) continue;
                int x0 = (x > 0) ? (x - 1) : 0;
                int x1 = (x + 1 < w) ? (x + 1) : (w - 1);
                int rSum = 0, gSum = 0, bSum = 0, cnt = 0;
                for (int ny = y0; ny <= y1; ++ny) {
                    const uint8_t* nrow = copy.data() + (size_t)ny * w * 4;
                    for (int nx = x0; nx <= x1; ++nx) {
                        uint8_t na = nrow[nx * 4 + 3];
                        if (na > 16) {
                            rSum += nrow[nx * 4 + 0];
                            gSum += nrow[nx * 4 + 1];
                            bSum += nrow[nx * 4 + 2];
                            ++cnt;
                        }
                    }
                }
                if (cnt > 0) {
                    rgba[idx + 0] = (uint8_t)(rSum / cnt);
                    rgba[idx + 1] = (uint8_t)(gSum / cnt);
                    rgba[idx + 2] = (uint8_t)(bSum / cnt);
                }
            }
        }
    }

    FlushBatchInternal();
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    g_boundTexId = id;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    constexpr GLenum kClampToEdge = 0x812F; // GL_CLAMP_TO_EDGE (eliminates legacy GL_CLAMP border seams)
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, kClampToEdge);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, kClampToEdge);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());

    tex.id = id;
    tex.width = w;
    tex.height = h;
    return tex;
}

void FreeTexture(Texture& tex) {
    if (tex.id) {
        FlushBatchInternal();
        if (g_boundTexId == tex.id) g_boundTexId = 0;
        GLuint id = tex.id;
        glDeleteTextures(1, &id);
        tex.id = 0;
    }
    tex.width = tex.height = 0;
}

void DrawQuad(float x, float y, float w, float h, const Color4& col) {
    PushQuadToBatch(false, 0,
                    x, y, x + w, y, x + w, y + h, x, y + h,
                    0.0f, 0.0f, 0.0f, 0.0f, col);
}

void DrawRotatedQuad(float cx, float cy, float w, float h, float angleDeg, const Color4& col) {
    float hw = w * 0.5f;
    float hh = h * 0.5f;
    float rad = angleDeg * 0.0174532925f;
    float c = std::cos(rad);
    float s = std::sin(rad);
    float x0 = cx + (-hw * c - -hh * s), y0 = cy + (-hw * s + -hh * c);
    float x1 = cx + ( hw * c - -hh * s), y1 = cy + ( hw * s + -hh * c);
    float x2 = cx + ( hw * c -  hh * s), y2 = cy + ( hw * s +  hh * c);
    float x3 = cx + (-hw * c -  hh * s), y3 = cy + (-hw * s +  hh * c);
    PushQuadToBatch(false, 0, x0, y0, x1, y1, x2, y2, x3, y3, 0.0f, 0.0f, 0.0f, 0.0f, col);
}

void DrawTexturedQuad(uint32_t texId, float x, float y, float w, float h,
                      float u0, float v0, float u1, float v1,
                      const Color4& col, float angleDeg) {
    if (!texId) return;
    if (std::fabs(angleDeg) > 0.001f) {
        float hw = w * 0.5f;
        float hh = h * 0.5f;
        float cx = x + hw;
        float cy = y + hh;
        float rad = angleDeg * 0.0174532925f;
        float c = std::cos(rad);
        float s = std::sin(rad);
        float x0 = cx + (-hw * c - -hh * s), y0 = cy + (-hw * s + -hh * c);
        float x1 = cx + ( hw * c - -hh * s), y1 = cy + ( hw * s + -hh * c);
        float x2 = cx + ( hw * c -  hh * s), y2 = cy + ( hw * s +  hh * c);
        float x3 = cx + (-hw * c -  hh * s), y3 = cy + (-hw * s +  hh * c);
        PushQuadToBatch(true, texId, x0, y0, x1, y1, x2, y2, x3, y3, u0, v0, u1, v1, col);
    } else {
        PushQuadToBatch(true, texId,
                        x, y, x + w, y, x + w, y + h, x, y + h,
                        u0, v0, u1, v1, col);
    }
}

void SetScissor(bool enable, int x, int y, int w, int h) {
    FlushBatchInternal();
    if (enable) {
        glEnable(GL_SCISSOR_TEST);
        glScissor(x, g_winH - (y + h), w, h);
    } else {
        glDisable(GL_SCISSOR_TEST);
    }
}

void SetOrthoProjection(float vw, float vh) {
    FlushBatchInternal();
    g_virtW = vw;
    g_virtH = vh;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0.0, (double)vw, (double)vh, 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    g_boundTexId = 0;
    g_tex2dEnabled = false;
    g_additiveBlend = false;
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_TEXTURE_2D);
}

bool SaveFramebufferBMP(const std::string& path) {
    FlushBatchInternal();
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

static void ResetInputsAroundModalDialog() {
    std::memset(g_keysDown, 0, sizeof(g_keysDown));
    std::memset(g_keysPrev, 0, sizeof(g_keysPrev));
    std::memset(g_keysPressed, 0, sizeof(g_keysPressed));
    g_typedText.clear();
    std::memset(g_mouseDown, 0, sizeof(g_mouseDown));
    std::memset(g_mousePrev, 0, sizeof(g_mousePrev));
    std::memset(g_mousePressed, 0, sizeof(g_mousePressed));
    g_mouseWheelDelta = 0.0f;
    g_gpNeedResync = true;
    SetCursorVisible(true);
}

bool OpenFileDialog(const char* title, const char* filter, std::string& outPath) {
    ResetInputsAroundModalDialog();
    char fileBuf[MAX_PATH * 2]{};
    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = filter ? filter : "Mini Dash Level (*.mdlvl;*.txt)\0*.mdlvl;*.txt\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = sizeof(fileBuf);
    ofn.lpstrTitle = title ? title : "Open Level";
    ofn.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;
    BOOL ok = GetOpenFileNameA(&ofn);
    ResetInputsAroundModalDialog();
    QueryPerformanceCounter(&g_lastTime);
    if (!ok) return false;
    outPath = fileBuf;
    return true;
}

bool SaveFileDialog(const char* title, const char* filter, const char* defaultExt,
                    const char* defaultName, std::string& outPath) {
    ResetInputsAroundModalDialog();
    char fileBuf[MAX_PATH * 2]{};
    if (defaultName && defaultName[0]) {
        std::snprintf(fileBuf, sizeof(fileBuf), "%s", defaultName);
    }
    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = filter ? filter : "Mini Dash Level (*.mdlvl)\0*.mdlvl\0Level Binary (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = sizeof(fileBuf);
    ofn.lpstrDefExt = defaultExt ? defaultExt : "mdlvl";
    ofn.lpstrTitle = title ? title : "Save Level";
    ofn.Flags = OFN_NOCHANGEDIR | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    BOOL ok = GetSaveFileNameA(&ofn);
    ResetInputsAroundModalDialog();
    QueryPerformanceCounter(&g_lastTime);
    if (!ok) return false;
    outPath = fileBuf;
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

std::string GetExeDir() {
    char exePath[MAX_PATH * 2]{};
    DWORD len = GetModuleFileNameA(nullptr, exePath, MAX_PATH * 2);
    if (len == 0 || len >= MAX_PATH * 2) return ".";
    std::string dir(exePath);
    for (char& ch : dir) {
        if (ch == '\\') ch = '/';
    }
    size_t pos = dir.find_last_of('/');
    if (pos == std::string::npos) return ".";
    dir.resize(pos);
    while (dir.size() > 1 && dir.back() == '/') {
        if (dir.size() == 3 && dir[1] == ':') break;
        dir.pop_back();
    }
    return dir;
}

std::string GetUserDataDir() {
    return GetExeDir() + "/userdata";
}

std::string GetSavesDir() {
    return GetUserDataDir() + "/saves";
}

std::string GetDefaultSavePath() {
    return GetSavesDir() + "/minidash_save.cfg";
}

std::string GetGhostsDir() {
    return GetUserDataDir() + "/ghosts";
}

std::string GetCustomLevelsDir() {
    return GetUserDataDir() + "/levels";
}

bool EnsureDirectoryTree(const std::string& dirPath) {
    if (dirPath.empty()) return false;
    std::string norm = dirPath;
    for (char& ch : norm) {
        if (ch == '/') ch = '\\';
    }
    while (norm.size() > 1 && norm.back() == '\\') {
        if (norm.size() == 3 && norm[1] == ':') break;
        norm.pop_back();
    }
    if (norm.empty()) return false;
    DWORD attr = GetFileAttributesA(norm.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES) {
        return (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
    }

    size_t start = 0;
    if (norm.size() >= 3 && norm[1] == ':' && norm[2] == '\\') {
        start = 3;
    } else if (norm.size() >= 2 && norm[0] == '\\' && norm[1] == '\\') {
        start = 2;
    }
    for (size_t i = start; i <= norm.size(); ++i) {
        if (i == norm.size() || norm[i] == '\\') {
            if (i <= start) continue;
            std::string sub = norm.substr(0, i);
            DWORD sa = GetFileAttributesA(sub.c_str());
            if (sa == INVALID_FILE_ATTRIBUTES) {
                if (!CreateDirectoryA(sub.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
                    return false;
                }
            } else if ((sa & FILE_ATTRIBUTE_DIRECTORY) == 0) {
                return false;
            }
        }
    }
    attr = GetFileAttributesA(norm.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static bool CopyFilesByPatternNonDestructive(const std::string& srcDir, const std::string& pattern, const std::string& dstDir) {
    bool any = false;
    std::string search = srcDir + "\\" + pattern;
    WIN32_FIND_DATAA fd{};
    HANDLE h = FindFirstFileA(search.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::string srcFile = srcDir + "\\" + fd.cFileName;
        std::string dstFile = dstDir + "\\" + fd.cFileName;
        if (CopyFileA(srcFile.c_str(), dstFile.c_str(), TRUE)) {
            any = true;
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return any;
}

bool MigrateLegacyUserDataFrom(const std::string& legacyRoot, const std::string& targetUserDataDir) {
    if (legacyRoot.empty() || targetUserDataDir.empty()) return false;
    std::string savesDir = targetUserDataDir + "/saves";
    std::string ghostsDir = targetUserDataDir + "/ghosts";
    std::string levelsDir = targetUserDataDir + "/levels";
    EnsureDirectoryTree(savesDir);
    EnsureDirectoryTree(ghostsDir);
    EnsureDirectoryTree(levelsDir);

    bool any = false;
    std::string oldSave = legacyRoot + "/minidash_save.cfg";
    std::string newSave = savesDir + "/minidash_save.cfg";
    if (GetFileAttributesA(oldSave.c_str()) != INVALID_FILE_ATTRIBUTES) {
        if (CopyFileA(oldSave.c_str(), newSave.c_str(), TRUE)) {
            any = true;
        }
    }
    if (CopyFilesByPatternNonDestructive(legacyRoot + "/minidash_ghosts", "*.gho", ghostsDir)) {
        any = true;
    }
    if (CopyFilesByPatternNonDestructive(legacyRoot + "/custom_levels", "*.mdlvl", levelsDir)) {
        any = true;
    }
    if (CopyFilesByPatternNonDestructive(legacyRoot + "/custom_levels", "*.txt", levelsDir)) {
        any = true;
    }
    return any;
}

void InitUserDataStorage() {
    std::string ud = GetUserDataDir();
    EnsureDirectoryTree(GetSavesDir());
    EnsureDirectoryTree(GetGhostsDir());
    EnsureDirectoryTree(GetCustomLevelsDir());

    std::string exeDir = GetExeDir();
    MigrateLegacyUserDataFrom(exeDir, ud);

    char cwdBuf[MAX_PATH * 2]{};
    DWORD cwdLen = GetCurrentDirectoryA(MAX_PATH * 2, cwdBuf);
    if (cwdLen > 0 && cwdLen < MAX_PATH * 2) {
        std::string cwd(cwdBuf);
        for (char& ch : cwd) {
            if (ch == '\\') ch = '/';
        }
        while (cwd.size() > 1 && cwd.back() == '/') {
            if (cwd.size() == 3 && cwd[1] == ':') break;
            cwd.pop_back();
        }
        if (_stricmp(cwd.c_str(), exeDir.c_str()) != 0) {
            MigrateLegacyUserDataFrom(cwd, ud);
        }
    }
}

} // namespace WinPlatform
