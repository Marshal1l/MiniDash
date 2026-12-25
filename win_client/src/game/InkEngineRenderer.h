#pragma once
#include "game/GameRect.h"
#include "platform/win_platform.h"
#include <cstddef>
#include <vector>

struct InkBossState;
class HgeFont;

struct InkPointLightInfo {
    float wx = 0.0f;
    float wy = 0.0f;
    float radius = 140.0f;
    float intensity = 1.0f;
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    bool isHeroSelf = false;
};

struct InkWindImpulse {
    float wx = 0.0f;
    float wy = 0.0f;
    float dirX = 0.0f;     // directional push (-1..+1 or signed velocity)
    float radius = 85.0f;
    float strength = 1.0f;
};

struct InkFrameContext {
    bool heroAlive = false;
    float heroX = 0.0f;
    float heroY = 0.0f;
    float heroW = 16.0f;
    float heroH = 26.0f;
    float heroVx = 0.0f;
    float heroVy = 0.0f;
    bool heroFacingRight = true;
    bool heroDashing = false;
    bool heroSlashing = false;
    float heroSlashAngle = 0.0f;
    float heroSkidT = 0.0f;
    float heroSheatheT = 0.0f;
    float heroFastFallT = 0.0f;
    float heroWallChargeT = 0.0f;
    const InkBossState* boss = nullptr;
    int lightCount = 0;
    InkPointLightInfo lights[16]{};
    int windCount = 0;
    InkWindImpulse winds[8]{};
};

class InkEngineRenderer {
public:
    struct ExposedEdge {
        float fixedCoord = 0.0f;
        float a = 0.0f;
        float b = 0.0f;
        int seed = 0;
    };

    struct CliffTuft {
        float x = 0.0f;
        float y = 0.0f;
        float h = 10.0f;
        float lean = 0.0f;
        int kind = 0; // 0 = brush grass clump, 1 = slender bamboo shoot, 2 = cliffside plum branch
        int seed = 0;
        bool cut = false;
        float cutDir = 1.0f;
    };

    struct CliffCorner {
        float x = 0.0f;
        float y = 0.0f;
        int cornerType = 0; // 0=TL, 1=TR, 2=BL, 3=BR (convex outer corners)
        int seed = 0;
    };

    struct CliffFacet {
        float x0 = 0.0f, y0 = 0.0f;
        float x1 = 0.0f, y1 = 0.0f;
        float x2 = 0.0f, y2 = 0.0f;
        float x3 = 0.0f, y3 = 0.0f;
        bool isTriangle = false;
        int kind = 0; // 0=mineral celadon/slate wash, 1=warm ochre wash, 2=dry-ink ax-cut chisel stroke
        float alpha = 0.18f;
    };

    struct CliffVine {
        float x = 0.0f;
        float y = 0.0f;
        float len = 24.0f;
        int seed = 0;
    };

    struct CliffEave {
        float x1 = 0.0f;
        float y1 = 0.0f;
        float x2 = 0.0f;
        float y2 = 0.0f;
        int seed = 0;
    };

    struct TrailSample {
        float x = 0.0f;
        float y = 0.0f;
        float lifeRatio = 0.0f; // 0 (oldest) .. 1 (newest)
    };

