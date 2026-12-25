#include "platform/win_platform.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <objidl.h>
#ifdef _MSC_VER
#pragma warning(push, 3)
#endif
#include <d3d11.h>
#include <dxgi1_5.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <gdiplus.h>
#ifdef _MSC_VER
#pragma warning(pop)
#endif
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

using Microsoft::WRL::ComPtr;

namespace {
    HWND g_hwnd = nullptr;
    ULONG_PTR g_gdiplusToken = 0;
    bool g_running = true;

    // Direct3D 11 + DXGI Flip Model core objects
    ComPtr<ID3D11Device>           g_device;
    ComPtr<ID3D11DeviceContext>    g_ctx;
    ComPtr<IDXGISwapChain1>        g_swapChain;
    ComPtr<ID3D11RenderTargetView> g_backBufferRTV;

    // HDR offscreen scene, occluder mask, 2-stage HDR compose/lit & 3-tier Bloom targets
    ComPtr<ID3D11Texture2D>          g_sceneTex;
    ComPtr<ID3D11RenderTargetView>   g_sceneRTV;
    ComPtr<ID3D11ShaderResourceView> g_sceneSRV;
    ComPtr<ID3D11Texture2D>          g_hdrComposeTex;
    ComPtr<ID3D11RenderTargetView>   g_hdrComposeRTV;
    ComPtr<ID3D11ShaderResourceView> g_hdrComposeSRV;
    ComPtr<ID3D11Texture2D>          g_litTex;
    ComPtr<ID3D11RenderTargetView>   g_litRTV;
    ComPtr<ID3D11ShaderResourceView> g_litSRV;
    ComPtr<ID3D11Texture2D>          g_occluderTex;
    ComPtr<ID3D11RenderTargetView>   g_occluderRTV;
    ComPtr<ID3D11ShaderResourceView> g_occluderSRV;
    ComPtr<ID3D11Texture2D>          g_bloomHalfTex[2];
    ComPtr<ID3D11RenderTargetView>   g_bloomHalfRTV[2];
    ComPtr<ID3D11ShaderResourceView> g_bloomHalfSRV[2];
    ComPtr<ID3D11Texture2D>          g_bloomQuarterTex[2];
    ComPtr<ID3D11RenderTargetView>   g_bloomQuarterRTV[2];
    ComPtr<ID3D11ShaderResourceView> g_bloomQuarterSRV[2];
    ComPtr<ID3D11Texture2D>          g_bloomEighthTex[2];
    ComPtr<ID3D11RenderTargetView>   g_bloomEighthRTV[2];
    ComPtr<ID3D11ShaderResourceView> g_bloomEighthSRV[2];
    ComPtr<ID3D11Texture2D>          g_stagingTex;
    int g_stagingW = 0, g_stagingH = 0;

    // Pipeline states & shaders
    ComPtr<ID3D11VertexShader>       g_vsSprite;
    ComPtr<ID3D11PixelShader>        g_psSprite;
    ComPtr<ID3D11InputLayout>        g_spriteLayout;
    ComPtr<ID3D11VertexShader>       g_vsFullscreen;
    ComPtr<ID3D11PixelShader>        g_psBloomExtract;
    ComPtr<ID3D11PixelShader>        g_psBloomBlur;
    ComPtr<ID3D11PixelShader>        g_psPostComposite;
    ComPtr<ID3D11PixelShader>        g_psInkResolve;
    ComPtr<ID3D11PixelShader>        g_psLightingAndSSR;
    ComPtr<ID3D11PixelShader>        g_psFinalTonemap;
    ComPtr<ID3D11Buffer>             g_vb;
    ComPtr<ID3D11Buffer>             g_ib;
    ComPtr<ID3D11Buffer>             g_cbOrtho;
    ComPtr<ID3D11Buffer>             g_cbBlur;
    ComPtr<ID3D11Buffer>             g_cbPost;
    ComPtr<ID3D11Buffer>             g_cbLight;
    ComPtr<ID3D11SamplerState>       g_samplerLinear;
    ComPtr<ID3D11SamplerState>       g_samplerPoint;
    ComPtr<ID3D11SamplerState>       g_samplerWrap;
    ComPtr<ID3D11BlendState>         g_blendAlpha;
    ComPtr<ID3D11BlendState>         g_blendAdditive;
    ComPtr<ID3D11RasterizerState>    g_rasterState;
    ComPtr<ID3D11DepthStencilState>  g_depthState;
    ComPtr<ID3D11Texture2D>          g_whiteTex;
    ComPtr<ID3D11ShaderResourceView> g_whiteSRV;

    struct D3DTextureSlot {
        ComPtr<ID3D11Texture2D>          tex;
        ComPtr<ID3D11ShaderResourceView> srv;
        int width = 0;
        int height = 0;
        bool nearest = false;
        bool alive = false;
    };
    std::vector<D3DTextureSlot> g_textures(1); // index 0 reserved as null
    std::vector<uint32_t> g_freeTexIds;

    int g_swapW = 0, g_swapH = 0;
    int g_rtVpW = 0, g_rtVpH = 0;
    bool g_pendingResize = false;
    bool g_allowTearing = false;
    bool g_isFlipModel = false;
    bool g_shadersReady = false;
    bool g_inOccluderPass = false;
    bool g_inScenePass = false;
    bool g_inHdrComposePass = false;
    const char* g_backendName = "D3D11";
    PostFxParams g_postFx{};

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
    constexpr int kFrameHistoryCount = 60;
    float g_frameTimeHist[kFrameHistoryCount]{};
    int   g_frameTimeHistHead = 0;
    constexpr int kMaxTexSlots = 8;
    constexpr int kMaxPostSrvs = 11;
    uint32_t g_boundTexSlots[kMaxTexSlots] = { UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX,
                                               UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX };
    uint32_t g_matStoneTexId = 0;
    uint32_t g_matCausticTexId = 0;
    uint32_t g_matCloudTexId = 0;
    uint32_t g_matWoodTexId = 0;
    uint32_t g_matMetalTexId = 0;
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
    bool g_timerPeriodSet = false;

    struct CachedPrivateFont {
        std::vector<uint8_t> bytes;
        std::unique_ptr<Gdiplus::PrivateFontCollection> collection;
    };
    std::unordered_map<std::string, CachedPrivateFont> g_privFontCache;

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
    int  g_lastPressedVk = 0;
    bool g_anyKeyOrMouseInput = false;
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
    struct MiniXInputVibration {
        WORD wLeftMotorSpeed;
        WORD wRightMotorSpeed;
    };
    typedef DWORD(WINAPI* PFNXINPUTGETSTATE)(DWORD dwUserIndex, MiniXInputState* pState);
    typedef DWORD(WINAPI* PFNXINPUTSETSTATE)(DWORD dwUserIndex, MiniXInputVibration* pVibration);
    HMODULE g_xinputDll = nullptr;
    PFNXINPUTGETSTATE g_xinputGetState = nullptr;
    PFNXINPUTSETSTATE g_xinputSetState = nullptr;
    DWORD g_xinputActiveIdx = 0;
    float g_rumbleLeft = 0.0f;
    float g_rumbleRight = 0.0f;
    float g_rumbleTimer = 0.0f;
    float g_rumbleMaxDur = 0.0f;
    bool  g_rumbleActive = false;
    GamepadState g_gamepad{};
    GamepadState g_gamepadPrev{};
    bool g_gpPrevPause = false;
    bool g_gpPrevRestart = false;
    bool g_gpPrevBack = false;
    bool g_gpPrevShield = false;
    bool g_gpPrevSlow = false;
    bool g_gpNeedResync = true;

    typedef void* (WINAPI* PFNIMMASSOCIATECONTEXT)(HWND, void*);
    HMODULE g_imm32Dll = nullptr;

    void DisableWindowIme(HWND hwnd) {
        if (!hwnd) return;
        if (!g_imm32Dll) {
            g_imm32Dll = LoadLibraryA("imm32.dll");
        }
        if (g_imm32Dll) {
            auto fn = (PFNIMMASSOCIATECONTEXT)GetProcAddress(g_imm32Dll, "ImmAssociateContext");
            if (fn) {
                fn(hwnd, nullptr);
            }
        }
    }

    void ApplyXInputVibration(float left, float right) {
        if (!g_xinputSetState) return;
        MiniXInputVibration vib{};
        const float cl = std::max(0.0f, std::min(1.0f, left));
        const float cr = std::max(0.0f, std::min(1.0f, right));
        vib.wLeftMotorSpeed  = (WORD)(cl * 65535.0f + 0.5f);
        vib.wRightMotorSpeed = (WORD)(cr * 65535.0f + 0.5f);
        g_xinputSetState(g_xinputActiveIdx, &vib);
    }

    void StopGamepadRumble() {
        if (g_rumbleActive || g_rumbleTimer > 0.0f) {
            ApplyXInputVibration(0.0f, 0.0f);
        }
        g_rumbleLeft = 0.0f;
        g_rumbleRight = 0.0f;
        g_rumbleTimer = 0.0f;
        g_rumbleMaxDur = 0.0f;
        g_rumbleActive = false;
    }

    void ResetInputState(HWND hwnd, bool markFocusLost, bool restoreCursor) {
        std::memset(g_keysDown, 0, sizeof(g_keysDown));
        std::memset(g_keysPrev, 0, sizeof(g_keysPrev));
        std::memset(g_keysPressed, 0, sizeof(g_keysPressed));
        g_lastPressedVk = 0;
        g_anyKeyOrMouseInput = false;
        g_typedText.clear();
        std::memset(g_mouseDown, 0, sizeof(g_mouseDown));
        std::memset(g_mousePrev, 0, sizeof(g_mousePrev));
        std::memset(g_mousePressed, 0, sizeof(g_mousePressed));
        g_mouseWheelDelta = 0.0f;
        g_gpNeedResync = true;
        if (hwnd && GetCapture() == hwnd) {
            ReleaseCapture();
        }
        if (markFocusLost) {
            g_focusLostFlag = true;
            StopGamepadRumble();
        }
        if (restoreCursor && !g_cursorVisible) {
            g_cursorVisible = true;
            ShowCursor(TRUE);
        }
    }

    void ReconcileStuckKeys() {
        if (!g_windowFocused || (g_hwnd && GetForegroundWindow() != g_hwnd)) {
            bool anyDown = false;
            for (int vk = 1; vk < 255; ++vk) {
                if (g_keysDown[vk]) { anyDown = true; break; }
            }
            if (!anyDown) {
                for (int b = 0; b < 3; ++b) {
                    if (g_mouseDown[b]) { anyDown = true; break; }
                }
            }
            if (anyDown) {
                ResetInputState(g_hwnd, g_windowFocused, false);
                g_windowFocused = false;
            }
            return;
        }
        for (int vk = 1; vk < 255; ++vk) {
            if (!g_keysDown[vk]) continue;
            if (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON ||
                vk == VK_XBUTTON1 || vk == VK_XBUTTON2) {
                continue;
            }
            SHORT st = 0;
            if (vk == VK_SHIFT) {
                st = (SHORT)(GetAsyncKeyState(VK_SHIFT) | GetAsyncKeyState(VK_LSHIFT) | GetAsyncKeyState(VK_RSHIFT));
            } else if (vk == VK_CONTROL) {
                st = (SHORT)(GetAsyncKeyState(VK_CONTROL) | GetAsyncKeyState(VK_LCONTROL) | GetAsyncKeyState(VK_RCONTROL));
            } else if (vk == VK_MENU) {
                st = (SHORT)(GetAsyncKeyState(VK_MENU) | GetAsyncKeyState(VK_LMENU) | GetAsyncKeyState(VK_RMENU));
            } else {
                st = GetAsyncKeyState(vk);
            }
            if ((st & 0x8000) == 0) {
                g_keysDown[vk] = false;
            }
        }
    }

    void InitXInput() {
        const char* dlls[] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" };
        for (const char* name : dlls) {
            g_xinputDll = LoadLibraryA(name);
            if (g_xinputDll) {
                g_xinputGetState = (PFNXINPUTGETSTATE)GetProcAddress(g_xinputDll, "XInputGetState");
                g_xinputSetState = (PFNXINPUTSETSTATE)GetProcAddress(g_xinputDll, "XInputSetState");
                if (g_xinputGetState) return;
                FreeLibrary(g_xinputDll);
                g_xinputDll = nullptr;
                g_xinputSetState = nullptr;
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
            StopGamepadRumble();
            return;
        }
        MiniXInputState st{};
        bool found = false;
        for (DWORD idx = 0; idx < 4; ++idx) {
            if (g_xinputGetState(idx, &st) == 0) {
                g_xinputActiveIdx = idx;
                found = true;
                break;
            }
        }
        if (!found) {
            g_gpPrevPause = g_gpPrevRestart = g_gpPrevBack = g_gpPrevShield = g_gpPrevSlow = false;
            g_gpNeedResync = true;
            StopGamepadRumble();
            return;
        }

        g_gamepad.connected = true;
        if (g_rumbleTimer > 0.0f) {
            g_rumbleTimer -= g_dt;
            if (g_rumbleTimer <= 0.0f) {
                StopGamepadRumble();
            } else {
                const float fadeWindow = std::max(0.001f, g_rumbleMaxDur * 0.30f);
                const float env = (g_rumbleTimer < fadeWindow) ? (g_rumbleTimer / fadeWindow) : 1.0f;
                ApplyXInputVibration(g_rumbleLeft * env, g_rumbleRight * env);
                g_rumbleActive = true;
            }
        }
        const WORD b = st.Gamepad.wButtons;
        constexpr SHORT kDeadzone = 10000;
        g_gamepad.left  = ((b & 0x0004) != 0) || (st.Gamepad.sThumbLX < -kDeadzone);
        g_gamepad.right = ((b & 0x0008) != 0) || (st.Gamepad.sThumbLX >  kDeadzone);
        g_gamepad.up    = ((b & 0x0001) != 0) || (st.Gamepad.sThumbLY >  kDeadzone);
        g_gamepad.down  = ((b & 0x0002) != 0) || (st.Gamepad.sThumbLY < -kDeadzone);

        auto normAxis = [](SHORT raw, float dz) -> float {
            const float v = (float)raw;
            const float av = std::fabs(v);
            if (av <= dz) return 0.0f;
            float scaled = (av - dz) / (32767.0f - dz);
            if (scaled > 1.0f) scaled = 1.0f;
            return (v < 0.0f) ? -scaled : scaled;
        };
        constexpr float kRStickDz = 8689.0f;
        g_gamepad.rightStickX = normAxis(st.Gamepad.sThumbRX, kRStickDz);
        g_gamepad.rightStickY = -normAxis(st.Gamepad.sThumbRY, kRStickDz); // negate XInput +up to screen +down
        g_gamepad.anyInput = (b != 0) ||
                             (st.Gamepad.bLeftTrigger > 30) ||
                             (st.Gamepad.bRightTrigger > 30) ||
                             (std::abs((int)st.Gamepad.sThumbLX) > kDeadzone) ||
                             (std::abs((int)st.Gamepad.sThumbLY) > kDeadzone) ||
                             (std::fabs(g_gamepad.rightStickX) > 0.001f) ||
                             (std::fabs(g_gamepad.rightStickY) > 0.001f);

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

    // Direct3D 11 2D Multi-Texture SpriteBatch (8 slots) + Ring Dynamic Vertex Buffer + Embedded HLSL Post-FX Shaders
    struct BatchVertex {
        float x, y;
        float u, v;
        float r, g, b, a;
        float texSlot;
    };
    struct CbOrtho {
        float scaleX, scaleY, pad0, pad1;
    };
    struct CbBlur {
        float texelX, texelY, threshold, knee;
    };
    struct CbPost {
        float timeSec, aspect, bloomStrength, distStrength;
        float slowMo, shockProg, shockStr, vignette;
        float shockU, shockV, retroMode, darkMode;
        float shockR, shockG, shockB, lightCountF;
        float vpW, vpH, invVpW, invVpH;
        float lightningFlash, stormOvercast, globalHeatHaze, heatZoneCountF;
        float audioBass, audioMid, audioHigh, audioReactiveStr;
        float scrollX, scrollY, padScroll1, padScroll2;
        float inkBgHasTex, inkCyberAmount, padCyber1, padCyber2;
        ShaderLight2D lights[16];
        ShaderHeatZone heatZones[8];
    };
    struct CbLighting {
        float viewW, viewH, hasOccluder, enableShadows;
        float enableGodRays, reflCountF, isCyberInk, pad0;
        ShaderReflectPlane reflPlanes[24];
    };
    static_assert(sizeof(CbOrtho) % 16 == 0, "CbOrtho must be 16-byte aligned");
    static_assert(sizeof(CbBlur) % 16 == 0, "CbBlur must be 16-byte aligned");
    static_assert(sizeof(CbPost) == 784, "CbPost 16-byte alignment");
    static_assert(sizeof(CbLighting) == 800, "CbLighting 16-byte alignment");

    constexpr int kMaxBatchQuads = 4096;
    constexpr int kRingMaxQuads = 32768;
    BatchVertex g_batchVerts[kMaxBatchQuads * 4];
    int g_ringCursorQuads = 0;
    int g_batchQuadCount = 0;
    uint32_t g_batchTexSlots[kMaxTexSlots] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    int g_batchTexSlotCount = 1; // slot 0 reserved for untextured solid quads
    bool g_orthoValid = false;
    float g_orthoW = 0.0f;
    float g_orthoH = 0.0f;
    float g_lastCbOrthoW = -1.0f;
    float g_lastCbOrthoH = -1.0f;
    float g_lastCbEmissive = -1.0f;
    RenderFrameStats g_curFrameStats{};
    RenderFrameStats g_lastFrameStats{};

    constexpr const char* kHlslSpriteSrc = R"(
cbuffer CbOrtho : register(b0) {
    float4 uOrtho; // x = 2/vw, y = -2/vh, z = emissiveMul
};
struct VSIn {
    float2 pos     : POSITION;
    float2 uv      : TEXCOORD0;
    float4 col     : COLOR0;
    float  texSlot : TEXCOORD1;
};
struct PSIn {
    float4 pos     : SV_POSITION;
    float2 uv      : TEXCOORD0;
    float4 col     : COLOR0;
    float  texSlot : TEXCOORD1;
};
PSIn VS_Sprite(VSIn i) {
    PSIn o;
    o.pos = float4(i.pos.x * uOrtho.x - 1.0f, i.pos.y * uOrtho.y + 1.0f, 0.0f, 1.0f);
    o.uv = i.uv;
    o.col = i.col;
    o.texSlot = i.texSlot;
    return o;
}
Texture2D gTex0 : register(t0);
Texture2D gTex1 : register(t1);
Texture2D gTex2 : register(t2);
Texture2D gTex3 : register(t3);
Texture2D gTex4 : register(t4);
Texture2D gTex5 : register(t5);
Texture2D gTex6 : register(t6);
Texture2D gTex7 : register(t7);
SamplerState gSampLin : register(s0);
SamplerState gSampPt  : register(s1);
float4 SampleSlot(int s, float2 uv, bool usePt) {
    if (usePt) {
        if (s == 1) return gTex1.Sample(gSampPt, uv);
        if (s == 2) return gTex2.Sample(gSampPt, uv);
        if (s == 3) return gTex3.Sample(gSampPt, uv);
        if (s == 4) return gTex4.Sample(gSampPt, uv);
        if (s == 5) return gTex5.Sample(gSampPt, uv);
        if (s == 6) return gTex6.Sample(gSampPt, uv);
        if (s == 7) return gTex7.Sample(gSampPt, uv);
        return float4(1.0f, 1.0f, 1.0f, 1.0f);
    }
    if (s == 1) return gTex1.Sample(gSampLin, uv);
    if (s == 2) return gTex2.Sample(gSampLin, uv);
    if (s == 3) return gTex3.Sample(gSampLin, uv);
    if (s == 4) return gTex4.Sample(gSampLin, uv);
    if (s == 5) return gTex5.Sample(gSampLin, uv);
    if (s == 6) return gTex6.Sample(gSampLin, uv);
    if (s == 7) return gTex7.Sample(gSampLin, uv);
    return float4(1.0f, 1.0f, 1.0f, 1.0f);
}
float4 PS_Sprite(PSIn i) : SV_TARGET {
    int raw = (int)(i.texSlot + 0.5f);
    if (raw <= 0) {
        return float4(i.col.rgb * uOrtho.z, i.col.a);
    }
    bool usePt = (raw >= 8);
    int slot = usePt ? (raw - 8) : raw;
    float4 c = SampleSlot(slot, i.uv, usePt) * i.col;
    return float4(c.rgb * uOrtho.z, c.a);
}
)";

    constexpr const char* kHlslPostSrcA = R"(
struct FSPosUV {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};
FSPosUV VS_Fullscreen(uint vid : SV_VertexID) {
    FSPosUV o;
    float2 uv = float2((vid << 1) & 2, vid & 2);
    o.uv = uv;
    o.pos = float4(uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f, 0.0f, 1.0f);
    return o;
}

Texture2D gScene : register(t0);
Texture2D gBloomH : register(t1);
Texture2D gBloomQ : register(t2);
Texture2D gInkBg : register(t3);
Texture2D gBloomE : register(t4);
Texture2D gOccluder : register(t5);
Texture2D gStoneTex : register(t6);
Texture2D gCausticTex : register(t7);
Texture2D gCloudTex : register(t8);
Texture2D gWoodTex : register(t9);
Texture2D gMetalTex : register(t10);
SamplerState gLinear : register(s0);
SamplerState gWrap : register(s2);

cbuffer CbBlur : register(b0) {
    float4 uBlur; // x=texelX, y=texelY, z=threshold, w=knee
};

float4 PS_BloomExtract(FSPosUV i) : SV_TARGET {
    // 4-tap Karis-weighted anti-firefly downsample for flicker-free velvety bloom
    float2 tx = uBlur.xy;
    float3 c0 = gScene.Sample(gLinear, i.uv + float2(-tx.x, -tx.y)).rgb;
    float3 c1 = gScene.Sample(gLinear, i.uv + float2( tx.x, -tx.y)).rgb;
    float3 c2 = gScene.Sample(gLinear, i.uv + float2(-tx.x,  tx.y)).rgb;
    float3 c3 = gScene.Sample(gLinear, i.uv + float2( tx.x,  tx.y)).rgb;
    float w0 = 1.0f / (1.0f + max(c0.r, max(c0.g, c0.b)));
    float w1 = 1.0f / (1.0f + max(c1.r, max(c1.g, c1.b)));
    float w2 = 1.0f / (1.0f + max(c2.r, max(c2.g, c2.b)));
    float w3 = 1.0f / (1.0f + max(c3.r, max(c3.g, c3.b)));
    float3 col = (c0 * w0 + c1 * w1 + c2 * w2 + c3 * w3) / max(1e-4f, w0 + w1 + w2 + w3);
    float br = max(col.r, max(col.g, col.b));
    float thr = uBlur.z;
    float knee = max(0.001f, uBlur.w);
    float soft = clamp(br - thr + knee, 0.0f, 2.0f * knee);
    soft = (soft * soft) / (4.0f * knee);
    float contrib = max(soft, br - thr) / max(br, 1e-4f);
    return float4(col * max(0.0f, contrib), 1.0f);
}

float4 PS_BloomBlur(FSPosUV i) : SV_TARGET {
    // 7-tap bilinear-optimized wide Gaussian for silky velvet glow with zero banding
    float2 off = uBlur.xy;
    float3 col = gScene.Sample(gLinear, i.uv).rgb * 0.1964825f;
    col += gScene.Sample(gLinear, i.uv + off * 1.4117647f).rgb * 0.2969069f;
    col += gScene.Sample(gLinear, i.uv - off * 1.4117647f).rgb * 0.2969069f;
    col += gScene.Sample(gLinear, i.uv + off * 3.2941176f).rgb * 0.0944704f;
    col += gScene.Sample(gLinear, i.uv - off * 3.2941176f).rgb * 0.0944704f;
    col += gScene.Sample(gLinear, i.uv + off * 5.1764706f).rgb * 0.0103814f;
    col += gScene.Sample(gLinear, i.uv - off * 5.1764706f).rgb * 0.0103814f;
    return float4(col, 1.0f);
}

struct GpuLight {
    float4 posRadInt; // x=u, y=v, z=radius, w=intensity
    float4 colPad;    // xyz=rgb
};

cbuffer CbPost : register(b0) {
    float4 uP0; // x=time, y=aspect, z=bloomStr, w=distStr
    float4 uP1; // x=slowMo, y=shockProg, z=shockStr, w=vignette
    float4 uP2; // x=shockU, y=shockV, z=retroMode, w=darkMode
    float4 uP3; // x=shockR, y=shockG, z=shockB, w=lightCount
    float4 uP4; // x=vpW, y=vpH, z=invVpW, w=invVpH
    float4 uP5; // x=lightningFlash, y=stormOvercast, z=globalHeatHaze, w=heatZoneCount
    float4 uP6; // x=audioBass, y=audioMid, z=audioHigh, w=audioReactiveStr
    float4 uP7; // x=scrollX, y=scrollY, z=inkMood, w=inkDashFlash
    float4 uP8; // x=inkBgHasTex, y=inkCyberAmount, z=inkParryFlash, w=inkImpactFrame
    GpuLight uLights[16];
    float4 uHeatZones[8];
};

struct GpuReflectPlane {
    float4 bounds; // x=u0, y=vTop, z=u1, w=vBot
    float4 props;  // x=strength, y=roughness, z=waveScale, w=kind
};

cbuffer CbLighting : register(b1) {
    float4 uL0; // x=viewW, y=viewH, z=hasOccluder, w=enableShadows
    float4 uL1; // x=enableGodRays, y=reflCount, z=isCyberInk, w=flags (b0..5, b6=wood, b7=metal, artStyle<<8)
    GpuReflectPlane uReflPlanes[24];
};

float Hash21(float2 p) {
    p = frac(p * float2(123.34f, 456.21f));
    p += dot(p, p + 45.32f);
    return frac(p.x * p.y);
}

float ValueNoise2D(float2 p) {
    float2 id = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    float a = Hash21(id);
    float b = Hash21(id + float2(1.0f, 0.0f));
    float c = Hash21(id + float2(0.0f, 1.0f));
    float d = Hash21(id + float2(1.0f, 1.0f));
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float ComputeSobelEdge(float2 uv, float2 texel) {
    float3 cTL = gScene.Sample(gLinear, saturate(uv + float2(-texel.x, -texel.y))).rgb;
    float3 cTC = gScene.Sample(gLinear, saturate(uv + float2( 0.0f,    -texel.y))).rgb;
    float3 cTR = gScene.Sample(gLinear, saturate(uv + float2( texel.x, -texel.y))).rgb;
    float3 cML = gScene.Sample(gLinear, saturate(uv + float2(-texel.x,  0.0f))).rgb;
    float3 cMR = gScene.Sample(gLinear, saturate(uv + float2( texel.x,  0.0f))).rgb;
    float3 cBL = gScene.Sample(gLinear, saturate(uv + float2(-texel.x,  texel.y))).rgb;
    float3 cBC = gScene.Sample(gLinear, saturate(uv + float2( 0.0f,     texel.y))).rgb;
    float3 cBR = gScene.Sample(gLinear, saturate(uv + float2( texel.x,  texel.y))).rgb;
    float3 gx = (cTR + 2.0f * cMR + cBR) - (cTL + 2.0f * cML + cBL);
    float3 gy = (cBL + 2.0f * cBC + cBR) - (cTL + 2.0f * cTC + cTR);
    float lGrad = length(float2(dot(gx, float3(0.299f, 0.587f, 0.114f)),
                                dot(gy, float3(0.299f, 0.587f, 0.114f))));
    float cGrad = max(length(float2(gx.r, gy.r)), max(length(float2(gx.g, gy.g)), length(float2(gx.b, gy.b))));
    return max(lGrad, cGrad * 0.72f);
}
)";
    constexpr const char* kHlslPostSrcA2 = R"(
// Jorge Jimenez Interleaved Gradient Noise (eliminates raymarch banding in 2D shadows & god-rays)
float InterleavedGradNoise(float2 px) {
    return frac(52.9829189f * frac(dot(px, float2(0.06711056f, 0.00583715f))));
}

// Wave R2: 14-step 2D soft-penumbra shadow raymarch through half-res gOccluder.r
float ComputeShadow2D(float2 uv, float2 lightUv, float selfOcc) {
    if (uL0.z < 0.5f || uL0.w < 0.5f) return 1.0f;
    float2 dir = lightUv - uv;
    float dist = length(dir);
    if (dist < 0.015f) return 1.0f;
    float startT = (selfOcc > 0.45f) ? min(0.26f, 0.022f / max(dist, 0.022f)) : 0.06f;
    float endT = 0.94f;
    float jit = InterleavedGradNoise(uv * uP4.xy);
    float occAccum = 0.0f;
    const int kSteps = 14;
    [unroll]
    for (int s = 0; s < kSteps; ++s) {
        float fracS = ((float)s + jit) / (float)kSteps;
        float t = lerp(startT, endT, fracS);
        float2 p = uv + dir * t;
        if (p.x >= 0.0f && p.x <= 1.0f && p.y >= 0.0f && p.y <= 1.0f) {
            float o = gOccluder.SampleLevel(gLinear, p, 0).r;
            float w = 1.25f - 0.50f * fracS;
            occAccum += o * w;
        }
    }
    float sh = 1.0f - saturate(occAccum * 0.25f);
    return lerp(selfOcc > 0.45f ? 0.22f : 0.18f, 1.0f, sh * sh);
}

// Classify Cyber-Ink mood into 4 distinct architectural materiality families
int GetBiomeArchFamily(float inkMood) {
    int m = (int)(inkMood + 0.5f);
    if (m == 0 || m == 5 || m == 10) return 0; // Timber & Shoji: Dawn, Sakura, BambooMist
    if (m == 1 || m == 2 || m == 12) return 1; // Bolted Steel & Truss: Dusk, StormNight, VolcanicForge
    if (m == 6 || m == 9 || m == 11) return 2; // Ax-Cut Rock & Faceted Crystal: JadeGorge, CrystalCavern, SunkenShrine
    return 3;                                  // Fluted Marble & Gilded Pilasters: BloodMoon, SkyPalace, Aurora, GoldenCitadel, AstralObservatory
}

// Wave 3: 4 Biome-Specific Procedural Normal & Material Reliefs (Timber / Bolted Steel / Ax-Cut Crystal Rock / Fluted Marble)
float3 ComputeStoneNormal(float2 wPos, float inkMood, out float mortarMask, out float roughVar) {
    int fam = GetBiomeArchFamily(inkMood);
    float3 outN = float3(0.0f, 0.0f, 1.0f);
    mortarMask = 1.0f;
    roughVar = 0.70f;

    if (fam == 0) {
        // Family 0 — Timber & Shoji: 18px horizontal planks, 64px vertical timber posts, elongated X wood-grain streaks
        float rowF = floor(wPos.y / 18.0f);
        float colF = floor(wPos.x / 64.0f);
        float ly = wPos.y - rowF * 18.0f;
        float lx = wPos.x - colF * 64.0f;
        float my = smoothstep(0.0f, 1.5f, ly) * smoothstep(18.0f, 16.5f, ly);
        float mx = smoothstep(0.0f, 2.2f, lx) * smoothstep(64.0f, 61.8f, lx);
        mortarMask = my * lerp(0.55f, 1.0f, mx);

        float bevT = 1.0f - smoothstep(0.8f, 3.6f, ly);
        float bevB = smoothstep(14.4f, 17.2f, ly);
        float bevL = 1.0f - smoothstep(1.2f, 5.2f, lx);
        float bevR = smoothstep(58.8f, 62.8f, lx);

        float bh = Hash21(float2(colF + 11.7f, rowF + 5.3f));
        float2 gUv = wPos * float2(0.032f, 0.34f) + float2(rowF * 7.3f, colF * 2.1f);
        float wg0 = ValueNoise2D(gUv);
        float wgX = ValueNoise2D(gUv + float2(0.35f, 0.0f));
        float wgY = ValueNoise2D(gUv + float2(0.0f, 0.45f));
        roughVar = saturate(0.42f + 0.28f * bh + 0.16f * wg0);

        float nx = (bevR - bevL) * 0.48f + (wg0 - wgX) * 0.24f + (bh - 0.5f) * 0.08f;
        float ny = (bevB - bevT) * 0.58f + (wg0 - wgY) * 0.62f;
        outN = normalize(float3(nx, ny, 0.80f));
    } else if (fam == 1) {
        // Family 1 — Industrial Bolted Steel & Truss: 48x48px armor plates, 4 corner rivets, brushed-steel anisotropic grain
        float colF = floor(wPos.x / 48.0f);
        float rowF = floor(wPos.y / 48.0f);
        float lx = wPos.x - colF * 48.0f;
        float ly = wPos.y - rowF * 48.0f;
        float mx = smoothstep(0.0f, 1.7f, lx) * smoothstep(48.0f, 46.3f, lx);
        float my = smoothstep(0.0f, 1.7f, ly) * smoothstep(48.0f, 46.3f, ly);
        mortarMask = mx * my;

        float bevL = 1.0f - smoothstep(1.2f, 4.4f, lx);
        float bevR = smoothstep(43.6f, 46.8f, lx);
        float bevT = 1.0f - smoothstep(1.2f, 4.4f, ly);
        float bevB = smoothstep(43.6f, 46.8f, ly);

        float sx = (lx < 24.0f) ? 1.0f : -1.0f;
        float sy = (ly < 24.0f) ? 1.0f : -1.0f;
        float rx = min(lx, 48.0f - lx) - 6.5f;
        float ry = min(ly, 48.0f - ly) - 6.5f;
        float rDist = length(float2(rx, ry));
        float rivetMask = smoothstep(2.9f, 0.9f, rDist);
        float2 rivetN = float2(rx * sx, ry * sy) * (rivetMask * 0.44f);

        float diag = (wPos.x + wPos.y) * 0.22f;
        float perp = (wPos.x - wPos.y) * 0.045f;
        float br0 = ValueNoise2D(float2(diag, perp));
        float br1 = ValueNoise2D(float2(diag + 0.65f, perp));
        float2 brushN = float2(1.0f, 1.0f) * ((br0 - br1) * 0.32f);

        float bh = Hash21(float2(colF + 23.1f, rowF + 13.7f));
        roughVar = saturate(0.70f + 0.26f * bh + rivetMask * 0.30f);

        float nx = (bevR - bevL) * 0.72f + rivetN.x + brushN.x + (bh - 0.5f) * 0.10f;
        float ny = (bevB - bevT) * 0.72f + rivetN.y + brushN.y;
        outN = normalize(float3(nx, ny, 0.72f));
    } else if (fam == 2) {
        // Family 2 — Organic Ax-Cut Rock & Faceted Crystal: ZERO horizontal brick lines, diagonal Song ax-cut cleavage facets!
        float d1 = wPos.x * 0.72f + wPos.y * 0.69f;
        float d2 = -wPos.x * 0.69f + wPos.y * 0.72f;
        float w1 = ValueNoise2D(float2(d1 * 0.016f, d2 * 0.024f));
        float w2 = ValueNoise2D(wPos * 0.036f + float2(7.1f, 3.4f));
        float r1 = abs(frac(d1 * 0.030f + w1 * 0.68f) - 0.5f) * 2.0f;
        float r2 = abs(frac(d2 * 0.022f - w2 * 0.55f) - 0.5f) * 2.0f;
        float cr0 = ValueNoise2D(float2(d1 * 0.088f, d2 * 0.056f));
        float h0 = r1 * 0.54f + r2 * 0.30f + cr0 * 0.16f;

        float2 pX = wPos + float2(2.0f, 0.0f);
        float d1X = pX.x * 0.72f + pX.y * 0.69f;
        float d2X = -pX.x * 0.69f + pX.y * 0.72f;
        float hX = abs(frac(d1X * 0.030f + ValueNoise2D(float2(d1X * 0.016f, d2X * 0.024f)) * 0.68f) - 0.5f) * 1.08f
                 + abs(frac(d2X * 0.022f - ValueNoise2D(pX * 0.036f + float2(7.1f, 3.4f)) * 0.55f) - 0.5f) * 0.60f
                 + ValueNoise2D(float2(d1X * 0.088f, d2X * 0.056f)) * 0.16f;

        float2 pY = wPos + float2(0.0f, 2.0f);
        float d1Y = pY.x * 0.72f + pY.y * 0.69f;
        float d2Y = -pY.x * 0.69f + pY.y * 0.72f;
        float hY = abs(frac(d1Y * 0.030f + ValueNoise2D(float2(d1Y * 0.016f, d2Y * 0.024f)) * 0.68f) - 0.5f) * 1.08f
                 + abs(frac(d2Y * 0.022f - ValueNoise2D(pY * 0.036f + float2(7.1f, 3.4f)) * 0.55f) - 0.5f) * 0.60f
                 + ValueNoise2D(float2(d1Y * 0.088f, d2Y * 0.056f)) * 0.16f;

        mortarMask = smoothstep(0.05f, 0.24f, r1) * lerp(0.72f, 1.0f, smoothstep(0.05f, 0.22f, r2));
        roughVar = saturate(0.46f + 0.54f * smoothstep(0.30f, 0.80f, cr0 * 0.65f + r1 * 0.35f));
        outN = normalize(float3((h0 - hX) * 1.45f, (h0 - hY) * 1.45f, 0.68f));
    } else {
        // Family 3 — Monumental Fluted Marble & Gilded Pilasters: vertical fluted columns + 64px grand courses
        float rowF = floor(wPos.y / 64.0f);
        float colF = floor(wPos.x / 96.0f);
        float ly = wPos.y - rowF * 64.0f;
        float lx = wPos.x - colF * 96.0f;
        float my = smoothstep(0.0f, 2.0f, ly) * smoothstep(64.0f, 62.0f, ly);
        float mx = smoothstep(0.0f, 2.2f, lx) * smoothstep(96.0f, 93.8f, lx);
        mortarMask = my * lerp(0.68f, 1.0f, mx);

        float bevT = 1.0f - smoothstep(1.2f, 5.8f, ly);
        float bevB = smoothstep(58.2f, 62.8f, ly);
        float bevL = 1.0f - smoothstep(1.4f, 5.6f, lx);
        float bevR = smoothstep(90.4f, 94.6f, lx);

        float fluteDeriv = cos(wPos.x * 0.52f);
        float mv0 = ValueNoise2D(wPos * float2(0.045f, 0.025f));
        float mvX = ValueNoise2D((wPos + float2(1.5f, 0.0f)) * float2(0.045f, 0.025f));
        float mvY = ValueNoise2D((wPos + float2(0.0f, 1.5f)) * float2(0.045f, 0.025f));
        float bh = Hash21(float2(colF + 17.3f, rowF + 9.1f));
        roughVar = saturate(0.68f + 0.24f * bh + saturate(bevT + bevB) * 0.24f);

        float nx = fluteDeriv * 0.44f + (bevR - bevL) * 0.52f + (mv0 - mvX) * 0.24f;
        float ny = (bevB - bevT) * 0.64f + (mv0 - mvY) * 0.24f;
        outN = normalize(float3(nx, ny, 0.74f));
    }
    return outN;
}
)";
    constexpr const char* kHlslPostSrcA2b = R"(
// Wave R2: 12-step radial occluded volumetric god-rays streaming around solid cliffs & floating platforms
float ComputeGodRays2D(float2 uv, float2 sunUv, float selfOcc, float timeSec, float scrollX) {
    if (uL0.z < 0.5f || uL1.x < 0.5f) return 0.0f;
    if (selfOcc > 0.62f) return 0.0f;
    float2 delta = sunUv - uv;
    float dist = length(delta * float2(max(0.5f, uP0.y), 1.0f));
    float accum = 0.0f;
    float weight = 1.0f;
    float jit = InterleavedGradNoise(uv * uP4.xy + float2(17.3f, 9.1f));
    const int kSteps = 12;
    [unroll]
    for (int s = 0; s < kSteps; ++s) {
        float fracS = ((float)s + jit) / (float)kSteps;
        float2 p = uv + delta * (fracS * 0.74f);
        float vis = 1.0f;
        if (p.x >= 0.0f && p.x <= 1.0f && p.y >= 0.0f && p.y <= 1.0f) {
            vis = 1.0f - gOccluder.SampleLevel(gLinear, p, 0).r;
        }
        accum += vis * weight;
        weight *= 0.88f;
    }
    float normVis = accum / 6.55f;
    float ang = atan2(delta.y, delta.x * max(0.5f, uP0.y));
    float rays = 0.68f + 0.32f * sin(ang * 14.0f + scrollX * 0.0008f + timeSec * 0.24f) *
                                 cos(ang * 23.0f - timeSec * 0.17f);
    float radFall = exp(-dist * 1.10f) * smoothstep(0.98f, 0.12f, uv.y);
    return saturate(normVis * normVis) * rays * radFall * (1.0f - selfOcc * 0.85f);
}

// Wave R4: 6-tap 2D Screen-Space Contact Crevice AO (grounds alcoves, L-corners & undersides without muddying open floors)
float ComputeContactAO2D(float2 uv, float selfOcc) {
    if (uL0.z < 0.5f || selfOcc > 0.55f || (((int)(uL1.w + 0.5f) & 32) == 0)) return 1.0f;
    float2 r1 = uP4.zw * 11.0f;
    float2 r2 = uP4.zw * 22.0f;
    float occ = 0.0f;
    occ += gOccluder.SampleLevel(gLinear, saturate(uv + float2( r1.x,  0.0f)), 0).r;
    occ += gOccluder.SampleLevel(gLinear, saturate(uv + float2(-r1.x,  0.0f)), 0).r;
    occ += gOccluder.SampleLevel(gLinear, saturate(uv + float2( 0.0f,  r1.y)), 0).r;
    occ += gOccluder.SampleLevel(gLinear, saturate(uv + float2( 0.0f, -r1.y)), 0).r;
    occ += gOccluder.SampleLevel(gLinear, saturate(uv + float2( r2.x * 0.707f, -r2.y * 0.707f)), 0).r * 0.65f;
    occ += gOccluder.SampleLevel(gLinear, saturate(uv + float2(-r2.x * 0.707f, -r2.y * 0.707f)), 0).r * 0.65f;
    float crevice = saturate((occ - 0.95f) / 3.2f);
    return 1.0f - crevice * 0.26f;
}

// Dual-scrolling GPU Voronoi Water Caustics with chromatic RGB dispersion shimmer (graceful procedural fallback)
float3 SampleCausticsRGB(float2 wPos, float timeSec, float scale, float speed, bool hasCausticTex) {
    float3 result = float3(0.0f, 0.0f, 0.0f);
    if (hasCausticTex) {
        float2 warp = float2(sin(wPos.y * 0.022f + timeSec * 1.15f),
                             cos(wPos.x * 0.020f - timeSec * 0.95f)) * 0.018f;
        float2 uvA = wPos * scale + float2( timeSec * speed * 0.042f,  timeSec * speed * 0.026f) + warp;
        float2 uvB = wPos * (scale * 1.37f) + float2(-timeSec * speed * 0.034f,  timeSec * speed * 0.038f) - warp * 0.85f + float2(0.41f, 0.27f);
        float2 disp = float2(0.0085f, 0.0042f);
        float3 cA = float3(
            gCausticTex.SampleLevel(gWrap, uvA + disp, 0).r,
            gCausticTex.SampleLevel(gWrap, uvA,        0).g,
            gCausticTex.SampleLevel(gWrap, uvA - disp, 0).b
        );
        float3 cB = float3(
            gCausticTex.SampleLevel(gWrap, uvB - disp * 0.80f, 0).r,
            gCausticTex.SampleLevel(gWrap, uvB,                0).g,
            gCausticTex.SampleLevel(gWrap, uvB + disp * 0.80f, 0).b
        );
        cA = saturate((cA - 0.05f) * 1.06f);
        cB = saturate((cB - 0.05f) * 1.06f);
        float3 combined = saturate((cA + cB) * 0.48f + (cA * cB) * 1.10f);
        result = pow(max(combined, 0.0f), 1.25f);
    } else {
        float c1 = sin(wPos.x * 0.13f + timeSec * 2.4f + sin(wPos.y * 0.11f - timeSec * 1.7f) * 2.0f);
        float c2 = cos(wPos.x * 0.19f - timeSec * 2.1f + cos(wPos.y * 0.15f + timeSec * 1.9f) * 1.8f);
        float v = pow(saturate(0.5f + 0.5f * (c1 * c2)), 3.2f);
        result = float3(v * 0.72f, v * 0.96f, v * 1.05f);
    }
    return result;
}

// Multi-layer parallax-scrolling painterly cloud / mist density (graceful procedural fallback)
float SampleCloudMist(float2 uv, float scrollX, float scrollY, float timeSec, bool hasCloudTex) {
    float result = 0.0f;
    if (hasCloudTex) {
        float2 uvFar  = float2(uv.x * 1.15f + scrollX * 0.00028f - timeSec * 0.018f,
                               uv.y * 0.95f + scrollY * 0.00014f + sin(timeSec * 0.12f) * 0.02f);
        float2 uvNear = float2(uv.x * 2.10f + scrollX * 0.00056f - timeSec * 0.036f + 0.37f,
                               uv.y * 1.65f + scrollY * 0.00028f - timeSec * 0.010f + 0.61f);
        float cFar  = gCloudTex.SampleLevel(gWrap, uvFar, 0).r;
        float cNear = gCloudTex.SampleLevel(gWrap, uvNear, 0).r;
        result = saturate(cFar * 0.58f + cNear * 0.42f);
    } else {
        float n1 = ValueNoise2D(float2(uv.x * 5.2f + timeSec * 0.06f + scrollX * 0.00022f, uv.y * 8.0f));
        float n2 = ValueNoise2D(float2(uv.x * 9.6f - timeSec * 0.04f + scrollX * 0.00040f, uv.y * 12.0f + 3.1f));
        result = n1 * 0.62f + n2 * 0.38f;
    }
    return result;
}

// Wave R3: True GPU Screen-Space Planar Reflections (SSR) + Raindrop Ripple Rings + Dual-Scrolling Voronoi Water Caustics
float3 ApplyPlanarSSR(float3 baseCol, float2 uv, float2 wPos, float timeSec, float mortarMask, bool isRainyMood, bool isDarkMood) {
    int rCount = (int)(uL1.y + 0.5f);
    int lFlags = (int)(uL1.w + 0.5f);
    if (rCount <= 0 || ((lFlags & 8) == 0)) return baseCol;
    bool hasCausticTex = ((lFlags & 2) != 0);
    bool enableCaustics = ((lFlags & 16) != 0);

    [loop]
    for (int ri = 0; ri < rCount && ri < 24; ++ri) {
        float4 b = uReflPlanes[ri].bounds; // x=u0, y=vTop, z=u1, w=vBot
        if (uv.x < b.x || uv.x > b.z || uv.y < b.y || uv.y > b.w) continue;

        float4 pr = uReflPlanes[ri].props; // x=strength, y=roughness, z=waveScale, w=kind
        float depthNorm = saturate((uv.y - b.y) / max(0.004f, b.w - b.y));
        float edgeX = smoothstep(b.x, b.x + 0.007f, uv.x) * smoothstep(b.z, b.z - 0.007f, uv.x);
        float edgeBot = smoothstep(1.0f, 0.70f, depthNorm);

        float dy = uv.y - b.y;
        float wScale = pr.z * (0.0010f + dy * 0.020f);
        float rip1 = sin(wPos.y * 0.42f + timeSec * 5.0f + wPos.x * 0.045f);
        float rip2 = sin(wPos.y * 0.86f - timeSec * 3.7f + wPos.x * 0.092f);
        float ripX = (rip1 * 0.62f + rip2 * 0.38f) * wScale;
        float ripY = cos(wPos.x * 0.07f + timeSec * 4.0f + wPos.y * 0.30f) * (wScale * 0.25f);

        float rainRingBoost = 0.0f;
        if (isRainyMood || (pr.w > 0.5f && pr.w < 1.5f)) {
            float cellW = 54.0f;
            float cid = floor(wPos.x / cellW);
            float h = Hash21(float2(cid, floor(b.y * 400.0f)));
            float per = 1.15f + h * 0.85f;
            float ph = frac(timeSec / per + h * 7.3f);
            float cx = (cid + 0.20f + h * 0.60f) * cellW;
            float dx = (wPos.x - cx) * 0.55f;
            float dyPx = dy * uL0.y;
            float rDist = length(float2(dx, dyPx * 2.2f));
            float ringR = ph * 26.0f;
            float ringEnv = exp(-abs(rDist - ringR) * 0.52f) * (1.0f - ph) * smoothstep(0.0f, 0.12f, ph);
            ripX += sin((rDist - ringR) * 1.35f) * ringEnv * 0.0040f;
            rainRingBoost = ringEnv * 0.13f;
        }

        float2 reflUv = float2(saturate(uv.x + ripX), saturate(b.y - dy * 0.90f + ripY));
        float blurTap = pr.y * (0.0020f + dy * 0.009f);
        float3 rC0 = gScene.SampleLevel(gLinear, reflUv, 0).rgb;
        float3 rCL = gScene.SampleLevel(gLinear, saturate(reflUv + float2(-blurTap, 0.0f)), 0).rgb;
        float3 rCR = gScene.SampleLevel(gLinear, saturate(reflUv + float2( blurTap, 0.0f)), 0).rgb;
        float3 reflCol = rC0 * 0.54f + (rCL + rCR) * 0.23f;

        float fresnel = pow(1.0f - depthNorm, isDarkMood ? 1.24f : 1.50f) * edgeX * edgeBot;

        if (pr.w > 0.5f && pr.w < 1.5f) {
            // Kind 1: Classic Water Pool — mirrored SSR + dual-scrolling Voronoi GPU caustics with RGB dispersion + crisp meniscus
            float meniscus = exp(-depthNorm * 14.0f) * (0.65f + 0.35f * sin(wPos.x * 0.18f + timeSec * 4.5f));
            float3 waterCol = lerp(baseCol, reflCol * float3(0.78f, 0.95f, 1.06f), fresnel * pr.x);
            if (enableCaustics) {
                float3 causticRGB = SampleCausticsRGB(wPos, timeSec, 0.0054f, 1.0f, hasCausticTex);
                float3 cTint = hasCausticTex ? float3(0.64f, 0.98f, 1.08f) : float3(0.45f, 0.92f, 1.00f);
                float cGain = hasCausticTex ? 0.38f : 0.28f;
                waterCol += (causticRGB * cTint) * (cGain * (1.0f - depthNorm * 0.42f) * edgeX);
            }
            waterCol += float3(0.86f, 0.98f, 1.00f) * (meniscus * 0.34f * edgeX);
            return waterCol;
        } else if (pr.w >= 1.5f) {
            // Kind 2: Polished Ice / Sky Marble — crisp glossy mirror + specular glaze
            float iceMod = (uL1.z > 0.5f) ? lerp(0.24f, 1.0f, mortarMask) : 1.0f;
            float reflAmt = fresnel * pr.x * iceMod;
            float topGlaze = exp(-depthNorm * 8.5f) * 0.08f * edgeX * iceMod;
            return lerp(baseCol, reflCol * 1.02f, reflAmt) + float3(0.84f, 0.95f, 1.00f) * topGlaze;
        } else {
            // Kind 0: Cyber-Ink Wet Stone Brick — mirror on wet stone faces, broken naturally by mortar grooves!
            float wetPatch = 0.74f + 0.26f * ValueNoise2D(wPos * 0.032f);
            float brickMirror = lerp(0.14f, 1.0f, mortarMask) * wetPatch;
            float reflAmt = fresnel * pr.x * brickMirror;
            float3 tintedRefl = isDarkMood ? (reflCol * 0.88f) : (reflCol * 0.94f);
            float3 outC = lerp(baseCol, tintedRefl, saturate(reflAmt));
            float rPeak = max(reflCol.r, max(reflCol.g, reflCol.b));
            outC += reflCol * (smoothstep(0.62f, 1.40f, rPeak) * fresnel * pr.x * brickMirror * (isDarkMood ? 0.50f : 0.20f));
            outC += float3(0.76f, 0.93f, 1.00f) * (rainRingBoost * fresnel * brickMirror);
            return outC;
        }
    }
    return baseCol;
}
)";
    constexpr const char* kHlslPostSrcA3 = R"(
