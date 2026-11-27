#pragma once
#include "platform/win_platform.h"
#include <string>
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
    void SetAssetsRoot(const std::string& root) { m_root = root; }
    bool LoadAtlas(const std::string& atlasName);
    const Texture* LoadStandalone(const std::string& relPath);

    const SpriteEntry* FindSprite(const std::string& name) const;
    std::vector<std::string> ResolveAnimSequence(const std::string& firstName);
    void DrawSprite(const std::string& name, float x, float y, float w, float h,
                    bool flipX = false, float angleDeg = 0.0f,
                    const Color4& col = {1, 1, 1, 1}, bool flipY = false);
    void DrawSpriteCentered(const std::string& name, float cx, float cy,
                            float scaleX, float scaleY, float angleDeg = 0.0f,
                            const Color4& col = {1, 1, 1, 1});
    void DrawSpriteNative(const std::string& name, float x, float y,
                          float scale = 1.0f, bool flipX = false,
                          float angleDeg = 0.0f, const Color4& col = {1, 1, 1, 1});

    size_t GetLoadedTextureCount() const { return m_textures.size(); }
    size_t GetLoadedSpriteCount() const { return m_sprites.size(); }

    void Clear();

private:
    std::string m_root;
    std::vector<Texture> m_textures;
    std::unordered_map<std::string, size_t> m_standaloneMap;
    std::unordered_set<std::string> m_failedStandalone;
    std::unordered_map<std::string, SpriteEntry> m_sprites;
    std::unordered_map<std::string, bool> m_loadedAtlases;
};
