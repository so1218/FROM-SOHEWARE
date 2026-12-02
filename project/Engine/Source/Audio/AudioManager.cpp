#include "pch.h"
#include "AudioManager.h"
#include "AudioPlayer.h"
#include "AudioDevice.h"
#include "AssetFiles.h"
#include "StringUtils.h"
#include "DevError.h"

namespace FS
{

bool AudioManager::initialized_ = false;

void AudioManager::Initialize()
{
    if (initialized_) return;

    // 音を出す機器が無いときは、鳴らせないので読まない
    if (!AudioDevice::GetInstance().GetXAudio2()) return;

    std::unordered_set<std::string> loadedNames;
    for (const std::filesystem::path& path : CollectAssetFiles("Audio", { ".mp3", ".wav" }))
    {
        const std::string name = GetAssetName(path);
        if (!loadedNames.insert(name).second)
        {
            DevError::Report(std::format("音の名前 \"{}\" が重なっているので、{} は読まなかった\nファイルの名前を変える", name, path.generic_string()));
            continue;
        }

        AudioPlayer::GetInstance().Load(name, StringUtils::ConvertString(path.generic_string()));
    }

    initialized_ = true;
}

}
