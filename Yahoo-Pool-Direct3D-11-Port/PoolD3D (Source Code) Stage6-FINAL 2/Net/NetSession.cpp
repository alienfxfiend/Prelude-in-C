#include "NetSession.h"
#include "Sha256.h"
#include <cstring>
#include <random>

namespace net {
using namespace pool;

NetSession::NetSession(GameController& game, AppSettings& app) : m_g(game), m_app(app) {
    m_rng = [](uint8_t* p, size_t n) {
        std::random_device rd;
        for (size_t i = 0; i < n; ++i) p[i] = static_cast<uint8_t>(rd());
    };
}
NetSession::~NetSession() { m_obs = nullptr; if (m_connected) Disconnect(); }   // never call back into a UI that may already be gone

void NetSession::SetStatus(std::wstring s) { m_status = std::move(s); if (m_obs) m_obs->OnStatus(m_status); }

// ------------------------------------------------------------------ connection -----------------
bool NetSession::StartHost(std::unique_ptr<ITransport> transport, const std::wstring& password) {
    if (!transport) return false;
    if (m_connected) Disconnect();                    // restart cleanly
    m_t = std::move(transport);
    { Endpoint f; std::vector<uint8_t> d; while (m_t->Poll(f, d)) {} }   // drop stale datagrams from an earlier session
    m_role = NR_HOST;
    m_password = password;
    m_connected = true; m_disconnectRequested = false; m_authDone = false; m_remoteReady = false;
    m_peer = Endpoint{};
    m_seq = 0; m_frame = m_lastPacketFrame = m_heartbeatCounter = 0;
    m_rng(m_challenge, 32);
    SetStatus(L"Hosting — waiting for opponent…");
    return true;
}

bool NetSession::StartClient(std::unique_ptr<ITransport> transport, const Endpoint& host, const std::wstring& password) {
    if (!transport) return false;
    if (m_connected) Disconnect();
    m_t = std::move(transport);
    { Endpoint f; std::vector<uint8_t> d; while (m_t->Poll(f, d)) {} }   // drop stale datagrams from an earlier session
    m_role = NR_CLIENT;
    m_password = password;
    m_peer = host;
    m_connected = true; m_disconnectRequested = false; m_authDone = false; m_remoteReady = false;
    m_seq = 0; m_frame = m_lastPacketFrame = m_heartbeatCounter = 0;
    SendPacket(NET_HELLO, nullptr, 0);
    std::string ip = host.ToString();
    SetStatus(L"Connecting to " + std::wstring(ip.begin(), ip.end()) + L" …");
    return true;
}

void NetSession::Disconnect() {
    if (!m_connected) return;
    m_disconnectRequested = true;
    SendPacket(NET_DISCONNECT, nullptr, 0);
    m_connected = false;
    if (m_t) { m_t->Close(); m_t.reset(); }
    m_role = NR_NONE;
    m_authDone = false;
    SetStatus(L"Disconnected");
}

// ------------------------------------------------------------------ sending -------------------
void NetSession::SendPacket(NetPacketType type, const void* payload, size_t len) {
    if (!m_t || !m_connected) return;
    std::vector<uint8_t> pkt(sizeof(NetPacketHeader) + len);
    NetPacketHeader h{ static_cast<uint32_t>(type), m_seq++ };
    std::memcpy(pkt.data(), &h, sizeof(h));
    if (len > 0) std::memcpy(pkt.data() + sizeof(h), payload, len);
    m_t->SendTo(m_peer, pkt.data(), pkt.size());
}

void NetSession::OnLocalShot(float angle, float power, float spinX, float spinY) {
    if (m_applyingRemoteShot) return;                                            // hardening: never echo the peer's own shot
    if (m_g.model.gameMode != NETWORK_PLAY || !IsLocalPlayerTurn()) return;       // original ApplyShot condition
    if (!m_connected || !m_authDone) return;
    NetShotData s{ angle, power, spinX, spinY };
    for (int i = 0; i < 3; ++i) SendPacket(NET_SHOT, &s, sizeof(s));             // sent 3x: UDP, no retransmit
}

void NetSession::OnShotResolved() { SendStateSync(); }

void NetSession::SendStateSync() {
    if (!m_connected || !m_authDone) return;
    const GameModel& m = m_g.model;
    NetStateSync sync = {};
    sync.currentPlayer = m.currentPlayer;
    sync.gameState = static_cast<int32_t>(m.currentGameState);
    sync.p1BallsPocketed = m.player1Info.ballsPocketedCount;
    sync.p2BallsPocketed = m.player2Info.ballsPocketedCount;
    sync.p1AssignedType = static_cast<int32_t>(m.player1Info.assignedType);
    sync.p2AssignedType = static_cast<int32_t>(m.player2Info.assignedType);
    sync.ballsOnTable = m.ballsOnTableCount;
    sync.calledPocketP1 = m.calledPocketP1;
    sync.calledPocketP2 = m.calledPocketP2;
    sync.ballCount = static_cast<int32_t>(m.balls.size());
    std::vector<uint8_t> pkt(sizeof(NetStateSync) + m.balls.size() * sizeof(NetBallState));
    std::memcpy(pkt.data(), &sync, sizeof(sync));
    for (size_t i = 0; i < m.balls.size(); ++i) {
        NetBallState b;
        b.id = m.balls[i].id; b.x = m.balls[i].x; b.y = m.balls[i].y; b.vx = m.balls[i].vx; b.vy = m.balls[i].vy;
        b.isPocketed = m.balls[i].isPocketed ? 1 : 0; b.rotationAngle = m.balls[i].rotationAngle;
        std::memcpy(pkt.data() + sizeof(NetStateSync) + i * sizeof(NetBallState), &b, sizeof(b));
    }
    SendPacket(NET_STATE_SYNC, pkt.data(), pkt.size());
}

void NetSession::SendCueBallPos(float x, float y) {
    if (!m_connected || !m_authDone) return;
    float pos[2] = { x, y };
    SendPacket(NET_CUEBALL_POS, pos, sizeof(pos));
}
void NetSession::SendPocketCall(int pocket) {
    if (!m_connected || !m_authDone) return;
    int32_t p = pocket;
    SendPacket(NET_POCKET_CALL, &p, sizeof(p));
}
void NetSession::SendHeartbeat() {
    if (!m_connected || !m_authDone) return;
    SendPacket(NET_HEARTBEAT, nullptr, 0);
}

bool NetSession::IsLocalPlayerTurn() const {
    if (m_g.model.gameMode != NETWORK_PLAY) return true;
    int localPlayer = (m_role == NR_HOST) ? 1 : 2;
    return m_g.model.currentPlayer == localPlayer;
}

// ------------------------------------------------------------------ per frame ------------------
void NetSession::OnFrame() {
    if (!m_connected) return;
    ++m_frame;
    ProcessPackets();
    if (m_authDone && ++m_heartbeatCounter >= kHeartbeatFrames) {                // ~0.5 s
        m_heartbeatCounter = 0;
        SendHeartbeat();
    }
}

void NetSession::ProcessPackets() {
    // drain the transport (the original receive thread did this; after authentication only the peer is accepted)
    if (m_t && !m_disconnectRequested) {
        Endpoint from; std::vector<uint8_t> data;
        int budget = kMaxPacketsPerFrame;
        while (budget-- > 0 && m_connected && m_t && m_t->Poll(from, data)) {
            if (m_authDone && from != m_peer) continue;
            if (data.size() < sizeof(NetPacketHeader)) continue;
            m_lastPacketFrame = m_frame;
            Handle(from, data.data(), data.size());
        }
    }
    GameModel& m = m_g.model;
    if (m_connected && m_authDone && m_frame - m_lastPacketFrame > kTimeoutFrames) {
        SetStatus(L"Connection timed out!");
        m_connected = false;
        if (m.currentGameState != GAME_OVER) {
            int localP = (m_role == NR_HOST) ? 1 : 2;
            m_g.rules.FinalizeGame(localP, (localP == 1) ? 2 : 1, L"(Connection Lost)");
        }
        if (m_obs) m_obs->OnConnectionLost();
    }
}

void NetSession::Handle(const Endpoint& from, const uint8_t* data, size_t size) {
    NetPacketHeader hdr; std::memcpy(&hdr, data, sizeof(hdr));
    const uint8_t* payload = data + sizeof(NetPacketHeader);
    const size_t plen = size - sizeof(NetPacketHeader);
    GameModel& m = m_g.model;

    // ---- who may say what (hardening; the original accepted all of these from anyone before authentication) ----
    const NetPacketType type = static_cast<NetPacketType>(hdr.type);
    const bool fromPeer = (from == m_peer);
    if (m_role == NR_CLIENT && !fromPeer) return;                                  // a client only ever talks to its host
    if (m_role == NR_HOST && !m_authDone && type != NET_HELLO && !fromPeer) return; // before auth: strangers may only knock
    const bool gameplay = type == NET_SHOT || type == NET_STATE_SYNC || type == NET_CUEBALL_POS ||
                          type == NET_POCKET_CALL || type == NET_HEARTBEAT;
    if (gameplay && !m_authDone) return;                                           // no gameplay traffic before the handshake
    if (type == NET_DISCONNECT && !fromPeer) return;                               // only the peer can end the session

    switch (type) {
    case NET_HELLO:
        if (m_role == NR_HOST && !m_authDone) {
            m_peer = from;                                                        // remember who knocked
            SendPacket(NET_CHALLENGE, m_challenge, 32);
            SetStatus(L"Incoming connection — challenge sent…");
        }
        break;

    case NET_CHALLENGE:
        if (m_role == NR_CLIENT && !m_authDone && plen == 32) {
            std::string pwd = settings::ToUtf8(m_password);
            uint8_t hmac[32];
            HmacSha256(reinterpret_cast<const uint8_t*>(pwd.data()), pwd.size(), payload, 32, hmac);
            SendPacket(NET_AUTH, hmac, 32);
            SetStatus(L"Authentication response sent…");
        }
        break;

    case NET_AUTH:
        if (m_role == NR_HOST && !m_authDone && plen == 32) {
            std::string pwd = settings::ToUtf8(m_password);
            uint8_t expected[32];
            HmacSha256(reinterpret_cast<const uint8_t*>(pwd.data()), pwd.size(), m_challenge, 32, expected);
            if (ConstantTimeEqual(payload, expected, 32)) {
                SendPacket(NET_AUTH_OK, nullptr, 0);
                NetGameConfig cfg = { static_cast<int32_t>(m.currentGameType), static_cast<int32_t>(m_app.selectedTableColor), m.targetScoreStraightPool };
                SendPacket(NET_GAME_CONFIG, &cfg, sizeof(cfg));
                m_authDone = true;
                m_remoteReady = true;
                SetStatus(L"Authenticated! Opponent connected.");
            } else {
                SendPacket(NET_AUTH_FAIL, nullptr, 0);
                SetStatus(L"Authentication FAILED — wrong password!");
                m_disconnectRequested = true;
            }
        }
        break;

    case NET_AUTH_OK:
        if (m_role == NR_CLIENT && !m_authDone) {
            m_authDone = true;
            m_remoteReady = true;
            SetStatus(L"Authenticated! Connected to host.");
        }
        break;

    case NET_GAME_CONFIG:
        if (m_role == NR_CLIENT && plen >= sizeof(NetGameConfig)) {
            NetGameConfig cfg; std::memcpy(&cfg, payload, sizeof(cfg));
            m.currentGameType = static_cast<GameType>(cfg.gameType);
            m_app.selectedTableColor = static_cast<TableColor>(cfg.tableColor);
            m.targetScoreStraightPool = cfg.targetScore;
            SetStatus(L"Authenticated! Host rules received.");
            if (m_obs) m_obs->OnGameConfigReceived();                              // render picks the table colour
        }
        break;

    case NET_AUTH_FAIL:
        if (m_role == NR_CLIENT) {
            SetStatus(L"Authentication FAILED — wrong password!");
            m_disconnectRequested = true;
        }
        break;

    case NET_SHOT:
        if (plen >= sizeof(NetShotData)) {
            NetShotData s; std::memcpy(&s, payload, sizeof(s));
            m.firstHitBallIdThisShot = -1;
            m.firstHitTimeThisShot = -1.0f;
            m.cueHitObjectBallThisShot = false;
            m.railHitAfterContact = false;
            m_g.PlaySound(GameSound::Cue);
            m_applyingRemoteShot = true;
            m_g.physics.ApplyShot(s.power, s.angle, s.spinX, s.spinY);
            m_applyingRemoteShot = false;
            m.currentGameState = SHOT_IN_PROGRESS;
            m.foulCommitted = false;
            m.pocketedThisTurn.clear();
            m.shotPower = 0;
            m.isAiming = false;
            m.isDraggingStick = false;
        }
        break;

    case NET_STATE_SYNC:
        if (plen >= sizeof(NetStateSync)) {
            NetStateSync sync; std::memcpy(&sync, payload, sizeof(sync));
            // hardening vs the original: reject absurd / negative ball counts (it trusted the field)
            if (sync.ballCount < 0 || static_cast<size_t>(sync.ballCount) > kMaxStateBalls) break;
            size_t need = static_cast<size_t>(sync.ballCount) * sizeof(NetBallState);
            if (plen >= sizeof(NetStateSync) + need) {
                m.currentPlayer = sync.currentPlayer;
                m.currentGameState = static_cast<GameState>(sync.gameState);
                m.player1Info.ballsPocketedCount = sync.p1BallsPocketed;
                m.player2Info.ballsPocketedCount = sync.p2BallsPocketed;
                m.player1Info.assignedType = static_cast<BallType>(sync.p1AssignedType);
                m.player2Info.assignedType = static_cast<BallType>(sync.p2AssignedType);
                m.ballsOnTableCount = sync.ballsOnTable;
                m.calledPocketP1 = sync.calledPocketP1;
                m.calledPocketP2 = sync.calledPocketP2;
                for (int i = 0; i < sync.ballCount; ++i) {
                    NetBallState bs; std::memcpy(&bs, payload + sizeof(NetStateSync) + i * sizeof(NetBallState), sizeof(bs));
                    Ball* b = m.GetBallById(bs.id);
                    if (b) {
                        b->x = bs.x; b->y = bs.y; b->vx = bs.vx; b->vy = bs.vy;
                        b->isPocketed = bs.isPocketed != 0;
                        b->rotationAngle = bs.rotationAngle;
                    }
                }
                m.shotPower = 0; m.isAiming = false; m.isDraggingStick = false;
                if (m_obs) m_obs->OnStateSynced();
            }
        }
        break;

    case NET_CUEBALL_POS:
        if (plen >= sizeof(float) * 2) {
            float pos[2]; std::memcpy(pos, payload, sizeof(pos));
            if (pos[0] >= TABLE_LEFT && pos[0] <= TABLE_RIGHT && pos[1] >= TABLE_TOP && pos[1] <= TABLE_BOTTOM) {   // also rejects NaN
                Ball* cue = m.GetCueBall();
                if (cue) { cue->x = pos[0]; cue->y = pos[1]; cue->vx = 0; cue->vy = 0; }
            }
        }
        break;

    case NET_POCKET_CALL:
        if (plen >= sizeof(int32_t)) {
            int32_t p; std::memcpy(&p, payload, sizeof(p));
            if (m.currentPlayer == 1) m.calledPocketP2 = p;                       // original mapping, kept as is
            else                      m.calledPocketP1 = p;
        }
        break;

    case NET_HEARTBEAT:
        break;                                                                    // just confirms liveness

    case NET_DISCONNECT:
        SetStatus(L"Opponent disconnected!");
        m_connected = false;
        if (m_obs) m_obs->OnOpponentDisconnected();
        if (m.currentGameState != GAME_OVER) {
            int localP = (m_role == NR_HOST) ? 1 : 2;
            m_g.rules.FinalizeGame(localP, (localP == 1) ? 2 : 1, L"(Opponent Disconnected)");
        }
        break;

    default: break;
    }
}

} // namespace net
