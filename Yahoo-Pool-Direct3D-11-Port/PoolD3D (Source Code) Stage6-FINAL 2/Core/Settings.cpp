#include "Settings.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace pool::settings {

// ------------------------------------------------------------------ UTF-8 ----------------------
std::string ToUtf8(const std::wstring& w) {
    std::string out;
    for (size_t i = 0; i < w.size(); ++i) {
        uint32_t c = static_cast<uint32_t>(w[i]);
        if (sizeof(wchar_t) == 2 && c >= 0xD800 && c <= 0xDBFF && i + 1 < w.size()) {          // UTF-16 surrogate pair
            uint32_t lo = static_cast<uint32_t>(w[i + 1]);
            if (lo >= 0xDC00 && lo <= 0xDFFF) { c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00); ++i; }
        }
        if (c < 0x80) out += char(c);
        else if (c < 0x800) { out += char(0xC0 | (c >> 6)); out += char(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) { out += char(0xE0 | (c >> 12)); out += char(0x80 | ((c >> 6) & 0x3F)); out += char(0x80 | (c & 0x3F)); }
        else { out += char(0xF0 | (c >> 18)); out += char(0x80 | ((c >> 12) & 0x3F)); out += char(0x80 | ((c >> 6) & 0x3F)); out += char(0x80 | (c & 0x3F)); }
    }
    return out;
}

std::wstring FromUtf8(const std::string& s) {
    std::wstring out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        uint32_t cp; int extra;
        if (c < 0x80) { cp = c; extra = 0; }
        else if ((c >> 5) == 0x6) { cp = c & 0x1F; extra = 1; }
        else if ((c >> 4) == 0xE) { cp = c & 0x0F; extra = 2; }
        else if ((c >> 3) == 0x1E) { cp = c & 0x07; extra = 3; }
        else { ++i; out += L'?'; continue; }
        bool ok = true;
        for (int k = 1; k <= extra; ++k) {
            if (i + k >= s.size() || (static_cast<unsigned char>(s[i + k]) >> 6) != 0x2) { ok = false; break; }
            cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        }
        if (!ok) { ++i; out += L'?'; continue; }
        i += extra + 1;
        if (sizeof(wchar_t) == 2 && cp >= 0x10000) { cp -= 0x10000; out += wchar_t(0xD800 + (cp >> 10)); out += wchar_t(0xDC00 + (cp & 0x3FF)); }
        else out += wchar_t(cp);
    }
    return out;
}

// ----------------------------------------------------------------- Serialize -------------------
static std::string SafeName(const std::wstring& n) {
    std::wstring s = n;
    std::replace(s.begin(), s.end(), L' ', L'_');
    return ToUtf8(s);
}

std::string Serialize(const GameModel& m, const AppSettings& a) {
    std::ostringstream o;
    o.imbue(std::locale::classic());
    o << static_cast<int>(m.currentGameType) << "\n";
    o << static_cast<int>(m.gameMode) << "\n";
    o << static_cast<int>(m.aiDifficulty) << "\n";
    o << static_cast<int>(m.openingBreakMode) << "\n";
    o << static_cast<int>(a.selectedTableColor) << "\n";
    o << m.targetScoreStraightPool << "\n";
    o << SafeName(m.g_player1Name) << "\n";
    o << SafeName(m.g_player2Name) << "\n";
    o << SafeName(m.g_aiName) << "\n";
    o << SafeName(m.g_ai1Name) << "\n";
    o << m.g_stats.p1_wins << "\n" << m.g_stats.p1_losses << "\n" << m.g_stats.ai_wins << "\n" << m.g_stats.human_vs_human_games << "\n";
    o << (m.g_isPracticeMode ? 1 : 0) << "\n";
    o << (m.g_isDemoMode ? 1 : 0) << "\n";
    o << a.customTableColor.r << " " << a.customTableColor.g << " " << a.customTableColor.b << "\n";
    o << (a.debugMode ? 1 : 0) << "\n";
    o << (a.tracePaths ? 1 : 0) << "\n";
    o << (a.nineBallTracking ? 1 : 0) << "\n";
    o << a.p1SpriteIndex << " " << a.p2SpriteIndex << "\n";
    return o.str();
}

