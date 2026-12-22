#include "engine/HgeFont.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
    uint32_t DecodeUtf8(std::string_view text, size_t& idx) {
        if (idx >= text.size()) return 0;
        uint8_t b0 = (uint8_t)text[idx];
        if (b0 < 0x80u) {
            idx += 1;
            return b0;
        }
        if ((b0 & 0xE0u) == 0xC0u && idx + 1 < text.size()) {
            uint8_t b1 = (uint8_t)text[idx + 1];
            if ((b1 & 0xC0u) == 0x80u) {
                idx += 2;
                return ((uint32_t)(b0 & 0x1Fu) << 6) | (uint32_t)(b1 & 0x3Fu);
            }
        } else if ((b0 & 0xF0u) == 0xE0u && idx + 2 < text.size()) {
            uint8_t b1 = (uint8_t)text[idx + 1];
            uint8_t b2 = (uint8_t)text[idx + 2];
            if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u) {
                idx += 3;
                return ((uint32_t)(b0 & 0x0Fu) << 12) | ((uint32_t)(b1 & 0x3Fu) << 6) | (uint32_t)(b2 & 0x3Fu);
            }
        } else if ((b0 & 0xF8u) == 0xF0u && idx + 3 < text.size()) {
            uint8_t b1 = (uint8_t)text[idx + 1];
            uint8_t b2 = (uint8_t)text[idx + 2];
            uint8_t b3 = (uint8_t)text[idx + 3];
            if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u && (b3 & 0xC0u) == 0x80u) {
                idx += 4;
                return ((uint32_t)(b0 & 0x07u) << 18) | ((uint32_t)(b1 & 0x3Fu) << 12) |
                       ((uint32_t)(b2 & 0x3Fu) << 6) | (uint32_t)(b3 & 0x3Fu);
            }
        }
        idx += 1;
        return (uint32_t)'?';
    }

    bool ContainsNonAscii(std::string_view s) {
        for (unsigned char c : s) {
            if (c >= 0x80u) return true;
        }
        return false;
    }
}

HgeFont::~HgeFont() {
    Unload();
}

void HgeFont::ClearBuckets() const {
    for (auto& kv : m_buckets) {
        WinPlatform::FreeTexture(kv.second.tex);
        WinPlatform::FreeTexture(kv.second.cjkTex);
    }
    m_buckets.clear();
}

bool HgeFont::Load(const std::string& assetsRoot, const std::string& fontName) {
    Unload();
    std::string candidates[4] = {
        assetsRoot + "/images/" + fontName + ".fnt",
        WinPlatform::GetExeDir() + "/../assets/" + fontName + ".fnt",
        "assets/" + fontName + ".fnt",
        "win_client/assets/" + fontName + ".fnt"
    };
    FILE* f = nullptr;
    std::string foundDir;
    for (const auto& cand : candidates) {
        f = std::fopen(cand.c_str(), "r");
        if (f) {
            size_t slash = cand.find_last_of("\\/");
            foundDir = (slash != std::string::npos) ? cand.substr(0, slash) : ".";
            break;
        }
    }
    if (!f) return false;

    char line[512];
    std::string bitmapName;
    while (std::fgets(line, sizeof(line), f)) {
        if (std::strncmp(line, "Bitmap=", 7) == 0) {
            bitmapName = line + 7;
            while (!bitmapName.empty() && (bitmapName.back() == '\r' || bitmapName.back() == '\n' || bitmapName.back() == ' ')) {
                bitmapName.pop_back();
            }
        } else if (std::strncmp(line, "BaseScale=", 10) == 0) {
            float bs = (float)std::atof(line + 10);
            if (bs >= 0.05f && bs <= 4.0f) m_baseScale = bs;
        } else if (std::strncmp(line, "Char=\"", 6) == 0) {
            char ch = line[6];
            const char* p = std::strchr(line + 7, ',');
            if (!p) continue;
            HgeGlyph g{};
            if (std::sscanf(p + 1, "%d,%d,%d,%d,%d,%d", &g.x, &g.y, &g.w, &g.h, &g.pre, &g.post) == 6) {
                unsigned char uch = (unsigned char)ch;
                if (uch < 128u) {
                    m_asciiGlyphs[uch] = g;
                    m_hasAscii[uch] = true;
                }
                if ((float)g.h > m_lineHeight) m_lineHeight = (float)g.h;
            }
        }
    }
    std::fclose(f);

    if (!bitmapName.empty()) {
        m_tex = WinPlatform::LoadTexture(foundDir + "/" + bitmapName + ".png");
        if (!m_tex.id) {
            m_tex = WinPlatform::LoadTexture(foundDir + "/" + bitmapName + ".jpg");
        }
    }
    return m_tex.id != 0;
}

