#include "engine/InputConfig.h"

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
#include <cstring>

namespace {
    constexpr const char* kActionKeys[InputConfig::kActionCount] = {
        "bind_move_left",
        "bind_move_right",
        "bind_look_up",
        "bind_look_down",
        "bind_jump",
        "bind_dash",
        "bind_slash",
        "bind_checkpoint",
        "bind_restart",
        "bind_pause",
        "bind_peek"
    };

    inline int ActionIndex(InputAction a) {
        return static_cast<int>(a);
    }

    inline char ToUpperAscii(char c) {
        if (c >= 'a' && c <= 'z') return static_cast<char>(c - ('a' - 'A'));
        return c;
    }

    inline bool HasGamepadActivity(const GamepadState& gp) {
        if (!gp.connected) return false;
        if (gp.anyInput) return true;
        if (gp.left || gp.right || gp.up || gp.down ||
            gp.leftPressed || gp.rightPressed || gp.upPressed || gp.downPressed ||
            gp.jumpDown || gp.jumpPressed || gp.specialDown || gp.specialPressed ||
            gp.pausePressed || gp.restartPressed || gp.backPressed ||
            gp.shieldPressed || gp.slowMoPressed) {
            return true;
        }
        return std::fabs(gp.rightStickX) > 0.15f || std::fabs(gp.rightStickY) > 0.15f;
    }
}

InputConfig::InputConfig() {
    ApplyPreset(0);
}

bool InputConfig::IsValidAction(InputAction a) {
    const int idx = ActionIndex(a);
    return idx >= 0 && idx < kActionCount;
}

int InputConfig::NormalizeCode(int code) {
    if (code == VK_LSHIFT || code == VK_RSHIFT)     return VK_SHIFT;
    if (code == VK_LCONTROL || code == VK_RCONTROL) return VK_CONTROL;
    if (code == VK_LMENU || code == VK_RMENU)       return VK_MENU;
    return code;
}

bool InputConfig::IsMouseBind(int code) {
    return code == kBindMouseLeft || code == kBindMouseRight || code == kBindMouseMid;
}

bool InputConfig::IsValidCode(int code) {
    if (code == kBindNone) return true;
    if (IsMouseBind(code)) return true;
    return code >= 1 && code < 256;
}

