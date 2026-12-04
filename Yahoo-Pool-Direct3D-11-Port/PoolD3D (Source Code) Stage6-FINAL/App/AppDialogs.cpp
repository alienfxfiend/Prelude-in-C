// =============================================================================
//  AppDialogs.cpp - PORTED from your V76 source (window/dialog/splash code). Bodies are the original text; the only edits
//  are marked `// PORT:`. Game state names resolve to AppGlobals.h (references into the new objects).
// =============================================================================
#include "AppGlobals.h"
#include "Win32Prelude.h"

namespace app {
using namespace pool;
using gx::ColorF;
using net::NR_NONE; using net::NR_HOST; using net::NR_CLIENT;

INT_PTR CALLBACK EditNamesDialogProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_INITDIALOG:
    {
        // Populate the text fields with the current global names
        SetDlgItemText(hDlg, IDC_EDIT_P1_NAME, g_player1Name.c_str());
        SetDlgItemText(hDlg, IDC_EDIT_P2_NAME, g_player2Name.c_str());
        SetDlgItemText(hDlg, IDC_EDIT_AI1_NAME, g_ai1Name.c_str()); // [+] CPU P1
        SetDlgItemText(hDlg, IDC_EDIT_AI_NAME, g_aiName.c_str());   // CPU P2
        return (INT_PTR)TRUE;
    }
    case WM_COMMAND:
    {
        switch (LOWORD(wParam)) {
        case IDOK:
        {
            // Retrieve the new names from the text fields and update the global variables
            wchar_t buffer[256];
            GetDlgItemText(hDlg, IDC_EDIT_P1_NAME, buffer, 256);
            g_player1Name = buffer;
            GetDlgItemText(hDlg, IDC_EDIT_P2_NAME, buffer, 256);
            g_player2Name = buffer;
            GetDlgItemText(hDlg, IDC_EDIT_AI1_NAME, buffer, 256); // [+] CPU P1
            g_ai1Name = buffer;
            GetDlgItemText(hDlg, IDC_EDIT_AI_NAME, buffer, 256);
            g_aiName = buffer;

            // If names are empty, reset to default
            if (g_player1Name.empty()) g_player1Name = L"Anti-Deluvian™";
            if (g_player2Name.empty()) g_player2Name = L"NetBurst-Hex™";
            if (g_ai1Name.empty()) g_ai1Name = L"Johnny Cache"; // [+] CPU P1
            if (g_aiName.empty()) g_aiName = L"Virtus Pro™";

            EndDialog(hDlg, IDOK);
            return (INT_PTR)TRUE;
        }
        case IDCANCEL:
            EndDialog(hDlg, IDCANCEL);
            return (INT_PTR)TRUE;
        }
    }
    break;
    }
    return (INT_PTR)FALSE;
}

// [+] NEW: Network Setup Dialog Procedure
INT_PTR CALLBACK NetworkSetupDlgProc(HWND hDlg, UINT message,
    WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_INITDIALOG: {
        // Default: Host mode, default port 5150
        CheckRadioButton(hDlg, IDC_RADIO_NET_HOST, IDC_RADIO_NET_CLIENT,
            IDC_RADIO_NET_HOST);

        // [+] NEW: Auto-detect the local IP address to make hosting easier
        std::wstring detectedIP = L"127.0.0.1";
        char hostName[256];
        if (gethostname(hostName, sizeof(hostName)) == 0) {
            struct addrinfo hints = {};
            hints.ai_family = AF_INET; // IPv4 only
            struct addrinfo* res = nullptr;
            if (getaddrinfo(hostName, nullptr, &hints, &res) == 0) {
                for (struct addrinfo* ptr = res; ptr != nullptr; ptr = ptr->ai_next) {
                    sockaddr_in* sockAddr = reinterpret_cast<sockaddr_in*>(ptr->ai_addr);
                    char ipStr[INET_ADDRSTRLEN];
                    if (inet_ntop(AF_INET, &sockAddr->sin_addr, ipStr, sizeof(ipStr)) != nullptr) {
                        // Skip loopback (127.0.0.1), we want the actual LAN IP
                        if (strcmp(ipStr, "127.0.0.1") != 0) {
                            detectedIP = std::wstring(ipStr, ipStr + strlen(ipStr));
                            break;
                        }
                    }
                }
                freeaddrinfo(res);
            }
        }
        SetDlgItemText(hDlg, IDC_EDIT_NET_IP, detectedIP.c_str());

        SetDlgItemInt(hDlg, IDC_EDIT_NET_PORT, g_netPort, FALSE);
        SetDlgItemText(hDlg, IDC_EDIT_NET_PASSWORD, g_netPassword.c_str());
        SetDlgItemText(hDlg, IDC_STATIC_NET_STATUS,
            NetStatus().c_str());

        // Disable IP edit when Host is selected
        EnableWindow(GetDlgItem(hDlg, IDC_EDIT_NET_IP), FALSE);

        // Center on screen
        RECT rc; GetWindowRect(hDlg, &rc);
        int sw = GetSystemMetrics(SM_CXSCREEN);
        int sh = GetSystemMetrics(SM_CYSCREEN);
        SetWindowPos(hDlg, HWND_TOP,
            (sw - (rc.right - rc.left)) / 2,
            (sh - (rc.bottom - rc.top)) / 2,
            0, 0, SWP_NOSIZE | SWP_NOZORDER);
        return (INT_PTR)TRUE;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_RADIO_NET_HOST:
            EnableWindow(GetDlgItem(hDlg, IDC_EDIT_NET_IP), FALSE);
            return (INT_PTR)TRUE;
        case IDC_RADIO_NET_CLIENT:
            EnableWindow(GetDlgItem(hDlg, IDC_EDIT_NET_IP), TRUE);
            return (INT_PTR)TRUE;

        case IDC_BTN_NET_CONNECT: {
            // Disconnect any existing session first
            if (NetConnected()) NetDisconnect();

            wchar_t buf[256];
            GetDlgItemText(hDlg, IDC_EDIT_NET_PASSWORD, buf, 256);
            g_netPassword = buf;

            BOOL ok;
            UINT portVal = GetDlgItemInt(hDlg, IDC_EDIT_NET_PORT, &ok, FALSE);
            if (!ok || portVal == 0 || portVal > 65535) {
                MessageBox(hDlg, L"Invalid port number (1–65535).",
                    L"Network Error", MB_OK | MB_ICONWARNING);
                return (INT_PTR)TRUE;
            }
            g_netPort = static_cast<uint16_t>(portVal);

            bool isHost = (IsDlgButtonChecked(hDlg, IDC_RADIO_NET_HOST)
                == BST_CHECKED);

            if (isHost) {
                if (NetStartHost(g_netPort, g_netPassword)) {
                    SetDlgItemText(hDlg, IDC_STATIC_NET_STATUS,
                        NetStatus().c_str());
                }
                else {
                    SetDlgItemText(hDlg, IDC_STATIC_NET_STATUS,
                        L"Failed to start hosting. Check port.");
                }
            }
            else {
                GetDlgItemText(hDlg, IDC_EDIT_NET_IP, buf, 256);
                std::wstring wsIP(buf);
                // [+] FIX: Explicitly convert wchar_t to char to avoid C4244 narrowing warnings
                std::string ip;
                ip.reserve(wsIP.length());
                for (size_t i = 0; i < wsIP.length(); ++i) {
                    ip.push_back(static_cast<char>(wsIP[i]));
                }

                if (NetStartClient(ip, g_netPort, g_netPassword)) {
                    SetDlgItemText(hDlg, IDC_STATIC_NET_STATUS,
                        NetStatus().c_str());
                }
                else {
                    SetDlgItemText(hDlg, IDC_STATIC_NET_STATUS,
                        L"Failed to create socket.");
                }
            }
            return (INT_PTR)TRUE;
        }

        case IDOK:
            if (NetConnected() && !NetAuthDone()) {
                MessageBox(hDlg,
                    L"Connection is not yet authenticated. "
                    L"Please wait for the opponent to connect "
                    L"and authenticate, or click Cancel.",
                    L"Network — Not Ready",
                    MB_OK | MB_ICONWARNING);
                return (INT_PTR)TRUE;
            }
            if (!NetConnected()) {
                MessageBox(hDlg,
                    L"No active network connection. "
                    L"Click \"Start / Connect\" first.",
                    L"Network — Not Connected",
                    MB_OK | MB_ICONWARNING);
                return (INT_PTR)TRUE;
            }
            EndDialog(hDlg, IDOK);
            return (INT_PTR)TRUE;

        case IDCANCEL:
            // If connected but user cancels, tear down
            if (NetConnected() && !NetAuthDone())
                NetDisconnect();
            EndDialog(hDlg, IDCANCEL);
            return (INT_PTR)TRUE;
        }
        break;
    }
    return (INT_PTR)FALSE;
}
// [+] END: Network Setup Dialog Procedure

