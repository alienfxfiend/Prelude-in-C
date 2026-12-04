// =============================================================================
//  Renderer.h - Pure Direct3D 11 2D renderer (replaces Direct2D + DirectWrite)
//
//  * One batched shader draws solids, linear/radial gradients, bitmaps and text.
//  * Anti-aliasing: 4x MSAA off-screen target resolved into the flip-model
//    swap chain (replaces D2D's built-in AA).
//  * Concave / multi-contour / even-odd path fills use the stencil buffer.
//  * Text: GDI rasterises glyphs into a GPU atlas (no DirectWrite / D2D).
//  * Bitmaps: decoded with WIC (WIC is an imaging codec, not Direct2D).
//
//  Coordinates are in pixels, origin top-left, +Y down (same as D2D at 96 dpi).
//  Visual Studio 2019: link d3d11.lib dxgi.lib d3dcompiler.lib windowscodecs.lib
// =============================================================================
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wincodec.h>
#include <memory>
#include <unordered_map>
#include <vector>
#include "GfxTypes.h"
#include "Geometry.h"
#include "ViewTransform.h"
#include "IDrawContext.h"
#include "Texture.h"

namespace gfx {

// ------------------------------------------------------------------ ComPtr --
template <class T>
class ComPtr {
public:
    ComPtr() = default;
    ComPtr(const ComPtr& o) : p(o.p) { if (p) p->AddRef(); }
    ComPtr(ComPtr&& o) noexcept : p(o.p) { o.p = nullptr; }
    ~ComPtr() { Reset(); }
    ComPtr& operator=(const ComPtr& o) { if (this != &o) { Reset(); p = o.p; if (p) p->AddRef(); } return *this; }
    ComPtr& operator=(ComPtr&& o) noexcept { if (this != &o) { Reset(); p = o.p; o.p = nullptr; } return *this; }
    T*  Get() const { return p; }
    T*  operator->() const { return p; }
    T** ReleaseAndGetAddressOf() { Reset(); return &p; }
    explicit operator bool() const { return p != nullptr; }
    void Reset() { if (p) { p->Release(); p = nullptr; } }
private:
    T* p = nullptr;
};

// ------------------------------------------------------------------ D3DTexture --
// GPU-backed Texture. Keeps the CPU pixels (inherited) so it survives device loss.
class D3DTexture : public Texture {
private:
    friend class Renderer;
    ComPtr<ID3D11Texture2D>          m_tex;
    ComPtr<ID3D11ShaderResourceView> m_srv;
};

struct FrameStats { int drawCalls = 0; int vertices = 0; int stencilFills = 0; };

// ---------------------------------------------------------------- Renderer --
class Renderer : public IDrawContext {
public:
    Renderer();
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    // ---- lifetime ----------------------------------------------------------
    bool Initialize(HWND hwnd, int width, int height, bool vsync = true, int msaaSamples = 4);
    void Shutdown();
    bool Resize(int width, int height);                 // call from WM_SIZE
    bool IsDeviceLost() const { return m_deviceLost; }
    bool Recover();                                     // rebuild after device removal
    int  Width()  const { return m_width; }          // PHYSICAL back-buffer size in pixels
    int  Height() const { return m_height; }
    void SetVSync(bool v) { m_vsync = v; }
    bool VSync() const { return m_vsync; }
    int  MsaaSamples() const { return m_msaa; }
    bool SetMsaa(int samples);                        // rebuilds size-dependent targets; false if unsupported

    // ---- resolution independence -------------------------------------------
    // All drawing/clip/text calls use LOGICAL coordinates (default 1024x700, the
    // game's native layout). The renderer maps them onto any window size.
    void SetLogicalSize(float w, float h);
    float LogicalWidth()  const override { return m_logicalW; }
    float LogicalHeight() const override { return m_logicalH; }
    void SetScaleMode(ScaleMode m);
    ScaleMode GetScaleMode() const { return m_scaleMode; }
    void SetBarColor(const Color& c) { m_barColor = c; }            // letterbox/pillarbox colour
    void SetClipToCanvas(bool on) { m_clipToCanvas = on; }          // false: you may draw into the bars
    const ViewLayout& View() const { return m_view; }
    Vec2 WindowToLogical(Vec2 clientPixel) const { return m_view.ToLogical(clientPixel); }   // use for ALL mouse input
    Vec2 LogicalToWindow(Vec2 logical) const { return m_view.ToPhysical(logical); }
    Rect VisibleLogicalRect() const { return m_view.VisibleLogical(); }   // whole window in logical units
    const FrameStats& Stats() const { return m_stats; }

