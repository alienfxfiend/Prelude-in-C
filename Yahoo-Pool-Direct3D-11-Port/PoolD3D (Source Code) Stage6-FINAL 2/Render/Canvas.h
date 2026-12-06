// =============================================================================
//  Canvas.h - drawing adapter used by the ported game drawing code (namespace gx)
//
//  Your original drawing functions were written against ID2D1RenderTarget: they create brushes and path
//  geometries, fill/draw through pointers, then Release() everything.  Re-writing 2,900 lines of that into
//  another style would risk changing the look, so the render classes keep the SAME call shapes and talk to
//  this adapter instead.  Nothing here touches Direct2D: a Canvas forwards every call to a gfx::IDrawContext
//  (the D3D11 renderer in the game, the software renderer in tests), brushes are gfx::Paint values,
//  geometries are gfx::Path objects, and Release() simply frees the small helper object.
// =============================================================================
#pragma once
#ifdef DrawText
#undef DrawText          // windows.h (UNICODE) renames DrawText -> DrawTextW; our drawing methods keep their names
#endif
#include <cmath>
#include <memory>
#include <string>
#include <vector>
#include "../Gfx/IDrawContext.h"

namespace gx {

using HR = long;
constexpr HR S_OK_ = 0;
inline bool Succeeded(HR hr) { return hr >= 0; }
inline bool Failed(HR hr) { return hr < 0; }

// ---------------------------------------------------------------- value types -----------------------
struct EllipseData { gfx::Vec2 point; float radiusX = 0, radiusY = 0; };
struct RoundedRectData { gfx::Rect rect; float radiusX = 0, radiusY = 0; };
struct Size { float width = 0, height = 0; };
inline gfx::Vec2 Point2F(float x, float y) { return gfx::Vec2(x, y); }
inline gfx::Rect RectF(float l, float t, float r, float b) { return gfx::Rect(l, t, r, b); }
inline Size SizeF(float w, float h) { return Size{ w, h }; }
inline EllipseData Ellipse(gfx::Vec2 c, float rx, float ry) { return EllipseData{ c, rx, ry }; }
inline RoundedRectData RoundedRect(const gfx::Rect& r, float rx, float ry) { return RoundedRectData{ r, rx, ry }; }

// colour helper with the same constructor forms as the original ColorF (components, 0xRRGGBB, named colour)
struct ColorF : gfx::Color {
    enum Enum : unsigned int { Black = 0x000000, Cyan = 0x00FFFF, DarkGray = 0xA9A9A9, DarkOrchid = 0x9932CC, Goldenrod = 0xDAA520, Gray = 0x808080, Green = 0x008000, LightCyan = 0xE0FFFF, LightGray = 0xD3D3D3, Lime = 0x00FF00, Orange = 0xFFA500, Purple = 0x800080, Red = 0xFF0000, Silver = 0xC0C0C0, White = 0xFFFFFF, Yellow = 0xFFFF00, Blue = 0x0000FF, Magenta = 0xFF00FF, Pink = 0xFFC0CB, Brown = 0xA52A2A, Gold = 0xFFD700, Navy = 0x000080, Teal = 0x008080, Maroon = 0x800000, Olive = 0x808000, Crimson = 0xDC143C, DodgerBlue = 0x1E90FF, ForestGreen = 0x228B22, DarkGreen = 0x006400, DarkBlue = 0x00008B, DarkRed = 0x8B0000, OrangeRed = 0xFF4500, SkyBlue = 0x87CEEB, Tan = 0xD2B48C, Violet = 0xEE82EE, Indigo = 0x4B0082, Transparent = 0x000000 };
    ColorF(float r, float g, float b, float a = 1.0f) : gfx::Color(r, g, b, a) {}
    ColorF(unsigned int rgb, float a = 1.0f) : gfx::Color(gfx::Color::FromRGB(rgb, a)) {}
    ColorF(Enum rgb, float a = 1.0f) : gfx::Color(gfx::Color::FromRGB(static_cast<unsigned int>(rgb), a)) {}
    ColorF(const gfx::Color& c) : gfx::Color(c) {}
};

struct Matrix3x2F {
    static gfx::Matrix3x2 Identity() { return gfx::Matrix3x2::Identity(); }
    static gfx::Matrix3x2 Translation(float x, float y) { return gfx::Matrix3x2::Translation(x, y); }
    static gfx::Matrix3x2 Scale(float sx, float sy, gfx::Vec2 c = {}) { return gfx::Matrix3x2::Scale(sx, sy, c); }
    static gfx::Matrix3x2 Scale(Size s, gfx::Vec2 c = {}) { return gfx::Matrix3x2::Scale(s.width, s.height, c); }
    static gfx::Matrix3x2 Rotation(float deg, gfx::Vec2 c = {}) { return gfx::Matrix3x2::Rotation(deg, c); }
};

enum FigureBegin { FIGURE_BEGIN_FILLED, FIGURE_BEGIN_HOLLOW };
enum FigureEnd { FIGURE_END_OPEN, FIGURE_END_CLOSED };
enum SweepDirection { SWEEP_DIRECTION_COUNTER_CLOCKWISE, SWEEP_DIRECTION_CLOCKWISE };
enum ArcSize { ARC_SIZE_SMALL, ARC_SIZE_LARGE };
enum AntialiasMode { ANTIALIAS_MODE_PER_PRIMITIVE, ANTIALIAS_MODE_ALIASED };
enum DashStyle { DASH_STYLE_SOLID, DASH_STYLE_DASH, DASH_STYLE_DOT, DASH_STYLE_DASH_DOT, DASH_STYLE_DASH_DOT_DOT, DASH_STYLE_CUSTOM };
enum CapStyle { CAP_STYLE_FLAT, CAP_STYLE_SQUARE, CAP_STYLE_ROUND, CAP_STYLE_TRIANGLE };
enum LineJoin { LINE_JOIN_MITER, LINE_JOIN_BEVEL, LINE_JOIN_ROUND, LINE_JOIN_MITER_OR_BEVEL };
enum TextAlignmentE { TEXT_ALIGNMENT_LEADING, TEXT_ALIGNMENT_TRAILING, TEXT_ALIGNMENT_CENTER };
enum ParagraphAlignmentE { PARAGRAPH_ALIGNMENT_NEAR, PARAGRAPH_ALIGNMENT_FAR, PARAGRAPH_ALIGNMENT_CENTER };
enum FontWeight { FONT_WEIGHT_NORMAL = 400, FONT_WEIGHT_BOLD = 700 };
enum FontStyle { FONT_STYLE_NORMAL, FONT_STYLE_OBLIQUE, FONT_STYLE_ITALIC };
enum FontStretch { FONT_STRETCH_NORMAL = 5 };
enum { BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR = 0, BITMAP_INTERPOLATION_MODE_LINEAR = 1 };

struct ArcSegment { gfx::Vec2 point; Size size; float rotationAngle = 0; SweepDirection sweepDirection = SWEEP_DIRECTION_CLOCKWISE; ArcSize arcSize = ARC_SIZE_SMALL; };
struct StrokeStyleProperties { CapStyle startCap = CAP_STYLE_FLAT, endCap = CAP_STYLE_FLAT, dashCap = CAP_STYLE_FLAT; LineJoin lineJoin = LINE_JOIN_MITER;
                               float miterLimit = 10.f; DashStyle dashStyle = DASH_STYLE_SOLID; float dashOffset = 0.f; };
inline StrokeStyleProperties StrokeStyleProperties_() { return StrokeStyleProperties(); }
struct LinearGradientBrushProperties { gfx::Vec2 startPoint, endPoint; };
struct RadialGradientBrushProperties { gfx::Vec2 center, gradientOriginOffset; float radiusX = 1, radiusY = 1; };
inline LinearGradientBrushProperties LinearGradientBrushProperties_(gfx::Vec2 s, gfx::Vec2 e) { return { s, e }; }
inline RadialGradientBrushProperties RadialGradientBrushProperties_(gfx::Vec2 c, gfx::Vec2 o, float rx, float ry) { return { c, o, rx, ry }; }

// ---------------------------------------------------------------- resources -------------------------
// All of these are tiny heap objects with the original lifetime protocol (create ... Release()).
struct Resource { virtual ~Resource() = default; void Release() { delete this; } };

struct Brush : Resource {
    gfx::Paint paint;
    // Brush transform: re-maps the gradient geometry (exact for linear gradients under any affine map, and for radial
    // gradients under translation / rotation / scaling of circular or axis-aligned gradients).
    void SetTransform(const gfx::Matrix3x2& m) {
        if (!m_hasBase) { m_base = paint; m_hasBase = true; }
        paint = m_base;
        if (m_base.kind == gfx::Paint::Kind::Linear) { paint.start = m.Apply(m_base.start); paint.end = m.Apply(m_base.end); }
        else if (m_base.kind == gfx::Paint::Kind::Radial) {
            gfx::Vec2 o = m_base.originOffset;
            paint.center = m.Apply(m_base.center);
            paint.originOffset = gfx::Vec2(o.x * m.m11 + o.y * m.m21, o.x * m.m12 + o.y * m.m22);
            paint.radiusX = m_base.radiusX * std::sqrt(m.m11 * m.m11 + m.m12 * m.m12);
            paint.radiusY = m_base.radiusY * std::sqrt(m.m21 * m.m21 + m.m22 * m.m22);
        }
    }
private:
    gfx::Paint m_base; bool m_hasBase = false;
public:
    void SetColor(const gfx::Color& c) { paint.color = c; }
    void SetOpacity(float o) { paint.opacity = o; }
    gfx::Color GetColor() const { return paint.color; }
    float GetOpacity() const { return paint.opacity; }
};
struct SolidBrush : Brush {};
struct LinearBrush : Brush {
    void SetStartPoint(gfx::Vec2 p) { paint.start = p; }
    void SetEndPoint(gfx::Vec2 p) { paint.end = p; }
};
struct RadialBrush : Brush {
    void SetCenter(gfx::Vec2 p) { paint.center = p; }
    void SetGradientOriginOffset(gfx::Vec2 p) { paint.originOffset = p; }
    void SetRadiusX(float r) { paint.radiusX = r; }
    void SetRadiusY(float r) { paint.radiusY = r; }
};
struct StopCollection : Resource { std::vector<gfx::GradientStop> stops; };
struct StrokeStyleObj : Resource { gfx::StrokeStyle style; };
struct Bitmap : Resource { std::shared_ptr<gfx::Texture> texture; };

struct TextFormatObj : Resource {
    gfx::TextFormat fmt;
    TextAlignmentE ta = TEXT_ALIGNMENT_LEADING; ParagraphAlignmentE pa = PARAGRAPH_ALIGNMENT_NEAR;
    TextAlignmentE GetTextAlignment() const { return ta; }
    ParagraphAlignmentE GetParagraphAlignment() const { return pa; }
    HR SetTextAlignment(TextAlignmentE a) { ta = a; fmt.textAlign = a == TEXT_ALIGNMENT_CENTER ? gfx::TextAlign::Center : a == TEXT_ALIGNMENT_TRAILING ? gfx::TextAlign::Trailing : gfx::TextAlign::Leading; return 0; }
    HR SetParagraphAlignment(ParagraphAlignmentE a) { pa = a; fmt.paraAlign = a == PARAGRAPH_ALIGNMENT_CENTER ? gfx::ParaAlign::Center : a == PARAGRAPH_ALIGNMENT_FAR ? gfx::ParaAlign::Far : gfx::ParaAlign::Near; return 0; }
};
struct TextFactory {                                   // was IDWriteFactory (only CreateTextFormat was used)
    HR CreateTextFormat(const wchar_t* family, void* /*collection*/, int weight, int style, int /*stretch*/, float size,
                        const wchar_t* /*locale*/, TextFormatObj** out) {
        auto* t = new TextFormatObj(); t->fmt.family = family; t->fmt.size = size; t->fmt.bold = weight >= FONT_WEIGHT_BOLD; t->fmt.italic = style != FONT_STYLE_NORMAL;
        *out = t; return 0;
    }
};

struct GeometrySink;
struct PathGeometry : Resource {
    gfx::Path path;
    HR Open(GeometrySink** sink);
};
struct GeometrySink : Resource {
    PathGeometry* geom = nullptr;
    void BeginFigure(gfx::Vec2 p, FigureBegin) { geom->path.BeginFigure(p); }
    void AddLine(gfx::Vec2 p) { geom->path.LineTo(p); }
    void AddLines(const gfx::Vec2* pts, unsigned n) { for (unsigned i = 0; i < n; ++i) geom->path.LineTo(pts[i]); }
    void AddArc(const ArcSegment* a) { AddArc(*a); }
    void AddArc(const ArcSegment& a) { geom->path.ArcTo(a.point, a.size.width, a.size.height, a.rotationAngle, a.sweepDirection == SWEEP_DIRECTION_CLOCKWISE, a.arcSize == ARC_SIZE_LARGE); }
    void EndFigure(FigureEnd e) { geom->path.EndFigure(e == FIGURE_END_CLOSED); }
    HR Close() { return 0; }
};
inline HR PathGeometry::Open(GeometrySink** sink) { auto* s = new GeometrySink(); s->geom = this; *sink = s; return 0; }

struct Factory {                                       // was ID2D1Factory
    HR CreatePathGeometry(PathGeometry** out) { *out = new PathGeometry(); return 0; }
    HR CreateStrokeStyle(const StrokeStyleProperties* p, const float* dashes, unsigned count, StrokeStyleObj** out) {
        auto* s = new StrokeStyleObj();
        s->style.startCap = p->startCap == CAP_STYLE_ROUND ? gfx::CapStyle::Round : p->startCap == CAP_STYLE_SQUARE ? gfx::CapStyle::Square : gfx::CapStyle::Flat;
        s->style.endCap = p->endCap == CAP_STYLE_ROUND ? gfx::CapStyle::Round : p->endCap == CAP_STYLE_SQUARE ? gfx::CapStyle::Square : gfx::CapStyle::Flat;
        s->style.dashCap = p->dashCap == CAP_STYLE_ROUND ? gfx::CapStyle::Round : p->dashCap == CAP_STYLE_SQUARE ? gfx::CapStyle::Square : gfx::CapStyle::Flat;
        s->style.join = p->lineJoin == LINE_JOIN_ROUND ? gfx::JoinStyle::Round : p->lineJoin == LINE_JOIN_BEVEL ? gfx::JoinStyle::Bevel : gfx::JoinStyle::Miter;
        s->style.miterLimit = p->miterLimit; s->style.dashOffset = p->dashOffset;
        switch (p->dashStyle) { case DASH_STYLE_DASH: s->style.dash = gfx::DashStyle::Dash; break; case DASH_STYLE_DOT: s->style.dash = gfx::DashStyle::Dot; break;
                                case DASH_STYLE_DASH_DOT: s->style.dash = gfx::DashStyle::DashDot; break; case DASH_STYLE_DASH_DOT_DOT: s->style.dash = gfx::DashStyle::DashDotDot; break;
                                case DASH_STYLE_CUSTOM: s->style.dash = gfx::DashStyle::Custom; s->style.customDashes.assign(dashes, dashes + count); break; default: break; }
        *out = s; return 0;
    }
};

template <class T> inline void SafeRelease(T** p) { if (p && *p) { (*p)->Release(); *p = nullptr; } }

// ---------------------------------------------------------------- the render target ------------------
class Canvas {
public:
    explicit Canvas(gfx::IDrawContext& ctx) : m_(ctx) {}
    gfx::IDrawContext& Context() { return m_; }

