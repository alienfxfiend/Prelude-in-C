// =============================================================================
//  HudRenderer.cpp - ported from your V76 drawing code (DrawUI, DrawPowerMeter, DrawSpinIndicator, DrawSpinPopup, DrawPocketedBallsIndicator, DrawBallInHandIndicator, DrawPocketSelectionIndicator).
//  Function bodies are the original text; only Direct2D types/calls were renamed onto the gx adapter (Canvas.h).
// =============================================================================
#include "Renderers.h"
#include "RenderUtil.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace render {
using namespace pool;
using std::clamp;

void HudRenderer::DrawUI(gx::Canvas* pRT) {
    if (!pTextFormat || !pLargeTextFormat) return;

    gx::SolidBrush* pBrush = nullptr;
    pRT->CreateSolidColorBrush(UI_TEXT_COLOR, &pBrush);
    if (!pBrush) return;

    // --- Player Info Area (Top Left/Right) --- 
        // [+] FIX: Decoupled uiTop from TABLE_TOP. Hardcoding to 15.0f keeps the HUD 
    // locked safely at the top of the window while the table moves down!
    float uiTop = 15.0f;
    //float uiTop = TABLE_TOP - 95.0f;
    float uiHeight = 70.0f;
    float bayWidth = 280.0f; // [+] FIX: Widened slightly to give stats text ample breathing room
    float p1Left = TABLE_LEFT + 10.0f;
    float p2Left = TABLE_RIGHT - bayWidth - 10.0f;

    /* // --- Player Info Area (Top Left/Right) --- 
    float uiTop = TABLE_TOP - 95.0f;
    float uiHeight = 70.0f;
    float bayWidth = 260.0f;
    float p1Left = TABLE_LEFT + 10.0f;
    float p2Left = TABLE_RIGHT - bayWidth - 10.0f;*/

    gfx::Rect p1Rect = gx::RectF(p1Left, uiTop, p1Left + bayWidth, uiTop + uiHeight);
    gfx::Rect p2Rect = gx::RectF(p2Left, uiTop, p2Left + bayWidth, uiTop + uiHeight);

    // [+] NEW: Reusable Lambda for rendering Glitzy 3D Inset HUD Bays with Avatars and Outer Glow
    // [+] FIX: Removed "isActive" dependency — both slots now ALWAYS glow with their brilliant neon colors!
    auto DrawProHudBay = [&](gfx::Rect rect, gfx::Color glowColor, int spriteIndex, const std::wstring& nameText, const std::wstring& subText, PlayerInfo* pInfo) {

        // 1. Neon Outer Glow (Always ON)
        gx::SolidBrush* pGlow = nullptr;
        pRT->CreateSolidColorBrush(glowColor, &pGlow);
        if (pGlow) {
            for (float i = 1.0f; i <= 7.0f; i += 1.0f) {
                pGlow->SetOpacity(0.6f / i);
                gx::RoundedRectData rRect = gx::RoundedRect(
                    gx::RectF(rect.left - i, rect.top - i, rect.right + i, rect.bottom + i), 12.0f, 12.0f);
                pRT->DrawRoundedRectangle(&rRect, pGlow, 2.0f);
            }
            gx::SafeRelease(&pGlow);
        }

        // 2. Translucency Darkened Gray Effect (Bay Base)
        gx::SolidBrush* pBayBg = nullptr;
        pRT->CreateSolidColorBrush(gx::ColorF(0.05f, 0.06f, 0.08f, 0.85f), &pBayBg);
        if (pBayBg) {
            pRT->FillRoundedRectangle(gx::RoundedRect(rect, 8.0f, 8.0f), pBayBg);
            gx::SafeRelease(&pBayBg);
        }

        // 3. 3D Inset Bevel Look
        gx::SolidBrush* pDarkShadow = nullptr;
        gx::SolidBrush* pLightHighlight = nullptr;
        pRT->CreateSolidColorBrush(gx::ColorF(0.01f, 0.01f, 0.01f, 0.9f), &pDarkShadow);
        pRT->CreateSolidColorBrush(gx::ColorF(0.4f, 0.45f, 0.5f, 0.6f), &pLightHighlight);
        if (pDarkShadow && pLightHighlight) {
            pRT->DrawLine(gx::Point2F(rect.left + 8, rect.top + 1), gx::Point2F(rect.right - 8, rect.top + 1), pDarkShadow, 2.0f);
            pRT->DrawLine(gx::Point2F(rect.left + 1, rect.top + 8), gx::Point2F(rect.left + 1, rect.bottom - 8), pDarkShadow, 2.0f);
            pRT->DrawLine(gx::Point2F(rect.left + 8, rect.bottom - 1), gx::Point2F(rect.right - 8, rect.bottom - 1), pLightHighlight, 2.0f);
            pRT->DrawLine(gx::Point2F(rect.right - 1, rect.top + 8), gx::Point2F(rect.right - 1, rect.bottom - 8), pLightHighlight, 2.0f);
            gx::SafeRelease(&pDarkShadow);
            gx::SafeRelease(&pLightHighlight);
        }

        // 4. Avatar (Full color, accurately sized 42x34, centered vertically)
        float avatarW = 42.0f;
        float avatarH = 34.0f;
        gfx::Rect avatarRect = gx::RectF(rect.left + 12.0f, rect.top + (uiHeight - avatarH) / 2.0f,
            rect.left + 12.0f + avatarW, rect.top + (uiHeight + avatarH) / 2.0f);

        gx::SolidBrush* pAvatarBg = nullptr;
        pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 0.0f, 0.0f, 1.0f), &pAvatarBg);
        if (pAvatarBg) {
            pRT->FillRectangle(&avatarRect, pAvatarBg);
            gx::SafeRelease(&pAvatarBg);
        }

        if (spriteIndex >= 0 && spriteIndex < 24 && g_pSpriteBitmaps[spriteIndex]) {
            pRT->DrawBitmap(g_pSpriteBitmaps[spriteIndex], avatarRect);
        }

        gx::SolidBrush* pAvatarBorder = nullptr;
        pRT->CreateSolidColorBrush(glowColor, &pAvatarBorder); // Always glowing
        if (pAvatarBorder) {
            pRT->DrawRectangle(&avatarRect, pAvatarBorder, 2.0f);
            gx::SafeRelease(&pAvatarBorder);
        }

        // 5. Crisp Text Rendering (Fixed Clipping & Overlap)
        gx::ParagraphAlignmentE oldParaBold = pTextFormatBold ? pTextFormatBold->GetParagraphAlignment() : gx::PARAGRAPH_ALIGNMENT_CENTER;
        gx::ParagraphAlignmentE oldPara = pTextFormat ? pTextFormat->GetParagraphAlignment() : gx::PARAGRAPH_ALIGNMENT_CENTER;

        if (pTextFormatBold) pTextFormatBold->SetParagraphAlignment(gx::PARAGRAPH_ALIGNMENT_NEAR);
        if (pTextFormat) pTextFormat->SetParagraphAlignment(gx::PARAGRAPH_ALIGNMENT_NEAR);

        // Top half for the Player Name
        gfx::Rect textRect = gx::RectF(avatarRect.right + 12.0f, rect.top + 13.0f, rect.right - 35.0f, rect.top + 33.0f);
        gx::SolidBrush* pTextBrush = nullptr;
        pRT->CreateSolidColorBrush(gx::ColorF(1.0f, 1.0f, 1.0f, 1.0f), &pTextBrush);

        if (pTextBrush && pTextFormatBold) {
            pTextFormatBold->SetTextAlignment(gx::TEXT_ALIGNMENT_LEADING);
            pRT->DrawTextW(nameText.c_str(), (uint32_t)nameText.length(), pTextFormatBold, &textRect, pTextBrush);

            // Bottom half for the Info Stats (Solids, Score, etc.)
            gfx::Rect subTextRect = gx::RectF(avatarRect.right + 12.0f, rect.top + 35.0f, rect.right - 5.0f, rect.bottom);
            gx::SolidBrush* pSubTextBrush = nullptr;
            pRT->CreateSolidColorBrush(glowColor, &pSubTextBrush); // Always glowing

            if (pSubTextBrush && pTextFormat) {
                pTextFormat->SetTextAlignment(gx::TEXT_ALIGNMENT_LEADING);
                pRT->DrawTextW(subText.c_str(), (uint32_t)subText.length(), pTextFormat, &subTextRect, pSubTextBrush);
                gx::SafeRelease(&pSubTextBrush);
            }
            gx::SafeRelease(&pTextBrush);
        }

        // Restore global paragraph alignments so we don't break rendering elsewhere
        if (pTextFormatBold) pTextFormatBold->SetParagraphAlignment(oldParaBold);
        if (pTextFormat) pTextFormat->SetParagraphAlignment(oldPara);

        // 6. Draw 8-Ball Group Indicator Ball inside the bay (if applicable)
        if (pInfo && currentGameType == GameType::EIGHT_BALL_MODE && pInfo->assignedType != BallType::NONE) {
            gfx::Vec2 ballCenter = gx::Point2F(rect.right - 25.0f, rect.top + uiHeight / 2.0f);
            float r = 12.0f;
            gx::EllipseData ball = gx::Ellipse(ballCenter, r, r);

            if (pInfo->assignedType != BallType::NONE && pInfo->ballsPocketedCount >= 7) { // On 8-ball
                gx::SolidBrush* p8Brush = nullptr;
                pRT->CreateSolidColorBrush(EIGHT_BALL_COLOR, &p8Brush);
                if (p8Brush) { pRT->FillEllipse(&ball, p8Brush); gx::SafeRelease(&p8Brush); }

                gx::SolidBrush* pWhite = nullptr;
                pRT->CreateSolidColorBrush(gx::ColorF(1.0f, 1.0f, 1.0f), &pWhite);
                if (pWhite && pBallNumFormat) {
                    gx::EllipseData decal = gx::Ellipse(ballCenter, r * 0.7f, r * 0.7f);
                    pRT->FillEllipse(&decal, pWhite);
                    gx::SolidBrush* pBlack = nullptr;
                    pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 0.0f, 0.0f), &pBlack);
                    if (pBlack) {
                        gfx::Rect numR = { ballCenter.x - r, ballCenter.y - r, ballCenter.x + r, ballCenter.y + r };
                        pRT->DrawTextW(L"8", 1, pBallNumFormat, &numR, pBlack);
                        gx::SafeRelease(&pBlack);
                    }
                    gx::SafeRelease(&pWhite);
                }
            }
            else {
                gfx::Color c = (pInfo->assignedType == BallType::SOLID) ? gx::ColorF(1.0f, 0.85f, 0.0f) : gx::ColorF(0.9f, 0.1f, 0.1f);
                gx::SolidBrush* pBallCol = nullptr;
                pRT->CreateSolidColorBrush(c, &pBallCol);
                if (pBallCol) {
                    pRT->FillEllipse(&ball, pBallCol);
                    if (pInfo->assignedType == BallType::STRIPE) {
                        gx::SolidBrush* pWhite = nullptr;
                        pRT->CreateSolidColorBrush(gx::ColorF(1.0f, 1.0f, 1.0f), &pWhite);
                        if (pWhite) {
                            pRT->FillRectangle(gx::RectF(ballCenter.x - r, ballCenter.y - 3.5f, ballCenter.x + r, ballCenter.y + 3.5f), pWhite);
                            gx::SafeRelease(&pWhite);
                        }
                    }
                    gx::SafeRelease(&pBallCol);
                }
            }
            gx::SolidBrush* pBlackBorder = nullptr;
            pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 0.0f, 0.0f), &pBlackBorder);
            if (pBlackBorder) { pRT->DrawEllipse(&ball, pBlackBorder, 1.5f); gx::SafeRelease(&pBlackBorder); }
        }
    };

    if (g_isPracticeMode) {
        // Draw centered HUD for Practice Mode
        std::wostringstream oss;

        if (currentGameType == GameType::STRAIGHT_POOL) {
            oss << L"Free Play | Score: " << player1StraightPoolScore;
        }
        else {
            oss << L"Practice Mode (Free Play)";
        }

        float cx = TABLE_LEFT + TABLE_WIDTH / 2.0f;
        gfx::Rect practiceRect = gx::RectF(cx - bayWidth / 2.0f, uiTop, cx + bayWidth / 2.0f, uiTop + uiHeight);

        DrawProHudBay(practiceRect, gx::ColorF(0.0f, 1.0f, 1.0f, 1.0f), g_p1SpriteIndex, player1Info.name, oss.str(), nullptr);
    }
    else {
        // P1 string build
        std::wostringstream oss1;
        if (currentGameType == GameType::EIGHT_BALL_MODE) {
            if (player1Info.assignedType != BallType::NONE) {
                if (IsPlayerOnEightBall(1)) oss1 << L"ON 8-BALL";
                else oss1 << ((player1Info.assignedType == BallType::SOLID) ? L"Solids" : L"Stripes") << L" [" << player1Info.ballsPocketedCount << L"/7]";
            }
            else oss1 << L"(Open Table)";
        }
        else if (currentGameType == GameType::NINE_BALL) {
            oss1 << L"Target: " << lowestBallOnTable << L"-Ball";
            if (player1ConsecutiveFouls > 0) oss1 << L" (Fouls: " << player1ConsecutiveFouls << ")";
            if (isPushOutAvailable && currentPlayer == 1) oss1 << L" (Push-Out)";
        }
        else {
            oss1 << L"Score: " << player1StraightPoolScore << L" / " << targetScoreStraightPool;
        }

        // P2 string build
        std::wostringstream oss2;
        if (currentGameType == GameType::EIGHT_BALL_MODE) {
            if (player2Info.assignedType != BallType::NONE) {
                if (IsPlayerOnEightBall(2)) oss2 << L"ON 8-BALL";
                else oss2 << ((player2Info.assignedType == BallType::SOLID) ? L"Solids" : L"Stripes") << L" [" << player2Info.ballsPocketedCount << L"/7]";
            }
            else oss2 << L"(Open Table)";
        }
        else if (currentGameType == GameType::NINE_BALL) {
            oss2 << L"Target: " << lowestBallOnTable << L"-Ball";
            if (player2ConsecutiveFouls > 0) oss2 << L" (Fouls: " << player2ConsecutiveFouls << ")";
            if (isPushOutAvailable && currentPlayer == 2) oss2 << L" (Push-Out)";
        }
        else {
            oss2 << L"Score: " << player2StraightPoolScore << L" / " << targetScoreStraightPool;
        }

        // Draw Player 1 HUD Bay (Always Neon Cyan Glow)
        DrawProHudBay(p1Rect, gx::ColorF(0.0f, 0.8f, 1.0f, 1.0f), g_p1SpriteIndex, player1Info.name, oss1.str(), &player1Info);

        // Draw Player 2 HUD Bay (Always Neon Magenta Glow)
        DrawProHudBay(p2Rect, gx::ColorF(1.0f, 0.0f, 0.6f, 1.0f), g_p2SpriteIndex, player2Info.name, oss2.str(), &player2Info);

        // --- Current Turn Arrow (Blue, Bigger, Beside Current Player's Name) ---
        gx::SolidBrush* pArrowBrush = nullptr;
        pRT->CreateSolidColorBrush(TURN_ARROW_COLOR, &pArrowBrush);

        if (pArrowBrush && currentGameState != GAME_OVER && currentGameState != SHOT_IN_PROGRESS) {
            float arrowSizeBase = 32.0f;
            float arrowCenterY = p1Rect.top + uiHeight / 2.0f;
            float arrowTipX, arrowBackX;

            gfx::Rect playerBox = (currentPlayer == 1) ? p1Rect : p2Rect;

            // [+] FIX: Arrow dynamically points right and sits exactly to the left of the active player's box.
            // X-Offset (-45.0f) ensures it sits snugly beside the bay without clipping off the screen edge!
            arrowBackX = playerBox.left - 45.0f;
            arrowTipX = arrowBackX + arrowSizeBase * 0.75f;

            float notchDepth = 12.0f;
            float notchWidth = 10.0f;

            float cx = arrowBackX;
            float cy = arrowCenterY;

            gfx::Vec2 tip = gx::Point2F(arrowTipX, cy);
            gfx::Vec2 baseTop = gx::Point2F(cx, cy - arrowSizeBase / 2.0f);
            gfx::Vec2 baseBot = gx::Point2F(cx, cy + arrowSizeBase / 2.0f);

            gfx::Vec2 r1 = gx::Point2F(cx - notchDepth, cy - notchWidth / 2.0f);
            gfx::Vec2 r2 = gx::Point2F(cx, cy - notchWidth / 2.0f);
            gfx::Vec2 r3 = gx::Point2F(cx, cy + notchWidth / 2.0f);
            gfx::Vec2 r4 = gx::Point2F(cx - notchDepth, cy + notchWidth / 2.0f);

            gx::PathGeometry* pPath = nullptr;
            if (gx::Succeeded(pFactory->CreatePathGeometry(&pPath))) {
                gx::GeometrySink* pSink = nullptr;
                if (gx::Succeeded(pPath->Open(&pSink))) {
                    pSink->BeginFigure(tip, gx::FIGURE_BEGIN_FILLED);
                    pSink->AddLine(baseTop);
                    pSink->AddLine(r2);
                    pSink->AddLine(r1);
                    pSink->AddLine(r4);
                    pSink->AddLine(r3);
                    pSink->AddLine(baseBot);
                    pSink->EndFigure(gx::FIGURE_END_CLOSED);
                    pSink->Close();
                    gx::SafeRelease(&pSink);
                    pRT->FillGeometry(pPath, pArrowBrush);
                }
                gx::SafeRelease(&pPath);
            }
            gx::SafeRelease(&pArrowBrush);
        }
    } // --- End else (not practice mode) ---

    /* // --- Player Info Area (Top Left/Right) --- 
    float uiTop = TABLE_TOP - 80;
    float uiHeight = 60;
    // [+] FIX: Shift the name rectangles inwards by 50 pixels to make room for Sprites and Arrows
    float p1Left = TABLE_LEFT + 50.0f;
    float p1Width = 150;
    float p2Left = TABLE_RIGHT - p1Width - 50.0f;
    gfx::Rect p1Rect = gx::RectF(p1Left, uiTop, p1Left + p1Width, uiTop + uiHeight);
    gfx::Rect p2Rect = gx::RectF(p2Left, uiTop, p2Left + p1Width, uiTop + uiHeight);

    if (g_isPracticeMode) {
        // Draw simplified UI for Practice Mode
        std::wostringstream oss;
        oss << L"Practice Mode (Free Play)";
        if (currentGameType == GameType::STRAIGHT_POOL) {
            oss << L"\nScore: " << player1StraightPoolScore;
        }
        gfx::Rect practiceRect = gx::RectF(TABLE_LEFT, uiTop, TABLE_RIGHT, uiTop + uiHeight);

        // [+] FIX: Center alignment correction for Practice Mode Sprite
        if (g_p1SpriteIndex >= 0 && g_p1SpriteIndex < 24 && g_pSpriteBitmaps[g_p1SpriteIndex]) {
            float cx = TABLE_LEFT + TABLE_WIDTH / 2.0f;
            // [+] FIX: Nudged further left (-180.0f) to prevent overlap with the text
            gfx::Rect sRect = gx::RectF(cx - 180.0f, uiTop + 10.0f, cx - 180.0f + 42.0f, uiTop + 44.0f);
            pRT->DrawBitmap(g_pSpriteBitmaps[g_p1SpriteIndex], sRect);
        }

        gx::TextFormatObj* pFormat = pTextFormatBold ? pTextFormatBold : pTextFormat;
        gx::TextAlignmentE oldAlign = pFormat->GetTextAlignment();
        gx::ParagraphAlignmentE oldParaAlign = pFormat->GetParagraphAlignment();

        pFormat->SetTextAlignment(gx::TEXT_ALIGNMENT_CENTER);
        pFormat->SetParagraphAlignment(gx::PARAGRAPH_ALIGNMENT_CENTER);

        pRT->DrawText(oss.str().c_str(), (uint32_t)oss.str().length(), pFormat, &practiceRect, pBrush);

        pFormat->SetTextAlignment(oldAlign);
        pFormat->SetParagraphAlignment(oldParaAlign);
    }
    else {
        // [+] FIX: Position Sprites precisely between the Turn Arrow and the Player Names
        if (g_p1SpriteIndex >= 0 && g_p1SpriteIndex < 24 && g_pSpriteBitmaps[g_p1SpriteIndex]) {
            gfx::Rect sRect1 = gx::RectF(p1Rect.left - 48.0f, p1Rect.top + 10.0f, p1Rect.left - 6.0f, p1Rect.top + 44.0f);
            pRT->DrawBitmap(g_pSpriteBitmaps[g_p1SpriteIndex], sRect1);
        }

        if (g_p2SpriteIndex >= 0 && g_p2SpriteIndex < 24 && g_pSpriteBitmaps[g_p2SpriteIndex]) {
            gfx::Rect sRect2 = gx::RectF(p2Rect.right + 6.0f, p2Rect.top + 10.0f, p2Rect.right + 48.0f, p2Rect.top + 44.0f);
            pRT->DrawBitmap(g_pSpriteBitmaps[g_p2SpriteIndex], sRect2);
        }

        // Player 1 Info Text 
        std::wostringstream oss1;
        oss1 << player1Info.name.c_str();
        if (currentGameType == GameType::EIGHT_BALL_MODE) {
            if (player1Info.assignedType != BallType::NONE) {
                if (IsPlayerOnEightBall(1)) oss1 << L"\nON 8-BALL";
                else oss1 << L"\n" << ((player1Info.assignedType == BallType::SOLID) ? L"Solids" : L"Stripes") << L" [" << player1Info.ballsPocketedCount << L"/7]";
            }
            else oss1 << L"\n(Open Table)";
        }
        else if (currentGameType == GameType::NINE_BALL) {
            oss1 << L"\nTarget: " << lowestBallOnTable << L"-Ball";
            if (player1ConsecutiveFouls > 0) {
                oss1 << L" (Fouls: " << player1ConsecutiveFouls << ")";
            }
            if (isPushOutAvailable && currentPlayer == 1) {
                oss1 << L"\n(Push-Out Available)";
            }
        }
        else {
            oss1 << L"\nScore: " << player1StraightPoolScore << L" / " << targetScoreStraightPool;
        }
        gx::TextFormatObj* pFormatP1 = (currentPlayer == 1 && currentGameState != GAME_OVER) ? pTextFormatBold : pTextFormat;
        pRT->DrawText(oss1.str().c_str(), (uint32_t)oss1.str().length(), pFormatP1, &p1Rect, pBrush);

        // Draw Player Side Ball Indicators (Only for 8-Ball)
        if (currentGameType == GameType::EIGHT_BALL_MODE) {
            if (player1Info.assignedType != BallType::NONE)
            {
                gfx::Vec2 ballCenter = gx::Point2F(p1Rect.right + 15.0f, p1Rect.top + uiHeight / 2.0f);
                float radius = 10.0f;
                gx::EllipseData ball = gx::Ellipse(ballCenter, radius, radius);

                if (IsPlayerOnEightBall(1))
                {
                    gx::SolidBrush* p8BallBrush = nullptr;
                    pRT->CreateSolidColorBrush(EIGHT_BALL_COLOR, &p8BallBrush);
                    if (p8BallBrush) pRT->FillEllipse(&ball, p8BallBrush);
                    gx::SafeRelease(&p8BallBrush);

                    gx::SolidBrush* pNumWhite = nullptr, * pNumBlack = nullptr;
                    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::White), &pNumWhite);
                    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black), &pNumBlack);
                    if (pBallNumFormat && pNumWhite && pNumBlack)
                    {
                        const float decalR = radius * 0.7f;
                        gx::EllipseData decal = gx::Ellipse(ballCenter, decalR, decalR);
                        pRT->FillEllipse(&decal, pNumWhite);
                        pRT->DrawEllipse(&decal, pNumBlack, 0.8f);
                        wchar_t numText[] = L"8";
                        gfx::Rect layout = { ballCenter.x - decalR, ballCenter.y - decalR, ballCenter.x + decalR, ballCenter.y + decalR };
                        pRT->DrawText(numText, (uint32_t)wcslen(numText), pBallNumFormat, &layout, pNumBlack);
                    }
                    gx::SafeRelease(&pNumWhite);
                    gx::SafeRelease(&pNumBlack);
                }
                else
                {
                    gx::SolidBrush* pBallBrush = nullptr;
                    gfx::Color ballColor = (player1Info.assignedType == BallType::SOLID) ?
                        gx::ColorF(1.0f, 1.0f, 0.0f) : gx::ColorF(1.0f, 0.0f, 0.0f);
                    pRT->CreateSolidColorBrush(ballColor, &pBallBrush);
                    if (pBallBrush)
                    {
                        pRT->FillEllipse(&ball, pBallBrush);
                        gx::SafeRelease(&pBallBrush);
                        if (player1Info.assignedType == BallType::STRIPE)
                        {
                            gx::SolidBrush* pStripeBrush = nullptr;
                            pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::White), &pStripeBrush);
                            if (pStripeBrush)
                            {
                                gfx::Rect stripeRect = { ballCenter.x - radius, ballCenter.y - 3.0f, ballCenter.x + radius, ballCenter.y + 3.0f };
                                pRT->FillRectangle(&stripeRect, pStripeBrush);
                                gx::SafeRelease(&pStripeBrush);
                            }
                        }
                    }
                }
                gx::SolidBrush* pBorderBrush = nullptr;
                pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black), &pBorderBrush);
                if (pBorderBrush) pRT->DrawEllipse(&ball, pBorderBrush, 1.5f);
                gx::SafeRelease(&pBorderBrush);
            }
        }

        // Player 2 Info Text 
        std::wostringstream oss2;
        oss2 << player2Info.name.c_str();
        if (currentGameType == GameType::EIGHT_BALL_MODE) {
            if (player2Info.assignedType != BallType::NONE) {
                if (IsPlayerOnEightBall(2)) oss2 << L"\nON 8-BALL";
                else oss2 << L"\n" << ((player2Info.assignedType == BallType::SOLID) ? L"Solids" : L"Stripes") << L"[" << player2Info.ballsPocketedCount << L"/7]";
            }
            else oss2 << L"\n(Open Table)";
        }
        else if (currentGameType == GameType::NINE_BALL) {
            oss2 << L"\nTarget: " << lowestBallOnTable << L"-Ball";
            if (player2ConsecutiveFouls > 0) {
                oss2 << L" (Fouls: " << player2ConsecutiveFouls << ")";
            }
            if (isPushOutAvailable && currentPlayer == 2) {
                oss2 << L"\n(Push-Out Available)";
            }
        }
        else {
            oss2 << L"\nScore: " << player2StraightPoolScore << L" / " << targetScoreStraightPool;
        }
        gx::TextFormatObj* pFormatP2 = (currentPlayer == 2 && currentGameState != GAME_OVER) ? pTextFormatBold : pTextFormat;
        pRT->DrawText(oss2.str().c_str(), (uint32_t)oss2.str().length(), pFormatP2, &p2Rect, pBrush);

        // Draw Player Side Ball Indicators (Only for 8-Ball)
        if (currentGameType == GameType::EIGHT_BALL_MODE) {
            if (player2Info.assignedType != BallType::NONE)
            {
                gfx::Vec2 ballCenter = gx::Point2F(p2Rect.left - 15.0f, p2Rect.top + uiHeight / 2.0f);
                float radius = 10.0f;
                gx::EllipseData ball = gx::Ellipse(ballCenter, radius, radius);

                if (IsPlayerOnEightBall(2))
                {
                    gx::SolidBrush* p8BallBrush = nullptr;
                    pRT->CreateSolidColorBrush(EIGHT_BALL_COLOR, &p8BallBrush);
                    if (p8BallBrush) pRT->FillEllipse(&ball, p8BallBrush);
                    gx::SafeRelease(&p8BallBrush);

                    gx::SolidBrush* pNumWhite = nullptr, * pNumBlack = nullptr;
                    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::White), &pNumWhite);
                    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black), &pNumBlack);
                    if (pBallNumFormat && pNumWhite && pNumBlack)
                    {
                        const float decalR = radius * 0.7f;
                        gx::EllipseData decal = gx::Ellipse(ballCenter, decalR, decalR);
                        pRT->FillEllipse(&decal, pNumWhite);
                        pRT->DrawEllipse(&decal, pNumBlack, 0.8f);
                        wchar_t numText[] = L"8";
                        gfx::Rect layout = { ballCenter.x - decalR, ballCenter.y - decalR, ballCenter.x + decalR, ballCenter.y + decalR };
                        pRT->DrawText(numText, (uint32_t)wcslen(numText), pBallNumFormat, &layout, pNumBlack);
                    }

                    gx::SafeRelease(&pNumWhite);
                    gx::SafeRelease(&pNumBlack);
                }
                else
                {
                    gx::SolidBrush* pBallBrush = nullptr;
                    gfx::Color ballColor = (player2Info.assignedType == BallType::SOLID) ?
                        gx::ColorF(1.0f, 1.0f, 0.0f) : gx::ColorF(1.0f, 0.0f, 0.0f);
                    pRT->CreateSolidColorBrush(ballColor, &pBallBrush);
                    if (pBallBrush)
                    {
                        pRT->FillEllipse(&ball, pBallBrush);
                        gx::SafeRelease(&pBallBrush);
                        if (player2Info.assignedType == BallType::STRIPE)
                        {
                            gx::SolidBrush* pStripeBrush = nullptr;
                            pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::White), &pStripeBrush);
                            if (pStripeBrush)
                            {
                                gfx::Rect stripeRect = { ballCenter.x - radius, ballCenter.y - 3.0f, ballCenter.x + radius, ballCenter.y + 3.0f };
                                pRT->FillRectangle(&stripeRect, pStripeBrush);
                                gx::SafeRelease(&pStripeBrush);
                            }
                        }
                    }
                }

                gx::SolidBrush* pBorderBrush = nullptr;
                pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black), &pBorderBrush);
                if (pBorderBrush) pRT->DrawEllipse(&ball, pBorderBrush, 1.5f);
                gx::SafeRelease(&pBorderBrush);
            }
        }

        // --- Current Turn Arrow (Blue, Bigger, Beside Name) ---
        gx::SolidBrush* pArrowBrush = nullptr;
        pRT->CreateSolidColorBrush(TURN_ARROW_COLOR, &pArrowBrush);

        // [+] FIX: Removed "currentGameState != AI_THINKING" so the arrow stays on the player during AI computation
        if (pArrowBrush && currentGameState != GAME_OVER && currentGameState != SHOT_IN_PROGRESS) {
            float arrowSizeBase = 32.0f;
            float arrowCenterY = p1Rect.top + uiHeight / 2.0f;
            float arrowTipX, arrowBackX;

            gfx::Rect playerBox = (currentPlayer == 1) ? p1Rect : p2Rect;

            // [+] FIX: Push the Arrow out to the far-left extreme so it points to the Sprite.
            // (For both players, the arrow sits on the left side pointing right, mirroring Yahoo Pool's style).
            arrowBackX = playerBox.left - 85.0f;
            arrowTipX = arrowBackX + arrowSizeBase * 0.75f;

            float notchDepth = 12.0f;
            float notchWidth = 10.0f;

            float cx = arrowBackX;
            float cy = arrowCenterY;

            gfx::Vec2 tip = gx::Point2F(arrowTipX, cy);
            gfx::Vec2 baseTop = gx::Point2F(cx, cy - arrowSizeBase / 2.0f);
            gfx::Vec2 baseBot = gx::Point2F(cx, cy + arrowSizeBase / 2.0f);

            gfx::Vec2 r1 = gx::Point2F(cx - notchDepth, cy - notchWidth / 2.0f);
            gfx::Vec2 r2 = gx::Point2F(cx, cy - notchWidth / 2.0f);
            gfx::Vec2 r3 = gx::Point2F(cx, cy + notchWidth / 2.0f);
            gfx::Vec2 r4 = gx::Point2F(cx - notchDepth, cy + notchWidth / 2.0f);

            gx::PathGeometry* pPath = nullptr;
            if (gx::Succeeded(pFactory->CreatePathGeometry(&pPath))) {
                gx::GeometrySink* pSink = nullptr;
                if (gx::Succeeded(pPath->Open(&pSink))) {
                    pSink->BeginFigure(tip, gx::FIGURE_BEGIN_FILLED);
                    pSink->AddLine(baseTop);
                    pSink->AddLine(r2);
                    pSink->AddLine(r1);
                    pSink->AddLine(r4);
                    pSink->AddLine(r3);
                    pSink->AddLine(baseBot);
                    pSink->EndFigure(gx::FIGURE_END_CLOSED);
                    pSink->Close();
                    gx::SafeRelease(&pSink);
                    pRT->FillGeometry(pPath, pArrowBrush);
                }
                gx::SafeRelease(&pPath);
            }
            gx::SafeRelease(&pArrowBrush);
        }
    } // --- End else (not practice mode) --- */

    // --- Foul Text (Large Red, Bottom Center) ---
    // --- Animated HUD Text: FOUL!, SHOOT AGAIN!, COMBO SHOT! ---
    // Disabled completely in Practice Mode.
    if (g_isPracticeMode) {
        foulDisplayCounter = 0;
        shootAgainDisplayCounter = 0;
        comboShotDisplayCounter = 0;
    }
    else {
        auto DrawZoomHudText = [&](const wchar_t* text, uint32_t textLen, const gfx::Color& color, int counter) {
            if (!pLargeTextFormat || counter <= 0 || currentGameState == SHOT_IN_PROGRESS) return;

            float t = (float)(HUD_TEXT_ANIMATION_FRAMES - counter) / (float)HUD_TEXT_ANIMATION_FRAMES;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;

            // Starts small, zooms larger, then shrinks back down.
            float zoomScale = 0.70f + 0.40f * sinf(t * PI);

            float hudWidth = 300.0f;
            float hudHeight = 70.0f;
            float hudLeft = TABLE_LEFT + (TABLE_WIDTH / 2.0f) - (hudWidth / 2.0f);
            // [+] FIX: Moved the HUD text significantly up (hovering over the bottom rail) 
            // so it never clips off the bottom of the window when the table is shifted down.
            float hudTop = pocketedBallsBarRect.top - hudHeight + 55.0f;
            //float hudTop = pocketedBallsBarRect.bottom + 10.0f;
            gfx::Rect hudRect = gx::RectF(hudLeft, hudTop, hudLeft + hudWidth, hudTop + hudHeight);

            gfx::Vec2 zoomCenter = gx::Point2F(
                hudLeft + hudWidth / 2.0f,
                hudTop + hudHeight / 2.0f
            );

            gx::SolidBrush* pHudBrush = nullptr;
            pRT->CreateSolidColorBrush(color, &pHudBrush);
            if (pHudBrush) {
                gfx::Matrix3x2 oldTransform;
                pRT->GetTransform(&oldTransform);

                pRT->SetTransform(
                    gx::Matrix3x2F::Scale(zoomScale, zoomScale, zoomCenter) * oldTransform
                );

                pLargeTextFormat->SetTextAlignment(gx::TEXT_ALIGNMENT_CENTER);
                pLargeTextFormat->SetParagraphAlignment(gx::PARAGRAPH_ALIGNMENT_CENTER);
                pRT->DrawText(text, textLen, pLargeTextFormat, &hudRect, pHudBrush);

                pRT->SetTransform(oldTransform);
                gx::SafeRelease(&pHudBrush);
            }
        };

        // [+] NEW: Priority order — Scratch! > FOUL! > COMBO SHOT! > SHOOT AGAIN!
// "Scratch!" is a more specific type of foul (cue ball pocketed), so
// it takes precedence over the general "FOUL!" text. Both use the same
// red color and large font; only the text content differs.
        if (g_scratchDisplayCounter > 0) {
            DrawZoomHudText(L"Scratch!", 8, FOUL_TEXT_COLOR, g_scratchDisplayCounter);
        }
        else if (foulDisplayCounter > 0) {
            DrawZoomHudText(L"FOUL!", 5, FOUL_TEXT_COLOR, foulDisplayCounter);
        }
        else if (comboShotDisplayCounter > 0) {
            DrawZoomHudText(L"COMBO SHOT!", 11, POCKET_HUD_TEXT_COLOR, comboShotDisplayCounter);
        }
        else if (shootAgainDisplayCounter > 0) {
            DrawZoomHudText(L"SHOOT AGAIN!", 12, POCKET_HUD_TEXT_COLOR, shootAgainDisplayCounter);
        }

        if (foulDisplayCounter > 0) foulDisplayCounter--;
        if (g_scratchDisplayCounter > 0) g_scratchDisplayCounter--;
        if (shootAgainDisplayCounter > 0) shootAgainDisplayCounter--;
        if (comboShotDisplayCounter > 0) comboShotDisplayCounter--;
    }

    // --- Blue Arrow & Prompt for 8?Ball Call ---
    if (currentGameType == GameType::EIGHT_BALL_MODE && !g_isPracticeMode) {

        bool isAITurn = g_isDemoMode || (isPlayer2AI && currentPlayer == 2);
        int currentCalledPocket = (currentPlayer == 1) ? calledPocketP1 : calledPocketP2;

        bool aiCalled = (isAITurn && IsPlayerOnEightBall(currentPlayer) && currentCalledPocket >= 0);
        bool humanChoosingOrCalled = (!isAITurn) &&
            (currentGameState == CHOOSING_POCKET_P1 || currentGameState == CHOOSING_POCKET_P2 ||
                calledPocketP1 >= 0 || calledPocketP2 >= 0);

        if (aiCalled || humanChoosingOrCalled) {
            int idx = -1;
            if (aiCalled) idx = currentCalledPocket;
            else {
                idx = (currentPlayer == 1 ? calledPocketP1 : calledPocketP2);
                if (idx < 0) idx = 2; // Default if choosing
            }

            gx::SolidBrush* pPocketArrowBrush = nullptr;
            pRT->CreateSolidColorBrush(TURN_ARROW_COLOR, &pPocketArrowBrush);
            if (pPocketArrowBrush) {
                auto P = pocketPositions[idx];
                gfx::Vec2 tri[3] = { { P.x - 15.0f, P.y - 40.0f }, { P.x + 15.0f, P.y - 40.0f }, { P.x, P.y - 10.0f } };

                gx::PathGeometry* geom = nullptr;
                pFactory->CreatePathGeometry(&geom);
                gx::GeometrySink* sink = nullptr;
                if (geom && gx::Succeeded(geom->Open(&sink))) {
                    sink->BeginFigure(tri[0], gx::FIGURE_BEGIN_FILLED);
                    sink->AddLines(&tri[1], 2);
                    sink->EndFigure(gx::FIGURE_END_CLOSED);
                    sink->Close();
                    pRT->FillGeometry(geom, pPocketArrowBrush);
                }
                gx::SafeRelease(&sink); gx::SafeRelease(&geom);
                gx::SafeRelease(&pPocketArrowBrush);
            }

            gfx::Rect txt = gx::RectF(TABLE_LEFT, TABLE_BOTTOM + WOODEN_RAIL_THICKNESS + 5.0f, TABLE_RIGHT, TABLE_BOTTOM + WOODEN_RAIL_THICKNESS + 30.0f);
            std::wstring promptText = L"";

            if (aiCalled) promptText = L"AI has called this pocket";
            else if (currentGameState == CHOOSING_POCKET_P1 || currentGameState == CHOOSING_POCKET_P2) promptText = L"Choose pocket for 8-Ball...";
            else if (calledPocketP1 >= 0 || calledPocketP2 >= 0) promptText = L"Pocket called for 8-Ball";

            if (!promptText.empty()) {
                // [+] FIX: Draw the 8-Ball pocket prompt text in bright Neon Cyan instead of Black 
                // so it's perfectly visible against the Cyberpunk animated background.
                gx::SolidBrush* pPromptBrush = nullptr;
                pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 1.0f, 1.0f, 1.0f), &pPromptBrush);
                if (pPromptBrush) {
                    pRT->DrawTextW(promptText.c_str(), (uint32_t)promptText.length(), pTextFormat, &txt, pPromptBrush);
                    gx::SafeRelease(&pPromptBrush);
                }
            }
        }
    }

    // [+] FIX: Show AI Thinking State dynamically on whichever player is currently controlled by AI

            /*gfx::Rect txt = gx::RectF(TABLE_LEFT, TABLE_BOTTOM + WOODEN_RAIL_THICKNESS + 5.0f, TABLE_RIGHT, TABLE_BOTTOM + WOODEN_RAIL_THICKNESS + 30.0f);
            std::wstring promptText = L"";

            if (aiCalled) promptText = L"AI has called this pocket";
            else if (currentGameState == CHOOSING_POCKET_P1 || currentGameState == CHOOSING_POCKET_P2) promptText = L"Choose pocket for 8-Ball...";
            else if (calledPocketP1 >= 0 || calledPocketP2 >= 0) promptText = L"Pocket called for 8-Ball";

            if (!promptText.empty()) {
                pRT->DrawText(promptText.c_str(), (uint32_t)promptText.length(), pTextFormat, &txt, pBrush);
            }
        }
    }

    // [+] FIX: Show AI Thinking State dynamically on whichever player is currently controlled by AI*/
    if (!g_isPracticeMode && currentGameState == AI_THINKING && pTextFormat) {
        gx::SolidBrush* pThinkingBrush = nullptr;
        pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Orange), &pThinkingBrush);
        if (pThinkingBrush) {
            gfx::Rect thinkingRect = (currentPlayer == 1) ? p1Rect : p2Rect;
            thinkingRect.top += 20;
            pTextFormat->SetTextAlignment(gx::TEXT_ALIGNMENT_CENTER);
            pTextFormat->SetParagraphAlignment(gx::PARAGRAPH_ALIGNMENT_CENTER);
            pRT->DrawText(L"Thinking...", 11, pTextFormat, &thinkingRect, pThinkingBrush);
            gx::SafeRelease(&pThinkingBrush);
        }
    }

    gx::SafeRelease(&pBrush);

    if (cheatModeEnabled) {
        gx::SolidBrush* pCheatBrush = nullptr;
        pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Red), &pCheatBrush);
        if (pCheatBrush && pTextFormat) {
            gfx::Rect cheatTextRect = gx::RectF(
                TABLE_LEFT + 10.0f,
                TABLE_TOP + 10.0f,
                TABLE_LEFT + 200.0f,
                TABLE_TOP + 40.0f
            );
            pTextFormat->SetTextAlignment(gx::TEXT_ALIGNMENT_LEADING);
            pTextFormat->SetParagraphAlignment(gx::PARAGRAPH_ALIGNMENT_NEAR);
            pRT->DrawText(L"CHEAT MODE ON", static_cast<uint32_t>(wcslen(L"CHEAT MODE ON")), pTextFormat, &cheatTextRect, pCheatBrush);
        }
        gx::SafeRelease(&pCheatBrush);
    }

    if (g_debugMode) {
        gx::SolidBrush* pDebugBrush = nullptr;
        pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Yellow), &pDebugBrush);
        if (pDebugBrush && pTextFormat) {
            gfx::Rect debugTextRect = gx::RectF(
                TABLE_LEFT + 10.0f,
                TABLE_TOP + 40.0f,
                TABLE_LEFT + 200.0f,
                TABLE_TOP + 70.0f
            );
            // PORT NOTE: the original left the shared text format in whatever alignment an earlier call had set (centred on the
            // first frame, left-aligned afterwards). Made explicit using the steady-state look, so drawing no longer depends on history.
            pTextFormat->SetTextAlignment(gx::TEXT_ALIGNMENT_LEADING);
            pTextFormat->SetParagraphAlignment(gx::PARAGRAPH_ALIGNMENT_NEAR);
            pRT->DrawText(L"KIBITZER MODE", 13, pTextFormat, &debugTextRect, pDebugBrush);
        }
        gx::SafeRelease(&pDebugBrush);
    }
}

