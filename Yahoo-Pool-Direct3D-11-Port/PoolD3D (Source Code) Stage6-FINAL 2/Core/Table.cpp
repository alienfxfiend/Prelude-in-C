#include "Table.h"
#include "Geometry2D.h"
#include <algorithm>
#include <cmath>

namespace pool {

Table::Table() { BuildRim(); BuildMasks(); }

// ---- cushion segments (12 vertices of the inner rim, exactly as in the original) ----
void Table::BuildRim() {
    using V = gfx::Vec2;
    const V v[12] = {
        /*0*/  V(TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + CHAMFER_SIZE),
        /*1*/  V(TABLE_LEFT + CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS),
        /*2*/  V(TABLE_RIGHT - CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS),
        /*3*/  V(TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + CHAMFER_SIZE),
        /*4*/  V(TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_BOTTOM - CHAMFER_SIZE),
        /*5*/  V(TABLE_RIGHT - CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS),
        /*6*/  V(TABLE_LEFT + CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS),
        /*7*/  V(TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_BOTTOM - CHAMFER_SIZE),
        /*8*/  V(TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 - CHAMFER_SIZE / 2),
        /*9*/  V(TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 + CHAMFER_SIZE / 2),
        /*10*/ V(TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 + CHAMFER_SIZE / 2),
        /*11*/ V(TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 - CHAMFER_SIZE / 2),
    };
    m_rim = { Segment{ v[1], v[2] },    // top rail
              Segment{ v[2], v[3] },    // top-right V
              Segment{ v[3], v[11] },   // right rail (top part)
              Segment{ v[11], v[10] },  // right rail (middle, straight)
              Segment{ v[10], v[4] },   // right rail (bottom part)
              Segment{ v[4], v[5] },    // bottom-right V
              Segment{ v[5], v[6] },    // bottom rail
              Segment{ v[6], v[7] },    // bottom-left V
              Segment{ v[7], v[9] },    // left rail (bottom part)
              Segment{ v[9], v[8] },    // left rail (middle, straight)
              Segment{ v[8], v[0] },    // left rail (top part)
              Segment{ v[0], v[1] } };  // top-left V
}

bool Table::FindFirstRailIntersection(gfx::Vec2 start, gfx::Vec2 end, gfx::Vec2& outIntersection) const {
    float minHitDistSq = -1.0f;
    bool foundHit = false;
    gfx::Vec2 currentIntersection;
    for (int j = 0; j < 12; ++j) {
        if (LineSegmentIntersection(start, end, m_rim[j][0], m_rim[j][1], currentIntersection)) {
            float distSq = GetDistanceSq(start.x, start.y, currentIntersection.x, currentIntersection.y);
            if (!foundHit || distSq < minHitDistSq) {
                minHitDistSq = distSq;
                outIntersection = currentIntersection;
                foundHit = true;
            }
        }
    }
    return foundHit;
}

float Table::DistanceToNearestRail(float x, float y) {
    float distLeft = x - (TABLE_LEFT + INNER_RIM_THICKNESS);
    float distRight = (TABLE_RIGHT - INNER_RIM_THICKNESS) - x;
    float distTop = y - (TABLE_TOP + INNER_RIM_THICKNESS);
    float distBottom = (TABLE_BOTTOM - INNER_RIM_THICKNESS) - y;
    float nearest = std::min(std::min(distLeft, distRight), std::min(distTop, distBottom));
    return std::max(nearest, 0.0f);
}

// ---- pocket masks -----------------------------------------------------------------
// Per-pocket local canvas, pocket centred in it, 1 pixel per world unit:
//   unified "keyhole" = filled circle (visual radius) + V-shaped triangle cut towards the table.
namespace {
struct Tri { gfx::Vec2 a, b, c; };

Tri PocketVTriangle(int i, float cx, float cy, float d) {
    gfx::Vec2 tip, b1, b2;
    if (i == 1)      { tip = { cx, cy + d };     b1 = { cx - d, cy };     b2 = { cx + d, cy }; }      // top-middle, opens down
    else if (i == 4) { tip = { cx, cy - d };     b1 = { cx + d, cy };     b2 = { cx - d, cy }; }      // bottom-middle, opens up
    else if (i == 0) { tip = { cx + d, cy + d }; b1 = { cx, cy + d };     b2 = { cx + d, cy }; }      // top-left
    else if (i == 2) { tip = { cx - d, cy + d }; b1 = { cx - d, cy };     b2 = { cx, cy + d }; }      // top-right
    else if (i == 3) { tip = { cx + d, cy - d }; b1 = { cx + d, cy };     b2 = { cx, cy - d }; }      // bottom-left
    else             { tip = { cx - d, cy - d }; b1 = { cx, cy - d };     b2 = { cx - d, cy }; }      // bottom-right
    return { tip, b1, b2 };
}
} // namespace

void Table::BuildMasks() {
    const float maxPocketRadius = std::max(CORNER_HOLE_VISUAL_RADIUS, MIDDLE_HOLE_VISUAL_RADIUS);
    m_maskSize = static_cast<int>((maxPocketRadius + BALL_RADIUS) * 2.5f);     // same canvas size as the original
    const int W = m_maskSize;
    const float cx = W / 2.0f, cy = W / 2.0f;
    constexpr int N = 8;                                                       // supersamples per axis
    m_masks.assign(6, std::vector<uint8_t>(size_t(W) * W, 0));

    for (int p = 0; p < 6; ++p) {
        const float r = GetPocketVisualRadius(p);
        const Tri tri = PocketVTriangle(p, cx, cy, CHAMFER_SIZE);
        for (int y = 0; y < W; ++y) {
            for (int x = 0; x < W; ++x) {
                int inCircle = 0, inTri = 0;
                for (int sy = 0; sy < N; ++sy) {
                    for (int sx = 0; sx < N; ++sx) {
                        gfx::Vec2 s(float(x) + (sx + 0.5f) / N, float(y) + (sy + 0.5f) / N);
                        float dx = s.x - cx, dy = s.y - cy;
                        if (dx * dx + dy * dy <= r * r) ++inCircle;
                        if (PointInTriangle(s, tri.a, tri.b, tri.c)) ++inTri;
                    }
                }
                // two separate source-over fills of the same opaque brush: alpha = 1-(1-a1)(1-a2)
                float a1 = float(inCircle) / (N * N), a2 = float(inTri) / (N * N);
                float alpha = 1.0f - (1.0f - a1) * (1.0f - a2);
                unsigned a8 = unsigned(alpha * 255.0f + 0.5f);
                m_masks[p][size_t(y) * W + x] = (a8 > POCKET_ALPHA_THRESHOLD) ? 1 : 0;
            }
        }
    }
}

// Verbatim semantics of IsBallTouchingPocketMask_D2D (ball centre mapped into the pocket's local mask).
bool Table::IsBallTouchingPocketMask(const Ball& b, int pocketIndex) const {
    if (pocketIndex < 0 || pocketIndex >= (int)m_masks.size()) return false;
    if (m_maskSize <= 0) return false;
    const std::vector<uint8_t>& mask = m_masks[pocketIndex];
    if (mask.empty()) return false;

    float ballMaskX = (b.x - pocketPositions[pocketIndex].x) + (m_maskSize / 2.0f);
    float ballMaskY = (b.y - pocketPositions[pocketIndex].y) + (m_maskSize / 2.0f);
    float radiusInPixels = BALL_RADIUS;

    int startX = std::max(0, static_cast<int>(ballMaskX - radiusInPixels));
    int endX   = std::min(m_maskSize - 1, static_cast<int>(ballMaskX + radiusInPixels));
    int startY = std::max(0, static_cast<int>(ballMaskY - radiusInPixels));
    int endY   = std::min(m_maskSize - 1, static_cast<int>(ballMaskY + radiusInPixels));

    for (int y = startY; y <= endY; ++y) {
        int rowBase = y * m_maskSize;
        for (int x = startX; x <= endX; ++x) {
            if (mask[rowBase + x] > 0) {
                float dx = (float)x - ballMaskX, dy = (float)y - ballMaskY;
                if (dx * dx + dy * dy < radiusInPixels * radiusInPixels) return true;
            }
        }
    }
    return false;
}

} // namespace pool
