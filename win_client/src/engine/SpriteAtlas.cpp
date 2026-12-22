#include "engine/SpriteAtlas.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
    template <typename T>
    bool ReadVal(FILE* f, T& out) {
        return std::fread(&out, sizeof(T), 1, f) == 1;
    }
}

bool SpriteAtlasManager::LoadAtlas(const std::string& atlasName) {
    if (m_loadedAtlases.count(atlasName)) return true;

    std::string cfgPath = m_root + "/images/" + atlasName + ".cfg";
    FILE* f = std::fopen(cfgPath.c_str(), "rb");
    if (!f) return false;

    int32_t flag = 0, numPages = 0;
    if (!ReadVal(f, flag) || !ReadVal(f, numPages) || numPages <= 0 || numPages > 64) {
        std::fclose(f);
        return false;
    }

    int baseTexIdx = (int)m_textures.size();
    for (int p = 0; p < numPages; ++p) {
        std::string pngPath = m_root + "/images/" + atlasName + std::to_string(p) + ".png";
        Texture tex = WinPlatform::LoadTexture(pngPath);
        if (!tex.id) {
            std::string jpgPath = m_root + "/images/" + atlasName + std::to_string(p) + ".jpg";
            tex = WinPlatform::LoadTexture(jpgPath);
        }
        m_textures.push_back(tex);
    }

    for (int p = 0; p < numPages; ++p) {
        int32_t numItems = 0;
        if (!ReadVal(f, numItems)) break;
        for (int i = 0; i < numItems; ++i) {
            int32_t slen = 0;
            if (!ReadVal(f, slen) || slen <= 0 || slen > 512) break;
            std::string name(slen, '\0');
            if (std::fread(&name[0], 1, slen, f) != (size_t)slen) break;
            while (!name.empty() && name.back() == '\0') name.pop_back();

            int32_t vals[8]{};
            if (std::fread(vals, sizeof(int32_t), 8, f) != 8) break;

            // Exact Atlas::LoadImage order (0x00038f0e..0x00038f90):
            // vals[0]=padLeft, vals[1]=padTop, vals[2]=w, vals[3]=h,
            // vals[4]=offsetX, vals[5]=offsetY, vals[6]=atlas_x, vals[7]=atlas_y
            SpriteEntry entry;
            entry.name = name;
            entry.page = p;
            entry.padLeft = vals[0];
            entry.padTop = vals[1];
            entry.w = vals[2];
            entry.h = vals[3];
            entry.offsetX = vals[4];
            entry.offsetY = vals[5];
            entry.x = vals[6];
            entry.y = vals[7];
            entry.texIndex = baseTexIdx + p;

            auto existing = m_spriteIndex.find(name);
            if (existing != m_spriteIndex.end()) {
                SpriteEntry& dst = m_spritePool[existing->second];
                dst.page = entry.page;
                dst.x = entry.x;
                dst.y = entry.y;
                dst.w = entry.w;
                dst.h = entry.h;
                dst.padLeft = entry.padLeft;
                dst.padTop = entry.padTop;
                dst.offsetX = entry.offsetX;
                dst.offsetY = entry.offsetY;
                dst.texIndex = entry.texIndex;
            } else {
                size_t idx = m_spritePool.size();
                m_spritePool.push_back(std::move(entry));
                m_spriteIndex.emplace(std::string_view(m_spritePool.back().name), idx);
            }
        }
    }

    std::fclose(f);
    m_loadedAtlases[atlasName] = true;
    return true;
}

const Texture* SpriteAtlasManager::LoadStandalone(std::string_view relPath) {
    auto it = m_standaloneMap.find(relPath);
    if (it != m_standaloneMap.end()) return &m_textures[it->second];
    if (m_failedStandalone.count(relPath)) return nullptr;

    std::string relStr(relPath);
    Texture tex = WinPlatform::LoadTexture(m_root + "/" + relStr);
    if (!tex.id) {
        std::string fallbacks[3] = {
            WinPlatform::GetExeDir() + "/../assets/" + relStr,
            "assets/" + relStr,
            "win_client/assets/" + relStr
        };
        for (const auto& fb : fallbacks) {
            tex = WinPlatform::LoadTexture(fb);
            if (tex.id) break;
        }
    }
    if (!tex.id) {
        m_standaloneKeys.push_back(std::move(relStr));
        m_failedStandalone.insert(std::string_view(m_standaloneKeys.back()));
        return nullptr;
    }
    size_t idx = m_textures.size();
    m_textures.push_back(tex);
    m_standaloneKeys.push_back(std::move(relStr));
    m_standaloneMap.emplace(std::string_view(m_standaloneKeys.back()), idx);
    return &m_textures[idx];
}