bool HgeFont::LoadTrueType(const std::string& ttfPath, const std::string& systemFamily, bool pixelCrisp) {
    Unload();
    std::vector<uint8_t> rgba;
    int w = 0, h = 0;
    std::vector<FontBakedGlyph> baked;
    constexpr int kSeedPxH = 24;
    if (!WinPlatform::RasterizeTrueTypeAtlas(ttfPath, systemFamily, kSeedPxH, m_effectMode, pixelCrisp, rgba, w, h, baked)) {
        return false;
    }
    m_isTrueType = true;
    m_pixelCrisp = pixelCrisp;
    m_ttfPath = ttfPath;
    m_systemFamily = systemFamily;
    m_baseScale = 1.0f;
    m_lastBakeFrame = UINT64_MAX;
    m_bakesThisFrame = 0;

    SizeBucket b;
    b.tex = WinPlatform::CreateTextureFromRGBA(rgba.data(), w, h, pixelCrisp);
    b.targetPxH = kSeedPxH;
    b.lastUse = ++m_useCounter;
    for (const auto& bg : baked) {
        if (bg.cp < 128u) {
            b.asciiGlyphs[bg.cp] = { bg.x, bg.y, bg.w, bg.h, bg.pre, bg.post };
            b.hasAscii[bg.cp] = true;
        }
        if (bg.h > b.glyphH) b.glyphH = bg.h;
    }
    m_buckets[MakeBucketKey(m_effectMode, kSeedPxH)] = std::move(b);
    return true;
}

bool HgeFont::MatchesTrueType(const std::string& ttfPath, const std::string& systemFamily, bool pixelCrisp) const {
    return m_isTrueType && m_ttfPath == ttfPath && m_systemFamily == systemFamily &&
           m_pixelCrisp == pixelCrisp && !m_buckets.empty();
}

void HgeFont::Unload() {
    ClearBuckets();
    WinPlatform::FreeTexture(m_tex);
    m_cjkFallback.reset();
    std::memset(m_hasAscii, 0, sizeof(m_hasAscii));
    m_lineHeight = 32.0f;
    m_baseScale = 1.0f;
    m_isTrueType = false;
    m_pixelCrisp = false;
    m_ttfPath.clear();
    m_systemFamily.clear();
    m_lastBakeFrame = UINT64_MAX;
    m_bakesThisFrame = 0;
}

void HgeFont::SetUserScale(float s) {
    m_userScale = std::max(0.85f, std::min(1.25f, s));
    if (m_cjkFallback) m_cjkFallback->SetUserScale(m_userScale);
}

void HgeFont::SetEffectMode(int mode) {
    int clamped = std::max(0, std::min(3, mode));
    if (clamped != m_effectMode) {
        m_effectMode = clamped;
        if (m_cjkFallback) m_cjkFallback->SetEffectMode(clamped);
    }
}

int HgeFont::QuantizeTargetPxH(int rawPxH) const {
    int clamped = std::max(9, std::min(128, rawPxH));
    if (!m_pixelCrisp && clamped > 40) {
        clamped = std::min(128, (clamped + 1) & ~1);
    }
    return clamped;
}

HgeFont::SizeBucket* HgeFont::FindNearestBucket(int targetPxH) const {
    if (m_buckets.empty()) return nullptr;
    int bestKey = -1;
    int bestPx = -1;
    int bestDist = INT_MAX;
    for (const auto& kv : m_buckets) {
        if ((kv.first >> 12) != m_effectMode) continue;
        int px = (kv.first & 0xFFF);
        int dist = std::abs(px - targetPxH);
        if (dist < bestDist || (dist == bestDist && px > bestPx)) {
            bestDist = dist;
            bestPx = px;
            bestKey = kv.first;
        }
    }
    if (bestKey < 0) return nullptr;
    auto it = m_buckets.find(bestKey);
    it->second.lastUse = ++m_useCounter;
    return &it->second;
}

