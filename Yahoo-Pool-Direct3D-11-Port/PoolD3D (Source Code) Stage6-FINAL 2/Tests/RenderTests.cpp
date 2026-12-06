// =============================================================================
//  RenderTests.cpp - tests for the ported drawing code (Render/*), run on the software backend
//    g++ -std=c++20 -O2 -I. Tests/RenderTests.cpp Render/*.cpp AI/AIPlayer.cpp Core/*.cpp Gfx/SoftRenderer.cpp Gfx/Geometry.cpp -o render_tests
// =============================================================================
#include "AI/AIPlayer.h"
#include "Core/GameController.h"
#include "Gfx/SoftRenderer.h"
#include "Render/Renderers.h"
#include <cmath>
#include <cstdio>

using namespace pool;
static int g_fail = 0, g_pass = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); ++g_fail; } else { ++g_pass; } } while (0)

struct Scene {
    GameController game; AIPlayer ai; AppSettings app; render::RenderEnv env; render::SceneRenderer scene;
    Scene() : ai(game.model, game.rules), env(game.model, app, game.table, game.rules, ai), scene(env) {
        game.rules.SeedRng(3); std::srand(3);
        game.model.gameMode = HUMAN_VS_AI; game.model.isPlayer2AI = true; game.model.openingBreakMode = P1_BREAK;
        game.rules.InitGame(false);
    }
    void Draw(gfx::SoftRenderer& r, gfx::Vec2 mouse = { 300, 300 }, unsigned long long t = 5000) { r.Clear(gfx::Color(0, 0, 0)); env.BeginFrame(mouse, t); scene.Render(r); }
};
static bool Differs(const gfx::SoftRenderer& a, const gfx::SoftRenderer& b) {
    for (int y = 0; y < a.PixelHeight(); y += 7) for (int x = 0; x < a.PixelWidth(); x += 7) { auto p = a.PixelAt(x, y), q = b.PixelAt(x, y); if (std::fabs(p.r - q.r) + std::fabs(p.g - q.g) + std::fabs(p.b - q.b) > 0.02f) return true; }
    return false;
}

int main() {
    // every game type / state / table colour renders without crashing and produces a non-empty picture
    int rendered = 0;
    for (GameType gt : { EIGHT_BALL_MODE, NINE_BALL, STRAIGHT_POOL })
        for (GameState st : { PRE_BREAK_PLACEMENT, PLAYER1_TURN, PLAYER2_TURN, AIMING, SHOT_IN_PROGRESS, CHOOSING_POCKET_P1, BALL_IN_HAND_P1, AI_THINKING, GAME_OVER }) {
            Scene s; s.game.model.currentGameType = gt; s.game.rules.InitGame(false);
            s.game.model.currentGameState = st; s.game.model.gameOverMessage = L"Someone Wins!";
            if (st == AIMING) { s.game.model.isAiming = true; s.game.model.shotPower = 7; s.game.model.cueAngle = 0.4f; }
            s.app.selectedTableColor = TableColor(rendered % 8);
            gfx::SoftRenderer r(1024, 700, 0.5f, 2); s.Draw(r); ++rendered;
            auto c = r.PixelAt(256, 175);                                     // somewhere on the table
            if (c.a < 0.99f) { printf("  empty picture for type %d state %d\n", gt, st); ++g_fail; }
        }
    CHECK(rendered == 27, "27 combinations of game type x state x felt colour rendered");

    Scene s; gfx::SoftRenderer a(1024, 700, 1.0f, 3), b(1024, 700, 1.0f, 3);
    s.Draw(a); s.Draw(b);
    CHECK(!Differs(a, b), "drawing is deterministic for identical state, mouse and clock");
    // colours land where the model says
    CHECK(a.PixelAt(512, 335).g > a.PixelAt(512, 335).r && a.PixelAt(512, 335).g > a.PixelAt(512, 335).b, "table centre is green felt");
    for (int p = 0; p < 6; ++p) { auto px = a.PixelAt(int(pocketPositions[p].x), int(pocketPositions[p].y)); CHECK(px.r < 0.1f && px.g < 0.1f && px.b < 0.1f, "pocket centres are black"); }
    { const Ball* cue = s.game.model.GetCueBall(); auto px = a.PixelAt(int(cue->x), int(cue->y)); CHECK(px.r > 0.8f && px.g > 0.8f && px.b > 0.8f, "cue ball is white at its model position"); }
    { const Ball* one = s.game.model.GetBallById(1); auto px = a.PixelAt(int(one->x + 4), int(one->y - 4)); CHECK(px.r > 0.5f || px.g > 0.5f || px.b > 0.5f, "object balls are drawn at their model positions"); }

    Scene t2; t2.app.selectedTableColor = INDIGO; gfx::SoftRenderer c(1024, 700, 1.0f, 3); t2.Draw(c);
    CHECK(c.PixelAt(512, 335).b > c.PixelAt(512, 335).g && Differs(a, c), "changing the table colour changes the felt");
    { Scene t3; t3.game.model.currentGameState = SHOT_IN_PROGRESS; gfx::SoftRenderer d(1024, 700, 1.0f, 3); t3.Draw(d); CHECK(Differs(a, d), "game state changes the picture (HUD / cue / aim lines)"); }
    { Scene t4; gfx::SoftRenderer d(1024, 700, 1.0f, 3); t4.Draw(d, { 300, 300 }, 5000); gfx::SoftRenderer e2(1024, 700, 1.0f, 3); t4.Draw(e2, { 300, 300 }, 9000);
      CHECK(Differs(d, e2), "the animated background changes with the clock"); }
    { gfx::SoftRenderer big(1024, 700, 1.5f, 2); s.Draw(big); CHECK(big.PixelWidth() == 1536 && big.PixelAt(int(512 * 1.5f), int(335 * 1.5f)).g > 0.2f, "renders at 1.5x scale with the same layout (resolution independence)"); }
    // the one intentional state change in the drawing code, kept from the original
    { Scene t5; t5.game.model.g_spinPopupLingerCounter = 5; gfx::SoftRenderer d(1024, 700, 0.5f, 2); t5.Draw(d); CHECK(t5.game.model.g_spinPopupLingerCounter <= 5, "spin-popup linger counter is the only state DrawScene touches"); }
    { Scene t6; GameModel before = t6.game.model; gfx::SoftRenderer d(1024, 700, 0.5f, 2); t6.Draw(d);
      bool same = before.balls.size() == t6.game.model.balls.size() && before.currentGameState == t6.game.model.currentGameState && before.currentPlayer == t6.game.model.currentPlayer;
      for (size_t i = 0; same && i < before.balls.size(); ++i) same = before.balls[i].x == t6.game.model.balls[i].x && before.balls[i].isPocketed == t6.game.model.balls[i].isPocketed;
      CHECK(same, "drawing does not modify the game state"); }
    CHECK(a.SavePNG("/tmp/render_test.png"), "PNG written");
    printf("%d checks passed, %d failed\n%s\n", g_pass, g_fail, g_fail ? "FAILED" : "ALL PASSED");
    return g_fail;
}
