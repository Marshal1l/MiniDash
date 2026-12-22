#pragma once
#include "platform/win_platform.h"
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

struct HgeGlyph {
    int x = 0, y = 0, w = 0, h = 0;
    int pre = 0, post = 0;
};

class HgeFont {
public:
    ~HgeFont();
    bool Load(const std::string& assetsRoot, const std::string& fontName);
    bool LoadTrueType(const std::string& ttfPath, const std::string& systemFamily, bool pixelCrisp = false);
    void Unload();

    void SetUserScale(float s);
    float GetUserScale() const { return m_userScale; }
    void SetEffectMode(int mode);
    int GetEffectMode() const { return m_effectMode; }
    bool IsTrueType() const { return m_isTrueType; }
    bool MatchesTrueType(const std::string& ttfPath, const std::string& systemFamily, bool pixelCrisp) const;
    bool IsClassicLoaded() const { return !m_isTrueType && m_tex.id != 0; }
    size_t GetBucketCount() const { return m_buckets.size(); }
    float GetBaseScale() const { return m_baseScale; }

    void Render(float x, float y, std::string_view text,
                float scale = 1.0f, const Color4& col = {1, 1, 1, 1}) const;
    float GetStringWidth(std::string_view text, float scale = 1.0f) const;
    float GetLineHeight(float scale = 1.0f) const;

private:
    struct SizeBucket {
        Texture tex{};
        HgeGlyph asciiGlyphs[128]{};
        bool hasAscii[128]{};
        int glyphH = 16;
        int targetPxH = 16;
        uint64_t lastUse = 0;

        // Lazy dynamic CJK glyph shelf page (allocated only when codepoint >= 128 is rendered)
        Texture cjkTex{};
        std::unordered_map<uint32_t, HgeGlyph> cjkGlyphs;
        int cjkCurX = 2;
        int cjkCurY = 2;
        int cjkRowH = 0;
    };

    static int MakeBucketKey(int effectMode, int targetPxH) {
        return (effectMode << 12) | (targetPxH & 0xFFF);
    }
    int QuantizeTargetPxH(int rawPxH) const;
    SizeBucket* FindNearestBucket(int targetPxH) const;
    SizeBucket* GetOrBakeBucket(int targetPxH) const;
    const HgeGlyph* GetOrBakeCjkGlyph(SizeBucket& b, uint32_t cp) const;
    void ClearBuckets() const;
    HgeFont* EnsureCjkFallback() const;

    // Legacy bitmap .fnt state
    Texture m_tex{};
    HgeGlyph m_asciiGlyphs[128]{};
    bool m_hasAscii[128]{};
    float m_lineHeight = 32.0f;
    float m_baseScale = 1.0f;
    mutable std::unique_ptr<HgeFont> m_cjkFallback;

    // Dynamic TrueType state (1:1 physical-pixel snapped multi-bucket cache)
    bool m_isTrueType = false;
    bool m_pixelCrisp = false;
    std::string m_ttfPath;
    std::string m_systemFamily;
    float m_userScale = 1.0f;
    int m_effectMode = 1; // 0=OFF, 1=SHADOW, 2=THIN, 3=BOLD
    mutable std::unordered_map<int, SizeBucket> m_buckets;
    mutable uint64_t m_useCounter = 0;
    mutable uint64_t m_lastBakeFrame = UINT64_MAX;
    mutable int m_bakesThisFrame = 0;
};
