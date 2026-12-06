// =============================================================================
//  Types.h - enums and plain data structs shared by every game module
//  (identical names/values to the original code, now in namespace pool)
// =============================================================================
#pragma once
#include <map>
#include <string>
#include <vector>
#include "../Gfx/GfxTypes.h"

namespace pool {

enum GameType { EIGHT_BALL_MODE, NINE_BALL, STRAIGHT_POOL };

enum GameState {
    SHOWING_DIALOG,       // waiting for initial dialog input
    PRE_BREAK_PLACEMENT,  // player placing cue ball for break
    BREAKING,             // aiming/shooting the break
    CHOOSING_POCKET_P1,   // P1 must call a pocket for the 8-ball
    CHOOSING_POCKET_P2,
    AIMING,
    AI_THINKING,
    SHOT_IN_PROGRESS,     // balls are moving
    ASSIGNING_BALLS,      // turn after break where ball types are assigned
    PLAYER1_TURN,
    PLAYER2_TURN,
    BALL_IN_HAND_P1,
    BALL_IN_HAND_P2,
    GAME_OVER
};

enum BallType { NONE, SOLID, STRIPE, EIGHT_BALL, CUE_BALL };
enum GameMode { HUMAN_VS_HUMAN, HUMAN_VS_AI, NETWORK_PLAY };
enum AIDifficulty { EASY, MEDIUM, HARD };
enum OpeningBreakMode { CPU_BREAK, P1_BREAK, FLIP_COIN_BREAK };
enum TableColor { INDIGO, TAN, TEAL, GREEN, RED, VIOLET, GRAY, FOREST_GREEN, CUSTOM };

struct Ball {
    int      id;                // 0 = cue, 1-7 solids, 8 = eight, 9-15 stripes
    BallType type;
    float    x, y;
    float    vx, vy;
    gfx::Color color;
    bool     isPocketed;
    float    rotationAngle;     // radians, visual spin
    float    rotationAxis;      // direction perpendicular to travel (highlight offset)
};

struct PlayerInfo {
    BallType     assignedType;
    int          ballsPocketedCount;
    std::wstring name;
};

struct PlayerStats {
    int p1_wins = 0;
    int p1_losses = 0;
    int ai_wins = 0;                  // from the AI's perspective
    int human_vs_human_games = 0;
};

struct PocketEvent {
    int  ballId;
    int  playerId;                    // who pocketed it (Straight Pool score corrections)
    bool wasOn8Ball;                  // was the player "on the 8-ball" before this
};

struct AIPlannedShot {
    float angle;
    float power;
    float spinX;
    float spinY;
    bool  isValid;
};

struct GameStateBackup {
    std::vector<Ball> balls;
    GameState gameState = SHOWING_DIALOG;
    int currentPlayer = 1;
    PlayerInfo p1Info{ NONE, 0, L"" };
    PlayerInfo p2Info{ NONE, 0, L"" };
    int p1ScoreStraight = 0, p2ScoreStraight = 0;
    int ballsOnTable = 15;
    int lowestBall = 1;
    int p1Fouls = 0, p2Fouls = 0;
    bool pushOut = false;
    int calledP1 = -1, calledP2 = -1;
    std::wstring pocketMsg;
    bool foul = false;
    bool openingBreak = false;
    bool aiTurnPending = false;
};

using ShotTrails = std::map<int, std::vector<gfx::Vec2>>;

} // namespace pool