    void Clear();
    void SetMood(int mood) { m_mood = (mood < 0) ? 0 : (mood > 13 ? 13 : mood); }
    int GetMood() const { return m_mood; }
    void SetFrameContext(const InkFrameContext& ctx) { m_ctx = ctx; m_lastHeroPose.valid = false; }
    void ClearFrameContext() { m_ctx = InkFrameContext{}; m_lastHeroPose.valid = false; }
    void SetCustomSprites(uint32_t boss2Tex, uint32_t turretTex, uint32_t portalTex, uint32_t burstTex) {
        m_boss2Tex = boss2Tex;
        m_turretTex = turretTex;
        m_portalTex = portalTex;
        m_burstTex = burstTex;
    }
    void SetEnhancedSprites(uint32_t slashArcTex, uint32_t lightHaloTex, uint32_t shockRingTex,
                            uint32_t lanternTex, uint32_t bellTex, uint32_t toriiExitTex) {
        m_slashArcTex = slashArcTex;
        m_lightHaloTex = lightHaloTex;
        m_shockRingTex = shockRingTex;
        m_lanternTex = lanternTex;
        m_bellTex = bellTex;
        m_toriiExitTex = toriiExitTex;
    }
    void SetBossAndMechSprites(uint32_t swordMask, uint32_t fanMask, uint32_t diceMask,
                               uint32_t twinsMask, uint32_t mirrorMask,
                               uint32_t pogoSawTex, uint32_t splitPrismTex,
                               uint32_t boostRingTex, uint32_t heroRoninTex) {
        m_swordMaskTex = swordMask;
        m_fanMaskTex = fanMask;
        m_diceMaskTex = diceMask;
        m_twinsMaskTex = twinsMask;
        m_mirrorMaskTex = mirrorMask;
        m_pogoSawTex = pogoSawTex;
        m_splitPrismTex = splitPrismTex;
        m_boostRingTex = boostRingTex;
        m_heroRoninTex = heroRoninTex;
    }
    void SetWave4Sprites(uint32_t spiderMaskTex, uint32_t shogunMaskTex, uint32_t operaMaskTex,
                         uint32_t lotusMaskTex, uint32_t drumMaskTex,
                         uint32_t pearlTex, uint32_t steleTex, uint32_t checkpointTex,
                         uint32_t droneTex, uint32_t dashCrystalTex, uint32_t cutLeafTex) {
        m_spiderMaskTex = spiderMaskTex;
        m_shogunMaskTex = shogunMaskTex;
        m_operaMaskTex = operaMaskTex;
        m_lotusMaskTex = lotusMaskTex;
        m_drumMaskTex = drumMaskTex;
        m_pearlTex = pearlTex;
        m_steleTex = steleTex;
        m_checkpointTex = checkpointTex;
        m_droneTex = droneTex;
        m_dashCrystalTex = dashCrystalTex;
        m_cutLeafTex = cutLeafTex;
    }
    void SetWave5Sprites(uint32_t archonMaskTex, uint32_t drakeMaskTex, uint32_t galleonMaskTex,
                         uint32_t heroDashTex, uint32_t heroAirTex, uint32_t heroWallTex) {
        m_archonMaskTex = archonMaskTex;
        m_drakeMaskTex = drakeMaskTex;
        m_galleonMaskTex = galleonMaskTex;
        m_heroDashTex = heroDashTex;
        m_heroAirTex = heroAirTex;
        m_heroWallTex = heroWallTex;
    }
    int CutFoliageInCircle(float wx, float wy, float radius, float dirX, float dirY);
    void ResetCutFoliage();
    void UpdateCutFoliageParticles(float dt);
    int GetCutFoliageCount() const { return m_cutFoliageCount; }
    void RebuildGeometry(const std::vector<GameRect>& rects);
    size_t GetMergedEdgeCount() const {
        return m_topEdges.size() + m_botEdges.size() + m_leftEdges.size() + m_rightEdges.size();
    }

    static bool IsStaticCliffRect(const GameRect& r);

    void DrawMidgroundScenery(float camX, float camY, float viewW, float viewH,
                              float globalTime, float lightningFlash) const;

    void DrawMidgroundArchitecture(float camX, float camY, float viewW, float viewH,
                                   float globalTime) const;

    void DrawMergedCliffs(const std::vector<GameRect>& rects,
                          float camX, float camY, float viewW, float viewH,
                          float globalTime) const;

    void DrawOccluderGeometry(const std::vector<GameRect>& rects,
                              float camX, float camY, float viewW, float viewH) const;

    int CollectReflectPlanes(const std::vector<GameRect>& rects,
                             float camX, float camY, float viewW, float viewH,
                             ShaderReflectPlane* outPlanes, int maxPlanes) const;

