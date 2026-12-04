// =============================================================================
//  GameEvents.h - the seams between the platform-independent game core and
//  the outside world (audio, persistence, network, AI).  Implement these in
//  the later stages; every callback is optional.
// =============================================================================
#pragma once

namespace pool {

enum class GameSound { Cue, Pocket, Wall, Hit, Rack, Won, Loss, Foul };

struct IGameEvents {
    virtual ~IGameEvents() = default;
    // Already gated by GameModel::g_soundEffectsMuted (the original wrapped every PlayGameSound in that test).
    virtual void PlaySound(GameSound) {}
    // Win/loss statistics changed -> persist (was SaveSettings()).
    virtual void OnStatsChanged() {}
    // End of ProcessShotResults in NETWORK_PLAY mode -> send the authoritative state (was NetSendStateSync()).
    virtual void OnShotResolved() {}
    // A shot is about to be applied (was NetSendShot); the network layer decides if it is the local player's.
    virtual void OnLocalShot(float /*angle*/, float /*power*/, float /*spinX*/, float /*spinY*/) {}
    // The cached AI hints are stale (was g_cachedHints.clear()).
    virtual void OnHintsInvalidated() {}
    // Called at the start of every GameController::Update (was the g_netConnected packet pump + heartbeat).
    virtual void OnFrame() {}
    // Network mode: is this machine the host? (decides who breaks)
    virtual bool IsNetworkHost() { return false; }
};

// The AI stage implements this; GameController schedules it exactly like the original GameUpdate.
struct IAIController {
    virtual ~IAIController() = default;
    virtual void AIMakeDecision() = 0;     // plan the next shot / call the 8-ball pocket
    virtual void AIPlaceCueBall() = 0;     // ball-in-hand placement
    virtual void AIBreakShot() = 0;        // opening break
};

} // namespace pool
