// =============================================================================
//  Table.h - static table geometry: pocket masks, cushion (rim) segments
//
//  REPLACES CreatePocketMasks_D2D / IsBallTouchingPocketMask_D2D.  The masks used
//  to be rendered with Direct2D into a WIC bitmap; they are now rasterised on the
//  CPU (8x8 supersampling, same circle + V-cut triangle, same alpha threshold),
//  so physics no longer needs any graphics API and is unit-testable.
// =============================================================================
#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include "Constants.h"
#include "Types.h"

namespace pool {

class Table {
public:
    Table();                                         // builds the 6 pocket masks + rim segments

    // pixel-perfect: does the ball overlap any "pocket" pixel of pocket p? (original semantics)
    bool IsBallTouchingPocketMask(const Ball& b, int pocketIndex) const;

    // the 12 cushion line segments (inner rim with the V-cuts at the pockets)
    using Segment = std::array<gfx::Vec2, 2>;
    const std::array<Segment, 12>& RimSegments() const { return m_rim; }

    // first intersection of the segment start->end with the cushion segments (was FindFirstRailIntersection)
    bool FindFirstRailIntersection(gfx::Vec2 start, gfx::Vec2 end, gfx::Vec2& outIntersection) const;

    // distance from (x,y) to the nearest playable cushion line
    static float DistanceToNearestRail(float x, float y);

    int MaskSize() const { return m_maskSize; }
    const std::vector<uint8_t>& Mask(int p) const { return m_masks[p]; }

private:
    void BuildMasks();
    void BuildRim();

    int m_maskSize = 0;
    std::vector<std::vector<uint8_t>> m_masks;       // 6 masks, m_maskSize^2 bytes (0/1)
    std::array<Segment, 12> m_rim;
};

} // namespace pool
