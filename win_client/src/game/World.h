#pragma once
#include "engine/LevelData.h"
#include "engine/SpriteAtlas.h"
#include "engine/HgeFont.h"
#include "engine/AudioSystem.h"
#include "game/GameRect.h"
#include "game/InkEdition.h"
#include "game/InkEngineRenderer.h"
#include "game/WaterSurfaceSim.h"
#include "game/InkRenderLabPanel.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

struct WorldTuning {
    float gameSpeed = 1.0f;       // 0.25 .. 2.00 (default 1.00)
    int   airJumps = 1;           // 0, 1 (default), 2, 3, 5, 99 (INF)
    float runSpeedMul = 1.0f;     // 0.50 .. 2.00 (default 1.00)
    float jumpPowerMul = 1.0f;    // 0.60 .. 1.80 (default 1.00)
    float gravityMul = 1.0f;      // 0.25 .. 2.00 (default 1.00)
    bool  invincible = false;     // Hazard/crush immunity + pitfall rescue bounce
    bool  noCooldown = false;     // Instant hero special cooldown = 0
    int   sizeOverride = 0;       // 0=AUTO, 1=MINI, 2=NORMAL, 3=GIANT
    bool  mirrorControls = false; // Swap Left <-> Right
    bool  infPowerups = false;    // Free [E] Shield & [F] Slow-Mo
    bool  showTelemetry = false;  // Live POS/VEL/JMP/STATE HUD readout
    int   bgOverride = -1;        // -1=AUTO, 0..68 = ThemeCatalog bg index
    int   themeOverride = -1;     // -1=AUTO, 0..9  = ThemeCatalog theme index
    int   bgmOverride = -1;       // -1=AUTO, 0..8  = ThemeCatalog bgm index
    int   weatherOverride = -1;   // -1=AUTO, 0=LEAVES, 1=DUST, 2=STARS, 3=OFF, 4=STORM, 5=HEAT, 6=INK POETIC

    void ResetDefaults() { *this = WorldTuning{}; }
    bool HasGameplayModifiers() const {
        return std::fabs(gameSpeed - 1.0f) > 0.001f ||
               airJumps != 1 ||
               std::fabs(runSpeedMul - 1.0f) > 0.001f ||
               std::fabs(jumpPowerMul - 1.0f) > 0.001f ||
               std::fabs(gravityMul - 1.0f) > 0.001f ||
               invincible || noCooldown || sizeOverride != 0 ||
               mirrorControls || infPowerups;
    }
    int CountModified() const {
        int c = 0;
        if (std::fabs(gameSpeed - 1.0f) > 0.001f) c++;
        if (airJumps != 1) c++;
        if (std::fabs(runSpeedMul - 1.0f) > 0.001f) c++;
        if (std::fabs(jumpPowerMul - 1.0f) > 0.001f) c++;
        if (std::fabs(gravityMul - 1.0f) > 0.001f) c++;
        if (invincible) c++;
        if (noCooldown) c++;
        if (sizeOverride != 0) c++;
        if (mirrorControls) c++;
        if (infPowerups) c++;
        if (showTelemetry) c++;
        if (bgOverride >= 0) c++;
        if (themeOverride >= 0) c++;
        if (bgmOverride >= 0) c++;
        if (weatherOverride >= 0) c++;
        return c;
    }
};

struct Particle {
    float x = 0, y = 0, vx = 0, vy = 0;
    float life = 0, maxLife = 0.4f;
    float scale = 0.5f;
    float angleDeg = 0.0f;
    float angularVel = 0.0f;
    std::string sprite;
    std::string animPrefix;
    int animCount = 0;
    float animFps = 24.0f;
    float animFrame = 0.0f;
    bool gravity = false;
    bool fadeOut = true;
    bool additive = false;
    Color4 tint{ 1.0f, 1.0f, 1.0f, 1.0f };
};

struct WeatherParticle {
    float x = 0, y = 0, vx = 0, vy = 0;
    float scale = 0.4f;
    float angleDeg = 0.0f;
    float angularVel = 0.0f;
    float life = 0.0f;
    float animFrame = 0.0f;
    std::string sprite;
    bool isBird = false;
    bool flipX = false;
    uint8_t kind = 0; // 0=sprite, 1=rainStreak, 2=rainSplash, 3=heatEmber, 4=sakuraPetal, 5=bambooLeaf, 6=inkDrizzle
    float len = 16.0f;
    Color4 color{ 1.0f, 1.0f, 1.0f, 1.0f };
};

struct Projectile {
    float x = 0, y = 0;
    float prevX = 0, prevY = 0;
    float vx = 0, vy = 0;
    float speed = 280.0f;
    float turnRate = 0.0f;     // >0 for homing World 2 rockets (tid=207, 0x1a0=1.0 -> 2.0 rad/s)
    float radius = 7.0f;
    float splashRadius = 18.0f; // Exact Die() splash radius (0x234: 18/18/21/71)
    float life = 3.0f;
    bool isRocket = false;
    bool isBonusRocket = false;
    bool reflected = false;
    float portalCooldown = 0.0f;
    std::string sprite;
};

