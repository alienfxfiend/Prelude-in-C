// =============================================================================
//  Stage4Tests.cpp - settings, WAV parsing, SHA-256/HMAC and the network protocol
//    g++ -std=c++20 -I. Tests/Stage4Tests.cpp Core/*.cpp AI/*.cpp Net/NetSession.cpp Net/Sha256.cpp \
//        Audio/WavParser.cpp -o stage4_tests && ./stage4_tests        (run from the PoolD3D folder: reads Assets/*.wav)
// =============================================================================
#include "Audio/WavParser.h"
#include "Core/GameController.h"
#include "Core/Settings.h"
#include "Net/LoopbackTransport.h"
#include "Net/NetSession.h"
#include "Net/Sha256.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>
#include <sstream>

using namespace pool;

static int g_fail = 0, g_pass = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); ++g_fail; } else { ++g_pass; } } while (0)

static std::string Hex(const uint8_t* p, size_t n) { static const char* d = "0123456789abcdef"; std::string s; for (size_t i = 0; i < n; ++i) { s += d[p[i] >> 4]; s += d[p[i] & 15]; } return s; }
static std::vector<uint8_t> FromHex(const std::string& h) { std::vector<uint8_t> v; for (size_t i = 0; i + 1 < h.size(); i += 2) v.push_back(uint8_t(std::stoi(h.substr(i, 2), nullptr, 16))); return v; }

