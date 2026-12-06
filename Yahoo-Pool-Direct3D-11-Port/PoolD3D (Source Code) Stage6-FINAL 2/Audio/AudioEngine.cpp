#include "AudioEngine.h"
#include <mmsystem.h>
#include <xaudio2.h>
#include <cwchar>

#ifdef _MSC_VER
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "ole32.lib")
#endif

namespace audio {

AudioEngine::AudioEngine(const ResourceIds& ids) : m_ids(ids) {
    m_onError = [](const wchar_t* title, const wchar_t* msg) {
        OutputDebugStringW(title); OutputDebugStringW(L": "); OutputDebugStringW(msg); OutputDebugStringW(L"\n");
    };
}
AudioEngine::~AudioEngine() { StopMusic(); Shutdown(); }

void AudioEngine::Error(const wchar_t* title, const std::wstring& msg) { if (m_onError) m_onError(title, msg.c_str()); }

// ------------------------------------------------------------------ XAudio2 --------------------
bool AudioEngine::InitXAudio() {
    if (m_xa) return true;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);                                // harmless if the thread already has COM
    // XAudio2 is loaded at run time (Windows 10: xaudio2_9.dll, Windows 8: xaudio2_8.dll), so the program does not need an
    // import library and still starts on a machine without it (then only the sound effects are silent).
    typedef HRESULT(WINAPI * XAudio2CreateFn)(IXAudio2**, UINT32, XAUDIO2_PROCESSOR);
    static XAudio2CreateFn create = nullptr;
    if (!create) {
        for (const wchar_t* dll : { L"xaudio2_9.dll", L"xaudio2_9redist.dll", L"xaudio2_8.dll" }) {
            if (HMODULE mod = LoadLibraryW(dll)) { create = reinterpret_cast<XAudio2CreateFn>(GetProcAddress(mod, "XAudio2Create")); if (create) break; }
        }
    }
    if (!create) return false;
    HRESULT hr = create(&m_xa, 0, XAUDIO2_DEFAULT_PROCESSOR);
    if (FAILED(hr) || !m_xa) { m_xa = nullptr; return false; }
    hr = m_xa->CreateMasteringVoice(&m_master);
    if (FAILED(hr) || !m_master) { m_xa->Release(); m_xa = nullptr; return false; }
    return true;
}

void AudioEngine::Shutdown() {
    for (IXAudio2SourceVoice* v : m_voices) { v->Stop(0); v->DestroyVoice(); }
    m_voices.clear();
    if (m_master) { m_master->DestroyVoice(); m_master = nullptr; }
    if (m_xa) { m_xa->Release(); m_xa = nullptr; }
}

bool AudioEngine::LoadWav(int resourceId, WavData& out) {
    HMODULE mod = m_module ? m_module : GetModuleHandleW(nullptr);
    HRSRC res = FindResourceW(mod, MAKEINTRESOURCEW(resourceId), L"WAVE");
    if (!res) return false;
    HGLOBAL loaded = LoadResource(mod, res);
    if (!loaded) return false;
    const BYTE* p = static_cast<const BYTE*>(LockResource(loaded));
    DWORD size = SizeofResource(mod, res);
    return p && ParseWav(p, size, out);
}

void AudioEngine::Play(pool::GameSound s) {
    switch (s) {
    case pool::GameSound::Cue:    PlayResource(m_ids.cue); break;
    case pool::GameSound::Pocket: PlayResource(m_ids.pocket); break;
    case pool::GameSound::Wall:   PlayResource(m_ids.wall); break;
    case pool::GameSound::Hit:    PlayResource(m_ids.hit); break;
    case pool::GameSound::Rack:   PlayResource(m_ids.rack); break;
    case pool::GameSound::Won:    PlayResource(m_ids.won); break;
    case pool::GameSound::Loss:   PlayResource(m_ids.loss); break;
    case pool::GameSound::Foul:   PlayResource(m_ids.foul); break;
    }
}

