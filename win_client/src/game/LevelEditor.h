#pragma once
#include "engine/LevelData.h"
#include "engine/SpriteAtlas.h"
#include "engine/HgeFont.h"
#include "game/GameRect.h"
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

enum PaletteThemeRole : uint8_t {
    PTR_None = 0,
    PTR_Square,     // uses ts.tidBlock40 + ts.sprSquare (proportional thumbnail)
    PTR_BigSquare,  // uses ts.tidBig60 + ts.sprBigSquare (proportional thumbnail)
    PTR_Wide,       // uses ts.tidWide100 + ts.sprWide (proportional thumbnail)
    PTR_Slab,       // uses ts.tidSlab140 + ts.sprSlab (proportional thumbnail)
    PTR_Brick,      // uses ts.tidBrick + ts.sprBrick
    PTR_SpikeSmall, // uses ts.tidSpike20 + ts.sprSpikeSmall
    PTR_SpikeWide,  // uses ts.tidSpike40 + ts.sprSpikeWide
    PTR_SpikeBig,   // uses ts.tidSpikeBig + ts.sprSpikeWide
    PTR_Saw         // uses ts.tidSaw40/70 + ts.sprSaw
};

struct EditorPaletteItem {
    const char* label;
    const char* labelZh;
    int typeId;
    float w;
    float h;
    bool passable;
    float animSpeed;
    float param1;
    float param2;
    bool isSpawn;
    bool isPortalPair;
    const char* previewSprite;
    uint8_t themeRole = PTR_None;
    int defaultLayer = -1; // -1 = auto (2 for goal/bird, 1 for passable, 0 for solid)
    float defMoveVelX = 0.0f;
    float defMoveDurX = 0.0f;
    float defMoveVelY = 0.0f;
    float defMoveDurY = 0.0f;
    float defMovePause = 0.0f;
};

struct ManagedLevelEntry {
    std::string name;        // filename stem (display name)
    std::string fileName;    // filename with extension
    std::string fullPath;    // path inside managed dir
    std::string themeLabel;  // "W1".."B6","TUT"
    int themeIndex = 0;      // index into kThemes (for localized display)
    int objectCount = 0;
    int mushrooms = 0;
    bool hasExitDoor = false;
    uint64_t writeTime = 0;
};

class LevelEditor {
public:
    void Init(SpriteAtlasManager& atlases, const std::string& assetsRoot);
    void InitStarterLevel(SpriteAtlasManager& atlases);
    void RebuildPreview(SpriteAtlasManager& atlases);

    // Returns true if user requested Playtest (F5 / PLAY button), sets outBackToMenu if < MENU / ESC
    void Update(float dt, SpriteAtlasManager& atlases, bool& outPlaytest, bool& outBackToMenu);
    void Draw(SpriteAtlasManager& atlases, const HgeFont& font);

    const LevelFileData& GetLevelData() const { return m_data; }
    int GetThemeWorldLevel() const;
    int GetThemeIndex() const { return m_themeIndex; }
    int GetLibCursor() const { return m_libCursor; }
    int GetLibScroll() const { return m_libScroll; }
    void OnFocusLost() { CancelActiveGesture(); }
    bool IsInitialized() const { return m_initialized; }

