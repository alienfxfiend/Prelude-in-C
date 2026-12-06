// =============================================================================
//  Renderers.h - the game's drawing, split into classes (your Draw* functions, same code)
//    BackgroundRenderer  DrawCyberpunkBackground        TableRenderer  DrawTable, DrawWoodGrainStreaks
//    BallRenderer        DrawBalls, DrawBallTrails      CueRenderer    DrawCueStick
//    AimRenderer         DrawAimingAids                 HudRenderer    DrawUI + power meter, spin, pocketed balls, ...
//    SceneRenderer       DrawScene (orchestrates the above)  -> Render(IDrawContext&)
// =============================================================================
#pragma once
#include "RenderEnv.h"

namespace render {

class BackgroundRenderer : public RenderBase {
public:
    explicit BackgroundRenderer(RenderEnv& e) : RenderBase(e) {}
    void DrawCyberpunkBackground(gx::Canvas* pRT);
};

class TableRenderer : public RenderBase {
public:
    explicit TableRenderer(RenderEnv& e) : RenderBase(e) {}
    void DrawWoodGrainStreaks(gx::Canvas* pRT, gx::Factory* pFactory, const gfx::Rect& rect, bool horizontal);
    void DrawTable(gx::Canvas* pRT, gx::Factory* pFactory);
};

class BallRenderer : public RenderBase {
public:
    explicit BallRenderer(RenderEnv& e) : RenderBase(e) {}
    void DrawBallTrails(gx::Canvas* pRT, gx::Factory* pFactory);
    void DrawBalls(gx::Canvas* pRT);
};

class CueRenderer : public RenderBase {
public:
    explicit CueRenderer(RenderEnv& e) : RenderBase(e) {}
    void DrawCueStick(gx::Canvas* pRT);
};

class AimRenderer : public RenderBase {
public:
    explicit AimRenderer(RenderEnv& e) : RenderBase(e) {}
    void DrawAimingAids(gx::Canvas* pRT);
};

class HudRenderer : public RenderBase {
public:
    explicit HudRenderer(RenderEnv& e) : RenderBase(e) {}
    void DrawUI(gx::Canvas* pRT);
    void DrawPowerMeter(gx::Canvas* pRT);
    void DrawSpinIndicator(gx::Canvas* pRT);
    void DrawSpinPopup(gx::Canvas* pRT);
    void DrawPocketedBallsIndicator(gx::Canvas* pRT);
    void DrawBallInHandIndicator(gx::Canvas* pRT);
    void DrawPocketSelectionIndicator(gx::Canvas* pRT);
};

class SceneRenderer : public RenderBase {
public:
    explicit SceneRenderer(RenderEnv& e);
    // Draws one complete frame into any drawing surface (Direct3D renderer or software renderer).
    void Render(gfx::IDrawContext& ctx);
    void DrawScene(gx::Canvas* pRT);
private:
    BackgroundRenderer background;
    TableRenderer tableR;
    BallRenderer ballR;
    CueRenderer cue;
    AimRenderer aim;
    HudRenderer hud;
};

} // namespace render
