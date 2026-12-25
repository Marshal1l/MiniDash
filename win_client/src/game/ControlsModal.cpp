#include "game/ControlsModal.h"
#include "engine/Loc.h"
#include "engine/UiTheme.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>

namespace {
    constexpr int kFooterRow = InputConfig::kActionCount;
    constexpr int kTotalRows = InputConfig::kActionCount + 1;

    struct RectF {
        float x = 0.0f;
        float y = 0.0f;
        float w = 0.0f;
        float h = 0.0f;
    };

    struct ModalLayout {
        RectF modal;
        RectF header;
        RectF titleRect;
        RectF deviceBadge;
        RectF closeBtn;
        float divHeaderY = 0.0f;

        RectF presetLbl;
        RectF presetBtn[InputConfig::kPresetCount];
        float toolbarSepX = 0.0f;
        RectF glyphLbl;
        RectF glyphPrevBtn;
        RectF glyphPillBtn;
        RectF glyphNextBtn;
        float divToolbarY = 0.0f;

        RectF colHeaderStrip;
        RectF colActionHdr;
        RectF colPrimaryHdr;
        RectF colSecondaryHdr;
        RectF colGamepadHdr;

        RectF actionRow[InputConfig::kActionCount];
        RectF actionLbl[InputConfig::kActionCount];
        RectF primaryBtn[InputConfig::kActionCount];
        RectF secondaryBtn[InputConfig::kActionCount];
        RectF gamepadPill[InputConfig::kActionCount];

        float divStatusY = 0.0f;
        RectF statusStrip;
        RectF resetBtn;
        RectF footerInfo;
        RectF saveCloseBtn;
    };

    inline bool PointInRect(float px, float py, const RectF& r) {
        return px >= r.x && px <= (r.x + r.w) && py >= r.y && py <= (r.y + r.h);
    }