void HudRenderer::DrawPowerMeter(gx::Canvas* pRT) {
    gx::SolidBrush* pBorderBrush = nullptr;
    gx::SolidBrush* pBackgroundBrush = nullptr;     // [+] NEW: cobalt blue background
    gx::StopCollection* pGradientStops = nullptr;
    gx::LinearBrush* pGradientBrush = nullptr;
    gx::SolidBrush* pNotchBrush = nullptr;
    gx::SolidBrush* pTextBrush = nullptr;
    gx::SolidBrush* pGlowBrush = nullptr;

    // [+] FIX: Changed Power Meter border to match the neutral silver/glassy 
    // look of the Pocketed Balls Indicator slots (White with 35% opacity).
    // This pops beautifully against the dark animated background.
    pRT->CreateSolidColorBrush(gx::ColorF(1.0f, 1.0f, 1.0f, 0.35f), &pBorderBrush);
    if (!pBorderBrush) return;
    pRT->DrawRectangle(&powerMeterRect, pBorderBrush, 2.0f);
/*void DrawPowerMeter(gx::Canvas* pRT) {
    gx::SolidBrush* pBorderBrush = nullptr;
    gx::SolidBrush* pBackgroundBrush = nullptr;     // [+] NEW: cobalt blue background
    gx::StopCollection* pGradientStops = nullptr;
    gx::LinearBrush* pGradientBrush = nullptr;
    gx::SolidBrush* pNotchBrush = nullptr;
    gx::SolidBrush* pTextBrush = nullptr;
    gx::SolidBrush* pGlowBrush = nullptr;

    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Gray), &pBorderBrush); //Default=(gx::ColorF(gx::ColorF::Black)
    if (!pBorderBrush) return;
    pRT->DrawRectangle(&powerMeterRect, pBorderBrush, 2.0f);*/
    // [+] NEW: Fill entire meter with semi-transparent dark cobalt blue (#07050d)
    pRT->CreateSolidColorBrush(
        gx::ColorF(7.0f / 255.0f, 5.0f / 255.0f, 13.0f / 255.0f, 0.72f),
        &pBackgroundBrush
    );
    if (pBackgroundBrush) {
        pRT->FillRectangle(&powerMeterRect, pBackgroundBrush);
    }

    gfx::GradientStop gradientStops[4];
    gradientStops[0].position = 0.0f;
    gradientStops[0].color = gx::ColorF(gx::ColorF::Green);
    gradientStops[1].position = 0.45f;
    gradientStops[1].color = gx::ColorF(gx::ColorF::Yellow);
    gradientStops[2].position = 0.7f;
    gradientStops[2].color = gx::ColorF(gx::ColorF::Orange);
    gradientStops[3].position = 1.0f;
    gradientStops[3].color = gx::ColorF(gx::ColorF::Red);

    pRT->CreateGradientStopCollection(gradientStops, 4, &pGradientStops);
    if (pGradientStops) {
        gx::LinearGradientBrushProperties props = {};
        props.startPoint = gx::Point2F(powerMeterRect.left, powerMeterRect.bottom);
        props.endPoint = gx::Point2F(powerMeterRect.left, powerMeterRect.top);
        pRT->CreateLinearGradientBrush(props, pGradientStops, &pGradientBrush);
    }

    // [+] FIX: Correctly identify if the AI is actively visualizing power in Demo Mode
    float fillRatio = 0;
    bool humanIsAimingPower = isAiming && (currentGameState == AIMING || currentGameState == BREAKING);
    bool isAITurn = g_isDemoMode || (isPlayer2AI && currentPlayer == 2);
    bool aiIsVisualizingPower = (isAITurn && currentGameState == AI_THINKING && aiIsDisplayingAim);

    if (humanIsAimingPower || aiIsVisualizingPower) {
        fillRatio = shotPower / MAX_SHOT_POWER;
    }

    float fillHeight = (powerMeterRect.bottom - powerMeterRect.top) * fillRatio;
    gfx::Rect fillRect = gx::RectF(
        powerMeterRect.left,
        powerMeterRect.bottom - fillHeight,
        powerMeterRect.right,
        powerMeterRect.bottom
    );

    if (pGradientBrush) {
        pRT->FillRectangle(&fillRect, pGradientBrush);
    }

    // [+] NEW: Gray segment notches (blocks) dividing the power meter into sections
    {
        gx::SolidBrush* pGraySegmentBrush = nullptr;
        pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::DarkGray/*, 0.55f*/), &pGraySegmentBrush);
        if (pGraySegmentBrush) {
            const int NUM_SEGMENTS = 10;
            const float notchHeight = 2.0f;
            for (int i = 1; i < NUM_SEGMENTS; ++i) {
                float y = powerMeterRect.top + (powerMeterRect.bottom - powerMeterRect.top) * ((float)i / NUM_SEGMENTS);
                gfx::Rect notchRect = gx::RectF(
                    powerMeterRect.left,
                    y - notchHeight / 2.0f,
                    powerMeterRect.right,
                    y + notchHeight / 2.0f
                );
                pRT->FillRectangle(&notchRect, pGraySegmentBrush);
            }
            gx::SafeRelease(&pGraySegmentBrush);
        }
    }

    // [+] FIX: Changed the outer tick marks to match the new glassy silver border.
    // If left black, they would be invisible on the dark Cyberpunk background!
    pRT->CreateSolidColorBrush(gx::ColorF(1.0f, 1.0f, 1.0f, 0.35f), &pNotchBrush);
    if (pNotchBrush) {
        for (int i = 0; i <= 8; ++i) {
            float y = powerMeterRect.top + (powerMeterRect.bottom - powerMeterRect.top) * (i / 8.0f);
            pRT->DrawLine(
                gx::Point2F(powerMeterRect.right + 2.0f, y),
                gx::Point2F(powerMeterRect.right + 8.0f, y),
                pNotchBrush,
                1.5f
            );
        }
    }
            /*gx::SafeRelease(&pGraySegmentBrush);
        }
    }

    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black), &pNotchBrush);
    if (pNotchBrush) {
        for (int i = 0; i <= 8; ++i) {
            float y = powerMeterRect.top + (powerMeterRect.bottom - powerMeterRect.top) * (i / 8.0f);
            pRT->DrawLine(
                gx::Point2F(powerMeterRect.right + 2.0f, y),
                gx::Point2F(powerMeterRect.right + 8.0f, y),
                pNotchBrush,
                1.5f
            );
        }
    }*/

    if (pTextFormat) {
        //Default=(gx::ColorF(gx::ColorF::Black)
        pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 1.0f, 1.0f, 1.0f), &pTextBrush);
        if (pTextBrush) {
            gfx::Rect textRect = gx::RectF(
                powerMeterRect.left - 20.0f,
                powerMeterRect.bottom + 8.0f,
                powerMeterRect.right + 20.0f,
                powerMeterRect.bottom + 38.0f
            );
            pTextFormat->SetTextAlignment(gx::TEXT_ALIGNMENT_CENTER);
            pTextFormat->SetParagraphAlignment(gx::PARAGRAPH_ALIGNMENT_NEAR);
            pRT->DrawText(L"Power", 5, pTextFormat, &textRect, pTextBrush);

            // [+] NEW: Draw the shot-strength percentage text directly below
            // the "Power" label, using the same pTextFormat (16pt Segoe UI,
            // center-aligned) so the two lines share a single visual style.
            // The percentage is derived from the same fillRatio that drives
            // the meter's colored fill, so it stays in perfect sync:
            //   - When the human/AI is actively setting power (fillRatio > 0),
            //     the text shows "NN%" (no space, per the request).
            //   - When no shot is being specified (fillRatio == 0), the text
            //     shows "0%".
            //   - The value is clamped to [0, 100] and rounded to the nearest
            //     integer so we always draw a clean "NN%" string.
            int powerPercent = (int)std::round(fillRatio * 100.0f);
            if (powerPercent < 0)   powerPercent = 0;
            if (powerPercent > 100) powerPercent = 100;

            wchar_t percentText[8];
            std::swprintf(percentText, std::size(percentText), L"%d%%", powerPercent);

            gfx::Rect percentRect = gx::RectF(
                powerMeterRect.left - 20.0f,
                powerMeterRect.bottom + 38.0f,
                powerMeterRect.right + 20.0f,
                powerMeterRect.bottom + 60.0f
            );
            pTextFormat->SetTextAlignment(gx::TEXT_ALIGNMENT_CENTER);
            pTextFormat->SetParagraphAlignment(gx::PARAGRAPH_ALIGNMENT_NEAR);
            pRT->DrawText(
                percentText,
                (uint32_t)wcslen(percentText),
                pTextFormat,
                &percentRect,
                pTextBrush
            );
        }
    }

    static float glowPulse = 0.0f;
    static bool glowIncreasing = true;
    static float glowFadeOut = 0.0f;

    if (shotPower >= MAX_SHOT_POWER * 0.99f) {
        if (glowIncreasing) {
            glowPulse += 0.02f;
            if (glowPulse >= 1.0f) glowIncreasing = false;
        }
        else {
            glowPulse -= 0.02f;
            if (glowPulse <= 0.0f) glowIncreasing = true;
        }
        glowFadeOut = 1.0f;
    }
    else if (glowFadeOut > 0.0f) {
        glowFadeOut -= 0.02f;
        if (glowFadeOut < 0.0f) glowFadeOut = 0.0f;
    }

    if (glowFadeOut > 0.0f) {
        float effectiveOpacity = (0.3f + 0.7f * glowPulse) * glowFadeOut;
        pRT->CreateSolidColorBrush(
            gx::ColorF(gx::ColorF::Red, effectiveOpacity),
            &pGlowBrush
        );
        if (pGlowBrush) {
            float glowCenterX = (powerMeterRect.left + powerMeterRect.right) / 2.0f;
            float glowCenterY = powerMeterRect.top;
            gx::EllipseData glowEllipse = gx::Ellipse(
                gx::Point2F(glowCenterX, glowCenterY - 10.0f),
                12.0f + 3.0f * glowPulse,
                6.0f + 2.0f * glowPulse
            );
            pRT->FillEllipse(&glowEllipse, pGlowBrush);
        }
    }

    gx::SafeRelease(&pBorderBrush);
    gx::SafeRelease(&pBackgroundBrush);    // [+] NEW
    gx::SafeRelease(&pGradientStops);
    gx::SafeRelease(&pGradientBrush);
    gx::SafeRelease(&pNotchBrush);
    gx::SafeRelease(&pTextBrush);
    gx::SafeRelease(&pGlowBrush);
}

