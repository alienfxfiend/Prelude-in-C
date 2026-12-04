#include "SoftRenderer.h"
#include "Geometry.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace gfx {

// ---------------------------------------------------------------- embedded font ------------------
namespace {
struct SoftGlyph { int code, w, h, bx, by, adv, offset; };
#include "SoftFontData.inc"
struct FontRef { const SoftGlyph* g; const uint8_t* px; int asc, height; };
FontRef FontFor(const TextFormat& f) {
    return f.bold ? FontRef{ kBoldGlyphs, kBoldPixels, kBoldAscent, kBoldHeight } : FontRef{ kRegularGlyphs, kRegularPixels, kRegularAscent, kRegularHeight };
}
const SoftGlyph* GlyphOf(const FontRef& f, wchar_t ch) { int c = (ch >= 32 && ch < 127) ? ch : '?'; return &f.g[c - 32]; }
}

// ---------------------------------------------------------------- setup ---------------------------
SoftRenderer::SoftRenderer(int lw, int lh, float scale, int ss)
    : m_logicalW(float(lw)), m_logicalH(float(lh)), m_scale(scale), m_w(int(lw * scale)), m_h(int(lh * scale)), m_ss(std::max(1, ss)) {
    m_px.assign(size_t(m_w) * m_h * 4, 0.f);
    m_clip.push_back({ 0, 0, m_w, m_h });
}

void SoftRenderer::Clear(const Color& c) {
    for (size_t i = 0; i < m_px.size(); i += 4) { m_px[i] = c.r * c.a; m_px[i + 1] = c.g * c.a; m_px[i + 2] = c.b * c.a; m_px[i + 3] = c.a; }
}

Color SoftRenderer::PixelAt(int x, int y) const {
    if (x < 0 || y < 0 || x >= m_w || y >= m_h) return {};
    const float* p = &m_px[(size_t(y) * m_w + x) * 4];
    float a = p[3];
    return a > 1e-6f ? Color(p[0] / a, p[1] / a, p[2] / a, a) : Color(0, 0, 0, 0);
}

void SoftRenderer::PushClip(const Rect& r) {
    Matrix3x2 xf = Xf();
    Vec2 c[4] = { xf.Apply({ r.left, r.top }), xf.Apply({ r.right, r.top }), xf.Apply({ r.right, r.bottom }), xf.Apply({ r.left, r.bottom }) };
    float l = c[0].x, t = c[0].y, rr = c[0].x, b = c[0].y;
    for (int i = 1; i < 4; ++i) { l = std::min(l, c[i].x); t = std::min(t, c[i].y); rr = std::max(rr, c[i].x); b = std::max(b, c[i].y); }
    IRect cur = m_clip.back();
    IRect n{ std::max(cur.l, int(std::floor(l))), std::max(cur.t, int(std::floor(t))), std::min(cur.r, int(std::ceil(rr))), std::min(cur.b, int(std::ceil(b))) };
    if (n.r < n.l) n.r = n.l;
    if (n.b < n.t) n.b = n.t;
    m_clip.push_back(n);
}
void SoftRenderer::PopClip() { if (m_clip.size() > 1) m_clip.pop_back(); }

