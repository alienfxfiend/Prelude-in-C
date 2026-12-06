// =============================================================================
//  GameController.h - owns GameModel + Table + Physics + Rules and runs the frame loop
//  (the original GameUpdate / SkipCurrentShot).  This is the one object the app creates.
//
//    GameController game;
//    game.SetEvents(&audioAndNetworkAdapter);     // IGameEvents (sound, stats, network)
//    game.SetAI(&aiPlayer);                       // IAIController (stage 3b)
//    game.rules.InitGame();
//    every 1/60 s:  game.Update();
// =============================================================================
#pragma once
#include "GameEvents.h"
#include "GameModel.h"
#include "Physics.h"
#include "Rules.h"
#include "Table.h"

namespace pool {

class GameController : private IPhysicsEvents {
public:
    GameController();
    GameController(const GameController&) = delete;
    GameController& operator=(const GameController&) = delete;

    GameModel model;
    Table     table;
    Physics   physics;
    Rules     rules;

    void SetEvents(IGameEvents* e);
    void SetAI(IAIController* ai) { m_ai = ai; }

    void Update();                       // one 60 Hz tick (was GameUpdate)
    void SkipCurrentShot();              // fast-forward the running shot silently, then score it
    void PlaySound(GameSound s) { Sound(s); }   // gated by the sound-mute flag (used by the network layer)

private:
    // IPhysicsEvents -> IGameEvents (honouring the global sound mute exactly like the original)
    void OnWallHit() override   { Sound(GameSound::Wall); }
    void OnBallHit() override   { Sound(GameSound::Hit); }
    void OnPocketed() override  { Sound(GameSound::Pocket); }
    void OnCueStrike() override { Sound(GameSound::Cue); }
    void OnBeforeShot(float a, float p, float sx, float sy) override { if (m_ev) m_ev->OnLocalShot(a, p, sx, sy); }
    void OnHintsInvalidated() override { if (m_ev) m_ev->OnHintsInvalidated(); }
    void Sound(GameSound s) { if (!model.g_soundEffectsMuted && m_ev) m_ev->PlaySound(s); }

    IGameEvents*  m_ev = nullptr;
    IAIController* m_ai = nullptr;
};

} // namespace pool