std::array<ActionBinding, InputConfig::kActionCount> InputConfig::BuildPresetTable(int presetIdx) {
    std::array<ActionBinding, kActionCount> t{};
    const int idx = std::max(0, std::min(kPresetCount - 1, presetIdx));

    if (idx == 1) {
        // Preset 1: Keyboard Action (WASD + J/K/L)
        t[ActionIndex(InputAction::MoveLeft)]    = { 'A',       VK_LEFT   };
        t[ActionIndex(InputAction::MoveRight)]   = { 'D',       VK_RIGHT  };
        t[ActionIndex(InputAction::LookUp)]      = { 'W',       VK_UP     };
        t[ActionIndex(InputAction::LookDown)]    = { 'S',       VK_DOWN   };
        t[ActionIndex(InputAction::Jump)]        = { VK_SPACE,  'K'       };
        t[ActionIndex(InputAction::DashSpecial)] = { 'L',       VK_SHIFT  };
        t[ActionIndex(InputAction::SlashAttack)] = { 'J',       kBindNone };
        t[ActionIndex(InputAction::Checkpoint)]  = { 'C',       kBindNone };
        t[ActionIndex(InputAction::Restart)]     = { 'R',       kBindNone };
        t[ActionIndex(InputAction::Pause)]       = { VK_ESCAPE, 'P'       };
        t[ActionIndex(InputAction::PeekCamera)]  = { 'I',       kBindNone };
    } else if (idx == 2) {
        // Preset 2: Arcade Classic (Arrows + Z/X/C)
        t[ActionIndex(InputAction::MoveLeft)]    = { VK_LEFT,    'A'            };
        t[ActionIndex(InputAction::MoveRight)]   = { VK_RIGHT,   'D'            };
        t[ActionIndex(InputAction::LookUp)]      = { VK_UP,      'W'            };
        t[ActionIndex(InputAction::LookDown)]    = { VK_DOWN,    'S'            };
        t[ActionIndex(InputAction::Jump)]        = { 'Z',        VK_SPACE       };
        t[ActionIndex(InputAction::DashSpecial)] = { 'X',        VK_SHIFT       };
        t[ActionIndex(InputAction::SlashAttack)] = { 'C',        kBindMouseLeft };
        t[ActionIndex(InputAction::Checkpoint)]  = { 'V',        kBindNone      };
        t[ActionIndex(InputAction::Restart)]     = { 'R',        kBindNone      };
        t[ActionIndex(InputAction::Pause)]       = { VK_ESCAPE,  'P'            };
        t[ActionIndex(InputAction::PeekCamera)]  = { VK_CONTROL, kBindNone      };
    } else {
        // Preset 0: Default (WASD + Mouse / Arrows)
        t[ActionIndex(InputAction::MoveLeft)]    = { 'A',            VK_LEFT         };
        t[ActionIndex(InputAction::MoveRight)]   = { 'D',            VK_RIGHT        };
        t[ActionIndex(InputAction::LookUp)]      = { 'W',            VK_UP           };
        t[ActionIndex(InputAction::LookDown)]    = { 'S',            VK_DOWN         };
        t[ActionIndex(InputAction::Jump)]        = { VK_SPACE,       'Z'             };
        t[ActionIndex(InputAction::DashSpecial)] = { VK_SHIFT,       kBindMouseRight };
        t[ActionIndex(InputAction::SlashAttack)] = { kBindMouseLeft, 'J'             };
        t[ActionIndex(InputAction::Checkpoint)]  = { 'K',            'C'             };
        t[ActionIndex(InputAction::Restart)]     = { 'R',            kBindNone       };
        t[ActionIndex(InputAction::Pause)]       = { VK_ESCAPE,      'P'             };
        t[ActionIndex(InputAction::PeekCamera)]  = { VK_MENU,        kBindMouseMid   };
    }
    return t;
}

void InputConfig::ApplyPreset(int presetIdx) {
    m_bindings = BuildPresetTable(presetIdx);
}

int InputConfig::GetMatchingPreset() const {
    for (int p = 0; p < kPresetCount; ++p) {
        const auto preset = BuildPresetTable(p);
        bool matches = true;
        for (int i = 0; i < kActionCount; ++i) {
            if (m_bindings[i].primary != preset[i].primary ||
                m_bindings[i].secondary != preset[i].secondary) {
                matches = false;
                break;
            }
        }
        if (matches) return p;
    }
    return -1;
}

const ActionBinding& InputConfig::GetBinding(InputAction a) const {
    static const ActionBinding kEmpty{};
    if (!IsValidAction(a)) return kEmpty;
    return m_bindings[ActionIndex(a)];
}

int InputConfig::GetPrimary(InputAction a) const {
    return GetBinding(a).primary;
}

int InputConfig::GetSecondary(InputAction a) const {
    return GetBinding(a).secondary;
}

bool InputConfig::IsCodeDown(int code) {
    const int c = NormalizeCode(code);
    if (c == kBindNone)       return false;
    if (c == kBindMouseLeft)  return WinPlatform::IsMouseDown(0);
    if (c == kBindMouseRight) return WinPlatform::IsMouseDown(1);
    if (c == kBindMouseMid)   return WinPlatform::IsMouseDown(2);
    if (c > 0 && c < 256)     return WinPlatform::IsKeyDown(c);
    return false;
}

bool InputConfig::WasCodePressed(int code) {
    const int c = NormalizeCode(code);
    if (c == kBindNone)       return false;
    if (c == kBindMouseLeft)  return WinPlatform::WasMousePressed(0);
    if (c == kBindMouseRight) return WinPlatform::WasMousePressed(1);
    if (c == kBindMouseMid)   return WinPlatform::WasMousePressed(2);
    if (c > 0 && c < 256)     return WinPlatform::WasKeyPressed(c);
    return false;
}