struct LaserBeam {
    float x1 = 0, y1 = 0;
    float x2 = 0, y2 = 0;
    bool active = false;        // live beam
    bool warning = false;       // thin telegraph line
    bool puzzleOptical = false; // steady cyan-gold puzzle light beam (non-lethal, interactive!)
};

struct GhostFrame {
    float t = 0.0f;
    float x = 0.0f;
    float y = 0.0f;
    float angleDeg = 0.0f;
    uint8_t charId = 0;
    uint8_t animId = 0;
    uint8_t animFrame = 0;
    uint8_t flags = 0; // bit0=facingRight, bit1=isMini, bit2=onCeiling, bit3=onWall, bit4=inAir, bit5=inCannon, bit6=isGiant
};

struct Afterimage {
    float x = 0.0f, y = 0.0f;
    float sx = 0.5f, sy = 0.5f;
    float angleDeg = 0.0f;
    float life = 0.0f, maxLife = 0.22f;
    std::string sprite;
    Color4 tint{ 0.5f, 0.9f, 1.0f, 0.55f };
    bool additive = true;
};

struct DeathMarker {
    float x = 0.0f, y = 0.0f;
    int deathKind = 1;
};

struct InkMark {
    float x = 0.0f, y = 0.0f;
    float vx = 0.0f, vy = 0.0f;
    float w = 8.0f, h = 8.0f;
    float angleDeg = 0.0f;
    float life = 0.0f, maxLife = 1.0f;
    float growT = 0.15f;
    uint8_t kind = 0; // 0=landBlot, 1=wallStreak, 2=dashBrush, 3=deathBloom, 4=cinnabarDrop
    Color4 color{ 0.09f, 0.09f, 0.08f, 0.88f };
};

class World {
public:
    bool Init(const std::string& assetsRoot);
    void Shutdown();
    bool LoadLevel(int levelIndex);
    bool LoadLevelFromData(const LevelFileData& data, int worldThemeLevelIndex, bool isCustomLevel = false);
    void RestartLevel(bool clearStageCheckpoint = true);

    void Update(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld,
                bool specialPressed = false, bool attackPressed = false,
                float attackAngleRad = 0.0f, bool attackHasAngle = false,
                float peekX = 0.0f, float peekY = 0.0f);
    void Draw(bool debugOverlay);

    // Character & Powerup controls (0=MiniDash, 1=Demon, 2=Jario, 3=Slicker, 4=Superstar, 5=Stickman, 6=Zombie, 7=PossibleGuy)
    void SetCharacter(int charId);
    int GetCharacter() const { return m_selectedCharacter; }
    static const char* GetCharacterName(int charId);
    static const char* GetCharacterAbilityDesc(int charId);
    bool ActivateShield();
    bool ActivateTimeSlow();
    void SetMagnetEnabled(bool enabled) { m_magnetEnabled = enabled; }
    bool IsMagnetEnabled() const { return m_magnetEnabled; }
    bool HasActiveShield() const { return m_hero.hasShield; }
    bool IsTimeSlowActive() const { return m_timeSlowTimer > 0.0f; }
    float GetTimeSlowRemaining() const { return m_timeSlowTimer; }
    float GetSpecialCooldown() const { return m_hero.specialCooldown; }
    float GetSpecialMaxCooldown() const { return m_hero.specialMaxCooldown; }
    bool PopShieldConsumedFlag() { bool f = m_shieldConsumedFlag; m_shieldConsumedFlag = false; return f; }
    int PopJumpsDelta() { int n = m_deltaJumps; m_deltaJumps = 0; return n; }
    int PopBalloonsDelta() { int n = m_deltaBalloons; m_deltaBalloons = 0; return n; }
    int PopPortalsDelta() { int n = m_deltaPortals; m_deltaPortals = 0; return n; }
    int PopFireDeathsDelta() { int n = m_deltaFireDeaths; m_deltaFireDeaths = 0; return n; }
    int PopElectricDeathsDelta() { int n = m_deltaElectricDeaths; m_deltaElectricDeaths = 0; return n; }
    Color4 GetBgTint() const { return m_bgTint; }
    bool IsMiniGameVictory() const { return m_miniGameVictory; }

    int GetCurrentLevel() const { return m_levelIndex; }
    int GetDeaths() const { return m_deaths; }
    int GetCollected() const { return m_collected; }
    int GetTotalCollectibles() const { return m_totalCollectibles; }
    float GetLevelTime() const { return m_levelTime; }
    float GetStarTimeGold() const { return m_starTimeGold; }
    float GetStarTime3() const { return m_starTime3; }
    float GetStarTime2() const { return m_starTime2; }
    float GetStarTime1() const { return m_starTime1; }
    int ComputeEarnedStars() const; // 1..3 = green stars, 4 = GOLD (Golden Gamepad / PERFECT TIME!!)