// --- NEW Dialog Procedure ---
INT_PTR CALLBACK NewGameDialogProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) {
    static int s_scrollPos = 0; // Remembers our scrollbar position

    // Helper lambda to update the statistics text fields
    auto UpdateStatsDisplay = [hDlg]() {
        wchar_t buffer[128];
        // P1 vs AI stats
        swprintf_s(buffer, L"P1: %d W / %d L (vs AI)", g_stats.p1_wins, g_stats.p1_losses);
        SetDlgItemText(hDlg, IDC_STATS_P1, buffer);
        // P2 (Human vs Human) stats
        swprintf_s(buffer, L"2P: %d Games Played", g_stats.human_vs_human_games);
        SetDlgItemText(hDlg, IDC_STATS_2P, buffer);
        // AI vs P1 stats
        swprintf_s(buffer, L"AI: %d W / %d L (vs P1)", g_stats.ai_wins, g_stats.p1_wins);
        SetDlgItemText(hDlg, IDC_STATS_AI, buffer);
    };

    // --- NEW: Helper lambda to enable/disable controls based on game mode ---
    auto UpdateControlStates = [hDlg]() {
        int selectedGameModeIndex = (int)SendMessage(GetDlgItem(hDlg, IDC_COMBO_GAMEMODE), CB_GETCURSEL, 0, 0);
        // CORRECTED for 3 modes: 0=8Ball, 1=9Ball, 2=StraightPool
        GameType selectedGameType = static_cast<GameType>(selectedGameModeIndex);
        bool isCPUGame = IsDlgButtonChecked(hDlg, IDC_RADIO_CPU) == BST_CHECKED;
        bool isPractice = IsDlgButtonChecked(hDlg, IDC_CHECK_PRACTICE) == BST_CHECKED;
        bool isDemo = IsDlgButtonChecked(hDlg, IDC_CHECK_DEMO) == BST_CHECKED;

        // --- NEW: Enable/Disable Straight Pool Score Controls ---
        // --- MODIFIED: Enable/Disable Straight Pool Score Controls (Only for Straight Pool) ---
        bool enableStraightPoolOptions = (selectedGameType == GameType::STRAIGHT_POOL);
        EnableWindow(GetDlgItem(hDlg, IDC_STATIC_BALLS_WIN), enableStraightPoolOptions);
        EnableWindow(GetDlgItem(hDlg, IDC_EDIT_BALLS_WIN), enableStraightPoolOptions);

        // Mutually exclusive modes        
        // [+] NEW: Network Play disables Practice, Demo, AI, and Break controls
        bool isNetwork = IsDlgButtonChecked(hDlg, IDC_RADIO_NETWORK) == BST_CHECKED;
        EnableWindow(GetDlgItem(hDlg, IDC_CHECK_PRACTICE), !isDemo && !isNetwork);
        EnableWindow(GetDlgItem(hDlg, IDC_CHECK_DEMO), !isPractice && !isNetwork);
        EnableWindow(GetDlgItem(hDlg, IDC_BTN_NETCONFIG), isNetwork);

        if (isPractice) EnableWindow(GetDlgItem(hDlg, IDC_CHECK_DEMO), FALSE);
        else EnableWindow(GetDlgItem(hDlg, IDC_CHECK_DEMO), TRUE);

        // Disable Player Type config if Practice, Demo, or Network
        EnableWindow(GetDlgItem(hDlg, IDC_RADIO_2P), !isPractice && !isDemo);
        EnableWindow(GetDlgItem(hDlg, IDC_RADIO_CPU), !isPractice && !isDemo);
        EnableWindow(GetDlgItem(hDlg, IDC_RADIO_NETWORK), !isPractice && !isDemo);

        // AI options apply to CPU play and Demo mode
        bool enableAIOptions = (isCPUGame || isDemo) && !isPractice && !isNetwork;
        EnableWindow(GetDlgItem(hDlg, IDC_GROUP_AI), enableAIOptions);
        EnableWindow(GetDlgItem(hDlg, IDC_RADIO_EASY), enableAIOptions);
        EnableWindow(GetDlgItem(hDlg, IDC_RADIO_MEDIUM), enableAIOptions);
        EnableWindow(GetDlgItem(hDlg, IDC_RADIO_HARD), enableAIOptions);
        EnableWindow(GetDlgItem(hDlg, IDC_RADIO_CPU_BREAK), enableAIOptions);
        EnableWindow(GetDlgItem(hDlg, IDC_RADIO_P1_BREAK), enableAIOptions);
        EnableWindow(GetDlgItem(hDlg, IDC_RADIO_FLIP_BREAK), enableAIOptions);

        // [+] NEW: In Network mode, disable name editing and sprite selection for P2
        // (P2 name is set to the remote opponent's name from the network)
        if (isNetwork) {
            EnableWindow(GetDlgItem(hDlg, IDC_COMBO_P2_SPRITE), FALSE);
        }
        else {
            EnableWindow(GetDlgItem(hDlg, IDC_COMBO_P2_SPRITE), TRUE);
        }

        // Straight Pool doesn't use AI difficulty related to 8-ball strategy,
        // but we keep the difficulty selection enabled for general AI behavior (like shot selection accuracy).
        // Break modes are also relevant for who breaks.
    };


    // Deterministic New Game dialog scrollbar.
    // Do NOT use WS_VSCROLL on the dialog itself. The dialog manager can recalc/hide
    // a native non-client scrollbar during creation/theme/layout passes.
    // This child scrollbar is a real control: visible 100% of the time, disabled
    // when no scrolling is needed, enabled only if the client becomes shorter.
    auto ForceNewGameVScroll = [hDlg]() {
        HWND hScroll = GetDlgItem(hDlg, IDC_NEWGAME_VSCROLL);
        if (!hScroll) return;

        RECT rcClient{};
        GetClientRect(hDlg, &rcClient);

        const int clientWidth = static_cast<int>(rcClient.right - rcClient.left);
        const int clientHeight = static_cast<int>(rcClient.bottom - rcClient.top);
        const int cxScroll = GetSystemMetrics(SM_CXVSCROLL);

        SetWindowPos(
            hScroll,
            HWND_TOP,
            std::max(0, clientWidth - cxScroll),
            0,
            cxScroll,
            clientHeight,
            SWP_NOACTIVATE | SWP_SHOWWINDOW
        );

        // [+] FIX: Updated content height to match the enlarged 350x270 dialog
        RECT rcContent = { 0, 0, 0, 350 };
        MapDialogRect(hDlg, &rcContent);

        const int contentHeight = std::max(1, static_cast<int>(rcContent.bottom));
        const int pageHeight = std::max(1, clientHeight);
        const int maxScrollPos = std::max(0, contentHeight - pageHeight);

        s_scrollPos = std::max(0, std::min(s_scrollPos, maxScrollPos));

        SCROLLINFO si{};
        si.cbSize = sizeof(si);
        si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL;
        si.nMin = 0;
        si.nMax = contentHeight - 1; // Important: nMax is inclusive.
        si.nPage = (UINT)pageHeight;
        si.nPos = s_scrollPos;

        SetScrollInfo(hScroll, SB_CTL, &si, TRUE);

        // Disabled when not needed, but still visible.
        EnableWindow(hScroll, maxScrollPos > 0);
        ShowWindow(hScroll, SW_SHOWNA);
        InvalidateRect(hScroll, NULL, TRUE);
    };

    switch (message) {
    case WM_INITDIALOG:
    {
        ForceNewGameVScroll();

        // [+] FOOLPROOF FIX: Load Previews for the Owner-Drawn ImageBoxes just once
        for (int i = 0; i < 24; ++i) {
            if (!g_pDialogPreviewBitmaps[i]) {
                HRSRC hRes = FindResource(GetModuleHandle(NULL), MAKEINTRESOURCE(IDB_SPRITE_01 + i), L"PNG");
                if (hRes) {
                    DWORD size = SizeofResource(GetModuleHandle(NULL), hRes);
                    HGLOBAL hMem = LoadResource(GetModuleHandle(NULL), hRes);
                    void* pData = LockResource(hMem);
                    HGLOBAL hBuffer = GlobalAlloc(GMEM_MOVEABLE, size);
                    if (hBuffer) {
                        void* pBuffer = GlobalLock(hBuffer);
                        CopyMemory(pBuffer, pData, size);
                        IStream* pStream = NULL;
                        if (SUCCEEDED(CreateStreamOnHGlobal(hBuffer, FALSE, &pStream))) {
                            Gdiplus::Bitmap* tmp = Gdiplus::Bitmap::FromStream(pStream);
                            if (tmp && tmp->GetLastStatus() == Gdiplus::Ok) {
                                // [+] FIX: GDI+ is lazy-loading. We MUST draw it to a new memory-backed Bitmap
                                // before we free the stream, otherwise it goes blank!
                                g_pDialogPreviewBitmaps[i] = new Gdiplus::Bitmap(tmp->GetWidth(), tmp->GetHeight(), PixelFormat32bppARGB);
                                Gdiplus::Graphics g(g_pDialogPreviewBitmaps[i]);
                                g.DrawImage(tmp, 0, 0, tmp->GetWidth(), tmp->GetHeight());
                            }
                            delete tmp;
                            pStream->Release();
                        }
                        GlobalUnlock(hBuffer);
                        GlobalFree(hBuffer);
                    }
                }
            }
        }

        // [+] NEW: Populate the ComboBoxes with Sprite Options
        for (int i = 0; i < 24; ++i) {
            std::wstring name = L"Sprite " + std::to_wstring(i + 1);
            SendDlgItemMessage(hDlg, IDC_COMBO_P1_SPRITE, CB_ADDSTRING, 0, (LPARAM)name.c_str());
            SendDlgItemMessage(hDlg, IDC_COMBO_P2_SPRITE, CB_ADDSTRING, 0, (LPARAM)name.c_str());
        }
        SendDlgItemMessage(hDlg, IDC_COMBO_P1_SPRITE, CB_SETCURSEL, g_p1SpriteIndex, 0);
        SendDlgItemMessage(hDlg, IDC_COMBO_P2_SPRITE, CB_SETCURSEL, g_p2SpriteIndex, 0);

        // [+] FIX: Force the picture boxes to render their previews immediately on startup
        InvalidateRect(GetDlgItem(hDlg, IDC_PIC_P1_SPRITE), NULL, TRUE);
        InvalidateRect(GetDlgItem(hDlg, IDC_PIC_P2_SPRITE), NULL, TRUE);

        // --- ACTION 4: Center Dialog Box (Always On Screen) ---
        // [+] FIX: Ignore the parent window position completely to guarantee 
        // dead-center placement even when opened mid-game via F2.
        RECT rcDlg;
        GetWindowRect(hDlg, &rcDlg);
        int dlgWidth = rcDlg.right - rcDlg.left;
        int dlgHeight = rcDlg.bottom - rcDlg.top;

        int screenWidth = GetSystemMetrics(SM_CXSCREEN);
        int screenHeight = GetSystemMetrics(SM_CYSCREEN);

        int xPos = (screenWidth - dlgWidth) / 2;
        int yPos = (screenHeight - dlgHeight) / 2;

        SetWindowPos(hDlg, HWND_TOP, xPos, yPos, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        // --- End Centering Code ---

        // [+] NEW: Set the Dialog Icon (Small and Big)
        // This puts the app icon in the top-left corner of the dialog title bar
        HICON hIcon = LoadIcon((HINSTANCE)GetWindowLongPtr(hDlg, GWLP_HINSTANCE), MAKEINTRESOURCE(IDI_ICON1));
        SendMessage(hDlg, WM_SETICON, ICON_SMALL, (LPARAM)hIcon);
        SendMessage(hDlg, WM_SETICON, ICON_BIG, (LPARAM)hIcon);

        // --- Populate Game Mode ComboBox ---
        HWND hGameModeCombo = GetDlgItem(hDlg, IDC_COMBO_GAMEMODE);
        SendMessage(hGameModeCombo, CB_ADDSTRING, 0, (LPARAM)gameTypeNames[0]); // 8-Ball
        SendMessage(hGameModeCombo, CB_ADDSTRING, 0, (LPARAM)gameTypeNames[1]); // 9-Ball
        SendMessage(hGameModeCombo, CB_ADDSTRING, 0, (LPARAM)gameTypeNames[2]); // Straight Pool
        SendMessage(hGameModeCombo, CB_SETCURSEL, (WPARAM)currentGameType, 0);   // Set initial selection

        // Set initial state based on current global settings (or defaults)
        CheckRadioButton(hDlg, IDC_RADIO_2P, IDC_RADIO_CPU, (gameMode == HUMAN_VS_HUMAN) ? IDC_RADIO_2P : IDC_RADIO_CPU);
        // [+] NEW: Add Network Play as a third radio option
        if (gameMode == NETWORK_PLAY) {
            CheckRadioButton(hDlg, IDC_RADIO_2P, IDC_RADIO_NETWORK, IDC_RADIO_NETWORK);
        }

        // Set initial AI difficulty (will be enabled/disabled by UpdateControlStates)
        CheckRadioButton(hDlg, IDC_RADIO_EASY, IDC_RADIO_HARD,
            (aiDifficulty == EASY) ? IDC_RADIO_EASY : ((aiDifficulty == MEDIUM) ? IDC_RADIO_MEDIUM : IDC_RADIO_HARD));

        // Enable/Disable AI group based on initial mode
        EnableWindow(GetDlgItem(hDlg, IDC_GROUP_AI), gameMode == HUMAN_VS_AI);
        EnableWindow(GetDlgItem(hDlg, IDC_RADIO_EASY), gameMode == HUMAN_VS_AI);
        EnableWindow(GetDlgItem(hDlg, IDC_RADIO_MEDIUM), gameMode == HUMAN_VS_AI);
        EnableWindow(GetDlgItem(hDlg, IDC_RADIO_HARD), gameMode == HUMAN_VS_AI);

        // Set initial state for Opening Break Mode
        CheckRadioButton(hDlg, IDC_RADIO_CPU_BREAK, IDC_RADIO_FLIP_BREAK,
            (openingBreakMode == CPU_BREAK) ? IDC_RADIO_CPU_BREAK : ((openingBreakMode == P1_BREAK) ? IDC_RADIO_P1_BREAK : IDC_RADIO_FLIP_BREAK));

        // Enable/Disable Opening Break group based on initial mode
        EnableWindow(GetDlgItem(hDlg, IDC_GROUP_BREAK_MODE), gameMode == HUMAN_VS_AI);
        EnableWindow(GetDlgItem(hDlg, IDC_RADIO_CPU_BREAK), gameMode == HUMAN_VS_AI);
        EnableWindow(GetDlgItem(hDlg, IDC_RADIO_P1_BREAK), gameMode == HUMAN_VS_AI);
        EnableWindow(GetDlgItem(hDlg, IDC_RADIO_FLIP_BREAK), gameMode == HUMAN_VS_AI);

        // --- NEW: Populate the Table Color ComboBox ---
        HWND hCombo = GetDlgItem(hDlg, IDC_COMBO_TABLECOLOR);
        for (int i = 0; i < 9; ++i) {
            SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)tableColorNames[i]);
        }
        // Set the initial selection based on the loaded/default setting
        SendMessage(hCombo, CB_SETCURSEL, (WPARAM)selectedTableColor, 0);

        // --- NEW: Populate the Straight Pool score ---
        SetDlgItemInt(hDlg, IDC_EDIT_BALLS_WIN, targetScoreStraightPool, FALSE);

        // --- NEW: Set initial Practice Mode checkbox state ---
        CheckDlgButton(hDlg, IDC_CHECK_PRACTICE, g_isPracticeMode ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHECK_DEMO, g_isDemoMode ? BST_CHECKED : BST_UNCHECKED);

        // --- NEW: Initial display of statistics ---
        UpdateStatsDisplay();

        // --- Initial update of enabled/disabled controls ---
        UpdateControlStates();

        // Final deterministic placement/state after all child controls are initialized.
        ForceNewGameVScroll();
    }
    return (INT_PTR)TRUE;

    case WM_COMMAND:
    { // Add an opening brace to create a new scope for the entire case.
        HWND hCombo;
        int selectedIndex;
        switch (LOWORD(wParam)) {
        case IDC_COMBO_GAMEMODE: // Game mode selection changed
            if (HIWORD(wParam) == CBN_SELCHANGE) {
                UpdateControlStates(); // Update enabled states when game mode changes
            }
            return (INT_PTR)TRUE;

        case IDC_RADIO_2P:
        case IDC_RADIO_CPU:
        case IDC_RADIO_NETWORK:
            UpdateControlStates(); // Update enabled states when player type changes
        /* {
            bool isCPU = IsDlgButtonChecked(hDlg, IDC_RADIO_CPU) == BST_CHECKED;
            // Enable/Disable AI group controls based on selection
            EnableWindow(GetDlgItem(hDlg, IDC_GROUP_AI), isCPU);
            EnableWindow(GetDlgItem(hDlg, IDC_RADIO_EASY), isCPU);
            EnableWindow(GetDlgItem(hDlg, IDC_RADIO_MEDIUM), isCPU);
            EnableWindow(GetDlgItem(hDlg, IDC_RADIO_HARD), isCPU);
            // Also enable/disable Opening Break Mode group
            EnableWindow(GetDlgItem(hDlg, IDC_GROUP_BREAK_MODE), isCPU);
            EnableWindow(GetDlgItem(hDlg, IDC_RADIO_CPU_BREAK), isCPU);
            EnableWindow(GetDlgItem(hDlg, IDC_RADIO_P1_BREAK), isCPU);
            EnableWindow(GetDlgItem(hDlg, IDC_RADIO_FLIP_BREAK), isCPU);
        }*/
            return (INT_PTR)TRUE;


            // [+] NEW: Open the Network Setup sub-dialog
        case IDC_BTN_NETCONFIG:
            DialogBoxParam(
                (HINSTANCE)GetWindowLongPtr(hDlg, GWLP_HINSTANCE),
                MAKEINTRESOURCE(IDD_NETWORKDLG), hDlg,
                NetworkSetupDlgProc, 0);

            // [+] NEW: If we are the Client and connected, lock UI to match Host's rules
            if (NetRole() == NR_CLIENT && NetConnected() && NetAuthDone()) {
                HWND hGameMode = GetDlgItem(hDlg, IDC_COMBO_GAMEMODE);
                SendMessage(hGameMode, CB_SETCURSEL, (WPARAM)currentGameType, 0);
                EnableWindow(hGameMode, FALSE);

                HWND hTableColor = GetDlgItem(hDlg, IDC_COMBO_TABLECOLOR);
                SendMessage(hTableColor, CB_SETCURSEL, (WPARAM)selectedTableColor, 0);
                EnableWindow(hTableColor, FALSE);

                SetDlgItemInt(hDlg, IDC_EDIT_BALLS_WIN, targetScoreStraightPool, FALSE);
                EnableWindow(GetDlgItem(hDlg, IDC_EDIT_BALLS_WIN), FALSE);
                EnableWindow(GetDlgItem(hDlg, IDC_STATIC_BALLS_WIN), FALSE);
            }
            else {
                // Restore controls if disconnected
                EnableWindow(GetDlgItem(hDlg, IDC_COMBO_GAMEMODE), TRUE);
                EnableWindow(GetDlgItem(hDlg, IDC_COMBO_TABLECOLOR), TRUE);
                EnableWindow(GetDlgItem(hDlg, IDC_EDIT_BALLS_WIN), TRUE);
                EnableWindow(GetDlgItem(hDlg, IDC_STATIC_BALLS_WIN), TRUE);
            }
            return (INT_PTR)TRUE;
        case IDC_CHECK_PRACTICE: // Practice mode toggled
        case IDC_CHECK_DEMO:
            UpdateControlStates(); // Update all control states
            return (INT_PTR)TRUE;
        case IDC_BTN_EDITNAMES:
            // Launch the new "Edit Names" dialog
            DialogBoxParam((HINSTANCE)GetWindowLongPtr(hDlg, GWLP_HINSTANCE), MAKEINTRESOURCE(IDD_EDITNAMESDLG), hDlg, EditNamesDialogProc, 0);
            return (INT_PTR)TRUE;

        case IDC_BTN_RESET_SCORES:
            // Reset the stats, save, and update the display
            if (MessageBox(hDlg, L"Are you sure you want to reset all player statistics?", L"Confirm Reset", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                g_stats = {}; // Zero-initialize the struct
                SaveSettings();
                UpdateStatsDisplay();
            }
            return (INT_PTR)TRUE;

        case IDOK:
            // --- Retrieve Game Mode ---
            selectedIndex = (int)SendMessage(GetDlgItem(hDlg, IDC_COMBO_GAMEMODE), CB_GETCURSEL, 0, 0);
            if (selectedIndex != CB_ERR) {
                currentGameType = static_cast<GameType>(selectedIndex);
            }

            // --- Retrieve Straight Pool Target Score (if mode is Straight Pool) ---
            if (currentGameType == GameType::STRAIGHT_POOL) {
                BOOL bSuccess = FALSE;
                UINT newValue = GetDlgItemInt(hDlg, IDC_EDIT_BALLS_WIN, &bSuccess, FALSE);

                if (bSuccess && newValue >= 1 && newValue <= 999) {
                    targetScoreStraightPool = newValue;
                }
                else {
                    // If invalid input or out of range, reset to default
                    targetScoreStraightPool = 25;
                }
            }
            // (If 8-Ball is selected, we just ignore the value in the box)

            // --- Retrieve Practice Mode ---
            g_isPracticeMode = (IsDlgButtonChecked(hDlg, IDC_CHECK_PRACTICE) == BST_CHECKED);
            g_isDemoMode = (IsDlgButtonChecked(hDlg, IDC_CHECK_DEMO) == BST_CHECKED);

            // Retrieve Player Type and AI settings
            if (IsDlgButtonChecked(hDlg, IDC_RADIO_NETWORK) == BST_CHECKED) {
                if (!NetConnected() || !NetAuthDone()) {
                    MessageBox(hDlg,
                        L"Network Play requires an authenticated "
                        L"connection. Click \"Configure Network…\" "
                        L"and connect before starting.",
                        L"Network — Not Connected",
                        MB_OK | MB_ICONWARNING);
                    return (INT_PTR)TRUE;
                }
                gameMode = NETWORK_PLAY;
                isPlayer2AI = false;
                g_isPracticeMode = false;
                g_isDemoMode = false;
                // Host = Player 1, Client = Player 2
                if (NetRole() == NR_HOST) {
                    player1Info.name = g_player1Name;
                    player2Info.name = L"Remote Opponent";
                }
                else {
                    player1Info.name = L"Remote Opponent";
                    player2Info.name = g_player1Name;
                }
            }
            else if ((IsDlgButtonChecked(hDlg, IDC_RADIO_CPU) == BST_CHECKED || g_isDemoMode) && !g_isPracticeMode) {
                gameMode = HUMAN_VS_AI;
                if (g_isDemoMode) isPlayer2AI = true;
                if (IsDlgButtonChecked(hDlg, IDC_RADIO_EASY) == BST_CHECKED) aiDifficulty = EASY;
                else if (IsDlgButtonChecked(hDlg, IDC_RADIO_MEDIUM) == BST_CHECKED) aiDifficulty = MEDIUM;
                else if (IsDlgButtonChecked(hDlg, IDC_RADIO_HARD) == BST_CHECKED) aiDifficulty = HARD;

                if (IsDlgButtonChecked(hDlg, IDC_RADIO_CPU_BREAK) == BST_CHECKED) openingBreakMode = CPU_BREAK;
                else if (IsDlgButtonChecked(hDlg, IDC_RADIO_P1_BREAK) == BST_CHECKED) openingBreakMode = P1_BREAK;
                else if (IsDlgButtonChecked(hDlg, IDC_RADIO_FLIP_BREAK) == BST_CHECKED) openingBreakMode = FLIP_COIN_BREAK;
            }
            else {
                gameMode = HUMAN_VS_HUMAN;
            }

            if (g_isPracticeMode) {
                gameMode = HUMAN_VS_HUMAN; // Force 1P mode
                isPlayer2AI = false;
            }

            // --- NEW: Retrieve selected table color ---
            hCombo = GetDlgItem(hDlg, IDC_COMBO_TABLECOLOR);
            selectedIndex = (int)SendMessage(hCombo, CB_GETCURSEL, 0, 0);
            if (selectedIndex != CB_ERR) {
                selectedTableColor = static_cast<TableColor>(selectedIndex);
            }

            // [+] NEW: Save the Avatar dropdown indices before exiting
            g_p1SpriteIndex = (int)SendDlgItemMessage(hDlg, IDC_COMBO_P1_SPRITE, CB_GETCURSEL, 0, 0);
            g_p2SpriteIndex = (int)SendDlgItemMessage(hDlg, IDC_COMBO_P2_SPRITE, CB_GETCURSEL, 0, 0);

            SaveSettings(); // Save settings when OK is pressed
            EndDialog(hDlg, IDOK); // Close dialog, return IDOK
            return (INT_PTR)TRUE;

        case IDCANCEL: // Handle Cancel or closing the dialog
            EndDialog(hDlg, IDCANCEL);
            return (INT_PTR)TRUE;

            // [+] NEW: Force image updates when Dropdowns change
        case IDC_COMBO_P1_SPRITE:
        case IDC_COMBO_P2_SPRITE:
            if (HIWORD(wParam) == CBN_SELCHANGE) {
                int picId = (LOWORD(wParam) == IDC_COMBO_P1_SPRITE) ? IDC_PIC_P1_SPRITE : IDC_PIC_P2_SPRITE;
                HWND hPic = GetDlgItem(hDlg, picId);
                InvalidateRect(hPic, NULL, TRUE); // Instantly redraws the preview box
            }
            return (INT_PTR)TRUE;
        }
    } // Add a closing brace for the new scope.
    break; // End WM_COMMAND

    // Child-scrollbar scrolling. Ignore unrelated WM_VSCROLL traffic.
    case WM_VSCROLL:
    {
        HWND hScroll = GetDlgItem(hDlg, IDC_NEWGAME_VSCROLL);
        if ((HWND)lParam != hScroll) {
            break;
        }

        SCROLLINFO si{};
        si.cbSize = sizeof(si);
        si.fMask = SIF_ALL;
        GetScrollInfo(hScroll, SB_CTL, &si);

        int oldPos = si.nPos;

        switch (LOWORD(wParam)) {
        case SB_TOP: si.nPos = si.nMin; break;
        case SB_BOTTOM: si.nPos = si.nMax; break;
        case SB_LINEUP: si.nPos -= 20; break;
        case SB_LINEDOWN: si.nPos += 20; break;
        case SB_PAGEUP: si.nPos -= si.nPage; break;
        case SB_PAGEDOWN: si.nPos += si.nPage; break;
        case SB_THUMBTRACK: si.nPos = si.nTrackPos; break;
        }

        int maxPos = std::max(si.nMin, si.nMax - (int)si.nPage + 1);
        si.nPos = std::max(si.nMin, std::min(si.nPos, maxPos));

        if (si.nPos != oldPos) {
            ScrollWindowEx(
                hDlg,
                0,
                oldPos - si.nPos,
                NULL,
                NULL,
                NULL,
                NULL,
                SW_INVALIDATE | SW_ERASE | SW_SCROLLCHILDREN
            );

            s_scrollPos = si.nPos;
            SetScrollInfo(hScroll, SB_CTL, &si, TRUE);
            ForceNewGameVScroll();
            UpdateWindow(hDlg);
        }
        return (INT_PTR)TRUE;
    }

    // [+] FOOLPROOF FIX: Safely draw GDI+ PNGs directly into the Static Preview controls
    case WM_DRAWITEM:
    {
        LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
        // [FIX] For SS_OWNERDRAW static controls, the control's resource ID is in
        // dis->CtlID, NOT dis->itemID. itemID is always 0 for static controls
        // (it is only meaningful for list/combo items and menus).
        if (dis->CtlType == ODT_STATIC && (dis->CtlID == IDC_PIC_P1_SPRITE || dis->CtlID == IDC_PIC_P2_SPRITE)) {

            // 1. Draw the standard dialog background so the transparency isn't messy
            FillRect(dis->hDC, &dis->rcItem, GetSysColorBrush(COLOR_BTNFACE));

            // 2. Determine which combobox to check based on the image being drawn
            int comboId = (dis->CtlID == IDC_PIC_P1_SPRITE) ? IDC_COMBO_P1_SPRITE : IDC_COMBO_P2_SPRITE;
            int selectedIdx = (int)SendDlgItemMessage(hDlg, comboId, CB_GETCURSEL, 0, 0);

            // 3. Draw the corresponding GDI+ PNG preserving the alpha layer!
            if (selectedIdx >= 0 && selectedIdx < 24 && g_pDialogPreviewBitmaps[selectedIdx]) {
                Gdiplus::Graphics graphics(dis->hDC);
                // Dynamically fit to the static control's boundaries
                graphics.DrawImage(g_pDialogPreviewBitmaps[selectedIdx],
                    0, 0, dis->rcItem.right - dis->rcItem.left, dis->rcItem.bottom - dis->rcItem.top);
            }
            return (INT_PTR)TRUE;
        }
        break;
    }

    case WM_SIZE:
    {
        ForceNewGameVScroll();
        return (INT_PTR)FALSE;
    }

    case WM_SHOWWINDOW:
        if (wParam) {
            ForceNewGameVScroll();
        }
        return (INT_PTR)TRUE;

    }
    return (INT_PTR)FALSE; // Default processing
}

