#pragma once
#include "AudioDefinition.h"

namespace FS
{

/// Media Foundation で、mp3 なども PCM の波形に変える
class MediaAudioDecoder
{
public:
    /// 読めなかったときは std::nullopt を返す
    static std::optional<AudioData> DecodeAudioFile(const std::wstring& filePath);
};

}
