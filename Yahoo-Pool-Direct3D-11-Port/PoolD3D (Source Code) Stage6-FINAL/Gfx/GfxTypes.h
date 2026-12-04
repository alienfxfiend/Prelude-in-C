// =============================================================================
//  GfxTypes.h  -  Stage 1 of the Direct2D -> Direct3D 11 / OOP conversion
//  Plain value types shared by the renderer and the game code.
//  Field names deliberately match D2D1_POINT_2F / D2D1_RECT_F / D2D1_COLOR_F
//  / D2D1_MATRIX_3X2_F so that porting the old draw code is a mechanical
//  rename (D2D1_POINT_2F -> gfx::Vec2, D2D1_RECT_F -> gfx::Rect ...).
//  No Windows or D3D headers in here: this file is platform independent.
// =============================================================================
#pragma once
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace gfx {

constexpr float kPi = 3.14159265358979323846f;

// ---------------------------------------------------------------- Vec2 ------
struct Vec2 {
    float x = 0.f, y = 0.f;
    Vec2() = default;
    Vec2(float x_, float y_) : x(x_), y(y_) {}
};
inline Vec2  operator+(Vec2 a, Vec2 b) { return { a.x + b.x, a.y + b.y }; }
inline Vec2  operator-(Vec2 a, Vec2 b) { return { a.x - b.x, a.y - b.y }; }
inline Vec2  operator*(Vec2 a, float s) { return { a.x * s, a.y * s }; }
inline Vec2  operator*(float s, Vec2 a) { return { a.x * s, a.y * s }; }
inline float Dot(Vec2 a, Vec2 b)   { return a.x * b.x + a.y * b.y; }
inline float Cross(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }
inline float Length(Vec2 a)        { return std::sqrt(a.x * a.x + a.y * a.y); }
inline Vec2  Normalized(Vec2 a) {
    float l = Length(a);
    return l > 1e-12f ? Vec2{ a.x / l, a.y / l } : Vec2{ 0.f, 0.f };
}
inline Vec2 Perp(Vec2 a) { return { -a.y, a.x }; }   // 90 degree rotation

// --------------------------------------------------------------- Color ------
struct Color {
    float r = 0.f, g = 0.f, b = 0.f, a = 1.f;
    Color() = default;
    Color(float r_, float g_, float b_, float a_ = 1.f) : r(r_), g(g_), b(b_), a(a_) {}
    // 0xRRGGBB, same convention as D2D1::ColorF(0xRRGGBB, alpha)
    static Color FromRGB(uint32_t rgb, float alpha = 1.f) {
        return Color(((rgb >> 16) & 0xFF) / 255.f, ((rgb >> 8) & 0xFF) / 255.f,
                     (rgb & 0xFF) / 255.f, alpha);
    }
    static Color Black(float a = 1.f) { return Color(0, 0, 0, a); }
    static Color White(float a = 1.f) { return Color(1, 1, 1, a); }
};

// ---------------------------------------------------------------- Rect ------
struct Rect {
    float left = 0.f, top = 0.f, right = 0.f, bottom = 0.f;
    Rect() = default;
    Rect(float l, float t, float r, float b) : left(l), top(t), right(r), bottom(b) {}
    float Width()  const { return right - left; }
    float Height() const { return bottom - top; }
    Vec2  Center() const { return { (left + right) * 0.5f, (top + bottom) * 0.5f }; }
};

// ------------------------------------------------------------ Matrix3x2 -----
// Row-vector convention, identical to D2D:  x' = x*m11 + y*m21 + dx
//                                           y' = x*m12 + y*m22 + dy
// (A * B) means "apply A first, then B", exactly like D2D1::Matrix3x2F.
struct Matrix3x2 {
    float m11 = 1.f, m12 = 0.f, m21 = 0.f, m22 = 1.f, dx = 0.f, dy = 0.f;

    static Matrix3x2 Identity() { return {}; }
    static Matrix3x2 Translation(float x, float y) { Matrix3x2 m; m.dx = x; m.dy = y; return m; }
    static Matrix3x2 Scale(float sx, float sy, Vec2 c = {}) {
        Matrix3x2 m; m.m11 = sx; m.m22 = sy;
        m.dx = c.x - c.x * sx; m.dy = c.y - c.y * sy; return m;
    }
    // Angle in DEGREES, same sign convention as D2D1::Matrix3x2F::Rotation.
    static Matrix3x2 Rotation(float deg, Vec2 c = {}) {
        float a = deg * kPi / 180.f, s = std::sin(a), co = std::cos(a);
        Matrix3x2 m; m.m11 = co; m.m12 = s; m.m21 = -s; m.m22 = co;
        m.dx = c.x - c.x * co + c.y * s;
        m.dy = c.y - c.x * s - c.y * co;
        return m;
    }
    Vec2 Apply(Vec2 p) const {
        return { p.x * m11 + p.y * m21 + dx, p.x * m12 + p.y * m22 + dy };
    }
    Matrix3x2 operator*(const Matrix3x2& o) const {
        Matrix3x2 r;
        r.m11 = m11 * o.m11 + m12 * o.m21;
        r.m12 = m11 * o.m12 + m12 * o.m22;
        r.m21 = m21 * o.m11 + m22 * o.m21;
        r.m22 = m21 * o.m12 + m22 * o.m22;
        r.dx  = dx  * o.m11 + dy  * o.m21 + o.dx;
        r.dy  = dx  * o.m12 + dy  * o.m22 + o.dy;
        return r;
    }
    bool IsTranslationOnly() const {
        return std::fabs(m11 - 1.f) < 1e-6f && std::fabs(m22 - 1.f) < 1e-6f &&
               std::fabs(m12) < 1e-6f && std::fabs(m21) < 1e-6f;
    }
};

// --------------------------------------------------------------- Paint ------
// A Paint replaces ID2D1SolidColorBrush / ID2D1LinearGradientBrush /
// ID2D1RadialGradientBrush.  It is a cheap value type (no COM, no device
// resource), so you can build one on the stack anywhere in the draw code and
// it can never go stale after a device reset.
struct GradientStop {
    float position = 0.f;
    Color color;
};

struct Paint {
    enum class Kind : uint8_t { Solid, Linear, Radial };
    static constexpr int kMaxStops = 8;

    Kind  kind = Kind::Solid;
    Color color{ 0, 0, 0, 1 };      // Solid colour
    float opacity = 1.f;            // == ID2D1Brush::SetOpacity

    Vec2  start, end;               // Linear: gradient axis
    Vec2  center, originOffset;     // Radial: centre + gradient-origin offset
    float radiusX = 1.f, radiusY = 1.f;

    GradientStop stops[kMaxStops];
    int stopCount = 0;

    Paint() = default;
    Paint(const Color& c) : color(c) {}            // implicit: FillRect(r, Color(...)) works

    static Paint Solid(const Color& c, float opacity = 1.f) {
        Paint p; p.color = c; p.opacity = opacity; return p;
    }
    static Paint LinearGradient(Vec2 s, Vec2 e, std::initializer_list<GradientStop> st) {
        Paint p; p.kind = Kind::Linear; p.start = s; p.end = e; p.Assign(st); return p;
    }
    static Paint RadialGradient(Vec2 center, Vec2 originOffset, float rx, float ry,
                                std::initializer_list<GradientStop> st) {
        Paint p; p.kind = Kind::Radial; p.center = center; p.originOffset = originOffset;
        p.radiusX = rx; p.radiusY = ry; p.Assign(st); return p;
    }
    // For stops that are built at runtime (e.g. in a loop).
    void AddStop(float pos, const Color& c) {
        if (stopCount < kMaxStops) stops[stopCount++] = { pos, c };
    }
    Paint WithOpacity(float o) const { Paint p = *this; p.opacity = o; return p; }

private:
    void Assign(std::initializer_list<GradientStop> st) {
        stopCount = 0;
        for (const auto& s : st) if (stopCount < kMaxStops) stops[stopCount++] = s;
    }
};

// ---------------------------------------------------------- StrokeStyle -----
enum class CapStyle  : uint8_t { Flat, Square, Round };
enum class JoinStyle : uint8_t { Miter, Bevel, Round };
enum class DashStyle : uint8_t { Solid, Dash, Dot, DashDot, DashDotDot, Custom };

struct StrokeStyle {
    CapStyle  startCap = CapStyle::Flat;
    CapStyle  endCap   = CapStyle::Flat;
    CapStyle  dashCap  = CapStyle::Flat;
    JoinStyle join     = JoinStyle::Miter;
    float     miterLimit = 10.f;
    DashStyle dash     = DashStyle::Solid;
    float     dashOffset = 0.f;                // in multiples of stroke width
    std::vector<float> customDashes;           // on,off,on,off.. in multiples of width

    static StrokeStyle RoundCaps() {
        StrokeStyle s; s.startCap = s.endCap = s.dashCap = CapStyle::Round; s.join = JoinStyle::Round; return s;
    }
    static StrokeStyle Dashed() { StrokeStyle s; s.dash = DashStyle::Dash; return s; }
};

// ----------------------------------------------------------------- Path -----
// Replaces ID2D1PathGeometry + ID2D1GeometrySink.  Curves are flattened to
// polylines as they are added, so a Path is just plain data.
class Path {
public:
    struct Contour {
        std::vector<Vec2> pts;
        bool closed = false;
    };

    void Clear() { m_contours.clear(); m_open = false; }
    bool Empty() const { return m_contours.empty(); }

    void BeginFigure(Vec2 p);
    void LineTo(Vec2 p);
    void QuadraticTo(Vec2 c, Vec2 e);
    void CubicTo(Vec2 c1, Vec2 c2, Vec2 e);
    // Same parameters as D2D1_ARC_SEGMENT (SVG endpoint arc).
    void ArcTo(Vec2 end, float rx, float ry, float rotationDeg, bool sweepClockwise, bool largeArc);
    void EndFigure(bool close);

    // Convenience builders
    void AddPolygon(const std::vector<Vec2>& pts, bool close = true);
    void AddEllipse(Vec2 c, float rx, float ry);
    void AddRect(const Rect& r);

    const std::vector<Contour>& Contours() const { return m_contours; }
    bool Bounds(Rect& out) const;

private:
    std::vector<Contour> m_contours;
    bool m_open = false;
};

enum class FillRule : uint8_t { EvenOdd, NonZero };

// ---------------------------------------------------------------- Text ------
enum class TextAlign : uint8_t { Leading, Center, Trailing };     // DWRITE_TEXT_ALIGNMENT_*
enum class ParaAlign : uint8_t { Near, Center, Far };             // DWRITE_PARAGRAPH_ALIGNMENT_*

struct TextFormat {
    std::wstring family = L"Segoe UI";
    float        size   = 16.f;            // em height in pixels (== DWrite size at 96 dpi)
    bool         bold   = false;
    bool         italic = false;
    TextAlign    textAlign = TextAlign::Leading;
    ParaAlign    paraAlign = ParaAlign::Near;
    bool         wrap   = true;            // word wrap inside the layout rect (DirectWrite default)
};

} // namespace gfx