float4 PS_PostComposite(FSPosUV i) : SV_TARGET {
    float timeSec = uP0.x;
    float aspect = max(0.5f, uP0.y);
    float bloomStr = uP0.z;
    float distStr = uP0.w;
    float slowMo = saturate(uP1.x);
    float shockProg = uP1.y;
    float shockStr = uP1.z;
    float vigBase = uP1.w;
    float2 shockCenter = uP2.xy;
    int retroMode = (int)(uP2.z + 0.5f);
    int darkMode = (int)(uP2.w + 0.5f);
    float3 shockTint = uP3.xyz;
    int lightCount = (int)(uP3.w + 0.5f);
    float lightningFlash = saturate(uP5.x);
    float stormOvercast = saturate(uP5.y);
    float globalHeatHaze = saturate(uP5.z);
    int heatZoneCount = (int)(uP5.w + 0.5f);
    float audioBass = saturate(uP6.x);
    float audioMid = saturate(uP6.y);
    float audioHigh = saturate(uP6.z);
    float audioReact = max(0.0f, uP6.w);

    float2 uv = i.uv;
    bool outsideCrt = false;

    // 1. Subtle CRT barrel curve when CRT filter active
    if (retroMode == 1) {
        float2 cc = uv * 2.0f - 1.0f;
        float r2 = dot(cc, cc);
        cc *= 1.0f + 0.012f * r2;
        uv = cc * 0.5f + 0.5f;
        if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f) {
            outsideCrt = true;
            uv = saturate(uv);
        }
    }

    // 2. Shockwave ripple & slow-mo radial edge warp
    float2 uvOffset = float2(0.0f, 0.0f);
    float caOffset = 0.0f;
    float ringGlow = 0.0f;

    if (distStr > 0.001f && shockProg > 0.001f && shockProg < 1.0f && shockStr > 0.001f) {
        float2 diff = uv - shockCenter;
        float2 dAsp = float2(diff.x * aspect, diff.y);
        float dist = max(1e-4f, length(dAsp));
        float waveR = shockProg * 0.85f;
        float waveW = 0.064f;
        float band = 1.0f - abs(dist - waveR) / waveW;
        if (band > 0.0f) {
            float fade = (1.0f - shockProg) * (1.0f - shockProg);
            float env = sin(band * 3.1415926f) * fade * shockStr * distStr;
            float2 dir = diff / max(1e-4f, length(diff));
            uvOffset += dir * (env * 0.022f);
            caOffset += env * 0.008f;
            ringGlow += env * 0.32f;
        }
    }

    if (distStr > 0.001f && slowMo > 0.001f) {
        float2 cc = uv - 0.5f;
        float r = length(cc * float2(aspect, 1.0f));
        float edge = smoothstep(0.28f, 0.92f, r);
        float breathe = 1.0f + 0.25f * sin(timeSec * 4.5f);
        float warp = edge * slowMo * distStr * breathe;
        uvOffset += cc * (warp * 0.020f);
        caOffset += warp * 0.0045f;
    }

    // 2.2 Local fire/lava & global volcanic heat haze refraction
    float heatMask = 0.0f;
    [loop]
    for (int hi = 0; hi < heatZoneCount && hi < 8; ++hi) {
        float4 hz = uHeatZones[hi];
        float mx = smoothstep(hz.x, hz.x + 0.025f, uv.x) * smoothstep(hz.z, hz.z - 0.025f, uv.x);
        float my = smoothstep(hz.y, hz.y + 0.06f, uv.y) * smoothstep(hz.w, hz.w - 0.02f, uv.y);
        float vRamp = saturate((uv.y - hz.y) / max(0.01f, hz.w - hz.y));
        heatMask = max(heatMask, mx * my * (0.35f + 0.65f * vRamp));
    }
    if (globalHeatHaze > 0.001f) {
        heatMask = max(heatMask, smoothstep(0.18f, 0.96f, uv.y) * globalHeatHaze * 0.72f);
    }
    if (heatMask > 0.001f && distStr > 0.001f) {
        float hw1 = sin(uv.y * 56.0f + timeSec * 11.5f + uv.x * 13.0f);
        float hw2 = sin(uv.y * 94.0f + timeSec * 16.5f - uv.x * 21.0f);
        uvOffset += float2((hw1 * 0.65f + hw2 * 0.35f) * 0.0085f,
                           cos(uv.y * 42.0f + timeSec * 8.5f + uv.x * 9.0f) * 0.0030f) * (heatMask * distStr);
    }

    float2 sampleUv = saturate(uv + uvOffset);
    float3 col;
    if (caOffset > 0.0002f) {
        float2 caDir = normalize(sampleUv - 0.5f + float2(1e-5f, 0.0f)) * caOffset;
        col.r = gScene.Sample(gLinear, saturate(sampleUv + caDir)).r;
        col.g = gScene.Sample(gLinear, sampleUv).g;
        col.b = gScene.Sample(gLinear, saturate(sampleUv - caDir)).b;
    } else {
        col = gScene.Sample(gLinear, sampleUv).rgb;
    }

    // 2.5 Zero-ringing 5-tap Contrast Adaptive Sharpening (CAS) in HD mode
    if (retroMode == 0) {
        float2 px = uP4.zw;
        float3 n = gScene.Sample(gLinear, saturate(sampleUv + float2(0.0f, -px.y))).rgb;
        float3 s = gScene.Sample(gLinear, saturate(sampleUv + float2(0.0f,  px.y))).rgb;
        float3 w = gScene.Sample(gLinear, saturate(sampleUv + float2(-px.x, 0.0f))).rgb;
        float3 e = gScene.Sample(gLinear, saturate(sampleUv + float2( px.x, 0.0f))).rgb;
        float3 mn = min(col, min(min(n, s), min(w, e)));
        float3 mx = max(col, max(max(n, s), max(w, e)));
        float3 amp = sqrt(saturate(min(mn, 1.0f - mx) / max(mx, 1e-4f)));
        float3 wt = amp * (-0.115f);
        float3 sharp = (col + (n + s + w + e) * wt) / (1.0f + 4.0f * wt);
        col = clamp(sharp, mn, mx);
    }

    // 3. 3-Tier Karis + 7-Tap Gaussian HDR Bloom (1/2, 1/4, 1/8) + Audio-Reactive Beat Pulse
    float effBloom = bloomStr * (1.0f + audioBass * 0.65f * audioReact);
    if (effBloom > 0.001f) {
        float3 bH = gBloomH.Sample(gLinear, sampleUv).rgb;
        float3 bQ = gBloomQ.Sample(gLinear, sampleUv).rgb;
        float3 bE = gBloomE.Sample(gLinear, sampleUv).rgb;
        col += (bH * 0.38f + bQ * 0.46f + bE * 0.30f) * effBloom;
    }
    if (retroMode != 7 && audioReact > 0.01f && (audioBass > 0.04f || audioMid > 0.04f)) {
        float edgeDist = length((uv - 0.5f) * float2(1.4f, 1.5f));
        float edgeAura = pow(saturate(edgeDist), 2.6f);
        float3 beatTint = lerp(float3(0.22f, 0.86f, 1.00f), float3(1.00f, 0.30f, 0.82f), 0.5f + 0.5f * sin(timeSec * 2.2f + audioHigh * 3.0f));
        col += beatTint * (edgeAura * audioBass * audioReact * 0.16f);
        float midLum = dot(col, float3(0.299f, 0.587f, 0.114f));
        col = lerp(midLum.xxx, col, 1.0f + audioMid * audioReact * 0.06f);
    }
    if (ringGlow > 0.001f) {
        col += shockTint * ringGlow;
    }
    if (heatMask > 0.001f) {
        float shimmer = 0.5f + 0.5f * sin(uv.y * 56.0f + timeSec * 11.5f);
        col += float3(0.16f, 0.055f, 0.010f) * heatMask * (0.45f + 0.55f * shimmer);
    }
    if (stormOvercast > 0.001f) {
        col = lerp(col, col * float3(0.76f, 0.84f, 0.96f), stormOvercast * 0.55f);
    }
    float3 over = max(col - 1.0f, 0.0f);
    col = min(col, 1.0f) + (over.gbr + over.brg) * 0.16f;

    // 4. Slow-Mo time dilation cool tint (indigo ink-wash in Xuan Scroll mode)
    if (slowMo > 0.001f) {
        float lum = dot(col, float3(0.299f, 0.587f, 0.114f));
        if (retroMode == 7) {
            float3 indigoWash = lerp(col, lum.xxx * float3(0.74f, 0.82f, 0.92f), 0.48f * slowMo);
            col = lerp(col, indigoWash, slowMo);
        } else {
            float3 cool = lerp(col, lum.xxx * float3(0.76f, 0.95f, 1.18f), 0.32f * slowMo);
            col = lerp(col, cool + float3(0.02f, 0.08f, 0.14f) * slowMo, slowMo);
        }
    }

    // 5. Dynamic 2D dark lighting with Real 2D Soft-Penumbra Raymarched Shadows (Bonus 6 Only One, DIM / DEEP)
    if (darkMode > 0) {
        float3 amb = (darkMode == 2) ? float3(0.32f, 0.36f, 0.48f) : float3(0.56f, 0.60f, 0.70f);
        if (lightningFlash > 0.001f) {
            amb = lerp(amb, float3(1.22f, 1.28f, 1.42f), saturate(lightningFlash * 1.15f));
        }
        float clsSelfOcc = (uL0.z > 0.5f) ? gOccluder.SampleLevel(gLinear, sampleUv, 0).r : 0.0f;
        float3 lightAcc = amb;
        float3 hazeAcc = float3(0.0f, 0.0f, 0.0f);
        [loop]
        for (int li = 0; li < lightCount && li < 16; ++li) {
            float2 lpos = uLights[li].posRadInt.xy;
            float lrad = max(0.02f, uLights[li].posRadInt.z);
            float lint = uLights[li].posRadInt.w;
            float3 lcol = uLights[li].colPad.xyz;
            float2 delta = (sampleUv - lpos) * float2(aspect, 1.0f);
            float d = length(delta);
            if (d < lrad) {
                float t = 1.0f - d / lrad;
                float att = t * t * (0.35f + 0.65f * t) * lint;
                float shad = ComputeShadow2D(sampleUv, lpos, clsSelfOcc);
                lightAcc += lcol * (att * shad);
                hazeAcc += lcol * (t * t * t * lint * shad * 0.065f);
            }
        }
        col = col * min(lightAcc, float3(1.48f, 1.48f, 1.48f)) + hazeAcc;
        if (lightningFlash > 0.001f) {
            col += float3(0.24f, 0.30f, 0.46f) * lightningFlash * (1.0f - uv.y * 0.55f);
        }
    } else if (lightningFlash > 0.001f) {
        col += float3(0.45f, 0.52f, 0.70f) * (lightningFlash * 0.50f);
    }

    // 5.5 Classic Water Pool SSR + Underwater Caustics & Glossy Ice Slab Reflections
    if (retroMode != 7 && uL1.y > 0.5f && (((int)(uL1.w + 0.5f) & 8) != 0)) {
        float2 clsWPos = float2(uP7.x, uP7.y) + sampleUv * uL0.xy;
        col = ApplyPlanarSSR(col, sampleUv, clsWPos, timeSec, 1.0f, false, darkMode > 0);
    }

    // 6. Retro / Handheld Screen Filters
)";
    constexpr const char* kHlslPostSrcB = R"(
    if (retroMode == 1) {
        // CRT: soft anti-moiré scanlines + subtle aperture grille
        float scan = 0.94f + 0.06f * cos(sampleUv.y * 320.0f * 6.2831853f);
        float triad = sampleUv.x * uP4.x * 0.3333f * 6.2831853f;
        float3 mask = float3(
            0.975f + 0.025f * sin(triad),
            0.975f + 0.025f * sin(triad + 2.094f),
            0.975f + 0.025f * sin(triad + 4.188f)
        );
        col *= scan * mask * 1.04f;
    } else if (retroMode == 2) {
        // GameBoy DMG smooth 4-shade olive LCD + crisp soft pixel grid
        float lum = saturate(dot(col, float3(0.299f, 0.587f, 0.114f)) * 1.08f);
        float3 cDark = float3(0.06f, 0.22f, 0.06f);
        float3 cMidD = float3(0.19f, 0.38f, 0.19f);
        float3 cMidL = float3(0.55f, 0.67f, 0.06f);
        float3 cLite = float3(0.61f, 0.74f, 0.06f);
        float s01 = smoothstep(0.18f, 0.32f, lum);
        float s12 = smoothstep(0.44f, 0.58f, lum);
        float s23 = smoothstep(0.70f, 0.84f, lum);
        float3 dmg = lerp(lerp(lerp(cDark, cMidD, s01), cMidL, s12), cLite, s23);
        float gx = smoothstep(0.0f, 0.16f, frac(sampleUv.x * 240.0f)) * smoothstep(0.0f, 0.16f, 1.0f - frac(sampleUv.x * 240.0f));
        float gy = smoothstep(0.0f, 0.16f, frac(sampleUv.y * 160.0f)) * smoothstep(0.0f, 0.16f, 1.0f - frac(sampleUv.y * 160.0f));
        float lcd = 0.92f + 0.08f * (gx * gy);
        col = lerp(col, dmg * lcd, 0.84f);
    } else if (retroMode == 3) {
        // Noir cinema monochrome keeping pure white paper clean + fine film grain
        float lum = dot(col, float3(0.299f, 0.587f, 0.114f));
        float con = saturate((lum - 0.5f) * 1.18f + 0.52f);
        float grainMask = saturate(1.0f - con * 0.65f);
        float grain = (Hash21(floor(sampleUv * uP4.xy) + frac(timeSec * 17.0f) * 100.0f) - 0.5f) * 0.022f * grainMask;
        col = saturate(float3(con * 0.985f, con * 0.99f, con * 1.01f) + grain);
    } else if (retroMode == 4) {
        // Pocket LCD soft dot-matrix + mild saturation boost
        float lum = dot(col, float3(0.299f, 0.587f, 0.114f));
        col = lerp(lum.xxx, col, 1.12f);
        float dx = abs(frac(sampleUv.x * 240.0f) - 0.5f) * 2.0f;
        float dy = abs(frac(sampleUv.y * 160.0f) - 0.5f) * 2.0f;
        float grid = 1.0f - 0.08f * max(smoothstep(0.76f, 1.0f, dx), smoothstep(0.76f, 1.0f, dy));
        col *= grid * 1.02f;
    } else if (retroMode == 5) {
        // SYNTHWAVE: deep midnight-violet grade + crisp cyan/magenta Sobel neon silhouettes + perspective horizon grid
        float edgeGrad = ComputeSobelEdge(sampleUv, uP4.zw * 1.15f);
        float edge = smoothstep(0.32f, 0.85f, edgeGrad);
        float lum = dot(col, float3(0.299f, 0.587f, 0.114f));
        float3 deepSky = lerp(float3(0.05f, 0.02f, 0.14f), float3(0.18f, 0.06f, 0.34f), smoothstep(0.0f, 0.62f, uv.y));
        float3 baseGrade = lerp(deepSky, col * float3(0.30f, 0.22f, 0.56f), 0.72f);
        float3 hiGrade = float3(0.68f, 0.42f, 0.96f) * smoothstep(0.55f, 1.00f, lum) * 0.28f;
        float3 synthCol = baseGrade + hiGrade;

        // Perspective neon floor grid in lower viewport (glows richly in sky/open areas)
        if (uv.y > 0.50f) {
            float gy = uv.y - 0.50f;
            float depth = 1.0f / max(0.032f, gy);
            float gx = (uv.x - 0.5f) * aspect * depth * 0.52f;
            float gz = depth * 0.24f + timeSec * 1.15f;
            float lx = abs(frac(gx) - 0.5f);
            float lz = abs(frac(gz) - 0.5f);
            float lineX = 1.0f - smoothstep(0.0f, 0.055f + gy * 0.06f, 0.5f - lx);
            float lineZ = 1.0f - smoothstep(0.0f, 0.065f + gy * 0.06f, 0.5f - lz);
            float openMask = smoothstep(0.95f, 0.35f, edge * 1.25f);
            float gridFade = smoothstep(0.0f, 0.08f, gy) * (0.28f + 0.72f * openMask);
            float3 gridCol = lerp(float3(0.08f, 0.94f, 1.05f), float3(1.05f, 0.14f, 0.80f), saturate(gy * 2.1f));
            synthCol += gridCol * (max(lineX, lineZ) * gridFade * (0.48f + 0.26f * audioBass * max(0.35f, audioReact)));
        }
        float horGlow = exp(-abs(uv.y - 0.51f) * 44.0f);
        synthCol += lerp(float3(1.00f, 0.18f, 0.72f), float3(0.10f, 0.95f, 1.08f), 0.5f) * (horGlow * (0.38f + 0.24f * audioBass * max(0.35f, audioReact)));

        float beatBoost = 0.82f + audioBass * 0.48f * max(0.35f, audioReact);
        float3 neonTint = lerp(float3(0.04f, 0.95f, 1.05f), float3(1.05f, 0.12f, 0.82f),
                               saturate(uv.y * 0.92f + 0.12f * sin(uv.x * 5.0f + timeSec * 1.6f)));
        synthCol += neonTint * (edge * 0.72f * beatBoost);

        // Soft hue-preserving shoulder so dense outlines stay vivid cyan/magenta instead of blowing to white
        float3 overS = max(synthCol - 0.80f, 0.0f);
        synthCol = synthCol - overS * (overS / (0.65f + overS));

        float scan = 0.95f + 0.05f * cos(sampleUv.y * 280.0f * 6.2831853f);
        col = synthCol * scan;
    } else if (retroMode == 6) {
        // SKETCH: airy watercolor wash + subtle 8fps pencil boil contours + warm paper grain + light comic halftone
        float boilT = floor(timeSec * 8.0f);
        float2 boilCell = floor(uv * 28.0f);
        float2 boilJitter = (float2(Hash21(boilCell + boilT * 13.7f), Hash21(boilCell + boilT * 7.3f + 41.2f)) - 0.5f) * 1.8f * uP4.zw;
        float2 boilUv = saturate(sampleUv + boilJitter);
        float edgeGrad = ComputeSobelEdge(boilUv, uP4.zw * 1.10f);
        float edge = smoothstep(0.32f, 0.84f, edgeGrad);

        float lum = dot(col, float3(0.299f, 0.587f, 0.114f));
        float3 paperTone = float3(0.96f, 0.92f, 0.83f);
        float3 wash = pow(max(col, 0.001f), 0.82f);
        float washLum = dot(wash, float3(0.299f, 0.587f, 0.114f));
        wash = lerp(washLum.xxx, wash, 0.76f);
        wash = lerp(wash, paperTone, 0.16f + saturate(smoothstep(0.74f, 1.0f, lum) * 0.34f));

        // Two-scale paper fiber tooth
        float f1 = Hash21(floor(uv * uP4.xy * 0.45f));
        float f2 = Hash21(floor(uv * uP4.xy * 1.30f) + 17.3f);
        float fiber = 1.0f + ((f1 * 0.65f + f2 * 0.35f) - 0.5f) * 0.085f;

        // 45-degree rotated comic halftone screen in shadows & midtones
        float2 pxPos = uv * uP4.xy;
        float2 rotP = float2(pxPos.x * 0.70710678f - pxPos.y * 0.70710678f,
                             pxPos.x * 0.70710678f + pxPos.y * 0.70710678f) * 0.20f;
        float2 cell = frac(rotP) - 0.5f;
        float dotDist = length(cell);
        float dotRad = saturate((0.60f - lum) * 0.62f);
        float halftone = 1.0f - smoothstep(dotRad - 0.08f, dotRad + 0.08f, dotDist) * 0.18f * (dotRad > 0.05f ? 1.0f : 0.0f);

        float3 inkCol = float3(0.18f, 0.14f, 0.12f);
        col = lerp(wash * fiber * halftone, inkCol, saturate(edge * 0.56f));
    }
)";
    constexpr const char* kHlslPostSrcC = R"(
    else if (retroMode == 7) {
        // INK WASH / CYBER-INK (Katana ZERO x Song Shan-Shui): Mood 0 Dawn / 1 Dusk / 2 Storm Night / 3 Blood-Moon Temple
        float inkMood = uP7.z;
        float dashFlash = saturate(uP7.w);
        float hasInkBg = uP8.x;
        float cyberAmt = saturate(uP8.y);
        bool isDusk      = (inkMood >= 0.5f && inkMood < 1.5f);
        bool isNight     = (inkMood >= 1.5f && inkMood < 3.5f);
        bool isBloodMoon = (inkMood >= 2.5f && inkMood < 3.5f);
        bool isSkyPalace = (inkMood >= 3.5f && inkMood < 4.5f);
        bool isSakuraDay = (inkMood >= 4.5f && inkMood < 5.5f);
        bool isJadeGorge = (inkMood >= 5.5f && inkMood < 6.5f);
        bool isAuroraPeak = (inkMood >= 6.5f && inkMood < 7.5f);
        bool isGoldenCitadel = (inkMood >= 7.5f && inkMood < 8.5f);
        bool isCrystalCavern = (inkMood >= 8.5f && inkMood < 9.5f);
        bool isBrightAlt = (inkMood >= 3.5f);

        float fH = ValueNoise2D(uv * float2(18.0f, 160.0f));
        float fD = ValueNoise2D((uv.xy + float2(uv.y * 0.35f, -uv.x * 0.25f)) * float2(60.0f, 18.0f));
        float fTooth = ValueNoise2D(uv * float2(240.0f, 160.0f));
        float paperFiber = 0.968f + (fH * 0.42f + fD * 0.28f + fTooth * 0.30f) * 0.064f;
        float3 xuanPaper = isBloodMoon ? (float3(0.40f, 0.29f, 0.30f) * paperFiber)
                         : (isNight ? (float3(0.32f, 0.39f, 0.46f) * paperFiber)
                         : (isDusk ? (float3(0.97f, 0.88f, 0.72f) * paperFiber)
                                   : (float3(0.960f, 0.942f, 0.888f) * paperFiber)));

        // 1. Cyber-Ink Nano Banana parallax artwork (t3) OR procedural Shan-Shui fallback (Classic InkWash)
        float scrollX = uP7.x;
        float3 bgCol;
        if (hasInkBg > 0.5f) {
            float2 bgUv;
            if (isBloodMoon) {
                float offX = clamp((scrollX - 5000.0f) * 0.00012f, -0.04f, 0.04f);
                bgUv = float2(clamp(0.5f + (uv.x - 0.5f) * 0.90f + offX, 0.015f, 0.985f),
                              clamp(0.5f + (uv.y - 0.5f) * 0.94f, 0.015f, 0.985f));
            } else {
                // Smooth clamped wide-pan parallax (eliminates mirror-wrap seam inside the viewport)
                float panRate = isCrystalCavern ? 0.000038f : (isGoldenCitadel ? 0.000019f : (isAuroraPeak ? 0.000025f : (isBrightAlt ? 0.000072f : 0.000115f)));
                float panX = clamp((scrollX - 4860.0f) * panRate, 0.0f, 0.21f);
                bgUv = float2(clamp(uv.x * 0.78f + panX + 0.005f, 0.005f, 0.995f),
                              clamp(0.5f + (uv.y - 0.5f) * 0.94f, 0.01f, 0.99f));
            }
            bgCol = gInkBg.Sample(gLinear, bgUv).rgb;
            bgCol *= lerp(1.0f, paperFiber, isBrightAlt ? 0.18f : 0.55f);
            if (isBrightAlt) {
                // Keep radiant Nano Banana daylight/crystal backdrops crisp and luminous
            } else if (isBloodMoon) {
                bgCol *= 0.88f;
            } else if (isNight) {
                bgCol *= 0.86f;
                if (lightningFlash > 0.001f) {
                    bgCol += float3(0.14f, 0.22f, 0.34f) * lightningFlash * (1.0f - uv.y * 0.55f);
                }
            } else if (isDusk) {
                bgCol *= 0.94f;
            } else {
                bgCol *= 0.97f;
            }
            float mistN1 = ValueNoise2D(float2(uv.x * 3.6f - timeSec * 0.042f + scrollX * 0.00016f, uv.y * 9.5f));
            float mistBand = smoothstep(0.46f, 0.68f, uv.y) * smoothstep(0.99f, 0.76f, uv.y);
            float mistAmt = smoothstep(0.56f, 0.88f, mistN1) * mistBand * (isBrightAlt ? 0.16f : (isNight ? 0.12f : 0.20f));
            float3 mistCol = isGoldenCitadel ? float3(0.99f, 0.94f, 0.82f)
                           : (isAuroraPeak ? float3(0.90f, 0.97f, 1.00f)
                           : (isSkyPalace ? float3(0.98f, 0.96f, 0.90f)
                           : (isSakuraDay ? float3(0.99f, 0.91f, 0.92f)
                           : (isJadeGorge ? float3(0.74f, 0.96f, 0.92f)
                           : (isBloodMoon ? float3(0.28f, 0.10f, 0.14f)
                           : (isNight ? float3(0.10f, 0.22f, 0.30f)
                           : (isDusk ? float3(0.96f, 0.56f, 0.38f)
                                     : float3(0.88f, 0.94f, 0.93f))))))));
            bgCol = lerp(bgCol, mistCol, mistAmt);
            if (!isBrightAlt) {
                float scan = 1.0f - (0.5f + 0.5f * sin(uv.y * uP4.y * 3.1415926f)) * 0.045f * cyberAmt;
                bgCol *= scan * (1.0f + audioBass * audioReact * 0.055f * cyberAmt);
            }
        } else {
            float2 sunCenter;
            if (isBloodMoon) {
                bgCol = lerp(float3(0.050f, 0.022f, 0.044f), float3(0.145f, 0.048f, 0.064f), smoothstep(0.0f, 1.0f, uv.y));
                sunCenter = float2(0.72f, 0.24f);
                float sunR = length((uv - sunCenter) * float2(aspect, 1.0f));
                bgCol = lerp(bgCol, float3(0.72f, 0.14f, 0.12f), exp(-sunR * 4.4f) * 0.42f);
                bgCol = lerp(bgCol, float3(0.94f, 0.20f, 0.14f), smoothstep(0.118f, 0.088f, sunR) * 0.78f);
                bgCol = lerp(bgCol, float3(1.00f, 0.62f, 0.40f), smoothstep(0.082f, 0.018f, sunR) * 0.48f);
            } else if (isNight) {
                bgCol = lerp(float3(0.035f, 0.055f, 0.105f), float3(0.095f, 0.125f, 0.185f), smoothstep(0.0f, 1.0f, uv.y));
                if (lightningFlash > 0.001f) {
                    bgCol += float3(0.14f, 0.19f, 0.30f) * lightningFlash * (1.0f - uv.y * 0.65f);
                }
                sunCenter = float2(0.82f, 0.18f);
                float sunR = length((uv - sunCenter) * float2(aspect, 1.0f));
                bgCol = lerp(bgCol, float3(0.32f, 0.44f, 0.62f), exp(-sunR * 6.5f) * 0.28f);
                bgCol = lerp(bgCol, float3(0.68f, 0.78f, 0.90f), smoothstep(0.068f, 0.044f, sunR) * 0.68f);
                bgCol = lerp(bgCol, float3(0.90f, 0.95f, 1.0f), smoothstep(0.044f, 0.015f, sunR) * 0.38f);
            } else if (isDusk) {
                bgCol = lerp(float3(0.95f, 0.82f, 0.62f), float3(0.97f, 0.66f, 0.43f), smoothstep(0.0f, 0.65f, uv.y));
                bgCol = lerp(bgCol, float3(0.86f, 0.56f, 0.44f), smoothstep(0.58f, 1.0f, uv.y) * 0.50f);
                sunCenter = float2(0.76f, 0.34f);
                float sunR = length((uv - sunCenter) * float2(aspect, 1.0f));
                bgCol = lerp(bgCol, float3(0.99f, 0.62f, 0.32f), exp(-sunR * 3.8f) * 0.40f);
                bgCol = lerp(bgCol, float3(0.96f, 0.38f, 0.22f), smoothstep(0.135f, 0.068f, sunR) * 0.44f);
                bgCol = lerp(bgCol, float3(1.00f, 0.88f, 0.56f), smoothstep(0.088f, 0.015f, sunR) * 0.62f);
            } else {
                bgCol = lerp(float3(0.968f, 0.948f, 0.892f), float3(0.922f, 0.918f, 0.862f), smoothstep(0.0f, 1.0f, uv.y));
                bgCol = lerp(bgCol, float3(0.84f, 0.90f, 0.87f), smoothstep(0.42f, 1.0f, uv.y) * 0.24f);
                sunCenter = float2(0.80f, 0.20f);
                float sunR = length((uv - sunCenter) * float2(aspect, 1.0f));
                bgCol = lerp(bgCol, float3(0.93f, 0.48f, 0.38f), exp(-sunR * 5.8f) * 0.22f);
                bgCol = lerp(bgCol, float3(0.95f, 0.52f, 0.38f), smoothstep(0.084f, 0.044f, sunR) * 0.36f);
                bgCol = lerp(bgCol, float3(0.98f, 0.86f, 0.74f), smoothstep(0.056f, 0.012f, sunR) * 0.48f);
            }

            float clN1 = ValueNoise2D(float2(uv.x * 2.8f - timeSec * 0.022f + scrollX * 0.00009f, uv.y * 12.0f + 1.3f));
            float clN2 = ValueNoise2D(float2(uv.x * 5.4f - timeSec * 0.036f + scrollX * 0.00014f, uv.y * 18.0f + 5.9f));
            float cloudBand = smoothstep(0.08f, 0.20f, uv.y) * smoothstep(0.46f, 0.26f, uv.y);
            float cloudAmt = smoothstep(0.50f, 0.84f, clN1 * 0.65f + clN2 * 0.35f) * cloudBand * (isNight ? 0.18f : (isDusk ? 0.26f : 0.34f));
            float3 cloudCol = isBloodMoon ? float3(0.38f, 0.16f, 0.18f)
                            : (isNight ? float3(0.28f, 0.36f, 0.48f)
                            : (isDusk ? float3(0.99f, 0.84f, 0.64f)
                                      : float3(0.98f, 0.96f, 0.91f)));
            bgCol = lerp(bgCol, cloudCol, cloudAmt);

            float wx1 = uv.x * 4.4f + scrollX * 0.00010f + 0.4f;
            float k1a = 1.0f - abs(sin(wx1 * 1.18f + 0.35f));
            float k1b = 1.0f - abs(sin(wx1 * 2.41f - 0.80f));
            float ridge1 = 0.52f - 0.16f * (0.48f * k1a * k1a + 0.28f * k1b * k1b + 0.24f * (0.5f + 0.5f * sin(wx1 * 1.05f + 1.1f)));
            ridge1 -= (ValueNoise2D(float2(wx1 * 3.1f, 1.3f)) - 0.5f) * 0.032f;
            float m1 = smoothstep(ridge1 - 0.004f, ridge1 + 0.004f, uv.y);
            float m1Fade = exp(-max(0.0f, uv.y - ridge1) * 4.2f);
            float m1Rim = smoothstep(0.010f, 0.0f, abs(uv.y - ridge1));
            float3 r1Col = isBloodMoon ? lerp(float3(0.14f, 0.06f, 0.08f), float3(0.76f, 0.24f, 0.20f), m1Rim * 0.22f)
                         : (isNight ? lerp(float3(0.11f, 0.16f, 0.23f), float3(0.46f, 0.60f, 0.82f), m1Rim * (0.04f + lightningFlash * 0.78f))
                         : (isDusk ? lerp(float3(0.45f, 0.29f, 0.28f), float3(0.98f, 0.68f, 0.38f), m1Rim * 0.36f)
                                   : float3(0.66f, 0.79f, 0.76f)));
            bgCol = lerp(bgCol, r1Col, m1 * (isNight ? 0.76f : (m1Fade * (isDusk ? 0.74f : 0.58f))));

            float wx2 = uv.x * 5.2f + scrollX * 0.00024f + 2.7f;
            float k2a = 1.0f - abs(sin(wx2 * 1.08f - 0.55f));
            float k2b = 1.0f - abs(sin(wx2 * 2.27f + 1.10f));
            float ridge2 = 0.65f - 0.145f * (0.46f * k2a * k2a + 0.30f * k2b * k2b + 0.24f * (0.5f + 0.5f * cos(wx2 * 1.62f + 0.6f)));
            ridge2 -= (ValueNoise2D(float2(wx2 * 3.4f, 4.1f)) - 0.5f) * 0.028f;
            float m2 = smoothstep(ridge2 - 0.004f, ridge2 + 0.004f, uv.y);
            float m2Fade = exp(-max(0.0f, uv.y - ridge2) * 4.5f);
            float m2Crest = smoothstep(0.010f, 0.0f, abs(uv.y - ridge2));
            float3 r2Col = isBloodMoon ? lerp(float3(0.10f, 0.045f, 0.065f), float3(0.66f, 0.20f, 0.18f), m2Crest * 0.24f)
                         : (isNight ? lerp(float3(0.070f, 0.105f, 0.160f), float3(0.44f, 0.58f, 0.84f), m2Crest * (0.05f + lightningFlash * 0.72f))
                         : (isDusk ? lerp(float3(0.28f, 0.18f, 0.20f), float3(0.94f, 0.56f, 0.30f), m2Crest * 0.42f)
                                   : lerp(float3(0.48f, 0.63f, 0.60f), float3(0.25f, 0.36f, 0.34f), m2Crest * 0.28f)));
            bgCol = lerp(bgCol, r2Col, m2 * (isNight ? 0.84f : (m2Fade * (isDusk ? 0.82f : 0.68f))));

            float wx3 = uv.x * 6.0f + scrollX * 0.00046f + 5.1f;
            float k3a = 1.0f - abs(sin(wx3 * 1.12f + 0.90f));
            float k3b = 1.0f - abs(sin(wx3 * 2.53f - 0.45f));
            float ridge3 = 0.79f - 0.115f * (0.44f * k3a * k3a + 0.32f * k3b * k3b + 0.24f * (0.5f + 0.5f * sin(wx3 * 1.95f + 0.4f)));
            ridge3 -= (ValueNoise2D(float2(wx3 * 3.8f, 8.7f)) - 0.5f) * 0.024f;
            float m3 = smoothstep(ridge3 - 0.003f, ridge3 + 0.003f, uv.y);
            float m3Fade = exp(-max(0.0f, uv.y - ridge3) * 5.0f);
            float m3Crest = smoothstep(0.008f, 0.0f, abs(uv.y - ridge3));
            float3 r3Col = isBloodMoon ? lerp(float3(0.060f, 0.028f, 0.042f), float3(0.56f, 0.16f, 0.14f), m3Crest * 0.20f)
                         : (isNight ? lerp(float3(0.036f, 0.060f, 0.100f), float3(0.38f, 0.52f, 0.76f), m3Crest * (0.04f + lightningFlash * 0.64f))
                         : (isDusk ? lerp(float3(0.16f, 0.11f, 0.13f), float3(0.76f, 0.40f, 0.24f), m3Crest * 0.40f)
                                   : lerp(float3(0.34f, 0.45f, 0.43f), float3(0.14f, 0.19f, 0.18f), m3Crest * 0.44f)));
            bgCol = lerp(bgCol, r3Col, m3 * (isNight ? 0.88f : (m3Fade * (isDusk ? 0.86f : 0.74f))));

            float mistN1 = ValueNoise2D(float2(uv.x * 3.6f - timeSec * 0.045f + scrollX * 0.00018f, uv.y * 9.5f));
            float mistN2 = ValueNoise2D(float2(uv.x * 6.8f - timeSec * 0.072f + scrollX * 0.00032f, uv.y * 14.0f + 3.7f));
            float mistBand = smoothstep(0.38f, 0.58f, uv.y) * smoothstep(0.98f, 0.74f, uv.y);
            float mistAmt = smoothstep(0.48f, 0.82f, mistN1 * 0.62f + mistN2 * 0.38f) * mistBand * (isNight ? 0.26f : 0.50f);
            float3 mistCol = isBloodMoon ? float3(0.34f, 0.14f, 0.16f)
                           : (isNight ? float3(0.24f, 0.32f, 0.42f)
                           : (isDusk ? float3(0.98f, 0.76f, 0.58f)
                                     : float3(0.968f, 0.948f, 0.892f)));
            bgCol = lerp(bgCol, mistCol, mistAmt) * paperFiber;
        }
)";
    constexpr const char* kHlslPostSrcD = R"(
        // 2. Exact foreground coverage & un-premultiplied sprite color against Xuan clear key
        float fgAlpha = saturate(gScene.Sample(gLinear, sampleUv).a);
        float3 skyClear = float3(0.955f, 0.945f, 0.905f);
        float3 rawFg = (fgAlpha > 0.02f) ? saturate((col - skyClear * (1.0f - fgAlpha)) / max(fgAlpha, 0.02f)) : col;

        float redExcess = rawFg.r - max(rawFg.g, rawFg.b);
        float goldExcess = (rawFg.r >= rawFg.g * 0.88f) ? (min(rawFg.r, rawFg.g) - rawFg.b) : 0.0f;
        float cyanExcess = saturate(min(rawFg.g, rawFg.b) - rawFg.r);
        float magExcess = saturate(min(rawFg.r, rawFg.b) - rawFg.g);
        float greenExcess = saturate(rawFg.g - max(rawFg.r, rawFg.b));
        float cinnabarMask = smoothstep(0.14f, 0.38f, redExcess);
        float goldMask = smoothstep(0.28f, 0.58f, goldExcess) * (1.0f - cinnabarMask * 0.65f);
        float cyanMask = smoothstep(0.18f, 0.44f, cyanExcess) * cyberAmt;
        float magMask = smoothstep(0.18f, 0.44f, magExcess) * cyberAmt;
        float emeraldMask = smoothstep(0.24f, 0.48f, greenExcess) * cyberAmt;
        float accentKeep = saturate(cinnabarMask + cyanMask + magMask + emeraldMask);
        float celadonExcess = saturate(((rawFg.g + rawFg.b) * 0.5f - rawFg.r) * 2.6f);
        float inkLum = dot(rawFg, float3(0.299f, 0.587f, 0.114f));
        float washT = pow(saturate((inkLum - 0.04f) / 0.88f), 0.68f);

        // Camera-locked world-space Song ax-cut rock wash granulation & dry-brush feibai
        float2 wUv = uv * float2(aspect, 1.0f) + float2(uP7.x, uP7.y) * 0.0022f;
        float2 slantUv = float2(wUv.x + wUv.y * 0.42f, wUv.y * 1.9f);
        float rockBroad = ValueNoise2D(wUv * float2(10.0f, 18.0f));
        float rockAx    = ValueNoise2D(slantUv * float2(26.0f, 52.0f));
        float rockFine  = ValueNoise2D(wUv * float2(72.0f, 20.0f));
        float rockGrain = rockBroad * 0.42f + rockAx * 0.36f + rockFine * 0.22f;
        float midDarkBand = smoothstep(0.10f, 0.28f, washT) * smoothstep(0.84f, 0.42f, washT);
        washT = saturate(washT + (rockGrain - 0.5f) * 0.28f * midDarkBand * (1.0f - accentKeep));

        // Charred-ink contours + wet halo bleed (computed on flat-sky foreground gScene -> zero sky noise)
        float edgeTight = ComputeSobelEdge(sampleUv, uP4.zw * 1.10f);
        float edgeBleed = ComputeSobelEdge(sampleUv, uP4.zw * 2.25f);
        float brushPressure = 0.74f + 0.52f * ValueNoise2D(sampleUv * float2(30.0f, 22.0f));
        float inkLine = smoothstep(0.26f, 0.70f, edgeTight * brushPressure);
        float inkHalo = smoothstep(0.26f, 0.88f, edgeBleed) * 0.22f;

        // Dry-brush flying white (feibai) anchored to stone cliffs in world space
        float bristle = ValueNoise2D(wUv * float2(96.0f, 18.0f));
        float bristle2 = ValueNoise2D(wUv * float2(30.0f, 88.0f));
        float feibai = smoothstep(0.60f, 0.85f, bristle * 0.72f + bristle2 * 0.28f) * saturate(midDarkBand * 0.85f + inkLine * 0.45f) * (1.0f - accentKeep);

        float3 pineSoot = isCrystalCavern ? float3(0.09f, 0.07f, 0.16f)
                        : (isGoldenCitadel ? float3(0.16f, 0.12f, 0.09f)
                        : (isAuroraPeak ? float3(0.11f, 0.17f, 0.25f)
                        : (isSkyPalace ? float3(0.14f, 0.17f, 0.23f)
                        : (isSakuraDay ? float3(0.18f, 0.12f, 0.14f)
                        : (isJadeGorge ? float3(0.06f, 0.15f, 0.17f)
                        : (isBloodMoon ? float3(0.06f, 0.035f, 0.045f)
                        : (isNight ? float3(0.04f, 0.05f, 0.07f)
                        : (isDusk ? lerp(float3(0.11f, 0.075f, 0.08f), float3(0.05f, 0.032f, 0.052f), cyberAmt)
                                  : lerp(float3(0.085f, 0.088f, 0.082f), float3(0.042f, 0.072f, 0.082f), cyberAmt)))))))));
        float3 stoneMid = isCrystalCavern ? (float3(0.28f, 0.22f, 0.44f) * paperFiber)
                        : (isGoldenCitadel ? (float3(0.76f, 0.67f, 0.52f) * paperFiber)
                        : (isAuroraPeak ? (float3(0.60f, 0.72f, 0.82f) * paperFiber)
                        : (isSkyPalace ? (float3(0.64f, 0.68f, 0.74f) * paperFiber)
                        : (isSakuraDay ? (float3(0.62f, 0.52f, 0.50f) * paperFiber)
                        : (isJadeGorge ? (float3(0.18f, 0.48f, 0.46f) * paperFiber)
                        : (isBloodMoon ? (lerp(float3(0.22f, 0.14f, 0.17f), float3(0.34f, 0.18f, 0.20f), celadonExcess * 0.5f) * paperFiber)
                        : (isNight ? (lerp(float3(0.16f, 0.21f, 0.26f), float3(0.22f, 0.30f, 0.36f), celadonExcess * 0.6f) * paperFiber)
                        : (isDusk ? (lerp(lerp(float3(0.42f, 0.27f, 0.22f), float3(0.58f, 0.40f, 0.26f), celadonExcess * 0.5f),
                                          float3(0.17f, 0.11f, 0.15f), cyberAmt) * paperFiber)
                                  : (lerp(lerp(float3(0.38f, 0.41f, 0.39f), float3(0.50f, 0.64f, 0.60f), celadonExcess * 0.82f),
                                          float3(0.13f, 0.21f, 0.23f), cyberAmt) * paperFiber)))))))));
        float3 stoneLite = isCrystalCavern ? (float3(0.56f, 0.46f, 0.74f) * paperFiber)
                         : (isGoldenCitadel ? (float3(0.95f, 0.91f, 0.80f) * paperFiber)
                         : (isAuroraPeak ? (float3(0.89f, 0.94f, 0.98f) * paperFiber)
                         : (isSkyPalace ? (float3(0.93f, 0.92f, 0.88f) * paperFiber)
                         : (isSakuraDay ? (float3(0.92f, 0.86f, 0.82f) * paperFiber)
                         : (isJadeGorge ? (float3(0.56f, 0.86f, 0.82f) * paperFiber)
                         : (isBloodMoon ? (float3(0.42f, 0.28f, 0.29f) * paperFiber)
                         : (isNight ? (float3(0.34f, 0.42f, 0.48f) * paperFiber)
                         : (isDusk ? (lerp(float3(0.84f, 0.68f, 0.48f), float3(0.30f, 0.19f, 0.24f), cyberAmt) * paperFiber)
                                   : (lerp(float3(0.84f, 0.85f, 0.80f), float3(0.25f, 0.35f, 0.36f), cyberAmt) * paperFiber)))))))));
        float3 fgCol = lerp(pineSoot, stoneMid, smoothstep(0.06f, 0.34f, washT));
        fgCol = lerp(fgCol, stoneLite, smoothstep(0.34f, 0.82f, washT));
        float3 paperCap = isCrystalCavern ? (float3(0.84f, 0.72f, 0.96f) * paperFiber)
                        : (isGoldenCitadel ? (float3(0.99f, 0.97f, 0.90f) * paperFiber)
                        : (isAuroraPeak ? (float3(0.96f, 0.99f, 1.00f) * paperFiber)
                        : (isSkyPalace ? (float3(0.98f, 0.96f, 0.91f) * paperFiber)
                        : (isSakuraDay ? (float3(0.98f, 0.94f, 0.90f) * paperFiber)
                        : (isJadeGorge ? (float3(0.82f, 0.96f, 0.94f) * paperFiber)
                        : lerp(xuanPaper, isDusk ? (float3(0.38f, 0.24f, 0.28f) * paperFiber) : (float3(0.34f, 0.44f, 0.44f) * paperFiber), cyberAmt * (isNight ? 0.0f : 1.0f)))))));
        fgCol = lerp(fgCol, paperCap, smoothstep(0.82f, 1.0f, washT));

        fgCol = lerp(fgCol, xuanPaper * (isNight ? 1.15f : 1.02f), feibai * (isBrightAlt ? 0.14f : (isNight ? 0.28f : lerp(0.62f, 0.16f, cyberAmt))));
        fgCol = lerp(fgCol, isNight ? float3(0.02f, 0.03f, 0.05f) : float3(0.065f, 0.068f, 0.064f), saturate(inkLine * 0.82f + inkHalo * 0.20f));
        float3 holoRimCol = isCrystalCavern ? float3(0.92f, 0.44f, 1.00f)
                          : (isGoldenCitadel ? float3(1.00f, 0.80f, 0.28f)
                          : (isAuroraPeak ? float3(0.32f, 0.94f, 1.00f)
                          : (isSkyPalace ? float3(1.0f, 0.82f, 0.34f)
                          : (isSakuraDay ? float3(0.98f, 0.46f, 0.60f)
                          : (isJadeGorge ? float3(0.30f, 1.0f, 0.78f)
                          : (isBloodMoon ? float3(0.98f, 0.18f, 0.34f)
                          : (isDusk ? float3(1.0f, 0.28f, 0.56f) : float3(0.12f, 0.94f, 1.0f))))))));
        fgCol += holoRimCol * (inkLine * cyberAmt * 0.12f);

        // Vivid Cinnabar Vermilion, Antique Gold-Leaf & Cyber-Ink HDR Neon preservation
        float3 cinBase = float3(0.92f, 0.19f, 0.11f) * (isNight ? (0.82f + 0.52f * saturate(rawFg.r)) : (0.58f + 0.48f * saturate(rawFg.r))) * (isNight ? 1.0f : paperFiber);
        cinBase = lerp(cinBase, float3(0.46f, 0.07f, 0.05f), inkLine * 0.48f);
        fgCol = lerp(fgCol, cinBase, cinnabarMask);

        float3 goldLeaf = float3(0.98f, 0.78f, 0.32f) * (isNight ? 1.12f : paperFiber);
        fgCol = lerp(fgCol, goldLeaf, goldMask * (isNight ? 0.90f : 0.78f));

        float3 neonCyan = float3(0.10f, 0.96f, 1.0f) * (0.95f + 0.45f * saturate(rawFg.b));
        float3 neonMag  = float3(1.0f, 0.16f, 0.62f) * (0.95f + 0.45f * saturate(rawFg.r));
        fgCol = lerp(fgCol, neonCyan, cyanMask * 0.92f);
        fgCol = lerp(fgCol, neonMag,  magMask * 0.92f);
        float3 neonEmerald = float3(0.14f, 0.92f, 0.34f) * (0.86f + 0.36f * saturate(rawFg.g));
        fgCol = lerp(fgCol, neonEmerald, emeraldMask * 0.92f);

        // Composite foreground onto shader Shan-Shui scroll + soft exterior silhouette ink bleed
        float3 composed = lerp(bgCol, fgCol, fgAlpha);
        float silHalo = (1.0f - fgAlpha) * smoothstep(0.24f, 0.82f, edgeBleed) * 0.22f;
        composed = lerp(composed, (isNight ? float3(0.03f, 0.05f, 0.08f) : float3(0.14f, 0.15f, 0.14f)) * paperFiber, silHalo);
)";
    constexpr const char* kHlslPostSrcE = R"(
        // Subtle atmospheric volumetric light shafts (open-sky outdoor moods) & cool abyssal under-mist (dark moods)
        if (hasInkBg > 0.5f) {
            float skyOpen = (1.0f - fgAlpha * 0.72f);
            if (isBrightAlt && !isCrystalCavern) {
                float rayCoord = (uv.x * 1.15f - uv.y * 0.62f) * 6.5f + scrollX * 0.00018f;
                float rayWave = 0.55f * sin(rayCoord + timeSec * 0.22f) + 0.45f * sin(rayCoord * 2.13f - timeSec * 0.15f + 1.4f);
                float rayBeam = smoothstep(0.35f, 0.92f, rayWave) * smoothstep(0.88f, 0.06f, uv.y) * skyOpen;
                float3 rayTint = isGoldenCitadel ? float3(1.00f, 0.88f, 0.56f)
                               : (isSakuraDay    ? float3(1.00f, 0.86f, 0.90f)
                               : (isAuroraPeak   ? float3(0.54f, 0.96f, 1.00f)
                               : (isJadeGorge    ? float3(0.76f, 1.00f, 0.90f)
                                                 : float3(1.00f, 0.96f, 0.86f))));
                composed += rayTint * (rayBeam * 0.058f);
            } else if (isNight || isBloodMoon || isCrystalCavern) {
                float lowFog = smoothstep(0.72f, 1.00f, uv.y) * skyOpen;
                float fogN = ValueNoise2D(float2(uv.x * 5.2f + timeSec * 0.06f + scrollX * 0.00022f, uv.y * 8.0f));
                float3 fogCol = isBloodMoon ? float3(0.46f, 0.08f, 0.14f)
                              : (isCrystalCavern ? float3(0.32f, 0.16f, 0.52f)
                                                 : float3(0.06f, 0.24f, 0.34f));
                composed += fogCol * (lowFog * (0.045f + 0.040f * fogN));
            }
        }

        // Katana ZERO Chronos-Dash chromatic cyan/magenta exterior silhouette fringe (zero interior cliff flash)
        if (cyberAmt > 0.5f && dashFlash > 0.001f) {
            float dashSplit = dashFlash * 0.0028f;
            float aL = saturate(gScene.Sample(gLinear, saturate(sampleUv - float2(dashSplit, 0.0f))).a);
            float aR = saturate(gScene.Sample(gLinear, saturate(sampleUv + float2(dashSplit, 0.0f))).a);
            float extMask = 1.0f - fgAlpha;
            float fringeL = saturate(aL - fgAlpha) * extMask;
            float fringeR = saturate(aR - fgAlpha) * extMask;
            composed += float3(0.08f, 0.95f, 1.0f) * (fringeL * dashFlash * 0.42f);
            composed += float3(1.0f, 0.16f, 0.64f) * (fringeR * dashFlash * 0.42f);
        }

        // Multi-mood 16-light volumetric illumination & atmospheric haze across all Cyber-Ink moods
        if (lightCount > 0) {
            float3 lightAcc = float3(0.0f, 0.0f, 0.0f);
            float3 hazeAcc = float3(0.0f, 0.0f, 0.0f);
            [loop]
            for (int li = 0; li < lightCount && li < 16; ++li) {
                float2 lpos = uLights[li].posRadInt.xy;
                float lrad = max(0.02f, uLights[li].posRadInt.z);
                float lint = uLights[li].posRadInt.w;
                float3 lcol = uLights[li].colPad.xyz;
                float d = length((sampleUv - lpos) * float2(aspect, 1.0f));
                if (d < lrad) {
                    float t = saturate(1.0f - d / lrad);
                    float att = t * t * (0.35f + 0.65f * t) * lint;
                    lightAcc += lcol * att;
                    hazeAcc += lcol * (t * t * t * lint);
                }
            }
            if (isNight) {
                float3 nightAmb = float3(0.44f, 0.50f, 0.64f);
                if (lightningFlash > 0.001f) {
                    nightAmb = lerp(nightAmb, float3(0.76f, 0.84f, 1.02f), saturate(lightningFlash * 0.90f));
                }
                composed = composed * min(nightAmb + lightAcc * 0.88f, float3(1.38f, 1.38f, 1.38f)) + hazeAcc * 0.095f;
                if (lightningFlash > 0.001f) {
                    composed += float3(0.10f, 0.14f, 0.24f) * lightningFlash * (1.0f - uv.y * 0.55f);
                }
            } else if (isBloodMoon) {
                float3 bmAmb = float3(0.74f, 0.66f, 0.70f);
                composed = composed * min(bmAmb + lightAcc * 0.52f, float3(1.24f, 1.22f, 1.24f)) + hazeAcc * 0.068f;
            } else if (isCrystalCavern) {
                float3 ccAmb = float3(0.74f, 0.68f, 0.82f);
                composed = composed * min(ccAmb + lightAcc * 0.54f, float3(1.24f, 1.22f, 1.28f)) + hazeAcc * 0.072f;
            } else if (isDusk) {
                float3 duskAmb = float3(0.88f, 0.84f, 0.85f);
                composed = composed * min(duskAmb + lightAcc * 0.30f, float3(1.14f, 1.12f, 1.12f)) + hazeAcc * 0.042f;
            } else {
                // Bright Daylight, Dawn, Jade Gorge & Palace moods: prevent white blowout around Bosses/projectiles!
                float dayScale = (isAuroraPeak || isSkyPalace || isJadeGorge) ? 0.32f : 0.65f;
                composed = composed * min(float3(1.0f, 1.0f, 1.0f) + lightAcc * (0.05f * dayScale), float3(1.06f, 1.06f, 1.06f)) + hazeAcc * (0.020f * dayScale);
            }
        } else if (isNight) {
            float3 nightAmb = float3(0.42f, 0.48f, 0.62f);
            if (lightningFlash > 0.001f) {
                nightAmb = lerp(nightAmb, float3(0.76f, 0.84f, 1.02f), saturate(lightningFlash * 0.90f));
            }
            composed *= nightAmb;
        }

        // Restrained ACES Filmic tone mapping + per-mood shadow/highlight split-toning for indie-AAA depth
        {
            float3 x = max(composed, 0.0f) * 1.06f;
            float3 aces = saturate((x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f));
            float filmMix = isBrightAlt ? 0.34f : 0.44f;
            composed = lerp(composed, aces, filmMix);

            float lumF = dot(composed, float3(0.299f, 0.587f, 0.114f));
            float shMask = saturate((0.36f - lumF) / 0.36f);
            float hiMask = saturate((lumF - 0.56f) / 0.44f);
            float3 shTint = isCrystalCavern ? float3(0.025f, 0.008f, 0.048f)
                          : (isBloodMoon    ? float3(0.036f, 0.006f, 0.016f)
                          : (isNight        ? float3(0.008f, 0.018f, 0.038f)
                          : (isJadeGorge    ? float3(0.006f, 0.026f, 0.026f)
                          : (isDusk         ? float3(0.026f, 0.010f, 0.022f)
                          : (isAuroraPeak   ? float3(0.008f, 0.022f, 0.036f)
                                            : float3(0.012f, 0.016f, 0.018f))))));
            float3 hiTint = isGoldenCitadel ? float3(0.034f, 0.022f, 0.004f)
                          : (isSkyPalace    ? float3(0.024f, 0.020f, 0.010f)
                          : (isSakuraDay    ? float3(0.028f, 0.012f, 0.016f)
                          : (isDusk         ? float3(0.032f, 0.016f, 0.008f)
                          : (isAuroraPeak   ? float3(0.008f, 0.026f, 0.034f)
                                            : float3(0.018f, 0.020f, 0.014f)))));
            composed = saturate(composed + shTint * shMask * 0.72f + hiTint * hiMask * 0.58f);
        }

        // Organic Xuan scroll ink-bleed border vignette (steady, zero screen flicker on dash)
        float2 vcInk = uv * 2.0f - 1.0f;
        float edgeR = max(abs(vcInk.x), abs(vcInk.y));
        float borderNoise = ValueNoise2D(uv * float2(14.0f, 10.0f)) * 0.13f;
        float scrollEdge = smoothstep(0.79f, 1.06f, edgeR + borderNoise);
        float3 borderCol = isNight ? float3(0.02f, 0.03f, 0.05f) : (isDusk ? float3(0.24f, 0.12f, 0.10f) : float3(0.22f, 0.25f, 0.24f));
        col = lerp(composed, borderCol * paperFiber, scrollEdge * 0.28f);
    }

    // 7. Vignette only during slow-mo, CRT, Noir, Synthwave, or Sketch (zero darkening in default HD / dark mode)
    float vig = vigBase + slowMo * 0.22f;
    if (retroMode == 1) vig += 0.10f;
    else if (retroMode == 3) vig += 0.08f;
    else if (retroMode == 5) vig += 0.08f;
    else if (retroMode == 6) vig += 0.05f;
    if (vig > 0.001f) {
        float2 vc = uv * 2.0f - 1.0f;
        float vd = dot(vc, vc);
        col *= saturate(1.0f - vd * vig * 0.42f);
    }

    if (outsideCrt) {
        col = float3(0.01f, 0.01f, 0.02f);
    }
    return float4(saturate(col), 1.0f);
}
)";

    // Wave R1: Cyber-Ink 2-Stage HDR Frame Graph Shaders (PS_InkResolve, PS_LightingAndSSR, PS_FinalTonemap)
    constexpr const char* kHlslPostSrcF = R"(
