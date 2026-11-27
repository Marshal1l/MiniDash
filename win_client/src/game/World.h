#pragma once
#include "engine/LevelData.h"
#include "engine/SpriteAtlas.h"
#include "engine/HgeFont.h"
#include "engine/AudioSystem.h"
#include "game/GameRect.h"
#include <string>
#include <vector>

struct Particle {
    float x = 0, y = 0, vx = 0, vy = 0;
    float life = 0, maxLife = 0.4f;
    float scale = 0.5f;
    std::string sprite;
    bool gravity = false;
};

struct Projectile {
    float x = 0, y = 0;
    float prevX = 0, prevY = 0;
    float vx = 0, vy = 0;
    float radius = 7.0f;
    float life = 5.0f;
    bool isRocket = false;
    std::string sprite;
};

struct LaserBeam {
    float x1 = 0, y1 = 0;
    float x2 = 0, y2 = 0;
    bool active = false;   // lethal beam
    bool warning = false;  // thin telegraph line
};

class World {
public:
    bool Init(const std::string& assetsRoot);
    void Shutdown();
    bool LoadLevel(int levelIndex);
    bool LoadNextValidLevel(int dir);
    void RestartLevel();

    void Update(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld);
    void Draw(bool debugOverlay);

    int GetCurrentLevel() const { return m_levelIndex; }
    int GetDeaths() const { return m_deaths; }
    int GetCollected() const { return m_collected; }
    int GetTotalCollectibles() const { return m_totalCollectibles; }
    float GetLevelTime() const { return m_levelTime; }
    float GetStarTime3() const { return m_starTime3; }
    float GetStarTime2() const { return m_starTime2; }
    float GetStarTime1() const { return m_starTime1; }
    int ComputeEarnedStars() const;

    // Secret Item notifications & inspection
    int PopNewlyFoundSecret();
    float GetSecretToastTimer() const { return m_secretToastTimer; }
    const std::string& GetSecretToastSprite() const { return m_secretToastSprite; }
    bool GetFirstSecretInfo(int& outIdx, std::string& outSprite, float& outX, float& outY) const;
    int CountPortalsByType(int typeId) const;
    int CountByMech(MechType m) const;
    int CountValidPortalPairs() const;
    void GetBonus3ToggleStats(int& outTotal420, int& outAnim420, int& outSolid420, int& outSolid421) const;

    bool IsLevelComplete() const { return m_levelComplete; }
    float GetCompleteTimer() const { return m_completeTimer; }
    float GetHeroX() const { return m_hero.CenterX(); }
    float GetHeroY() const { return m_hero.CenterY(); }
    bool IsHeroOnGround() const { return m_hero.onGround; }
    bool IsHeroOnCeiling() const { return m_hero.onCeiling; }
    bool IsHeroOnWall() const { return m_hero.onWallFrames > 0 && !m_hero.onGround && !m_hero.onCeiling; }
    bool IsHeroDead() const { return m_hero.dead; }
    bool IsHeroInWater() const { return m_hero.inWater; }
    bool IsHeroInSand() const { return m_hero.inSand; }
    bool IsHeroMini() const { return m_hero.isMini; }
    bool IsMiniGame() const { return m_isMiniGame; }
    size_t GetProjectileCount() const { return m_projectiles.size(); }
    size_t GetLaserCount() const { return m_lasers.size(); }
    void ClearLevelComplete() { m_levelComplete = false; m_completeTimer = 0.0f; }

    const HgeFont& GetFont() const { return m_font; }
    SpriteAtlasManager& GetAtlases() { return m_atlases; }
    AudioSystem& GetAudio() { return m_audio; }

private:
    void ApplyInitialTrackPositions();
    void ApplyMiniGameOverrides();
    void StepFixed(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld);
    void UpdateMechanics(float dt);
    void UpdateProjectiles(float dt);
    void UpdateHeroPhysics(float dt, bool moveLeft, bool moveRight, bool jumpPressed, bool jumpHeld);
    void ResolveCollisions(float dt, bool moveLeft, bool moveRight, bool jumpHeld);
    void KillHero(const char* sfxName = "death1");
    void SetHeroMini(bool mini);
    void SpawnBurst(float x, float y, int count, bool isBlood);
    void CastLaserRay(float ox, float oy, float dx, float dy, float maxDist, float& outX, float& outY) const;
    bool SegmentHitsBox(float x1, float y1, float x2, float y2,
                        float bx1, float by1, float bx2, float by2) const;

    std::string m_assetsRoot;
    SpriteAtlasManager m_atlases;
    HgeFont m_font;
    AudioSystem m_audio;
    Texture m_bgTex{};
    float m_portalCooldown = 0.0f;
    float m_physAccum = 0.0f;
    float m_renderAlpha = 1.0f;
    bool m_queuedJumpPress = false;
    float m_heroPrevX1 = 0.0f;
    float m_heroPrevY1 = 0.0f;
    float m_globalTime = 0.0f;
    int m_standingRectIdx = -1;
    int m_ceilingRectIdx = -1;
    int m_wallRectIdx = -1;
    bool m_switchActivated = false;
    bool m_prevInUfoBeam = false;

    int m_pendingSecretIdx = -1;
    float m_secretToastTimer = 0.0f;
    std::string m_secretToastSprite;

    std::vector<Particle> m_particles;
    std::vector<Projectile> m_projectiles;
    std::vector<LaserBeam> m_lasers;

    int m_levelIndex = 1;
    std::vector<GameRect> m_rects;
    GameRect m_hero;

    float m_camX = 0.0f;
    float m_camY = 0.0f;
    float m_worldBottom = 6000.0f;

    float m_starTime3 = 12.0f;
    float m_starTime2 = 20.0f;
    float m_starTime1 = 30.0f;

    int m_deaths = 0;
    int m_collected = 0;
    int m_totalCollectibles = 0;
    float m_levelTime = 0.0f;
    bool m_levelComplete = false;
    float m_completeTimer = 0.0f;
    float m_heroAnimTimer = 0.0f;
    bool m_isMiniGame = false;
    float m_miniGameMaxX = 0.0f;
    float m_miniGameBannerY = -50.0f;
    float m_miniGameVictoryBlend = 0.0f;
    bool m_miniGameVictory = false;
    float m_miniGameAngle = 0.0f;
};