const Texture* SpriteAtlasManager::LoadStandaloneBySpriteName(std::string_view name) {
    char pathBuf[256];
    if (name.size() + 12 <= sizeof(pathBuf)) {
        int n = std::snprintf(pathBuf, sizeof(pathBuf), "images/%.*s.png", (int)name.size(), name.data());
        if (n > 0 && (size_t)n < sizeof(pathBuf)) {
            return LoadStandalone(std::string_view(pathBuf, (size_t)n));
        }
    }
    std::string relPath;
    relPath.reserve(name.size() + 11);
    relPath.append("images/").append(name).append(".png");
    return LoadStandalone(relPath);
}

const SpriteEntry* SpriteAtlasManager::FindSprite(std::string_view name) const {
    auto it = m_spriteIndex.find(name);
    if (it != m_spriteIndex.end()) return &m_spritePool[it->second];
    return nullptr;
}

bool SpriteAtlasManager::GetSpriteSize(std::string_view name, int& outW, int& outH) {
    outW = 0;
    outH = 0;
    if (name.empty()) return false;
    if (const SpriteEntry* sp = FindSprite(name)) {
        outW = sp->w;
        outH = sp->h;
        return (sp->w > 0 && sp->h > 0);
    }
    if (const Texture* st = LoadStandaloneBySpriteName(name)) {
        outW = st->width;
        outH = st->height;
        return (st->width > 0 && st->height > 0);
    }
    return false;
}

std::vector<std::string> SpriteAtlasManager::ResolveAnimSequence(const std::string& firstName) {
    std::vector<std::string> seq;
    if (firstName.empty()) return seq;
    seq.push_back(firstName);

    // Detect trailing _01 or _0001
    size_t n = firstName.size();
    std::string prefix;
    int digits = 0;
    if (n >= 5 && firstName.substr(n - 5) == "_0001") {
        prefix = firstName.substr(0, n - 4);
        digits = 4;
    } else if (n >= 3 && firstName.substr(n - 3) == "_01") {
        prefix = firstName.substr(0, n - 2);
        digits = 2;
    } else {
        return seq;
    }

    for (int f = 2; f <= 30; ++f) {
        char buf[16];
        if (digits == 4) std::snprintf(buf, sizeof(buf), "%04d", f);
        else std::snprintf(buf, sizeof(buf), "%02d", f);
        std::string cand = prefix + buf;
        if (FindSprite(cand) || LoadStandaloneBySpriteName(cand)) {
            seq.push_back(cand);
        } else {
            break;
        }
    }
    return seq;
}

bool SpriteAtlasManager::DrawSprite(std::string_view name, float x, float y, float w, float h,
                                    bool flipX, float angleDeg, const Color4& col, bool flipY) {
    if (name.empty()) return false;
    const SpriteEntry* sp = FindSprite(name);
    if (sp && sp->texIndex >= 0 && (size_t)sp->texIndex < m_textures.size()) {
        const Texture& tex = m_textures[(size_t)sp->texIndex];
        if (tex.id) {
            float tw = (float)tex.width;
            float th = (float)tex.height;
            float insetX = (sp->w > 2) ? 0.5f : 0.0f;
            float insetY = (sp->h > 2) ? 0.5f : 0.0f;
            float u0 = ((float)sp->x + insetX) / tw;
            float v0 = ((float)sp->y + insetY) / th;
            float u1 = ((float)(sp->x + sp->w) - insetX) / tw;
            float v1 = ((float)(sp->y + sp->h) - insetY) / th;
            if (flipX) { float t = u0; u0 = u1; u1 = t; }
            if (flipY) { float t = v0; v0 = v1; v1 = t; }
            WinPlatform::DrawTexturedQuad(tex.id, x, y, w, h, u0, v0, u1, v1, col, angleDeg);
            return true;
        }
    }

    const Texture* st = LoadStandaloneBySpriteName(name);
    if (st && st->id) {
        float u0 = flipX ? 1.0f : 0.0f;
        float u1 = flipX ? 0.0f : 1.0f;
        float v0 = flipY ? 1.0f : 0.0f;
        float v1 = flipY ? 0.0f : 1.0f;
        WinPlatform::DrawTexturedQuad(st->id, x, y, w, h, u0, v0, u1, v1, col, angleDeg);
        return true;
    }
    return false;
}