    // Managed Custom Level Library (self-managed folder, zero save-dialog friction)
    void SetManagedDir(const std::string& dir);
    const std::string& GetManagedDir() const { return m_managedDir; }
    void RefreshLibrary();
    const std::vector<ManagedLevelEntry>& GetLibrary() const { return m_library; }
    const std::string& GetCurrentManagedFile() const { return m_currentManagedFile; }
    std::string GetCurrentLevelDisplayName() const;
    bool IsDirty() const { return m_dirty; }
    bool IsLibraryOpen() const { return m_libraryOpen; }
    void SetLibraryOpen(bool open);
    bool IsTemplateOpen() const { return m_templateOpen; }
    void SetTemplateOpen(bool open);
    void SelectTemplatePackForPreview(int packIdx, bool hardcore = false, int slotIdx = 0);
    static int GetTemplatePackCount();
    static int GetTotalTemplateLevelCount();
    bool IsBgPickerOpen() const { return m_bgPickerOpen; }
    void SetBgPickerOpen(bool open);
    void SelectBgPickerForPreview(int tabIdx, int itemIdx = 0);
    void ApplyBackgroundById(int bgId, SpriteAtlasManager& atlases);
    void SetWorldTilesetOnly(int themeIdx, SpriteAtlasManager& atlases);
    bool IsCanvasSkinEnabled() const { return m_canvasSkinEnabled; }
    void SetCanvasSkinEnabled(bool enabled, SpriteAtlasManager& atlases);
    float GetZoom() const { return m_zoom; }
    void SetZoom(float z);
    void ZoomAtScreenPos(float factor, float screenX, float screenY);
    bool ConsumePlaytestSpawnOverride(float& outX, float& outY);
    void SetPlaytestSpawnOverrideForTest(float wx, float wy);
    void SetInspectorTab(int tab) { m_inspTab = (tab == 1) ? 1 : 0; }
    bool LinkParent(int childRawIdx, int parentRawIdx, SpriteAtlasManager& atlases);
    bool UnlinkParent(int childRawIdx, SpriteAtlasManager& atlases);
    int FindRawIndexByUid(int uid) const;
    bool WouldCreateParentCycle(int childUid, int candidateParentUid) const;
    void SelectIndexForTest(int rawIdx);
    void ToggleSelectionPublic(int rawIdx) { ToggleSelection(rawIdx); }
    int CountDirectChildren(int rawIdx) const;
    void SelectFamily(int rawIdx);
    void GetRelatedBindingCountsForTest(int& outAncestors, int& outDescendants) const;
    bool SetSelectedVisualPropsForTest(int layer, bool passable, int r, int g, int b, int a, SpriteAtlasManager& atlases);
    int GetCurrentBgId() const;
    std::string GetFirstPreviewSolidSprite() const;
    static int GetTotalBackgroundCount();
    static int GetCuratedWebBackgroundCount();
    static int GetBackgroundIdAtCatalogIndex(int idx);
    bool SaveCurrentToLibrary();
    bool LoadManagedLevel(int index, SpriteAtlasManager& atlases);
    bool ImportExternalFile(const std::string& srcPath, SpriteAtlasManager& atlases, std::string* outManagedPath = nullptr);
    bool RenameLibraryEntry(int index, const std::string& newName);
    bool CloneLibraryEntry(int index);
    bool DeleteLibraryEntry(int index);

    // Batch selection & operations
    size_t GetSelectedCount() const { return m_selectedIndices.size(); }
    void SelectBoxWorld(float x1, float y1, float x2, float y2, bool additive = false);
    void SelectAll();
    void ClearSelection();
    void DeleteSelected(SpriteAtlasManager& atlases);
    void CloneSelected(SpriteAtlasManager& atlases);
    void FlipSelected(SpriteAtlasManager& atlases);
    void ClearCanvas(SpriteAtlasManager& atlases);
    void UndoPublic(SpriteAtlasManager& atlases) { Undo(atlases); }
    static int GetPaletteTabCount();
    static int GetPaletteItemCount(int tab);
    static int GetPalettePageSize();
    bool ValidateAllPaletteItems(SpriteAtlasManager& atlases) const;
    void SelectPaletteForPreview(int tab, int page = 0, int localItem = 0);
    void PlacePaletteItemPublic(int tab, int item, float wx, float wy, SpriteAtlasManager& atlases);
    const std::vector<GameRect>& GetPreviewRects() const { return m_previewRects; }
    bool ResizeSelected(float dw, float dh, SpriteAtlasManager& atlases);

    // Utilities & test helpers
    bool LoadFromFile(const std::string& path, SpriteAtlasManager& atlases);
    bool SaveToFile(const std::string& path);
    bool LoadOfficialTemplate(int levelId, SpriteAtlasManager& atlases);
    void SelectTheme(int themeIdx, SpriteAtlasManager& atlases);

    static int ReadFooterInt(const uint8_t* footer, size_t offset);
    static void WriteFooterInt(uint8_t* footer, size_t offset, int val);
    static float ReadFooterFloat(const uint8_t* footer, size_t offset);
    static void WriteFooterFloat(uint8_t* footer, size_t offset, float val);

private:
    void PushUndo();
    void Undo(SpriteAtlasManager& atlases);
    void Redo(SpriteAtlasManager& atlases);
    void StartNewStarterWithUndo(SpriteAtlasManager& atlases);
    void ApplyLoadedLevelData(LevelFileData&& loaded, const std::string& managedPath,
                              const std::string& filePath, int remixSourceLevel,
                              int explicitThemeLevel, SpriteAtlasManager& atlases);
    void EnsureFooterDefaults();
    void SyncThemeFromData(SpriteAtlasManager& atlases);
    void WriteThemeTagToFooter();
    void ResolveThemeFromData(SpriteAtlasManager& atlases, int explicitLevelId = -1);
    float SnapCoord(float v) const;
    int PickRectAtWorld(float wx, float wy) const;
    void PlaceItemAt(float wx, float wy, SpriteAtlasManager& atlases);
    bool IsSelected(int rawIdx) const;
    void SelectSingle(int rawIdx);
    void ToggleSelection(int rawIdx);
    void CollectRelatedBindings(std::vector<int>& outAncestors, std::vector<int>& outDescendants) const;
    void SyncSelectedIdx();
    int NextUid();

