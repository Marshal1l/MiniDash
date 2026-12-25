#pragma once
#include "platform/win_platform.h"
#include <array>
#include <string>

enum class InputAction : int {
    MoveLeft = 0,
    MoveRight,
    LookUp,
    LookDown,
    Jump,
    DashSpecial,
    SlashAttack,
    Checkpoint,
    Restart,
    Pause,
    PeekCamera,
    Count
};

enum class GamepadGlyphStyle : int {
    Auto = 0,
    Xbox = 1,
    PlayStation = 2,
    Switch = 3
};

struct ActionBinding {
    int primary = 0;
    int secondary = 0;
};

inline constexpr int kBindNone       = 0;
inline constexpr int kBindMouseLeft  = -1;
inline constexpr int kBindMouseRight = -2;
inline constexpr int kBindMouseMid   = -3;

class InputConfig {
public:
    static constexpr int kBindNone       = ::kBindNone;
    static constexpr int kBindMouseLeft  = ::kBindMouseLeft;
    static constexpr int kBindMouseRight = ::kBindMouseRight;
    static constexpr int kBindMouseMid   = ::kBindMouseMid;

    static constexpr int kActionCount     = static_cast<int>(InputAction::Count);
    static constexpr int kPresetCount     = 3;
    static constexpr int kGlyphStyleCount = 4;

    InputConfig();

    void ApplyPreset(int presetIdx);
    int  GetMatchingPreset() const;

    const ActionBinding& GetBinding(InputAction a) const;
    int GetPrimary(InputAction a) const;
    int GetSecondary(InputAction a) const;

    bool IsActionDown(InputAction a) const;
    bool WasActionPressed(InputAction a) const;

    void UpdateActiveDevice(const GamepadState& gp);
    bool IsUsingGamepad() const { return m_usingGamepad; }

    void SetGamepadGlyphStyle(GamepadGlyphStyle s);
    GamepadGlyphStyle GetGamepadGlyphStyle() const { return m_glyphStyle; }

    std::string GetBindingDisplayName(int code, bool zh) const;
    std::string GetPromptLabel(InputAction a, bool zh) const;
    std::string GetGamepadPromptLabel(InputAction a, bool zh) const;

    void SetBinding(InputAction a, bool isSecondary, int newCode);

    bool Load(const std::string& path = "");
    bool Save(const std::string& path = "") const;

    static std::string GetDefaultConfigPath();
    static bool IsCodeDown(int code);
    static bool WasCodePressed(int code);
    static int  NormalizeCode(int code);
    static bool IsMouseBind(int code);
    static bool IsValidCode(int code);

    static const char* ActionName(InputAction a, bool zh);
    static const char* PresetName(int idx, bool zh);
    static const char* GlyphStyleName(GamepadGlyphStyle s, bool zh);

private:
    static bool IsValidAction(InputAction a);
    static std::array<ActionBinding, kActionCount> BuildPresetTable(int presetIdx);

    std::array<ActionBinding, kActionCount> m_bindings{};
    GamepadGlyphStyle m_glyphStyle = GamepadGlyphStyle::Auto;
    bool m_usingGamepad = false;
};
