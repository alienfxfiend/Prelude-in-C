// =============================================================================
//  Geometry.h - CPU tessellation helpers (platform independent, unit-testable)
//  Everything here outputs plain triangle lists (3 Vec2 per triangle).
// =============================================================================
#pragma once
#include "GfxTypes.h"

namespace gfx {

using TriList = std::vector<Vec2>;   // every 3 entries = one triangle

// Circle/ellipse outline as a closed polygon (no repeated end point).
void BuildEllipsePolygon(Vec2 c, float rx, float ry, std::vector<Vec2>& out);

// Rounded-rectangle outline (clockwise on screen, no repeated end point).
void BuildRoundedRectPolygon(const Rect& r, float rx, float ry, std::vector<Vec2>& out);

// Triangle fan around a convex polygon's centroid (works for any star-shaped poly).
void TriangulateFan(const std::vector<Vec2>& poly, TriList& out);

// Thick polyline -> triangles. Handles caps, joins and dashes per StrokeStyle.
void BuildStroke(const std::vector<Vec2>& pts, bool closed, float width,
                 const StrokeStyle& style, TriList& out);

// Split a polyline into dash sub-polylines (pattern values are in stroke widths).
void BuildDashes(const std::vector<Vec2>& pts, bool closed, float width,
                 const StrokeStyle& style, std::vector<std::vector<Vec2>>& out);

// Even/odd + non-zero point-in-path tests (used by the stencil-free CPU fallbacks and tests).
bool PointInPolygon(const std::vector<Vec2>& poly, Vec2 p);

float SignedArea(const std::vector<Vec2>& poly);
float TriListArea(const TriList& t);

} // namespace gfx
