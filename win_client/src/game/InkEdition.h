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
    int bgIdx = 0;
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

struct InkBurstFx {
    float x = 0.0f;
    float y = 0.0f;
    float size = 56.0f;
    float angleDeg = 0.0f;
    float life = 0.24f;
    float maxLife = 0.24f;
    Color4 tint{ 1.0f, 1.0f, 1.0f, 1.0f };
};

struct InkBossHazardLine {
    bool active = false;
    bool lethal = false;
    float x1 = 0.0f;
    float y1 = 0.0f;
    float x2 = 0.0f;
    float y2 = 0.0f;
    float timer = 0.0f;
    float maxTimer = 0.7f;
};

struct InkBossPillar {
    bool active = false;
    bool lethal = false;
    float x = 0.0f;
    float halfW = 20.0f;
    float floorY = 5080.0f;
    float height = 300.0f;
    float timer = 0.0f;
    float maxTimer = 0.5f;
};

struct InkBossBlade {
    bool active = false;
    bool falling = false;
    bool parryable = false;
    bool reflected = false;
    int kind = 0; // 0=sky sword/bell, 1=ricochet iron-fan/coin disc, 2=tethered needle, 3=crescent wave, 4=radial blade, 5=wind crescent, 6=marching card, 7=arcing mortar bomb, 8=orbiting opera mask, 9=magician glove, 10=lotus seed, 11=petal boomerang, 12=pollen orb, 13=sea cannonball, 14=mecha fish/shark fin, 15=medusa wave ring, 16=electric eel
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float originX = 0.0f;
    float originY = 0.0f;
    float angleRad = 0.0f;
    float radius = 14.0f;
    float timer = 0.0f;
    float maxTimer = 1.0f;
    int rallyCount = 0;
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
        LaserTelegraph,
        LaserSweep,
        DiveTelegraph,
        DiveSlam,
        DiveStun,
        FanGustCast,
        FanRicochetCast,
        FanVaultArc,
        FanCycloneCast,
        WarpTelegraph,
        WebWeave,
        NeedleTelegraph,
        NeedleThrow,
        PillarCast,
        CocoonBurst,
        SwordRainCast,
        ComboTelegraph,
        ComboSlash,
        WaveCast,
        StarBurstTelegraph,
        StarBurstSlam,
        DiceParade,
        SlotRoulette,
        MagicianClap,
        JackpotFrenzy,
        SteamCharge,
        BoilerMortar,
        FurnaceVent,
        DrakeInferno,
        PlumeWhip,
        MaskCarousel,
        CurtainDrop,
        MarionetteFinale,
        LotusLunge,
        SeedBarrage,
        PetalBoomerang,
        ThornAwaken,
        VineRumble,
        CannonSalvo,
        SharkSkim,
        JawLaser,
        MedusaGaze,
        EelSwarm,
        Dying
    };

    bool active = false;
    int bossType = 0; // 0=Blood-Moon (904), 1=Shrine Archon (910), 2=Gale Fan-Master (928), 3=Ink Weaver (929), 4=Astral Shogun (930), 5=Dice-Fiend (931), 6=Iron-Drake Express (932), 7=Puppetmaster Opera (933), 8=Bloom Lotus (934), 9=Abyssal Galleon (935)
    int hp = 5;
    int maxHp = 5;
    float x = 0.0f;
    float y = 0.0f;
    float spawnX = 0.0f;
    float spawnY = 0.0f;
    float hoverBaseY = 4930.0f;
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
    float laserAngle = 1.5708f;
    float laserSweepStart = 0.0f;
    float laserSweepEnd = 0.0f;
    int summonCycle = 0;
    float killFlashTimer = 0.0f;
    float killHeroX = 0.0f;
    float killHeroY = 0.0f;
    bool twinActive = false;
    float twinX = 0.0f;
    float twinY = 0.0f;
    float twinVx = 0.0f;
    float twinVy = 0.0f;
    float twinStartX = 0.0f;
    float twinStartY = 0.0f;
    float twinTargetX = 0.0f;
    float twinTargetY = 0.0f;
    bool twinFacingRight = false;
    int comboStep = 0;
    int subWaveCount = 0;
    float subTimer = 0.0f;
    int pendingMove = 0;
    float contactGrace = 0.0f;
    float windPushVx = 0.0f;
    float warpMaxTimer = 0.56f;
    int rouletteFace = 1;
    int bossPhase = 0;
    float targetX = 0.0f;
    float targetY = 0.0f;
    float afterX[3]{};
    float afterY[3]{};
    float afterAlpha[3]{};
    InkShockwave waves[4]{};
    InkBossHazardLine lines[6]{};
    InkBossPillar pillars[6]{};
    InkBossBlade blades[10]{};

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
        laserAngle = 1.5708f;
        laserSweepStart = 0.0f;
        laserSweepEnd = 0.0f;
        summonCycle = 0;
        killFlashTimer = 0.0f;
        killHeroX = 0.0f;
        killHeroY = 0.0f;
        twinActive = false;
        twinX = spawnX;
        twinY = spawnY;
        twinVx = 0.0f;
        twinVy = 0.0f;
        twinStartX = spawnX;
        twinStartY = spawnY;
        twinTargetX = spawnX;
        twinTargetY = spawnY;
        twinFacingRight = false;
        comboStep = 0;
        subWaveCount = 0;
        subTimer = 0.0f;
        pendingMove = 0;
        contactGrace = 0.0f;
        windPushVx = 0.0f;
        warpMaxTimer = 0.56f;
        rouletteFace = 1;
        bossPhase = 0;
        targetX = spawnX;
        targetY = spawnY;
        for (int i = 0; i < 3; ++i) { afterX[i] = spawnX; afterY[i] = spawnY; afterAlpha[i] = 0.0f; }
        for (int i = 0; i < 4; ++i) waves[i] = InkShockwave{};
        for (int i = 0; i < 6; ++i) lines[i] = InkBossHazardLine{};
        for (int i = 0; i < 6; ++i) pillars[i] = InkBossPillar{};
        for (int i = 0; i < 10; ++i) blades[i] = InkBossBlade{};
    }

    void Clear() {
        active = false;
        bossType = 0;
        maxHp = 5;
        spawnX = 0.0f;
        spawnY = 0.0f;
        hoverBaseY = 4930.0f;
        arenaLeft = 4930.0f;
        arenaRight = 5510.0f;
        floorY = 5080.0f;
        ResetToSpawn();
    }
};

