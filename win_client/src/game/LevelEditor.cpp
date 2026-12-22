#include "game/LevelEditor.h"
#include "engine/TypeMap.h"
#include "platform/win_platform.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
    constexpr float kEditorZoom = 0.7f;
    constexpr float kRadToDeg = 57.2957795f;
    constexpr float kDegToRad = 0.0174532925f;
    constexpr size_t kMaxUndo = 64;

    constexpr EditorThemeSpec kThemes[9] = {
        { "W1", 1,   10, 255, 255, 240 },
        { "W2", 51,   0, 255, 255, 255 },
        { "W3", 101, 29, 255, 255, 255 },
        { "B1", 151,  6, 255, 255, 255 },
        { "B2", 161,  7, 255, 255, 255 },
        { "B3", 171, 17, 255, 255, 255 },
        { "B4", 181, 18, 255, 255, 255 },
        { "B5", 191, 24, 255, 255, 255 },
        { "B6", 201, 13, 255, 255, 255 }
    };

    constexpr const char* kTabNames[4] = { "TERRAIN", "HAZARDS", "GIZMOS", "GOALS" };

    constexpr EditorPaletteItem kTab0Items[] = {
        { "BLK40",  7,   40, 40, false, 0.0f,   0.0f, 0.0f, false, false, "2x_40x40a" },
        { "W100",   1,  100, 40, false, 0.0f,   0.0f, 0.0f, false, false, "2x_100x40a" },
        { "SLAB",   2,  140, 20, false, 0.0f,   0.0f, 0.0f, false, false, "2x_140x20a" },
        { "BIG60",  8,   60, 60, false, 0.0f,   0.0f, 0.0f, false, false, "2x_60x60a" },
        { "BRICK", 15,   40, 20, false, 0.0f,   0.0f, 0.0f, false, false, "2x_brick_40x20" },
        { "FALL",  20,   40, 40, false, 0.0f,   0.0f, 0.0f, false, false, "2x_fallenblock_40x40a" },
        { "BELT", 116,  140, 20, false, 10.0f, 100.0f, 0.0f, false, false, "2x_w2_elevator_140x20a_01" },
        { "ICE",  679,   40, 40, false, 0.0f,   0.0f, 0.0f, false, false, "2x_w3_block_ice_40x40a" },
        { "WATER", 22,   40, 40, true,  10.0f,  80.0f, 0.0f, false, false, "2x_water_40x40_0001" },
        { "SAND", 118,   40, 40, true,  8.0f,   80.0f, 0.0f, false, false, "2x_sand_40x40_01" }
    };

    constexpr EditorPaletteItem kTab1Items[] = {
        { "SPK40", 115, 40, 20, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_spikes_40x20a" },
        { "SPK20", 174, 20, 20, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_spikes_20x20a" },
        { "SPKBG",  23, 40, 40, true,  0.0f,   0.0f, 0.0f, false, false, "2x_spikes_40x40a" },
        { "SAW40",  26, 40, 40, true,  0.0f,   0.0f, 0.0f, false, false, "2x_circular_40x40_01" },
        { "SAW70",  27, 70, 70, true,  0.0f,   0.0f, 0.0f, false, false, "2x_circular_70x70_01" },
        { "TRAP",  196, 50, 30, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_kapkan_50x30_close_00" },
        { "FIRE",  173, 20, 30, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_monstr_30x20_01" },
        { "CHASE", 195, 36, 36, true,  0.0f, 130.0f, 0.0f, false, false, "2x_w2_monstr_40x50_sleep_01" },
        { "GUN",   183, 60, 60, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_gun_60x60a" },
        { "RCKT",  206, 70, 70, true,  0.0f,   0.0f, 0.0f, false, false, "2x_rocket_gun" },
        { "LASER", 651, 60, 60, true,  0.0f, 220.0f, 0.0f, false, false, "2x_w3_laser_gun" },
        { "ROLL",  197, 60, 60, true,  0.0f,   0.0f, 0.0f, false, false, "2x_w2_val_60x60_01" }
    };

    constexpr EditorPaletteItem kTab2Items[] = {
        { "BLN",   177, 30, 50, true,   0.0f,  0.0f,  0.0f, false, false, "2x_w2_baloon_30x50_stay_01" },
        { "BUBL",  205, 40, 40, true,   0.0f, 80.0f,  0.0f, false, false, "2x_bubble_stay_01" },
        { "UFO",   179, 70, 60, true,   0.0f,  0.0f,  0.0f, false, false, "2x_w2_ufo_70x60_open" },
        { "CANN",  739, 70, 70, true,  22.0f,  0.0f, 60.0f, false, false, "2x_w3_goodturret" },
        { "PRTL",  654, 40, 40, true,   0.0f,  1.0f,  0.0f, false, true,  "2x_w3_teleport_01" },
        { "MINI",  652, 40, 40, true,   0.0f,  0.0f,  0.0f, false, false, "2x_w3_portal_red_01" },
        { "GROW",  653, 40, 40, true,   0.0f,  0.0f,  0.0f, false, false, "2x_w3_portal_green_01" },
        { "TOGL",  420, 30, 30, false,  0.5f,  0.0f,  0.0f, false, false, "2x_bonus4_block_30x30a" },
        { "SWTCH", 485, 30, 20, false,  0.0f,  0.0f,  0.0f, false, false, "2x_bonus7_button" }
    };

    constexpr EditorPaletteItem kTab3Items[] = {
        { "SPAWN",   0, 20, 28, true,  0.0f,  0.0f, 0.0f, true,  false, "hero_breath_01" },
        { "DOOR",   58, 40, 50, true,  0.0f,  0.0f, 0.0f, false, false, "door_01" },
        { "MUSH",   57, 30, 30, true,  0.0f,  0.0f, 0.0f, false, false, "2x_mushroom" },
        { "SECR",   99, 30, 30, true,  0.0f, 90.0f, 0.0f, false, false, "secret_item_minecraft" },
        { "BIRD",  204, 24, 24, true,  0.0f,  0.0f, 0.0f, false, false, "bird_1_stay_01" },
        { "FLIES", 220, 40, 40, true,  0.0f, 80.0f, 0.0f, false, false, "2x_mushroom_fx" }
    };

    const EditorPaletteItem* GetTabItems(int tab, int& outCount) {
        switch (tab) {
        case 0: outCount = (int)(sizeof(kTab0Items) / sizeof(kTab0Items[0])); return kTab0Items;
        case 1: outCount = (int)(sizeof(kTab1Items) / sizeof(kTab1Items[0])); return kTab1Items;
        case 2: outCount = (int)(sizeof(kTab2Items) / sizeof(kTab2Items[0])); return kTab2Items;
        default: outCount = (int)(sizeof(kTab3Items) / sizeof(kTab3Items[0])); return kTab3Items;
        }
    }

    bool HitRect(float px, float py, float x, float y, float w, float h) {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }

    RawGameRectData MakeRawRect(int uid, int tid, float x, float y, float w, float h,
                                bool passable, int layer = 0, float animSpeed = 0.0f,
                                float param1 = 0.0f, float param2 = 0.0f) {
        RawGameRectData r{};
        r.magic = 2096;
        r.typeId = tid;
        r.uid = uid;
        r.layer = layer;
        r.x1 = x;
        r.y1 = y;
        r.x2 = x + w;
        r.y2 = y + h;
        r.isPassable = passable ? 1 : 0;
        r.animSpeed = animSpeed;
        r.scale = 1.0f;
        r.moveDirX = 1;
        r.moveDirY = 1;
        r.colorR = 255;
        r.colorG = 255;
        r.colorB = 255;
        r.colorA = 255;
        r.param1 = param1;
        r.param2 = param2;
        return r;
    }

    void DrawLineSeg(float x1, float y1, float x2, float y2, float thickness, const Color4& col) {
        float dx = x2 - x1;
        float dy = y2 - y1;
        float len = std::hypot(dx, dy);
        if (len < 1.0f) return;
        float ang = std::atan2(dy, dx) * kRadToDeg;
        WinPlatform::DrawRotatedQuad((x1 + x2) * 0.5f, (y1 + y2) * 0.5f, len, thickness, ang, col);
    }

    void DrawRectOutline(float x, float y, float w, float h, float t, const Color4& col) {
        WinPlatform::DrawQuad(x, y, w, t, col);
        WinPlatform::DrawQuad(x, y + h - t, w, t, col);
        WinPlatform::DrawQuad(x, y, t, h, col);
        WinPlatform::DrawQuad(x + w - t, y, t, h, col);
    }

    std::string ToLowerAscii(std::string s) {
        for (char& ch : s) ch = (char)std::tolower((unsigned char)ch);
        return s;
    }

    std::string ToUpperAscii(std::string s) {
        for (char& ch : s) ch = (char)std::toupper((unsigned char)ch);
        return s;
    }

    std::string ExtractFileName(const std::string& path) {
        size_t pos = path.find_last_of("\\/");
        return (pos == std::string::npos) ? path : path.substr(pos + 1);
    }

    std::string ExtractFileStem(const std::string& path) {
        std::string name = ExtractFileName(path);
        size_t dot = name.find_last_of('.');
        return (dot == std::string::npos) ? name : name.substr(0, dot);
    }

    std::string CanonicalPathLower(const std::string& path) {
        char full[MAX_PATH * 2]{};
        DWORD len = GetFullPathNameA(path.c_str(), MAX_PATH * 2, full, nullptr);
        if (len == 0 || len >= MAX_PATH * 2) return ToLowerAscii(path);
        return ToLowerAscii(std::string(full));
    }

    bool FileExistsPath(const std::string& path) {
        DWORD attr = GetFileAttributesA(path.c_str());
        return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
    }

    const char* ThemeLabelForBgId(int bgId) {
        for (int i = 0; i < 9; ++i) {
            if (kThemes[i].bgId == bgId) return kThemes[i].label;
        }
        return "W1";
    }

    bool HasLevelExtension(const std::string& fileName) {
        std::string low = ToLowerAscii(fileName);
        if (low.size() >= 6 && low.compare(low.size() - 6, 6, ".mdlvl") == 0) return true;
        if (low.size() >= 4 && low.compare(low.size() - 4, 4, ".txt") == 0) return true;
        return false;
    }
}

int LevelEditor::ReadFooterInt(const uint8_t* footer, size_t offset) {
    int32_t v = 0;
    std::memcpy(&v, footer + offset, sizeof(int32_t));
    return (int)v;
}

void LevelEditor::WriteFooterInt(uint8_t* footer, size_t offset, int val) {
    int32_t v = (int32_t)val;
    std::memcpy(footer + offset, &v, sizeof(int32_t));
}

float LevelEditor::ReadFooterFloat(const uint8_t* footer, size_t offset) {
    float v = 0.0f;
    std::memcpy(&v, footer + offset, sizeof(float));
    return v;
}

void LevelEditor::WriteFooterFloat(uint8_t* footer, size_t offset, float val) {
    std::memcpy(footer + offset, &val, sizeof(float));
}

void LevelEditor::Init(SpriteAtlasManager& atlases, const std::string& assetsRoot) {
    m_assetsRoot = assetsRoot;
    if (m_managedDir.empty()) {
        m_managedDir = WinPlatform::GetCustomLevelsDir();
    }
    RefreshLibrary();
    if (!m_initialized) {
        m_initialized = true;
        InitStarterLevel(atlases);
    } else {
        RebuildPreview(atlases);
    }
}

void LevelEditor::SetManagedDir(const std::string& dir) {
    m_managedDir = dir.empty() ? WinPlatform::GetCustomLevelsDir() : dir;
    while (m_managedDir.size() > 1 && (m_managedDir.back() == '/' || m_managedDir.back() == '\\')) {
        m_managedDir.pop_back();
    }
    m_currentManagedFile.clear();
    m_libCursor = 0;
    m_libScroll = 0;
    m_renaming = false;
    m_confirmDeleteIdx = -1;
    RefreshLibrary();
}

std::string LevelEditor::SanitizeFileStem(const std::string& raw) const {
    std::string out;
    for (char ch : raw) {
        unsigned char u = (unsigned char)ch;
        if (std::isalnum(u) || ch == '_' || ch == '-') {
            out.push_back(ch);
        } else if (ch == ' ') {
            if (!out.empty() && out.back() != '_') out.push_back('_');
        }
        if (out.size() >= 28) break;
    }
    while (!out.empty() && (out.front() == '_' || out.front() == '-')) out.erase(out.begin());
    while (!out.empty() && (out.back() == '_' || out.back() == '-')) out.pop_back();
    if (out.empty()) out = "custom";
    return out;
}

std::string LevelEditor::MakeUniqueManagedPath(const std::string& baseStem, const std::string& ext) const {
    std::string stem = SanitizeFileStem(baseStem);
    std::string cand = m_managedDir + "/" + stem + ext;
    if (!FileExistsPath(cand)) return cand;
    for (int i = 2; i <= 999; ++i) {
        std::string numbered = m_managedDir + "/" + stem + "_" + std::to_string(i) + ext;
        if (!FileExistsPath(numbered)) return numbered;
    }
    return m_managedDir + "/" + stem + "_" + std::to_string((unsigned)GetTickCount()) + ext;
}

bool LevelEditor::IsPathInsideManagedDir(const std::string& path) const {
    std::string dirCanon = CanonicalPathLower(m_managedDir);
    if (!dirCanon.empty() && dirCanon.back() != '\\' && dirCanon.back() != '/') {
        dirCanon.push_back('\\');
    }
    std::string fileCanon = CanonicalPathLower(path);
    return !dirCanon.empty() && fileCanon.size() > dirCanon.size() &&
           fileCanon.compare(0, dirCanon.size(), dirCanon) == 0;
}

std::string LevelEditor::GetCurrentLevelDisplayName() const {
    if (!m_currentManagedFile.empty()) {
        return ToUpperAscii(ExtractFileStem(m_currentManagedFile));
    }
    if (m_remixSourceLevel > 0) {
        return "REMIX_" + std::to_string(m_remixSourceLevel);
    }
    return "UNSAVED";
}

void LevelEditor::SetLibraryOpen(bool open) {
    m_libraryOpen = open;
    m_renaming = false;
    m_renameIdx = -1;
    m_renameBuf.clear();
    m_confirmDeleteIdx = -1;
    m_confirmDeleteTimer = 0.0f;
    m_draggingRect = false;
    m_panning = false;
    WinPlatform::PopTypedText();
    if (open) {
        RefreshLibrary();
        if (!m_currentManagedFile.empty()) {
            std::string curCanon = CanonicalPathLower(m_currentManagedFile);
            for (int i = 0; i < (int)m_library.size(); ++i) {
                if (CanonicalPathLower(m_library[(size_t)i].fullPath) == curCanon) {
                    m_libCursor = i;
                    break;
                }
            }
        }
        if (m_libCursor < m_libScroll) m_libScroll = m_libCursor;
        if (m_libCursor >= m_libScroll + 6) m_libScroll = m_libCursor - 5;
        if (m_libScroll < 0) m_libScroll = 0;
    }
}

void LevelEditor::RefreshLibrary() {
    m_library.clear();
    std::string pattern = m_managedDir + "\\*";
    WIN32_FIND_DATAA fd{};
    HANDLE hFind = FindFirstFileA(pattern.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        m_libCursor = 0;
        m_libScroll = 0;
        return;
    }
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::string fname = fd.cFileName;
        if (!HasLevelExtension(fname)) continue;

        ManagedLevelEntry entry;
        entry.fileName = fname;
        entry.name = ExtractFileStem(fname);
        entry.fullPath = m_managedDir + "/" + fname;
        entry.themeLabel = "W1";
        entry.writeTime = ((uint64_t)fd.ftLastWriteTime.dwHighDateTime << 32) |
                          (uint64_t)fd.ftLastWriteTime.dwLowDateTime;

        std::FILE* f = std::fopen(entry.fullPath.c_str(), "rb");
        if (f) {
            int32_t rectCount = 0;
            if (std::fread(&rectCount, sizeof(int32_t), 1, f) == 1 &&
                rectCount >= 0 && rectCount < 100000) {
                entry.objectCount = (int)rectCount;
                RawGameRectData raw{};
                for (int i = 0; i < rectCount; ++i) {
                    if (std::fread(&raw, sizeof(RawGameRectData), 1, f) != 1) break;
                    if (raw.typeId == 57) entry.mushrooms++;
                    else if (raw.typeId == 58) entry.hasExitDoor = true;
                }
                uint8_t foot[40]{};
                if (std::fread(foot, 1, sizeof(foot), f) == sizeof(foot)) {
                    int32_t bgId = 10;
                    std::memcpy(&bgId, foot + 36, sizeof(int32_t));
                    entry.themeLabel = ThemeLabelForBgId((int)bgId);
                }
            }
            std::fclose(f);
        }
        m_library.push_back(std::move(entry));
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);

    std::sort(m_library.begin(), m_library.end(), [](const ManagedLevelEntry& a, const ManagedLevelEntry& b) {
        if (a.writeTime != b.writeTime) return a.writeTime > b.writeTime;
        return ToLowerAscii(a.name) < ToLowerAscii(b.name);
    });
    if (m_library.empty()) {
        m_libCursor = 0;
        m_libScroll = 0;
    } else {
        m_libCursor = std::max(0, std::min(m_libCursor, (int)m_library.size() - 1));
        int maxScroll = std::max(0, (int)m_library.size() - 6);
        m_libScroll = std::max(0, std::min(m_libScroll, maxScroll));
    }
}

bool LevelEditor::SaveCurrentToLibrary() {
    if (m_managedDir.empty()) m_managedDir = WinPlatform::GetCustomLevelsDir();
    WinPlatform::EnsureDirectoryTree(m_managedDir);
    std::string targetPath = m_currentManagedFile;
    if (targetPath.empty()) {
        if (m_remixSourceLevel > 0) {
            targetPath = MakeUniqueManagedPath("remix_lvl" + std::to_string(m_remixSourceLevel), ".mdlvl");
        } else {
            for (int i = 1; i <= 999; ++i) {
                char stem[32];
                std::snprintf(stem, sizeof(stem), "custom_%02d", i);
                std::string cand = m_managedDir + "/" + stem + ".mdlvl";
                if (!FileExistsPath(cand)) {
                    targetPath = cand;
                    break;
                }
            }
            if (targetPath.empty()) {
                targetPath = MakeUniqueManagedPath("custom", ".mdlvl");
            }
        }
    }
    if (!LevelLoader::SaveLevelToPath(targetPath, m_data)) {
        m_statusMsg = "SAVE FAILED";
        m_statusTimer = 2.4f;
        return false;
    }
    m_currentManagedFile = targetPath;
    m_currentFilePath = targetPath;
    m_dirty = false;
    RefreshLibrary();
    std::string targetCanon = CanonicalPathLower(targetPath);
    for (int i = 0; i < (int)m_library.size(); ++i) {
        if (CanonicalPathLower(m_library[(size_t)i].fullPath) == targetCanon) {
            m_libCursor = i;
            break;
        }
    }
    m_statusMsg = "SAVED: " + ToUpperAscii(ExtractFileStem(targetPath));
    m_statusTimer = 2.4f;
    return true;
}

bool LevelEditor::LoadManagedLevel(int index, SpriteAtlasManager& atlases) {
    if (index < 0 || index >= (int)m_library.size()) return false;
    const std::string path = m_library[(size_t)index].fullPath;
    LevelFileData loaded;
    if (!LevelLoader::LoadLevelFromPath(path, GetThemeWorldLevel(), loaded)) {
        m_statusMsg = "LOAD FAILED";
        m_statusTimer = 2.4f;
        return false;
    }
    PushUndo();
    m_data = std::move(loaded);
    EnsureFooterDefaults();
    m_currentManagedFile = path;
    m_currentFilePath = path;
    m_remixSourceLevel = 0;
    m_dirty = false;
    m_selectedIdx = -1;
    m_nextUid = 1000;
    for (const auto& r : m_data.rects) {
        if (r.uid >= m_nextUid) m_nextUid = r.uid + 1;
    }
    int bgId = ReadFooterInt(m_data.footer, 36);
    for (int i = 0; i < 9; ++i) {
        if (kThemes[i].bgId == bgId) { m_themeIndex = i; break; }
    }
    SyncThemeFromData(atlases);
    RebuildPreview(atlases);
    m_camX = (float)ReadFooterInt(m_data.footer, 56);
    m_camY = (float)ReadFooterInt(m_data.footer, 60);
    m_libCursor = index;
    m_statusMsg = "LOADED: " + ToUpperAscii(ExtractFileStem(path));
    m_statusTimer = 2.2f;
    return true;
}

bool LevelEditor::ImportExternalFile(const std::string& srcPath, SpriteAtlasManager& atlases, std::string* outManagedPath) {
    LevelFileData loaded;
    if (!LevelLoader::LoadLevelFromPath(srcPath, GetThemeWorldLevel(), loaded)) {
        m_statusMsg = "IMPORT FAILED - INVALID LEVEL";
        m_statusTimer = 2.6f;
        return false;
    }
    bool alreadyManaged = IsPathInsideManagedDir(srcPath);
    std::string targetPath = srcPath;
    if (!alreadyManaged) {
        if (m_managedDir.empty()) m_managedDir = WinPlatform::GetCustomLevelsDir();
        WinPlatform::EnsureDirectoryTree(m_managedDir);
        std::string stem = SanitizeFileStem(ExtractFileStem(srcPath));
        targetPath = MakeUniqueManagedPath(stem, ".mdlvl");
        if (!LevelLoader::SaveLevelToPath(targetPath, loaded)) {
            m_statusMsg = "IMPORT COPY FAILED";
            m_statusTimer = 2.6f;
            return false;
        }
    }
    PushUndo();
    m_data = std::move(loaded);
    EnsureFooterDefaults();
    m_currentManagedFile = targetPath;
    m_currentFilePath = targetPath;
    m_remixSourceLevel = 0;
    m_dirty = false;
    m_selectedIdx = -1;
    m_nextUid = 1000;
    for (const auto& r : m_data.rects) {
        if (r.uid >= m_nextUid) m_nextUid = r.uid + 1;
    }
    int bgId = ReadFooterInt(m_data.footer, 36);
    for (int i = 0; i < 9; ++i) {
        if (kThemes[i].bgId == bgId) { m_themeIndex = i; break; }
    }
    SyncThemeFromData(atlases);
    RebuildPreview(atlases);
    m_camX = (float)ReadFooterInt(m_data.footer, 56);
    m_camY = (float)ReadFooterInt(m_data.footer, 60);
    RefreshLibrary();
    std::string targetCanon = CanonicalPathLower(targetPath);
    for (int i = 0; i < (int)m_library.size(); ++i) {
        if (CanonicalPathLower(m_library[(size_t)i].fullPath) == targetCanon) {
            m_libCursor = i;
            break;
        }
    }
    if (m_libCursor < m_libScroll) m_libScroll = m_libCursor;
    if (m_libCursor >= m_libScroll + 6) m_libScroll = std::max(0, m_libCursor - 5);
    if (outManagedPath) *outManagedPath = targetPath;
    m_statusMsg = (alreadyManaged ? "OPENED: " : "IMPORTED TO LIBRARY: ") + ToUpperAscii(ExtractFileStem(targetPath));
    m_statusTimer = 2.6f;
    return true;
}

bool LevelEditor::RenameLibraryEntry(int index, const std::string& newName) {
    if (index < 0 || index >= (int)m_library.size()) return false;
    std::string stem = SanitizeFileStem(newName);
    if (stem.empty()) return false;
    const std::string oldPath = m_library[(size_t)index].fullPath;
    const std::string newPath = m_managedDir + "/" + stem + ".mdlvl";
    std::string oldCanon = CanonicalPathLower(oldPath);
    std::string newCanon = CanonicalPathLower(newPath);
    if (ExtractFileName(oldPath) == ExtractFileName(newPath)) {
        m_statusMsg = "NAME UNCHANGED";
        m_statusTimer = 1.4f;
        return true;
    }
    if (oldCanon != newCanon && FileExistsPath(newPath)) {
        m_statusMsg = "NAME ALREADY EXISTS";
        m_statusTimer = 2.4f;
        return false;
    }
    if (!MoveFileExA(oldPath.c_str(), newPath.c_str(), 0)) {
        m_statusMsg = "RENAME FAILED";
        m_statusTimer = 2.4f;
        return false;
    }
    if (!m_currentManagedFile.empty() && CanonicalPathLower(m_currentManagedFile) == oldCanon) {
        m_currentManagedFile = newPath;
        m_currentFilePath = newPath;
    }
    RefreshLibrary();
    for (int i = 0; i < (int)m_library.size(); ++i) {
        if (CanonicalPathLower(m_library[(size_t)i].fullPath) == newCanon) {
            m_libCursor = i;
            break;
        }
    }
    m_statusMsg = "RENAMED: " + ToUpperAscii(stem);
    m_statusTimer = 2.2f;
    return true;
}

bool LevelEditor::CloneLibraryEntry(int index) {
    if (index < 0 || index >= (int)m_library.size()) return false;
    const auto entry = m_library[(size_t)index];
    LevelFileData loaded;
    if (!LevelLoader::LoadLevelFromPath(entry.fullPath, GetThemeWorldLevel(), loaded)) {
        m_statusMsg = "CLONE FAILED";
        m_statusTimer = 2.2f;
        return false;
    }
    if (m_managedDir.empty()) m_managedDir = WinPlatform::GetCustomLevelsDir();
    WinPlatform::EnsureDirectoryTree(m_managedDir);
    std::string copyPath = MakeUniqueManagedPath(entry.name + "_copy", ".mdlvl");
    if (!LevelLoader::SaveLevelToPath(copyPath, loaded)) {
        m_statusMsg = "CLONE FAILED";
        m_statusTimer = 2.2f;
        return false;
    }
    RefreshLibrary();
    std::string copyCanon = CanonicalPathLower(copyPath);
    for (int i = 0; i < (int)m_library.size(); ++i) {
        if (CanonicalPathLower(m_library[(size_t)i].fullPath) == copyCanon) {
            m_libCursor = i;
            break;
        }
    }
    m_statusMsg = "CLONED: " + ToUpperAscii(ExtractFileStem(copyPath));
    m_statusTimer = 2.2f;
    return true;
}

bool LevelEditor::DeleteLibraryEntry(int index) {
    if (index < 0 || index >= (int)m_library.size()) return false;
    const auto entry = m_library[(size_t)index];
    std::string delCanon = CanonicalPathLower(entry.fullPath);
    if (!DeleteFileA(entry.fullPath.c_str())) {
        m_statusMsg = "DELETE FAILED";
        m_statusTimer = 2.2f;
        return false;
    }
    if (!m_currentManagedFile.empty() && CanonicalPathLower(m_currentManagedFile) == delCanon) {
        m_currentManagedFile.clear();
        m_currentFilePath.clear();
        m_dirty = true;
    }
    m_confirmDeleteIdx = -1;
    m_confirmDeleteTimer = 0.0f;
    RefreshLibrary();
    m_statusMsg = "DELETED: " + ToUpperAscii(entry.name);
    m_statusTimer = 2.2f;
    return true;
}

int LevelEditor::GetThemeWorldLevel() const {
    return kThemes[std::max(0, std::min(8, m_themeIndex))].worldThemeLevel;
}

std::string LevelEditor::PopStatusMessage() {
    std::string out = std::move(m_statusMsg);
    m_statusMsg.clear();
    return out;
}

int LevelEditor::NextUid() {
    return m_nextUid++;
}

void LevelEditor::EnsureFooterDefaults() {
    int spX = ReadFooterInt(m_data.footer, 56);
    int spY = ReadFooterInt(m_data.footer, 60);
    if (spX == 0) WriteFooterInt(m_data.footer, 56, 4960);
    if (spY == 0) WriteFooterInt(m_data.footer, 60, 5000);
    if (ReadFooterFloat(m_data.footer, 164) < 1.0f) {
        WriteFooterFloat(m_data.footer, 160, 6.0f);
        WriteFooterFloat(m_data.footer, 164, 10.0f);
        WriteFooterFloat(m_data.footer, 168, 15.0f);
        WriteFooterFloat(m_data.footer, 172, 25.0f);
    }
}

void LevelEditor::SyncThemeFromData(SpriteAtlasManager& atlases) {
    int bgId = ReadFooterInt(m_data.footer, 36);
    int bgR = ReadFooterInt(m_data.footer, 40);
    int bgG = ReadFooterInt(m_data.footer, 44);
    int bgB = ReadFooterInt(m_data.footer, 48);
    if (bgId != m_loadedBgId) {
        m_loadedBgId = bgId;
        if (const Texture* t = atlases.LoadStandalone(GetBackgroundFilename(bgId))) {
            m_bgTex = *t;
        } else {
            m_bgTex = Texture{};
        }
    }
    if (bgR != 0) {
        auto cl = [](int v) { return (float)std::max(0, std::min(255, v)) / 255.0f; };
        m_bgTint = { cl(bgR), cl(bgG), cl(bgB), 1.0f };
    } else {
        m_bgTint = { 1.0f, 1.0f, 1.0f, 1.0f };
    }
}

void LevelEditor::SelectTheme(int themeIdx, SpriteAtlasManager& atlases) {
    m_themeIndex = (themeIdx % 9 + 9) % 9;
    const auto& th = kThemes[m_themeIndex];
    WriteFooterInt(m_data.footer, 36, th.bgId);
    WriteFooterInt(m_data.footer, 40, th.bgR);
    WriteFooterInt(m_data.footer, 44, th.bgG);
    WriteFooterInt(m_data.footer, 48, th.bgB);
    WriteFooterInt(m_data.footer, 52, 255);
    m_data.levelIndex = th.worldThemeLevel;
    SyncThemeFromData(atlases);
    RebuildPreview(atlases);
}

void LevelEditor::InitStarterLevel(SpriteAtlasManager& atlases) {
    m_data = LevelFileData{};
    m_data.valid = true;
    m_data.footerSize = sizeof(m_data.footer);
    m_undoStack.clear();
    m_redoStack.clear();
    m_selectedIdx = -1;
    m_currentFilePath.clear();
    m_currentManagedFile.clear();
    m_remixSourceLevel = 0;
    m_dirty = false;
    m_nextUid = 1000;

    SelectTheme(0, atlases);
    WriteFooterInt(m_data.footer, 56, 4960);
    WriteFooterInt(m_data.footer, 60, 4980);
    WriteFooterFloat(m_data.footer, 160, 6.0f);
    WriteFooterFloat(m_data.footer, 164, 10.0f);
    WriteFooterFloat(m_data.footer, 168, 15.0f);
    WriteFooterFloat(m_data.footer, 172, 25.0f);

    // Immediately playable starter showcase: floor, spike, balloon, moving platform, mushroom, exit door
    for (int x = 4920; x < 5160; x += 40) {
        m_data.rects.push_back(MakeRawRect(NextUid(), 7, (float)x, 5020.0f, 40.0f, 40.0f, false, 0));
    }
    m_data.rects.push_back(MakeRawRect(NextUid(), 115, 5040.0f, 5000.0f, 40.0f, 20.0f, true, 1));
    m_data.rects.push_back(MakeRawRect(NextUid(), 177, 5120.0f, 4950.0f, 30.0f, 50.0f, true, 1));

    RawGameRectData mover = MakeRawRect(NextUid(), 2, 5180.0f, 4960.0f, 140.0f, 20.0f, false, 0);
    mover.moveVelX = 70.0f;
    mover.moveDurationX = 1.4f;
    mover.movePauseX = 0.25f;
    mover.moveDirX = 1;
    m_data.rects.push_back(mover);

    m_data.rects.push_back(MakeRawRect(NextUid(), 1, 5380.0f, 4960.0f, 100.0f, 40.0f, false, 0));
    m_data.rects.push_back(MakeRawRect(NextUid(), 57, 5240.0f, 4910.0f, 30.0f, 30.0f, true, 2));
    m_data.rects.push_back(MakeRawRect(NextUid(), 58, 5420.0f, 4910.0f, 40.0f, 50.0f, true, 2));

    m_camX = 5200.0f;
    m_camY = 4970.0f;
    RebuildPreview(atlases);
    m_statusMsg = "NEW LEVEL READY - PRESS [F5] TO PLAYTEST";
    m_statusTimer = 2.4f;
}

void LevelEditor::RebuildPreview(SpriteAtlasManager& atlases) {
    m_previewRects.clear();
    m_previewToRawIdx.clear();
    int worldId = (int)GetWorldIdForLevel(GetThemeWorldLevel());
    m_previewRects.reserve(m_data.rects.size());
    m_previewToRawIdx.reserve(m_data.rects.size());
    for (size_t i = 0; i < m_data.rects.size(); ++i) {
        GameRect gr;
        gr.InitFromRaw(m_data.rects[i], worldId, atlases);
        m_previewRects.push_back(gr);
        m_previewToRawIdx.push_back((int)i);
    }
    // Stable sort preview indices by layer so draw order matches gameplay
    std::vector<size_t> order(m_previewRects.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        return m_previewRects[a].layer < m_previewRects[b].layer;
    });
    std::vector<GameRect> sortedR;
    std::vector<int> sortedMap;
    sortedR.reserve(order.size());
    sortedMap.reserve(order.size());
    for (size_t idx : order) {
        sortedR.push_back(std::move(m_previewRects[idx]));
        sortedMap.push_back(m_previewToRawIdx[idx]);
    }
    m_previewRects = std::move(sortedR);
    m_previewToRawIdx = std::move(sortedMap);
}

void LevelEditor::PushUndo() {
    if (m_undoStack.size() >= kMaxUndo) {
        m_undoStack.erase(m_undoStack.begin());
    }
    m_undoStack.push_back(m_data);
    m_redoStack.clear();
    m_dirty = true;
}

void LevelEditor::Undo(SpriteAtlasManager& atlases) {
    if (m_undoStack.empty()) return;
    m_redoStack.push_back(m_data);
    m_data = std::move(m_undoStack.back());
    m_undoStack.pop_back();
    if (m_selectedIdx >= (int)m_data.rects.size()) m_selectedIdx = -1;
    SyncThemeFromData(atlases);
    RebuildPreview(atlases);
    m_statusMsg = "UNDO";
    m_statusTimer = 1.2f;
}

void LevelEditor::Redo(SpriteAtlasManager& atlases) {
    if (m_redoStack.empty()) return;
    m_undoStack.push_back(m_data);
    m_data = std::move(m_redoStack.back());
    m_redoStack.pop_back();
    if (m_selectedIdx >= (int)m_data.rects.size()) m_selectedIdx = -1;
    SyncThemeFromData(atlases);
    RebuildPreview(atlases);
    m_statusMsg = "REDO";
    m_statusTimer = 1.2f;
}

float LevelEditor::SnapCoord(float v) const {
    if (m_gridSize <= 1) return std::round(v);
    return std::round(v / (float)m_gridSize) * (float)m_gridSize;
}

int LevelEditor::PickRectAtWorld(float wx, float wy) const {
    // Search front-to-back in draw layer order
    for (int i = (int)m_previewRects.size() - 1; i >= 0; --i) {
        const auto& r = m_previewRects[(size_t)i];
        if (wx >= r.x1 - 3.0f && wx <= r.x2 + 3.0f && wy >= r.y1 - 3.0f && wy <= r.y2 + 3.0f) {
            return m_previewToRawIdx[(size_t)i];
        }
    }
    return -1;
}

void LevelEditor::PlaceItemAt(float wx, float wy, SpriteAtlasManager& atlases) {
    int count = 0;
    const EditorPaletteItem* items = GetTabItems(m_activeTab, count);
    if (m_activeItem < 0 || m_activeItem >= count) return;
    const EditorPaletteItem& it = items[m_activeItem];

    PushUndo();
    if (it.isSpawn) {
        int sx = (int)SnapCoord(wx);
        int sy = (int)SnapCoord(wy);
        WriteFooterInt(m_data.footer, 56, sx);
        WriteFooterInt(m_data.footer, 60, sy);
        m_statusMsg = "SPAWN MOVED";
        m_statusTimer = 1.4f;
        return;
    }

    float px = SnapCoord(wx - it.w * 0.5f);
    float py = SnapCoord(wy - it.h * 0.5f);
    if (it.isPortalPair) {
        RawGameRectData p1 = MakeRawRect(NextUid(), it.typeId, px, py, it.w, it.h, true, 1, it.animSpeed, 1.0f, it.param2);
        RawGameRectData p2 = MakeRawRect(NextUid(), it.typeId, px + 120.0f, py, it.w, it.h, true, 1, it.animSpeed, -1.0f, it.param2);
        m_data.rects.push_back(p1);
        m_data.rects.push_back(p2);
        m_selectedIdx = (int)m_data.rects.size() - 1;
        m_statusMsg = "PLACED PAIRED PORTALS";
        m_statusTimer = 1.8f;
    } else {
        int layer = (it.typeId == 57 || it.typeId == 58 || it.typeId == 99 || it.typeId == 204) ? 2 : (it.passable ? 1 : 0);
        RawGameRectData r = MakeRawRect(NextUid(), it.typeId, px, py, it.w, it.h, it.passable, layer, it.animSpeed, it.param1, it.param2);
        m_data.rects.push_back(r);
        m_selectedIdx = (int)m_data.rects.size() - 1;
    }
    RebuildPreview(atlases);
}

void LevelEditor::DeleteSelected(SpriteAtlasManager& atlases) {
    if (m_selectedIdx < 0 || m_selectedIdx >= (int)m_data.rects.size()) return;
    PushUndo();
    m_data.rects.erase(m_data.rects.begin() + m_selectedIdx);
    m_selectedIdx = -1;
    RebuildPreview(atlases);
    m_statusMsg = "DELETED OBJECT";
    m_statusTimer = 1.2f;
}

void LevelEditor::CloneSelected(SpriteAtlasManager& atlases) {
    if (m_selectedIdx < 0 || m_selectedIdx >= (int)m_data.rects.size()) return;
    PushUndo();
    RawGameRectData copy = m_data.rects[(size_t)m_selectedIdx];
    copy.uid = NextUid();
    float dx = (float)std::max(20, m_gridSize);
    copy.x1 += dx; copy.x2 += dx;
    m_data.rects.push_back(copy);
    m_selectedIdx = (int)m_data.rects.size() - 1;
    RebuildPreview(atlases);
    m_statusMsg = "CLONED OBJECT";
    m_statusTimer = 1.2f;
}

bool LevelEditor::LoadFromFile(const std::string& path, SpriteAtlasManager& atlases) {
    LevelFileData loaded;
    if (!LevelLoader::LoadLevelFromPath(path, GetThemeWorldLevel(), loaded)) {
        m_statusMsg = "LOAD FAILED";
        m_statusTimer = 2.4f;
        return false;
    }
    PushUndo();
    m_data = std::move(loaded);
    EnsureFooterDefaults();
    m_currentFilePath = path;
    m_selectedIdx = -1;
    m_nextUid = 1000;
    for (const auto& r : m_data.rects) {
        if (r.uid >= m_nextUid) m_nextUid = r.uid + 1;
    }
    int bgId = ReadFooterInt(m_data.footer, 36);
    for (int i = 0; i < 9; ++i) {
        if (kThemes[i].bgId == bgId) { m_themeIndex = i; break; }
    }
    SyncThemeFromData(atlases);
    RebuildPreview(atlases);
    m_camX = (float)ReadFooterInt(m_data.footer, 56);
    m_camY = (float)ReadFooterInt(m_data.footer, 60);
    m_statusMsg = "IMPORTED LEVEL SUCCESSFULLY";
    m_statusTimer = 2.2f;
    return true;
}

bool LevelEditor::SaveToFile(const std::string& path) {
    if (!LevelLoader::SaveLevelToPath(path, m_data)) {
        m_statusMsg = "EXPORT FAILED";
        m_statusTimer = 2.4f;
        return false;
    }
    m_currentFilePath = path;
    m_statusMsg = "EXPORTED: " + path.substr(path.find_last_of("\\/") + 1);
    m_statusTimer = 2.6f;
    return true;
}

bool LevelEditor::LoadOfficialTemplate(int levelId, SpriteAtlasManager& atlases) {
    std::string p = m_assetsRoot + "/levels/level" + std::to_string(levelId) + ".txt";
    if (!LoadFromFile(p, atlases)) return false;
    m_data.levelIndex = levelId;
    m_currentFilePath.clear(); // Don't accidentally overwrite official campaign files
    m_currentManagedFile.clear();
    m_remixSourceLevel = levelId;
    m_dirty = false;
    for (int i = 0; i < 9; ++i) {
        if (levelId >= 151 + (i - 3) * 10 && i >= 3 && levelId < 160 + (i - 3) * 10) {
            m_themeIndex = i;
            break;
        }
    }
    if (levelId >= 1 && levelId <= 47) m_themeIndex = 0;
    else if (levelId >= 51 && levelId <= 89) m_themeIndex = 1;
    else if (levelId >= 101 && levelId <= 138) m_themeIndex = 2;
    RebuildPreview(atlases);
    m_statusMsg = "REMIX TEMPLATE: LVL " + std::to_string(levelId);
    m_statusTimer = 2.2f;
    return true;
}

void LevelEditor::UpdateLibraryModal(float dt, SpriteAtlasManager& atlases, bool& outPlaytest) {
    if (m_confirmDeleteTimer > 0.0f) {
        m_confirmDeleteTimer -= dt;
        if (m_confirmDeleteTimer <= 0.0f) {
            m_confirmDeleteTimer = 0.0f;
            m_confirmDeleteIdx = -1;
        }
    }

    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float mw = 436.0f;
    const float mh = 268.0f;
    const float px = (baseW - mw) * 0.5f;
    const float py = (baseH - mh) * 0.5f;

    std::string typed = WinPlatform::PopTypedText();

    if (m_renaming) {
        for (char ch : typed) {
            if (ch == '\b') {
                if (!m_renameBuf.empty()) m_renameBuf.pop_back();
            } else if (m_renameBuf.size() < 24 &&
                       (std::isalnum((unsigned char)ch) || ch == '_' || ch == '-' || ch == ' ')) {
                m_renameBuf.push_back(ch);
            }
        }
        if (WinPlatform::WasKeyPressed(VK_ESCAPE)) {
            m_renaming = false;
            m_renameIdx = -1;
            m_renameBuf.clear();
            return;
        }
        if (WinPlatform::WasKeyPressed(VK_RETURN)) {
            int idx = m_renameIdx;
            std::string name = m_renameBuf;
            m_renaming = false;
            m_renameIdx = -1;
            m_renameBuf.clear();
            RenameLibraryEntry(idx, name);
            return;
        }
        return;
    }

    if (WinPlatform::WasKeyPressed(VK_ESCAPE) || WinPlatform::WasKeyPressed('L') || WinPlatform::WasKeyPressed(VK_TAB)) {
        SetLibraryOpen(false);
        return;
    }

    const int visibleRows = 6;
    const int n = (int)m_library.size();
    float wheel = WinPlatform::GetMouseWheelDelta();
    if (std::fabs(wheel) > 0.1f && n > 0) {
        int dir = (wheel < 0.0f) ? 1 : -1;
        m_libCursor = std::max(0, std::min(n - 1, m_libCursor + dir));
        if (m_libCursor < m_libScroll) m_libScroll = m_libCursor;
        if (m_libCursor >= m_libScroll + visibleRows) m_libScroll = m_libCursor - visibleRows + 1;
        m_confirmDeleteIdx = -1;
    }
    if (WinPlatform::WasKeyPressed(VK_UP) && n > 0) {
        m_libCursor = std::max(0, m_libCursor - 1);
        if (m_libCursor < m_libScroll) m_libScroll = m_libCursor;
        m_confirmDeleteIdx = -1;
    }
    if (WinPlatform::WasKeyPressed(VK_DOWN) && n > 0) {
        m_libCursor = std::min(n - 1, m_libCursor + 1);
        if (m_libCursor >= m_libScroll + visibleRows) m_libScroll = m_libCursor - visibleRows + 1;
        m_confirmDeleteIdx = -1;
    }
    if (WinPlatform::WasKeyPressed(VK_RETURN) && n > 0) {
        if (LoadManagedLevel(m_libCursor, atlases)) SetLibraryOpen(false);
        return;
    }
    if (WinPlatform::WasKeyPressed(VK_F2) && n > 0) {
        m_renaming = true;
        m_renameIdx = m_libCursor;
        m_renameBuf = m_library[(size_t)m_libCursor].name;
        m_confirmDeleteIdx = -1;
        WinPlatform::PopTypedText();
        return;
    }

    if (!WinPlatform::WasMousePressed(0)) return;
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);

    // Click outside modal closes it
    if (!HitRect(mx, my, px, py, mw, mh)) {
        SetLibraryOpen(false);
        return;
    }

    // Header buttons: + NEW, IMPORT, X
    if (HitRect(mx, my, px + mw - 134.0f, py + 6.0f, 46.0f, 20.0f)) {
        InitStarterLevel(atlases);
        SetLibraryOpen(false);
        return;
    }
    if (HitRect(mx, my, px + mw - 84.0f, py + 6.0f, 54.0f, 20.0f)) {
        std::string inPath;
        if (WinPlatform::OpenFileDialog("Import Level to Library",
                                        "Mini Dash Level (*.mdlvl;*.txt)\0*.mdlvl;*.txt\0All Files (*.*)\0*.*\0",
                                        inPath)) {
            ImportExternalFile(inPath, atlases);
        }
        return;
    }
    if (HitRect(mx, my, px + mw - 26.0f, py + 6.0f, 20.0f, 20.0f)) {
        SetLibraryOpen(false);
        return;
    }

    // List rows
    for (int r = 0; r < visibleRows; ++r) {
        int idx = m_libScroll + r;
        if (idx >= n) break;
        float ry = py + 34.0f + r * 28.0f;
        if (HitRect(mx, my, px + 8.0f, ry, mw - 24.0f, 25.0f)) {
            double now = WinPlatform::GetTimeSeconds();
            if (idx == m_lastLibClickIdx && (now - m_lastLibClickTime) < 0.35) {
                if (LoadManagedLevel(idx, atlases)) SetLibraryOpen(false);
                m_lastLibClickIdx = -1;
                return;
            }
            m_libCursor = idx;
            m_lastLibClickIdx = idx;
            m_lastLibClickTime = now;
            if (m_confirmDeleteIdx != idx) m_confirmDeleteIdx = -1;
            return;
        }
    }

    // Bottom 6 action buttons (total 420px across 436px panel)
    const float by = py + 210.0f;
    float bx = px + 8.0f;
    auto actBtn = [&](float w) -> bool {
        bool hit = HitRect(mx, my, bx, by, w, 24.0f);
        bx += w + 4.0f;
        return hit;
    };
    if (actBtn(64.0f) && n > 0) {
        if (LoadManagedLevel(m_libCursor, atlases)) SetLibraryOpen(false);
    } else if (actBtn(64.0f) && n > 0) {
        if (LoadManagedLevel(m_libCursor, atlases)) {
            SetLibraryOpen(false);
            outPlaytest = true;
        }
    } else if (actBtn(68.0f) && n > 0) {
        m_renaming = true;
        m_renameIdx = m_libCursor;
        m_renameBuf = m_library[(size_t)m_libCursor].name;
        m_confirmDeleteIdx = -1;
        WinPlatform::PopTypedText();
    } else if (actBtn(62.0f) && n > 0) {
        CloneLibraryEntry(m_libCursor);
    } else if (actBtn(68.0f) && n > 0) {
        const auto entry = m_library[(size_t)m_libCursor];
        std::string outPath;
        if (WinPlatform::SaveFileDialog("Export Mini Dash Level",
                                        "Mini Dash Level (*.mdlvl)\0*.mdlvl\0Level Binary (*.txt)\0*.txt\0",
                                        "mdlvl", (entry.name + ".mdlvl").c_str(), outPath)) {
            LevelFileData tmp;
            if (LevelLoader::LoadLevelFromPath(entry.fullPath, GetThemeWorldLevel(), tmp) &&
                LevelLoader::SaveLevelToPath(outPath, tmp)) {
                m_statusMsg = "EXPORTED: " + ToUpperAscii(ExtractFileName(outPath));
                m_statusTimer = 2.4f;
            } else {
                m_statusMsg = "EXPORT FAILED";
                m_statusTimer = 2.4f;
            }
        }
    } else if (actBtn(74.0f) && n > 0) {
        if (m_confirmDeleteIdx == m_libCursor) {
            DeleteLibraryEntry(m_libCursor);
        } else {
            m_confirmDeleteIdx = m_libCursor;
            m_confirmDeleteTimer = 3.0f;
            m_statusMsg = "CLICK DELETE AGAIN TO REMOVE";
            m_statusTimer = 2.2f;
        }
    }
}

void LevelEditor::DrawLibraryModal(const HgeFont& font) {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float mw = 436.0f;
    const float mh = 268.0f;
    const float px = (baseW - mw) * 0.5f;
    const float py = (baseH - mh) * 0.5f;

    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.0f, 0.0f, 0.0f, 0.62f});
    WinPlatform::DrawQuad(px - 2.0f, py - 2.0f, mw + 4.0f, mh + 4.0f, {0.35f, 0.78f, 1.0f, 0.90f});
    WinPlatform::DrawQuad(px, py, mw, mh, {0.07f, 0.11f, 0.19f, 0.97f});
    WinPlatform::DrawQuad(px, py, mw, 31.0f, {0.10f, 0.16f, 0.28f, 0.98f});

    char hdr[64];
    std::snprintf(hdr, sizeof(hdr), "CUSTOM LEVELS (%d)", (int)m_library.size());
    font.Render(px + 10.0f, py + 8.0f, hdr, 0.25f, {1.0f, 0.92f, 0.35f, 1.0f});
    std::string dirTag = m_managedDir;
    for (char& ch : dirTag) {
        if (ch == '\\') ch = '/';
    }
    size_t lastSlash = dirTag.find_last_of('/');
    if (lastSlash != std::string::npos) {
        size_t prevSlash = (lastSlash > 0) ? dirTag.find_last_of('/', lastSlash - 1) : std::string::npos;
        dirTag = (prevSlash != std::string::npos) ? dirTag.substr(prevSlash + 1) : dirTag.substr(lastSlash + 1);
    }
    dirTag += "/";
    if (dirTag.size() > 22) dirTag = dirTag.substr(dirTag.size() - 22);
    font.Render(px + 178.0f, py + 11.0f, dirTag.c_str(), 0.165f, {0.62f, 0.78f, 0.92f, 1.0f});

    WinPlatform::DrawQuad(px + mw - 134.0f, py + 6.0f, 46.0f, 20.0f, {0.18f, 0.50f, 0.30f, 0.96f});
    font.Render(px + mw - 129.0f, py + 10.0f, "+ NEW", 0.18f, {1, 1, 1, 1});
    WinPlatform::DrawQuad(px + mw - 84.0f, py + 6.0f, 54.0f, 20.0f, {0.18f, 0.42f, 0.62f, 0.96f});
    font.Render(px + mw - 78.0f, py + 10.0f, "IMPORT", 0.18f, {1, 1, 1, 1});
    WinPlatform::DrawQuad(px + mw - 26.0f, py + 6.0f, 20.0f, 20.0f, {0.50f, 0.18f, 0.22f, 0.96f});
    font.Render(px + mw - 20.0f, py + 10.0f, "X", 0.185f, {1, 1, 1, 1});

    const int visibleRows = 6;
    const int n = (int)m_library.size();
    const std::string curCanon = m_currentManagedFile.empty() ? std::string() : CanonicalPathLower(m_currentManagedFile);

    if (n == 0) {
        font.Render(px + 68.0f, py + 96.0f, "NO SAVED CUSTOM LEVELS YET", 0.24f, {0.78f, 0.86f, 0.96f, 1.0f});
        font.Render(px + 52.0f, py + 124.0f, "CLICK [SAVE] OR [IMPORT] TO BUILD YOUR LIBRARY", 0.18f, {0.56f, 0.72f, 0.86f, 1.0f});
    } else {
        for (int r = 0; r < visibleRows; ++r) {
            int idx = m_libScroll + r;
            if (idx >= n) break;
            const auto& entry = m_library[(size_t)idx];
            float ry = py + 34.0f + r * 28.0f;
            bool sel = (idx == m_libCursor);
            bool active = (!curCanon.empty() && CanonicalPathLower(entry.fullPath) == curCanon);
            Color4 rowBg = sel ? Color4{0.18f, 0.34f, 0.56f, 0.96f}
                         : (active ? Color4{0.12f, 0.24f, 0.22f, 0.92f}
                                   : Color4{0.11f, 0.15f, 0.24f, 0.88f});
            WinPlatform::DrawQuad(px + 8.0f, ry, mw - 24.0f, 25.0f, rowBg);
            if (sel) {
                DrawRectOutline(px + 8.0f, ry, mw - 24.0f, 25.0f, 1.2f, {1.0f, 0.88f, 0.24f, 1.0f});
            }

            if (m_renaming && idx == m_renameIdx) {
                std::string cursor = (std::fmod(m_animTime, 0.8f) < 0.4f) ? "_" : "";
                std::string disp = m_renameBuf + cursor;
                WinPlatform::DrawQuad(px + 12.0f, ry + 3.0f, 198.0f, 19.0f, {0.03f, 0.06f, 0.12f, 0.98f});
                DrawRectOutline(px + 12.0f, ry + 3.0f, 198.0f, 19.0f, 1.0f, {0.38f, 0.94f, 1.0f, 1.0f});
                font.Render(px + 17.0f, ry + 6.0f, disp.c_str(), 0.195f, {1.0f, 0.98f, 0.55f, 1.0f});
            } else {
                std::string nameDisp = ToUpperAscii(entry.name);
                if (nameDisp.size() > 20) nameDisp = nameDisp.substr(0, 19) + ".";
                font.Render(px + 15.0f, ry + 6.0f, nameDisp.c_str(), 0.20f,
                            sel ? Color4{1.0f, 0.96f, 0.52f, 1.0f} : Color4{0.94f, 0.96f, 1.0f, 1.0f});
                if (active) {
                    font.Render(px + 170.0f, ry + 7.0f, "[ACT]", 0.165f, {0.42f, 1.0f, 0.58f, 1.0f});
                }
            }

            char meta[64];
            std::snprintf(meta, sizeof(meta), "[%s]  %d OBJ  M:%d", entry.themeLabel.c_str(), entry.objectCount, entry.mushrooms);
            font.Render(px + 220.0f, ry + 7.0f, meta, 0.175f, {0.78f, 0.88f, 0.98f, 1.0f});
            font.Render(px + 358.0f, ry + 7.0f, entry.hasExitDoor ? "EXIT" : "NO EXIT", 0.17f,
                        entry.hasExitDoor ? Color4{0.44f, 1.0f, 0.56f, 1.0f} : Color4{1.0f, 0.72f, 0.30f, 1.0f});
        }

        if (n > visibleRows) {
            float sbX = px + mw - 12.0f;
            float sbY = py + 34.0f;
            float sbH = (float)visibleRows * 28.0f - 3.0f;
            WinPlatform::DrawQuad(sbX, sbY, 6.0f, sbH, {0.04f, 0.07f, 0.12f, 0.90f});
            float thumbH = std::max(18.0f, sbH * ((float)visibleRows / (float)n));
            float maxScroll = (float)(n - visibleRows);
            float thumbY = sbY + (sbH - thumbH) * ((float)m_libScroll / std::max(1.0f, maxScroll));
            WinPlatform::DrawQuad(sbX, thumbY, 6.0f, thumbH, {0.45f, 0.78f, 1.0f, 0.90f});
        }
    }

    // Bottom 6 action buttons
    const float by = py + 210.0f;
    float bx = px + 8.0f;
    bool hasSel = (n > 0);
    auto drawAct = [&](float w, const char* lbl, const Color4& bg) {
        Color4 col = hasSel ? bg : Color4{0.15f, 0.18f, 0.24f, 0.70f};
        WinPlatform::DrawQuad(bx, by, w, 24.0f, col);
        font.Render(bx + 7.0f, by + 6.0f, lbl, 0.185f, hasSel ? Color4{1, 1, 1, 1} : Color4{0.5f, 0.55f, 0.62f, 0.8f});
        bx += w + 4.0f;
    };
    drawAct(64.0f, "EDIT",   {0.18f, 0.52f, 0.30f, 0.96f});
    drawAct(64.0f, "PLAY",   {0.14f, 0.62f, 0.44f, 0.96f});
    drawAct(68.0f, "RENAME", {0.20f, 0.44f, 0.70f, 0.96f});
    drawAct(62.0f, "CLONE",  {0.16f, 0.46f, 0.54f, 0.96f});
    drawAct(68.0f, "EXPORT", {0.58f, 0.34f, 0.12f, 0.96f});
    bool confirmDel = (hasSel && m_confirmDeleteIdx == m_libCursor);
    drawAct(74.0f, confirmDel ? "SURE?" : "DELETE",
            confirmDel ? Color4{0.88f, 0.18f, 0.18f, 0.98f} : Color4{0.58f, 0.18f, 0.20f, 0.96f});

    // Footer status / hint line
    const char* hint = m_renaming
        ? "TYPE NEW NAME (A-Z 0-9 _ -)  -  ENTER: CONFIRM  -  ESC: CANCEL"
        : (m_statusTimer > 0.0f && !m_statusMsg.empty()
            ? m_statusMsg.c_str()
            : "UP/DN: SELECT  -  ENTER/DBL-CLICK: EDIT  -  F2: RENAME  -  ESC: CLOSE");
    Color4 hCol = (!m_renaming && m_statusTimer > 0.0f && !m_statusMsg.empty())
        ? Color4{0.48f, 1.0f, 0.62f, 1.0f} : Color4{0.68f, 0.80f, 0.94f, 1.0f};
    font.Render(px + 10.0f, py + 244.0f, hint, 0.165f, hCol);
}

