#include "engine/SaveSystem.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cstdio>

bool SaveSystem::Load(const std::string& path) {
    m_path = path;
    m_records.clear();
    m_secretsMask = 0;

    FILE* f = std::fopen(m_path.c_str(), "r");
    if (!f) return false;

    char line[256];
    while (std::fgets(line, sizeof(line), f)) {
        int iv = 0;
        unsigned int uv = 0;
        float fv = 0.0f;
        if (std::sscanf(line, "sfx=%d", &iv) == 1) {
            sfxEnabled = (iv != 0);
        } else if (std::sscanf(line, "music=%d", &iv) == 1) {
            musicEnabled = (iv != 0);
        } else if (std::sscanf(line, "sfx_vol=%f", &fv) == 1) {
            sfxVolume = std::max(0.0f, std::min(1.0f, fv));
        } else if (std::sscanf(line, "music_vol=%f", &fv) == 1) {
            musicVolume = std::max(0.0f, std::min(1.0f, fv));
        } else if (std::sscanf(line, "fullscreen=%d", &iv) == 1) {
            fullscreen = (iv != 0);
        } else if (std::sscanf(line, "widescreen=%d", &iv) == 1) {
            widescreen = (iv != 0);
        } else if (std::sscanf(line, "show_fps=%d", &iv) == 1) {
            showFps = (iv != 0);
        } else if (std::sscanf(line, "secrets=%x", &uv) == 1) {
            m_secretsMask = (uint32_t)uv;
        } else if (std::sscanf(line, "missions=%x", &uv) == 1) {
            m_missionsMask = (uint32_t)uv;
        } else if (std::sscanf(line, "char=%d", &iv) == 1) {
            selectedCharacter = std::max(0, std::min(7, iv));
        } else if (std::sscanf(line, "chars_mask=%x", &uv) == 1) {
            unlockedCharsMask = ((uint32_t)uv) | 0x01u;
        } else if (std::sscanf(line, "mushrooms=%d", &iv) == 1) {
            totalMushrooms = std::max(0, iv);
        } else if (std::sscanf(line, "lifetime_mushrooms=%d", &iv) == 1) {
            lifetimeMushrooms = std::max(0, iv);
        } else if (std::sscanf(line, "shields=%d", &iv) == 1) {
            shieldCount = std::max(0, iv);
        } else if (std::sscanf(line, "slowmos=%d", &iv) == 1) {
            slowMoCount = std::max(0, iv);
        } else if (std::sscanf(line, "magnet_unlocked=%d", &iv) == 1) {
            magnetUnlocked = (iv != 0);
        } else if (std::sscanf(line, "magnet_enabled=%d", &iv) == 1) {
            magnetEnabled = (iv != 0);
        } else if (std::sscanf(line, "shield_uses=%d", &iv) == 1) {
            totalShieldUses = std::max(0, iv);
        } else if (std::sscanf(line, "total_deaths=%d", &iv) == 1) {
            totalDeaths = std::max(0, iv);
        } else if (std::sscanf(line, "total_jumps=%d", &iv) == 1) {
            totalJumps = std::max(0, iv);
        } else if (std::sscanf(line, "total_balloons=%d", &iv) == 1) {
            totalBalloons = std::max(0, iv);
        } else if (std::sscanf(line, "total_portals=%d", &iv) == 1) {
            totalPortals = std::max(0, iv);
        } else if (std::sscanf(line, "total_fire_deaths=%d", &iv) == 1) {
            totalFireDeaths = std::max(0, iv);
        } else if (std::sscanf(line, "total_elec_deaths=%d", &iv) == 1) {
            totalElectricDeaths = std::max(0, iv);
        } else if (std::sscanf(line, "fast_clears=%d", &iv) == 1) {
            fastClearCount = std::max(0, iv);
        } else if (std::sscanf(line, "minigame_cleared=%d", &iv) == 1) {
            miniGameCleared = (iv != 0);
        } else {
            int lvl = 0, stars = 0, shrooms = 0;
            float bestT = 0.0f;
            if (std::sscanf(line, "level %d %d %f %d", &lvl, &stars, &bestT, &shrooms) == 4) {
                LevelRecord rec;
                rec.completed = true;
                rec.stars = std::max(1, std::min(3, stars));
                rec.bestTime = bestT;
                rec.bestMushrooms = shrooms;
                m_records[lvl] = rec;
            }
        }
    }
    std::fclose(f);
    return true;
}

