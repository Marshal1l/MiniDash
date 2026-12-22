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
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif
#include <cstring>
#include <cstdio>
#include <vector>
#include <algorithm>
#include <cmath>
#include <memory>
#include <unordered_map>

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
    HMONITOR g_lastMonitor = nullptr;
    bool g_inSizeMove = false;
    bool g_windowFocused = true;
    uint64_t g_frameIndex = 0;
    bool g_frameCapEnabled = true;
    bool g_fontBakeBudgetEnabled = true;
    bool g_vsyncEnabled = true;
    bool g_hasWglSwapInterval = false;
    bool g_timerPeriodSet = false;

    struct CachedPrivateFont {
        std::vector<uint8_t> bytes;
        std::unique_ptr<Gdiplus::PrivateFontCollection> collection;
    };
    std::unordered_map<std::string, CachedPrivateFont> g_privFontCache;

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

    void RefreshDisplayHz(bool force) {
        HMONITOR hMon = g_hwnd ? MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTONEAREST) : nullptr;
        if (force || (hMon && hMon != g_lastMonitor)) {
            g_lastMonitor = hMon;
            g_displayHz = QueryDisplayHz();
        }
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

    void PushGradientQuadToBatch(float x, float y, float w, float h,
                                 const Color4& c0, const Color4& c1,
                                 const Color4& c2, const Color4& c3) {
        if (g_batchQuadCount > 0 && (g_batchTextured || g_batchQuadCount >= kMaxBatchQuads)) {
            FlushBatchInternal();
        }
        g_batchTextured = false;
        g_batchTexId = 0;
        BatchVertex* v = &g_batchVerts[g_batchQuadCount * 4];
        v[0] = { x,     y,     0.0f, 0.0f, c0.r, c0.g, c0.b, c0.a };
        v[1] = { x + w, y,     0.0f, 0.0f, c1.r, c1.g, c1.b, c1.a };
        v[2] = { x + w, y + h, 0.0f, 0.0f, c2.r, c2.g, c2.b, c2.a };
        v[3] = { x,     y + h, 0.0f, 0.0f, c3.r, c3.g, c3.b, c3.a };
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
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            ValidateRect(hwnd, nullptr);
            return 0;
        case WM_SIZE:
            g_winW = LOWORD(lParam);
            g_winH = HIWORD(lParam);
            if (g_winW < 1) g_winW = 1;
            if (g_winH < 1) g_winH = 1;
            UpdateViewportRect();
            if (!g_inSizeMove && (wParam == SIZE_MAXIMIZED || wParam == SIZE_RESTORED) && g_hwnd) {
                RefreshDisplayHz(false);
            }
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
            g_mouseDown[0] = false;
            if (!g_mouseDown[0] && !g_mouseDown[1] && !g_mouseDown[2] && GetCapture() == hwnd) {
                ReleaseCapture();
            }
            return 0;
        case WM_RBUTTONDOWN:
            UpdateMousePosFromLParam(lParam);
            SetCapture(hwnd);
            g_mouseDown[1] = true;
            g_mousePressed[1] = true;
            return 0;
        case WM_RBUTTONUP:
            g_mouseDown[1] = false;
            if (!g_mouseDown[0] && !g_mouseDown[1] && !g_mouseDown[2] && GetCapture() == hwnd) {
                ReleaseCapture();
            }
            return 0;
        case WM_MBUTTONDOWN:
            UpdateMousePosFromLParam(lParam);
            SetCapture(hwnd);
            g_mouseDown[2] = true;
            g_mousePressed[2] = true;
            return 0;
        case WM_MBUTTONUP:
            g_mouseDown[2] = false;
            if (!g_mouseDown[0] && !g_mouseDown[1] && !g_mouseDown[2] && GetCapture() == hwnd) {
                ReleaseCapture();
            }
            return 0;
        case WM_CAPTURECHANGED:
            g_mouseDown[0] = false;
            g_mouseDown[1] = false;
            g_mouseDown[2] = false;
            return 0;
        case WM_DISPLAYCHANGE:
            RefreshDisplayHz(true);
            return 0;
        case WM_ENTERSIZEMOVE:
            g_inSizeMove = true;
            std::memset(g_keysDown, 0, sizeof(g_keysDown));
            std::memset(g_keysPrev, 0, sizeof(g_keysPrev));
            std::memset(g_keysPressed, 0, sizeof(g_keysPressed));
            QueryPerformanceCounter(&g_lastTime);
            return 0;
        case WM_EXITSIZEMOVE:
            g_inSizeMove = false;
            std::memset(g_keysDown, 0, sizeof(g_keysDown));
            std::memset(g_keysPrev, 0, sizeof(g_keysPrev));
            std::memset(g_keysPressed, 0, sizeof(g_keysPressed));
            RefreshDisplayHz(true);
            QueryPerformanceCounter(&g_lastTime);
            return 0;
        case WM_SETFOCUS:
            g_windowFocused = true;
            return 0;
        case WM_KILLFOCUS:
            g_windowFocused = false;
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
            g_windowFocused = (wParam != FALSE);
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

    struct CjkScratchState {
        std::unique_ptr<Gdiplus::Font> font;
        std::unique_ptr<Gdiplus::Bitmap> scratch;
        std::unique_ptr<Gdiplus::Graphics> gfx;
        std::unique_ptr<Gdiplus::StringFormat> sf;
        std::unique_ptr<Gdiplus::SolidBrush> brush;
        std::string familyKey;
        int targetPxH = 0;
        int effectMode = -1;
        bool pixelCrisp = false;
        int outlineR = 0;
        int shDx = 0, shDy = 0;
        float shMul = 0.0f;
        float outlineMaxA = 0.0f;
        int pad = 0;
        int scratchW = 0;
        int finalGlyphH = 0;
        float drawY = 0.0f;
        std::vector<std::pair<int, int>> disk;
        void Reset() {
            gfx.reset();
            scratch.reset();
            font.reset();
            sf.reset();
            brush.reset();
            familyKey.clear();
            targetPxH = 0;
            effectMode = -1;
            disk.clear();
        }
    };
    CjkScratchState g_cjkScratch;
    std::unordered_map<std::string, bool> g_cjkSupportCache;
    std::string g_resolvedCjkFamily;
    bool g_cjkFamilyResolved = false;

    std::string ResolveWindowsCjkFamily() {
        if (g_cjkFamilyResolved) return g_resolvedCjkFamily;
        g_cjkFamilyResolved = true;
        const wchar_t* cands[4] = {
            L"Microsoft YaHei UI",
            L"Microsoft YaHei",
            L"SimHei",
            L"SimSun"
        };
        const char* names[4] = {
            "Microsoft YaHei UI",
            "Microsoft YaHei",
            "SimHei",
            "SimSun"
        };
        for (int i = 0; i < 4; ++i) {
            Gdiplus::FontFamily fam(cands[i]);
            if (fam.IsAvailable()) {
                g_resolvedCjkFamily = names[i];
                return g_resolvedCjkFamily;
            }
        }
        g_resolvedCjkFamily = "Arial";
        return g_resolvedCjkFamily;
    }

    bool CheckFontSupportsCjk(const std::string& ttfPath, const std::string& systemFamily, Gdiplus::FontFamily* fam) {
        if (!fam || !fam->IsAvailable()) return false;
        if (!ttfPath.empty()) {
            const char* latinOnly[5] = {
                "Nunito-Bold.ttf", "Outfit-Bold.ttf", "Fredoka-SemiBold.ttf",
                "JetBrainsMono-Bold.ttf", "Silkscreen-Regular.ttf"
            };
            for (const char* lo : latinOnly) {
                if (ttfPath.find(lo) != std::string::npos) return false;
            }
        } else {
            if (systemFamily == "Bahnschrift") return false;
            if (systemFamily == "Microsoft YaHei UI" || systemFamily == "Microsoft YaHei" ||
                systemFamily == "SimHei" || systemFamily == "SimSun") return true;
        }
        std::string key = ttfPath.empty() ? ("sys:" + systemFamily) : ("file:" + ttfPath);
        auto it = g_cjkSupportCache.find(key);
        if (it != g_cjkSupportCache.end()) return it->second;

        int testStyle = Gdiplus::FontStyleRegular;
        if (fam->IsStyleAvailable(Gdiplus::FontStyleRegular)) testStyle = Gdiplus::FontStyleRegular;
        else if (fam->IsStyleAvailable(Gdiplus::FontStyleBold)) testStyle = Gdiplus::FontStyleBold;
        Gdiplus::Font testFont(fam, 16.0f, testStyle, Gdiplus::UnitPixel);
        if (testFont.GetLastStatus() != Gdiplus::Ok) {
            g_cjkSupportCache[key] = false;
            return false;
        }
        Gdiplus::Bitmap bm1(24, 24, PixelFormat32bppARGB);
        Gdiplus::Bitmap bm2(24, 24, PixelFormat32bppARGB);
        Gdiplus::Graphics g1(&bm1), g2(&bm2);
        Gdiplus::SolidBrush wb(Gdiplus::Color(255, 255, 255, 255));
        Gdiplus::StringFormat sf(Gdiplus::StringFormat::GenericTypographic());
        wchar_t chA[2] = { L'\u4E2D', 0 };
        wchar_t chB[2] = { L'\u0378', 0 };
        g1.Clear(Gdiplus::Color(255, 0, 0, 0));
        g2.Clear(Gdiplus::Color(255, 0, 0, 0));
        g1.DrawString(chA, 1, &testFont, Gdiplus::PointF(2.0f, 2.0f), &sf, &wb);
        g2.DrawString(chB, 1, &testFont, Gdiplus::PointF(2.0f, 2.0f), &sf, &wb);
        Gdiplus::Rect rc(0, 0, 24, 24);
        Gdiplus::BitmapData d1{}, d2{};
        bool diff = false;
        if (bm1.LockBits(&rc, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &d1) == Gdiplus::Ok &&
            bm2.LockBits(&rc, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &d2) == Gdiplus::Ok) {
            int nonZero1 = 0;
            for (int y = 0; y < 24; ++y) {
                const uint8_t* r1 = (const uint8_t*)d1.Scan0 + y * d1.Stride;
                const uint8_t* r2 = (const uint8_t*)d2.Scan0 + y * d2.Stride;
                for (int x = 0; x < 24; ++x) {
                    if (r1[x * 4 + 2] > 16) nonZero1++;
                    if (std::abs((int)r1[x * 4 + 2] - (int)r2[x * 4 + 2]) > 8) diff = true;
                }
            }
            if (nonZero1 == 0) diff = false;
            bm1.UnlockBits(&d1);
            bm2.UnlockBits(&d2);
        }
        g_cjkSupportCache[key] = diff;
        return diff;
    }

    Gdiplus::FontFamily* CreatePrivateOrSystemFamily(const std::string& ttfPath, const std::string& systemFamily,
                                                     Gdiplus::FontFamily& privOut, bool& isPrivOut) {
        isPrivOut = false;
        if (!ttfPath.empty()) {
            auto cit = g_privFontCache.find(ttfPath);
            if (cit == g_privFontCache.end()) {
                std::wstring wPath = ToWide(ttfPath);
                FILE* ff = _wfopen(wPath.c_str(), L"rb");
                if (!ff) return nullptr;
                std::fseek(ff, 0, SEEK_END);
                long fsz = std::ftell(ff);
                std::fseek(ff, 0, SEEK_SET);
                if (fsz <= 0 || fsz > 64 * 1024 * 1024) {
                    std::fclose(ff);
                    return nullptr;
                }
                CachedPrivateFont entry;
                entry.bytes.resize((size_t)fsz);
                size_t got = std::fread(entry.bytes.data(), 1, (size_t)fsz, ff);
                std::fclose(ff);
                if (got != (size_t)fsz) return nullptr;
                entry.collection = std::make_unique<Gdiplus::PrivateFontCollection>();
                if (entry.collection->AddMemoryFont(entry.bytes.data(), (INT)entry.bytes.size()) != Gdiplus::Ok) {
                    return nullptr;
                }
                if (entry.collection->GetFamilyCount() <= 0) return nullptr;
                if (g_privFontCache.size() >= 32) {
                    g_privFontCache.clear();
                }
                auto res = g_privFontCache.emplace(ttfPath, std::move(entry));
                cit = res.first;
            }
            int found = 0;
            if (cit->second.collection->GetFamilies(1, &privOut, &found) != Gdiplus::Ok || found <= 0 || !privOut.IsAvailable()) {
                return nullptr;
            }
            isPrivOut = true;
            return &privOut;
        }
        std::wstring wFam = ToWide(systemFamily.empty() ? "Segoe UI" : systemFamily);
        Gdiplus::FontFamily cand(wFam.c_str());
        if (cand.IsAvailable()) return cand.Clone();
        Gdiplus::FontFamily fb1(L"Segoe UI");
        if (fb1.IsAvailable()) return fb1.Clone();
        Gdiplus::FontFamily fb2(L"Arial");
        if (fb2.IsAvailable()) return fb2.Clone();
        return nullptr;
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
    g_inSizeMove = false;
    g_windowFocused = true;
    g_lastMonitor = nullptr;
    g_frameIndex = 0;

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
    RefreshDisplayHz(true);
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
    g_cjkScratch.Reset();
    g_privFontCache.clear();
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
    g_frameIndex++;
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
    if (!g_frameCapEnabled) return;

    double targetSec = 0.0;
    if (!g_windowFocused) {
        targetSec = 1.0 / 30.0;
    } else if (g_vsyncEnabled && !g_hasWglSwapInterval && g_displayHz > 0) {
        targetSec = 1.0 / (double)g_displayHz;
    } else if (g_vsyncEnabled && g_hasWglSwapInterval && g_displayHz > 0) {
        targetSec = 1.0 / (double)(g_displayHz + 4);
    } else if (!g_vsyncEnabled) {
        int capHz = std::max(300, g_displayHz);
        targetSec = 1.0 / (double)capHz;
    }
    if (targetSec <= 0.0) return;

    if (!g_windowFocused) {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        double elapsed = double(now.QuadPart - g_frameStart.QuadPart) / double(g_freq.QuadPart);
        double rem = targetSec - elapsed;
        if (rem > 0.001) {
            DWORD ms = (DWORD)(rem * 1000.0);
            if (ms >= 1) Sleep(ms);
        }
        return;
    }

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

int GetWindowWidth() { return g_winW; }
int GetWindowHeight() { return g_winH; }
void SetVirtualResolution(float vw, float vh) { g_virtW = vw; g_virtH = vh; }
float GetVirtualWidth() { return g_virtW; }
float GetVirtualHeight() { return g_virtH; }
float GetBaseVirtualWidth() { return g_baseVirtW; }
float GetBaseVirtualHeight() { return g_baseVirtH; }
float GetViewportScaleX() { return (g_virtW > 0.0f) ? ((float)g_vpW / g_virtW) : 1.0f; }
float GetViewportScaleY() { return (g_virtH > 0.0f) ? ((float)g_vpH / g_virtH) : 1.0f; }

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

bool IsMinimized() { return g_hwnd && IsIconic(g_hwnd); }
bool IsWindowFocused() { return g_windowFocused; }
bool IsInSizeMove() { return g_inSizeMove; }
uint64_t GetFrameIndex() { return g_frameIndex; }
void SetFrameCapEnabled(bool enabled) { g_frameCapEnabled = enabled; }
void SetFontBakeBudgetEnabled(bool enabled) { g_fontBakeBudgetEnabled = enabled; }
bool IsFontBakeBudgetEnabled() { return g_fontBakeBudgetEnabled; }

void SetFullscreen(bool fullscreen) {
    if (!g_hwnd || g_fullscreen == fullscreen) return;
    DWORD style = (DWORD)GetWindowLongA(g_hwnd, GWL_STYLE);
    if (fullscreen) {
        MONITORINFO mi{ sizeof(MONITORINFO) };
        if (GetWindowPlacement(g_hwnd, &g_savedPlacement) &&
            GetMonitorInfoA(MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTONEAREST), &mi)) {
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
    RefreshDisplayHz(true);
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

Texture CreateTextureFromRGBA(const uint8_t* rgba, int w, int h, bool nearestFilter) {
    Texture tex{};
    if (!rgba || w <= 0 || h <= 0) return tex;
    FlushBatchInternal();
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    g_boundTexId = id;
    GLint filt = nearestFilter ? GL_NEAREST : GL_LINEAR;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filt);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filt);
    constexpr GLenum kClampToEdge = 0x812F;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, kClampToEdge);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, kClampToEdge);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    tex.id = id;
    tex.width = w;
    tex.height = h;
    return tex;
}

