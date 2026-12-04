// Copied from your V76 source: dark-mode / owner-draw menu definitions and timer ids (constants that moved to Core/Constants.h removed).
#pragma once
#include "AppCommon.h"

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
// [+] ADD THESE: Undocumented Windows 10/11 Menu Drawing Hooks
#ifndef WM_UAHDRAWMENU
#define WM_UAHDRAWMENU 0x0091
#endif

/*#ifndef HAS_STD_CLAMP
template <typename T>
T clamp(const T& v, const T& lo, const T& hi)
{
    return (v < lo) ? lo : (v > hi) ? hi : v;
}
namespace std { using ::clamp; }   // inject into std:: for seamless use
#define HAS_STD_CLAMP
#endif*/

// --- Owner-draw helper for submenus ONLY ---
inline void SetOwnerDrawOnMenu(HMENU hMenu, bool isRoot = true) {
    int count = GetMenuItemCount(hMenu);
    for (int i = 0; i < count; ++i) {
        MENUITEMINFO mii = { sizeof(mii) };
        mii.fMask = MIIM_FTYPE | MIIM_SUBMENU;
        GetMenuItemInfo(hMenu, i, TRUE, &mii);

        // CRITICAL: Do NOT set owner-draw on the root Menu Bar items!
        // This prevents the OS from reverting to legacy gray GDI during clicks.
        if (!isRoot) {
            mii.fType |= MFT_OWNERDRAW;
            SetMenuItemInfo(hMenu, i, TRUE, &mii);
        }

        if (mii.hSubMenu) {
            SetOwnerDrawOnMenu(mii.hSubMenu, false); // Submenus are NOT root
        }
    }
}

typedef struct tagUAHMENU {
    HMENU hmenu;
    HDC hdc;
    DWORD dwFlags;
} UAHMENU;

typedef union tagUAHMENUITEMMETRICS {
    struct { DWORD cx; DWORD cy; } rgsize[2];
    struct { DWORD dwPixelWidth; DWORD dwPixelHeight; } rgsizeBar[2];
} UAHMENUITEMMETRICS;

typedef struct tagUAHMENUPOPUPMETRICS {
    DWORD rgcx[4];
    DWORD fUpdateMaxWidths : 2;
    DWORD fupdateMaxHeight : 2;
} UAHMENUPOPUPMETRICS;

typedef struct tagUAHMENUITEM {
    int iPosition;
    UAHMENUITEMMETRICS umim;
    UAHMENUPOPUPMETRICS umpm;
} UAHMENUITEM;

typedef struct tagUAHDRAWMENUITEM {
    DRAWITEMSTRUCT dis;
    UAHMENU uahMenu;
    UAHMENUITEM umi;
} UAHDRAWMENUITEM;


#pragma comment(lib, "Comctl32.lib") // Link against common controls library
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment (lib, "Gdiplus.lib")
#pragma comment(lib, "Winmm.lib") // Link against Windows Multimedia library
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib") // [+] NEW: Required by XAudio2Create (CoCreateInstance)
#pragma comment(lib, "Comdlg32.lib") // [+] FIX: Required for the Custom Color Picker
// [+] NEW: Link Uxtheme for the Menu Bar fix
#pragma comment(lib, "uxtheme.lib") 
#pragma comment(lib, "dwmapi.lib") 
// [+] NEW: WinSock + CNG crypto libraries for networked play
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "bcrypt.lib")
// [+] NEW: Undocumented Menu Bar Drawing Constants
#define WM_UAHDESTROYWINDOW 0x0090
#define WM_UAHDRAWMENU      0x0091
#define WM_UAHDRAWMENUITEM  0x0092
#define WM_UAHINITMENU      0x0093
#define WM_UAHMEASUREMENUITEM 0x0094
#define WM_UAHNCPAINTMENUPOPUP 0x0095

#define ID_MENUBAR_EMPTY_SPACE 49999
#define ID_GAME_NINEBALLTRACKING 49998
#define WM_UPDATE_MENU_STRIP (WM_APP + 1)

// [+] Timer ID for deferred menu bar repaint
//#define ID_DARK_MENUBAR_TIMER 9999

// --- Constants ---
//const float CUSHION_THICKNESS = 20.0f;
// --- WITH these new constants ---
//const float HOLE_VISUAL_RADIUS = 22.0f; // Visual size of the hole
//const float POCKET_RADIUS = HOLE_VISUAL_RADIUS * 1.05f; // Make detection radius slightly larger // Make detection radius match visual size (or slightly larger)
const UINT ID_TIMER = 1;
const UINT ID_DELAYED_RACK_TIMER = 2; // [+] FOOLPROOF FIX: Timer for reliable audio startup
//const float V_CUT_DEPTH = 32.0f; // How deep the V-cut goes into the rim
//const float V_CUT_WIDTH = 48.0f; // How wide the V-cut is at the rim edge
//const float RIM_WIDTH = 25.0f;   // Width of the chamfered inner rim 32.0f=>10=>25(both)
//const float rimWidth = 25.0f; // must match rimWidth used elsewhere in the project 15.0f=>10
//const float chamferSize = 25.0f;    // Defines the size of the 45-degree V-cut 25.0f

/*typedef struct {
    HBRUSH hbrBack;
    HBRUSH hbrLine;
} UAHMENUPOPUPMETRICS;*/

// the Win32 GDI DrawText macro (undefined by the drawing headers) is needed again by the ported window code
#ifndef DrawText
#define DrawText DrawTextW
#endif
