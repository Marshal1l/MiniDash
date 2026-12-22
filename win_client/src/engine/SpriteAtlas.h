#pragma once
#include "platform/win_platform.h"
#include <deque>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct SpriteEntry {
    std::string name;
    int page = 0;
    int x = 0, y = 0, w = 0, h = 0;
    int padLeft = 0, padTop = 0;
    int offsetX = 0, offsetY = 0;
    int texIndex = -1; // Index into m_textures (never a dangling pointer!)
};

class SpriteAtlasManager {
public:
    SpriteAtlasManager() = default;
    SpriteAtlasManager(const SpriteAtlasManager&) = delete;
    SpriteAtlasManager& operator=(const SpriteAtlasManager&) = delete;

    void SetAssetsRoot(const std::string& root) { m_root = root; }
    bool LoadAtlas(const std::string& atlasName);
    const Texture* LoadStandalone(std::string_view relPath);

    const SpriteEntry* FindSprite(std::string_view name) const;
    bool GetSpriteSize(std::string_view name, int& outW, int& outH);
    std::vector<std::string> ResolveAnimSequence(const std::string& firstName);
    bool DrawSprite(std::string_view name, float x, float y, float w, float h,
                    bool flipX = false, float angleDeg = 0.0f,
                    const Color4& col = {1, 1, 1, 1}, bool flipY = false);
    bool DrawSpriteCentered(std::string_view name, float cx, float cy,
                            float scaleX, float scaleY, float angleDeg = 0.0f,
                            const Color4& col = {1, 1, 1, 1});

    size_t GetLoadedTextureCount() const { return m_textures.size(); }
    size_t GetLoadedSpriteCount() const { return m_spriteIndex.size(); }

    void Clear();

private:
    const Texture* LoadStandaloneBySpriteName(std::string_view name);

    std::string m_root;
    std::vector<Texture> m_textures;
    std::deque<std::string> m_standaloneKeys;
    std::unordered_map<std::string_view, size_t> m_standaloneMap;
    std::unordered_set<std::string_view> m_failedStandalone;
    std::deque<SpriteEntry> m_spritePool;
    std::unordered_map<std::string_view, size_t> m_spriteIndex;
    std::unordered_map<std::string, bool> m_loadedAtlases;
};
