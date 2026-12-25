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
        TwinScissor,
        TwinPincer,
        TwinPlungeWave,
        TwinCrossArc,
        TwinAbsorb,
        TwinSoloGround,
        TwinSoloAerial,
        BeatThunder,
        BeatDash,
        BeatVolley,
        MirrorCloneDash,
        PrismOrbVolley,
        ResonantBarrier,
        KaleidoPlunge,
        Dying
    };

    bool active = false;
    int bossType = 0; // 0..11 + 12=Mirror-Blade Saint / 镜剑 (951)
    int hp = 5;
    int maxHp = 5;
    float delayedHp = 5.0f;
    float delayedHpHold = 0.0f;
    float introTimer = 0.0f;
    float introMaxTimer = 1.35f;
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
    float hitRecoilX = 0.0f;
    float hitRecoilY = 0.0f;
    float twinHitRecoilX = 0.0f;
    float twinHitRecoilY = 0.0f;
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
    int mainHp = 6;
    int mainMaxHp = 6;
    int twinHp = 6;
    int twinMaxHp = 6;
    float twinInvulnTimer = 0.0f;
    float twinHitFlashTimer = 0.0f;
    int twinBeatPhase = 0;
    bool mainLethal = false;
    bool twinLethal = false;
    float twinAfterX[3]{};
    float twinAfterY[3]{};
    float twinAfterAlpha[3]{};
    int comboStep = 0;
    int subWaveCount = 0;
    float subTimer = 0.0f;
    int pendingMove = 0;
    float contactGrace = 0.0f;
    float windPushVx = 0.0f;
    float warpMaxTimer = 0.56f;
    int rouletteFace = 1;
    int bossPhase = 0;
    float beatClock = 0.0f;
    int lastBeatIdx = -1;
    float beatPulse = 0.0f;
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
        hitRecoilX = 0.0f;
        hitRecoilY = 0.0f;
        twinHitRecoilX = 0.0f;
        twinHitRecoilY = 0.0f;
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
        mainHp = mainMaxHp;
        twinHp = twinMaxHp;
        twinInvulnTimer = 0.0f;
        twinHitFlashTimer = 0.0f;
        twinBeatPhase = 0;
        mainLethal = false;
        twinLethal = false;
        comboStep = 0;
        subWaveCount = 0;
        subTimer = 0.0f;
        pendingMove = 0;
        contactGrace = 0.0f;
        windPushVx = 0.0f;
        warpMaxTimer = 0.56f;
        rouletteFace = 1;
        bossPhase = 0;
        beatClock = 0.0f;
        lastBeatIdx = -1;
        beatPulse = 0.0f;
        targetX = spawnX;
        targetY = spawnY;
        for (int i = 0; i < 3; ++i) {
            afterX[i] = spawnX; afterY[i] = spawnY; afterAlpha[i] = 0.0f;
            twinAfterX[i] = spawnX; twinAfterY[i] = spawnY; twinAfterAlpha[i] = 0.0f;
        }
        if (bossType == 10) {
            mainMaxHp = 6;
            twinMaxHp = 6;
            mainHp = 6;
            twinHp = 6;
            maxHp = 12;
            hp = 12;
            x = arenaRight - 135.0f;
            y = floorY;
            facingRight = false;
            twinActive = true;
            twinX = arenaLeft + 150.0f;
            twinY = floorY - 154.0f;
            twinStartX = twinX;
            twinStartY = twinY;
            twinTargetX = twinX;
            twinTargetY = twinY;
            twinFacingRight = true;
        }
        for (int i = 0; i < 4; ++i) waves[i] = InkShockwave{};
        for (int i = 0; i < 6; ++i) lines[i] = InkBossHazardLine{};
        for (int i = 0; i < 6; ++i) pillars[i] = InkBossPillar{};
        for (int i = 0; i < 10; ++i) blades[i] = InkBossBlade{};
        delayedHp = (float)maxHp;
        delayedHpHold = 0.0f;
        introMaxTimer = 1.35f;
        introTimer = 1.35f;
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
    struct InkCleaveFx {
        float x = 0.0f;
        float y = 0.0f;
        float angleRad = 0.0f;
        float life = 0.0f;
        float maxLife = 0.15f;
        bool heavy = false;
    };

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
    float parryFlash = 0.0f;
    float zoomPulse = 0.0f;
    float zoomTarget = 0.0f;
    bool  queuedAttackPress = false;
    float queuedAttackAngle = 0.0f;
    bool  queuedAttackHasAngle = false;
    float slashBufferTimer = 0.0f;
    float bufferedSlashAngle = 0.0f;
    bool  bufferedSlashHasAngle = false;
    float dashBufferTimer = 0.0f;
    float recoilVx = 0.0f;
    float impactFrameTimer = 0.0f;
    float slashTimer = 0.0f;
    float slashDuration = 0.14f;
    float slashCooldown = 0.0f;
    float slashAngle = 0.0f;
    bool  slashSwingFlip = false;
    float skidTimer = 0.0f;
    float sheatheTimer = 0.0f;
    float fastFallT = 0.0f;
    float wallChargeT = 0.0f;
    float combatHeat = 0.0f;
    float combatIntensity = 0.0f;
    int   surfaceKind = 5;              // 0=Wood, 1=Wet, 2=Metal, 3=Ice, 4=Water, 5=Stone
    bool  bossRushActive = false;       // True during Cyber-Ink 13-Boss Pantheon Rush
    bool  bossPhase2CrackPlayed = false;
    InkBossState boss;
    std::vector<int> slashHitUids;
    std::vector<InkBurstFx> bursts;
    std::vector<InkCleaveFx> cleaves;
    bool stageCpActive = false;
    int stageCpUid = 0;
    float stageCpX = 0.0f;
    float stageCpY = 0.0f;
    bool stageCpSwitch = false;
    std::vector<int> stageCpCollectedUids;
    std::vector<int> stageCpActivatedUids;
    int   yinYangPhase = 0;             // 0 = Blue (Yang/Azure), 1 = Red (Yin/Crimson)
    bool  puzzleChannels[16]{};         // Active state of puzzle link channels 1..15
    bool  gravityInverted = false;      // Inside local Anti-Gravity Field (kGravityField = 945)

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
        parryFlash = 0.0f;
        zoomTarget = 0.0f;
        zoomPulse = 0.0f;
        queuedAttackPress = false;
        queuedAttackAngle = 0.0f;
        queuedAttackHasAngle = false;
        slashBufferTimer = 0.0f;
        bufferedSlashAngle = 0.0f;
        bufferedSlashHasAngle = false;
        dashBufferTimer = 0.0f;
        recoilVx = 0.0f;
        impactFrameTimer = 0.0f;
        slashTimer = 0.0f;
        slashCooldown = 0.0f;
        slashAngle = 0.0f;
        skidTimer = 0.0f;
        sheatheTimer = 0.0f;
        fastFallT = 0.0f;
        wallChargeT = 0.0f;
        combatHeat = 0.0f;
        combatIntensity = 0.0f;
        surfaceKind = 5;
        bossPhase2CrackPlayed = false;
        if (boss.active) boss.ResetToSpawn();
        slashHitUids.clear();
        bursts.clear();
        cleaves.clear();
        yinYangPhase = 0;
        for (int i = 0; i < 16; ++i) puzzleChannels[i] = false;
        gravityInverted = false;
    }

    void ResetAll() {
        active = false;
        mood = 0;
        bgIdx = 0;
        dashDir = 1.0f;
        slashSwingFlip = false;
        bossRushActive = false;
        boss.Clear();
        ClearStageCheckpoint();
        ResetCombatState();
    }
};

