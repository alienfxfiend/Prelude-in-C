#include "Geometry.h"
#include <algorithm>

namespace gfx {

// ============================================================================
//  Path
// ============================================================================
namespace {
int CurveSteps(float approxLen) {
    int n = static_cast<int>(approxLen / 3.0f) + 6;
    return std::max(8, std::min(n, 256));
}
}

void Path::BeginFigure(Vec2 p) {
    if (m_open) EndFigure(false);
    m_contours.emplace_back();
    m_contours.back().pts.push_back(p);
    m_open = true;
}
void Path::LineTo(Vec2 p) {
    if (!m_open) { BeginFigure(p); return; }
    m_contours.back().pts.push_back(p);
}
void Path::QuadraticTo(Vec2 c, Vec2 e) {
    if (!m_open) BeginFigure(c);
    Vec2 p0 = m_contours.back().pts.back();
    int n = CurveSteps(Length(c - p0) + Length(e - c));
    for (int i = 1; i <= n; ++i) {
        float t = float(i) / n, u = 1.f - t;
        m_contours.back().pts.push_back(p0 * (u * u) + c * (2.f * u * t) + e * (t * t));
    }
}
void Path::CubicTo(Vec2 c1, Vec2 c2, Vec2 e) {
    if (!m_open) BeginFigure(c1);
    Vec2 p0 = m_contours.back().pts.back();
    int n = CurveSteps(Length(c1 - p0) + Length(c2 - c1) + Length(e - c2));
    for (int i = 1; i <= n; ++i) {
        float t = float(i) / n, u = 1.f - t;
        float b0 = u * u * u, b1 = 3.f * u * u * t, b2 = 3.f * u * t * t, b3 = t * t * t;
        m_contours.back().pts.push_back(p0 * b0 + c1 * b1 + c2 * b2 + e * b3);
    }
}

// SVG / D2D endpoint-parameterised elliptical arc (SVG spec F.6.5).
void Path::ArcTo(Vec2 end, float rx, float ry, float rotationDeg, bool sweepClockwise, bool largeArc) {
    if (!m_open) { BeginFigure(end); return; }
    Vec2 p0 = m_contours.back().pts.back();
    rx = std::fabs(rx); ry = std::fabs(ry);
    if (rx < 1e-6f || ry < 1e-6f || (std::fabs(p0.x - end.x) < 1e-6f && std::fabs(p0.y - end.y) < 1e-6f)) {
        LineTo(end); return;
    }
    float phi = rotationDeg * kPi / 180.f, cp = std::cos(phi), sp = std::sin(phi);
    float dx2 = (p0.x - end.x) * 0.5f, dy2 = (p0.y - end.y) * 0.5f;
    float x1p =  cp * dx2 + sp * dy2;
    float y1p = -sp * dx2 + cp * dy2;
    float lam = (x1p * x1p) / (rx * rx) + (y1p * y1p) / (ry * ry);
    if (lam > 1.f) { float s = std::sqrt(lam); rx *= s; ry *= s; }
    float num = rx * rx * ry * ry - rx * rx * y1p * y1p - ry * ry * x1p * x1p;
    float den = rx * rx * y1p * y1p + ry * ry * x1p * x1p;
    float co = (den > 0.f) ? std::sqrt(std::max(0.f, num / den)) : 0.f;
    if (largeArc == sweepClockwise) co = -co;       // y-down screen space: sweep "clockwise" == positive angle
    float cxp =  co * rx * y1p / ry;
    float cyp = -co * ry * x1p / rx;
    float cx = cp * cxp - sp * cyp + (p0.x + end.x) * 0.5f;
    float cy = sp * cxp + cp * cyp + (p0.y + end.y) * 0.5f;
    auto ang = [](float ux, float uy, float vx, float vy) {
        float a = std::atan2(ux * vy - uy * vx, ux * vx + uy * vy);
        return a;
    };
    float th1 = ang(1.f, 0.f, (x1p - cxp) / rx, (y1p - cyp) / ry);
    float dth = ang((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry);
    if (sweepClockwise && dth < 0.f) dth += 2.f * kPi;
    if (!sweepClockwise && dth > 0.f) dth -= 2.f * kPi;
    int n = CurveSteps(std::fabs(dth) * std::max(rx, ry));
    for (int i = 1; i <= n; ++i) {
        float t = th1 + dth * float(i) / n;
        float ex = rx * std::cos(t), ey = ry * std::sin(t);
        Vec2 p(cp * ex - sp * ey + cx, sp * ex + cp * ey + cy);
        if (i == n) p = end;
        m_contours.back().pts.push_back(p);
    }
}

void Path::EndFigure(bool close) {
    if (!m_open) return;
    m_contours.back().closed = close;
    m_open = false;
}

void Path::AddPolygon(const std::vector<Vec2>& pts, bool close) {
    if (pts.empty()) return;
    BeginFigure(pts[0]);
    for (size_t i = 1; i < pts.size(); ++i) LineTo(pts[i]);
    EndFigure(close);
}
void Path::AddEllipse(Vec2 c, float rx, float ry) {
    std::vector<Vec2> poly; BuildEllipsePolygon(c, rx, ry, poly); AddPolygon(poly, true);
}
void Path::AddRect(const Rect& r) {
    AddPolygon({ {r.left, r.top}, {r.right, r.top}, {r.right, r.bottom}, {r.left, r.bottom} }, true);
}
bool Path::Bounds(Rect& out) const {
    bool any = false;
    for (const auto& c : m_contours) for (const auto& p : c.pts) {
        if (!any) { out = Rect(p.x, p.y, p.x, p.y); any = true; }
        else { out.left = std::min(out.left, p.x); out.top = std::min(out.top, p.y);
               out.right = std::max(out.right, p.x); out.bottom = std::max(out.bottom, p.y); }
    }
    return any;
}

// ============================================================================
//  Simple shapes
// ============================================================================
static int ArcSegments(float radius, float sweep) {
    float r = std::max(radius, 0.5f);
    float step = std::acos(std::max(0.f, 1.f - 0.05f / r)) * 2.f;       // 0.05 px max chord error
    step = std::max(step, 0.02f);
    int n = static_cast<int>(std::ceil(std::fabs(sweep) / step));
    return std::max(2, std::min(n, 256));
}

void BuildEllipsePolygon(Vec2 c, float rx, float ry, std::vector<Vec2>& out) {
    out.clear();
    int n = std::max(16, ArcSegments(std::max(rx, ry), 2.f * kPi));
    out.reserve(n);
    for (int i = 0; i < n; ++i) {
        float a = 2.f * kPi * float(i) / n;
        out.push_back({ c.x + rx * std::cos(a), c.y + ry * std::sin(a) });
    }
}

void BuildRoundedRectPolygon(const Rect& r, float rx, float ry, std::vector<Vec2>& out) {
    out.clear();
    rx = std::max(0.f, std::min(rx, r.Width() * 0.5f));
    ry = std::max(0.f, std::min(ry, r.Height() * 0.5f));
    if (rx < 0.01f || ry < 0.01f) {
        out = { {r.left, r.top}, {r.right, r.top}, {r.right, r.bottom}, {r.left, r.bottom} };
        return;
    }
    int n = std::max(4, ArcSegments(std::max(rx, ry), kPi * 0.5f));
    auto corner = [&](float cx, float cy, float a0) {
        for (int i = 0; i <= n; ++i) {
            float a = a0 + (kPi * 0.5f) * float(i) / n;
            out.push_back({ cx + rx * std::cos(a), cy + ry * std::sin(a) });
        }
    };
    corner(r.right - rx, r.top + ry,    -kPi * 0.5f);   // top-right
    corner(r.right - rx, r.bottom - ry, 0.f);           // bottom-right
    corner(r.left + rx,  r.bottom - ry, kPi * 0.5f);    // bottom-left
    corner(r.left + rx,  r.top + ry,    kPi);           // top-left
}

void TriangulateFan(const std::vector<Vec2>& poly, TriList& out) {
    if (poly.size() < 3) return;
    Vec2 c;
    for (auto& p : poly) { c.x += p.x; c.y += p.y; }
    c.x /= poly.size(); c.y /= poly.size();
    for (size_t i = 0; i < poly.size(); ++i) {
        out.push_back(c); out.push_back(poly[i]); out.push_back(poly[(i + 1) % poly.size()]);
    }
}

float SignedArea(const std::vector<Vec2>& p) {
    double a = 0;
    for (size_t i = 0; i < p.size(); ++i) { const Vec2& u = p[i]; const Vec2& v = p[(i + 1) % p.size()]; a += double(u.x) * v.y - double(v.x) * u.y; }
    return float(a * 0.5);
}
float TriListArea(const TriList& t) {
    double a = 0;
    for (size_t i = 0; i + 2 < t.size(); i += 3) a += std::fabs(Cross(t[i + 1] - t[i], t[i + 2] - t[i])) * 0.5;
    return float(a);
}
bool PointInPolygon(const std::vector<Vec2>& poly, Vec2 p) {
    bool in = false;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
        if (((poly[i].y > p.y) != (poly[j].y > p.y)) &&
            (p.x < (poly[j].x - poly[i].x) * (p.y - poly[i].y) / (poly[j].y - poly[i].y) + poly[i].x))
            in = !in;
    }
    return in;
}

// ============================================================================
//  Stroking
// ============================================================================
namespace {

void Tri(TriList& o, Vec2 a, Vec2 b, Vec2 c) { o.push_back(a); o.push_back(b); o.push_back(c); }

// Fan from 'centre' sweeping from direction a0 to a1 (angles, a1 may be < a0).
void AddWedge(TriList& o, Vec2 c, float r, float a0, float a1) {
    int n = ArcSegments(r, a1 - a0);
    Vec2 prev{ c.x + r * std::cos(a0), c.y + r * std::sin(a0) };
    for (int i = 1; i <= n; ++i) {
        float a = a0 + (a1 - a0) * float(i) / n;
        Vec2 cur{ c.x + r * std::cos(a), c.y + r * std::sin(a) };
        Tri(o, c, prev, cur);
        prev = cur;
    }
}

void AddCap(TriList& o, Vec2 p, Vec2 dirOut, float hw, CapStyle cap) {
    // dirOut = unit vector pointing away from the line (beyond the end point)
    if (cap == CapStyle::Flat) return;
    Vec2 n = Perp(dirOut) * hw;
    if (cap == CapStyle::Square) {
        Vec2 e = dirOut * hw;
        Tri(o, p + n, p - n, p + n + e);
        Tri(o, p - n, p - n + e, p + n + e);
    } else {
        float a0 = std::atan2((n).y, (n).x);          // start at +n side, sweep through dirOut
        float cr = Cross(n, dirOut);                  // sign tells sweep direction
        AddWedge(o, p, hw, a0, a0 + (cr > 0 ? kPi : -kPi));
    }
}

void AddJoin(TriList& o, Vec2 p, Vec2 d0, Vec2 d1, float hw, JoinStyle js, float miterLimit) {
    float cr = Cross(d0, d1), dt = Dot(d0, d1);
    if (std::fabs(cr) < 1e-5f && dt > 0.f) return;               // collinear
    float s = (cr > 0.f) ? -1.f : 1.f;                           // outer side
    Vec2 n0 = Perp(d0) * (hw * s), n1 = Perp(d1) * (hw * s);
    Vec2 a = p + n0, b = p + n1;
    if (js == JoinStyle::Round) {
        float a0 = std::atan2(n0.y, n0.x), a1 = std::atan2(n1.y, n1.x);
        float d = a1 - a0;
        while (d > kPi) d -= 2.f * kPi;
        while (d < -kPi) d += 2.f * kPi;
        AddWedge(o, p, hw, a0, a0 + d);
        return;
    }
    if (js == JoinStyle::Miter) {
        Vec2 mid = Normalized(Normalized(n0) + Normalized(n1));
        float cosHalf = Dot(mid, Normalized(n0));
        if (cosHalf > 1e-4f && 1.f / cosHalf <= miterLimit) {
            Vec2 tip = p + mid * (hw / cosHalf);
            Tri(o, p, a, tip); Tri(o, p, tip, b);
            return;
        }
    }
    Tri(o, p, a, b);                                             // bevel
}

void StrokeOpen(const std::vector<Vec2>& pts, bool closed, float hw,
                CapStyle sc, CapStyle ec, JoinStyle js, float ml, TriList& o) {
    size_t n = pts.size();
    if (n < 2) return;
    size_t segs = closed ? n : n - 1;
    std::vector<Vec2> dir(segs);
    for (size_t i = 0; i < segs; ++i) dir[i] = Normalized(pts[(i + 1) % n] - pts[i]);
    for (size_t i = 0; i < segs; ++i) {
        Vec2 p0 = pts[i], p1 = pts[(i + 1) % n], nn = Perp(dir[i]) * hw;
        Tri(o, p0 + nn, p0 - nn, p1 - nn);
        Tri(o, p0 + nn, p1 - nn, p1 + nn);
    }
    for (size_t i = 1; i < segs; ++i) AddJoin(o, pts[i], dir[i - 1], dir[i], hw, js, ml);
    if (closed) AddJoin(o, pts[0], dir[segs - 1], dir[0], hw, js, ml);
    else {
        AddCap(o, pts.front(), dir.front() * -1.f, hw, sc);
        AddCap(o, pts.back(),  dir.back(),          hw, ec);
    }
}

const std::vector<float>& DashPattern(const StrokeStyle& s) {
    static const std::vector<float> dash{ 2, 2 }, dot{ 0, 2 }, dd{ 2, 2, 0, 2 }, ddd{ 2, 2, 0, 2, 0, 2 }, none;
    switch (s.dash) {
        case DashStyle::Dash: return dash;
        case DashStyle::Dot: return dot;
        case DashStyle::DashDot: return dd;
        case DashStyle::DashDotDot: return ddd;
        case DashStyle::Custom: return s.customDashes;
        default: return none;
    }
}

} // namespace

void BuildDashes(const std::vector<Vec2>& ptsIn, bool closed, float width,
                 const StrokeStyle& style, std::vector<std::vector<Vec2>>& out) {
    out.clear();
    const auto& pat = DashPattern(style);
    std::vector<Vec2> pts = ptsIn;
    if (closed && pts.size() > 1) pts.push_back(pts.front());
    if (pat.empty() || pts.size() < 2) { out.push_back(pts); return; }

    std::vector<float> lens(pat.size());
    float total = 0;
    for (size_t i = 0; i < pat.size(); ++i) { lens[i] = std::max(0.f, pat[i]) * width; total += lens[i]; }
    if (total < 1e-4f) { out.push_back(pts); return; }

    // initial pattern phase from dashOffset
    float off = std::fmod(style.dashOffset * width, total);
    if (off < 0) off += total;
    size_t idx = 0;
    while (off >= lens[idx] && !(lens[idx] == 0 && off == 0)) { off -= lens[idx]; idx = (idx + 1) % lens.size(); }
    float remain = lens[idx] - off;
    bool on = (idx % 2) == 0;

    std::vector<Vec2> cur;
    if (on) cur.push_back(pts[0]);
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        Vec2 a = pts[i], b = pts[i + 1];
        float segLen = Length(b - a);
        if (segLen < 1e-6f) continue;
        Vec2 d = (b - a) * (1.f / segLen);
        float pos = 0;
        while (segLen - pos > remain) {
            pos += remain;
            Vec2 p = a + d * pos;
            if (on) { cur.push_back(p); out.push_back(cur); cur.clear(); }
            else    { cur.clear(); cur.push_back(p); }
            on = !on;
            idx = (idx + 1) % lens.size();
            remain = lens[idx];
            if (remain <= 0.f && on) {                      // zero-length dash -> dot
                out.push_back({ p, p }); on = !on; idx = (idx + 1) % lens.size(); remain = lens[idx];
                cur.clear(); if (on) cur.push_back(p);
            }
        }
        remain -= (segLen - pos);
        if (on) cur.push_back(b);
    }
    if (on && cur.size() >= 2) out.push_back(cur);
}