bool SaveSystem::Save() const {
    if (m_path.empty()) return false;
    std::string tmpPath = m_path + ".tmp";
    FILE* f = std::fopen(tmpPath.c_str(), "w");
    if (!f) return false;

    std::fprintf(f, "# Mini Dash Windows Native Save\n");
    std::fprintf(f, "sfx=%d\n", sfxEnabled ? 1 : 0);
    std::fprintf(f, "music=%d\n", musicEnabled ? 1 : 0);
    std::fprintf(f, "sfx_vol=%.2f\n", sfxVolume);
    std::fprintf(f, "music_vol=%.2f\n", musicVolume);
    std::fprintf(f, "fullscreen=%d\n", fullscreen ? 1 : 0);
    std::fprintf(f, "widescreen=%d\n", widescreen ? 1 : 0);
    std::fprintf(f, "show_fps=%d\n", showFps ? 1 : 0);
    std::fprintf(f, "secrets=%08x\n", (unsigned int)m_secretsMask);
    std::fprintf(f, "missions=%08x\n", (unsigned int)m_missionsMask);
    std::fprintf(f, "char=%d\n", selectedCharacter);
    std::fprintf(f, "chars_mask=%08x\n", (unsigned int)(unlockedCharsMask | 0x01u));
    std::fprintf(f, "mushrooms=%d\n", totalMushrooms);
    std::fprintf(f, "lifetime_mushrooms=%d\n", lifetimeMushrooms);
    std::fprintf(f, "shields=%d\n", shieldCount);
    std::fprintf(f, "slowmos=%d\n", slowMoCount);
    std::fprintf(f, "magnet_unlocked=%d\n", magnetUnlocked ? 1 : 0);
    std::fprintf(f, "magnet_enabled=%d\n", magnetEnabled ? 1 : 0);
    std::fprintf(f, "shield_uses=%d\n", totalShieldUses);
    std::fprintf(f, "total_deaths=%d\n", totalDeaths);
    std::fprintf(f, "total_jumps=%d\n", totalJumps);
    std::fprintf(f, "total_balloons=%d\n", totalBalloons);
    std::fprintf(f, "total_portals=%d\n", totalPortals);
    std::fprintf(f, "total_fire_deaths=%d\n", totalFireDeaths);
    std::fprintf(f, "total_elec_deaths=%d\n", totalElectricDeaths);
    std::fprintf(f, "fast_clears=%d\n", fastClearCount);
    std::fprintf(f, "minigame_cleared=%d\n", miniGameCleared ? 1 : 0);

    std::vector<int> ids;
    ids.reserve(m_records.size());
    for (const auto& kv : m_records) ids.push_back(kv.first);
    std::sort(ids.begin(), ids.end());

    for (int id : ids) {
        const auto& r = m_records.at(id);
        if (!r.completed) continue;
        std::fprintf(f, "level %d %d %.3f %d\n", id, r.stars, r.bestTime, r.bestMushrooms);
    }
    std::fflush(f);
    std::fclose(f);
    if (!MoveFileExA(tmpPath.c_str(), m_path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::remove(tmpPath.c_str());
        return false;
    }
    return true;
}

void SaveSystem::RecordCompletion(int levelId, int stars, float clearTime, int mushrooms) {
    stars = std::max(1, std::min(3, stars));
    auto& rec = m_records[levelId];
    if (!rec.completed) {
        rec.completed = true;
        rec.stars = stars;
        rec.bestTime = clearTime;
        rec.bestMushrooms = mushrooms;
    } else {
        if (stars > rec.stars) rec.stars = stars;
        if (clearTime > 0.01f && (rec.bestTime <= 0.01f || clearTime < rec.bestTime)) {
            rec.bestTime = clearTime;
        }
        if (mushrooms > rec.bestMushrooms) rec.bestMushrooms = mushrooms;
    }
    Save();
}

const LevelRecord* SaveSystem::GetRecord(int levelId) const {
    auto it = m_records.find(levelId);
    if (it != m_records.end()) return &it->second;
    return nullptr;
}

int SaveSystem::GetTotalStars() const {
    int total = 0;
    for (const auto& kv : m_records) {
        if (kv.second.completed) total += kv.second.stars;
    }
    return total;
}

int SaveSystem::GetCompletedCount() const {
    int cnt = 0;
    for (const auto& kv : m_records) {
        if (kv.second.completed) cnt++;
    }
    return cnt;
}

int SaveSystem::GetThreeStarCount() const {
    int cnt = 0;
    for (const auto& kv : m_records) {
        if (kv.second.completed && kv.second.stars >= 3) cnt++;
    }
    return cnt;
}

int SaveSystem::GetStarsForLevels(const std::vector<int>& lvls) const {
    int total = 0;
    for (int id : lvls) {
        if (const LevelRecord* r = GetRecord(id)) {
            total += r->stars;
        }
    }
    return total;
}

bool SaveSystem::HasSecret(int secretIdx) const {
    if (secretIdx < 0 || secretIdx >= 32) return false;
    return (m_secretsMask & (1u << secretIdx)) != 0;
}

bool SaveSystem::RecordSecret(int secretIdx) {
    if (secretIdx < 0 || secretIdx >= 32) return false;
    uint32_t bit = (1u << secretIdx);
    bool isNew = ((m_secretsMask & bit) == 0);
    m_secretsMask |= bit;
    Save();
    return isNew;
}

int SaveSystem::GetSecretsCount() const {
    int cnt = 0;
    uint32_t m = m_secretsMask;
    while (m) {
        cnt += (int)(m & 1u);
        m >>= 1;
    }
    return cnt;
}

bool SaveSystem::IsCharUnlocked(int charId) const {
    if (charId == 0) return true;
    if (charId < 0 || charId >= 8) return false;
    return (unlockedCharsMask & (1u << charId)) != 0;
}

void SaveSystem::UnlockChar(int charId) {
    if (charId < 0 || charId >= 8) return;
    unlockedCharsMask |= (1u << charId);
    Save();
}

void SaveSystem::UnlockAllChars() {
    unlockedCharsMask |= 0xFFu;
    magnetUnlocked = true;
    Save();
}

int SaveSystem::GetUnlockedCharsCount() const {
    int cnt = 0;
    uint32_t m = unlockedCharsMask | 0x01u;
    for (int i = 0; i < 8; ++i) {
        if (m & (1u << i)) cnt++;
    }
    return cnt;
}

bool SaveSystem::HasMission(int idx) const {
    if (idx < 0 || idx >= 32) return false;
    return (m_missionsMask & (1u << idx)) != 0;
}

bool SaveSystem::UnlockMission(int idx) {
    if (idx < 0 || idx >= 32) return false;
    uint32_t bit = (1u << idx);
    bool isNew = ((m_missionsMask & bit) == 0);
    if (isNew) {
        m_missionsMask |= bit;
        Save();
    }
    return isNew;
}

int SaveSystem::GetCompletedMissionsCount() const {
    int cnt = 0;
    uint32_t m = m_missionsMask;
    while (m) {
        cnt += (int)(m & 1u);
        m >>= 1;
    }
    return cnt;
}
