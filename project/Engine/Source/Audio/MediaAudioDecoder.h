#pragma once
#include "AudioDefinition.h"

namespace FS
{

class MediaAudioDecoder
{
public:
    // 読めなかったときは何も返さない
    static std::optional<AudioData> DecodeAudioFile(const std::wstring& filePath);
};

}