HgeFont::SizeBucket* HgeFont::GetOrBakeBucket(int targetPxH) const {
    if (!m_isTrueType) return nullptr;
    targetPxH = QuantizeTargetPxH(targetPxH);
    const int key = MakeBucketKey(m_effectMode, targetPxH);
    auto it = m_buckets.find(key);
    if (it != m_buckets.end()) {
        it->second.lastUse = ++m_useCounter;
        return &it->second;
    }

    uint64_t curFrame = WinPlatform::GetFrameIndex();
    if (curFrame != m_lastBakeFrame) {
        m_lastBakeFrame = curFrame;
        m_bakesThisFrame = 0;
    }
    SizeBucket* nearestForMode = FindNearestBucket(targetPxH);
    if (nearestForMode != nullptr) {
        if (WinPlatform::IsInSizeMove()) {
            return nearestForMode;
        }
        if (WinPlatform::IsFontBakeBudgetEnabled() && m_bakesThisFrame >= 2) {
            return nearestForMode;
        }
    }

    if (m_buckets.size() >= 96) {
        int evictKey = -1;
        uint64_t oldest = UINT64_MAX;
        for (const auto& kv : m_buckets) {
            if (kv.second.lastUse < oldest) {
                oldest = kv.second.lastUse;
                evictKey = kv.first;
            }
        }
        if (evictKey >= 0) {
            WinPlatform::FreeTexture(m_buckets[evictKey].tex);
            WinPlatform::FreeTexture(m_buckets[evictKey].cjkTex);
            m_buckets.erase(evictKey);
        }
    }
    std::vector<uint8_t> rgba;
    int w = 0, h = 0;
    std::vector<FontBakedGlyph> baked;
    if (!WinPlatform::RasterizeTrueTypeAtlas(m_ttfPath, m_systemFamily, targetPxH, m_effectMode, m_pixelCrisp, rgba, w, h, baked)) {
        return nearestForMode;
    }
    m_bakesThisFrame++;
    SizeBucket b;
    b.tex = WinPlatform::CreateTextureFromRGBA(rgba.data(), w, h, m_pixelCrisp);
    b.targetPxH = targetPxH;
    b.lastUse = ++m_useCounter;
    for (const auto& bg : baked) {
        if (bg.cp < 128u) {
            b.asciiGlyphs[bg.cp] = { bg.x, bg.y, bg.w, bg.h, bg.pre, bg.post };
            b.hasAscii[bg.cp] = true;
        }
        if (bg.h > b.glyphH) b.glyphH = bg.h;
    }
    auto res = m_buckets.emplace(key, std::move(b));
    return &res.first->second;
}

const HgeGlyph* HgeFont::GetOrBakeCjkGlyph(SizeBucket& b, uint32_t cp) const {
    auto it = b.cjkGlyphs.find(cp);
    if (it != b.cjkGlyphs.end()) return &it->second;

    std::vector<uint8_t> rgba;
    FontBakedGlyph bg{};
    if (!WinPlatform::RasterizeSingleGlyph(m_ttfPath, m_systemFamily, cp, b.targetPxH, m_effectMode, m_pixelCrisp, rgba, bg)) {
        return nullptr;
    }
    if (bg.w <= 0 || rgba.empty()) {
        HgeGlyph sp{ 0, 0, 0, bg.h, bg.pre, bg.post };
        auto res = b.cjkGlyphs.emplace(cp, sp);
        return &res.first->second;
    }

    constexpr int gutter = 2;
    const int pageW = (b.targetPxH >= 32) ? 1024 : 512;
    const int pageH = 512;
    if (!b.cjkTex.id) {
        std::vector<uint8_t> blank((size_t)pageW * (size_t)pageH * 4, 0);
        b.cjkTex = WinPlatform::CreateTextureFromRGBA(blank.data(), pageW, pageH, m_pixelCrisp);
        b.cjkCurX = gutter;
        b.cjkCurY = gutter;
        b.cjkRowH = 0;
    }
    if (b.cjkCurX + bg.w + gutter > pageW) {
        b.cjkCurX = gutter;
        b.cjkCurY += b.cjkRowH + gutter;
        b.cjkRowH = 0;
    }
    if (b.cjkCurY + bg.h + gutter > pageH) {
        WinPlatform::FreeTexture(b.cjkTex);
        b.cjkGlyphs.clear();
        std::vector<uint8_t> blank((size_t)pageW * (size_t)pageH * 4, 0);
        b.cjkTex = WinPlatform::CreateTextureFromRGBA(blank.data(), pageW, pageH, m_pixelCrisp);
        b.cjkCurX = gutter;
        b.cjkCurY = gutter;
        b.cjkRowH = 0;
    }
    if (bg.w + gutter * 2 > pageW || bg.h + gutter * 2 > pageH) {
        return nullptr;
    }

    WinPlatform::UpdateTextureSubRect(b.cjkTex, b.cjkCurX, b.cjkCurY, bg.w, bg.h, rgba.data());
    HgeGlyph hg{ b.cjkCurX, b.cjkCurY, bg.w, bg.h, bg.pre, bg.post };
    b.cjkCurX += bg.w + gutter;
    if (bg.h > b.cjkRowH) b.cjkRowH = bg.h;
    auto res = b.cjkGlyphs.emplace(cp, hg);
    return &res.first->second;
}

