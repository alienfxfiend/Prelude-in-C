// =============================================================================
//  Renderer.cpp - Pure Direct3D 11 2D renderer (see Renderer.h)
// =============================================================================
#include "Renderer.h"
#include <d3dcompiler.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cmath>

#ifdef _MSC_VER
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "gdi32.lib")
#endif

namespace gfx {

// ============================================================================
//  HLSL (Shader Model 4.0, runs on feature level 10_0 and up)
//  Vertex kinds (gp.x): 0 solid | 1 linear ramp | 2 radial ramp | 3 bitmap | 4 glyph | 5 bitmap (nearest)
// ============================================================================
static const char* kShaderSrc = R"HLSL(
cbuffer Frame : register(b0) { float2 vp; float2 pad; };
struct VSIn  { float2 pos : POSITION; float2 uv : TEXCOORD0; float4 col : COLOR0; float4 gp : TEXCOORD1; };
struct PSIn  { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; float4 col : COLOR0; float4 gp : TEXCOORD1; };
Texture2D    tex0 : register(t0);
Texture2D    ramp : register(t1);
SamplerState smp  : register(s0);
SamplerState smpPt : register(s1);

PSIn VS(VSIn i) {
    PSIn o;
    o.pos = float4(i.pos.x * 2.0 / vp.x - 1.0, 1.0 - i.pos.y * 2.0 / vp.y, 0.0, 1.0);
    o.uv = i.uv; o.col = i.col; o.gp = i.gp;
    return o;
}

float4 PS(PSIn i) : SV_Target {
    int kind = (int)(i.gp.x + 0.5);
    if (kind == 0) return i.col;
    if (kind == 1) {
        float4 c = ramp.SampleLevel(smp, float2(saturate(i.uv.x), i.gp.y), 0);
        return float4(c.rgb * c.a, c.a) * i.col.a;
    }
    if (kind == 2) {
        float2 o = i.gp.zw;
        float2 d = i.uv - o;
        float a  = dot(d, d);
        float od = dot(o, d);
        float disc  = od * od + a * (1.0 - dot(o, o));
        float denom = sqrt(max(disc, 0.0)) - od;
        float t = (denom > 1e-6) ? saturate(a / denom) : 0.0;
        float4 c = ramp.SampleLevel(smp, float2(t, i.gp.y), 0);
        return float4(c.rgb * c.a, c.a) * i.col.a;
    }
    if (kind == 3) {
        float4 c = tex0.SampleLevel(smp, i.uv, 0);
        return c * i.col.a;
    }
    if (kind == 5) {
        float4 c = tex0.SampleLevel(smpPt, i.uv, 0);
        return c * i.col.a;
    }
    float m = tex0.SampleLevel(smp, i.uv, 0).r;
    return i.col * m;
}
)HLSL";

template <class T> static void SafeRel(T*& p) { if (p) { p->Release(); p = nullptr; } }

// ============================================================================
//  Construction / lifetime
// ============================================================================
Renderer::Renderer() {
    m_verts.reserve(kMaxVerts);
    m_rampCPU.assign(size_t(kRampW) * kRampRows * 4, 0);
}
Renderer::~Renderer() { Shutdown(); }

bool Renderer::Initialize(HWND hwnd, int w, int h, bool vsync, int msaa) {
    m_hwnd = hwnd;
    m_width = std::max(1, w); m_height = std::max(1, h);
    m_vsync = vsync; m_msaa = std::max(1, msaa);
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    m_comInit = SUCCEEDED(hr);                       // RPC_E_CHANGED_MODE: someone else owns COM, fine
    if (!m_gdi) m_gdi = CreateCompatibleDC(nullptr);
    if (!CreateDevice() || !CreateSwapChain() || !CreatePipeline() || !CreateSizeResources()) {
        Shutdown();
        return false;
    }
    m_deviceLost = false;
    RebuildView();
    return true;
}

void Renderer::RebuildView() {
    m_view = ViewLayout::Compute(m_logicalW, m_logicalH, m_width, m_height, m_scaleMode);
    m_xf = m_user * m_view.logicalToPhysical;
}
void Renderer::SetLogicalSize(float w, float h) { Flush(); m_logicalW = std::max(1.f, w); m_logicalH = std::max(1.f, h); RebuildView(); }
void Renderer::SetScaleMode(ScaleMode m)        { Flush(); m_scaleMode = m; RebuildView(); }

bool Renderer::SetMsaa(int samples) {
    if (!m_dev) return false;
    samples = std::max(1, samples);
    UINT q1 = 0, q2 = 0;
    if (samples > 1) {
        m_dev->CheckMultisampleQualityLevels(DXGI_FORMAT_B8G8R8A8_UNORM, samples, &q1);
        m_dev->CheckMultisampleQualityLevels(DXGI_FORMAT_D24_UNORM_S8_UINT, samples, &q2);
        if (q1 == 0 || q2 == 0) return false;
    }
    if (samples == m_msaa) return true;
    Flush();
    ReleaseSizeResources();
    m_msaa = samples;
    return CreateSizeResources();
}

void Renderer::ReleaseSizeResources() {
    if (m_ctx) { m_ctx->OMSetRenderTargets(0, nullptr, nullptr); m_ctx->Flush(); }
    m_backRTV.Reset(); m_msaaRTV.Reset(); m_dsv.Reset();
    m_backTex.Reset(); m_msaaTex.Reset(); m_dsTex.Reset();
}

void Renderer::ReleaseDeviceResources() {
    ReleaseSizeResources();
    if (m_ctx) { m_ctx->ClearState(); m_ctx->Flush(); }
    m_vs.Reset(); m_ps.Reset(); m_layout.Reset(); m_vb.Reset(); m_cb.Reset();
    m_bsNormal.Reset(); m_bsNoColor.Reset(); m_rs.Reset();
    m_dsOff.Reset(); m_dsFillEO.Reset(); m_dsFillNZ.Reset(); m_dsCover.Reset();
    m_samp.Reset(); m_sampPt.Reset(); m_rampTex.Reset(); m_atlasTex.Reset(); m_whiteTex.Reset();
    m_rampSRV.Reset(); m_atlasSRV.Reset(); m_whiteSRV.Reset();
    for (auto& w : m_textures) if (auto t = w.lock()) { t->m_srv.Reset(); t->m_tex.Reset(); }
    m_swap.Reset(); m_ctx.Reset(); m_dev.Reset();
    m_verts.clear(); m_curSRV = nullptr; m_inFrame = false;
}

