// =============================================================================
//  NetSession.h - network play (host / client), ported from NetStartHost / NetStartClient /
//  NetProcessPackets / NetSend* / IsLocalPlayerTurn.  Talks to the game only through GameController.
//
//  Wiring (done by the app in stage 6):
//    - call session.OnFrame() once per Update (GameController::OnFrame via IGameEvents),
//    - forward IGameEvents::OnLocalShot  -> session.OnLocalShot(...)
//      and     IGameEvents::OnShotResolved -> session.OnShotResolved()
//      and     IGameEvents::IsNetworkHost  -> session.Role() == NR_HOST
//    - UI: SendCueBallPos / SendPocketCall where the original called NetSendCueBallPos / NetSendPocketCall
// =============================================================================
#pragma once
#include <memory>
#include <string>
#include <functional>
#include "../Core/GameController.h"
#include "../Core/Settings.h"
#include "ITransport.h"
#include "NetProtocol.h"

namespace net {

// UI notifications (the original showed message boxes / called InvalidateRect directly)
struct INetObserver {
    virtual ~INetObserver() = default;
    virtual void OnStatus(const std::wstring&) {}
    virtual void OnOpponentDisconnected() {}     // was MessageBox "Your opponent has disconnected..."
    virtual void OnConnectionLost() {}           // heartbeat timeout
    virtual void OnGameConfigReceived() {}       // client: table colour / game type / score came from the host
    virtual void OnStateSynced() {}              // was InvalidateRect after a STATE_SYNC
};

class NetSession {
public:
    NetSession(pool::GameController& game, pool::AppSettings& app);
    ~NetSession();

    void SetObserver(INetObserver* o) { m_obs = o; }
    // random source for the challenge nonce; default = std::random_device (OS entropy)
    void SetRandomSource(std::function<void(uint8_t*, size_t)> f) { m_rng = std::move(f); }

    // ---- connection ----
    bool StartHost(std::unique_ptr<ITransport> transport, const std::wstring& password);
    bool StartClient(std::unique_ptr<ITransport> transport, const Endpoint& host, const std::wstring& password);
    void Disconnect();

    // ---- per frame ----
    void OnFrame();                              // frame counter, ProcessPackets, heartbeat (was the g_netConnected block of GameUpdate)
    void ProcessPackets();

    // ---- game hooks ----
    void OnLocalShot(float angle, float power, float spinX, float spinY);   // from physics ApplyShot (NetSendShot)
    void OnShotResolved();                                                  // from Rules (NetSendStateSync)
    void SendCueBallPos(float x, float y);
    void SendPocketCall(int pocket);
    bool IsLocalPlayerTurn() const;

    // ---- state ----
    bool IsConnected() const { return m_connected; }
    bool IsAuthenticated() const { return m_authDone; }
    bool RemoteReady() const { return m_remoteReady; }
    bool DisconnectRequested() const { return m_disconnectRequested; }
    NetworkRole Role() const { return m_role; }
    const std::wstring& Status() const { return m_status; }
    const Endpoint& Peer() const { return m_peer; }

private:
    void SendPacket(NetPacketType type, const void* payload, size_t len);
    void Handle(const Endpoint& from, const uint8_t* data, size_t size);
    void SendStateSync();
    void SendHeartbeat();
    void SetStatus(std::wstring s);

    pool::GameController& m_g;
    pool::AppSettings& m_app;
    std::unique_ptr<ITransport> m_t;
    INetObserver* m_obs = nullptr;
    std::function<void(uint8_t*, size_t)> m_rng;

    NetworkRole m_role = NR_NONE;
    bool m_connected = false, m_disconnectRequested = false, m_authDone = false, m_remoteReady = false;
    Endpoint m_peer;
    std::wstring m_password, m_status = L"Not connected";
    uint8_t m_challenge[32] = {};
    uint32_t m_seq = 0;
    int m_frame = 0, m_lastPacketFrame = 0, m_heartbeatCounter = 0;
    bool m_applyingRemoteShot = false;                // a shot received from the peer must never be echoed back
    static constexpr int kMaxPacketsPerFrame = 512;   // flood guard: bounds the work done per frame
};

} // namespace net
