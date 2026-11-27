#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct LevelRecord {
    bool completed = false;
    int stars = 0;        // 1..3
    float bestTime = 0.0f;
    int bestMushrooms = 0;
};

class SaveSystem {
public:
    bool Load(const std::string& path = "minidash_save.cfg");
    bool Save() const;

    void RecordCompletion(int levelId, int stars, float clearTime, int mushrooms);
    const LevelRecord* GetRecord(int levelId) const;
    int GetTotalStars() const;
    int GetCompletedCount() const;
    int GetStarsForLevels(const std::vector<int>& lvls) const;

    // 32 Secret Items (tid=99, index 0..31)
    bool HasSecret(int secretIdx) const;
    bool RecordSecret(int secretIdx);
    int GetSecretsCount() const;
    uint32_t GetSecretsMask() const { return m_secretsMask; }

    bool sfxEnabled = true;
    bool musicEnabled = true;
    bool fullscreen = false;
    bool showFps = false;

private:
    std::string m_path = "minidash_save.cfg";
    std::unordered_map<int, LevelRecord> m_records;
    uint32_t m_secretsMask = 0;
};