bool SpriteAtlasManager::DrawSpriteCentered(std::string_view name, float cx, float cy,
                                            float scaleX, float scaleY, float angleDeg,
                                            const Color4& col) {
    if (name.empty()) return false;
    bool flipX = scaleX < 0.0f;
    bool flipY = scaleY < 0.0f;
    float sx = flipX ? -scaleX : scaleX;
    float sy = flipY ? -scaleY : scaleY;

    const SpriteEntry* sp = FindSprite(name);
    if (sp && sp->texIndex >= 0 && (size_t)sp->texIndex < m_textures.size()) {
        const Texture& tex = m_textures[(size_t)sp->texIndex];
        if (tex.id) {
            float w = (float)sp->w * sx;
            float h = (float)sp->h * sy;
            // Exact Display::BlitScaled / BlitRotatedScale center offset (vals[4]=offsetX, vals[5]=offsetY)
            // Rotated around the rect center (cx, cy) matching Texture2D::BlitAtPointUsingRectFlipYWithAngle (0x0009172e)
            float offX = -(float)sp->offsetX * scaleX;
            float offY = -(float)sp->offsetY * scaleY;
            float rotOffX = offX;
            float rotOffY = offY;
            if (std::fabs(angleDeg) > 0.001f) {
                float rad = angleDeg * 0.0174532925f;
                float c = std::cos(rad);
                float s = std::sin(rad);
                rotOffX = offX * c - offY * s;
                rotOffY = offX * s + offY * c;
            }
            float tw = (float)tex.width;
            float th = (float)tex.height;
            float insetX = (sp->w > 2) ? 0.5f : 0.0f;
            float insetY = (sp->h > 2) ? 0.5f : 0.0f;
            float u0 = ((float)sp->x + insetX) / tw;
            float v0 = ((float)sp->y + insetY) / th;
            float u1 = ((float)(sp->x + sp->w) - insetX) / tw;
            float v1 = ((float)(sp->y + sp->h) - insetY) / th;
            if (flipX) { float t = u0; u0 = u1; u1 = t; }
            if (flipY) { float t = v0; v0 = v1; v1 = t; }
            WinPlatform::DrawTexturedQuad(tex.id, cx + rotOffX - w * 0.5f, cy + rotOffY - h * 0.5f,
                                          w, h, u0, v0, u1, v1, col, angleDeg);
            return true;
        }
    }

    const Texture* st = LoadStandaloneBySpriteName(name);
    if (st && st->id) {
        float w = (float)st->width * sx;
        float h = (float)st->height * sy;
        float u0 = flipX ? 1.0f : 0.0f;
        float u1 = flipX ? 0.0f : 1.0f;
        float v0 = flipY ? 1.0f : 0.0f;
        float v1 = flipY ? 0.0f : 1.0f;
        WinPlatform::DrawTexturedQuad(st->id, cx - w * 0.5f, cy - h * 0.5f,
                                      w, h, u0, v0, u1, v1, col, angleDeg);
        return true;
    }
    return false;
}

void SpriteAtlasManager::Clear() {
    for (auto& t : m_textures) {
        WinPlatform::FreeTexture(t);
    }
    m_textures.clear();
    m_spriteIndex.clear();
    m_standaloneMap.clear();
    m_failedStandalone.clear();
    m_spritePool.clear();
    m_standaloneKeys.clear();
    m_loadedAtlases.clear();
}
