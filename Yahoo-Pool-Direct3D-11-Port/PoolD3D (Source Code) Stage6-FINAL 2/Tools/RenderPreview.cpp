// =============================================================================
//  RenderPreview.cpp - renders the game scene with the SOFTWARE backend and writes PNG screenshots.
//  Lets the ported drawing code be inspected without a GPU / window.
//    g++ -std=c++20 -O2 -I. Tools/RenderPreview.cpp Render/*.cpp AI/*.cpp Core/*.cpp Gfx/SoftRenderer.cpp Gfx/Geometry.cpp -o preview
//    ./preview [outdir]
// =============================================================================
#include "AI/AIPlayer.h"
#include "Core/GameController.h"
#include "Gfx/SoftRenderer.h"
#include "Render/Renderers.h"
#include <cstdio>
#include <fstream>
#include <string>

using namespace pool;

static std::vector<uint8_t> ReadAll(const std::string& p) { std::ifstream f(p, std::ios::binary); return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()); }

int main(int argc, char** argv) {
    std::string out = argc > 1 ? argv[1] : "/tmp";
    GameController game; AIPlayer ai(game.model, game.rules); AppSettings app; app.selectedTableColor = FOREST_GREEN;
    game.model.g_stats = { 0, 0, 0, 0 };
    game.rules.SeedRng(7); std::srand(7);
    game.model.currentGameType = EIGHT_BALL_MODE; game.model.gameMode = HUMAN_VS_AI; game.model.isPlayer2AI = true; game.model.openingBreakMode = P1_BREAK;
    game.rules.InitGame(false);
    render::RenderEnv env(game.model, app, game.table, game.rules, ai);
    render::SceneRenderer scene(env);

    // character sprites (PNG resources are decoded by WIC in the game; here we only need pixels, so skip them if no decoder)
    gfx::SoftRenderer r(1024, 700, 1.0f, 3);
    auto shot = [&](const char* name, gfx::Vec2 mouse = { 400, 300 }) {
        r.Clear(gfx::Color(0, 0, 0)); env.BeginFrame(mouse, 123456);
        scene.Render(r); r.SavePNG(out + "/" + name); printf("wrote %s/%s\n", out.c_str(), name);
    };

    // 1) fresh rack, break placement
    shot("preview_01_break.png");

    // 2) mid-game: balls scattered, player 1 aiming with power, cue + aim line
    {
        GameModel& m = game.model; m.isOpeningBreakShot = false; m.currentGameState = AIMING; m.currentPlayer = 1;
        m.player1Info = { SOLID, 2, L"Anti-Deluvian" }; m.player2Info = { STRIPE, 1, L"Virtus Pro" };
        int k = 0; for (auto& b : m.balls) if (b.id != 0) { b.x = 200 + (k % 5) * 130 + (k / 5) * 17; b.y = 180 + (k / 5) * 110 + (k % 3) * 18; ++k; }
        m.balls[0].x = 300; m.balls[0].y = 340;
        m.GetBallById(3)->isPocketed = true; m.GetBallById(12)->isPocketed = true; m.pocketedThisTurn.clear();
        m.isAiming = true; m.cueAngle = -0.35f; m.shotPower = 9.0f; m.isDraggingStick = true; m.aimStartPoint = gfx::Vec2(300, 340);
        m.g_hintActive = false; m.shootAgainDisplayCounter = 90;
    }
    shot("preview_02_aiming.png", { 520, 250 });

    // 3) shot in progress with trails
    {
        GameModel& m = game.model; m.currentGameState = SHOT_IN_PROGRESS; m.isAiming = false; m.isDraggingStick = false;
        game.physics.ApplyShot(12.0f, -0.35f, 0.3f, 0.2f);
        for (int i = 0; i < 70; ++i) { game.physics.UpdatePhysics(); game.physics.CheckCollisions(); game.physics.CheckPockets(); }
    }
    shot("preview_03_shot_in_progress.png");

    // 4) pocket calling for the 8-ball + foul text
    {
        GameModel& m = game.model; m.currentGameState = CHOOSING_POCKET_P1; m.calledPocketP1 = 2; m.currentlyHoveredPocket = 5;
        m.player1Info = { SOLID, 7, L"Anti-Deluvian" }; m.foulDisplayCounter = 100; m.pocketCallMessage = L"Anti-Deluvian: Choose a pocket for the 8-Ball...";
        for (auto& b : m.balls) { b.vx = b.vy = 0; }
    }
    shot("preview_04_call_pocket.png", { 800, 500 });

    // 5) ball in hand + english popup, other table colours
    {
        GameModel& m = game.model; m.currentGameState = BALL_IN_HAND_P1; m.isDraggingCueBall = true; m.foulDisplayCounter = 0;
        m.isSettingEnglish = true; m.g_spinPopupLingerCounter = 30; m.cueSpinX = 0.4f; m.cueSpinY = -0.3f;
    }
    app.selectedTableColor = INDIGO;
    shot("preview_05_ball_in_hand_indigo.png", { 450, 320 });

    // 6) nine-ball
    {
        game.model.currentGameType = NINE_BALL; game.model.g_isPracticeMode = false; game.rules.InitGame(false);
        game.model.isOpeningBreakShot = false; game.model.currentGameState = PLAYER1_TURN; game.model.isSettingEnglish = false;
        int k = 0; for (auto& b : game.model.balls) if (b.id != 0) { b.x = 450 + (k % 3) * 60; b.y = 260 + (k / 3) * 45; ++k; }
        game.model.GetBallById(1)->isPocketed = true; game.model.GetBallById(2)->isPocketed = true; game.model.lowestBallOnTable = 3;
    }
    app.selectedTableColor = RED; shot("preview_06_nineball.png");

    // 7) game over
    { game.model.currentGameState = GAME_OVER; game.model.gameOverMessage = L"Anti-Deluvian Wins! Pocketed the 9-Ball"; }
    app.selectedTableColor = TEAL; shot("preview_07_gameover.png");
    return 0;
}
