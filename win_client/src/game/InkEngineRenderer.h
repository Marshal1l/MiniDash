#pragma once
#include "game/GameRect.h"
#include <cstddef>
#include <vector>

struct InkBossState;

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
        int kind = 0; // 0 = brush grass clump, 1 = slender bamboo shoot
        int seed = 0;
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
    void SetMood(int mood) { m_mood = (mood < 0) ? 0 : (mood > 9 ? 9 : mood); }
    int GetMood() const { return m_mood; }
    void SetCustomSprites(uint32_t boss2Tex, uint32_t turretTex, uint32_t portalTex, uint32_t burstTex) {
        m_boss2Tex = boss2Tex;
        m_turretTex = turretTex;
        m_portalTex = portalTex;
        m_burstTex = burstTex;
    }
    void RebuildGeometry(const std::vector<GameRect>& rects);
    size_t GetMergedEdgeCount() const {
        return m_topEdges.size() + m_botEdges.size() + m_leftEdges.size() + m_rightEdges.size();
    }

    static bool IsStaticCliffRect(const GameRect& r);

    void DrawMidgroundScenery(float camX, float camY, float viewW, float viewH,
                              float globalTime, float lightningFlash) const;

    void DrawMergedCliffs(const std::vector<GameRect>& rects,
                          float camX, float camY, float viewW, float viewH,
                          float globalTime) const;

    void DrawPostAtmosphere(const std::vector<GameRect>& rects,
                            float camX, float camY, float viewW, float viewH,
                            float globalTime, float alpha) const;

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
    void DrawInkProjectile(float px, float py, float vx, float vy, float radius,
                           float globalTime, float camX, float camY, bool reflected = false) const;
    void DrawInkBoss(const InkBossState& boss, float globalTime, float camX, float camY) const;
    void DrawInkBossPost(const InkBossState& boss, float globalTime, float camX, float camY) const;
    void DrawInkBossKillFlash(const InkBossState& boss, float camX, float camY, float viewW, float viewH) const;
    void DrawInkBurst(float x, float y, float size, float angleDeg, float alpha,
                      const Color4& tint, float camX, float camY) const;

private:
    int m_mood = 0; // 0=Dawn Celadon, 1=Dusk Vermilion, 2=Storm Night
    uint32_t m_boss2Tex = 0;
    uint32_t m_turretTex = 0;
    uint32_t m_portalTex = 0;
    uint32_t m_burstTex = 0;
    std::vector<size_t> m_staticSolidIndices;
    std::vector<ExposedEdge> m_topEdges;
    std::vector<ExposedEdge> m_botEdges;
    std::vector<ExposedEdge> m_leftEdges;
    std::vector<ExposedEdge> m_rightEdges;
    std::vector<CliffTuft> m_tufts;
    std::vector<CliffCorner> m_corners;
    std::vector<CliffFacet> m_facets;
    std::vector<CliffVine> m_vines;
    std::vector<CliffEave> m_eaves;
};
