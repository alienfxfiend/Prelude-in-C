// =============================================================================
//  AppSplash.cpp - PORTED from your V76 source (window/dialog/splash code). Bodies are the original text; the only edits
//  are marked `// PORT:`. Game state names resolve to AppGlobals.h (references into the new objects).
// =============================================================================
#include "AppGlobals.h"
#include "Win32Prelude.h"

namespace app {
using namespace pool;
using gx::ColorF;
using net::NR_NONE; using net::NR_HOST; using net::NR_CLIENT;

LRESULT CALLBACK SplashWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_CREATE:
        g_splashElapsedMs = 0;
        SetTimer(hwnd, SPLASH_CLOSE_TIMER_ID, SPLASH_TOTAL_DURATION_MS, NULL);
        SetTimer(hwnd, SPLASH_PROGRESS_TIMER_ID, SPLASH_PROGRESS_INTERVAL_MS, NULL);
        return 0;

    case WM_ERASEBKGND:
        return 1; // Prevent background erasure (reduces flicker)

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);

        // === DOUBLE BUFFERING ===
        HDC hdcMem = CreateCompatibleDC(hdc);
        HBITMAP hbmMem = CreateCompatibleBitmap(hdc, 768, 576);
        HGDIOBJ hOldBmp = SelectObject(hdcMem, hbmMem);

        if (g_pSplashBitmap)
        {
            Gdiplus::Graphics graphics(hdcMem);
            graphics.DrawImage(g_pSplashBitmap, 0, 0, 768, 576);
        }

        // Border
        HPEN hPen = CreatePen(PS_SOLID, 1, RGB(0, 0, 0));
        HGDIOBJ hOld = SelectObject(hdcMem, hPen);
        SelectObject(hdcMem, GetStockObject(NULL_BRUSH));
        Rectangle(hdcMem, 0, 0, 768, 576);
        SelectObject(hdcMem, hOld);
        DeleteObject(hPen);

        // Progress bar
        {
            const int barMargin = 40;
            const int barHeight = 8;
            const int barTop = 576 - 24;

            float progress = (float)g_splashElapsedMs / SPLASH_TOTAL_DURATION_MS;
            if (progress < 0.0f) progress = 0.0f;
            if (progress > 1.0f) progress = 1.0f;

            RECT trackRect = { barMargin, barTop, 768 - barMargin, barTop + barHeight };

            HBRUSH hTrackBrush = CreateSolidBrush(RGB(40, 40, 40));
            FillRect(hdcMem, &trackRect, hTrackBrush);
            DeleteObject(hTrackBrush);

            int fillWidth = (int)((trackRect.right - trackRect.left) * progress);
            RECT fillRect = { trackRect.left, trackRect.top, trackRect.left + fillWidth, trackRect.bottom };
            HBRUSH hFillBrush = CreateSolidBrush(RGB(0, 180, 255));
            FillRect(hdcMem, &fillRect, hFillBrush);
            DeleteObject(hFillBrush);

            HPEN hBarPen = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
            HGDIOBJ hOldPen = SelectObject(hdcMem, hBarPen);
            SelectObject(hdcMem, GetStockObject(NULL_BRUSH));
            Rectangle(hdcMem, trackRect.left, trackRect.top, trackRect.right, trackRect.bottom);
            SelectObject(hdcMem, hOldPen);
            DeleteObject(hBarPen);
        }

        BitBlt(hdc, 0, 0, 768, 576, hdcMem, 0, 0, SRCCOPY);

        SelectObject(hdcMem, hOldBmp);
        DeleteObject(hbmMem);
        DeleteDC(hdcMem);

        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_TIMER:
        if (wParam == SPLASH_PROGRESS_TIMER_ID)
        {
            g_splashElapsedMs += SPLASH_PROGRESS_INTERVAL_MS;
            if (g_splashElapsedMs > SPLASH_TOTAL_DURATION_MS)
                g_splashElapsedMs = SPLASH_TOTAL_DURATION_MS;

            // Only invalidate the progress bar area
            RECT barRect = { 0, 576 - 30, 768, 576 };
            InvalidateRect(hwnd, &barRect, FALSE);
            return 0;
        }

        // Close timer
        KillTimer(hwnd, SPLASH_CLOSE_TIMER_ID);
        KillTimer(hwnd, SPLASH_PROGRESS_TIMER_ID);
        DestroyWindow(hwnd);
        return 0;

    case WM_LBUTTONDOWN:
    case WM_KEYDOWN:
        KillTimer(hwnd, SPLASH_CLOSE_TIMER_ID);
        KillTimer(hwnd, SPLASH_PROGRESS_TIMER_ID);
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}
// [+] NEW: Splash Screen Window Procedure
/*LRESULT CALLBACK SplashWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        // Set a timer for 7000 milliseconds (7 seconds) to auto-close the splash screen
        g_splashElapsedMs = 0;
        SetTimer(hwnd, SPLASH_CLOSE_TIMER_ID, SPLASH_TOTAL_DURATION_MS, NULL);
        // [+] NEW: Faster timer drives the loading progress bar animation
        SetTimer(hwnd, SPLASH_PROGRESS_TIMER_ID, SPLASH_PROGRESS_INTERVAL_MS, NULL);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        if (g_pSplashBitmap) {
            Gdiplus::Graphics graphics(hdc);
            // Draw the 768x576 image cleanly onto the window
            graphics.DrawImage(g_pSplashBitmap, 0, 0, 768, 576);

            // Draw a subtle black border around the splash screen for a professional edge
            HPEN hPen = CreatePen(PS_SOLID, 1, RGB(0, 0, 0));
            HGDIOBJ hOld = SelectObject(hdc, hPen);
            SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, 0, 0, 768, 576);
            SelectObject(hdc, hOld);
            DeleteObject(hPen);

            // [+] NEW: Draw a loading progress bar along the bottom edge
            {
                const int barMargin = 40;
                const int barHeight = 8;
                const int barTop = 576 - 24;

                float progress = (float)g_splashElapsedMs / (float)SPLASH_TOTAL_DURATION_MS;
                if (progress < 0.0f) progress = 0.0f;
                if (progress > 1.0f) progress = 1.0f;

                RECT trackRect = { barMargin, barTop, 768 - barMargin, barTop + barHeight };

                HBRUSH hTrackBrush = CreateSolidBrush(RGB(40, 40, 40));
                FillRect(hdc, &trackRect, hTrackBrush);
                DeleteObject(hTrackBrush);

                int fillWidth = (int)((trackRect.right - trackRect.left) * progress);
                RECT fillRect = { trackRect.left, trackRect.top, trackRect.left + fillWidth, trackRect.bottom };
                HBRUSH hFillBrush = CreateSolidBrush(RGB(0, 180, 255));
                FillRect(hdc, &fillRect, hFillBrush);
                DeleteObject(hFillBrush);

                HPEN hBarPen = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
                HGDIOBJ hOldBarPen = SelectObject(hdc, hBarPen);
                SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, trackRect.left, trackRect.top, trackRect.right, trackRect.bottom);
                SelectObject(hdc, hOldBarPen);
                DeleteObject(hBarPen);
            }
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN: // Allow the user to click the splash screen to skip it
    case WM_KEYDOWN:     // Allow the user to press any key to skip it
        KillTimer(hwnd, SPLASH_CLOSE_TIMER_ID);
        KillTimer(hwnd, SPLASH_PROGRESS_TIMER_ID);
        DestroyWindow(hwnd); // [+] CRITICAL FIX: Safely destroy the window. Do NOT use PostQuitMessage!
        return 0;
    case WM_TIMER:
        if (wParam == SPLASH_PROGRESS_TIMER_ID) {
            // [+] NEW: Advance the progress bar animation and repaint just that strip
            g_splashElapsedMs += SPLASH_PROGRESS_INTERVAL_MS;
            if (g_splashElapsedMs > SPLASH_TOTAL_DURATION_MS) g_splashElapsedMs = SPLASH_TOTAL_DURATION_MS;
            RECT barRect = { 0, 576 - 24, 768, 576 };
            InvalidateRect(hwnd, &barRect, FALSE);
            return 0;
        }
        // Timer ID == SPLASH_CLOSE_TIMER_ID: automatically close after 7 seconds
        KillTimer(hwnd, SPLASH_CLOSE_TIMER_ID);
        KillTimer(hwnd, SPLASH_PROGRESS_TIMER_ID);
        DestroyWindow(hwnd); // [+] CRITICAL FIX: Safely destroy the window. Do NOT use PostQuitMessage!
        return 0;
    case WM_DESTROY:
        // [+] CRITICAL FIX: Leave this completely empty!
        // Calling PostQuitMessage(0) here would kill the New Game Dialog.
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}*/

