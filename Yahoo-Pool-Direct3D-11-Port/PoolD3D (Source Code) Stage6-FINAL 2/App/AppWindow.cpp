// =============================================================================
//  AppWindow.cpp - PORTED from your V76 source (window/dialog/splash code). Bodies are the original text; the only edits
//  are marked `// PORT:`. Game state names resolve to AppGlobals.h (references into the new objects).
// =============================================================================
#include "AppGlobals.h"
#include "Win32Prelude.h"

namespace app {
using namespace pool;
using gx::ColorF;
using net::NR_NONE; using net::NR_HOST; using net::NR_CLIENT;

void UpdateWindowTitle() {
    if (!hwndMain) return;

    std::wstring windowTitle = L"Midnight Pool 4";

    // --- NEW: Check for Practice Mode first ---
    if (g_isPracticeMode) {
        windowTitle += L" (Practice Mode)";
    }
    else if (g_isDemoMode) {
        windowTitle += L" (Demo Mode)";

        // Optionally add game type to practice mode title
        if (currentGameType == STRAIGHT_POOL) windowTitle += L" - Straight Pool";
        else if (currentGameType == GameType::NINE_BALL) windowTitle += L" - 9-Ball";
        else windowTitle += L" - 8-Ball";
    }
    else {

        // Add Game Mode
        if (currentGameType == STRAIGHT_POOL) windowTitle += L" (Straight Pool)";
        else if (currentGameType == GameType::NINE_BALL) windowTitle += L" (9-Ball)";
        else windowTitle += L" (8-Ball)";

        // Add Player Type
        if (gameMode == HUMAN_VS_HUMAN) {
            windowTitle += L" - Human vs Human";
        }
        else if (gameMode == NETWORK_PLAY) {
            windowTitle += L" - Network: " + player1Info.name +
                L" vs " + player2Info.name;
        }
        else {
            windowTitle += L" - Human vs " + player2Info.name;
        }
    }

    if (g_soundEffectsMuted) windowTitle += L" [Muted]";

    SetWindowText(hwndMain, windowTitle.c_str());
}

// [+] NEW: Dialog Procedure for the About Box

void DebugReturnLastBall() {
    // [+] NEW: Acquire Semaphore to prevent re-entry
    // If lock is already true, return immediately.
    bool expected = false;
    if (!g_debugActionLock.compare_exchange_strong(expected, true)) return;

    // 1. Validation
    if (g_pocketHistory.empty()) {
        g_debugActionLock.store(false); // [+] Release lock before returning
        return;
    }

    // 2. Pop event
    PocketEvent lastEvent = g_pocketHistory.back();
    g_pocketHistory.pop_back();

    Ball* b = GetBallById(lastEvent.ballId);
    if (!b) {
        g_debugActionLock.store(false); // [+] Release lock before returning
        return;
    }

    // 3. Reset State
    b->isPocketed = false;
    b->vx = 0; b->vy = 0;
    b->rotationAngle = 0.0f;

    // 4. Place at Rack Spot
    float targetX = RACK_POS_X;
    float targetY = RACK_POS_Y;

    // Collision loop
    for (int i = 0; i < 100; ++i) {
        bool overlap = false;
        for (const auto& other : balls) {
            if (!other.isPocketed && other.id != b->id) {
                if (GetDistanceSq(targetX, targetY, other.x, other.y) < (BALL_RADIUS * 2.1f) * (BALL_RADIUS * 2.1f)) {
                    overlap = true; break;
                }
            }
        }
        if (!overlap) break;
        targetY += BALL_RADIUS * 2.1f;
        if (targetY > TABLE_BOTTOM - BALL_RADIUS) {
            targetY = TABLE_TOP + BALL_RADIUS + (i * 2.0f);
            targetX -= BALL_RADIUS * 2.1f;
        }
    }
    b->x = targetX;
    b->y = targetY;

    // 5. Restore Global Counters
    ballsOnTableCount = std::min((int)balls.size(), ballsOnTableCount + 1);

    if (currentGameType == GameType::STRAIGHT_POOL) {
        if (lastEvent.playerId == 1) player1StraightPoolScore = std::max(0, player1StraightPoolScore - 1);
        else player2StraightPoolScore = std::max(0, player2StraightPoolScore - 1);
    }
    else if (currentGameType == GameType::EIGHT_BALL_MODE) {
        if (b->id != 0 && b->id != 8) {
            if (lastEvent.playerId == 1 && player1Info.assignedType == b->type)
                player1Info.ballsPocketedCount = std::max(0, player1Info.ballsPocketedCount - 1);
            else if (lastEvent.playerId == 2 && player2Info.assignedType == b->type)
                player2Info.ballsPocketedCount = std::max(0, player2Info.ballsPocketedCount - 1);
        }
        // Reset 8-ball selection state if needed
        bool p1On8 = IsPlayerOnEightBall(1);
        bool p2On8 = IsPlayerOnEightBall(2);
        if (currentGameState == CHOOSING_POCKET_P1 && !p1On8) {
            currentGameState = PLAYER1_TURN;
            calledPocketP1 = -1; pocketCallMessage = L"";
        }
        else if ((currentGameState == CHOOSING_POCKET_P2 || currentGameState == AI_THINKING) && !p2On8 && currentPlayer == 2) {
            currentGameState = PLAYER2_TURN;
            calledPocketP2 = -1; pocketCallMessage = L"";
            aiTurnPending = isPlayer2AI;
        }
    }
    else if (currentGameType == GameType::NINE_BALL) {
        UpdateLowestBall();
    }

    // 6. Cancel Game Over if active
    if (currentGameState == GAME_OVER) {
        gameOverMessage = L"";
        currentPlayer = lastEvent.playerId;
        currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
        if (currentPlayer == 2 && isPlayer2AI) aiTurnPending = true;
    }

    // [+] NEW: Release Semaphore at end of function
    g_debugActionLock.store(false);
}

/*// Place this BEFORE WndProc (or in a header)
void DrawDarkMenuBar(HWND hwnd) {
    MENUBARINFO mbi = { sizeof(mbi) };
    if (!GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi)) return;

    HDC hdc = GetWindowDC(hwnd);
    if (!hdc) return;

    RECT rcWin;
    GetWindowRect(hwnd, &rcWin);

    RECT rcBar = mbi.rcBar;
    OffsetRect(&rcBar, -rcWin.left, -rcWin.top);

    // A. Fill entire menu strip row with black
    HBRUSH hbrBlack = CreateSolidBrush(RGB(23, 29, 37)); //black
    FillRect(hdc, &rcBar, hbrBlack);
    DeleteObject(hbrBlack);

    // B. Draw menu item text (File, Game, Help, etc.)
    HMENU hMenu = GetMenu(hwnd);
    int itemCount = GetMenuItemCount(hMenu);

    HFONT hFont = (HFONT)SendMessage(hwnd, WM_GETFONT, 0, 0);
    if (!hFont) hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    HFONT hOldFont = (HFONT)SelectObject(hdc, hFont);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));

    for (int i = 0; i < itemCount; i++) {
        RECT rcItem;
        if (GetMenuItemRect(hwnd, hMenu, i, &rcItem)) {
            OffsetRect(&rcItem, -rcWin.left, -rcWin.top);
            wchar_t menuText[256];
            if (GetMenuString(hMenu, i, menuText, 256, MF_BYPOSITION)) {
                DrawText(hdc, menuText, -1, &rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
        }
    }

    SelectObject(hdc, hOldFont);
    ReleaseDC(hwnd, hdc);
}*/

// [+] ADD THIS: Dynamic Menu Creation (Bypasses WindowBlinds .rc Hooks)
void CreateAppMenu(HWND hwnd) {
    HMENU hMenuBar = CreateMenu();

    // 1. File Menu
    HMENU hFile = CreatePopupMenu();
    AppendMenu(hFile, MF_STRING, ID_FILE_NEWGAME, L"&New Game\tF2");
    AppendMenu(hFile, MF_SEPARATOR, 0, NULL);
    AppendMenu(hFile, MF_STRING, ID_FILE_EXIT, L"E&xit");
    AppendMenu(hMenuBar, MF_POPUP, (UINT_PTR)hFile, L"&File");

    // 2. Game Menu
    HMENU hGame = CreatePopupMenu();
    AppendMenu(hGame, MF_STRING, ID_GAME_MUTEMUSIC, L"Mute &Music");
    AppendMenu(hGame, MF_STRING, ID_GAME_MUTESOUNDFX, L"Mute &Sound FX");
    AppendMenu(hGame, MF_SEPARATOR, 0, NULL);
    AppendMenu(hGame, MF_STRING, ID_GAME_CHEATMODE, L"&Cheat Mode\tG");
    AppendMenu(hGame, MF_STRING, ID_GAME_DEBUGMODE, L"&Kibitzer Mode\tK");
    AppendMenu(hGame, MF_STRING, ID_GAME_TESTMODE, L"&Test Mode\tT");
    AppendMenu(hGame, MF_STRING, ID_GAME_ENDACTION, L"End &Action\tZ");
    AppendMenu(hGame, MF_STRING, ID_GAME_RETRY, L"&Retry Shot\tR");
    AppendMenu(hGame, MF_STRING, ID_GAME_HINTMOVE, L"&Hint Move\tH");
    AppendMenu(hGame, MF_STRING, ID_GAME_TRACEPATHS, L"Trace &Paths\tP");
    AppendMenu(hGame, MF_STRING, ID_GAME_NINEBALLTRACKING, L"&Nine-Ball Tracking");
    AppendMenu(hGame, MF_STRING, ID_GAME_UNDO_SUNK_BALL, L"&Undo Sunk Ball\tCtrl+Z");
    AppendMenu(hGame, MF_SEPARATOR, 0, NULL);

    // Table Color Sub-Menu
    // Table Color Sub-Menu
    HMENU hTableColor = CreatePopupMenu();
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_INDIGO, L"&Nebula Night");
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_TAN, L"&Desert Royale");
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_TEAL, L"&Lagoon Neon");
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_GREEN, L"&Classic Green");
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_RED, L"&Blood Red");
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_VIOLET, L"Neon &Tokyo");
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_GRAY, L"&Urban Slate");
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_FORESTGREEN, L"Forest &Green");
    AppendMenu(hTableColor, MF_SEPARATOR, 0, NULL);
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_CUSTOM, L"Custo&m...");
    AppendMenu(hGame, MF_POPUP, (UINT_PTR)hTableColor, L"&Table Color");
    /*HMENU hTableColor = CreatePopupMenu();
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_INDIGO, L"&Indigo");
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_TAN, L"&Tan");
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_TEAL, L"&Teal");
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_GREEN, L"&Green");
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_RED, L"&Red");
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_VIOLET, L"&Violet");
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_GRAY, L"G&ray");
    AppendMenu(hTableColor, MF_SEPARATOR, 0, NULL);
    AppendMenu(hTableColor, MF_STRING, ID_TABLECOLOR_CUSTOM, L"&Custom...");
    AppendMenu(hGame, MF_POPUP, (UINT_PTR)hTableColor, L"&Table Color");*/

    AppendMenu(hMenuBar, MF_POPUP, (UINT_PTR)hGame, L"&Game");

    // 3. Help Menu
    HMENU hHelp = CreatePopupMenu();
    AppendMenu(hHelp, MF_STRING, ID_HELP_CONTROLS, L"&Keyboard Controls...");
    AppendMenu(hHelp, MF_STRING, ID_HELP_INSTRUCTIONS, L"&Instructions...");
    AppendMenu(hHelp, MF_STRING, ID_HELP_ABOUT, L"&About...\tF1");
    AppendMenu(hMenuBar, MF_POPUP, (UINT_PTR)hHelp, L"&Help");

    // [+] ADD THIS: The Giant Fake Item to consume the gray empty space
    //AppendMenu(hMenuBar, MF_OWNERDRAW | MF_DISABLED, ID_MENUBAR_EMPTY_SPACE, L"");

    // Set Owner Draw on all items so we can paint them Dark Blue
    SetOwnerDrawOnMenu(hMenuBar);

    // Attach the dynamically created menu to the window
    SetMenu(hwnd, hMenuBar);
}

// [+] ADD THIS FUNCTION: Safely calculates remaining menu space using pure Non-Client Screen Coords
/*void UpdateMenuBarSpace(HWND hwnd) {
    HMENU hMenu = GetMenu(hwnd);
    if (!hMenu) return;

    int itemCount = GetMenuItemCount(hMenu);
    int lastRealItemIndex = -1;
    for (int i = itemCount - 1; i >= 0; --i) {
        if (GetMenuItemID(hMenu, i) != ID_MENUBAR_EMPTY_SPACE) {
            lastRealItemIndex = i;
            break;
        }
    }

    if (lastRealItemIndex >= 0) {
        RECT rcLastItem;
        if (GetMenuItemRect(hwnd, hMenu, lastRealItemIndex, &rcLastItem)) {
            MENUBARINFO mbi = { sizeof(mbi) };
            if (GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi)) {
                g_EmptyMenuSpaceWidth = mbi.rcBar.right - rcLastItem.right;

                // MASSIVE BUFFER: Subtract 20 pixels to guarantee it NEVER line-wraps
                // on any 64-bit DPI scaling. Our manual DC paint will cover the rest.
                g_EmptyMenuSpaceWidth -= 20;

                if (g_EmptyMenuSpaceWidth < 1) g_EmptyMenuSpaceWidth = 1;

                ModifyMenu(hMenu, ID_MENUBAR_EMPTY_SPACE, MF_BYCOMMAND | MF_OWNERDRAW | MF_DISABLED, ID_MENUBAR_EMPTY_SPACE, L"");
                DrawMenuBar(hwnd);
            }
        }
    }
}*/