    // Secret Item notifications & inspection
    int PopNewlyFoundSecret();
    float GetSecretToastTimer() const { return m_secretToastTimer; }
    const std::string& GetSecretToastSprite() const { return m_secretToastSprite; }
    bool GetFirstSecretInfo(int& outIdx, std::string& outSprite, float& outX, float& outY) const;
    int CountPortalsByType(int typeId) const;
    int CountByMech(MechType m) const;
    int CountByKind(RectKind k) const;
    int CountValidPortalPairs() const;
    int CountSolidByType(int typeId) const;
    bool GetFirstRectCenterByType(int typeId, float& outX, float& outY) const;
    bool HasExitDoor() const;
    const std::vector<GameRect>& GetRects() const { return m_rects; }
    void GetBonus3ToggleStats(int& outTotal420, int& outAnim420, int& outSolid420, int& outSolid421) const;
    bool GetFirstRectColorByType(int typeId, Color4& outCol) const;
    bool AreRectsSortedByLayer() const;
    int CountHiddenAlphaZero() const;

    bool IsLevelComplete() const { return m_levelComplete; }
    float GetCompleteTimer() const { return m_completeTimer; }
    float GetHeroX() const { return m_hero.CenterX(); }
    float GetHeroY() const { return m_hero.CenterY(); }
    float GetHeroVx() const { return m_hero.vx; }
    float GetHeroVy() const { return m_hero.vy; }
    float GetHeroWidth() const { return m_hero.Width(); }
    float GetHeroHeight() const { return m_hero.Height(); }
    int GetHeroJumpsRemaining() const { return m_hero.jumpsRemaining; }
    int GetHeroAnimId() const { return m_hero.heroAnimId; }
    bool IsHeroOnGround() const { return m_hero.onGround; }
    bool IsHeroOnCeiling() const { return m_hero.onCeiling; }
    bool IsHeroOnWall() const { return m_hero.onWallJumpSubsteps > 0 && !m_hero.onGround && !m_hero.onCeiling; }
    void DebugSetHeroMini(bool mini) { SetHeroMini(mini); }
    void DebugSetHeroSize(int sizeState) { SetHeroSize(sizeState); }
    void DebugTriggerBalloonBounce();
    void DebugTeleportHero(float cx, float cy);
    void DebugSnapCameraToHero();
    void DebugTriggerHitstop(float sec) { m_hitstopTimer = sec; }
    void DebugKillHero() { KillHero("death1", 1); }
    bool GetFirstMovingRollerState(float& outX, float& outY, int& outDirX, int& outDirY, float& outBaseX, float& outBaseY) const;
    bool GetRectCenterByUid(int uid, float& outX, float& outY) const;
    float GetMaxLinearTrackOutOfBounds() const;
    bool IsHeroInCannonFlight() const { return m_hero.cannonFlightRectIdx >= 0; }
    bool CanQuickSwitchHero() const {
        return !m_isMiniGame && !m_levelComplete && !m_hero.dead &&
               m_hero.inCannonRectIdx < 0 && m_hero.cannonFlightRectIdx < 0 &&
               m_hero.inUfoRectIdx < 0 && m_hero.inBubbleRectIdx < 0 && !m_hero.teleporting;
    }
    bool IsHeroDead() const { return m_hero.dead; }
    bool IsHeroInWater() const { return m_hero.inWater; }
    bool IsHeroInSand() const { return m_hero.inSand; }
    bool IsHeroMini() const { return m_hero.sizeState < 0; }
    bool IsHeroGiant() const { return m_hero.sizeState > 0; }
    int GetHeroSizeState() const { return m_hero.sizeState; }
    bool IsMiniGame() const { return m_isMiniGame; }
    bool IsCustomLevel() const { return m_isCustomLevel; }
    bool IsSwitchActivated() const { return m_switchActivated; }
    int CountActiveBreakBricks() const;
    uint8_t GetLastGhostFlags() const { return m_currentRunGhost.empty() ? 0 : m_currentRunGhost.back().flags; }
    size_t GetProjectileCount() const { return m_projectiles.size(); }
    size_t CountReflectedProjectiles() const;
    bool GetFirstProjectilePos(float& outX, float& outY) const {
        if (m_projectiles.empty()) return false;
        outX = m_projectiles[0].x;
        outY = m_projectiles[0].y;
        return true;
    }
    size_t GetLaserCount() const { return m_lasers.size(); }
    void ClearLevelComplete() { m_levelComplete = false; m_completeTimer = 0.0f; }