bool InputConfig::IsActionDown(InputAction a) const {
    if (!IsValidAction(a)) return false;
    const ActionBinding& b = m_bindings[ActionIndex(a)];
    return IsCodeDown(b.primary) || IsCodeDown(b.secondary);
}

bool InputConfig::WasActionPressed(InputAction a) const {
    if (!IsValidAction(a)) return false;
    const ActionBinding& b = m_bindings[ActionIndex(a)];
    return WasCodePressed(b.primary) || WasCodePressed(b.secondary);
}

void InputConfig::UpdateActiveDevice(const GamepadState& gp) {
    if (!gp.connected) {
        m_usingGamepad = false;
        return;
    }
    if (WinPlatform::WasAnyKeyOrMouseInput()) {
        m_usingGamepad = false;
    } else if (HasGamepadActivity(gp)) {
        m_usingGamepad = true;
    }
}

void InputConfig::SetGamepadGlyphStyle(GamepadGlyphStyle s) {
    const int iv = static_cast<int>(s);
    if (iv < 0 || iv >= kGlyphStyleCount) {
        m_glyphStyle = GamepadGlyphStyle::Auto;
    } else {
        m_glyphStyle = s;
    }
}

std::string InputConfig::GetBindingDisplayName(int code, bool zh) const {
    const int c = NormalizeCode(code);
    if (c == kBindNone)       return zh ? "未设" : "---";
    if (c == kBindMouseLeft)  return zh ? "左键" : "LMB";
    if (c == kBindMouseRight) return zh ? "右键" : "RMB";
    if (c == kBindMouseMid)   return zh ? "中键" : "MMB";

    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
        return std::string(1, static_cast<char>(c));
    }

    switch (c) {
        case VK_SPACE:      return zh ? "空格" : "SPACE";
        case VK_SHIFT:      return "SHIFT";
        case VK_CONTROL:    return "CTRL";
        case VK_MENU:       return "ALT";
        case VK_ESCAPE:     return "ESC";
        case VK_RETURN:     return zh ? "回车" : "ENTER";
        case VK_TAB:        return "TAB";
        case VK_BACK:       return zh ? "退格" : "BKSP";
        case VK_DELETE:     return "DEL";
        case VK_INSERT:     return "INS";
        case VK_HOME:       return "HOME";
        case VK_END:        return "END";
        case VK_PRIOR:      return "PGUP";
        case VK_NEXT:       return "PGDN";
        case VK_LEFT:       return zh ? "←" : "LEFT";
        case VK_RIGHT:      return zh ? "→" : "RIGHT";
        case VK_UP:         return zh ? "↑" : "UP";
        case VK_DOWN:       return zh ? "↓" : "DOWN";
        case VK_OEM_1:      return ";";
        case VK_OEM_PLUS:   return "=";
        case VK_OEM_COMMA:  return ",";
        case VK_OEM_MINUS:  return "-";
        case VK_OEM_PERIOD: return ".";
        case VK_OEM_2:      return "/";
        case VK_OEM_3:      return "`";
        case VK_OEM_4:      return "[";
        case VK_OEM_5:      return "\\";
        case VK_OEM_6:      return "]";
        case VK_OEM_7:      return "'";
        case VK_MULTIPLY:   return "NUM*";
        case VK_ADD:        return "NUM+";
        case VK_SUBTRACT:   return "NUM-";
        case VK_DECIMAL:    return "NUM.";
        case VK_DIVIDE:     return "NUM/";
        default: break;
    }

    if (c >= VK_NUMPAD0 && c <= VK_NUMPAD9) {
        char buf[12]{};
        std::snprintf(buf, sizeof(buf), "NUM%d", c - VK_NUMPAD0);
        return std::string(buf);
    }
    if (c >= VK_F1 && c <= VK_F12) {
        char buf[12]{};
        std::snprintf(buf, sizeof(buf), "F%d", (c - VK_F1) + 1);
        return std::string(buf);
    }

    if (c > 0 && c < 256) {
        UINT scan = MapVirtualKeyA(static_cast<UINT>(c), MAPVK_VK_TO_VSC);
        if (scan != 0) {
            char nameBuf[32]{};
            LONG lParam = static_cast<LONG>(scan << 16);
            int len = GetKeyNameTextA(lParam, nameBuf, static_cast<int>(sizeof(nameBuf)));
            if (len > 0) {
                std::string out(nameBuf, static_cast<size_t>(std::min(len, 8)));
                for (char& ch : out) ch = ToUpperAscii(ch);
                return out;
            }
        }
        char fallback[16]{};
        std::snprintf(fallback, sizeof(fallback), "KEY%d", c);
        return std::string(fallback);
    }
    return zh ? "未设" : "---";
}