// --- WndProc ---

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    { LRESULT pre = 0; if (PreHandle(hwnd, msg, wParam, lParam, pre)) return pre; }   // PORT: resolution UI, DPI, activation, F11
    { LRESULT pre = 0; if (app::PreHandle(hwnd, msg, wParam, lParam, pre)) return pre; }   // PORT: resolution UI, DPI, activation
    Ball* cueBall = nullptr;
    switch (msg) {
        // [+] ULTIMATE DEFENSE 1: Intercept native theme background draw
    // [+] THE DEFINITIVE UAH BACKGROUND HOOK
    // [+] BULLETPROOF UAH BACKGROUND DRAW
    case WM_UAHDRAWMENU:
    {
        UAHMENU* pUAH = reinterpret_cast<UAHMENU*>(lParam);
        if (pUAH && pUAH->hdc) {
            MENUBARINFO mbi = { sizeof(mbi) };
            if (GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi)) {
                RECT rcWin;
                GetWindowRect(hwnd, &rcWin);

                // Calculate the entire horizontal strip
                RECT rcBar = mbi.rcBar;
                OffsetRect(&rcBar, -rcWin.left, -rcWin.top);
                rcBar.right = rcWin.right - rcWin.left; // Blast all the way to the right edge

                // Paint the entire strip Dark Blue
                HBRUSH hBrush = CreateSolidBrush(RGB(23, 29, 37));
                FillRect(pUAH->hdc, &rcBar, hBrush);
                DeleteObject(hBrush);
            }
        }
        return 0; // Tell Windows the background is fully handled
    }

    // [+] BULLETPROOF UAH ITEM DRAW (For File, Game, Help text)
    case WM_UAHDRAWMENUITEM:
    {
        UAHDRAWMENUITEM* pUDMI = reinterpret_cast<UAHDRAWMENUITEM*>(lParam);
        if (pUDMI && pUDMI->dis.hDC) {
            // 1. Draw Hover/Normal Background for the specific item
            COLORREF bgColor = (pUDMI->dis.itemState & ODS_SELECTED) ? RGB(65, 105, 225) : RGB(23, 29, 37);
            HBRUSH hBrush = CreateSolidBrush(bgColor);
            FillRect(pUDMI->dis.hDC, &pUDMI->dis.rcItem, hBrush);
            DeleteObject(hBrush);

            // 2. Fetch the text (File, Game, Help, etc.)
            wchar_t menuText[256] = { 0 };
            GetMenuString(pUDMI->uahMenu.hmenu, pUDMI->umi.iPosition, menuText, 256, MF_BYPOSITION);

            // 3. Draw the text native-style
            SetBkMode(pUDMI->dis.hDC, TRANSPARENT);
            SetTextColor(pUDMI->dis.hDC, (pUDMI->dis.itemState & ODS_DISABLED) ? RGB(120, 120, 120) : RGB(255, 255, 255));

            NONCLIENTMETRICS ncm = { sizeof(NONCLIENTMETRICS) };
            SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(NONCLIENTMETRICS), &ncm, 0);
            HFONT hFont = CreateFontIndirect(&ncm.lfMenuFont);
            HFONT hOldFont = (HFONT)SelectObject(pUDMI->dis.hDC, hFont);

            DrawText(pUDMI->dis.hDC, menuText, -1, &pUDMI->dis.rcItem, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_HIDEPREFIX);

            SelectObject(pUDMI->dis.hDC, hOldFont);
            DeleteObject(hFont);
        }
        return 0; // Tell Windows the item is fully handled
    }
    // [+] ADD THIS CASE: Intercepts the native theme engine drawing the menu background
/*case WM_UAHDRAWMENU:
{
    UAHMENU* pUAH = reinterpret_cast<UAHMENU*>(lParam);
    if (pUAH && pUAH->hdc) {
        // Get the exact bounding box Windows wants painted for the menu bar
        RECT rcClip;
        GetClipBox(pUAH->hdc, &rcClip);

        // Fill it flawlessly with our target dark color
        HBRUSH hBrush = CreateSolidBrush(RGB(23, 29, 37));
        FillRect(pUAH->hdc, &rcClip, hBrush);
        DeleteObject(hBrush);
    }
    return 0; // Signal that we have fully handled the background paint
}*/
// [+] INSERT: The flawless Native Theme Engine Hooks
/*// [+] UPDATED: The Flawless Native Theme Engine Hook
case WM_UAHDRAWMENU:
{
    UAHMENU* pUAH = (UAHMENU*)lParam;
    RECT rcWindow;
    GetWindowRect(hwnd, &rcWindow);

    MENUBARINFO mbi = { sizeof(mbi) };
    if (GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi)) {
        RECT rcBar = mbi.rcBar;
        // Convert screen coordinates to window coordinates
        OffsetRect(&rcBar, -rcWindow.left, -rcWindow.top);

        // [+] THE GUARANTEED FIX: Extend the right boundary!
        // GetMenuBarInfo only covers the text. We force the rectangle
        // to span the entire width of the application window.
        rcBar.right = rcWindow.right - rcWindow.left;

        // Fill the entire horizontal row (including empty space) with Dark Blue
        HBRUSH hbrDarkBlue = CreateSolidBrush(RGB(23, 29, 37)); // Dark Blue
        FillRect(pUAH->hdc, &rcBar, hbrDarkBlue);
        DeleteObject(hbrDarkBlue);
    }
    return 0; // Tell Windows: "We painted the background, don't use gray."
}

case WM_UAHDRAWMENUITEM:
{
    UAHDRAWMENUITEM* pUDMI = (UAHDRAWMENUITEM*)lParam;
    HBRUSH hbrBkgnd = NULL;

    // Handle Hover/Selection state
    if (pUDMI->dis.itemState & ODS_SELECTED) {
        hbrBkgnd = CreateSolidBrush(RGB(65, 105, 225)); // Royal Blue when hovered
    }
    else {
        hbrBkgnd = CreateSolidBrush(RGB(23, 29, 37)); // Dark Blue normal state
    }

    FillRect(pUDMI->dis.hDC, &pUDMI->dis.rcItem, hbrBkgnd);
    DeleteObject(hbrBkgnd);

    // Fetch the Menu Item Text
    wchar_t menuText[256] = { 0 };
    GetMenuString(pUDMI->uahMenu.hmenu, pUDMI->umi.iPosition, menuText, 256, MF_BYPOSITION);

    // Fetch standard Menu Font to keep it looking native
    NONCLIENTMETRICS ncm = { sizeof(NONCLIENTMETRICS) };
    SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(NONCLIENTMETRICS), &ncm, 0);
    HFONT hFont = CreateFontIndirect(&ncm.lfMenuFont);
    HFONT hOldFont = (HFONT)SelectObject(pUDMI->dis.hDC, hFont);

    // Draw the Text
    SetBkMode(pUDMI->dis.hDC, TRANSPARENT);
    SetTextColor(pUDMI->dis.hDC, RGB(255, 255, 255)); // White Text

    // Use DT_HIDEPREFIX so the '&' accelerators are handled natively
    DrawText(pUDMI->dis.hDC, menuText, -1, &pUDMI->dis.rcItem,
        DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_HIDEPREFIX);

    // Cleanup
    SelectObject(pUDMI->dis.hDC, hOldFont);
    DeleteObject(hFont);

    return 0; // Tell Windows: "We painted the item, don't use gray."
}*/
// [+] END UAH INSERTION
    // [+] PERMANENT FIX: Force Entire MenuStrip Row to Stay Black
