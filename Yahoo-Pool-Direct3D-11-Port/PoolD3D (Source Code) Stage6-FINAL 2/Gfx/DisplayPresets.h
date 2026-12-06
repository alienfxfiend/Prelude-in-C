// =============================================================================
//  DisplayPresets.h - which windowed sizes to offer (pure logic, no Windows)
// =============================================================================
#pragma once
#include <algorithm>
#include <utility>
#include <vector>

namespace gfx {

struct SizePreset { int w, h; };

// Candidate client sizes: multiples of the game's native layout + common screen sizes.
// Only sizes that fit inside maxW x maxH (usable desktop area) are returned, sorted by area.
inline std::vector<SizePreset> BuildWindowedPresets(int maxW, int maxH, int nativeW = 1024, int nativeH = 700) {
    std::vector<SizePreset> v;
    auto add = [&](int w, int h) {
        if (w < 480 || h < 320 || w > maxW || h > maxH) return;
        for (auto& p : v) if (p.w == w && p.h == h) return;
        v.push_back({ w, h });
    };
    const float mult[] = { 0.5f, 0.75f, 1.f, 1.25f, 1.5f, 1.75f, 2.f, 2.5f, 3.f, 4.f };
    for (float m : mult) add(int(nativeW * m + 0.5f), int(nativeH * m + 0.5f));
    static const int common[][2] = {
        { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1152, 864 }, { 1280, 720 }, { 1280, 800 }, { 1280, 1024 },
        { 1366, 768 }, { 1440, 900 }, { 1600, 900 }, { 1600, 1200 }, { 1680, 1050 }, { 1920, 1080 }, { 1920, 1200 },
        { 2048, 1152 }, { 2560, 1080 }, { 2560, 1440 }, { 2560, 1600 }, { 3440, 1440 }, { 3840, 1600 }, { 3840, 2160 }, { 5120, 2880 } };
    for (auto& c : common) add(c[0], c[1]);
    std::sort(v.begin(), v.end(), [](const SizePreset& a, const SizePreset& b) {
        long long aa = 1LL * a.w * a.h, bb = 1LL * b.w * b.h; return aa != bb ? aa < bb : a.w < b.w; });
    return v;
}

} // namespace gfx