std::string InputConfig::GetGamepadPromptLabel(InputAction a, bool zh) const {
    (void)zh;
    const GamepadGlyphStyle effective =
        (m_glyphStyle == GamepadGlyphStyle::Auto) ? GamepadGlyphStyle::Xbox : m_glyphStyle;

    switch (a) {
        case InputAction::MoveLeft:
            return (effective == GamepadGlyphStyle::Xbox) ? "LS←" : "L←";
        case InputAction::MoveRight:
            return (effective == GamepadGlyphStyle::Xbox) ? "LS→" : "L→";
        case InputAction::LookUp:
            return (effective == GamepadGlyphStyle::Xbox) ? "LS↑" : "L↑";
        case InputAction::LookDown:
            return (effective == GamepadGlyphStyle::Xbox) ? "LS↓" : "L↓";
        case InputAction::Jump:
            if (effective == GamepadGlyphStyle::PlayStation) return "×";
            if (effective == GamepadGlyphStyle::Switch)      return "B";
            return "A";
        case InputAction::DashSpecial:
            if (effective == GamepadGlyphStyle::PlayStation) return "R2";
            if (effective == GamepadGlyphStyle::Switch)      return "ZR";
            return "RT";
        case InputAction::SlashAttack:
            if (effective == GamepadGlyphStyle::PlayStation) return "□";
            if (effective == GamepadGlyphStyle::Switch)      return "Y";
            return "X";
        case InputAction::Checkpoint:
            if (effective == GamepadGlyphStyle::PlayStation) return "L1";
            if (effective == GamepadGlyphStyle::Switch)      return "L";
            return "LB";
        case InputAction::Restart:
            if (effective == GamepadGlyphStyle::PlayStation) return "SHARE";
            if (effective == GamepadGlyphStyle::Switch)      return "-";
            return "BACK";
        case InputAction::Pause:
            if (effective == GamepadGlyphStyle::PlayStation) return "OPT";
            if (effective == GamepadGlyphStyle::Switch)      return "+";
            return "START";
        case InputAction::PeekCamera:
            if (effective == GamepadGlyphStyle::PlayStation) return "R3";
            if (effective == GamepadGlyphStyle::Switch)      return "RS";
            return "RS";
        default:
            return "---";
    }
}

std::string InputConfig::GetPromptLabel(InputAction a, bool zh) const {
    if (!IsValidAction(a)) return zh ? "未设" : "---";
    if (m_usingGamepad) {
        return GetGamepadPromptLabel(a, zh);
    }
    const ActionBinding& b = m_bindings[ActionIndex(a)];
    if (b.primary != kBindNone)   return GetBindingDisplayName(b.primary, zh);
    if (b.secondary != kBindNone) return GetBindingDisplayName(b.secondary, zh);
    return GetBindingDisplayName(kBindNone, zh);
}