/*case WM_NCPAINT: {
    // 1. Let Windows draw the titlebar, borders, shadow — the full NC area
    DefWindowProc(hwnd, WM_NCPAINT, wParam, lParam);

    // 2. Immediately repaint our dark menu bar over the gray one Windows just drew
    DrawDarkMenuBar(hwnd);

    // 3. Schedule a deferred repaint to catch any async
    //    gray repainting Windows does AFTER this message returns
    //    (this is the key fix for the post-dialog/post-dropdown gray flash)
    KillTimer(hwnd, ID_DARK_MENUBAR_TIMER);
    SetTimer(hwnd, ID_DARK_MENUBAR_TIMER, 1, NULL);
    return 0;
}

               // [+] Handle titlebar active/inactive transitions
case WM_NCACTIVATE: {
    LRESULT result = DefWindowProc(hwnd, msg, wParam, lParam);
    DrawDarkMenuBar(hwnd);

    // Deferred repaint for safety
    KillTimer(hwnd, ID_DARK_MENUBAR_TIMER);
    SetTimer(hwnd, ID_DARK_MENUBAR_TIMER, 1, NULL);
    return result;
}

                  // [+] Intercept UAH menu drawing — Windows uses these to paint menu bar items
case WM_UAHDRAWMENU: {
    DrawDarkMenuBar(hwnd);
    return 0;
}

                   // [+] KEY FIX: Intercept individual menu bar item draw requests
                   //     This is what Windows sends to repaint each top-level menu item
                   //     (File, Game, Help) with the default gray theme after dropdown closes
case WM_UAHDRAWMENUITEM: {
    // Block default drawing entirely — our DrawDarkMenuBar handles everything
    DrawDarkMenuBar(hwnd);
    return 0;
}

                       // [+] Block UAH menu popup NC paint (dropdown border theming)
case WM_UAHNCPAINTMENUPOPUP: {
    return 0;
}

                           // [+] KEY FIX: When a menu dropdown closes (after clicking an item or pressing Escape),
                           //     Windows repaints the menu bar gray. This catches that moment.
case WM_EXITMENULOOP: {
    // Let default processing happen
    DefWindowProc(hwnd, msg, wParam, lParam);

    // Immediately fix it
    DrawDarkMenuBar(hwnd);

    // And schedule a deferred fix for the async repaint that follows
    KillTimer(hwnd, ID_DARK_MENUBAR_TIMER);
    SetTimer(hwnd, ID_DARK_MENUBAR_TIMER, 1, NULL);
    return 0;
}

                    // [+] Also catch menu loop entry for completeness
case WM_ENTERMENULOOP: {
    DefWindowProc(hwnd, msg, wParam, lParam);
    DrawDarkMenuBar(hwnd);
    return 0;
}

                     // [+] Catch when menus are being selected/highlighted — Windows repaints the bar
case WM_MENUSELECT: {
    DefWindowProc(hwnd, msg, wParam, lParam);
    DrawDarkMenuBar(hwnd);
    return 0;
}

                  // [+] Handle window activation changes (alt-tab, dialog close, etc.)
case WM_ACTIVATE: {
    LRESULT result = DefWindowProc(hwnd, msg, wParam, lParam);
    DrawDarkMenuBar(hwnd);
    KillTimer(hwnd, ID_DARK_MENUBAR_TIMER);
    SetTimer(hwnd, ID_DARK_MENUBAR_TIMER, 1, NULL);
    return result;
}*/
    case WM_TIMER:
        // [+] FOOLPROOF FIX: Play the initial rack sound safely once the window
        // is fully active and the MIDI device has finished locking the audio mixer.
        if (wParam == ID_DELAYED_RACK_TIMER) {
            KillTimer(hwnd, ID_DELAYED_RACK_TIMER); // Fire only once
            if (!g_soundEffectsMuted) PlayGameSound(IDR_WAV_RACK);
            return 0;
        }

        /*// [+] Handle dark menu bar deferred repaint
        if (wParam == ID_DARK_MENUBAR_TIMER) {
            KillTimer(hwnd, ID_DARK_MENUBAR_TIMER);
            DrawDarkMenuBar(hwnd);
            return 0;
        }*/
        if (wParam == ID_TIMER) {
            GameUpdate();
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
        // [+] FOOLPROOF FIX: Force Menu Bar Strip to Black (Persists through AHK/Resize)
    // [+] FOOLPROOF FIX: Force Dark Menu Background AND Visible Text
    // [+] PERMANENT FIX: Force Entire MenuStrip Row to Stay Black
    /*case WM_NCPAINT:
    case WM_UAHDRAWMENU: {
        // 1. Let Windows draw the default non-client area (borders/titlebar)
        if (msg == WM_NCPAINT) DefWindowProc(hwnd, WM_NCPAINT, wParam, lParam);

        MENUBARINFO mbi = { sizeof(mbi) };
        if (GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi)) {
            HDC hdc = GetWindowDC(hwnd);
            RECT rcWin;
            GetWindowRect(hwnd, &rcWin);

            // Calculate the Menu Bar area relative to the window
            RECT rcBar = mbi.rcBar;
            OffsetRect(&rcBar, -rcWin.left, -rcWin.top);

            // --- A. Force the entire Menu Strip background to Black ---
            HBRUSH hbrBlack = CreateSolidBrush(RGB(0, 0, 0));
            FillRect(hdc, &rcBar, hbrBlack);
            DeleteObject(hbrBlack);

            // --- B. Manually Draw the Menu Text (File, Game, Help) ---
            HMENU hMenu = GetMenu(hwnd);
            int itemCount = GetMenuItemCount(hMenu);

            HFONT hFont = (HFONT)SendMessage(hwnd, WM_GETFONT, 0, 0);
            if (!hFont) hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
            HFONT hOldFont = (HFONT)SelectObject(hdc, hFont);

            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(255, 255, 255)); // Visible White Text

            for (int i = 0; i < itemCount; i++) {
                RECT rcItem;
                if (GetMenuItemRect(hwnd, hMenu, i, &rcItem)) {
                    OffsetRect(&rcItem, -rcWin.left, -rcWin.top);

                    wchar_t menuText[256];
                    if (GetMenuString(hMenu, i, menuText, 256, MF_BYPOSITION)) {
                        // Center text within the item's rectangle
                        DrawText(hdc, menuText, -1, &rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    }
                }
            }

            SelectObject(hdc, hOldFont);
            ReleaseDC(hwnd, hdc);
        }

        // Return 0 for UAHDRAWMENU to tell Windows we've fully handled the background
        if (msg == WM_UAHDRAWMENU) return 0;
        break;
    }

    // [+] Prevent the "Gray-Out" when a menu is clicked/active
    case WM_UAHNCPAINTMENUPOPUP: {
        // This stops Windows from reverting the bar to gray when the popup is active
        return 0;
    }*/
    case WM_ERASEBKGND: {
        HDC hdc = (HDC)wParam;
        RECT rc;
        GetClientRect(hwnd, &rc);

        /*// Paint the menu bar area black
        RECT rcMenu;
        GetMenuBarInfo(hwnd, OBJID_MENU, 0, (MENUBARINFO*)&rcMenu);

        HBRUSH hbrBlack = CreateSolidBrush(RGB(0, 0, 0));
        FillRect(hdc, &rcMenu, hbrBlack);
        DeleteObject(hbrBlack);*/

        // Let Windows erase the rest normally
        return DefWindowProc(hwnd, WM_ERASEBKGND, wParam, lParam);
    }

    case WM_INITMENUPOPUP: {
        // This fires right before a drop-down menu opens, allowing real-time state updates!
        HMENU hMenuPopup = (HMENU)wParam;
        bool canUndo = cheatModeEnabled && !g_pocketHistory.empty();
        EnableMenuItem(hMenuPopup, ID_GAME_UNDO_SUNK_BALL, MF_BYCOMMAND | (canUndo ? MF_ENABLED : MF_GRAYED));

        // [+] NEW: Gray out Nine-Ball Tracking if we aren't playing Nine-Ball
        EnableMenuItem(hMenuPopup, ID_GAME_NINEBALLTRACKING, MF_BYCOMMAND | ((currentGameType == GameType::NINE_BALL) ? MF_ENABLED : MF_GRAYED));
        return 0;
    }

                         /*case WM_UAHDRAWMENU: {
                             // Paint the entire horizontal menu bar strip black
                             MENUBARINFO mbi = { sizeof(mbi) };
                             if (GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi)) {
                                 HDC hdc = GetWindowDC(hwnd);
                                 RECT rcBar = mbi.rcBar;
                                 OffsetRect(&rcBar, -mbi.rcBar.left, -mbi.rcBar.top);

                                 HBRUSH hbrBlack = CreateSolidBrush(RGB(0, 0, 0));
                                 FillRect(hdc, &rcBar, hbrBlack);
                                 DeleteObject(hbrBlack);

                                 ReleaseDC(hwnd, hdc);
                                 return 0; // handled
                             }
                             break;
                         }*/
    case WM_MEASUREITEM: {
        LPMEASUREITEMSTRUCT mis = (LPMEASUREITEMSTRUCT)lParam;
        if (mis->CtlType == ODT_MENU) {
            // [+] ADD THIS BLOCK: Make the fake item massive to cover the horizontal space
            // [+] MODIFY THIS: Use the exact calculated width so it never wraps
            /*if (mis->itemID == ID_MENUBAR_EMPTY_SPACE) {
                mis->itemWidth = g_EmptyMenuSpaceWidth;
                mis->itemHeight = GetSystemMetrics(SM_CYMENU);
                return TRUE;
            }*/

            NONCLIENTMETRICS ncm = { sizeof(ncm) };
            SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
            HFONT hFont = CreateFontIndirect(&ncm.lfMenuFont);
            HDC hdc = GetDC(hwnd);
            HFONT hOld = (HFONT)SelectObject(hdc, hFont);

            SIZE sz;
            wchar_t text[256] = L"";
            HMENU hMenu = GetMenu(hwnd);
            GetMenuString(hMenu, mis->itemID, text, 255, MF_BYCOMMAND);
            GetTextExtentPoint32(hdc, text, lstrlen(text), &sz);

            SelectObject(hdc, hOld);
            DeleteObject(hFont);
            ReleaseDC(hwnd, hdc);

            mis->itemHeight = std::max<LONG>(20, sz.cy + 6);
            mis->itemWidth = sz.cx + 12;
            return TRUE;
        }
        break;
    }

    case WM_DRAWITEM: {
        LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
        if (dis->CtlType == ODT_MENU) {
            // [+] ADD THIS BLOCK: Paint the giant fake item solid dark to kill the gray glitch
            /*if (dis->itemID == ID_MENUBAR_EMPTY_SPACE) {
                HBRUSH hBg = CreateSolidBrush(RGB(23, 29, 37));
                FillRect(dis->hDC, &dis->rcItem, hBg);
                DeleteObject(hBg);
                return TRUE;
            }*/

            MENUITEMINFO miiSep = { sizeof(miiSep) };
            miiSep.fMask = MIIM_FTYPE;
            GetMenuItemInfo((HMENU)dis->hwndItem, dis->itemID, FALSE, &miiSep);

            if (miiSep.fType & MFT_SEPARATOR) {
                // [+] MODIFIED: Dark Blue Separator Background
                HBRUSH hbrBg = CreateSolidBrush(RGB(23, 29, 37));
                FillRect(dis->hDC, &dis->rcItem, hbrBg);
                DeleteObject(hbrBg);

                int y = (dis->rcItem.top + dis->rcItem.bottom) / 2;
                HPEN hPen = CreatePen(PS_SOLID, 1, RGB(100, 100, 180)); // Lighter blue line
                HPEN hOld = (HPEN)SelectObject(dis->hDC, hPen);

                MoveToEx(dis->hDC, dis->rcItem.left + 4, y, NULL);
                LineTo(dis->hDC, dis->rcItem.right - 4, y);

                SelectObject(dis->hDC, hOld);
                DeleteObject(hPen);
                return TRUE;
            }

            // [+] MODIFIED: Dark Blue normal state, Royal Blue hover state
            COLORREF bg = (dis->itemState & ODS_SELECTED) ? RGB(65, 105, 225) : RGB(23, 29, 37);
            HBRUSH hBrush = CreateSolidBrush(bg);
            FillRect(dis->hDC, &dis->rcItem, hBrush);
            DeleteObject(hBrush);

            COLORREF textColor = (dis->itemState & ODS_DISABLED) ? RGB(120, 120, 120) : RGB(255, 255, 255);
            SetTextColor(dis->hDC, textColor);
            SetBkMode(dis->hDC, TRANSPARENT);

            // [+] ADD THIS: Create and select Segoe UI font for the menu items
            HFONT hFont = CreateFont(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
            HFONT hOldFont = (HFONT)SelectObject(dis->hDC, hFont);

            wchar_t buf[256] = L"";
            MENUITEMINFO miiText = { sizeof(miiText) };
            miiText.fMask = MIIM_STRING;
            miiText.dwTypeData = buf;
            miiText.cch = 255;
            GetMenuItemInfo((HMENU)dis->hwndItem, dis->itemID, FALSE, &miiText);

            RECT rcText = dis->rcItem;
            rcText.left += 24;

            wchar_t* tabPos = wcschr(buf, L'\t');
            if (tabPos) {
                *tabPos = L'\0';
                const wchar_t* shortcut = tabPos + 1;

                DrawText(dis->hDC, buf, -1, &rcText, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
                RECT rcAccel = dis->rcItem;
                rcAccel.right -= 6;
                DrawText(dis->hDC, shortcut, -1, &rcAccel, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
            }
            else {
                DrawText(dis->hDC, buf, -1, &rcText, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
            }

            if (dis->itemState & ODS_CHECKED) {
                RECT rcCheck = dis->rcItem;
                rcCheck.right = rcCheck.left + 20;
                rcCheck.top += 2; rcCheck.bottom -= 2;
                DrawFrameControl(dis->hDC, &rcCheck, DFC_MENU, DFCS_MENUCHECK);
            }

            // [+] ADD THIS: Clean up the font objects
            SelectObject(dis->hDC, hOldFont);
            DeleteObject(hFont);

            return TRUE;
        }
        break;
    }
                    // --- NEW: Handle Menu Commands ---
    case WM_COMMAND:
    {
        int wmId = LOWORD(wParam);
        HMENU hMenu = GetMenu(hwnd);

        switch (wmId) {
        case ID_FILE_NEWGAME:
            ResetGame((HINSTANCE)GetWindowLongPtr(hwnd, GWLP_HINSTANCE));
            break;

        case ID_FILE_EXIT:
            StopMidi();
            SaveSettings();
            PostQuitMessage(0);
            break;

        case ID_GAME_MUTEMUSIC:
            // Toggle Music Logic
            if (isMusicPlaying.load()) {
                StopMidi(); // Stop if playing
                CheckMenuItem(hMenu, ID_GAME_MUTEMUSIC, MF_CHECKED); // Checked means Muted
            }
            else {
                StartMidi(hwnd, IDR_MID_BGMUSIC);
                CheckMenuItem(hMenu, ID_GAME_MUTEMUSIC, MF_UNCHECKED); // Unchecked means Playing
            }
            UpdateWindowTitle();
            break;

        case ID_GAME_MUTESOUNDFX:
            g_soundEffectsMuted = !g_soundEffectsMuted;
            CheckMenuItem(hMenu, ID_GAME_MUTESOUNDFX, g_soundEffectsMuted ? MF_CHECKED : MF_UNCHECKED);
            UpdateWindowTitle();
            break;

            /*case ID_GAME_CHEATMODE:
                cheatModeEnabled = !cheatModeEnabled;
                CheckMenuItem(hMenu, ID_GAME_CHEATMODE, cheatModeEnabled ? MF_CHECKED : MF_UNCHECKED);
                if (cheatModeEnabled) MessageBeep(MB_ICONEXCLAMATION);
                else MessageBeep(MB_OK);
                InvalidateRect(hwnd, NULL, FALSE); // Redraw to show/hide "CHEAT MODE" text
                break;*/

                // --- Toggle Cheat Mode (Kinda like your existing handler for cheat) ---
        case ID_GAME_CHEATMODE:
        {
            // Toggle the cheat-mode flag
            cheatModeEnabled = !cheatModeEnabled;

            // Sync the menu checkbox for cheat mode
            HMENU hMenu = GetMenu(hwnd);
            if (hMenu) {
                CheckMenuItem(hMenu, ID_GAME_CHEATMODE,
                    cheatModeEnabled ? MF_CHECKED : MF_UNCHECKED);

                // Enable or gray the "Return Sunk Ball" menu item based on cheat mode AND sunk balls
                bool canUndo = cheatModeEnabled && !g_pocketHistory.empty();
                EnableMenuItem(hMenu,
                    ID_GAME_UNDO_SUNK_BALL,
                    MF_BYCOMMAND | (canUndo ? MF_ENABLED : MF_GRAYED));

                // Refresh the menu visuals immediately
                DrawMenuBar(hwnd);
            }

            // Optional audible feedback
            MessageBeep(cheatModeEnabled ? MB_ICONEXCLAMATION : MB_OK);

            // Redraw window so any cheat-mode visuals update
            InvalidateRect(hwnd, NULL, FALSE);
        }
        break;

        case ID_GAME_DEBUGMODE:
            g_debugMode = !g_debugMode;
            CheckMenuItem(hMenu, ID_GAME_DEBUGMODE, g_debugMode ? MF_CHECKED : MF_UNCHECKED);
            // You can add logic in DrawUI to show "DEBUG" text if you like
            InvalidateRect(hwnd, NULL, FALSE);
            break;

            // --- NEW: Handle Test Mode Menu Click ---
        case ID_GAME_TESTMODE:
            // Trigger the existing 'T' key logic in WM_KEYDOWN
            SendMessage(hwnd, WM_KEYDOWN, 'T', 0);
            break;

        case ID_GAME_ENDACTION:
            // Trigger the 'Z' key logic
            SendMessage(hwnd, WM_KEYDOWN, 'Z', 0);
            break;

        case ID_GAME_RETRY:
            // Trigger the 'R' key logic
            SendMessage(hwnd, WM_KEYDOWN, 'R', 0);
            break;

        case ID_GAME_HINTMOVE:
            SendMessage(hwnd, WM_KEYDOWN, 'H', 0);
            break;

            // [+] NEW: Show Paths Menu Command
        case ID_GAME_TRACEPATHS:
            SendMessage(hwnd, WM_KEYDOWN, 'P', 0);
            break;

        case ID_GAME_NINEBALLTRACKING:
            g_nineBallTracking = !g_nineBallTracking;
            CheckMenuItem(hMenu, ID_GAME_NINEBALLTRACKING, g_nineBallTracking ? MF_CHECKED : MF_UNCHECKED);
            InvalidateRect(hwnd, NULL, FALSE);
            break;

            // --- Return Sunk Ball command (guarded so it only runs when Cheat Mode is ON) ---
        case ID_GAME_UNDO_SUNK_BALL:
        {
            // Server-side safety: only allow the action when cheatModeEnabled is true.
            if (!cheatModeEnabled) {
                MessageBeep(MB_ICONEXCLAMATION);
                break;
            }

            // Perform the undo and refresh view
            DebugReturnLastBall();
            InvalidateRect(hwnd, NULL, FALSE);
        }
        break;

        /*case ID_GAME_UNDO_SUNK_BALL:
        {
            // permissive: allow either Debug Mode or Cheat Mode to use the undo
            if (cheatModeEnabled) {
                // Optional debug trace while testing:
                //OutputDebugStringA("DBG: Menu/Accel Ctrl+Y -> Return Sunk Ball\n");

                DebugReturnLastBall();
                InvalidateRect(hwnd, NULL, FALSE);
            }
            else {
                // Audible feedback to indicate it's not allowed right now
                MessageBeep(MB_ICONEXCLAMATION);
            }
        }
        break;*/

        // --- Table Color Hot-Swap ---
        case ID_TABLECOLOR_INDIGO:
        case ID_TABLECOLOR_TAN:
        case ID_TABLECOLOR_TEAL:
        case ID_TABLECOLOR_GREEN:
        case ID_TABLECOLOR_RED:
        case ID_TABLECOLOR_VIOLET:
        case ID_TABLECOLOR_GRAY:
        case ID_TABLECOLOR_FORESTGREEN:
        case ID_TABLECOLOR_CUSTOM:
        {
            if (wmId == ID_TABLECOLOR_CUSTOM) {
                CHOOSECOLOR cc = { sizeof(CHOOSECOLOR) };
                static COLORREF acrCustClr[16];
                cc.hwndOwner = hwnd;
                cc.lpCustColors = (LPDWORD)acrCustClr;
                // Prepopulate with current color
                cc.rgbResult = RGB(TABLE_COLOR.r * 255.0f, TABLE_COLOR.g * 255.0f, TABLE_COLOR.b * 255.0f);
                cc.Flags = CC_FULLOPEN | CC_RGBINIT;

                if (ChooseColor(&cc)) {
                    selectedTableColor = CUSTOM;
                    g_customTableColor = gx::ColorF(GetRValue(cc.rgbResult) / 255.0f, GetGValue(cc.rgbResult) / 255.0f, GetBValue(cc.rgbResult) / 255.0f);
                    TABLE_COLOR = g_customTableColor;
                    CheckMenuRadioItem(hMenu, ID_TABLECOLOR_INDIGO, ID_TABLECOLOR_GRAY, wmId, MF_BYCOMMAND);
                    InvalidateRect(hwnd, NULL, TRUE);
                }
            }
            else {
                if (wmId == ID_TABLECOLOR_INDIGO) selectedTableColor = INDIGO;
                else if (wmId == ID_TABLECOLOR_TAN) selectedTableColor = TAN;
                else if (wmId == ID_TABLECOLOR_TEAL) selectedTableColor = TEAL;
                else if (wmId == ID_TABLECOLOR_GREEN) selectedTableColor = GREEN;
                else if (wmId == ID_TABLECOLOR_RED) selectedTableColor = RED;
                else if (wmId == ID_TABLECOLOR_VIOLET) selectedTableColor = VIOLET;
                else if (wmId == ID_TABLECOLOR_GRAY) selectedTableColor = GRAY;
                else if (wmId == ID_TABLECOLOR_FORESTGREEN) selectedTableColor = FOREST_GREEN;

                TABLE_COLOR = tableColorValues[selectedTableColor];
                CheckMenuRadioItem(hMenu, ID_TABLECOLOR_INDIGO, ID_TABLECOLOR_FORESTGREEN, wmId, MF_BYCOMMAND);
                InvalidateRect(hwnd, NULL, TRUE);
            }
        }
        break;

        case ID_HELP_CONTROLS:
            MessageBox(hwnd,
                L"--- CONTROLS ---\n\n"
                L"Aiming:\n"
                L"  MOUSE: Click & Drag Cue Ball (Hand) or Cue Stick\n"
                L"  LEFT/RIGHT ARROW: Fine Tune Angle\n"
                L"  SHIFT + ARROW: Fast Tune Angle\n\n"
                L"Shooting:\n"
                L"  MOUSE: Drag Stick Back & Release\n"
                L"  SPACEBAR: Shoot (uses Power Meter)\n"
                L"  UP/DOWN ARROW: Adjust Power Meter\n\n"
                L"English (Spin):\n"
                L"  Click the Cue Ball Indicator (Top Left) to apply spin.\n\n"
                L"Shortcuts:\n"
                L"  M: Mute Audio\n"
                L"  F2: New Game\n"
                L"  G: Toggle Cheat Mode\n"
                L"  K: Toggle Kibitzer Mode\n"
                L"  T: Test Mode\n"
                L"  Z: End Action\n"
                L"  R: Retry Shot\n"
                L"  P: Trace Paths\n"
                L"  Ctrl+Z: Return PocketedBall To Table (In DebugMode)\n",
                L"Keyboard Controls", MB_OK | MB_ICONINFORMATION);
            break;

        case ID_HELP_INSTRUCTIONS:
            MessageBox(hwnd,
                L"=== 8-BALL POOL ===\n"
                L"OBJECTIVE: Pocket all balls of your assigned group (Solids 1-7 or Stripes 9-15) and then pocket the 8-Ball to win.\n"
                L"RULES:\n"
                L"- The table is 'Open' until a player legally pockets a ball.\n"
                L"- You must hit a ball of your assigned group first.\n"
                L"- If you pocket the 8-Ball before clearing your group, or scratch while shooting the 8-Ball, you lose.\n"
                L"- You must call the pocket for the 8-Ball shot.\n\n"

                L"=== NINE BALL ===\n"
                L"OBJECTIVE: Legally pocket the 9-Ball.\n"
                L"RULES:\n"
                L"- You must always contact the lowest numbered ball on the table first.\n"
                L"- If you hit the lowest ball first and the 9-Ball falls in (combo), you win immediately.\n"
                L"- Shots do not need to be called.\n"
                L"- Three consecutive fouls result in a loss.\n\n"

                L"=== STRAIGHT POOL (14.1 Continuous) ===\n"
                L"OBJECTIVE: Be the first to reach the target score (default 25 points).\n"
                L"RULES:\n"
                L"- Any object ball is a legal target. Each ball is worth 1 point.\n"
                L"- You must call the pocket for every shot.\n"
                L"- When 14 balls are pocketed, they are re-racked, leaving the 15th ball and the cue ball in place to continue the run.",
                L"Game Instructions", MB_OK | MB_ICONINFORMATION);
            break;

        case ID_HELP_ABOUT:
            // Trigger the existing F1 About Box logic
            SendMessage(hwnd, WM_KEYDOWN, VK_F1, 0);
            break;
        }
        return 0;
    }
    /*case MM_MCINOTIFY:
        // This message is received when the MIDI file finishes playing.
        if (wParam == MCI_NOTIFY_SUCCESSFUL && isMusicPlaying) {
            // If music is still enabled, restart the track from the beginning.
            mciSendCommand(midiDeviceID, MCI_SEEK, MCI_SEEK_TO_START, NULL);
            MCI_PLAY_PARMS mciPlay = { 0 };
            mciPlay.dwCallback = (DWORD_PTR)hwnd;
            mciSendCommand(midiDeviceID, MCI_PLAY, MCI_NOTIFY, (DWORD_PTR)&mciPlay);
        }
        return 0;*/
        /*case WM_CREATE:
            return 0;*/
            // [+] NEW: Force Dark Background for the Menu Bar strip
        //INCINERATE=>THIS
        /*case WM_UAHDRAWMENU:
        {
            UAHMENUPOPUPMETRICS* pMetrics = (UAHMENUPOPUPMETRICS*)lParam;
            RECT rc;
            MENUBARINFO mbi = { sizeof(mbi) };
            GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi);

            HDC hdc = GetWindowDC(hwnd);
            GetWindowRect(hwnd, &rc);

            // Offset the rectangle to the menu bar area
            RECT rcBar = mbi.rcBar;
            OffsetRect(&rcBar, -rc.left, -rc.top);

            // Professional Black Background (Match your game theme)
            HBRUSH hbrBlack = CreateSolidBrush(RGB(0, 0, 0));
            FillRect(hdc, &rcBar, hbrBlack);
            DeleteObject(hbrBlack);

            ReleaseDC(hwnd, hdc);
            return 0; // Tell Windows we handled the drawing
        }*/
    case WM_CREATE:
    {
        // [+] ADD THIS: Forces the TitleBar to be Dark Mode (Windows 10/11)
        BOOL useDarkMode = TRUE;
        DwmSetWindowAttribute(hwnd, 20, &useDarkMode, sizeof(useDarkMode)); // 20 = DWMWA_USE_IMMERSIVE_DARK_MODE

        CreateAppMenu(hwnd);
        // [+] 1. Build the dynamic menu
        //CreateAppMenu(hwnd);
        // [+] ADD THIS: Force OS-Level Dark Mode for the Non-Client Area
            // This instructs the Windows 10/11 Compositor to render the frame/menu dark natively.
        //BOOL useDarkMode = TRUE;

        // For Windows 10 versions older than 20H1
        //DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1 */, &useDarkMode, sizeof(useDarkMode));
        // For Windows 10 20H1+ and Windows 11
        //DwmSetWindowAttribute(hwnd, 19 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &useDarkMode, sizeof(useDarkMode));
        // [+] THE WINDOWBLINDS KILLER: Disable UxTheme for this window
            // This explicitly blocks WindowBlinds and the Windows Theme Engine 
            // from painting over our custom UAH menu bar, while keeping the DWM TitleBar intact.
        //SetWindowTheme(hwnd, L" ", L" ");

        // [+] 2. Apply Global Dark Blue Background to the Menu Strip Empty Area
        HMENU hMenu = GetMenu(hwnd);
        if (hMenu) {
            MENUINFO mi = { sizeof(MENUINFO) };
            mi.fMask = MIM_BACKGROUND | MIM_APPLYTOSUBMENUS;
            mi.hbrBack = CreateSolidBrush(RGB(23, 29, 37));
            SetMenuInfo(hMenu, &mi);

            bool canUndo = cheatModeEnabled && !g_pocketHistory.empty();
            EnableMenuItem(
                hMenu,
                ID_GAME_UNDO_SUNK_BALL,
                MF_BYCOMMAND | (canUndo ? MF_ENABLED : MF_GRAYED)
            );

            CheckMenuItem(
                hMenu,
                ID_GAME_CHEATMODE,
                cheatModeEnabled ? MF_CHECKED : MF_UNCHECKED
            );

            // Draw and update
            DrawMenuBar(hwnd);
            RedrawWindow(hwnd, NULL, NULL, RDW_FRAME | RDW_INVALIDATE | RDW_UPDATENOW);
        }
        // [+] ADD THIS: Queue the menu update for immediately AFTER the window becomes visible
        //PostMessage(hwnd, WM_UPDATE_MENU_STRIP, 0, 0);
        return 0;
    }
    case WM_PAINT:
        RenderFrame();                                  // PORT: Direct3D 11 frame (was OnPaint)
        ValidateRect(hwnd, NULL);
        return 0;
    case WM_SIZE: {
        // PORT: the swap-chain resize and scaling are handled in GameApp::PreHandle -> DisplayManager

        // [+] MODIFIED: Use the extracted function
        //UpdateMenuBarSpace(hwnd);
        return 0;
        /*if (pRenderTarget) {
            D2D1_SIZE_U size = gx::SizeU(LOWORD(lParam), HIWORD(lParam));
            pRenderTarget->Resize(size);
        }

        // [+] ADD THIS BLOCK: Dynamic Menu Bar Filler
        HMENU hMenu = GetMenu(hwnd);
        if (hMenu && wParam != SIZE_MINIMIZED) {
            RECT rcHelp;
            // Get the screen rectangle of the 3rd menu item (Index 2 = "Help")
            if (GetMenuItemRect(hwnd, hMenu, 2, &rcHelp)) {
                POINT pt = { 0, 0 };
                ClientToScreen(hwnd, &pt);

                // Calculate width taken by File + Game + Help
                int menuItemsWidth = rcHelp.right - pt.x;

                RECT rcClient;
                GetClientRect(hwnd, &rcClient);

                // Calculate exact remaining space (-2px buffer to strictly prevent wrapping)
                g_EmptyMenuSpaceWidth = rcClient.right - menuItemsWidth - 2;
                if (g_EmptyMenuSpaceWidth < 1) g_EmptyMenuSpaceWidth = 1;

                // Force the OS to re-measure our fake item with the new exact width
                ModifyMenu(hMenu, ID_MENUBAR_EMPTY_SPACE, MF_BYCOMMAND | MF_OWNERDRAW | MF_DISABLED, ID_MENUBAR_EMPTY_SPACE, L"");
                DrawMenuBar(hwnd);
            }
        }
        return 0;*/
        /*UINT width = LOWORD(lParam);
        UINT height = HIWORD(lParam);
        OnResize(width, height);
        return 0;*/
    }
                // [+] ADD THIS CASE: Executes exactly when the window hits the screen
    /*case WM_UPDATE_MENU_STRIP:
    {
        UpdateMenuBarSpace(hwnd);
        return 0;
    }*/
    case WM_KEYDOWN:
    {
        cueBall = GetCueBall();
        bool canPlayerControl = ((currentPlayer == 1 && (currentGameState == PLAYER1_TURN || currentGameState == AIMING || currentGameState == BREAKING || currentGameState == BALL_IN_HAND_P1 || currentGameState == PRE_BREAK_PLACEMENT)) ||
            (currentPlayer == 2 && !isPlayer2AI && (currentGameState == PLAYER2_TURN || currentGameState == AIMING || currentGameState == BREAKING || currentGameState == BALL_IN_HAND_P2 || currentGameState == PRE_BREAK_PLACEMENT)));
        // Check if Ctrl is pressed
        bool ctrlDown = (GetKeyState(VK_CONTROL) & 0x8000);

        // [+] NEW: In network mode, ignore gameplay keys if not local player's turn
        // (F1 About, F2 New Game, M mute still allowed)
        if (gameMode == NETWORK_PLAY && !IsLocalPlayerTurn() &&
            wParam != VK_F1 && wParam != VK_F2 && wParam != 'M' && wParam != 'm') {
            return 0;
        }

        if (wParam == VK_F2) {
            HINSTANCE hInstance = (HINSTANCE)GetWindowLongPtr(hwnd, GWLP_HINSTANCE);
            ResetGame(hInstance);
            return 0;
        }
        else if (wParam == VK_F1) {
            // [+] NEW: Create and show the custom modal dialog box
            DialogBox(GetModuleHandle(NULL), MAKEINTRESOURCE(IDD_ABOUTBOX), hwnd, AboutDlgProc);
            return 0;
        }
        //break;
        if (wParam == 'M' || wParam == 'm') {
            // --- FOOLPROOF Mute Toggle Logic ---
            // 1. Toggle the sound effects mute flag.
            g_soundEffectsMuted = !g_soundEffectsMuted;

            // 2. Toggle the music based on its current state.
            if (isMusicPlaying) {
                // If music is currently playing, stop it.
                StopMidi();
            }
            else {
                // If music is stopped, start it again from embedded resource.
                StartMidi(hwndMain, IDR_MID_BGMUSIC);
            }
            // 3. Update the window title to reflect the new mute state.
            UpdateWindowTitle();
            // --- End Mute Toggle ---
            /*g_soundEffectsMuted = !g_soundEffectsMuted; // Toggle sound effects mute
            if (isMusicPlaying) {
                StopMidi();
                isMusicPlaying = false;
            }
            else {
                TCHAR midiPath[MAX_PATH];
                GetModuleFileName(NULL, midiPath, MAX_PATH);
                TCHAR* lastBackslash = _tcsrchr(midiPath, '\\');
                if (lastBackslash != NULL) {
                    *(lastBackslash + 1) = '\0';
                }
                _tcscat_s(midiPath, MAX_PATH, TEXT("BSQ.MID"));
                StartMidi(hwndMain, midiPath);
                isMusicPlaying = true;
            }*/
        }
        // --- FOOLPROOF FIX: Handle Cheat Toggle as a Global Hotkey ---
        // Moved outside the canPlayerControl block to work in any game state.
        // --- Make G toggle DEBUG MODE (and sync the menu check) ---
// Accept both uppercase and lowercase 'G'
        if (wParam == 'G' || wParam == 'g') {
            cheatModeEnabled = !cheatModeEnabled;

            // Sync the Menu Bar checkmark state so the UI reflects the hotkey toggle.
            HMENU hMenu = GetMenu(hwnd);
            if (hMenu) {
                CheckMenuItem(hMenu, ID_GAME_CHEATMODE, cheatModeEnabled ? MF_CHECKED : MF_UNCHECKED);
            }

            // Audible feedback to know what happened
            if (cheatModeEnabled)
                MessageBeep(MB_ICONEXCLAMATION);
            else
                MessageBeep(MB_OK);

            // Force immediate redraw so the Debug label/visuals appear/disappear
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        /*if (wParam == 'G' || wParam == 'g') {
            cheatModeEnabled = !cheatModeEnabled;
            if (cheatModeEnabled)
                MessageBeep(MB_ICONEXCLAMATION);
            else
                MessageBeep(MB_OK);
            return 0; // Exit after toggling
        }*/
        // --- End of Fix ---
        // --- NEW: Toggle Kibitzer/Debug Mode with 'K' ---
        // --- Make K toggle KIBITZER MODE (and sync the menu check) ---
// Accept both uppercase and lowercase 'K'
        if (wParam == 'K' || wParam == 'k') {
            g_debugMode = !g_debugMode;

            // Sync the Menu Bar checkmark state so the UI reflects the hotkey toggle.
            HMENU hMenu = GetMenu(hwnd);
            if (hMenu) {
                CheckMenuItem(hMenu, ID_GAME_DEBUGMODE, g_debugMode ? MF_CHECKED : MF_UNCHECKED);
            }

            // Audible feedback to know what happened
            if (g_debugMode)
                MessageBeep(MB_ICONEXCLAMATION);
            else
                MessageBeep(MB_OK);

            // Force immediate redraw so the Kibitzer visuals appear/disappear
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        /*if (wParam == 'K' || wParam == 'k') {
            g_debugMode = !g_debugMode;

            // Sync the Menu Bar checkmark state
            HMENU hMenu = GetMenu(hwnd);
            if (hMenu) {
                CheckMenuItem(hMenu, ID_GAME_DEBUGMODE, g_debugMode ? MF_CHECKED : MF_UNCHECKED);
            }

            // Force immediate redraw to show/hide trajectories
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }*/
        // ------------------------------------------------

        // --- NEW: Handle End Action (Fast-Forward) ---
        //if (wParam == 'Z' || wParam == 'z') {
        if ((wParam == 'Z' || wParam == 'z') && !ctrlDown) {
            // Only allow skipping when the shot is actually happening
            if (currentGameState == SHOT_IN_PROGRESS) {
                SkipCurrentShot();
                InvalidateRect(hwnd, NULL, FALSE); // Redraw immediately at the stop position
            }
            return 0;
        }

        // [+] NEW: Retry Shot (Undo) with 'R'
        if (wParam == 'R' || wParam == 'r') {
            // Conditions: Valid backup exists, balls stopped, game running, human turn (or human reviewing CPU result)
            if (g_hasUndo && !AreBallsMoving() && currentGameState != GAME_OVER) {
                RestoreStateFromUndo();
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        // [+] NEW: Toggle "Show Paths" with 'P'
        if (wParam == 'P' || wParam == 'p') {
            g_tracePaths = !g_tracePaths;

            // Update menu checkmark
            HMENU hMenu = GetMenu(hwnd);
            if (hMenu) {
                CheckMenuItem(hMenu, ID_GAME_TRACEPATHS, g_tracePaths ? MF_CHECKED : MF_UNCHECKED);
            }

            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        // [+] NEW: Ctrl+Z (Undo Pocket) as backup
        //if ((wParam == 'Y' || wParam == 'y') && (GetKeyState(VK_CONTROL) & 0x8000)) {
        if ((wParam == 'Z' || wParam == 'z') && ctrlDown) {
            if (cheatModeEnabled) {
                DebugReturnLastBall();
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
        }

        // [+] NEW: Hint Move Logic
        if (wParam == 'H' || wParam == 'h') {
            bool isHumanTurn = (!g_isDemoMode && ((currentPlayer == 1) || (currentPlayer == 2 && !isPlayer2AI)));
            bool isValidState = (currentGameState == PLAYER1_TURN || currentGameState == PLAYER2_TURN || currentGameState == AIMING || currentGameState == BREAKING);

            if (isHumanTurn && isValidState && !AreBallsMoving()) {
                if (!g_hintActive || g_cachedHints.empty()) {
                    if (currentGameType == GameType::EIGHT_BALL_MODE) g_cachedHints = AIFindAllShots_8Ball();
                    else if (currentGameType == GameType::NINE_BALL) g_cachedHints = AIFindAllShots_NineBall();
                    else g_cachedHints = AIFindAllShots_StraightPool();

                    if (!g_cachedHints.empty()) {
                        g_hintActive = true;
                        g_hintIndex = 0;
                    }
                }
                else {
                    g_hintIndex = (g_hintIndex + 1) % g_cachedHints.size();
                }

                if (g_hintActive && !g_cachedHints.empty()) {
                    AIShotInfo hint = g_cachedHints[g_hintIndex];
                    cueAngle = hint.angle;
                    shotPower = hint.power;
                    cueSpinX = hint.spinX;
                    cueSpinY = hint.spinY;
                    g_hintTargetBallId = hint.targetBall ? hint.targetBall->id : -1;

                    keyboardAimingActive = true;
                    isAiming = true;
                    if (currentGameState != BREAKING) currentGameState = AIMING;

                    // Automatically call pocket for UI feedback in 8-Ball
                    if (currentGameType == GameType::EIGHT_BALL_MODE && hint.involves8Ball) {
                        if (currentPlayer == 1) calledPocketP1 = hint.pocketIndex;
                        else calledPocketP2 = hint.pocketIndex;
                    }
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            return 0;
        }

        if (canPlayerControl) {
            bool shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            float angleStep = shiftPressed ? 0.05f : 0.01f;
            float powerStep = 0.2f;
            switch (wParam) {
            case VK_LEFT:
                if (currentGameState != SHOT_IN_PROGRESS && currentGameState != AI_THINKING) {
                    cueAngle -= angleStep;
                    if (cueAngle < 0) cueAngle += 2 * PI;
                    if (currentGameState == PLAYER1_TURN || currentGameState == PLAYER2_TURN) currentGameState = AIMING;
                    isAiming = false;
                    isDraggingStick = false;
                    keyboardAimingActive = true;
                    g_hintActive = false; g_cachedHints.clear(); // Break hint
                }
                break;
            case VK_RIGHT:
                if (currentGameState != SHOT_IN_PROGRESS && currentGameState != AI_THINKING) {
                    cueAngle += angleStep;
                    if (cueAngle >= 2 * PI) cueAngle -= 2 * PI;
                    if (currentGameState == PLAYER1_TURN || currentGameState == PLAYER2_TURN) currentGameState = AIMING;
                    isAiming = false;
                    isDraggingStick = false;
                    keyboardAimingActive = true;
                    g_hintActive = false; g_cachedHints.clear(); // Break hint
                }
                break;
            case VK_UP:
                if (currentGameState != SHOT_IN_PROGRESS && currentGameState != AI_THINKING) {
                    shotPower -= powerStep;
                    if (shotPower < 0.0f) shotPower = 0.0f;
                    if (currentGameState == PLAYER1_TURN || currentGameState == PLAYER2_TURN) currentGameState = AIMING;
                    isAiming = true;
                    isDraggingStick = false;
                    keyboardAimingActive = true;
                    g_hintActive = false; g_cachedHints.clear(); // Break hint
                }
                break;
            case VK_DOWN:
                if (currentGameState != SHOT_IN_PROGRESS && currentGameState != AI_THINKING) {
                    shotPower += powerStep;
                    if (shotPower > MAX_SHOT_POWER) shotPower = MAX_SHOT_POWER;
                    if (currentGameState == PLAYER1_TURN || currentGameState == PLAYER2_TURN) currentGameState = AIMING;
                    isAiming = true;
                    isDraggingStick = false;
                    keyboardAimingActive = true;
                    g_hintActive = false; g_cachedHints.clear(); // Break hint
                }
                break;
            case VK_SPACE:
                if ((currentGameState == AIMING || currentGameState == BREAKING || currentGameState == PLAYER1_TURN || currentGameState == PLAYER2_TURN)
                    && currentGameState != SHOT_IN_PROGRESS && currentGameState != AI_THINKING)
                {
                    if (shotPower > 0.15f) {
                        firstHitBallIdThisShot = -1;
                        firstHitTimeThisShot = -1.0f;     // [+] ADD THIS
                        cueHitObjectBallThisShot = false;
                        railHitAfterContact = false;
                        if (!g_soundEffectsMuted) {
                            std::thread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("cue.wav")).detach();
                        }
                        //std::thread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("cue.wav")).detach();
                        ApplyShot(shotPower, cueAngle, cueSpinX, cueSpinY);
                        currentGameState = SHOT_IN_PROGRESS;
                        foulCommitted = false;
                        pocketedThisTurn.clear();
                        shotPower = 0;
                        isAiming = false; isDraggingStick = false;
                        keyboardAimingActive = false;
                        g_hintActive = false; g_cachedHints.clear(); // Break hint
                    }
                }
                break;
            case VK_ESCAPE:
                // [+] NEW (AMENDMENT): Close the centred English-spin popup
                // overlay on Escape. This is the dedicated close action for
                // the popup; right-click on the spin indicator only resets
                // the spin (see WM_RBUTTONDOWN). Runs unconditionally so
                // the popup closes even during its post-release linger
                // window (~1.5s) when the player is not actively aiming.
                // If a drag is in progress, drop it and release mouse
                // capture so the popup disappears cleanly.
                g_spinPopupLingerCounter = 0;
                if (isSettingEnglish) {
                    isSettingEnglish = false;
                    ReleaseCapture();
                }
                InvalidateRect(hwnd, NULL, FALSE); // Force immediate repaint so the popup vanishes this frame

                if ((currentGameState == AIMING || currentGameState == BREAKING) || shotPower > 0 || g_hintActive)
                {
                    shotPower = 0.0f;
                    isAiming = false;
                    isDraggingStick = false;
                    keyboardAimingActive = false;

                    // [+] NEW: Reset Hint State on Escape
                    g_hintActive = false;
                    g_cachedHints.clear();
                    g_hintTargetBallId = -1;

                    if (currentGameState != BREAKING) {
                        // FIX: Check if we need to return to pocket selection state
                        if (currentGameType == GameType::EIGHT_BALL_MODE && IsPlayerOnEightBall(currentPlayer)) {
                            currentGameState = (currentPlayer == 1) ? CHOOSING_POCKET_P1 : CHOOSING_POCKET_P2;
                        }
                        else {
                            currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
                        }
                    }
                    InvalidateRect(hwnd, NULL, FALSE); // Force immediate UI refresh to remove hint glow
                }
                break;
                /*case VK_ESCAPE:
                    if ((currentGameState == AIMING || currentGameState == BREAKING) || shotPower > 0)
                    {
                        shotPower = 0.0f;
                        isAiming = false;
                        isDraggingStick = false;
                        keyboardAimingActive = false;
                        if (currentGameState != BREAKING) {
                            currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
                        }
                    }
                    break;*/
                    // === DEBUG: Press 'T' to set up endgame 8-ball test position ===
            case 'T':
            case 't':
            {
                // Assign ball types to players
                player1Info.assignedType = BallType::SOLID;
                player2Info.assignedType = BallType::STRIPE;
                player1Info.ballsPocketedCount = 6;
                player2Info.ballsPocketedCount = 6;

                // Reset foul/GameOver flags
                foulCommitted = false;
                gameOverMessage = L"";

                // Stop all ball motion and clear pocket states first
                for (auto& b : balls) {
                    b.vx = 0.0f;
                    b.vy = 0.0f;
                    b.rotationAngle = 0.0f;
                    b.rotationAxis = 0.0f;
                    b.isPocketed = false; // will mark pocketed ones below
                }

                // Pocket solids 1..6 (mark as pocketed)
                for (int id = 1; id <= 6; ++id) {
                    for (auto& b : balls) {
                        if (b.id == id) {
                            b.isPocketed = true;
                            // place pocketed balls off-screen or at pocket position if you prefer:
                            b.x = TABLE_RIGHT + 40.0f + (id * 6.0f);
                            b.y = TABLE_TOP - 40.0f;
                        }
                    }
                }

                // Pocket stripes 9..14 (mark as pocketed)
                for (int id = 9; id <= 14; ++id) {
                    for (auto& b : balls) {
                        if (b.id == id) {
                            b.isPocketed = true;
                            b.x = TABLE_RIGHT + 40.0f + (id * 6.0f);
                            b.y = TABLE_BOTTOM + 40.0f;
                        }
                    }
                }

                // Keep on-table: solid id=7, stripe id=15, eight id=8, cue id=0
                // place them near the table center (cluster) and cue behind the kitchen (headstring)
                float centerX = TABLE_LEFT + (TABLE_WIDTH * 0.5f);
                float centerY = RACK_POS_Y; // use rack Y as approximate table center row
                float spacing = BALL_RADIUS * 2.6f; // small separation

                for (auto& b : balls) {
                    if (b.id == 7) {           // one solid left
                        b.isPocketed = false;
                        b.vx = b.vy = 0.0f;
                        b.x = centerX - spacing;
                        b.y = centerY;
                    }
                    else if (b.id == 15) {     // one stripe right
                        b.isPocketed = false;
                        b.vx = b.vy = 0.0f;
                        b.x = centerX + spacing;
                        b.y = centerY;
                    }
                    else if (b.id == 8) {      // 8-ball center
                        b.isPocketed = false;
                        b.vx = b.vy = 0.0f;
                        b.x = centerX;
                        b.y = centerY;
                    }
                    else if (b.id == 0) {      // cue ball behind the kitchen (HEADSTRING_X)
                        b.isPocketed = false;
                        b.vx = b.vy = 0.0f;
                        // place cue behind the headstring, a bit left of it for a natural break shot position
                        b.x = HEADSTRING_X - (TABLE_WIDTH * 0.08f);
                        b.y = centerY;
                    }
                }

                // Ensure current player is Player 1 and set game state so the HUD/UI reflects turn
                currentPlayer = 1;
                currentGameState = PLAYER1_TURN;

                // Force a UI refresh so you see the new state immediately
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            break;
            /*case 'G':
                cheatModeEnabled = !cheatModeEnabled;
                if (cheatModeEnabled)
                    MessageBeep(MB_ICONEXCLAMATION);
                else
                    MessageBeep(MB_OK);
                break;
            default:
                break;
            }
            return 0;*/
            default:
                break;
            }
            return 0;
        }
    }
    return 0;
    case WM_MOUSEMOVE: {
        ptMouse.x = MouseX(lParam);
        ptMouse.y = MouseY(lParam);
        if ((currentGameState == CHOOSING_POCKET_P1 && currentPlayer == 1) ||
            (currentGameState == CHOOSING_POCKET_P2 && currentPlayer == 2 && !isPlayer2AI)) {
            int oldHover = currentlyHoveredPocket;
            currentlyHoveredPocket = -1;
            for (int i = 0; i < 6; ++i) {
                // FIXED: Use correct radius for hover detection
                float hoverRadius = (i == 1 || i == 4) ? MIDDLE_HOLE_VISUAL_RADIUS : CORNER_HOLE_VISUAL_RADIUS;
                if (GetDistanceSq((float)ptMouse.x, (float)ptMouse.y, pocketPositions[i].x, pocketPositions[i].y) < hoverRadius * hoverRadius * 2.25f) {
                    currentlyHoveredPocket = i;
                    break;
                }
            }
            if (oldHover != currentlyHoveredPocket) {
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
        cueBall = GetCueBall();
        if (isDraggingCueBall && cheatModeEnabled && draggingBallId != -1) {
            Ball* ball = GetBallById(draggingBallId);
            if (ball) {
                ball->x = (float)ptMouse.x;
                ball->y = (float)ptMouse.y;
                ball->vx = ball->vy = 0.0f;
            }
            return 0;
        }
        if (!cueBall) return 0;
        if (isDraggingCueBall &&
            ((currentPlayer == 1 && currentGameState == BALL_IN_HAND_P1) ||
                (!isPlayer2AI && currentPlayer == 2 && currentGameState == BALL_IN_HAND_P2) ||
                currentGameState == PRE_BREAK_PLACEMENT))
        {
            bool behindHeadstring = (currentGameState == PRE_BREAK_PLACEMENT);
            cueBall->x = (float)ptMouse.x;
            cueBall->y = (float)ptMouse.y;
            cueBall->vx = cueBall->vy = 0;
        }
        // --- FOOLPROOF FIX: Prevent Mouse Overriding Keyboard Aim ---
        else if ((isAiming || isDraggingStick) &&
            ((currentPlayer == 1 && (currentGameState == AIMING || currentGameState == BREAKING)) ||
                (!isPlayer2AI && currentPlayer == 2 && (currentGameState == AIMING || currentGameState == BREAKING))))
        {
            // Only update angle from mouse if the user is actively dragging with the mouse
            // AND we are NOT currently in keyboard-aiming mode.
            // If the user moves the mouse significantly, we can disable keyboard mode.

            float dx = (float)ptMouse.x - cueBall->x;
            float dy = (float)ptMouse.y - cueBall->y;

            // Calculate potential new angle
            float newMouseAngle = (dx != 0 || dy != 0) ? atan2f(dy, dx) : cueAngle;

            // Threshold to detect intentional mouse movement vs jitter
            // If the mouse angle is significantly different from current cueAngle, assume user switched to mouse.
            float angleDiff = fabsf(newMouseAngle - cueAngle);
            while (angleDiff > PI) angleDiff -= 2 * PI;
            while (angleDiff < -PI) angleDiff += 2 * PI;

            // If the user deliberately moves the mouse (large delta) OR clicks-and-drags (isAiming/isDraggingStick),
            // we respect the mouse. However, if they are just pressing keys, we ignore the mouse position.

            if (!keyboardAimingActive) {
                g_hintActive = false; // [+] FIX: Only break hint if mouse actively taking over

                // Standard mouse behavior
                cueAngle = newMouseAngle;

                float pullDist = GetDistance((float)ptMouse.x, (float)ptMouse.y, aimStartPoint.x, aimStartPoint.y);
                shotPower = std::min(pullDist / 10.0f, MAX_SHOT_POWER);
            }
            else {
                // Keyboard mode is ACTIVE. 
                // We only revert to mouse control if the user CLICKS again (handled in LBUTTONDOWN)
                // or if they drag the stick significantly (handled by isDraggingStick logic usually).
                // For now, do NOTHING here. This prevents the "snap back".
            }
        }
        // --- End Fix ---
        /*else if ((isAiming || isDraggingStick) &&
            ((currentPlayer == 1 && (currentGameState == AIMING || currentGameState == BREAKING)) ||
                (!isPlayer2AI && currentPlayer == 2 && (currentGameState == AIMING || currentGameState == BREAKING))))
        {
            float dx = (float)ptMouse.x - cueBall->x;
            float dy = (float)ptMouse.y - cueBall->y;
            if (dx != 0 || dy != 0) cueAngle = atan2f(dy, dx);
            if (!keyboardAimingActive) {
                float pullDist = GetDistance((float)ptMouse.x, (float)ptMouse.y, aimStartPoint.x, aimStartPoint.y);
                shotPower = std::min(pullDist / 10.0f, MAX_SHOT_POWER);
            }
        }*/
        // [+] FIX: Synchronized allowed game states to include PRE_BREAK_PLACEMENT and BALL_IN_HAND 
        // This ensures the Spin Indicator can be dragged smoothly at the start of a game or after a scratch.
        else if (isSettingEnglish &&
            ((currentPlayer == 1 && (currentGameState == PLAYER1_TURN || currentGameState == AIMING || currentGameState == BREAKING || currentGameState == BALL_IN_HAND_P1 || currentGameState == PRE_BREAK_PLACEMENT)) ||
                (!isPlayer2AI && currentPlayer == 2 && (currentGameState == PLAYER2_TURN || currentGameState == AIMING || currentGameState == BREAKING || currentGameState == BALL_IN_HAND_P2 || currentGameState == PRE_BREAK_PLACEMENT))))
        {
            // [+] NEW: Map drag coordinates to the Popup center if it's visible
            gfx::Vec2 activeCenter = (g_spinPopupLingerCounter > 0) ? g_spinPopupCenter : spinIndicatorCenter;
            float activeRadius = (g_spinPopupLingerCounter > 0) ? SPIN_POPUP_RADIUS : spinIndicatorRadius;

            float dx = (float)ptMouse.x - activeCenter.x;
            float dy = (float)ptMouse.y - activeCenter.y;
            float dist = GetDistance(dx, dy, 0, 0);
            if (dist > activeRadius) { dx *= activeRadius / dist; dy *= activeRadius / dist; }
            cueSpinX = dx / activeRadius;
            cueSpinY = dy / activeRadius;

            // [+] NEW: Keep the linger counter pinned high so the popup
            // stays visible for the entire drag. The render loop won't
            // decrement it because isSettingEnglish is true.
            g_spinPopupLingerCounter = 9999;
            InvalidateRect(hwnd, NULL, FALSE); // Force instant redraw for real-time drag feedback
        }
        else {
        }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        ptMouse.x = MouseX(lParam);
        ptMouse.y = MouseY(lParam);

        // [+] NEW: In network mode, block all input if it's not the local player's turn
        if (gameMode == NETWORK_PLAY && !IsLocalPlayerTurn()) return 0;

        // --- FOOLPROOF FIX: Prioritize Cheat Mode Dragging ---
        // This block is moved to the top. If cheat mode is on and we click a ball,
        // we start dragging and immediately exit the handler. This prevents the
        // CHOOSING_POCKET state from interfering.
        if (cheatModeEnabled) {
            for (Ball& ball : balls) {
                float distSq = GetDistanceSq(ball.x, ball.y, (float)ptMouse.x, (float)ptMouse.y);
                if (distSq <= BALL_RADIUS * BALL_RADIUS * 4) { // Increased hit area for easier grabbing
                    isDraggingCueBall = true; // Re-using this flag for general ball dragging
                    draggingBallId = ball.id;
                    // If we grab the cue ball, we can also enter a placement state
                    if (ball.id == 0) {
                        if (currentPlayer == 1)
                            currentGameState = BALL_IN_HAND_P1;
                        else if (currentPlayer == 2 && !isPlayer2AI)
                            currentGameState = BALL_IN_HAND_P2;
                    }
                    return 0; // IMPORTANT: Exit after starting a drag
                }
            }
        }
        // --- End of Prioritized Cheat Mode Logic ---


        // Pocket selection logic now runs only if cheat mode dragging didn't activate.
        if ((currentGameState == CHOOSING_POCKET_P1 && currentPlayer == 1) ||
            (currentGameState == CHOOSING_POCKET_P2 && currentPlayer == 2 && !isPlayer2AI)) {

            int clickedPocketIndex = -1;
            for (int i = 0; i < 6; ++i) {
                float clickRadius = (i == 1 || i == 4) ? MIDDLE_HOLE_VISUAL_RADIUS : CORNER_HOLE_VISUAL_RADIUS;
                if (GetDistanceSq((float)ptMouse.x, (float)ptMouse.y, pocketPositions[i].x, pocketPositions[i].y) < clickRadius * clickRadius * 2.25f) {
                    clickedPocketIndex = i;
                    break;
                }
            }

            if (clickedPocketIndex != -1) {
                if (currentPlayer == 1) calledPocketP1 = clickedPocketIndex;
                else calledPocketP2 = clickedPocketIndex;
                InvalidateRect(hwnd, NULL, FALSE);
                // Do not return here, allow aiming to start if clicking near cue ball
            }

            Ball* cueBall = GetCueBall();
            int calledPocket = (currentPlayer == 1) ? calledPocketP1 : calledPocketP2;
            if (cueBall && calledPocket != -1 && GetDistanceSq(cueBall->x, cueBall->y, (float)ptMouse.x, (float)ptMouse.y) < BALL_RADIUS * BALL_RADIUS * 25) {
                currentGameState = AIMING;
                pocketCallMessage = L"";
                isAiming = true;
                aimStartPoint = gx::Point2F((float)ptMouse.x, (float)ptMouse.y);
                return 0;
            }
            return 0; // Return here if no aim was initiated
        }

        // The rest of the original WM_LBUTTONDOWN logic follows...
        Ball* cueBall = GetCueBall();
        bool canPlayerClickInteract = ((currentPlayer == 1) || (currentPlayer == 2 && !isPlayer2AI));
        bool canInteractState = (currentGameState == PLAYER1_TURN || currentGameState == PLAYER2_TURN ||
            currentGameState == AIMING || currentGameState == BREAKING ||
            currentGameState == BALL_IN_HAND_P1 || currentGameState == BALL_IN_HAND_P2 ||
            currentGameState == PRE_BREAK_PLACEMENT);

        if (canPlayerClickInteract && canInteractState) {
            float spinDistSq = GetDistanceSq((float)ptMouse.x, (float)ptMouse.y, spinIndicatorCenter.x, spinIndicatorCenter.y);
            // [+] NEW: Check if clicking the small indicator OR the large popup overlay
            bool clickedSmallIndicator = (spinDistSq < spinIndicatorRadius* spinIndicatorRadius * 1.2f);
            bool isPopupVisible = (g_spinPopupLingerCounter > 0 || isSettingEnglish);
            float popupDistSq = GetDistanceSq((float)ptMouse.x, (float)ptMouse.y, g_spinPopupCenter.x, g_spinPopupCenter.y);
            bool clickedPopup = isPopupVisible && (popupDistSq < SPIN_POPUP_RADIUS* SPIN_POPUP_RADIUS);

            if (clickedSmallIndicator || clickedPopup) {
                isSettingEnglish = true;
                g_spinPopupLingerCounter = 9999; // Keep popup visible for drag
                SetCapture(hwndMain);

                // Map coordinates to whichever center was clicked
                gfx::Vec2 activeCenter = clickedPopup ? g_spinPopupCenter : spinIndicatorCenter;
                float activeRadius = clickedPopup ? SPIN_POPUP_RADIUS : spinIndicatorRadius;

                float dx = (float)ptMouse.x - activeCenter.x;
                float dy = (float)ptMouse.y - activeCenter.y;
                float dist = GetDistance(dx, dy, 0, 0);
                if (dist > activeRadius) { dx *= activeRadius / dist; dy *= activeRadius / dist; }
                cueSpinX = dx / activeRadius;
                cueSpinY = dy / activeRadius;

                isAiming = false; isDraggingStick = false; isDraggingCueBall = false;
                InvalidateRect(hwnd, NULL, FALSE); // Force UI update instantly on click
                return 0;
            }
        }

        if (!cueBall) return 0;

        bool isPlacingBall = (currentGameState == BALL_IN_HAND_P1 || currentGameState == BALL_IN_HAND_P2 || currentGameState == PRE_BREAK_PLACEMENT);
        bool isPlayerAllowedToPlace = (isPlacingBall &&
            ((currentPlayer == 1 && currentGameState == BALL_IN_HAND_P1) ||
                (currentPlayer == 2 && !isPlayer2AI && currentGameState == BALL_IN_HAND_P2) ||
                (currentGameState == PRE_BREAK_PLACEMENT)));

        if (isPlayerAllowedToPlace) {
            float distSq = GetDistanceSq(cueBall->x, cueBall->y, (float)ptMouse.x, (float)ptMouse.y);
            if (distSq < BALL_RADIUS * BALL_RADIUS * 9.0f) {
                isDraggingCueBall = true;
                isAiming = false; isDraggingStick = false;
            }
            else {
                bool behindHeadstring = (currentGameState == PRE_BREAK_PLACEMENT);
                if (IsValidCueBallPosition((float)ptMouse.x, (float)ptMouse.y, behindHeadstring)) {
                    cueBall->x = (float)ptMouse.x; cueBall->y = (float)ptMouse.y;
                    cueBall->vx = 0; cueBall->vy = 0;
                    isDraggingCueBall = false;
                    if (currentGameState == PRE_BREAK_PLACEMENT) currentGameState = BREAKING;
                    else if (currentGameState == BALL_IN_HAND_P1) currentGameState = PLAYER1_TURN;
                    else if (currentGameState == BALL_IN_HAND_P2) currentGameState = PLAYER2_TURN;
                    cueAngle = 0.0f;
                }
            }
            return 0;
        }

        bool canAim = ((currentPlayer == 1 && (currentGameState == PLAYER1_TURN || currentGameState == BREAKING)) ||
            (currentPlayer == 2 && !isPlayer2AI && (currentGameState == PLAYER2_TURN || currentGameState == BREAKING)));

        if (canAim) {
            const float stickDrawLength = 150.0f * 1.4f;
            float currentStickAngle = cueAngle + PI;
            gfx::Vec2 currentStickEnd = gx::Point2F(cueBall->x + cosf(currentStickAngle) * stickDrawLength, cueBall->y + sinf(currentStickAngle) * stickDrawLength);
            gfx::Vec2 currentStickTip = gx::Point2F(cueBall->x + cosf(currentStickAngle) * 5.0f, cueBall->y + sinf(currentStickAngle) * 5.0f);
            float distToStickSq = PointToLineSegmentDistanceSq(gx::Point2F((float)ptMouse.x, (float)ptMouse.y), currentStickTip, currentStickEnd);
            float stickClickThresholdSq = 36.0f;
            float distToCueBallSq = GetDistanceSq(cueBall->x, cueBall->y, (float)ptMouse.x, (float)ptMouse.y);
            float cueBallClickRadiusSq = BALL_RADIUS * BALL_RADIUS * 25;
            bool clickedStick = (distToStickSq < stickClickThresholdSq);
            bool clickedCueArea = (distToCueBallSq < cueBallClickRadiusSq);

            if (clickedStick || clickedCueArea) {
                isDraggingStick = clickedStick && !clickedCueArea;
                isAiming = clickedCueArea;
                g_hintActive = false; // Cancel hint on explicit stick click
                aimStartPoint = gx::Point2F((float)ptMouse.x, (float)ptMouse.y);

                //added this newly
                // --- FIX: Reset keyboard flag when mouse aiming starts ---
                keyboardAimingActive = false;
                // ---------------------------------------------------------

                shotPower = 0;
                float dx = (float)ptMouse.x - cueBall->x;
                float dy = (float)ptMouse.y - cueBall->y;
                if (dx != 0 || dy != 0) cueAngle = atan2f(dy, dx);
                if (currentGameState != BREAKING) currentGameState = AIMING;
            }
        }
        return 0;
    }
                       /*case WM_LBUTTONDOWN: {
                           ptMouse.x = MouseX(lParam);
                           ptMouse.y = MouseY(lParam);
                           if ((currentGameState == CHOOSING_POCKET_P1 && currentPlayer == 1) ||
                               (currentGameState == CHOOSING_POCKET_P2 && currentPlayer == 2 && !isPlayer2AI)) {
                               int clickedPocketIndex = -1;
                               for (int i = 0; i < 6; ++i) {
                                   // FIXED: Use correct radius for click detection
                                   float clickRadius = (i == 1 || i == 4) ? MIDDLE_HOLE_VISUAL_RADIUS : CORNER_HOLE_VISUAL_RADIUS;
                                   if (GetDistanceSq((float)ptMouse.x, (float)ptMouse.y, pocketPositions[i].x, pocketPositions[i].y) < clickRadius * clickRadius * 2.25f) {
                                       clickedPocketIndex = i;
                                       break;
                                   }
                               }
                               if (clickedPocketIndex != -1) {
                                   if (currentPlayer == 1) calledPocketP1 = clickedPocketIndex;
                                   else calledPocketP2 = clickedPocketIndex;
                                   InvalidateRect(hwnd, NULL, FALSE);
                                   return 0;
                               }
                               Ball* cueBall = GetCueBall();
                               int calledPocket = (currentPlayer == 1) ? calledPocketP1 : calledPocketP2;
                               if (cueBall && calledPocket != -1 && GetDistanceSq(cueBall->x, cueBall->y, (float)ptMouse.x, (float)ptMouse.y) < BALL_RADIUS * BALL_RADIUS * 25) {
                                   currentGameState = AIMING;
                                   pocketCallMessage = L"";
                                   isAiming = true;
                                   aimStartPoint = gx::Point2F((float)ptMouse.x, (float)ptMouse.y);
                                   return 0;
                               }
                               return 0;
                           }
                           if (cheatModeEnabled) {
                               for (Ball& ball : balls) {
                                   float distSq = GetDistanceSq(ball.x, ball.y, (float)ptMouse.x, (float)ptMouse.y);
                                   if (distSq <= BALL_RADIUS * BALL_RADIUS * 4) {
                                       isDraggingCueBall = true;
                                       draggingBallId = ball.id;
                                       if (ball.id == 0) {
                                           if (currentPlayer == 1)
                                               currentGameState = BALL_IN_HAND_P1;
                                           else if (currentPlayer == 2 && !isPlayer2AI)
                                               currentGameState = BALL_IN_HAND_P2;
                                       }
                                       return 0;
                                   }
                               }
                           }
                           Ball* cueBall = GetCueBall();
                           bool canPlayerClickInteract = ((currentPlayer == 1) || (currentPlayer == 2 && !isPlayer2AI));
                           bool canInteractState = (currentGameState == PLAYER1_TURN || currentGameState == PLAYER2_TURN ||
                               currentGameState == AIMING || currentGameState == BREAKING ||
                               currentGameState == BALL_IN_HAND_P1 || currentGameState == BALL_IN_HAND_P2 ||
                               currentGameState == PRE_BREAK_PLACEMENT);
                           if (canPlayerClickInteract && canInteractState) {
                               float spinDistSq = GetDistanceSq((float)ptMouse.x, (float)ptMouse.y, spinIndicatorCenter.x, spinIndicatorCenter.y);
                               if (spinDistSq < spinIndicatorRadius * spinIndicatorRadius * 1.2f) {
                                   isSettingEnglish = true;
                                   float dx = (float)ptMouse.x - spinIndicatorCenter.x;
                                   float dy = (float)ptMouse.y - spinIndicatorCenter.y;
                                   float dist = GetDistance(dx, dy, 0, 0);
                                   if (dist > spinIndicatorRadius) { dx *= spinIndicatorRadius / dist; dy *= spinIndicatorRadius / dist; }
                                   cueSpinX = dx / spinIndicatorRadius;
                                   cueSpinY = dy / spinIndicatorRadius;
                                   isAiming = false; isDraggingStick = false; isDraggingCueBall = false;
                                   return 0;
                               }
                           }
                           if (!cueBall) return 0;
                           bool isPlacingBall = (currentGameState == BALL_IN_HAND_P1 || currentGameState == BALL_IN_HAND_P2 || currentGameState == PRE_BREAK_PLACEMENT);
                           bool isPlayerAllowedToPlace = (isPlacingBall &&
                               ((currentPlayer == 1 && currentGameState == BALL_IN_HAND_P1) ||
                                   (currentPlayer == 2 && !isPlayer2AI && currentGameState == BALL_IN_HAND_P2) ||
                                   (currentGameState == PRE_BREAK_PLACEMENT)));
                           if (isPlayerAllowedToPlace) {
                               float distSq = GetDistanceSq(cueBall->x, cueBall->y, (float)ptMouse.x, (float)ptMouse.y);
                               if (distSq < BALL_RADIUS * BALL_RADIUS * 9.0f) {
                                   isDraggingCueBall = true;
                                   isAiming = false; isDraggingStick = false;
                               }
                               else {
                                   bool behindHeadstring = (currentGameState == PRE_BREAK_PLACEMENT);
                                   if (IsValidCueBallPosition((float)ptMouse.x, (float)ptMouse.y, behindHeadstring)) {
                                       cueBall->x = (float)ptMouse.x; cueBall->y = (float)ptMouse.y;
                                       cueBall->vx = 0; cueBall->vy = 0;
                                       isDraggingCueBall = false;
                                       if (currentGameState == PRE_BREAK_PLACEMENT) currentGameState = BREAKING;
                                       else if (currentGameState == BALL_IN_HAND_P1) currentGameState = PLAYER1_TURN;
                                       else if (currentGameState == BALL_IN_HAND_P2) currentGameState = PLAYER2_TURN;
                                       cueAngle = 0.0f;
                                   }
                               }
                               return 0;
                           }
                           bool canAim = ((currentPlayer == 1 && (currentGameState == PLAYER1_TURN || currentGameState == BREAKING)) ||
                               (currentPlayer == 2 && !isPlayer2AI && (currentGameState == PLAYER2_TURN || currentGameState == BREAKING)));
                           if (canAim) {
                               const float stickDrawLength = 150.0f * 1.4f;
                               float currentStickAngle = cueAngle + PI;
                               gfx::Vec2 currentStickEnd = gx::Point2F(cueBall->x + cosf(currentStickAngle) * stickDrawLength, cueBall->y + sinf(currentStickAngle) * stickDrawLength);
                               gfx::Vec2 currentStickTip = gx::Point2F(cueBall->x + cosf(currentStickAngle) * 5.0f, cueBall->y + sinf(currentStickAngle) * 5.0f);
                               float distToStickSq = PointToLineSegmentDistanceSq(gx::Point2F((float)ptMouse.x, (float)ptMouse.y), currentStickTip, currentStickEnd);
                               float stickClickThresholdSq = 36.0f;
                               float distToCueBallSq = GetDistanceSq(cueBall->x, cueBall->y, (float)ptMouse.x, (float)ptMouse.y);
                               float cueBallClickRadiusSq = BALL_RADIUS * BALL_RADIUS * 25;
                               bool clickedStick = (distToStickSq < stickClickThresholdSq);
                               bool clickedCueArea = (distToCueBallSq < cueBallClickRadiusSq);
                               if (clickedStick || clickedCueArea) {
                                   isDraggingStick = clickedStick && !clickedCueArea;
                                   isAiming = clickedCueArea;
                                   aimStartPoint = gx::Point2F((float)ptMouse.x, (float)ptMouse.y);
                                   shotPower = 0;
                                   float dx = (float)ptMouse.x - cueBall->x;
                                   float dy = (float)ptMouse.y - cueBall->y;
                                   if (dx != 0 || dy != 0) cueAngle = atan2f(dy, dx);
                                   if (currentGameState != BREAKING) currentGameState = AIMING;
                               }
                           }
                           return 0;
                       }*/
    case WM_LBUTTONUP: {
        // --- Cheat-mode pocket processing ---
               // --- Glitch #3 Fix: Atomic Cheat-Mode Pocket Processing ---
        if (cheatModeEnabled && draggingBallId != -1) {
            Ball* b = GetBallById(draggingBallId);
            if (b) {
                // Check all 6 pockets
                for (int p = 0; p < 6; ++p) {
                    // Use the precise mask test
                    if (IsBallTouchingPocketMask_D2D(*b, p)) {
                        // Call the atomic handler function.
                        // This function handles the sound, score, ball count,
                        // and re-rack logic all in one safe, atomic call.
                        HandleCheatDropPocket(b, p);

                        // Break the pocket loop *immediately* to prevent
                        // the ball from being pocketed in two places at once.
                        break;
                    }
                }
            } // End if (b)

            // Reset dragging state regardless of pocketing
            draggingBallId = -1;
            isDraggingCueBall = false;
            // We DO NOT return. Allow standard LBUTTONUP logic to run
            // (which will reset isAiming, isDraggingStick, etc.)
        } // --- End Glitch #3 Fix ---

        // --- Standard Mouse Release Logic (Aiming, Placement, English) ---
        // (This is the code you provided, placed *after* the cheat mode block)

        ptMouse.x = MouseX(lParam);
        ptMouse.y = MouseY(lParam);
        Ball* cueBall = GetCueBall(); // Re-get cueBall pointer just in case

        // Handle release after aiming/dragging stick
        if ((isAiming || isDraggingStick) &&
            ((currentPlayer == 1 && (currentGameState == AIMING || currentGameState == BREAKING)) ||
                (!isPlayer2AI && currentPlayer == 2 && (currentGameState == AIMING || currentGameState == BREAKING))))
        {
            bool wasAiming = isAiming; // Store state before resetting
            bool wasDraggingStick = isDraggingStick;
            isAiming = false; isDraggingStick = false; // Reset flags

            if (shotPower > 0.15f) { // Only shoot if there's power
                if (currentGameState != AI_THINKING) { // Don't allow human shot during AI thinking
                    firstHitBallIdThisShot = -1; 
                    firstHitTimeThisShot = -1.0f;     // [+] ADD THIS
                    cueHitObjectBallThisShot = false; railHitAfterContact = false;
                    if (!g_soundEffectsMuted) {
                        PlayGameSound(IDR_WAV_CUE);
                        //std::thread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("cue.wav")).detach();
                    }
                    ApplyShot(shotPower, cueAngle, cueSpinX, cueSpinY);
                    currentGameState = SHOT_IN_PROGRESS;
                    foulCommitted = false; pocketedThisTurn.clear();

                    // [+] NEW: In 8-Ball network mode, sync the called pocket
                    if (gameMode == NETWORK_PLAY &&
                        currentGameType == GameType::EIGHT_BALL_MODE) {
                        int called = (currentPlayer == 1) ?
                            calledPocketP1 : calledPocketP2;
                        NetSendPocketCall(called);
                    }
                }
            }
            else if (currentGameState != AI_THINKING) { // If no power, revert state (unless AI thinking)
                if (currentGameState != BREAKING) { // Don't revert BREAKING state just by clicking
                    // FIX: Check if we need to return to pocket selection state
                    if (currentGameType == GameType::EIGHT_BALL_MODE && IsPlayerOnEightBall(currentPlayer)) {
                        currentGameState = (currentPlayer == 1) ? CHOOSING_POCKET_P1 : CHOOSING_POCKET_P2;
                    }
                    else { // Otherwise, go back to standard turn state
                        currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
                    }
                    if (currentPlayer == 2 && isPlayer2AI) aiTurnPending = false; // Cancel pending AI turn if human reverted
                }
            }
            shotPower = 0; // Reset shot power after release
        }

        // Handle release after dragging cue ball for placement
        if (isDraggingCueBall) { // Note: This flag is now ONLY used for cue ball placement, not cheat dragging
            isDraggingCueBall = false;
            bool isPlacingState = (currentGameState == BALL_IN_HAND_P1 || currentGameState == BALL_IN_HAND_P2 || currentGameState == PRE_BREAK_PLACEMENT);
            bool isPlayerAllowed = (isPlacingState &&
                ((currentPlayer == 1 && currentGameState == BALL_IN_HAND_P1) ||
                    (currentPlayer == 2 && !isPlayer2AI && currentGameState == BALL_IN_HAND_P2) ||
                    (currentGameState == PRE_BREAK_PLACEMENT && (currentPlayer == 1 || !isPlayer2AI)) // Allow human P1/P2 in PRE_BREAK
                    ));

            if (isPlayerAllowed && cueBall) {
                bool behindHeadstring = (currentGameState == PRE_BREAK_PLACEMENT);
                if (IsValidCueBallPosition(cueBall->x, cueBall->y, behindHeadstring)) {
                    // Valid placement, finalize state
                    if (currentGameState == PRE_BREAK_PLACEMENT) {
                        currentGameState = BREAKING; // Ready to aim the break
                        // [+] NEW: Sync cue ball position to opponent
                        if (gameMode == NETWORK_PLAY)
                            NetSendCueBallPos(cueBall->x, cueBall->y);
                    }
                    else if (currentGameState == BALL_IN_HAND_P1) {
                        currentGameState = PLAYER1_TURN;
                        if (gameMode == NETWORK_PLAY)
                            NetSendCueBallPos(cueBall->x, cueBall->y);
                    }
                    else if (currentGameState == BALL_IN_HAND_P2) {
                        currentGameState = PLAYER2_TURN;
                        if (gameMode == NETWORK_PLAY)
                            NetSendCueBallPos(cueBall->x, cueBall->y);
                    }
                    cueAngle = 0.0f; // Reset aim angle after placement

                    // After placing ball-in-hand, check if player is now on the 8-ball
                    if (currentGameState == PLAYER1_TURN || currentGameState == PLAYER2_TURN)
                    {
                        if (currentGameType == GameType::EIGHT_BALL_MODE) {
                            CheckAndTransitionToPocketChoice(currentPlayer);
                        }
                    }
                }
                else {
                    // Invalid placement - ideally, the visual indicator already showed this.
                    // You might want to force the ball back to a default valid spot here,
                    // or just leave it where it is and rely on the visual cue.
                    // For simplicity, we leave it, assuming the player saw the red indicator.
                }
            }
        }

        // Handle release after setting english
        if (isSettingEnglish) {
            isSettingEnglish = false;
            // [+] NEW: Release mouse capture and set the linger counter
            // to ~1.5 seconds (90 frames @ 60fps) so the popup stays
            // visible briefly after release. This makes a quick single
            // click also visible. After ~1.5s with no further
            // interaction the counter hits 0 and the popup disappears.
            ReleaseCapture();
            g_spinPopupLingerCounter = 90;
            InvalidateRect(hwnd, NULL, FALSE);
        }

        return 0; // Standard return for message handled
    } // End WM_LBUTTONUP case
    // FOOLPROOF FIX: Handle ONLY the UP event to prevent double-firing
    // --- GUARANTEED FIX: Handle Mouse Down instead of Up ---
    case WM_RBUTTONDOWN:
    {
        int x = MouseX(lParam);
        int y = MouseY(lParam);

        // --- FEATURE ADDITION: Right-Click to Reset English Spin ---
// Check if the right-click occurred within the bounds of the Spin Indicator.
// [+] AMENDMENT: Right-click on the spin indicator now ONLY resets
// the small spin indicator to (0, 0). It does NOT close the
// centred popup overlay — that is handled by pressing Escape
// (see WM_KEYDOWN VK_ESCAPE). The drag state (isSettingEnglish) is
// intentionally left untouched so a right-click during a drag
// merely recentres the dot; the drag continues and the next
// mouse-move updates the spin again.
        if (GetDistanceSq((float)x, (float)y, spinIndicatorCenter.x, spinIndicatorCenter.y) <= (spinIndicatorRadius * spinIndicatorRadius)) {
            cueSpinX = 0.0f;
            cueSpinY = 0.0f;
            InvalidateRect(hwnd, NULL, FALSE); // Force redraw to show centered dot
            return 0; // Consume the message
        }

        // Only require Debug Mode (do NOT require Kibitzer). Use the exact pocket radius
        if (cheatModeEnabled) {
            bool clickedPocket = false;
            for (int i = 0; i < 6; ++i) {
                // Use the actual hole radius for hit-testing (no padding).
                float pocketRadius = (i == 1 || i == 4) ? MIDDLE_HOLE_VISUAL_RADIUS : CORNER_HOLE_VISUAL_RADIUS;

                if (GetDistanceSq((float)x, (float)y, pocketPositions[i].x, pocketPositions[i].y) < pocketRadius * pocketRadius) {
                    clickedPocket = true;
                    break;
                }
            }

            if (clickedPocket) {
                DebugReturnLastBall(); // Call the silent undo function
                InvalidateRect(hwnd, NULL, FALSE); // Force immediate redraw
                return 0;
            }
        }
        break;
    }
    case WM_DESTROY:
        // Correctly stops the music and cleans up resources on exit.
        NetDisconnect();  // [+] NEW: Gracefully close network connection
        StopMidi();
        SaveSettings();
        PostQuitMessage(0);
        return 0;
        /*isMusicPlaying = false;
        if (midiDeviceID != 0) {
            mciSendCommand(midiDeviceID, MCI_CLOSE, 0, NULL);
            midiDeviceID = 0;
            SaveSettings();
        }
        PostQuitMessage(0);
        return 0;*/
    default:
        return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

} // namespace app
