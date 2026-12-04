// =============================================================================
//  ViewTransform.h - resolution independence (pure math, platform independent)
//
//  The game keeps ALL of its logic and layout in one fixed LOGICAL space
//  (1024 x 700, exactly what your original code uses).  A ViewLayout maps that
//  logical canvas onto whatever physical window / screen size is in use.
//
//    Fit         uniform scale, centred, letterbox / pillarbox bars (default)
//    IntegerFit  like Fit but snapped to whole-number scales when >= 1x (pixel-exact)
//    Stretch     fills the whole window, non-uniform (distorts on odd aspects)
//
//  Everything is vector based, so higher resolutions stay perfectly sharp.
// =============================================================================
#pragma once
#include "GfxTypes.h"
#include <algorithm>

namespace gfx {

enum class ScaleMode : uint8_t { Fit, IntegerFit, Stretch };

struct ViewLayout {
    float logicalW = 1024.f, logicalH = 700.f;
    int   physW = 1024, physH = 700;
    float scaleX = 1.f, scaleY = 1.f;
    Rect  viewport;                 // where the logical canvas lands, in physical pixels
    Matrix3x2 logicalToPhysical;    // scale + offset

    static ViewLayout Compute(float lw, float lh, int pw, int ph, ScaleMode mode) {
        ViewLayout v;
        v.logicalW = std::max(1.f, lw); v.logicalH = std::max(1.f, lh);
        v.physW = std::max(1, pw);      v.physH = std::max(1, ph);
        float sx = float(v.physW) / v.logicalW, sy = float(v.physH) / v.logicalH;
        if (mode == ScaleMode::Stretch) {
            v.scaleX = sx; v.scaleY = sy;
            v.viewport = Rect(0.f, 0.f, float(v.physW), float(v.physH));
        } else {
            float s = std::min(sx, sy);
            if (mode == ScaleMode::IntegerFit && s >= 1.f) s = std::floor(s);
            v.scaleX = v.scaleY = s;
            float w = std::floor(v.logicalW * s + 0.5f), h = std::floor(v.logicalH * s + 0.5f);
            w = std::min(w, float(v.physW)); h = std::min(h, float(v.physH));
            float x = std::floor((float(v.physW) - w) * 0.5f), y = std::floor((float(v.physH) - h) * 0.5f);
            v.viewport = Rect(x, y, x + w, y + h);
        }
        v.logicalToPhysical = Matrix3x2::Scale(v.scaleX, v.scaleY) * Matrix3x2::Translation(v.viewport.left, v.viewport.top);
        return v;
    }

    Vec2 ToLogical(Vec2 p) const  { return { (p.x - viewport.left) / scaleX, (p.y - viewport.top) / scaleY }; }
    Vec2 ToPhysical(Vec2 p) const { return { p.x * scaleX + viewport.left, p.y * scaleY + viewport.top }; }
    bool InsideCanvas(Vec2 physical) const {
        return physical.x >= viewport.left && physical.x < viewport.right && physical.y >= viewport.top && physical.y < viewport.bottom;
    }
    // The ENTIRE window expressed in logical units (bigger than 0,0,logicalW,logicalH when bars exist).
    // Draw backgrounds into this rect if you want them to fill the bars.
    Rect VisibleLogical() const {
        Vec2 a = ToLogical({ 0.f, 0.f }), b = ToLogical({ float(physW), float(physH) });
        return Rect(a.x, a.y, b.x, b.y);
    }
    // Average physical pixels per logical unit (used to size glyphs crisply).
    float UniformScale() const { return std::sqrt(scaleX * scaleY); }
};

} // namespace gfx