    // Definitive Edition: Speedrun PB Ghost Replay, Visual Juice & Practice Checkpoints
    void SetGhostEnabled(bool enabled) { m_ghostEnabled = enabled; }
    bool IsGhostEnabled() const { return m_ghostEnabled; }
    bool HasPbGhost() const { return !m_pbGhost.empty(); }
    float GetPbGhostTime() const { return m_pbGhostTime; }
    size_t GetCurrentGhostFrames() const { return m_currentRunGhost.size(); }
    bool SaveCurrentRunAsGhost(float clearTime, const std::string& customPath = "") const;
    bool LoadPbGhost(int levelIndex, const std::string& customPath = "");
    static bool HasSavedGhostFile(int levelIndex);

    void SetJuiceEnabled(bool enabled) { m_juiceEnabled = enabled; }
    bool IsJuiceEnabled() const { return m_juiceEnabled; }
    struct FontPresetOption {
        std::string id;
        std::string label;
        std::string ttfPath;
        std::string systemFamily;
        bool pixelCrisp = false;
        bool isClassic = false;
    };
    void RefreshFontPresets();
    const std::vector<FontPresetOption>& GetFontPresets() const { return m_fontPresets; }
    void ApplyFontConfig(const std::string& presetId, float userScale, int effectMode);
    bool ImportCustomFontFile(const std::string& srcPath, std::string& outPresetId);
    void SetHitstopEnabled(bool enabled) { m_hitstopEnabled = enabled; }
    void SetShaderVfxConfig(bool enabled, float bloom, int retroFilter, int darkLight, float distortion, float audioReactive = 0.80f);
    void SetInkEngineStage(bool enabled);
    bool IsInkEngineStage() const { return m_ink.active; }
    void SetInkStageMood(int mood);
    int GetInkMood() const { return m_ink.mood; }
    void SetInkStageBgIdx(int idx);
    int GetInkBgIdx() const { return m_ink.bgIdx; }
    int GetInkDashCharges() const { return m_ink.dashCharges; }
    bool IsInkDashing() const { return m_ink.dashTimer > 0.0f; }
    bool IsInkDashActive() const { return m_ink.dashTimer > 0.0f; }
    bool IsInkDashInvuln() const { return m_ink.active && (m_ink.dashTimer > 0.0f || m_ink.dashInvulnTimer > 0.0f); }
    bool IsInkSlashing() const { return m_ink.slashTimer > 0.0f; }
    bool HasActiveInkSlash() const { return m_ink.slashTimer > 0.0f; }
    float GetInkSlashAngle() const { return m_ink.slashAngle; }
    float GetInkSlashCooldown() const { return m_ink.slashCooldown; }
    float GetCamPunchMag() const { return std::hypot(m_camPunchX, m_camPunchY); }
    float GetCamLookAheadX() const { return m_camLookAheadX; }
    float GetCamPeekX() const { return m_camPeekX; }
    float GetCamPeekY() const { return m_camPeekY; }
    float GetInkWipeProgress() const {
        if (m_inkWipeTimer <= 0.0f || m_inkWipeDuration <= 0.001f) return 0.0f;
        return std::max(0.0f, std::min(1.0f, 1.0f - (m_inkWipeTimer / m_inkWipeDuration)));
    }
    int GetCutFoliageCount() const { return m_inkRenderer.GetCutFoliageCount(); }
    const InkGameplayState& GetInkState() const { return m_ink; }
    void SetInkArtStyle(int style) { m_inkRenderLabSettings.artStyleMode = std::max(0, std::min(4, style)); }
    int GetInkArtStyle() const { return m_inkRenderLabSettings.artStyleMode; }
    void TriggerDirectionalPunch(float dirX, float dirY, float strength);
    void SpawnInkCleave(float wx, float wy, float angleRad, bool heavy);
    int GetInkYinYangPhase() const { return m_ink.yinYangPhase; }
    bool IsInkPuzzleChannelOn(int ch) const { return (ch >= 1 && ch < 16) ? m_ink.puzzleChannels[ch] : false; }
    bool IsInkGravityInverted() const { return m_ink.active && m_ink.gravityInverted; }
    float GetInkBossBeatClock() const { return m_ink.boss.beatClock; }
    float GetInkBossBeatPulse() const { return m_ink.boss.beatPulse; }
    int CountActiveInkEnemies() const;
    int CountInkEnemiesByType(int tid) const;
    int CountActiveByType(int typeId) const;
    bool IsInkBossActive() const { return m_ink.boss.active; }
    int GetInkBossType() const { return m_ink.boss.bossType; }
    int GetInkBossHp() const { return m_ink.boss.hp; }
    int GetInkBossMaxHp() const { return m_ink.boss.maxHp; }
    int GetInkBossMainHp() const { return m_ink.boss.mainHp; }
    int GetInkBossMainMaxHp() const { return m_ink.boss.mainMaxHp; }
    int GetInkBossTwinHp() const { return m_ink.boss.twinHp; }
    int GetInkBossTwinMaxHp() const { return m_ink.boss.twinMaxHp; }
    float GetInkBossX() const { return m_ink.boss.x; }
    float GetInkBossY() const { return m_ink.boss.y; }
    int GetInkBossState() const { return (int)m_ink.boss.state; }
    int CountActiveInkShockwaves() const;
    int CountActiveInkBossHazards() const;
    float GetInkKillFlashTimer() const { return m_ink.boss.killFlashTimer; }
    float GetInkCombatIntensity() const { return m_ink.combatIntensity; }
    void DebugSetInkBossHp(int hp);
    void DebugForceInkBossAttack(int attackIdx);
    void SpawnInkBurstFx(float x, float y, float size, const Color4& tint);
    bool IsInkWashMode() const { return m_ink.active || (m_vfxEnabled && m_vfxRetro == 8); }
    const Texture& GetInkCyberBg(int idx) const;
    const Texture& GetInkSprite(int idx) const;
    const Texture& GetInkEnhancedSprite(int idx) const;
    const Texture& GetInkMaterialTex(int idx) const;
    const Texture& GetInkExtraMaterialTex(int idx) const;
    const Texture& GetInkBossMechSprite(int idx) const;
    const Texture& GetInkWave4Sprite(int idx) const;
    const Texture& GetInkWave5Sprite(int idx) const;
    void EnsureInkCyberTexturesLoaded();
    WaterSurfaceSim& GetWaterSim() { return m_waterSim; }
    const WaterSurfaceSim& GetWaterSim() const { return m_waterSim; }
    void SetInkRenderLab(const RenderLabSettings& s) { m_inkRenderLabSettings = s; }
    const RenderLabSettings& GetInkRenderLab() const { return m_inkRenderLabSettings; }
    int GetInkSurfaceKind() const { return m_ink.surfaceKind; }
    void SetInkBossRushActive(bool active) { m_ink.bossRushActive = active; }
    size_t GetInkMergedEdgeCount() const { return m_inkRenderer.GetMergedEdgeCount(); }
    bool GetFirstRectCenterByKind(RectKind k, float& outX, float& outY) const;
    size_t GetInkMarkCount() const { return m_inkMarks.size(); }
    void DebugSetAudioReactiveLevels(float bass, float mid, float high);
    void DebugClearAudioReactiveLevels();
    int GetLastFrameLightCount() const { return m_lastLightCount; }
    size_t GetLightPropCount() const { return m_lightPropIndices.size(); }
    float GetAudioBassLevel() const { return m_audioBassSmooth; }
    void DebugTriggerShockwave(float strength = 1.0f);
    void DebugTriggerLightning();
    float GetCamX() const { return m_camX; }
    float GetCamY() const { return m_camY; }
    float GetCameraCenterY() const { return m_camY + (WinPlatform::GetBaseVirtualHeight() / GetEffectiveZoom()) * 0.5f; }
    float GetShakeTimer() const { return m_shakeTimer; }
    float GetLightningFlash() const { return m_lightningFlash; }
    int GetEffectiveWeatherMode() const;
    size_t GetWeatherParticleCount() const { return m_weather.size(); }
    size_t GetAfterimageCount() const { return m_afterimages.size(); }
    size_t GetDeathMarkerCount() const { return m_deathMarkers.size(); }

