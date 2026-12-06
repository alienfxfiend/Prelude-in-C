// =============================================================================
//  NetProtocol.h - wire format of network play (identical to the original, so a V76 build and a
//  converted build could even play each other: same packet ids, same packed structs, UDP).
//
//    Client                           Host
//      HELLO            ----------->  (remember sender)
//                       <-----------  CHALLENGE  (32 random bytes)
//      AUTH = HMAC-SHA256(password, nonce) ->
//                       <-----------  AUTH_OK + GAME_CONFIG   (or AUTH_FAIL)
//      then SHOT / STATE_SYNC / CUEBALL_POS / POCKET_CALL / HEARTBEAT / DISCONNECT in both directions
// =============================================================================
#pragma once
#include <cstdint>

namespace net {

enum NetworkRole { NR_NONE, NR_HOST, NR_CLIENT };

enum NetPacketType : uint32_t {
    NET_HELLO = 1,        // Client -> Server: initiate handshake
    NET_CHALLENGE = 2,    // Server -> Client: 32-byte random nonce
    NET_AUTH = 3,         // Client -> Server: HMAC-SHA256(password, nonce)
    NET_AUTH_OK = 4,      // Server -> Client: authentication accepted
    NET_AUTH_FAIL = 5,    // Server -> Client: wrong password
    NET_SHOT = 6,         // Bidirectional: shot parameters (angle, power, spin)
    NET_STATE_SYNC = 7,   // Bidirectional: authoritative full-table state
    NET_HEARTBEAT = 8,    // Bidirectional: keep-alive / disconnect detection
    NET_DISCONNECT = 9,   // Bidirectional: graceful disconnect notice
    NET_CUEBALL_POS = 10, // Bidirectional: ball-in-hand cue ball placement
    NET_POCKET_CALL = 11, // Bidirectional: 8-ball called pocket
    NET_GAME_CONFIG = 12, // Host -> Client: authoritative game rules (mode, colour, score)
};

#pragma pack(push, 1)
struct NetPacketHeader { uint32_t type; uint32_t seq; };
struct NetShotData { float angle, power, spinX, spinY; };
struct NetBallState { int32_t id; float x, y, vx, vy; int32_t isPocketed; float rotationAngle; };
struct NetStateSync {
    int32_t currentPlayer, gameState, p1BallsPocketed, p2BallsPocketed, p1AssignedType, p2AssignedType,
            ballsOnTable, calledPocketP1, calledPocketP2, ballCount;
};
struct NetGameConfig { int32_t gameType, tableColor, targetScore; };
#pragma pack(pop)

constexpr int kHeartbeatFrames = 30;        // ~0.5 s at 60 FPS
constexpr int kTimeoutFrames = 300;         // ~5 s without any packet after authentication
constexpr int kDefaultPort = 5150;
constexpr size_t kMaxStateBalls = 64;       // sanity cap on the ball count in a STATE_SYNC

} // namespace net