// ---------------------------------------------------------------- paint -------------------------
Color SoftRenderer::EvalPaint(const Paint& p, Vec2 local) const {
    auto premult = [](Color c, float op) { float a = c.a * op; return Color(c.r * a, c.g * a, c.b * a, a); };
    if (p.kind == Paint::Kind::Solid || p.stopCount == 0) return premult(p.color, p.opacity);
    float t;
    if (p.kind == Paint::Kind::Linear) {
        Vec2 d = p.end - p.start; float l2 = Dot(d, d);
        t = l2 > 1e-8f ? Dot(local - p.start, d) / l2 : 0.f;
    } else {
        float irx = 1.f / std::max(p.radiusX, 1e-4f), iry = 1.f / std::max(p.radiusY, 1e-4f);
        Vec2 o(p.originOffset.x * irx, p.originOffset.y * iry);
        float ol = Length(o); if (ol > 0.999f) o = o * (0.999f / ol);
        Vec2 q((local.x - p.center.x) * irx, (local.y - p.center.y) * iry);
        Vec2 d = q - o; float a = Dot(d, d), od = Dot(o, d);
        float disc = od * od + a * (1.f - Dot(o, o)), denom = std::sqrt(std::max(disc, 0.f)) - od;
        t = denom > 1e-6f ? a / denom : 0.f;
    }
    t = std::min(1.f, std::max(0.f, t));
    GradientStop st[Paint::kMaxStops]; int n = p.stopCount;
    for (int i = 0; i < n; ++i) st[i] = p.stops[i];
    std::stable_sort(st, st + n, [](const GradientStop& a, const GradientStop& b) { return a.position < b.position; });
    Color c;
    if (t <= st[0].position) c = st[0].color;
    else if (t >= st[n - 1].position) c = st[n - 1].color;
    else {
        int i = 0; while (i + 1 < n && t > st[i + 1].position) ++i;
        float span = st[i + 1].position - st[i].position, f = span > 1e-6f ? (t - st[i].position) / span : 1.f;
        const Color& A = st[i].color; const Color& B = st[i + 1].color;
        c = Color(A.r + (B.r - A.r) * f, A.g + (B.g - A.g) * f, A.b + (B.b - A.b) * f, A.a + (B.a - A.a) * f);
    }
    return premult(c, p.opacity);
}

void SoftRenderer::Blend(int x, int y, const Color& s, float cov) {
    float* d = &m_px[(size_t(y) * m_w + x) * 4];
    float inv = 1.f - s.a * cov;
    d[0] = s.r * cov + d[0] * inv; d[1] = s.g * cov + d[1] * inv; d[2] = s.b * cov + d[2] * inv; d[3] = s.a * cov + d[3] * inv;
}

// ---------------------------------------------------------------- masks -------------------------
SoftRenderer::Mask SoftRenderer::NewMask(float minx, float miny, float maxx, float maxy) const {
    Mask m; IRect c = m_clip.back();
    int x0 = std::max(c.l, int(std::floor(minx))), y0 = std::max(c.t, int(std::floor(miny)));
    int x1 = std::min(c.r, int(std::ceil(maxx))), y1 = std::min(c.b, int(std::ceil(maxy)));
    if (x1 <= x0 || y1 <= y0) return m;
    m.x0 = x0; m.y0 = y0; m.w = x1 - x0; m.h = y1 - y0; m.empty = false;
    m.bits.assign(size_t(m.w) * m_ss * m.h * m_ss, 0);
    return m;
}

void SoftRenderer::MaskTriangle(Mask& m, Vec2 a, Vec2 b, Vec2 c) const {
    if (m.empty) return;
    const int S = m_ss, sw = m.w * S, sh = m.h * S;
    float minx = std::min({ a.x, b.x, c.x }), maxx = std::max({ a.x, b.x, c.x }), miny = std::min({ a.y, b.y, c.y }), maxy = std::max({ a.y, b.y, c.y });
    int sx0 = std::max(0, int(std::floor((minx - m.x0) * S))), sx1 = std::min(sw - 1, int(std::ceil((maxx - m.x0) * S)));
    int sy0 = std::max(0, int(std::floor((miny - m.y0) * S))), sy1 = std::min(sh - 1, int(std::ceil((maxy - m.y0) * S)));
    float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (std::fabs(area) < 1e-9f) return;
    float sgn = area > 0 ? 1.f : -1.f;
    for (int sy = sy0; sy <= sy1; ++sy) {
        float py = m.y0 + (sy + 0.5f) / S;
        for (int sx = sx0; sx <= sx1; ++sx) {
            float px = m.x0 + (sx + 0.5f) / S;
            float w0 = ((b.x - a.x) * (py - a.y) - (b.y - a.y) * (px - a.x)) * sgn;
            float w1 = ((c.x - b.x) * (py - b.y) - (c.y - b.y) * (px - b.x)) * sgn;
            float w2 = ((a.x - c.x) * (py - c.y) - (a.y - c.y) * (px - c.x)) * sgn;
            if (w0 >= 0 && w1 >= 0 && w2 >= 0) m.bits[size_t(sy) * sw + sx] = 1;
        }
    }
}