    inline Color4 WithAlpha(const Color4& c, float a) {
        return { c.r, c.g, c.b, a };
    }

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
                      float baseScale, const Color4& col, float padL = 3.0f, float padR = 3.0f) {
        const float availW = std::max(4.0f, r.w - padL - padR);
        const float availH = std::max(4.0f, r.h - 1.6f);
        const float sc = FitFontScale(font, text, baseScale, availW, availH);
        const float th = font.GetLineHeight(sc);
        font.Render(r.x + padL, r.y + (r.h - th) * 0.5f, text, sc, col);
    }

    void DrawTextCentered(const HgeFont& font, const RectF& r, std::string_view text,
                          float baseScale, const Color4& col, float padX = 4.0f) {
        float tw = 0.0f;
        const float availW = std::max(4.0f, r.w - padX);
        const float availH = std::max(4.0f, r.h - 1.6f);
        const float sc = FitFontScale(font, text, baseScale, availW, availH, &tw);
        const float th = font.GetLineHeight(sc);
        font.Render(r.x + (r.w - tw) * 0.5f, r.y + (r.h - th) * 0.5f, text, sc, col);
    }

    void DrawRectBorder(const RectF& r, float t, const Color4& col) {
        WinPlatform::DrawQuad(r.x, r.y, r.w, t, col);
        WinPlatform::DrawQuad(r.x, r.y + r.h - t, r.w, t, col);
        WinPlatform::DrawQuad(r.x, r.y + t, t, std::max(0.0f, r.h - t * 2.0f), col);
        WinPlatform::DrawQuad(r.x + r.w - t, r.y + t, t, std::max(0.0f, r.h - t * 2.0f), col);
    }

    ModalLayout ComputeLayout(float baseW, float baseH) {
        ModalLayout L{};
        const float mw = ControlsModal::kModalWidth;
        const float mh = ControlsModal::kModalHeight;
        const float px = (baseW - mw) * 0.5f;
        const float py = (baseH - mh) * 0.5f;
        const float padX = 8.0f;
        const float innerX = px + padX;
        const float innerW = mw - padX * 2.0f; // 424px

        L.modal       = { px, py, mw, mh };
        L.header      = { px + 1.2f, py + 1.2f, mw - 2.4f, 24.0f };
        L.titleRect   = { px + 12.0f, py + 1.5f, 238.0f, 23.5f };
        L.deviceBadge = { px + 256.0f, py + 5.0f, 150.0f, 16.0f };
        L.closeBtn    = { px + mw - 28.0f, py + 5.0f, 20.0f, 16.0f };
        L.divHeaderY  = py + 25.6f;

        // Toolbar row: 3 Preset Pills + Gamepad Glyph Style cycle
        const float tbY = py + 29.0f;
        const float tbH = 16.5f;
        L.presetLbl    = { innerX, tbY, 39.0f, tbH };
        L.presetBtn[0] = { px + 49.0f,  tbY, 79.0f, tbH };
        L.presetBtn[1] = { px + 131.0f, tbY, 79.0f, tbH };
        L.presetBtn[2] = { px + 213.0f, tbY, 79.0f, tbH };
        L.toolbarSepX  = px + 296.0f;
        L.glyphLbl     = { px + 300.0f, tbY, 33.0f, tbH };
        L.glyphPrevBtn = { px + 334.0f, tbY, 14.0f, tbH };
        L.glyphPillBtn = { px + 350.0f, tbY, 66.0f, tbH };
        L.glyphNextBtn = { px + 418.0f, tbY, 14.0f, tbH };
        L.divToolbarY  = py + 48.0f;

        // Column header strip
        const float hdrY = py + 49.8f;
        const float hdrH = 11.8f;
        L.colHeaderStrip  = { innerX, hdrY, innerW, hdrH };
        L.colActionHdr    = { px + 12.0f,  hdrY, 142.0f, hdrH };
        L.colPrimaryHdr   = { px + 158.0f, hdrY,  94.0f, hdrH };
        L.colSecondaryHdr = { px + 258.0f, hdrY,  94.0f, hdrH };
        L.colGamepadHdr   = { px + 358.0f, hdrY,  70.0f, hdrH };

        // 11 Action binding rows (all visible simultaneously with zero scrolling)
        const float rowsTop  = py + 63.0f;
        const float rowPitch = 16.5f;
        const float rowH     = 15.0f;
        for (int i = 0; i < InputConfig::kActionCount; ++i) {
            const float ry = rowsTop + static_cast<float>(i) * rowPitch;
            L.actionRow[i]    = { innerX,      ry,        innerW, rowH };
            L.actionLbl[i]    = { px + 14.0f,  ry,        140.0f, rowH };
            L.primaryBtn[i]   = { px + 158.0f, ry + 0.8f,  94.0f, rowH - 1.6f };
            L.secondaryBtn[i] = { px + 258.0f, ry + 0.8f,  94.0f, rowH - 1.6f };
            L.gamepadPill[i]  = { px + 358.0f, ry + 1.0f,  70.0f, rowH - 2.0f };
        }

        // Status strip + footer buttons
        L.divStatusY   = py + 244.6f;
        L.statusStrip  = { innerX, py + 246.0f, innerW, 12.5f };
        L.resetBtn     = { innerX,       py + 261.0f, 130.0f, 17.5f };
        L.footerInfo   = { px + 142.0f,  py + 261.0f, 156.0f, 17.5f };
        L.saveCloseBtn = { px + 302.0f,  py + 261.0f, 130.0f, 17.5f };
        return L;
    }

    bool IsCaptureAllowedVk(int vk) {
        if (vk <= 0 || vk >= 256) return false;
        // Reserve mouse VKs (handled via WasMousePressed), ESC (cancel), global F-keys, and OS system keys
        if (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_CANCEL ||
            vk == VK_MBUTTON || vk == VK_XBUTTON1 || vk == VK_XBUTTON2) {
            return false;
        }
        if (vk == VK_ESCAPE || vk == VK_LWIN || vk == VK_RWIN || vk == VK_APPS ||
            vk == VK_SLEEP || vk == VK_SNAPSHOT || vk == VK_CAPITAL ||
            vk == VK_NUMLOCK || vk == VK_SCROLL || vk == VK_PROCESSKEY || vk == VK_PAUSE) {
            return false;
        }
        if (vk >= VK_F1 && vk <= VK_F12) {
            return false;
        }
        return true;
    }

    const char* ShortPresetLabel(int idx, bool zh) {
        static constexpr const char* kEn[InputConfig::kPresetCount] = {
            "WASD+MOUSE", "WASD+J/K/L", "ARROWS+ZXC"
        };
        static constexpr const char* kZh[InputConfig::kPresetCount] = {
            "WASD+鼠标", "纯键盘 JKL", "街机 Z/X/C"
        };
        const int c = std::max(0, std::min(InputConfig::kPresetCount - 1, idx));
        return zh ? kZh[c] : kEn[c];
    }

    const char* ShortGlyphLabel(GamepadGlyphStyle s, bool zh) {
        static constexpr const char* kEn[InputConfig::kGlyphStyleCount] = {
            "AUTO", "XBOX", "PS", "SWITCH"
        };
        static constexpr const char* kZh[InputConfig::kGlyphStyleCount] = {
            "自动", "Xbox", "PS", "Switch"
        };
        const int c = std::max(0, std::min(InputConfig::kGlyphStyleCount - 1, static_cast<int>(s)));
        return zh ? kZh[c] : kEn[c];
    }
}

void ControlsModal::Open() {
    m_open             = true;
    m_capturing        = false;
    m_captureSecondary = false;
    m_captureAction    = InputAction::MoveLeft;
    m_row              = 0;
    m_col              = 0;
    m_dirty            = false;
    m_animTimer        = 0.0f;
    m_feedbackTimer    = 0.0f;
    m_feedbackEn       = nullptr;
    m_feedbackZh       = nullptr;
}

void ControlsModal::Close() {
    m_open      = false;
    m_capturing = false;
}