void AudioEngine::PlayResource(int resourceId) {
    HMODULE mod = m_module ? m_module : GetModuleHandleW(nullptr);

    // Event sounds go to the native OS mixer (decodes 24-bit / float / extensible WAVs without any parsing)
    if (resourceId == m_ids.rack || resourceId == m_ids.won || resourceId == m_ids.loss || resourceId == m_ids.foul) {
        PlaySoundW(MAKEINTRESOURCEW(resourceId), mod, SND_RESOURCE | SND_ASYNC | SND_NODEFAULT);
        return;
    }

    // Polyphonic physics sounds go to XAudio2
    if (!InitXAudio()) { Error(L"Audio System Error", L"Audio Engine Error: XAudio2 Failed to Initialize!"); return; }

    auto it = m_cache.find(resourceId);
    if (it == m_cache.end()) {
        WavData wav;
        if (!LoadWav(resourceId, wav)) {
            const wchar_t* name = L"UNKNOWN_AUDIO_ID";
            if (resourceId == m_ids.cue) name = L"IDR_WAV_CUE (cue.wav)";
            else if (resourceId == m_ids.pocket) name = L"IDR_WAV_POCKET (pocket.wav)";
            else if (resourceId == m_ids.wall) name = L"IDR_WAV_WALL (wall.wav)";
            else if (resourceId == m_ids.hit) name = L"IDR_WAV_HIT (poolballhit.wav)";
            Error(L"Missing Sound Resource", std::wstring(L"Failed to parse Audio Resource: ") + name +
                  L" - ensure the .WAV file is compiled into the .rc file correctly.");
            return;
        }
        it = m_cache.emplace(resourceId, std::move(wav)).first;
    }
    WavData& sound = it->second;
    if (sound.audioData.empty() || sound.fmtChunk.empty()) return;

    // drop voices that finished playing
    for (size_t i = 0; i < m_voices.size();) {
        XAUDIO2_VOICE_STATE state;
        m_voices[i]->GetState(&state);
        if (state.BuffersQueued == 0) { m_voices[i]->DestroyVoice(); m_voices.erase(m_voices.begin() + i); }
        else ++i;
    }
    if (m_voices.size() >= kMaxVoices) return;

    IXAudio2SourceVoice* voice = nullptr;
    WAVEFORMATEX* wfx = reinterpret_cast<WAVEFORMATEX*>(sound.fmtChunk.data());
    HRESULT hr = m_xa->CreateSourceVoice(&voice, wfx);
    if (FAILED(hr) || !voice) {
        wchar_t msg[160]; swprintf(msg, 160, L"XAudio2 rejected the WAV format (ID: %d) HRESULT: 0x%08X", resourceId, (unsigned)hr);
        Error(L"Audio Format Error", msg);
        return;
    }
    XAUDIO2_BUFFER buffer = {};
    buffer.AudioBytes = static_cast<UINT32>(sound.audioData.size());
    buffer.pAudioData = sound.audioData.data();
    buffer.Flags = XAUDIO2_END_OF_STREAM;
    if (FAILED(voice->SubmitSourceBuffer(&buffer)) || FAILED(voice->Start(0))) { voice->DestroyVoice(); return; }
    m_voices.push_back(voice);
}

// ------------------------------------------------------------------ MIDI music ------------------
std::wstring AudioEngine::ExtractMidi(int resourceId) {
    if (!m_midiPath.empty()) return m_midiPath;                                   // already extracted this session
    wchar_t tempPath[MAX_PATH];
    GetTempPathW(MAX_PATH, tempPath);
    m_midiPath = std::wstring(tempPath) + L"BSQ_temp.mid";
    HMODULE mod = m_module ? m_module : GetModuleHandleW(nullptr);
    if (HRSRC res = FindResourceW(mod, MAKEINTRESOURCEW(resourceId), L"MIDI")) {
        if (HGLOBAL loaded = LoadResource(mod, res)) {
            LPVOID p = LockResource(loaded);
            DWORD size = SizeofResource(mod, res);
            if (p && size > 0) {
                HANDLE f = CreateFileW(m_midiPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (f != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(f, p, size, &w, nullptr); CloseHandle(f); }
            }
        }
    }
    return m_midiPath;
}

void AudioEngine::MusicThread(std::wstring midiPath) {
    while (m_musicPlaying.load()) {
        MCI_OPEN_PARMSW open = {};
        open.lpstrDeviceType = L"sequencer";
        open.lpstrElementName = midiPath.c_str();
        if (mciSendCommandW(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_ELEMENT, (DWORD_PTR)&open) != 0) { Sleep(1000); continue; }
        UINT dev = open.wDeviceID;
        m_midiDevice.store(dev);
        MCI_PLAY_PARMS play = {};
        mciSendCommandW(dev, MCI_PLAY, 0, (DWORD_PTR)&play);
        MCI_STATUS_PARMS status = {};
        status.dwItem = MCI_STATUS_MODE;
        do {
            if (!m_musicPlaying.load()) break;
            Sleep(500);                                                           // check the play state twice a second
            mciSendCommandW(dev, MCI_STATUS, MCI_STATUS_ITEM, (DWORD_PTR)&status);
        } while (status.dwReturn == MCI_MODE_PLAY);                               // loop while still playing
        mciSendCommandW(dev, MCI_STOP, 0, 0);
        mciSendCommandW(dev, MCI_CLOSE, 0, 0);
        m_midiDevice.store(0);
    }
}

void AudioEngine::StartMusic(HWND) {
    if (m_musicPlaying.load()) return;
    std::wstring path = ExtractMidi(m_ids.midi);
    if (m_musicThread.joinable()) m_musicThread.join();
    m_musicPlaying.store(true);
    m_musicThread = std::thread(&AudioEngine::MusicThread, this, path);
}

void AudioEngine::StopMusic() {
    if (!m_musicPlaying.load()) return;
    m_musicPlaying.store(false);
    if (UINT dev = m_midiDevice.load()) mciSendCommandW(dev, MCI_STOP, 0, 0);
    if (m_musicThread.joinable()) m_musicThread.join();
    if (UINT dev = m_midiDevice.load()) { mciSendCommandW(dev, MCI_CLOSE, 0, 0); m_midiDevice.store(0); }
}

} // namespace audio
