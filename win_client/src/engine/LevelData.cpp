#include "engine/LevelData.h"
#include "game/ClassicHybridBuilder.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstdio>
#include <cstring>

bool LevelLoader::LoadLevelFromPath(const std::string& fullPath, int levelIndexHint, LevelFileData& out) {
    out = LevelFileData{};
    out.levelIndex = levelIndexHint;

    FILE* f = std::fopen(fullPath.c_str(), "rb");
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

    size_t gotFooter = std::fread(out.footer, 1, sizeof(out.footer), f);
    std::fclose(f);
    (void)gotFooter;
    out.footerSize = sizeof(out.footer);
    out.valid = true;
    return true;
}

bool LevelLoader::LoadLevel(const std::string& assetsRoot, int levelIndex, LevelFileData& out) {
    if (ClassicHybridBuilder::IsHybridLevel(levelIndex)) {
        return ClassicHybridBuilder::BuildLevel(levelIndex, out);
    }
    std::string path = assetsRoot + "/levels/level" + std::to_string(levelIndex) + ".txt";
    return LoadLevelFromPath(path, levelIndex, out);
}

bool LevelLoader::SaveLevelToPath(const std::string& fullPath, const LevelFileData& data) {
    if (fullPath.empty() || data.rects.size() > 20000) return false;
    std::string tmpPath = fullPath + ".tmp";
    FILE* f = std::fopen(tmpPath.c_str(), "wb");
    if (!f) return false;

    int32_t numRects = (int32_t)data.rects.size();
    bool ok = (std::fwrite(&numRects, sizeof(int32_t), 1, f) == 1);
    if (ok && numRects > 0) {
        ok = (std::fwrite(data.rects.data(), sizeof(RawGameRectData), (size_t)numRects, f) == (size_t)numRects);
    }
    if (ok) {
        ok = (std::fwrite(data.footer, 1, sizeof(data.footer), f) == sizeof(data.footer));
    }
    std::fflush(f);
    std::fclose(f);

    if (!ok || !MoveFileExA(tmpPath.c_str(), fullPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::remove(tmpPath.c_str());
        return false;
    }
    return true;
}

bool LevelLoader::ReadLevelMeta(const std::string& assetsRoot, int levelIndex, LevelMeta& out) {
    if (ClassicHybridBuilder::IsHybridLevel(levelIndex)) {
        return ClassicHybridBuilder::ReadLevelMeta(levelIndex, out);
    }
    out = LevelMeta{};
    std::string path = assetsRoot + "/levels/level" + std::to_string(levelIndex) + ".txt";
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;

    int32_t numRects = 0;
    if (std::fread(&numRects, sizeof(int32_t), 1, f) != 1 || numRects < 0 || numRects > 20000) {
        std::fclose(f);
        return false;
    }

    int mushrooms = 0;
    bool hasDoor = (levelIndex == 20);
    for (int32_t i = 0; i < numRects; ++i) {
        int32_t hdr[2]{};
        if (std::fread(hdr, sizeof(int32_t), 2, f) != 2) {
            std::fclose(f);
            return false;
        }
        if (hdr[1] == 57) mushrooms++;
        else if (hdr[1] == 58) hasDoor = true;
        if (std::fseek(f, (long)(sizeof(RawGameRectData) - 8), SEEK_CUR) != 0) {
            std::fclose(f);
            return false;
        }
    }

    uint8_t footer[176]{};
    std::fread(footer, 1, sizeof(footer), f);
    std::fclose(f);

    float t0 = 0.0f, t1 = 0.0f;
    std::memcpy(&t0, footer + 160, sizeof(float));
    std::memcpy(&t1, footer + 164, sizeof(float));
    float star3 = (t1 > 1.0f && t1 < 600.0f) ? t1 : ((t0 > 1.0f && t0 < 600.0f) ? t0 * 1.3f : 15.0f);
    float goldT = (t0 > 0.5f && t0 < star3) ? t0 : (star3 * 0.72f);

    out.starTime3 = star3;
    out.goldTime = goldT;
    out.totalMushrooms = mushrooms;
    out.hasExitDoor = hasDoor;
    out.valid = true;
    return true;
}