// [+] NEW: Splash Screen Launcher Function
void ShowSplashScreen(HINSTANCE hInstance) {
    // 1. Load the JPEG resource from the executable
    HRSRC hResource = FindResource(hInstance, MAKEINTRESOURCE(IDB_SPLASH_IMG), L"BMP");
    if (!hResource) return;

    DWORD imageSize = SizeofResource(hInstance, hResource);
    const void* pResourceData = LockResource(LoadResource(hInstance, hResource));
    if (!pResourceData) return;

    // 2. Load the resource into a GDI+ Bitmap
    g_hSplashBuffer = GlobalAlloc(GMEM_MOVEABLE, imageSize);
    if (g_hSplashBuffer) {
        void* pBuffer = GlobalLock(g_hSplashBuffer);
        if (pBuffer) {
            CopyMemory(pBuffer, pResourceData, imageSize);
            IStream* pStream = NULL;
            if (CreateStreamOnHGlobal(g_hSplashBuffer, FALSE, &pStream) == S_OK) {
                g_pSplashBitmap = Gdiplus::Bitmap::FromStream(pStream);
                pStream->Release();
            }
            GlobalUnlock(g_hSplashBuffer);
        }
    }

    if (!g_pSplashBitmap) return; // Failsafe

    // 3. Register the Splash Screen Window Class
    WNDCLASS wc = { 0 };
    wc.lpfnWndProc = SplashWndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_APPSTARTING); // Show loading cursor
    wc.lpszClassName = L"SplashClass";
    RegisterClass(&wc);

    // 4. Calculate exact center of the screen for a 768x576 image
    int width = 768;
    int height = 576;
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int x = (screenW - width) / 2;
    int y = (screenH - height) / 2;

    // 5. Create the Borderless Window (Topmost so it stays in front)
    HWND hwndSplash = CreateWindowEx(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        L"SplashClass", L"Splash",
        WS_POPUP | WS_VISIBLE,
        x, y, width, height,
        NULL, NULL, hInstance, NULL
    );

    // 6. Local Message Loop: [+] CRITICAL FIX: Safe PeekMessage loop
    // This perfectly loops until the window is destroyed, without poisoning the main app thread.
    MSG msg;
    while (IsWindow(hwndSplash)) {
        if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        else {
            Sleep(10); // Prevent CPU hogging while waiting
        }
    }

    // 7. Cleanup Resources after Splash Screen is gone
    UnregisterClass(L"SplashClass", hInstance);

    if (g_pSplashBitmap) {
        delete g_pSplashBitmap;
        g_pSplashBitmap = nullptr;
    }
    if (g_hSplashBuffer) {
        GlobalFree(g_hSplashBuffer);
        g_hSplashBuffer = nullptr;
    }
}



} // namespace app
