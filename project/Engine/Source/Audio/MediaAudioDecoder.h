#pragma once
#include "AudioDefinition.h"

namespace FS
{

/// Media Foundationで、mp3などもPCMの波形に変える
class MediaAudioDecoder
{
public:
    /// 読めなかったときはstd::nulloptを返す
    static std::optional<AudioData> DecodeAudioFile(const std::wstring& filePath);
};

}