void HudRenderer::DrawSpinIndicator(gx::Canvas* pRT) {
    if (!pRT) return;

    gx::StopCollection* pStops = nullptr;
    gx::RadialBrush* pSphereBrush = nullptr;
    gx::SolidBrush* pShadowBrush = nullptr;
    gx::SolidBrush* pRedBrush = nullptr;
    gx::SolidBrush* pCrosshairBrush = nullptr;
    gx::SolidBrush* pDotOutlineBrush = nullptr;
    gx::SolidBrush* pTextBrush = nullptr;

    // 1. Draw a prominent drop shadow under the 3D sphere
    pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 0.0f, 0.0f, 0.4f), &pShadowBrush);
    if (pShadowBrush) {
        gx::EllipseData shadowEllipse = gx::Ellipse(
            gx::Point2F(spinIndicatorCenter.x + 3.0f, spinIndicatorCenter.y + 3.0f),
            spinIndicatorRadius * 1.05f, spinIndicatorRadius * 1.05f);
        pRT->FillEllipse(&shadowEllipse, pShadowBrush);
    }

    // 2. Create the 3D Radial Gradient for the Sphere
    gfx::GradientStop gs[3];
    gs[0].position = 0.0f;  gs[0].color = gx::ColorF(1.0f, 1.0f, 1.0f, 1.0f);   // Bright highlight
    gs[1].position = 0.5f;  gs[1].color = gx::ColorF(0.85f, 0.88f, 0.85f, 1.0f); // Slightly off-white
    gs[2].position = 1.0f;  gs[2].color = gx::ColorF(0.5f, 0.5f, 0.5f, 1.0f);   // Darker grey edge

    if (gx::Succeeded(pRT->CreateGradientStopCollection(gs, 3, &pStops))) {
        gx::RadialGradientBrushProperties props = gx::RadialGradientBrushProperties_(
            gx::Point2F(spinIndicatorCenter.x - spinIndicatorRadius * 0.35f, spinIndicatorCenter.y - spinIndicatorRadius * 0.35f), // Offset highlight for 3D light source
            gx::Point2F(0, 0),
            spinIndicatorRadius * 1.3f, spinIndicatorRadius * 1.3f);
        pRT->CreateRadialGradientBrush(props, pStops, &pSphereBrush);
    }

    // Draw the 3D Sphere
    gx::EllipseData bgEllipse = gx::Ellipse(spinIndicatorCenter, spinIndicatorRadius, spinIndicatorRadius);
    if (pSphereBrush) pRT->FillEllipse(&bgEllipse, pSphereBrush);

    // 3. Draw Subdued Crosshairs
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black, 0.35f), &pCrosshairBrush);
    if (pCrosshairBrush) {
        pRT->DrawLine(
            gx::Point2F(spinIndicatorCenter.x - spinIndicatorRadius + 2.0f, spinIndicatorCenter.y),
            gx::Point2F(spinIndicatorCenter.x + spinIndicatorRadius - 2.0f, spinIndicatorCenter.y),
            pCrosshairBrush, 1.0f);
        pRT->DrawLine(
            gx::Point2F(spinIndicatorCenter.x, spinIndicatorCenter.y - spinIndicatorRadius + 2.0f),
            gx::Point2F(spinIndicatorCenter.x, spinIndicatorCenter.y + spinIndicatorRadius - 2.0f),
            pCrosshairBrush, 1.0f);
    }

    // 4. Draw the actual Spin Dot
    pRT->CreateSolidColorBrush(ENGLISH_DOT_COLOR, &pRedBrush);
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black), &pDotOutlineBrush);
    if (pRedBrush && pDotOutlineBrush) {
        float dotRadius = 4.0f;
        float dotX = spinIndicatorCenter.x + cueSpinX * (spinIndicatorRadius - dotRadius);
        float dotY = spinIndicatorCenter.y + cueSpinY * (spinIndicatorRadius - dotRadius);
        gx::EllipseData dotEllipse = gx::Ellipse(gx::Point2F(dotX, dotY), dotRadius, dotRadius);

        pRT->FillEllipse(&dotEllipse, pRedBrush);
        pRT->DrawEllipse(&dotEllipse, pDotOutlineBrush, 1.0f);
    }

    // 5. Draw "English" Text (Yahoo Clone Style) Default=(gx::ColorF(gx::ColorF::Black)
    // [+] FIX: Changed small English label color from Black to Neon Cyan
    pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 1.0f, 1.0f, 1.0f), &pTextBrush);
    if (pTextBrush && pBallNumFormat) {
        gfx::Rect textRect = gx::RectF(
            spinIndicatorCenter.x - 40.0f,
            spinIndicatorCenter.y + spinIndicatorRadius + 3.0f,
            spinIndicatorCenter.x + 40.0f,
            spinIndicatorCenter.y + spinIndicatorRadius + 20.0f
        );
        pRT->DrawTextW(L"English", 7, pBallNumFormat, &textRect, pTextBrush);
    }

    // Cleanup
    gx::SafeRelease(&pStops);
    gx::SafeRelease(&pSphereBrush);
    gx::SafeRelease(&pShadowBrush);
    gx::SafeRelease(&pRedBrush);
    gx::SafeRelease(&pCrosshairBrush);
    gx::SafeRelease(&pDotOutlineBrush);
    gx::SafeRelease(&pTextBrush);
}