void SoftRenderer::MaskTriList(Mask& m, const std::vector<Vec2>& tris) const {
    Matrix3x2 xf = Xf();
    for (size_t i = 0; i + 2 < tris.size(); i += 3) MaskTriangle(m, xf.Apply(tris[i]), xf.Apply(tris[i + 1]), xf.Apply(tris[i + 2]));
}

void SoftRenderer::MaskContours(Mask& m, const std::vector<std::vector<Vec2>>& contours, FillRule rule) const {
    if (m.empty) return;
    const int S = m_ss, sw = m.w * S, sh = m.h * S;
    struct X { float x; int dir; };
    std::vector<X> xs;
    for (int sy = 0; sy < sh; ++sy) {
        float py = m.y0 + (sy + 0.5f) / S;
        xs.clear();
        for (const auto& c : contours) {
            size_t n = c.size();
            for (size_t i = 0; i < n; ++i) {
                Vec2 p = c[i], q = c[(i + 1) % n];
                if (p.y == q.y) continue;
                int dir = (p.y < q.y) ? 1 : -1;
                float y0 = std::min(p.y, q.y), y1 = std::max(p.y, q.y);
                if (py < y0 || py >= y1) continue;
                float t = (py - p.y) / (q.y - p.y);
                xs.push_back({ p.x + t * (q.x - p.x), dir });
            }
        }
        if (xs.size() < 2) continue;
        std::sort(xs.begin(), xs.end(), [](const X& a, const X& b) { return a.x < b.x; });
        int wind = 0;
        for (size_t i = 0; i + 1 < xs.size(); ++i) {
            wind += xs[i].dir;
            bool inside = (rule == FillRule::EvenOdd) ? (((i + 1) & 1) == 1) : (wind != 0);
            if (!inside) continue;
            int sxa = std::max(0, int(std::ceil((xs[i].x - m.x0) * S - 0.5f))), sxb = std::min(sw, int(std::ceil((xs[i + 1].x - m.x0) * S - 0.5f)));
            for (int sx = sxa; sx < sxb; ++sx) m.bits[size_t(sy) * sw + sx] = 1;
        }
    }
}

void SoftRenderer::Resolve(const Mask& m, const Paint& p) {
    if (m.empty) return;
    Matrix3x2 xf = Xf();
    float det = xf.m11 * xf.m22 - xf.m12 * xf.m21;
    if (std::fabs(det) < 1e-12f) return;
    Matrix3x2 inv; inv.m11 = xf.m22 / det; inv.m12 = -xf.m12 / det; inv.m21 = -xf.m21 / det; inv.m22 = xf.m11 / det;
    inv.dx = -(xf.dx * inv.m11 + xf.dy * inv.m21); inv.dy = -(xf.dx * inv.m12 + xf.dy * inv.m22);
    const int S = m_ss, sw = m.w * S; const float norm = 1.f / float(S * S);
    for (int y = 0; y < m.h; ++y)
        for (int x = 0; x < m.w; ++x) {
            int cnt = 0;
            for (int sy = 0; sy < S; ++sy) for (int sx = 0; sx < S; ++sx) cnt += m.bits[size_t(y * S + sy) * sw + x * S + sx];
            if (!cnt) continue;
            Vec2 local = inv.Apply({ m.x0 + x + 0.5f, m.y0 + y + 0.5f });
            Blend(m.x0 + x, m.y0 + y, EvalPaint(p, local), cnt * norm);
        }
}

void SoftRenderer::FillLocalTris(const std::vector<Vec2>& tris, const Paint& p) {
    if (tris.empty()) return;
    Matrix3x2 xf = Xf();
    float minx = 1e30f, miny = 1e30f, maxx = -1e30f, maxy = -1e30f;
    for (const Vec2& v : tris) { Vec2 d = xf.Apply(v); minx = std::min(minx, d.x); maxx = std::max(maxx, d.x); miny = std::min(miny, d.y); maxy = std::max(maxy, d.y); }
    Mask m = NewMask(minx, miny, maxx + 1.f, maxy + 1.f);
    MaskTriList(m, tris);
    Resolve(m, p);
}