void Renderer::Shutdown() {
    ReleaseDeviceResources();
    for (auto& f : m_fonts) if (f.hf) DeleteObject(f.hf);
    m_fonts.clear(); m_fontMap.clear(); m_glyphs.clear();
    if (m_gdi) { DeleteDC(m_gdi); m_gdi = nullptr; }
    m_wic.Reset();
    m_textures.clear();
    if (m_comInit) { CoUninitialize(); m_comInit = false; }
}

bool Renderer::Recover() {
    int w = m_width, h = m_height;
    ReleaseDeviceResources();
    m_width = w; m_height = h;
    m_rampMap.clear(); m_rampNext = 0; m_rampDirtyMin = 1 << 30; m_rampDirtyMax = -1;
    ResetAtlas();
    if (!CreateDevice() || !CreateSwapChain() || !CreatePipeline() || !CreateSizeResources()) {
        m_deviceLost = true;
        return false;
    }
    for (auto& wk : m_textures) if (auto t = wk.lock()) UploadTexture(*t);
    m_deviceLost = false;
    RebuildView();
    return true;
}

// ============================================================================
//  Device / swap chain / pipeline
// ============================================================================
bool Renderer::CreateDevice() {
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#ifdef _DEBUG
    flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
    D3D_FEATURE_LEVEL got;
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels, 3, D3D11_SDK_VERSION,
                                   m_dev.ReleaseAndGetAddressOf(), &got, m_ctx.ReleaseAndGetAddressOf());
#ifdef _DEBUG
    if (FAILED(hr)) {     // debug layer (Graphics Tools) may not be installed
        flags &= ~D3D11_CREATE_DEVICE_DEBUG;
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels, 3, D3D11_SDK_VERSION,
                               m_dev.ReleaseAndGetAddressOf(), &got, m_ctx.ReleaseAndGetAddressOf());
    }
#endif
    if (FAILED(hr))       // no usable GPU: software rasteriser
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, levels, 3, D3D11_SDK_VERSION,
                               m_dev.ReleaseAndGetAddressOf(), &got, m_ctx.ReleaseAndGetAddressOf());
    if (FAILED(hr)) return false;

    // pick the highest supported MSAA level <= requested
    while (m_msaa > 1) {
        UINT q1 = 0, q2 = 0;
        m_dev->CheckMultisampleQualityLevels(DXGI_FORMAT_B8G8R8A8_UNORM, m_msaa, &q1);
        m_dev->CheckMultisampleQualityLevels(DXGI_FORMAT_D24_UNORM_S8_UINT, m_msaa, &q2);
        if (q1 > 0 && q2 > 0) break;
        m_msaa /= 2;
    }
    return true;
}

bool Renderer::CreateSwapChain() {
    ComPtr<IDXGIDevice> dxgiDev;
    if (FAILED(m_dev->QueryInterface(__uuidof(IDXGIDevice), (void**)dxgiDev.ReleaseAndGetAddressOf()))) return false;
    ComPtr<IDXGIAdapter> adapter;
    if (FAILED(dxgiDev->GetAdapter(adapter.ReleaseAndGetAddressOf()))) return false;
    ComPtr<IDXGIFactory2> factory;
    if (FAILED(adapter->GetParent(__uuidof(IDXGIFactory2), (void**)factory.ReleaseAndGetAddressOf()))) return false;

    DXGI_SWAP_CHAIN_DESC1 d = {};
    d.Width = m_width; d.Height = m_height;
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.BufferCount = 2;
    d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;       // Windows 10
    m_flip = true;
    HRESULT hr = factory->CreateSwapChainForHwnd(m_dev.Get(), m_hwnd, &d, nullptr, nullptr, m_swap.ReleaseAndGetAddressOf());
    if (FAILED(hr)) {                                   // fallback: legacy blt model
        d.BufferCount = 1; d.SwapEffect = DXGI_SWAP_EFFECT_DISCARD; m_flip = false;
        hr = factory->CreateSwapChainForHwnd(m_dev.Get(), m_hwnd, &d, nullptr, nullptr, m_swap.ReleaseAndGetAddressOf());
    }
    if (FAILED(hr)) return false;
    factory->MakeWindowAssociation(m_hwnd, DXGI_MWA_NO_ALT_ENTER);
    return true;
}