    bool PlaceCheckpoint();
    void ClearCheckpoint();
    bool HasCheckpoint() const { return m_cpActive; }
    bool UsedPracticeCheckpoint() const { return m_usedPracticeCheckpoint; }

    // Real-Time Debug & Gameplay Tuning Control Panel
    const WorldTuning& GetTuning() const { return m_tuning; }
    void SetTuning(const WorldTuning& t);
    void ResetTuning();
    bool UsedTuningModifiers() const { return m_usedTuningModifiers; }
    int GetMaxAirJumps() const { return (m_tuning.airJumps >= 99) ? 99 : std::max(0, m_tuning.airJumps); }
    void SetCameraZoom(float zoom, bool instant = false);
    float GetCameraZoom() const { return m_cameraZoom; }
    float GetEffectiveZoom() const {
        float inkWide = m_ink.active ? 0.86f : 1.0f;
        float dashZoom = m_ink.active ? (1.0f - m_ink.zoomPulse) : 1.0f;
        return std::max(0.38f, std::min(1.26f, m_displayZoom * inkWide * dashZoom));
    }
    bool IsHeroInUfo() const { return m_hero.inUfoRectIdx >= 0; }
    bool IsHeroHiddenInUfo() const;
    float GetActiveUfoDrift() const;
    int GetEffectiveBgId() const { return m_bgId; }
    int GetEffectiveThemeIdx() const { return (m_tuning.themeOverride >= 0) ? m_tuning.themeOverride : m_levelBaseThemeIdx; }
    int GetActiveSkinThemeIdx() const { return (m_tuning.themeOverride >= 0) ? m_tuning.themeOverride : (m_levelSkinEnabled ? m_levelBaseThemeIdx : -1); }
    int CountSkinnedRects() const;
    std::string GetFirstSolidSkinSprite() const;