void ControlsModal::StartCapture(InputAction action, bool isSecondary) {
    m_capturing        = true;
    m_captureAction    = action;
    m_captureSecondary = isSecondary;
    m_feedbackTimer    = 0.0f;
    m_feedbackEn       = nullptr;
    m_feedbackZh       = nullptr;
}

void ControlsModal::SetFeedback(const char* en, const char* zh, float durationSec) {
    m_feedbackEn    = en;
    m_feedbackZh    = zh;
    m_feedbackTimer = durationSec;
}

void ControlsModal::ClearSlotWithFeedback(InputConfig& cfg, InputAction action, bool isSecondary, AudioSystem& audio) {
    const ActionBinding before = cfg.GetBinding(action);
    const int beforeCode = isSecondary ? before.secondary : before.primary;
    if (beforeCode == InputConfig::kBindNone) {
        audio.PlaySoundEffect("mouseover", 0.7f);
        return;
    }

    cfg.SetBinding(action, isSecondary, InputConfig::kBindNone);
    const ActionBinding after = cfg.GetBinding(action);
    const int afterCode = isSecondary ? after.secondary : after.primary;

    if (afterCode == beforeCode) {
        SetFeedback("PAUSE MUST KEEP AT LEAST ONE KEY", "暂停键至少需保留一个按键");
        audio.PlaySoundEffect("mouseover", 0.8f);
    } else {
        m_dirty = true;
        SetFeedback("BINDING CLEARED", "已清空该按键槽位");
        audio.PlaySoundEffect("mouseup");
    }
}

void ControlsModal::ApplyBindWithFeedback(InputConfig& cfg, int newCode, AudioSystem& audio) {
    const int norm = InputConfig::NormalizeCode(newCode);
    bool hadConflict = false;
    for (int i = 0; i < InputConfig::kActionCount; ++i) {
        const InputAction other = static_cast<InputAction>(i);
        if (other == m_captureAction) continue;
        const ActionBinding& b = cfg.GetBinding(other);
        if (b.primary == norm || b.secondary == norm) {
            hadConflict = true;
            break;
        }
    }

    cfg.SetBinding(m_captureAction, m_captureSecondary, norm);
    m_capturing = false;
    m_dirty     = true;
    audio.PlaySoundEffect("mouseup");

    if (hadConflict) {
        SetFeedback("REBOUND  ·  CONFLICT AUTO-RESOLVED", "改键成功  ·  已自动处理冲突按键");
    } else {
        SetFeedback("KEYBIND UPDATED", "按键已更新");
    }
}