bool Renderer::CreatePipeline() {
    // ---- shaders -------------------------------------------------------------
    ComPtr<ID3DBlob> vsb, psb, err;
    UINT cf = D3DCOMPILE_OPTIMIZATION_LEVEL3;
    HRESULT hr = D3DCompile(kShaderSrc, strlen(kShaderSrc), "PoolShader", nullptr, nullptr, "VS", "vs_4_0", cf, 0,
                            vsb.ReleaseAndGetAddressOf(), err.ReleaseAndGetAddressOf());
    if (FAILED(hr)) { if (err) OutputDebugStringA((const char*)err->GetBufferPointer()); return false; }
    hr = D3DCompile(kShaderSrc, strlen(kShaderSrc), "PoolShader", nullptr, nullptr, "PS", "ps_4_0", cf, 0,
                    psb.ReleaseAndGetAddressOf(), err.ReleaseAndGetAddressOf());
    if (FAILED(hr)) { if (err) OutputDebugStringA((const char*)err->GetBufferPointer()); return false; }
    if (FAILED(m_dev->CreateVertexShader(vsb->GetBufferPointer(), vsb->GetBufferSize(), nullptr, m_vs.ReleaseAndGetAddressOf()))) return false;
    if (FAILED(m_dev->CreatePixelShader(psb->GetBufferPointer(), psb->GetBufferSize(), nullptr, m_ps.ReleaseAndGetAddressOf()))) return false;
    const D3D11_INPUT_ELEMENT_DESC il[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 8,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    if (FAILED(m_dev->CreateInputLayout(il, 4, vsb->GetBufferPointer(), vsb->GetBufferSize(), m_layout.ReleaseAndGetAddressOf()))) return false;

    // ---- buffers ---------------------------------------------------------------
    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = UINT(kMaxVerts * sizeof(Vertex));
    bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_VERTEX_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_dev->CreateBuffer(&bd, nullptr, m_vb.ReleaseAndGetAddressOf()))) return false;
    bd = {};
    bd.ByteWidth = 16; bd.Usage = D3D11_USAGE_DEFAULT; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    if (FAILED(m_dev->CreateBuffer(&bd, nullptr, m_cb.ReleaseAndGetAddressOf()))) return false;

    // ---- blend / raster / depth-stencil / sampler ------------------------------
    D3D11_BLEND_DESC bl = {};
    auto& rt = bl.RenderTarget[0];
    rt.BlendEnable = TRUE;
    rt.SrcBlend = D3D11_BLEND_ONE;  rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA; rt.BlendOp = D3D11_BLEND_OP_ADD;
    rt.SrcBlendAlpha = D3D11_BLEND_ONE; rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA; rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(m_dev->CreateBlendState(&bl, m_bsNormal.ReleaseAndGetAddressOf()))) return false;
    bl = {};
    bl.RenderTarget[0].RenderTargetWriteMask = 0;
    if (FAILED(m_dev->CreateBlendState(&bl, m_bsNoColor.ReleaseAndGetAddressOf()))) return false;

    D3D11_RASTERIZER_DESC rd = {};
    rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE; rd.ScissorEnable = TRUE; rd.MultisampleEnable = TRUE;
    if (FAILED(m_dev->CreateRasterizerState(&rd, m_rs.ReleaseAndGetAddressOf()))) return false;

    D3D11_DEPTH_STENCIL_DESC ds = {};
    ds.DepthEnable = FALSE; ds.StencilEnable = FALSE;
    if (FAILED(m_dev->CreateDepthStencilState(&ds, m_dsOff.ReleaseAndGetAddressOf()))) return false;

    ds.StencilEnable = TRUE; ds.StencilReadMask = 0xFF; ds.StencilWriteMask = 0xFF;
    D3D11_DEPTH_STENCILOP_DESC op = { D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_INVERT, D3D11_COMPARISON_ALWAYS };
    ds.FrontFace = op; ds.BackFace = op;                                      // even-odd
    if (FAILED(m_dev->CreateDepthStencilState(&ds, m_dsFillEO.ReleaseAndGetAddressOf()))) return false;
    ds.FrontFace = { D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_INCR, D3D11_COMPARISON_ALWAYS };   // non-zero (wrap)
    ds.BackFace  = { D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_DECR, D3D11_COMPARISON_ALWAYS };
    if (FAILED(m_dev->CreateDepthStencilState(&ds, m_dsFillNZ.ReleaseAndGetAddressOf()))) return false;
    op = { D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_ZERO, D3D11_COMPARISON_NOT_EQUAL };          // cover + clear
    ds.FrontFace = op; ds.BackFace = op;
    if (FAILED(m_dev->CreateDepthStencilState(&ds, m_dsCover.ReleaseAndGetAddressOf()))) return false;

    D3D11_SAMPLER_DESC sd = {};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.ComparisonFunc = D3D11_COMPARISON_NEVER; sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(m_dev->CreateSamplerState(&sd, m_samp.ReleaseAndGetAddressOf()))) return false;
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    if (FAILED(m_dev->CreateSamplerState(&sd, m_sampPt.ReleaseAndGetAddressOf()))) return false;

    // ---- gradient ramp, glyph atlas, 1x1 white ---------------------------------
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = kRampW; td.Height = kRampRows; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(m_dev->CreateTexture2D(&td, nullptr, m_rampTex.ReleaseAndGetAddressOf()))) return false;
    if (FAILED(m_dev->CreateShaderResourceView(m_rampTex.Get(), nullptr, m_rampSRV.ReleaseAndGetAddressOf()))) return false;

    td.Width = td.Height = kAtlasSize; td.Format = DXGI_FORMAT_R8_UNORM;
    if (FAILED(m_dev->CreateTexture2D(&td, nullptr, m_atlasTex.ReleaseAndGetAddressOf()))) return false;
    if (FAILED(m_dev->CreateShaderResourceView(m_atlasTex.Get(), nullptr, m_atlasSRV.ReleaseAndGetAddressOf()))) return false;

    const uint32_t white = 0xFFFFFFFFu;
    td.Width = td.Height = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    D3D11_SUBRESOURCE_DATA sr = { &white, 4, 0 };
    if (FAILED(m_dev->CreateTexture2D(&td, &sr, m_whiteTex.ReleaseAndGetAddressOf()))) return false;
    if (FAILED(m_dev->CreateShaderResourceView(m_whiteTex.Get(), nullptr, m_whiteSRV.ReleaseAndGetAddressOf()))) return false;

    // ramp cache restarts empty after a device (re)creation
    m_rampMap.clear(); m_rampNext = 0; m_rampDirtyMin = 1 << 30; m_rampDirtyMax = -1;
    ResetAtlas();
    return true;
}

bool Renderer::CreateSizeResources() {
    if (FAILED(m_swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)m_backTex.ReleaseAndGetAddressOf()))) return false;
    if (FAILED(m_dev->CreateRenderTargetView(m_backTex.Get(), nullptr, m_backRTV.ReleaseAndGetAddressOf()))) return false;

    D3D11_TEXTURE2D_DESC td = {};
    td.Width = m_width; td.Height = m_height; td.MipLevels = 1; td.ArraySize = 1;
    td.SampleDesc.Count = m_msaa; td.Usage = D3D11_USAGE_DEFAULT;
    if (m_msaa > 1) {
        td.Format = DXGI_FORMAT_B8G8R8A8_UNORM; td.BindFlags = D3D11_BIND_RENDER_TARGET;
        if (FAILED(m_dev->CreateTexture2D(&td, nullptr, m_msaaTex.ReleaseAndGetAddressOf()))) return false;
        if (FAILED(m_dev->CreateRenderTargetView(m_msaaTex.Get(), nullptr, m_msaaRTV.ReleaseAndGetAddressOf()))) return false;
    }
    td.Format = DXGI_FORMAT_D24_UNORM_S8_UINT; td.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    if (FAILED(m_dev->CreateTexture2D(&td, nullptr, m_dsTex.ReleaseAndGetAddressOf()))) return false;
    if (FAILED(m_dev->CreateDepthStencilView(m_dsTex.Get(), nullptr, m_dsv.ReleaseAndGetAddressOf()))) return false;

    const float cb[4] = { float(m_width), float(m_height), 0.f, 0.f };
    m_ctx->UpdateSubresource(m_cb.Get(), 0, nullptr, cb, 0, 0);
    return true;
}

bool Renderer::Resize(int w, int h) {
    if (!m_dev || !m_swap || w <= 0 || h <= 0) return true;        // minimised: ignore
    if (w == m_width && h == m_height) return true;
    Flush();
    ReleaseSizeResources();
    m_width = w; m_height = h;
    HRESULT hr = m_swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0);
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) { m_deviceLost = true; return false; }
    if (FAILED(hr)) return false;
    bool ok = CreateSizeResources();
    RebuildView();
    return ok;
}

