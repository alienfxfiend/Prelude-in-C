#include "RenderEnv.h"

namespace render {

RenderEnv::RenderEnv(pool::GameModel& m, const pool::AppSettings& a, const pool::Table& t, const pool::Rules& r, pool::AIPlayer& ai_)
    : model(m), app(a), table(t), rules(r), ai(ai_), TABLE_COLOR(pool::tableColorValues[a.selectedTableColor]) {
    InitTextResources();
}

RenderEnv::~RenderEnv() {
    gx::SafeRelease(&pTextFormat); gx::SafeRelease(&pTextFormatBold); gx::SafeRelease(&pLargeTextFormat); gx::SafeRelease(&pBallNumFormat);
    for (auto& b : g_pSpriteBitmaps) gx::SafeRelease(&b);
}

// The four DirectWrite text formats the drawing code uses (same fonts/sizes as CreateDeviceResources).
void RenderEnv::InitTextResources() {
    auto make = [&](const wchar_t* family, int weight, float size, gx::TextAlignmentE ta, gx::ParagraphAlignmentE pa) {
        gx::TextFormatObj* f = nullptr;
        pDWriteFactory->CreateTextFormat(family, nullptr, weight, gx::FONT_STYLE_NORMAL, gx::FONT_STRETCH_NORMAL, size, L"en-us", &f);
        f->SetTextAlignment(ta); f->SetParagraphAlignment(pa);
        return f;
    };
    if (!pTextFormat)       pTextFormat       = make(L"Segoe UI", gx::FONT_WEIGHT_NORMAL, 16.0f, gx::TEXT_ALIGNMENT_CENTER, gx::PARAGRAPH_ALIGNMENT_CENTER);
    if (!pTextFormatBold)   pTextFormatBold   = make(L"Segoe UI", gx::FONT_WEIGHT_BOLD, 16.0f, gx::TEXT_ALIGNMENT_CENTER, gx::PARAGRAPH_ALIGNMENT_CENTER);
    if (!pLargeTextFormat)  pLargeTextFormat  = make(L"Impact", gx::FONT_WEIGHT_BOLD, 48.0f, gx::TEXT_ALIGNMENT_LEADING, gx::PARAGRAPH_ALIGNMENT_CENTER);
    if (!pBallNumFormat)    pBallNumFormat    = make(L"Segoe UI", gx::FONT_WEIGHT_BOLD, 10.0f, gx::TEXT_ALIGNMENT_CENTER, gx::PARAGRAPH_ALIGNMENT_CENTER);
}

void RenderEnv::SetSpriteTexture(int index, std::shared_ptr<gfx::Texture> t) {
    if (index < 0 || index >= 24) return;
    gx::SafeRelease(&g_pSpriteBitmaps[index]);
    if (!t) return;
    g_pSpriteBitmaps[index] = new gx::Bitmap();
    g_pSpriteBitmaps[index]->texture = std::move(t);
}

void RenderEnv::BeginFrame(gfx::Vec2 mouseLogical, unsigned long long clockMs) {
    ptMouse.x = static_cast<long>(mouseLogical.x);
    ptMouse.y = static_cast<long>(mouseLogical.y);
    BeginFrame(clockMs);
}

void RenderEnv::BeginFrame(unsigned long long clockMs) {
    nowMs = clockMs;
    rngState = static_cast<unsigned int>(clockMs * 2654435761ull) | 1u;       // new grain every frame, reproducible for a given clock
    g_debugMode = app.debugMode; g_tracePaths = app.tracePaths; g_nineBallTracking = app.nineBallTracking;
    g_p1SpriteIndex = app.p1SpriteIndex; g_p2SpriteIndex = app.p2SpriteIndex;
    TABLE_COLOR = (app.selectedTableColor == pool::CUSTOM) ? app.customTableColor : pool::tableColorValues[app.selectedTableColor];
}

} // namespace render
