#pragma once
#include "game/World.h"
#include "engine/SaveSystem.h"
#include <string>
#include <vector>

enum class AppScreen {
    MainMenu = 0,
    WorldSelect,
    LevelSelect,
    CharacterShop,
    SecretsGallery,
    MissionsList,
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
    static void ResolveSocd(bool rawLeft, bool rawRight, bool prevLeft, bool prevRight,
                            int& lastDir, bool& outLeft, bool& outRight);

private:
    void BuildWorldPacks();
    void SyncCurrentWorldFromLevel(int lvl);
    void SyncMusicForCurrentState();
    void EvaluateMissions();
    const std::vector<int>& ActiveLevelList() const;
    std::string FormatCurrentLevelLabel() const;

    void UpdateMainMenu();
    void UpdateWorldSelect();
    void UpdateLevelSelect();
    void UpdateCharacterShop();
    void UpdateSecretsGallery();
    void UpdateMissionsList();
    void UpdatePaused();
    void UpdateLevelComplete();

    void DrawMainMenu();
    void DrawWorldSelect();
    void DrawLevelSelect();
    void DrawCharacterShop();
    void DrawSecretsGallery();
    void DrawMissionsList();
    void DrawPausedOverlay();
    void DrawLevelCompleteOverlay();
    void DrawMissionToast();

    World m_world;
    SaveSystem m_save;
    AppScreen m_screen = AppScreen::MainMenu;
    AppScreen m_shopReturnScreen = AppScreen::MainMenu;
    bool m_debugOverlay = false;
    bool m_quit = false;
    bool m_audioPlaybackAllowed = true;

    std::vector<WorldPack> m_packs;
    int m_selectedPack = 1;
    bool m_hardcoreMode = false;
    int m_selectedSlot = 0;
    int m_menuCursor = 0;
    int m_shopCursor = 0;
    int m_secretCursor = 0;
    int m_missionCursor = 0;
    int m_missionPage = 0;
    int m_pauseCursor = 0;
    int m_endCursor = 0;

    int m_lastEarnedStars = 3;
    float m_lastClearTime = 0.0f;
    int m_lastMushrooms = 0;
    bool m_lastWasNewBest = false;
    bool m_lastWasWorldComplete = false;
    int m_prevLevelDeaths = 0;
    float m_endAnimTimer = 0.0f;

    float m_missionToastTimer = 0.0f;
    std::string m_missionToastTitle;
    std::string m_missionToastIcon;

    // Input & UX polish state (SOCD, screen fade, cursor auto-hide)
    int m_lastHorizDir = 0;
    bool m_prevRawLeft = false;
    bool m_prevRawRight = false;
    float m_fadeAlpha = 0.0f;
    float m_mouseIdleTimer = 0.0f;
    float m_lastMouseX = -1.0f;
    float m_lastMouseY = -1.0f;

    Texture m_mapBgTex{};
    Texture m_levelBgTex{};
    Texture m_shopBgTex{};
    Texture m_achBgTex{};
    std::string m_loadedLevelBgPath;
};