// ============================================================================
//  Frame
// ============================================================================
bool Renderer::BeginFrame() {
    if (!m_dev || m_deviceLost || !m_backRTV) return false;
    m_stats = FrameStats();
    m_verts.clear(); m_curSRV = nullptr;
    ID3D11RenderTargetView* rtv = (m_msaa > 1) ? m_msaaRTV.Get() : m_backRTV.Get();
    m_ctx->OMSetRenderTargets(1, &rtv, m_dsv.Get());
    D3D11_VIEWPORT vp = { 0.f, 0.f, float(m_width), float(m_height), 0.f, 1.f };
    m_ctx->RSSetViewports(1, &vp);
    m_ctx->ClearDepthStencilView(m_dsv.Get(), D3D11_CLEAR_STENCIL, 1.f, 0);

    m_ctx->IASetInputLayout(m_layout.Get());
    m_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_ctx->VSSetShader(m_vs.Get(), nullptr, 0);
    m_ctx->PSSetShader(m_ps.Get(), nullptr, 0);
    ID3D11Buffer* cb = m_cb.Get(); m_ctx->VSSetConstantBuffers(0, 1, &cb);
    ID3D11SamplerState* ss[2] = { m_samp.Get(), m_sampPt.Get() }; m_ctx->PSSetSamplers(0, 2, ss);
    m_ctx->RSSetState(m_rs.Get());
    m_ctx->OMSetBlendState(m_bsNormal.Get(), nullptr, 0xFFFFFFFFu);
    m_ctx->OMSetDepthStencilState(m_dsOff.Get(), 0);

    // letterbox/pillarbox bars first, then confine drawing to the logical canvas
    const float bar[4] = { m_barColor.r, m_barColor.g, m_barColor.b, m_barColor.a };
    m_ctx->ClearRenderTargetView(rtv, bar);
    m_clipStack.clear();
    if (m_clipToCanvas)
        m_clipStack.push_back(RECT{ (LONG)m_view.viewport.left, (LONG)m_view.viewport.top, (LONG)m_view.viewport.right, (LONG)m_view.viewport.bottom });
    else
        m_clipStack.push_back(RECT{ 0, 0, m_width, m_height });
    ApplyScissor();
    m_user = Matrix3x2::Identity();
    m_xf = m_view.logicalToPhysical;
    m_inFrame = true;
    return true;
}

void Renderer::Clear(const Color& c) {
    if (!m_inFrame) return;
    Flush();
    const float col[4] = { c.r, c.g, c.b, c.a };
    ID3D11RenderTargetView* rtv = (m_msaa > 1) ? m_msaaRTV.Get() : m_backRTV.Get();
    m_ctx->ClearRenderTargetView(rtv, col);
}

HRESULT Renderer::EndFrame() {
    if (!m_inFrame) return S_OK;
    Flush();
    m_inFrame = false;
    if (m_msaa > 1)
        m_ctx->ResolveSubresource(m_backTex.Get(), 0, m_msaaTex.Get(), 0, DXGI_FORMAT_B8G8R8A8_UNORM);
    HRESULT hr = m_swap->Present(m_vsync ? 1 : 0, 0);
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
        m_deviceLost = true;
    }
    return hr;
}

void Renderer::ApplyScissor() {
    if (m_ctx && !m_clipStack.empty()) m_ctx->RSSetScissorRects(1, &m_clipStack.back());
}
void Renderer::PushClip(const Rect& r) {
    Vec2 c[4] = { m_xf.Apply({ r.left, r.top }), m_xf.Apply({ r.right, r.top }),
                  m_xf.Apply({ r.right, r.bottom }), m_xf.Apply({ r.left, r.bottom }) };
    float l = c[0].x, t = c[0].y, rr = c[0].x, b = c[0].y;
    for (int i = 1; i < 4; ++i) { l = std::min(l, c[i].x); t = std::min(t, c[i].y); rr = std::max(rr, c[i].x); b = std::max(b, c[i].y); }
    RECT cur = m_clipStack.empty() ? RECT{ 0, 0, m_width, m_height } : m_clipStack.back();
    RECT n = { std::max(cur.left,  (LONG)std::floor(l)),  std::max(cur.top,    (LONG)std::floor(t)),
               std::min(cur.right, (LONG)std::ceil(rr)),  std::min(cur.bottom, (LONG)std::ceil(b)) };
    if (n.right < n.left) n.right = n.left;
    if (n.bottom < n.top) n.bottom = n.top;
    Flush();
    m_clipStack.push_back(n);
    ApplyScissor();
}
void Renderer::PopClip() {
    if (m_clipStack.size() <= 1) return;
    Flush();
    m_clipStack.pop_back();
    ApplyScissor();
}

// ============================================================================
//  Batching
// ============================================================================
void Renderer::Reserve(size_t n) {
    if (m_verts.size() + n > kMaxVerts) Flush();
}

void Renderer::SetTexture(ID3D11ShaderResourceView* srv) {
    if (srv != m_curSRV) { Flush(); m_curSRV = srv; }
}