void UpdateTextureSubRect(const Texture& tex, int x, int y, int w, int h, const uint8_t* rgba) {
    if (!tex.id || !rgba || w <= 0 || h <= 0) return;
    if (x < 0 || y < 0 || x + w > tex.width || y + h > tex.height) return;
    FlushBatchInternal();
    glBindTexture(GL_TEXTURE_2D, tex.id);
    g_boundTexId = tex.id;
    glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
}

bool RasterizeTrueTypeAtlas(const std::string& ttfPath, const std::string& systemFamily,
                            int targetPxH, int effectMode, bool pixelCrisp,
                            std::vector<uint8_t>& outRgba, int& outW, int& outH,
                            std::vector<FontBakedGlyph>& outGlyphs) {
    outRgba.clear();
    outGlyphs.clear();
    outW = 0;
    outH = 0;
    if (!g_gdiplusToken) return false;

    targetPxH = std::max(9, std::min(128, targetPxH));
    effectMode = std::max(0, std::min(3, effectMode));

    Gdiplus::FontFamily* pFamily = nullptr;
    Gdiplus::FontFamily privFamily;

    if (!ttfPath.empty()) {
        auto cit = g_privFontCache.find(ttfPath);
        if (cit == g_privFontCache.end()) {
            std::wstring wPath = ToWide(ttfPath);
            FILE* ff = _wfopen(wPath.c_str(), L"rb");
            if (!ff) return false;
            std::fseek(ff, 0, SEEK_END);
            long fsz = std::ftell(ff);
            std::fseek(ff, 0, SEEK_SET);
            if (fsz <= 0 || fsz > 64 * 1024 * 1024) {
                std::fclose(ff);
                return false;
            }
            CachedPrivateFont entry;
            entry.bytes.resize((size_t)fsz);
            size_t got = std::fread(entry.bytes.data(), 1, (size_t)fsz, ff);
            std::fclose(ff);
            if (got != (size_t)fsz) return false;
            entry.collection = std::make_unique<Gdiplus::PrivateFontCollection>();
            if (entry.collection->AddMemoryFont(entry.bytes.data(), (INT)entry.bytes.size()) != Gdiplus::Ok) {
                return false;
            }
            if (entry.collection->GetFamilyCount() <= 0) return false;
            if (g_privFontCache.size() >= 32) {
                g_privFontCache.clear();
            }
            auto res = g_privFontCache.emplace(ttfPath, std::move(entry));
            cit = res.first;
        }
        int found = 0;
        if (cit->second.collection->GetFamilies(1, &privFamily, &found) != Gdiplus::Ok || found <= 0 || !privFamily.IsAvailable()) {
            return false;
        }
        pFamily = &privFamily;
    } else {
        std::wstring wFam = ToWide(systemFamily.empty() ? "Segoe UI" : systemFamily);
        Gdiplus::FontFamily cand(wFam.c_str());
        if (cand.IsAvailable()) {
            // Copy via clone into heap or construct directly below
            pFamily = cand.Clone();
        } else {
            Gdiplus::FontFamily fb1(L"Segoe UI");
            if (fb1.IsAvailable()) pFamily = fb1.Clone();
            else {
                Gdiplus::FontFamily fb2(L"Arial");
                if (fb2.IsAvailable()) pFamily = fb2.Clone();
            }
        }
    }
    if (!pFamily || !pFamily->IsAvailable()) {
        if (pFamily && pFamily != &privFamily) delete pFamily;
        return false;
    }

    int chosenStyle = Gdiplus::FontStyleRegular;
    if (!ttfPath.empty()) {
        if (pFamily->IsStyleAvailable(Gdiplus::FontStyleRegular)) chosenStyle = Gdiplus::FontStyleRegular;
        else if (pFamily->IsStyleAvailable(Gdiplus::FontStyleBold)) chosenStyle = Gdiplus::FontStyleBold;
    } else {
        if (pFamily->IsStyleAvailable(Gdiplus::FontStyleBold)) chosenStyle = Gdiplus::FontStyleBold;
        else if (pFamily->IsStyleAvailable(Gdiplus::FontStyleRegular)) chosenStyle = Gdiplus::FontStyleRegular;
    }

    const float emPx = std::max(6.0f, (float)targetPxH * (pixelCrisp ? 0.64f : 0.80f));
    Gdiplus::Font font(pFamily, emPx, chosenStyle, Gdiplus::UnitPixel);
    if (pFamily != &privFamily) delete pFamily;
    if (font.GetLastStatus() != Gdiplus::Ok) return false;

    int outlineR = 0;
    int shDx = 0, shDy = 0;
    float shMul = 0.0f;
    float outlineMaxA = 0.0f;
    if (effectMode == 1) { // SHADOW
        shDx = std::max(1, targetPxH / 18);
        shDy = std::max(1, targetPxH / 14);
        shMul = 0.78f;
    } else if (effectMode == 2) { // THIN
        outlineR = std::max(1, targetPxH / 15);
        outlineMaxA = 235.0f;
    } else if (effectMode == 3) { // BOLD
        outlineR = std::max(2, targetPxH / 10);
        outlineMaxA = 245.0f;
        shDx = std::max(1, targetPxH / 18);
        shDy = std::max(1, targetPxH / 14);
        shMul = 0.62f;
    }
    const int pad = std::max(outlineR, std::max(shDx, shDy)) + 1;
    const float lineH = font.GetHeight((float)96.0f);
    const int scratchW = std::max(24, targetPxH * 2 + pad * 2);
    const int scratchH = std::max(targetPxH + 4, (int)std::ceil(lineH) + pad * 2 + 2);
    const int finalGlyphH = std::max(targetPxH, scratchH);
    const float drawY = std::max((float)pad, std::floor(((float)finalGlyphH - lineH) * 0.5f));

    // Precompute circular disk offsets for outline dilation
    struct Off { int dx, dy; };
    std::vector<Off> disk;
    if (outlineR > 0) {
        for (int dy = -outlineR; dy <= outlineR; ++dy) {
            for (int dx = -outlineR; dx <= outlineR; ++dx) {
                if (dx * dx + dy * dy <= outlineR * outlineR) disk.push_back({ dx, dy });
            }
        }
        std::sort(disk.begin(), disk.end(), [](const Off& a, const Off& b) {
            return (a.dx * a.dx + a.dy * a.dy) < (b.dx * b.dx + b.dy * b.dy);
        });
    }

    Gdiplus::StringFormat sf(Gdiplus::StringFormat::GenericTypographic());
    sf.SetFormatFlags(sf.GetFormatFlags() | Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
    Gdiplus::SolidBrush whiteBrush(Gdiplus::Color(255, 255, 255, 255));

    Gdiplus::Bitmap scratch(scratchW, finalGlyphH, PixelFormat32bppARGB);
    Gdiplus::Graphics g(&scratch);
    g.SetTextRenderingHint(pixelCrisp ? Gdiplus::TextRenderingHintSingleBitPerPixelGridFit
                                      : Gdiplus::TextRenderingHintAntiAliasGridFit);
    g.SetSmoothingMode(Gdiplus::SmoothingModeNone);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);

    struct RawGlyph {
        char ch = 0;
        bool isSpace = false;
        int w = 0;
        int h = 0;
        int pre = 0;
        int post = 0;
        int advPx = 0;
        std::vector<uint8_t> rgba;
    };
    std::vector<RawGlyph> raws;
    raws.reserve(95);

    int maxDigitAdv = 0;
    for (int code = 32; code <= 126; ++code) {
        RawGlyph rg;
        rg.ch = (char)code;
        rg.h = finalGlyphH;
        wchar_t wch[2] = { (wchar_t)code, 0 };

        Gdiplus::RectF box;
        g.MeasureString(wch, 1, &font, Gdiplus::PointF(0.0f, 0.0f), &sf, &box);
        rg.advPx = std::max(1, (int)std::round(box.Width));

        if (code == 32) {
            rg.isSpace = true;
            rg.advPx = std::max(2, (int)std::round(box.Width));
            rg.post = rg.advPx;
            raws.push_back(std::move(rg));
            continue;
        }

        g.Clear(Gdiplus::Color(255, 0, 0, 0));
        g.DrawString(wch, 1, &font, Gdiplus::PointF((float)pad, drawY), &sf, &whiteBrush);

        Gdiplus::Rect rect(0, 0, scratchW, finalGlyphH);
        Gdiplus::BitmapData bd{};
        if (scratch.LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bd) != Gdiplus::Ok) {
            continue;
        }

        int minX = scratchW, maxX = -1;
        int minY = finalGlyphH, maxY = -1;
        std::vector<uint8_t> mask((size_t)scratchW * (size_t)finalGlyphH, 0);
        std::vector<uint8_t> rowMax((size_t)finalGlyphH, 0);
        const uint8_t* src = (const uint8_t*)bd.Scan0;
        for (int y = 0; y < finalGlyphH; ++y) {
            const uint8_t* row = src + y * bd.Stride;
            uint8_t rMax = 0;
            for (int x = 0; x < scratchW; ++x) {
                uint8_t cov = row[x * 4 + 2]; // R channel on pure-white-over-black
                mask[(size_t)y * scratchW + x] = cov;
                if (cov > rMax) rMax = cov;
                if (cov > 4) {
                    if (x < minX) minX = x;
                    if (x > maxX) maxX = x;
                    if (y < minY) minY = y;
                    if (y > maxY) maxY = y;
                }
            }
            rowMax[(size_t)y] = rMax;
        }
        scratch.UnlockBits(&bd);

        if (maxX < minX || maxY < minY) {
            rg.isSpace = true;
            rg.post = rg.advPx;
            raws.push_back(std::move(rg));
            continue;
        }

        int cropX0 = std::max(0, minX - pad);
        int cropX1 = std::min(scratchW - 1, maxX + pad);
        int cropY0 = std::max(0, minY - pad);
        int cropY1 = std::min(finalGlyphH - 1, maxY + pad);
        int gw = cropX1 - cropX0 + 1;
        rg.w = gw;
        rg.rgba.assign((size_t)gw * (size_t)finalGlyphH * 4, 0);

        for (int y = cropY0; y <= cropY1; ++y) {
            for (int x = 0; x < gw; ++x) {
                int sx = cropX0 + x;
                uint8_t fillU8 = mask[(size_t)y * scratchW + sx];
                size_t di = ((size_t)y * gw + x) * 4;
                if (fillU8 == 255) {
                    rg.rgba[di + 0] = 255;
                    rg.rgba[di + 1] = 255;
                    rg.rgba[di + 2] = 255;
                    rg.rgba[di + 3] = 255;
                    continue;
                }
                float fillA = (float)fillU8;

                float shA = 0.0f;
                if (shMul > 0.0f) {
                    int ssx = sx - shDx;
                    int ssy = y - shDy;
                    if (ssx >= 0 && ssx < scratchW && ssy >= 0 && ssy < finalGlyphH) {
                        shA = (float)mask[(size_t)ssy * scratchW + ssx] * shMul;
                    }
                }

                float outA = 0.0f;
                if (outlineR > 0) {
                    uint8_t m = 0;
                    for (const auto& o : disk) {
                        int oy = y + o.dy;
                        if (oy < 0 || oy >= finalGlyphH || rowMax[(size_t)oy] <= m) continue;
                        int ox = sx + o.dx;
                        if (ox >= 0 && ox < scratchW) {
                            uint8_t v = mask[(size_t)oy * scratchW + ox];
                            if (v > m) {
                                m = v;
                                if (m == 255) break;
                            }
                        }
                    }
                    outA = (float)m * (outlineMaxA / 255.0f);
                }

                if (shA <= 0.5f && outA <= 0.5f && fillA <= 0.5f) continue;

                float r = 0, gc = 0, b = 0, a = 0;
                auto blendOver = [&](float sr, float sg, float sb, float sa255) {
                    float sa = sa255 / 255.0f;
                    float oa = sa + a * (1.0f - sa);
                    if (oa > 1e-5f) {
                        r = (sr * sa + r * a * (1.0f - sa)) / oa;
                        gc = (sg * sa + gc * a * (1.0f - sa)) / oa;
                        b = (sb * sa + b * a * (1.0f - sa)) / oa;
                    }
                    a = oa;
                };
                if (shA > 0.5f)  blendOver(8.0f, 12.0f, 20.0f, shA);
                if (outA > 0.5f) blendOver(10.0f, 14.0f, 24.0f, outA);
                if (fillA > 0.5f) blendOver(255.0f, 255.0f, 255.0f, fillA);

                if (a > 0.002f) {
                    rg.rgba[di + 0] = (uint8_t)std::min(255.0f, std::max(0.0f, r));
                    rg.rgba[di + 1] = (uint8_t)std::min(255.0f, std::max(0.0f, gc));
                    rg.rgba[di + 2] = (uint8_t)std::min(255.0f, std::max(0.0f, b));
                    rg.rgba[di + 3] = (uint8_t)std::min(255.0f, std::max(0.0f, a * 255.0f));
                }
            }
        }

        // Align glyph origin relative to pad
        rg.pre = cropX0 - pad;
        rg.post = rg.advPx - (rg.pre + gw);
        if (code >= '0' && code <= '9') {
            int inkW = maxX - minX + 1;
            int candAdv = std::max(rg.advPx, inkW + 1);
            if (candAdv > maxDigitAdv) maxDigitAdv = candAdv;
        }
        raws.push_back(std::move(rg));
    }

    // Enforce tabular fixed advance for digits '0'..'9' so speedrun timers never jitter
    if (maxDigitAdv > 0) {
        for (auto& rg : raws) {
            if (rg.ch >= '0' && rg.ch <= '9' && !rg.isSpace) {
                int shift = (maxDigitAdv - rg.advPx) / 2;
                rg.pre += shift;
                rg.post = maxDigitAdv - rg.pre - rg.w;
                rg.advPx = maxDigitAdv;
            }
        }
    }

    // Pack into tight RGBA atlas with 2px transparent gutter
    const int gutter = 2;
    int atlasW = (targetPxH >= 36) ? 1024 : 512;
    int cx = gutter, cy = gutter;
    std::vector<int> pxX(raws.size(), 0), pxY(raws.size(), 0);
    for (size_t i = 0; i < raws.size(); ++i) {
        if (raws[i].isSpace || raws[i].w <= 0) continue;
        if (cx + raws[i].w + gutter > atlasW) {
            cx = gutter;
            cy += finalGlyphH + gutter;
        }
        pxX[i] = cx;
        pxY[i] = cy;
        cx += raws[i].w + gutter;
    }
    int atlasH = 64;
    int needH = cy + finalGlyphH + gutter;
    while (atlasH < needH && atlasH < 2048) atlasH *= 2;
    if (atlasH < needH) atlasH = needH;

    outW = atlasW;
    outH = atlasH;
    outRgba.assign((size_t)atlasW * (size_t)atlasH * 4, 0);
    outGlyphs.reserve(raws.size());

    for (size_t i = 0; i < raws.size(); ++i) {
        const auto& rg = raws[i];
        FontBakedGlyph bg;
        bg.cp = (uint32_t)(unsigned char)rg.ch;
        bg.h = finalGlyphH;
        bg.pre = rg.pre;
        bg.post = rg.post;
        if (!rg.isSpace && rg.w > 0) {
            bg.x = pxX[i];
            bg.y = pxY[i];
            bg.w = rg.w;
            for (int y = 0; y < finalGlyphH; ++y) {
                std::memcpy(outRgba.data() + ((size_t)(bg.y + y) * atlasW + bg.x) * 4,
                            rg.rgba.data() + (size_t)y * rg.w * 4,
                            (size_t)rg.w * 4);
            }
        }
        outGlyphs.push_back(bg);
    }
    return !outGlyphs.empty();
}