void LevelEditor::Update(float dt, SpriteAtlasManager& atlases, bool& outPlaytest, bool& outBackToMenu) {
    outPlaytest = false;
    outBackToMenu = false;
    m_animTime += dt;
    if (m_statusTimer > 0.0f) m_statusTimer = std::max(0.0f, m_statusTimer - dt);

    if (m_libraryOpen) {
        UpdateLibraryModal(dt, atlases, outPlaytest);
        return;
    }
    WinPlatform::PopTypedText();

    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float viewW = baseW / kEditorZoom;
    const float viewH = WinPlatform::GetBaseVirtualHeight() / kEditorZoom;

    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    bool lDown = WinPlatform::IsMouseDown(0);
    bool lClick = WinPlatform::WasMousePressed(0);
    bool rClick = WinPlatform::WasMousePressed(1);
    bool mDown = WinPlatform::IsMouseDown(2);
    float wheel = WinPlatform::GetMouseWheelDelta();

    const bool ctrl = WinPlatform::IsKeyDown(VK_CONTROL);
    const bool shift = WinPlatform::IsKeyDown(VK_SHIFT);

    // Keyboard shortcuts
    if (WinPlatform::WasKeyPressed(VK_ESCAPE)) { outBackToMenu = true; return; }
    if (WinPlatform::WasKeyPressed(VK_F5)) { outPlaytest = true; return; }
    if (ctrl && WinPlatform::WasKeyPressed('Z')) { Undo(atlases); return; }
    if (ctrl && WinPlatform::WasKeyPressed('Y')) { Redo(atlases); return; }
    if (ctrl && shift && WinPlatform::WasKeyPressed('S')) {
        std::string outPath;
        std::string defName = m_currentManagedFile.empty() ? "my_level.mdlvl" : ExtractFileName(m_currentManagedFile);
        if (WinPlatform::SaveFileDialog("Export Mini Dash Level",
                                        "Mini Dash Level (*.mdlvl)\0*.mdlvl\0Level Binary (*.txt)\0*.txt\0",
                                        "mdlvl", defName.c_str(), outPath)) {
            SaveToFile(outPath);
        }
        return;
    }
    if (ctrl && WinPlatform::WasKeyPressed('S')) {
        SaveCurrentToLibrary();
        return;
    }
    if (ctrl && WinPlatform::WasKeyPressed('O')) {
        std::string inPath;
        if (WinPlatform::OpenFileDialog("Import Level to Library",
                                        "Mini Dash Level (*.mdlvl;*.txt)\0*.mdlvl;*.txt\0All Files (*.*)\0*.*\0",
                                        inPath)) {
            ImportExternalFile(inPath, atlases);
        }
        return;
    }
    if (!ctrl && (WinPlatform::WasKeyPressed('L') || WinPlatform::WasKeyPressed(VK_TAB))) {
        SetLibraryOpen(true);
        return;
    }

    if (WinPlatform::WasKeyPressed('V')) m_toolMode = 1 - m_toolMode;
    if (WinPlatform::WasKeyPressed('G')) {
        if (m_gridSize == 20) m_gridSize = 40;
        else if (m_gridSize == 40) m_gridSize = 10;
        else if (m_gridSize == 10) m_gridSize = 1;
        else m_gridSize = 20;
    }
    if (WinPlatform::WasKeyPressed('1')) { m_activeTab = 0; m_activeItem = 0; }
    if (WinPlatform::WasKeyPressed('2')) { m_activeTab = 1; m_activeItem = 0; }
    if (WinPlatform::WasKeyPressed('3')) { m_activeTab = 2; m_activeItem = 0; }
    if (WinPlatform::WasKeyPressed('4')) { m_activeTab = 3; m_activeItem = 0; }
    if (WinPlatform::WasKeyPressed(VK_HOME)) {
        m_camX = (float)ReadFooterInt(m_data.footer, 56);
        m_camY = (float)ReadFooterInt(m_data.footer, 60);
    }
    if (WinPlatform::WasKeyPressed(VK_OEM_4)) {
        m_templateLevelId = std::max(1, m_templateLevelId - 1);
        m_statusMsg = "REMIX LVL ID: " + std::to_string(m_templateLevelId);
        m_statusTimer = 1.2f;
    }
    if (WinPlatform::WasKeyPressed(VK_OEM_6)) {
        m_templateLevelId = std::min(209, m_templateLevelId + 1);
        m_statusMsg = "REMIX LVL ID: " + std::to_string(m_templateLevelId);
        m_statusTimer = 1.2f;
    }

    if (m_selectedIdx >= 0 && m_selectedIdx < (int)m_data.rects.size()) {
        if (WinPlatform::WasKeyPressed(VK_DELETE) || WinPlatform::WasKeyPressed(VK_BACK)) {
            DeleteSelected(atlases);
            return;
        }
        if (!ctrl && WinPlatform::WasKeyPressed('F')) {
            PushUndo();
            m_data.rects[(size_t)m_selectedIdx].flipX = m_data.rects[(size_t)m_selectedIdx].flipX ? 0 : 1;
            RebuildPreview(atlases);
        }
        if (!ctrl && WinPlatform::WasKeyPressed('R')) {
            PushUndo();
            auto& r = m_data.rects[(size_t)m_selectedIdx];
            if (r.typeId == 183 || r.typeId == 206 || r.typeId == 651 || r.typeId == 739) {
                r.aimAngle += 45.0f * kDegToRad;
                if (r.aimAngle > 3.1415926f) r.aimAngle -= 6.2831853f;
            } else {
                r.rotated90 = r.rotated90 ? 0 : 1;
                float w = r.x2 - r.x1, h = r.y2 - r.y1;
                float cx = (r.x1 + r.x2) * 0.5f, cy = (r.y1 + r.y2) * 0.5f;
                r.x1 = cx - h * 0.5f; r.x2 = cx + h * 0.5f;
                r.y1 = cy - w * 0.5f; r.y2 = cy + w * 0.5f;
            }
            RebuildPreview(atlases);
        }
    }

    // Camera panning (WASD / Arrows / Middle mouse drag)
    const float panSpd = (WinPlatform::IsKeyDown(VK_SHIFT) ? 620.0f : 340.0f) * dt;
    if (!ctrl) {
        if (WinPlatform::IsKeyDown('A') || WinPlatform::IsKeyDown(VK_LEFT))  m_camX -= panSpd;
        if (WinPlatform::IsKeyDown('D') || WinPlatform::IsKeyDown(VK_RIGHT)) m_camX += panSpd;
        if (WinPlatform::IsKeyDown('W') || WinPlatform::IsKeyDown(VK_UP))    m_camY -= panSpd;
        if (WinPlatform::IsKeyDown('S') || WinPlatform::IsKeyDown(VK_DOWN))  m_camY += panSpd;
    }
    if (mDown) {
        if (!m_panning) {
            m_panning = true;
            m_panLastScreenX = mx;
            m_panLastScreenY = my;
        } else {
            m_camX -= (mx - m_panLastScreenX) / kEditorZoom;
            m_camY -= (my - m_panLastScreenY) / kEditorZoom;
            m_panLastScreenX = mx;
            m_panLastScreenY = my;
        }
    } else {
        m_panning = false;
    }

    // 1. Top Toolbar Hit-Tests (y = 0..24) - 10 compact buttons totaling 443px <= 480px
    if (lClick && my <= 24.0f) {
        float bx = 4.0f;
        auto btn = [&](float w) -> bool {
            bool hit = HitRect(mx, my, bx, 2.0f, w, 20.0f);
            bx += w + 3.0f;
            return hit;
        };
        if (btn(42.0f)) { outBackToMenu = true; return; }
        if (btn(50.0f)) { outPlaytest = true; return; }
        if (btn(42.0f)) { m_toolMode = 1 - m_toolMode; return; }
        if (btn(36.0f)) {
            if (m_gridSize == 20) m_gridSize = 40;
            else if (m_gridSize == 40) m_gridSize = 10;
            else if (m_gridSize == 10) m_gridSize = 1;
            else m_gridSize = 20;
            return;
        }
        if (btn(38.0f)) { PushUndo(); SelectTheme(m_themeIndex + 1, atlases); return; }
        if (btn(30.0f)) { InitStarterLevel(atlases); return; }
        if (btn(44.0f)) {
            LoadOfficialTemplate(m_templateLevelId, atlases);
            return;
        }
        if (btn(36.0f)) {
            SaveCurrentToLibrary();
            return;
        }
        if (btn(48.0f)) {
            SetLibraryOpen(true);
            return;
        }
        if (btn(46.0f)) {
            std::string inPath;
            if (WinPlatform::OpenFileDialog("Import Level to Library",
                                            "Mini Dash Level (*.mdlvl;*.txt)\0*.mdlvl;*.txt\0All Files (*.*)\0*.*\0",
                                            inPath)) {
                ImportExternalFile(inPath, atlases);
            }
            return;
        }
        return;
    }
    if (rClick && my <= 24.0f && mx >= 260.0f && mx <= 304.0f) {
        m_templateLevelId = (m_templateLevelId % 18) + 1;
        m_statusMsg = "REMIX LVL ID: " + std::to_string(m_templateLevelId);
        m_statusTimer = 1.2f;
        return;
    }

    // 2. Bottom Palette Hit-Tests (y >= 266)
    int itemCount = 0;
    GetTabItems(m_activeTab, itemCount);
    if (std::fabs(wheel) > 0.1f && my >= 266.0f) {
        m_activeItem = (m_activeItem + (wheel < 0 ? 1 : -1) + itemCount) % itemCount;
    } else if (std::fabs(wheel) > 0.1f && my > 24.0f && my < 266.0f) {
        m_activeItem = (m_activeItem + (wheel < 0 ? 1 : -1) + itemCount) % itemCount;
    }
    if (lClick && my >= 266.0f) {
        if (my <= 284.0f) {
            for (int t = 0; t < 4; ++t) {
                if (HitRect(mx, my, 4.0f + t * 62.0f, 267.0f, 59.0f, 16.0f)) {
                    m_activeTab = t;
                    m_activeItem = 0;
                    return;
                }
            }
        } else {
            float cellW = std::min(40.0f, (baseW - 8.0f) / (float)std::max(1, itemCount));
            for (int i = 0; i < itemCount; ++i) {
                if (HitRect(mx, my, 4.0f + i * cellW, 285.0f, cellW - 2.0f, 32.0f)) {
                    m_activeItem = i;
                    m_toolMode = 0;
                    return;
                }
            }
        }
        return;
    }

    // 3. Right-side Property Inspector Hit-Tests when an object is selected
    const float inspW = 138.0f;
    const float inspX = baseW - inspW - 4.0f;
    const bool inInspector = (m_selectedIdx >= 0 && m_selectedIdx < (int)m_data.rects.size() &&
                              HitRect(mx, my, inspX, 28.0f, inspW, 232.0f));
    if (lClick && inInspector) {
        auto& r = m_data.rects[(size_t)m_selectedIdx];
        auto rowHit = [&](int row, float xOff, float w) {
            return HitRect(mx, my, inspX + xOff, 46.0f + row * 20.0f, w, 17.0f);
        };
        auto applyEdit = [&](auto fn) {
            PushUndo();
            fn();
            RebuildPreview(atlases);
        };
        if (rowHit(0, 6.0f, 60.0f))  applyEdit([&]() { r.flipX = r.flipX ? 0 : 1; });
        else if (rowHit(0, 72.0f, 60.0f)) applyEdit([&]() {
            r.rotated90 = r.rotated90 ? 0 : 1;
            float w = r.x2 - r.x1, h = r.y2 - r.y1;
            float cx = (r.x1 + r.x2) * 0.5f, cy = (r.y1 + r.y2) * 0.5f;
            r.x1 = cx - h * 0.5f; r.x2 = cx + h * 0.5f;
            r.y1 = cy - w * 0.5f; r.y2 = cy + w * 0.5f;
        });
        else if (rowHit(1, 74.0f, 26.0f)) applyEdit([&]() { r.aimAngle -= 45.0f * kDegToRad; });
        else if (rowHit(1, 104.0f, 26.0f)) applyEdit([&]() { r.aimAngle += 45.0f * kDegToRad; });
        else if (rowHit(2, 74.0f, 26.0f)) applyEdit([&]() { r.moveVelX -= 40.0f; });
        else if (rowHit(2, 104.0f, 26.0f)) applyEdit([&]() { r.moveVelX += 40.0f; });
        else if (rowHit(3, 74.0f, 26.0f)) applyEdit([&]() { r.moveDurationX = std::max(0.0f, r.moveDurationX - 0.5f); });
        else if (rowHit(3, 104.0f, 26.0f)) applyEdit([&]() { r.moveDurationX += 0.5f; });
        else if (rowHit(4, 74.0f, 26.0f)) applyEdit([&]() { r.moveVelY -= 40.0f; });
        else if (rowHit(4, 104.0f, 26.0f)) applyEdit([&]() { r.moveVelY += 40.0f; });
        else if (rowHit(5, 74.0f, 26.0f)) applyEdit([&]() { r.moveDurationY = std::max(0.0f, r.moveDurationY - 0.5f); });
        else if (rowHit(5, 104.0f, 26.0f)) applyEdit([&]() { r.moveDurationY += 0.5f; });
        else if (rowHit(6, 74.0f, 26.0f)) applyEdit([&]() { r.movePauseX = r.movePauseY = std::max(0.0f, r.movePauseX - 0.25f); });
        else if (rowHit(6, 104.0f, 26.0f)) applyEdit([&]() { r.movePauseX = r.movePauseY = r.movePauseX + 0.25f; });
        else if (rowHit(7, 74.0f, 26.0f)) applyEdit([&]() { r.orbitRadius = std::max(0.0f, r.orbitRadius - 20.0f); });
        else if (rowHit(7, 104.0f, 26.0f)) applyEdit([&]() { r.orbitRadius += 20.0f; if (r.orbitSpeed < 0.1f) r.orbitSpeed = 1.0f; });
        else if (rowHit(8, 74.0f, 26.0f)) applyEdit([&]() { r.orbitSpeed = std::max(0.0f, r.orbitSpeed - 0.5f); });
        else if (rowHit(8, 104.0f, 26.0f)) applyEdit([&]() { r.orbitSpeed += 0.5f; });
        else if (rowHit(9, 6.0f, 38.0f))  applyEdit([&]() { r.orbitPendulumMode = r.orbitPendulumMode ? 0 : 1; if (r.orbitAmp < 0.1f) r.orbitAmp = 1.0f; });
        else if (rowHit(9, 74.0f, 26.0f)) applyEdit([&]() { r.param1 -= 20.0f; });
        else if (rowHit(9, 104.0f, 26.0f)) applyEdit([&]() { r.param1 += 20.0f; });
        else if (rowHit(10, 6.0f, 60.0f)) CloneSelected(atlases);
        else if (rowHit(10, 72.0f, 60.0f)) DeleteSelected(atlases);
        return;
    }

    // 4. Canvas Interaction (World space)
    float camLeft = m_camX - viewW * 0.5f;
    float camTop  = m_camY - viewH * 0.5f;
    float wx = camLeft + mx / kEditorZoom;
    float wy = camTop  + my / kEditorZoom;

    if (rClick && my > 24.0f && my < 266.0f && !inInspector) {
        int hit = PickRectAtWorld(wx, wy);
        if (hit >= 0) {
            m_selectedIdx = hit;
            DeleteSelected(atlases);
        }
        return;
    }

    if (lClick && my > 24.0f && my < 266.0f && !inInspector) {
        if (m_toolMode == 1) {
            int hit = PickRectAtWorld(wx, wy);
            m_selectedIdx = hit;
            if (hit >= 0) {
                PushUndo();
                m_draggingRect = true;
                m_dragOffX = wx - m_data.rects[(size_t)hit].x1;
                m_dragOffY = wy - m_data.rects[(size_t)hit].y1;
            }
        } else {
            PlaceItemAt(wx, wy, atlases);
        }
    }
    if (m_draggingRect && lDown && m_selectedIdx >= 0 && m_selectedIdx < (int)m_data.rects.size()) {
        auto& r = m_data.rects[(size_t)m_selectedIdx];
        float rw = r.x2 - r.x1;
        float rh = r.y2 - r.y1;
        float nx = SnapCoord(wx - m_dragOffX);
        float ny = SnapCoord(wy - m_dragOffY);
        if (std::fabs(nx - r.x1) > 0.1f || std::fabs(ny - r.y1) > 0.1f) {
            r.x1 = nx; r.y1 = ny;
            r.x2 = nx + rw; r.y2 = ny + rh;
            RebuildPreview(atlases);
        }
    } else if (!lDown) {
        m_draggingRect = false;
    }
}