    void DrawPostAtmosphere(const std::vector<GameRect>& rects,
                            float camX, float camY, float viewW, float viewH,
                            float globalTime, float alpha) const;

    void DrawLivingEcology(float camX, float camY, float viewW, float viewH,
                           float globalTime, bool enabled) const;

    void DrawUnifiedPaperFinish(float viewW, float viewH, float globalTime) const;

    void DrawForegroundParallax(float camX, float camY, float viewW, float viewH,
                                float globalTime) const;

    void DrawEntity(const GameRect& r,
                    float camX, float camY, float viewW, float viewH,
                    float globalTime, float alpha, bool debugOverlay) const;
    void DrawInkParkourEntity(const GameRect& r, float sx, float sy, float w, float h,
                              float cx, float cy, float rawCamX, float rawCamY,
                              float globalTime, float a, bool debugOverlay) const;

    void DrawInkHero(float hcx, float hcy, float heroW, float heroH, float sizeMul,
                     float squashX, float squashY, bool facingRight, bool onSurface,
                     bool onCeilVis, bool onWallVis, int lastWallNormal,
                     float vx, float vy, float airAngleDeg, float saltoRemaining, float saltoSpinDir,
                     float invulnTimer, bool teleporting, bool levelComplete, float completeTimer,
                     const float scarfX[7], const float scarfY[7], bool scarfInit,
                     float camX, float camY, float globalTime,
                     bool dashReady = true, bool isDashing = false,
                     bool isSlashing = false, float slashAngleRad = 0.0f) const;

    void DrawInkTrail(const TrailSample* pts, int count, float camX, float camY) const;
    void DrawInkSlash(float heroCX, float heroCY, float angleRad, bool swingFlip,
                      float progress, float camX, float camY) const;
    void DrawInkImpactCleave(float wx, float wy, float angleRad, float progress,
                             bool heavy, float camX, float camY) const;
    void DrawInkProjectile(float px, float py, float vx, float vy, float radius,
                           float globalTime, float camX, float camY, bool reflected = false) const;
    void DrawInkBoss(const InkBossState& boss, float globalTime, float camX, float camY) const;
    void DrawInkBossPost(const InkBossState& boss, float globalTime, float camX, float camY) const;
    void DrawDynamicRimHighlights(float camX, float camY, float globalTime) const;
    void DrawInkBossKillFlash(const InkBossState& boss, float camX, float camY, float viewW, float viewH) const;
    void DrawInkWipeTransition(float progress01, float viewW, float viewH,
                               float focusScreenX = -1.0f, float focusScreenY = -1.0f) const;
    void DrawInkBossIntroCard(const InkBossState& boss, float baseW, float baseH, const HgeFont& font) const;
    void DrawInkBurst(float x, float y, float size, float angleDeg, float alpha,
                      const Color4& tint, float camX, float camY) const;

private:
    struct StaticTerrainChunk {
        float minX = 0.0f;
        float maxX = 0.0f;
        float minY = 0.0f;
        float maxY = 0.0f;
        std::vector<PrebakedQuad> opaqueQuads;
        std::vector<PrebakedQuad> addQuads;
    };

    struct AnimCircuitNode {
        float x = 0.0f;
        float y = 0.0f;
        float len = 0.0f;
        float elbow = 0.0f;
        float phase = 0.0f;
        float alpha = 1.0f;
    };

    struct HeroRoninPose {
        bool valid = false;
        uint32_t activeTex = 0;
        int poseKind = 0; // 0=grounded/ronin, 1=dash, 2=wall, 3=air
        float hcx = 0.0f;
        float hcy = 0.0f;
        float sxMag = 1.0f;
        float syMag = 1.0f;
        float fDir = 1.0f;
        float ySign = 1.0f;
        float bodyAngDeg = 0.0f;
        float alpha = 1.0f;
        float vx = 0.0f;
        float vy = 0.0f;
        bool spentAir = false;
        bool isDashing = false;
        bool isSlashing = false;
        float skidT = 0.0f;
        float sheatheT = 0.0f;
        float fastFallT = 0.0f;
        float wallChargeT = 0.0f;
    };