void HudRenderer::DrawSpinPopup(gx::Canvas* pRT) {
    if (!pRT) return;

    // 1. Place the popup at the visual centre of the client window.  Use
    //    GetSize() rather than globals so it works after window resize.
    gx::Size rtSize = pRT->GetSize();
    const float popupRadius = 90.0f;  // ~3x the small indicator's radius
    gfx::Vec2 popupCenter = { rtSize.width / 2.0f, rtSize.height / 2.0f };

    gx::StopCollection* pStops = nullptr;
    gx::RadialBrush* pSphereBrush = nullptr;
    gx::SolidBrush* pShadowBrush = nullptr;
    gx::SolidBrush* pRedBrush = nullptr;
    gx::SolidBrush* pCrosshairBrush = nullptr;
    gx::SolidBrush* pDotOutlineBrush = nullptr;
    gx::SolidBrush* pTextBrush = nullptr;
    gx::SolidBrush* pLabelBgBrush = nullptr;

    // 2. Translucent dimming panel behind the popup so the indicator pops
    //    visually even on busy areas of the table.
    pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 0.0f, 0.0f, 0.35f), &pLabelBgBrush);
    if (pLabelBgBrush) {
        gfx::Rect dimRect = gx::RectF(
            popupCenter.x - popupRadius - 25.0f,
            popupCenter.y - popupRadius - 25.0f,
            popupCenter.x + popupRadius + 25.0f,
            popupCenter.y + popupRadius + 25.0f
        );
        pRT->FillRectangle(&dimRect, pLabelBgBrush);
    }

    // 3. Drop shadow under the 3D sphere.
    pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 0.0f, 0.0f, 0.5f), &pShadowBrush);
    if (pShadowBrush) {
        gx::EllipseData shadowEllipse = gx::Ellipse(
            gx::Point2F(popupCenter.x + 5.0f, popupCenter.y + 5.0f),
            popupRadius * 1.05f, popupRadius * 1.05f);
        pRT->FillEllipse(&shadowEllipse, pShadowBrush);
    }

    // 4. 3D radial-gradient sphere (same gradient stops as the small one).
    gfx::GradientStop gs[3];
    gs[0].position = 0.0f;  gs[0].color = gx::ColorF(1.0f, 1.0f, 1.0f, 1.0f);
    gs[1].position = 0.5f;  gs[1].color = gx::ColorF(0.85f, 0.88f, 0.85f, 1.0f);
    gs[2].position = 1.0f;  gs[2].color = gx::ColorF(0.5f, 0.5f, 0.5f, 1.0f);

    if (gx::Succeeded(pRT->CreateGradientStopCollection(gs, 3, &pStops))) {
        gx::RadialGradientBrushProperties props = gx::RadialGradientBrushProperties_(
            gx::Point2F(popupCenter.x - popupRadius * 0.35f, popupCenter.y - popupRadius * 0.35f),
            gx::Point2F(0, 0),
            popupRadius * 1.3f, popupRadius * 1.3f);
        pRT->CreateRadialGradientBrush(props, pStops, &pSphereBrush);
    }

    gx::EllipseData bgEllipse = gx::Ellipse(popupCenter, popupRadius, popupRadius);
    if (pSphereBrush) pRT->FillEllipse(&bgEllipse, pSphereBrush);

    // 5. Subdued grey crosshairs (scaled up).
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black, 0.35f), &pCrosshairBrush);
    if (pCrosshairBrush) {
        pRT->DrawLine(
            gx::Point2F(popupCenter.x - popupRadius + 4.0f, popupCenter.y),
            gx::Point2F(popupCenter.x + popupRadius - 4.0f, popupCenter.y),
            pCrosshairBrush, 1.5f);
        pRT->DrawLine(
            gx::Point2F(popupCenter.x, popupCenter.y - popupRadius + 4.0f),
            gx::Point2F(popupCenter.x, popupCenter.y + popupRadius - 4.0f),
            pCrosshairBrush, 1.5f);
    }

    // 6. Spin dot — scaled up, driven by the same cueSpinX/cueSpinY the
    //    small indicator uses, so the popup mirrors the small dot in real
    //    time as the user drags.
    pRT->CreateSolidColorBrush(ENGLISH_DOT_COLOR, &pRedBrush);
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black), &pDotOutlineBrush);
    if (pRedBrush && pDotOutlineBrush) {
        float dotRadius = 8.0f;
        float dotX = popupCenter.x + cueSpinX * (popupRadius - dotRadius);
        float dotY = popupCenter.y + cueSpinY * (popupRadius - dotRadius);
        gx::EllipseData dotEllipse = gx::Ellipse(gx::Point2F(dotX, dotY), dotRadius, dotRadius);
        pRT->FillEllipse(&dotEllipse, pRedBrush);
        pRT->DrawEllipse(&dotEllipse, pDotOutlineBrush, 1.5f);
    }

    // 7. "English" label below the popup (bold for readability at this size). Default=(gx::ColorF(gx::ColorF::Black)
    // [+] FIX: Changed large English popup label color from Black to Neon Cyan
    pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 1.0f, 1.0f, 1.0f), &pTextBrush);
    if (pTextBrush && pTextFormatBold) {
        gfx::Rect textRect = gx::RectF(
            popupCenter.x - 100.0f,
            popupCenter.y + popupRadius + 8.0f,
            popupCenter.x + 100.0f,
            popupCenter.y + popupRadius + 36.0f
        );
        pRT->DrawTextW(L"English", 7, pTextFormatBold, &textRect, pTextBrush);
    }

    // Cleanup
    gx::SafeRelease(&pStops);
    gx::SafeRelease(&pSphereBrush);
    gx::SafeRelease(&pShadowBrush);
    gx::SafeRelease(&pRedBrush);
    gx::SafeRelease(&pCrosshairBrush);
    gx::SafeRelease(&pDotOutlineBrush);
    gx::SafeRelease(&pTextBrush);
    gx::SafeRelease(&pLabelBgBrush);
}