void Renderer::Flush() {
    if (!m_ctx || m_verts.empty()) return;

    if (m_rampDirtyMax >= m_rampDirtyMin) {                          // upload new gradient rows
        D3D11_BOX box = { 0u, UINT(m_rampDirtyMin), 0u, UINT(kRampW), UINT(m_rampDirtyMax + 1), 1u };
        m_ctx->UpdateSubresource(m_rampTex.Get(), 0, &box,
                                 &m_rampCPU[size_t(m_rampDirtyMin) * kRampW * 4], kRampW * 4, 0);
        m_rampDirtyMin = 1 << 30; m_rampDirtyMax = -1;
    }

    D3D11_MAPPED_SUBRESOURCE ms;
    if (SUCCEEDED(m_ctx->Map(m_vb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) {
        memcpy(ms.pData, m_verts.data(), m_verts.size() * sizeof(Vertex));
        m_ctx->Unmap(m_vb.Get(), 0);
        UINT stride = sizeof(Vertex), off = 0;
        ID3D11Buffer* vb = m_vb.Get();
        m_ctx->IASetVertexBuffers(0, 1, &vb, &stride, &off);
        ID3D11ShaderResourceView* srvs[2] = { m_curSRV ? m_curSRV : m_whiteSRV.Get(), m_rampSRV.Get() };
        m_ctx->PSSetShaderResources(0, 2, srvs);
        m_ctx->Draw(UINT(m_verts.size()), 0);
        m_stats.drawCalls++; m_stats.vertices += int(m_verts.size());
    }
    m_verts.clear();
}

// ---------------------------------------------------------------- gradients -
static uint64_t HashStops(const Paint& p) {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](const void* d, size_t n) {
        const uint8_t* b = static_cast<const uint8_t*>(d);
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
    };
    mix(&p.stopCount, sizeof(int));
    for (int i = 0; i < p.stopCount; ++i) mix(&p.stops[i], sizeof(GradientStop));
    return h;
}

int Renderer::AcquireRamp(const Paint& p) {
    uint64_t key = HashStops(p);
    auto it = m_rampMap.find(key);
    if (it != m_rampMap.end()) return it->second;

    if (m_rampNext >= kRampRows) {          // table full: draw what we have, then recycle every row
        Flush();
        m_rampMap.clear(); m_rampNext = 0;
    }
    int row = m_rampNext++;
    GradientStop st[Paint::kMaxStops];
    int n = p.stopCount;
    for (int i = 0; i < n; ++i) st[i] = p.stops[i];
    std::stable_sort(st, st + n, [](const GradientStop& a, const GradientStop& b) { return a.position < b.position; });

    uint8_t* dst = &m_rampCPU[size_t(row) * kRampW * 4];
    for (int x = 0; x < kRampW; ++x) {
        float t = float(x) / float(kRampW - 1);
        Color c;
        if (t <= st[0].position) c = st[0].color;
        else if (t >= st[n - 1].position) c = st[n - 1].color;
        else {
            int i = 0;
            while (i + 1 < n && t > st[i + 1].position) ++i;
            float span = st[i + 1].position - st[i].position;
            float f = span > 1e-6f ? (t - st[i].position) / span : 1.f;
            const Color& a = st[i].color; const Color& b = st[i + 1].color;
            c = Color(a.r + (b.r - a.r) * f, a.g + (b.g - a.g) * f, a.b + (b.b - a.b) * f, a.a + (b.a - a.a) * f);
        }
        auto q = [](float v) { return uint8_t(std::min(255.f, std::max(0.f, v * 255.f + 0.5f))); };
        dst[x * 4 + 0] = q(c.r); dst[x * 4 + 1] = q(c.g); dst[x * 4 + 2] = q(c.b); dst[x * 4 + 3] = q(c.a);
    }
    m_rampDirtyMin = std::min(m_rampDirtyMin, row);
    m_rampDirtyMax = std::max(m_rampDirtyMax, row);
    m_rampMap[key] = row;
    return row;
}

Renderer::PaintCtx Renderer::Prepare(const Paint& p) {
    PaintCtx c;
    if (p.kind == Paint::Kind::Solid || p.stopCount == 0) {
        float A = p.color.a * p.opacity;
        c.kind = 0; c.r = p.color.r * A; c.g = p.color.g * A; c.b = p.color.b * A; c.a = A;
        return c;
    }
    c.rampV = (float(AcquireRamp(p)) + 0.5f) / float(kRampRows);   // may Flush(): must precede vertex emission
    c.r = c.g = c.b = 1.f; c.a = p.opacity;
    if (p.kind == Paint::Kind::Linear) {
        c.kind = 1; c.start = p.start;
        Vec2 d = p.end - p.start; float l2 = Dot(d, d);
        c.dir = d; c.invLen2 = l2 > 1e-8f ? 1.f / l2 : 0.f;
    } else {
        c.kind = 2; c.center = p.center;
        c.invRx = 1.f / std::max(p.radiusX, 1e-4f);
        c.invRy = 1.f / std::max(p.radiusY, 1e-4f);
        Vec2 o(p.originOffset.x * c.invRx, p.originOffset.y * c.invRy);
        float ol = Length(o);
        if (ol > 0.999f) o = o * (0.999f / ol);
        c.origin = o;
    }
    return c;
}

void Renderer::PutUV(const PaintCtx& pc, Vec2 local, float u, float v) {
    Vec2 w = m_xf.Apply(local);
    Vertex vt;
    vt.x = w.x; vt.y = w.y; vt.u = u; vt.v = v;
    vt.r = pc.r; vt.g = pc.g; vt.b = pc.b; vt.a = pc.a;
    vt.k = float(pc.kind); vt.p1 = pc.rampV; vt.p2 = pc.origin.x; vt.p3 = pc.origin.y;
    m_verts.push_back(vt);
}

void Renderer::Put(const PaintCtx& pc, Vec2 local) {
    float u = 0.f, v = 0.f;
    if (pc.kind == 1) u = Dot(local - pc.start, pc.dir) * pc.invLen2;
    else if (pc.kind == 2) { u = (local.x - pc.center.x) * pc.invRx; v = (local.y - pc.center.y) * pc.invRy; }
    PutUV(pc, local, u, v);
}

void Renderer::AddTri(const PaintCtx& pc, Vec2 a, Vec2 b, Vec2 c) {
    Reserve(3); Put(pc, a); Put(pc, b); Put(pc, c);
}
void Renderer::AddTris(const PaintCtx& pc, const TriList& t) {
    for (size_t i = 0; i + 2 < t.size(); i += 3) AddTri(pc, t[i], t[i + 1], t[i + 2]);
}
void Renderer::AddQuad(const PaintCtx& pc, Vec2 a, Vec2 b, Vec2 c, Vec2 d) {
    AddTri(pc, a, b, c); AddTri(pc, a, c, d);
}

// ============================================================================
//  Primitives
// ============================================================================
static bool IsConvexSimple(const std::vector<Vec2>& p) {
    size_t n = p.size();
    if (n < 3) return false;
    float total = 0.f; int sign = 0;
    for (size_t i = 0; i < n; ++i) {
        Vec2 e0 = p[(i + 1) % n] - p[i], e1 = p[(i + 2) % n] - p[(i + 1) % n];
        float cr = Cross(e0, e1), dt = Dot(e0, e1);
        if (std::fabs(cr) < 1e-6f && dt >= 0.f) continue;             // collinear forward
        int s = cr > 0 ? 1 : -1;
        if (sign == 0) sign = s; else if (s != sign) return false;
        total += std::atan2(cr, dt);
    }
    return sign != 0 && std::fabs(std::fabs(total) - 2.f * kPi) < 0.01f;
}

void Renderer::FillConvex(const std::vector<Vec2>& poly, const PaintCtx& pc) {
    if (poly.size() < 3) return;
    Vec2 c;
    for (auto& p : poly) { c.x += p.x; c.y += p.y; }
    c.x /= float(poly.size()); c.y /= float(poly.size());
    for (size_t i = 0; i < poly.size(); ++i) AddTri(pc, c, poly[i], poly[(i + 1) % poly.size()]);
}

void Renderer::FillContoursStencil(const std::vector<Path::Contour>& cs, const PaintCtx& pc, FillRule rule) {
    float minx = 1e30f, miny = 1e30f, maxx = -1e30f, maxy = -1e30f;
    for (auto& c : cs) for (auto& p : c.pts) {
        minx = std::min(minx, p.x); miny = std::min(miny, p.y); maxx = std::max(maxx, p.x); maxy = std::max(maxy, p.y);
    }
    if (minx > maxx) return;
    Flush();
    m_stats.stencilFills++;

    // pass 1: write coverage into the stencil buffer only
    m_ctx->OMSetBlendState(m_bsNoColor.Get(), nullptr, 0xFFFFFFFFu);
    m_ctx->OMSetDepthStencilState(rule == FillRule::EvenOdd ? m_dsFillEO.Get() : m_dsFillNZ.Get(), 0);
    PaintCtx dummy;
    for (auto& c : cs) {
        if (c.pts.size() < 3) continue;
        for (size_t i = 1; i + 1 < c.pts.size(); ++i) AddTri(dummy, c.pts[0], c.pts[i], c.pts[i + 1]);
    }
    Flush();

    // pass 2: paint where stencil != 0 and reset it
    m_ctx->OMSetBlendState(m_bsNormal.Get(), nullptr, 0xFFFFFFFFu);
    m_ctx->OMSetDepthStencilState(m_dsCover.Get(), 0);
    AddQuad(pc, { minx - 1, miny - 1 }, { maxx + 1, miny - 1 }, { maxx + 1, maxy + 1 }, { minx - 1, maxy + 1 });
    Flush();
    m_ctx->OMSetDepthStencilState(m_dsOff.Get(), 0);
}

void Renderer::StrokeContours(const std::vector<Path::Contour>& cs, const PaintCtx& pc, float w, const StrokeStyle* s) {
    StrokeStyle def;
    const StrokeStyle& st = s ? *s : def;
    TriList t;
    for (auto& c : cs) {
        t.clear();
        BuildStroke(c.pts, c.closed, w, st, t);
        AddTris(pc, t);
    }
}

void Renderer::FillRect(const Rect& r, const Paint& p) {
    PaintCtx pc = Prepare(p);
    AddQuad(pc, { r.left, r.top }, { r.right, r.top }, { r.right, r.bottom }, { r.left, r.bottom });
}
void Renderer::DrawRect(const Rect& r, const Paint& p, float w, const StrokeStyle* s) {
    DrawPolyline({ { r.left, r.top }, { r.right, r.top }, { r.right, r.bottom }, { r.left, r.bottom } }, true, p, w, s);
}
void Renderer::FillRoundedRect(const Rect& r, float rx, float ry, const Paint& p) {
    PaintCtx pc = Prepare(p);
    std::vector<Vec2> poly; BuildRoundedRectPolygon(r, rx, ry, poly);
    FillConvex(poly, pc);
}
void Renderer::DrawRoundedRect(const Rect& r, float rx, float ry, const Paint& p, float w, const StrokeStyle* s) {
    std::vector<Vec2> poly; BuildRoundedRectPolygon(r, rx, ry, poly);
    DrawPolyline(poly, true, p, w, s);
}
void Renderer::FillEllipse(Vec2 c, float rx, float ry, const Paint& p) {
    PaintCtx pc = Prepare(p);
    std::vector<Vec2> poly; BuildEllipsePolygon(c, rx, ry, poly);
    FillConvex(poly, pc);
}
void Renderer::DrawEllipse(Vec2 c, float rx, float ry, const Paint& p, float w, const StrokeStyle* s) {
    std::vector<Vec2> poly; BuildEllipsePolygon(c, rx, ry, poly);
    DrawPolyline(poly, true, p, w, s);
}
void Renderer::DrawLine(Vec2 a, Vec2 b, const Paint& p, float w, const StrokeStyle* s) {
    DrawPolyline({ a, b }, false, p, w, s);
}
void Renderer::DrawPolyline(const std::vector<Vec2>& pts, bool closed, const Paint& p, float w, const StrokeStyle* s) {
    PaintCtx pc = Prepare(p);
    StrokeStyle def; const StrokeStyle& st = s ? *s : def;
    TriList t; BuildStroke(pts, closed, w, st, t);
    AddTris(pc, t);
}
void Renderer::FillPath(const Path& path, const Paint& p, FillRule rule) {
    const auto& cs = path.Contours();
    if (cs.empty()) return;
    PaintCtx pc = Prepare(p);
    if (cs.size() == 1 && IsConvexSimple(cs[0].pts)) { FillConvex(cs[0].pts, pc); return; }
    FillContoursStencil(cs, pc, rule);
}
void Renderer::FillPolygon(const std::vector<Vec2>& pts, const Paint& p, FillRule rule) {
    Path path; path.AddPolygon(pts, true);
    FillPath(path, p, rule);
}
void Renderer::DrawPath(const Path& path, const Paint& p, float w, const StrokeStyle* s) {
    if (path.Empty()) return;
    PaintCtx pc = Prepare(p);
    StrokeContours(path.Contours(), pc, w, s);
}

// ============================================================================
//  Bitmaps (WIC decode -> D3D11 texture)
// ============================================================================
bool Renderer::EnsureWIC() {
    if (m_wic) return true;
    return SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                      __uuidof(IWICImagingFactory), (void**)m_wic.ReleaseAndGetAddressOf()));
}

