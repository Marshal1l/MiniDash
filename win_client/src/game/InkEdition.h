#pragma once
#include "game/InkStageBuilder.h"
#include "platform/win_platform.h"
#include <string>
#include <vector>

class World;
class HgeFont;
class AudioSystem;

struct InkStageDef {
    int stageId = 0;
    int mood = 0;
    const char* nameEn = "";
    const char* nameZh = "";
    const char* tagEn = "";
    const char* tagZh = "";
    float goldTime = 12.0f;
    float star3Time = 18.0f;
    float star2Time = 28.0f;
};

struct InkStageRecord {
    bool cleared = false;
    float bestTime = 0.0f;
    int bestStars = 0;
    bool noDeath = false;
    bool allPearls = false;
    int bestPearls = 0;
};

struct InkShockwave {
    bool active = false;
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float life = 0.0f;
    float maxLife = 1.6f;
};

struct InkBossState {
    enum PhaseState {
        Idle = 0,
        IaiTelegraph,
        IaiDash,
        OrbTelegraph,
        OrbFire,
        LeapRise,
        LeapTelegraph,
        LeapSlam,
        Recover,
        Stagger,
        Dying
    };

    bool active = false;
    int hp = 5;
    int maxHp = 5;
    float x = 0.0f;
    float y = 0.0f;
    float spawnX = 0.0f;
    float spawnY = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    bool facingRight = false;
    float arenaLeft = 4930.0f;
    float arenaRight = 5510.0f;
    float floorY = 5080.0f;
    PhaseState state = Idle;
    float stateTimer = 0.0f;
    float invulnTimer = 0.0f;
    float hitFlashTimer = 0.0f;
    int attackIndex = 0;
    int orbsRemaining = 0;
    float orbShotTimer = 0.0f;
    float iaiStartX = 0.0f;
    float iaiTargetX = 0.0f;
    float leapTargetX = 0.0f;
    float killFlashTimer = 0.0f;
    float killHeroX = 0.0f;
    float killHeroY = 0.0f;
    InkShockwave waves[4]{};

    void ResetToSpawn() {
        hp = maxHp;
        x = spawnX;
        y = spawnY;
        vx = 0.0f;
        vy = 0.0f;
        facingRight = false;
        state = Idle;
        stateTimer = 0.95f;
        invulnTimer = 0.0f;
        hitFlashTimer = 0.0f;
        attackIndex = 0;
        orbsRemaining = 0;
        orbShotTimer = 0.0f;
        iaiStartX = spawnX;
        iaiTargetX = spawnX;
        leapTargetX = spawnX;
        killFlashTimer = 0.0f;
        killHeroX = 0.0f;
        killHeroY = 0.0f;
        for (int i = 0; i < 4; ++i) waves[i] = InkShockwave{};
    }

    void Clear() {
        active = false;
        spawnX = 0.0f;
        spawnY = 0.0f;
        arenaLeft = 4930.0f;
        arenaRight = 5510.0f;
        floorY = 5080.0f;
        ResetToSpawn();
    }
};

struct InkGameplayState {
    bool  active = false;
    int   mood = 0;            // 0=Dawn Celadon, 1=Dusk Vermilion, 2=Storm Night, 3=Blood-Moon Temple
    int   dashCharges = 1;
    float dashTimer = 0.0f;
    float dashCooldown = 0.0f;
    float dashDir = 1.0f;
    float dashTrailTimer = 0.0f;
    float dashFlash = 0.0f;
    float zoomPulse = 0.0f;
    float zoomTarget = 0.0f;
    bool  queuedAttackPress = false;
    float queuedAttackAngle = 0.0f;
    bool  queuedAttackHasAngle = false;
    float slashTimer = 0.0f;
    float slashDuration = 0.14f;
    float slashCooldown = 0.0f;
    float slashAngle = 0.0f;
    bool  slashSwingFlip = false;
    float combatHeat = 0.0f;
    float combatIntensity = 0.0f;
    InkBossState boss;
    std::vector<int> slashHitUids;

    void ResetCombatState() {
        dashCharges = 1;
        dashTimer = 0.0f;
        dashCooldown = 0.0f;
        dashTrailTimer = 0.0f;
        dashFlash = 0.0f;
        zoomTarget = 0.0f;
        zoomPulse = 0.0f;
        queuedAttackPress = false;
        queuedAttackAngle = 0.0f;
        queuedAttackHasAngle = false;
        slashTimer = 0.0f;
        slashCooldown = 0.0f;
        slashAngle = 0.0f;
        combatHeat = 0.0f;
        combatIntensity = 0.0f;
        if (boss.active) boss.ResetToSpawn();
        slashHitUids.clear();
    }

    void ResetAll() {
        active = false;
        mood = 0;
        dashDir = 1.0f;
        slashSwingFlip = false;
        boss.Clear();
        ResetCombatState();
    }
};

enum class InkHubAction {
    None = 0,
    StartStage,
    GoLauncher,
    OpenTuning,
    OpenJukebox
};

class InkEditionSession {
public:
    void Init(const std::string& savePath = "");
    bool LoadSave(const std::string& path);
    bool Save(const std::string& path = "") const;
    const InkStageRecord* GetRecord(int stageIdx) const;
    bool IsActive() const { return m_active; }
    int GetStageIndex() const { return m_stageIndex; }
    int GetStageCount() const { return (int)m_stages.size(); }
    int GetClearedCount() const;
    bool HasNextStage() const { return m_stageIndex + 1 < (int)m_stages.size(); }

    bool EnterStage(int stageIdx, World& world, bool allowAudio, bool juiceEnabled, bool hitstopEnabled);
    void Exit(World& world);
    void RecordClear(float clearTime, int earnedStars, int deaths,
                     int collectedPearls, int totalPearls,
                     bool isUnranked, bool persistToDisk,
                     float& outPrevBestTime, bool& outWasNewBest);

    const char* ResolveBgmTrack(const World& world) const;
    bool IsLightHudSurface(const World& world) const;

    void PollPlayingInput(const World& world, float mx, float my, bool mouseInHudBtn,
                          bool left, bool right, const GamepadState& gp,
                          bool& outDashPressed, bool& outAttackPressed,
                          float& outAttackAngleRad, bool& outAttackHasAngle) const;

    InkHubAction UpdateHub(float mx, float my, bool clicked, bool allowHover, float wheel,
                           const GamepadState& gp, AudioSystem& audio, int& outStageToStart);

    void DrawHubContent(const HgeFont& font, float uiAnimTimer, float baseW, float baseH) const;
    void DrawPlayingHud(const World& world, const HgeFont& font, float baseW) const;
    static void DrawMiniWandererBadge(float x, float y);

private:
    bool m_active = false;
    int m_stageIndex = 0;
    std::string m_savePath;
    std::vector<InkStageDef> m_stages;
    std::vector<InkStageRecord> m_records;
};
