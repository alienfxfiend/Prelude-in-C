// =============================================================================
//  WavParser.h - RIFF/WAVE chunk parser (port of LoadWavResource's parsing, platform independent)
//  Keeps the ENTIRE fmt chunk (16, 18 or 40+ bytes, so 24-bit / float / WAVEFORMATEXTENSIBLE work) and
//  pads a bare 16-byte PCMWAVEFORMAT to an 18-byte WAVEFORMATEX, exactly as XAudio2 expects.
// =============================================================================
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace audio {

struct WavData {
    std::vector<uint8_t> fmtChunk;   // WAVEFORMATEX / WAVEFORMATEXTENSIBLE bytes (>= 18 after padding)
    std::vector<uint8_t> audioData;  // raw sample data
};

struct WavInfo {                     // decoded view of the first 16 fmt bytes (for tests/diagnostics)
    uint16_t formatTag = 0, channels = 0, bitsPerSample = 0;
    uint32_t sampleRate = 0;
    double   seconds = 0.0;
};

bool ParseWav(const uint8_t* data, size_t size, WavData& out);
WavInfo Describe(const WavData& w);

} // namespace audio
