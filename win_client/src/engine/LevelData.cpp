#include "engine/LevelData.h"
#include <cstdio>

bool LevelLoader::LoadLevel(const std::string& assetsRoot, int levelIndex, LevelFileData& out) {
    out = LevelFileData{};
    out.levelIndex = levelIndex;

    std::string path = assetsRoot + "/levels/level" + std::to_string(levelIndex) + ".txt";
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;

    int32_t numRects = 0;
    if (std::fread(&numRects, sizeof(int32_t), 1, f) != 1 || numRects < 0 || numRects > 20000) {
        std::fclose(f);
        return false;
    }

    out.rects.resize((size_t)numRects);
    if (numRects > 0) {
        if (std::fread(out.rects.data(), sizeof(RawGameRectData), (size_t)numRects, f) != (size_t)numRects) {
            std::fclose(f);
            return false;
        }
    }

    std::fread(out.footer, 1, sizeof(out.footer), f);
    std::fclose(f);
    out.valid = true;
    return true;
}