    std::string SanitizeFileStem(const std::string& raw) const;
    std::string MakeUniqueManagedPath(const std::string& baseStem, const std::string& ext = ".mdlvl") const;
    bool IsPathInsideManagedDir(const std::string& path) const;
    void CancelActiveGesture();
    void EnsureLibCursorVisible();
    int StepValidOfficialLevel(int curId, int dir) const;
    struct TemplateLevelInfo {
        int objectCount = 0;
        int mushrooms = 0;
        bool hasExitDoor = false;
        bool loaded = false;
    };
    const TemplateLevelInfo& GetOrReadTemplateInfo(int levelId);
    void UpdateLibraryModal(float dt, SpriteAtlasManager& atlases, bool& outPlaytest);
    void DrawLibraryModal(const HgeFont& font);
    void UpdateTemplateModal(float dt, SpriteAtlasManager& atlases, bool& outPlaytest);
    void DrawTemplateModal(const HgeFont& font);
    void UpdateBgPickerModal(float dt, SpriteAtlasManager& atlases);
    void DrawBgPickerModal(SpriteAtlasManager& atlases, const HgeFont& font);

    bool m_initialized = false;
    std::string m_assetsRoot;
    std::string m_currentFilePath;
    std::string m_managedDir;
    std::string m_currentManagedFile;
    int m_remixSourceLevel = 0;
    bool m_dirty = false;
    bool m_libraryOpen = false;
    bool m_templateOpen = false;
    bool m_bgPickerOpen = false;
    int m_bgTab = 0;
    int m_bgCursor = 0;
    int m_bgPage = 0;
    double m_lastBgClickTime = -10.0;
    int m_lastBgClickIdx = -1;
    int m_tmplPackIdx = 1;
    bool m_tmplHardcore = false;
    int m_tmplSlotIdx = 0;
    double m_lastTmplClickTime = -10.0;
    int m_lastTmplClickSlot = -1;
    std::unordered_map<int, TemplateLevelInfo> m_tmplMetaCache;
    std::vector<ManagedLevelEntry> m_library;
    int m_libCursor = 0;
    int m_libScroll = 0;
    bool m_renaming = false;
    int m_renameIdx = -1;
    std::string m_renameBuf;
    int m_confirmDeleteIdx = -1;
    float m_confirmDeleteTimer = 0.0f;
    double m_lastLibClickTime = -10.0;
    int m_lastLibClickIdx = -1;

    std::string m_statusMsg;
    float m_statusTimer = 0.0f;

    LevelFileData m_data;
    std::vector<GameRect> m_previewRects;
    std::vector<int> m_previewToRawIdx;
    Texture m_bgTex{};
    Color4 m_bgTint{ 1.0f, 1.0f, 1.0f, 1.0f };
    int m_loadedBgId = -999;

    int m_themeIndex = 0;
    int m_worldThemeLevel = 1;
    int m_templateLevelId = 1;
    bool m_canvasSkinEnabled = true;
    int m_gridSize = 20;
    int m_toolMode = 0;   // 0 = PLACE, 1 = SELECT / MOVE
    int m_activeTab = 0;  // 0 = TERRAIN, 1 = HAZARDS, 2 = GIZMOS, 3 = GOALS, 4 = DECOR
    int m_palettePage = 0;
    int m_activeItem = 0;
    int m_selectedIdx = -1;
    std::vector<int> m_selectedIndices;

    float m_camX = 5000.0f;
    float m_camY = 4960.0f;
    float m_zoom = 0.70f;
    float m_animTime = 0.0f;
    int m_inspTab = 0; // 0 = MOTION, 1 = VISUAL
    bool m_pickingParent = false;
    bool m_hasPlaytestSpawnOverride = false;
    float m_playtestSpawnX = 0.0f;
    float m_playtestSpawnY = 0.0f;

    bool m_draggingRect = false;
    bool m_dragUndoPushed = false;
    float m_dragAnchorWX = 0.0f;
    float m_dragAnchorWY = 0.0f;
    std::vector<std::pair<float, float>> m_dragBasePos;
    bool m_boxSelecting = false;
    bool m_boxSelectAdditive = false;
    float m_boxStartWX = 0.0f;
    float m_boxStartWY = 0.0f;
    float m_boxEndWX = 0.0f;
    float m_boxEndWY = 0.0f;
    bool m_painting = false;
    float m_paintOriginX = 0.0f;
    float m_paintOriginY = 0.0f;
    int m_paintCount = 0;
    bool m_erasing = false;
    bool m_eraseUndoPushed = false;
    int m_eraseCount = 0;
    bool m_confirmClear = false;
    float m_confirmClearTimer = 0.0f;
    bool m_panning = false;
    float m_panLastScreenX = 0.0f;
    float m_panLastScreenY = 0.0f;

    std::deque<LevelFileData> m_undoStack;
    std::deque<LevelFileData> m_redoStack;
    int m_nextUid = 1000;
};
