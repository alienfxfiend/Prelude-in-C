#include "GameController.h"

namespace pool {

GameController::GameController() : physics(model, table), rules(model) {
    physics.SetEvents(this);
}

void GameController::SetEvents(IGameEvents* e) {
    m_ev = e;
    rules.SetEvents(e);
}

// Ported 1:1 from GameUpdate().  The three AI entry points and the network pump are behind interfaces.
void GameController::Update() {
    GameModel& m = model;

    if (m_ev) m_ev->OnFrame();                                    // network packet pump + heartbeat (was g_netConnected block)

    if (m.currentGameState == SHOT_IN_PROGRESS) {
        physics.UpdatePhysics();
        physics.CheckCollisions();
        physics.CheckPockets();                                   // essential: sink balls every frame

        if (m.AreBallsMoving()) {
            m.isAiming = false;
            m.aiIsDisplayingAim = false;
        }
        if (!m.AreBallsMoving()) rules.ProcessShotResults();
        return;
    }

    bool isAITurn = m.g_isDemoMode || (m.isPlayer2AI && m.currentPlayer == 2);
    if (isAITurn && !m.AreBallsMoving()) {

        // Demo mode (CPU vs CPU): keep the AI turn flag armed whenever a turn can start
        if (m.g_isDemoMode && !m.aiTurnPending && !m.aiIsDisplayingAim && m.currentGameState != SHOT_IN_PROGRESS &&
            m.currentGameState != AI_THINKING && m.currentGameState != GAME_OVER) {
            if (m.currentGameState == PLAYER1_TURN || m.currentGameState == PLAYER2_TURN ||
                m.currentGameState == BALL_IN_HAND_P1 || m.currentGameState == BALL_IN_HAND_P2 ||
                m.currentGameState == PRE_BREAK_PLACEMENT) {
                m.aiTurnPending = true;
            }
        }

        if (m.currentGameState == AI_THINKING && m.aiTurnPending) {
            m.aiTurnPending = false;                              // consume the pending flag
            if (m_ai) m_ai->AIMakeDecision();                     // CPU calls its pocket or plans its shot
            return;
        }

        if ((m.currentPlayer == 2 && m.currentGameState == CHOOSING_POCKET_P2) ||
            (m.currentPlayer == 1 && m.currentGameState == CHOOSING_POCKET_P1)) {
            m.currentGameState = AI_THINKING;
            m.aiTurnPending = true;
            return;                                               // process on the next tick
        }

        if (m.aiIsDisplayingAim) {                                // AI is showing its planned shot
            m.aiAimDisplayFramesLeft--;
            if (m.aiAimDisplayFramesLeft <= 0) {
                m.aiIsDisplayingAim = false;
                if (m.aiPlannedShotDetails.isValid) {
                    m.firstHitBallIdThisShot = -1;
                    m.firstHitTimeThisShot = -1.0f;
                    m.cueHitObjectBallThisShot = false;
                    m.railHitAfterContact = false;
                    Sound(GameSound::Cue);
                    physics.ApplyShot(m.aiPlannedShotDetails.power, m.aiPlannedShotDetails.angle,
                                      m.aiPlannedShotDetails.spinX, m.aiPlannedShotDetails.spinY);
                    m.aiPlannedShotDetails.isValid = false;
                }
                m.currentGameState = SHOT_IN_PROGRESS;
                m.foulCommitted = false;
                m.pocketedThisTurn.clear();
            }
            return;
        }

        if ((m.currentGameState == CHOOSING_POCKET_P2 || m.currentGameState == CHOOSING_POCKET_P1) && m.aiTurnPending) {
            m.currentGameState = AI_THINKING;
            m.aiTurnPending = false;
            if (m_ai) m_ai->AIMakeDecision();
            return;
        }

        if (m.aiTurnPending) {
            if (m.currentGameState == BALL_IN_HAND_P2 || m.currentGameState == BALL_IN_HAND_P1) {
                if (m_ai) m_ai->AIPlaceCueBall();
                m.currentGameState = AI_THINKING;
                m.aiTurnPending = false;
                if (m_ai) m_ai->AIMakeDecision();
            }
            else if (m.isOpeningBreakShot && m.currentGameState == PRE_BREAK_PLACEMENT) {
                if (m_ai) m_ai->AIBreakShot();
            }
            else if (m.currentGameState == PLAYER2_TURN || m.currentGameState == PLAYER1_TURN || m.currentGameState == BREAKING) {
                m.currentGameState = AI_THINKING;
                m.aiTurnPending = false;
                if (m_ai) m_ai->AIMakeDecision();
            }
            return;
        }
    }
}

// Fast-forward the current shot with sounds muted, then score it (was SkipCurrentShot()).
void GameController::SkipCurrentShot() {
    if (model.currentGameState != SHOT_IN_PROGRESS) return;
    bool wasMuted = model.g_soundEffectsMuted;
    model.g_soundEffectsMuted = true;
    for (int i = 0; i < 5000 && model.AreBallsMoving(); ++i) {
        physics.UpdatePhysics();
        physics.CheckCollisions();
        physics.CheckPockets();
    }
    model.g_soundEffectsMuted = wasMuted;
    rules.ProcessShotResults();
}

} // namespace pool