float4 PS_InkResolve(FSPosUV i) : SV_TARGET {
    float timeSec = uP0.x;
    float aspect = max(0.5f, uP0.y);
    float lightningFlash = saturate(uP5.x);
    float audioBass = saturate(uP6.x);
    float audioReact = max(0.0f, uP6.w);
    float scrollX = uP7.x;
    float inkMood = uP7.z;
    float dashFlash = saturate(uP7.w);
    float hasInkBg = uP8.x;
    float cyberAmt = saturate(uP8.y);
    float2 uv = i.uv;

    bool isDusk              = (inkMood >= 0.5f  && inkMood < 1.5f);
    bool isNight             = (inkMood >= 1.5f  && inkMood < 3.5f);
    bool isBloodMoon         = (inkMood >= 2.5f  && inkMood < 3.5f);
    bool isSkyPalace         = (inkMood >= 3.5f  && inkMood < 4.5f);
    bool isSakuraDay         = (inkMood >= 4.5f  && inkMood < 5.5f);
    bool isJadeGorge         = (inkMood >= 5.5f  && inkMood < 6.5f);
    bool isAuroraPeak        = (inkMood >= 6.5f  && inkMood < 7.5f);
    bool isGoldenCitadel     = (inkMood >= 7.5f  && inkMood < 8.5f);
    bool isCrystalCavern     = (inkMood >= 8.5f  && inkMood < 9.5f);
    bool isBambooMist        = (inkMood >= 9.5f  && inkMood < 10.5f);
    bool isSunkenShrine      = (inkMood >= 10.5f && inkMood < 11.5f);
    bool isVolcanicForge     = (inkMood >= 11.5f && inkMood < 12.5f);
    bool isAstralObservatory = (inkMood >= 12.5f);
    bool isBrightAlt         = (inkMood >= 3.5f);

    float fH = ValueNoise2D(uv * float2(18.0f, 160.0f));
    float fD = ValueNoise2D((uv.xy + float2(uv.y * 0.35f, -uv.x * 0.25f)) * float2(60.0f, 18.0f));
    float fTooth = ValueNoise2D(uv * float2(240.0f, 160.0f));
    float paperFiber = 0.968f + (fH * 0.42f + fD * 0.28f + fTooth * 0.30f) * 0.064f;
    float3 xuanPaper = isBloodMoon ? (float3(0.40f, 0.29f, 0.30f) * paperFiber)
                     : (isNight ? (float3(0.32f, 0.39f, 0.46f) * paperFiber)
                     : (isDusk ? (float3(0.97f, 0.88f, 0.72f) * paperFiber)
                               : (float3(0.960f, 0.942f, 0.888f) * paperFiber)));

    float3 bgCol;
    if (hasInkBg > 0.5f) {
        float2 bgUv;
        if (isBloodMoon) {
            float offX = clamp((scrollX - 5000.0f) * 0.00012f, -0.04f, 0.04f);
            bgUv = float2(clamp(0.5f + (uv.x - 0.5f) * 0.90f + offX, 0.015f, 0.985f),
                          clamp(0.5f + (uv.y - 0.5f) * 0.94f, 0.015f, 0.985f));
        } else {
            float panRate = isAstralObservatory ? 0.000048f
                          : (isVolcanicForge    ? 0.000058f
                          : (isSunkenShrine     ? 0.000055f
                          : (isBambooMist       ? 0.000068f
                          : (isCrystalCavern    ? 0.000038f
                          : (isGoldenCitadel    ? 0.000019f
                          : (isAuroraPeak       ? 0.000025f
                          : (isBrightAlt        ? 0.000072f : 0.000115f)))))));
            float panX = clamp((scrollX - 4860.0f) * panRate, 0.0f, 0.21f);
            bgUv = float2(clamp(uv.x * 0.78f + panX + 0.005f, 0.005f, 0.995f),
                          clamp(0.5f + (uv.y - 0.5f) * 0.94f, 0.01f, 0.99f));
        }
        bgCol = gInkBg.Sample(gLinear, bgUv).rgb;
        bgCol *= lerp(1.0f, paperFiber, isBrightAlt ? 0.16f : 0.48f);
        if (!isBrightAlt) {
            if (isBloodMoon) bgCol *= 0.90f;
            else if (isNight) {
                bgCol *= 0.88f;
                if (lightningFlash > 0.001f) bgCol += float3(0.14f, 0.22f, 0.34f) * lightningFlash * (1.0f - uv.y * 0.55f);
            } else if (isDusk) bgCol *= 0.94f;
            else bgCol *= 0.97f;
        }
        float mistN1 = ValueNoise2D(float2(uv.x * 3.6f - timeSec * 0.042f + scrollX * 0.00016f, uv.y * 9.5f));
        float mistBand = smoothstep(0.46f, 0.68f, uv.y) * smoothstep(0.99f, 0.76f, uv.y);
        float mistAmt = smoothstep(0.56f, 0.88f, mistN1) * mistBand * (isBambooMist ? 0.19f : (isBrightAlt ? 0.15f : (isNight ? 0.12f : 0.20f)));
        float3 mistCol = isAstralObservatory ? float3(0.24f, 0.22f, 0.46f)
                       : (isVolcanicForge    ? float3(0.44f, 0.15f, 0.06f)
                       : (isSunkenShrine     ? float3(0.08f, 0.36f, 0.44f)
                       : (isBambooMist       ? float3(0.80f, 0.95f, 0.86f)
                       : (isGoldenCitadel    ? float3(0.99f, 0.94f, 0.82f)
                       : (isAuroraPeak       ? float3(0.90f, 0.97f, 1.00f)
                       : (isSkyPalace        ? float3(0.98f, 0.96f, 0.90f)
                       : (isSakuraDay        ? float3(0.99f, 0.91f, 0.92f)
                       : (isJadeGorge        ? float3(0.74f, 0.96f, 0.92f)
                       : (isBloodMoon        ? float3(0.28f, 0.10f, 0.14f)
                       : (isNight            ? float3(0.10f, 0.22f, 0.30f)
                       : (isDusk             ? float3(0.96f, 0.56f, 0.38f)
                                             : float3(0.88f, 0.94f, 0.93f))))))))))));
        bgCol = lerp(bgCol, mistCol, mistAmt);
        if (!isBrightAlt) {
            float scan = 1.0f - (0.5f + 0.5f * sin(uv.y * uP4.y * 3.1415926f)) * 0.038f * cyberAmt;
            bgCol *= scan * (1.0f + audioBass * audioReact * 0.050f * cyberAmt);
        }
    } else {
        bgCol = isAstralObservatory ? float3(0.08f, 0.09f, 0.20f)
              : (isVolcanicForge    ? float3(0.14f, 0.06f, 0.05f)
              : (isSunkenShrine     ? float3(0.05f, 0.18f, 0.24f)
              : (isBambooMist       ? float3(0.78f, 0.90f, 0.83f)
                                    : (xuanPaper * (isNight ? 0.22f : 0.92f)))));
    }

    float4 scSample = gScene.Sample(gLinear, uv);
    float fgAlpha = saturate(scSample.a);
    float3 col = scSample.rgb;
    // Preserve HDR emissives (>1.0) drawn in Pass 1 (lasers, additive particles)
    float3 hdrExcess = max(col - 1.0f, 0.0f);
    float3 skyClear = float3(0.955f, 0.945f, 0.905f);
    float3 rawFg = (fgAlpha > 0.02f) ? saturate((min(col, 1.0f) - skyClear * (1.0f - fgAlpha)) / max(fgAlpha, 0.02f)) : min(col, 1.0f);

    float redExcess = rawFg.r - max(rawFg.g, rawFg.b);
    float goldExcess = (rawFg.r >= rawFg.g * 0.88f) ? (min(rawFg.r, rawFg.g) - rawFg.b) : 0.0f;
    float cyanExcess = saturate(min(rawFg.g, rawFg.b) - rawFg.r);
    float magExcess = saturate(min(rawFg.r, rawFg.b) - rawFg.g);
    float greenExcess = saturate(rawFg.g - max(rawFg.r, rawFg.b));
    float cinnabarMask = smoothstep(0.14f, 0.38f, redExcess);
    float goldMask = smoothstep(0.28f, 0.58f, goldExcess) * (1.0f - cinnabarMask * 0.65f);
    float cyanMask = smoothstep(0.18f, 0.44f, cyanExcess) * cyberAmt;
    float magMask = smoothstep(0.18f, 0.44f, magExcess) * cyberAmt;
    float emeraldMask = smoothstep(0.24f, 0.48f, greenExcess) * cyberAmt;
    float accentKeep = saturate(cinnabarMask + cyanMask + magMask + emeraldMask);
    float celadonExcess = saturate(((rawFg.g + rawFg.b) * 0.5f - rawFg.r) * 2.6f);
    float inkLum = dot(rawFg, float3(0.299f, 0.587f, 0.114f));
    float washT = pow(saturate((inkLum - 0.04f) / 0.88f), 0.68f);

    float2 wUv = uv * float2(aspect, 1.0f) + float2(uP7.x, uP7.y) * 0.0022f;
    float2 slantUv = float2(wUv.x + wUv.y * 0.42f, wUv.y * 1.9f);
    float rockGrain = ValueNoise2D(wUv * float2(10.0f, 18.0f)) * 0.42f +
                      ValueNoise2D(slantUv * float2(26.0f, 52.0f)) * 0.36f +
                      ValueNoise2D(wUv * float2(72.0f, 20.0f)) * 0.22f;
    float midDarkBand = smoothstep(0.10f, 0.28f, washT) * smoothstep(0.84f, 0.42f, washT);
    washT = saturate(washT + (rockGrain - 0.5f) * 0.28f * midDarkBand * (1.0f - accentKeep));

    float edgeTight = ComputeSobelEdge(uv, uP4.zw * 1.10f);
    float edgeBleed = ComputeSobelEdge(uv, uP4.zw * 2.25f);
    float brushPressure = 0.74f + 0.52f * ValueNoise2D(uv * float2(30.0f, 22.0f));
    float inkLine = smoothstep(0.26f, 0.70f, edgeTight * brushPressure);
    float inkHalo = smoothstep(0.26f, 0.88f, edgeBleed) * 0.22f;

    float bristle = ValueNoise2D(wUv * float2(96.0f, 18.0f));
    float bristle2 = ValueNoise2D(wUv * float2(30.0f, 88.0f));
    float feibai = smoothstep(0.60f, 0.85f, bristle * 0.72f + bristle2 * 0.28f) * saturate(midDarkBand * 0.85f + inkLine * 0.45f) * (1.0f - accentKeep);
)";

    constexpr const char* kHlslPostSrcF2 = R"(
    float3 pineSoot = isAstralObservatory ? float3(0.055f, 0.065f, 0.145f)
                    : (isVolcanicForge    ? float3(0.065f, 0.042f, 0.046f)
                    : (isSunkenShrine     ? float3(0.035f, 0.095f, 0.145f)
                    : (isBambooMist       ? float3(0.060f, 0.140f, 0.130f)
                    : (isCrystalCavern    ? float3(0.09f, 0.07f, 0.16f)
                    : (isGoldenCitadel    ? float3(0.16f, 0.12f, 0.09f)
                    : (isAuroraPeak       ? float3(0.11f, 0.17f, 0.25f)
                    : (isSkyPalace        ? float3(0.14f, 0.17f, 0.23f)
                    : (isSakuraDay        ? float3(0.18f, 0.12f, 0.14f)
                    : (isJadeGorge        ? float3(0.06f, 0.15f, 0.17f)
                    : (isBloodMoon        ? float3(0.06f, 0.035f, 0.045f)
                    : (isNight            ? float3(0.04f, 0.05f, 0.07f)
                    : (isDusk             ? lerp(float3(0.11f, 0.075f, 0.08f), float3(0.05f, 0.032f, 0.052f), cyberAmt)
                                          : lerp(float3(0.085f, 0.088f, 0.082f), float3(0.042f, 0.072f, 0.082f), cyberAmt)))))))))))));
    float3 stoneMid = isAstralObservatory ? (float3(0.22f, 0.25f, 0.42f) * paperFiber)
                    : (isVolcanicForge    ? (float3(0.24f, 0.16f, 0.16f) * paperFiber)
                    : (isSunkenShrine     ? (float3(0.12f, 0.32f, 0.40f) * paperFiber)
                    : (isBambooMist       ? (float3(0.24f, 0.44f, 0.39f) * paperFiber)
                    : (isCrystalCavern    ? (float3(0.28f, 0.22f, 0.44f) * paperFiber)
                    : (isGoldenCitadel    ? (float3(0.76f, 0.67f, 0.52f) * paperFiber)
                    : (isAuroraPeak       ? (float3(0.60f, 0.72f, 0.82f) * paperFiber)
                    : (isSkyPalace        ? (float3(0.64f, 0.68f, 0.74f) * paperFiber)
                    : (isSakuraDay        ? (float3(0.62f, 0.52f, 0.50f) * paperFiber)
                    : (isJadeGorge        ? (float3(0.18f, 0.48f, 0.46f) * paperFiber)
                    : (isBloodMoon        ? (lerp(float3(0.22f, 0.14f, 0.17f), float3(0.34f, 0.18f, 0.20f), celadonExcess * 0.5f) * paperFiber)
                    : (isNight            ? (lerp(float3(0.16f, 0.21f, 0.26f), float3(0.22f, 0.30f, 0.36f), celadonExcess * 0.6f) * paperFiber)
                    : (isDusk             ? (lerp(lerp(float3(0.42f, 0.27f, 0.22f), float3(0.58f, 0.40f, 0.26f), celadonExcess * 0.5f),
                                                  float3(0.17f, 0.11f, 0.15f), cyberAmt) * paperFiber)
                                          : (lerp(lerp(float3(0.38f, 0.41f, 0.39f), float3(0.50f, 0.64f, 0.60f), celadonExcess * 0.82f),
                                                  float3(0.13f, 0.21f, 0.23f), cyberAmt) * paperFiber)))))))))))));
    float3 stoneLite = isAstralObservatory ? (float3(0.64f, 0.66f, 0.84f) * paperFiber)
                     : (isVolcanicForge    ? (float3(0.56f, 0.36f, 0.26f) * paperFiber)
                     : (isSunkenShrine     ? (float3(0.36f, 0.72f, 0.78f) * paperFiber)
                     : (isBambooMist       ? (float3(0.62f, 0.82f, 0.72f) * paperFiber)
                     : (isCrystalCavern    ? (float3(0.56f, 0.46f, 0.74f) * paperFiber)
                     : (isGoldenCitadel    ? (float3(0.95f, 0.91f, 0.80f) * paperFiber)
                     : (isAuroraPeak       ? (float3(0.89f, 0.94f, 0.98f) * paperFiber)
                     : (isSkyPalace        ? (float3(0.93f, 0.92f, 0.88f) * paperFiber)
                     : (isSakuraDay        ? (float3(0.92f, 0.86f, 0.82f) * paperFiber)
                     : (isJadeGorge        ? (float3(0.56f, 0.86f, 0.82f) * paperFiber)
                     : (isBloodMoon        ? (float3(0.42f, 0.28f, 0.29f) * paperFiber)
                     : (isNight            ? (float3(0.34f, 0.42f, 0.48f) * paperFiber)
                     : (isDusk             ? (lerp(float3(0.84f, 0.68f, 0.48f), float3(0.30f, 0.19f, 0.24f), cyberAmt) * paperFiber)
                                           : (lerp(float3(0.84f, 0.85f, 0.80f), float3(0.25f, 0.35f, 0.36f), cyberAmt) * paperFiber)))))))))))));
    float3 fgCol = lerp(pineSoot, stoneMid, smoothstep(0.06f, 0.34f, washT));
    fgCol = lerp(fgCol, stoneLite, smoothstep(0.34f, 0.82f, washT));
    float3 paperCap = isAstralObservatory ? (float3(0.96f, 0.91f, 0.78f) * paperFiber)
                    : (isVolcanicForge    ? (float3(0.95f, 0.72f, 0.44f) * paperFiber)
                    : (isSunkenShrine     ? (float3(0.72f, 0.95f, 0.96f) * paperFiber)
                    : (isBambooMist       ? (float3(0.88f, 0.96f, 0.88f) * paperFiber)
                    : (isCrystalCavern    ? (float3(0.84f, 0.72f, 0.96f) * paperFiber)
                    : (isGoldenCitadel    ? (float3(0.99f, 0.97f, 0.90f) * paperFiber)
                    : (isAuroraPeak       ? (float3(0.96f, 0.99f, 1.00f) * paperFiber)
                    : (isSkyPalace        ? (float3(0.98f, 0.96f, 0.91f) * paperFiber)
                    : (isSakuraDay        ? (float3(0.98f, 0.94f, 0.90f) * paperFiber)
                    : (isJadeGorge        ? (float3(0.82f, 0.96f, 0.94f) * paperFiber)
                    : lerp(xuanPaper, isDusk ? (float3(0.38f, 0.24f, 0.28f) * paperFiber) : (float3(0.34f, 0.44f, 0.44f) * paperFiber), cyberAmt * (isNight ? 0.0f : 1.0f)))))))))));
    fgCol = lerp(fgCol, paperCap, smoothstep(0.82f, 1.0f, washT));
    fgCol = lerp(fgCol, xuanPaper * (isNight ? 1.15f : 1.02f), feibai * (isBrightAlt ? 0.14f : (isNight ? 0.28f : lerp(0.62f, 0.16f, cyberAmt))));
    fgCol = lerp(fgCol, (isNight || isSunkenShrine || isVolcanicForge || isAstralObservatory) ? float3(0.02f, 0.03f, 0.05f) : float3(0.065f, 0.068f, 0.064f), saturate(inkLine * 0.82f + inkHalo * 0.20f));

    float3 holoRimCol = isAstralObservatory ? float3(0.92f, 0.78f, 0.44f)
                      : (isVolcanicForge    ? float3(1.00f, 0.48f, 0.14f)
                      : (isSunkenShrine     ? float3(0.16f, 0.96f, 1.00f)
                      : (isBambooMist       ? float3(0.42f, 0.98f, 0.70f)
                      : (isCrystalCavern    ? float3(0.92f, 0.44f, 1.00f)
                      : (isGoldenCitadel    ? float3(1.00f, 0.80f, 0.28f)
                      : (isAuroraPeak       ? float3(0.32f, 0.94f, 1.00f)
                      : (isSkyPalace        ? float3(1.0f, 0.82f, 0.34f)
                      : (isSakuraDay        ? float3(0.98f, 0.46f, 0.60f)
                      : (isJadeGorge        ? float3(0.30f, 1.0f, 0.78f)
                      : (isBloodMoon        ? float3(0.98f, 0.18f, 0.34f)
                      : (isDusk             ? float3(1.0f, 0.28f, 0.56f) : float3(0.12f, 0.94f, 1.0f))))))))))));
    fgCol += holoRimCol * (inkLine * cyberAmt * 0.12f);

    float3 cinBase = float3(0.92f, 0.19f, 0.11f) * (isNight ? (0.82f + 0.52f * saturate(rawFg.r)) : (0.58f + 0.48f * saturate(rawFg.r))) * (isNight ? 1.0f : paperFiber);
    cinBase = lerp(cinBase, float3(0.46f, 0.07f, 0.05f), inkLine * 0.48f);
    fgCol = lerp(fgCol, cinBase, cinnabarMask);
    float3 goldLeaf = float3(0.98f, 0.78f, 0.32f) * (isNight ? 1.12f : paperFiber);
    fgCol = lerp(fgCol, goldLeaf, goldMask * (isNight ? 0.90f : 0.78f));
    float3 neonCyan = float3(0.10f, 0.96f, 1.0f) * (0.95f + 0.45f * saturate(rawFg.b));
    float3 neonMag  = float3(1.0f, 0.16f, 0.62f) * (0.95f + 0.45f * saturate(rawFg.r));
    fgCol = lerp(fgCol, neonCyan, cyanMask * 0.92f);
    fgCol = lerp(fgCol, neonMag,  magMask * 0.92f);
    float3 neonEmerald = float3(0.14f, 0.92f, 0.34f) * (0.86f + 0.36f * saturate(rawFg.g));
    fgCol = lerp(fgCol, neonEmerald, emeraldMask * 0.92f);

    float3 composed = lerp(bgCol, fgCol, fgAlpha) + hdrExcess;
    float silHalo = (1.0f - fgAlpha) * smoothstep(0.24f, 0.82f, edgeBleed) * 0.22f;
    composed = lerp(composed, (isNight ? float3(0.03f, 0.05f, 0.08f) : float3(0.14f, 0.15f, 0.14f)) * paperFiber, silHalo);

    if (cyberAmt > 0.5f && dashFlash > 0.001f) {
        float dashSplit = dashFlash * 0.0028f;
        float aL = saturate(gScene.Sample(gLinear, saturate(uv - float2(dashSplit, 0.0f))).a);
        float aR = saturate(gScene.Sample(gLinear, saturate(uv + float2(dashSplit, 0.0f))).a);
        float extMask = 1.0f - fgAlpha;
        composed += float3(0.08f, 0.95f, 1.0f) * (saturate(aL - fgAlpha) * extMask * dashFlash * 0.45f);
        composed += float3(1.0f, 0.16f, 0.64f) * (saturate(aR - fgAlpha) * extMask * dashFlash * 0.45f);
    }
    return float4(max(composed, 0.0f), 1.0f);
}
)";

    constexpr const char* kHlslPostSrcG = R"(
