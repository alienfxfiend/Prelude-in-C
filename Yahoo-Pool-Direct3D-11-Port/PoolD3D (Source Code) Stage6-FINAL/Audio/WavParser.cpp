#include "WavParser.h"
#include <algorithm>
#include <cstring>

namespace audio {

bool ParseWav(const uint8_t* pData, size_t sizeIn, WavData& out) {
    const uint32_t size = static_cast<uint32_t>(std::min<size_t>(sizeIn, 0xFFFFFFFFu));
    if (!pData || size < 44) return false;
    if (std::memcmp(pData, "RIFF", 4) != 0 || std::memcmp(pData + 8, "WAVE", 4) != 0) return false;

    out.fmtChunk.clear();
    out.audioData.clear();
    bool foundFmt = false, foundData = false;
    uint32_t pos = 12;                                    // skip "RIFF" <size> "WAVE"
    while (pos + 8 <= size) {
        char chunkId[4];
        std::memcpy(chunkId, pData + pos, 4);
        uint32_t chunkSize;
        std::memcpy(&chunkSize, pData + pos + 4, 4);
        uint32_t chunkStart = pos + 8;
        if (chunkStart > size) break;
        uint32_t actualChunkSize = std::min<uint32_t>(chunkSize, size - chunkStart);

        if (std::memcmp(chunkId, "fmt ", 4) == 0) {
            // copy the ENTIRE fmt chunk (whether it's 16, 18 or 40 bytes)
            out.fmtChunk.assign(pData + chunkStart, pData + chunkStart + actualChunkSize);
            // a basic PCMWAVEFORMAT chunk is exactly 16 bytes and lacks cbSize; XAudio2 expects WAVEFORMATEX (18 bytes)
            if (out.fmtChunk.size() == 16) out.fmtChunk.resize(18, 0);
            foundFmt = true;
        } else if (std::memcmp(chunkId, "data", 4) == 0) {
            out.audioData.assign(pData + chunkStart, pData + chunkStart + actualChunkSize);
            foundData = true;
        }
        uint64_t next = uint64_t(chunkStart) + chunkSize;
        if (next > 0xFFFFFFFFull) break;
        pos = static_cast<uint32_t>(next);
        if (pos % 2 != 0) pos++;                          // RIFF chunks are word-aligned
    }
    return foundFmt && foundData && !out.audioData.empty() && !out.fmtChunk.empty();
}

WavInfo Describe(const WavData& w) {
    WavInfo i;
    if (w.fmtChunk.size() < 16) return i;
    std::memcpy(&i.formatTag, &w.fmtChunk[0], 2);
    std::memcpy(&i.channels, &w.fmtChunk[2], 2);
    std::memcpy(&i.sampleRate, &w.fmtChunk[4], 4);
    uint32_t avgBytes; std::memcpy(&avgBytes, &w.fmtChunk[8], 4);
    std::memcpy(&i.bitsPerSample, &w.fmtChunk[14], 2);
    if (avgBytes) i.seconds = double(w.audioData.size()) / double(avgBytes);
    return i;
}

} // namespace audio