HgeFont* HgeFont::EnsureCjkFallback() const {
    if (!m_cjkFallback) {
        m_cjkFallback = std::make_unique<HgeFont>();
        m_cjkFallback->SetUserScale(m_userScale);
        m_cjkFallback->SetEffectMode(m_effectMode);
        if (!m_cjkFallback->LoadTrueType("", "Microsoft YaHei UI", false)) {
            m_cjkFallback.reset();
            return nullptr;
        }
    } else {
        m_cjkFallback->SetUserScale(m_userScale);
        m_cjkFallback->SetEffectMode(m_effectMode);
    }
    return m_cjkFallback.get();
}

void HgeFont::Render(float x, float y, std::string_view text, float scale, const Color4& col) const {
    if (text.empty()) return;
    if (m_isTrueType) {
        float pxX = std::max(0.25f, WinPlatform::GetViewportScaleX());
        float pxY = std::max(0.25f, WinPlatform::GetViewportScaleY());
        int targetPxH = std::max(9, std::min(128, (int)std::round(35.0f * scale * m_userScale * pxY)));
        SizeBucket* b = GetOrBakeBucket(targetPxH);
        if (!b || !b->tex.id) return;

        float bScale = (b->targetPxH > 0 && b->targetPxH != targetPxH)
                           ? ((float)targetPxH / (float)b->targetPxH)
                           : 1.0f;
        float startPxX = std::round(x * pxX);
        float curPxX = startPxX;
        float lineBaseY = y * pxY;
        float asciiY = std::round(lineBaseY - ((float)b->glyphH * bScale - (float)targetPxH) * 0.5f);
        float tw = (float)b->tex.width;
        float th = (float)b->tex.height;

        size_t idx = 0;
        while (idx < text.size()) {
            uint32_t cp = DecodeUtf8(text, idx);
            if (cp == '\n') {
                curPxX = startPxX;
                lineBaseY += (float)targetPxH;
                asciiY = std::round(lineBaseY - ((float)b->glyphH * bScale - (float)targetPxH) * 0.5f);
                continue;
            }
            const HgeGlyph* gPtr = nullptr;
            uint32_t texId = b->tex.id;
            float useTw = tw, useTh = th;
            float drawY = asciiY;
            if (cp < 128u) {
                if (b->hasAscii[cp]) gPtr = &b->asciiGlyphs[cp];
            } else {
                gPtr = GetOrBakeCjkGlyph(*b, cp);
                if (gPtr && b->cjkTex.id) {
                    texId = b->cjkTex.id;
                    useTw = (float)b->cjkTex.width;
                    useTh = (float)b->cjkTex.height;
                    drawY = std::round(lineBaseY - ((float)gPtr->h * bScale - (float)targetPxH) * 0.5f);
                }
            }
            if (!gPtr) {
                curPxX += (float)targetPxH * 0.45f;
                continue;
            }
            curPxX += (float)gPtr->pre * bScale;
            if (gPtr->w > 0 && gPtr->h > 0) {
                float u0 = (float)gPtr->x / useTw;
                float v0 = (float)gPtr->y / useTh;
                float u1 = (float)(gPtr->x + gPtr->w) / useTw;
                float v1 = (float)(gPtr->y + gPtr->h) / useTh;
                WinPlatform::DrawTexturedQuad(texId, curPxX / pxX, drawY / pxY,
                                              (float)gPtr->w * bScale / pxX, (float)gPtr->h * bScale / pxY,
                                              u0, v0, u1, v1, col);
            }
            curPxX += (float)(gPtr->w + gPtr->post) * bScale;
        }
        return;
    }

    if (ContainsNonAscii(text)) {
        if (HgeFont* fb = EnsureCjkFallback()) {
            fb->Render(x, y, text, scale, col);
            return;
        }
    }

    if (!m_tex.id) return;
    scale *= m_baseScale * m_userScale;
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
        unsigned char uc = (unsigned char)c;
        if (uc >= 128u || !m_hasAscii[uc]) {
            cx += 16.0f * scale;
            continue;
        }
        const HgeGlyph& g = m_asciiGlyphs[uc];
        cx += (float)g.pre * scale;
        float u0 = (float)g.x / tw;
        float v0 = (float)g.y / th;
        float u1 = (float)(g.x + g.w) / tw;
        float v1 = (float)(g.y + g.h) / th;
        WinPlatform::DrawTexturedQuad(m_tex.id, cx, cy, (float)g.w * scale, (float)g.h * scale, u0, v0, u1, v1, col);
        cx += (float)(g.w + g.post) * scale;
    }
}