void HudRenderer::DrawPocketedBallsIndicator(gx::Canvas* pRT) {
    // --- MOVED DECLARATIONS TO TOP ---
    gx::SolidBrush* pBgBrush = nullptr;
    gx::SolidBrush* pBallBrush = nullptr;
    gx::RoundedRectData roundedRect; // MOVED
    float finalAlpha = 0.8f;       // MOVED & initialized
    // --- END MOVED DECLARATIONS ---


    // Ensure render target is valid before proceeding
    if (!pRT) return;

    gx::HR hr = pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black, 0.8f), &pBgBrush);
    if (gx::Failed(hr)) { gx::SafeRelease(&pBgBrush); return; }

    hr = pRT->CreateSolidColorBrush(gx::ColorF(0, 0, 0), &pBallBrush);
    if (gx::Failed(hr)) {
        gx::SafeRelease(&pBgBrush);
        gx::SafeRelease(&pBallBrush);
        return;
    }

    // --- Use outer scope variables ---
    float baseAlpha = 0.8f;
    float flashBoost = pocketFlashTimer * 0.5f;
    finalAlpha = std::min(1.0f, baseAlpha + flashBoost); // FIXED
    pBgBrush->SetOpacity(finalAlpha); // FIXED

    // [+] FIX: Truly separate the bays by avoiding the underlying full-bar draw.
    bool useTwoBays = (currentGameType == GameType::EIGHT_BALL_MODE);
    gfx::Rect p1BayRect = pocketedBallsBarRect;
    gfx::Rect p2BayRect = pocketedBallsBarRect;
    const float bayGap = 360.0f; // Pixels between the two bays 

    if (useTwoBays) {
        float midX = (pocketedBallsBarRect.left + pocketedBallsBarRect.right) * 0.5f;
        p1BayRect = gx::RectF(
            pocketedBallsBarRect.left,
            pocketedBallsBarRect.top,
            midX - bayGap * 0.5f,
            pocketedBallsBarRect.bottom
        );
        p2BayRect = gx::RectF(
            midX + bayGap * 0.5f,
            pocketedBallsBarRect.top,
            pocketedBallsBarRect.right,
            pocketedBallsBarRect.bottom
        );

        // Draw Player 1 Bay
        gx::RoundedRectData p1Rounded = gx::RoundedRect(p1BayRect, 10.0f, 10.0f);
        pRT->FillRoundedRectangle(&p1Rounded, pBgBrush);

        // Draw Player 2 Bay
        gx::RoundedRectData p2Rounded = gx::RoundedRect(p2BayRect, 10.0f, 10.0f);
        pRT->FillRoundedRectangle(&p2Rounded, pBgBrush);
    }
    else {
        // Draw standard single combined bar for 9-Ball and Straight Pool
        roundedRect = gx::RoundedRect(pocketedBallsBarRect, 10.0f, 10.0f);
        pRT->FillRoundedRectangle(&roundedRect, pBgBrush);
    }

    pBgBrush->SetOpacity(1.0f);
    // --- End background drawing logic ---


    // ... (Calculation of ballDisplayRadius, spacing, padding, center_Y remains the same) ...
    float barHeight = pocketedBallsBarRect.bottom - pocketedBallsBarRect.top;
    float ballDisplayRadius = barHeight * 0.30f;
    float spacing = ballDisplayRadius * 2.2f;
    float padding = spacing * 0.75f;
    float center_Y = pocketedBallsBarRect.top + barHeight / 2.0f;
    // [+] NEW: In 8-Ball two-bay mode, anchor each player's ball-placement
    // origin to their own bay rect. In other modes, use the full bar
    // (the original single-bar behavior).
    float currentX_P1 = (useTwoBays ? p1BayRect.left : pocketedBallsBarRect.left) + padding;
    float currentX_P2 = (useTwoBays ? p2BayRect.right : pocketedBallsBarRect.right) - padding;
    int p1DrawnCount = 0;
    int p2DrawnCount = 0;

    // [+] NEW: Create brushes for 3D Ball Rendering
    gx::SolidBrush* pStripeBrush = nullptr;
    gx::SolidBrush* pBorderBrush = nullptr;
    gx::SolidBrush* pNumWhite = nullptr;
    gx::SolidBrush* pNumBlack = nullptr;
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::White), &pStripeBrush);
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black), &pBorderBrush);
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::White), &pNumWhite);
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black), &pNumBlack);

    // [+] NEW: Lambda to render brilliant 3D spheres instead of flat circles
    auto Draw3DPocketBall = [&](const Ball& b, gfx::Vec2 center, float radius) {
        gx::StopCollection* pStops = nullptr;
        gx::RadialBrush* pRad = nullptr;
        gfx::GradientStop gs[3] = {
            { 0.0f, gx::ColorF(1.0f, 1.0f, 1.0f, 0.95f) },
            { 0.35f, Lighten(b.color) },
            { 1.0f, b.color }
        };
        pRT->CreateGradientStopCollection(gs, 3, &pStops);
        if (pStops) {
            gx::RadialGradientBrushProperties props = gx::RadialGradientBrushProperties_(
                gx::Point2F(center.x - radius * 0.4f, center.y - radius * 0.4f), // Offset highlight
                gx::Point2F(0, 0), radius * 1.3f, radius * 1.3f);
            pRT->CreateRadialGradientBrush(props, pStops, &pRad);
            gx::SafeRelease(&pStops);
        }

        gx::EllipseData body = gx::Ellipse(center, radius, radius);
        if (pRad) pRT->FillEllipse(&body, pRad);
        else { pBallBrush->SetColor(b.color); pRT->FillEllipse(&body, pBallBrush); }

        // Draw Stripes
        if (b.type == BallType::STRIPE && pStripeBrush) {
            gfx::Rect stripe = { center.x - radius, center.y - radius * 0.40f, center.x + radius, center.y + radius * 0.40f };
            pRT->FillRectangle(&stripe, pStripeBrush);
            if (pRad) {
                gx::EllipseData inner = gx::Ellipse(center, radius * 0.60f, radius * 0.60f);
                pRT->FillEllipse(&inner, pRad);
            }
        }

        // Draw Decal & Number
        if (b.id != 0 && pBallNumFormat && pNumWhite && pNumBlack) {
            float decalR = (b.type == BallType::STRIPE) ? radius * 0.40f : radius * 0.45f;
            gx::EllipseData decal = gx::Ellipse(center, decalR, decalR);
            pRT->FillEllipse(&decal, pNumWhite);
            pRT->DrawEllipse(&decal, pNumBlack, 0.8f);

            std::wstring numText = std::to_wstring(b.id);
            gfx::Rect layout = { center.x - decalR, center.y - decalR, center.x + decalR, center.y + decalR };
            pRT->DrawTextW(numText.c_str(), static_cast<uint32_t>(numText.length()), pBallNumFormat, &layout, pNumBlack);
        }

        if (pBorderBrush) pRT->DrawEllipse(&body, pBorderBrush, 1.5f);
        gx::SafeRelease(&pRad);
    };

    // --- FIX: Split logic by game type ---
    if (currentGameType == GameType::EIGHT_BALL_MODE) {
        const int maxBallsToShow = 7;

        // [+] FIX: Center the 7 slots exactly in the middle of each player's bay
        float totalWidth = (maxBallsToShow - 1) * spacing;
        float p1CenterX = (p1BayRect.left + p1BayRect.right) * 0.5f;
        float p2CenterX = (p2BayRect.left + p2BayRect.right) * 0.5f;
        float startX_P1 = p1CenterX - (totalWidth * 0.5f);
        float startX_P2 = p2CenterX + (totalWidth * 0.5f); // P2 draws right-to-left

        // [+] NEW: Draw sophisticated UI ghost placeholders for the 7 balls
        gx::SolidBrush* pPlaceholderOutline = nullptr;
        gx::SolidBrush* pPlaceholderFill = nullptr;
        // Deep recessed pocket fill to make the UI look indented
        pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 0.0f, 0.0f, 0.5f), &pPlaceholderFill);
        pRT->CreateSolidColorBrush(gx::ColorF(1.0f, 1.0f, 1.0f, 0.2f), &pPlaceholderOutline);

        if (pPlaceholderFill && pPlaceholderOutline) {
            // Determine player group colors for the placeholders
            gfx::Color p1Color = gx::ColorF(1.0f, 1.0f, 1.0f, 0.2f); // Default / Open Table
            if (player1Info.assignedType == BallType::SOLID) p1Color = gx::ColorF(gx::ColorF::Goldenrod, 0.5f);
            else if (player1Info.assignedType == BallType::STRIPE) p1Color = gx::ColorF(gx::ColorF::DarkOrchid, 0.5f);

            gfx::Color p2Color = gx::ColorF(1.0f, 1.0f, 1.0f, 0.2f); // Default / Open Table
            if (player2Info.assignedType == BallType::SOLID) p2Color = gx::ColorF(gx::ColorF::Goldenrod, 0.5f);
            else if (player2Info.assignedType == BallType::STRIPE) p2Color = gx::ColorF(gx::ColorF::DarkOrchid, 0.5f);

            for (int i = 0; i < maxBallsToShow; ++i) {
                // Player 1 Placeholder (Left bay)
                gfx::Vec2 p1Center = gx::Point2F(startX_P1 + i * spacing, center_Y);
                gx::EllipseData p1Slot = gx::Ellipse(p1Center, ballDisplayRadius, ballDisplayRadius);
                gx::EllipseData p1Inner = gx::Ellipse(p1Center, ballDisplayRadius * 0.45f, ballDisplayRadius * 0.45f);

                pRT->FillEllipse(&p1Slot, pPlaceholderFill);
                pPlaceholderOutline->SetColor(p1Color);
                pRT->DrawEllipse(&p1Slot, pPlaceholderOutline, 1.5f);  // Outer thin ring
                pRT->DrawEllipse(&p1Inner, pPlaceholderOutline, 0.8f); // Inner HUD ring

                // Player 2 Placeholder (Right bay)
                gfx::Vec2 p2Center = gx::Point2F(startX_P2 - i * spacing, center_Y);
                gx::EllipseData p2Slot = gx::Ellipse(p2Center, ballDisplayRadius, ballDisplayRadius);
                gx::EllipseData p2Inner = gx::Ellipse(p2Center, ballDisplayRadius * 0.45f, ballDisplayRadius * 0.45f);

                pRT->FillEllipse(&p2Slot, pPlaceholderFill);
                pPlaceholderOutline->SetColor(p2Color);
                pRT->DrawEllipse(&p2Slot, pPlaceholderOutline, 1.5f);  // Outer thin ring
                pRT->DrawEllipse(&p2Inner, pPlaceholderOutline, 0.8f); // Inner HUD ring
            }
        }
        gx::SafeRelease(&pPlaceholderOutline);
        gx::SafeRelease(&pPlaceholderFill);

        for (const auto& b : balls) {
            if (b.isPocketed) {
                if (b.id == 0 || b.id == 8) continue;

                bool isPlayer1Ball = (player1Info.assignedType != BallType::NONE && b.type == player1Info.assignedType);
                bool isPlayer2Ball = (player2Info.assignedType != BallType::NONE && b.type == player2Info.assignedType);

                if (isPlayer1Ball && p1DrawnCount < maxBallsToShow) {
                    Draw3DPocketBall(b, gx::Point2F(startX_P1 + p1DrawnCount * spacing, center_Y), ballDisplayRadius);
                    p1DrawnCount++;
                }
                else if (isPlayer2Ball && p2DrawnCount < maxBallsToShow) {
                    Draw3DPocketBall(b, gx::Point2F(startX_P2 - p2DrawnCount * spacing, center_Y), ballDisplayRadius);
                    p2DrawnCount++;
                }
            }
        }
    }
    // --- NEW LOGIC FOR 9-BALL (and Straight Pool)
    else if (currentGameType == GameType::NINE_BALL || currentGameType == GameType::STRAIGHT_POOL) {
        // [+] NEW: Draw sophisticated UI ghost placeholders for 9-Ball and Straight Pool
        int placeholderCount = 0;

        if (currentGameType == GameType::NINE_BALL) {
            placeholderCount = 9; // Exactly 9 for 9-Ball
        }
        else {
            // Calculate max placeholders that fit in the single long panel for Straight Pool
            float barWidth = pocketedBallsBarRect.right - pocketedBallsBarRect.left;
            float availableWidth = barWidth - (padding * 2.0f);
            placeholderCount = 1 + static_cast<int>(availableWidth / spacing);
            // Cap at 15 balls to ensure perfect symmetry (since 14.1 Continuous uses max 15 balls)
            if (placeholderCount > 15) placeholderCount = 15;
        }

        // [+] FIX: Center the slots exactly in the middle of the panel for BOTH modes
        float barCenterX = (pocketedBallsBarRect.left + pocketedBallsBarRect.right) * 0.5f;
        float totalWidth = (placeholderCount - 1) * spacing;
        float startX = barCenterX - (totalWidth * 0.5f);

        gx::SolidBrush* pPlaceholderOutline = nullptr;
        gx::SolidBrush* pPlaceholderFill = nullptr;
        // Deep recessed pocket fill to make the UI look indented
        pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 0.0f, 0.0f, 0.5f), &pPlaceholderFill);
        pRT->CreateSolidColorBrush(gx::ColorF(1.0f, 1.0f, 1.0f, 0.2f), &pPlaceholderOutline); // Neutral silver

        if (pPlaceholderFill && pPlaceholderOutline) {
            for (int i = 0; i < placeholderCount; ++i) {
                gfx::Vec2 slotCenter = gx::Point2F(startX + i * spacing, center_Y);
                gx::EllipseData slot = gx::Ellipse(slotCenter, ballDisplayRadius, ballDisplayRadius);
                gx::EllipseData inner = gx::Ellipse(slotCenter, ballDisplayRadius * 0.45f, ballDisplayRadius * 0.45f);

                pRT->FillEllipse(&slot, pPlaceholderFill);
                pRT->DrawEllipse(&slot, pPlaceholderOutline, 1.5f);  // Outer thin ring
                pRT->DrawEllipse(&inner, pPlaceholderOutline, 0.8f); // Inner HUD ring
            }
        }
        gx::SafeRelease(&pPlaceholderOutline);
        gx::SafeRelease(&pPlaceholderFill);

        const int maxBallsToShow = 15; // Max possible
        int drawnCount = 0;

        // Loop from 1 to 15 to draw them in numerical order
        for (int id = 1; id <= maxBallsToShow; ++id) {
            // For 9-Ball, stop after 9
            if (currentGameType == GameType::NINE_BALL && id > 9) {
                break;
            }

            Ball* b = GetBallById(id);
            if (b && b->isPocketed) {
                Draw3DPocketBall(*b, gx::Point2F(startX + drawnCount * spacing, center_Y), ballDisplayRadius);
                drawnCount++;
            }
        }
    }
    // --- END FIX ---

    gx::SafeRelease(&pStripeBrush);
    gx::SafeRelease(&pBorderBrush);
    gx::SafeRelease(&pNumWhite);
    gx::SafeRelease(&pNumBlack);

    gx::SafeRelease(&pBgBrush);    // FIXED
    gx::SafeRelease(&pBallBrush); // FIXED
}

