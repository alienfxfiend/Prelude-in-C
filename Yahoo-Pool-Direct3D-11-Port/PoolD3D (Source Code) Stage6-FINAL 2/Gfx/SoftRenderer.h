// =============================================================================
//  SoftRenderer.h - CPU implementation of IDrawContext.
//  Draws the SAME calls as the Direct3D renderer (gradients, strokes, even-odd paths, clips, bitmaps,
//  text) into a memory image that can be saved as PNG.  Used by the tests and tools to look at what the
//  game's drawing code produces without needing a GPU or a window.  Not used by the game itself.
//  Anti-aliasing: NxN supersampled coverage per primitive.  Text uses a small embedded DejaVu atlas.
// =============================================================================
#pragma once
#include <string>
#include <vector>
#include "IDrawContext.h"

namespace gfx {

class SoftRenderer : public IDrawContext {
public:
    SoftRenderer(int logicalW = 1024, int logicalH = 700, float scale = 1.0f, int samplesPerAxis = 3);

    void Clear(const Color& c);
    int  PixelWidth() const { return m_w; }
    int  PixelHeight() const { return m_h; }
    bool SavePNG(const std::string& path) const;
    Color PixelAt(int x, int y) const;                       // straight (non-premultiplied) colour, for tests

    // ---- IDrawContext ----
    float LogicalWidth() const override { return m_logicalW; }
    float LogicalHeight() const override { return m_logicalH; }
    void SetTransform(const Matrix3x2& m) override { m_user = m; }
    Matrix3x2 GetTransform() const override { return m_user; }
    void PushClip(const Rect& r) override;
    void PopClip() override;
    void FillRect(const Rect& r, const Paint& p) override;
    void DrawRect(const Rect& r, const Paint& p, float width = 1.f, const StrokeStyle* s = nullptr) override;
    void FillRoundedRect(const Rect& r, float rx, float ry, const Paint& p) override;
    void DrawRoundedRect(const Rect& r, float rx, float ry, const Paint& p, float width = 1.f, const StrokeStyle* s = nullptr) override;
    void FillEllipse(Vec2 c, float rx, float ry, const Paint& p) override;
    void DrawEllipse(Vec2 c, float rx, float ry, const Paint& p, float width = 1.f, const StrokeStyle* s = nullptr) override;
    void DrawLine(Vec2 a, Vec2 b, const Paint& p, float width = 1.f, const StrokeStyle* s = nullptr) override;
    void FillPath(const Path& path, const Paint& p, FillRule rule = FillRule::EvenOdd) override;
    void DrawPath(const Path& path, const Paint& p, float width = 1.f, const StrokeStyle* s = nullptr) override;
    void FillPolygon(const std::vector<Vec2>& pts, const Paint& p, FillRule rule = FillRule::EvenOdd) override;
    void DrawPolyline(const std::vector<Vec2>& pts, bool closed, const Paint& p, float width = 1.f, const StrokeStyle* s = nullptr) override;
    void DrawBitmap(const Texture& t, const Rect& dest, float opacity = 1.f, const Rect* src = nullptr, BitmapFilter f = BitmapFilter::Linear) override;
    void DrawText(const std::wstring& text, const TextFormat& fmt, const Rect& layout, const Paint& p) override;
    Vec2 MeasureText(const std::wstring& text, const TextFormat& fmt, float maxWidth = 0.f) override;

private:
    struct Mask { int x0 = 0, y0 = 0, w = 0, h = 0; std::vector<uint8_t> bits; bool empty = true; };
    struct IRect { int l, t, r, b; };

    Matrix3x2 Xf() const { return m_user * Matrix3x2::Scale(m_scale, m_scale); }
    Mask NewMask(float minx, float miny, float maxx, float maxy) const;
    void MaskTriangle(Mask& m, Vec2 a, Vec2 b, Vec2 c) const;
    void MaskTriList(Mask& m, const std::vector<Vec2>& localTris) const;
    void MaskContours(Mask& m, const std::vector<std::vector<Vec2>>& deviceContours, FillRule rule) const;
    void Resolve(const Mask& m, const Paint& p);
    Color EvalPaint(const Paint& p, Vec2 local) const;                  // premultiplied
    void FillLocalTris(const std::vector<Vec2>& localTris, const Paint& p);
    void Blend(int x, int y, const Color& premult, float coverage);

    float m_logicalW, m_logicalH, m_scale;
    int m_w, m_h, m_ss;
    std::vector<float> m_px;                                            // premultiplied RGBA
    Matrix3x2 m_user;
    std::vector<IRect> m_clip;
};

} // namespace gfx
