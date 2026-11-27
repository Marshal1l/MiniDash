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
        if (std::sscanf(line, "sfx=%d", &iv) == 1) {
            sfxEnabled = (iv != 0);
        } else if (std::sscanf(line, "music=%d", &iv) == 1) {
            musicEnabled = (iv != 0);
        } else if (std::sscanf(line, "fullscreen=%d", &iv) == 1) {
            fullscreen = (iv != 0);
        } else if (std::sscanf(line, "show_fps=%d", &iv) == 1) {
            showFps = (iv != 0);
        } else if (std::sscanf(line, "secrets=%x", &uv) == 1) {
            m_secretsMask = (uint32_t)uv;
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
    std::fprintf(f, "fullscreen=%d\n", fullscreen ? 1 : 0);
    std::fprintf(f, "show_fps=%d\n", showFps ? 1 : 0);
    std::fprintf(f, "secrets=%08x\n", (unsigned int)m_secretsMask);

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