bool ControlsModal::Update(InputConfig& cfg, float mx, float my, bool clicked, bool rClicked,
                           const GamepadState& gp, AudioSystem& audio) {
    if (!m_open) return false;

    const float dt = std::max(0.0f, std::min(0.05f, WinPlatform::GetDeltaTime()));
    m_animTimer += dt;
    if (m_feedbackTimer > 0.0f) {
        m_feedbackTimer = std::max(0.0f, m_feedbackTimer - dt);
    }

    // 1. Live Key / Mouse Capture State
    if (m_capturing) {
        if (WinPlatform::WasKeyPressed(VK_ESCAPE) || gp.backPressed) {
            m_capturing = false;
            SetFeedback("REBIND CANCELLED", "已取消改键");
            audio.PlaySoundEffect("mouseover");
            return true;
        }

        if (clicked || WinPlatform::WasMousePressed(0)) {
            ApplyBindWithFeedback(cfg, InputConfig::kBindMouseLeft, audio);
            return true;
        }
        if (rClicked || WinPlatform::WasMousePressed(1)) {
            ApplyBindWithFeedback(cfg, InputConfig::kBindMouseRight, audio);
            return true;
        }
        if (WinPlatform::WasMousePressed(2)) {
            ApplyBindWithFeedback(cfg, InputConfig::kBindMouseMid, audio);
            return true;
        }

        const int pressedVk = InputConfig::NormalizeCode(WinPlatform::GetLastPressedVk());
        if (pressedVk != 0) {
            if (pressedVk == VK_ESCAPE) {
                m_capturing = false;
                SetFeedback("REBIND CANCELLED", "已取消改键");
                audio.PlaySoundEffect("mouseover");
                return true;
            }
            if (!IsCaptureAllowedVk(pressedVk)) {
                SetFeedback("SYSTEM HOTKEY RESERVED — TRY ANOTHER KEY", "系统功能键不可绑定，请按其他按键");
                audio.PlaySoundEffect("mouseover", 0.8f);
                return true;
            }
            ApplyBindWithFeedback(cfg, pressedVk, audio);
            return true;
        }
        return true;
    }

    // Keep active device indicator live while browsing
    cfg.UpdateActiveDevice(gp);

    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const ModalLayout L = ComputeLayout(baseW, baseH);

    auto saveAndClose = [&]() {
        cfg.Save();
        m_dirty = false;
        Close();
        audio.PlaySoundEffect("mouseup");
    };

    // 2. ESC / Gamepad Back or Pause saves & closes cleanly
    if (WinPlatform::WasKeyPressed(VK_ESCAPE) || gp.backPressed || gp.pausePressed) {
        saveAndClose();
        return true;
    }

    // 3. Mouse Interactions
    if (clicked) {
        if (!PointInRect(mx, my, L.modal) || PointInRect(mx, my, L.closeBtn) ||
            PointInRect(mx, my, L.saveCloseBtn)) {
            saveAndClose();
            return true;
        }
        if (PointInRect(mx, my, L.resetBtn)) {
            cfg.ApplyPreset(0);
            cfg.SetGamepadGlyphStyle(GamepadGlyphStyle::Auto);
            m_dirty = true;
            SetFeedback("DEFAULTS RESTORED (WASD + MOUSE)", "已恢复默认键位与手柄图标");
            audio.PlaySoundEffect("mouseup");
            return true;
        }
        for (int p = 0; p < InputConfig::kPresetCount; ++p) {
            if (PointInRect(mx, my, L.presetBtn[p])) {
                cfg.ApplyPreset(p);
                m_dirty = true;
                SetFeedback("CONTROL PRESET APPLIED", "已切换按键预设方案");
                audio.PlaySoundEffect("mouseup");
                return true;
            }
        }
        if (PointInRect(mx, my, L.glyphPrevBtn)) {
            const int cur = static_cast<int>(cfg.GetGamepadGlyphStyle());
            const int next = (cur + InputConfig::kGlyphStyleCount - 1) % InputConfig::kGlyphStyleCount;
            cfg.SetGamepadGlyphStyle(static_cast<GamepadGlyphStyle>(next));
            m_dirty = true;
            SetFeedback("GAMEPAD GLYPH STYLE UPDATED", "已切换手柄按键图标风格");
            audio.PlaySoundEffect("mouseup");
            return true;
        }
        if (PointInRect(mx, my, L.glyphNextBtn) || PointInRect(mx, my, L.glyphPillBtn)) {
            const int cur = static_cast<int>(cfg.GetGamepadGlyphStyle());
            const int next = (cur + 1) % InputConfig::kGlyphStyleCount;
            cfg.SetGamepadGlyphStyle(static_cast<GamepadGlyphStyle>(next));
            m_dirty = true;
            SetFeedback("GAMEPAD GLYPH STYLE UPDATED", "已切换手柄按键图标风格");
            audio.PlaySoundEffect("mouseup");
            return true;
        }
        for (int i = 0; i < InputConfig::kActionCount; ++i) {
            if (PointInRect(mx, my, L.primaryBtn[i])) {
                m_row = i;
                m_col = 0;
                StartCapture(static_cast<InputAction>(i), false);
                audio.PlaySoundEffect("mouseup");
                return true;
            }
            if (PointInRect(mx, my, L.secondaryBtn[i])) {
                m_row = i;
                m_col = 1;
                StartCapture(static_cast<InputAction>(i), true);
                audio.PlaySoundEffect("mouseup");
                return true;
            }
            if (PointInRect(mx, my, L.actionRow[i])) {
                m_row = i;
                audio.PlaySoundEffect("mouseover");
                return true;
            }
        }
    }

    if (rClicked) {
        for (int i = 0; i < InputConfig::kActionCount; ++i) {
            if (PointInRect(mx, my, L.primaryBtn[i])) {
                m_row = i;
                m_col = 0;
                ClearSlotWithFeedback(cfg, static_cast<InputAction>(i), false, audio);
                return true;
            }
            if (PointInRect(mx, my, L.secondaryBtn[i])) {
                m_row = i;
                m_col = 1;
                ClearSlotWithFeedback(cfg, static_cast<InputAction>(i), true, audio);
                return true;
            }
        }
    }

    // 4. Keyboard & Gamepad Navigation
    if (WinPlatform::WasKeyPressed(VK_UP) || gp.upPressed) {
        m_row = (m_row + kTotalRows - 1) % kTotalRows;
        audio.PlaySoundEffect("mouseover");
        return true;
    }
    if (WinPlatform::WasKeyPressed(VK_DOWN) || gp.downPressed) {
        m_row = (m_row + 1) % kTotalRows;
        audio.PlaySoundEffect("mouseover");
        return true;
    }
    if (WinPlatform::WasKeyPressed(VK_LEFT) || WinPlatform::WasKeyPressed(VK_RIGHT) ||
        WinPlatform::WasKeyPressed(VK_TAB) || gp.leftPressed || gp.rightPressed) {
        m_col = 1 - m_col;
        audio.PlaySoundEffect("mouseover");
        return true;
    }
    if ((WinPlatform::WasKeyPressed(VK_DELETE) || WinPlatform::WasKeyPressed(VK_BACK)) &&
        m_row >= 0 && m_row < InputConfig::kActionCount) {
        ClearSlotWithFeedback(cfg, static_cast<InputAction>(m_row), m_col == 1, audio);
        return true;
    }
    if (WinPlatform::WasKeyPressed(VK_RETURN) || WinPlatform::WasKeyPressed(VK_SPACE) || gp.jumpPressed) {
        if (m_row >= 0 && m_row < InputConfig::kActionCount) {
            StartCapture(static_cast<InputAction>(m_row), m_col == 1);
            audio.PlaySoundEffect("mouseup");
        } else if (m_row == kFooterRow) {
            if (m_col == 0) {
                cfg.ApplyPreset(0);
                cfg.SetGamepadGlyphStyle(GamepadGlyphStyle::Auto);
                m_dirty = true;
                SetFeedback("DEFAULTS RESTORED (WASD + MOUSE)", "已恢复默认键位与手柄图标");
                audio.PlaySoundEffect("mouseup");
            } else {
                saveAndClose();
            }
        }
        return true;
    }

    return true;
}