float4 PS_LightingAndSSR(FSPosUV i) : SV_TARGET {
    float timeSec = uP0.x;
    float aspect = max(0.5f, uP0.y);
    float distStr = uP0.w;
    float slowMo = saturate(uP1.x);
    float shockProg = uP1.y;
    float shockStr = uP1.z;
    float2 shockCenter = uP2.xy;
    float3 shockTint = uP3.xyz;
    int lightCount = (int)(uP3.w + 0.5f);
    float lightningFlash = saturate(uP5.x);
    float globalHeatHaze = saturate(uP5.z);
    int heatZoneCount = (int)(uP5.w + 0.5f);
    float scrollX = uP7.x;
    float inkMood = uP7.z;

    int matFlags = (int)(uL1.w + 0.5f);
    bool hasStoneTex    = ((matFlags & 1) != 0);
    bool hasCausticTex  = ((matFlags & 2) != 0);
    bool hasCloudTex    = ((matFlags & 4) != 0);
    bool enableSsr      = ((matFlags & 8) != 0);
    bool enableCaustics = ((matFlags & 16) != 0);
    bool enableContactAO= ((matFlags & 32) != 0);
    bool hasWoodTex     = ((matFlags & 64) != 0);
    bool hasMetalTex    = ((matFlags & 128) != 0);

    bool isDusk              = (inkMood >= 0.5f  && inkMood < 1.5f);
    bool isNight             = (inkMood >= 1.5f  && inkMood < 3.5f);
    bool isBloodMoon         = (inkMood >= 2.5f  && inkMood < 3.5f);
    bool isSkyPalace         = (inkMood >= 3.5f  && inkMood < 4.5f);
    bool isSakuraDay         = (inkMood >= 4.5f  && inkMood < 5.5f);
    bool isJadeGorge         = (inkMood >= 5.5f  && inkMood < 6.5f);
    bool isAuroraPeak        = (inkMood >= 6.5f  && inkMood < 7.5f);
    bool isGoldenCitadel     = (inkMood >= 7.5f  && inkMood < 8.5f);
    bool isCrystalCavern     = (inkMood >= 8.5f  && inkMood < 9.5f);
    bool isBambooMist        = (inkMood >= 9.5f  && inkMood < 10.5f);
    bool isSunkenShrine      = (inkMood >= 10.5f && inkMood < 11.5f);
    bool isVolcanicForge     = (inkMood >= 11.5f && inkMood < 12.5f);
    bool isAstralObservatory = (inkMood >= 12.5f);
    bool isBrightAlt         = (inkMood >= 3.5f);
    bool isMoodyNew          = (isSunkenShrine || isVolcanicForge || isAstralObservatory);

    float2 uv = i.uv;
    float2 uvOffset = float2(0.0f, 0.0f);
    float caOffset = 0.0f;
    float ringGlow = 0.0f;

    if (distStr > 0.001f && shockProg > 0.001f && shockProg < 1.0f && shockStr > 0.001f) {
        float2 diff = uv - shockCenter;
        float dist = max(1e-4f, length(float2(diff.x * aspect, diff.y)));
        float band = 1.0f - abs(dist - shockProg * 0.85f) / 0.064f;
        if (band > 0.0f) {
            float fade = (1.0f - shockProg) * (1.0f - shockProg);
            float env = sin(band * 3.1415926f) * fade * shockStr * distStr;
            uvOffset += (diff / max(1e-4f, length(diff))) * (env * 0.020f);
            caOffset += env * 0.007f;
            ringGlow += env * 0.34f;
        }
    }
    if (distStr > 0.001f && slowMo > 0.001f) {
        float2 cc = uv - 0.5f;
        float r = length(cc * float2(aspect, 1.0f));
        float warp = smoothstep(0.28f, 0.92f, r) * slowMo * distStr * (1.0f + 0.25f * sin(timeSec * 4.5f));
        uvOffset += cc * (warp * 0.018f);
        caOffset += warp * 0.004f;
    }
    float heatMask = 0.0f;
    [loop]
    for (int hi = 0; hi < heatZoneCount && hi < 8; ++hi) {
        float4 hz = uHeatZones[hi];
        float mx = smoothstep(hz.x, hz.x + 0.025f, uv.x) * smoothstep(hz.z, hz.z - 0.025f, uv.x);
        float my = smoothstep(hz.y, hz.y + 0.06f, uv.y) * smoothstep(hz.w, hz.w - 0.02f, uv.y);
        float vRamp = saturate((uv.y - hz.y) / max(0.01f, hz.w - hz.y));
        heatMask = max(heatMask, mx * my * (0.35f + 0.65f * vRamp));
    }
    if (globalHeatHaze > 0.001f) heatMask = max(heatMask, smoothstep(0.18f, 0.96f, uv.y) * globalHeatHaze * 0.72f);
    if (heatMask > 0.001f && distStr > 0.001f) {
        float hw1 = sin(uv.y * 56.0f + timeSec * 11.5f + uv.x * 13.0f);
        float hw2 = sin(uv.y * 94.0f + timeSec * 16.5f - uv.x * 21.0f);
        uvOffset += float2((hw1 * 0.65f + hw2 * 0.35f) * 0.0075f,
                           cos(uv.y * 42.0f + timeSec * 8.5f + uv.x * 9.0f) * 0.0025f) * (heatMask * distStr);
    }
    // Biome subtle atmospheric UV refraction: VolcanicForge upward heat shimmer & SunkenShrine underwater current sway
    if (distStr > 0.001f) {
        if (isVolcanicForge) {
            float forgeMask = smoothstep(0.28f, 0.96f, uv.y);
            float fh1 = sin(uv.y * 46.0f + timeSec * 7.8f + uv.x * 11.0f + scrollX * 0.012f);
            float fh2 = sin(uv.y * 78.0f + timeSec * 11.4f - uv.x * 17.0f + scrollX * 0.018f);
            uvOffset += float2((fh1 * 0.65f + fh2 * 0.35f) * 0.0014f,
                               cos(uv.y * 36.0f + timeSec * 6.2f + uv.x * 8.0f) * 0.00055f) * (forgeMask * distStr);
        } else if (isSunkenShrine) {
            float sw1 = sin(uv.y * 18.0f - timeSec * 1.9f + uv.x * 7.0f + scrollX * 0.006f);
            float sw2 = cos(uv.x * 14.0f + timeSec * 1.4f + uv.y * 9.0f + scrollX * 0.005f);
            uvOffset += float2(sw1 * 0.00115f, sw2 * 0.00065f) * distStr;
        }
    }

    float2 sampleUv = saturate(uv + uvOffset);
    float3 col;
    if (caOffset > 0.0002f) {
        float2 caDir = normalize(sampleUv - 0.5f + float2(1e-5f, 0.0f)) * caOffset;
        col.r = gScene.Sample(gLinear, saturate(sampleUv + caDir)).r;
        col.g = gScene.Sample(gLinear, sampleUv).g;
        col.b = gScene.Sample(gLinear, saturate(sampleUv - caDir)).b;
    } else {
        col = gScene.Sample(gLinear, sampleUv).rgb;
    }

    // Preserve self-lit HDR emissives (>1.0) so neon ledges, slashes & Boss glows stay radiant!
    float peakC = max(col.r, max(col.g, col.b));
    float emissiveMask = smoothstep(0.95f, 1.32f, peakC);
    float2 occSample = (uL0.z > 0.5f) ? gOccluder.SampleLevel(gLinear, sampleUv, 0).rg : float2(0.0f, 0.0f);
    float selfOcc = saturate(occSample.r);
    float stoneMask = saturate(occSample.g);
    float2 wPos = float2(scrollX, uP7.y) + sampleUv * uL0.xy;

    // World-space 4-family biome procedural normal + dedicated cedar wood / gunmetal steel / slate stone GPU maps (t9/t10/t6)
    int archFam = GetBiomeArchFamily(inkMood);
    bool isTimberMood = (inkMood < 0.5f || isSakuraDay || isBambooMist);
    bool isSteelMood  = (isDusk || (isNight && !isBloodMoon) || isVolcanicForge);
    float mortarMask = 1.0f;
    float roughVar = 0.75f;
    float3 stoneN = float3(0.0f, 0.0f, 1.0f);
    if (stoneMask > 0.08f) {
        stoneN = ComputeStoneNormal(wPos, inkMood, mortarMask, roughVar);
        float maskBlend = smoothstep(0.08f, 0.42f, stoneMask);
        if (isTimberMood && hasWoodTex) {
            // Rotate UV 90 deg so vertical cedar planks align horizontally with Timber & Shoji architecture
            float2 wUv1 = float2(wPos.y, wPos.x) * 0.0046f;
            float2 wUv2 = float2(wPos.y, wPos.x) * 0.0110f + float2(0.29f, 0.43f);
            float l1 = dot(gWoodTex.SampleLevel(gWrap, wUv1, 0).rgb, float3(0.299f, 0.587f, 0.114f));
            float l2 = dot(gWoodTex.SampleLevel(gWrap, wUv2, 0).rgb, float3(0.299f, 0.587f, 0.114f));
            // Normalize dark lacquered cedar (~0.10..0.38 lum) cleanly into 0..1 grain range
            float wG1 = saturate((l1 - 0.10f) / 0.28f);
            float wG2 = saturate((l2 - 0.10f) / 0.28f);
            float woodGrain = saturate(wG1 * 0.76f + wG2 * 0.24f);

            float du = 0.0040f;
            float l1X = dot(gWoodTex.SampleLevel(gWrap, wUv1 + float2(0.0f, du), 0).rgb, float3(0.299f, 0.587f, 0.114f));
            float l1Y = dot(gWoodTex.SampleLevel(gWrap, wUv1 + float2(du, 0.0f), 0).rgb, float3(0.299f, 0.587f, 0.114f));
            float2 woodGrad = float2((l1 - l1X) * 4.2f, (l1 - l1Y) * 4.8f);
            stoneN = normalize(float3(stoneN.xy + woodGrad * (0.34f * mortarMask), stoneN.z));
            roughVar = saturate(roughVar * (0.82f + 0.34f * woodGrain));

            float3 woodMod = lerp(float3(1.0f, 1.0f, 1.0f),
                                  lerp(0.86f, 1.14f, woodGrain) * lerp(float3(1.0f, 1.0f, 1.0f), float3(1.05f, 0.99f, 0.93f), woodGrain * 0.28f),
                                  maskBlend);
            col = lerp(col * woodMod, col, emissiveMask);
        } else if (isSteelMood && hasMetalTex) {
            float2 mUv1 = wPos * 0.0052f;
            float2 mUv2 = wPos * 0.0125f + float2(0.41f, 0.17f);
            float m1 = dot(gMetalTex.SampleLevel(gWrap, mUv1, 0).rgb, float3(0.299f, 0.587f, 0.114f));
            float m2 = dot(gMetalTex.SampleLevel(gWrap, mUv2, 0).rgb, float3(0.299f, 0.587f, 0.114f));
            // Normalize forged dark gunmetal steel (~0.12..0.42 lum) cleanly into 0..1 plate/rivet range
            float mG1 = saturate((m1 - 0.12f) / 0.30f);
            float mG2 = saturate((m2 - 0.12f) / 0.30f);
            float metalGrain = saturate(mG1 * 0.78f + mG2 * 0.22f);

            float du = 0.0038f;
            float m1X = dot(gMetalTex.SampleLevel(gWrap, mUv1 + float2(du, 0.0f), 0).rgb, float3(0.299f, 0.587f, 0.114f));
            float m1Y = dot(gMetalTex.SampleLevel(gWrap, mUv1 + float2(0.0f, du), 0).rgb, float3(0.299f, 0.587f, 0.114f));
            float2 metalGrad = float2((m1 - m1X) * 4.8f, (m1 - m1Y) * 4.8f);
            stoneN = normalize(float3(stoneN.xy + metalGrad * (0.42f * mortarMask), stoneN.z));
            roughVar = saturate(roughVar * (0.76f + 0.46f * metalGrain));

            float metalMod = lerp(1.0f, lerp(0.84f, 1.16f, metalGrain), maskBlend);
            col = lerp(col * metalMod, col, emissiveMask);
        } else if (hasStoneTex) {
            float2 stUv1 = wPos * 0.0055f;
            float2 stUv2 = wPos * 0.013f + float2(0.37f, 0.19f);
            float g1 = dot(gStoneTex.SampleLevel(gWrap, stUv1, 0).rgb, float3(0.299f, 0.587f, 0.114f));
            float g2 = dot(gStoneTex.SampleLevel(gWrap, stUv2, 0).rgb, float3(0.299f, 0.587f, 0.114f));
            float stoneGrain = saturate(g1 * 0.72f + g2 * 0.28f);

            float du = 0.0045f;
            float g1X = dot(gStoneTex.SampleLevel(gWrap, stUv1 + float2(du, 0.0f), 0).rgb, float3(0.299f, 0.587f, 0.114f));
            float g1Y = dot(gStoneTex.SampleLevel(gWrap, stUv1 + float2(0.0f, du), 0).rgb, float3(0.299f, 0.587f, 0.114f));
            float g2X = dot(gStoneTex.SampleLevel(gWrap, stUv2 + float2(du * 1.4f, 0.0f), 0).rgb, float3(0.299f, 0.587f, 0.114f));
            float g2Y = dot(gStoneTex.SampleLevel(gWrap, stUv2 + float2(0.0f, du * 1.4f), 0).rgb, float3(0.299f, 0.587f, 0.114f));
            float2 chiselGrad = float2((g1 - g1X) * 1.65f + (g2 - g2X) * 0.65f,
                                       (g1 - g1Y) * 1.65f + (g2 - g2Y) * 0.65f);
            float chiselStr = (archFam == 0) ? 0.24f : ((archFam == 2) ? 0.46f : 0.38f);
            stoneN = normalize(float3(stoneN.xy + chiselGrad * (chiselStr * mortarMask), stoneN.z));
            roughVar = saturate(roughVar * (0.78f + 0.44f * stoneGrain));

            float albedoMod = lerp(1.0f, lerp(0.84f, 1.18f, stoneGrain), maskBlend);
            col = lerp(col * albedoMod, col, emissiveMask);
        }
    }
)";
    constexpr const char* kHlslPostSrcG1b = R"(
    bool isWetMood = (isNight || isBloodMoon || isJadeGorge || isCrystalCavern || isAuroraPeak ||
                      isBambooMist || isSunkenShrine || isVolcanicForge || isAstralObservatory);
    float wetSpecPow = (archFam == 0) ? 13.0f
                     : ((archFam == 1) ? 34.0f
                     : ((archFam == 2) ? 42.0f
                                       : (isWetMood ? 28.0f : 22.0f)));
    float wetSpecGain = (archFam == 0) ? 0.22f
                      : ((archFam == 1) ? 0.46f
                      : ((archFam == 2) ? 0.44f
                                        : 0.40f));
    float3 famSpecTint = (archFam == 0) ? float3(1.06f, 0.95f, 0.80f)
                       : ((archFam == 1) ? (isVolcanicForge ? float3(1.18f, 0.78f, 0.50f) : float3(0.88f, 0.96f, 1.10f))
                       : ((archFam == 2) ? (isCrystalCavern ? float3(1.00f, 0.76f, 1.16f) : float3(0.76f, 1.06f, 1.04f))
                                         : ((isGoldenCitadel || isSkyPalace || isAstralObservatory) ? float3(1.10f, 1.00f, 0.82f) : float3(0.95f, 0.98f, 1.06f))));

    // Key atmospheric sun/moon origin per mood (drives BOTH directional masonry relief AND occluded volumetric god-rays!)
    float2 sunUv = isAstralObservatory ? float2(0.62f, -0.14f)
                 : (isVolcanicForge    ? float2(0.22f, -0.14f)
                 : (isSunkenShrine     ? float2(0.50f, -0.18f)
                 : (isBambooMist       ? float2(0.28f, -0.16f)
                 : (isJadeGorge        ? float2(0.32f, -0.18f)
                 : (isSkyPalace        ? float2(0.74f, -0.16f)
                 : (isGoldenCitadel    ? float2(0.24f, -0.16f)
                 : (isSakuraDay        ? float2(0.76f, -0.14f)
                 : (isAuroraPeak       ? float2(0.50f, -0.18f)
                 : (isCrystalCavern    ? float2(0.50f, -0.12f)
                 : (isBloodMoon        ? float2(0.66f,  0.22f)
                 : (isNight            ? float2(0.36f, -0.16f)
                 : (isDusk             ? float2(0.78f,  0.16f)
                                       : float2(0.76f, -0.14f)))))))))))));
    float3 astralNebTint = lerp(float3(0.76f, 0.66f, 1.00f), float3(1.00f, 0.86f, 0.56f),
                                0.38f + 0.28f * sin(uv.x * 5.0f + timeSec * 0.25f));
    float3 sunTint = isAstralObservatory ? astralNebTint
                   : (isVolcanicForge    ? float3(1.00f, 0.62f, 0.24f)
                   : (isSunkenShrine     ? float3(0.34f, 0.98f, 1.00f)
                   : (isBambooMist       ? float3(0.82f, 1.00f, 0.78f)
                   : (isGoldenCitadel    ? float3(1.00f, 0.86f, 0.52f)
                   : (isSakuraDay        ? float3(1.00f, 0.86f, 0.90f)
                   : (isAuroraPeak       ? float3(0.44f, 0.96f, 1.00f)
                   : (isJadeGorge        ? float3(0.76f, 1.00f, 0.88f)
                   : (isSkyPalace        ? float3(1.00f, 0.96f, 0.86f)
                   : (isCrystalCavern    ? float3(0.78f, 0.44f, 1.00f)
                   : (isBloodMoon        ? float3(0.98f, 0.24f, 0.32f)
                   : (isNight            ? float3(0.28f, 0.80f, 1.00f)
                   : (isDusk             ? float3(1.00f, 0.56f, 0.32f)
                                         : float3(0.96f, 0.94f, 0.82f)))))))))))));

    // Subtle directional key-sun masonry chisel bevel relief on static cliffs (gives bright & dark walls tactile 3D blocks)
    if (stoneMask > 0.12f) {
        float2 sunDir2 = normalize((sunUv - sampleUv) * float2(aspect, 1.0f));
        float3 sunDir3 = normalize(float3(sunDir2.x * 0.65f, sunDir2.y * 0.65f, 0.72f));
        float sunNdl = saturate(dot(stoneN, sunDir3));
        float3 sunH = normalize(sunDir3 + float3(0.0f, 0.0f, 1.0f));
        float sunSpec = pow(saturate(dot(stoneN, sunH)), isWetMood ? 20.0f : 14.0f) * mortarMask * roughVar;
        float reliefAmt = (isBrightAlt && !isMoodyNew && !isCrystalCavern) ? 0.16f : 0.22f;
        float bevelMod = lerp(1.0f, (0.86f + 0.34f * sunNdl) * lerp(0.88f, 1.0f, mortarMask), stoneMask * reliefAmt * 4.0f);
        float3 sunSpecCol = sunTint * famSpecTint;
        float3 litStone = col * bevelMod + sunSpecCol * (sunSpec * stoneMask * ((isBrightAlt && !isMoodyNew) ? 0.088f : 0.078f));
        if (isVolcanicForge) {
            // Upward molten lava bounce light kissing downward-facing basalt undersides & bevels
            float downFace = saturate(stoneN.y * 1.45f + 0.22f) * smoothstep(0.18f, 0.96f, uv.y) * mortarMask;
            litStone += float3(0.86f, 0.30f, 0.08f) * (downFace * stoneMask * 0.14f);
        }
        col = lerp(litStone, col, emissiveMask);
    }
)";

    constexpr const char* kHlslPostSrcG2 = R"(
    // Wave R2: 16-light Volumetric Illumination with 2D Soft-Penumbra Raymarched Shadows + Chisel Brick Normals & Specular
    if (lightCount > 0) {
        float3 lightAcc = float3(0.0f, 0.0f, 0.0f);
        float3 specAcc = float3(0.0f, 0.0f, 0.0f);
        float3 hazeAcc = float3(0.0f, 0.0f, 0.0f);
        [loop]
        for (int li = 0; li < lightCount && li < 16; ++li) {
            float2 lpos = uLights[li].posRadInt.xy;
            float lrad = max(0.02f, uLights[li].posRadInt.z);
            float lint = uLights[li].posRadInt.w;
            float3 lcol = uLights[li].colPad.xyz;
            float2 delta = (sampleUv - lpos) * float2(aspect, 1.0f);
            float d = length(delta);
            if (d < lrad) {
                float t = saturate(1.0f - d / lrad);
                float att = t * t * (0.35f + 0.65f * t) * lint;
                float shad = ComputeShadow2D(sampleUv, lpos, selfOcc);
                float diffFactor = 1.0f;
                if (stoneMask > 0.08f) {
                    float3 ldir = normalize(float3(-delta.x, -delta.y, 0.15f));
                    float ndl = saturate(dot(stoneN, ldir));
                    diffFactor = lerp(1.0f, (0.50f + 0.88f * ndl) * lerp(0.75f, 1.0f, mortarMask), stoneMask);
                    float3 hvec = normalize(ldir + float3(0.0f, 0.0f, 1.0f));
                    float sp = pow(saturate(dot(stoneN, hvec)), wetSpecPow) * mortarMask * roughVar;
                    specAcc += (lcol * famSpecTint) * (sp * att * shad * wetSpecGain * stoneMask);
                }
                lightAcc += lcol * (att * shad * diffFactor);
                hazeAcc += lcol * (t * t * t * lint * (0.28f + 0.72f * shad));
            }
        }
        float3 baseLit = col;
        if (isNight) {
            float3 nightAmb = float3(0.44f, 0.50f, 0.64f);
            if (lightningFlash > 0.001f) nightAmb = lerp(nightAmb, float3(0.78f, 0.86f, 1.02f), saturate(lightningFlash * 0.90f));
            float3 effAmb = lerp(nightAmb, float3(0.70f, 0.75f, 0.84f), stoneMask * 0.54f);
            baseLit = col * min(effAmb + lightAcc * 0.94f, float3(1.46f, 1.46f, 1.46f)) + specAcc * 0.85f + hazeAcc * 0.088f;
            if (lightningFlash > 0.001f) baseLit += float3(0.10f, 0.14f, 0.24f) * lightningFlash * (1.0f - uv.y * 0.55f);
        } else if (isBloodMoon) {
            float3 bmAmb = lerp(float3(0.72f, 0.64f, 0.68f), float3(0.80f, 0.74f, 0.78f), stoneMask * 0.48f);
            baseLit = col * min(bmAmb + lightAcc * 0.62f, float3(1.30f, 1.28f, 1.30f)) + specAcc * 0.78f + hazeAcc * 0.062f;
        } else if (isCrystalCavern) {
            float3 ccAmb = lerp(float3(0.72f, 0.66f, 0.82f), float3(0.80f, 0.76f, 0.88f), stoneMask * 0.48f);
            baseLit = col * min(ccAmb + lightAcc * 0.64f, float3(1.30f, 1.28f, 1.34f)) + specAcc * 0.82f + hazeAcc * 0.066f;
        } else if (isSunkenShrine) {
            float3 ssAmb = lerp(float3(0.64f, 0.78f, 0.86f), float3(0.76f, 0.88f, 0.94f), stoneMask * 0.50f);
            baseLit = col * min(ssAmb + lightAcc * 0.66f, float3(1.32f, 1.36f, 1.40f)) + specAcc * float3(0.72f, 1.05f, 1.12f) * 0.88f + hazeAcc * 0.072f;
        } else if (isVolcanicForge) {
            float3 vfAmb = lerp(float3(0.66f, 0.58f, 0.55f), float3(0.78f, 0.68f, 0.64f), stoneMask * 0.50f);
            baseLit = col * min(vfAmb + lightAcc * 0.72f, float3(1.38f, 1.30f, 1.24f)) + specAcc * float3(1.18f, 0.78f, 0.50f) * 0.92f + hazeAcc * 0.072f;
        } else if (isAstralObservatory) {
            float3 aoAmb = lerp(float3(0.68f, 0.70f, 0.86f), float3(0.80f, 0.82f, 0.94f), stoneMask * 0.48f);
            baseLit = col * min(aoAmb + lightAcc * 0.66f, float3(1.32f, 1.32f, 1.38f)) + specAcc * float3(0.96f, 0.94f, 1.10f) * 0.86f + hazeAcc * 0.068f;
        } else if (isDusk) {
            float3 duskAmb = lerp(float3(0.86f, 0.82f, 0.84f), float3(0.90f, 0.88f, 0.88f), stoneMask * 0.45f);
            baseLit = col * min(duskAmb + lightAcc * 0.36f, float3(1.16f, 1.14f, 1.14f)) + specAcc * 0.52f + hazeAcc * 0.040f;
        } else {
            // Bright Daylight, Bamboo Mist, Jade Gorge, Sky Palace & Golden Citadel: rich specular glints without white blowout!
            float dayScale = (isAuroraPeak || isSkyPalace || isJadeGorge || isBambooMist) ? 0.42f : 0.62f;
            baseLit = col * min(float3(1.0f, 1.0f, 1.0f) + lightAcc * (0.08f * dayScale), float3(1.09f, 1.09f, 1.09f))
                    + specAcc * ((isJadeGorge || isBambooMist) ? 0.50f : 0.34f) + hazeAcc * (0.022f * dayScale);
        }
        col = lerp(baseLit, max(col, baseLit), emissiveMask);
    } else if (isNight) {
        float3 nightAmb = lerp(float3(0.44f, 0.50f, 0.64f), float3(0.70f, 0.75f, 0.84f), stoneMask * 0.54f);
        col = lerp(col * nightAmb, col, emissiveMask);
    }

    // Physically shaded GPU Voronoi water-refraction caustics dancing across upward-facing wet stone & ledges!
    if (enableCaustics && stoneMask > 0.20f && (isJadeGorge || isSunkenShrine || isNight || isCrystalCavern)) {
        float occAbove = (uL0.z > 0.5f) ? gOccluder.SampleLevel(gLinear, saturate(sampleUv - float2(0.0f, uP4.w * 18.0f)), 0).r : 0.0f;
        float ledgeTop = 1.0f - smoothstep(0.15f, 0.75f, occAbove);
        float upFace = saturate(-stoneN.y * 1.35f + 0.32f);
        float projMask = isSunkenShrine ? saturate(upFace * 0.65f + ledgeTop * 0.70f)
                                        : saturate(ledgeTop * 0.72f + upFace * 0.32f);
        projMask *= smoothstep(0.20f, 0.55f, stoneMask) * lerp(0.35f, 1.0f, mortarMask);
        float cScale = isSunkenShrine ? 0.0046f : 0.0058f;
        float cSpeed = isSunkenShrine ? 0.85f : 0.65f;
        float3 caustRGB = SampleCausticsRGB(wPos, timeSec, cScale, cSpeed, hasCausticTex);
        float3 caustCol = isSunkenShrine   ? float3(0.26f, 0.96f, 1.00f)
                        : (isJadeGorge     ? float3(0.42f, 1.00f, 0.86f)
                        : (isCrystalCavern ? float3(0.68f, 0.52f, 1.00f)
                                           : float3(0.34f, 0.78f, 1.00f)));
        float caustStr = isSunkenShrine ? 0.30f : (isJadeGorge ? 0.14f : (isCrystalCavern ? 0.12f : 0.11f));
        float depthAtten = isSunkenShrine ? lerp(1.12f, 0.58f, uv.y) : 1.0f;
        col = lerp(col + (caustRGB * caustCol) * (projMask * caustStr * depthAtten), col, emissiveMask);
    }

    // Wave R4: 2D Screen-Space Contact Crevice AO grounding inside L-corners & undersides (preserves self-lit emissives)
    if (enableContactAO) {
        float contactAO = ComputeContactAO2D(sampleUv, selfOcc);
        if (contactAO < 0.999f) {
            col = lerp(col * contactAO, col, emissiveMask);
        }
    }

    // Wave R3: True GPU Screen-Space Planar Reflections on wet/polished stone ledges & raindrop rings!
    if (enableSsr && uL1.y > 0.5f) {
        bool isRainy = (isDusk || isNight || isBloodMoon || isJadeGorge || isSunkenShrine);
        bool isDarkSsr = (isNight || isBloodMoon || isCrystalCavern || isJadeGorge || isMoodyNew);
        col = ApplyPlanarSSR(col, sampleUv, wPos, timeSec, mortarMask, isRainy, isDarkSsr);
    }

    // Wave R2 + Painterly Dust Scattering: 12-step 2D Occluded Volumetric God-Rays modulated by parallax gCloudTex (t8)!
    float godRay = ComputeGodRays2D(uv, sunUv, selfOcc, timeSec, scrollX);
    if (godRay > 0.001f) {
        if (hasCloudTex) {
            float2 dustUv1 = float2(uv.x * 1.65f + scrollX * 0.00045f - timeSec * 0.024f,
                                    uv.y * 1.45f + uP7.y * 0.00025f + timeSec * 0.016f);
            float2 dustUv2 = float2(uv.x * 3.10f + scrollX * 0.00075f + timeSec * 0.019f + 0.29f,
                                    uv.y * 2.60f + uP7.y * 0.00042f - timeSec * 0.014f + 0.53f);
            float dustVal = gCloudTex.SampleLevel(gWrap, dustUv1, 0).r * 0.60f +
                            gCloudTex.SampleLevel(gWrap, dustUv2, 0).r * 0.40f;
            godRay *= lerp(0.62f, 1.42f, saturate(dustVal));
        }
        float rayStr = isSunkenShrine      ? 0.140f
                     : (isVolcanicForge    ? 0.120f
                     : (isAstralObservatory? 0.115f
                     : (isBambooMist       ? 0.092f
                     : (isJadeGorge        ? 0.105f
                     : (isBloodMoon        ? 0.110f
                     : (isCrystalCavern    ? 0.100f
                     : (isAuroraPeak       ? 0.088f
                     : (isGoldenCitadel    ? 0.082f
                     : (isNight            ? (0.088f + lightningFlash * 0.09f)
                     : (isDusk             ? 0.088f
                     : (isSkyPalace        ? 0.072f
                     : (isSakuraDay        ? 0.074f : 0.068f))))))))))));
        bool isBrightDayMood = (isSkyPalace || isAuroraPeak || isGoldenCitadel || isSakuraDay || isBambooMist ||
                                (!isDusk && !isNight && !isBloodMoon && !isJadeGorge && !isCrystalCavern && !isMoodyNew));
        float3 rayAdd = sunTint * (godRay * rayStr);
        if (isBrightDayMood) {
            float skyLum = dot(col, float3(0.299f, 0.587f, 0.114f));
            rayAdd *= saturate(1.15f - skyLum * 0.60f);
            rayAdd = min(rayAdd, float3(0.080f, 0.080f, 0.080f));
        }
        col += rayAdd;
    }

    // Multi-layer painterly atmospheric fog & open-air depth mist driven by parallax-scrolling gCloudTex (t8)
    float openAir = 1.0f - selfOcc;
    if (openAir > 0.02f) {
        float mistCloud = SampleCloudMist(uv, scrollX, uP7.y, timeSec, hasCloudTex);
        if (isVolcanicForge) {
            float forgeFlow = hasCloudTex
                ? (gCloudTex.SampleLevel(gWrap, float2(uv.x * 1.45f + scrollX * 0.00038f, uv.y * 1.15f + timeSec * 0.085f), 0).r * 0.60f +
                   gCloudTex.SampleLevel(gWrap, float2(uv.x * 2.60f + scrollX * 0.00065f - timeSec * 0.020f + 0.31f, uv.y * 1.95f + timeSec * 0.145f), 0).r * 0.40f)
                : mistCloud;
            float lowForge = smoothstep(0.54f, 1.00f, uv.y) * openAir;
            float3 lavaCol = lerp(float3(0.76f, 0.16f, 0.04f), float3(1.00f, 0.56f, 0.14f), smoothstep(0.30f, 0.88f, forgeFlow));
            col += lavaCol * (lowForge * (0.068f + 0.115f * forgeFlow));
            float2 emCoord = float2(uv.x * 58.0f + scrollX * 0.025f, uv.y * 34.0f + timeSec * 2.6f);
            float emSeed = Hash21(floor(emCoord));
            if (emSeed > 0.945f) {
                float2 emPos = float2(0.5f + 0.25f * sin(timeSec * 3.1f + emSeed * 40.0f), 0.5f);
                float emSpark = smoothstep(0.19f, 0.02f, length(frac(emCoord) - emPos)) * smoothstep(0.36f, 0.92f, uv.y) * openAir;
                col += float3(1.15f, 0.58f, 0.16f) * (emSpark * (0.45f + 0.55f * sin(timeSec * 9.0f + emSeed * 60.0f)));
            }
        } else if (isSunkenShrine) {
            float lowSub = smoothstep(0.50f, 1.00f, uv.y) * openAir;
            float midSub = smoothstep(0.18f, 0.72f, uv.y) * smoothstep(0.98f, 0.60f, uv.y) * openAir;
            col += float3(0.04f, 0.34f, 0.44f) * (lowSub * (0.055f + 0.090f * mistCloud));
            col += float3(0.10f, 0.46f, 0.54f) * (midSub * smoothstep(0.38f, 0.88f, mistCloud) * 0.050f);
        } else if (isAstralObservatory) {
            float lowAst = smoothstep(0.56f, 1.00f, uv.y) * openAir;
            float3 nebCol = lerp(float3(0.12f, 0.14f, 0.40f), float3(0.38f, 0.26f, 0.54f), mistCloud);
            col += nebCol * (lowAst * (0.052f + 0.075f * mistCloud));
        } else if (isBambooMist) {
            float valleyBand = smoothstep(0.42f, 0.96f, uv.y) * openAir * (1.0f - emissiveMask);
            col = lerp(col, float3(0.76f, 0.93f, 0.84f), saturate(valleyBand * smoothstep(0.26f, 0.86f, mistCloud) * 0.135f));
        } else if (isNight || isBloodMoon || isCrystalCavern) {
            float lowFog = smoothstep(0.64f, 1.00f, uv.y) * openAir;
            float3 fogCol = isBloodMoon ? float3(0.46f, 0.08f, 0.14f)
                          : (isCrystalCavern ? float3(0.32f, 0.16f, 0.52f)
                                             : float3(0.06f, 0.24f, 0.34f));
            col += fogCol * (lowFog * (0.045f + 0.075f * mistCloud));
        } else {
            float dayMist = smoothstep(0.58f, 0.98f, uv.y) * openAir * (1.0f - emissiveMask) * smoothstep(0.32f, 0.88f, mistCloud);
            float3 dayMistCol = isGoldenCitadel ? float3(1.00f, 0.92f, 0.74f)
                              : (isAuroraPeak   ? float3(0.76f, 0.95f, 1.00f)
                              : (isJadeGorge    ? float3(0.62f, 0.96f, 0.88f)
                              : (isSakuraDay    ? float3(0.98f, 0.88f, 0.91f)
                              : (isDusk         ? float3(0.96f, 0.58f, 0.36f)
                                                : float3(0.92f, 0.95f, 0.91f)))));
            col = lerp(col, dayMistCol, saturate(dayMist * (isJadeGorge ? 0.095f : 0.055f)));
        }
    }

    if (ringGlow > 0.001f) col += shockTint * ringGlow;
    if (heatMask > 0.001f) {
        float shimmer = 0.5f + 0.5f * sin(uv.y * 56.0f + timeSec * 11.5f);
        col += float3(0.14f, 0.05f, 0.01f) * heatMask * (0.45f + 0.55f * shimmer);
    }
    return float4(max(col, 0.0f), 1.0f);
}
)";
    constexpr const char* kHlslPostSrcH = R"(
