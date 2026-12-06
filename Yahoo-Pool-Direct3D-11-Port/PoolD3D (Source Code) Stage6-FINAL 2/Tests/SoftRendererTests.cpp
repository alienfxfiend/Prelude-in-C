// Pixel-level tests of the software backend (and therefore of the IDrawContext semantics the game's
// drawing code relies on).   g++ -std=c++20 -O2 -I. Tests/SoftRendererTests.cpp Gfx/SoftRenderer.cpp Gfx/Geometry.cpp
#include "Gfx/SoftRenderer.h"
#include <cmath>
#include <cstdio>
using namespace gfx;
static int g_fail = 0, g_pass = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); ++g_fail; } else { ++g_pass; } } while (0)
static bool Near(const Color& a, const Color& b, float t) { return std::fabs(a.r - b.r) < t && std::fabs(a.g - b.g) < t && std::fabs(a.b - b.b) < t; }

int main() {
    SoftRenderer r(200, 120, 1.0f, 4);
    r.Clear(Color(0, 0, 0));
    r.FillRect(Rect(10, 10, 60, 60), Color(1, 0, 0));
    CHECK(Near(r.PixelAt(30, 30), Color(1, 0, 0), 0.01f) && Near(r.PixelAt(5, 5), Color(0, 0, 0), 0.01f), "solid rect: inside red, outside untouched");
    r.FillRect(Rect(70.5f, 10, 120.5f, 60), Color(1, 1, 1));
    CHECK(std::fabs(r.PixelAt(70, 30).r - 0.5f) < 0.06f, "half-covered edge pixel is ~50% (anti-aliased coverage)");
    r.FillRect(Rect(130, 10, 190, 60), Paint::LinearGradient({ 130, 0 }, { 190, 0 }, { { 0, Color(0, 0, 1) }, { 1, Color(1, 1, 0) } }));
    CHECK(Near(r.PixelAt(130, 30), Color(0, 0, 1), 0.06f) && Near(r.PixelAt(189, 30), Color(1, 1, 0), 0.06f) && Near(r.PixelAt(160, 30), Color(0.5f, 0.5f, 0.5f), 0.06f), "linear gradient: both ends and the middle");
    r.FillEllipse({ 40, 90 }, 25, 25, Paint::RadialGradient({ 40, 90 }, { 0, 0 }, 25, 25, { { 0, Color(1, 1, 1) }, { 1, Color(0, 0, 0) } }));
    CHECK(r.PixelAt(40, 90).r > 0.93f && r.PixelAt(40 + 22, 90).r < 0.3f && r.PixelAt(40 + 28, 90).r < 0.02f, "radial gradient: bright centre, dark rim, nothing outside");
    Path ring; ring.AddEllipse({ 100, 90 }, 25, 25); ring.AddEllipse({ 100, 90 }, 12, 12);
    r.FillPath(ring, Color(0, 1, 0), FillRule::EvenOdd);
    CHECK(r.PixelAt(100, 90).g < 0.01f && r.PixelAt(100 + 18, 90).g > 0.99f, "even-odd path: hole is empty, ring is filled");
    SoftRenderer n(100, 100, 1.0f, 4); n.Clear(Color(0, 0, 0));
    std::vector<Vec2> star; for (int i = 0; i < 5; ++i) { float a = -kPi / 2 + i * 4 * kPi / 5; star.push_back({ 50 + std::cos(a) * 40, 50 + std::sin(a) * 40 }); }
    n.FillPolygon(star, Color(1, 1, 1), FillRule::NonZero);
    SoftRenderer e(100, 100, 1.0f, 4); e.Clear(Color(0, 0, 0)); e.FillPolygon(star, Color(1, 1, 1), FillRule::EvenOdd);
    CHECK(n.PixelAt(50, 50).r > 0.99f && e.PixelAt(50, 50).r < 0.01f, "pentagram centre: filled with non-zero, empty with even-odd");
    r.PushClip(Rect(150, 70, 190, 110)); r.FillRect(Rect(100, 60, 200, 120), Color(1, 0, 1)); r.PopClip();
    CHECK(Near(r.PixelAt(170, 90), Color(1, 0, 1), 0.01f) && Near(r.PixelAt(140, 90), Color(0, 0, 0), 0.5f) && r.PixelAt(160, 65).b < 0.01f, "clip rectangle confines drawing, PopClip restores");
    SoftRenderer s(100, 100, 2.0f, 3); s.Clear(Color(0, 0, 0)); s.FillRect(Rect(10, 10, 30, 30), Color(1, 1, 1));
    CHECK(s.PixelWidth() == 200 && s.PixelAt(40, 40).r > 0.99f && s.PixelAt(15, 15).r < 0.01f, "scale 2x: logical rect lands at doubled pixel coordinates");
    SoftRenderer t(100, 100, 1.0f, 3); t.Clear(Color(0, 0, 0)); t.SetTransform(Matrix3x2::Rotation(90, { 50, 50 })); t.FillRect(Rect(50, 20, 60, 50), Color(1, 1, 1));
    CHECK(t.PixelAt(70, 55).r > 0.99f && t.PixelAt(55, 35).r < 0.01f, "rotation transform applies to the geometry");
    SoftRenderer d(100, 40, 1.0f, 4); d.Clear(Color(0, 0, 0)); StrokeStyle ds = StrokeStyle::Dashed(); d.DrawLine({ 0, 20 }, { 100, 20 }, Color(1, 1, 1), 4, &ds);
    int on = 0; for (int x = 0; x < 100; ++x) if (d.PixelAt(x, 20).r > 0.5f) ++on;
    CHECK(on > 35 && on < 65, "dashed line covers roughly half of its length");
    SoftRenderer x(60, 30, 1.0f, 3); x.Clear(Color(0, 0, 0)); TextFormat tf; tf.size = 16; tf.wrap = false; x.DrawText(L"Hello", tf, Rect(2, 2, 58, 28), Color(1, 1, 1));
    int lit = 0; for (int py = 0; py < 30; ++py) for (int px = 0; px < 60; ++px) if (x.PixelAt(px, py).r > 0.5f) ++lit;
    CHECK(lit > 40, "text produces pixels");
    Vec2 m1 = x.MeasureText(L"Hello", tf), m2 = x.MeasureText(L"Hello Hello", tf);
    CHECK(m2.x > m1.x * 1.8f && m1.y > 12 && m1.y < 30, "MeasureText scales with content and font size");
    std::vector<uint8_t> px = { 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 255 };       // 2x2 premultiplied BGRA red
    auto tex = Texture::FromBGRA(px.data(), 2, 2);
    SoftRenderer b(40, 40, 1.0f, 3); b.Clear(Color(0, 0, 0)); b.DrawBitmap(*tex, Rect(10, 10, 30, 30), 0.5f, nullptr, BitmapFilter::Nearest);
    CHECK(Near(b.PixelAt(20, 20), Color(0.5f, 0, 0), 0.02f) && b.PixelAt(5, 5).r < 0.01f, "bitmap drawn with opacity inside its rectangle");
    CHECK(r.SavePNG("/tmp/soft_test.png"), "PNG file is written");
    printf("%d checks passed, %d failed\n%s\n", g_pass, g_fail, g_fail ? "FAILED" : "ALL PASSED");
    return g_fail;
}