// --- NEW Helper to Show Dialog ---
void ShowNewGameDialog(HINSTANCE hInstance) {
    if (DialogBoxParam(hInstance, MAKEINTRESOURCE(IDD_NEWGAMEDLG), hwndMain, NewGameDialogProc, 0) == IDOK) {
        // User clicked Start, reset game with new settings
        isPlayer2AI = (gameMode == HUMAN_VS_AI);

        // [+] NEW: Network play — assign names based on role
        if (gameMode == NETWORK_PLAY) {
            if (NetRole() == NR_HOST) {
                player1Info.name = g_player1Name;
                player2Info.name = L"Remote Player";
            }
            else {
                player1Info.name = L"Remote Player";
                player2Info.name = g_player1Name;
            }
        }

        // [+] FIX: Assign Johnny Cache to Demo Mode
        // [+] FIX: Assign CPU P1 Name to Demo Mode
        if (g_isDemoMode) {
            player1Info.name = g_ai1Name;
            player2Info.name = g_aiName;
        }
        else {
            player1Info.name = g_player1Name;
            player2Info.name = isPlayer2AI ? g_aiName : g_player2Name;
        }

        UpdateWindowTitle(); // Update window title based on gameMode AND currentGameType

        // [+] CRITICAL FIX: Ensure Custom Color is loaded from memory, NOT the placeholder array!
        if (selectedTableColor == CUSTOM) {
            TABLE_COLOR = g_customTableColor;
        }
        else {
            TABLE_COLOR = tableColorValues[selectedTableColor];
        }

        InitGame(); // Re-initialize game logic & board

// [+] FOOLPROOF FIX: Delay the rack sound by 400ms.
// Ensures the dialog is fully destroyed and the main window is active.
        SetTimer(hwndMain, ID_DELAYED_RACK_TIMER, 400, NULL);

        InvalidateRect(hwndMain, NULL, TRUE);
    }
    else {
        // User cancelled dialog
    }
}

