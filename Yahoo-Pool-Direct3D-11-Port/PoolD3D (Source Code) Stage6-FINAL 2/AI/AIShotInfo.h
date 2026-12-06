// =============================================================================
//  AIShotInfo.h - one candidate shot, exactly as the original AI describes it
// =============================================================================
#pragma once
#include "../Core/Types.h"

namespace pool {

struct AIShotInfo {
    bool possible = false;          // Is this shot considered viable?
    Ball* targetBall = nullptr;     // Which ball to hit
    int pocketIndex = -1;           // Which pocket to aim for (0-5)
    gfx::Vec2 ghostBallPos = { 0,0 };        // Where cue ball needs to hit target ball
    gfx::Vec2 predictedCueEndPos = { 0,0 };  // For positional play
    float angle = 0.0f;             // Calculated shot angle
    float power = 0.0f;             // Calculated shot power
    float score = -9999.0f;         // Use a very low initial score
    float spinX = 0.0f;
    float spinY = 0.0f;
    bool isBankShot = false;
    bool involves8Ball = false;
};

} // namespace pool