    const HgeFont& GetFont() const { return m_font; }
    SpriteAtlasManager& GetAtlases() { return m_atlases; }
    AudioSystem& GetAudio() { return m_audio; }

private:
    void ApplyInitialTrackPositions();
    void ApplyMiniGameOverrides();
    void ApplyVisualOverrides();
    void RebuildBuckets();
    void DepenetrateHeroFromSolids(bool avoidHazards);
    void ApplyCharacterStats();
    void PerformCharacterSpecial();
    void StepFixed(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld,
                   bool specialPressed, bool attackPressed, float attackAngleRad, bool attackHasAngle);
    void UpdateMechanics(float dt);
    void UpdateProjectiles(float dt);
    void UpdateHeroPhysics(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld,
                           bool specialPressed, bool attackPressed, float attackAngleRad, bool attackHasAngle);
    void UpdateInkSlash(float dt, bool attackPressed, float attackAngleRad, bool attackHasAngle);
    void InitInkBossFromRects();
    void UpdateInkBoss(float dt);
    void StartInkBossMove(int attackIdx, bool clearHazards);
    bool DamageInkBoss(float hitX, float hitY, bool fromParry, int targetTwin = 0);
    void UpdateInkCombatIntensity(float dt);
    void ResolveCollisions(float dt, bool moveLeft, bool moveRight, bool jumpHeld);
    void UpdateHeroAnimation(float dt);
    void UpdateWeather(float dt);
    void KillHero(const char* sfxName = "death1", int deathKind = 1);
    void SetHeroMini(bool mini, bool silent = false);
    void SetHeroSize(int sizeState, bool silent = false);
    void GetHeroDimsForSize(int sizeState, float& outW, float& outH) const;
    void SpawnBurst(float x, float y, int count, bool isBlood);
    void SpawnAnimatedFx(float x, float y, const char* prefix, int count, float fps, float scale = 0.5f, float life = 0.35f, bool additive = false);
    void SpawnBrickDebris(const GameRect& r);
    void TriggerShake(float mag, float duration);
    void UpdateCamPunchSpring(float dt);
    void UpdateSpatialAudioState();
    void SpawnDirectionalInkSparks(float wx, float wy, float dirX, float dirY, int count, bool golden);
    void TriggerHitFlash(const Color4& col, float duration);
    void TriggerShockwave(float wx, float wy, float strength, float duration, const Color4& tint);
    void TriggerLightning();
    void TriggerSquash(float sx, float sy);
    void SpawnHeroAfterimage(const Color4& tint, bool additive = true);
    void SpawnInkJumpSplash(float x, float y, float dirX);
    void SpawnInkLandBlot(float x, float y, bool isGiant);
    void SpawnInkWallStreak(float x, float y, int wallNormal);
    void SpawnInkDashBrush(float x, float y, float vx, float vy);
    void SpawnInkDeathBloom(float x, float y);
    void UpdateHeroScarf(float dt);
    void DrawHeroScarf(float drawCamX, float drawCamY);
    std::string ResolveHeroSpriteName(int charId, int animId, int animFrame, bool onSurface, bool onWall,
                                      bool inBubble, bool mushJoy, float jarioFloat, float vy, int flyVar) const;
    void RecordGhostSample();
    void DrawGhost(float drawCamX, float drawCamY);
    void CastLaserRay(float ox, float oy, float dx, float dy, float maxDist, float& outX, float& outY) const;
    void TracePuzzleLaser(float ox, float oy, float dx, float dy, float maxDist, bool firing, bool warning, bool puzzleOptical = false);
    void ResolveInkPuzzleChannels();
    void TriggerResonanceBellRing(GameRect& r);
    bool SegmentHitsBox(float x1, float y1, float x2, float y2,
                        float bx1, float by1, float bx2, float by2) const;