void HudRenderer::DrawBallInHandIndicator(gx::Canvas* pRT) {
    if (!isDraggingCueBall && (currentGameState != BALL_IN_HAND_P1 && currentGameState != BALL_IN_HAND_P2 && currentGameState != PRE_BREAK_PLACEMENT)) {
        return; // Only show when placing/dragging
    }

    Ball* cueBall = GetCueBall();
    if (!cueBall) return;

    gx::SolidBrush* pGhostBrush = nullptr;
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::White, 0.6f), &pGhostBrush); // Semi-transparent white

    if (pGhostBrush) {
        gfx::Vec2 drawPos;
        if (isDraggingCueBall) {
            drawPos = gx::Point2F((float)ptMouse.x, (float)ptMouse.y);
        }
        else {
            // If not dragging but in placement state, show at current ball pos
            drawPos = gx::Point2F(cueBall->x, cueBall->y);
        }

        // Check if the placement is valid before drawing differently?
        bool behindHeadstring = (currentGameState == PRE_BREAK_PLACEMENT);
        bool isValid = IsValidCueBallPosition(drawPos.x, drawPos.y, behindHeadstring);

        if (!isValid) {
            // Maybe draw red outline if invalid placement?
            pGhostBrush->SetColor(gx::ColorF(gx::ColorF::Red, 0.6f));
        }


        gx::EllipseData ghostEllipse = gx::Ellipse(drawPos, BALL_RADIUS, BALL_RADIUS);
        pRT->FillEllipse(&ghostEllipse, pGhostBrush);
        pRT->DrawEllipse(&ghostEllipse, pGhostBrush, 1.0f); // Outline

        gx::SafeRelease(&pGhostBrush);
    }
}

