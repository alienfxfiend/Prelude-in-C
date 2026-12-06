// =============================================================================
//  IDrawContext.h - the 2D drawing surface every renderer in the game draws to.
//  Implemented by gfx::Renderer (Direct3D 11) and gfx::SoftRenderer (CPU, used by tests and screenshots),
//  so the game's drawing code is backend independent.  All coordinates are LOGICAL (1024 x 700 by default).
// =============================================================================
#pragma once
#ifdef DrawText
#undef DrawText          // windows.h (UNICODE) renames DrawText -> DrawTextW; our drawing methods keep their names
#endif
#include <string>
#include <vector>
#include "GfxTypes.h"
#include "Texture.h"

namespace gfx {

class IDrawContext {
public:
    virtual ~IDrawContext() = default;

    virtual float LogicalWidth() const = 0;
    virtual float LogicalHeight() const = 0;

    virtual void      SetTransform(const Matrix3x2& m) = 0;
    virtual Matrix3x2 GetTransform() const = 0;
    virtual void      PushClip(const Rect& r) = 0;
    virtual void      PopClip() = 0;

    virtual void FillRect(const Rect& r, const Paint& p) = 0;
    virtual void DrawRect(const Rect& r, const Paint& p, float width = 1.f, const StrokeStyle* s = nullptr) = 0;
    virtual void FillRoundedRect(const Rect& r, float rx, float ry, const Paint& p) = 0;
    virtual void DrawRoundedRect(const Rect& r, float rx, float ry, const Paint& p, float width = 1.f, const StrokeStyle* s = nullptr) = 0;
    virtual void FillEllipse(Vec2 c, float rx, float ry, const Paint& p) = 0;
    virtual void DrawEllipse(Vec2 c, float rx, float ry, const Paint& p, float width = 1.f, const StrokeStyle* s = nullptr) = 0;
    virtual void DrawLine(Vec2 a, Vec2 b, const Paint& p, float width = 1.f, const StrokeStyle* s = nullptr) = 0;
    virtual void FillPath(const Path& path, const Paint& p, FillRule rule = FillRule::EvenOdd) = 0;
    virtual void DrawPath(const Path& path, const Paint& p, float width = 1.f, const StrokeStyle* s = nullptr) = 0;
    virtual void FillPolygon(const std::vector<Vec2>& pts, const Paint& p, FillRule rule = FillRule::EvenOdd) = 0;
    virtual void DrawPolyline(const std::vector<Vec2>& pts, bool closed, const Paint& p, float width = 1.f, const StrokeStyle* s = nullptr) = 0;
    virtual void DrawBitmap(const Texture& t, const Rect& dest, float opacity = 1.f, const Rect* srcPixels = nullptr,
                            BitmapFilter filter = BitmapFilter::Linear) = 0;
    virtual void DrawText(const std::wstring& text, const TextFormat& fmt, const Rect& layout, const Paint& p) = 0;
    virtual Vec2 MeasureText(const std::wstring& text, const TextFormat& fmt, float maxWidth = 0.f) = 0;
};

} // namespace gfx