    std::string m_assetsRoot;
    SpriteAtlasManager m_atlases;
    HgeFont m_font;
    AudioSystem m_audio;
    Texture m_bgTex{};
    Texture m_inkCyberBgs[20]{};
    Texture m_inkSprites[4]{};
    Texture m_inkEnhancedSprites[6]{};
    Texture m_inkMaterialTexs[3]{};
    Texture m_inkExtraMaterialTexs[2]{};
    Texture m_inkBossMechSprites[9]{};
    Texture m_inkWave4Sprites[11]{};
    Texture m_inkWave5Sprites[6]{};
    bool m_inkCyberBgsLoaded = false;
    int m_bgId = 10;
    Color4 m_bgTint{ 1.0f, 1.0f, 1.0f, 1.0f };
    int m_levelBgId = 10;
    Color4 m_levelBgTint{ 1.0f, 1.0f, 1.0f, 1.0f };
    int m_levelBaseThemeIdx = 0;
    bool m_levelSkinEnabled = false;
    int m_lastEffectiveWeather = -1;
    float m_portalCooldown = 0.0f;
    float m_physAccum = 0.0f;
    float m_physTime = 0.0f;      // Dedicated deterministic 360Hz substep clock for orbits/pendulums
    float m_renderAlpha = 1.0f;
    bool m_queuedJumpPress = false;
    bool m_queuedSpecialPress = false;
    float m_heroPrevX1 = 0.0f;
    float m_heroPrevY1 = 0.0f;
    float m_globalTime = 0.0f;
    float m_shakeTimer = 0.0f;
    float m_shakeMag = 0.0f;
    float m_camPunchX = 0.0f;
    float m_camPunchY = 0.0f;
    float m_camPunchVx = 0.0f;
    float m_camPunchVy = 0.0f;
    float m_camLookAheadX = 0.0f;
    float m_camBossFocusX = 0.0f;
    float m_camBossFocusY = 0.0f;
    float m_camPeekX = 0.0f;
    float m_camPeekY = 0.0f;
    float m_inkWipeTimer = 0.0f;
    float m_inkWipeDuration = 0.22f;
    bool  m_inkWipeRespawned = false;
    float m_inkDeathFocusX = 0.0f;
    float m_inkDeathFocusY = 0.0f;
    float m_hitFlashTimer = 0.0f;
    float m_hitFlashMax = 0.12f;
    Color4 m_hitFlashColor{ 1.0f, 0.18f, 0.12f, 0.28f };
    bool  m_vfxEnabled = true;
    float m_vfxBloom = 0.55f;
    int   m_vfxRetro = 0;
    int   m_vfxDarkLight = 0;
    float m_vfxDistortion = 1.0f;
    float m_vfxAudioReactive = 0.80f;
    float m_audioBassSmooth = 0.0f;
    float m_audioMidSmooth = 0.0f;
    float m_audioHighSmooth = 0.0f;
    bool  m_audioDebugOverride = false;
    float m_audioDbgBass = 0.0f;
    float m_audioDbgMid = 0.0f;
    float m_audioDbgHigh = 0.0f;
    int   m_lastLightCount = 0;
    float m_slowMoBlend = 0.0f;
    float m_shockTimer = 0.0f;
    float m_shockMax = 0.45f;
    float m_shockStrength = 0.0f;
    float m_shockWorldX = 0.0f;
    float m_shockWorldY = 0.0f;
    Color4 m_shockTint{ 0.30f, 0.92f, 1.0f, 1.0f };
    int m_selectedCharacter = 0;  // 0..7
    bool m_magnetEnabled = false;
    float m_timeSlowTimer = 0.0f;
    bool m_shieldConsumedFlag = false;
    float m_shieldPixX = 0.0f, m_shieldPixY = 0.0f;
    bool m_shieldPixFacingRight = true;
    float m_timePixX = 0.0f, m_timePixY = 0.0f;
    bool m_timePixFacingRight = true;
    float m_runDustTimer = 0.0f;
    float m_waterBubbleTimer = 0.0f;
    float m_ufoSmokeTimer = 0.0f;
    int m_deltaJumps = 0;
    int m_deltaBalloons = 0;
    int m_deltaPortals = 0;
    int m_deltaFireDeaths = 0;
    int m_deltaElectricDeaths = 0;
    float m_weatherSpawnTimer = 0.0f;
    float m_birdSpawnTimer = 4.0f;
    struct LightningSeg { float x1, y1, x2, y2; };
    std::vector<LightningSeg> m_lightningBolt;
    float m_lightningCooldown = 2.6f;
    float m_lightningFlash = 0.0f;
    float m_lightningFlashTimer = 0.0f;
    float m_thunderDelayTimer = 0.0f;
    int m_standingRectIdx = -1;
    int m_ceilingRectIdx = -1;
    int m_wallRectIdx = -1;
    bool m_switchActivated = false;
    bool m_prevInUfoBeam = false;

    int m_pendingSecretIdx = -1;
    float m_secretToastTimer = 0.0f;
    std::string m_secretToastSprite;

    std::vector<Particle> m_particles;
    std::vector<WeatherParticle> m_weather;
    std::vector<Projectile> m_projectiles;
    std::vector<LaserBeam> m_lasers;