// ---------------------------------------------------------------- primitives ---------------------
void SoftRenderer::FillRect(const Rect& r, const Paint& p) {
    FillLocalTris({ { r.left, r.top }, { r.right, r.top }, { r.right, r.bottom }, { r.left, r.top }, { r.right, r.bottom }, { r.left, r.bottom } }, p);
}
void SoftRenderer::DrawRect(const Rect& r, const Paint& p, float w, const StrokeStyle* s) {
    DrawPolyline({ { r.left, r.top }, { r.right, r.top }, { r.right, r.bottom }, { r.left, r.bottom } }, true, p, w, s);
}
void SoftRenderer::FillRoundedRect(const Rect& r, float rx, float ry, const Paint& p) {
    std::vector<Vec2> poly; BuildRoundedRectPolygon(r, rx, ry, poly); TriList t; TriangulateFan(poly, t); FillLocalTris(t, p);
}
void SoftRenderer::DrawRoundedRect(const Rect& r, float rx, float ry, const Paint& p, float w, const StrokeStyle* s) {
    std::vector<Vec2> poly; BuildRoundedRectPolygon(r, rx, ry, poly); DrawPolyline(poly, true, p, w, s);
}
void SoftRenderer::FillEllipse(Vec2 c, float rx, float ry, const Paint& p) {
    std::vector<Vec2> poly; BuildEllipsePolygon(c, rx, ry, poly); TriList t; TriangulateFan(poly, t); FillLocalTris(t, p);
}
void SoftRenderer::DrawEllipse(Vec2 c, float rx, float ry, const Paint& p, float w, const StrokeStyle* s) {
    std::vector<Vec2> poly; BuildEllipsePolygon(c, rx, ry, poly); DrawPolyline(poly, true, p, w, s);
}
void SoftRenderer::DrawLine(Vec2 a, Vec2 b, const Paint& p, float w, const StrokeStyle* s) { DrawPolyline({ a, b }, false, p, w, s); }
void SoftRenderer::DrawPolyline(const std::vector<Vec2>& pts, bool closed, const Paint& p, float w, const StrokeStyle* s) {
    StrokeStyle def; TriList t; BuildStroke(pts, closed, w, s ? *s : def, t); FillLocalTris(t, p);
}
void SoftRenderer::FillPath(const Path& path, const Paint& p, FillRule rule) {
    if (path.Empty()) return;
    Matrix3x2 xf = Xf(); std::vector<std::vector<Vec2>> dev;
    float minx = 1e30f, miny = 1e30f, maxx = -1e30f, maxy = -1e30f;
    for (const auto& c : path.Contours()) {
        std::vector<Vec2> d; for (const Vec2& v : c.pts) { Vec2 q = xf.Apply(v); d.push_back(q); minx = std::min(minx, q.x); maxx = std::max(maxx, q.x); miny = std::min(miny, q.y); maxy = std::max(maxy, q.y); }
        if (d.size() >= 3) dev.push_back(std::move(d));
    }
    if (dev.empty()) return;
    Mask m = NewMask(minx, miny, maxx + 1.f, maxy + 1.f);
    MaskContours(m, dev, rule);
    Resolve(m, p);
}
void SoftRenderer::FillPolygon(const std::vector<Vec2>& pts, const Paint& p, FillRule rule) { Path path; path.AddPolygon(pts, true); FillPath(path, p, rule); }
void SoftRenderer::DrawPath(const Path& path, const Paint& p, float w, const StrokeStyle* s) {
    StrokeStyle def; TriList t;
    for (const auto& c : path.Contours()) BuildStroke(c.pts, c.closed, w, s ? *s : def, t);
    FillLocalTris(t, p);
}

