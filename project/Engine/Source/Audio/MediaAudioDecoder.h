#pragma once
#include "AudioDefinition.h"

namespace FS
{

class MediaAudioDecoder
{
public:
    /// mp3 なども PCM に変えて返し、読めなかったときは std::nullopt
    static std::optional<AudioData> DecodeAudioFile(const std::wstring& filePath);
};

}
