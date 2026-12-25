#pragma once
#include "engine/InputConfig.h"
#include "engine/HgeFont.h"
#include "engine/AudioSystem.h"
#include "platform/win_platform.h"

class ControlsModal {
public:
    static constexpr float kModalWidth  = 440.0f;
    static constexpr float kModalHeight = 284.0f;

    void Open();
    void Close();
    bool IsOpen() const { return m_open; }
    bool IsCapturingKey() const { return m_open && m_capturing; }

    // Returns true while modal is open and consuming input (including the frame it closes).
    bool Update(InputConfig& cfg, float mx, float my, bool clicked, bool rClicked,
                const GamepadState& gp, AudioSystem& audio);

    // Draws centered 440x284 modal inside (baseW, baseH) matching active dark or light uiSkin.
    void Draw(const InputConfig& cfg, const HgeFont& font, float baseW, float baseH,
              float mx, float my, int uiSkin = -1) const;

private:
    void StartCapture(InputAction action, bool isSecondary);
    void ClearSlotWithFeedback(InputConfig& cfg, InputAction action, bool isSecondary, AudioSystem& audio);
    void ApplyBindWithFeedback(InputConfig& cfg, int newCode, AudioSystem& audio);
    void SetFeedback(const char* en, const char* zh, float durationSec = 1.8f);

    bool        m_open             = false;
    bool        m_capturing        = false;
    bool        m_captureSecondary = false;
    InputAction m_captureAction    = InputAction::MoveLeft;
    int         m_row              = 0; // 0..10 action rows, 11 footer row (0=Reset, 1=Save&Close)
    int         m_col              = 0; // 0=Primary / Reset, 1=Secondary / Save&Close
    bool        m_dirty            = false;
    float       m_animTimer        = 0.0f;
    float       m_feedbackTimer    = 0.0f;
    const char* m_feedbackEn       = nullptr;
    const char* m_feedbackZh       = nullptr;
};