// ---------------------------------------------------------------- bitmaps -------------------------
void SoftRenderer::DrawBitmap(const Texture& tex, const Rect& d, float opacity, const Rect* src, BitmapFilter filter) {
    if (tex.Pixels().empty() || tex.Width() <= 0) return;
    Matrix3x2 xf = Xf();
    Vec2 c[4] = { xf.Apply({ d.left, d.top }), xf.Apply({ d.right, d.top }), xf.Apply({ d.right, d.bottom }), xf.Apply({ d.left, d.bottom }) };
    float minx = c[0].x, miny = c[0].y, maxx = c[0].x, maxy = c[0].y;
    for (int i = 1; i < 4; ++i) { minx = std::min(minx, c[i].x); maxx = std::max(maxx, c[i].x); miny = std::min(miny, c[i].y); maxy = std::max(maxy, c[i].y); }
    Mask area = NewMask(minx, miny, maxx, maxy);
    if (area.empty) return;
    float det = xf.m11 * xf.m22 - xf.m12 * xf.m21; if (std::fabs(det) < 1e-12f) return;
    Matrix3x2 inv; inv.m11 = xf.m22 / det; inv.m12 = -xf.m12 / det; inv.m21 = -xf.m21 / det; inv.m22 = xf.m11 / det;
    inv.dx = -(xf.dx * inv.m11 + xf.dy * inv.m21); inv.dy = -(xf.dx * inv.m12 + xf.dy * inv.m22);
    Rect sr = src ? *src : Rect(0, 0, float(tex.Width()), float(tex.Height()));
    const auto& px = tex.Pixels(); int tw = tex.Width(), th = tex.Height();
    auto texel = [&](int x, int y, float* o) {
        x = std::min(std::max(x, 0), tw - 1); y = std::min(std::max(y, 0), th - 1);
        const uint8_t* p = &px[(size_t(y) * tw + x) * 4];
        o[0] = p[2] / 255.f; o[1] = p[1] / 255.f; o[2] = p[0] / 255.f; o[3] = p[3] / 255.f;     // BGRA -> RGBA
    };
    for (int y = 0; y < area.h; ++y)
        for (int x = 0; x < area.w; ++x) {
            Vec2 l = inv.Apply({ area.x0 + x + 0.5f, area.y0 + y + 0.5f });
            if (l.x < d.left || l.x >= d.right || l.y < d.top || l.y >= d.bottom) continue;
            float u = sr.left + (l.x - d.left) / d.Width() * sr.Width(), v = sr.top + (l.y - d.top) / d.Height() * sr.Height();
            float s[4];
            if (filter == BitmapFilter::Nearest) texel(int(std::floor(u)), int(std::floor(v)), s);
            else {
                float fu = u - 0.5f, fv = v - 0.5f; int x0 = int(std::floor(fu)), y0 = int(std::floor(fv)); float ax = fu - x0, ay = fv - y0;
                float a[4], b[4], c2[4], d2[4]; texel(x0, y0, a); texel(x0 + 1, y0, b); texel(x0, y0 + 1, c2); texel(x0 + 1, y0 + 1, d2);
                for (int k = 0; k < 4; ++k) s[k] = (a[k] * (1 - ax) + b[k] * ax) * (1 - ay) + (c2[k] * (1 - ax) + d2[k] * ax) * ay;
            }
            Blend(area.x0 + x, area.y0 + y, Color(s[0] * opacity, s[1] * opacity, s[2] * opacity, s[3] * opacity), 1.f);
        }
}

// ---------------------------------------------------------------- text ----------------------------
namespace {
struct Line { std::wstring text; float width; };
float LineWidth(const std::wstring& s, const FontRef& f, float k) { float w = 0; for (wchar_t ch : s) if (ch >= 32) w += GlyphOf(f, ch)->adv * k; return w; }
void Layout(const std::wstring& text, const TextFormat& fmt, const FontRef& f, float k, float maxW, std::vector<Line>& out) {
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t nl = text.find(L'\n', pos);
        std::wstring para = text.substr(pos, nl == std::wstring::npos ? std::wstring::npos : nl - pos);
        if (!fmt.wrap || maxW <= 0) out.push_back({ para, LineWidth(para, f, k) });
        else {
            std::wstring line; size_t i = 0;
            while (i < para.size()) {
                size_t sp = para.find(L' ', i);
                std::wstring word = para.substr(i, sp == std::wstring::npos ? std::wstring::npos : sp - i);
                i = (sp == std::wstring::npos) ? para.size() : sp + 1;
                std::wstring cand = line.empty() ? word : line + L" " + word;
                if (LineWidth(cand, f, k) <= maxW) { line = cand; continue; }
                if (!line.empty()) { out.push_back({ line, LineWidth(line, f, k) }); line.clear(); }
                line = word;
            }
            out.push_back({ line, LineWidth(line, f, k) });
        }
        if (nl == std::wstring::npos) break;
        pos = nl + 1;
    }
}
}

