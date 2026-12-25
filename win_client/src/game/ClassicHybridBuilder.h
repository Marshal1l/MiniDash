#pragma once
#include "engine/LevelData.h"

namespace ClassicHybridBuilder {
    bool IsHybridLevel(int levelIndex);
    const char* GetLevelTitleEn(int levelIndex);
    const char* GetLevelTitleZh(int levelIndex);
    bool BuildLevel(int levelIndex, LevelFileData& out);
    bool ReadLevelMeta(int levelIndex, LevelLoader::LevelMeta& out);
}
