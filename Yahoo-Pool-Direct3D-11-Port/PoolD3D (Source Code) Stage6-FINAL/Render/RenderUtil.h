// Colour helpers shared by the renderers (ported from your Lighten()).
#pragma once
#include <algorithm>
#include "Canvas.h"

namespace render {

inline gfx::Color Lighten(const gfx::Color& c, float factor = 1.25f)
{
    return gx::ColorF(
        std::min(1.0f, c.r * factor),
        std::min(1.0f, c.g * factor),
        std::min(1.0f, c.b * factor),
        c.a);
}

} // namespace render
