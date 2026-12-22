#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct LevelRecord {
    bool completed = false;
    int stars = 0;        // 1..3 = green stars, 4 = GOLD (Golden Gamepad)
    float bestTime = 0.0f;
    int bestMushrooms = 0;
};

class SaveSystem {
public:
    bool Load(const std::string& path = "minidash_save.cfg");
    bool Save() const;

    void RecordCompletion(int levelId, int stars, float clearTime, int mushrooms);
    bool UpgradeRecordToGold(int levelId);
    const LevelRecord* GetRecord(int levelId) const;
    int GetTotalStars() const;
    int GetCompletedCount() const;
    int GetThreeStarCount() const;
    int GetGoldCount() const;
    int GetStarsForLevels(const std::vector<int>& lvls) const;
    int GetGoldForLevels(const std::vector<int>& lvls) const;

    // 32 Secret Items (tid=99, index 0..31)
    bool HasSecret(int secretIdx) const;
    bool RecordSecret(int secretIdx);
    int GetSecretsCount() const;
    uint32_t GetSecretsMask() const { return m_secretsMask; }

    // 8 Playable Characters (0=MiniDash, 1=Demon, 2=Jario, 3=Slicker, 4=Superstar, 5=Stickman, 6=Zombie, 7=PossibleGuy)
    bool IsCharUnlocked(int charId) const;
    void UnlockChar(int charId);
    void UnlockAllChars();
    int GetUnlockedCharsCount() const;

    // 18 Official Missions / Achievements (bitmask 0..17)
    bool HasMission(int idx) const;
    bool UnlockMission(int idx);
    int GetCompletedMissionsCount() const;
    uint32_t GetMissionsMask() const { return m_missionsMask; }

    // Definitive Edition: World Rush Speedrun Best Times (key e.g. "world1_c", "world3_h", "bonus6_c")
    bool RecordRushCompletion(const std::string& rushKey, float totalTime);
    float GetRushBestTime(const std::string& rushKey) const;

    bool sfxEnabled = true;
    bool musicEnabled = true;
    float sfxVolume = 0.85f;
    float musicVolume = 0.50f;
    bool fullscreen = false;
    bool widescreen = false;
    bool showFps = false;
    bool ghostEnabled = true;
    bool fxJuiceEnabled = true;
    std::string fontPreset = "nunito";
    float fontScale = 1.0f;
    int fontEffect = 1; // 0=OFF, 1=SHADOW, 2=THIN, 3=BOLD
    std::string language = "en"; // "en" or "zh"

    int selectedCharacter = 0;
    uint32_t unlockedCharsMask = 0x01u; // Char 0 unlocked by default
    int totalMushrooms = 20;            // Currency bank (starter + earned in levels)
    int lifetimeMushrooms = 0;
    int shieldCount = 3;
    int slowMoCount = 3;
    bool magnetUnlocked = false;
    bool magnetEnabled = false;
    int totalShieldUses = 0;
    int totalDeaths = 0;
    int totalJumps = 0;
    int totalBalloons = 0;
    int totalPortals = 0;
    int totalFireDeaths = 0;
    int totalElectricDeaths = 0;
    int fastClearCount = 0;
    bool miniGameCleared = false;

private:
    std::string m_path = "minidash_save.cfg";
    std::unordered_map<int, LevelRecord> m_records;
    std::unordered_map<std::string, float> m_rushBestTimes;
    uint32_t m_secretsMask = 0;
    uint32_t m_missionsMask = 0;
};