void BuildStroke(const std::vector<Vec2>& ptsIn, bool closed, float width,
                 const StrokeStyle& style, TriList& out) {
    if (width <= 0.f) return;
    float hw = width * 0.5f;
    // drop duplicate points
    std::vector<Vec2> pts;
    pts.reserve(ptsIn.size());
    for (const auto& p : ptsIn)
        if (pts.empty() || Length(p - pts.back()) > 1e-4f) pts.push_back(p);
    if (closed && pts.size() > 1 && Length(pts.front() - pts.back()) <= 1e-4f) pts.pop_back();

    if (pts.size() == 1) {                                         // a dot
        if (style.startCap == CapStyle::Round) AddWedge(out, pts[0], hw, 0.f, 2.f * kPi);
        else if (style.startCap == CapStyle::Square) {
            Vec2 p = pts[0];
            Tri(out, {p.x-hw,p.y-hw}, {p.x+hw,p.y-hw}, {p.x+hw,p.y+hw});
            Tri(out, {p.x-hw,p.y-hw}, {p.x+hw,p.y+hw}, {p.x-hw,p.y+hw});
        }
        return;
    }
    if (pts.size() < 2) return;

    if (style.dash == DashStyle::Solid) {
        StrokeOpen(pts, closed && pts.size() > 2, hw, style.startCap, style.endCap, style.join, style.miterLimit, out);
        return;
    }
    std::vector<std::vector<Vec2>> dashes;
    BuildDashes(pts, closed, width, style, dashes);
    for (auto& d : dashes) {
        if (d.size() == 2 && Length(d[0] - d[1]) < 1e-5f) {        // zero-length dash: just the cap
            StrokeStyle s; s.startCap = style.dashCap;
            BuildStroke({ d[0] }, false, width, s, out);
        } else {
            StrokeOpen(d, false, hw, style.dashCap, style.dashCap, style.join, style.miterLimit, out);
        }
    }
}

} // namespace gfx
