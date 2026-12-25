#include "game/InkEngineRenderer.h"
#include "game/InkMechanismCatalog.h"
#include "game/InkEdition.h"
#include "platform/win_platform.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
    constexpr float kInkPi = 3.14159265f;
    constexpr float kInkDegToRad = kInkPi / 180.0f;
    constexpr float kInkRadToDeg = 180.0f / kInkPi;

    // Universal Cyber-Ink Gameplay Color Grammar (consistent across all 28 stages & 10 moods):
    //   Parryable incoming projectile  -> Rich Cobalt-Azure Blue + Crisp Dark Ink Outline (readable on bright skies too!)
    //   Unparryable lethal projectile  -> Alert Crimson-Red + Crisp Dark Ink Outline
    //   Reflected friendly projectile  -> Blazing Gold-White
    //   Safe bounce / dash-reset props -> Emerald-Jade + Warm Gold
    constexpr Color4 kParryBlue     { 0.08f, 0.56f, 0.98f, 1.0f };
    constexpr Color4 kParryBlueHi   { 0.62f, 0.94f, 1.00f, 1.0f };
    constexpr Color4 kProjInkRim    { 0.04f, 0.06f, 0.11f, 0.98f };
    constexpr Color4 kLethalRed     { 0.94f, 0.16f, 0.22f, 1.0f };
    constexpr Color4 kLethalRedHi   { 1.00f, 0.64f, 0.48f, 1.0f };
    constexpr Color4 kReflectedGold { 1.00f, 0.84f, 0.24f, 1.0f };
    constexpr Color4 kSafeJade      { 0.14f, 0.90f, 0.42f, 1.0f };
    constexpr Color4 kSafeGold      { 1.00f, 0.86f, 0.34f, 1.0f };

    Color4 SemProjCol(bool parryable, bool reflected, float alpha = 1.0f) {
        if (reflected) return { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, alpha };
        if (parryable) return { kParryBlue.r, kParryBlue.g, kParryBlue.b, alpha };
        return { kLethalRed.r, kLethalRed.g, kLethalRed.b, alpha };
    }

    void SubtractSpan(std::vector<std::pair<float, float>>& spans, float cutA, float cutB) {
        if (cutB <= cutA) return;
        std::vector<std::pair<float, float>> next;
        next.reserve(spans.size() + 1);
        for (const auto& s : spans) {
            if (cutB <= s.first || cutA >= s.second) {
                next.push_back(s);
            } else {
                if (cutA > s.first) next.push_back({ s.first, cutA });
                if (cutB < s.second) next.push_back({ cutB, s.second });
            }
        }
        spans.swap(next);
    }

    void DrawWireBox(float sx, float sy, float w, float h, const Color4& col) {
        WinPlatform::DrawQuad(sx, sy, w, 1.0f, col);
        WinPlatform::DrawQuad(sx, sy + h - 1.0f, w, 1.0f, col);
        WinPlatform::DrawQuad(sx, sy, 1.0f, h, col);
        WinPlatform::DrawQuad(sx + w - 1.0f, sy, 1.0f, h, col);
    }

    void DrawInkCircleApprox(float cx, float cy, float diam, const Color4& col) {
        WinPlatform::DrawRotatedQuad(cx, cy, diam, diam, 0.0f, col);
        WinPlatform::DrawRotatedQuad(cx, cy, diam * 0.96f, diam * 0.96f, 45.0f, col);
    }

    void DrawInkSoftHalo(float cx, float cy, float r, const Color4& coreCol, const Color4& edgeCol, int segs = 16) {
        constexpr float kTwoPi = 6.2831853f;
        for (int i = 0; i < segs; ++i) {
            float a0 = (float)i * (kTwoPi / (float)segs);
            float a1 = (float)(i + 1) * (kTwoPi / (float)segs);
            WinPlatform::DrawTriangle(cx, cy, coreCol,
                                      cx + std::cos(a0) * r, cy + std::sin(a0) * r, edgeCol,
                                      cx + std::cos(a1) * r, cy + std::sin(a1) * r, edgeCol);
        }
    }

    void DrawRotPoint(float px, float py, float cx, float cy, float cosA, float sinA,
                      float lx, float ly, float w, float h, float localAngDeg,
                      float baseAngDeg, const Color4& col) {
        float rx = lx * cosA - ly * sinA;
        float ry = lx * sinA + ly * cosA;
        WinPlatform::DrawRotatedQuad(cx + rx, cy + ry, w, h, baseAngDeg + localAngDeg, col);
        (void)px;
        (void)py;
    }

    void DrawPointedLeaf(float nx, float ny, float angDeg, float len, float halfW,
                         const Color4& baseCol, const Color4& tipCol) {
        const float rad = angDeg * kInkDegToRad;
        const float fx = std::sin(rad);
        const float fy = -std::cos(rad);
        const float rx = -fy;
        const float ry = fx;
        const float midDist = len * 0.36f;
        WinPlatform::DrawPolyQuad(
            nx, ny, baseCol,
            nx + fx * midDist - rx * halfW, ny + fy * midDist - ry * halfW, baseCol,
            nx + fx * len, ny + fy * len, tipCol,
            nx + fx * midDist + rx * halfW, ny + fy * midDist + ry * halfW, baseCol);
    }

    void DrawBambooLeafCluster(float nx, float ny, float side, float baseAng, float scale, const Color4& col) {
        // Asymmetric Song sumi-e "个" leaf spray using sharp fusiform blades anchored at node (nx, ny)
        const float angles[3] = { side * 50.0f, side * 80.0f, side * 112.0f };
        const float lens[3]   = { 11.5f * scale, 14.5f * scale, 9.8f * scale };
        const float halfWs[3] = { 1.35f * scale, 1.65f * scale, 1.15f * scale };
        const Color4 baseCol{ col.r * 0.72f, col.g * 0.78f, col.b * 0.76f, col.a };
        for (int i = 0; i < 3; ++i) {
            DrawPointedLeaf(nx, ny, baseAng + angles[i], lens[i], halfWs[i], baseCol, col);
        }
    }

    void MergeExposedEdges(std::vector<InkEngineRenderer::ExposedEdge>& edges) {
        if (edges.size() <= 1) return;
        std::sort(edges.begin(), edges.end(), [](const InkEngineRenderer::ExposedEdge& lhs,
                                                 const InkEngineRenderer::ExposedEdge& rhs) {
            if (std::fabs(lhs.fixedCoord - rhs.fixedCoord) > 1e-3f) return lhs.fixedCoord < rhs.fixedCoord;
            return lhs.a < rhs.a;
        });
        std::vector<InkEngineRenderer::ExposedEdge> merged;
        merged.reserve(edges.size());
        size_t start = 0;
        while (start < edges.size()) {
            size_t end = start + 1;
            while (end < edges.size() && edges[end].fixedCoord - edges[start].fixedCoord <= 1.5f) {
                ++end;
            }
            std::sort(edges.begin() + (ptrdiff_t)start, edges.begin() + (ptrdiff_t)end,
                      [](const InkEngineRenderer::ExposedEdge& lhs, const InkEngineRenderer::ExposedEdge& rhs) {
                          return lhs.a < rhs.a;
                      });
            InkEngineRenderer::ExposedEdge cur = edges[start];
            for (size_t k = start + 1; k < end; ++k) {
                const auto& next = edges[k];
                if (next.a <= cur.b + 2.0f) {
                    cur.b = std::max(cur.b, next.b);
                    cur.seed ^= (next.seed * 31 + 17);
                } else {
                    merged.push_back(cur);
                    cur = next;
                }
            }
            merged.push_back(cur);
            start = end;
        }
        edges.swap(merged);
    }

    bool IsInsideStaticCliff(float px, float py, const std::vector<GameRect>& rects,
                             const std::vector<size_t>& solidIndices) {
        for (size_t idx : solidIndices) {
            const GameRect& r = rects[idx];
            if (!r.active || !r.visible || r.rectColor.a <= 0.002f) continue;
            if (px >= r.x1 - 0.5f && px <= r.x2 + 0.5f && py >= r.y1 - 0.5f && py <= r.y2 + 0.5f) {
                return true;
            }
        }
        return false;
    }

    bool IsStrictlyInsideCliff(float px, float py, float margin, const std::vector<GameRect>& rects,
                               const std::vector<size_t>& solidIndices) {
        return IsInsideStaticCliff(px, py, rects, solidIndices) &&
               IsInsideStaticCliff(px - margin, py, rects, solidIndices) &&
               IsInsideStaticCliff(px + margin, py, rects, solidIndices) &&
               IsInsideStaticCliff(px, py - margin, rects, solidIndices) &&
               IsInsideStaticCliff(px, py + margin, rects, solidIndices);
    }

    void DrawCalligraphyEdge(bool horizontal, float fixedScreen, float aScreen, float bScreen,
                             float worldA, int seed, float inwardSign, const Color4& inkCol) {
        const float len = bScreen - aScreen;
        if (len <= 1.0f) return;
        const int segs = std::max(1, std::min(48, (int)std::round(len / 20.0f)));
        const float phase = (float)((seed < 0 ? -seed : seed) % 97) * 0.13f;
        const Color4 feibaiCol{ 0.95f, 0.93f, 0.87f, 0.44f };

        auto evalKnot = [&](int k, float& outS, float& outOuter, float& outInner, float& outWave) {
            const float u = (float)k / (float)segs;
            const float s = aScreen + u * len;
            const float wCoord = worldA + u * len;
            const float endSwell = 0.85f * std::pow(std::fabs(2.0f * u - 1.0f), 6.0f);
            const float wave = 0.60f * std::sin(wCoord * 0.039f + phase) +
                               0.38f * std::cos(wCoord * 0.093f - phase * 0.7f);
            const float wobble = 0.50f * std::sin(wCoord * 0.057f + phase * 1.3f);
            const float halfOut = 0.95f + 0.25f * endSwell + 0.20f * std::max(0.0f, wave);
            float inDepth = 1.65f + endSwell + 0.65f * wave;
            if (inDepth < 1.0f) inDepth = 1.0f;
            if (inDepth > 3.2f) inDepth = 3.2f;
            outS = s;
            outOuter = fixedScreen - inwardSign * halfOut + wobble;
            outInner = fixedScreen + inwardSign * inDepth + wobble;
            outWave = wave;
        };

        float prevS = 0.0f, prevOut = 0.0f, prevIn = 0.0f, prevWave = 0.0f;
        evalKnot(0, prevS, prevOut, prevIn, prevWave);
        for (int k = 1; k <= segs; ++k) {
            float curS = 0.0f, curOut = 0.0f, curIn = 0.0f, curWave = 0.0f;
            evalKnot(k, curS, curOut, curIn, curWave);
            if (horizontal) {
                WinPlatform::DrawPolyQuad(prevS, prevOut, inkCol,
                                          curS, curOut, inkCol,
                                          curS, curIn, inkCol,
                                          prevS, prevIn, inkCol);
            } else {
                WinPlatform::DrawPolyQuad(prevOut, prevS, inkCol,
                                          curOut, curS, inkCol,
                                          curIn, curS, inkCol,
                                          prevIn, prevS, inkCol);
            }
            if (len >= 42.0f && k > 1 && k < segs && curWave < -0.32f) {
                const float f0 = prevOut + (prevIn - prevOut) * 0.34f;
                const float f1 = prevOut + (prevIn - prevOut) * 0.34f + inwardSign * 0.9f;
                const float g0 = curOut + (curIn - curOut) * 0.34f;
                const float g1 = curOut + (curIn - curOut) * 0.34f + inwardSign * 0.9f;
                if (horizontal) {
                    WinPlatform::DrawPolyQuad(prevS, f0, feibaiCol,
                                              curS, g0, feibaiCol,
                                              curS, g1, feibaiCol,
                                              prevS, f1, feibaiCol);
                } else {
                    WinPlatform::DrawPolyQuad(f0, prevS, feibaiCol,
                                              g0, curS, feibaiCol,
                                              g1, curS, feibaiCol,
                                              f1, prevS, feibaiCol);
                }
            }
            prevS = curS;
            prevOut = curOut;
            prevIn = curIn;
            prevWave = curWave;
        }
    }

    void ToHeroPt(float hcx, float hcy, float cosA, float sinA, float lx, float ly, float& ox, float& oy) {
        ox = hcx + (lx * cosA - ly * sinA);
        oy = hcy + (lx * sinA + ly * cosA);
    }
}

void InkEngineRenderer::Clear() {
    m_staticSolidIndices.clear();
    m_topEdges.clear();
    m_botEdges.clear();
    m_leftEdges.clear();
    m_rightEdges.clear();
    m_tufts.clear();
    m_corners.clear();
    m_facets.clear();
    m_vines.clear();
    m_eaves.clear();
    m_terrainChunks.clear();
    m_animCircuits.clear();
    m_bakedMood = -1;
    m_bakedDirty = true;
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
    const Color4 baseCol = isBloodMoon
        ? Color4{ 0.52f, 0.36f, 0.38f, 0.24f }
        : (isNight
            ? Color4{ 0.50f + lightningFlash * 0.14f, 0.56f + lightningFlash * 0.14f, 0.62f + lightningFlash * 0.16f, 0.22f }
            : (isDusk ? Color4{ 0.72f, 0.64f, 0.58f, 0.24f } : Color4{ 0.76f, 0.80f, 0.78f, 0.24f }));
    const Color4 roofCol = isBloodMoon
        ? Color4{ 0.42f, 0.26f, 0.28f, 0.32f }
        : (isNight
            ? Color4{ 0.42f + lightningFlash * 0.12f, 0.48f + lightningFlash * 0.12f, 0.54f + lightningFlash * 0.14f, 0.28f }
            : (isDusk ? Color4{ 0.62f, 0.54f, 0.48f, 0.30f } : Color4{ 0.66f, 0.72f, 0.70f, 0.30f }));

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
    const Color4 archCol = (m_mood == 9) ? Color4{ 0.36f, 0.24f, 0.56f, 0.24f }
                         : (m_mood == 8) ? Color4{ 0.78f, 0.68f, 0.52f, 0.22f }
                         : (m_mood == 7) ? Color4{ 0.64f, 0.76f, 0.86f, 0.22f }
                         : (m_mood == 4) ? Color4{ 0.76f, 0.75f, 0.72f, 0.22f }
                         : (m_mood == 5) ? Color4{ 0.64f, 0.54f, 0.54f, 0.22f }
                         : (m_mood == 6) ? Color4{ 0.18f, 0.44f, 0.44f, 0.24f }
                         : (m_mood == 3) ? Color4{ 0.34f, 0.20f, 0.24f, 0.25f }
                         : (m_mood == 2) ? Color4{ 0.26f, 0.34f, 0.44f, 0.24f }
                         : (m_mood == 1) ? Color4{ 0.44f, 0.30f, 0.30f, 0.24f }
                                         : Color4{ 0.46f, 0.54f, 0.52f, 0.22f };
    const Color4 archZero{ archCol.r, archCol.g, archCol.b, 0.0f };
    const Color4 archDeep{ archCol.r * 0.78f, archCol.g * 0.78f, archCol.b * 0.82f, archCol.a * 1.18f };
    const Color4 lanGlow = (m_mood == 9) ? Color4{ 0.90f, 0.42f, 1.00f, 0.42f }
                         : (m_mood == 6) ? Color4{ 0.24f, 0.96f, 0.78f, 0.40f }
                         : (m_mood == 2) ? Color4{ 0.24f, 0.88f, 1.00f, 0.42f }
                         : (m_mood == 3) ? Color4{ 1.00f, 0.28f, 0.34f, 0.42f }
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

        if (m_mood == 4 || m_mood == 8) {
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
    const Color4 stoneFill = (m_mood == 9) ? Color4{ 0.34f, 0.27f, 0.50f, 1.0f }
                           : (m_mood == 8) ? Color4{ 0.92f, 0.87f, 0.76f, 1.0f }
                           : (m_mood == 7) ? Color4{ 0.84f, 0.90f, 0.95f, 1.0f }
                           : (m_mood == 4) ? Color4{ 0.88f, 0.87f, 0.83f, 1.0f }
                           : (m_mood == 5) ? Color4{ 0.84f, 0.77f, 0.72f, 1.0f }
                           : (m_mood == 6) ? Color4{ 0.26f, 0.56f, 0.54f, 1.0f }
                           : isBloodMoon   ? Color4{ 0.40f, 0.31f, 0.33f, 1.0f }
                           : (isNight      ? Color4{ 0.42f, 0.48f, 0.54f, 1.0f }
                           : (isDusk       ? Color4{ 0.68f, 0.58f, 0.48f, 1.0f }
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
    const Color4 topRimCol = (m_mood == 9) ? Color4{ 0.94f, 0.46f, 1.00f, 0.86f }
                           : (m_mood == 8) ? Color4{ 0.98f, 0.74f, 0.22f, 0.82f }
                           : (m_mood == 7) ? Color4{ 0.24f, 0.86f, 0.98f, 0.78f }
                           : (m_mood == 4) ? Color4{ 0.96f, 0.78f, 0.28f, 0.72f }
                           : (m_mood == 5) ? Color4{ 0.96f, 0.44f, 0.56f, 0.72f }
                           : (m_mood == 6) ? Color4{ 0.22f, 0.98f, 0.78f, 0.74f }
                           : isNight       ? Color4{ 0.30f, 0.50f, 0.60f, 0.72f }
                           : (isDusk       ? Color4{ 0.78f, 0.44f, 0.22f, 0.76f }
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
    const bool isCyberDark = (m_mood == 1 || m_mood == 2 || m_mood == 3 || m_mood == 6 || m_mood == 9);
    const Color4 mossGrad = (m_mood == 9) ? Color4{ 0.72f, 0.32f, 0.94f, 0.34f }
                          : (m_mood == 8) ? Color4{ 0.96f, 0.76f, 0.30f, 0.30f }
                          : (m_mood == 7) ? Color4{ 0.42f, 0.88f, 0.98f, 0.30f }
                          : (m_mood == 4) ? Color4{ 0.96f, 0.84f, 0.46f, 0.28f }
                          : (m_mood == 5) ? Color4{ 0.96f, 0.58f, 0.66f, 0.32f }
                          : (m_mood == 6) ? Color4{ 0.16f, 0.72f, 0.60f, 0.36f }
                          : isBloodMoon   ? Color4{ 0.52f, 0.14f, 0.15f, 0.42f }
                          : (isNight      ? Color4{ 0.20f, 0.34f, 0.44f, 0.42f }
                          : (isDusk       ? Color4{ 0.78f, 0.42f, 0.20f, 0.46f }
                                          : Color4{ 0.16f, 0.44f, 0.37f, 0.44f }));
    const Color4 mossLip  = (m_mood == 9) ? Color4{ 0.92f, 0.42f, 1.00f, 0.86f }
                          : (m_mood == 8) ? Color4{ 0.98f, 0.78f, 0.24f, 0.84f }
                          : (m_mood == 7) ? Color4{ 0.32f, 0.94f, 1.0f, 0.82f }
                          : (m_mood == 4) ? Color4{ 0.98f, 0.82f, 0.30f, 0.80f }
                          : (m_mood == 5) ? Color4{ 0.96f, 0.44f, 0.56f, 0.76f }
                          : (m_mood == 6) ? Color4{ 0.24f, 1.0f, 0.80f, 0.76f }
                          : isBloodMoon   ? Color4{ 0.96f, 0.20f, 0.30f, 0.68f }
                          : (isNight      ? Color4{ 0.14f, 0.94f, 1.0f, 0.66f }
                          : (isDusk       ? Color4{ 1.0f, 0.34f, 0.62f, 0.64f }
                                          : Color4{ 0.12f, 0.88f, 0.94f, 0.54f }));
    const Color4 neonRim  = (m_mood == 9) ? Color4{ 0.96f, 0.42f, 1.00f, 0.86f }
                          : (m_mood == 8) ? Color4{ 1.0f, 0.92f, 0.56f, 0.92f }
                          : (m_mood == 7) ? Color4{ 0.88f, 0.98f, 1.0f, 0.90f }
                          : (m_mood == 4) ? Color4{ 0.98f, 0.76f, 0.24f, 0.88f }
                          : (m_mood == 5) ? Color4{ 0.98f, 0.40f, 0.54f, 0.80f }
                          : (m_mood == 6) ? Color4{ 0.20f, 1.0f, 0.76f, 0.86f }
                          : isBloodMoon   ? Color4{ 1.0f, 0.18f, 0.34f, 0.84f }
                          : (isNight      ? Color4{ 0.10f, 0.96f, 1.0f, 0.80f }
                          : (isDusk       ? Color4{ 1.0f, 0.28f, 0.58f, 0.72f }
                                          : Color4{ 0.08f, 0.88f, 0.96f, 0.60f }));
    const Color4 coreTop = (m_mood == 9) ? Color4{ 0.14f, 0.09f, 0.24f, 0.86f }
                         : (m_mood == 8) ? Color4{ 0.60f, 0.50f, 0.37f, 0.76f }
                         : (m_mood == 7) ? Color4{ 0.46f, 0.58f, 0.69f, 0.74f }
                         : (m_mood == 4) ? Color4{ 0.73f, 0.72f, 0.69f, 0.78f }
                         : (m_mood == 5) ? Color4{ 0.50f, 0.41f, 0.43f, 0.76f }
                         : (m_mood == 6) ? Color4{ 0.08f, 0.20f, 0.21f, 0.85f }
                         : isBloodMoon   ? Color4{ 0.14f, 0.08f, 0.10f, 0.86f }
                         : (isNight      ? Color4{ 0.08f, 0.11f, 0.16f, 0.88f }
                         : (isDusk       ? Color4{ 0.15f, 0.10f, 0.12f, 0.84f }
                                         : Color4{ 0.13f, 0.20f, 0.21f, 0.78f }));
    const Color4 coreBot = (m_mood == 9) ? Color4{ 0.07f, 0.04f, 0.14f, 0.92f }
                         : (m_mood == 8) ? Color4{ 0.39f, 0.30f, 0.21f, 0.84f }
                         : (m_mood == 7) ? Color4{ 0.28f, 0.38f, 0.50f, 0.82f }
                         : (m_mood == 4) ? Color4{ 0.54f, 0.54f, 0.54f, 0.86f }
                         : (m_mood == 5) ? Color4{ 0.31f, 0.24f, 0.27f, 0.84f }
                         : (m_mood == 6) ? Color4{ 0.04f, 0.11f, 0.12f, 0.91f }
                         : isBloodMoon   ? Color4{ 0.06f, 0.03f, 0.05f, 0.92f }
                         : (isNight      ? Color4{ 0.03f, 0.05f, 0.09f, 0.94f }
                         : (isDusk       ? Color4{ 0.07f, 0.04f, 0.06f, 0.90f }
                                         : Color4{ 0.06f, 0.11f, 0.12f, 0.86f }));
    const Color4 mortarCol = isCyberDark ? Color4{ 0.015f, 0.020f, 0.032f, 0.66f }
                                         : Color4{ 0.12f, 0.14f, 0.17f, 0.38f };
    const Color4 brickGlint = isCyberDark ? Color4{ 0.72f, 0.86f, 0.96f, 0.08f }
                                          : Color4{ 0.98f, 0.97f, 0.92f, 0.22f };
    const Color4 inlayAccent = (m_mood == 9) ? Color4{ 0.88f, 0.38f, 1.00f, 0.34f }
                             : (m_mood == 8) ? Color4{ 0.98f, 0.78f, 0.28f, 0.32f }
                             : (m_mood == 7) ? Color4{ 0.42f, 0.94f, 1.00f, 0.28f }
                             : (m_mood == 4) ? Color4{ 0.96f, 0.82f, 0.36f, 0.28f }
                             : (m_mood == 5) ? Color4{ 0.98f, 0.56f, 0.68f, 0.26f }
                             : (m_mood == 6) ? Color4{ 0.18f, 0.96f, 0.74f, 0.32f }
                             : isBloodMoon   ? Color4{ 0.98f, 0.20f, 0.34f, 0.32f }
                             : (isNight      ? Color4{ 0.12f, 0.92f, 1.00f, 0.32f }
                             : (isDusk       ? Color4{ 1.00f, 0.38f, 0.56f, 0.28f }
                                             : Color4{ 0.28f, 0.74f, 0.68f, 0.26f }));
    const Color4 capCol = (m_mood == 9) ? Color4{ 0.25f, 0.18f, 0.40f, 0.94f }
                        : (m_mood == 8) ? Color4{ 0.80f, 0.70f, 0.52f, 0.92f }
                        : (m_mood == 7) ? Color4{ 0.68f, 0.80f, 0.90f, 0.90f }
                        : (m_mood == 4) ? Color4{ 0.88f, 0.86f, 0.81f, 0.94f }
                        : (m_mood == 5) ? Color4{ 0.70f, 0.59f, 0.60f, 0.90f }
                        : (m_mood == 6) ? Color4{ 0.14f, 0.34f, 0.34f, 0.94f }
                        : isBloodMoon   ? Color4{ 0.24f, 0.14f, 0.17f, 0.94f }
                        : (isNight      ? Color4{ 0.16f, 0.22f, 0.30f, 0.94f }
                        : (isDusk       ? Color4{ 0.27f, 0.18f, 0.20f, 0.92f }
                                        : Color4{ 0.22f, 0.34f, 0.33f, 0.90f }));
    const Color4 bounceCol = (m_mood == 9) ? Color4{ 0.84f, 0.40f, 1.00f, 0.24f }
                           : (m_mood == 8) ? Color4{ 1.00f, 0.86f, 0.48f, 0.24f }
                           : (m_mood == 7) ? Color4{ 0.58f, 0.94f, 1.00f, 0.22f }
                           : (m_mood == 6) ? Color4{ 0.22f, 0.96f, 0.74f, 0.24f }
                           : (m_mood == 5) ? Color4{ 1.00f, 0.78f, 0.84f, 0.20f }
                           : (m_mood == 4) ? Color4{ 1.00f, 0.92f, 0.68f, 0.24f }
                           : (m_mood == 3) ? Color4{ 0.96f, 0.24f, 0.34f, 0.24f }
                           : (m_mood == 2) ? Color4{ 0.26f, 0.74f, 1.00f, 0.24f }
                           : (m_mood == 1) ? Color4{ 1.00f, 0.54f, 0.30f, 0.22f }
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
    auto emitTri = [&](float x0, float y0, const Color4& c0, float x1, float y1, const Color4& c1, float x2, float y2, const Color4& c2) {
        StaticTerrainChunk& ch = chunkForX((x0 + x1 + x2) * (1.0f / 3.0f));
        pushQuadTo(ch, false, { x0, y0, x1, y1, x2, y2, x2, y2, c0, c1, c2, c2 });
    };
    auto emitRotQuad = [&](float cx, float cy, float w, float h, float deg, const Color4& c) {
        const float rad = deg * kInkDegToRad;
        const float cs = std::cos(rad), sn = std::sin(rad);
        const float hw = w * 0.5f, hh = h * 0.5f;
        const float ax = -hw * cs + hh * sn, ay = -hw * sn - hh * cs;
        const float bx =  hw * cs + hh * sn, by =  hw * sn - hh * cs;
        StaticTerrainChunk& ch = chunkForX(cx);
        pushQuadTo(ch, false, { cx + ax, cy + ay, cx + bx, cy + by, cx - ax, cy - ay, cx - bx, cy - by, c, c, c, c });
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

    // 0a. Pre-bake solid cliff interior stonework, masonry courses & static inlays
    constexpr float kBlockW = 48.0f;
    constexpr float kBlockH = 24.0f;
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

        if (h >= 18.0f) {
            const int rowStart = (int)std::floor(inY1 / kBlockH);
            const int rowEnd = (int)std::floor(inY2 / kBlockH);
            for (int row = rowStart; row <= rowEnd; ++row) {
                const float rawBy1 = (float)row * kBlockH;
                const float by1 = std::max(inY1, rawBy1);
                const float by2 = std::min(inY2, rawBy1 + kBlockH);
                const float bh = by2 - by1;
                if (bh < 3.0f) continue;

                if (rawBy1 > inY1 + 3.0f && rawBy1 < inY2 - 2.0f) {
                    Color4 mCol = mortarCol; mCol.a *= ra;
                    Color4 gCol = brickGlint; gCol.a *= ra;
                    for (float sx = inX1; sx < inX2; ) {
                        const float nextBound = worldMinX + (std::floor((sx - worldMinX) / kChunkW) + 1.0f) * kChunkW;
                        const float segX2 = std::min(inX2, std::max(sx + 64.0f, nextBound));
                        emitRect(sx, rawBy1, segX2 - sx, 1.4f, mCol);
                        if (rawBy1 + 2.4f < inY2) emitRect(sx, rawBy1 + 1.4f, segX2 - sx, 1.0f, gCol);
                        sx = segX2;
                    }
                }

                const float rowOff = ((row & 1) != 0) ? (kBlockW * 0.5f) : 0.0f;
                const int colStart = (int)std::floor((inX1 - rowOff) / kBlockW);
                const int colEnd = (int)std::floor((inX2 - rowOff) / kBlockW);
                for (int col = colStart; col <= colEnd; ++col) {
                    const float rawBx1 = (float)col * kBlockW + rowOff;
                    const float bx1 = std::max(inX1, rawBx1);
                    const float bx2 = std::min(inX2, rawBx1 + kBlockW);
                    const float bw = bx2 - bx1;
                    if (bw < 3.0f) continue;

                    const uint32_t hv = hash2i(col, row);
                    const int tone = (int)(hv % 5u);
                    if (tone == 0) {
                        emitRect(bx1, by1, bw, bh, { 1.0f, 1.0f, 1.0f, (isCyberDark ? 0.036f : 0.065f) * ra });
                    } else if (tone == 1) {
                        emitRect(bx1, by1, bw, bh, { 0.0f, 0.0f, 0.0f, (isCyberDark ? 0.14f : 0.085f) * ra });
                    }
                    if (rawBx1 > inX1 + 3.0f && rawBx1 < inX2 - 2.0f) {
                        Color4 mCol = mortarCol; mCol.a *= ra;
                        emitRect(rawBx1, by1, 1.3f, bh, mCol);
                    }
                    if (by1 > r.y1 + 16.0f && bw >= 22.0f && bh >= 14.0f) {
                        if (isCyberDark && (hv & 7u) == 0u) {
                            const float cx = bx1 + bw * 0.22f;
                            const float cy = by1 + bh * 0.52f;
                            const float len = bw * 0.50f;
                            const float elbow = ((hv & 8u) != 0u) ? -4.5f : 4.5f;
                            const float pPhase = (float)((hv >> 12) & 255u) / 256.0f;
                            Color4 tr = inlayAccent; tr.a *= ra;
                            emitRect(cx, cy, len, 1.2f, tr);
                            emitRect(cx + len - 1.2f, std::min(cy, cy + elbow), 1.2f, std::fabs(elbow) + 1.2f, tr);
                            m_animCircuits.push_back({ cx, cy, len, elbow, pPhase, ra });
                        } else if (!isCyberDark && (hv & 7u) == 2u) {
                            const float cx = bx1 + 6.0f;
                            const float cy = by1 + 5.0f;
                            Color4 tr = inlayAccent; tr.a *= ra;
                            emitRect(cx, cy, bw - 12.0f, 1.1f, tr);
                            emitRect(cx, cy + bh - 10.0f, (bw - 12.0f) * 0.62f, 1.0f, { 0.08f, 0.10f, 0.12f, 0.16f * ra });
                            if ((m_mood == 4 || m_mood == 5 || m_mood == 8) && (hv & 15u) == 10u && bw >= 34.0f && bh >= 18.0f) {
                                const float mx = bx1 + bw * 0.5f;
                                const float my = by1 + bh * 0.52f;
                                emitRotQuad(mx, my, 6.2f, 6.2f, 45.0f, { tr.r, tr.g, tr.b, 0.28f * ra });
                                emitRotQuad(mx, my, 3.0f, 3.0f, 45.0f, { 1.0f, 0.96f, 0.86f, 0.24f * ra });
                            }
                        }
                    }
                }
            }
        }
    }

    // 0b. Pre-bake top coping stones, joints, contact AO, biome surface overhangs & additive neon glow strips
    for (const auto& e : m_topEdges) {
        const float w = e.b - e.a;
        if (w <= 4.0f) continue;
        const float sy = e.fixedCoord;
        const float slabH = querySlabThickness((e.a + e.b) * 0.5f, sy + 2.0f);
        const float capH = std::max(4.5f, std::min(10.5f, (slabH > 4.0f) ? (slabH * 0.45f) : 8.0f));
        const float aoH = std::min(6.5f, std::max(0.0f, slabH - capH - 2.0f));

        emitGradV(e.a + 1.5f, sy + 1.4f, w - 3.0f, capH,
                  capCol, { capCol.r * 0.76f, capCol.g * 0.76f, capCol.b * 0.80f, capCol.a });

        const int jStart = (int)std::floor((e.a + 4.0f) / 34.0f);
        const int jEnd = (int)std::floor((e.b - 4.0f) / 34.0f);
        for (int j = jStart; j <= jEnd; ++j) {
            const float jx = (float)j * 34.0f;
            if (jx <= e.a + 3.0f || jx >= e.b - 3.0f) continue;
            emitRect(jx, sy + 2.0f, 1.3f, capH - 0.8f, { 0.02f, 0.03f, 0.05f, isCyberDark ? 0.62f : 0.34f });
            emitRect(jx + 1.3f, sy + 2.2f, 1.0f, capH - 1.4f, { 1.0f, 1.0f, 1.0f, isCyberDark ? 0.09f : 0.18f });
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
        } else if ((m_mood == 0 || m_mood == 6 || m_mood == 9) && w > 28.0f) {
            const Color4 mCol = (m_mood == 9) ? Color4{ 0.56f, 0.24f, 0.78f, 0.74f }
                              : (m_mood == 6) ? Color4{ 0.14f, 0.58f, 0.48f, 0.78f }
                                              : Color4{ 0.16f, 0.38f, 0.30f, 0.76f };
            const Color4 mHi  = (m_mood == 9) ? Color4{ 0.86f, 0.46f, 1.00f, 0.58f }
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
            emitGradV(e.a + 2.0f, sy - 11.0f, w - 4.0f, 11.0f,
                      { bounceCol.r, bounceCol.g, bounceCol.b, 0.0f },
                      { bounceCol.r, bounceCol.g, bounceCol.b, bounceCol.a * 0.85f }, true);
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

    // Left & right edge contact AO gradients & gilded palace pilaster trims
    for (const auto& e : m_leftEdges) {
        const float h = e.b - e.a;
        if (h <= 4.0f) continue;
        emitGradH(e.fixedCoord + 1.5f, e.a + 1.5f, 13.0f, h - 3.0f,
                  { 0.02f, 0.04f, 0.06f, isCyberDark ? 0.44f : 0.28f },
                  { 0.02f, 0.04f, 0.06f, 0.0f });
        if ((m_mood == 4 || m_mood == 8) && h > 42.0f) {
            emitRect(e.fixedCoord + 4.5f, e.a + 12.0f, 1.3f, h - 22.0f, { 0.98f, 0.82f, 0.34f, 0.34f });
        }
    }
    for (const auto& e : m_rightEdges) {
        const float h = e.b - e.a;
        if (h <= 4.0f) continue;
        emitGradH(e.fixedCoord - 14.5f, e.a + 1.5f, 13.0f, h - 3.0f,
                  { 0.02f, 0.04f, 0.06f, 0.0f },
                  { 0.02f, 0.04f, 0.06f, isCyberDark ? 0.44f : 0.28f });
        if ((m_mood == 4 || m_mood == 8) && h > 42.0f) {
            emitRect(e.fixedCoord - 5.8f, e.a + 12.0f, 1.3f, h - 22.0f, { 0.98f, 0.82f, 0.34f, 0.34f });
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
    const bool isCyberDark = (m_mood == 1 || m_mood == 2 || m_mood == 3 || m_mood == 6 || m_mood == 9);
    const Color4 inlayAccent = (m_mood == 9) ? Color4{ 0.88f, 0.38f, 1.00f, 0.34f }
                             : (m_mood == 8) ? Color4{ 0.98f, 0.78f, 0.28f, 0.32f }
                             : (m_mood == 7) ? Color4{ 0.42f, 0.94f, 1.00f, 0.28f }
                             : (m_mood == 4) ? Color4{ 0.96f, 0.82f, 0.36f, 0.28f }
                             : (m_mood == 5) ? Color4{ 0.98f, 0.56f, 0.68f, 0.26f }
                             : (m_mood == 6) ? Color4{ 0.18f, 0.96f, 0.74f, 0.32f }
                             : isBloodMoon   ? Color4{ 0.98f, 0.20f, 0.34f, 0.32f }
                             : (isNight      ? Color4{ 0.12f, 0.92f, 1.00f, 0.32f }
                             : (isDusk       ? Color4{ 1.00f, 0.38f, 0.56f, 0.28f }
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
            const Color4 slipCol = (m_mood == 2 || m_mood == 6 || m_mood == 7)
                ? Color4{ 0.42f, 0.92f, 1.00f, 0.82f }
                : Color4{ 0.96f, 0.32f, 0.22f, 0.84f };
            WinPlatform::DrawRotatedQuad(ex + sway * 0.2f, ey + 4.5f, 3.4f, 9.0f, sway * -2.2f, slipCol);
            WinPlatform::DrawRotatedQuad(ex + sway * 0.2f, ey + 2.0f, 3.6f, 1.6f, sway * -2.2f, { 1.0f, 0.86f, 0.34f, 0.92f });
        } else {
            WinPlatform::DrawTriangle(ex - 3.2f, ey + 4.8f, ex + 3.2f, ey + 4.8f, ex, ey - 0.6f, { 0.94f, 0.76f, 0.30f, 0.88f });
            WinPlatform::DrawQuad(ex - 0.8f, ey + 4.6f, 1.6f, 2.0f, { 1.0f, 0.94f, 0.62f, 0.90f });
        }
    }

    // Rainy / Gorge biomes (Moods 2, 3, 6): slow dripping roof water droplets detaching from overhangs
    if (m_mood == 2 || m_mood == 3 || m_mood == 6) {
        const Color4 dripCol = (m_mood == 6) ? Color4{ 0.48f, 1.00f, 0.86f, 0.80f }
                             : (m_mood == 3) ? Color4{ 1.00f, 0.66f, 0.74f, 0.76f }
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
        if (m_mood == 2 || m_mood == 3 || m_mood == 6 || m_mood == 7 || m_mood == 9) {
            const Color4 caustCol = (m_mood == 9) ? Color4{ 0.88f, 0.46f, 1.00f, 0.24f }
                                  : (m_mood == 7) ? Color4{ 0.62f, 0.96f, 1.00f, 0.26f }
                                  : (m_mood == 6) ? Color4{ 0.26f, 0.98f, 0.80f, 0.28f }
                                  : (m_mood == 3) ? Color4{ 0.98f, 0.34f, 0.42f, 0.20f }
                                                  : Color4{ 0.32f, 0.84f, 1.00f, 0.24f };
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
                    WinPlatform::DrawGradientQuad(wx - cw * 0.5f - camX, sy - 7.5f, cw, 6.5f,
                                                  { caustCol.r, caustCol.g, caustCol.b, 0.0f },
                                                  { caustCol.r, caustCol.g, caustCol.b, caustCol.a * lum });
                }
            }
        }
        WinPlatform::SetAdditiveBlending(false);
    }

    // 0b2. Wet / Polished Floor Real-Time Reflections (Katana ZERO / Kingdom / Replaced style)
    // Vertically flipped, ripple-distorted reflections of Hero, Bosses & glowing props strictly clamped inside solid floor thickness
    {
        const float reflStrength = (m_mood == 2 || m_mood == 3 || m_mood == 6 || m_mood == 9) ? 0.92f
                                 : (m_mood == 1 || m_mood == 4 || m_mood == 7 || m_mood == 8) ? 0.74f
                                 : 0.56f;
        const Color4 wetSheen = (m_mood == 9) ? Color4{ 0.72f, 0.46f, 0.96f, 0.14f }
                              : (m_mood == 8) ? Color4{ 1.00f, 0.86f, 0.48f, 0.14f }
                              : (m_mood == 7) ? Color4{ 0.68f, 0.94f, 1.00f, 0.15f }
                              : (m_mood == 4) ? Color4{ 0.92f, 0.95f, 1.00f, 0.14f }
                              : (m_mood == 5) ? Color4{ 1.00f, 0.76f, 0.82f, 0.11f }
                              : (m_mood == 6) ? Color4{ 0.28f, 0.92f, 0.78f, 0.14f }
                              : isBloodMoon   ? Color4{ 0.92f, 0.26f, 0.34f, 0.14f }
                              : (isNight      ? Color4{ 0.28f, 0.78f, 0.96f, 0.15f }
                              : (isDusk       ? Color4{ 0.98f, 0.52f, 0.44f, 0.13f }
                                              : Color4{ 0.46f, 0.82f, 0.80f, 0.11f }));

        // Collect visible glowing props once per frame for fast reflection projection
        struct ReflProp { float cx, bottomY, halfW; Color4 col; };
        ReflProp reflProps[32];
        int reflPropCount = 0;
        for (const auto& r : rects) {
            if (reflPropCount >= 32) break;
            if (!r.active || !r.visible || r.collected || r.rectColor.a <= 0.05f) continue;
            if (r.typeId != 185 && r.typeId != 58 && r.typeId != 911 && r.typeId != 921 && r.typeId != 923) continue;
            const float cx = r.CenterX();
            const float cy = r.CenterY();
            if (cx < camX - 80.0f || cx > camX + viewW + 80.0f || cy < camY - 120.0f || cy > camY + viewH + 80.0f) continue;
            Color4 pc = (r.typeId == 185) ? Color4{ 1.00f, 0.72f, 0.30f, 0.72f }
                      : (r.typeId == 58)  ? Color4{ 0.98f, 0.24f, 0.18f, 0.78f }
                      : (r.typeId == 921) ? Color4{ 0.36f, 0.96f, 0.76f, 0.74f }
                                          : Color4{ 0.16f, 0.94f, 1.00f, 0.78f };
            reflProps[reflPropCount++] = { cx, r.y2, std::max(6.0f, r.Width() * 0.42f), pc };
        }

        for (const auto& e : m_topEdges) {
            const float x0 = e.a - camX;
            const float x1 = e.b - camX;
            const float sy = e.fixedCoord - camY;
            if (x1 < -kCullPad || x0 > viewW + kCullPad || sy + 44.0f < -kCullPad || sy - 10.0f > viewH + kCullPad) continue;
            const float edgeW = e.b - e.a;
            if (edgeW < 22.0f) continue;
            const float slabH = querySlabThickness((e.a + e.b) * 0.5f, e.fixedCoord + 2.0f);
            const float reflDepth = std::min(40.0f, std::max(0.0f, slabH - 4.0f));
            if (reflDepth < 9.0f) continue;

            // Subtle wet glaze band on polished/rain-slick upper floor
            WinPlatform::DrawGradientQuad(x0 + 2.0f, sy + 2.0f, edgeW - 4.0f, reflDepth * 0.72f,
                                          wetSheen, { wetSheen.r, wetSheen.g, wetSheen.b, 0.0f });

            auto drawReflStrip = [&](float wxCenter, float halfW, float yWorldTop, float stripH, const Color4& col) {
                if (col.a <= 0.004f) return;
                const float rx1 = std::max(e.a + 2.5f, wxCenter - halfW);
                const float rx2 = std::min(e.b - 2.5f, wxCenter + halfW);
                const float ry1 = std::max(e.fixedCoord + 2.2f, yWorldTop);
                const float ry2 = std::min(e.fixedCoord + reflDepth, yWorldTop + stripH);
                if (rx2 <= rx1 + 0.5f || ry2 <= ry1 + 0.4f) return;
                WinPlatform::DrawQuad(rx1 - camX, ry1 - camY, rx2 - rx1, ry2 - ry1, col);
            };

            // 1) Hero mirrored reflection (smooth overlapping water-wave silhouette + crimson scarf ripple)
            if (m_ctx.heroAlive && m_ctx.heroX >= e.a - 14.0f && m_ctx.heroX <= e.b + 14.0f) {
                const float footDist = e.fixedCoord - (m_ctx.heroY + m_ctx.heroH * 0.5f);
                if (footDist >= -8.0f && footDist <= 118.0f) {
                    const float hFade = std::pow(std::max(0.0f, 1.0f - std::max(0.0f, footDist) / 118.0f), 1.30f) * reflStrength;
                    const float baseY = e.fixedCoord + 2.5f + std::max(0.0f, footDist) * 0.22f;
                    const float dir = m_ctx.heroFacingRight ? 1.0f : -1.0f;
                    for (int s = 0; s < 10; ++s) {
                        const float sf = (float)s / 9.0f;
                        const float rip = std::sin((float)s * 0.82f + globalTime * 6.4f) * (0.9f + sf * 2.4f);
                        const float yTop = baseY + (float)s * 2.3f;
                        const float fade = hFade * (1.0f - sf * 0.80f);
                        const float hw = (s >= 8) ? 10.2f : ((s >= 6) ? 8.0f : (5.0f + sf * 3.0f));
                        const Color4 silCol = isCyberDark ? Color4{ 0.03f, 0.05f, 0.09f, 0.44f * fade }
                                                          : Color4{ 0.14f, 0.18f, 0.24f, 0.34f * fade };
                        drawReflStrip(m_ctx.heroX + rip, hw, yTop, 2.7f, silCol);
                        if (s >= 2 && s <= 6) {
                            drawReflStrip(m_ctx.heroX - dir * (5.5f + sf * 9.5f) + rip * 1.25f,
                                          5.0f - sf * 1.4f, yTop + 0.3f, 2.0f,
                                          { 0.96f, 0.20f, 0.18f, 0.40f * fade });
                        }
                        if (m_ctx.heroDashing || m_ctx.heroSlashing) {
                            drawReflStrip(m_ctx.heroX + rip * 1.35f, hw * 1.30f, yTop, 2.0f,
                                          { 0.14f, 0.96f, 1.00f, 0.36f * fade });
                        }
                    }
                }
            }

            // 2) Active Ink Boss mirrored reflection (Body A for all 11 Bosses + Body B for Stage 28 Twins)
            if (m_ctx.boss && m_ctx.boss->active && m_ctx.boss->state != InkBossState::Dying) {
                const InkBossState& bs = *m_ctx.boss;
                auto projectBossRefl = [&](float bwx, float bFootY, float bHalfW, const Color4& bodyC, const Color4& accentC) {
                    if (bwx < e.a - bHalfW || bwx > e.b + bHalfW) return;
                    const float dist = e.fixedCoord - bFootY;
                    if (dist < -12.0f || dist > 185.0f) return;
                    const float hFade = std::pow(std::max(0.0f, 1.0f - std::max(0.0f, dist) / 185.0f), 1.25f) * reflStrength;
                    const float baseY = e.fixedCoord + 2.5f + std::max(0.0f, dist) * 0.15f;
                    // Smooth vertical ambient reflection sheen gradient
                    const float gx1 = std::max(e.a + 2.5f, bwx - bHalfW * 1.45f);
                    const float gx2 = std::min(e.b - 2.5f, bwx + bHalfW * 1.45f);
                    if (gx2 > gx1 + 1.0f) {
                        WinPlatform::DrawGradientQuad(gx1 - camX, sy + 2.0f, gx2 - gx1, std::min(26.0f, reflDepth - 2.5f),
                                                      { accentC.r, accentC.g, accentC.b, 0.22f * hFade },
                                                      { accentC.r, accentC.g, accentC.b, 0.0f });
                    }
                    for (int s = 0; s < 10; ++s) {
                        const float sf = (float)s / 9.0f;
                        const float rip = std::sin((float)s * 0.78f + globalTime * 5.6f + bwx * 0.02f) * (1.2f + sf * 3.4f);
                        const float yTop = baseY + (float)s * 2.9f;
                        const float fade = hFade * (1.0f - sf * 0.82f);
                        const float hw = bHalfW * (0.94f - sf * 0.28f);
                        drawReflStrip(bwx + rip, hw, yTop, 3.2f, { bodyC.r, bodyC.g, bodyC.b, 0.34f * fade });
                        drawReflStrip(bwx + rip * 1.20f, hw * 0.62f, yTop + 0.5f, 2.2f, { accentC.r, accentC.g, accentC.b, 0.32f * fade });
                    }
                };
                const bool aerialA = (bs.bossType == 1 || bs.bossType == 3 || bs.bossType == 5 ||
                                      bs.bossType == 7 || (bs.bossType == 6 && bs.hp <= 5) ||
                                      (bs.bossType == 9 && bs.hp <= 4));
                const Color4 bossAccA = (bs.bossType == 10) ? Color4{ 1.00f, 0.22f, 0.36f, 1.0f }
                                      : (bs.bossType == 9)  ? Color4{ 0.16f, 0.94f, 0.84f, 1.0f }
                                      : (bs.bossType == 8)  ? Color4{ 0.98f, 0.34f, 0.64f, 1.0f }
                                      : (bs.bossType == 6)  ? Color4{ 1.00f, 0.56f, 0.18f, 1.0f }
                                      : (bs.bossType == 4)  ? Color4{ 0.26f, 0.94f, 1.00f, 1.0f }
                                      : (bs.bossType == 2)  ? Color4{ 0.98f, 0.32f, 0.56f, 1.0f }
                                                            : Color4{ 0.96f, 0.24f, 0.26f, 1.0f };
                if (bs.bossType != 10 || bs.mainHp > 0) {
                    projectBossRefl(bs.x, aerialA ? (bs.y + 24.0f) : bs.y,
                                    (bs.bossType == 8 || bs.bossType == 9) ? 34.0f : 20.0f,
                                    { 0.05f, 0.06f, 0.09f, 1.0f }, bossAccA);
                }
                if (bs.bossType == 10 && bs.twinActive && bs.twinHp > 0) {
                    projectBossRefl(bs.twinX, bs.twinY + 18.0f, 18.0f,
                                    { 0.05f, 0.10f, 0.16f, 1.0f }, { 0.16f, 0.96f, 1.00f, 1.0f });
                }
            }

            // 3) Glowing Stone Lamps, Portals, Checkpoints, Dash Crystals & Cinnabar Goal Gate reflections
            for (int pi = 0; pi < reflPropCount; ++pi) {
                const ReflProp& p = reflProps[pi];
                if (p.cx < e.a - p.halfW - 4.0f || p.cx > e.b + p.halfW + 4.0f) continue;
                const float dist = e.fixedCoord - p.bottomY;
                if (dist < -12.0f || dist > 135.0f) continue;
                const float hFade = std::pow(std::max(0.0f, 1.0f - std::max(0.0f, dist) / 135.0f), 1.25f) * reflStrength;
                // Smooth liquid glow pool + fine overlapping ripple shimmer
                const float px1 = std::max(e.a + 2.5f, p.cx - p.halfW * 1.45f);
                const float px2 = std::min(e.b - 2.5f, p.cx + p.halfW * 1.45f);
                if (px2 > px1 + 1.0f) {
                    WinPlatform::DrawGradientQuad(px1 - camX, sy + 2.0f, px2 - px1, std::min(28.0f, reflDepth - 2.5f),
                                                  { p.col.r, p.col.g, p.col.b, p.col.a * hFade * 0.34f },
                                                  { p.col.r, p.col.g, p.col.b, 0.0f });
                }
                for (int s = 0; s < 9; ++s) {
                    const float sf = (float)s / 8.0f;
                    const float rip = std::sin((float)s * 0.92f + globalTime * 5.0f + p.cx * 0.04f) * (1.0f + sf * 2.8f);
                    const float yTop = e.fixedCoord + 2.6f + (float)s * 2.9f;
                    const float hw = p.halfW * (1.05f - sf * 0.42f);
                    drawReflStrip(p.cx + rip, hw, yTop, 2.8f,
                                  { p.col.r, p.col.g, p.col.b, p.col.a * hFade * (0.28f - sf * 0.22f) });
                }
            }
        }
    }

    // 0b3. Deterministic surface raindrop splash ripples & V-droplets in rainy / misty moods (1, 2, 3, 6)
    if (m_mood == 1 || m_mood == 2 || m_mood == 3 || m_mood == 6) {
        const float splashPeriod = (m_mood == 2 || m_mood == 3) ? 0.56f : 0.94f;
        const Color4 dropCol = (m_mood == 3) ? Color4{ 1.00f, 0.72f, 0.78f, 0.72f }
                             : (m_mood == 6) ? Color4{ 0.62f, 1.00f, 0.90f, 0.68f }
                             : (m_mood == 1) ? Color4{ 1.00f, 0.84f, 0.72f, 0.54f }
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
        const Color4 deepCol = isNight ? Color4{ 0.045f, 0.075f, 0.130f, 0.34f * r.rectColor.a }
                             : (isDusk ? Color4{ 0.24f, 0.13f, 0.11f, 0.28f * r.rectColor.a }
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
        const Color4 eaveBeacon = isBloodMoon ? Color4{ 1.0f, 0.16f, 0.34f, 0.92f }
                                : (isDusk ? Color4{ 1.0f, 0.26f, 0.62f, 0.90f }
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
            Color4 cPeak = isNight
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

    // 1. Soft swaying ink grass tufts & slender bamboo shoots along safe cliff tops (wind-reactive, post-Sobel)
    for (const auto& t : m_tufts) {
        float tx = t.x - camX;
        float ty = t.y - camY;
        if (tx < -40.0f || tx > viewW + 40.0f || ty < -60.0f || ty > viewH + 40.0f) continue;
        float windDeg = std::max(-44.0f, std::min(44.0f, evalWindDeflect(t.x, t.y - t.h * 0.5f) * 32.0f));
        float sway = std::sin(globalTime * 1.9f + t.x * 0.025f) * 5.5f + windDeg;
        if (t.kind == 0) {
            const Color4 grassBase{ 0.12f, 0.25f, 0.20f, 0.80f };
            const Color4 grassTip{ 0.22f, 0.42f, 0.33f, 0.68f };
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
        } else {
            const Color4 stalkCol{ 0.11f, 0.19f, 0.16f, 0.86f };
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
        if (t.kind == 2) {
            // Gnarled cliffside plum/pine branch (崖梅) with tiny cinnabar-blush petals
            const float side = (t.lean < 0.0f) ? -1.0f : 1.0f;
            const float brSway = std::sin(globalTime * 1.4f + t.x * 0.03f) * 1.4f + windDeg * 0.08f;
            const float mx = tx + side * t.h * 0.55f;
            const float my = ty - 6.0f + brSway * 0.5f;
            const float ex = tx + side * t.h;
            const float ey = ty - 11.0f + brSway;
            const Color4 barkCol{ 0.09f, 0.08f, 0.08f, 0.90f };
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
            DrawInkSoftHalo(cx, cy, 36.0f * pulse, { pc.r, pc.g, pc.b, 0.30f * a }, { pc.r, pc.g, pc.b, 0.0f }, 16);
            if (visPortalCount < 24) visPortals[visPortalCount++] = &r;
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

    // Batched additive pass for all visible Warp Portals (tid=911)
    if (visPortalCount > 0) {
        static const Color4 kPairCols[4] = {
            { 0.18f, 0.98f, 1.0f, 1.0f },
            { 1.0f, 0.24f, 0.72f, 1.0f },
            { 1.0f, 0.84f, 0.22f, 1.0f },
            { 0.22f, 1.0f, 0.56f, 1.0f }
        };
        WinPlatform::SetAdditiveBlending(true);
        for (int pi = 0; pi < visPortalCount; ++pi) {
            const GameRect& r = *visPortals[pi];
            const float a = r.rectColor.a;
            const float cx = r.CenterX() - camX;
            const float cy = r.CenterY() - camY;
            const int pid = std::max(0, std::min(3, (int)std::round(r.param1)));
            const Color4 pc = kPairCols[pid];
            const float pulse = 1.0f + 0.07f * std::sin(globalTime * 4.5f + (float)r.uid);
            const float outerSz = 56.0f * pulse;
            const float innerSz = 42.0f * pulse;
            for (int k = 0; k < 4; ++k) {
                const float ra = globalTime * 1.45f + (float)k * (kInkPi * 0.5f);
                const float px = cx + std::cos(ra) * 23.0f * pulse;
                const float py = cy + std::sin(ra) * 23.0f * pulse;
                WinPlatform::DrawRotatedQuad(px, py, 4.4f, 4.4f, ra * kInkRadToDeg + 45.0f, { pc.r, pc.g, pc.b, 0.76f * a });
            }
            if (m_portalTex != 0) {
                WinPlatform::DrawTexturedQuad(m_portalTex, cx - outerSz * 0.5f, cy - outerSz * 0.5f, outerSz, outerSz,
                                              0.0f, 0.0f, 1.0f, 1.0f, { pc.r, pc.g, pc.b, 0.80f * a }, globalTime * 95.0f);
                WinPlatform::DrawTexturedQuad(m_portalTex, cx - innerSz * 0.5f, cy - innerSz * 0.5f, innerSz, innerSz,
                                              0.0f, 0.0f, 1.0f, 1.0f, { 0.96f, 0.98f, 1.0f, 0.88f * a }, -globalTime * 145.0f);
            } else {
                WinPlatform::DrawRotatedQuad(cx, cy, 34.0f, 34.0f, globalTime * 110.0f, { pc.r, pc.g, pc.b, 0.65f * a });
                DrawInkCircleApprox(cx, cy, 18.0f, { pc.r, pc.g, pc.b, 0.85f * a });
            }
            DrawInkSoftHalo(cx, cy, 10.0f * pulse, { 1.0f, 0.99f, 1.0f, 0.75f * a }, { pc.r, pc.g, pc.b, 0.0f }, 10);
        }
        WinPlatform::SetAdditiveBlending(false);
    }

    // 2b. Distant Living Ambient Silhouettes (gliding sky birds on bright moods / subtle skyline beacons on cyber nights)
    if (m_mood == 0 || m_mood == 4 || m_mood == 5 || m_mood == 8) {
        const Color4 craneCol = (m_mood == 4 || m_mood == 8) ? Color4{ 0.36f, 0.30f, 0.24f, 0.34f }
                                                             : Color4{ 0.14f, 0.20f, 0.20f, 0.36f };
        for (int b = 0; b < 3; ++b) {
            const float spd = 16.0f + (float)b * 4.5f;
            const float bx = std::fmod(globalTime * spd + (float)b * 280.0f - camX * 0.10f + 2400.0f, viewW + 140.0f) - 70.0f;
            const float by = viewH * (0.14f + (float)b * 0.07f) + std::sin(globalTime * 0.9f + (float)b * 2.1f) * 8.0f;
            const float flap = std::sin(globalTime * 5.2f + (float)b * 1.9f) * 3.4f;
            WinPlatform::DrawTriangle(bx - 5.5f, by - flap, bx, by, bx - 1.5f, by + 1.4f, craneCol);
            WinPlatform::DrawTriangle(bx + 5.5f, by - flap, bx, by, bx + 1.5f, by + 1.4f, craneCol);
        }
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
        const Color4 rayCol = (m_mood == 9) ? Color4{ 0.82f, 0.44f, 1.00f, 0.072f }
                            : (m_mood == 8) ? Color4{ 1.00f, 0.86f, 0.44f, 0.095f }
                            : (m_mood == 7) ? Color4{ 0.32f, 0.96f, 0.88f, 0.085f }
                            : (m_mood == 6) ? Color4{ 0.28f, 0.96f, 0.78f, 0.078f }
                            : (m_mood == 5) ? Color4{ 1.00f, 0.78f, 0.84f, 0.080f }
                            : (m_mood == 4) ? Color4{ 1.00f, 0.95f, 0.78f, 0.090f }
                            : (m_mood == 3) ? Color4{ 1.00f, 0.28f, 0.36f, 0.068f }
                            : (m_mood == 2) ? Color4{ 0.38f, 0.78f, 1.00f, 0.058f }
                            : (m_mood == 1) ? Color4{ 1.00f, 0.62f, 0.34f, 0.092f }
                                            : Color4{ 0.88f, 0.98f, 0.92f, 0.082f };
        const float slantX = (m_mood == 7) ? -48.0f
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
            const float spdY = (m_mood == 6 || m_mood == 9) ? -(6.0f + (float)(mi % 5) * 1.4f)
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

    // 3. Two-Layer Smooth Undulating Abyss Cloud Sea / Valley Mist pinned to bottom edge (10-mood tailored)
    {
        const Color4 seaCol = (m_mood == 9) ? Color4{ 0.38f, 0.18f, 0.58f, 0.32f }
                            : (m_mood == 8) ? Color4{ 0.98f, 0.88f, 0.64f, 0.34f }
                            : (m_mood == 7) ? Color4{ 0.72f, 0.92f, 0.98f, 0.32f }
                            : (m_mood == 6) ? Color4{ 0.14f, 0.56f, 0.50f, 0.32f }
                            : (m_mood == 5) ? Color4{ 0.98f, 0.84f, 0.86f, 0.32f }
                            : (m_mood == 4) ? Color4{ 0.98f, 0.96f, 0.90f, 0.38f }
                            : (m_mood == 3) ? Color4{ 0.36f, 0.10f, 0.16f, 0.34f }
                            : (m_mood == 2) ? Color4{ 0.12f, 0.20f, 0.32f, 0.34f }
                            : (m_mood == 1) ? Color4{ 0.86f, 0.48f, 0.34f, 0.30f }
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

    // 3b. Soft Emissive Bloom Layering (Ori / Hyper Light Drifter / Animal Well style two-tier velvety luminance)
    {
        WinPlatform::SetAdditiveBlending(true);
        auto drawVelvetBloom = [&](float sx, float sy, float innerR, float outerR, const Color4& col, float inten) {
            const float dayDim = (!isCyberDark && m_mood != 0) ? 0.58f : 1.0f;
            const float aOut = 0.16f * inten * dayDim;
            const float aIn  = 0.34f * inten * dayDim;
            DrawInkSoftHalo(sx, sy, outerR, { col.r, col.g, col.b, aOut }, { col.r, col.g, col.b, 0.0f }, 14);
            DrawInkSoftHalo(sx, sy, innerR, { std::min(1.0f, col.r + 0.18f), std::min(1.0f, col.g + 0.18f), std::min(1.0f, col.b + 0.18f), aIn },
                            { col.r, col.g, col.b, 0.0f }, 12);
        };
        for (const auto& r : rects) {
            if (!r.active || !r.visible || r.collected || r.rectColor.a <= 0.05f) continue;
            const float sx = r.CenterX() - camX;
            const float sy = r.CenterY() - camY;
            if (sx < -90.0f || sx > viewW + 90.0f || sy < -90.0f || sy > viewH + 90.0f) continue;
            const float ra = r.rectColor.a;
            if (r.typeId == 185 || r.typeId == 70 || r.typeId == 74) {
                const float fl = 0.88f + 0.12f * std::sin(globalTime * 6.2f + (float)r.uid);
                const float lampY = r.y1 + std::min(22.0f, r.Height() * 0.26f) - camY;
                drawVelvetBloom(sx, lampY, 16.0f * fl, 44.0f * fl, { 1.00f, 0.64f, 0.22f, 1.0f }, fl * ra);
            } else if (r.kind == RectKind::ExitDoor) {
                const float pl = 0.90f + 0.10f * std::sin(globalTime * 3.6f);
                drawVelvetBloom(sx, sy, 28.0f * pl, 74.0f * pl, { 1.00f, 0.44f, 0.18f, 1.0f }, pl * ra);
            } else if (r.typeId == 911) {
                static const Color4 kPCols[4] = {
                    { 0.16f, 0.96f, 1.00f, 1.0f }, { 1.00f, 0.24f, 0.72f, 1.0f },
                    { 1.00f, 0.84f, 0.24f, 1.0f }, { 0.22f, 1.00f, 0.56f, 1.0f }
                };
                const int pid = std::max(0, std::min(3, (int)std::round(r.param1)));
                drawVelvetBloom(sx, sy, 22.0f, 56.0f, kPCols[pid], ra);
            } else if (r.typeId == InkTid::kCheckpoint && r.buttonPressed) {
                drawVelvetBloom(sx, r.y1 + 10.0f - camY, 18.0f, 48.0f, { 1.00f, 0.86f, 0.34f, 1.0f }, ra);
            } else if (r.typeId == InkTid::kDashCrystal) {
                drawVelvetBloom(sx, sy, 14.0f, 36.0f, kSafeJade, 0.85f * ra);
            }
        }
        WinPlatform::SetAdditiveBlending(false);
    }

    // 4. Organic Out-of-Focus 1.24x Foreground Parallax Framing (strictly extreme edges)
    DrawForegroundParallax(camX, camY, viewW, viewH, globalTime);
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
        const float grainA = (m_mood == 4 || m_mood == 7 || m_mood == 8) ? 0.030f : 0.038f;
        const Color4 gCol{ 1.0f, 1.0f, 1.0f, grainA };
        for (float gy = 0.0f; gy < viewH; gy += 256.0f) {
            for (float gx = 0.0f; gx < viewW; gx += 256.0f) {
                WinPlatform::DrawTexturedQuad(m_grainTex, gx, gy, 256.0f, 256.0f, 0.0f, 0.0f, 1.0f, 1.0f, gCol);
            }
        }
    }

    // 2. Soft restrained cinematic lens corner vignette (never darkens playable center or HUD legibility)
    const bool brightMood = (m_mood == 0 || m_mood == 4 || m_mood == 5 || m_mood == 7 || m_mood == 8);
    const Color4 vDark = brightMood ? Color4{ 0.14f, 0.15f, 0.18f, 0.13f }
                                    : Color4{ 0.01f, 0.015f, 0.03f, 0.22f };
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
    const Color4 fgInk = (m_mood == 9) ? Color4{ 0.10f, 0.06f, 0.20f, 0.72f }
                       : (m_mood == 8) ? Color4{ 0.94f, 0.84f, 0.62f, 0.34f }
                       : (m_mood == 7) ? Color4{ 0.22f, 0.38f, 0.52f, 0.52f }
                       : (m_mood == 4) ? Color4{ 0.96f, 0.94f, 0.88f, 0.38f }
                       : (m_mood == 5) ? Color4{ 0.24f, 0.14f, 0.18f, 0.62f }
                       : (m_mood == 6) ? Color4{ 0.05f, 0.20f, 0.20f, 0.68f }
                       : (m_mood == 3) ? Color4{ 0.045f, 0.018f, 0.026f, 0.86f }
                       : (m_mood == 2) ? Color4{ 0.022f, 0.032f, 0.052f, 0.86f }
                       : (m_mood == 1) ? Color4{ 0.08f, 0.045f, 0.055f, 0.80f }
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

void InkEngineRenderer::DrawEntity(const GameRect& r,
                                   float camX, float camY, float viewW, float viewH,
                                   float globalTime, float alpha, bool debugOverlay) const {
    if (!r.visible || r.collected) return;
    if (IsStaticCliffRect(r)) {
        if (debugOverlay) {
            DrawWireBox(r.x1 - camX, r.y1 - camY, r.Width(), r.Height(), { 0.2f, 1.0f, 0.4f, 0.45f });
        }
        return;
    }

    const float a = r.rectColor.a;
    if (a <= 0.002f) {
        if (debugOverlay) {
            Color4 box = (r.kind == RectKind::Hazard) ? Color4{ 1.0f, 0.2f, 0.2f, 0.6f }
                                                      : Color4{ 0.4f, 0.6f, 1.0f, 0.25f };
            DrawWireBox(r.x1 - camX, r.y1 - camY, r.Width(), r.Height(), box);
        }
        return;
    }

    // Smooth interpolation for moving/orbiting entities on high-refresh monitors
    const float rawCamX = camX;
    const float rawCamY = camY;
    if (alpha < 0.999f && (!r.isFreeSize || r.mech == MechType::Ufo) && r.mech != MechType::PendulumAxe) {
        float dx = r.x1 - r.renderPrevX1;
        float dy = r.y1 - r.renderPrevY1;
        if (std::fabs(dx) < 80.0f && std::fabs(dy) < 80.0f) {
            camX -= (alpha - 1.0f) * dx;
            camY -= (alpha - 1.0f) * dy;
        }
    }

    const float sx = r.x1 - camX;
    const float sy = r.y1 - camY;
    const float w = r.Width();
    const float h = r.Height();
    const float cx = sx + w * 0.5f;
    const float cy = sy + h * 0.5f;
    const float extraH = ((r.mech == MechType::Water || r.mech == MechType::Sand) && r.param1 > 0.0f) ? r.param1 : 0.0f;
    if (sx + w < -160.0f || sx > viewW + 160.0f || sy + h + extraH < -160.0f || sy > viewH + 160.0f) {
        return;
    }

    // 1. Exit Door -> Refined Vermilion Moon-Gate / Torii Sanctuary Portal (gold trim + swaying calligraphy streamers + warm aura)
    if (r.kind == RectKind::ExitDoor) {
        const float trigBoost = r.doorTriggered ? (1.0f + std::min(1.0f, r.doorAnimFrame / 18.0f) * 0.5f) : 1.0f;
        const float spinSpeed = r.doorTriggered ? 180.0f : 42.0f;
        const float pulse = 0.90f + 0.10f * std::sin(globalTime * 3.8f);
        const Color4 vermilion{ 0.90f, 0.16f, 0.12f, a };
        const Color4 vermDark{ 0.54f, 0.08f, 0.07f, a };
        const Color4 darkBeam{ 0.10f, 0.09f, 0.10f, 0.96f * a };
        const Color4 gold{ 0.98f, 0.82f, 0.34f, 0.94f * a };

        // Radiant sanctuary aura behind gate
        DrawInkSoftHalo(cx, cy, std::max(w, h) * 0.85f * trigBoost,
                        { 0.98f, 0.42f, 0.18f, 0.26f * pulse * a }, { 0.96f, 0.20f, 0.14f, 0.0f }, 16);

        // Glowing vermilion-gold inner portal vortex
        WinPlatform::DrawGradientQuad(sx + 4.0f, sy + 6.0f, std::max(8.0f, w - 8.0f), std::max(10.0f, h - 8.0f),
                                      { 1.00f, 0.92f, 0.72f, 0.84f * a }, { 0.96f, 0.48f, 0.24f, 0.72f * a });
        WinPlatform::DrawRotatedQuad(cx, cy + 2.0f, w * 0.74f * trigBoost, w * 0.74f * trigBoost,
                                     globalTime * spinSpeed, { 0.92f, 0.22f, 0.14f, 0.42f * a });
        WinPlatform::DrawRotatedQuad(cx, cy + 2.0f, w * 0.50f * trigBoost, w * 0.50f * trigBoost,
                                     -globalTime * spinSpeed * 1.4f + 45.0f, gold);
        WinPlatform::DrawRotatedQuad(cx, cy + 2.0f, w * 0.26f, w * 0.26f,
                                     globalTime * spinSpeed * 2.0f, { 1.00f, 0.98f, 0.92f, 0.96f * a });

        // Twin beveled lacquer-vermilion pillars with antique gold-leaf collar rings
        const float pilW = std::max(5.5f, w * 0.16f);
        WinPlatform::DrawGradientQuadH(sx + 1.0f, sy + 3.0f, pilW, h - 3.0f, vermilion, vermDark);
        WinPlatform::DrawGradientQuadH(sx + w - pilW - 1.0f, sy + 3.0f, pilW, h - 3.0f, vermilion, vermDark);
        WinPlatform::DrawQuad(sx + 0.6f, sy + 14.0f, pilW + 0.8f, 2.2f, gold);
        WinPlatform::DrawQuad(sx + w - pilW - 1.4f, sy + 14.0f, pilW + 0.8f, 2.2f, gold);
        WinPlatform::DrawQuad(sx - 1.5f, sy + h - 5.5f, pilW + 5.0f, 5.5f, darkBeam);
        WinPlatform::DrawQuad(sx + w - pilW - 3.5f, sy + h - 5.5f, pilW + 5.0f, 5.5f, darkBeam);
        WinPlatform::DrawQuad(sx - 5.0f, sy + h - 2.0f, w + 10.0f, 2.8f, darkBeam);

        // Stepped double Torii crossbeams with upturned carved corner eaves
        WinPlatform::DrawQuad(sx - w * 0.12f, sy + 1.0f, w * 1.24f, 5.5f, vermilion);
        WinPlatform::DrawQuad(sx - w * 0.18f, sy - 2.5f, w * 1.36f, 4.0f, darkBeam);
        WinPlatform::DrawTriangle(sx - w * 0.18f, sy - 2.5f, sx - w * 0.28f, sy - 6.0f, sx - w * 0.14f, sy + 1.5f, darkBeam);
        WinPlatform::DrawTriangle(sx + w * 1.18f, sy - 2.5f, sx + w * 1.28f, sy - 6.0f, sx + w * 1.14f, sy + 1.5f, darkBeam);
        WinPlatform::DrawQuad(sx - w * 0.08f, sy + 10.5f, w * 1.16f, 3.6f, vermilion);
        WinPlatform::DrawQuad(cx - 4.5f, sy + 0.8f, 9.0f, 12.0f, darkBeam);
        WinPlatform::DrawQuad(cx - 2.6f, sy + 2.6f, 5.2f, 8.2f, gold);

        // Swaying twin calligraphy talisman banners hung beneath outer eaves
        const float banSway = std::sin(globalTime * 2.8f + (float)r.uid) * 2.6f;
        for (int side = -1; side <= 1; side += 2) {
            const float bx = (side < 0) ? (sx - w * 0.12f) : (sx + w * 1.12f);
            const float by = sy + 6.5f;
            WinPlatform::DrawPolyQuad(bx - 1.8f, by, gold, bx + 1.8f, by, gold,
                                      bx + 1.8f + banSway, by + 13.5f, vermilion,
                                      bx - 1.8f + banSway, by + 13.5f, vermilion);
        }
        // Rising golden sanctuary ember sparks
        for (int k = 0; k < 3; ++k) {
            const float u = std::fmod(globalTime * 0.65f + (float)k * 0.33f, 1.0f);
            const float ex = cx + std::sin(globalTime * 3.0f + (float)k * 2.1f) * (w * 0.28f);
            const float ey = sy + h - 6.0f - u * (h * 0.85f);
            WinPlatform::DrawQuad(ex - 1.0f, ey - 1.0f, 2.0f, 2.0f, { 1.0f, 0.92f, 0.48f, (1.0f - u) * 0.88f * a });
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.2f, 1.0f, 0.4f, 0.55f });
        return;
    }

    // 2. Collectible -> Crisp Dark-Outlined Gold-Rimmed Cinnabar Seal Pearl (readable on both bright & dark moods)
    if (r.kind == RectKind::Collectible) {
        float bob = std::sin(globalTime * 4.0f + (float)r.uid) * 2.5f;
        float py = cy + bob;
        float pulse = 1.0f + 0.08f * std::sin(globalTime * 5.2f + (float)r.uid);
        DrawInkSoftHalo(cx, py, 16.5f * pulse, { 1.00f, 0.72f, 0.24f, 0.34f * a }, { 0.96f, 0.38f, 0.12f, 0.0f }, 14);
        DrawInkCircleApprox(cx, py, 13.0f * pulse, { 0.08f, 0.07f, 0.09f, 0.96f * a });
        WinPlatform::DrawRotatedQuad(cx, py, 11.4f * pulse, 11.4f * pulse, 45.0f, { 0.98f, 0.82f, 0.30f, 0.96f * a });
        DrawInkCircleApprox(cx, py, 8.6f, { 0.92f, 0.18f, 0.14f, 0.98f * a });
        DrawInkCircleApprox(cx - 1.5f, py - 1.5f, 3.0f, { 1.00f, 0.94f, 0.62f, 0.98f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.95f, 0.80f, 0.20f, 0.65f });
        return;
    }

    // 3. Secret Item -> Jade-Gold Talisman Orb
    if (r.kind == RectKind::SecretItem) {
        float bob = std::sin(globalTime * 3.6f + (float)r.uid) * 3.0f;
        float py = cy + bob;
        WinPlatform::DrawRotatedQuad(cx, py, 22.0f, 22.0f, globalTime * 55.0f, { 0.34f, 0.70f, 0.62f, 0.42f * a });
        WinPlatform::DrawRotatedQuad(cx, py, 16.0f, 16.0f, 45.0f - globalTime * 42.0f, { 0.95f, 0.78f, 0.30f, 0.56f * a });
        DrawInkCircleApprox(cx, py, 10.0f, { 0.98f, 0.92f, 0.42f, 0.96f * a });
        WinPlatform::DrawQuad(cx - 2.4f, py - 2.4f, 4.8f, 4.8f, { 0.88f, 0.18f, 0.12f, 0.96f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.95f, 0.80f, 0.20f, 0.65f });
        return;
    }

    // 4a. Patrolling Ink Oni Warrior (巡山墨鬼, tid=901 — clean armored silhouette + unified Crimson-Red lethal blade/visor)
    if (r.typeId == 901) {
        const float dir = r.flipX ? -1.0f : 1.0f;
        const float stride = std::sin(globalTime * 11.0f + (float)r.uid) * 4.2f;
        const float bob = std::fabs(std::sin(globalTime * 11.0f + (float)r.uid)) * 1.4f;
        const float footY = sy + h;
        const float by = footY - 12.0f - bob;
        const Color4 armorInk{ 0.06f, 0.065f, 0.08f, 0.98f * a };
        const Color4 steelHi{ 0.32f, 0.36f, 0.42f, 0.92f * a };
        const Color4 lethalR{ kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.98f * a };

        DrawInkSoftHalo(cx, by - 2.0f, 18.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.18f * a }, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.0f }, 12);
        // Articulated dark boots
        WinPlatform::DrawRotatedQuad(cx - 3.0f - stride, footY - 4.2f, 3.6f, 8.4f, -stride * 5.0f, armorInk);
        WinPlatform::DrawRotatedQuad(cx + 3.0f + stride, footY - 4.2f, 3.6f, 8.4f, stride * 5.0f, armorInk);
        // Fluttering crimson waist sash
        const float sashSway = std::sin(globalTime * 8.0f + (float)r.uid) * 2.4f;
        WinPlatform::DrawTriangle(cx - dir * 3.0f, by + 2.0f,
                                  cx - dir * 13.5f, by + 7.5f + sashSway,
                                  cx - dir * 9.0f, by + 0.8f + sashSway * 0.6f, lethalR);
        // Sculpted dark iron cuirass + waist belt + layered shoulder pauldrons
        WinPlatform::DrawPolyQuad(cx - 6.8f, by - 5.2f, armorInk, cx + 6.8f, by - 5.2f, armorInk,
                                  cx + 8.4f, by + 5.2f, armorInk, cx - 8.4f, by + 5.2f, armorInk);
        WinPlatform::DrawQuad(cx - 6.6f, by + 1.2f, 13.2f, 2.0f, lethalR);
        WinPlatform::DrawRotatedQuad(cx - dir * 7.6f, by - 4.0f, 7.2f, 3.4f, -dir * 26.0f, steelHi);
        WinPlatform::DrawRotatedQuad(cx + dir * 7.0f, by - 4.0f, 6.8f, 3.2f, dir * 24.0f, steelHi);
        // Horned kabuto helmet + sharp unified Crimson-Red eye-visor
        DrawInkCircleApprox(cx, by - 9.8f, 11.2f, armorInk);
        WinPlatform::DrawTriangle(cx - 4.4f, by - 12.2f, cx - 1.4f, by - 14.0f, cx - 8.2f, by - 21.0f, steelHi);
        WinPlatform::DrawTriangle(cx + 1.4f, by - 14.0f, cx + 4.4f, by - 12.2f, cx + 8.2f, by - 21.0f, steelHi);
        WinPlatform::DrawRotatedQuad(cx + dir * 2.6f, by - 9.6f, 5.2f, 2.0f, dir * -12.0f, lethalR);
        WinPlatform::DrawRotatedQuad(cx + dir * 2.8f, by - 9.6f, 2.6f, 0.9f, dir * -12.0f, { 1.0f, 0.92f, 0.84f, 0.98f * a });
        // Naginata polearm with dark steel shaft & unified Crimson-Red razor tip
        const float nTilt = dir * 16.0f + std::sin(globalTime * 5.5f + (float)r.uid) * 2.5f;
        const float shaftX = cx + dir * 9.0f;
        const float shaftY = by - 2.0f;
        WinPlatform::DrawRotatedQuad(shaftX, shaftY, 22.0f, 2.2f, -dir * 8.0f + nTilt * 0.2f, armorInk);
        WinPlatform::DrawTriangle(shaftX + dir * 8.5f, shaftY - 3.0f,
                                  shaftX + dir * 8.5f, shaftY + 2.4f,
                                  shaftX + dir * 20.0f, shaftY - 1.8f, lethalR);
        WinPlatform::DrawTriangle(shaftX + dir * 11.0f, shaftY - 1.5f,
                                  shaftX + dir * 11.0f, shaftY + 0.5f,
                                  shaftX + dir * 18.8f, shaftY - 1.6f, { 1.0f, 0.94f, 0.86f, 0.95f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.2f, 0.2f, 0.6f });
        return;
    }

    // 4b. Hovering Talisman Spirit (符妖, tid=902 — fires PARRYABLE Electric-Blue ink orbs!)
    if (r.typeId == 902) {
        const float bob = std::sin(globalTime * 3.8f + (float)r.uid) * 3.2f;
        const float wy = cy + bob;
        const bool telegraph = (r.mechTimer < 0.55f);
        const float pulse = telegraph ? (1.16f + 0.20f * std::sin(globalTime * 28.0f)) : (1.0f + 0.08f * std::sin(globalTime * 4.5f));
        const Color4 pBlue{ kParryBlue.r, kParryBlue.g, kParryBlue.b, a };
        DrawInkSoftHalo(cx, wy, 20.0f * pulse,
                        telegraph ? Color4{ pBlue.r, pBlue.g, pBlue.b, 0.48f * a } : Color4{ pBlue.r, pBlue.g, pBlue.b, 0.24f * a },
                        { pBlue.r, pBlue.g, pBlue.b, 0.0f }, 14);
        // Clean obsidian shrine mask core + Electric-Blue summoning eye (telegraphs parryable blue shot)
        DrawInkCircleApprox(cx, wy, 15.2f, { 0.06f, 0.07f, 0.10f, 0.98f * a });
        WinPlatform::DrawRotatedQuad(cx, wy, 10.6f, 10.6f, 45.0f, { 0.18f, 0.22f, 0.28f, 0.94f * a });
        DrawInkCircleApprox(cx, wy, telegraph ? 7.6f : 5.2f, telegraph ? Color4{ 0.92f, 0.99f, 1.0f, 0.99f * a } : pBlue);
        // 3 orbiting paper talisman slips framed in crisp ink with blue parry telegraph rim
        for (int k = 0; k < 3; ++k) {
            const float ang = globalTime * (telegraph ? 4.4f : 2.1f) + (float)k * (2.0f * kInkPi / 3.0f);
            const float tx = cx + std::cos(ang) * 18.0f;
            const float ty = wy + std::sin(ang) * 11.5f;
            const float tilt = std::sin(ang) * 14.0f;
            WinPlatform::DrawRotatedQuad(tx, ty, 8.0f, 14.2f, tilt, telegraph ? pBlue : Color4{ 0.08f, 0.09f, 0.12f, 0.94f * a });
            WinPlatform::DrawRotatedQuad(tx, ty, 5.4f, 11.4f, tilt, { 0.96f, 0.92f, 0.80f, 0.98f * a });
            WinPlatform::DrawRotatedQuad(tx, ty, 2.6f, 6.0f, tilt, pBlue);
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.2f, 0.2f, 0.6f });
        return;
    }

    // 4c. Awakening Ink Crow (追影墨鸦, MechType::ChasingEnemy / tid=195 — unified Crimson-Red lethal predator)
    if (r.mech == MechType::ChasingEnemy) {
        const Color4 crowInk{ 0.05f, 0.06f, 0.08f, 0.98f * a };
        const Color4 wingEdge{ 0.20f, 0.22f, 0.26f, 0.90f * a };
        const Color4 eyeRed{ kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.99f * a };
        if (!r.chasingAwake) {
            const float bob = std::sin(globalTime * 2.2f + (float)r.uid) * 1.1f;
            DrawInkSoftHalo(cx, cy + bob, 14.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.14f * a }, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.0f }, 12);
            WinPlatform::DrawPolyQuad(cx - 8.5f, cy - 3.0f + bob, crowInk, cx + 8.5f, cy - 3.0f + bob, crowInk,
                                      cx + 10.5f, cy + 12.0f + bob, crowInk, cx - 10.5f, cy + 12.0f + bob, crowInk);
            DrawInkCircleApprox(cx, cy - 6.5f + bob, 10.2f, crowInk);
            WinPlatform::DrawTriangle(cx - 3.0f, cy + 10.0f + bob, cx + 3.0f, cy + 10.0f + bob, cx, cy + 17.0f + bob, wingEdge);
            WinPlatform::DrawQuad(cx - 3.8f, cy - 7.5f + bob, 2.8f, 1.5f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.78f * a });
            WinPlatform::DrawQuad(cx + 1.0f, cy - 7.5f + bob, 2.8f, 1.5f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.78f * a });
        } else {
            const float deg = r.curAimAngle * kInkRadToDeg;
            const float fx = std::cos(r.curAimAngle);
            const float fy = std::sin(r.curAimAngle);
            const float rx = -fy;
            const float ry = fx;
            const float flap = std::sin(globalTime * 22.0f + (float)r.uid) * 9.5f;
            DrawInkSoftHalo(cx, cy, 22.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.28f * a }, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.0f }, 14);
            WinPlatform::DrawTriangle(cx - fx * 3.0f, cy - fy * 3.0f,
                                      cx - fx * 11.0f - rx * (21.0f + flap * 0.4f), cy - fy * 11.0f - ry * (21.0f + flap * 0.4f),
                                      cx - fx * 16.0f - rx * (8.0f + flap * 0.25f),  cy - fy * 16.0f - ry * (8.0f + flap * 0.25f), crowInk);
            WinPlatform::DrawTriangle(cx - fx * 3.0f, cy - fy * 3.0f,
                                      cx - fx * 11.0f + rx * (21.0f + flap * 0.4f), cy - fy * 11.0f + ry * (21.0f + flap * 0.4f),
                                      cx - fx * 16.0f + rx * (8.0f + flap * 0.25f),  cy - fy * 16.0f + ry * (8.0f + flap * 0.25f), crowInk);
            // Unified Crimson-Red lethal wingtips (no misleading cyan!)
            WinPlatform::DrawTriangle(cx - fx * 10.0f - rx * (21.5f + flap * 0.4f), cy - fy * 10.0f - ry * (21.5f + flap * 0.4f),
                                      cx - fx * 15.0f - rx * (14.5f + flap * 0.30f), cy - fy * 15.0f - ry * (14.5f + flap * 0.30f),
                                      cx - fx * 8.0f  - rx * (13.0f + flap * 0.28f), cy - fy * 8.0f  - ry * (13.0f + flap * 0.28f),
                                      eyeRed);
            WinPlatform::DrawTriangle(cx - fx * 10.0f + rx * (21.5f + flap * 0.4f), cy - fy * 10.0f + ry * (21.5f + flap * 0.4f),
                                      cx - fx * 15.0f + rx * (14.5f + flap * 0.30f), cy - fy * 15.0f + ry * (14.5f + flap * 0.30f),
                                      cx - fx * 8.0f  + rx * (13.0f + flap * 0.28f), cy - fy * 8.0f  + ry * (13.0f + flap * 0.28f),
                                      eyeRed);
            WinPlatform::DrawTriangle(cx - fx * 7.0f - rx * 4.5f, cy - fy * 7.0f - ry * 4.5f,
                                      cx - fx * 7.0f + rx * 4.5f, cy - fy * 7.0f + ry * 4.5f,
                                      cx - fx * 20.0f, cy - fy * 20.0f, wingEdge);
            WinPlatform::DrawRotatedQuad(cx, cy, 17.0f, 9.5f, deg, crowInk);
            WinPlatform::DrawTriangle(cx + fx * 6.0f - rx * 4.0f, cy + fy * 6.0f - ry * 4.0f,
                                      cx + fx * 6.0f + rx * 4.0f, cy + fy * 6.0f + ry * 4.0f,
                                      cx + fx * 17.5f, cy + fy * 17.5f, eyeRed);
            WinPlatform::DrawRotatedQuad(cx + fx * 4.5f - rx * 2.5f, cy + fy * 4.5f - ry * 2.5f, 4.4f, 2.2f, deg + 18.0f, eyeRed);
            WinPlatform::DrawRotatedQuad(cx + fx * 4.5f + rx * 2.5f, cy + fy * 4.5f + ry * 2.5f, 4.4f, 2.2f, deg - 18.0f, eyeRed);
            WinPlatform::DrawRotatedQuad(cx + fx * 5.0f - rx * 2.5f, cy + fy * 5.0f - ry * 2.5f, 2.0f, 1.0f, deg + 18.0f, { 1.0f, 0.94f, 0.68f, 0.98f * a });
            WinPlatform::DrawRotatedQuad(cx + fx * 5.0f + rx * 2.5f, cy + fy * 5.0f + ry * 2.5f, 2.0f, 1.0f, deg - 18.0f, { 1.0f, 0.94f, 0.68f, 0.98f * a });
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.2f, 0.2f, 0.6f });
        return;
    }

    // 4d. Killable Ink Shadow Wisps (tid=173) & Flying Moth variant when moving/orbiting
    if (r.typeId == 173 || r.mech == MechType::Monster) {
        const float rad = r.isCircularHazard ? r.hazardRadius : std::max(10.0f, std::min(w, h) * 0.45f);
        const float bob = std::sin(globalTime * 4.2f + (float)r.uid) * 3.0f;
        const float wy = cy + bob;
        const float sway = std::sin(globalTime * 6.5f + (float)r.uid * 1.3f) * 3.2f;
        const bool isMoving = (r.moveDurationX > 0.01f || r.moveDurationY > 0.01f || std::fabs(r.orbitSpeed) > 0.001f);
        DrawInkSoftHalo(cx, wy, rad * 1.55f, { 0.86f, 0.14f, 0.11f, 0.28f * a }, { 0.86f, 0.14f, 0.11f, 0.0f }, 16);
        if (isMoving) {
            const float flap = std::sin(globalTime * 18.0f + (float)r.uid) * 6.0f;
            const Color4 wingInk{ 0.07f, 0.06f, 0.08f, 0.88f * a };
            const Color4 wingTip{ 0.26f, 0.12f, 0.14f, 0.54f * a };
            WinPlatform::DrawTriangle(cx - 4.0f, wy - 2.0f, wingInk,
                                      cx - rad * 1.65f, wy - rad * 0.95f + flap, wingTip,
                                      cx - rad * 1.25f, wy + rad * 0.55f + flap * 0.5f, wingInk);
            WinPlatform::DrawTriangle(cx + 4.0f, wy - 2.0f, wingInk,
                                      cx + rad * 1.65f, wy - rad * 0.95f + flap, wingTip,
                                      cx + rad * 1.25f, wy + rad * 0.55f + flap * 0.5f, wingInk);
        }
        const Color4 tailBase{ 0.06f, 0.06f, 0.08f, 0.94f * a };
        const Color4 tailTip{ 0.18f, 0.12f, 0.14f, 0.35f * a };
        WinPlatform::DrawTriangle(cx - rad * 0.68f, wy + rad * 0.10f, tailBase,
                                  cx - rad * 0.12f, wy + rad * 0.26f, tailBase,
                                  cx - rad * 0.56f + sway * 0.85f, wy + rad * 1.24f, tailTip);
        WinPlatform::DrawTriangle(cx - rad * 0.28f, wy + rad * 0.22f, tailBase,
                                  cx + rad * 0.28f, wy + rad * 0.22f, tailBase,
                                  cx + sway, wy + rad * 1.48f, tailTip);
        WinPlatform::DrawTriangle(cx + rad * 0.12f, wy + rad * 0.26f, tailBase,
                                  cx + rad * 0.68f, wy + rad * 0.10f, tailBase,
                                  cx + rad * 0.56f + sway * 0.75f, wy + rad * 1.18f, tailTip);
        const Color4 maskInk{ 0.055f, 0.06f, 0.075f, 0.98f * a };
        WinPlatform::DrawTriangle(cx - rad * 0.72f, wy - rad * 0.32f, maskInk,
                                  cx - rad * 0.22f, wy - rad * 0.52f, maskInk,
                                  cx - rad * 0.92f, wy - rad * 1.18f, maskInk);
        WinPlatform::DrawTriangle(cx + rad * 0.22f, wy - rad * 0.52f, maskInk,
                                  cx + rad * 0.72f, wy - rad * 0.32f, maskInk,
                                  cx + rad * 0.92f, wy - rad * 1.18f, maskInk);
        DrawInkCircleApprox(cx, wy - 1.5f, rad * 1.15f, maskInk);
        WinPlatform::DrawRotatedQuad(cx, wy - rad * 0.42f, rad * 0.72f, 2.0f, 0.0f, { 0.88f, 0.86f, 0.80f, 0.42f * a });
        WinPlatform::DrawTriangle(cx - 2.6f, wy - rad * 0.42f, cx + 2.6f, wy - rad * 0.42f, cx, wy - rad * 0.12f,
                                  { 0.88f, 0.86f, 0.80f, 0.42f * a });
        const Color4 eyeGlow{ 0.98f, 0.20f, 0.11f, 0.99f * a };
        const Color4 eyeCore{ 1.0f, 0.92f, 0.56f, 0.98f * a };
        WinPlatform::DrawRotatedQuad(cx - 4.0f, wy - 2.0f, 5.4f, 2.6f, 16.0f, eyeGlow);
        WinPlatform::DrawRotatedQuad(cx + 4.0f, wy - 2.0f, 5.4f, 2.6f, -16.0f, eyeGlow);
        WinPlatform::DrawRotatedQuad(cx - 4.0f, wy - 2.0f, 2.8f, 1.1f, 16.0f, eyeCore);
        WinPlatform::DrawRotatedQuad(cx + 4.0f, wy - 2.0f, 2.8f, 1.1f, -16.0f, eyeCore);
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.2f, 0.2f, 0.6f });
        return;
    }

    // 4e. Temple Crescent Halberd Pendulum (古刹月刃摆锤, tid=182)
    if (r.mech == MechType::PendulumAxe) {
        const float px = r.pendulumPivotX - camX;
        const float py = r.pendulumPivotY - camY;
        const float dx = cx - px;
        const float dy = cy - py;
        const float len = std::hypot(dx, dy);
        const float angDeg = std::atan2(dy, dx) * kInkRadToDeg;
        const Color4 chainInk{ 0.08f, 0.09f, 0.09f, 0.94f * a };
        WinPlatform::DrawRotatedQuad((px + cx) * 0.5f, (py + cy) * 0.5f, len, 2.6f, angDeg, chainInk);
        const int links = std::max(3, (int)(len / 14.0f));
        for (int k = 1; k < links; ++k) {
            float u = (float)k / (float)links;
            DrawInkCircleApprox(px + dx * u, py + dy * u, 4.4f, { 0.22f, 0.24f, 0.24f, 0.90f * a });
        }
        DrawInkCircleApprox(px, py, 9.0f, chainInk);
        DrawInkCircleApprox(px, py, 4.2f, { 0.88f, 0.18f, 0.12f, 0.92f * a });
        const float rad = std::atan2(dy, dx);
        const float fx = std::cos(rad), fy = std::sin(rad);
        const float rx = -fy, ry = fx;
        DrawInkSoftHalo(cx, cy, 26.0f, { 0.90f, 0.16f, 0.11f, 0.24f * a }, { 0.90f, 0.16f, 0.11f, 0.0f }, 16);
        WinPlatform::DrawTriangle(cx - fx * 6.0f, cy - fy * 6.0f,
                                  cx + fx * 10.0f - rx * 26.0f, cy + fy * 10.0f - ry * 26.0f,
                                  cx + fx * 15.0f + rx * 26.0f, cy + fy * 15.0f + ry * 26.0f, chainInk);
        WinPlatform::DrawTriangle(cx + fx * 1.0f - rx * 24.0f, cy + fy * 1.0f - ry * 24.0f,
                                  cx + fx * 14.0f - rx * 18.0f, cy + fy * 14.0f - ry * 18.0f,
                                  cx + fx * 10.0f - rx * 29.0f, cy + fy * 10.0f - ry * 29.0f, { 0.95f, 0.18f, 0.11f, 0.98f * a });
        WinPlatform::DrawTriangle(cx + fx * 1.0f + rx * 24.0f, cy + fy * 1.0f + ry * 24.0f,
                                  cx + fx * 14.0f + rx * 18.0f, cy + fy * 14.0f + ry * 18.0f,
                                  cx + fx * 10.0f + rx * 29.0f, cy + fy * 10.0f + ry * 29.0f, { 0.95f, 0.18f, 0.11f, 0.98f * a });
        DrawInkCircleApprox(cx, cy, 8.5f, { 0.92f, 0.18f, 0.12f, 0.95f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.2f, 0.2f, 0.6f });
        return;
    }

    // 4e-2. Cyber-Ink Precision Parkour, Puzzle, Gravity & Escape Tide Mechanisms (914..947)
    if ((r.typeId >= InkTid::kPogoSaw && r.typeId <= InkTid::kFlipPlatform) ||
        (r.typeId >= InkTid::kPrismMirror && r.typeId <= InkTid::kInkTide)) {
        DrawInkParkourEntity(r, sx, sy, w, h, cx, cy, rawCamX, rawCamY, globalTime, a, debugOverlay);
        return;
    }

    // 4f. Circular Hazards / Saws / Traps -> Rotating Cinnabar-Ink Lotus Saw (soft radial halo)
    if (r.isCircularHazard || r.mech == MechType::Trap) {
        float rad = r.isCircularHazard ? r.hazardRadius : (std::max(10.0f, std::min(w, h) * 0.46f));
        float spin = globalTime * ((r.mech == MechType::Trap) ? 40.0f : 200.0f);
        DrawInkSoftHalo(cx, cy, rad * 1.45f, { 0.90f, 0.18f, 0.12f, 0.26f * a }, { 0.90f, 0.18f, 0.12f, 0.0f }, 16);
        const Color4 bladeInk{ 0.075f, 0.08f, 0.08f, 0.94f * a };
        const Color4 bladeTip{ 0.94f, 0.17f, 0.11f, 0.98f * a };
        for (int b = 0; b < 6; ++b) {
            float angDeg = spin + (float)b * 60.0f;
            float angRad = angDeg * kInkDegToRad;
            float fx = std::cos(angRad), fy = std::sin(angRad);
            float tx = -fy, ty = fx;
            float rBase = rad * 0.44f;
            float rMid  = rad * 0.80f;
            float rTip  = rad * 1.18f;
            float b0x = cx + fx * rBase - tx * rad * 0.24f, b0y = cy + fy * rBase - ty * rad * 0.24f;
            float b1x = cx + fx * rBase + tx * rad * 0.14f, b1y = cy + fy * rBase + ty * rad * 0.14f;
            float apx = cx + fx * rTip  + tx * rad * 0.34f, apy = cy + fy * rTip  + ty * rad * 0.34f;
            WinPlatform::DrawTriangle(b0x, b0y, b1x, b1y, apx, apy, bladeInk);
            float m0x = cx + fx * rMid - tx * rad * 0.05f, m0y = cy + fy * rMid - ty * rad * 0.05f;
            float m1x = cx + fx * rMid + tx * rad * 0.18f, m1y = cy + fy * rMid + ty * rad * 0.18f;
            WinPlatform::DrawTriangle(m0x, m0y, m1x, m1y, apx, apy, bladeTip);
        }
        DrawInkCircleApprox(cx, cy, rad * 1.12f, { 0.09f, 0.09f, 0.085f, 0.96f * a });
        DrawInkCircleApprox(cx, cy, rad * 0.56f, { 0.92f, 0.18f, 0.12f, 0.96f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.2f, 0.2f, 0.6f });
        return;
    }

    // 4g. Cyber-Ink Stage Mechanisms (905..913 & Conveyor 116) — placed BEFORE generic Hazard/Portal branches!
    if (r.typeId == 907 || r.typeId == 910 || r.typeId == 911 || r.typeId == 912 ||
        r.typeId == 928 || r.typeId == 929 || r.typeId == 930 ||
        r.typeId == 931 || r.typeId == 932 || r.typeId == 933) {
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.1f, 0.96f, 1.0f, 0.55f });
        return;
    }
    if (r.typeId == 905) {
        // Cyber-Ink Floor Pressure Switch (unified Amber-Gold idle -> Electric Cyan active)
        const Color4 glow = r.buttonPressed ? Color4{ kParryBlue.r, kParryBlue.g, kParryBlue.b, 0.98f * a }
                                            : Color4{ kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.98f * a };
        const float press = r.buttonPressed ? 4.0f : 0.0f;
        WinPlatform::DrawQuad(sx - 2.0f, sy + h - 5.0f, w + 4.0f, 5.0f, { 0.08f, 0.11f, 0.15f, 0.98f * a });
        WinPlatform::DrawQuad(sx + 2.0f, sy + press, std::max(4.0f, w - 4.0f), std::max(3.0f, h - press - 4.0f), glow);
        WinPlatform::DrawQuad(sx + 5.0f, sy + press + 1.2f, std::max(2.0f, w - 10.0f), 1.8f, { 1.0f, 0.98f, 0.94f, 0.85f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, glow);
        return;
    }
    if (r.typeId == 906) {
        // Cyber-Ink Switch Gate (unified Crimson-Red solid barrier -> Electric Cyan open frame)
        const Color4 barCol = r.isSolid ? Color4{ kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.92f * a }
                                        : Color4{ kParryBlue.r, kParryBlue.g, kParryBlue.b, 0.42f * a };
        if (r.isSolid) {
            WinPlatform::DrawQuad(sx, sy, w, h, { 0.18f, 0.06f, 0.09f, 0.78f * a });
            const int bars = std::max(2, (int)(h / 14.0f));
            for (int k = 0; k < bars; ++k) {
                float by = sy + 6.0f + (h - 12.0f) * ((bars > 1) ? ((float)k / (float)(bars - 1)) : 0.5f);
                float flick = 0.82f + 0.18f * std::sin(globalTime * 16.0f + (float)k);
                WinPlatform::DrawQuad(sx + 1.5f, by - 1.5f, std::max(2.0f, w - 3.0f), 3.0f, { barCol.r, barCol.g, barCol.b, flick * a });
            }
            WinPlatform::DrawQuad(sx - 2.0f, sy, w + 4.0f, 4.5f, { 0.10f, 0.14f, 0.18f, 0.98f * a });
            WinPlatform::DrawQuad(sx - 2.0f, sy + h - 4.5f, w + 4.0f, 4.5f, { 0.10f, 0.14f, 0.18f, 0.98f * a });
        } else {
            DrawWireBox(sx + 1.0f, sy + 1.0f, w - 2.0f, h - 2.0f, { barCol.r, barCol.g, barCol.b, 0.34f * a });
            WinPlatform::DrawQuad(sx - 1.5f, sy, w + 3.0f, 3.0f, { 0.10f, 0.14f, 0.18f, 0.78f * a });
            WinPlatform::DrawQuad(sx - 1.5f, sy + h - 3.0f, w + 3.0f, 3.0f, { 0.10f, 0.14f, 0.18f, 0.78f * a });
        }
        return;
    }
    if (r.typeId == 908) {
        // Triggered Rising Elevator
        WinPlatform::DrawGradientQuad(sx, sy, w, h, { 0.18f, 0.26f, 0.34f, 0.98f * a }, { 0.08f, 0.12f, 0.16f, 0.98f * a });
        WinPlatform::DrawQuad(sx, sy, w, 2.6f, { 0.14f, 0.96f, 1.0f, 0.96f * a });
        WinPlatform::DrawQuad(sx + 6.0f, sy + h * 0.48f, std::max(4.0f, w - 12.0f), 1.6f, { 0.14f, 0.96f, 1.0f, 0.55f * a });
        for (int k = -1; k <= 1; ++k) {
            float ax = cx + (float)k * (w * 0.26f);
            float ay = cy + 0.5f;
            WinPlatform::DrawRotatedQuad(ax - 3.0f, ay, 7.0f, 1.4f, -35.0f, { 0.14f, 0.98f, 1.0f, r.mechOn ? 0.96f : 0.55f });
            WinPlatform::DrawRotatedQuad(ax + 3.0f, ay, 7.0f, 1.4f,  35.0f, { 0.14f, 0.98f, 1.0f, r.mechOn ? 0.96f : 0.55f });
        }
        if (r.mechOn) {
            const float fl = 9.0f + 5.0f * std::sin(globalTime * 42.0f);
            WinPlatform::DrawTriangle(sx + 10.0f, sy + h, sx + 28.0f, sy + h, sx + 19.0f, sy + h + fl, { 0.14f, 0.96f, 1.0f, 0.85f * a });
            WinPlatform::DrawTriangle(sx + w - 28.0f, sy + h, sx + w - 10.0f, sy + h, sx + w - 19.0f, sy + h + fl, { 0.14f, 0.96f, 1.0f, 0.85f * a });
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.1f, 0.96f, 1.0f, 0.6f });
        return;
    }
    if (r.typeId == 909) {
        // Advancing Laser Purge Wall
        const float pulse = 0.78f + 0.22f * std::sin(globalTime * 28.0f);
        WinPlatform::DrawGradientQuadH(sx - 20.0f, sy, w + 38.0f, h,
                                       { 1.0f, 0.08f, 0.24f, 0.0f }, { 1.0f, 0.10f, 0.28f, 0.45f * pulse * a });
        WinPlatform::DrawQuad(sx, sy, w, h, { 0.94f, 0.08f, 0.22f, 0.86f * pulse * a });
        WinPlatform::DrawQuad(sx + w * 0.28f, sy, w * 0.44f, h, { 1.0f, 0.92f, 0.86f, 0.98f * a });
        for (float ry = sy + std::fmod(globalTime * 80.0f, 36.0f); ry < sy + h; ry += 36.0f) {
            WinPlatform::DrawQuad(sx - 4.0f, ry, w + 10.0f, 4.0f, { 1.0f, 0.56f, 0.64f, 0.76f * a });
        }
        WinPlatform::DrawQuad(sx - 4.0f, sy, w + 8.0f, 12.0f, { 0.12f, 0.08f, 0.12f, 0.98f * a });
        WinPlatform::DrawQuad(sx - 4.0f, sy + h - 12.0f, w + 8.0f, 12.0f, { 0.12f, 0.08f, 0.12f, 0.98f * a });
        return;
    }
    if (r.typeId == 913) {
        // Periodic Flame Vent
        const bool telegraph = (r.mechTimer >= 0.42f && r.mechTimer < 0.55f);
        WinPlatform::DrawQuad(sx - 2.0f, sy + h - 8.0f, w + 4.0f, 8.0f, { 0.14f, 0.16f, 0.18f, 0.98f * a });
        WinPlatform::DrawQuad(sx + 2.0f, sy + h - 6.0f, std::max(4.0f, w - 4.0f), 2.5f,
                              r.mechOn ? Color4{ 1.0f, 0.72f, 0.22f, 1.0f * a }
                                       : (telegraph ? Color4{ 1.0f, 0.34f, 0.12f, 0.95f * a }
                                                    : Color4{ 0.36f, 0.20f, 0.20f, 0.85f * a }));
        if (r.mechOn) {
            const float fWave = 0.90f + 0.16f * std::sin(globalTime * 36.0f + (float)r.uid);
            const float fh = h * fWave;
            DrawInkSoftHalo(cx, sy + h - fh * 0.45f, w * 1.1f, { 1.0f, 0.30f, 0.10f, 0.34f * a }, { 1.0f, 0.12f, 0.08f, 0.0f }, 12);
            WinPlatform::DrawTriangle(sx, sy + h - 6.0f, sx + w, sy + h - 6.0f, cx, sy + h - fh,
                                      { 1.0f, 0.26f, 0.10f, 0.94f * a });
            WinPlatform::DrawTriangle(sx + w * 0.20f, sy + h - 6.0f, sx + w * 0.80f, sy + h - 6.0f, cx, sy + h - fh * 0.72f,
                                      { 1.0f, 0.86f, 0.32f, 0.98f * a });
        } else if (telegraph) {
            const float blink = 0.5f + 0.5f * std::sin(globalTime * 38.0f);
            WinPlatform::DrawTriangle(sx + 4.0f, sy + h - 6.0f, sx + w - 4.0f, sy + h - 6.0f, cx, sy + h - 18.0f,
                                      { 1.0f, 0.42f, 0.14f, 0.72f * blink * a });
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.35f, 0.12f, 0.6f });
        return;
    }
    if (r.mech == MechType::Conveyor) {
        // Cyber-Ink Moving Conveyor Track (tid=116)
        const float dir = (r.flipX ? -1.0f : (r.param1 < -0.1f ? -1.0f : 1.0f));
        const Color4 stripeCol = (dir > 0.0f) ? Color4{ 0.14f, 0.96f, 1.0f, 0.90f * a }
                                              : Color4{ 1.0f, 0.38f, 0.64f, 0.90f * a };
        WinPlatform::DrawGradientQuad(sx, sy, w, h, { 0.18f, 0.22f, 0.26f, 0.98f * a }, { 0.09f, 0.11f, 0.14f, 0.98f * a });
        WinPlatform::DrawQuad(sx, sy, w, 2.0f, stripeCol);
        WinPlatform::DrawQuad(sx, sy + h - 2.0f, w, 2.0f, { 0.06f, 0.08f, 0.10f, 0.98f * a });
        const float scroll = std::fmod(globalTime * 68.0f * dir, 18.0f);
        for (float px = sx + 8.0f + scroll; px < sx + w - 8.0f; px += 18.0f) {
            if (px < sx + 4.0f) continue;
            WinPlatform::DrawRotatedQuad(px, cy - 2.5f, 6.5f, 1.5f, dir * 32.0f, stripeCol);
            WinPlatform::DrawRotatedQuad(px, cy + 2.5f, 6.5f, 1.5f, dir * -32.0f, stripeCol);
        }
        DrawInkCircleApprox(sx + 6.0f, cy, 4.2f, stripeCol);
        DrawInkCircleApprox(sx + w - 6.0f, cy, 4.2f, stripeCol);
        return;
    }

    // 5. Rectangular Spikes & Hazards -> Razor Calligraphy Cinnabar-Tipped Ink Thorns (triangles)
    if (r.kind == RectKind::Hazard) {
        const Color4 rootCol{ 0.075f, 0.082f, 0.080f, 0.96f * a };
        const Color4 tipCol{ 0.95f, 0.16f, 0.11f, 0.99f * a };
        const Color4 glowCol{ 0.90f, 0.18f, 0.12f, 0.24f * a };
        const bool horiz = (w >= h);
        if (horiz) {
            const bool down = r.flipY;
            const int cnt = std::max(1, (int)std::round(w / 11.0f));
            const float step = w / (float)cnt;
            const float baseLen = std::max(8.0f, h * 0.94f);
            const float baseY = down ? sy : (sy + h);
            const float dirY = down ? 1.0f : -1.0f;
            WinPlatform::DrawQuad(sx, down ? (sy + h - 3.0f) : sy, w, 3.0f, glowCol);
            WinPlatform::DrawQuad(sx, down ? sy : (sy + h - 2.6f), w, 2.6f, rootCol);
            for (int k = 0; k < cnt; ++k) {
                float lx = sx + (float)k * step;
                float rx = lx + step;
                float midX = lx + step * 0.5f;
                float lean = ((k & 1) ? 1.6f : -1.6f);
                float apexX = midX + lean;
                float apexY = baseY + dirY * baseLen;
                float b0x = lx + step * 0.08f;
                float b1x = rx - step * 0.08f;
                WinPlatform::DrawTriangle(b0x, baseY, b1x, baseY, apexX, apexY, rootCol);
                float t0x = b0x + (apexX - b0x) * 0.52f;
                float t1x = b1x + (apexX - b1x) * 0.52f;
                float tY  = baseY + dirY * baseLen * 0.52f;
                WinPlatform::DrawTriangle(t0x, tY, t1x, tY, apexX, apexY, tipCol);
            }
        } else {
            const bool right = r.flipX;
            const int cnt = std::max(1, (int)std::round(h / 11.0f));
            const float step = h / (float)cnt;
            const float baseLen = std::max(8.0f, w * 0.94f);
            const float baseX = right ? sx : (sx + w);
            const float dirX = right ? 1.0f : -1.0f;
            WinPlatform::DrawQuad(right ? (sx + w - 3.0f) : sx, sy, 3.0f, h, glowCol);
            WinPlatform::DrawQuad(right ? sx : (sx + w - 2.6f), sy, 2.6f, h, rootCol);
            for (int k = 0; k < cnt; ++k) {
                float ty = sy + (float)k * step;
                float by = ty + step;
                float midY = ty + step * 0.5f;
                float lean = ((k & 1) ? 1.6f : -1.6f);
                float apexX = baseX + dirX * baseLen;
                float apexY = midY + lean;
                float b0y = ty + step * 0.08f;
                float b1y = by - step * 0.08f;
                WinPlatform::DrawTriangle(baseX, b0y, baseX, b1y, apexX, apexY, rootCol);
                float t0y = b0y + (apexY - b0y) * 0.52f;
                float t1y = b1y + (apexY - b1y) * 0.52f;
                float tX  = baseX + dirX * baseLen * 0.52f;
                WinPlatform::DrawTriangle(tX, t0y, tX, t1y, apexX, apexY, tipCol);
            }
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.2f, 0.2f, 0.6f });
        return;
    }

    // 6. Interactive Decor-kind Mechanics (Sky-Lanterns, Bubbles, Portals, Cannons, UFO) BEFORE Decor cull!
    if (r.kind == RectKind::Portal || r.mech == MechType::ShrinkPortal || r.mech == MechType::GrowPortal) {
        Color4 ringCol = (r.mech == MechType::ShrinkPortal || r.typeId == 652) ? Color4{ 0.86f, 0.20f, 0.22f, 0.90f * a }
                       : (r.mech == MechType::GrowPortal || r.typeId == 653)   ? Color4{ 0.26f, 0.66f, 0.52f, 0.90f * a }
                                                                               : Color4{ 0.24f, 0.54f, 0.62f, 0.90f * a };
        WinPlatform::DrawRotatedQuad(cx, cy, std::min(w, h) * 0.92f, std::min(w, h) * 0.92f, globalTime * 68.0f, ringCol);
        DrawInkCircleApprox(cx, cy, std::min(w, h) * 0.68f, { 0.96f, 0.94f, 0.88f, 0.84f * a });
        WinPlatform::DrawRotatedQuad(cx, cy, std::min(w, h) * 0.42f, std::min(w, h) * 0.42f, -globalTime * 95.0f, ringCol);
        return;
    }
    if (r.mech == MechType::Balloon) {
        // Unified Safe Aerial Jade-Gold Sky-Lantern (安全翠玉灯笼 — matches Safe Dash-Reset/Bounce green-gold grammar!)
        float bob = std::sin(globalTime * 3.1f + (float)r.uid) * 2.8f;
        float sway = std::sin(globalTime * 4.2f + (float)r.uid) * 2.2f;
        float ly = cy + bob;
        float lw = std::max(20.0f, w * 0.76f);
        float lh = std::max(22.0f, h * 0.56f);
        const Color4 capDark{ 0.06f, 0.12f, 0.10f, 0.98f * a };
        DrawInkSoftHalo(cx, ly, lw * 1.12f, { kSafeJade.r, kSafeJade.g, kSafeJade.b, 0.34f * a }, { kSafeJade.r, kSafeJade.g, kSafeJade.b, 0.0f }, 14);
        // Hanging jade-gold silk tassel
        WinPlatform::DrawPolyQuad(cx - 1.6f, ly + lh * 0.50f, { kSafeJade.r, kSafeJade.g, kSafeJade.b, 0.96f * a },
                                  cx + 1.6f, ly + lh * 0.50f, { kSafeJade.r, kSafeJade.g, kSafeJade.b, 0.96f * a },
                                  cx + 2.4f + sway, ly + lh * 0.50f + 12.0f, { kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.90f * a },
                                  cx - 2.4f + sway, ly + lh * 0.50f + 12.0f, { kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.90f * a });
        // Crisp dark outline + luminous jade paper body + warm golden inner flame + lacquer caps
        WinPlatform::DrawQuad(cx - lw * 0.5f - 1.4f, ly - lh * 0.5f - 1.4f, lw + 2.8f, lh + 2.8f, capDark);
        WinPlatform::DrawGradientQuad(cx - lw * 0.5f, ly - lh * 0.5f, lw, lh,
                                      { 0.22f, 0.96f, 0.48f, 0.98f * a }, { 0.08f, 0.64f, 0.36f, 0.98f * a });
        DrawInkCircleApprox(cx, ly, lw * 0.58f, { kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.92f * a });
        DrawInkCircleApprox(cx, ly, lw * 0.26f, { 1.00f, 0.98f, 0.86f, 0.96f * a });
        WinPlatform::DrawQuad(cx - lw * 0.22f, ly - lh * 0.5f, 1.2f, lh, { 0.06f, 0.22f, 0.14f, 0.55f * a });
        WinPlatform::DrawQuad(cx + lw * 0.22f - 1.2f, ly - lh * 0.5f, 1.2f, lh, { 0.06f, 0.22f, 0.14f, 0.55f * a });
        WinPlatform::DrawQuad(cx - lw * 0.40f, ly - lh * 0.5f - 3.4f, lw * 0.80f, 3.8f, capDark);
        WinPlatform::DrawQuad(cx - lw * 0.32f, ly - lh * 0.5f - 2.4f, lw * 0.64f, 1.3f, { kSafeGold.r, kSafeGold.g, kSafeGold.b, 0.92f * a });
        WinPlatform::DrawQuad(cx - lw * 0.36f, ly + lh * 0.5f - 0.4f, lw * 0.72f, 3.4f, capDark);
        return;
    }
    if (r.mech == MechType::Bubble) {
        DrawInkCircleApprox(cx, cy, std::min(w, h) * 0.92f, { 0.46f, 0.72f, 0.70f, 0.66f * a });
        DrawInkCircleApprox(cx - 2.0f, cy - 3.0f, std::min(w, h) * 0.34f, { 0.98f, 0.96f, 0.90f, 0.62f * a });
        return;
    }
    if (r.mech == MechType::Water || r.mech == MechType::Sand) {
        if (r.mech == MechType::Water) {
            const float ph = h + extraH;
            WinPlatform::DrawGradientQuad(sx, sy, w, ph,
                                          { 0.22f, 0.52f, 0.50f, 0.56f * a },
                                          { 0.09f, 0.24f, 0.27f, 0.80f * a });
            const int waves = std::max(4, (int)(w / 24.0f));
            const float wStep = w / (float)waves;
            for (int k = 0; k < waves; ++k) {
                float wx0 = sx + (float)k * wStep;
                float crest = std::sin(globalTime * 2.8f + (float)k * 1.1f) * 2.0f;
                WinPlatform::DrawQuad(wx0 + 1.0f, sy - 0.5f + crest, wStep - 2.0f, 2.2f,
                                      { 0.94f, 0.96f, 0.90f, 0.62f * a });
                float shimmerX = wx0 + std::fmod(globalTime * 14.0f + (float)k * 19.0f, wStep);
                WinPlatform::DrawQuad(shimmerX - 4.0f, sy + 12.0f + (float)(k % 3) * 14.0f,
                                      10.0f, 1.4f, { 0.82f, 0.92f, 0.88f, 0.28f * a });
            }
            const int leafCnt = std::max(2, (int)(w / 62.0f));
            for (int k = 0; k < leafCnt; ++k) {
                float lx = sx + 22.0f + (w - 44.0f) * (leafCnt > 1 ? ((float)k / (float)(leafCnt - 1)) : 0.5f);
                float bob = std::sin(globalTime * 2.1f + (float)k * 1.9f) * 1.4f;
                WinPlatform::DrawQuad(lx - 11.0f, sy + bob - 1.5f, 22.0f, 4.0f, { 0.14f, 0.36f, 0.28f, 0.92f * a });
                WinPlatform::DrawQuad(lx - 8.0f, sy + bob - 2.5f, 16.0f, 2.0f, { 0.24f, 0.52f, 0.38f, 0.86f * a });
                if ((k % 2) == 0) {
                    WinPlatform::DrawTriangle(lx - 3.5f, sy + bob - 2.0f, lx + 3.5f, sy + bob - 2.0f, lx, sy + bob - 8.5f,
                                              { 0.98f, 0.68f, 0.74f, 0.92f * a });
                    WinPlatform::DrawTriangle(lx - 5.0f, sy + bob - 2.0f, lx - 1.0f, sy + bob - 2.0f, lx - 4.0f, sy + bob - 6.5f,
                                              { 0.96f, 0.46f, 0.56f, 0.88f * a });
                    WinPlatform::DrawTriangle(lx + 1.0f, sy + bob - 2.0f, lx + 5.0f, sy + bob - 2.0f, lx + 4.0f, sy + bob - 6.5f,
                                              { 0.96f, 0.46f, 0.56f, 0.88f * a });
                }
            }
        } else {
            WinPlatform::DrawQuad(sx, sy, w, h + extraH, { 0.78f, 0.68f, 0.50f, 0.62f * a });
            WinPlatform::DrawQuad(sx, sy, w, 2.0f, { 0.95f, 0.94f, 0.88f, 0.68f * a });
        }
        return;
    }
    if (r.mech == MechType::HeroCannon || r.mech == MechType::Ufo) {
        DrawInkCircleApprox(cx, cy, std::min(w, h) * 0.95f, { 0.22f, 0.36f, 0.34f, 0.94f * a });
        DrawInkCircleApprox(cx, cy, std::min(w, h) * 0.50f, { 0.94f, 0.76f, 0.34f, 0.90f * a });
        return;
    }

    // 7. Decor elements (stone lanterns & soft courtyard wash; swallows & bamboo draw post-Sobel; raw grass skipped)
    if (r.kind == RectKind::Decor) {
        if (r.mech == MechType::Bird ||
            r.typeId == 316 || r.typeId == 317 || r.typeId == 318 || r.typeId == 319 ||
            r.typeId == 312 || r.typeId == 313 || r.typeId == 315) {
            return;
        }
        if (r.typeId == 185 || r.typeId == 70 || r.typeId == 74) {
            // Refined Traditional Ink Stone-Lantern (石灯笼: upturned eaves, shoji mullion, flickering teardrop flame & warm halo)
            const float postW = std::max(3.8f, std::min(7.2f, w * 0.22f));
            const float topY = sy + std::min(22.0f, h * 0.26f);
            const float flick = 0.84f + 0.12f * std::sin(globalTime * 6.4f + (float)r.uid)
                              + 0.06f * std::sin(globalTime * 15.2f + (float)r.uid * 2.1f);
            const float flameSway = std::sin(globalTime * 7.5f + (float)r.uid) * 0.7f;
            const Color4 stoneDark{ 0.12f, 0.14f, 0.16f, 0.94f * a };
            const Color4 stoneMid{ 0.30f, 0.34f, 0.36f, 0.90f * a };
            const Color4 stoneRim{ 0.54f, 0.58f, 0.60f, 0.52f * a };

            // Warm soft lantern atmospheric glow halo
            DrawInkSoftHalo(cx, topY + 0.6f, 24.0f * flick,
                            { 1.00f, 0.64f, 0.24f, 0.30f * flick * a }, { 1.00f, 0.40f, 0.12f, 0.0f }, 14);
            // Stepped plinth & shaded stone column
            WinPlatform::DrawGradientQuadH(cx - postW * 0.5f, topY + 8.0f, postW, std::max(6.0f, h - (topY - sy) - 10.0f), stoneMid, stoneDark);
            WinPlatform::DrawQuad(cx - postW * 1.55f, sy + h - 4.2f, postW * 3.1f, 4.2f, stoneDark);
            WinPlatform::DrawQuad(cx - postW * 1.25f, sy + h - 6.0f, postW * 2.5f, 2.0f, stoneMid);
            // Firebox pedestal & carved casing
            WinPlatform::DrawQuad(cx - 9.0f, topY + 6.0f, 18.0f, 3.2f, stoneDark);
            WinPlatform::DrawQuad(cx - 8.2f, topY + 6.0f, 16.4f, 1.0f, stoneRim);
            WinPlatform::DrawQuad(cx - 6.0f, topY - 4.5f, 12.0f, 10.5f, stoneDark);
            // Warm parchment window + flickering animated teardrop candle flame + wooden mullion bars
            WinPlatform::DrawGradientQuad(cx - 4.0f, topY - 2.8f, 8.0f, 7.2f,
                                          { 1.00f, 0.66f, 0.24f, 0.92f * flick * a }, { 0.94f, 0.34f, 0.12f, 0.92f * flick * a });
            WinPlatform::DrawTriangle(cx - 2.1f, topY + 3.2f, cx + 2.1f, topY + 3.2f,
                                      cx + flameSway, topY - 2.2f - 0.8f * flick, { 1.00f, 0.96f, 0.72f, 0.98f * a });
            WinPlatform::DrawQuad(cx - 0.45f, topY - 2.8f, 0.9f, 7.2f, { 0.14f, 0.12f, 0.10f, 0.52f * a });
            WinPlatform::DrawQuad(cx - 4.0f, topY + 0.5f, 8.0f, 0.85f, { 0.14f, 0.12f, 0.10f, 0.48f * a });
            // Pagoda cap with upturned eaves & lotus finial
            WinPlatform::DrawQuad(cx - 11.5f, topY - 7.5f, 23.0f, 3.4f, stoneDark);
            WinPlatform::DrawTriangle(cx - 11.5f, topY - 7.5f, cx - 15.2f, topY - 9.6f, cx - 10.2f, topY - 4.2f, stoneDark);
            WinPlatform::DrawTriangle(cx + 11.5f, topY - 7.5f, cx + 15.2f, topY - 9.6f, cx + 10.2f, topY - 4.2f, stoneDark);
            WinPlatform::DrawQuad(cx - 7.5f, topY - 10.5f, 15.0f, 3.2f, stoneMid);
            WinPlatform::DrawQuad(cx - 6.8f, topY - 10.5f, 13.6f, 1.0f, stoneRim);
            DrawInkCircleApprox(cx, topY - 12.2f, 3.6f, stoneDark);
            // Tiny rising warm ember motes
            const float eu = std::fmod(globalTime * 0.95f + (float)(r.uid % 7) * 0.17f, 1.0f);
            WinPlatform::DrawQuad(cx + std::sin(globalTime * 5.0f + (float)r.uid) * 2.5f,
                                  topY - 11.0f - eu * 12.0f, 1.3f, 1.3f,
                                  { 1.00f, 0.84f, 0.42f, (1.0f - eu) * 0.72f * a });
            return;
        }
        // Omit cartoon signs, barrels, wires, background courtyard squares & industrial decals so scroll stays clean
        return;
    }

    if (r.kind == RectKind::BouncePad) {
        const float lift = 1.5f * std::sin(globalTime * 4.2f + (float)r.uid);
        DrawInkSoftHalo(cx, sy + h * 0.4f, w * 0.65f, { 0.24f, 0.76f, 0.62f, 0.22f * a }, { 0.24f, 0.76f, 0.62f, 0.0f }, 14);
        WinPlatform::DrawQuad(sx + 3.0f, sy + h - 4.0f, std::max(6.0f, w - 6.0f), 4.0f, { 0.14f, 0.16f, 0.15f, 0.94f * a });
        WinPlatform::DrawRotatedQuad(cx, sy + h - 5.5f, w * 0.42f, 2.0f, 18.0f, { 0.18f, 0.50f, 0.42f, 0.80f * a });
        WinPlatform::DrawRotatedQuad(cx, sy + h - 7.0f, w * 0.38f, 2.0f, -18.0f, { 0.18f, 0.50f, 0.42f, 0.80f * a });
        WinPlatform::DrawPolyQuad(sx, sy + h - 5.0f, { 0.20f, 0.58f, 0.48f, 0.96f * a },
                                  cx, sy + 1.5f - lift * 0.4f, { 0.36f, 0.84f, 0.68f, 0.98f * a },
                                  sx + w, sy + h - 5.0f, { 0.20f, 0.58f, 0.48f, 0.96f * a },
                                  cx, sy + 5.5f - lift * 0.4f, { 0.10f, 0.28f, 0.24f, 0.96f * a });
        WinPlatform::DrawQuad(sx - 1.0f, sy + h - 7.0f, 4.5f, 3.6f, { 0.90f, 0.18f, 0.12f, 0.96f * a });
        WinPlatform::DrawQuad(sx + w - 3.5f, sy + h - 7.0f, 4.5f, 3.6f, { 0.90f, 0.18f, 0.12f, 0.96f * a });
        for (int k = 0; k < 2; ++k) {
            float rise = std::fmod(globalTime * 22.0f + (float)k * 9.0f, 16.0f);
            float cyV = sy - 2.0f - rise;
            float ca = (1.0f - rise / 16.0f) * 0.62f * a;
            WinPlatform::DrawRotatedQuad(cx - 3.5f, cyV, 6.0f, 1.3f, -32.0f, { 0.42f, 0.94f, 0.78f, ca });
            WinPlatform::DrawRotatedQuad(cx + 3.5f, cyV, 6.0f, 1.3f, 32.0f, { 0.42f, 0.94f, 0.78f, ca });
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.3f, 1.0f, 0.6f, 0.6f });
        return;
    }
    if (r.mech == MechType::SwitchButton) {
        Color4 padCol = r.buttonPressed ? Color4{ 0.32f, 0.68f, 0.56f, 0.94f * a } : Color4{ 0.88f, 0.18f, 0.12f, 0.94f * a };
        WinPlatform::DrawQuad(sx, sy + (r.buttonPressed ? 4.0f : 0.0f), w, h - (r.buttonPressed ? 4.0f : 0.0f), padCol);
        WinPlatform::DrawQuad(sx, sy + (r.buttonPressed ? 4.0f : 0.0f), w, 2.0f, { 0.08f, 0.09f, 0.08f, 0.90f * a });
        return;
    }

    // Moving platforms, crumble blocks, ice, conveyors, breakable bricks, toggle blocks
    if (r.isSolid || r.kind == RectKind::MovingPlatform || r.kind == RectKind::CrumbleBlock ||
        r.mech == MechType::BreakBrick || r.mech == MechType::ToggleBlock) {
        float effA = (r.mech == MechType::ToggleBlock && !r.mechOn) ? (a * 0.30f) : a;
        Color4 topCol{ 0.56f, 0.74f, 0.68f, effA };
        Color4 botCol{ 0.32f, 0.50f, 0.46f, effA };
        if (r.mech == MechType::IceBlock) {
            topCol = { 0.82f, 0.92f, 0.92f, effA }; botCol = { 0.58f, 0.78f, 0.80f, effA };
        } else if (r.mech == MechType::Conveyor) {
            topCol = { 0.46f, 0.54f, 0.53f, effA }; botCol = { 0.28f, 0.34f, 0.34f, effA };
        } else if (r.kind == RectKind::CrumbleBlock || r.mech == MechType::BreakBrick) {
            topCol = { 0.82f, 0.74f, 0.62f, effA }; botCol = { 0.56f, 0.48f, 0.38f, effA };
        }
        if (r.mech == MechType::BreakBrick) {
            // Withered-Wood / Bamboo Lattice Screen (可击碎枯木屏风) with vermilion dash-through seal dot
            WinPlatform::DrawGradientQuad(sx, sy, w, h, { 0.84f, 0.68f, 0.46f, effA }, { 0.58f, 0.42f, 0.26f, effA });
            const int slats = std::max(2, (int)std::round(w / 6.5f));
            for (int k = 1; k < slats; ++k) {
                float lx = sx + w * ((float)k / (float)slats);
                WinPlatform::DrawQuad(lx - 0.7f, sy + 2.0f, 1.4f, std::max(2.0f, h - 4.0f), { 0.22f, 0.15f, 0.10f, 0.72f * effA });
            }
            for (float ry = sy + 18.0f; ry < sy + h - 8.0f; ry += 18.0f) {
                WinPlatform::DrawQuad(sx + 2.0f, ry, std::max(2.0f, w - 4.0f), 1.6f, { 0.26f, 0.17f, 0.11f, 0.68f * effA });
            }
            float clen = std::min(w, h) * 0.85f;
            WinPlatform::DrawRotatedQuad(cx - 2.0f, cy - 4.0f, clen, 1.5f, 36.0f, { 0.12f, 0.08f, 0.06f, 0.82f * effA });
            WinPlatform::DrawRotatedQuad(cx + 2.0f, cy + 5.0f, clen * 0.78f, 1.3f, -32.0f, { 0.12f, 0.08f, 0.06f, 0.76f * effA });
            WinPlatform::DrawRotatedQuad(cx, cy, 8.2f, 8.2f, 45.0f, { 0.90f, 0.18f, 0.12f, 0.92f * effA });
            WinPlatform::DrawRotatedQuad(cx, cy, 3.4f, 3.4f, 45.0f, { 0.99f, 0.94f, 0.82f, 0.86f * effA });
            DrawWireBox(sx, sy, w, h, { 0.12f, 0.08f, 0.06f, 0.92f * effA });
        } else if (r.kind == RectKind::MovingPlatform && r.mech != MechType::Conveyor) {
            // Lashed Bamboo Raft / Timber Bridge
            WinPlatform::DrawGradientQuad(sx, sy, w, h, { 0.78f, 0.66f, 0.44f, effA }, { 0.46f, 0.36f, 0.24f, effA });
            WinPlatform::DrawQuad(sx, sy + 1.5f, w, 2.2f, { 0.94f, 0.84f, 0.58f, 0.56f * effA });
            const int knots = std::max(2, (int)std::round(w / 18.0f));
            for (int k = 0; k < knots; ++k) {
                float kx = sx + 8.0f + (w - 16.0f) * (knots > 1 ? ((float)k / (float)(knots - 1)) : 0.5f);
                WinPlatform::DrawQuad(kx - 1.6f, sy + 1.0f, 3.2f, std::max(4.0f, h - 2.0f), { 0.14f, 0.11f, 0.09f, 0.86f * effA });
            }
            DrawWireBox(sx, sy, w, h, { 0.08f, 0.09f, 0.085f, 0.90f * effA });
        } else if (r.kind == RectKind::CrumbleBlock) {
            const bool sinking = (r.y1 > r.spawnY1 + 1.0f);
            const float jx = sinking ? (std::sin(globalTime * 48.0f + (float)r.uid) * 1.1f) : 0.0f;
            if (sinking) {
                const float anchorY = r.spawnY1 - camY;
                for (float gy = anchorY + 2.0f; gy < sy - 2.0f; gy += 8.0f) {
                    WinPlatform::DrawQuad(cx - 0.8f, gy, 1.6f, 4.0f, { 0.16f, 0.16f, 0.15f, 0.35f * effA });
                }
            }
            const float bx = sx + jx;
            WinPlatform::DrawGradientQuad(bx, sy, w, h, { 0.74f, 0.69f, 0.60f, effA }, { 0.44f, 0.38f, 0.32f, effA });
            WinPlatform::DrawQuad(bx, sy + 1.0f, w, 3.0f, { 0.24f, 0.50f, 0.40f, 0.72f * effA });
            float clen = std::min(w, h) * 0.85f;
            WinPlatform::DrawRotatedQuad(bx + w * 0.32f, sy + h * 0.46f, clen, 1.3f, 38.0f, { 0.14f, 0.11f, 0.09f, 0.80f * effA });
            WinPlatform::DrawRotatedQuad(bx + w * 0.68f, sy + h * 0.56f, clen * 0.78f, 1.1f, -34.0f, { 0.14f, 0.11f, 0.09f, 0.74f * effA });
            for (int k = 0; k < 3; ++k) {
                float rx = bx + 10.0f + (w - 20.0f) * ((float)k * 0.5f);
                float rLen = 7.0f + (float)((r.uid + k * 5) % 9);
                WinPlatform::DrawTriangle(rx - 1.0f, sy + h, rx + 1.0f, sy + h, rx + std::sin(globalTime * 2.5f + k) * 1.5f, sy + h + rLen,
                                          { 0.14f, 0.20f, 0.16f, 0.72f * effA });
            }
            DrawWireBox(bx, sy, w, h, { 0.09f, 0.09f, 0.085f, 0.90f * effA });
        } else if (r.mech == MechType::IceBlock) {
            WinPlatform::DrawGradientQuad(sx, sy, w, h, { 0.84f, 0.96f, 0.96f, effA }, { 0.48f, 0.74f, 0.78f, effA });
            WinPlatform::DrawQuad(sx + 1.0f, sy + 1.0f, std::max(2.0f, w - 2.0f), 2.5f, { 0.98f, 1.0f, 1.0f, 0.76f * effA });
            for (float gx = sx + 8.0f; gx < sx + w - 8.0f; gx += 22.0f) {
                WinPlatform::DrawPolyQuad(gx, sy + 2.0f, { 0.96f, 1.0f, 1.0f, 0.36f * effA },
                                          gx + 7.0f, sy + 2.0f, { 0.96f, 1.0f, 1.0f, 0.36f * effA },
                                          gx + 1.0f, sy + h - 2.0f, { 0.88f, 0.98f, 1.0f, 0.08f * effA },
                                          gx - 6.0f, sy + h - 2.0f, { 0.88f, 0.98f, 1.0f, 0.08f * effA });
            }
            const int icCnt = std::max(2, (int)(w / 14.0f));
            const float icStep = w / (float)icCnt;
            for (int k = 0; k < icCnt; ++k) {
                float ix = sx + ((float)k + 0.5f) * icStep;
                float icH = 6.0f + (float)((r.uid + k * 7) % 8);
                WinPlatform::DrawTriangle(ix - 2.8f, sy + h, { 0.72f, 0.90f, 0.94f, 0.88f * effA },
                                          ix + 2.8f, sy + h, { 0.56f, 0.80f, 0.86f, 0.88f * effA },
                                          ix, sy + h + icH, { 0.96f, 1.0f, 1.0f, 0.92f * effA });
            }
            DrawWireBox(sx, sy, w, h, { 0.14f, 0.28f, 0.32f, 0.88f * effA });
        } else {
            WinPlatform::DrawGradientQuad(sx, sy, w, h, topCol, botCol);
            if (r.mech == MechType::Conveyor) {
                const float dir = (r.flipX || r.param1 < -0.1f) ? -1.0f : 1.0f;
                float offset = std::fmod(dir * 38.0f * globalTime, 18.0f);
                if (offset < 0.0f) offset += 18.0f;
                float stroke = std::min(6.0f, std::max(3.0f, h * 0.34f));
                for (float dx = offset; dx < w - 3.0f; dx += 18.0f) {
                    if (dx < 3.0f) continue;
                    WinPlatform::DrawRotatedQuad(sx + dx, cy - stroke * 0.28f, stroke, 1.3f, dir * 45.0f, { 0.08f, 0.10f, 0.10f, 0.82f * effA });
                    WinPlatform::DrawRotatedQuad(sx + dx, cy + stroke * 0.28f, stroke, 1.3f, -dir * 45.0f, { 0.08f, 0.10f, 0.10f, 0.82f * effA });
                }
            }
            DrawWireBox(sx, sy, w, h, { 0.08f, 0.09f, 0.085f, 0.88f * effA });
        }
    }

    if (debugOverlay) {
        Color4 box = r.isSolid ? Color4{ 0.2f, 1.0f, 0.4f, 0.45f } : Color4{ 0.4f, 0.6f, 1.0f, 0.25f };
        DrawWireBox(sx, sy, w, h, box);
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
    // 1. Dual-tail continuous flowing silk scarf (vermilion-gold when dash ready, muted slate-indigo when spent)
    if (scarfInit && compScale > 0.35f) {
        float px[7], py[7], nx[7], ny[7];
        float px2[7], py2[7];
        for (int i = 0; i < 7; ++i) {
            px[i] = scarfX[i] - camX;
            py[i] = scarfY[i] - camY;
            float t = (float)i / 6.0f;
            float wave = std::sin(globalTime * 9.0f + (float)i * 1.1f) * (1.2f + t * 2.8f);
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

    // 2. Orientation & squash/stretch transform
    const float sxMag = sizeMul * squashX * compScale;
    const float syMag = sizeMul * squashY * compScale;
    const float fDir = onWallVis ? (lastWallNormal > 0 ? 1.0f : -1.0f) : (facingRight ? 1.0f : -1.0f);
    const float ySign = (onSurface && onCeilVis) ? -1.0f : 1.0f;

    float bodyAngDeg = 0.0f;
    if (onWallVis) {
        bodyAngDeg = (lastWallNormal > 0) ? -10.0f : 10.0f;
    } else if (!onSurface) {
        bodyAngDeg = airAngleDeg * 0.35f - saltoSpinDir * saltoRemaining * kInkRadToDeg;
    } else {
        bodyAngDeg = std::max(-9.0f, std::min(9.0f, vx * 0.025f));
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

    // Animated ink stride legs + crisp boots when moving on ground/ceiling
    const float speedX = std::fabs(vx);
    const float stride = (onSurface && speedX > 18.0f) ? std::sin(globalTime * 22.0f) * 4.5f * sxMag : 0.0f;
    DrawRotPoint(0, 0, hcx, hcy, cosA, sinA, -2.6f * sxMag - stride, 8.2f * syMag * ySign, 3.0f * sxMag, 6.4f * syMag,
                 onSurface ? (-stride * 5.0f) : 14.0f * fDir, bodyAngDeg, inkBody);
    DrawRotPoint(0, 0, hcx, hcy, cosA, sinA, 2.6f * sxMag + stride, 8.2f * syMag * ySign, 3.0f * sxMag, 6.4f * syMag,
                 onSurface ? (stride * 5.0f) : -12.0f * fDir, bodyAngDeg, inkBody);

    // Sheathed Cyber-Katana scabbard angled across waist when not actively slashing (iconic ronin silhouette!)
    if (!isSlashing && compScale > 0.45f) {
        const float scAng = bodyAngDeg + fDir * -24.0f;
        DrawRotPoint(0, 0, hcx, hcy, cosA, sinA, -fDir * 2.0f * sxMag, 2.2f * syMag * ySign,
                     17.5f * sxMag, 2.2f * syMag, fDir * -24.0f, bodyAngDeg, { 0.09f, 0.11f, 0.14f, 0.96f * alpha });
        DrawRotPoint(0, 0, hcx, hcy, cosA, sinA, fDir * 4.8f * sxMag, 0.0f * syMag * ySign,
                     1.8f * sxMag, 4.4f * syMag, fDir * -24.0f, bodyAngDeg, { 0.98f, 0.82f, 0.30f, 0.96f * alpha });
        DrawRotPoint(0, 0, hcx, hcy, cosA, sinA, fDir * 7.8f * sxMag, -1.2f * syMag * ySign,
                     4.6f * sxMag, 1.8f * syMag, fDir * -24.0f, bodyAngDeg,
                     spentAir ? Color4{ 0.34f, 0.42f, 0.50f, 0.88f * alpha } : Color4{ 0.14f, 0.94f, 1.0f, 0.96f * alpha });
        (void)scAng;
    }

    // Tapered pine-soot Ronin haori cloak + inner lapel fold + vermilion obi waist sash + neon trim
    const float hemSway = std::max(-5.0f, std::min(5.0f, -vx * 0.015f)) * sxMag;
    float cx0, cy0, cx1, cy1, cx2, cy2, cx3, cy3;
    ToHeroPt(hcx, hcy, cosA, sinA, -5.2f * sxMag, -4.4f * syMag * ySign, cx0, cy0);
    ToHeroPt(hcx, hcy, cosA, sinA,  5.2f * sxMag, -4.4f * syMag * ySign, cx1, cy1);
    ToHeroPt(hcx, hcy, cosA, sinA,  8.4f * sxMag + hemSway, 7.8f * syMag * ySign, cx2, cy2);
    ToHeroPt(hcx, hcy, cosA, sinA, -8.4f * sxMag + hemSway, 7.8f * syMag * ySign, cx3, cy3);
    WinPlatform::DrawPolyQuad(cx0, cy0, inkBody, cx1, cy1, inkBody, cx2, cy2, inkBody, cx3, cy3, inkBody);
    // Clean vermilion/slate waist obi sash separating torso & pleated hakama hem
    DrawRotPoint(0, 0, hcx, hcy, cosA, sinA, hemSway * 0.25f, 2.2f * syMag * ySign,
                 12.4f * sxMag, 2.2f * syMag, 0.0f, bodyAngDeg, knotRed);
    // Crisp white-cyan diagonal inner collar lapel (kimono V-fold)
    DrawRotPoint(0, 0, hcx, hcy, cosA, sinA, fDir * 1.4f * sxMag, -2.0f * syMag * ySign,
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
    ToHeroPt(hcx, hcy, cosA, sinA, -fDir * 4.8f * sxMag, -3.6f * syMag * ySign, sx0, sy0);
    ToHeroPt(hcx, hcy, cosA, sinA,  fDir * 1.6f * sxMag, -3.2f * syMag * ySign, sx1, sy1);
    ToHeroPt(hcx, hcy, cosA, sinA, -fDir * 6.2f * sxMag + hemSway * 0.4f, 1.8f * syMag * ySign, sx2, sy2);
    WinPlatform::DrawTriangle(sx0, sy0, cloakHi, sx1, sy1, { cloakHi.r, cloakHi.g, cloakHi.b, 0.0f }, sx2, sy2, { cloakHi.r, cloakHi.g, cloakHi.b, 0.14f * alpha });

    // Head silhouette + crisp electric-cyan cyber-visor slit under kasa hat
    DrawRotPoint(0, 0, hcx, hcy, cosA, sinA, 0.0f, -6.2f * syMag * ySign, 8.8f * sxMag, 7.6f * syMag,
                 0.0f, bodyAngDeg, inkBody);
    const float eyeH = (speedX > 220.0f) ? (1.35f * syMag) : (1.80f * syMag);
    DrawRotPoint(0, 0, hcx, hcy, cosA, sinA, fDir * 2.8f * sxMag, -5.8f * syMag * ySign, 5.6f * sxMag, eyeH,
                 0.0f, bodyAngDeg, { 0.10f, 0.96f, 1.0f, 0.98f * alpha });
    DrawRotPoint(0, 0, hcx, hcy, cosA, sinA, fDir * 3.1f * sxMag, -5.8f * syMag * ySign, 3.8f * sxMag, eyeH * 0.48f,
                 0.0f, bodyAngDeg, eyeCol);

    // Sculpted sweeping conical bamboo hat (斜檐斗笠) + crisp woven rim highlight + cinnabar diamond knot
    const float hatRad = (bodyAngDeg + fDir * 8.0f) * kInkDegToRad;
    const float hCos = std::cos(hatRad);
    const float hSin = std::sin(hatRad);
    auto hatPt = [&](float lx, float ly, float& ox, float& oy) {
        float pxLocal = lx * sxMag;
        float pyLocal = (ly + 10.0f) * syMag * ySign;
        float pivotX, pivotY;
        ToHeroPt(hcx, hcy, cosA, sinA, 0.0f, -10.0f * syMag * ySign, pivotX, pivotY);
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

    if (isSlashing) {
        // Cyber-katana hilt + alternating cyan/magenta energy blade glint along slashAngleRad
        const float cS = std::cos(slashAngleRad);
        const float sS = std::sin(slashAngleRad);
        const float degS = slashAngleRad * kInkRadToDeg;
        const Color4 bladeNeon = (((int)(globalTime * 16.0f) & 1) == 0)
            ? Color4{ 0.10f, 0.96f, 1.0f, 0.98f * alpha }
            : Color4{ 1.0f, 0.16f, 0.62f, 0.98f * alpha };
        WinPlatform::DrawRotatedQuad(hcx + cS * 8.5f * sxMag, hcy + sS * 8.5f * syMag,
                                     7.5f * sxMag, 2.2f * syMag, degS, { 0.14f, 0.15f, 0.16f, 0.96f * alpha });
        WinPlatform::DrawRotatedQuad(hcx + cS * 14.5f * sxMag, hcy + sS * 14.5f * syMag,
                                     12.5f * sxMag, 2.1f * syMag, degS, bladeNeon);
        WinPlatform::DrawRotatedQuad(hcx + cS * 15.5f * sxMag, hcy + sS * 15.5f * syMag,
                                     10.0f * sxMag, 0.95f * syMag, degS, { 1.0f, 0.98f, 0.94f, 0.98f * alpha });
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

        Color4 ink0{ 0.09f, 0.11f, 0.11f, 0.46f * t0 * t0 };
        Color4 ink1{ 0.09f, 0.11f, 0.11f, 0.46f * t1 * t1 };
        WinPlatform::DrawPolyQuad(
            ax - nx[i] * hw0, ay - ny[i] * hw0, ink0,
            bx - nx[i + 1] * hw1, by - ny[i + 1] * hw1, ink1,
            bx + nx[i + 1] * hw1, by + ny[i + 1] * hw1, ink1,
            ax + nx[i] * hw0, ay + ny[i] * hw0, ink0);

        // Charred sumi-e brush flanked by electric-cyan & hot-magenta chromatic trails
        const float off0 = hw0 * 0.68f + 1.1f;
        const float off1 = hw1 * 0.68f + 1.1f;
        const float rw0 = std::max(0.75f, hw0 * 0.34f);
        const float rw1 = std::max(0.75f, hw1 * 0.34f);
        Color4 cyan0{ 0.08f, 0.96f, 1.0f, 0.56f * t0 * t0 };
        Color4 cyan1{ 0.08f, 0.96f, 1.0f, 0.56f * t1 * t1 };
        WinPlatform::DrawPolyQuad(
            ax - nx[i] * (off0 + rw0), ay - ny[i] * (off0 + rw0), cyan0,
            bx - nx[i + 1] * (off1 + rw1), by - ny[i + 1] * (off1 + rw1), cyan1,
            bx - nx[i + 1] * (off1 - rw1 * 0.4f), by - ny[i + 1] * (off1 - rw1 * 0.4f), cyan1,
            ax - nx[i] * (off0 - rw0 * 0.4f), ay - ny[i] * (off0 - rw0 * 0.4f), cyan0);
        Color4 mag0{ 1.0f, 0.16f, 0.62f, 0.52f * t0 * t0 };
        Color4 mag1{ 1.0f, 0.16f, 0.62f, 0.52f * t1 * t1 };
        WinPlatform::DrawPolyQuad(
            ax + nx[i] * (off0 - rw0 * 0.4f), ay + ny[i] * (off0 - rw0 * 0.4f), mag0,
            bx + nx[i + 1] * (off1 - rw1 * 0.4f), by + ny[i + 1] * (off1 - rw1 * 0.4f), mag1,
            bx + nx[i + 1] * (off1 + rw1), by + ny[i + 1] * (off1 + rw1), mag1,
            ax + nx[i] * (off0 + rw0), ay + ny[i] * (off0 + rw0), mag0);
    }
}

void InkEngineRenderer::DrawInkSlash(float heroCX, float heroCY, float angleRad, bool swingFlip,
                                     float progress, float camX, float camY) const {
    if (progress <= 0.0f || progress >= 1.0f) return;
    const float headT = std::min(1.0f, progress * 2.4f);
    const float tailT = std::max(0.0f, (progress - 0.16f) / 0.84f);
    if (headT <= tailT + 0.01f) return;
    const float fade = (progress < 0.60f) ? 1.0f : std::max(0.0f, (1.0f - progress) / 0.40f);

    const float sx = heroCX - camX;
    const float sy = heroCY - camY;
    const float fx = std::cos(angleRad);
    const float fy = std::sin(angleRad);
    const float rx = -fy;
    const float ry = fx;
    const float flipSign = swingFlip ? -1.0f : 1.0f;

    const float arcCX = sx + fx * 7.0f;
    const float arcCY = sy + fy * 7.0f;
    constexpr float kRadFwd = 30.0f;
    constexpr float kRadPerp = 23.0f;

    constexpr int kSegs = 8;
    float px[kSegs + 1]{}, py[kSegs + 1]{};
    float ox[kSegs + 1]{}, oy[kSegs + 1]{};
    float prof[kSegs + 1]{};
    for (int i = 0; i <= kSegs; ++i) {
        const float u = (float)i / (float)kSegs;
        const float t = tailT + (headT - tailT) * u;
        const float ang = -1.36f + t * 2.72f;
        const float localF = std::cos(ang) * kRadFwd;
        const float localP = flipSign * std::sin(ang) * kRadPerp;
        px[i] = arcCX + fx * localF + rx * localP;
        py[i] = arcCY + fy * localF + ry * localP;
        float dx = px[i] - arcCX;
        float dy = py[i] - arcCY;
        float len = std::hypot(dx, dy);
        if (len < 0.001f) { ox[i] = fx; oy[i] = fy; }
        else { ox[i] = dx / len; oy[i] = dy / len; }
        prof[i] = std::sin(u * kInkPi) * (0.65f + 0.35f * u);
    }

    for (int i = 0; i < kSegs; ++i) {
        // 1. Outer charred-ink calligraphic sweep (fading inward from cutting edge)
        const float wi0 = 13.0f * prof[i];
        const float wi1 = 13.0f * prof[i + 1];
        const Color4 inkOut{ 0.06f, 0.07f, 0.08f, 0.88f * fade };
        const Color4 inkIn { 0.06f, 0.07f, 0.08f, 0.10f * fade };
        WinPlatform::DrawPolyQuad(
            px[i]     - ox[i]     * wi0, py[i]     - oy[i]     * wi0, inkIn,
            px[i]     + ox[i]     * 1.4f, py[i]     + oy[i]     * 1.4f, inkOut,
            px[i + 1] + ox[i + 1] * 1.4f, py[i + 1] + oy[i + 1] * 1.4f, inkOut,
            px[i + 1] - ox[i + 1] * wi1, py[i + 1] - oy[i + 1] * wi1, inkIn);

        // 2. Alternating electric-cyan & hot-magenta cyber-ink combo ribbon (outer half of arc)
        const float wr0 = 6.6f * prof[i];
        const float wr1 = 6.6f * prof[i + 1];
        const Color4 neonOut = swingFlip ? Color4{ 1.0f, 0.16f, 0.58f, 0.96f * fade }
                                         : Color4{ 0.08f, 0.96f, 1.0f, 0.96f * fade };
        const Color4 neonIn  = swingFlip ? Color4{ 1.0f, 0.16f, 0.58f, 0.34f * fade }
                                         : Color4{ 0.08f, 0.96f, 1.0f, 0.34f * fade };
        WinPlatform::DrawPolyQuad(
            px[i]     - ox[i]     * wr0, py[i]     - oy[i]     * wr0, neonIn,
            px[i]     + ox[i]     * 1.8f, py[i]     + oy[i]     * 1.8f, neonOut,
            px[i + 1] + ox[i + 1] * 1.8f, py[i + 1] + oy[i + 1] * 1.8f, neonOut,
            px[i + 1] - ox[i + 1] * wr1, py[i + 1] - oy[i + 1] * wr1, neonIn);

        // 3. Bright ivory-white razor core along outermost rim
        const float wc0 = 2.5f * prof[i];
        const float wc1 = 2.5f * prof[i + 1];
        const Color4 coreCol{ 1.0f, 0.99f, 0.94f, 0.98f * fade };
        const Color4 coreIn  = swingFlip ? Color4{ 1.0f, 0.42f, 0.72f, 0.28f * fade }
                                         : Color4{ 0.42f, 0.98f, 1.0f, 0.28f * fade };
        WinPlatform::DrawPolyQuad(
            px[i]     - ox[i]     * (wc0 - 1.1f), py[i]     - oy[i]     * (wc0 - 1.1f), coreIn,
            px[i]     + ox[i]     * 2.2f,         py[i]     + oy[i]     * 2.2f,         coreCol,
            px[i + 1] + ox[i + 1] * 2.2f,         py[i + 1] + oy[i + 1] * 2.2f,         coreCol,
            px[i + 1] - ox[i + 1] * (wc1 - 1.1f), py[i + 1] - oy[i + 1] * (wc1 - 1.1f), coreIn);
    }

    // Crisp dry-brush ink & electric sparks flying ahead of the leading tip
    float tx = px[kSegs] - px[kSegs - 1];
    float ty = py[kSegs] - py[kSegs - 1];
    float tLen = std::hypot(tx, ty);
    if (tLen > 0.001f) { tx /= tLen; ty /= tLen; }
    else { tx = fx; ty = fy; }
    const Color4 dropInk{ 0.08f, 0.08f, 0.09f, 0.90f * fade };
    const Color4 dropSpark = swingFlip ? Color4{ 0.10f, 0.96f, 1.0f, 0.96f * fade }
                                       : Color4{ 1.0f, 0.18f, 0.62f, 0.96f * fade };
    const float tipX = px[kSegs];
    const float tipY = py[kSegs];
    WinPlatform::DrawTriangle(tipX + tx * 3.0f, tipY + ty * 3.0f,
                              tipX + tx * 11.0f + ox[kSegs] * 2.0f, tipY + ty * 11.0f + oy[kSegs] * 2.0f,
                              tipX + tx * 8.5f  - ox[kSegs] * 2.0f, tipY + ty * 8.5f  - oy[kSegs] * 2.0f, dropInk);
    WinPlatform::DrawTriangle(tipX + tx * 1.5f + ox[kSegs] * 3.2f, tipY + ty * 1.5f + oy[kSegs] * 3.2f,
                              tipX + tx * 8.5f + ox[kSegs] * 6.4f, tipY + ty * 8.5f + oy[kSegs] * 6.4f,
                              tipX + tx * 5.0f + ox[kSegs] * 2.2f, tipY + ty * 5.0f + oy[kSegs] * 2.2f, dropSpark);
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

void InkEngineRenderer::DrawInkParkourEntity(const GameRect& r, float sx, float sy, float w, float h,
                                             float cx, float cy, float rawCamX, float rawCamY,
                                             float globalTime, float a, bool debugOverlay) const {
    auto drawTrackRail = [&](const Color4& railCol, const Color4& capCol) {
        if (std::fabs(r.orbitSpeed) > 0.001f && std::fabs(r.orbitRadius) > 0.5f) {
            const float ocx = r.baseX1 + w * 0.5f - rawCamX;
            const float ocy = r.baseY1 + h * 0.5f - rawCamY;
            const float rad = std::fabs(r.orbitRadius);
            const int segs = std::max(16, std::min(36, (int)std::round(rad * 0.42f)));
            constexpr float kTwoPi = 6.2831853f;
            const float step = kTwoPi / (float)segs;
            const float dashArc = step * 0.54f;
            for (int k = 0; k < segs; ++k) {
                const float a0 = (float)k * step;
                const float a1 = a0 + dashArc;
                const float px0 = ocx + std::sin(a0) * rad;
                const float py0 = ocy + std::cos(a0) * rad;
                const float px1 = ocx + std::sin(a1) * rad;
                const float py1 = ocy + std::cos(a1) * rad;
                const float sdx = px1 - px0;
                const float sdy = py1 - py0;
                const float slen = std::hypot(sdx, sdy);
                if (slen > 0.5f) {
                    WinPlatform::DrawRotatedQuad((px0 + px1) * 0.5f, (py0 + py1) * 0.5f,
                                                 slen, 2.0f, std::atan2(sdy, sdx) * kInkRadToDeg, railCol);
                }
            }
            const float rdx = cx - ocx;
            const float rdy = cy - ocy;
            const float rlen = std::hypot(rdx, rdy);
            if (rlen > 1.0f) {
                WinPlatform::DrawRotatedQuad((ocx + cx) * 0.5f, (ocy + cy) * 0.5f,
                                             rlen, 1.2f, std::atan2(rdy, rdx) * kInkRadToDeg,
                                             { railCol.r, railCol.g, railCol.b, railCol.a * 0.55f });
            }
            DrawInkCircleApprox(ocx, ocy, 8.5f, { 0.08f, 0.12f, 0.16f, 0.94f * a });
            DrawInkCircleApprox(ocx, ocy, 4.4f, capCol);
        }
        const int effDirX = r.resetOnLoopX ? (r.moveDirX == 0 ? 1 : r.moveDirX) : -(r.moveDirX == 0 ? 1 : r.moveDirX);
        const int effDirY = r.resetOnLoopY ? (r.moveDirY == 0 ? 1 : r.moveDirY) : -(r.moveDirY == 0 ? 1 : r.moveDirY);
        const bool hasX = (r.moveDurationX > 0.01f && std::fabs(r.moveVelX) > 0.1f);
        const bool hasY = (r.moveDurationY > 0.01f && std::fabs(r.moveVelY) > 0.1f);
        if (!hasX && !hasY) return;
        const float x0 = r.spawnX1 + w * 0.5f - rawCamX;
        const float y0 = r.spawnY1 + h * 0.5f - rawCamY;
        const float x1 = hasX ? (x0 + (float)effDirX * r.moveVelX * r.moveDurationX) : x0;
        const float y1 = hasY ? (y0 + (float)effDirY * r.moveVelY * r.moveDurationY) : y0;
        if (hasX && !hasY) {
            const float lx = std::min(x0, x1);
            WinPlatform::DrawQuad(lx, y0 - 1.2f, std::fabs(x1 - x0), 2.4f, railCol);
            WinPlatform::DrawQuad(x0 - 2.0f, y0 - 5.0f, 4.0f, 10.0f, capCol);
            WinPlatform::DrawQuad(x1 - 2.0f, y0 - 5.0f, 4.0f, 10.0f, capCol);
        } else if (hasY && !hasX) {
            const float ty = std::min(y0, y1);
            WinPlatform::DrawQuad(x0 - 1.2f, ty, 2.4f, std::fabs(y1 - y0), railCol);
            WinPlatform::DrawQuad(x0 - 5.0f, y0 - 2.0f, 10.0f, 4.0f, capCol);
            WinPlatform::DrawQuad(x0 - 5.0f, y1 - 2.0f, 10.0f, 4.0f, capCol);
        } else {
            const float dx = x1 - x0, dy = y1 - y0;
            const float len = std::hypot(dx, dy);
            if (len > 0.5f) {
                WinPlatform::DrawRotatedQuad((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, len, 2.4f,
                                             std::atan2(dy, dx) * kInkRadToDeg, railCol);
            }
            WinPlatform::DrawQuad(x0 - 3.0f, y0 - 3.0f, 6.0f, 6.0f, capCol);
            WinPlatform::DrawQuad(x1 - 3.0f, y1 - 3.0f, 6.0f, 6.0f, capCol);
        }
    };
    auto drawDashedBox = [&](float bx, float by, float bw, float bh, const Color4& col) {
        const float step = 8.0f;
        for (float x = bx; x < bx + bw; x += step) {
            float seg = std::min(4.0f, bx + bw - x);
            WinPlatform::DrawQuad(x, by, seg, 1.3f, col);
            WinPlatform::DrawQuad(x, by + bh - 1.3f, seg, 1.3f, col);
        }
        for (float y = by; y < by + bh; y += step) {
            float seg = std::min(4.0f, by + bh - y);
            WinPlatform::DrawQuad(bx, y, 1.3f, seg, col);
            WinPlatform::DrawQuad(bx + bw - 1.3f, y, 1.3f, seg, col);
        }
    };

    if (r.typeId == InkTid::kPogoSaw) {
        drawTrackRail({ 0.16f, 0.42f, 0.48f, 0.62f * a }, { 0.22f, 0.90f, 1.0f, 0.72f * a });
        const float rad = std::max(10.0f, r.hazardRadius);
        const float spinRate = (std::fabs(r.param1) > 1.0f) ? r.param1 : 220.0f;
        const float spin = globalTime * spinRate;
        DrawInkSoftHalo(cx, cy, rad * 1.48f, { 0.10f, 0.96f, 1.0f, 0.28f * a }, { 0.10f, 0.96f, 1.0f, 0.0f }, 16);
        const Color4 teethCol{ 0.82f, 0.96f, 1.0f, 0.98f * a };
        const Color4 rimCol{ 0.10f, 0.98f, 1.0f, 0.96f * a };
        for (int b = 0; b < 8; ++b) {
            const float angRad = (spin + (float)b * 45.0f) * kInkDegToRad;
            const float fx = std::cos(angRad), fy = std::sin(angRad);
            const float tx = -fy, ty = fx;
            const float b0x = cx + fx * (rad * 0.56f) - tx * (rad * 0.22f);
            const float b0y = cy + fy * (rad * 0.56f) - ty * (rad * 0.22f);
            const float b1x = cx + fx * (rad * 0.56f) + tx * (rad * 0.14f);
            const float b1y = cy + fy * (rad * 0.56f) + ty * (rad * 0.14f);
            const float apx = cx + fx * (rad * 1.18f) + tx * (rad * 0.22f);
            const float apy = cy + fy * (rad * 1.18f) + ty * (rad * 0.22f);
            WinPlatform::DrawTriangle(b0x, b0y, b1x, b1y, apx, apy, teethCol);
        }
        DrawInkCircleApprox(cx, cy, rad * 1.08f, rimCol);
        DrawInkCircleApprox(cx, cy, rad * 0.84f, { 0.11f, 0.15f, 0.20f, 0.98f * a });
        DrawInkCircleApprox(cx, cy, rad * 0.52f, { 0.96f, 0.16f, 0.12f, 0.99f * a });
        DrawInkCircleApprox(cx, cy, rad * 0.22f, { 1.0f, 0.68f, 0.28f, 0.98f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.1f, 0.98f, 1.0f, 0.7f });
        return;
    }

    if (r.typeId == InkTid::kArmoredPogoDrone) {
        drawTrackRail({ 0.16f, 0.36f, 0.42f, 0.46f * a }, { 0.20f, 0.86f, 0.96f, 0.58f * a });
        const float hitT = (r.mechTimer > 0.0f) ? std::min(1.0f, r.mechTimer / 0.18f) : 0.0f;
        const float dy = sy + hitT * 3.0f;
        const bool hitFlash = (hitT > 0.01f);
        const float flick = 0.78f + 0.22f * std::sin(globalTime * 34.0f + (float)r.uid);
        // Underside lethal crimson thruster plasma & 3 downward fang flames
        DrawInkSoftHalo(cx, dy + h + 2.0f, w * 0.46f, { 1.0f, 0.16f, 0.24f, 0.38f * flick * a },
                        { 1.0f, 0.08f, 0.14f, 0.0f }, 12);
        WinPlatform::DrawQuad(sx + 6.0f, dy + h - 4.5f, std::max(6.0f, w - 12.0f), 4.0f,
                              { 0.98f, 0.16f, 0.20f, 0.95f * flick * a });
        for (int k = -1; k <= 1; ++k) {
            const float fx = cx + (float)k * (w * 0.26f);
            WinPlatform::DrawTriangle(fx - 4.2f, dy + h - 2.5f, fx + 4.2f, dy + h - 2.5f,
                                      fx, dy + h + 4.5f + 1.2f * flick, { 0.98f, 0.18f, 0.14f, 0.94f * flick * a });
        }
        // Dark forged-steel hazard chassis & reinforced crimson side danger bars
        WinPlatform::DrawGradientQuad(sx + 2.0f, dy + 6.0f, std::max(6.0f, w - 4.0f), std::max(6.0f, h - 9.0f),
                                      { 0.16f, 0.20f, 0.26f, 0.98f * a }, { 0.07f, 0.09f, 0.13f, 0.98f * a });
        WinPlatform::DrawQuad(sx, dy + 5.0f, 4.5f, std::max(6.0f, h - 8.0f), { 0.28f, 0.34f, 0.40f, 0.98f * a });
        WinPlatform::DrawQuad(sx + w - 4.5f, dy + 5.0f, 4.5f, std::max(6.0f, h - 8.0f), { 0.28f, 0.34f, 0.40f, 0.98f * a });
        WinPlatform::DrawQuad(sx, dy + 6.0f, 2.4f, std::max(5.0f, h - 9.0f), { 0.96f, 0.16f, 0.16f, 0.98f * a });
        WinPlatform::DrawQuad(sx + w - 2.4f, dy + 6.0f, 2.4f, std::max(5.0f, h - 9.0f), { 0.96f, 0.16f, 0.16f, 0.98f * a });
        // Menacing glowing crimson hazard core / visor eye (matches PogoSaw center warning core)
        WinPlatform::DrawQuad(cx - 12.0f, dy + 8.5f, 24.0f, 6.2f, { 0.06f, 0.06f, 0.09f, 0.96f * a });
        WinPlatform::DrawQuad(cx - 10.5f, dy + 9.6f, 21.0f, 4.0f, { 0.96f, 0.16f, 0.12f, 0.98f * flick * a });
        WinPlatform::DrawQuad(cx - 6.0f, dy + 10.8f, 12.0f, 1.6f, { 1.0f, 0.72f, 0.28f, 0.98f * a });
        // Top mounting rail + row of 6 sharp silver-cyan metallic dorsal spikes (pogoable, NOT walkable!)
        const Color4 capCol = hitFlash ? Color4{ 1.0f, 0.96f, 0.58f, 1.0f * a }
                                       : Color4{ 0.10f, 0.98f, 1.0f, 0.99f * a };
        const Color4 bladeLight = hitFlash ? Color4{ 1.0f, 0.98f, 0.72f, 1.0f * a }
                                           : Color4{ 0.88f, 0.98f, 1.0f, 0.99f * a };
        const Color4 spikeOutline{ 0.07f, 0.11f, 0.15f, 0.98f * a };
        constexpr int kSpikes = 6;
        const float spStep = (w - 2.0f) / (float)kSpikes;
        for (int k = 0; k < kSpikes; ++k) {
            const float lx = sx + 1.0f + (float)k * spStep;
            const float rx = lx + spStep;
            const float mx = (lx + rx) * 0.5f;
            const float tipY = dy - 5.5f;
            const float baseY = dy + 3.5f;
            WinPlatform::DrawTriangle(lx - 0.6f, baseY, rx + 0.6f, baseY, mx, tipY - 1.0f, spikeOutline);
            WinPlatform::DrawTriangle(lx + 0.7f, baseY, mx, baseY, mx, tipY, bladeLight);
            WinPlatform::DrawTriangle(mx, baseY, rx - 0.7f, baseY, mx, tipY, capCol);
        }
        WinPlatform::DrawQuad(sx, dy + 2.5f, w, 3.6f, { 0.10f, 0.14f, 0.19f, 0.98f * a });
        WinPlatform::DrawQuad(sx + 1.0f, dy + 3.2f, std::max(2.0f, w - 2.0f), 1.6f, capCol);
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 0.12f, 0.98f, 1.0f, 0.7f });
        return;
    }

    if (r.typeId == InkTid::kPogoNode) {
        const float dim = std::min(w, h);
        if (!r.active) {
            const float total = (r.param1 > 0.2f) ? r.param1 : 2.5f;
            const float prog = std::max(0.0f, std::min(1.0f, 1.0f - r.respawnTimer / total));
            const Color4 ghost{ 0.14f, 0.94f, 0.30f, (0.20f + 0.45f * prog) * a };
            const float offset = dim * (0.62f - 0.24f * prog);
            for (int k = 0; k < 4; ++k) {
                const float deg = 45.0f + (float)k * 90.0f;
                const float rad = deg * kInkDegToRad;
                const float sxk = cx + std::cos(rad) * offset;
                const float syk = cy + std::sin(rad) * offset;
                WinPlatform::DrawRotatedQuad(sxk, syk, dim * 0.28f, dim * 0.15f, deg + 90.0f, ghost);
            }
            // Faint reforming center '^' bounce chevron
            WinPlatform::DrawRotatedQuad(cx - dim * 0.09f, cy, dim * 0.24f, 1.8f, -38.0f, ghost);
            WinPlatform::DrawRotatedQuad(cx + dim * 0.09f, cy, dim * 0.24f, 1.8f,  38.0f, ghost);
            return;
        }
        const float bob = std::sin(globalTime * 4.4f + (float)r.uid) * 2.2f;
        const float ny = cy + bob;
        const float gap = dim * 0.38f + 0.7f * std::sin(globalTime * 4.8f + (float)r.uid);
        // Fragile 1-use pogo bounce: 4-split floating emerald shell plates + cracked glass core + gold '^' chevron
        DrawInkSoftHalo(cx, ny, dim * 1.02f, { 0.14f, 0.96f, 0.30f, 0.30f * a }, { 0.14f, 0.96f, 0.30f, 0.0f }, 16);
        // Translucent cracked inner glass diamond
        WinPlatform::DrawRotatedQuad(cx, ny, dim * 0.58f, dim * 0.58f, 45.0f, { 0.06f, 0.20f, 0.11f, 0.88f * a });
        WinPlatform::DrawRotatedQuad(cx - 1.2f, ny + 1.0f, dim * 0.54f, 1.4f, 34.0f, { 0.04f, 0.12f, 0.06f, 0.95f * a });
        WinPlatform::DrawRotatedQuad(cx + 2.0f, ny - 2.2f, dim * 0.32f, 1.2f, -40.0f, { 0.04f, 0.12f, 0.06f, 0.90f * a });
        // 4 detached floating emerald shell plates around diagonal corners
        const Color4 shellBack{ 0.05f, 0.16f, 0.08f, 0.96f * a };
        const Color4 shellFace{ 0.14f, 0.96f, 0.28f, 0.98f * a };
        for (int k = 0; k < 4; ++k) {
            const float deg = 45.0f + (float)k * 90.0f;
            const float rad = deg * kInkDegToRad;
            const float sxk = cx + std::cos(rad) * gap;
            const float syk = ny + std::sin(rad) * gap;
            WinPlatform::DrawRotatedQuad(sxk, syk, dim * 0.38f, dim * 0.22f, deg + 90.0f, shellBack);
            WinPlatform::DrawRotatedQuad(sxk, syk, dim * 0.30f, dim * 0.15f, deg + 90.0f, shellFace);
        }
        // Bold glowing warm-gold upward bounce chevron ('^') dead-center
        const float chArm = dim * 0.34f;
        const float chOffX = chArm * 0.32f;
        const Color4 chCol{ 1.0f, 0.95f, 0.62f, 0.99f * a };
        WinPlatform::DrawRotatedQuad(cx - chOffX, ny - 0.5f, chArm + 2.0f, 4.4f, -38.0f, shellBack);
        WinPlatform::DrawRotatedQuad(cx + chOffX, ny - 0.5f, chArm + 2.0f, 4.4f,  38.0f, shellBack);
        WinPlatform::DrawRotatedQuad(cx - chOffX, ny - 0.5f, chArm, 2.6f, -38.0f, chCol);
        WinPlatform::DrawRotatedQuad(cx + chOffX, ny - 0.5f, chArm, 2.6f,  38.0f, chCol);
        return;
    }

    if (r.typeId == InkTid::kCrumbleWall) {
        if (!r.active) {
            const float total = (r.param2 > 0.2f) ? r.param2 : 3.0f;
            const float prog = std::max(0.0f, std::min(1.0f, 1.0f - r.respawnTimer / total));
            drawDashedBox(sx, sy, w, h, { 0.18f, 0.88f, 1.0f, (0.20f + 0.34f * prog) * a });
            return;
        }
        const bool crumbling = (r.crumbleTimer > 0.0f);
        const float jx = crumbling ? (std::sin(globalTime * 68.0f + (float)r.uid) * 1.8f) : 0.0f;
        const float wx = sx + jx;
        const Color4 gripCol = crumbling ? Color4{ 1.0f, 0.34f, 0.56f, 0.98f * a }
                                         : Color4{ 0.16f, 0.96f, 1.0f, 0.92f * a };
        WinPlatform::DrawGradientQuad(wx, sy, w, h,
                                      crumbling ? Color4{ 0.26f, 0.16f, 0.22f, 0.98f * a } : Color4{ 0.14f, 0.22f, 0.28f, 0.98f * a },
                                      crumbling ? Color4{ 0.16f, 0.08f, 0.12f, 0.98f * a } : Color4{ 0.07f, 0.11f, 0.16f, 0.98f * a });
        // Left & right glowing climb grip ridges
        for (float ry = sy + 6.0f; ry < sy + h - 8.0f; ry += 12.0f) {
            WinPlatform::DrawQuad(wx, ry, 3.0f, 6.0f, gripCol);
            WinPlatform::DrawQuad(wx + w - 3.0f, ry, 3.0f, 6.0f, gripCol);
        }
        // Crack fracture lines
        const Color4 crackCol = crumbling ? Color4{ 1.0f, 0.68f, 0.26f, 0.98f * a }
                                          : Color4{ 0.42f, 0.88f, 0.96f, 0.42f * a };
        WinPlatform::DrawRotatedQuad(wx + w * 0.5f, sy + h * 0.34f, w * 0.95f, crumbling ? 2.1f : 1.1f, 34.0f, crackCol);
        WinPlatform::DrawRotatedQuad(wx + w * 0.5f, sy + h * 0.66f, w * 0.95f, crumbling ? 2.1f : 1.1f, -32.0f, crackCol);
        DrawWireBox(wx, sy, w, h, gripCol);
        return;
    }

    if (r.typeId == InkTid::kUpdraftVent) {
        const Color4 baseCol = r.mechOn ? Color4{ 0.12f, 0.96f, 1.0f, 0.96f * a }
                                        : Color4{ 0.42f, 0.22f, 0.26f, 0.80f * a };
        if (r.mechOn) {
            WinPlatform::DrawGradientQuad(sx, sy, w, h,
                                          { 0.10f, 0.88f, 0.96f, 0.03f * a },
                                          { 0.12f, 0.96f, 0.86f, 0.16f * a });
            // Faint side boundary guide ticks
            WinPlatform::DrawQuad(sx, sy + 6.0f, 1.2f, std::max(4.0f, h - 16.0f), { 0.14f, 0.96f, 1.0f, 0.28f * a });
            WinPlatform::DrawQuad(sx + w - 1.2f, sy + 6.0f, 1.2f, std::max(4.0f, h - 16.0f), { 0.14f, 0.96f, 1.0f, 0.28f * a });
            // Rising calligraphic streaks & chevrons scrolling upward at 145 px/s
            const float usableH = std::max(24.0f, h - 12.0f);
            for (int k = 0; k < 4; ++k) {
                const float off = std::fmod(globalTime * 145.0f + (float)k * (usableH * 0.25f), usableH);
                const float wy = sy + usableH - off;
                const float fade = std::min(1.0f, off / 22.0f) * std::min(1.0f, (usableH - off) / 26.0f);
                const float chevX = sx + w * (0.28f + 0.44f * (float)(k & 1));
                WinPlatform::DrawRotatedQuad(chevX - 4.0f, wy, 9.0f, 1.5f, -34.0f, { 0.36f, 1.0f, 0.96f, 0.62f * fade * a });
                WinPlatform::DrawRotatedQuad(chevX + 4.0f, wy, 9.0f, 1.5f,  34.0f, { 0.36f, 1.0f, 0.96f, 0.62f * fade * a });
                const float stX = sx + 8.0f + std::fmod((float)k * 21.0f + 9.0f, std::max(10.0f, w - 16.0f));
                WinPlatform::DrawQuad(stX, wy - 6.0f, 1.4f, 20.0f, { 0.68f, 1.0f, 0.98f, 0.40f * fade * a });
            }
        }
        // Floor grille housing
        WinPlatform::DrawQuad(sx - 2.0f, sy + h - 10.0f, w + 4.0f, 10.0f, { 0.08f, 0.12f, 0.16f, 0.98f * a });
        const int slots = std::max(3, (int)(w / 14.0f));
        const float sStep = (w - 8.0f) / (float)slots;
        for (int k = 0; k < slots; ++k) {
            WinPlatform::DrawQuad(sx + 4.0f + (float)k * sStep, sy + h - 7.5f, std::max(3.0f, sStep - 4.0f), 3.6f, baseCol);
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, baseCol);
        return;
    }

    if (r.typeId == InkTid::kSlashLever) {
        const Color4 glow = r.buttonPressed ? Color4{ 0.12f, 0.98f, 1.0f, 0.98f * a }
                                            : Color4{ 1.0f, 0.32f, 0.24f, 0.98f * a };
        DrawInkSoftHalo(cx, cy, 20.0f, { glow.r, glow.g, glow.b, 0.28f * a }, { glow.r, glow.g, glow.b, 0.0f }, 12);
        const float deg = r.buttonPressed ? 35.0f : -35.0f;
        const float rad = deg * kInkDegToRad;
        // Lever shaft & glowing orb tip
        WinPlatform::DrawRotatedQuad(cx + std::sin(rad) * 6.0f, cy - std::cos(rad) * 6.0f, 3.6f, 18.0f, deg, glow);
        DrawInkCircleApprox(cx + std::sin(rad) * 14.0f, cy - std::cos(rad) * 14.0f, 5.2f, { 1.0f, 0.98f, 0.92f, 0.98f * a });
        // Base metallic shrine housing
        WinPlatform::DrawQuad(cx - 10.0f, cy + 4.0f, 20.0f, 8.0f, { 0.14f, 0.18f, 0.24f, 0.98f * a });
        WinPlatform::DrawQuad(cx - 8.0f, cy + 5.5f, 16.0f, 2.2f, glow);
        DrawInkCircleApprox(cx, cy + 4.0f, 4.5f, { 0.26f, 0.34f, 0.42f, 0.98f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, glow);
        return;
    }

    if (r.typeId == InkTid::kDominoTile) {
        if (!r.active) {
            const float total = (r.orbitPhase > 0.2f) ? r.orbitPhase : 3.2f;
            const float prog = std::max(0.0f, std::min(1.0f, 1.0f - r.respawnTimer / total));
            drawDashedBox(sx, sy, w, h, { 1.0f, 0.56f, 0.24f, (0.18f + 0.32f * prog) * a });
            return;
        }
        const bool falling = (r.crumbleTimer > 0.0f);
        const float totalCol = (r.param2 > 0.05f) ? r.param2 : 0.26f;
        const float frac = falling ? std::max(0.0f, std::min(1.0f, 1.0f - r.crumbleTimer / totalCol)) : 0.0f;
        const float jx = falling ? (std::sin(globalTime * 72.0f + (float)r.uid) * 1.4f) : 0.0f;
        const float ty = sy + frac * 4.0f;
        const Color4 seamCol = falling ? Color4{ 1.0f, 0.28f, 0.14f, 0.98f * a }
                                       : Color4{ 1.0f, 0.72f, 0.24f, 0.92f * a };
        WinPlatform::DrawGradientQuad(sx + jx, ty, w, h,
                                      falling ? Color4{ 0.36f, 0.14f, 0.12f, 0.98f * a } : Color4{ 0.18f, 0.24f, 0.30f, 0.98f * a },
                                      falling ? Color4{ 0.20f, 0.08f, 0.08f, 0.98f * a } : Color4{ 0.08f, 0.11f, 0.15f, 0.98f * a });
        WinPlatform::DrawQuad(sx + jx, ty, w, 2.8f, seamCol);
        WinPlatform::DrawRotatedQuad(cx + jx - 2.4f, ty + h * 0.56f, 6.0f, 1.2f,  32.0f, seamCol);
        WinPlatform::DrawRotatedQuad(cx + jx + 2.4f, ty + h * 0.56f, 6.0f, 1.2f, -32.0f, seamCol);
        DrawWireBox(sx + jx, ty, w, h, { 0.08f, 0.10f, 0.14f, 0.96f * a });
        return;
    }

    if (r.typeId == InkTid::kCheckpoint) {
        const bool lit = r.buttonPressed;
        const float bob = std::sin(globalTime * 4.0f + (float)r.uid) * (lit ? 2.6f : 1.2f);
        const Color4 accent = lit ? Color4{ 1.0f, 0.88f, 0.30f, 0.98f * a }
                                  : Color4{ 0.82f, 0.24f, 0.32f, 0.88f * a };
        // Rising golden-cyan beacon halo when active
        if (lit) {
            DrawInkSoftHalo(cx, sy + 12.0f + bob, 26.0f, { 1.0f, 0.86f, 0.34f, 0.36f * a },
                            { 0.12f, 0.96f, 1.0f, 0.0f }, 16);
            WinPlatform::DrawGradientQuad(cx - 5.0f, sy - 22.0f, 10.0f, 34.0f,
                                          { 0.14f, 0.98f, 1.0f, 0.0f }, { 1.0f, 0.90f, 0.42f, 0.28f * a });
        }
        // Shrine pedestal & pillar
        WinPlatform::DrawQuad(cx - 11.0f, sy + h - 6.0f, 22.0f, 6.0f, { 0.10f, 0.14f, 0.18f, 0.98f * a });
        WinPlatform::DrawQuad(cx - 3.6f, sy + 14.0f, 7.2f, std::max(8.0f, h - 20.0f), { 0.14f, 0.19f, 0.24f, 0.98f * a });
        WinPlatform::DrawQuad(cx - 1.4f, sy + 16.0f, 2.8f, std::max(6.0f, h - 24.0f), accent);
        WinPlatform::DrawQuad(cx - 8.5f, sy + 18.0f, 17.0f, 3.0f, { 0.12f, 0.16f, 0.22f, 0.98f * a });
        // Floating diamond crystal above pillar + orbiting micro-runes
        WinPlatform::DrawRotatedQuad(cx, sy + 10.0f + bob, 13.0f, 13.0f, 45.0f, { 0.08f, 0.12f, 0.16f, 0.98f * a });
        WinPlatform::DrawRotatedQuad(cx, sy + 10.0f + bob, 9.6f, 9.6f, 45.0f, accent);
        WinPlatform::DrawRotatedQuad(cx, sy + 10.0f + bob, 4.6f, 4.6f, 45.0f,
                                     lit ? Color4{ 0.16f, 0.98f, 1.0f, 1.0f * a }
                                         : Color4{ 0.98f, 0.72f, 0.72f, 0.92f * a });
        for (int ok = 0; ok < 2; ++ok) {
            const float oa = globalTime * (lit ? 2.8f : 1.4f) + (float)ok * kInkPi;
            const float ox = cx + std::cos(oa) * 11.5f;
            const float oy = sy + 10.0f + bob + std::sin(oa) * 4.5f;
            WinPlatform::DrawRotatedQuad(ox, oy, 2.8f, 2.8f, 45.0f, lit ? Color4{ 0.24f, 0.98f, 1.0f, 0.92f * a } : accent);
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, accent);
        return;
    }

    if (r.typeId == InkTid::kRetractSpikes) {
        const float phase = r.mechTimer;
        const bool telegraph = (phase >= 0.41f && phase < 0.61f);
        const bool extended = r.mechOn;
        const float blink = 0.55f + 0.45f * std::sin(globalTime * 48.0f);
        float ext = 0.14f;
        if (extended) {
            ext = std::min(1.0f, 0.36f + ((phase - 0.61f) / 0.045f) * 0.64f);
        } else if (telegraph) {
            ext = 0.36f + 0.06f * std::sin(globalTime * 48.0f);
        }
        const Color4 baseSteel{ 0.10f, 0.14f, 0.18f, 0.98f * a };
        const Color4 statusCol = extended ? Color4{ 1.0f, 0.18f, 0.18f, 0.98f * a }
                               : (telegraph ? Color4{ 1.0f, 0.42f, 0.14f, blink * a }
                                            : Color4{ 0.28f, 0.58f, 0.68f, 0.72f * a });
        const Color4 bladeRoot = extended ? Color4{ 0.08f, 0.09f, 0.10f, 0.98f * a }
                                          : Color4{ 0.20f, 0.26f, 0.32f, 0.92f * a };
        const Color4 bladeTip  = extended ? Color4{ 0.96f, 0.16f, 0.12f, 0.99f * a }
                               : (telegraph ? Color4{ 1.0f, 0.46f, 0.14f, (0.68f + 0.32f * blink) * a }
                                            : Color4{ 0.46f, 0.58f, 0.66f, 0.76f * a });
        const bool horiz = (w >= h);
        if (horiz) {
            const bool down = r.flipY;
            const int cnt = std::max(2, (int)std::round(w / 11.0f));
            const float step = w / (float)cnt;
            const float baseLen = std::max(8.0f, h * 0.95f) * ext;
            const float baseY = down ? sy : (sy + h);
            const float dirY = down ? 1.0f : -1.0f;
            if (extended) {
                WinPlatform::DrawQuad(sx, down ? (sy + h - 4.0f) : sy, w, 4.0f, { 0.96f, 0.18f, 0.14f, 0.22f * a });
            } else if (telegraph) {
                WinPlatform::DrawQuad(sx, baseY + (down ? 1.0f : -6.0f), w, 5.0f, { 1.0f, 0.36f, 0.12f, 0.34f * blink * a });
            }
            for (int k = 0; k < cnt; ++k) {
                const float lx = sx + (float)k * step;
                const float rx = lx + step;
                const float apexX = lx + step * 0.5f + ((k & 1) ? 1.1f : -1.1f) * ext;
                const float apexY = baseY + dirY * baseLen;
                const float b0x = lx + step * 0.10f;
                const float b1x = rx - step * 0.10f;
                WinPlatform::DrawTriangle(b0x, baseY, b1x, baseY, apexX, apexY, bladeRoot);
                const float t0x = b0x + (apexX - b0x) * 0.48f;
                const float t1x = b1x + (apexX - b1x) * 0.48f;
                const float tY  = baseY + dirY * baseLen * 0.48f;
                WinPlatform::DrawTriangle(t0x, tY, t1x, tY, apexX, apexY, bladeTip);
            }
            const float plateY = down ? sy : (sy + h - 3.6f);
            WinPlatform::DrawQuad(sx - 1.0f, plateY, w + 2.0f, 3.6f, baseSteel);
            WinPlatform::DrawQuad(sx + 2.0f, plateY + 1.0f, std::max(2.0f, w - 4.0f), 1.5f, statusCol);
        } else {
            const bool right = r.flipX;
            const int cnt = std::max(2, (int)std::round(h / 11.0f));
            const float step = h / (float)cnt;
            const float baseLen = std::max(8.0f, w * 0.95f) * ext;
            const float baseX = right ? sx : (sx + w);
            const float dirX = right ? 1.0f : -1.0f;
            if (extended) {
                WinPlatform::DrawQuad(right ? (sx + w - 4.0f) : sx, sy, 4.0f, h, { 0.96f, 0.18f, 0.14f, 0.22f * a });
            } else if (telegraph) {
                WinPlatform::DrawQuad(baseX + (right ? 1.0f : -6.0f), sy, 5.0f, h, { 1.0f, 0.36f, 0.12f, 0.34f * blink * a });
            }
            for (int k = 0; k < cnt; ++k) {
                const float ty = sy + (float)k * step;
                const float by = ty + step;
                const float apexX = baseX + dirX * baseLen;
                const float apexY = ty + step * 0.5f + ((k & 1) ? 1.1f : -1.1f) * ext;
                const float b0y = ty + step * 0.10f;
                const float b1y = by - step * 0.10f;
                WinPlatform::DrawTriangle(baseX, b0y, baseX, b1y, apexX, apexY, bladeRoot);
                const float t0y = b0y + (apexY - b0y) * 0.48f;
                const float t1y = b1y + (apexY - b1y) * 0.48f;
                const float tX  = baseX + dirX * baseLen * 0.48f;
                WinPlatform::DrawTriangle(tX, t0y, tX, t1y, apexX, apexY, bladeTip);
            }
            const float plateX = right ? sx : (sx + w - 3.6f);
            WinPlatform::DrawQuad(plateX, sy - 1.0f, 3.6f, h + 2.0f, baseSteel);
            WinPlatform::DrawQuad(plateX + 1.0f, sy + 2.0f, 1.5f, std::max(2.0f, h - 4.0f), statusCol);
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, statusCol);
        return;
    }

    if (r.typeId == InkTid::kDashCrystal) {
        const float dim = std::min(w, h);
        if (!r.active) {
            const float total = (r.param1 > 0.2f) ? r.param1 : 2.2f;
            const float prog = std::max(0.0f, std::min(1.0f, 1.0f - r.respawnTimer / total));
            const Color4 ghost{ 0.14f, 0.94f, 0.30f, (0.20f + 0.40f * prog) * a };
            drawDashedBox(sx + 3.0f, sy + 2.0f, w - 6.0f, h - 4.0f, ghost);
            const float sc = 0.45f + 0.55f * prog;
            // Reforming ghost wings + vertical kite-crystal
            WinPlatform::DrawTriangle(cx - dim * 0.30f * sc, cy, cx - dim * 0.74f * sc, cy - dim * 0.28f * sc, cx - dim * 0.56f * sc, cy + dim * 0.16f * sc, ghost);
            WinPlatform::DrawTriangle(cx + dim * 0.30f * sc, cy, cx + dim * 0.74f * sc, cy - dim * 0.28f * sc, cx + dim * 0.56f * sc, cy + dim * 0.16f * sc, ghost);
            WinPlatform::DrawTriangle(cx, cy - dim * 0.42f * sc, cx - dim * 0.28f * sc, cy, cx + dim * 0.28f * sc, cy, ghost);
            WinPlatform::DrawTriangle(cx, cy + dim * 0.42f * sc, cx - dim * 0.28f * sc, cy, cx + dim * 0.28f * sc, cy, ghost);
            return;
        }
        const float bob = std::sin(globalTime * 4.8f + (float)r.uid) * 2.5f;
        const float flap = std::sin(globalTime * 5.8f + (float)r.uid) * 2.2f;
        const float ny = cy + bob;
        const Color4 wingOutline{ 0.05f, 0.16f, 0.08f, 0.96f * a };
        const Color4 wingFill{ 0.14f, 0.96f, 0.28f, 0.96f * a };
        const Color4 wingGold{ 1.0f, 0.90f, 0.42f, 0.94f * a };
        DrawInkSoftHalo(cx, ny, dim * 1.15f, { 0.14f, 0.96f, 0.32f, 0.36f * a }, { 0.14f, 0.96f, 0.32f, 0.0f }, 16);
        // Sweeping twin outstretched feathered wings (left & right)
        WinPlatform::DrawTriangle(cx - dim * 0.22f, ny - dim * 0.06f,
                                  cx - dim * 0.88f, ny - dim * 0.42f + flap,
                                  cx - dim * 0.54f, ny + dim * 0.26f + flap * 0.5f, wingOutline);
        WinPlatform::DrawTriangle(cx - dim * 0.24f, ny - dim * 0.04f,
                                  cx - dim * 0.82f, ny - dim * 0.36f + flap,
                                  cx - dim * 0.52f, ny + dim * 0.20f + flap * 0.5f, wingFill);
        WinPlatform::DrawTriangle(cx - dim * 0.26f, ny - dim * 0.02f,
                                  cx - dim * 0.62f, ny - dim * 0.20f + flap * 0.7f,
                                  cx - dim * 0.44f, ny + dim * 0.08f + flap * 0.4f, wingGold);
        WinPlatform::DrawTriangle(cx + dim * 0.22f, ny - dim * 0.06f,
                                  cx + dim * 0.88f, ny - dim * 0.42f + flap,
                                  cx + dim * 0.54f, ny + dim * 0.26f + flap * 0.5f, wingOutline);
        WinPlatform::DrawTriangle(cx + dim * 0.24f, ny - dim * 0.04f,
                                  cx + dim * 0.82f, ny - dim * 0.36f + flap,
                                  cx + dim * 0.52f, ny + dim * 0.20f + flap * 0.5f, wingFill);
        WinPlatform::DrawTriangle(cx + dim * 0.26f, ny - dim * 0.02f,
                                  cx + dim * 0.62f, ny - dim * 0.20f + flap * 0.7f,
                                  cx + dim * 0.44f, ny + dim * 0.08f + flap * 0.4f, wingGold);
        // Dark crisp outer kite silhouette for razor clarity on golden sky
        WinPlatform::DrawTriangle(cx, ny - dim * 0.62f, cx - dim * 0.42f, ny, cx + dim * 0.42f, ny, wingOutline);
        WinPlatform::DrawTriangle(cx, ny + dim * 0.62f, cx - dim * 0.42f, ny, cx + dim * 0.42f, ny, wingOutline);
        // Lush emerald faceted crystal body
        WinPlatform::DrawTriangle(cx, ny - dim * 0.50f, cx - dim * 0.32f, ny, cx, ny, { 0.22f, 1.0f, 0.36f, 0.98f * a });
        WinPlatform::DrawTriangle(cx, ny - dim * 0.50f, cx, ny, cx + dim * 0.32f, ny, { 0.08f, 0.80f, 0.20f, 0.98f * a });
        WinPlatform::DrawTriangle(cx, ny + dim * 0.50f, cx - dim * 0.32f, ny, cx, ny, { 0.12f, 0.90f, 0.24f, 0.98f * a });
        WinPlatform::DrawTriangle(cx, ny + dim * 0.50f, cx, ny, cx + dim * 0.32f, ny, { 0.06f, 0.64f, 0.16f, 0.98f * a });
        // Warm white-gold core diamond
        WinPlatform::DrawRotatedQuad(cx, ny, dim * 0.26f, dim * 0.26f, 45.0f, { 1.0f, 0.96f, 0.68f, 0.98f * a });
        return;
    }

    if (r.typeId == InkTid::kFlipPlatform) {
        const bool warning = (!r.mechOn) && ((r.param1 > 0.1f) ? (r.mechTimer >= 0.44f && r.mechTimer < 0.58f)
                                                               : (r.crumbleTimer > 0.0f));
        const float shakeX = warning ? std::sin(globalTime * 72.0f) * 1.8f : 0.0f;
        const float fx = sx + shakeX;
        const int spikeCount = std::max(3, std::min(9, (int)std::round(w / 14.0f)));
        const float sw = w / (float)spikeCount;
        if (!r.mechOn) {
            // Safe face UP: dark amethyst carved slab + bright lavender/flashing top rail + downward crystal tips underneath
            const float pulse = 0.55f + 0.45f * std::sin(globalTime * 38.0f);
            const Color4 topCol = warning ? Color4{ 1.0f, 0.22f, 0.62f, (0.82f + 0.18f * pulse) * a }
                                          : Color4{ 0.92f, 0.30f, 1.0f, 0.98f * a };
            WinPlatform::DrawGradientQuad(fx, sy, w, h,
                                          { 0.20f, 0.14f, 0.34f, 0.98f * a },
                                          { 0.10f, 0.08f, 0.20f, 0.98f * a });
            WinPlatform::DrawQuad(fx, sy, w, 3.8f, topCol);
            WinPlatform::DrawQuad(fx, sy + h - 2.2f, w, 2.2f, { 0.86f, 0.24f, 0.94f, 0.92f * a });
            for (int k = 0; k < spikeCount; ++k) {
                float lx = fx + (float)k * sw;
                WinPlatform::DrawTriangle(lx + 2.0f, sy + h, lx + sw - 2.0f, sy + h,
                                          lx + sw * 0.5f, sy + h + 7.5f,
                                          { 0.94f, 0.34f, 1.0f, (warning ? 0.98f : 0.86f) * a });
            }
        } else {
            // Flipped 180°: inverted dark chassis + crimson danger core + sharp upward pogoable crystal spikes
            WinPlatform::DrawGradientQuad(fx, sy + 2.0f, w, h - 2.0f,
                                          { 0.16f, 0.12f, 0.24f, 0.98f * a },
                                          { 0.08f, 0.06f, 0.14f, 0.98f * a });
            WinPlatform::DrawQuad(fx + 2.0f, sy + h * 0.45f, std::max(0.0f, w - 4.0f), 3.0f,
                                  { 0.96f, 0.16f, 0.24f, 0.96f * a });
            for (int k = 0; k < spikeCount; ++k) {
                float lx = fx + (float)k * sw;
                float mx = lx + sw * 0.5f;
                WinPlatform::DrawTriangle(lx + 1.0f, sy + 3.0f, lx + sw - 1.0f, sy + 3.0f, mx, sy - 9.0f,
                                          { 0.78f, 0.96f, 1.0f, 0.98f * a });
                WinPlatform::DrawTriangle(lx + sw * 0.35f, sy + 3.0f, lx + sw - 1.0f, sy + 3.0f, mx, sy - 9.0f,
                                          { 0.90f, 0.46f, 1.0f, 0.92f * a });
            }
        }
        return;
    }

    if (r.typeId == InkTid::kRhythmBlock) {
        const bool isGroupB = (r.param2 >= 0.5f);
        const Color4 baseCol = isGroupB ? Color4{ 1.0f, 0.22f, 0.64f, 1.0f }
                                        : Color4{ 0.10f, 0.92f, 1.0f, 1.0f };
        const float loc = r.mechTimer; // 0..0.5 solid, 0.5..1.0 ghosted
        if (r.isSolid) {
            const bool warn = (loc >= 0.36f && loc < 0.50f);
            const float pulse = 0.55f + 0.45f * std::sin(globalTime * 40.0f);
            const Color4 borderCol = warn ? Color4{ 1.0f, 0.94f, 0.58f, (0.72f + 0.28f * pulse) * a }
                                          : Color4{ baseCol.r, baseCol.g, baseCol.b, 0.98f * a };
            WinPlatform::DrawGradientQuad(sx, sy, w, h,
                                          { 0.12f, 0.16f, 0.23f, 0.98f * a },
                                          { 0.06f, 0.09f, 0.14f, 0.98f * a });
            // Crisp 2px colored rhythm frame
            WinPlatform::DrawQuad(sx, sy, w, 2.0f, borderCol);
            WinPlatform::DrawQuad(sx, sy + h - 2.0f, w, 2.0f, borderCol);
            WinPlatform::DrawQuad(sx, sy, 2.0f, h, borderCol);
            WinPlatform::DrawQuad(sx + w - 2.0f, sy, 2.0f, h, borderCol);
            // Beat depletion progress strip inside block
            const float rem = std::max(0.0f, std::min(1.0f, 1.0f - loc * 2.0f));
            if (w >= h) {
                WinPlatform::DrawQuad(sx + 4.0f, sy + 4.0f, std::max(0.0f, (w - 8.0f) * rem), 3.0f,
                                      { baseCol.r, baseCol.g, baseCol.b, 0.84f * a });
            } else {
                const float ph = std::max(0.0f, (h - 8.0f) * rem);
                WinPlatform::DrawQuad(sx + 4.0f, sy + h - 4.0f - ph, 3.0f, ph,
                                      { baseCol.r, baseCol.g, baseCol.b, 0.84f * a });
            }
        } else {
            const bool preMat = (loc >= 0.86f);
            const float ghostA = preMat ? (0.64f + 0.30f * std::sin(globalTime * 42.0f)) : 0.38f;
            const Color4 gCol{ baseCol.r, baseCol.g, baseCol.b, ghostA * a };
            WinPlatform::DrawQuad(sx + 1.0f, sy + 1.0f, w - 2.0f, h - 2.0f, { baseCol.r, baseCol.g, baseCol.b, (preMat ? 0.16f : 0.05f) * a });
            drawDashedBox(sx, sy, w, h, gCol);
            // Crisp corner L-ticks for readability against pale sky
            const float tl = std::min(6.0f, std::min(w, h) * 0.35f);
            WinPlatform::DrawQuad(sx, sy, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx, sy, 1.8f, tl, gCol);
            WinPlatform::DrawQuad(sx + w - tl, sy, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx + w - 1.8f, sy, 1.8f, tl, gCol);
            WinPlatform::DrawQuad(sx, sy + h - 1.8f, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx, sy + h - tl, 1.8f, tl, gCol);
            WinPlatform::DrawQuad(sx + w - tl, sy + h - 1.8f, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx + w - 1.8f, sy + h - tl, 1.8f, tl, gCol);
        }
        return;
    }

    // =========================================================================
    // Modular Puzzle Suite (tid 937..944) — Crisp dark-ink outlines & readability
    // =========================================================================
    if (r.typeId == InkTid::kPrismMirror) {
        const int aIdx = ((int)std::round(r.param1)) & 3;
        const float deg = (float)aIdx * 45.0f;
        const float flash = std::min(1.0f, r.mechTimer * 4.5f);
        const Color4 inkRim{ 0.05f, 0.06f, 0.09f, 0.98f * a };
        const Color4 frameCol{ 0.18f, 0.24f, 0.30f, 0.96f * a };
        const Color4 glassCol = flash > 0.05f
            ? Color4{ 0.94f, 0.98f, 1.0f, 0.98f * a }
            : Color4{ 0.18f, 0.80f, 0.98f, 0.96f * a };
        DrawInkSoftHalo(cx, cy, 22.0f, { 0.14f, 0.72f, 0.96f, (0.14f + 0.18f * flash) * a }, { 0.14f, 0.72f, 0.96f, 0.0f }, 12);
        WinPlatform::DrawRotatedQuad(cx, cy, 18.0f, 18.0f, 0.0f, inkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, 18.0f, 18.0f, 45.0f, inkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, 14.0f, 14.0f, 45.0f, frameCol);
        WinPlatform::DrawRotatedQuad(cx, cy, 34.0f, 9.0f, deg, inkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, 30.0f, 5.2f, deg, glassCol);
        WinPlatform::DrawRotatedQuad(cx, cy, 26.0f, 2.0f, deg, { 0.92f, 0.99f, 1.0f, 0.96f * a });
        WinPlatform::DrawRotatedQuad(cx, cy, 6.2f, 6.2f, 45.0f, inkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, 3.8f, 3.8f, 45.0f, { 0.96f, 0.80f, 0.28f, 0.98f * a });
        return;
    }

    if (r.typeId == InkTid::kLaserReceiver) {
        const bool on = (r.mechOn || r.buttonPressed);
        const float pulse = 0.55f + 0.45f * std::sin(globalTime * (on ? 10.0f : 3.2f));
        const Color4 inkRim{ 0.05f, 0.06f, 0.09f, 0.98f * a };
        const Color4 coreCol = on ? Color4{ 0.16f, 0.82f, 1.0f, 0.98f * a }
                                  : Color4{ 0.86f, 0.54f, 0.16f, 0.92f * a };
        DrawInkSoftHalo(cx, cy, on ? 28.0f : 18.0f,
                        { coreCol.r, coreCol.g, coreCol.b, (on ? 0.34f : 0.14f) * pulse * a },
                        { coreCol.r, coreCol.g, coreCol.b, 0.0f }, 12);
        WinPlatform::DrawQuad(sx - 1.5f, sy - 1.5f, w + 3.0f, h + 3.0f, inkRim);
        WinPlatform::DrawGradientQuad(sx, sy, w, h,
                                      { 0.18f, 0.21f, 0.26f, 0.98f * a },
                                      { 0.09f, 0.11f, 0.15f, 0.98f * a });
        const Color4 brk = on ? Color4{ 0.30f, 0.90f, 1.0f, 0.96f * a } : Color4{ 0.88f, 0.64f, 0.24f, 0.84f * a };
        WinPlatform::DrawQuad(sx, sy, w, 2.0f, brk);
        WinPlatform::DrawQuad(sx, sy + h - 2.0f, w, 2.0f, brk);
        WinPlatform::DrawRotatedQuad(cx, cy, 17.5f, 17.5f, 45.0f, inkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, 14.0f, 14.0f, 45.0f, coreCol);
        WinPlatform::DrawRotatedQuad(cx, cy, 6.5f, 6.5f, 45.0f,
                                     on ? Color4{ 0.96f, 0.99f, 1.0f, 0.98f * a } : Color4{ 0.28f, 0.18f, 0.08f, 0.92f * a });
        return;
    }

    if (r.typeId == InkTid::kPushBlock) {
        const Color4 inkRim{ 0.04f, 0.05f, 0.08f, 0.98f * a };
        const Color4 goldEdge{ 0.88f, 0.72f, 0.30f, 0.96f * a };
        const Color4 cyanSigil{ 0.20f, 0.84f, 0.98f, 0.92f * a };
        WinPlatform::DrawQuad(sx - 1.5f, sy - 1.5f, w + 3.0f, h + 3.0f, inkRim);
        WinPlatform::DrawGradientQuad(sx, sy, w, h,
                                      { 0.23f, 0.26f, 0.32f, 0.98f * a },
                                      { 0.11f, 0.13f, 0.18f, 0.98f * a });
        WinPlatform::DrawQuad(sx + 1.0f, sy + 1.0f, w - 2.0f, 2.2f, goldEdge);
        WinPlatform::DrawQuad(sx + 1.0f, sy + h - 3.0f, w - 2.0f, 2.0f, { 0.48f, 0.38f, 0.18f, 0.92f * a });
        WinPlatform::DrawQuad(sx + 1.0f, sy + 1.0f, 2.0f, h - 2.0f, goldEdge);
        WinPlatform::DrawQuad(sx + w - 3.0f, sy + 1.0f, 2.0f, h - 2.0f, { 0.56f, 0.44f, 0.20f, 0.92f * a });
        WinPlatform::DrawRotatedQuad(cx, cy, 12.5f, 12.5f, 45.0f, inkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, 9.2f, 9.2f, 45.0f, cyanSigil);
        WinPlatform::DrawRotatedQuad(cx, cy, 4.2f, 4.2f, 45.0f, { 0.95f, 0.98f, 1.0f, 0.96f * a });
        return;
    }

    if (r.typeId == InkTid::kWeightPlate) {
        const bool on = r.buttonPressed;
        const Color4 inkRim{ 0.04f, 0.05f, 0.08f, 0.98f * a };
        const Color4 padCol = on ? Color4{ 0.16f, 0.84f, 1.0f, 0.98f * a }
                                 : Color4{ 0.90f, 0.58f, 0.18f, 0.96f * a };
        const float lift = on ? 2.5f : 0.0f;
        if (r.flipY) {
            // Ceiling-mounted inverted weight plate!
            WinPlatform::DrawQuad(sx - 1.5f, sy - 1.5f, w + 3.0f, 7.0f, inkRim);
            WinPlatform::DrawQuad(sx, sy, w, 4.0f, { 0.22f, 0.25f, 0.30f, 0.98f * a });
            WinPlatform::DrawQuad(sx + 2.0f, sy + h - 5.0f - lift, std::max(4.0f, w - 4.0f), 6.0f, inkRim);
            WinPlatform::DrawQuad(sx + 3.5f, sy + h - 3.8f - lift, std::max(2.0f, w - 7.0f), 3.4f, padCol);
            if (on) {
                DrawInkSoftHalo(cx, sy + h - 2.0f, 18.0f, { 0.16f, 0.84f, 1.0f, 0.28f * a }, { 0.16f, 0.84f, 1.0f, 0.0f }, 10);
            }
        } else {
            WinPlatform::DrawQuad(sx - 1.5f, sy + h - 5.5f, w + 3.0f, 7.0f, inkRim);
            WinPlatform::DrawQuad(sx, sy + h - 4.0f, w, 4.0f, { 0.22f, 0.25f, 0.30f, 0.98f * a });
            WinPlatform::DrawQuad(sx + 2.0f, sy + lift - 1.0f, std::max(4.0f, w - 4.0f), 6.0f, inkRim);
            WinPlatform::DrawQuad(sx + 3.5f, sy + lift + 0.4f, std::max(2.0f, w - 7.0f), 3.4f, padCol);
            if (on) {
                DrawInkSoftHalo(cx, sy + 2.0f, 18.0f, { 0.16f, 0.84f, 1.0f, 0.28f * a }, { 0.16f, 0.84f, 1.0f, 0.0f }, 10);
            }
        }
        return;
    }

    if (r.typeId == InkTid::kYinYangStele) {
        const bool isRed = r.mechOn;
        const float flash = std::min(1.0f, r.mechTimer * 4.0f);
        const Color4 inkRim{ 0.04f, 0.05f, 0.08f, 0.98f * a };
        const Color4 phCol = isRed ? Color4{ 0.94f, 0.22f, 0.30f, 0.98f * a }
                                   : Color4{ 0.14f, 0.72f, 1.0f, 0.98f * a };
        const Color4 oppCol = isRed ? Color4{ 0.14f, 0.72f, 1.0f, 0.45f * a }
                                    : Color4{ 0.94f, 0.22f, 0.30f, 0.45f * a };
        DrawInkSoftHalo(cx, sy + 12.0f, 24.0f + 8.0f * flash,
                        { phCol.r, phCol.g, phCol.b, (0.26f + 0.22f * flash) * a },
                        { phCol.r, phCol.g, phCol.b, 0.0f }, 12);
        WinPlatform::DrawQuad(sx - 2.0f, sy + h - 7.0f, w + 4.0f, 8.0f, inkRim);
        WinPlatform::DrawQuad(sx + 2.0f, sy + 12.0f, std::max(6.0f, w - 4.0f), h - 18.0f, inkRim);
        WinPlatform::DrawGradientQuad(sx + 4.0f, sy + 14.0f, std::max(4.0f, w - 8.0f), h - 22.0f,
                                      { 0.20f, 0.22f, 0.27f, 0.98f * a },
                                      { 0.10f, 0.11f, 0.15f, 0.98f * a });
        WinPlatform::DrawQuad(cx - 1.2f, sy + 18.0f, 2.4f, std::max(4.0f, h - 28.0f), phCol);
        const float orbY = sy + 10.0f;
        const float rot = (isRed ? 180.0f : 0.0f) + std::sin(globalTime * 2.4f) * 8.0f;
        DrawInkCircleApprox(cx, orbY, 13.0f, inkRim);
        DrawInkCircleApprox(cx, orbY, 10.5f, phCol);
        WinPlatform::DrawRotatedQuad(cx, orbY, 10.0f, 4.0f, rot, oppCol);
        DrawInkCircleApprox(cx, orbY, 3.8f, { 0.96f, 0.98f, 1.0f, 0.98f * a });
        return;
    }

    if (r.typeId == InkTid::kMeltChain) {
        const Color4 inkRim{ 0.05f, 0.06f, 0.09f, 0.98f * a };
        if (r.buttonPressed) {
            WinPlatform::DrawQuad(cx - 3.5f, sy, 7.0f, 6.0f, inkRim);
            if (r.mechTimer > 0.0f) {
                DrawInkSoftHalo(cx, cy, 18.0f, { 1.0f, 0.56f, 0.16f, r.mechTimer * 0.8f * a }, { 1.0f, 0.30f, 0.10f, 0.0f }, 8);
            }
            return;
        }
        const int links = std::max(3, (int)(h / 9.0f));
        for (int li = 0; li < links; ++li) {
            const float ly = sy + ((float)li + 0.5f) * (h / (float)links);
            const float lw = (li & 1) ? 7.5f : 5.0f;
            WinPlatform::DrawQuad(cx - lw * 0.5f - 1.2f, ly - 4.2f, lw + 2.4f, 8.4f, inkRim);
            WinPlatform::DrawQuad(cx - lw * 0.5f, ly - 3.0f, lw, 6.0f, { 0.42f, 0.46f, 0.52f, 0.96f * a });
        }
        const float pulse = 0.65f + 0.35f * std::sin(globalTime * 8.0f);
        DrawInkSoftHalo(cx, cy, 15.0f, { 1.0f, 0.60f, 0.16f, 0.32f * pulse * a }, { 1.0f, 0.40f, 0.10f, 0.0f }, 10);
        WinPlatform::DrawRotatedQuad(cx, cy, 11.5f, 11.5f, 45.0f, inkRim);
        WinPlatform::DrawRotatedQuad(cx, cy, 8.2f, 8.2f, 45.0f, { 1.0f, 0.62f, 0.16f, 0.98f * a });
        WinPlatform::DrawRotatedQuad(cx, cy, 3.6f, 3.6f, 45.0f, { 1.0f, 0.96f, 0.78f, 0.98f * a });
        return;
    }

    if (r.typeId == InkTid::kYinYangBlock) {
        const bool isRed = (r.param1 >= 0.5f);
        const Color4 inkRim{ 0.04f, 0.05f, 0.08f, 0.98f * a };
        const Color4 baseCol = isRed ? Color4{ 0.94f, 0.22f, 0.30f, 1.0f }
                                     : Color4{ 0.14f, 0.72f, 1.0f, 1.0f };
        if (r.isSolid) {
            WinPlatform::DrawQuad(sx - 1.5f, sy - 1.5f, w + 3.0f, h + 3.0f, inkRim);
            WinPlatform::DrawGradientQuad(sx, sy, w, h,
                                          isRed ? Color4{ 0.24f, 0.10f, 0.13f, 0.98f * a } : Color4{ 0.09f, 0.18f, 0.26f, 0.98f * a },
                                          { 0.07f, 0.08f, 0.12f, 0.98f * a });
            WinPlatform::DrawQuad(sx, sy, w, 2.2f, { baseCol.r, baseCol.g, baseCol.b, 0.98f * a });
            WinPlatform::DrawQuad(sx, sy + h - 2.0f, w, 2.0f, { baseCol.r, baseCol.g, baseCol.b, 0.78f * a });
            WinPlatform::DrawQuad(sx, sy, 2.0f, h, { baseCol.r, baseCol.g, baseCol.b, 0.85f * a });
            WinPlatform::DrawQuad(sx + w - 2.0f, sy, 2.0f, h, { baseCol.r, baseCol.g, baseCol.b, 0.85f * a });
            WinPlatform::DrawRotatedQuad(cx, cy, 7.5f, 7.5f, 45.0f, { baseCol.r, baseCol.g, baseCol.b, 0.92f * a });
        } else {
            const Color4 gCol{ baseCol.r, baseCol.g, baseCol.b, 0.44f * a };
            WinPlatform::DrawQuad(sx + 1.0f, sy + 1.0f, w - 2.0f, h - 2.0f, { baseCol.r, baseCol.g, baseCol.b, 0.07f * a });
            drawDashedBox(sx, sy, w, h, gCol);
            const float tl = std::min(6.0f, std::min(w, h) * 0.35f);
            WinPlatform::DrawQuad(sx, sy, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx, sy, 1.8f, tl, gCol);
            WinPlatform::DrawQuad(sx + w - tl, sy, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx + w - 1.8f, sy, 1.8f, tl, gCol);
            WinPlatform::DrawQuad(sx, sy + h - 1.8f, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx, sy + h - tl, 1.8f, tl, gCol);
            WinPlatform::DrawQuad(sx + w - tl, sy + h - 1.8f, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx + w - 1.8f, sy + h - tl, 1.8f, tl, gCol);
        }
        return;
    }

    if (r.typeId == InkTid::kHiddenBridge) {
        const Color4 inkRim{ 0.04f, 0.05f, 0.08f, 0.98f * a };
        const Color4 jadeCol{ 0.24f, 0.88f, 0.72f, 1.0f };
        const Color4 goldCol{ 0.96f, 0.82f, 0.34f, 1.0f };
        if (r.isSolid) {
            WinPlatform::DrawQuad(sx - 1.5f, sy - 1.5f, w + 3.0f, h + 3.0f, inkRim);
            WinPlatform::DrawGradientQuad(sx, sy, w, h,
                                          { 0.14f, 0.32f, 0.30f, 0.98f * a },
                                          { 0.07f, 0.15f, 0.18f, 0.96f * a });
            WinPlatform::DrawQuad(sx, sy, w, 2.6f, { goldCol.r, goldCol.g, goldCol.b, 0.96f * a });
            WinPlatform::DrawQuad(sx + 2.0f, sy + h - 2.0f, std::max(0.0f, w - 4.0f), 2.0f, { jadeCol.r, jadeCol.g, jadeCol.b, 0.86f * a });
            for (float rx = sx + 10.0f; rx < sx + w - 10.0f; rx += 18.0f) {
                WinPlatform::DrawQuad(rx, cy - 1.0f, 8.0f, 2.0f, { jadeCol.r, jadeCol.g, jadeCol.b, 0.72f * a });
            }
        } else {
            const Color4 gCol{ goldCol.r, goldCol.g, goldCol.b, 0.42f * a };
            WinPlatform::DrawQuad(sx + 1.0f, sy + 1.0f, w - 2.0f, h - 2.0f, { jadeCol.r, jadeCol.g, jadeCol.b, 0.05f * a });
            drawDashedBox(sx, sy, w, h, gCol);
            const float tl = std::min(6.0f, std::min(w, h) * 0.4f);
            WinPlatform::DrawQuad(sx, sy, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx, sy, 1.8f, tl, gCol);
            WinPlatform::DrawQuad(sx + w - tl, sy, tl, 1.8f, gCol); WinPlatform::DrawQuad(sx + w - 1.8f, sy, 1.8f, tl, gCol);
        }
        return;
    }

    if (r.typeId == InkTid::kGravityField) {
        // Local Anti-Gravity Inversion Field (VVVVVV / Mario Galaxy style amethyst-cyan shimmer + rising chevrons)
        const bool on = r.mechOn;
        const Color4 fCol = on ? Color4{ 0.62f, 0.32f, 1.0f, 1.0f } : Color4{ 0.45f, 0.42f, 0.56f, 0.55f };
        const Color4 cCol{ 0.24f, 0.88f, 1.0f, 1.0f };
        if (on) {
            WinPlatform::DrawGradientQuad(sx, sy, w, h,
                                          { fCol.r, fCol.g, fCol.b, 0.22f * a },
                                          { cCol.r, cCol.g, cCol.b, 0.08f * a });
            // Crisp vertical neon rails + top/bottom boundary energy bars
            WinPlatform::DrawQuad(sx, sy, 2.0f, h, { fCol.r, fCol.g, fCol.b, 0.64f * a });
            WinPlatform::DrawQuad(sx + w - 2.0f, sy, 2.0f, h, { fCol.r, fCol.g, fCol.b, 0.64f * a });
            WinPlatform::DrawQuad(sx, sy, w, 2.6f, { 0.86f, 0.64f, 1.0f, 0.92f * a });
            WinPlatform::DrawQuad(sx, sy + h - 2.2f, w, 2.2f, { cCol.r, cCol.g, cCol.b, 0.65f * a });
            // Animated upward gravity-flip chevrons floating smoothly to the ceiling
            const int cols = std::max(1, std::min(8, (int)(w / 44.0f)));
            const float colStep = w / (float)cols;
            const float chevStep = 34.0f;
            const float scroll = std::fmod(globalTime * 54.0f, chevStep);
            for (int c = 0; c < cols; ++c) {
                const float vx = sx + ((float)c + 0.5f) * colStep;
                for (float yOff = chevStep - scroll; yOff < h - 8.0f; yOff += chevStep) {
                    const float vy = sy + yOff;
                    const float edgeFade = std::min(1.0f, std::min(yOff / 18.0f, (h - yOff) / 18.0f));
                    const Color4 chRim{ 0.14f, 0.08f, 0.24f, 0.55f * edgeFade * a };
                    const Color4 chCol{ 0.72f, 0.42f, 1.0f, 0.86f * edgeFade * a };
                    WinPlatform::DrawRotatedQuad(vx - 3.8f, vy, 9.6f, 3.0f, -35.0f, chRim);
                    WinPlatform::DrawRotatedQuad(vx + 3.8f, vy, 9.6f, 3.0f,  35.0f, chRim);
                    WinPlatform::DrawRotatedQuad(vx - 3.8f, vy, 8.6f, 1.8f, -35.0f, chCol);
                    WinPlatform::DrawRotatedQuad(vx + 3.8f, vy, 8.6f, 1.8f,  35.0f, chCol);
                }
            }
        } else {
            drawDashedBox(sx, sy, w, h, { fCol.r, fCol.g, fCol.b, 0.35f * a });
        }
        return;
    }

    if (r.typeId == InkTid::kInkTide) {
        // Boiling Multi-Layer Cyber-Ink Flood (0=Rising Vertical Escape, 1=Advancing Horizontal Surge)
        const bool horiz = (r.param1 >= 0.5f);
        const Color4 deepInk{ 0.045f, 0.030f, 0.075f, 0.96f * a };
        const Color4 midInk = horiz ? Color4{ 0.24f, 0.05f, 0.14f, 0.94f * a } : Color4{ 0.10f, 0.06f, 0.24f, 0.94f * a };
        const Color4 crestGlow = horiz ? Color4{ 1.0f, 0.22f, 0.42f, 0.98f * a } : Color4{ 0.22f, 0.90f, 1.0f, 0.98f * a };
        const Color4 crestRim  = horiz ? Color4{ 1.0f, 0.80f, 0.32f, 0.98f * a } : Color4{ 0.86f, 0.46f, 1.0f, 0.98f * a };
        if (!horiz) {
            // Vertical rising ink sea
            WinPlatform::DrawGradientQuad(sx, sy + 8.0f, w, std::max(0.0f, h - 8.0f), midInk, deepInk);
            // Animated undulating ink wave crest along top surface y = sy
            const float segW = 24.0f;
            for (float wx = sx; wx < sx + w; wx += segW) {
                const float x1 = std::min(sx + w, wx + segW);
                const float w0 = std::sin(globalTime * 7.5f + wx * 0.055f) * 5.2f + std::cos(globalTime * 4.2f - wx * 0.03f) * 2.6f;
                const float w1 = std::sin(globalTime * 7.5f + x1 * 0.055f) * 5.2f + std::cos(globalTime * 4.2f - x1 * 0.03f) * 2.6f;
                WinPlatform::DrawPolyQuad(wx, sy + w0, midInk, x1, sy + w1, midInk,
                                          x1, sy + 16.0f, deepInk, wx, sy + 16.0f, deepInk);
                WinPlatform::DrawPolyQuad(wx, sy + w0 - 2.6f, crestGlow, x1, sy + w1 - 2.6f, crestGlow,
                                          x1, sy + w1 + 2.4f, crestRim, wx, sy + w0 + 2.4f, crestRim);
                // Leaping boiling ink droplets above crest
                const float dropU = std::fmod(globalTime * 2.4f + wx * 0.017f, 1.0f);
                const float dropY = sy + w0 - 4.0f - std::sin(dropU * kInkPi) * 16.0f;
                WinPlatform::DrawRotatedQuad((wx + x1) * 0.5f, dropY, 4.2f, 4.2f, 45.0f,
                                             { crestGlow.r, crestGlow.g, crestGlow.b, (1.0f - dropU) * 0.88f * a });
            }
            // Sub-surface glowing energy veins
            for (float vy = sy + 28.0f; vy < sy + std::min(h, 240.0f); vy += 34.0f) {
                const float pulse = 0.45f + 0.45f * std::sin(globalTime * 4.8f + vy * 0.06f);
                WinPlatform::DrawQuad(sx + 6.0f, vy, std::max(0.0f, w - 12.0f), 2.0f,
                                      { crestRim.r, crestRim.g, crestRim.b, 0.28f * pulse * a });
            }
        } else {
            // Horizontal advancing tidal surge wall (crest on right edge x = sx + w)
            const float frontX = sx + w;
            WinPlatform::DrawGradientQuadH(sx, sy, std::max(0.0f, w - 8.0f), h, deepInk, midInk);
            const float segH = 24.0f;
            for (float wy = sy; wy < sy + h; wy += segH) {
                const float y1 = std::min(sy + h, wy + segH);
                const float w0 = std::sin(globalTime * 9.0f + wy * 0.06f) * 6.5f + std::cos(globalTime * 5.0f - wy * 0.03f) * 3.0f;
                const float w1 = std::sin(globalTime * 9.0f + y1 * 0.06f) * 6.5f + std::cos(globalTime * 5.0f - y1 * 0.03f) * 3.0f;
                WinPlatform::DrawPolyQuad(frontX - 18.0f, wy, deepInk, frontX + w0, wy, midInk,
                                          frontX + w1, y1, midInk, frontX - 18.0f, y1, deepInk);
                WinPlatform::DrawPolyQuad(frontX + w0 - 2.6f, wy, crestRim, frontX + w0 + 3.2f, wy, crestGlow,
                                          frontX + w1 + 3.2f, y1, crestGlow, frontX + w1 - 2.6f, y1, crestRim);
                // Spraying forward ink sparks ahead of wave front
                const float dropU = std::fmod(globalTime * 2.8f + wy * 0.021f, 1.0f);
                const float dropX = frontX + w0 + 4.0f + dropU * 22.0f;
                WinPlatform::DrawRotatedQuad(dropX, (wy + y1) * 0.5f, 4.4f, 4.4f, 45.0f,
                                             { crestGlow.r, crestGlow.g, crestGlow.b, (1.0f - dropU) * 0.92f * a });
            }
            for (float vx = frontX - 30.0f; vx > std::max(sx, frontX - 240.0f); vx -= 34.0f) {
                const float pulse = 0.45f + 0.45f * std::sin(globalTime * 5.4f + vx * 0.06f);
                WinPlatform::DrawQuad(vx, sy + 6.0f, 2.0f, std::max(0.0f, h - 12.0f),
                                      { crestRim.r, crestRim.g, crestRim.b, 0.28f * pulse * a });
            }
        }
        return;
    }

    if (r.typeId == InkTid::kBumperOrb) {
        drawTrackRail({ 0.88f, 0.58f, 0.14f, 0.58f * a }, { 1.0f, 0.80f, 0.26f, 0.82f * a });
        const float pop = 1.0f + ((r.mechTimer > 0.0f) ? (std::min(1.0f, r.mechTimer / 0.22f) * 0.26f) : 0.0f);
        const float rad = std::min(w, h) * 0.5f * pop;
        DrawInkSoftHalo(cx, cy, rad * 1.48f, { 1.0f, 0.58f, 0.14f, 0.34f * a }, { 1.0f, 0.42f, 0.12f, 0.0f }, 16);
        // 4 radiating directional chevron tabs
        for (int k = 0; k < 4; ++k) {
            const float ang = (float)k * 90.0f + globalTime * 36.0f;
            const float radA = ang * kInkDegToRad;
            WinPlatform::DrawRotatedQuad(cx + std::cos(radA) * (rad * 1.06f),
                                         cy + std::sin(radA) * (rad * 1.06f),
                                         6.0f * pop, 3.2f * pop, ang, { 1.0f, 0.84f, 0.28f, 0.98f * a });
        }
        DrawInkCircleApprox(cx, cy, rad * 2.02f, { 0.14f, 0.10f, 0.08f, 0.98f * a });
        DrawInkCircleApprox(cx, cy, rad * 1.70f, { 1.0f, 0.66f, 0.14f, 0.98f * a });
        DrawInkCircleApprox(cx, cy, rad * 1.18f, { 0.98f, 0.36f, 0.14f, 0.96f * a });
        DrawInkCircleApprox(cx, cy, rad * 0.64f, { 1.0f, 0.97f, 0.82f, 1.0f * a });
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.72f, 0.20f, 0.7f });
        return;
    }

    if (r.typeId == InkTid::kParryTarget) {
        const float dim = std::min(w, h);
        const bool lit = r.buttonPressed;
        const float pop = 1.0f + ((r.mechTimer > 0.0f) ? (std::min(1.0f, r.mechTimer / 0.35f) * 0.22f) : 0.0f);
        if (lit) {
            DrawInkSoftHalo(cx, cy, dim * 1.05f, { 0.14f, 0.96f, 1.0f, 0.32f * a }, { 0.14f, 0.96f, 1.0f, 0.0f }, 14);
            WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.78f * pop, dim * 0.78f * pop, 45.0f, { 0.08f, 0.16f, 0.22f, 0.96f * a });
            WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.62f * pop, dim * 0.62f * pop, 45.0f, { 0.14f, 0.96f, 1.0f, 0.96f * a });
            WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.32f * pop, dim * 0.32f * pop, 45.0f, { 1.0f, 0.94f, 0.62f, 0.98f * a });
        } else {
            const float pulse = 0.75f + 0.25f * std::sin(globalTime * 8.0f);
            DrawInkSoftHalo(cx, cy, dim * 1.15f, { 0.98f, 0.20f, 0.22f, 0.34f * pulse * a }, { 0.98f, 0.14f, 0.16f, 0.0f }, 16);
            // 4 dark-steel corner shield brackets signaling slash-immunity / parry-only
            for (int k = 0; k < 4; ++k) {
                const float ang = 45.0f + (float)k * 90.0f;
                const float radA = ang * kInkDegToRad;
                WinPlatform::DrawRotatedQuad(cx + std::cos(radA) * (dim * 0.48f * pop),
                                             cy + std::sin(radA) * (dim * 0.48f * pop),
                                             10.0f, 4.0f, ang + 90.0f, { 0.12f, 0.14f, 0.18f, 0.98f * a });
            }
            const float rot = globalTime * 32.0f;
            WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.86f * pop, dim * 0.86f * pop, 45.0f + rot, { 0.14f, 0.08f, 0.10f, 0.98f * a });
            WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.72f * pop, dim * 0.72f * pop, 45.0f + rot, { 0.98f, 0.76f, 0.22f, 0.98f * a });
            WinPlatform::DrawRotatedQuad(cx, cy, dim * 0.50f * pop, dim * 0.50f * pop, 45.0f + rot, { 0.94f, 0.16f, 0.16f, 0.98f * a });
            // Pulsing white-gold crosshair center
            WinPlatform::DrawQuad(cx - dim * 0.22f, cy - 1.2f, dim * 0.44f, 2.4f, { 1.0f, 0.96f, 0.80f, 0.98f * a });
            WinPlatform::DrawQuad(cx - 1.2f, cy - dim * 0.22f, 2.4f, dim * 0.44f, { 1.0f, 0.96f, 0.80f, 0.98f * a });
        }
        if (debugOverlay) DrawWireBox(sx, sy, w, h, { 1.0f, 0.80f, 0.24f, 0.7f });
        return;
    }
}

static void DrawBossHazardLineAnim(const InkBossHazardLine& ln, float camX, float camY, float globalTime,
                                   const Color4& warnCol, const Color4& outerCol, const Color4& coreCol) {
    if (!ln.active) return;
    const float x1 = ln.x1 - camX, y1 = ln.y1 - camY, x2 = ln.x2 - camX, y2 = ln.y2 - camY;
    const float len = std::hypot(x2 - x1, y2 - y1);
    const float ang = std::atan2(y2 - y1, x2 - x1) * kInkRadToDeg;
    const float mx = (x1 + x2) * 0.5f, my = (y1 + y2) * 0.5f;
    if (!ln.lethal) {
        const float u = std::max(0.0f, std::min(1.0f, 1.0f - ln.timer / std::max(0.01f, ln.maxTimer)));
        const float pulse = 0.62f + 0.38f * std::sin(globalTime * 30.0f);
        WinPlatform::DrawRotatedQuad(mx, my, len, 9.0f - 6.5f * u, ang,
                                     { warnCol.r, warnCol.g, warnCol.b, 0.18f + 0.20f * u });
        WinPlatform::DrawRotatedQuad(mx, my, len, 1.6f + 1.4f * u, ang,
                                     { warnCol.r, warnCol.g, warnCol.b, 0.55f + 0.40f * u * pulse });
        const float ds = 4.5f + 4.5f * u;
        WinPlatform::DrawRotatedQuad(x1, y1, ds, ds, 45.0f, { warnCol.r, warnCol.g, warnCol.b, 0.88f });
        WinPlatform::DrawRotatedQuad(x2, y2, ds, ds, 45.0f, { warnCol.r, warnCol.g, warnCol.b, 0.88f });
    } else {
        const float el = std::max(0.0f, ln.maxTimer - ln.timer);
        const float inSc = std::min(1.0f, el / 0.045f);
        const float outSc = std::min(1.0f, ln.timer / 0.11f);
        const float sc = inSc * outSc;
        WinPlatform::DrawRotatedQuad(mx, my, len, 13.5f * sc, ang, { 0.04f, 0.03f, 0.06f, 0.45f * outSc });
        WinPlatform::DrawRotatedQuad(mx, my, len, 11.0f * sc, ang, { outerCol.r, outerCol.g, outerCol.b, 0.78f * outSc });
        WinPlatform::DrawRotatedQuad(mx, my, len, 4.2f * sc, ang, { coreCol.r, coreCol.g, coreCol.b, 0.98f * outSc });
    }
}

static void DrawBossPillarAnim(const InkBossPillar& pl, float camX, float camY, float globalTime, bool isSteam) {
    if (!pl.active) return;
    const float px = pl.x - camX, py = pl.floorY - camY;
    const Color4 outer = isSteam ? Color4{ 1.0f, 0.46f, 0.12f, 1.0f } : Color4{ 0.94f, 0.18f, 0.62f, 1.0f };
    const Color4 core  = isSteam ? Color4{ 0.74f, 0.98f, 1.0f, 1.0f } : Color4{ 1.0f, 0.92f, 1.0f, 1.0f };
    if (!pl.lethal) {
        const float u = std::max(0.0f, std::min(1.0f, 1.0f - pl.timer / std::max(0.01f, pl.maxTimer)));
        const float pulse = 0.65f + 0.35f * std::sin(globalTime * 34.0f);
        const float grateW = pl.halfW * 2.0f * (0.45f + 0.55f * u);
        // Floor grate & glowing seal
        DrawInkSoftHalo(px, py - 4.0f, pl.halfW * (1.2f + 0.6f * u),
                        { outer.r, outer.g, outer.b, (0.28f + 0.28f * u) * pulse },
                        { outer.r, outer.g, outer.b, 0.0f }, 10);
        WinPlatform::DrawQuad(px - pl.halfW - 2.0f, py - 9.0f, pl.halfW * 2.0f + 4.0f, 9.0f, { 0.06f, 0.05f, 0.08f, 0.86f });
        WinPlatform::DrawQuad(px - grateW * 0.5f, py - 7.5f, grateW, 6.0f,
                              { outer.r, outer.g, outer.b, (0.58f + 0.38f * u) * pulse });
        // Rising segmented pre-jet guide column (balanced 0.26..0.44 alpha on dark backdrops)
        const float preH = pl.height * (0.18f + 0.32f * u);
        WinPlatform::DrawQuad(px - pl.halfW * 0.45f, py - preH, pl.halfW * 0.9f, preH,
                              { outer.r, outer.g, outer.b, (0.18f + 0.16f * u) * pulse });
        const float segStep = 24.0f;
        for (float sy = 16.0f; sy < preH; sy += segStep) {
            WinPlatform::DrawQuad(px - pl.halfW * 0.36f, py - sy - 9.0f, pl.halfW * 0.72f, 9.0f,
                                  { core.r, core.g, core.b, (0.26f + 0.18f * u) * pulse });
        }
        // Two rising spark diamonds signaling impending eruption
        for (int sp = 0; sp < 2; ++sp) {
            const float f = std::fmod(globalTime * 2.2f + (float)sp * 0.5f, 1.0f);
            const float sx = px + ((sp == 0) ? -pl.halfW * 0.35f : pl.halfW * 0.35f);
            WinPlatform::DrawRotatedQuad(sx, py - f * preH, 5.0f, 5.0f, 45.0f,
                                         { core.r, core.g, core.b, (1.0f - f) * 0.85f });
        }
    } else {
        const float el = std::max(0.0f, pl.maxTimer - pl.timer);
        const float rLin = std::min(1.0f, el / 0.11f);
        const float curH = pl.height * (1.0f - (1.0f - rLin) * (1.0f - rLin));
        const float fade = std::min(1.0f, pl.timer / 0.16f);
        const float wMul = 0.25f + 0.75f * fade;
        const float hw = pl.halfW * wMul;
        DrawInkSoftHalo(px, py - 10.0f, pl.halfW * 1.9f * wMul,
                        { outer.r, outer.g, outer.b, 0.42f * fade },
                        { outer.r, outer.g, outer.b, 0.0f }, 12);
        WinPlatform::DrawQuad(px - hw * 1.05f, py - curH, hw * 2.10f, curH, { 0.04f, 0.03f, 0.06f, 0.62f * fade });
        WinPlatform::DrawQuad(px - hw * 0.925f, py - curH, hw * 1.85f, curH, { outer.r, outer.g, outer.b, 0.84f * fade });
        WinPlatform::DrawQuad(px - hw * 0.45f, py - curH, hw * 0.90f, curH, { core.r, core.g, core.b, 0.96f * fade });
        // 2 animated rising pressure rings + rounded plume crest
        for (int ri = 0; ri < 2; ++ri) {
            const float rf = std::fmod(globalTime * 3.8f + (float)ri * 0.5f, 1.0f);
            WinPlatform::DrawQuad(px - hw * 1.18f, py - rf * curH - 3.0f, hw * 2.36f, 5.0f,
                                  { core.r, core.g, core.b, 0.62f * fade * (1.0f - rf * 0.5f) });
        }
        DrawInkCircleApprox(px, py - curH, hw * 2.0f, { outer.r, outer.g, outer.b, 0.88f * fade });
        DrawInkCircleApprox(px, py - curH, hw * 1.05f, { core.r, core.g, core.b, 0.95f * fade });
    }
}

void InkEngineRenderer::DrawInkBoss(const InkBossState& boss, float globalTime, float camX, float camY) const {
    if (!boss.active) return;

    // 0. Ground Contact Shadows beneath Boss bodies (including aerial Bosses & Stage 28 Twins)
    if (boss.state != InkBossState::Dying) {
        auto drawBossContactShadow = [&](float bwx, float bFootY, float maxDist, float halfW, float maxAlpha) {
            float floorY = 0.0f, edgeA = 0.0f, edgeB = 0.0f;
            if (!FindFloorBelow(bwx, bFootY, maxDist, floorY, &edgeA, &edgeB)) return;
            const float dist = std::max(0.0f, floorY - bFootY);
            const float t = std::max(0.0f, 1.0f - dist / maxDist);
            const float sy = floorY - camY + 0.5f;
            const float oHW = halfW * (0.58f + 0.42f * t);
            const float iHW = oHW * 0.60f;
            const float oH = 3.2f + 2.8f * t;
            const float sx1 = std::max(edgeA + 2.0f, bwx - oHW) - camX;
            const float sx2 = std::min(edgeB - 2.0f, bwx + oHW) - camX;
            if (sx2 > sx1 + 1.5f) {
                WinPlatform::DrawQuad(sx1, sy - oH * 0.5f, sx2 - sx1, oH,
                                      { 0.01f, 0.015f, 0.03f, maxAlpha * 0.55f * t * t });
            }
            const float ix1 = std::max(edgeA + 2.5f, bwx - iHW) - camX;
            const float ix2 = std::min(edgeB - 2.5f, bwx + iHW) - camX;
            if (ix2 > ix1 + 1.5f) {
                WinPlatform::DrawQuad(ix1, sy - oH * 0.34f, ix2 - ix1, oH * 0.68f,
                                      { 0.01f, 0.01f, 0.02f, maxAlpha * t * t });
            }
        };
        const bool aerialA = (boss.bossType == 1 || boss.bossType == 3 || boss.bossType == 5 ||
                              boss.bossType == 7 || (boss.bossType == 6 && boss.hp <= 5) ||
                              (boss.bossType == 9 && boss.hp <= 4));
        if (boss.bossType != 10 || boss.mainHp > 0) {
            const float hwA = (boss.bossType == 8 || boss.bossType == 9) ? 44.0f
                            : (boss.bossType == 6) ? 38.0f : 26.0f;
            drawBossContactShadow(boss.x, aerialA ? (boss.y + 24.0f) : boss.y,
                                  aerialA ? 260.0f : 180.0f, hwA, 0.62f);
        }
        if (boss.bossType == 10 && boss.twinActive && boss.twinHp > 0) {
            drawBossContactShadow(boss.twinX, boss.twinY + 18.0f, 260.0f, 22.0f, 0.54f);
        }
    }

    auto bladeScaleIn = [](float age, float dur) -> float {
        const float u = std::max(0.0f, std::min(1.0f, age / std::max(0.01f, dur)));
        return 0.22f + 0.78f * (1.0f - (1.0f - u) * (1.0f - u));
    };
    auto bladeFadeOut = [](float timer, float dur) -> float {
        return std::max(0.0f, std::min(1.0f, timer / std::max(0.01f, dur)));
    };
    auto drawParryTrail = [&](float bx, float by, float vx, float vy, float len, const Color4& col) {
        const float spd = std::hypot(vx, vy);
        if (spd < 1.0f) return;
        const float fx = vx / spd, fy = vy / spd;
        const float rx = -fy, ry = fx;
        WinPlatform::DrawTriangle(bx + rx * 9.0f, by + ry * 9.0f, { col.r, col.g, col.b, 0.90f },
                                  bx - rx * 9.0f, by - ry * 9.0f, { col.r, col.g, col.b, 0.90f },
                                  bx - fx * len, by - fy * len, { 1.0f, 0.92f, 0.36f, 0.0f });
        WinPlatform::DrawTriangle(bx + rx * 4.0f, by + ry * 4.0f, { 1.0f, 1.0f, 0.96f, 0.95f },
                                  bx - rx * 4.0f, by - ry * 4.0f, { 1.0f, 1.0f, 0.96f, 0.95f },
                                  bx - fx * (len * 0.65f), by - fy * (len * 0.65f), { col.r, col.g, col.b, 0.0f });
    };

    auto drawFanMaster = [&](float wx, float wy, bool facingR, int bState, int comboStep) {
        const float dir = facingR ? 1.0f : -1.0f;
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const float bob = (bState == InkBossState::Idle || bState == InkBossState::Recover)
                        ? (std::sin(globalTime * 4.8f) * 2.2f) : 0.0f;
        const float crouch = (bState == InkBossState::FanVaultArc && comboStep == 0) ? 6.0f : 0.0f;
        const float by = wy + bob + crouch;
        const Color4 robeInk = hitFlash ? Color4{ 1.0f, 0.95f, 0.84f, 1.0f } : Color4{ 0.06f, 0.055f, 0.085f, 1.0f };
        const Color4 sakura  = hitFlash ? Color4{ 1.0f, 0.88f, 0.56f, 1.0f } : Color4{ 0.98f, 0.30f, 0.54f, 0.98f };
        const Color4 cyanTr{ 0.14f, 0.96f, 1.0f, 0.96f };
        const Color4 goldRiv{ 0.98f, 0.80f, 0.28f, 0.98f };
        const float sway = std::sin(globalTime * 7.2f) * 5.0f;

        // Soft sakura-cyan aura
        DrawInkSoftHalo(wx, by - 24.0f, 34.0f, { sakura.r, sakura.g, sakura.b, 0.22f }, { 0.14f, 0.96f, 1.0f, 0.0f }, 14);

        // Flowing crimson hat streamers & layered haori sleeves
        WinPlatform::DrawTriangle(wx - dir * 4.0f, by - 36.0f,
                                  wx - dir * (26.0f + sway), by - 26.0f + sway * 0.45f,
                                  wx - dir * 18.0f, by - 16.0f, sakura);
        WinPlatform::DrawTriangle(wx - dir * 3.0f, by - 32.0f,
                                  wx - dir * (22.0f - sway * 0.5f), by - 10.0f,
                                  wx - dir * 14.0f, by - 14.0f, { 0.14f, 0.96f, 1.0f, 0.72f });

        // Flowing sakura-obsidian layered haori robe skirt
        WinPlatform::DrawPolyQuad(wx - 9.5f, by - 28.0f, robeInk, wx + 9.5f, by - 28.0f, robeInk,
                                  wx + 15.0f + sway * 0.35f, by, { 0.18f, 0.07f, 0.14f, 0.98f },
                                  wx - 15.0f + sway * 0.35f, by, { 0.18f, 0.07f, 0.14f, 0.98f });
        WinPlatform::DrawTriangle(wx - 14.5f + sway * 0.3f, by, wx - 4.0f, by, wx - 11.0f + sway * 0.2f, by - 14.0f, sakura);
        WinPlatform::DrawTriangle(wx + 4.0f, by, wx + 14.5f + sway * 0.3f, by, wx + 11.0f + sway * 0.2f, by - 14.0f, sakura);
        // Electric-cyan obi belt sash
        WinPlatform::DrawQuad(wx - 10.0f, by - 17.0f, 20.0f, 3.0f, cyanTr);
        WinPlatform::DrawQuad(wx - 3.0f, by - 18.2f, 6.0f, 5.4f, goldRiv);
        WinPlatform::DrawQuad(wx - 8.5f, by - 24.0f, 17.0f, 1.8f, sakura);

        // Head & wide dark sedge hat (斗笠) with cyan rim glint & twin visor slits
        const float hx = wx + dir * 1.0f;
        const float hy = by - 34.0f;
        DrawInkCircleApprox(hx, hy, 11.5f, robeInk);
        WinPlatform::DrawQuad(hx + dir * 2.0f - 4.0f, hy - 1.2f, 3.8f, 1.8f, cyanTr);
        WinPlatform::DrawQuad(hx + dir * 2.0f + 1.0f, hy - 1.2f, 3.4f, 1.8f, { 1.0f, 0.96f, 0.98f, 1.0f });
        WinPlatform::DrawTriangle(hx - 21.0f, hy - 2.5f, hx + 21.0f, hy - 2.5f, hx, hy - 15.0f, robeInk);
        WinPlatform::DrawQuad(hx - 21.0f, hy - 3.2f, 42.0f, 1.8f, cyanTr);
        WinPlatform::DrawQuad(hx - 14.0f, hy - 6.0f, 28.0f, 1.2f, sakura);
        DrawInkCircleApprox(hx, hy - 14.5f, 4.0f, goldRiv);

        // Helper for an ornate Cyber-Ink iron folding fan (折扇)
        auto drawFoldingFan = [&](float fx, float fy, float baseAngDeg, float scale) {
            const float rad = baseAngDeg * kInkDegToRad;
            const float fanR = 23.0f * scale;
            const float spread = 0.62f; // ~71 deg open fan
            const Color4 ribCol{ 0.08f, 0.06f, 0.11f, 0.98f };
            for (int r = -2; r <= 2; ++r) {
                const float a0 = rad + ((float)r - 0.5f) * (spread * 0.4f);
                const float a1 = rad + ((float)r + 0.5f) * (spread * 0.4f);
                const float px0 = fx + std::cos(a0) * fanR;
                const float py0 = fy + std::sin(a0) * fanR;
                const float px1 = fx + std::cos(a1) * fanR;
                const float py1 = fy + std::sin(a1) * fanR;
                const Color4 bladeC = ((r & 1) == 0) ? sakura : Color4{ 0.14f, 0.96f, 1.0f, 0.92f };
                WinPlatform::DrawTriangle(fx, fy, px0, py0, px1, py1, bladeC);
                // Razor outer rim + dark rib edge
                const float rx0 = fx + std::cos(a0) * (fanR + 2.4f);
                const float ry0 = fy + std::sin(a0) * (fanR + 2.4f);
                const float rx1 = fx + std::cos(a1) * (fanR + 2.4f);
                const float ry1 = fy + std::sin(a1) * (fanR + 2.4f);
                WinPlatform::DrawTriangle(px0, py0, rx0, ry0, rx1, ry1, cyanTr);
                WinPlatform::DrawTriangle(fx, fy, px0, py0, fx + std::cos(a0) * (fanR * 0.95f) + std::sin(a0) * 1.1f,
                                          fy + std::sin(a0) * (fanR * 0.95f) - std::cos(a0) * 1.1f, ribCol);
            }
            DrawInkCircleApprox(fx, fy, 4.6f * scale, goldRiv);
        };

        if (bState == InkBossState::FanGustCast) {
            const float fAng = facingR ? 0.0f : 180.0f;
            drawFoldingFan(wx + dir * 14.0f, by - 25.0f, fAng - 14.0f, 1.15f);
            drawFoldingFan(wx + dir * 11.0f, by - 16.0f, fAng + 18.0f, 1.05f);
        } else if (bState == InkBossState::FanRicochetCast) {
            drawFoldingFan(wx - 15.0f, by - 34.0f, -135.0f, 1.02f);
            drawFoldingFan(wx + 15.0f, by - 34.0f, -45.0f, 1.02f);
        } else if ((bState == InkBossState::FanVaultArc && comboStep == 1) ||
                   bState == InkBossState::FanCycloneCast) {
            const float spin = globalTime * 540.0f;
            drawFoldingFan(wx, by - 22.0f, spin, 1.08f);
            drawFoldingFan(wx, by - 22.0f, spin + 180.0f, 1.08f);
        } else {
            drawFoldingFan(wx + dir * 11.0f, by - 21.0f, facingR ? -26.0f : 206.0f, 0.94f);
            drawFoldingFan(wx - dir * 11.0f, by - 19.0f, facingR ? 156.0f : 24.0f, 0.84f);
        }
    };

    // Draw shared ground shockwaves (Boss 0, 1 & 2 cyclones)
    for (int i = 0; i < 4; ++i) {
        const InkShockwave& sw = boss.waves[i];
        if (!sw.active) continue;
        const float wx = sw.x - camX;
        const float wy = sw.y - camY;
        const float wd = (sw.vx >= 0.0f) ? 1.0f : -1.0f;
        const float fade = std::min(1.0f, sw.life / 0.28f);
        const float age = std::max(0.0f, 2.6f - sw.life);
        const float hScale = std::min(1.0f, 0.20f + 0.80f * (age / 0.08f));
        if (boss.bossType == 2) {
            // Swirling sakura-cyan cyclone wave pillar
            const float hWave = (46.0f + std::sin(globalTime * 24.0f + (float)i) * 5.0f) * hScale;
            DrawInkSoftHalo(wx, wy - hWave * 0.45f, 28.0f, { 0.98f, 0.30f, 0.54f, 0.38f * fade }, { 0.14f, 0.96f, 1.0f, 0.0f }, 12);
            WinPlatform::DrawTriangle(wx - 20.0f, wy - hWave, { 0.14f, 0.96f, 1.0f, 0.82f * fade },
                                      wx + 20.0f, wy - hWave, { 0.98f, 0.30f, 0.54f, 0.86f * fade },
                                      wx, wy, { 0.08f, 0.06f, 0.12f, 0.96f * fade });
            WinPlatform::DrawTriangle(wx - 11.0f, wy - hWave * 0.72f, { 1.0f, 0.94f, 0.96f, 0.88f * fade },
                                      wx + 11.0f, wy - hWave * 0.72f, { 0.14f, 0.96f, 1.0f, 0.92f * fade },
                                      wx + wd * 3.0f, wy, { 1.0f, 0.30f, 0.54f, 0.90f * fade });
            WinPlatform::DrawRotatedQuad(wx, wy - hWave * 0.52f + std::sin(globalTime * 18.0f) * 8.0f,
                                         28.0f, 3.0f, -wd * 16.0f, { 0.14f, 0.96f, 1.0f, 0.88f * fade });
            continue;
        }
        const Color4 cWave = (boss.bossType == 1) ? Color4{ 0.14f, 0.96f, 1.0f, 0.96f * fade }
                           : (boss.bossType == 7) ? Color4{ 0.98f, 0.78f, 0.22f, 0.96f * fade }
                                                  : Color4{ 0.92f, 0.18f, 0.12f, 0.96f * fade };
        DrawInkSoftHalo(wx, wy - 14.0f * hScale, 24.0f, { 1.0f, 0.22f, 0.34f, 0.40f * fade }, { 0.14f, 0.96f, 1.0f, 0.0f }, 10);
        WinPlatform::DrawTriangle(wx - wd * 22.0f, wy, { 0.05f, 0.04f, 0.07f, 0.94f * fade },
                                  wx + wd * 10.0f, wy, cWave,
                                  wx + wd * 2.0f, wy - 32.0f * hScale, { 0.08f, 0.06f, 0.10f, 0.96f * fade });
        WinPlatform::DrawTriangle(wx - wd * 8.0f, wy, cWave,
                                  wx + wd * 12.0f, wy, { 1.0f, 0.90f, 0.48f, 0.94f * fade },
                                  wx + wd * 6.0f, wy - 20.0f * hScale, { 1.0f, 0.96f, 0.90f, 0.96f * fade });
    }

    if (boss.bossType == 1) {
        // Boss #2 REDESIGNED: Shrine Archon / 悬殿墨傀 — unified procedural Cyber-Ink silhouette (NO raster PNG!)
        const float sx = boss.x - camX;
        const float sy = boss.y - camY;
        const bool phase2 = (boss.hp <= 3);
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const bool stunFlick = (boss.state == InkBossState::DiveStun && (((int)(globalTime * 22.0f)) & 1) == 0);
        const float bob = (boss.state == InkBossState::DiveStun) ? 0.0f : std::sin(globalTime * 3.4f) * 3.2f;
        const float by = sy + bob;
        const Color4 armorCol = hitFlash ? Color4{ 1.0f, 0.96f, 0.80f, 1.0f }
                              : (stunFlick ? Color4{ 0.18f, 0.22f, 0.30f, 0.85f } : Color4{ 0.06f, 0.06f, 0.09f, 1.0f });
        const Color4 trimCol  = (phase2 || boss.state == InkBossState::LaserTelegraph || boss.state == InkBossState::LaserSweep)
                              ? Color4{ 1.0f, 0.18f, 0.42f, 0.98f } : Color4{ 0.14f, 0.96f, 1.0f, 0.96f };
        const Color4 redTrim  = hitFlash ? Color4{ 1.0f, 0.90f, 0.42f, 1.0f } : Color4{ 0.92f, 0.18f, 0.24f, 0.98f };

        DrawInkSoftHalo(sx, by, 40.0f, { trimCol.r, trimCol.g, trimCol.b, 0.16f }, { trimCol.r, trimCol.g, trimCol.b, 0.0f }, 16);
        WinPlatform::DrawRotatedQuad(sx, by, 54.0f, 54.0f, globalTime * 36.0f, { trimCol.r, trimCol.g, trimCol.b, 0.16f });
        WinPlatform::DrawRotatedQuad(sx, by, 54.0f, 54.0f, globalTime * 36.0f + 45.0f, { redTrim.r, redTrim.g, redTrim.b, 0.14f });

        const float sway = std::sin(globalTime * 5.2f) * 5.0f;
        for (int b = -1; b <= 1; ++b) {
            const float bx = sx + (float)b * 14.0f;
            const float len = (b == 0) ? 38.0f : 30.0f;
            WinPlatform::DrawPolyQuad(bx - 4.0f, by + 12.0f, armorCol, bx + 4.0f, by + 12.0f, armorCol,
                                      bx + 3.2f + sway * (b == 0 ? 1.0f : 0.7f), by + 12.0f + len, redTrim,
                                      bx - 3.2f + sway * (b == 0 ? 1.0f : 0.7f), by + 12.0f + len, redTrim);
            WinPlatform::DrawQuad(bx - 1.0f + sway * 0.35f, by + 18.0f, 2.0f, len * 0.6f, { trimCol.r, trimCol.g, trimCol.b, 0.72f });
        }

        const bool isLaser = (boss.state == InkBossState::LaserTelegraph || boss.state == InkBossState::LaserSweep);
        const bool isDive  = (boss.state == InkBossState::DiveTelegraph || boss.state == InkBossState::DiveSlam);
        const float wingSpread = isLaser ? 44.0f : (isDive ? 22.0f : (34.0f + std::sin(globalTime * 4.0f) * 3.0f));
        const float wingAng = isDive ? 64.0f : (isLaser ? -18.0f : 12.0f);
        for (int side = -1; side <= 1; side += 2) {
            const float wx = sx + (float)side * wingSpread;
            const float wy = by - 4.0f + (isDive ? 10.0f : std::sin(globalTime * 3.6f + (float)side) * 2.5f);
            const float ang = (float)side * wingAng;
            WinPlatform::DrawRotatedQuad(wx, wy, 15.5f, 36.5f, ang, kProjInkRim);
            WinPlatform::DrawRotatedQuad(wx, wy, 13.0f, 34.0f, ang, armorCol);
            WinPlatform::DrawRotatedQuad(wx + (float)side * 4.0f, wy, 3.0f, 32.0f, ang, trimCol);
            WinPlatform::DrawTriangle(wx - 4.0f, wy + 15.0f, wx + 4.0f, wy + 15.0f, wx + (float)side * 2.0f, wy + 28.0f, redTrim);
        }

        WinPlatform::DrawPolyQuad(sx - 20.0f, by - 16.0f, kProjInkRim, sx + 20.0f, by - 16.0f, kProjInkRim,
                                  sx + 15.0f, by + 20.0f, kProjInkRim, sx - 15.0f, by + 20.0f, kProjInkRim);
        WinPlatform::DrawPolyQuad(sx - 18.0f, by - 14.0f, armorCol, sx + 18.0f, by - 14.0f, armorCol,
                                  sx + 13.0f, by + 18.0f, armorCol, sx - 13.0f, by + 18.0f, armorCol);
        WinPlatform::DrawQuad(sx - 14.0f, by + 2.0f, 28.0f, 2.2f, redTrim);
        WinPlatform::DrawQuad(sx - 11.0f, by + 9.0f, 22.0f, 1.5f, trimCol);
        WinPlatform::DrawQuad(sx - 1.5f, by - 12.0f, 3.0f, 28.0f, trimCol);
        WinPlatform::DrawRotatedQuad(sx, by + 2.0f, 11.5f, 11.5f, 45.0f, kProjInkRim);
        WinPlatform::DrawRotatedQuad(sx, by + 2.0f, 9.0f, 9.0f, 45.0f, trimCol);
        WinPlatform::DrawRotatedQuad(sx, by + 2.0f, 4.4f, 4.4f, 45.0f, { 1.0f, 0.96f, 0.92f, 0.98f });
        WinPlatform::DrawPolyQuad(sx - 28.0f, by - 19.0f, armorCol, sx + 28.0f, by - 19.0f, armorCol,
                                  sx + 20.0f, by - 10.0f, armorCol, sx - 20.0f, by - 10.0f, armorCol);
        WinPlatform::DrawTriangle(sx - 34.0f, by - 25.0f, sx - 20.0f, by - 19.0f, sx - 24.0f, by - 14.0f, armorCol);
        WinPlatform::DrawTriangle(sx + 34.0f, by - 25.0f, sx + 20.0f, by - 19.0f, sx + 24.0f, by - 14.0f, armorCol);
        WinPlatform::DrawQuad(sx - 28.0f, by - 19.0f, 56.0f, 2.2f, redTrim);

        DrawInkCircleApprox(sx, by - 22.0f, 13.5f, armorCol);
        WinPlatform::DrawTriangle(sx - 10.0f, by - 26.0f, sx - 4.0f, by - 27.0f, sx - 13.0f, by - 40.0f, armorCol);
        WinPlatform::DrawTriangle(sx + 4.0f,  by - 27.0f, sx + 10.0f, by - 26.0f, sx + 13.0f, by - 40.0f, armorCol);
        WinPlatform::DrawTriangle(sx - 5.0f, by - 28.0f, sx - 1.5f, by - 29.0f, sx - 3.5f, by - 36.0f, { 0.98f, 0.78f, 0.30f, 0.98f });
        WinPlatform::DrawTriangle(sx + 1.5f, by - 29.0f, sx + 5.0f, by - 28.0f, sx + 3.5f, by - 36.0f, { 0.98f, 0.78f, 0.30f, 0.98f });
        WinPlatform::DrawQuad(sx - 7.5f, by - 23.0f, 15.0f, 2.6f, { 1.0f, 0.16f, 0.42f, 1.0f });
        WinPlatform::DrawQuad(sx - 4.5f, by - 22.2f, 9.0f, 1.0f, { 1.0f, 0.96f, 0.92f, 1.0f });

        if (boss.state == InkBossState::DiveTelegraph || boss.state == InkBossState::DiveSlam) {
            const float fy = boss.floorY - camY;
            const float pulse = 0.55f + 0.45f * std::sin(globalTime * 34.0f);
            WinPlatform::DrawQuad(sx - 18.0f, by + 18.0f, 36.0f, std::max(0.0f, fy - (by + 18.0f)), { 1.0f, 0.18f, 0.36f, 0.22f * pulse });
            WinPlatform::DrawQuad(sx - 1.5f, by + 18.0f, 3.0f, std::max(0.0f, fy - (by + 18.0f)), { 0.14f, 0.96f, 1.0f, 0.65f * pulse });
        }
        return;
    }

    if (boss.bossType == 2) {
        // Boss #3: Gale Fan-Master / 绯扇墨客
        const float sx = boss.x - camX, sy = boss.y - camY;
        // Flowing horizontal sakura-cyan wind ribbons during active gust push
        if (std::fabs(boss.windPushVx) > 1.0f) {
            const float wDir = (boss.windPushVx > 0.0f) ? 1.0f : -1.0f;
            const float aLeft = boss.arenaLeft - camX;
            const float aSpan = std::max(120.0f, boss.arenaRight - boss.arenaLeft);
            const float fy = boss.floorY - camY;
            for (int r = 0; r < 9; ++r) {
                const float laneY = fy - 18.0f - (float)r * 24.0f;
                const float speed = 280.0f + (float)(r % 3) * 65.0f;
                float u = std::fmod(globalTime * speed * wDir + (float)r * 97.0f, aSpan);
                if (u < 0.0f) u += aSpan;
                const float rx = aLeft + u;
                const float rLen = 46.0f + (float)(r % 3) * 18.0f;
                const Color4 rc = (r & 1) ? Color4{ 0.14f, 0.96f, 1.0f, 0.42f }
                                          : Color4{ 1.0f, 0.40f, 0.64f, 0.36f };
                WinPlatform::DrawQuad(rx - rLen * 0.5f, laneY, rLen, 1.8f, rc);
            }
        }
        // Subtle telegraph cue during FanVaultArc crouch showing landing zone
        if (boss.state == InkBossState::FanVaultArc && boss.comboStep == 0) {
            const float tx = boss.targetX - camX;
            const float fy = boss.floorY - camY;
            const float pulse = 0.55f + 0.45f * std::sin(globalTime * 34.0f);
            WinPlatform::DrawQuad(tx - 16.0f, fy - 4.0f, 32.0f, 3.0f, { 1.0f, 0.30f, 0.54f, 0.72f * pulse });
            WinPlatform::DrawQuad(tx - 1.5f, fy - 44.0f, 3.0f, 40.0f, { 0.14f, 0.96f, 1.0f, 0.38f * pulse });
        }
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active) continue;
            const float bx = bl.x - camX, by = bl.y - camY;
            if (bl.kind == 1) {
                // Spinning 3-blade ricochet iron-fan disc (unified: Blue=parryable, Red=lethal, Gold=reflected)
                const float age = std::max(0.0f, bl.maxTimer - bl.timer);
                const float sc = bladeScaleIn(age, 0.16f);
                const float fade = bladeFadeOut(bl.timer, 0.28f);
                const float deg = bl.angleRad * kInkRadToDeg;
                const Color4 cMain = SemProjCol(bl.parryable, bl.reflected, fade);
                const Color4 cRim  = bl.reflected ? Color4{ 1.0f, 0.98f, 0.86f, fade }
                                   : (bl.parryable ? Color4{ kParryBlueHi.r, kParryBlueHi.g, kParryBlueHi.b, 0.96f * fade }
                                                   : Color4{ kLethalRedHi.r, kLethalRedHi.g, kLethalRedHi.b, 0.96f * fade });
                if (bl.reflected) drawParryTrail(bx, by, bl.vx, bl.vy, 52.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                DrawInkSoftHalo(bx, by, 21.0f * sc, { cMain.r, cMain.g, cMain.b, 0.24f * fade }, { cMain.r, cMain.g, cMain.b, 0.0f }, 12);
                const Color4 inkO{ kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, fade };
                for (int b = 0; b < 3; ++b) {
                    const float aRad = (deg + (float)b * 120.0f) * kInkDegToRad;
                    const float fx = std::cos(aRad), fy = std::sin(aRad);
                    const float rx = -fy, ry = fx;
                    WinPlatform::DrawTriangle(bx, by,
                                              bx + (fx * 19.5f - rx * 9.5f) * sc, by + (fy * 19.5f - ry * 9.5f) * sc,
                                              bx + (fx * 19.5f + rx * 9.5f) * sc, by + (fy * 19.5f + ry * 9.5f) * sc, inkO);
                    WinPlatform::DrawTriangle(bx, by,
                                              bx + (fx * 17.5f - rx * 7.5f) * sc, by + (fy * 17.5f - ry * 7.5f) * sc,
                                              bx + (fx * 17.5f + rx * 7.5f) * sc, by + (fy * 17.5f + ry * 7.5f) * sc, cMain);
                    WinPlatform::DrawTriangle(bx + (fx * 14.0f - rx * 7.2f) * sc, by + (fy * 14.0f - ry * 7.2f) * sc,
                                              bx + fx * 19.0f * sc, by + fy * 19.0f * sc,
                                              bx + (fx * 14.0f + rx * 7.2f) * sc, by + (fy * 14.0f + ry * 7.2f) * sc, cRim);
                }
                DrawInkCircleApprox(bx, by, 7.6f * sc, inkO);
                DrawInkCircleApprox(bx, by, 4.2f * sc, cRim);
            } else if (bl.kind == 5) {
                // Arched Wind Crescent (unified: Blue=parryable, Red=lethal, Gold=reflected + crisp dark ink outline)
                const float age = std::max(0.0f, bl.maxTimer - bl.timer);
                const float sc = bladeScaleIn(age, 0.14f);
                const float fade = bladeFadeOut(bl.timer, 0.24f);
                const float wd = (bl.vx >= 0.0f) ? 1.0f : -1.0f;
                const Color4 cMain = SemProjCol(bl.parryable, bl.reflected, 0.98f * fade);
                const Color4 cCore = bl.reflected ? Color4{ 1.0f, 0.98f, 0.84f, fade } : Color4{ 0.96f, 0.99f, 1.0f, fade };
                if (bl.reflected) drawParryTrail(bx, by, bl.vx, bl.vy, 52.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                DrawInkSoftHalo(bx, by, 20.0f * sc, { cMain.r, cMain.g, cMain.b, 0.24f * fade }, { cMain.r, cMain.g, cMain.b, 0.0f }, 10);
                WinPlatform::DrawTriangle(bx - wd * 12.2f * sc, by - 18.2f * sc, bx + wd * 16.5f * sc, by, bx - wd * 12.2f * sc, by + 18.2f * sc, { kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, fade });
                WinPlatform::DrawTriangle(bx - wd * 10.0f * sc, by - 16.0f * sc, bx + wd * 14.0f * sc, by, bx - wd * 10.0f * sc, by + 16.0f * sc, cMain);
                WinPlatform::DrawTriangle(bx - wd * 3.0f * sc, by - 12.5f * sc, bx + wd * 14.5f * sc, by, bx - wd * 3.0f * sc, by + 12.5f * sc, cCore);
                WinPlatform::DrawTriangle(bx - wd * 14.0f * sc, by - 10.0f * sc, bx + wd * 4.0f * sc, by, bx - wd * 14.0f * sc, by + 10.0f * sc, { 0.06f, 0.07f, 0.10f, 0.90f * fade });
            }
        }
        drawFanMaster(sx, sy, boss.facingRight, boss.state, boss.comboStep);
        return;
    }

    if (boss.bossType == 3) {
        // Boss #4: Ink Weaver / 织墨蛛姬
        const float sx = boss.x - camX, sy = boss.y - camY;
        const float bob = std::sin(globalTime * 3.6f) * 3.0f;
        const float by = sy + bob;
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const Color4 armorCol = hitFlash ? Color4{ 1.0f, 0.94f, 0.82f, 1.0f } : Color4{ 0.06f, 0.05f, 0.10f, 1.0f };
        const Color4 ameth{ 0.86f, 0.36f, 1.0f, 0.98f };
        const Color4 cyanTr{ 0.18f, 0.96f, 1.0f, 0.92f };

        for (int i = 0; i < 6; ++i) {
            DrawBossHazardLineAnim(boss.lines[i], camX, camY, globalTime,
                                   { 0.92f, 0.72f, 1.0f, 1.0f },
                                   { 1.0f, 0.16f, 0.58f, 1.0f },
                                   { 1.0f, 0.96f, 1.0f, 1.0f });
        }
        for (int i = 0; i < 6; ++i) {
            DrawBossPillarAnim(boss.pillars[i], camX, camY, globalTime, false);
        }
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active || bl.kind != 2) continue;
            const float nx = bl.x - camX, ny = bl.y - camY;
            const float len = std::hypot(nx - sx, ny - (by - 4.0f));
            const float ang = std::atan2(ny - (by - 4.0f), nx - sx) * kInkRadToDeg;
            const Color4 nc = SemProjCol(bl.parryable, bl.reflected, 1.0f);
            WinPlatform::DrawRotatedQuad((sx + nx) * 0.5f, ((by - 4.0f) + ny) * 0.5f, len, 1.8f, ang, nc);
            const float nd = (bl.vx >= 0.0f) ? 1.0f : -1.0f;
            WinPlatform::DrawTriangle(nx - nd * 16.0f, ny - 5.0f, nx - nd * 16.0f, ny + 5.0f, nx + nd * 18.0f, ny, nc);
            WinPlatform::DrawTriangle(nx - nd * 10.0f, ny - 2.5f, nx - nd * 10.0f, ny + 2.5f, nx + nd * 14.0f, ny, { 1.0f, 0.98f, 1.0f, 1.0f });
        }
        if (boss.state == InkBossState::CocoonBurst) {
            const float pulse = 0.85f + 0.15f * std::sin(globalTime * 42.0f);
            DrawInkSoftHalo(sx, by, 44.0f * pulse, { 0.98f, 0.24f, 0.82f, 0.45f }, { 0.98f, 0.24f, 0.82f, 0.0f }, 16);
            WinPlatform::DrawRotatedQuad(sx, by, 44.0f * pulse, 44.0f * pulse, globalTime * 150.0f, { 0.98f, 0.78f, 0.30f, 0.38f });
        }
        if (boss.state == InkBossState::NeedleTelegraph) {
            const float dir = boss.facingRight ? 1.0f : -1.0f;
            WinPlatform::DrawQuad(dir > 0 ? sx : (sx - 360.0f), by - 5.0f, 360.0f, 2.0f, { 0.18f, 0.96f, 1.0f, 0.76f });
        }
        DrawInkSoftHalo(sx, by, 34.0f, { ameth.r, ameth.g, ameth.b, 0.24f }, { ameth.r, ameth.g, ameth.b, 0.0f }, 14);
        for (int side = -1; side <= 1; side += 2) {
            for (int leg = 0; leg < 2; ++leg) {
                const float swayL = std::sin(globalTime * 4.5f + (float)(side + leg * 2)) * 5.0f;
                const float jx = sx + (float)side * (16.0f + (float)leg * 12.0f);
                const float jy = by - 14.0f + (float)leg * 8.0f + swayL * 0.4f;
                const float tx = sx + (float)side * (30.0f + (float)leg * 14.0f);
                const float ty = by + 4.0f + (float)leg * 12.0f + swayL;
                WinPlatform::DrawTriangle(sx + (float)side * 6.0f, by - 4.0f, jx, jy - 2.0f, jx, jy + 2.0f, armorCol);
                WinPlatform::DrawTriangle(jx, jy - 1.8f, jx, jy + 1.8f, tx, ty, ameth);
            }
        }
        const float sway = std::sin(globalTime * 6.0f) * 4.5f;
        WinPlatform::DrawPolyQuad(sx - 9.0f, by - 12.0f, armorCol, sx + 9.0f, by - 12.0f, armorCol,
                                  sx + 15.0f + sway, by + 24.0f, { 0.24f, 0.08f, 0.34f, 0.96f },
                                  sx - 15.0f + sway, by + 24.0f, { 0.24f, 0.08f, 0.34f, 0.96f });
        WinPlatform::DrawQuad(sx - 8.0f, by - 6.0f, 16.0f, 2.0f, ameth);
        WinPlatform::DrawQuad(sx - 11.0f + sway * 0.6f, by + 18.0f, 22.0f, 1.8f, cyanTr);
        DrawInkCircleApprox(sx, by - 18.0f, 11.0f, armorCol);
        WinPlatform::DrawTriangle(sx - 9.0f, by - 22.0f, sx + 9.0f, by - 22.0f, sx, by - 36.0f, armorCol);
        WinPlatform::DrawTriangle(sx - 14.0f, by - 25.0f, sx - 2.0f, by - 24.0f, sx - 8.0f, by - 31.0f, { 0.98f, 0.80f, 0.32f, 0.96f });
        WinPlatform::DrawTriangle(sx + 2.0f, by - 24.0f, sx + 14.0f, by - 25.0f, sx + 8.0f, by - 31.0f, { 0.98f, 0.80f, 0.32f, 0.96f });
        WinPlatform::DrawQuad(sx - 5.0f, by - 19.0f, 3.6f, 1.8f, ameth);
        WinPlatform::DrawQuad(sx + 1.4f, by - 19.0f, 3.6f, 1.8f, ameth);
        WinPlatform::DrawRotatedQuad(sx + (boss.facingRight ? 14.0f : -14.0f), by - 2.0f, 30.0f, 2.0f, boss.facingRight ? -10.0f : 190.0f, cyanTr);
        return;
    }

    if (boss.bossType == 4) {
        // Boss #5: Astral Shogun / 苍穹天尊
        const float sx = boss.x - camX, sy = boss.y - camY;
        const float dir = boss.facingRight ? 1.0f : -1.0f;
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const Color4 armorCol = hitFlash ? Color4{ 1.0f, 0.96f, 0.82f, 1.0f } : Color4{ 0.06f, 0.055f, 0.08f, 1.0f };
        const Color4 goldCol{ 0.98f, 0.78f, 0.24f, 0.98f };
        const Color4 cyanTr{ 0.14f, 0.96f, 1.0f, 0.92f };
        const Color4 crimCol{ 0.92f, 0.18f, 0.16f, 0.98f };

        for (int i = 0; i < 3; ++i) {
            if (boss.afterAlpha[i] <= 0.02f) continue;
            const float ax = boss.afterX[i] - camX, ay = boss.afterY[i] - camY;
            const float aa = boss.afterAlpha[i] * 0.55f;
            WinPlatform::DrawPolyQuad(ax - 12.0f, ay - 36.0f, { 0.12f, 0.94f, 1.0f, aa }, ax + 12.0f, ay - 36.0f, { 0.12f, 0.94f, 1.0f, aa },
                                      ax + 16.0f, ay, { 0.08f, 0.24f, 0.42f, aa * 0.4f }, ax - 16.0f, ay, { 0.08f, 0.24f, 0.42f, aa * 0.4f });
            DrawInkCircleApprox(ax, ay - 41.0f, 11.0f, { 0.12f, 0.94f, 1.0f, aa });
        }
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active) continue;
            const float bx = bl.x - camX, by = bl.y - camY;
            if (bl.kind == 0) {
                const float age = std::max(0.0f, bl.maxTimer - bl.timer);
                const float sc = bl.falling ? 1.0f : bladeScaleIn(age, 0.18f);
                const Color4 swCol = SemProjCol(bl.parryable, bl.reflected, 1.0f);
                if (!bl.falling) {
                    const float fy = boss.floorY - camY;
                    WinPlatform::DrawQuad(bx - 1.2f, by + 16.0f * sc, 2.4f, std::max(0.0f, fy - (by + 16.0f * sc)), { swCol.r, swCol.g, swCol.b, 0.48f * sc });
                }
                WinPlatform::DrawQuad(bx - 3.6f * sc, by - 22.0f * sc, 7.2f * sc, 36.0f * sc, armorCol);
                WinPlatform::DrawQuad(bx - 1.8f * sc, by - 20.0f * sc, 3.6f * sc, 34.0f * sc, swCol);
                WinPlatform::DrawQuad(bx - 9.0f * sc, by - 14.0f * sc, 18.0f * sc, 3.0f * sc, goldCol);
                WinPlatform::DrawTriangle(bx - 3.6f * sc, by + 14.0f * sc, bx + 3.6f * sc, by + 14.0f * sc, bx, by + 26.0f * sc, swCol);
            } else if (bl.kind == 3) {
                const float age = std::max(0.0f, bl.maxTimer - bl.timer);
                const float sc = bladeScaleIn(age, 0.14f);
                const float fade = bladeFadeOut(bl.timer, 0.24f);
                const float wd = (bl.vx >= 0.0f) ? 1.0f : -1.0f;
                const Color4 wc = SemProjCol(bl.parryable, bl.reflected, fade);
                if (bl.reflected) drawParryTrail(bx, by - 24.0f, bl.vx, bl.vy, 56.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                DrawInkSoftHalo(bx, by - 24.0f, 25.0f * sc, { wc.r, wc.g, wc.b, 0.24f * fade }, { wc.r, wc.g, wc.b, 0.0f }, 12);
                WinPlatform::DrawTriangle(bx - wd * 20.5f * sc, by + 2.0f, bx + wd * 14.5f * sc, by + 2.0f, bx + wd * 4.5f * sc, by - 53.0f * sc, { kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, fade });
                WinPlatform::DrawTriangle(bx - wd * 18.0f * sc, by, bx + wd * 12.0f * sc, by, bx + wd * 4.0f * sc, by - 50.0f * sc, wc);
                WinPlatform::DrawTriangle(bx - wd * 6.0f * sc, by, bx + wd * 14.0f * sc, by, bx + wd * 8.0f * sc, by - 42.0f * sc, { 0.96f, 0.99f, 1.0f, 0.98f * fade });
            } else if (bl.kind == 4) {
                const float age = std::max(0.0f, bl.maxTimer - bl.timer);
                const float sc = bladeScaleIn(age, 0.14f);
                const float fade = bl.falling ? bladeFadeOut(bl.timer, 0.22f) : 1.0f;
                const float deg = bl.angleRad * kInkRadToDeg;
                const Color4 bc = SemProjCol(bl.parryable, bl.reflected, fade);
                WinPlatform::DrawRotatedQuad(bx, by, 30.0f * sc, 5.4f * sc, deg, bc);
                WinPlatform::DrawRotatedQuad(bx, by, 26.0f * sc, 2.2f * sc, deg, { 1.0f, 0.96f, 0.88f, fade });
            }
        }
        if (boss.state == InkBossState::WarpTelegraph) {
            // Unmistakable pre-teleport dissolve + arrival beacon + contracting diamond rings + phantom silhouette!
            const float prog = std::max(0.0f, std::min(1.0f, 1.0f - boss.stateTimer / std::max(0.05f, boss.warpMaxTimer)));
            const float tx = boss.targetX - camX;
            const float ty = boss.targetY - camY;
            const float fy = boss.floorY - camY;
            const float dissolveA = (1.0f - prog) * 0.78f;

            // Fading cyan dissolve ring & sparks at departure point (sx, sy)
            DrawInkSoftHalo(sx, sy - 24.0f, 34.0f * (1.0f - prog * 0.5f), { 0.14f, 0.96f, 1.0f, dissolveA * 0.55f }, { 0.14f, 0.96f, 1.0f, 0.0f }, 12);
            WinPlatform::DrawRotatedQuad(sx, sy - 24.0f, 36.0f * (1.0f - prog * 0.6f), 3.0f, 45.0f, { 0.14f, 0.96f, 1.0f, dissolveA });
            WinPlatform::DrawRotatedQuad(sx, sy - 24.0f, 3.0f, 36.0f * (1.0f - prog * 0.6f), 45.0f, { 0.98f, 0.80f, 0.28f, dissolveA });

            // Tall golden-cyan arrival light column spanning sky-to-floor at (tx, ty)
            const float colW = 40.0f - 26.0f * prog;
            const float colA = 0.22f + 0.42f * prog;
            WinPlatform::DrawQuad(tx - colW * 0.5f, ty - 180.0f, colW, std::max(220.0f, fy - (ty - 180.0f)),
                                  { 0.14f, 0.96f, 1.0f, colA * 0.55f });
            WinPlatform::DrawQuad(tx - colW * 0.24f, ty - 180.0f, colW * 0.48f, std::max(220.0f, fy - (ty - 180.0f)),
                                  { 0.98f, 0.86f, 0.36f, colA });

            // Two counter-rotating contracting diamond summoning rings centering on arrival torso
            const float ringSz = 64.0f * (1.0f - prog * 0.68f);
            WinPlatform::DrawRotatedQuad(tx, ty - 24.0f, ringSz, 3.0f, 45.0f + prog * 90.0f, { 0.14f, 0.96f, 1.0f, 0.88f });
            WinPlatform::DrawRotatedQuad(tx, ty - 24.0f, 3.0f, ringSz, 45.0f + prog * 90.0f, { 0.14f, 0.96f, 1.0f, 0.88f });
            WinPlatform::DrawRotatedQuad(tx, ty - 24.0f, ringSz * 0.80f, 2.5f, -prog * 120.0f, { 0.98f, 0.82f, 0.28f, 0.92f });
            WinPlatform::DrawRotatedQuad(tx, ty - 24.0f, 2.5f, ringSz * 0.80f, -prog * 120.0f, { 0.98f, 0.82f, 0.28f, 0.92f });

            // Ground / air arrival target brackets (tx ± 22)
            WinPlatform::DrawQuad(tx - 24.0f, ty - 2.0f, 12.0f, 3.0f, goldCol);
            WinPlatform::DrawQuad(tx + 12.0f, ty - 2.0f, 12.0f, 3.0f, goldCol);
            WinPlatform::DrawQuad(tx - 24.0f, ty - 12.0f, 3.0f, 12.0f, cyanTr);
            WinPlatform::DrawQuad(tx + 21.0f, ty - 12.0f, 3.0f, 12.0f, cyanTr);

            // Translucent cyan-gold Shogun phantom silhouette materializing at destination
            const float phA = 0.22f + 0.48f * prog;
            const Color4 phBody{ 0.14f, 0.94f, 1.0f, phA };
            const Color4 phGold{ 0.98f, 0.82f, 0.28f, phA };
            WinPlatform::DrawPolyQuad(tx - 13.0f, ty - 36.0f, phBody, tx + 13.0f, ty - 36.0f, phBody,
                                      tx + 17.0f, ty, { 0.10f, 0.36f, 0.56f, phA * 0.65f },
                                      tx - 17.0f, ty, { 0.10f, 0.36f, 0.56f, phA * 0.65f });
            WinPlatform::DrawQuad(tx - 15.0f, ty - 31.0f, 30.0f, 3.0f, phGold);
            DrawInkCircleApprox(tx, ty - 43.0f, 13.0f, phBody);
            WinPlatform::DrawTriangle(tx - 14.0f, ty - 47.0f, tx - 5.0f, ty - 47.0f, tx - 12.0f, ty - 65.0f, phGold);
            WinPlatform::DrawTriangle(tx + 5.0f, ty - 47.0f, tx + 14.0f, ty - 47.0f, tx + 12.0f, ty - 65.0f, phGold);
            return;
        }
        const float haloY = sy - 34.0f;
        DrawInkSoftHalo(sx, haloY, 44.0f, { 1.0f, 0.82f, 0.26f, 0.26f }, { 1.0f, 0.62f, 0.14f, 0.0f }, 16);
        WinPlatform::DrawRotatedQuad(sx, haloY, 52.0f, 52.0f, globalTime * 28.0f, { 0.98f, 0.78f, 0.24f, 0.24f });
        WinPlatform::DrawRotatedQuad(sx, haloY, 52.0f, 52.0f, globalTime * 28.0f + 45.0f, { 0.14f, 0.96f, 1.0f, 0.18f });
        const float sway = std::sin(globalTime * 5.8f) * 6.0f;
        WinPlatform::DrawTriangle(sx - dir * 8.0f, sy - 36.0f, sx - dir * (28.0f + sway), sy - 2.0f, sx + dir * 6.0f, sy - 1.0f, { 0.10f, 0.05f, 0.06f, 0.94f });
        WinPlatform::DrawPolyQuad(sx - 13.0f, sy - 36.0f, armorCol, sx + 13.0f, sy - 36.0f, armorCol,
                                  sx + 17.0f, sy, armorCol, sx - 17.0f, sy, armorCol);
        WinPlatform::DrawQuad(sx - 15.0f, sy - 31.0f, 30.0f, 3.0f, goldCol);
        WinPlatform::DrawQuad(sx - 14.0f, sy - 21.0f, 28.0f, 2.4f, crimCol);
        WinPlatform::DrawQuad(sx - 1.6f, sy - 35.0f, 3.2f, 26.0f, goldCol);
        WinPlatform::DrawRotatedQuad(sx - 16.0f, sy - 32.0f, 13.0f, 8.0f, -22.0f, armorCol);
        WinPlatform::DrawRotatedQuad(sx + 16.0f, sy - 32.0f, 13.0f, 8.0f,  22.0f, armorCol);
        WinPlatform::DrawRotatedQuad(sx - 17.0f, sy - 35.0f, 13.0f, 1.8f, -22.0f, goldCol);
        WinPlatform::DrawRotatedQuad(sx + 17.0f, sy - 35.0f, 13.0f, 1.8f,  22.0f, goldCol);
        const float hx = sx, hy = sy - 43.0f;
        DrawInkCircleApprox(hx, hy, 13.5f, armorCol);
        WinPlatform::DrawTriangle(hx - 14.0f, hy - 4.0f, hx - 5.0f, hy - 4.0f, hx - 12.0f, hy - 22.0f, goldCol);
        WinPlatform::DrawTriangle(hx + 5.0f, hy - 4.0f, hx + 14.0f, hy - 4.0f, hx + 12.0f, hy - 22.0f, goldCol);
        WinPlatform::DrawRotatedQuad(hx, hy - 14.0f, 8.5f, 8.5f, 45.0f, { 1.0f, 0.96f, 0.80f, 0.96f });
        WinPlatform::DrawQuad(hx + dir * 1.5f - 4.5f, hy - 1.5f, 3.8f, 2.0f, { 1.0f, 0.98f, 0.84f, 1.0f });
        WinPlatform::DrawQuad(hx + dir * 1.5f + 1.5f, hy - 1.5f, 3.8f, 2.0f, { 1.0f, 0.98f, 0.84f, 1.0f });
        const float bAng = (boss.state == InkBossState::ComboSlash) ? (dir > 0.0f ? 0.0f : 180.0f) : (dir > 0.0f ? -30.0f : 210.0f);
        WinPlatform::DrawRotatedQuad(hx + dir * 15.0f, sy - 24.0f, 52.0f, 6.2f, bAng, goldCol);
        WinPlatform::DrawRotatedQuad(hx + dir * 15.0f, sy - 24.0f, 48.0f, 3.4f, bAng, armorCol);
        WinPlatform::DrawRotatedQuad(hx + dir * 15.0f, sy - 24.0f, 44.0f, 1.4f, bAng, { 1.0f, 0.96f, 0.86f, 1.0f });
        return;
    }

    if (boss.bossType == 5) {
        // Boss #6: Roulette Dice-Fiend / 骰机墨魔 (Cuphead King Dice inspired)
        const float sx = boss.x - camX, sy = boss.y - camY;
        const bool p2 = (boss.hp <= 5);
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const float bob = std::sin(globalTime * 4.2f) * 2.8f;
        const float by = sy + bob;
        const Color4 suitInk = hitFlash ? Color4{ 1.0f, 0.95f, 0.84f, 1.0f } : Color4{ 0.06f, 0.045f, 0.09f, 1.0f };
        const Color4 magCol{ 1.0f, 0.24f, 0.72f, 0.98f };
        const Color4 goldCol{ 0.98f, 0.84f, 0.28f, 0.98f };
        const Color4 cyanTr{ 0.14f, 0.96f, 1.0f, 0.96f };

        // Diagonal crimson slot lasers (lines[])
        for (int i = 0; i < 6; ++i) {
            DrawBossHazardLineAnim(boss.lines[i], camX, camY, globalTime,
                                   { 1.0f, 0.58f, 0.86f, 1.0f },
                                   { 1.0f, 0.18f, 0.62f, 1.0f },
                                   { 1.0f, 0.96f, 0.84f, 1.0f });
        }
        // Marching Playing Cards (kind=6), Bouncing Coin Discs (kind=1), Magician Gloves (kind=9)
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active) continue;
            const float bx = bl.x - camX, bxY = bl.y - camY;
            if (bl.kind == 6) {
                const float age = std::max(0.0f, bl.maxTimer - bl.timer);
                const float e = std::min(1.0f, age / 0.16f);
                const float sc = 1.0f - (1.0f - e) * (1.0f - e);
                const float cw = 24.0f * sc, ch = 52.0f * sc;
                const Color4 br = SemProjCol(bl.parryable, bl.reflected, 1.0f);
                const Color4 bg = bl.parryable ? Color4{ 0.07f, 0.20f, 0.30f, 0.96f } : Color4{ 0.24f, 0.07f, 0.10f, 0.96f };
                const Color4 suit = bl.parryable ? kParryBlueHi : kLethalRed;
                DrawInkSoftHalo(bx, bxY - ch * 0.5f, 28.0f * sc,
                                { br.r, br.g, br.b, bl.parryable ? 0.40f : 0.28f },
                                { br.r, br.g, br.b, 0.0f }, 12);
                WinPlatform::DrawQuad(bx - cw * 0.5f - 2.5f, bxY - ch - 2.5f, cw + 5.0f, ch + 5.0f, suitInk);
                WinPlatform::DrawQuad(bx - cw * 0.5f - 1.5f, bxY - ch - 1.5f, cw + 3.0f, ch + 3.0f, br);
                WinPlatform::DrawQuad(bx - cw * 0.5f, bxY - ch, cw, ch, bg);
                WinPlatform::DrawRotatedQuad(bx, bxY - ch * 0.52f, 12.0f * sc, 12.0f * sc, 45.0f, suit);
                WinPlatform::DrawRotatedQuad(bx, bxY - ch * 0.52f, 5.5f * sc, 5.5f * sc, 45.0f, bl.parryable ? kParryBlue : Color4{ 1.0f, 0.94f, 0.88f, 1.0f });
                if (bl.parryable) {
                    WinPlatform::DrawRotatedQuad(bx - 3.5f * sc, bxY - ch - 6.0f, 7.0f * sc, 1.8f, -35.0f, kParryBlue);
                    WinPlatform::DrawRotatedQuad(bx + 3.5f * sc, bxY - ch - 6.0f, 7.0f * sc, 1.8f,  35.0f, kParryBlue);
                }
            } else if (bl.kind == 1) {
                const float age = std::max(0.0f, bl.maxTimer - bl.timer);
                const float sc = bladeScaleIn(age, 0.16f);
                const float fade = bladeFadeOut(bl.timer, 0.24f);
                const float deg = bl.angleRad * kInkRadToDeg;
                const Color4 c = SemProjCol(bl.parryable, bl.reflected, fade);
                if (bl.reflected) drawParryTrail(bx, bxY, bl.vx, bl.vy, 52.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                DrawInkSoftHalo(bx, bxY, 18.0f * sc, { c.r, c.g, c.b, 0.24f * fade }, { c.r, c.g, c.b, 0.0f }, 10);
                DrawInkCircleApprox(bx, bxY, 25.5f * sc, { kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, fade });
                DrawInkCircleApprox(bx, bxY, 22.0f * sc, c);
                DrawInkCircleApprox(bx, bxY, 14.5f * sc, { suitInk.r, suitInk.g, suitInk.b, fade });
                WinPlatform::DrawRotatedQuad(bx, bxY, 16.0f * sc, 3.0f * sc, deg, c);
                WinPlatform::DrawRotatedQuad(bx, bxY, 3.0f * sc, 16.0f * sc, deg, c);
            } else if (bl.kind == 9) {
                const float dirG = (bl.vx > 0.0f) ? 1.0f : ((bl.vx < 0.0f) ? -1.0f : ((bl.x < bl.originX) ? 1.0f : -1.0f));
                if (!bl.falling) {
                    const float u = std::max(0.0f, std::min(1.0f, 1.0f - bl.timer / std::max(0.01f, bl.maxTimer)));
                    const float mat = std::min(1.0f, u / 0.25f);
                    const float tx = bl.originX - camX;
                    const float pulse = 0.55f + 0.45f * std::sin(globalTime * 42.0f);
                    const float drawX = bx - dirG * (12.0f * u * u);
                    WinPlatform::DrawQuad(std::min(drawX, tx), bxY - 1.5f, std::fabs(tx - drawX), 3.0f,
                                          { kLethalRed.r, kLethalRed.g, kLethalRed.b, (0.45f + 0.40f * u) * pulse });
                    if (bl.x < bl.originX) {
                        const float rSz = (12.0f + 16.0f * u) * pulse;
                        WinPlatform::DrawRotatedQuad(tx, bxY, rSz, rSz, 45.0f, { 1.0f, 0.84f, 0.28f, (0.35f + 0.50f * u) });
                        WinPlatform::DrawRotatedQuad(tx, bxY, rSz * 0.52f, rSz * 0.52f, 45.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, (0.45f + 0.45f * u) });
                    }
                    const float gw = 32.0f * (0.6f + 0.4f * mat), gh = 26.0f * (0.6f + 0.4f * mat);
                    WinPlatform::DrawQuad(drawX - gw * 0.5f - 2.0f, bxY - gh * 0.5f - 2.0f, gw + 4.0f, gh + 4.0f, { suitInk.r, suitInk.g, suitInk.b, mat });
                    WinPlatform::DrawQuad(drawX - gw * 0.5f, bxY - gh * 0.5f, gw, gh, { 0.98f, 0.94f, 0.90f, 0.96f * mat });
                    WinPlatform::DrawQuad(drawX - dirG * gw * 0.5f - (dirG > 0 ? 4.0f : 0.0f), bxY - gh * 0.5f - 1.0f, 8.0f, gh + 2.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, mat });
                    WinPlatform::DrawQuad(drawX + dirG * 10.0f - 4.0f, bxY - 10.0f, 8.0f, 4.5f, { suitInk.r, suitInk.g, suitInk.b, mat });
                    WinPlatform::DrawQuad(drawX + dirG * 10.0f - 4.0f, bxY - 2.0f, 8.0f, 4.5f, { suitInk.r, suitInk.g, suitInk.b, mat });
                    WinPlatform::DrawQuad(drawX + dirG * 10.0f - 4.0f, bxY + 6.0f, 8.0f, 4.5f, { suitInk.r, suitInk.g, suitInk.b, mat });
                } else if (bl.rallyCount < 2) {
                    // Launch motion streak + crisp ivory glove with Crimson-Red lethal cuff
                    WinPlatform::DrawQuad(bx - dirG * 28.0f, bxY - 8.0f, 28.0f, 16.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.30f });
                    WinPlatform::DrawQuad(bx - 18.0f, bxY - 15.0f, 36.0f, 30.0f, suitInk);
                    WinPlatform::DrawQuad(bx - 16.0f, bxY - 13.0f, 32.0f, 26.0f, { 0.98f, 0.94f, 0.90f, 0.98f });
                    WinPlatform::DrawQuad(bx - dirG * 16.0f - (dirG > 0 ? 4.0f : 0.0f), bxY - 14.0f, 8.0f, 28.0f, kLethalRed);
                    WinPlatform::DrawQuad(bx + dirG * 12.0f - 4.0f, bxY - 11.0f, 8.0f, 5.0f, suitInk);
                    WinPlatform::DrawQuad(bx + dirG * 12.0f - 4.0f, bxY - 2.0f, 8.0f, 5.0f, suitInk);
                    WinPlatform::DrawQuad(bx + dirG * 12.0f - 4.0f, bxY + 7.0f, 8.0f, 5.0f, suitInk);
                } else {
                    // Phase 3: palm-to-palm recoil + expanding starburst ring
                    const float fade = std::max(0.0f, std::min(1.0f, bl.timer / std::max(0.01f, bl.maxTimer)));
                    const float u = 1.0f - fade;
                    WinPlatform::DrawQuad(bx - 16.0f, bxY - 13.0f, 32.0f, 26.0f, { 1.0f, 0.94f, 0.88f, fade });
                    WinPlatform::DrawQuad(bx - dirG * 16.0f - (dirG > 0 ? 4.0f : 0.0f), bxY - 14.0f, 8.0f, 28.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, fade });
                    if (bl.x < bl.originX) {
                        const float tx = bl.originX - camX;
                        const float r = 20.0f + 56.0f * u;
                        DrawInkSoftHalo(tx, bxY, r * 0.85f, { 1.0f, 0.84f, 0.28f, 0.56f * fade }, { 1.0f, 0.24f, 0.72f, 0.0f }, 14);
                        WinPlatform::DrawRotatedQuad(tx, bxY, r, r, 45.0f, { 1.0f, 0.24f, 0.72f, 0.55f * fade });
                        WinPlatform::DrawRotatedQuad(tx, bxY, r * 0.72f, r * 0.72f, 45.0f, { 1.0f, 0.94f, 0.58f, 0.85f * fade });
                    }
                }
            }
        }
        // Spinning holographic roulette ring(s)
        DrawInkSoftHalo(sx, by, p2 ? 56.0f : 44.0f, { magCol.r, magCol.g, magCol.b, 0.28f }, { goldCol.r, goldCol.g, goldCol.b, 0.0f }, 16);
        WinPlatform::DrawRotatedQuad(sx, by, 54.0f, 54.0f, globalTime * 48.0f, { goldCol.r, goldCol.g, goldCol.b, 0.24f });
        if (p2) {
            WinPlatform::DrawRotatedQuad(sx, by, 66.0f, 66.0f, -globalTime * 72.0f, { magCol.r, magCol.g, magCol.b, 0.26f });
        }
        // Flared obsidian-gold magician coattails & bowtie
        WinPlatform::DrawPolyQuad(sx - 14.0f, by + 6.0f, suitInk, sx + 14.0f, by + 6.0f, suitInk,
                                  sx + 24.0f, by + 28.0f, { 0.24f, 0.06f, 0.20f, 0.96f },
                                  sx - 24.0f, by + 28.0f, { 0.24f, 0.06f, 0.20f, 0.96f });
        WinPlatform::DrawTriangle(sx - 9.0f, by + 7.0f, sx, by + 11.0f, sx - 9.0f, by + 15.0f, magCol);
        WinPlatform::DrawTriangle(sx + 9.0f, by + 7.0f, sx, by + 11.0f, sx + 9.0f, by + 15.0f, magCol);
        WinPlatform::DrawQuad(sx - 2.5f, by + 8.5f, 5.0f, 5.0f, goldCol);
        // Die-Head (34x34 ivory cube with authentic 1..6 glowing pips; P2 splits into Slot-Core Jackpot Mask!)
        const float dieY = by - 12.0f;
        if (!p2) {
            WinPlatform::DrawQuad(sx - 20.0f, dieY - 20.0f, 40.0f, 40.0f, kProjInkRim);
            WinPlatform::DrawQuad(sx - 16.5f, dieY - 16.5f, 33.0f, 33.0f, hitFlash ? goldCol : Color4{ 0.93f, 0.89f, 0.81f, 1.0f });
            WinPlatform::DrawQuad(sx - 16.5f, dieY - 16.5f, 33.0f, 2.2f, magCol);
            const int face = std::max(1, std::min(6, boss.rouletteFace));
            auto pip = [&](float px, float py) { DrawInkCircleApprox(sx + px, dieY + py, 6.2f, (face & 1) ? magCol : suitInk); };
            if (face == 1 || face == 3 || face == 5) pip(0.0f, 0.0f);
            if (face >= 2) { pip(-9.0f, -9.0f); pip(9.0f, 9.0f); }
            if (face >= 4) { pip(9.0f, -9.0f); pip(-9.0f, 9.0f); }
            if (face == 6) { pip(-9.0f, 0.0f); pip(9.0f, 0.0f); }
        } else {
            // Split crimson-gold Slot-Core Jackpot Mask
            WinPlatform::DrawQuad(sx - 20.0f, dieY - 21.0f, 40.0f, 14.0f, suitInk);
            WinPlatform::DrawQuad(sx - 18.0f, dieY - 19.0f, 36.0f, 10.0f, { 0.98f, 0.92f, 0.82f, 1.0f });
            WinPlatform::DrawQuad(sx - 20.0f, dieY + 3.0f, 40.0f, 14.0f, suitInk);
            WinPlatform::DrawQuad(sx - 18.0f, dieY + 5.0f, 36.0f, 10.0f, { 0.98f, 0.92f, 0.82f, 1.0f });
            const float flicker = 0.72f + 0.28f * std::sin(globalTime * 36.0f);
            WinPlatform::DrawQuad(sx - 17.0f, dieY - 7.0f, 34.0f, 10.0f, { 1.0f, 0.16f, 0.56f, flicker });
            WinPlatform::DrawQuad(sx - 11.0f, dieY - 4.0f, 6.0f, 4.0f, goldCol);
            WinPlatform::DrawQuad(sx - 3.0f,  dieY - 4.0f, 6.0f, 4.0f, cyanTr);
            WinPlatform::DrawQuad(sx + 5.0f,  dieY - 4.0f, 6.0f, 4.0f, goldCol);
        }
        // Crooked gentleman top hat with cyan band
        WinPlatform::DrawRotatedQuad(sx + 4.0f, dieY - 21.0f, 30.0f, 4.0f, 10.0f, suitInk);
        WinPlatform::DrawRotatedQuad(sx + 6.0f, dieY - 30.0f, 18.0f, 15.0f, 10.0f, suitInk);
        WinPlatform::DrawRotatedQuad(sx + 5.0f, dieY - 24.0f, 18.5f, 3.0f, 10.0f, cyanTr);
        return;
    }

    if (boss.bossType == 6) {
        // Boss #7: Iron-Drake Express / 墨铁龙辇 (Cuphead Grim/Express 3-phase transformation!)
        const float sx = boss.x - camX, sy = boss.y - camY;
        const float dir = boss.facingRight ? 1.0f : -1.0f;
        const bool p2 = (boss.hp <= 8);
        const bool p3 = (boss.hp <= 5);
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const Color4 ironCol = hitFlash ? Color4{ 1.0f, 0.94f, 0.78f, 1.0f } : Color4{ 0.09f, 0.08f, 0.11f, 1.0f };
        const Color4 fireCol{ 1.0f, 0.44f, 0.12f, 0.98f };
        const Color4 goldCol{ 0.98f, 0.80f, 0.24f, 0.98f };
        const Color4 cyanTr{ 0.14f, 0.96f, 1.0f, 0.96f };

        // Floor steam pillars & mortar impact flames (pillars[])
        for (int i = 0; i < 6; ++i) {
            DrawBossPillarAnim(boss.pillars[i], camX, camY, globalTime, true);
        }
        // Arcing mortar bombs (kind=7) + kinematic floor landing ember reticle!
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active || bl.kind != 7) continue;
            const float bx = bl.x - camX, by = bl.y - camY;
            const float dyRem = std::max(0.0f, (boss.floorY - 6.0f) - bl.y);
            const float tLand = (-bl.vy + std::sqrt(std::max(0.0f, bl.vy * bl.vy + 2.0f * 420.0f * dyRem))) / 420.0f;
            const float predX = std::max(boss.arenaLeft + 20.0f, std::min(boss.arenaRight - 20.0f, bl.x + bl.vx * tLand)) - camX;
            const float pyF = boss.floorY - camY;
            const float mp = 0.55f + 0.45f * std::sin(globalTime * 28.0f);
            WinPlatform::DrawQuad(predX - 14.0f, pyF - 5.0f, 28.0f, 5.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.68f * mp });
            WinPlatform::DrawRotatedQuad(predX, pyF - 4.0f, 8.0f * mp, 8.0f * mp, 45.0f, { 1.0f, 0.88f, 0.44f, 0.85f * mp });
            DrawInkSoftHalo(bx, by, 20.0f, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.46f }, { kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.0f }, 10);
            WinPlatform::DrawRotatedQuad(bx, by, 18.0f, 18.0f, bl.angleRad * kInkRadToDeg, ironCol);
            DrawInkCircleApprox(bx, by, 13.0f, kLethalRed);
            DrawInkCircleApprox(bx, by, 6.0f, { 1.0f, 0.94f, 0.72f, 1.0f });
        }

        if (!p3) {
            // P1/P2: Grounded Horned Dragon-Locomotive (84x56)
            DrawInkSoftHalo(sx, sy - 26.0f, 54.0f, { fireCol.r, fireCol.g, fireCol.b, 0.24f }, { cyanTr.r, cyanTr.g, cyanTr.b, 0.0f }, 14);
            // Twin smokestacks puffing steam rings on charge telegraph
            for (int k = 0; k < 2; ++k) {
                const float stX = sx + dir * (k == 0 ? 18.0f : -12.0f);
                WinPlatform::DrawQuad(stX - 6.0f, sy - 64.0f, 12.0f, 20.0f, ironCol);
                WinPlatform::DrawQuad(stX - 8.5f, sy - 67.0f, 17.0f, 4.0f, goldCol);
                if (boss.state == InkBossState::SteamCharge && boss.comboStep == 0) {
                    const float pRad = 14.0f + std::fmod(globalTime * 40.0f + k * 9.0f, 18.0f);
                    DrawInkCircleApprox(stX, sy - 74.0f - pRad * 0.4f, pRad, { 0.86f, 0.96f, 1.0f, 0.46f });
                }
            }
            // Clear rail charge track + directional chevrons / furnace direction arrow / mortar aim streaks
            if (boss.state == InkBossState::SteamCharge && boss.comboStep == 0) {
                const float pulse = 0.55f + 0.45f * std::sin(globalTime * 32.0f);
                const float x0 = sx + dir * 40.0f;
                const float x1 = boss.targetX - camX;
                const float lo = std::min(x0, x1), hi = std::max(x0, x1);
                WinPlatform::DrawQuad(lo, sy - 19.5f, std::max(0.0f, hi - lo), 3.0f, { 1.0f, 0.34f, 0.16f, 0.65f * pulse });
                WinPlatform::DrawQuad(lo, sy - 11.0f, std::max(0.0f, hi - lo), 2.0f, { 0.98f, 0.82f, 0.24f, 0.78f * pulse });
                for (int ci = 0; ci < 3; ++ci) {
                    const float frac = std::fmod((float)ci * 0.33f + globalTime * 1.6f, 1.0f);
                    const float cx = x0 + (x1 - x0) * frac;
                    WinPlatform::DrawRotatedQuad(cx - dir * 5.0f, sy - 23.0f, 12.0f, 2.4f, dir > 0 ? 35.0f : -35.0f, { 1.0f, 0.92f, 0.42f, 0.92f });
                    WinPlatform::DrawRotatedQuad(cx - dir * 5.0f, sy - 15.0f, 12.0f, 2.4f, dir > 0 ? -35.0f : 35.0f, { 1.0f, 0.92f, 0.42f, 0.92f });
                }
            } else if (boss.state == InkBossState::FurnaceVent && boss.comboStep == 0) {
                const float pulse = 0.55f + 0.45f * std::sin(globalTime * 28.0f);
                const float fDir = (boss.targetX >= boss.x) ? 1.0f : -1.0f;
                const float ax = sx + fDir * 64.0f;
                WinPlatform::DrawQuad(std::min(sx, ax), sy - 26.0f, std::fabs(ax - sx), 2.8f, { 1.0f, 0.52f, 0.16f, 0.80f * pulse });
                WinPlatform::DrawRotatedQuad(ax - fDir * 4.0f, sy - 30.0f, 11.0f, 2.2f, fDir > 0 ? 35.0f : -35.0f, { 1.0f, 0.88f, 0.34f, 0.95f * pulse });
                WinPlatform::DrawRotatedQuad(ax - fDir * 4.0f, sy - 22.0f, 11.0f, 2.2f, fDir > 0 ? -35.0f : 35.0f, { 1.0f, 0.88f, 0.34f, 0.95f * pulse });
            } else if (boss.state == InkBossState::BoilerMortar) {
                const float pulse = 0.50f + 0.50f * std::sin(globalTime * 34.0f);
                WinPlatform::DrawRotatedQuad(sx - 18.0f, sy - 78.0f, 26.0f, 2.0f, -68.0f, { 1.0f, 0.82f, 0.28f, 0.82f * pulse });
                WinPlatform::DrawRotatedQuad(sx + 18.0f, sy - 78.0f, 26.0f, 2.0f, -112.0f, { 1.0f, 0.82f, 0.28f, 0.82f * pulse });
            }
            // P2 raised armor plates revealing molten-gold boiler core + dorsal mortar barrel
            if (p2) {
                const float coreP = 0.75f + 0.25f * std::sin(globalTime * 28.0f);
                WinPlatform::DrawQuad(sx - 28.0f, sy - 50.0f, 56.0f, 26.0f, { 1.0f, 0.48f, 0.12f, 0.95f * coreP });
                WinPlatform::DrawQuad(sx - 18.0f, sy - 46.0f, 36.0f, 16.0f, { 1.0f, 0.94f, 0.62f, 0.98f * coreP });
                WinPlatform::DrawRotatedQuad(sx, sy - 58.0f, 12.0f, 20.0f, 0.0f, goldCol);
            }
            // Main armored chassis (with crisp dark-ink outline for silhouette readability)
            WinPlatform::DrawQuad(sx - 42.0f, sy - 46.0f, 84.0f, 36.0f, kProjInkRim);
            WinPlatform::DrawQuad(sx - 40.0f, sy - 44.0f, 80.0f, 32.0f, ironCol);
            WinPlatform::DrawQuad(sx - 38.0f, sy - 42.0f, 76.0f, 3.0f, p2 ? fireCol : cyanTr);
            WinPlatform::DrawQuad(sx - 38.0f, sy - 24.0f, 76.0f, 2.6f, goldCol);
            // Dragon horn crest + furnace grille jaws + gold cowcatcher plow
            const float frontX = sx + dir * 40.0f;
            WinPlatform::DrawTriangle(frontX - dir * 1.5f, sy - 8.5f, frontX - dir * 1.5f, sy - 36.0f, frontX + dir * 20.5f, sy - 7.0f, kProjInkRim);
            WinPlatform::DrawTriangle(frontX, sy - 10.0f, frontX, sy - 34.0f, frontX + dir * 18.0f, sy - 8.0f, goldCol);
            WinPlatform::DrawTriangle(frontX - dir * 15.5f, sy - 43.0f, frontX - dir * 2.5f, sy - 43.0f, frontX - dir * 10.0f, sy - 66.5f, kProjInkRim);
            WinPlatform::DrawTriangle(frontX - dir * 14.0f, sy - 44.0f, frontX - dir * 4.0f, sy - 44.0f, frontX - dir * 10.0f, sy - 64.0f, fireCol);
            WinPlatform::DrawQuad(frontX - dir * 12.0f - (dir > 0 ? 0.0f : 12.0f), sy - 36.0f, 12.0f, 10.0f, fireCol);
            WinPlatform::DrawQuad(frontX - dir * 9.0f - (dir > 0 ? 0.0f : 6.0f), sy - 34.0f, 6.0f, 4.0f, { 1.0f, 0.96f, 0.72f, 1.0f });
            // 3 rotating cyan-rimmed spiked iron wheels
            const float wSpin = globalTime * (std::fabs(boss.vx) > 10.0f ? 620.0f : 120.0f) * dir;
            for (int w = -1; w <= 1; ++w) {
                const float wx = sx + (float)w * 26.0f;
                const float wy = sy - 11.0f;
                DrawInkCircleApprox(wx, wy, 21.0f, ironCol);
                DrawInkCircleApprox(wx, wy, 14.0f, cyanTr);
                WinPlatform::DrawRotatedQuad(wx, wy, 18.0f, 3.0f, wSpin, goldCol);
                WinPlatform::DrawRotatedQuad(wx, wy, 3.0f, 18.0f, wSpin, goldCol);
            }
        } else {
            // P3: Unchained Floating Mechanical Cyber-Drake Skull + 5-segment flaming spine tail!
            for (int s = 5; s >= 1; --s) {
                const float tx = sx - dir * ((float)s * 18.0f);
                const float ty = sy + std::sin(globalTime * 7.0f - (float)s * 0.7f) * 14.0f;
                const float sc = 22.0f - (float)s * 2.4f;
                DrawInkSoftHalo(tx, ty, sc * 1.1f, { fireCol.r, fireCol.g, fireCol.b, 0.34f }, { 1.0f, 0.16f, 0.08f, 0.0f }, 8);
                WinPlatform::DrawRotatedQuad(tx, ty, sc, sc, 45.0f, (s & 1) ? ironCol : fireCol);
                WinPlatform::DrawRotatedQuad(tx, ty, sc * 0.48f, sc * 0.48f, 45.0f, goldCol);
            }
            DrawInkSoftHalo(sx, sy, 48.0f, { fireCol.r, fireCol.g, fireCol.b, 0.36f }, { cyanTr.r, cyanTr.g, cyanTr.b, 0.0f }, 16);
            WinPlatform::DrawPolyQuad(sx - 24.0f, sy - 20.0f, ironCol, sx + 24.0f, sy - 20.0f, ironCol,
                                      sx + 28.0f, sy + 6.0f, ironCol, sx - 28.0f, sy + 6.0f, ironCol);
            WinPlatform::DrawTriangle(sx - 18.0f, sy - 20.0f, sx - 6.0f, sy - 20.0f, sx - 26.0f, sy - 42.0f, goldCol);
            WinPlatform::DrawTriangle(sx + 6.0f, sy - 20.0f, sx + 18.0f, sy - 20.0f, sx + 26.0f, sy - 42.0f, goldCol);
            WinPlatform::DrawQuad(sx + dir * 2.0f - 10.0f, sy - 11.0f, 8.0f, 5.0f, cyanTr);
            WinPlatform::DrawQuad(sx + dir * 2.0f + 4.0f, sy - 11.0f, 8.0f, 5.0f, cyanTr);
            // Articulated flaming jaw
            const float jawOff = 6.0f + std::sin(globalTime * 12.0f) * 3.5f;
            WinPlatform::DrawPolyQuad(sx - 22.0f, sy + 6.0f, fireCol, sx + 22.0f, sy + 6.0f, fireCol,
                                      sx + 18.0f, sy + 16.0f + jawOff, ironCol, sx - 18.0f, sy + 16.0f + jawOff, ironCol);
            // P3 DrakeInferno parabolic dive telegraph arc & floor target reticle
            if (boss.state == InkBossState::DrakeInferno && boss.comboStep == 2) {
                const float pulse = 0.55f + 0.45f * std::sin(globalTime * 36.0f);
                for (int si = 0; si <= 12; ++si) {
                    const float u = (float)si / 12.0f;
                    const float ax = (boss.iaiStartX + (boss.targetX - boss.iaiStartX) * u) - camX;
                    const float baseY = boss.targetY + (boss.hoverBaseY - boss.targetY) * u;
                    const float ay = (baseY + (boss.floorY - 38.0f - baseY) * 4.0f * u * (1.0f - u)) - camY;
                    WinPlatform::DrawRotatedQuad(ax, ay, 5.5f, 5.5f, 45.0f, { 1.0f, 0.68f, 0.18f, 0.86f * pulse });
                }
                const float rx = boss.targetX - camX;
                const float ry = (boss.floorY - 38.0f) - camY;
                WinPlatform::DrawRotatedQuad(rx, ry, 20.0f * pulse, 20.0f * pulse, 45.0f, { 1.0f, 0.34f, 0.12f, 0.55f * pulse });
                WinPlatform::DrawRotatedQuad(rx, ry, 10.0f, 10.0f, 45.0f, { 1.0f, 0.94f, 0.54f, 0.95f });
            }
        }
        return;
    }

    if (boss.bossType == 7) {
        // Boss #8: Puppetmaster Opera / 梨园傀师 (Cuphead Sally Stageplay / Djimmi 3-Act theatre!)
        const float sx = boss.x - camX, sy = boss.y - camY;
        const bool act2 = (boss.hp <= 8 && boss.hp > 4);
        const bool act3 = (boss.hp <= 4);
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const float bob = std::sin(globalTime * 3.8f) * 3.0f;
        const float by = sy + bob;
        const Color4 robeInk = hitFlash ? Color4{ 1.0f, 0.96f, 0.84f, 1.0f } : Color4{ 0.07f, 0.05f, 0.08f, 1.0f };
        const Color4 goldCol{ 0.98f, 0.80f, 0.24f, 0.98f };
        const Color4 emCol{ 0.20f, 0.94f, 0.66f, 0.98f };
        const Color4 crimCol{ 0.94f, 0.18f, 0.24f, 0.98f };
        const Color4 cyanTr{ 0.14f, 0.96f, 1.0f, 0.96f };
        const Color4 maskCol = act3 ? goldCol : (act2 ? emCol : crimCol);

        // Crisscrossing silk-plume laser ribbons (lines[])
        for (int i = 0; i < 6; ++i) {
            DrawBossHazardLineAnim(boss.lines[i], camX, camY, globalTime,
                                   { 0.98f, 0.80f, 0.24f, 1.0f },
                                   { 0.94f, 0.18f, 0.24f, 1.0f },
                                   { 1.0f, 0.96f, 0.82f, 1.0f });
        }
        // Gilded Bronze Opera Bells (kind=0) & Orbiting Opera Masks (kind=8)
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active) continue;
            const float bx = bl.x - camX, bxY = bl.y - camY;
            if (bl.kind == 0) {
                const bool isJade = (bl.radius > 10.0f || bl.parryable);
                const bool isLanded = (bl.rallyCount == 1);
                float alpha = 1.0f;
                if (isLanded && bl.timer < 0.55f) {
                    alpha = std::max(0.25f, bl.timer / 0.55f) * (0.65f + 0.35f * std::sin(globalTime * 34.0f));
                }
                const Color4 bellCol = SemProjCol(isJade, bl.reflected, alpha);
                const Color4 bodyRim{ robeInk.r, robeInk.g, robeInk.b, alpha };
                if (!bl.falling && !isLanded) {
                    const float fy = boss.floorY - camY;
                    WinPlatform::DrawQuad(bx - 1.0f, bxY + 12.0f, 2.0f, std::max(0.0f, fy - (bxY + 12.0f)),
                                          { bellCol.r, bellCol.g, bellCol.b, 0.58f });
                }
                if (!isLanded) {
                    WinPlatform::DrawQuad(bx - 1.0f, bxY - 120.0f, 2.0f, 106.0f,
                                          { bellCol.r, bellCol.g, bellCol.b, 0.45f });
                } else {
                    const float pulse = 0.26f + 0.14f * std::sin(globalTime * 12.0f + bx);
                    DrawInkSoftHalo(bx, bxY, isJade ? 30.0f : 26.0f,
                                    { bellCol.r, bellCol.g, bellCol.b, pulse * alpha },
                                    { bellCol.r, bellCol.g, bellCol.b, 0.0f }, 12);
                }
                if (isJade && !isLanded) {
                    DrawInkSoftHalo(bx, bxY, 24.0f, { kParryBlue.r, kParryBlue.g, kParryBlue.b, 0.34f }, { kParryBlue.r, kParryBlue.g, kParryBlue.b, 0.0f }, 12);
                }
                WinPlatform::DrawTriangle(bx - 14.0f, bxY + 14.0f, bx + 14.0f, bxY + 14.0f, bx, bxY - 17.0f, bodyRim);
                WinPlatform::DrawTriangle(bx - 12.0f, bxY + 13.0f, bx + 12.0f, bxY + 13.0f, bx, bxY - 14.0f, bellCol);
                WinPlatform::DrawQuad(bx - 15.0f, bxY + 11.0f, 30.0f, 4.5f, bodyRim);
                if (isLanded) {
                    WinPlatform::DrawQuad(bx - 7.0f, bxY - 17.0f, 14.0f, 2.4f,
                                          isJade ? Color4{ kParryBlueHi.r, kParryBlueHi.g, kParryBlueHi.b, alpha }
                                                 : Color4{ kLethalRedHi.r, kLethalRedHi.g, kLethalRedHi.b, alpha });
                }
                DrawInkCircleApprox(bx, bxY + 15.0f, 5.5f,
                                    isJade ? Color4{ kParryBlueHi.r, kParryBlueHi.g, kParryBlueHi.b, alpha }
                                           : Color4{ kLethalRedHi.r, kLethalRedHi.g, kLethalRedHi.b, alpha });
            } else if (bl.kind == 8) {
                float alpha = 1.0f;
                if (bl.timer < 0.65f) {
                    alpha = std::max(0.25f, bl.timer / 0.65f) * (0.65f + 0.35f * std::sin(globalTime * 34.0f));
                }
                const float dx = bx - sx, dy = bxY - by;
                const float len = std::hypot(dx, dy);
                const Color4 mc = SemProjCol(bl.parryable, bl.reflected, alpha);
                WinPlatform::DrawRotatedQuad((sx + bx) * 0.5f, (by + bxY) * 0.5f, len, 1.2f,
                                             std::atan2(dy, dx) * kInkRadToDeg,
                                             { mc.r, mc.g, mc.b, 0.38f * alpha });
                DrawInkSoftHalo(bx, bxY, 22.0f, { mc.r, mc.g, mc.b, 0.38f * alpha }, { mc.r, mc.g, mc.b, 0.0f }, 12);
                DrawInkCircleApprox(bx, bxY, 22.0f, { robeInk.r, robeInk.g, robeInk.b, alpha });
                DrawInkCircleApprox(bx, bxY, 17.0f, bl.parryable ? Color4{ kParryBlue.r, kParryBlue.g, kParryBlue.b, 0.98f * alpha }
                                                                 : Color4{ 0.96f, 0.88f, 0.86f, 0.98f * alpha });
                WinPlatform::DrawQuad(bx - 6.0f, bxY - 3.0f, 4.0f, 2.5f, bl.parryable ? Color4{ 0.06f, 0.14f, 0.22f, alpha } : mc);
                WinPlatform::DrawQuad(bx + 2.0f, bxY - 3.0f, 4.0f, 2.5f, bl.parryable ? Color4{ 0.06f, 0.14f, 0.22f, alpha } : mc);
                WinPlatform::DrawQuad(bx - 4.0f, bxY + 3.0f, 8.0f, 2.0f, { robeInk.r, robeInk.g, robeInk.b, alpha });
            }
        }
        // Act III giant golden marionette control cross + taut strings up to theater rafters!
        if (act3) {
            WinPlatform::DrawQuad(sx - 56.0f, by - 64.0f, 112.0f, 5.0f, goldCol);
            WinPlatform::DrawQuad(sx - 2.5f, by - 88.0f, 5.0f, 44.0f, goldCol);
            for (int st = -2; st <= 2; ++st) {
                const float ax = sx + (float)st * 24.0f;
                WinPlatform::DrawQuad(ax - 0.7f, by - 160.0f, 1.4f, 98.0f, { 0.98f, 0.86f, 0.36f, 0.52f });
                WinPlatform::DrawQuad(ax - 0.7f, by - 60.0f, 1.4f, 66.0f, { 0.98f, 0.86f, 0.36f, 0.45f });
            }
        }
        DrawInkSoftHalo(sx, by, 42.0f, { maskCol.r, maskCol.g, maskCol.b, 0.24f }, { goldCol.r, goldCol.g, goldCol.b, 0.0f }, 14);
        if (act2) {
            WinPlatform::DrawRotatedQuad(sx, by, 54.0f, 54.0f, globalTime * 68.0f, { emCol.r, emCol.g, emCol.b, 0.26f });
        }
        // Flowing crimson-gold opera sleeves & layered robe (dark-ink rimmed)
        const float sway = std::sin(globalTime * 5.0f) * 5.0f;
        WinPlatform::DrawTriangle(sx - 12.0f, by - 8.0f, sx - 39.0f, by + 10.0f + sway, sx - 20.0f, by + 24.5f, kProjInkRim);
        WinPlatform::DrawTriangle(sx + 12.0f, by - 8.0f, sx + 39.0f, by + 10.0f - sway, sx + 20.0f, by + 24.5f, kProjInkRim);
        WinPlatform::DrawPolyQuad(sx - 14.0f, by - 11.5f, kProjInkRim, sx + 14.0f, by - 11.5f, kProjInkRim,
                                  sx + 22.0f + sway, by + 28.0f, kProjInkRim, sx - 22.0f + sway, by + 28.0f, kProjInkRim);
        WinPlatform::DrawPolyQuad(sx - 12.0f, by - 10.0f, robeInk, sx + 12.0f, by - 10.0f, robeInk,
                                  sx + 20.0f + sway, by + 26.0f, crimCol, sx - 20.0f + sway, by + 26.0f, crimCol);
        WinPlatform::DrawTriangle(sx - 12.0f, by - 6.0f, sx - 36.0f, by + 10.0f + sway, sx - 20.0f, by + 22.0f, goldCol);
        WinPlatform::DrawTriangle(sx + 12.0f, by - 6.0f, sx + 36.0f, by + 10.0f - sway, sx + 20.0f, by + 22.0f, goldCol);
        WinPlatform::DrawQuad(sx - 13.0f, by - 6.0f, 26.0f, 3.0f, goldCol);
        // Opera mask head + ornate gold crown + sweeping twin pheasant-tail cyber plumes (雉鸡翎)
        DrawInkCircleApprox(sx, by - 18.0f, 22.5f, kProjInkRim);
        DrawInkCircleApprox(sx, by - 18.0f, 16.5f, maskCol);
        WinPlatform::DrawQuad(sx - 6.0f, by - 20.0f, 4.5f, 2.2f, { 1.0f, 0.98f, 0.88f, 1.0f });
        WinPlatform::DrawQuad(sx + 1.5f, by - 20.0f, 4.5f, 2.2f, { 1.0f, 0.98f, 0.88f, 1.0f });
        WinPlatform::DrawQuad(sx - 9.0f, by - 29.0f, 18.0f, 5.0f, goldCol);
        WinPlatform::DrawRotatedQuad(sx, by - 31.0f, 7.0f, 7.0f, 45.0f, cyanTr);
        const float pWave = std::sin(globalTime * 6.5f) * 8.0f;
        WinPlatform::DrawTriangle(sx - 6.0f, by - 28.0f, sx - 2.0f, by - 28.0f, sx - 38.0f, by - 58.0f + pWave, maskCol);
        WinPlatform::DrawTriangle(sx + 2.0f, by - 28.0f, sx + 6.0f, by - 28.0f, sx + 38.0f, by - 58.0f - pWave, maskCol);
        WinPlatform::DrawTriangle(sx - 6.0f, by - 28.0f, sx - 4.0f, by - 28.0f, sx - 34.0f, by - 55.0f + pWave, goldCol);
        WinPlatform::DrawTriangle(sx + 4.0f, by - 28.0f, sx + 6.0f, by - 28.0f, sx + 34.0f, by - 55.0f - pWave, goldCol);
        // Pendulum swoop telegraph arc & target reticle (MarionetteFinale comboStep == 2)
        if (boss.state == InkBossState::MarionetteFinale && boss.comboStep == 2) {
            const float pulse = 0.55f + 0.45f * std::sin(globalTime * 36.0f);
            for (int si = 0; si <= 12; ++si) {
                const float u = (float)si / 12.0f;
                const float ax = (boss.iaiStartX + (boss.targetX - boss.iaiStartX) * u) - camX;
                const float baseY = boss.targetY + (boss.hoverBaseY - boss.targetY) * u;
                const float ay = (baseY + (boss.floorY - 40.0f - baseY) * 4.0f * u * (1.0f - u)) - camY;
                WinPlatform::DrawRotatedQuad(ax, ay, 5.5f, 5.5f, 45.0f, { 0.98f, 0.78f, 0.22f, 0.88f * pulse });
            }
            const float rx = boss.targetX - camX;
            const float ry = (boss.floorY - 40.0f) - camY;
            WinPlatform::DrawRotatedQuad(rx, ry, 20.0f * pulse, 20.0f * pulse, 45.0f, { 0.94f, 0.18f, 0.24f, 0.56f * pulse });
            WinPlatform::DrawRotatedQuad(rx, ry, 10.0f, 10.0f, 45.0f, { 1.0f, 0.96f, 0.72f, 0.96f });
        }
        return;
    }

    if (boss.bossType == 8) {
        // Boss #9: Bloom Lotus / 狂绽毒莲 (Cagney Carnation cyber-ink lotus!)
        const float sx = boss.x - camX, sy = boss.y - camY;
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const float bob = std::sin(globalTime * 3.0f) * 3.0f;
        const Color4 inkCol = hitFlash ? Color4{ 1.0f, 0.96f, 0.84f, 1.0f } : Color4{ 0.06f, 0.08f, 0.07f, 1.0f };
        const Color4 emCol{ 0.13f, 0.94f, 0.53f, 0.98f };
        const Color4 magCol{ 1.0f, 0.16f, 0.41f, 0.98f };
        const Color4 goldCol{ 1.0f, 0.86f, 0.24f, 0.98f };
        const Color4 cyanTr{ 0.14f, 0.96f, 1.0f, 0.98f };
        const float aL = boss.arenaLeft - camX, aR = boss.arenaRight - camX, fy = boss.floorY - camY;

        // P2 ThornAwaken warning bar OR permanent lethal thorn carpet across floor
        if (boss.state == InkBossState::ThornAwaken) {
            const float pulse = 0.55f + 0.45f * std::sin(globalTime * 32.0f);
            WinPlatform::DrawQuad(aL, fy - 18.0f, std::max(0.0f, aR - aL), 18.0f, { magCol.r, magCol.g, magCol.b, 0.28f * pulse });
            WinPlatform::DrawQuad(aL, fy - 4.0f, std::max(0.0f, aR - aL), 4.0f, { 1.0f, 0.86f, 0.24f, 0.82f * pulse });
            for (float tx = aL + 10.0f; tx < aR - 8.0f; tx += 22.0f) {
                WinPlatform::DrawTriangle(tx - 6.0f, fy, tx + 6.0f, fy, tx, fy - (12.0f + 10.0f * pulse), { emCol.r, emCol.g, emCol.b, 0.72f * pulse });
            }
        } else if (boss.bossPhase >= 1) {
            WinPlatform::DrawQuad(aL, fy - 10.0f, std::max(0.0f, aR - aL), 10.0f, { 0.16f, 0.04f, 0.08f, 0.92f });
            WinPlatform::DrawQuad(aL, fy - 3.0f, std::max(0.0f, aR - aL), 3.0f, { magCol.r, magCol.g, magCol.b, 0.78f });
            for (float tx = aL + 8.0f; tx < aR - 6.0f; tx += 18.0f) {
                const float th = 16.0f + std::sin(globalTime * 5.0f + tx * 0.11f) * 3.0f;
                WinPlatform::DrawTriangle(tx - 7.0f, fy, tx + 7.0f, fy, tx, fy - th, inkCol);
                WinPlatform::DrawTriangle(tx - 3.5f, fy, tx + 3.5f, fy, tx, fy - th + 3.0f, ((int)tx & 1) ? magCol : emCol);
            }
        }

        // Rising emerald-crimson vine pillars (b.pillars[])
        for (int i = 0; i < 6; ++i) {
            const InkBossPillar& pl = boss.pillars[i];
            if (!pl.active) continue;
            const float px = pl.x - camX, py = pl.floorY - camY;
            if (!pl.lethal) {
                const float u = std::max(0.0f, std::min(1.0f, 1.0f - pl.timer / std::max(0.01f, pl.maxTimer)));
                const float pulse = 0.65f + 0.35f * std::sin(globalTime * 34.0f);
                DrawInkSoftHalo(px, py - 4.0f, pl.halfW * (1.1f + 0.6f * u), { emCol.r, emCol.g, emCol.b, (0.28f + 0.25f * u) * pulse }, { emCol.r, emCol.g, emCol.b, 0.0f }, 10);
                WinPlatform::DrawQuad(px - pl.halfW * 0.5f, py - pl.height * (0.2f + 0.3f * u), pl.halfW, pl.height * (0.2f + 0.3f * u),
                                      { magCol.r, magCol.g, magCol.b, (0.20f + 0.16f * u) * pulse });
                WinPlatform::DrawQuad(px - pl.halfW, py - 7.0f, pl.halfW * 2.0f, 7.0f, { emCol.r, emCol.g, emCol.b, (0.60f + 0.35f * u) * pulse });
            } else {
                const float el = std::max(0.0f, pl.maxTimer - pl.timer);
                const float rLin = std::min(1.0f, el / 0.11f);
                const float curH = pl.height * (1.0f - (1.0f - rLin) * (1.0f - rLin));
                const float fade = std::min(1.0f, pl.timer / 0.16f);
                const float hw = pl.halfW * (0.28f + 0.72f * fade);
                WinPlatform::DrawQuad(px - hw, py - curH, hw * 2.0f, curH, { inkCol.r, inkCol.g, inkCol.b, 0.90f * fade });
                WinPlatform::DrawQuad(px - hw * 0.68f, py - curH, hw * 1.36f, curH, { emCol.r, emCol.g, emCol.b, 0.86f * fade });
                WinPlatform::DrawTriangle(px - hw * 1.15f, py - curH + 8.0f, px + hw * 1.15f, py - curH + 8.0f, px, py - curH - 12.0f, { magCol.r, magCol.g, magCol.b, 0.96f * fade });
            }
        }

        // Giant mechanical lotus base stem & calyx leaves anchored on right
        WinPlatform::DrawPolyQuad(sx - 12.0f, sy - 68.0f + bob, inkCol, sx + 12.0f, sy - 68.0f + bob, inkCol,
                                  sx + 18.0f, sy, inkCol, sx - 18.0f, sy, inkCol);
        WinPlatform::DrawQuad(sx - 4.0f, sy - 68.0f + bob, 8.0f, 68.0f - bob, emCol);
        WinPlatform::DrawTriangle(sx - 48.0f, sy - 4.0f, sx, sy - 22.0f, sx - 6.0f, sy, inkCol);
        WinPlatform::DrawTriangle(sx - 42.0f, sy - 6.0f, sx, sy - 18.0f, sx - 8.0f, sy - 2.0f, emCol);
        WinPlatform::DrawTriangle(sx + 48.0f, sy - 4.0f, sx, sy - 22.0f, sx + 6.0f, sy, inkCol);
        WinPlatform::DrawTriangle(sx + 42.0f, sy - 6.0f, sx, sy - 18.0f, sx + 8.0f, sy - 2.0f, emCol);

        // LotusLunge lane telegraph OR stretched thorny vine neck & snarling head
        if (boss.state == InkBossState::LotusLunge) {
            const float ly = boss.targetY - camY;
            const float xStart = boss.arenaLeft + 46.0f - camX;
            const float xEnd = sx - 16.0f;
            if (boss.comboStep == 0) {
                const float pulse = 0.55f + 0.45f * std::sin(globalTime * 34.0f);
                WinPlatform::DrawQuad(xStart, ly - 16.0f, std::max(0.0f, xEnd - xStart), 32.0f, { magCol.r, magCol.g, magCol.b, 0.24f * pulse });
                WinPlatform::DrawQuad(xStart, ly - 2.0f, std::max(0.0f, xEnd - xStart), 4.0f, { goldCol.r, goldCol.g, goldCol.b, 0.85f * pulse });
            } else {
                const float headX = boss.iaiTargetX - camX;
                const float span = std::max(0.0f, (sx - 16.0f) - headX);
                const float hOriginY = sy - 70.0f + bob;
                WinPlatform::DrawQuad(headX, ly - 10.0f, span, 20.0f, inkCol);
                WinPlatform::DrawQuad(headX, ly - 6.0f, span, 12.0f, emCol);
                for (float vx = headX + 18.0f; vx < sx - 18.0f; vx += 28.0f) {
                    WinPlatform::DrawTriangle(vx - 6.0f, ly - 10.0f, vx + 6.0f, ly - 10.0f, vx, ly - 20.0f, magCol);
                    WinPlatform::DrawTriangle(vx - 6.0f, ly + 10.0f, vx + 6.0f, ly + 10.0f, vx, ly + 20.0f, magCol);
                }
                // Connect base neck to main stalk visually
                WinPlatform::DrawRotatedQuad((sx - 16.0f + headX + span) * 0.5f, (ly + hOriginY) * 0.5f, 18.0f, std::fabs(ly - hOriginY) + 18.0f, 0.0f, inkCol);
                // Snarling lunge head petals
                DrawInkSoftHalo(headX, ly, 32.0f, { magCol.r, magCol.g, magCol.b, 0.36f }, { magCol.r, magCol.g, magCol.b, 0.0f }, 12);
                DrawInkCircleApprox(headX, ly, 24.0f, inkCol);
                WinPlatform::DrawTriangle(headX - 28.0f, ly - 20.0f, headX + 8.0f, ly - 12.0f, headX - 6.0f, ly - 2.0f, magCol);
                WinPlatform::DrawTriangle(headX - 28.0f, ly + 20.0f, headX + 8.0f, ly + 12.0f, headX - 6.0f, ly + 2.0f, magCol);
                DrawInkCircleApprox(headX + 2.0f, ly, 9.0f, goldCol);
            }
        }

        // Layered blooming cyber-lotus crown (with crisp dark ink outlines & grounded saturation on bright Jade Gorge sky)
        const float hx = sx - 4.0f, hy = sy - 74.0f + bob;
        const Color4 petalEm{ 0.10f, 0.72f, 0.50f, 0.98f };
        const Color4 petalCr{ 0.86f, 0.16f, 0.32f, 0.98f };
        const Color4 petalGd{ 0.92f, 0.74f, 0.22f, 0.98f };
        DrawInkSoftHalo(hx, hy, 48.0f, { petalEm.r, petalEm.g, petalEm.b, 0.16f }, { petalCr.r, petalCr.g, petalCr.b, 0.0f }, 14);
        for (int p = 0; p < 8; ++p) {
            const float ang = globalTime * 16.0f + (float)p * 45.0f;
            const float radA = ang * kInkDegToRad;
            const float px = hx + std::cos(radA) * 31.0f;
            const float py = hy + std::sin(radA) * 31.0f;
            WinPlatform::DrawRotatedQuad(px, py, 27.5f, 16.5f, ang, inkCol);
            WinPlatform::DrawRotatedQuad(px, py, 23.0f, 12.2f, ang, (p & 1) ? petalEm : petalCr);
        }
        DrawInkCircleApprox(hx, hy, 36.0f, inkCol);
        for (int p = 0; p < 6; ++p) {
            const float ang = -globalTime * 24.0f + (float)p * 60.0f;
            const float radA = ang * kInkDegToRad;
            const float px = hx + std::cos(radA) * 20.0f;
            const float py = hy + std::sin(radA) * 20.0f;
            WinPlatform::DrawRotatedQuad(px, py, 21.0f, 12.0f, ang, inkCol);
            WinPlatform::DrawRotatedQuad(px, py, 17.0f, 8.2f, ang, (p & 1) ? petalGd : petalCr);
        }
        DrawInkCircleApprox(hx, hy, 22.0f, inkCol);
        DrawInkCircleApprox(hx, hy, 17.5f, petalGd);
        WinPlatform::DrawQuad(hx - 10.0f, hy - 4.0f, 7.0f, 4.0f, inkCol);
        WinPlatform::DrawQuad(hx + 3.0f, hy - 4.0f, 7.0f, 4.0f, inkCol);
        WinPlatform::DrawQuad(hx - 8.0f, hy + 5.0f, 16.0f, 3.0f, inkCol);

        // Boss #9 projectiles (kind 10=Seed, 11=PetalBoomerang, 12=PollenOrb — all with crisp dark ink outlines!)
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active) continue;
            const float bx = bl.x - camX, bxY = bl.y - camY;
            const float age = std::max(0.0f, bl.maxTimer - bl.timer);
            if (bl.kind == 10) {
                const bool isBlue = (bl.rallyCount == 1);
                const Color4 sc = SemProjCol(isBlue, bl.reflected, 1.0f);
                if (bl.reflected) {
                    drawParryTrail(bx, bxY, bl.vx, bl.vy, 60.0f, kReflectedGold);
                    DrawInkSoftHalo(bx, bxY, 24.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, 0.36f }, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, 0.0f }, 12);
                    DrawInkCircleApprox(bx, bxY, 19.0f, kProjInkRim);
                    DrawInkCircleApprox(bx, bxY, 13.5f, kReflectedGold);
                    DrawInkCircleApprox(bx, bxY, 6.5f, { 1.0f, 0.99f, 0.94f, 1.0f });
                } else if (!bl.falling) {
                    const float pSc = bladeScaleIn(age, 0.14f);
                    DrawInkSoftHalo(bx, bxY, 20.0f * pSc, { sc.r, sc.g, sc.b, 0.26f }, { sc.r, sc.g, sc.b, 0.0f }, 10);
                    WinPlatform::DrawRotatedQuad(bx, bxY, 18.5f * pSc, 18.5f * pSc, age * 480.0f, kProjInkRim);
                    WinPlatform::DrawRotatedQuad(bx, bxY, 14.5f * pSc, 14.5f * pSc, age * 480.0f, sc);
                    DrawInkCircleApprox(bx, bxY, 9.0f * pSc, isBlue ? kParryBlueHi : kLethalRedHi);
                } else {
                    const float open = bladeScaleIn(age, 0.18f);
                    const float fade = bladeFadeOut(bl.timer, 0.30f);
                    const float flap = std::sin(globalTime * 11.0f + bx) * 4.0f;
                    const Color4 rimO{ kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, fade };
                    DrawInkSoftHalo(bx, bxY, 22.0f * open, { sc.r, sc.g, sc.b, 0.24f * fade }, { sc.r, sc.g, sc.b, 0.0f }, 12);
                    // Crisp dark ink outline behind parachute wings so blue seeds pop cleanly against bright skies!
                    WinPlatform::DrawTriangle(bx - 22.0f * open, bxY - 12.0f * open + flap, bx, bxY - 2.0f * open, bx - 5.5f * open, bxY - 21.5f * open, rimO);
                    WinPlatform::DrawTriangle(bx + 22.0f * open, bxY - 12.0f * open - flap, bx, bxY - 2.0f * open, bx + 5.5f * open, bxY - 21.5f * open, rimO);
                    WinPlatform::DrawTriangle(bx - 19.5f * open, bxY - 12.0f * open + flap, bx, bxY - 4.2f * open, bx - 6.2f * open, bxY - 18.8f * open, { sc.r, sc.g, sc.b, fade });
                    WinPlatform::DrawTriangle(bx + 19.5f * open, bxY - 12.0f * open - flap, bx, bxY - 4.2f * open, bx + 6.2f * open, bxY - 18.8f * open, { sc.r, sc.g, sc.b, fade });
                    DrawInkCircleApprox(bx, bxY, 19.5f * open, rimO);
                    DrawInkCircleApprox(bx, bxY, 13.8f * open, { sc.r, sc.g, sc.b, fade });
                    if (isBlue) WinPlatform::DrawQuad(bx - 4.0f, bxY - 4.0f, 8.0f, 8.0f, { 0.94f, 0.99f, 1.0f, fade });
                }
            } else if (bl.kind == 11) {
                const float sc = bladeScaleIn(age, 0.18f);
                const float fade = bladeFadeOut(bl.timer, 0.22f);
                const float deg = bl.angleRad * kInkRadToDeg;
                const Color4 bc = SemProjCol(bl.parryable, bl.reflected, fade);
                const Color4 rimO{ kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, fade };
                if (bl.reflected) drawParryTrail(bx, bxY, bl.vx, bl.vy, 56.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                DrawInkSoftHalo(bx, bxY, 24.0f * sc, { bc.r, bc.g, bc.b, 0.26f * fade }, { bc.r, bc.g, bc.b, 0.0f }, 12);
                for (int kp = 0; kp < 4; ++kp) {
                    const float pa = deg + (float)kp * 90.0f;
                    const float pr = pa * kInkDegToRad;
                    WinPlatform::DrawRotatedQuad(bx + std::cos(pr) * 12.0f * sc, bxY + std::sin(pr) * 12.0f * sc, 21.5f * sc, 11.2f * sc, pa, rimO);
                    WinPlatform::DrawRotatedQuad(bx + std::cos(pr) * 12.0f * sc, bxY + std::sin(pr) * 12.0f * sc, 17.5f * sc, 7.6f * sc, pa, bc);
                }
                DrawInkCircleApprox(bx, bxY, 10.5f * sc, rimO);
                DrawInkCircleApprox(bx, bxY, 7.5f * sc, { 0.94f, 0.99f, 1.0f, fade });
            } else if (bl.kind == 12) {
                const float sc = bladeScaleIn(age, 0.20f);
                const float fade = bladeFadeOut(bl.timer, 0.28f);
                const bool isBlue = (bl.rallyCount == 1 || bl.parryable);
                const Color4 pc = SemProjCol(isBlue, bl.reflected, fade);
                if (bl.reflected) drawParryTrail(bx, bxY, bl.vx, bl.vy, 54.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                DrawInkSoftHalo(bx, bxY, 22.0f * sc, { pc.r, pc.g, pc.b, 0.26f * fade }, { pc.r, pc.g, pc.b, 0.0f }, 10);
                DrawInkCircleApprox(bx, bxY, 21.0f * sc, { kProjInkRim.r, kProjInkRim.g, kProjInkRim.b, fade });
                DrawInkCircleApprox(bx, bxY, 14.5f * sc, pc);
                WinPlatform::DrawQuad(bx - 3.0f * sc, bxY - 3.0f * sc, 6.0f * sc, 6.0f * sc, { 0.96f, 0.99f, 1.0f, fade });
            }
        }
        return;
    }

    if (boss.bossType == 9) {
        // Boss #10: Abyssal Galleon / 沧溟妖舰 (Captain Brineybeard ship + P3 Cala Maria Cyber-Medusa!)
        const float sx = boss.x - camX, sy = boss.y - camY;
        const bool p2 = (boss.hp <= 8 && boss.hp > 4);
        const bool p3 = (boss.hp <= 4);
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const Color4 hullInk = hitFlash ? Color4{ 1.0f, 0.96f, 0.84f, 1.0f } : Color4{ 0.07f, 0.07f, 0.11f, 1.0f };
        const Color4 seaCyan{ 0.09f, 0.92f, 1.0f, 0.98f };
        const Color4 violet{ 0.72f, 0.30f, 1.0f, 0.98f };
        const Color4 goldCol{ 1.0f, 0.84f, 0.24f, 0.98f };
        const Color4 crimCol{ 0.96f, 0.18f, 0.34f, 0.98f };
        const float fy = boss.floorY - camY;

        // Animated glowing dark-ink sea wave strip along right harbor side
        const float wStart = (boss.arenaRight - 270.0f) - camX;
        const float wEnd = (boss.arenaRight + 10.0f) - camX;
        WinPlatform::DrawQuad(wStart, fy - 8.0f, std::max(0.0f, wEnd - wStart), 20.0f, { 0.04f, 0.12f, 0.20f, 0.90f });
        for (float wx = wStart + 6.0f; wx < wEnd - 12.0f; wx += 26.0f) {
            const float wy = fy - 8.0f + std::sin(globalTime * 4.5f + wx * 0.07f) * 3.5f;
            WinPlatform::DrawQuad(wx, wy, 18.0f, 3.0f, { seaCyan.r, seaCyan.g, seaCyan.b, 0.72f });
        }

        // Wide JawLaser beam (lines[0])
        if (boss.lines[0].active) {
            const InkBossHazardLine& ln = boss.lines[0];
            const float lx1 = ln.x1 - camX, ly1 = ln.y1 - camY, lx2 = ln.x2 - camX;
            const float lw = std::max(0.0f, lx1 - lx2);
            if (!ln.lethal) {
                const float u = std::max(0.0f, std::min(1.0f, 1.0f - ln.timer / std::max(0.01f, ln.maxTimer)));
                const float pulse = 0.55f + 0.45f * std::sin(globalTime * 34.0f);
                WinPlatform::DrawQuad(lx2, ly1 - 15.0f, lw, 30.0f, { seaCyan.r, seaCyan.g, seaCyan.b, (0.18f + 0.18f * u) * pulse });
                WinPlatform::DrawQuad(lx2, ly1 - 2.5f, lw, 5.0f, { goldCol.r, goldCol.g, goldCol.b, (0.55f + 0.40f * u) * pulse });
            } else {
                const float el = std::max(0.0f, ln.maxTimer - ln.timer);
                const float sc = std::min(1.0f, el / 0.05f) * std::min(1.0f, ln.timer / 0.12f);
                WinPlatform::DrawQuad(lx2, ly1 - 16.0f * sc, lw, 32.0f * sc, { crimCol.r, crimCol.g, crimCol.b, 0.65f });
                WinPlatform::DrawQuad(lx2, ly1 - 11.0f * sc, lw, 22.0f * sc, { seaCyan.r, seaCyan.g, seaCyan.b, 0.92f });
                WinPlatform::DrawQuad(lx2, ly1 - 4.5f * sc, lw, 9.0f * sc, { 0.95f, 1.0f, 1.0f, 1.0f });
            }
        }

        if (!p3) {
            // P1/P2 Living Cyber-Ink Wooden Galleon
            const float bob = std::sin(globalTime * 2.8f) * 3.5f;
            const float by = sy + bob;
            DrawInkSoftHalo(sx, by - 56.0f, 68.0f, { seaCyan.r, seaCyan.g, seaCyan.b, 0.22f }, { violet.r, violet.g, violet.b, 0.0f }, 16);
            // Mast & tattered neon-violet sail (with dark-ink outline)
            WinPlatform::DrawTriangle(sx + 0.5f, by - 119.0f, sx + 47.0f, by - 78.0f + bob, sx + 0.5f, by - 45.5f, kProjInkRim);
            WinPlatform::DrawQuad(sx - 3.0f, by - 122.0f, 6.0f, 88.0f, hullInk);
            WinPlatform::DrawQuad(sx - 1.0f, by - 120.0f, 2.0f, 82.0f, goldCol);
            WinPlatform::DrawTriangle(sx + 2.0f, by - 116.0f, sx + 44.0f, by - 78.0f + bob, sx + 2.0f, by - 48.0f, violet);
            WinPlatform::DrawTriangle(sx + 2.0f, by - 108.0f, sx + 26.0f, by - 82.0f + bob, sx + 2.0f, by - 62.0f, { 0.14f, 0.08f, 0.20f, 0.85f });
            // Hull body & glowing planking ribs
            WinPlatform::DrawPolyQuad(sx - 58.0f, by - 56.0f, kProjInkRim, sx + 48.0f, by - 56.0f, kProjInkRim,
                                      sx + 40.0f, by - 4.0f, kProjInkRim, sx - 46.0f, by - 4.0f, kProjInkRim);
            WinPlatform::DrawPolyQuad(sx - 56.0f, by - 54.0f, hullInk, sx + 46.0f, by - 54.0f, hullInk,
                                      sx + 38.0f, by - 6.0f, hullInk, sx - 44.0f, by - 6.0f, hullInk);
            WinPlatform::DrawQuad(sx - 56.0f, by - 54.0f, 102.0f, 4.0f, seaCyan);
            for (int ri = -1; ri <= 1; ++ri) {
                WinPlatform::DrawQuad(sx + (float)ri * 22.0f - 1.5f, by - 46.0f, 3.0f, 32.0f, { seaCyan.r, seaCyan.g, seaCyan.b, 0.55f });
            }
            // Deck cannon pointing left
            WinPlatform::DrawQuad(sx - 64.0f, by - 74.0f, 30.0f, 14.0f, hullInk);
            WinPlatform::DrawQuad(sx - 66.0f, by - 76.0f, 6.0f, 18.0f, goldCol);
            // P2 glowing dragon jaw bow opening!
            if (p2) {
                const float jawOpen = (boss.state == InkBossState::JawLaser) ? 14.0f : 5.0f;
                WinPlatform::DrawTriangle(sx - 54.0f, by - 46.0f - jawOpen, sx - 28.0f, by - 36.0f, sx - 58.0f, by - 26.0f - jawOpen, crimCol);
                WinPlatform::DrawTriangle(sx - 54.0f, by - 16.0f + jawOpen, sx - 28.0f, by - 26.0f, sx - 58.0f, by - 32.0f + jawOpen, crimCol);
                DrawInkCircleApprox(sx - 44.0f, by - 34.0f, 8.0f, seaCyan);
            }
            WinPlatform::DrawQuad(sx + 32.0f, by - 82.0f, 12.0f, 16.0f, goldCol);
        } else {
            // P3 Floating Cyber-Medusa Siren Head
            const float bob = std::sin(globalTime * 3.4f) * 4.0f;
            const float by = sy + bob;
            DrawInkSoftHalo(sx, by, 56.0f, { violet.r, violet.g, violet.b, 0.34f }, { seaCyan.r, seaCyan.g, seaCyan.b, 0.0f }, 16);
            // 6 animated sinusoidal cyan-violet cable-serpents
            for (int si = 0; si < 6; ++si) {
                const float baseAng = (-135.0f + (float)si * 54.0f) * kInkDegToRad;
                for (int seg = 1; seg <= 4; ++seg) {
                    const float dist = (float)seg * 12.0f;
                    const float wave = std::sin(globalTime * 7.0f + (float)si * 1.1f + (float)seg) * 5.0f;
                    const float px = sx + std::cos(baseAng) * dist - std::sin(baseAng) * wave;
                    const float py = by + std::sin(baseAng) * dist + std::cos(baseAng) * wave;
                    DrawInkCircleApprox(px, py, 7.8f - (float)seg * 0.8f, kProjInkRim);
                    DrawInkCircleApprox(px, py, 6.0f - (float)seg * 0.8f, (si & 1) ? seaCyan : violet);
                }
            }
            if (boss.state == InkBossState::MedusaGaze) {
                const float pulse = 0.55f + 0.45f * std::sin(globalTime * 38.0f);
                DrawInkSoftHalo(sx, by, 44.0f + 16.0f * pulse, { 1.0f, 0.96f, 0.82f, 0.45f * pulse }, { violet.r, violet.g, violet.b, 0.0f }, 14);
            }
            DrawInkCircleApprox(sx, by, 28.0f, hullInk);
            DrawInkCircleApprox(sx, by, 22.0f, { 0.14f, 0.24f, 0.28f, 1.0f });
            WinPlatform::DrawQuad(sx - 12.0f, by - 6.0f, 8.0f, 4.0f, seaCyan);
            WinPlatform::DrawQuad(sx + 4.0f, by - 6.0f, 8.0f, 4.0f, seaCyan);
            WinPlatform::DrawQuad(sx - 8.0f, by + 8.0f, 16.0f, 3.0f, violet);
        }

        // Boss #10 projectiles (13=Cannonball, 14=Fish/Shark, 15=Medusa Ring, 16=Electric Eel)
        for (int i = 0; i < 10; ++i) {
            const InkBossBlade& bl = boss.blades[i];
            if (!bl.active) continue;
            const float bx = bl.x - camX, bxY = bl.y - camY;
            const float age = std::max(0.0f, bl.maxTimer - bl.timer);
            if (bl.kind == 13) {
                const float sc = bladeScaleIn(age, 0.12f);
                const float fade = bladeFadeOut(bl.timer, 0.24f);
                const Color4 rim = SemProjCol(bl.parryable, bl.reflected, fade);
                if (bl.reflected) drawParryTrail(bx, bxY, bl.vx, bl.vy, 54.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                DrawInkSoftHalo(bx, bxY, 26.0f * sc, { rim.r, rim.g, rim.b, 0.42f * fade }, { rim.r, rim.g, rim.b, 0.0f }, 12);
                DrawInkCircleApprox(bx, bxY, 22.0f * sc, { hullInk.r, hullInk.g, hullInk.b, fade });
                DrawInkCircleApprox(bx, bxY, 16.0f * sc, rim);
                if (!bl.parryable && !bl.reflected) DrawInkCircleApprox(bx, bxY, 9.0f * sc, { 0.18f, 0.06f, 0.08f, fade });
                else DrawInkCircleApprox(bx, bxY, 7.0f * sc, { 0.96f, 0.99f, 1.0f, fade });
            } else if (bl.kind == 14) {
                const bool isShark = (bl.rallyCount == 1);
                const float fade = bl.falling ? bladeFadeOut(bl.timer, 0.28f) : 1.0f;
                const Color4 finCol = SemProjCol(bl.parryable, bl.reflected, fade);
                if (!bl.falling) {
                    const float pulse = 0.55f + 0.45f * std::sin(globalTime * 34.0f);
                    WinPlatform::DrawQuad(bx - 24.0f, fy - 7.0f, 48.0f, 6.0f, { finCol.r, finCol.g, finCol.b, 0.72f * pulse });
                    if (isShark) {
                        WinPlatform::DrawTriangle(bx - 13.0f, fy - 4.0f, bx + 13.0f, fy - 4.0f, bx, fy - 18.0f, { finCol.r, finCol.g, finCol.b, 0.65f * pulse });
                    } else {
                        const float lSc = bladeScaleIn(age, 0.20f);
                        WinPlatform::DrawTriangle(bx - 16.0f * lSc, bxY, bx + 14.0f * lSc, bxY - 8.0f * lSc, bx + 14.0f * lSc, bxY + 8.0f * lSc, hullInk);
                        WinPlatform::DrawTriangle(bx - 4.0f * lSc, bxY - 5.0f * lSc, bx + 8.0f * lSc, bxY - 5.0f * lSc, bx + 4.0f * lSc, bxY - 15.0f * lSc, finCol);
                    }
                } else if (!isShark) {
                    DrawInkSoftHalo(bx, bxY, 22.0f, { finCol.r, finCol.g, finCol.b, 0.34f * fade }, { finCol.r, finCol.g, finCol.b, 0.0f }, 10);
                    WinPlatform::DrawTriangle(bx - 18.0f, bxY, bx + 16.0f, bxY - 9.0f, bx + 16.0f, bxY + 9.0f, { hullInk.r, hullInk.g, hullInk.b, fade });
                    WinPlatform::DrawTriangle(bx - 15.0f, bxY, bx + 11.0f, bxY - 6.0f, bx + 11.0f, bxY + 6.0f,
                                              bl.parryable ? Color4{ 0.14f, 0.34f, 0.44f, fade } : Color4{ 0.32f, 0.10f, 0.14f, fade });
                    WinPlatform::DrawTriangle(bx - 5.0f, bxY - 5.0f, bx + 9.0f, bxY - 5.0f, bx + 4.0f, bxY - 17.0f, finCol);
                    if (bl.parryable) WinPlatform::DrawQuad(bx - 6.0f, bxY - 17.0f, 12.0f, 2.5f, { 0.88f, 1.0f, 1.0f, fade });
                } else {
                    DrawInkSoftHalo(bx, bxY, 26.0f, { finCol.r, finCol.g, finCol.b, 0.36f * fade }, { finCol.r, finCol.g, finCol.b, 0.0f }, 12);
                    WinPlatform::DrawTriangle(bx - 20.0f, bxY + 14.0f, bx + 20.0f, bxY + 14.0f, bx + 6.0f, bxY - 20.0f, { hullInk.r, hullInk.g, hullInk.b, fade });
                    WinPlatform::DrawTriangle(bx - 14.0f, bxY + 12.0f, bx + 14.0f, bxY + 12.0f, bx + 5.0f, bxY - 14.0f, { 0.16f, 0.26f, 0.36f, fade });
                    WinPlatform::DrawQuad(bx - 9.0f, bxY - 20.0f, 18.0f, 3.2f, finCol);
                }
            } else if (bl.kind == 15) {
                // Expanding Medusa Petrification Wave Ring (unparryable dash-through wave -> unified Crimson-Red!)
                const float ox = bl.originX - camX, oy = bl.originY - camY;
                const float r = bl.radius;
                const float inA = std::max(0.0f, std::min(1.0f, (r - 24.0f) / 34.0f));
                const float outA = std::max(0.0f, std::min(1.0f, (620.0f - r) / 160.0f));
                const float fade = inA * outA * bladeFadeOut(bl.timer, 0.45f);
                const Color4 rc = (bl.rallyCount == 1) ? Color4{ kLethalRedHi.r, kLethalRedHi.g, kLethalRedHi.b, 0.46f * fade }
                                                       : Color4{ kLethalRed.r, kLethalRed.g, kLethalRed.b, 0.96f * fade };
                constexpr int kSegs = 28;
                const float segLen = (6.2831853f * r) / (float)kSegs + 2.5f;
                for (int si = 0; si < kSegs; ++si) {
                    const float a = ((float)si / (float)kSegs) * 6.2831853f;
                    const float px = ox + std::cos(a) * r;
                    const float py = oy + std::sin(a) * r;
                    const float deg = a * kInkRadToDeg + 90.0f;
                    WinPlatform::DrawRotatedQuad(px, py, segLen, 9.0f, deg, { rc.r, rc.g, rc.b, 0.35f * fade });
                    WinPlatform::DrawRotatedQuad(px, py, segLen, 4.0f, deg, rc);
                }
            } else if (bl.kind == 16) {
                // Sinuous Electric Eel (unified: Blue=parryable, Red=unparryable lethal, Gold=reflected)
                const float sc = bladeScaleIn(age, 0.22f);
                const float fade = bladeFadeOut(bl.timer, 0.30f);
                const Color4 ec = SemProjCol(bl.parryable, bl.reflected, fade);
                if (bl.reflected) drawParryTrail(bx, bxY, bl.vx, bl.vy, 54.0f, { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, fade });
                for (int seg = 0; seg < 4; ++seg) {
                    const float ex = bx + (float)seg * 10.0f * sc;
                    const float ey = bxY + std::sin(globalTime * 11.0f + (float)seg * 0.9f) * 3.8f;
                    DrawInkCircleApprox(ex, ey, ((seg == 0) ? 14.0f : (10.0f - (float)seg * 1.2f)) * sc, { hullInk.r, hullInk.g, hullInk.b, fade });
                    DrawInkCircleApprox(ex, ey, ((seg == 0) ? 10.0f : (7.0f - (float)seg * 0.9f)) * sc, ec);
                }
            }
        }
        return;
    }

    if (boss.bossType == 10) {
        // Boss #11: Concert Twins / 双煞 (赤刃 Ground Striker + 青鸢 Aerial Diver)
        const Color4 crimCol{ 1.00f, 0.22f, 0.36f, 0.98f };
        const Color4 crimDim{ 0.72f, 0.12f, 0.22f, 0.92f };
        const Color4 cyanCol{ 0.18f, 0.96f, 1.00f, 0.98f };
        const Color4 cyanDim{ 0.10f, 0.56f, 0.72f, 0.92f };
        const Color4 goldCol{ 1.00f, 0.86f, 0.34f, 0.98f };
        const Color4 inkCol { 0.06f, 0.05f, 0.09f, 1.00f };
        const bool aAlive = (boss.mainHp > 0);
        const bool bAlive = (boss.twinActive && boss.twinHp > 0);

        // 1. Unified Conductor Telegraph Sightlines (lines[0]=crimson floor lane, lines[1]=cyan aerial dive lane)
        for (int li = 0; li < 2; ++li) {
            const InkBossHazardLine& ln = boss.lines[li];
            if (!ln.active) continue;
            const float x1 = ln.x1 - camX, y1 = ln.y1 - camY;
            const float x2 = ln.x2 - camX, y2 = ln.y2 - camY;
            const float dx = x2 - x1, dy = y2 - y1;
            const float len = std::max(1.0f, std::hypot(dx, dy));
            const float ang = std::atan2(dy, dx) * kInkRadToDeg;
            const float mx = (x1 + x2) * 0.5f, my = (y1 + y2) * 0.5f;
            const float prog = std::max(0.0f, std::min(1.0f, 1.0f - ln.timer / std::max(0.01f, ln.maxTimer)));
            const float pulse = 0.60f + 0.40f * std::sin(globalTime * 36.0f + (float)li * 1.4f);
            const Color4 baseC = (li == 0) ? crimCol : cyanCol;
            WinPlatform::DrawRotatedQuad(mx, my, len, 10.0f + 5.0f * prog, ang, { baseC.r, baseC.g, baseC.b, (0.16f + 0.14f * prog) * pulse });
            WinPlatform::DrawRotatedQuad(mx, my, len, 2.6f, ang, { baseC.r, baseC.g, baseC.b, (0.68f + 0.30f * prog) * pulse });
            WinPlatform::DrawRotatedQuad(mx, my, len, 1.1f, ang, { 1.0f, 0.98f, 0.94f, (0.60f + 0.36f * prog) * pulse });
            // Clear endpoint lock-on diamond
            WinPlatform::DrawRotatedQuad(x2, y2, 11.0f * pulse, 11.0f * pulse, 45.0f, { baseC.r, baseC.g, baseC.b, 0.85f });
            WinPlatform::DrawRotatedQuad(x2, y2, 5.5f * pulse, 5.5f * pulse, 45.0f, { 1.0f, 0.98f, 0.92f, 0.95f });
        }
        if (boss.state == InkBossState::TwinPincer && boss.comboStep == 1) {
            const float cx = (boss.arenaLeft + boss.arenaRight) * 0.5f - camX;
            const float cy = boss.floorY - 48.0f - camY;
            const float pulse = 0.72f + 0.28f * std::sin(globalTime * 32.0f);
            WinPlatform::DrawRotatedQuad(cx, cy, 22.0f * pulse, 2.6f, 45.0f, goldCol);
            WinPlatform::DrawRotatedQuad(cx, cy, 22.0f * pulse, 2.6f, -45.0f, goldCol);
        }

        // 2. Solo 赤刃 Phantom Cyan Sky-Drop Pillar (pillars[0])
        for (int pi = 0; pi < 6; ++pi) {
            const InkBossPillar& pl = boss.pillars[pi];
            if (!pl.active) continue;
            const float px = pl.x - camX, fy = pl.floorY - camY;
            if (!pl.lethal) {
                const float u = std::max(0.0f, std::min(1.0f, 1.0f - pl.timer / std::max(0.01f, pl.maxTimer)));
                const float pulse = 0.55f + 0.45f * std::sin(globalTime * 34.0f);
                WinPlatform::DrawQuad(px - pl.halfW, fy - pl.height, pl.halfW * 2.0f, pl.height, { cyanCol.r, cyanCol.g, cyanCol.b, (0.12f + 0.14f * u) * pulse });
                WinPlatform::DrawQuad(px - 2.0f, fy - pl.height, 4.0f, pl.height, { goldCol.r, goldCol.g, goldCol.b, (0.55f + 0.40f * u) * pulse });
            } else {
                const float el = std::max(0.0f, pl.maxTimer - pl.timer);
                const float sc = std::min(1.0f, el / 0.05f) * std::min(1.0f, pl.timer / 0.12f);
                WinPlatform::DrawQuad(px - pl.halfW * sc, fy - pl.height, pl.halfW * 2.0f * sc, pl.height, { cyanCol.r, cyanCol.g, cyanCol.b, 0.78f });
                WinPlatform::DrawQuad(px - 7.0f * sc, fy - pl.height, 14.0f * sc, pl.height, { 0.94f, 1.0f, 1.0f, 0.96f });
            }
        }

        // 3. Phase-2 Absorption Spirit Stream (TwinAbsorb)
        if (boss.state == InkBossState::TwinAbsorb) {
            const float prog = std::max(0.0f, std::min(1.0f, 1.0f - boss.stateTimer / 0.96f));
            const float fx = (aAlive ? boss.twinX : boss.x) - camX;
            const float fy = (aAlive ? boss.twinY : (boss.y - 22.0f)) - camY;
            const float tx = (aAlive ? boss.x : boss.twinX) - camX;
            const float ty = (aAlive ? (boss.y - 24.0f) : boss.twinY) - camY;
            const Color4 streamC = aAlive ? cyanCol : crimCol;
            DrawInkSoftHalo(fx, fy, 42.0f * (1.0f - prog), { streamC.r, streamC.g, streamC.b, 0.65f * (1.0f - prog) }, { streamC.r, streamC.g, streamC.b, 0.0f }, 14);
            DrawInkSoftHalo(tx, ty, 30.0f + 38.0f * prog, { goldCol.r, goldCol.g, goldCol.b, 0.55f * prog }, { streamC.r, streamC.g, streamC.b, 0.0f }, 16);
            for (int si = 0; si < 6; ++si) {
                const float u = std::fmod(prog * 1.4f + (float)si * 0.16f, 1.0f);
                const float arc = std::sin(u * 3.14159f) * (si & 1 ? 34.0f : -34.0f);
                const float ox = fx + (tx - fx) * u;
                const float oy = fy + (ty - fy) * u + arc;
                DrawInkCircleApprox(ox, oy, 5.5f * (1.0f - 0.35f * u), streamC);
                DrawInkCircleApprox(ox, oy, 2.8f, { 1.0f, 0.98f, 0.92f, 0.95f });
            }
        }

        // 4. Body A: 赤刃 (Ground Striker — Crimson-Hat Cyber Ronin) + Afterimages
        auto drawBodyA = [&](float px, float py, float alpha, bool ghost) {
            const float dir = boss.facingRight ? 1.0f : -1.0f;
            const bool flash = (!ghost && boss.hitFlashTimer > 0.0f);
            const Color4 bodyC = ghost ? Color4{ crimCol.r, crimCol.g, crimCol.b, alpha * 0.45f }
                               : (flash ? Color4{ 1.0f, 0.95f, 0.84f, alpha } : Color4{ inkCol.r, inkCol.g, inkCol.b, alpha });
            const Color4 trimC = ghost ? Color4{ crimCol.r, crimCol.g, crimCol.b, alpha * 0.65f }
                                       : Color4{ crimCol.r, crimCol.g, crimCol.b, alpha };
            const float crouch = (!ghost && (boss.mainLethal || (boss.state == InkBossState::TwinScissor && boss.comboStep == 1))) ? 5.0f : 0.0f;
            const float bob = (!ghost && !boss.mainLethal && crouch < 1.0f) ? (std::sin(globalTime * 4.8f) * 1.6f) : 0.0f;
            const float yBase = py + bob;

            if (!ghost) {
                DrawInkSoftHalo(px, yBase - 22.0f, 34.0f, { crimCol.r, crimCol.g, crimCol.b, 0.24f }, { crimCol.r, crimCol.g, crimCol.b, 0.0f }, 12);
                if (boss.bossPhase == 1) {
                    // Enraged solo dual-aura ring behind shoulders (echoing fallen 青鸢)
                    WinPlatform::DrawRotatedQuad(px, yBase - 26.0f, 44.0f, 44.0f, globalTime * 68.0f, { cyanCol.r, cyanCol.g, cyanCol.b, 0.28f });
                    WinPlatform::DrawRotatedQuad(px, yBase - 26.0f, 36.0f, 36.0f, -globalTime * 88.0f, { goldCol.r, goldCol.g, goldCol.b, 0.24f });
                }
            }
            // Flowing crimson scarf
            const float sway = std::sin(globalTime * 7.2f) * 5.0f;
            WinPlatform::DrawTriangle(px - dir * 6.0f, yBase - 30.0f + crouch,
                                      px - dir * (28.0f + sway), yBase - 20.0f + crouch,
                                      px - dir * 16.0f, yBase - 12.0f + crouch,
                                      { trimC.r, trimC.g, trimC.b, alpha * 0.85f });
            // Compact ronin armored torso & pleated hakama
            WinPlatform::DrawPolyQuad(px - 10.0f, yBase - 30.0f + crouch, bodyC, px + 10.0f, yBase - 30.0f + crouch, bodyC,
                                      px + 14.0f, yBase, bodyC, px - 14.0f, yBase, bodyC);
            WinPlatform::DrawQuad(px - 11.0f, yBase - 22.0f + crouch, 22.0f, 2.6f, trimC);
            WinPlatform::DrawQuad(px - 1.5f, yBase - 30.0f + crouch, 3.0f, 22.0f - crouch * 0.5f, { goldCol.r, goldCol.g, goldCol.b, alpha * 0.90f });
            // Head & wide cyber bamboo kasa hat
            DrawInkCircleApprox(px, yBase - 35.0f + crouch, 7.5f, bodyC);
            WinPlatform::DrawTriangle(px - 22.0f, yBase - 37.0f + crouch, px + 22.0f, yBase - 37.0f + crouch, px, yBase - 48.0f + crouch, bodyC);
            WinPlatform::DrawQuad(px - 21.0f, yBase - 38.5f + crouch, 42.0f, 2.2f, trimC);
            if (!ghost) {
                WinPlatform::DrawQuad(px + dir * 2.5f - 2.0f, yBase - 36.0f + crouch, 4.5f, 2.0f, goldCol);
            }
            // Odachi katana blade (horizontal slash streak when dashing, drawn low-back in ready stance)
            if (boss.mainLethal && !ghost) {
                WinPlatform::DrawQuad(px - dir * 12.0f, yBase - 22.0f, dir * 56.0f, 4.5f, crimCol);
                WinPlatform::DrawQuad(px - dir * 10.0f, yBase - 21.0f, dir * 52.0f, 2.0f, { 1.0f, 0.97f, 0.88f, 1.0f });
            } else {
                const float bAng = (dir > 0.0f) ? -22.0f : 202.0f;
                WinPlatform::DrawRotatedQuad(px + dir * 12.0f, yBase - 18.0f + crouch, 42.0f, 3.8f, bAng, trimC);
                WinPlatform::DrawRotatedQuad(px + dir * 12.0f, yBase - 18.0f + crouch, 38.0f, 1.5f, bAng, { 1.0f, 0.96f, 0.88f, alpha });
            }
        };

        if (aAlive) {
            for (int k = 2; k >= 0; --k) {
                if (boss.afterAlpha[k] > 0.04f) drawBodyA(boss.afterX[k] - camX, boss.afterY[k] - camY, boss.afterAlpha[k], true);
            }
            drawBodyA(boss.x - camX, boss.y - camY, 1.0f, false);
        }

        // 5. Body B: 青鸢 (Aerial Diver — Winged Glacier-Cyan Hawk Assassin) + Afterimages
        auto drawBodyB = [&](float px, float py, float alpha, bool ghost) {
            const float dir = boss.twinFacingRight ? 1.0f : -1.0f;
            const bool flash = (!ghost && boss.twinHitFlashTimer > 0.0f);
            const Color4 bodyC = ghost ? Color4{ cyanCol.r, cyanCol.g, cyanCol.b, alpha * 0.45f }
                               : (flash ? Color4{ 1.0f, 0.98f, 0.90f, alpha } : Color4{ 0.05f, 0.08f, 0.14f, alpha });
            const Color4 wingC = ghost ? Color4{ cyanCol.r, cyanCol.g, cyanCol.b, alpha * 0.65f }
                                       : Color4{ cyanCol.r, cyanCol.g, cyanCol.b, alpha };
            const float flap = boss.twinLethal ? -12.0f : (std::sin(globalTime * 8.5f) * 7.5f);

            if (!ghost) {
                DrawInkSoftHalo(px, py, 34.0f, { cyanCol.r, cyanCol.g, cyanCol.b, 0.26f }, { cyanCol.r, cyanCol.g, cyanCol.b, 0.0f }, 12);
                if (boss.bossPhase == 2) {
                    // Enraged solo dual-aura crown behind wings (echoing fallen 赤刃)
                    WinPlatform::DrawRotatedQuad(px, py, 44.0f, 44.0f, -globalTime * 72.0f, { crimCol.r, crimCol.g, crimCol.b, 0.30f });
                    WinPlatform::DrawRotatedQuad(px, py, 36.0f, 36.0f, globalTime * 92.0f, { goldCol.r, goldCol.g, goldCol.b, 0.24f });
                }
            }
            // Twin swept angular cyber wings (fold tight into spearhead when diving!)
            const float wingSpan = boss.twinLethal ? 20.0f : 32.0f;
            WinPlatform::DrawTriangle(px - 4.0f, py - 4.0f, px - wingSpan, py - 14.0f + flap, px - 14.0f, py + 8.0f, bodyC);
            WinPlatform::DrawTriangle(px + 4.0f, py - 4.0f, px + wingSpan, py - 14.0f + flap, px + 14.0f, py + 8.0f, bodyC);
            WinPlatform::DrawTriangle(px - 6.0f, py - 4.0f, px - wingSpan - 2.0f, py - 15.0f + flap, px - wingSpan + 10.0f, py - 6.0f + flap * 0.6f, wingC);
            WinPlatform::DrawTriangle(px + 6.0f, py - 4.0f, px + wingSpan + 2.0f, py - 15.0f + flap, px + wingSpan - 10.0f, py - 6.0f + flap * 0.6f, wingC);
            // Sleek floating hawk core & glowing diamond halo crest
            WinPlatform::DrawRotatedQuad(px, py + 2.0f, 16.0f, 22.0f, 0.0f, bodyC);
            WinPlatform::DrawTriangle(px - 9.0f, py + 10.0f, px + 9.0f, py + 10.0f, px, py + 22.0f, wingC);
            DrawInkCircleApprox(px, py - 10.0f, 7.5f, bodyC);
            WinPlatform::DrawRotatedQuad(px, py - 22.0f, 9.0f, 9.0f, 45.0f, wingC);
            WinPlatform::DrawRotatedQuad(px, py - 22.0f, 4.5f, 4.5f, 45.0f, { 1.0f, 0.99f, 0.94f, alpha });
            if (!ghost) {
                WinPlatform::DrawQuad(px + dir * 2.5f - 2.0f, py - 11.0f, 4.5f, 2.0f, cyanCol);
            }
            // Dive spear aura cone when diving!
            if (boss.twinLethal && !ghost) {
                const float dAng = std::atan2(boss.twinVy, boss.twinVx) * kInkRadToDeg;
                WinPlatform::DrawRotatedQuad(px, py, 44.0f, 6.0f, dAng, cyanCol);
                WinPlatform::DrawRotatedQuad(px, py, 40.0f, 2.4f, dAng, { 0.96f, 1.0f, 1.0f, 1.0f });
            }
        };

        if (bAlive) {
            for (int k = 2; k >= 0; --k) {
                if (boss.twinAfterAlpha[k] > 0.04f) drawBodyB(boss.twinAfterX[k] - camX, boss.twinAfterY[k] - camY, boss.twinAfterAlpha[k], true);
            }
            drawBodyB(boss.twinX - camX, boss.twinY - camY, 1.0f, false);
        }

        // 6. Active Blades: kind==3 Parryable Crescent Wave & kind==17 Hover-Aim Feather-Knives!
        for (int bi = 0; bi < 10; ++bi) {
            const InkBossBlade& bl = boss.blades[bi];
            if (!bl.active) continue;
            const float bx = bl.x - camX, by = bl.y - camY;
            if (bl.kind == 3) {
                const float dirW = (bl.vx >= 0.0f) ? 1.0f : -1.0f;
                const Color4 wc = SemProjCol(bl.parryable, bl.reflected, 0.98f);
                if (bl.reflected) drawParryTrail(bx, by - 22.0f, bl.vx, bl.vy, 54.0f, kReflectedGold);
                DrawInkSoftHalo(bx, by - 22.0f, 24.0f, { wc.r, wc.g, wc.b, 0.26f }, { wc.r, wc.g, wc.b, 0.0f }, 12);
                WinPlatform::DrawTriangle(bx - dirW * 10.5f, by - 46.5f, bx + dirW * 18.5f, by - 22.0f, bx - dirW * 10.5f, by + 2.5f, kProjInkRim);
                WinPlatform::DrawTriangle(bx - dirW * 8.0f, by - 44.0f, bx + dirW * 16.0f, by - 22.0f, bx - dirW * 8.0f, by, wc);
                WinPlatform::DrawTriangle(bx - dirW * 3.0f, by - 36.0f, bx + dirW * 11.0f, by - 22.0f, bx - dirW * 3.0f, by - 8.0f, { 0.96f, 0.99f, 1.0f, 1.0f });
            } else if (bl.kind == 17) {
                const float deg = bl.angleRad * kInkRadToDeg;
                const Color4 kc = SemProjCol(bl.parryable, bl.reflected, 1.0f);
                if (!bl.falling) {
                    const float u = std::max(0.0f, std::min(1.0f, 1.0f - bl.timer / std::max(0.01f, bl.maxTimer)));
                    const float aimLen = 42.0f + 56.0f * u;
                    WinPlatform::DrawRotatedQuad(bx + std::cos(bl.angleRad) * aimLen * 0.5f,
                                                 by + std::sin(bl.angleRad) * aimLen * 0.5f,
                                                 aimLen, 1.8f, deg, { kc.r, kc.g, kc.b, 0.50f * u });
                    DrawInkSoftHalo(bx, by, 14.0f + 8.0f * u, { kc.r, kc.g, kc.b, 0.28f }, { kc.r, kc.g, kc.b, 0.0f }, 10);
                } else {
                    if (bl.reflected) drawParryTrail(bx, by, bl.vx, bl.vy, 52.0f, kReflectedGold);
                    DrawInkSoftHalo(bx, by, 15.0f, { kc.r, kc.g, kc.b, 0.24f }, { kc.r, kc.g, kc.b, 0.0f }, 10);
                }
                WinPlatform::DrawRotatedQuad(bx, by, 26.5f, 9.2f, deg, kProjInkRim);
                WinPlatform::DrawRotatedQuad(bx, by, 21.5f, 4.8f, deg, kc);
                WinPlatform::DrawRotatedQuad(bx + std::cos(bl.angleRad) * 4.0f, by + std::sin(bl.angleRad) * 4.0f,
                                             11.0f, 2.0f, deg, { 0.96f, 0.99f, 1.0f, 1.0f });
            }
        }
        return;
    }

    if (boss.bossType == 11) {
        // Boss #12: Rhythm Drum-Fiend / 鼓魔 (120 BPM Cyber-Taiko Oni with beat-locked drum ring & drumsticks!)
        const float sx = boss.x - camX, sy = boss.y - camY;
        const bool p2 = (boss.hp <= 5);
        const bool hitFlash = (boss.hitFlashTimer > 0.0f);
        const float beatP = boss.beatPulse;
        const int beatInBar = std::max(0, boss.lastBeatIdx) & 3;
        const float bob = std::sin(boss.beatClock * 6.2831853f) * 3.5f;
        const float by = sy + bob;
        const Color4 armorCol = hitFlash ? Color4{ 1.0f, 0.96f, 0.84f, 1.0f } : Color4{ 0.07f, 0.05f, 0.09f, 1.0f };
        const Color4 goldCol{ 0.98f, 0.80f, 0.24f, 0.98f };
        const Color4 crimCol{ 0.94f, 0.18f, 0.28f, 0.98f };
        const Color4 cyanCol{ 0.14f, 0.86f, 1.0f, 0.98f };

        // 1. BeatDash horizontal laser rail telegraph (lines[0])
        for (int i = 0; i < 6; ++i) {
            DrawBossHazardLineAnim(boss.lines[i], camX, camY, globalTime, goldCol, crimCol, { 1.0f, 0.96f, 0.84f, 1.0f });
        }
        // 2. BeatThunder 1-beat telegraphed lightning pillars (pillars[0..5])
        for (int i = 0; i < 6; ++i) {
            DrawBossPillarAnim(boss.pillars[i], camX, camY, globalTime, false);
        }
        // 3. BeatDash afterimages
        for (int k = 2; k >= 0; --k) {
            if (boss.afterAlpha[k] > 0.04f) {
                const float ax = boss.afterX[k] - camX, ay = boss.afterY[k] - camY;
                DrawInkCircleApprox(ax, ay, 24.0f, { crimCol.r, crimCol.g, crimCol.b, boss.afterAlpha[k] * 0.42f });
            }
        }
        // 4. Massive spinning Taiko War Drum Halo with 4 cardinal beat lamps (1-2-3-4!)
        const float drumR = 31.0f + beatP * 4.5f;
        if (beatP > 0.05f) {
            DrawInkSoftHalo(sx, by, 42.0f + (1.0f - beatP) * 26.0f,
                            { goldCol.r, goldCol.g, goldCol.b, 0.30f * beatP }, { goldCol.r, goldCol.g, goldCol.b, 0.0f }, 14);
        }
        DrawInkCircleApprox(sx, by, drumR + 3.0f, kProjInkRim);
        DrawInkCircleApprox(sx, by, drumR, p2 ? crimCol : Color4{ 0.56f, 0.12f, 0.18f, 0.98f });
        DrawInkCircleApprox(sx, by, drumR - 4.5f, { 0.16f, 0.13f, 0.18f, 0.98f });
        // 4 beat lamps around the drum rim lighting sequentially on Beats 1, 2, 3, 4
        for (int bi = 0; bi < 4; ++bi) {
            const float aRad = (-90.0f + (float)bi * 90.0f) * kInkDegToRad;
            const float lx = sx + std::cos(aRad) * (drumR - 2.0f);
            const float ly = by + std::sin(aRad) * (drumR - 2.0f);
            const bool lit = (bi == beatInBar);
            WinPlatform::DrawRotatedQuad(lx, ly, lit ? 10.5f : 7.5f, lit ? 10.5f : 7.5f, 45.0f, kProjInkRim);
            WinPlatform::DrawRotatedQuad(lx, ly, lit ? 7.2f : 4.6f, lit ? 7.2f : 4.6f, 45.0f, lit ? goldCol : Color4{ 0.36f, 0.28f, 0.24f, 0.90f });
        }
        // 5. Twin floating cyber drumsticks striking the drum rim on every beat!
        const float strikeAng = 24.0f - beatP * 32.0f;
        for (int side = -1; side <= 1; side += 2) {
            const float stX = sx + (float)side * (26.0f - beatP * 5.0f);
            const float stY = by + 6.0f - beatP * 4.0f;
            const float ang = (float)side * (strikeAng + 25.0f);
            WinPlatform::DrawRotatedQuad(stX, stY, 7.0f, 34.0f, ang, kProjInkRim);
            WinPlatform::DrawRotatedQuad(stX, stY, 3.8f, 30.0f, ang, goldCol);
            DrawInkCircleApprox(stX - (float)side * 6.0f, stY - 12.0f, 5.2f, cyanCol);
        }
        // 6. Dark-ink outlined Oni Body, Horned Crown & Glowing Rhythm Visor
        WinPlatform::DrawPolyQuad(sx - 18.0f, by - 14.0f, kProjInkRim, sx + 18.0f, by - 14.0f, kProjInkRim,
                                  sx + 15.0f, by + 20.0f, kProjInkRim, sx - 15.0f, by + 20.0f, kProjInkRim);
        WinPlatform::DrawPolyQuad(sx - 15.5f, by - 12.0f, armorCol, sx + 15.5f, by - 12.0f, armorCol,
                                  sx + 13.0f, by + 18.0f, armorCol, sx - 13.0f, by + 18.0f, armorCol);
        WinPlatform::DrawQuad(sx - 13.0f, by + 4.0f, 26.0f, 3.0f, goldCol);
        WinPlatform::DrawTriangle(sx - 11.0f, by - 14.0f, sx - 3.0f, by - 14.0f, sx - 14.0f, by - 30.0f, kProjInkRim);
        WinPlatform::DrawTriangle(sx + 3.0f,  by - 14.0f, sx + 11.0f, by - 14.0f, sx + 14.0f, by - 30.0f, kProjInkRim);
        WinPlatform::DrawTriangle(sx - 9.0f,  by - 15.0f, sx - 4.0f, by - 15.0f, sx - 12.0f, by - 27.0f, goldCol);
        WinPlatform::DrawTriangle(sx + 4.0f,  by - 15.0f, sx + 9.0f, by - 15.0f, sx + 12.0f, by - 27.0f, goldCol);
        WinPlatform::DrawQuad(sx - 9.0f, by - 7.0f, 18.0f, 4.2f, p2 ? crimCol : cyanCol);
        WinPlatform::DrawQuad(sx - 6.0f, by - 6.0f, 12.0f, 1.8f, { 0.98f, 0.98f, 1.0f, 1.0f });

        // 7. BeatVolley Drum-Orbs (kind == 12, universal Blue Parry / Red Lethal / Gold Reflected with crisp dark ink rim!)
        for (int bi = 0; bi < 10; ++bi) {
            const InkBossBlade& bl = boss.blades[bi];
            if (!bl.active || bl.kind != 12) continue;
            const float bx = bl.x - camX, bY = bl.y - camY;
            const Color4 c = SemProjCol(bl.parryable, bl.reflected, 1.0f);
            if (bl.reflected) drawParryTrail(bx, bY, bl.vx, bl.vy, 54.0f, kReflectedGold);
            DrawInkSoftHalo(bx, bY, 18.0f, { c.r, c.g, c.b, 0.24f }, { c.r, c.g, c.b, 0.0f }, 10);
            DrawInkCircleApprox(bx, bY, 14.5f, kProjInkRim);
            DrawInkCircleApprox(bx, bY, 11.2f, c);
            WinPlatform::DrawRotatedQuad(bx, bY, 8.0f, 8.0f, 45.0f + globalTime * 160.0f,
                                         bl.parryable ? Color4{ 0.94f, 0.99f, 1.0f, 0.98f } : Color4{ 0.22f, 0.05f, 0.08f, 0.96f });
        }
        return;
    }

    const float sx = boss.x - camX;
    const float sy = boss.y - camY;
    const float dir = boss.facingRight ? 1.0f : -1.0f;
    const float bob = (boss.state == InkBossState::Idle || boss.state == InkBossState::Recover)
                    ? (std::sin(globalTime * 4.4f) * 2.2f) : 0.0f;
    const bool hitFlash = (boss.hitFlashTimer > 0.0f);
    const Color4 armorCol = hitFlash ? Color4{ 1.0f, 0.94f, 0.78f, 1.0f } : Color4{ 0.06f, 0.05f, 0.07f, 1.0f };
    const Color4 trimCol  = hitFlash ? Color4{ 1.0f, 0.88f, 0.36f, 1.0f } : Color4{ 0.88f, 0.18f, 0.12f, 0.98f };
    const Color4 cloakCol = hitFlash ? Color4{ 0.98f, 0.82f, 0.48f, 0.88f } : Color4{ 0.09f, 0.06f, 0.08f, 0.90f };

    // Attack telegraphs behind Boss
    if (boss.state == InkBossState::IaiTelegraph) {
        const float tx = boss.iaiTargetX - camX;
        const float xMin = std::min(sx, tx), xMax = std::max(sx, tx);
        const float pulse = 0.55f + 0.45f * std::sin(globalTime * 34.0f);
        WinPlatform::DrawQuad(xMin, sy - 26.0f, xMax - xMin, 1.3f, { 0.10f, 0.96f, 1.0f, 0.86f * pulse });
        WinPlatform::DrawQuad(xMin, sy - 24.0f, xMax - xMin, 2.2f, { 1.0f, 0.16f, 0.44f, 0.84f * pulse });
        WinPlatform::DrawQuad(xMin, sy - 23.4f, xMax - xMin, 0.9f, { 1.0f, 0.96f, 0.88f, 0.94f * pulse });
    } else if (boss.state == InkBossState::OrbTelegraph || boss.state == InkBossState::OrbFire) {
        DrawInkSoftHalo(sx, sy - 28.0f, 34.0f, { 0.96f, 0.24f, 0.14f, 0.40f }, { 0.96f, 0.12f, 0.10f, 0.0f }, 16);
        WinPlatform::DrawRotatedQuad(sx, sy - 28.0f, 38.0f, 38.0f, globalTime * 110.0f, { 0.92f, 0.18f, 0.12f, 0.34f });
        WinPlatform::DrawRotatedQuad(sx, sy - 28.0f, 32.0f, 32.0f, -globalTime * 140.0f, { 1.0f, 0.76f, 0.28f, 0.26f });
    } else if (boss.state == InkBossState::LeapTelegraph || boss.state == InkBossState::LeapSlam) {
        const float fy = boss.floorY - camY;
        const float pulse = 0.55f + 0.45f * std::sin(globalTime * 32.0f);
        WinPlatform::DrawQuad(sx - 18.0f, sy, 36.0f, std::max(0.0f, fy - sy), { 0.92f, 0.18f, 0.12f, 0.22f * pulse });
        WinPlatform::DrawQuad(sx - 2.0f, sy, 4.0f, std::max(0.0f, fy - sy), { 1.0f, 0.86f, 0.40f, 0.55f * pulse });
    }

    // Soft crimson ambient aura around armored Boss
    DrawInkSoftHalo(sx, sy - 22.0f + bob, 32.0f, { 0.88f, 0.16f, 0.12f, 0.24f }, { 0.60f, 0.06f, 0.08f, 0.0f }, 14);

    // Billowing tattered ink cloak
    const float sway = std::sin(globalTime * 6.5f) * 6.0f;
    const float crouch = (boss.state == InkBossState::IaiTelegraph) ? 7.0f : 0.0f;
    const float lean = (boss.state == InkBossState::IaiDash) ? (dir * 10.0f)
                     : ((boss.state == InkBossState::Stagger) ? (-dir * 8.0f) : 0.0f);
    const float bodyY = sy + bob + crouch;
    WinPlatform::DrawTriangle(sx - dir * 6.0f, bodyY - 30.0f,
                              sx - dir * (22.0f + sway), bodyY - 2.0f,
                              sx + dir * 4.0f, bodyY - 1.0f, cloakCol);
    WinPlatform::DrawTriangle(sx - dir * 4.0f, bodyY - 24.0f,
                              sx - dir * (26.0f - sway * 0.6f), bodyY - 8.0f,
                              sx - dir * 10.0f, bodyY - 12.0f, cloakCol);

    // Layered lamellar armor torso & pauldrons
    WinPlatform::DrawPolyQuad(
        sx - 11.0f + lean * 0.6f, bodyY - 31.0f, armorCol,
        sx + 11.0f + lean * 0.6f, bodyY - 31.0f, armorCol,
        sx + 15.0f, sy, armorCol,
        sx - 15.0f, sy, armorCol);
    WinPlatform::DrawQuad(sx - 13.0f + lean * 0.5f, bodyY - 18.0f, 26.0f, 2.5f, trimCol);
    WinPlatform::DrawQuad(sx - 14.0f + lean * 0.6f, bodyY - 28.0f, 28.0f, 3.0f, trimCol);
    // Electric-cyan cyber armor circuit veins
    WinPlatform::DrawQuad(sx - 12.0f + lean * 0.55f, bodyY - 22.5f, 24.0f, 1.1f, { 0.10f, 0.96f, 1.0f, 0.82f });
    WinPlatform::DrawQuad(sx - 1.0f + lean * 0.6f, bodyY - 30.0f, 2.0f, 22.0f, { 0.10f, 0.96f, 1.0f, 0.68f });
    // Broad shoulder pauldrons with cyan edge trim
    WinPlatform::DrawRotatedQuad(sx - 13.0f + lean * 0.7f, bodyY - 28.0f, 11.0f, 7.0f, -20.0f, armorCol);
    WinPlatform::DrawRotatedQuad(sx + 13.0f + lean * 0.7f, bodyY - 28.0f, 11.0f, 7.0f,  20.0f, armorCol);
    WinPlatform::DrawRotatedQuad(sx - 14.0f + lean * 0.7f, bodyY - 30.2f, 11.0f, 1.3f, -20.0f, { 0.10f, 0.96f, 1.0f, 0.86f });
    WinPlatform::DrawRotatedQuad(sx + 14.0f + lean * 0.7f, bodyY - 30.2f, 11.0f, 1.3f,  20.0f, { 0.10f, 0.96f, 1.0f, 0.86f });

    // Horned kabuto samurai helm & glowing crimson eyes
    const float hx = sx + lean;
    const float hy = bodyY - 36.0f;
    DrawInkCircleApprox(hx, hy, 14.0f, armorCol);
    WinPlatform::DrawQuad(hx - 10.0f, hy - 1.5f, 20.0f, 2.5f, trimCol);
    // Crescent demon horns
    WinPlatform::DrawTriangle(hx - 12.0f, hy - 4.0f, hx - 5.0f, hy - 3.0f, hx - 10.0f, hy - 18.0f, armorCol);
    WinPlatform::DrawTriangle(hx + 12.0f, hy - 4.0f, hx + 5.0f, hy - 3.0f, hx + 10.0f, hy - 18.0f, armorCol);
    WinPlatform::DrawTriangle(hx - 6.0f, hy - 5.0f, hx - 1.5f, hy - 6.0f, hx - 3.5f, hy - 13.0f, { 0.96f, 0.76f, 0.28f, 0.95f });
    WinPlatform::DrawTriangle(hx + 6.0f, hy - 5.0f, hx + 1.5f, hy - 6.0f, hx + 3.5f, hy - 13.0f, { 0.96f, 0.76f, 0.28f, 0.95f });
    // Glowing eyes
    WinPlatform::DrawQuad(hx + dir * 1.0f - 4.5f, hy - 1.0f, 3.6f, 2.0f, { 1.0f, 0.30f, 0.16f, 1.0f });
    WinPlatform::DrawQuad(hx + dir * 1.0f + 1.5f, hy - 1.0f, 3.6f, 2.0f, { 1.0f, 0.30f, 0.16f, 1.0f });

    // Towering odachi greatblade posed clearly per attack state
    float bAng = dir > 0.0f ? -36.0f : 216.0f;
    float bx = hx + dir * 12.0f;
    float by = bodyY - 22.0f;
    if (boss.state == InkBossState::IaiTelegraph) {
        bx = hx - dir * 10.0f; by = bodyY - 12.0f; bAng = dir > 0.0f ? 175.0f : 5.0f;
    } else if (boss.state == InkBossState::IaiDash) {
        bx = hx + dir * 18.0f; by = bodyY - 20.0f; bAng = dir > 0.0f ? 0.0f : 180.0f;
    } else if (boss.state == InkBossState::OrbTelegraph || boss.state == InkBossState::OrbFire) {
        bx = hx + dir * 8.0f; by = bodyY - 38.0f; bAng = -90.0f;
    } else if (boss.state == InkBossState::LeapRise || boss.state == InkBossState::LeapTelegraph || boss.state == InkBossState::LeapSlam) {
        bx = hx; by = bodyY - 10.0f; bAng = 90.0f;
    }
    WinPlatform::DrawRotatedQuad(bx, by, 44.0f, 5.2f, bAng, { 1.0f, 0.12f, 0.48f, 0.94f });
    WinPlatform::DrawRotatedQuad(bx, by, 41.0f, 2.8f, bAng, { 0.94f, 0.18f, 0.12f, 0.96f });
    WinPlatform::DrawRotatedQuad(bx, by, 38.0f, 1.8f, bAng, { 1.0f, 0.96f, 0.92f, 0.99f });
    // Guard cross-hilt
    WinPlatform::DrawRotatedQuad(bx - std::cos(bAng * kInkDegToRad) * 14.0f,
                                 by - std::sin(bAng * kInkDegToRad) * 14.0f,
                                 3.2f, 10.0f, bAng, { 0.96f, 0.76f, 0.28f, 0.98f });
}

void InkEngineRenderer::DrawInkBossPost(const InkBossState& boss, float globalTime, float camX, float camY) const {
    if (!boss.active || boss.state == InkBossState::Dying) return;
    const float sx = boss.x - camX;
    const float sy = boss.y - camY;

    auto drawSealArc = [&](float cx, float baseY, float spacing, const Color4& outerCol, const Color4& innerCol) {
        const int maxHp = std::max(1, boss.maxHp);
        for (int i = 0; i < maxHp; ++i) {
            const float u = (float)i - (float)(maxHp - 1) * 0.5f;
            const float fx = cx + u * spacing;
            const float fy = baseY - (3.5f - std::fabs(u) * 1.1f) * 1.4f + std::sin(globalTime * 4.3f + (float)i * 0.85f) * 2.1f;
            if (i < boss.hp) {
                DrawInkSoftHalo(fx, fy, 10.0f, { innerCol.r, innerCol.g, innerCol.b, 0.34f }, { innerCol.r, innerCol.g, innerCol.b, 0.0f }, 8);
                WinPlatform::DrawRotatedQuad(fx, fy, 9.2f, 9.2f, 45.0f, outerCol);
                WinPlatform::DrawRotatedQuad(fx, fy, 6.2f, 6.2f, 45.0f, innerCol);
                WinPlatform::DrawQuad(fx - 1.1f, fy - 1.1f, 2.2f, 2.2f, { 1.0f, 0.98f, 0.90f, 0.96f });
            } else {
                WinPlatform::DrawRotatedQuad(fx, fy, 6.8f, 6.8f, 45.0f, { 0.22f, 0.14f, 0.18f, 0.42f });
            }
        }
    };

    if (boss.bossType == 1) {
        const bool phase2 = (boss.hp <= 3);
        drawSealArc(sx, sy - 54.0f, 14.0f,
                    phase2 ? Color4{ 1.0f, 0.24f, 0.44f, 0.98f } : Color4{ 0.14f, 0.96f, 1.0f, 0.98f },
                    { 0.98f, 0.78f, 0.28f, 1.0f });
        if (boss.state == InkBossState::LaserTelegraph) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 46.0f);
            DrawInkSoftHalo(sx, sy + 18.0f, 22.0f * pulse, { 1.0f, 0.16f, 0.34f, 0.85f }, { 1.0f, 0.10f, 0.24f, 0.0f }, 12);
            DrawInkCircleApprox(sx, sy + 18.0f, 7.5f * pulse, { 1.0f, 0.94f, 0.86f, 0.98f });
        }
        return;
    }
    if (boss.bossType == 2) {
        drawSealArc(sx, sy - 64.0f, 12.5f, { 0.14f, 0.96f, 1.0f, 0.98f }, { 1.0f, 0.30f, 0.56f, 1.0f });
        if ((boss.state == InkBossState::FanGustCast || boss.state == InkBossState::FanVaultArc ||
             boss.state == InkBossState::FanCycloneCast) && boss.comboStep == 0) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 42.0f);
            WinPlatform::DrawRotatedQuad(sx, sy - 26.0f, 22.0f * pulse, 2.2f, 0.0f, { 1.0f, 0.96f, 0.90f, 0.98f });
            WinPlatform::DrawRotatedQuad(sx, sy - 26.0f, 2.2f, 22.0f * pulse, 0.0f, { 1.0f, 0.30f, 0.56f, 0.98f });
        }
        return;
    }
    if (boss.bossType == 3) {
        drawSealArc(sx, sy - 46.0f, 11.0f, { 0.90f, 0.44f, 1.0f, 0.98f }, { 0.98f, 0.80f, 0.30f, 1.0f });
        if (boss.state == InkBossState::CocoonBurst || boss.state == InkBossState::NeedleTelegraph) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 40.0f);
            WinPlatform::DrawRotatedQuad(sx, sy - 10.0f, 24.0f * pulse, 2.2f, 0.0f, { 1.0f, 0.96f, 1.0f, 0.98f });
            WinPlatform::DrawRotatedQuad(sx, sy - 10.0f, 2.2f, 24.0f * pulse, 0.0f, { 0.90f, 0.38f, 1.0f, 0.98f });
        }
        return;
    }
    if (boss.bossType == 4) {
        if (boss.state == InkBossState::WarpTelegraph) {
            const float tx = boss.targetX - camX;
            const float ty = boss.targetY - camY;
            drawSealArc(tx, ty - 74.0f, 12.0f, { 0.98f, 0.78f, 0.24f, 0.98f }, { 0.14f, 0.96f, 1.0f, 1.0f });
            const float pulse = 0.80f + 0.36f * std::sin(globalTime * 48.0f);
            WinPlatform::DrawRotatedQuad(tx, ty - 26.0f, 32.0f * pulse, 2.8f, 0.0f, { 1.0f, 0.98f, 0.86f, 1.0f });
            WinPlatform::DrawRotatedQuad(tx, ty - 26.0f, 2.8f, 32.0f * pulse, 0.0f, { 0.98f, 0.82f, 0.28f, 1.0f });
            WinPlatform::DrawRotatedQuad(tx, ty - 26.0f, 18.0f * pulse, 18.0f * pulse, 45.0f, { 0.14f, 0.96f, 1.0f, 0.55f });
            return;
        }
        drawSealArc(sx, sy - 74.0f, 12.0f, { 0.98f, 0.78f, 0.24f, 0.98f }, { 0.94f, 0.18f, 0.16f, 1.0f });
        if (boss.state == InkBossState::ComboTelegraph || boss.state == InkBossState::WaveCast) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 46.0f);
            WinPlatform::DrawRotatedQuad(sx, sy - 43.0f, 28.0f * pulse, 2.5f, 0.0f, { 1.0f, 0.98f, 0.84f, 1.0f });
            WinPlatform::DrawRotatedQuad(sx, sy - 43.0f, 2.5f, 28.0f * pulse, 0.0f, { 0.98f, 0.78f, 0.24f, 1.0f });
        }
        return;
    }
    if (boss.bossType == 5) {
        drawSealArc(sx, sy - 58.0f, 10.5f, { 1.0f, 0.24f, 0.72f, 0.98f }, { 0.98f, 0.84f, 0.28f, 1.0f });
        if (boss.state == InkBossState::SlotRoulette || boss.state == InkBossState::MagicianClap) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 42.0f);
            WinPlatform::DrawRotatedQuad(sx, sy - 14.0f, 24.0f * pulse, 2.2f, 0.0f, { 1.0f, 0.96f, 0.84f, 1.0f });
            WinPlatform::DrawRotatedQuad(sx, sy - 14.0f, 2.2f, 24.0f * pulse, 0.0f, { 1.0f, 0.24f, 0.72f, 1.0f });
        }
        return;
    }
    if (boss.bossType == 6) {
        const float sealY = (boss.hp <= 5) ? (sy - 56.0f) : (sy - 80.0f);
        drawSealArc(sx, sealY, 9.2f, { 1.0f, 0.50f, 0.16f, 0.98f }, { 0.14f, 0.96f, 1.0f, 1.0f });
        if (boss.state == InkBossState::SteamCharge || boss.state == InkBossState::BoilerMortar) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 44.0f);
            WinPlatform::DrawRotatedQuad(sx, sy - 42.0f, 26.0f * pulse, 2.4f, 0.0f, { 1.0f, 0.96f, 0.78f, 1.0f });
            WinPlatform::DrawRotatedQuad(sx, sy - 42.0f, 2.4f, 26.0f * pulse, 0.0f, { 1.0f, 0.44f, 0.12f, 1.0f });
        }
        return;
    }
    if (boss.bossType == 7) {
        drawSealArc(sx, sy - 66.0f, 8.6f, { 0.98f, 0.80f, 0.24f, 0.98f }, { 0.20f, 0.94f, 0.66f, 1.0f });
        if (boss.state == InkBossState::PlumeWhip || boss.state == InkBossState::MaskCarousel ||
            boss.state == InkBossState::CurtainDrop || boss.state == InkBossState::MarionetteFinale) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 42.0f);
            WinPlatform::DrawRotatedQuad(sx, sy - 18.0f, 26.0f * pulse, 2.2f, 0.0f, { 1.0f, 0.98f, 0.84f, 1.0f });
            WinPlatform::DrawRotatedQuad(sx, sy - 18.0f, 2.2f, 26.0f * pulse, 0.0f, { 0.20f, 0.94f, 0.66f, 1.0f });
        }
        return;
    }
    if (boss.bossType == 8) {
        drawSealArc(sx - 4.0f, sy - 134.0f, 9.6f, { 0.13f, 0.94f, 0.53f, 0.98f }, { 1.0f, 0.16f, 0.41f, 1.0f });
        if (boss.state == InkBossState::LotusLunge || boss.state == InkBossState::SeedBarrage ||
            boss.state == InkBossState::PetalBoomerang || boss.state == InkBossState::VineRumble) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 40.0f);
            WinPlatform::DrawRotatedQuad(sx - 4.0f, sy - 74.0f, 26.0f * pulse, 2.2f, 0.0f, { 1.0f, 0.96f, 0.80f, 1.0f });
            WinPlatform::DrawRotatedQuad(sx - 4.0f, sy - 74.0f, 2.2f, 26.0f * pulse, 0.0f, { 1.0f, 0.16f, 0.41f, 1.0f });
        }
        return;
    }
    if (boss.bossType == 9) {
        const float sealY = (boss.hp <= 4) ? (sy - 54.0f) : (sy - 126.0f);
        drawSealArc(sx, sealY, 9.0f, { 0.09f, 0.92f, 1.0f, 0.98f }, { 0.72f, 0.30f, 1.0f, 1.0f });
        if (boss.state == InkBossState::CannonSalvo || boss.state == InkBossState::JawLaser ||
            boss.state == InkBossState::MedusaGaze) {
            const float pulse = 0.75f + 0.35f * std::sin(globalTime * 42.0f);
            const float gy = (boss.hp <= 4) ? sy : (sy - 62.0f);
            WinPlatform::DrawRotatedQuad(sx - 18.0f, gy, 26.0f * pulse, 2.4f, 0.0f, { 0.94f, 1.0f, 1.0f, 1.0f });
            WinPlatform::DrawRotatedQuad(sx - 18.0f, gy, 2.4f, 26.0f * pulse, 0.0f, { 0.09f, 0.92f, 1.0f, 1.0f });
        }
        return;
    }
    if (boss.bossType == 10) {
        // Dual overhead mini-seals: Crimson diamonds above 赤刃, Cyan diamonds above 青鸢
        auto drawMiniSeals = [&](float cx, float cy, int curHp, int maxH, const Color4& rim, const Color4& fill) {
            const float sp = 8.4f;
            const float x0 = cx - (float)(maxH - 1) * sp * 0.5f;
            for (int i = 0; i < maxH; ++i) {
                const float x = x0 + (float)i * sp;
                const float y = cy + std::sin(globalTime * 4.2f + (float)i * 0.7f) * 1.4f;
                if (i < curHp) {
                    WinPlatform::DrawRotatedQuad(x, y, 6.4f, 6.4f, 45.0f, rim);
                    WinPlatform::DrawRotatedQuad(x, y, 4.0f, 4.0f, 45.0f, fill);
                } else {
                    WinPlatform::DrawRotatedQuad(x, y, 5.2f, 5.2f, 45.0f, { 0.30f, 0.30f, 0.36f, 0.36f });
                }
            }
        };
        if (boss.mainHp > 0) {
            drawMiniSeals(boss.x - camX, boss.y - camY - 56.0f, boss.mainHp, boss.mainMaxHp,
                          { 1.0f, 0.84f, 0.32f, 0.98f }, { 1.0f, 0.22f, 0.36f, 1.0f });
        }
        if (boss.twinActive && boss.twinHp > 0) {
            drawMiniSeals(boss.twinX - camX, boss.twinY - camY - 34.0f, boss.twinHp, boss.twinMaxHp,
                          { 1.0f, 0.84f, 0.32f, 0.98f }, { 0.18f, 0.96f, 1.0f, 1.0f });
        }
        return;
    }

    // 5 floating cinnabar-gold seals / ink wards arcing gracefully above the Boss's helm
    drawSealArc(sx, sy - 66.0f, 14.5f, { 0.98f, 0.78f, 0.28f, 0.98f }, { 0.90f, 0.16f, 0.12f, 1.0f });

    // Crisp Iai blade glint star warning (unmistakable parry/jump cue)
    if (boss.state == InkBossState::IaiTelegraph || boss.state == InkBossState::OrbTelegraph) {
        const float dir = boss.facingRight ? 1.0f : -1.0f;
        const float gx = sx + (boss.state == InkBossState::IaiTelegraph ? (-dir * 18.0f) : 0.0f);
        const float gy = sy - (boss.state == InkBossState::IaiTelegraph ? 14.0f : 52.0f);
        const float pulse = 0.75f + 0.35f * std::sin(globalTime * 42.0f);
        DrawInkSoftHalo(gx, gy, 18.0f * pulse, { 1.0f, 0.90f, 0.42f, 0.70f }, { 0.98f, 0.22f, 0.12f, 0.0f }, 12);
        WinPlatform::DrawRotatedQuad(gx, gy, 24.0f * pulse, 2.4f, 0.0f, { 1.0f, 0.98f, 0.86f, 0.98f });
        WinPlatform::DrawRotatedQuad(gx, gy, 2.4f, 24.0f * pulse, 0.0f, { 1.0f, 0.98f, 0.86f, 0.98f });
    }
}

bool InkEngineRenderer::FindFloorBelow(float wx, float footY, float maxDist, float& outFloorY,
                                       float* outEdgeA, float* outEdgeB) const {
    bool found = false;
    float bestY = footY + maxDist + 1.0f;
    float bestA = 0.0f, bestB = 0.0f;
    for (const auto& e : m_topEdges) {
        if (wx < e.a - 5.0f || wx > e.b + 5.0f) continue;
        if (e.fixedCoord < footY - 8.0f || e.fixedCoord > footY + maxDist) continue;
        if (e.fixedCoord < bestY) {
            bestY = e.fixedCoord;
            bestA = e.a;
            bestB = e.b;
            found = true;
        }
    }
    if (found) {
        outFloorY = bestY;
        if (outEdgeA) *outEdgeA = bestA;
        if (outEdgeB) *outEdgeB = bestB;
    }
    return found;
}

bool InkEngineRenderer::ComputeRimLight(float wx, float wy, bool skipHeroSelf,
                                        float& outDirX, float& outDirY,
                                        Color4& outCol, float& outStrength) const {
    float sumDx = 0.0f, sumDy = 0.0f;
    float sumR = 0.0f, sumG = 0.0f, sumB = 0.0f, sumW = 0.0f;
    float maxW = 0.0f;
    for (int i = 0; i < m_ctx.lightCount; ++i) {
        const InkPointLightInfo& l = m_ctx.lights[i];
        if (skipHeroSelf && l.isHeroSelf) continue;
        const float dx = l.wx - wx;
        const float dy = l.wy - wy;
        const float d = std::hypot(dx, dy);
        if (d < 14.0f || d >= l.radius || l.radius <= 1.0f) continue;
        const float f = 1.0f - d / l.radius;
        const float w = (f * f) * l.intensity;
        if (w <= 0.002f) continue;
        sumDx += (dx / d) * w;
        sumDy += (dy / d) * w;
        sumR += l.r * w;
        sumG += l.g * w;
        sumB += l.b * w;
        sumW += w;
        if (w > maxW) maxW = w;
    }
    if (sumW <= 0.02f) {
        outStrength = 0.0f;
        return false;
    }
    const float dirLen = std::hypot(sumDx, sumDy);
    if (dirLen < 0.001f) {
        outDirX = 0.0f;
        outDirY = -1.0f;
    } else {
        outDirX = sumDx / dirLen;
        outDirY = sumDy / dirLen;
    }
    outCol = { std::min(1.0f, sumR / sumW), std::min(1.0f, sumG / sumW), std::min(1.0f, sumB / sumW), 1.0f };
    outStrength = std::max(0.0f, std::min(1.0f, maxW * 1.15f + sumW * 0.22f));
    return (outStrength > 0.05f);
}

void InkEngineRenderer::DrawDynamicRimHighlights(float camX, float camY, float globalTime) const {
    if (m_ctx.lightCount <= 0) return;
    WinPlatform::SetAdditiveBlending(true);

    // 1. Directional 16-light Rim Lighting on Hero (kasa bamboo hat edge + lit cloak silhouette)
    if (m_ctx.heroAlive) {
        float dx = 0.0f, dy = 0.0f, str = 0.0f;
        Color4 rCol{};
        if (ComputeRimLight(m_ctx.heroX, m_ctx.heroY, true, dx, dy, rCol, str)) {
            const float sx = m_ctx.heroX - camX;
            const float sy = m_ctx.heroY - camY;
            const float side = (dx >= 0.0f) ? 1.0f : -1.0f;
            const float pulse = 0.90f + 0.10f * std::sin(globalTime * 7.5f);
            const float a = std::min(0.88f, str * 0.82f * pulse);
            const Color4 bright{ std::min(1.0f, rCol.r * 0.65f + 0.35f),
                                 std::min(1.0f, rCol.g * 0.65f + 0.35f),
                                 std::min(1.0f, rCol.b * 0.65f + 0.35f), a };
            const Color4 fadeZero{ rCol.r, rCol.g, rCol.b, 0.0f };

            // Lit kasa hat upper rim edge
            const float hatPeakX = sx;
            const float hatPeakY = sy - m_ctx.heroH * 0.56f;
            const float hatBrimX = sx + side * 12.0f;
            const float hatBrimY = sy - m_ctx.heroH * 0.24f;
            WinPlatform::DrawPolyQuad(
                hatPeakX, hatPeakY - 0.8f, bright,
                hatBrimX + side * 0.8f, hatBrimY - 0.4f, bright,
                hatBrimX - side * 1.4f, hatBrimY + 1.6f, fadeZero,
                hatPeakX, hatPeakY + 1.6f, fadeZero);

            // Lit cloak vertical edge highlight
            const float shX = sx + side * (m_ctx.heroW * 0.42f);
            const float shY0 = sy - m_ctx.heroH * 0.16f;
            const float shY1 = sy + m_ctx.heroH * 0.44f;
            WinPlatform::DrawPolyQuad(
                shX + side * 1.2f, shY0, bright,
                shX + side * 1.6f, shY1, { bright.r, bright.g, bright.b, a * 0.52f },
                shX - side * 1.6f, shY1, fadeZero,
                shX - side * 1.4f, shY0, fadeZero);

            // Subtle specular glint on lit brim tip
            DrawInkSoftHalo(hatBrimX, hatBrimY, 4.8f, { bright.r, bright.g, bright.b, a * 0.55f }, fadeZero, 8);
        }
    }

    // 2. Directional 16-light Rim Lighting on active Ink Bosses (Body A + Stage 28 Twin Body B)
    if (m_ctx.boss && m_ctx.boss->active && m_ctx.boss->state != InkBossState::Dying) {
        const InkBossState& bs = *m_ctx.boss;
        auto drawBossRimArc = [&](float bwx, float bwy, float rx, float ry) {
            float dx = 0.0f, dy = 0.0f, str = 0.0f;
            Color4 rCol{};
            if (!ComputeRimLight(bwx, bwy, false, dx, dy, rCol, str)) return;
            const float sx = bwx - camX;
            const float sy = bwy - camY;
            const float baseAng = std::atan2(dy, dx);
            const float a = std::min(0.84f, str * 0.78f);
            const Color4 bright{ std::min(1.0f, rCol.r * 0.65f + 0.35f),
                                 std::min(1.0f, rCol.g * 0.65f + 0.35f),
                                 std::min(1.0f, rCol.b * 0.65f + 0.35f), a };
            const Color4 fadeZero{ rCol.r, rCol.g, rCol.b, 0.0f };
            constexpr int kSegs = 6;
            const float span = 1.15f; // +/- ~66 deg lit hemisphere contour
            for (int i = 0; i < kSegs; ++i) {
                const float u0 = -1.0f + 2.0f * ((float)i / (float)kSegs);
                const float u1 = -1.0f + 2.0f * ((float)(i + 1) / (float)kSegs);
                const float a0 = baseAng + u0 * span;
                const float a1 = baseAng + u1 * span;
                const float w0 = std::max(0.0f, std::cos(u0 * 1.45f));
                const float w1 = std::max(0.0f, std::cos(u1 * 1.45f));
                const float ox0 = sx + std::cos(a0) * rx;
                const float oy0 = sy + std::sin(a0) * ry;
                const float ox1 = sx + std::cos(a1) * rx;
                const float oy1 = sy + std::sin(a1) * ry;
                const float ix0 = sx + std::cos(a0) * (rx - 3.6f);
                const float iy0 = sy + std::sin(a0) * (ry - 3.6f);
                const float ix1 = sx + std::cos(a1) * (rx - 3.6f);
                const float iy1 = sy + std::sin(a1) * (ry - 3.6f);
                WinPlatform::DrawPolyQuad(
                    ox0, oy0, { bright.r, bright.g, bright.b, a * w0 },
                    ox1, oy1, { bright.r, bright.g, bright.b, a * w1 },
                    ix1, iy1, fadeZero,
                    ix0, iy0, fadeZero);
            }
        };
        const bool aerialA = (bs.bossType == 1 || bs.bossType == 3 || bs.bossType == 5 ||
                              bs.bossType == 7 || (bs.bossType == 6 && bs.hp <= 5) ||
                              (bs.bossType == 9 && bs.hp <= 4));
        if (bs.bossType != 10 || bs.mainHp > 0) {
            const float cyA = (bs.bossType == 8) ? (bs.y - 68.0f)
                            : (bs.bossType == 9 && bs.hp > 4) ? (bs.y - 58.0f)
                            : (aerialA ? bs.y : (bs.y - 26.0f));
            const float rxA = (bs.bossType == 8 || bs.bossType == 9) ? 38.0f : 22.0f;
            const float ryA = (bs.bossType == 8 || bs.bossType == 9) ? 44.0f : 28.0f;
            drawBossRimArc(bs.x, cyA, rxA, ryA);
        }
        if (bs.bossType == 10 && bs.twinActive && bs.twinHp > 0) {
            drawBossRimArc(bs.twinX, bs.twinY, 21.0f, 19.0f);
        }
    }

    WinPlatform::SetAdditiveBlending(false);
}

void InkEngineRenderer::DrawInkBossKillFlash(const InkBossState& boss, float camX, float camY,
                                             float viewW, float viewH) const {
    const float t = 1.0f - std::max(0.0f, std::min(1.0f, boss.killFlashTimer / 0.44f));
    const float bx = boss.x - camX;
    const float by = ((boss.bossType == 8) ? (boss.y - 70.0f)
                    : (boss.bossType == 9) ? ((boss.hp <= 4) ? boss.y : (boss.y - 62.0f))
                    : ((boss.bossType == 1 || boss.bossType == 3 || boss.bossType == 5 ||
                        boss.bossType == 7 || (boss.bossType == 6 && boss.hp <= 5)) ? boss.y : (boss.y - 24.0f))) - camY;

    if (t < 0.16f) {
        // Opening negative-space Xuan-white blinding slash impact with cyan/crimson VHS cleave
        WinPlatform::DrawQuad(0.0f, 0.0f, viewW, viewH, { 0.98f, 0.97f, 0.94f, 0.96f });
        WinPlatform::DrawRotatedQuad(bx, by - 6.0f, viewW * 1.45f, 6.0f, -24.0f, { 0.08f, 0.96f, 1.0f, 0.98f });
        WinPlatform::DrawRotatedQuad(bx, by, viewW * 1.45f, 18.0f, -24.0f, { 0.04f, 0.04f, 0.05f, 1.0f });
        WinPlatform::DrawRotatedQuad(bx, by + 4.0f, viewW * 1.45f, 5.5f, -24.0f, { 1.0f, 0.14f, 0.54f, 1.0f });
    } else {
        // Deep charred-ink darkness split diagonally by chromatic cyan + crimson-magenta + Xuan-white cleave
        const float fade = (t < 0.72f) ? 1.0f : std::max(0.0f, 1.0f - (t - 0.72f) / 0.28f);
        WinPlatform::DrawQuad(0.0f, 0.0f, viewW, viewH, { 0.02f, 0.02f, 0.04f, 0.93f * fade });
        const float slashW = (1.0f - (t - 0.16f) * 0.75f);
        WinPlatform::DrawRotatedQuad(bx, by - 10.0f * slashW, viewW * 1.55f, std::max(4.0f, 18.0f * slashW), -24.0f, { 0.08f, 0.96f, 1.0f, 0.92f * fade });
        WinPlatform::DrawRotatedQuad(bx, by + 10.0f * slashW, viewW * 1.55f, std::max(4.0f, 18.0f * slashW), -24.0f, { 1.0f, 0.14f, 0.56f, 0.92f * fade });
        WinPlatform::DrawRotatedQuad(bx, by, viewW * 1.55f, std::max(6.0f, 30.0f * slashW), -24.0f, { 0.98f, 0.98f, 0.96f, 0.98f * fade });
        WinPlatform::DrawRotatedQuad(bx, by, viewW * 1.55f, std::max(2.6f, 10.0f * slashW), -24.0f, { 0.94f, 0.16f, 0.24f, 0.98f * fade });
        // Shattering cyan & cinnabar-gold seal shards radiating outward from the Boss
        for (int k = 0; k < 5; ++k) {
            const float ang = ((float)k * 1.2566f) + 0.35f;
            const float dist = (t - 0.16f) * 195.0f;
            const float fx = bx + std::cos(ang) * dist;
            const float fy = by + std::sin(ang) * dist;
            WinPlatform::DrawRotatedQuad(fx, fy, 11.0f * fade, 11.0f * fade, 45.0f + dist * 1.4f,
                                         (k & 1) ? Color4{ 0.10f, 0.96f, 1.0f, fade } : Color4{ 0.98f, 0.78f, 0.28f, fade });
            WinPlatform::DrawRotatedQuad(fx, fy, 7.0f * fade, 7.0f * fade, 45.0f + dist * 1.4f, { 1.0f, 0.16f, 0.44f, fade });
        }
    }
}

void InkEngineRenderer::DrawInkBurst(float x, float y, float size, float angleDeg, float alpha,
                                     const Color4& tint, float camX, float camY) const {
    const float sx = x - camX;
    const float sy = y - camY;
    if (m_burstTex != 0) {
        WinPlatform::SetAdditiveBlending(true);
        WinPlatform::DrawTexturedQuad(m_burstTex, sx - size * 0.5f, sy - size * 0.5f, size, size,
                                      0.0f, 0.0f, 1.0f, 1.0f,
                                      { tint.r, tint.g, tint.b, tint.a * alpha }, angleDeg);
        WinPlatform::SetAdditiveBlending(false);
    } else {
        WinPlatform::DrawRotatedQuad(sx, sy, size * 0.7f, 3.0f, angleDeg, { tint.r, tint.g, tint.b, alpha });
        WinPlatform::DrawRotatedQuad(sx, sy, 3.0f, size * 0.7f, angleDeg, { tint.r, tint.g, tint.b, alpha });
    }
}