    struct CutLeafParticle {
        float x = 0.0f;
        float y = 0.0f;
        float vx = 0.0f;
        float vy = 0.0f;
        float rotDeg = 0.0f;
        float rotSpd = 0.0f;
        float size = 7.0f;
        float life = 0.0f;
        float maxLife = 0.85f;
        float flutterPhase = 0.0f;
        int kind = 0; // 0 = grass blade, 1 = bamboo leaf, 2 = plum petal
    };

    int m_mood = 0; // 0=Dawn..9=CrystalCavern, 10=BambooMist, 11=SunkenShrine, 12=VolcanicForge, 13=AstralObservatory
    uint32_t m_boss2Tex = 0;
    uint32_t m_turretTex = 0;
    uint32_t m_portalTex = 0;
    uint32_t m_burstTex = 0;
    uint32_t m_slashArcTex = 0;
    uint32_t m_lightHaloTex = 0;
    uint32_t m_shockRingTex = 0;
    uint32_t m_lanternTex = 0;
    uint32_t m_bellTex = 0;
    uint32_t m_toriiExitTex = 0;
    uint32_t m_swordMaskTex = 0;
    uint32_t m_fanMaskTex = 0;
    uint32_t m_diceMaskTex = 0;
    uint32_t m_twinsMaskTex = 0;
    uint32_t m_mirrorMaskTex = 0;
    uint32_t m_pogoSawTex = 0;
    uint32_t m_splitPrismTex = 0;
    uint32_t m_boostRingTex = 0;
    uint32_t m_heroRoninTex = 0;
    uint32_t m_spiderMaskTex = 0;
    uint32_t m_shogunMaskTex = 0;
    uint32_t m_operaMaskTex = 0;
    uint32_t m_lotusMaskTex = 0;
    uint32_t m_drumMaskTex = 0;
    uint32_t m_pearlTex = 0;
    uint32_t m_steleTex = 0;
    uint32_t m_checkpointTex = 0;
    uint32_t m_droneTex = 0;
    uint32_t m_dashCrystalTex = 0;
    uint32_t m_cutLeafTex = 0;
    uint32_t m_archonMaskTex = 0;
    uint32_t m_drakeMaskTex = 0;
    uint32_t m_galleonMaskTex = 0;
    uint32_t m_heroDashTex = 0;
    uint32_t m_heroAirTex = 0;
    uint32_t m_heroWallTex = 0;
    mutable HeroRoninPose m_lastHeroPose{};
    mutable uint32_t m_grainTex = 0;
    std::vector<size_t> m_staticSolidIndices;
    std::vector<ExposedEdge> m_topEdges;
    std::vector<ExposedEdge> m_botEdges;
    std::vector<ExposedEdge> m_leftEdges;
    std::vector<ExposedEdge> m_rightEdges;
    std::vector<CliffTuft> m_tufts;
    std::vector<CutLeafParticle> m_cutLeaves;
    int m_cutFoliageCount = 0;
    std::vector<CliffCorner> m_corners;
    std::vector<CliffFacet> m_facets;
    std::vector<CliffVine> m_vines;
    std::vector<CliffEave> m_eaves;
    mutable int m_bakedMood = -1;
    mutable bool m_bakedDirty = true;
    mutable std::vector<StaticTerrainChunk> m_terrainChunks;
    mutable std::vector<AnimCircuitNode> m_animCircuits;
    InkFrameContext m_ctx;
    void RebuildStaticTerrainCache(const std::vector<GameRect>& rects) const;
    bool FindFloorBelow(float wx, float footY, float maxDist, float& outFloorY, float* outEdgeA = nullptr, float* outEdgeB = nullptr) const;
    bool ComputeRimLight(float wx, float wy, bool skipHeroSelf, float& outDirX, float& outDirY, Color4& outCol, float& outStrength) const;
};
