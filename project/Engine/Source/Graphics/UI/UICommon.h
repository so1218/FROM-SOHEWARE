#pragma once
#include "Vector2.h"
#include "Engine.h"

namespace FS::UI
{

/// screenAnchorの割合の位置にoffsetを足した、UIの座標
inline Vector2 ResolveScreenPosition(const Vector2& screenAnchor, const Vector2& offset)
{
    return Vector2(
        screenAnchor.x * Engine::GetUIWidth() + offset.x,
        screenAnchor.y * Engine::GetUIHeight() + offset.y);
}

/// UTF-8を1文字ずつに分け、途中で切れた最後の文字は捨てる
inline std::u32string DecodeUtf8(std::string_view utf8Text)
{
    std::u32string codepoints;

    size_t byteIndex = 0;
    while (byteIndex < utf8Text.size())
    {
        // 先頭のバイトで、その文字が何バイトか決まる
        const unsigned char leadByte = static_cast<unsigned char>(utf8Text[byteIndex]);
        size_t byteLength = 1;
        char32_t codepoint = leadByte;
        if (leadByte >= 0xF0)
        {
            byteLength = 4;
            codepoint = leadByte & 0x07;
        }
        else if (leadByte >= 0xE0)
        {
            byteLength = 3;
            codepoint = leadByte & 0x0F;
        }
        else if (leadByte >= 0xC0)
        {
            byteLength = 2;
            codepoint = leadByte & 0x1F;
        }

        if (byteIndex + byteLength > utf8Text.size())
        {
            break;
        }

        // 2バイト目以降は下位6ビットずつつなげる
        for (size_t followIndex = 1; followIndex < byteLength; ++followIndex)
        {
            codepoint = (codepoint << 6) | (utf8Text[byteIndex + followIndex] & 0x3F);
        }

        codepoints.push_back(codepoint);
        byteIndex += byteLength;
    }
    return codepoints;
}

}
