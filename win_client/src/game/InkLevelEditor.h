#pragma once
#include "engine/LevelData.h"
#include "engine/HgeFont.h"
#include "game/GameRect.h"
#include "game/InkEngineRenderer.h"
#include <cstdint>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

class World;

struct InkEditorPaletteItem {
    const char* labelEn;
    const char* labelZh;
    int typeId;
    float w;
    float h;
    int passable;
    int layer;
    bool flipX = false;
    bool flipY = false;
    bool rotated90 = false;
    int isFreeSize = 0;
    bool isSpawn = false;
    float param1 = 0.0f;
    float param2 = 0.0f;
    float orbitPhase = 0.0f;
    float orbitRadius = 0.0f;
    float orbitSpeed = 0.0f;
    float defVelX = 0.0f;
    float defDurX = 0.0f;
    float defVelY = 0.0f;
    float defDurY = 0.0f;
    float defPause = 0.25f;
};

struct InkManagedLevelEntry {
    std::string name;
    std::string fileName;
    std::string fullPath;
    int mood = 0;
    int bgIdx = 0;
    int objectCount = 0;
    int pearls = 0;
    int checkpoints = 0;
    bool hasExitGate = false;
    uint64_t writeTime = 0;
};

class InkLevelEditor {
public:
    static constexpr int kInkFooterMagicOff = 520;
    static constexpr int kInkFooterMoodOff = 524;
    static constexpr int kInkFooterBgOff = 528;
    static constexpr int kInkFooterSourceOff = 532;
    static constexpr int kInkFooterMagic = 0x494E4B45; // 'INKE'
    static constexpr int kMoodCount = 14;
    static constexpr int kBgCount = 20;

    void Init(World& world);
    void InitStarterLevel(World& world);
    void RebuildPreview(World& world);

    void Update(float dt, World& world, bool& outPlaytest, bool& outBackToHub);
    void Draw(World& world, const HgeFont& font);
    void OnFocusLost() { CancelActiveGesture(); }

    const LevelFileData& GetLevelData() const { return m_data; }
    int GetMood() const { return m_mood; }
    int GetBgIdx() const { return m_bgIdx; }
    int GetSourceStageId() const { return m_sourceStageId; }
    void SetScene(int mood, int bgIdx, World& world);
    bool IsInitialized() const { return m_initialized; }
    bool IsDirty() const { return m_dirty; }

    bool ConsumePlaytestSpawnOverride(float& outX, float& outY);
    void SetPlaytestSpawnOverrideForTest(float wx, float wy);

    // Managed Custom Level Library (userdata/ink_levels/*.mdink)
    void SetManagedDir(const std::string& dir);
    const std::string& GetManagedDir() const { return m_managedDir; }
    void RefreshLibrary();
    const std::vector<InkManagedLevelEntry>& GetLibrary() const { return m_library; }
    const std::string& GetCurrentManagedFile() const { return m_currentManagedFile; }
    std::string GetCurrentLevelDisplayName() const;
    bool SaveCurrentToLibrary();
    bool LoadManagedLevel(int index, World& world);
    bool LoadFromFile(const std::string& path, World& world);
    bool SaveToFile(const std::string& path);
    bool ImportExternalFile(const std::string& srcPath, World& world, std::string* outManagedPath = nullptr);
    bool ExportExternalFile(const std::string& dstPath);
    bool RenameLibraryEntry(int index, const std::string& newName);
    bool CloneLibraryEntry(int index);
    bool DeleteLibraryEntry(int index);

    // Official 18-Stage Cyber-Ink Templates
    bool LoadOfficialInkStage(int stageId, World& world);

    // Modals & UI inspection
    bool IsLibraryOpen() const { return m_libraryOpen; }
    void SetLibraryOpen(bool open);
    bool IsTemplateOpen() const { return m_templateOpen; }
    void SetTemplateOpen(bool open);
    bool IsScenePickerOpen() const { return m_scenePickerOpen; }
    void SetScenePickerOpen(bool open);
    void SetInspectorTab(int tab) { m_inspTab = (tab < 0) ? 0 : (tab > 2 ? 2 : tab); }
    int GetInspectorTab() const { return m_inspTab; }
    void SetActivePaletteTab(int tab, int page = 0) {
        m_activeTab = (tab < 0) ? 0 : (tab > 4 ? 4 : tab);
        m_palettePage = (page < 0) ? 0 : page;
        m_activeItem = m_palettePage * GetPalettePageSize();
    }
    void SelectTemplateForPreview(int stageSlot);

