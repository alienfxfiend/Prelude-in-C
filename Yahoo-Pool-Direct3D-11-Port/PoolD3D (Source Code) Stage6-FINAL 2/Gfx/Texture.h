// =============================================================================
//  Texture.h - backend independent bitmap (replaces ID2D1Bitmap in your code)
//  Holds the premultiplied BGRA pixels; the D3D11 backend derives a GPU-backed version.
// =============================================================================
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

namespace gfx {

enum class BitmapFilter : uint8_t { Linear, Nearest };

class Texture {
public:
    virtual ~Texture() = default;
    int Width()  const { return m_w; }
    int Height() const { return m_h; }
    const std::vector<uint8_t>& Pixels() const { return m_pixels; }     // premultiplied BGRA, w*h*4 bytes

    // CPU-only texture (software renderer, tests, tools)
    static std::shared_ptr<Texture> FromBGRA(const uint8_t* premultBGRA, int w, int h) {
        auto t = std::make_shared<Texture>();
        t->m_w = w; t->m_h = h; t->m_pixels.assign(premultBGRA, premultBGRA + size_t(w) * h * 4);
        return t;
    }
protected:
    int m_w = 0, m_h = 0;
    std::vector<uint8_t> m_pixels;
};

} // namespace gfx
