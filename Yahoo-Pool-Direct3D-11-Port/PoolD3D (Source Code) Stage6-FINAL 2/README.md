# Yahoo 8-Ball Pool - converted to OOP C++ with pure Direct3D 11

All game logic is your V76 code; the renderer is Direct3D 11 (no Direct2D / DirectWrite). Every module is a class.
**Status: complete conversion, compiled and linked for Windows, NOT yet run on a real Windows machine** (see "Verification").

## Build (Visual Studio 2019, Windows 10 SDK)
1. Open `PoolD3D.vcxproj` -> choose x64 (or Win32) -> Build -> F5. C++20, toolset v142, Unicode.
2. Your original `.rc` and `resource.h` are in `Resources/`, assets in `Assets/` (added to the resource compiler's include path).
3. Settings: `Pool-Settings.txt` next to the exe (byte-compatible with V76) + `Pool-Settings.txt.display.ini` (resolution/window mode).

## Playing / what changed for the user
* Same game, menus, dialogs, splash, sounds, MIDI, AI, hints, network play as V76.
* NEW **Display** menu (before Help) + **Display Settings...** dialog + **F11 / Alt+Enter**: any resolution, windowed (freely resizable),
  borderless fullscreen or real fullscreen mode change, scaling (Fit / Integer / Stretch), MSAA 1x-8x, VSync, FPS counter.
  The game always lays out in its native 1024x700 space and is scaled sharply to any size (vector drawing, text rasterised at the real size).

## Folder layout
    App/        GameApp (startup, subsystems) + YOUR ported window/dialog/splash/menu code (AppWindow, AppDialogs, AppSplash)
    Core/       GameModel (all gameplay state), Table (pocket masks, cushions), Physics, Rules, GameController, Settings, Constants
    AI/         AIPlayer (your CPU opponent, shot search, hints)
    Render/     Your Draw* functions as classes (Background/Table/Ball/Cue/Aim/Hud/Scene renderers), RenderEnv, Canvas adapter
    Gfx/        Direct3D 11 renderer (Renderer), geometry/tessellation, IDrawContext, SoftRenderer (CPU backend used by tests/previews)
    Platform/   DisplayManager (resolution UI, window modes, DPI)
    Net/        NetSession (UDP host/client, HMAC-SHA256 handshake, shots, state sync), ITransport, UdpTransport, Sha256
    Audio/      AudioEngine (XAudio2 + native mixer + MIDI), WavParser
    Resources/  your Yahoo-8Ball-Pool-Clone.rc + resource.h (unchanged)      Assets/  your icon, sprites, wavs, midi, images
    Tests/ Tools/ Docs/  test suites, preview/demo tools, screenshots rendered by the software backend

## How it was converted (and why it should behave like V76)
* **Physics, rules, AI**: your code, moved into classes. Each was proven against your ORIGINAL functions (extracted verbatim into the
  tests) on random inputs: physics 280,000 frames x 16 balls, rules 76,000 game states, AI 8,100 table states - all identical.
* **Drawing, window, dialogs, splash, menus**: your original text, mechanically renamed (Direct2D types -> `gx::` adapter over `IDrawContext`;
  globals -> references into the new objects). Deviations are marked `PORT NOTE` / `// PORT:`.
* **Renderer / resolution / audio / network / settings**: new code (Direct3D 11, DisplayManager, XAudio2 wrapper, UDP sessions, INI).

## Verification (what was and was not checked)
Run the suites with g++ (see headers of each file in `Tests/`); all pass: renderer math, SoftRenderer pixels, physics (+differential),
rules (+differential, 240 full-game playouts), AI (+differential, 72 CPU-vs-CPU games), settings/crypto/network (ASan+UBSan clean),
render tests; the whole scene renders correctly on the software backend (`Docs/preview_*.png`, `Tools/RenderPreview.cpp`).
The complete program also **compiles and links** with MinGW-w64 into one exe with your resources.
NOT checked: running on real Windows. The Direct3D 11 renderer, XAudio2/MIDI, WinSock, dialogs and menus have never executed; the
sandbox used here cannot run Windows programs. Expect to fix small first-run issues; send me the Output-window text / crash details.

## Fixed after first test run
* **Window placement**: the window is now ALWAYS centred on its monitor's work area at start-up and whenever its size changes. Cause of the
  earlier 'docked to the left edge' bug: on exit the old code asked Windows for the position of a window that was already destroyed and saved
  uninitialised memory (often 0,0) into the .display.ini, which the next start restored. Window POSITION is no longer saved or restored.
* **Show FPS**: the menu item only toggled a setting; the game never drew anything for it. A real counter (FPS, draw calls, vertices) is now drawn bottom-right.

## Known notes
* Hardening vs V76 (network): shots from the peer are never echoed; strangers cannot disconnect/inject before authentication;
  state-sync ball count is bounds-checked; packet flood cap. Settings loader validates enums before casting.
* The felt grain uses a private RNG (was the global `rand()`), "KIBITZER MODE" alignment is explicit. Both marked `PORT NOTE`.
* Translucent strokes may darken slightly where a polyline overlaps itself on the GPU; clips are pixel-snapped; text is greyscale GDI-rasterised.
* An empty player name still shifts the settings file by one line (kept for V76 compatibility).