void ControlsModal::Draw(const InputConfig& cfg, const HgeFont& font, float baseW, float baseH,
                         float mx, float my, int uiSkin) const {
    if (!m_open) return;

    const bool zh = Loc::IsZh();
    const ModalLayout L = ComputeLayout(baseW, baseH);
    const UiTheme::SkinPalette& pal = UiTheme::GetPalette(uiSkin);
    const bool isLight = pal.isLight;
    const float pulse = 0.5f + 0.5f * std::sin(m_animTimer * 6.5f);

    const Color4 accentTextOnTint = isLight ? pal.accent : UiTheme::Lerp(pal.accent, pal.text, 0.32f);
    const Color4 goldTextOnTint   = isLight ? pal.gold   : UiTheme::Lerp(pal.gold, pal.text, 0.18f);
    const Color4 keycapBg         = isLight ? pal.cardTop : pal.well;
    const Color4 keycapHoverBg    = isLight ? pal.btnTop  : UiTheme::Lerp(pal.btnTop, pal.well, 0.25f);
    const Color4 keycapBorder     = isLight ? WithAlpha(pal.border, 0.78f) : WithAlpha(pal.border, 0.55f);

    WinPlatform::SetOrthoProjection(baseW, baseH);

    // 1. Fullscreen Scrim + Drop Shadow + Outer Modal Shell
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, pal.scrim);
    WinPlatform::DrawQuad(L.modal.x + 3.0f, L.modal.y + 4.0f, L.modal.w, L.modal.h, pal.shadow);
    WinPlatform::DrawQuad(L.modal.x, L.modal.y, L.modal.w, L.modal.h, pal.border);
    WinPlatform::DrawGradientQuad(L.modal.x + 1.2f, L.modal.y + 1.2f,
                                  L.modal.w - 2.4f, L.modal.h - 2.4f,
                                  pal.panelTop, pal.panelBot);
    // Crisp top bevel sheen
    WinPlatform::DrawQuad(L.modal.x + 1.2f, L.modal.y + 1.2f, L.modal.w - 2.4f, 1.5f,
                          WithAlpha(pal.accent, isLight ? 0.55f : 0.72f));

    // 2. Header Band + Active Input Device Indicator + Close Button
    WinPlatform::DrawGradientQuad(L.header.x, L.header.y, L.header.w, L.header.h, pal.barTop, pal.barBot);
    WinPlatform::DrawQuad(L.modal.x + 6.0f, L.modal.y + 5.5f, 3.0f, 15.0f, pal.accent);
    DrawTextLeft(font, L.titleRect, Loc::L("CONTROLS & KEYBINDINGS", "按键与手柄设置"),
                 0.255f, pal.text, 2.0f, 4.0f);

    // Active device live badge
    {
        const bool usingGp = cfg.IsUsingGamepad();
        const Color4 devCol = usingGp ? pal.accent : pal.gold;
        const Color4 devBg  = WithAlpha(UiTheme::Lerp(isLight ? pal.panelTop : pal.well, devCol,
                                                      isLight ? 0.14f : 0.18f), 0.96f);
        WinPlatform::DrawQuad(L.deviceBadge.x, L.deviceBadge.y, L.deviceBadge.w, L.deviceBadge.h, devBg);
        DrawRectBorder(L.deviceBadge, 0.85f, WithAlpha(devCol, isLight ? 0.72f : 0.78f));
        WinPlatform::DrawQuad(L.deviceBadge.x + 1.0f, L.deviceBadge.y + 1.0f,
                              2.5f, L.deviceBadge.h - 2.0f, devCol);

        char devText[64]{};
        if (usingGp) {
            std::snprintf(devText, sizeof(devText), "%s · %s",
                          zh ? "当前: 手柄" : "ACTIVE: PAD",
                          ShortGlyphLabel(cfg.GetGamepadGlyphStyle(), zh));
        } else {
            std::snprintf(devText, sizeof(devText), "%s",
                          zh ? "当前: 键盘 / 鼠标" : "ACTIVE: KB / MOUSE");
        }
        const RectF txtR = { L.deviceBadge.x + 4.0f, L.deviceBadge.y,
                             L.deviceBadge.w - 6.0f, L.deviceBadge.h };
        DrawTextCentered(font, txtR, devText, 0.175f, usingGp ? accentTextOnTint : goldTextOnTint, 3.0f);
    }

    // Close [X] button
    {
        const bool hovClose = PointInRect(mx, my, L.closeBtn);
        WinPlatform::DrawQuad(L.closeBtn.x, L.closeBtn.y, L.closeBtn.w, L.closeBtn.h,
                              hovClose ? pal.primary : pal.primaryBot);
        DrawRectBorder(L.closeBtn, 0.8f, WithAlpha(pal.primaryBevel, 0.85f));
        DrawTextCentered(font, L.closeBtn, "X", 0.22f, pal.primaryText, 2.0f);
    }
    WinPlatform::DrawQuad(L.modal.x + 6.0f, L.divHeaderY, L.modal.w - 12.0f, 0.9f, pal.line);

    // 3. Preset Pills + Gamepad Glyph Style Selector Toolbar
    DrawTextLeft(font, L.presetLbl, Loc::L("PRESET", "预设"), 0.18f, pal.sub, 1.0f, 1.0f);
    const int activePreset = cfg.GetMatchingPreset();
    for (int p = 0; p < InputConfig::kPresetCount; ++p) {
        const RectF& pr = L.presetBtn[p];
        const bool isAct = (activePreset == p);
        const bool hov   = !m_capturing && PointInRect(mx, my, pr);
        const Color4 brd = isAct ? pal.accent : (hov ? WithAlpha(pal.accent, 0.80f) : pal.line);
        const Color4 bg  = isAct
            ? WithAlpha(UiTheme::Lerp(isLight ? pal.panelTop : pal.well, pal.accent, isLight ? 0.16f : 0.22f), 0.96f)
            : (hov ? pal.btnTop : pal.btnBot);
        WinPlatform::DrawQuad(pr.x, pr.y, pr.w, pr.h, bg);
        DrawRectBorder(pr, 0.85f, brd);
        if (isAct) {
            WinPlatform::DrawQuad(pr.x + 1.0f, pr.y + pr.h - 2.0f, pr.w - 2.0f, 1.5f, pal.accent);
        }
        const Color4 txtCol = isAct ? accentTextOnTint : (hov ? pal.text : pal.sub);
        DrawTextCentered(font, pr, ShortPresetLabel(p, zh), 0.175f, txtCol, 4.0f);
    }

    WinPlatform::DrawQuad(L.toolbarSepX, L.presetLbl.y + 1.5f, 0.9f, L.presetLbl.h - 3.0f, pal.line);

    // Gamepad Glyph Style cycle
    DrawTextLeft(font, L.glyphLbl, Loc::L("GLYPH", "图标"), 0.175f, pal.sub, 1.0f, 1.0f);
    {
        const bool hovPrev = !m_capturing && PointInRect(mx, my, L.glyphPrevBtn);
        const bool hovPill = !m_capturing && PointInRect(mx, my, L.glyphPillBtn);
        const bool hovNext = !m_capturing && PointInRect(mx, my, L.glyphNextBtn);

        auto drawMiniArrow = [&](const RectF& r, const char* sym, bool hov) {
            WinPlatform::DrawQuad(r.x, r.y, r.w, r.h, hov ? pal.btnTop : pal.btnBot);
            DrawRectBorder(r, 0.8f, hov ? pal.accent : keycapBorder);
            DrawTextCentered(font, r, sym, 0.18f, hov ? accentTextOnTint : pal.text, 1.0f);
        };
        drawMiniArrow(L.glyphPrevBtn, "<", hovPrev);
        drawMiniArrow(L.glyphNextBtn, ">", hovNext);

        const Color4 pillBg = hovPill
            ? WithAlpha(UiTheme::Lerp(isLight ? pal.panelTop : pal.well, pal.accent, isLight ? 0.18f : 0.22f), 0.96f)
            : keycapBg;
        WinPlatform::DrawQuad(L.glyphPillBtn.x, L.glyphPillBtn.y, L.glyphPillBtn.w, L.glyphPillBtn.h, pillBg);
        DrawRectBorder(L.glyphPillBtn, 0.85f, hovPill ? pal.accent : WithAlpha(pal.accent, isLight ? 0.65f : 0.62f));
        DrawTextCentered(font, L.glyphPillBtn, ShortGlyphLabel(cfg.GetGamepadGlyphStyle(), zh),
                         0.18f, accentTextOnTint, 3.0f);
    }
    WinPlatform::DrawQuad(L.modal.x + 6.0f, L.divToolbarY, L.modal.w - 12.0f, 0.8f, pal.line);

    // 4. Column Header Strip
    WinPlatform::DrawQuad(L.colHeaderStrip.x, L.colHeaderStrip.y, L.colHeaderStrip.w, L.colHeaderStrip.h,
                          WithAlpha(pal.well, isLight ? 0.72f : 0.85f));
    DrawTextLeft(font, L.colActionHdr,       Loc::L("ACTION",    "功能操作"), 0.165f, pal.sub, 2.0f, 2.0f);
    DrawTextCentered(font, L.colPrimaryHdr,  Loc::L("PRIMARY",   "主按键"),   0.165f, pal.sub, 2.0f);
    DrawTextCentered(font, L.colSecondaryHdr,Loc::L("SECONDARY", "备用键"),   0.165f, pal.sub, 2.0f);
    DrawTextCentered(font, L.colGamepadHdr,  Loc::L("GAMEPAD",   "手柄映射"), 0.165f,
                     cfg.IsUsingGamepad() ? accentTextOnTint : pal.sub, 2.0f);

    // 5. All 11 Action Binding Rows
    for (int i = 0; i < InputConfig::kActionCount; ++i) {
        const InputAction act = static_cast<InputAction>(i);
        const ActionBinding& bind = cfg.GetBinding(act);
        const RectF& rr = L.actionRow[i];

        const bool rowFocused = (m_row == i);
        const bool hovRow = !m_capturing && PointInRect(mx, my, rr);
        const bool capThisRow = m_capturing && (m_captureAction == act);

        if (capThisRow || rowFocused) {
            WinPlatform::DrawGradientQuadH(rr.x, rr.y, rr.w, rr.h, pal.rowSelA, pal.rowSelB);
            const Color4 barCol = capThisRow ? pal.primary : pal.accent;
            WinPlatform::DrawQuad(rr.x, rr.y + 0.8f, 2.6f, rr.h - 1.6f, barCol);
        } else if (hovRow) {
            WinPlatform::DrawQuad(rr.x, rr.y, rr.w, rr.h, WithAlpha(pal.rowSelB, isLight ? 0.50f : 0.55f));
        } else if ((i & 1) == 1) {
            WinPlatform::DrawQuad(rr.x, rr.y, rr.w, rr.h, WithAlpha(pal.well, isLight ? 0.28f : 0.36f));
        }

        // Action Name
        DrawTextLeft(font, L.actionLbl[i], InputConfig::ActionName(act, zh), 0.195f,
                     (rowFocused || hovRow || capThisRow) ? pal.text : UiTheme::Lerp(pal.text, pal.sub, 0.25f),
                     2.0f, 3.0f);

        // Helper for Primary / Secondary tactile keycap slot
        auto drawSlot = [&](const RectF& sr, int code, bool isSec) {
            const bool isCap = m_capturing && m_captureAction == act && m_captureSecondary == isSec;
            const bool isSel = !m_capturing && rowFocused && ((isSec ? 1 : 0) == m_col);
            const bool isHov = !m_capturing && PointInRect(mx, my, sr);
            const bool isMouse = InputConfig::IsMouseBind(code);
            const bool isEmpty = (code == InputConfig::kBindNone);

            if (isCap) {
                const Color4 capFill = UiTheme::Lerp(pal.primary, pal.primaryBot, 0.35f * (1.0f - pulse));
                WinPlatform::DrawQuad(sr.x, sr.y, sr.w, sr.h, capFill);
                DrawRectBorder(sr, 1.1f, pal.primaryText);
                DrawTextCentered(font, sr, Loc::L("PRESS KEY...", "请按键..."), 0.18f, pal.primaryText, 4.0f);
                return;
            }

            const Color4 fill = (isSel || isHov) ? keycapHoverBg : keycapBg;
            const Color4 brd  = isSel ? pal.accent
                              : (isHov ? WithAlpha(pal.accent, 0.82f) : keycapBorder);
            WinPlatform::DrawQuad(sr.x, sr.y, sr.w, sr.h, fill);
            // Subtle bottom keycap bevel lip
            WinPlatform::DrawQuad(sr.x + 1.0f, sr.y + sr.h - 1.5f, sr.w - 2.0f, 1.0f,
                                  WithAlpha(pal.shadow, isLight ? 0.18f : 0.35f));
            DrawRectBorder(sr, isSel ? 1.0f : 0.8f, brd);

            if (isMouse) {
                WinPlatform::DrawQuad(sr.x + 1.5f, sr.y + 1.5f, 2.2f, sr.h - 3.0f, pal.gold);
            }

            const std::string label = cfg.GetBindingDisplayName(code, zh);
            const Color4 txtCol = isEmpty ? pal.mute
                                : (isMouse ? goldTextOnTint : pal.text);
            DrawTextCentered(font, sr, label, 0.19f, txtCol, 6.0f);
        };

        drawSlot(L.primaryBtn[i],   bind.primary,   false);
        drawSlot(L.secondaryBtn[i], bind.secondary, true);

        // Gamepad mapping preview pill (automatically reflects selected GlyphStyle)
        {
            const RectF& gr = L.gamepadPill[i];
            const bool padAct = cfg.IsUsingGamepad();
            const Color4 gBg  = padAct
                ? WithAlpha(UiTheme::Lerp(isLight ? pal.panelTop : pal.well, pal.accent, isLight ? 0.12f : 0.15f), 0.94f)
                : WithAlpha(pal.well, isLight ? 0.70f : 0.80f);
            const Color4 gBrd = padAct ? WithAlpha(pal.accent, 0.72f) : WithAlpha(pal.line, 0.90f);
            WinPlatform::DrawQuad(gr.x, gr.y, gr.w, gr.h, gBg);
            DrawRectBorder(gr, 0.75f, gBrd);
            const std::string gpLbl = cfg.GetGamepadPromptLabel(act, zh);
            DrawTextCentered(font, gr, gpLbl, 0.18f, padAct ? accentTextOnTint : pal.sub, 4.0f);
        }
    }

    // 6. Contextual Status / Capture / Feedback Strip
    WinPlatform::DrawQuad(L.modal.x + 6.0f, L.divStatusY, L.modal.w - 12.0f, 0.8f, pal.line);
    {
        const RectF& st = L.statusStrip;
        if (m_capturing) {
            const Color4 bg = WithAlpha(pal.primary, isLight ? 0.15f : 0.22f);
            WinPlatform::DrawQuad(st.x, st.y, st.w, st.h, bg);
            WinPlatform::DrawQuad(st.x, st.y, 3.0f, st.h, pal.primary);
            const Color4 capTxt = isLight ? pal.primary : UiTheme::Lerp(pal.primary, pal.text, 0.55f);
            DrawTextCentered(font, st,
                             Loc::L("LISTENING... PRESS ANY KEY OR MOUSE (LMB / RMB / MMB)   ·   [ESC] CANCEL",
                                    "正在捕获... 请按键盘按键或点击鼠标 (左/右/中键)   ·   [ESC] 取消"),
                             0.175f, capTxt, 8.0f);
        } else if (m_feedbackTimer > 0.0f && m_feedbackEn && m_feedbackZh) {
            const Color4 bg = WithAlpha(pal.accent, isLight ? 0.14f : 0.18f);
            WinPlatform::DrawQuad(st.x, st.y, st.w, st.h, bg);
            WinPlatform::DrawQuad(st.x, st.y, 3.0f, st.h, pal.accent);
            DrawTextCentered(font, st, zh ? m_feedbackZh : m_feedbackEn, 0.175f, accentTextOnTint, 8.0f);
        } else {
            WinPlatform::DrawQuad(st.x, st.y, st.w, st.h, WithAlpha(pal.well, isLight ? 0.45f : 0.55f));
            DrawTextCentered(font, st,
                             Loc::L("[CLICK / ENTER] REBIND   ·   [RMB / DEL] CLEAR   ·   [TAB] SLOT   ·   [ESC] SAVE",
                                    "[点击/回车] 改键   ·   [右键/DEL] 清空槽位   ·   [TAB] 切换槽位   ·   [ESC] 保存关闭"),
                             0.17f, pal.sub, 6.0f);
        }
    }

    // 7. Bottom Footer Buttons: Reset Defaults + Status + Save & Close
    {
        const bool selReset = !m_capturing && (m_row == kFooterRow && m_col == 0);
        const bool hovReset = !m_capturing && PointInRect(mx, my, L.resetBtn);
        const Color4 rBrd = (selReset || hovReset) ? pal.primary : pal.border;
        WinPlatform::DrawGradientQuad(L.resetBtn.x, L.resetBtn.y, L.resetBtn.w, L.resetBtn.h,
                                      (selReset || hovReset) ? pal.btnTop : pal.btnBot, pal.btnBot);
        DrawRectBorder(L.resetBtn, (selReset || hovReset) ? 1.1f : 0.85f, rBrd);
        const Color4 rTxt = (selReset || hovReset)
            ? (isLight ? pal.primary : UiTheme::Lerp(pal.primary, pal.text, 0.45f))
            : pal.text;
        DrawTextCentered(font, L.resetBtn, Loc::L("RESET DEFAULTS", "恢复默认设置"), 0.195f, rTxt, 6.0f);
    }

    // Middle footer info
    {
        const char* infoTxt = m_dirty
            ? Loc::L("* UNSAVED CHANGES", "* 有未保存修改")
            : Loc::L("AUTO-SAVED ON CLOSE", "关闭时自动保存");
        DrawTextCentered(font, L.footerInfo, infoTxt, 0.17f, m_dirty ? goldTextOnTint : pal.mute, 4.0f);
    }

    // Save & Close primary CTA
    {
        const bool selSave = !m_capturing && (m_row == kFooterRow && m_col == 1);
        const bool hovSave = !m_capturing && PointInRect(mx, my, L.saveCloseBtn);
        WinPlatform::DrawGradientQuad(L.saveCloseBtn.x, L.saveCloseBtn.y, L.saveCloseBtn.w, L.saveCloseBtn.h,
                                      pal.primary, pal.primaryBot);
        DrawRectBorder(L.saveCloseBtn, (selSave || hovSave) ? 1.2f : 0.9f,
                       (selSave || hovSave) ? pal.primaryText : pal.primaryBevel);
        DrawTextCentered(font, L.saveCloseBtn, Loc::L("SAVE & CLOSE", "保存并关闭"),
                         0.205f, pal.primaryText, 6.0f);
    }
}
