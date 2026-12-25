#include "game/InkRendererInternal.h"
using namespace InkRendererDetail;

void InkEngineRenderer::Clear() {
    m_staticSolidIndices.clear();
    m_topEdges.clear();
    m_botEdges.clear();
    m_leftEdges.clear();
    m_rightEdges.clear();
    m_tufts.clear();
    m_cutLeaves.clear();
    m_cutFoliageCount = 0;
    m_corners.clear();
    m_facets.clear();
    m_vines.clear();
    m_eaves.clear();
    m_terrainChunks.clear();
    m_animCircuits.clear();
    m_lastHeroPose.valid = false;
    m_bakedMood = -1;
    m_bakedDirty = true;
}

int InkEngineRenderer::CutFoliageInCircle(float wx, float wy, float radius, float dirX, float dirY) {
    if (radius <= 0.5f || m_tufts.empty()) return 0;
    float dLen = std::hypot(dirX, dirY);
    float ndx = (dLen > 0.001f) ? (dirX / dLen) : 1.0f;
    float ndy = (dLen > 0.001f) ? (dirY / dLen) : -0.35f;
    int cutNow = 0;

    for (auto& t : m_tufts) {
        if (t.cut) continue;
        float tx = t.x;
        float ty = t.y - t.h * 0.45f;
        if (t.kind == 2) {
            const float pSide = (t.lean < 0.0f) ? -1.0f : 1.0f;
            tx = t.x + pSide * t.h * 0.48f;
            ty = t.y - 6.0f;
        }
        const float hitR = radius + std::min(16.0f, t.h * 0.45f);
        const float dx = tx - wx;
        const float dy = ty - wy;
        if (dx * dx + dy * dy > hitR * hitR) continue;

        t.cut = true;
        t.cutDir = (ndx >= 0.0f) ? 1.0f : -1.0f;
        ++cutNow;
        ++m_cutFoliageCount;

        const int spawnCount = (t.kind == 1) ? 6 : ((t.kind == 2) ? 5 : 4);
        for (int k = 0; k < spawnCount; ++k) {
            if (m_cutLeaves.size() >= 96u) {
                m_cutLeaves.erase(m_cutLeaves.begin());
            }
            const uint32_t h = (uint32_t)(t.seed * 73856093) ^ (uint32_t)((k + 1) * 19349663) ^ (uint32_t)(m_cutFoliageCount * 83492791);
            const float r0 = (float)(h & 255u) / 255.0f;
            const float r1 = (float)((h >> 8) & 255u) / 255.0f;
            const float r2 = (float)((h >> 16) & 255u) / 255.0f;

            CutLeafParticle lp{};
            lp.kind = t.kind;
            const float fracH = 0.34f + (float)k / (float)spawnCount * 0.58f;
            if (t.kind == 2) {
                const float pSide = (t.lean < 0.0f) ? -1.0f : 1.0f;
                lp.x = t.x + pSide * (t.h * fracH) + (r0 - 0.5f) * 5.0f;
                lp.y = t.y - 4.0f - fracH * 7.0f + (r1 - 0.5f) * 4.0f;
            } else {
                lp.x = t.x + (r0 - 0.5f) * (t.kind == 1 ? 8.0f : 6.0f);
                lp.y = t.y - t.h * fracH;
            }
            const float spd = 68.0f + r1 * 88.0f;
            lp.vx = ndx * spd + (r0 - 0.5f) * 56.0f;
            lp.vy = ndy * spd * 0.45f - (52.0f + r2 * 64.0f);
            lp.rotDeg = r0 * 360.0f;
            lp.rotSpd = ((h & 1u) ? 1.0f : -1.0f) * (165.0f + r2 * 210.0f);
            lp.size = (t.kind == 1) ? (8.0f + r1 * 3.5f) : ((t.kind == 2) ? (6.2f + r1 * 2.8f) : (6.8f + r1 * 2.6f));
            lp.maxLife = 0.68f + r2 * 0.44f;
            lp.life = lp.maxLife;
            lp.flutterPhase = r0 * 6.2831853f;
            m_cutLeaves.push_back(lp);
        }
    }
    return cutNow;
}

void InkEngineRenderer::ResetCutFoliage() {
    for (auto& t : m_tufts) {
        t.cut = false;
        t.cutDir = 1.0f;
    }
    m_cutLeaves.clear();
    m_cutFoliageCount = 0;
}

void InkEngineRenderer::UpdateCutFoliageParticles(float dt) {
    if (m_cutLeaves.empty()) return;
    const float cdt = std::max(0.0f, std::min(0.05f, dt));
    if (cdt <= 0.0f) return;
    const float drag = std::max(0.0f, 1.0f - 2.35f * cdt);
    size_t writeIdx = 0;
    for (size_t i = 0; i < m_cutLeaves.size(); ++i) {
        CutLeafParticle& p = m_cutLeaves[i];
        p.life -= cdt;
        if (p.life <= 0.0f) continue;
        p.vx *= drag;
        p.vy = std::min(96.0f, p.vy + 158.0f * cdt);
        const float flutterVx = std::sin(p.flutterPhase + p.life * 9.5f) * 24.0f;
        p.x += (p.vx + flutterVx) * cdt;
        p.y += p.vy * cdt;
        p.rotDeg += p.rotSpd * cdt;
        if (writeIdx != i) {
            m_cutLeaves[writeIdx] = p;
        }
        ++writeIdx;
    }
    m_cutLeaves.resize(writeIdx);
}

bool InkEngineRenderer::IsStaticCliffRect(const GameRect& r) {
    if (InkMechCatalog::IsDynamicSolidTid(r.typeId) || r.mech == MechType::Conveyor) {
        return false;
    }
    return r.isSolid && !r.isFreeSize &&
           r.kind == RectKind::Solid && r.mech == MechType::None;
}

void InkEngineRenderer::RebuildGeometry(const std::vector<GameRect>& rects) {
    Clear();
    m_staticSolidIndices.reserve(rects.size() / 2);
    for (size_t i = 0; i < rects.size(); ++i) {
        const auto& r = rects[i];
        if (!r.active || !r.visible || r.rectColor.a <= 0.002f) continue;
        if (IsStaticCliffRect(r)) {
            m_staticSolidIndices.push_back(i);
        }
    }

    std::vector<std::pair<float, float>> spans;
    spans.reserve(8);
    for (size_t idx : m_staticSolidIndices) {
        const GameRect& r = rects[idx];
        const int seed = r.uid;

        // Top exposed spans
        spans.assign(1, { r.x1, r.x2 });
        for (size_t oIdx : m_staticSolidIndices) {
            if (oIdx == idx) continue;
            const GameRect& o = rects[oIdx];
            if (o.y2 >= r.y1 - 2.0f && o.y1 <= r.y1 + 2.0f &&
                o.x2 > r.x1 + 0.5f && o.x1 < r.x2 - 0.5f) {
                SubtractSpan(spans, o.x1, o.x2);
                if (spans.empty()) break;
            }
        }
        for (const auto& s : spans) {
            if (s.second - s.first >= 2.0f) {
                m_topEdges.push_back({ r.y1, s.first, s.second, seed });
            }
        }

        // Bottom exposed spans
        spans.assign(1, { r.x1, r.x2 });
        for (size_t oIdx : m_staticSolidIndices) {
            if (oIdx == idx) continue;
            const GameRect& o = rects[oIdx];
            if (o.y1 <= r.y2 + 2.0f && o.y2 >= r.y2 - 2.0f &&
                o.x2 > r.x1 + 0.5f && o.x1 < r.x2 - 0.5f) {
                SubtractSpan(spans, o.x1, o.x2);
                if (spans.empty()) break;
            }
        }
        for (const auto& s : spans) {
            if (s.second - s.first >= 2.0f) {
                m_botEdges.push_back({ r.y2, s.first, s.second, seed });
            }
        }

        // Left exposed spans
        spans.assign(1, { r.y1, r.y2 });
        for (size_t oIdx : m_staticSolidIndices) {
            if (oIdx == idx) continue;
            const GameRect& o = rects[oIdx];
            if (o.x2 >= r.x1 - 2.0f && o.x1 <= r.x1 + 2.0f &&
                o.y2 > r.y1 + 0.5f && o.y1 < r.y2 - 0.5f) {
                SubtractSpan(spans, o.y1, o.y2);
                if (spans.empty()) break;
            }
        }
        for (const auto& s : spans) {
            if (s.second - s.first >= 2.0f) {
                m_leftEdges.push_back({ r.x1, s.first, s.second, seed });
            }
        }

        // Right exposed spans
        spans.assign(1, { r.y1, r.y2 });
        for (size_t oIdx : m_staticSolidIndices) {
            if (oIdx == idx) continue;
            const GameRect& o = rects[oIdx];
            if (o.x1 <= r.x2 + 2.0f && o.x2 >= r.x2 - 2.0f &&
                o.y2 > r.y1 + 0.5f && o.y1 < r.y2 - 0.5f) {
                SubtractSpan(spans, o.y1, o.y2);
                if (spans.empty()) break;
            }
        }
        for (const auto& s : spans) {
            if (s.second - s.first >= 2.0f) {
                m_rightEdges.push_back({ r.x2, s.first, s.second, seed });
            }
        }
    }

    // Merge adjacent collinear edge spans into seamless long brush lines
    MergeExposedEdges(m_topEdges);
    MergeExposedEdges(m_botEdges);
    MergeExposedEdges(m_leftEdges);
    MergeExposedEdges(m_rightEdges);

    // Detect convex outer corners where merged horizontal and vertical edges meet
    auto matchCorner = [&](const std::vector<ExposedEdge>& hEdges, bool useHStart,
                           const std::vector<ExposedEdge>& vEdges, bool useVStart, int cType) {
        for (const auto& he : hEdges) {
            const float hx = useHStart ? he.a : he.b;
            const float hy = he.fixedCoord;
            for (const auto& ve : vEdges) {
                const float vx = ve.fixedCoord;
                const float vy = useVStart ? ve.a : ve.b;
                if (std::fabs(hx - vx) <= 2.5f && std::fabs(hy - vy) <= 2.5f) {
                    m_corners.push_back({ (hx + vx) * 0.5f, (hy + vy) * 0.5f, cType, he.seed ^ ve.seed });
                    break;
                }
            }
        }
    };
    matchCorner(m_topEdges, true,  m_leftEdges,  true,  0); // TL
    matchCorner(m_topEdges, false, m_rightEdges, true,  1); // TR
    matchCorner(m_botEdges, true,  m_leftEdges,  false, 2); // BL
    matchCorner(m_botEdges, false, m_rightEdges, false, 3); // BR

    // Populate upturned pavilion eave brackets beneath floating thin ledges
    for (size_t idx : m_staticSolidIndices) {
        const GameRect& r = rects[idx];
        const float rw = r.Width();
        const float rh = r.Height();
        if (rh <= 34.0f && rw >= 48.0f) {
            m_eaves.push_back({ r.x1, r.y1, r.x2, r.y2, r.uid });
        }
    }

    // Populate world-locked Song ax-cut cliff facets (斧劈皴) & strata fissures strictly inside solid interiors
    for (size_t idx : m_staticSolidIndices) {
        if (m_facets.size() >= 1200) break;
        const GameRect& r = rects[idx];
        const float rw = r.Width();
        const float rh = r.Height();
        if (rw < 36.0f || rh < 36.0f) continue;

        int h = (r.uid * 73856093) ^ ((int)r.x1 * 19349663) ^ ((int)r.y1 * 83492791);
        if (h < 0) h = -h;

        // Up to 5 diagonal mineral wash wedges scaled by cliff area
        const int washCount = std::min(5, (int)((rw * rh) / 4800.0f) + 1);
        for (int wi = 0; wi < washCount && m_facets.size() < 1200; ++wi) {
            int hw = (int)(((uint32_t)h + (uint32_t)wi * 2654435761u) & 0x7FFFFFFFu);
            float cx = r.x1 + 12.0f + (float)(hw % std::max(1, (int)(rw - 24.0f)));
            float cy = r.y1 + 12.0f + (float)((hw >> 7) % std::max(1, (int)(rh - 24.0f)));
            float fLen = 30.0f + (float)((hw >> 3) % 42);
            float fWid = 15.0f + (float)((hw >> 9) % 18);
            float angDeg = 24.0f + (float)((hw >> 5) % 13);
            float rad = angDeg * kInkDegToRad;
            float fx = std::cos(rad), fy = std::sin(rad);
            float nx = -fy, ny = fx;

            CliffFacet f;
            f.x0 = cx - fx * fLen * 0.35f - nx * fWid * 0.35f;
            f.y0 = cy - fy * fLen * 0.35f - ny * fWid * 0.35f;
            f.x1 = cx + fx * fLen * 0.65f - nx * fWid * 0.18f;
            f.y1 = cy + fy * fLen * 0.65f - ny * fWid * 0.18f;
            f.x2 = cx + fx * fLen * 0.32f + nx * fWid * 0.65f;
            f.y2 = cy + fy * fLen * 0.32f + ny * fWid * 0.65f;
            f.x3 = cx - fx * fLen * 0.52f + nx * fWid * 0.32f;
            f.y3 = cy - fy * fLen * 0.52f + ny * fWid * 0.32f;
            f.isTriangle = false;
            f.kind = ((hw % 5) == 0) ? 1 : 0;
            f.alpha = 0.18f + (float)((hw >> 11) % 7) * 0.02f;

            if (IsStrictlyInsideCliff(f.x0, f.y0, 4.0f, rects, m_staticSolidIndices) &&
                IsStrictlyInsideCliff(f.x1, f.y1, 4.0f, rects, m_staticSolidIndices) &&
                IsStrictlyInsideCliff(f.x2, f.y2, 4.0f, rects, m_staticSolidIndices) &&
                IsStrictlyInsideCliff(f.x3, f.y3, 4.0f, rects, m_staticSolidIndices)) {
                m_facets.push_back(f);
            }
        }

        // Up to 6 thin slanted dry-ink chisel triangles
        const int chiselCount = std::min(6, (int)((rw * rh) / 5600.0f) + 1);
        for (int ci = 0; ci < chiselCount && m_facets.size() < 1200; ++ci) {
            int hc = (h + 9176 + ci * 49979687) & 0x7FFFFFFF;
            float bx = r.x1 + 10.0f + (float)(hc % std::max(1, (int)(rw - 20.0f)));
            float by = r.y1 + 10.0f + (float)((hc >> 6) % std::max(1, (int)(rh - 20.0f)));
            float cLen = 18.0f + (float)((hc >> 4) % 28);
            float baseW = 2.0f + (float)((hc >> 8) % 15) * 0.12f;
            float angDeg = 22.0f + (float)((hc >> 2) % 13);
            float rad = angDeg * kInkDegToRad;
            float fx = std::cos(rad), fy = std::sin(rad);
            float nx = -fy, ny = fx;

            CliffFacet f;
            f.x0 = bx - nx * baseW * 0.5f;
            f.y0 = by - ny * baseW * 0.5f;
            f.x1 = bx + nx * baseW * 0.5f;
            f.y1 = by + ny * baseW * 0.5f;
            f.x2 = bx + fx * cLen;
            f.y2 = by + fy * cLen;
            f.isTriangle = true;
            f.kind = 2;
            f.alpha = 0.18f + (float)((hc >> 10) % 7) * 0.02f;

            if (IsStrictlyInsideCliff(f.x0, f.y0, 4.0f, rects, m_staticSolidIndices) &&
                IsStrictlyInsideCliff(f.x1, f.y1, 4.0f, rects, m_staticSolidIndices) &&
                IsStrictlyInsideCliff(f.x2, f.y2, 4.0f, rects, m_staticSolidIndices)) {
                m_facets.push_back(f);
            }
        }

        // 1..2 subtle horizontal rock strata fissures (kind == 3)
        if (rh >= 76.0f) {
            const int strataCount = (rh >= 160.0f) ? 2 : 1;
            for (int si = 0; si < strataCount && m_facets.size() < 1200; ++si) {
                int hs = (h + 15731 + si * 786433) & 0x7FFFFFFF;
                float sy = r.y1 + 26.0f + (float)(hs % std::max(1, (int)(rh - 52.0f)));
                float sx0 = r.x1 + 10.0f + (float)((hs >> 5) % std::max(1, (int)(rw * 0.3f)));
                float sLen = std::min(rw - 24.0f, 24.0f + (float)((hs >> 8) % 42));
                if (sLen < 12.0f) continue;
                CliffFacet f;
                f.x0 = sx0;
                f.y0 = sy;
                f.x1 = sx0 + sLen;
                f.y1 = sy + (float)((hs % 5) - 2) * 1.1f;
                f.x2 = f.x1;
                f.y2 = f.y1 + 1.8f;
                f.x3 = f.x0;
                f.y3 = f.y0 + 1.4f;
                f.isTriangle = false;
                f.kind = 3;
                f.alpha = 0.20f + (float)((hs >> 9) % 5) * 0.025f;
                if (IsStrictlyInsideCliff(f.x0, f.y0, 4.0f, rects, m_staticSolidIndices) &&
                    IsStrictlyInsideCliff(f.x1, f.y1, 4.0f, rects, m_staticSolidIndices)) {
                    m_facets.push_back(f);
                }
            }
        }
    }

    // Populate deterministic ink grass tufts & slender bamboo shoots along safe cliff tops
    auto nearObstacle = [&](float px, float py) -> bool {
        for (const auto& hz : rects) {
            if (!hz.active || !hz.visible) continue;
            const bool isObs = (hz.kind == RectKind::Hazard ||
                                hz.kind == RectKind::ExitDoor ||
                                hz.kind == RectKind::Collectible ||
                                hz.kind == RectKind::SecretItem ||
                                hz.kind == RectKind::BouncePad ||
                                hz.kind == RectKind::Portal ||
                                hz.typeId == 185 || hz.typeId == 70 || hz.typeId == 74);
            if (!isObs) continue;
            if (px >= hz.x1 - 18.0f && px <= hz.x2 + 18.0f &&
                py >= hz.y1 - 24.0f && py <= hz.y2 + 14.0f) {
                return true;
            }
        }
        return false;
    };

    for (size_t i = 0; i < m_topEdges.size(); ++i) {
        const ExposedEdge& e = m_topEdges[i];
        float len = e.b - e.a;
        if (len < 36.0f) continue;
        int hash = (e.seed * 73856093) ^ ((int)i * 19349663);
        if (hash < 0) hash = -hash;
        float startX = e.a + 14.0f + (float)(hash % 20);
        for (float x = startX; x < e.b - 14.0f; ) {
            int h2 = (hash + (int)(x * 13.0f)) & 0x7FFFFFFF;
            if (!nearObstacle(x, e.fixedCoord)) {
                CliffTuft t;
                t.x = x;
                t.y = e.fixedCoord;
                t.kind = ((h2 % 5) == 0) ? 1 : 0;
                t.h = (t.kind == 1) ? (24.0f + (float)(h2 % 18)) : (5.5f + (float)(h2 % 6));
                t.lean = (float)((h2 % 21) - 10) * 1.15f;
                t.seed = h2;
                m_tufts.push_back(t);
            }
            x += 78.0f + (float)(h2 % 44);
        }
    }

    // Populate occasional gnarled cliffside plum branches (崖梅) near outer top cliff corners
    for (const auto& c : m_corners) {
        if (c.cornerType != 0 && c.cornerType != 1) continue;
        int hc = (c.seed * 2654435761u) & 0x7FFFFFFFu;
        if ((hc % 3) != 0) continue;
        const float side = (c.cornerType == 0) ? -1.0f : 1.0f;
        if (IsInsideStaticCliff(c.x + side * 18.0f, c.y - 6.0f, rects, m_staticSolidIndices)) continue;
        if (nearObstacle(c.x, c.y)) continue;
        CliffTuft pl;
        pl.x = c.x;
        pl.y = c.y + 4.0f;
        pl.kind = 2;
        pl.h = 18.0f + (float)(hc % 12);
        pl.lean = side;
        pl.seed = (int)hc;
        m_tufts.push_back(pl);
    }

    // Populate swaying overhang vines beneath merged cliff undersides into open air
    for (size_t i = 0; i < m_botEdges.size(); ++i) {
        const ExposedEdge& e = m_botEdges[i];
        float len = e.b - e.a;
        if (len < 48.0f) continue;
        int hash = (e.seed * 49979687) ^ ((int)i * 31337);
        if (hash < 0) hash = -hash;
        float startX = e.a + 18.0f + (float)(hash % 24);
        for (float x = startX; x < e.b - 18.0f; ) {
            int h2 = (hash + (int)(x * 17.0f)) & 0x7FFFFFFF;
            if (!nearObstacle(x, e.fixedCoord) &&
                !IsInsideStaticCliff(x, e.fixedCoord + 10.0f, rects, m_staticSolidIndices) &&
                !IsInsideStaticCliff(x, e.fixedCoord + 28.0f, rects, m_staticSolidIndices)) {
                m_vines.push_back({ x, e.fixedCoord, 16.0f + (float)(h2 % 20), h2 });
            }
            x += 92.0f + (float)(h2 % 64);
        }
    }
}

void InkEngineRenderer::DrawMidgroundScenery(float camX, float camY, float viewW, float viewH,
                                             float globalTime, float lightningFlash) const {
    const bool isDusk = (m_mood == 1);
    const bool isNight = (m_mood == 2);
    const bool isBloodMoon = (m_mood == 3);
    // Low-contrast atmospheric silhouettes in gScene (kept close to clear luminance so Sobel avoids hard outlines)
    const Color4 baseCol = (m_mood == 13) ? Color4{ 0.34f, 0.32f, 0.56f, 0.24f }
                         : (m_mood == 12) ? Color4{ 0.42f, 0.24f, 0.20f, 0.24f }
                         : (m_mood == 11) ? Color4{ 0.22f, 0.46f, 0.54f, 0.24f }
                         : (m_mood == 10) ? Color4{ 0.56f, 0.72f, 0.64f, 0.24f }
                         : isBloodMoon    ? Color4{ 0.52f, 0.36f, 0.38f, 0.24f }
                         : (isNight       ? Color4{ 0.50f + lightningFlash * 0.14f, 0.56f + lightningFlash * 0.14f, 0.62f + lightningFlash * 0.16f, 0.22f }
                         : (isDusk        ? Color4{ 0.72f, 0.64f, 0.58f, 0.24f } : Color4{ 0.76f, 0.80f, 0.78f, 0.24f }));
    const Color4 roofCol = (m_mood == 13) ? Color4{ 0.26f, 0.24f, 0.48f, 0.32f }
                         : (m_mood == 12) ? Color4{ 0.32f, 0.16f, 0.14f, 0.32f }
                         : (m_mood == 11) ? Color4{ 0.14f, 0.36f, 0.46f, 0.32f }
                         : (m_mood == 10) ? Color4{ 0.44f, 0.62f, 0.54f, 0.30f }
                         : isBloodMoon    ? Color4{ 0.42f, 0.26f, 0.28f, 0.32f }
                         : (isNight       ? Color4{ 0.42f + lightningFlash * 0.12f, 0.48f + lightningFlash * 0.12f, 0.54f + lightningFlash * 0.14f, 0.28f }
                         : (isDusk        ? Color4{ 0.62f, 0.54f, 0.48f, 0.30f } : Color4{ 0.66f, 0.72f, 0.70f, 0.30f }));

    constexpr float kPeriod = 320.0f;
    const float scrollX = camX * 0.42f;
    const float scrollY = (camY - 4800.0f) * 0.22f;
    const float baseY = viewH * 0.78f - scrollY * 0.35f;
    const int firstIdx = (int)std::floor((scrollX - 180.0f) / kPeriod);
    const int lastIdx = (int)std::ceil((scrollX + viewW + 180.0f) / kPeriod);

    for (int idx = firstIdx; idx <= lastIdx; ++idx) {
        int h = (idx * 73856093) ^ 0x51A7;
        if (h < 0) h = -h;
        const int variant = h % 4;
        const float cx = (float)idx * kPeriod - scrollX + 120.0f + (float)((h >> 4) % 70);
        const float yOff = (float)((h >> 8) % 34) - 18.0f;
        const float groundY = baseY + yOff;

        if (variant == 0) {
            // Distant upturned-eave mountain pavilion (山亭)
            WinPlatform::DrawTriangle(cx - 64.0f, groundY + 120.0f, cx, groundY - 2.0f, cx + 68.0f, groundY + 120.0f, baseCol);
            WinPlatform::DrawQuad(cx - 22.0f, groundY - 8.0f, 44.0f, 8.0f, roofCol);
            WinPlatform::DrawQuad(cx - 14.0f, groundY - 30.0f, 3.0f, 22.0f, roofCol);
            WinPlatform::DrawQuad(cx + 11.0f, groundY - 30.0f, 3.0f, 22.0f, roofCol);
            WinPlatform::DrawQuad(cx - 14.0f, groundY - 16.0f, 28.0f, 2.5f, baseCol);
            WinPlatform::DrawTriangle(cx - 32.0f, groundY - 30.0f, cx + 32.0f, groundY - 30.0f, cx, groundY - 46.0f, roofCol);
            WinPlatform::DrawTriangle(cx - 39.0f, groundY - 34.0f, cx - 22.0f, groundY - 30.0f, cx - 32.0f, groundY - 28.0f, roofCol);
            WinPlatform::DrawTriangle(cx + 39.0f, groundY - 34.0f, cx + 22.0f, groundY - 30.0f, cx + 32.0f, groundY - 28.0f, roofCol);
        } else if (variant == 1) {
            // Arched stone bridge spanning misty piers (远桥)
            const float span = 128.0f;
            WinPlatform::DrawQuad(cx - span * 0.5f, groundY + 4.0f, 16.0f, 110.0f, baseCol);
            WinPlatform::DrawQuad(cx + span * 0.5f - 16.0f, groundY + 4.0f, 16.0f, 110.0f, baseCol);
            for (int k = 0; k < 8; ++k) {
                float u0 = (float)k / 8.0f;
                float u1 = (float)(k + 1) / 8.0f;
                float x0 = cx - span * 0.5f + u0 * span;
                float x1 = cx - span * 0.5f + u1 * span;
                float y0 = groundY + 10.0f - 16.0f * std::sin(u0 * 3.14159265f);
                float y1 = groundY + 10.0f - 16.0f * std::sin(u1 * 3.14159265f);
                WinPlatform::DrawPolyQuad(x0, y0 - 4.0f, roofCol, x1, y1 - 4.0f, roofCol,
                                          x1, y1 + 8.0f, baseCol, x0, y0 + 8.0f, baseCol);
            }
        } else if (variant == 2) {
            // Three-tier ink pagoda (古塔)
            WinPlatform::DrawTriangle(cx - 56.0f, groundY + 120.0f, cx, groundY - 2.0f, cx + 56.0f, groundY + 120.0f, baseCol);
            float ty = groundY - 2.0f;
            const float widths[3] = { 34.0f, 26.0f, 18.0f };
            for (int tier = 0; tier < 3; ++tier) {
                float hw = widths[tier] * 0.5f;
                WinPlatform::DrawQuad(cx - hw * 0.72f, ty - 20.0f, hw * 1.44f, 20.0f, baseCol);
                WinPlatform::DrawTriangle(cx - hw * 1.45f, ty - 18.0f, cx + hw * 1.45f, ty - 18.0f, cx, ty - 28.0f, roofCol);
                ty -= 24.0f;
            }
            WinPlatform::DrawTriangle(cx - 2.0f, ty - 2.0f, cx + 2.0f, ty - 2.0f, cx, ty - 22.0f, roofCol);
        } else {
            // Gnarled cliff pine silhouette (迎客松)
            float sway = std::sin(globalTime * 0.9f + (float)idx) * 2.0f;
            WinPlatform::DrawTriangle(cx - 48.0f, groundY + 120.0f, cx - 6.0f, groundY + 2.0f, cx + 38.0f, groundY + 120.0f, baseCol);
            WinPlatform::DrawPolyQuad(cx - 4.0f, groundY + 4.0f, roofCol,
                                      cx + 4.0f, groundY + 4.0f, roofCol,
                                      cx + 12.0f + sway, groundY - 46.0f, roofCol,
                                      cx + 5.0f + sway, groundY - 46.0f, roofCol);
            WinPlatform::DrawTriangle(cx - 10.0f + sway, groundY - 38.0f, cx + 38.0f + sway, groundY - 44.0f, cx + 16.0f + sway, groundY - 58.0f, roofCol);
            WinPlatform::DrawTriangle(cx - 24.0f + sway * 0.7f, groundY - 22.0f, cx + 12.0f + sway * 0.7f, groundY - 26.0f, cx - 8.0f + sway * 0.7f, groundY - 38.0f, baseCol);
        }
    }
}

void InkEngineRenderer::DrawMidgroundArchitecture(float camX, float camY, float viewW, float viewH,
                                                  float globalTime) const {
    // 0.70x atmospheric midground architectural silhouettes drawn in gScene BEHIND playable cliffs
    // Low-contrast soft haze alpha (0.18..0.30) bridges painted background art and 1.0x foreground stonework
    const Color4 archCol = (m_mood == 13) ? Color4{ 0.24f, 0.22f, 0.46f, 0.24f }
                         : (m_mood == 12) ? Color4{ 0.32f, 0.17f, 0.15f, 0.25f }
                         : (m_mood == 11) ? Color4{ 0.14f, 0.38f, 0.48f, 0.24f }
                         : (m_mood == 10) ? Color4{ 0.36f, 0.56f, 0.46f, 0.22f }
                         : (m_mood == 9)  ? Color4{ 0.36f, 0.24f, 0.56f, 0.24f }
                         : (m_mood == 8)  ? Color4{ 0.78f, 0.68f, 0.52f, 0.22f }
                         : (m_mood == 7)  ? Color4{ 0.64f, 0.76f, 0.86f, 0.22f }
                         : (m_mood == 4)  ? Color4{ 0.76f, 0.75f, 0.72f, 0.22f }
                         : (m_mood == 5)  ? Color4{ 0.64f, 0.54f, 0.54f, 0.22f }
                         : (m_mood == 6)  ? Color4{ 0.18f, 0.44f, 0.44f, 0.24f }
                         : (m_mood == 3)  ? Color4{ 0.34f, 0.20f, 0.24f, 0.25f }
                         : (m_mood == 2)  ? Color4{ 0.26f, 0.34f, 0.44f, 0.24f }
                         : (m_mood == 1)  ? Color4{ 0.44f, 0.30f, 0.30f, 0.24f }
                                          : Color4{ 0.46f, 0.54f, 0.52f, 0.22f };
    const Color4 archZero{ archCol.r, archCol.g, archCol.b, 0.0f };
    const Color4 archDeep{ archCol.r * 0.78f, archCol.g * 0.78f, archCol.b * 0.82f, archCol.a * 1.18f };
    const Color4 lanGlow = (m_mood == 13) ? Color4{ 0.98f, 0.86f, 0.44f, 0.44f }
                         : (m_mood == 12) ? Color4{ 1.00f, 0.44f, 0.14f, 0.46f }
                         : (m_mood == 11) ? Color4{ 0.18f, 0.96f, 0.98f, 0.44f }
                         : (m_mood == 10) ? Color4{ 0.94f, 0.88f, 0.44f, 0.40f }
                         : (m_mood == 9)  ? Color4{ 0.90f, 0.42f, 1.00f, 0.42f }
                         : (m_mood == 6)  ? Color4{ 0.24f, 0.96f, 0.78f, 0.40f }
                         : (m_mood == 2)  ? Color4{ 0.24f, 0.88f, 1.00f, 0.42f }
                         : (m_mood == 3)  ? Color4{ 1.00f, 0.28f, 0.34f, 0.42f }
                                          : Color4{ 1.00f, 0.78f, 0.36f, 0.40f };

    constexpr float kPeriod = 340.0f;
    const float sx = camX * 0.70f;
    const float sy = (camY - 4920.0f) * 0.36f;
    const int firstIdx = (int)std::floor((sx - 240.0f) / kPeriod);
    const int lastIdx = (int)std::ceil((sx + viewW + 240.0f) / kPeriod);
    const float anchorY = viewH * 0.76f - std::max(-45.0f, std::min(45.0f, sy));

    for (int idx = firstIdx; idx <= lastIdx; ++idx) {
        int h = (idx * 2654435761u) & 0x7FFFFFFFu;
        const float px = (float)idx * kPeriod - sx + 80.0f + (float)(h % 80);
        const float gy = anchorY + (float)((h >> 6) % 44) - 22.0f;

        if (m_mood == 10) {
            // BambooMist: misty tall bamboo-grove stilt towers + swaying suspension bridge piers & jade-gold lanterns
            const float swayB = std::sin(globalTime * 1.1f + (float)idx * 1.3f) * 4.0f;
            for (int st = -2; st <= 2; ++st) {
                const float bx = px + (float)st * 26.0f;
                const float bw = (st == 0) ? 7.5f : 5.0f;
                WinPlatform::DrawGradientQuad(bx - bw * 0.5f + swayB * 0.3f, -12.0f, bw, viewH + 24.0f, archZero, archCol);
            }
            const float pTop = gy - 72.0f;
            WinPlatform::DrawQuad(px - 56.0f, pTop, 112.0f, 5.0f, archDeep);
            WinPlatform::DrawTriangle(px - 66.0f, pTop + 1.0f, px - 42.0f, pTop, px - 56.0f, pTop - 10.0f, archDeep);
            WinPlatform::DrawTriangle(px + 66.0f, pTop + 1.0f, px + 42.0f, pTop, px + 56.0f, pTop - 10.0f, archDeep);
            WinPlatform::DrawQuad(px - 2.4f + swayB * 0.4f, pTop + 7.0f, 4.8f, 6.8f, lanGlow);
        } else if (m_mood == 11) {
            // SunkenShrine: submerged mossy stone Torii arches & coral-encrusted colonnades with aqua beacons
            const float span = 152.0f;
            const float colTop = gy - 84.0f;
            WinPlatform::DrawGradientQuad(px - span * 0.5f, colTop, 16.0f, viewH - colTop + 20.0f, archDeep, archZero);
            WinPlatform::DrawGradientQuad(px + span * 0.5f - 16.0f, colTop, 16.0f, viewH - colTop + 20.0f, archDeep, archZero);
            WinPlatform::DrawQuad(px - span * 0.58f, colTop - 6.0f, span * 1.16f, 6.5f, archDeep);
            WinPlatform::DrawQuad(px - span * 0.52f, colTop + 8.0f, span * 1.04f, 4.5f, archCol);
            // Bioluminescent coral nodes nestled along sunken lintel
            WinPlatform::DrawQuad(px - span * 0.30f, colTop - 9.0f, 5.0f, 4.0f, lanGlow);
            WinPlatform::DrawQuad(px + span * 0.26f, colTop - 8.5f, 4.5f, 3.8f, lanGlow);
        } else if (m_mood == 12) {
            // VolcanicForge: towering obsidian sword-forge monoliths, hanging iron chains & glowing anvil braziers
            const float colW = 28.0f + (float)(h % 20);
            WinPlatform::DrawGradientQuad(px - colW * 0.5f, -10.0f, colW, viewH + 20.0f, archZero, archDeep);
            const float chainSway = std::sin(globalTime * 1.3f + (float)idx * 1.9f) * 3.5f;
            const float chX = px + 68.0f;
            WinPlatform::DrawPolyQuad(chX - 2.0f, -8.0f, archDeep, chX + 2.0f, -8.0f, archDeep,
                                      chX + 2.0f + chainSway, gy + 12.0f, archCol, chX - 2.0f + chainSway, gy + 12.0f, archCol);
            // Glowing molten forge brazier perched on monolith ledge
            WinPlatform::DrawQuad(px - 14.0f, gy - 44.0f, 28.0f, 6.0f, archDeep);
            WinPlatform::DrawQuad(px - 8.0f, gy - 50.0f, 16.0f, 6.0f, lanGlow);
        } else if (m_mood == 13) {
            // AstralObservatory: slender celestial marble spires crowned with gilded astrolabe ring arches
            const float spireTop = gy - 104.0f;
            WinPlatform::DrawGradientQuad(px - 9.0f, spireTop, 18.0f, viewH - spireTop + 20.0f, archDeep, archZero);
            WinPlatform::DrawTriangle(px - 11.0f, spireTop, px + 11.0f, spireTop, px, spireTop - 28.0f, archDeep);
            const float rot = globalTime * 12.0f + (float)idx * 35.0f;
            WinPlatform::DrawRotatedQuad(px, spireTop - 22.0f, 44.0f, 2.2f, rot, { lanGlow.r, lanGlow.g, lanGlow.b, 0.28f });
            WinPlatform::DrawRotatedQuad(px, spireTop - 22.0f, 2.2f, 44.0f, rot, { lanGlow.r, lanGlow.g, lanGlow.b, 0.22f });
            WinPlatform::DrawRotatedQuad(px, spireTop - 22.0f, 8.0f, 8.0f, 45.0f, lanGlow);
        } else if (m_mood == 4 || m_mood == 8) {
            // Sky Palace & Golden Citadel: floating marble colonnade piers & sky-arch viaducts fading into clouds
            const float span = 148.0f;
            const float colTop = gy - 88.0f;
            WinPlatform::DrawGradientQuad(px - span * 0.5f, colTop, 16.0f, viewH - colTop + 20.0f, archDeep, archZero);
            WinPlatform::DrawGradientQuad(px + span * 0.5f - 16.0f, colTop, 16.0f, viewH - colTop + 20.0f, archDeep, archZero);
            WinPlatform::DrawQuad(px - span * 0.5f - 4.0f, colTop - 5.0f, 24.0f, 6.0f, archDeep);
            WinPlatform::DrawQuad(px + span * 0.5f - 20.0f, colTop - 5.0f, 24.0f, 6.0f, archDeep);
            // Graceful arched bridge lintel connecting twin columns
            for (int k = 0; k < 8; ++k) {
                const float u0 = (float)k / 8.0f;
                const float u1 = (float)(k + 1) / 8.0f;
                const float x0 = px - span * 0.5f + 8.0f + u0 * (span - 16.0f);
                const float x1 = px - span * 0.5f + 8.0f + u1 * (span - 16.0f);
                const float y0 = colTop + 26.0f - std::sin(u0 * kInkPi) * 26.0f;
                const float y1 = colTop + 26.0f - std::sin(u1 * kInkPi) * 26.0f;
                WinPlatform::DrawPolyQuad(x0, colTop - 4.0f, archCol, x1, colTop - 4.0f, archCol,
                                          x1, y1, archDeep, x0, y0, archDeep);
            }
        } else if (m_mood == 6 || m_mood == 9) {
            // Jade Gorge & Crystal Cavern: towering background cavern rock pillars & hanging stalactite arches
            const float colW = 34.0f + (float)(h % 24);
            WinPlatform::DrawGradientQuad(px - colW * 0.5f, -10.0f, colW, viewH + 20.0f, archZero, archCol);
            WinPlatform::DrawTriangle(px - colW * 0.85f, -6.0f, archDeep,
                                      px + colW * 0.85f, -6.0f, archDeep,
                                      px, 56.0f + (float)(h % 36), archZero);
            WinPlatform::DrawTriangle(px - colW * 0.95f, viewH + 10.0f, archDeep,
                                      px + colW * 0.95f, viewH + 10.0f, archDeep,
                                      px, gy - 20.0f, archZero);
        } else if (m_mood == 7) {
            // Aurora Peak: weathered alpine stone ruin monoliths & frosted arch pillars
            const float topY = gy - 96.0f;
            WinPlatform::DrawGradientQuad(px - 44.0f, topY, 15.0f, viewH - topY + 20.0f, archDeep, archZero);
            WinPlatform::DrawGradientQuad(px + 29.0f, topY + 12.0f, 15.0f, viewH - topY + 20.0f, archDeep, archZero);
            WinPlatform::DrawPolyQuad(px - 48.0f, topY - 4.0f, archDeep, px + 48.0f, topY + 6.0f, archDeep,
                                      px + 44.0f, topY + 16.0f, archCol, px - 44.0f, topY + 8.0f, archCol);
        } else {
            // Dawn / Dusk / Storm / Blood Moon / Sakura: ruined torii/viaduct piers + swaying catenary lantern garland
            const float span = 166.0f;
            const float pTop = gy - 78.0f;
            WinPlatform::DrawGradientQuad(px - span * 0.5f, pTop, 14.0f, viewH - pTop + 20.0f, archDeep, archZero);
            WinPlatform::DrawGradientQuad(px + span * 0.5f - 14.0f, pTop + 8.0f, 14.0f, viewH - pTop + 20.0f, archDeep, archZero);
            // Ruined crossbeam eave on left pier
            WinPlatform::DrawQuad(px - span * 0.5f - 14.0f, pTop - 4.0f, 44.0f, 5.5f, archDeep);
            WinPlatform::DrawQuad(px + span * 0.5f - 28.0f, pTop + 4.0f, 42.0f, 5.5f, archDeep);
            // Gentle sagging catenary cable with 3 faint swaying distant lanterns/talismans
            const float sway = std::sin(globalTime * 1.4f + (float)idx * 1.7f) * 3.0f;
            for (int k = 0; k < 6; ++k) {
                const float u0 = (float)k / 6.0f;
                const float u1 = (float)(k + 1) / 6.0f;
                const float x0 = px - span * 0.5f + 7.0f + u0 * (span - 14.0f);
                const float x1 = px - span * 0.5f + 7.0f + u1 * (span - 14.0f);
                const float y0 = pTop + 6.0f + u0 * 8.0f + std::sin(u0 * kInkPi) * (24.0f + sway);
                const float y1 = pTop + 6.0f + u1 * 8.0f + std::sin(u1 * kInkPi) * (24.0f + sway);
                const float len = std::hypot(x1 - x0, y1 - y0);
                WinPlatform::DrawRotatedQuad((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, len + 0.6f, 1.2f,
                                             std::atan2(y1 - y0, x1 - x0) * kInkRadToDeg, archDeep);
                if (k == 1 || k == 3 || k == 5) {
                    const float lx = x0, ly = y0 + 5.0f;
                    WinPlatform::DrawQuad(lx - 2.2f, ly - 3.0f, 4.4f, 6.2f, lanGlow);
                }
            }
        }
    }
}

void InkEngineRenderer::DrawMergedCliffs(const std::vector<GameRect>& rects,
                                         float camX, float camY, float viewW, float viewH,
                                         float globalTime) const {
    constexpr float kCullPad = 160.0f;
    const bool isDusk = (m_mood == 1);
    const bool isNight = (m_mood == 2);
    const bool isBloodMoon = (m_mood == 3);

    // Pass A: seamless monolithic mineral stone interior fill (zero internal seams)
    const Color4 stoneFill = (m_mood == 13) ? Color4{ 0.30f, 0.32f, 0.52f, 1.0f }
                           : (m_mood == 12) ? Color4{ 0.34f, 0.24f, 0.22f, 1.0f }
                           : (m_mood == 11) ? Color4{ 0.20f, 0.44f, 0.50f, 1.0f }
                           : (m_mood == 10) ? Color4{ 0.54f, 0.68f, 0.60f, 1.0f }
                           : (m_mood == 9)  ? Color4{ 0.34f, 0.27f, 0.50f, 1.0f }
                           : (m_mood == 8)  ? Color4{ 0.92f, 0.87f, 0.76f, 1.0f }
                           : (m_mood == 7)  ? Color4{ 0.84f, 0.90f, 0.95f, 1.0f }
                           : (m_mood == 4)  ? Color4{ 0.88f, 0.87f, 0.83f, 1.0f }
                           : (m_mood == 5)  ? Color4{ 0.84f, 0.77f, 0.72f, 1.0f }
                           : (m_mood == 6)  ? Color4{ 0.26f, 0.56f, 0.54f, 1.0f }
                           : isBloodMoon    ? Color4{ 0.40f, 0.31f, 0.33f, 1.0f }
                           : (isNight       ? Color4{ 0.42f, 0.48f, 0.54f, 1.0f }
                           : (isDusk        ? Color4{ 0.68f, 0.58f, 0.48f, 1.0f }
                                            : Color4{ 0.67f, 0.73f, 0.70f, 1.0f }));
    for (size_t idx : m_staticSolidIndices) {
        const GameRect& r = rects[idx];
        if (!r.active || !r.visible || r.rectColor.a <= 0.002f) continue;
        float sx = r.x1 - camX;
        float sy = r.y1 - camY;
        float w = r.Width();
        float h = r.Height();
        if (sx + w < -kCullPad || sx > viewW + kCullPad || sy + h < -kCullPad || sy > viewH + kCullPad) continue;
        Color4 fill = stoneFill;
        fill.a = r.rectColor.a;
        WinPlatform::DrawQuad(sx - 0.4f, sy - 0.4f, w + 0.8f, h + 0.8f, fill);
    }

    // Pass B: merged variable-width calligraphy contours & dry-brush Feibai strokes
    const Color4 contourInk{ 0.075f, 0.085f, 0.080f, 0.94f };
    const Color4 topRimCol = (m_mood == 13) ? Color4{ 0.96f, 0.86f, 0.50f, 0.84f }
                           : (m_mood == 12) ? Color4{ 1.00f, 0.46f, 0.16f, 0.86f }
                           : (m_mood == 11) ? Color4{ 0.16f, 0.96f, 0.98f, 0.84f }
                           : (m_mood == 10) ? Color4{ 0.24f, 0.78f, 0.52f, 0.78f }
                           : (m_mood == 9)  ? Color4{ 0.94f, 0.46f, 1.00f, 0.86f }
                           : (m_mood == 8)  ? Color4{ 0.98f, 0.74f, 0.22f, 0.82f }
                           : (m_mood == 7)  ? Color4{ 0.24f, 0.86f, 0.98f, 0.78f }
                           : (m_mood == 4)  ? Color4{ 0.96f, 0.78f, 0.28f, 0.72f }
                           : (m_mood == 5)  ? Color4{ 0.96f, 0.44f, 0.56f, 0.72f }
                           : (m_mood == 6)  ? Color4{ 0.22f, 0.98f, 0.78f, 0.74f }
                           : isNight        ? Color4{ 0.30f, 0.50f, 0.60f, 0.72f }
                           : (isDusk        ? Color4{ 0.78f, 0.44f, 0.22f, 0.76f }
                                            : Color4{ 0.26f, 0.56f, 0.48f, 0.78f });
    const Color4 topRimZero{ topRimCol.r, topRimCol.g, topRimCol.b, 0.0f };
    for (const auto& e : m_topEdges) {
        float x0 = e.a - camX;
        float x1 = e.b - camX;
        float sy = e.fixedCoord - camY;
        if (x1 < -kCullPad || x0 > viewW + kCullPad || sy + 18.0f < -kCullPad || sy - 6.0f > viewH + kCullPad) continue;
        WinPlatform::DrawGradientQuad(x0, sy + 1.5f, x1 - x0, 14.0f, topRimCol, topRimZero);
        DrawCalligraphyEdge(true, sy, x0 - 0.4f, x1 + 0.4f, e.a, e.seed, +1.0f, contourInk);
    }

    for (const auto& e : m_botEdges) {
        float x0 = e.a - camX;
        float x1 = e.b - camX;
        float sy = e.fixedCoord - camY;
        if (x1 < -kCullPad || x0 > viewW + kCullPad || sy + 6.0f < -kCullPad || sy - 18.0f > viewH + kCullPad) continue;
        WinPlatform::DrawGradientQuad(x0, sy - 13.0f, x1 - x0, 13.0f,
                                      { 0.18f, 0.22f, 0.21f, 0.0f },
                                      { 0.18f, 0.22f, 0.21f, 0.56f });
        DrawCalligraphyEdge(true, sy, x0 - 0.4f, x1 + 0.4f, e.a, e.seed, -1.0f, contourInk);
    }

    for (const auto& e : m_leftEdges) {
        float sx = e.fixedCoord - camX;
        float y0 = e.a - camY;
        float y1 = e.b - camY;
        if (sx + 14.0f < -kCullPad || sx - 6.0f > viewW + kCullPad || y1 < -kCullPad || y0 > viewH + kCullPad) continue;
        WinPlatform::DrawGradientQuadH(sx + 1.0f, y0, 9.0f, y1 - y0,
                                       { 0.24f, 0.29f, 0.28f, 0.46f },
                                       { 0.24f, 0.29f, 0.28f, 0.0f });
        DrawCalligraphyEdge(false, sx, y0 - 0.4f, y1 + 0.4f, e.a, e.seed, +1.0f, contourInk);
    }

    for (const auto& e : m_rightEdges) {
        float sx = e.fixedCoord - camX;
        float y0 = e.a - camY;
        float y1 = e.b - camY;
        if (sx + 6.0f < -kCullPad || sx - 14.0f > viewW + kCullPad || y1 < -kCullPad || y0 > viewH + kCullPad) continue;
        WinPlatform::DrawGradientQuadH(sx - 10.0f, y0, 9.0f, y1 - y0,
                                       { 0.24f, 0.29f, 0.28f, 0.0f },
                                       { 0.24f, 0.29f, 0.28f, 0.46f });
        DrawCalligraphyEdge(false, sx, y0 - 0.4f, y1 + 0.4f, e.a, e.seed, -1.0f, contourInk);
    }

    // Pass B2: convex corner chiseled bevel shadows & calligraphy brush-turn knots
    const Color4 bevelDark{ 0.14f, 0.20f, 0.20f, 0.42f };
    const Color4 bevelZero{ 0.14f, 0.20f, 0.20f, 0.0f };
    const Color4 knotInk{ 0.07f, 0.08f, 0.08f, 0.94f };
    for (const auto& c : m_corners) {
        float cx = c.x - camX;
        float cy = c.y - camY;
        if (cx < -24.0f || cx > viewW + 24.0f || cy < -24.0f || cy > viewH + 24.0f) continue;
        const float ix = (c.cornerType == 0 || c.cornerType == 2) ? 1.0f : -1.0f;
        const float iy = (c.cornerType == 0 || c.cornerType == 1) ? 1.0f : -1.0f;
        const float leg = 7.0f + (float)((c.seed < 0 ? -c.seed : c.seed) % 4);
        WinPlatform::DrawTriangle(cx, cy, bevelDark,
                                  cx + ix * leg, cy, bevelZero,
                                  cx, cy + iy * leg, bevelZero);
        WinPlatform::DrawTriangle(cx - ix * 0.6f, cy - iy * 0.6f,
                                  cx + ix * 4.0f, cy - iy * 0.2f,
                                  cx - ix * 0.2f, cy + iy * 4.0f,
                                  knotInk);
    }
    (void)globalTime;
}

void InkEngineRenderer::DrawOccluderGeometry(const std::vector<GameRect>& rects,
                                             float camX, float camY, float viewW, float viewH) const {
    constexpr float kCullPad = 140.0f;
    // Pass 1: Active dynamic solid platforms / gates / yin-yang solids (R=1.0 shadow caster, G=0.28 subtle metallic relief)
    const Color4 dynOccCol{ 1.0f, 0.28f, 0.0f, 1.0f };
    for (const auto& r : rects) {
        if (!r.active || !r.visible || !r.isSolid || r.rectColor.a <= 0.25f) continue;
        if (IsStaticCliffRect(r)) continue;
        const float sx = r.x1 - camX;
        const float sy = r.y1 - camY;
        const float w = r.Width();
        const float h = r.Height();
        if (w < 6.0f || h < 6.0f) continue;
        if (sx + w < -kCullPad || sx > viewW + kCullPad || sy + h < -kCullPad || sy > viewH + kCullPad) continue;
        const float topInset = std::min(2.0f, h * 0.2f);
        WinPlatform::DrawQuad(sx, sy + topInset, w, h - topInset, dynOccCol);
    }
    // Pass 2: Cached static cliff masonry (R=1.0 full shadow/god-ray blocker, G=1.0 world-space brick-bevel normal + wet specular)
    const Color4 cliffOccCol{ 1.0f, 1.0f, 0.0f, 1.0f };
    for (size_t idx : m_staticSolidIndices) {
        const GameRect& r = rects[idx];
        if (!r.active || !r.visible || r.rectColor.a <= 0.25f) continue;
        const float sx = r.x1 - camX;
        const float sy = r.y1 - camY;
        const float w = r.Width();
        const float h = r.Height();
        if (w < 4.0f || h < 4.0f) continue;
        if (sx + w < -kCullPad || sx > viewW + kCullPad || sy + h < -kCullPad || sy > viewH + kCullPad) continue;
        const float topInset = std::min(2.2f, h * 0.18f);
        WinPlatform::DrawQuad(sx, sy + topInset, w, h - topInset, cliffOccCol);
    }
}

int InkEngineRenderer::CollectReflectPlanes(const std::vector<GameRect>& rects,
                                            float camX, float camY, float viewW, float viewH,
                                            ShaderReflectPlane* outPlanes, int maxPlanes) const {
    if (!outPlanes || maxPlanes <= 0 || viewW <= 1.0f || viewH <= 1.0f) return 0;

    auto querySlabThick = [&](float wx, float topY) -> float {
        float maxThick = 0.0f;
        for (size_t idx : m_staticSolidIndices) {
            const GameRect& r = rects[idx];
            if (!r.active || !r.visible || r.rectColor.a <= 0.002f) continue;
            if (wx >= r.x1 - 2.0f && wx <= r.x2 + 2.0f &&
                topY >= r.y1 - 3.0f && topY <= r.y2 - 2.0f) {
                const float t = r.y2 - topY;
                if (t > maxThick) maxThick = t;
            }
        }
        return maxThick;
    };

    const bool isGlossy = (m_mood == 4 || m_mood == 7 || m_mood == 8 || m_mood == 13);
    const float baseStr = (m_mood == 11)               ? 0.64f
                        : (m_mood == 12)               ? 0.58f
                        : (m_mood == 13)               ? 0.54f
                        : (m_mood == 10)               ? 0.46f
                        : (m_mood == 2 || m_mood == 3) ? 0.62f
                        : (m_mood == 6 || m_mood == 9) ? 0.56f
                        : (m_mood == 7)                ? 0.52f
                        : (m_mood == 4 || m_mood == 8) ? 0.42f
                        : (m_mood == 1)                ? 0.46f : 0.40f;
    const float rough = (m_mood == 13) ? 0.12f
                      : (m_mood == 12) ? 0.16f
                      : (m_mood == 11) ? 0.20f
                      : (m_mood == 10) ? 0.22f
                      : (isGlossy ? 0.14f : ((m_mood == 2 || m_mood == 3 || m_mood == 6) ? 0.22f : 0.24f));
    const float waveSc = (m_mood == 11)               ? 1.32f
                       : (m_mood == 10)               ? 0.92f
                       : (m_mood == 12)               ? 0.68f
                       : (m_mood == 13)               ? 0.52f
                       : (m_mood == 2 || m_mood == 3) ? 1.25f
                       : (m_mood == 6 || m_mood == 9) ? 1.05f
                       : (isGlossy ? 0.58f : 0.85f);
    const float kind = (m_mood == 7 || m_mood == 4 || m_mood == 13) ? 2.0f : 0.0f;

    struct Cand {
        ShaderReflectPlane plane;
        float score;
    };
    Cand cands[64]{};
    int candCount = 0;

    for (const auto& e : m_topEdges) {
        const float visA = std::max(e.a + 1.5f, camX - 2.0f);
        const float visB = std::min(e.b - 1.5f, camX + viewW + 2.0f);
        const float visW = visB - visA;
        if (visW < 18.0f) continue;
        const float sy = e.fixedCoord - camY;
        if (sy > viewH - 2.0f || sy + 80.0f < 0.0f) continue;

        // Sample thickness across span so thin floating ledges stay tightly clamped inside their slab
        float thickMin = querySlabThick((visA + visB) * 0.5f, e.fixedCoord + 2.0f);
        if (visW > 90.0f) {
            float tL = querySlabThick(visA + visW * 0.22f, e.fixedCoord + 2.0f);
            float tR = querySlabThick(visA + visW * 0.78f, e.fixedCoord + 2.0f);
            if (tL > 6.0f) thickMin = std::min(thickMin, tL);
            if (tR > 6.0f) thickMin = std::min(thickMin, tR);
        }
        const float reflDepth = std::min(78.0f, std::max(0.0f, thickMin - 3.5f));
        if (reflDepth < 8.0f) continue;

        const float u0 = std::max(0.0f, std::min(1.0f, (visA - camX) / viewW));
        const float u1 = std::max(0.0f, std::min(1.0f, (visB - camX) / viewW));
        const float vTop = std::max(0.0f, std::min(1.0f, (e.fixedCoord + 1.5f - camY) / viewH));
        const float vBot = std::max(0.0f, std::min(1.0f, (e.fixedCoord + reflDepth - camY) / viewH));
        if (u1 <= u0 + 0.005f || vBot <= vTop + 0.006f) continue;

        if (candCount < 64) {
            ShaderReflectPlane p{};
            p.u0 = u0; p.vTop = vTop; p.u1 = u1; p.vBot = vBot;
            p.strength = baseStr * (thickMin < 28.0f ? 0.65f : 1.0f);
            p.roughness = rough;
            p.waveScale = waveSc;
            p.kind = kind;
            cands[candCount++] = { p, visW * reflDepth };
        }
    }
    if (candCount > maxPlanes) {
        std::sort(cands, cands + candCount, [](const Cand& a, const Cand& b) { return a.score > b.score; });
        candCount = maxPlanes;
    }
    for (int i = 0; i < candCount; ++i) {
        outPlanes[i] = cands[i].plane;
    }
    return candCount;
}

void InkEngineRenderer::RebuildStaticTerrainCache(const std::vector<GameRect>& rects) const {
    m_terrainChunks.clear();
    m_animCircuits.clear();
    m_bakedMood = m_mood;
    m_bakedDirty = false;
    if (m_staticSolidIndices.empty() && m_topEdges.empty() && m_botEdges.empty() &&
        m_leftEdges.empty() && m_rightEdges.empty()) {
        return;
    }

    const bool isDusk = (m_mood == 1);
    const bool isNight = (m_mood == 2);
    const bool isBloodMoon = (m_mood == 3);
    const bool isCyberDark = (m_mood == 1 || m_mood == 2 || m_mood == 3 || m_mood == 6 || m_mood == 9 ||
                              m_mood == 11 || m_mood == 12 || m_mood == 13);
    const Color4 mossGrad = (m_mood == 13) ? Color4{ 0.46f, 0.42f, 0.82f, 0.34f }
                          : (m_mood == 12) ? Color4{ 0.86f, 0.28f, 0.10f, 0.42f }
                          : (m_mood == 11) ? Color4{ 0.10f, 0.72f, 0.80f, 0.40f }
                          : (m_mood == 10) ? Color4{ 0.18f, 0.64f, 0.42f, 0.36f }
                          : (m_mood == 9)  ? Color4{ 0.72f, 0.32f, 0.94f, 0.34f }
                          : (m_mood == 8)  ? Color4{ 0.96f, 0.76f, 0.30f, 0.30f }
                          : (m_mood == 7)  ? Color4{ 0.42f, 0.88f, 0.98f, 0.30f }
                          : (m_mood == 4)  ? Color4{ 0.96f, 0.84f, 0.46f, 0.28f }
                          : (m_mood == 5)  ? Color4{ 0.96f, 0.58f, 0.66f, 0.32f }
                          : (m_mood == 6)  ? Color4{ 0.16f, 0.72f, 0.60f, 0.36f }
                          : isBloodMoon    ? Color4{ 0.52f, 0.14f, 0.15f, 0.42f }
                          : (isNight       ? Color4{ 0.20f, 0.34f, 0.44f, 0.42f }
                          : (isDusk        ? Color4{ 0.78f, 0.42f, 0.20f, 0.46f }
                                           : Color4{ 0.16f, 0.44f, 0.37f, 0.44f }));
    const Color4 mossLip  = (m_mood == 13) ? Color4{ 0.98f, 0.86f, 0.48f, 0.86f }
                          : (m_mood == 12) ? Color4{ 1.00f, 0.56f, 0.16f, 0.88f }
                          : (m_mood == 11) ? Color4{ 0.16f, 0.98f, 1.00f, 0.86f }
                          : (m_mood == 10) ? Color4{ 0.28f, 0.90f, 0.58f, 0.80f }
                          : (m_mood == 9)  ? Color4{ 0.92f, 0.42f, 1.00f, 0.86f }
                          : (m_mood == 8)  ? Color4{ 0.98f, 0.78f, 0.24f, 0.84f }
                          : (m_mood == 7)  ? Color4{ 0.32f, 0.94f, 1.0f, 0.82f }
                          : (m_mood == 4)  ? Color4{ 0.98f, 0.82f, 0.30f, 0.80f }
                          : (m_mood == 5)  ? Color4{ 0.96f, 0.44f, 0.56f, 0.76f }
                          : (m_mood == 6)  ? Color4{ 0.24f, 1.0f, 0.80f, 0.76f }
                          : isBloodMoon    ? Color4{ 0.96f, 0.20f, 0.30f, 0.68f }
                          : (isNight       ? Color4{ 0.14f, 0.94f, 1.0f, 0.66f }
                          : (isDusk        ? Color4{ 1.0f, 0.34f, 0.62f, 0.64f }
                                           : Color4{ 0.12f, 0.88f, 0.94f, 0.54f }));
    const Color4 neonRim  = (m_mood == 13) ? Color4{ 0.98f, 0.92f, 0.66f, 0.90f }
                          : (m_mood == 12) ? Color4{ 1.00f, 0.62f, 0.20f, 0.90f }
                          : (m_mood == 11) ? Color4{ 0.18f, 0.98f, 1.00f, 0.90f }
                          : (m_mood == 10) ? Color4{ 0.46f, 0.96f, 0.66f, 0.78f }
                          : (m_mood == 9)  ? Color4{ 0.96f, 0.42f, 1.00f, 0.86f }
                          : (m_mood == 8)  ? Color4{ 1.0f, 0.92f, 0.56f, 0.92f }
                          : (m_mood == 7)  ? Color4{ 0.88f, 0.98f, 1.0f, 0.90f }
                          : (m_mood == 4)  ? Color4{ 0.98f, 0.76f, 0.24f, 0.88f }
                          : (m_mood == 5)  ? Color4{ 0.98f, 0.40f, 0.54f, 0.80f }
                          : (m_mood == 6)  ? Color4{ 0.20f, 1.0f, 0.76f, 0.86f }
                          : isBloodMoon    ? Color4{ 1.0f, 0.18f, 0.34f, 0.84f }
                          : (isNight       ? Color4{ 0.10f, 0.96f, 1.0f, 0.80f }
                          : (isDusk        ? Color4{ 1.0f, 0.28f, 0.58f, 0.72f }
                                           : Color4{ 0.08f, 0.88f, 0.96f, 0.60f }));
    const Color4 coreTop = (m_mood == 13) ? Color4{ 0.12f, 0.13f, 0.26f, 0.88f }
                         : (m_mood == 12) ? Color4{ 0.12f, 0.08f, 0.08f, 0.92f }
                         : (m_mood == 11) ? Color4{ 0.08f, 0.19f, 0.26f, 0.88f }
                         : (m_mood == 10) ? Color4{ 0.24f, 0.36f, 0.32f, 0.80f }
                         : (m_mood == 9)  ? Color4{ 0.14f, 0.09f, 0.24f, 0.86f }
                         : (m_mood == 8)  ? Color4{ 0.60f, 0.50f, 0.37f, 0.76f }
                         : (m_mood == 7)  ? Color4{ 0.46f, 0.58f, 0.69f, 0.74f }
                         : (m_mood == 4)  ? Color4{ 0.73f, 0.72f, 0.69f, 0.78f }
                         : (m_mood == 5)  ? Color4{ 0.50f, 0.41f, 0.43f, 0.76f }
                         : (m_mood == 6)  ? Color4{ 0.08f, 0.20f, 0.21f, 0.85f }
                         : isBloodMoon    ? Color4{ 0.14f, 0.08f, 0.10f, 0.86f }
                         : (isNight       ? Color4{ 0.08f, 0.11f, 0.16f, 0.88f }
                         : (isDusk        ? Color4{ 0.15f, 0.10f, 0.12f, 0.84f }
                                          : Color4{ 0.13f, 0.20f, 0.21f, 0.78f }));
    const Color4 coreBot = (m_mood == 13) ? Color4{ 0.06f, 0.07f, 0.16f, 0.94f }
                         : (m_mood == 12) ? Color4{ 0.05f, 0.03f, 0.035f, 0.96f }
                         : (m_mood == 11) ? Color4{ 0.04f, 0.10f, 0.16f, 0.94f }
                         : (m_mood == 10) ? Color4{ 0.12f, 0.21f, 0.19f, 0.88f }
                         : (m_mood == 9)  ? Color4{ 0.07f, 0.04f, 0.14f, 0.92f }
                         : (m_mood == 8)  ? Color4{ 0.39f, 0.30f, 0.21f, 0.84f }
                         : (m_mood == 7)  ? Color4{ 0.28f, 0.38f, 0.50f, 0.82f }
                         : (m_mood == 4)  ? Color4{ 0.54f, 0.54f, 0.54f, 0.86f }
                         : (m_mood == 5)  ? Color4{ 0.31f, 0.24f, 0.27f, 0.84f }
                         : (m_mood == 6)  ? Color4{ 0.04f, 0.11f, 0.12f, 0.91f }
                         : isBloodMoon    ? Color4{ 0.06f, 0.03f, 0.05f, 0.92f }
                         : (isNight       ? Color4{ 0.03f, 0.05f, 0.09f, 0.94f }
                         : (isDusk        ? Color4{ 0.07f, 0.04f, 0.06f, 0.90f }
                                          : Color4{ 0.06f, 0.11f, 0.12f, 0.86f }));
    const Color4 mortarCol = isCyberDark ? Color4{ 0.015f, 0.020f, 0.032f, 0.66f }
                                         : Color4{ 0.12f, 0.14f, 0.17f, 0.38f };
    const Color4 brickGlint = isCyberDark ? Color4{ 0.72f, 0.86f, 0.96f, 0.08f }
                                          : Color4{ 0.98f, 0.97f, 0.92f, 0.22f };
    const Color4 inlayAccent = (m_mood == 13) ? Color4{ 0.98f, 0.84f, 0.38f, 0.38f }
                             : (m_mood == 12) ? Color4{ 1.00f, 0.42f, 0.12f, 0.42f }
                             : (m_mood == 11) ? Color4{ 0.16f, 0.94f, 0.98f, 0.34f }
                             : (m_mood == 10) ? Color4{ 0.42f, 0.88f, 0.62f, 0.28f }
                             : (m_mood == 9)  ? Color4{ 0.88f, 0.38f, 1.00f, 0.34f }
                             : (m_mood == 8)  ? Color4{ 0.98f, 0.78f, 0.28f, 0.32f }
                             : (m_mood == 7)  ? Color4{ 0.42f, 0.94f, 1.00f, 0.28f }
                             : (m_mood == 4)  ? Color4{ 0.96f, 0.82f, 0.36f, 0.28f }
                             : (m_mood == 5)  ? Color4{ 0.98f, 0.56f, 0.68f, 0.26f }
                             : (m_mood == 6)  ? Color4{ 0.18f, 0.96f, 0.74f, 0.32f }
                             : isBloodMoon    ? Color4{ 0.98f, 0.20f, 0.34f, 0.32f }
                             : (isNight       ? Color4{ 0.12f, 0.92f, 1.00f, 0.32f }
                             : (isDusk        ? Color4{ 1.00f, 0.38f, 0.56f, 0.28f }
                                              : Color4{ 0.28f, 0.74f, 0.68f, 0.26f }));
    const Color4 capCol = (m_mood == 13) ? Color4{ 0.22f, 0.24f, 0.42f, 0.94f }
                        : (m_mood == 12) ? Color4{ 0.20f, 0.13f, 0.12f, 0.95f }
                        : (m_mood == 11) ? Color4{ 0.14f, 0.32f, 0.40f, 0.94f }
                        : (m_mood == 10) ? Color4{ 0.36f, 0.50f, 0.44f, 0.92f }
                        : (m_mood == 9)  ? Color4{ 0.25f, 0.18f, 0.40f, 0.94f }
                        : (m_mood == 8)  ? Color4{ 0.80f, 0.70f, 0.52f, 0.92f }
                        : (m_mood == 7)  ? Color4{ 0.68f, 0.80f, 0.90f, 0.90f }
                        : (m_mood == 4)  ? Color4{ 0.88f, 0.86f, 0.81f, 0.94f }
                        : (m_mood == 5)  ? Color4{ 0.70f, 0.59f, 0.60f, 0.90f }
                        : (m_mood == 6)  ? Color4{ 0.14f, 0.34f, 0.34f, 0.94f }
                        : isBloodMoon    ? Color4{ 0.24f, 0.14f, 0.17f, 0.94f }
                        : (isNight       ? Color4{ 0.16f, 0.22f, 0.30f, 0.94f }
                        : (isDusk        ? Color4{ 0.27f, 0.18f, 0.20f, 0.92f }
                                         : Color4{ 0.22f, 0.34f, 0.33f, 0.90f }));
    const Color4 bounceCol = (m_mood == 13) ? Color4{ 0.84f, 0.80f, 1.00f, 0.24f }
                           : (m_mood == 12) ? Color4{ 1.00f, 0.36f, 0.10f, 0.42f }
                           : (m_mood == 11) ? Color4{ 0.20f, 0.96f, 0.98f, 0.30f }
                           : (m_mood == 10) ? Color4{ 0.72f, 0.94f, 0.66f, 0.24f }
                           : (m_mood == 9)  ? Color4{ 0.84f, 0.40f, 1.00f, 0.24f }
                           : (m_mood == 8)  ? Color4{ 1.00f, 0.86f, 0.48f, 0.24f }
                           : (m_mood == 7)  ? Color4{ 0.58f, 0.94f, 1.00f, 0.22f }
                           : (m_mood == 6)  ? Color4{ 0.22f, 0.96f, 0.74f, 0.24f }
                           : (m_mood == 5)  ? Color4{ 1.00f, 0.78f, 0.84f, 0.20f }
                           : (m_mood == 4)  ? Color4{ 1.00f, 0.92f, 0.68f, 0.24f }
                           : (m_mood == 3)  ? Color4{ 0.96f, 0.24f, 0.34f, 0.24f }
                           : (m_mood == 2)  ? Color4{ 0.26f, 0.74f, 1.00f, 0.24f }
                           : (m_mood == 1)  ? Color4{ 1.00f, 0.54f, 0.30f, 0.22f }
                                            : Color4{ 0.78f, 0.94f, 0.88f, 0.20f };

    auto hash2i = [](int x, int y) -> uint32_t {
        uint32_t h = (uint32_t)(x * 374761393) ^ (uint32_t)(y * 668265263);
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    };

    float worldMinX = 1e9f, worldMaxX = -1e9f;
    for (size_t idx : m_staticSolidIndices) {
        const GameRect& r = rects[idx];
        if (!r.active || !r.visible || r.rectColor.a <= 0.002f) continue;
        worldMinX = std::min(worldMinX, r.x1);
        worldMaxX = std::max(worldMaxX, r.x2);
    }
    if (worldMaxX <= worldMinX) return;

    constexpr float kChunkW = 512.0f;
    const int numChunks = std::max(1, (int)std::ceil((worldMaxX - worldMinX + 64.0f) / kChunkW));
    m_terrainChunks.resize((size_t)numChunks);
    for (int ci = 0; ci < numChunks; ++ci) {
        m_terrainChunks[(size_t)ci].minX = 1e9f;
        m_terrainChunks[(size_t)ci].maxX = -1e9f;
        m_terrainChunks[(size_t)ci].minY = 1e9f;
        m_terrainChunks[(size_t)ci].maxY = -1e9f;
    }

    auto chunkForX = [&](float wx) -> StaticTerrainChunk& {
        int ci = (int)std::floor((wx - worldMinX) / kChunkW);
        ci = std::max(0, std::min(numChunks - 1, ci));
        return m_terrainChunks[(size_t)ci];
    };
    auto pushQuadTo = [&](StaticTerrainChunk& ch, bool additive, const PrebakedQuad& q) {
        float qMinX = std::min(std::min(q.x0, q.x1), std::min(q.x2, q.x3));
        float qMaxX = std::max(std::max(q.x0, q.x1), std::max(q.x2, q.x3));
        float qMinY = std::min(std::min(q.y0, q.y1), std::min(q.y2, q.y3));
        float qMaxY = std::max(std::max(q.y0, q.y1), std::max(q.y2, q.y3));
        ch.minX = std::min(ch.minX, qMinX); ch.maxX = std::max(ch.maxX, qMaxX);
        ch.minY = std::min(ch.minY, qMinY); ch.maxY = std::max(ch.maxY, qMaxY);
        if (additive) ch.addQuads.push_back(q);
        else ch.opaqueQuads.push_back(q);
    };
    auto emitRect = [&](float x, float y, float w, float h, const Color4& c, bool additive = false) {
        if (w <= 0.0f || h <= 0.0f) return;
        StaticTerrainChunk& ch = chunkForX(x + w * 0.5f);
        pushQuadTo(ch, additive, { x, y, x + w, y, x + w, y + h, x, y + h, c, c, c, c });
    };
    auto emitGradV = [&](float x, float y, float w, float h, const Color4& topC, const Color4& botC, bool additive = false) {
        if (w <= 0.0f || h <= 0.0f) return;
        StaticTerrainChunk& ch = chunkForX(x + w * 0.5f);
        pushQuadTo(ch, additive, { x, y, x + w, y, x + w, y + h, x, y + h, topC, topC, botC, botC });
    };
    auto emitGradH = [&](float x, float y, float w, float h, const Color4& lC, const Color4& rC, bool additive = false) {
        if (w <= 0.0f || h <= 0.0f) return;
        StaticTerrainChunk& ch = chunkForX(x + w * 0.5f);
        pushQuadTo(ch, additive, { x, y, x + w, y, x + w, y + h, x, y + h, lC, rC, rC, lC });
    };
    auto emitTri = [&](float x0, float y0, const Color4& c0, float x1, float y1, const Color4& c1, float x2, float y2, const Color4& c2, bool additive = false) {
        StaticTerrainChunk& ch = chunkForX((x0 + x1 + x2) * (1.0f / 3.0f));
        pushQuadTo(ch, additive, { x0, y0, x1, y1, x2, y2, x2, y2, c0, c1, c2, c2 });
    };
    auto emitRotQuad = [&](float cx, float cy, float w, float h, float deg, const Color4& c, bool additive = false) {
        const float rad = deg * kInkDegToRad;
        const float cs = std::cos(rad), sn = std::sin(rad);
        const float hw = w * 0.5f, hh = h * 0.5f;
        const float ax = -hw * cs + hh * sn, ay = -hw * sn - hh * cs;
        const float bx =  hw * cs + hh * sn, by =  hw * sn - hh * cs;
        StaticTerrainChunk& ch = chunkForX(cx);
        pushQuadTo(ch, additive, { cx + ax, cy + ay, cx + bx, cy + by, cx - ax, cy - ay, cx - bx, cy - by, c, c, c, c });
    };

    auto querySlabThickness = [&](float wx, float topY) -> float {
        float maxThick = 0.0f;
        for (size_t idx : m_staticSolidIndices) {
            const GameRect& r = rects[idx];
            if (!r.active || !r.visible || r.rectColor.a <= 0.002f) continue;
            if (wx >= r.x1 - 2.0f && wx <= r.x2 + 2.0f && topY >= r.y1 - 3.0f && topY <= r.y2 - 2.0f) {
                maxThick = std::max(maxThick, r.y2 - topY);
            }
        }
        return maxThick;
    };

    // 0a. Pre-bake 4 Biome-Specific Structural Terrain Architectures (breaks universal 48x24 brick monoculture!)
    //   Family 0 (0, 5, 10): Woodblock Timber & Shoji Pavilion
    //   Family 1 (1, 2, 12): Cyber-Industrial Bolted Steel & Diagonal Truss
    //   Family 2 (6, 9, 11): Organic Ax-Cut Cliff Rock & Crystal Strata (ZERO rectangular brick grids!)
    //   Family 3 (3, 4, 7, 8, 13): Monumental Fluted Marble & Gilded Temple
    const int archFamily = (m_mood == 0 || m_mood == 5 || m_mood == 10) ? 0
                         : ((m_mood == 1 || m_mood == 2 || m_mood == 12) ? 1
                         : ((m_mood == 6 || m_mood == 9 || m_mood == 11) ? 2 : 3));

    for (size_t idx : m_staticSolidIndices) {
        const GameRect& r = rects[idx];
        if (!r.active || !r.visible || r.rectColor.a <= 0.002f) continue;
        const float w = r.Width(), h = r.Height();
        if (w < 12.0f || h < 10.0f) continue;
        const float ra = r.rectColor.a;
        const float inX1 = r.x1 - 0.5f, inX2 = r.x2 + 0.5f;
        const float inY1 = r.y1 - 0.5f, inY2 = r.y2 + 0.5f;
        if (inX2 <= inX1 + 2.0f || inY2 <= inY1 + 2.0f) continue;

        Color4 cTop = coreTop; cTop.a *= ra;
        Color4 cBot = coreBot; cBot.a *= ra;
        // Split wide solid fills across 512px chunk boundaries so culling stays tight
        for (float sx = inX1; sx < inX2; ) {
            const float nextBound = worldMinX + (std::floor((sx - worldMinX) / kChunkW) + 1.0f) * kChunkW;
            const float segX2 = std::min(inX2, std::max(sx + 64.0f, nextBound));
            emitGradV(sx, inY1, segX2 - sx, inY2 - inY1, cTop, cBot);
            sx = segX2;
        }

        if (h < 18.0f) continue;

        if (archFamily == 0) {
            // FAMILY A — Woodblock Timber & Shoji Pavilion (Dawn 0, SakuraDay 5, BambooMist 10)
            // Architectural zoning: upper 1-2 stories = shoji lattice gallery; mid story = heavy horizontal cedar wainscoting;
            // deep base rows (rowFromTop >= 3) = solid dressed mountain stone foundation plinth blocks!
            const Color4 beamDark = (m_mood == 5)  ? Color4{ 0.22f, 0.12f, 0.14f, 0.92f * ra }
                                  : (m_mood == 10) ? Color4{ 0.10f, 0.19f, 0.15f, 0.92f * ra }
                                                   : Color4{ 0.14f, 0.13f, 0.11f, 0.90f * ra };
            const Color4 beamHi   = (m_mood == 5)  ? Color4{ 0.54f, 0.36f, 0.38f, 0.42f * ra }
                                  : (m_mood == 10) ? Color4{ 0.34f, 0.54f, 0.42f, 0.40f * ra }
                                                   : Color4{ 0.46f, 0.40f, 0.32f, 0.40f * ra };
            const Color4 shojiTop = (m_mood == 5)  ? Color4{ 0.96f, 0.88f, 0.86f, 0.28f * ra }
                                  : (m_mood == 10) ? Color4{ 0.84f, 0.95f, 0.88f, 0.25f * ra }
                                                   : Color4{ 0.95f, 0.92f, 0.84f, 0.25f * ra };
            const Color4 shojiBot = (m_mood == 5)  ? Color4{ 0.68f, 0.54f, 0.56f, 0.14f * ra }
                                  : (m_mood == 10) ? Color4{ 0.46f, 0.64f, 0.54f, 0.14f * ra }
                                                   : Color4{ 0.62f, 0.64f, 0.58f, 0.14f * ra };
            const Color4 muntinC  = { beamDark.r * 0.95f, beamDark.g * 0.95f, beamDark.b * 0.95f, 0.56f * ra };
            const Color4 wainscot = { beamDark.r * 0.78f, beamDark.g * 0.82f, beamDark.b * 0.80f, 0.44f * ra };
            const Color4 foundStn = { coreBot.r * 0.76f, coreBot.g * 0.78f, coreBot.b * 0.82f, 0.56f * ra };

            constexpr float kBayW = 56.0f;
            constexpr float kBayH = 42.0f;
            const int rowStart = (int)std::floor(inY1 / kBayH);
            const int rowEnd   = (int)std::floor(inY2 / kBayH);
            const int colStart = (int)std::floor(inX1 / kBayW);
            const int colEnd   = (int)std::floor(inX2 / kBayW);
            const float timberZoneBot = std::min(inY2, (float)(rowStart + 3) * kBayH);

            if (h >= 34.0f) {
                for (int row = rowStart; row <= rowEnd; ++row) {
                    const int rowFromTop = row - rowStart;
                    const float ry1 = std::max(inY1 + 7.0f, (float)row * kBayH + 6.0f);
                    const float ry2 = std::min(inY2 - 4.0f, (float)(row + 1) * kBayH - 1.5f);
                    const float sh = ry2 - ry1;
                    if (sh < 10.0f) continue;

                    if (rowFromTop <= 1) {
                        // Upper 1-2 stories beneath eave: authentic recessed translucent shoji lattice gallery
                        for (int col = colStart; col <= colEnd; ++col) {
                            const float rx1 = std::max(inX1 + 5.0f, (float)col * kBayW + 5.5f);
                            const float rx2 = std::min(inX2 - 5.0f, (float)(col + 1) * kBayW - 1.5f);
                            const float sw = rx2 - rx1;
                            if (sw < 18.0f) continue;
                            const uint32_t hv = hash2i(col, row + 10);
                            if ((hv % 4u) != 0u) {
                                emitGradV(rx1, ry1, sw, sh, shojiTop, shojiBot);
                                emitRect(rx1, ry1 + sh * 0.50f - 0.55f, sw, 1.1f, muntinC);
                                emitRect(rx1 + sw * 0.34f - 0.55f, ry1, 1.1f, sh, muntinC);
                                emitRect(rx1 + sw * 0.67f - 0.55f, ry1, 1.1f, sh, muntinC);
                            } else {
                                // Solid lacquered timber panel bay alternating rhythmically with shoji bays
                                emitRect(rx1, ry1, sw, sh, wainscot);
                                emitRect(rx1, ry1 + sh * 0.50f, sw, 1.2f, { mortarCol.r, mortarCol.g, mortarCol.b, 0.45f * ra });
                            }
                        }
                    } else if (rowFromTop == 2) {
                        // Mid story: heavy horizontal dark lacquered cedar plank wainscoting
                        for (float sx = inX1; sx < inX2; ) {
                            const float nextBound = worldMinX + (std::floor((sx - worldMinX) / kChunkW) + 1.0f) * kChunkW;
                            const float segX2 = std::min(inX2, std::max(sx + 64.0f, nextBound));
                            emitRect(sx, ry1 - 1.0f, segX2 - sx, sh + 2.0f, wainscot);
                            for (float py = ry1 + 9.0f; py < ry2 - 2.0f; py += 10.5f) {
                                emitRect(sx, py, segX2 - sx, 1.4f, { 0.02f, 0.03f, 0.03f, 0.50f * ra });
                                emitRect(sx, py + 1.4f, segX2 - sx, 0.9f, { beamHi.r, beamHi.g, beamHi.b, 0.24f * ra });
                            }
                            sx = segX2;
                        }
                    } else {
                        // Deep lower foundation (rowFromTop >= 3): solid dressed mountain stone foundation plinths
                        const float fStag = ((row & 1) != 0) ? 32.0f : 0.0f;
                        const int fColS = (int)std::floor((inX1 - fStag) / 64.0f);
                        const int fColE = (int)std::floor((inX2 - fStag) / 64.0f);
                        for (float sx = inX1; sx < inX2; ) {
                            const float nextBound = worldMinX + (std::floor((sx - worldMinX) / kChunkW) + 1.0f) * kChunkW;
                            const float segX2 = std::min(inX2, std::max(sx + 64.0f, nextBound));
                            emitRect(sx, ry1 - 2.0f, segX2 - sx, sh + 3.5f, foundStn);
                            emitRect(sx, ry1 - 2.0f, segX2 - sx, 1.5f, { mortarCol.r, mortarCol.g, mortarCol.b, 0.52f * ra });
                            emitRect(sx, ry1 - 0.5f, segX2 - sx, 1.0f, { brickGlint.r, brickGlint.g, brickGlint.b, 0.45f * ra });
                            sx = segX2;
                        }
                        for (int fc = fColS; fc <= fColE; ++fc) {
                            const float rawFx = (float)fc * 64.0f + fStag;
                            const float fx1 = std::max(inX1, rawFx);
                            const float fx2 = std::min(inX2, rawFx + 64.0f);
                            const float fw = fx2 - fx1;
                            if (fw < 6.0f) continue;
                            const uint32_t hv = hash2i(fc, row + 89);
                            if ((hv % 3u) == 0u) emitRect(fx1, ry1, fw, sh, { 0.0f, 0.0f, 0.0f, 0.10f * ra });
                            else if ((hv % 3u) == 1u) emitRect(fx1, ry1, fw, sh, { 1.0f, 1.0f, 1.0f, 0.045f * ra });
                            if (rawFx > inX1 + 3.0f && rawFx < inX2 - 3.0f) {
                                emitRect(rawFx, ry1 - 1.5f, 1.5f, sh + 3.0f, { mortarCol.r, mortarCol.g, mortarCol.b, 0.54f * ra });
                            }
                        }
                    }
                }
            }

            // Horizontal lacquered cedar sill & lintel beams across upper timber/wainscot stories (+ heavy foundation sill!)
            for (int row = rowStart; row <= rowEnd; ++row) {
                const int rowFromTop = row - rowStart;
                if (rowFromTop > 3) break;
                const float by = (float)row * kBayH;
                if (by > inY1 + 5.0f && by < inY2 - 4.0f) {
                    const float beamH = (rowFromTop == 3) ? 7.0f : 5.4f;
                    for (float sx = inX1; sx < inX2; ) {
                        const float nextBound = worldMinX + (std::floor((sx - worldMinX) / kChunkW) + 1.0f) * kChunkW;
                        const float segX2 = std::min(inX2, std::max(sx + 64.0f, nextBound));
                        emitRect(sx, by, segX2 - sx, beamH, beamDark);
                        emitRect(sx, by, segX2 - sx, 1.2f, beamHi);
                        emitRect(sx, by + beamH, segX2 - sx, 1.6f, { 0.02f, 0.03f, 0.03f, 0.42f * ra });
                        sx = segX2;
                    }
                }
            }
            // Vertical structural timber posts every 56px ONLY down to the stone foundation sill (never cutting through plinth stone!)
            const float postH = timberZoneBot - (inY1 + 2.0f);
            if (postH > 8.0f) {
                for (int col = colStart; col <= colEnd; ++col) {
                    const float px = (float)col * kBayW;
                    if (px <= inX1 + 3.0f || px >= inX2 - 5.0f) continue;
                    emitRect(px, inY1 + 2.0f, 5.2f, postH, beamDark);
                    emitRect(px + 0.8f, inY1 + 2.0f, 1.2f, postH, beamHi);
                }
            }
        } else if (archFamily == 1) {
            // FAMILY B — Cyber-Industrial Bolted Steel & Diagonal Truss (Dusk 1, StormNight 2, VolcanicForge 12)
            // Forged bolted 48x48 armor plates + high-contrast brushed-steel X-trusses + sparse continuous conduit pipes!
            constexpr float kPlate = 48.0f;
            const Color4 seamC  = { 0.01f, 0.015f, 0.025f, 0.84f * ra };
            const Color4 specC  = (m_mood == 12) ? Color4{ 0.92f, 0.58f, 0.38f, 0.20f * ra }
                                : (m_mood == 1)  ? Color4{ 0.94f, 0.64f, 0.72f, 0.16f * ra }
                                                 : Color4{ 0.56f, 0.84f, 0.98f, 0.20f * ra };
            const Color4 trussFlange = { 0.015f, 0.02f, 0.03f, 0.92f * ra };
            const Color4 trussWeb    = (m_mood == 12) ? Color4{ 0.21f, 0.17f, 0.18f, 0.90f * ra }
                                     : (m_mood == 1)  ? Color4{ 0.22f, 0.17f, 0.22f, 0.88f * ra }
                                                      : Color4{ 0.15f, 0.21f, 0.29f, 0.90f * ra };
            const Color4 trussBevel  = (m_mood == 12) ? Color4{ 0.66f, 0.64f, 0.68f, 0.34f * ra }
                                     : (m_mood == 1)  ? Color4{ 0.74f, 0.68f, 0.78f, 0.30f * ra }
                                                      : Color4{ 0.58f, 0.80f, 0.94f, 0.34f * ra };
            const Color4 rivetD = { 0.01f, 0.015f, 0.025f, 0.90f * ra };
            const Color4 rivetH = { std::min(1.0f, specC.r + 0.22f), std::min(1.0f, specC.g + 0.22f), std::min(1.0f, specC.b + 0.22f), 0.42f * ra };

            const int rowStart = (int)std::floor(inY1 / kPlate);
            const int rowEnd   = (int)std::floor(inY2 / kPlate);
            const int colStart = (int)std::floor(inX1 / kPlate);
            const int colEnd   = (int)std::floor(inX2 / kPlate);

            for (int row = rowStart; row <= rowEnd; ++row) {
                const float rawY1 = (float)row * kPlate;
                const float py1 = std::max(inY1, rawY1);
                const float py2 = std::min(inY2, rawY1 + kPlate);
                const float ph = py2 - py1;
                if (ph < 4.0f) continue;

                // Continuous recessed horizontal power/molten conduit channel on sparse structural rows (~25%)
                const bool hasHorizPipe = (h >= 40.0f && ph >= 28.0f && ((row & 3) == 1));
                if (hasHorizPipe) {
                    const float pipeY = py1 + ph * 0.50f;
                    Color4 pipeGlow = inlayAccent;
                    pipeGlow.a = (m_mood == 12 ? 0.56f : 0.48f) * ra;
                    for (float sx = inX1 + 2.0f; sx < inX2 - 2.0f; ) {
                        const float nextBound = worldMinX + (std::floor((sx - worldMinX) / kChunkW) + 1.0f) * kChunkW;
                        const float segX2 = std::min(inX2 - 2.0f, std::max(sx + 64.0f, nextBound));
                        emitRect(sx, pipeY - 3.2f, segX2 - sx, 6.4f, { 0.01f, 0.015f, 0.025f, 0.68f * ra });
                        emitRect(sx, pipeY - 1.3f, segX2 - sx, 2.6f, pipeGlow, true);
                        emitRect(sx, pipeY - 0.5f, segX2 - sx, 1.0f, { 1.00f, 0.94f, 0.78f, 0.32f * ra }, true);
                        sx = segX2;
                    }
                }

                if (rawY1 > inY1 + 3.0f && rawY1 < inY2 - 2.0f) {
                    for (float sx = inX1; sx < inX2; ) {
                        const float nextBound = worldMinX + (std::floor((sx - worldMinX) / kChunkW) + 1.0f) * kChunkW;
                        const float segX2 = std::min(inX2, std::max(sx + 64.0f, nextBound));
                        emitRect(sx, rawY1, segX2 - sx, 1.8f, seamC);
                        if (rawY1 + 3.0f < inY2) emitRect(sx, rawY1 + 1.8f, segX2 - sx, 1.2f, specC);
                        sx = segX2;
                    }
                }

                for (int col = colStart; col <= colEnd; ++col) {
                    const float rawX1 = (float)col * kPlate;
                    const float px1 = std::max(inX1, rawX1);
                    const float px2 = std::min(inX2, rawX1 + kPlate);
                    const float pw = px2 - px1;
                    if (pw < 4.0f) continue;

                    const uint32_t hv = hash2i(col, row + 31);
                    const int tone = (int)(hv % 4u);
                    if (tone == 0) {
                        emitRect(px1, py1, pw, ph, { 1.0f, 1.0f, 1.0f, 0.045f * ra });
                    } else if (tone == 1) {
                        emitRect(px1, py1, pw, ph, { 0.0f, 0.0f, 0.0f, 0.16f * ra });
                    }
                    if (rawX1 > inX1 + 3.0f && rawX1 < inX2 - 2.0f) {
                        emitRect(rawX1, py1, 1.8f, ph, seamC);
                        if (rawX1 + 3.0f < inX2) emitRect(rawX1 + 1.8f, py1, 1.0f, ph, specC);
                    }

                    // Sparse vertical recessed power conduit shaft (~20% of columns, running behind trusses)
                    const bool hasVertPipe = (h >= 44.0f && pw >= 32.0f && ((col % 5) == 2));
                    if (hasVertPipe) {
                        const float pipeX = px1 + pw * 0.50f;
                        Color4 pipeGlow = inlayAccent;
                        pipeGlow.a = (m_mood == 12 ? 0.50f : 0.44f) * ra;
                        emitRect(pipeX - 3.0f, py1 + 2.0f, 6.0f, ph - 4.0f, { 0.01f, 0.015f, 0.025f, 0.62f * ra });
                        emitRect(pipeX - 1.2f, py1 + 2.0f, 2.4f, ph - 4.0f, pipeGlow, true);
                    }

                    // High-contrast brushed-steel diagonal X-truss girder bays (clearly readable metallic steel relief!)
                    if (h >= 40.0f && pw >= 34.0f && ph >= 32.0f && ((col + row) & 1) == 0) {
                        const float mcx = px1 + pw * 0.5f;
                        const float mcy = py1 + ph * 0.5f;
                        const float diagL = std::hypot(pw - 8.0f, ph - 8.0f);
                        const float diagA = std::atan2(ph - 8.0f, pw - 8.0f) * kInkRadToDeg;
                        // Recessed dark truss bay well (drawn softly if pipe runs through so pipe remains visible behind X!)
                        emitRect(px1 + 4.5f, py1 + 4.5f, pw - 9.0f, ph - 9.0f,
                                 { 0.01f, 0.015f, 0.025f, (hasHorizPipe || hasVertPipe) ? (0.20f * ra) : (0.44f * ra) });
                        if (hasHorizPipe && (hv & 3u) == 0u) {
                            const float pPhase = (float)((hv >> 12) & 255u) / 256.0f;
                            m_animCircuits.push_back({ px1 + 6.0f, mcy, pw - 12.0f, 0.0f, pPhase, ra });
                        }
                        // Crossing forged steel X-girders with dark flange, gunmetal web, cool brushed-steel bevel & central hub plate
                        emitRotQuad(mcx, mcy, diagL, 6.0f,  diagA, trussFlange);
                        emitRotQuad(mcx, mcy, diagL, 6.0f, -diagA, trussFlange);
                        emitRotQuad(mcx, mcy, diagL, 4.0f,  diagA, trussWeb);
                        emitRotQuad(mcx, mcy, diagL, 4.0f, -diagA, trussWeb);
                        emitRotQuad(mcx - 0.5f, mcy - 0.8f, diagL * 0.96f, 1.3f,  diagA, trussBevel);
                        emitRotQuad(mcx - 0.5f, mcy - 0.8f, diagL * 0.96f, 1.3f, -diagA, trussBevel);
                        emitRect(mcx - 4.0f, mcy - 4.0f, 8.0f, 8.0f, trussFlange);
                        emitRect(mcx - 2.6f, mcy - 2.6f, 5.2f, 5.2f, trussWeb);
                        emitRect(mcx - 2.6f, mcy - 2.6f, 5.2f, 1.1f, trussBevel);
                    } else if (m_mood == 12 && !hasHorizPipe && !hasVertPipe && pw >= 26.0f && ph >= 22.0f && (hv % 9u) == 0u) {
                        // VolcanicForge: ultra-sparse organic molten hairline crack (~11% of non-truss plates)
                        const float vx = px1 + pw * 0.22f;
                        const float vy = py1 + ph * 0.52f;
                        const float vLen = pw * 0.54f;
                        const float vAng = ((hv & 8u) != 0u) ? 20.0f : -22.0f;
                        emitRotQuad(vx + vLen * 0.5f, vy, vLen, 1.5f, vAng, { 1.00f, 0.38f, 0.12f, 0.60f * ra });
                        emitRotQuad(vx + vLen * 0.5f, vy, vLen * 0.68f, 0.85f, vAng, { 1.00f, 0.84f, 0.30f, 0.44f * ra }, true);
                    }

                    // 4 tiny metallic corner rivets per bolted steel plate
                    if (pw >= 26.0f && ph >= 24.0f) {
                        const float rxL = px1 + 4.5f, rxR = px2 - 6.7f;
                        const float ryT = py1 + 4.5f, ryB = py2 - 6.7f;
                        emitRect(rxL, ryT, 2.2f, 2.2f, rivetD); emitRect(rxL, ryT, 1.1f, 1.1f, rivetH);
                        emitRect(rxR, ryT, 2.2f, 2.2f, rivetD); emitRect(rxR, ryT, 1.1f, 1.1f, rivetH);
                        emitRect(rxL, ryB, 2.2f, 2.2f, rivetD); emitRect(rxL, ryB, 1.1f, 1.1f, rivetH);
                        emitRect(rxR, ryB, 2.2f, 2.2f, rivetD); emitRect(rxR, ryB, 1.1f, 1.1f, rivetH);
                    }
                }
            }
        } else if (archFamily == 2) {
            // FAMILY C — Organic Ax-Cut Cliff Rock & Multi-Facet Crystal Clusters (JadeGorge 6, CrystalCavern 9, SunkenShrine 11)
            // ZERO rectangular brick grids & ZERO repeating checkerboard triangles: broad hash-jittered overlapping rock strata slabs
            // (64..112px wide slanted polygons) + sparse multi-shard polygonal crystal clusters (~18% of seams)!
            const Color4 slabShade = { 0.010f, 0.022f, 0.038f, 0.48f * ra };
            const Color4 slabDark  = (m_mood == 11) ? Color4{ 0.04f, 0.14f, 0.22f, 0.42f * ra }
                                   : (m_mood == 9)  ? Color4{ 0.12f, 0.06f, 0.22f, 0.42f * ra }
                                                    : Color4{ 0.04f, 0.14f, 0.14f, 0.42f * ra };
            const Color4 slabMid   = (m_mood == 11) ? Color4{ 0.11f, 0.34f, 0.42f, 0.32f * ra }
                                   : (m_mood == 9)  ? Color4{ 0.28f, 0.16f, 0.46f, 0.32f * ra }
                                                    : Color4{ 0.11f, 0.34f, 0.30f, 0.32f * ra };
            const Color4 slabLit   = (m_mood == 11) ? Color4{ 0.26f, 0.84f, 0.94f, 0.16f * ra }
                                   : (m_mood == 9)  ? Color4{ 0.78f, 0.46f, 1.00f, 0.16f * ra }
                                                    : Color4{ 0.28f, 0.86f, 0.70f, 0.16f * ra };
            const Color4 crysFaceL = (m_mood == 11) ? Color4{ 0.34f, 0.98f, 1.00f, 0.88f * ra }
                                   : (m_mood == 9)  ? Color4{ 0.94f, 0.56f, 1.00f, 0.88f * ra }
                                                    : Color4{ 0.34f, 1.00f, 0.80f, 0.88f * ra };
            const Color4 crysFaceD = (m_mood == 11) ? Color4{ 0.06f, 0.56f, 0.72f, 0.88f * ra }
                                   : (m_mood == 9)  ? Color4{ 0.52f, 0.16f, 0.76f, 0.88f * ra }
                                                    : Color4{ 0.08f, 0.58f, 0.46f, 0.88f * ra };
            const Color4 crysRoot  = { 0.015f, 0.025f, 0.045f, 0.94f * ra };

            auto drawCrystalShard = [&](float bx, float by, float angDeg, float len, float halfW) {
                const float rad = angDeg * kInkDegToRad;
                const float fx = std::cos(rad), fy = std::sin(rad);
                const float rx = -fy, ry = fx;
                const float tipX = bx + fx * len, tipY = by + fy * len;
                const float shdX = bx + fx * (len * 0.42f), shdY = by + fy * (len * 0.42f);
                // Dark obsidian outline backing
                emitTri(bx - rx * (halfW + 1.6f), by - ry * (halfW + 1.6f), crysRoot,
                        bx + rx * (halfW + 1.6f), by + ry * (halfW + 1.6f), crysRoot,
                        tipX + fx * 2.0f, tipY + fy * 2.0f, crysRoot);
                // Lit left prism facet + shaded right prism facet (genuine 3D faceted crystal!)
                emitTri(bx, by, crysFaceL, shdX - rx * halfW, shdY - ry * halfW, crysFaceL, tipX, tipY, { 0.94f, 0.99f, 1.00f, 0.95f * ra });
                emitTri(bx, by, crysFaceD, tipX, tipY, crysFaceL, shdX + rx * halfW, shdY + ry * halfW, crysFaceD);
                // Subtle additive inner crystal gleam along spine
                emitTri(bx + fx * 2.0f, by + fy * 2.0f, { crysFaceL.r, crysFaceL.g, crysFaceL.b, 0.36f * ra },
                        shdX - rx * (halfW * 0.45f), shdY - ry * (halfW * 0.45f), { crysFaceL.r, crysFaceL.g, crysFaceL.b, 0.22f * ra },
                        tipX, tipY, { 1.00f, 1.00f, 1.00f, 0.42f * ra }, true);
            };

            constexpr float kBandH = 44.0f;
            constexpr float kStrideX = 82.0f;
            const int rowStart = (int)std::floor(inY1 / kBandH);
            const int rowEnd   = (int)std::floor(inY2 / kBandH);
            for (int row = rowStart; row <= rowEnd; ++row) {
                const uint32_t rowH = hash2i(row * 31, 611 + m_mood);
                const float rowShift = (float)(rowH % 67u);
                const int colStart = (int)std::floor((inX1 - rowShift) / kStrideX) - 1;
                const int colEnd   = (int)std::floor((inX2 - rowShift) / kStrideX) + 1;
                for (int col = colStart; col <= colEnd; ++col) {
                    const uint32_t hv = hash2i(col * 53 + row * 19, row * 41 + m_mood * 7);
                    const float jitterX = (float)((int)(hv & 31u) - 15) * 1.3f;
                    const float jitterY = (float)((int)((hv >> 5) & 15u) - 7) * 1.4f;
                    const float slabW = 64.0f + (float)((hv >> 9) % 49u); // 64..112px broad organic rock strata slabs!
                    const float slabH = 30.0f + (float)((hv >> 15) % 24u);
                    const float rawX0 = (float)col * kStrideX + rowShift + jitterX;
                    const float rawY0 = (float)row * kBandH + jitterY;
                    const float x0 = std::max(inX1 + 1.0f, rawX0);
                    const float x1 = std::min(inX2 - 1.0f, rawX0 + slabW);
                    const float y0 = std::max(inY1 + 2.0f, rawY0);
                    const float y1 = std::min(inY2 - 2.0f, rawY0 + slabH);
                    const float sw = x1 - x0;
                    const float sh = y1 - y0;
                    if (sw < 18.0f || sh < 12.0f) continue;

                    // Slanted overlapping rock strata polygon (skewed top/bottom edges break all horizontal/vertical grid lines!)
                    const float slant = ((hv & 1u) != 0u) ? 1.0f : -1.0f;
                    const float dropL = (slant > 0.0f) ? (sh * 0.28f) : 0.0f;
                    const float dropR = (slant > 0.0f) ? 0.0f : (sh * 0.28f);
                    const float topLx = x0, topLy = std::min(y1 - 4.0f, y0 + dropL);
                    const float topRx = x1, topRy = std::min(y1 - 4.0f, y0 + dropR);
                    const float botLx = x0, botLy = y1;
                    const float botRx = x1, botRy = std::max(topRy + 5.0f, y1 - dropL * 0.55f);
                    const Color4 fillA = ((hv & 6u) == 0u) ? slabLit : (((hv & 6u) == 2u) ? slabDark : slabMid);
                    const Color4 fillB = ((hv & 2u) == 0u) ? slabShade : slabDark;
                    // Broad organic slanted rock slab (2 triangles forming a skewed geological stratum)
                    emitTri(topLx, topLy, fillA, topRx, topRy, slabMid, botLx, botLy, fillB);
                    emitTri(topRx, topRy, slabMid, botRx, botRy, slabShade, botLx, botLy, fillB);
                    // Crisp Song ax-cut top cleavage seam highlight & deep underside fissure line along slanted strata top
                    const float seamL = std::hypot(topRx - topLx, topRy - topLy);
                    const float seamAng = std::atan2(topRy - topLy, topRx - topLx) * kInkRadToDeg;
                    const float smX = (topLx + topRx) * 0.5f;
                    const float smY = (topLy + topRy) * 0.5f;
                    emitRotQuad(smX, smY, seamL * 0.94f, 1.8f, seamAng, slabShade);
                    emitRotQuad(smX, smY + 1.5f, seamL * 0.88f, 1.0f, seamAng, slabLit);

                    // Sparse (~18% of rock seams) genuine 3-shard multi-facet polygonal crystal clusters!
                    if (sw >= 36.0f && sh >= 20.0f && (hv % 6u) == 0u && y0 > inY1 + 10.0f && y1 < inY2 - 8.0f) {
                        const float cx = x0 + sw * (0.35f + (float)((hv >> 18) & 3u) * 0.10f);
                        const float cy = y0 + sh * 0.56f;
                        const float baseAng = -90.0f + slant * (18.0f + (float)((hv >> 20) & 7u) * 3.0f);
                        // Obsidian mineral root bed anchoring the crystal cluster into the rock fissure
                        emitRotQuad(cx, cy + 1.5f, 14.0f, 5.5f, seamAng, crysRoot);
                        // 3 radiating angled faceted crystal shards (tall center + flanking side prongs)
                        drawCrystalShard(cx - 2.5f, cy, baseAng - 28.0f, 11.5f + (float)((hv >> 22) & 3u) * 1.4f, 2.8f);
                        drawCrystalShard(cx + 2.8f, cy, baseAng + 26.0f, 10.5f + (float)((hv >> 24) & 3u) * 1.2f, 2.6f);
                        drawCrystalShard(cx,        cy, baseAng,         16.0f + (float)((hv >> 26) & 3u) * 1.8f, 3.6f);
                    }
                }
            }
        } else {
            // FAMILY D — Monumental Fluted Marble & Gilded Temple (BloodMoon 3, SkyPalace 4, Aurora 7, GoldenCitadel 8, Astral 13)
            constexpr float kAshW = 64.0f;
            constexpr float kAshH = 36.0f;
            // Softened marble flute relief (~42% softer highlight so flutes feel like sculpted stone, never neon pinstripes!)
            const Color4 fluteRib = isCyberDark ? Color4{ 0.76f, 0.84f, 1.00f, 0.068f * ra }
                                                : Color4{ 1.00f, 0.99f, 0.94f, 0.128f * ra };
            const Color4 fluteShd = isCyberDark ? Color4{ 0.01f, 0.015f, 0.04f, 0.36f * ra }
                                                : Color4{ 0.16f, 0.18f, 0.24f, 0.16f * ra };
            Color4 goldFret = inlayAccent;
            goldFret.a = (isCyberDark ? 0.44f : 0.36f) * ra;

            // 1. Monumental 64x36px temple ashlar plinth blocks
            const int rowStart = (int)std::floor(inY1 / kAshH);
            const int rowEnd   = (int)std::floor(inY2 / kAshH);
            for (int row = rowStart; row <= rowEnd; ++row) {
                const float rawY1 = (float)row * kAshH;
                const float py1 = std::max(inY1, rawY1);
                const float py2 = std::min(inY2, rawY1 + kAshH);
                const float ph = py2 - py1;
                if (ph < 4.0f) continue;
                if (rawY1 > inY1 + 3.0f && rawY1 < inY2 - 2.0f) {
                    Color4 mCol = mortarCol; mCol.a *= ra;
                    Color4 gCol = brickGlint; gCol.a *= ra;
                    for (float sx = inX1; sx < inX2; ) {
                        const float nextBound = worldMinX + (std::floor((sx - worldMinX) / kChunkW) + 1.0f) * kChunkW;
                        const float segX2 = std::min(inX2, std::max(sx + 64.0f, nextBound));
                        emitRect(sx, rawY1, segX2 - sx, 1.4f, mCol);
                        if (rawY1 + 2.4f < inY2) emitRect(sx, rawY1 + 1.4f, segX2 - sx, 1.0f, gCol);
                        sx = segX2;
                    }
                }
                const float rowOff = ((row & 1) != 0) ? (kAshW * 0.5f) : 0.0f;
                const int colStart = (int)std::floor((inX1 - rowOff) / kAshW);
                const int colEnd   = (int)std::floor((inX2 - rowOff) / kAshW);
                for (int col = colStart; col <= colEnd; ++col) {
                    const float rawX1 = (float)col * kAshW + rowOff;
                    const float px1 = std::max(inX1, rawX1);
                    const float px2 = std::min(inX2, rawX1 + kAshW);
                    const float pw = px2 - px1;
                    if (pw < 5.0f) continue;
                    const uint32_t hv = hash2i(col, row + 73);
                    if ((hv % 4u) == 0u) emitRect(px1, py1, pw, ph, { 1.0f, 1.0f, 1.0f, (isCyberDark ? 0.032f : 0.055f) * ra });
                    else if ((hv % 4u) == 1u) emitRect(px1, py1, pw, ph, { 0.0f, 0.0f, 0.0f, (isCyberDark ? 0.11f : 0.065f) * ra });
                    if (rawX1 > inX1 + 3.0f && rawX1 < inX2 - 2.0f) {
                        Color4 mCol = mortarCol; mCol.a *= ra;
                        emitRect(rawX1, py1, 1.3f, ph, mCol);
                    }
                    // Carved gilded star / lotus relief medallions on grand plinth bays
                    if (py1 > r.y1 + 18.0f && pw >= 38.0f && ph >= 22.0f && (hv % 3u) == 1u) {
                        const float mx = px1 + pw * 0.5f;
                        const float my = py1 + ph * 0.50f;
                        emitRotQuad(mx, my, 9.2f, 9.2f, 45.0f, goldFret);
                        emitRotQuad(mx, my, 4.6f, 4.6f, 45.0f, { 1.00f, 0.97f, 0.86f, (isCyberDark ? 0.44f : 0.34f) * ra });
                    }
                }
            }

            // 2. Grand vertical fluted marble pilaster columns (12px flute rhythm!) spanning taller walls
            if (h >= 44.0f) {
                const float colY1 = inY1 + 12.0f;
                const float colY2 = inY2 - 6.0f;
                const float colH  = colY2 - colY1;
                if (colH >= 24.0f) {
                    const int pStart = (int)std::floor(inX1 / kAshW);
                    const int pEnd   = (int)std::floor(inX2 / kAshW);
                    for (int pi = pStart; pi <= pEnd; ++pi) {
                        const float px = (float)pi * kAshW + 10.0f;
                        if (px <= inX1 + 3.0f || px + 24.0f >= inX2 - 3.0f) continue;
                        // Column capital & plinth moldings
                        emitRect(px - 2.0f, colY1 - 2.5f, 28.0f, 3.0f, goldFret);
                        emitRect(px - 2.0f, colY2 - 0.5f, 28.0f, 3.0f, goldFret);
                        // 2 fluted channels at 12px rhythm (shadow trough + bright specular rib)
                        for (int f = 0; f < 2; ++f) {
                            const float fx = px + (float)f * 12.0f;
                            emitRect(fx, colY1 + 1.0f, 4.5f, colH - 2.0f, fluteShd);
                            emitRect(fx + 4.5f, colY1 + 1.0f, 2.2f, colH - 2.0f, fluteRib);
                            emitRect(fx + 6.7f, colY1 + 1.0f, 3.5f, colH - 2.0f, { fluteShd.r, fluteShd.g, fluteShd.b, fluteShd.a * 0.55f });
                        }
                    }
                }
            }

            // 3. Inlaid gilded geometric fretwork (回纹 key-border horizontal frieze) near upper temple cornice
            if (h >= 28.0f && w >= 36.0f) {
                const float fy = inY1 + 12.0f;
                for (float sx = inX1 + 4.0f; sx < inX2 - 4.0f; ) {
                    const float nextBound = worldMinX + (std::floor((sx - worldMinX) / kChunkW) + 1.0f) * kChunkW;
                    const float segX2 = std::min(inX2 - 4.0f, std::max(sx + 64.0f, nextBound));
                    emitRect(sx, fy, segX2 - sx, 1.1f, goldFret);
                    emitRect(sx, fy + 4.5f, segX2 - sx, 1.0f, { goldFret.r, goldFret.g, goldFret.b, goldFret.a * 0.72f });
                    sx = segX2;
                }
                const int kStart = (int)std::floor((inX1 + 8.0f) / 16.0f);
                const int kEnd   = (int)std::floor((inX2 - 8.0f) / 16.0f);
                for (int ki = kStart; ki <= kEnd; ++ki) {
                    const float kx = (float)ki * 16.0f;
                    if (kx <= inX1 + 6.0f || kx >= inX2 - 8.0f) continue;
                    emitRect(kx, fy + 1.1f, 1.2f, 3.4f, goldFret);
                    emitRect(kx + 4.5f, fy + 1.1f, 3.0f, 2.0f, { goldFret.r, goldFret.g, goldFret.b, goldFret.a * 0.80f });
                }
            }
        }
    }

    // 0b. Pre-bake biome-tailored top coping ledges, joints/corbels/gussets/cornices, contact AO & additive neon glow strips
    for (const auto& e : m_topEdges) {
        const float w = e.b - e.a;
        if (w <= 4.0f) continue;
        const float sy = e.fixedCoord;
        const float slabH = querySlabThickness((e.a + e.b) * 0.5f, sy + 2.0f);
        const float capH = std::max(4.5f, std::min(10.5f, (slabH > 4.0f) ? (slabH * 0.45f) : 8.0f));
        const float aoH = std::min(6.5f, std::max(0.0f, slabH - capH - 2.0f));

        if (archFamily == 2) {
            // Family C (Organic Rock & Crystal): irregular rough-hewn stone brow overhang plates (NO uniform coping joints!)
            emitGradV(e.a + 1.5f, sy + 1.4f, w - 3.0f, capH * 0.85f,
                      capCol, { capCol.r * 0.70f, capCol.g * 0.72f, capCol.b * 0.78f, capCol.a });
            const int rStart = (int)std::floor((e.a + 4.0f) / 28.0f);
            const int rEnd   = (int)std::floor((e.b - 4.0f) / 28.0f);
            const int yKeyC  = (int)std::round(sy);
            for (int ri = rStart; ri <= rEnd; ++ri) {
                const uint32_t hv = hash2i(ri, yKeyC + 41);
                const float lx = std::max(e.a + 2.0f, (float)ri * 28.0f);
                const float rx = std::min(e.b - 2.0f, lx + 28.0f);
                if (rx - lx < 8.0f) continue;
                const float drop = capH + 2.0f + (float)(hv % 5u);
                const float tipX = lx + (rx - lx) * (0.30f + (float)((hv >> 4) & 7u) * 0.06f);
                emitTri(lx, sy + 2.0f, { capCol.r * 0.82f, capCol.g * 0.84f, capCol.b * 0.88f, 0.90f },
                        rx, sy + 2.0f, { coreBot.r * 0.95f, coreBot.g * 0.95f, coreBot.b * 1.00f, 0.86f },
                        tipX, sy + drop, { 0.015f, 0.025f, 0.04f, 0.52f });
            }
        } else {
            emitGradV(e.a + 1.5f, sy + 1.4f, w - 3.0f, capH,
                      capCol, { capCol.r * 0.76f, capCol.g * 0.76f, capCol.b * 0.80f, capCol.a });
            if (archFamily == 0) {
                // Family A (Timber & Shoji): layered ceramic roof-tile ribs every 18px + carved wood corbels (斗拱) every 56px
                const int tStart = (int)std::floor((e.a + 4.0f) / 18.0f);
                const int tEnd   = (int)std::floor((e.b - 4.0f) / 18.0f);
                for (int ti = tStart; ti <= tEnd; ++ti) {
                    const float tx = (float)ti * 18.0f;
                    if (tx <= e.a + 3.0f || tx >= e.b - 3.0f) continue;
                    emitRect(tx, sy + 1.8f, 1.2f, capH - 0.8f, { 0.04f, 0.06f, 0.06f, 0.42f });
                    emitRect(tx + 1.2f, sy + 2.0f, 1.0f, capH - 1.5f, { 1.0f, 0.98f, 0.92f, 0.16f });
                }
                if (slabH >= 22.0f) {
                    const int cStart = (int)std::floor((e.a + 12.0f) / 56.0f);
                    const int cEnd   = (int)std::floor((e.b - 12.0f) / 56.0f);
                    const Color4 corbC = (m_mood == 5) ? Color4{ 0.24f, 0.13f, 0.15f, 0.92f }
                                       : (m_mood == 10) ? Color4{ 0.11f, 0.20f, 0.16f, 0.92f }
                                                        : Color4{ 0.15f, 0.14f, 0.12f, 0.90f };
                    for (int ci = cStart; ci <= cEnd; ++ci) {
                        const float cx = (float)ci * 56.0f + 2.6f;
                        if (cx <= e.a + 10.0f || cx >= e.b - 10.0f) continue;
                        emitRect(cx - 7.0f, sy + capH + 1.0f, 14.0f, 2.8f, corbC);
                        emitRect(cx - 4.5f, sy + capH + 3.8f, 9.0f, 2.6f, { corbC.r * 0.85f, corbC.g * 0.85f, corbC.b * 0.85f, 0.88f });
                    }
                }
            } else if (archFamily == 1) {
                // Family B (Industrial Steel): 48px heavy deck plate seams + industrial bracket gussets & conduit pips
                const int jStart = (int)std::floor((e.a + 4.0f) / 48.0f);
                const int jEnd   = (int)std::floor((e.b - 4.0f) / 48.0f);
                for (int j = jStart; j <= jEnd; ++j) {
                    const float jx = (float)j * 48.0f;
                    if (jx <= e.a + 4.0f || jx >= e.b - 4.0f) continue;
                    emitRect(jx, sy + 1.6f, 1.8f, capH - 0.5f, { 0.01f, 0.015f, 0.025f, 0.78f });
                    emitRect(jx + 1.8f, sy + 2.0f, 1.0f, capH - 1.2f, { 0.85f, 0.92f, 1.00f, 0.16f });
                    if (slabH >= 22.0f) {
                        // Triangular industrial deck gusset bracket beneath plate seam
                        emitTri(jx - 6.0f, sy + capH + 1.2f, { 0.03f, 0.04f, 0.06f, 0.84f },
                                jx + 6.0f, sy + capH + 1.2f, { 0.03f, 0.04f, 0.06f, 0.84f },
                                jx, sy + capH + 7.2f, { 0.05f, 0.06f, 0.09f, 0.65f });
                    }
                    // Glowing power/forge conduit pip centered between deck seams
                    if (jx + 24.0f < e.b - 8.0f) {
                        emitRect(jx + 21.0f, sy + 3.6f, 6.0f, 1.5f, { inlayAccent.r, inlayAccent.g, inlayAccent.b, 0.78f }, true);
                    }
                }
            } else {
                // Family D (Fluted Marble & Gilded Temple): ornate stepped cornice molding + rhythmic gilded dentils
                const int dStart = (int)std::floor((e.a + 4.0f) / 28.0f);
                const int dEnd   = (int)std::floor((e.b - 4.0f) / 28.0f);
                for (int d = dStart; d <= dEnd; ++d) {
                    const float dx = (float)d * 28.0f;
                    if (dx <= e.a + 4.0f || dx >= e.b - 4.0f) continue;
                    emitRect(dx, sy + 2.2f, 1.3f, capH - 1.0f, { 0.02f, 0.03f, 0.06f, isCyberDark ? 0.54f : 0.28f });
                    if (slabH >= 20.0f && dx + 14.0f < e.b - 6.0f) {
                        emitRect(dx + 11.5f, sy + capH + 0.8f, 5.0f, 2.5f, { inlayAccent.r, inlayAccent.g, inlayAccent.b, isCyberDark ? 0.56f : 0.44f });
                    }
                }
                emitRect(e.a + 2.0f, sy + capH - 0.6f, w - 4.0f, 1.3f, { inlayAccent.r, inlayAccent.g, inlayAccent.b, isCyberDark ? 0.58f : 0.42f });
            }
        }

        if (aoH > 1.0f) {
            emitGradV(e.a + 1.5f, sy + 1.4f + capH, w - 3.0f, aoH,
                      { 0.01f, 0.015f, 0.025f, isCyberDark ? 0.68f : 0.38f },
                      { 0.01f, 0.015f, 0.025f, 0.0f });
        }
        emitGradV(e.a + 1.5f, sy + 1.8f, w - 3.0f, std::min(16.0f, std::max(6.0f, slabH - 2.0f)),
                  mossGrad, { mossGrad.r, mossGrad.g, mossGrad.b, 0.0f });
        emitRect(e.a + 1.5f, sy + 1.4f, w - 3.0f, 2.0f, mossLip);
        emitRect(e.a + 2.0f, sy + 0.3f, w - 4.0f, 1.4f, neonRim);
        emitGradV(e.a + 2.0f, sy - 4.5f, w - 4.0f, 5.0f,
                  { neonRim.r, neonRim.g, neonRim.b, 0.0f },
                  { neonRim.r, neonRim.g, neonRim.b, isCyberDark ? 0.16f : 0.10f }, true);
        if (isBloodMoon && w > 24.0f) {
            emitRect(e.a + 8.0f, sy + 2.8f, std::min(24.0f, w * 0.22f), 1.0f, { 0.12f, 0.94f, 1.0f, 0.72f });
        }

        const int yKey = (int)std::round(sy);
        if (m_mood == 7 && w > 18.0f) {
            emitGradV(e.a + 2.0f, sy - 2.2f, w - 4.0f, 4.4f,
                      { 0.96f, 0.99f, 1.00f, 0.94f }, { 0.78f, 0.92f, 0.98f, 0.88f });
            const int sStart = (int)std::floor((e.a + 4.0f) / 24.0f);
            const int sEnd = (int)std::floor((e.b - 4.0f) / 24.0f);
            for (int si = sStart; si <= sEnd; ++si) {
                const uint32_t hv = hash2i(si, yKey + 13);
                const float wx = (float)si * 24.0f + 12.0f;
                if (wx <= e.a + 8.0f || wx >= e.b - 8.0f) continue;
                const float sw = 9.0f + (float)(hv % 7u);
                const float drop = 3.5f + (float)((hv >> 5) % 6u);
                emitTri(wx - sw, sy + 2.0f, { 0.56f, 0.74f, 0.86f, 0.34f },
                        wx + sw, sy + 2.0f, { 0.56f, 0.74f, 0.86f, 0.34f },
                        wx, sy + 3.2f + drop, { 0.56f, 0.74f, 0.86f, 0.0f });
                emitTri(wx - sw * 0.92f, sy + 1.4f, { 0.94f, 0.98f, 1.00f, 0.94f },
                        wx + sw * 0.92f, sy + 1.4f, { 0.90f, 0.96f, 1.00f, 0.92f },
                        wx, sy + 1.8f + drop, { 0.82f, 0.93f, 0.99f, 0.88f });
            }
        } else if ((m_mood == 0 || m_mood == 6 || m_mood == 9 || m_mood == 10 || m_mood == 11) && w > 28.0f) {
            const Color4 mCol = (m_mood == 11) ? Color4{ 0.08f, 0.50f, 0.58f, 0.80f }
                              : (m_mood == 10) ? Color4{ 0.14f, 0.54f, 0.34f, 0.78f }
                              : (m_mood == 9)  ? Color4{ 0.56f, 0.24f, 0.78f, 0.74f }
                              : (m_mood == 6)  ? Color4{ 0.14f, 0.58f, 0.48f, 0.78f }
                                               : Color4{ 0.16f, 0.38f, 0.30f, 0.76f };
            const Color4 mHi  = (m_mood == 11) ? Color4{ 0.22f, 0.98f, 1.00f, 0.68f }
                              : (m_mood == 10) ? Color4{ 0.36f, 0.90f, 0.56f, 0.62f }
                              : (m_mood == 9)  ? Color4{ 0.86f, 0.46f, 1.00f, 0.58f }
                                               : Color4{ 0.28f, 0.74f, 0.56f, 0.55f };
            const int mStart = (int)std::floor((e.a + 4.0f) / 36.0f);
            const int mEnd = (int)std::floor((e.b - 4.0f) / 36.0f);
            for (int mi = mStart; mi <= mEnd; ++mi) {
                const uint32_t hv = hash2i(mi, yKey + 29);
                if ((hv & 1u) != 0u) continue;
                const float wx = (float)mi * 36.0f + 16.0f;
                if (wx <= e.a + 10.0f || wx >= e.b - 10.0f) continue;
                const float mw = 10.0f + (float)(hv % 9u);
                const float drop = 4.5f + (float)((hv >> 6) % 7u);
                emitTri(wx - mw, sy + 1.5f, mCol, wx + mw, sy + 1.5f, mCol,
                        wx + (float)((int)(hv % 5u) - 2), sy + 2.0f + drop,
                        { mCol.r * 0.7f, mCol.g * 0.7f, mCol.b * 0.7f, 0.45f });
                emitRect(wx - mw * 0.75f, sy + 0.4f, mw * 1.5f, 1.6f, mHi);
            }
        } else if (m_mood == 12 && w > 24.0f) {
            // VolcanicForge: glowing molten ember hairline ticks along dark basalt coping rim
            const int fStart = (int)std::floor((e.a + 4.0f) / 32.0f);
            const int fEnd = (int)std::floor((e.b - 4.0f) / 32.0f);
            for (int fi = fStart; fi <= fEnd; ++fi) {
                const uint32_t hv = hash2i(fi, yKey + 67);
                if ((hv & 1u) != 0u) continue;
                const float wx = (float)fi * 32.0f + 10.0f + (float)(hv % 14u);
                if (wx <= e.a + 6.0f || wx >= e.b - 6.0f) continue;
                emitRect(wx, sy + 3.2f, 8.0f + (float)(hv % 8u), 1.2f, { 1.00f, 0.56f, 0.16f, 0.62f }, true);
            }
        } else if (m_mood == 13 && w > 24.0f) {
            // AstralObservatory: gilded celestial star-gold filigree notches along polished marble rim
            const int gStart = (int)std::floor((e.a + 4.0f) / 34.0f);
            const int gEnd = (int)std::floor((e.b - 4.0f) / 34.0f);
            for (int gi = gStart; gi <= gEnd; ++gi) {
                const float wx = (float)gi * 34.0f + 17.0f;
                if (wx <= e.a + 8.0f || wx >= e.b - 8.0f) continue;
                emitRotQuad(wx, sy + 4.6f, 3.4f, 3.4f, 45.0f, { 0.98f, 0.86f, 0.42f, 0.72f });
            }
        } else if (m_mood == 5 && w > 24.0f) {
            const int pStart = (int)std::floor((e.a + 4.0f) / 28.0f);
            const int pEnd = (int)std::floor((e.b - 4.0f) / 28.0f);
            for (int pi = pStart; pi <= pEnd; ++pi) {
                const uint32_t hv = hash2i(pi, yKey + 53);
                if ((hv % 3u) != 0u) continue;
                const float wx = (float)pi * 28.0f + 6.0f + (float)(hv % 16u);
                if (wx <= e.a + 5.0f || wx >= e.b - 5.0f) continue;
                emitRotQuad(wx, sy - 0.5f, 4.2f, 2.0f, (float)((int)(hv % 30u) - 15),
                            (hv & 4u) ? Color4{ 1.00f, 0.74f, 0.82f, 0.90f } : Color4{ 1.00f, 0.92f, 0.94f, 0.92f });
            }
        }

        const Color4 cAoDark{ 0.01f, 0.015f, 0.025f, isCyberDark ? 0.62f : 0.34f };
        const Color4 cAoZero{ 0.01f, 0.015f, 0.025f, 0.0f };
        if (IsInsideStaticCliff(e.a - 4.0f, sy - 8.0f, rects, m_staticSolidIndices)) {
            emitTri(e.a, sy, cAoDark, e.a + 18.0f, sy, cAoZero, e.a, sy - 18.0f, cAoZero);
            emitTri(e.a, sy, cAoDark, e.a + 14.0f, sy, cAoZero, e.a, sy + std::min(14.0f, slabH - 2.0f), cAoZero);
        }
        if (IsInsideStaticCliff(e.b + 4.0f, sy - 8.0f, rects, m_staticSolidIndices)) {
            emitTri(e.b, sy, cAoDark, e.b - 18.0f, sy, cAoZero, e.b, sy - 18.0f, cAoZero);
            emitTri(e.b, sy, cAoDark, e.b - 14.0f, sy, cAoZero, e.b, sy + std::min(14.0f, slabH - 2.0f), cAoZero);
        }
    }

    // Convex top corner clasps
    for (const auto& c : m_corners) {
        if (c.cornerType != 0 && c.cornerType != 1) continue;
        const float ix = (c.cornerType == 0) ? 1.0f : -1.0f;
        emitTri(c.x + ix * 1.2f, c.y + 1.4f, mossGrad,
                c.x + ix * 11.0f, c.y + 1.4f, { mossGrad.r, mossGrad.g, mossGrad.b, 0.0f },
                c.x + ix * 1.2f, c.y + 12.0f, { mossGrad.r, mossGrad.g, mossGrad.b, 0.0f });
        const float bx = (c.cornerType == 0) ? (c.x - 3.2f) : (c.x - 4.8f);
        emitRect(bx, c.y + 0.6f, 8.0f, 5.2f, { capCol.r * 0.88f, capCol.g * 0.88f, capCol.b * 0.92f, 0.94f });
        emitRect(bx, c.y + 0.6f, 8.0f, 1.2f, { 1.0f, 1.0f, 1.0f, isCyberDark ? 0.18f : 0.34f });
        emitRect(bx, c.y + 5.8f, 8.0f, 2.4f, { 0.01f, 0.015f, 0.025f, isCyberDark ? 0.56f : 0.28f });
    }

    // Bottom edge AO, chiseled rock teeth, Aurora icicles & additive upward bounce light
    for (const auto& e : m_botEdges) {
        const float w = e.b - e.a;
        const float sy = e.fixedCoord;
        if (w > 4.0f) {
            emitGradV(e.a + 1.5f, sy - 18.0f, w - 3.0f, 16.5f,
                      { 0.02f, 0.03f, 0.05f, 0.0f },
                      { 0.02f, 0.03f, 0.05f, isCyberDark ? 0.56f : 0.36f });
        }
        if (w > 22.0f && !IsInsideStaticCliff((e.a + e.b) * 0.5f, sy + 16.0f, rects, m_staticSolidIndices)) {
            float aboveH = 0.0f;
            const float midX = (e.a + e.b) * 0.5f;
            for (size_t idx : m_staticSolidIndices) {
                const GameRect& rr = rects[idx];
                if (!rr.active || !rr.visible) continue;
                if (midX >= rr.x1 - 2.0f && midX <= rr.x2 + 2.0f && sy >= rr.y1 + 4.0f && sy <= rr.y2 + 3.0f) {
                    aboveH = std::max(aboveH, sy - rr.y1);
                }
            }
            const bool thickSlab = (aboveH >= 38.0f);
            const float step = thickSlab ? 26.0f : 22.0f;
            const int tStart = (int)std::floor((e.a + 4.0f) / step);
            const int tEnd = (int)std::floor((e.b - 4.0f) / step);
            const int yKey = (int)std::round(sy);
            const Color4 toothDark{ coreBot.r * 0.84f, coreBot.g * 0.84f, coreBot.b * 0.88f, 0.94f };
            const Color4 toothEdge{ std::min(1.0f, coreBot.r * 0.72f + bounceCol.r * 0.32f),
                                    std::min(1.0f, coreBot.g * 0.72f + bounceCol.g * 0.32f),
                                    std::min(1.0f, coreBot.b * 0.72f + bounceCol.b * 0.32f), 0.92f };
            for (int ti = tStart; ti <= tEnd; ++ti) {
                const uint32_t hv = hash2i(ti, yKey + 91);
                const float lx = std::max(e.a + 2.0f, (float)ti * step);
                const float rx = std::min(e.b - 2.0f, lx + step);
                if (rx - lx < 8.0f) continue;
                const float depth = thickSlab ? (5.0f + (float)(hv % 11u)) : (2.2f + (float)(hv % 4u));
                const float peakU = 0.28f + (float)((hv >> 6) & 7u) * 0.06f;
                const float px = lx + (rx - lx) * peakU;
                emitTri(lx, sy - 0.6f, toothDark, rx, sy - 0.6f, toothDark, px, sy + depth, toothEdge);
                emitTri(px, sy - 0.6f, { 0.01f, 0.015f, 0.025f, 0.28f },
                        rx, sy - 0.6f, { 0.01f, 0.015f, 0.025f, 0.22f },
                        px, sy + depth, { 0.01f, 0.015f, 0.025f, 0.34f });
            }
        }
        if (w > 12.0f) {
            const float bBandH = (m_mood == 12) ? 18.0f : ((m_mood == 11) ? 15.0f : 11.0f);
            emitGradV(e.a + 2.0f, sy - bBandH, w - 4.0f, bBandH,
                      { bounceCol.r, bounceCol.g, bounceCol.b, 0.0f },
                      { bounceCol.r, bounceCol.g, bounceCol.b, bounceCol.a * ((m_mood == 12) ? 1.05f : 0.85f) }, true);
            if (m_mood == 12) {
                emitRect(e.a + 3.0f, sy - 2.0f, w - 6.0f, 1.8f, { 1.00f, 0.68f, 0.22f, 0.30f }, true);
            }
        }
        if (m_mood == 7 && w > 24.0f) {
            const int icStart = (int)std::floor((e.a + 6.0f) / 22.0f);
            const int icEnd = (int)std::floor((e.b - 6.0f) / 22.0f);
            const int yKey = (int)std::round(sy);
            for (int ic = icStart; ic <= icEnd; ++ic) {
                const uint32_t hv = hash2i(ic, yKey);
                if ((hv & 3u) == 0u) continue;
                const float wx = (float)ic * 22.0f + 4.0f + (float)(hv % 14u);
                if (wx <= e.a + 5.0f || wx >= e.b - 5.0f) continue;
                const float len = 5.5f + (float)((hv >> 8) % 11u);
                const float hw = 1.6f + (float)((hv >> 14) % 3u) * 0.55f;
                emitTri(wx - hw, sy - 0.5f, { 0.68f, 0.90f, 0.98f, 0.78f },
                        wx + hw, sy - 0.5f, { 0.42f, 0.72f, 0.88f, 0.72f },
                        wx, sy + len, { 0.94f, 0.99f, 1.00f, 0.90f });
                emitTri(wx - hw * 0.55f, sy - 0.5f, { 0.96f, 0.99f, 1.00f, 0.70f },
                        wx, sy - 0.5f, { 0.82f, 0.96f, 1.00f, 0.45f },
                        wx - hw * 0.1f, sy + len * 0.75f, { 1.0f, 1.0f, 1.0f, 0.0f });
            }
        }
    }

    // Left & right edge contact AO gradients & gilded palace/observatory pilaster trims
    for (const auto& e : m_leftEdges) {
        const float h = e.b - e.a;
        if (h <= 4.0f) continue;
        emitGradH(e.fixedCoord + 1.5f, e.a + 1.5f, 13.0f, h - 3.0f,
                  { 0.02f, 0.04f, 0.06f, isCyberDark ? 0.44f : 0.28f },
                  { 0.02f, 0.04f, 0.06f, 0.0f });
        if ((m_mood == 4 || m_mood == 8 || m_mood == 13) && h > 42.0f) {
            emitRect(e.fixedCoord + 4.5f, e.a + 12.0f, 1.3f, h - 22.0f, { 0.98f, 0.82f, 0.34f, 0.36f });
        }
    }
    for (const auto& e : m_rightEdges) {
        const float h = e.b - e.a;
        if (h <= 4.0f) continue;
        emitGradH(e.fixedCoord - 14.5f, e.a + 1.5f, 13.0f, h - 3.0f,
                  { 0.02f, 0.04f, 0.06f, 0.0f },
                  { 0.02f, 0.04f, 0.06f, isCyberDark ? 0.44f : 0.28f });
        if ((m_mood == 4 || m_mood == 8 || m_mood == 13) && h > 42.0f) {
            emitRect(e.fixedCoord - 5.8f, e.a + 12.0f, 1.3f, h - 22.0f, { 0.98f, 0.82f, 0.34f, 0.36f });
        }
    }
}

void InkEngineRenderer::DrawPostAtmosphere(const std::vector<GameRect>& rects,
                                           float camX, float camY, float viewW, float viewH,
                                           float globalTime, float alpha) const {
    constexpr float kCullPad = 160.0f;
    const bool isDusk = (m_mood == 1);
    const bool isNight = (m_mood == 2);
    const bool isBloodMoon = (m_mood == 3);
    const bool isCyberDark = (m_mood == 1 || m_mood == 2 || m_mood == 3 || m_mood == 6 || m_mood == 9 ||
                              m_mood == 11 || m_mood == 12 || m_mood == 13);
    const Color4 inlayAccent = (m_mood == 13) ? Color4{ 0.98f, 0.84f, 0.38f, 0.38f }
                             : (m_mood == 12) ? Color4{ 1.00f, 0.42f, 0.12f, 0.42f }
                             : (m_mood == 11) ? Color4{ 0.16f, 0.94f, 0.98f, 0.34f }
                             : (m_mood == 10) ? Color4{ 0.42f, 0.88f, 0.62f, 0.28f }
                             : (m_mood == 9)  ? Color4{ 0.88f, 0.38f, 1.00f, 0.34f }
                             : (m_mood == 8)  ? Color4{ 0.98f, 0.78f, 0.28f, 0.32f }
                             : (m_mood == 7)  ? Color4{ 0.42f, 0.94f, 1.00f, 0.28f }
                             : (m_mood == 4)  ? Color4{ 0.96f, 0.82f, 0.36f, 0.28f }
                             : (m_mood == 5)  ? Color4{ 0.98f, 0.56f, 0.68f, 0.26f }
                             : (m_mood == 6)  ? Color4{ 0.18f, 0.96f, 0.74f, 0.32f }
                             : isBloodMoon    ? Color4{ 0.98f, 0.20f, 0.34f, 0.32f }
                             : (isNight       ? Color4{ 0.12f, 0.92f, 1.00f, 0.32f }
                             : (isDusk        ? Color4{ 1.00f, 0.38f, 0.56f, 0.28f }
                                              : Color4{ 0.28f, 0.74f, 0.68f, 0.26f }));

    auto hash2i = [](int x, int y) -> uint32_t {
        uint32_t h = (uint32_t)(x * 374761393) ^ (uint32_t)(y * 668265263);
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    };

    auto querySlabThickness = [&](float wx, float topY) -> float {
        float maxThick = 0.0f;
        for (size_t idx : m_staticSolidIndices) {
            const GameRect& r = rects[idx];
            if (!r.active || !r.visible || r.rectColor.a <= 0.002f) continue;
            if (wx >= r.x1 - 2.0f && wx <= r.x2 + 2.0f &&
                topY >= r.y1 - 3.0f && topY <= r.y2 - 2.0f) {
                float t = r.y2 - topY;
                if (t > maxThick) maxThick = t;
            }
        }
        return maxThick;
    };

    if (m_bakedDirty || m_bakedMood != m_mood) {
        RebuildStaticTerrainCache(rects);
    }

    // 0a+0b. Stream pre-baked chunked static cliff masonry, coping, AO, biome overhangs, rock teeth & icicles
    const float vMinX = camX - kCullPad, vMaxX = camX + viewW + kCullPad;
    const float vMinY = camY - kCullPad, vMaxY = camY + viewH + kCullPad;
    for (const auto& ch : m_terrainChunks) {
        if (ch.opaqueQuads.empty()) continue;
        if (ch.maxX < vMinX || ch.minX > vMaxX || ch.maxY < vMinY || ch.minY > vMaxY) continue;
        WinPlatform::DrawPrebakedQuadsOffset(ch.opaqueQuads.data(), ch.opaqueQuads.size(), -camX, -camY);
    }

    // Dynamic sparse cyber-circuit energy pulses + breathing nodes (only visible nodes)
    if (isCyberDark && !m_animCircuits.empty()) {
        for (const auto& cn : m_animCircuits) {
            const float cx = cn.x - camX;
            const float cy = cn.y - camY;
            if (cx + cn.len < -16.0f || cx > viewW + 16.0f || cy < -16.0f || cy > viewH + 16.0f) continue;
            const float pCycle = std::fmod(globalTime * 0.44f + cn.phase * 3.4f, 3.4f);
            const float nodeGlow = 0.72f + 0.28f * std::sin(globalTime * 2.4f + cn.phase * 6.283f);
            if (pCycle < 1.0f) {
                const float px = cx + cn.len * pCycle;
                WinPlatform::DrawQuad(px - 3.0f, cy - 0.5f, 6.0f, 2.2f,
                                      { std::min(1.0f, inlayAccent.r + 0.28f), std::min(1.0f, inlayAccent.g + 0.28f),
                                        std::min(1.0f, inlayAccent.b + 0.28f),
                                        0.62f * std::sin(pCycle * kInkPi) * cn.alpha });
            }
            Color4 nd = inlayAccent; nd.a = std::min(1.0f, nd.a * 1.75f * nodeGlow) * cn.alpha;
            WinPlatform::DrawQuad(cx + cn.len - 2.0f, cy + cn.elbow - 1.2f, 2.6f, 2.6f, nd);
        }
    }

    // Wind-swaying hanging prayer talismans & temple bells on bottom outer corners
    for (const auto& c : m_corners) {
        if (c.cornerType == 0 || c.cornerType == 1) continue;
        float cx = c.x - camX;
        float cy = c.y - camY;
        if (cx < -32.0f || cx > viewW + 32.0f || cy < -32.0f || cy > viewH + 40.0f) continue;
        const uint32_t hc = hash2i((int)std::round(c.x), (int)std::round(c.y));
        if ((hc % 3u) != 0u) continue;
        if (IsInsideStaticCliff(c.x, c.y + 18.0f, rects, m_staticSolidIndices)) continue;
        const float cordLen = 14.0f + (float)(hc % 12u);
        const float sway = std::sin(globalTime * 2.1f + c.x * 0.03f) * 3.2f;
        const float ex = cx + sway;
        const float ey = cy + cordLen;
        WinPlatform::DrawPolyQuad(cx - 0.6f, cy, { 0.14f, 0.14f, 0.16f, 0.78f },
                                  cx + 0.6f, cy, { 0.14f, 0.14f, 0.16f, 0.78f },
                                  ex + 0.5f, ey, { 0.14f, 0.14f, 0.16f, 0.62f },
                                  ex - 0.5f, ey, { 0.14f, 0.14f, 0.16f, 0.62f });
        if ((hc & 1u) == 0u) {
            const Color4 slipCol = (m_mood == 13) ? Color4{ 0.98f, 0.86f, 0.40f, 0.86f }
                                 : (m_mood == 12) ? Color4{ 1.00f, 0.42f, 0.14f, 0.86f }
                                 : (m_mood == 11) ? Color4{ 0.22f, 0.96f, 0.98f, 0.84f }
                                 : (m_mood == 10) ? Color4{ 0.34f, 0.92f, 0.60f, 0.82f }
                                 : (m_mood == 2 || m_mood == 6 || m_mood == 7)
                                     ? Color4{ 0.42f, 0.92f, 1.00f, 0.82f }
                                     : Color4{ 0.96f, 0.32f, 0.22f, 0.84f };
            WinPlatform::DrawRotatedQuad(ex + sway * 0.2f, ey + 4.5f, 3.4f, 9.0f, sway * -2.2f, slipCol);
            WinPlatform::DrawRotatedQuad(ex + sway * 0.2f, ey + 2.0f, 3.6f, 1.6f, sway * -2.2f, { 1.0f, 0.86f, 0.34f, 0.92f });
        } else {
            WinPlatform::DrawTriangle(ex - 3.2f, ey + 4.8f, ex + 3.2f, ey + 4.8f, ex, ey - 0.6f, { 0.94f, 0.76f, 0.30f, 0.88f });
            WinPlatform::DrawQuad(ex - 0.8f, ey + 4.6f, 1.6f, 2.0f, { 1.0f, 0.94f, 0.62f, 0.90f });
        }
    }

    // Rainy / Gorge / Misty / Sunken / Forge biomes (Moods 2, 3, 6, 10, 11, 12): slow dripping overhang droplets / lava drops
    if (m_mood == 2 || m_mood == 3 || m_mood == 6 || m_mood == 10 || m_mood == 11 || m_mood == 12) {
        const Color4 dripCol = (m_mood == 12) ? Color4{ 1.00f, 0.56f, 0.16f, 0.88f }
                             : (m_mood == 11) ? Color4{ 0.38f, 0.98f, 1.00f, 0.84f }
                             : (m_mood == 10) ? Color4{ 0.76f, 0.98f, 0.84f, 0.76f }
                             : (m_mood == 6)  ? Color4{ 0.48f, 1.00f, 0.86f, 0.80f }
                             : (m_mood == 3)  ? Color4{ 1.00f, 0.66f, 0.74f, 0.76f }
                                              : Color4{ 0.68f, 0.94f, 1.00f, 0.82f };
        for (const auto& e : m_botEdges) {
            float x0 = e.a - camX, x1 = e.b - camX, sy = e.fixedCoord - camY;
            if (x1 < -kCullPad || x0 > viewW + kCullPad || sy + 72.0f < -kCullPad || sy - 16.0f > viewH + kCullPad) continue;
            if (x1 - x0 <= 32.0f) continue;
            const float visA = std::max(e.a + 12.0f, camX - 24.0f);
            const float visB = std::min(e.b - 12.0f, camX + viewW + 24.0f);
            const int dStart = (int)std::floor(visA / 92.0f);
            const int dEnd = (int)std::floor(visB / 92.0f);
            const int yKey = (int)std::round(e.fixedCoord);
            for (int di = dStart; di <= dEnd; ++di) {
                const uint32_t hv = hash2i(di, yKey + 77);
                if ((hv & 1u) != 0u) continue;
                const float wx = (float)di * 92.0f + 16.0f + (float)(hv % 60u);
                if (wx <= e.a + 10.0f || wx >= e.b - 10.0f) continue;
                const float period = 2.6f + (float)((hv >> 8) % 14u) * 0.15f;
                const float ph = (float)((hv >> 14) & 255u) / 256.0f;
                const float u = std::fmod(globalTime + ph * period, period) / period;
                const float sx = wx - camX;
                if (u < 0.42f) {
                    const float g = u / 0.42f;
                    const float r = 0.8f + g * 1.4f;
                    WinPlatform::DrawQuad(sx - r * 0.65f, sy - 0.5f, r * 1.3f, r * 1.6f,
                                          { dripCol.r, dripCol.g, dripCol.b, dripCol.a * (0.4f + 0.6f * g) });
                } else if (u < 0.76f) {
                    const float ft = (u - 0.42f) / 0.34f;
                    const float dy = ft * ft * 64.0f;
                    const float fa = (1.0f - ft) * dripCol.a;
                    WinPlatform::DrawQuad(sx - 0.8f, sy + dy, 1.6f, 3.2f + ft * 4.5f,
                                          { dripCol.r, dripCol.g, dripCol.b, fa });
                }
            }
        }
    }

    // ONE batched additive pass for ALL ledge neon glows, underside upward bounce lights & shimmering caustics!
    {
        WinPlatform::SetAdditiveBlending(true);
        for (const auto& ch : m_terrainChunks) {
            if (ch.addQuads.empty()) continue;
            if (ch.maxX < vMinX || ch.minX > vMaxX || ch.maxY < vMinY || ch.minY > vMaxY) continue;
            WinPlatform::DrawPrebakedQuadsOffset(ch.addQuads.data(), ch.addQuads.size(), -camX, -camY);
        }
        if (m_mood == 2 || m_mood == 3 || m_mood == 6 || m_mood == 7 || m_mood == 9 ||
            m_mood == 10 || m_mood == 11 || m_mood == 12 || m_mood == 13) {
            const Color4 caustCol = (m_mood == 13) ? Color4{ 0.98f, 0.86f, 0.48f, 0.22f }
                                  : (m_mood == 12) ? Color4{ 1.00f, 0.38f, 0.12f, 0.36f }
                                  : (m_mood == 11) ? Color4{ 0.20f, 0.98f, 1.00f, 0.42f }
                                  : (m_mood == 10) ? Color4{ 0.62f, 0.96f, 0.68f, 0.20f }
                                  : (m_mood == 9)  ? Color4{ 0.88f, 0.46f, 1.00f, 0.24f }
                                  : (m_mood == 7)  ? Color4{ 0.62f, 0.96f, 1.00f, 0.26f }
                                  : (m_mood == 6)  ? Color4{ 0.26f, 0.98f, 0.80f, 0.28f }
                                  : (m_mood == 3)  ? Color4{ 0.98f, 0.34f, 0.42f, 0.20f }
                                                   : Color4{ 0.32f, 0.84f, 1.00f, 0.24f };
            const float caustH = (m_mood == 11) ? 10.5f : ((m_mood == 12) ? 10.0f : 6.5f);
            for (const auto& e : m_botEdges) {
                float x0 = e.a - camX, x1 = e.b - camX, sy = e.fixedCoord - camY;
                if (x1 < -kCullPad || x0 > viewW + kCullPad || sy + 24.0f < -kCullPad || sy - 24.0f > viewH + kCullPad) continue;
                if (x1 - x0 <= 28.0f) continue;
                const float visA = std::max(e.a + 6.0f, camX - 24.0f);
                const float visB = std::min(e.b - 6.0f, camX + viewW + 24.0f);
                const int segStart = (int)std::floor(visA / 28.0f);
                const int segEnd = (int)std::floor(visB / 28.0f);
                for (int si = segStart; si <= segEnd; ++si) {
                    const float wx = (float)si * 28.0f + 14.0f;
                    if (wx <= e.a + 8.0f || wx >= e.b - 8.0f) continue;
                    const float wave = 0.5f + 0.5f * std::sin(wx * 0.055f + globalTime * 2.6f + (float)(si & 3));
                    const float wave2 = 0.5f + 0.5f * std::cos(wx * 0.085f - globalTime * 1.9f);
                    const float lum = wave * wave2;
                    if (lum < 0.18f) continue;
                    const float cw = 10.0f + lum * 14.0f;
                    WinPlatform::DrawGradientQuad(wx - cw * 0.5f - camX, sy - caustH - 1.0f, cw, caustH,
                                                  { caustCol.r, caustCol.g, caustCol.b, 0.0f },
                                                  { caustCol.r, caustCol.g, caustCol.b, caustCol.a * lum });
                }
            }
        }
        WinPlatform::SetAdditiveBlending(false);
    }

    // 0b2. Wet / Polished Floor Reflections now run pixel-exact in GPU HLSL (ApplyPlanarSSR)!
    // Keep only a whisper-subtle 4px surface moisture lip along wet top edges to ground contact.
    {
        const Color4 wetSheen = (m_mood == 13) ? Color4{ 0.94f, 0.86f, 0.56f, 0.11f }
                              : (m_mood == 12) ? Color4{ 1.00f, 0.48f, 0.18f, 0.11f }
                              : (m_mood == 11) ? Color4{ 0.20f, 0.94f, 1.00f, 0.13f }
                              : (m_mood == 10) ? Color4{ 0.44f, 0.88f, 0.66f, 0.09f }
                              : (m_mood == 9)  ? Color4{ 0.72f, 0.46f, 0.96f, 0.10f }
                              : (m_mood == 8)  ? Color4{ 1.00f, 0.86f, 0.48f, 0.10f }
                              : (m_mood == 7)  ? Color4{ 0.68f, 0.94f, 1.00f, 0.11f }
                              : (m_mood == 4)  ? Color4{ 0.92f, 0.95f, 1.00f, 0.09f }
                              : (m_mood == 5)  ? Color4{ 1.00f, 0.76f, 0.82f, 0.08f }
                              : (m_mood == 6)  ? Color4{ 0.28f, 0.92f, 0.78f, 0.10f }
                              : isBloodMoon    ? Color4{ 0.92f, 0.26f, 0.34f, 0.10f }
                              : (isNight       ? Color4{ 0.28f, 0.78f, 0.96f, 0.11f }
                              : (isDusk        ? Color4{ 0.98f, 0.52f, 0.44f, 0.09f }
                                               : Color4{ 0.46f, 0.82f, 0.80f, 0.08f }));
        for (const auto& e : m_topEdges) {
            const float x0 = e.a - camX, x1 = e.b - camX, sy = e.fixedCoord - camY;
            if (x1 < -kCullPad || x0 > viewW + kCullPad || sy + 18.0f < -kCullPad || sy - 10.0f > viewH + kCullPad) continue;
            const float edgeW = e.b - e.a;
            if (edgeW < 20.0f) continue;
            const float slabH = querySlabThickness((e.a + e.b) * 0.5f, e.fixedCoord + 2.0f);
            if (slabH < 10.0f) continue;
            WinPlatform::DrawGradientQuad(x0 + 2.0f, sy + 2.0f, edgeW - 4.0f, std::min(12.0f, slabH - 4.0f),
                                          wetSheen, { wetSheen.r, wetSheen.g, wetSheen.b, 0.0f });
        }
    }

    // 0b3. Deterministic surface raindrop splash ripples & V-droplets in rainy / misty moods (1, 2, 3, 6, 10)
    if (m_mood == 1 || m_mood == 2 || m_mood == 3 || m_mood == 6 || m_mood == 10) {
        const float splashPeriod = (m_mood == 2 || m_mood == 3) ? 0.56f : 0.94f;
        const Color4 dropCol = (m_mood == 10) ? Color4{ 0.74f, 0.98f, 0.84f, 0.58f }
                             : (m_mood == 3)  ? Color4{ 1.00f, 0.72f, 0.78f, 0.72f }
                             : (m_mood == 6)  ? Color4{ 0.62f, 1.00f, 0.90f, 0.68f }
                             : (m_mood == 1)  ? Color4{ 1.00f, 0.84f, 0.72f, 0.54f }
                                              : Color4{ 0.74f, 0.94f, 1.00f, 0.76f };
        for (const auto& e : m_topEdges) {
            const float x0 = e.a - camX;
            const float x1 = e.b - camX;
            const float sy = e.fixedCoord - camY;
            if (x1 < -32.0f || x0 > viewW + 32.0f || sy < -32.0f || sy > viewH + 32.0f) continue;
            if (e.b - e.a < 26.0f) continue;
            const float visA = std::max(e.a + 8.0f, camX - 16.0f);
            const float visB = std::min(e.b - 8.0f, camX + viewW + 16.0f);
            const int cellStart = (int)std::floor(visA / 46.0f);
            const int cellEnd = (int)std::floor(visB / 46.0f);
            const int yKey = (int)std::round(e.fixedCoord);
            for (int c = cellStart; c <= cellEnd; ++c) {
                const uint32_t hv = hash2i(c, yKey);
                const float wx = (float)c * 46.0f + 6.0f + (float)(hv % 34u);
                if (wx <= e.a + 6.0f || wx >= e.b - 6.0f) continue;
                const float ph = (float)((hv >> 8) & 1023u) / 1024.0f;
                const float u = std::fmod(globalTime + ph * splashPeriod, splashPeriod) / splashPeriod;
                if (u >= 0.34f) continue;
                const float s = u / 0.34f; // 0..1 splash animation
                const float fade = (1.0f - s) * (1.0f - s * 0.4f);
                const float sx = wx - camX;
                const float ringW = 3.2f + s * 11.5f;
                WinPlatform::DrawQuad(sx - ringW * 0.5f, sy - 0.8f, ringW, 1.2f,
                                      { dropCol.r, dropCol.g, dropCol.b, dropCol.a * fade * 0.72f });
                // 2 micro upward V-droplets hopping off the wet ledge
                const float arcY = std::sin(s * kInkPi) * (4.4f + (float)((hv >> 18) & 3u) * 0.8f);
                const float sprX = 2.0f + s * 5.6f;
                WinPlatform::DrawQuad(sx - sprX - 0.8f, sy - arcY - 1.2f, 1.5f, 1.5f,
                                      { dropCol.r, dropCol.g, dropCol.b, dropCol.a * fade });
                WinPlatform::DrawQuad(sx + sprX - 0.8f, sy - arcY * 0.88f - 1.2f, 1.5f, 1.5f,
                                      { dropCol.r, dropCol.g, dropCol.b, dropCol.a * fade });
            }
        }
    }

    // 0b4. Portal-2 style Glowing Circuit Indicator Traces linking puzzle triggers (938/940/942/905) to outputs (906/944/918)
    {
        struct CircuitNode { float x, y; int ch; bool on; };
        CircuitNode triggers[32]; int nTrig = 0;
        CircuitNode targets[32];  int nTarg = 0;
        bool chActive[16]{};
        for (const GameRect& r : rects) {
            if (!r.active) continue;
            if (r.typeId == InkTid::kLaserReceiver) {
                int ch = std::max(1, std::min(15, (int)std::round(r.param1)));
                bool on = (r.mechOn || r.buttonPressed);
                if (on) chActive[ch] = true;
                if (nTrig < 32) triggers[nTrig++] = { r.CenterX(), r.CenterY(), ch, on };
            } else if (r.typeId == InkTid::kWeightPlate) {
                int ch = std::max(1, std::min(15, (int)std::round(r.param1)));
                bool on = r.buttonPressed;
                if (on) chActive[ch] = true;
                if (nTrig < 32) triggers[nTrig++] = { r.CenterX(), r.flipY ? (r.y1 + 2.0f) : (r.y2 - 2.0f), ch, on };
            } else if (r.typeId == InkTid::kMeltChain && r.param1 >= 0.5f) {
                int ch = std::max(1, std::min(15, (int)std::round(r.param1)));
                bool on = r.buttonPressed;
                if (on) chActive[ch] = true;
                if (nTrig < 32) triggers[nTrig++] = { r.CenterX(), r.CenterY(), ch, on };
            } else if (r.typeId == InkTid::kSwitchPad && r.param2 >= 0.5f) {
                int ch = std::max(1, std::min(15, (int)std::round(r.param2)));
                bool on = r.buttonPressed;
                if (on) chActive[ch] = true;
                if (nTrig < 32) triggers[nTrig++] = { r.CenterX(), r.y2 - 2.0f, ch, on };
            } else if (r.typeId == InkTid::kSwitchGate && r.param2 >= 0.5f) {
                int ch = std::max(1, std::min(15, (int)std::round(r.param2)));
                if (nTarg < 32) targets[nTarg++] = { r.CenterX(), r.CenterY(), ch, false };
            } else if (r.typeId == InkTid::kHiddenBridge && r.param1 >= 0.5f) {
                int ch = std::max(1, std::min(15, (int)std::round(r.param1)));
                if (nTarg < 32) targets[nTarg++] = { r.CenterX(), r.CenterY(), ch, false };
            } else if (r.typeId == InkTid::kUpdraftVent && r.param2 >= 1.5f) {
                int ch = std::max(1, std::min(15, (int)std::round(r.param2)));
                if (nTarg < 32) targets[nTarg++] = { r.CenterX(), r.y2 - 4.0f, ch, false };
            } else if (r.typeId == InkTid::kGravityField && r.param1 >= 0.5f) {
                int ch = std::max(1, std::min(15, (int)std::round(r.param1)));
                if (nTarg < 32) targets[nTarg++] = { r.CenterX(), r.CenterY(), ch, false };
            }
        }
        if (nTrig > 0 && nTarg > 0) {
            auto drawCircuitSeg = [&](float ax, float ay, float bx, float by, bool on, float phaseOff) {
                const float dx = bx - ax, dy = by - ay;
                const float len = std::hypot(dx, dy);
                if (len < 2.0f) return;
                const bool horiz = (std::fabs(dx) >= std::fabs(dy));
                const float x0 = std::min(ax, bx), y0 = std::min(ay, by);
                const float sw = horiz ? std::fabs(dx) : 4.0f;
                const float sh = horiz ? 4.0f : std::fabs(dy);
                const float ox = horiz ? x0 : (ax - 2.0f);
                const float oy = horiz ? (ay - 2.0f) : y0;
                // Crisp dark-ink recessed conduit trench (readable on both light palaces & dark caverns!)
                WinPlatform::DrawQuad(ox - 1.5f, oy - 1.5f, sw + 3.0f, sh + 3.0f, { 0.05f, 0.06f, 0.09f, 0.84f });
                if (on) {
                    // Flowing electric-blue energized conduit + bright cyan core + traveling pulse diamonds
                    WinPlatform::DrawQuad(ox - 2.4f, oy - 2.4f, sw + 4.8f, sh + 4.8f, { 0.12f, 0.72f, 1.0f, 0.26f });
                    WinPlatform::DrawQuad(ox, oy, sw, sh, { 0.12f, 0.78f, 1.0f, 0.96f });
                    WinPlatform::DrawQuad(horiz ? ox : (ax - 0.8f), horiz ? (ay - 0.8f) : oy,
                                          horiz ? sw : 1.6f, horiz ? 1.6f : sh, { 0.86f, 0.98f, 1.0f, 0.94f });
                    const float step = 42.0f;
                    const float off = std::fmod(globalTime * 92.0f + phaseOff, step);
                    for (float d = off; d < len; d += step) {
                        const float t = d / len;
                        const float px = ax + dx * t;
                        const float py = ay + dy * t;
                        WinPlatform::DrawRotatedQuad(px, py, 6.2f, 6.2f, 45.0f, { 0.05f, 0.08f, 0.12f, 0.88f });
                        WinPlatform::DrawRotatedQuad(px, py, 4.0f, 4.0f, 45.0f, { 0.96f, 0.99f, 1.0f, 0.98f });
                    }
                    // Wave R4: Subtle HDR additive energy filament on energized puzzle conduits -> 3-tier Bloom!
                    WinPlatform::SetAdditiveBlending(true);
                    WinPlatform::DrawQuad(horiz ? ox : (ax - 1.2f), horiz ? (ay - 1.2f) : oy,
                                          horiz ? sw : 2.4f, horiz ? 2.4f : sh, { 0.14f, 0.82f, 1.0f, 0.36f });
                    WinPlatform::SetAdditiveBlending(false);
                } else {
                    // Crisp dashed amber-gold unpowered conduit (Portal-2 style!)
                    const float dash = 8.0f, gap = 6.0f;
                    for (float d = 0.0f; d < len; d += (dash + gap)) {
                        const float d1 = std::min(len, d + dash);
                        const float t0 = d / len, t1 = d1 / len;
                        const float sx0 = ax + dx * t0, sy0 = ay + dy * t0;
                        const float sx1 = ax + dx * t1, sy1 = ay + dy * t1;
                        if (horiz) WinPlatform::DrawQuad(std::min(sx0, sx1), ay - 1.4f, std::fabs(sx1 - sx0), 2.8f, { 0.94f, 0.60f, 0.14f, 0.92f });
                        else       WinPlatform::DrawQuad(ax - 1.4f, std::min(sy0, sy1), 2.8f, std::fabs(sy1 - sy0), { 0.94f, 0.60f, 0.14f, 0.92f });
                    }
                }
            };
            for (int ti = 0; ti < nTrig; ++ti) {
                for (int gi = 0; gi < nTarg; ++gi) {
                    if (triggers[ti].ch != targets[gi].ch) continue;
                    const float x1 = triggers[ti].x - camX, y1 = triggers[ti].y - camY;
                    const float x2 = targets[gi].x - camX,  y2 = targets[gi].y - camY;
                    const float minX = std::min(x1, x2), maxX = std::max(x1, x2);
                    const float minY = std::min(y1, y2), maxY = std::max(y1, y2);
                    if (maxX < -60.0f || minX > viewW + 60.0f || maxY < -60.0f || minY > viewH + 60.0f) continue;
                    const bool on = chActive[triggers[ti].ch];
                    const Color4 nodeCol = on ? Color4{ 0.24f, 0.90f, 1.0f, 0.98f }
                                              : Color4{ 0.94f, 0.60f, 0.14f, 0.92f };
                    // Route cleanly through stone floor groove (Portal-2 style) when endpoints are floor-level, else crisp L-elbow
                    if (std::fabs(y1 - y2) < 68.0f) {
                        const float routeY = std::max(y1, y2) + 14.0f;
                        drawCircuitSeg(x1, y1, x1, routeY, on, (float)triggers[ti].ch * 13.0f);
                        drawCircuitSeg(x1, routeY, x2, routeY, on, (float)triggers[ti].ch * 13.0f + std::fabs(routeY - y1));
                        drawCircuitSeg(x2, routeY, x2, y2, on, (float)triggers[ti].ch * 13.0f + std::fabs(routeY - y1) + std::fabs(x2 - x1));
                        WinPlatform::DrawRotatedQuad(x1, routeY, 6.0f, 6.0f, 45.0f, { 0.05f, 0.07f, 0.10f, 0.92f });
                        WinPlatform::DrawRotatedQuad(x1, routeY, 3.6f, 3.6f, 45.0f, nodeCol);
                        WinPlatform::DrawRotatedQuad(x2, routeY, 6.0f, 6.0f, 45.0f, { 0.05f, 0.07f, 0.10f, 0.92f });
                        WinPlatform::DrawRotatedQuad(x2, routeY, 3.6f, 3.6f, 45.0f, nodeCol);
                    } else {
                        const float elbowX = x2;
                        const float elbowY = y1;
                        drawCircuitSeg(x1, y1, elbowX, elbowY, on, (float)triggers[ti].ch * 13.0f);
                        drawCircuitSeg(elbowX, elbowY, x2, y2, on, (float)triggers[ti].ch * 13.0f + std::fabs(elbowX - x1));
                        WinPlatform::DrawRotatedQuad(elbowX, elbowY, 6.0f, 6.0f, 45.0f, { 0.05f, 0.07f, 0.10f, 0.92f });
                        WinPlatform::DrawRotatedQuad(elbowX, elbowY, 3.6f, 3.6f, 45.0f, nodeCol);
                    }
                }
            }
        }
    }

    // 0a2. Vertical mountain depth shading inside tall cliffs + soft chasm mist fade near bottom
    for (size_t idx : m_staticSolidIndices) {
        const GameRect& r = rects[idx];
        if (!r.active || !r.visible || r.rectColor.a <= 0.002f) continue;
        const float w = r.Width();
        const float h = r.Height();
        if (h <= 80.0f) continue;
        const float sx = r.x1 - camX;
        const float sy = r.y1 - camY;
        if (sx + w < -kCullPad || sx > viewW + kCullPad || sy + h < -kCullPad || sy > viewH + kCullPad) continue;
        const Color4 deepCol = (m_mood == 13) ? Color4{ 0.05f, 0.06f, 0.14f, 0.34f * r.rectColor.a }
                             : (m_mood == 12) ? Color4{ 0.08f, 0.03f, 0.03f, 0.38f * r.rectColor.a }
                             : (m_mood == 11) ? Color4{ 0.03f, 0.10f, 0.16f, 0.36f * r.rectColor.a }
                             : (m_mood == 10) ? Color4{ 0.10f, 0.24f, 0.19f, 0.26f * r.rectColor.a }
                             : isNight        ? Color4{ 0.045f, 0.075f, 0.130f, 0.34f * r.rectColor.a }
                             : (isDusk        ? Color4{ 0.24f, 0.13f, 0.11f, 0.28f * r.rectColor.a }
                                              : Color4{ 0.17f, 0.27f, 0.25f, 0.25f * r.rectColor.a });
        const float shadeStart = sy + h * 0.42f;
        const float shadeH = h * 0.58f;
        WinPlatform::DrawGradientQuad(sx + 1.5f, shadeStart, std::max(2.0f, w - 3.0f), shadeH,
                                      { deepCol.r, deepCol.g, deepCol.b, 0.0f }, deepCol);
        if (h > 140.0f) {
            const Color4 mistCol = isCyberDark
                ? Color4{ 0.015f, 0.02f, 0.04f, 0.42f * r.rectColor.a }
                : Color4{ 0.95f, 0.93f, 0.88f, 0.16f * r.rectColor.a };
            const float mistH = std::min(44.0f, h * 0.22f);
            WinPlatform::DrawGradientQuad(sx + 1.5f, sy + h - mistH, std::max(2.0f, w - 3.0f), mistH,
                                          { mistCol.r, mistCol.g, mistCol.b, 0.0f }, mistCol);
        }
    }

    // 0b. Upturned pavilion eaves (飞檐翘角) & miniature wooden brackets (斗拱) on floating thin ledges
    const Color4 eaveInk = isNight ? Color4{ 0.05f, 0.07f, 0.10f, 0.90f } : Color4{ 0.10f, 0.09f, 0.08f, 0.88f };
    const Color4 bracketCol = isNight ? Color4{ 0.20f, 0.24f, 0.28f, 0.78f } : Color4{ 0.46f, 0.22f, 0.16f, 0.78f };
    for (const auto& ev : m_eaves) {
        const float ex1 = ev.x1 - camX, ex2 = ev.x2 - camX;
        const float ey1 = ev.y1 - camY, ey2 = ev.y2 - camY;
        if (ex2 < -kCullPad || ex1 > viewW + kCullPad || ey2 < -kCullPad || ey1 > viewH + kCullPad) continue;
        WinPlatform::DrawTriangle(ex1 + 2.0f, ey1 + 1.5f, ex1 - 11.0f, ey1 - 5.5f, ex1 + 1.0f, ey1 + 7.0f, eaveInk);
        WinPlatform::DrawTriangle(ex2 - 2.0f, ey1 + 1.5f, ex2 + 11.0f, ey1 - 5.5f, ex2 - 1.0f, ey1 + 7.0f, eaveInk);
        const Color4 eaveBeacon = (m_mood == 13) ? Color4{ 0.98f, 0.86f, 0.42f, 0.94f }
                                : (m_mood == 12) ? Color4{ 1.00f, 0.44f, 0.14f, 0.94f }
                                : (m_mood == 11) ? Color4{ 0.16f, 0.98f, 1.00f, 0.94f }
                                : (m_mood == 10) ? Color4{ 0.32f, 0.94f, 0.62f, 0.90f }
                                : isBloodMoon    ? Color4{ 1.0f, 0.16f, 0.34f, 0.92f }
                                : (isDusk        ? Color4{ 1.0f, 0.26f, 0.62f, 0.90f }
                                                 : Color4{ 0.10f, 0.96f, 1.0f, 0.92f });
        DrawInkSoftHalo(ex1 - 10.5f, ey1 - 4.8f, 4.2f, eaveBeacon, { eaveBeacon.r, eaveBeacon.g, eaveBeacon.b, 0.0f }, 8);
        DrawInkSoftHalo(ex2 + 10.5f, ey1 - 4.8f, 4.2f, eaveBeacon, { eaveBeacon.r, eaveBeacon.g, eaveBeacon.b, 0.0f }, 8);
        WinPlatform::DrawQuad(ex1 - 11.6f, ey1 - 5.8f, 2.2f, 2.2f, { 0.96f, 0.98f, 1.0f, 0.96f });
        WinPlatform::DrawQuad(ex2 + 9.4f,  ey1 - 5.8f, 2.2f, 2.2f, { 0.96f, 0.98f, 1.0f, 0.96f });
        const float ew = ex2 - ex1;
        const int brCnt = std::max(2, std::min(5, (int)(ew / 36.0f)));
        for (int b = 0; b < brCnt; ++b) {
            float bx = ex1 + 10.0f + (ew - 20.0f) * (brCnt > 1 ? ((float)b / (float)(brCnt - 1)) : 0.5f);
            WinPlatform::DrawQuad(bx - 3.5f, ey2, 7.0f, 3.0f, bracketCol);
            WinPlatform::DrawQuad(bx - 1.8f, ey2 + 3.0f, 3.6f, 2.2f, eaveInk);
        }
    }

    // 0c. World-locked Song ax-cut cliff facets (斧劈皴), mineral washes & strata fissures strictly inside rock faces
    for (const auto& f : m_facets) {
        float x0 = f.x0 - camX, y0 = f.y0 - camY;
        float x1 = f.x1 - camX, y1 = f.y1 - camY;
        float x2 = f.x2 - camX, y2 = f.y2 - camY;
        if (std::max({ x0, x1, x2 }) < -kCullPad || std::min({ x0, x1, x2 }) > viewW + kCullPad ||
            std::max({ y0, y1, y2 }) < -kCullPad || std::min({ y0, y1, y2 }) > viewH + kCullPad) {
            continue;
        }
        if (f.kind == 2 || f.isTriangle) {
            Color4 cBase{ 0.09f, 0.12f, 0.12f, f.alpha };
            Color4 cSide{ 0.09f, 0.12f, 0.12f, f.alpha * 0.22f };
            Color4 cTip{ 0.09f, 0.12f, 0.12f, 0.0f };
            WinPlatform::DrawTriangle(x0, y0, cBase, x1, y1, cSide, x2, y2, cTip);
        } else if (f.kind == 3) {
            float x3 = f.x3 - camX, y3 = f.y3 - camY;
            Color4 cL = isNight ? Color4{ 0.05f, 0.08f, 0.11f, f.alpha } : Color4{ 0.11f, 0.13f, 0.12f, f.alpha };
            Color4 cR{ cL.r, cL.g, cL.b, 0.0f };
            WinPlatform::DrawPolyQuad(x0, y0, cL, x1, y1, cR, x2, y2, cR, x3, y3, cL);
        } else {
            float x3 = f.x3 - camX, y3 = f.y3 - camY;
            Color4 cPeak = (m_mood == 13)
                ? ((f.kind == 1) ? Color4{ 0.68f, 0.56f, 0.24f, f.alpha * 0.72f } : Color4{ 0.14f, 0.16f, 0.34f, f.alpha * 0.92f })
                : (m_mood == 12)
                ? ((f.kind == 1) ? Color4{ 0.72f, 0.24f, 0.10f, f.alpha * 0.85f } : Color4{ 0.14f, 0.08f, 0.08f, f.alpha * 0.95f })
                : (m_mood == 11)
                ? ((f.kind == 1) ? Color4{ 0.16f, 0.62f, 0.66f, f.alpha * 0.82f } : Color4{ 0.08f, 0.24f, 0.34f, f.alpha * 0.94f })
                : (m_mood == 10)
                ? ((f.kind == 1) ? Color4{ 0.42f, 0.64f, 0.44f, f.alpha * 0.80f } : Color4{ 0.14f, 0.38f, 0.28f, f.alpha * 0.90f })
                : isNight
                ? ((f.kind == 1) ? Color4{ 0.24f, 0.34f, 0.42f, f.alpha * 0.72f } : Color4{ 0.10f, 0.16f, 0.24f, f.alpha * 0.95f })
                : (isDusk
                    ? ((f.kind == 1) ? Color4{ 0.68f, 0.36f, 0.18f, f.alpha * 0.90f } : Color4{ 0.30f, 0.16f, 0.14f, f.alpha })
                    : ((f.kind == 1) ? Color4{ 0.56f, 0.42f, 0.26f, f.alpha * 0.85f } : Color4{ 0.16f, 0.34f, 0.31f, f.alpha }));
            Color4 cZero{ cPeak.r, cPeak.g, cPeak.b, 0.0f };
            WinPlatform::DrawPolyQuad(x0, y0, cPeak, x1, y1, cZero, x2, y2, cZero, x3, y3, cZero);
        }
    }

    // Interactive foliage wind wake evaluator (Hero run/dash/slash + Boss dashes & shockwaves)
    auto evalWindDeflect = [&](float wx, float wy) -> float {
        float acc = 0.0f;
        for (int wi = 0; wi < m_ctx.windCount; ++wi) {
            const InkWindImpulse& w = m_ctx.winds[wi];
            const float dx = wx - w.wx;
            const float dy = wy - w.wy;
            const float d = std::hypot(dx, dy);
            if (d >= w.radius || w.radius <= 1.0f) continue;
            const float f = 1.0f - d / w.radius;
            const float pushDir = (std::fabs(w.dirX) > 0.12f) ? w.dirX : ((dx >= 0.0f) ? 1.0f : -1.0f);
            acc += pushDir * (f * f) * w.strength;
        }
        return acc;
    };

    // 0c. Swaying overhang vines beneath cliff undersides (interactive with hero/boss wind wake)
    const Color4 vineBase{ 0.13f, 0.24f, 0.20f, 0.78f };
    const Color4 vineTip{ 0.18f, 0.36f, 0.29f, 0.56f };
    for (const auto& v : m_vines) {
        float vx = v.x - camX;
        float vy = v.y - camY;
        if (vx < -40.0f || vx > viewW + 40.0f || vy < -60.0f || vy > viewH + 40.0f) continue;
        float windPush = std::max(-16.0f, std::min(16.0f, evalWindDeflect(v.x, v.y + v.len * 0.5f) * 10.5f));
        float sway = std::sin(globalTime * 1.7f + v.x * 0.02f) * 3.8f + windPush;
        float midX = vx + sway * 0.42f;
        float midY = vy + v.len * 0.52f;
        float tipX = vx + sway;
        float tipY = vy + v.len;
        WinPlatform::DrawPolyQuad(vx - 0.7f, vy, vineBase,
                                  vx + 0.7f, vy, vineBase,
                                  midX + 0.45f, midY, vineBase,
                                  midX - 0.45f, midY, vineBase);
        WinPlatform::DrawTriangle(midX - 0.45f, midY, vineBase,
                                  midX + 0.45f, midY, vineBase,
                                  tipX, tipY, vineTip);
        float side = (v.seed & 1) ? 1.0f : -1.0f;
        float lx1 = vx + (midX - vx) * 0.78f;
        float ly1 = vy + (midY - vy) * 0.78f;
        DrawPointedLeaf(lx1, ly1, 180.0f - side * 46.0f + windPush * 1.2f, 6.8f, 1.05f, vineBase, vineTip);
        float lx2 = midX + (tipX - midX) * 0.42f;
        float ly2 = midY + (tipY - midY) * 0.42f;
        DrawPointedLeaf(lx2, ly2, 180.0f + side * 42.0f + windPush * 1.5f, 5.8f, 0.92f, vineBase, vineTip);
    }

    // 1. Soft swaying ink grass tufts, bamboo shoots & plum branches along cliff tops (cuttable 割草, post-Sobel)
    for (const auto& t : m_tufts) {
        float tx = t.x - camX;
        float ty = t.y - camY;
        if (tx < -40.0f || tx > viewW + 40.0f || ty < -60.0f || ty > viewH + 40.0f) continue;
        float windDeg = std::max(-44.0f, std::min(44.0f, evalWindDeflect(t.x, t.y - t.h * 0.5f) * 32.0f));
        float sway = std::sin(globalTime * 1.9f + t.x * 0.025f) * 5.5f + windDeg;
        if (t.kind == 0) {
            const Color4 grassBase{ 0.12f, 0.25f, 0.20f, 0.80f };
            const Color4 grassTip{ 0.22f, 0.42f, 0.33f, 0.68f };
            if (t.cut) {
                // Crisp diagonal-sliced ~28% stubble blades
                const Color4 cutRim{ 0.62f, 0.84f, 0.56f, 0.78f };
                for (int b = -1; b <= 1; ++b) {
                    const float sh = std::max(2.2f, t.h * 0.28f * (b == 0 ? 1.08f : 0.82f));
                    const float ang = std::max(-40.0f, std::min(40.0f, t.lean * 0.45f + (float)b * 14.0f + t.cutDir * 8.0f));
                    const float rad = ang * kInkDegToRad;
                    const float bx = tx + (float)b * 2.5f;
                    const float topX = bx + std::sin(rad) * sh;
                    const float topY = ty - std::cos(rad) * sh;
                    WinPlatform::DrawPolyQuad(bx - 1.0f, ty + 0.3f, grassBase,
                                              bx + 1.0f, ty + 0.3f, grassBase,
                                              topX + 0.85f, topY - t.cutDir * 0.55f, grassTip,
                                              topX - 0.85f, topY + t.cutDir * 0.55f, grassTip);
                    WinPlatform::DrawRotatedQuad(topX, topY, 2.0f, 0.75f, ang - t.cutDir * 24.0f, cutRim);
                }
            } else {
                for (int b = -1; b <= 1; ++b) {
                    float bh = t.h * (b == 0 ? 1.05f : 0.80f);
                    float ang = std::max(-68.0f, std::min(68.0f, t.lean + sway + (float)b * 18.0f));
                    float rad = ang * kInkDegToRad;
                    float bx = tx + (float)b * 2.5f;
                    float tipX = bx + std::sin(rad) * bh;
                    float tipY = ty - std::cos(rad) * bh;
                    WinPlatform::DrawTriangle(bx - 1.05f, ty + 0.3f, grassBase,
                                              bx + 1.05f, ty + 0.3f, grassBase,
                                              tipX, tipY, grassTip);
                }
            }
        } else if (t.kind == 1) {
            const Color4 stalkCol{ 0.11f, 0.19f, 0.16f, 0.86f };
            if (t.cut) {
                // Crisp diagonal-sliced ~28% bamboo culm stub with pale green pith slash bevel
                const float stubH = std::max(5.5f, t.h * 0.28f);
                const float ang = std::max(-28.0f, std::min(28.0f, t.lean * 0.35f + sway * 0.20f));
                const float rad = ang * kInkDegToRad;
                const float topX = tx + std::sin(rad) * stubH;
                const float topY = ty - std::cos(rad) * stubH;
                WinPlatform::DrawPolyQuad(tx - 1.15f, ty + 0.3f, stalkCol,
                                          tx + 1.15f, ty + 0.3f, stalkCol,
                                          topX + 1.05f, topY - t.cutDir * 1.35f, stalkCol,
                                          topX - 1.05f, topY + t.cutDir * 1.35f, stalkCol);
                WinPlatform::DrawRotatedQuad(topX, topY, 2.8f, 0.95f, ang - t.cutDir * 32.0f, { 0.82f, 0.90f, 0.74f, 0.82f });
            } else {
                float ang = std::max(-48.0f, std::min(48.0f, t.lean * 0.5f + sway * 0.65f));
                float rad = ang * kInkDegToRad;
                float topX = tx + std::sin(rad) * t.h;
                float topY = ty - std::cos(rad) * t.h;
                WinPlatform::DrawRotatedQuad((tx + topX) * 0.5f, (ty + topY) * 0.5f, 2.0f, t.h, ang, stalkCol);
                for (float f = 0.30f; f <= 0.80f; f += 0.26f) {
                    float nx = tx + (topX - tx) * f;
                    float ny = ty + (topY - ty) * f;
                    WinPlatform::DrawRotatedQuad(nx, ny, 3.0f, 0.85f, ang, { 0.88f, 0.90f, 0.84f, 0.58f });
                }
                float side = (t.seed & 1) ? 1.0f : -1.0f;
                float nx1 = tx + (topX - tx) * 0.86f;
                float ny1 = ty + (topY - ty) * 0.86f;
                float nx2 = tx + (topX - tx) * 0.58f;
                float ny2 = ty + (topY - ty) * 0.58f;
                DrawBambooLeafCluster(nx1, ny1, side, ang, 0.92f, { 0.14f, 0.30f, 0.24f, 0.78f });
                DrawBambooLeafCluster(nx2, ny2, -side, ang, 0.68f, { 0.18f, 0.36f, 0.28f, 0.64f });
            }
        } else if (t.kind == 2) {
            // Gnarled cliffside plum/pine branch (崖梅) with tiny cinnabar-blush petals
            const float side = (t.lean < 0.0f) ? -1.0f : 1.0f;
            const Color4 barkCol{ 0.09f, 0.08f, 0.08f, 0.90f };
            if (t.cut) {
                const float sxEnd = tx + side * (t.h * 0.30f);
                const float syEnd = ty - 3.2f;
                WinPlatform::DrawPolyQuad(tx, ty - 1.5f, barkCol, tx, ty + 1.5f, barkCol,
                                          sxEnd, syEnd + 1.2f, barkCol, sxEnd, syEnd - 1.2f, barkCol);
                WinPlatform::DrawRotatedQuad(sxEnd, syEnd, 2.6f, 0.9f, side * -36.0f, { 0.78f, 0.68f, 0.56f, 0.80f });
            } else {
                const float brSway = std::sin(globalTime * 1.4f + t.x * 0.03f) * 1.4f + windDeg * 0.08f;
                const float mx = tx + side * t.h * 0.55f;
                const float my = ty - 6.0f + brSway * 0.5f;
                const float ex = tx + side * t.h;
                const float ey = ty - 11.0f + brSway;
                WinPlatform::DrawPolyQuad(tx, ty - 1.5f, barkCol, tx, ty + 1.5f, barkCol, mx, my + 1.2f, barkCol, mx, my - 1.2f, barkCol);
                WinPlatform::DrawTriangle(mx, my - 1.1f, mx, my + 1.1f, ex, ey, barkCol);
                const Color4 blossomCol = isNight ? Color4{ 0.94f, 0.38f, 0.36f, 0.86f }
                                        : (isDusk ? Color4{ 0.98f, 0.44f, 0.24f, 0.92f }
                                                  : Color4{ 0.92f, 0.22f, 0.18f, 0.92f });
                const Color4 blushCol{ 1.0f, 0.82f, 0.84f, 0.88f };
                DrawInkSoftHalo(ex - side * 2.0f, ey - 1.0f, 3.2f, blossomCol, { blossomCol.r, blossomCol.g, blossomCol.b, 0.0f }, 8);
                DrawInkSoftHalo(mx + side * 2.0f, my - 3.0f, 2.8f, blushCol, { blushCol.r, blushCol.g, blushCol.b, 0.0f }, 8);
                DrawInkSoftHalo(mx - side * 1.0f, my + 2.5f, 2.4f, blossomCol, { blossomCol.r, blossomCol.g, blossomCol.b, 0.0f }, 8);
                DrawInkSoftHalo(ex + side * 1.5f, ey + 2.0f, 2.2f, blushCol, { blushCol.r, blushCol.g, blushCol.b, 0.0f }, 8);
            }
        }
    }

    // 1b. Tumbling cut-foliage ink leaves & plum petals spawned by CutFoliageInCircle (割草 VFX)
    for (const auto& lp : m_cutLeaves) {
        const float lx = lp.x - camX;
        const float ly = lp.y - camY;
        if (lx < -32.0f || lx > viewW + 32.0f || ly < -32.0f || ly > viewH + 32.0f) continue;
        const float lifeFrac = std::max(0.0f, std::min(1.0f, lp.life / std::max(0.05f, lp.maxLife)));
        const float la = std::min(1.0f, lifeFrac / 0.35f) * 0.92f;
        const float squash = 0.52f + 0.48f * std::fabs(std::cos(lp.flutterPhase + lp.life * 10.5f));
        const Color4 leafTint = (lp.kind == 2)
            ? Color4{ 0.96f, 0.38f, 0.42f, la }
            : ((m_mood == 12) ? Color4{ 0.82f, 0.44f, 0.24f, la }
             : (m_mood == 13) ? Color4{ 0.48f, 0.72f, 0.94f, la }
             : (m_mood == 11) ? Color4{ 0.26f, 0.82f, 0.78f, la }
                              : Color4{ 0.40f, 0.82f, 0.56f, la });
        if (m_cutLeafTex != 0) {
            const float dw = lp.size * 1.35f;
            const float dh = lp.size * 1.35f * squash;
            const Color4 texTint = (lp.kind == 2) ? Color4{ 1.00f, 0.54f, 0.58f, la } : Color4{ 0.94f, 1.00f, 0.96f, la };
            WinPlatform::DrawTexturedQuad(m_cutLeafTex, lx - dw * 0.5f, ly - dh * 0.5f, dw, dh,
                                          0.0f, 0.0f, 1.0f, 1.0f, texTint, lp.rotDeg);
        } else {
            const Color4 baseC = (lp.kind == 2) ? Color4{ 0.88f, 0.20f, 0.22f, la } : Color4{ 0.09f, 0.22f, 0.17f, la };
            DrawPointedLeaf(lx, ly, lp.rotDeg, lp.size * 1.05f, std::max(0.85f, lp.size * 0.22f * squash), baseC, leafTint);
        }
    }

    // 2. Post-Sobel swaying Ink Bamboo Groves (tid=316..319), Ink Swallows & Nano Banana Cyber-Ink sprites (907, 911, 912)
    const GameRect* visPortals[24]{};
    int visPortalCount = 0;
    for (const auto& r : rects) {
        if (!r.active || !r.visible || r.collected) continue;
        const float a = r.rectColor.a;
        if (a <= 0.002f) continue;

        if (r.typeId == 907 || r.typeId == 912) {
            const float cx = r.CenterX() - camX;
            const float cy = r.CenterY() - camY;
            if (cx < -64.0f || cx > viewW + 64.0f || cy < -64.0f || cy > viewH + 64.0f) continue;
            const bool isLaser = (r.typeId == 907);
            const float aimDeg = isLaser ? r.param1 : (r.curAimAngle * (180.0f / 3.1415926f));
            const bool telegraph = isLaser ? (r.mechTimer >= 0.44f && r.mechTimer < 0.64f)
                                           : (r.mechTimer < 0.45f);
            const bool activeGlow = isLaser ? r.mechOn : (r.mechTimer < 0.25f);
            if (isLaser) {
                // Clean subtle directional emitter barrel tick so laser firing direction reads even when idle
                const float rad = aimDeg * kInkDegToRad;
                const float bx = cx + std::cos(rad) * 13.0f;
                const float by = cy + std::sin(rad) * 13.0f;
                WinPlatform::DrawRotatedQuad(bx, by, 10.0f, 5.2f, aimDeg, { 0.08f, 0.10f, 0.14f, 0.96f * a });
                const Color4 tipCol = (telegraph || activeGlow)
                                    ? Color4{ 1.0f, 0.22f, 0.36f, 0.98f * a }
                                    : Color4{ 0.18f, 0.92f, 1.0f, 0.72f * a };
                WinPlatform::DrawRotatedQuad(cx + std::cos(rad) * 16.5f, cy + std::sin(rad) * 16.5f,
                                             3.2f, 3.2f, aimDeg, tipCol);
            }
            if (m_turretTex != 0) {
                const float pulse = activeGlow ? 1.06f : 1.0f;
                const float sz = (isLaser ? 38.0f : 40.0f) * pulse;
                const float rotDeg = isLaser ? 0.0f : (aimDeg * 0.20f);
                const Color4 tint = telegraph ? Color4{ 1.0f, 0.76f, 0.78f, a } : Color4{ 1.0f, 1.0f, 1.0f, a };
                WinPlatform::DrawTexturedQuad(m_turretTex, cx - sz * 0.5f, cy - sz * 0.5f, sz, sz,
                                              0.0f, 0.0f, 1.0f, 1.0f, tint, rotDeg);
            } else {
                DrawInkCircleApprox(cx, cy, 13.0f, { 0.12f, 0.15f, 0.20f, 0.96f * a });
                DrawInkCircleApprox(cx, cy, 5.5f, isLaser ? Color4{ 1.0f, 0.24f, 0.34f, 0.96f * a }
                                                          : Color4{ 0.14f, 0.96f, 1.0f, 0.96f * a });
            }
            if (telegraph || activeGlow) {
                const float rad = aimDeg * kInkDegToRad;
                const float gx = cx + std::cos(rad) * 15.0f;
                const float gy = cy + std::sin(rad) * 15.0f;
                const float blink = 0.72f + 0.28f * std::sin(globalTime * 36.0f);
                DrawInkSoftHalo(gx, gy, activeGlow ? 14.0f : 10.0f,
                                isLaser ? Color4{ 1.0f, 0.18f, 0.34f, 0.72f * blink }
                                        : Color4{ 0.14f, 0.98f, 1.0f, 0.65f * blink },
                                { 0.0f, 0.0f, 0.0f, 0.0f }, 10);
            }
            continue;
        }
        if (r.typeId == 911) {
            const float cx = r.CenterX() - camX;
            const float cy = r.CenterY() - camY;
            if (cx < -72.0f || cx > viewW + 72.0f || cy < -72.0f || cy > viewH + 72.0f) continue;
            static const Color4 kPairCols[4] = {
                { 0.18f, 0.98f, 1.0f, 1.0f },
                { 1.0f, 0.24f, 0.72f, 1.0f },
                { 1.0f, 0.84f, 0.22f, 1.0f },
                { 0.22f, 1.0f, 0.56f, 1.0f }
            };
            const int pid = std::max(0, std::min(3, (int)std::round(r.param1)));
            const Color4 pc = kPairCols[pid];
            const float pulse = 1.0f + 0.07f * std::sin(globalTime * 4.5f + (float)r.uid);
            if (m_lightHaloTex == 0) {
                DrawInkSoftHalo(cx, cy, 36.0f * pulse, { pc.r, pc.g, pc.b, 0.30f * a }, { pc.r, pc.g, pc.b, 0.0f }, 16);
            }
            if (visPortalCount < 24) visPortals[visPortalCount++] = &r;
            continue;
        }

        // Hand-painted HDR-pass World Props: Stone Lantern (185), Resonance Bell (950), Exit Shrine Torii Gate (ExitDoor / 58)
        if (r.typeId == 185 && m_lanternTex != 0) {
            const float lx = r.CenterX() - camX;
            const float lBotY = r.y2 - camY;
            const float lh = r.Height();
            if (lx < -72.0f || lx > viewW + 72.0f || lBotY < -72.0f || lBotY - lh > viewH + 72.0f) continue;
            const float drawSz = std::max(48.0f, lh * 1.12f);
            // Stone base bottom sits at y=242/256 in ink_prop_lantern.png; align flush with ground lBotY.
            const float drawY = lBotY - drawSz * (242.0f / 256.0f);
            WinPlatform::DrawTexturedQuad(m_lanternTex, lx - drawSz * 0.5f, drawY, drawSz, drawSz,
                                          0.0f, 0.0f, 1.0f, 1.0f, { 1.0f, 0.99f, 0.96f, a });
            const float eu = std::fmod(globalTime * 0.95f + (float)(r.uid % 7) * 0.17f, 1.0f);
            const float fireY = drawY + drawSz * (106.0f / 256.0f);
            WinPlatform::DrawQuad(lx + std::sin(globalTime * 5.0f + (float)r.uid) * 2.5f,
                                  fireY - 4.0f - eu * 14.0f, 1.4f, 1.4f,
                                  { 1.00f, 0.86f, 0.42f, (1.0f - eu) * 0.78f * a });
            continue;
        }
        if (r.typeId == InkTid::kResonanceBell && m_bellTex != 0) {
            const float bx = r.CenterX() - camX;
            const float bTopY = r.y1 - camY;
            const float bw = r.Width();
            const float bh = r.Height();
            if (bx < -72.0f || bx > viewW + 72.0f || bTopY + bh < -72.0f || bTopY > viewH + 72.0f) continue;
            const float ringFrac = (r.mechTimer > 0.0f) ? (1.0f - std::max(0.0f, std::min(1.0f, r.mechTimer / 0.65f))) : 0.0f;
            const float swayAng = (r.mechTimer > 0.0f)
                ? (std::sin(ringFrac * 22.0f) * 11.5f * (1.0f - ringFrac))
                : (std::sin(globalTime * 2.2f + bx * 0.03f) * 1.5f);
            const float drawSz = std::max(bw, bh) * 1.18f;
            // Top beam spans y=18..48/256 (center y=33/256) in ink_prop_bell.png; pivot cleanly around beam center.
            const float sa = swayAng * kInkDegToRad;
            const float beamCenterFrac = 33.0f / 256.0f;
            const float pivotY = bTopY + drawSz * beamCenterFrac;
            const float pivotDist = drawSz * (0.5f - beamCenterFrac);
            const float bcx = bx - std::sin(sa) * pivotDist;
            const float bcy = pivotY + std::cos(sa) * pivotDist;
            const bool lit = (r.portalCooldown > 0.0f || r.mechTimer > 0.0f);
            const Color4 bellTint = lit ? Color4{ 1.00f, 0.97f, 0.88f, a } : Color4{ 0.98f, 0.98f, 0.96f, a };
            WinPlatform::DrawTexturedQuad(m_bellTex, bcx - drawSz * 0.5f, bcy - drawSz * 0.5f, drawSz, drawSz,
                                          0.0f, 0.0f, 1.0f, 1.0f, bellTint, swayAng);
            continue;
        }
        if (r.kind == RectKind::ExitDoor && m_toriiExitTex != 0) {
            const float gx = r.CenterX() - camX;
            const float gBotY = r.y2 - camY;
            const float gw = r.Width();
            const float gh = r.Height();
            if (gx < -96.0f || gx > viewW + 96.0f || gBotY < -96.0f || gBotY - gh > viewH + 96.0f) continue;
            const float trigAnim = r.doorTriggered ? std::min(1.0f, r.doorAnimFrame / 18.0f) : 0.0f;
            const float drawSz = std::max(66.0f, gh * 1.24f) * (1.0f + trigAnim * 0.06f);
            // Stone plinth bases sit at y=366/384 in ink_prop_torii_exit.png; align flush with ground gBotY.
            const float drawY = gBotY - drawSz * (366.0f / 384.0f);
            WinPlatform::DrawTexturedQuad(m_toriiExitTex, gx - drawSz * 0.5f, drawY, drawSz, drawSz,
                                          0.0f, 0.0f, 1.0f, 1.0f, { 1.0f, 0.99f, 0.96f, a });
            for (int ek = 0; ek < 3; ++ek) {
                const float eu = std::fmod(globalTime * 0.65f + (float)ek * 0.33f, 1.0f);
                const float ex = gx + std::sin(globalTime * 3.0f + (float)ek * 2.1f) * (gw * 0.24f);
                const float ey = gBotY - 6.0f - eu * (gh * 0.78f);
                const Color4 spCol = (ek == 1) ? Color4{ 1.00f, 0.94f, 0.56f, (1.0f - eu) * 0.88f * a }
                                               : Color4{ 0.56f, 1.00f, 0.78f, (1.0f - eu) * 0.86f * a };
                WinPlatform::DrawQuad(ex - 1.0f, ey - 1.0f, 2.0f, 2.0f, spCol);
            }
            continue;
        }
        // Hand-painted HDR-pass Mechanisms: PogoSaw (914), BoostRing (948), SplitPrism (949)
        if ((r.typeId == InkTid::kPogoSaw && m_pogoSawTex != 0) ||
            (r.typeId == InkTid::kBoostRing && m_boostRingTex != 0) ||
            (r.typeId == InkTid::kSplitPrism && m_splitPrismTex != 0)) {
            float mCamX = camX;
            float mCamY = camY;
            if (alpha < 0.999f && !r.isFreeSize) {
                const float dx = r.x1 - r.renderPrevX1;
                const float dy = r.y1 - r.renderPrevY1;
                if (std::fabs(dx) < 80.0f && std::fabs(dy) < 80.0f) {
                    mCamX -= (alpha - 1.0f) * dx;
                    mCamY -= (alpha - 1.0f) * dy;
                }
            }
            const float mx = r.CenterX() - mCamX;
            const float my = r.CenterY() - mCamY;
            if (mx < -80.0f || mx > viewW + 80.0f || my < -80.0f || my > viewH + 80.0f) continue;
            if (r.typeId == InkTid::kPogoSaw) {
                const float rad = std::max(10.0f, r.hazardRadius);
                const float spinRate = (std::fabs(r.param1) > 1.0f) ? r.param1 : 220.0f;
                const float spin = globalTime * spinRate;
                // Outer tooth radius sits at r=116/128 in ink_prop_pogosaw.png; drawSz=rad*2.28f aligns teeth cleanly with hazardRadius.
                const float drawSz = rad * 2.28f;
                WinPlatform::DrawTexturedQuad(m_pogoSawTex, mx - drawSz * 0.5f, my - drawSz * 0.5f, drawSz, drawSz,
                                              0.0f, 0.0f, 1.0f, 1.0f, { 0.98f, 1.00f, 1.00f, a }, spin);
            } else if (r.typeId == InkTid::kBoostRing) {
                const float angDeg = r.param1;
                const float angRad = angDeg * kInkDegToRad;
                const float fx = std::cos(angRad), fy = std::sin(angRad);
                const float rx = -fy, ry = fx;
                const float cd = std::max(0.0f, std::min(1.0f, r.mechTimer / 0.28f));
                const float pop = 1.0f + cd * 0.24f + 0.03f * std::sin(globalTime * 4.2f + (float)r.uid);
                const float rad = std::min(r.Width(), r.Height()) * 0.48f;
                // Hollow aperture is alpha=0 for r<=57/128 in ink_prop_boostring.png; drawSz=rad*2.65f frames launch chevrons cleanly.
                const float drawSz = rad * 2.65f * pop;
                const Color4 ringTint = (cd > 0.05f)
                    ? Color4{ 1.00f, 1.00f, 0.92f, a }
                    : Color4{ 0.98f, 1.00f, 0.98f, a };
                // Subtle dark portal aperture behind chevrons so launch vector pops on bright BambooMist skies
                DrawInkCircleApprox(mx, my, drawSz * 0.42f, { 0.04f, 0.13f, 0.11f, 0.52f * a });
                WinPlatform::DrawTexturedQuad(m_boostRingTex, mx - drawSz * 0.5f, my - drawSz * 0.5f, drawSz, drawSz,
                                              0.0f, 0.0f, 1.0f, 1.0f, ringTint, globalTime * 46.0f);
                // Crisp animated directional wind chevrons inside the hollow portal center showing exact launch vector!
                const float pulseShift = std::fmod(globalTime * 2.6f, 1.0f) * 5.2f - 2.6f;
                for (int ci = 0; ci < 2; ++ci) {
                    const float off = ((ci == 0) ? -4.0f : 3.2f) + pulseShift;
                    const float ax = mx + fx * off, ay = my + fy * off;
                    const Color4 cCol = (ci == 1) ? Color4{ 0.98f, 1.00f, 0.94f, 0.98f * a }
                                                  : Color4{ kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.94f * a };
                    WinPlatform::DrawTriangle(ax + fx * 8.2f, ay + fy * 8.2f,
                                              ax - fx * 3.0f + rx * 7.2f, ay - fy * 3.0f + ry * 7.2f,
                                              ax - fx * 3.0f - rx * 7.2f, ay - fy * 3.0f - ry * 7.2f, kProjInkRim);
                    WinPlatform::DrawTriangle(ax + fx * 6.2f, ay + fy * 6.2f,
                                              ax - fx * 1.8f + rx * 5.2f, ay - fy * 1.8f + ry * 5.2f,
                                              ax - fx * 1.8f - rx * 5.2f, ay - fy * 1.8f - ry * 5.2f, cCol);
                }
            } else if (r.typeId == InkTid::kSplitPrism) {
                const int mode = ((int)std::round(r.param1)) & 3;
                float d1x = 0.0f, d1y = -1.0f, d2x = 0.0f, d2y = 1.0f;
                if (mode == 1)      { d1x = -1.0f; d1y = 0.0f;  d2x = 1.0f; d2y = 0.0f; }
                else if (mode == 2) { d1x =  1.0f; d1y = 0.0f;  d2x = 0.0f; d2y = -1.0f; }
                else if (mode == 3) { d1x =  1.0f; d1y = 0.0f;  d2x = 0.0f; d2y = 1.0f; }
                const bool lit = r.mechOn || (r.mechTimer > 0.0f);
                const float pop = 1.0f + ((r.mechTimer > 0.0f) ? (std::min(1.0f, r.mechTimer / 0.26f) * 0.22f) : 0.0f);
                const float dim = std::min(r.Width(), r.Height()) * pop;
                const Color4 cMain = lit ? Color4{ 1.0f, 0.88f, 0.34f, 0.98f * a } : Color4{ 0.22f, 0.88f, 1.0f, 0.96f * a };
                auto drawSplitNozzle = [&](float dx, float dy) {
                    const float ang = std::atan2(dy, dx) * kInkRadToDeg;
                    const float nx = mx + dx * (dim * 0.48f), ny = my + dy * (dim * 0.48f);
                    const float px = -dy, py = dx;
                    WinPlatform::DrawTriangle(nx + dx * 8.6f, ny + dy * 8.6f,
                                              nx - dx * 2.0f + px * 6.2f, ny - dy * 2.0f + py * 6.2f,
                                              nx - dx * 2.0f - px * 6.2f, ny - dy * 2.0f - py * 6.2f, kProjInkRim);
                    WinPlatform::DrawTriangle(nx + dx * 6.5f, ny + dy * 6.5f,
                                              nx - dx * 1.0f + px * 4.2f, ny - dy * 1.0f + py * 4.2f,
                                              nx - dx * 1.0f - px * 4.2f, ny - dy * 1.0f - py * 4.2f, kSafeGold);
                    WinPlatform::DrawRotatedQuad(mx + dx * (dim * 0.28f), my + dy * (dim * 0.28f), 8.5f, 2.8f, ang, cMain);
                };
                drawSplitNozzle(d1x, d1y);
                drawSplitNozzle(d2x, d2y);
                // Octagonal gimbal has cardinal cyan clasps at 0/90/180/270 deg; rotate by mode*90 deg and draw at dim*0.88f.
                const float prismRot = (float)mode * 90.0f;
                const float drawSz = dim * 0.88f;
                const Color4 prismTint = lit ? Color4{ 1.00f, 0.96f, 0.78f, a } : Color4{ 0.96f, 0.99f, 1.00f, a };
                WinPlatform::DrawTexturedQuad(m_splitPrismTex, mx - drawSz * 0.5f, my - drawSz * 0.5f, drawSz, drawSz,
                                              0.0f, 0.0f, 1.0f, 1.0f, prismTint, prismRot);
            }
            continue;
        }

        // Wave 4 Hand-Painted HDR-Pass Gameplay Props: Seal Pearl, Yin-Yang Stele, Checkpoint, Pogo Drone, Dash Crystal
        if (r.kind == RectKind::Collectible && m_pearlTex != 0) {
            const float px = r.CenterX() - camX;
            const float bob = std::sin(globalTime * 4.0f + (float)r.uid) * 2.5f;
            const float py = r.CenterY() - camY + bob;
            if (px < -48.0f || px > viewW + 48.0f || py < -48.0f || py > viewH + 48.0f) continue;
            const float pulse = 1.0f + 0.06f * std::sin(globalTime * 5.2f + (float)r.uid);
            // ink_prop_pearl.png already has crisp thick ink outline around scalloped gold medallion.
            const float drawSz = 26.0f * pulse;
            WinPlatform::DrawTexturedQuad(m_pearlTex, px - drawSz * 0.5f, py - drawSz * 0.5f, drawSz, drawSz,
                                          0.0f, 0.0f, 1.0f, 1.0f, { 1.00f, 0.99f, 0.96f, a });
            continue;
        }
        if (r.typeId == InkTid::kYinYangStele && m_steleTex != 0) {
            const float sxS = r.CenterX() - camX;
            const float botY = r.y2 - camY;
            const float sh = r.Height();
            if (sxS < -64.0f || sxS > viewW + 64.0f || botY < -64.0f || botY - sh > viewH + 64.0f) continue;
            const bool isRed = r.mechOn;
            const float flash = std::min(1.0f, r.mechTimer * 4.0f);
            // ink_prop_stele.png: plinth base at y=240/256, Yin-Yang medallion at y=108/256, roof diamond finial at y=28/256.
            const float drawSz = std::max(46.0f, sh * 1.24f) * (1.0f + 0.05f * flash);
            const float drawY = botY - drawSz * (240.0f / 256.0f);
            const Color4 phTint = isRed ? Color4{ 1.00f, 0.86f, 0.86f, a } : Color4{ 0.88f, 0.98f, 1.00f, a };
            const Color4 orbCol = isRed ? Color4{ 0.96f, 0.22f, 0.30f, 0.96f * a } : Color4{ 0.16f, 0.82f, 1.00f, 0.96f * a };
            WinPlatform::DrawTexturedQuad(m_steleTex, sxS - drawSz * 0.5f, drawY, drawSz, drawSz,
                                          0.0f, 0.0f, 1.0f, 1.0f, phTint);
            // Crisp glowing diamond over stele roof finial indicating active Red vs Blue phase clearly
            const float finY = drawY + drawSz * (28.0f / 256.0f);
            WinPlatform::DrawRotatedQuad(sxS, finY, 7.2f, 7.2f, 45.0f, { 0.04f, 0.05f, 0.08f, 0.92f * a });
            WinPlatform::DrawRotatedQuad(sxS, finY, 4.8f, 4.8f, 45.0f, orbCol);
            continue;
        }
        if (r.typeId == InkTid::kCheckpoint && m_checkpointTex != 0) {
            const float cxS = r.CenterX() - camX;
            const float botY = r.y2 - camY;
            const float ch = r.Height();
            if (cxS < -64.0f || cxS > viewW + 64.0f || botY < -64.0f || botY - ch > viewH + 64.0f) continue;
            const bool lit = r.buttonPressed;
            // ink_prop_checkpoint.png: plinth base at y=240/256, golden shoji lantern chamber at y=100/256.
            const float drawSz = std::max(48.0f, ch * 1.24f);
            const float drawY = botY - drawSz * (240.0f / 256.0f);
            const float lampY = drawY + drawSz * (100.0f / 256.0f);
            const Color4 cpTint = lit ? Color4{ 1.00f, 0.98f, 0.90f, a } : Color4{ 0.68f, 0.72f, 0.82f, a };
            if (lit) {
                WinPlatform::DrawGradientQuad(cxS - 4.5f, lampY - 26.0f, 9.0f, 28.0f,
                                              { 0.16f, 0.96f, 1.00f, 0.0f }, { 1.00f, 0.88f, 0.40f, 0.22f * a });
            }
            WinPlatform::DrawTexturedQuad(m_checkpointTex, cxS - drawSz * 0.5f, drawY, drawSz, drawSz,
                                          0.0f, 0.0f, 1.0f, 1.0f, cpTint);
            for (int ok = 0; ok < 2; ++ok) {
                const float oa = globalTime * (lit ? 2.6f : 1.3f) + (float)ok * kInkPi;
                const float ox = cxS + std::cos(oa) * 12.5f;
                const float oy = lampY + std::sin(oa) * 4.0f;
                const Color4 rCol = lit ? Color4{ 1.00f, 0.88f, 0.34f, 0.90f * a } : Color4{ 0.76f, 0.26f, 0.34f, 0.68f * a };
                WinPlatform::DrawRotatedQuad(ox, oy, 2.8f, 2.8f, 45.0f, rCol);
            }
            continue;
        }
        if (r.typeId == InkTid::kArmoredPogoDrone && m_droneTex != 0) {
            float dCamX = camX;
            float dCamY = camY;
            if (alpha < 0.999f && !r.isFreeSize) {
                const float ddx = r.x1 - r.renderPrevX1;
                const float ddy = r.y1 - r.renderPrevY1;
                if (std::fabs(ddx) < 80.0f && std::fabs(ddy) < 80.0f) {
                    dCamX -= (alpha - 1.0f) * ddx;
                    dCamY -= (alpha - 1.0f) * ddy;
                }
            }
            const float dx = r.CenterX() - dCamX;
            const float hitT = (r.mechTimer > 0.0f) ? std::min(1.0f, r.mechTimer / 0.18f) : 0.0f;
            const float dy = r.CenterY() - dCamY + hitT * 3.0f;
            const float dw = r.Width();
            const float dh = r.Height();
            if (dx < -72.0f || dx > viewW + 72.0f || dy < -72.0f || dy > viewH + 72.0f) continue;
            const bool hitFlash = (hitT > 0.01f);
            const float flick = 0.78f + 0.22f * std::sin(globalTime * 34.0f + (float)r.uid);
            // ink_prop_drone.png is a 1:1 square canvas with drone occupying x~18..238, y~62..194 (keep 1:1 aspect!).
            const float drawSz = std::max(dw * 1.18f, dh * 1.92f);
            const float nozzleY = dy + drawSz * (62.0f / 256.0f);
            // Animated crimson underside thruster fang flames directly below the 3 painted thruster bells
            for (int fk = -1; fk <= 1; ++fk) {
                const float fx = dx + (float)fk * (drawSz * (50.0f / 256.0f));
                WinPlatform::DrawTriangle(fx - 3.6f, nozzleY - 2.0f, fx + 3.6f, nozzleY - 2.0f,
                                          fx, nozzleY + 5.2f + 1.4f * flick, { 0.96f, 0.18f, 0.16f, 0.88f * flick * a });
            }
            const Color4 droneTint = hitFlash ? Color4{ 1.00f, 0.96f, 0.74f, a } : Color4{ 1.00f, 1.00f, 1.00f, a };
            WinPlatform::DrawTexturedQuad(m_droneTex, dx - drawSz * 0.5f, dy - drawSz * 0.5f, drawSz, drawSz,
                                          0.0f, 0.0f, 1.0f, 1.0f, droneTint);
            continue;
        }
        if (r.typeId == InkTid::kDashCrystal && m_dashCrystalTex != 0) {
            const float kx = r.CenterX() - camX;
            const float bob = std::sin(globalTime * 4.8f + (float)r.uid) * 2.5f;
            const float ky = r.CenterY() - camY + bob;
            if (kx < -56.0f || kx > viewW + 56.0f || ky < -56.0f || ky > viewH + 56.0f) continue;
            const float dim = std::min(r.Width(), r.Height());
            const float pulse = 1.0f + 0.05f * std::sin(globalTime * 5.8f + (float)r.uid);
            // ink_prop_dashcrystal.png has thick ink outline + open golden astral ring; draw cleanly with no box behind!
            const float drawSz = std::max(30.0f, dim * 1.56f) * pulse;
            WinPlatform::DrawTexturedQuad(m_dashCrystalTex, kx - drawSz * 0.5f, ky - drawSz * 0.5f, drawSz, drawSz,
                                          0.0f, 0.0f, 1.0f, 1.0f, { 0.98f, 1.00f, 0.98f, a });
            continue;
        }

        if (r.kind != RectKind::Decor) continue;
        const bool isBird = (r.mech == MechType::Bird);
        const bool isBamboo = (r.typeId == 316 || r.typeId == 317 || r.typeId == 318 || r.typeId == 319);
        if (!isBird && !isBamboo) continue;

        float rCamX = camX;
        float rCamY = camY;
        if (alpha < 0.999f && !r.isFreeSize) {
            float dx = r.x1 - r.renderPrevX1;
            float dy = r.y1 - r.renderPrevY1;
            if (std::fabs(dx) < 80.0f && std::fabs(dy) < 80.0f) {
                rCamX -= (alpha - 1.0f) * dx;
                rCamY -= (alpha - 1.0f) * dy;
            }
        }
        const float sx = r.x1 - rCamX;
        const float sy = r.y1 - rCamY;
        const float w = r.Width();
        const float h = r.Height();
        if (sx + w < -160.0f || sx > viewW + 160.0f || sy + h < -160.0f || sy > viewH + 160.0f) continue;
        const float cx = sx + w * 0.5f;
        const float cy = sy + h * 0.5f;

        if (isBird) {
            const Color4 birdInk{ 0.08f, 0.09f, 0.09f, 0.90f * a };
            const float dir = r.flipX ? -1.0f : 1.0f;
            if (r.birdState == 1) {
                float flap = std::sin(r.birdAnimFrame * 1.4f) * 34.0f;
                WinPlatform::DrawRotatedQuad(cx, cy, 8.5f, 2.8f, dir * -6.0f, birdInk);
                WinPlatform::DrawRotatedQuad(cx - dir * 5.0f, cy + 1.5f, 5.5f, 1.4f, dir * 24.0f, birdInk);
                WinPlatform::DrawRotatedQuad(cx - dir * 1.0f, cy - 3.5f, 9.5f, 1.8f, -26.0f + flap, birdInk);
                WinPlatform::DrawRotatedQuad(cx + dir * 2.0f, cy - 3.0f, 8.5f, 1.6f, 24.0f - flap, birdInk);
            } else {
                float bob = std::sin(globalTime * 2.4f + (float)r.uid * 1.7f) * 0.8f;
                WinPlatform::DrawRotatedQuad(cx, cy + bob + 1.0f, 7.2f, 3.8f, dir * -12.0f, birdInk);
                DrawInkCircleApprox(cx + dir * 3.0f, cy + bob - 1.8f, 3.6f, birdInk);
                WinPlatform::DrawRotatedQuad(cx - dir * 4.5f, cy + bob + 2.4f, 5.8f, 1.3f, dir * 28.0f, birdInk);
            }
        } else {
            const float sway = std::sin(globalTime * 1.6f + (float)r.uid) * 4.5f;
            const Color4 stalk{ 0.11f, 0.19f, 0.16f, 0.82f * a };
            const Color4 leafMain{ 0.14f, 0.30f, 0.24f, 0.78f * a };
            const Color4 leafSub{ 0.18f, 0.36f, 0.28f, 0.64f * a };
            const int stalks = (w >= 46.0f) ? 3 : 2;
            for (int s = 0; s < stalks; ++s) {
                float ox = (float)(s - (stalks - 1) * 0.5f) * (w * 0.28f);
                float sh = h * (s == 1 ? 0.98f : 0.82f);
                float ang = sway * 0.7f + (float)(s - 1) * 5.5f;
                float rad = ang * kInkDegToRad;
                float baseX = cx + ox;
                float baseY = sy + h;
                float topX = baseX + std::sin(rad) * sh;
                float topY = baseY - std::cos(rad) * sh;
                WinPlatform::DrawRotatedQuad((baseX + topX) * 0.5f, (baseY + topY) * 0.5f, 2.3f, sh, ang, stalk);
                const float nodeFs[3] = { 0.34f, 0.62f, 0.86f };
                for (float f : nodeFs) {
                    float nx = baseX + (topX - baseX) * f;
                    float ny = baseY + (topY - baseY) * f;
                    WinPlatform::DrawRotatedQuad(nx, ny, 3.6f, 0.9f, ang, { 0.88f, 0.90f, 0.84f, 0.58f * a });
                }
                float side = ((s + r.uid) & 1) ? 1.0f : -1.0f;
                float nx1 = baseX + (topX - baseX) * 0.88f;
                float ny1 = baseY + (topY - baseY) * 0.88f;
                float nx2 = baseX + (topX - baseX) * 0.60f;
                float ny2 = baseY + (topY - baseY) * 0.60f;
                DrawBambooLeafCluster(nx1, ny1, side, ang, 1.15f, leafMain);
                DrawBambooLeafCluster(nx2, ny2, -side, ang, 0.82f, leafSub);
            }
        }
    }

    // Two-pass dimensional render for all visible Warp Portals (tid=911):
    // Pass A (alpha-blended): dark sumi-ink rim + deep void aperture + spinning arcs + Daoist diamond seal + crisp painted ink vortex.
    // Pass B (restrained additive): counter-rotating energy shimmer + gentle core glint + warp-cooldown pulse.
    if (visPortalCount > 0) {
        struct PortalPalette { Color4 col, hi, voidCol; };
        static const PortalPalette kPairPal[4] = {
            { { 0.06f, 0.72f, 0.94f, 1.0f }, { 0.48f, 0.98f, 1.00f, 1.0f }, { 0.03f, 0.12f, 0.22f, 1.0f } }, // 0 Azure Cyan
            { { 0.92f, 0.16f, 0.58f, 1.0f }, { 1.00f, 0.58f, 0.84f, 1.0f }, { 0.18f, 0.03f, 0.13f, 1.0f } }, // 1 Crimson-Magenta
            { { 0.90f, 0.62f, 0.08f, 1.0f }, { 1.00f, 0.90f, 0.46f, 1.0f }, { 0.18f, 0.11f, 0.02f, 1.0f } }, // 2 Imperial Amber-Gold
            { { 0.08f, 0.78f, 0.44f, 1.0f }, { 0.46f, 1.00f, 0.74f, 1.0f }, { 0.03f, 0.16f, 0.10f, 1.0f } }  // 3 Jade Emerald
        };
        auto drawDisc = [](float cx, float cy, float r, const Color4& c, int segs) {
            const float step = (kInkPi * 2.0f) / (float)segs;
            for (int si = 0; si < segs; ++si) {
                const float a0 = (float)si * step;
                const float a1 = (float)(si + 1) * step;
                WinPlatform::DrawTriangle(cx, cy, cx + std::cos(a0) * r, cy + std::sin(a0) * r,
                                          cx + std::cos(a1) * r, cy + std::sin(a1) * r, c);
            }
        };
        auto drawRingArc = [](float cx, float cy, float rIn, float rOut, float a0, float a1, const Color4& c, int segs) {
            const float step = (a1 - a0) / (float)segs;
            for (int si = 0; si < segs; ++si) {
                const float t0 = a0 + (float)si * step;
                const float t1 = a0 + (float)(si + 1) * step;
                const float c0 = std::cos(t0), s0 = std::sin(t0);
                const float c1 = std::cos(t1), s1 = std::sin(t1);
                WinPlatform::DrawPolyQuad(cx + c0 * rIn,  cy + s0 * rIn,  c,
                                          cx + c0 * rOut, cy + s0 * rOut, c,
                                          cx + c1 * rOut, cy + s1 * rOut, c,
                                          cx + c1 * rIn,  cy + s1 * rIn,  c);
            }
        };

        // Pass A: Alpha-Blended Dimensional Structure (crisp on bright cream skies AND dark nights!)
        WinPlatform::SetAdditiveBlending(false);
        for (int pi = 0; pi < visPortalCount; ++pi) {
            const GameRect& r = *visPortals[pi];
            const float a = r.rectColor.a;
            const float cx = r.CenterX() - camX;
            const float cy = r.CenterY() - camY;
            const int pid = std::max(0, std::min(3, (int)std::round(r.param1)));
            const PortalPalette& pal = kPairPal[pid];
            const float pulse = 1.0f + 0.055f * std::sin(globalTime * 4.2f + (float)r.uid);

            // 1. Outer dark sumi-ink rim disc (guarantees razor contrast on bright skies)
            drawDisc(cx, cy, 22.0f * pulse, { 0.04f, 0.05f, 0.08f, 0.94f * a }, 20);
            // 2. Saturated pair-colored structural ring
            drawRingArc(cx, cy, 16.4f * pulse, 20.0f * pulse, 0.0f, kInkPi * 2.0f,
                        { pal.col.r, pal.col.g, pal.col.b, 0.96f * a }, 20);
            // 3. Deep dimensional void aperture (rich radial depth)
            DrawInkSoftHalo(cx, cy, 16.4f * pulse,
                            { pal.voidCol.r * 0.55f, pal.voidCol.g * 0.55f, pal.voidCol.b * 0.55f, 0.96f * a },
                            { std::min(1.0f, pal.voidCol.r * 1.45f), std::min(1.0f, pal.voidCol.g * 1.45f),
                              std::min(1.0f, pal.voidCol.b * 1.45f), 0.94f * a }, 20);
            // 4. Four spinning curved inner vortex arcs inside the dark void
            const float arcSpin = globalTime * 2.4f;
            for (int k = 0; k < 4; ++k) {
                const float sa = arcSpin + (float)k * (kInkPi * 0.5f);
                drawRingArc(cx, cy, 10.4f * pulse, 12.6f * pulse, sa, sa + 1.05f,
                            { pal.hi.r, pal.hi.g, pal.hi.b, 0.84f * a }, 6);
            }
            // 5. Counter-rotating central Daoist diamond seal
            const float sealDeg = -globalTime * 85.0f;
            WinPlatform::DrawRotatedQuad(cx, cy, 11.5f * pulse, 11.5f * pulse, sealDeg,
                                         { 0.04f, 0.05f, 0.08f, 0.94f * a });
            WinPlatform::DrawRotatedQuad(cx, cy, 7.5f * pulse, 7.5f * pulse, sealDeg,
                                         { pal.col.r, pal.col.g, pal.col.b, 0.96f * a });
            WinPlatform::DrawRotatedQuad(cx, cy, 4.2f * pulse, 4.2f * pulse, sealDeg,
                                         { pal.hi.r * 0.35f + 0.65f, pal.hi.g * 0.35f + 0.65f,
                                           pal.hi.b * 0.35f + 0.65f, 0.98f * a });
            // 6. Alpha-blended hand-painted vortex texture (preserves dark sumi-e brush strokes!)
            if (m_portalTex != 0) {
                const float outerSz = 50.0f * pulse;
                WinPlatform::DrawTexturedQuad(m_portalTex, cx - outerSz * 0.5f, cy - outerSz * 0.5f, outerSz, outerSz,
                                              0.0f, 0.0f, 1.0f, 1.0f,
                                              { pal.col.r * 0.72f + 0.28f, pal.col.g * 0.72f + 0.28f,
                                                pal.col.b * 0.72f + 0.28f, 0.90f * a },
                                              globalTime * 68.0f);
            }
            // 7. Four slowly orbiting dark-backed cardinal rune nodes
            for (int k = 0; k < 4; ++k) {
                const float ra = globalTime * 1.25f + (float)k * (kInkPi * 0.5f);
                const float px = cx + std::cos(ra) * 23.8f * pulse;
                const float py = cy + std::sin(ra) * 23.8f * pulse;
                const float rd = ra * kInkRadToDeg + 45.0f;
                WinPlatform::DrawRotatedQuad(px, py, 6.6f, 6.6f, rd, { 0.04f, 0.05f, 0.08f, 0.94f * a });
                WinPlatform::DrawRotatedQuad(px, py, 3.8f, 3.8f, rd, { pal.hi.r, pal.hi.g, pal.hi.b, 0.98f * a });
            }
        }

        // Pass B: Restrained Additive Energy Shimmer (accentuates without washing out bright skies or blowing out dark stages)
        WinPlatform::SetAdditiveBlending(true);
        for (int pi = 0; pi < visPortalCount; ++pi) {
            const GameRect& r = *visPortals[pi];
            const float a = r.rectColor.a;
            const float cx = r.CenterX() - camX;
            const float cy = r.CenterY() - camY;
            const int pid = std::max(0, std::min(3, (int)std::round(r.param1)));
            const PortalPalette& pal = kPairPal[pid];
            const float pulse = 1.0f + 0.055f * std::sin(globalTime * 4.2f + (float)r.uid);
            const float cdBoost = (r.portalCooldown > 0.0f) ? std::min(1.0f, r.portalCooldown / 0.55f) : 0.0f;

            if (m_portalTex != 0) {
                const float innerSz = 40.0f * pulse;
                WinPlatform::DrawTexturedQuad(m_portalTex, cx - innerSz * 0.5f, cy - innerSz * 0.5f, innerSz, innerSz,
                                              0.0f, 0.0f, 1.0f, 1.0f,
                                              { pal.hi.r, pal.hi.g, pal.hi.b, (0.36f + 0.24f * cdBoost) * a },
                                              -globalTime * 105.0f);
            }
            if (m_lightHaloTex != 0) {
                const float coreSz = (20.0f + 10.0f * cdBoost) * pulse;
                WinPlatform::DrawTexturedQuad(m_lightHaloTex, cx - coreSz * 0.5f, cy - coreSz * 0.5f, coreSz, coreSz,
                                              0.0f, 0.0f, 1.0f, 1.0f,
                                              { pal.hi.r, pal.hi.g, pal.hi.b, (0.30f + 0.26f * cdBoost) * a },
                                              -globalTime * 45.0f);
            } else {
                DrawInkSoftHalo(cx, cy, (9.0f + 5.0f * cdBoost) * pulse,
                                { pal.hi.r, pal.hi.g, pal.hi.b, (0.34f + 0.26f * cdBoost) * a },
                                { pal.col.r, pal.col.g, pal.col.b, 0.0f }, 10);
            }
            if (cdBoost > 0.02f) {
                const float ringR = 20.0f + (1.0f - cdBoost) * 18.0f;
                drawRingArc(cx, cy, ringR - 1.8f, ringR + 1.2f, 0.0f, kInkPi * 2.0f,
                            { pal.hi.r, pal.hi.g, pal.hi.b, 0.42f * cdBoost * a }, 20);
            }
        }
        WinPlatform::SetAdditiveBlending(false);
    }

    // 2b. Distant Living Ambient Silhouettes (gliding sky birds / underwater pearl bubbles / forge embers / starlight glints)
    if (m_mood == 0 || m_mood == 4 || m_mood == 5 || m_mood == 8 || m_mood == 10) {
        const Color4 craneCol = (m_mood == 4 || m_mood == 8) ? Color4{ 0.36f, 0.30f, 0.24f, 0.34f }
                              : (m_mood == 10)               ? Color4{ 0.10f, 0.24f, 0.18f, 0.38f }
                                                             : Color4{ 0.14f, 0.20f, 0.20f, 0.36f };
        for (int b = 0; b < 3; ++b) {
            const float spd = 16.0f + (float)b * 4.5f;
            const float bx = std::fmod(globalTime * spd + (float)b * 280.0f - camX * 0.10f + 2400.0f, viewW + 140.0f) - 70.0f;
            const float by = viewH * (0.14f + (float)b * 0.07f) + std::sin(globalTime * 0.9f + (float)b * 2.1f) * 8.0f;
            const float flap = std::sin(globalTime * 5.2f + (float)b * 1.9f) * 3.4f;
            WinPlatform::DrawTriangle(bx - 5.5f, by - flap, bx, by, bx - 1.5f, by + 1.4f, craneCol);
            WinPlatform::DrawTriangle(bx + 5.5f, by - flap, bx, by, bx + 1.5f, by + 1.4f, craneCol);
        }
    } else if (m_mood == 11) {
        // SunkenShrine: rising subtle translucent pearl/bubble wisps drifting upward through underwater ruins
        WinPlatform::SetAdditiveBlending(true);
        for (int bi = 0; bi < 16; ++bi) {
            const uint32_t hv = hash2i(bi * 29, 711);
            const float seedX = (float)(hv & 1023u) / 1024.0f;
            const float seedY = (float)((hv >> 10) & 1023u) / 1024.0f;
            const float riseSpd = 12.0f + (float)((hv >> 20) & 7u) * 2.6f;
            const float bx = std::fmod(seedX * viewW - camX * 0.26f + 4000.0f, viewW + 40.0f) - 20.0f
                           + std::sin(globalTime * (1.2f + (float)(bi % 4) * 0.3f) + (float)bi * 1.7f) * 7.0f;
            const float by = std::fmod(seedY * viewH - globalTime * riseSpd - camY * 0.16f + 8000.0f, viewH + 36.0f) - 18.0f;
            const float bRad = 2.0f + (float)(bi % 4) * 0.95f;
            const float yEdge = std::min(1.0f, std::min((by + 16.0f) / 36.0f, (viewH + 16.0f - by) / 36.0f));
            const float ba = 0.24f * std::max(0.0f, yEdge);
            DrawInkSoftHalo(bx, by, bRad * 2.2f, { 0.32f, 0.96f, 1.00f, ba }, { 0.18f, 0.88f, 1.00f, 0.0f }, 8);
            DrawInkCircleApprox(bx, by, bRad * 1.35f, { 0.72f, 0.98f, 1.00f, ba * 0.75f });
            WinPlatform::DrawQuad(bx - bRad * 0.35f, by - bRad * 0.35f, 1.2f, 1.2f, { 0.98f, 1.00f, 1.00f, ba * 1.4f });
        }
        WinPlatform::SetAdditiveBlending(false);
    } else if (m_mood == 12) {
        // VolcanicForge: rising glowing molten forge embers drifting upward from abyssal foundry
        WinPlatform::SetAdditiveBlending(true);
        for (int ei = 0; ei < 14; ++ei) {
            const uint32_t hv = hash2i(ei * 31, 812);
            const float seedX = (float)(hv & 1023u) / 1024.0f;
            const float seedY = (float)((hv >> 10) & 1023u) / 1024.0f;
            const float riseSpd = 18.0f + (float)((hv >> 20) & 7u) * 3.8f;
            const float ex = std::fmod(seedX * viewW + globalTime * 6.0f - camX * 0.24f + 4000.0f, viewW + 40.0f) - 20.0f
                           + std::sin(globalTime * 2.1f + (float)ei * 1.4f) * 8.0f;
            const float ey = std::fmod(seedY * viewH - globalTime * riseSpd - camY * 0.14f + 8000.0f, viewH + 36.0f) - 18.0f;
            const float flick = 0.55f + 0.45f * std::sin(globalTime * 7.0f + (float)ei * 2.3f);
            const Color4 eCol = (ei & 1) ? Color4{ 1.00f, 0.42f, 0.12f, 0.48f * flick }
                                         : Color4{ 1.00f, 0.80f, 0.26f, 0.44f * flick };
            DrawInkSoftHalo(ex, ey, 4.8f, eCol, { eCol.r, eCol.g, eCol.b, 0.0f }, 6);
            WinPlatform::DrawQuad(ex - 0.9f, ey - 0.9f, 1.8f, 1.8f, { 1.00f, 0.94f, 0.72f, 0.65f * flick });
        }
        WinPlatform::SetAdditiveBlending(false);
    } else if (m_mood == 13) {
        // AstralObservatory: delicate twinkling starlight glints & celestial dust across upper sky
        WinPlatform::SetAdditiveBlending(true);
        for (int si = 0; si < 12; ++si) {
            const uint32_t hv = hash2i(si * 37, 913);
            const float sxS = std::fmod((float)(hv & 1023u) / 1024.0f * viewW - camX * 0.06f + 4000.0f, viewW + 40.0f) - 20.0f;
            const float syS = viewH * (0.06f + (float)((hv >> 10) & 255u) / 256.0f * 0.36f);
            const float twk = 0.30f + 0.70f * std::pow(0.5f + 0.5f * std::sin(globalTime * (1.6f + (float)(si % 5) * 0.45f) + (float)si * 1.9f), 2.0f);
            const Color4 stCol = (si & 1) ? Color4{ 0.98f, 0.88f, 0.52f, 0.48f * twk }
                                          : Color4{ 0.78f, 0.84f, 1.00f, 0.44f * twk };
            const float arm = 3.2f + twk * 3.0f;
            WinPlatform::DrawQuad(sxS - arm, syS - 0.5f, arm * 2.0f, 1.0f, stCol);
            WinPlatform::DrawQuad(sxS - 0.5f, syS - arm, 1.0f, arm * 2.0f, stCol);
            WinPlatform::DrawQuad(sxS - 0.9f, syS - 0.9f, 1.8f, 1.8f, { 1.00f, 0.98f, 0.94f, 0.62f * twk });
        }
        WinPlatform::SetAdditiveBlending(false);
    } else if (m_mood == 1 || m_mood == 2 || m_mood == 3) {
        WinPlatform::SetAdditiveBlending(true);
        for (int k = 0; k < 4; ++k) {
            const float blink = 0.5f + 0.5f * std::sin(globalTime * (1.8f + (float)k * 0.45f) + (float)k * 2.3f);
            if (blink < 0.35f) continue;
            const float bx = std::fmod((float)k * 245.0f + 92.0f - camX * 0.08f + 2400.0f, viewW + 60.0f) - 30.0f;
            const float by = viewH * (0.16f + (float)(k % 3) * 0.085f);
            const Color4 bc = ((k & 1) == 0) ? Color4{ 1.00f, 0.18f, 0.28f, 0.42f * blink }
                                             : Color4{ 0.14f, 0.96f, 1.00f, 0.38f * blink };
            DrawInkSoftHalo(bx, by, 5.5f, bc, { bc.r, bc.g, bc.b, 0.0f }, 8);
            WinPlatform::DrawQuad(bx - 1.0f, by - 1.0f, 2.0f, 2.0f, { 1.0f, 0.96f, 0.96f, 0.55f * blink });
        }
        WinPlatform::SetAdditiveBlending(false);
    }

    // 2c. 2D Volumetric God Rays (Tyndall sun/moon/aurora shafts) + Light-Caught Floating Dust Motes
    {
        const Color4 rayCol = (m_mood == 13) ? Color4{ 0.88f, 0.82f, 1.00f, 0.078f }
                            : (m_mood == 12) ? Color4{ 1.00f, 0.52f, 0.18f, 0.075f }
                            : (m_mood == 11) ? Color4{ 0.24f, 0.96f, 1.00f, 0.095f }
                            : (m_mood == 10) ? Color4{ 0.72f, 0.98f, 0.74f, 0.088f }
                            : (m_mood == 9)  ? Color4{ 0.82f, 0.44f, 1.00f, 0.072f }
                            : (m_mood == 8)  ? Color4{ 1.00f, 0.86f, 0.44f, 0.095f }
                            : (m_mood == 7)  ? Color4{ 0.32f, 0.96f, 0.88f, 0.085f }
                            : (m_mood == 6)  ? Color4{ 0.28f, 0.96f, 0.78f, 0.078f }
                            : (m_mood == 5)  ? Color4{ 1.00f, 0.78f, 0.84f, 0.080f }
                            : (m_mood == 4)  ? Color4{ 1.00f, 0.95f, 0.78f, 0.090f }
                            : (m_mood == 3)  ? Color4{ 1.00f, 0.28f, 0.36f, 0.068f }
                            : (m_mood == 2)  ? Color4{ 0.38f, 0.78f, 1.00f, 0.058f }
                            : (m_mood == 1)  ? Color4{ 1.00f, 0.62f, 0.34f, 0.092f }
                                             : Color4{ 0.88f, 0.98f, 0.92f, 0.082f };
        const float slantX = (m_mood == 7)  ? -48.0f
                           : (m_mood == 11) ? -68.0f
                           : (m_mood == 13) ? -110.0f
                           : (m_mood == 12) ? -140.0f
                           : (m_mood == 10) ? -160.0f
                           : (m_mood == 2 || m_mood == 3) ? -125.0f
                                                          : -175.0f;
        float rayTopX[4]{};
        float rayWidth[4]{};
        WinPlatform::SetAdditiveBlending(true);
        for (int ri = 0; ri < 4; ++ri) {
            const float baseFrac = 0.22f + (float)ri * 0.23f;
            const float drift = std::sin(globalTime * (0.28f + (float)ri * 0.07f) + (float)ri * 1.9f) * 26.0f;
            const float parShift = std::fmod(-camX * 0.12f, viewW * 0.45f);
            float tx = viewW * baseFrac + drift + parShift * 0.25f;
            if (tx < -80.0f) tx += viewW + 160.0f;
            if (tx > viewW + 140.0f) tx -= viewW + 160.0f;
            const float rw = (ri == 1 || ri == 2) ? 78.0f : 52.0f;
            rayTopX[ri] = tx;
            rayWidth[ri] = rw;
            const float breath = 0.72f + 0.28f * std::sin(globalTime * (0.55f + (float)ri * 0.14f) + (float)ri * 2.4f);
            const Color4 peakC{ rayCol.r, rayCol.g, rayCol.b, rayCol.a * 1.15f * breath };
            const Color4 zeroC{ rayCol.r, rayCol.g, rayCol.b, 0.0f };
            const float bx = tx + slantX;
            const float topHalf = rw * 0.78f;
            const float botHalf = rw * 1.18f;
            // Soft Gaussian-feathered left & right halves (alpha 0 -> peak -> 0, zero hard beam borders)
            WinPlatform::DrawPolyQuad(tx - topHalf, -12.0f, zeroC,
                                      tx, -12.0f, peakC,
                                      bx, viewH * 0.92f, zeroC,
                                      bx - botHalf, viewH * 0.92f, zeroC);
            WinPlatform::DrawPolyQuad(tx, -12.0f, peakC,
                                      tx + topHalf, -12.0f, zeroC,
                                      bx + botHalf, viewH * 0.92f, zeroC,
                                      bx, viewH * 0.92f, zeroC);
        }

        // Drifting air dust motes / golden pollen / cavern spores (brighten organically inside light shafts)
        for (int mi = 0; mi < 30; ++mi) {
            const uint32_t hv = hash2i(mi * 17, 313 + m_mood);
            const float seedX = (float)(hv & 1023u) / 1024.0f;
            const float seedY = (float)((hv >> 10) & 1023u) / 1024.0f;
            const float spdX = 5.0f + (float)((hv >> 20) & 7u) * 1.8f;
            const float spdY = (m_mood == 6 || m_mood == 9 || m_mood == 11 || m_mood == 12)
                                   ? -(6.0f + (float)(mi % 5) * 1.4f)
                                   : (2.0f + (float)(mi % 4) * 1.1f);
            float mx = std::fmod(seedX * viewW + globalTime * spdX - camX * 0.22f + 4000.0f, viewW + 40.0f) - 20.0f;
            float my = std::fmod(seedY * viewH + globalTime * spdY - camY * 0.14f + 4000.0f, viewH + 30.0f) - 15.0f;
            mx += std::sin(globalTime * 1.3f + (float)mi * 1.7f) * 6.5f;
            const float yFrac = std::max(0.0f, std::min(1.0f, my / std::max(1.0f, viewH)));
            float beamBoost = 0.0f;
            for (int ri = 0; ri < 4; ++ri) {
                const float beamCenter = rayTopX[ri] + slantX * (yFrac / 0.92f);
                const float halfW = rayWidth[ri] * (0.55f + 0.35f * yFrac);
                const float dist = std::fabs(mx - beamCenter);
                if (dist < halfW) {
                    const float b = 1.0f - dist / halfW;
                    if (b > beamBoost) beamBoost = b;
                }
            }
            const float twk = 0.45f + 0.55f * std::sin(globalTime * (2.2f + (float)(mi % 5) * 0.45f) + (float)mi);
            const float ma = (0.14f + 0.48f * beamBoost) * twk;
            const float sz = 1.3f + beamBoost * 1.4f;
            if (beamBoost > 0.25f) {
                DrawInkSoftHalo(mx, my, sz * 2.8f, { rayCol.r, rayCol.g, rayCol.b, ma * 0.48f },
                                { rayCol.r, rayCol.g, rayCol.b, 0.0f }, 6);
            }
            WinPlatform::DrawQuad(mx - sz * 0.5f, my - sz * 0.5f, sz, sz,
                                  { std::min(1.0f, rayCol.r + 0.25f), std::min(1.0f, rayCol.g + 0.25f),
                                    std::min(1.0f, rayCol.b + 0.25f), ma });
        }
        WinPlatform::SetAdditiveBlending(false);
    }

    // 3. Two-Layer Smooth Undulating Abyss Cloud Sea / Valley Mist pinned to bottom edge (14-mood tailored)
    {
        const Color4 seaCol = (m_mood == 13) ? Color4{ 0.20f, 0.18f, 0.44f, 0.34f }
                            : (m_mood == 12) ? Color4{ 0.88f, 0.24f, 0.08f, 0.38f }
                            : (m_mood == 11) ? Color4{ 0.08f, 0.38f, 0.48f, 0.36f }
                            : (m_mood == 10) ? Color4{ 0.78f, 0.94f, 0.84f, 0.36f }
                            : (m_mood == 9)  ? Color4{ 0.38f, 0.18f, 0.58f, 0.32f }
                            : (m_mood == 8)  ? Color4{ 0.98f, 0.88f, 0.64f, 0.34f }
                            : (m_mood == 7)  ? Color4{ 0.72f, 0.92f, 0.98f, 0.32f }
                            : (m_mood == 6)  ? Color4{ 0.14f, 0.56f, 0.50f, 0.32f }
                            : (m_mood == 5)  ? Color4{ 0.98f, 0.84f, 0.86f, 0.32f }
                            : (m_mood == 4)  ? Color4{ 0.98f, 0.96f, 0.90f, 0.38f }
                            : (m_mood == 3)  ? Color4{ 0.36f, 0.10f, 0.16f, 0.34f }
                            : (m_mood == 2)  ? Color4{ 0.12f, 0.20f, 0.32f, 0.34f }
                            : (m_mood == 1)  ? Color4{ 0.86f, 0.48f, 0.34f, 0.30f }
                                             : Color4{ 0.92f, 0.94f, 0.90f, 0.34f };
        const Color4 seaZero{ seaCol.r, seaCol.g, seaCol.b, 0.0f };
        const float mistTopY = viewH * 0.82f;
        WinPlatform::DrawGradientQuad(0.0f, mistTopY, viewW, viewH - mistTopY, seaZero, { seaCol.r, seaCol.g, seaCol.b, seaCol.a * 0.72f });

        // Layer A (back slow mist ribbon) & Layer B (front drifting billows)
        for (int layer = 0; layer < 2; ++layer) {
            const float par = (layer == 0) ? 0.22f : 0.44f;
            const float spd = (layer == 0) ? 10.0f : -17.0f;
            const float baseH = (layer == 0) ? (viewH * 0.13f) : (viewH * 0.09f);
            const float alphaMul = (layer == 0) ? 0.48f : 0.62f;
            constexpr int kSlices = 22;
            const float sliceW = (viewW + 40.0f) / (float)kSlices;
            for (int s = 0; s < kSlices; ++s) {
                const float x0 = -20.0f + (float)s * sliceW;
                const float x1 = x0 + sliceW;
                const float wx0 = x0 + camX * par + globalTime * spd;
                const float wx1 = x1 + camX * par + globalTime * spd;
                const float h0 = baseH + std::sin(wx0 * 0.011f + (float)layer * 2.1f) * 11.0f + std::cos(wx0 * 0.023f) * 5.0f;
                const float h1 = baseH + std::sin(wx1 * 0.011f + (float)layer * 2.1f) * 11.0f + std::cos(wx1 * 0.023f) * 5.0f;
                const Color4 cBot{ seaCol.r, seaCol.g, seaCol.b, seaCol.a * alphaMul };
                WinPlatform::DrawPolyQuad(x0, viewH - h0, seaZero,
                                          x1, viewH - h1, seaZero,
                                          x1, viewH + 4.0f, cBot,
                                          x0, viewH + 4.0f, cBot);
            }
        }
    }

    // 3b. Soft Emissive Bloom Layering (HDR additive painterly m_lightHaloTex blooms + m_shockRingTex acoustic waves)
    {
        WinPlatform::SetAdditiveBlending(true);
        auto drawVelvetBloom = [&](float bx, float by, float innerR, float outerR, const Color4& col, float inten) {
            // Wave 4 Anti-Glare Comfort Calibration: velvety blooms on bright stages, dark-rimmed & eye-friendly
            const bool ultraBrightMood = (m_mood == 4 || m_mood == 7 || m_mood == 8 || m_mood == 10);
            const bool softDayMood = (m_mood == 0 || m_mood == 1 || m_mood == 5);
            const float dayDim = ultraBrightMood ? 0.44f : (softDayMood ? 0.56f : 0.82f);
            const float aOut = 0.21f * inten * dayDim;
            const float aIn  = 0.34f * inten * dayDim;
            const Color4 coreTint{ std::min(1.0f, col.r + 0.16f), std::min(1.0f, col.g + 0.16f), std::min(1.0f, col.b + 0.16f), aIn };
            if (m_lightHaloTex != 0) {
                const float outSz = outerR * 2.35f;
                const float inSz  = innerR * 2.30f;
                WinPlatform::DrawTexturedQuad(m_lightHaloTex, bx - outSz * 0.5f, by - outSz * 0.5f, outSz, outSz,
                                              0.0f, 0.0f, 1.0f, 1.0f, { col.r, col.g, col.b, aOut });
                WinPlatform::DrawTexturedQuad(m_lightHaloTex, bx - inSz * 0.5f, by - inSz * 0.5f, inSz, inSz,
                                              0.0f, 0.0f, 1.0f, 1.0f, coreTint);
            } else {
                DrawInkSoftHalo(bx, by, outerR, { col.r, col.g, col.b, aOut * 0.72f }, { col.r, col.g, col.b, 0.0f }, 14);
                DrawInkSoftHalo(bx, by, innerR, { coreTint.r, coreTint.g, coreTint.b, aIn * 0.80f }, { col.r, col.g, col.b, 0.0f }, 12);
            }
        };
        for (const auto& r : rects) {
            if (!r.active || !r.visible || r.collected || r.rectColor.a <= 0.05f) continue;
            const float sx = r.CenterX() - camX;
            const float sy = r.CenterY() - camY;
            const float cullR = (r.typeId == InkTid::kResonanceBell && r.mechTimer > 0.0f) ? 240.0f : 96.0f;
            if (sx < -cullR || sx > viewW + cullR || sy < -cullR || sy > viewH + cullR) continue;
            const float ra = r.rectColor.a;
            if (r.typeId == 185 || r.typeId == 70 || r.typeId == 74) {
                const float fl = 0.86f + 0.10f * std::sin(globalTime * 6.4f + (float)r.uid)
                               + 0.05f * std::sin(globalTime * 14.8f + (float)r.uid * 1.9f);
                const float lampY = (r.typeId == 185 && m_lanternTex != 0)
                    ? (r.y2 - std::max(48.0f, r.Height() * 1.12f) * (136.0f / 256.0f) - camY)
                    : (r.y1 + std::min(16.0f, r.Height() * 0.30f) - camY);
                drawVelvetBloom(sx, lampY, 17.0f * fl, 46.0f * fl, { 1.00f, 0.68f, 0.24f, 1.0f }, fl * ra);
            } else if (r.kind == RectKind::ExitDoor) {
                const float trigBoost = r.doorTriggered ? (1.0f + std::min(1.0f, r.doorAnimFrame / 18.0f) * 0.45f) : 1.0f;
                const float pl = 0.88f + 0.12f * std::sin(globalTime * 3.6f);
                const float gateGlowY = (m_toriiExitTex != 0)
                    ? (r.y2 - std::max(66.0f, r.Height() * 1.24f) * (130.0f / 384.0f) - camY)
                    : (sy + 2.0f);
                const Color4 gateCol = (m_toriiExitTex != 0)
                    ? Color4{ 0.54f, 1.00f, 0.78f, 1.0f }
                    : Color4{ 1.00f, 0.56f, 0.24f, 1.0f };
                drawVelvetBloom(sx, gateGlowY, 28.0f * pl * trigBoost, 72.0f * pl * trigBoost, gateCol, pl * ra);
            } else if (r.typeId == 911) {
                static const Color4 kPCols[4] = {
                    { 0.16f, 0.96f, 1.00f, 1.0f }, { 1.00f, 0.24f, 0.72f, 1.0f },
                    { 1.00f, 0.84f, 0.24f, 1.0f }, { 0.22f, 1.00f, 0.56f, 1.0f }
                };
                const int pid = std::max(0, std::min(3, (int)std::round(r.param1)));
                drawVelvetBloom(sx, sy, 16.0f, 40.0f, kPCols[pid], 0.65f * ra);
            } else if (r.typeId == InkTid::kPogoSaw && m_pogoSawTex != 0) {
                const float rad = std::max(10.0f, r.hazardRadius);
                drawVelvetBloom(sx, sy, rad * 0.85f, rad * 1.95f, { 0.16f, 0.94f, 1.00f, 1.0f }, 0.76f * ra);
            } else if (r.typeId == InkTid::kBoostRing) {
                const float cd = std::max(0.0f, std::min(1.0f, r.mechTimer / 0.28f));
                const float pop = 1.0f + cd * 0.28f;
                drawVelvetBloom(sx, sy, 18.0f * pop, 44.0f * pop, kSafeJade, (0.92f + 0.45f * cd) * ra);
            } else if (r.typeId == InkTid::kSplitPrism) {
                const bool lit = r.mechOn || (r.mechTimer > 0.0f);
                const float pop = 1.0f + ((r.mechTimer > 0.0f) ? (std::min(1.0f, r.mechTimer / 0.26f) * 0.24f) : 0.0f);
                const Color4 pCol = lit ? Color4{ 1.00f, 0.86f, 0.34f, 1.0f } : Color4{ 0.20f, 0.88f, 1.00f, 1.0f };
                drawVelvetBloom(sx, sy, 16.0f * pop, 40.0f * pop, pCol, (lit ? 1.05f : 0.72f) * ra);
            } else if (r.typeId == InkTid::kResonanceBell) {
                const bool lit = (r.portalCooldown > 0.0f || r.mechTimer > 0.0f);
                const float bellGlowY = (m_bellTex != 0)
                    ? (r.y1 + std::max(r.Width(), r.Height()) * 1.18f * (176.0f / 256.0f) - camY)
                    : (sy + 2.0f);
                drawVelvetBloom(sx, bellGlowY, lit ? 20.0f : 14.0f, lit ? 46.0f : 32.0f,
                                lit ? kSafeGold : Color4{ 0.34f, 0.96f, 0.92f, 1.0f }, (lit ? 1.08f : 0.66f) * ra);
                if (r.mechTimer > 0.0f && m_shockRingTex != 0) {
                    const float ringFrac = 1.0f - std::max(0.0f, std::min(1.0f, r.mechTimer / 0.65f));
                    const float bellRad = (r.param2 > 40.0f) ? r.param2 : 185.0f;
                    const float curR = 16.0f + ringFrac * bellRad;
                    const float fade = (1.0f - ringFrac) * ra;
                    const float ringSz = curR * 2.85f;
                    const float innerSz = curR * 2.15f;
                    WinPlatform::DrawTexturedQuad(m_shockRingTex, sx - ringSz * 0.5f, bellGlowY - ringSz * 0.5f, ringSz, ringSz,
                                                  0.0f, 0.0f, 1.0f, 1.0f,
                                                  { 1.00f, 0.96f, 0.78f, 0.90f * fade }, ringFrac * 42.0f);
                    WinPlatform::DrawTexturedQuad(m_shockRingTex, sx - innerSz * 0.5f, bellGlowY - innerSz * 0.5f, innerSz, innerSz,
                                                  0.0f, 0.0f, 1.0f, 1.0f,
                                                  { 0.42f, 1.00f, 0.90f, 0.56f * fade }, -ringFrac * 56.0f);
                }
            } else if (r.typeId == InkTid::kCheckpoint && r.buttonPressed) {
                const float cpGlowY = (m_checkpointTex != 0)
                    ? (r.y2 - std::max(48.0f, r.Height() * 1.24f) * (140.0f / 256.0f) - camY)
                    : (r.y1 + 10.0f - camY);
                drawVelvetBloom(sx, cpGlowY, 16.0f, 42.0f, { 1.00f, 0.86f, 0.34f, 1.0f }, 0.86f * ra);
            } else if (r.typeId == InkTid::kDashCrystal) {
                drawVelvetBloom(sx, sy, 13.0f, 32.0f, kSafeJade, 0.74f * ra);
            } else if (r.kind == RectKind::Collectible && m_pearlTex != 0) {
                const float pBob = std::sin(globalTime * 4.0f + (float)r.uid) * 2.5f;
                drawVelvetBloom(sx, sy + pBob, 10.5f, 26.0f, { 1.00f, 0.72f, 0.26f, 1.0f }, 0.58f * ra);
            } else if (r.typeId == InkTid::kYinYangStele && m_steleTex != 0) {
                const Color4 stCol = r.mechOn ? Color4{ 0.96f, 0.24f, 0.32f, 1.0f } : Color4{ 0.16f, 0.82f, 1.00f, 1.0f };
                const float medY = r.y2 - std::max(46.0f, r.Height() * 1.24f) * (132.0f / 256.0f) - camY;
                drawVelvetBloom(sx, medY, 13.0f, 32.0f, stCol, (0.68f + 0.28f * std::min(1.0f, r.mechTimer * 4.0f)) * ra);
            } else if (r.typeId == InkTid::kArmoredPogoDrone && m_droneTex != 0) {
                drawVelvetBloom(sx, r.y2 + 2.0f - camY, 10.0f, 24.0f, { 0.98f, 0.18f, 0.22f, 1.0f }, 0.56f * ra);
            }
        }
        WinPlatform::SetAdditiveBlending(false);
    }

    // 4. Organic Out-of-Focus 1.24x Foreground Parallax Framing (strictly extreme edges)
    DrawForegroundParallax(camX, camY, viewW, viewH, globalTime);
}

void InkEngineRenderer::DrawLivingEcology(float camX, float camY, float viewW, float viewH,
                                          float globalTime, bool enabled) const {
    if (!enabled) return;

    auto hashEco = [](int a, int b) -> uint32_t {
        uint32_t h = (uint32_t)(a * 374761393) ^ (uint32_t)(b * 668265263) ^ 0xA511E9B3u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    };

    auto wrapF = [](float v, float span) -> float {
        float r = std::fmod(v, span);
        return (r < 0.0f) ? (r + span) : r;
    };

    // 1. BambooMist (10) & Dawn (0): Graceful Gliding White Egrets (白鹭) + Swaying Bamboo Reed Silhouettes
    if (m_mood == 10 || m_mood == 0) {
        const bool isBamboo = (m_mood == 10);
        // 1a. Midground gentle swaying bamboo reed silhouettes along valley mist line
        const Color4 reedCol = isBamboo ? Color4{ 0.08f, 0.24f, 0.17f, 0.26f }
                                        : Color4{ 0.14f, 0.22f, 0.20f, 0.22f };
        const Color4 reedHi  = isBamboo ? Color4{ 0.24f, 0.56f, 0.40f, 0.20f }
                                        : Color4{ 0.34f, 0.48f, 0.42f, 0.16f };
        constexpr float kReedSpan = 165.0f;
        const int rStart = (int)std::floor((camX * 0.34f - 60.0f) / kReedSpan);
        const int rEnd   = (int)std::ceil((camX * 0.34f + viewW + 60.0f) / kReedSpan);
        for (int idx = rStart; idx <= rEnd; ++idx) {
            const uint32_t hv = hashEco(idx, 101 + m_mood);
            if ((hv % 3u) == 0u) continue;
            const float rx = (float)idx * kReedSpan + (float)(hv & 63u) - camX * 0.34f;
            const float baseY = viewH + 6.0f;
            const float rh = 38.0f + (float)((hv >> 6) & 31u);
            const float sway = std::sin(globalTime * 1.45f + (float)idx * 1.3f) * 5.2f
                             + std::sin(globalTime * 2.9f + (float)idx * 2.1f) * 1.8f;
            const float leanDeg = ((hv & 1u) ? 7.0f : -7.0f) + sway;
            const float rad = leanDeg * kInkDegToRad;
            const float tx = rx + std::sin(rad) * rh;
            const float ty = baseY - std::cos(rad) * rh;
            WinPlatform::DrawRotatedQuad((rx + tx) * 0.5f, (baseY + ty) * 0.5f, 2.0f, rh, leanDeg, reedCol);
            const float side = (hv & 2u) ? 1.0f : -1.0f;
            DrawBambooLeafCluster(tx, ty, side, leanDeg, 0.78f, reedCol);
            DrawBambooLeafCluster(rx + (tx - rx) * 0.65f, baseY + (ty - baseY) * 0.65f, -side, leanDeg, 0.62f, reedHi);
        }

        // 1b. 4 Graceful Gliding White Egrets (白鹭) drifting with articulated flapping wings
        const Color4 egBody  = isBamboo ? Color4{ 0.96f, 1.00f, 0.97f, 0.90f }
                                        : Color4{ 0.99f, 0.98f, 0.95f, 0.86f };
        const Color4 egWing  = isBamboo ? Color4{ 0.84f, 0.96f, 0.91f, 0.84f }
                                        : Color4{ 0.88f, 0.92f, 0.90f, 0.78f };
        const Color4 egShade = isBamboo ? Color4{ 0.07f, 0.19f, 0.15f, 0.74f }
                                        : Color4{ 0.11f, 0.18f, 0.18f, 0.68f };
        const Color4 egTip   = isBamboo ? Color4{ 0.09f, 0.22f, 0.18f, 0.78f }
                                        : Color4{ 0.13f, 0.20f, 0.20f, 0.72f };
        for (int e = 0; e < 4; ++e) {
            const float dir = (e == 2) ? -1.0f : 1.0f;
            const float depth = 0.78f + (float)(e % 3) * 0.18f;
            const float spd = (20.0f + (float)e * 4.5f) * depth;
            const float par = 0.14f + (float)(e % 3) * 0.04f;
            const float spanW = viewW + 180.0f;
            const float ex = wrapF(dir * globalTime * spd + (float)e * 195.0f - camX * par, spanW) - 90.0f;
            const float ey = viewH * (0.12f + (float)e * 0.072f)
                           + std::sin(globalTime * (0.75f + (float)e * 0.12f) + (float)e * 1.9f) * 10.0f
                           - std::fmod(camY * 0.04f, 16.0f);
            const float flapPhase = globalTime * (3.8f + (float)(e % 2) * 0.55f) + (float)e * 1.7f;
            const float flap = std::sin(flapPhase);
            const float lift = -flap * 2.2f * depth;
            const float by = ey + lift;
            const float sc = depth;

            // Crisp Song-ink underside contour + sunlit ivory egret body + arched neck/beak + trailing legs
            WinPlatform::DrawTriangle(ex - dir * 9.2f * sc, by + 1.2f * sc,
                                      ex + dir * 8.4f * sc, by - 0.6f * sc,
                                      ex - dir * 1.2f * sc, by + 3.8f * sc, egShade);
            WinPlatform::DrawTriangle(ex - dir * 8.5f * sc, by + 0.4f * sc,
                                      ex + dir * 8.2f * sc, by - 1.2f * sc,
                                      ex - dir * 1.0f * sc, by + 2.3f * sc, egBody);
            // Arched neck with dark ink shadow edge & warm-ochre slender beak
            WinPlatform::DrawRotatedQuad(ex + dir * 9.5f * sc, by - 1.5f * sc, 6.2f * sc, 2.0f * sc, dir * -16.0f, egShade);
            WinPlatform::DrawRotatedQuad(ex + dir * 9.5f * sc, by - 2.1f * sc, 6.0f * sc, 1.4f * sc, dir * -16.0f, egBody);
            WinPlatform::DrawTriangle(ex + dir * 11.8f * sc, by - 2.9f * sc,
                                      ex + dir * 11.8f * sc, by - 1.4f * sc,
                                      ex + dir * 16.4f * sc, by - 2.0f * sc, { 0.86f, 0.62f, 0.20f, 0.88f });
            // Delicate trailing legs behind tail
            WinPlatform::DrawRotatedQuad(ex - dir * 11.8f * sc, by + 1.8f * sc, 8.0f * sc, 1.0f * sc, dir * 8.0f, egShade);
            // Articulated 2-segment far wing + near wing with sumi-e underside & dark primary wingtips
            const float wMidY = by - flap * 7.8f * sc - 2.0f * sc;
            const float wTipY = by - flap * 14.0f * sc - 3.2f * sc;
            // Far wing (soft celadon-white + dark ink tip)
            WinPlatform::DrawTriangle(ex + dir * 1.0f * sc, by - 0.5f * sc,
                                      ex - dir * 3.5f * sc, wMidY - 1.5f * sc,
                                      ex + dir * 4.5f * sc, wMidY - 1.0f * sc, egWing);
            WinPlatform::DrawTriangle(ex - dir * 3.5f * sc, wMidY - 1.5f * sc,
                                      ex + dir * 4.5f * sc, wMidY - 1.0f * sc,
                                      ex - dir * 10.5f * sc, wTipY - 1.2f * sc, egTip);
            // Near wing underside shadow + bright white upper vane + ink primary tip
            WinPlatform::DrawTriangle(ex + dir * 2.0f * sc, by + 0.9f * sc,
                                      ex - dir * 5.2f * sc, wMidY + 2.0f * sc,
                                      ex + dir * 3.2f * sc, wMidY + 2.2f * sc, egShade);
            WinPlatform::DrawTriangle(ex + dir * 2.0f * sc, by + 0.1f * sc,
                                      ex - dir * 5.0f * sc, wMidY + 0.8f * sc,
                                      ex + dir * 3.0f * sc, wMidY + 1.3f * sc, egBody);
            WinPlatform::DrawTriangle(ex - dir * 5.0f * sc, wMidY + 0.8f * sc,
                                      ex + dir * 3.0f * sc, wMidY + 1.3f * sc,
                                      ex - dir * 13.8f * sc, wTipY + 1.6f * sc, egBody);
            WinPlatform::DrawTriangle(ex - dir * 8.8f * sc, (wMidY + wTipY) * 0.5f + 1.2f * sc,
                                      ex - dir * 5.8f * sc, (wMidY + wTipY) * 0.5f + 2.2f * sc,
                                      ex - dir * 14.4f * sc, wTipY + 1.7f * sc, egTip);
        }
        return;
    }

    // 2. SunkenShrine (11) & JadeGorge (6): Bioluminescent Jellyfish (荧光水母) + Curving Distant Fish Schools (鱼群)
    if (m_mood == 11 || m_mood == 6) {
        const bool isSunken = (m_mood == 11);
        // 2a. 2 Synchronized Curving Distant Fish Schools (subtle dark teal silhouettes with soft dorsal glint)
        const Color4 fishSil = isSunken ? Color4{ 0.04f, 0.24f, 0.34f, 0.44f }
                                        : Color4{ 0.05f, 0.26f, 0.24f, 0.38f };
        const Color4 fishRim = isSunken ? Color4{ 0.30f, 0.94f, 1.00f, 0.34f }
                                        : Color4{ 0.36f, 0.96f, 0.80f, 0.30f };
        for (int scIdx = 0; scIdx < 2; ++scIdx) {
            const float dir = (scIdx == 0) ? 1.0f : -1.0f;
            const float baseSpd = (scIdx == 0) ? 24.0f : 19.0f;
            const float leadX = wrapF(dir * globalTime * baseSpd + (float)scIdx * 290.0f - camX * 0.20f, viewW + 180.0f) - 90.0f;
            const float baseY = viewH * (scIdx == 0 ? 0.23f : 0.43f);
            for (int fi = 0; fi < 8; ++fi) {
                const uint32_t fh = hashEco(fi * 13 + scIdx * 71, 611);
                const float offX = -dir * ((float)fi * 10.5f + (float)(fh & 7u) * 1.4f);
                const float offY = ((float)((fh >> 4) & 15u) - 7.5f) * 2.4f;
                const float fx = leadX + offX;
                const float waveY = std::sin(globalTime * 2.2f + (fx + camX * 0.20f) * 0.018f + (float)scIdx * 2.0f) * 13.0f;
                const float fy = baseY + offY + waveY;
                const float fSc = 0.72f + (float)(fi % 3) * 0.16f;
                const float tailWag = std::sin(globalTime * 11.0f + (float)fi * 1.3f) * 1.6f * fSc;
                // Sleek tapered fish body + forked tail
                WinPlatform::DrawTriangle(fx + dir * 5.8f * fSc, fy,
                                          fx - dir * 3.8f * fSc, fy - 2.2f * fSc,
                                          fx - dir * 3.8f * fSc, fy + 2.2f * fSc, fishSil);
                WinPlatform::DrawTriangle(fx - dir * 3.2f * fSc, fy,
                                          fx - dir * 7.2f * fSc, fy - 2.6f * fSc + tailWag,
                                          fx - dir * 7.2f * fSc, fy + 2.6f * fSc + tailWag, fishSil);
                WinPlatform::DrawQuad(fx - dir * 1.0f * fSc, fy - 1.5f * fSc, 3.8f * fSc, 0.8f * fSc, fishRim);
            }
        }

        // 2b. 5 Pulsing Translucent Bioluminescent Jellyfish (荧光水母) constrained to open mid/upper water column
        WinPlatform::SetAdditiveBlending(true);
        const float minJy = viewH * 0.14f;
        const float maxJy = viewH * 0.50f;
        const float spanJy = std::max(40.0f, maxJy - minJy);
        for (int ji = 0; ji < 5; ++ji) {
            const uint32_t jh = hashEco(ji * 37, 1106 + m_mood);
            const float jPar = 0.18f + (float)(ji % 3) * 0.06f;
            const float jx = wrapF((float)(jh & 511u) / 512.0f * viewW - camX * jPar, viewW + 80.0f) - 40.0f
                           + std::sin(globalTime * 0.9f + (float)ji * 2.1f) * 14.0f;
            const float uY = wrapF((float)((jh >> 9) & 511u) / 512.0f - globalTime * (0.040f + (float)(ji % 3) * 0.013f), 1.0f);
            const float jy = minJy + uY * spanJy;
            const float bandFade = std::min(1.0f, std::sin(uY * kInkPi) * 2.4f);
            if (bandFade <= 0.02f) continue;
            const float pulsePhase = globalTime * (2.3f + (float)(ji % 3) * 0.35f) + (float)ji * 1.6f;
            const float pulse = std::sin(pulsePhase);
            const float sc = 0.86f + (float)(ji % 3) * 0.16f;
            const float bellW = (17.5f + pulse * 3.0f) * sc;
            const float bellH = (11.5f - pulse * 2.0f) * sc;
            const Color4 bellOuter = (ji & 1)
                ? (isSunken ? Color4{ 0.24f, 0.96f, 1.00f, 0.50f * bandFade } : Color4{ 0.26f, 0.98f, 0.80f, 0.44f * bandFade })
                : (isSunken ? Color4{ 0.62f, 0.56f, 1.00f, 0.48f * bandFade } : Color4{ 0.22f, 0.94f, 0.98f, 0.42f * bandFade });
            const Color4 bellCore{ 0.92f, 1.00f, 1.00f, 0.62f * bandFade };

            // Soft volumetric underwater bioluminescence halo (feeds cleanly into 3-tier HDR Bloom!)
            if (m_lightHaloTex != 0) {
                const float hSz = bellW * 3.2f;
                WinPlatform::DrawTexturedQuad(m_lightHaloTex, jx - hSz * 0.5f, jy - bellH * 0.30f - hSz * 0.5f, hSz, hSz,
                                              0.0f, 0.0f, 1.0f, 1.0f,
                                              { bellOuter.r, bellOuter.g, bellOuter.b, (0.30f + 0.08f * pulse) * bandFade });
            } else {
                DrawInkSoftHalo(jx, jy - bellH * 0.30f, bellW * 1.55f, { bellOuter.r, bellOuter.g, bellOuter.b, 0.30f * bandFade },
                                { bellOuter.r, bellOuter.g, bellOuter.b, 0.0f }, 10);
            }
            // Layered translucent dome umbrella (smooth 8-segment arch fan + luminous crown arc)
            constexpr int kDomeSegs = 8;
            for (int ds = 0; ds < kDomeSegs; ++ds) {
                const float a0 = kInkPi + ((float)ds / (float)kDomeSegs) * kInkPi;
                const float a1 = kInkPi + ((float)(ds + 1) / (float)kDomeSegs) * kInkPi;
                const float x0 = jx + std::cos(a0) * bellW * 0.5f;
                const float y0 = jy + std::sin(a0) * bellH;
                const float x1 = jx + std::cos(a1) * bellW * 0.5f;
                const float y1 = jy + std::sin(a1) * bellH;
                WinPlatform::DrawTriangle(jx, jy + 0.6f * sc, bellCore, x0, y0, bellOuter, x1, y1, bellOuter);
                const float arcL = std::hypot(x1 - x0, y1 - y0) + 0.5f;
                const float arcAng = std::atan2(y1 - y0, x1 - x0) * kInkRadToDeg;
                WinPlatform::DrawRotatedQuad((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, arcL, 1.35f * sc, arcAng,
                                             { bellCore.r, bellCore.g, bellCore.b, 0.66f * bandFade });
            }
            // Crisp scalloped luminescent bell rim margin
            WinPlatform::DrawQuad(jx - bellW * 0.49f, jy - 0.7f * sc, bellW * 0.98f, 1.7f * sc,
                                  { bellCore.r, bellCore.g, bellCore.b, 0.72f * bandFade });
            // 5 undulating sinusoidal trailing ribbon tentacles
            for (int ti = 0; ti < 5; ++ti) {
                const float frac = ((float)ti - 2.0f) / 2.0f;
                const float rootX = jx + frac * bellW * 0.36f;
                const float tLen = (20.0f + ((ti == 1 || ti == 2 || ti == 3) ? 10.0f : 3.0f)) * sc;
                float px0 = rootX, py0 = jy + 0.8f * sc;
                for (int seg = 1; seg <= 4; ++seg) {
                    const float u = (float)seg / 4.0f;
                    const float px1 = rootX + std::sin(globalTime * 4.2f - u * 4.2f + (float)ji + (float)ti * 1.15f) * (3.6f * u * sc);
                    const float py1 = jy + 0.8f * sc + u * tLen;
                    const float segA = (1.0f - u * 0.76f) * 0.56f * bandFade;
                    const float segL = std::hypot(px1 - px0, py1 - py0);
                    const float segAng = std::atan2(py1 - py0, px1 - px0) * kInkRadToDeg;
                    WinPlatform::DrawRotatedQuad((px0 + px1) * 0.5f, (py0 + py1) * 0.5f, segL + 0.8f, 1.35f * sc,
                                                 segAng, { bellOuter.r, bellOuter.g, bellOuter.b, segA });
                    px0 = px1; py0 = py1;
                }
            }
        }
        WinPlatform::SetAdditiveBlending(false);
        return;
    }

    // 3. VolcanicForge (12) & BloodMoon (3): Upward Thermal Smoke Wisps + Glowing Forge Cinders + Molten Sparks
    if (m_mood == 12 || m_mood == 3) {
        const bool isForge = (m_mood == 12);
        // 3a. Soft billowing thermal smoke plumes rising slowly from cavern floor
        const Color4 smokeC = isForge ? Color4{ 0.14f, 0.06f, 0.05f, 0.22f }
                                      : Color4{ 0.14f, 0.05f, 0.08f, 0.20f };
        for (int si = 0; si < 7; ++si) {
            const uint32_t sh = hashEco(si * 43, 1203 + m_mood);
            const float rise = std::fmod(globalTime * (0.08f + (float)(si % 3) * 0.025f) + (float)(sh & 255u) / 256.0f, 1.0f);
            const float sx = wrapF((float)((sh >> 8) & 511u) / 512.0f * viewW - camX * 0.22f, viewW + 100.0f) - 50.0f
                           + std::sin(globalTime * 0.8f + (float)si * 2.0f + rise * 4.0f) * 18.0f;
            const float sy = viewH + 24.0f - rise * (viewH * 0.78f);
            const float rad = (24.0f + rise * 30.0f);
            const float fade = std::sin(rise * kInkPi);
            DrawInkSoftHalo(sx, sy, rad, { smokeC.r, smokeC.g, smokeC.b, smokeC.a * fade },
                            { smokeC.r, smokeC.g, smokeC.b, 0.0f }, 10);
        }

        // 3b. Rising glowing forge cinders & crisp drifting molten sparks (additive HDR bloom)
        WinPlatform::SetAdditiveBlending(true);
        for (int ci = 0; ci < 16; ++ci) {
            const uint32_t ch = hashEco(ci * 29, 1212 + m_mood);
            const float spdY = 20.0f + (float)((ch >> 16) & 7u) * 5.2f;
            const float driftX = 8.0f + (float)((ch >> 12) & 7u) * 2.2f;
            const float cx = wrapF((float)(ch & 511u) / 512.0f * viewW + globalTime * driftX - camX * 0.28f, viewW + 60.0f) - 30.0f
                           + std::sin(globalTime * (1.8f + (float)(ci % 4) * 0.4f) + (float)ci * 1.7f) * 14.0f;
            const float cy = wrapF((float)((ch >> 6) & 511u) / 512.0f * viewH - globalTime * spdY - camY * 0.16f, viewH + 50.0f) - 25.0f;
            const float flick = 0.58f + 0.42f * std::sin(globalTime * 9.0f + (float)ci * 2.4f);
            const bool hotGold = ((ci % 3) == 0);
            const Color4 cCol = hotGold ? Color4{ 1.00f, 0.82f, 0.28f, 0.62f * flick }
                              : (isForge ? Color4{ 1.00f, 0.36f, 0.10f, 0.66f * flick }
                                         : Color4{ 1.00f, 0.18f, 0.30f, 0.60f * flick });
            if (m_lightHaloTex != 0 && (ci & 1) == 0) {
                const float hSz = 14.0f + (float)(ci % 3) * 4.5f;
                WinPlatform::DrawTexturedQuad(m_lightHaloTex, cx - hSz * 0.5f, cy - hSz * 0.5f, hSz, hSz,
                                              0.0f, 0.0f, 1.0f, 1.0f, { cCol.r, cCol.g, cCol.b, 0.34f * flick });
            } else {
                DrawInkSoftHalo(cx, cy, 5.5f, { cCol.r, cCol.g, cCol.b, 0.42f * flick }, { cCol.r, cCol.g, cCol.b, 0.0f }, 6);
            }
            // Elongated thermal streak tail + bright molten cinder core
            WinPlatform::DrawRotatedQuad(cx - 1.2f, cy + 3.0f, 7.5f, 1.2f, -72.0f, { cCol.r, cCol.g, cCol.b, 0.44f * flick });
            WinPlatform::DrawQuad(cx - 1.0f, cy - 1.0f, 2.0f, 2.0f, { 1.00f, 0.96f, 0.78f, 0.82f * flick });
        }
        WinPlatform::SetAdditiveBlending(false);
        return;
    }

    // 4. AstralObservatory (13) & SkyPalace (4): Grand Counter-Rotating Gilded Astrolabe Halos + Zodiac Motes + Shooting Stars
    if (m_mood == 13 || m_mood == 4) {
        const bool isAstral = (m_mood == 13);
        const Color4 goldRing = isAstral ? Color4{ 0.98f, 0.84f, 0.42f, 0.30f }
                                         : Color4{ 0.96f, 0.82f, 0.44f, 0.22f };
        const Color4 silvRing = isAstral ? Color4{ 0.68f, 0.78f, 1.00f, 0.26f }
                                         : Color4{ 0.88f, 0.94f, 1.00f, 0.20f };
        WinPlatform::SetAdditiveBlending(true);

        // 4a. Smooth counter-rotating translucent gilded astrolabe rings framed cleanly in upper open sky
        //     (exact ellipse chord-to-chord angles eliminate sawtooth; compact radius + soft lower fade avoids solid masonry!)
        const float astroX = viewW * 0.54f - std::fmod(camX * 0.035f, viewW * 0.16f);
        const float astroY = viewH * 0.22f - std::fmod(camY * 0.015f, 10.0f);
        const float outerRx = std::min(viewW, viewH) * 0.21f;
        const float outerRy = outerRx * 0.84f;
        const float innerRx = outerRx * 0.68f;
        const float innerRy = innerRx * 0.90f;
        const float rotOut = globalTime * 3.8f;
        const float rotIn  = -globalTime * 5.6f;

        auto skyFade = [&](float yPos) -> float {
            const float t = (viewH * 0.47f - yPos) / std::max(1.0f, viewH * 0.14f);
            return std::max(0.0f, std::min(1.0f, t));
        };

        constexpr int kRingSegs = 40;
        for (int s = 0; s < kRingSegs; ++s) {
            const float a0 = (rotOut + ((float)s / (float)kRingSegs) * 360.0f) * kInkDegToRad;
            const float a1 = (rotOut + ((float)(s + 1) / (float)kRingSegs) * 360.0f) * kInkDegToRad;
            const float x0 = astroX + std::cos(a0) * outerRx;
            const float y0 = astroY + std::sin(a0) * outerRy;
            const float x1 = astroX + std::cos(a1) * outerRx;
            const float y1 = astroY + std::sin(a1) * outerRy;
            const float mx = (x0 + x1) * 0.5f;
            const float my = (y0 + y1) * 0.5f;
            const float sf = skyFade(my);
            if (sf <= 0.02f) continue;
            const float chordLen = std::hypot(x1 - x0, y1 - y0) + 0.6f;
            const float chordAng = std::atan2(y1 - y0, x1 - x0) * kInkRadToDeg;
            WinPlatform::DrawRotatedQuad(mx, my, chordLen, 1.35f, chordAng,
                                         { goldRing.r, goldRing.g, goldRing.b, goldRing.a * sf });
            if ((s % 10) == 0) {
                WinPlatform::DrawRotatedQuad(x0, y0, 5.4f, 5.4f, 45.0f + chordAng,
                                             { goldRing.r, goldRing.g, goldRing.b, goldRing.a * 1.65f * sf });
                if (m_lightHaloTex != 0) {
                    WinPlatform::DrawTexturedQuad(m_lightHaloTex, x0 - 10.0f, y0 - 10.0f, 20.0f, 20.0f,
                                                  0.0f, 0.0f, 1.0f, 1.0f, { goldRing.r, goldRing.g, goldRing.b, 0.24f * sf });
                }
            } else if ((s % 2) == 0) {
                const float normAng = std::atan2((y0 - astroY) / (outerRy * outerRy),
                                                 (x0 - astroX) / (outerRx * outerRx)) * kInkRadToDeg;
                WinPlatform::DrawRotatedQuad(x0, y0, 4.4f, 0.85f, normAng,
                                             { goldRing.r, goldRing.g, goldRing.b, goldRing.a * 0.88f * sf });
            }
        }
        constexpr int kInSegs = 32;
        for (int s = 0; s < kInSegs; ++s) {
            const float a0 = (rotIn + ((float)s / (float)kInSegs) * 360.0f) * kInkDegToRad;
            const float a1 = (rotIn + ((float)(s + 1) / (float)kInSegs) * 360.0f) * kInkDegToRad;
            const float x0 = astroX + std::cos(a0) * innerRx;
            const float y0 = astroY + std::sin(a0) * innerRy;
            const float x1 = astroX + std::cos(a1) * innerRx;
            const float y1 = astroY + std::sin(a1) * innerRy;
            const float mx = (x0 + x1) * 0.5f;
            const float my = (y0 + y1) * 0.5f;
            const float sf = skyFade(my);
            if (sf <= 0.02f) continue;
            const float chordLen = std::hypot(x1 - x0, y1 - y0) + 0.6f;
            const float chordAng = std::atan2(y1 - y0, x1 - x0) * kInkRadToDeg;
            WinPlatform::DrawRotatedQuad(mx, my, chordLen, 1.1f, chordAng,
                                         { silvRing.r, silvRing.g, silvRing.b, silvRing.a * sf });
            if (s == 0 || s == 16) {
                DrawInkCircleApprox(x0, y0, 4.4f, { 0.98f, 0.96f, 0.88f, silvRing.a * 1.85f * sf });
            }
        }

        // 4b. Drifting zodiac star-motes across upper celestial vault
        for (int zi = 0; zi < 14; ++zi) {
            const uint32_t zh = hashEco(zi * 53, 1304 + m_mood);
            const float zx = wrapF((float)(zh & 511u) / 512.0f * viewW + globalTime * 3.5f - camX * 0.09f, viewW + 40.0f) - 20.0f;
            const float zy = viewH * (0.08f + (float)((zh >> 9) & 255u) / 256.0f * 0.52f)
                           + std::sin(globalTime * 1.1f + (float)zi * 1.8f) * 5.0f;
            const float twk = 0.35f + 0.65f * std::pow(0.5f + 0.5f * std::sin(globalTime * (1.8f + (float)(zi % 4) * 0.5f) + (float)zi), 2.0f);
            const Color4 zc = (zi & 1) ? Color4{ 1.00f, 0.88f, 0.50f, (isAstral ? 0.56f : 0.40f) * twk }
                                       : Color4{ 0.74f, 0.84f, 1.00f, (isAstral ? 0.52f : 0.36f) * twk };
            const float arm = 2.6f + twk * 2.8f;
            WinPlatform::DrawQuad(zx - arm, zy - 0.45f, arm * 2.0f, 0.9f, zc);
            WinPlatform::DrawQuad(zx - 0.45f, zy - arm, 0.9f, arm * 2.0f, zc);
            WinPlatform::DrawQuad(zx - 0.9f, zy - 0.9f, 1.8f, 1.8f, { 1.0f, 0.99f, 0.94f, zc.a * 1.25f });
        }

        // 4c. Occasional soft shooting stars streaking across upper heavens
        for (int ms = 0; ms < 2; ++ms) {
            const float period = (ms == 0) ? 5.6f : 7.8f;
            const float phase = std::fmod(globalTime + (float)ms * 3.1f, period);
            if (phase > 0.72f) continue;
            const float u = phase / 0.72f;
            const float fade = std::sin(u * kInkPi);
            const float startX = viewW * (ms == 0 ? 0.78f : 0.42f);
            const float startY = viewH * (ms == 0 ? 0.09f : 0.14f);
            const float mx = startX - u * 165.0f;
            const float my = startY + u * 64.0f;
            const float tailLen = 36.0f * (0.4f + 0.6f * fade);
            const Color4 mCol = (ms == 0) ? Color4{ 1.00f, 0.92f, 0.62f, (isAstral ? 0.78f : 0.52f) * fade }
                                          : Color4{ 0.72f, 0.92f, 1.00f, (isAstral ? 0.72f : 0.48f) * fade };
            WinPlatform::DrawRotatedQuad(mx + tailLen * 0.46f, my - tailLen * 0.18f, tailLen, 1.4f, -21.2f, mCol);
            if (m_lightHaloTex != 0) {
                WinPlatform::DrawTexturedQuad(m_lightHaloTex, mx - 8.0f, my - 8.0f, 16.0f, 16.0f,
                                              0.0f, 0.0f, 1.0f, 1.0f, { 1.0f, 0.98f, 0.92f, 0.62f * fade });
            } else {
                DrawInkCircleApprox(mx, my, 3.0f, { 1.0f, 0.99f, 0.94f, 0.82f * fade });
            }
        }
        WinPlatform::SetAdditiveBlending(false);
        return;
    }

    // 5. Tasteful Lightweight Ambient Touches for Remaining Moods (1, 2, 5, 7, 8, 9)
    WinPlatform::SetAdditiveBlending(true);
    const Color4 mCol = (m_mood == 1) ? Color4{ 1.00f, 0.74f, 0.38f, 0.34f }
                      : (m_mood == 2) ? Color4{ 0.30f, 0.96f, 0.88f, 0.36f }
                      : (m_mood == 5) ? Color4{ 1.00f, 0.76f, 0.86f, 0.38f }
                      : (m_mood == 7) ? Color4{ 0.56f, 0.98f, 1.00f, 0.36f }
                      : (m_mood == 8) ? Color4{ 1.00f, 0.88f, 0.46f, 0.34f }
                                      : Color4{ 0.82f, 0.52f, 1.00f, 0.38f };
    for (int i = 0; i < 10; ++i) {
        const uint32_t hv = hashEco(i * 41, 500 + m_mood);
        const float px = wrapF((float)(hv & 511u) / 512.0f * viewW + globalTime * 9.0f - camX * 0.22f, viewW + 40.0f) - 20.0f
                       + std::sin(globalTime * 1.4f + (float)i * 1.7f) * 10.0f;
        const float py = wrapF((float)((hv >> 9) & 511u) / 512.0f * viewH + globalTime * ((m_mood == 9) ? -7.0f : 5.0f) - camY * 0.14f, viewH + 40.0f) - 20.0f;
        const float twk = 0.45f + 0.55f * std::sin(globalTime * 2.8f + (float)i * 2.1f);
        DrawInkSoftHalo(px, py, 4.8f, { mCol.r, mCol.g, mCol.b, mCol.a * twk }, { mCol.r, mCol.g, mCol.b, 0.0f }, 6);
        WinPlatform::DrawQuad(px - 0.8f, py - 0.8f, 1.6f, 1.6f, { 1.0f, 0.98f, 0.94f, mCol.a * 1.3f * twk });
    }
    WinPlatform::SetAdditiveBlending(false);
}

void InkEngineRenderer::DrawUnifiedPaperFinish(float viewW, float viewH, float globalTime) const {
    // 1. Lazy-build seamless 256x256 tileable Xuan-paper cotton fiber + subtle film micro-grain texture
    if (m_grainTex == 0) {
        constexpr int kSz = 256;
        std::vector<uint8_t> rgba((size_t)kSz * (size_t)kSz * 4u, 0u);
        for (int y = 0; y < kSz; ++y) {
            const float fy = (float)y * (6.2831853f / (float)kSz);
            const float hFiber = 0.5f + 0.5f * std::sin(fy * 19.0f + std::sin(fy * 5.0f) * 1.4f);
            for (int x = 0; x < kSz; ++x) {
                const float fx = (float)x * (6.2831853f / (float)kSz);
                const float vFiber = 0.5f + 0.5f * std::cos(fx * 13.0f + std::cos(fy * 7.0f) * 1.2f);
                uint32_t h = (uint32_t)(x * 374761393) ^ (uint32_t)(y * 668265263) ^ 0x9E3779B9u;
                h = (h ^ (h >> 13)) * 1274126177u;
                const float micro = (float)((h >> 16) & 255u) / 255.0f;
                const float weave = micro * 0.58f + hFiber * 0.24f + vFiber * 0.18f;
                // Balanced bright warm-ivory paper fiber peaks + subtle dark cotton flecks
                const uint8_t lum = (weave > 0.5f) ? 248u : 18u;
                const float dev = std::fabs(weave - 0.5f) * 2.0f;
                const uint8_t alpha = (uint8_t)std::min(255.0f, dev * 255.0f);
                const size_t idx = ((size_t)y * (size_t)kSz + (size_t)x) * 4u;
                rgba[idx + 0] = lum;
                rgba[idx + 1] = (uint8_t)(lum > 128u ? 244u : 20u);
                rgba[idx + 2] = (uint8_t)(lum > 128u ? 232u : 24u);
                rgba[idx + 3] = alpha;
            }
        }
        Texture tex = WinPlatform::CreateTextureFromRGBA(rgba.data(), kSz, kSz, false);
        m_grainTex = tex.id;
    }

    // Ultra-restrained 3.4% full-frame Xuan-paper fiber & film micro-grain overlay unifying bg + stone + sprites
    if (m_grainTex != 0) {
        const float grainA = (m_mood == 4 || m_mood == 7 || m_mood == 8) ? 0.030f
                           : (m_mood == 10)                              ? 0.034f : 0.038f;
        const Color4 gCol{ 1.0f, 1.0f, 1.0f, grainA };
        for (float gy = 0.0f; gy < viewH; gy += 256.0f) {
            for (float gx = 0.0f; gx < viewW; gx += 256.0f) {
                WinPlatform::DrawTexturedQuad(m_grainTex, gx, gy, 256.0f, 256.0f, 0.0f, 0.0f, 1.0f, 1.0f, gCol);
            }
        }
    }

    // 2. Soft restrained cinematic lens corner vignette (never darkens playable center or HUD legibility)
    const bool brightMood = (m_mood == 0 || m_mood == 4 || m_mood == 5 || m_mood == 7 || m_mood == 8 || m_mood == 10);
    const Color4 vDark = (m_mood == 10) ? Color4{ 0.08f, 0.16f, 0.13f, 0.14f }
                       : (m_mood == 11) ? Color4{ 0.01f, 0.04f, 0.07f, 0.22f }
                       : (m_mood == 12) ? Color4{ 0.05f, 0.012f, 0.01f, 0.24f }
                       : (m_mood == 13) ? Color4{ 0.02f, 0.015f, 0.055f, 0.22f }
                       : (brightMood    ? Color4{ 0.14f, 0.15f, 0.18f, 0.13f }
                                        : Color4{ 0.01f, 0.015f, 0.03f, 0.22f });
    const Color4 vZero{ vDark.r, vDark.g, vDark.b, 0.0f };
    const float edgeW = viewW * 0.11f;
    const float edgeH = viewH * 0.11f;
    WinPlatform::DrawGradientQuadH(0.0f, 0.0f, edgeW, viewH, vDark, vZero);
    WinPlatform::DrawGradientQuadH(viewW - edgeW, 0.0f, edgeW, viewH, vZero, vDark);
    WinPlatform::DrawGradientQuad(0.0f, 0.0f, viewW, edgeH * 0.85f, { vDark.r, vDark.g, vDark.b, vDark.a * 0.72f }, vZero);
    WinPlatform::DrawGradientQuad(0.0f, viewH - edgeH, viewW, edgeH, vZero, { vDark.r, vDark.g, vDark.b, vDark.a * 0.88f });
    (void)globalTime;
}

void InkEngineRenderer::DrawForegroundParallax(float camX, float camY, float viewW, float viewH,
                                               float globalTime) const {
    const Color4 fgInk = (m_mood == 13) ? Color4{ 0.06f, 0.06f, 0.16f, 0.76f }
                       : (m_mood == 12) ? Color4{ 0.05f, 0.025f, 0.025f, 0.86f }
                       : (m_mood == 11) ? Color4{ 0.03f, 0.14f, 0.20f, 0.72f }
                       : (m_mood == 10) ? Color4{ 0.055f, 0.14f, 0.10f, 0.74f }
                       : (m_mood == 9)  ? Color4{ 0.10f, 0.06f, 0.20f, 0.72f }
                       : (m_mood == 8)  ? Color4{ 0.94f, 0.84f, 0.62f, 0.34f }
                       : (m_mood == 7)  ? Color4{ 0.22f, 0.38f, 0.52f, 0.52f }
                       : (m_mood == 4)  ? Color4{ 0.96f, 0.94f, 0.88f, 0.38f }
                       : (m_mood == 5)  ? Color4{ 0.24f, 0.14f, 0.18f, 0.62f }
                       : (m_mood == 6)  ? Color4{ 0.05f, 0.20f, 0.20f, 0.68f }
                       : (m_mood == 3)  ? Color4{ 0.045f, 0.018f, 0.026f, 0.86f }
                       : (m_mood == 2)  ? Color4{ 0.022f, 0.032f, 0.052f, 0.86f }
                       : (m_mood == 1)  ? Color4{ 0.08f, 0.045f, 0.055f, 0.80f }
                                        : Color4{ 0.065f, 0.085f, 0.080f, 0.76f };
    const Color4 fgBlur{ fgInk.r, fgInk.g, fgInk.b, fgInk.a * 0.26f };
    const Color4 fgMid{ fgInk.r, fgInk.g, fgInk.b, fgInk.a * 0.62f };

    constexpr float kPeriod = 420.0f;
    const float sx = camX * 1.24f;
    const float sy = std::max(-6.0f, std::min(6.0f, (camY - 4900.0f) * 0.05f));
    const int firstIdx = (int)std::floor((sx - 220.0f) / kPeriod);
    const int lastIdx = (int)std::ceil((sx + viewW + 220.0f) / kPeriod);

    // Helper: draw soft out-of-focus blurred blade/branch (outer translucent halo + inner core)
    auto drawSoftLeaf = [&](float bx, float by, float angDeg, float len, float hw, const Color4& cCore, const Color4& cHalo) {
        DrawPointedLeaf(bx, by, angDeg, len * 1.12f, hw * 1.95f, cHalo, { cHalo.r, cHalo.g, cHalo.b, 0.0f });
        DrawPointedLeaf(bx, by, angDeg, len, hw, cCore, { cCore.r, cCore.g, cCore.b, cCore.a * 0.45f });
    };

    for (int idx = firstIdx; idx <= lastIdx; ++idx) {
        int h = (idx * 19349663) ^ 0x3C71;
        if (h < 0) h = -h;
        const float px = (float)idx * kPeriod - sx + 70.0f + (float)(h % 110);
        const float sway = std::sin(globalTime * 1.55f + (float)idx * 1.35f) * 5.2f;

        if (m_mood == 11) {
            // SunkenShrine: swaying underwater kelp fronds & glowing bioluminescent aqua coral buds along extreme edges
            const Color4 aquaBokeh{ 0.18f, 0.96f, 1.00f, 0.24f };
            for (int b = -2; b <= 2; ++b) {
                const float kx = px + (float)b * 15.0f;
                const float kLen = 24.0f + (float)((h >> (b + 2)) % 16);
                drawSoftLeaf(kx, viewH + 8.0f, (float)b * 14.0f + sway * 1.4f, kLen, 3.4f, fgMid, fgBlur);
            }
            DrawInkSoftHalo(px + sway * 0.8f, viewH - 12.0f, 16.0f, aquaBokeh, { aquaBokeh.r, aquaBokeh.g, aquaBokeh.b, 0.0f }, 10);
            if ((h & 1) == 0) {
                const float tx = px + 160.0f;
                drawSoftLeaf(tx, -2.0f, 172.0f + sway * 1.3f, 24.0f, 3.0f, fgMid, fgBlur);
                drawSoftLeaf(tx + 14.0f, -2.0f, 192.0f + sway * 1.1f, 20.0f, 2.6f, fgMid, fgBlur);
            }
            continue;
        }

        if (m_mood == 12) {
            // VolcanicForge: jagged charred obsidian shards at extreme bottom + hanging iron chains & molten bokeh
            const Color4 lavaBokeh{ 1.00f, 0.36f, 0.10f, 0.26f };
            for (int b = -1; b <= 1; ++b) {
                const float sxF = px + (float)b * 20.0f;
                const float shF = 20.0f + (float)((h >> (b + 2)) % 18);
                const float tipY = std::max(viewH * 0.88f, viewH + 6.0f - shF - sy);
                WinPlatform::DrawTriangle(sxF - 11.0f, viewH + 10.0f, fgBlur, sxF + 11.0f, viewH + 10.0f, fgBlur, sxF + (float)b * 6.0f, tipY - 2.0f, fgBlur);
                WinPlatform::DrawTriangle(sxF - 7.5f, viewH + 10.0f, fgInk, sxF + 7.5f, viewH + 10.0f, fgInk, sxF + (float)b * 6.0f, tipY, { 0.88f, 0.30f, 0.10f, 0.45f });
            }
            DrawInkSoftHalo(px + 22.0f, viewH - 8.0f, 20.0f, lavaBokeh, { lavaBokeh.r, lavaBokeh.g, lavaBokeh.b, 0.0f }, 10);
            if ((h % 3) == 0) {
                const float cxF = px + 175.0f;
                const float cLen = 24.0f + (float)(h % 14);
                const float endX = cxF + sway * 0.75f;
                WinPlatform::DrawPolyQuad(cxF - 2.6f, -4.0f, fgBlur, cxF + 2.6f, -4.0f, fgBlur, endX + 2.2f, cLen, fgBlur, endX - 2.2f, cLen, fgBlur);
                WinPlatform::DrawPolyQuad(cxF - 1.1f, -4.0f, fgInk, cxF + 1.1f, -4.0f, fgInk, endX + 0.9f, cLen, fgMid, endX - 0.9f, cLen, fgMid);
                DrawInkSoftHalo(endX, cLen + 2.0f, 9.0f, lavaBokeh, { lavaBokeh.r, lavaBokeh.g, lavaBokeh.b, 0.0f }, 8);
            }
            continue;
        }

        if (m_mood == 13) {
            // AstralObservatory: dark-indigo celestial astrolabe arc corner flourishes & star-gold bokeh glints
            const Color4 starBokeh{ 0.98f, 0.84f, 0.40f, 0.24f };
            const float cy = viewH - 6.0f - sy * 0.4f;
            WinPlatform::DrawRotatedQuad(px, cy, 52.0f, 2.2f, -24.0f + sway * 0.35f, { 0.96f, 0.84f, 0.44f, 0.22f });
            WinPlatform::DrawRotatedQuad(px + 18.0f, cy - 6.0f, 12.0f, 12.0f, 45.0f + globalTime * 18.0f, fgMid);
            DrawInkSoftHalo(px + 18.0f, cy - 6.0f, 18.0f, starBokeh, { starBokeh.r, starBokeh.g, starBokeh.b, 0.0f }, 10);
            if ((h & 1) == 0) {
                const float tx = px + 180.0f;
                WinPlatform::DrawRotatedQuad(tx, 6.0f, 44.0f, 1.8f, 18.0f - sway * 0.25f, { 0.86f, 0.82f, 1.00f, 0.20f });
                DrawInkSoftHalo(tx + 16.0f, 8.0f, 14.0f, starBokeh, { starBokeh.r, starBokeh.g, starBokeh.b, 0.0f }, 8);
            }
            continue;
        }

        if (m_mood == 4 || m_mood == 8) {
            // Sky Palace & Golden Citadel: billowing translucent golden-ivory foreground cloud puffs & drifting incense ribbons
            const Color4 cCloud = (m_mood == 8) ? Color4{ 1.00f, 0.88f, 0.56f, 0.22f } : Color4{ 0.98f, 0.96f, 0.90f, 0.26f };
            const Color4 cZero{ cCloud.r, cCloud.g, cCloud.b, 0.0f };
            const float cy = viewH - 6.0f - sy * 0.5f;
            DrawInkSoftHalo(px + sway * 1.6f, cy, 56.0f, cCloud, cZero, 14);
            DrawInkSoftHalo(px + 42.0f + sway * 1.2f, cy + 8.0f, 44.0f, cCloud, cZero, 12);
            DrawInkSoftHalo(px - 38.0f + sway * 1.4f, cy + 10.0f, 40.0f, cCloud, cZero, 12);
            if ((h % 3) == 0) {
                DrawInkSoftHalo(px + 170.0f - sway, 4.0f, 48.0f, { cCloud.r, cCloud.g, cCloud.b, cCloud.a * 0.65f }, cZero, 12);
            }
            continue;
        }

        if (m_mood == 6 || m_mood == 9) {
            // Jade Gorge & Crystal Cavern: faceted translucent glowing crystal clusters + drooping cave fern fronds
            const Color4 cRim = (m_mood == 9) ? Color4{ 0.94f, 0.44f, 1.00f, 0.42f } : Color4{ 0.22f, 0.98f, 0.78f, 0.40f };
            const Color4 cBody = (m_mood == 9) ? Color4{ 0.36f, 0.14f, 0.56f, 0.56f } : Color4{ 0.08f, 0.34f, 0.32f, 0.56f };
            for (int b = -1; b <= 1; ++b) {
                const float cxC = px + (float)b * 18.0f;
                const float ch = 22.0f + (float)((h >> (b + 2)) % 20);
                const float lean = (float)b * 9.0f;
                const float tipY = std::max(viewH * 0.87f, viewH + 4.0f - ch - sy);
                DrawInkSoftHalo(cxC + lean * 0.6f, tipY + 6.0f, 18.0f, { cRim.r, cRim.g, cRim.b, 0.16f }, { cRim.r, cRim.g, cRim.b, 0.0f }, 8);
                WinPlatform::DrawTriangle(cxC - 11.0f, viewH + 10.0f, fgBlur, cxC + 11.0f, viewH + 10.0f, fgBlur, cxC + lean, tipY - 3.0f, { cRim.r, cRim.g, cRim.b, 0.18f });
                WinPlatform::DrawTriangle(cxC - 7.5f, viewH + 10.0f, cBody, cxC + 7.5f, viewH + 10.0f, fgInk, cxC + lean, tipY, cRim);
            }
            // Out-of-focus drooping fern fronds on top border
            if ((h & 1) == 0) {
                const float tx = px + 145.0f;
                for (int f = -1; f <= 1; ++f) {
                    drawSoftLeaf(tx + (float)f * 14.0f, -2.0f, 180.0f + (float)f * 26.0f + sway * 1.4f, 26.0f, 3.2f, fgMid, fgBlur);
                }
            }
            continue;
        }

        if (m_mood == 5) {
            // Sakura Day: sweeping out-of-focus dark cherry boughs with soft pastel blossom clouds along bottom/top edges
            const Color4 petalSoft{ 1.00f, 0.64f, 0.74f, 0.34f };
            const Color4 petalCore{ 1.00f, 0.82f, 0.88f, 0.44f };
            const float bx = px;
            const float by = viewH + 6.0f;
            const float ex = bx + 54.0f + sway * 0.7f;
            const float ey = viewH - 22.0f - sy * 0.5f;
            WinPlatform::DrawPolyQuad(bx - 10.0f, by, fgBlur, bx + 12.0f, by, fgBlur, ex + 4.0f, ey, fgBlur, ex - 4.0f, ey, fgBlur);
            WinPlatform::DrawPolyQuad(bx - 4.0f, by, fgInk, bx + 5.0f, by, fgInk, ex + 1.5f, ey, fgMid, ex - 1.5f, ey, fgMid);
            DrawInkSoftHalo(ex, ey, 22.0f, petalSoft, { petalSoft.r, petalSoft.g, petalSoft.b, 0.0f }, 10);
            DrawInkSoftHalo(ex - 16.0f, ey + 6.0f, 16.0f, petalCore, { petalCore.r, petalCore.g, petalCore.b, 0.0f }, 10);
            DrawInkSoftHalo(ex + 14.0f, ey + 8.0f, 15.0f, petalSoft, { petalSoft.r, petalSoft.g, petalSoft.b, 0.0f }, 10);
            if ((h & 1) == 0) {
                const float tx = px + 185.0f;
                DrawInkSoftHalo(tx + sway, 6.0f, 24.0f, petalSoft, { petalSoft.r, petalSoft.g, petalSoft.b, 0.0f }, 10);
                DrawInkSoftHalo(tx + 18.0f + sway, 10.0f, 16.0f, petalCore, { petalCore.r, petalCore.g, petalCore.b, 0.0f }, 10);
            }
            continue;
        }

        if (m_mood == 7) {
            // Aurora Peak: frosted pine boughs & translucent glacial ice shards at extreme edges
            const Color4 frostRim{ 0.78f, 0.96f, 1.00f, 0.48f };
            for (int b = -2; b <= 2; ++b) {
                const float bx = px + (float)b * 16.0f;
                drawSoftLeaf(bx, viewH + 6.0f, (float)b * 18.0f + sway * 0.8f, 24.0f + (float)((h >> (b + 2)) % 12), 4.0f, fgMid, fgBlur);
                drawSoftLeaf(bx + 2.0f, viewH + 6.0f, (float)b * 18.0f + sway * 0.8f, 18.0f, 1.8f, frostRim, { frostRim.r, frostRim.g, frostRim.b, 0.0f });
            }
            continue;
        }

        if (m_mood == 2 || m_mood == 3) {
            // Storm Night & Blood Moon: curved dark temple roof eaves + swaying hanging iron chains & out-of-focus neon corner bokeh
            const Color4 bokehCol = (m_mood == 3) ? Color4{ 1.00f, 0.22f, 0.34f, 0.24f }
                                                  : Color4{ 0.14f, 0.94f, 1.00f, 0.22f };
            if ((h & 1) == 0) {
                // Soft blurred upturned pagoda eave silhouette along bottom margin
                const float ey = viewH + 8.0f;
                const float eTop = std::max(viewH * 0.89f, viewH - 22.0f - sy * 0.5f);
                WinPlatform::DrawPolyQuad(px - 68.0f, ey, fgBlur, px + 60.0f, ey, fgBlur, px + 44.0f, eTop, fgBlur, px - 54.0f, eTop, fgBlur);
                WinPlatform::DrawPolyQuad(px - 58.0f, ey, fgInk, px + 50.0f, ey, fgInk, px + 36.0f, eTop + 4.0f, fgMid, px - 44.0f, eTop + 4.0f, fgMid);
                WinPlatform::DrawTriangle(px - 76.0f, eTop - 5.0f, px - 36.0f, eTop + 4.0f, px - 50.0f, eTop + 10.0f, fgMid);
                WinPlatform::DrawTriangle(px + 68.0f, eTop - 5.0f, px + 28.0f, eTop + 4.0f, px + 44.0f, eTop + 10.0f, fgMid);
                // Soft out-of-focus neon lantern bokeh dangling near eave tip
                DrawInkSoftHalo(px - 64.0f + sway * 0.4f, eTop + 10.0f, 16.0f, bokehCol, { bokehCol.r, bokehCol.g, bokehCol.b, 0.0f }, 10);
            } else {
                // Swaying out-of-focus rain-slick reeds + warm amber street bokeh
                for (int b = -2; b <= 2; ++b) {
                    drawSoftLeaf(px + (float)b * 13.0f, viewH + 8.0f, (float)b * 14.0f + sway * 1.1f,
                                 24.0f + (float)((h >> (b + 2)) % 14), 3.0f, fgMid, fgBlur);
                }
                DrawInkSoftHalo(px + 28.0f, viewH - 10.0f, 18.0f, { 1.00f, 0.64f, 0.24f, 0.16f }, { 1.0f, 0.5f, 0.2f, 0.0f }, 10);
            }
            // Gently swaying iron hanging chain pinned to extreme top edge
            if ((h % 3) == 0) {
                const float cx = px + 170.0f;
                const float cLen = 24.0f + (float)(h % 14);
                const float endX = cx + sway * 0.85f;
                WinPlatform::DrawPolyQuad(cx - 2.6f, -4.0f, fgBlur, cx + 2.6f, -4.0f, fgBlur, endX + 2.2f, cLen, fgBlur, endX - 2.2f, cLen, fgBlur);
                WinPlatform::DrawPolyQuad(cx - 1.0f, -4.0f, fgInk, cx + 1.0f, -4.0f, fgInk, endX + 0.8f, cLen, fgMid, endX - 0.8f, cLen, fgMid);
                DrawInkSoftHalo(endX, cLen + 2.0f, 8.5f, bokehCol, { bokehCol.r, bokehCol.g, bokehCol.b, 0.0f }, 8);
            }
            continue;
        }

        // Mood 0 (Dawn) & Mood 1 (Dusk): graceful out-of-focus bamboo stems & cascading bamboo leaf sprays + soft top pine boughs
        const float stemBaseX = px;
        const float stemH = 34.0f + (float)(h % 16);
        const float leanDeg = ((h & 1) ? 10.0f : -10.0f) + sway * 0.55f;
        const float rad = leanDeg * kInkDegToRad;
        const float topX = stemBaseX + std::sin(rad) * stemH;
        const float topY = std::max(viewH * 0.86f, viewH + 6.0f - std::cos(rad) * stemH - sy);
        // Soft DoF bamboo culm (wide blur + narrow dark core)
        WinPlatform::DrawRotatedQuad((stemBaseX + topX) * 0.5f, (viewH + 6.0f + topY) * 0.5f, 7.2f, stemH + 8.0f, leanDeg, fgBlur);
        WinPlatform::DrawRotatedQuad((stemBaseX + topX) * 0.5f, (viewH + 6.0f + topY) * 0.5f, 2.8f, stemH + 6.0f, leanDeg, fgMid);
        // Cascading out-of-focus bamboo leaf cluster
        const float side = (h & 2) ? 1.0f : -1.0f;
        drawSoftLeaf(topX, topY, leanDeg + side * 48.0f + sway * 0.6f, 24.0f, 3.0f, fgMid, fgBlur);
        drawSoftLeaf(topX, topY, leanDeg + side * 82.0f + sway * 0.7f, 28.0f, 3.4f, fgMid, fgBlur);
        drawSoftLeaf(topX, topY, leanDeg - side * 42.0f + sway * 0.5f, 20.0f, 2.6f, fgMid, fgBlur);
        // Secondary smaller reed tuft beside bamboo
        drawSoftLeaf(stemBaseX + side * 26.0f, viewH + 8.0f, side * 18.0f + sway, 24.0f, 2.8f, fgMid, fgBlur);
        drawSoftLeaf(stemBaseX + side * 38.0f, viewH + 8.0f, side * 28.0f + sway * 1.2f, 18.0f, 2.4f, fgMid, fgBlur);

        if ((h % 3) == 0) {
            const float tx = px + 180.0f;
            drawSoftLeaf(tx, -2.0f, 148.0f + sway * 0.8f, 26.0f, 3.4f, fgMid, fgBlur);
            drawSoftLeaf(tx + 12.0f, -2.0f, 166.0f + sway * 0.9f, 30.0f, 3.6f, fgMid, fgBlur);
            drawSoftLeaf(tx + 26.0f, -2.0f, 198.0f + sway * 0.7f, 22.0f, 2.8f, fgMid, fgBlur);
        }
    }
}


void InkEngineRenderer::DrawInkHero(float hcx, float hcy, float heroW, float heroH, float sizeMul,
                                    float squashX, float squashY, bool facingRight, bool onSurface,
                                    bool onCeilVis, bool onWallVis, int lastWallNormal,
                                    float vx, float vy, float airAngleDeg, float saltoRemaining, float saltoSpinDir,
                                    float invulnTimer, bool teleporting, bool levelComplete, float completeTimer,
                                    const float scarfX[7], const float scarfY[7], bool scarfInit,
                                    float camX, float camY, float globalTime,
                                    bool dashReady, bool isDashing,
                                    bool isSlashing, float slashAngleRad) const {
    float alpha = 1.0f;
    if (invulnTimer > 0.0f) {
        alpha = (((int)(globalTime * 22.0f) & 1) == 0) ? 0.45f : 1.0f;
    } else if (teleporting) {
        alpha = 0.62f;
    }
    if (isDashing) {
        alpha *= 0.72f;
    }
    float compScale = 1.0f;
    if (levelComplete) {
        float t = std::min(1.0f, completeTimer / 0.55f);
        compScale = 1.0f - 0.82f * t;
        alpha *= (1.0f - 0.90f * t);
    }

    // 0. Dynamic Ground Contact Shadow beneath Hero (scales & softens smoothly with height above floor)
    {
        float floorY = 0.0f, edgeA = 0.0f, edgeB = 0.0f;
        const float wx = hcx + camX;
        const float footY = hcy + camY + heroH * 0.5f;
        if (FindFloorBelow(wx, footY, 118.0f, floorY, &edgeA, &edgeB)) {
            const float dist = std::max(0.0f, floorY - footY);
            const float t = std::max(0.0f, 1.0f - dist / 118.0f);
            const float sy = floorY - camY + 0.4f;
            const float outerHW = (8.5f + 6.0f * t) * sizeMul * squashX * compScale;
            const float innerHW = outerHW * 0.62f;
            const float outerH = (2.2f + 1.8f * t) * sizeMul;
            const float sx1 = std::max(edgeA + 1.5f, wx - outerHW) - camX;
            const float sx2 = std::min(edgeB - 1.5f, wx + outerHW) - camX;
            if (sx2 > sx1 + 1.0f) {
                const float cx = (sx1 + sx2) * 0.5f;
                const float wO = sx2 - sx1;
                WinPlatform::DrawQuad(cx - wO * 0.5f, sy - outerH * 0.5f, wO, outerH,
                                      { 0.02f, 0.03f, 0.05f, 0.34f * t * t * alpha });
            }
            const float ix1 = std::max(edgeA + 2.0f, wx - innerHW) - camX;
            const float ix2 = std::min(edgeB - 2.0f, wx + innerHW) - camX;
            if (ix2 > ix1 + 1.0f) {
                const float cx = (ix1 + ix2) * 0.5f;
                const float wI = ix2 - ix1;
                WinPlatform::DrawQuad(cx - wI * 0.5f, sy - outerH * 0.34f, wI, outerH * 0.68f,
                                      { 0.01f, 0.015f, 0.025f, 0.56f * t * t * alpha });
            }
        }
    }

    const bool spentAir = (!dashReady && !onSurface && !isDashing);
    // Wave 4 Acting Micro-Pose drivers (clamped 0..1 from InkFrameContext)
    const float skidT = onSurface ? std::max(0.0f, std::min(1.0f, m_ctx.heroSkidT)) : 0.0f;
    const float sheatheT = (!isSlashing) ? std::max(0.0f, std::min(1.0f, m_ctx.heroSheatheT)) : 0.0f;
    const float fastFallT = (!onSurface && !onWallVis) ? std::max(0.0f, std::min(1.0f, m_ctx.heroFastFallT)) : 0.0f;
    const float wallChargeT = onWallVis ? std::max(0.0f, std::min(1.0f, m_ctx.heroWallChargeT)) : 0.0f;
    const float fDirPre = onWallVis ? (lastWallNormal > 0 ? 1.0f : -1.0f) : (facingRight ? 1.0f : -1.0f);

    // 1. Dual-tail continuous flowing silk scarf (vermilion-gold when dash ready, muted slate-indigo when spent)
    if (scarfInit && compScale > 0.35f) {
        float px[7], py[7], nx[7], ny[7];
        float px2[7], py2[7];
        for (int i = 0; i < 7; ++i) {
            float t = (float)i / 6.0f;
            px[i] = scarfX[i] - camX + fDirPre * (t * 8.0f * skidT);
            py[i] = scarfY[i] - camY - t * (6.8f * fastFallT) + t * (1.8f * wallChargeT);
            float wave = std::sin(globalTime * 9.0f + (float)i * 1.1f) * (1.2f + t * (2.8f + 1.6f * fastFallT));
            px2[i] = px[i];
            py2[i] = py[i] + 2.4f + wave;
        }
        for (int i = 0; i < 7; ++i) {
            int i0 = (i > 0) ? (i - 1) : i;
            int i1 = (i < 6) ? (i + 1) : i;
            float dx = px[i1] - px[i0];
            float dy = py[i1] - py[i0];
            float len = std::hypot(dx, dy);
            if (len < 0.001f) { nx[i] = 0.0f; ny[i] = 1.0f; }
            else { nx[i] = -dy / len; ny[i] = dx / len; }
        }
        for (int i = 0; i < 6; ++i) {
            float t0 = (float)i / 6.0f;
            float t1 = (float)(i + 1) / 6.0f;
            // Secondary offset trailing crimson-gold ribbon (drawn behind primary)
            float hw2a = (1.15f * (1.0f - t0) + 0.25f * t0) * sizeMul;
            float hw2b = (1.15f * (1.0f - t1) + 0.25f * t1) * sizeMul;
            Color4 c2a = spentAir ? Color4{ 0.34f, 0.42f, 0.50f, (0.76f - 0.24f * t0) * alpha }
                                  : Color4{ 0.96f, 0.48f - 0.14f * t0, 0.22f, (0.84f - 0.26f * t0) * alpha };
            Color4 c2b = spentAir ? Color4{ 0.34f, 0.42f, 0.50f, (0.76f - 0.24f * t1) * alpha }
                                  : Color4{ 0.96f, 0.48f - 0.14f * t1, 0.22f, (0.84f - 0.26f * t1) * alpha };
            WinPlatform::DrawPolyQuad(
                px2[i] - nx[i] * hw2a, py2[i] - ny[i] * hw2a, c2a,
                px2[i + 1] - nx[i + 1] * hw2b, py2[i + 1] - ny[i + 1] * hw2b, c2b,
                px2[i + 1] + nx[i + 1] * hw2b, py2[i + 1] + ny[i + 1] * hw2b, c2b,
                px2[i] + nx[i] * hw2a, py2[i] + ny[i] * hw2a, c2a);
            // Primary vermilion silk ribbon
            float hw1a = (2.3f * (1.0f - t0) + 0.40f * t0) * sizeMul;
            float hw1b = (2.3f * (1.0f - t1) + 0.40f * t1) * sizeMul;
            Color4 c1a = spentAir ? Color4{ 0.24f, 0.30f, 0.38f, (0.90f - 0.16f * t0) * alpha }
                                  : Color4{ 0.96f - 0.08f * t0, 0.14f + 0.03f * t0, 0.10f, (0.98f - 0.14f * t0) * alpha };
            Color4 c1b = spentAir ? Color4{ 0.24f, 0.30f, 0.38f, (0.90f - 0.16f * t1) * alpha }
                                  : Color4{ 0.96f - 0.08f * t1, 0.14f + 0.03f * t1, 0.10f, (0.98f - 0.14f * t1) * alpha };
            WinPlatform::DrawPolyQuad(
                px[i] - nx[i] * hw1a, py[i] - ny[i] * hw1a, c1a,
                px[i + 1] - nx[i + 1] * hw1b, py[i + 1] - ny[i + 1] * hw1b, c1b,
                px[i + 1] + nx[i + 1] * hw1b, py[i + 1] + ny[i + 1] * hw1b, c1b,
                px[i] + nx[i] * hw1a, py[i] + ny[i] * hw1a, c1a);
        }
    }

    // Horizontal wind ribbons & electric-cyan phase halo during Ink Dash burst (signaling true i-frames)
    if (isDashing) {
        const float dDir = (vx >= 0.0f) ? 1.0f : -1.0f;
        DrawInkSoftHalo(hcx, hcy, 22.0f, { 0.14f, 0.96f, 1.0f, 0.42f }, { 0.14f, 0.96f, 1.0f, 0.0f }, 12);
        WinPlatform::DrawTriangle(hcx + dDir * 10.0f, hcy - 5.0f, { 0.99f, 0.96f, 0.88f, 0.0f },
                                  hcx - dDir * 28.0f, hcy - 9.0f, { 0.94f, 0.18f, 0.12f, 0.85f },
                                  hcx - dDir * 20.0f, hcy - 3.0f, { 0.99f, 0.96f, 0.88f, 0.65f });
        WinPlatform::DrawTriangle(hcx + dDir * 12.0f, hcy, { 0.14f, 0.98f, 1.0f, 0.0f },
                                  hcx - dDir * 30.0f, hcy - 2.2f, { 0.14f, 0.98f, 1.0f, 0.90f },
                                  hcx - dDir * 22.0f, hcy + 2.2f, { 0.86f, 1.0f, 1.0f, 0.78f });
        WinPlatform::DrawTriangle(hcx + dDir * 8.0f, hcy + 4.0f, { 0.99f, 0.96f, 0.88f, 0.0f },
                                  hcx - dDir * 32.0f, hcy + 7.0f, { 0.98f, 0.72f, 0.28f, 0.82f },
                                  hcx - dDir * 18.0f, hcy + 1.0f, { 0.99f, 0.96f, 0.88f, 0.58f });
    }

    // 2. Orientation & squash/stretch transform (with Wave 4 acting micro-poses)
    const float fDir = fDirPre;
    const float ySign = (onSurface && onCeilVis) ? -1.0f : 1.0f;
    const float sxMag = sizeMul * squashX * compScale * (1.0f + 0.08f * wallChargeT);
    const float syMag = sizeMul * squashY * compScale * (1.0f - 0.10f * wallChargeT);
    const float poseX = hcx - (onWallVis ? ((float)lastWallNormal * 2.2f * wallChargeT * sizeMul) : 0.0f);
    const float poseY = hcy + (1.6f * skidT + 2.4f * wallChargeT) * sizeMul * ySign;

    float bodyAngDeg = 0.0f;
    if (onWallVis) {
        bodyAngDeg = (lastWallNormal > 0) ? (-10.0f - 7.0f * wallChargeT) : (10.0f + 7.0f * wallChargeT);
    } else if (!onSurface) {
        bodyAngDeg = airAngleDeg * 0.35f - saltoSpinDir * saltoRemaining * kInkRadToDeg;
    } else {
        bodyAngDeg = std::max(-9.0f, std::min(9.0f, vx * 0.025f)) - fDir * 14.0f * skidT;
    }
    if (isSlashing) {
        bodyAngDeg += std::cos(slashAngleRad) * 11.0f;
    }

    const float rad = bodyAngDeg * kInkDegToRad;
    const float cosA = std::cos(rad);
    const float sinA = std::sin(rad);
    const Color4 inkBody{ 0.07f, 0.08f, 0.08f, 0.98f * alpha };
    const Color4 cloakHi{ 0.32f, 0.44f, 0.42f, 0.84f * alpha };
    const Color4 hatRimCol{ 0.05f, 0.06f, 0.06f, 0.98f * alpha };
    const Color4 hatApexCol{ 0.16f, 0.19f, 0.18f, 0.98f * alpha };
    const Color4 hatSlopeCol{ 0.28f, 0.34f, 0.32f, 0.72f * alpha };
    const Color4 knotRed = spentAir ? Color4{ 0.36f, 0.44f, 0.54f, 0.92f * alpha }
                                    : (isDashing ? Color4{ 1.0f, 0.84f, 0.32f, 0.99f * alpha }
                                                 : Color4{ 0.92f, 0.16f, 0.11f, 0.98f * alpha });
    const Color4 eyeCol{ 0.99f, 0.97f, 0.92f, 0.98f * alpha };

    // Select Wave 5 Hero action keyframe sprite when available (graceful fallback: pose tex -> m_heroRoninTex -> procedural)
    uint32_t activeHeroTex = m_heroRoninTex;
    int heroPoseKind = 0;
    if (isDashing && m_heroDashTex != 0) {
        activeHeroTex = m_heroDashTex;
        heroPoseKind = 1;
    } else if (onWallVis && m_heroWallTex != 0) {
        activeHeroTex = m_heroWallTex;
        heroPoseKind = 2;
    } else if (!onSurface && !onWallVis && m_heroAirTex != 0) {
        activeHeroTex = m_heroAirTex;
        heroPoseKind = 3;
    }

    // Animated ink stride legs + acting micro-poses (skid braced leg, wall-charge braced kick foot)
    // Skip procedural stick legs when a full-body Wave 5 dash/wall/air keyframe sprite is mounted in Pass 2.
    const float speedX = std::fabs(vx);
    if (heroPoseKind == 0) {
        const float stride = (onSurface && speedX > 18.0f && skidT < 0.25f) ? std::sin(globalTime * 22.0f) * 4.5f * sxMag : 0.0f;
        if (skidT > 0.15f) {
            // Braced front boot planting forward against ground + rear knee tucked low
            DrawRotPoint(0, 0, poseX, poseY, cosA, sinA, fDir * (4.2f * skidT + 1.2f) * sxMag, 8.2f * syMag * ySign,
                         3.2f * sxMag, 6.8f * syMag, -fDir * 24.0f * skidT, bodyAngDeg, inkBody);
            DrawRotPoint(0, 0, poseX, poseY, cosA, sinA, -fDir * 3.4f * sxMag, 7.2f * syMag * ySign,
                         3.0f * sxMag, 5.6f * syMag, fDir * 18.0f * skidT, bodyAngDeg, inkBody);
            // Subtle muted dry-ink heel skid puffs
            const Color4 dustC{ 0.24f, 0.28f, 0.30f, 0.44f * skidT * alpha };
            WinPlatform::DrawTriangle(poseX + fDir * 6.0f * sxMag, poseY + 11.0f * syMag * ySign,
                                      poseX + fDir * 12.5f * sxMag, poseY + 9.2f * syMag * ySign,
                                      poseX + fDir * 8.2f * sxMag, poseY + 6.4f * syMag * ySign, dustC);
        } else if (wallChargeT > 0.15f) {
            // Spring-loaded braced wall-kick feet planted firmly against wall face
            DrawRotPoint(0, 0, poseX, poseY, cosA, sinA, -fDir * 4.2f * sxMag, 6.8f * syMag * ySign,
                         3.2f * sxMag, 5.8f * syMag, fDir * 34.0f, bodyAngDeg, inkBody);
            DrawRotPoint(0, 0, poseX, poseY, cosA, sinA, fDir * 1.4f * sxMag, 8.0f * syMag * ySign,
                         3.0f * sxMag, 5.4f * syMag, -fDir * 18.0f, bodyAngDeg, inkBody);
        } else {
            DrawRotPoint(0, 0, poseX, poseY, cosA, sinA, -2.6f * sxMag - stride, 8.2f * syMag * ySign, 3.0f * sxMag, 6.4f * syMag,
                         onSurface ? (-stride * 5.0f) : 14.0f * fDir, bodyAngDeg, inkBody);
            DrawRotPoint(0, 0, poseX, poseY, cosA, sinA, 2.6f * sxMag + stride, 8.2f * syMag * ySign, 3.0f * sxMag, 6.4f * syMag,
                         onSurface ? (stride * 5.0f) : -12.0f * fDir, bodyAngDeg, inkBody);
        }
    }

    // Sheathed Cyber-Katana scabbard angled across waist when grounded & not actively slashing
    if (heroPoseKind == 0 && !isSlashing && compScale > 0.45f) {
        const float sayaRot = fDir * (-24.0f - 16.0f * sheatheT);
        const float hiltSlide = sheatheT * 4.2f;
        DrawRotPoint(0, 0, poseX, poseY, cosA, sinA, -fDir * 2.0f * sxMag, (2.2f - 0.8f * sheatheT) * syMag * ySign,
                     17.5f * sxMag, 2.2f * syMag, sayaRot, bodyAngDeg, { 0.09f, 0.11f, 0.14f, 0.96f * alpha });
        DrawRotPoint(0, 0, poseX, poseY, cosA, sinA, fDir * (4.8f + hiltSlide) * sxMag, (-0.0f - 1.2f * sheatheT) * syMag * ySign,
                     1.8f * sxMag, 4.4f * syMag, sayaRot, bodyAngDeg, { 0.98f, 0.82f, 0.30f, 0.96f * alpha });
        DrawRotPoint(0, 0, poseX, poseY, cosA, sinA, fDir * (7.8f + hiltSlide) * sxMag, (-1.2f - 1.6f * sheatheT) * syMag * ySign,
                     4.6f * sxMag, 1.8f * syMag, sayaRot, bodyAngDeg,
                     spentAir ? Color4{ 0.34f, 0.42f, 0.50f, 0.88f * alpha } : Color4{ 0.14f, 0.94f, 1.0f, 0.96f * alpha });
    }

    // Always cache hero pose so Pass 2 renders painted Ronin/Action keyframe + crisp 12px post-slash hilt-glint sparkle!
    m_lastHeroPose.valid = (compScale > 0.40f);
    m_lastHeroPose.activeTex = activeHeroTex;
    m_lastHeroPose.poseKind = heroPoseKind;
    m_lastHeroPose.hcx = poseX;
    m_lastHeroPose.hcy = poseY;
    m_lastHeroPose.sxMag = sxMag;
    m_lastHeroPose.syMag = syMag;
    m_lastHeroPose.fDir = fDir;
    m_lastHeroPose.ySign = ySign;
    m_lastHeroPose.bodyAngDeg = bodyAngDeg;
    m_lastHeroPose.alpha = alpha;
    m_lastHeroPose.vx = vx;
    m_lastHeroPose.vy = vy;
    m_lastHeroPose.spentAir = spentAir;
    m_lastHeroPose.isDashing = isDashing;
    m_lastHeroPose.isSlashing = isSlashing;
    m_lastHeroPose.skidT = skidT;
    m_lastHeroPose.sheatheT = sheatheT;
    m_lastHeroPose.fastFallT = fastFallT;
    m_lastHeroPose.wallChargeT = wallChargeT;

    // Tapered pine-soot Ronin haori cloak + head + conical hat (full procedural fallback when activeHeroTex == 0)
    if (activeHeroTex == 0) {
    const float hemSway = std::max(-5.0f, std::min(5.0f, -vx * 0.015f)) * sxMag;
    const float hemBillowW = 2.6f * fastFallT * sxMag;
    const float hemBillowY = -1.8f * fastFallT * syMag * ySign;
    float cx0, cy0, cx1, cy1, cx2, cy2, cx3, cy3;
    ToHeroPt(poseX, poseY, cosA, sinA, -5.2f * sxMag, -4.4f * syMag * ySign, cx0, cy0);
    ToHeroPt(poseX, poseY, cosA, sinA,  5.2f * sxMag, -4.4f * syMag * ySign, cx1, cy1);
    ToHeroPt(poseX, poseY, cosA, sinA,  8.4f * sxMag + hemSway + hemBillowW, 7.8f * syMag * ySign + hemBillowY, cx2, cy2);
    ToHeroPt(poseX, poseY, cosA, sinA, -8.4f * sxMag + hemSway - hemBillowW, 7.8f * syMag * ySign + hemBillowY, cx3, cy3);
    WinPlatform::DrawPolyQuad(cx0, cy0, inkBody, cx1, cy1, inkBody, cx2, cy2, inkBody, cx3, cy3, inkBody);
    // Clean vermilion/slate waist obi sash separating torso & pleated hakama hem
    DrawRotPoint(0, 0, poseX, poseY, cosA, sinA, hemSway * 0.25f, 2.2f * syMag * ySign,
                 12.4f * sxMag, 2.2f * syMag, 0.0f, bodyAngDeg, knotRed);
    // Crisp white-cyan diagonal inner collar lapel (kimono V-fold)
    DrawRotPoint(0, 0, poseX, poseY, cosA, sinA, fDir * 1.4f * sxMag, -2.0f * syMag * ySign,
                 1.6f * sxMag, 5.2f * syMag, fDir * 18.0f, bodyAngDeg, { 0.92f, 0.96f, 0.98f, 0.82f * alpha });
    const Color4 cyberTrim = spentAir ? Color4{ 0.36f, 0.46f, 0.56f, 0.65f * alpha }
                                      : Color4{ 0.10f, 0.96f, 1.0f, 0.90f * alpha };
    WinPlatform::DrawPolyQuad(cx0, cy0, cyberTrim, cx1, cy1, cyberTrim,
                              cx1 + (cx2 - cx1) * 0.12f, cy1 + (cy2 - cy1) * 0.12f, cyberTrim,
                              cx0 + (cx3 - cx0) * 0.12f, cy0 + (cy3 - cy0) * 0.12f, cyberTrim);
    WinPlatform::DrawPolyQuad(cx3 + (cx0 - cx3) * 0.10f, cy3 + (cy0 - cy3) * 0.10f, { cyberTrim.r, cyberTrim.g, cyberTrim.b, 0.72f * alpha },
                              cx2 + (cx1 - cx2) * 0.10f, cy2 + (cy1 - cy2) * 0.10f, { cyberTrim.r, cyberTrim.g, cyberTrim.b, 0.72f * alpha },
                              cx2, cy2, cyberTrim, cx3, cy3, cyberTrim);

    float sx0, sy0, sx1, sy1, sx2, sy2;
    ToHeroPt(poseX, poseY, cosA, sinA, -fDir * 4.8f * sxMag, -3.6f * syMag * ySign, sx0, sy0);
    ToHeroPt(poseX, poseY, cosA, sinA,  fDir * 1.6f * sxMag, -3.2f * syMag * ySign, sx1, sy1);
    ToHeroPt(poseX, poseY, cosA, sinA, -fDir * 6.2f * sxMag + hemSway * 0.4f, 1.8f * syMag * ySign, sx2, sy2);
    WinPlatform::DrawTriangle(sx0, sy0, cloakHi, sx1, sy1, { cloakHi.r, cloakHi.g, cloakHi.b, 0.0f }, sx2, sy2, { cloakHi.r, cloakHi.g, cloakHi.b, 0.14f * alpha });

    // Head silhouette + crisp electric-cyan cyber-visor slit under kasa hat
    DrawRotPoint(0, 0, poseX, poseY, cosA, sinA, 0.0f, -6.2f * syMag * ySign, 8.8f * sxMag, 7.6f * syMag,
                 0.0f, bodyAngDeg, inkBody);
    const float eyeH = (speedX > 220.0f) ? (1.35f * syMag) : (1.80f * syMag);
    DrawRotPoint(0, 0, poseX, poseY, cosA, sinA, fDir * 2.8f * sxMag, -5.8f * syMag * ySign, 5.6f * sxMag, eyeH,
                 0.0f, bodyAngDeg, { 0.10f, 0.96f, 1.0f, 0.98f * alpha });
    DrawRotPoint(0, 0, poseX, poseY, cosA, sinA, fDir * 3.1f * sxMag, -5.8f * syMag * ySign, 3.8f * sxMag, eyeH * 0.48f,
                 0.0f, bodyAngDeg, eyeCol);

    // Sculpted sweeping conical bamboo hat (斜檐斗笠) with Fast-Fall -10° wind lift!
    const float hatRad = (bodyAngDeg + fDir * (8.0f - 10.0f * fastFallT)) * kInkDegToRad;
    const float hCos = std::cos(hatRad);
    const float hSin = std::sin(hatRad);
    auto hatPt = [&](float lx, float ly, float& ox, float& oy) {
        float pxLocal = lx * sxMag;
        float pyLocal = (ly + 10.0f - 1.4f * fastFallT) * syMag * ySign;
        float pivotX, pivotY;
        ToHeroPt(poseX, poseY, cosA, sinA, 0.0f, -10.0f * syMag * ySign, pivotX, pivotY);
        ox = pivotX + (pxLocal * hCos - pyLocal * hSin);
        oy = pivotY + (pxLocal * hSin + pyLocal * hCos);
    };

    float blX, blY, brX, brY, apX, apY;
    hatPt(-14.8f, -8.8f, blX, blY);
    hatPt( 14.8f, -8.8f, brX, brY);
    hatPt(  0.0f, -16.4f, apX, apY);
    WinPlatform::DrawTriangle(blX, blY, hatRimCol, brX, brY, hatRimCol, apX, apY, hatApexCol);

    // Sunlit celadon-charcoal front slope highlight & subtle bamboo rim line
    float flX, flY, fiX, fiY;
    hatPt(fDir * 13.0f, -9.0f, flX, flY);
    hatPt(fDir *  1.5f, -9.0f, fiX, fiY);
    WinPlatform::DrawTriangle(apX, apY, hatSlopeCol, flX, flY, { hatSlopeCol.r, hatSlopeCol.g, hatSlopeCol.b, 0.14f * alpha }, fiX, fiY, hatSlopeCol);

    // Underside shadow lip beneath brim
    float ub0X, ub0Y, ub1X, ub1Y, ub2X, ub2Y, ub3X, ub3Y;
    hatPt(-14.2f, -8.8f, ub0X, ub0Y);
    hatPt( 14.2f, -8.8f, ub1X, ub1Y);
    hatPt( 12.0f, -7.2f, ub2X, ub2Y);
    hatPt(-12.0f, -7.2f, ub3X, ub3Y);
    WinPlatform::DrawPolyQuad(ub0X, ub0Y, hatRimCol, ub1X, ub1Y, hatRimCol, ub2X, ub2Y, hatRimCol, ub3X, ub3Y, hatRimCol);

    // Cinnabar diamond knot at hat apex
    float ktX, ktY, klX, klY, krX, krY, kbX, kbY;
    hatPt( 0.0f, -18.2f, ktX, ktY);
    hatPt(-2.2f, -16.2f, klX, klY);
    hatPt( 2.2f, -16.2f, krX, krY);
    hatPt( 0.0f, -14.6f, kbX, kbY);
    WinPlatform::DrawTriangle(ktX, ktY, klX, klY, krX, krY, knotRed);
    WinPlatform::DrawTriangle(klX, klY, kbX, kbY, krX, krY, knotRed);
    }

    if (isSlashing) {
        // Steady slim cyber-katana hilt + soft silver-cyan blade glint (zero strobing color flip)
        const float cS = std::cos(slashAngleRad);
        const float sS = std::sin(slashAngleRad);
        const float degS = slashAngleRad * kInkRadToDeg;
        WinPlatform::DrawRotatedQuad(hcx + cS * 8.5f * sxMag, hcy + sS * 8.5f * syMag,
                                     7.5f * sxMag, 2.1f * syMag, degS, { 0.14f, 0.15f, 0.17f, 0.92f * alpha });
        WinPlatform::DrawRotatedQuad(hcx + cS * 14.5f * sxMag, hcy + sS * 14.5f * syMag,
                                     12.0f * sxMag, 1.8f * syMag, degS, { 0.72f, 0.94f, 0.98f, 0.85f * alpha });
    }

    (void)heroW;
    (void)heroH;
    (void)vy;
}

void InkEngineRenderer::DrawInkTrail(const TrailSample* pts, int count, float camX, float camY) const {
    if (!pts || count < 2) return;
    float nx[34];
    float ny[34];
    const int n = std::min(count, 34);
    for (int i = 0; i < n; ++i) {
        int i0 = (i > 0) ? (i - 1) : i;
        int i1 = (i < n - 1) ? (i + 1) : i;
        float dx = pts[i1].x - pts[i0].x;
        float dy = pts[i1].y - pts[i0].y;
        float len = std::hypot(dx, dy);
        if (len < 0.001f || len > 170.0f) { nx[i] = 0.0f; ny[i] = 1.0f; }
        else { nx[i] = -dy / len; ny[i] = dx / len; }
    }
    for (int i = 0; i < n - 1; ++i) {
        float dist = std::hypot(pts[i + 1].x - pts[i].x, pts[i + 1].y - pts[i].y);
        if (dist > 85.0f || dist < 0.5f) continue;

        float t0 = std::max(0.0f, std::min(1.0f, pts[i].lifeRatio));
        float t1 = std::max(0.0f, std::min(1.0f, pts[i + 1].lifeRatio));
        float hw0 = (0.5f + 6.4f * t0 * t0) * 0.5f;
        float hw1 = (0.5f + 6.4f * t1 * t1) * 0.5f;

        float ax = pts[i].x - camX, ay = pts[i].y - camY;
        float bx = pts[i + 1].x - camX, by = pts[i + 1].y - camY;

        Color4 ink0{ 0.09f, 0.11f, 0.12f, 0.34f * t0 * t0 };
        Color4 ink1{ 0.09f, 0.11f, 0.12f, 0.34f * t1 * t1 };
        WinPlatform::DrawPolyQuad(
            ax - nx[i] * hw0, ay - ny[i] * hw0, ink0,
            bx - nx[i + 1] * hw1, by - ny[i + 1] * hw1, ink1,
            bx + nx[i + 1] * hw1, by + ny[i + 1] * hw1, ink1,
            ax + nx[i] * hw0, ay + ny[i] * hw0, ink0);

        // Single calm centered cool-cyan filament (zero chromatic cyan/magenta double-vision fringe)
        const float cw0 = std::max(0.55f, hw0 * 0.28f);
        const float cw1 = std::max(0.55f, hw1 * 0.28f);
        Color4 core0{ 0.42f, 0.90f, 0.96f, 0.28f * t0 * t0 };
        Color4 core1{ 0.42f, 0.90f, 0.96f, 0.28f * t1 * t1 };
        WinPlatform::DrawPolyQuad(
            ax - nx[i] * cw0, ay - ny[i] * cw0, core0,
            bx - nx[i + 1] * cw1, by - ny[i + 1] * cw1, core1,
            bx + nx[i + 1] * cw1, by + ny[i + 1] * cw1, core1,
            ax + nx[i] * cw0, ay + ny[i] * cw0, core0);
    }
}

void InkEngineRenderer::DrawInkSlash(float heroCX, float heroCY, float angleRad, bool swingFlip,
                                     float progress, float camX, float camY) const {
    if (progress <= 0.0f || progress >= 1.0f) return;
    const float headT = std::min(1.0f, progress * 2.65f);
    const float tailT = std::max(0.0f, (progress - 0.15f) / 0.85f);
    if (headT <= tailT + 0.01f) return;
    const float fade = (progress < 0.58f) ? 1.0f : std::max(0.0f, (1.0f - progress) / 0.42f);
    // Punchy initial strike snap (first 35% flares crescent +18% with blazing ivory edge & crisp charred backing)
    const float strikeSnap = (progress < 0.35f) ? (1.0f - progress / 0.35f) : 0.0f;

    const float sx = heroCX - camX;
    const float sy = heroCY - camY;
    const float fx = std::cos(angleRad);
    const float fy = std::sin(angleRad);
    const float rx = -fy;
    const float ry = fx;
    const float flipSign = swingFlip ? -1.0f : 1.0f;

    const float arcCX = sx + fx * 7.0f;
    const float arcCY = sy + fy * 7.0f;
    const float radFwd  = 30.0f + 3.0f * strikeSnap;
    const float radPerp = 23.0f + 2.5f * strikeSnap;

    constexpr int kSegs = 8;
    float px[kSegs + 1]{}, py[kSegs + 1]{};
    float ox[kSegs + 1]{}, oy[kSegs + 1]{};
    float prof[kSegs + 1]{};
    for (int i = 0; i <= kSegs; ++i) {
        const float u = (float)i / (float)kSegs;
        const float t = tailT + (headT - tailT) * u;
        const float ang = -1.36f + t * 2.72f;
        const float localF = std::cos(ang) * radFwd;
        const float localP = flipSign * std::sin(ang) * radPerp;
        px[i] = arcCX + fx * localF + rx * localP;
        py[i] = arcCY + fy * localF + ry * localP;
        float dx = px[i] - arcCX;
        float dy = py[i] - arcCY;
        float len = std::hypot(dx, dy);
        if (len < 0.001f) { ox[i] = fx; oy[i] = fy; }
        else { ox[i] = dx / len; oy[i] = dy / len; }
        prof[i] = std::sin(u * kInkPi) * (0.65f + 0.35f * u) * (1.0f + 0.18f * strikeSnap);
    }

    const Color4 edgeTint = swingFlip ? Color4{ 0.44f, 0.92f, 0.98f, 0.82f * fade }
                                      : Color4{ 0.24f, 0.88f, 0.96f, 0.82f * fade };
    const Color4 edgeIn   = swingFlip ? Color4{ 0.44f, 0.92f, 0.98f, 0.20f * fade }
                                      : Color4{ 0.24f, 0.88f, 0.96f, 0.20f * fade };
    for (int i = 0; i < kSegs; ++i) {
        // 1. Single clean charred-ink calligraphic backing sweep
        const float wi0 = (10.5f + 2.2f * strikeSnap) * prof[i];
        const float wi1 = (10.5f + 2.2f * strikeSnap) * prof[i + 1];
        const Color4 inkOut{ 0.04f, 0.05f, 0.07f, 0.82f * fade };
        const Color4 inkIn { 0.05f, 0.06f, 0.08f, 0.08f * fade };
        WinPlatform::DrawPolyQuad(
            px[i]     - ox[i]     * wi0, py[i]     - oy[i]     * wi0, inkIn,
            px[i]     + ox[i]     * 1.4f, py[i]     + oy[i]     * 1.4f, inkOut,
            px[i + 1] + ox[i + 1] * 1.4f, py[i + 1] + oy[i + 1] * 1.4f, inkOut,
            px[i + 1] - ox[i + 1] * wi1, py[i + 1] - oy[i + 1] * wi1, inkIn);

        // 2. Eye-friendly silver-cyan / jade-cyan crescent ribbon (no harsh magenta disco flip)
        const float wr0 = (5.6f + 1.2f * strikeSnap) * prof[i];
        const float wr1 = (5.6f + 1.2f * strikeSnap) * prof[i + 1];
        WinPlatform::DrawPolyQuad(
            px[i]     - ox[i]     * wr0, py[i]     - oy[i]     * wr0, edgeIn,
            px[i]     + ox[i]     * 1.8f, py[i]     + oy[i]     * 1.8f, edgeTint,
            px[i + 1] + ox[i + 1] * 1.8f, py[i + 1] + oy[i + 1] * 1.8f, edgeTint,
            px[i + 1] - ox[i + 1] * wr1, py[i + 1] - oy[i + 1] * wr1, edgeIn);

        // 3. Crisp slender ivory-white leading edge
        const float wc0 = (2.1f + 0.7f * strikeSnap) * prof[i];
        const float wc1 = (2.1f + 0.7f * strikeSnap) * prof[i + 1];
        const Color4 coreCol{ 0.96f, 0.99f, 1.00f, 0.90f * fade };
        const Color4 coreIn{ edgeTint.r, edgeTint.g, edgeTint.b, 0.16f * fade };
        WinPlatform::DrawPolyQuad(
            px[i]     - ox[i]     * (wc0 - 1.0f), py[i]     - oy[i]     * (wc0 - 1.0f), coreIn,
            px[i]     + ox[i]     * 2.1f, py[i]     + oy[i]     * 2.1f, coreCol,
            px[i + 1] + ox[i + 1] * 2.1f, py[i + 1] + oy[i + 1] * 2.1f, coreCol,
            px[i + 1] - ox[i + 1] * (wc1 - 1.0f), py[i + 1] - oy[i + 1] * (wc1 - 1.0f), coreIn);
    }

    // 4. Single tight additive sheen aligned directly to the exact same 8 segments (ZERO misaligned slash-arc ghosts!)
    WinPlatform::SetAdditiveBlending(true);
    for (int i = 0; i < kSegs; ++i) {
        const float wa0 = (3.4f + 0.8f * strikeSnap) * prof[i];
        const float wa1 = (3.4f + 0.8f * strikeSnap) * prof[i + 1];
        const Color4 hdrEdge{ edgeTint.r, edgeTint.g, edgeTint.b, 0.24f * fade };
        const Color4 hdrZero{ edgeTint.r, edgeTint.g, edgeTint.b, 0.0f };
        WinPlatform::DrawPolyQuad(
            px[i]     - ox[i]     * wa0,  py[i]     - oy[i]     * wa0,  hdrZero,
            px[i]     + ox[i]     * 2.0f, py[i]     + oy[i]     * 2.0f, hdrEdge,
            px[i + 1] + ox[i + 1] * 2.0f, py[i + 1] + oy[i + 1] * 2.0f, hdrEdge,
            px[i + 1] - ox[i + 1] * wa1,  py[i + 1] - oy[i + 1] * wa1,  hdrZero);
    }
    WinPlatform::SetAdditiveBlending(false);

    // Single crisp ink tip point leading the crescent
    float tx = px[kSegs] - px[kSegs - 1];
    float ty = py[kSegs] - py[kSegs - 1];
    float tLen = std::hypot(tx, ty);
    if (tLen > 0.001f) { tx /= tLen; ty /= tLen; }
    else { tx = fx; ty = fy; }
    const float tipX = px[kSegs];
    const float tipY = py[kSegs];
    WinPlatform::DrawTriangle(tipX + tx * 2.5f, tipY + ty * 2.5f,
                              tipX + tx * 10.5f + ox[kSegs] * 1.8f, tipY + ty * 10.5f + oy[kSegs] * 1.8f,
                              tipX + tx * 7.8f  - ox[kSegs] * 1.8f, tipY + ty * 7.8f  - oy[kSegs] * 1.8f,
                              { 0.05f, 0.06f, 0.08f, 0.85f * fade });
}

void InkEngineRenderer::DrawInkImpactCleave(float wx, float wy, float angleRad, float progress,
                                            bool heavy, float camX, float camY) const {
    if (progress <= 0.0f || progress >= 1.0f) return;
    const float cx = wx - camX;
    const float cy = wy - camY;
    const float fx = std::cos(angleRad);
    const float fy = std::sin(angleRad);
    const float rx = -fy;
    const float ry = fx;

    // Snappy flash expansion in first 25%, then razor-thin pinch dissolve over remaining 75%
    float lenFrac = 1.0f;
    float thickFrac = 1.0f;
    float alpha = 1.0f;
    if (progress < 0.25f) {
        const float u = progress / 0.25f;
        lenFrac = 0.45f + 0.55f * (1.0f - (1.0f - u) * (1.0f - u));
        thickFrac = 1.0f - 0.14f * u;
        alpha = 1.0f;
    } else {
        const float u = (progress - 0.25f) / 0.75f;
        lenFrac = 1.0f + 0.14f * u;
        thickFrac = std::pow(std::max(0.0f, 1.0f - u), 1.65f);
        alpha = std::max(0.0f, 1.0f - u * u);
    }

    const float halfLen   = (heavy ? 38.0f : 28.0f) * lenFrac;
    const float halfThick = (heavy ? 3.6f  : 2.8f)  * thickFrac;
    const float crossHalf = (heavy ? 15.0f : 10.5f) * lenFrac;
    const float crossW    = (heavy ? 1.8f  : 1.4f)  * thickFrac;

    auto drawSpindle = [&](float dirX, float dirY, float perpX, float perpY, float hL, float hW,
                           const Color4& midCol, const Color4& tipCol) {
        if (hL <= 0.5f || hW <= 0.15f) return;
        WinPlatform::DrawPolyQuad(
            cx - dirX * hL, cy - dirY * hL, tipCol,
            cx + perpX * hW, cy + perpY * hW, midCol,
            cx + dirX * hL, cy + dirY * hL, tipCol,
            cx - perpX * hW, cy - perpY * hW, midCol);
    };

    // 1. High-contrast charred sumi-e ink backing diamond so white-hot cleave pops on every mood
    const Color4 inkMid{ 0.03f, 0.04f, 0.06f, 0.90f * alpha };
    const Color4 inkTip{ 0.03f, 0.04f, 0.06f, 0.0f };
    drawSpindle(fx, fy, rx, ry, halfLen * 1.05f, halfThick * 1.55f + 1.0f, inkMid, inkTip);
    drawSpindle(rx, ry, -fx, -fy, crossHalf * 1.05f, crossW * 1.55f + 0.8f, { 0.03f, 0.04f, 0.06f, 0.76f * alpha }, inkTip);

    // 2. HDR Additive crisp directional cleave + perpendicular cross-glint star
    const Color4 neonMid = heavy ? Color4{ 1.00f, 0.78f, 0.28f, 0.48f * alpha }
                                 : Color4{ 0.14f, 0.94f, 1.00f, 0.46f * alpha };
    const Color4 neonRim = heavy ? Color4{ 1.00f, 0.24f, 0.42f, 0.0f }
                                 : Color4{ 0.12f, 0.92f, 1.00f, 0.0f };
    const Color4 coreMid{ 1.00f, 0.98f, 0.94f, 0.50f * alpha };
    const Color4 coreTip{ 1.00f, 0.98f, 0.92f, 0.0f };

    WinPlatform::SetAdditiveBlending(true);
    drawSpindle(fx, fy, rx, ry, halfLen, halfThick * 1.10f, neonMid, neonRim);
    drawSpindle(fx, fy, rx, ry, halfLen * 0.90f, halfThick * 0.50f, coreMid, coreTip);
    // Perpendicular cross-glint star
    drawSpindle(rx, ry, -fx, -fy, crossHalf, crossW * 1.10f, neonMid, neonRim);
    drawSpindle(rx, ry, -fx, -fy, crossHalf * 0.86f, crossW * 0.48f, coreMid, coreTip);

    if (m_lightHaloTex != 0) {
        const float hSz = (heavy ? 24.0f : 18.0f) * (0.65f + 0.40f * lenFrac);
        WinPlatform::DrawTexturedQuad(m_lightHaloTex, cx - hSz * 0.5f, cy - hSz * 0.5f, hSz, hSz,
                                      0.0f, 0.0f, 1.0f, 1.0f,
                                      { neonMid.r, neonMid.g, neonMid.b, (heavy ? 0.26f : 0.20f) * alpha },
                                      angleRad * kInkRadToDeg);
    } else {
        DrawInkSoftHalo(cx, cy, (heavy ? 13.0f : 10.0f) * lenFrac,
                        { neonMid.r, neonMid.g, neonMid.b, 0.26f * alpha }, neonRim, 10);
    }
    if (heavy && m_shockRingTex != 0) {
        const float rSz = (16.0f + 28.0f * progress);
        WinPlatform::DrawTexturedQuad(m_shockRingTex, cx - rSz * 0.5f, cy - rSz * 0.5f, rSz, rSz,
                                      0.0f, 0.0f, 1.0f, 1.0f,
                                      { 1.00f, 0.90f, 0.56f, 0.32f * alpha }, progress * 48.0f);
    }
    WinPlatform::SetAdditiveBlending(false);
}

void InkEngineRenderer::DrawInkProjectile(float px, float py, float vx, float vy, float radius,
                                          float globalTime, float camX, float camY, bool reflected) const {
    const float sx = px - camX;
    const float sy = py - camY;
    const float spd = std::hypot(vx, vy);
    const float fx = (spd > 0.1f) ? (vx / spd) : 1.0f;
    const float fy = (spd > 0.1f) ? (vy / spd) : 0.0f;
    const float rx = -fy;
    const float ry = fx;

    if (reflected) {
        // Unified Reflected Friendly Projectile: Blazing Gold-White comet + 4-point star core
        WinPlatform::DrawTriangle(sx + rx * radius * 1.15f, sy + ry * radius * 1.15f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, 0.94f },
                                  sx - rx * radius * 1.15f, sy - ry * radius * 1.15f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, 0.94f },
                                  sx - fx * (radius * 6.0f), sy - fy * (radius * 6.0f), { kParryBlue.r, kParryBlue.g, kParryBlue.b, 0.0f });
        DrawInkSoftHalo(sx, sy, radius * 3.1f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, 0.56f }, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, 0.0f }, 14);
        const float rot = globalTime * 680.0f;
        WinPlatform::DrawRotatedQuad(sx, sy, radius * 3.3f, radius * 0.80f, rot, kReflectedGold);
        WinPlatform::DrawRotatedQuad(sx, sy, radius * 0.80f, radius * 3.3f, rot, kReflectedGold);
        DrawInkCircleApprox(sx, sy, radius * 1.72f, kReflectedGold);
        DrawInkCircleApprox(sx, sy, radius * 0.96f, { 1.0f, 0.99f, 0.96f, 1.0f });
        return;
    }

    // Unified Incoming Parryable Projectile: Rich Cobalt-Azure Blue + Crisp Dark Ink Outline (readable on bright skies!)
    WinPlatform::DrawTriangle(sx + rx * radius * 0.88f, sy + ry * radius * 0.88f, { kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, 0.65f },
                              sx - rx * radius * 0.88f, sy - ry * radius * 0.88f, { kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, 0.65f },
                              sx - fx * (radius * 3.8f), sy - fy * (radius * 3.8f), { kParryBlue.r, kParryBlue.g, kParryBlue.b, 0.0f });
    DrawInkSoftHalo(sx, sy, radius * 1.95f, { kParryBlue.r, kParryBlue.g, kParryBlue.b, 0.28f }, { kParryBlue.r, kParryBlue.g, kParryBlue.b, 0.0f }, 12);
    DrawInkCircleApprox(sx, sy, radius * 2.25f, kProjInkRim);
    WinPlatform::DrawRotatedQuad(sx, sy, radius * 2.05f, radius * 2.05f, globalTime * 320.0f, kProjInkRim);
    DrawInkCircleApprox(sx, sy, radius * 1.62f, kParryBlue);
    DrawInkCircleApprox(sx, sy, radius * 0.82f, kParryBlueHi);
}


void InkEngineRenderer::DrawInkWipeTransition(float progress01, float viewW, float viewH,
                                              float focusScreenX, float focusScreenY) const {
    if (progress01 <= 0.001f || progress01 >= 0.999f || viewW <= 1.0f || viewH <= 1.0f) return;
    const float p = std::max(0.0f, std::min(1.0f, progress01));
    const float env = std::sin(p * kInkPi);
    if (env <= 0.004f) return;

    // Wave 5 Subtle, Graceful Low-Shock Respawn Visual:
    // 1. Soft peripheral sumi-ink mist dim (level remains 100% readable; center veil <= 0.16, edge vignette <= 0.30)
    const Color4 veilCol{ 0.032f, 0.038f, 0.055f, 0.16f * env };
    WinPlatform::DrawQuad(0.0f, 0.0f, viewW, viewH, veilCol);

    const Color4 edgeCol{ 0.025f, 0.030f, 0.046f, 0.22f * env };
    const Color4 edgeZero{ 0.025f, 0.030f, 0.046f, 0.0f };
    const float vBand = viewH * 0.22f;
    const float hBand = viewW * 0.16f;
    WinPlatform::DrawGradientQuad(0.0f, 0.0f, viewW, vBand, edgeCol, edgeZero);
    WinPlatform::DrawGradientQuad(0.0f, viewH - vBand, viewW, vBand, edgeZero, edgeCol);
    WinPlatform::DrawPolyQuad(0.0f, 0.0f, edgeCol, hBand, 0.0f, edgeZero,
                              hBand, viewH, edgeZero, 0.0f, viewH, edgeCol);
    WinPlatform::DrawPolyQuad(viewW - hBand, 0.0f, edgeZero, viewW, 0.0f, edgeCol,
                              viewW, viewH, edgeCol, viewW - hBand, viewH, edgeZero);

    // 2. Understated concentric sumi-ink brush ripple ring + delicate muted cinnabar highlight centered on hero focus
    const float fx = (focusScreenX >= 0.0f && focusScreenX <= viewW) ? focusScreenX : (viewW * 0.5f);
    const float fy = (focusScreenY >= 0.0f && focusScreenY <= viewH) ? focusScreenY : (viewH * 0.5f);
    float rMain = 24.0f;
    float rAccent = 20.0f;
    float ringAlpha = env;
    if (p <= 0.5f) {
        // Gentle inward sumi-ink contraction on death dissolve
        const float u = p * 2.0f;
        const float easeOut = 1.0f - (1.0f - u) * (1.0f - u);
        rMain = 46.0f - 32.0f * easeOut;
        rAccent = rMain + 5.0f * (1.0f - 0.5f * u);
        ringAlpha = std::min(1.0f, u * 1.45f);
    } else {
        // Smooth outward ink ripple expansion revealing respawned hero
        const float u = (p - 0.5f) * 2.0f;
        const float easeOut = 1.0f - (1.0f - u) * (1.0f - u);
        rMain = 14.0f + 40.0f * easeOut;
        rAccent = std::max(6.0f, rMain - 4.2f);
        ringAlpha = (1.0f - u) * (1.0f - u * 0.35f);
    }

    // Subtle soft sumi mist breath right at focus point (non-glaring, normal alpha)
    DrawInkSoftHalo(fx, fy, rMain * 0.92f, { 0.04f, 0.05f, 0.07f, 0.22f * ringAlpha },
                    { 0.04f, 0.05f, 0.07f, 0.0f }, 16);

    auto drawBrushRing = [&](float rad, float baseThick, const Color4& col, float phaseOff) {
        if (rad <= 2.0f || col.a <= 0.005f) return;
        constexpr int kSegs = 28;
        for (int si = 0; si < kSegs; ++si) {
            const float a0 = ((float)si / (float)kSegs) * 6.2831853f;
            const float a1 = ((float)(si + 1) / (float)kSegs) * 6.2831853f;
            const float c0 = std::cos(a0), s0 = std::sin(a0);
            const float c1 = std::cos(a1), s1 = std::sin(a1);
            const float mod0 = 0.72f + 0.28f * std::sin(a0 * 3.0f + phaseOff);
            const float mod1 = 0.72f + 0.28f * std::sin(a1 * 3.0f + phaseOff);
            const float hw0 = baseThick * 0.5f * mod0;
            const float hw1 = baseThick * 0.5f * mod1;
            WinPlatform::DrawPolyQuad(
                fx + c0 * (rad - hw0), fy + s0 * (rad - hw0), col,
                fx + c0 * (rad + hw0), fy + s0 * (rad + hw0), col,
                fx + c1 * (rad + hw1), fy + s1 * (rad + hw1), col,
                fx + c1 * (rad - hw1), fy + s1 * (rad - hw1), col);
        }
    };

    const float spin = p * 3.6f;
    drawBrushRing(rMain, 3.1f, { 0.03f, 0.036f, 0.052f, 0.62f * ringAlpha }, spin);
    drawBrushRing(rAccent, 1.45f, { 0.86f, 0.22f, 0.18f, 0.48f * ringAlpha }, -spin * 1.2f);
    drawBrushRing(std::max(4.0f, rMain - 2.2f), 0.85f, { 0.96f, 0.93f, 0.86f, 0.26f * ringAlpha }, spin * 0.7f);
}

void InkEngineRenderer::DrawInkBurst(float x, float y, float size, float angleDeg, float alpha,
                                     const Color4& tint, float camX, float camY) const {
    const float sx = x - camX;
    const float sy = y - camY;
    if (m_burstTex != 0) {
        WinPlatform::SetAdditiveBlending(true);
        WinPlatform::DrawTexturedQuad(m_burstTex, sx - size * 0.5f, sy - size * 0.5f, size, size,
                                      0.0f, 0.0f, 1.0f, 1.0f,
                                      { tint.r, tint.g, tint.b, tint.a * alpha * 0.55f }, angleDeg);
        WinPlatform::SetAdditiveBlending(false);
    } else {
        WinPlatform::DrawRotatedQuad(sx, sy, size * 0.7f, 3.0f, angleDeg, { tint.r, tint.g, tint.b, alpha });
        WinPlatform::DrawRotatedQuad(sx, sy, 3.0f, size * 0.7f, angleDeg, { tint.r, tint.g, tint.b, alpha });
    }
}
