#pragma once
#include "game/World.h"
#include "game/LevelEditor.h"
#include "game/InkLevelEditor.h"
#include "game/InkEdition.h"
#include "game/InkRenderLabPanel.h"
#include "game/ControlsModal.h"
#include "engine/SaveSystem.h"
#include "engine/InputConfig.h"
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

enum class AppScreen {
    Launcher = 0,
    MainMenu,
    InkHub,
    WorldSelect,
    LevelSelect,
    CharacterShop,
    SecretsGallery,
    MissionsList,
    Jukebox,
    LevelEditor,
    InkLevelEditor,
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
    void StartInkEngineStage(int stageIdx = 0);
    void StartInkBossRush();
    void StartInkEditorPlaytest();
    InkEditionSession& GetInkSession() { return m_inkSession; }
    bool IsInkStageMode() const { return m_inkSession.IsActive(); }
    int GetInkStageIndex() const { return m_inkSession.GetStageIndex(); }
    void SetInkHubFilterForTest(int filter) { m_inkSession.SetHubFilter(filter); }
    AppScreen GetScreen() const { return m_screen; }
    void SetScreen(AppScreen s);
    void SelectWorld(int packIdx, bool hardcore = false);
    void StartWorldRush();
    void AbortWorldRush();
    bool IsRushActive() const { return m_rushActive; }
    bool IsEditorPlaytest() const { return m_editorPlaytest; }
    bool IsInkEditorPlaytest() const { return m_inkEditorPlaytest; }
    bool QuickSwitchHero();
    static int GetSecretIndexForLevel(int lvl);
    void ForceLevelCompleteForPreview(int earnedStars, float clearTime);
    void SetFontModalOpen(bool open) { m_fontModalOpen = open; }
    bool IsFontModalOpen() const { return m_fontModalOpen; }
    void ToggleLanguage();
    void SetUiSkin(int skinIdx);
    void SetLauncherUiSkin(int skinIdx);
    void SetInkUiSkin(int skinIdx);
    int GetActiveUiSkin() const;
    void SyncActiveUiSkin();
    void SetMiniJukeboxOpen(bool open);
    bool IsMiniJukeboxOpen() const { return m_miniJukeboxOpen; }
    void SetInGameBgmTrack(int trackIdx);
    int GetInGameBgmTrack() const { return m_inGameBgmTrackIdx; }
    void SetTuningModalOpen(bool open, int tab = -1);
    bool IsTuningModalOpen() const { return m_tuningModalOpen; }
    void SetControlsModalOpen(bool open);
    bool IsControlsModalOpen() const { return m_controlsModal.IsOpen(); }
    bool IsInkTuningContext() const;
    int GetActiveTuningTabCount() const;
    World& GetWorld() { return m_world; }
    InkRenderLabPanel& GetInkRenderLab() { return m_inkRenderLab; }
    InputConfig& GetInputConfig() { return m_inputConfig; }
    ControlsModal& GetControlsModal() { return m_controlsModal; }
    LevelEditor& GetEditor() { return m_editor; }
    InkLevelEditor& GetInkEditor() { return m_inkEditor; }
    SaveSystem& GetSave() { return m_save; }
    int GetMaxEarnableStars() const { return m_maxEarnableStars; }
    void RunLegacyGoldUpgradeCheck();
    const std::vector<WorldPack>& GetWorldPacks() const { return m_packs; }
    void Update(float dt);
    void Draw();
    void Shutdown();
    bool ShouldQuit() const { return m_quit; }
    static void ResolveSocd(bool rawLeft, bool rawRight, bool prevLeft, bool prevRight,
                            int& lastDir, bool& outLeft, bool& outRight);

private:
    void BuildWorldPacks();
    void BuildLevelMetaAndUpgradeLegacyGold();
    void RefreshGhostCache();
    void SyncCurrentWorldFromLevel(int lvl);
    void SyncMusicForCurrentState();
    void EvaluateMissions();
    const std::vector<int>& ActiveLevelList() const;
    std::string ActiveRushKey() const;
    std::string FormatCurrentLevelLabel() const;
    bool PollMenuMouse(float& outMx, float& outMy, bool& outClicked);
    void CycleCuratedLevel(int dir);
    void ShowActionToast(const std::string& msg, const Color4& col = {0.42f, 0.96f, 1.0f, 1.0f});
    void DrawActionToast();

    void UpdateLauncher();
    void UpdateMainMenu();
    void UpdateInkHub();
    void UpdateWorldSelect();
    void UpdateLevelSelect();
    void UpdateCharacterShop();
    void UpdateSecretsGallery();
    void UpdateMissionsList();
    void UpdateJukebox(float dt);
    void UpdatePaused();
    void UpdateLevelComplete();