    // Canvas & Selection API
    float GetZoom() const { return m_zoom; }
    void SetZoom(float z);
    void ZoomAtScreenPos(float factor, float screenX, float screenY);
    size_t GetSelectedCount() const { return m_selectedIndices.size(); }
    void SelectBoxWorld(float x1, float y1, float x2, float y2, bool additive = false);
    void SelectAll();
    void ClearSelection();
    void SelectIndexForTest(int rawIdx);
    void ToggleSelectionPublic(int rawIdx) { ToggleSelection(rawIdx); }
    void DeleteSelected(World& world);
    void CloneSelected(World& world);
    void FlipSelected(World& world);
    void RotateSelected(World& world);
    bool ResizeSelected(float dw, float dh, World& world);
    void ClearCanvas(World& world);
    void UndoPublic(World& world) { Undo(world); }
    void RedoPublic(World& world) { Redo(world); }

    // Parent-child links
    int FindRawIndexByUid(int uid) const;
    bool WouldCreateParentCycle(int childUid, int candidateParentUid) const;
    bool LinkParent(int childRawIdx, int parentRawIdx, World& world);
    bool UnlinkParent(int childRawIdx, World& world);
    int CountDirectChildren(int rawIdx) const;
    void SelectFamily(int rawIdx);
    void GetRelatedBindingCountsForTest(int& outAncestors, int& outDescendants) const;

    // Automated test helpers
    bool SetSelectedParamsForTest(float p1, float p2, float orbitPhase, World& world);
    bool SetSelectedTrackForTest(float velX, float durX, float pauseX, float velY, float durY, float pauseY, World& world);
    bool SetSelectedOrbitForTest(float radius, float speed, float phase, World& world);
    void StepSelectedTrackFieldForTest(int fieldIdx, float dir, World& world) { StepSelectedTrackField(fieldIdx, dir, world); }
    bool SetSelectedVisualForTest(int layer, bool passable, int r, int g, int b, int a, World& world);
    void PlacePaletteItemPublic(int tab, int item, float wx, float wy, World& world);
    static int GetPaletteTabCount();
    static int GetPaletteItemCount(int tab);
    static int GetPalettePageSize();
    const std::vector<GameRect>& GetPreviewRects() const { return m_previewRects; }
    size_t GetMergedEdgeCount() const { return m_previewRenderer.GetMergedEdgeCount(); }

    static int ReadFooterInt(const uint8_t* footer, size_t offset);
    static void WriteFooterInt(uint8_t* footer, size_t offset, int val);
    static float ReadFooterFloat(const uint8_t* footer, size_t offset);
    static void WriteFooterFloat(uint8_t* footer, size_t offset, float val);

private:
    struct Snapshot {
        LevelFileData data;
        int mood = 0;
        int bgIdx = 0;
        int sourceStageId = -1;
    };

    struct StageTemplateInfo {
        int objectCount = 0;
        int pearls = 0;
        int checkpoints = 0;
        bool hasExit = false;
        bool loaded = false;
    };

    void PushUndo();
    void Undo(World& world);
    void Redo(World& world);
    void StartNewStarterWithUndo(World& world);
    void EnsureFooterDefaults();
    void WriteInkMetaToFooter();
    void ReadInkMetaFromFooter();
    float SnapCoord(float v) const;
    int PickRectAtWorld(float wx, float wy) const;
    void PlaceItemAt(float wx, float wy, World& world);
    bool IsSelected(int rawIdx) const;
    void SelectSingle(int rawIdx);
    void ToggleSelection(int rawIdx);
    void CollectRelatedBindings(std::vector<int>& outAncestors, std::vector<int>& outDescendants) const;
    void SyncSelectedIdx();
    int NextUid() const;
    void CancelActiveGesture();
    void SetStatus(const std::string& msg);
    std::string SanitizeFileStem(const std::string& raw) const;
    std::string MakeUniqueManagedPath(const std::string& baseStem) const;
    bool IsPathInsideManagedDir(const std::string& path) const;
    void EnsureLibCursorVisible();
    const StageTemplateInfo& GetOrReadStageTemplateInfo(int stageId);
    void ApplyAlignSelected(bool alignX, World& world);
    void StepSelectedParam(int which, float dir, World& world);
    void StepSelectedTrackField(int fieldIdx, float dir, World& world);
    void AlignLinearMoveDirs(RawGameRectData& r);

