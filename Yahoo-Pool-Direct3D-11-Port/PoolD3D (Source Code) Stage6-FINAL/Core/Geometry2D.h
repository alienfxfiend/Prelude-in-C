// =============================================================================
//  Geometry2D.h - small geometry helpers used by physics, rules and AI
//  (verbatim logic from the original GetDistance / PointToLineSegmentDistanceSq / ...)
// =============================================================================
#pragma once
#include <algorithm>
#include <cmath>
#include "../Gfx/GfxTypes.h"

namespace pool {

inline float GetDistanceSq(float x1, float y1, float x2, float y2) {
    float dx = x2 - x1, dy = y2 - y1;
    return dx * dx + dy * dy;
}
inline float GetDistance(float x1, float y1, float x2, float y2) { return std::sqrt(GetDistanceSq(x1, y1, x2, y2)); }

// squared distance from point p to segment ab
inline float PointToLineSegmentDistanceSq(gfx::Vec2 p, gfx::Vec2 a, gfx::Vec2 b) {
    float l2 = GetDistanceSq(a.x, a.y, b.x, b.y);
    if (l2 == 0.0f) return GetDistanceSq(p.x, p.y, a.x, a.y);        // segment is a point
    float t = ((p.x - a.x) * (b.x - a.x) + (p.y - a.y) * (b.y - a.y)) / l2;
    t = std::max(0.0f, std::min(1.0f, t));
    gfx::Vec2 projection(a.x + t * (b.x - a.x), a.y + t * (b.y - a.y));
    return GetDistanceSq(p.x, p.y, projection.x, projection.y);
}

inline bool LineSegmentIntersection(gfx::Vec2 p1, gfx::Vec2 p2, gfx::Vec2 p3, gfx::Vec2 p4, gfx::Vec2& intersection) {
    float denominator = (p4.y - p3.y) * (p2.x - p1.x) - (p4.x - p3.x) * (p2.y - p1.y);
    if (std::fabs(denominator) < 1e-6) return false;                  // parallel / collinear
    float ua = ((p4.x - p3.x) * (p1.y - p3.y) - (p4.y - p3.y) * (p1.x - p3.x)) / denominator;
    float ub = ((p2.x - p1.x) * (p1.y - p3.y) - (p2.y - p1.y) * (p1.x - p3.x)) / denominator;
    if (ua >= 0.0f && ua <= 1.0f && ub >= 0.0f && ub <= 1.0f) {
        intersection.x = p1.x + ua * (p2.x - p1.x);
        intersection.y = p1.y + ua * (p2.y - p1.y);
        return true;
    }
    return false;
}

inline bool PointInTriangle(const gfx::Vec2& p, const gfx::Vec2& a, const gfx::Vec2& b, const gfx::Vec2& c) {
    float dX = p.x - c.x, dY = p.y - c.y;
    float dX21 = c.x - b.x, dY12 = b.y - c.y;
    float D = dY12 * (a.x - c.x) + dX21 * (a.y - c.y);
    float s = dY12 * dX + dX21 * dY;
    float t = (c.y - a.y) * dX + (a.x - c.x) * dY;
    if (D < 0) return (s <= 0) && (t <= 0) && (s + t >= D);
    return (s >= 0) && (t >= 0) && (s + t <= D);
}

} // namespace pool
