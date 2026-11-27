#pragma once
#include "game/World.h"
#include "engine/SaveSystem.h"
#include <string>
#include <vector>

enum class AppScreen {
    MainMenu = 0,
    WorldSelect,
    LevelSelect,
    Playing,
    Paused,
    LevelComplete
};

struct WorldPack {
    std::string id;
    std::string title;
    std::string subtitle;
    std::string iconSprite;
    std::string bgCasual;
    std::string bgHardcore;
    std::string bgmTrack;
    bool hasHardcore = false;
    bool isBonus = false;
    std::vector<int> casualLevels;
    std::vector<int> hardcoreLevels;
};

class GameApp {
public:
    bool Init(bool enableAudioOutput = true);
    bool LoadLevel(int lvl);
    void StartLevel(int lvl);
    void SetScreen(AppScreen s);
    void SelectWorld(int packIdx, bool hardcore = false);
    void ForceLevelCompleteForPreview(int earnedStars, float clearTime);
    World& GetWorld() { return m_world; }
    SaveSystem& GetSave() { return m_save; }
    const std::vector<WorldPack>& GetWorldPacks() const { return m_packs; }
    void Update(float dt);
    void Draw();
    void Shutdown();
    bool ShouldQuit() const { return m_quit; }

private:
    void BuildWorldPacks();
    void SyncCurrentWorldFromLevel(int lvl);
    void SyncMusicForCurrentState();
    const std::vector<int>& ActiveLevelList() const;
    std::string FormatCurrentLevelLabel() const;

    void UpdateWorldSelect();
    void UpdateLevelSelect();
    void UpdatePaused();
    void UpdateLevelComplete();

    void DrawWorldSelect();
    void DrawLevelSelect();
    void DrawPausedOverlay();
    void DrawLevelCompleteOverlay();

    World m_world;
    SaveSystem m_save;
    AppScreen m_screen = AppScreen::WorldSelect;
    bool m_debugOverlay = false;
    bool m_quit = false;
    bool m_audioPlaybackAllowed = true;

    std::vector<WorldPack> m_packs;
    int m_selectedPack = 1;
    bool m_hardcoreMode = false;
    int m_selectedSlot = 0;
    int m_pauseCursor = 0;
    int m_endCursor = 0;

    int m_lastEarnedStars = 3;
    float m_lastClearTime = 0.0f;
    int m_lastMushrooms = 0;

    Texture m_mapBgTex{};
    Texture m_levelBgTex{};
    std::string m_loadedLevelBgPath;
};