Vec2 SoftRenderer::MeasureText(const std::wstring& text, const TextFormat& fmt, float maxWidth) {
    FontRef f = FontFor(fmt); float k = fmt.size / float(f.height);
    std::vector<Line> lines; Layout(text, fmt, f, k, maxWidth, lines);
    float w = 0; for (auto& l : lines) w = std::max(w, l.width);
    return { w, f.height * k * float(lines.size()) };
}

void SoftRenderer::DrawText(const std::wstring& text, const TextFormat& fmt, const Rect& lay, const Paint& paint) {
    if (text.empty()) return;
    FontRef f = FontFor(fmt); float k = fmt.size / float(f.height);
    std::vector<Line> lines; Layout(text, fmt, f, k, lay.Width(), lines);
    float lh = f.height * k, total = lh * float(lines.size()), y0 = lay.top;
    if (fmt.paraAlign == ParaAlign::Center) y0 += (lay.Height() - total) * 0.5f; else if (fmt.paraAlign == ParaAlign::Far) y0 += lay.Height() - total;
    Color col = (paint.kind == Paint::Kind::Solid || paint.stopCount == 0) ? paint.color : paint.stops[0].color;
    float A = col.a * paint.opacity;
    Matrix3x2 xf = Xf(); float det = xf.m11 * xf.m22 - xf.m12 * xf.m21; if (std::fabs(det) < 1e-12f) return;
    Matrix3x2 inv; inv.m11 = xf.m22 / det; inv.m12 = -xf.m12 / det; inv.m21 = -xf.m21 / det; inv.m22 = xf.m11 / det;
    inv.dx = -(xf.dx * inv.m11 + xf.dy * inv.m21); inv.dy = -(xf.dx * inv.m12 + xf.dy * inv.m22);
    for (size_t li = 0; li < lines.size(); ++li) {
        float x = lay.left;
        if (fmt.textAlign == TextAlign::Center) x += (lay.Width() - lines[li].width) * 0.5f; else if (fmt.textAlign == TextAlign::Trailing) x += lay.Width() - lines[li].width;
        float base = y0 + lh * float(li) + f.asc * k;
        for (wchar_t ch : lines[li].text) {
            if (ch < 32) continue;
            const SoftGlyph* g = GlyphOf(f, ch);
            if (g->w > 0) {
                float gx = x + g->bx * k, gy = base - g->by * k, gw = g->w * k, gh = g->h * k;
                Vec2 c[4] = { xf.Apply({ gx, gy }), xf.Apply({ gx + gw, gy }), xf.Apply({ gx + gw, gy + gh }), xf.Apply({ gx, gy + gh }) };
                float minx = c[0].x, miny = c[0].y, maxx = c[0].x, maxy = c[0].y;
                for (int i = 1; i < 4; ++i) { minx = std::min(minx, c[i].x); maxx = std::max(maxx, c[i].x); miny = std::min(miny, c[i].y); maxy = std::max(maxy, c[i].y); }
                Mask area = NewMask(minx, miny, maxx, maxy);
                if (!area.empty) {
                    const uint8_t* gp = f.px + g->offset;
                    for (int y = 0; y < area.h; ++y)
                        for (int xx = 0; xx < area.w; ++xx) {
                            Vec2 l = inv.Apply({ area.x0 + xx + 0.5f, area.y0 + y + 0.5f });
                            float u = (l.x - gx) / k - 0.5f, v = (l.y - gy) / k - 0.5f;
                            if (u < -1 || v < -1 || u > g->w || v > g->h) continue;
                            int x0 = int(std::floor(u)), y0i = int(std::floor(v)); float ax = u - x0, ay = v - y0i;
                            auto at = [&](int ix, int iy) { return (ix < 0 || iy < 0 || ix >= g->w || iy >= g->h) ? 0.f : gp[iy * g->w + ix] / 255.f; };
                            float a = (at(x0, y0i) * (1 - ax) + at(x0 + 1, y0i) * ax) * (1 - ay) + (at(x0, y0i + 1) * (1 - ax) + at(x0 + 1, y0i + 1) * ax) * ay;
                            // minification: average neighbours to avoid aliasing when drawn smaller than the 28px atlas
                            if (k < 0.7f) { float s = 0; int n = 0; int r = int(std::ceil(0.5f / k)); for (int dy = -r; dy <= r; ++dy) for (int dx = -r; dx <= r; ++dx) { s += at(int(std::floor(u + 0.5f)) + dx, int(std::floor(v + 0.5f)) + dy); ++n; } a = s / n; }
                            if (a > 0.f) Blend(area.x0 + xx, area.y0 + y, Color(col.r * A, col.g * A, col.b * A, A), std::min(1.f, a));
                        }
                }
            }
            x += g->adv * k;
        }
    }
}

