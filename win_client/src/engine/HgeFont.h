#pragma once
#include "platform/win_platform.h"
#include <string>
#include <unordered_map>

struct HgeGlyph {
    int x = 0, y = 0, w = 0, h = 0;
    int pre = 0, post = 0;
};

class HgeFont {
public:
    bool Load(const std::string& assetsRoot, const std::string& fontName);
    void Unload();

    void Render(float x, float y, const std::string& text,
                float scale = 1.0f, const Color4& col = {1, 1, 1, 1}) const;
    float GetStringWidth(const std::string& text, float scale = 1.0f) const;

private:
    Texture m_tex{};
    std::unordered_map<char, HgeGlyph> m_glyphs;
    float m_lineHeight = 32.0f;
};