    Size GetSize() const { return Size{ m_.LogicalWidth(), m_.LogicalHeight() }; }
    void SetTransform(const gfx::Matrix3x2& m) { m_.SetTransform(m); }
    void GetTransform(gfx::Matrix3x2* m) const { *m = m_.GetTransform(); }
    void PushAxisAlignedClip(const gfx::Rect& r, AntialiasMode = ANTIALIAS_MODE_PER_PRIMITIVE) { m_.PushClip(r); }
    void PopAxisAlignedClip() { m_.PopClip(); }

    // ---- resource creation ----
    HR CreateSolidColorBrush(const gfx::Color& c, SolidBrush** out) { auto* b = new SolidBrush(); b->paint = gfx::Paint::Solid(c); *out = b; return 0; }
    HR CreateGradientStopCollection(const gfx::GradientStop* stops, unsigned n, StopCollection** out) { auto* s = new StopCollection(); s->stops.assign(stops, stops + n); *out = s; return 0; }
    HR CreateLinearGradientBrush(const LinearGradientBrushProperties& p, StopCollection* sc, LinearBrush** out) {
        auto* b = new LinearBrush(); b->paint.kind = gfx::Paint::Kind::Linear; b->paint.start = p.startPoint; b->paint.end = p.endPoint; Assign(b->paint, sc); *out = b; return 0; }
    HR CreateRadialGradientBrush(const RadialGradientBrushProperties& p, StopCollection* sc, RadialBrush** out) {
        auto* b = new RadialBrush(); b->paint.kind = gfx::Paint::Kind::Radial; b->paint.center = p.center; b->paint.originOffset = p.gradientOriginOffset;
        b->paint.radiusX = p.radiusX; b->paint.radiusY = p.radiusY; Assign(b->paint, sc); *out = b; return 0; }

