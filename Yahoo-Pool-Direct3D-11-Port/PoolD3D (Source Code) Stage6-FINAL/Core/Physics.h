// =============================================================================
//  Physics.h - ball physics, collisions, pocketing, shot application
//  Ported 1:1 from UpdatePhysics / CheckCollisions / CheckPockets / ApplyShot.
//  Side effects that used to be hard-wired (sounds, network send, hint cache)
//  now go through IPhysicsEvents so physics has no platform dependencies.
// =============================================================================
#pragma once
#include "GameModel.h"
#include "Table.h"

namespace pool {

// Implement this in your audio / network / AI layers. All callbacks are optional.
struct IPhysicsEvents {
    virtual ~IPhysicsEvents() = default;
    virtual void OnWallHit() {}          // once per frame at most (was PlayGameSound(IDR_WAV_WALL))
    virtual void OnBallHit() {}          // once per frame at most (IDR_WAV_HIT)
    virtual void OnPocketed() {}         // once per CheckPockets call at most (IDR_WAV_POCKET)
    virtual void OnCueStrike() {}        // power > 0.1 (IDR_WAV_CUE)
    // Called FIRST in ApplyShot, before anything changes. The network layer sends the shot here
    // when gameMode == NETWORK_PLAY and it is the local player's turn (was NetSendShot).
    virtual void OnBeforeShot(float /*angle*/, float /*power*/, float /*spinX*/, float /*spinY*/) {}
    virtual void OnHintsInvalidated() {} // AI hint cache must be cleared (was g_cachedHints.clear())
};

class Physics {
public:
    Physics(GameModel& model, const Table& table) : m_m(model), m_t(table) {}
    void SetEvents(IPhysicsEvents* e) { m_ev = e; }

    void UpdatePhysics();                // integrate one frame: motion, friction, spin visuals, trails, bounds
    void CheckCollisions();              // rim + cushions + ball/ball (with first-hit tracking)
    bool CheckPockets();                 // true if any ball was pocketed this call
    bool AreBallsMoving() const { return m_m.AreBallsMoving(); }
    void ApplyShot(float power, float angle, float spinX, float spinY);

private:
    GameModel& m_m;
    const Table& m_t;
    IPhysicsEvents* m_ev = nullptr;
};

} // namespace pool