bool Renderer::UploadTexture(D3DTexture& t) {
    if (!m_dev || t.m_pixels.empty()) return false;
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = t.m_w; td.Height = t.m_h; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA sr = { t.m_pixels.data(), UINT(t.m_w * 4), 0 };
    if (FAILED(m_dev->CreateTexture2D(&td, &sr, t.m_tex.ReleaseAndGetAddressOf()))) return false;
    return SUCCEEDED(m_dev->CreateShaderResourceView(t.m_tex.Get(), nullptr, t.m_srv.ReleaseAndGetAddressOf()));
}

std::shared_ptr<Texture> Renderer::MakeTexture(std::vector<uint8_t>&& px, int w, int h) {
    auto t = std::make_shared<D3DTexture>();
    t->m_w = w; t->m_h = h; t->m_pixels = std::move(px);
    if (!UploadTexture(*t)) return nullptr;
    m_textures.erase(std::remove_if(m_textures.begin(), m_textures.end(),
                     [](const std::weak_ptr<D3DTexture>& x) { return x.expired(); }), m_textures.end());
    m_textures.push_back(t);
    return t;
}

std::shared_ptr<Texture> Renderer::CreateTextureFromBGRA(const uint8_t* px, int w, int h) {
    if (!px || w <= 0 || h <= 0) return nullptr;
    return MakeTexture(std::vector<uint8_t>(px, px + size_t(w) * h * 4), w, h);
}

std::shared_ptr<Texture> Renderer::DecodeWIC(IWICBitmapDecoder* dec) {
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(dec->GetFrame(0, frame.ReleaseAndGetAddressOf()))) return nullptr;
    ComPtr<IWICFormatConverter> conv;
    if (FAILED(m_wic->CreateFormatConverter(conv.ReleaseAndGetAddressOf()))) return nullptr;
    if (FAILED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeMedianCut))) return nullptr;
    UINT w = 0, h = 0;
    if (FAILED(conv->GetSize(&w, &h)) || !w || !h) return nullptr;
    std::vector<uint8_t> px(size_t(w) * h * 4);
    if (FAILED(conv->CopyPixels(nullptr, w * 4, UINT(px.size()), px.data()))) return nullptr;
    return MakeTexture(std::move(px), int(w), int(h));
}