// ---------------------------------------------------------------- PNG output -----------------------
namespace {
uint32_t Crc32(const uint8_t* d, size_t n, uint32_t crc = 0xFFFFFFFFu) {
    static uint32_t table[256]; static bool init = false;
    if (!init) { for (uint32_t i = 0; i < 256; ++i) { uint32_t c = i; for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1; table[i] = c; } init = true; }
    for (size_t i = 0; i < n; ++i) crc = table[(crc ^ d[i]) & 0xFF] ^ (crc >> 8);
    return crc;
}
void Put32(std::vector<uint8_t>& v, uint32_t x) { v.push_back(uint8_t(x >> 24)); v.push_back(uint8_t(x >> 16)); v.push_back(uint8_t(x >> 8)); v.push_back(uint8_t(x)); }
void Chunk(std::vector<uint8_t>& out, const char* type, const std::vector<uint8_t>& data) {
    Put32(out, uint32_t(data.size()));
    std::vector<uint8_t> td(type, type + 4); td.insert(td.end(), data.begin(), data.end());
    out.insert(out.end(), td.begin(), td.end());
    Put32(out, Crc32(td.data(), td.size()) ^ 0xFFFFFFFFu);
}
}

bool SoftRenderer::SavePNG(const std::string& path) const {
    std::vector<uint8_t> raw; raw.reserve(size_t(m_h) * (m_w * 3 + 1));
    for (int y = 0; y < m_h; ++y) {
        raw.push_back(0);
        for (int x = 0; x < m_w; ++x) {
            const float* p = &m_px[(size_t(y) * m_w + x) * 4];
            for (int c = 0; c < 3; ++c) raw.push_back(uint8_t(std::min(1.f, std::max(0.f, p[c])) * 255.f + 0.5f));   // over black
        }
    }
    std::vector<uint8_t> z{ 0x78, 0x01 };
    uint32_t a = 1, b = 0;
    for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    for (size_t pos = 0; pos < raw.size();) {
        size_t n = std::min<size_t>(65535, raw.size() - pos); bool last = pos + n >= raw.size();
        z.push_back(last ? 1 : 0); z.push_back(uint8_t(n)); z.push_back(uint8_t(n >> 8)); z.push_back(uint8_t(~n)); z.push_back(uint8_t((~n) >> 8));
        z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n); pos += n;
    }
    Put32(z, (b << 16) | a);
    std::vector<uint8_t> out{ 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    std::vector<uint8_t> ihdr; Put32(ihdr, m_w); Put32(ihdr, m_h); ihdr.insert(ihdr.end(), { 8, 2, 0, 0, 0 });
    Chunk(out, "IHDR", ihdr); Chunk(out, "IDAT", z); Chunk(out, "IEND", {});
    FILE* f = std::fopen(path.c_str(), "wb"); if (!f) return false;
    std::fwrite(out.data(), 1, out.size(), f); std::fclose(f); return true;
}

} // namespace gfx
