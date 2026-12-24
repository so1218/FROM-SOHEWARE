#pragma once
#include <cstdint>

namespace FS::PIXColors
{
    // PIXでパスを見分ける色で、0xAARRGGBBで書く
    constexpr uint32_t Geometry = 0xFFDC5050;
    constexpr uint32_t Shadow = 0xFF646464;
    constexpr uint32_t Compute = 0xFFFF8C00;
    constexpr uint32_t PostProcess = 0xFFB450DC;
    constexpr uint32_t UI = 0xFF50DC78;
}