// =============================================================================
//  1) SHA-256 / HMAC
// =============================================================================
#include "Tests/Sha256Vectors.inc"
static void CryptoTests() {
    uint8_t o[32];
    auto sha = [&](const std::string& s) { net::Sha256(reinterpret_cast<const uint8_t*>(s.data()), s.size(), o); return Hex(o, 32); };
    CHECK(sha("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "SHA-256 empty string (FIPS 180-4)");
    CHECK(sha("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 'abc'");
    CHECK(sha("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1", "SHA-256 448-bit message");
    { std::string million(1000000, 'a'); CHECK(sha(million) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", "SHA-256 one million 'a'"); }
    auto hm = [&](const std::vector<uint8_t>& k, const std::vector<uint8_t>& d) { net::HmacSha256(k.data(), k.size(), d.data(), d.size(), o); return Hex(o, 32); };
    CHECK(hm(std::vector<uint8_t>(20, 0x0b), { 'H', 'i', ' ', 'T', 'h', 'e', 'r', 'e' }) == "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7", "HMAC RFC 4231 case 1");
    { std::string d = "what do ya want for nothing?"; CHECK(hm({ 'J', 'e', 'f', 'e' }, std::vector<uint8_t>(d.begin(), d.end())) == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843", "HMAC RFC 4231 case 2"); }
    CHECK(hm(std::vector<uint8_t>(20, 0xaa), std::vector<uint8_t>(50, 0xdd)) == "773ea91e36800e46854db8ebd09181a72959098b3ef8c122d9635514ced565fe", "HMAC RFC 4231 case 3");
    { std::string d = "Test Using Larger Than Block-Size Key - Hash Key First"; CHECK(hm(std::vector<uint8_t>(131, 0xaa), std::vector<uint8_t>(d.begin(), d.end())) == "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54", "HMAC RFC 4231 case 6 (key longer than the block)"); }
    int bad = 0;
    for (auto& v : kRandomVectors) {
        auto k = FromHex(v[0]), d = FromHex(v[1]);
        net::HmacSha256(k.data(), k.size(), d.data(), d.size(), o); if (Hex(o, 32) != v[2]) ++bad;
        net::Sha256(d.data(), d.size(), o); if (Hex(o, 32) != v[3]) ++bad;
    }
    CHECK(bad == 0, "24 random key/data lengths match Python hashlib/hmac (SHA-256 and HMAC)");
    uint8_t a[4] = { 1, 2, 3, 4 }, b[4] = { 1, 2, 3, 4 }, c[4] = { 1, 2, 3, 5 };
    CHECK(net::ConstantTimeEqual(a, b, 4) && !net::ConstantTimeEqual(a, c, 4), "ConstantTimeEqual");
}

// =============================================================================
//  2) settings
// =============================================================================
static void SettingsTests() {
    // exactly what the V76 SaveSettings wrote
    const std::string legacy =
        "1\n1\n2\n2\n3\n30\nAnti-Deluvian\xE2\x84\xA2\nNetBurst-Hex\xE2\x84\xA2\nVirtus_Pro\xE2\x84\xA2\nJohnny_Cache\n5\n3\n4\n7\n0\n0\n0.25 0.5 0.75\n1\n0\n1\n4 9\n";
    { GameModel m; AppSettings a; settings::Deserialize(legacy, m, a);
      CHECK(m.currentGameType == NINE_BALL && m.gameMode == HUMAN_VS_AI && m.aiDifficulty == HARD && m.openingBreakMode == FLIP_COIN_BREAK, "legacy file: game type / mode / difficulty / break");
      CHECK(a.selectedTableColor == GREEN && m.targetScoreStraightPool == 30, "legacy file: table colour + straight-pool target");
      CHECK(m.g_player1Name == L"Anti-Deluvian\u2122" && m.g_aiName == L"Virtus Pro\u2122" && m.g_ai1Name == L"Johnny Cache", "legacy file: names (UTF-8, '_' -> space)");
      CHECK(m.g_stats.p1_wins == 5 && m.g_stats.p1_losses == 3 && m.g_stats.ai_wins == 4 && m.g_stats.human_vs_human_games == 7, "legacy file: statistics");
      CHECK(!m.g_isPracticeMode && !m.g_isDemoMode && std::fabs(a.customTableColor.g - 0.5f) < 1e-6f && a.debugMode && !a.tracePaths && a.nineBallTracking, "legacy file: flags + custom colour");
      CHECK(a.p1SpriteIndex == 4 && a.p2SpriteIndex == 9, "legacy file: avatar selection"); }
    { GameModel m; AppSettings a; m.currentGameType = STRAIGHT_POOL; m.gameMode = HUMAN_VS_AI; m.aiDifficulty = EASY; m.openingBreakMode = P1_BREAK;
      a.selectedTableColor = CUSTOM; a.customTableColor = gfx::Color(0.1f, 0.2f, 0.3f); m.targetScoreStraightPool = 77;
      m.g_player1Name = L"Zo\u00eb M\u00fcller \U0001F3B1"; m.g_stats = { 1, 2, 3, 4 }; m.g_isPracticeMode = true; a.p1SpriteIndex = 7; a.p2SpriteIndex = 22; a.tracePaths = false;
      std::string text = settings::Serialize(m, a);
      GameModel m2; AppSettings a2; settings::Deserialize(text, m2, a2);
      CHECK(m2.currentGameType == STRAIGHT_POOL && m2.gameMode == HUMAN_VS_AI && m2.aiDifficulty == EASY && m2.openingBreakMode == P1_BREAK, "round trip: modes");
      CHECK(a2.selectedTableColor == CUSTOM && m2.targetScoreStraightPool == 77 && std::fabs(a2.customTableColor.b - 0.3f) < 1e-6f, "round trip: colour + target");
      CHECK(m2.g_player1Name == m.g_player1Name, "round trip: non-ASCII name incl. an emoji (UTF-8 / surrogates)");
      CHECK(m2.g_stats.ai_wins == 3 && m2.g_isPracticeMode && a2.p2SpriteIndex == 22 && !a2.tracePaths, "round trip: stats + flags + avatars");
      CHECK(settings::Serialize(m2, a2) == text, "serialise -> parse -> serialise is stable"); }
    { // an old file that stops after the statistics: newer fields use the original defaults
      GameModel m; AppSettings a; settings::Deserialize("0\n0\n1\n0\n7\n25\nA\nB\nC\nD\n1\n2\n3\n4\n", m, a);
      CHECK(!m.g_isPracticeMode && !m.g_isDemoMode && a.debugMode && a.tracePaths && a.nineBallTracking && a.p1SpriteIndex == 0 && a.p2SpriteIndex == 1, "truncated file: missing fields fall back to the original defaults");
      CHECK(std::fabs(a.customTableColor.g - 0.4f) < 1e-6f, "truncated file: custom colour falls back to teal"); }
    { GameModel m; AppSettings a; settings::Deserialize("9\n9\n9\n9\n99\n5000\n", m, a);
      CHECK(m.currentGameType == EIGHT_BALL_MODE && m.gameMode == HUMAN_VS_HUMAN && m.aiDifficulty == MEDIUM && m.openingBreakMode == CPU_BREAK && a.selectedTableColor == FOREST_GREEN && m.targetScoreStraightPool == 25, "out-of-range values are validated back to defaults"); }
    { GameModel m; AppSettings a; settings::Deserialize("", m, a); CHECK(m.targetScoreStraightPool == 25, "empty file keeps defaults (target 25)"); }
    { GameModel m; AppSettings a; bool r = settings::Load("/nonexistent/dir/none.txt", m, a); CHECK(!r && m.targetScoreStraightPool == 25, "missing file: Load returns false, target 25"); }
    { std::string path = "/tmp/pool_settings_test.txt"; GameModel m; AppSettings a; m.g_stats.p1_wins = 42; m.g_player2Name = L"B\u00f6b Z";
      CHECK(settings::Save(path, m, a), "Save writes the file"); GameModel m2; AppSettings a2; CHECK(settings::Load(path, m2, a2) && m2.g_stats.p1_wins == 42 && m2.g_player2Name == L"B\u00f6b Z", "Load reads it back"); }
    CHECK(settings::FromUtf8(settings::ToUtf8(L"\u20ac\u00e9\U0001F3B1x")) == L"\u20ac\u00e9\U0001F3B1x", "UTF-8 conversion round trip");
    CHECK(settings::FromUtf8("bad\xFF\xC3").size() >= 3, "malformed UTF-8 does not crash");
}

// =============================================================================
//  3) WAV parsing (real assets)
// =============================================================================
static std::vector<uint8_t> ReadFile(const std::string& p) { std::ifstream f(p, std::ios::binary); return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()); }
static void put32(std::vector<uint8_t>& v, uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back(uint8_t(x >> (8 * i))); }
static void put16(std::vector<uint8_t>& v, uint16_t x) { v.push_back(uint8_t(x)); v.push_back(uint8_t(x >> 8)); }
static std::vector<uint8_t> MakeWav(int fmtSize, bool listChunk, uint32_t dataClaim, int dataBytes) {
    std::vector<uint8_t> v; v.insert(v.end(), { 'R', 'I', 'F', 'F' }); put32(v, 0); v.insert(v.end(), { 'W', 'A', 'V', 'E' });
    v.insert(v.end(), { 'f', 'm', 't', ' ' }); put32(v, fmtSize); put16(v, 1); put16(v, 2); put32(v, 44100); put32(v, 176400); put16(v, 4); put16(v, 16);
    for (int i = 16; i < fmtSize; ++i) v.push_back(0);
    if (fmtSize % 2) v.push_back(0);
    if (listChunk) { v.insert(v.end(), { 'L', 'I', 'S', 'T' }); put32(v, 5); for (int i = 0; i < 5; ++i) v.push_back('x'); v.push_back(0); }
    v.insert(v.end(), { 'd', 'a', 't', 'a' }); put32(v, dataClaim); for (int i = 0; i < dataBytes; ++i) v.push_back(uint8_t(i));
    return v;
}
static void WavTests() {
    const char* names[] = { "cue", "pocket", "wall", "poolballhit", "rack", "won", "loss", "foul" };
    int parsed = 0, missing = 0;
    for (const char* n : names) {
        auto bytes = ReadFile(std::string("Assets/") + n + ".wav");
        if (bytes.empty()) { ++missing; continue; }
        audio::WavData w; bool ok = audio::ParseWav(bytes.data(), bytes.size(), w);
        audio::WavInfo i = audio::Describe(w);
        bool sane = ok && w.fmtChunk.size() >= 18 && (i.channels == 1 || i.channels == 2) && i.sampleRate >= 8000 && i.sampleRate <= 192000 && i.seconds > 0.01 && i.seconds < 30;
        if (sane) ++parsed; else printf("  wav %s: ok=%d fmt=%zu ch=%d rate=%u bits=%d sec=%.2f\n", n, ok, w.fmtChunk.size(), i.channels, i.sampleRate, i.bitsPerSample, i.seconds);
    }
    if (missing == 8) printf("  (Assets/*.wav not found: run from the PoolD3D folder to test the real files)\n");
    else CHECK(parsed == 8 - missing, "all of your real .wav assets parse to a valid fmt + data");
    { auto b = MakeWav(16, false, 64, 64); audio::WavData w; CHECK(audio::ParseWav(b.data(), b.size(), w) && w.fmtChunk.size() == 18 && w.audioData.size() == 64, "16-byte fmt chunk is padded to a WAVEFORMATEX"); }
    { auto b = MakeWav(18, true, 32, 32); audio::WavData w; CHECK(audio::ParseWav(b.data(), b.size(), w) && w.audioData.size() == 32, "unknown chunks (LIST) before data are skipped, odd sizes word-aligned"); }
    { auto b = MakeWav(40, false, 100, 32); audio::WavData w; CHECK(audio::ParseWav(b.data(), b.size(), w) && w.fmtChunk.size() == 40 && w.audioData.size() == 32, "extensible 40-byte fmt kept whole; oversized data chunk clamped to the file"); }
    { auto b = MakeWav(16, false, 64, 64); b[0] = 'X'; audio::WavData w; CHECK(!audio::ParseWav(b.data(), b.size(), w), "bad RIFF magic rejected"); }
    { auto b = MakeWav(16, false, 64, 64); b.resize(30); audio::WavData w; CHECK(!audio::ParseWav(b.data(), b.size(), w), "truncated file rejected"); }
    { audio::WavData w; CHECK(!audio::ParseWav(nullptr, 0, w), "null input rejected"); }
    std::mt19937 rng(5); int survived = 0;
    for (int i = 0; i < 3000; ++i) { auto b = MakeWav(16 + 2 * (i % 13), i & 1, rng() % 200, rng() % 100); for (int k = 0; k < 4; ++k) b[rng() % b.size()] = uint8_t(rng()); audio::WavData w; audio::ParseWav(b.data(), b.size(), w); ++survived; }
    CHECK(survived == 3000, "3000 corrupted WAV buffers parsed without crashing");
}

// =============================================================================
//  4) network protocol over the loopback transport
// =============================================================================
struct Observer : net::INetObserver {
    int configs = 0, syncs = 0, oppLeft = 0, lost = 0; std::vector<std::wstring> statuses;
    void OnStatus(const std::wstring& s) override { statuses.push_back(s); }
    void OnOpponentDisconnected() override { ++oppLeft; }
    void OnConnectionLost() override { ++lost; }
    void OnGameConfigReceived() override { ++configs; }
    void OnStateSynced() override { ++syncs; }
};

// the adapter the app will use: GameController events -> NetSession
struct NetEvents : IGameEvents {
    net::NetSession* s = nullptr;
    void OnLocalShot(float a, float p, float x, float y) override { s->OnLocalShot(a, p, x, y); }
    void OnShotResolved() override { s->OnShotResolved(); }
    void OnFrame() override { s->OnFrame(); }
    bool IsNetworkHost() override { return s->Role() == net::NR_HOST; }
};

struct Peer {
    GameController game; AppSettings app; net::NetSession session; NetEvents ev; Observer obs;
    Peer() : session(game, app) { ev.s = &session; game.SetEvents(&ev); session.SetObserver(&obs); game.model.gameMode = NETWORK_PLAY; }
};
static const net::Endpoint kHostEp{ 0x7F000001u, 5150 }, kClientEp{ 0x7F000001u, 50123 };

struct Rig {
    net::LoopbackNetwork net; Peer host, client;
    bool Connect(const std::wstring& hostPw, const std::wstring& clientPw) {
        host.session.SetRandomSource([](uint8_t* p, size_t n) { for (size_t i = 0; i < n; ++i) p[i] = uint8_t(i * 7 + 1); });
        bool a = host.session.StartHost(net.Open(kHostEp), hostPw);
        bool b = client.session.StartClient(net.Open(kClientEp), kHostEp, clientPw);
        return a && b;
    }
    void Frames(int n) { for (int i = 0; i < n; ++i) { host.session.OnFrame(); client.session.OnFrame(); } }
};

static void NetworkTests() {
    // ---- handshake ----
    { Rig r; r.host.app.selectedTableColor = TEAL; r.host.game.model.currentGameType = NINE_BALL; r.host.game.model.targetScoreStraightPool = 61;
      r.Connect(L"s\u00e9cret", L"s\u00e9cret"); r.Frames(5);
      CHECK(r.host.session.IsAuthenticated() && r.client.session.IsAuthenticated(), "handshake: correct (non-ASCII) password authenticates both sides");
      CHECK(r.client.game.model.currentGameType == NINE_BALL && r.client.app.selectedTableColor == TEAL && r.client.game.model.targetScoreStraightPool == 61 && r.client.obs.configs == 1, "handshake: client receives the host's game rules");
      CHECK(r.host.session.Peer() == kClientEp && r.host.session.RemoteReady(), "handshake: host remembers the client endpoint"); }
    { Rig r; r.Connect(L"right", L"wrong"); r.Frames(8);
      CHECK(!r.host.session.IsAuthenticated() && !r.client.session.IsAuthenticated(), "wrong password: nobody is authenticated");
      CHECK(r.host.session.DisconnectRequested() && r.client.session.DisconnectRequested(), "wrong password: both sides stop");
      CHECK(r.client.game.model.currentGameType == EIGHT_BALL_MODE && r.client.obs.configs == 0, "wrong password: no game config leaked to the client");
      bool failMsg = false; for (auto& s : r.client.obs.statuses) if (s.find(L"FAILED") != std::wstring::npos) failMsg = true; CHECK(failMsg, "wrong password: client shown 'Authentication FAILED'"); }
    { Rig r; r.net.impairments.duplicate = 0.5; r.net.impairments.reorder = 0.3; r.Connect(L"pw", L"pw"); r.Frames(10);
      CHECK(r.host.session.IsAuthenticated() && r.client.session.IsAuthenticated(), "handshake survives duplicated and reordered datagrams"); }
    { Rig r; r.Connect(L"pw", L"pw"); r.Frames(5); r.client.session.Disconnect(); r.host.session.Disconnect(); r.Frames(2);
      r.Connect(L"pw", L"pw"); r.Frames(5);
      CHECK(r.host.session.IsAuthenticated() && r.client.session.IsAuthenticated(), "a session can be restarted after Disconnect"); }
    { // a desynchronised peer that ALSO thinks it is the shooter must not start a shot ping-pong (3x amplification)
      Rig r; r.Connect(L"pw", L"pw"); r.Frames(5);
      for (Peer* p : { &r.host, &r.client }) { p->game.rules.InitGame(false); p->game.model.isOpeningBreakShot = false; }
      r.host.game.model.currentPlayer = 1; r.client.game.model.currentPlayer = 2; r.client.game.model.currentGameState = PLAYER2_TURN;
      r.host.game.physics.ApplyShot(8.f, 0.2f, 0, 0); r.Frames(50);
      CHECK(r.net.delivered < 100, "shot echo storm is impossible: a received shot is never re-sent"); }

    // ---- shot exchange: host shoots, client mirrors it ----
    { Rig r; r.Connect(L"pw", L"pw"); r.Frames(5);
      for (Peer* p : { &r.host, &r.client }) { p->game.model.currentGameType = EIGHT_BALL_MODE; p->game.rules.InitGame(false); p->game.model.isOpeningBreakShot = false; }
      r.host.game.model.currentPlayer = 1; r.client.game.model.currentPlayer = 1;
      r.host.game.model.currentGameState = PLAYER1_TURN; r.client.game.model.currentGameState = PLAYER1_TURN;
      // identical tables on both sides
      r.client.game.model.balls = r.host.game.model.balls;
      r.host.game.physics.ApplyShot(11.0f, 0.3f, 0.2f, -0.1f);                       // local shot: net event sends it
      r.host.game.model.currentGameState = SHOT_IN_PROGRESS;
      r.Frames(3);
      const Ball* hc = r.host.game.model.GetCueBall(); const Ball* cc = r.client.game.model.GetCueBall();
      CHECK(r.client.game.model.currentGameState == SHOT_IN_PROGRESS, "shot: client enters SHOT_IN_PROGRESS");
      CHECK(std::fabs(hc->vx - cc->vx) < 1e-5f && std::fabs(hc->vy - cc->vy) < 1e-5f, "shot: client cue ball gets the identical velocity");
      // both simulate; the host's result is sent as authoritative state
      int frames = 0; while ((r.host.game.model.currentGameState == SHOT_IN_PROGRESS || r.client.game.model.currentGameState == SHOT_IN_PROGRESS) && frames++ < 8000) { r.host.game.Update(); r.client.game.Update(); }
      r.Frames(3);
      bool same = r.host.game.model.balls.size() == r.client.game.model.balls.size() && r.host.game.model.currentPlayer == r.client.game.model.currentPlayer;
      for (size_t i = 0; same && i < r.host.game.model.balls.size(); ++i) {
          const Ball& a = r.host.game.model.balls[i]; const Ball& b = r.client.game.model.balls[i];
          same = a.id == b.id && a.x == b.x && a.y == b.y && a.isPocketed == b.isPocketed; }
      CHECK(same, "state sync: after the shot both tables and the player to move are identical");
      CHECK(r.client.obs.syncs >= 1 && r.client.game.model.currentGameState == r.host.game.model.currentGameState, "state sync: client UI notified, game state mirrored"); }
    { // the client's shot must not bounce back: only the local player's shots are sent
      Rig r; r.Connect(L"pw", L"pw"); r.Frames(5);
      for (Peer* p : { &r.host, &r.client }) { p->game.rules.InitGame(false); p->game.model.isOpeningBreakShot = false; p->game.model.currentPlayer = 1; }
      r.client.game.model.balls = r.host.game.model.balls;
      int before = r.net.delivered; r.client.game.physics.ApplyShot(9.f, 0.f, 0, 0);          // client is player 2: not its turn
      CHECK(r.net.delivered == before, "shot: a player does not send shots on the opponent's turn"); }

    // ---- ball in hand / pocket calls ----
    { Rig r; r.Connect(L"pw", L"pw"); r.Frames(5);
      for (Peer* p : { &r.host, &r.client }) p->game.rules.InitGame(false);
      r.host.session.SendCueBallPos(300.f, 300.f); r.Frames(2);
      CHECK(std::fabs(r.client.game.model.GetCueBall()->x - 300.f) < 1e-5f && std::fabs(r.client.game.model.GetCueBall()->y - 300.f) < 1e-5f, "cue ball position is mirrored");
      r.host.session.SendCueBallPos(5.f, 5.f); r.host.session.SendCueBallPos(std::nanf(""), 200.f); r.host.session.SendCueBallPos(2000.f, 300.f); r.Frames(2);
      CHECK(std::fabs(r.client.game.model.GetCueBall()->x - 300.f) < 1e-5f, "off-table / NaN cue ball positions are rejected");
      r.host.game.model.currentPlayer = 1; r.client.game.model.currentPlayer = 1; r.host.session.SendPocketCall(4); r.Frames(2);
      CHECK(r.client.game.model.calledPocketP2 == 4, "pocket call is mapped like the original (player 1 to move -> P2 slot)"); }

    // ---- liveness ----
    { Rig r; r.Connect(L"pw", L"pw"); r.Frames(5); r.Frames(1500);
      CHECK(r.host.session.IsConnected() && r.client.session.IsConnected(), "heartbeats keep an idle connection alive for 25 seconds"); }
    { Rig r; r.Connect(L"pw", L"pw"); r.Frames(5);
      r.host.game.rules.InitGame(false); r.host.game.model.currentGameState = PLAYER1_TURN;
      for (int i = 0; i < 400; ++i) r.host.session.OnFrame();                              // client goes silent
      CHECK(!r.host.session.IsConnected() && r.host.obs.lost == 1, "silent peer: host times out after ~5 s");
      CHECK(r.host.game.model.currentGameState == GAME_OVER && r.host.game.model.gameOverMessage.find(L"(Connection Lost)") != std::wstring::npos, "silent peer: local player wins by '(Connection Lost)'"); }
    { Rig r; r.Connect(L"pw", L"pw"); r.Frames(5);
      r.host.game.rules.InitGame(false); r.host.game.model.currentGameState = PLAYER1_TURN;
      r.client.session.Disconnect(); r.Frames(2);
      CHECK(!r.host.session.IsConnected() && r.host.obs.oppLeft == 1 && r.host.game.model.currentGameState == GAME_OVER &&
            r.host.game.model.gameOverMessage.find(L"(Opponent Disconnected)") != std::wstring::npos, "graceful disconnect: host is told and wins"); }

    // ---- hostile / broken input ----
    auto packet = [](uint32_t type, const void* payload, size_t n) {
        std::vector<uint8_t> pkt(sizeof(net::NetPacketHeader) + n); net::NetPacketHeader h{ type, 1 };
        memcpy(pkt.data(), &h, sizeof(h)); if (n) memcpy(pkt.data() + sizeof(h), payload, n); return pkt; };
    const net::Endpoint attacker{ 0x0A000001u, 6000 };
    { Rig r; r.Connect(L"pw", L"pw"); r.Frames(5);
      GameModel before = r.host.game.model;
      net::NetStateSync s = {}; s.currentPlayer = 2; s.gameState = GAME_OVER;
      r.net.Inject(attacker, kHostEp, packet(net::NET_STATE_SYNC, &s, sizeof(s))); r.Frames(2);
      CHECK(r.host.game.model.currentGameState == before.currentGameState && r.host.game.model.currentPlayer == before.currentPlayer, "a third party cannot inject state after authentication");
      r.net.Inject(attacker, kHostEp, packet(net::NET_HELLO, nullptr, 0)); r.Frames(2);
      CHECK(r.host.session.Peer() == kClientEp && r.host.session.IsAuthenticated(), "a replayed HELLO from a stranger cannot hijack an authenticated session");
      uint8_t fake[32] = {}; r.net.Inject(kClientEp, kHostEp, packet(net::NET_AUTH, fake, 32)); r.Frames(2);
      CHECK(r.host.session.IsAuthenticated() && r.host.session.IsConnected(), "a replayed AUTH after authentication is ignored"); }
    { Rig r; r.Connect(L"pw", L"pw"); r.Frames(5); for (Peer* p : { &r.host, &r.client }) p->game.rules.InitGame(false);
      GameModel before = r.client.game.model;
      for (int32_t count : { 0x7FFFFFFF, -5, 65, 1000000 }) {
          net::NetStateSync s = {}; s.currentPlayer = 2; s.gameState = GAME_OVER; s.ballCount = count;
          r.net.Inject(kHostEp, kClientEp, packet(net::NET_STATE_SYNC, &s, sizeof(s))); }
      r.Frames(2);
      CHECK(r.client.game.model.currentGameState == before.currentGameState && r.client.game.model.currentPlayer == before.currentPlayer, "STATE_SYNC with an absurd ball count is rejected (the original trusted it)");
      net::NetStateSync ok = {}; ok.currentPlayer = 2; ok.gameState = PLAYER2_TURN; ok.ballCount = 2;
      net::NetBallState b[2] = { { 0, 321.f, 222.f, 0, 0, 0, 0 }, { 5, 400.f, 300.f, 1, 1, 1, 0 } };
      std::vector<uint8_t> pl(sizeof(ok) + sizeof(b)); memcpy(pl.data(), &ok, sizeof(ok)); memcpy(pl.data() + sizeof(ok), b, sizeof(b));
      r.net.Inject(kHostEp, kClientEp, packet(net::NET_STATE_SYNC, pl.data(), pl.size())); r.Frames(2);
      CHECK(r.client.game.model.currentPlayer == 2 && r.client.game.model.GetCueBall()->x == 321.f && r.client.game.model.GetBallById(5)->isPocketed, "a well-formed STATE_SYNC is applied"); }
    { Rig r; r.host.session.SetRandomSource([](uint8_t* p, size_t n) { for (size_t i = 0; i < n; ++i) p[i] = 3; });
      r.Connect(L"pw", L"pw");                                                         // host waits, nobody has authenticated
      r.net.Inject(attacker, kHostEp, packet(net::NET_DISCONNECT, nullptr, 0));
      net::NetStateSync s = {}; s.currentPlayer = 2; s.gameState = GAME_OVER;
      r.net.Inject(attacker, kHostEp, packet(net::NET_STATE_SYNC, &s, sizeof(s)));
      net::NetShotData shot{ 0.f, 15.f, 0.f, 0.f }; r.net.Inject(attacker, kHostEp, packet(net::NET_SHOT, &shot, sizeof(shot)));
      r.host.session.OnFrame();
      CHECK(r.host.session.IsConnected() && r.host.game.model.currentGameState != GAME_OVER && r.host.game.model.currentGameState != SHOT_IN_PROGRESS, "before authentication, strangers cannot disconnect, shoot or overwrite the state"); }
    { // fuzz: random garbage, truncated and type-forged packets from the legitimate peer address, in every connection state
      std::mt19937 rng(2024); int packets = 0;
      for (int round = 0; round < 24; ++round) {
          Rig r; r.Connect(L"pw", L"pw"); if (round % 3 != 0) r.Frames(5);
          for (Peer* p : { &r.host, &r.client }) { p->game.rules.InitGame(false); p->game.model.isOpeningBreakShot = false; }
          if (round % 3 == 2) { r.host.game.model.currentGameState = PLAYER1_TURN; }
          for (int i = 0; i < 500; ++i) {
              std::vector<uint8_t> pkt(rng() % 140);
              for (auto& b : pkt) b = uint8_t(rng());
              if (pkt.size() >= 4 && rng() % 4 != 0) { uint32_t t = 1 + rng() % 13; memcpy(pkt.data(), &t, 4); }
              if (rng() % 2) r.net.Inject(kClientEp, kHostEp, pkt); else r.net.Inject(kHostEp, kClientEp, pkt);
              ++packets;
              r.Frames(1);
              if (!r.host.session.IsConnected() && !r.client.session.IsConnected()) {      // forged DISCONNECTs from the peer can end it: restart and keep fuzzing
                  r.Connect(L"pw", L"pw"); r.Frames(5);
              }
          }
      }
      CHECK(packets > 5000, "fuzz: thousands of garbage/forged packets processed without crashing either side"); }
}

int main() {
    printf("== Stage 4 tests: crypto, settings, audio parsing, network ==\n");
    CryptoTests(); SettingsTests(); WavTests(); NetworkTests();
    printf("%d checks passed, %d failed\n%s\n", g_pass, g_fail, g_fail ? "FAILED" : "ALL PASSED");
    return g_fail;
}