bool RasterizeSingleGlyph(const std::string& ttfPath, const std::string& systemFamily,
                          uint32_t codepoint, int targetPxH, int effectMode, bool pixelCrisp,
                          std::vector<uint8_t>& outRgba, FontBakedGlyph& outGlyph) {
    outRgba.clear();
    outGlyph = FontBakedGlyph{};
    outGlyph.cp = codepoint;
    if (!g_gdiplusToken) return false;

    targetPxH = std::max(9, std::min(128, targetPxH));
    effectMode = std::max(0, std::min(3, effectMode));

    bool useRequested = false;
    std::string chosenKey;
    if (codepoint >= 128) {
        if (!ttfPath.empty()) {
            const char* latinOnly[5] = {
                "Nunito-Bold.ttf", "Outfit-Bold.ttf", "Fredoka-SemiBold.ttf",
                "JetBrainsMono-Bold.ttf", "Silkscreen-Regular.ttf"
            };
            bool knownLatin = false;
            for (const char* lo : latinOnly) {
                if (ttfPath.find(lo) != std::string::npos) { knownLatin = true; break; }
            }
            if (!knownLatin) {
                Gdiplus::FontFamily privF;
                bool isPriv = false;
                Gdiplus::FontFamily* pF = CreatePrivateOrSystemFamily(ttfPath, systemFamily, privF, isPriv);
                if (pF && CheckFontSupportsCjk(ttfPath, systemFamily, pF)) useRequested = true;
                if (pF && !isPriv) delete pF;
            }
        } else if (!systemFamily.empty() && systemFamily != "Bahnschrift") {
            if (systemFamily == "Microsoft YaHei UI" || systemFamily == "Microsoft YaHei" ||
                systemFamily == "SimHei" || systemFamily == "SimSun") {
                useRequested = true;
            } else {
                Gdiplus::FontFamily privF;
                bool isPriv = false;
                Gdiplus::FontFamily* pF = CreatePrivateOrSystemFamily("", systemFamily, privF, isPriv);
                if (pF && CheckFontSupportsCjk("", systemFamily, pF)) useRequested = true;
                if (pF && !isPriv) delete pF;
            }
        }
    } else {
        useRequested = true;
    }

    const std::string resolvedTtf = useRequested ? ttfPath : "";
    const std::string resolvedSys = useRequested ? systemFamily : ResolveWindowsCjkFamily();
    chosenKey = resolvedTtf.empty() ? ("sys:" + resolvedSys) : ("file:" + resolvedTtf);

    if (g_cjkScratch.familyKey != chosenKey || g_cjkScratch.targetPxH != targetPxH ||
        g_cjkScratch.effectMode != effectMode || g_cjkScratch.pixelCrisp != pixelCrisp ||
        !g_cjkScratch.font || !g_cjkScratch.scratch || !g_cjkScratch.gfx) {
        g_cjkScratch.Reset();
        Gdiplus::FontFamily privF;
        bool isPriv = false;
        Gdiplus::FontFamily* pFamily = CreatePrivateOrSystemFamily(resolvedTtf, resolvedSys, privF, isPriv);
        if (!pFamily || !pFamily->IsAvailable()) {
            if (pFamily && !isPriv) delete pFamily;
            return false;
        }
        int chosenStyle = Gdiplus::FontStyleRegular;
        if (!resolvedTtf.empty()) {
            if (pFamily->IsStyleAvailable(Gdiplus::FontStyleRegular)) chosenStyle = Gdiplus::FontStyleRegular;
            else if (pFamily->IsStyleAvailable(Gdiplus::FontStyleBold)) chosenStyle = Gdiplus::FontStyleBold;
        } else {
            if (pFamily->IsStyleAvailable(Gdiplus::FontStyleBold)) chosenStyle = Gdiplus::FontStyleBold;
            else if (pFamily->IsStyleAvailable(Gdiplus::FontStyleRegular)) chosenStyle = Gdiplus::FontStyleRegular;
        }
        const float emPx = std::max(6.0f, (float)targetPxH * (pixelCrisp ? 0.64f : 0.78f));
        g_cjkScratch.font = std::make_unique<Gdiplus::Font>(pFamily, emPx, chosenStyle, Gdiplus::UnitPixel);
        if (!isPriv) delete pFamily;
        if (g_cjkScratch.font->GetLastStatus() != Gdiplus::Ok) {
            g_cjkScratch.Reset();
            return false;
        }

        int outlineR = 0, shDx = 0, shDy = 0;
        float shMul = 0.0f, outlineMaxA = 0.0f;
        if (effectMode == 1) {
            shDx = std::max(1, targetPxH / 18);
            shDy = std::max(1, targetPxH / 14);
            shMul = 0.78f;
        } else if (effectMode == 2) {
            outlineR = std::max(1, targetPxH / 15);
            outlineMaxA = 235.0f;
        } else if (effectMode == 3) {
            outlineR = std::max(2, targetPxH / 10);
            outlineMaxA = 245.0f;
            shDx = std::max(1, targetPxH / 18);
            shDy = std::max(1, targetPxH / 14);
            shMul = 0.62f;
        }
        const int pad = std::max(outlineR, std::max(shDx, shDy)) + 1;
        const float lineH = g_cjkScratch.font->GetHeight(96.0f);
        const int scratchW = std::max(28, targetPxH * 2 + pad * 2);
        const int scratchH = std::max(targetPxH + 4, (int)std::ceil(lineH) + pad * 2 + 2);
        const int finalGlyphH = std::max(targetPxH, scratchH);

        g_cjkScratch.outlineR = outlineR;
        g_cjkScratch.shDx = shDx;
        g_cjkScratch.shDy = shDy;
        g_cjkScratch.shMul = shMul;
        g_cjkScratch.outlineMaxA = outlineMaxA;
        g_cjkScratch.pad = pad;
        g_cjkScratch.scratchW = scratchW;
        g_cjkScratch.finalGlyphH = finalGlyphH;
        g_cjkScratch.drawY = std::max((float)pad, std::floor(((float)finalGlyphH - lineH) * 0.5f));
        g_cjkScratch.familyKey = chosenKey;
        g_cjkScratch.targetPxH = targetPxH;
        g_cjkScratch.effectMode = effectMode;
        g_cjkScratch.pixelCrisp = pixelCrisp;

        if (outlineR > 0) {
            for (int dy = -outlineR; dy <= outlineR; ++dy) {
                for (int dx = -outlineR; dx <= outlineR; ++dx) {
                    if (dx * dx + dy * dy <= outlineR * outlineR) g_cjkScratch.disk.push_back({ dx, dy });
                }
            }
            std::sort(g_cjkScratch.disk.begin(), g_cjkScratch.disk.end(), [](const auto& a, const auto& b) {
                return (a.first * a.first + a.second * a.second) < (b.first * b.first + b.second * b.second);
            });
        }

        g_cjkScratch.scratch = std::make_unique<Gdiplus::Bitmap>(scratchW, finalGlyphH, PixelFormat32bppARGB);
        g_cjkScratch.gfx = std::make_unique<Gdiplus::Graphics>(g_cjkScratch.scratch.get());
        g_cjkScratch.gfx->SetTextRenderingHint(pixelCrisp ? Gdiplus::TextRenderingHintSingleBitPerPixelGridFit
                                                          : Gdiplus::TextRenderingHintAntiAliasGridFit);
        g_cjkScratch.gfx->SetSmoothingMode(Gdiplus::SmoothingModeNone);
        g_cjkScratch.gfx->SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        g_cjkScratch.sf = std::make_unique<Gdiplus::StringFormat>(Gdiplus::StringFormat::GenericTypographic());
        g_cjkScratch.sf->SetFormatFlags(g_cjkScratch.sf->GetFormatFlags() | Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
        g_cjkScratch.brush = std::make_unique<Gdiplus::SolidBrush>(Gdiplus::Color(255, 255, 255, 255));
    }

    wchar_t wch[3]{};
    int wlen = 0;
    if (codepoint <= 0xFFFFu) {
        wch[0] = (wchar_t)codepoint;
        wlen = 1;
    } else if (codepoint <= 0x10FFFFu) {
        uint32_t v = codepoint - 0x10000u;
        wch[0] = (wchar_t)(0xD800u + (v >> 10));
        wch[1] = (wchar_t)(0xDC00u + (v & 0x3FFu));
        wlen = 2;
    } else {
        return false;
    }

    const int scratchW = g_cjkScratch.scratchW;
    const int finalGlyphH = g_cjkScratch.finalGlyphH;
    const int pad = g_cjkScratch.pad;
    Gdiplus::RectF box;
    g_cjkScratch.gfx->MeasureString(wch, wlen, g_cjkScratch.font.get(), Gdiplus::PointF(0.0f, 0.0f), g_cjkScratch.sf.get(), &box);
    int advPx = std::max(2, (int)std::round(box.Width));
    if (codepoint == 0x3000u || codepoint == 32u) {
        outGlyph.h = finalGlyphH;
        outGlyph.post = advPx;
        return true;
    }

    g_cjkScratch.gfx->Clear(Gdiplus::Color(255, 0, 0, 0));
    g_cjkScratch.gfx->DrawString(wch, wlen, g_cjkScratch.font.get(), Gdiplus::PointF((float)pad, g_cjkScratch.drawY),
                                 g_cjkScratch.sf.get(), g_cjkScratch.brush.get());

    Gdiplus::Rect rect(0, 0, scratchW, finalGlyphH);
    Gdiplus::BitmapData bd{};
    if (g_cjkScratch.scratch->LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bd) != Gdiplus::Ok) {
        return false;
    }
    int minX = scratchW, maxX = -1, minY = finalGlyphH, maxY = -1;
    std::vector<uint8_t> mask((size_t)scratchW * (size_t)finalGlyphH, 0);
    std::vector<uint8_t> rowMax((size_t)finalGlyphH, 0);
    const uint8_t* src = (const uint8_t*)bd.Scan0;
    for (int y = 0; y < finalGlyphH; ++y) {
        const uint8_t* row = src + y * bd.Stride;
        uint8_t rMax = 0;
        for (int x = 0; x < scratchW; ++x) {
            uint8_t cov = row[x * 4 + 2];
            mask[(size_t)y * scratchW + x] = cov;
            if (cov > rMax) rMax = cov;
            if (cov > 4) {
                if (x < minX) minX = x;
                if (x > maxX) maxX = x;
                if (y < minY) minY = y;
                if (y > maxY) maxY = y;
            }
        }
        rowMax[(size_t)y] = rMax;
    }
    g_cjkScratch.scratch->UnlockBits(&bd);

    if (maxX < minX || maxY < minY) {
        outGlyph.h = finalGlyphH;
        outGlyph.post = advPx;
        return true;
    }

    int cropX0 = std::max(0, minX - pad);
    int cropX1 = std::min(scratchW - 1, maxX + pad);
    int cropY0 = std::max(0, minY - pad);
    int cropY1 = std::min(finalGlyphH - 1, maxY + pad);
    int gw = cropX1 - cropX0 + 1;
    outRgba.assign((size_t)gw * (size_t)finalGlyphH * 4, 0);

    const int outlineR = g_cjkScratch.outlineR;
    const int shDx = g_cjkScratch.shDx;
    const int shDy = g_cjkScratch.shDy;
    const float shMul = g_cjkScratch.shMul;
    const float outlineMaxA = g_cjkScratch.outlineMaxA;

    for (int y = cropY0; y <= cropY1; ++y) {
        for (int x = 0; x < gw; ++x) {
            int sx = cropX0 + x;
            uint8_t fillU8 = mask[(size_t)y * scratchW + sx];
            size_t di = ((size_t)y * gw + x) * 4;
            if (fillU8 == 255) {
                outRgba[di + 0] = 255;
                outRgba[di + 1] = 255;
                outRgba[di + 2] = 255;
                outRgba[di + 3] = 255;
                continue;
            }
            float fillA = (float)fillU8;
            float shA = 0.0f;
            if (shMul > 0.0f) {
                int ssx = sx - shDx;
                int ssy = y - shDy;
                if (ssx >= 0 && ssx < scratchW && ssy >= 0 && ssy < finalGlyphH) {
                    shA = (float)mask[(size_t)ssy * scratchW + ssx] * shMul;
                }
            }
            float outA = 0.0f;
            if (outlineR > 0) {
                uint8_t m = 0;
                for (const auto& o : g_cjkScratch.disk) {
                    int oy = y + o.second;
                    if (oy < 0 || oy >= finalGlyphH || rowMax[(size_t)oy] <= m) continue;
                    int ox = sx + o.first;
                    if (ox >= 0 && ox < scratchW) {
                        uint8_t v = mask[(size_t)oy * scratchW + ox];
                        if (v > m) {
                            m = v;
                            if (m == 255) break;
                        }
                    }
                }
                outA = (float)m * (outlineMaxA / 255.0f);
            }
            if (shA <= 0.5f && outA <= 0.5f && fillA <= 0.5f) continue;

            float r = 0, gc = 0, b = 0, a = 0;
            auto blendOver = [&](float sr, float sg, float sb, float sa255) {
                float sa = sa255 / 255.0f;
                float oa = sa + a * (1.0f - sa);
                if (oa > 1e-5f) {
                    r = (sr * sa + r * a * (1.0f - sa)) / oa;
                    gc = (sg * sa + gc * a * (1.0f - sa)) / oa;
                    b = (sb * sa + b * a * (1.0f - sa)) / oa;
                }
                a = oa;
            };
            if (shA > 0.5f)  blendOver(8.0f, 12.0f, 20.0f, shA);
            if (outA > 0.5f) blendOver(10.0f, 14.0f, 24.0f, outA);
            if (fillA > 0.5f) blendOver(255.0f, 255.0f, 255.0f, fillA);
            if (a > 0.002f) {
                outRgba[di + 0] = (uint8_t)std::min(255.0f, std::max(0.0f, r));
                outRgba[di + 1] = (uint8_t)std::min(255.0f, std::max(0.0f, gc));
                outRgba[di + 2] = (uint8_t)std::min(255.0f, std::max(0.0f, b));
                outRgba[di + 3] = (uint8_t)std::min(255.0f, std::max(0.0f, a * 255.0f));
            }
        }
    }

    outGlyph.w = gw;
    outGlyph.h = finalGlyphH;
    outGlyph.pre = cropX0 - pad;
    outGlyph.post = advPx - (outGlyph.pre + gw);
    return true;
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

void DrawGradientQuad(float x, float y, float w, float h, const Color4& topCol, const Color4& botCol) {
    PushGradientQuadToBatch(x, y, w, h, topCol, topCol, botCol, botCol);
}

void DrawGradientQuadH(float x, float y, float w, float h, const Color4& leftCol, const Color4& rightCol) {
    PushGradientQuadToBatch(x, y, w, h, leftCol, rightCol, rightCol, leftCol);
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

std::string GetCustomFontsDir() {
    return GetUserDataDir() + "/fonts";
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
    std::string fontsDir = targetUserDataDir + "/fonts";
    EnsureDirectoryTree(savesDir);
    EnsureDirectoryTree(ghostsDir);
    EnsureDirectoryTree(levelsDir);
    EnsureDirectoryTree(fontsDir);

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
    EnsureDirectoryTree(GetCustomFontsDir());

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
