#pragma once
#include "engine/LevelData.h"
#include "engine/SpriteAtlas.h"
#include "engine/HgeFont.h"
#include "game/GameRect.h"
#include <string>
#include <vector>

struct EditorPaletteItem {
    const char* label;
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
};

struct EditorThemeSpec {
    const char* label;
    int worldThemeLevel;
    int bgId;
    int bgR, bgG, bgB;
};

struct ManagedLevelEntry {
    std::string name;        // filename stem (display name)
    std::string fileName;    // filename with extension
    std::string fullPath;    // path inside managed dir
    std::string themeLabel;  // "W1".."B6"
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
    bool SaveCurrentToLibrary();
    bool LoadManagedLevel(int index, SpriteAtlasManager& atlases);
    bool ImportExternalFile(const std::string& srcPath, SpriteAtlasManager& atlases, std::string* outManagedPath = nullptr);
    bool RenameLibraryEntry(int index, const std::string& newName);
    bool CloneLibraryEntry(int index);
    bool DeleteLibraryEntry(int index);

    // Utilities & test helpers
    bool LoadFromFile(const std::string& path, SpriteAtlasManager& atlases);
    bool SaveToFile(const std::string& path);
    bool LoadOfficialTemplate(int levelId, SpriteAtlasManager& atlases);
    void SelectTheme(int themeIdx, SpriteAtlasManager& atlases);
    std::string PopStatusMessage();

    static int ReadFooterInt(const uint8_t* footer, size_t offset);
    static void WriteFooterInt(uint8_t* footer, size_t offset, int val);
    static float ReadFooterFloat(const uint8_t* footer, size_t offset);
    static void WriteFooterFloat(uint8_t* footer, size_t offset, float val);

private:
    void PushUndo();
    void Undo(SpriteAtlasManager& atlases);
    void Redo(SpriteAtlasManager& atlases);
    void EnsureFooterDefaults();
    void SyncThemeFromData(SpriteAtlasManager& atlases);
    float SnapCoord(float v) const;
    int PickRectAtWorld(float wx, float wy) const;
    void PlaceItemAt(float wx, float wy, SpriteAtlasManager& atlases);
    void DeleteSelected(SpriteAtlasManager& atlases);
    void CloneSelected(SpriteAtlasManager& atlases);
    int NextUid();

    std::string SanitizeFileStem(const std::string& raw) const;
    std::string MakeUniqueManagedPath(const std::string& baseStem, const std::string& ext = ".mdlvl") const;
    bool IsPathInsideManagedDir(const std::string& path) const;
    void UpdateLibraryModal(float dt, SpriteAtlasManager& atlases, bool& outPlaytest);
    void DrawLibraryModal(const HgeFont& font);

    bool m_initialized = false;
    std::string m_assetsRoot;
    std::string m_currentFilePath;
    std::string m_managedDir;
    std::string m_currentManagedFile;
    int m_remixSourceLevel = 0;
    bool m_dirty = false;
    bool m_libraryOpen = false;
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
    int m_templateLevelId = 1;
    int m_gridSize = 20;
    int m_toolMode = 0;   // 0 = PLACE, 1 = SELECT / MOVE
    int m_activeTab = 0;  // 0 = TERRAIN, 1 = HAZARDS, 2 = GIZMOS, 3 = GOALS
    int m_activeItem = 0;
    int m_selectedIdx = -1;

    float m_camX = 5000.0f;
    float m_camY = 4960.0f;
    float m_animTime = 0.0f;

    bool m_draggingRect = false;
    float m_dragOffX = 0.0f;
    float m_dragOffY = 0.0f;
    bool m_panning = false;
    float m_panLastScreenX = 0.0f;
    float m_panLastScreenY = 0.0f;

    std::vector<LevelFileData> m_undoStack;
    std::vector<LevelFileData> m_redoStack;
    int m_nextUid = 1000;
};
