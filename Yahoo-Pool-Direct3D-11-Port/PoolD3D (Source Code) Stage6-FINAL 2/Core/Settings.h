// =============================================================================
//  Settings.h - persistent settings (Pool-Settings.txt), byte-compatible with your V76 file
//
//  The file is one value per line, in this fixed order (same as SaveSettings / LoadSettings):
//    gameType, gameMode, aiDifficulty, openingBreakMode, tableColor, straightPoolTarget,
//    p1 name, p2 name, ai name, ai1 name   (spaces stored as '_')
//    p1 wins, p1 losses, ai wins, human-vs-human games, practice, demo,
//    custom table colour "r g b", debug(kibitzer), tracePaths, nineBallTracking, "p1Sprite p2Sprite"
//  Older files that stop early keep working: missing values fall back to the same defaults as before.
//  Text is UTF-8.  Platform independent (std::filesystem-free, no Windows headers).
// =============================================================================
#pragma once
#include <string>
#include "GameModel.h"

namespace pool {

// Settings that are not gameplay state (they used to be separate globals).
struct AppSettings {
    TableColor selectedTableColor = FOREST_GREEN;
    gfx::Color customTableColor{ 0.0f, 63.0f / 255.0f, 0.0f };
    bool debugMode = true;            // Kibitzer mode (on by default on first run)
    bool tracePaths = true;           // ball trails
    bool nineBallTracking = true;     // nine-ball target waves
    int  p1SpriteIndex = 0;
    int  p2SpriteIndex = 13;
};

namespace settings {

inline const wchar_t* const kDefaultFileName = L"Pool-Settings.txt";

// UTF-8 <-> wstring (handles 16-bit wchar_t on Windows and 32-bit elsewhere)
std::string  ToUtf8(const std::wstring& w);
std::wstring FromUtf8(const std::string& s);

std::string Serialize(const GameModel& m, const AppSettings& a);                      // the file contents
void        Deserialize(const std::string& text, GameModel& m, AppSettings& a);       // lenient, like LoadSettings
bool        Save(const std::string& utf8Path, const GameModel& m, const AppSettings& a);
bool        Load(const std::string& utf8Path, GameModel& m, AppSettings& a);          // false if the file is missing

} // namespace settings
} // namespace pool