    // ---- drawing (same call shapes as ID2D1RenderTarget) ----
    void FillEllipse(const EllipseData& e, Brush* b) { m_.FillEllipse(e.point, e.radiusX, e.radiusY, b->paint); }
    void FillEllipse(const EllipseData* e, Brush* b) { FillEllipse(*e, b); }
    void DrawEllipse(const EllipseData& e, Brush* b, float w = 1.f, StrokeStyleObj* s = nullptr) { m_.DrawEllipse(e.point, e.radiusX, e.radiusY, b->paint, w, s ? &s->style : nullptr); }
    void DrawEllipse(const EllipseData* e, Brush* b, float w = 1.f, StrokeStyleObj* s = nullptr) { DrawEllipse(*e, b, w, s); }
    void FillRectangle(const gfx::Rect& r, Brush* b) { m_.FillRect(r, b->paint); }
    void FillRectangle(const gfx::Rect* r, Brush* b) { m_.FillRect(*r, b->paint); }
    void DrawRectangle(const gfx::Rect& r, Brush* b, float w = 1.f, StrokeStyleObj* s = nullptr) { m_.DrawRect(r, b->paint, w, s ? &s->style : nullptr); }
    void DrawRectangle(const gfx::Rect* r, Brush* b, float w = 1.f, StrokeStyleObj* s = nullptr) { DrawRectangle(*r, b, w, s); }
    void FillRoundedRectangle(const RoundedRectData& r, Brush* b) { m_.FillRoundedRect(r.rect, r.radiusX, r.radiusY, b->paint); }
    void FillRoundedRectangle(const RoundedRectData* r, Brush* b) { FillRoundedRectangle(*r, b); }
    void DrawRoundedRectangle(const RoundedRectData& r, Brush* b, float w = 1.f, StrokeStyleObj* s = nullptr) { m_.DrawRoundedRect(r.rect, r.radiusX, r.radiusY, b->paint, w, s ? &s->style : nullptr); }
    void DrawRoundedRectangle(const RoundedRectData* r, Brush* b, float w = 1.f, StrokeStyleObj* s = nullptr) { DrawRoundedRectangle(*r, b, w, s); }
    void DrawLine(gfx::Vec2 a, gfx::Vec2 c, Brush* b, float w = 1.f, StrokeStyleObj* s = nullptr) { m_.DrawLine(a, c, b->paint, w, s ? &s->style : nullptr); }
    void FillGeometry(PathGeometry* g, Brush* b, Brush* = nullptr) { if (g && b) m_.FillPath(g->path, b->paint, gfx::FillRule::EvenOdd); }
    void DrawGeometry(PathGeometry* g, Brush* b, float w = 1.f, StrokeStyleObj* s = nullptr) { if (g && b) m_.DrawPath(g->path, b->paint, w, s ? &s->style : nullptr); }
    void DrawBitmap(Bitmap* bmp, const gfx::Rect& dest, float opacity = 1.f, int interpolation = BITMAP_INTERPOLATION_MODE_LINEAR, const gfx::Rect* src = nullptr) {
        if (bmp && bmp->texture) m_.DrawBitmap(*bmp->texture, dest, opacity, src, interpolation == BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR ? gfx::BitmapFilter::Nearest : gfx::BitmapFilter::Linear); }
    void DrawBitmap(Bitmap* bmp, const gfx::Rect* dest, float opacity = 1.f, int interpolation = BITMAP_INTERPOLATION_MODE_LINEAR, const gfx::Rect* src = nullptr) { DrawBitmap(bmp, *dest, opacity, interpolation, src); }
    void DrawText(const wchar_t* text, unsigned len, TextFormatObj* fmt, const gfx::Rect& layout, Brush* b, int = 0, int = 0) {
        if (text && fmt && b) m_.DrawText(std::wstring(text, len), fmt->fmt, layout, b->paint); }
    void DrawTextW(const wchar_t* text, unsigned len, TextFormatObj* fmt, const gfx::Rect& layout, Brush* b, int o = 0, int m = 0) { DrawText(text, len, fmt, layout, b, o, m); }
    void DrawText(const wchar_t* text, unsigned len, TextFormatObj* fmt, const gfx::Rect* layout, Brush* b, int o = 0, int m = 0) { DrawText(text, len, fmt, *layout, b, o, m); }
    void DrawTextW(const wchar_t* text, unsigned len, TextFormatObj* fmt, const gfx::Rect* layout, Brush* b, int o = 0, int m = 0) { DrawText(text, len, fmt, *layout, b, o, m); }

private:
    static void Assign(gfx::Paint& p, StopCollection* sc) {
        p.stopCount = 0;
        if (!sc) return;
        for (const auto& s : sc->stops) if (p.stopCount < gfx::Paint::kMaxStops) p.stops[p.stopCount++] = s;
    }
    gfx::IDrawContext& m_;
};

} // namespace gx