void HudRenderer::DrawPocketSelectionIndicator(gx::Canvas* pRT) {
    if (g_isPracticeMode) return; // No pocket selection in practice mode
    if (!pFactory) return; // Need factory to create geometry

    int pocketToIndicate = -1;
    if (currentGameState == CHOOSING_POCKET_P1 || (currentPlayer == 1 && IsPlayerOnEightBall(1))) {
        pocketToIndicate = (calledPocketP1 >= 0) ? calledPocketP1 : currentlyHoveredPocket;
    }
    else if (currentGameState == CHOOSING_POCKET_P2 || (currentPlayer == 2 && IsPlayerOnEightBall(2))) {
        pocketToIndicate = (calledPocketP2 >= 0) ? calledPocketP2 : currentlyHoveredPocket;
    }

    if (pocketToIndicate < 0 || pocketToIndicate > 5) {
        return;
    }

    gx::SolidBrush* pArrowBrush = nullptr;
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Yellow, 0.9f), &pArrowBrush);
    if (!pArrowBrush) return;

    // FIXED: Get the correct radius for the indicated pocket
    float currentPocketRadius = (pocketToIndicate == 1 || pocketToIndicate == 4) ? MIDDLE_HOLE_VISUAL_RADIUS : CORNER_HOLE_VISUAL_RADIUS;

    gfx::Vec2 targetPocketCenter = pocketPositions[pocketToIndicate];
    // FIXED: Calculate arrow dimensions based on the correct pocket radius
    float pocketVis = GetPocketVisualRadius(pocketToIndicate);
    float arrowHeadSize = pocketVis * 0.5f;
    float arrowShaftLength = pocketVis * 0.3f;
    float arrowShaftWidth = arrowHeadSize * 0.4f;
    float verticalOffsetFromPocketCenter = pocketVis * 1.6f;

    gfx::Vec2 tip, baseLeft, baseRight, shaftTopLeft, shaftTopRight, shaftBottomLeft, shaftBottomRight;

    // Determine arrow direction based on pocket position (top or bottom row)
    if (targetPocketCenter.y == TABLE_TOP) { // Top row pockets
        tip = gx::Point2F(targetPocketCenter.x, targetPocketCenter.y - verticalOffsetFromPocketCenter - arrowHeadSize);
        baseLeft = gx::Point2F(targetPocketCenter.x - arrowHeadSize / 2.0f, targetPocketCenter.y - verticalOffsetFromPocketCenter);
        baseRight = gx::Point2F(targetPocketCenter.x + arrowHeadSize / 2.0f, targetPocketCenter.y - verticalOffsetFromPocketCenter);
        shaftTopLeft = gx::Point2F(targetPocketCenter.x - arrowShaftWidth / 2.0f, baseLeft.y + arrowShaftLength);
        shaftTopRight = gx::Point2F(targetPocketCenter.x + arrowShaftWidth / 2.0f, baseRight.y + arrowShaftLength);
        shaftBottomLeft = gx::Point2F(targetPocketCenter.x - arrowShaftWidth / 2.0f, baseLeft.y);
        shaftBottomRight = gx::Point2F(targetPocketCenter.x + arrowShaftWidth / 2.0f, baseRight.y);
    }
    else { // Bottom row pockets
        tip = gx::Point2F(targetPocketCenter.x, targetPocketCenter.y + verticalOffsetFromPocketCenter + arrowHeadSize);
        baseLeft = gx::Point2F(targetPocketCenter.x - arrowHeadSize / 2.0f, targetPocketCenter.y + verticalOffsetFromPocketCenter);
        baseRight = gx::Point2F(targetPocketCenter.x + arrowHeadSize / 2.0f, targetPocketCenter.y + verticalOffsetFromPocketCenter);
        shaftTopLeft = gx::Point2F(targetPocketCenter.x - arrowShaftWidth / 2.0f, baseLeft.y);
        shaftTopRight = gx::Point2F(targetPocketCenter.x + arrowShaftWidth / 2.0f, baseRight.y);
        shaftBottomLeft = gx::Point2F(targetPocketCenter.x - arrowShaftWidth / 2.0f, baseLeft.y - arrowShaftLength);
        shaftBottomRight = gx::Point2F(targetPocketCenter.x + arrowShaftWidth / 2.0f, baseRight.y - arrowShaftLength);
    }
    gx::PathGeometry* pPath = nullptr;
    if (gx::Succeeded(pFactory->CreatePathGeometry(&pPath))) {
        gx::GeometrySink* pSink = nullptr;
        if (gx::Succeeded(pPath->Open(&pSink))) {
            pSink->BeginFigure(tip, gx::FIGURE_BEGIN_FILLED);
            pSink->AddLine(baseLeft); pSink->AddLine(shaftBottomLeft); pSink->AddLine(shaftTopLeft);
            pSink->AddLine(shaftTopRight); pSink->AddLine(shaftBottomRight); pSink->AddLine(baseRight);
            pSink->EndFigure(gx::FIGURE_END_CLOSED);
            pSink->Close();
            gx::SafeRelease(&pSink);
            pRT->FillGeometry(pPath, pArrowBrush);
        }
        gx::SafeRelease(&pPath);
    }
    gx::SafeRelease(&pArrowBrush);
}

} // namespace render