void InputConfig::SetBinding(InputAction a, bool isSecondary, int newCode) {
    if (!IsValidAction(a)) return;
    const int code = NormalizeCode(newCode);
    if (!IsValidCode(code)) return;

    const int targetIdx = ActionIndex(a);
    ActionBinding& cur = m_bindings[targetIdx];
    int& targetSlot = isSecondary ? cur.secondary : cur.primary;
    int& otherSlot  = isSecondary ? cur.primary : cur.secondary;

    if (code == kBindNone) {
        targetSlot = kBindNone;
        // Guard against completely locking out Pause/Menu
        if (a == InputAction::Pause && cur.primary == kBindNone && cur.secondary == kBindNone) {
            cur.primary = VK_ESCAPE;
        }
        return;
    }

    if (targetSlot == code) return;

    const int oldCode = targetSlot;

    // If binding the same code already held by this action's other slot, swap them cleanly
    if (otherSlot == code) {
        targetSlot = code;
        otherSlot = oldCode;
        return;
    }

    // Resolve conflicts across all other actions without stranding another action unbound
    int swapCode = oldCode;
    for (int i = 0; i < kActionCount; ++i) {
        if (i == targetIdx) continue;
        ActionBinding& other = m_bindings[i];
        const bool otherIsPause = (i == ActionIndex(InputAction::Pause));

        if (other.primary == code) {
            if (swapCode != kBindNone && other.secondary != swapCode) {
                other.primary = swapCode;
                swapCode = kBindNone;
            } else if (other.secondary != kBindNone) {
                other.primary = other.secondary;
                other.secondary = kBindNone;
            } else {
                other.primary = otherIsPause ? VK_ESCAPE : kBindNone;
            }
        } else if (other.secondary == code) {
            if (other.primary == kBindNone && swapCode != kBindNone) {
                other.primary = swapCode;
                other.secondary = kBindNone;
                swapCode = kBindNone;
            } else {
                other.secondary = kBindNone;
            }
        }
    }

    targetSlot = code;

    // Final Pause safety check
    ActionBinding& pauseBind = m_bindings[ActionIndex(InputAction::Pause)];
    if (pauseBind.primary == kBindNone && pauseBind.secondary == kBindNone) {
        pauseBind.primary = VK_ESCAPE;
    }
}

std::string InputConfig::GetDefaultConfigPath() {
    std::string dir = WinPlatform::GetUserDataDir();
    if (dir.empty()) return "keybinds.cfg";
    const char back = dir.back();
    if (back != '/' && back != '\\') dir.push_back('/');
    dir += "keybinds.cfg";
    return dir;
}

bool InputConfig::Load(const std::string& path) {
    ApplyPreset(0);
    m_glyphStyle = GamepadGlyphStyle::Auto;

    const std::string resolvedPath = path.empty() ? GetDefaultConfigPath() : path;
    FILE* f = std::fopen(resolvedPath.c_str(), "r");
    if (!f) return false;

    char line[256]{};
    while (std::fgets(line, sizeof(line), f)) {
        if (line[0] == '#' || line[0] == '\r' || line[0] == '\n') continue;

        int iv = 0;
        if (std::sscanf(line, "glyph_style=%d", &iv) == 1) {
            SetGamepadGlyphStyle(static_cast<GamepadGlyphStyle>(
                std::max(0, std::min(kGlyphStyleCount - 1, iv))));
            continue;
        }

        for (int i = 0; i < kActionCount; ++i) {
            const char* key = kActionKeys[i];
            const size_t keyLen = std::strlen(key);
            if (std::strncmp(line, key, keyLen) == 0 && line[keyLen] == '=') {
                int p = 0;
                int s = 0;
                const int parsed = std::sscanf(line + keyLen + 1, "%d %d", &p, &s);
                if (parsed >= 1) {
                    p = NormalizeCode(p);
                    s = (parsed >= 2) ? NormalizeCode(s) : kBindNone;
                    if (!IsValidCode(p)) p = kBindNone;
                    if (!IsValidCode(s) || s == p) s = kBindNone;
                    m_bindings[i] = { p, s };
                }
                break;
            }
        }
    }
    std::fclose(f);

    // Ensure Pause is never completely unbound after loading a hand-edited file
    ActionBinding& pauseBind = m_bindings[ActionIndex(InputAction::Pause)];
    if (pauseBind.primary == kBindNone && pauseBind.secondary == kBindNone) {
        pauseBind.primary = VK_ESCAPE;
    }
    return true;
}

