// generated: prototypes of the functions defined in the ported files
#pragma once
#include "AppGlobals.h"
namespace app {
INT_PTR CALLBACK EditNamesDialogProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam);
INT_PTR CALLBACK NetworkSetupDlgProc(HWND hDlg, UINT message,
    WPARAM wParam, LPARAM lParam);
INT_PTR CALLBACK NewGameDialogProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam);
void ShowNewGameDialog(HINSTANCE hInstance);
void ResetGame(HINSTANCE hInstance);
void ForceDarkMode_Process();
void ForceDarkMode_Window(HWND hwnd);
INT_PTR CALLBACK AboutDlgProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam);
LRESULT CALLBACK SplashWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
void ShowSplashScreen(HINSTANCE hInstance);
void UpdateWindowTitle();
void DebugReturnLastBall();
void DrawDarkMenuBar(HWND hwnd);
void CreateAppMenu(HWND hwnd);
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
} // namespace app
