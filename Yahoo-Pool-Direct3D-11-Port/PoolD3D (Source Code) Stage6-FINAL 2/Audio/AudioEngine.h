// =============================================================================
//  AudioEngine.h - sound effects (XAudio2 + native mixer) and looping MIDI music (MCI)
//  Port of InitAudioEngine / LoadWavResource / PlayGameSound / StartMidi / StopMidi.  Windows only.
//
//  Routing is unchanged from the original:
//    rack / won / loss / foul  -> PlaySound(resource)   (native mixer, any WAV flavour)
//    cue / pocket / wall / hit -> XAudio2 source voices (polyphonic, decoded once and cached)
//  The effect mute flag is applied by the game core before it asks for a sound (GameModel::g_soundEffectsMuted).
// =============================================================================
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <atomic>
#include <functional>
#include <map>
#include <string>
#include <thread>
#include <vector>
#include "../Core/GameEvents.h"
#include "WavParser.h"

struct IXAudio2;
struct IXAudio2MasteringVoice;
struct IXAudio2SourceVoice;

namespace audio {

// Resource ids as in your resource.h (defaults match it; pass the real macros from the app if you change them)
struct ResourceIds {
    int cue = 120, pocket = 121, wall = 122, hit = 123, rack = 124, won = 125, loss = 126, foul = 127, midi = 128;
};

class AudioEngine {
public:
    explicit AudioEngine(const ResourceIds& ids = ResourceIds());
    ~AudioEngine();

    void SetModule(HMODULE m) { m_module = m; }                                   // default: the exe
    // errors (missing resource, XAudio2 unavailable): default = OutputDebugString; the original used message boxes
    void SetErrorHandler(std::function<void(const wchar_t* title, const wchar_t* message)> f) { m_onError = std::move(f); }

    void Play(pool::GameSound s);                                                 // call from IGameEvents::PlaySound
    void PlayResource(int resourceId);                                            // was PlayGameSound(int)
    void Shutdown();                                                              // was ShutdownAudioEngine()

    // ---- background music (looping MIDI via MCI) ----
    void StartMusic(HWND hwnd);                                                   // was StartMidi(hwnd, IDR_MID_BGMUSIC)
    void StopMusic();                                                             // was StopMidi()
    bool MusicPlaying() const { return m_musicPlaying.load(); }

private:
    bool InitXAudio();
    bool LoadWav(int resourceId, WavData& out);
    std::wstring ExtractMidi(int resourceId);
    void MusicThread(std::wstring path);
    void Error(const wchar_t* title, const std::wstring& msg);

    ResourceIds m_ids;
    HMODULE m_module = nullptr;
    std::function<void(const wchar_t*, const wchar_t*)> m_onError;

    IXAudio2* m_xa = nullptr;
    IXAudio2MasteringVoice* m_master = nullptr;
    std::vector<IXAudio2SourceVoice*> m_voices;
    std::map<int, WavData> m_cache;
    static constexpr size_t kMaxVoices = 32;                                      // safety cap against voice spam

    std::atomic<bool> m_musicPlaying{ false };
    std::thread m_musicThread;
    std::atomic<UINT> m_midiDevice{ 0 };
    std::wstring m_midiPath;
};

} // namespace audio
