#pragma once
#include "engine/LevelData.h"

struct InkStageMeta {
    int id = 0;         // 0..3
    int mood = 0;       // 0=Dawn Celadon, 1=Dusk Vermilion, 2=Storm Night, 3=Blood-Moon Temple
    const char* nameEn = "";
    const char* nameZh = "";
    const char* tagEn = "";
    const char* tagZh = "";
    float goldTime = 12.0f;
    float star3Time = 18.0f;
    float star2Time = 28.0f;
};

class InkStageBuilder {
public:
    static int GetStageCount();
    static const InkStageMeta& GetStageMeta(int idx);
    static bool BuildStage(int idx, LevelFileData& out);
};
