// =============================================================================
//  Constants.h - table geometry, physics constants, colours (from your V76 code)
//  Same names and values as the original globals, now in namespace pool.
//  Platform independent: no Windows / Direct2D headers.
// =============================================================================
#pragma once
#include "../Gfx/GfxTypes.h"

namespace pool {

constexpr float PI = 3.14159265358979323846f;

// ---- table (logical 1024 x 700 space) --------------------------------------------
constexpr float BALL_RADIUS             = 10.0f;
constexpr float TABLE_LEFT              = 80.0f;
constexpr float TABLE_TOP               = 125.0f;
constexpr float TABLE_WIDTH             = 840.0f;
constexpr float TABLE_HEIGHT            = 420.0f;
constexpr float TABLE_RIGHT             = TABLE_LEFT + TABLE_WIDTH;
constexpr float TABLE_BOTTOM            = TABLE_TOP + TABLE_HEIGHT;
constexpr float WOODEN_RAIL_THICKNESS   = 20.0f;
constexpr float INNER_RIM_THICKNESS     = 15.0f;
constexpr float CORNER_HOLE_VISUAL_RADIUS = 26.0f;
constexpr float MIDDLE_HOLE_VISUAL_RADIUS = 26.0f;
constexpr float CHAMFER_SIZE            = 25.0f;
constexpr float HEADSTRING_X            = TABLE_LEFT + TABLE_WIDTH * 0.30f;   // 30% line
constexpr float RACK_POS_X              = TABLE_LEFT + TABLE_WIDTH * 0.65f;   // 65% line (rack apex)
constexpr float RACK_POS_Y              = TABLE_TOP + TABLE_HEIGHT / 2.0f;

// ---- physics ---------------------------------------------------------------------
constexpr float MAX_SHOT_POWER   = 15.0f;
constexpr float FRICTION         = 0.985f;                 // velocity factor per frame
constexpr float MIN_VELOCITY_SQ  = 0.01f * 0.01f;          // balls below this speed stop
constexpr int   TARGET_FPS       = 60;
constexpr unsigned POCKET_ALPHA_THRESHOLD = 48;            // mask pixel counts as "pocket" above this alpha

// ---- misc gameplay / UI timing ---------------------------------------------------
constexpr int   HUD_TEXT_ANIMATION_FRAMES     = 120;
constexpr int   AI_AIM_DISPLAY_DURATION_FRAMES = 45;
constexpr float SPIN_POPUP_RADIUS             = 150.0f;

// ---- pockets: 0 TL, 1 TM, 2 TR, 3 BL, 4 BM, 5 BR ---------------------------------
inline const gfx::Vec2 pocketPositions[6] = {
    { TABLE_LEFT,                          TABLE_TOP    },
    { TABLE_LEFT + TABLE_WIDTH / 2.0f,     TABLE_TOP    },
    { TABLE_RIGHT,                         TABLE_TOP    },
    { TABLE_LEFT,                          TABLE_BOTTOM },
    { TABLE_LEFT + TABLE_WIDTH / 2.0f,     TABLE_BOTTOM },
    { TABLE_RIGHT,                         TABLE_BOTTOM },
};

inline float GetPocketVisualRadius(int p) {
    return (p == 1 || p == 4) ? MIDDLE_HOLE_VISUAL_RADIUS : CORNER_HOLE_VISUAL_RADIUS;
}

// ---- HUD layout (logical space) ---------------------------------------------------
inline const gfx::Rect powerMeterRect(TABLE_RIGHT + WOODEN_RAIL_THICKNESS + 20, TABLE_TOP, TABLE_RIGHT + WOODEN_RAIL_THICKNESS + 50, TABLE_BOTTOM);
inline const gfx::Rect spinIndicatorRect(TABLE_LEFT - WOODEN_RAIL_THICKNESS - 50, TABLE_TOP + 20, TABLE_LEFT - WOODEN_RAIL_THICKNESS - 10, TABLE_TOP + 60);
inline const gfx::Vec2 spinIndicatorCenter(spinIndicatorRect.left + (spinIndicatorRect.right - spinIndicatorRect.left) / 2.0f,
                                           spinIndicatorRect.top + (spinIndicatorRect.bottom - spinIndicatorRect.top) / 2.0f);
inline const float spinIndicatorRadius = (spinIndicatorRect.right - spinIndicatorRect.left) / 2.0f;
inline const gfx::Rect pocketedBallsBarRect(TABLE_LEFT, TABLE_BOTTOM + WOODEN_RAIL_THICKNESS + 30, TABLE_RIGHT, TABLE_BOTTOM + WOODEN_RAIL_THICKNESS + 70);

// ---- colours ---------------------------------------------------------------------
using gfx::Color;
inline const Color CUSHION_COLOR(0.3608f, 0.0275f, 0.0078f);
inline const Color POCKET_COLOR(0.f, 0.f, 0.f);
inline const Color CUE_BALL_COLOR(1.f, 1.f, 1.f);
inline const Color EIGHT_BALL_COLOR(0.f, 0.f, 0.f);
inline const Color SOLID_COLOR = Color::FromRGB(0xDAA520);          // Goldenrod
inline const Color STRIPE_COLOR = Color::FromRGB(0x9932CC);         // DarkOrchid
inline const Color AIM_LINE_COLOR(1.f, 1.f, 1.f, 0.7f);
inline const Color FOUL_TEXT_COLOR(1.f, 0.f, 0.f);
inline const Color POCKET_HUD_TEXT_COLOR(0.f, 1.f, 1.f);            // Cyan
inline const Color TURN_ARROW_COLOR(0.1333f, 0.7294f, 0.7490f);
inline const Color ENGLISH_DOT_COLOR(1.f, 0.f, 0.f);
inline const Color UI_TEXT_COLOR(0.f, 0.f, 0.f);

inline const Color BALL_COLORS[16] = {
    { 1.00f, 1.00f, 1.00f }, // 0  cue
    { 1.00f, 0.85f, 0.00f }, // 1  yellow
    { 0.05f, 0.30f, 1.00f }, // 2  blue
    { 0.90f, 0.10f, 0.10f }, // 3  red
    { 0.55f, 0.25f, 0.85f }, // 4  purple
    { 1.00f, 0.55f, 0.00f }, // 5  orange
    { 0.00f, 0.60f, 0.30f }, // 6  green
    { 0.50f, 0.05f, 0.05f }, // 7  maroon
    { 0.00f, 0.00f, 0.00f }, // 8  black
    { 1.00f, 0.85f, 0.00f }, // 9  yellow stripe
    { 0.05f, 0.30f, 1.00f }, // 10 blue stripe
    { 0.90f, 0.10f, 0.10f }, // 11 red stripe
    { 0.55f, 0.25f, 0.85f }, // 12 purple stripe
    { 1.00f, 0.55f, 0.00f }, // 13 orange stripe
    { 0.00f, 0.60f, 0.30f }, // 14 green stripe
    { 0.50f, 0.05f, 0.05f }, // 15 maroon stripe
};
inline Color GetBallColor(int id) { return (id >= 0 && id < 16) ? BALL_COLORS[id] : Color(1.f, 1.f, 1.f); }

inline const wchar_t* const tableColorNames[9] = { L"Nebula Night", L"Desert Royale", L"Lagoon Neon", L"Classic Green",
    L"Blood Red", L"Neon Tokyo", L"Urban Slate", L"Forest Green", L"Custom..." };
inline const Color tableColorValues[9] = {
    { 0.05f, 0.09f, 0.28f },                  // Indigo
    { 0.3529f, 0.3137f, 0.2196f },            // Tan
    { 0.00392f, 0.467f, 0.439f },             // Teal
    { 0.1608f, 0.4000f, 0.1765f },            // Green
    { 0.3882f, 0.1059f, 0.10196f },           // Red
    { 0.25098f, 0.0f, 0.50196f },             // Violet
    { 0.23137f, 0.23137f, 0.23137f },         // Gray
    { 0.0f, 63.0f / 255.0f, 0.0f },           // Forest Green
    { 0.0f, 0.0f, 0.0f },                     // Custom placeholder
};
inline const wchar_t* const gameTypeNames[3] = { L"8-Ball Billiards", L"Nine Ball", L"Straight Pool" };

} // namespace pool