    void UpdateTopToolbar(float mx, float my, bool clicked, World& world, bool& outPlaytest, bool& outBackToHub);
    void UpdatePaletteBar(float mx, float my, bool clicked);
    void UpdateInspector(float mx, float my, bool clicked, World& world);
    void UpdateLibraryModal(float dt, World& world, bool& outPlaytest);
    void UpdateTemplateModal(float dt, World& world, bool& outPlaytest);
    void UpdateSceneModal(float dt, World& world);

    void DrawWorldOverlays(float viewCamX, float viewCamY, float worldViewW, float worldViewH,
                           float mx, float my, bool overCanvas, const HgeFont& font);
    void DrawTopToolbar(const HgeFont& font, float baseW, float mx, float my);
    void DrawPaletteBar(const World& world, const HgeFont& font, float baseW, float mx, float my);
    void DrawInspector(const HgeFont& font, float baseW, float mx, float my);
    void DrawLibraryModal(const HgeFont& font, float baseW, float baseH, float mx, float my);
    void DrawTemplateModal(World& world, const HgeFont& font, float baseW, float baseH, float mx, float my);
    void DrawSceneModal(World& world, const HgeFont& font, float baseW, float baseH, float mx, float my);
    void DrawPaletteItemIcon(const World& world, const InkEditorPaletteItem& it, float x, float y, float w, float h) const;

    bool m_initialized = false;
    std::string m_managedDir;
    std::string m_currentManagedFile;
    std::string m_currentFilePath;
    bool m_dirty = false;

    LevelFileData m_data;
    std::vector<GameRect> m_previewRects;
    std::vector<int> m_previewToRawIdx;
    InkEngineRenderer m_previewRenderer;

    int m_mood = 0;
    int m_bgIdx = 0;
    int m_sourceStageId = -1;
    bool m_syncMoodWithBg = true;

    int m_gridSize = 20;
    int m_toolMode = 0; // 0 = PLACE, 1 = SELECT
    int m_activeTab = 0; // 0=TERRAIN, 1=PARKOUR, 2=HAZARDS, 3=GIZMOS, 4=FOES
    int m_palettePage = 0;
    int m_activeItem = 1;
    int m_inspTab = 0; // 0=PARAMS, 1=TRACK, 2=VISUAL

    int m_selectedIdx = -1;
    std::vector<int> m_selectedIndices;
    bool m_pickingParent = false;

    float m_camX = 5000.0f;
    float m_camY = 4960.0f;
    float m_zoom = 0.62f;
    float m_animTime = 0.0f;

    bool m_hasPlaytestSpawnOverride = false;
    float m_playtestSpawnX = 0.0f;
    float m_playtestSpawnY = 0.0f;

    // Gestures
    bool m_panning = false;
    float m_panStartMx = 0.0f, m_panStartMy = 0.0f;
    float m_panStartCamX = 0.0f, m_panStartCamY = 0.0f;

    bool m_draggingObj = false;
    bool m_dragUndoPushed = false;
    float m_dragLastWx = 0.0f, m_dragLastWy = 0.0f;
    std::vector<float> m_dragOrigX1, m_dragOrigY1, m_dragOrigX2, m_dragOrigY2;
    std::vector<int> m_dragIndices;

    bool m_boxSelecting = false;
    bool m_boxAdditive = false;
    float m_boxStartWx = 0.0f, m_boxStartWy = 0.0f;
    float m_boxCurWx = 0.0f, m_boxCurWy = 0.0f;

    bool m_painting = false;
    bool m_paintUndoPushed = false;
    float m_lastPaintWx = -99999.0f, m_lastPaintWy = -99999.0f;

    float m_confirmClearTimer = 0.0f;
    std::string m_statusMsg;
    float m_statusTimer = 0.0f;

    // Modals
    bool m_libraryOpen = false;
    bool m_templateOpen = false;
    bool m_scenePickerOpen = false;

    std::vector<InkManagedLevelEntry> m_library;
    int m_libCursor = 0;
    int m_libScroll = 0;
    bool m_renaming = false;
    int m_renameIdx = -1;
    std::string m_renameBuf;
    int m_confirmDeleteIdx = -1;
    float m_confirmDeleteTimer = 0.0f;
    double m_lastLibClickTime = -10.0;
    int m_lastLibClickIdx = -1;

    int m_tmplCursor = 0; // 0 = Blank Starter, 1..18 = Official Stages 0..17
    int m_tmplPage = 0;
    double m_lastTmplClickTime = -10.0;
    int m_lastTmplClickIdx = -1;
    std::unordered_map<int, StageTemplateInfo> m_tmplCache;

    std::deque<Snapshot> m_undoStack;
    std::deque<Snapshot> m_redoStack;
};