    // ---- frame -------------------------------------------------------------
    bool    BeginFrame();                               // false => skip this frame
    void    Clear(const Color& c);
    HRESULT EndFrame();                                 // flush + resolve + Present

    // ---- state -------------------------------------------------------------
    // SetTransform/GetTransform work in LOGICAL space (the view scaling is applied underneath).
    void       SetTransform(const Matrix3x2& m) override { m_user = m; m_xf = m * m_view.logicalToPhysical; }
    Matrix3x2  GetTransform() const override { return m_user; }
    void       PushClip(const Rect& r) override;                 // == PushAxisAlignedClip (pixel snapped)
    void       PopClip() override;

    // ---- primitives (all take a Paint; a Color converts implicitly) --------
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

    // ---- bitmaps -----------------------------------------------------------
    std::shared_ptr<Texture> LoadTextureFromResource(int resId, LPCWSTR resType, HMODULE module = nullptr);
    std::shared_ptr<Texture> LoadTextureFromFile(const wchar_t* path);
    std::shared_ptr<Texture> CreateTextureFromBGRA(const uint8_t* premultBGRA, int w, int h);
    // Nearest = crisp pixel art (your 42x34 sprites); Linear = smooth scaling for photos/backgrounds.
    void DrawBitmap(const Texture& t, const Rect& dest, float opacity = 1.f, const Rect* srcPixels = nullptr,
                    BitmapFilter filter = BitmapFilter::Linear) override;

    // ---- text --------------------------------------------------------------
    void DrawText(const std::wstring& text, const TextFormat& fmt, const Rect& layout, const Paint& p) override;
    Vec2 MeasureText(const std::wstring& text, const TextFormat& fmt, float maxWidth = 0.f) override;

private:
    // ---- vertex / paint ----------------------------------------------------
    struct Vertex { float x, y, u, v; float r, g, b, a; float k, p1, p2, p3; };
    struct PaintCtx {
        int   kind = 0;                  // 0 solid, 1 linear, 2 radial, 3 bitmap, 4 glyph
        float r = 0, g = 0, b = 0, a = 1;// premultiplied solid colour (or 1,1,1,opacity)
        float rampV = 0;
        Vec2  start, dir; float invLen2 = 0;
        Vec2  center; float invRx = 1, invRy = 1; Vec2 origin;
    };
    struct TextLine { std::wstring text; float width = 0; };
    struct GlyphInfo { float u0 = 0, v0 = 0, u1 = 0, v1 = 0; int w = 0, h = 0, bx = 0, by = 0, adv = 0; };
    struct FontData { HFONT hf = nullptr; int ascent = 0, lineHeight = 0; };

    // ---- internal helpers --------------------------------------------------
    bool CreateDevice();
    bool CreateSwapChain();
    bool CreatePipeline();
    bool CreateSizeResources();
    void ReleaseSizeResources();
    void ReleaseDeviceResources();

    PaintCtx Prepare(const Paint& p);
    int      AcquireRamp(const Paint& p);
    void     Put(const PaintCtx& pc, Vec2 local);
    void     PutUV(const PaintCtx& pc, Vec2 local, float u, float v);
    void     AddTri(const PaintCtx& pc, Vec2 a, Vec2 b, Vec2 c);
    void     AddTris(const PaintCtx& pc, const TriList& t);
    void     AddQuad(const PaintCtx& pc, Vec2 a, Vec2 b, Vec2 c, Vec2 d);
    void     Reserve(size_t n);
    void     SetTexture(ID3D11ShaderResourceView* srv);
    void     Flush();
    void     FillConvex(const std::vector<Vec2>& poly, const PaintCtx& pc);
    void     FillContoursStencil(const std::vector<Path::Contour>& cs, const PaintCtx& pc, FillRule rule);
    void     StrokeContours(const std::vector<Path::Contour>& cs, const PaintCtx& pc, float w, const StrokeStyle* s);
    void     ApplyScissor();