float HgeFont::GetStringWidth(std::string_view text, float scale) const {
    if (text.empty()) return 0.0f;
    if (m_isTrueType) {
        float pxX = std::max(0.25f, WinPlatform::GetViewportScaleX());
        float pxY = std::max(0.25f, WinPlatform::GetViewportScaleY());
        int targetPxH = std::max(9, std::min(128, (int)std::round(35.0f * scale * m_userScale * pxY)));
        SizeBucket* b = GetOrBakeBucket(targetPxH);
        if (!b) return 0.0f;
        float bScale = (b->targetPxH > 0 && b->targetPxH != targetPxH)
                           ? ((float)targetPxH / (float)b->targetPxH)
                           : 1.0f;
        float maxW = 0.0f, curW = 0.0f;
        size_t idx = 0;
        while (idx < text.size()) {
            uint32_t cp = DecodeUtf8(text, idx);
            if (cp == '\n') {
                if (curW > maxW) maxW = curW;
                curW = 0.0f;
                continue;
            }
            const HgeGlyph* gPtr = nullptr;
            if (cp < 128u) {
                if (b->hasAscii[cp]) gPtr = &b->asciiGlyphs[cp];
            } else {
                gPtr = GetOrBakeCjkGlyph(*b, cp);
            }
            if (!gPtr) curW += (float)targetPxH * 0.45f;
            else curW += (float)(gPtr->pre + gPtr->w + gPtr->post) * bScale;
        }
        return ((curW > maxW) ? curW : maxW) / pxX;
    }

    if (ContainsNonAscii(text)) {
        if (HgeFont* fb = EnsureCjkFallback()) {
            return fb->GetStringWidth(text, scale);
        }
    }

    scale *= m_baseScale * m_userScale;
    float maxW = 0.0f;
    float curW = 0.0f;
    for (char c : text) {
        if (c == '\n') {
            if (curW > maxW) maxW = curW;
            curW = 0.0f;
            continue;
        }
        unsigned char uc = (unsigned char)c;
        if (uc >= 128u || !m_hasAscii[uc]) curW += 16.0f * scale;
        else curW += (float)(m_asciiGlyphs[uc].pre + m_asciiGlyphs[uc].w + m_asciiGlyphs[uc].post) * scale;
    }
    return (curW > maxW) ? curW : maxW;
}

float HgeFont::GetLineHeight(float scale) const {
    if (m_isTrueType) {
        return 35.0f * scale * m_userScale;
    }
    return m_lineHeight * m_baseScale * m_userScale * scale;
}
