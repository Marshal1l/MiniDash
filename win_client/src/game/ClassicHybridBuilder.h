#pragma once
#include "engine/LevelData.h"

namespace ClassicHybridBuilder {
    constexpr int kFirstLevelId = 251;
    constexpr int kLastLevelId  = 259;
    constexpr int kLevelCount   = 9;

    bool IsHybridLevel(int levelIndex);
    int GetLevelCount();
    int GetLevelIdBySlot(int slotIndex);
    const char* GetLevelTitleEn(int levelIndex);
    const char* GetLevelTitleZh(int levelIndex);
    bool BuildLevel(int levelIndex, LevelFileData& out);
    bool BuildHybridLevel(int levelIndex, LevelFileData& out);
    bool ReadLevelMeta(int levelIndex, LevelLoader::LevelMeta& out);
}