    std::shared_ptr<Texture> MakeTexture(std::vector<uint8_t>&& px, int w, int h);
    bool     UploadTexture(D3DTexture& t);
    std::shared_ptr<Texture> DecodeWIC(IWICBitmapDecoder* dec);
    bool     EnsureWIC();

    int  GetFont(const TextFormat& f);
    GlyphInfo GetGlyph(int font, wchar_t ch);
    void Layout(const std::wstring& text, const TextFormat& f, int font, float maxW, std::vector<TextLine>& out);
    float MeasureLine(const std::wstring& s, int font);
    void ResetAtlas();

    // ---- device objects ----------------------------------------------------
    HWND  m_hwnd = nullptr;
    int   m_width = 0, m_height = 0, m_msaa = 4;
    bool  m_vsync = true, m_deviceLost = false, m_inFrame = false;
    bool  m_flip = true;
    ComPtr<ID3D11Device>           m_dev;
    ComPtr<ID3D11DeviceContext>    m_ctx;
    ComPtr<IDXGISwapChain1>        m_swap;
    ComPtr<ID3D11Texture2D>        m_backTex, m_msaaTex, m_dsTex;
    ComPtr<ID3D11RenderTargetView> m_backRTV, m_msaaRTV;
    ComPtr<ID3D11DepthStencilView> m_dsv;
    ComPtr<ID3D11VertexShader>     m_vs;
    ComPtr<ID3D11PixelShader>      m_ps;
    ComPtr<ID3D11InputLayout>      m_layout;
    ComPtr<ID3D11Buffer>           m_vb, m_cb;
    ComPtr<ID3D11BlendState>       m_bsNormal, m_bsNoColor;
    ComPtr<ID3D11RasterizerState>  m_rs;
    ComPtr<ID3D11DepthStencilState> m_dsOff, m_dsFillEO, m_dsFillNZ, m_dsCover;
    ComPtr<ID3D11SamplerState>     m_samp, m_sampPt;
    ComPtr<ID3D11Texture2D>        m_rampTex, m_atlasTex, m_whiteTex;
    ComPtr<ID3D11ShaderResourceView> m_rampSRV, m_atlasSRV, m_whiteSRV;
    ComPtr<IWICImagingFactory>     m_wic;
    bool m_comInit = false;

    // ---- batching ----------------------------------------------------------
    static constexpr size_t kMaxVerts = 98304;          // multiple of 3
    std::vector<Vertex> m_verts;
    ID3D11ShaderResourceView* m_curSRV = nullptr;
    Matrix3x2 m_xf;                      // logical -> physical (user * view)
    Matrix3x2 m_user;                    // user transform in logical space
    ViewLayout m_view;
    ScaleMode m_scaleMode = ScaleMode::Fit;
    float m_logicalW = 1024.f, m_logicalH = 700.f;
    Color m_barColor{ 0.f, 0.f, 0.f, 1.f };
    bool m_clipToCanvas = true;
    void RebuildView();
    std::vector<RECT> m_clipStack;
    FrameStats m_stats;

    // ---- gradient ramps ----------------------------------------------------
    static constexpr int kRampW = 256, kRampRows = 512;
    std::vector<uint8_t> m_rampCPU;
    std::unordered_map<uint64_t, int> m_rampMap;
    int m_rampNext = 0, m_rampDirtyMin = 1 << 30, m_rampDirtyMax = -1;

    // ---- text --------------------------------------------------------------
    static constexpr int kAtlasSize = 2048;
    HDC  m_gdi = nullptr;
    std::vector<FontData> m_fonts;
    std::unordered_map<std::wstring, int> m_fontMap;
    std::unordered_map<uint64_t, GlyphInfo> m_glyphs;
    int m_atlasX = 1, m_atlasY = 1, m_atlasRowH = 0;

    std::vector<std::weak_ptr<D3DTexture>> m_textures;
};

} // namespace gfx