    void DrawLauncher();
    void DrawMainMenu();
    void DrawInkHub();
    void DrawSharedGlobalUtilityPills(float ox);
    bool HandleSharedGlobalUtilityPills(float mx, float my, bool clicked);
    void DrawWorldSelect();
    void DrawLevelSelect();
    void DrawCharacterShop();
    void DrawSecretsGallery();
    void DrawMissionsList();
    void DrawJukebox();
    void DrawPausedOverlay();
    void DrawFontModal();
    void OpenFontModal();
    void UpdateFontModal();
    void OpenTuningModal();
    void UpdateTuningModal();
    void DrawTuningModal();
    void SyncTuningProfile(bool forInk);
    void UpdateInkTuningModal();
    void DrawInkTuningModal();
    void SyncShaderVfxFromSave();
    void UpdateMiniJukebox(float dt);
    void DrawMiniJukeboxOverlay();
    void ApplyCameraZoom(float newZoom, bool saveImmediately, bool instantWorld = false);
    void FlushPendingZoomSave();
    void DrawTelemetryHud();
    void DrawLevelCompleteOverlay();
    void DrawMissionToast();

    World m_world;
    SaveSystem m_save;
    AppScreen m_screen = AppScreen::Launcher;
    AppScreen m_shopReturnScreen = AppScreen::MainMenu;
    bool m_debugOverlay = false;
    bool m_quit = false;
    bool m_audioPlaybackAllowed = true;

    std::vector<WorldPack> m_packs;
    int m_selectedPack = 1;
    bool m_hardcoreMode = false;
    int m_selectedSlot = 0;
    int m_launcherCursor = 0;
    int m_menuCursor = 0;
    int m_shopCursor = 0;
    int m_secretCursor = 0;
    int m_missionCursor = 0;
    int m_missionPage = 0;
    int m_jukeboxPanel = 0;
    int m_jukeboxBgmIdx = 0;
    int m_jukeboxSfxCat = 0;
    int m_jukeboxSfxIdx = 0;
    int m_jukeboxSfxScroll = 0;
    std::string m_jukeboxLastSfx;
    float m_jukeboxPeakHold[16]{};
    bool m_miniJukeboxOpen = false;
    int m_inGameBgmTrackIdx = -1; // -1 = AUTO (follow level original BGM), 0..9 = custom track
    float m_miniJukeboxPeakHold[16]{};
    AppScreen m_jukeboxReturnScreen = AppScreen::Launcher;
    int m_pauseCursor = 0;
    int m_endCursor = 0;

    int m_lastEarnedStars = 3;
    float m_lastClearTime = 0.0f;
    int m_lastMushrooms = 0;
    bool m_lastWasNewBest = false;
    bool m_lastWasWorldComplete = false;
    bool m_lastWasPracticeRun = false;
    bool m_lastWasModdedRun = false;
    float m_lastPrevBestTime = 0.0f;
    int m_prevLevelDeaths = 0;
    float m_endAnimTimer = 0.0f;
    bool m_sealImpactPlayed = false;
    float m_uiAnimTimer = 0.0f;

    // Definitive Edition: World Rush Speedrun Gauntlet & Action Toast
    bool m_rushActive = false;
    bool m_rushFinished = false;
    bool m_rushWasNewBest = false;
    int m_rushLevelIdx = 0;
    float m_rushTotalTime = 0.0f;
    int m_rushTotalDeaths = 0;
    float m_actionToastTimer = 0.0f;
    std::string m_actionToastText;
    Color4 m_actionToastColor{ 0.42f, 0.96f, 1.0f, 1.0f };
    std::unordered_set<int> m_cachedGhostLevels;
    std::unordered_map<int, LevelLoader::LevelMeta> m_levelMetaCache;
    int m_maxEarnableStars = 528;
    LevelEditor m_editor;
    bool m_editorPlaytest = false;
    InkLevelEditor m_inkEditor;
    bool m_inkEditorPlaytest = false;
    InkEditionSession m_inkSession;
    bool m_fontModalOpen = false;
    int m_fontCursor = 0;
    bool m_tuningModalOpen = false;
    int m_tuningTab = 0;
    int m_tuningCursor = 0;
    WorldTuning m_classicTuning;
    WorldTuning m_inkTuning;
    bool m_tuningInInkProfile = false;
    int m_inkTuningTab = 0;
    int m_inkTuningCursor = 0;
    float m_inkBloom = 0.55f;
    InkRenderLabPanel m_inkRenderLab;
    InputConfig m_inputConfig;
    ControlsModal m_controlsModal;
    float m_peekHoldTimer = 0.0f;

    float m_missionToastTimer = 0.0f;
    std::string m_missionToastTitle;
    std::string m_missionToastIcon;

    // Input & UX polish state (SOCD, screen fade, cursor auto-hide)
    int m_lastHorizDir = 0;
    bool m_prevRawLeft = false;
    bool m_prevRawRight = false;
    float m_fadeAlpha = 0.0f;
    float m_zoomSaveTimer = 0.0f;
    float m_mouseIdleTimer = 0.0f;
    float m_lastMouseX = -1.0f;
    float m_lastMouseY = -1.0f;
    float m_menuMouseX = -1.0f;
    float m_menuMouseY = -1.0f;

    Texture m_mapBgTex{};
    Texture m_levelBgTex{};
    Texture m_shopBgTex{};
    Texture m_achBgTex{};
    Texture m_menuPodTex{};
    Texture m_menuBirdTex{};
    std::string m_loadedLevelBgPath;
};