    // Pre-built category buckets rebuilt on LoadLevel (skips static Decor during 360Hz substeps!)
    std::vector<size_t> m_solidIndices;
    std::vector<size_t> m_dynamicSolidIndices;
    struct SolidSpatialGrid {
        static constexpr float kCellSize = 128.0f;
        int minCx = 0, minCy = 0, cols = 0, rows = 0;
        std::vector<std::vector<size_t>> cells;
        void Clear() { minCx = minCy = cols = rows = 0; cells.clear(); }
    } m_staticSolidGrid;
    mutable std::vector<size_t> m_solidQueryBuf;
    mutable std::vector<uint32_t> m_solidQueryStamp;
    mutable uint32_t m_solidQueryTick = 0;
    void QuerySolidsInBox(float x1, float y1, float x2, float y2, std::vector<size_t>& out) const;
    std::vector<size_t> m_mechIndices;
    std::vector<size_t> m_triggerIndices;
    std::vector<size_t> m_waterSandIndices;
    std::vector<size_t> m_parentedIndices;
    std::vector<size_t> m_lightPropIndices;

    int m_levelIndex = 1;
    std::vector<GameRect> m_rects;
    GameRect m_hero;

    float m_camX = 0.0f;
    float m_camY = 0.0f;
    float m_cameraZoom = 0.70f;   // Target official zoom (0.40 .. 1.26, default 0.70 = 100%)
    float m_displayZoom = 0.70f;  // Smoothly interpolated active render zoom
    float m_worldTop = 0.0f;
    float m_worldBottom = 6000.0f;
    float m_rawSpawnX = 5000.0f;
    float m_rawSpawnY = 5000.0f;

    float m_starTimeGold = 8.5f;
    float m_starTime3 = 12.0f;
    float m_starTime2 = 20.0f;
    float m_starTime1 = 30.0f;

    int m_deaths = 0;
    int m_collected = 0;
    int m_totalCollectibles = 0;
    float m_levelTime = 0.0f;
    bool m_levelComplete = false;
    float m_completeTimer = 0.0f;
    bool m_isMiniGame = false;
    bool m_isCustomLevel = false;
    float m_miniGameMaxX = 0.0f;
    float m_miniGameBannerY = -50.0f;
    float m_miniGameVictoryBlend = 0.0f;
    bool m_miniGameVictory = false;
    float m_miniGameAngle = 0.0f;

    // Definitive Edition: Speedrun PB Ghost Replay
    bool m_ghostEnabled = true;
    std::vector<GhostFrame> m_currentRunGhost;
    std::vector<GhostFrame> m_pbGhost;
    float m_pbGhostTime = 0.0f;
    float m_ghostSampleAccum = 0.0f;

    // Definitive Edition: Dynamic Game Feel & Juice (visual-only squash/stretch, afterimages, hitstop, death markers)
    bool m_juiceEnabled = true;
    std::vector<FontPresetOption> m_fontPresets;
    bool m_hitstopEnabled = true;
    float m_hitstopTimer = 0.0f;
    float m_squashX = 1.0f;
    float m_squashY = 1.0f;
    float m_afterimageTimer = 0.0f;
    std::vector<Afterimage> m_afterimages;
    std::vector<DeathMarker> m_deathMarkers;
    std::vector<InkMark> m_inkMarks;
    float m_inkWallTimer = 0.0f;
    float m_inkRunTimer = 0.0f;
    InkGameplayState m_ink;
    float m_prevEffectiveZoom = 0.70f;
    InkEngineRenderer m_inkRenderer;
    WaterSurfaceSim m_waterSim;
    RenderLabSettings m_inkRenderLabSettings{};
    float m_scarfX[7]{};
    float m_scarfY[7]{};
    bool m_scarfInit = false;

    // Definitive Edition: Practice Mode Checkpoints (includes mechanic/switch/brick/track snapshot)
    struct RectCpState {
        bool active = true;
        bool visible = true;
        bool isSolid = false;
        bool buttonPressed = false;
        bool mechOn = true;
        bool triggered = false;
        float mechTimer = 0.0f;
        float moveTimerX = 0.0f;
        float pauseTimerX = 0.0f;
        float moveTimerY = 0.0f;
        float pauseTimerY = 0.0f;
        float orbitTime = 0.0f;
        int curMoveDirX = 0;
        int curMoveDirY = 0;
        float baseX1 = 0.0f, baseY1 = 0.0f;
        float rawX1 = 0.0f, rawY1 = 0.0f, rawX2 = 0.0f, rawY2 = 0.0f;
        float param1 = 0.0f;
        float crumbleTimer = -1.0f;
        float respawnTimer = 0.0f;
        float vx = 0.0f;
        float vy = 0.0f;
    };
    bool m_cpActive = false;
    bool m_usedPracticeCheckpoint = false;
    float m_cpX = 0.0f;
    float m_cpY = 0.0f;
    int m_cpSizeState = 0;
    float m_cpGravDir = 1.0f;
    bool m_cpFacingRight = true;
    bool m_cpSwitchActivated = false;
    int m_cpYinYangPhase = 0;
    float m_cpPhysTime = 0.0f;
    std::vector<RectCpState> m_cpRectStates;

    int m_overlapSizePortalIdx = -1;
    float m_sizePortalCooldown = 0.0f;

    WorldTuning m_tuning;
    bool m_usedTuningModifiers = false;
};