bool InputConfig::Save(const std::string& path) const {
    const std::string resolvedPath = path.empty() ? GetDefaultConfigPath() : path;
    if (resolvedPath.empty()) return false;

    const size_t sep = resolvedPath.find_last_of("\\/");
    if (sep != std::string::npos && sep > 0) {
        WinPlatform::EnsureDirectoryTree(resolvedPath.substr(0, sep));
    }

    const std::string tmpPath = resolvedPath + ".tmp";
    FILE* f = std::fopen(tmpPath.c_str(), "w");
    if (!f) return false;

    std::fprintf(f, "# Mini Dash Keybindings Config\n");
    std::fprintf(f, "version=1\n");
    std::fprintf(f, "glyph_style=%d\n", static_cast<int>(m_glyphStyle));
    for (int i = 0; i < kActionCount; ++i) {
        std::fprintf(f, "%s=%d %d\n", kActionKeys[i], m_bindings[i].primary, m_bindings[i].secondary);
    }
    std::fflush(f);
    std::fclose(f);

    if (!MoveFileExA(tmpPath.c_str(), resolvedPath.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::remove(tmpPath.c_str());
        return false;
    }
    return true;
}

const char* InputConfig::ActionName(InputAction a, bool zh) {
    static constexpr const char* kEn[kActionCount] = {
        "MOVE LEFT",
        "MOVE RIGHT",
        "LOOK / UP",
        "DUCK / DOWN",
        "JUMP",
        "DASH / SPEC",
        "SLASH / ATK",
        "CHECKPOINT",
        "QUICK RETRY",
        "PAUSE / MENU",
        "PEEK CAMERA"
    };
    static constexpr const char* kZh[kActionCount] = {
        "向左移动",
        "向右移动",
        "向上 / 抬望",
        "向下 / 下蹲",
        "跳跃 / 二段跳",
        "瞬闪 / 冲刺",
        "斩击 / 弹反",
        "存档旗 / 印记",
        "快速重开",
        "暂停 / 菜单",
        "远眺视野"
    };
    const int idx = ActionIndex(a);
    if (idx < 0 || idx >= kActionCount) return zh ? "未知操作" : "UNKNOWN";
    return zh ? kZh[idx] : kEn[idx];
}

const char* InputConfig::PresetName(int idx, bool zh) {
    static constexpr const char* kEn[kPresetCount] = {
        "WASD + MOUSE",
        "WASD + J/K/L",
        "ARROWS + Z/X/C"
    };
    static constexpr const char* kZh[kPresetCount] = {
        "WASD + 鼠标",
        "纯键盘 J/K/L",
        "街机 Z/X/C"
    };
    const int clamped = std::max(0, std::min(kPresetCount - 1, idx));
    return zh ? kZh[clamped] : kEn[clamped];
}

const char* InputConfig::GlyphStyleName(GamepadGlyphStyle s, bool zh) {
    static constexpr const char* kEn[kGlyphStyleCount] = {
        "AUTO (XBOX)",
        "XBOX",
        "PLAYSTATION",
        "SWITCH"
    };
    static constexpr const char* kZh[kGlyphStyleCount] = {
        "自动 (Xbox)",
        "Xbox 手柄",
        "PS 手柄",
        "Switch 手柄"
    };
    const int clamped = std::max(0, std::min(kGlyphStyleCount - 1, static_cast<int>(s)));
    return zh ? kZh[clamped] : kEn[clamped];
}