// ----------------------------------------------------------------- Deserialize -----------------
// Mirrors LoadSettings(): token based, tolerant of truncated files, then the same range validation.
void Deserialize(const std::string& text, GameModel& m, AppSettings& a) {
    std::istringstream in(text);
    in.imbue(std::locale::classic());

    int gt;
    if (in >> gt) {
        if (gt >= EIGHT_BALL_MODE && gt <= STRAIGHT_POOL) m.currentGameType = static_cast<GameType>(gt);
        else m.currentGameType = EIGHT_BALL_MODE;
    }
    // The original cast first and range-checked afterwards; casting an out-of-range int into an unscoped enum is
    // undefined behaviour, so the same validation is applied BEFORE the cast (identical resulting values).
    int gm, aid, obm, tc;
    if (in >> gm)  m.gameMode = (gm >= HUMAN_VS_HUMAN && gm <= HUMAN_VS_AI) ? static_cast<GameMode>(gm) : HUMAN_VS_HUMAN;
    if (in >> aid) m.aiDifficulty = (aid >= EASY && aid <= HARD) ? static_cast<AIDifficulty>(aid) : MEDIUM;
    if (in >> obm) m.openingBreakMode = (obm >= CPU_BREAK && obm <= FLIP_COIN_BREAK) ? static_cast<OpeningBreakMode>(obm) : CPU_BREAK;
    if (in >> tc)  a.selectedTableColor = (tc >= INDIGO && tc <= CUSTOM) ? static_cast<TableColor>(tc) : FOREST_GREEN;
    if (in >> m.targetScoreStraightPool) {
        if (m.targetScoreStraightPool < 1 || m.targetScoreStraightPool > 999) m.targetScoreStraightPool = 25;
    } else {
        m.targetScoreStraightPool = 25;
    }
    std::string p1, p2, ai, ai1;
    auto unsafe = [](std::string s) { std::wstring w = FromUtf8(s); std::replace(w.begin(), w.end(), L'_', L' '); return w; };
    if (in >> p1) m.g_player1Name = unsafe(p1);
    if (in >> p2) m.g_player2Name = unsafe(p2);
    if (in >> ai) m.g_aiName = unsafe(ai);
    if (in >> ai1) m.g_ai1Name = unsafe(ai1);
    in >> m.g_stats.p1_wins >> m.g_stats.p1_losses >> m.g_stats.ai_wins >> m.g_stats.human_vs_human_games;

    // fields added in later versions: on failure clear the stream state and use the default
    int v;
    if (in >> v) m.g_isPracticeMode = v != 0; else { m.g_isPracticeMode = false; in.clear(); }
    if (in >> v) m.g_isDemoMode = v != 0;     else { m.g_isDemoMode = false; in.clear(); }
    if (!(in >> a.customTableColor.r >> a.customTableColor.g >> a.customTableColor.b)) {
        a.customTableColor = gfx::Color(0.0f, 0.4f, 0.4392f);                      // fallback: teal
        in.clear();
    }
    if (in >> v) a.debugMode = v != 0;         else { a.debugMode = true; in.clear(); }
    if (in >> v) a.tracePaths = v != 0;        else { a.tracePaths = true; in.clear(); }
    if (in >> v) a.nineBallTracking = v != 0;  else { a.nineBallTracking = true; in.clear(); }
    in >> a.p1SpriteIndex >> a.p2SpriteIndex;
    if (in.fail()) { a.p1SpriteIndex = 0; a.p2SpriteIndex = 1; in.clear(); }

    // (mode / difficulty / break / colour were already validated above)
    if (m.targetScoreStraightPool < 1 || m.targetScoreStraightPool > 999) m.targetScoreStraightPool = 25;
}

bool Save(const std::string& path, const GameModel& m, const AppSettings& a) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f.is_open()) return false;
    f << Serialize(m, a);
    return f.good();
}

bool Load(const std::string& path, GameModel& m, AppSettings& a) {
    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) { m.targetScoreStraightPool = 25; return false; }          // original: missing file -> target 25
    std::stringstream ss; ss << f.rdbuf();
    Deserialize(ss.str(), m, a);
    return true;
}

} // namespace pool::settings