float4 PS_FinalTonemap(FSPosUV i) : SV_TARGET {
    float2 uv = i.uv;
    float bloomStr = uP0.z;
    float slowMo = saturate(uP1.x);
    float vigBase = uP1.w;
    float audioBass = saturate(uP6.x);
    float audioReact = max(0.0f, uP6.w);
    float inkMood = uP7.z;

    bool isDusk              = (inkMood >= 0.5f  && inkMood < 1.5f);
    bool isNight             = (inkMood >= 1.5f  && inkMood < 3.5f);
    bool isBloodMoon         = (inkMood >= 2.5f  && inkMood < 3.5f);
    bool isSkyPalace         = (inkMood >= 3.5f  && inkMood < 4.5f);
    bool isSakuraDay         = (inkMood >= 4.5f  && inkMood < 5.5f);
    bool isJadeGorge         = (inkMood >= 5.5f  && inkMood < 6.5f);
    bool isAuroraPeak        = (inkMood >= 6.5f  && inkMood < 7.5f);
    bool isGoldenCitadel     = (inkMood >= 7.5f  && inkMood < 8.5f);
    bool isCrystalCavern     = (inkMood >= 8.5f  && inkMood < 9.5f);
    bool isBambooMist        = (inkMood >= 9.5f  && inkMood < 10.5f);
    bool isSunkenShrine      = (inkMood >= 10.5f && inkMood < 11.5f);
    bool isVolcanicForge     = (inkMood >= 11.5f && inkMood < 12.5f);
    bool isAstralObservatory = (inkMood >= 12.5f);
    bool isBrightAlt         = (inkMood >= 3.5f);
    bool isMoodyNew          = (isSunkenShrine || isVolcanicForge || isAstralObservatory);

    float parryFlash = saturate(uP8.z);
    float3 col = gScene.Sample(gLinear, uv).rgb;
    if (parryFlash > 0.001f) {
        float2 pVec = uv - 0.5f;
        float pRad = length(pVec * float2(max(0.5f, uP0.y), 1.0f));
        float pEdge = smoothstep(0.14f, 0.88f, pRad);
        float2 pDir = normalize(pVec + float2(1e-5f, 0.0f)) * (parryFlash * pEdge * 0.0044f);
        col.r = gScene.Sample(gLinear, saturate(uv + pDir)).r;
        col.b = gScene.Sample(gLinear, saturate(uv - pDir)).b;
        float focusRing = exp(-abs(pRad - lerp(0.58f, 0.18f, parryFlash)) * 7.5f);
        col += lerp(float3(1.00f, 0.84f, 0.36f), float3(0.45f, 0.96f, 1.00f), pEdge * 0.45f) *
               (parryFlash * (0.055f + 0.10f * focusRing));
        col *= 1.0f + parryFlash * (1.0f - pEdge) * 0.04f;
    }
    // Wave R4: Zero-ringing 5-tap Contrast Adaptive Sharpening (CAS) on pre-bloom HDR lit image
    {
        float2 px = uP4.zw;
        float3 n = gScene.Sample(gLinear, saturate(uv + float2(0.0f, -px.y))).rgb;
        float3 s = gScene.Sample(gLinear, saturate(uv + float2(0.0f,  px.y))).rgb;
        float3 w = gScene.Sample(gLinear, saturate(uv + float2(-px.x, 0.0f))).rgb;
        float3 e = gScene.Sample(gLinear, saturate(uv + float2( px.x, 0.0f))).rgb;
        float3 mn = min(col, min(min(n, s), min(w, e)));
        float3 mx = max(col, max(max(n, s), max(w, e)));
        float3 mnCl = saturate(mn);
        float3 mxCl = saturate(mx);
        float3 amp = sqrt(saturate(min(mnCl, 1.0f - mxCl) / max(mxCl, 1e-4f)));
        float3 wt = amp * (-0.090f);
        float3 sharp = (col + (n + s + w + e) * wt) / (1.0f + 4.0f * wt);
        col = clamp(sharp, mn, mx);
    }
    float effBloom = bloomStr * (1.0f + audioBass * 0.42f * audioReact);
    if (effBloom > 0.001f) {
        float3 bH = gBloomH.Sample(gLinear, uv).rgb;
        float3 bQ = gBloomQ.Sample(gLinear, uv).rgb;
        float3 bE = gBloomE.Sample(gLinear, uv).rgb;
        bool isBrightComfort = (isSkyPalace || isAuroraPeak || isGoldenCitadel || isSakuraDay || isBambooMist);
        float moodScale = isBrightComfort ? 0.56f : (isMoodyNew ? 0.78f : (isBrightAlt ? 0.64f : 0.86f));
        float3 bloomAdd = (bH * 0.36f + bQ * 0.44f + bE * 0.32f) * (effBloom * moodScale);
        bloomAdd = bloomAdd / (1.0f + bloomAdd * 0.48f);
        col += bloomAdd;
    }
    if (slowMo > 0.001f) {
        float lum = dot(col, float3(0.299f, 0.587f, 0.114f));
        float3 indigoWash = lerp(col, lum.xxx * float3(0.74f, 0.82f, 0.92f), 0.48f * slowMo);
        col = lerp(col, indigoWash, slowMo);
    }

    // Restrained ACES Filmic tone mapping + per-mood shadow/highlight split-toning
    float3 x = max(col, 0.0f) * 1.05f;
    float3 aces = saturate((x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f));
    float filmMix = isMoodyNew ? 0.44f : (isBrightAlt ? 0.36f : 0.48f);
    col = lerp(saturate(col), aces, filmMix);

    float lumF = dot(col, float3(0.299f, 0.587f, 0.114f));
    float shMask = saturate((0.36f - lumF) / 0.36f);
    float hiMask = saturate((lumF - 0.56f) / 0.44f);
    float3 shTint = isAstralObservatory ? float3(0.014f, 0.016f, 0.044f)
                  : (isVolcanicForge    ? float3(0.028f, 0.010f, 0.014f)
                  : (isSunkenShrine     ? float3(0.006f, 0.022f, 0.044f)
                  : (isBambooMist       ? float3(0.008f, 0.024f, 0.020f)
                  : (isCrystalCavern    ? float3(0.024f, 0.008f, 0.046f)
                  : (isBloodMoon        ? float3(0.034f, 0.006f, 0.016f)
                  : (isNight            ? float3(0.008f, 0.018f, 0.038f)
                  : (isJadeGorge        ? float3(0.006f, 0.024f, 0.024f)
                  : (isDusk             ? float3(0.024f, 0.010f, 0.020f)
                  : (isAuroraPeak       ? float3(0.008f, 0.020f, 0.034f)
                                        : float3(0.010f, 0.014f, 0.016f))))))))));
    float3 hiTint = isAstralObservatory ? float3(0.026f, 0.022f, 0.014f)
                  : (isVolcanicForge    ? float3(0.036f, 0.018f, 0.004f)
                  : (isSunkenShrine     ? float3(0.008f, 0.030f, 0.032f)
                  : (isBambooMist       ? float3(0.024f, 0.022f, 0.008f)
                  : (isGoldenCitadel    ? float3(0.032f, 0.020f, 0.004f)
                  : (isSkyPalace        ? float3(0.022f, 0.018f, 0.009f)
                  : (isSakuraDay        ? float3(0.026f, 0.012f, 0.015f)
                  : (isDusk             ? float3(0.030f, 0.015f, 0.008f)
                  : (isAuroraPeak       ? float3(0.008f, 0.024f, 0.032f)
                                        : float3(0.016f, 0.018f, 0.013f)))))))));
    col = saturate(col + shTint * shMask * 0.68f + hiTint * hiMask * 0.54f);
)";
    constexpr const char* kHlslPostSrcH2 = R"(
    // Wave 3: 5 Creative Visual Art-Style Shader Modes (0=Cyber-Ink, 1=Ukiyo-e, 2=Cel-Sols, 3=Anamorphic, 4=Sumi-Noir)
    int artStyle = (((int)(uL1.w + 0.5f)) >> 8) & 7;
    if (artStyle == 1) {
        // 1. Ukiyo-e Woodblock: Sobel sumi outlines + 4-step Edo mineral pigment posterization + 45-deg shadow hatching + washi fiber
        float lumU = dot(col, float3(0.299f, 0.587f, 0.114f));
        float qBase = floor(lumU * 4.0f) * 0.25f;
        float qSmooth = qBase + smoothstep(0.18f, 0.82f, frac(lumU * 4.0f)) * 0.25f;
        float3 uki = saturate(col * lerp(1.0f, (qSmooth + 0.04f) / max(lumU, 0.04f), 0.72f));
        float uSh  = saturate((0.38f - lumU) / 0.38f);
        float uMid = saturate(1.0f - abs(lumU - 0.50f) * 3.0f);
        float uHi  = saturate((lumU - 0.60f) / 0.40f);
        uki = lerp(uki, uki * float3(0.76f, 0.86f, 1.18f) + float3(0.02f, 0.04f, 0.11f), uSh * 0.58f);
        uki = lerp(uki, uki * float3(0.92f, 1.05f, 0.96f), uMid * 0.28f);
        uki = lerp(uki, uki * float3(1.10f, 0.96f, 0.78f) + float3(0.04f, 0.02f, 0.00f), uHi * 0.48f);

        float2 pxU = uv * uP4.xy;
        float2 rotU = float2(pxU.x * 0.70710678f - pxU.y * 0.70710678f,
                             pxU.x * 0.70710678f + pxU.y * 0.70710678f);
        float hatchLine = 0.5f + 0.5f * sin(rotU.x * 1.45f);
        float dotCell = length(frac(rotU * 0.22f) - 0.5f);
        float hatchPat = lerp(smoothstep(0.22f, 0.46f, dotCell), hatchLine, 0.45f);
        uki *= 1.0f - smoothstep(0.45f, 0.12f, lumU) * (1.0f - hatchPat) * 0.24f;

        float washi = 0.955f + (ValueNoise2D(uv * float2(26.0f, 180.0f)) * 0.55f +
                                ValueNoise2D(uv * float2(190.0f, 28.0f)) * 0.45f) * 0.090f;
        uki = lerp(uki * washi, float3(0.95f, 0.90f, 0.79f) * washi, 0.06f);
        float woodEdge = smoothstep(0.24f, 0.66f, ComputeSobelEdge(uv, uP4.zw * 1.15f));
        col = lerp(uki, float3(0.06f, 0.05f, 0.08f), saturate(woodEdge * 0.78f));
    } else if (artStyle == 2) {
        // 2. Nine Sols Cel-Talisman: 3-band stylized cel luminance + glowing cyan/gold Sobel rim accents + saturation punch
        float lumC = dot(col, float3(0.299f, 0.587f, 0.114f));
        float b1 = smoothstep(0.22f, 0.29f, lumC);
        float b2 = smoothstep(0.58f, 0.65f, lumC);
        float celLum = lerp(lerp(0.11f + lumC * 0.45f, 0.44f + (lumC - 0.25f) * 0.68f, b1),
                            0.82f + (lumC - 0.62f) * 0.52f, b2);
        float3 celCol = saturate(col * (celLum / max(lumC, 0.03f)));
        float cLum2 = dot(celCol, float3(0.299f, 0.587f, 0.114f));
        celCol = saturate(lerp(cLum2.xxx, celCol, 1.24f));
        celCol = lerp(celCol, celCol * float3(0.78f, 0.84f, 1.06f), (1.0f - b1) * 0.45f);
        celCol += float3(0.045f, 0.032f, 0.008f) * b2;

        float edgeC = ComputeSobelEdge(uv, uP4.zw * 1.05f);
        float darkLine = smoothstep(0.28f, 0.65f, edgeC) * (1.0f - b2 * 0.55f);
        float brightRim = smoothstep(0.32f, 0.78f, edgeC) * smoothstep(0.38f, 0.76f, lumC);
        float3 talismanRim = lerp(float3(0.18f, 0.96f, 1.00f), float3(1.00f, 0.82f, 0.30f),
                                  saturate(celCol.r - celCol.b + 0.5f));
        col = saturate(lerp(celCol, float3(0.05f, 0.05f, 0.08f), darkLine * 0.62f) + talismanRim * (brightRim * 0.52f));
    } else if (artStyle == 3) {
        // 3. Anamorphic Cinema: wide horizontal optical lens streaks across HDR highlights + cinema LUT + 2.4% letterbox polish
        float3 anam = float3(0.0f, 0.0f, 0.0f);
        const float kAnamOff[5] = { 0.000f, 0.025f, 0.055f, 0.095f, 0.145f };
        const float kAnamWt[5]  = { 0.28f,  0.26f,  0.22f,  0.17f,  0.12f  };
        [unroll]
        for (int ai = 0; ai < 5; ++ai) {
            float du = kAnamOff[ai];
            float3 sL = gBloomH.SampleLevel(gLinear, saturate(uv - float2(du, 0.0f)), 0).rgb * 0.55f
                      + gBloomQ.SampleLevel(gLinear, saturate(uv - float2(du, 0.0f)), 0).rgb * 0.72f;
            float pL = max(sL.r, max(sL.g, sL.b));
            float3 aL = sL * smoothstep(0.24f, 0.72f, pL);
            if (ai == 0) {
                anam += aL * kAnamWt[ai];
            } else {
                float3 sR = gBloomH.SampleLevel(gLinear, saturate(uv + float2(du, 0.0f)), 0).rgb * 0.55f
                          + gBloomQ.SampleLevel(gLinear, saturate(uv + float2(du, 0.0f)), 0).rgb * 0.72f;
                float pR = max(sR.r, max(sR.g, sR.b));
                float3 aR = sR * smoothstep(0.24f, 0.72f, pR);
                anam += (aL + aR) * kAnamWt[ai];
            }
        }
        // Wide continuous sapphire/amber optical bridge from 1/8 bloom (eliminates horizontal beading on long streaks)
        float3 wBridge = (gBloomE.SampleLevel(gLinear, saturate(uv - float2(0.075f, 0.0f)), 0).rgb +
                          gBloomE.SampleLevel(gLinear, saturate(uv + float2(0.075f, 0.0f)), 0).rgb) * 0.42f +
                         (gBloomE.SampleLevel(gLinear, saturate(uv - float2(0.145f, 0.0f)), 0).rgb +
                          gBloomE.SampleLevel(gLinear, saturate(uv + float2(0.145f, 0.0f)), 0).rgb) * 0.28f;
        float wPeak = max(wBridge.r, max(wBridge.g, wBridge.b));
        anam += wBridge * (smoothstep(0.16f, 0.54f, wPeak) * 0.55f);

        float3 streakTint = lerp(float3(0.20f, 0.72f, 1.38f), float3(1.26f, 0.76f, 0.30f),
                                 saturate((anam.r - anam.b) * 1.35f + 0.32f));
        float3 streak = anam * streakTint * 0.88f;
        streak = streak / (1.0f + streak * 0.55f);
        col += streak;

        float lumA = dot(col, float3(0.299f, 0.587f, 0.114f));
        float3 cineSh = float3(0.015f, 0.068f, 0.094f) * saturate((0.42f - lumA) / 0.42f);
        float3 cineHi = float3(0.078f, 0.038f, 0.010f) * saturate((lumA - 0.52f) / 0.48f);
        col = saturate((col - 0.5f) * 1.09f + 0.5f + cineSh + cineHi);
        // Subtle 2.4% widescreen cinematic letterbox edge polish (top & bottom)
        float letterbox = saturate(smoothstep(0.027f, 0.021f, uv.y) + smoothstep(0.973f, 0.979f, uv.y));
        col = lerp(col, col * 0.14f, letterbox);
    } else if (artStyle == 4) {
        // 4. Sumi-e Noir: Graphic monochrome charcoal/rice-paper contrast + selective Cinnabar Red / Cyan / Imperial Gold focal pop
        float lumN = dot(col, float3(0.299f, 0.587f, 0.114f));
        float sCurve = smoothstep(0.05f, 0.92f, lumN);
        float noirL = saturate(lerp(lumN, sCurve * sCurve * (3.0f - 2.0f * sCurve), 0.72f) * 1.06f);
        float paperG = 0.97f + 0.06f * ValueNoise2D(uv * float2(140.0f, 110.0f));
        float3 mono = lerp(float3(0.035f, 0.038f, 0.045f), float3(0.95f, 0.93f, 0.88f), noirL) * paperG;
        float edgeN = ComputeSobelEdge(uv, uP4.zw * 1.10f);
        mono *= 1.0f - smoothstep(0.30f, 0.75f, edgeN) * 0.34f;

        float cRed  = smoothstep(0.16f, 0.38f, col.r - max(col.g, col.b));
        float cCyan = smoothstep(0.16f, 0.40f, min(col.g, col.b) - col.r);
        float cGold = smoothstep(0.24f, 0.48f, min(col.r, col.g) - col.b) * smoothstep(0.45f, 0.75f, col.r) * (1.0f - cRed * 0.6f);
        float focalKeep = saturate(max(cRed, max(cCyan, cGold)));
        float3 vividFocal = saturate(lerp(lumN.xxx, col, 1.35f) * 1.08f);
        col = lerp(mono, vividFocal, focalKeep * 0.92f);
    }

    // Organic Xuan scroll ink-bleed border vignette
    float2 vcInk = uv * 2.0f - 1.0f;
    float edgeR = max(abs(vcInk.x), abs(vcInk.y));
    float borderNoise = ValueNoise2D(uv * float2(14.0f, 10.0f)) * 0.13f;
    float scrollEdge = smoothstep(0.80f, 1.06f, edgeR + borderNoise);
    float3 borderCol = isAstralObservatory ? float3(0.04f, 0.04f, 0.11f)
                     : (isVolcanicForge    ? float3(0.10f, 0.03f, 0.02f)
                     : (isSunkenShrine     ? float3(0.02f, 0.08f, 0.12f)
                     : (isBambooMist       ? float3(0.14f, 0.24f, 0.20f)
                     : (isNight            ? float3(0.02f, 0.03f, 0.05f)
                     : (isDusk             ? float3(0.24f, 0.12f, 0.10f)
                                           : float3(0.22f, 0.25f, 0.24f))))));
    col = lerp(col, borderCol, scrollEdge * 0.24f);

    float vig = vigBase + slowMo * 0.20f;
    if (vig > 0.001f) {
        float2 vc = uv * 2.0f - 1.0f;
        col *= saturate(1.0f - dot(vc, vc) * vig * 0.40f);
    }

    // Wave 4 Anti-Glare: Refined Nine Sols graphic ink-contrast impact punch (zero harsh white-out eye strain)
    float impactFrame = saturate(uP8.w);
    if (impactFrame > 0.001f) {
        float2 iVec = uv - 0.5f;
        float iRad = length(iVec * float2(max(0.5f, uP0.y), 1.0f));
        float iEdge = smoothstep(0.18f, 0.90f, iRad);
        float2 iDir = normalize(iVec + float2(1e-5f, 0.0f)) * (impactFrame * iEdge * 0.0042f);
        float iR = gScene.SampleLevel(gLinear, saturate(uv + iDir), 0).r;
        float iB = gScene.SampleLevel(gLinear, saturate(uv - iDir), 0).b;
        col.r = lerp(col.r, saturate(iR), iEdge * impactFrame * 0.55f);
        col.b = lerp(col.b, saturate(iB), iEdge * impactFrame * 0.55f);
        float peakCut = smoothstep(0.45f, 0.92f, impactFrame);
        float iLum = dot(col, float3(0.299f, 0.587f, 0.114f));
        float sCurveI = smoothstep(0.08f, 0.88f, iLum);
        float3 inkPunch = lerp(col * 0.62f, saturate(col * 1.12f), sCurveI);
        col = lerp(col, inkPunch, peakCut * lerp(0.32f, 0.54f, iEdge));
        col += float3(0.96f, 0.92f, 0.82f) * (impactFrame * (0.032f + 0.068f * iEdge));
    }
    return float4(saturate(col), 1.0f);
}
)";

    bool CompileHlsl(const char* src, const char* entry, const char* target, ComPtr<ID3DBlob>& outBlob) {
        ComPtr<ID3DBlob> err;
        UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;
        HRESULT hr = D3DCompile(src, std::strlen(src), nullptr, nullptr, nullptr, entry, target, flags, 0, &outBlob, &err);
        if (FAILED(hr) || !outBlob) {
            if (err) {
                OutputDebugStringA((const char*)err->GetBufferPointer());
            }
            return false;
        }
        return true;
    }

    void ReleaseSceneAndBloomTargets() {
        g_sceneSRV.Reset();
        g_sceneRTV.Reset();
        g_sceneTex.Reset();
        g_hdrComposeSRV.Reset();
        g_hdrComposeRTV.Reset();
        g_hdrComposeTex.Reset();
        g_litSRV.Reset();
        g_litRTV.Reset();
        g_litTex.Reset();
        g_occluderSRV.Reset();
        g_occluderRTV.Reset();
        g_occluderTex.Reset();
        for (int i = 0; i < 2; ++i) {
            g_bloomHalfSRV[i].Reset();
            g_bloomHalfRTV[i].Reset();
            g_bloomHalfTex[i].Reset();
            g_bloomQuarterSRV[i].Reset();
            g_bloomQuarterRTV[i].Reset();
            g_bloomQuarterTex[i].Reset();
            g_bloomEighthSRV[i].Reset();
            g_bloomEighthRTV[i].Reset();
            g_bloomEighthTex[i].Reset();
        }
        g_rtVpW = 0;
        g_rtVpH = 0;
    }

    bool CreateRenderTargetPair(int w, int h, DXGI_FORMAT fmt,
                                ComPtr<ID3D11Texture2D>& tex,
                                ComPtr<ID3D11RenderTargetView>& rtv,
                                ComPtr<ID3D11ShaderResourceView>& srv) {
        tex.Reset();
        rtv.Reset();
        srv.Reset();
        D3D11_TEXTURE2D_DESC td{};
        td.Width = (UINT)std::max(1, w);
        td.Height = (UINT)std::max(1, h);
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = fmt;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(g_device->CreateTexture2D(&td, nullptr, &tex))) return false;
        if (FAILED(g_device->CreateRenderTargetView(tex.Get(), nullptr, &rtv))) return false;
        if (FAILED(g_device->CreateShaderResourceView(tex.Get(), nullptr, &srv))) return false;
        return true;
    }

    bool EnsureSceneAndBloomTargets(int vpW, int vpH) {
        vpW = std::max(1, vpW);
        vpH = std::max(1, vpH);
        if (g_sceneRTV && g_hdrComposeRTV && g_litRTV && g_occluderRTV && g_rtVpW == vpW && g_rtVpH == vpH) return true;
        if (!g_device) return false;

        ID3D11ShaderResourceView* nullSrvs[kMaxPostSrvs]{};
        g_ctx->PSSetShaderResources(0, kMaxPostSrvs, nullSrvs);
        ReleaseSceneAndBloomTargets();

        const DXGI_FORMAT hdrFmt = DXGI_FORMAT_R16G16B16A16_FLOAT;
        const int hw = std::max(1, vpW / 2), hh = std::max(1, vpH / 2);
        const int qw = std::max(1, vpW / 4), qh = std::max(1, vpH / 4);
        const int ew = std::max(1, vpW / 8), eh = std::max(1, vpH / 8);
        if (!CreateRenderTargetPair(vpW, vpH, hdrFmt, g_sceneTex, g_sceneRTV, g_sceneSRV)) return false;
        if (!CreateRenderTargetPair(vpW, vpH, hdrFmt, g_hdrComposeTex, g_hdrComposeRTV, g_hdrComposeSRV)) return false;
        if (!CreateRenderTargetPair(vpW, vpH, hdrFmt, g_litTex, g_litRTV, g_litSRV)) return false;
        if (!CreateRenderTargetPair(hw, hh, DXGI_FORMAT_R8G8_UNORM, g_occluderTex, g_occluderRTV, g_occluderSRV)) return false;
        for (int i = 0; i < 2; ++i) {
            if (!CreateRenderTargetPair(hw, hh, hdrFmt, g_bloomHalfTex[i], g_bloomHalfRTV[i], g_bloomHalfSRV[i])) return false;
            if (!CreateRenderTargetPair(qw, qh, hdrFmt, g_bloomQuarterTex[i], g_bloomQuarterRTV[i], g_bloomQuarterSRV[i])) return false;
            if (!CreateRenderTargetPair(ew, eh, hdrFmt, g_bloomEighthTex[i], g_bloomEighthRTV[i], g_bloomEighthSRV[i])) return false;
        }
        g_rtVpW = vpW;
        g_rtVpH = vpH;
        return true;
    }

    bool CreateBackBufferRTV() {
        g_backBufferRTV.Reset();
        ComPtr<ID3D11Texture2D> bb;
        if (FAILED(g_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), &bb))) return false;
        if (FAILED(g_device->CreateRenderTargetView(bb.Get(), nullptr, &g_backBufferRTV))) return false;
        return true;
    }

    void ApplyOrthoCB(float vw, float vh) {
        if (!g_ctx || !g_cbOrtho) return;
        const bool isCyberInkPass = g_inHdrComposePass || (g_inScenePass && g_postFx.retroFilter == 8);
        const float addMul = isCyberInkPass ? 1.30f : 1.55f;
        const float emissiveMul = (!g_inOccluderPass && (g_inScenePass || g_inHdrComposePass) && g_additiveBlend) ? addMul : 1.0f;
        if (vw == g_lastCbOrthoW && vh == g_lastCbOrthoH && emissiveMul == g_lastCbEmissive) return;
        D3D11_MAPPED_SUBRESOURCE ms{};
        if (SUCCEEDED(g_ctx->Map(g_cbOrtho.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) {
            CbOrtho* cb = (CbOrtho*)ms.pData;
            cb->scaleX = (vw > 0.001f) ? (2.0f / vw) : 1.0f;
            cb->scaleY = (vh > 0.001f) ? (-2.0f / vh) : -1.0f;
            cb->pad0 = emissiveMul;
            cb->pad1 = 0.0f;
            g_ctx->Unmap(g_cbOrtho.Get(), 0);
            g_lastCbOrthoW = vw;
            g_lastCbOrthoH = vh;
            g_lastCbEmissive = emissiveMul;
        }
    }

    void ResetBoundTexSlots() {
        for (int s = 0; s < kMaxTexSlots; ++s) g_boundTexSlots[s] = UINT32_MAX;
    }

    void BindSpritePipeline() {
        if (!g_ctx) return;
        ID3D11Buffer* vb = g_vb.Get();
        UINT stride = sizeof(BatchVertex);
        UINT offset = 0;
        g_ctx->IASetInputLayout(g_spriteLayout.Get());
        g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        g_ctx->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
        g_ctx->IASetIndexBuffer(g_ib.Get(), DXGI_FORMAT_R16_UINT, 0);
        g_ctx->VSSetShader(g_vsSprite.Get(), nullptr, 0);
        g_ctx->PSSetShader(g_psSprite.Get(), nullptr, 0);
        ID3D11Buffer* cb = g_cbOrtho.Get();
        g_ctx->VSSetConstantBuffers(0, 1, &cb);
        g_ctx->PSSetConstantBuffers(0, 1, &cb);
        g_ctx->RSSetState(g_rasterState.Get());
        g_ctx->OMSetDepthStencilState(g_depthState.Get(), 0);
        g_ctx->OMSetBlendState(g_additiveBlend ? g_blendAdditive.Get() : g_blendAlpha.Get(), nullptr, 0xFFFFFFFF);
        ID3D11SamplerState* samps[2] = { g_samplerLinear.Get(), g_samplerPoint.Get() };
        g_ctx->PSSetSamplers(0, 2, samps);
        ResetBoundTexSlots();
    }

    bool InitD3D11() {
        UINT createFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
        D3D_FEATURE_LEVEL reqLevels[] = {
            D3D_FEATURE_LEVEL_11_1,
            D3D_FEATURE_LEVEL_11_0,
            D3D_FEATURE_LEVEL_10_1,
            D3D_FEATURE_LEVEL_10_0
        };
        D3D_FEATURE_LEVEL gotLevel = D3D_FEATURE_LEVEL_10_0;
        HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createFlags,
                                       reqLevels, 4, D3D11_SDK_VERSION, &g_device, &gotLevel, &g_ctx);
        bool usedWarp = false;
        if (FAILED(hr)) {
            hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createFlags,
                                   reqLevels, 4, D3D11_SDK_VERSION, &g_device, &gotLevel, &g_ctx);
            usedWarp = true;
        }
        if (FAILED(hr) || !g_device || !g_ctx) return false;

        ComPtr<IDXGIDevice> dxgiDev;
        ComPtr<IDXGIAdapter> adapter;
        ComPtr<IDXGIFactory2> factory;
        if (FAILED(g_device.As(&dxgiDev)) || FAILED(dxgiDev->GetAdapter(&adapter)) ||
            FAILED(adapter->GetParent(__uuidof(IDXGIFactory2), &factory))) {
            return false;
        }
        factory->MakeWindowAssociation(g_hwnd, DXGI_MWA_NO_ALT_ENTER);

        g_allowTearing = false;
        ComPtr<IDXGIFactory5> factory5;
        if (SUCCEEDED(factory.As(&factory5))) {
            BOOL tearing = FALSE;
            if (SUCCEEDED(factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tearing, sizeof(tearing)))) {
                g_allowTearing = (tearing == TRUE);
            }
        }

        if (g_hwnd && !IsIconic(g_hwnd)) {
            RECT cr{};
            if (GetClientRect(g_hwnd, &cr)) {
                g_winW = std::max(1, (int)(cr.right - cr.left));
                g_winH = std::max(1, (int)(cr.bottom - cr.top));
            }
        }
        DXGI_SWAP_CHAIN_DESC1 scd{};
        scd.Width = (UINT)std::max(1, g_winW);
        scd.Height = (UINT)std::max(1, g_winH);
        scd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        scd.SampleDesc.Count = 1;
        scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        scd.BufferCount = 2;
        scd.Scaling = DXGI_SCALING_STRETCH;
        scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        scd.Flags = g_allowTearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;

        g_isFlipModel = true;
        hr = factory->CreateSwapChainForHwnd(g_device.Get(), g_hwnd, &scd, nullptr, nullptr, &g_swapChain);
        if (FAILED(hr)) {
            scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
            hr = factory->CreateSwapChainForHwnd(g_device.Get(), g_hwnd, &scd, nullptr, nullptr, &g_swapChain);
        }
        if (FAILED(hr)) {
            g_allowTearing = false;
            g_isFlipModel = false;
            scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
            scd.Flags = 0;
            hr = factory->CreateSwapChainForHwnd(g_device.Get(), g_hwnd, &scd, nullptr, nullptr, &g_swapChain);
        }
        if (FAILED(hr) || !g_swapChain) return false;

        ComPtr<IDXGISwapChain2> sc2;
        if (g_isFlipModel && SUCCEEDED(g_swapChain.As(&sc2))) {
            sc2->SetMaximumFrameLatency(1);
        }
        g_swapW = g_winW;
        g_swapH = g_winH;
        g_backendName = usedWarp ? "D3D11 (WARP)" : (g_isFlipModel ? "D3D11 (Flip)" : "D3D11");

        if (!CreateBackBufferRTV()) return false;

        // Compile embedded HLSL shaders
        ComPtr<ID3DBlob> vsSpBlob, psSpBlob, vsFsBlob, psExBlob, psBlBlob, psPostBlob;
        if (!CompileHlsl(kHlslSpriteSrc, "VS_Sprite", "vs_4_0", vsSpBlob)) return false;
        if (!CompileHlsl(kHlslSpriteSrc, "PS_Sprite", "ps_4_0", psSpBlob)) return false;
        if (FAILED(g_device->CreateVertexShader(vsSpBlob->GetBufferPointer(), vsSpBlob->GetBufferSize(), nullptr, &g_vsSprite))) return false;
        if (FAILED(g_device->CreatePixelShader(psSpBlob->GetBufferPointer(), psSpBlob->GetBufferSize(), nullptr, &g_psSprite))) return false;

        D3D11_INPUT_ELEMENT_DESC ied[4] = {
            { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 8,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 1, DXGI_FORMAT_R32_FLOAT,          0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0 }
        };
        if (FAILED(g_device->CreateInputLayout(ied, 4, vsSpBlob->GetBufferPointer(), vsSpBlob->GetBufferSize(), &g_spriteLayout))) return false;

        std::string postSrc = std::string(kHlslPostSrcA) + kHlslPostSrcA2 + kHlslPostSrcA2b + kHlslPostSrcA3 + kHlslPostSrcB + kHlslPostSrcC + kHlslPostSrcD + kHlslPostSrcE + kHlslPostSrcF + kHlslPostSrcF2 + kHlslPostSrcG + kHlslPostSrcG1b + kHlslPostSrcG2 + kHlslPostSrcH + kHlslPostSrcH2;
        ComPtr<ID3DBlob> psInkResBlob, psLightBlob, psToneBlob;
        g_shadersReady =
            CompileHlsl(postSrc.c_str(), "VS_Fullscreen", "vs_4_0", vsFsBlob) &&
            CompileHlsl(postSrc.c_str(), "PS_BloomExtract", "ps_4_0", psExBlob) &&
            CompileHlsl(postSrc.c_str(), "PS_BloomBlur", "ps_4_0", psBlBlob) &&
            CompileHlsl(postSrc.c_str(), "PS_PostComposite", "ps_4_0", psPostBlob) &&
            CompileHlsl(postSrc.c_str(), "PS_InkResolve", "ps_4_0", psInkResBlob) &&
            CompileHlsl(postSrc.c_str(), "PS_LightingAndSSR", "ps_4_0", psLightBlob) &&
            CompileHlsl(postSrc.c_str(), "PS_FinalTonemap", "ps_4_0", psToneBlob) &&
            SUCCEEDED(g_device->CreateVertexShader(vsFsBlob->GetBufferPointer(), vsFsBlob->GetBufferSize(), nullptr, &g_vsFullscreen)) &&
            SUCCEEDED(g_device->CreatePixelShader(psExBlob->GetBufferPointer(), psExBlob->GetBufferSize(), nullptr, &g_psBloomExtract)) &&
            SUCCEEDED(g_device->CreatePixelShader(psBlBlob->GetBufferPointer(), psBlBlob->GetBufferSize(), nullptr, &g_psBloomBlur)) &&
            SUCCEEDED(g_device->CreatePixelShader(psPostBlob->GetBufferPointer(), psPostBlob->GetBufferSize(), nullptr, &g_psPostComposite)) &&
            SUCCEEDED(g_device->CreatePixelShader(psInkResBlob->GetBufferPointer(), psInkResBlob->GetBufferSize(), nullptr, &g_psInkResolve)) &&
            SUCCEEDED(g_device->CreatePixelShader(psLightBlob->GetBufferPointer(), psLightBlob->GetBufferSize(), nullptr, &g_psLightingAndSSR)) &&
            SUCCEEDED(g_device->CreatePixelShader(psToneBlob->GetBufferPointer(), psToneBlob->GetBufferSize(), nullptr, &g_psFinalTonemap));

        // Dynamic ring vertex buffer + immutable quad index buffer
        D3D11_BUFFER_DESC vbd{};
        vbd.ByteWidth = (UINT)(kRingMaxQuads * 4 * sizeof(BatchVertex));
        vbd.Usage = D3D11_USAGE_DYNAMIC;
        vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        vbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(g_device->CreateBuffer(&vbd, nullptr, &g_vb))) return false;

        std::vector<uint16_t> idx(kMaxBatchQuads * 6);
        for (int i = 0; i < kMaxBatchQuads; ++i) {
            uint16_t base = (uint16_t)(i * 4);
            idx[i * 6 + 0] = base + 0;
            idx[i * 6 + 1] = base + 1;
            idx[i * 6 + 2] = base + 2;
            idx[i * 6 + 3] = base + 0;
            idx[i * 6 + 4] = base + 2;
            idx[i * 6 + 5] = base + 3;
        }
        D3D11_BUFFER_DESC ibd{};
        ibd.ByteWidth = (UINT)(idx.size() * sizeof(uint16_t));
        ibd.Usage = D3D11_USAGE_IMMUTABLE;
        ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;
        D3D11_SUBRESOURCE_DATA initIdx{ idx.data(), 0, 0 };
        if (FAILED(g_device->CreateBuffer(&ibd, &initIdx, &g_ib))) return false;

        auto makeCB = [&](UINT byteSize, ComPtr<ID3D11Buffer>& outBuf) -> bool {
            D3D11_BUFFER_DESC cbd{};
            cbd.ByteWidth = byteSize;
            cbd.Usage = D3D11_USAGE_DYNAMIC;
            cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            return SUCCEEDED(g_device->CreateBuffer(&cbd, nullptr, &outBuf));
        };
        if (!makeCB(sizeof(CbOrtho), g_cbOrtho)) return false;
        if (!makeCB(sizeof(CbBlur), g_cbBlur)) return false;
        if (!makeCB(sizeof(CbPost), g_cbPost)) return false;
        if (!makeCB(sizeof(CbLighting), g_cbLight)) return false;

        // Samplers (s0=linear clamp, s1=point clamp, s2=linear wrap for world-space material maps)
        D3D11_SAMPLER_DESC sd{};
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        if (FAILED(g_device->CreateSamplerState(&sd, &g_samplerLinear))) return false;
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        if (FAILED(g_device->CreateSamplerState(&sd, &g_samplerPoint))) return false;
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
        sd.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
        sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
        if (FAILED(g_device->CreateSamplerState(&sd, &g_samplerWrap))) return false;

        // Blend states (alpha & additive)
        D3D11_BLEND_DESC bd{};
        bd.RenderTarget[0].BlendEnable = TRUE;
        bd.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
        bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
        bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
        bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
        bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        if (FAILED(g_device->CreateBlendState(&bd, &g_blendAlpha))) return false;
        bd.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
        bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
        bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
        if (FAILED(g_device->CreateBlendState(&bd, &g_blendAdditive))) return false;

        // Rasterizer & Depth states
        D3D11_RASTERIZER_DESC rd{};
        rd.FillMode = D3D11_FILL_SOLID;
        rd.CullMode = D3D11_CULL_NONE;
        rd.DepthClipEnable = TRUE;
        if (FAILED(g_device->CreateRasterizerState(&rd, &g_rasterState))) return false;

        D3D11_DEPTH_STENCIL_DESC dsd{};
        dsd.DepthEnable = FALSE;
        dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        if (FAILED(g_device->CreateDepthStencilState(&dsd, &g_depthState))) return false;

        // 1x1 white texture for untextured solid & gradient quads
        uint32_t whitePx = 0xFFFFFFFFu;
        D3D11_TEXTURE2D_DESC wtd{};
        wtd.Width = 1;
        wtd.Height = 1;
        wtd.MipLevels = 1;
        wtd.ArraySize = 1;
        wtd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        wtd.SampleDesc.Count = 1;
        wtd.Usage = D3D11_USAGE_IMMUTABLE;
        wtd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA winit{ &whitePx, 4, 0 };
        if (FAILED(g_device->CreateTexture2D(&wtd, &winit, &g_whiteTex))) return false;
        if (FAILED(g_device->CreateShaderResourceView(g_whiteTex.Get(), nullptr, &g_whiteSRV))) return false;

        UpdateViewportRect();
        if (g_shadersReady) {
            EnsureSceneAndBloomTargets(g_vpW, g_vpH);
        }
        g_ringCursorQuads = 0;
        g_orthoValid = false;
        BindSpritePipeline();
        return true;
    }

    Texture CreateD3DTextureInternal(const uint8_t* rgba, int w, int h, bool nearestFilter) {
        Texture tex{};
        if (!g_device || !rgba || w <= 0 || h <= 0) return tex;
        D3D11_TEXTURE2D_DESC td{};
        td.Width = (UINT)w;
        td.Height = (UINT)h;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA initData{ rgba, (UINT)(w * 4), 0 };

        D3DTextureSlot slot;
        slot.width = w;
        slot.height = h;
        slot.nearest = nearestFilter;
        slot.alive = true;
        if (FAILED(g_device->CreateTexture2D(&td, &initData, &slot.tex))) return tex;
        if (FAILED(g_device->CreateShaderResourceView(slot.tex.Get(), nullptr, &slot.srv))) return tex;

        uint32_t id = 0;
        if (!g_freeTexIds.empty()) {
            id = g_freeTexIds.back();
            g_freeTexIds.pop_back();
            g_textures[id] = std::move(slot);
        } else {
            id = (uint32_t)g_textures.size();
            g_textures.push_back(std::move(slot));
        }
        tex.id = id;
        tex.width = w;
        tex.height = h;
        return tex;
    }

    void FlushBatchInternal() {
        if (g_batchQuadCount <= 0 || !g_ctx || !g_vb) return;
        const int numQuads = g_batchQuadCount;

        bool needBind = false;
        ID3D11ShaderResourceView* srvs[kMaxTexSlots]{};
        for (int s = 0; s < kMaxTexSlots; ++s) {
            uint32_t tid = (s > 0 && s < g_batchTexSlotCount) ? g_batchTexSlots[s] : 0;
            bool valid = (tid > 0 && tid < g_textures.size() && g_textures[tid].alive);
            uint32_t eff = valid ? tid : 0;
            srvs[s] = valid ? g_textures[eff].srv.Get() : g_whiteSRV.Get();
            if (eff != g_boundTexSlots[s]) {
                needBind = true;
                g_boundTexSlots[s] = eff;
            }
        }
        if (needBind) {
            g_ctx->PSSetShaderResources(0, kMaxTexSlots, srvs);
            g_curFrameStats.texSwitches++;
        }

        D3D11_MAP mapType = D3D11_MAP_WRITE_NO_OVERWRITE;
        if (g_ringCursorQuads + numQuads > kRingMaxQuads) {
            g_ringCursorQuads = 0;
            mapType = D3D11_MAP_WRITE_DISCARD;
            g_curFrameStats.vbDiscards++;
        }
        D3D11_MAPPED_SUBRESOURCE ms{};
        if (SUCCEEDED(g_ctx->Map(g_vb.Get(), 0, mapType, 0, &ms))) {
            BatchVertex* dst = (BatchVertex*)ms.pData + (size_t)g_ringCursorQuads * 4;
            std::memcpy(dst, g_batchVerts, (size_t)numQuads * 4 * sizeof(BatchVertex));
            g_ctx->Unmap(g_vb.Get(), 0);
            g_ctx->DrawIndexed((UINT)(numQuads * 6), 0, g_ringCursorQuads * 4);
            g_ringCursorQuads += numQuads;
            g_curFrameStats.drawCalls++;
            g_curFrameStats.quadsSubmitted += (uint32_t)numQuads;
        }
        g_batchQuadCount = 0;
        g_batchTexSlotCount = 1;
    }

    void RunBlurPass(ID3D11ShaderResourceView* srcSRV, ID3D11RenderTargetView* dstRTV,
                     int dstW, int dstH, float texelX, float texelY,
                     ID3D11PixelShader* ps, float threshold = 0.0f, float knee = 0.0f) {
        ID3D11ShaderResourceView* nullSrvs[3] = { nullptr, nullptr, nullptr };
        g_ctx->PSSetShaderResources(0, 3, nullSrvs);
        g_ctx->OMSetRenderTargets(1, &dstRTV, nullptr);

        D3D11_VIEWPORT vp{ 0.0f, 0.0f, (float)dstW, (float)dstH, 0.0f, 1.0f };
        g_ctx->RSSetViewports(1, &vp);

        D3D11_MAPPED_SUBRESOURCE ms{};
        if (SUCCEEDED(g_ctx->Map(g_cbBlur.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) {
            CbBlur* cb = (CbBlur*)ms.pData;
            cb->texelX = texelX;
            cb->texelY = texelY;
            cb->threshold = threshold;
            cb->knee = knee;
            g_ctx->Unmap(g_cbBlur.Get(), 0);
        }
        g_ctx->PSSetShader(ps, nullptr, 0);
        ID3D11Buffer* cb = g_cbBlur.Get();
        g_ctx->PSSetConstantBuffers(0, 1, &cb);
        g_ctx->PSSetShaderResources(0, 1, &srcSRV);
        g_ctx->Draw(3, 0);
        g_curFrameStats.postPasses++;
    }

    float AcquireTexSlot(bool textured, uint32_t texId) {
        if (!textured || texId == 0 || texId >= g_textures.size() || !g_textures[texId].alive) {
            if (g_batchQuadCount >= kMaxBatchQuads) FlushBatchInternal();
            return 0.0f;
        }
        int found = -1;
        for (int s = 1; s < g_batchTexSlotCount; ++s) {
            if (g_batchTexSlots[s] == texId) { found = s; break; }
        }
        if (found < 0) {
            if (g_batchTexSlotCount >= kMaxTexSlots || g_batchQuadCount >= kMaxBatchQuads) {
                FlushBatchInternal();
            }
            found = g_batchTexSlotCount++;
            g_batchTexSlots[found] = texId;
        } else if (g_batchQuadCount >= kMaxBatchQuads) {
            FlushBatchInternal();
            found = g_batchTexSlotCount++;
            g_batchTexSlots[found] = texId;
        }
        return (float)(g_textures[texId].nearest ? (found + 8) : found);
    }

    void PushQuadToBatch(bool textured, uint32_t texId,
                         float x0, float y0, float x1, float y1,
                         float x2, float y2, float x3, float y3,
                         float u0, float v0, float u1, float v1,
                         const Color4& col) {
        const float ts = AcquireTexSlot(textured, texId);
        BatchVertex* v = &g_batchVerts[g_batchQuadCount * 4];
        v[0] = { x0, y0, u0, v0, col.r, col.g, col.b, col.a, ts };
        v[1] = { x1, y1, u1, v0, col.r, col.g, col.b, col.a, ts };
        v[2] = { x2, y2, u1, v1, col.r, col.g, col.b, col.a, ts };
        v[3] = { x3, y3, u0, v1, col.r, col.g, col.b, col.a, ts };
        g_batchQuadCount++;
    }

    void PushGradientQuadToBatch(float x, float y, float w, float h,
                                 const Color4& c0, const Color4& c1,
                                 const Color4& c2, const Color4& c3) {
        if (g_batchQuadCount >= kMaxBatchQuads) {
            FlushBatchInternal();
        }
        BatchVertex* v = &g_batchVerts[g_batchQuadCount * 4];
        v[0] = { x,     y,     0.0f, 0.0f, c0.r, c0.g, c0.b, c0.a, 0.0f };
        v[1] = { x + w, y,     0.0f, 0.0f, c1.r, c1.g, c1.b, c1.a, 0.0f };
        v[2] = { x + w, y + h, 0.0f, 0.0f, c2.r, c2.g, c2.b, c2.a, 0.0f };
        v[3] = { x,     y + h, 0.0f, 0.0f, c3.r, c3.g, c3.b, c3.a, 0.0f };
        g_batchQuadCount++;
    }

    void PushColoredQuadToBatch(float x0, float y0, const Color4& c0,
                                float x1, float y1, const Color4& c1,
                                float x2, float y2, const Color4& c2,
                                float x3, float y3, const Color4& c3) {
        if (g_batchQuadCount >= kMaxBatchQuads) {
            FlushBatchInternal();
        }
        BatchVertex* v = &g_batchVerts[g_batchQuadCount * 4];
        v[0] = { x0, y0, 0.0f, 0.0f, c0.r, c0.g, c0.b, c0.a, 0.0f };
        v[1] = { x1, y1, 0.0f, 0.0f, c1.r, c1.g, c1.b, c1.a, 0.0f };
        v[2] = { x2, y2, 0.0f, 0.0f, c2.r, c2.g, c2.b, c2.a, 0.0f };
        v[3] = { x3, y3, 0.0f, 0.0f, c3.r, c3.g, c3.b, c3.a, 0.0f };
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
            g_pendingResize = true;
            UpdateViewportRect();
            if (!g_inSizeMove && (wParam == SIZE_MAXIMIZED || wParam == SIZE_RESTORED) && g_hwnd) {
                RefreshDisplayHz(false);
            }
            return 0;
        case WM_SYSCOMMAND:
            if ((wParam & 0xFFF0) == SC_KEYMENU && lParam == 0) {
                return 0; // Prevent bare Alt tap/release from activating window menu & pausing game loop
            }
            return DefWindowProcA(hwnd, msg, wParam, lParam);
        case WM_IME_SETCONTEXT:
            return DefWindowProcA(hwnd, msg, wParam, lParam & ~0x0000000FL);
        case WM_IME_STARTCOMPOSITION:
            return 0;
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            // Preserve Alt+F4 close & Alt+Space system menu!
            if (msg == WM_SYSKEYDOWN && (wParam == VK_F4 || wParam == VK_SPACE)) {
                return DefWindowProcA(hwnd, msg, wParam, lParam);
            }
            if (wParam == VK_PROCESSKEY) {
                return 0;
            }
            if (wParam < 256) {
                if ((lParam & (1 << 30)) == 0) {
                    g_keysPressed[wParam] = true;
                    if (wParam != VK_LBUTTON && wParam != VK_RBUTTON && wParam != VK_MBUTTON &&
                        wParam != VK_XBUTTON1 && wParam != VK_XBUTTON2) {
                        g_lastPressedVk = (int)wParam;
                    }
                    g_anyKeyOrMouseInput = true;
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
            g_anyKeyOrMouseInput = true;
            return 0;
        }
        case WM_LBUTTONDOWN:
            UpdateMousePosFromLParam(lParam);
            SetCapture(hwnd);
            g_mouseDown[0] = true;
            g_mousePressed[0] = true;
            g_anyKeyOrMouseInput = true;
            return 0;
        case WM_LBUTTONUP:
            UpdateMousePosFromLParam(lParam);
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
            g_anyKeyOrMouseInput = true;
            return 0;
        case WM_RBUTTONUP:
            UpdateMousePosFromLParam(lParam);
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
            g_anyKeyOrMouseInput = true;
            return 0;
        case WM_MBUTTONUP:
            UpdateMousePosFromLParam(lParam);
            g_mouseDown[2] = false;
            if (!g_mouseDown[0] && !g_mouseDown[1] && !g_mouseDown[2] && GetCapture() == hwnd) {
                ReleaseCapture();
            }
            return 0;
        case WM_CAPTURECHANGED:
            std::memset(g_mouseDown, 0, sizeof(g_mouseDown));
            std::memset(g_mousePrev, 0, sizeof(g_mousePrev));
            std::memset(g_mousePressed, 0, sizeof(g_mousePressed));
            return 0;
        case WM_DISPLAYCHANGE:
            RefreshDisplayHz(true);
            return 0;
        case WM_ENTERSIZEMOVE:
            g_inSizeMove = true;
            ResetInputState(hwnd, false, false);
            QueryPerformanceCounter(&g_lastTime);
            return 0;
        case WM_EXITSIZEMOVE:
            g_inSizeMove = false;
            ResetInputState(hwnd, false, false);
            RefreshDisplayHz(true);
            QueryPerformanceCounter(&g_lastTime);
            return 0;
        case WM_SETFOCUS:
            g_windowFocused = true;
            return 0;
        case WM_KILLFOCUS:
            g_windowFocused = false;
            ResetInputState(hwnd, true, true);
            return 0;
        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE) {
                g_windowFocused = false;
                ResetInputState(hwnd, true, true);
            } else {
                g_windowFocused = true;
            }
            return DefWindowProcA(hwnd, msg, wParam, lParam);
        case WM_ACTIVATEAPP:
            g_windowFocused = (wParam != FALSE);
            if (wParam == FALSE) {
                ResetInputState(hwnd, true, true);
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
        std::vector<uint8_t> maskBuf;
        std::vector<uint8_t> rowMaxBuf;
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
            maskBuf.clear();
            rowMaxBuf.clear();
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

    bool IsKnownLatinOnlyTtf(const std::string& ttfPath) {
        static constexpr const char* kLatinOnly[5] = {
            "Nunito-Bold.ttf", "Outfit-Bold.ttf", "Fredoka-SemiBold.ttf",
            "JetBrainsMono-Bold.ttf", "Silkscreen-Regular.ttf"
        };
        for (const char* lo : kLatinOnly) {
            if (ttfPath.find(lo) != std::string::npos) return true;
        }
        return false;
    }

    bool IsKnownCjkSystemFamily(const std::string& systemFamily) {
        return systemFamily == "Microsoft YaHei UI" || systemFamily == "Microsoft YaHei" ||
               systemFamily == "SimHei" || systemFamily == "SimSun";
    }

    struct GlyphEffectParams {
        int outlineR = 0;
        int shDx = 0;
        int shDy = 0;
        int pad = 1;
        float shMul = 0.0f;
        float outlineMaxA = 0.0f;
    };

    GlyphEffectParams ComputeGlyphEffectParams(int targetPxH, int effectMode) {
        GlyphEffectParams fx;
        if (effectMode == 1) { // SHADOW
            fx.shDx = std::max(1, targetPxH / 18);
            fx.shDy = std::max(1, targetPxH / 14);
            fx.shMul = 0.78f;
        } else if (effectMode == 2) { // THIN
            fx.outlineR = std::max(1, targetPxH / 15);
            fx.outlineMaxA = 235.0f;
        } else if (effectMode == 3) { // BOLD
            fx.outlineR = std::max(2, targetPxH / 10);
            fx.outlineMaxA = 245.0f;
            fx.shDx = std::max(1, targetPxH / 18);
            fx.shDy = std::max(1, targetPxH / 14);
            fx.shMul = 0.62f;
        }
        fx.pad = std::max(fx.outlineR, std::max(fx.shDx, fx.shDy)) + 1;
        return fx;
    }

    void BuildOutlineDisk(int outlineR, std::vector<std::pair<int, int>>& outDisk) {
        outDisk.clear();
        if (outlineR <= 0) return;
        for (int dy = -outlineR; dy <= outlineR; ++dy) {
            for (int dx = -outlineR; dx <= outlineR; ++dx) {
                if (dx * dx + dy * dy <= outlineR * outlineR) outDisk.push_back({ dx, dy });
            }
        }
        std::sort(outDisk.begin(), outDisk.end(), [](const auto& a, const auto& b) {
            return (a.first * a.first + a.second * a.second) < (b.first * b.first + b.second * b.second);
        });
    }

    int ChooseGdiFontStyle(Gdiplus::FontFamily* fam, bool isPrivateTtf) {
        if (isPrivateTtf) {
            if (fam->IsStyleAvailable(Gdiplus::FontStyleRegular)) return Gdiplus::FontStyleRegular;
            if (fam->IsStyleAvailable(Gdiplus::FontStyleBold)) return Gdiplus::FontStyleBold;
        } else {
            if (fam->IsStyleAvailable(Gdiplus::FontStyleBold)) return Gdiplus::FontStyleBold;
            if (fam->IsStyleAvailable(Gdiplus::FontStyleRegular)) return Gdiplus::FontStyleRegular;
        }
        return Gdiplus::FontStyleRegular;
    }

    bool CompositeScratchBitmapToRgba(Gdiplus::Bitmap& bmp, int scratchW, int finalGlyphH,
                                      const GlyphEffectParams& fx,
                                      const std::vector<std::pair<int, int>>& disk,
                                      std::vector<uint8_t>& mask,
                                      std::vector<uint8_t>& rowMax,
                                      std::vector<uint8_t>& outRgba,
                                      int& outCropX0, int& outGw, int& outMinX, int& outMaxX) {
        Gdiplus::Rect rect(0, 0, scratchW, finalGlyphH);
        Gdiplus::BitmapData bd{};
        if (bmp.LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bd) != Gdiplus::Ok) {
            return false;
        }
        int minX = scratchW, maxX = -1, minY = finalGlyphH, maxY = -1;
        mask.assign((size_t)scratchW * (size_t)finalGlyphH, 0);
        rowMax.assign((size_t)finalGlyphH, 0);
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
        bmp.UnlockBits(&bd);

        if (maxX < minX || maxY < minY) {
            return false;
        }

        const int pad = fx.pad;
        const int cropX0 = std::max(0, minX - pad);
        const int cropX1 = std::min(scratchW - 1, maxX + pad);
        const int cropY0 = std::max(0, minY - pad);
        const int cropY1 = std::min(finalGlyphH - 1, maxY + pad);
        const int gw = cropX1 - cropX0 + 1;
        outRgba.assign((size_t)gw * (size_t)finalGlyphH * 4, 0);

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
                if (fx.shMul > 0.0f) {
                    int ssx = sx - fx.shDx;
                    int ssy = y - fx.shDy;
                    if (ssx >= 0 && ssx < scratchW && ssy >= 0 && ssy < finalGlyphH) {
                        shA = (float)mask[(size_t)ssy * scratchW + ssx] * fx.shMul;
                    }
                }

                float outA = 0.0f;
                if (fx.outlineR > 0) {
                    uint8_t m = 0;
                    for (const auto& o : disk) {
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
                    outA = (float)m * (fx.outlineMaxA / 255.0f);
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
        outCropX0 = cropX0;
        outGw = gw;
        outMinX = minX;
        outMaxX = maxX;
        return true;
    }

    bool CheckFontSupportsCjk(const std::string& ttfPath, const std::string& systemFamily, Gdiplus::FontFamily* fam) {
        if (!fam || !fam->IsAvailable()) return false;
        if (!ttfPath.empty()) {
            if (IsKnownLatinOnlyTtf(ttfPath)) return false;
        } else {
            if (systemFamily == "Bahnschrift") return false;
            if (IsKnownCjkSystemFamily(systemFamily)) return true;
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
        if (bm1.LockBits(&rc, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &d1) == Gdiplus::Ok) {
            if (bm2.LockBits(&rc, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &d2) == Gdiplus::Ok) {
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
                bm2.UnlockBits(&d2);
            }
            bm1.UnlockBits(&d1);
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
                    g_cjkScratch.Reset();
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
    g_running = true;
    g_winW = width;
    g_winH = height;
    g_focusLostFlag = false;
    g_cursorVisible = true;
    g_additiveBlend = false;
    g_inSizeMove = false;
    g_windowFocused = true;
    g_lastMonitor = nullptr;
    g_frameIndex = 0;
    std::memset(g_frameTimeHist, 0, sizeof(g_frameTimeHist));
    g_frameTimeHistHead = 0;

    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    Gdiplus::GdiplusStartup(&g_gdiplusToken, &gdiplusStartupInput, nullptr);

    HINSTANCE hInst = GetModuleHandleA(nullptr);
    HICON hIconBig = (HICON)LoadImageA(hInst, MAKEINTRESOURCEA(101), IMAGE_ICON,
                                       GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
    HICON hIconSmall = (HICON)LoadImageA(hInst, MAKEINTRESOURCEA(101), IMAGE_ICON,
                                         GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    WNDCLASSA wc{};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = hIconBig;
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
    if (hIconBig)   SendMessageA(g_hwnd, WM_SETICON, ICON_BIG,   (LPARAM)hIconBig);
    if (hIconSmall) SendMessageA(g_hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIconSmall);
    DisableWindowIme(g_hwnd);

    if (!InitD3D11()) {
        Shutdown();
        return false;
    }

    if (timeBeginPeriod(1) == TIMERR_NOERROR) {
        g_timerPeriodSet = true;
    }
    RefreshDisplayHz(true);
    SetVSync(true);

    QueryPerformanceFrequency(&g_freq);
    QueryPerformanceCounter(&g_startTime);
    g_lastTime = g_startTime;
    g_frameStart = g_startTime;
    InitXInput();
    return true;
}

void Shutdown() {
    if (g_inScenePass) g_inScenePass = false;
    g_batchQuadCount = 0;
    if (!g_cursorVisible) {
        g_cursorVisible = true;
        ShowCursor(TRUE);
    }
    StopGamepadRumble();
    if (g_xinputDll) {
        FreeLibrary(g_xinputDll);
        g_xinputDll = nullptr;
        g_xinputGetState = nullptr;
        g_xinputSetState = nullptr;
    }
    if (g_imm32Dll) {
        FreeLibrary(g_imm32Dll);
        g_imm32Dll = nullptr;
    }
    if (g_timerPeriodSet) {
        timeEndPeriod(1);
        g_timerPeriodSet = false;
    }

    if (g_ctx) {
        g_ctx->ClearState();
        g_ctx->Flush();
    }
    g_textures.clear();
    g_textures.resize(1);
    g_freeTexIds.clear();
    g_stagingTex.Reset();
    g_stagingW = g_stagingH = 0;
    ReleaseSceneAndBloomTargets();
    g_backBufferRTV.Reset();
    g_whiteSRV.Reset();
    g_whiteTex.Reset();
    g_depthState.Reset();
    g_rasterState.Reset();
    g_blendAdditive.Reset();
    g_blendAlpha.Reset();
    g_samplerWrap.Reset();
    g_samplerPoint.Reset();
    g_samplerLinear.Reset();
    g_matStoneTexId = 0;
    g_matCausticTexId = 0;
    g_matCloudTexId = 0;
    g_matWoodTexId = 0;
    g_matMetalTexId = 0;
    g_cbLight.Reset();
    g_cbPost.Reset();
    g_cbBlur.Reset();
    g_cbOrtho.Reset();
    g_ib.Reset();
    g_vb.Reset();
    g_psFinalTonemap.Reset();
    g_psLightingAndSSR.Reset();
    g_psInkResolve.Reset();
    g_psPostComposite.Reset();
    g_psBloomBlur.Reset();
    g_psBloomExtract.Reset();
    g_vsFullscreen.Reset();
    g_spriteLayout.Reset();
    g_psSprite.Reset();
    g_vsSprite.Reset();
    g_swapChain.Reset();
    g_ctx.Reset();
    g_device.Reset();
    g_shadersReady = false;
    g_orthoValid = false;
    g_lastCbOrthoW = -1.0f;
    g_lastCbOrthoH = -1.0f;
    g_lastCbEmissive = -1.0f;
    ResetBoundTexSlots();

    if (g_hwnd) {
        DestroyWindow(g_hwnd);
        g_hwnd = nullptr;
    }
    g_cjkScratch.Reset();
    g_orthoValid = false;
    g_privFontCache.clear();
    g_cjkSupportCache.clear();
    g_cjkFamilyResolved = false;
    g_resolvedCjkFamily.clear();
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
    g_lastPressedVk = 0;
    g_anyKeyOrMouseInput = false;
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
        const float sampleMs = std::max(0.05f, std::min(250.0f, (float)(rawDt * 1000.0)));
        g_frameTimeHist[g_frameTimeHistHead] = sampleMs;
        g_frameTimeHistHead = (g_frameTimeHistHead + 1) % kFrameHistoryCount;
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

    ReconcileStuckKeys();
    PollXInput();
    return g_running;
}

void BeginFrame(float r, float g, float b) {
    g_frameIndex++;
    g_curFrameStats = RenderFrameStats{};
    g_batchQuadCount = 0;
    g_batchTexSlotCount = 1;
    g_inOccluderPass = false;
    g_inScenePass = false;
    g_inHdrComposePass = false;
    if (g_hwnd && !IsIconic(g_hwnd)) {
        RECT cr{};
        if (GetClientRect(g_hwnd, &cr)) {
            int cw = std::max(1, (int)(cr.right - cr.left));
            int ch = std::max(1, (int)(cr.bottom - cr.top));
            if (cw != g_winW || ch != g_winH) {
                g_winW = cw;
                g_winH = ch;
                g_pendingResize = true;
            }
        }
    }
    UpdateViewportRect();

    if (g_swapChain && g_device && g_ctx && (g_pendingResize || g_winW != g_swapW || g_winH != g_swapH)) {
        g_pendingResize = false;
        if (g_winW >= 1 && g_winH >= 1) {
            g_ctx->OMSetRenderTargets(0, nullptr, nullptr);
            ID3D11ShaderResourceView* nullSrvs[3] = { nullptr, nullptr, nullptr };
            g_ctx->PSSetShaderResources(0, 3, nullSrvs);
            g_backBufferRTV.Reset();
            g_ctx->Flush();
            UINT scFlags = g_allowTearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;
            HRESULT hr = g_swapChain->ResizeBuffers(0, (UINT)g_winW, (UINT)g_winH, DXGI_FORMAT_UNKNOWN, scFlags);
            if (SUCCEEDED(hr)) {
                g_swapW = g_winW;
                g_swapH = g_winH;
            }
            CreateBackBufferRTV();
        }
    }
    if (g_shadersReady && (g_vpW != g_rtVpW || g_vpH != g_rtVpH)) {
        EnsureSceneAndBloomTargets(g_vpW, g_vpH);
    }
    if (!g_ctx || !g_backBufferRTV) return;

    ID3D11RenderTargetView* rtv = g_backBufferRTV.Get();
    g_ctx->OMSetRenderTargets(1, &rtv, nullptr);
    const float borderCol[4] = { 0.02f, 0.02f, 0.04f, 1.0f };
    g_ctx->ClearRenderTargetView(rtv, borderCol);

    D3D11_VIEWPORT vp{ (float)g_vpX, (float)g_vpY, (float)g_vpW, (float)g_vpH, 0.0f, 1.0f };
    g_ctx->RSSetViewports(1, &vp);

    g_additiveBlend = false;
    BindSpritePipeline();
    ApplyOrthoCB(g_virtW, g_virtH);
    g_orthoW = g_virtW;
    g_orthoH = g_virtH;
    g_orthoValid = true;

    // Fill game viewport background cleanly (ClearRenderTargetView ignores Viewport in D3D11)
    DrawQuad(0.0f, 0.0f, g_virtW, g_virtH, { r, g, b, 1.0f });
}

void EndFrame() {
    if (g_inOccluderPass) EndOccluderPass();
    if (g_inScenePass) EndScenePass();
    if (g_inHdrComposePass) EndHdrLightingAndCompositePass();
    FlushBatchInternal();
    g_lastFrameStats = g_curFrameStats;
    if (g_swapChain) {
        UINT syncInterval = g_vsyncEnabled ? 1u : 0u;
        UINT presentFlags = (!g_vsyncEnabled && g_allowTearing) ? DXGI_PRESENT_ALLOW_TEARING : 0u;
        g_swapChain->Present(syncInterval, presentFlags);
    }
    if (!g_frameCapEnabled) return;

    double targetSec = 0.0;
    if (!g_windowFocused) {
        targetSec = 1.0 / 30.0;
    } else if (g_vsyncEnabled && g_displayHz > 0) {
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

void SetVirtualResolution(float vw, float vh) { g_virtW = vw; g_virtH = vh; g_orthoValid = false; }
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
    g_orthoValid = false;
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
    g_curFrameStats.blendSwitches++;
    if (g_ctx) {
        g_ctx->OMSetBlendState(additive ? g_blendAdditive.Get() : g_blendAlpha.Get(), nullptr, 0xFFFFFFFF);
        ApplyOrthoCB(g_virtW, g_virtH);
    }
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
void GetFrameTimeHistory(float outMs[60], int& outHead) {
    if (!outMs) {
        outHead = 0;
        return;
    }
    std::memcpy(outMs, g_frameTimeHist, sizeof(g_frameTimeHist));
    outHead = g_frameTimeHistHead;
}
int GetDisplayRefreshRate() { return g_displayHz; }

void SetVSync(bool enabled) {
    g_vsyncEnabled = enabled;
}

double GetTimeSeconds() {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return double(now.QuadPart - g_startTime.QuadPart) / double(g_freq.QuadPart);
}

bool IsKeyDown(int vk) { return (vk >= 0 && vk < 256) ? g_keysDown[vk] : false; }
bool WasKeyPressed(int vk) { return (vk >= 0 && vk < 256) ? (g_keysPressed[vk] || (g_keysDown[vk] && !g_keysPrev[vk])) : false; }
bool WasAnyKeyOrMouseInput() { return g_anyKeyOrMouseInput; }
int GetLastPressedVk() { return g_lastPressedVk; }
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

void SetGamepadRumble(float leftLowFreq, float rightHighFreq, float durationSec) {
    const float l = std::max(0.0f, std::min(1.0f, leftLowFreq));
    const float r = std::max(0.0f, std::min(1.0f, rightHighFreq));
    const float dur = std::max(0.0f, std::min(2.0f, durationSec));
    if (dur <= 0.001f || (l <= 0.001f && r <= 0.001f)) {
        StopGamepadRumble();
        return;
    }
    if (g_rumbleTimer > 0.0f) {
        g_rumbleLeft = std::max(g_rumbleLeft, l);
        g_rumbleRight = std::max(g_rumbleRight, r);
        if (dur > g_rumbleTimer) {
            g_rumbleTimer = dur;
            g_rumbleMaxDur = std::max(g_rumbleMaxDur, dur);
        }
    } else {
        g_rumbleLeft = l;
        g_rumbleRight = r;
        g_rumbleTimer = dur;
        g_rumbleMaxDur = dur;
    }
    if (g_gamepad.connected && g_windowFocused && (!g_hwnd || GetForegroundWindow() == g_hwnd)) {
        ApplyXInputVibration(g_rumbleLeft, g_rumbleRight);
        g_rumbleActive = true;
    }
}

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
    return CreateD3DTextureInternal(rgba.data(), w, h, false);
}

Texture CreateTextureFromRGBA(const uint8_t* rgba, int w, int h, bool nearestFilter) {
    Texture tex{};
    if (!rgba || w <= 0 || h <= 0) return tex;
    FlushBatchInternal();
    return CreateD3DTextureInternal(rgba, w, h, nearestFilter);
}

void UpdateTextureSubRect(const Texture& tex, int x, int y, int w, int h, const uint8_t* rgba) {
    if (!g_ctx || !tex.id || !rgba || w <= 0 || h <= 0) return;
    if (tex.id >= g_textures.size() || !g_textures[tex.id].alive) return;
    if (x < 0 || y < 0 || x + w > tex.width || y + h > tex.height) return;
    FlushBatchInternal();
    D3D11_BOX box{};
    box.left = (UINT)x;
    box.top = (UINT)y;
    box.front = 0;
    box.right = (UINT)(x + w);
    box.bottom = (UINT)(y + h);
    box.back = 1;
    g_ctx->UpdateSubresource(g_textures[tex.id].tex.Get(), 0, &box, rgba, (UINT)(w * 4), 0);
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

    Gdiplus::FontFamily privFamily;
    bool isPrivFamily = false;
    Gdiplus::FontFamily* pFamily = CreatePrivateOrSystemFamily(ttfPath, systemFamily, privFamily, isPrivFamily);
    if (!pFamily || !pFamily->IsAvailable()) {
        if (pFamily && !isPrivFamily) delete pFamily;
        return false;
    }

    int chosenStyle = ChooseGdiFontStyle(pFamily, !ttfPath.empty());
    const float emPx = std::max(6.0f, (float)targetPxH * (pixelCrisp ? 0.64f : 0.80f));
    Gdiplus::Font font(pFamily, emPx, chosenStyle, Gdiplus::UnitPixel);
    if (!isPrivFamily) delete pFamily;
    if (font.GetLastStatus() != Gdiplus::Ok) return false;

    const GlyphEffectParams fx = ComputeGlyphEffectParams(targetPxH, effectMode);
    const int pad = fx.pad;
    const float lineH = font.GetHeight((float)96.0f);
    const int scratchW = std::max(24, targetPxH * 2 + pad * 2);
    const int scratchH = std::max(targetPxH + 4, (int)std::ceil(lineH) + pad * 2 + 2);
    const int finalGlyphH = std::max(targetPxH, scratchH);
    const float drawY = std::max((float)pad, std::floor(((float)finalGlyphH - lineH) * 0.5f));

    std::vector<std::pair<int, int>> disk;
    BuildOutlineDisk(fx.outlineR, disk);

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
    std::vector<uint8_t> maskBuf;
    std::vector<uint8_t> rowMaxBuf;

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

        int cropX0 = 0, gw = 0, minX = 0, maxX = -1;
        if (!CompositeScratchBitmapToRgba(scratch, scratchW, finalGlyphH, fx, disk, maskBuf, rowMaxBuf, rg.rgba, cropX0, gw, minX, maxX)) {
            rg.isSpace = true;
            rg.post = rg.advPx;
            raws.push_back(std::move(rg));
            continue;
        }
        rg.w = gw;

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
            if (!IsKnownLatinOnlyTtf(ttfPath)) {
                Gdiplus::FontFamily privF;
                bool isPriv = false;
                Gdiplus::FontFamily* pF = CreatePrivateOrSystemFamily(ttfPath, systemFamily, privF, isPriv);
                if (pF && CheckFontSupportsCjk(ttfPath, systemFamily, pF)) useRequested = true;
                if (pF && !isPriv) delete pF;
            }
        } else if (!systemFamily.empty() && systemFamily != "Bahnschrift") {
            if (IsKnownCjkSystemFamily(systemFamily)) {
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
        int chosenStyle = ChooseGdiFontStyle(pFamily, !resolvedTtf.empty());
        const float emPx = std::max(6.0f, (float)targetPxH * (pixelCrisp ? 0.64f : 0.78f));
        g_cjkScratch.font = std::make_unique<Gdiplus::Font>(pFamily, emPx, chosenStyle, Gdiplus::UnitPixel);
        if (!isPriv) delete pFamily;
        if (g_cjkScratch.font->GetLastStatus() != Gdiplus::Ok) {
            g_cjkScratch.Reset();
            return false;
        }

        const GlyphEffectParams fx = ComputeGlyphEffectParams(targetPxH, effectMode);
        const float lineH = g_cjkScratch.font->GetHeight(96.0f);
        const int scratchW = std::max(28, targetPxH * 2 + fx.pad * 2);
        const int scratchH = std::max(targetPxH + 4, (int)std::ceil(lineH) + fx.pad * 2 + 2);
        const int finalGlyphH = std::max(targetPxH, scratchH);

        g_cjkScratch.outlineR = fx.outlineR;
        g_cjkScratch.shDx = fx.shDx;
        g_cjkScratch.shDy = fx.shDy;
        g_cjkScratch.shMul = fx.shMul;
        g_cjkScratch.outlineMaxA = fx.outlineMaxA;
        g_cjkScratch.pad = fx.pad;
        g_cjkScratch.scratchW = scratchW;
        g_cjkScratch.finalGlyphH = finalGlyphH;
        g_cjkScratch.drawY = std::max((float)fx.pad, std::floor(((float)finalGlyphH - lineH) * 0.5f));
        g_cjkScratch.familyKey = chosenKey;
        g_cjkScratch.targetPxH = targetPxH;
        g_cjkScratch.effectMode = effectMode;
        g_cjkScratch.pixelCrisp = pixelCrisp;

        BuildOutlineDisk(fx.outlineR, g_cjkScratch.disk);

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

    GlyphEffectParams fx;
    fx.outlineR = g_cjkScratch.outlineR;
    fx.shDx = g_cjkScratch.shDx;
    fx.shDy = g_cjkScratch.shDy;
    fx.pad = g_cjkScratch.pad;
    fx.shMul = g_cjkScratch.shMul;
    fx.outlineMaxA = g_cjkScratch.outlineMaxA;

    int cropX0 = 0, gw = 0, minX = 0, maxX = -1;
    if (!CompositeScratchBitmapToRgba(*g_cjkScratch.scratch, scratchW, finalGlyphH, fx, g_cjkScratch.disk,
                                      g_cjkScratch.maskBuf, g_cjkScratch.rowMaxBuf,
                                      outRgba, cropX0, gw, minX, maxX)) {
        outGlyph.h = finalGlyphH;
        outGlyph.post = advPx;
        return true;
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
        if (g_matStoneTexId == tex.id) g_matStoneTexId = 0;
        if (g_matCausticTexId == tex.id) g_matCausticTexId = 0;
        if (g_matCloudTexId == tex.id) g_matCloudTexId = 0;
        if (g_matWoodTexId == tex.id) g_matWoodTexId = 0;
        if (g_matMetalTexId == tex.id) g_matMetalTexId = 0;
        if (tex.id < g_textures.size() && g_textures[tex.id].alive) {
            bool wasBound = false;
            for (int s = 0; s < kMaxTexSlots; ++s) {
                if (g_boundTexSlots[s] == tex.id) { g_boundTexSlots[s] = UINT32_MAX; wasBound = true; }
            }
            if (wasBound && g_ctx) {
                ID3D11ShaderResourceView* nullSrvs[kMaxTexSlots]{};
                g_ctx->PSSetShaderResources(0, kMaxTexSlots, nullSrvs);
                ResetBoundTexSlots();
            }
            g_textures[tex.id].srv.Reset();
            g_textures[tex.id].tex.Reset();
            g_textures[tex.id].width = 0;
            g_textures[tex.id].height = 0;
            g_textures[tex.id].alive = false;
            g_freeTexIds.push_back(tex.id);
        }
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

void DrawPolyQuad(float x0, float y0, const Color4& c0,
                  float x1, float y1, const Color4& c1,
                  float x2, float y2, const Color4& c2,
                  float x3, float y3, const Color4& c3) {
    PushColoredQuadToBatch(x0, y0, c0, x1, y1, c1, x2, y2, c2, x3, y3, c3);
}

void DrawPrebakedQuadsOffset(const PrebakedQuad* quads, size_t count, float offX, float offY) {
    if (!quads || count == 0) return;
    size_t i = 0;
    while (i < count) {
        if (g_batchQuadCount >= kMaxBatchQuads) {
            FlushBatchInternal();
        }
        const size_t avail = (size_t)(kMaxBatchQuads - g_batchQuadCount);
        const size_t take = std::min(avail, count - i);
        BatchVertex* dst = &g_batchVerts[g_batchQuadCount * 4];
        for (size_t k = 0; k < take; ++k) {
            const PrebakedQuad& q = quads[i + k];
            dst[0] = { q.x0 + offX, q.y0 + offY, 0.0f, 0.0f, q.c0.r, q.c0.g, q.c0.b, q.c0.a, 0.0f };
            dst[1] = { q.x1 + offX, q.y1 + offY, 0.0f, 0.0f, q.c1.r, q.c1.g, q.c1.b, q.c1.a, 0.0f };
            dst[2] = { q.x2 + offX, q.y2 + offY, 0.0f, 0.0f, q.c2.r, q.c2.g, q.c2.b, q.c2.a, 0.0f };
            dst[3] = { q.x3 + offX, q.y3 + offY, 0.0f, 0.0f, q.c3.r, q.c3.g, q.c3.b, q.c3.a, 0.0f };
            dst += 4;
        }
        g_batchQuadCount += (int)take;
        i += take;
    }
}

void DrawTriangle(float x0, float y0, const Color4& c0,
                  float x1, float y1, const Color4& c1,
                  float x2, float y2, const Color4& c2) {
    PushColoredQuadToBatch(x0, y0, c0, x1, y1, c1, x2, y2, c2, x2, y2, c2);
}

void DrawTriangle(float x0, float y0, float x1, float y1, float x2, float y2, const Color4& col) {
    PushColoredQuadToBatch(x0, y0, col, x1, y1, col, x2, y2, col, x2, y2, col);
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

void SetOrthoProjection(float vw, float vh) {
    if (g_orthoValid && std::fabs(vw - g_orthoW) < 1e-4f && std::fabs(vh - g_orthoH) < 1e-4f) {
        SetAdditiveBlending(false);
        return;
    }
    FlushBatchInternal();
    g_virtW = vw;
    g_virtH = vh;
    g_orthoW = vw;
    g_orthoH = vh;
    g_orthoValid = true;
    ApplyOrthoCB(vw, vh);
    if (g_additiveBlend) {
        g_additiveBlend = false;
        if (g_ctx) {
            g_ctx->OMSetBlendState(g_blendAlpha.Get(), nullptr, 0xFFFFFFFF);
            ApplyOrthoCB(vw, vh);
        }
    }
}

void SetPostFxParams(const PostFxParams& params) {
    g_postFx = params;
}

const PostFxParams& GetPostFxParams() {
    return g_postFx;
}

void SetMaterialTextures(uint32_t stoneTexId, uint32_t causticTexId, uint32_t cloudNoiseTexId) {
    g_matStoneTexId = stoneTexId;
    g_matCausticTexId = causticTexId;
    g_matCloudTexId = cloudNoiseTexId;
}

void SetExtraMaterialTextures(uint32_t woodTexId, uint32_t metalTexId) {
    g_matWoodTexId = woodTexId;
    g_matMetalTexId = metalTexId;
}

static ID3D11ShaderResourceView* ResolveMaterialTextureSRV(uint32_t texId, bool* outValid = nullptr) {
    if (texId > 0 && texId < g_textures.size() && g_textures[texId].alive && g_textures[texId].srv != nullptr) {
        if (outValid) *outValid = true;
        return g_textures[texId].srv.Get();
    }
    if (outValid) *outValid = false;
    return g_whiteSRV.Get();
}

const char* GetRendererBackendName() {
    return g_backendName;
}

bool IsShaderPipelineReady() {
    return g_shadersReady && (g_sceneRTV != nullptr);
}

RenderFrameStats GetLastFrameStats() {
    return g_lastFrameStats;
}

static void SetupFullscreenPassState() {
    ID3D11ShaderResourceView* nullSrvs[kMaxPostSrvs]{};
    g_ctx->PSSetShaderResources(0, kMaxPostSrvs, nullSrvs);
    g_ctx->IASetInputLayout(nullptr);
    g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    g_ctx->VSSetShader(g_vsFullscreen.Get(), nullptr, 0);
    g_ctx->RSSetState(g_rasterState.Get());
    g_ctx->OMSetDepthStencilState(g_depthState.Get(), 0);
    g_ctx->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
    ID3D11SamplerState* samps[3] = { g_samplerLinear.Get(), g_samplerPoint.Get(), g_samplerWrap.Get() };
    g_ctx->PSSetSamplers(0, 3, samps);
}

static void RunBloomPyramid(ID3D11ShaderResourceView* srcSRV, float bloomStr, bool cyberInkAntiGlare = false) {
    if (bloomStr <= 0.001f || !srcSRV) return;
    const int hw = std::max(1, g_rtVpW / 2), hh = std::max(1, g_rtVpH / 2);
    const int qw = std::max(1, g_rtVpW / 4), qh = std::max(1, g_rtVpH / 4);
    const int ew = std::max(1, g_rtVpW / 8), eh = std::max(1, g_rtVpH / 8);

    // Tier 1 (1/2): 4-tap Karis anti-firefly extract + 7-tap separable Gaussian
    const float extractThr = cyberInkAntiGlare ? 1.06f : 1.02f;
    const float extractKnee = cyberInkAntiGlare ? 0.24f : 0.16f;
    RunBlurPass(srcSRV, g_bloomHalfRTV[0].Get(), hw, hh,
                1.0f / (float)g_rtVpW, 1.0f / (float)g_rtVpH,
                g_psBloomExtract.Get(), extractThr, extractKnee);
    RunBlurPass(g_bloomHalfSRV[0].Get(), g_bloomHalfRTV[1].Get(), hw, hh,
                1.0f / (float)hw, 0.0f, g_psBloomBlur.Get());
    RunBlurPass(g_bloomHalfSRV[1].Get(), g_bloomHalfRTV[0].Get(), hw, hh,
                0.0f, 1.0f / (float)hh, g_psBloomBlur.Get());

    // Tier 2 (1/4): medium atmospheric glow
    RunBlurPass(g_bloomHalfSRV[0].Get(), g_bloomQuarterRTV[0].Get(), qw, qh,
                1.0f / (float)hw, 0.0f, g_psBloomBlur.Get());
    RunBlurPass(g_bloomQuarterSRV[0].Get(), g_bloomQuarterRTV[1].Get(), qw, qh,
                1.0f / (float)qw, 0.0f, g_psBloomBlur.Get());
    RunBlurPass(g_bloomQuarterSRV[1].Get(), g_bloomQuarterRTV[0].Get(), qw, qh,
                0.0f, 1.0f / (float)qh, g_psBloomBlur.Get());

    // Tier 3 (1/8): wide velvety Ori-grade atmospheric bloom halo
    RunBlurPass(g_bloomQuarterSRV[0].Get(), g_bloomEighthRTV[0].Get(), ew, eh,
                1.0f / (float)qw, 0.0f, g_psBloomBlur.Get());
    RunBlurPass(g_bloomEighthSRV[0].Get(), g_bloomEighthRTV[1].Get(), ew, eh,
                1.0f / (float)ew, 0.0f, g_psBloomBlur.Get());
    RunBlurPass(g_bloomEighthSRV[1].Get(), g_bloomEighthRTV[0].Get(), ew, eh,
                0.0f, 1.0f / (float)eh, g_psBloomBlur.Get());
}

static void UploadPostAndLightCBs(int retroMode, int darkMode, float bloomStr, bool hasInkTex, bool isCyberInk) {
    D3D11_MAPPED_SUBRESOURCE ms{};
    if (SUCCEEDED(g_ctx->Map(g_cbPost.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) {
        CbPost* cb = (CbPost*)ms.pData;
        cb->timeSec = g_postFx.timeSec;
        cb->aspect = (g_vpH > 0) ? ((float)g_vpW / (float)g_vpH) : 1.5f;
        cb->bloomStrength = bloomStr;
        cb->distStrength = std::max(0.0f, std::min(1.5f, g_postFx.distortionStrength));
        cb->slowMo = std::max(0.0f, std::min(1.0f, g_postFx.slowMoAmount));
        cb->shockProg = std::max(0.0f, std::min(1.0f, g_postFx.shockwaveProgress));
        cb->shockStr = std::max(0.0f, std::min(1.0f, g_postFx.shockwaveStrength));
        cb->vignette = std::max(0.0f, std::min(1.0f, g_postFx.vignetteStrength));
        cb->shockU = g_postFx.shockwaveU;
        cb->shockV = g_postFx.shockwaveV;
        cb->retroMode = (float)retroMode;
        cb->darkMode = (float)darkMode;
        cb->shockR = g_postFx.shockwaveTintR;
        cb->shockG = g_postFx.shockwaveTintG;
        cb->shockB = g_postFx.shockwaveTintB;
        int lc = std::max(0, std::min(16, g_postFx.lightCount));
        cb->lightCountF = (float)lc;
        cb->vpW = (float)g_vpW;
        cb->vpH = (float)g_vpH;
        cb->invVpW = (g_vpW > 0) ? (1.0f / (float)g_vpW) : 1.0f;
        cb->invVpH = (g_vpH > 0) ? (1.0f / (float)g_vpH) : 1.0f;
        cb->lightningFlash = std::max(0.0f, std::min(1.0f, g_postFx.lightningFlash));
        cb->stormOvercast = std::max(0.0f, std::min(1.0f, g_postFx.stormOvercast));
        cb->globalHeatHaze = std::max(0.0f, std::min(1.0f, g_postFx.globalHeatHaze));
        int hc = std::max(0, std::min(8, g_postFx.heatZoneCount));
        cb->heatZoneCountF = (float)hc;
        cb->audioBass = std::max(0.0f, std::min(1.0f, g_postFx.audioBass));
        cb->audioMid = std::max(0.0f, std::min(1.0f, g_postFx.audioMid));
        cb->audioHigh = std::max(0.0f, std::min(1.0f, g_postFx.audioHigh));
        cb->audioReactiveStr = std::max(0.0f, std::min(1.5f, g_postFx.audioReactiveStr));
        cb->scrollX = g_postFx.scrollX;
        cb->scrollY = g_postFx.scrollY;
        cb->padScroll1 = (float)g_postFx.inkMood;
        cb->padScroll2 = std::max(0.0f, std::min(1.0f, g_postFx.inkDashFlash));
        cb->inkBgHasTex = hasInkTex ? 1.0f : 0.0f;
        cb->inkCyberAmount = std::max(0.0f, std::min(1.0f, g_postFx.inkCyberAmount));
        cb->padCyber1 = std::max(0.0f, std::min(1.0f, g_postFx.inkParryFlash));
        cb->padCyber2 = std::max(0.0f, std::min(1.0f, g_postFx.inkImpactFrame));
        for (int i = 0; i < 16; ++i) {
            cb->lights[i] = (i < lc) ? g_postFx.lights[i] : ShaderLight2D{};
        }
        for (int i = 0; i < 8; ++i) {
            cb->heatZones[i] = (i < hc) ? g_postFx.heatZones[i] : ShaderHeatZone{};
        }
        g_ctx->Unmap(g_cbPost.Get(), 0);
    }
    if (g_cbLight && SUCCEEDED(g_ctx->Map(g_cbLight.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) {
        CbLighting* cl = (CbLighting*)ms.pData;
        cl->viewW = std::max(1.0f, g_postFx.viewW);
        cl->viewH = std::max(1.0f, g_postFx.viewH);
        cl->hasOccluder = g_postFx.hasOccluderMask ? 1.0f : 0.0f;
        cl->enableShadows = g_postFx.enableRaymarchShadows ? 1.0f : 0.0f;
        cl->enableGodRays = g_postFx.enableGodRays ? 1.0f : 0.0f;
        int rc = std::max(0, std::min(24, g_postFx.reflectPlaneCount));
        cl->reflCountF = (float)rc;
        cl->isCyberInk = isCyberInk ? 1.0f : 0.0f;
        bool hasStone = false, hasCaustic = false, hasCloud = false, hasWood = false, hasMetal = false;
        ResolveMaterialTextureSRV(g_matStoneTexId, &hasStone);
        ResolveMaterialTextureSRV(g_matCausticTexId, &hasCaustic);
        ResolveMaterialTextureSRV(g_matCloudTexId, &hasCloud);
        ResolveMaterialTextureSRV(g_matWoodTexId, &hasWood);
        ResolveMaterialTextureSRV(g_matMetalTexId, &hasMetal);
        const int artStyle = std::max(0, std::min(4, g_postFx.inkArtStyle));
        const int matFlags = (hasStone ? 1 : 0) |
                             (hasCaustic ? 2 : 0) |
                             (hasCloud ? 4 : 0) |
                             (g_postFx.enableSSR ? 8 : 0) |
                             (g_postFx.enableCaustics ? 16 : 0) |
                             (g_postFx.enableContactAO ? 32 : 0) |
                             (hasWood ? 64 : 0) |
                             (hasMetal ? 128 : 0) |
                             ((artStyle & 7) << 8);
        cl->pad0 = (float)matFlags;
        for (int i = 0; i < 24; ++i) {
            cl->reflPlanes[i] = (i < rc) ? g_postFx.reflectPlanes[i] : ShaderReflectPlane{};
        }
        g_ctx->Unmap(g_cbLight.Get(), 0);
    }
}

void BeginOccluderPass() {
    if (!g_postFx.masterEnabled || !g_shadersReady || !g_ctx) return;
    if (!EnsureSceneAndBloomTargets(g_vpW, g_vpH)) return;
    FlushBatchInternal();
    ID3D11ShaderResourceView* nullSrvs[kMaxPostSrvs]{};
    g_ctx->PSSetShaderResources(0, kMaxPostSrvs, nullSrvs);
    ID3D11RenderTargetView* rtv = g_occluderRTV.Get();
    g_ctx->OMSetRenderTargets(1, &rtv, nullptr);
    const float clearCol[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    g_ctx->ClearRenderTargetView(rtv, clearCol);
    const int hw = std::max(1, g_rtVpW / 2), hh = std::max(1, g_rtVpH / 2);
    D3D11_VIEWPORT vp{ 0.0f, 0.0f, (float)hw, (float)hh, 0.0f, 1.0f };
    g_ctx->RSSetViewports(1, &vp);
    g_inOccluderPass = true;
    g_additiveBlend = false;
    g_ctx->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
    ResetBoundTexSlots();
    ApplyOrthoCB(g_virtW, g_virtH);
}

void EndOccluderPass() {
    if (!g_inOccluderPass || !g_ctx) {
        g_inOccluderPass = false;
        return;
    }
    FlushBatchInternal();
    g_inOccluderPass = false;
    g_additiveBlend = false;
    g_ctx->OMSetBlendState(g_blendAlpha.Get(), nullptr, 0xFFFFFFFF);
    if (g_backBufferRTV) {
        ID3D11RenderTargetView* bbRtv = g_backBufferRTV.Get();
        g_ctx->OMSetRenderTargets(1, &bbRtv, nullptr);
        D3D11_VIEWPORT vp{ (float)g_vpX, (float)g_vpY, (float)g_vpW, (float)g_vpH, 0.0f, 1.0f };
        g_ctx->RSSetViewports(1, &vp);
    }
    ApplyOrthoCB(g_virtW, g_virtH);
}

void BeginScenePass(float r, float g, float b, float a) {
    if (!g_postFx.masterEnabled || !g_shadersReady || !g_ctx) return;
    if (!EnsureSceneAndBloomTargets(g_vpW, g_vpH)) return;
    if (g_inOccluderPass) EndOccluderPass();
    FlushBatchInternal();
    ID3D11ShaderResourceView* nullSrvs[kMaxPostSrvs]{};
    g_ctx->PSSetShaderResources(0, kMaxPostSrvs, nullSrvs);
    ID3D11RenderTargetView* rtv = g_sceneRTV.Get();
    g_ctx->OMSetRenderTargets(1, &rtv, nullptr);
    const float clearCol[4] = { r, g, b, a };
    g_ctx->ClearRenderTargetView(rtv, clearCol);
    D3D11_VIEWPORT vp{ 0.0f, 0.0f, (float)g_rtVpW, (float)g_rtVpH, 0.0f, 1.0f };
    g_ctx->RSSetViewports(1, &vp);
    g_inScenePass = true;
    ResetBoundTexSlots();
    ApplyOrthoCB(g_virtW, g_virtH);
}

void ResolveInkSceneToHdr() {
    if (!g_inScenePass || !g_ctx || !g_shadersReady || !g_hdrComposeRTV) {
        g_inScenePass = false;
        return;
    }
    FlushBatchInternal();
    g_inScenePass = false;

    SetupFullscreenPassState();
    const float bloomStr = std::max(0.0f, std::min(1.5f, g_postFx.bloomStrength));
    const bool hasInkTex = (g_postFx.inkBgTexId > 0 &&
                            g_postFx.inkBgTexId < g_textures.size() &&
                            g_textures[g_postFx.inkBgTexId].alive &&
                            g_textures[g_postFx.inkBgTexId].srv != nullptr);
    UploadPostAndLightCBs(7, 0, bloomStr, hasInkTex, true);

    ID3D11RenderTargetView* dstRtv = g_hdrComposeRTV.Get();
    g_ctx->OMSetRenderTargets(1, &dstRtv, nullptr);
    D3D11_VIEWPORT vp{ 0.0f, 0.0f, (float)g_rtVpW, (float)g_rtVpH, 0.0f, 1.0f };
    g_ctx->RSSetViewports(1, &vp);

    ID3D11Buffer* cbs[2] = { g_cbPost.Get(), g_cbLight.Get() };
    g_ctx->PSSetShader(g_psInkResolve.Get(), nullptr, 0);
    g_ctx->PSSetConstantBuffers(0, 2, cbs);
    ID3D11ShaderResourceView* srvs[4] = {
        g_sceneSRV.Get(),
        g_whiteSRV.Get(),
        g_whiteSRV.Get(),
        hasInkTex ? g_textures[g_postFx.inkBgTexId].srv.Get() : g_whiteSRV.Get()
    };
    g_ctx->PSSetShaderResources(0, 4, srvs);
    g_ctx->Draw(3, 0);
    g_curFrameStats.postPasses++;

    ID3D11ShaderResourceView* nullSrvs[6]{};
    g_ctx->PSSetShaderResources(0, 6, nullSrvs);

    // Keep g_hdrComposeRTV bound for post-Sobel terrain masonry, neon glows, slashes, Boss FX & particles!
    g_inHdrComposePass = true;
    g_additiveBlend = false;
    g_orthoValid = false;
    BindSpritePipeline();
    ApplyOrthoCB(g_virtW, g_virtH);
}

void EndHdrLightingAndCompositePass() {
    if (!g_inHdrComposePass || !g_ctx || !g_backBufferRTV || !g_shadersReady) {
        g_inHdrComposePass = false;
        return;
    }
    FlushBatchInternal();
    g_inHdrComposePass = false;

    SetupFullscreenPassState();
    const float bloomStr = std::max(0.0f, std::min(1.5f, g_postFx.bloomStrength));
    const bool hasInkTex = (g_postFx.inkBgTexId > 0 &&
                            g_postFx.inkBgTexId < g_textures.size() &&
                            g_textures[g_postFx.inkBgTexId].alive &&
                            g_textures[g_postFx.inkBgTexId].srv != nullptr);
    UploadPostAndLightCBs(7, 0, bloomStr, hasInkTex, true);

    ID3D11Buffer* cbs[2] = { g_cbPost.Get(), g_cbLight.Get() };
    ID3D11ShaderResourceView* nullSrvs[kMaxPostSrvs]{};

    // Subpass A: Unified 2D Shadows, Hand-Painted Stone Micro-Detail, Caustics, Cloud-Dusted God-Rays & GPU SSR -> g_litRT
    g_ctx->PSSetShaderResources(0, kMaxPostSrvs, nullSrvs);
    ID3D11RenderTargetView* litRtv = g_litRTV.Get();
    g_ctx->OMSetRenderTargets(1, &litRtv, nullptr);
    D3D11_VIEWPORT rtVp{ 0.0f, 0.0f, (float)g_rtVpW, (float)g_rtVpH, 0.0f, 1.0f };
    g_ctx->RSSetViewports(1, &rtVp);
    g_ctx->PSSetShader(g_psLightingAndSSR.Get(), nullptr, 0);
    g_ctx->PSSetConstantBuffers(0, 2, cbs);
    ID3D11ShaderResourceView* litSrvs[kMaxPostSrvs] = {
        g_hdrComposeSRV.Get(),
        g_whiteSRV.Get(),
        g_whiteSRV.Get(),
        hasInkTex ? g_textures[g_postFx.inkBgTexId].srv.Get() : g_whiteSRV.Get(),
        g_whiteSRV.Get(),
        g_occluderSRV.Get(),
        ResolveMaterialTextureSRV(g_matStoneTexId),
        ResolveMaterialTextureSRV(g_matCausticTexId),
        ResolveMaterialTextureSRV(g_matCloudTexId),
        ResolveMaterialTextureSRV(g_matWoodTexId),
        ResolveMaterialTextureSRV(g_matMetalTexId)
    };
    g_ctx->PSSetShaderResources(0, kMaxPostSrvs, litSrvs);
    g_ctx->Draw(3, 0);
    g_curFrameStats.postPasses++;

    // Subpass B: 3-Tier Karis + 7-Tap Gaussian Bloom Pyramid on g_litRT (anti-glare calibrated for Cyber-Ink)
    g_ctx->PSSetShaderResources(0, kMaxPostSrvs, nullSrvs);
    RunBloomPyramid(g_litSRV.Get(), bloomStr, true);

    // Subpass C: Final Bloom Combine + ACES Filmic Tonemap + Split-Tone + Vignette -> Backbuffer
    g_ctx->PSSetShaderResources(0, kMaxPostSrvs, nullSrvs);
    ID3D11RenderTargetView* bbRtv = g_backBufferRTV.Get();
    g_ctx->OMSetRenderTargets(1, &bbRtv, nullptr);
    D3D11_VIEWPORT vp{ (float)g_vpX, (float)g_vpY, (float)g_vpW, (float)g_vpH, 0.0f, 1.0f };
    g_ctx->RSSetViewports(1, &vp);
    g_ctx->PSSetShader(g_psFinalTonemap.Get(), nullptr, 0);
    g_ctx->PSSetConstantBuffers(0, 2, cbs);
    ID3D11ShaderResourceView* finalSrvs[6] = {
        g_litSRV.Get(),
        g_bloomHalfSRV[0].Get(),
        g_bloomQuarterSRV[0].Get(),
        g_whiteSRV.Get(),
        g_bloomEighthSRV[0].Get(),
        g_occluderSRV.Get()
    };
    g_ctx->PSSetShaderResources(0, 6, finalSrvs);
    g_ctx->Draw(3, 0);
    g_curFrameStats.postPasses++;

    g_ctx->PSSetShaderResources(0, kMaxPostSrvs, nullSrvs);
    g_additiveBlend = false;
    g_orthoValid = false;
    BindSpritePipeline();
    ApplyOrthoCB(g_virtW, g_virtH);
}

void EndScenePass() {
    if (!g_inScenePass || !g_ctx || !g_backBufferRTV || !g_shadersReady) {
        g_inScenePass = false;
        return;
    }
    FlushBatchInternal();
    g_inScenePass = false;

    SetupFullscreenPassState();
    const float bloomStr = std::max(0.0f, std::min(1.5f, g_postFx.bloomStrength));
    RunBloomPyramid(g_sceneSRV.Get(), bloomStr);

    int retroMode = 0;
    switch (g_postFx.retroFilter) {
        case 0: retroMode = 0; break;
        case 1: // AUTO
            if (g_postFx.activeThemeIdx == 4) retroMode = 2;
            else if (g_postFx.activeThemeIdx == 5) retroMode = 1;
            else if (g_postFx.activeThemeIdx == 6) retroMode = 3;
            else if (g_postFx.activeThemeIdx == 7) retroMode = 4;
            else retroMode = 0;
            break;
        case 2: retroMode = 1; break;
        case 3: retroMode = 2; break;
        case 4: retroMode = 3; break;
        case 5: retroMode = 4; break;
        case 6: retroMode = 5; break;
        case 7: retroMode = 6; break;
        case 8: retroMode = 7; break;
        default: retroMode = 0; break;
    }
    int darkMode = 0;
    switch (g_postFx.darkLightMode) {
        case 0: darkMode = (g_postFx.activeThemeIdx == 8) ? 2 : 0; break;
        case 1: darkMode = 0; break;
        case 2: darkMode = 1; break;
        case 3: darkMode = 2; break;
        default: darkMode = 0; break;
    }

    ID3D11ShaderResourceView* nullSrvs[kMaxPostSrvs]{};
    g_ctx->PSSetShaderResources(0, kMaxPostSrvs, nullSrvs);
    ID3D11RenderTargetView* bbRtv = g_backBufferRTV.Get();
    g_ctx->OMSetRenderTargets(1, &bbRtv, nullptr);
    D3D11_VIEWPORT vp{ (float)g_vpX, (float)g_vpY, (float)g_vpW, (float)g_vpH, 0.0f, 1.0f };
    g_ctx->RSSetViewports(1, &vp);

    const bool hasInkTex = (g_postFx.inkBgTexId > 0 &&
                            g_postFx.inkBgTexId < g_textures.size() &&
                            g_textures[g_postFx.inkBgTexId].alive &&
                            g_textures[g_postFx.inkBgTexId].srv != nullptr);
    UploadPostAndLightCBs(retroMode, darkMode, bloomStr, hasInkTex, false);

    ID3D11Buffer* cbs[2] = { g_cbPost.Get(), g_cbLight.Get() };
    g_ctx->PSSetShader(g_psPostComposite.Get(), nullptr, 0);
    g_ctx->PSSetConstantBuffers(0, 2, cbs);
    ID3D11ShaderResourceView* srvs[kMaxPostSrvs] = {
        g_sceneSRV.Get(),
        g_bloomHalfSRV[0].Get(),
        g_bloomQuarterSRV[0].Get(),
        hasInkTex ? g_textures[g_postFx.inkBgTexId].srv.Get() : g_whiteSRV.Get(),
        g_bloomEighthSRV[0].Get(),
        g_occluderSRV.Get(),
        ResolveMaterialTextureSRV(g_matStoneTexId),
        ResolveMaterialTextureSRV(g_matCausticTexId),
        ResolveMaterialTextureSRV(g_matCloudTexId),
        ResolveMaterialTextureSRV(g_matWoodTexId),
        ResolveMaterialTextureSRV(g_matMetalTexId)
    };
    g_ctx->PSSetShaderResources(0, kMaxPostSrvs, srvs);
    g_ctx->Draw(3, 0);
    g_curFrameStats.postPasses++;

    g_ctx->PSSetShaderResources(0, kMaxPostSrvs, nullSrvs);
    g_additiveBlend = false;
    g_orthoValid = false;
    BindSpritePipeline();
    ApplyOrthoCB(g_virtW, g_virtH);
}

bool SaveFramebufferBMP(const std::string& path) {
    if (g_inOccluderPass) EndOccluderPass();
    if (g_inScenePass) EndScenePass();
    if (g_inHdrComposePass) EndHdrLightingAndCompositePass();
    FlushBatchInternal();
    if (!g_swapChain || !g_device || !g_ctx) return false;

    ComPtr<ID3D11Texture2D> bb;
    if (FAILED(g_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), &bb))) return false;
    D3D11_TEXTURE2D_DESC desc{};
    bb->GetDesc(&desc);
    int w = (int)desc.Width;
    int h = (int)desc.Height;
    if (w <= 0 || h <= 0) return false;

    if (!g_stagingTex || g_stagingW != w || g_stagingH != h) {
        g_stagingTex.Reset();
        D3D11_TEXTURE2D_DESC sd = desc;
        sd.Usage = D3D11_USAGE_STAGING;
        sd.BindFlags = 0;
        sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        sd.MiscFlags = 0;
        sd.SampleDesc.Count = 1;
        if (FAILED(g_device->CreateTexture2D(&sd, nullptr, &g_stagingTex))) return false;
        g_stagingW = w;
        g_stagingH = h;
    }

    g_ctx->CopyResource(g_stagingTex.Get(), bb.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(g_ctx->Map(g_stagingTex.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;

    int rowStride = ((w * 3 + 3) & ~3);
    std::vector<uint8_t> pixels((size_t)rowStride * (size_t)h, 0);
    const uint8_t* srcBase = (const uint8_t*)mapped.pData;
    for (int y = 0; y < h; ++y) {
        const uint8_t* srcRow = srcBase + (size_t)y * mapped.RowPitch;
        // BMP rows are stored bottom-up
        uint8_t* dstRow = pixels.data() + (size_t)(h - 1 - y) * rowStride;
        for (int x = 0; x < w; ++x) {
            dstRow[x * 3 + 0] = srcRow[x * 4 + 2]; // B
            dstRow[x * 3 + 1] = srcRow[x * 4 + 1]; // G
            dstRow[x * 3 + 2] = srcRow[x * 4 + 0]; // R
        }
    }
    g_ctx->Unmap(g_stagingTex.Get(), 0);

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

bool OpenFileDialog(const char* title, const char* filter, std::string& outPath) {
    ResetInputState(g_hwnd, false, true);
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
    ResetInputState(g_hwnd, false, true);
    QueryPerformanceCounter(&g_lastTime);
    if (!ok) return false;
    outPath = fileBuf;
    return true;
}

bool SaveFileDialog(const char* title, const char* filter, const char* defaultExt,
                    const char* defaultName, std::string& outPath) {
    ResetInputState(g_hwnd, false, true);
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
    ResetInputState(g_hwnd, false, true);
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

std::string GetInkCustomLevelsDir() {
    return GetUserDataDir() + "/ink_levels";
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
    EnsureDirectoryTree(GetInkCustomLevelsDir());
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