std::shared_ptr<Texture> Renderer::LoadTextureFromResource(int resId, LPCWSTR resType, HMODULE module) {
    if (!m_dev || !EnsureWIC()) return nullptr;
    if (!module) module = GetModuleHandleW(nullptr);
    HRSRC hr = FindResourceW(module, MAKEINTRESOURCEW(resId), resType);
    if (!hr) return nullptr;
    HGLOBAL hg = LoadResource(module, hr);
    DWORD size = SizeofResource(module, hr);
    void* data = hg ? LockResource(hg) : nullptr;
    if (!data || !size) return nullptr;
    ComPtr<IWICStream> stream;
    if (FAILED(m_wic->CreateStream(stream.ReleaseAndGetAddressOf()))) return nullptr;
    if (FAILED(stream->InitializeFromMemory(static_cast<BYTE*>(data), size))) return nullptr;
    ComPtr<IWICBitmapDecoder> dec;
    if (FAILED(m_wic->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, dec.ReleaseAndGetAddressOf()))) return nullptr;
    return DecodeWIC(dec.Get());
}

std::shared_ptr<Texture> Renderer::LoadTextureFromFile(const wchar_t* path) {
    if (!m_dev || !EnsureWIC()) return nullptr;
    ComPtr<IWICBitmapDecoder> dec;
    if (FAILED(m_wic->CreateDecoderFromFilename(path, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, dec.ReleaseAndGetAddressOf()))) return nullptr;
    return DecodeWIC(dec.Get());
}

void Renderer::DrawBitmap(const Texture& tex, const Rect& d, float opacity, const Rect* src, BitmapFilter filter) {
    const D3DTexture* dt = dynamic_cast<const D3DTexture*>(&tex);       // CPU-only textures cannot be drawn on the GPU
    if (!dt || !dt->m_srv) return;
    const D3DTexture& t = *dt;
    SetTexture(t.m_srv.Get());
    PaintCtx pc; pc.kind = (filter == BitmapFilter::Nearest) ? 5 : 3; pc.r = pc.g = pc.b = 1.f; pc.a = opacity;
    float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
    if (src) { u0 = src->left / t.m_w; v0 = src->top / t.m_h; u1 = src->right / t.m_w; v1 = src->bottom / t.m_h; }
    Reserve(6);
    PutUV(pc, { d.left, d.top }, u0, v0);     PutUV(pc, { d.right, d.top }, u1, v0);    PutUV(pc, { d.right, d.bottom }, u1, v1);
    PutUV(pc, { d.left, d.top }, u0, v0);     PutUV(pc, { d.right, d.bottom }, u1, v1); PutUV(pc, { d.left, d.bottom }, u0, v1);
}

// ============================================================================
//  Text: GDI glyph rasteriser -> R8 atlas -> textured quads
// ============================================================================
void Renderer::ResetAtlas() {
    m_glyphs.clear();
    m_atlasX = 1; m_atlasY = 1; m_atlasRowH = 0;
}

int Renderer::GetFont(const TextFormat& f) {
    std::wstring key = f.family + L"|" + std::to_wstring(int(std::lround(f.size))) + (f.bold ? L"|b" : L"") + (f.italic ? L"|i" : L"");
    auto it = m_fontMap.find(key);
    if (it != m_fontMap.end()) return it->second;
    if (m_fonts.size() > 200) {                         // many window sizes were tried: recycle the cache
        Flush();
        for (auto& old : m_fonts) if (old.hf) DeleteObject(old.hf);
        m_fonts.clear(); m_fontMap.clear(); ResetAtlas();
    }
    FontData fd;
    fd.hf = CreateFontW(-int(std::lround(f.size)), 0, 0, 0, f.bold ? FW_BOLD : FW_NORMAL, f.italic ? TRUE : FALSE, FALSE, FALSE,
                        DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                        f.family.c_str());
    HGDIOBJ old = SelectObject(m_gdi, fd.hf);
    TEXTMETRICW tm = {};
    GetTextMetricsW(m_gdi, &tm);
    SelectObject(m_gdi, old);
    fd.ascent = tm.tmAscent;
    fd.lineHeight = tm.tmHeight + tm.tmExternalLeading;
    m_fonts.push_back(fd);
    int idx = int(m_fonts.size()) - 1;
    m_fontMap[key] = idx;
    return idx;
}

Renderer::GlyphInfo Renderer::GetGlyph(int font, wchar_t ch) {
    uint64_t key = (uint64_t(uint32_t(font)) << 32) | uint32_t(ch);
    auto it = m_glyphs.find(key);
    if (it != m_glyphs.end()) return it->second;

    GlyphInfo gi;
    HGDIOBJ old = SelectObject(m_gdi, m_fonts[font].hf);
    GLYPHMETRICS gm = {};
    const MAT2 mat = { { 0, 1 }, { 0, 0 }, { 0, 0 }, { 0, 1 } };
    DWORD sz = GetGlyphOutlineW(m_gdi, ch, GGO_GRAY8_BITMAP, &gm, 0, nullptr, &mat);
    if (sz == GDI_ERROR) {                                   // missing glyph: advance only
        int w = 0; GetCharWidth32W(m_gdi, ch, ch, &w);
        gi.adv = w;
    } else {
        gi.adv = gm.gmCellIncX;
        if (sz > 0 && gm.gmBlackBoxX > 0 && gm.gmBlackBoxY > 0) {
            std::vector<uint8_t> raw(sz);
            GetGlyphOutlineW(m_gdi, ch, GGO_GRAY8_BITMAP, &gm, sz, raw.data(), &mat);
            int w = int(gm.gmBlackBoxX), h = int(gm.gmBlackBoxY), pitch = (w + 3) & ~3;
            std::vector<uint8_t> a(size_t(w) * h);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    a[size_t(y) * w + x] = uint8_t(std::min(255, int(raw[size_t(y) * pitch + x]) * 4));   // 0..64 -> 0..255

            auto place = [&](int& px, int& py) {
                if (m_atlasX + w + 1 > kAtlasSize) { m_atlasX = 1; m_atlasY += m_atlasRowH + 1; m_atlasRowH = 0; }
                if (m_atlasY + h + 1 > kAtlasSize) return false;
                px = m_atlasX; py = m_atlasY; m_atlasX += w + 1; m_atlasRowH = std::max(m_atlasRowH, h);
                return true;
            };
            int px = 0, py = 0;
            if (!place(px, py)) {                            // atlas full: draw pending text, start over
                Flush(); ResetAtlas();
                place(px, py);
            }
            D3D11_BOX box = { UINT(px), UINT(py), 0u, UINT(px + w), UINT(py + h), 1u };
            m_ctx->UpdateSubresource(m_atlasTex.Get(), 0, &box, a.data(), UINT(w), 0);
            gi.w = w; gi.h = h; gi.bx = gm.gmptGlyphOrigin.x; gi.by = gm.gmptGlyphOrigin.y;
            gi.u0 = float(px) / kAtlasSize;     gi.v0 = float(py) / kAtlasSize;
            gi.u1 = float(px + w) / kAtlasSize; gi.v1 = float(py + h) / kAtlasSize;
        }
    }
    SelectObject(m_gdi, old);
    m_glyphs[key] = gi;
    return gi;
}