void LevelEditor::Draw(SpriteAtlasManager& atlases, const HgeFont& font) {
    const float baseW = WinPlatform::GetBaseVirtualWidth();
    const float baseH = WinPlatform::GetBaseVirtualHeight();
    const float viewW = baseW / kEditorZoom;
    const float viewH = baseH / kEditorZoom;
    const float camLeft = m_camX - viewW * 0.5f;
    const float camTop  = m_camY - viewH * 0.5f;

    // 1. Background
    WinPlatform::SetOrthoProjection(baseW, baseH);
    if (m_bgTex.id) {
        float scroll = std::fmod(camLeft * 0.15f, 480.0f);
        if (scroll < 0.0f) scroll += 480.0f;
        for (float x = -scroll; x < baseW; x += 480.0f) {
            WinPlatform::DrawTexturedQuad(m_bgTex.id, x, 0.0f, 480.0f, baseH, 0.0f, 0.0f, 1.0f, 1.0f, m_bgTint);
        }
    } else {
        WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.10f, 0.13f, 0.20f, 1.0f});
    }
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, baseH, {0.03f, 0.05f, 0.10f, 0.16f});

    // 2. World space canvas (exact 0.7x gameplay zoom)
    WinPlatform::SetOrthoProjection(viewW, viewH);

    // Subtle snap grid overlay
    if (m_gridSize >= 10) {
        float gStep = (float)m_gridSize;
        float gx0 = std::floor(camLeft / gStep) * gStep;
        float gy0 = std::floor(camTop / gStep) * gStep;
        Color4 gCol{ 1.0f, 1.0f, 1.0f, 0.10f };
        for (float gx = gx0; gx < camLeft + viewW + gStep; gx += gStep) {
            WinPlatform::DrawQuad(gx - camLeft, 0.0f, 0.8f, viewH, gCol);
        }
        for (float gy = gy0; gy < camTop + viewH + gStep; gy += gStep) {
            WinPlatform::DrawQuad(0.0f, gy - camTop, viewW, 0.8f, gCol);
        }
    }

    // Draw all rects using real GameRect sprites
    for (size_t i = 0; i < m_previewRects.size(); ++i) {
        m_previewRects[i].Draw(atlases, camLeft, camTop, m_animTime, false, 1.0f);
        int rawIdx = m_previewToRawIdx[i];
        const auto& raw = m_data.rects[(size_t)rawIdx];
        float cx = (raw.x1 + raw.x2) * 0.5f - camLeft;
        float cy = (raw.y1 + raw.y2) * 0.5f - camTop;

        // Track & Orbit preview arrows
        if (raw.moveDurationX > 0.01f || raw.moveDurationY > 0.01f) {
            float ex = cx + raw.moveVelX * raw.moveDurationX;
            float ey = cy + raw.moveVelY * raw.moveDurationY;
            DrawLineSeg(cx, cy, ex, ey, 2.0f, {0.30f, 0.96f, 1.0f, 0.82f});
            WinPlatform::DrawQuad(ex - 4.0f, ey - 4.0f, 8.0f, 8.0f, {1.0f, 0.92f, 0.28f, 0.92f});
        }
        if (raw.orbitSpeed > 0.001f && raw.orbitRadius > 0.5f) {
            int segs = 20;
            for (int s = 0; s < segs; ++s) {
                float a0 = (float)s / (float)segs * 6.2831853f;
                float a1 = (float)(s + 1) / (float)segs * 6.2831853f;
                DrawLineSeg(cx + std::sin(a0) * raw.orbitRadius, cy + std::cos(a0) * raw.orbitRadius,
                            cx + std::sin(a1) * raw.orbitRadius, cy + std::cos(a1) * raw.orbitRadius,
                            1.5f, {1.0f, 0.65f, 0.20f, 0.65f});
            }
        }
        if (rawIdx == m_selectedIdx) {
            DrawRectOutline(m_previewRects[i].x1 - camLeft - 2.0f, m_previewRects[i].y1 - camTop - 2.0f,
                            m_previewRects[i].Width() + 4.0f, m_previewRects[i].Height() + 4.0f,
                            2.2f, {1.0f, 0.90f, 0.22f, 1.0f});
        }
    }

    // Draw Hero Spawn marker
    float spX = (float)ReadFooterInt(m_data.footer, 56) - camLeft;
    float spY = (float)ReadFooterInt(m_data.footer, 60) - camTop;
    atlases.DrawSpriteCentered("hero_breath_01", spX + 7.0f, spY + 12.0f, 0.48f, 0.48f, 0.0f, {0.55f, 1.0f, 0.72f, 0.90f});
    DrawRectOutline(spX - 1.0f, spY - 1.0f, 15.0f, 25.0f, 1.4f, {0.32f, 1.0f, 0.56f, 0.90f});
    font.Render(spX - 8.0f, spY - 15.0f, "SPAWN", 0.22f, {0.35f, 1.0f, 0.56f, 1.0f});

    // Ghost cursor placement preview
    float mx = 0.0f, my = 0.0f;
    WinPlatform::GetMousePos(mx, my);
    if (m_toolMode == 0 && my > 24.0f && my < 266.0f) {
        int itemCount = 0;
        const EditorPaletteItem* items = GetTabItems(m_activeTab, itemCount);
        if (m_activeItem >= 0 && m_activeItem < itemCount) {
            const auto& it = items[m_activeItem];
            float wx = SnapCoord(camLeft + mx / kEditorZoom - it.w * 0.5f) - camLeft;
            float wy = SnapCoord(camTop + my / kEditorZoom - it.h * 0.5f) - camTop;
            if (it.previewSprite) {
                atlases.DrawSpriteCentered(it.previewSprite, wx + it.w * 0.5f, wy + it.h * 0.5f, 0.48f, 0.48f, 0.0f, {1, 1, 1, 0.52f});
            }
            DrawRectOutline(wx, wy, it.w, it.h, 1.2f, {0.42f, 0.96f, 1.0f, 0.78f});
        }
    }

    // 3. UI Overlay (baseW x baseH)
    WinPlatform::SetOrthoProjection(baseW, baseH);

    // Top Toolbar (10 compact buttons matching exact Update() hit-test widths)
    WinPlatform::DrawQuad(0.0f, 0.0f, baseW, 24.0f, {0.06f, 0.09f, 0.15f, 0.94f});
    float bx = 4.0f;
    auto drawBtn = [&](float w, const char* lbl, const Color4& bg, const Color4& fg = {1, 1, 1, 1}) {
        WinPlatform::DrawQuad(bx, 2.0f, w, 20.0f, bg);
        font.Render(bx + 3.0f, 6.0f, lbl, 0.175f, fg);
        bx += w + 3.0f;
    };
    char gridBuf[24], themeBuf[24], rmxBuf[24], lvlsBuf[24];
    std::snprintf(gridBuf, sizeof(gridBuf), m_gridSize > 1 ? "G:%d" : "G:OFF", m_gridSize);
    std::snprintf(themeBuf, sizeof(themeBuf), "TH:%s", kThemes[m_themeIndex].label);
    std::snprintf(rmxBuf, sizeof(rmxBuf), "RMX:%d", m_templateLevelId);
    std::snprintf(lvlsBuf, sizeof(lvlsBuf), "LVLS(%d)", (int)m_library.size());

    drawBtn(42.0f, "<MENU", {0.22f, 0.30f, 0.45f, 0.95f});
    drawBtn(50.0f, "PLAY F5", {0.18f, 0.62f, 0.28f, 0.96f}, {1.0f, 0.98f, 0.55f, 1.0f});
    drawBtn(42.0f, m_toolMode == 0 ? "PLACE" : "MOVE",
            m_toolMode == 0 ? Color4{0.22f, 0.48f, 0.72f, 0.96f} : Color4{0.72f, 0.46f, 0.16f, 0.96f});
    drawBtn(36.0f, gridBuf, {0.18f, 0.24f, 0.36f, 0.95f});
    drawBtn(38.0f, themeBuf, {0.36f, 0.26f, 0.52f, 0.95f});
    drawBtn(30.0f, "NEW", {0.22f, 0.26f, 0.36f, 0.95f});
    drawBtn(44.0f, rmxBuf, {0.32f, 0.36f, 0.18f, 0.95f});
    drawBtn(36.0f, m_dirty ? "*SAVE" : "SAVE",
            m_dirty ? Color4{0.68f, 0.46f, 0.10f, 0.96f} : Color4{0.14f, 0.52f, 0.46f, 0.95f},
            m_dirty ? Color4{1.0f, 0.98f, 0.52f, 1.0f} : Color4{1.0f, 1.0f, 1.0f, 1.0f});
    drawBtn(48.0f, lvlsBuf, {0.24f, 0.36f, 0.66f, 0.96f}, {0.72f, 0.96f, 1.0f, 1.0f});
    drawBtn(46.0f, "IMPORT", {0.18f, 0.40f, 0.54f, 0.95f});

    // Right-side Track & Property Inspector (when object selected)
    if (m_selectedIdx >= 0 && m_selectedIdx < (int)m_data.rects.size()) {
        const auto& r = m_data.rects[(size_t)m_selectedIdx];
        const float inspW = 138.0f;
        const float inspX = baseW - inspW - 4.0f;
        WinPlatform::DrawQuad(inspX - 1.0f, 27.0f, inspW + 2.0f, 234.0f, {1.0f, 0.86f, 0.22f, 0.85f});
        WinPlatform::DrawQuad(inspX, 28.0f, inspW, 232.0f, {0.06f, 0.09f, 0.16f, 0.92f});
        char hdr[48];
        std::snprintf(hdr, sizeof(hdr), "PROP  TID:%d", r.typeId);
        font.Render(inspX + 6.0f, 32.0f, hdr, 0.20f, {1.0f, 0.92f, 0.35f, 1.0f});

        auto drawPM = [&](int row, const char* lbl) {
            float ry = 46.0f + row * 20.0f;
            font.Render(inspX + 6.0f, ry + 3.0f, lbl, 0.185f, {0.88f, 0.94f, 1.0f, 1.0f});
            WinPlatform::DrawQuad(inspX + 74.0f, ry, 26.0f, 17.0f, {0.20f, 0.28f, 0.42f, 0.95f});
            WinPlatform::DrawQuad(inspX + 104.0f, ry, 26.0f, 17.0f, {0.20f, 0.28f, 0.42f, 0.95f});
            font.Render(inspX + 83.0f, ry + 2.0f, "-", 0.22f, {1, 1, 1, 1});
            font.Render(inspX + 112.0f, ry + 2.0f, "+", 0.22f, {1, 1, 1, 1});
        };
        WinPlatform::DrawQuad(inspX + 6.0f, 46.0f, 60.0f, 17.0f, {0.20f, 0.34f, 0.50f, 0.95f});
        font.Render(inspX + 12.0f, 49.0f, r.flipX ? "FLIP:ON" : "FLIP:OFF", 0.175f, {1, 1, 1, 1});
        WinPlatform::DrawQuad(inspX + 72.0f, 46.0f, 60.0f, 17.0f, {0.20f, 0.34f, 0.50f, 0.95f});
        font.Render(inspX + 78.0f, 49.0f, r.rotated90 ? "ROT:90" : "ROT:0", 0.175f, {1, 1, 1, 1});

        char b1[32], b2[32], b3[32], b4[32], b5[32], b6[32], b7[32], b8[32], b9[32];
        std::snprintf(b1, sizeof(b1), "AIM %.0f", r.aimAngle * kRadToDeg);
        std::snprintf(b2, sizeof(b2), "VX %.0f", r.moveVelX);
        std::snprintf(b3, sizeof(b3), "TX %.1f", r.moveDurationX);
        std::snprintf(b4, sizeof(b4), "VY %.0f", r.moveVelY);
        std::snprintf(b5, sizeof(b5), "TY %.1f", r.moveDurationY);
        std::snprintf(b6, sizeof(b6), "PA %.2f", r.movePauseX);
        std::snprintf(b7, sizeof(b7), "OR %.0f", r.orbitRadius);
        std::snprintf(b8, sizeof(b8), "OW %.1f", r.orbitSpeed);
        std::snprintf(b9, sizeof(b9), "P1 %.0f", r.param1);
        drawPM(1, b1); drawPM(2, b2); drawPM(3, b3); drawPM(4, b4);
        drawPM(5, b5); drawPM(6, b6); drawPM(7, b7); drawPM(8, b8);

        float r9y = 46.0f + 9 * 20.0f;
        WinPlatform::DrawQuad(inspX + 6.0f, r9y, 38.0f, 17.0f, r.orbitPendulumMode ? Color4{0.62f, 0.36f, 0.14f, 0.96f} : Color4{0.18f, 0.24f, 0.36f, 0.95f});
        font.Render(inspX + 10.0f, r9y + 3.0f, "PEND", 0.17f, {1, 1, 1, 1});
        font.Render(inspX + 46.0f, r9y + 3.0f, b9 + 3, 0.165f, {0.88f, 0.94f, 1.0f, 1.0f});
        WinPlatform::DrawQuad(inspX + 74.0f, r9y, 26.0f, 17.0f, {0.20f, 0.28f, 0.42f, 0.95f});
        WinPlatform::DrawQuad(inspX + 104.0f, r9y, 26.0f, 17.0f, {0.20f, 0.28f, 0.42f, 0.95f});
        font.Render(inspX + 83.0f, r9y + 2.0f, "-", 0.22f, {1, 1, 1, 1});
        font.Render(inspX + 112.0f, r9y + 2.0f, "+", 0.22f, {1, 1, 1, 1});

        float r10y = 46.0f + 10 * 20.0f;
        WinPlatform::DrawQuad(inspX + 6.0f, r10y, 60.0f, 17.0f, {0.20f, 0.50f, 0.30f, 0.95f});
        font.Render(inspX + 14.0f, r10y + 3.0f, "CLONE", 0.18f, {1, 1, 1, 1});
        WinPlatform::DrawQuad(inspX + 72.0f, r10y, 60.0f, 17.0f, {0.66f, 0.18f, 0.18f, 0.95f});
        font.Render(inspX + 80.0f, r10y + 3.0f, "DELETE", 0.18f, {1, 1, 1, 1});
    }

    // Bottom Palette Bar
    WinPlatform::DrawQuad(0.0f, 266.0f, baseW, 54.0f, {0.06f, 0.09f, 0.15f, 0.95f});
    for (int t = 0; t < 4; ++t) {
        bool act = (t == m_activeTab);
        WinPlatform::DrawQuad(4.0f + t * 62.0f, 267.0f, 59.0f, 16.0f,
                              act ? Color4{0.22f, 0.50f, 0.78f, 0.96f} : Color4{0.14f, 0.18f, 0.28f, 0.92f});
        font.Render(9.0f + t * 62.0f, 269.0f, kTabNames[t], 0.18f, act ? Color4{1.0f, 0.96f, 0.45f, 1.0f} : Color4{0.84f, 0.90f, 1.0f, 1.0f});
    }

    // Status or managed file info on right side of palette header
    if (m_statusTimer > 0.0f && !m_statusMsg.empty()) {
        font.Render(258.0f, 270.0f, m_statusMsg.c_str(), 0.17f, {0.48f, 1.0f, 0.62f, 1.0f});
    } else {
        char stBuf[80];
        std::string curName = GetCurrentLevelDisplayName();
        std::snprintf(stBuf, sizeof(stBuf), "[%s%s]  OBJS:%d  L:LVLS  CTRL+S",
                      curName.c_str(), m_dirty ? "*" : "", (int)m_data.rects.size());
        font.Render(258.0f, 270.0f, stBuf, 0.155f, m_dirty ? Color4{1.0f, 0.90f, 0.45f, 1.0f} : Color4{0.74f, 0.84f, 0.96f, 1.0f});
    }

    int itemCount = 0;
    const EditorPaletteItem* items = GetTabItems(m_activeTab, itemCount);
    float cellW = std::min(40.0f, (baseW - 8.0f) / (float)std::max(1, itemCount));
    for (int i = 0; i < itemCount; ++i) {
        const auto& it = items[i];
        float ix = 4.0f + i * cellW;
        float iy = 285.0f;
        bool sel = (i == m_activeItem);
        WinPlatform::DrawQuad(ix, iy, cellW - 2.0f, 32.0f,
                              sel ? Color4{0.26f, 0.44f, 0.68f, 0.96f} : Color4{0.12f, 0.16f, 0.24f, 0.92f});
        if (sel) DrawRectOutline(ix, iy, cellW - 2.0f, 32.0f, 1.2f, {1.0f, 0.88f, 0.22f, 1.0f});
        if (it.previewSprite && atlases.FindSprite(it.previewSprite)) {
            const SpriteEntry* sp = atlases.FindSprite(it.previewSprite);
            float fit = std::min(22.0f / std::max(1, sp->w), 17.0f / std::max(1, sp->h));
            atlases.DrawSpriteCentered(it.previewSprite, ix + (cellW - 2.0f) * 0.5f, iy + 11.0f, fit, fit);
        } else if (it.typeId == 22) {
            float sx = ix + (cellW - 2.0f) * 0.5f - 10.0f;
            WinPlatform::DrawQuad(sx, iy + 4.0f, 20.0f, 14.0f, {0.18f, 0.56f, 0.88f, 0.88f});
            WinPlatform::DrawQuad(sx, iy + 4.0f, 20.0f, 3.0f, {0.58f, 0.88f, 1.0f, 0.95f});
            WinPlatform::DrawQuad(sx + 3.0f, iy + 10.0f, 6.0f, 1.5f, {0.72f, 0.94f, 1.0f, 0.70f});
            WinPlatform::DrawQuad(sx + 11.0f, iy + 13.0f, 5.0f, 1.5f, {0.72f, 0.94f, 1.0f, 0.60f});
        } else if (it.typeId == 118) {
            float sx = ix + (cellW - 2.0f) * 0.5f - 10.0f;
            WinPlatform::DrawQuad(sx, iy + 4.0f, 20.0f, 14.0f, {0.84f, 0.70f, 0.36f, 0.92f});
            WinPlatform::DrawQuad(sx, iy + 4.0f, 20.0f, 2.5f, {0.96f, 0.86f, 0.54f, 0.95f});
            WinPlatform::DrawQuad(sx + 4.0f, iy + 9.0f, 2.0f, 2.0f, {0.66f, 0.52f, 0.24f, 0.85f});
            WinPlatform::DrawQuad(sx + 13.0f, iy + 11.0f, 2.0f, 2.0f, {0.98f, 0.90f, 0.64f, 0.85f});
            WinPlatform::DrawQuad(sx + 8.0f, iy + 14.0f, 2.0f, 2.0f, {0.66f, 0.52f, 0.24f, 0.80f});
        }
        font.Render(ix + 2.0f, iy + 21.0f, it.label, 0.145f,
                    sel ? Color4{1.0f, 0.96f, 0.50f, 1.0f} : Color4{0.84f, 0.90f, 1.0f, 1.0f});
    }

    if (m_libraryOpen) {
        DrawLibraryModal(font);
    }
}