enum class InkHubAction {
    None = 0,
    StartStage,
    StartBossRush,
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
    bool StartBossRush(World& world, bool allowAudio, bool juiceEnabled, bool hitstopEnabled);
    bool AdvanceBossRush(World& world, bool allowAudio, bool juiceEnabled, bool hitstopEnabled, bool persistToDisk);
    void AbortBossRush();
    void TickBossRush(float dt, int deltaDeaths);
    bool IsBossRushActive() const { return m_bossRushActive; }
    bool IsBossRushFinished() const { return m_bossRushFinished; }
    bool WasBossRushNewBest() const { return m_bossRushWasNewBest; }
    int GetBossRushIndex() const { return m_bossRushIndex; }
    int GetBossRushCount() const { return (int)m_bossRushStages.size(); }
    float GetBossRushTime() const { return m_bossRushTime; }
    int GetBossRushDeaths() const { return m_bossRushDeaths; }
    bool IsBossRushCleared() const { return m_bossRushCleared; }
    float GetBossRushBestTime() const { return m_bossRushBestTime; }
    int GetBossRushBestDeaths() const { return m_bossRushBestDeaths; }
    bool IsBossRushNoDeath() const { return m_bossRushNoDeath; }
    const char* GetCurrentBossRushName(bool zh) const;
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

    void SetHubFilter(int filter);
    int GetHubFilter() const { return m_hubFilter; }
    int GetUiSkin() const { return m_uiSkin; }
    void SetUiSkin(int skinIdx, bool persist = true);
    std::vector<int> BuildFilteredIndices() const;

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
    int m_hubFilter = 0; // 0=ALL, 1=RUN (Parkour), 2=PUZZLE, 3=BOSS
    int m_uiSkin = 6;    // Default: Celeste (蔚蓝暮光), persisted in ink_save.cfg
    std::string m_savePath;
    std::vector<InkStageDef> m_stages;
    std::vector<InkStageRecord> m_records;
    // Cyber-Ink 13-Boss Pantheon Rush state & persistent record (saved in ink_save.cfg)
    bool m_bossRushActive = false;
    bool m_bossRushFinished = false;
    bool m_bossRushWasNewBest = false;
    int m_bossRushIndex = 0;
    float m_bossRushTime = 0.0f;
    int m_bossRushDeaths = 0;
    std::vector<int> m_bossRushStages;
    bool m_bossRushCleared = false;
    float m_bossRushBestTime = 0.0f;
    int m_bossRushBestDeaths = 999;
    bool m_bossRushNoDeath = false;
};