struct InkGameplayState {
    bool  active = false;
    int   mood = 0;            // 0=Dawn Celadon, 1=Dusk Vermilion, 2=Storm Night, 3=Blood-Moon Temple
    int   bgIdx = 0;           // 0..6 Nano Banana cyber-ink backdrop index
    int   dashCharges = 1;
    float dashTimer = 0.0f;
    float dashInvulnTimer = 0.0f;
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
    std::vector<InkBurstFx> bursts;
    bool stageCpActive = false;
    int stageCpUid = 0;
    float stageCpX = 0.0f;
    float stageCpY = 0.0f;
    bool stageCpSwitch = false;
    std::vector<int> stageCpCollectedUids;
    std::vector<int> stageCpActivatedUids;

    void ClearStageCheckpoint() {
        stageCpActive = false;
        stageCpUid = 0;
        stageCpX = 0.0f;
        stageCpY = 0.0f;
        stageCpSwitch = false;
        stageCpCollectedUids.clear();
        stageCpActivatedUids.clear();
    }

    void ResetCombatState() {
        dashCharges = 1;
        dashTimer = 0.0f;
        dashInvulnTimer = 0.0f;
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
        bursts.clear();
    }

    void ResetAll() {
        active = false;
        mood = 0;
        bgIdx = 0;
        dashDir = 1.0f;
        slashSwingFlip = false;
        boss.Clear();
        ClearStageCheckpoint();
        ResetCombatState();
    }
};

enum class InkHubAction {
    None = 0,
    StartStage,
    OpenEditor,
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
    bool EnterCustomStage(const LevelFileData& data, int mood, int bgIdx, const std::string& displayName,
                          World& world, bool allowAudio, bool juiceEnabled, bool hitstopEnabled);
    bool IsCustomPlaytest() const { return m_customPlaytest; }
    const std::string& GetCustomDisplayName() const { return m_customDisplayName; }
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

    void DrawHubContent(const World& world, const HgeFont& font, float uiAnimTimer, float baseW, float baseH) const;
    void DrawPlayingHud(const World& world, const HgeFont& font, float baseW) const;
    static void DrawMiniWandererBadge(float x, float y);

private:
    bool m_active = false;
    bool m_customPlaytest = false;
    std::string m_customDisplayName;
    int m_stageIndex = 0;
    int m_hubScroll = 0;
    std::string m_savePath;
    std::vector<InkStageDef> m_stages;
    std::vector<InkStageRecord> m_records;
};
