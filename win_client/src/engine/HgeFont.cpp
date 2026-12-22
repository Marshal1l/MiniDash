#include "engine/HgeFont.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

bool HgeFont::Load(const std::string& assetsRoot, const std::string& fontName) {
    Unload();
    std::string fntPath = assetsRoot + "/images/" + fontName + ".fnt";
    FILE* f = std::fopen(fntPath.c_str(), "r");
    if (!f) return false;

    char line[512];
    std::string bitmapName;
    while (std::fgets(line, sizeof(line), f)) {
        if (std::strncmp(line, "Bitmap=", 7) == 0) {
            bitmapName = line + 7;
            while (!bitmapName.empty() && (bitmapName.back() == '\r' || bitmapName.back() == '\n' || bitmapName.back() == ' ')) {
                bitmapName.pop_back();
            }
        } else if (std::strncmp(line, "Char=\"", 6) == 0) {
            char ch = line[6];
            const char* p = std::strchr(line + 7, ',');
            if (!p) continue;
            HgeGlyph g{};
            if (std::sscanf(p + 1, "%d,%d,%d,%d,%d,%d", &g.x, &g.y, &g.w, &g.h, &g.pre, &g.post) == 6) {
                m_glyphs[ch] = g;
                if ((float)g.h > m_lineHeight) m_lineHeight = (float)g.h;
            }
        }
    }
    std::fclose(f);

    if (!bitmapName.empty()) {
        m_tex = WinPlatform::LoadTexture(assetsRoot + "/images/" + bitmapName + ".png");
        if (!m_tex.id) {
            m_tex = WinPlatform::LoadTexture(assetsRoot + "/images/" + bitmapName + ".jpg");
        }
    }
    return m_tex.id != 0;
}

void HgeFont::Unload() {
    WinPlatform::FreeTexture(m_tex);
    m_glyphs.clear();
    m_lineHeight = 32.0f;
}

void HgeFont::Render(float x, float y, const std::string& text, float scale, const Color4& col) const {
    if (!m_tex.id) return;
    float cx = x;
    float cy = y;
    float tw = (float)m_tex.width;
    float th = (float)m_tex.height;

    for (char c : text) {
        if (c == '\n') {
            cx = x;
            cy += m_lineHeight * scale;
            continue;
        }
        auto it = m_glyphs.find(c);
        if (it == m_glyphs.end()) {
            cx += 16.0f * scale;
            continue;
        }
        const HgeGlyph& g = it->second;
        cx += (float)g.pre * scale;
        float u0 = (float)g.x / tw;
        float v0 = (float)g.y / th;
        float u1 = (float)(g.x + g.w) / tw;
        float v1 = (float)(g.y + g.h) / th;
        WinPlatform::DrawTexturedQuad(m_tex.id, cx, cy, (float)g.w * scale, (float)g.h * scale, u0, v0, u1, v1, col);
        cx += (float)(g.w + g.post) * scale;
    }
}

float HgeFont::GetStringWidth(const std::string& text, float scale) const {
    float maxW = 0.0f;
    float curW = 0.0f;
    for (char c : text) {
        if (c == '\n') {
            if (curW > maxW) maxW = curW;
            curW = 0.0f;
            continue;
        }
        auto it = m_glyphs.find(c);
        if (it == m_glyphs.end()) curW += 16.0f * scale;
        else curW += (float)(it->second.pre + it->second.w + it->second.post) * scale;
    }
    return (curW > maxW) ? curW : maxW;
}