float Renderer::MeasureLine(const std::wstring& s, int font) {
    float w = 0;
    for (wchar_t ch : s) if (ch >= 32) w += float(GetGlyph(font, ch).adv);
    return w;
}

void Renderer::Layout(const std::wstring& text, const TextFormat& f, int font, float maxW, std::vector<TextLine>& out) {
    out.clear();
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t nl = text.find(L'\n', pos);
        std::wstring para = text.substr(pos, nl == std::wstring::npos ? std::wstring::npos : nl - pos);
        if (!para.empty() && para.back() == L'\r') para.pop_back();
        if (!f.wrap || maxW <= 0.f) {
            out.push_back({ para, MeasureLine(para, font) });
        } else {
            std::wstring line; size_t i = 0;
            while (i < para.size()) {
                size_t sp = para.find(L' ', i);
                std::wstring word = para.substr(i, sp == std::wstring::npos ? std::wstring::npos : sp - i);
                i = (sp == std::wstring::npos) ? para.size() : sp + 1;
                std::wstring cand = line.empty() ? word : line + L" " + word;
                if (MeasureLine(cand, font) <= maxW) { line = cand; continue; }
                if (!line.empty()) { out.push_back({ line, MeasureLine(line, font) }); line.clear(); }
                while (MeasureLine(word, font) > maxW && word.size() > 1) {   // very long word: break by character
                    size_t k = 1;
                    while (k < word.size() && MeasureLine(word.substr(0, k + 1), font) <= maxW) ++k;
                    out.push_back({ word.substr(0, k), MeasureLine(word.substr(0, k), font) });
                    word.erase(0, k);
                }
                line = word;
            }
            out.push_back({ line, MeasureLine(line, font) });
        }
        if (nl == std::wstring::npos) break;
        pos = nl + 1;
    }
}

// Text is rasterised at the REAL on-screen pixel size (font size x current scale) so it is
// perfectly sharp at every resolution, then positioned back in logical units.
static float TransformScale(const Matrix3x2& m) { return std::sqrt(std::fabs(m.m11 * m.m22 - m.m12 * m.m21)); }

void Renderer::DrawText(const std::wstring& text, const TextFormat& fmt, const Rect& layout, const Paint& p) {
    if (text.empty() || !m_dev) return;
    const float s = TransformScale(m_xf);
    if (s < 0.05f) return;
    TextFormat pf = fmt;
    pf.size = float(std::max(1, int(std::lround(fmt.size * s))));          // physical pixel size
    const float se = pf.size / std::max(fmt.size, 0.01f);                  // effective physical px per logical unit
    int font = GetFont(pf);
    std::vector<TextLine> lines;
    Layout(text, pf, font, layout.Width() * se, lines);

    const float lh = float(m_fonts[font].lineHeight) / se, asc = float(m_fonts[font].ascent) / se;
    const float totalH = lh * float(lines.size());
    float y0 = layout.top;
    if (fmt.paraAlign == ParaAlign::Center) y0 += (layout.Height() - totalH) * 0.5f;
    else if (fmt.paraAlign == ParaAlign::Far) y0 += layout.Height() - totalH;

    Color col = (p.kind == Paint::Kind::Solid || p.stopCount == 0) ? p.color : p.stops[0].color;
    float A = col.a * p.opacity;
    PaintCtx pc; pc.kind = 4; pc.r = col.r * A; pc.g = col.g * A; pc.b = col.b * A; pc.a = A;

    SetTexture(m_atlasSRV.Get());
    const bool snap = std::fabs(m_xf.m12) < 1e-6f && std::fabs(m_xf.m21) < 1e-6f;   // axis-aligned: pixel-snap glyphs
    for (size_t li = 0; li < lines.size(); ++li) {
        const float lw = lines[li].width / se;
        float x = layout.left;
        if (fmt.textAlign == TextAlign::Center) x += (layout.Width() - lw) * 0.5f;
        else if (fmt.textAlign == TextAlign::Trailing) x += layout.Width() - lw;
        float base = y0 + lh * float(li) + asc;
        for (wchar_t ch : lines[li].text) {
            if (ch < 32) continue;
            GlyphInfo g = GetGlyph(font, ch);
            if (g.w > 0) {
                Vec2 o(x + float(g.bx) / se, base - float(g.by) / se);
                if (snap) {
                    Vec2 w = m_xf.Apply(o);
                    o.x += (std::round(w.x) - w.x) / m_xf.m11;
                    o.y += (std::round(w.y) - w.y) / m_xf.m22;
                }
                float r = o.x + float(g.w) / se, b = o.y + float(g.h) / se;
                Reserve(6);
                PutUV(pc, { o.x, o.y }, g.u0, g.v0); PutUV(pc, { r, o.y }, g.u1, g.v0); PutUV(pc, { r, b }, g.u1, g.v1);
                PutUV(pc, { o.x, o.y }, g.u0, g.v0); PutUV(pc, { r, b }, g.u1, g.v1);   PutUV(pc, { o.x, b }, g.u0, g.v1);
            }
            x += float(g.adv) / se;
        }
    }
}

Vec2 Renderer::MeasureText(const std::wstring& text, const TextFormat& fmt, float maxWidth) {
    if (!m_dev) return {};
    const float s = std::max(0.05f, TransformScale(m_xf));
    TextFormat pf = fmt;
    pf.size = float(std::max(1, int(std::lround(fmt.size * s))));
    const float se = pf.size / std::max(fmt.size, 0.01f);
    int font = GetFont(pf);
    std::vector<TextLine> lines;
    Layout(text, pf, font, maxWidth * se, lines);
    float w = 0;
    for (auto& l : lines) w = std::max(w, l.width);
    return { w / se, float(m_fonts[font].lineHeight) * float(lines.size()) / se };
}

} // namespace gfx