// --- NEW Reset Game Function ---
void ResetGame(HINSTANCE hInstance) {
    // Call the helper function to show the dialog and re-init if OK clicked
    ShowNewGameDialog(hInstance);
}

// [+] NEW: Robust Dark Mode Logic (Process Level)
// Ordinal 135: SetPreferredAppMode - Forces the process into Dark Mode logic early.
void ForceDarkMode_Process() {
    HMODULE hUxtheme = LoadLibraryEx(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (hUxtheme) {
        // 135 = SetPreferredAppMode (Force Dark = 2)
        typedef int (WINAPI* fnSetPreferredAppMode)(int);
        auto SetPreferredAppMode = (fnSetPreferredAppMode)GetProcAddress(hUxtheme, MAKEINTRESOURCEA(135));
        if (SetPreferredAppMode) {
            SetPreferredAppMode(2);
        }
        FreeLibrary(hUxtheme);
    }
}

// [+] NEW: Robust Dark Mode Logic (Window Level)
// Ordinal 133: AllowDarkModeForWindow - Tells UxTheme this specific HWND is allowed to be dark.
// Ordinal 136: FlushMenuThemes - Clears the white cached menu bar paint.
void ForceDarkMode_Window(HWND hwnd) {
    HMODULE hUxtheme = LoadLibraryEx(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (hUxtheme) {
        typedef bool (WINAPI* fnAllowDarkModeForWindow)(HWND, bool);
        typedef void (WINAPI* fnFlushMenuThemes)();

        auto AllowDarkModeForWindow = (fnAllowDarkModeForWindow)GetProcAddress(hUxtheme, MAKEINTRESOURCEA(133));
        auto FlushMenuThemes = (fnFlushMenuThemes)GetProcAddress(hUxtheme, MAKEINTRESOURCEA(136));

        if (AllowDarkModeForWindow) {
            AllowDarkModeForWindow(hwnd, true); // Explicitly permit dark painting for this HWND
        }

        // IMPORTANT: If the menu was already created "white", this forces it to re-evaluate colors.
        if (FlushMenuThemes) {
            FlushMenuThemes();
        }

        // Extra: Set "Explorer" theme which supports Dark Mode better than default "Windows" theme
        SetWindowTheme(hwnd, L"DarkMode_Explorer", nullptr);

        FreeLibrary(hUxtheme);
    }
}

// [+] NEW: Splash Screen Window Procedure

INT_PTR CALLBACK AboutDlgProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);
    static HFONT s_hUnderlineFont = NULL;

    switch (message)
    {
    case WM_INITDIALOG:
    {
        // Locate the JPG resource data
        HRSRC hResource = FindResource(GetModuleHandle(NULL), MAKEINTRESOURCE(IDB_HACKER_IMG), L"JPG");
        if (!hResource) return (INT_PTR)TRUE;

        DWORD imageSize = SizeofResource(GetModuleHandle(NULL), hResource);
        const void* pResourceData = LockResource(LoadResource(GetModuleHandle(NULL), hResource));
        if (!pResourceData) return (INT_PTR)TRUE;

        // Create a memory stream from the resource data
        HGLOBAL hBuffer = GlobalAlloc(GMEM_MOVEABLE, imageSize);
        if (hBuffer)
        {
            void* pBuffer = GlobalLock(hBuffer);
            if (pBuffer)
            {
                CopyMemory(pBuffer, pResourceData, imageSize);
                IStream* pStream = NULL;
                if (CreateStreamOnHGlobal(hBuffer, FALSE, &pStream) == S_OK)
                {
                    // Load the JPG using GDI+
                    Gdiplus::Bitmap* pBitmap = Gdiplus::Bitmap::FromStream(pStream);
                    if (pBitmap && pBitmap->GetLastStatus() == Gdiplus::Ok)
                    {
                        HBITMAP hbmReturn = NULL;
                        // Convert GDI+ bitmap to a standard HBITMAP handle with a black background
                        pBitmap->GetHBITMAP(Gdiplus::Color(0, 0, 0), &hbmReturn);

                        // Send the HBITMAP to the picture control
                        SendDlgItemMessage(hDlg, IDC_HACKER_PIC, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)hbmReturn);

                        // Note: The picture control now owns the HBITMAP and will delete it.
                        delete pBitmap;
                    }
                    pStream->Release();
                }
                GlobalUnlock(hBuffer);
            }
            GlobalFree(hBuffer);
        }

        // [+] NEW: Locate and Load the captboat.gif resource data
        HRSRC hResGif = FindResource(GetModuleHandle(NULL), MAKEINTRESOURCE(IDB_CAPTBOAT_IMG), L"GIF");
        if (hResGif) {
            DWORD gifSize = SizeofResource(GetModuleHandle(NULL), hResGif);
            const void* pGifData = LockResource(LoadResource(GetModuleHandle(NULL), hResGif));
            if (pGifData) {
                HGLOBAL hGifBuffer = GlobalAlloc(GMEM_MOVEABLE, gifSize);
                if (hGifBuffer) {
                    void* pBuffer = GlobalLock(hGifBuffer);
                    if (pBuffer) {
                        CopyMemory(pBuffer, pGifData, gifSize);
                        IStream* pStream = NULL;
                        if (CreateStreamOnHGlobal(hGifBuffer, FALSE, &pStream) == S_OK) {
                            Gdiplus::Bitmap* pBitmap = Gdiplus::Bitmap::FromStream(pStream);
                            if (pBitmap && pBitmap->GetLastStatus() == Gdiplus::Ok) {
                                HBITMAP hbmReturn = NULL;
                                pBitmap->GetHBITMAP(Gdiplus::Color(0, 0, 0), &hbmReturn);
                                SendDlgItemMessage(hDlg, IDC_CAPTBOAT_PIC, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)hbmReturn);
                                delete pBitmap;
                            }
                            pStream->Release();
                        }
                        GlobalUnlock(hGifBuffer);
                    }
                    GlobalFree(hGifBuffer);
                }
            }
        }

        // Center the dialog on screen
        RECT rcDlg;
        GetWindowRect(hDlg, &rcDlg);

        int dlgWidth = rcDlg.right - rcDlg.left;
        int dlgHeight = rcDlg.bottom - rcDlg.top;

        int screenWidth = GetSystemMetrics(SM_CXSCREEN);
        int screenHeight = GetSystemMetrics(SM_CYSCREEN);

        int xPos = (screenWidth - dlgWidth) / 2;
        int yPos = (screenHeight - dlgHeight) / 2;

        SetWindowPos(hDlg, HWND_TOP, xPos, yPos, 0, 0,
            SWP_NOSIZE | SWP_NOZORDER);

        // Now set the long About text /*4827+ 8903+ 10192+ 10192+ 11578+ 11885+ 11902+ 12014+ 12127+ 12413+ 13711+ 13033+*/
        const wchar_t* aboutText =
            L"Direct2D-based StickPool game made in C++ from scratch (16542+ lines of code) (non-OOP-based)\n"
            L"First successful Clone in C++ (no other sites or projects were there to glean from.)\n"
            L"Made with AI assist (others were in JS / non-8-Ball in C# etc.)\n"
            L"Copyright (C) 2024-2026 Evans Thorpemorton, Entisoft Software Solutions.\n"
            L"Midnight Pool 4. 'BLISS' Game Engine / TitanCore Vortex Engine.\n"
            L"ClusterPipeline / VectorFlowOptimizer / HyperSyncOSCompiler / NovaGridTitanVaultFS Provided by GeminiAI.\n"
            L"Includes AI Difficulty Modes, Aim-Trajectory For Table Rails + Hard Angles TipShots.\n"
            L"Controls: F2=New Game, G=TrickShot, T=TestMode, M=Mute, "
            L"ArrowKeys(+Shift)=AimCueStick, Up/Down=ShotPower, Spacebar=Shoot";

        SetDlgItemText(hDlg, IDC_ABOUT_TEXT, aboutText);

        // [+] FIX: Make the hyperlink text realistically underlined AND Size 12
        HWND hLink = GetDlgItem(hDlg, IDC_LINK_MATHCORE);
        if (hLink) {
            HFONT hFont = (HFONT)SendMessage(hLink, WM_GETFONT, 0, 0);
            if (hFont) {
                LOGFONT lf;
                GetObject(hFont, sizeof(LOGFONT), &lf);
                lf.lfUnderline = TRUE; // Enable underline

                // Convert Point Size 12 to Logical Pixels based on screen DPI
                HDC hdc = GetDC(hDlg);
                lf.lfHeight = -MulDiv(12, GetDeviceCaps(hdc, LOGPIXELSY), 72);
                ReleaseDC(hDlg, hdc);

                s_hUnderlineFont = CreateFontIndirect(&lf); // Create the new font
                SendMessage(hLink, WM_SETFONT, (WPARAM)s_hUnderlineFont, TRUE); // Apply it
            }
        }

        return (INT_PTR)TRUE;
    }

    case WM_CTLCOLORSTATIC:
    {
        // [+] FIX: Ensure IDC_STATIC is defined for the C++ compiler
#ifndef IDC_STATIC
#define IDC_STATIC -1
#endif

// Color the URL text blue to look like a hyperlink
//if (GetDlgCtrlID((HWND)lParam) == IDC_LINK_MATHCORE) {
// Apply White FG on Gray BG to the Hyperlink, the CodeBreakers title, and the main About text
        int ctrlID = GetDlgCtrlID((HWND)lParam);
        if (ctrlID == IDC_LINK_MATHCORE || ctrlID == IDC_ABOUT_TEXT || ctrlID == IDC_STATIC) {
            SetTextColor((HDC)wParam, RGB(223, 223, 223)); //RGB(0, 102, 204) (48, 25, 52)
            SetBkMode((HDC)wParam, OPAQUE);             // solid background
            SetBkColor((HDC)wParam, RGB(56, 56, 56));   // light gray background
            //SetBkMode((HDC)wParam, TRANSPARENT); //orig disable
            static HBRUSH hBrush = CreateSolidBrush(RGB(56, 56, 56)); //disable (block bg)
            return (INT_PTR)hBrush; //disable (block bg)
            //return (INT_PTR)GetStockObject(NULL_BRUSH); //orig enable
        }
        return (INT_PTR)FALSE;
    }

    case WM_SETCURSOR:
    {
        // Show hand cursor when hovering over the link
        if (GetDlgCtrlID((HWND)wParam) == IDC_LINK_MATHCORE) {
            SetCursor(LoadCursor(NULL, IDC_HAND));
            return (INT_PTR)TRUE;
        }
        return (INT_PTR)FALSE;
    }


    case WM_COMMAND:
        // Open browser when the text is clicked
        if (LOWORD(wParam) == IDC_LINK_MATHCORE && HIWORD(wParam) == STN_CLICKED) {
            ShellExecute(NULL, L"open", L"http://tiny.cc/mathcore/", NULL, NULL, SW_SHOWNORMAL);
            return (INT_PTR)TRUE;
        }

        // Close dialog when OK is clicked or Esc is pressed
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(hDlg, LOWORD(wParam));
            return (INT_PTR)TRUE;
        }
        break;

    case WM_DESTROY:
        // [+] FIX: Prevent GDI memory leaks by deleting the custom font
        if (s_hUnderlineFont) {
            DeleteObject(s_hUnderlineFont);
            s_hUnderlineFont = NULL;
        }
        break;
    }
    return (INT_PTR)FALSE;
}


} // namespace app
